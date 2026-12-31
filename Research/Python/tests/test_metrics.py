"""Self-checks of the measurement harness against analytic decays.

Run:  .venv\\Scripts\\python.exe Research\\Python\\tests\\test_metrics.py
"""
from __future__ import annotations

import pathlib
import sys

import numpy as np
from scipy import signal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))
from zr import bench, metrics  # noqa: E402

FS = 48000.0
K60 = 6 * np.log(10)  # energy decay rate constant: 60 dB in T60 -> exp(-K60 t / T60)


def exponential_noise(t60: float, seconds: float, seed: int = 1) -> np.ndarray:
    rng = np.random.default_rng(seed)
    t = np.arange(int(seconds * FS)) / FS
    h = rng.standard_normal(t.size) * np.exp(-0.5 * K60 * t / t60)
    h[0] = 4 * np.abs(h).max()  # a direct sound so the onset is the first sample
    return h


def check(name: str, value: float, expected: float, tol: float) -> None:
    ok = abs(value - expected) <= tol
    print(f"{'PASS' if ok else 'FAIL'}  {name:<38} {value:10.4f}  expected {expected:.4f} +- {tol}")
    if not ok:
        raise SystemExit(1)


def test_decay_times() -> None:
    for t60 in (0.4, 1.5, 4.0):
        h = exponential_noise(t60, 1.6 * t60 + 0.5)
        r = metrics.iso3382(h, FS)
        check(f"T30 of exponential noise T60={t60}", r["T30"], t60, 0.03 * t60)
        check(f"T20 of exponential noise T60={t60}", r["T20"], t60, 0.04 * t60)


def test_clarity_analytic() -> None:
    # Pure exponential energy decay without noise: E(t) ~ exp(-k t), k = K60 / T60.
    t60 = 1.2
    t = np.arange(int(3 * t60 * FS)) / FS
    h = np.exp(-0.5 * K60 * t / t60)
    r = metrics.iso3382(h, FS)
    k = K60 / t60
    for te, key in ((0.050, "C50"), (0.080, "C80")):
        expected = 10 * np.log10((1 - np.exp(-k * te)) / np.exp(-k * te))
        check(f"{key} of a pure exponential", r[key], expected, 0.05)
    check("D50 of a pure exponential", r["D50"], 1 - np.exp(-k * 0.050), 0.002)
    check("Ts of a pure exponential", r["Ts"], 1 / k, 0.002)
    check("EDT of a pure exponential", r["EDT"], t60, 0.01)


def test_echo_density() -> None:
    rng = np.random.default_rng(3)
    noise = rng.standard_normal(int(FS))
    eta = metrics.echo_density(noise, FS)
    check("echo density of Gaussian noise", float(np.median(eta[2000:-2000])), 1.0, 0.05)
    sparse = np.zeros(int(FS))
    sparse[::2400] = 1.0  # one reflection every 50 ms
    eta_s = metrics.echo_density(sparse, FS)
    check("echo density of sparse clicks (< 0.1)", float(np.median(eta_s[2000:-2000])), 0.0, 0.1)


def test_band_decay() -> None:
    h = exponential_noise(1.0, 2.2, seed=5)
    bands = metrics.band_decay_times(h, FS, centres=(250.0, 1000.0, 4000.0))
    for c, v in bands.items():
        check(f"T30 band {c:.0f} Hz of white exponential noise", v, 1.0, 0.06)


def test_correlation() -> None:
    rng = np.random.default_rng(9)
    a = rng.standard_normal(int(FS))
    check("correlation of identical channels", metrics.interchannel_correlation(a, a, FS), 1.0, 1e-9)
    b = rng.standard_normal(int(FS))
    check("correlation of independent noises (< 0.05)", metrics.interchannel_correlation(a, b, FS), 0.0, 0.05)


def test_tail_texture() -> None:
    # Noise that decays exponentially, white and dark; the same with an echo inside; and a train of bursts.
    rng = np.random.default_rng(11)
    t60, n = 2.0, int(2.4 * FS)
    t = np.arange(n) / FS
    fall = np.exp(-0.5 * K60 * t / t60)[:, None]
    white = rng.standard_normal((n, 2))
    dark = signal.lfilter([0.15], [1.0, -0.85], white, axis=0)
    echo = white.copy()
    echo[1200:] += 0.5 * white[:-1200]  # correlation 0.5 / 1.25 at 25 ms
    burst = white * (np.modf(t / 0.2)[0] < 0.1)[:, None]

    def measure(y):
        k0 = 0
        s, _, r = bench.structure(y * fall, k0, t60, 0.25 * t60, 0.5 * t60)
        e, gap = bench.evenness(y * fall, k0, t60, 0.25 * t60, 0.75 * t60)
        return s, r, bench.flat_repetition(y * fall, k0, t60, 0.25 * t60, 0.5 * t60), e, gap

    s, r, flat, e, gap = measure(white)
    check("spread of white noise", s, 5.55, 0.12)
    check("repetition of white noise (< 0.03)", r, 0.0, 0.03)
    check("repetition without tone of white noise (< 0.04)", flat, 0.0, 0.04)
    check("evenness of white noise", e, 4.343 * np.sqrt(2.0 / (2 * 960)), 0.04)
    check("deepest gap of white noise", gap, -0.4, 0.25)
    s, r, flat, e, gap = measure(dark)
    check("spread of dark noise", s, 5.55, 0.12)
    check("repetition without tone of dark noise (< 0.04)", flat, 0.0, 0.04)
    s, r, flat, e, gap = measure(echo)
    check("repetition of noise with an echo", r, 0.4, 0.03)
    check("repetition without tone of noise with an echo", flat, 0.4, 0.03)
    s, r, flat, e, gap = measure(burst)
    check("spread of a train of bursts (hardly higher)", s, 5.6, 0.6)
    check("gap of a train of bursts (< -30 dB)", min(gap, -30.0), gap, 1e-9)


def test_measures_without_colour():
    """v0.7: noise gives 1 per octave whatever its tone, the parabola takes off the bend of a coloured decay, equal notes give 0 dB."""
    rng = np.random.default_rng(3)
    n, t60 = int(3.2 * FS), 2.0
    t = np.arange(n) / FS
    octaves = []
    fall = (10 ** (-3 * t / t60))[:, None]
    for _ in range(4):
        x = rng.standard_normal((n, 2))
        low = signal.sosfiltfilt(signal.butter(2, 1000.0, fs=FS, output="sos"), x, axis=0)
        y = (6.0 * low + x) * fall
        octaves.append([bench.octave_evenness(y, 0, t60, step) for step in (0.02, 0.1)])
    fine, wide = np.mean(octaves, axis=0)
    check("level per octave of dark noise, 20 ms", fine, 1.0, 0.15)
    check("level per octave of dark noise, 100 ms", wide, 1.0, 0.3)
    two = np.sqrt(0.9 * 10 ** (-6 * t / (0.45 * t60)) + 0.1 * 10 ** (-6 * t / t60))[:, None] * rng.choice([-1.0, 1.0], (n, 2))
    t30 = bench.decay_time(two, 0)  # two rates, no noise in the level: only a bend
    line, own = (bench.evenness(two, 0, t30, 0.25 * t30, 0.75 * t30, degree=d)[0] for d in (1, 2))
    check("a decay with two rates bends away from the line", line, 0.4, 0.35)
    check("and stays closer to the parabola (share of that)", own / line, 0.4, 0.2)
    ear, both = bench.held_notes(rng.standard_normal((n, 2)) * (10 ** (-3 * t / t60))[:, None])
    check("held notes in noise, one ear", ear, 5.5, 0.8)
    check("held notes in noise, both ears", both, 3.6, 0.7)
    click = np.zeros((n, 2))
    click[0] = 1.0
    check("held notes through a click", bench.held_notes(click)[1], 0.0, 1e-6)


if __name__ == "__main__":
    test_decay_times()
    test_clarity_analytic()
    test_echo_density()
    test_band_decay()
    test_correlation()
    test_tail_texture()
    test_measures_without_colour()
    print("All harness self-checks passed.")
