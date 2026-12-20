# Changelog

All notable changes to ZYGOTE REVERB are documented here. The project follows [Semantic Versioning](https://semver.org/); dates are ISO 8601.

## [0.2.0] - 2026-12-20

Convolution and hybrid reverb.

### Added
- **Convolution node (CONV)** in the routing graph: zero-latency, non-uniformly partitioned convolution (64-tap direct head, FFT segments of 64 / 512 / 4096 samples) with the multiply-accumulate work and the FFTs of the large segments spread over each block period; mono, stereo and true-stereo IRs (both 4-channel orders); IRs up to 10 s at any sample rate; seamless IR changes (warm-up in a second slot, 50 ms crossfade, tail preserved).
- **Hybrid mode:** IR early part up to a split time (40–500 ms) with a raised-cosine handover to a 16-line FDN tail; tail decay from the IR's octave-band T30, tail level matched to the IR's late energy in three bands; real-time decay scale and tail level.
- **IR tools:** offline band-limited resampling (Kaiser-windowed sinc), onset trim, start, length, fade, reverse, unit-energy normalisation; analysis of T30, EDT, octave-band T30, echo-density mixing time and L/R correlation.
- **12 built-in synthetic IRs** (velvet noise, deterministic): Velvet Room / Hall / Cathedral / Plate, Dark Velvet Chamber, Gated Room / Hall, Reverse Swell / Long, Nonlinear Burst, Bloom Space, Sparse Grain.
- **IR loading** (WAV / AIFF / FLAC) on a background thread with a lock-free hand-off to the audio thread; the IR path is saved with the session and in user presets.
- **Capture:** renders the current algorithmic setting into a true-stereo IR file and loads it.
- **CONVOLUTION panel** with an IR display (envelope, hybrid split and fade, matched tail, analysis, gain bound).
- 15 parameters (convolution node) and 16 routing sends; routing presets *Convolution Space* and *Convolution Into Tail*.
- **19 factory presets** using the convolution node (201 in total).
- Tools: the offline renderer builds the convolution node (`--ir` for files); the CPU benchmark reports convolution cost and per-block peaks; `validate_convolution.py` measures accuracy and the hybrid match.

### Changed
- Routing graph: 8 nodes and 72 sends (existing parameter IDs unchanged).
- The small-gain stability analysis includes the convolution node, with an estimated peak gain of the IR.
- Host tail length includes the convolution node.

### Fixed
- `setSettings()` re-evaluated the late network's loop gain on a frequency grid for every host block (about 78 µs per block); now cached.
- Send parameters to the output were named "… > Input"; they are now "… > Output" (IDs unchanged, automation unaffected).

### Known limitations
- The hybrid tail's early decay time is 8–20 % shorter than the IR's; IRs that do not decay exponentially (gated, reverse, bloom) match less closely in hybrid mode.
- Very long true-stereo IRs at 192 kHz cost about half a CPU core (10 s); a larger partition size for long IRs is planned.
- No IR morphing yet; IR analysis has no noise-floor (Lundeby) truncation.
- Convolution is static: it has no modulation (use the hybrid mode for a moving tail).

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
