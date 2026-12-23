# Changelog

All notable changes to ZYGOTE REVERB are documented here. The project follows [Semantic Versioning](https://semver.org/); dates are ISO 8601.

## [0.6.0] - 2026-12-23

A new network for the tail — dense from its first milliseconds and more even than noise, in every model — and controls that move without clicks.

### Sound (engine "Current"; "Classic 0.5", "Classic 0.4" and "Classic 0.3" keep the earlier sounds)
- **New late reverb.** A closed chain of all-pass layers replaces the feedback network with one mixing matrix. In a matrix network a few resonances are always excited far more than the others, whatever their number; in the chain they all sound equally loud. Its outputs are read with complementary (Golay) signs, which cancel the comb filtering that several taps on one line always leave behind. Spectral spread of the tail, all models, early reflections included: 5.2 to 5.5 dB (Gaussian noise: 5.5 dB; v0.5: 5.8 to 6.3 dB).
- **Dense at once.** The echo density of noise is reached 3 to 8 ms after the onset (v0.5: 7 to 95 ms).
- **Nothing comes back.** Largest repetition within the tail: 0.03 to 0.06 at the factory settings (v0.5: 0.06 to 0.14; noise of the same colour: 0.04 to 0.05). A sound crosses the whole chain, 0.7 to 2.7 seconds of delays, before it returns to where it entered.
- **Every octave fades steadily.** Every all-pass loses its own share of the decay at every frequency, the input diffusers included, and every output tap follows lows and highs as well as mids. A strongly damped octave no longer falls in steps, not even with 8 lines.
- **Exact level.** The energy of the tail is proportional to the decay time within 0.2 dB, from 0.15 to 8 seconds. Long decays in small models (Room, Plate, Ambience above 4 s) are therefore louder than in v0.5, which lost up to 4 dB there.
- **Freeze keeps the level** that was sounding, within 1 dB. With short decays it used to drop by up to 3.5 dB.
- **Walls that scatter.** *Wall Diffusion* has new diffusers, different for left and right, and is on by default: no slap, no flutter. The tail takes half as much of the early reflections as before.
- **Pre-delay without a loss of treble.** A time that fell between two samples dulled the tail by up to 1.3 dB at 8 kHz and 6 dB at 16 kHz.
- **Hybrid convolution** continues the response with the new network.
- **Less work.** *Standard* density needs about 40 % fewer operations per sample than the v0.5 network, which silently used 32 lines (counted, not timed).

### Click-free controls
- Every control now moves along a curve without corners. EQ bands, filters, reflections and the whole late network no longer slide their coefficients: a finished second version is built and faded in within 30 ms. While a control keeps moving (automation, an LFO) the fades follow it without a gap.
- A jump of any single parameter on a sounding tone (1488 tried): 1478 stay below −100 dB; in v0.5 all but three stayed below −60 dB. Three of the rest are the output protection doing its job at +24 dB, the other seven lie between −93 and −100 dB.
- A jump of the pre-delay no longer bends the pitch. LFOs change their rate, shape and phase without a restart. *Glide* starts and lands softly.

### Changed
- **Sessions and user presets saved by v0.5 load with the Classic 0.5 engine**, bit-identical to v0.5.0 as long as no control moves (checked on its 335 factory presets and 160 random settings), and keep the defaults of that version. Choose *Current* to get the new sound; the level stays within 1 dB, except for long decays in small models (see above).
- New defaults: *Wall Diffusion* 100 % (was 0 %), EARLY → TAIL 15 % (was 30 %).
- *Density* means what it says: 8, 16 or 32 lines. Sixteen are enough at any decay time.
- The factory library uses the new engine, with every level measured again.
- *Sound Engine* has one more entry. Values stored in sessions and presets stay valid; host automation written on this selector must be redrawn.

### Fixed
- **Delay and ping-pong can no longer run away while their settings change.** With high feedback and a boosting feedback EQ, every change of *Freeze*, of a cut or of a band pushed the loop above unity for a moment; repeated changes (an LFO, automation) let it grow without end. The loop gain now follows what the path can take at every single sample.
- *Bass Mono* fully on: the level of the mono part alternated between 1 and 0.999 from sample to sample (an error at −66 dB). Corrected in every engine.
- Ping-pong: a delay time that moved slowly was followed in small jumps.
- *Reverse* could stay silent for up to two seconds when it was switched on after the delay time had been shortened.
- What is set while the host is stopped applies from the first sample; it used to fade in from the setting before.

### Measuring
- The comparison bench also measures how even the tail is in time, and its repetition without the influence of tone. A train of separate echo bursts can have a smoother average spectrum than noise; these numbers tell it from a tail.

## [0.5.0] - 2026-12-22

A tail without metallic ringing, two impulse responses computed from physics, vintage converters, a modulation matrix, surround up to 9.1.6, undo and A/B, CLAP and LV2, and an English manual.

### Sound (engine "Current"; "Classic 0.4" and "Classic 0.3" keep the earlier sounds)
- **No metallic ringing in small rooms and plates.** The delays of the whole loop now add up to more than one mode per hertz. Spectral spread of the tail (5.57 dB for noise, higher when single resonances stand out): 5.9–6.3 dB in every model, was up to 10.3 dB in Ambience and 8.2 dB in Plate. Build-up, decay times and level are unchanged.
- **Hybrid convolution without the dip** where the algorithmic tail takes over: within −1.0 to +1.3 dB of the full convolution around the split, was −4.2 to +2.4 dB.
- **Decay EQ** within 4.7 % of the requested decay on the rendered sound in the worst case (was 6.2 % in the same test).
- **Graphic EQ at ±18 dB** within 0.35 dB at the band centres and 0.30 dB between them (was up to 2.9 dB).
- **High cut of 24 dB/octave** within 0.4 dB of the analogue prototype up to 20 kHz at 48 kHz and 1.0 dB at 44.1 kHz (was 0.6 and 1.7 dB).
- **One pre-delay**: the tail's share of the early reflections got the pre-delay twice, so with a long one the tail began a second time (at 250 ms, half a second after the sound, up to 4 dB more). Now it comes once.
- **Click-free controls**: in a scan of all 1129 single-parameter jumps on a sounding tone, none is louder than −60 dB above the tone's own band any more (v0.4: 120 were, 5 above −30 dB). The two pre-delays glide on purpose. With the new switches on, 359 more: a gate that snaps open (−50 dB) and two others just above.

### Added
- **Motion**: a tail that keeps moving without detuning. The feedback matrix turns; no delay changes, so pitch stays put.
- **Tone Correction** (Jot): long decays in one band no longer make that band louder.
- **Early reflections**: six microphone patterns with angle, and walls that scatter instead of mirroring.
- **Decay bands in dB per second**, and **Adaptive Decay**: the adaptive damping can shorten the decay of a ringing band instead of only lowering its level.
- **Vintage Digital**: the converters of an early digital reverb around the reflections and the tail — their own clock (4–40 kHz, can be modulated), 6–16 bits with gain ranging, fold-over. A model of the technique, not of a unit.
- **Gated reverb** with input or wet key, drawn in the SHAPE panel.
- **Physical Plate** (IR source): a steel plate computed mode by mode from its physics, about 17 000 modes at the default size and 33 600 at the largest.
- **Room Designer** (IR source): a room from its dimensions and materials — Eyring decay per octave, mirror images with ten materials, scattering, and a diffuse field with the level, density and stereo coherence that room acoustics predicts.
- **MATCH REVERB TO IR**: sets the algorithmic decay, in ten octaves, to that of the loaded response. Tested on the reverb itself with a known decay EQ, it finds every octave from 63 Hz to 8 kHz within 11 %.
- **Repeat Pitch**: delay repeats transposed again at every pass, −24 to +24 semitones, in time and unable to run away.
- **Modulation matrix**: two LFOs and the input envelope, six slots, on the continuous controls including EQ bands, sends and the A/B Morph (not on those an impulse response is built from).
- **Right-click menu** on every control: reset, modulate with an LFO or the envelope, and the host's own entries (automation, MIDI learn).
- **Undo and redo**, **A/B compare** with a continuous, automatable **Morph** between the two settings.
- **MIDI**: notes freeze the tail (hold or toggle), a controller drives the Morph.
- **Surround and immersive layouts** up to 9.1.6 (VST3), with levels for centre, surrounds and heights.
- **Assistant**: listens for eight seconds, names the kind of source and proposes a setting with its reasons, including a small EQ that leaves room for the source. Explicit rules, nothing learned, nothing sent.
- **Graphical routing editor**: drag from effect to effect.
- **Preset search** with tags, **Wet Lock**, **IR browser** with tags and quick audition, impulse responses by **drag and drop**.
- A help text on every control.
- **Spectrum** of input, wet and output; **correlation meters**; **Bass Mono** for the wet signal; **tempo-synced pre-delay**; third-order Lagrange reads for the delays.
- **Resizable window**, 70 to 200 %.
- **Rest on silence**: once the input is silent and the tail has died away the plug-in uses no CPU at all, and wakes with the first sample.
- **CLAP and LV2** versions besides the VST3 and the standalone.
- **54 factory presets** (335 in total, new *Vintage Digital* category) and an English [user manual](docs/USER_MANUAL.md) with a [reference of every control](docs/CONTROL_REFERENCE.md).

### Changed
- The library uses the new engine; the 281 earlier presets carry individually measured level trims.
- **Sessions and user presets saved by v0.4 load with the Classic 0.4 engine**, bit-identical to v0.4.0 (checked on all of its 281 factory presets) as long as no control moves; older ones with Classic 0.3. While a control moves, every engine uses the new click-free transitions.
- *Sound Engine*, *IR Source* and *IR Source B* have more entries. Values stored in sessions and presets stay valid; host automation written on these selectors must be redrawn.
- IR analysis: a noise floor in a recording no longer lengthens the measured decay times.
- On its own panel an effect's name is left out of the labels, so none is cut off any more.

### Fixed
- The routing preset *Experimental Network* was described as guaranteed stable but no longer was since v0.4 (a more careful bound of the tail). Its loop is a little weaker now, and a test checks every routing preset with every engine.
- Audio blocks longer than the host had announced no longer lose the sidechain and the bypass fade.
- Low-Mid and adaptive-damping cuts no longer drop out for an instant when their frequency or width changes.
- Moving *Mod Crossover* clicked in the chorus and, with the low depth down, in the flanger.
- Closing the plug-in's window with a preset dialog open could crash the host.
- After a change of sample rate, the low-mid tamer and the adaptive damping kept the time constants of the old one.
- Hybrid mode gave a tail to responses of a few milliseconds.
- Saving a preset under the name of another one asks first. The star of an edited preset is still there when the window opens again.
- A damaged value in a session (not a number) falls back to its default.

### Known limits
- The surround reverb is a stereo engine with decorrelated outputs, not one reverb per speaker.
- No formal listening tests have been made, and the plug-in has not been tested in every DAW.

## [0.4.0] - 2026-12-21

A new sound engine, new algorithms, and about half the CPU.

### Sound (engine "Current"; the previous sound stays available as "Classic 0.3")
- **Denser, less metallic tail without modulation**: delays inside the mixing matrix (scattering) and four output taps per delay line. The strongest repetition in the tail drops from 0.10–0.20 to 0.03–0.05 (normalised autocorrelation); a medium hall reaches full echo density in 17 ms instead of 64 ms.
- **Tail onset**: large spaces no longer build up slowly. For a set decay of 2 s the early decay time is 1.8–1.9 s in Hall (was 2.1–2.4 s) and 1.8–2.2 s in Cathedral (was 2.6–3.7 s).
- **Wider early reflections** in large rooms: left/right similarity (IACC) 0.10–0.15 in Hall and Cathedral, was 0.58–0.83.
- **Decay EQ precision**: within 4 % of the requested decay times on the rendered sound with modulation (was up to 12 %). Modulation no longer shortens the decay of the top octaves (a new passive interpolator; −43 % at 16 kHz before).
- **EQ filters matched to their analogue prototypes**: at 44.1 kHz bells stay within about 1 dB up to 20 kHz (was up to 8 dB), high cuts within about 1 dB (was up to 27 dB).
- **Hybrid convolution**: ten-band decay and level matching, and an IR window that closes exactly as fast as the tail builds up. Early decay time within 7 % of the full convolution in nine of ten measured cases (was 2–21 % too short).

### Added
- **Decay slopes**: up to three decay rates at once, as in coupled rooms. **Draw the decay by hand** in the new SHAPE panel: the drawing is fitted with up to three slopes and the curve shown is what the reverb really does.
- **Shimmer**: pitch-shifted recirculation (−24 to +24 semitones) inside the late network. It never adds energy, so it cannot run away.
- **Spring Tank**: an impulse response computed from the physics of a helical wire (decay, echo time, transition frequency, 1–3 springs, wash). Not a model of a specific unit.
- **Reverse delay**, and five laws for **delay-time changes**: Crossfade, Glide, Tape (inertia, one octave of bend at most), Jump, Hold.
- **Freeze modes**: Freeze, Infinite (keeps adding the input, with a level governor), Near-Infinite (90 s), Kill Input.
- **IR Morph** between any two IR sources: levels and decay times in between, one slope — not a crossfade of two spaces.
- **Continuous tail analysis**: of the setting (again whenever it changes) or of the tails really heard when the input falls silent. The convolution node is now included.
- **31 factory presets** for the new functions (281 in total, new *Spring* category).

### Changed
- **CPU**, same machine and signal, alternating runs (44.1 kHz, one core): default hall 4.1 → 2.5 %, every EQ and intelligent control on 14.2 → 5.6 %; at 192 kHz everything on 63 → 24 %, a 10 s stereo IR 44 → 9.5 %. SSE2 and AVX2 code paths give identical samples.
- Convolution partitions scale with the sample rate; large FFTs are computed in slices, so no block carries a whole one.
- The 250 earlier presets move to the new engine with individually measured level trims.
- **Sessions and user presets saved with earlier versions load with the Classic 0.3 engine** and keep their sound. One detail differs in both engines: the network's output rows have fixed signs, which changes the fine structure of the tail, not its level, decay or density.
- *IR Source* has one more entry and *Time Change* three more. Values stored in sessions and presets stay valid; host automation written on these two selectors must be redrawn.

### Fixed
- Moving or automating the decay EQ could cost 0.7–1.3 ms in one audio block. The design now advances one delay line at a time.
- The tail length reported to the host ignored the decay EQ (3.0 s reported for a 9.9 s tail). It now follows the decay EQ, slopes, freeze modes, resonant feedback, the last delay tap and the nodes that are really routed. Capture and tail analysis no longer cut long tails.
- The DECAY display ignored the decay EQ.
- Capture and tail analysis rendered with the intelligent controls on: with the transient guard at 12 dB the captured IR was 12 dB too quiet. A frozen setting was captured as silence.
- **The convolution went silent when the host activated the plug-in again** (a new buffer size, an export) until an IR control was moved. The IR now stays, and offline rendering waits for the IR of its sample rate.
- **A narrow boost in the feedback EQ could make the delay or ping-pong grow without limit** (for example +24 dB at Q 18): the feedback limit missed peaks narrower than its frequency grid. The same guard is fixed for the decay EQ inside the late network and for the stability report.
- **Audio dropouts with short buffers when bypassing or switching a node off**: tens of megabytes of delay memory were cleared in one block; now a slice per block.
- **Clicks when moving controls.** Every parameter was made to jump while a tone was playing: 52 of 1087 jumps clicked louder than −30 dB relative to the signal in v0.3.0 (the worst at −10 dB: chorus delay, diffuser, wow), 3 do now (instant 48 dB jumps of an EQ band). Size, algorithm, density, decay, modulation, chorus, flanger, wow, diffusion, wet cuts and ducking now fade or glide. The first repeat after a bypass no longer clicks either.
- A ping-pong stage added while playing repeated old audio left in its delay line.
- Changing the stereo mode of a graphic EQ while playing left it bypassed until a slider moved.
- A new IR that arrived during an IR crossfade cut the fade off with a jump.
- A parametric EQ switched off and on again started with old filter state.
- Parameters missing from an older session now get their defaults instead of whatever the instance was set to before.

### Known limits
- Hybrid mode has a 1–3 dB dip in the 10 ms where its tail begins.
- No formal listening tests have been made, and the plug-in has not been tested in every DAW.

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
