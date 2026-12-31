"""Generates docs/PRESETS.md from the factory JSON files and measures every preset through the real
engine (zygote_reverb_render): T30 and EDT of the plug-in output for a unit impulse with the dry
path removed, plus the routing-stability verdict reported by the engine.

Run:  .venv\\Scripts\\python.exe Resources\\Presets\\Authoring\\make_presets_doc.py
"""
from __future__ import annotations

import json
import subprocess
import sys
import tempfile
from collections import defaultdict
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import numpy as np
from scipy.io import wavfile

from presetlib import ROOT, SPECS

sys.path.insert(0, str(ROOT / "Research" / "Python"))
from zr import metrics  # noqa: E402

RENDER = ROOT / "build" / "release" / "Tools" / "zygote_reverb_render.exe"
FACTORY = ROOT / "Resources" / "Presets" / "Factory"
STATUS = {0: "no cycle", 1: "cycle, guaranteed", 2: "cycle, not guaranteed"}


def numeric(params: dict) -> list[str]:
    args = []
    for k, v in params.items():
        s = SPECS[k]
        if s["kind"] == "choice":
            v = s["choices"].index(v)
        elif s["kind"] == "bool":
            v = 1 if v else 0
        args.append(f"{k}={v}")
    return args


def measure(params: dict) -> tuple[float, float, int]:
    p = dict(params)
    p["dry"] = -60.0
    p["freeze"] = False  # frozen presets are measured on the tail they hold, not as infinite
    p["dlyFreeze"] = False
    p["ppFreeze"] = False
    seconds = min(1.6 * float(p["decay"]) + 2.0, 50.0)
    if p.get("onConv"):
        seconds = max(seconds, 13.0 if p.get("convMode") == "Convolution" else 1.6 * 6.0 * float(p["convTailDecay"]) + 2.0)
    with tempfile.TemporaryDirectory() as tmp:
        wav = Path(tmp) / "ir.wav"
        out = subprocess.run([str(RENDER), str(wav), "--seconds", f"{seconds:.2f}"] + numeric(p), check=True,
                             capture_output=True, text=True).stdout
        info = json.loads(out)
        _, data = wavfile.read(wav)
    mono = data[:, 0].astype(np.float64) + data[:, 1].astype(np.float64)
    if np.max(np.abs(mono)) < 1e-9:
        return float("nan"), float("nan"), info["stability"]
    r = metrics.iso3382(mono, 48000)
    return r["T30"], r["EDT"], info["stability"]


def main() -> None:
    presets = [json.loads(f.read_text(encoding="utf-8")) for f in sorted(FACTORY.rglob("*.json"))]
    by_cat: dict[str, list] = defaultdict(list)
    for p in presets:
        by_cat[p["category"]].append(p)
    lines = ["# ZYGOTE REVERB — Libreria di preset", "",
             "Generato da `Resources/Presets/Authoring/make_presets_doc.py`. Ogni preset è un file JSON versionato",
             "(`schema: zygote-reverb-preset`, `schemaVersion: 5`) con nome, categoria, descrizione, caso d'uso",
             "(*intendedSource*), risultato previsto (*intendedResult*), limiti (*limitations*), autore, versione e",
             "**tutti** i parametri (algoritmo, decadimento, EQ, tempi e sincronizzazione, stereo, grafo di routing",
             "completo con le 72 mandate e gli interruttori degli 8 nodi). I valori mancanti in un file prendono il default;",
             "le scelte sono salvate per nome. Bypass, Cycle Guard e protezione d'uscita non fanno parte dei preset.", "",
             "## Validazione", "",
             "- Lo script di authoring valida ogni valore contro tipi, range e scelte della specifica dei parametri.",
             "- Il test d'integrazione carica ogni preset nel plug-in reale e lo rende (burst di rumore a −12 dBFS e",
             "  coda): uscita finita, sotto il tetto di protezione, e routing aciclico o stabile garantito dal bound",
             "  del piccolo guadagno — tranne *Chaotic Feedback*, che lo dichiara nei suoi limiti.",
             "- I preset di convoluzione usano solo IR generate dal plug-in (velvet noise, molla, piastra, stanza): nessuna",
             "  IR registrata o di terzi è referenziata o distribuita. Il test d'integrazione attende la costruzione dell'IR",
             "  prima del rendering.",
             "- I preset della v0.3 usano il sistema EQ (decay EQ, feedback EQ, EQ grafici e parametrici, modulation",
             "  EQ) e i controlli intelligenti. I preset con ducking da sidechain sono misurati senza chiave: il",
             "  ducking ripiega sull'ingresso, come nel plug-in quando nessun sidechain è collegato.",
             "- Tutta la libreria usa il motore *Current*. I preset delle versioni precedenti erano bilanciati con il motore",
             "  di allora: `measure_levels.py` misura la differenza di livello del wet (burst di rumore, pesatura K, *Classic 0.3*",
             "  per i preset fino alla v0.3, *Classic 0.4* e *Classic 0.5* per quelli delle due versioni dopo) e la compensa preset per",
             "  preset (`level_trims.json`, da −4,0 a +2,0 dB, media −0,34 dB).",
             "- I preset della v0.4 usano molla, shimmer, delay al contrario, modi di cambio tempo, pendenze del",
             "  decadimento, modi di freeze e morphing di IR; quelli della v0.5 convertitori d'epoca, gate, piastra e stanza",
             "  da leggi fisiche, Motion, microfoni direzionali, pareti diffondenti, pre-delay a tempo, bande in dB/s,",
             "  Adaptive Decay, matrice di modulazione, bassi in mono e ripetizioni intonate. Dalla v0.6 le pareti di tutti i preset",
             "  diffondono e la coda riceve metà delle riflessioni di prima. La colonna T60 riporta il",
             "  decadimento della prima pendenza; T30/EDT misurano la curva intera.",
             "- Le colonne T30/EDT sotto sono misurate su questa build (impulso, solo wet, freeze disattivato per la",
             "  misura). Per i preset di delay, chorus e flanger senza coda riverberante le misure non sono",
             "  significative e sono omesse. Per le IR non esponenziali (gated, reverse, nonlinear, bloom) T30/EDT",
             "  descrivono la curva di Schroeder misurata, non un decadimento esponenziale.", "",
             f"**{len(presets)} preset** in {len(by_cat)} categorie (obiettivo della specifica: 250 preset originali).",
             ""]
    with ThreadPoolExecutor(5) as pool:  # the renderer runs in its own process
        measured = dict(zip([(p["category"], p["name"]) for p in presets], pool.map(lambda p: measure(p["parameters"]), presets)))
    for cat in by_cat:
        lines += [f"## {cat} ({len(by_cat[cat])})", "", "| Preset | Descrizione | Uso | Algoritmo | T60 impostato | T30 misurato | EDT | Routing |",
                  "|---|---|---|---|---|---|---|---|"]
        for p in sorted(by_cat[cat], key=lambda x: x["name"]):
            prm = p["parameters"]
            algorithmic = prm.get("onLate") or prm.get("onEarly")
            convolution = prm.get("onConv")
            reverb_on = algorithmic or convolution
            t30, edt, status = measured[(cat, p["name"])]
            t30s = f"{t30:.2f} s" if reverb_on and np.isfinite(t30) else "—"
            edts = f"{edt:.2f} s" if reverb_on and np.isfinite(edt) else "—"
            parts = []
            if algorithmic:
                parts.append(prm["algorithm"])
            if convolution:
                parts.append(("Hybrid" if prm["convMode"] == "Hybrid" else "Conv") + " · " + prm["convSource"]
                             + (f" > {prm['convSourceB']} {prm['convMorph']:.0f} %" if prm.get("convMorph", 0) > 0 else "") + (" (rev.)" if prm["convReverse"] else ""))
            alg = " + ".join(parts) if parts else "—"
            if algorithmic:
                dec = f"{prm['decay']:.2f} s"
            elif convolution and prm["convMode"] == "Hybrid":
                dec = f"IR × {prm['convTailDecay']:.2f}"
            elif convolution:
                dec = "IR"
            else:
                dec = "—"
            lines.append(f"| **{p['name']}** | {p['description']} | {p['intendedSource']} | {alg} | {dec} | {t30s} | {edts} | {STATUS[status]} |")
            if status == 2:
                print(f"{cat:24s} {p['name']:28s} {STATUS[status]}", flush=True)
        lines.append("")
    (ROOT / "docs" / "PRESETS.md").write_text("\n".join(lines) + "\n", encoding="utf-8", newline="\n")
    print(f"wrote docs/PRESETS.md: {len(presets)} presets in {len(by_cat)} categories")


if __name__ == "__main__":
    main()
