"""Wet level of every earlier preset with the current engine against the engine it was made with.

The presets up to v0.3 were balanced by ear and by meter with the engine of v0.3, those of v0.4 with
the engine of v0.4. This script renders each of them (noise burst, dry signal off) with both engines and
writes the difference to level_trims.json; factory_presets.py adds it to their wet level, so the library
keeps its balance. With --new it prints the wet level of the v0.5 presets next to the median of the older
ones instead.

Run after a change of the engine, with the render tool built:
    .venv\\Scripts\\python.exe Resources\\Presets\\Authoring\\measure_levels.py
"""
from __future__ import annotations

import json
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import numpy as np
from scipy.io import wavfile

import factory_presets as library
from make_presets_doc import RENDER, numeric


def energy(params: dict, **changes) -> float:
    p = dict(params, dry=-60.0, freeze=False, dlyFreeze=False, ppFreeze=False)
    p.update(changes)
    seconds = min(1.2 * float(p["decay"]) + 1.5, 14.0)
    with tempfile.TemporaryDirectory() as tmp:
        wav = Path(tmp) / "burst.wav"
        subprocess.run([str(RENDER), str(wav), "--seconds", f"{seconds:.2f}", "--input", "burst"] + numeric(p), check=True, capture_output=True)
        x = wavfile.read(wav)[1].astype(np.float64)
    return float(10.0 * np.log10(np.sum(x**2) + 1e-30))


def trim(job: tuple[int, dict]) -> tuple[str, float]:
    i, preset = job
    p = preset["parameters"]
    made_with = "Classic 0.3" if i < library.FIRST_V04 else "Classic 0.4"
    difference = energy(p, wet=0.0, engine=made_with) - energy(p, wet=0.0, engine="Current")
    return f"{preset['category']}/{preset['name']}", round(2.0 * difference) / 2.0


def main() -> None:
    with ThreadPoolExecutor(8) as pool:
        if "--new" in sys.argv:
            presets = library.build()
            levels = list(pool.map(lambda p: energy(p["parameters"]), presets))
            old = np.array(levels[: library.FIRST_V05])
            print(f"older presets: median {np.median(old):+.1f} dB, 10-90 % {np.percentile(old, 10):+.1f} .. {np.percentile(old, 90):+.1f} dB")
            for p, level in list(zip(presets, levels))[library.FIRST_V05:]:
                print(f"{level:+6.1f} dB  {p['category']:22s} {p['name']}")
            return
        trims = dict(pool.map(trim, enumerate(library.build(trims={})[: library.FIRST_V05])))
    library.TRIMS.write_text(json.dumps({k: v for k, v in sorted(trims.items()) if v != 0.0}, indent=1) + "\n", encoding="utf-8")
    values = np.array(list(trims.values()))
    print(f"{len(values)} presets, trims {values.min():+.1f} .. {values.max():+.1f} dB, mean {values.mean():+.2f} dB")
    for name, v in sorted(trims.items(), key=lambda x: abs(x[1]))[-8:]:
        print(f"  {v:+.1f}  {name}")


if __name__ == "__main__":
    main()
