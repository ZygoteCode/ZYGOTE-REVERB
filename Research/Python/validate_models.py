"""Validation of the algorithm models through the real engine (docs/VALIDATION.md).

Renders impulse responses with build/release/Tools/zygote_reverb_render.exe and measures them with
zr.metrics. Writes Research/Reports/generated/validation.json and prints Markdown tables.

Run:  .venv\\Scripts\\python.exe Research\\Python\\validate_models.py
"""
from __future__ import annotations

import json
import pathlib
import subprocess
import sys

import numpy as np
from scipy.io import wavfile

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "Research" / "Python"))
from zr import metrics  # noqa: E402

RENDER = ROOT / "build" / "release" / "Tools" / "zygote_reverb_render.exe"
OUT = ROOT / "Research" / "Reports" / "generated"
FS = 48000
ALGORITHMS = ["Room", "Chamber", "Hall", "Cathedral", "Plate", "Ambience"]


def render(name: str, seconds: float, **params) -> tuple[np.ndarray, np.ndarray, dict]:
    OUT.mkdir(parents=True, exist_ok=True)
    wav = OUT / f"{name}.wav"
    args = [str(RENDER), str(wav), "--fs", str(FS), "--seconds", f"{seconds:.3f}"]
    args += [f"{k}={v}" for k, v in params.items()]
    info = json.loads(subprocess.run(args, check=True, capture_output=True, text=True).stdout)
    fs, data = wavfile.read(wav)
    assert fs == FS
    wav.unlink()  # keep the repository light; numbers go to validation.json
    return data[:, 0].astype(np.float64), data[:, 1].astype(np.float64), info


def measure(left: np.ndarray, right: np.ndarray) -> dict:
    mono = left + right
    r = metrics.iso3382(mono, FS)
    bands = metrics.band_decay_times(mono, FS, centres=(125.0, 250.0, 500.0, 1000.0, 2000.0, 4000.0, 8000.0))
    k0 = metrics.onset_index(mono)
    early = mono[k0 : k0 + int(0.30 * FS)]
    eta = metrics.echo_density(early, FS, window_ms=20.0)
    t_ned = next((i / FS for i, v in enumerate(eta) if v >= 0.9), float("nan"))
    r.update({
        "bandT30": {str(int(c)): v for c, v in bands.items()},
        "nedTime09": t_ned,
        "iaccEarly": metrics.interchannel_correlation(left, right, FS, 0.0, 0.080),
        "iaccLate": metrics.interchannel_correlation(left, right, FS, 0.080, None),
    })
    return r


def main() -> None:
    results = {"flat": [], "bands": []}
    # 1. Broadband decay accuracy and structure per model (flat decay across bands).
    for a, name in enumerate(ALGORITHMS):
        for size in (25, 50, 75):
            for t60 in (0.6, 2.0, 5.0):
                l, r, info = render(f"{name}_{size}_{t60}", 1.6 * t60 + 0.8, algorithm=a, size=size, decay=t60,
                                    lowDecay=1.0, highDecay=1.0, preDelay=0, dry=-60, wet=0, modulation=0)
                m = measure(l, r)
                m.update({"algorithm": name, "size": size, "t60": t60, "lines": info["lines"]})
                results["flat"].append(m)
                print(f"{name:10s} size {size:3d} T60 {t60:4.1f}: T30 {m['T30']:.3f} EDT {m['EDT']:.3f} "
                      f"C80 {m['C80']:+.1f} lines {info['lines']} NED0.9 {m['nedTime09']*1000:.0f} ms "
                      f"IACC {m['iaccEarly']:.2f}/{m['iaccLate']:.2f}", flush=True)

    # 2. Frequency-dependent decay: requested T60 per band vs measured octave-band T30.
    for name, low, high in (("Hall", 2.0, 0.5), ("Room", 1.5, 0.4), ("Plate", 1.0, 0.8)):
        a = ALGORITHMS.index(name)
        l, r, info = render(f"bands_{name}", 2.0 * 2.0 * max(low, 1.0) + 0.8, algorithm=a, size=50, decay=2.0,
                            lowDecay=low, highDecay=high, lowCross=250, highCross=4000, preDelay=0, dry=-60, wet=0,
                            modulation=0)
        m = measure(l, r)
        m.update({"algorithm": name, "t60Mid": 2.0, "lowRatio": low, "highRatio": high})
        results["bands"].append(m)
        print(f"bands {name}: " + ", ".join(f"{k} Hz {v:.2f}" for k, v in m["bandT30"].items()), flush=True)

    (OUT / "validation.json").write_text(json.dumps(results, indent=1))
    print("wrote", OUT / "validation.json")


if __name__ == "__main__":
    main()
