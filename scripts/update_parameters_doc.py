"""Replaces the generated part of docs/PARAMETERS.md (parameter table, counts, modulation targets) with the
output of zygote_reverb_paramdoc; the text before the table is written by hand and stays.

Run after a change of the parameters, with the tools built:
    .venv\\Scripts\\python.exe scripts\\update_parameters_doc.py
"""
from __future__ import annotations

import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def main() -> None:
    page = ROOT / "docs" / "PARAMETERS.md"
    text = page.read_text(encoding="utf-8")
    head = text[: text.index("| ID | Name | Type |")]
    tool = ROOT / "build" / "release" / "Tools" / "zygote_reverb_paramdoc.exe"
    table = subprocess.run([str(tool)], capture_output=True, text=True, check=True).stdout
    page.write_text(head + table.rstrip("\n") + "\n", encoding="utf-8", newline="\n")
    print(f"wrote {page}: " + next(line for line in table.splitlines() if " parameters (" in line))


if __name__ == "__main__":
    main()
