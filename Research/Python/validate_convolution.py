"""Convolution and hybrid validation through the real engine (zygote_reverb_render).

1. Exactness and zero latency: a random stereo IR is written to a WAV file, rendered through the
   CONV node (unit impulse in, wet only) and compared sample by sample with the IR after the
   plug-in's own processing (onset trim, 20 ms raised-cosine fade, unit-energy normalisation).
2. Hybrid match: for the five natural built-in IRs, full convolution against hybrid (80 ms split):
   broadband T30 / EDT, octave-band T30 (125 Hz, 1 kHz, 8 kHz) and the late energy after 100 ms
   (split + fade) per octave band.
3. Figure: energy decay curves of convolution and hybrid for the Velvet Hall IR
   (docs/images/conv_hybrid_edc.png).

Prints Markdown tables for docs/VALIDATION.md.

Run:  .venv\\Scripts\\python.exe Research\\Python\\validate_convolution.py
"""
from __future__ import annotations

import json
import subprocess
import sys
import tempfile
from pathlib import Path

import numpy as np
from scipy.io import wavfile

sys.path.insert(0, str(Path(__file__).resolve().parent))
from zr import metrics  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
RENDER = ROOT / "build" / "release" / "Tools" / "zygote_reverb_render.exe"
FS = 48000
BASE = ["onEarly=0", "onLate=0", "onConv=1", "snd_in_er=0", "snd_in_late=0", "snd_er_out=0", "snd_late_out=0",
        "snd_er_late=0", "snd_in_conv=100", "snd_conv_out=100", "dry=-60", "wet=0"]
NATURAL = [(1, "Velvet Room"), (2, "Velvet Hall"), (3, "Velvet Cathedral"), (4, "Velvet Plate"), (5, "Dark Velvet Chamber")]
BANDS = (125.0, 1000.0, 8000.0)


def render(args: list[str], seconds: float, ir: Path | None = None) -> tuple[np.ndarray, dict]:
    with tempfile.TemporaryDirectory() as tmp:
        wav = Path(tmp) / "out.wav"
        cmd = [str(RENDER), str(wav), "--seconds", f"{seconds:.3f}"] + (["--ir", str(ir)] if ir else []) + BASE + args
        info = json.loads(subprocess.run(cmd, check=True, capture_output=True, text=True).stdout)
        _, data = wavfile.read(wav)
    return data.astype(np.float64), info


def exactness() -> dict:
    rng = np.random.default_rng(3)
    n = int(1.5 * FS)
    h = 0.3 * rng.standard_normal((n, 2)) * np.exp(-6.9 * np.arange(n) / n)[:, None]
    h[0, :] = 1.0  # onset at sample 0: nothing is trimmed
    with tempfile.TemporaryDirectory() as tmp:
        path = Path(tmp) / "ir.wav"
        wavfile.write(path, FS, h.astype(np.float32))
        out, _ = render(["convSource=0"], 2.0, path)
    expected = h.astype(np.float32).astype(np.float64)
    fade = int(round(0.020 * FS))
    expected[n - fade:, :] *= (0.5 + 0.5 * np.cos(np.pi * (np.arange(fade) + 1) / fade))[:, None]
    expected /= np.sqrt(np.max(np.sum(expected ** 2, axis=0)))
    err = np.max(np.abs(out[:n] - expected))
    beyond = np.max(np.abs(out[n:]))
    peak_ref = np.max(np.abs(expected))
    return {"maxError": float(err), "errorDbRePeak": float(20 * np.log10(err / peak_ref)), "afterIr": float(beyond),
            "firstOutputSample": int(np.argmax(np.abs(out[:, 0]) > 0)), "irSamples": n}


def late_energy(x: np.ndarray, centre: float, t0: float) -> float:
    i0 = int(t0 * FS)
    return float(sum(np.sum(metrics.octave_band(x[:, c], FS, centre)[i0:] ** 2) for c in range(2)))


def hybrid_match() -> tuple[list[dict], dict]:
    rows, curves = [], {}
    for src, name in NATURAL:
        conv, ic = render([f"convSource={src}", "convMode=0"], 12.0)
        hyb, ih = render([f"convSource={src}", "convMode=1", "convSplit=80"], 12.0)
        mc, mh = conv.sum(axis=1), hyb.sum(axis=1)
        rc, rh = metrics.iso3382(mc, FS), metrics.iso3382(mh, FS)
        bc = metrics.band_decay_times(mc, FS, centres=BANDS)
        bh = metrics.band_decay_times(mh, FS, centres=BANDS)
        delta = [10 * np.log10(late_energy(hyb, f, 0.10) / late_energy(conv, f, 0.10)) for f in BANDS]
        rows.append({"ir": name, "T30": (rc["T30"], rh["T30"]), "EDT": (rc["EDT"], rh["EDT"]),
                     "bandT30": [(bc[f], bh[f]) for f in BANDS], "lateEnergyDeltaDb": delta,
                     "matchErrorDb": ih["conv"]["matchErrorDb"], "tailGain": ih["conv"]["tailGain"]})
        if name == "Velvet Hall":
            curves = {"conv": metrics.edc_db(mc), "hybrid": metrics.edc_db(mh)}
    return rows, curves


def figure(curves: dict) -> None:
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt

    t = np.arange(len(curves["conv"])) / FS
    fig, ax = plt.subplots(figsize=(7.2, 3.6), dpi=150)
    fig.patch.set_facecolor("#15171b")
    ax.set_facecolor("#1d2026")
    ax.plot(t, curves["conv"], color="#a8dc6a", lw=1.8, label="Convolution (whole IR)")
    ax.plot(t, curves["hybrid"], color="#62c6e4", lw=1.4, ls="--", label="Hybrid (IR to 80 ms + matched FDN tail)")
    ax.axvline(0.08, color="#a3aab5", lw=0.8, alpha=0.7)
    ax.text(0.09, -6, "split 80 ms", color="#a3aab5", fontsize=8)
    ax.set_xlim(0, 4.0)
    ax.set_ylim(-70, 2)
    ax.set_xlabel("Time (s)", color="#e8eaee")
    ax.set_ylabel("Energy decay (dB)", color="#e8eaee")
    ax.set_title("Velvet Hall IR: Schroeder energy decay curves", color="#e8eaee", fontsize=10)
    ax.tick_params(colors="#a3aab5")
    for side in ax.spines.values():
        side.set_color("#32373f")
    ax.grid(color="#32373f", lw=0.6)
    leg = ax.legend(frameon=False, fontsize=8)
    for text in leg.get_texts():
        text.set_color("#e8eaee")
    fig.tight_layout()
    out = ROOT / "docs" / "images" / "conv_hybrid_edc.png"
    fig.savefig(out, facecolor=fig.get_facecolor())
    print(f"wrote {out.relative_to(ROOT)}")


def main() -> None:
    ex = exactness()
    print("## Exactness and latency (random 1.5 s stereo IR, WAV -> CONV node)\n")
    print(f"- max |error| = {ex['maxError']:.3e} ({ex['errorDbRePeak']:.1f} dB re. peak); output after the IR: "
          f"{ex['afterIr']:.1e}; first output sample: {ex['firstOutputSample']} (0 = zero latency)\n")
    rows, curves = hybrid_match()
    print("## Hybrid against full convolution (80 ms split)\n")
    print("| IR | T30 conv / hybrid | EDT conv / hybrid | T30 125 Hz | T30 1 kHz | T30 8 kHz | late energy Δ 125 / 1k / 8k |")
    print("|---|---|---|---|---|---|---|")
    for r in rows:
        bands = " | ".join(f"{c:.2f} / {h:.2f} s" for c, h in r["bandT30"])
        delta = " / ".join(f"{d:+.2f}" for d in r["lateEnergyDeltaDb"])
        print(f"| {r['ir']} | {r['T30'][0]:.2f} / {r['T30'][1]:.2f} s | {r['EDT'][0]:.2f} / {r['EDT'][1]:.2f} s | {bands} | {delta} dB |")
    print()
    figure(curves)


if __name__ == "__main__":
    main()
