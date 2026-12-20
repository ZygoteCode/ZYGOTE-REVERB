# Changelog

All notable changes to ZYGOTE REVERB are documented here. The project follows [Semantic Versioning](https://semver.org/); dates are ISO 8601.

## [0.3.0] - 2026-12-20

EQ system and intelligent controls.

### Added
- **Parametric EQs** at five places in the signal flow — input, early reflections, late tail, delay / ping-pong and output — with 8 bands each: bell, low / high shelf, 12 and 24 dB/oct low / high cut with resonance, notch, band pass and tilt; per-band stereo mode (stereo, mid, side, left, right); smoothed, click-free changes. The bands are state-variable filters with exactly the RBJ cookbook response.
- **Graphic EQs** on the input and on the wet output: 10, 15 or 31 ISO bands, ±6 / ±12 / ±18 dB, stereo modes. The bands are designed together (least squares on the band interaction matrix), so the response follows the sliders: within 1.0 dB at the band centres and 1.25 dB between them at ±12 dB, at 44.1–192 kHz.
- **Decay EQ inside the late network**: ten octave decay-time multipliers (×0.25–×4) and two parametric decay bands on top of the three-band decay, realised by every delay line's own attenuation filters (not an output EQ) with a stability guard.
- **Feedback EQ** (3 bands) inside the delay and ping-pong loops; the feedback is limited from the loop's peak gain, so boosts can never make a loop run away.
- **Modulation EQ**: chorus and flanger modulation depth below a crossover (Linkwitz-Riley split in the chorus; the flanger blends its classic comb with one that leaves the bass unflanged — at 100 % both are exactly as in 0.2).
- **Unified EQ display** (new EQ tab): the frequency responses of every EQ in their node colours with draggable band handles (drag for frequency and gain, mouse wheel for Q, double-click to add or remove a band); side / right bands drawn as a dashed second curve; the decay EQ in its own pane as the T60 multiplier the late network actually achieves.
- **EQ panel** with a page per location, graphic sliders, decay sliders, the modulation EQ and the tail analysis.
- **Intelligent controls** (SMART panel, with live gain-reduction meters):
  - **reverb ducking**, broadband, keyed by the input or by the new **sidechain input** (mono or stereo, off by default), ducking the whole wet bus, the reverb nodes or only the late field (the default);
  - **transient guard**: attacks feed the reverb softer, sustained sounds are untouched (zero latency);
  - **vocal clarity**: de-esser on the reverb feed and a low-mid tamer on the wet bus, both keyed by the signal they process;
  - **adaptive damping**: a dynamic cut of one band of the wet while it rings above balance;
  - **Freeze Modulation**: a frozen tail also stops its pitch modulation.
- **Spectral tail analysis**: renders the current setting off the audio thread and lists persistent resonances (frequency, intensity, decay time against the neighbourhood, persistence, confidence); one click turns a finding into a late-EQ cut or a decay band; findings are marked in the EQ display.
- **49 new factory presets** built on these features — **250 presets** in total.
- 373 parameters (parametric and graphic EQs, decay EQ, intelligent controls, modulation EQ); all neutral by default, so sessions and presets from 0.2 sound exactly the same.
- Tools: the UI snapshot tool takes parameter overrides, an EQ page and a tail analysis; the CPU benchmark measures the EQ system and the intelligent controls (`--eq-smart`).

### Changed
- Node EQs are part of the routing graph's stability analysis (a boost inside a cycle raises that node's gain bound).
- The VST3 exposes a second, optional input bus (sidechain); it is inactive unless the host enables it.
- Parameter table footer and documentation regenerated (552 parameters).

### Known limitations
- Near Nyquist at 44.1 / 48 kHz the parametric bands follow the bilinear (RBJ) response, which compresses high bells compared with the analog prototype; matched filters are planned.
- Graphic EQ accuracy is best within ±12 dB; at ±18 dB the error between band centres reaches about 3 dB.
- The tail analysis runs on request (not continuously) and does not include the convolution node.
- Some hosts feed a silent sidechain, a copy of the input or the plug-in's own output; a silent or missing sidechain is reported, the other two cannot be told apart from a real key.
- Ducking defaults and intelligent-control thresholds follow published practice and the plug-in's own tests; no published listening-test thresholds exist for several of them.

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
