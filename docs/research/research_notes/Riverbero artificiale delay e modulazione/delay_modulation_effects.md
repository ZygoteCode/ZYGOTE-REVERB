# Delay, Ping-Pong, Chorus and Flanger: Modulated-Delay-Line Techniques (research notes for ZYGOTE REVERB)

Prepared 2026-12-20. Conventions: fs = sample rate, T = 1/fs, D or M = delay in samples (may be fractional), frac = fractional part of the delay, D' = dD/dt (dimensionless delay slope). Labels: [ESTABLISHED] = textbook or directly derivable fact; [PAPER: x] = paper or archival technical text; [VENDOR DOC] = manufacturer or framework documentation; [HYPOTHESIS] = engineering inference not backed by a cited measurement; [LORE] = forum, hobbyist or second-hand claim. Numbers marked "computed here" were calculated for these notes directly from the formula given next to them (fs = 48 kHz unless stated). They are reproducible and are not taken from a publication. The PDFs of Dattorro (Parts 2 and 3), Raffel & Smith, Esqueda et al. and Niemitalo were text-extracted locally with pdftotext. Where table rows came out garbled and had to be reconstructed, this is flagged.

Principal references (full bibliographic form; links are repeated inline below):
- J. Dattorro, "Effect Design, Part 2: Delay-Line Modulation and Chorus," J. Audio Eng. Soc., vol. 45, no. 10, pp. 764-788, Oct. 1997. https://ccrma.stanford.edu/~dattorro/EffectDesignPart2.pdf
- J. Dattorro, "Effect Design, Part 3: Oscillators: Sinusoidal and Pseudonoise," J. Audio Eng. Soc., vol. 50, no. 3, Mar. 2002. https://ccrma.stanford.edu/~dattorro/EffectDesignPart3.pdf
- J. Dattorro, "Effect Design, Part 1: Reverberator and Other Filters," J. Audio Eng. Soc., vol. 45, no. 9, Sept. 1997. Part 3's introduction confirms that Parts 1 and 2 appeared in the September and October 1997 issues; Part 1 was not read for these notes.
- T. I. Laakso, V. Välimäki, M. Karjalainen, U. K. Laine, "Splitting the Unit Delay: Tools for Fractional Delay Filter Design," IEEE Signal Processing Magazine, vol. 13, no. 1, pp. 30-60, Jan. 1996, doi:10.1109/79.482137. Bibliographic data confirmed via https://research.fi/en/results/publication/0354097596 and Dattorro's reference [39]. **The full text was not accessed.**
- J. O. Smith III, Physical Audio Signal Processing (PASP), W3K Publishing, 2010, online at https://ccrma.stanford.edu/~jos/pasp/
- O. Niemitalo, "Polynomial Interpolators for High-Quality Resampling of Oversampled Audio" (PDF), http://yehar.com/blog/wp-content/uploads/2009/08/deip.pdf. Year not verified.
- C. Raffel, J. O. Smith, "Practical Modeling of Bucket-Brigade Device Circuits," Proc. DAFx-10, Graz, 2010. https://colinraffel.com/publications/dafx2010practical.pdf
- F. Esqueda, V. Välimäki, J. Parker, "Barberpole Phasing and Flanging Illusions," Proc. DAFx-15, Trondheim, 2015. https://www.ntnu.edu/documents/1001201110/1266017954/DAFx-15_submission_67.pdf/f548fe7c-61f9-432a-9aff-91296de2bc3c
- J. Chowdhury, "Real-time Physical Modelling for Analog Tape Machines," Proc. DAFx-19, Birmingham, 2019. Read from the LaTeX source in the author's repository, https://github.com/jatinchowdhury18/AnalogTapeModel/blob/master/Paper/420_paper.tex, because the DAFx servers timed out. That source may differ from the final proceedings version.
- S. Arnardottir, J. S. Abel, J. O. Smith III, "A Digital Model of the Echoplex Tape Delay," AES 125th Convention, paper 7649, 2008. https://www.aes.org/e-lib/browse.cfm?elib=14800. Only the abstract and citing summaries were seen.
- G. Zames, "On the input-output stability of time-varying nonlinear feedback systems, Part I," IEEE Trans. Automatic Control, vol. AC-11, no. 2, pp. 228-238, 1966 (the small-gain theorem; cited from general knowledge, not re-read).

## 1. Fractional delay and interpolation (Laakso et al. 1996; linear, cubic Lagrange, cubic Hermite, allpass/Thiran, windowed sinc)

### Takeaway
For delay lines whose length is *modulated* (chorus, flanger, vibrato, tape wow, reverb-tank modulation), a stateless 4-point cubic FIR interpolator is the robust default. Either third-order Lagrange or cubic Hermite works. Both have |H| <= 1 (so they are safe inside feedback loops), add no transients, and lose about 0.5 dB at 10 kHz (fs = 48 kHz) in the worst case, against 2 dB for linear interpolation. First-order allpass (Thiran) interpolation is flat in magnitude but stateful. Its transients limit it to slow, small (sub-semitone) modulation or to static fractional delays in lossless loops. Windowed-sinc/polyphase interpolation, or oversampling, is justified only for high-quality pitch paths.

### Cited Findings
- [PAPER: Laakso et al. 1996] This is the standard review of FIR and allpass fractional-delay (FD) filter design. It favours methods that allow fast coefficient updates, and its listed applications include sampling-rate conversion and music synthesis. Only the bibliographic data and abstract-level description were checked here. — [research.fi record](https://research.fi/en/results/publication/0354097596); [DOI](https://doi.org/10.1109/79.482137)
- [PAPER: JOS PASP] When a delay must change smoothly, the read position must be interpolated, or the output shows zipper noise as the length changes. Linear interpolation is cheap and sounds very good when the signal bandwidth is small compared with fs/2. First-order allpass interpolation costs the same as linear and has no gain distortion. JOS suggests it for nearly lossless feedback loops, which are very sensitive to gain errors. — [PASP: Delay-Line Interpolation](https://ccrma.stanford.edu/~jos/pasp/Delay_Line_Interpolation.html)
- [PAPER: Dattorro 1997] Linear interpolation is v[n] = frac·x[n−i−1] + (1−frac)·x[n−i]. Frozen at each instant, it is a set of filters that runs from a pure delay at the coefficient extremes to the averager (1 + z^−1)/2 at frac = 0.5. Dattorro lists its drawbacks:
  1. Amplitude distortion: a low-pass response with a moving zero at Nyquist, heard as a muffled "veil".
  2. Amplitude modulation: flutter, objectionable near unity pitch ratio on bright material.
  3. Phase distortion: the delay error grows with frequency, and only DC is error-free.
  4. Aliasing: worst for large upward pitch changes.
  
  He states that a multivoice chorus built on linear interpolation suffers significantly audible low-pass filtering. — [Dattorro, Effect Design Part 2, §4.5, §5, §6](https://ccrma.stanford.edu/~dattorro/EffectDesignPart2.pdf)
- [PAPER: Dattorro 1997] When frac changes slowly, the time-varying filtering is audible as flutter. When it changes faster than we can perceive, hearing integrates the filters and the result is a static veil. — [Dattorro Part 2, footnote 66](https://ccrma.stanford.edu/~dattorro/EffectDesignPart2.pdf)
- [ESTABLISHED; computed here] Worst-case (frac = 0.5) magnitude at fs = 48 kHz. Formulas: H_lin = (1 + z^−1)/2; Lagrange FIR h(n) = ∏_{k≠n}(D−k)/(n−k) with D = 1.5 (3rd order, 4 taps) or D = 2.5 (5th order, 6 taps); 4-point cubic Hermite weights as below. The response depends only on f/fs, so at fs = 96 kHz, 20 kHz behaves like 10 kHz does at 48 kHz.

  | f | Linear | Lagrange-3 (4 taps) | Hermite (4 taps) | Lagrange-5 (6 taps) |
  |---|---|---|---|---|
  | 5 kHz | −0.47 dB | −0.04 dB | −0.04 dB | −0.00 dB |
  | 10 kHz | −2.01 dB | −0.53 dB | −0.53 dB | −0.16 dB |
  | 16 kHz | −6.02 dB | −3.25 dB | −3.25 dB | −2.01 dB |
  | 20 kHz | −11.74 dB | −8.41 dB | −8.41 dB | −6.67 dB |

- [ESTABLISHED; computed here] At frac = 0.5, 4-point Hermite and 4-point Lagrange-3 have identical weights (−1/16, 9/16, 9/16, −1/16); they differ elsewhere. On a 101 × 400 grid of (frac, frequency), the maximum |H| of both interpolators was 0.000 dB, so neither boosts any frequency. The sum of absolute weights at frac = 0.5 is 1.25, so a worst-case peak overshoot of up to 25% is possible on non-bandlimited input.
- [PAPER: Niemitalo] Formulas for interpolating between y[0] and y[1] at x ∈ [0,1), evaluated as ((c3·x + c2)·x + c1)·x + c0:
  - 4-point cubic Hermite, also called Catmull-Rom (the cardinal spline with derivative −1/2 at x = 1): c0 = y0, c1 = ½(y1 − y−1), c2 = y−1 − (5/2)y0 + 2y1 − ½y2, c3 = ½(y2 − y−1) + (3/2)(y0 − y1).
  - 4-point Lagrange-3: c0 = y0, c1 = y1 − ⅓y−1 − ½y0 − ⅙y2, c2 = ½(y−1 + y1) − y0, c3 = ⅙(y2 − y−1) + ½(y0 − y1).
  
  Counting multiplies in these x-forms gives 9 for each. The cubic B-spline's c0 = ⅙(y−1 + y1) + ⅔y0, which shows it does not pass through the samples: it smooths rather than interpolates. — [Niemitalo, deip.pdf §2.3, §6](http://yehar.com/blog/wp-content/uploads/2009/08/deip.pdf)
- [PAPER: Niemitalo] Niemitalo's "modified SNR" assumes an oversampled input and is computed from the stopband peak after pre-emphasis and pinking. Results for 2x / 4x / 8x / 16x / 32x oversampling:

  | Interpolator | 2x | 4x | 8x | 16x | 32x |
  |---|---|---|---|---|---|
  | Linear | 19.1 dB | 33.8 dB | 47.0 dB | 59.7 dB | 72.0 dB |
  | 4-point Hermite | 23.5 dB | 44.2 dB | 64.0 dB | 83.1 dB | 101.8 dB |
  | 4-point Lagrange-3 | 27.7 dB | 52.8 dB | 77.7 dB | 102.2 dB | 126.6 dB |
  | 6-point Hermite (3rd order) | 30.5 dB | 60.2 dB | 89.1 dB | 116.3 dB | 142.3 dB |
  | 6-point Lagrange-5 | 35.2 dB | 70.9 dB | 107.5 dB | 144.1 dB | 180.5 dB |

  He suggests about 90 dB modified SNR as the target for 16-bit transparency. He finds Hermite's largest sidelobes "punctured", making cubic Hermite potentially useful as a stand-alone resampler. Optimal interpolators allow transparent resampling with only 2x-4x oversampling, while very high oversampling plus linear interpolation is often the best trade-off. — [Niemitalo §5, §7, §9](http://yehar.com/blog/wp-content/uploads/2009/08/deip.pdf)
- [PAPER: JOS PASP] Lagrange interpolation is the unique order-N polynomial through N+1 points. Its basis polynomials l_k(x) = ∏_{j≠k}(x − x_j)/(x_k − x_j) reduce to linear interpolation at first order. For infinitely many equally spaced samples they converge to shifted sinc functions, a result JOS attributes to Borel (1899). The Nth-order Lagrange FD filter equals a binomial-windowed sinc: h_D(n) = C(D)·w(n)·sinc(n − D), with w(n) = binom(N, n) and C(D) = (−1)^N·π(N+1)/sin(πD)·binom(D, N+1). The window tends to a Gaussian and widens as N grows. — [PASP: Lagrange Interpolation](https://ccrma.stanford.edu/~jos/pasp/Lagrange_Interpolation.html); [PASP: Relation to Sinc Interpolation](https://ccrma.stanford.edu/~jos/pasp/Relation_Lagrange_Sinc_Interpolation.html)
- [PAPER: JOS PASP] Any real FIR interpolator gives an integer delay at ωT = π unless its gain there is zero. To avoid a high-frequency phase-delay discontinuity, the delay must stay within half a sample of one integer (JOS calls this the "capture zone"), whatever the order. Discontinuity-free ranges are N/2 − 1/2 < D < N/2 + 1/2 for even N, and (N+1)/2 − 1/2 < D < (N+1)/2 + 1/2 for odd N. Variations larger than one sample cannot avoid the HF discontinuity. With odd orders, the centred range (N/2 ± 1/2) keeps |H| <= 1 but has a phase-delay jump at high frequencies when crossing the middle delay. The shifted range avoids the jump, but its gain can exceed 1, which threatens feedback-loop stability. — [PASP: Avoiding Discontinuities When Changing Delay](https://ccrma.stanford.edu/~jos/pasp/Avoiding_Discontinuities_When_Changing.html); [PASP: Odd-Order Lagrange Summary](https://ccrma.stanford.edu/~jos/pasp/Odd_Order_Lagrange_Interpolation_Summary.html)
- [PAPER: JOS PASP] Thiran allpass FD filter for delay Δ = N + δ: a_k = (−1)^k·binom(N,k)·∏_{n=0}^{N}(Δ − N + n)/(Δ − N + k + n), with a_0 = 1. It has maximally flat group delay at DC. Stability is guaranteed for sufficiently large Δ, with Δ ≈ order as the rule of thumb. The mean group delay of any stable Nth-order allpass is N samples. The often-quoted condition D > N − 1 was **not confirmed** in this session. — [PASP: Thiran Allpass Interpolators](https://ccrma.stanford.edu/~jos/pasp/Thiran_Allpass_Interpolators.html)
- [PAPER: Dattorro 1997] Dattorro's first-order allpass interpolator is v[n] = x[n−i−1] + (1 − frac)·x[n−i] − (1 − frac)·v[n−1]. Its "warped" form uses the coefficient (1 − frac)/(1 + frac), approximated in practice by the first five Taylor terms. Main points:
  - It is useful mainly for microtonal pitch changes, below ±1 semitone.
  - Its dominant artifact is the transient response caused by the time-varying coefficient, because filter states are not adjusted when coefficients change. This limits the transposition range to about ±1 semitone.
  - Truncation noise recirculates through the pole at Nyquist.
  - Without warping, the coefficient must be offset by a constant 1/256 sample to avoid long Nyquist oscillation at frac = 0.
  - Measured THD+N (400 Hz sine, 0.1 Hz sinusoidal LFO, 44.1 kHz, 24-bit fixed-point DSP, Audio Precision analyzer): linear −78 to −88 dB; unwarped allpass −53 to −59 dB; warped allpass −77 to −85 dB, an improvement of 26 dB.
  - Conclusion: warped allpass reaches parity with linear in THD+N and is preferred in the microtonal region because it removes linear interpolation's amplitude distortion; phase distortion remains.
  
  — [Dattorro Part 2, §5.1-5.5](https://ccrma.stanford.edu/~dattorro/EffectDesignPart2.pdf)
- [PAPER: Dattorro 1997] Dattorro ties aliasing to phase distortion. If the polyphase filters are allpass with ideally constant delay, the prototype is perfectly bandlimited and low-frequency aliasing becomes impossible. Phase distortion therefore implies some aliasing. — [Dattorro Part 2, footnote 78](https://ccrma.stanford.edu/~dattorro/EffectDesignPart2.pdf)
- [PAPER: JOS PASP] Allpass interpolator transient: as Δ → 0 the pole at z = −η approaches the unit circle and the transient lengthens, ringing near fs/2. The time constant is about 1/(1 − R) samples for pole radius R, and a 60 dB decay takes about 7 time constants. The ringing is said to be inaudible at sampling rates above about 40 kHz. The remedy is to limit the pole radius to meet a maximum T60. JOS's example: T60 <= 100 ms at fs = 10 kHz gives η <= 0.993, i.e. a delay range of [0.00351, 1.00351]. — [PASP: Minimizing First-Order Allpass Transient](https://ccrma.stanford.edu/~jos/pasp/Minimizing_First_Order_Allpass_Transient.html)
- [VENDOR DOC: JUCE] `juce::dsp::DelayLine` offers four interpolation types:
  - None: for constant integer delays or lo-fi effects.
  - Linear: low cost, modulation-friendly, adds a low-pass effect.
  - Lagrange3rd: more expensive than linear but reduces the low-pass effect while staying suitable for real-time modulation.
  - Thiran (1st order): very efficient and flat in amplitude but less accurate in phase. It is stateful, and the docs call it unsuitable for fast delay modulation.
  
  In the source, Thiran moves the fractional part into [0.618, 1.618) by borrowing one integer sample whenever the fraction is below 0.618 and the integer part is at least 1, then sets alpha = (1 − frac)/(1 + frac). The class docs advise smoothing real-time delay changes with a ramp or a low-pass filter. — [JUCE juce_DelayLine.h](https://github.com/juce-framework/JUCE/blob/master/modules/juce_dsp/processors/juce_DelayLine.h); [JUCE DelayLine docs](https://docs.juce.com/master/classdsp_1_1DelayLine.html)
- [PAPER: Välimäki, Laakso & Mackenzie 1995, via Dattorro] Methods to eliminate transients in time-varying allpass FD filters: V. Välimäki, T. I. Laakso, J. Mackenzie, "Elimination of Transients in Time-Varying Allpass Fractional Delay Filters with Application to Digital Waveguide Modeling," Proc. ICMC 1995, Banff, pp. 327-334. Not read here. — [Dattorro Part 2, ref. 45](https://ccrma.stanford.edu/~dattorro/EffectDesignPart2.pdf)
- [PAPER: Dattorro 1997, public description of a commercial device] The E-mu Proteus (1989) and its relatives used seventh-order interpolation polynomials designed by Remez exchange toward a Lagrange-like target with lower stopband maxima (the G-chip; US patent 5,111,727). — [Dattorro Part 2, footnote 71](https://ccrma.stanford.edu/~dattorro/EffectDesignPart2.pdf)
- [PAPER: Esqueda et al. 2015] In a time-varying comb (flanger) using third-order Lagrange FD, the notch sweep at high frequencies was less uniform than at low frequencies. The authors attribute this to the interpolator's low-pass response and note that a higher-order filter reduces it. — [Esqueda, Välimäki, Parker, DAFx-15, §3](https://www.ntnu.edu/documents/1001201110/1266017954/DAFx-15_submission_67.pdf/f548fe7c-61f9-432a-9aff-91296de2bc3c)

### Inferences
- [HYPOTHESIS] Default for every modulated tap: 4-point Lagrange-3, which has higher image rejection than Hermite per Niemitalo and is JUCE's modulation-safe choice. Offer cubic Hermite as an alternative because its interpolant has a continuous first derivative. Use linear only for an "economy/lo-fi" mode or inside an internally oversampled path, since at 2x fs its HF loss at 20 kHz equals the 10 kHz/48 kHz figure (−2.0 dB). Use integer reads for static taps where the delay is an integer.
- [HYPOTHESIS] Use first-order allpass (Thiran) only for *static* fractional delays in loops that must be lossless, such as freeze or infinite repeat, where FIR droop would make high frequencies decay on every pass. Keep frac in [0.618, 1.618) as JUCE does. It could also be an optional "flat" chorus mode with slow, sub-semitone modulation, as Dattorro proposes, but it must be validated by measurement against cubic.
- [HYPOTHESIS] FIR interpolation flutter is worst where frac moves slowly: at LFO turning points (where dD/dt → 0) and in slow sweeps. frac completes one 0→1 cycle each time the delay changes by one sample, so the HF gain ripple has rate |D'|·fs. For a ±0.63% chorus at 48 kHz that is up to about 300 Hz, falling to 0 at the turning points. Cubic interpolation reduces the ripple depth at 10 kHz from about 2 dB to about 0.5 dB (table above). This agrees with Dattorro's observation of flutter near unity pitch ratio.
- [HYPOTHESIS] With 4-point interpolation the read position needs one sample of "future" margin (taps at i−1 … i+2), so the minimum modulated delay is at least 1 sample, preferably 2. Flangers that sweep toward 0 ms must clamp at this minimum or use a through-zero topology (Section 2).
- [HYPOTHESIS] Aliasing from upward pitch change matters only when the pitch ratio r is far from 1. Content above fs/(2r) folds back; for chorus and flanger ratios up to about 1.03 at 48 kHz that is roughly 23.3-24 kHz, which is negligible. Deep vibrato, tape-speed effects or pitch shifting need an anti-aliased (oversampled or sinc) path.
- [HYPOTHESIS] For the reverb engine's modulated delay lines (out of scope here, but they share the same core), the same cubic choice keeps loop gain <= 1 and avoids the allpass transients that would otherwise be excited continuously by modulation.

### Gaps
- The full text of Laakso et al. (1996) was not accessed. Their error tables (bandwidth versus error for given orders) and windowed-sinc FD design results are therefore not quoted.
- No source was found that quantifies *audibility* thresholds for interpolation flutter in chorus or flanger at modern floating-point precision. Dattorro's measurements are from 24-bit fixed-point hardware.
- Rocchesso's "Fractionally-addressed delay lines" (arXiv cs/0005022, https://arxiv.org/pdf/cs/0005022), directly relevant to time-varying interpolation, was identified but not read.
- Niemitalo's metric assumes an oversampled input. No equivalent comparison for full-band (1x) delay-line modulation was found.

## 2. Modulated delays: vibrato, flanger, chorus, ensemble, phaser distinctions, comb responses, pitch deviation, through-zero flanging, BBD modelling

### Takeaway
Vibrato, flanger, chorus, doubling and echo are one circuit: a delay line, a modulated interpolated tap, and blend, feedforward and feedback gains. They differ mainly in delay range and coefficients (Dattorro). A flanger uses short delays (0-10 ms, strongest below about 1 ms) and wants deep, moving notches, often with feedback. A chorus uses longer delays (about 1-30 ms, nominal about 5-10 ms) and wants pitch and time "independence" with *shallow* notches, so no or negative feedback and taps fed back from a fixed point. Vibrato is the wet signal only. A phaser instead uses an allpass cascade, so its notches are not harmonically spaced. The instantaneous pitch ratio of a modulated read is 1 − D' (Dattorro). Through-zero flanging requires delaying the dry/reference path, which costs latency.

### Cited Findings
- [PAPER: Dattorro 1997] One "industry standard" circuit (Fig. 36) covers vibrato, flanger, chorus, doubling and echo:
  - Output = blend·(delay-line input) + feedforward·(modulated tap).
  - A feedback path from a **fixed** tap at the modulation centre (the "same tap center") is subtracted at the delay input.
  - Transfer function, as far as it can be read from the extracted text: H(z) = (blend + feedforward·z^−i)/(1 + feedback·z^−D), with D the fixed centre tap.
  - With feedforward = 1 and blend = feedback, |H| = 1 when i = D (an allpass approximation).
  - For flanging, blend = feedforward gives maximum trough depth.
  - Maximum feedback magnitude for stability is 0.9999999 (q23).
  - Dattorro avoids feeding back a *modulated* tap, because feedback of pitch-changed signal accumulates pitch change and quickly becomes objectionable.
  
  — [Dattorro Part 2, §6](https://ccrma.stanford.edu/~dattorro/EffectDesignPart2.pdf)
- [PAPER: Dattorro 1997] Table 6, knob settings (blend / feedforward / feedback). The extracted PDF text misaligned the rows. This reconstruction uses the constraints stated in the text (white chorus: FF = 1 and blend = FB; flanger: blend = FF; echo: one knob at zero):

  | Effect | Blend | Feedforward | Feedback |
  |---|---|---|---|
  | Vibrato | 0 | 1 | 0 |
  | Flanger | 0.7071 | 0.7071 | −0.7071 |
  | Industry-standard chorus | 1.0 | 0.7071 | 0 |
  | White chorus | 0.7071 | 1.0 | 0.7071 |
  | Doubling | 0.7071 | 0.7071 | 0 |
  | Echo | 1.0 | ≤1.0 | <1.0 |

  For echo, a first-order low-pass sits in the paths to simulate air absorption and modulation is off. — [Dattorro Part 2, Table 6 and footnote 82](https://ccrma.stanford.edu/~dattorro/EffectDesignPart2.pdf)
- [PAPER: Dattorro 1997] Table 7, approximate delay ranges in ms (onset / nominal / end). The echo end value is illegible in the extracted text. Wikipedia's "Dattorro industry scheme" article lists the same vibrato, flange, chorus and doubling ranges.

  | Effect | Onset | Nominal | End |
  |---|---|---|---|
  | Vibrato | 0 | minimal | 5 |
  | Flange | 0 | 1 | 10 |
  | Chorus | 1 | 5 | 30 |
  | Doubling | 10 | 20 | 100 |
  | Echo | 50 | 80 | illegible |

  Further points from the same section:
  - The "strong flange zone" is roughly the first 1 ms of the delay line.
  - Chorus and flanger are distinguished primarily by their minimum delay. The chorus minimum is larger so that the chorus does not flange.
  - Vibrato works well with about 1 ms nominal delay. Slow microtonal vibrato mixed with the dry signal gives chorus.
  - Doubling modulation is best randomized.
  - A fixed delay of about 80 ms gives the "Elvis Presley echo" (an anecdote credited to George Martin).
  
  — [Dattorro Part 2, Table 7, §6.1, §6.2.12](https://ccrma.stanford.edu/~dattorro/EffectDesignPart2.pdf); [Wikipedia: Dattorro industry scheme](https://en.wikipedia.org/wiki/Dattorro_industry_scheme) (seen only as a search-result summary)
- [PAPER: Dattorro 1997] "White chorus" example: centre tap 400 samples at 44.1 kHz (about 9.1 ms), peak excursion about 350 samples (about 7.9 ms), rate about 0.15 Hz. The name means negative feedback plus allpass interpolation, used to minimize spectral aberration. Keep the chorus free of nonlinearity, because many guitarists use it constantly and want it clean. Flangers, by contrast, can benefit from a mild memoryless nonlinearity placed before the whole effect. Allpass (rather than linear) interpolation keeps the flanger's high-frequency troughs deep. — [Dattorro Part 2, §6, §6.1](https://ccrma.stanford.edu/~dattorro/EffectDesignPart2.pdf)
- [PAPER: Dattorro 1997] Stereo: two circuits driven by a quadrature (90°) LFO create a moving stereo field even from mono input, through the inter-channel time-difference (Haas) cue. Dattorro recommends an output stereo-field or pan control, and a switch for in-phase or antiphase modulation. A stereo *flanger* should normally use same-phase modulation in both channels; otherwise acoustic mixing in air weakens the comb filtering. — [Dattorro Part 2, §6.1](https://ccrma.stanford.edu/~dattorro/EffectDesignPart2.pdf)
- [PAPER: JOS PASP] Flanger equations:
  - Basic flanger: y(n) = x(n) + g·x[n − M(n)].
  - Sinusoidal sweep: M(n) = M0·[1 + A·sin(2π f n T)], with f = speed and A = excursion. JOS notes that A and the average delay M0 are often not user controls.
  - For g > 0, peaks lie at ω_k = 2πk/M. With g = 1, notches lie halfway between, at ω_k + π/M, so they are spaced fs/M Hz apart.
  
  The delay stays within a few milliseconds, below the echo threshold. LFO shapes are triangular, sinusoidal, or exponential (triangular on a log-frequency scale). Notch *motion* is essential, because static notches are mere coloration. Sweeping fast enough produces audible Doppler, which approximates the Leslie effect. The feedback control adds a feedback comb around the feedforward comb, built like a Schroeder allpass. — [PASP: Flanging](https://ccrma.stanford.edu/~jos/pasp/Flanging.html); [Flanger Speed and Excursion](https://ccrma.stanford.edu/~jos/pasp/Flanger_Speed_Excursion.html); [Flanger Feedback Control](https://ccrma.stanford.edu/~jos/pasp/Flanger_Feedback_Control.html)
- [PAPER: JOS PASP] The feedback comb y(n) = x(n) + g·y(n − M) is stable iff |g| < 1; with |g| > 1 each echo is louder than the last. — [PASP: Feedback Comb Filters](https://ccrma.stanford.edu/~jos/pasp/Feedback_Comb_Filters.html)
- [ESTABLISHED; derivation] Comb filter responses:
  - Feedforward comb H = 1 + g·z^−M, |H|² = 1 + g² + 2g·cos(ωM). For g > 0, notches fall at ω = (2k+1)π/M. For g < 0 (the "inverted" flanger), notches fall at ω = 2πk/M, *including DC*, which thins the bass.
  - Feedback comb H = 1/(1 − g·z^−M). Peaks of height 1/(1 − |g|) fall at ω = 2πk/M for g > 0 and at ω = (2k+1)π/M for g < 0; troughs are 1/(1 + |g|).
  - Echo decay: after k repeats the amplitude is g^k, so T60 = 3·D_s/(−log10|g|), where D_s is the delay in seconds. Inversely, g = 10^(−3·D_s/T60). Example (computed here): D = 500 ms with g = 0.5 gives T60 ≈ 4.98 s, about 10 repeats.
- [PAPER: Esqueda et al. 2015] In a digital flanger, typical LFO rates are 0-3 Hz and the maximum delay can reach 15 ms (citing JOS). The paper defines phasing as an allpass cascade added to the dry signal, each allpass section creating one notch; the number and distribution of notches are the main difference from flanging. For a *barberpole* (endlessly rising) flanger, two cascaded combs are driven by sawtooth delay LFOs, with a second delay line offset by 90° and crossfade gains (triangular LFOs) that hide the delay resets. Dmin should exceed Dmax/2, and the illusion works best at slow rates: 0.1 Hz in the example, with the notch-filter phaser version working best below 0.3 Hz. A third method uses single-sideband frequency shifting plus delay (Bode). — [Esqueda et al., DAFx-15, §1-§4](https://www.ntnu.edu/documents/1001201110/1266017954/DAFx-15_submission_67.pdf/f548fe7c-61f9-432a-9aff-91296de2bc3c)
- [PAPER: Dattorro 1997] Phasers are cascades of allpass sections with time-varying elements. Their troughs are generally not harmonically spaced; first-order sections give "harmonically stretched" troughs. Global feedback deepens the perceived troughs. — [Dattorro Part 2, footnote 81](https://ccrma.stanford.edu/~dattorro/EffectDesignPart2.pdf)
- [PAPER: Dattorro 1997] Pitch deviation: with read index i.frac = NOMINAL + WIDTH·sin(Ω_E·nT), where WIDTH is in samples and Ω_E = 2π·f_LFO, the pitch change ratio is 1 − WIDTH·Ω_E·T·cos(Ω_E·nT), with extrema 1 ∓ WIDTH·Ω_E·T. In general the ratio is 1 − dD/dn. A triangle LFO gives piecewise-constant instantaneous frequency, which Dattorro calls unnatural. A constant pitch change needs a linearly ramping delay (i.frac = NOMINAL + (1 − ratio)·n), which eventually runs out of buffer. A negative ratio would mean reading backward in time. — [Dattorro Part 2, §4.4](https://ccrma.stanford.edu/~dattorro/EffectDesignPart2.pdf)
- [ESTABLISHED; computed here from Dattorro's formula, max ratio deviation = 2π·f·A] Examples:

  | Setting | Depth A | Rate f | Peak pitch deviation |
  |---|---|---|---|
  | Chorus | 2 ms | 0.5 Hz | ±0.63% (+10.8 / −10.9 cents) |
  | Deep chorus | 5 ms | 1 Hz | ±3.1% (+53.6 / −55.3 cents) |
  | Slow flanger | 2 ms | 0.2 Hz | ±4.4 cents |
  | Vibrato | 1 ms | 5 Hz | ±54 cents |
  | Dattorro white chorus | 7.94 ms | 0.15 Hz | ±13 cents |
  | Fast ensemble component | 0.5 ms | 6 Hz | ±32-33 cents |

- [PAPER: JOS PASP] Chorus simulates a unison ensemble by making independently modified copies of the input. The modifications are delay, frequency shift and amplitude modulation; time-varying delay lines cover the first two qualitatively. An efficient form uses multiple interpolating taps that oscillate around fixed tapped-delay-line positions, each panned separately. The tap modulation frequency can be set to give a prescribed Doppler frequency shift. — [PASP: Chorus Effect](https://ccrma.stanford.edu/~jos/pasp/Chorus_Effect.html)
- [LORE] Public descriptions of Solina-style string ensembles: three BBD delay lines; each modulated by a mix of a slow LFO (about 0.6 Hz) and a fast one (about 6 Hz); the modulation phases are 120° apart; the output is essentially wet-only, with TCA350Y BBDs cited. These come from forum posts, not schematics checked here. A Csound "SolinaChorus" plugin implements a two-LFO-pair version, but the meaning of its parameters was not verified. — [KVR thread](https://www.kvraudio.com/forum/viewtopic.php?p=2620101); [PJRC forum](https://forum.pjrc.com/showthread.php?p=207908); [VCV community](https://community.vcvrack.com/t/solina-string-ensemble/21785); [Csound SolinaChorus source](https://hackage.haskell.org/package/csound-expression-typed-0.2.4/docs/src/Csound.Typed.Plugins.SolinaChorus.html)
- [VENDOR DOC, unverified; page now 404] Universal Audio's description, seen only as a search snippet: the Roland CE-1 and Dimension D both rely on BBDs; faithful emulation required modelling the BBD response and the delay trajectory; the Dimension D forms its wet output from several copies of the input. — [UA WebZine 2005 (dead link)](https://www.uaudio.com/webzine/2005/april/text/content2.html)
- [LORE] An analysis of BBD clock modulation makes several points:
  - The BBD delay is N/(2·f_clock).
  - Pitch follows the *rate of change* of delay, not the clock frequency.
  - Because the delay integrates clock periods, a sine-modulated clock does not give a sine delay, and a square LFO gives three output-frequency levels.
  - The author states that 0.1-10 Hz LFO rates cover almost all chorus pedals and that chorus delays are often 5-20 ms.
  
  The article is flagged by its own author as superseded and partly wrong. — [Electric Druid](https://electricdruid.net/investigations-into-what-a-bbd-chorus-unit-really-does/)
- [VENDOR DOC/press: Sound On Sound] Through-zero flanging:
  - Originally done with two tape machines playing the same material, one varied in speed and **polarity-inverted**. The signals cancel at the moment the machines re-synchronize, the climax of the sweep. Non-inverted flanging sounds "zinging"; inverted sounds hollow.
  - Digital delays cannot reach into the future, so an ordinary flanger never quite reaches zero.
  - Emulation: delay the reference path by a fixed amount (2 ms in the example) and let the modulated path (starting at 1.5 ms) sweep past it, with polarity inverted.
  - This adds 2 ms of latency; the article suggests moving the track earlier.
  
  — [SOS: Vintage flanging](https://www.soundonsound.com/sound-advice/vintage-flanging)
- [PAPER: Raffel & Smith 2010] BBD facts:
  - Total delay = N/(2·f_cp), with N stages.
  - A flanger needs about 10 ms maximum delay; with 1024 stages that means a 51.2 kHz clock and a 25.6 kHz input bandlimit. A 4096-stage, 300 ms echo needs about 6.83 kHz, so a bandlimit of about 3.41 kHz.
  - Anti-aliasing and reconstruction use Sallen-Key low-pass filters, typically 3rd order before the BBD and 3rd order plus a 2nd-order "corner correction" after it. Cutoff is 1/3-1/2 of the clock, and some echoes go as low as 1.5 kHz.
  - SNR is about 60 dB near maximum level. Insertion gain is 0-2 dB, rolling off to −4 to −6 dB at Nyquist.
  - Companders (570/571) have ratio 2; the averaging capacitor is 0.22-1 µF with an internal 10 kΩ. They can be modelled as a full-wave rectifier feeding a one-pole low-pass.
  - THD is about 1% per 1024 stages and does not depend much on level (it is not clipping). It can be approximated by f(x) = x − a·x² − b·x³ + a for |x| < 1, with smooth clipping outside.
  - An accurate aliasing model uses a fixed N-stage buffer clocked by a virtual clock, with resampling; a simpler model uses an interpolated delay line.
  - For chorus, flanger and vibrato (≤1024 stages, short delays), many model components can be omitted. For echoes, distortion accumulates through recirculation.
  - Common chips: MN3007/MN3207 (1024 stages) and MN3005/MN3205 (4096 stages).
  
  — [Raffel & Smith, DAFx-10](https://colinraffel.com/publications/dafx2010practical.pdf)

### Inferences
- [HYPOTHESIS] One modulated-tap engine can implement chorus, flanger, vibrato and doubling by exposing Dattorro's three coefficients, a choice of fixed or modulated feedback tap, delay range presets per mode, and N voices. This is the natural ZUEIM building block.
- [HYPOTHESIS] Feedback polarity is a first-class flanger control. Positive feedback reinforces the peaks at 2πk/M; negative feedback moves them to odd multiples of π/M. Together with dry and wet polarity, this gives the "positive / inverted" flanger families, and the inverted family needs care with bass loss.
- [HYPOTHESIS] Through-zero mode: delay the dry path by a fixed D_ref (for example 1-2 ms, which is 48-96 samples at 48 kHz) and sweep the wet path over [D_min, 2·D_ref], with optional polarity inversion. Because the dry path is delayed, the plugin must report constant latency (D_ref) to the host. Making it constant whenever TZ is available avoids latency changes at run time.
- [HYPOTHESIS] Chorus voices should never feed back a modulated tap. If feedback is wanted (white chorus), take it from the fixed centre tap. A flanger may feed back the modulated tap, since that is the classic "jet" resonance, but its feedback gain must respect the modulation-aware cap derived in the Implications section.
- [HYPOTHESIS] A vintage BBD colour option should reproduce the delay-dependent bandwidth (low-pass cutoff tracking N/(2·D)), mild level-independent harmonic distortion (polynomial), compander pumping, and roughly −60 dB noise. Each is optional and documented, following Raffel & Smith's ranking of what matters for short versus long delays.

### Gaps
- The Zölzer DAFX (2nd ed.) delay-effect parameter table could not be verified. A search found conflicting "typical" ranges in lecture notes (for example vibrato 5-10 ms at 5-14 Hz, flanger 0-15 ms, chorus 10-25 ms, per a Cardiff University lecture seen only as a search snippet: https://users.cs.cf.ac.uk/dave/Multimedia/PDF/07_3_Audio_Effects_Delays.pdf). "Typical ranges" vary by source and should be treated as presets, not standards.
- No primary schematic-level analysis of Dimension D, Juno-60 or CE-1 was obtained. Values such as Juno MN3009 delays come from forum claims only.
- The "Holmes & van Walstijn"-type combined BBD model (DAFx archive "A Combined Model for a Bucket Brigade Device and its Input and Output Filters", https://dafx.de/paper-archive/details/KbFTgvcTMmHQ2bHZvOUekw) and DAFx-25 BBD antialiasing work were found but not read.
- No perceptual study on the detectability of chorus pitch deviation (in cents) was found.

## 3. LFO design: shapes, smoothing, random modulation, multi-phase, avoiding periodicity

### Takeaway
For delay modulation the delay *waveform* sets the *pitch* waveform through its derivative. Sine delay gives smooth pitch; triangle delay gives square-wave pitch, which Dattorro calls "unnatural"; a stepped delay gives clicks. A phase-accumulator LFO evaluated per sample, with C1-continuous shapes, deterministic seeded pseudo-random sources and per-voice phase offsets, covers chorus, ensemble, flanger and tape needs. Combining incommensurate slow and fast components, as the Solina-type ensembles reportedly do, reduces audible periodicity.

### Cited Findings
- [PAPER: Dattorro 1997] A triangular delay LFO gives piecewise-constant instantaneous frequency, which is unnatural. Sinusoidal delay modulation gives sinusoidal pitch deviation. Doubling modulation is best randomized. — [Dattorro Part 2, §4.4, footnote 84](https://ccrma.stanford.edu/~dattorro/EffectDesignPart2.pdf)
- [PAPER: Dattorro 2002] Five LFO topologies, with notes:
  - Direct form: one multiply, poles exactly on the unit circle under quantization, but noisy and not quadrature.
  - Coupled form: four multipliers, low truncation noise.
  - First and second modified coupled forms: two multipliers each, with quadrature outputs. The amplitude deviation when the frequency changes was found empirically to be under 1 dB over a useful LFO range.
  - Normalized waveguide oscillator (Smith & Cook): allows instantaneous frequency change *without* amplitude change.
  
  Modified coupled forms are routinely run below 1 Hz, with 0.1 Hz typical. — [Dattorro Part 3, §7](https://ccrma.stanford.edu/~dattorro/EffectDesignPart3.pdf)
- [PAPER: Dattorro 2002] Pseudonoise from maximal-length shift registers:
  - Example: a 23-bit generator with feedback b23[n+1] = b6[n] ⊕ b1[n], period M = 2^23 − 1. Maximal-length periods are always odd.
  - The single-bit output is spectrally white: its circular autocovariance is a Kronecker delta, periodic in M.
  - The multibit (word) output is uniformly distributed over a period when the number of output bits equals the register length.
  - Filtering tends to make the amplitude distribution Gaussian (central limit theorem).
  
  The generator is deterministic and therefore reproducible from its seed state. — [Dattorro Part 3, §8](https://ccrma.stanford.edu/~dattorro/EffectDesignPart3.pdf)
- [PAPER: JOS PASP] Flanger LFO shapes listed: triangular, sinusoidal and exponential (triangular on a log-frequency scale). — [PASP: Flanger Speed and Excursion](https://ccrma.stanford.edu/~jos/pasp/Flanger_Speed_Excursion.html)
- [PAPER: Esqueda et al. 2015] When a sawtooth LFO drives a delay, each ramp reset causes a sudden change. The barberpole design hides it with a second, 90°-offset delay line and synchronized crossfade-gain LFOs. Triangular gain LFOs give a linear crossfade. — [Esqueda et al., DAFx-15, §3](https://www.ntnu.edu/documents/1001201110/1266017954/DAFx-15_submission_67.pdf/f548fe7c-61f9-432a-9aff-91296de2bc3c)
- [PAPER: Dattorro 1997] Quadrature (90°) LFOs for stereo chorus, with optional in-phase or antiphase. — [Dattorro Part 2, §6.1](https://ccrma.stanford.edu/~dattorro/EffectDesignPart2.pdf)
- [LORE] Solina-type ensembles: sum of a slow (about 0.6 Hz) and a fast (about 6 Hz) LFO, with three phases 0°/120°/240°. — [KVR thread](https://www.kvraudio.com/forum/viewtopic.php?p=2620101)
- [LORE] Chorus LFO rates of about 0.1-10 Hz cover most pedals. — [Electric Druid](https://electricdruid.net/investigations-into-what-a-bbd-chorus-unit-really-does/)

### Inferences
- [HYPOTHESIS] Use a double-precision phase accumulator φ ∈ [0,1) per LFO, advanced each sample by f/fs, with the output computed by a polynomial or table sine. This gives exact phase control for tempo sync, per-voice offsets and reset on transport, and avoids the amplitude drift of recursive oscillators. Dattorro's recursive forms target fixed-point DSPs; in float they are only an optimization.
- [HYPOTHESIS] Evaluate delay-modulation LFOs per sample, or at control rate with *cubic* interpolation. A control-rate LFO with linear interpolation makes the delay piecewise linear and therefore the pitch piecewise constant. That generalizes Dattorro's triangle remark and creates a stepped pitch with sidebands at the control rate.
- [HYPOTHESIS] Shape rules by target:
  - Delay targets: sine (default), smoothed triangle (corners rounded, for example by a short raised-cosine blend or a 2-pole low-pass, so pitch steps become ramps), and smoothed random (C1).
  - Saw and square on delay are allowed only through the dual-read-head crossfade mechanism (Esqueda) or with heavy smoothing.
  - Gain, pan and filter targets may use any shape, slew-limited to about 1-5 ms to prevent clicks.
- [HYPOTHESIS] Smoothed random: draw values from a seeded PRNG (or Dattorro's LFSR) at the random "rate", then interpolate with cubic Hermite (C1-continuous, so pitch stays continuous) or pass through a 2-pole low-pass. Linear interpolation of random points gives stepped pitch. Filtering pushes values toward a Gaussian distribution (Dattorro), so clamp the output or normalize its variance to keep the depth parameter meaningful.
- [HYPOTHESIS] Reproducibility: store the seed in plugin state, derive per-voice streams by seed splitting, and reset generators and phases on transport start when sync is on. Offline bounces and real-time playback then match, and block size cannot change the output.
- [HYPOTHESIS] Avoiding audible periodicity: (a) mix a sine with a smoothed-random component; (b) use incommensurate rate ratios between voices and between the slow and fast components, for example ratios near the golden ratio; (c) randomize start phases per instance; (d) add slow "drift" modulation of rate and depth.

### Gaps
- No peer-reviewed perceptual study was found on how quickly listeners detect the periodicity of chorus or ensemble modulation, or on preferred random-modulation bandwidths.
- No primary source was found specifically on band-limiting LFO shapes for delay modulation. The recommendations above are derived from Dattorro's derivative relation.

## 4. Feedback delays: stability, filtered, saturated, diffused, cross-fed, ping-pong, multi-tap, ducking, freeze, reverse, tape- and analog-inspired

### Takeaway
A feedback delay is guaranteed stable when the total loop gain stays below 1 at every frequency. That holds if every loop element is "passive": filters with |H| <= 1, allpass diffusers, centred cubic or linear interpolators, saturators with |f(x)| <= |x|, a cross-feedback matrix with spectral norm <= 1, and a scalar feedback below 1 (small-gain argument). Time-varying delays and FIR overshoot need a small extra margin. Ping-pong is a 2×2 cross-feedback whose mid (mono) component can be made to behave exactly like a mono delay. Ducking is an input-driven gain on the wet output. Reverse uses 50%-overlap windowed grains. Tape and BBD flavours add loss filters, wow and flutter modulation, bandlimiting, companding and mild nonlinearity.

### Cited Findings
- [PAPER: JOS PASP] Feedback comb stability: |g| < 1. — [PASP: Feedback Comb Filters](https://ccrma.stanford.edu/~jos/pasp/Feedback_Comb_Filters.html)
- [PAPER: Dattorro 1997] Maximum feedback magnitude is 0.9999999 (q23) for stability in all effects of the unified circuit. Echo uses first-order low-pass filters in the paths to simulate absorption, with the cutoff as a user knob. Modulated taps should not be fed back in chorus, because pitch change accumulates. — [Dattorro Part 2, §6, footnote 82](https://ccrma.stanford.edu/~dattorro/EffectDesignPart2.pdf)
- [ESTABLISHED] Small-gain theorem: a feedback interconnection of two (possibly nonlinear, time-varying) systems with finite gains γ1 and γ2 is input-output stable if γ1·γ2 < 1 (G. Zames, IEEE Trans. Automatic Control, AC-11(2), 1966; full reference at top). For an LTI loop this reduces to max over ω of |G_loop(e^jω)| < 1, and it holds for any delay lengths.
- [PAPER: JOS PASP] A *lossless* feedback-matrix prototype gives infinite reverberation time and serves as the starting point for a feedback delay network; losses are then added to set the decay. — [PASP: Choice of Lossless Feedback Matrix](https://ccrma.stanford.edu/~jos/pasp/Choice_Lossless_Feedback_Matrix.html)
- [PAPER: Raffel & Smith 2010] In BBD echoes the distortion of about 1% per 1024 stages accumulates as the signal recirculates and becomes audible. Analog delays can self-oscillate when loop gain is high, with circuit noise as the seed. Their BBD polynomial includes a constant term so the output averages around zero, avoiding DC build-up. The input is bandlimited *before* the nonlinearity, which avoids aliasing. — [Raffel & Smith, DAFx-10, §4.3-4.5](https://colinraffel.com/publications/dafx2010practical.pdf)
- [PAPER: Chowdhury 2019] Tape model:
  - Playback loss: V = V0·e^(−kd)·[(1 − e^(−kδ))/(kδ)]·[sin(kg/2)/(kg/2)], with k = 2πf/v, d = head-tape spacing, δ = tape thickness, g = playback gap and v = tape speed. The filter therefore depends on tape speed.
  - It is implemented as an FIR from the inverse DFT, order 100 in the example (spacing 20 µm, gap 5 µm, thickness 35 µm, 15 ips). The TC-260 runs at 3.75 or 7.5 ips.
  - Hysteresis uses the Jiles-Atherton model solved with RK4. Lower-order implicit methods became unstable for high-frequency input, especially with bias.
  - Bias is I_head = I_in + B·cos(2π·f_bias·nT). The TC-260 bias is 55 kHz with gain 5 relative to the input, recovered by a 24 kHz low-pass.
  - Wow and flutter were characterized by recording a 1000-pulse train through the machine and fitting a periodic timing function, at 7.5 and 3.75 ips. That function drives a modulated delay line, using a method similar to Arnardottir et al. 2008.
  
  — [Chowdhury, DAFx-19 source (420_paper.tex)](https://github.com/jatinchowdhury18/AnalogTapeModel/blob/master/Paper/420_paper.tex); [DAFx archive entry](https://dafx.de/paper-archive/details/Z5Ow_E5YHVxvndTAyeEuzA)
- [PAPER: Arnardottir, Abel & Smith 2008; abstract and secondary summaries only] The Echoplex has fixed playback and erase heads, a movable record head, and a tape loop at about 8 ips. The model uses read, write and erase pointers on a circular buffer, and generates quasi-periodic capstan and pinch-wheel components plus drift of the fluctuating delay. The DAFX book chapter on tape-echo simulation (snippet only) notes the Space Echo sums up to three playback delays, versus a single delay in the Echoplex. — [AES e-library 14800](https://www.aes.org/e-lib/browse.cfm?elib=14800); [DAFX 2nd ed. §12.5 (snippet)](https://www.safaribooksonline.com/library/view/dafx-digital-audio/9780470665992/c12_level1_5.xhtml)
- [ESTABLISHED via encyclopedia] Wow and flutter were historically split at a wobble rate of 4 Hz (wow below, flutter above). The standard weighting curve peaks at 4 Hz, where flutter is most objectionable, and is shared by IEC 386, DIN 45507, BS 4847, CCIR 409-3 and AES6-2008, with quasi-peak detection. Professional tape machines measure about 0.02% weighted. High-end cassette decks measure about 0.08% weighted, which is still audible under some conditions. Scrape flutter lies above 100 Hz and is measured with a 10 kHz tone. — [Wikipedia: Wow and flutter measurement](https://en.wikipedia.org/wiki/Wow_and_flutter_measurement)
- [ESTABLISHED; computed here] A speed deviation p shifts pitch by p (0.02% ≈ 0.35 cents; 0.08% ≈ 1.39 cents). A delay modulation with depth A (seconds) at rate f has peak pitch deviation 2π·f·A, so the depth needed is A = p/(2π·f). Example: 0.1% at 1 Hz needs about 0.16 ms.
- [VENDOR DOC: TC Electronic D-Two manual] Ducking lowers the delay's output level when the input exceeds the threshold. Threshold −40 to 0 dB; damping −60 to 0 dB; release 20 ms to 7 s; no attack parameter listed. Reverse mode plays triggered, reversed chunks; it re-triggers after the input drops 6 dB below threshold and crosses it again. Styles: all taps reversed, or only the 1st or 2nd tap reversed. — [TC D-Two manual p. 24](https://www.manualsdir.com/manuals/280346/tc-electronic-d-two.html?page=24)
- [VENDOR DOC/press; snippet only] Sound On Sound: the ducking delay is one of the effects the TC 2290 was most famous for. — [SOS 2290 P review](https://www.soundonsound.com/reviews/tc-electronic-2290-p?amp)
- [PAPER/technical page: Short-Time Time-Reversal (STTR)] Each windowed grain is reversed: y(t) = Σ_m x(−t + 2mR)·w(t − mR), with the constant-overlap-add condition Σ_m w(t − mR) = 1. In the frequency domain, Y(f) = (1/R)·Σ_k X(f − k/R)·W(2f − k/R).
  - Grains longer than about 200 ms give audible temporal reversal.
  - Grains shorter than about 10 ms produce strange overtones whose spacing is set by the hop R.
  - Windows with higher sidelobes give stronger overtones.
  - With 50% overlap only two reverse-moving reader taps on a delay line are needed.
  
  The associated DAFx-14 paper is by Hyung-Suk Kim; co-authors and exact title not verified. — [CCRMA STTR theory page](https://ccrma.stanford.edu/~hskim08/sttr/theory.html); [DAFx-14 PDF](https://dafx14.fau.de/papers/dafx14_hyung-suk_kim_short_time_time_reversal_.pdf)
- [VENDOR DOC/patent; snippets only] Reverse delays are commonly built with two alternating reverse sub-buffers, as in US 9,899,013 B1, and with crossfades between reversed chunks to remove clicks, as in the GRevDly plug-in. — [Google Patents US9899013B1](https://patents.google.com/patent/US9899013); [GVST GRevDly](https://gvst.uk/Downloads/GRevDly)

### Inferences
- [HYPOTHESIS; derivation] **Passivity checklist for a guaranteed-stable loop.** The loop chain is scalar feedback g (< 1 in normal modes), damping filters, interpolator, diffuser, saturator and cross-matrix.
  - Damping filters: HP/LP of 1st order, or 2nd order with Q <= 0.707, have |H| <= 1. Resonant or shelving boosts break passivity unless renormalized to peak <= 1.
  - Interpolator: centred cubic or linear has |H| <= 1 (computed above).
  - Diffuser: Schroeder allpass sections have |H| = 1 when static.
  - Saturator: tanh-like with slope <= 1 at the origin and |f(x)| <= |x|.
  - Cross-matrix: spectral norm <= 1.
  
  The LTI loop gain is then <= g < 1, so the loop is stable for any delay lengths.
- [HYPOTHESIS; derived here, not from the literature] **Time-varying delay margin.** For y(t) = x(t − D(t)), substituting u = t − D(t) gives ‖y‖₂ <= ‖x‖₂/sqrt(1 − max D'), so an increasing delay (pitch down) time-stretches energy. Over a full LFO cycle the net effect is zero, but a worst-case small-gain bound needs g < sqrt(1 − max D'). Computed examples: max D' = 0.0063 gives g < 0.9969; max D' = 0.031 gives g < 0.984. In addition, the cubic interpolator's absolute-weight sum of up to 1.25 can raise *peaks* (not L2 energy) on non-bandlimited signals. Practical rules:
  1. When modulation sits inside a feedback loop, cap g at min(g_user, 0.995, sqrt(1 − max D')).
  2. Put a bounded soft clipper (tanh, ceiling around +6 dBFS) in every loop as a safety net. A bounded nonlinearity guarantees bounded state, with no NaN or Inf, even if the linear analysis is violated by automation.
  3. Verify with fuzz tests (see Implications).
- [HYPOTHESIS] **Saturation in the loop.** Normalize the drive so the small-signal gain is <= 1 (for example f(x) = tanh(k·x)/k, which has unit slope at the origin), then apply the feedback gain. Because harmonics recirculate, run the nonlinearity oversampled or with antiderivative anti-aliasing. Parker, Zavalishin & Le Bivic (DAFx-16) is the usual citation for antiderivative anti-aliasing, but it was not re-read here. Add a DC blocker in the loop if the nonlinearity is asymmetric; Raffel & Smith add a constant instead.
- [HYPOTHESIS] **Diffusion in the feedback path.** Inserting 2-4 short Schroeder allpasses (about 1-20 ms, gains up to about 0.7) smears each repeat into a reverb-like cloud without changing loop gain, since they are allpass. Slowly modulating their lengths with cubic reads adds motion while staying passive. This is the bridge between ZYGOTE's delay and reverb engines.
- [ESTABLISHED; derivation] **Classic ping-pong with mono input into L:** L echoes arrive at D_L + k·(D_L + D_R) with gains g^(2k), and R echoes at (k+1)·(D_L + D_R) with gains g^(2k+1). If D_L = D_R = D, the mono sum L+R is exactly a mono delay with period D and feedback g, so no comb cancellation occurs on mono fold-down (given identical loop filters and no polarity tricks).
- [HYPOTHESIS; linear algebra] **Generalized cross-feed with mono-safe construction:** A(c) = [[1−c, c],[c, 1−c]], c ∈ [0, 1]. The eigenvector [1, 1] (mid) has eigenvalue 1, so the mid recirculates like a mono delay with gain g. The side component has eigenvalue 1 − 2c. The spectral norm is max(1, |1−2c|) = 1, so the loop is stable for g < 1. c = 0 gives dual mono, c = 1 gives pure ping-pong (swap), and c = 0.5 collapses the repeats to centre. Orthogonal alternatives such as rotations also have norm 1 but do not keep [1, 1] as an eigenvector, so the mono sum is not preserved exactly.
- [HYPOTHESIS] **Ping-pong variants.**
  - Asymmetric times: L and R set to different divisions; the pattern period is D_L + D_R.
  - Input routing: L only, R only, mono-sum into L, or full stereo.
  - Multi-stage ring: N lines with a circulant permutation for 3+ position "rotating" echoes.
  - Width control placed *after* the loop (M/S gain) so loop stability is untouched.
  - Mono compatibility is then a test-suite item, not an assumption.
- [HYPOTHESIS] **Multi-tap.** Multiple reader taps on one buffer, each with gain, pan, filter and optional modulation, with patterns generated from rhythmic grids (straight, dotted, triplet, swing) or "Fibonacci or golden" spacings. Feedback comes from one designated tap, or from a normalized mix of taps whose gain vector has norm <= 1.
- [HYPOTHESIS] **Ducking.** A peak or RMS envelope follower on the dry input, or an external sidechain, drives a gain on the *wet output*, not inside the loop. Repeats then keep decaying naturally while ducked and swell back afterward. Parameter ranges can follow the D-Two (threshold −40 to 0 dB, depth to −60 dB, release 20 ms to 7 s), plus an attack of about 1-50 ms (a design choice), with the gain smoothed per sample.
- [HYPOTHESIS] **Freeze / infinite.** Crossfade the input into the loop to zero over 10-50 ms and set the loop to unity gain with lossless elements: integer or static allpass-interpolated delay (FIR droop would make highs decay every pass), damping filters bypassed or replaced by allpasses, modulation frozen by default, saturator bypassed. A slow DC blocker is acceptable. Leaving freeze crossfades back to the normal loop.
- [HYPOTHESIS] **Reverse.** Two reverse-moving read heads with 50% overlap and a constant-overlap-add window (Hann at 50% overlap satisfies COLA). Grain length is tied to the delay time or a sync division; at least about 200 ms gives the classic reverse echo. Optional feedback recirculates either the reversed output ("reverse repeats") or the forward signal. Trigger mode follows the D-Two. Latency is inherent in reversal (a grain must be captured first), but this is musical delay, not plugin latency.
- [HYPOTHESIS] **Tape-inspired delay.**
  - Modulated read with wow (sub-4 Hz quasi-periodic sum plus slow random drift) and flutter (above 4 Hz components plus a little noise), scaled in percent of speed and converted to delay depth with A = p/(2π·f).
  - Head-loss filter from Chowdhury's formula, as a low-order IIR fit rather than a 100-tap FIR for CPU.
  - A tape-speed control that moves both the loss filter and the delay.
  - Saturation or hysteresis in the record path, optional bias-free simplification, and hiss.
  - A multi-head option (Space Echo-like summed heads), and a "tape" delay-time glide (Section 6).
- [HYPOTHESIS] **Analog (BBD) delay.** Delay-dependent bandwidth (a low-pass cutoff following the virtual clock, 1/3-1/2 of f_clk), compander, polynomial nonlinearity, noise at about −60 dB, clock-noise option. A full virtual-clock resampling model is needed only for an "authentic" mode.

### Gaps
- No primary source was obtained on ping-pong mono compatibility, freeze implementations, or multi-tap pattern design. Those designs are derived.
- Head-bump modelling (the low-frequency playback resonance) was not sourced in this session. The later ChowTape plugin's wow/flutter and head-bump modules were not read.
- The full Arnardottir et al. paper, with its measured delay-trajectory spectra, was not accessible (paywalled), so no numeric wow/flutter rates per machine are given.
- The original TC 2290 manual's ducking parameters were not verified; only the D-Two manual was read.
- Formal stability results for loops containing time-varying fractional delays with FIR interpolation were not found. The margin above is my own derivation and should be checked.

## 5. Tempo synchronisation

### Takeaway
Delay times and LFO rates should be derivable from host tempo using straight, dotted and triplet divisions, with LFO phase locked to the host's quarter-note position. Host data may be missing and must be read only on the audio thread. On tempo changes, the new target delay must pass through the same click-free machinery as manual changes (glide or crossfade).

### Cited Findings
- [VENDOR DOC: JUCE] `AudioPlayHead::getPosition()` may only be called from `processBlock()`; calling it elsewhere is undefined behaviour, and some hosts have threading problems otherwise. It can return `nullopt`, and individual `PositionInfo` getters can also be empty. Available getters include `getBpm`, `getTimeSignature`, `getPpqPosition` (quarter notes), `getPpqPositionOfLastBarStart` (may be unavailable, for example in Pro Tools), `getBarCount` (not available in all hosts or formats), `getIsPlaying`, `getIsLooping`, `getLoopPoints`, `getTimeInSamples` and `getHostTimeNs`. JUCE advises coding defensively. — [JUCE AudioPlayHead](https://docs.juce.com/master/classAudioPlayHead.html); [JUCE PositionInfo](https://docs.juce.com/master/classAudioPlayHead_1_1PositionInfo.html)
- [VENDOR DOC: Steinberg VST3] `ProcessContext` provides:
  - Always valid: `sampleRate`, `projectTimeSamples`.
  - Flag-gated: `tempo` (`kTempoValid`); `projectTimeMusic` (quarter notes, 1.0 = one quarter, `kProjectTimeMusicValid`); `barPositionMusic` (`kBarPositionValid`); `cycleStartMusic`/`cycleEndMusic` (`kCycleValid`, with `kCycleActive` for looping); time signature (`kTimeSigValid`); `continousTimeSamples` (`kContTimeValid`); `systemTime`; `samplesToNextClock` (MIDI clock at 24 PPQ).
  - Transport state: `kPlaying`, `kRecording`.
  
  — [VST3 ProcessContext](https://steinbergmedia.github.io/vst3_doc/vstinterfaces/structSteinberg_1_1Vst_1_1ProcessContext.html)
- [ESTABLISHED] Division arithmetic: one quarter note lasts 60/BPM s; a note of value 1/n lasts (4/n)·60/BPM; dotted is ×1.5, triplet ×2/3. Computed here at 120 BPM:

  | Division | Time |
  |---|---|
  | 1/2 | 1000 ms |
  | 1/4 | 500 ms |
  | 1/8 | 250 ms |
  | 1/16 | 125 ms |
  | 1/4 dotted | 750 ms |
  | 1/8 dotted | 375 ms |
  | 1/4 triplet | 333.33 ms |
  | 1/8 triplet | 166.67 ms |

- [PAPER: Dattorro 1997] A linear delay ramp gives a constant pitch ratio (1 − slope). Changing a synced delay by gliding therefore shifts pitch for the duration of the glide. — [Dattorro Part 2, §4.4.3](https://ccrma.stanford.edu/~dattorro/EffectDesignPart2.pdf)

### Inferences
- [HYPOTHESIS] Read the play head once per block in `processBlock`. Cache the last valid BPM and fall back to it (or to a default such as 120 BPM) when the BPM is missing. Treat "PPQ available" separately from "BPM available".
- [HYPOTHESIS] Synced LFO phase: φ = frac(ppq/ppqPerCycle + offset) while playing, free-running when stopped. On loop jumps or relocation (PPQ discontinuity) re-lock the phase through a short slew of 10-50 ms, not a jump, to avoid delay steps. Bar-relative sync, when `barPositionMusic` or `ppqPositionOfLastBarStart` exists, allows bar-aligned patterns. Otherwise use projectTimeMusic modulo the bar length derived from the time signature.
- [HYPOTHESIS] Tempo change policy, selectable per engine:
  - (a) "Tape follow": glide to the new delay with bounded slope, giving musical pitch bends on tempo ramps.
  - (b) "Digital jump": crossfade to the new read position (Section 6).
  - (c) "Hold": keep the old time until the next bar or beat boundary, then crossfade.
  
  Size the buffer for the longest division at the minimum supported BPM, or clamp synced times to the buffer maximum and display the clamp.
- [HYPOTHESIS] Sample-accurate block handling: compute the delay target per block but smooth per sample, so the output is identical for different host block sizes (a determinism test).

### Gaps
- No vendor documentation was found describing how commercial delays (Valhalla, FabFilter, Soundtoys) behave during tempo ramps. The policies above are design proposals.
- Host-by-host availability of bar position and time signature is documented only partially (JUCE notes the Pro Tools exception).

## 6. Click-free and zipper-free parameter changes

### Takeaway
Never step a delay read position. Either slew it, which produces a pitch glide (the "tape" behaviour, pitch ratio = 1 − D'), or crossfade between two read heads, the old and new delay (the "digital" behaviour). JOS recommends crossfading for large changes: it doubles cost during the fade, avoids the Doppler sweep, and requires pre-warming any stateful interpolator. All gains and filter parameters are smoothed per sample: linear smoothing for linear gains, multiplicative for frequencies and dB quantities.

### Cited Findings
- [PAPER: JOS PASP] Interpolated reads are required when the delay varies, to avoid zipper noise. — [PASP: Delay-Line Interpolation](https://ccrma.stanford.edu/~jos/pasp/Delay_Line_Interpolation.html)
- [PAPER: JOS PASP] For large delay changes, crossfade from the old delay configuration to the new one. Computation doubles during the fade. If the new interpolation filter has an N-sample transient, run it for N samples before starting the fade; this is unnecessary when the fade is long compared with the filter. Crossfading is not a true morph: it skips the intermediate delays and so avoids a potentially undesirable Doppler effect. One delay line can serve both read pointers. JOS gives no specific fade duration. — [PASP: Large Delay Changes](https://ccrma.stanford.edu/~jos/pasp/Large_Delay_Changes.html)
- [VENDOR DOC: JUCE] Real-time delay changes should be smoothed with a ramp or a low-pass filter. Thiran interpolation is stateful and unsuitable for fast delay modulation. — [JUCE juce_DelayLine.h](https://github.com/juce-framework/JUCE/blob/master/modules/juce_dsp/processors/juce_DelayLine.h)
- [VENDOR DOC: JUCE] `SmoothedValue` offers Linear and Multiplicative smoothing. Multiplicative suits exponential or logarithmic quantities such as dB or Hz, but cannot reach a target of zero. The ramp is set with `reset(sampleRate, rampLengthSeconds)` or in samples, and `skip(n)` advances it. — [JUCE SmoothedValue](https://docs.juce.com/master/classSmoothedValue.html)
- [PAPER: Esqueda et al. 2015] Crossfading between two delay lines hides delay-length resets; this was applied to sawtooth-driven combs. — [Esqueda et al., DAFx-15](https://www.ntnu.edu/documents/1001201110/1266017954/DAFx-15_submission_67.pdf/f548fe7c-61f9-432a-9aff-91296de2bc3c)
- [PAPER: Dattorro 1997] A linear delay ramp gives a constant pitch ratio of 1 − slope. — [Dattorro Part 2, §4.4.3](https://ccrma.stanford.edu/~dattorro/EffectDesignPart2.pdf)
- [ESTABLISHED; computed here] Gliding from 250 ms to 500 ms in 1 s is a slope of 0.25, so the pitch ratio is 0.75, about −498 cents (roughly −5 semitones) during the glide. Gliding over 4 s gives ratio 0.9375, about −112 cents.

### Inferences
- [HYPOTHESIS] **Glide mode.** Drive the read position with a critically damped 2nd-order smoother or a slope-limited ramp with rounded ends, so D is C1-continuous and pitch never steps. A plain one-pole smoother has a slope discontinuity at the start, which produces an instant pitch jump. Expose "glide time", or a maximum pitch deviation in cents, which maps to a maximum |D'|.
- [HYPOTHESIS] **Jump mode.** Use two read heads per tap. On a change, start the new head at the new delay and crossfade over 20-100 ms. Use equal-power (sin/cos) gains because the two heads carry different, largely uncorrelated material: at the midpoint each gain is 0.707 (−3 dB), so their power sum stays constant. For nearly identical material (tiny changes), use equal-gain. Queue further changes until the fade ends, or retarget the incoming head.
- [HYPOTHESIS] **Smoothing times as starting points, to be tuned by listening tests:**
  - Output and wet gains: linear, about 10-20 ms.
  - Filter cutoffs: multiplicative, about 20-50 ms.
  - Feedback: about 20-50 ms. Changing it does not click but alters the tail. Clamp it to the stability cap *after* smoothing.
  - LFO rate: multiplicative.
  - Depth: linear.
  - Mix: equal-power curve, smoothed.
  
  All smoothing runs per sample inside the audio loop. Parameters arrive via atomics, without locks or allocation.
- [HYPOTHESIS] **Interpolator state.** With cubic FIR (stateless), crossfades need no pre-warming. If any allpass-interpolated tap exists (freeze), pre-warm it per JOS or switch it only while muted.
- [HYPOTHESIS] **Automation.** Host automation is sample-accurate in VST3 (parameter changes with sample offsets) but block-quantized by many hosts. Smoothing removes zipper noise either way, and the determinism test (Section 5) protects against block-size dependence.

### Gaps
- No published listening-test data were found on preferred crossfade durations or glide curves for delay-time changes. JOS gives no fade length.
- VST3 sample-accurate parameter queue documentation was not fetched in this session.

## Implications for ZYGOTE REVERB

### Takeaway
Build one shared, ZUEIM-ready **modulated delay core** and derive the Delay, Ping-Pong, Chorus and Flanger engines from it, along with the reverb's modulated lines. The core is a multi-read-head circular buffer with stateless cubic interpolation, per-sample smoothing, crossfading read heads and a deterministic LFO/random bank. Make stability structural: every loop element is passive and loop gain is capped below 1 with a modulation-aware margin. Back this with a bounded safety saturator and an automated artifact test suite. Every numeric default below is a proposal (HYPOTHESIS) anchored to the cited ranges and must be confirmed by measurement and listening.

### Cited Findings
These are the evidence anchors for the designs, condensed from the sections above:
- Modulation-safe interpolation:
  - Cubic Lagrange is stateless and |H| <= 1, with −0.53 dB worst case at 10 kHz/48 kHz versus −2.01 dB for linear (computed here). [JUCE](https://github.com/juce-framework/JUCE/blob/master/modules/juce_dsp/processors/juce_DelayLine.h), [Niemitalo](http://yehar.com/blog/wp-content/uploads/2009/08/deip.pdf)
  - Allpass interpolation is limited by transients to sub-semitone modulation. [Dattorro P2](https://ccrma.stanford.edu/~dattorro/EffectDesignPart2.pdf), [JOS](https://ccrma.stanford.edu/~jos/pasp/Minimizing_First_Order_Allpass_Transient.html)
- Unified circuit and ranges (blend/FF/FB; flange 0-10 ms, chorus 1-30 ms, vibrato 0-5 ms; quadrature stereo chorus; same-phase stereo flanger; no modulated-tap feedback in chorus). [Dattorro P2](https://ccrma.stanford.edu/~dattorro/EffectDesignPart2.pdf)
- Flanger rates 0-3 Hz and delay up to 15 ms. [Esqueda et al.](https://www.ntnu.edu/documents/1001201110/1266017954/DAFx-15_submission_67.pdf/f548fe7c-61f9-432a-9aff-91296de2bc3c) Through-zero flanging needs a delayed reference and therefore latency. [SOS](https://www.soundonsound.com/sound-advice/vintage-flanging)
- Pitch ratio = 1 − D'. [Dattorro P2](https://ccrma.stanford.edu/~dattorro/EffectDesignPart2.pdf) Crossfade for large delay changes. [JOS](https://ccrma.stanford.edu/~jos/pasp/Large_Delay_Changes.html)
- Host timing must be read in processBlock, with optional fields. [JUCE](https://docs.juce.com/master/classAudioPlayHead.html), [VST3](https://steinbergmedia.github.io/vst3_doc/vstinterfaces/structSteinberg_1_1Vst_1_1ProcessContext.html)
- Tape and BBD component models. [Chowdhury](https://github.com/jatinchowdhury18/AnalogTapeModel/blob/master/Paper/420_paper.tex), [Raffel & Smith](https://colinraffel.com/publications/dafx2010practical.pdf)
- Ducking ranges. [TC D-Two](https://www.manualsdir.com/manuals/280346/tc-electronic-d-two.html?page=24) Reverse via 50%-overlap STTR. [CCRMA STTR](https://ccrma.stanford.edu/~hskim08/sttr/theory.html)

### Inferences
**A. Core: `ModDelayCore` [HYPOTHESIS]**
- Per channel, a power-of-two float circular buffer allocated in `prepareToPlay` (never on the audio thread; JUCE warns that `setMaximumDelayInSamples` allocates). Capacity is max delay × max fs plus 4 guard samples, for example 10 s at 192 kHz.
- Taps: N reader taps per line, each with **two read heads** for crossfaded jumps, a gain, a pan and an optional modulation source.
- Per-tap interpolation:
  - `Cubic` (Lagrange-3; default for any modulated tap).
  - `Hermite` (alternative).
  - `Linear` (lo-fi or economy).
  - `Integer` (static taps, freeze).
  - `AllpassStatic` (first-order Thiran with frac in [0.618, 1.618); only for static fractional delays in lossless loops).
  - `HQ` (2x oversampled cubic or 16-32-tap windowed-sinc polyphase, reserved for deep vibrato, tape and pitch).
- Minimum modulated delay: 2 samples. Delay limits are clamped *after* adding modulation.
- Sample-rate independence: all times in ms, rates in Hz, feedback optionally given as T60 (g = 10^(−3·D_s/T60)), all converted at prepare time and on change.

**B. Delay (echo) engine [HYPOTHESIS]**
- Time: 1 ms-10 s free, or synced (straight, dotted, triplet; L and R linked or independent).
- Feedback 0-100%, mapped internally to g_max = min(0.995, sqrt(1 − max D')) unless freeze is on.
- Loop chain, in order: interpolated read → HP (20-500 Hz) and LP (1-20 kHz), Q <= 0.707 or normalized → optional diffuser (2-4 Schroeder allpasses, 1-20 ms, g <= 0.7) → optional saturator (unity small-signal slope, 2x oversampled or antiderivative anti-aliased) → optional wow/flutter modulation → safety soft clip → ×g → write.
- Ducking on the wet output (threshold −40 to 0 dB, depth 0 to −60 dB, attack 1-50 ms, release 20 ms-7 s, optional sidechain).
- Modes: Digital (jump crossfade), Tape (glide, head-loss filter, wow/flutter, saturation), BBD (clock-tracking bandwidth, compander, polynomial, noise), Reverse (2-head STTR with 50% overlap and Hann window, grain = delay time), Freeze (lossless loop, input faded out).

**C. Ping-pong engine [HYPOTHESIS]**
- Two lines with the cross-feed matrix A(c) = [[1−c, c],[c, 1−c]]: c = 1 is classic ping-pong, c = 0 dual delay. The mid component always recirculates like a mono delay, so the loop is mono-safe and stable for g < 1.
- Input routing: L, R, mono→L, or stereo.
- Asymmetric times (L:R ratio, or independent sync).
- Per-line filters identical by default; a "spread" option detunes filters or modulation and is then subject to the mono-sum test.
- Post-loop width (M/S).
- Optional N-line ring (circulant) for multichannel or rotating patterns.

**D. Chorus / ensemble engine [HYPOTHESIS]**
- 1-8 voices as modulated taps on a shared buffer. Base delay 5-25 ms (Dattorro chorus 1-30 ms, nominal 5; white chorus about 9 ms). Depth 0-8 ms. Rate 0.03-5 Hz.
- Shape: sine, blendable with smoothed random. Per-voice phase offset 360°/N, plus per-voice rate spread with incommensurate ratios. Stereo voice panning, or quadrature L/R modulation (in-phase and antiphase switch, per Dattorro).
- Feedback: none, or white-chorus mode with negative feedback from the fixed centre tap (blend = FB = 0.7071, FF = 1). Never feed back modulated taps. No nonlinearity in the clean path.
- Ensemble preset (Solina-like, based on LORE): 3 voices at 120°, each modulated by a slow (about 0.6 Hz) plus fast (about 6 Hz) LFO mix, wet-only.
- Vintage switch: BBD bandwidth, compander and noise.
- Vibrato and doubling come from the same engine (vibrato: wet only, about 1 ms nominal; doubling: 10-100 ms with random modulation).

**E. Flanger engine [HYPOTHESIS]**
- Manual (centre) 0.1-10 ms; depth (excursion); rate 0.01-3 Hz or synced; shapes sine, smoothed triangle, exponential triangle (JOS).
- Feedback −0.95 to +0.95 from the modulated tap (the jet resonance), capped by the modulation-aware g_max. Dry and wet polarity switch for the "inverted" mode.
- Interpolation: Cubic, or HQ so high-frequency notches stay deep (Dattorro's point about interpolation low-pass).
- Stereo: same-phase by default (Dattorro), with an optional phase offset control.
- Through-zero mode: dry delayed by D_ref = 1-2 ms, constant latency reported to the host, wet sweeping [2 samples, 2·D_ref], optional polarity inversion for full cancellation.
- Barberpole mode (Esqueda dual flanger): sawtooth delay LFOs offset by 90°, crossfade gains, Dmin > Dmax/2.
- Optional mild pre-saturation before the effect (Dattorro).

**F. LFO and random system [HYPOTHESIS]**
- Phase accumulator (double), per-sample evaluation for delay targets.
- Shapes: sine, smoothed triangle, ramp/saw and square (crossfade-capable targets only, or slew-limited), sample-and-hold, smoothed random (seeded PRNG with cubic Hermite interpolation), drift (filtered random rate and depth modulation).
- Sync: Hz or tempo divisions, phase locked to PPQ while playing, re-locked via slew on loop jumps.
- Global seed in state; deterministic reset on transport start; multi-phase outputs (0/90/120/180° presets) shared through ZUEIM so effects can be phase-coherent.

**G. Smoothing and automation [HYPOTHESIS]**
- Per-sample smoothers: linear for gains, multiplicative for Hz and dB quantities.
- Delay-time policy per engine: Glide (2nd-order, max-slope limited) or Jump (equal-power dual-head crossfade, 20-100 ms).
- Synced tempo changes follow the selected policy.
- No locks or allocation on the audio thread.

**H. Artifact checks for the test suite [HYPOTHESIS: proposed tests and thresholds]**
1. **Interpolator response:** for frac = 0…0.9 at fs = 44.1, 48 and 96 kHz, assert max |H| <= 0 dB + 1e−6. Assert the worst-case HF loss matches the analytical values (for example cubic −0.53 ± 0.05 dB at 10 kHz/48 kHz, linear −2.01 dB) to catch regressions.
2. **Modulated-sine THD+N** (Dattorro's method): sines at 400 Hz, 1 kHz, 5 kHz and 10 kHz through wet-only vibrato (0.1 Hz and 5 Hz LFO). Compare against an analytically delayed ideal sine. Record THD+N per interpolator as a baseline; Dattorro measured linear at −78 to −88 dB at 400 Hz in 24-bit fixed point. Fail on regressions.
3. **Pitch-trajectory accuracy:** measure the instantaneous frequency (Hilbert transform) of a 1 kHz sine through vibrato. The error against 1 − D'(t) should be below a small tolerance, for example 0.5 cents.
4. **Click/zipper detection:** step every parameter (delay time in jump and glide modes, feedback, filters, mix, sync division, tempo) during steady sine and noise input. Flag outliers in the 2nd-difference or high-pass (> 12 kHz) residual relative to a no-change reference. Assert no clicks.
5. **Stability fuzz:** thousands of random parameter sets, including maximum feedback, all loop options, cross-feed c ∈ [0, 1], deep modulation and automation sweeps, with impulse, noise-burst and full-scale square inputs. Assert no NaN or Inf, peak below the safety ceiling, and decay: energy in the last 100 ms window at least X dB below the first window after a time predicted from T60.
6. **Freeze integrity:** level stays constant within ±0.1 dB over 60 s, and high-frequency content stays constant (no droop) with integer or static-allpass taps.
7. **Mono compatibility:** for ping-pong and chorus presets, compare the L+R spectrum against the mono reference (no notches deeper than a set limit, for example 6 dB, in default presets). Report the correlation coefficient. Verify that the c = 1 ping-pong mono sum equals a mono delay to numerical precision.
8. **Tempo sync:** a simulated play head with BPM ramps, loop jumps, a missing BPM and a missing bar position. Delay times must settle to divisions within 1 sample; LFO phase must stay locked to PPQ within tolerance; the BPM fallback must work.
9. **Determinism and block-size invariance:** the same seed and input give bit-identical output across two renders, and identical output (within float tolerance) for block sizes 1, 32, 480 and 4096 and variable block sizes.
10. **Through-zero:** reported latency equals D_ref samples; cancellation at the crossing is at least 40 dB with white noise and polarity inversion.
11. **Sample-rate invariance:** delay times, LFO rates, T60 and filter cutoffs match across 44.1-192 kHz within tolerance.
12. **Nonlinearity aliasing:** a sine sweep into the saturated loop; inharmonic (aliased) components must stay below a set floor, for example −90 dBFS, with oversampling or antiderivative anti-aliasing on.
13. **Denormals and CPU:** a long silence after a loud input causes no CPU spike, with flush-to-zero enabled. The JUCE denormal helpers were not checked in this session.
14. **Reverse:** COLA check (constant gain for DC input through the reverse engine) and no clicks at grain seams.

### Gaps
- All numeric defaults (smoothing times, crossfade lengths, ranges, thresholds) are design proposals. They need listening tests and A/B against references.
- The modulation-aware feedback cap is my own derivation and needs formal checking or a literature source.
- The per-machine wow/flutter spectra (Arnardottir et al.) and head-bump models were not obtained.
- VST3 and JUCE latency-reporting behaviour for run-time latency changes was not verified. The constant-latency through-zero design avoids depending on it.
- Several "public descriptions" of commercial ensembles (Solina, Dimension D, Juno) rest on forum or snippet sources ([LORE]). They are suitable for presets "inspired by", not for claims of emulation.
