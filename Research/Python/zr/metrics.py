"""Impulse-response metrics (docs/MEASUREMENTS.md).

Conventions
- `h` is a 1-D impulse response (float array), `fs` its sample rate. Time zero is the first sample
  unless `onset=True`, in which case it is the direct-sound onset: the first sample whose level is
  within 20 dB of the maximum (ISO 3382-1 suggests a 20 dB threshold below the peak).
- Energy decay curve (Schroeder backward integration):
      EDC(t) = sum_{tau >= t} h^2(tau),   EDC_dB(t) = 10 log10(EDC(t) / EDC(0)).
- Decay times from a least-squares line fitted to EDC_dB between two levels, extrapolated to 60 dB:
      EDT: 0 .. -10 dB,  T20: -5 .. -25 dB,  T30: -5 .. -35 dB.
- Clarity and definition with the boundary te (50 or 80 ms) after the onset:
      C_te = 10 log10( E[0, te) / E[te, inf) ),   D50 = E[0, 50 ms) / E[0, inf).
- Centre time  Ts = sum t h^2 / sum h^2.
Engine renders are noise-free, so no noise compensation is applied; `truncate_db` lets a caller
cut the EDC where the rendered tail ends (e.g. float noise near -140 dB).
"""
from __future__ import annotations

import numpy as np
from scipy import signal, special


def onset_index(h: np.ndarray, threshold_db: float = 20.0) -> int:
    """First sample within `threshold_db` of the absolute maximum."""
    a = np.abs(h)
    peak = a.max()
    if peak <= 0:
        return 0
    return int(np.argmax(a >= peak * 10 ** (-threshold_db / 20)))


def edc_db(h: np.ndarray) -> np.ndarray:
    """Schroeder energy decay curve in dB, 0 dB at the first sample."""
    e = np.cumsum((h.astype(np.float64) ** 2)[::-1])[::-1]
    e = np.maximum(e, 1e-300)
    return 10 * np.log10(e / e[0])


def decay_time(edc: np.ndarray, fs: float, start_db: float, end_db: float) -> float:
    """60 dB decay time from a linear regression of EDC_dB between start_db and end_db (< 0).
    Returns nan when the EDC never reaches end_db."""
    idx = np.nonzero((edc <= start_db) & (edc >= end_db))[0]
    if idx.size < 2 or edc.min() > end_db:
        return float("nan")
    t = idx / fs
    slope, _ = np.polyfit(t, edc[idx], 1)
    return float(-60.0 / slope) if slope < 0 else float("nan")


def iso3382(h: np.ndarray, fs: float, onset: bool = True) -> dict:
    """EDT, T20, T30 (s), C50, C80 (dB), D50, Ts (s) of a broadband impulse response."""
    h = np.asarray(h, dtype=np.float64)
    if onset:
        h = h[onset_index(h):]
    edc = edc_db(h)
    e = h ** 2
    total = e.sum()
    n50, n80 = int(round(0.050 * fs)), int(round(0.080 * fs))
    early50, early80 = e[:n50].sum(), e[:n80].sum()
    t = np.arange(h.size) / fs
    return {
        "EDT": decay_time(edc, fs, 0.0, -10.0),
        "T20": decay_time(edc, fs, -5.0, -25.0),
        "T30": decay_time(edc, fs, -5.0, -35.0),
        "C50": 10 * np.log10(early50 / max(total - early50, 1e-300)),
        "C80": 10 * np.log10(early80 / max(total - early80, 1e-300)),
        "D50": early50 / total,
        "Ts": float((t * e).sum() / total),
    }


OCTAVE_CENTRES = (63.0, 125.0, 250.0, 500.0, 1000.0, 2000.0, 4000.0, 8000.0)


def octave_band(h: np.ndarray, fs: float, centre: float, order: int = 6) -> np.ndarray:
    """Octave-band component (Butterworth band-pass, edges centre / sqrt2 .. centre * sqrt2),
    filtered forward only so that the decay is not smeared backwards in time."""
    lo, hi = centre / np.sqrt(2), min(centre * np.sqrt(2), 0.45 * fs)
    sos = signal.butter(order // 2, [lo, hi], btype="bandpass", fs=fs, output="sos")
    return signal.sosfilt(sos, h)


def band_decay_times(h: np.ndarray, fs: float, centres=OCTAVE_CENTRES, kind: str = "T30") -> dict:
    """Decay time per octave band. Valid when bandwidth x decay time is large (B T > 16)."""
    h = np.asarray(h, dtype=np.float64)
    h = h[onset_index(h):]
    ranges = {"EDT": (0.0, -10.0), "T20": (-5.0, -25.0), "T30": (-5.0, -35.0)}
    start, end = ranges[kind]
    return {c: decay_time(edc_db(octave_band(h, fs, c)), fs, start, end) for c in centres if c < 0.45 * fs}


def echo_density(h: np.ndarray, fs: float, window_ms: float = 20.0) -> np.ndarray:
    """Normalised echo density profile (Abel & Huang, AES 2006):
        eta(t) = (1 / erfc(1/sqrt 2)) sum_tau w(tau) 1{|h(t+tau)| > sigma(t)},
        sigma(t) = sqrt( sum_tau w(tau) h^2(t+tau) ),  w = normalised Hann window.
    eta ~ 1 for Gaussian noise (a fully diffuse tail), ~ 0 for sparse early reflections."""
    h = np.asarray(h, dtype=np.float64)
    n = max(3, int(round(window_ms * 1e-3 * fs)) | 1)
    w = np.hanning(n)
    w /= w.sum()
    sigma = np.sqrt(np.maximum(np.convolve(h ** 2, w, mode="same"), 1e-300))
    out = np.empty(h.size)
    half = n // 2
    padded = np.pad(np.abs(h), half)
    # Fraction of the window above the local standard deviation (vectorised by chunks).
    from numpy.lib.stride_tricks import sliding_window_view
    windows = sliding_window_view(padded, n)[: h.size]
    above = windows > sigma[:, None]
    out[:] = above @ w
    return out / special.erfc(1 / np.sqrt(2))


def mixing_time(h: np.ndarray, fs: float, threshold: float = 1.0, window_ms: float = 20.0) -> float:
    """First time (s, from the onset) at which the smoothed echo density reaches `threshold`."""
    h = np.asarray(h, dtype=np.float64)
    h = h[onset_index(h):]
    eta = echo_density(h, fs, window_ms)
    k = int(np.argmax(eta >= threshold))
    return float(k / fs) if eta[k] >= threshold else float("nan")


def interchannel_correlation(left: np.ndarray, right: np.ndarray, fs: float, t0: float = 0.0,
                             t1: float | None = None, max_lag_ms: float = 1.0) -> float:
    """IACC-style measure: maximum of the normalised cross-correlation over |lag| <= 1 ms within the
    window [t0, t1) (seconds after the onset of the louder channel)."""
    left, right = np.asarray(left, float), np.asarray(right, float)
    k0 = min(onset_index(left), onset_index(right))
    a = left[k0 + int(t0 * fs): (k0 + int(t1 * fs)) if t1 else None]
    b = right[k0 + int(t0 * fs): (k0 + int(t1 * fs)) if t1 else None]
    denom = np.sqrt((a ** 2).sum() * (b ** 2).sum())
    if denom <= 0:
        return float("nan")
    lag = int(max_lag_ms * 1e-3 * fs)
    full = signal.correlate(a, b, mode="full", method="fft")
    mid = b.size - 1
    return float(np.abs(full[mid - lag: mid + lag + 1]).max() / denom)
