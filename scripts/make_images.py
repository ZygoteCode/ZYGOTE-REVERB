"""Pictures of the documentation, from the plug-in itself (zygote_reverb_ui_snapshot).

    .venv\\Scripts\\python.exe scripts\\make_images.py

docs/images/manual: the panels of the user manual (the panel alone, or the whole window); docs/images: the
pictures of the README.
"""
from __future__ import annotations

import pathlib
import re
import subprocess
from concurrent.futures import ThreadPoolExecutor

from PIL import Image

ROOT = pathlib.Path(__file__).resolve().parents[1]
SNAPSHOT = ROOT / "build" / "release" / "Tools" / "zygote_reverb_ui_snapshot.exe"
IMAGES = ROOT / "docs" / "images"
VERSION = re.search(r"VERSION\s+(\d+\.\d+)", (ROOT / "CMakeLists.txt").read_text(encoding="utf-8").split("project(")[1])[1]
PANEL = (0, 458, 1200, 800)  # the panel with its row of tabs
TARGETS = {name: number for number, name in re.findall(r"(\d+) `([^`]+)`", (ROOT / "docs" / "PARAMETERS.md").read_text(encoding="utf-8")
                                                      .split("## Modulation targets", 1)[1])}  # "modNDst=@id"

EQ = ["eqOutOn=1", "eqOutB2On=1", "eqOutB2Type=0", "eqOutB2Freq=350", "eqOutB2Gain=-5", "eqOutB2Q=1.1", "eqOutB6On=1", "eqOutB6Type=0",
      "eqOutB6Freq=3200", "eqOutB6Gain=3", "decEq03=0.7", "decEq04=0.6", "decEq08=1.4", "eqPage=4"]
SHAPE = ["gateOn=1", "gateHold=600", "vinOn=1", "shimAmount=30", "slopes=1"]
ROOM = ["4", "8", "-1", "0", "15", "onConv=1", "snd_in_conv=100", "snd_conv_out=100"]
# name, arguments, the panel alone?
PICTURES = [
    ("manual/window", ["0", "0"], False),
    ("manual/reverb", ["0", "0", "motion=40", "toneCorrection=1"], True),
    ("manual/shape", ["0", "1", *SHAPE], True),
    ("manual/early", ["1", "2", "erMicPattern=2", "erScatter=30"], True),
    ("manual/delay", ["4", "3", "onDelay=1", "dlyPitch=12"], True),
    ("manual/convolution", ROOM, True),
    ("manual/eq", ["3", "9", *EQ], False),
    ("manual/smart", ["4", "10", "duckRange=8", "duckTarget=0", "tgAmount=6", "clrDeEss=6", "adDepth=6"], True),
    ("manual/mod", ["0", "11", "mod1Src=1", "mod1Dst=@abMorph", "mod1Amt=40", "mod2Src=3", "mod2Dst=@vinRate", "mod2Amt=-25", "lfo1Rate=0.4"], True),
    ("manual/routing", ["2", "12", "2"], True),
    ("manual/output", ["4", "13", "bassMono=1"], True),
    ("manual/assistant", ["0", "0", "callOut=3"], False),
    (f"zygote_reverb_ui_v{VERSION}", ["4", "0"], False),
    ("ui_shape", ["0", "1", *SHAPE], False),
    ("ui_convolution", ROOM, False),
    ("ui_eq", ["3", "9", *EQ], False),
    ("ui_graph_routing", ["2", "12", "2"], False),
    ("ui_smart", ["4", "10", "duckRange=8", "duckTarget=0", "tgAmount=6", "clrDeEss=6", "adDepth=6"], False),
]


def make(picture) -> str:
    name, args, panel_alone = picture
    target = IMAGES / f"{name}.png"
    target.parent.mkdir(parents=True, exist_ok=True)
    args = [re.sub(r"@(\w+)", lambda m: TARGETS[m[1]], a) for a in args]
    subprocess.run([str(SNAPSHOT), str(target), *args], check=True, capture_output=True)
    if panel_alone:
        with Image.open(target) as im:
            cropped = im.crop(PANEL)
        cropped.save(target, optimize=True)
    return target.name


if __name__ == "__main__":
    with ThreadPoolExecutor(3) as pool:
        print("wrote", ", ".join(pool.map(make, PICTURES)))
