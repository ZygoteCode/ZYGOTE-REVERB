"""Markdown tables for docs/VALIDATION.md from Research/Reports/generated/validation.json."""
from __future__ import annotations

import json
import pathlib

ROOT = pathlib.Path(__file__).resolve().parents[2]
data = json.loads((ROOT / "Research" / "Reports" / "generated" / "validation.json").read_text())

print("| Modello | Dim. | T60 richiesto | Linee | T30 | errore | EDT | C80 | D50 | NED ≥ 0,9 | IACC early | IACC late |")
print("|---|---|---|---|---|---|---|---|---|---|---|---|")
for m in data["flat"]:
    err = 100.0 * (m["T30"] - m["t60"]) / m["t60"]
    print(f"| {m['algorithm']} | {m['size']} % | {m['t60']:.1f} s | {m['lines']} | {m['T30']:.3f} s | {err:+.1f} % | "
          f"{m['EDT']:.2f} s | {m['C80']:+.1f} dB | {m['D50']:.2f} | {m['nedTime09']*1000:.0f} ms | {m['iaccEarly']:.2f} | {m['iaccLate']:.2f} |")
print()
print("| Modello | Basse ×, alte × | " + " | ".join(f"{c} Hz" for c in data["bands"][0]["bandT30"].keys()) + " |")
print("|---|---|" + "---|" * len(data["bands"][0]["bandT30"]))
for m in data["bands"]:
    target = []
    for c in m["bandT30"].keys():
        f = float(c)
        t = m["t60Mid"] * (m["lowRatio"] if f < 250 else (m["highRatio"] if f > 4000 else 1.0))
        target.append(t)
    cells = [f"{v:.2f} s" for v in m["bandT30"].values()]
    print(f"| {m['algorithm']} | {m['lowRatio']}×, {m['highRatio']}× | " + " | ".join(cells) + " |")
