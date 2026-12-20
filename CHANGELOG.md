# Changelog

All notable changes to ZYGOTE REVERB are documented here. The project follows [Semantic Versioning](https://semver.org/); dates are ISO 8601.

## [0.1.0] - 2026-12-20

First public release.

### Added
- **Reverb engine (ZUSTE):** feedback delay network with 8/16/32 modulated lines (Hermite fractional reads), orthogonal Hadamard and Householder matrices, uncorrelated stereo outputs, input allpass diffusion, click-free freeze.
- **Decay EQ (ZAEA):** low/mid/high T60 with adjustable crossovers, realised as per-line attenuation filters (not an output EQ); contractivity checked on a frequency grid.
- **Algorithm models:** Room, Chamber, Hall, Cathedral, Plate, Ambience, with automatic line count from Schroeder's modal-density rule and early-reflection timing from the Lindau et al. perceptual mixing time.
- **Early reflections:** image-source model (shoebox room, two virtual microphones), order-dependent absorption, 30 ms crossfade of geometry changes.
- **Delay:** stereo, mono and multi-tap modes, tempo sync, crossfade or glide time changes, filtered/saturated/diffused feedback with cross-feed, wow and flutter, ducking, freeze.
- **Ping-pong:** 2–4 stage ring, left/right-first or stereo input, asymmetry, width, mono-compatibility pan law, freeze.
- **Chorus:** 1–8 voices, multi-phase detuned LFOs with seeded random modulation, feedback.
- **Flanger:** classic and through-zero modes, feedback with polarity, stereo phase.
- **Diffuser** node.
- **Routing graph (ZUEIM):** 7 nodes, 56 automatable sends, sample-by-sample evaluation (identical output for any buffer size), small-gain stability analysis with a live verdict, Cycle Guard, output protection, 8 routing presets.
- **Plug-in:** VST3 and standalone, mono/stereo input, zero latency, host tempo, soft bypass, versioned state, reported tail length.
- **Editor** in the ZYGOTE visual language: DECAY / EARLY / GRAPH displays, routing matrix, module panels, meters, status.
- **182 factory presets** in 15 categories with descriptions, use cases, expected results and limitations.
- **Measurement tools:** offline renderer, CPU benchmark, parameter-table generator, Python harness (ISO 3382 metrics, echo density, correlation), validation report.
- **Tests:** 50 DSP test cases, 5 plug-in integration cases (every factory preset loaded and rendered), 3 real VST3 hosting cases.
- **Documentation** (Italian): architecture, mathematical model, FDN theory, routing and stability, modulation, algorithms, parameters, presets, measurement protocol, validation report, research synthesis, convolution design.

### Known limitations
- No convolution or hybrid reverb yet (designed for v0.2).
- Three-band decay EQ only; no parametric/graphic EQs, no intelligent controls yet.
- Early decay time exceeds the set T60 in large halls; early reflections of large rooms are strongly correlated between channels (measured, see docs/VALIDATION.md).
- 182 of the 250 presets targeted by the specification; the missing ones need processing not implemented yet.
- Windows x64 only; binaries are not code-signed.
