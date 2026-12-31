"""Writes the weights of the ear as a C++ source (Source/DSP/Analysis/Space/EarWeights.cpp).

    python export_ear.py ear.pt ../../../Source/DSP/Analysis/Space/EarWeights.cpp
"""
import pathlib
import sys

import numpy as np
import torch


def main(source, target):
    c = torch.load(source, map_location="cpu")
    w = {k: v.float().numpy() for k, v in c["net"].items()}
    blocks = 1 + max(int(k.split(".")[1]) for k in w if k.startswith("blocks."))
    dilations = c["dilations"]
    parts = []

    def linear(name):
        parts.append(w[name + ".weight"][:, :, 0].T.reshape(-1))  # [in][out]
        parts.append(w[name + ".bias"])

    linear("enter")
    for k in range(blocks):
        parts.append(w[f"blocks.{k}.time.weight"][:, 0, :].T.reshape(-1))  # [tap][channel]
        parts.append(w[f"blocks.{k}.time.bias"])
        linear(f"blocks.{k}.up")
        linear(f"blocks.{k}.down")
        parts.append(w[f"blocks.{k}.gain"].reshape(-1))
    linear("leave")
    x = np.concatenate(parts)
    h = x.astype(np.float16)
    assert np.isfinite(h).all()
    raw = h.astype("<f2").tobytes()
    raw += b"\0" * (-len(raw) % 8)
    words = np.frombuffer(raw, dtype="<u8")
    width, inner, kernel = w["enter.bias"].size, w["blocks.0.down.weight"].shape[1], w["blocks.0.time.weight"].shape[2]
    lines = ["// Written by Research/Python/space/export_ear.py: do not edit. The weights of the ear of \"Take the space\" (docs/SPACE.md section 5),",
             f"// {x.size} numbers in 16-bit floating point. Trained on material under CC0 1.0 and CC BY 4.0: see THIRD_PARTY_NOTICES.md.",
             '#include "DSP/Analysis/Space/EarWeights.h"', "", "namespace zygote::reverb::space", "{",
             f"extern const int kEarWidth = {width}, kEarInner = {inner}, kEarBlocks = {blocks}, kEarKernel = {kernel}, kEarPace = {c.get('pace', 1)};",
             f"extern const bool kEarListensTwice = {'true' if c.get('twice') else 'false'};",
             "extern const int kEarDilation[] = { " + ", ".join(str(d) for d in dilations) + " };",
             f"extern const std::uint64_t kEarData[{words.size}] = {{"]
    lines += ["    " + ", ".join(f"0x{v:x}u" for v in words[i:i + 8]) + "," for i in range(0, words.size, 8)]
    lines += ["};", "} // namespace zygote::reverb::space", ""]
    pathlib.Path(target).write_text("\n".join(lines), encoding="ascii", newline="\n")
    print(f"{x.size} weights, {len(raw) / 1024:.0f} KB, largest {np.abs(x).max():.2f}")


if __name__ == "__main__":
    main(*sys.argv[1:3])
