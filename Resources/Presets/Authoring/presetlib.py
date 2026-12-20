"""Building blocks for the ZYGOTE REVERB factory library (factory_presets.py).

Parameter defaults, types and choice names are read from docs/PARAMETERS.md, which is generated
from the plug-in's own parameter specification (Tools/ParamDoc): the authoring table can never
drift from the code. Helpers express intentions (a space, a delay, a route) and return plain
parameter dictionaries in natural units; choices are stored by name.
"""
from __future__ import annotations

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]

EXCLUDED = {"bypass", "cycleGuard", "protection"}  # session settings, never stored in presets
NODES = ["er", "late", "dly", "pp", "cho", "fla", "dif", "conv"]
SWITCH = {"er": "onEarly", "late": "onLate", "dly": "onDelay", "pp": "onPingPong", "cho": "onChorus",
          "fla": "onFlanger", "dif": "onDiffusion", "conv": "onConv"}


def _load_specs() -> dict:
    specs = {}
    for line in (ROOT / "docs" / "PARAMETERS.md").read_text(encoding="utf-8").splitlines():
        m = re.match(r"\| `([^`]+)` \| ([^|]*) \| (\w+) \| ([^|]*) \| ([^|]*) \| ([^|]*) \| ([^|]*) \|", line)
        if not m:
            continue
        pid, name, kind, rng, default, unit, group = (x.strip() for x in m.groups())
        spec = {"name": name, "kind": kind, "unit": unit, "group": group}
        if kind == "choice":
            spec["choices"] = [c.strip() for c in rng.split(" / ")]
            spec["default"] = default
        elif kind == "bool":
            spec["default"] = default == "on"
        else:
            lo, hi = re.match(r"([-\d.e+]+) \.\. ([-\d.e+]+)", rng).groups()
            spec["min"], spec["max"] = float(lo), float(hi)
            spec["default"] = float(default) if kind == "float" else int(float(default))
        specs[pid] = spec
    return specs


SPECS = _load_specs()


def defaults() -> dict:
    return {k: v["default"] for k, v in SPECS.items() if k not in EXCLUDED}


def validate(params: dict) -> None:
    for k, v in params.items():
        if k not in SPECS:
            raise KeyError(f"unknown parameter {k}")
        s = SPECS[k]
        if s["kind"] == "choice":
            if v not in s["choices"]:
                raise ValueError(f"{k}: '{v}' not in {s['choices']}")
        elif s["kind"] == "bool":
            if not isinstance(v, bool):
                raise ValueError(f"{k}: expected bool")
        else:
            if not (s["min"] - 1e-9 <= float(v) <= s["max"] + 1e-9):
                raise ValueError(f"{k}: {v} outside [{s['min']}, {s['max']}]")


# --- intentions -----------------------------------------------------------------------------------
ALG = {"room": "Room", "chamber": "Chamber", "hall": "Hall", "cathedral": "Cathedral", "plate": "Plate",
       "ambience": "Ambience"}
DENSITY = {8: "Eco (8 lines)", 16: "Standard (16 lines)", 32: "High (32 lines)"}


def space(alg: str, size: float, decay: float, low: float = 1.15, high: float = 0.6, pre: float = 20.0,
          diffusion: float = 70.0, modulation: float = 25.0, rate: float = 0.5, lines: int = 16,
          early: float = 0.0, tail: float = 0.0, shape: float = 50.0, distance: float = 40.0, spread: float = 50.0,
          damping: float = 9000.0, lowCross: float = 250.0, highCross: float = 4500.0, freeze: bool = False) -> dict:
    return {"algorithm": ALG[alg], "size": size, "decay": decay, "lowDecay": low, "highDecay": high, "preDelay": pre,
            "diffusion": diffusion, "modulation": modulation, "modRate": rate, "quality": DENSITY[lines],
            "earlyLevel": early, "lateLevel": tail, "earlyShape": shape, "earlyDistance": distance,
            "earlySpread": spread, "earlyDamping": damping, "lowCross": lowCross, "highCross": highCross,
            "freeze": freeze}


def out(dry: float = 0.0, wet: float = -8.0, width: float = 100.0, lowcut: float = 20.0, highcut: float = 20000.0,
        inp: float = 0.0, output: float = 0.0) -> dict:
    return {"dry": dry, "wet": wet, "width": width, "wetLowCut": lowcut, "wetHighCut": highcut, "inputGain": inp,
            "outputGain": output}


def routes(*edges) -> dict:
    """Edges (source, destination, percent); sources in/er/late/dly/pp/cho/fla/dif/conv, destinations
    er/late/dly/pp/cho/fla/dif/conv/out. Every send not listed is 0; a node is switched on when it
    appears in an edge."""
    p = {}
    for s in ["in"] + NODES:
        for d in NODES + ["out"]:
            if s == d or (s == "in" and d == "out"):
                continue
            p[f"snd_{s}_{d}"] = 0.0
    used = set()
    for s, d, level in edges:
        key = f"snd_{s}_{d}"
        if key not in p:
            raise KeyError(key)
        p[key] = float(level)
        for n in (s, d):
            if n in SWITCH:
                used.add(n)
    for n, sw in SWITCH.items():
        p[sw] = n in used
    return p


REVERB = routes(("in", "er", 100), ("in", "late", 100), ("er", "late", 30), ("er", "out", 100), ("late", "out", 100))
TAIL_ONLY = routes(("in", "late", 100), ("late", "out", 100))
EARLY_ONLY = routes(("in", "er", 100), ("er", "out", 100))


def delay(note_l: str = "1/8D", note_r: str | None = None, feedback: float = 35.0, sync: bool = True,
          ms_l: float = 375.0, ms_r: float | None = None, mode: str = "Stereo", cross: float = 0.0, lowcut: float = 120.0,
          highcut: float = 6500.0, drive: float = 0.0, diffusion: float = 0.0, wow: float = 0.0, flutter: float = 0.0,
          duck: float = 0.0, duck_thresh: float = -30.0, time_mode: str = "Crossfade", freeze: bool = False,
          taps=(0.0, 0.0, 0.0, 0.0)) -> dict:
    return {"dlyMode": mode, "dlySync": sync, "dlyDivL": note_l, "dlyDivR": note_r or note_l, "dlyTimeL": ms_l,
            "dlyTimeR": ms_r or ms_l, "dlyFeedback": feedback, "dlyCross": cross, "dlyLowCut": lowcut,
            "dlyHighCut": highcut, "dlyDrive": drive, "dlyDiffusion": diffusion, "dlyWow": wow, "dlyFlutter": flutter,
            "dlyDuck": duck, "dlyDuckThresh": duck_thresh, "dlyTimeMode": time_mode, "dlyFreeze": freeze,
            "dlyTap1": taps[0], "dlyTap2": taps[1], "dlyTap3": taps[2], "dlyTap4": taps[3]}


def pingpong(note: str = "1/8", feedback: float = 50.0, sync: bool = True, ms: float = 250.0, inp: str = "Left First",
             stages: int = 2, asym: float = 0.0, width: float = 100.0, mono: float = 0.0, lowcut: float = 150.0,
             highcut: float = 7000.0, diffusion: float = 0.0, mod: float = 0.0, freeze: bool = False) -> dict:
    return {"ppInput": inp, "ppStages": stages, "ppSync": sync, "ppTime": ms, "ppDiv": note, "ppAsym": asym,
            "ppFeedback": feedback, "ppWidth": width, "ppMono": mono, "ppLowCut": lowcut, "ppHighCut": highcut,
            "ppDiffusion": diffusion, "ppMod": mod, "ppFreeze": freeze}


def chorus(voices: int = 3, delay_ms: float = 14.0, spread: float = 6.0, depth: float = 2.5, rate: float = 0.35,
           shape: str = "Sine", randomness: float = 25.0, width: float = 100.0, feedback: float = 0.0) -> dict:
    return {"choVoices": voices, "choDelay": delay_ms, "choSpread": spread, "choDepth": depth, "choRate": rate,
            "choShape": shape, "choRandom": randomness, "choStereo": width, "choFeedback": feedback}


def flanger(mode: str = "Classic", manual: float = 2.0, depth: float = 80.0, rate: float = 0.25, shape: str = "Triangle",
            feedback: float = 0.0, mix: float = 100.0, phase: float = 90.0) -> dict:
    return {"flaMode": mode, "flaManual": manual, "flaDepth": depth, "flaRate": rate, "flaShape": shape,
            "flaFeedback": feedback, "flaMix": mix, "flaPhase": phase}


def diffuser(amount: float = 60.0, stages: int = 6, size: float = 18.0) -> dict:
    return {"difAmount": amount, "difStages": stages, "difSize": size}


def conv(source: str = "Velvet Hall", mode: str = "Convolution", level: float = 0.0, pre: float = 0.0, start: float = 0.0,
         length: float = 100.0, reverse: bool = False, lowcut: float = 20.0, highcut: float = 20000.0, width: float = 100.0,
         split: float = 80.0, tail_decay: float = 1.0, tail_level: float = 0.0) -> dict:
    """Convolution node with one of the built-in synthetic IRs (factory presets never reference
    files: the IR source names are the plug-in's own velvet-noise recipes)."""
    return {"convSource": source, "convMode": mode, "convLevel": level, "convPreDelay": pre, "convStart": start,
            "convLength": length, "convReverse": reverse, "convLowCut": lowcut, "convHighCut": highcut,
            "convWidth": width, "convSplit": split, "convTailDecay": tail_decay, "convTailLevel": tail_level}


CONV_ONLY = routes(("in", "conv", 100), ("conv", "out", 100))
