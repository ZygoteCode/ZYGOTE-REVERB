"""Tables of docs/VALIDATION.md section 10 and docs/RING_THEORY.md: the tail of the current engine against that of
v0.5 (Classic 0.5), rendered by zygote_reverb_render, with the metrics of zr/bench.py.

    python Research/Python/validate_tail.py [--workers 4]

1. The tail alone (no early reflections, flat decay, no modulation).
2. The factory settings of four models with the decay tuned to a T30 of 2 s or 1 s, without and with modulation.
3. Decay per octave with four decay-EQ curves.
4. How steadily each octave falls (deviation of the 20 ms levels from the octave's own decay).
"""
from __future__ import annotations

import argparse
import pathlib
import subprocess
import sys
import tempfile
from concurrent.futures import ProcessPoolExecutor

import numpy as np
from scipy import signal
from scipy.io import wavfile

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from zr import bench, metrics  # noqa: E402

RENDER = bench.ROOT / "build" / "release" / "Tools" / "zygote_reverb_render.exe"
FS = bench.FS
OLD = ["engine=3", "erScatter=0", "snd_er_late=30"]  # Classic 0.5 with the defaults of its time
ENGINES = (("v0.5", OLD), ("v0.6", []))
MODELS = ("Room", "Chamber", "Hall", "Cathedral", "Plate", "Ambience")
OCTAVES = (63, 125, 250, 500, 1000, 2000, 4000, 8000, 16000)


def render(args, seconds):
    with tempfile.TemporaryDirectory() as tmp:
        wav = pathlib.Path(tmp) / "y.wav"
        subprocess.run([str(RENDER), str(wav), "--seconds", f"{seconds:.3f}", "dry=-60", "wet=0", "preDelay=0"] + args, check=True, capture_output=True)
        return wavfile.read(wav)[1].astype(np.float64)


def octave(y, centre, order=6):
    """Squared octave band of both channels, summed."""
    high = min(centre * 2**0.5, 0.49 * FS)
    sos = signal.butter(order, (centre / 2**0.5, high), "bandpass", fs=FS, output="sos")
    return sum(signal.sosfilt(sos, y[:, c]) ** 2 for c in range(2))


def decay(e, start, end):
    return metrics.decay_time(bench._edc_db(e), FS, start, end)


# --- jobs (module level: they run in worker processes) ------------------------------------------------------------
def tail_job(job):
    model, size, t60, extra = job
    y = render([f"algorithm={model}", f"size={size}", f"decay={t60}", "lowDecay=1", "highDecay=1", "onEarly=0", "modulation=0"] + extra, 1.4 * t60 + 0.2)
    m = bench.impulse_metrics(y)
    return m["spread"], m["peak"], m["repetition"], m["density_ms"], m["edt_ratio"] * m["t30"] / t60, m["t30"] / t60, m["evenness_db"]


def scenario_job(job):
    model, target, modulated, extra = job
    fixed = [f"algorithm={model}"] + ([] if modulated else ["modulation=0"]) + extra
    setting = target
    for _ in range(4):
        t30 = bench.decay_time(render(fixed + ["modulation=0", f"decay={setting:.4f}"], 1.5 * target + 0.3))
        if abs(t30 / target - 1.0) < 0.01:
            break
        setting *= (target / t30) ** 0.95
    out = []
    for q in (0.97, 0.985, 1.0, 1.015, 1.03):  # the mean over neighbouring decays: a single one scatters by 0.06 dB
        m = bench.impulse_metrics(render(fixed + [f"decay={setting * q:.4f}"], 1.5 * target + 0.3))
        out.append([m[k] for k in ("spread", "peak", "repetition", "repetition_flat", "density_ms", "evenness_db", "mono_db", "iacc")])
    return np.mean(out, axis=0)


def eq_job(job):
    base, curve, extra = job
    args = [f"decay={base}", "lowDecay=1", "highDecay=1", "onEarly=0", "modulation=0"] + [f"decEq{k + 1:02d}={x}" for k, x in enumerate(curve)] + extra
    y = render(args, 5.0)
    y = y[bench.onset(y):]
    return [decay(octave(y, c), -5.0, -30.0) for c in OCTAVES]


def steady_job(job):
    lines, extra = job
    out = []
    for model, t60 in ((0, 1.13), (2, 2.24), (4, 2.17)):
        for q in (0.9, 1.0, 1.1):
            y = render([f"algorithm={model}", f"decay={t60 * q:.3f}", f"quality={lines}", "onEarly=0", "modulation=0"] + extra, 1.3 * t60 + 0.3)
            y = y[bench.onset(y):]
            row = []
            for c in OCTAVES[2:8]:
                e = octave(y, c, 4)
                t = decay(e, -5.0, -30.0)
                n = int(0.02 * FS)
                k = np.arange(int(max(0.05 * t, 0.04) / 0.02), int(0.6 * t / 0.02))
                level = 10 * np.log10(np.array([e[i * n:(i + 1) * n].mean() for i in k]) + 1e-300)
                row.append((level - np.polyval(np.polyfit(k, level, 1), k)).std())
            out.append(row)
    return np.mean(out, axis=0)


# --- tables --------------------------------------------------------------------------------------------------------
def arrow(a, b, digits=2):
    f = lambda v: f"{v:.{digits}f}".replace(".", ",")
    return f"{f(a)} → {f(b)}"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--workers", type=int, default=4)
    args = ap.parse_args()
    with ProcessPoolExecutor(args.workers) as pool:
        settings = [(0, 25, 1.0), (0, 50, 2.0), (1, 50, 2.0), (2, 50, 2.0), (2, 75, 4.0), (3, 50, 5.0), (4, 25, 1.0), (4, 50, 2.0), (5, 25, 0.5), (5, 50, 1.0)]
        rows = np.array(list(pool.map(tail_job, [(m, s, t, e) for m, s, t in settings for _, e in ENGINES]))).reshape(len(settings), 2, -1)
        print("### tail alone (v0.5 -> v0.6)\n\n| Modello, dimensione, T60 | Dispersione | Picco 99,9 % | Ripetizione | Densità 0,9 | EDT/T60 | T30/T60 |\n|---|---|---|---|---|---|---|")
        for (m, s, t), (a, b) in zip(settings, rows):
            print(f"| {MODELS[m]} {s} %, {t:g} s | {arrow(a[0], b[0])} dB | {arrow(a[1], b[1], 1)} dB | {arrow(a[2], b[2], 3)} | {arrow(a[3], b[3], 0)} ms | {arrow(a[4], b[4])} | {arrow(a[5], b[5], 3)} |")

        jobs = [(m, t, mod, e) for mod in (False, True) for m, t in ((2, 2.0), (4, 2.0), (0, 1.0), (5, 1.0)) for _, e in ENGINES]
        rows = np.array(list(pool.map(scenario_job, jobs))).reshape(2, 4, 2, -1)
        for k, name in enumerate(("without modulation", "factory modulation")):
            print(f"\n### factory settings, {name} (v0.5 -> v0.6)\n\n| Modello | Dispersione | Picco 99,9 % | Ripetizione | a tono tolto | Densità 0,9 | *Evenness* | Mono | IACC |\n|---|---|---|---|---|---|---|---|---|")
            for n, (a, b) in zip(("Hall", "Plate", "Room", "Ambience"), rows[k]):
                print(f"| {n} | {arrow(a[0], b[0])} dB | {arrow(a[1], b[1], 1)} dB | {arrow(a[2], b[2], 3)} | {arrow(a[3], b[3], 3)} | {arrow(a[4], b[4], 1)} ms | {arrow(a[5], b[5])} dB | {arrow(a[6], b[6])} dB | {arrow(a[7], b[7])} |")

        curves = (("in discesa", 2.0, (1, 1, 1.2, 1.4, 1.2, 1, 0.8, 0.5, 0.3, 0.25)), ("alternata", 2.0, (1, 0.6, 1, 0.6, 1, 0.6, 1, 0.6, 1, 0.6)),
                  ("una corta", 2.0, (1, 1, 1, 1, 1, 0.3, 1, 1, 1, 1)), ("una lunga", 1.0, (1, 1, 1, 1, 1, 4, 1, 1, 1, 1)))
        rows = list(pool.map(eq_job, [(t, c, e) for _, t, c in curves for _, e in ENGINES]))
        print("\n### decay EQ, T60 per octave\n\n| Curva | | " + " | ".join(str(c) for c in OCTAVES) + " Hz |\n|---|---|" + "---|" * len(OCTAVES))
        for i, (name, t, curve) in enumerate(curves):
            for label, values in (("richiesto", [t * x for x in curve[1:]]), ("v0.5", rows[2 * i]), ("v0.6", rows[2 * i + 1])):
                print(f"| {name if label == 'richiesto' else ''} | {label} | " + " | ".join(f"{v:.2f}".replace(".", ",") for v in values) + " |")

        cases = (("v0.5", 1, OLD), ("v0.6, 8 linee", 0, []), ("v0.6, 16 linee", 1, []), ("v0.6, 32 linee", 2, []))
        rows = list(pool.map(steady_job, [(q, e) for _, q, e in cases]))
        print("\n### steadiness per octave (dB)\n\n| | " + " | ".join(str(c) for c in OCTAVES[2:8]) + " Hz |\n|---|" + "---|" * 6)
        noise = [4.343 * np.sqrt(2 / (2 * c * (2**0.5 - 2**-0.5) * 0.02 * 2)) for c in OCTAVES[2:8]]
        for name, values in [("rumore ideale", noise)] + [(c[0], r) for c, r in zip(cases, rows)]:
            print(f"| {name} | " + " | ".join(f"{v:.2f}".replace(".", ",") for v in values) + " |")


if __name__ == "__main__":
    main()
