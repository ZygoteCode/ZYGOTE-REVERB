# EQ design, decay control, feedback-graph stability, stereo width/decorrelation and "intelligent" reverb controls (for ZYGOTE REVERB)

Labels used on every claim: [ESTABLISHED] = textbook/standard maths or widely documented practice; [PAPER: x] = peer-reviewed or technical paper; [VENDOR DOC] = public product documentation (descriptions only, no internals); [HYPOTHESIS] = proposal or derivation of ours that needs validation; [LORE] = common practice without a primary source found. "Derived here" means the maths was worked out for these notes from the cited premises and should be checked in unit tests. Where a PDF's symbols could not be extracted cleanly, this is stated.

Method note: primary PDFs (Vicanek 2016, Välimäki & Rämö 2019, Bello et al. 2005, ISO 266:1997 preview, Simper 2013) were downloaded and text-extracted with pdftotext; the W3C cookbook, FabFilter, Sound On Sound, oeksound and CCRMA pages were read directly. Some DAFx archive pages (dafx.de) timed out, so a few DAFx papers are known only from abstracts or citations, marked as such.

---

## 1. Filters and EQs: biquads, decramped designs, modulation-safe structures, graphic EQ, M/S, smoothing

### Takeaway
Use RBJ cookbook biquads for static bands, Vicanek "matched" biquads (or Orfanidis prescribed-Nyquist designs) where bands sit high in the spectrum or must keep their analog shape, and a trapezoidal (TPT/ZDF) state-variable filter for any band that is modulated, smoothed or dynamic. Build graphic EQs on ISO 266 frequencies. Compensate band interaction with the Välimäki–Liski interaction-matrix method (ACGE). Its published parameters are exact for a 10-band octave EQ at 44.1 kHz and must be re-derived for other band counts and sample rates.

### Cited Findings

**RBJ Audio EQ Cookbook (W3C Working Group Note, 8 June 2021, ed. R. Toy, from R. Bristow-Johnson's original)** — [Source](https://www.w3.org/TR/audio-eq-cookbook/)
- [ESTABLISHED] Intermediate variables: `A = 10^(dBgain/40)` (peaking and shelves only); `w0 = 2*pi*f0/Fs`; alpha by bandwidth spec: Q case `alpha = sin(w0)/(2Q)`; BW (octaves) case `alpha = sin(w0)*sinh( (ln2/2)*BW*w0/sin(w0) )`; shelf slope case `alpha = sin(w0)/2 * sqrt( (A + 1/A)*(1/S - 1) + 2 )`. — [W3C cookbook](https://www.w3.org/TR/audio-eq-cookbook/)
- [ESTABLISHED] Digital Q–BW relation including bilinear-transform warping: `1/Q = 2*sinh( (ln2/2)*BW*w0/sin(w0) )`; analog prototype: `1/Q = 2*sinh( (ln2/2)*BW )`. — [W3C cookbook](https://www.w3.org/TR/audio-eq-cookbook/)
- [ESTABLISHED] Transfer function `H(z) = (b0 + b1 z^-1 + b2 z^-2)/(a0 + a1 z^-1 + a2 z^-2)`, normalised by a0; DF-I: `y[n] = (b0/a0)x[n] + (b1/a0)x[n-1] + (b2/a0)x[n-2] - (a1/a0)y[n-1] - (a2/a0)y[n-2]`. — [W3C cookbook](https://www.w3.org/TR/audio-eq-cookbook/)
- [ESTABLISHED] Coefficients (all share a1 = −2cos w0 except the shelves):
  - LPF: b0 = b2 = (1−cos w0)/2, b1 = 1−cos w0; a0 = 1+alpha, a1 = −2cos w0, a2 = 1−alpha.
  - HPF: b0 = b2 = (1+cos w0)/2, b1 = −(1+cos w0); same a.
  - BPF (constant skirt gain, peak gain = Q): b0 = sin(w0)/2 = Q·alpha, b1 = 0, b2 = −Q·alpha; same a.
  - BPF (0 dB peak): b0 = alpha, b1 = 0, b2 = −alpha; same a.
  - Notch: b0 = 1, b1 = −2cos w0, b2 = 1; same a.
  - APF: b0 = 1−alpha, b1 = −2cos w0, b2 = 1+alpha; same a.
  - Peaking: b0 = 1+alpha·A, b1 = −2cos w0, b2 = 1−alpha·A; a0 = 1+alpha/A, a1 = −2cos w0, a2 = 1−alpha/A.
  - Low shelf: b0 = A[(A+1)−(A−1)cos w0 + 2√A·alpha]; b1 = 2A[(A−1)−(A+1)cos w0]; b2 = A[(A+1)−(A−1)cos w0 − 2√A·alpha]; a0 = (A+1)+(A−1)cos w0 + 2√A·alpha; a1 = −2[(A−1)+(A+1)cos w0]; a2 = (A+1)+(A−1)cos w0 − 2√A·alpha.
  - High shelf: b0 = A[(A+1)+(A−1)cos w0 + 2√A·alpha]; b1 = −2A[(A−1)+(A+1)cos w0]; b2 = A[(A+1)+(A−1)cos w0 − 2√A·alpha]; a0 = (A+1)−(A−1)cos w0 + 2√A·alpha; a1 = 2[(A−1)−(A+1)cos w0]; a2 = (A+1)−(A−1)cos w0 − 2√A·alpha. — [W3C cookbook](https://www.w3.org/TR/audio-eq-cookbook/)
- [ESTABLISHED] Definitions that matter for UI consistency. For peakingEQ, A·Q is the "classic" Q. BW for BPF and notch is between the −3 dB points, but for peakingEQ it is between the dBgain/2 (midpoint) points. S = 1 is the steepest shelf that stays monotonic. Boosting N dB and then cutting N dB with the same Q and f0/Fs gives an exactly flat result (the boost and cut sections are reciprocal). — [W3C cookbook](https://www.w3.org/TR/audio-eq-cookbook/)

**Bilinear cramping and matched designs (Vicanek, "Matched Second Order Digital Filters", 14 Feb 2016)** — [Source](https://www.vicanek.de/articles/BiquadFits.pdf) (Greek symbols were lost in text extraction; the expressions below are rebuilt from the extracted equations. Verify against the PDF before coding.)
- [PAPER: Vicanek 2016] The biquad is stable inside the triangle `|a1| < 2, |a1| − 1 < a2 < 1`. Poles are complex when `a2 > a1²/4`. — [Vicanek](https://www.vicanek.de/articles/BiquadFits.pdf)
- [PAPER: Vicanek 2016] Bilinear transform drawback: warping near Nyquist gives a steeper-than-nominal falloff and a narrower resonant peak. Oversampling cures it at high CPU cost. — [Vicanek](https://www.vicanek.de/articles/BiquadFits.pdf)
- [PAPER: Vicanek 2016] Matched method. Take the poles from impulse invariance of the analog prototype. With q = 1/(2Q) and w0 = 2*pi*f0/fs: `a1 = −2 e^(−q w0) cos(√(1−q²) w0)` for q ≤ 1, `a1 = −2 e^(−q w0) cosh(√(q²−1) w0)` for q > 1, and `a2 = e^(−2 q w0)`. The numerator is then fitted to the analog magnitude. — [Vicanek](https://www.vicanek.de/articles/BiquadFits.pdf)
- [PAPER: Vicanek 2016] Magnitude helper form: `|H|² = (B0 φ0 + B1 φ1 + B2 φ2)/(A0 φ0 + A1 φ1 + A2 φ2)` with `φ0 = 1 − sin²(w/2)`, `φ1 = sin²(w/2)`, `φ2 = 4 φ0 φ1`, `A0 = (1+a1+a2)²`, `A1 = (1−a1+a2)²`, `A2 = −4a2`, `B0 = (b0+b1+b2)²`, `B1 = (b0−b1+b2)²`, `B2 = −4 b0 b2`. Minimum-phase inversion (eq. 29): `W = ½(√B0 + √B1)`, `b0 = ½(W + √(W² + B2))`, `b1 = ½(√B0 − √B1)`, `b2 = −B2/(4 b0)`. — [Vicanek](https://www.vicanek.de/articles/BiquadFits.pdf)
- [PAPER: Vicanek 2016] Matched LPF (b2 = 0, unity at DC, magnitude Q at f0). With φ evaluated at w0: `R1 = (A0φ0 + A1φ1 + A2φ2) Q²`, `B0 = A0`, `B1 = (R1 − B0 φ0)/φ1`, `b0 = ½(√B0 + √B1)`, `b1 = √B0 − b0`, and `√B0 = 1 + a1 + a2`. The paper warns that this needs double precision. — [Vicanek](https://www.vicanek.de/articles/BiquadFits.pdf)
- [PAPER: Vicanek 2016] Matched HPF (double zero at DC): `b0 = Q √(A0φ0 + A1φ1 + A2φ2) / (4 φ1)`, `b1 = −2 b0`, `b2 = b0`. This also needs double precision. — [Vicanek](https://www.vicanek.de/articles/BiquadFits.pdf)
- [PAPER: Vicanek 2016] Matched BPF (single zero at DC, unity maximum at f0): `R1 = A0φ0 + A1φ1 + A2φ2`, `R2 = −A0 + A1 + 4(φ0 − φ1)A2`, `B2 = (R1 − R2 φ1)/(4 φ1²)`, `B1 = R2 + 4(φ1 − φ0) B2`, `b1 = −½√B1`, `b0 = ½(√(B2 + b1²) − b1)`, `b2 = −b0 − b1`. — [Vicanek](https://www.vicanek.de/articles/BiquadFits.pdf)
- [PAPER: Vicanek 2016] Matched peaking EQ. Analog prototype `H(s) = (w0² + s w0 √G/Q + s²)/(w0² + s w0/(√G Q) + s²)`, with unity gain at DC and at infinity and G at w0. Then `B0 = A0`, `R1 = (A0φ0 + A1φ1 + A2φ2) G²`, `R2 = (−A0 + A1 + 4(φ0 − φ1)A2) G²`, `B2 = (R1 − R2 φ1 − B0)/(4 φ1²)`, `B1 = R2 + B0 + 4(φ1 − φ0) B2`, followed by the eq. 29 inversion. — [Vicanek](https://www.vicanek.de/articles/BiquadFits.pdf)
- [PAPER: Vicanek 2016] "Even simpler fits" (sec. 5) trade a little accuracy for robustness and cheaper modulation. LPF: `r0 = 1 + a1 + a2`, `r1 = (1 − a1 + a2) f0² / √((1 − f0²)² + f0²/Q²)`, `b0 = (r0 + r1)/2`, `b1 = r0 − b0` (here f0 is normalised to Nyquist). HPF: `b0 = r1/4` with `r1 = (1 − a1 + a2)/√((1 − f0²)² + f0²/Q²)`, `b1 = −2b0`, `b2 = b0`. The paper states the closed forms are "suitable for modulation where fast coefficients updating is needed". — [Vicanek](https://www.vicanek.de/articles/BiquadFits.pdf)
- [PAPER: Orfanidis 1997, as summarised by Vicanek] Orfanidis' parametric EQ prescribes DC gain G0, Nyquist gain G1 (set to the analog prototype's gain at Nyquist), peak gain G and bandwidth-edge gain GB. This removes prewarping cramping. Boost requires G0 < G1 < GB < G (reverse for cut). With the restriction G0 = 1, Δw = w0/Q, GB = √G, the paper states the practical limit `f0 < (1 − 1/(2Q)) f_Nyquist`. Reference: S. J. Orfanidis, "Digital Parametric Equalizer Design with Prescribed Nyquist-Frequency Gain," JAES 45(6):444–455, June 1997 (author copy cited by Vicanek: http://www.ece.rutgers.edu/~orfanidi/ece348/peq.pdf; not fetched). — [Vicanek](https://www.vicanek.de/articles/BiquadFits.pdf)
- [PAPER: Massberg 2011, as cited by Vicanek] M. Massberg, "Digital Low-Pass Filter Design with Analog-Matched Magnitude Response," AES 131st Convention, Oct 2011. It uses a modified prototype to prescribe the Nyquist magnitude. — [Vicanek](https://www.vicanek.de/articles/BiquadFits.pdf)

**Trapezoidal SVF (TPT/ZDF) for modulation-safe EQ**
- [PAPER: Simper 2013] A. Simper (Cytomic), "SvfLinearTrapOptimised2" (2013; last updated 23 Nov 2013; typo fix 3 Aug 2016; allpass added 20 Nov 2016). It discretises the SVF capacitors with the trapezoidal rule, `ic[n+1] = (2C/h) vc[n+1] − (2C/h) vc[n] − ic[n]`, and solves the resulting delay-free loop algebraically. The note says each removed dependency in the linear system costs "a division". — [Simper PDF](https://cytomic.com/files/dsp/SvfLinearTrapOptimised2.pdf)
- [PAPER: Simper 2013] Shapes as analog prototypes. Bell: `H(s) = (s² + (kA)s + 1)/(s² + (k/A)s + 1)`, formed by adding the bandpass output to the input. Low shelf: `H(s) = A(s² + k√A s + A)/(A s² + k√A s + 1)`, with cutoff divided by √A so the half-gain frequency stays fixed. High shelf: `H(s) = A(A s² + k√A s + 1)/(s² + k√A s + A)`, with cutoff multiplied by √A. Outputs are mixed as `y = m0·v0 + m1·v1(band) + m2·v2(low)`. — [Simper PDF](https://cytomic.com/files/dsp/SvfLinearTrapOptimised2.pdf)
- [PAPER: Simper 2013 — widely reproduced form; the PDF's code symbols could not be extracted, but the operator skeleton in the extracted text matches] Coefficients: `g = tan(pi*fc/fs)`, `k = 1/Q`, `a1 = 1/(1 + g(g + k))`, `a2 = g·a1`, `a3 = g·a2`. Per sample: `v3 = v0 − ic2eq`; `v1 = a1·ic1eq + a2·v3`; `v2 = ic2eq + a2·ic1eq + a3·v3`; `ic1eq = 2v1 − ic1eq`; `ic2eq = 2v2 − ic2eq`; low = v2, band = v1, high = v0 − k·v1 − v2. — [Simper PDF](https://cytomic.com/files/dsp/SvfLinearTrapOptimised2.pdf)
- [HYPOTHESIS — derived here by matching the prototypes above to `m0(s²+ks+1) + m1 s + m2`] Bell: k = 1/(Q·A), m0 = 1, m1 = k(A² − 1), m2 = 0. Low shelf: g = tan(pi*fc/fs)/√A, k = 1/Q, m0 = 1, m1 = k(A − 1), m2 = A² − 1. High shelf: g = tan(pi*fc/fs)·√A, k = 1/Q, m0 = A², m1 = k(1 − A)A, m2 = 1 − A². Here A = 10^(dB/40). Unit-test these against the RBJ magnitudes.
- [PAPER: Wishnick 2014] A. Wishnick, "Time-Varying Filters for Musical Applications," DAFx-14. It proposes the SVF for time-varying musical filtering and gives "a novel proof of its stable time-varying behavior". It finds a class of speech-coding time-varying techniques unsuitable for music. — [DAFx archive](https://dafx.de/paper-archive/details/yfd4LbdXr2Cywsqxfby8ug)
- [PAPER: DAFx 2026 paper 28 — abstract via search only] Reports stability proofs for the SVF, Sallen-Key and Moog ladder under time variation. — [PDF](https://www.dafx.de/paper-archive/2026/papers/DAFx26_paper_28.pdf)
- [ESTABLISHED — bibliographic data unverified in this session (search failed)] J. Laroche, "On the Stability of Time-Varying Recursive Filters," JAES 55(6):460–471, 2007. It is the classic reference that frozen-time pole stability does not guarantee stability under coefficient variation.

**Graphic EQ: ISO 266 frequencies, band interaction, ACGE**
- [ESTABLISHED: ISO 266:1997] Exact frequency `f = 10^(n/10) · fr`, with fr = 1000 Hz and n an integer. Preferred frequencies are the R10 series (1.00, 1.25, 1.60, 2.00, 2.50, 3.15, 4.00, 5.00, 6.30, 8.00 × 10^k Hz), and Table 1 marks octave and third-octave centres. Example calculated values: 31.623, 63.096, 125.89, 251.19, 501.19 Hz. The maximum deviation between rounded preferred and calculated frequencies in 20 Hz–20 kHz is 0.94 % for the base-ten series and 1.59 % for the base-two series (2^(1/3) = 1.2599 vs 10^(1/10) = 1.2589). For other fractional-octave intervals the standard refers to IEC 1260 (IEC 61260). — [ISO 266:1997 preview](https://cdn.standards.iteh.ai/samples/1350/dee3c3da72b444efae95d47dbe35d8fb/ISO-266-1997.pdf)
- [PAPER: Välimäki & Rämö 2019] A naive cascade, where each band's filter gain equals its slider, is "doomed to be very inaccurate". Rämö et al. show interaction errors of up to 10 dB, and an all-up setting builds up roughly 5 dB without gain optimisation. The accuracy target in graphic EQ design is often ±1 dB at the centre frequencies. — [Välimäki & Rämö, IEEE/ACM TASLP 27(12), 2019](https://acris.aalto.fi/ws/portalfiles/portal/40860405/V_lim_ki_Neurally_Controlle_Graphic_Equalizer.08809819_1.pdf)
- [PAPER: Välimäki & Liski 2017, as specified in Välimäki & Rämö 2019] ACGE band filter: one modified Orfanidis biquad per band. `H_m(z) = b0,m (1 + b1,m z^-1 + b2,m z^-2)/(1 + a1,m z^-1 + a2,m z^-2)`; `b0,m = (1 + G_m β_m)/(1 + β_m)`; `β_m = √(|G_B,m² − 1|/|G_m² − G_B,m²|) · tan(B_m/2)` for G_m ≠ 1, and `β_m = tan(B_m/2)` for G_m = 1; `b1,m = −2cos(ω_c,m)/(1 + G_m β_m)`; `b2,m = (1 − G_m β_m)/(1 + G_m β_m)`; `a1,m = −2cos(ω_c,m)/(1 + β_m)`; `a2,m = (1 − β_m)/(1 + β_m)`. The b0 factors are pulled out into one gain `G0 = Π b0,m`, saving M − 1 multiplies. — [Välimäki & Rämö 2019](https://acris.aalto.fi/ws/portalfiles/portal/40860405/V_lim_ki_Neurally_Controlle_Graphic_Equalizer.08809819_1.pdf)
- [PAPER: same] Published parameters (10-band octave, fs = 44.1 kHz):
  - Centres 31.25, 62.5, 125, 250, 500, 1000, 2000, 4000, 8000, 16000 Hz.
  - Bandwidth-edge gain in dB `g_B,m = c·g_m` with c = 0.30, i.e. 30 % of each band's dB gain leaks to the neighbouring centres.
  - Bandwidth `B_m = 1.5 ω_c,m`, corrected for asymmetry near Nyquist to B8 = 1.395 ω_c,8, B9 = 1.170 ω_c,9, B10 = 0.760 ω_c,10.
  - Interaction matrix B of size (2M − 1) × M, built at a 17 dB prototype gain and normalised by dividing the dB response by the prototype gain. It is evaluated at the centres plus their geometric midpoints (44.19, 88.39, 176.8, 353.6, 707.1, 1414, 2828, 5657, 11 314 Hz).
  - Gains are solved by least squares with one refinement iteration (a second interaction matrix built from the first-pass gains). The goal is an error below ±1 dB. — [Välimäki & Rämö 2019](https://acris.aalto.fi/ws/portalfiles/portal/40860405/V_lim_ki_Neurally_Controlle_Graphic_Equalizer.08809819_1.pdf)
- [PAPER: same] Cost in their implementation: ACGE gain optimisation ≈ 1700 µs; a neural-network gain predictor (10-20-10 network) ≈ 6.8 µs with < 0.1 dB extra error (−99.6 % time); computing 10 biquad coefficient sets ≈ 24 µs. Units are rendered as "s" in the extracted text and inferred to be µs from the paper's comparison with the 22.7 µs sample period at 44.1 kHz. — [Välimäki & Rämö 2019](https://acris.aalto.fi/ws/portalfiles/portal/40860405/V_lim_ki_Neurally_Controlle_Graphic_Equalizer.08809819_1.pdf)
- [PAPER: refs as listed in Välimäki & Rämö 2019] Further references:
  - V. Välimäki & J. Liski, "Accurate cascade graphic equalizer," IEEE SPL 24(2):176–180, Feb 2017.
  - J. Liski & V. Välimäki, "The quest for the best graphic equalizer," DAFx-17, pp. 95–102.
  - J. Rämö, V. Välimäki & B. Bank, "High-precision parallel graphic equalizer," IEEE/ACM TASLP 22(12):1894–1904, Dec 2014.
  - B. Bank, J. A. Belloch & V. Välimäki, "Efficient design of a parallel graphic equalizer," JAES 65(10):817–825, 2017.
  - R. J. Oliver & J.-M. Jot, AES 139th Conv. paper 9406, 2015.
  - J. Liski, B. Bank, J. O. Smith & V. Välimäki, "Converting series biquad filters into delayed parallel form," IEEE TSP 67(14):3785–3795, 2019.
  - V. Välimäki & J. D. Reiss, "All about audio equalization: Solutions and frontiers," Appl. Sci. 6:129, 2016. — [Välimäki & Rämö 2019](https://acris.aalto.fi/ws/portalfiles/portal/40860405/V_lim_ki_Neurally_Controlle_Graphic_Equalizer.08809819_1.pdf); review at [MDPI](https://www.mdpi.com/2076-3417/6/5/129) (not fetched)
- [PAPER: Liski & Välimäki 2017] The DAFx paper studies the hardest target settings, the band-filter bandwidth definition, estimating band interaction, and how iterations improve the design (abstract-level only). — [DAFx archive](https://dafx.de/paper-archive/details/Ycir51R86FWcfPNqrjV2kQ)

**Constant-Q vs proportional-Q; tilt EQ; M/S**
- [ESTABLISHED — source not fetched; bibliographic data from memory, unverified] Constant-Q: bandwidth is the same at every boost or cut amount. Proportional-Q: bandwidth narrows as the boost increases. Classic reference: D. A. Bohn, "Constant-Q Graphic Equalizers," JAES 34(9), 1986. The RBJ reciprocal boost/cut property above is the digital counterpart of a symmetric constant-Q design. — [W3C cookbook](https://www.w3.org/TR/audio-eq-cookbook/) for the reciprocity only
- [LORE] Tilt EQ, a complementary low shelf and high shelf around one pivot with opposite gains: no primary source was found in this session.
- [ESTABLISHED — maths, derived here] M/S: `M = (L + R)/2`, `S = (L − R)/2`, `L = M + S`, `R = M − S`. Any processing applied only to S leaves the mono sum `L + R = 2M` untouched. EQ on S therefore cannot affect mono playback, while EQ on M changes mono and stereo equally.

### Inferences
- [HYPOTHESIS] The stability region (a1, a2) is a convex triangle (Vicanek eq. 3), so straight-line interpolation of a1, a2 between two stable designs stays frozen-time stable. Frozen-time stability does not prove time-varying stability, though (Laroche; Wishnick). For fast modulation, use the TPT SVF; for slowly smoothed static bands, recompute biquad coefficients at a control rate from smoothed parameters.
- [HYPOTHESIS] Smooth user parameters in perceptual units (dB for gain, log-frequency for f0, log-Q) with one-pole smoothers of about 10–50 ms, and recompute coefficients every 16–32 samples or per sample for the SVF. These values are proposals to be tuned by listening for zipper noise. Vicanek's simple fits are designed for near-sample-rate coefficient updates.
- [HYPOTHESIS] ACGE's bandwidth corrections are specific to 44.1 kHz. At 48, 96 or 192 kHz, recompute B_m (or switch the top bands to Vicanek-matched or Orfanidis-type peaks) and rebuild the interaction matrix offline per sample rate.
- [HYPOTHESIS] A 15-band (2/3-octave) GEQ would take every second third-octave from the ISO table, which is a convention ([LORE]). Its c, B_m and prototype gain must be re-optimised offline, because the published numbers are for octave spacing.

### Gaps
- The ACGE parameters for the 31-band third-octave version (Välimäki & Liski 2017 / Liski & Välimäki 2017) were not obtained: dafx.de timed out and IEEE was not accessible.
- Rämö–Välimäki–Bank parallel GEQ: method details (pole placement, least-squares weighting, minimum-phase target) not verified in this session; reference only.
- Orfanidis 1997 equations: only Vicanek's summary was readable (Greek symbols lost); fetch the author PDF before implementing.
- Zavalishin, "The Art of VA Filter Design" (Native Instruments, rev. 2.x) is the canonical TPT text; not fetched here.
- No primary source found for tilt-EQ conventions or for constant-Q vs proportional-Q in digital products.

---

## 2. Decay-time EQ (per-band T60): how it differs from output EQ, mapping to FDN attenuation filters, UI paradigms

### Takeaway
A decay EQ sets T60(f), the slope of the energy decay per band. An output EQ sets a static level per band that applies equally at every moment of the tail. In an FDN, the decay EQ becomes one attenuation filter per delay line, whose dB response is proportional to that line's length. A tonal-correction (output) filter then equalises the energy imbalance that frequency-dependent decay creates. Accurate attenuation filters are graphic-EQ designs (octave or third-octave, plus shelving pre-filters), because a 5 % T60 error can be audible.

### Cited Findings
- [ESTABLISHED: J. O. Smith, *Physical Audio Signal Processing*] For a 60 dB decay over N60(ω) samples, the per-sample attenuation is `G(e^{jωT}) = 10^(−3/N60(ω)) = e^(−T/τ(ω))`, with `t60 = 3 ln(10) τ ≈ 6.91 τ`. For N60 ≫ 7, `G ≈ 1 − 6.91/N60`. It is applied by substituting z → G(z)z, and G(z) must be lowpass with gain ≤ 1 at all frequencies. — [CCRMA PASP](https://ccrma.stanford.edu/~jos/pasp/Achieving_Desired_Reverberation_Times.html)
- [PAPER: Jot & Chaigne 1991, via secondary sources] The canonical FDN puts absorption filters `H(z) = diag(H_1(z), …, H_N(z))` in the loops and a tone-correction filter T(z) at the output. — [Scattering-delay-network paper, arXiv 1502.05751](https://arxiv.org/pdf/1502.05751)
- [PAPER: Jot & Chaigne 1991, via secondary sources] The design runs in two stages: first a lossless prototype, then "delay-proportional attenuation". The feedback matrix is typically unitary, so the loop preserves energy. — [Dal Santo et al., arXiv 2402.11216 (via search snippet)](https://arxiv.org/abs/2402.11216)
- [PAPER: Jot, via secondary source] Jot's "tonal correction" filter equalises modal energy irrespective of each band's reverberation time. Jot's methodology allows largely independent T60 setting per band. — [J. O. Smith, FDN history page (quote located via search snippet)](https://ccrma.stanford.edu/~jos/book2000/History_FDNs_Artificial_Reverberation.html)
- [PAPER: QMUL 2022] A 2022 AES paper that fits an FDN to measured responses computes the absorption filters with a modified version of Jot's analysis-synthesis method to match RT60(f), and designs the tone-correction filter in a similar way. — [QMUL PDF](https://www.eecs.qmul.ac.uk/~josh/documents/2022/21917.pdf)
- [PAPER: Prawda, Välimäki, Schlecht, DAFx-19, pp. 299–306] The attenuation filter is a modified octave graphic EQ (cascade) plus a high shelf for the top of the band, placed at the end of each delay line. A new weighting function accounts for the nonlinear propagation of magnitude errors into T60 values. The paper cites earlier research that a 5 % T60 error can be audible. Typical targets come out perceptually accurate; an extreme case (T60 jumps between neighbouring octaves) still exceeds the JND, but by less than earlier methods. — [FAU CRIS](https://cris.fau.de/publications/313585092); [DAFx archive](https://dafx.de/paper-archive/details/JbPmKKJc3yrN_fd36-MBoQ)
- [PAPER: Välimäki, Prawda, Schlecht, "Two-Stage Attenuation Filter for Artificial Reverberation," IEEE SPL 31:391–395, 2024, DOI 10.1109/LSP.2024.3352510] A low-order pre-filter sets the overall shape and the DC and Nyquist decay. A graphic EQ stage (third-octave bands) then fine-tunes the intermediate bands. The authors report it as more accurate and robust than previous methods, demonstrated on an interleaved velvet-noise reverberator. — [Aaltodoc](https://aaltodoc.aalto.fi/items/dace8393-e264-488b-ae80-df1cd83724ef); code: [GitHub KPrawda/Two_stage_filter](https://github.com/KPrawda/Two_stage_filter)
- [PAPER: QMUL 2025 preprint] Describes the two-stage filter as a shelving filter plus a 31-band GEQ and proposes a parametric alternative with fewer filters. — [arXiv 2511.20380](https://arxiv.org/pdf/2511.20380v1)
- [VENDOR DOC: FabFilter Pro-R 2] The Decay Rate EQ lets users "freely shape the decay rate over the frequency spectrum". It has up to 6 bands (Bell, Low Shelf, High Shelf, Notch), drawn as a blue curve in the reverb display. A blue Decay Rate scale lights up while editing decay bands, to tell them apart from Post EQ bands. The page contrasts this with traditional reverbs' low/high crossover multipliers (its examples are 200 % and 50 %). No numeric per-band range is stated. — [FabFilter help: Decay Rate EQ](https://www.fabfilter.com/help/pro-r/using/decayrateEQ)
- [VENDOR DOC: FabFilter Pro-R 2] The global Decay Rate scales decay from 25 % to 400 % of the value implied by Space, which runs from about 200 ms to about 10 s. Post EQ is a separate EQ. The analyzer also visualises decay time versus frequency. — [Main controls](https://www.fabfilter.com/help/pro-r/using/maincontrols); [Post EQ](https://www.fabfilter.com/help/pro-r/using/postEQ); [Spectrum analyzer (via search snippet)](https://fabfilter.com/help/pro-r/using/spectrumanalyzer)

### Inferences
- [HYPOTHESIS — derived here from the per-sample relation above] Per delay line i of M_i samples, the attenuation-filter target in dB is `A_i(f) = 20 log10 |H_i(e^{j2πf/fs})| = −60 · M_i / (fs · T60(f))`. Equivalently `|H_i| = 10^(−3 M_i/(fs T60(f)))`. Making attenuation proportional to delay length gives every loop the same dB-per-second decay, which is the "delay-proportional attenuation" of Jot & Chaigne.
- [HYPOTHESIS — derived here] Error sensitivity: since `T60 = −60 M/(fs A)`, `dT60/T60 = −dA/A`, so the relative T60 error equals the relative error of the dB attenuation. Example: M = 2000 samples, fs = 48 kHz, T60 = 5 s gives A = −0.5 dB. The 5 % JND then requires about 0.025 dB absolute accuracy in that band. This is why ordinary "±1 dB" GEQ accuracy is far too loose for attenuation filters. Prawda's T60-domain weighting and the two-stage design address exactly this.
- [HYPOTHESIS — derived here] The energy of an exponentially decaying mode is proportional to τ, and therefore to T60. With equal initial level, a band with twice the T60 carries about twice the tail energy. A "pure" decay EQ (one that changes only the decay, not the initial level) therefore needs tonal correction with amplitude about ∝ 1/√T60(f). This is our reading of Jot's tonal-correction purpose; the exact form should be verified against Jot 1992 or Jot & Chaigne 1991.
- [HYPOTHESIS] The same rule applies to delay feedback. With delay D samples and feedback filter H_fb, the n-th repeat is shaped by H_fb^n. A "delay decay EQ" is the attenuation formula with M = D, so one decay-EQ engine can serve both the reverb and the delays.
- [HYPOTHESIS] UI: show the decay curve (T60 or a % multiplier vs frequency) and the post/output EQ in one display with distinct colours and scales, as Pro-R 2 does. Overlay the measured EDR-derived T60(f) as feedback to the user.

### Gaps
- The Jot & Chaigne 1991 (AES 90th Conv.) and Jot 1992 (ICASSP) primary texts were not accessible; the tonal-correction formula is not verified.
- The internal parameters of the two-stage filter (pre-filter order, GEQ prototype gain, bandwidths) were not extracted from the paper; the GitHub code is the next place to look.
- No public description found of how other commercial reverbs (Valhalla, Altiverb, LiquidSonics) present multi-band decay controls beyond crossover multipliers (not researched).

---

## 3. Stability of user-defined graphs of DSP blocks with feedback

### Takeaway
Give every node a certified gain bound (an H∞ or ℓ2-induced gain, frozen-time for LTI nodes plus a factor for time variation). Build the nonnegative gain matrix of the routing graph and require its spectral radius to be below 1. That condition is sufficient for finite-gain stability of the whole interconnection (small-gain theorem, network form). Acyclic graphs have spectral radius 0, so only strongly connected components need checking. Delay-free loops must be broken by a fixed minimum delay that does not depend on the host block size, or solved algebraically when they are linear.

### Cited Findings
- [ESTABLISHED — bibliographic data from memory, not re-verified in this session] Small-gain theorem: G. Zames, "On the input-output stability of time-varying nonlinear feedback systems — Part I: Conditions derived using concepts of loop gain, conicity, and positivity," IEEE Trans. Automatic Control 11(2):228–238, 1966. A feedback loop of two finite-gain stable systems with gains γ1, γ2 is finite-gain stable if γ1·γ2 < 1.
- [PAPER: Dashkovskiy, Rüffer & Wirth] For networks of interconnected subsystems with linear gains, the small-gain condition is that the spectral radius of the gain matrix is less than one. Their nonlinear ISS small-gain condition is presented as a generalisation of that requirement. For linear subsystems with quadratic ISS-Lyapunov functions, r(G) < 1 implies the network is ISS. — [arXiv math/0506434](https://arxiv.org/abs/math/0506434); [arXiv 0901.1842](https://arxiv.org/pdf/0901.1842)
- [ESTABLISHED — book section listing found; exact theorem text not checked] Skogestad & Postlethwaite, *Multivariable Feedback Control*, §4.9.4 "Small gain theorem" (1st ed.). It covers the multivariable small-gain theorem with multiplicative matrix norms and the spectral-radius stability condition for stable loop transfer functions. — [book site](https://skoge.folk.ntnu.no/book/1st_edition/typo/)
- [PAPER: Härmä 1998] A. Härmä, "Implementation of recursive filters having delay free loops," Proc. IEEE ICASSP 1998. Filters with delay-free recursive loops, once thought non-realisable, are implemented by splitting them into a non-delay-free part and a pure delay-free part. — [Maastricht CRIS](https://cris.maastrichtuniversity.nl/en/publications/implementation-of-recursive-filters-having-delay-free-loops/)
- [PAPER: Pirkle 2014] The modified Härmä method extends this to loops with signal processing in the feedforward branch, with a step-by-step procedure. — [AES e-library 17517](https://www.aes.org/e-lib/browse.cfm?elib=17517)
- [PAPER: Borin, De Poli & Rocchesso 2000] "Elimination of delay-free loops in discrete-time models of nonlinear acoustic systems," IEEE TSAP 8(5):597–605, DOI 10.1109/89.861380 (the K-method). It transforms nonlinearities geometrically and the time-dependent equations algebraically, giving stable, accurate simulations even at low sample rates. — [Padova repository](https://research.unipd.it/handle/11577/1343915)
- [PAPER: Fontana, Avanzini & Rocchesso, DAFx-04 — via search only, site timed out] Extends delay-free-path computation to networks containing nonlinear blocks, and cites Härmä's technique for linear paths. — [DAFx-04 PDF](https://dafx.de/paper-archive/2004/P_113.PDF)
- [PAPER: Simper 2013] A worked example of solving a linear delay-free loop (the trapezoidal SVF) exactly by linear algebra. — [Simper PDF](https://cytomic.com/files/dsp/SvfLinearTrapOptimised2.pdf)
- [PAPER: Jot & Chaigne via secondary sources; Schlecht & Habets] Lossless or unitary feedback matrices give energy-preserving loops, and stability then comes from attenuation strictly below 1. — [arXiv 2402.11216](https://arxiv.org/abs/2402.11216). Further reading (not fetched): S. J. Schlecht & E. A. P. Habets, "On lossless feedback delay networks," IEEE TSP 65(6):1554–1564, 2017 (bibliographic data unverified).

### Inferences (all derived here; [HYPOTHESIS] unless marked)
- **Network small-gain bound (derivation).** Node k maps input u_k to output y_k with `‖y_k‖ ≤ γ_k ‖u_k‖`. Routing is `u_k = Σ_j W_kj y_j + e_k`, where e is external input. Then `‖u_k‖ ≤ Σ_j |W_kj| γ_j ‖u_j‖ + ‖e_k‖`. In vector form, with gain matrix `Γ_kj = |W_kj| · γ_j` (nonnegative): `ν ≤ Γν + ε`. If `ρ(Γ) < 1`, then `(I − Γ)^-1 = Σ_n Γ^n ≥ 0` exists and `ν ≤ (I − Γ)^-1 ε`, so the graph is finite-gain stable, given well-posedness (no delay-free loops) and causality. This is the linear-gain special case of the network small-gain theorem cited above. Stereo nodes and edges: use the largest singular value of each 2×2 routing block for |W_kj|, and the ℓ2-induced (MIMO H∞) node gain for γ_j.
- **Per-node gain bounds.**
  - LTI: `γ = max_ω |H(e^{jω})|`, or the largest singular value for stereo.
  - EQ: the maximum boost (linear).
  - Feedback comb or delay with feedback g: `H = z^-M/(1 − g z^-M)` gives `γ = 1/(1 − |g|)` [ESTABLISHED maths].
  - Ping-pong with a cross-feedback matrix of spectral norm |g|: `γ ≤ 1/(1 − |g|)`.
  - Flanger with feedforward g_ff and feedback g_fb: frozen-time `γ ≤ (1 + |g_ff|)/(1 − |g_fb|)`.
  - FDN with ‖A‖₂ = 1, per-pass attenuation magnitudes ≤ g_max < 1 and input/output gain vectors b, c: by the Neumann series, `‖H‖∞ ≤ ‖b‖·‖c‖/(1 − g_max)`. With `g_max = 10^(−3 m_min/(fs T60_max))`, e.g. m_min = 1500, fs = 48 kHz, T60 = 2 s gives g ≈ 0.898 and γ ≤ 9.8 (+19.8 dB). So feeding a long reverb back into itself is only *guaranteed* stable if the send is below about −20 dB. The bound is conservative.
- **Time-varying delays (chorus, flanger, modulated FDN lines).** For `y(t) = x(t − d(t))` with `d'(t) ≤ D' < 1`, a change of variables gives `‖y‖₂² ≤ ‖x‖₂²/(1 − D')`, so `γ ≤ 1/√(1 − D')`. Example: sinusoidal modulation of 2.5 ms amplitude at 1 Hz gives D' = 2π·1·0.0025 ≈ 0.0157 and γ ≤ 1.008. Linear interpolation is a convex combination, so its peak (ℓ∞) gain is ≤ 1. Multiply each modulated node's frozen-time bound by this factor.
- **Do not expand unitary nodes into the graph.** For a Hadamard-type orthogonal A, the elementwise bound is ρ(|A|) = √N even though ‖A‖₂ = 1. Certify each composite node (FDN, ping-pong) internally with norm arguments, then expose only its γ to the graph.
- **Computing ρ(Γ) cheaply and with certainty.**
  - [ESTABLISHED linear algebra; references not fetched] For an acyclic graph, Γ is permutation-similar to strictly triangular, so ρ = 0. For a general graph, ρ(Γ) is the maximum over the irreducible diagonal blocks of its Frobenius normal form, i.e. over the strongly connected components (find them with Tarjan's algorithm).
  - [ESTABLISHED linear algebra] For irreducible nonnegative Γ and any positive vector v, the Collatz–Wielandt bounds hold: `min_i (Γv)_i/v_i ≤ ρ(Γ) ≤ max_i (Γv)_i/v_i`. A few power iterations `v ← Γv/‖Γv‖` give a certified upper bound. Run it on every parameter change at control rate; N ≤ 16 nodes is trivial.
- **Less conservative frequency-wise test for LTI nodes.** Check `sup_ω ρ(Γ(ω)) < 1` with `Γ_kj(ω) = |W_kj|·|H_j(e^{jω})|`. This rests on ρ(G) ≤ ρ(|G|) for complex matrices and the spectral-radius stability condition; verify both against Horn & Johnson and Skogestad & Postlethwaite before relying on it. It helps when peaks sit at different frequencies, e.g. a high-passed feedback path through a dark reverb.
- **Monotonicity enables a safe gain projection.** ρ is monotone non-decreasing in every entry of a nonnegative matrix. If the user's settings give ρ(Γ) ≥ ρ_max, scale only the cycle-closing edge gains by the α found by bisection with ρ(Γ(α)) = ρ_max. This touches only feedback edges, and only when the user's settings would be unsafe.
- **Delay-free loops and block-size invariance.** Require every cycle to contain at least D_min samples of delay. Process the graph in internal chunks of at most D_min samples, in the topological order of the DAG obtained by cutting the delayed edges, which read from history. The output is then bit-identical for any host buffer size and adds no latency. If a cycle has no natural delay (e.g. EQ → chorus → EQ), an implicit D_min adds a comb filter with spacing fs/D_min (32 samples at 48 kHz gives 1.5 kHz spacing). Either show the user this explicit "loop delay", use per-sample processing for that SCC, or solve the loop algebraically (Härmä or Simper style) when all its nodes are linear.

### Gaps
- No in-session verification of the exact theorem statements in Skogestad & Postlethwaite or of the complex-vs-modulus spectral-radius inequality (Horn & Johnson).
- The Moylan & Hill (1978) and Vidyasagar (1981) large-scale-system small-gain papers are the classical linear-gain references; not checked.
- The DAFx-04 Fontana/Avanzini/Rocchesso text was not read (site timeout).

---

## 4. Stereo: correlation metering, goniometer, width, mono compatibility, decorrelation

### Takeaway
Meter the normalised L/R correlation over an integration time of about 600 ms and display a goniometer. Implement width as M/S scaling of S, which leaves the mono sum exactly unchanged. Get stereo decorrelation from the reverb structure (different output taps or matrices) or from velvet-noise decorrelators, not from polarity inversion or Haas delays, which cancel or comb-filter in mono.

### Cited Findings
- [VENDOR DOC/ESTABLISHED: Sound On Sound, H. Robjohns, Oct 2016] A correlation meter shows the "integrated phase correlation" between L and R on a −1…0…+1 scale: +1 for identical channels, 0 for an average 90° difference (fully decorrelated, very wide), −1 for polarity-inverted dual mono. Integration time is usually around 600 ms. Steady readings in the negative half mean reduced mono compatibility; brief small negative excursions are usually insignificant. — [SOS](https://www.soundonsound.com/sound-advice/q-what-are-my-phase-correlation-meters-telling-me)
- [VENDOR DOC] A goniometer is a real-time 2-D plot of L vs R amplitudes. Dual mono shows as a vertical line, and phase problems appear as cancellation along the centre line (via search snippet). — [Wikipedia: Goniometer (audio)](https://en.wikipedia.org/wiki/Goniometer_(audio)); [VSL manual](https://vsl.co.at/manuals/vienna-suite/goniometer)
- [PAPER] One MIR paper plots the goniometer over short buffers (e.g. 4096 samples) together with the normalised correlation of the buffered channels. — [arXiv 2302.01090](https://arxiv.org/pdf/2302.01090)
- [VENDOR DOC: FabFilter Pro-R 2] Stereo Width: 0 % is mono, 50 % is "maximum cross-feeding", 100 % is fully independent (multi-mono), and above 100 % the side signal is amplified. — [Pro-R 2 main controls](https://www.fabfilter.com/help/pro-r/using/maincontrols)
- [PAPER: Kendall 1995] G. S. Kendall, "The Decorrelation of Audio Signals and Its Impact on Spatial Imagery," Computer Music Journal 19(4):71–87, 1995 (bibliographic record confirmed; full text not read). — [catalogue record](https://katalog.lib.cas.cz/KNAV/EdsRecord/edsjsr,edsjsr.10.2307.3680992). Secondary: Truax reports Kendall's observation that uncorrelated signals over loudspeakers tend to be heard as separate sources. — [Truax](https://www.sfu.ca/~truax/OS2.html)
- [PAPER: Alary, Politis & Välimäki, "Velvet-Noise Decorrelator," DAFx-17, pp. 405–411] Sparse velvet-noise FIR decorrelators sound comparable to exponentially decaying white-noise decorrelators, with no latency and 87 % fewer operations (abstract-level). — [DAFx archive](https://dafx.de/paper-archive/details/QFIYNG5NjGx5Nsrw_3s-GA); [Aaltodoc](https://aaltodoc.aalto.fi/items/cb9fb582-7e6a-417a-9aa8-e933e6640a88)
- [PAPER: Schlecht, Alary, Välimäki & Habets, "Optimized Velvet-Noise Decorrelator," DAFx-18] Pulse positions and gains are optimised by an interior-point gradient method, starting from exponential velvet noise. Results: broadband decorrelation equivalent to white noise with 76 % fewer convolution operations; a lower-density variant saves 88 % with satisfactory results. Evaluation used MUSHRA-style coloration tests (expected artefacts: timbral change and transient smearing) and stereo tests (width, centre localisation, quality) on drums, guitar, female vocal and speech. — [AudioLabs page](https://audiolabs-erlangen.com/resources/2018-DAFx-VND)

### Inferences (derived here)
- [ESTABLISHED maths] Correlation: `r = E[LR]/√(E[L²]E[R²])`. A real-time form uses one-pole averages, `E_n[x] = α E_{n−1}[x] + (1−α)x_n` with `α = e^{−1/(τ fs)}`. τ = 0.6 s approximates the SOS "integration time", though "integration time" and the one-pole time constant are not identical [HYPOTHESIS]. Add ε to the denominator for silence.
- [ESTABLISHED maths] Width: `L' = M + wS`, `R' = M − wS`, so `L' + R' = 2M` for any w, giving exact mono compatibility of the width control itself.
- [HYPOTHESIS — derived here] With P_M = E[M²], P_S = E[S²], C = E[MS]: `r(w) = (P_M − w²P_S)/√((P_M + w²P_S)² − 4w²C²)`. If C ≈ 0, `r = (P_M − w²P_S)/(P_M + w²P_S)`. A width limiter that keeps r ≥ r_min clamps `w ≤ √( (1 − r_min)P_M / ((1 + r_min)P_S) )` (r_min = 0 gives w ≤ √(P_M/P_S)).
- [ESTABLISHED maths] Polarity inversion of one channel makes the mono sum `L − R = 2S`, so centred content (M) cancels completely and r tends to −1. A Haas or delay widener (R = x delayed by τ) gives a mono sum with comb filter `|1 + e^{−jωτ}| = 2|cos(ωτ/2)|`, with notches at `f = (2k+1)/(2τ)`. Two different allpass decorrelators A_L, A_R each keep a flat magnitude, but `(A_L + A_R)/2` is not flat, so the mono sum is coloured.
- [HYPOTHESIS] An FDN reverb's stereo outputs are different linear projections of the same decaying state. Their mono sum is just another projection, i.e. still a dense reverb tail rather than a cancellation. Decorrelation by structure (orthogonal output tap vectors) is therefore inherently safer for mono than post-hoc phase tricks. Verify by measuring r and the mono-sum spectrum in tests.

### Gaps
- The VND sequence length, pulse density and segment-decay parameters were not obtained (DAFx archive timeout).
- No authoritative standard found for correlation-meter ballistics (IEC/EBU); the 600 ms figure is from SOS.
- No primary source found on frequency-dependent width, e.g. keeping lows mono below about 100–200 Hz ([LORE]).

---

## 5. Intelligent controls: ducking, transient detection and preservation, adaptive damping and resonance suppression, tail-resonance detection, vocal clarity

### Takeaway
Commercial "intelligent" reverb features are public only at the description level: one-knob ducking with automatic detector settings (Pro-R 2), an auto gate, dry-signal "unmasking" EQ (Neoverb) and on-the-fly resonance suppression (soothe3). Implementable building blocks come from the literature: spectral-flux or HFC onset detection with median-based adaptive thresholds (Bello et al.), harmonic/percussive separation by median filtering (FitzGerald), the energy decay relief (Jot, via Smith) and colorless-FDN spectral-flatness criteria (Dal Santo et al.).

### Cited Findings
- [VENDOR DOC: FabFilter Pro-R 2] The Ducking knob sets the "range of the integrated, intelligent ducking feature" and triggers on the plug-in's input signal. No threshold, attack or release is exposed. Auto Gate has "automatic threshold and attack/release settings" and an adjustable hold time (sync option). Freeze produces "eternal" decay by recirculating the reverb tank. Predelay can sync to 1/4, 1/8, 1/16 or 1/32 notes with an offset of 50–200 %. — [Pro-R 2 main controls](https://www.fabfilter.com/help/pro-r/using/maincontrols)
- [VENDOR DOC: Kilohearts Compactor] In a sidechain configuration the detector reads the secondary input while gain reduction applies to the main input. Attack, hold and release are documented as how far ahead ducking starts, how long it holds, and how long recovery takes (via search snippet). — [Kilohearts docs](https://kilohearts.com/docs/snapins)
- [VENDOR DOC/LORE: Sound On Sound, J. Walden, Oct 2025] Ducking a reverb return from the vocal: a fast attack moves the reverb aside so words stay clear, while release is the more creative parameter; tune by ear. A frequency-selective version uses a multiband dynamic EQ on the return keyed by the vocal: low-cut and high-cut on the return ("shave off the low and high ends of the reverb return") plus dynamic bands, e.g. about 10 dB reduction around 1 kHz and about 2 dB around 2 kHz in the screenshot. No numeric attack, release or threshold values are given. — [SOS Cubase 14](https://www.soundonsound.com/techniques/cubase-14-keeping-ambience-effects-under-control)
- [VENDOR DOC: iZotope Neoverb] The Reverb EQ's "unmasking" analyses the dry input to keep the reverb from masking it, with one-click Unmask, a dry-vs-wet masking view, and setup by Reverb Assistant. — [iZotope features](https://izotope.com/en/products/neoverb/features); [Neoverb docs](https://s3.amazonaws.com/izotopedownloads/docs/neoverb/en/index.html). The SOS reviewer still often rolled off the low end before and after the reverb. — [SOS review](https://www.soundonsound.com/reviews/izotope-neoverb)
- [VENDOR DOC: oeksound soothe3] It "identifies problematic resonances on the fly" and applies matching reduction automatically, tracking shifting resonances and reducing only where needed. It offers Soft and Hard modes, a "detail" control for more surgical processing, tilt for low-end processing, a linear-phase option, and "zero latency" tracking plus a low-latency mode. — [oeksound soothe3](https://oeksound.com/plugins/soothe3/)
- [PAPER: Bello, Daudet, Abdallah, Duxbury, Davies & Sandler, "A Tutorial on Onset Detection in Music Signals," IEEE TSAP 13(5):1035–1047, 2005 — volume and pages from memory; title and authors confirmed] Detection functions (equation symbols were lost in extraction; forms as described in the text):
  - Spectral difference/flux sums rectified magnitude increases between STFT frames. Masri uses the L1 norm of the difference; Duxbury uses the L2 norm of the rectified difference, `H(x) = (x + |x|)/2`. Rectification counts only frequencies with energy increases, emphasising onsets over offsets.
  - HFC weights each bin's energy linearly by frequency (W_k = |k|) and works well for percussive onsets.
  - The first difference of log energy roughly simulates loudness perception.
  - Phase deviation uses the second difference of unwrapped phase.
  - Thresholds: fixed thresholds miss quiet onsets and over-detect loud passages. Adaptive thresholds based on a local (moving) median resist outliers better than linear smoothing. The experiments normalise, low-pass filter, subtract a moving-median threshold and pick local maxima above zero.
  - Results (true positives / false positives): negative log-likelihood 90.6 %/4.7 %, HFC 90 %/7 %, spectral difference 83.0 %/4.1 %, phase deviation 81.8 %/5.6 %, wavelet regularity modulus 79.9 %/8.3 %, with a 50 ms match window. — [Bello tutorial PDF](https://www.cs.bu.edu/fac/snyder/cs583/Literature%20and%20Resources/bello_onset_tutorial.pdf)
- [ESTABLISHED: Wikipedia] Plain spectral flux can give false onsets when vibrato moves partials between neighbouring bins. The "SuperFlux" variant suppresses this with maximum filtering. — [Wikipedia: Spectral flux](https://en.wikipedia.org/wiki/Spectral_flux)
- [PAPER: FitzGerald, "Harmonic/Percussive Separation using Median Filtering," DAFx-10] Median filtering the spectrogram across time enhances harmonic content; across frequency it enhances percussive content. Comparing the two gives (binary or soft) harmonic and percussive masks. — [PDF](https://www.audiolabs-erlangen.com/resources/aps-w23/papers/2010_FitzGerald_HarmonicPercussiveSep_DAFx.pdf); [DAFx archive](https://dafx.de/paper-archive/details/DsmIVcydPX66AuaqEmKyTQ)
- [ESTABLISHED: J. O. Smith, PASP, citing Jot 1992] Energy decay relief: `EDR(t_n, f_k) = Σ_{m=n}^{M} |H(m,k)|²`, where H(m,k) is the STFT, typically with a 30–40 ms Hann window. It generalises the (Schroeder backward-integrated) energy decay curve to multiple bands, and the frequency axis can be warped to Bark. — [CCRMA PASP: EDR](https://ccrma.stanford.edu/~jos/pasp/Energy_Decay_Relief.html)
- [PAPER: Dal Santo, Prawda, Schlecht & Välimäki] Coloration in delay-network reverbs shows up as metallic ringing. A differentiable FDN with a spectral loss that pushes the magnitude response toward flatness (plus a sparsity or density term) reduces perceived coloration in listening tests. Later versions add attenuation filters and scattering matrices. — [arXiv 2402.11216](https://arxiv.org/abs/2402.11216)
- [VENDOR DOC: FabFilter Pro-R 2] Distance at 0 % sounds close to the source; increasing it gives a longer build-up and a more diffuse tail. Character at 100 % gives a chorus-like effect. — [Pro-R 2 main controls](https://www.fabfilter.com/help/pro-r/using/maincontrols)
- [ESTABLISHED — standard not fetched; definition unverified in this session] Clarity index (ISO 3382-1:2009, *Acoustics — Measurement of room acoustic parameters — Part 1: Performance spaces*): `C_te = 10 log10( ∫_0^te p²(t)dt / ∫_te^∞ p²(t)dt )`, with te = 50 ms for speech (C50) and 80 ms for music (C80).

### Inferences
- [HYPOTHESIS] A one-knob "Range" ducking (Pro-R style) is achievable with an automatic threshold: track the long-term input level, e.g. an RMS envelope over a few seconds, and place the threshold a fixed number of dB below it, so ducking follows the performance without user tuning. Expose expert attack, hold, release and threshold-offset controls. All numeric defaults (e.g. attack 1–10 ms, hold 0–100 ms, release 150–600 ms) are proposals with no source found; validate by listening.
- [HYPOTHESIS] Spectral flux has one-hop latency, and a centred moving median needs look-ahead. In real time, use a causal median of past frames, or a time-domain detector with zero latency (difference of fast and slow envelopes, or the log-energy first difference). Report any look-ahead as plugin latency (the project forbids hidden latency).
- [HYPOTHESIS] Transient preservation:
  - (a) Momentarily reduce the reverb send, or the early-reflection send, on detected transients.
  - (b) Feed the reverb mostly the harmonic component from FitzGerald HPSS. This adds STFT latency equal to the window, so report it.
  - (c) Use pre-delay so the dry attack stays unmasked.
  - (d) Shape the reverb's onset build-up (a "Distance" or "attack" control).
- [HYPOTHESIS] Adaptive damping: a dry-keyed dynamic EQ on the wet signal (Neoverb- or SOS-style frequency-selective ducking) is the safe, non-recursive option. Dynamically modulating the FDN attenuation filters is possible but must keep every attenuation magnitude ≤ g_max < 1 at all times with a unitary matrix, and use time-varying-stable filter structures (SVF or one-pole), so the stability guarantee of Section 3 survives.
- [HYPOTHESIS] Tail-resonance detection:
  - Offline QA: compute the EDR of the plugin impulse response per preset. Fit per-bin decay slopes and convert to `T60(f_k) = −60/slope`. Flag bins whose T60 exceeds the third-octave median by more than about 5 % (the JND above) or whose level exceeds a smoothed spectral envelope by a threshold in dB. Also track the spectral flatness of the late response (Dal Santo et al.).
  - Online: a "spectral persistence" measure on the wet output during input silence, using a gate on the dry input. Compare each bin's decay rate with the decay-EQ target; a bin that rings longer than its target triggers a slow, bounded narrow cut in that band's attenuation filter.

### Gaps
- No vendor document exposes ducking time constants or how Pro-R 2's "intelligent" ducking or auto gate work internally.
- No peer-reviewed paper found on "transient-preserving reverb" as such; strategies above are combinations of established tools.
- No primary engineering-literature source verified for pre-delay values for vocal clarity; Haas/precedence literature not fetched.

---

## Implications for ZYGOTE REVERB

### A. EQ architecture (one engine, seven placements)
1. **Band engine (shared).** Three realisations behind one parameter model (type, f0, gain dB, Q or BW, slope S):
   - (i) RBJ biquads (TDF-II, double-precision coefficients) for static bands.
   - (ii) Vicanek matched biquads for bands above about fs/8, or when analog-shape fidelity matters (attenuation and feedback filters, high shelves).
   - (iii) The Simper TPT SVF for any modulated, smoothed or dynamic band.
   All coefficient maths runs off the audio thread or at control rate (16–32 samples) from one-pole-smoothed parameters in dB and log-frequency. Unit-test every type against the analog magnitude, the RBJ boost/cut reciprocity, and stability-triangle membership.
2. **Graphic EQ.** ISO 266 centres: 10-band octave (31.5 Hz–16 kHz), 15-band from every second third-octave, 31-band third-octave (20 Hz–20 kHz; `f = 1000·10^(n/10)`, n = −17…13). Band-interaction compensation uses the ACGE method: per-band Orfanidis-type peak with `g_B = c·g`, interaction matrix at centres plus midpoints, least squares with one iteration. Parameters (c, B_m, prototype gain) are re-optimised offline per band count and per sample rate. Ship the result as lookup tables, or a small network as in the NGEQ paper, to avoid real-time matrix solves.
3. **Placements.**
   - Input EQ (L/R or M/S; HPF and LPF first).
   - Early-reflection EQ.
   - Decay EQ: T60(f) curve (e.g. 6 parametric bands like Pro-R 2, or GEQ handles) mapped to per-line attenuation filters `A_i(f) = −60 M_i/(fs T60(f))` dB. Use a two-stage design: shelving pre-filter for DC/Nyquist and overall slope, then a GEQ fit with T60-domain weighting. Add tonal correction about ∝ 1/√T60(f), to be verified.
   - Feedback EQ on delay and graph feedback edges. Its maximum boost enters the stability gain matrix.
   - Late-tail EQ.
   - Per-delay EQ: the delay decay EQ uses the same attenuation formula with M = delay length.
   - Output EQ (M/S capable; EQ on S is mono-invisible).
4. **Acceptance tests.** T60(f) measured via EDR within 5 % of target at octave centres (JND-based). GEQ error ≤ ±1 dB at command points and midpoints. Matched filters within a stated dB tolerance of the analog prototype up to 0.9·Nyquist.

### B. Stability analysis for the user routing graph (with cycles)
1. Each node exposes `gainBound()`, recomputed on parameter change:
   - LTI: max |H| (EQ: max boost).
   - Comb or delay with feedback g: `1/(1 − |g|)`.
   - FDN: `‖b‖‖c‖/(1 − g_max)` with `g_max = 10^(−3 m_min/(fs T60_max))`.
   - Modulated delay: frozen bound × `1/√(1 − max|d'|)`.
   - Saturators with slope ≤ 1 and f(0) = 0: 1.
   Unitary internals (FDN matrix, ping-pong cross-feed) are certified inside the node and never expanded into the graph.
2. Graph gain matrix `Γ_kj = σ_max(W_kj)·γ_j`. Find SCCs (Tarjan); acyclic parts need no check. For each SCC, compute the Collatz–Wielandt upper bound by power iteration. Stability certificate: `ρ(Γ) ≤ ρ_max < 1` (propose ρ_max = 0.98 as a starting point [HYPOTHESIS]). Optional tighter LTI test: `max_ω ρ(Γ(ω))` on a log-frequency grid (verify the theory first).
3. If the certificate fails, scale only the cycle-closing edge gains by the α from bisection (ρ is monotone), and show a "feedback limited" indicator in the UI. Never alter the sound when the graph is already safe.
4. Delay-free loops: every cycle must contain ≥ D_min samples, e.g. 32 [HYPOTHESIS]. Process in internal chunks ≤ D_min, so results are identical for any host block size with no added latency. Instantaneous cycles get an explicit, user-visible loop-delay parameter, or per-sample processing for that SCC. Purely linear cycles may later be solved exactly (Härmä/Simper method).
5. Explicit exceptions: Freeze (ρ = 1, lossless, input muted, as in Pro-R 2 "eternal decay") and an opt-in "self-oscillation" mode (ρ > 1 allowed only with a mandatory in-loop saturator that bounds the amplitude).

### C. Non-intrusive safety (no continuous colouring)
- Prevention first: the parameter projection above guarantees linear stability by construction.
- State hygiene: flush denormals to zero; check NaN/Inf per block and reset only the affected node; use a DC blocker of about 5 Hz only on feedback edges [HYPOTHESIS].
- Fault guard: an emergency limiter at an internal ceiling far above normal levels (e.g. +24 dBFS internal [HYPOTHESIS]), which only engages on faults and raises a UI or log flag. Its engagement counts as a test failure in CI.
- Tests: an impulse-response energy-decay test for every factory preset and for random graphs. Output energy must decay monotonically after the excitation, ρ must be certified, and the result must be block-size invariant (compare renders at 32, 64, 441, 512 and 2048-sample buffers).

### D. Stereo width and correlation
- Width: M/S `L' = M + wS`, `R' = M − wS`, w from 0 to 2 (0–200 %, like Pro-R 2's above-100 % side boost). Optional auto-limit keeps `r ≥ r_min` via `w ≤ √((1 − r_min)P_M/((1 + r_min)P_S))`, using running P_M and P_S.
- Decorrelation: from FDN output tap vectors that are orthogonal per channel, plus optional velvet-noise decorrelators (sparse FIR, zero latency) on early reflections or delays. No polarity tricks; Haas widening is offered only as an explicit creative effect, labelled "not mono-safe".
- Meters: correlation `r = E[LR]/√(E[L²]E[R²] + ε)` with one-pole averaging (τ ≈ 0.6 s), plus a goniometer plotting `x = (R − L)/√2`, `y = (L + R)/√2` (one common convention: mono gives a vertical line). Show both for the wet bus and for the full output. QA asserts mono-sum spectral deviation limits for presets.

### E. Ducking
- Detector on the dry input (or an external sidechain): peak or RMS envelope with attack, hold and release. Gain computer with "Range" (maximum dB reduction) and an auto threshold (long-term level minus an offset), applied to the wet signal post-reverb.
- Modes: broadband, or frequency-selective (dynamic-EQ bands on the wet signal keyed by the dry band energies, unmasking-style).
- Separate ducking for reverb and delays, so the delay tail can duck harder than the reverb.
- Defaults to be tuned by listening tests (unsourced proposals): attack 2–10 ms, hold 20–50 ms, release 200–400 ms, Range 0–24 dB. No look-ahead by default; optional look-ahead adds reported latency.

### F. Transient preservation
- A zero-latency time-domain detector (fast/slow envelope difference on log energy) drives a short gain dip on the reverb and early-reflection send ("Transient Guard": amount in dB and recovery time).
- An optional high-quality mode uses STFT spectral flux with a causal median threshold, or HPSS (FitzGerald) so mainly the harmonic part feeds the late reverb. The STFT window latency is reported to the host.
- Combine with tempo-syncable pre-delay and a build-up (distance or attack) control.

### G. Adaptive damping
- Default: a dry-keyed dynamic EQ on the wet signal (non-recursive, so it cannot destabilise anything).
- Advanced: "Adaptive Decay", which slowly modulates the decay-EQ T60 per band from input features. For example, shorten high-frequency or low-mid decay when the input is dense in that band. Constraints: attenuation magnitudes always ≤ g_max < 1, unitary feedback matrix, SVF or one-pole time-varying-safe structures, and smoothing of at least about 100 ms [HYPOTHESIS] to avoid pumping.

### H. Tail-resonance detection
- Offline (CI and preset QA): EDR-based per-bin T60 and spectral-flatness checks on impulse responses. Flag narrow bins whose T60 is more than 5 % above the band target, or whose late magnitude stands above the smoothed envelope by a threshold. Report "ringing modes" in the measurement report.
- Online (optional): during input silence (dry gate closed), track per-bin decay rates of the wet signal. A persistent outlier inserts a slow, depth-limited narrow cut into the attenuation filters (it shortens that mode instead of just lowering its level). Show this in the UI as a "resonance tamer" with a depth control, and log every engagement in the measurement report.
- Validate both against listening tests and against the colorless-FDN literature (Dal Santo et al.) before claiming quality improvements.
