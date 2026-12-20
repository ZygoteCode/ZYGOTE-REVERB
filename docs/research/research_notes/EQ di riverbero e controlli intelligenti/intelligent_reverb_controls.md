# Intelligent reverb/delay controls for ZYGOTE REVERB: ducking (internal and external sidechain), transient preservation, vocal clarity, adaptive spectral damping, tail-resonance detection, freeze variants, user practice, patents

Research date: 2026-12-20. These notes extend `research_notes/Riverbero artificiale delay e modulazione/eq_routing_spatial_intelligent.md` (section 5, "Intelligent controls"). They focus on what that file left open. The following are already established there and are not re-proved here: onset detection functions (spectral flux, HFC, log-energy difference, Bello et al. 2005) with median-based adaptive thresholds; HPSS by median filtering (FitzGerald 2010); EDR (Jot 1992 via J. O. Smith); the 5 % T60 JND; colourless-FDN criteria (Dal Santo et al.); dynamic EQ on the wet keyed by the dry being safe because it is non-recursive; Pro-R 2 ducking exposing only a Range knob.

Evidence labels used on every claim:
- [PAPER] peer-reviewed or technical paper.
- [STANDARD] standard, or a secondary source quoting one.
- [VENDOR DOC] manual, product page, vendor blog, or a post by vendor staff (descriptions only, no internals).
- [PRACTICE] craft article in a magazine or by an educator (Sound On Sound, iZotope Learn, Production Expert and similar).
- [USER REPORT] forum post.
- [PATENT] patent record on Google Patents. Its status is Google's own assumption, not a legal conclusion, and nothing here is legal advice.
- [LORE] common claim with no primary source.
- [HYPOTHESIS] our own proposal or derivation, which needs validation.

"via search snippet" means the claim was read in a search-engine summary and the page itself was not fetched. Older material is marked with its year.

---

## 1. Reverb ducking: internal vs external sidechain (JUCE/VST3 bus behaviour), detector, threshold vs auto threshold, ratio vs range, time constants, whole wet vs late field only, broadband vs frequency-selective, separation from the dry level

### Takeaway
The practice literature yields only a few real numbers:
- Ratio about 2:1, and below 3:1.
- Attack from 0 to 20 ms.
- Release about 150 ms for a ducked vocal delay (SOS 2004), up to 600–700 ms for general ducking (SOS 2016).
- Gain reduction from "a couple of dB" up to 8–10 dB.

The strongest product signal is LiquidSonics' "Late" mode, which ducks only the late tail and leaves the early reflections and the VLF part untouched. Frequency-selective ducking is the other recurring recommendation.

The external sidechain must be optional, and the plug-in must not trust what arrives on it. Depending on the host, a sidechain with nothing routed delivers silence (VST3 spec), stale data (Ableton VST3, 2022 report), a copy of the main input (Logic AU, 2016 report), or channels with no key signal (Pro Tools AAX, 2016 report).

### Cited Findings
**External sidechain: JUCE and VST3 conventions and host behaviour**
- [VENDOR DOC] JUCE's bus-layout tutorial makes these points:
  - The third parameter of `withInput(...)` sets whether the bus starts enabled.
  - `AudioChannelSet::disabled()` creates a zero-channel set that marks a disabled bus. The tutorial's example of a disabled bus is a sidechain that is "not connected in a DAW".
  - The DAW can change a bus layout at any time. The plug-in can only accept or reject requested layouts.
  - Layouts are tested with the JUCE AudioPluginHost, which can enable and disable buses.
  - The tutorial gives no sidechain-specific `processBlock` code.
  — [JUCE tutorial](https://juce.com/tutorials/tutorial_audio_bus_layouts/)
- [VENDOR DOC] The VST3 FAQ says "a plug-in with a disconnected input bus will continue to receive default silence buffers". When deactivated buses are the last inputs or outputs, the host "do not need to provide associated AudioBusBuffers", so the plug-in must check bus counts. The FAQ's own activation tables are internally inconsistent: a deactivated index-1 aux bus is listed as "available". — [Steinberg VST3 FAQ: Processing](https://steinbergmedia.github.io/vst3_dev_portal/pages/FAQ/Processing.html)
- [VENDOR DOC, via search snippet] The VST3 `kDefaultActive` bus flag asks the host to activate a bus on instantiation. kMain buses must be listed before kAux buses. — [VST3 Multiple Dynamic I/O](https://steinbergmedia.github.io/vst3_dev_portal/pages/Technical+Documentation/Change+History/3.0.0/Multiple+Dynamic+IO.html). Since SDK 3.6.8 a plug-in can ask the host to activate a bus (IComponentHandlerBusActivation). — [VST3 3.6.8 page](https://steinbergmedia.github.io/vst3_dev_portal/pages/Technical+Documentation/Change+History/3.6.8/IComponentHandlerBusActivation.html)
- [VENDOR DOC, Steinberg staff post, 2021-04-23] `IComponent::activateBus` is called in the Setup Done state, before `setActive(true)`. — [Steinberg forum](https://forums.steinberg.net/t/when-is-activatebus-called-in-the-flow/713696)
- [USER REPORT, 2024-01-24, same thread] The SDK's AUv2 wrapper sets the channel buffer pointer to 0 for an inactive bus. Because `SetConnection()` is never called, aux buses can be marked active when they are not. — [Steinberg forum](https://forums.steinberg.net/t/when-is-activatebus-called-in-the-flow/713696)
- [USER REPORT, 2016-05-27; older] Logic (AU) with the sidechain set to "None" passes data identical to the main input. A plug-in cannot tell this apart from the user choosing the same track as its sidechain. Logic opens the sidechain in stereo whenever the main bus is stereo. JUCE changed from aliasing the main-bus pointers to copying the data. — [JUCE forum](https://forum.juce.com/t/sidechain-is-not-silent-as-expected-au-logic-x-10-2-2/17068/5)
- [USER REPORT, 2016-05; older] Pro Tools (AAX): `getBusBuffer` "always returns a buffer with one (or several) channels even if I select no SideChain". Pro Tools signals "no key input" per render call without suspending the plug-in. JUCE only changes bus arrangements while the plug-in is suspended, so exposing that signal would need an API change. — [JUCE forum](https://forum.juce.com/t/detect-disabled-sidechain/17677)
- [USER REPORT, 2022-05] Ableton Live (VST3) with nothing routed to the sidechain: the input held the plug-in's own output from the previous callback. The fix was to check `getTotalNumInputChannels` or the bus layout. A forum member advised: "If there are no active inputs, the AudioBuffer should only be written, and not read." — [JUCE forum](https://forum.juce.com/t/vst3-synth-in-ableton-sidechains-to-itself-when-no-sidechain-input-is-selected/51507)
- [USER REPORTS, via search snippets] Four further host issues:
  - AU: the sidechain bus is always enabled. The workaround is to sum the sidechain channels and fall back to the main bus if the sum is zero. — [JUCE forum 2024](https://forum.juce.com/t/how-to-detect-sidechain-in-au-plugins/61197)
  - Bitwig changed the bus configuration of an already-active plug-in; detect such changes in `processorLayoutsChanged`. — [JUCE forum](https://forum.juce.com/t/bitwig-vst3-preparetoplay-not-called-after-sidechain-activation/50883)
  - Acoustica 7 and Pyramix called `activateBus` after preparation, which breaks the spec, and a mono sidechain that arrived empty muted the track. — [JUCE forum](https://forum.juce.com/t/vst3-layout-validation-problem-with-acoustica7-and-pyramix-14/52620)
  - Studio One did not add the sidechain bus. — [JUCE forum](https://forum.juce.com/t/studio-one-input-buffer-not-matching-channel-config/18122)
- [VENDOR DOC] soothe2: main and sidechain inputs must arrive in sync, and the DAW handles bus delay compensation. The sidechain is used only when its icon is lit. — [soothe2 manual](https://oeksound.com/manuals/soothe2/)
- [VENDOR DOC, via search snippet] LiquidSonics added an external sidechain in the free updates Seventh Heaven Professional v1.5 and Cinematic Rooms Professional v1.3. Seventh Heaven gained ducking in v1.4 (Professional edition only); Illusion had it first, in v1.2. — [LiquidSonics (tag page; exact article not fetched)](https://www.liquidsonics.com/tag/seventh-heaven/)

**Practice values for ducking reverb and delay returns**
- [PRACTICE, SOS, M. Senior, Oct 2004; older] Ducking delay in the style of the TC 2290:
  - A compressor sits after the delay on its bus, which is 100 % wet. The vocal track is the sidechain.
  - Ratio 2:1, attack at its default of zero, release about 150 ms, Auto Gain off.
  - Threshold set for about 8–10 dB of gain reduction while the singer sings.
  — [SOS: Logic dynamics processing for reverb/delay](https://www.soundonsound.com/techniques/logic-dynamics-processing-reverbdelay)
- [PRACTICE, SOS, Larry the O, Jan 2016; older] General ducking with a compressor on the target submix:
  - Ratio about 2:1, attack about 15–20 ms, release "very slow, sometimes 600–700 ms" so gain does not rise in short pauses, about 1–2 dB of gain reduction.
  - Reverb and delay tails ducked by vocals: faster attack and release and often more gain reduction. No values are given, but "a couple of dB of ducking" can make a significant difference.
  - Vocals with many pauses can make ducking pump audibly, so automation may be better. Ducking suits long, fluid phrases.
  - Make the ducking detector less sensitive to low frequencies.
  — [SOS: Duck Tales](https://www.soundonsound.com/techniques/duck-tales)
- [VENDOR DOC, LiquidSonics, 2022-04-20] Seventh Heaven Professional ducking has Threshold, Ratio, Release, Trim and a gain-reduction meter. Attack, hold and range are not mentioned.
  - Threshold: set so the ducker "is just biting on the phrases".
  - Ratio: stay "below 3:1" unless the aim is a creative effect.
  - The feature is most valuable when "only ducking the reverb tail and leaving the reflections".
  — [LiquidSonics blog](https://www.liquidsonics.com/?p=54041)
- [PRACTICE, Production Expert, L. Goddard, 2022-10-16] Seventh Heaven Professional has a "Standard" ducking mode, which ducks VLF, early and late together "as many reverbs do", and a "Late" mode, which ducks only the late tail. The author's argument: ducking the whole reverb also removes the early-reflection spatial cues that give mono sources a place, while Late mode keeps them and still clears the tail. — [Production Expert](https://www.production-expert.com/production-expert-1/not-all-reverb-ducking-is-the-same-heres-why)
- [PRACTICE, SOS, P. White, Nov 2020] Put a compressor, or a gate with negative attenuation, after the reverb and key it from the dry source. Set attack and release by ear; no numbers are given. — [SOS: How to optimise your reverb treatments](https://www.soundonsound.com/techniques/how-optimise-your-reverb-treatments)
- [PRACTICE, via search snippets] Three further techniques:
  - iZotope: key sidechain compression on the reverb from the dry sound, so the reverb ducks while the dry plays and swells back when it stops. — [iZotope Learn](https://www.izotope.com/en/learn/essential-tips-for-mixing-reverb.html)
  - An Ableton forum user ducks before the reverb (the send) or after it (the return) and calls the pre-reverb option "cleaner". — [Ableton forum](https://forum.ableton.com/viewtopic.php?p=1825893)
  - Sage Audio: to keep a tempo-synced delay silent at the start of each phrase, set the compressor release to the delay time and use lookahead. — [Sage Audio](https://www.sageaudio.com/articles/timing-effects-like-a-pro)
- [VENDOR DOC, Waves staff, 2024-08] H-Reverb's Ducking mode works as follows:
  - It lowers the reverb "by a set amount" while the direct signal is above the threshold.
  - Attack and release are preset and "cannot be changed". A 2019 staff post mentions a "Recovery" knob, which conflicts with this.
  - Waves' advice for users with problems is to put a compressor after H-Reverb, keyed from the dry signal.
  — [Waves forum](https://forum.waves.com/t/h-reverb-ducking-question/682)

### Inferences
- [HYPOTHESIS] **Detector source selector**, a three-way choice:
  1. **Internal**: the plug-in input, taken before pre-delay. Mono-sum the detector, or take max(|L|,|R|).
  2. **External SC**: optional, initially disabled aux bus.
  3. **Auto**: use the external sidechain when it carries signal, otherwise fall back to internal.

  On an FX return the internal input is the sum of all sends. The external sidechain is the only way to duck the shared reverb from the lead vocal alone. On an insert or a 100 %-wet aux fed by one source, internal detection is enough.
- [HYPOTHESIS] **Robust sidechain handling in JUCE**, built only from the behaviours cited above:
  - Declare it with `BusesProperties().withInput("Input", stereo, true).withOutput("Output", stereo, true).withInput("Sidechain", stereo, false)`. This extrapolates the tutorial's pattern; it is not tutorial code.
  - In `isBusesLayoutSupported`, accept a sidechain that is disabled, mono or stereo.
  - Each block, the sidechain counts as **present** only if all of these hold:
    - (a) `getBus(true,1) != nullptr`;
    - (b) the bus is enabled;
    - (c) `getBusBuffer(buffer,true,1).getNumChannels() > 0`;
    - (d) its RMS exceeded −100 dBFS at least once in the last ~2 s;
    - (e) on AU, it is not a sample-exact copy of the main input. This test is optional: in Logic, a copy is harmless for ducking because it equals internal detection.
  - Never read the sidechain buffer when the active input channel count is zero, because of the Ableton stale-buffer report.
  - Show a "No sidechain signal" badge, and in Auto mode fall back to internal.
  - Re-evaluate in `processorLayoutsChanged`.
  - Add no lookahead; host PDC aligns the buses, per the soothe2 manual.
- [HYPOTHESIS; standard dynamics maths] **Detector and gain computer**, all in dB:
  - **Peak detector**: `e[n] = e[n−1] + (1−α)(|x[n]| − e[n−1])`, with `α = α_A` while rising and `α_R` while falling, and `α = exp(−1/(τ·fs))`.
  - **RMS detector**: `m[n] = α m[n−1] + (1−α) x²`, with `L = 10 log10(m + 1e−12)`.
  - **Optional frequency weighting** of the detector input: a high-pass around 100–150 Hz, so that plosives and low notes don't trigger it ("make ducking less sensitive to low frequencies", SOS 2016). No source gives a value for this cutoff.
  - **Auto threshold**: `T = L_lt − Δ`. `L_lt` is a gated slow RMS (τ ≈ 2–5 s, updated only while L > −60 dBFS). Δ is a "Sensitivity" control of 0–20 dB, defaulting to about 6–10 dB. This gives Pro-R-style one-knob operation: Range plus automatic threshold.
  - **Gain computer**: `GR* = min(Range, max(0, L − T)·(1 − 1/R))`. With R → ∞ it becomes pure range ducking (`GR* = Range` above threshold), which matches the Pro-R 2 and H-Reverb style. With finite R it behaves like the LiquidSonics, SOS 2004 and SOS 2016 setups. Expose "Range" (maximum dB) as the primary control and "Ratio" (1.5:1 to ∞) in the expert panel. A standard quadratic soft knee can be added: Giannoulis, Massberg & Reiss, JAES 2012 (not fetched in this session).
  - **Hold**: reload a counter of H samples whenever L > T. Release begins only when the counter reaches 0, which prevents the tail swelling inside short gaps between words.
  - **Gain smoothing in dB**: attack coefficient while GR* > GR, release coefficient while GR* < GR and hold = 0. Apply `wet × 10^(−GR/20)`.
- [HYPOTHESIS] **Defaults, revised with the sourced practice numbers.** This corrects the earlier unsourced proposal of attack 2–10 ms, hold 20–50 ms, release 200–400 ms, Range 0–24 dB.
  - **Attack**: 1–5 ms by default, range 0–50 ms. Sources span 0 ms (SOS 2004), "fast" (SOS 2025) and 15–20 ms (SOS 2016, general ducking).
  - **Hold**: 0–50 ms by default, range 0–500 ms. **No source gives a ducking hold.** The only holds found are 50 ms on a sibilance gate (SOS 2004) and about 250 ms on a gated reverb (SOS 2020).
  - **Release**: 150–300 ms by default for reverbs; for delays, tempo-sync it to the delay time (Sage Audio, snippet). Range 20 ms–2 s. Sources: ≈150 ms (SOS 2004, delay) and 600–700 ms (SOS 2016, general ducking).
  - **Range**: 6 dB by default, control span 0–24 dB. Practice spans 1–2 dB (SOS 2016) to 8–10 dB (SOS 2004).
  - **Ratio**: 2:1 when Ratio mode is used, with the cap below 3:1 recommended by LiquidSonics.
- [HYPOTHESIS] **Where to apply the duck gain** (three options, plus the frequency-selective mode below):
  - (a) **Late output only** (default). Multiply only the FDN/late-tank output; leave ER and the dry path untouched. This is LiquidSonics "Late" mode.
  - (b) **Whole wet**: ER plus late.
  - (c) **Injection**, i.e. the send into the tank. Because the tank is LTI, (c) reduces energy *entering* during the phrase: less build-up, but whatever entered still decays naturally and audibly *during* the phrase. (a) and (b) instead suppress the audible tail during the phrase and let the stored energy bloom in the gaps, which is the effect engineers describe. Option (c) matches the Ableton user's "cleaner" pre-reverb ducking.

  None of these is in a feedback path, so stability is unaffected. In delay mode, (a) should apply to the repeats only, never the first tap, so that it does not shift the groove.
- [HYPOTHESIS] **Separation from the dry signal.** Duck gain never touches the dry path, and wet level, dry level and duck Range are independent parameters. The gain-reduction meter shows only the wet reduction. "Trim" (LiquidSonics) is an optional wet make-up gain.
- [HYPOTHESIS] **Frequency-selective ducking mode**, as a dynamic EQ on the wet keyed by the detector:
  - Use K bands: 4–8 musical bands, or 16–32 fixed third-octave-like bands as in Trackspacer (32 bands, section 4).
  - Detector: TPT SVF band-passes on the sidechain or dry signal, giving band levels L_k.
  - **Absolute keying**: `GR_k = min(Range_k, S·max(0, L_k − T_k))`.
  - **Relative keying**, which cuts only where the wet actually competes: `GR_k = min(Range_k, S·max(0, W_k − L_k + M))`, gated by `L_k > T_gate`. W_k is the wet band level and M is the margin (e.g., 6 dB).
  - Apply GR_k with dynamic TPT-SVF bells on the wet, smoothed per sample.
  - It is non-recursive, so it is safe. **Check the Harman and Apple patents in section 8 before shipping this mode.**

### Gaps
- No vendor or standard document states what each major host (Cubase, Reaper, FL, Studio One, Bitwig, Live, Logic, Pro Tools) puts in an *enabled but unrouted* VST3 sidechain in 2026. The evidence is a few forum reports from 2016–2024, so the plug-in must be tested per host.
- No published ducking **hold** values were found for reverb or delay.
- The internals of Pro-R 2's "intelligent" ducking and Waves' fixed H-Reverb times are not public.
- The Sage Audio, iZotope and Ableton forum claims are from search snippets only.

---

## 2. Transient preservation: zero-latency detectors, transient guard on the reverb and ER send, pre-delay, wet envelope shaping, transient-aware diffusion, HPSS latency; evaluations and typical amounts

### Takeaway
The cheapest zero-latency transient detector is well documented in the SPL Transient Designer's "Differential Envelope Technology". A fast envelope and a slow-attack envelope are compared, and their difference drives the gain, with no threshold to set. Two expired patents describe the reverb-specific use as prior art:
- Waves US8634568 (expired lifetime, adjusted expiry 2026-04-06): a transient-reduction module *before* the reverb filter.
- Coding Technologies/Dolby US20060053018 (expired): reverb level reduced during detected transients.

Practice articles recommend slowing attacks *before* the reverb so the effect "blooms", and pre-delay of 5–50 ms on drums. No published evaluation of transient-guard amounts or recovery times was found.

### Cited Findings
- [VENDOR DOC] SPL Transient Designer ("Differential Envelope Technology"):
  - One envelope follows the original signal (Env1). The second produces an envelope "with a slower attack" (Env2). "From the difference of both envelopes the VCA control voltage is derived."
  - No threshold adjustment is needed.
  - Attack boosts or cuts up to ±15 dB and Sustain up to ±24 dB, in 1 dB detents. At centre the unit has no audible effect.
  — [UAD SPL Transient Designer manual (via search snippet)](https://help.uaudio.com/hc/en-us/articles/33538335681428-SPL-Transient-Designer-Manual); [SPL TDx manual (via search snippet)](https://images.equipboard.com/uploads/item/manual/85572/spl-tdx-transient-designer-manual.pdf). An SOS review describes the envelopes as two for attack and two for "release". The manuals say two per attack section and two per sustain section, so the review's wording looks wrong. — [SOS review (via search snippet)](https://www.soundonsound.com/reviews/spl-transient-designer)
- [PATENT, Waves Audio, US8634568B2, "Efficient filter for artificial ambience"] Bibliographic data:
  - Priority 2004-07-13; granted 2014-01-21.
  - Status "Expired - Lifetime", with adjusted expiration 2026-04-06.
  - Inventors Neoran, Shashoua, Nevo.

  Its transient-reduction module sits before the reverberation filter to reduce audible discrete echoes. The processing chain is:
  1. Take |x|.
  2. Smooth it with a low-pass envelope detector.
  3. Take max(|x|, envelope).
  4. Form the ratio envelope/max.
  5. Smooth the ratio with a second low-pass.
  6. Map it to a gain in [0, 1] by a lookup table or `a·r + b`, optionally with a minimum gain.
  7. Multiply the input by that gain.

  The multichannel version takes the maximum across channels. No time constants are given, and the order of reverb and module can be swapped.
  — [Google Patents US8634568](https://patents.google.com/patent/US8634568)
- [PATENT, Coding Technologies → Dolby International, US20060053018A1] Bibliographic data:
  - Priority 2003-04-30. Status "Expired - Lifetime" (anticipated expiration 2024-04-30).
  - Granted family members US7487097B2 and US7564978B2, both expired.

  A subband reverberation decorrelator with a detector that reduces the reverberated signal's level "during transient passages". It also suggests attenuating tails at sound endings. — [Google Patents US20060053018](https://patents.google.com/patent/US20060053018)
- [PRACTICE, SOS, P. White, Nov 2020] Before the reverb, a Transient Designer-style plug-in slows the attacks fed to the reverb so the effect "blooms rather than sounding like a hard repeat". After the reverb, reduce the attack fully and raise the sustain to taste. No numbers are given. — [SOS](https://www.soundonsound.com/techniques/how-optimise-your-reverb-treatments)
- [PRACTICE, iZotope, N. Messitte, 2023-11-14] Pre-delay "prevents the reverb from masking the initial attack of the sound". Suggested ranges: drums 5–50 ms (29 ms on a plate kept kicks and snares audible), vocals 20–80 ms, guitars 40–100 ms. — [iZotope Learn: reverb pre-delay](https://www.izotope.com/en/learn/reverb-pre-delay.html)
- [PRACTICE, SOS, M. Senior, Oct 2004; older] A gate used in reverse on the reverb feed is a fast, frequency-keyed dip, and its parameters suit a "guard" with zero latency:
  - Attack 1 ms, release 1 ms, hold 50 ms.
  - The gate's sidechain Low Cut at about 7 kHz.
  - Range +20 dB, i.e. about a 20 dB dip on sibilants.
  - The feed "will sound lispy" but this is not noticed once blended with the dry signal.
  — [SOS](https://www.soundonsound.com/techniques/logic-dynamics-processing-reverbdelay)
- [VENDOR DOC, via search snippets] Ableton Spectral Time has an "avoid freezing onsets" option in its context menu, which keeps captured freezes from including drum attacks. — [YouTube summary](https://youtubesummary.com/summary/sKV-F91TebU); see section 6.

### Inferences
- [HYPOTHESIS] **"Transient Guard", zero-latency, after the SPL principle.** Run two one-pole envelopes on |x| or x² of the reverb input:
  - Fast envelope: attack 0.1–1 ms, release 20–50 ms.
  - Slow envelope: attack 10–40 ms, with the same release, so the difference vanishes during sustain.

  Transientness is `T_dB = 20·log10((e_f + ε)/(e_s + ε)) ≥ 0`. The guard gain is `G_dB = −min(Depth, κ·T_dB)`, applied instantly and recovering with `τ_rec`. Suggested ranges: Depth 0–24 dB (default 6 dB), Recovery 10–200 ms (default 50 ms), κ 0.5–2 ("Sensitivity"). None of these is sourced.

  An equivalent detector is the Waves ratio `r = e/max(|x|, e)` followed by a linear gain map. That patent is expired, so the method is free prior art.
- [HYPOTHESIS] **Where to apply the guard.** Apply it on the *injection* into the ER generator and/or the late tank, not on the wet output:
  - The guard then removes the "splash" of the attack from what the reverb stores, while the existing tail plays on. This matches White's "slow the attacks fed to the reverb".
  - It is a feed-forward gain outside every loop, so stability is unaffected.
  - Optional detector weighting: high-pass above about 2 kHz for drums, since HFC favours percussive onsets (Bello, in the previous notes); broadband for vocals.
- [HYPOTHESIS] **Wet envelope shaping.** A post-reverb transient shaper on the wet (White's "attack fully down, sustain up") is equivalent to a slower wet build-up. In an FDN it can be realised without dynamics by a build-up control: an ER-to-late crossfade or a ramped injection.
- [HYPOTHESIS] **Transient-aware diffusion.** On transients, temporarily lower the input-diffuser allpass coefficient (e.g., g 0.6 → 0.3) so attacks are smeared less.
  - Risks: each Schroeder allpass is recursive, and a time-varying coefficient is only frozen-time stable for |g| < 1 (Laroche caveat, previous notes). It must therefore be smoothed (≥ 5–10 ms) and kept in the pre-FDN diffusers, outside the main loop.
  - No evaluation was found. Rank it below the guard.
- [HYPOTHESIS] **HPSS latency, derived from FitzGerald's method.** A centred median over L_t frames needs (L_t − 1)/2 future hops. Example at 48 kHz: N = 2048 (42.7 ms) plus L_t = 17 with hop 512 (8 × 512 = 4096 samples, 85 ms), about 128 ms in total. A causal median removes the look-ahead but weakens the separation. HPSS must therefore be an opt-in "HQ" mode with its latency reported to the host.
- [HYPOTHESIS] **Pre-delay as the zero-cost first line.** Default to 0–20 ms on drum presets and 20–40 ms on vocal presets, inside iZotope's ranges, and offer tempo sync (section 3).

### Gaps
- No peer-reviewed listening test or published evaluation of "transient guard" depth or recovery on reverb sends was found. All numbers above are proposals.
- The SPL manuals reached only through snippets give no time constants for Env1 and Env2.
- The Waves patent text gives no time constants either.

---

## 3. Vocal clarity: C50/D50 and the 50 ms boundary, early-to-late ratio, consonant overlap-masking, sibilance in tails, low-mid build-up, pre-delay rules, ER timing, adaptive (voice-specific) EQ

### Takeaway
Room acoustics defines clarity as early energy (the first 50 ms) over late energy:
- D50 > 0.5, i.e. C50 > 0 dB, is the common rule of thumb for good speech. A German convention asks for C50 > 3 dB.
- Early reflections within about 50 ms help intelligibility as much as direct sound (Bradley et al. 2003, via secondary sources).
- Reverberation degrades consonants mainly through **overlap masking** by the tail of the preceding sound (Nábělek et al. 1989).

Mixing practice converges on four measures:
- De-ess the reverb *feed* hard (sibilance 4–10 kHz; attack < 1 ms, release about 10 ms).
- High-pass the reverb around 200 Hz, or 600 Hz in the "Abbey Road" variant.
- Low-pass it around 6–10 kHz.
- Use 20–80 ms of pre-delay on vocals.

Products that "adapt to the voice" (Neoverb Unmask, sonible smart:reverb) do so by analysing the source. Neoverb's Unmask is a one-shot curve, not a continuous dynamic EQ.

### Cited Findings
- [STANDARD, via secondary sources] D50 is the fraction of impulse-response energy within the first 50 ms. D50 > 0.5 is generally taken as good speech intelligibility, and `C50 = 10·log10(D50/(1 − D50))`, so D50 = 0.5 ↔ C50 = 0 dB. — [arXiv 2602.12299 (Acoustivision Pro)](https://arxiv.org/pdf/2602.12299); [MetricGate](https://metricgate.com/docs/clarity-c50-c80-definition-d50/). Arup's Strutt help prints the formula with a typo (C50 on both sides). — [Strutt D50](https://strutt.arup.com/help/Auditorium_Acoustics/D50.htm)
- [STANDARD, via search snippet; conflicting convention] A Wikipedia intelligibility table lists C50 > 3 dB as "good", calling it a widespread German convention. This is inconsistent with the D50 > 0.5 (C50 > 0 dB) rule, so the two thresholds come from different conventions. — [Wikipedia (intelligibility)](https://en.wikipedia.com/wiki/Clear_speech)
- [PAPER, via citing literature] Bradley, Sato & Picard (2003, JASA): the energy of early reflections arriving within 50 ms after the direct sound was as beneficial to intelligibility as direct-sound energy. In older work, Bradley (1986) found reflections turn from useful to detrimental at about 80 ms; the useful-to-detrimental concept goes back to Lochner & Burger (1964). A dissertation using *recorded* classroom reflections found no mean intelligibility benefit, and its authors note that earlier studies used simulated reflections. — [PMC 3874051](https://pmc.ncbi.nlm.nih.gov/articles/PMC3874051); [KU dissertation, Hu 2014](https://kuscholarworks.ku.edu/bitstream/1808/16695/1/Hu_2014.pdf); [Illinois IDEALS](https://ideals.illinois.edu/items/86493)
- [PAPER, via abstract and citing literature] Nábělek, Letowski & Tucker, "Reverberant overlap- and self-masking in consonant identification", JASA 86:1259–1265 (1989; older).
  - Most reverberation errors in /s-at/ context matched the combined errors from *overlap masking* (energy from the preceding sound smearing into the next consonant) and *self-masking* within each consonant.
  - Later work states that self-masking is substantially smaller than overlap masking for final consonants.
  — [PubMed 2808901](https://www.ncbi.nlm.nih.gov/pubmed/2808901); [PMC 3188965](https://pmc.ncbi.nlm.nih.gov/articles/PMC3188965)
- [PRACTICE, SOS, M. Senior, May 2009; older] De-essing:
  - Sibilance sits "somewhere in a region from 4–10kHz". Key the detector with a high-pass around 4 kHz, plus a peak boost near 7.5 kHz if needed.
  - Attack under 1 ms if possible. Lookahead helps with problem sibilance.
  - Release about 10 ms; longer releases cause "unmusical level lurches".
  - Put a de-esser first in effects-return channels so sibilants don't splash in reverbs and delays. Lisping in the send rarely sounds unnatural in a full mix.
  - Don't change the send level after setting the threshold, because the detector sits after the send.
  — [SOS: vocal de-essing](https://www.soundonsound.com/techniques/techniques-vocal-de-essing)
- [PRACTICE, SOS, P. White, Nov 2020] Reverb bus treatment:
  - De-ess on the reverb bus before the reverb; the reverb tolerates heavier de-essing.
  - If the sibilance always sits in the same range, add a notch after the de-esser.
  - Alternatives are a dynamic EQ or send automation.
  - Reverb return: high-pass about 200 Hz at 12 or 18 dB/oct for most sources including vocals, and "rarely much of use above 10kHz", so add a 12 or 18 dB/oct low-pass there.
  - Prefer broad EQ moves; use narrow cuts only for resonances or sibilance.
  — [SOS](https://www.soundonsound.com/techniques/how-optimise-your-reverb-treatments)
- [PRACTICE, via search snippets] "Abbey Road reverb trick":
  - Filters on the reverb send: high-pass about 600 Hz (12 dB/oct in one tutorial) and low-pass about 10 kHz. — [LinkedIn Learning/Lynda](https://www.lynda.com/Pro-Tools-tutorials/Abbey-Road-reverb-trick/474059/499453-4.html); [MusicTech](https://musictech.com/tutorials/get-the-classic-abbey-road-sound/)
  - The original hardware was a passive RS106 EQ cutting bass around 600 Hz and top around 10 kHz. — [Waves](https://www.waves.com/top-classics-abbey-road-chamber-magic)
  - Common variants cut the top at 6–7 kHz for vocals. — [Music Guy Mixing](https://www.musicguymixing.com/how-to-eq-reverb-for-vocals/); [Produce Like A Pro](https://producelikeapro.com/blog/5-vocal-reverb-tips-level-up-your-mixes/amp/)
  - Production Expert's null tests found no difference between EQ before and after an *unmodulated* reverb. — [Production Expert](https://www.production-expert.com/production-expert-1/abbey-road-reverb-trick-the-filter-placement-myth)
- [PRACTICE, iZotope, 2023-11-14] Pre-delay:
  - Vocals 20–80 ms (a 72 ms vocal example "adds depth"), guitars 40–100 ms, drums 5–50 ms.
  - Pre-delay keeps the reverb from masking the attack, lets the dry vocal be heard before the tail builds, and reduces midrange build-up.
  - Tempo sync is not discussed.
  — [iZotope Learn](https://www.izotope.com/en/learn/reverb-pre-delay.html)
- [VENDOR DOC, iZotope Neoverb] Neoverb's EQ stages:
  - **Reverb EQ "Unmask"** (post-reverb): press Unmask, then "Waiting for Audio" and "Listening". If masking between dry and wet is found, "a tuned EQ curve" is applied, otherwise "No significant masking detected". The only control is an Amount slider.
  - A Masking Meter flashes white where masking is detected.
  - **Pre EQ "Auto Cut"** (pre-reverb) removes "mud, resonances, and harshness" and rolls off lows before the reverb.
  - The Masking Meter compares against the plug-in's own Dry vs Wet, or against another supported iZotope plug-in instance via inter-plugin communication.
  — [Neoverb docs: EQ](https://s3.amazonaws.com/izotopedownloads/docs/neoverb/en/eq/index.html)
- [VENDOR DOC, via search snippet] sonible smart:reverb 2 builds a reverb from an analysis of the source's spectral and temporal characteristics. "Source Adaption" sets how strongly the reverb is tailored to the source. A Group Mode has adjustable cross-channel unmasking. — [smart:reverb 2 manual](https://www.sonible.com/wp-content/uploads/2025/07/manual-smartReverb2.pdf)

### Inferences
- [HYPOTHESIS] **"Clarity" readout from the engine's own impulse response.** Treat the dry signal as a direct impulse of energy `g_d²` at t = 0 and the wet IR `w(t)` (pre-delay included) scaled by `g_w`. Then:
  - `C50_mix = 10·log10( (g_d² + g_w²∫_0^{50ms} w²) / (g_w² ∫_{50ms}^{∞} w²) )`
  - `D50_mix = (g_d² + g_w²∫_0^{50ms} w²) / (g_d² + g_w²∫_0^{∞} w²)`

  Both are computable per preset and mix setting at control rate, from a cached IR energy curve.

  **Conflict to show the user:** pre-delay above 50 ms moves *all* wet energy into the denominator and lowers C50, yet engineers use 50–80 ms "for clarity" (iZotope). C50 does not model the benefit of an unmasked attack. So display the value as information, not as a target.
- [HYPOTHESIS] **Clarity macro built from the mechanisms above.**
  - (1) Keep the ER cluster inside 50 ms after the dry signal, i.e. pre-delay + ER span ≤ 50 ms, so ERs fuse with the dry (the Bradley 2003 integration window).
  - (2) Delay and soften the *late* build-up with a separate late pre-delay (20–80 ms).
  - (3) Duck the late field only (section 1, Late mode) to fight overlap masking of the next syllable (Nábělek 1989).
  - (4) Shorten the late T60 in 2–8 kHz relative to the lows when clarity is raised.
- [HYPOTHESIS] **"Sibilance Guard" on the reverb send, with zero latency.**
  - Detector: high-pass 4 kHz, or band-pass 4–10 kHz, on the send. Use **relative** detection `R = L_HF − L_full` (dB), so the result is level-independent.
  - Action: a dynamic high shelf from about 4.5 kHz on the *send only*: `GR = min(Range, S·max(0, R − θ))`.
  - Defaults from SOS practice: attack ≤ 1 ms, release about 10 ms, hold 0–50 ms (the 2004 gate trick used 50 ms), Range 10–20 dB (the 2004 gate trick used 20 dB).
  - Optional look-ahead of 1–3 ms improves the catch (Senior 2009); report it to the host as latency.
  - Detector placement: after the send-level control, as in the SOS warning.
- [HYPOTHESIS] **Low-mid build-up.** Default the send high-pass to 100–200 Hz on vocal presets (White: about 200 Hz), with an "Abbey Road" option (600 Hz high-pass, 10 kHz low-pass, 12 dB/oct). Add an optional dynamic 200–500 Hz wet band keyed by the dry low-mid energy. The 200–500 Hz figures are **unsourced**; none of the fetched articles gives low-mid numbers.
- [HYPOTHESIS] **Why one universal curve is wrong.** The masking target depends on where this voice has its energy:
  - Compute the dry long-term average spectrum (LTAS) in third-octave bands with τ = 3–10 s.
  - Offer a one-shot "Learn" that sets a static wet EQ cutting `max(0, LTAS_wet,k − LTAS_dry,k + M)` in each band, with an Amount control. This is Neoverb-like and keeps CPU trivial.
  - Offer the dynamic per-band variant (section 1) separately, because it raises the patent questions in section 8.
- [HYPOTHESIS] **Pre-delay UI.** Offer free 0–250 ms plus tempo-synced values:
  - Quarter note = 60 000/BPM ms. At 120 BPM, 1/64 = 31.25 ms, 1/32 = 62.5 ms, 1/16 = 125 ms.
  - Pro-R 2 offers 1/4–1/32 with a 50–200 % offset (previous notes).
  - Flag that synced values above about 80 ms leave the vocal clarity range.

### Gaps
- The ISO 3382-1 text was not read. The thresholds come from secondary sources, and the 0 dB vs 3 dB conventions conflict.
- Bradley et al. (2003) and Nábělek (1989) were read only through abstracts and citing papers.
- No source with numbers was found for dynamic low-mid (200–500 Hz) control of vocal reverbs.
- No study links C50 or D50 *of an artificial reverb in a mix* to perceived vocal clarity.

---

## 4. Adaptive spectral damping: dynamic EQ on the wet driven by the dry (safe) vs time-varying decay inside the loop; parameter vocabulary from soothe, Trackspacer, pure:unmask and Neoverb (descriptions only)

### Takeaway
The vendor vocabulary is consistent. The common controls are:
- Depth or sensitivity, which is *not* a dB value.
- Sharpness, selectivity or detail (bandwidth and threshold).
- Attack and release that are frequency-dependent (faster at HF).
- Max cut, the cap on intervention.
- Soft (adaptive, level-independent) vs hard (level-dependent) detection.
- Delta listen, mix, and an optional external sidechain.

soothe3 shows that a low-latency resonance suppressor is possible: 0 samples at 44.1/48 kHz in Low-latency mode, against 2304 in Regular mode. The main user complaint is overuse leading to "dull/lifeless" results, which is why soothe3 added Max cut.

### Cited Findings
- [VENDOR DOC] soothe2 manual:
  - **Depth** works like a sensitivity or threshold, not absolute dB; at maximum it can make up to 60 dB notches.
  - **Sharpness**: "Higher sharpness results in deeper and narrower cuts."
  - **Selectivity**: a threshold for which resonances get cut.
  - **Soft** mode (default) is "less level-dependent, more transparent", better for transients. **Hard** mode is level-dependent and easier to overuse.
  - **Attack and release** are reference constants. "The attack speed is always relatively faster on high frequencies". A slower release reduces phase-distortion artefacts.
  - **Mix**, **Delta** (hear what is removed) and **Trim** (wet only).
  - **Oversample** raises frequency resolution; **Resolution** sets the detection and filter refresh rate.
  - **Stereo**: M/S or L/R, with link and balance.
  - **Sidechain** detection.
  — [soothe2 manual](https://oeksound.com/manuals/soothe2/)
- [VENDOR DOC] soothe3 manual:
  - **Max cut** limits the maximum reduction, so depth can add cuts without exceeding a ceiling.
  - **Soft** mode uses an adaptive threshold that "behaves the same regardless of input level".
  - **Detail** combines narrowness and depth; at high detail in soft mode the detection time constants are slower.
  - **Tilt** scales detail, attack and release separately below about 500 Hz and above about 2 kHz. At maximum low tilt, attack is fully slowed below about 300–400 Hz.
  - **Latency** (samples at 44.1/48, 88.2/96 and 176.4/192 kHz):
    - Regular: 2304, 4704, 9408.
    - Low latency: 0, 96, 192. This mode forces minimum-phase processing, removes lookahead, and reacts slightly later to changes such as vibrato.
    - Linear phase: 3456, 7008, 14016.
  - **Sidechain**: examples include using a vocal bus to carve space.
  — [soothe3 manual](https://oeksound.com/manuals/soothe3)
- [VENDOR DOC] soothe3 "identifies problematic resonances on the fly" (previous notes). — [oeksound soothe3](https://oeksound.com/plugins/soothe3/)
- [VENDOR DOC/PRACTICE, via search snippets] Wavesfactory Trackspacer:
  - A 32-band EQ that analyses an external sidechain and applies the opposite curve to the track it sits on, in real time. The vendor says it is "not a multiband compressor".
  - Controls: Depth, low-pass and high-pass limits on the processed range, M/S mode, and Freeze to capture a static cut. Attack and release sit in an Advanced panel.
  - Reviewers advise subtle settings and note that capturing a good Freeze curve mid-playback is tricky.
  — [MusicTech review](https://www.musictech.com/reviews/wavesfactory-trackspacer-review/); [Tape Op review](https://tapeop.com/reviews/gear/101/trackspacer-plug-in)
- [VENDOR DOC/PRACTICE, via search snippets] sonible pure:unmask ducks the overlapping frequencies of a background track whenever the sidechain from the priority track carries signal. An "Unmasking" amount control and a three-level "Resolution" control set the band width. — [SOS review](https://www.soundonsound.com/reviews/sonible-pureunmask)
- [VENDOR DOC] Neoverb's Unmask is a one-shot "tuned EQ curve" with an Amount control (section 3). — [Neoverb docs](https://s3.amazonaws.com/izotopedownloads/docs/neoverb/en/eq/index.html)
- [PAPER/ESTABLISHED] Feedback loops "can be very sensitive to gain distortions". First-order allpass interpolation "has no gain distortion" and is sometimes the better choice in nearly lossless loops. This matters for anything modulated or modified inside the FDN. — [J. O. Smith, PASP: Delay-Line Interpolation](https://ccrma.stanford.edu/~jos/pasp/Delay_Line_Interpolation.html)
- [USER REPORT/PRACTICE, via search snippets] Users complain about overuse:
  - "too much Soothe can take the life out of a sound, leaving it flat and dull-sounding".
  - Applying it to every track leaves a mix "lifeless".
  - soothe3's Max cut guards against "overly-aggressive cuts".
  - Some engineers find the results "too subtle".
  - One forum user stopped using it on vocals because it "would sort of take the life out".
  — [Magnetic Mag review](https://magneticmag.com/2024/08/soothe2-review/); [We Rave You soothe3 review](https://weraveyou.com/2026/07/oeksound-soothe-3-review/); [MusicRadar feature](https://www.musicradar.com/music-tech/its-success-was-something-no-one-could-have-expected-how-oeksounds-soothe-became-one-of-modern-productions-most-ubiquitous-plugins); [KVR thread](https://www.kvraudio.com/forum/viewtopic.php?p=8599087). Which quote belongs to which page was not verified.

### Inferences
- [HYPOTHESIS] **Architecture A, "Wet Resonance Tamer".** Detector and filter both on the wet; non-recursive; zero latency. This is our own algorithm, modelled only on vendor *descriptions*.
  - **Detector**: K = 48–64 TPT-SVF band-passes at 1/6–1/8 octave on the wet, giving band levels L_k in dB. Time constants depend on frequency: `τ_k = τ_ref·(f_ref/f_k)^γ` with γ ≈ 0.5, faster at HF as soothe describes.
  - **Adaptive (soft) threshold**: `E_k` = median of L_j over about ±1/3 octave. Prominence `P_k = L_k − E_k` is level-independent. Hard mode uses `L_k − T_abs` instead.
  - **Cut**: `C_k = min(MaxCut, Depth·max(0, P_k − Sel))`.
  - **Bands**: realise only the N strongest local maxima (N = 6–8 to bound CPU) as dynamic TPT-SVF bells, with Q from "Sharpness". Glide band frequencies in log-frequency.
  - **Release**: ≥ 50–200 ms, following soothe's advice that a slow release limits phase artefacts.
  - **Outputs**: Mix and Delta.
  - **Defaults**: MaxCut 6 dB, with a hard ceiling of 12 dB to prevent the "dull" failure mode. This number is unsourced.
- [HYPOTHESIS] **Architecture B, "Unmask Dynamic" (dry-keyed).** Same filter bank, but the detector compares wet and dry per band: `GR_k = min(MaxCut, S·max(0, W_k − L_dry,k + M))` while the dry is active. It is non-recursive and therefore safe. It is close to the Harman and Apple patents (section 8).
- [HYPOTHESIS] **Architecture C, "Adaptive Decay" (inside the loop).** Map C_k to T60 multipliers `m_k ∈ [m_min, 1]` that may only *shorten* decay.
  - Attenuation per line: `|H_i(f)| = 10^(−3·M_i/(fs·T60(f)·m(f)))`, which stays ≤ the user value < 1, so every frozen-time loop remains contractive.
  - Constraints:
    - Update coefficients at control rate using TPT SVF or one-pole sections.
    - Smooth with τ ≥ 100 ms and limit the slew of `log m_k`.
    - Keep the unitary matrix.
    - Use allpass interpolation or matrix-rotation modulation, so that no unintended gain distortion enters the loop (JOS above).
  - Laroche's caveat (previous notes) means time-varying stability is not *proved* by frozen-time contractivity. Slow variation plus the small-gain certificate is the practical safeguard.
  - Advantage over A: it shortens the *ringing* instead of only lowering its level.
- [HYPOTHESIS] **Parameter set for the UI**, aligned with the vocabulary users already know: Frequency range (low and high limits), Damping (MaxCut), Decay (time-domain multiplier, for C only), Sensitivity (Depth), Selectivity, Attack, Release, Mix, Delta, plus a "Source: Wet / Dry-keyed / External SC" selector.

### Gaps
- None of these vendors publishes millisecond ranges for their frequency-dependent attack and release, or the internals of their detectors.
- No listening study was found comparing wet-only dynamic damping with in-loop adaptive decay.
- The internals of Trackspacer and pure:unmask are known only from reviews.

---

## 5. Spectral tail management: detecting resonant or persistent frequencies in the reverb tail (decay-rate per bin, persistence, intensity, confidence, thresholds), offline vs online, user action

### Takeaway
The acoustic-feedback (howling) literature has a mature, directly reusable set of frame-based features for finding narrowband components that persist and stand out:
- PAPR (6–10 dB thresholds).
- PNPR (15 dB over ±2…7 bins, averaged over 8 frames).
- PHPR (33 dB).
- IPMP persistence (≥ 3/5 of 5 frames).
- IMSD slope consistency (< 0.05 over 7 frames).
- A weighted combination: FEP = 0.7·slopeness + 0.3·peakness, with threshold 0.7 for speech and 0.95 for music.

These features, combined with EDR-based per-bin T60 (Jot) and decay-plus-noise-floor fitting (Karjalainen et al. 2002), give the metrics ZYGOTE needs. Offline analysis on the engine's own impulse response is exact. Online analysis must run only on free-decay segments, i.e. while the dry input is silent, as blind T60 estimators do.

### Cited Findings
- [PAPER] T. van Waterschoot & M. Moonen, "Fifty Years of Acoustic Feedback Control: State of the Art and Future Challenges", Proc. IEEE 99(2):288–327, Feb 2011 (older but still the reference survey). Frame and candidate setup:
  - Frames of M samples with hop P.
  - M = 128 (4 ms at 32 kHz) for very quick detection, up to M = 4096 (92.9 ms at 44.1 kHz, or 85.3 ms at 48 kHz) for fine resolution. A 25–50 % frame overlap (P = 3M/4 … M/2) "is found to be a good compromise". A large hop delays detection; a small hop costs CPU.
  - A Blackman window is suggested.
  - Pick N = 1–10 spectral peaks per frame as candidates.

  Spectral features:
  - **PTPR**: peak power over an absolute threshold P0 (e.g., 85 dB SPL at 1 m); detect if ≥ 0 dB.
  - **PAPR**: `10log10(|Y(ω_i,t)|² / P̂_y(t))`, where `P̂_y = (1/M)Σ_k|Y(ω_k,t)|²`. Proposed thresholds are 6 dB, "10 log10(M/150)²" dB (the exponent is uncertain in the PDF extraction) and 10 dB. Variants adapt the threshold online or exclude the largest bins from the average.
  - **PHPR**: peak over (sub)harmonics m ∈ {0.5, 1.5, 2, 3, 4}, with threshold 33 dB. It identifies howling as *non-harmonic*.
  - **PNPR**: `10log10(|Y(ω_i)|²/|Y(ω_i + 2πm/M)|²)`. One method requires PNPR above thresholds in the two adjacent bins on each side. The "peakness" feature is the fraction of 8 frames in which the PNPR averaged over m = ±2…±7 exceeds 15 dB.

  Temporal features:
  - **IPMP** (persistence): the fraction of the last Q_M frames in which ω_i was a candidate. Detect if = 1 with Q_M = 3, or if ≥ 3/5 with Q_M = 5.
  - **IMSD**: the deviation, over Q_M frames, of the dB magnitude slope of a candidate. Howling grows linearly in dB, so its IMSD is small; detect if |IMSD| < 0.05 with Q_M = 7.
  - **FEP** = 0.7·slopeness + 0.3·peakness, where `slopeness = e^{−|IMSD|}`. The FEP threshold is 0.7 for speech and 0.95 for audio, per the authors' evaluation.

  Practice notes from the survey:
  - Notch 3 dB bandwidths are usually 1/10–1/60 octave.
  - Notch centres are refined by interpolating between adjacent DFT bins.
  - Most methods combine at least one spectral and one temporal feature.
  - The survey also notes that many PA technicians still prefer manual control because automatic methods are not reliable enough.
  — [KU Leuven tech report 08-13 (author copy of the Proc. IEEE paper)](https://ftp.esat.kuleuven.be/pub/sista/vanwaterschoot/reports/08-13.pdf); companion: "Comparative evaluation of howling detection criteria in notch-filter-based howling suppression", JAES 58(11), 2010. — [abstract page (via search snippet)](https://ftp.esat.kuleuven.be/pub/SISTA/vanwaterschoot/abstracts/09-207.html)
- [PAPER, via abstract] M. Karjalainen, P. Antsalo, A. Mäkivirta, T. Peltonen & V. Välimäki, "Estimation of Modal Decay Parameters from Noisy Response Measurements", JAES 50(11):867–878, 2002 (older). The method fits a model of exponential decay plus a stationary noise floor by nonlinear optimisation, estimating initial level, decay rate and noise level. It is reported to be more accurate and robust than traditional methods, especially at extreme SNRs. — [AES e-library 11059 (via search snippet)](https://www.aes.org/e-lib/browse.cfm?elib=11059)
- [PAPER, via search snippets] Blind T60 estimation works on *free-decay* segments of running signals:
  - Ratnam et al. (2003) use maximum-likelihood estimation of the decay time constant. — [Ratnam 2003 PDF](https://www.ee.columbia.edu/~dpwe/papers/Ratnam03-reverb.pdf)
  - Jan & Wang (EUSIPCO 2012) model the decay as Laplacian, citing Löllmann et al. as their basis; a Gamma model is used by Hamza et al. — [Jan & Wang 2012](https://personalpages.surrey.ac.uk/w.wang/papers/JanW_EUSIPCO_2012(1).pdf)
  - Decay-rate estimators have been based on linear regression and on maximum likelihood. — [arXiv 1510.00266](https://www.arxiv.org/pdf/1510.00266)
- [ESTABLISHED, previous notes] `EDR(t_n, f_k) = Σ_{m≥n}|H(m,k)|²` with a 30–40 ms Hann STFT (Jot 1992 via J. O. Smith). The T60 JND is about 5 %. Colouration appears as metallic ringing, and spectral flatness of the late response is the colourless-FDN criterion (Dal Santo et al.). — [CCRMA PASP: EDR](https://ccrma.stanford.edu/~jos/pasp/Energy_Decay_Relief.html)
- [VENDOR DOC] User-facing precedents for showing and acting on detected regions:
  - Neoverb's Masking Meter flashes white where masking is detected, with brightness indicating severity; the user can EQ it by hand or press Unmask. — [Neoverb docs](https://s3.amazonaws.com/izotopedownloads/docs/neoverb/en/eq/index.html)
  - Trackspacer's Freeze captures a static cut curve (section 4).
  - Pro-R 2 overlays decay time versus frequency in its analyzer (previous notes). — [FabFilter Pro-R help](https://www.fabfilter.com/help/pro-r/using/maincontrols)

### Inferences
- [HYPOTHESIS] **Offline ("Analyse preset"), exact and CI-friendly.**
  1. Render the engine's impulse response h[n] per preset with modulation frozen and at a fixed seed.
  2. Take an STFT with a 30–40 ms Hann window and 5–10 ms hop; compute `EDR_k(t)`.
  3. Per bin, fit the decay plus noise floor (Karjalainen): `E_k(t) = A_k·e^{−t/τ_k} + N_k` on the dB curve, or use linear regression of `10log10 EDR_k` between −5 and −25 dB (a "T20" window). This gives `T60_k = 6.91·τ_k`, equivalently `−60/slope`.
  4. **Confidence**: `c_k = R²_k · min(1, ΔL_k/30 dB)`, where ΔL_k = usable dynamic range above N_k.
  5. **Decay anomaly**: `R_k = T60_k / median_{j ∈ 1/3-oct(k)} T60_j`, or against the decay-EQ target `T60_target(f_k)`. Flag when R_k ≥ 1.05 (the JND) and c_k ≥ 0.8, and mark "strong ring" when R_k ≥ 1.25.
  6. **Intensity**: late-window prominence `P_k = L_k(late) − median_{1/3-oct} L_j(late)`, or the PNPR averaged over ±2…7 bins. Howling detectors use 15 dB; for reverb rings, start at 6–10 dB and tune by listening.
  7. **Report**: centre (with bin interpolation), bandwidth, R_k, P_k and c_k. Add spectral flatness of the late window as a global colouration score.
- [HYPOTHESIS] **Online ("Tail Watch"), during input silence only.**
  - **Gate**: run only while the dry input or sidechain has been more than 40 dB below its long-term level, or below −60 dBFS, for at least 200 ms. This yields free-decay segments, as in Ratnam-style blind estimation.
  - **Frames**: M = 4096 at 48 kHz with a 50 % hop.
  - **Candidates**: the N = 8 largest peaks *after* subtracting the smoothed spectral envelope.
  - **Persistence** (IPMP analogue): `Π_k = (1/Q)·Σ_{j<Q} 1[k ∈ D(t − jP)]`; flag if Π_k ≥ 3/5 with Q = 5.
  - **Slope consistency** (IMSD analogue): a modal ring decays almost linearly in dB, so its IMSD is small. A dense, noise-like tail fluctuates (Rayleigh) and its IMSD is large.
  - **Per-bin decay rate**: robust regression of dB magnitude over the free-decay frames, giving T60_k and R_k as offline.
  - **Score**: `S_k = 0.7·e^{−|IMSD_k|} + 0.3·peakness_k`, multiplied by `c_k`. This reuses the FEP weights, which need re-tuning because reverb tails are not growing howls.
  - Accumulate evidence across several silence segments before showing a marker. Never act from a single segment.
- [HYPOTHESIS] **Letting the user act.** Show markers on the decay-EQ display, e.g. "1.86 kHz, rings 1.4× longer, confidence 0.9". The "Tame" button offers two actions:
  - **Shorten** (default): insert a decay-EQ notch whose depth is a T60 multiplier (e.g., ×0.6), not dB, with bandwidth 1/12–1/6 octave. This is wider than the 1/10–1/60 octave of howling notches, because modulated FDN modes wander.
  - **Lower**: a static post-EQ cut that changes level only.

  An "Auto" option may apply bounded in-loop shortening, with MaxCut and the slow smoothing of section 4 (Architecture C). Log every engagement in the measurement report.
- [HYPOTHESIS] **Prevention over cure.** Run the offline analysis in CI on every factory preset. A preset fails if any bin has R_k ≥ 1.25 with c_k ≥ 0.8, or if late-window flatness falls below a set limit. Fixing the delay set or matrix offline is better than taming rings at runtime.

### Gaps
- No paper was found that applies howling features (IPMP, IMSD, PNPR) to *reverb tails*. The thresholds above are transfers and need listening validation.
- The Karjalainen 2002 and Löllmann (2010) full texts were not read, only the abstracts and a citing paper.
- No standard defines "resonance" thresholds relative to third-octave medians for artificial reverbs.

---

## 6. Freeze variants: frozen tail (lossless, input muted), infinite (layering), spectral freeze (magnitude hold with phase randomisation or phase vocoder) and its latency, frozen modulation, frozen delay buffer; level management and stability

### Takeaway
Products split "infinite" into two behaviours:
- **Freeze**: the tail is held, the input is muted, and new playing is heard over it but not added. Examples: Blackhole's Freeze, which sets reverb time to infinity, sets Feedback and Mod Depth to "Freeze" and mutes the input; and BigSky's Freeze.
- **Infinite**: the tail is held and new notes keep adding to it. Examples: BigSky's Infinite Sustain, with an "Infinite Input" setting, and Blackhole's Infinite mode as described by retailers.

Spectral freezes (Ableton Spectral Time; phase-vocoder freeze) hold STFT magnitudes. They need phase dither or random phase to avoid a "static and mechanical" sound, and they offer onset- or tempo-retriggered freezes with fades. A time-domain tail freeze is lossless only if every element in the loop has exactly unit gain. Modulated linear interpolation does not have unit gain.

### Cited Findings
- [VENDOR DOC] Pro-R 2: Freeze gives "eternal" decay by recirculating the reverb tank (previous notes). — [Pro-R 2 main controls](https://www.fabfilter.com/help/pro-r/using/maincontrols)
- [VENDOR DOC, via search snippets] Eventide Blackhole:
  - Plug-in manual, **Freeze**: "Sets the reverb time to infinite, sets Feedback and Mod Depth to 'Freeze', and mutes the input, effectively freezing the audio in the reverb buffer."
  - Plug-in manual, **Kill**: "Kills the input to the reverb section allowing you to hear the reverb tail fade out"; it can be automated for a tremolo-like effect.
  - Pedal guide: "Freeze — dry signal passes as set by Mix".
  - Pedal bypass option "Kill Dry" gives reverb-only fade-outs.
  - Retailer and review pages say "Infinite mode" continuously layers new sound on a suspended reverb, while "Freeze mode" holds it in stasis to play over. Which page said this was not identified.
  — [Blackhole plug-in user guide (Scribd mirror)](https://www.scribd.com/document/516951112/Blackhole-User-Guide); [Blackhole pedal guide (B&H PDF)](https://www.bhphotovideo.com/lit_files/690187.pdf)
- [VENDOR DOC, via search snippets] Strymon BigSky:
  - Holding the preset footswitch engages Infinite Sustain or Freeze, configurable per preset.
  - **Infinite Sustain**: reverbs continue indefinitely "with each new note you play adding to the reverb signal".
  - **Freeze**: also infinite, but new notes play "on top of the sustain without adding to the reverb".
  - **Infinite Input**: "Determines if input signal will be processed by reverb while Infinite is active".
  - **Persist** lets tails continue after bypass; **Spillover** carries decays between presets.
  - BigSky MX: latching or momentary operation.
  — [Strymon BigSky](https://www.strymon.net/bigsky/); [Strymon Secondary Functions RevC](https://www.strymon.net/manuals/Strymon_Secondary_Functions_RevC.pdf); [BigSky MX manual](https://www.strymon.net/manuals/BigSky_MX_UserManual_RevB.pdf)
- [VENDOR DOC/PRACTICE, via search snippets] Ableton Spectral Time (Live 11+) Freezer:
  - **Manual** mode: freeze button, with Fade In and Fade Out in ms.
  - **Retrigger** mode: freeze automatically at every **Onset** (adjustable sensitivity) or at a **Sync** interval (ms or beats).
  - **Crossfade** shape: the new freeze fades in while the old freeze or dry fades out; X-Fade is a percentage of the sync interval.
  - **Envelope** shape: each freeze fades in and out by the Fade times, and up to 8 freezes can stack.
  - An option avoids freezing onsets.
  — [Ableton blog: Freeze, Delay and Deconstruct](https://www.ableton.com/zh-cn/blog/freeze-delay-and-deconstruct-sound-design-with-spectral-time/); [Attack Magazine](https://www.attackmagazine.com/technique/tutorials/understanding-ableton-live-11s-new-spectral-effects/); [SampleFocus](https://samplefocus.com/blog/creating-lush-custom-pads-with-abletons-spectral-effects/)
- [PRACTICE/TUTORIAL] R. Dudas & C. Lippe, "The Phase Vocoder — Part II", Cycling '74, 2007 (older). Freezing by setting playback speed to zero is "rather static and mechanical". A very small bin-to-bin phase deviation breaks the mechanical quality; in polar form, low-level noise is added to the phase. Random jitter of the read position around the freeze point also livens the result. No amounts, FFT sizes or latency are given. — [Cycling '74](https://cycling74.com/tutorials/the-phase-vocoder-part-ii)
- [PAPER/VENDOR DOC, via search snippets] PaulStretch (P. Nasca):
  - It randomises all STFT phases instead of propagating them, with Hann OLA and very large windows measured in seconds.
  - Its manual offers real-time playback with a "freeze" option.
  - It sounds smoother than a standard phase vocoder, but it is unsuitable for stretch factors below 1, and invertible only if the random values are stored.
  — [arXiv 2206.04279](https://arxiv.org/pdf/2206.04279); [Csound paulstretch](https://csound.com/manual/paulstretch.html); [Debian manpage](https://manpages.debian.org/jessie/paulstretch/paulstretch.1.en.html)
- [PAPER/ESTABLISHED] Feedback loops are very sensitive to gain distortions, and first-order allpass interpolation "has no gain distortion". — [J. O. Smith, PASP](https://ccrma.stanford.edu/~jos/pasp/Delay_Line_Interpolation.html)
- [VENDOR DOC, via search snippets] Trackspacer's "Freeze" captures a static cut curve, an unrelated use of the word. Reviewers note that capturing a good curve mid-playback is tricky. — [MusicTech](https://www.musictech.com/reviews/wavesfactory-trackspacer-review/)

### Inferences
- [HYPOTHESIS] **Mode set and implementation.**
  1. **Freeze (tail)**:
     - Ramp the tank injection gain to 0 over 20–50 ms.
     - Crossfade all attenuation and damping filters to unity (`A_i(f) → 0 dB`) over 50–200 ms.
     - Keep the unitary matrix, so ρ = 1: a lossless loop with constant energy.
     - The dry path stays live, as in BigSky Freeze. Offer a "Kill Dry" option.
  2. **Infinite (layering)**:
     - Same lossless loop, but input continues to enter, so energy accumulates (each injected sample persists).
     - It therefore needs an input trim (default −6…−12 dB, unsourced) and an *energy governor*: a slow in-loop gain `g = min(1, sqrt(E_target/E_loop))` with τ ≥ 1 s.
     - The governor only ever reduces gain (g ≤ 1), so stability is preserved.
     - A "Freeze Input" toggle corresponds to Strymon's "Infinite Input".
  3. **Near-infinite**: T60 of 60–120 s, finite and stable, slowly evolving. This is the safest "infinite" mode and needs no governor.
  4. **Kill** (Blackhole): input muted, decay unchanged. Useful for automation and for checking the tail.
- [HYPOTHESIS] **Frozen modulation.** If modulated lines with linear interpolation keep running in Freeze, every pass applies a small lowpass gain distortion, so the frozen tail darkens and decays: "infinite" becomes finite. Three choices:
  - (a) Stop the LFOs and hold the delay lengths. The result is truly static and lossless, but may sound metallic, since modulation is what hides ringing (previous research).
  - (b) Keep modulating through lossless mechanisms: allpass interpolation, or orthogonal matrix rotation.
  - (c) Expose "Freeze Motion" (0 = static, 1 = moving) to make the trade-off explicit.

  Blackhole changing Mod Depth to a "Freeze" value on freeze suggests vendors handle modulation specially, though the internals are unknown.
- [HYPOTHESIS] **Spectral freeze, opt-in.**
  - On trigger, capture the magnitudes |X_k| of the last N samples (N = 4096–8192 at 48 kHz, Hann window, hop N/4).
  - Resynthesise with OLA, with phase either:
    - **phase-vocoder**: `φ_k ← φ_k + ω_k·hop + δ_k`, with small random δ_k as in the Cycling '74 tutorial; or
    - **diffuse**: random phase per frame, as in PaulStretch.
  - Optional micro-jitter of the capture position.
  - Retrigger modes as in Spectral Time: Manual, Onset (with "avoid onsets"), Sync. Fades in ms, and up to K stacked layers.
  - **Latency**: the frozen sound resynthesises *past* audio and is not time-aligned with the input, so no host PDC is needed and the dry is never delayed. The cost is that the snapshot ends at the trigger, and the freeze fades in over one hop plus the fade time. This makes spectral freeze compatible with the zero-latency rule, as long as no STFT processing sits in the *continuous* signal path.
- [HYPOTHESIS] **Frozen delay buffer (looper-style).**
  - Stop writing to the delay buffer.
  - Read the last D samples cyclically with exact unity feedback, bypassing the feedback filters and saturation, so the loop is bit-exact.
  - Crossfade the loop seam over 5–20 ms.
  - Ping-pong freezes both buffers with the cross-feed matrix set to a permutation.
- [HYPOTHESIS] **Level management and safety.**
  - Show the frozen RMS and offer a "Freeze Level" trim.
  - Fade out over Fade Out ms when Freeze is released, returning the filters to their user values.
  - Freeze (ρ = 1, zero input) and governor-protected Infinite are the only allowed exceptions to the small-gain certificate (previous notes).
  - The emergency fault limiter must never be the mechanism that keeps Infinite bounded.

### Gaps
- No vendor document was found that states whether frozen tails keep modulating, or how they avoid darkening.
- No product documentation was found for a time-domain "frozen delay buffer" in a delay plug-in; this was not searched in depth.
- Spectral-freeze FFT sizes and phase-noise amounts in products are unpublished.
- No patent was found specific to spectral freeze (section 8).

---

## 7. User practice and complaints, and competitor descriptions (descriptions only)

### Takeaway
Engineers want ducking that is light and automatic but controllable:
- The H-Reverb complaint is about fixed, non-editable time constants and an amount that is too small.
- SOS warns of pumping on vocals with many pauses.
- One KVR veteran calls ducked reverb unnatural ("rooms do not do this").
- Late-only ducking is praised.

Resonance suppressors are loved and criticised for the same reason, overuse that dulls the sound, which led to Max cut. Unmasking tools are either one-shot curves (Neoverb) or continuous sidechain spectral duckers (Trackspacer, pure:unmask). Freeze comes in Freeze and Infinite flavours, with Kill and Persist as related controls.

### Cited Findings
- [USER REPORT, Aug 2024] Waves H-Reverb ducker complaint:
  - Even at the lowest threshold "the reverb is still there at almost full power".
  - The reverb returns "erratically", and the user wants it restored "very quickly but smoothly".
  - An external sidechained compressor works for the user.
  - Waves: the preset times "should work for most use cases"; use a ducker after H-Reverb instead.
  — [Waves forum](https://forum.waves.com/t/h-reverb-ducking-question/682)
- [USER REPORT, via search snippets] KVR "Reverb with ducking" thread:
  - One veteran has never ducked a reverb in decades because rooms don't behave that way.
  - Another separates light ducking, useful to bring "a bit of clarity" while staying "reverby" between phrases, from trance/techno pumping.
  — [KVR thread](https://www.kvraudio.com/forum/viewtopic.php?p=9045957)
- [PRACTICE] SOS 2016: pumping risk on vocals with many pauses, where automation may be the better choice; "a couple of dB" already helps. — [SOS: Duck Tales](https://www.soundonsound.com/techniques/duck-tales)
- [PRACTICE] Production Expert 2022: Seventh Heaven's Late mode keeps early-reflection cues while clearing the tail, which removes the need for several reverb instances. — [Production Expert](https://www.production-expert.com/production-expert-1/not-all-reverb-ducking-is-the-same-heres-why)
- [VENDOR DOC] LiquidSonics 2022: threshold "just biting", ratio below 3:1, Trim for make-up gain. — [LiquidSonics](https://www.liquidsonics.com/?p=54041)
- [USER REPORT/PRACTICE, via search snippets] Complaints about soothe overuse ("dull", "lifeless"), Max cut as the vendor's answer, and others finding it "too subtle" (see section 4). — [Magnetic Mag](https://magneticmag.com/2024/08/soothe2-review/); [We Rave You](https://weraveyou.com/2026/07/oeksound-soothe-3-review/)
- [PRACTICE] De-essing the reverb send is standard and can be heavy, because lisping in the send is not noticed in context (SOS 2009, 2020; section 3). — [SOS 2009](https://www.soundonsound.com/techniques/techniques-vocal-de-essing)
- [PRACTICE] The SOS reviewer of Neoverb still often rolled off the low end before and after the reverb despite Unmask (previous notes). — [SOS review](https://www.soundonsound.com/reviews/izotope-neoverb)
- **Competitor descriptions (vendor docs, cited above):**
  - **FabFilter Pro-R 2**: Ducking with a Range knob only (internal input trigger); Auto Gate with automatic threshold and attack/release plus adjustable or synced hold; Freeze by tank recirculation; Decay Rate EQ; decay-vs-frequency analyser. — [FabFilter](https://www.fabfilter.com/help/pro-r/using/maincontrols)
  - **LiquidSonics Seventh Heaven Professional and Cinematic Rooms Professional**: ducking with Threshold, Ratio, Release and Trim, Standard or Late; external sidechain in later versions; input-triggered gated reverb in Cinematic Rooms Professional and Lustrous Plates (via snippet). — [LiquidSonics](https://www.liquidsonics.com/?p=54041)
  - **Waves H-Reverb**: Ducking mode with threshold, a fixed amount and fixed times. — [Waves forum](https://forum.waves.com/t/h-reverb-ducking-question/682)
  - **iZotope Neoverb**: Pre EQ Auto Cut; Reverb EQ Unmask (one-shot curve plus Amount); Masking Meter. — [Neoverb docs](https://s3.amazonaws.com/izotopedownloads/docs/neoverb/en/eq/index.html)
  - **sonible**: smart:reverb 2 with Source Adaption and group unmasking; pure:unmask with Unmasking and Resolution (via snippets). — [smart:reverb 2 manual](https://www.sonible.com/wp-content/uploads/2025/07/manual-smartReverb2.pdf); [SOS pure:unmask](https://www.soundonsound.com/reviews/sonible-pureunmask)
  - **oeksound soothe2 and soothe3**: soft (adaptive threshold) and hard modes, Max cut, Detail, tilt, sidechain, Low-latency mode with 0 samples at 48 kHz. — [soothe3 manual](https://oeksound.com/manuals/soothe3)
  - **Wavesfactory Trackspacer**: 32-band inverse EQ from the sidechain, Depth, attack/release, M/S, Freeze. — [MusicTech](https://www.musictech.com/reviews/wavesfactory-trackspacer-review/)
  - **Eventide Blackhole**: Freeze (infinite time, Feedback and Mod Depth set to "Freeze", input muted); Kill (input to reverb killed; tail fades). — [Blackhole guide](https://www.scribd.com/document/516951112/Blackhole-User-Guide)
  - **Strymon BigSky** (hardware): Infinite Sustain vs Freeze, Infinite Input, Persist, Spillover. — [Strymon](https://www.strymon.net/bigsky/)
  - **Ableton Spectral Time**: Freezer with Manual or Retrigger (Onset or Sync), Crossfade or Envelope, up to 8 stacked freezes. — [Ableton blog](https://www.ableton.com/zh-cn/blog/freeze-delay-and-deconstruct-sound-design-with-spectral-time/)
  - **SPL Transient Designer** (as the reference for transient shaping): two-envelope difference, Attack ±15 dB, Sustain ±24 dB. — [UAD manual](https://help.uaudio.com/hc/en-us/articles/33538335681428-SPL-Transient-Designer-Manual)

### Inferences
- [HYPOTHESIS] Requirements distilled from the complaints:
  - (1) Always expose the ducking time constants, at least in an expert panel, because fixed times are the H-Reverb complaint.
  - (2) Make the Range large enough (≥ 20 dB) and the threshold or auto-threshold effective.
  - (3) Default to Late-only ducking, light (about 3–6 dB) with hold and slow release, to avoid pumping.
  - (4) Cap automatic spectral intervention (MaxCut) and provide Delta listen, to avoid the "dull" failure.
  - (5) Use clear naming: Freeze (no input), Infinite (layering, governed), Kill (input off, decay on).
  - (6) State and measure everything, consistent with the project report's thesis that ZYGOTE "must measure what it promises".

### Gaps
- Gearspace and Reddit threads were not reached directly; the user evidence here is Waves, KVR and JUCE forums plus reviews.
- No complaint data was found specifically about reverb freeze modes, such as clicks, darkening or level jumps.

---

## 8. Patents and published applications to check (reverb ducking, automatic unmasking, resonance suppression, transient-aware reverb, spectral freeze)

### Takeaway
No patent was found that claims *broadband reverb ducking* as such, *spectral freeze*, oeksound-style *resonance suppression*, or *tail-resonance detection* in reverbs. Three **active** US patents need a counsel check before shipping frequency-selective ("dynamic EQ") ducking or automatic unmasking:
- **Harman US9813039B2 "Multiband ducker"**: adjusted expiry 2035-02-20. Claim 1 lowers a second signal in a frequency range in inverse proportion to a first signal's amplitude, then mixes.
- **Apple US8929561B2**: collision detection plus a dynamic masking algorithm attenuating lower-priority signals; adjusted expiry 2033-10-08.
- **iZotope (now Native Instruments USA) US11469731B2**: loudness alone vs with others per band and period, then corrective measures; anticipated expiry 2038-05-24.

Transient-reduced reverb feeds are described in **expired** Waves and Dolby/Coding Technologies patents, which makes them usable prior art.

### Cited Findings
- [PATENT] **US9813039B2** (published as US20160079947A1), "Multiband ducker":
  - Harman International Industries; inventor J. M. Kirsch.
  - Priority and filing 2014-09-15; granted 2017-11-07.
  - Status "Active", adjusted expiration 2035-02-20; 4th- and 8th-year maintenance fees recorded.
  - Claim 1, in plain language: take a first signal in one frequency range and a second signal in another; lower the second signal's amplitude in its range in inverse proportion to the first signal's amplitude in the first range; mix them and output. The example is speech ducking music.
  - The description uses FFT-based per-frequency gains; time constants are not in claim 1.
  - Family: EP2996245A1 (ceased); KR102446946B1 and CN105430563B (granted).
  — [Google Patents](https://patents.google.com/patent/US20160079947A1/en)
- [PATENT] **US8929561B2**, "System and method for automated audio mix equalization and mix visualization":
  - Apple Inc.; priority and filing 2011-03-16; granted 2015-01-06.
  - Status "Active", adjusted expiration 2033-10-08.
  - It detects "collisions", where signals share a frequency band at similar above-threshold amplitudes, assigns priorities (e.g., vocal over instruments), and applies a "dynamic masking algorithm" that attenuates lower-priority signals in colliding bands using EQ, compressors or gain. The description mentions per-sample operation and windows of one second or more.
  - Reverb and sidechain are not named.
  — [Google Patents](https://patents.google.com/patent/US8929561)
- [PATENT] **US11469731B2**, "Systems and methods for identifying and remediating sound masking":
  - Originally iZotope; current assignee Native Instruments USA (name change recorded 2023-10-23).
  - Inventors McClellan, Wichern, Robertson, Wishnick, Lukin, Hines, LaPenn.
  - Priority 2017-06-07; granted 2022-10-11. Status "Active", anticipated expiration 2038-05-24.
  - Claim 1: receive a recording of several instruments; measure the first instrument's loudness alone and with the other(s) present, in a frequency range and time period; compare; apply measures based on the comparison.
  - Dependent claim 19 lists measures including compressing, amplifying and attenuating. Claim 8 covers the "result of an effect" applied to the other instrument's sound.
  - Reverb, ducking and sidechain are not named.
  - Family: US10396744, US10763812.
  — [Google Patents](https://patents.google.com/patent/US11469731B2/en)
- [PATENT] **US8634568B2** (Waves), transient reduction before a reverberation filter: "Expired - Lifetime", adjusted expiration 2026-04-06 (section 2). — [Google Patents](https://patents.google.com/patent/US8634568)
- [PATENT] **US20060053018A1 / US7487097B2 / US7564978B2** (Coding Technologies → Dolby International), reverb decorrelator attenuated during transients: all expired (section 2). — [Google Patents](https://patents.google.com/patent/US20060053018)
- [PATENT, via search snippets; status not checked] Related frequency-dependent ducking families:
  - **US9219973B2 / WO2011112382A1**: attenuation as a function of frequency on non-speech channels, derived from the power spectra of speech and non-speech channels. — [Google Patents](https://patents.google.com/patent/US9219973)
  - **US8428758B2 / US20100211199A1** "Dynamic audio ducking" (genre- and speech-dependent ducking). — [Google Patents](https://patents.google.com/patent/US8428758B2/en)
  - **WO2015035492A1**: automatic multitrack mixing with a "de-masker" stage. — [Google Patents](https://patents.google.com/patent/WO2015035492A1/en)
- [PATENT, title only] A US application titled "Howl detection in an audio system" appeared in results; it was not reviewed. It matters only if howling-detection features are productised as "resonance detection". — [USPTO PDF](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/12658870)
- [PATENT search result, negative] Google Patents queries for reverb ducking keyed by the dry signal, spectral freeze/infinite sustain, and oeksound resonance suppression returned no matching patent. Only adjacent dereverberation, time-stretch and spectral-hole-filling families came up, e.g., US9093077B2, EP2509073A1 and US8473298B2. — [US9093077B2](https://patents.google.com/patent/US9093077); [EP2509073A1](https://patents.google.com/patent/EP2509073A1/en)

### Inferences
- [HYPOTHESIS; not legal advice] Risk ranking for ZYGOTE features:
  - **High, check first**: frequency-selective ducking or dynamic unmasking of the wet keyed by the dry or a sidechain, because of its closeness to Harman claim 1 and Apple's dynamic collision masking.
  - **Medium**: automatic unmasking that computes the dry's loudness with and without the wet (iZotope claim 1 structure), including one-shot "Learn" curves if they are built on loudness or partial-loudness comparison.
  - **Low**: broadband ducking, which has decades of console and plug-in practice (e.g., the TC 2290 dynamic delay referenced by SOS in 2004); the transient guard (expired prior art); freeze variants (no patents found); offline IR analysis.
- [HYPOTHESIS] Practical steps:
  - (1) Ship broadband and late-only ducking first.
  - (2) Keep frequency-selective ducking behind a build flag until counsel reviews US9813039B2 and US8929561B2 in full, including claims and any terminal disclaimers.
  - (3) Record a prior-art file covering the SOS 2004 ducking delay, multiband sidechain compressors, de-essers and the expired Waves and Dolby patents.
  - (4) Re-run the patent search on Espacenet for EP and WO equivalents. Not done here.

### Gaps
- Espacenet was not searched.
- Full claim sets were read only for US11469731B2 (claims 1, 23, 24) and, in summary, for US9813039B2 claim 1.
- The claims of US8929561B2, US9219973B2, US8428758B2 and the howl-detection application were not read.
- Assignee and status of WO2015035492A1 and US9219973B2 are not verified.
- No search was done for patents by sonible, Wavesfactory or oeksound inventors by name.
