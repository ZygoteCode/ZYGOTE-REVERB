# Accurate graphic (10/15/31-band) and parametric (8+ band) EQ design for ZYGOTE REVERB: ACGE-family GEQs, ISO frequencies, parametric band formulas (RBJ, Orfanidis, Vicanek, Simper SVF), tilt/notch/band-pass/resonance, stereo modes, phase and display, smoothing

Research date: 2026-12-20. Scope: what `research_notes/Riverbero artificiale delay e modulazione/eq_routing_spatial_intelligent.md` left open. The open items were 15/31-band parameters, other sample rates, tilt, notch, band-pass and resonance details, smoothing, stereo modes and accuracy figures. Target: C++20, zero-latency, fs = 44.1, 48, 96 and 192 kHz, AGPL-3.0.

Evidence labels (same scheme as the sibling notes, plus two additions):
- [PAPER] peer-reviewed or technical paper.
- [STANDARD] standard, or a secondary source quoting one.
- [VENDOR DOC] manual or spec sheet. Describes practice only.
- [USER REPORT] forum post or repository README.
- [PATENT] Google Patents record. Its status is Google's assumption, not a legal conclusion. Nothing here is legal advice.
- [CODE] code repository or licence record.
- [HYPOTHESIS] our own proposal or derivation, which needs validation.
- [COMPUTED] our own NumPy re-implementation from the published equations. It was first validated against published error figures (section 1). It is reproducible but not peer-reviewed.

"via search snippet" means the page itself was not fetched. Older results carry their year.

**Corrections to the "already known" baseline.**
1. The ACGE band filter is not the prescribed-Nyquist-gain Orfanidis design. It is the Orfanidis *textbook* peak/notch biquad, "in which the reference gain at dc is set to 1". This bilinear design also has unity gain at Nyquist. The prescribed-Nyquist variant appears only in the 2020 symmetric designs (SGE3/SGEB).
2. The octave corrections 1.395/1.170/0.760·ω_c are correct. They equal the published f_B = 5580/9360/12160 Hz for the 4/8/16 kHz bands. They come from a closed-form rule that generalises to any sample rate (section 1).
3. The other known items were confirmed: c = 0.30, 17 dB prototype gain, one iteration, RBJ S = 1, and the M/S identity.

---

## 1. ACGE and interaction-matrix least-squares GEQ design: band filter, c, bandwidth rules and Nyquist corrections, prototype gain, evaluation points, iterations; 15- and 31-band layouts; 48/96/192 kHz; code and licences

### Takeaway
Published parameter sets exist for three designs, all at 44.1 kHz and ±12 dB:
- **Octave** (Välimäki & Liski 2017): c = 0.30, B = 1.5·ω_c, the top three bands narrowed, g_p = 17 dB, 19 design points, one iteration. Worst error ≈ 0.87–0.92 dB.
- **Third-octave ACGE3** (Liski & Välimäki, DAFx-17): c = 0.40, B ≈ 0.4662·ω_c, the six top bands hand-tuned, g_p = 17 dB, 61 points, one iteration. Hard case 0.98 dB, zigzag 0.41 dB, 279 operations per sample.
- **Third-octave SGE3** (Rämö et al. 2020): prescribed Nyquist gain, c = 0.38, g_p = 11 dB. Max error 0.81 dB.

No published 15-band, 48, 96 or 192 kHz parameters were found. Our re-implementation reproduces the published figures. It also shows that the hand-tuned top-band bandwidths equal a closed-form "lower-anchored" rule. With that rule and the published c and g_p, the octave and third-octave designs stay at or near the 1 dB target at all four rates (octave 0.81–0.92 dB on the 1024 binary cases). A 15-band (2/3-octave) design works with c ≈ 0.32–0.36. The live gain solve costs microseconds in C++, so no neural network is needed.

### Cited Findings
**Band filter (exact form used by ACGE and ACGE3)**
- [PAPER, 2017] The band filter is Orfanidis' textbook peak/notch, "in which the reference gain at dc is set to 1":
  `H(z) = [(1 + Gβ) − 2cos(ω_c) z⁻¹ + (1 − Gβ) z⁻²] / [(1 + β) − 2cos(ω_c) z⁻¹ + (1 − β) z⁻²]`
  - `β = tan(B/2)` when G = 1.
  - `β = sqrt(|G_B² − 1| / |G² − G_B²|) · tan(B/2)` otherwise.
  - G is the linear peak gain, G_B the linear gain at bandwidth B = 2π f_B/fs, and ω_c = 2π f_c/fs.
  - The bandwidth is chosen so that the dB gain g_B,m = c·g_m is reached at the neighbouring centre frequencies.
  — [Liski & Välimäki, "The Quest for the Best Graphic Equalizer", DAFx-17, eqs. 1–2](http://www.dafx17.eca.ed.ac.uk/papers/DAFx17_paper_94.pdf)
- [PAPER, 2019] Restated for the octave ACGE with fs = 44100 Hz. The b0,m factors are pulled into one global gain `G0 = Π b0,m`, which saves M − 1 multiplications. Licence CC BY 4.0. — [Välimäki & Rämö, "Neurally Controlled Graphic Equalizer", IEEE/ACM TASLP 27(12), 2019](https://acris.aalto.fi/ws/portalfiles/portal/40860405/V_lim_ki_Neurally_Controlle_Graphic_Equalizer.08809819_1.pdf)
- [COMPUTED] Edge identities of this filter, checked numerically (ratios 1.00000 ± 1e-5 at 1, 8 and 16 kHz, ±12 and 17 dB, 44.1 kHz):
  - The two G_B frequencies satisfy ω₂ − ω₁ = B exactly.
  - They also satisfy tan(ω₁/2)·tan(ω₂/2) = tan²(ω_c/2), i.e. the centre is the geometric mean of the prewarped edges.

**Octave parameters (10 bands, 44.1 kHz)**
- [PAPER, 2017] Centres are 31.25, 62.5, 125 Hz … 16 kHz (exact base 2).
- [PAPER, 2017] c = 0.3. Max error stays below 1 dB for c between 0.28 and 0.38, a "non-traditional choice" that "appears to be crucial for accurate automatic design".
- [PAPER, 2017] B_m = 1.5·ω_c,m, which equals the difference between the upper and lower neighbour centres.
- [PAPER, 2017] For the 4, 8 and 16 kHz bands, "the 0.3·g_m point occurs at the lower neighboring center frequency (but not at the higher one)". This gives f_B = 5580, 9360 and 12160 Hz instead of 6000, 12000 and 24000 Hz.
- [PAPER, 2017] 19 design points: the centres plus the geometric means between them.
- [PAPER, 2017] Prototype gain g_p = 17 dB. Entries are the dB response divided by g_p, so the diagonal is 1.
- [PAPER, 2017] Solve `g = B⁺t₁ = (BᵀB)⁻¹Bᵀt₁`. t₁ holds the command gains in odd rows and their averages (dB) in even rows.
- [PAPER, 2017] One iteration: rebuild B₁ with the gains g from the first solve and solve again.
  - The first iteration changes gains by up to ≈ 0.4 dB, the second by ≈ 0.05 dB or less.
  - The error "saturates at 0.87 dB" for the hardest setting.
  — [DAFx-17](http://www.dafx17.eca.ed.ac.uk/papers/DAFx17_paper_94.pdf)
- [PAPER, 2019] Same values restated as B8 = 1.395·ω_c,8, B9 = 1.170·ω_c,9, B10 = 0.760·ω_c,10. Midpoints are 44.19, 88.39, 176.8, 353.6, 707.1, 1414, 2828, 5657 and 11 314 Hz. "Reported maximum error of ACGE is approximately ±0.9 dB". — [Välimäki & Rämö 2019](https://acris.aalto.fi/ws/portalfiles/portal/40860405/V_lim_ki_Neurally_Controlle_Graphic_Equalizer.08809819_1.pdf)

**Third-octave ACGE3 (31 bands, 44.1 kHz)**
- [PAPER, 2017] Centres in Hz (exact base 2): 19.69, 24.80, 31.25, 39.37, 49.61, 62.50, 78.75, 99.21, 125.0, 157.5, 198.4, 250.0, 315.0, 396.9, 500.0, 630.0, 793.7, 1000, 1260, 1587, 2000, 2520, 3175, 4000, 5040, 6350, 8000, 10080, 12700, 16000, 20160.
- [PAPER, 2017] f_B in Hz, Table 1: 9.178, 11.56, 14.57, 18.36, 23.13, 29.14, 36.71, 46.25, 58.28, 73.43, 92.51, 116.6, 146.9, 185.0, 233.1, 293.7, 370.0, 466.2, 587.4, 740.1, 932.4, 1175, 1480, 1865, 2350, 2846, 3502, 4253, 5038, 5689, 5573.
  - Nominal `B_m = (2^{1/3} − 2^{−1/3})·ω_c,m ≈ 0.4662·ω_c,m`.
  - The six top bands (bold in the paper) were "tuned by hand" so that their left sides cross the lower neighbour centre.
- [PAPER, 2017] c = 0.4. The acceptable range is 0.38–0.40. c = 0.3 gave "too narrow filters", so the response droops between commands, and all +12 dB exceeds 1 dB at high frequencies.
- [PAPER, 2017] g_p = 17 dB (same as octave). 61 design points (61 × 31 matrix, pseudo-inverse). One iteration.
- [PAPER, 2017] For third-octave, the error "is not evaluated at the intermediate points" even though they are used in the design. On plateaus it is evaluated at 16 points between commands.
- [PAPER, 2017] MATLAB companion code at [research.spa.aalto.fi/publications/papers/dafx17-geq/](http://research.spa.aalto.fi/publications/papers/dafx17-geq/): `acge3.m`, `interactionMatrix.m`, `pareq.m`, `readme.txt`. — [DAFx-17](http://www.dafx17.eca.ed.ac.uk/papers/DAFx17_paper_94.pdf)
- [CODE] That companion page states no licence. `readme.txt` was not read. — [Aalto companion page](http://research.spa.aalto.fi/publications/papers/dafx17-geq/)

**Symmetric third-octave and Bark designs (SGE3/SGEB, 2020)**
- [PAPER, 2020] Band filters use the Orfanidis prescribed-Nyquist-gain form with G0 = 1. Coefficients in the paper's notation:
  - `k0 = V(G_Nq + W² + A₂)`, `a1 = −2V(1 − W²)`, `a2 = V(1 + W² − A₁)`, `V = 1/(1 + W² + A₁)`.
  - `W² = sqrt(|G² − G_Nq²| / |G² − 1|) · tan²(ω_c/2)`.
  - C, D and ΔΩ are as in Orfanidis 1997; the HTML extraction garbled them. See section 4 for the full Orfanidis equations.
- [PAPER, 2020] The Nyquist gain is ≈ 0 dB for third-octave bands 1–22 (Bark 1–18). For higher bands it follows a cubic in the band's dB gain, `g_Nq = q₁·g + q₃·g³`.
  - Third-octave bands 23…31: q₁ = 0.00166, 0.00295, 0.00544, 0.0105, 0.0214, 0.0456, 0.103, 0.257, −0.754; q₃ = 8.09e-6, 1.25e-5, 1.91e-5, 2.84e-5, 4.08e-5, 5.46e-5, 6.27e-5, 3.68e-5, −1.18e-4.
  - Bark bands 19…24: q₁ = 0.00377, 0.00606, 0.0111, 0.0244, 0.0714, 0.134; q₃ = 1.61e-5, 2.30e-5, 3.43e-5, 5.35e-5, 7.98e-5, 8.37e-5.
  - The targets came from an analog-shaped EQ oversampled at 10 MHz and read at 22.05 kHz.
  - Fit error is within ±0.5 dB for band 31 and within ±0.2 dB elsewhere.
- [PAPER, 2020] SGE3 parameters: c = 0.38; g_p = 11 dB; one WLS iteration with unit weights.
  - Bandwidths for bands 17–31 are reduced: f_B = 369.7, 465.8, 586.8, 739.3, 930.6, 1172, 1476, 1857, 2338, 2943, 3704, 4638, 5684, 6803, 4117 Hz.
  - "Further iterations … reduced accuracy", possibly because only 61 design points are used.
- [PAPER, 2020] SGEB (24 Bark bands) parameters: c = 0.36 for band 1 and 0.42 for the others; g_p = 1 dB; 2 WLS iterations; W = diag(1, 0.5, …, 0.5).
- [PAPER, 2020] Parameters were tuned on 8192 command sets, half extreme and half random integers in [−12, 12]. fs = 44.1 kHz. Article licence CC BY 4.0.
  — [Rämö, Liski & Välimäki, Appl. Sci. 10(4):1222, 2020 (HTML; formulas partly garbled in extraction, verify against PDF/code)](https://www.mdpi.com/2076-3417/10/4/1222/htm)
- [CODE] `jussi-ramo/auditory-graphic-equalizers` (MATLAB) is **MIT-licensed**. It contains `design_band_filters.m`, `interactionMatrix_SGE3.m`, `interactionMatrix_Bark.m`, `sge3_gains.m`, `bark_gains.m`, `peq_SGE.m`, neural-net parameter files and more. The Aalto zip page states no licence. — [GitHub](https://github.com/jussi-ramo/auditory-graphic-equalizers); [Aalto page](http://research.spa.aalto.fi/publications/papers/applsci-auditoryEQ/)

**Other code and patents**
- [CODE] `KPrawda/Two_stage_filter` (MATLAB) is **GPL-3.0**. It contains `aceq.m` (octave ACGE), `acge3.m`, `interactionMatrix.m`, `pareq.m`, shelving filters and the two-stage attenuation filter for reverberation. — [GitHub](https://github.com/KPrawda/Two_stage_filter)
- [PATENT] US 7,676,048 B2, "Graphic equalizers" (Texas Instruments; inventor R. Tsutsui).
  - Dates: priority 2004-05-14, filed 2005-05-11. Google shows **Active, adjusted expiration 2028-11-18**.
  - Claim 1: a cascade of N second-order bilinear peak/notch filters in which each filter's centre frequency matches its neighbour's band-edge frequency and the bandwidth constant α is the same for all filters.
  - Dependent claims 3–5: "leak gain compensation" by linear or iterated linear approximation.
  - Independent claim 6: a method of converting desired gains into compensated gains that account for leak gains.
  — [Google Patents](https://patents.google.com/patent/US7676048)
- [PATENT] US 8,014,541 B1, "Method and system for audio filtering" (Abel & Berners, Kind of Loud Tech).
  - Dates: priority 2004-10-08, filed 2005-10-11.
  - Claim 1: band gains processed into IIR filter gains and their adjacent-band interference, so that the combined gain ≈ the band gains. Claims 2–3: a (precomputed) matrix. Claim 7: cascade.
  - Google shows "**Expired - Fee Related**", lapsed 2015-09-06.
  — [Google Patents](https://patents.google.com/patent/US8014541)

**Validation of our re-implementation (published parameters, 44.1 kHz)**
- [COMPUTED] Octave, all 1024 binary ±12 dB settings, strict criterion (centres + geometric midpoints + 17 interior points on plateaus):
  - 1.282 dB with no iteration, **0.919 dB with one iteration**, 0.905 dB with two.
  - Published: < 1 dB with one iteration, saturating at 0.87 dB.
- [COMPUTED] ACGE3 with the Table 1 bandwidths:
  - Zigzag **0.413/0.411 dB** (published 0.41).
  - DAFx-17 hard vector **0.974 dB** (published 0.98).
  - 3000 random integer settings: **mean of per-setting max 0.530 dB** (Rämö 2020 reports 0.53 for ACGE3) and max 0.98 dB (published 0.97 over 10 000 settings).
  - Random *binary* ±12 patterns are harder: max ≈ 1.19–1.20 dB.

### Inferences
- [HYPOTHESIS + COMPUTED] **Closed-form top-band rule ("lower-anchored").** Put the c·g point of band m exactly on the centre of band m − 1, using the edge identities above:
  ```
  B_1 = (r − 1/r)·ω_1                                   (r = 2, 2^(2/3), 2^(1/3))
  B_m = 2·atan( tan²(ω_m/2) / tan(ω_{m−1}/2) ) − ω_{m−1}   for m ≥ 2
  ```
  - It reproduces the published hand-tuned octave values: 5567/9352.5/12159.5 Hz vs 5580/9360/12160.
  - It reproduces ACGE3 bands 26–31: 2844/3500/4245/5024/5662/5489 Hz vs 2846/3502/4253/5038/5689/5573.
  - At low frequencies it converges to the nominal r − 1/r rule (1.5·ω_c for octave, 0.4662·ω_c for third-octave).
  - Using it for all bands at 44.1 kHz gives the same accuracy as the published tables: octave 0.915 dB; ACGE3 special sets 0.82/0.82/0.41/0.41/0.97 dB.
  - Recommendation: compute B_m in `prepareToPlay(fs)` instead of shipping tables.
- [COMPUTED] **B/ω_c from the rule**, octave bands 1…10:
  - 44.1 kHz: 1.500 1.500 1.500 1.500 1.498 1.492 1.470 1.392 1.169 0.760
  - 48 kHz: 1.500 1.500 1.500 1.500 1.498 1.494 1.475 1.407 1.207 0.818
  - 96 kHz: 1.500 ×5, 1.498 1.494 1.475 1.407 1.207
  - 192 kHz: 1.500 ×6, 1.498 1.494 1.475 1.407
- [COMPUTED] **B/ω_c from the rule**, third-octave top bands (all lower bands 0.466):
  - 44.1 kHz, bands 19–31: 0.465 0.465 0.464 0.463 0.462 0.459 0.455 0.448 0.437 0.421 0.396 0.354 0.272
  - 48 kHz, bands 20–31: 0.465 0.465 0.464 0.462 0.460 0.456 0.451 0.442 0.428 0.406 0.372 0.311
  - 96 kHz, bands 23–31: 0.465 0.465 0.464 0.462 0.460 0.456 0.451 0.442 0.428
  - 192 kHz, bands 26–31: 0.465 0.465 0.464 0.462 0.460 0.456
- [COMPUTED] **Octave accuracy at other rates** (c = 0.30, g_p = 17 dB, rule bandwidths, one iteration, all 1024 binary ±12 dB):
  - 44.1/48/96/192 kHz: **0.915 / 0.889 / 0.807 / 0.806 dB**.
  - On 3000 random integer settings with the strict criterion: max 1.05–1.08 dB, mean 0.49–0.51 dB. The worst cases are a near-zero command between two large commands; the 2019 NGEQ paper describes the same pattern.
  - Without any top-band correction (B = 1.5·ω_c everywhere): 2.88 / 4.30 / 1.38 / 0.82 dB. The correction is mandatory at 44.1, 48 and 96 kHz and nearly irrelevant at 192 kHz.
- [COMPUTED] **Third-octave accuracy at other rates** (c = 0.40, g_p = 17 dB, rule bandwidths, one iteration; robust evaluator, see below). Special sets are listed as all+12 / all−12 / zigzag+ / zigzag− / hard:
  - 44.1 kHz: special 0.82/0.82/0.41/0.41/0.97; random-integer max 0.98, mean 0.53; random-binary max 1.19.
  - 48 kHz: special 0.60/0.60/0.41/0.41/0.93; random-integer max 0.92, mean 0.53; random-binary max 1.19.
  - 96 kHz: special 0.28/0.28/0.41/0.41/0.89; random-integer max 0.81; random-binary max 1.20.
  - 192 kHz: same as 96 kHz.
  - So the published c and g_p carry over unchanged.
- [COMPUTED] **15-band (2/3-octave) ACGE-type design**, our proposal, since none is published:
  - Centres 1000·2^{2k/3} (24.80 … 16000 Hz); nominal B/ω_c = 2^{2/3} − 2^{−2/3} = 0.9574; rule bandwidths for the top bands.
  - Sweep at 48 kHz (3000 random binary + 2000 random integer): c is the dominant parameter and g_p (8–20 dB) changes results by ≤ 0.04 dB.
    - With the strict criterion (midpoints included) the best is c = 0.32 (max ≈ 1.12 dB on the subset).
    - With the third-octave criterion (centres + plateaus) the best is c = 0.36 (max ≈ 0.85 dB).
  - Exhaustive check on all 32 768 binary settings plus 5000 random integer settings at 44.1 kHz:
    - c = 0.32: binary 1.018 dB; random integer 1.128 dB (strict) or 0.978 dB (centres + plateaus).
    - c = 0.34: binary 1.095 dB (strict) or 0.901 dB; random integer 1.179 dB (strict) or 0.860 dB.
    - c = 0.36, g_p = 11: binary 1.233 dB (strict) or 0.869 dB; random integer 1.252 or 0.831 dB (mean 0.430).
    - c = 0.36, g_p = 17: binary 1.227 or 0.921 dB; random integer 1.256 or 0.845 dB.
  - At 48 kHz:
    - c = 0.32: binary 0.982 dB (strict) or 0.925 dB; random integer 1.129 or 0.850 dB (mean 0.427).
    - c = 0.34: binary 1.095 or 0.879 dB; random integer 1.180 or 0.826 dB.
  - **Proposal:**
    - Default c = 0.32, g_p = 17 dB, one iteration. It is ≈ 1.0 dB on every binary setting under the strict octave-style criterion and ≤ 0.98 dB under the third-octave criterion.
    - c = 0.34–0.36 trades lower centre and plateau error (0.83–0.92 dB) for higher midpoint error (1.1–1.25 dB).
  - Without the iteration: 1.76–1.77 dB. Keep the iteration.
  - B/ω_c at 48 kHz, bands 9–15: 0.955 0.952 0.944 0.926 0.882 0.792 0.628. At 44.1 kHz, bands 8–15: 0.956 0.955 0.951 0.942 0.920 0.870 0.768 0.588.
- [COMPUTED + HYPOTHESIS] **Numerics at high sample rates.** The textbook form `|H|² = Σb…/Σa…` written in cos ω and cos 2ω cancels catastrophically for low bands at high fs. At 192 kHz, for the 19.69 Hz band at +12 dB, the naive double-precision evaluation gives 12.294 dB at the centre instead of 12.000. In our first run it produced NaN for whole third-octave designs at 192 kHz. Use the exact closed form, which is cancellation-free:
  ```
  |H(e^{jω})|² = [ d² + G²β²·sin²ω ] / [ d² + β²·sin²ω ],   d = cos ω − cos ω_c = −2·sin((ω+ω_c)/2)·sin((ω−ω_c)/2)
  ```
  - It gives exactly G at ω_c.
  - It needs no per-update trigonometry: D_km = d² and S_k = sin²ω_k at the 2M−1 design points can be precomputed per fs.
  - Run band filters in double precision or as an SVF (section 4). At 192 kHz the 20 Hz third-octave band has ω_c ≈ 6.4e-4 rad and poles at radius ≈ 1 − 1.5e-4.
- [HYPOTHESIS] **Real-time recipe and cost.**
  - Per fs: compute B_m, the precomputed tables and `P0 = (B0ᵀB0)⁻¹B0ᵀ`, with B0 built at g_p.
  - On every slider change:
    1. Build t₁ (2M−1 values).
    2. `g0 = P0·t₁`.
    3. Build B₁ from g0 using the closed form, guarding |g| < 1e-3 dB to ±1e-3.
    4. Solve the M×M normal equations by Cholesky.
    5. Compute the coefficients.
  - Estimated cost: 31 bands ≈ 1.9 k magnitude evaluations (one division and one log10 each) plus a 31×31 Cholesky, i.e. tens of µs in C++. Octave is a few µs. This is cheap enough for control-rate updates on the audio thread, or for a background thread with an atomic coefficient swap.
  - The MATLAB timings in the papers (ACGE octave ≈ 1700 µs, SGE3 408 µs, ACGE3 6.0 ms) are interpreter-bound. They do not argue for a neural network in C++.
- [HYPOTHESIS] **ACGE band as a Simper SVF bell (exact mapping).**
  - The textbook band filter equals the RBJ peaking filter with A = √G and α = β·√G. The SVF bell equals RBJ (verified, section 4).
  - So each ACGE band can run as an SVF bell with `g = tan(ω_c/2)`, `k = 2β/sin(ω_c)`, `m0 = 1`, `m1 = k·(G − 1)`, `m2 = 0`.
  - This gives modulation-safe GEQ bands with the identical static response.
- [HYPOTHESIS, not legal advice] **Licences.**
  - Re-implement from the equations: equations are not copyrightable, and the Aalto companion code has no stated licence.
  - The MIT repository can be ported into AGPL-3.0 with attribution.
  - GPL-3.0 code (Two_stage_filter) can be combined with AGPL-3.0 under section 13 of both licences.
- [HYPOTHESIS, not legal advice] **US 7,676,048.**
  - Its claims (cascade bilinear peaks centred on neighbours' band edges, same α, leak-gain compensation by iterated linear approximation) resemble ACGE closely enough that counsel should review shipping an ACGE-type GEQ in the US before 2028-11-18.
  - Possible differentiators: ACGE's c-defined edge gain and non-uniform (rule-based) bandwidths, the LS fit on 2M−1 points, or a parallel/SVF realisation.
  - US 8,014,541 appears lapsed.

### Gaps
- The original IEEE SPL 2017 ACGE paper was not accessed. Parameters were taken from the DAFx-17 and TASLP-2019 restatements, which agree.
- No published parameter set was found for a 15-band ACGE, or for any ACGE/SGE at 48, 96 or 192 kHz. The values above are our computations and need listening checks and independent C++ unit tests.
- Rämö 2020 C, D and ΔΩ expressions were garbled in the HTML. Use Orfanidis 1997 (section 4) or the MIT repository.
- The SGE3 Nyquist-gain polynomials are fitted for 44.1 kHz only. Refitting for other rates was not done.
- The licence in the Aalto `readme.txt` files was not checked.
- Family and foreign counterparts and maintenance status of US 7,676,048 were not checked. No freedom-to-operate analysis was done.

---

## 2. Published accuracy, cost and failure modes: symmetric band filters (SGE3/SGEB), parallel GEQ (PGE), "The quest for the best graphic equalizer", neural and linear-phase variants; what breaks at ±12, ±15 and ±18 dB

### Takeaway
Every published accuracy figure is for ±12 dB command gains. Ranked by worst-case error:
- PGE ≈ 0.65 dB (third-octave, 2 biquads per band).
- Linear-phase IFIR octave 0.79 dB, but with ≈ 96 ms latency.
- SGE3 0.81 dB.
- ACGE (octave) ≈ 0.87–0.9 dB.
- ACGE3 0.97–0.98 dB.
- Neural variants add ≤ 0.1 dB.
- Bark SGEB 1.26 dB.

None of the papers tests ±15 or ±18 dB. Our computation shows the one-biquad-per-band designs fail there: about 2.1–2.4 dB error at ±15 dB, 4.1–4.5 dB at ±18 dB and 9–12 dB at ±24 dB. Re-tuning c, g_p or the iterations does not recover them: the best of a sweep (octave, 48 kHz, ±18 dB) is still 4.05 dB. The required band gains reach about 23 dB at ±12 and 35 dB at ±18. Practical consequence: offer "accurate" sliders at ±12 dB, or add a smooth pre-stage (two-stage design) or higher-order bands for larger ranges.

### Cited Findings
**Testing methodology and failure patterns (DAFx-17)**
- [PAPER, 2017] Hi-fi accuracy target: 1 dB at command points. Between bands, the gain at the geometric-mean point should be the average of the neighbouring commands in dB, within ±1 dB.
- [PAPER, 2017] When neighbours are equal, the response must stay within 1 dB at all frequencies between them.
- [PAPER, 2017] Octave EQs should be tested on all 2¹⁰ = 1024 "binary" ±12 dB settings. For 31 bands (2³¹ settings) exhaustive testing is not viable.
- [PAPER, 2017] Worst cases combine steep ±12 transitions with plateaus. The largest error sits on a plateau: ≈ 1 kHz in Oliver & Jot's design, ≈ 9 kHz in ACGE. "The largest errors were observed when all command gains were at the extreme values." — [DAFx-17](http://www.dafx17.eca.ed.ac.uk/papers/DAFx17_paper_94.pdf)
- [PAPER, 2017] "Demanding" 31-band test vector: t = [12 −12 12 12 −12 12 −12 −12 −12 12 −12 12 12 12 −12 12 −12 −12 12 12 12 −12 −12 12 12 −12 12 −12 −12 12 12] dB. — [DAFx-17](http://www.dafx17.eca.ed.ac.uk/papers/DAFx17_paper_94.pdf)

**ACGE3 vs the high-precision parallel GEQ (PGE)**
- [PAPER, 2017] Maximum error, PGE vs ACGE3: zigzag 0.65 vs 0.41 dB; hard case 0.66 vs 0.98 dB.
- [PAPER, 2017] Operations per sample (31 bands): PGE 248 additions + 248 multiplications = 496; ACGE3 124 + 155 = 279, about 44 % cheaper.
- [PAPER, 2017] Mean update time (MATLAB, 1000 random updates): PGE 24 ms, ACGE3 6.0 ms.
- [PAPER, 2017] PGE uses two biquads per band and needs high-resolution target interpolation plus phase-response estimation.
- [PAPER, 2017] The authors conclude ACGE3 is "currently the best graphic EQ design". The remaining challenge is accuracy without iterations. — [DAFx-17](http://www.dafx17.eca.ed.ac.uk/papers/DAFx17_paper_94.pdf)

**Symmetric and Bark designs (2020), 10 000 random settings, max error / mean max error**
- [PAPER, 2020] ACGE3 0.97/0.53 dB; NGEQ3 1.05/0.54 dB; SGE3 0.81/0.50 dB; NSGE3 0.86/0.50 dB.
- [PAPER, 2020] SGE3 worst case: 0.81 dB at 16 443 Hz, between 16 and 20 kHz (both +12 dB), after a steep slope from a low negative command.
- [PAPER, 2020] The ±12 dB zigzag gives ≈ 0.4 dB at 20 Hz. The authors call it "known to be difficult for GEQs".
- [PAPER, 2020] Bark results: SGEB 1.26/0.60 dB, NSGEB 1.32/0.61 dB. The worst case is at 157 Hz with neighbours at +12 dB; the low-frequency errors come from the wide Bark bands.
- [PAPER, 2020] Bark filter gains can exceed 30 dB for ±12 dB commands. The first neural network mispredicted these until it was retrained with 48 extreme settings.
- [PAPER, 2020] MATLAB timings (gain solve + coefficients): SGE3 408 + 126 µs; NSGE3 5.1 + 126 µs; SGEB 526 + 101 µs; NSGEB 4.4 + 101 µs.
- [PAPER, 2020] "No tests at ±18 dB or other larger ranges" were reported. — [Rämö et al. 2020](https://www.mdpi.com/2076-3417/10/4/1222/htm)

**Neural gain control**
- [PAPER, 2019] Octave NGEQ (10-20-10 network): gain solve ≈ 6.8 µs vs ≈ 1700 µs for the ACGE optimisation; 10 coefficient sets ≈ 24 µs; total 31 µs vs a 22.7 µs sample period. The extracted text shows "s"; µs is inferred from the sample-period comparison.
- [PAPER, 2019] The network adds < 0.1 dB to ACGE's error. Validation errors vs user gains stay within ±0.7 dB. — [Välimäki & Rämö 2019](https://acris.aalto.fi/ws/portalfiles/portal/40860405/V_lim_ki_Neurally_Controlle_Graphic_Equalizer.08809819_1.pdf)
- [PAPER, 2019, via search snippet] Neural third-octave GEQ (DAFx-19): hidden layers of 62 and 31 units, max error 1.2 dB, gain computation "over 350 times faster". — [Aalto DAFx-19 page](http://research.spa.aalto.fi/publications/papers/dafx19-ngeq/)

**Linear-phase GEQ**
- [PAPER, 2022] Linear-phase octave GEQ (IFIR, half-band prototype, 48 kHz).
  - Kaiser design (N = 18): max error 0.79 dB on the 1024 binary cases, 64 multiplications + 108 additions per sample, latency 4599 samples = **95.8 ms**.
  - Blackman design (L = 57): 0.05 dB, but 541 operations and 13 797 samples (287 ms) of latency.
  - The FFT version adds a 16 384-sample frame delay.
  - 88.2/96 kHz would need a higher prototype order.
  - The state-of-the-art IIR octave GEQ uses about 50 multiplications per sample. — [Bruschi, Välimäki, Liski & Cecchi, JAES 70(6), 2022](https://acris.aalto.fi/ws/portalfiles/portal/89040683/Bruschi2022_Linear_phase_GEQ.pdf)

**Context**
- [PAPER, 2016] GEQ gains are usually ±12 dB, "approximately 0.25 < G < 4". Up to about 30 controls per channel is common. — [Välimäki & Reiss, Appl. Sci. 6(5):129, 2016](https://acris.aalto.fi/ws/portalfiles/portal/9936551/applsci_06_00129.pdf)
- [VENDOR DOC] Hardware 15-band 2/3-octave GEQs commonly offer ±15 dB:
  - Ashly GQX-1502: ±15 dB, centres within 3 %. — [Ashly spec sheet](https://www.fullcompass.com/common/files/17236-AshlyGQX1502SpecSheet.pdf)
  - dbx 1215: switchable ±6/±15 dB, via search snippet. — [zZounds listing](https://www.zzounds.com/item--DBX1215)
- [PAPER, 2024, via search snippet] The two-stage attenuation filter for reverberation (Välimäki, Prawda & Schlecht, IEEE SPL 31:391–395) uses a low-order pre-filter for the overall shape and the DC/Nyquist decay, followed by a third-octave GEQ that fine-tunes the residual.
  - A 2025 DAFx paper describes it as a shelving filter plus a 31-band GEQ, and notes that a reduced 12-band version is cheaper but "can compromise accuracy".
  — [FAU record](https://cris.fau.de/publications/320208579); [arXiv 2511.20380](https://arxiv.org/html/2511.20380v1); code [GPL-3.0](https://github.com/KPrawda/Two_stage_filter)

### Inferences
- [COMPUTED] **Slider range vs error** (octave, 48 kHz; c = 0.30, g_p = 17 dB, rule bandwidths; 1024 binary settings scaled to the range; 2/3- and 1/3-octave on random subsets):

  | Range | Octave max error | 2/3-octave | 1/3-octave | Largest octave filter gain |
  |---|---|---|---|---|
  | ±12 dB | 0.89 dB | 1.12 dB | 1.19 dB | 23.0 dB |
  | ±15 dB | 2.15 dB | 2.39 dB | 2.42 dB | 28.9 dB |
  | ±18 dB | 4.12 dB | 4.33 dB | 4.51 dB | 35.3 dB |
  | ±24 dB | 8.92 dB | 8.96 dB | 11.56 dB | 48.2 dB |

  - Two iterations, or scaling g_p with the range, changes the error by < 0.2 dB.
  - A full sweep at ±18 dB (c = 0.20–0.45, g_p = 17/26 dB, 1 or 3 iterations) gives at best **4.05 dB**, at c = 0.30.
  - Even simple settings fail at ±18 dB:
    - Flat all +18 dB: 1.76 dB (0.79 dB at +12, 1.21 dB at +15).
    - ±18 dB zigzag: 1.56 dB (0.57 dB at ±12, 1.07 dB at ±15).
  - Interpretation [HYPOTHESIS]: a second-order band with c ≈ 0.3–0.4 leakage cannot produce the inter-band slopes needed for ±18 dB alternations (36 dB across one octave). The failure is structural, not a tuning issue.
- [HYPOTHESIS] **Options for ZYGOTE.**
  1. Limit the "accurate" GEQ to ±12 dB (industry and academic norm).
  2. For ±15/±18 dB, split the target into a smooth low-order part (tilt or shelves fitted to the slider trend) plus a residual kept inside ±12 dB for the GEQ, as in the two-stage idea.
  3. Use higher-order band filters (Holters & Zölzer 2006; Rämö & Välimäki 2014; not reviewed here).

  In every case, draw the evaluated response, not the slider polyline (section 6).
- [HYPOTHESIS] **Test protocol to adopt (pass at ≤ 1 dB):**
  - Octave: all 1024 binary settings.
  - 15-band: all 32 768 binary settings plus ≥ 5000 random integer settings.
  - 31-band: all ±12, both zigzags, the DAFx-17 hard vector, and ≥ 10 000 random settings (half binary, half integer).
  - Error: |H(f_c) − t| at the centres, plus ≥ 16 log-spaced points between equal neighbours. Octave only: also the geometric midpoints against the average dB.
  - Static assertions:
    - All sliders at 0 dB gives exactly flat (G = 1 makes the numerator equal the denominator).
    - Poles lie inside the stability triangle `|a1| < 1 + a2, |a2| < 1`.
    - Zeros are minimum phase: `b0 > |b2|`, `b0 + b2 > |b1|` (Vicanek 2016, eq. 28).
- [HYPOTHESIS] Random integer settings with a near-zero command between two large commands can beat the binary worst case. We saw 1.05–1.08 dB for octave and 1.13–1.18 dB for 2/3-octave under the strict criterion. Include such cases in regression tests.
- [HYPOTHESIS] For an FDN in-loop attenuation filter the 1 dB GEQ criterion is far too loose (a 5 % T60 error is audible). That use needs the two-stage design with per-sample-delay dB targets. It is a different spec from the user-facing wet GEQ.

### Gaps
- The original PGE paper (Rämö, Välimäki & Bank, IEEE/ACM TASLP 22(12), 2014) was not accessed. Its figures here come via DAFx-17.
- Oliver & Jot (AES 139, 2015), Holters & Zölzer (DAFx 2006) and Rämö & Välimäki (SPL 2014, high-order GEQ) were not reviewed.
- dafx.de timed out repeatedly, so the DAFx-19 neural GEQ paper and the 2014/2026 time-varying-filter papers could not be read.
- No published listening test quantifies how audible a 1–4 dB GEQ error is at ±18 dB. The 1 dB criterion is a convention backed by the papers' citations of listening experiments, which were not read here.

---

## 3. ISO 266 / IEC 61260 centre frequencies for 10-, 15- and 31-band GEQs, and the 15-band convention

### Takeaway
- **31-band (1/3 octave):** nominal 20, 25, 31.5, 40, 50, 63, 80, 100, 125, 160, 200, 250, 315, 400, 500, 630, 800, 1k, 1.25k, 1.6k, 2k, 2.5k, 3.15k, 4k, 5k, 6.3k, 8k, 10k, 12.5k, 16k, 20k Hz.
- **10-band (octave):** 31.5 Hz … 16 kHz.
- **15-band (2/3 octave):** by industry convention, every second third-octave value: 25, 40, 63, 100, 160, 250, 400, 630, 1k, 1.6k, 2.5k, 4k, 6.3k, 10k, 16k Hz.

Design with exact values and label with nominal ones. Use exact base-2 values (1000·2^{n/3}) to reuse the published parameters directly. Base-10 IEC values differ by up to about 1 % (20 158.7 vs 19 953 Hz at the top).

### Cited Findings
- [STANDARD via secondary] Third-octave nominal vs exact base-2 vs base-10 centres, for example:
  - nominal 20 → 19.686 (base 2) / 19.953 (base 10)
  - 31.5 → 31.250 / 31.623
  - 1.25k → 1259.921 / 1258.9
  - 10k → 10 079.368 / 10 000
  - 20k → 20 158.737 / 19 953
- [STANDARD via secondary] Base-2 centres are f = 1000·2^{n/3}; base-10 centres are 10^{0.1n}. Third-octave edges are f_c·10^{±1/20} (base 10) or f_c·2^{±1/6} (base 2).
- [STANDARD via secondary] Octave nominal 31.5 … 16k correspond to exact 31.25 … 16 000 Hz.
  — [Wikipedia, "Octave band"](https://en.wikipedia.org/wiki/Octave_band)
- [STANDARD via secondary, via search snippet] IEC 61260-1:2014 exact mid-band frequencies, with octave ratio G = 10^{3/10} and f_r = 1000 Hz:
  - `f_m = f_r·G^{x/b}` for odd b.
  - `f_m = f_r·G^{(2x+1)/(2b)}` for even b.
  - The 2014 edition is base-10 only. ANSI/ASA S1.11-2014 Part 1 is an identical adoption.
  — [IEC webstore](https://webstore.iec.ch/publication/5063); [ANSI preview](https://webstore.ansi.org/preview-pages/ASA/preview_ANSI+ASA+S1.11-2014+Part+1+IEC+61260-1-2014+(R2019).pdf)
- [PAPER] Third-octave GEQ designs cite ISO 266 (1975 edition) for centre frequencies. — [Välimäki & Reiss 2016](https://acris.aalto.fi/ws/portalfiles/portal/9936551/applsci_06_00129.pdf)
- [PAPER] The published GEQ designs use exact base-2 centres: octave 31.25 … 16 000 Hz; third-octave 19.69 … 20 160 Hz (Table 1). — [DAFx-17](http://www.dafx17.eca.ed.ac.uk/papers/DAFx17_paper_94.pdf)
- [VENDOR DOC] 15-band convention:
  - Behringer FBQ1502HD: "25 Hz to 16 kHz in 15 2/3-octave bands (ISO frequencies)". — [Full Compass](https://www.fullcompass.com/prod/505728-behringer-fbq1502hd-dual-channel-15-band-graphic-eq)
  - Ashly GQX-1502: "15 bands … standard ISO frequencies at intervals of 2/3 octave". — [spec sheet](https://www.fullcompass.com/common/files/17236-AshlyGQX1502SpecSheet.pdf)
  - dbx 1215 panel labels: 25, 40, 63, 100, 160, 250, 400, 630, 1k, 1.6k, 2.5k, 4k, 6.3k, 10k, 16k. — [manual via ManualsLib](https://www.manualslib.com/manual/36027/Dbx-1215.html?page=2)
  - The dbx 3215 sheet says "20 Hz to 20 kHz" in one place but lists 25 Hz–16 kHz in its table. — [dbx 3215 info](https://www.fullcompass.com/common/files/1686-DBX3215ProductInformation.pdf)
- [PAPER, 2020] Bark 24-band centres (optional layout): 50, 150, 250, 350, 450, 570, 700, 840, 1000, 1170, 1370, 1600, 1850, 2150, 2500, 2900, 3400, 4000, 4800, 5800, 7000, 8500, 10 500, 13 500 Hz. — [Rämö et al. 2020](https://www.mdpi.com/2076-3417/10/4/1222/htm)

### Inferences
- [HYPOTHESIS] The 15-band nominal set is the R5 preferred-number series (1, 1.6, 2.5, 4, 6.3 × 10^k). The exact design centres are 1000·2^{2k/3}, k = −8…6: 24.80, 39.37, 62.50, 99.21, 157.49, 250.0, 396.85, 629.96, 1000, 1587.4, 2519.8, 4000, 6349.6, 10 079.4, 16 000 Hz.
- [HYPOTHESIS] At 44.1 kHz the 20 kHz third-octave band (exact 20 158.7 Hz) sits at 0.914·f_Nyq. Keep it, because the published designs include it, but compute its bandwidth with the rule.

### Gaps
- The ISO 266:1997 text (paywalled) was not read. Whether ISO 266 itself defines a 2/3-octave list was not verified; the 15-band set is documented here only as vendor convention.
- The IEC 61260-1 clause text was not read. The formula comes via NI documentation and a search snippet.

---

## 4. Parametric band formulas and design-method comparison (RBJ, Orfanidis, Vicanek, Simper SVF): bell (constant vs proportional Q), shelves (slope), low/high cut with resonance and 12/24+ dB/oct cascades, notch, band pass, tilt

### Takeaway
- Use RBJ formulas, or the transfer-function-identical Simper SVF, as the baseline for all band types. We verified SVF = RBJ to 1e-11 dB for bell, both shelves, notch and band pass.
- Bilinear "cramping" near Nyquist is large at 44.1/48 kHz. A +12 dB, Q = 1 bell at 10 kHz deviates by 3.3–3.8 dB from its analog prototype, and an RBJ high-pass at 15 kHz attenuates 5 kHz by 27 dB instead of 19 dB.
- Orfanidis' prescribed-Nyquist design fixes bells only while f_0 < (1 − 1/(2Q))·f_Nyq.
- Vicanek's matched biquads fix bells and cuts across the band, but need double precision. Matched bells stay within 0.84 dB of analog at 44.1 kHz, 0.53 dB at 48 kHz and 0.02 dB at 96 kHz for f0 up to 18 kHz, Q up to 4 and ±15 dB.
- Cut slopes are cascades of Butterworth sections with Q_k = 1/(2·sin((2k−1)π/(2N))).
- A first-order tilt gives exact ±T/2 at DC and Nyquist but a gentle slope (≤ 2 dB/oct for T = 6 dB). Shelf-pair tilts give flat shelves.

### Cited Findings
**RBJ cookbook** — [PAPER/STANDARD-like, W3C Working Group Note 08 June 2021] — [Audio EQ Cookbook](https://www.w3.org/TR/2021/NOTE-audio-eq-cookbook-20210608/)
- Editor Raymond Toy, "adapted from Audio-EQ-Cookbook.txt by Robert Bristow-Johnson, with permission". © W3C (permissive document licence). Produced under the 15 Sept 2020 W3C Patent Policy; the group does not expect it to become a Recommendation.
- Intermediate variables:
  ```
  A  = 10^(dBgain/40)              (peaking and shelves only)
  ω0 = 2π f0/Fs
  α  = sin ω0/(2Q)
     = sin ω0 · sinh( (ln 2/2)·BW·ω0/sin ω0 )        (BW in octaves; includes bilinear warping)
     = (sin ω0/2)·sqrt( (A + 1/A)(1/S − 1) + 2 )     (shelf slope S)
  ```
- Coefficients (normalise by a0):
  ```
  LPF:   b = [(1−cos ω0)/2, 1−cos ω0, (1−cos ω0)/2]           a = [1+α, −2cos ω0, 1−α]
  HPF:   b = [(1+cos ω0)/2, −(1+cos ω0), (1+cos ω0)/2]        a = same
  BPF (skirt gain, peak = Q): b = [sin ω0/2, 0, −sin ω0/2]     a = same
  BPF (0 dB peak):            b = [α, 0, −α]                   a = same
  notch: b = [1, −2cos ω0, 1]                                  a = same
  APF:   b = [1−α, −2cos ω0, 1+α]                              a = same
  peak:  b = [1+αA, −2cos ω0, 1−αA]                            a = [1+α/A, −2cos ω0, 1−α/A]
  lowShelf:  b0 = A[(A+1) − (A−1)cos ω0 + 2√A α]   b1 = 2A[(A−1) − (A+1)cos ω0]   b2 = A[(A+1) − (A−1)cos ω0 − 2√A α]
             a0 =  (A+1) + (A−1)cos ω0 + 2√A α     a1 = −2[(A−1) + (A+1)cos ω0]   a2 =  (A+1) + (A−1)cos ω0 − 2√A α
  highShelf: b0 = A[(A+1) + (A−1)cos ω0 + 2√A α]   b1 = −2A[(A−1) + (A+1)cos ω0]  b2 = A[(A+1) + (A−1)cos ω0 − 2√A α]
             a0 =  (A+1) − (A−1)cos ω0 + 2√A α     a1 = 2[(A−1) − (A+1)cos ω0]    a2 =  (A+1) − (A−1)cos ω0 − 2√A α
  ```
- Analog prototypes:
  ```
  peak:      (s² + s·A/Q + 1)/(s² + s/(AQ) + 1)
  notch:     (s² + 1)/(s² + s/Q + 1)
  BPF 0 dB:  (s/Q)/(s² + s/Q + 1)
  lowShelf:  A·(s² + (√A/Q)s + A)/(A s² + (√A/Q)s + 1)
  highShelf: A·(A s² + (√A/Q)s + 1)/(s² + (√A/Q)s + A)
  ```
- Meaning of the parameters:
  - For peakingEQ, BW is measured between the midpoint (dBgain/2) frequencies; for BPF and notch, between the −3 dB points.
  - "A·Q, not Q, is the classic EE Q".
  - The definition makes an N dB boost followed by an N dB cut, with equal Q and f0, exactly flat.
  - S = 1 is the steepest slope that stays monotonic; slope in dB/oct is proportional to S.
- [COMPUTED] The shelf coefficients above equal the bilinear transform (prewarped at f0) of the cookbook's analog prototypes to ≤ 9e-16. DC/f0/Nyquist gains for the low shelf are exactly g, g/2 and 0 dB; mirrored for the high shelf.

**Constant-Q vs proportional-Q**
- [HYPOTHESIS, derivation] For the RBJ peaking prototype, the midpoint-dB frequencies satisfy |1 − Ω²| = Ω/Q. So their spacing is exactly ω0/Q at every gain: bandwidth defined at half the dB gain is gain-independent ("constant-Q" in this sense), and boost and cut are mirror images.
- [PAPER] Graphic EQs whose Q is nearly constant per band are "constant Q graphic equalizers", first described by Bohn (Rane, 1986). — [Välimäki & Reiss 2016](https://acris.aalto.fi/ws/portalfiles/portal/9936551/applsci_06_00129.pdf)
- [HYPOTHESIS] Proportional-Q (bandwidth narrowing as |gain| grows, as on many analog consoles) can be emulated by making Q a function of gain before computing α. No published mapping was found in this session.

**Orfanidis 1997, prescribed Nyquist gain** — [PAPER, 1997; equations as summarised by Vicanek 2016 eqs. 13–16 and implemented by us]
- Inputs: ω0, Δω (digital bandwidth), G0 (DC gain), G1 (Nyquist gain), G (peak gain), G_B (bandwidth gain). With F = |G² − G_B²|, G00 = |G² − G0²|, F00 = |G_B² − G0²|, G01 = |G² − G0G1|, G11 = |G² − G1²|, F01 = |G_B² − G0G1| and F11 = |G_B² − G1²|:
  ```
  W² = sqrt(G11/G00)·tan²(ω0/2)
  ΔW = (1 + sqrt(F00/F11)·W²)·tan(Δω/2)
  C  = F11·ΔW² − 2W²·(F01 − sqrt(F00·F11))
  D  = 2W²·(G01 − sqrt(G00·G11))
  A  = sqrt((C + D)/F)
  B  = sqrt((G²·C + G_B²·D)/F)
  b  = [G1 + G0W² + B, −2(G1 − G0W²), G1 + G0W² − B]/(1 + W² + A)
  a  = [1, −2(1 − W²)/(1 + W² + A), (1 + W² − A)/(1 + W² + A)]
  ```
- Analog-matched Nyquist gain:
  ```
  G1² = [G0²(ω0² − π²)² + G²·F00·π²Δω²/F] / [(ω0² − π²)² + F00·π²Δω²/F]
  ```
- To match RBJ's prototype, use G0 = 1, Δω = ω0/Q, G_B = √G (Vicanek eq. 18).
- Validity requires G0 < G1 < G_B < G (boost) or the reverse (cut), "in practical terms" f0 < (1 − 1/(2Q))·f_Nyq. — [Vicanek, "Matched Second Order Digital Filters", 14 Feb 2016](https://www.vicanek.de/articles/BiquadFits.pdf)

**Vicanek 2016, matched biquads** — [PAPER/technical note, 2016] — [Vicanek PDF](https://www.vicanek.de/articles/BiquadFits.pdf)
- Poles by impulse invariance. With q = 1/(2Q_pole) and ω0 = 2π f0/fs:
  ```
  a1 = −2e^{−qω0}·cos(sqrt(1−q²)·ω0)    if q ≤ 1
  a1 = −2e^{−qω0}·cosh(sqrt(q²−1)·ω0)   if q > 1
  a2 = e^{−2qω0}
  ```
  - For the peaking EQ, the prototype denominator is s² + s·ω0/(√G·Q) + ω0², so Q_pole = Q·√G. This is our reading of eq. 42. Using the user's Q directly gave a constant ≈ 3.5 dB error in our first test. With Q·√G the peak gain is exact and the error drops to ≤ 0.84 dB [COMPUTED], which confirms the reading.
- Magnitude form (eqs. 25–27), favourable for numerics:
  ```
  |H|² = (B0φ0 + B1φ1 + B2φ2)/(A0φ0 + A1φ1 + A2φ2)
  φ1 = sin²(ω/2), φ0 = 1 − φ1, φ2 = 4φ0φ1
  A0 = (1+a1+a2)², A1 = (1−a1+a2)², A2 = −4a2
  B0 = (b0+b1+b2)², B1 = (b0−b1+b2)², B2 = −4b0b2
  ```
- Minimum-phase numerator from B0, B1, B2 (eqs. 28–29):
  ```
  W  = ½(√B0 + √B1)
  b0 = ½(W + sqrt(W² + B2))
  b1 = ½(√B0 − √B1)
  b2 = −B2/(4b0)
  ```
  The minimum-phase condition is b0 > |b2| and b0 + b2 > |b1|.
- Matched lowpass (b2 = 0, unity at DC, |H(ω0)| = Q):
  ```
  B0 = A0
  R1 = (A0φ0 + A1φ1 + A2φ2)·Q²   (φ at ω0)
  B1 = (R1 − B0φ0)/φ1
  b0 = ½(√B0 + √B1),  b1 = √B0 − b0
  ```
- Matched highpass (double zero at DC):
  ```
  b0 = Q·sqrt(A0φ0 + A1φ1 + A2φ2)/(4φ1),  b1 = −2b0,  b2 = b0
  ```
- Matched bandpass (unity peak at ω0):
  ```
  R1 = A0φ0 + A1φ1 + A2φ2
  R2 = −A0 + A1 + 4(φ0 − φ1)A2
  B2 = (R1 − R2φ1)/(4φ1²)
  B1 = R2 + 4(φ1 − φ0)B2
  b1 = −½√B1,  b0 = ½(sqrt(B2 + b1²) − b1),  b2 = −b0 − b1
  ```
- Matched peaking EQ (unity at DC, |H(ω0)| = G, extremum at ω0):
  ```
  B0 = A0
  R1 = (A0φ0 + A1φ1 + A2φ2)·G²
  R2 = (−A0 + A1 + 4(φ0 − φ1)A2)·G²
  B2 = (R1 − R2φ1 − B0)/(4φ1²)
  B1 = R2 + B0 + 4(φ1 − φ0)B2
  ```
  then the eq. 29 solution.
- "Even simpler fits" (DC + Nyquist matching), with f0 = ω0/π:
  ```
  LP: r0 = 1 + a1 + a2
      r1 = (1 − a1 + a2)·f0²/sqrt((1 − f0²)² + f0²/Q²)
      b0 = (r0 + r1)/2,  b1 = r0 − b0
  HP: b0 = r1/4,  b1 = −2b0,  b2 = b0,  with r1 = (1 − a1 + a2)/sqrt((1 − f0²)² + f0²/Q²)
  BP: r0 = (1 + a1 + a2)/(π f0 Q)
      r1 = (1 − a1 + a2)(f0/Q)/sqrt((1 − f0²)² + f0²/Q²)
      b1 = −r1/2,  b0 = (r0 − b1)/2,  b2 = −b0 − b1
  ```
  The square roots and π are lost in the PDF text extraction and were restored from the structure; verify against the PDF.
- Stated properties:
  - Closed forms "so the filter characteristic may be modulated with near sample rate updating".
  - The second square root in the matched LP and the HP b0 "requires double precision".
  - The result has no "notorious cramping near the Nyquist frequency".
- No licence statement appears in the extracted text.

**Simper/Cytomic linear-trapezoidal SVF** — [PAPER/technical note] Andrew Simper, Cytomic, 2013; last updated 23 Nov 2013; typo corrected 3 Aug 2016; allpass added 20 Nov 2016 — [SvfLinearTrapOptimised2.pdf](https://cytomic.com/files/dsp/SvfLinearTrapOptimised2.pdf)
- Equations as widely reproduced; the PDF typesets them as Mathematica graphics, so they could not be text-extracted.
  ```
  g = tan(π f0/fs);  k = 1/Q;  a1 = 1/(1 + g(g + k));  a2 = g·a1;  a3 = g·a2
  per sample:  v3 = v0 − ic2eq;  v1 = a1·ic1eq + a2·v3;  v2 = ic2eq + a2·ic1eq + a3·v3
               ic1eq = 2v1 − ic1eq;  ic2eq = 2v2 − ic2eq;  y = m0·v0 + m1·v1 + m2·v2
  (m0,m1,m2):  low (0,0,1)   band (0,1,0)   high (1,−k,−1)   notch (1,−k,0)   peak (1,−k,−2)   all (1,−2k,0)
  bell:      A = 10^(dB/40), k = 1/(Q·A),                          (1, k(A²−1), 0)
  lowShelf:  A = 10^(dB/40), g = tan(π f0/fs)/√A, k = 1/Q,         (1, k(A−1), A²−1)
  highShelf: A = 10^(dB/40), g = tan(π f0/fs)·√A, k = 1/Q,         (A², k(1−A)A, 1−A²)
  band pass, 0 dB peak:                                             (0, k, 0)
  ```
- The document states that with interpolated cutoff, Q and mix, "the resultant filter will remain stable and smooth even with audio rate modulation". Aliasing can still occur if the modulation sidebands exceed Nyquist.
- [COMPUTED] Impulse-response FFT vs RBJ at 48 kHz (f0 = 100/2500/15 000 Hz, Q = 0.7/2/0.9, ±6–12 dB): max deviation 8e-15 to 1.3e-10 dB for bell, low shelf, high shelf, notch and 0 dB band pass. The SVF and RBJ static responses are identical. The low, band, high, peak and all mixes were not separately tested.

**Accuracy near Nyquist** — [COMPUTED] max |dB error| vs the analog prototype over 20 Hz…min(20 kHz, 0.999·f_Nyq)
- Bell, RBJ vs Orfanidis (analog-matched G1):
  - 44.1 kHz:
    - f0 = 1 kHz, Q = 1, +12 dB: RBJ 0.05, Orfanidis 0.02 dB.
    - 5 kHz: 1.11 vs 0.26 dB.
    - 10 kHz: 3.82 vs 0.75 dB.
    - 10 kHz, Q = 2, −12 dB: 2.49 vs 0.37 dB.
    - Outside Orfanidis' validity limit, Orfanidis breaks down: 15 kHz, Q = 0.7, +12 dB: RBJ 7.91 vs Orfanidis 10.78 dB. 16 kHz, Q = 1, +6 dB: 4.23 vs 2.85 dB. 18 kHz, Q = 1.5, +12 dB: 8.39 vs 3.98 dB.
  - 48 kHz: 10 kHz, Q = 1, +12 dB: 3.30 vs 0.61 dB. 15 kHz, Q = 0.7, +12 dB: 5.89 vs 7.87 dB.
  - 96 kHz: RBJ ≤ 0.99 dB and Orfanidis ≤ 0.56 dB for every case up to 18 kHz.
- Bell, Vicanek matched with corrected poles (Q_pole = Q·√G), vs RBJ. Peak gain is exact (±0.00 dB) and the zeros are minimum phase in every case.
  - 44.1 kHz:
    - 1 kHz: 0.02 vs RBJ 0.05 dB.
    - 5 kHz: 0.34 vs 1.11 dB.
    - 10 kHz, Q = 1: 0.84 vs 3.82 dB.
    - 10 kHz, Q = 2, −12 dB: 0.56 vs 2.49 dB.
    - 15 kHz, Q = 0.7: 0.65 vs 7.91 dB.
    - 16 kHz, Q = 1, +6 dB: 0.38 vs 4.23 dB.
    - 18 kHz, Q = 1.5: 0.60 vs 8.39 dB.
    - 12 kHz, Q = 4, +15 dB: 0.34 vs 3.68 dB.
  - 48 kHz: ≤ 0.53 dB (RBJ up to 6.17 dB).
  - 96 kHz: ≤ 0.02 dB (RBJ up to 0.99 dB).
  - Vicanek's residual error sits at the top of the band (≈ 20 kHz). RBJ's sits around and above f0.
- Orfanidis validity limit f0 < (1 − 1/(2Q))·f_Nyq: at 44.1 kHz, Q = 0.7 → 6300 Hz, Q = 1 → 11 025 Hz, Q = 2 → 16 538 Hz, Q = 4 → 19 294 Hz. Values at 48 kHz are 8.8 % higher.
- Cuts, RBJ vs analog in the passband and transition (region where the analog response is above −6 dB):
  - LPF Q = 0.7071 at 44.1 kHz:
    - f_c = 10 kHz: 2.50 dB; at 20 kHz analog −12.3 vs RBJ −35.8 dB.
    - f_c = 15 kHz: 14.46 dB; at 20 kHz analog −6.2 vs RBJ −22.9 dB.
  - LPF Q = 3 at f_c = 15 kHz: the analog +1.0 dB at 20 kHz becomes −22.3 dB. The resonant peak value itself is preserved (9.66 dB), but warped in frequency.
  - At 48 kHz the same cases give 1.94, 8.68 and 15.42 dB.
  - HPF Q = 0.7071 at f_c = 15 kHz: 3.90 dB (44.1k) and 2.92 dB (48k). 5 kHz is attenuated −27.6/−25.8 dB vs −19.1 dB analog.
  - HPF Q = 3 at f_c = 10 kHz: 3.15 / 2.60 dB.
- Cuts, RBJ vs Vicanek matched over 20 Hz–20 kHz where the analog response is above −60 dB (first run):
  - HPF Q = 0.7071: 44.1 kHz, f0 = 10 kHz: 3.34 vs 0.09 dB. f0 = 15 kHz: 9.25 vs 0.31 dB.
  - LPF: RBJ errors of 10–26 dB come from the forced zero at Nyquist; Vicanek's error is 0.6–1.7 dB.

**Cut slopes (Butterworth cascades)** — [HYPOTHESIS, standard derivation; COMPUTED]
- Section Q values, Q_k = 1/(2·sin((2k−1)π/(2N))), k = 1…⌊N/2⌋:
  ```
  12 dB/oct (N = 2): 0.707107
  18 dB/oct (N = 3): 1.000000 + first-order section
  24 dB/oct (N = 4): 0.541196, 1.306563
  30 dB/oct (N = 5): 0.618034, 1.618034 + first-order section
  36 dB/oct (N = 6): 0.517638, 0.707107, 1.931852
  48 dB/oct (N = 8): 0.509796, 0.601345, 0.899976, 2.562915
  ```
  - Our first script used the cos form, which is valid only for even N. It printed 0.57735 for N = 3, which is wrong; the sin form above is correct for all N.
- With each section bilinear-prewarped at f_c, the 4th- and 8th-order cascades measure exactly −3.010 dB at f_c even at 15 kHz / 48 kHz.
- A Linkwitz–Riley 24 dB/oct filter (2 × Q 0.7071) is −6.021 dB at f_c.

**Tilt** — [HYPOTHESIS, derivation; COMPUTED]
- First-order tilt: `H(s) = (A·s + ω0)/(s + A·ω0)` with A = 10^{T/40}. It gives −T/2 dB at DC, +T/2 dB at HF and exactly 0 dB at the pivot, and is minimum phase.
- Bilinear with prewarp Ω0 = tan(π f0/fs):
  ```
  b0 = (A + Ω0)/(1 + AΩ0),  b1 = (Ω0 − A)/(1 + AΩ0),  a1 = (AΩ0 − 1)/(1 + AΩ0)
  ```
  The gains at DC, pivot and Nyquist are exact at every fs.
- Measured examples:
  - Pivot 1 kHz, T = +6 dB: −3.00 (20 Hz), −2.62 (250 Hz), −1.76 (500 Hz), 0 (1 kHz), +1.76 (2 kHz), +2.64 (4 kHz), +3.00 (20 kHz). Max slope 2.0 dB/oct.
  - T = ±12 dB: max slope 3.6 dB/oct.
- Shelf-pair tilt (RBJ low shelf −T/2 plus high shelf +T/2, S = 1, same f0), T = +6 dB at 1 kHz: −2.98 (250 Hz), −2.64 (500 Hz), +2.65 (2 kHz), +2.98 (4 kHz). Flatter extremes, steeper transition.
- [PAPER, 2020] Constant-slope "spectral tilt" over a range uses the Schultz–Hahn–Spors shelving-filter cascade with adjustable transition slope and bandwidth (AES 148, 2020). Two of level, slope and bandwidth are set by the user (gain = bandwidth × slope). Accuracy depends on biquads per octave; too few give ripple. A pyfar implementation exists; its licence was not checked here. — [Chalmers record](https://research.chalmers.se/en/publication/?id=519520); [pyfar source](https://pyfar.readthedocs.io/en/latest/_modules/pyfar/dsp/filter/audiofilter.html)

### Inferences
- [HYPOTHESIS] **Recommended per-type implementation** for the 8+-band parametric EQ (zero latency, all rates):
  - All bands run as Simper SVFs (bell, shelves, notch, band pass, LP/HP sections). The static response equals RBJ, the topology is modulation-safe, and the cost is about 9 multiplications + 8 additions per sample (bell 7 + 7) vs 5 + 4 for a direct-form biquad. Coefficient updates need one tan and one division.
  - For "analog-like" response above about fs/8 at 44.1/48 kHz, switch the high bands to Vicanek-matched biquads in direct form 1, or apply matched coefficients via an SVF mapping (not derived here). Compute them in double precision.
  - Orfanidis is a good static alternative only inside its validity limit. Fall back to RBJ or Vicanek outside it.
  - At 96/192 kHz plain RBJ/SVF is within about 1 dB of analog up to 20 kHz, so the matched designs matter mainly at 44.1/48 kHz.
- [HYPOTHESIS] **Bell vocabulary.**
  - Expose Q as RBJ's Q (midpoint-dB bandwidth; boost and cut symmetric).
  - Optionally add a "proportional Q" toggle that maps Q_eff = Q·f(|g|), monotone, with f(0) = 1.
  - Use BW in octaves via the cookbook sinh formula when needed.
- [HYPOTHESIS] **Shelves.** Expose slope S (S = 1 is steepest monotonic) or Q. For S > 1 or Q > 0.707 expect overshoot or undershoot, which is the "resonant shelf" style. A 6 dB/oct first-order shelf variant is useful for gentle reverb tone shaping.
- [HYPOTHESIS] **Cut filters with resonance.**
  - 12 dB/oct: one section with Q = user resonance (default 0.7071).
  - 24/36/48 dB/oct: Butterworth cascade, applying the resonance only to the highest-Q section, `Q_top' = Q_top·(Q_user/0.7071)`, so the skirt slope and the −3 dB point stay close to nominal and a peak appears near f_c.
  - Alternatively offer Linkwitz–Riley (−6 dB at f_c) for crossover-like behaviour.
  - No published or vendor rule for "resonance on steep cuts" was found.
- [HYPOTHESIS] **Notch vs band pass.**
  - "Notch" is the RBJ/SVF notch (infinite depth, BW at −3 dB). For a finite-depth notch use a bell with large negative gain and high Q.
  - "Band pass" is the 0 dB-peak form (unity at f0), better for soloing a band than the skirt-gain form.
- [HYPOTHESIS] **Tilt.**
  - Offer a first-order tilt (gentle "tone" control, exact at the ends).
  - Optionally offer a shelf-pair tilt with S = 1 (more "mastering-style").
  - A constant dB/oct tilt over the audio band needs a shelf cascade (Schultz et al.), at roughly 1 biquad per octave of transition.

### Gaps
- Orfanidis' 1997 JAES paper itself was not read. Its equations are taken from Vicanek's summary and validated numerically: at 1 kHz the analog error is 0.02 dB.
- Formula extraction from the Vicanek and Cytomic PDFs lost Greek letters and square roots. The forms above were reconstructed from document structure and validated numerically where marked [COMPUTED]. The Vicanek bandpass, the simple fits and the SVF low/band/high/peak/all mixes were not numerically validated.
- No source was found for vendor "resonance" behaviour on steep cuts, or for a standard proportional-Q curve.
- Licence statements of the Vicanek and Cytomic notes were not visible. Patents on matched or analog-matched biquads (for example Massberg 2011) were not searched.

---

## 5. Stereo modes for EQ: linked, independent L/R, Mid/Side; mono compatibility; per-band stereo placement in commercial EQs

### Takeaway
There are three modes:
- **Linked:** one parameter set applied to L and R.
- **Independent L/R:** two parameter sets.
- **Mid/Side:** M = (L+R)/2, S = (L−R)/2, decoded as L = M+S and R = M−S.

The mono sum L+R = 2M, so EQ on S never changes mono playback, while EQ on M changes mono and stereo alike. L/R-different minimum-phase EQ creates inter-channel phase differences. FabFilter advises linear phase in that case. For a reverb's already decorrelated wet signal this matters much less. Per-band placement (Stereo/Left/Right/Mid/Side) is standard in Pro-Q 3/4. When bases are mixed, the order of bands matters.

### Cited Findings
- [VENDOR DOC] Pro-Q 4, per band:
  - Stereo is the default ("works on both channels of a stereo pair"), with Left, Right, Mid ("mid (mono) information") and Side ("side (stereo) information") as the other placements.
  - "Split" duplicates a band into an L/R pair or an M/S pair.
  - "Consider using linear-phase processing when filtering stereo channels" differently, to avoid "unwanted phase changes".
  - The help gives no M/S formula and says nothing about mono fold-down.
  — [FabFilter Pro-Q help, Stereo](https://www.fabfilter.com/help/pro-q/using/stereo)
- [USER REPORT] Pro-Q 2 could not mix L/R and M/S bands in one instance; Pro-Q 3 introduced per-band placement. Users apply Side-band low cuts to make the low end mono ("below 200 Hz"). — [KVR thread](https://www.kvraudio.com/forum/viewtopic.php?p=8896783); [FabFilter forum](https://prod.fabfilter.com/forum/add-comment/2914)

### Inferences
- [HYPOTHESIS, derivation] **Scaling conventions.**
  - The (L+R)/2 encode pairs with L = M+S, R = M−S.
  - The orthonormal (L+R)/√2 encode pairs with L = (M+S)/√2, R = (M−S)/√2.
  - Pick one and keep the decode consistent. Bypassed M/S bands must be bit-transparent; test with random noise.
- [HYPOTHESIS, derivation] **Mono consequences.**
  - Boosting S widens the image but disappears in mono, so the stereo and mono loudness balance shifts.
  - Cutting S at low frequencies ("mono bass") is mono-safe.
  - Any M-band change is heard identically in mono.
  - L-only or R-only bands change mono by half their effect in amplitude, with a phase-dependent sum.
- [HYPOTHESIS, derivation] **Order matters when bases are mixed.** A filter h on M only, `T⁻¹·diag(h,1)·T = ½[[h+1, h−1],[h−1, h+1]]`, does not commute with a filter g on L only, `diag(g,1)`, unless g = 1 or h = 1. A per-band placement EQ must define its processing order, for example the listed band order. A linked-only EQ needs no such rule.
- [HYPOTHESIS] **Reverb-specific.**
  - Inter-channel phase coherence of the wet signal is already low, so per-channel minimum-phase EQ does not create audible comb filtering on the wet sum. The linear-phase advice applies to correlated (dry or mono-ish) material.
  - A useful default is an M/S mode on the wet output EQ (for example "Side low cut" for mono bass). The dry signal stays outside the EQ.

### Gaps
- No academic source on per-band M/S EQ design or mono-compatibility metrics was found. Vendor docs give practice only.
- The Pro-Q "Gain-Q interaction" option and other vendors' stereo modes (Waves, Pro-R 2 EQ) were not documented in this session.

---

## 6. Magnitude, phase and group delay of minimum-phase IIR EQ bands; is linear phase needed in a zero-latency reverb; accurate response display

### Takeaway
Linear phase is not needed and is incompatible with zero latency:
- A state-of-the-art linear-phase octave GEQ costs 95.8 ms of latency at 48 kHz, up to 287 ms in its most accurate variant.
- Linear-phase filters bring pre-echo or ringing concerns, and IIR GEQs reach the same accuracy at zero latency.

Minimum-phase bell group delay is significant only at low frequencies with high Q: 4.8 ms for a 100 Hz, Q = 1, +12 dB bell and 19 ms at Q = 4 (48 kHz). For display, evaluate the actual band responses at log-spaced frequencies in double precision, using cancellation-free closed forms.

### Cited Findings
- [PAPER, 2016] Linear-phase FIR GEQs "may lead to pre-echos or ringing of transients" and add delay. Minimum-phase IIR is preferred because processing delay matters when devices are cascaded, and because it emulates analog behaviour. FFT fast-convolution GEQ latency is "generally twice the impulse response length". — [Välimäki & Reiss 2016](https://acris.aalto.fi/ws/portalfiles/portal/9936551/applsci_06_00129.pdf)
- [PAPER, 2022] Linear-phase octave GEQ latency: 4599 samples (95.8 ms at 48 kHz) for the Kaiser design; 13 797 samples (287 ms) for the Blackman design; FFT variant 20 983 samples. Linear phase is useful where "phase distortion is not tolerated, such as in multichannel equalization, parallel processing, phase compatibility of audio equipment, and crossover network design". Minimum-phase EQs "have, by definition, the smallest possible latency". — [Bruschi et al. 2022](https://acris.aalto.fi/ws/portalfiles/portal/89040683/Bruschi2022_Linear_phase_GEQ.pdf)
- [PAPER, 2016] Real-time "linear-phase IIR" via time reversal (Powell–Chau) yields |H|² zero-phase filtering. It needs block processing and truncation, so it is not zero-latency. — [Välimäki & Reiss 2016](https://acris.aalto.fi/ws/portalfiles/portal/9936551/applsci_06_00129.pdf)
- [PAPER, 2016] Magnitude in φ-form (see section 4). Stability triangle: |a1| < 2 and |a1| − 1 < a2 < 1. Minimum-phase zeros: b0 > |b2| and b0 + b2 > |b1|. — [Vicanek 2016](https://www.vicanek.de/articles/BiquadFits.pdf)
- [COMPUTED] Group delay at 48 kHz (RBJ bells):
  - 100 Hz, Q = 1: +12 dB peaks at +4.8 ms (dips to −2.3 ms); −12 dB mirrors this (+2.3 / −4.8 ms).
  - 100 Hz, Q = 4, +12 dB: 19.0 ms.
  - 1 kHz, Q = 1, +12 dB: 0.48 ms. Q = 4: 1.9 ms.
  - 10 kHz, Q = 1: 0.065 ms.
  - 30 Hz HPF, Q = 0.707: 9.1 ms.
- [COMPUTED] Display numerics: the naive cos-form |H|² is off by 0.29 dB at the centre of a 19.69 Hz band at 192 kHz in double precision, and produced NaNs in full-EQ evaluation. The closed form in section 1 (and the φ-form) are exact. In float32, a 25 Hz, Q = 8 bell at 192 kHz gives NaN with both forms because of coefficient rounding.

### Inferences
- [HYPOTHESIS] **Confirm minimum phase for ZYGOTE.**
  - Wet EQ (pre-, post- or in-loop) needs no linear phase: reverb output is a dense, decorrelated sum, so no waveform-coherence argument applies.
  - The dry path is not EQ'd by the reverb.
  - Exceptions to watch: (1) any feature that splits the wet into bands and recombines them (crossover, multiband dynamics) should use complementary or Linkwitz–Riley structures, not plain EQ sums; (2) "dry EQ" or "pre-delay EQ" on correlated content mixed back with the original elsewhere in the session.
- [HYPOTHESIS] **Display recipe.**
  - 256–1024 log-spaced points from 10 Hz to min(24 kHz, f_Nyq).
  - Per band, evaluate the exact |H| with the closed form (peaks) or the φ-form (all biquads), in double precision, from the same double-precision coefficients the DSP uses. Sum dB across cascaded bands.
  - Draw the GEQ's evaluated curve, not the slider polyline, so users see ACGE's residual error and any ±15/±18 dB inaccuracy.
  - Optional group-delay view (in samples):
    ```
    τ(ω) = Re{ Σk k·b_k e^{−jωk} / Σk b_k e^{−jωk} } − Re{ Σk k·a_k e^{−jωk} / Σk a_k e^{−jωk} }
    ```
  - Phase is arg N − arg D. Recompute only on parameter change, on the UI thread.

### Gaps
- No perceptual study was found on the audibility of minimum-phase EQ phase in reverb tails specifically. The no-need conclusion rests on structure and latency arguments.
- The ITU-R latency thresholds cited by Bruschi (125 ms detection, 185 ms acceptability for audio vs video) were not read at source.

---

## 7. Coefficient smoothing and zipper noise: approaches, modulation-safe topologies, safe update rates

### Takeaway
1. Smooth the user parameters, not raw coefficients, in perceptual domains: dB for gain, log-frequency, log-Q.
2. Recompute coefficients per sample or per small sub-block.
3. Run modulated or dynamic bands in a topology proven stable under time variation: the trapezoidal SVF (Wishnick 2014 proof; Simper claims stability under audio-rate modulation).
4. Avoid direct form II for modulated bands.

For the GEQ, run the LS gain solve on slider change, smooth the per-band filter gains in dB, and recompute band coefficients per sub-block. No authoritative "safe update rate" figure was found; Vicanek's closed forms target "near sample rate updating".

### Cited Findings
- [PAPER, 2014, via abstract] Wishnick proposes the state variable filter (SVF) for time-varying musical filtering, "including a novel proof of its stable time-varying behavior". He shows that time-varying techniques from speech coding are unsuitable for music. — [DAFx-14 archive entry](https://dafx.de/paper-archive/details/yfd4LbdXr2Cywsqxfby8ug)
- [PAPER, 2007, via abstract] Laroche uses the state-space form and the singular values of the state-transition matrix to explain time-varying instability. He derives "two simple criteria" that guarantee stability, finds that some topologies tolerate coefficient changes better than others, and gives stabilisation techniques. — [AES e-library 14168](https://www.aes.org/e-lib/browse.cfm?elib=14168)
- [USER REPORT, via search snippet] A music-dsp post attributes to Laroche 2007 three findings: coupled form BIBO-stable; normalised ladder stable only if coefficients change at most every other sample; lattice not time-varying stable. Unverified. — [music-dsp archive](https://www.mail-archive.com/music-dsp@music.columbia.edu/msg04111.html)
- [PAPER, 2026, via search snippet] A DAFx-26 paper proves stability for the time-varying SVF, Sallen-Key and Moog ladder by working in continuous time. Full text not accessed (dafx.de timed out). — [DAFx26 paper 28](https://www.dafx.de/paper-archive/2026/papers/DAFx26_paper_28.pdf)
- [PAPER] Simper: with interpolated cutoff, Q and output mix, the SVF "will remain stable and smooth even with audio rate modulation". — [Cytomic](https://cytomic.com/files/dsp/SvfLinearTrapOptimised2.pdf)
- [PAPER, 2016] Vicanek's matched closed forms target "near sample rate updating". — [Vicanek](https://www.vicanek.de/articles/BiquadFits.pdf)
- [VENDOR DOC] Harman Audioworx "About Biquad Topology":
  - DF-II "is known to produce artifacts like clicks and pops when filter parameters are changed rapidly", linked to large internal state gain.
  - DF-I needs twice the delay elements and is said to handle modulation more gracefully.
  - Its summary table rates TDF-II "Good" for modulation.
  — [Harman Audioworx](https://audioworxdevelopers.harman.com/?p=37662)
- [USER REPORT] Sources conflict:
  - A plugin README warns that real-time modulation "WILL create loud clicks and pops" with DF-I under certain settings, despite parameter smoothing. — [StoneyDSP Biquads](https://github.com/StoneyDSP/Biquads)
  - A musicdsp comment claims DF-II "becomes unstable quite fast compared to the DF I form". — [musicdsp](https://musicdsp.readthedocs.io/en/latest/Filters/275-direct-form-ii-biquad.html)
- [PAPER, thesis] Rob Clark's Plymouth PhD thesis has a chapter on DF1/DF2/transposed behaviour under step coefficient changes (not read). — [Plymouth PDF](https://spmc.plymouth.ac.uk/pdf/audio/RobClarkPhD.pdf)
- [PAPER, 2019] A full ACGE coefficient update (neural gains + 10 biquads) took 31 µs in MATLAB, "only slightly more than a sample interval" (22.7 µs at 44.1 kHz). — [Välimäki & Rämö 2019](https://acris.aalto.fi/ws/portalfiles/portal/40860405/V_lim_ki_Neurally_Controlle_Graphic_Equalizer.08809819_1.pdf)

### Inferences
- [HYPOTHESIS] **Parametric bands, recommended scheme.**
  - One-pole smoothing (or a linear ramp) on gain in dB, log2(f0) and log(Q), with a time constant of about 20–50 ms for UI moves. Use a shorter one, or none, for intentional automation and dynamic EQ.
  - Recompute SVF coefficients every sample when smoothing is active (one tan, or a fast tan approximation, plus a division per band). Otherwise do it every 16–32 samples (0.33–0.67 ms at 48 kHz). Skip recomputation entirely when parameters are static.
  - These numbers are practice-level proposals and need listening validation with sine sweeps and pink noise at extreme Q.
- [HYPOTHESIS] **If biquads in direct form are used for static bands:** prefer DF-I (state = past inputs and outputs, so the state stays meaningful across coefficient changes) over DF-II or TDF-II for anything that can move. Crossfade two filter instances (5–20 ms) for discontinuous changes such as type or slope switches, or switching a band on or off at non-zero gain.
- [HYPOTHESIS] **GEQ.** On slider change, re-solve the ACGE gains: tens of µs for 31 bands, on a worker or at block rate. Smooth each band's filter gain (dB) towards the new solution over about 20–30 ms. Recompute band coefficients per 32-sample sub-block. Running the bands as SVF bells (section 1 mapping) makes the per-sample path modulation-safe.

  Interpolating the gains in dB between two valid solutions is not itself an LS solution, but the intermediate error is transient. Re-solving per sub-block during automation is affordable if exactness during motion is wanted.
- [HYPOTHESIS] **Do not interpolate raw biquad coefficients** linearly between distant settings. Intermediate coefficient sets can be unstable or produce gain bumps; Laroche's criteria concern exactly this. If coefficient interpolation is used, keep steps small (per-sample ramps between nearby settings) or interpolate in the SVF parameter domain (g, k, m).
- [HYPOTHESIS] **Denormals.** For very low bands at 192 kHz and long silent tails, flush-to-zero/denormals-are-zero should be set on the audio thread (standard practice in reverb code). Not sourced here.

### Gaps
- No primary source with quantitative zipper-noise thresholds (for example dB step size vs audibility, or update interval vs artefact level) was obtained.
- Full texts of Wishnick 2014, Laroche 2007 and DAFx-26 were not accessed, so their exact stability conditions are not reproduced.
- The DF-I vs TDF-II modulation evidence is vendor- and user-level and conflicting. A controlled test in our own code (stepped vs smoothed sweeps, measuring output discontinuity) is recommended.
