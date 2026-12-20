# ZYGOTE REVERB

**An original reverb, delay, ping-pong, chorus and flanger processor built as one routable system — not five effects in a chain.**

ZYGOTE REVERB is a VST3 audio plug-in (Windows x64) written in C++20 with JUCE. Reverberation, repetitions, modulation and diffusion are nodes of a single engine; you decide which effect feeds which — serial, parallel, send/return or feedback — and every feedback loop is analysed for stability instead of being hidden behind a limiter.

![ZYGOTE REVERB v0.1](docs/images/zygote_reverb_ui_v0.1.png)

> **Version 0.1.0 — first release.** Everything listed under *Features* is implemented, tested and measured. Features of the specification that are not built yet are listed honestly under *Not yet implemented*.

## Features

### ZUSTE — Unified Spatial & Temporal Engine
- **Algorithmic reverb** on a feedback delay network (FDN) with 8, 16 or 32 modulated delay lines, orthogonal Hadamard/Householder feedback matrices and uncorrelated stereo outputs.
- **Decay EQ, not an output EQ (ZAEA):** low/mid/high decay times with adjustable crossovers, realised inside the network — every delay line loses exactly `60·m/(fs·T60(f))` dB per pass — so the tail darkens (or brightens) *as it decays*. The DECAY display draws the resulting T60(f) curve from the actual filters.
- **Six algorithm models:** Room, Chamber, Hall, Cathedral, Plate, Ambience. Each maps a few musical controls to the network structure; the line count rises automatically to respect Schroeder's modal-density rule, and the early-reflection window follows the perceptual mixing time of Lindau et al.
- **Early reflections from an image-source model** (shoebox room, two virtual microphones): real arrival times and levels per channel, absorption increasing with reflection order, click-free geometry automation.
- **Diffusion** controlled independently of decay, **modulation** that can be switched off, **freeze** (infinite, strictly stable sustain).

### Time and modulation effects
- **Delay:** stereo, mono or multi-tap; host-tempo sync (straight, dotted, triplet); clean crossfade or tape-like glide on time changes; filtered, saturated, diffused feedback with cross-feed; wow and flutter; ducking; freeze.
- **Ping-pong:** a ring of 2–4 stages, left/right-first or stereo input, asymmetry, width and a mono-compatibility control (constant-power to linear pan law — no polarity tricks).
- **Chorus:** 1–8 voices with multi-phase, detuned LFOs plus seeded random movement (reproducible, not periodic).
- **Flanger:** classic and true through-zero, feedback with polarity, stereo phase.
- **Diffuser** node for smearing any route.

### ZUEIM — Unified Effect Interaction Matrix
- Seven nodes (early, tail, delay, ping-pong, chorus, flanger, diffuser) and **56 automatable sends**: any topology, including feedback cycles (reverb into delay into reverb...).
- Every graph is evaluated sample by sample with a fixed one-sample delay on back edges, so the output is **identical for any host buffer size**.
- **Stability analysis** with the small-gain theorem: each node reports a gain bound, and the spectral radius of the routing matrix decides whether a cycle is *guaranteed stable* (with its margin in dB) or *not guaranteed*. The GRAPH display shows the verdict live.
- **Cycle Guard** (back edges above +12 dBFS RMS) and **output protection** (above +6 dBFS) are idle — exactly transparent — in normal use, and always report when they act.
- Eight routing presets: Classic Serial, Parallel Space, Reverb Into Delay, Delay Into Reverb, Modulated Reverb, Stereo Feedback, Diffused Delay, Experimental Network.

### Workflow
- Editor in the ZYGOTE visual language (shared with [ZYGOTE COMP](https://github.com/ZygoteCode/ZYGOTE-COMP)): algorithm selector, DECAY / EARLY / GRAPH displays, routing matrix, module panels, in/wet/out meters, wet-bus correlation, Cycle Guard and protection status.
- **182 factory presets** in 15 categories (vocals, singing, rooms, halls, plates, chambers, ambient and cinematic, delay, ping-pong, chorus, flanger, hybrid, instruments, mastering and bus, experimental), each with a description, use case, expected result and limitations, all rendered and measured by the test suite.
- Zero latency, mono or stereo input, host automation of every parameter, versioned state and presets.

## Measured (v0.1.0)

From [docs/VALIDATION.md](docs/VALIDATION.md) (real engine, 48 kHz):

| Measure | Result |
|---|---|
| Decay accuracy (T30 vs. set T60, 2 s and 5 s, all 6 models, 3 sizes) | within ±1 % (JND: 5 %) |
| Per-band decay (centre of bands away from the crossovers) | within ~5 % |
| Late-tail interchannel correlation (IACC) | 0.01–0.09 in most cases |
| Echo density reaching 0.9 (normalised) | Plate 7–21 ms, rooms 24–79 ms, halls 91–288 ms |
| CPU, default Hall (16 lines), one core | 3.2 % at 44.1 kHz, 3.5 % at 48 kHz, 7.2 % at 96 kHz |
| CPU, all seven nodes on | 4.4 % at 44.1 kHz |
| Automated tests | 50 DSP test cases, 5 plug-in integration cases (all 182 presets rendered), 3 real VST3 hosting cases |

Known limits, also measured: in very large halls the early decay time exceeds the set T60 (late energy build-up), and the early field of large rooms is strongly correlated between channels. No comparison with commercial products has been made.

## Not yet implemented

Convolution and hybrid convolution/algorithmic reverb (designed: [docs/CONVOLUTION_ENGINE.md](docs/CONVOLUTION_ENGINE.md), planned for v0.2), multi-band and parametric/graphic decay and output EQs with a unified display, intelligent controls (tail ducking, transient preservation, adaptive damping, resonance detection), multi-slope and drawable decay curves, further algorithms (spring-inspired, gated, reverse, shimmer, nonlinear, modal — the modal and some spring approaches need a patent check first), duplicated nodes in the graph editor, macOS builds, and the full 250-preset library.

## Installation (Windows 10/11 x64)

1. Download `ZYGOTE-REVERB-v0.1.0-windows-x64-VST3.zip` from the [releases](https://github.com/ZygoteCode/ZYGOTE-REVERB/releases).
2. Copy the `ZYGOTE REVERB.vst3` folder to `C:\Program Files\Common Files\VST3\` (administrator rights required).
3. Rescan plug-ins in your host: **ZYGOTE REVERB** by ZygoteCode, category Fx | Reverb.

A standalone application is also provided. The binaries are not code-signed.

## Building from source

Requirements: Visual Studio 2022/2026 with the C++ workload (its bundled CMake and Ninja are used), Git, PowerShell.

```powershell
.\scripts\fetch_dependencies.ps1   # JUCE 9.0.7 and Catch2 v3.16.1 into External/
.\scripts\build.ps1                # Release build of the plug-in, tools and tests, then runs the tests
.\scripts\package_release.ps1      # release zips and SHA256SUMS in dist/
```

Measurement harness (Python 3.11): `Research/Python` (ISO 3382 metrics, echo density, correlation) with `validate_models.py`.

## Documentation

Architecture [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) · equations [docs/MATHEMATICAL_MODEL.md](docs/MATHEMATICAL_MODEL.md) · FDN [docs/FDN_THEORY.md](docs/FDN_THEORY.md) · routing and stability [docs/ROUTING.md](docs/ROUTING.md) · delay and modulation [docs/MODULATION.md](docs/MODULATION.md) · algorithms [docs/ALGORITHMS.md](docs/ALGORITHMS.md) · parameters [docs/PARAMETERS.md](docs/PARAMETERS.md) · presets [docs/PRESETS.md](docs/PRESETS.md) · measurements [docs/MEASUREMENTS.md](docs/MEASUREMENTS.md) and [docs/VALIDATION.md](docs/VALIDATION.md) · research [docs/RESEARCH.md](docs/RESEARCH.md) · roadmap [docs/DEVELOPMENT_ROADMAP.md](docs/DEVELOPMENT_ROADMAP.md). The technical documents are written in Italian.

## License

ZYGOTE REVERB is free software under the **GNU Affero General Public License v3.0** ([LICENSE](LICENSE)). JUCE is used under its AGPLv3 option; the VST3 SDK under MIT. Third-party notices: [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). No third-party impulse responses are included.

Part of the ZYGOTE family of plug-ins by [ZygoteCode](https://github.com/ZygoteCode).
