"""Like-for-like measurements of VST3 plug-ins through the offline host zygote_reverb_bench
(Tools/BenchHost): ZYGOTE REVERB and other products installed on the same machine.

Only the audio a plug-in returns for the test signals below is measured; nothing else of a hosted
plug-in is inspected.

Signals (48 kHz): a unit impulse on both inputs (a centred source), a 1 kHz tone at -12 dBFS, pink
noise at -18 dBFS RMS.

Metrics on the wet impulse response y (N x 2), time zero at the onset (first sample within 20 dB of the
peak of the channel-energy envelope):
- T30, EDT: Schroeder decay of the summed channel energy; T30 per octave band.
- spread: standard deviation (dB) of the tail spectrum around a ~200 Hz moving average, 100 Hz - 8 kHz,
  decay removed with the measured T30, in the window where the tail falls from -15 to -45 dB (0.25 to
  0.75 T30 after the onset). 5.57 dB for Gaussian noise; more when few resonances ring (metallic).
  spread_fixed: same with the window 0.5 - 1.5 s after the onset (docs/VALIDATION.md section 8).
- repetition: largest normalised autocorrelation between 2 and 100 ms in the same window. It also counts the
  tone: a dark tail resembles itself over a few milliseconds without repeating anything. repetition_flat: the
  same once the tone is taken off (thirds of an octave, 100 Hz - 10 kHz): only what really comes back.
- evenness_db: standard deviation (dB) of the level in windows of 20 ms around the straight line of the decay,
  same window; gap_db: how far the lowest of them lies below the line. About 0.2 and -0.6 dB for noise. A low
  spread is only worth something together with these: a train of separate echo bursts has a smooth long-term
  spectrum too, but it is not a tail.
- own_db (v0.7): evenness around the tail's own smooth decay (a parabola instead of a line). A tail whose bands fade
  at different speeds bends, and the line counts that bend, a matter of tone, as unevenness.
- octave_20ms, octave_100ms (v0.7): the unevenness of the level octave by octave (125 Hz - 8 kHz) in windows of 20 and
  100 ms, as a share of what noise of the same band has: 1 = like noise, whatever the tone of the tail.
- held_ear_db, held_both_db (v0.7): how much the reverberation of a held note differs from that of its neighbours
  (97 quarter tones, C2 to C6, pure tones), in one ear and in the energy of both. About 5.5 and 3.5 dB for noise.
- density_ms: time after the onset at which the normalised echo density (Abel and Huang) of L + R
  reaches 0.9.
- mono_db: level of the mono sum (L + R) / 2 relative to the mean channel level: 0 dB for identical
  channels, -3 dB for uncorrelated ones; mono_low_db the same below 150 Hz; iacc after 80 ms.
- clicks: high-passed residual (8th order, 6 kHz) around a parameter jump on the 1 kHz tone, dB re the
  output peak, and the same residual before the jump (baseline).
- cpu: process CPU time (all threads) per second of audio on pink noise, block 256.
"""
from __future__ import annotations

import json
import math
import pathlib
import subprocess
import tempfile

import numpy as np
from scipy import signal
from scipy.io import wavfile

from . import metrics

ROOT = pathlib.Path(__file__).resolve().parents[3]
BENCH = ROOT / "build" / "release" / "Tools" / "zygote_reverb_bench.exe"
VST3_DIR = pathlib.Path(r"C:/Program Files/Common Files/VST3")
FS = 48000


class BenchError(RuntimeError):
    pass


# --- Host -----------------------------------------------------------------------------------------

def run(plugin, x, name="", sets=(), texts=(), ats=(), attexts=(), block=256, warm=1.0, realtime=True,
        timeout=600, bench=BENCH):
    """Renders x (mono, or N x 2) through the plug-in. Returns (y as N x 2 float64, info dict)."""
    with tempfile.TemporaryDirectory() as tmp:
        tin, tout = pathlib.Path(tmp) / "in.wav", pathlib.Path(tmp) / "out.wav"
        wavfile.write(str(tin), FS, np.asarray(x, dtype=np.float32))
        cmd = [str(bench), "run", str(plugin), "--in", str(tin), "--out", str(tout), "--fs", str(FS),
               "--block", str(block), "--warm", f"{warm}", "--realtime", "1" if realtime else "0"]
        if name:
            cmd += ["--name", name]
        for flag, items in (("--set", sets), ("--text", texts), ("--at", ats), ("--attext", attexts)):
            for key, value in items:
                cmd += [flag, f"{key}={value}"]
        r = subprocess.run(cmd, capture_output=True, text=True, timeout=timeout, encoding="utf-8",
                           errors="replace")
        # The host prints one JSON line; a plug-in may print its own text on the same line before it.
        info = None
        text = r.stdout
        for key in ('{"plugin"', '{"error"'):
            at = text.rfind(key)
            if at >= 0:
                try:
                    info, _ = json.JSONDecoder().raw_decode(text[at:])
                    break
                except json.JSONDecodeError:
                    continue
        if info is None:
            raise BenchError(f"no result (exit {r.returncode}): {r.stderr[-400:]}")
        if "error" in info:
            raise BenchError(str(info["error"]))
        y = wavfile.read(str(tout))[1].astype(np.float64)
        if y.ndim == 1:
            y = np.stack([y, y], axis=1)
        return y, info


# --- Signals --------------------------------------------------------------------------------------

def impulse(seconds, at=0.05):
    x = np.zeros(int(round(seconds * FS)))
    x[int(round(at * FS))] = 1.0
    return x


def tone(freq, seconds, level_db=-12.0):
    t = np.arange(int(round(seconds * FS))) / FS
    return 10 ** (level_db / 20) * np.sin(2 * np.pi * freq * t)


def pink(seconds, level_db=-18.0, seed=1):
    rng = np.random.default_rng(seed)
    n = int(round(seconds * FS))
    spectrum = np.fft.rfft(rng.standard_normal(n))
    f = np.fft.rfftfreq(n, 1 / FS)
    spectrum[1:] /= np.sqrt(f[1:])
    spectrum[0] = 0
    x = np.fft.irfft(spectrum, n)
    return x * 10 ** (level_db / 20) / np.sqrt(np.mean(x ** 2))


# --- Metrics --------------------------------------------------------------------------------------

def onset(y):
    return metrics.onset_index(np.sqrt((y ** 2).sum(axis=1)))


def _edc_db(e):
    c = np.cumsum(e[::-1])[::-1]
    c = np.maximum(c, 1e-300)
    return 10 * np.log10(c / c[0])


def decay_time(y, k0=None):
    """T30 of the summed channel energy, falling back to shorter ranges when the render is too short."""
    k0 = onset(y) if k0 is None else k0
    edc = _edc_db((y[k0:] ** 2).sum(axis=1))
    for start, end in ((-5.0, -35.0), (-5.0, -25.0), (-5.0, -15.0), (-2.0, -8.0)):
        t = metrics.decay_time(edc, FS, start, end)
        if np.isfinite(t):
            return t
    return float("inf")


def band_decays(y, k0):
    out = {}
    for c in (125, 250, 500, 1000, 2000, 4000, 8000):
        e = sum(metrics.octave_band(y[k0:, ch], FS, c) ** 2 for ch in range(y.shape[1]))
        out[c] = metrics.decay_time(_edc_db(e), FS, -5.0, -35.0)
    return out


def structure(y, k0, t30, start_s, length_s):
    """(spread dB, 99.9 % peak dB, repetition) averaged over the channels; nan if the render is short."""
    a, n = k0 + int(round(start_s * FS)), int(round(length_s * FS))
    if a + n > y.shape[0] or not np.isfinite(t30) or t30 <= 0:
        return float("nan"), float("nan"), float("nan")
    env = 10 ** (3 * np.arange(n) / FS / t30)
    width = max(3, int(round(201 * n / FS)) | 1)
    f = np.fft.rfftfreq(n, 1 / FS)
    band = (f > 100) & (f < 8000)
    out = []
    for ch in range(y.shape[1]):
        seg = y[a:a + n, ch] * env
        p = np.abs(np.fft.rfft(seg * np.hanning(n))) ** 2
        smooth = np.convolve(p, np.ones(width) / width, mode="same")
        dev = 10 * np.log10(p[band] + 1e-30) - 10 * np.log10(smooth[band] + 1e-30)
        z = seg - seg.mean()
        spectrum = np.fft.rfft(z, 2 * n)
        r = np.fft.irfft(np.abs(spectrum) ** 2)[:int(0.1 * FS)]
        r /= max(r[0], 1e-300)
        out.append((dev.std(), np.percentile(dev, 99.9), np.abs(r[int(0.002 * FS):]).max()))
    return tuple(float(v) for v in np.mean(out, axis=0))


def flat_repetition(y, k0, t30, start_s, length_s):
    """Largest autocorrelation from 2 to 100 ms once the tone is taken off, averaged over the channels."""
    a, n = k0 + int(round(start_s * FS)), int(round(length_s * FS))
    if a + n > y.shape[0] or not np.isfinite(t30) or t30 <= 0:
        return float("nan")
    env = 10 ** (3 * np.arange(n) / FS / t30)
    f = np.fft.rfftfreq(2 * n, 1 / FS)
    thirds = np.geomspace(50.0, 16000.0, 26)
    out = []
    for ch in range(y.shape[1]):
        z = y[a:a + n, ch] * env
        p = np.abs(np.fft.rfft(z - z.mean(), 2 * n)) ** 2
        tone = [np.log(p[(f > c / 1.122) & (f < c * 1.122)].mean() + 1e-300) for c in thirds]
        flat = p / np.exp(np.interp(np.log(np.maximum(f, 1.0)), np.log(thirds), tone))
        flat[(f < 100) | (f > 10000)] = 0.0
        r = np.fft.irfft(flat)[:int(0.1 * FS)]
        out.append(np.abs(r[int(0.002 * FS):]).max() / max(r[0], 1e-300))
    return float(np.mean(out))


def evenness(y, k0, t30, start_s, stop_s, step_s=0.02, degree=1):
    """(standard deviation, lowest value) in dB of the level per step around the line (or parabola) fitted to the decay."""
    n = int(round(step_s * FS))
    first, last = int(round(start_s / step_s)), int(stop_s / step_s)
    if k0 + last * n > y.shape[0] or not np.isfinite(t30) or t30 <= 0 or last - first < 5:
        return float("nan"), float("nan")
    k = np.arange(first, last)
    e = (y[k0:k0 + last * n] ** 2).sum(axis=1).reshape(last, n).mean(axis=1)[first:]
    level = 10 * np.log10(e + 1e-300)
    deviation = level - np.polyval(np.polyfit(k, level, degree), k)
    return float(deviation.std()), float(deviation.min())


def octave_evenness(y, k0, t30, step_s):
    """Unevenness of the level in each octave around its own decay, 0.25 to 0.75 T30, over that of noise in two
    uncorrelated channels (4.34 dB over the root of half the degrees of freedom); mean of the octaves."""
    n = int(round(step_s * FS))
    first, last = int(0.25 * t30 / step_s), int(0.75 * t30 / step_s)
    if k0 + last * n > y.shape[0] or last - first < 4:
        return float("nan")
    k, out = np.arange(first, last), []
    for c in (125, 250, 500, 1000, 2000, 4000, 8000):
        sos = signal.butter(4, [c / math.sqrt(2), min(c * math.sqrt(2), 0.48 * FS)], "bandpass", fs=FS, output="sos")
        z = signal.sosfiltfilt(sos, y, axis=0)[k0:]
        level = 10 * np.log10((z[:last * n] ** 2).sum(axis=1).reshape(last, n).mean(axis=1)[first:] + 1e-300)
        out.append((level - np.polyval(np.polyfit(k, level, 1), k)).std() / (4.343 / math.sqrt(2 * c / math.sqrt(2) * step_s)))
    return float(np.mean(out))


def held_notes(y):
    """Standard deviation (dB) of the steady level of held notes around that of their neighbours: (one ear, both)."""
    n = 2 ** max(19, math.ceil(math.log2(y.shape[0])))
    response = np.fft.rfft(y, n, axis=0)
    at = 65.406 * 2 ** (np.arange(97) / 24) * n / FS
    i = at.astype(int)
    part = (at - i)[:, None]
    power = np.abs(response[i] * (1 - part) + response[i + 1] * part) ** 2 + 1e-300

    def scatter(p):
        level = 10 * np.log10(p)
        return (level - np.convolve(np.pad(level, 12, "edge"), np.ones(25) / 25, "valid")).std()

    return float(np.mean([scatter(power[:, c]) for c in range(y.shape[1])])), float(scatter(power.sum(axis=1)))


def mono(y, k0):
    left, right = y[k0:, 0], y[k0:, 1]

    def ratio(a, b):
        mean = 0.5 * (np.mean(a ** 2) + np.mean(b ** 2))
        return float(10 * np.log10(max(np.mean(((a + b) / 2) ** 2), 1e-300) / max(mean, 1e-300)))

    sos = signal.butter(4, 150, "lowpass", fs=FS, output="sos")
    return {
        "mono_db": ratio(left, right),
        "mono_low_db": ratio(signal.sosfilt(sos, left), signal.sosfilt(sos, right)),
        "iacc": metrics.interchannel_correlation(y[:, 0], y[:, 1], FS, t0=0.08),
    }


def impulse_metrics(y):
    k0 = onset(y)
    t30 = decay_time(y, k0)
    edc = _edc_db((y[k0:] ** 2).sum(axis=1))
    edt = metrics.decay_time(edc, FS, 0.0, -10.0)
    spread, peak, repetition = structure(y, k0, t30, 0.25 * t30, 0.5 * t30)
    spread_fixed, _, repetition_fixed = structure(y, k0, t30, 0.5, 1.0)
    even, gap = evenness(y, k0, t30, 0.25 * t30, 0.75 * t30)
    ear, both = held_notes(y)
    head = y[k0:k0 + int(0.35 * FS)].sum(axis=1)
    eta = metrics.echo_density(head, FS)
    hit = np.nonzero(eta >= 0.9)[0]
    out = {
        "t30": t30, "edt_ratio": edt / t30 if np.isfinite(t30) and t30 > 0 else float("nan"),
        "spread": spread, "peak": peak, "repetition": repetition,
        "spread_fixed": spread_fixed, "repetition_fixed": repetition_fixed,
        "repetition_flat": flat_repetition(y, k0, t30, 0.25 * t30, 0.5 * t30), "evenness_db": even, "gap_db": gap,
        "own_db": evenness(y, k0, t30, 0.25 * t30, 0.75 * t30, degree=2)[0], "held_ear_db": ear, "held_both_db": both,
        "octave_20ms": octave_evenness(y, k0, t30, 0.02), "octave_100ms": octave_evenness(y, k0, t30, 0.1),
        "density_ms": 1000.0 * hit[0] / FS if hit.size else float("nan"),
        "onset_ms": 1000.0 * k0 / FS,
    }
    out.update(mono(y, k0))
    out["bands"] = band_decays(y, k0)
    return out


def click_level(y, t_jump, f_tone=1000.0):
    """(residual around the jump, residual before it) in dB re the output peak."""
    cutoff = 6000.0 if f_tone > 500 else 2000.0
    sos = signal.butter(8, cutoff, "highpass", fs=FS, output="sos")
    h = np.abs(signal.sosfilt(sos, y, axis=0)).max(axis=1)
    peak = max(np.abs(y).max(), 1e-12)
    i = int(round(t_jump * FS))
    before = h[max(0, i - int(0.9 * FS)): i - int(0.05 * FS)].max()
    around = h[max(0, i - int(0.01 * FS)): i + int(0.4 * FS)].max()
    db = lambda v: float(20 * np.log10(max(v, 1e-12) / peak))
    return db(around), db(before)


# --- Calibration ----------------------------------------------------------------------------------

def calibrate(product, scenario_texts, scenario_sets, decay, target, render_s, log=None):
    """Finds the decay setting whose measured T30 is within 3 % of target. decay = {"params": [...],
    "kind": "seconds" | "normalized", "start": value}. Returns (texts, sets, y, info, t30)."""
    params = decay["params"]
    kind = decay.get("kind", "normalized")
    tried = []

    def measure(value):
        texts, sets = list(scenario_texts), list(scenario_sets)
        if kind == "seconds":
            texts += [(p, f"{value:.4f} s") for p in params]
        else:
            sets += [(p, f"{value:.6f}") for p in params]
        y, info = run(product["path"], impulse(render_s), product.get("name", ""), sets=sets, texts=texts)
        t = decay_time(y)
        tried.append((value, t, texts, sets, y, info))
        if log:
            log(f"    {product['id']}: {kind} {value:.4f} -> T30 {t:.3f} s")
        return t

    def best():
        return min(tried, key=lambda r: abs(math.log(max(r[1], 1e-6) / target)))

    lo, hi = (decay.get("min", 0.01), decay.get("max", 100.0)) if kind == "seconds" else (0.0, 1.0)
    v = decay.get("start", target if kind == "seconds" else 0.5)
    t = measure(v)
    below = above = None  # normalised mode: bracket (value, T30) around the target
    step = 0.1
    for _ in range(9):
        if abs(math.log(max(t, 1e-6) / target)) < 0.03:
            break
        if kind == "seconds":
            ratio = target / t if np.isfinite(t) and t > 0 else 0.5
            v = float(np.clip(v * ratio ** 0.9, lo, hi))
        else:
            if np.isfinite(t) and t < target:
                below = (v, t) if below is None or v > below[0] else below
            else:
                above = (v, t) if above is None or v < above[0] else above
            if below is not None and above is not None:
                (v1, t1), (v2, t2) = below, above
                if np.isfinite(t2) and t2 > 0 and t1 > 0:
                    f = (math.log(target) - math.log(t1)) / (math.log(t2) - math.log(t1))
                    v = v1 + float(np.clip(f, 0.1, 0.9)) * (v2 - v1)  # regula falsi, kept inside
                else:
                    v = 0.5 * (v1 + v2)
            elif below is not None:
                v = float(np.clip(below[0] + step, lo, hi))
                step *= 2
            else:
                v = float(np.clip(above[0] - step, lo, hi))
                step *= 2
            if any(abs(v - val) < 1e-5 for val, *_ in tried):
                break
        t = measure(v)
    value, t, texts, sets, y, info = best()
    return texts, sets, y, info, t
