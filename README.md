# ZYGOTE REVERB

**An original reverb, delay, ping-pong, chorus and flanger processor built as one routable system — not five effects in a chain.**

ZYGOTE REVERB is a VST3 audio plug-in written in C++20 with JUCE. Its goal is to treat reverberation, repetitions, modulation and diffusion as parts of a single, mathematically specified engine in which the user decides which effect feeds which, with feedback paths whose stability is analysed rather than hidden behind a limiter.

> **Status: early development (milestones M1–M2).** There is no plug-in binary yet. This README describes the goals and what exists today; features are listed as implemented only once they are built, tested and measured. Follow the [changelog](CHANGELOG.md) and the [roadmap](docs/DEVELOPMENT_ROADMAP.md).

## Architecture (planned)

| Component | Role |
|---|---|
| **ZUSTE** — ZYGOTE Unified Spatial & Temporal Engine | The DSP core: acoustic field (algorithmic FDN, convolution, hybrid, modal), temporal reflections (pre-delay, early reflections), spatial modulation (chorus, flanger, decorrelation), spectral evolution, output reconstruction |
| **ZAEA** — ZYGOTE Acoustic Evolution Architecture | How the sound evolves in time and frequency: per-band decay (a decay EQ that changes T60, distinct from an output EQ), multi-stage decay, density evolution, spectral evolution of the tail |
| **ZUEIM** — ZYGOTE Unified Effect Interaction Matrix | A processing graph between the effect nodes (early reflections, late tail, delay, ping-pong, chorus, flanger, diffusion, EQ) with serial, parallel, send/return and feedback routes, cycle detection and a stability analysis of every feedback loop |

The engineering rules of the project: no copied proprietary algorithms, no invented results, no hidden latency, no blocking operations or allocations in the audio callback, no unlicensed impulse responses, and no claim of quality without measurements.

## What exists today

- **Research (M1, in progress):** literature and user-complaint research on room acoustics, feedback delay networks, convolution, modulated delays, equalisation, routing stability and competing products (`docs/research/`).
- **DSP foundation (M2):** a JUCE-independent C++20 library (`Source/DSP`) with a radix-2 complex and real FFT, power-of-two delay lines with linear, cubic Hermite and 3rd-order Lagrange fractional reads, RBJ-cookbook biquads in double precision, TPT state-variable filters, exact-landing parameter smoothers, a seeded xoshiro128** generator and multi-shape LFOs with reproducible random modulation.
- **Tests:** Catch2 suite checking every block against closed-form references or naive algorithms (FFT vs. O(N²) DFT, interpolation error order, filter gains, stability over parameter grids, allocation-free processing).

## Building (Windows)

Requirements: Visual Studio 2022/2026 with the C++ workload (the bundled CMake and Ninja are used), Git, PowerShell.

```powershell
.\scripts\fetch_dependencies.ps1   # JUCE 9.0.7 and Catch2 v3.16.1 into External/
.\scripts\build.ps1                # Release build + tests
```

## License

ZYGOTE REVERB is free software under the **GNU Affero General Public License v3.0** ([LICENSE](LICENSE)). JUCE is used under its AGPLv3 option. Third-party notices will be listed in `THIRD_PARTY_NOTICES.md` with the first binary release.

Part of the ZYGOTE family of plug-ins by [ZygoteCode](https://github.com/ZygoteCode) — see also [ZYGOTE COMP](https://github.com/ZygoteCode/ZYGOTE-COMP).
