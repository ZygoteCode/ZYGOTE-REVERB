# Algorithmic reverberation and feedback delay networks (FDN): theory, design recipes and implications for ZYGOTE REVERB

Reading guide. Every claim carries one label: **[ESTABLISHED]** (textbook mathematics or long-standing practice), **[PAPER: …]** (peer-reviewed or published technical source), **[VENDOR DOC]** (manufacturer documentation or marketing), **[LORE]** (press, interviews, forum recollections, history), **[HYPOTHESIS]** (my own inference or calculation, not yet measured). Numbers that I calculated myself from a cited formula are marked "(computed here)".

Source access, so you can judge depth. Read in full or near-full: Dattorro 1997 (PDF text extracted), Griesinger 1989 (third-party copy of the AES conference paper), Fagerström et al. 2020 (VFDN, DAFx-20), Prawda/Välimäki/Serafin 2020 (SMC), Parker 2011 (EURASIP), Välimäki et al. 2017 (Applied Sciences), the ar5iv versions of Schlecht & Habets (arXiv 1606.07729, 1912.08888), and about 20 sections of J.O. Smith's *Physical Audio Signal Processing* (PASP). Abstract or secondary level only: Jot & Chaigne 1991, Schlecht & Habets 2015 (JASA), echo density/mixing time 2017, DAFx-17/DAFx-19 T60-control papers, two-stage filter 2024, GFDN, common-slope, modal reverb, Huang & Abel. Not reachable: dafx.de (connection timed out), valhalladsp.com, aes.org abstract pages and pubs.aip.org (HTTP 403 or redirect loops), Google Patents (HTTP 503).

Corrections to the brief:
- (a) "Accurate reverberation time control in feedback delay networks" (DAFx-17) is by **Schlecht & Habets**, not Schlecht & Välimäki ([Fraunhofer record](https://publica.fraunhofer.de/entities/publication/3d26018f-e798-4b81-bdb9-357b6b5862ab)).
- (b) arXiv **2007.07337** is Schlecht's "Allpass Feedback Delay Networks", not a velvet-noise FDN ([arXiv](https://arxiv.org/abs/2007.07337)). The velvet-noise FDN is Fagerström et al., DAFx-20 ([PDF](https://acris.aalto.fi/ws/portalfiles/portal/52251303/DAFx2020_paper_23.pdf)).
- (c) The 2007 velvet-noise paper is cited as "Karjalainen and Järveläinen" by Välimäki et al. 2017 ([MDPI](https://www.mdpi.com/2076-3417/7/5/483)).
- (d) I found no arXiv version of Götz et al.'s common-slope journal paper ([FAU CRIS](https://cris.fau.de/publications/313576408)).

---

## 1. Classic structures: Schroeder (1961/62), Moorer (1979), Gerzon, Stautner & Puckette (1982), nested allpass (Gardner), Dattorro (1997), digital waveguide networks (Smith 1985)

### Takeaway
The classic designs already contain every primitive of a modern late-reverb engine: delay lines, lossless (orthogonal or unitary) cross-coupling, damping inside the loop, allpass diffusion, multi-tap decorrelated outputs and slow modulation. Each one alone falls short of a high-end product. Schroeder is too sparse and colored. Moorer has no per-frequency decay control. Stautner & Puckette are not always stable. Dattorro's plate is tuned by ear at 29.761 kHz. FDN theory (Section 2) is the framework that makes these primitives provable.

### Cited Findings
- [ESTABLISHED] Feedback comb: H(z) = z^-M / (1 − g z^-M). Each pass attenuates by −20·log10(g) dB, so with loop delay τ seconds, T60 = 3τ / (−log10 g), i.e. g = 10^(−3τ/T60). Griesinger presents this using Schroeder's 1962 figure. JOS gives the per-sample form G = 10^(−3/N60). — [Griesinger 1989](https://freeverb3-vst.sourceforge.io/doc/10.1.1.72.5367.pdf); [JOS PASP, Achieving Desired Reverberation Times](https://ccrma.stanford.edu/~jos/pasp/Achieving_Desired_Reverberation_Times.html)
- [PAPER: Schroeder 1962 via JOS] The Schroeder reverberator is a series of allpass "diffusers", a parallel bank of feedback combs, and an output mixing matrix that gives uncorrelated channels.
  - Allpass sections give perceptually colorless high-density echoes only if their responses are short (about < 10 ms).
  - Suggested allpass delays: M_i·T ≈ 100 ms / 3^i for i = 0…4, mutually prime. The 100 ms base was chosen so that g = 0.708 gives T60 ≈ 2 s for i = 0.
  - Five allpasses give ≈ 810 echoes/s, close to the ≈ 1000/s target.
  - Combs: four, with delays of 30–45 ms. About 3–4 parallel combs are needed for 1 s of reverberation (a 0.04 s delay gives ≈ 4 peaks per 100 Hz).
  - Comb open-loop gain should not exceed ≈ 0.85 (−1.4 dB), to avoid excessive frequency-response fluctuation.
  - — [JOS PASP, Schroeder Reverberators](https://ccrma.stanford.edu/~jos/pasp/Schroeder_Reverberators.html)
- [PAPER: JOS] Chowning's JCREV (1972 MUS10 listing) uses 3 series allpasses + 4 parallel combs, tuned by ear for 25 kHz. SATREV is also designed for 25 kHz. STK (JCRev.cpp) and Faust (jcrev, satrev) implement them. — [JOS PASP, Example Schroeder Reverberators](https://ccrma.stanford.edu/~jos/pasp/Example_Schroeder_Reverberators.html)
- [PAPER] Bibliography:
  - Schroeder & Logan, "'Colorless' artificial reverberation," JAES 9(3):192–197, 1961 ([Griesinger 1989 reference list](https://freeverb3-vst.sourceforge.io/doc/10.1.1.72.5367.pdf)).
  - Schroeder, "Natural sounding artificial reverberation," JAES 10(3):219–223, 1962 ([McGill MUMT 618 notes](https://caml.music.mcgill.ca/~gary/618/week3/reverb.html)).
- [PAPER: Griesinger 1989] Pre-digital lessons from the BBC (Axon, Gilford, Shorter, 1950s):
  - A single recirculating delay is both too sparse (audible flutter) and strongly colored (only the comb teeth reverberate). Lengthening the delay raises modal density but lowers echo density.
  - Deriving feedback from several taps makes density grow over time, but amplitudes fluctuate wildly and the loop can oscillate. This led to the rule "feedback from a single tap".
  - Later BBC work (Spring & Gilford 1974) randomly switched or blended taps, or randomly moved tap positions, with more natural results.
  - Schroeder's key contribution: an allpass (a comb with a negative feed-forward path) has a flat steady-state response and, unlike combs, can be cascaded in series.
  - Parallel structures add echoes only linearly with the number of sections; series structures multiply them.
  - — [Griesinger 1989](https://freeverb3-vst.sourceforge.io/doc/10.1.1.72.5367.pdf); AES catalogue entry: [AES e-lib 5469](https://www.aes.org/e-lib/browse.cfm?elib=5469)
- [PAPER: Moorer 1979 via Griesinger and JOS]
  - Moorer put filtering into the comb loops, to simulate air absorption and smooth sharp reflections.
  - He added an FIR (tapped delay line) for discrete early reflections. Its output goes straight to the reverb output and some or all taps feed the parallel combs. Tap choice strongly affects quality.
  - JOS attributes the convention "early reflections ≈ first 100 ms" to Moorer, and suggests feeding the late reverberator from an earlier tap so it reaches full density in time.
  - Bibliography conflict: Computer Music Journal 3(2), 1979, pp. 13–28 ([Fagerström et al. 2020 references](https://acris.aalto.fi/ws/portalfiles/portal/52251303/DAFx2020_paper_23.pdf)) versus pp. 13–18 ([McGill page](https://caml.music.mcgill.ca/~gary/618/week3/reverb.html)).
  - — [Griesinger 1989](https://freeverb3-vst.sourceforge.io/doc/10.1.1.72.5367.pdf); [JOS PASP, Early Reflections](https://ccrma.stanford.edu/~jos/pasp/Early_Reflections.html)
- [PAPER: JOS] The lowpass-feedback comb (LBCF) used in Freeverb is LBCF(N,f,d) = z^-N / (1 − f·[(1−d)/(1 − d z^-1)]·z^-N). It reduces to a plain comb when d = 0. DC stability requires f < 1. — [JOS PASP, LBCF](https://ccrma.stanford.edu/~jos/pasp/Lowpass_Feedback_Comb_Filter.html)
- [PAPER: JOS on public-domain Freeverb] Freeverb (June 2000 version):
  - Per channel: 8 parallel LBCFs + 4 series Schroeder allpasses, 12 delay lines in total. Right-channel lengths are offset by "stereospread" = 23 samples.
  - Defaults: f = roomsize = 0.5·0.28 + 0.7 = 0.84; d = damp = 0.5·0.4 = 0.2.
  - The allpass coefficient is fixed at 0.5, which puts a floor under T60. The roomsize slider maximum of 1 maps to f = 0.98.
  - — [JOS PASP, Freeverb](https://ccrma.stanford.edu/~jos/pasp/Freeverb.html); [LBCF page](https://ccrma.stanford.edu/~jos/pasp/Lowpass_Feedback_Comb_Filter.html)
- [PAPER: Gerzon] Gerzon proposed an orthogonal-matrix-feedback reverberation unit. He observed that single combs sound poor but several cross-coupled combs can sound good ([JOS PASP, History of FDNs](https://ccrma.stanford.edu/~jos/pasp/History_FDNs_Artificial_Reverberation.html)).
  - Gerzon, "Synthetic stereo reverberation," Studio Sound 13:632–635 (1971) and 14:209–214 (1972) ([Griesinger 1989 refs](https://freeverb3-vst.sourceforge.io/doc/10.1.1.72.5367.pdf)).
  - Gerzon, "Unitary (energy-preserving) multichannel networks with feedback," Electronics Letters 12(11):278–279, 1976: feedback around a unitary network plus a suitably scaled direct path yields another unitary network, applied to reverberation units ([index entry](https://manuscript.isc.ac/Inventory/49/937711.htm)).
- [PAPER: Stautner & Puckette 1982 via JOS] Four-channel FDN with feedback matrix A = (g/√2)·[[0,1,1,0],[−1,0,0,−1],[1,0,0,−1],[0,1,−1,0]], a permuted, sign-modified 4×4 Hadamard matrix. The authors gave general stability conditions ([JOS History](https://ccrma.stanford.edu/~jos/pasp/History_FDNs_Artificial_Reverberation.html)). Griesinger notes that such multi-tap feedback designs are not always stable but build density more naturally. He says Stautner tamed resonances with time-varying delays and low feedback ([Griesinger 1989](https://freeverb3-vst.sourceforge.io/doc/10.1.1.72.5367.pdf)). A PDF of the original exists at [Columbia](https://www.ee.columbia.edu/~dpwe/e4896/papers/StautP82-reverb.pdf); I did not open it.
- [PAPER: Jot & Chaigne 1991] "Digital delay networks for designing artificial reverberators," AES 90th Convention, Paris, 19–22 Feb 1991, preprint 3030. It is a method to control decay (avoiding unnatural resonances) and compensate the frequency response. It applies to any recursive delay network with a unitary feedback matrix, so structure choice is decoupled from reverberation-time control. — [AES e-lib entry](https://aes2.org/publications/elibrary-page/?id=5663). JOS adds Jot's 1992 tonal-correction filter and the 1993 IRCAM spatialization work ([JOS History](https://ccrma.stanford.edu/~jos/pasp/History_FDNs_Artificial_Reverberation.html)).
- [PAPER: Smith 1985 via Griesinger and Dattorro] Digital waveguide networks (DWN):
  - Smith modelled reverberation as reflections inside multiply connected waveguides, which builds echo density while staying stable ([Griesinger 1989](https://freeverb3-vst.sourceforge.io/doc/10.1.1.72.5367.pdf)).
  - Dattorro notes that Smith made an entire reverberation network allpass by interconnecting lossless waveguides ([Dattorro 1997](https://ccrma.stanford.edu/~dattorro/EffectDesignPart1.pdf)).
  - The Rocchesso & Smith 1997 abstract says DWNs offer advantages similar to FDNs ([index](https://manuscript.isc.ac/Inventory/49/1288332.htm)).
  - Bibliographic details of the 1985 ICMC paper: unverified.
- [PAPER: nested allpass]
  - Any delay inside a stable allpass can be replaced by any stable allpass and the result stays a stable allpass. First-order nested allpasses are equivalent to lattice filters. Nesting is a standard way to raise allpass echo density ([JOS PASP, Nested Allpass Filters](https://ccrma.stanford.edu/~jos/pasp/Nested_Allpass_Filters_I.html)).
  - Gardner's practical room designs are in "Reverberation Algorithms," in Kahrs & Brandenburg (eds.), *Applications of DSP to Audio and Acoustics*, Kluwer (listed as 1997 on the [McGill page](https://caml.music.mcgill.ca/~gary/618/week3/reverb.html)). Not accessed.
  - Schlecht's allpass-FDN theory includes Gardner's nested allpass as a special case ([arXiv 2007.07337](https://arxiv.org/abs/2007.07337)).
- [PAPER: Dattorro 1997] "Effect Design Part 1: Reverberator and Other Filters," JAES 45(9), Sept. 1997; the reverb part is on pp. 661–665 of the scanned journal pages. — [PDF](https://ccrma.stanford.edu/~dattorro/EffectDesignPart1.pdf)
  - Topology: a "plate-class topology in the style of Griesinger". Input bandwidth lowpass, then predelay, then 4 input lattice-allpass diffusers, then a recirculating "figure-eight" tank of 4 allpass diffusers with delays, damping lowpasses and decay gains. Two tank allpass delays are modulated (nominal 672 and 908 samples + EXCURSION).
  - Output: an all-wet sum of 7 taps per channel, gain 0.6, mixed signs, taken from several tank nodes. The input is summed to mono, so the stereo image is synthetic.
  - Table 1 defaults: fs = 29,761 Hz; EXCURSION = 16 samples (maximum peak excursion of the delay modulation); decay = 0.50; decay diffusion 1 = 0.70; decay diffusion 2 = 0.50 (tied to decay as decay + 0.15, clamped to 0.25–0.50); input diffusion 1 = 0.750; input diffusion 2 = 0.625; bandwidth = 0.9995; damping = 0.0005.
  - Modulation in use: about 1 Hz, peak excursion ≈ 8 samples at ≈ 29.8 kHz, with a quadrature LFO for the modulated pair.
  - Diffusion coefficients: the optimum lies near |0.5|. Values near unity cause local buzzing, values above 1.0 are unstable, and negative values change the character but keep the allpass response. Presets were found by trial and error.
  - Memory: the network uses only ≈ 22K words at ≈ 30 kHz (excluding predelay). Schroeder's eigentone-density criterion would predict ≈ 88K. Dattorro concludes the criterion is not a hard and fast rule: eigentone density must be balanced against echo density.
  - Plate users want "instantaneous high-density reflections with smooth exponential decay" (plate class).
  - Freeze: decay coefficients ≈ 1 with damping off hold the sound indefinitely, but the looping becomes audible unless the sound metamorphoses. That is the job of the tank diffusers.
  - Fixed-point notes: magnitude truncation suppresses zero-input limit cycles in the lattices (noise floor 12–24 dB lower after the input stops) at the cost of 0–6 dB more THD+N.
  - Historical hardware: the Lexicon 224 (1979) had 16K words at 20 kHz, doubled shortly afterwards. The EMT-250 (US distribution from 1977) ran at 32 kHz with 8K words. Room emulation is convincing at 20–24 kHz sample rates.

### Inferences
- [HYPOTHESIS] Schroeder and Moorer remain useful as low-cost "vintage" voicings and as listening references, but their decay control is not frequency-accurate. Dattorro's plate shows that a well-diffused, modulated network with modest memory can beat naive "modal density" rules. ZYGOTE should borrow only its generic principles (input diffusion, in-loop allpass diffusion, slow quadrature or random modulation, multi-tap decorrelated outputs), not its topology, tuning or tap tables.
- [HYPOTHESIS] The BBC observation (multi-tap feedback is unstable unless controlled) is resolved by the orthogonal-matrix idea (Gerzon, then Stautner & Puckette, then Jot). The theory in Section 2 turns it into a design rule.

### Gaps
- Moorer's original numbers (comb delays, number and source of early-reflection taps) are unverified: the CMJ paper and the "Fifty years" review (Välimäki, Parker, Savioja, Smith, Abel, IEEE TASLP 20(5):1421–1448, 2012, per the [VFDN reference list](https://acris.aalto.fi/ws/portalfiles/portal/52251303/DAFx2020_paper_23.pdf)) were not accessible.
- Dattorro's tank delay lengths other than 672 and 908 are in a figure that was not machine-readable. I do not report them.
- Gardner's 1992 thesis, his 1998 chapter, and Smith's 1985 paper were not read.

---

## 2. FDN theory: lossless conditions, scattering and filter feedback matrices, allpass FDNs, time-varying matrices, matrix choice, delay-length selection, number of lines

### Takeaway
An FDN is lossless for every choice of delays exactly when its feedback matrix is unilossless: every irreducible component is diagonally similar to a unitary matrix, with unitary and unimodular-triangular matrices as special cases. Decay is then imposed by per-line attenuation proportional to line length. Recent variants mainly attack the FDN's weak point, slow echo-density build-up and coloration at low line counts:
- paraunitary filter or delay feedback matrices ("scattering"), which reach density up to ≈ 10× faster in mixing-time terms;
- velvet-noise input/output filters, where 16 lines can exceed the density of 32 lines;
- time-varying orthogonal matrices;
- optimized "tiny" FDNs.

### Cited Findings
- [PAPER: JOS] The basic FDN is a vector feedback comb: x(n) = Γ·Q·[x1(n−M1), …, xN(n−MN)]^T + u(n), y_i(n) = x_i(n−M_i), with Γ diagonal and Q orthogonal. In the z-domain, X = ΓQD(z)X + U, Y = D(z)X, with D(z) = diag(z^−M_i). — [JOS PASP, FDN](https://ccrma.stanford.edu/~jos/pasp/Feedback_Delay_Networks_FDN.html)
- [PAPER: Schlecht & Habets 2017, IEEE Trans. Signal Processing 65(6):1554–1564, doi 10.1109/TSP.2016.2637323] State-space form and the lossless theory. — [arXiv abs](https://arxiv.org/abs/1606.07729); [ar5iv full text](https://ar5iv.labs.arxiv.org/html/1606.07729); journal data from the [SMC 2020 reference list](https://acris.aalto.fi/ws/portalfiles/portal/52515500/Evaluation_of_accurate_artificial_reverberation_algorithm.pdf)
  - Equations: y(n) = Σ c_i s_i(n) + d·x(n), and s_i(n + m_i) = Σ_j a_ij s_j(n) + b_i x(n). Transfer function H(z) = c^T [D_m(z^−1) − A]^−1 b + d. System order 𝔑 = Σ m_j. Poles are the roots of p(z) = det[D_m(z^−1) − A].
  - Definitions: "lossless" means all poles are unimodular. A is "unilossless" if the FDN is lossless for every delay vector m.
  - Theorem 1: A is unilossless if and only if either (a) A is reducible and all its irreducible components are unilossless, or (b) there is a nonsingular diagonal E with A E A^H = E (diagonal similarity to a unitary matrix).
  - Special cases: unitary ⇒ unilossless; triangular with unimodular diagonal ⇒ unilossless; diagonal similarity preserves the property.
  - Unimodular eigenvalues are necessary, but sufficient only when all delays are equal (which gives unnatural reverb). The paper gives a 2×2 counterexample with unimodular eigenvalues and independent eigenvectors that is not lossless for one delay ordering.
  - The earlier Rocchesso & Smith claim (unimodular eigenvalues plus independent eigenvectors suffice) has a flawed proof (Appendix A).
  - Absorbent allpass FDN matrices (Dahl & Jot) are diagonally similar to unitary when all |g_i| ≤ 1.
  - Computing the poles of FDNs with long delays is numerically intractable.
- [PAPER: Prawda, Välimäki, Serafin, SMC 2020] Practical reading: FDN stability is achieved when the matrix is unilossless, meaning no energy is lost for any delays when no attenuation is present. — [PDF](https://acris.aalto.fi/ws/portalfiles/portal/52515500/Evaluation_of_accurate_artificial_reverberation_algorithm.pdf)
- [PAPER: Rocchesso & Smith 1997] "Circulant and elliptic feedback delay networks for artificial reverberation," IEEE Trans. Speech Audio Process. 5(1):51–63, doi 10.1109/89.554269. Circulant feedback matrices are efficient to implement and allow control of time and frequency behavior (partial abstract). — [index entry](https://manuscript.isc.ac/Inventory/49/1288332.htm); PDF (not opened): [univr.it](https://www.di.univr.it/documenti/ArticoloRivista/allegato/allegato574545.pdf)
- [ESTABLISHED] A circulant matrix is diagonalized by the DFT. Its eigenvalues are the DFT of its first row. It is unitary if and only if all those DFT values have unit magnitude. Its matrix-vector product costs O(N log N) with an FFT.
- [PAPER: Schlecht & Habets 2017, IEEE/ACM TASLP 25(2):374–383, doi 10.1109/TASLP.2016.2635027] "Feedback delay networks: echo density and mixing time" (abstract level). Echo density of an FDN impulse response follows a polynomial whose coefficients are set by the delay lengths. Mixing time can be predicted from echo density. A target mixing time is reached by choosing a suitable mean delay length (verified by Monte Carlo). — [FAU CRIS](https://cris.fau.de/publications/212159278); [Fraunhofer](https://publica.fraunhofer.de/handle/publica/247235)
- [PAPER: Schlecht & Habets, WASPAA 2019, pp. 150–154] "Dense reverberation with delay feedback matrices": each matrix entry is a gain plus a delay. Echo density grows significantly faster, at the cost of non-uniform modal decays (abstract level). — [FAU CRIS](https://cris.fau.de/publications/256927581); [AudioLabs resource](https://audiolabs-erlangen.de/resources/2019-WASPAA-DFM-FDN)
- [PAPER: Schlecht & Habets, "Scattering in Feedback Delay Networks", arXiv 1912.08888; published in IEEE/ACM TASLP 2020 per [FAU CRIS](https://cris.fau.de/publications/240995574), volume and pages unverified] — [arXiv](https://arxiv.org/abs/1912.08888); [ar5iv](https://ar5iv.labs.arxiv.org/html/1912.08888)
  - Filter feedback matrix (FFM): A(z) = A0 + z^−1 A1 + … + z^−L A_L, and H(z) = c^T [D_m(z^−1) − A(z)]^−1 b + d. The network is lossless if A(z) is **paraunitary** (A(z^−1)^H A(z) = I). Paraunitary matrices are closed under multiplication.
  - Factorization: A(z) = D_{mK}(z)·U_K ⋯ U_2·D_{m1}(z)·U_1·D_{m0}(z), with unitary U_k and integer delay vectors m_k.
  - Dense construction: m_1 = [0, 1, …, N−1], m_k = L_{k−1}·m_1, L_k = N^k. A Hadamard variant gives equal-magnitude entries.
  - Velvet feedback matrix (VFM): Hadamard-based and sparse. With pulse density δ (pulses per sample per filter), choose m_1 ∈ [0, (N−1)/δ] and L_k = ⌈N^k/δ⌉. Example: N = 4, K = 2, δ = 1/30 gives 16 pulses per entry. Filter lengths are ≈ 30, 120, 480, 1920 for K = 0…3.
  - Mixing time (Monte Carlo, main delays 1000–8000 samples): a delay feedback matrix (DFM) shortens it by about 2×, EBFM by about 5×, VFM and RDFM by about 10×. The baseline is stated inconsistently in the paper (SFM-16 in the text, SFM-4 in a caption).
  - Cost: K stages need 2KN delay read/write operations and KN² multiplications in general. A Hadamard stage costs N·log N additions. The VFM needs only N multiplications in total.
  - Decay accuracy (N = 4, VFM with δ = 1/30, T60 = 5 s, system order ≈ 10,000, main delays 1000–5000): maximum T60 error below 0%, 2%, 8% and 20% for K = 0, 1, 2, 3, judged against a 5% JND. Longer filters widen the spread of modal decay times.
  - Attenuation is lumped: |Γ(e^jω)| = diag(γ(ω)^{m + τ_L(ω) + τ_R(ω)}), with left and right delay vectors fitted to the FFM group delay τ_A(ω) = d(arg A)/dω. This is exact for a DFM. In the frequency-independent case it is exact if each U_k is pre-multiplied by diag(γ^{m_k}).
  - FFMs can also emulate scattering from non-specular reflections.
- [PAPER: Schlecht 2021, IEEE TSP, doi 10.1109/TSP.2021.3053507] "Allpass Feedback Delay Networks" characterizes "uniallpass" FDNs (allpass for any delays). It solves the completion problem: given a feedback matrix, find the remaining gains that make the FDN allpass. Matrices with homogeneous decay of all modes are especially useful. The theory covers Schroeder's series allpass, Gardner's nested allpass and Poletti's unitary reverberator. — [arXiv 2007.07337](https://arxiv.org/abs/2007.07337)
- [PAPER: Fagerström, Alary, Schlecht, Välimäki, DAFx-20] Velvet-noise FDN (VFDN): the input and output gains b_i, c_i are replaced by short sparse velvet-noise filters. — [PDF](https://acris.aalto.fi/ws/portalfiles/portal/52251303/DAFx2020_paper_23.pdf); [FAU abstract](https://cris.fau.de/publications/313583863)
  - Result: VFDN16 exceeds the echo density of a conventional FDN32 (half the lines) and saves 35% (optimized decaying sequences, OVN15) or 52% (non-decaying, VN15) of operations against FDN32. The cost comparison uses 4th-order attenuation filters (2nd-order low shelf + 2nd-order high shelf + mid gain).
  - FDN32 used prime delays from 839 to 2237 samples and random orthogonal matrices. FDN32 counts as sufficiently dense; FDN16 is "slightly too sparse".
  - The filters sit outside the loop, so they cannot affect the decay rate.
  - Splitting the pulses between input and output multiplies echoes by about M² (two 15-pulse filters give ≈ 225 pulses).
  - Sequences: OVN15/OVN30 are 30 ms long; VN15 is 10 ms with 15 pulses. 30 ms non-decaying sequences smeared transients.
  - Coloration: least for OVN30 at the outputs only, most for random VN15, whose standard deviation stays < 1.5 dB. The coloration is constant, so it can be equalized.
  - A series of 7 Schroeder allpasses per output (630, 555, 442, 209, 140, 64, 1 samples, g = 0.7) gave similar density at equal cost but smeared transients.
  - A Hadamard matrix would reduce the baseline cost and so shrink VN's relative advantage.
- [PAPER: Fagerström et al. 2020, introduction] Shorter delays build echo density faster but can give a metallic timbre because modal density drops (citing Karjalainen & Järveläinen, "More about this reverberation science: Perceptually good late reverberation," AES 111th Conv. 2001, paper 5415). More lines raise density, and cost. — [PDF](https://acris.aalto.fi/ws/portalfiles/portal/52251303/DAFx2020_paper_23.pdf)
- [PAPER: JOS, Householder matrix] A_N = I_N − (2/N)·u·u^T with u = [1, …, 1]^T. — [JOS PASP, Householder](https://ccrma.stanford.edu/~jos/pasp/Householder_Feedback_Matrix.html)
  - Cost: 2N−1 additions and one multiply by 2/N (no multiply if N is a power of 2). The identity can be replaced by any permutation.
  - For N ≠ 2 every line feeds every other, which maximizes early echo density.
  - Only N = 4 is "balanced" (all entries ±1/2). For large N the diagonal dominates and the network tends toward decoupled parallel combs.
  - Jot's N = 16 design embeds A_4 blocks: A_16 = ½[A_4 −A_4 −A_4 −A_4; …]. An alternative replaces each line of an FDN(4) with a 4×4 Gerzon vector allpass.
- [PAPER: JOS, Hadamard matrix] H_2 = (1/√2)[[1,1],[1,−1]], with recursive embedding H_2N = (1/√2)[[H_N, H_N],[H_N, −H_N]]. It needs no multiplies in fixed point when the order is a power of 4. It is used in Faust's reverb_designer and reportedly in IRCAM's Spatialisateur. — [JOS PASP, Hadamard](https://ccrma.stanford.edu/~jos/pasp/Hadamard_Matrix.html)
- [PAPER: Rocchesso 1997] "Maximally diffusive yet efficient feedback delay networks for artificial reverberation," IEEE Signal Processing Letters 4(9):252–255, cited for Hadamard cost savings ([VFDN references](https://acris.aalto.fi/ws/portalfiles/portal/52251303/DAFx2020_paper_23.pdf)).
- [PAPER: SMC 2020] A common 16-line FDN uses a 16th-order Householder matrix built by recursive embedding of the 4th-order one, with delays randomized between 10 and 100 ms. — [PDF](https://acris.aalto.fi/ws/portalfiles/portal/52515500/Evaluation_of_accurate_artificial_reverberation_algorithm.pdf)
- [PAPER: JOS, delay lengths] — [Choice of Delay Lengths](https://ccrma.stanford.edu/~jos/pasp/Choice_Delay_Lengths.html); [Prime Power Delay-Line Lengths](https://ccrma.stanford.edu/~jos/pasp/Prime_Power_Delay_Line_Lengths.html)
  - Choose lengths mutually prime (Schroeder) to maximize the time before the response repeats.
  - Too little mode density in any band is heard as "ringing tones" or uneven amplitude modulation.
  - Prime-power recipe: M̂_i = p_i^{m_i}, m_i = round(log M_i / log p_i) (minimum 1), with the primes taken in natural order. The multiplicative error is bounded by p_i^(±1/2). Faust uses this to keep 16 lines variable and coprime.
- [PAPER: JOS, mode density] M = Σ M_i ≥ 0.15·T60·fs (attributed to Schroeder & Logan). The density is M/fs modes per Hz, and mode width is inversely proportional to T60. Example: fs = 50 kHz, T60 = 1 s gives M ≥ 7500. — [JOS PASP, Mode Density Requirement](https://ccrma.stanford.edu/~jos/pasp/Mode_Density_Requirement.html)
- [PAPER: Dattorro 1997; Blesser letter in Dattorro 1997] **Conflicting figure:** Dattorro and Blesser cite Schroeder as requiring an eigentone density approaching **3 per Hz** for colorless reverb. That is a constant, about 64K words for 10 kHz of bandwidth, far above the 0.15·T60 modes/Hz above. Dattorro's own network works with ≈ 22K words. — [PDF](https://ccrma.stanford.edu/~dattorro/EffectDesignPart1.pdf)
- [PAPER: JOS, mean free path] d̄ = 4V/S (V volume, S surface area). The mean delay length is set to d̄/(c·T_s), treated as a **lower bound**, under the diffuse-field assumption. — [JOS PASP, Mean Free Path](https://ccrma.stanford.edu/~jos/pasp/Mean_Free_Path.html)
- [PAPER: Griesinger 1989] Modal density is proportional to total memory: with 100 ms of memory, reverberant frequencies are at least 10 Hz apart. Making a 2 s reverb from only 100 ms of total delay forces coefficients close to 1, which causes obvious repetition and coloration. Use up to 0.5 s of memory for standard halls and rooms; up to 2 s helps. Early Lexicon work found about 100 taps adequate at 8 kHz bandwidth. Some coefficients need only 3 bits plus sign. — [PDF](https://freeverb3-vst.sourceforge.io/doc/10.1.1.72.5367.pdf)
- [PAPER: Dal Santo, Prawda, Schlecht, Välimäki 2025, EURASIP JASMP, arXiv 2402.11216] "Optimizing tiny colorless feedback delay networks": a differentiable FDN learns gains and the feedback matrix to maximize spectral flatness while penalizing sparseness, so that a network with as few as **4 delay lines** stays dense. Coloration is worse with fewer lines. A subjective test confirmed reduced coloration (abstract level). — [arXiv](https://arxiv.org/abs/2402.11216v4)

### Inferences
- [HYPOTHESIS] N = 16 with a structured unitary matrix is the cost/quality sweet spot for a plugin. A Hadamard of order 16 = 4² needs only additions, and its scaling (1/4) is exact in binary floating point. Use a K = 1 scattering stage or velvet-noise I/O filters to get N = 32-like density, rather than paying for 32 attenuation filters.
- [HYPOTHESIS] Because unitary implies unilossless, any product of Hadamard, signed-permutation and Givens-rotation matrices is safe for every delay set. Where the matrix varies in time, the same holds instant by instant (see Section 4). Avoid "design by eigenvalues" for non-unitary matrices, since Schlecht & Habets show that eigenvalue criteria fail.
- [HYPOTHESIS] Use the mean-free-path rule for the mean delay (size feel), coprime spreading for flutter and repetition, and the 0.15·T60·fs rule as a minimum check. Above that, modulation and scattering (Section 6) handle residual modal sparseness for very long or infinite decays.

### Gaps
- The full text of the echo density/mixing time paper was not read, so the polynomial order and coefficients are unverified.
- No perceptual study directly comparing 8-, 16- and 32-line FDNs was found, beyond echo-density comparisons and the tiny-FDN optimization study.
- The elliptic-FDN content of Rocchesso & Smith was not read.

---

## 3. Frequency-dependent decay: per-line attenuation, filter designs, accuracy, cost, phase

### Takeaway
For homogeneous decay each line i needs |G_i(e^jω)| = γ(ω)^{m_i}, with γ_dB(ω) = −60/(fs·T60(ω)), equivalently g_i(ω) = 10^(−3·m_i/(fs·T60(ω))).
- First-order designs (Jot) control only DC and Nyquist.
- Accurate multiband control uses (proportional) graphic-EQ attenuation filters. Their dB errors propagate **nonlinearly** into T60 errors, which calls for weighted or NLLS gain optimization.
- The current state of the art is the two-stage filter: a low-order prefilter plus an octave or third-octave GEQ.
- The accuracy target is the ≈ 5% T60 JND, which published systems still exceed at the band extremes.

### Cited Findings
- [PAPER: JOS] The damping substitution z^−1 → G(z)·z^−1 with |G| ≤ 1 gives a per-sample attenuation G(e^jωT) = 10^(−3/N60(ω)) = e^(−T/τ(ω)), with T60 = 3·ln(10)·τ ≈ 6.91·τ. The approximation 1 − 6.91/N60 holds for N60 ≫ 7. The lossless prototype's poles are moved slightly inside the unit circle, with high-frequency poles damped more (air absorption); JOS attributes this idea to Moorer. — [JOS PASP](https://ccrma.stanford.edu/~jos/pasp/Achieving_Desired_Reverberation_Times.html)
- [PAPER: SMC 2020; Scattering paper] Target gain per sample γ_dB(ω) = −60/(fs·T60(ω)). The filter for a line of L samples is A_dB(ω) = L·γ_dB(ω), placed at the start or end of each line. — [SMC 2020](https://acris.aalto.fi/ws/portalfiles/portal/52515500/Evaluation_of_accurate_artificial_reverberation_algorithm.pdf); [ar5iv 1912.08888](https://ar5iv.labs.arxiv.org/html/1912.08888)
- [PAPER: JOS, first-order delay filter] H_i(z) = g_i/(1 − p_i z^−1), with:
  - g_i/(1−p_i) = 10^(−3·M_i·T/t60(0)) = R0^{M_i}, and g_i/(1+p_i) = 10^(−3·M_i·T/t60(π/T)) = Rπ^{M_i};
  - solution p_i = (R0^{M_i} − Rπ^{M_i})/(R0^{M_i} + Rπ^{M_i}) and g_i = 2·R0^{M_i}·Rπ^{M_i}/(R0^{M_i} + Rπ^{M_i});
  - approximation R_ω^{M_i} ≈ 1 − 6.91·M_i/n60(ω), reported to work well in practice.
  - — [JOS PASP](https://ccrma.stanford.edu/~jos/pasp/First_Order_Delay_Filter_Design.html)
- [PAPER: JOS citing Jot] Orthogonalized first-order design: H_i(z) = g′_i·(1−p_i)/(1 − p_i z^−1), with g′_i = 10^(−3·M_i·T/t60(0)), p_i = (ln10/4)·log10(g_i)·(1 − 1/α²) and α = t60(π/T)/t60(0). — [JOS PASP](https://ccrma.stanford.edu/~jos/pasp/Orthogonalized_First_Order_Delay_Filter_Design.html)
- [PAPER: JOS citing Jot] Tonal correction: E(z) = (1 − b·z^−1)/(1 − b) with b = (1−α)/(1+α), placed in series with the FDN. Rationale: halving a mode's decay time halves its energy contribution, so E(z) equalizes modal energy regardless of band T60. — [JOS PASP](https://ccrma.stanford.edu/~jos/pasp/Tonal_Correction_Filter.html)
- [PAPER: Schlecht & Habets, DAFx-17, Edinburgh, pp. 337–344] The filter's approximation error propagates nonlinearly into T60 and can cause large deviations from the target. For a proportional graphic equalizer they propose a nonlinear least-squares gain solution, with improved accuracy shown by Monte Carlo simulation (abstract level). — [Fraunhofer](https://publica.fraunhofer.de/entities/publication/3d26018f-e798-4b81-bdb9-357b6b5862ab); [DAFx archive](https://dafx.de/paper-archive/details/u4PbCcuhw94HZf0EWOML-g); pages from the [SMC 2020 refs](https://acris.aalto.fi/ws/portalfiles/portal/52515500/Evaluation_of_accurate_artificial_reverberation_algorithm.pdf)
- [PAPER: Prawda, Schlecht, Välimäki, DAFx-19, Birmingham, pp. 299–306] They use an accurate graphic EQ as the attenuation filter: a modified octave cascade GEQ plus a high shelf at the top of the band. Gains are optimized with a weighting function that accounts for nonlinear error propagation from magnitude response to T60. Motivation: a T60 error of 5% can be audible. Author order follows the SMC 2020 reference list (the FAU record orders the authors differently). — [FAU CRIS](https://cris.fau.de/publications/313585092); [DAFx archive](https://dafx.de/paper-archive/details/JbPmKKJc3yrN_fd36-MBoQ)
- [PAPER: Prawda, Välimäki, Serafin, SMC 2020, pp. 247–254, CC BY] Evaluation of the DAFx-19 design. — [PDF](https://acris.aalto.fi/ws/portalfiles/portal/52515500/Evaluation_of_accurate_artificial_reverberation_algorithm.pdf)
  - Setup: 16 lines, Householder16, delays random in 10–100 ms. Cascade GEQ with **10 octave bands from 31.5 Hz to 16 kHz**. Band gains are first raised by their median and then scaled down by the same amount (g0 = median). A **first-order high shelf** above 16 kHz has its gain equal to the top band and its crossover fixed at **20.2 kHz**.
  - Accuracy: errors are largest at 8–16 kHz (the synthesis is too long) and also notable at 31.5 Hz. The 5% JND is exceeded in many bands; results are best for medium and long reverbs.
  - Limits: the GEQ works best within **±12 dB**, a range exceeded when long delays approximate short reverbs. The shelf adds ripple.
  - Listening test (12 participants, 10 analysed): "no" or "slight" difference in 79% of answers for reverberance, 75% for clarity and 78% for distance. Coloration was the least conclusive quality.
- [PAPER: via Välimäki & Rämö 2019 and others; SPL paper not accessed] The accurate cascade graphic equalizer (ACGE, Välimäki & Liski, IEEE SPL 2017) uses one modified Orfanidis biquad per band. Liski & Välimäki's DAFx-17 paper "The quest for the best graphic equalizer" extends it to third-octave bands. A 2024 paper states that such one-biquad-per-band designs typically have about 24 dB of dynamic range. — [DAFx archive (Quest)](https://dafx.de/paper-archive/details/Ycir51R86FWcfPNqrjV2kQ); [Aalto PDF citing ACGE](https://acris.aalto.fi/ws/portalfiles/portal/40860405/V_lim_ki_Neurally_Controlle_Graphic_Equalizer.08809819_1.pdf); the 24 dB remark comes from a search-result summary that attributes it to Schlecht, Sinjanakhom & Välimäki (2024). I could not confirm which document it comes from, so treat it as **unverified**.
- [PAPER: Välimäki, Prawda, Schlecht 2024, IEEE SPL 31:391–395, doi 10.1109/LSP.2024.3352510] Two-stage attenuation filter: a low-order prefilter sets the overall shape and the decay at both band edges; an equalizer (for example third-octave) then fine-tunes. The authors report it as more accurate and robust than earlier methods. Companion code exists, with an unknown license. — [Aalto](https://aaltodoc.aalto.fi/items/dace8393-e264-488b-ae80-df1cd83724ef); [FAU](https://cris.fau.de/publications/320208579); [GitHub](https://github.com/KPrawda/Two_stage_filter)
- [PAPER: Fagerström et al. 2020] The practical low-order choice is a 4th-order filter (2nd-order low shelf, 2nd-order high shelf, mid gain). High-order filters raise per-line cost, so using fewer lines frees budget for more accurate filters. — [PDF](https://acris.aalto.fi/ws/portalfiles/portal/52251303/DAFx2020_paper_23.pdf)
- [PAPER: Schlecht & Habets, Scattering] When the loop contains frequency-dependent delays (FFMs, allpasses), attenuation must use the effective path length: |Γ| = γ^{m + τ_L(ω) + τ_R(ω)}. — [ar5iv](https://ar5iv.labs.arxiv.org/html/1912.08888)
- [PAPER: Fagerström, Schlecht, Välimäki 2024, JAES] A dark-velvet-noise model with non-exponential decay fits frequency-dependent decay with a mean T60 error of 4% (maximum 8%), using about 50% fewer coloration filters than the earlier filtered-velvet-noise method. — [arXiv 2403.20090](https://arxiv.org/abs/2403.20090)
- [PAPER: JOS] Zita-Rev1 (FOSS, by Fons Adriaensen) puts a Schroeder allpass comb with coefficients ±0.6 in series with each delay line. JOS compares it with an 8th-order FDN; it has dedicated delay-line filters (not read). — [JOS PASP, Zita-Rev1](https://ccrma.stanford.edu/~jos/pasp/Zita_Rev1.html)

### Inferences
- [HYPOTHESIS] Phase: IIR attenuation filters add group delay τ_G(ω), so the effective loop length is m_i + τ_G(ω) and T60 is scaled by about (m_i + τ_G)/m_i. For m_i ≥ 1000 samples and τ_G of a few to tens of samples this is roughly ≤ 1–3%, but narrow low-frequency bands can be worse. Correct it by designing to γ^{m_i + τ_G(ω)} with one or two iterations, the same idea as the lumped group-delay compensation of the scattering paper.
- [HYPOTHESIS] (computed here) The per-pass attenuation can be large. With m = 4800 samples at 48 kHz (100 ms) and T60(16 kHz) = 0.3 s, a line needs −60·0.1/0.3 = −20 dB per pass. That exceeds the ±12 dB comfort zone reported for cascade GEQs, which justifies the two-stage approach: a shelf prefilter carries the bulk and the GEQ only fine-tunes.
- [HYPOTHESIS] Generalized tonal correction: modal energy is proportional to decay time (JOS's halving argument), so an output EQ with gain_dB(ω) = −10·log10(T60(ω)/T60_ref) flattens the initial wet spectrum for any T60 curve. Jot's one-zero E(z) is its first-order special case.

### Gaps
- The DAFx-17 and DAFx-19 full texts were unreachable (dafx.de timed out). Exact error statistics (maximum and mean T60 error), the number of bands in DAFx-17 and the weighting function are unverified.
- No published CPU comparison of first-order, 4th-order, GEQ and two-stage attenuation inside a full FDN was found, beyond the VFDN cost table.

---

## 4. Stability: lossless matrix with per-line gains below 1, parameter changes during playback, time-varying FDNs, numerical issues

### Takeaway
A unilossless matrix with per-line attenuation strictly below 1 at all frequencies gives a stable FDN.
- Time-varying **orthogonal** matrices keep the network lossless at every instant.
- Time-varying **delays** make decay control imprecise.
- Time-varying **in-loop allpasses** lose the stability guarantee.

Numerically, the risks are fixed-point limit cycles, floating-point denormals and NaNs, and slow energy drift in freeze.

### Cited Findings
- [PAPER: JOS; Fagerström 2020; SMC 2020] An orthogonal matrix gives a lossless prototype, and decay is set by per-line gains or filters computed from each line length. — [JOS FDN](https://ccrma.stanford.edu/~jos/pasp/Feedback_Delay_Networks_FDN.html); [VFDN](https://acris.aalto.fi/ws/portalfiles/portal/52251303/DAFx2020_paper_23.pdf)
- [PAPER: Schlecht & Habets 2017] Eigenvalues of A inside or on the unit circle do not by themselves guarantee a stable or lossless FDN for arbitrary delays; the paper gives counterexamples. Pole computation is numerically intractable for long delays, so stability must be ensured structurally, not checked by root-finding. — [ar5iv](https://ar5iv.labs.arxiv.org/html/1606.07729)
- [PAPER: Fagerström et al. 2020, summarizing Schlecht & Habets 2015, JASA 138(3):1389–1398, doi 10.1121/1.4928394] Time-varying delay lines lead to imprecise decay-time control. An FDN with time-varying allpass filters is not guaranteed to be stable. A time-varying feedback matrix is less likely to cause artifacts and was found to improve the reverb tail. — [VFDN PDF](https://acris.aalto.fi/ws/portalfiles/portal/52251303/DAFx2020_paper_23.pdf); bibliographic data: [FAU CRIS](https://cris.fau.de/publications/212195437)
- [PAPER: Schlecht & Habets, AES Convention 2015, "Practical considerations of time-varying feedback delay networks"] The proposed orthogonal matrix modulation is compared with direct interpolation of matrix entries (search-snippet level). — [FAU CRIS](https://cris.fau.de/publications/212181278)
- [PAPER: Gerzon 1976, secondary citation] A later patent cites Gerzon for the conditions "feedback gain magnitude below 1, and the internal unitary network time-invariant". — [search-indexed patent US5671287](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/5671287) (not opened)
- [PAPER: Griesinger 1989] Multiple feedback taps (non-orthogonal coupling) can be unstable. The BBC adopted single-tap feedback because its coloration and stability are predictable. — [PDF](https://freeverb3-vst.sourceforge.io/doc/10.1.1.72.5367.pdf)
- [PAPER: Dattorro 1997] Lattice coefficient magnitudes above 1.0 are unstable, and both coefficients of a lattice must stay identical to keep it allpass. In fixed point, magnitude truncation suppresses zero-input limit cycles, and first-order lowpasses can only limit-cycle at DC. The LFO must update at the audio sample rate to avoid aliasing. Linear interpolation adds a time-varying lowpass ("unaccounted damping"); allpass interpolation avoids it. — [PDF](https://ccrma.stanford.edu/~dattorro/EffectDesignPart1.pdf)
- [PAPER: JOS, Freeverb] DC stability requires f < 1. The roomsize limit is 1.0714, so the UI maximum of 1 maps to f = 0.98. — [JOS PASP](https://ccrma.stanford.edu/~jos/pasp/Lowpass_Feedback_Comb_Filter.html)

### Inferences
- [HYPOTHESIS: my derivation, consistent with Schlecht & Habets 2015 as summarized above] **Energy (Lyapunov) argument for fixed delays.** Let E(n) be the total energy stored in all delay lines with zero input. At each sample the output vector s(n) leaves the lines and Γ·A(n)·s(n) enters them, so E(n+1) − E(n) = ‖Γ·A(n)·s(n)‖² − ‖s(n)‖² ≤ (g_max² − 1)·‖s(n)‖² ≤ 0, whenever ‖A(n)‖₂ ≤ 1 and |g_i| ≤ 1. Any sequence of orthogonal matrices, however fast it changes, therefore keeps the network non-expansive. With frequency-dependent filters, the same holds if every filter is passive (H∞ ≤ 1) and realized in a passive state form (for example a normalized lattice), since filter states store energy too. Verify by unit test (Section 9).
- [ESTABLISHED, triangle inequality] **Linearly interpolating** two orthogonal matrices gives ‖(1−t)A + tB‖₂ ≤ 1. The loop stays stable but is transiently *lossy*, a momentary dip in decay. This explains why orthogonal-preserving modulation beats entry-wise interpolation. The same argument shows that crossfading between two passive filters (for example "decay filter" and "bypass" when entering freeze) stays passive.
- [HYPOTHESIS] (computed here) **Modulated delays** pump energy by time compression and expansion. For sinusoidal modulation d(t) = D·sin(2πft), the read-rate deviation is bounded by 2πfD. Dattorro-like values (D = 8/29,761 s ≈ 0.27 ms, f = 1 Hz) give ≈ 1.7·10^−3. A per-line, per-pass gain g = 10^(−3m/(fs·T60)) with m = 2400 samples at 48 kHz and T60 = 60 s gives 1 − g ≈ 5.7·10^−3, so the margin holds even for very long decays. Only exact freeze (g = 1) needs special handling (Section 9).
- [HYPOTHESIS] Modulated allpasses inside the loop should use an **energy-preserving (rotation / normalized-lattice) form**, so each instant is orthogonal and the energy argument still applies. A two-multiplier lattice is allpass only for frozen coefficients.
- [ESTABLISHED practice] In floating point: flush denormals to zero (for example JUCE ScopedNoDenormals), sanitize NaN and Inf at the input and in the state (reset the network on detection), and clamp the T60 range. Prefer matrices whose scaling is exact in binary (Hadamard of order 4^k → 1/2^k; Householder with N a power of two → 2/N). This follows JOS's "no multiplies" remarks and limits rounding-driven energy drift in a lossless freeze (rounding drift itself: [HYPOTHESIS]).
- [HYPOTHESIS] Parameter changes during playback:
  - Gains and filters: smooth the *T60 targets* (control rate, then coefficient redesign) rather than raw coefficients, so every intermediate filter stays passive.
  - Delay lengths (Size): sweeping them continuously gives a Doppler pitch glide ("tape"); crossfading between two read taps gives a clean change.
  - Matrix: switch only along orthogonal paths (rotations).

### Gaps
- The JASA 2015 abstract and full text could not be retrieved (publisher redirect loop), so the exact modulation scheme, rates and perceptual figures are unverified.
- I found no published stability bound for audio-rate delay modulation inside an FDN. The bound above is my own estimate and needs simulation.

---

## 5. Echo density build-up and diffusion: input diffusers, allpasses in the loop, metallic ringing and flutter, velvet noise, modal reverberation

### Takeaway
Smoothness needs echo densities from ≈ 1000/s (Schroeder) up to ≥ 10,000/s for percussive material (Griesinger). One abstract-level source puts the noise-like threshold at ≈ 20,000/s (Huang & Abel). The density must be reached quickly and keep building. FDNs build it slowly, so designs add diffusion, and every tool has a cost:
- Series allpasses smear transients and can sound like a "machine shop" (Blesser).
- In-loop allpasses change the effective loop delay and can ring.
- Scattering spreads modal decay times.
- Velvet noise (sparse ±1) is the most efficient densifier and decorrelator.
- Modal reverberators allow per-mode control but are patent-encumbered.

### Cited Findings
- [PAPER: JOS] In rooms, echo density grows as t² and mode density as f². Early reflections are sparse; late reverb is best described statistically. — [JOS PASP](https://ccrma.stanford.edu/~jos/pasp/Perception_Echo_Density_Mode.html)
- [PAPER: Griesinger 1989] — [PDF](https://freeverb3-vst.sourceforge.io/doc/10.1.1.72.5367.pdf)
  - Thresholds: Schroeder's minimum is 1000 reflections/s. Removing graininess on clicks and percussion may need **up to 10,000 echoes/s or more**, and the higher the bandwidth, the higher the density needed.
  - Diffusion has side effects: a high-diffusion setting can suit one kind of music and a low one another.
  - Most algorithms neither raise density fast enough nor keep raising it during the decay. Natural reflections are smeared over more than 1 ms by rough surfaces.
  - Diagnostics:
    - count echoes within 20 dB of the largest one in a ≈ 20 ms sliding window;
    - autocorrelation of the click response after compensating the decay with a rising exponential, which reveals repetition;
    - sonograms of the compensated response;
    - per-mode T60, since the longest-lived modes leave a thin, metallic ending;
    - steady-state magnitude response, which shows gaps between modes.
- [PAPER: Abel & Huang 2006, AES 121st Convention, paper 6985] Normalized echo density (NED): the fraction of samples beyond one standard deviation in a sliding window, normalized by the Gaussian expectation (erfc(1/√2)). It is insensitive to EQ and level and correlates with perceived texture (abstract level). — [AES e-lib 13819](https://www.aes.org/e-lib/browse.cfm?elib=13819)
- [PAPER: Huang & Abel 2007, AES paper 7163; Huang, Abel, Terasawa, Berger 2008, abstract level via search, unverified] Perceived texture runs from "sputtery" at ≈ 100 echoes/s to smooth above ≈ 20,000/s, where it becomes indistinguishable from Gaussian noise. Listeners report breakpoints near NED ≈ 0.3 and 0.7. — [AES e-lib 14221](https://www.aes.org/e-lib/browse.cfm?elib=14221)
- [PAPER: Fagerström et al. 2020] Slow initial build-up is a known FDN limitation. Allpass chains smear transients. Echo density can be measured empirically (impulse counts) or with the sorted-density measure (Tukuljac et al., ICASSP 2019). — [PDF](https://acris.aalto.fi/ws/portalfiles/portal/52251303/DAFx2020_paper_23.pdf)
- [PAPER: Dattorro 1997] Input diffusers decorrelate the input ("signal-phase randomization"), which matters most for percussive sources. Tank diffusers hide the looping pattern. The optimum coefficient is near |0.5|. Long allpass responses can exceed the ear's integration time and be heard as discrete events rather than as an allpass. — [PDF](https://ccrma.stanford.edu/~dattorro/EffectDesignPart1.pdf)
- [PAPER: Blesser letter in Dattorro 1997] — [PDF](https://ccrma.stanford.edu/~dattorro/EffectDesignPart1.pdf)
  - Allpass structures are *perceptually* not colorless: white noise through many allpasses sounds like a "machine shop", because frequency regions bunch up in time.
  - The real value of allpasses is that every stage sees the same spectrum, so comb peaks do not align.
  - The EMT-250 emulated eigentone density by randomizing delay lines.
  - Real rooms' mode density grows with f², while electronic structures have constant density.
- [PAPER: JOS] Allpasses are colorless only if short (about < 10 ms); longer ones sound like combs. — [JOS PASP](https://ccrma.stanford.edu/~jos/pasp/Schroeder_Reverberators.html)
- [PAPER: Välimäki, Holm-Rasmussen, Alary, Lehtonen 2017, Applied Sciences 7(5):483] Velvet noise and filtered-velvet-noise reverb. — [MDPI](https://www.mdpi.com/2076-3417/7/5/483)
  - Definition: values −1, 0, +1 with one impulse per grid period T_d = fs/N_d (2205 pulses/s gives T_d = 20 samples at 44.1 kHz). Positions k(m) = round[m·T_d + r1(m)·(T_d − 1)], signs 2·round(r2(m)) − 1.
  - Smoothness: it sounds smoother than Gaussian noise even with 95% zeros. Karjalainen & Järveläinen 2007 (AES 30th Int. Conf.) found lowpass-filtered velvet noise (fc = 1.5 kHz) smoother than Gaussian noise even at **600 pulses/s**, the lowest density tested. Further perceptual data: Välimäki, Lehtonen & Takanen, IEEE TASLP 21:1481–1488, 2013.
  - Late-reverb synthesis: segment-wise 10th-order all-pole coloration filters, density decreasing from 100 to 40 pulses/s, and 4 smoothing Schroeder allpasses (225, 341, 441, 556 samples, a = 0.7).
  - Cost: 1 s of velvet noise at 44.1 kHz costs 2205 additions per sample, against 88,199 operations for a full FIR. For a 2 s RIR: direct convolution 176,401 FLOPs/sample, partitioned FFT 399, basic filtered velvet noise 627, advanced 453. Storage: 294 parameters (0.33% of the RIR).
  - Listening (ABX, 12 subjects): correctly identified in 86% of trials overall (drums 99%), with a mean difference rating of 3.1/5 ("small").
- [PAPER: Fagerström et al. 2020] Velvet-noise I/O filters in an FDN; details in Section 2. — [PDF](https://acris.aalto.fi/ws/portalfiles/portal/52251303/DAFx2020_paper_23.pdf)
- [PAPER: Abel, Coffin, Spratt 2014] "A modal architecture for artificial reverberation with application to room acoustics modeling," AES 137th Convention, paper 9208: modal analysis plus a modal-decomposition synthesis structure, with models of a medium-sized room and an electro-mechanical spring reverberator (abstract level). Later work describes it as a parallel bank of resonant filters matched to the system's modes (Abel & Werner, DAFx-15). — [AES e-lib 17531](https://www.aes.org/e-lib/browse.cfm?elib=17531); [DAFx-15 PDF](https://www.ntnu.edu/documents/1001201110/1266017954/DAFx-15_submission_72.pdf/6940422d-a958-4698-b861-4aea48a615ee)
- [PAPER/IP: patents, titles only; inventors, assignee, claims and expiry unverified because Google Patents returned HTTP 503] US 9,805,704 B1 "Method and system for artificial reverberation using modal decomposition"; US 10,019,980 B1 "Distortion and pitch processing using a modal reverberator architecture". — [Google Patents 9805704](https://patents.google.com/patent/US9805704); [Google Patents 10019980](https://patents.google.com/patent/US10019980)
- [PAPER: JOS] Feed the late reverberator from an earlier early-reflection tap so it has time to reach density. — [JOS PASP](https://ccrma.stanford.edu/~jos/pasp/Early_Reflections.html)

### Inferences
- [HYPOTHESIS] Use velvet-noise I/O filters (multiplier-free ±1 sequences of about 10 ms) for density in transparent models, and reserve allpass chains or in-loop allpasses for characterful plate or vintage models. This follows the transient-smearing results (VFDN) and Blesser's warning.
- [HYPOTHESIS] Per-model objective targets: NED ≥ 0.9 within the model's intended mixing time (for example ≤ 50 ms for plate and ambience, ≤ 150 ms for halls). Plus Griesinger's autocorrelation repetition test and a modal-decay-spread check.
- [HYPOTHESIS] A modal engine would add per-mode freeze and pitch effects, but given the patents above, ZYGOTE should achieve its goals with delay networks and velvet noise unless legal review clears modal synthesis.

### Gaps
- The Huang & Abel thresholds are abstract-level only.
- No source gives echo density as a function of time in milliseconds for each topology at matched cost.
- Patent claims and status are unverified (legal review needed).

---

## 6. Modulation: delay-length, allpass-coefficient and matrix modulation; depths, rates and artifacts

### Takeaway
Slow time variation breaks static modal ringing and audible repetition (Dattorro's "picket fence", JOS, Lexicon "Spin/Wander", BBC random taps). Its costs are pitch wobble (objectionable on piano), imprecise decay (delay modulation), extra lowpass damping (linear interpolation) and lost stability guarantees (allpass-coefficient modulation). Orthogonal feedback-matrix modulation stays lossless and is reported to cause fewer artifacts. Hard published numbers are scarce: Dattorro uses ≈ 1 Hz and ≈ 8 samples peak at 29.8 kHz (≈ 0.27 ms), with 16 samples as the maximum.

### Cited Findings
- [PAPER: JOS] Thermal convection makes real room delays vary over time. Time variation breaks up repetition in the late tail (citing Blesser, Smith, Dattorro). — [JOS PASP, Time-Varying Reverberators](https://ccrma.stanford.edu/~jos/pasp/Time_Varying_Reverberators.html)
- [PAPER: Dattorro 1997] — [PDF](https://ccrma.stanford.edu/~dattorro/EffectDesignPart1.pdf)
  - Values: two tank delays modulated at about 1 Hz with peak excursion ≈ 8 samples at ≈ 29.8 kHz (maximum EXCURSION 16), driven in quadrature.
  - Ideally every tank delay is modulated at a different rate and depth, so each needs less.
  - Modulation increases the effective number of resonances; it has no analogue in a real room except air currents or moving walls. It helps drums but can produce objectionable vibrato on piano.
  - Linear interpolation behaves as a time-varying lowpass. Allpass interpolation suits the microtonal pitch changes involved. The LFO must update at audio rate.
- [VENDOR DOC: Lexicon PCM92 and 960L manuals] "Spin" sets the speed of the reverb randomizer; "Wander" sets the maximum size of its random steps, expressed in milliseconds. Both add small random variations that continuously alter the reverb timbre for a more natural sound. — [PCM92 manual p. 45](https://www.manualslib.com/manual/258129/Lexicon-Pcm92.html?page=45); [960L manual p. 61](https://www.manualslib.com/manual/92398/Lexicon-960l.html?page=61)
- [LORE: Griesinger interview, Sound On Sound, March 2000] The Lexicon 480 surround card keeps a randomization similar to the original 480, so patterns change constantly and differ per speaker. Modulating reflection patterns too fast causes pitch artifacts. — [SOS](https://www.soundonsound.com/people/david-griesinger-lexicon-creating-reverb-algorithms-surround-sound)
- [PAPER: Griesinger 1989] BBC experiments with randomly varied tap positions gave significant improvements. — [PDF](https://freeverb3-vst.sourceforge.io/doc/10.1.1.72.5367.pdf)
- [PAPER, content not accessed; bibliographic data from the VFDN reference list]
  - Griesinger, "Improving room acoustics through time-variant synthetic reverberation," AES 90th Convention, Paris, 1991.
  - Frenette, "Reducing artificial reverberation algorithm requirements using time-variant feedback delay networks," M.S. thesis, Univ. of Miami, 2000.
  - Lokki & Hiipakka, "A time-variant reverberation algorithm for reverberation enhancement systems," DAFx-01, pp. 28–32.
  - Schlecht & Habets, JASA 2015 (time-varying feedback matrices).
  - — [VFDN PDF](https://acris.aalto.fi/ws/portalfiles/portal/52251303/DAFx2020_paper_23.pdf)
- [PAPER: Fagerström et al. 2020, summarizing Schlecht & Habets 2015] Delay modulation makes decay imprecise. Allpass modulation is not guaranteed stable. Matrix modulation causes fewer artifacts and improves the tail. — [VFDN PDF](https://acris.aalto.fi/ws/portalfiles/portal/52251303/DAFx2020_paper_23.pdf)
- [PAPER: Parker 2011, describing Välimäki, Parker, Abel 2010] The parametric spring model uses random delay-line modulation. In a downsampled structure, Parker replaced linear interpolation with low-order Lagrange interpolation to avoid unwanted filtering. — [PDF](https://acris.aalto.fi/ws/portalfiles/portal/13004391/art_10.1155_2011_646134.pdf)

### Inferences
- [HYPOTHESIS] (computed here) Sinusoidal delay modulation gives a peak pitch deviation of 1200·log2(1 + 2πfD) cents. Dattorro's ≈ 0.27 ms at 1 Hz gives ≈ 2.9 cents per pass; the 16-sample maximum (≈ 0.54 ms) gives ≈ 5.8 cents. Proposed tiers, with no JND data found to support them: transparent voice and piano ≤ 1–2 cents; general ≈ 3 cents; vintage or chorused 5–15 cents.
- [HYPOTHESIS] Use band-limited random-walk modulators (the Lexicon randomizer concept), decorrelated per line, rather than a single sine LFO. This avoids periodic beating and lowers the depth each line needs (Dattorro's distribution argument).
- [HYPOTHESIS] Default decorrelator: lossless matrix modulation through slowly varying Givens rotations, which keeps the delays fixed and so causes no Doppler effect. Delay modulation becomes an optional "character" control with high-quality interpolation (cubic Lagrange or Thiran allpass), and is never linear in freeze.

### Gaps
- The JASA 2015 modulation rates, depths and perceptual results were not retrieved.
- I found no published perceptual threshold for modulation depth in reverb tails.
- Valhalla DSP's posts on modulation could not be fetched (HTTP 403).

---

## 7. Multi-slope and evolving decays, freeze/infinite, shimmer, gated/reverse/nonlinear, plate and spring simulation

### Takeaway
- Multi-slope decays come from FDN line groups with different T60s coupled through a controllable orthogonal mixing matrix (grouped FDN), or from common-slope and dark-velvet-noise parametric models.
- Freeze is a lossless state with the input muted.
- Shimmer is a +1-octave pitch shifter inside a feedback loop with a long reverb.
- Gated and nonlinear reverbs are non-exponential envelopes: historically a compressed and gated room mic, then the AMS RMX16 "Nonlin" program.
- Reverse is either a rising envelope (causal, zero latency) or true time reversal (needs latency).
- Plates are simulated by finite-difference or modal physics or by dense algorithmic "tanks".
- Springs are simulated with dispersive "spectral delay" allpass chains in feedback loops, with patents to check.

### Cited Findings
- [PAPER: Das, Abel, Canfield-Dafilou, DAFx-20, "Delay network architectures for room and coupled space modeling"] Grouped FDN (GFDN): groups of delay lines share a target T60 response. — [DAFx archive](https://dafx.de/paper-archive/details/Q6ywQiLZJOJ_M741fIj3eQ)
- [PAPER: Das & Abel, JAES 2021] A GFDN for coupled rooms: group filters carry each room's T60s, and a mixing matrix controls how fast the rooms mix and how strongly they couple (test case: bedroom and bathroom). — [AES e-lib 21116](https://aes2.org/publications/elibrary-page/?id=21116)
- [PAPER: Das, Schlecht, De Sena, IEEE/ACM TASLP 2023] Frequency-dependent coupling between groups; paraunitary matrices emulate diffraction at the aperture connecting the rooms. — [FAU CRIS](https://cris.fau.de/publications/313577150)
- [PAPER: Das et al., differentiable GFDN, arXiv 2508.06686] Learns multi-slope late-reverb parameters directly from spatially distributed RIRs (abstract level). — [arXiv](https://arxiv.org/html/2508.06686v2)
- [PAPER: Götz, Schlecht, Pulkki, IEEE/ACM TASLP 31:3945–3957, 2023, doi 10.1109/TASLP.2023.3317572] Common-slope model: late reverb as a linear combination of exponential decays whose rates do not depend on position or direction, with position- and direction-dependent amplitudes (earlier ICA 2022 version for coupled rooms). Its major limitation is that it cannot model fade-in (Lee et al.). — [FAU CRIS](https://cris.fau.de/publications/313576408); [Lee et al. arXiv 2407.13242](https://arxiv.org/html/2407.13242v1)
- [PAPER: Fagerström, Schlecht, Välimäki 2024, JAES] Non-exponential dark-velvet-noise reverb: each pulse is assigned a filter from a dictionary according to probabilities fitted by NNLS. It supports gating, T60 modification, and separating spectral evolution from broadband decay. Mean T60 error 4% (maximum 8%), about 50% fewer coloration filters. — [arXiv 2403.20090](https://arxiv.org/abs/2403.20090)
- [PAPER: Griesinger 1989] — [PDF](https://freeverb3-vst.sourceforge.io/doc/10.1.1.72.5367.pdf)
  - Perceived reverberance during music is set by the **initial decay, from the peak to about −15 dB** ("running reverb"); Sabine T60 is secondary.
  - Some rooms have a longer RT late in the decay. Users value a *separately adjustable* stopped decay, especially a short one.
  - In halls, energy peaks 30–40 ms after the direct sound, and rescaling the echogram in time changes the apparent size.
  - Chambers and plates: very rapid density build-up followed by a smooth exponential decay; some metallic coloration is acceptable.
- [LORE: Griesinger, SOS 2000] Keep the reverb fairly flat out to about 150–160 ms before the exponential decay; a longer flat part suggests a larger space. Energy at 50–150 ms harms intelligibility; early energy below 50 ms adds distance without that cost. — [SOS](https://www.soundonsound.com/people/david-griesinger-lexicon-creating-reverb-algorithms-surround-sound)
- [PAPER: Dattorro 1997] Freeze: decay coefficients ≈ 1.0 with damping off hold the sound indefinitely. Without continuous transformation the looping is detectable, so diffusion and modulation are needed. — [PDF](https://ccrma.stanford.edu/~dattorro/EffectDesignPart1.pdf)
- [LORE/PRACTITIONER: Valhalla DSP blog 2010, search-snippet level only (site returned HTTP 403)] Shimmer:
  - Recipe: a feedback loop containing a pitch shifter set to +1 octave and a reverb with a fairly long decay. Not every Eno/Lanois track used the feedback configuration.
  - History: Eno and Lanois used the effect before U2's *The Unforgettable Fire* (1984), for example on *Apollo* (1983). The pitch shifter is usually identified as an AMS unit; an Eventide claim is unverified.
  - — [Valhalla: How it is made](https://valhalladsp.com/2010/05/11/enolanois-shimmer-sound-how-it-is-made/); [Valhalla: early examples](https://valhalladsp.com/?p=198)
- [VENDOR DOC] Eventide ShimmerVerb (2020) is marketed as an emulation of the Eno/Lanois sound. — [Synthtopia](https://www.synthtopia.com/content/2020/08/05/eventide-intros-eno-lanois-inspired-shimmerverb/)
- [LORE: press] Gated reverb was discovered at Townhouse Studios (London) during Peter Gabriel's 1980 album ("Intruder"). The SSL console's talkback/listen mic, with built-in compression and gating, was recorded, and the effect was then used on Phil Collins' "In the Air Tonight" (1981). Credit and dates are disputed: Sound On Sound credits Gabriel, Lillywhite and Padgham, and some sources say 1979. — [MusicRadar](https://www.musicradar.com/features/how-genesis-peter-gabriel-and-phil-collins-stumbled-upon-the-80s-gated-reverb-drum-sound); [Wikipedia](https://en.wikipedia.org/wiki/Gated_reverb); [SOS Q&A](https://www.soundonsound.com/sound-advice/q-how-do-set-gated-reverb)
- [LORE/VENDOR] The AMS RMX16 (1981) "Nonlin 2" preset digitally emulated a compressed and gated room mic. The RMX16 ROM also lists "Reverse 1" (Program 9) and "Reverse 2" (Program 10). Their internal algorithms are not publicly documented. — [Reverb.com](https://reverb.com/news/how-the-ams-rmx16-defined-a-generation-of-drum-sounds); [UA RMX16 manual](https://media.uaudio.com/support/manuals/dd/AMS%20RMX16%20Expanded%20Manual.pdf)
- [LORE: KVR forum] Reverse effects:
  - Offline: reverse the track, add reverb, reverse the result.
  - Some hardware is said to have faked reverse with a multi-tap delay of about 0.5 s in front of a short reverb.
  - Reverse delays alternate two buffers that fill and play back backwards.
  - None of this is documented by the manufacturers. — [KVR thread](https://www.kvraudio.com/forum/viewtopic.php?p=8711938)
- [PAPER: Bilbao 2007] "A digital plate reverberation algorithm," JAES 55(3):135–144: a full time-domain (finite-difference) simulation of plate vibration. Secondary sources say it targets the EMT 140, and that a later modal EMT 140 plugin exists (Ducceschi & Webb). — [AES e-lib 14153](https://www.aes.org/e-lib/browse.cfm?elib=14153); [Bilbao DAFx-10 PDF](https://ccrma.stanford.edu/~bilbao/dafx10/electro.pdf)
- [PAPER: Dattorro 1997, footnote] A physical plate is driven by one or two transducers, and each output is a sum of pickups at different plate locations. — [PDF](https://ccrma.stanford.edu/~dattorro/EffectDesignPart1.pdf)
- [PAPER: Parker 2011, EURASIP JASP Article 646134, CC BY] Spring reverb. — [PDF](https://acris.aalto.fi/ws/portalfiles/portal/13004391/art_10.1155_2011_646134.pdf)
  - Physics: proposed by Hammond in the 1940s; torsional waves. Propagation is highly dispersive, and one frequency can travel at several speeds.
  - The impulse response is two chirp series:
    - the main series exists only below the **transition frequency fC**, with maximum group delay at fC;
    - a wideband series is ≥ 30 dB weaker, with maximum group delay at low frequencies, decreasing with frequency.
  - fC is rarely above 5 kHz in real units.
  - Dispersion uses "spectral delay" filters: a first-order allpass with z^−1 replaced by z^−k (the stretch factor), cascaded M times.
  - Parametric model (Välimäki, Parker, Abel, JAES 58(7/8):547–562, 2010):
    - two parallel feedback delay structures: a low one with a lowpass at fC, and a wideband one;
    - random delay modulation, cross-coupling, EQ and pre-echoes, together about 10 multiplications per sample;
    - chain lengths M_low = 100 and M_high = 200.
  - Parker's savings: the low structure runs at fs/4, plus band-splitting ("chirp straightening") with an 8th-order Linkwitz–Riley crossover at fC/2 and a 4th-order one at fs/4. Cost drops to about **one third**. The wideband series could be dropped altogether, at some cost in realism.
- [PAPER] Related spring work:
  - Spectral delay filters: Välimäki, Abel, Smith, JAES 57(7/8):521–531, 2009.
  - Dispersive allpasses in a waveguide: Abel, Berners, Costello, Smith, AES 121st Convention, 2006.
  - Physical model: Bilbao & Parker, IEEE TASLP 18(4):799–808, 2010.
  - — [Parker 2011 references](https://acris.aalto.fi/ws/portalfiles/portal/13004391/art_10.1155_2011_646134.pdf)
- [PAPER/IP: patent, search-summary level, status unverified] US 8,391,504 B1, "Method and system for artificial reverberation employing dispersive delays" (Abel & Berners; Universal Audio), which models spring segments as dispersive waveguides. — [Google Patents](https://patents.google.com/patent/US8391504)

### Inferences
- [HYPOTHESIS] A two-group GFDN-style coupling, through an orthogonal block rotation with angle φ, gives a mathematically safe "Shape/Bloom" control: a fast early group and a slow late group, matching Griesinger's separation of running reverb (first 15 dB) and stopped decay.
- [HYPOTHESIS] Gated, nonlinear and causal-reverse modes are cleanest as **velvet-noise envelope convolution**: sparse, cheap, with an exactly specified envelope and optional dark-VN spectral evolution. A classic "studio gate" (FDN output through a gate or expander keyed from the input) can be offered as the historical voicing.
- [HYPOTHESIS] Shimmer must bound the pitch shifter's energy gain and the loop gain (see Section 9). Placing the shifter inside one recirculation path makes octave-up energy run into the shorter high-frequency T60, which fades it naturally.

### Gaps
- No primary AMS technical description of the Nonlin or Reverse algorithms.
- The exact Eno/Lanois device chain is unverified.
- Valhalla's shimmer posts were inaccessible beyond search snippets.
- Patent claims and expiry dates are unverified; legal review is required before shipping spring or modal emulations.

---

## 8. Practitioner design commentary (Griesinger, Blesser, Lexicon, Valhalla)

### Takeaway
Practitioners optimize for perception rather than physics:
- fast and continuing density build-up;
- uncorrelated stereo outputs at equal level and spectrum;
- control of the first ≈ 15 dB of decay and of the 50–150 ms energy;
- slow randomization;
- many diagnostic plots plus long listening;
- acceptance that the most sought-after units are somewhat colored.

### Cited Findings
- [PAPER: Griesinger 1989] — [PDF](https://freeverb3-vst.sourceforge.io/doc/10.1.1.72.5367.pdf); [AES entry](https://www.aes.org/e-lib/browse.cfm?elib=5469)
  - Exact emulation is impossible for two reasons: the complexity of real impulse responses, and above all the multitude of sources (each would need its own slowly changing IR). With only one or two inputs the device's timbre is always audible.
  - In 1989, real-time convolution needed about 2000 MIPS per second of IR at 44 kHz, and FFT block convolution implied latency of at least twice the reverb time.
  - Stereo outputs should be uncorrelated. Early reflections at 10–50 ms can muddy recordings.
  - Lexicon shapes the onset and spread of the diffuse reverb, and the first 15 dB of decay is vital.
  - Practitioners keep their details secret because algorithms are easy to copy.
- [PAPER: Dattorro 1997] Some of the most sought-after commercial reverbs are audibly colored, and many engineers prefer instant density over accurate room emulation. Blesser recalls that Schroeder told him the delay values were chosen without a mathematical basis. — [PDF](https://ccrma.stanford.edu/~dattorro/EffectDesignPart1.pdf)
- [LORE: Griesinger, SOS 2000] Design for intelligibility, distance and envelopment, each governed by a different time window: < 50 ms, 50–150 ms, and late. Late reverb should be uncorrelated between speakers but similar in level and spectrum. A single strong reflection reveals itself on percussion, whereas many reflections spread energy and reduce coloration. — [SOS](https://www.soundonsound.com/people/david-griesinger-lexicon-creating-reverb-algorithms-surround-sound)
- [VENDOR DOC: Lexicon] Spin and Wander parameters; see Section 6. — [PCM92 manual](https://www.manualslib.com/manual/258129/Lexicon-Pcm92.html?page=45)
- Valhalla DSP: the blog returned HTTP 403, so only the shimmer recipe (Section 7) is available from search snippets.

### Inferences
- [HYPOTHESIS] ZYGOTE's QA suite should combine Griesinger's diagnostics (density count, compensated autocorrelation, compensated sonogram, per-mode T60, steady-state response) with NED, per-band T60 from the EDC, EDT and inter-channel coherence. "Colorless" should be a selectable *style*, not assumed to be better.

### Gaps
- Valhalla's design posts, Griesinger's 1991 time-variant paper and Keith Barr's allpass-loop designs were not accessed.

---

## 9. Implications for ZYGOTE REVERB

### Takeaway
Proposed late-reverb core, provisionally the **ZYGOTE Scattering Delay Core (ZSDC)**:
- a **16-line paraunitary "scattering" FDN**: a K = 1 filter feedback matrix of Hadamard × short scatter delays × Hadamard, with **time-varying Givens rotations**;
- **velvet-noise input/output diffusion**;
- **two-stage per-line attenuation** with group-delay compensation, plus Jot-style **tonal correction**;
- an optional **two-group coupling** for multi-slope decays;
- dedicated modules for the spring (dispersive loops), for gated, reverse and nonlinear modes (a velvet-noise envelope engine), for shimmer (a bounded pitch-shift loop), and a **lossless freeze**.

Each block was chosen because its losslessness, decay accuracy or cost can be **proven or measured**. Honesty note: every block comes from published work (Schlecht & Habets, Fagerström et al., Välimäki/Prawda/Schlecht, Jot, Das & Abel). ZYGOTE's originality is the integration, parameterization and verification, and no single block should be marketed as a proprietary invention.

### Cited Findings
These are the constraints the proposal relies on; full details and sources are in Sections 2–7.
- Unitary ⇒ unilossless for any delays; eigenvalue tests are insufficient. — [PAPER: Schlecht & Habets 2017](https://ar5iv.labs.arxiv.org/html/1606.07729)
- Paraunitary FFMs A(z) = U2·D_q(z)·U1 are lossless. K = 1 adds ≤ ≈ 2% T60 error in their example, K = 2 ≤ ≈ 8%. Lumped attenuation uses the effective path length. — [PAPER: Schlecht & Habets 2020](https://ar5iv.labs.arxiv.org/html/1912.08888)
- Velvet-noise I/O filters: VFDN16 has more echo density than FDN32 while saving 35–52% of operations. Use 10 ms sequences; 30 ms non-decaying ones smear transients. — [PAPER: Fagerström et al. 2020](https://acris.aalto.fi/ws/portalfiles/portal/52251303/DAFx2020_paper_23.pdf)
- γ_dB = −60/(fs·T60). GEQs work best within ±12 dB. 10 octave bands plus a shelf at 20.2 kHz; JND 5%. The worst errors are at 8–16 kHz and 31.5 Hz. — [PAPER: SMC 2020](https://acris.aalto.fi/ws/portalfiles/portal/52515500/Evaluation_of_accurate_artificial_reverberation_algorithm.pdf)
- Two-stage attenuation filter: a low-order prefilter plus an equalizer. — [PAPER: Välimäki, Prawda, Schlecht 2024](https://aaltodoc.aalto.fi/items/dace8393-e264-488b-ae80-df1cd83724ef)
- A time-varying matrix keeps the network lossless with fewer artifacts; time-varying delays give imprecise decay; time-varying allpasses carry no guarantee. — [PAPER: via Fagerström et al. 2020](https://acris.aalto.fi/ws/portalfiles/portal/52251303/DAFx2020_paper_23.pdf)
- Mean free path 4V/S as a lower bound on mean delay; Σm ≥ 0.15·T60·fs; prime-power lengths; Jot's first-order and tonal-correction formulas. — [PAPER: JOS PASP](https://ccrma.stanford.edu/~jos/pasp/Mean_Free_Path.html)
- Modulation scale ≈ 1 Hz and ≈ 0.27 ms; prefer allpass over linear interpolation; freeze needs continuous transformation. — [PAPER: Dattorro 1997](https://ccrma.stanford.edu/~dattorro/EffectDesignPart1.pdf)
- Running reverb (first 15 dB) versus stopped decay; density ≥ 10,000/s for percussion; decorrelated outputs. — [PAPER: Griesinger 1989](https://freeverb3-vst.sourceforge.io/doc/10.1.1.72.5367.pdf)
- Grouped FDN for coupled spaces. — [PAPER: Das & Abel](https://aes2.org/publications/elibrary-page/?id=21116)
- Spring structures. — [PAPER: Parker 2011](https://acris.aalto.fi/ws/portalfiles/portal/13004391/art_10.1155_2011_646134.pdf)

### Inferences
All items in this section are **[HYPOTHESIS]**: design proposals to be implemented and **measured** before any quality claim.

**A. Core equations (per sample n; N = 16; channels c ∈ {L, R})**
1. Main-line outputs: a_i(n) = DL_i[n − m_i(n)], i = 1…16. m_i is fixed by default and fractional only if delay modulation is enabled.
2. Attenuation: ã_i = G_i ∗ a_i, with |G_i(e^jω)| = γ(ω)^{m_i + q̄ + τ_{G,i}(ω)} and γ(ω) = 10^(−3/(fs·T60(ω))), i.e. γ_dB = −60/(fs·T60).
3. Scatter stage 1: u(n) = H16 · R1(n) · ã(n). H16 is the order-16 Hadamard computed by a fast Walsh–Hadamard transform (64 additions, exact ×1/4). R1(n) is block-diagonal with 8 Givens rotations on disjoint index pairs.
4. Scatter delays: r_k(n) = u_k(n − q_k), k = 1…16, with q_k ∈ [0, Q]. The dense-construction form is q = π(0, 1, …, 15)·L_s (π a permutation, L_s = Q/15), following Schlecht & Habets' m_1 = [0…N−1]·L.
5. Scatter stage 2: w(n) = S · H16 · R2(n) · r(n), with S a fixed signed permutation that breaks symmetry.
6. Write: DL_i ← w_i(n) + Σ_c (b_{i,c} ∗ x_c)(n), where b_{i,c} are sparse velvet-noise filters.
7. Output: y_c(n) = E_c ∗ Σ_i (c_{c,i} ∗ a_i)(n). The c_{c,i} are velvet-noise filters; E_c is the tonal correction plus wet EQ; then width (M/S).

The transfer function is H(z) = C(z)^T·[D_m(z^−1) − A(z)·Γ(z)]^−1·B(z), with A(z) = S·H·R2·D_q(z)·H·R1. A(z) is a product of unitary and diagonal-delay matrices, hence paraunitary, so the prototype is lossless for any m and q (Schlecht & Habets 2017/2020). Equivalently, it is a 32-line FDN with the block feedback matrix [[0, S·H·R2],[H·R1, 0]], which is orthogonal.

**B. Why this topology**
- Each round trip passes two dense mixing stages, so echo density grows roughly as in a 32-line FDN for the cost of 16 attenuation filters.
- The scatter delays (0–2 ms) emulate surface scattering, in line with Griesinger's "reflections smeared over more than 1 ms" and the FFM paper's non-specular scattering.
- The Givens rotations make the matrix time-varying while staying orthogonal at every instant (Section 4 energy argument), with no Doppler effect.

Decay error introduced by the scatter delays: if the main filters use q̄ (the mean of q), the worst-case decay-rate error on a path is about (q_k − q̄)/(m_i + q̄) ≤ (Q/2)/m_min. With Q = 96 samples (2 ms at 48 kHz) and m_min = 1000 samples this is ≤ 4.8% (computed here). The path average is far smaller. To make it exact, put a cheap first-order filter |F_k| ≈ γ^{q_k} on each scatter line.

**C. Matrix and modulation**
- H16 via fast Walsh–Hadamard transform. R(n) uses angles θ_p(n) = θ_p0 + Θ·ξ_p(n), where ξ_p is band-limited random noise at 0.02–0.5 Hz, independent per pair and per stage.
- Update cos/sin per sample with a normalized recursive oscillator, or per block of 16–32 samples (piecewise-constant orthogonal matrices are still lossless).
- Cost: 2 × (32 multiplications + 16 additions).
- "Motion" macro: Θ from 0 to 0.3 rad.
- Optional delay modulation ("Chorus/Vintage") on 4–8 main lines: random walk, rate 0.1–2 Hz, depth D chosen from a target pitch deviation in cents via cents ≈ 1200·log2(1 + 2πfD). Interpolation by cubic Lagrange or Thiran allpass; linear interpolation is never used inside the loop in freeze.

**D. Delay design (sample-rate aware)**
- Mean main delay: m̄ = κ·(4V/S)/c·fs with κ ≥ 1, where Size maps to V/S.
- Spread: m_i log-spaced in [m̄/r, m̄·r] with r ≈ 1.5–2, then made coprime by prime-power rounding (JOS) or by choosing nearest distinct primes (as in VFDN), recomputed for each fs.
- Check Σm ≥ 0.15·T60·fs. If it fails, raise κ, or accept it for very long or infinite decays and rely on matrix modulation, with the shortfall shown in the developer view.
- Worked check (computed here): T60 = 3 s at 48 kHz needs Σm ≥ 21,600 samples (mean ≥ 1350 samples ≈ 28 ms). T60 = 10 s needs Σm ≥ 72,000 (mean ≈ 94 ms), which agrees with Griesinger's "up to 2 s of memory is useful".
- Mean-free-path examples (computed here, c = 343 m/s):
  - booth, 2×2×2.5 m: 4V/S ≈ 1.43 m → 4.2 ms;
  - room, 10×8×4 m: ≈ 4.21 m → 12.3 ms;
  - hall, 30×20×15 m: ≈ 13.3 m → 38.9 ms.

**E. Decay filters (quality tiers)**
- *Eco:* Jot's first-order filter (JOS formulas, DC and Nyquist T60) plus the one-zero E(z).
- *Standard:* 4th order per line (2nd-order low shelf, 2nd-order high shelf, mid gain), as in the VFDN setup, with editable crossovers.
- *Precision:* two-stage design. Stage 1 is a low-order shelf fitted to the band-edge decays, carrying the bulk attenuation, which can exceed −20 dB per pass at high frequencies. Stage 2 is a 10-band octave ACGE (optionally 31 bands), kept within ±12 dB, with gains from weighted NLLS (Schlecht & Habets 2017; Prawda et al. 2019) and the median-shift trick.
- In every tier: one or two iterations of group-delay compensation (τ_G); tonal correction gain_dB(ω) = −10·log10(T60(ω)/T60_ref); smoothing of the T60 targets at control rate, with coefficient sets crossfaded (passive by convexity).

**F. Diffusion**
- Input b_{i,c} and output c_{c,i}: 10 ms, 15-pulse ±1 velvet-noise sequences (≈ 1500 pulses/s), distinct for every line and channel and generated from a fixed seed so they are deterministic and reproducible. Scaling 1/√15 per filter and 1/√16 overall.
- "Diffusion" macro: 500–3000 pulses/s and 5–20 ms length. An "optimized VN" option (decaying, flatter spectrum) for low-coloration presets.
- Character option: first-order allpasses (g 0.5–0.7, Dattorro's |0.5| optimum) in the scatter path. Their group delay must be added to τ in the attenuation design.
- The early-reflection module (another workstream) feeds the core from an earlier tap (JOS).

**G. Stability and verification checklist (automated unit, integration and long-run tests)**
1. Orthogonality: max|AᵀA − I| < 1e−6 for H, S and every R(n) snapshot.
2. Passivity: max over ω of |G_i| ≤ 1 − ε on a 4096-point grid, for every preset and for random T60 curves. T60 clamped to 0.05–60 s; "∞" only through the freeze path.
3. Energy monotonicity: after an impulse with zero input, the block energy of all states never increases (no delay modulation), and stays bounded with modulation (growth below 0.01 dB per block).
4. T60 accuracy: Schroeder EDC per octave band (63 Hz–8 kHz). Error ≤ 5% in 125 Hz–4 kHz and ≤ 10% at the extremes, the SMC 2020 problem zones.
5. Density: NED ≥ 0.9 by the model's mixing-time target, plus Griesinger's 20 ms window count (echoes within 20 dB).
6. Coloration and repetition: autocorrelation of the decay-compensated tail (no peaks above a threshold), spread of modal decays, spectral flatness of the late tail.
7. Freeze drift: 10 minutes at 48 kHz, energy within ±0.5 dB, no NaN or Inf, no denormal slow-down.
8. Automation fuzz: random audio-rate automation of every parameter for one hour of audio; output bounded for bounded input.
9. Multi-rate: 44.1, 48, 96 and 192 kHz give matching T60 and spectra within tolerance.
10. CPU budget per instance with SIMD. Rough estimate (computed here) for the Standard tier, stereo: about 300–400 multiplications and 1300 additions per sample, about 80 M operations/s at 48 kHz.

**H. Model presets (initial ranges, to be tuned by listening and measurement)**
| Model | Core settings | Extra modules / notes |
|---|---|---|
| Room | m̄ 8–20 ms, T60 0.3–1.5 s, Q 0.5–1 ms, low motion | early reflections on |
| Hall | m̄ 30–80 ms, T60 1.5–4 s, bass ratio > 1, high-frequency damping | Shape (two-group) for running vs stopped decay |
| Chamber | m̄ 12–30 ms, bright T60, high VN density | fast build-up, smooth decay (Griesinger) |
| Plate | m̄ 8–25 ms, no early reflections, highest density, in-loop allpasses g 0.5–0.7, motion ≈ 3 cents | optional 1–4 stretched allpasses per line for bending-wave dispersion, with group-delay compensation |
| Spring-inspired | dedicated two-loop dispersive module (low and wideband chirp loops, M ≈ 100/200, fC 2–5 kHz, low loop at fs/4) | optional light FDN tail; **patent review (US 8,391,504)** |
| Ambience | m̄ 3–8 ms, T60 0.2–0.8 s, 2000–3000 pulses/s, minimal motion | energy concentrated below 50 ms (Griesinger) |
| Nonlinear | VN envelope engine: h(n) = e(n)·v(n), with flat, rising or decaying e(n) and hold 50–800 ms | dark-VN filter dictionary for spectral evolution |
| Gated | (a) VN envelope with fast release; (b) "Studio gate": FDN output through an expander keyed from the input (hold, release) | (b) reproduces the historical compressed and gated room-mic chain |
| Reverse | (a) causal: rising-envelope VN, zero latency; (b) true reverse: block reversal | (b) **reports latency to the host**, never hidden |
| Shimmer | ±12 (optionally +7, +19) semitone shifter inside 1–2 scatter lines, or in a feedback send | energy gain normalized; loop limiter; see I |
| Infinite/Freeze | Γ → I and input → 0 via 50–200 ms passive crossfades; matrix rotation stays on (lossless evolution); delay modulation off or allpass-interpolated | energy guard: slow correction if drift exceeds ±0.5 dB |

**I. Shimmer and ZUEIM routing rule**
- Anything placed *inside* the recirculating loop (pitch shifter, chorus, flanger, EQ) must be passive in the energy sense (gain ≤ 1), so the Section 4 energy argument still holds. A two-grain pitch shifter can exceed unity energy when grains are correlated, so normalize it (for example −3 dB) and verify the worst case.
- For a shifter in a feedback *send* with gain g_s, the small-gain theorem gives the sufficient condition g_s·‖H_FDN‖∞·‖PS‖ < 1. Compute ‖H_FDN‖∞ numerically for the current settings and cap g_s accordingly, plus a loop limiter.
- This rule generalizes to all ZUEIM cross-effect routing: in-loop elements must be passive, or the loop gain must be reduced until the small-gain bound holds.

**J. Multi-slope "Shape"**
- Split the 16 lines into two groups of 8, with group T60s T60_A(ω) (fast) and T60_B(ω) (slow).
- Couple them with U_c = [[cos φ·H8, sin φ·H8],[−sin φ·H8, cos φ·H8]], which is orthogonal. φ = 0 gives independent decays summed into a double slope; φ = π/4 gives strong mixing.
- Inject into group A and take outputs from both. This follows the GFDN idea (Das & Abel), not a new invention.

**K. Latency policy**
- Algorithmic modes have zero latency.
- True reverse, and any look-ahead pitch shifter outside the loop, report their latency through the plugin API.
- A shifter inside the loop only lengthens the loop delay, which does not count as host latency.

**L. What is borrowed and what is ZYGOTE-specific (for the documentation)**
- Borrowed: FFM/paraunitary theory, Hadamard/Householder matrices, velvet noise, two-stage and GEQ attenuation, tonal correction, GFDN, the parametric spring model.
- ZYGOTE-specific: the joint parameterization (Size → mean free path; Scatter → Q; Motion → rotation depth; Shape → φ and dual T60); the passivity-based ZUEIM routing rule; the freeze energy guard; the verification suite and its pass/fail thresholds.

### Gaps
- Every quantitative target above (cents, NED timing, T60 tolerances, CPU) needs measurement on the implementation. Perceptual validation, with blind listening against references, is required before any "competitive quality" claim.
- The modulation rates and perceptual results of the JASA 2015 matrix-modulation paper are unverified; tune by listening and measurement.
- Patent status needs legal review: modal reverberation (US 9,805,704; US 10,019,980) and dispersive-delay spring (US 8,391,504).
- The licenses of third-party code (Two_stage_filter, the FDN toolbox, Faust or zita-rev1 sources) are unknown or copyleft. Use them for ideas and offline verification only, unless the licenses are confirmed compatible.
- Not verified: Moorer's original parameters, Dattorro's full tank delay set, DAFx-17/19 full accuracy figures, Huang & Abel thresholds (abstract level), Valhalla design commentary.
