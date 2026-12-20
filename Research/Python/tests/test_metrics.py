"""Self-checks of the measurement harness against analytic decays.

Run:  .venv\\Scripts\\python.exe Research\\Python\\tests\\test_metrics.py
"""
from __future__ import annotations

import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))
from zr import metrics  # noqa: E402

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


if __name__ == "__main__":
    test_decay_times()
    test_clarity_analytic()
    test_echo_density()
    test_band_decay()
    test_correlation()
    print("All harness self-checks passed.")
