# Decay EQ (frequency-dependent T60 control) in FDN reverbs, feedback EQ inside delay loops, and frequency-dependent modulation depth: research notes for ZYGOTE REVERB

Research date: 2026-12-20. Target system: ZYGOTE REVERB, a 4–32-line FDN with orthogonal Hadamard/Householder matrices, per-line delays of about 20–350 ms, fs = 44.1–192 kHz. It already has a 3-band decay built from per-line RBJ low/high shelves whose gain is proportional to line length.

**Labels.**
- **[PAPER: …]** peer-reviewed or archival technical paper.
- **[CODE: repo, licence]** source code that I downloaded and read in this session.
- **[PATENT]** patent text.
- **[STANDARD]**.
- **[VENDOR DOC]** describes product behaviour only, never an algorithm to copy.
- **[PRESS]** magazine review.
- **[USER REPORT]** forum post.
- **[ESTABLISHED]** textbook result.
- **[HYPOTHESIS]** my own inference or derivation, to be verified.
- "(computed here)" marks arithmetic I did from a cited formula.
- "(search excerpt)" means the claim rests on a search-engine summary of the linked page, not on a page I fetched. Treat it as lower confidence.

**What I read, and what I could not reach.**
- Read at primary level:
  - Prawda/Välimäki/Serafin, SMC 2020 (PDF text-extracted with pdftotext).
  - Schlecht/Sinjanakhom/Välimäki, "Multi-shelf graphic equalizer", *Signal Processing* 2025 (pdftotext).
  - Ibnyahya & Reiss, arXiv 2511.20380v1 (HTML, read through the fetch tool's summariser).
  - US 10,243,534 B2: description and claims, read through the summariser in several passes.
  - The MATLAB sources of `KPrawda/Two_stage_filter`, the companion code of the IEEE SPL 2024 two-stage filter.
  - The GEQ/absorption sources of `SebastianJiroSchlecht/fdnToolbox`.
  - Werner & McClellan, DAFx-22 (pdftotext).
  - Fazenda, Stephenson & Goldberg, JASA 2015 (pdftotext).
- **Prawda, Välimäki & Schlecht, DAFx-19** ("Improved reverberation time control for feedback delay networks"): read in full from the Wayback Machine copy of `www.dafx.de/paper-archive/2019/DAFx2019_paper_46.pdf`, text-extracted with pdftotext.
- **Not reachable:**
  - dafx.de itself (TCP timeout every time). The **Schlecht & Habets DAFx-17** full text was therefore **not read**. It is known from its abstract and from DAFx-19's description of it: a T60-domain NLLS with linear constraints, called "TLSCon".
  - The IEEE SPL two-stage letter itself: the paywall, and Anubis bot protection on aaltodoc. Its implementation is known from the GPL code, but its **published accuracy numbers are unknown**.
  - The AES e-library (Jot 2015 and Laroche 2007): abstract level only.
  - edpsciences (Acta Acustica) and research.aalto.fi returned HTTP 403.

**Corrections and refinements to the brief and to the earlier project notes** (earlier notes: `research_notes/Riverbero artificiale delay e modulazione/algorithmic_reverb_fdn.md` and `eq_routing_spatial_intelligent.md`):
1. arXiv 2511.20380 is **Ibnyahya & Reiss (Queen Mary), "Differentiable Attenuation Filters for Feedback Delay Networks"**, v1 of 25 Nov 2025, CC BY 4.0. It fits the magnitude of individual attenuation filters. It does **not** evaluate a full FDN; FDN integration is listed as future work.
2. Two-stage filter (code), stage 1: a **first-order low shelf**, designed by the bilinear transform. It is pinned to the target gains at DC and at Nyquist, with a free crossover; the paper's figure scripts use **300 Hz**.
   - Stage 2: the accurate cascade GEQ, either octave (10 bands) or third-octave (31 bands).
   - The DAFx-19 design appears in the same code as the "notch" option: median broadband gain, octave ACGE and a first-order high shelf with a fixed **20.2 kHz** crossover.
3. The known facts are confirmed against SMC 2020: 16 lines, Householder16 built by recursive embedding of a 4×4 Householder, delays random in 10–100 ms, octave GEQ from 31.5 Hz to 16 kHz, and a first-order high shelf at 20.2 kHz. SMC 2020 gives the reasons for the errors:
   - The 8–16 kHz error (synthetic T60 too **long**) comes from the GEQ's ±12 dB comfort range and from the ripple the shelf introduces.
   - The 31.5 Hz error comes from the **median shift-and-scale**, which creates a dip in the magnitude at very low frequencies.
4. The Aalto code uses exact power-of-two octave centres, **31.25, 62.5, …, 16000 Hz**, not the nominal 31.5 Hz.
5. The earlier notes said "coefficient sets crossfaded (passive by convexity)". That holds only for a **frozen** crossfade. With a time-varying crossfade, the ℓ2 gain is not guaranteed to stay below 1 (see §3).
6. **Which error figures come from where.** The "largest errors at 8–16 kHz and 31.5 Hz" in the brief come from **SMC 2020**, which measured T60 on full-FDN impulse responses against real RIR targets.
   - DAFx-19's own results are **filter-domain** predictions: ≤ 4.5% in every octave for a real hall, and essentially independent of delay length from 10 to 100 ms.
   - DAFx-19 fails mainly in an artificial extreme case: 3 s at 1–2 kHz next to 0.25 s at 4 kHz.
7. **New patent flag.** US 10,243,534 B2 (DTS; Jot & Oliver; priority 2015-10-28; expiry estimated by Google at 2036-10-28; active, with an 8th-year maintenance-fee entry dated 2026-09-15) has claims that recite reverberators whose delay units each carry a multiband "proportional" equalizer. The target gains are proportional to delay length and inversely proportional to decay time. See §8. This was not in the earlier notes and bears directly on a graphic or parametric decay EQ.

---

## 1. Per-line attenuation-filter design for a target T60(f): formulas, gain computation, filters per line, accuracy, cost

### Takeaway
Every published design shares one target. Each line i of length m_i samples gets an attenuation filter with A_i(f) = 20·log10|H_i(e^{j2πf/fs})| = −60·m_i/(fs·T60(f)) dB, and the filter is then fitted to that target. The state of the art (2024–2025) fits the target in the dB domain as a **linear least-squares problem over "self-similar" (proportional) filter sections**: a broadband gain plus shelves and/or peak filters, with an interaction matrix that can be precomputed.
- **Two-stage filter (Välimäki, Prawda, Schlecht 2024):** a first-order shelf through the DC and Nyquist targets, plus an octave or third-octave ACGE.
- **Multi-shelf GEQ (Schlecht et al. 2025):** a broadband gain plus nine shelves placed between the octave centres. It reaches 18 dB per shelf at 2nd order, or 50 dB with order switching, so it suits ZYGOTE's large per-pass losses.
- **Ibnyahya & Reiss 2025:** 4–12 learned bells and shelves with shared f and Q and per-line scaled gains, at about 38% of the operations of a 31-band two-stage filter.

**Gain computation.** DAFx-19 states the cost precisely: minimize the relative error ‖1 − W·B·g‖², with W = diag(1/target_dB). This is linear least squares weighted by the inverse target attenuation, and it emphasizes near-0 dB targets.

**Accuracy.** In the filter domain, a real hall's T60 curve is matched to within 4.5% in all octaves (DAFx-19). Full-FDN measurements against RIR targets fail at the band edges: SMC 2020 errors reach 36–58% at 16 kHz and 8–30% at 31.5 Hz. Extreme curves fail badly: 62.6% error where −60 dB per pass is needed (DAFx-19), and 280% for DAFx-17's constrained NLLS. Accuracy is best for medium and long T60. The hard cases are long lines combined with short T60, where the per-pass loss exceeds about 12 dB.

### Cited Findings

**Target formulas**
- [PAPER: Prawda, Välimäki, Serafin, SMC 2020, CC BY 3.0] Target gain per sample: γ_dB(ω) = −60/(fs·T60(ω)). For all lines to share one T60, a line of L unit delays needs a filter magnitude **A_dB(ω) = L·γ_dB(ω)**. The filter is placed at the beginning or the end of each delay line. — [SMC 2020 PDF](https://acris.aalto.fi/ws/portalfiles/portal/52515500/Evaluation_of_accurate_artificial_reverberation_algorithm.pdf)
- [PAPER: Ibnyahya & Reiss 2025] The same target, written as 20·log10|H_PEQk(f)| = −60·m_k/(T60(f)·fs) (Eq. 10), with slope γ(f) = −60/T60(f) (Eq. 11) and per-line gain G(f) = γ(f)·m_k/fs (Eq. 12). They follow Prawda et al. in scaling attenuation with delay length in samples. — [arXiv HTML](https://arxiv.org/html/2511.20380v1)
- [CODE: Two_stage_filter, GPL-3.0] `twoFilters.m` computes the per-line target as `gdB = −60./RT; gLin_dl = (10.^(gdB/20)).^(dL/fs); gdB_dl = 20*log10(gLin_dl)`. This equals −60·dL/(fs·RT).
  - The target is evaluated on 2^9 = 512 log-spaced points from 1 Hz to fs/2.
  - It is linearly interpolated (in dB versus Hz) between band centres and extended to DC and Nyquist by nearest-neighbour extrapolation, "to avoid weird extrapolations".
  - Realized T60 is checked as `t60 = −60*dL./(fs*20*log10(abs(H)))`.
  - — [twoFilters.m](https://github.com/KPrawda/Two_stage_filter/blob/main/twoFilters.m); [Figs_2_3_4.m](https://github.com/KPrawda/Two_stage_filter/blob/main/Figs_2_3_4.m)
- [CODE: fdnToolbox, GPL-3.0] `RT602slope(RT60, fs) = −60./(RT60.*fs)` (dB per sample). `absorptionGEQ` multiplies it by each delay in samples, then designs one GEQ per line. — [fdnToolbox repo](https://github.com/SebastianJiroSchlecht/fdnToolbox); [absorptionGEQ.m](https://github.com/SebastianJiroSchlecht/fdnToolbox/blob/master/graphicEQ/absorptionGEQ.m)
- [ESTABLISHED: J. O. Smith, PASP] The per-sample attenuation is G(e^{jωT}) = 10^(−3/N60(ω)), with t60 = 3·ln(10)·τ ≈ 6.91·τ. The loop filter must have gain ≤ 1 at all frequencies. (Read in the earlier session.) — [PASP: Achieving desired reverberation times](https://ccrma.stanford.edu/~jos/pasp/Achieving_Desired_Reverberation_Times.html)
- [PAPER: Schlecht & Habets, "Scattering in FDNs", via the earlier notes] When the loop contains frequency-dependent delay (allpasses, filters), attenuation must use the effective path length: |Γ| = γ^{m + τ(ω)}. — [ar5iv 1912.08888](https://ar5iv.labs.arxiv.org/html/1912.08888)

**First order (Jot & Chaigne 1991) and first-order shelving (Jot 2015), older but still the cheapest**
- [CODE: fdnToolbox `onePoleAbsorption.m`, citing Jot & Chaigne 1991] H_DC,i = 10^(m_i·(−60/(RT_DC·fs))/20) and H_Nyq,i likewise. Then r = H_DC/H_Nyq, a1 = (1 − r)/(1 + r), b0 = (1 − a1)·H_Nyq, and H_i(z) = b0/(1 + a1·z⁻¹). This gives exact T60 at DC and Nyquist only. The shape in between is fixed by the one-pole response. — [onePoleAbsorption.m](https://github.com/SebastianJiroSchlecht/fdnToolbox/blob/master/auxiliary/onePoleAbsorption.m)
- [PAPER: JOS citing Jot] Equivalent closed form: p_i = (R0^{M_i} − Rπ^{M_i})/(R0^{M_i} + Rπ^{M_i}) and g_i = 2·R0^{M_i}·Rπ^{M_i}/(R0^{M_i} + Rπ^{M_i}). (Read in the earlier session.) — [PASP: First-order delay filter design](https://ccrma.stanford.edu/~jos/pasp/First_Order_Delay_Filter_Design.html)
- [CODE: fdnToolbox `firstOrderAbsorption.m`, 2023, citing Jot 2015] A first-order **shelving** absorption filter with a free crossover: t = tan(ω), k = H_DC/H_Nyq, b = H_Nyq·[t·√k + 1, t·√k − 1], a = [t/√k + 1, t/√k − 1]. The code clamps the crossover to fs/5 and comments: "too high cross-over frequency leads to instable filter; fs/4 is the limit". The limit follows from using tan(ω) rather than tan(ω/2). — [firstOrderAbsorption.m](https://github.com/SebastianJiroSchlecht/fdnToolbox/blob/master/auxiliary/firstOrderAbsorption.m)
- [PATENT: US 10,243,534 B2, description] First-order proportional shelves: k = 10^(g0/20) and t = tan(ω0/2).
  - Low shelf: H(z) = [(tk + 1) + (tk − 1)z⁻¹]/[(t/k + 1) + (t/k − 1)z⁻¹].
  - High shelf: H(z) = [(tk + k) + (tk − k)z⁻¹]/[(tk + 1) + (tk − 1)z⁻¹].
  - — [Google Patents](https://patents.google.com/patent/US10243534B2/en)
- [CODE: fdnToolbox `absorptionFilters.m`] There is also an **FIR** option: a `fir2` window-method design of order P per line. The target uses delay + ceil(P/2) samples, which compensates the linear-phase group delay. — [absorptionFilters.m](https://github.com/SebastianJiroSchlecht/fdnToolbox/blob/master/auxiliary/absorptionFilters.m)

**Schlecht & Habets, DAFx-17 (proportional GEQ): paper abstract plus the toolbox implementation**
- [PAPER: Schlecht & Habets, DAFx-17, pp. 337–344, abstract level] The approximation error propagates **non-linearly** into T60 and can cause large deviations. For a proportional graphic EQ they propose a **non-linear least-squares** solution and show improved accuracy by Monte Carlo simulation. — [DAFx archive](https://dafx.de/paper-archive/details/u4PbCcuhw94HZf0EWOML-g); [Fraunhofer record](https://publica.fraunhofer.de/entities/publication/3d26018f-e798-4b81-bdb9-357b6b5862ab)
- [CODE: fdnToolbox `designGEQ.m` / `graphicEQ.m`, GPL-3.0. Header citations: `absorptionGEQ.m` cites Schlecht & Habets 2017; `graphicEQ.m` cites Välimäki & Reiss 2016 and Jot 2015; `designGEQ.m` cites Välimäki & Reiss 2016.] The toolbox design per line has **11 SOS**: a broadband gain, a 2nd-order low shelf at 46 Hz, 8 peak filters at 63, 125, …, 8000 Hz, and a 2nd-order high shelf at 11.36 kHz.
  - Peak Q = √R/(R − 1) with R = 2.7 (≈ 0.966).
  - Command points: [1 Hz, 63 … 8000 Hz, fs] (10 values). These are interpolated onto 100 log-spaced control frequencies from 1 Hz to fs/2.1.
  - Prototype gain 10 dB. Interaction matrix = probed section responses in dB divided by the prototype gain.
  - Gains come from **linear constrained least squares** (`lsqlin`), with bounds of ±20 dB on all sections except the broadband gain. The comment says one can use "a unconstrained linear solver or introduce gain bounds at [−20dB,+20dB] with acceptable deviation from the self-similarity property".
  - **Note:** the routine hard-codes `fs = 48000` internally, so it must be adapted before reuse at other sample rates.
  - — [designGEQ.m](https://github.com/SebastianJiroSchlecht/fdnToolbox/blob/master/graphicEQ/designGEQ.m); [graphicEQ.m](https://github.com/SebastianJiroSchlecht/fdnToolbox/blob/master/graphicEQ/graphicEQ.m)
- [CODE: fdnToolbox `bandpassFilter.m` / `shelvingFilter.m`, implementing Välimäki & Reiss 2016, Eqs. 29, 18, 20] Proportional peak section: t = tan(ω0/(2Q)), b = [√g + g·t, −2√g·cos ω0, √g − g·t], a = [√g + t, −2√g·cos ω0, √g − t]. The second-order shelves use g^(1/2) and g^(1/4) terms. — [bandpassFilter.m](https://github.com/SebastianJiroSchlecht/fdnToolbox/blob/master/graphicEQ/bandpassFilter.m); [shelvingFilter.m](https://github.com/SebastianJiroSchlecht/fdnToolbox/blob/master/graphicEQ/shelvingFilter.m)
- [CODE: fdnToolbox `example_absorptionGEQ.m`] The reference example uses N = 8, delays 500–2000 samples, fs = 48 kHz, and target T60 = [2, 2, 2.2, 2.3, 2.1, 1.5, 1.1, 0.8, 0.7, 0.7] s. T60 is estimated with DecayFitNet. The built-in test **accepts a 10% T60 error** (65 Hz–8 kHz) and a **1 dB initial-level error**. — [example_absorptionGEQ.m](https://github.com/SebastianJiroSchlecht/fdnToolbox/blob/master/Examples/example_absorptionGEQ.m)

**Prawda, Välimäki, Schlecht, DAFx-19 (read in full), and its evaluation (SMC 2020)**
- [PAPER: DAFx-19, pp. 299–306, CC BY 3.0] Structure:
  - An octave ACGE (Välimäki & Liski) with extra design points and **one iteration step**.
  - Built from **peak-notch filters only**, with no shelves at the extreme bands, "to improve the symmetry". Errors are below ±1 dB "for command gains within a range of −12 to +12 dB".
  - A first-order high shelf for frequencies above 16 kHz. Its gain is that of the highest octave band, and its crossover of **20.2 kHz** "was experimentally found to introduce the smallest error in the reverberation time at 16 kHz".
  - Cascade: H(e^{jω}) = G0·Π_m H_m(e^{jω}) (Eq. 5). G0 is the broadband gain, set to the median of the command gains, after Liski et al.
  - Interaction matrix B_{k,m} = H_dB,m(e^{jω_k})/g_p,m (Eq. 8), i.e. section responses in dB normalized by the prototype gain. It is 100 × 11 in their Fig. 5 (100 control points, 10 peaks plus the shelf). A_dB(ω) = B·g (Eq. 9).
  - — [DAFx-19 PDF (Wayback copy)](http://web.archive.org/web/2024/https://www.dafx.de/paper-archive/2019/DAFx2019_paper_46.pdf); [DAFx archive](https://dafx.de/paper-archive/details/JbPmKKJc3yrN_fd36-MBoQ)
- [PAPER: DAFx-19] **Cost functions.** All are written with the per-line target L·γ_dB(ω):
  - Eq. 10, plain dB least squares: ‖A_dB(ω) − L·γ_dB(ω)‖². This "assumes that the error propagates to the resulting reverberation time linearly".
  - Eq. 11, the T60-domain cost of Schlecht & Habets: ‖1/A_dB(ω) − 1/(L·γ_dB(ω))‖².
  - Eq. 12, relative error: ‖1 − A_dB(ω)/(L·γ_dB(ω))‖².
  - **Eq. 13: weighting W = diag(1/(L·γ_dB(ω)))**. This gives Eq. 14, E = ‖1 − W·A_dB(ω)‖², which is **linear** in the gains because A_dB = B·g. W "emphasiz[es] the approximation error occurring close to 0 dB".
  - A Taylor-series linearization on the linear scale was tried and "no relevant improvement was observed".
  - — [DAFx-19 PDF](http://web.archive.org/web/2024/https://www.dafx.de/paper-archive/2019/DAFx2019_paper_46.pdf)
- [PAPER: DAFx-19, describing DAFx-17] Schlecht & Habets solved "the nonlinear least-squares problem with linear constraints approximating the target reverberation-time response directly". This "ensured that the FDN remained stable", but "the computation of filter parameters proved to be inefficient, especially in real-time applications". — [DAFx-19 PDF](http://web.archive.org/web/2024/https://www.dafx.de/paper-archive/2019/DAFx2019_paper_46.pdf)
- [PAPER: DAFx-19, Table 1, Promenadi Hall, Pori] T60 predicted from the filter magnitude, **not** measured on an FDN impulse response:

  | Band (Hz) | 31.5 | 63 | 125 | 250 | 500 | 1k | 2k | 4k | 8k | 16k |
  |---|---|---|---|---|---|---|---|---|---|---|
  | Target (s) | 3.00 | 2.80 | 2.68 | 2.55 | 2.47 | 2.50 | 2.30 | 1.89 | 1.40 | 1.20 |
  | Error, 10 ms line (%) | 0.12 | 0.03 | 0.09 | 0.05 | 0.02 | 0.35 | 0.79 | 1.00 | 1.51 | 4.43 |

  - The errors are essentially the same for 50 ms and 100 ms lines; at 16 kHz they are 4.44% and 4.50%.
  - Ripple above 16 kHz, caused by the shelf: 0.02, 0.11 and 0.23 dB for 10, 50 and 100 ms lines.
  - — [DAFx-19 PDF](http://web.archive.org/web/2024/https://www.dafx.de/paper-archive/2019/DAFx2019_paper_46.pdf)
- [PAPER: DAFx-19, Table 2, artificial extreme case, before weighting] Target T60 = 1, 1, 1, 1, 1, **3, 3, 0.25**, 1, 1 s for 31.5 Hz … 16 kHz. Errors for 10 / 50 / 100 ms lines:

  | Band | 10 ms | 50 ms | 100 ms |
  |---|---|---|---|
  | 500 Hz | 3.66% | 3.11% | 1.52% |
  | 1 kHz | 12.59% | 8.79% | 0.35% |
  | 2 kHz | 11.47% | 15.59% | 24.41% |
  | 4 kHz | 0.38% | 2.62% | 6.03% |
  | 8 kHz | 2.96% | 5.42% | 11.12% |
  | 16 kHz | 5.80% | 4.42% | 0.77% |

  - Cause: an overshoot between 1 and 2 kHz that "lies very close to zero" dB, which "causes a huge increase in the reverberation time".
  - "The attenuation for the shortest delay line is the weakest, making all deviations from the target magnitude to cause much error."
  - With the weighting (Eq. 13/14), the overshoots dropped "at the cost of lower accuracy … at 4 kHz", with some ripple at 250–500 Hz. Afterwards "all delay lines displayed similar differences from target values".
  - — [DAFx-19 PDF](http://web.archive.org/web/2024/https://www.dafx.de/paper-archive/2019/DAFx2019_paper_46.pdf)
- [PAPER: DAFx-19, Table 3, comparison with DAFx-17 "TLSCon" on the same extreme case] T60 error at 63 Hz … 16 kHz:
  - TLSCon: 1, 0, 3, 2, 9, 32, **280**, 31, 5%.
  - DAFx-19: 3.39, 1.44, 8.15, 2.54, 16.98, 49.24, **62.59**, 20.69, 4.98%.
  - The worst band is 4 kHz, "where an attenuation of −60 dB is needed". The text says 62.69%, the table 62.59%.
  - — [DAFx-19 PDF](http://web.archive.org/web/2024/https://www.dafx.de/paper-archive/2019/DAFx2019_paper_46.pdf)
- [PAPER: DAFx-19, Table 4] Operations per output sample, per filter:

  | Design | Additions | Multiplications | Total |
  |---|---|---|---|
  | TLSCon (proportional GEQ, DAFx-17) | 40 | 50 | 90 |
  | Cascaded 4th-order EQ4 | 140 | 150 | 290 |
  | High-precision parallel GEQ (PGE) | 80 | 81 | 161 |
  | DAFx-19 GEQ + shelf | 42 | 52 | 94 |

  The row labels are offset in the PDF extraction; the order is taken from the paper's text, which says the proposed design needs "a few more operations than the proportional graphic equalizer". — [DAFx-19 PDF](http://web.archive.org/web/2024/https://www.dafx.de/paper-archive/2019/DAFx2019_paper_46.pdf)
- [PAPER: SMC 2020] The GEQ response is H_dB(e^{jω}) = g0 + Σ_{m=1..M}(H_dB,m(e^{jω}) − g0/M) (Eq. 5). Here g0 is the broadband gain, "set to the median of all gains". The band gains are first shifted up by the median, then scaled down by the same amount. A first-order high shelf "above 16 kHz" takes the gain of the highest peak filter, with its crossover (where the gain is the arithmetic mean of the extreme dB gains) fixed at 20.2 kHz. — [SMC 2020](https://acris.aalto.fi/ws/portalfiles/portal/52515500/Evaluation_of_accurate_artificial_reverberation_algorithm.pdf)
- [PAPER: SMC 2020, Table 1] Measured versus synthetic T60. The Table 1 rows for (b) and (c) came out misaligned in the text extraction. I re-aligned them, and every re-aligned value reproduces the printed error to two decimals except the hall's 8 kHz entry (0.68 → 0.83 s gives 22.1%, printed 20.06%).
  - **(a) Office, short:**

    | Band (Hz) | 31.5 | 63 | 125 | 250 | 500 | 1k | 2k | 4k | 8k | 16k |
    |---|---|---|---|---|---|---|---|---|---|---|
    | Measured (s) | 1.62 | 0.81 | 0.76 | 0.73 | 0.63 | 0.48 | 0.41 | 0.36 | 0.27 | 0.19 |
    | Synthetic (s) | 1.13 | 1.00 | 0.79 | 0.74 | 0.67 | 0.56 | 0.43 | 0.42 | 0.33 | 0.30 |
    | Error (%) | 30.25 | 23.46 | 3.95 | 1.37 | 6.35 | 16.67 | 4.87 | 16.67 | 22.22 | 57.89 |

  - **(b) Lecture room, medium** (measured → synthetic, error):
    - 31.5 Hz: 1.20 → 1.10 s (8.33%)
    - 63 Hz: 0.95 → 0.89 (6.32%)
    - 125 Hz: 0.71 → 0.75 (5.63%)
    - 250 Hz: 0.78 → 0.78 (0%)
    - 500 Hz: 0.85 → 0.86 (1.18%)
    - 1 kHz: 0.88 → 0.93 (5.68%)
    - 2 kHz: 0.87 → 0.87 (0%)
    - 4 kHz: 0.87 → 0.88 (1.15%)
    - 8 kHz: 0.62 → 0.67 (8.06%)
    - 16 kHz: 0.39 → 0.53 (35.90%)
  - **(c) Pori concert hall, long:**
    - 31.5 Hz: 2.09 → 2.33 s (11.48%)
    - 63 Hz: 2.08 → 2.10 (0.96%)
    - 125 Hz: 2.03 → 2.11 (3.94%)
    - 250 Hz: 2.06 → 2.06 (0%)
    - 500 Hz: 2.03 → 2.12 (4.43%)
    - 1 kHz: 2.10 → 2.21 (5.23%)
    - 2 kHz: 1.98 → 1.99 (0.51%)
    - 4 kHz: 1.6 → 1.77 (10.63%)
    - 8 kHz: 0.68 → 0.83 (printed 20.06%)
    - 16 kHz: 0.18 → 0.27 (50.00%)
  - — [SMC 2020](https://acris.aalto.fi/ws/portalfiles/portal/52515500/Evaluation_of_accurate_artificial_reverberation_algorithm.pdf)
- [PAPER: SMC 2020, discussion] The causes:
  - "the GEQ used as the attenuation filter works best when the gains are within the range of ±12 dB". The required attenuation often goes below that range, "especially when long delay lines are used to approximate short reverbs" (their Fig. 8 uses a 90 ms line).
  - The high shelf "introduces ripple".
  - The 31.5 Hz undershoot "may be the consequence of shifting and scaling".
  - — [SMC 2020](https://acris.aalto.fi/ws/portalfiles/portal/52515500/Evaluation_of_accurate_artificial_reverberation_algorithm.pdf)
- [PAPER: SMC 2020] Listening test: "No difference" or "Slight difference" answers totalled 79% (reverberance), 75% (clarity) and 78% (distance). Coloration results were the most equivocal. — [SMC 2020](https://acris.aalto.fi/ws/portalfiles/portal/52515500/Evaluation_of_accurate_artificial_reverberation_algorithm.pdf)

**Two-stage attenuation filter (Välimäki, Prawda, Schlecht, IEEE SPL 31:391–395, 2024): implementation from the companion code**
- [PAPER: companion page] Stage 1 is a "low-order pre-filter" that approximates the overall shape and sets the decay at DC and Nyquist. Stage 2 is an equalizer "such as on one-third-octave bands". The authors claim it is more accurate and robust than previous methods. The page gives **no numbers**. — [Aalto companion page](http://research.spa.aalto.fi/publications/papers/ieee-spl-two-stage/); [FAU record](https://cris.fau.de/publications/320208579)
- [CODE: Two_stage_filter `twoFilters.m`, GPL-3.0] Four first-stage options, selected by name:
  - `'GEQ'`: no prefilter.
  - `'median'`: broadband gain = median of the band gains.
  - `'notch'` (the DAFx-19 reference): median plus a first-order high shelf.
  - `'shelf'` (**proposed**): a first-order low shelf with GL = linear target at DC and GH = linear target at Nyquist, and crossover `wc`. The GEQ then receives the target minus the shelf response, sampled at the band centres. — [twoFilters.m](https://github.com/KPrawda/Two_stage_filter/blob/main/twoFilters.m)
- [CODE: `low_shelf.m`] t = tan(π·wc/fs) and G = GL/GH. Then b = GH·[G·t + √G, G·t − √G] and a = [t + √G, t − √G]. Check: H(1) = GL and H(−1) = GH. The paper's figure script uses wc = 300 Hz, fs = 44.1 kHz and dL = 0.1·fs (100 ms). — [low_shelf.m](https://github.com/KPrawda/Two_stage_filter/blob/main/low_shelf.m); [Figs_2_3_4.m](https://github.com/KPrawda/Two_stage_filter/blob/main/Figs_2_3_4.m)
- [CODE: `high_shelf.m`] The crossover is fixed: `wc_ = 20200/fs`, t = tan(π·20200/fs). Then a = [√GH·t + 1, √GH·t − 1] and b = [√GH·t + GH, √GH·t − GH]. — [high_shelf.m](https://github.com/KPrawda/Two_stage_filter/blob/main/high_shelf.m)
- [CODE: `aceq.m`, octave ACGE after Välimäki & Liski 2017]
  - 10 Orfanidis peak/notch sections at 31.25 Hz … 16 kHz.
  - Gain at band edges = c·G, with c = 0.3.
  - Bandwidths 1.5·ω_c, adjusted for bands 8 (×0.93), 9 (×0.78) and 10 (0.76·ω_c).
  - 19 design points: the centres plus their geometric midpoints, where the target is the mean of the neighbours.
  - Interaction matrix built at a prototype gain of 19 dB. Solved as `G = leak' \ Gdb2`. **One iteration** follows: the matrix is recomputed with the first-pass gains and the system solved again.
  - The median offset G0 is put back by scaling each section's numerator by 10^(G0/(20·10)).
  - — [aceq.m](https://github.com/KPrawda/Two_stage_filter/blob/main/aceq.m); [interactionMatrix.m](https://github.com/KPrawda/Two_stage_filter/blob/main/interactionMatrix.m)
- [CODE: `acge3.m`, third-octave ACGE after Liski & Välimäki DAFx-17 / Liski, Rämö, Välimäki WASPAA 2019] 31 bands from 19.7 Hz to 20.2 kHz, 61 design points, c = 0.4, a fixed bandwidth table (9.178 Hz … 5570 Hz), prototype gain 17 dB, one iteration. — [acge3.m](https://github.com/KPrawda/Two_stage_filter/blob/main/acge3.m)
- [CODE: `pareq.m`, Orfanidis] β = √(|GB² − 1|/|G² − GB²|)·tan(B/2). Then b = [1 + Gβ, −2cos ω0, 1 − Gβ]/(1 + β) and a = [1, −2cos ω0/(1 + β), (1 − β)/(1 + β)], with DC gain 1. — [pareq.m](https://github.com/KPrawda/Two_stage_filter/blob/main/pareq.m)

**Multi-shelf GEQ (Schlecht, Sinjanakhom, Välimäki, *Signal Processing* 226 (2025) 109630, CC BY 4.0; code MIT)**
- [PAPER] Self-similarity: log10|H(e^{jω}; g)| ≈ (g/p)·log10|H(e^{jω}; p)| for a prototype gain p. This turns GEQ design into **constrained linear least squares**: min‖Bg − t‖² subject to |g_k| ≤ g_max, with B_mk = (1/p)·log10|H_k(e^{jω_m}; p)|. The "pseudo-inverse of the interaction matrix … can be pre-computed as it typically does not change during operation". The paper notes that self-similarity "also leads to simple designs of loop filters in recursive delay filters, which are proportional to the delay lengths". — [Aalto PDF](https://acris.aalto.fi/ws/portalfiles/portal/154638738/1-s2.0-S0165168424002494-main.pdf); [DOI](https://doi.org/10.1016/j.sigpro.2024.109630)
- [PAPER] Peak-filter GEQs have a dynamic range "typically limited to 24 dB". Shelf-only GEQs "can cover an extensive dynamic range of over 60 dB".
  - Shelves: Holters–Zölzer, arbitrary order.
  - Break frequencies: the geometric midpoints between octave centres (44.2, 88.4, 176.8, 353.6, 707.1, 1414, 2828, 5657, 11 314 Hz).
  - Prototype gain p = 1 dB.
  - Control points: the octave centres plus one point near Nyquist.
  - With 2nd-order sections the self-similarity error stays below 1 dB up to ≈ **18 dB** per shelf. **Order switching** up to 5th order allows g_max = **50 dB**.
  - Switching thresholds (Table 2, bands 1–6): order 1 for 1–7 dB, order 2 for 8–16 dB, order 3 for 17–31 dB, order 4 for 32–42 dB, order 5 for ≥ 43 dB. The upper bands are slightly wider; band 10 uses order 4 for 37–52 dB.
  - — [Aalto PDF](https://acris.aalto.fi/ws/portalfiles/portal/154638738/1-s2.0-S0165168424002494-main.pdf)
- [PAPER] Results:
  - **Reverb loop-loss target** (taken from the two-stage letter): errors below 2.1 dB (1st-order shelves) and below **0.3 dB** (2nd-order shelves) at the control frequencies. The symmetric peak GEQ stays below 0.6 dB at the control points but reaches ≈ 1.5 dB between them (500–1000 Hz).
  - **Linear 0 to −60 dB target:** 2nd-order shelf error < 1.5 dB; the peak GEQ errors exceed 30 dB between control points.
  - **Zig-zag target:** shelving fails (≈ 7 dB maximum error); the peak GEQ stays below 1 dB.
  - Shelf attenuation is "cumulative across frequency bands", while a peak GEQ attenuates "each frequency band individually".
  - — [Aalto PDF](https://acris.aalto.fi/ws/portalfiles/portal/154638738/1-s2.0-S0165168424002494-main.pdf)
- [PAPER] The symmetric peak GEQ baseline (Liski et al.):
  - For 1 dB accuracy up to 12 dB, the prototype gains are 13.8–14.6 dB.
  - The least-squares weights are 1.0 at the centres and 0.5 at the nine midpoints.
  - Band-edge dB gain is c = 0.29.
  - The Nyquist gain per band comes from a 2nd-order polynomial.
  - — [Aalto PDF](https://acris.aalto.fi/ws/portalfiles/portal/154638738/1-s2.0-S0165168424002494-main.pdf)
- [CODE: licence check via GitHub API] `SebastianJiroSchlecht/MultiShelfGEQ` is under the **MIT** licence. — [MultiShelfGEQ](https://github.com/SebastianJiroSchlecht/MultiShelfGEQ)

**Ibnyahya & Reiss 2025 (arXiv 2511.20380v1): parametric attenuation filters with fewer sections**
- [PAPER] The bands are a low shelf, intermediate bells and a high shelf. They are RBJ-cookbook analog prototypes with A = 10^(G/40), digitized with the method of Liski et al. Frequency and Q are **shared across delay lines**, and only the gain is scaled per line by delay length. Training is supervised in PyTorch: Adam, learning rate 0.1, 10,000 iterations, MSE loss.
  - Setup: fs = 48 kHz; delays random in 0.01–0.3 s, with 100 ms for the magnitude test; 1000 RIRs from the Arni variable-acoustics room; 31-band T60 interpolated to 512 log points. — [arXiv HTML](https://arxiv.org/html/2511.20380v1)
- [PAPER] Table 1 (dB magnitude error):

  | Filter | MSE | Max abs error | Operations | Parameters |
  |---|---|---|---|---|
  | PEQ4 | 4.8e−2 | 0.63 dB | 36 | 12 |
  | PEQ8 | 7.3e−3 | 0.41 dB | 72 | 24 |
  | PEQ12 | 1.7e−3 | 0.22 dB | 108 | 36 |
  | TSAF31 (two-stage, 31 bands) | 1.9e−3 | 0.12 dB | 284 | 33 |

  - For the smallest EQ, the T60 error stays "within ±25%". PEQ12 has a narrow error distribution around zero.
  - Introduction example: an 8-line FDN needs 96 biquads with PEQ12 versus 248 with a 31-band GEQ.
  - No per-band error locations, no stability analysis and no full FDN test are given.
  - — [arXiv HTML](https://arxiv.org/html/2511.20380v1)

**Differentiable and learned FDN work, 2023–2026**
- [PAPER: Dal Santo, Prawda, Schlecht, Välimäki, arXiv 2512.16318 (Dec 2025, revised Apr 2026, submitted to JAES), CC BY 4.0] This work tunes the **recursive attenuation filters** from noisy RIRs. It compares losses (energy decay, spectrogram) and models the noise explicitly, which improves estimates at low SNR. It finds that attenuation-filter tuning is sensitive to perturbations of frequency-independent parameters (abstract level). — [arXiv](https://arxiv.org/abs/2512.16318)
- [CODE: FLAMO, MIT licence] "FLAMO: Frequency-sampling Library for Audio-Module Optimization", a differentiable-FDN toolkit (licence checked via the GitHub API). — [FLAMO](https://github.com/gdalsanto/flamo)
- [PAPER: Dal Santo et al., EURASIP JASMP 2025, via the earlier notes] Tiny colorless FDNs: a differentiable optimization of gains and matrix down to 4 lines. — [arXiv 2402.11216](https://arxiv.org/abs/2402.11216)

**Cost per line**
- [PAPER: Ibnyahya & Reiss] Operation counts: 108 for 12 biquads, which implies 9 operations per biquad. TSAF31 is 284 = 31×9 + 5, the 5 being the first-order shelf. "Only 38%" of the operations for PEQ12. — [arXiv HTML](https://arxiv.org/html/2511.20380v1)
- [PAPER: Fagerström et al. 2020, via the earlier notes] A practical low-order alternative is a 4th-order filter: a 2nd-order low shelf, a 2nd-order high shelf and a mid gain. — [DAFx-20 PDF](https://acris.aalto.fi/ws/portalfiles/portal/52251303/DAFx2020_paper_23.pdf)

### Inferences
- [HYPOTHESIS] (computed here) **Per-pass attenuation range for ZYGOTE.** A = −60·d/T60, with d in seconds.

  | T60 | d = 20 ms | 50 ms | 100 ms | 200 ms | 350 ms |
  |---|---|---|---|---|---|
  | 0.3 s | −4.0 dB | −10.0 | −20.0 | −40.0 | −70.0 |
  | 1 s | −1.2 dB | −3.0 | −6.0 | −12.0 | −21.0 |
  | 2 s | −0.6 dB | −1.5 | −3.0 | −6.0 | −10.5 |
  | 5 s | −0.24 dB | −0.6 | −1.2 | −2.4 | −4.2 |
  | 20 s | −0.06 dB | −0.15 | −0.3 | −0.6 | −1.05 |

  The 350/20 ms spread is 17.5:1 in dB for the same T60. Short T60 on long lines (−20 … −70 dB) is outside a peak GEQ's ±12 dB. A broadband gain plus cumulative shelves handles it naturally: a 4 s → 0.4 s slope from 125 Hz to 16 kHz on a 350 ms line spans about 47 dB, but that is only ≈ 7 dB per shelf step (computed here).
- [HYPOTHESIS] **Recommended per-line structure for ZYGOTE** (it generalizes the current 3-band shelves):
  - Stage 0: a broadband gain, which is exactly self-similar and carries the median or the mid-band loss.
  - Stage 1: a multi-shelf bank of up to 9 shelves at the geometric octave midpoints, 2nd order by default, with order switching where |g| > 16 dB.
  - Stage 2: optional peak sections, only for user "parametric decay bands" (§2).
  - Gains come from per-line constrained least squares with a precomputed pseudo-inverse, run at control rate.
  - A cheap "Eco" tier keeps today's 2 shelves plus the broadband gain, i.e. the 4th-order Fagerström-type filter.
- [HYPOTHESIS] **Why per-line rather than one shared normalized design.**
  - The least-squares solution is linear in the target (g = B⁺t). With perfect self-similarity, every line's filter is the same normalized design scaled by m_i, so the relative T60 error is the same for all lines.
  - Self-similarity error grows with |g|, though, so long lines (large gains) degrade first.
  - Designing each line at its own gain level (separate prototype or one ACGE-style re-iteration, as `aceq.m` does) removes most of this. The cost is 4–32 small solves per update.
- [PAPER-backed recipe] **Weighting.** Since T60 = −60·m/(fs·A_dB), the relative T60 error equals the relative dB error (see §4). DAFx-19 confirms the matching weight: W = diag(1/(L·γ_dB(ω_k))), i.e. weight each control point's dB error by 1/|A_target(ω_k)|. Then solve the **linear** weighted least-squares problem min‖1 − W·B·g‖² (Eq. 14), or equivalently min‖W·(B·g − t)‖².
  - [HYPOTHESIS] For ZYGOTE, precompute (W·B)⁺ per line only if W is fixed. Because W depends on the target, solve a small weighted normal-equation system (B^T·W²·B)·g = B^T·W²·t instead: about 11×11 per line, which is cheap at control rate. Add the stability inequality of §3 as a QP when the user boosts T60.
  - The broadband stage makes the problem better conditioned: the bands then only fit deviations from the median.
- [HYPOTHESIS] **High sample rates (96–192 kHz).**
  - Design at the actual fs; `designGEQ.m` hard-codes 48 kHz.
  - The octave centres stop at 16 kHz, so define an explicit ultrasonic target. Either extend the top band by nearest neighbour, as Aalto does, or add an "air" top shelf at ≈ 20 kHz so that the region from 20 kHz to Nyquist decays at least as fast as 16 kHz.
  - At 192 kHz, low-frequency sections (31.25 Hz → ω ≈ 0.001 rad) are ill-conditioned in direct form. Use double-precision coefficients and state, or TPT/SVF structures. Not verified in this session.
- [HYPOTHESIS] (computed here) **CPU.** Scalar operation counts at 9 operations per biquad:

  | Per-line filter | Ops per line | 32 lines, ops per sample | At 48 kHz | At 192 kHz |
  |---|---|---|---|---|
  | Octave ACGE + shelf + gain | ≈ 96 | 3,072 | ≈ 0.15 Gop/s | ≈ 0.59 Gop/s |
  | 9 × 2nd-order shelves + gain | 82 | 2,624 | — | ≈ 0.50 Gop/s |
  | TSAF31 | 284 | 9,088 | — | ≈ 1.74 Gop/s |
  | PEQ12 | 108 | 3,456 | — | ≈ 0.66 Gop/s |

  With 8-wide SIMD across lines the wall-clock cost drops by about 8× minus overhead. A 31-band per-line GEQ is hard to justify at 32 lines and 192 kHz.
- [HYPOTHESIS] **Group delay.** IIR sections add τ_g(ω), so the effective loop length is m_i + τ_g(ω). Iterate the target once or twice with γ^{m_i + τ_g(ω)}, following the scattering-paper principle. Narrow, low-frequency peak sections matter most here.

### Gaps
- The DAFx-17 (Schlecht & Habets) full text was unreachable (dafx.de timeout). Its cost (Eq. 11 in DAFx-19), its constraints and its own Monte Carlo statistics are known only second-hand from DAFx-19.
- DAFx-19's accuracy tables come from the **filter magnitude** (predicted T60), not from measured FDN impulse responses. The SMC 2020 full-FDN measurements against real RIRs show much larger errors at the band edges.
- The two-stage IEEE SPL letter's quantitative results (T60 error per band versus GEQ-only, median and notch) were not obtainable; the companion page gives none.
- No published measurement of CPU in a full FDN for two-stage versus multi-shelf versus PEQ was found. Only the operation counts above exist.
- Ibnyahya & Reiss do not report where in frequency their errors occur, nor any full-FDN test.

---

## 2. Parametric decay bands (bell, notch, shelf in the T60 curve) on top of a shelf or graphic decay curve

### Takeaway
A per-line peak filter with fixed f0 and Q and a gain proportional to line length is accurate only to the extent that the section is self-similar ("proportional"). This holds well for moderate gains, about ±12–18 dB per section. It degrades as |gain| moves away from the prototype gain, and it is exact only at the centre and at the half-gain (band-edge) frequencies.
- The cleanest way to add user bells is to define them in the **decay-rate domain** (dB/s ∝ 1/T60), where per-line effects add exactly. Alternatively, convert the full user curve to per-line targets and **refit** all sections by least squares, with the user's bells as extra basis functions.
- **T60 boosts are the dangerous direction.** With a decay multiplier k at f0, a relative shape error e of the bell section becomes a relative T60 error of about e·(k − 1), and the loop goes unstable once e ≥ 1/(k − 1). For notches the error stays below e.
- Commercial "decay rate EQs" are described only as curves (bell, shelf, notch, up to 6 bands in Pro-R 2) or as multipliers with crossovers (Valhalla, LiquidSonics). None documents its accuracy or any level compensation.

### Cited Findings
- [PAPER: Jot 2015, AES 139th Conv., paper 9358, abstract level] "Proportional Parametric Equalizers—Application to Digital Reverberation and Environmental Audio Processing". A simple modification of the Regalia–Mitra design gives tunable equalizers "whose dB magnitude frequency response is proportional to the value of their gain control parameter". Applications include tone correctors, artificial reverberators and environmental processors. — [AES e-library](https://aes2.org/publications/elibrary-page/?id=17916)
- [PATENT: US 10,243,534 B2, description] The proportional peak section, written out: ω0 = 2π·c0/Fs, A = 10^(g0/40), α = sin ω0/(2·A·q0), r = 1/(1 + α). Then b0 = r(1 + A²α), b1 = −2r·cos ω0, b2 = r(1 − A²α), a1 = b1 and a2 = r(1 − α).
  - Algebraically this is the **RBJ cookbook peaking EQ** with α' = α/A: a0 = 1 + α', b0 = 1 + A²α'.
  - Reciprocal gains give mirror-image responses.
  - "Proportionality is exact only at the center and band-edge (dB gain/2) frequencies". Skirts can carry slightly more gain than required.
  - Typical accuracy is within **1 dB**. Under extreme settings some bands miss by about **2 dB** "because sections are not perfectly proportional".
  - Peak sections are 0 dB at DC and Nyquist, which is why shelves are added at the ends.
  - — [Google Patents](https://patents.google.com/patent/US10243534B2/en)
- [PATENT: same] The Q shared by log-spaced bands is found by setting two adjacent controls to equal gain and lowering Q until the dip between them vanishes: **Q = 0.52** for 5 bands (100 Hz–10 kHz) and **Q = 0.98** for 10 bands (31.25 Hz–16 kHz). Bandwidth relation: 1/Q = 2·sinh((ln2/2)·BW·ω0/sin ω0), with BW in octaves between the half-dB points. — [Google Patents](https://patents.google.com/patent/US10243534B2/en)
- [PATENT: same] Interaction matrix: the prototype gain P sits on the diagonal ("typically half the maximum allowed operator gain"; the example uses **P = 10 dB**). Corrected gains are k ≈ G·M⁻¹. Median offset: subtract the median of the targets, design, then apply the median as one broadband gain. — [Google Patents](https://patents.google.com/patent/US10243534B2/en)
- [PAPER: Schlecht et al. 2025] Self-similarity error ε(p, g) = max_m |(1/g)·log10|H(e^{jω_m}; g)| − (1/p)·log10|H(e^{jω_m}; p)||. It is zero for g = p and grows with |g − p|. Earlier peak-GEQ designs therefore changed the prototype gain iteratively. For shelves, "the higher prototype gains lead to shallower slopes", so g_max is limited by the shelf's slope. — [Aalto PDF](https://acris.aalto.fi/ws/portalfiles/portal/154638738/1-s2.0-S0165168424002494-main.pdf)
- [PAPER: Schlecht et al. 2025] Peak-filter variants with "improved self-similarity at higher gains and extremal frequency bands" exist. Normalized bell responses were compared by Abel and Berners, and the prototype-filter approach follows Oliver and Jot (both as cited inside the paper). — [Aalto PDF](https://acris.aalto.fi/ws/portalfiles/portal/154638738/1-s2.0-S0165168424002494-main.pdf)
- [CODE: Two_stage_filter `aceq.m`] The ACGE corrects for non-self-similarity with **one re-iteration**: the interaction matrix is recomputed at the first-pass gains and the system solved again. — [aceq.m](https://github.com/KPrawda/Two_stage_filter/blob/main/aceq.m)
- [PAPER: DAFx-19] DAFx-19's Fig. 2 shows how single peak-notch bands behave for command gains from −30 to +30 dB ("single-band proportional gain behavior"; graphical only, no error numbers).
  - Its extreme case is effectively two strong T60 "bells" (3× at 1–2 kHz) next to a deep "notch" (0.25× at 4 kHz) on a 1 s base.
  - Even with weighted optimization, the T60 errors stay at 9–49% around the bells and 62.6% at the notch. The notch needs −60 dB per pass.
  - This is published evidence that strong parametric decay features defeat octave peak-GEQ attenuation filters.
  - — [DAFx-19 PDF](http://web.archive.org/web/2024/https://www.dafx.de/paper-archive/2019/DAFx2019_paper_46.pdf)
- [PAPER: Ibnyahya & Reiss 2025] Shared f and Q across lines with per-line scaled gains works to 0.22 dB maximum error with 12 sections, for a 100 ms line and real-room T60 curves. Error at large gains is "not discussed". — [arXiv HTML](https://arxiv.org/html/2511.20380v1)
- [VENDOR DOC: FabFilter Pro-R 2] The Decay Rate EQ shapes "the decay rate over the frequency spectrum" with up to **6** bands (Bell, Low/High Shelf, Notch). It is drawn as a blue curve with its own blue Decay Rate scale, and each band has Frequency, Decay Rate and Q. You can "extend the decay time at some frequencies while shortening the decay time at other parts of the spectrum". No range, level compensation or maximum decay is stated. — [FabFilter help: Decay Rate EQ](https://www.fabfilter.com/help/pro-r/using/decayrateEQ)
- [VENDOR DOC: FabFilter Pro-R 2, earlier notes] The global Decay Rate runs from 25% to 400% of the decay implied by Space (≈ 200 ms to ≈ 10 s). Post EQ is a separate level EQ. — [Main controls](https://www.fabfilter.com/help/pro-r/using/maincontrols)
- [VENDOR DOC: ValhallaRoom, search excerpt] Bass Mult sets low-frequency decay relative to DECAY (example: 2 s × 0.5 ≈ 1 s), and Bass Xover sets the crossover. High Mult and High Xover work the same way (example: 2 s × 0.25 ≈ 0.5 s). — [ValhallaRoom: The Late controls](https://valhalladsp.com/?p=781)
- [VENDOR DOC: LiquidSonics, "How Does Your Reverb Roll?"] Two families:
  - **"Roll-off"** (Cinematic Rooms): filters inside the reverb loop, so "the reverb is going to continue to roll off" past the set point.
  - **"Crossover"** (Illusion): multipliers where "the reverb time is locked in designated regions and decays at different speeds within them".
  - — [LiquidSonics article](https://liquidsonics.com/?p=50122)

### Inferences
- [HYPOTHESIS — derived here] **Pick the control domain deliberately.**
  - Per line: A_i(f) = −(m_i/fs)·R(f), where R(f) = 60/T60(f) is the decay rate in dB/s.
  - If the user's bands are defined as **additive changes of R(f)** (a "decay-rate EQ" in dB/s, or in % of the reference rate), then a per-line peak section with gain −(m_i/fs)·ΔR_peak is exactly the right shape, apart from self-similarity.
  - If the bands are defined as **T60 multipliers** k(f), then A_i,new(f) = A_i,base(f)/k(f). The change ΔA = A_base·(1/k − 1) depends on the base curve at every frequency. A fixed-shape peak section is then exact only where the base curve is flat across the bell.
  - Shapes also map non-linearly. A dB bell of +0.5|A_base| at the centre gives k = 2 there, but only k ≈ 1.33 at the half-gain points, not 1.5. The perceived "Q" in the T60 display therefore differs from the filter Q.
  - Recommendation: display T60(f), but compute per-line targets from the full user curve. Fit everything (broadband + shelves + user peaks as extra basis functions at the user's f0 and Q) by constrained least squares on a dense control grid.
- [HYPOTHESIS — derived here] **Error amplification at T60 boosts.**
  - Let the base attenuation at f0 be A_b < 0, the target multiplier k > 1, the bell gain G = |A_b|·(1 − 1/k), and the bell's relative shape error e.
  - Realized A = A_b/k + e·G, so the relative error is e·G/|A_b/k| = **e·(k − 1)**.
  - For k = 4 and e = 5%: 15% T60 error. For k = 10, e ≥ 1/9 ≈ 11% makes A ≥ 0, i.e. an **unstable** loop at f0.
  - For notches (k < 1) the relative error is e·(1 − k) ≤ e, which is benign.
  - So T60 boosts need tight self-similarity, a small k range (e.g. ≤ 4×), and a post-design check that max_ω A_i(ω) < 0 (§3).
- [HYPOTHESIS] (computed here) **Gain range across lines.** A bell that doubles T60 at 1 kHz on a 2 s base needs +5.25 dB on a 350 ms line but only +0.3 dB on a 20 ms line. A notch to 0.25× on a 1 s base needs −63 dB of extra attenuation on a 350 ms line. That is far outside peak self-similarity (≈ 12–20 dB) and even beyond order-switched shelves (50 dB). Mitigations:
  - (a) Limit notch depth per line and accept slight decay inhomogeneity.
  - (b) Split one large-gain bell into n identical cascaded sections of gain G/n. Each section stays inside its accurate range, at the cost of n× CPU on that band.
  - (c) Use shorter maximum line lengths when strong decay sculpting is active.
  - (d) Design each line at its own prototype gain, or re-iterate once as ACGE does.
- [HYPOTHESIS] **Existing ZYGOTE 3-band decay.**
  - RBJ shelves are self-similar only near their midpoint. On long lines with strong HF damping (for example 47 dB of slope) a single 2nd-order shelf cannot keep its shape: the slope is limited, and the transition widens in octaves.
  - The realized T60(f) then differs between short and long lines. That gives non-homogeneous modal decay, heard as frequency-dependent double slopes.
  - Check by computing T60_i(f) = −60·m_i/(fs·A_i,realized(f)) per line and plotting the spread. Fix with order switching or with a multi-shelf bank.
- [HYPOTHESIS] **Q and group delay of user bells.** Narrow, low-frequency bells add group delay near f0. The effective loop length grows there, and the T60 at f0 grows by a factor of about (m_i + τ_g)/m_i, which matters for short lines. Include τ_g in the target iteration (§1).
- [HYPOTHESIS] **UI.** Follow Pro-R 2's separation of the "Decay Rate" curve from the "Post EQ" curve, with distinct colours and scales. Overlay the T60(f) **actually realized**, computed from the designed filters (worst line or mean of the lines). Expose a per-band range clamp (for example 0.25×–4× relative to the base T60) and a global T60 ceiling.

### Gaps
- Jot 2015's exact Regalia–Mitra "proportional" modification, and its accuracy plots, were not read (AES paywall). The patent text gives an RBJ-equivalent form.
- No paper was found that measures the **T60 error of per-line peak decay bands at large decay changes** inside a full FDN. The e·(k − 1) result is derived here and needs simulation.
- How commercial decay EQs (FabFilter, Valhalla, LiquidSonics) implement or limit their bands is not public. The descriptions above are behavioural only.

---

## 3. Stability: |H_i| < 1 with an orthogonal matrix, T60 boosts, safe limits, and time-varying (automated) decay EQ

### Takeaway
With an orthogonal (unilossless) feedback matrix, an FDN is stable if every attenuation filter is strictly contractive at all frequencies: max_ω|H_i(e^{jω})| < 1. This must hold for the **realized** cascade, ripple and overshoot included, not only at the control frequencies.
- T60 boosts push A_i → 0⁻ dB. Fitting ripple, self-similarity error or the median shift can then cross 0 dB. Enforce a minimum per-pass loss margin, a T60 ceiling, and a dense-grid post-check.
- Under automation, a filter that is contractive when frozen is not automatically stable while its coefficients change (Laroche 2007; Werner & McClellan 2022). Prefer structures known to stay stable under per-sample modulation (power-normalized ladder, trapezoidal SVF). Smooth parameters rather than raw coefficients, and keep a loss margin.

### Cited Findings
- [ESTABLISHED: JOS PASP, read in the earlier session] The damping filter G(z) must have gain ≤ 1 at all frequencies. — [PASP](https://ccrma.stanford.edu/~jos/pasp/Achieving_Desired_Reverberation_Times.html)
- [PAPER: SMC 2020] "The stability of an FDN is achieved, when the matrix is unilossless, i.e., it does not cause any loss of energy for any type of delay when no attenuation is introduced". A 16th-order Householder matrix is used. — [SMC 2020](https://acris.aalto.fi/ws/portalfiles/portal/52515500/Evaluation_of_accurate_artificial_reverberation_algorithm.pdf)
- [PAPER: Schlecht & Habets, "On lossless feedback delay networks", via the earlier notes] Unitary ⇒ unilossless for any delays; eigenvalue tests are insufficient. — [ar5iv 1606.07729](https://ar5iv.labs.arxiv.org/html/1606.07729)
- [CODE: fdnToolbox `designGEQ.m`] Gain bounds of ±20 dB are used to keep "acceptable deviation from the self-similarity property". These bounds limit accuracy; they do not enforce stability. — [designGEQ.m](https://github.com/SebastianJiroSchlecht/fdnToolbox/blob/master/graphicEQ/designGEQ.m)
- [PAPER: SMC 2020] The median shift-and-scale and the 20.2 kHz shelf create a dip at very low frequencies and ripple at high frequencies. These deviations from the target can go in either direction. — [SMC 2020](https://acris.aalto.fi/ws/portalfiles/portal/52515500/Evaluation_of_accurate_artificial_reverberation_algorithm.pdf)
- [PAPER: DAFx-19] The near-zero hazard, shown concretely:
  - In the extreme case (T60 = 3 s at 1–2 kHz next to 0.25 s at 4 kHz), the GEQ overshoot between 1 and 2 kHz "lies very close to zero" dB. This "causes a huge increase in the reverberation time".
  - Shortest lines suffer most, because their attenuation is weakest.
  - DAFx-17's constrained NLLS "ensured that the FDN remained stable" but was too slow for real time.
  - The DAFx-19 relative-error weighting (W = diag(1/target)) puts the most weight exactly at near-0 dB targets.
  - — [DAFx-19 PDF](http://web.archive.org/web/2024/https://www.dafx.de/paper-archive/2019/DAFx2019_paper_46.pdf)
- [PAPER: Laroche, "On the stability of time-varying recursive filters", JAES 55(6):460–471, 2007, abstract level] BIBO stability of time-varying filters is analysed through the state-space form and the singular values of the state transition matrix. Two criteria guarantee stability. For 2nd-order filters, the singular values bound the maximum and average gain caused by coefficient changes. **Some topologies handle time variation better**, and techniques are proposed to stabilize filters that would otherwise blow up. — [AES e-lib](https://www.aes.org/e-lib/browse.cfm?elib=14168)
- [PAPER: Werner & McClellan, "Time-Varying Filter Stability and State Matrix Products", DAFx-22]
  - Laroche's Criterion 1: ‖A[n]‖ < G_A < 1 for all n, plus bounded B, C, D, is "a sufficient but not necessary" condition for BIBO stability.
  - It fails for plain delay lines, where ‖A‖ = 1.
  - Their extension: the norm of the **product of state matrices over a finite number of steps** < 1 is sufficient.
  - "Power-normalized ladder filters … remain stable under time-varying coefficients, so long as each time step itself represents an LTI stable filter."
  - The 2-pole **trapezoidal SVF** (Wishnick 2014) "retains stability even when coefficients are varied each sample".
  - — [DAFx-22 PDF](http://dafx2020.mdw.ac.at/proceedings/papers/DAFx20in22_paper_41.pdf)
- [CODE: fdnToolbox `firstOrderAbsorption.m`] A practical design-range limit: the crossover is clamped to fs/5 because the tan(ω) mapping goes unstable beyond fs/4. — [firstOrderAbsorption.m](https://github.com/SebastianJiroSchlecht/fdnToolbox/blob/master/auxiliary/firstOrderAbsorption.m)
- [VENDOR DOC: FabFilter, earlier notes] Freeze gives "eternal" decay; it is a separate mode, not an extreme EQ setting. — [Main controls](https://www.fabfilter.com/help/pro-r/using/maincontrols)

### Inferences
- [HYPOTHESIS] (computed here) **Margins at long T60.**
  - A 20 ms line at T60 = 20 s needs A = −0.06 dB.
  - A fitting ripple of ±0.06 dB, which is small by GEQ standards, then reaches 0 dB and the loop becomes lossless or growing at that frequency.
  - Rules:
    - (1) Cap T60_max, e.g. 30–60 s, and route anything longer to Freeze: an exactly orthogonal matrix, input muted, attenuation bypassed.
    - (2) Design with an upper constraint A_i(ω) ≤ −ε_i on a dense grid, as a QP with lsqlin-type linear inequalities, with ε_i = max(ε_abs, ρ·|A_i,target|), e.g. ε_abs = 0.002 dB and ρ = 0.02.
    - (3) After every redesign, evaluate max_ω|H_i| on a dense log grid (512–2048 points, as the Aalto code does) plus DC, Nyquist and the peak frequencies. Reject or scale back the user's boost if any point fails.
    - (4) Never let the median trick put positive gain into a band section unless the total is checked.
- [HYPOTHESIS — derived here] **Bell boosts.** See §2: instability starts when the bell shape error e ≥ 1/(k − 1). For example, with k = 4 the bell must be accurate to better than 33% everywhere in its skirt, and the T60 error is already 3·e. Treat k > 4 as "special effect" territory that needs exact refitting.
- [HYPOTHESIS — derived here, a correction to the earlier notes] **Crossfades.**
  - A crossfade y = (1 − λ)·y1 + λ·y2 between two separately running stable filters is contractive for a **fixed** λ: |H| ≤ max(|H1|, |H2|).
  - For a **time-varying** λ, the pointwise bound |y[n]| ≤ max(|y1[n]|, |y2[n]|) only gives ‖y‖² ≤ ‖y1‖² + ‖y2‖². A fast-switching λ that "picks the larger output" can exceed max(‖H1‖, ‖H2‖)·‖x‖.
  - In practice this means slow crossfades (≥ several ms) and a loss margin. It is not "passive by convexity".
- [HYPOTHESIS] **Automation recipe.**
  - Smooth the **user parameters** (log T60 per band, f0, Q) with one-pole smoothers at control rate, e.g. 50–200 Hz updates with 20–50 ms time constants. Redesign at control rate.
  - Implement shelves and bells as TPT/SVF sections, so that per-sample coefficient interpolation is safe (Werner & McClellan citing Wishnick), or as normalized ladder sections.
  - Avoid per-sample interpolation of direct-form biquad coefficients inside a 32-line loop.
  - Keep the ε margin, so that the small transient gains from coefficient motion (Laroche's maximum-gain estimates) are absorbed by the loop loss.
- [HYPOTHESIS] **Matrix modulation and decay EQ together.** An orthogonal matrix that varies in time (e.g. Givens rotations) stays lossless at every instant, so it does not threaten stability. The attenuation filters still need the margins above.

### Gaps
- Laroche's two criteria and stabilization techniques were not read in full (paywall). Neither was Wishnick's DAFx-14 SVF proof (dafx.de timeout).
- No source analyses the stability of a **whole FDN** with time-varying per-line IIR attenuation filters. Applying Werner & McClellan's multi-step criterion to an FDN state space is an open task.

---

## 4. Perceptual JND for reverberation time, its frequency dependence, and its relation to attenuation-filter dB error

### Takeaway
The commonly used T60 JND is 5% (ISO 3382-1, after Seraphim 1958). Other studies report larger and signal-dependent values: 24% for band-limited noise at 1 kHz, 5–7% for impulses and 3–9% for reverberant speech (all as surveyed in DAFx-19), about 3–39% across studies, and 8% detectable with castanets. There is no clean octave-band JND table.
- Sensitivity to decay at low frequencies is much lower. Modal-decay audibility thresholds fall from about 0.9 s at 32 Hz to about 0.17 s at 200 Hz with artificial stimuli. At 50 Hz, decays of up to 2 s went unnoticed in one study.
- Because T60 ∝ 1/A_dB, **the relative T60 error equals the relative error of the per-pass dB attenuation**. A 5% target needs 0.003 dB accuracy on a 20 ms line at T60 = 20 s, but only 3.5 dB on a 350 ms line at 0.3 s.

### Cited Findings
- [STANDARD/PAPER, search excerpts plus the earlier notes] ISO 3382-1 lists 5% as the JND of reverberation metrics, based on Seraphim (1958). Other studies report values "varying from 3% up to 39%". Seraphim's difference limen was a nearly constant fraction of the base RT. — [Ninounakis & Davies, IOA (search excerpt)](https://www.ioa.org.uk/system/files/proceedings/tj_ninounakis_wj_davies_the_perception_of_small_changes_in_reverberation_time_within_recording_studio_rooms.pdf); [Acta Acustica 2026 article (search excerpt)](https://acta-acustica.edpsciences.org/articles/aacus/full_html/2026/01/aacus250056/aacus250056.html)
- [PAPER: Meta Reality Labs pilot, via the earlier notes] 5% is "considered" the JND, but "several studies … indicate a JND of 10% or even up to 25%" (Blevins). An 8% RT difference was detectable with castanets, the most critical signal. — [PDF](https://research.facebook.com/file/1784430561898527/Towards-determining-thresholds-for-room-divergence--A-pilot-study-on-detection-thresholds.pdf)
- [PAPER: Fazenda, Stephenson, Goldberg, JASA 137(3), 2015, read in pdftotext] Modal decay thresholds, in their words: "For artificial stimuli, thresholds decrease monotonically from 0.9 seconds at 32 Hz to 0.17 seconds at 200 Hz, with a knee at 63 Hz. For music stimuli, thresholds decrease monotonically from 0.51 seconds at 63 Hz to 0.12 seconds at 250 Hz." They depend on frequency and "to a much lesser extent on level". — [Huddersfield eprint](https://eprints.hud.ac.uk/id/eprint/24317/1/FazendaStephensonGoldberg-PerceptualThresholdsModalDecay.pdf)
- [PAPER: Karjalainen et al., as summarized by Fazenda et al. 2015] With single synthetic resonances added in a real room, the threshold for modal decay time rose "from about 0.3 at 200Hz to 0.4 seconds at 100Hz". At 50 Hz, "subjects observed no noticeable differences for decay times of up to two seconds". — [Huddersfield eprint](https://eprints.hud.ac.uk/id/eprint/24317/1/FazendaStephensonGoldberg-PerceptualThresholdsModalDecay.pdf)
- [PAPER: search excerpt] Ninounakis & Davies (1993, recording control rooms) report a limen that changes below 1 kHz. The OCR of the excerpt is garbled, so the direction and values are uncertain. Del Solar Dorrego & Vigeant (2018) measured EDT JNDs in octave bands and note "no indications" in the earlier literature on how the JND varies with frequency. — [IOA PDF](https://www.ioa.org.uk/system/files/proceedings/tj_ninounakis_wj_davies_the_perception_of_small_changes_in_reverberation_time_within_recording_studio_rooms.pdf)
- [PAPER: Penn State, via the earlier notes] The broadband EDT JND is ≈ 18% of EDT. — [Penn State](https://pure.psu.edu/en/publications/a-study-of-the-just-noticeable-difference-of-early-decay-time-edt/)
- [PAPER: DAFx-19, introduction, read in full] Seraphim (1958) gave a 5% JND. "More recent studies showed that for bandlimited noise the difference is perceivable only when it exceeds **24%** of the target value", citing Blevins, Buck, Peng & Wang (band-limited noise centred at 1 kHz). Another study found **5% to 7% for impulse signals and 3% to 9% for reverberated speech**. DAFx-19 adopts 5% "to comply with the current ISO standard". — [DAFx-19 PDF](http://web.archive.org/web/2024/https://www.dafx.de/paper-archive/2019/DAFx2019_paper_46.pdf)
- [CODE: fdnToolbox example] The acceptance test uses a **10%** T60 tolerance over 65 Hz–8 kHz. — [example_absorptionGEQ.m](https://github.com/SebastianJiroSchlecht/fdnToolbox/blob/master/Examples/example_absorptionGEQ.m)
- [PAPER: SMC 2020] Listeners mostly reported no or slight differences even where the 5% JND was exceeded in several bands, especially at 8–16 kHz and 31.5 Hz. — [SMC 2020](https://acris.aalto.fi/ws/portalfiles/portal/52515500/Evaluation_of_accurate_artificial_reverberation_algorithm.pdf)

### Inferences
- [ESTABLISHED/derived] From T60 = −60·m/(fs·A_dB): dT60/T60 = −dA/A, so a relative error in A maps one-to-one onto the relative T60 error. Required absolute accuracy at 5%: |ΔA| ≤ 0.05·|A| (computed here):
  - 20 ms, 20 s: 0.003 dB.
  - 100 ms, 2 s: 0.15 dB.
  - 350 ms, 0.3 s: 3.5 dB.

  Plain "±1 dB GEQ accuracy" is far too loose for long-T60 / short-line cases. It is adequate for short-T60 / long-line cases.
- [HYPOTHESIS] **Band-dependent acceptance policy for ZYGOTE tests.** This is a proposal, not a published standard:
  - 125 Hz–4 kHz: ≤ 5% against the octave-centre target (measured by EDR or DecayFitNet).
  - 63 Hz and 8 kHz: ≤ 10%.
  - 31.5 Hz, 16 kHz and ultrasonic: ≤ 20%, with the sign preference "not longer than target" at the HF end, where overshoot is what SMC 2020 observed.

  The Fazenda/Karjalainen data justify the looser LF limit. The pilot-study castanet result (8%) argues for keeping 5% in the mid bands.
- [HYPOTHESIS] Report realized-versus-target T60 per band in "JND units" in the plug-in's developer view, as earlier notes suggested. Also measure whole-network T60 from impulse responses, not only per-filter predictions, since group delay and matrix mixing can shift the result.

### Gaps
- No peer-reviewed table of T60 JND versus octave band (125 Hz–8 kHz) was found. The ISO 5% is broadband or mid-band in origin.
- No JND study was found for **frequency-dependent decay curves**, for example sensitivity to a narrow bell in T60.

---

## 5. Tonal (energy) correction: when T60 changes per band, should a decay EQ compensate level?

### Takeaway
Energy per band is proportional to T60: E ≈ P·T60/(6·ln10) for initial power P. Raising T60 at a frequency therefore raises the tail's energy there by 10·log10(k) dB, even if the initial level is unchanged.
- Jot's tonal-correction filter equalizes modal energy "irrespective of" T60, giving a flat-energy reverb. Modern room-matching FDN designs instead set the **initial level spectrum P(f)** and **T60(f)** as two independent controls (separate output and absorption EQs).
- Diffuse-field theory supports leaving the initial late-reverb level unchanged when decay changes, since the initial level depends on volume, not absorption.
- Recommendation: by default the decay EQ changes **only decay**, with no compensation. Offer an optional "constant energy" (Jot-style) mode, and a separate level ("Post") EQ.

### Cited Findings
- [PAPER: JOS citing Jot, earlier notes] Tonal correction E(z) = (1 − b·z⁻¹)/(1 − b), with b = (1 − α)/(1 + α) and α = T60(π)/T60(0), placed in series with the FDN. Rationale: halving a mode's decay time halves its energy contribution, so E(z) equalizes modal energy whatever the band's T60. — [PASP: Tonal correction filter](https://ccrma.stanford.edu/~jos/pasp/Tonal_Correction_Filter.html)
- [CODE: fdnToolbox example] Absorption filters (T60) and **initial-level filters** (an output GEQ built with `designGEQ(targetLevel)`) are designed **separately**. The test checks both: T60 within 10% and initial level within 1 dB. — [example_absorptionGEQ.m](https://github.com/SebastianJiroSchlecht/fdnToolbox/blob/master/Examples/example_absorptionGEQ.m)
- [PAPER: QMUL 2022, earlier notes] Absorption filters by a modified Jot analysis–synthesis method to match RT60(f), and the tone-correction filter "in a similar way". — [QMUL PDF](https://www.eecs.qmul.ac.uk/~josh/documents/2022/21917.pdf)
- [PATENT: US 10,038,967, search excerpt] A room is described by a frequency-dependent decay time Tr(f) and an initial power spectrum P(f), estimated from the energy decay relief as P(f) = EDR′(0, f)/Tr(f). — [USPTO PDF](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/10038967)
- [PAPER: Carpentier et al., DAFx-14, search excerpt] A hybrid reverberator estimates decay per band, but the FDN's initial spectrum "is, however, not taken into account". — [DAFx-14 PDF](https://dafx14.uni-erlangen.de/papers/dafx14_thibaut_carpentier_hybrid_reverberation_proc.pdf)
- [ESTABLISHED: CCRMA REALSIMPLE, search excerpt] t60(f) should be independently adjustable in at least three bands. Delay times and gains are not perceptual parameters. — [REALSIMPLE](https://ccrma.stanford.edu/realsimple/Reverb/Perceptual_Metrics_Ideal_Reverberation.html)
- [VENDOR DOC: FabFilter Pro-R 2] Decay Rate EQ and Post EQ are separate curves with separate scales. Level compensation is not mentioned for the decay curve. — [Decay Rate EQ](https://www.fabfilter.com/help/pro-r/using/decayrateEQ); [Post EQ](https://www.fabfilter.com/help/pro-r/using/postEQ)

### Inferences
- [ESTABLISHED — Sabine/diffuse-field theory, derived here, not re-verified in this session] After an impulse of energy E0, the diffuse-field energy density starts at about E0/V and decays as e^(−t/τ), with τ = T60/(6·ln10).
  - The **initial** late level therefore depends on volume, not on absorption.
  - The **integrated** energy scales as T60/V.
  - A physically motivated decay EQ (changing "absorption" per band) should keep the initial level and let energy follow T60. That is "no compensation".
- [HYPOTHESIS — derived here] An energy-neutral alternative, generalizing Jot's first-order E(z): an output EQ with gain_dB(f) = −10·log10(T60(f)/T60_ref). Partial compensation is a blend: gain_dB = −β·10·log10(T60/T60_ref), with β ∈ [0, 1].
  - Example (computed here): a 4× T60 boost at 200 Hz adds +6 dB of tail energy there without compensation. With full compensation the onset at 200 Hz drops by −6 dB instead.
  - Realize the compensation curve with the same LS machinery as the absorption filters: one output GEQ or multi-shelf, shared by all lines when it sits at the output.
- [HYPOTHESIS] **Product recommendation.**
  - Default "Natural" mode: decay EQ only, no compensation. This matches physical rooms and the behaviour users expect from "decay multipliers" (Valhalla, Pro-R).
  - Option "Constant energy" (Jot): useful for long low-frequency decays without bass build-up, and for "colorless" sound design.
  - Keep a separate level EQ, as Pro-R 2's Post EQ does. Show the user both the T60 curve and the resulting initial/energy spectrum.
  - Note on the patent: a compensation filter built as a proportional GEQ with interaction-matrix gains may fall under the general claims of US 10,243,534 (§8).

### Gaps
- Jot 1992 (ICASSP) and Jot & Chaigne 1991 primary texts were not accessible. Whether Jot explicitly recommends compensation as the default for user-facing controls is unverified.
- No listening study was found on users' preference between energy-compensated and uncompensated decay EQs.

---

## 6. Feedback EQ inside a delay line's feedback loop (dark, bright, filtered, selective, resonant feedback)

### Takeaway
A delay with a feedback filter, y = x + g·H(z)·z^{−D}·y, is stable for any delay length if g·max_ω|H(e^{jω})| < 1. For long D this is effectively necessary as well, because some loop resonance always lands near the frequency of maximum gain.
- Per-pass loss sets a frequency-dependent echo decay: T60_echo(f) = −60·D/(fs·20·log10|g·H(f)|). This is the same formula as for an FDN line, so one decay-EQ engine can serve both.
- Boosts and resonances are safe if the loop filter is **normalized by its maximum gain**: the "resonant" band then decays slowest instead of growing. Alternatively, cap the feedback, or use soft saturation in the loop for intentional self-oscillation.
- Products describe the result: repeats that get darker or thinner, "character … applied over and over with each repeat", and feedback above 100% to compensate in-loop losses, with the risk of runaway.

### Cited Findings
- [ESTABLISHED: JOS PASP, Freeverb lowpass-feedback comb] LBCF = z^{−N}/(1 − f·[(1 − d)/(1 − d·z⁻¹)]·z^{−N}). "f < 1 is required for dc stability", because the one-pole has unity gain at DC. "The feedback lowpass causes the reverberation time to decrease with frequency." Freeverb's damping thus sets how fast T60 falls with frequency. — [PASP: Lowpass feedback comb filter](https://ccrma.stanford.edu/~jos/pasp/Lowpass_Feedback_Comb_Filter.html)
- [PRESS: Sound On Sound, Paul White, Sept 2017, McDSP EC300]
  - EQ in the feedback path makes "delays that drift into the distance", or lets repeats "become thin and squawky".
  - "the feedback amount can go well beyond 100 percent" to compensate EQ and saturation losses in the loop.
  - Settings stable in one mode "might" run away in another.
  - — [SOS review](https://www.soundonsound.com/reviews/mcdsp-ec300)
- [VENDOR DOC: Eventide Recirculate] "the character gets applied over and over with each repeat". Overdrive, noise, compression, modulation, granular and reverb "all of which get applied to each repeat". It has high and low cut filters with "morphable shape controls". — [Eventide](https://www.eventideaudio.com/plug-ins/recirculate/)
- [VENDOR DOC: Image-Line LuxeVerb, search excerpt] Low Cut and High Cut "define the frequency band in which the feedback loop operates". — [LuxeVerb manual](https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/plugins/LuxeVerb.htm)
- [VENDOR DOC: LiquidSonics] In-loop ("roll-off") filtering keeps rolling off the high or low end with each recirculation. — [LiquidSonics article](https://liquidsonics.com/?p=50122)
- [PAPER: Werner & McClellan DAFx-22] The trapezoidal SVF retains stability under per-sample coefficient changes. — [DAFx-22 PDF](http://dafx2020.mdw.ac.at/proceedings/papers/DAFx20in22_paper_41.pdf)
- [HYPOTHESIS, earlier notes] Self-oscillation should be opt-in, with ρ > 1 allowed only together with a mandatory in-loop saturator that bounds the amplitude. — local: `research_notes/Riverbero artificiale delay e modulazione/eq_routing_spatial_intelligent.md` (§ feedback-graph stability)

### Inferences
- [ESTABLISHED/derived] **Small-gain condition.** For |g·H(e^{jω})| < 1 at every ω, the loop 1/(1 − g·H·z^{−D}) has no poles on or outside the unit circle, whatever D is. This is a sufficient, delay-independent condition.
- [HYPOTHESIS — derived here] **Per-repeat and T60 behaviour.**
  - Repeat n carries |g·H(f)|^n, i.e. n·20·log10|g·H(f)| dB.
  - Echo T60 per frequency: T60_echo(f) = −60·D/(fs·L(f)), with L(f) = 20·log10|g·H(f)| < 0.
  - Example (computed here): D = 500 ms, g = 0.7 (−3.1 dB) and a lowpass −6 dB at 5 kHz give T60 ≈ 9.7 s at low frequencies but ≈ 3.3 s at 5 kHz.
  - A "delay decay EQ" is literally §1 with m = D. Users can set feedback as "T60 at 1 kHz" plus a decay curve, and the loop filter is designed as an attenuation filter.
- [HYPOTHESIS] **Safe boosts and resonance.**
  - (1) Normalize: H_n(z) = H(z)/max_ω|H(e^{jω})|, computed on a dense grid or analytically for one bell. The user's bell then means "this band loses less per pass than its neighbours". Repeats become more and more selective and resonant, while the loop gain stays at g·1 < 1 at f0.
  - (2) Make "Resonant feedback" a mode that sets g·max|H| = 1 − ε (ε of about 0.001–0.01). This gives long, tonal ringing at the bell frequency.
  - (3) Above unity, insert a bounded saturator (tanh or soft clip) **after** the filter. The loop then self-oscillates at the bell frequency with bounded amplitude instead of exploding. EC300 and Recirculate show this sound is a product feature (feedback above 100%, character re-applied every repeat).
  - (4) Never compute stability from the knob value alone. Dynamic EQ or compression in the loop changes the gain by level, so stability must be checked against the maximum gain.
- [HYPOTHESIS] **Filter structure under modulation.** Implement the in-loop filters (high cut, low cut, bell, resonant bandpass) as TPT SVFs, so that swept filters (envelope- or LFO-driven "filtered feedback") stay stable. Smooth the cutoff in the log domain. A resonant SVF bandpass is a natural "selective feedback" filter; normalize its peak to ≤ 1.
- [HYPOTHESIS] **Hidden loop losses.** Fractional-delay interpolation in the loop, linear interpolation in particular, adds a per-pass HF loss that varies with the fractional position. Under delay modulation this makes HF decay time-varying ("wow-dependent darkening"). Allpass (Thiran) or higher-order Lagrange interpolators avoid most of it (see the earlier notes on interpolation in loops). Account for it in the T60 display, or compensate it.
- [HYPOTHESIS] **Classic behaviours to offer as presets** (descriptive):
  - Dark: a lowpass in the loop (tape, BBD, Freeverb-like).
  - Thin: a highpass in the loop.
  - Telephone or "squawky": a bandpass.
  - Resonant: a normalized bell or bandpass near unity loop gain.
  - Each is just a different T60_echo(f) curve.

### Gaps
- No academic paper specific to delay feedback EQ design (normalization, resonant modes) was found. The design rules above are derived.
- Exact in-loop filter topologies in EchoBoy, Timeless, Valhalla Delay and others are not documented publicly. The EchoBoy product page did not describe feedback EQ placement.

---

## 7. Frequency-dependent modulation depth ("modulation EQ"): multiband chorus/flanger, split-band chorus, crossovers, artefacts

### Takeaway
In practice, modulation EQ is almost always a **split-band** design: a crossover sends the low band dry (unmodulated) and modulates only the upper band. This is standard in bass chorus pedals (a crossover switch or continuous "low filter") and in multiband chorus plug-ins (1–6 bands, with analog, linear-phase or hybrid crossovers).
- I found no academic paper on frequency-dependent modulation depth in reverberators or FDNs.
- Main artefacts: interference in the crossover region between the static band and the time-varying band, loss of low end and mono-compatibility problems, and non-transparent crossovers.
- Delay modulation produces the same pitch deviation in cents at all audio frequencies. Keeping the bass steady is a perceptual and mix choice, not a physical necessity.

### Cited Findings
- [VENDOR DOC / retail, search excerpts] Electro-Harmonix Bass Clone: a switch that chorus-processes the highs and mids while "leaving the low frequencies totally or partially dry". Its bass knob acts only on the dry half. — [Sweetwater: EHX Bass Clone](https://www.sweetwater.com/store/detail/BassClone--electro-harmonix-bass-clone-bass-chorus-pedal)
- [ESTABLISHED: Wikipedia, "Bass chorus", search excerpt] The low-end problem is fixed either by mixing in more dry signal or by changing how much bass is chorused. — [Wikipedia](https://en.wikipedia.org/wiki/Bass_chorus)
- [PRESS/VENDOR, search excerpts]
  - MeldaProduction MMultiBandChorus adds modulation to specific frequency ranges, with **Analog, Linear-phase and Hybrid** crossover algorithms. A reviewer found it useful on basses "as you can leave the lower frequencies chorus-free".
  - MChorusMB has 1–6 independent bands with a "perfectly transparent crossover" (vendor claim).
  - — [MusicRadar review](https://www.musicradar.com/reviews/tech/meldaproduction-mmultibandchorus-270078); [Plugin Boutique: MChorusMB](https://www.pluginboutique.com/products/81-MChorusMB)
- [PRESS: Sound On Sound, search excerpt] DIY approach: a two-way split of the bass track with chorus or flanger on the high band only. The magazine notes that some splitter crossovers are not completely transparent. — [SOS](https://www.soundonsound.com/node/4922201)
- [USER REPORT: KVR, search excerpt] Multipass "doesn't have linear phase crossovers", so it alters the low end. Users advise checking mono so the bass does not disappear. A send with a low cut plus chorus is an alternative, but it adds more high-band signal than a crossover split does. — [KVR thread](https://www.kvraudio.com/forum/viewtopic.php?p=8184747)
- [ESTABLISHED: Wikipedia, Linkwitz–Riley]
  - An LR filter is two cascaded Butterworth filters, −6 dB at the crossover. The LP+HP sum is flat in magnitude, an allpass "with a smoothly changing phase response".
  - LR2 outputs are 180° apart; with LR4 "the two drivers appear in phase".
  - Slopes: 12, 24 or 48 dB/oct for LR2, LR4, LR8. Above 4th order, the group-delay peak at the crossover grows.
  - — [Wikipedia](https://en.wikipedia.org/wiki/Linkwitz%E2%80%93Riley_filter)
- [HYPOTHESIS, earlier notes] Sinusoidal delay modulation gives a peak pitch deviation ≈ 1200·log2(1 + 2π·f_LFO·D) cents. This is independent of the audio frequency. — local: `research_notes/Riverbero artificiale delay e modulazione/algorithmic_reverb_fdn.md` (§ modulation)

### Inferences
- [HYPOTHESIS] **Why keep the bass steady even though the cents deviation is the same at all frequencies.**
  - (a) Detuning the fundamental and the low harmonics blurs the harmonic foundation and the sense of tuning.
  - (b) When the wet signal is mixed with dry (chorus, flanger), the moving comb notches at low frequencies cancel the low end and hurt mono compatibility. These are the problems the pedal and plug-in descriptions say they address.
  - Inside a **reverb tail** with no dry signal in the modulated path, point (b) mostly disappears, so a gentler LF reduction may be enough.
- [HYPOTHESIS] **Crossover choices.**
  - (1) Complementary subtractive split, x_H = x − x_L with a TPT lowpass: exact reconstruction when unmodulated, zero latency, but a shallow high-band slope.
  - (2) LR4: steeper, sums to an allpass. Both bands are −6 dB at the crossover, and the static LP band's phase must match the HP band.
  - (3) Linear-phase FIR: true band separation, but it adds latency. Acceptable for a reverb wet path, less so for a chorus with dry.
  - In every case, near the crossover both bands carry comparable energy. Once the HP band is modulated, the relative phase changes over time, which produces amplitude modulation and a moving notch around f_c.
  - Mitigations: put f_c low (≈ 120–300 Hz for "keep bass steady"); use steeper slopes to narrow the overlap; offer a continuous "depth versus frequency" curve rather than a hard switch.
- [HYPOTHESIS] **Continuous "modulation EQ" without a crossover.**
  - (a) Modulate the coefficient of an in-loop first-order allpass, H(z) = (a + z⁻¹)/(1 + a·z⁻¹). Its group delay is τ(ω) = (1 − a²)/(1 + 2a·cos ω + a²) samples: τ(0) = (1 − a)/(1 + a) and τ(π) = (1 + a)/(1 − a). Modulating a therefore modulates delay mostly at high frequencies when a > 0, and mostly at low frequencies when a < 0. That is a smooth, frequency-weighted depth.
  - (b) Modulate only a high-passed "send" into the FDN's modulated taps.
  - (c) Modulate the feedback matrix with Givens rotations, which has no Doppler effect, at low frequencies, and use delay modulation only in the high band.
  - All three need listening tests.
- [HYPOTHESIS] **UI.** A "Mod EQ" curve showing depth (%) versus frequency, with a default high-pass shape around 150–250 Hz. One smoothing law should be shared with the decay EQ. Keep depth in cents as the user-facing unit, since the cents deviation does not depend on the audio frequency.

### Gaps
- No peer-reviewed source on frequency-dependent modulation depth in reverbs or FDNs was found. No study was found of the audibility of crossover-region artefacts in split-band chorus.
- The Boss CEB-3 "Low Filter" and the MXR M83 crossover (≈ 100 Hz) appeared only in unattributed search summaries, not verified on manufacturer pages.

---

## 8. Licences and patents relevant to an AGPL-3.0 implementation

### Takeaway
The companion code is GPL-3.0 (Two_stage_filter, fdnToolbox), which can be combined with AGPL-3.0 under GPLv3 §13, or MIT (MultiShelfGEQ, FLAMO). Papers are CC BY where noted.
- The real risk is **US 10,243,534 B2** (DTS; Jot & Oliver; active until about 2036-10). It claims:
  - (claim 1 and others) proportional multiband EQ gains computed by matrix inversion against target gains at control frequencies;
  - (claims 10/21) a reverberator whose delay units each carry such a multiband EQ with gains proportional to delay length and inversely proportional to decay time;
  - (claims 13 and 14, dependent on claim 12) low and high shelves cascaded with the proportional sections, and the median gain offset.
- These elements are close to the two-stage filter, the proportional-GEQ and PEQ decay designs, and possibly ZYGOTE's existing shelf-based decay. **Get legal advice before shipping a graphic or parametric decay EQ.** Nothing here is legal advice.

### Cited Findings
- [CODE/LICENCE] `KPrawda/Two_stage_filter`: **GPL-3.0** (README and LICENSE). MATLAB functions `twoFilters`, `aceq`, `acge3`, `pareq`, `interactionMatrix`, `low_shelf`, `high_shelf`, plus a velvet-noise reverberator. — [GitHub](https://github.com/KPrawda/Two_stage_filter)
- [CODE/LICENCE] `SebastianJiroSchlecht/fdnToolbox`: **GPL-3.0** (LICENSE file: "GNU GENERAL PUBLIC LICENSE Version 3, 29 June 2007"). Citation requested: Schlecht, "FDNTB: The Feedback Delay Network Toolbox", DAFx 2020. — [GitHub](https://github.com/SebastianJiroSchlecht/fdnToolbox)
- [CODE/LICENCE] `SebastianJiroSchlecht/MultiShelfGEQ`: **MIT**. `gdalsanto/flamo`: **MIT** (GitHub API). — [MultiShelfGEQ](https://github.com/SebastianJiroSchlecht/MultiShelfGEQ); [FLAMO](https://github.com/gdalsanto/flamo)
- [LICENCE] Paper licences:
  - arXiv 2511.20380: CC BY 4.0, text only, no code link.
  - arXiv 2512.16318: CC BY 4.0.
  - SMC 2020 paper: CC BY 3.0.
  - Multi-shelf GEQ paper: CC BY 4.0.
  - — [arXiv 2511.20380](https://arxiv.org/abs/2511.20380); [arXiv 2512.16318](https://arxiv.org/abs/2512.16318); [SMC 2020](https://acris.aalto.fi/ws/portalfiles/portal/52515500/Evaluation_of_accurate_artificial_reverberation_algorithm.pdf); [Multi-shelf](https://acris.aalto.fi/ws/portalfiles/portal/154638738/1-s2.0-S0165168424002494-main.pdf)
- [LICENCE: GPLv3 §13, not re-fetched this session] GPLv3 permits linking or combining a covered work with an AGPLv3 work into one combined work. The GPL terms still apply to the GPL part, and AGPL §13 (network interaction) applies to the combination. — [GNU GPL v3](https://www.gnu.org/licenses/gpl-3.0.html)
- [PATENT: US 10,243,534 B2, "Spectral correction of audio signals"] Bibliographic and legal data:
  - Inventors: Jean-Marc Jot and Richard J. Oliver. Assignee: DTS, Inc.
  - Priority: US provisional 62/247,518, 2015-10-28. Filed 2016-10-28. Granted 2019-03-26.
  - Status "Active". Google's assumed expiry is 2036-10-28.
  - Legal events include a certificate of correction (2020), the 4th-year fee paid (2022) and an 8th-year fee entry (2026-09-15).
  - Family: US20170126194A1, WO2017075398A1, EP3369176A1/A4 (status not checked), JP6880016B2, CN108369494B, KR102624349B1.
  - — [Google Patents](https://patents.google.com/patent/US10243534B2/en); [USPTO PDF](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/10243534)
- [PATENT: same, claims as summarized from the Google Patents text] There are 12 independent claims.
  - **Claims 1, 15, 24:** select control frequencies; set target gains; associate a proportional section with each; measure the section responses at a prototype gain into a matrix; **invert** it to obtain gain-correction factors; set the section gains; filter.
  - **Claims 8, 20, 28:** Q tuning via adjacent control frequencies.
  - **Claims 10, 21, 29:** the proportional-EQ method plus "delay units for a digital reverberator", each with a multiband EQ whose target gain at each control frequency is proportional to the delay length and inversely proportional to the decay time, cascaded with the delay unit. They do not recite a feedback matrix or matrix inversion.
  - **Claims 12, 23, 30:** combining equalizers by summing target gains.
  - **Dependent claims:** claim 11 / claim 22 scale the target gains with the decay time; claim 13 adds low and high shelving sections; claim 14 adds the **median gain offset** subtracted before design and re-added at the output.
  - — [Google Patents](https://patents.google.com/patent/US10243534B2/en)
- [PATENT: search results] Other patents seen in passing but not analysed: US 7,149,314, "Reverberation processor based on absorbent all-pass filters" (status not checked); US 10,019,980, a modal-reverberator pitch/distortion patent (not relevant to decay EQ). — [USPTO 7149314](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/7149314); [USPTO 10019980](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/10019980)

### Inferences
- [HYPOTHESIS — not legal advice] **Elements that overlap with claims 10/21:**
  - per-delay-line multiband EQ;
  - targets at control frequencies proportional to m_i/T60(f);
  - sections that are "proportional" (the patent's own peak formula is algebraically the RBJ peaking EQ);
  - section gains computed so the cascade meets the targets.

  The Aalto two-stage filter (octave/third-octave ACGE plus shelf and median), the fdnToolbox `absorptionGEQ`, the Ibnyahya & Reiss PEQ, and the multi-shelf variant used as a loop filter all appear to contain these elements. Publication by academics confers no patent licence. The GPLv3 patent grant covers only the patents of the code's contributors, and DTS is not one.
  - ZYGOTE is distributed publicly, including in the US, where the patent is granted. A per-line GEQ or PEQ decay EQ therefore needs review by patent counsel, as might the existing shelf-based 3-band decay.
- [HYPOTHESIS — questions for counsel, not design advice] Pre-2015 prior art to check:
  - Jot & Chaigne 1991 (delay-proportional absorptive filters).
  - Abel & Berners (normalized bell/shelf similarity; cited in the multi-shelf paper).
  - Earlier interaction-matrix GEQ designs.
  - Whether the claims need the specific "proportional section" and "control frequency" elements.
  - Technical alternatives to discuss: FIR attenuation filters (frequency sampling, as in fdnToolbox `absorptionFilters`); first-order Jot filters (1991, prior art); direct analytic shelf parameterization without per-control-frequency gain solving; and whether the jurisdictions where the patent is granted (US, JP, CN, KR; EP status unknown) cover the distribution.
- [HYPOTHESIS] **Code reuse.** Translating the GPL-3.0 MATLAB into ZYGOTE's AGPL-3.0 C++ is licence-compatible: keep the notices, credit the authors and cite the papers. The MIT code (MultiShelfGEQ) is permissive. Patent risk is independent of the copyright licence.

### Gaps
- The full claim text was paraphrased by the fetch tool. Exact claim wording, the prosecution history, the EP3369176 status, and any continuations were not verified.
- No patent search was run specifically on FabFilter's Decay Rate EQ or on other commercial decay-EQ implementations. Only incidental patent hits were seen.
