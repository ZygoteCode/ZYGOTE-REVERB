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


def _load_targets() -> list[str]:
    """Parameter IDs a modulation slot can move, in the order of its target number."""
    text = (ROOT / "docs" / "PARAMETERS.md").read_text(encoding="utf-8").split("## Modulation targets", 1)[1]
    found = re.findall(r"(\d+) `([^`]+)`", text)
    assert [int(n) for n, _ in found] == list(range(len(found)))
    return [pid for _, pid in found]


SPECS = _load_specs()
TARGETS = _load_targets()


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


# v0.6: half as much of the early reflections in the tail (it was 30 %), which the new network fills by itself
REVERB = routes(("in", "er", 100), ("in", "late", 100), ("er", "late", 15), ("er", "out", 100), ("late", "out", 100))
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


# --- v0.3: EQ system and intelligent controls (docs/EQ.md, docs/SMART.md) ---------------------------
EQ_SLOTS = {"in": "In", "er": "Er", "late": "Late", "dly": "Dly", "out": "Out", "fb": "Fb"}
ISO = [20, 25, 31.5, 40, 50, 63, 80, 100, 125, 160, 200, 250, 315, 400, 500, 630, 800, 1000, 1250, 1600, 2000, 2500,
       3150, 4000, 5000, 6300, 8000, 10000, 12500, 16000, 20000]
OCTAVES = [31.5, 63, 125, 250, 500, 1000, 2000, 4000, 8000, 16000]
GEQ_SIZES = {10: "10 Bands", 15: "15 Bands", 31: "31 Bands"}


def band(n: int, kind: str, freq: float, gain: float = 0.0, q: float | None = None, stereo: str = "Stereo") -> dict:
    """One parametric band (n = 1 .. 8, feedback EQ 1 .. 3). Q defaults to 1 for bell, notch and
    band pass, 0.707 otherwise, so a band whose default type differs never inherits a wrong Q."""
    if q is None:
        q = 1.0 if kind in ("Bell", "Notch", "Band Pass") else 0.707
    return {"n": n, "type": kind, "freq": float(freq), "gain": float(gain), "q": float(q), "stereo": stereo}


def eq(slot: str, *bands: dict) -> dict:
    sid = "eq" + EQ_SLOTS[slot]
    p = {sid + "On": True}
    for b in bands:
        base = f"{sid}B{b['n']}"
        p.update({base + "On": True, base + "Type": b["type"], base + "Freq": b["freq"], base + "Gain": b["gain"],
                  base + "Q": b["q"], base + "Stereo": b["stereo"]})
    return p


def geq(slot: str, size: int, sliders: dict, rng: str = "12 dB", stereo: str = "Stereo") -> dict:
    """Graphic EQ: sliders {ISO frequency: percent of the range}; only the slots of the chosen grid."""
    sid = "geq" + {"in": "In", "out": "Out"}[slot]
    p = {sid + "Bands": GEQ_SIZES[size], sid + "Range": rng, sid + "Stereo": stereo}
    for f, percent in sliders.items():
        i = ISO.index(f)
        used = (i % 3 == 2) if size == 10 else ((i % 2 == 1 and i < 30) if size == 15 else True)
        if not used:
            raise ValueError(f"{f} Hz is not a slot of the {size}-band grid")
        p[f"{sid}S{i + 1:02d}"] = float(percent)
    return p


def decay_eq(scales: dict | None = None, b1: tuple | None = None, b2: tuple | None = None) -> dict:
    """Decay EQ: octave T60 multipliers {centre: x} and parametric decay bands (freq, q, x)."""
    p = {}
    for f, x in (scales or {}).items():
        p[f"decEq{OCTAVES.index(f) + 1:02d}"] = float(x)
    for i, b in enumerate((b1, b2)):
        if b is not None:
            f, q, x = b
            p.update({f"decB{i + 1}On": True, f"decB{i + 1}Freq": float(f), f"decB{i + 1}Q": float(q), f"decB{i + 1}Scale": float(x)})
    return p


def duck(rng: float, thresh: float = -24.0, attack: float = 5.0, hold: float = 50.0, release: float = 300.0,
         source: str = "Input", target: str = "Late") -> dict:
    return {"duckRange": rng, "duckThresh": thresh, "duckAttack": attack, "duckHold": hold, "duckRelease": release,
            "duckSource": source, "duckTarget": target}


def guard(amount: float, sensitivity: float = 50.0, recovery: float = 80.0) -> dict:
    return {"tgAmount": amount, "tgSensitivity": sensitivity, "tgRecovery": recovery}


def clarity(deess: float = 0.0, deess_freq: float = 6000.0, mud: float = 0.0, mud_freq: float = 300.0) -> dict:
    return {"clrDeEss": deess, "clrDeEssFreq": deess_freq, "clrMud": mud, "clrMudFreq": mud_freq}


def damping(depth: float, freq: float = 2500.0, q: float = 1.0, sensitivity: float = 50.0, attack: float = 20.0,
            release: float = 300.0) -> dict:
    return {"adDepth": depth, "adFreq": freq, "adQ": q, "adSensitivity": sensitivity, "adAttack": attack, "adRelease": release}


def modeq(crossover: float = 300.0, low_depth: float = 100.0) -> dict:
    return {"modXover": crossover, "modLowDepth": low_depth}


# --- v0.4: spring tank, IR morph, shimmer, decay slopes, freeze modes, reverse (docs/FDN_THEORY.md,
# docs/CONVOLUTION_ENGINE.md, docs/MODULATION.md) ----------------------------------------------------
def spring(decay: float = 2.2, echo: float = 42.0, tone: float = 4200.0, springs: int = 3, wash: float = 50.0, **node) -> dict:
    return {**conv("Spring Tank", **node), "sprDecay": decay, "sprEcho": echo, "sprTone": tone, "sprCount": springs, "sprWash": wash}


def morph(to: str, amount: float) -> dict:
    return {"convSourceB": to, "convMorph": amount}


def shimmer(amount: float, semitones: int = 12, tone: float = 7000.0) -> dict:
    return {"shimAmount": amount, "shimPitch": semitones, "shimTone": tone}


def slopes(second: tuple, third: tuple | None = None) -> dict:
    """Further decay slopes as (time relative to the decay, level in dB relative to the first)."""
    p = {"slopes": "Double" if third is None else "Triple", "slope2Time": second[0], "slope2Level": second[1]}
    if third is not None:
        p.update({"slope3Time": third[0], "slope3Level": third[1]})
    return p


def frozen(mode: str) -> dict:
    return {"freeze": True, "freezeMode": mode}


# --- v0.5: vintage converters, physical IR sources, gate, tail motion, room microphones, tempo pre-delay,
# decay rates, adaptive decay, modulation matrix (docs/CHARACTER.md, docs/CONVOLUTION_ENGINE.md,
# docs/FDN_THEORY.md, docs/MODULATION.md) -----------------------------------------------------------
def vintage(clock: float = 24000.0, bits: int = 12, alias: float = 25.0) -> dict:
    return {"vinOn": True, "vinRate": clock, "vinBits": bits, "vinAlias": alias}


def steel(size: float = 50.0, decay: float = 3.5, damping: float = 4000.0, pickups: float = 70.0, **node) -> dict:
    """A steel plate computed mode by mode (IR source "Physical Plate")."""
    return {**conv("Physical Plate", **node), "plSize": size, "plDecay": decay, "plDamping": damping, "plWidth": pickups}


def designed(width: float, length: float, height: float, walls: str, floor: str, ceiling: str, distance: float = 40.0, **node) -> dict:
    """A room computed from its shape in metres and its materials (IR source "Room Designer")."""
    return {**conv("Room Designer", **node), "rdWidth": width, "rdLength": length, "rdHeight": height, "rdWalls": walls,
            "rdFloor": floor, "rdCeiling": ceiling, "rdDistance": distance}


def gate(hold: float, release: float, threshold: float = -40.0, key: str = "Input") -> dict:
    return {"gateOn": True, "gateHold": hold, "gateRelease": release, "gateThreshold": threshold, "gateKey": key}


def motion(amount: float, rate: float | None = None) -> dict:
    """Tail movement without detuning (the rate is Mod Rate); it replaces the delay modulation."""
    return {"motion": amount, "modulation": 0.0, **({} if rate is None else {"modRate": rate})}


def mics(pattern: str, angle: float = 45.0, scatter: float = 100.0) -> dict:
    return {"erMicPattern": pattern, "erMicAngle": angle, "erScatter": scatter}


def pre_note(note: str) -> dict:
    return {"preDelaySync": True, "preDelayDiv": note}


def decay_rates(b1: tuple, b2: tuple | None = None) -> dict:
    """Parametric decay bands as (freq, q, change of the decay rate in dB/s)."""
    p = {"decBandUnit": "Decay Rate"}
    for i, b in enumerate((b1, b2)):
        if b is not None:
            p.update({f"decB{i + 1}On": True, f"decB{i + 1}Freq": float(b[0]), f"decB{i + 1}Q": float(b[1]), f"decB{i + 1}Rate": float(b[2])})
    return p


def adaptive_decay(depth: float, freq: float, q: float = 0.8, sensitivity: float = 60.0, attack: float = 30.0, release: float = 500.0) -> dict:
    return {**damping(depth, freq, q, sensitivity, attack, release), "adMode": "Decay"}


def lfo(n: int, shape: str = "Sine", rate: float = 0.2, note: str | None = None) -> dict:
    p = {f"lfo{n}Shape": shape, f"lfo{n}Rate": rate}
    if note is not None:
        p.update({f"lfo{n}Sync": True, f"lfo{n}Div": note})
    return p


def envelope(attack: float = 10.0, release: float = 300.0) -> dict:
    return {"envAttack": attack, "envRelease": release}


def mod(slot: int, source: str, target: str, amount: float) -> dict:
    """Slot 1 .. 6: source "LFO 1" / "LFO 2" / "Envelope" moves `target` (a parameter ID) by `amount` % of its range."""
    return {f"mod{slot}Src": source, f"mod{slot}Dst": TARGETS.index(target), f"mod{slot}Amt": float(amount)}
