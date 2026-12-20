# Room acoustics, perception and objective measurement of reverberation (research notes for ZYGOTE REVERB)

Research date: 2026-12-20. Label legend: **[ESTABLISHED]** textbook or consensus result; **[STANDARD]** normative document; **[PAPER: ...]** specific study; **[HYPOTHESIS]** inference by this researcher, to be tested; **[LORE]** practitioner belief, not verified. "Not re-verified" means the primary text could not be checked in this session (the item is given with a full bibliographic reference instead of a fetched URL). Numbers marked "computed" are arithmetic by this researcher from the cited formulas.

---

## 1. Physics of reverberant fields: direct sound, early reflections, late reverberation, mixing, echo and modal density, Schroeder frequency, diffuse field, absorption, air absorption, Sabine/Eyring

### Takeaway
A room impulse response (IR) is direct sound, then sparse early reflections, then a stochastic tail. The reflection density grows as t² (dN/dt = 4πc³t²/V) and the modal density grows as f² (dN/df ≈ 4πVf²/c³). Above f_S = 2000·√(T/V) the modes overlap and statistical (diffuse-field) theory applies. A truly diffuse, fully mixed field is an idealization: absorption, room shape, coupling, low-frequency modes and nearby boundaries all break it. Decay depends on frequency through boundary absorption and, in large rooms, air absorption, which ISO 9613-1 specifies.

### Cited Findings
- [PAPER: Lindau, Kosanke & Weinzierl 2012] Room IRs are "usually considered to comprise three successive parts: direct sound, early reflections, and a tail of stochastic reverberation". The transition is the mixing time t_m. A diffuse field is defined physically by (1) equidistribution of acoustic energy and (2) uniform energy flux over the full solid angle. Mixing requires ergodicity (time average = ensemble average). — [Lindau et al., JAES 60(11):887–898, 2012](https://depositonce.tu-berlin.de/items/47045cb9-0ae3-489e-9e87-b175e0f5ae02)
- [PAPER: Lindau 2012] Limits of mixing:
  - Perfectly rectangular non-diffusing rooms and non-diffusing spherical rooms are non-ergodic.
  - Absorbing rooms "can never be perfectly diffuse" because energy keeps flowing toward the absorbers (Polack 1992).
  - Coupled, highly damped and very small rooms may lack mixing.
  - Low-frequency modal behaviour, and position-dependent comb filters near boundaries, violate the statistical assumptions.
  - "Perfect mixing (or total diffusion) is an idealization never fully encountered in real rooms."
  - Physical mixing time grows with room size (longer free paths) and with a lack of diffusing obstacles.
  — [Lindau et al. 2012](https://depositonce.tu-berlin.de/items/47045cb9-0ae3-489e-9e87-b175e0f5ae02)
- [ESTABLISHED; PAPER: Lindau 2012, eq. 1] Reflection density from the mirror-source model of a rectangular room: **dN/dt = 4π·c0³·t²/V** (c0 in m/s, V in m³). — [Lindau et al. 2012](https://depositonce.tu-berlin.de/items/47045cb9-0ae3-489e-9e87-b175e0f5ae02)
- [PAPER: Lindau 2012, eqs. 2–5] Model-based mixing-time estimators:
  - **t_mp ≈ √V** (ms, V in m³), from setting dN/dt = 400 s⁻¹ (Cremer & Müller 1978).
  - Mean free path **l_m = 4V/S**.
  - Rubak & Johansen: **t_mp ≈ 4·l_m·10³/c0 ≈ 47·V/S** ms (four reflections).
  - Hidaka et al. 2007: **t_m,500Hz = 80·RT_500Hz** (ms, RT in s), from physical mixing times of 59 concert halls.
  — [Lindau et al. 2012](https://depositonce.tu-berlin.de/items/47045cb9-0ae3-489e-9e87-b175e0f5ae02)
- [PAPER: Christensen, Koutsouris & Rindel 2013, citing Schroeder 1962] Schroeder limiting frequency **f_Sch = 2000·√(T60/V)** Hz (T60 in s, V in m³). Below it, modes are "very distinct and prominent". Above it, high modal overlap means wave/phase effects can be neglected for the statistical field. — [Christensen et al., ISRA 2013](https://odeon.dk/pdf/ISRA2013_Paper_The_ISO_3382_parameters_Can_we_simulate_them_Can_we_measure_them.pdf)
- [ESTABLISHED; not re-verified] Further textbook results:
  - Asymptotic room modal density: dN/df ≈ 4πV·f²/c³.
  - A mode's half-power bandwidth is B ≈ 2.2/T, since the decay constant is δ = 3·ln10/T ≈ 6.91/T and B = δ/π.
  - f_Sch is the frequency at which about 3 modes overlap within one bandwidth.
  — H. Kuttruff, *Room Acoustics*, 6th ed., CRC Press, 2016; M. R. Schroeder, "The 'Schroeder frequency' revisited," JASA 99(5):3240–3241, 1996.
- [ESTABLISHED; not re-verified] Reverberation-time formulas, in SI units, with m = air energy-attenuation coefficient in 1/m:
  - **Sabine:** T = 0.161·V/(Σ S_i·α_i + 4mV).
  - **Eyring:** T = 0.161·V/(−S·ln(1−ᾱ) + 4mV).
  - The constant 0.161 = 24·ln10/c for c ≈ 343 m/s.
  - Both formulas assume a diffuse field with uniformly distributed absorption. Sabine is the low-absorption limit of Eyring.
  — Kuttruff, *Room Acoustics*, 6th ed., 2016.
- [PAPER: Christensen et al. 2013] Input data are uncertain even for Sabine-type predictions:
  - An ASTM round robin (16 laboratories) gives 95 % confidence ranges of ±0.07 at 1 kHz and ±0.18 at 125 Hz on absorption coefficients.
  - Scattering coefficients above 0.40 give similar results, while values of 0.00–0.10 change results strongly.
  - The steps 0.40–0.20–0.10–0.05–0.025–0.0125 are of roughly equal importance, so scattering should be thought of on a log scale.
  — [Christensen et al. 2013](https://odeon.dk/pdf/ISRA2013_Paper_The_ISO_3382_parameters_Can_we_simulate_them_Can_we_measure_them.pdf)
- [STANDARD: ISO 9613-1:1993, via a web reproduction] Atmospheric absorption is α = α_cl+rot + α_vib,O + α_vib,N:
  - α_cr = 1.60×10⁻¹⁰·(T/T0)^½·f²/(pa/pr).
  - frO = (pa/pr)·[24 + 4.04×10⁴·h·(0.02+h)/(0.391+h)].
  - frN = (pa/pr)·(T/T0)^−½·[9 + 280·h·exp(−4.170·((T/T0)^−⅓ − 1))].
  - h = h_r·(psat/pr)/(pa/pr), with psat/pr = 10^(−6.8346·(T01/T)^1.261 + 4.6151).
  - Constants: T01 = 273.16 K, T0 = 293.15 K, pr = 101.325 kPa, θO = 2239.1 K, θN = 3352.0 K, XO = 0.209, XN = 0.781.
  - Validity: −20 to +50 °C, 10–100 % RH, 50 Hz–10 kHz.
  - The page warns that its rendered LaTeX and its code differ slightly (4.615 vs 4.6151).
  — [SonarDocs reproduction of ISO 9613-1](https://gorbatschow.github.io/SonarDocs/sound_absorption_air_iso.en); scope from the [ISO 9613-1 preview](https://standards.iteh.ai/catalog/standards/iso/95a96a49-7fbc-4a3c-81f9-98036bcf57a1/iso-9613-1-1993); the 1993 edition is still current per the [ISO catalogue](https://www.iso.org/standard/17426.html).
- [PAPER: Christensen et al. 2013] Measured frequency-dependent decay:
  - DTU Auditorium 21 has T30 = 1.89 s at 1 kHz, with clearly shorter values at 125 Hz and 4 kHz (Fig. 10; about 0.7–0.8 s and about 1.25 s, read from the graph, approximate).
  - Hagia Sophia (≈200,000 m³, ≈100 m long, ≈54 m high, many coupled volumes) has a mid-frequency RT "close to 10 seconds", and T30 is almost constant throughout the volume.
  — [Christensen et al. 2013](https://odeon.dk/pdf/ISRA2013_Paper_The_ISO_3382_parameters_Can_we_simulate_them_Can_we_measure_them.pdf)

### Inferences
- [HYPOTHESIS, computed] The reproduced ISO 9613-1 form is algebraically the same as the consolidated equation **α [dB/m] = 8.686·f²·{1.84×10⁻¹¹·(pa/pr)⁻¹·(T/T0)^½ + (T/T0)^−5/2·[0.01275·e^(−2239.1/T)/(frO + f²/frO) + 0.1068·e^(−3352.0/T)/(frN + f²/frN)]}**. Checks:
  - 8.686 × 1.84×10⁻¹¹ = 1.60×10⁻¹⁰.
  - The oxygen vibrational prefactor evaluates to 0.01276 at T0.
  - One web summary dropped the 8.686 factor. Implementations must keep it (f in Hz).
  - For Sabine's 4mV term: m [1/m] = α[dB/m]/4.343.
- [ESTABLISHED derivation from Sabine, computed] With an omnidirectional source:
  - Critical distance r_c = √(A/16π) ≈ 0.057·√(V/T) m.
  - Diffuse-field theory gives DRR(r) ≈ 20·log10(r_c/r) dB.
  - So a "distance" control can be parameterized physically: doubling the distance lowers the DRR by 6 dB.
- [Computed] Check of the f_Sch derivation: requiring 3 modes per bandwidth gives f = √(3c³/(8.8π))·√(T/V) ≈ 2090·√(T/V) for c = 343 m/s, consistent with the rounded "2000".
- [Computed] √V check: with c0 = 343 m/s, dN/dt = 400 s⁻¹ gives t = 0.89·√V ms, which is the "≈√V" rule.
- [HYPOTHESIS] Mixing and diffuseness are not the same as decay time (see Q4: perceptual mixing tracks V/S and V, not RT). A physically grounded algorithm should let the early-to-late crossover follow room size, independent of the decay-time control.

### Gaps
- Kuttruff's formulas (modal density, mode bandwidth, Sabine/Eyring) were not re-checked against the book in this session.
- No source was fetched that quantifies the absorption range where Sabine stops being adequate.
- No source was fetched on coupled-room double-slope decay physics or on diffusion/scattering time constants.
- ISO 9613-1 was accessed only through a reproduction plus the algebra check, not the standard text.

---

## 2. Objective metrics (ISO 3382-1 and related): exact definitions, computation and noise-floor handling

### Takeaway
All ISO 3382-1 decay metrics come from the Schroeder backward-integrated energy decay curve (EDC) of band-filtered IRs:
- EDT is fitted from 0 to −10 dB, T20 from −5 to −25 dB, T30 from −5 to −35 dB, by least squares, with T = 60/slope.
- The energy ratios (C50, C80, D50), centre time Ts, strength G, lateral fraction LF/LFC, late lateral level L_J (LG) and IACC are integrals of squared pressure over fixed windows measured from the onset.

Mistakes in onset detection, noise handling (truncation, compensation, subtraction) or filter ordering (window-before-filtering) can shift results by more than a JND. In one documented case, C80 was off by more than 12 dB.

### Cited Findings
- [STANDARD via PAPER: Christensen et al. 2013] EDC: **E(t) = ∫_t^∞ p²(τ)dτ**. Its equivalence to the average of infinitely many interrupted-noise decays is Schroeder's backward integration (Schroeder, JASA 37:409–412, 1965). For a finite IR of length t1, a compensated form **E(t) = ∫_t^{t1} p²(τ)dτ + C** is used; without the correction "the estimated decay time may be too short". — [Christensen et al. 2013](https://odeon.dk/pdf/ISRA2013_Paper_The_ISO_3382_parameters_Can_we_simulate_them_Can_we_measure_them.pdf)
- [STANDARD via PAPER] Decay-time fitting:
  - T20 is fitted between −5 and −25 dB and T30 between −5 and −35 dB below the steady-state level, with a least-squares line. The decay rate d is in dB/s and **T = 60/d** ([Christensen et al. 2013](https://odeon.dk/pdf/ISRA2013_Paper_The_ISO_3382_parameters_Can_we_simulate_them_Can_we_measure_them.pdf)).
  - EDT uses the same method over the first 10 dB (0 to −10 dB); generically, a −5 to −(5+L) dB fit gives T_L ([I-Simpa ISO 3382 parameter page](https://i-simpa-wiki.readthedocs.io/fr/latest/room_acoustics_parameters.html)).
- [STANDARD via secondary] Energy-ratio and time parameters, with t = 0 at the onset:
  - **C_te = 10·log10[∫_0^te p²dt / ∫_te^∞ p²dt]**, with te = 50 ms (C50) or 80 ms (C80).
  - **D50 = ∫_0^50ms p²dt / ∫_0^∞ p²dt**, with **C50 = 10·log10[D50/(1−D50)]**. The page writes D in % while the identity needs the fraction.
  - **Ts = ∫_0^∞ t·p²dt / ∫_0^∞ p²dt**.
  - **G = 10·log10[∫_0^∞ p²dt / ∫_0^∞ p²_10m dt]**, where the reference is the free-field IR energy 10 m from the same source.
  — [I-Simpa](https://i-simpa-wiki.readthedocs.io/fr/latest/room_acoustics_parameters.html); C80 also in [Christensen et al. 2013, eq. 1](https://odeon.dk/pdf/ISRA2013_Paper_The_ISO_3382_parameters_Can_we_simulate_them_Can_we_measure_them.pdf)
- [STANDARD via secondary] Lateral measures, in the simulation form with θ = angle between the interaural axis and the source–receiver axis:
  - **LF (J_LF) = ∫_5ms^80ms |cos θ|²·p²dt / ∫_0^80ms p²dt**.
  - **LFC = ∫_5ms^80ms |cos θ|·p²dt / ∫_0^80ms p²dt**.
  - **L_J (LG) = 10·log10[∫_te^∞ cos²θ·p²dt / ∫_0^∞ p²_10m dt]**. The page does not give te for L_J; 80 ms is the usual value, not verified here.
  — [I-Simpa](https://i-simpa-wiki.readthedocs.io/fr/latest/room_acoustics_parameters.html)
- [PAPER: Christensen et al. 2013] Practical requirements: some parameters need a figure-of-eight microphone or a dummy head, and G needs "special procedure" source calibration. — [Christensen et al. 2013, Table 4](https://odeon.dk/pdf/ISRA2013_Paper_The_ISO_3382_parameters_Can_we_simulate_them_Can_we_measure_them.pdf)
- [STANDARD; not re-verified] Binaural measures, as commonly reproduced from ISO 3382-1:
  - IACF(τ) = ∫_t1^t2 p_L(t)·p_R(t+τ)dt / √(∫_t1^t2 p_L²dt · ∫_t1^t2 p_R²dt).
  - IACC = max|IACF(τ)| for |τ| ≤ 1 ms.
  - IACC_E uses 0–80 ms and IACC_L uses 80 ms to the end.
  - Hidaka, Beranek & Okano (JASA 98(2):988–1007, 1995) related IACC averaged over the 500/1000/2000 Hz bands ("IACC_E3") and LF to apparent source width; that paper is cited in [Klockgether & van de Par, DAGA 2014](https://pub.dega-akustik.de/DAGA_2014/data/articles/000112.pdf).
- [STANDARD] The 2009 first edition of ISO 3382-1 extended Annex A with JND information, recommended frequency averaging and a new parameter for listener envelopment (LEV). — [ANSI preview of ISO 3382-1:2009](https://webstore.ansi.org/preview-pages/ISO/preview_ISO+3382-1-2009.pdf) (as summarized by search). A revision, ISO/DIS 3382-1, "will replace" the 2009 edition — [ISO](https://www.iso.org/standard/85701.html).
- [STANDARD via PAPER] Onset: per ISO 3382-1 (pp. 18–19), the onset of the direct sound "should be at least 20 dB below the peak of the direct sound". ODEON's default trigger level is 40 dB below the peak, moderated near the noise floor, with a 10 ms noise-floor window before the onset, and the onset is detected on the broadband IR. — [Christensen et al. 2013](https://odeon.dk/pdf/ISRA2013_Paper_The_ISO_3382_parameters_Can_we_simulate_them_Can_we_measure_them.pdf)
- [PAPER: Christensen et al. 2013] Filtering:
  - Octave filters follow IEC 61260, implemented by ODEON as 2nd-order Butterworth IIR filters with an "effective length" that keeps 99.9 % of the filtered-tail energy.
  - For decay parameters, reverse filtering followed by forward filtering moves filter transients to the tail, removes filter-delay "stretching" and suppresses phase distortion.
  - For time-interval parameters, ISO 3382-1 suggests **"window-before-filtering"**: gate, for example, the first 80 ms of the broadband IR after the onset, then octave-filter it, counting the filter tail.
  - Without window-before-filtering, some Hagia Sophia C80 values "were off by more than 12 dB".
  — [Christensen et al. 2013](https://odeon.dk/pdf/ISRA2013_Paper_The_ISO_3382_parameters_Can_we_simulate_them_Can_we_measure_them.pdf)
- [PAPER: Christensen et al. 2013] Noise floor:
  - Lundeby et al. proposed iterative smoothing and regression to find the cross-point between the IR and the noise floor and truncate there. ODEON uses a per-band modification and also subtracts the estimated noise floor from the valid part of the EDC.
  - Experiment with sweep lengths of 0.5–32 s (S/N rises 3 dB per doubling of sweep length): uncorrected T30 was "without a doubt too low" for short sweeps, truncation-only correction gave T30 "too long", and truncation plus noise correction stabilized fastest at the reference 1.89 s.
  — [Christensen et al. 2013](https://odeon.dk/pdf/ISRA2013_Paper_The_ISO_3382_parameters_Can_we_simulate_them_Can_we_measure_them.pdf)
- [PAPER/IMPLEMENTATION: pyrato] Lundeby algorithm as implemented in pyrato:
  1. Smooth the squared IR with a window of 30 ms (broadband) or (800/f + 10) ms per band.
  2. Estimate the noise from the last 10 % of the IR.
  3. Fit an initial regression from the smoothed maximum to the last point more than 10 dB above the noise; fail if the decay is under 5 dB.
  4. Compute a preliminary crossing point.
  5. Set a new block length at 5 intervals per 10 dB (the code notes 3–10 as the allowed range).
  6. Re-smooth with that block length.
  7. Re-estimate the background from 10 dB below the crossing point (or 90 % of the length).
  8. Fit the late-decay regression from noise + 30 dB down to noise + 10 dB (10 dB above noise, 20 dB regression range).
  9. Recompute the crossing and repeat until |Δ| < 0.01 s, with at most 30 iterations.

  Compensation term added after truncation: **C = p²_noise·T_late/(6·ln10)·fs**. The code comments "TO-DO: check reference!", and the docstring omits fs.

  Other noise methods in pyrato:
  - Chu (1978) noise subtraction: subtract the mean noise power from p² before integration.
  - Truncated EDC: values below 10·log10(PSNR) − 15 dB become NaN. The default 15 dB threshold is described as "matching ISO 3382-1".
  - Chu method default threshold: 10 dB.

  References: Lundeby, Vigran, Bietz & Vorländer, Acustica 81(4):344–355 (1995); Chu, JASA 63(5):1444–1450 (1978); Guski & Vorländer, Acta Acust. united Ac. 100:320–327 (2014). — [pyrato edc.py](https://pyrato.readthedocs.io/en/latest/_modules/pyrato/edc.html)
- [PAPER: Christensen et al. 2013] Robustness:
  - 7 receiver positions within a 0.6 × 0.3 × 0.2 m volume gave a standard deviation of ≤0.7 JND for all parameters at 1 kHz.
  - T30's standard deviation was 0.02 s (0.2 JND) at 1 kHz and 0.09 s at 125 Hz.
  - At 125 Hz, every parameter except G stayed below 1.2 JND.
  - Measured EDT above T30 (1.98 s vs 1.89 s) was called an "undesired feature".
  - C80 is a poor indicator in coupled spaces whose build-up exceeds 80 ms: Hagia Sophia's C80 ranged from −18.8 to +4.8 dB over 11 positions.
  — [Christensen et al. 2013](https://odeon.dk/pdf/ISRA2013_Paper_The_ISO_3382_parameters_Can_we_simulate_them_Can_we_measure_them.pdf)

### Inferences
- [HYPOTHESIS] For a digital reverb rendered offline in double precision, the IR has no noise floor, so Lundeby truncation matters only in four cases:
  - comparing with measured hardware or room IRs;
  - dithered or noise-injected outputs;
  - time-variant (modulated) algorithms measured with sweeps;
  - plate/spring emulations that model noise.

  The harness should still implement it so that real IRs and plugin IRs go through one pipeline.
- [HYPOTHESIS] Compare EDT, T20 and T30 of every preset per band. On an ideal single-slope exponential tail with no early part they agree. A systematic EDT > T30 or T20 ≠ T30 flags a non-exponential decay: desired for "coupled-space" presets, a bug otherwise.
- [HYPOTHESIS] G, LF and L_J are defined for omnidirectional sources and figure-of-eight microphones in real rooms. For a stereo plugin they need surrogates, for example:
  - a wet/dry energy ratio instead of G;
  - frequency-dependent inter-channel coherence and IACC (computed through HRTFs) instead of LF and L_J.

### Gaps
- The ISO 3382-1/-2 minimum dynamic-range (INR) requirements for T20/T30 were not verified. A pointer is Hak, Wenmaekers & Luxemburg, Acta Acust. united Ac. 98:907–915 (2012), cited by Christensen et al.
- The ISO 3382-1 annex texts for IACC, LF and LG (windows, frequency averaging) were not accessed.
- The original Lundeby 1995 parameter values were not checked against pyrato, and pyrato itself flags its compensation reference as unchecked.

---

## 3. Typical values per space type, and just-noticeable differences (JNDs)

### Takeaway
ISO 3382-1's JNDs are convenient units:
- EDT, T20, T30: 5 %
- C50, C80: 1 dB
- D50: 0.05
- Ts: 10 ms
- G: 1 dB

Later studies report larger, context-dependent JNDs: EDT about 18 % (broadband), C80 about 3 dB in halls, and RT from 3 % to 25 % depending on method and signal. Ts's fixed 10 ms is questionable in very reverberant spaces.

Typical reverberation times in the sources:
- Critical listening rooms: 0.2–0.4 s.
- Small rooms of about 200 m³: 0.4–0.8 s.
- Halls and churches up to about 8,500 m³: 1.1–2.4 s.
- Hagia Sophia: about 10 s.

### Cited Findings
- [STANDARD via PAPER] ISO 3382-1 "subjective limen" values: EDT 5 %, T20 5 %, T30 5 %, C50 1 dB, C80 1 dB, D50 0.05, Ts 10 ms, G 1 dB. — [Christensen et al. 2013, Table 1](https://odeon.dk/pdf/ISRA2013_Paper_The_ISO_3382_parameters_Can_we_simulate_them_Can_we_measure_them.pdf)
- [STANDARD via secondary] ISO 3382-1 Table A.1 "expected" ranges for concert halls and unoccupied multipurpose halls up to 25,000 m³:

  | Parameter | Frequency averaging | Expected range |
  |---|---|---|
  | G | 500–1000 Hz | −2 to +10 dB |
  | EDT | 500–1000 Hz | 1 to 3 s |
  | C80 | 500–1000 Hz | −5 to +5 dB |
  | D50 | 500–1000 Hz | 0.3 to 0.7 |
  | Ts | 500–1000 Hz | 60 to 260 ms |
  | LF/LFC | 125–1000 Hz | 0.05 to 0.35 |
  | L_J | 125–1000 Hz | −14 to +1 dB |

  — [I-Simpa reproduction of Table A.1](https://i-simpa-wiki.readthedocs.io/fr/latest/room_acoustics_parameters.html). These ranges are records of measured values, not optima: a hall inside them may be excellent or flawed, and the revision may drop the table — [Politecnico di Torino paper](https://iris.polito.it/bitstream/11583/2971404/1/000043.pdf) (as summarized by search).
- [PAPER, abstract level via search] Later JND studies:
  - Broadband EDT JND ≈ 18 % of EDT, larger than ISO's 5 % — [Penn State EDT JND study](https://pure.psu.edu/en/publications/a-study-of-the-just-noticeable-difference-of-early-decay-time-edt/).
  - C80 JND ≈ 3 dB for the concert and chamber-music halls tested, not 1 dB — [Penn State C80 JND study](https://pure.psu.edu/en/publications/the-effects-of-different-test-methods-on-the-just-noticeable-diff/).
  - Neither paper was fetched in full.
- [PAPER] Reverberation-time JND:
  - Tsolias & Davies (Forum Acusticum 2014) report a single-figure difference limen of **3.2 % ± 0.6 %** — [Salford repository](https://salford-repository.worktribe.com/OutputFile/1491017) (via search).
  - A room-divergence pilot study notes that 5 % is "considered" the JND, but "several studies ... indicate a JND of 10% or even up to 25%" (Blevins). It found an 8 % RT difference detectable with castanets, the most critical signal — [Meta Reality Labs pilot study](https://research.facebook.com/file/1784430561898527/Towards-determining-thresholds-for-room-divergence--A-pilot-study-on-detection-thresholds.pdf).
  - Lindau et al. chose RT steps that exceed "a just noticeable difference of 10%" — [Lindau et al. 2012](https://depositonce.tu-berlin.de/items/47045cb9-0ae3-489e-9e87-b175e0f5ae02).
- [PAPER: Christensen et al. 2013] A 10 ms Ts JND "is highly questionable" for Hagia Sophia, where Ts ranges from 233 to 975 ms; "maybe a relative value of 5 % would be more meaningful". — [Christensen et al. 2013](https://odeon.dk/pdf/ISRA2013_Paper_The_ISO_3382_parameters_Can_we_simulate_them_Can_we_measure_them.pdf)
- [PAPER: Larsen et al. 2008, abstract via search] Direct-to-reverberant ratio (D/R) JND with wideband noise is **2–3 dB at reference D/R of 0 and +10 dB**, with much lower sensitivity at −10 and +20 dB. Discrimination relies mainly on spectral cues. — [Larsen et al., JASA 2008 (PMC)](https://pmc.ncbi.nlm.nih.gov/articles/PMC2677334)
- [PAPER: Witew, Behler & Vorländer 2005] Derived difference limens for apparent source width and envelopment from binaural listening tests (numbers not retrieved). — [Acoust. Sci. & Tech. 26(2):185–192](https://www.jstage.jst.go.jp/article/ast/26/2/26_2_185/_article)
- [PAPER: Lindau 2012, Table 1] Measured rooms, with RT averaged over 125 Hz–4 kHz:

  | Class | Volume | RT | Rooms |
  |---|---|---|---|
  | Small | 182–224 m³ | 0.39–0.79 s | electronic studio, lecture rooms |
  | Medium | 3,300–5,179 m³ | 1.15–1.83 s | lecture halls, Teldex recording room |
  | Large | 7,417–8,500 m³ | 1.52–2.36 s | concert hall 8,298 m³ at 1.52 s; church 7,417 m³ at 2.36 s |

  — [Lindau et al. 2012](https://depositonce.tu-berlin.de/items/47045cb9-0ae3-489e-9e87-b175e0f5ae02)
- [PAPER: Lindau 2012] Earlier perceptual mixing and split points:
  - Small room (185 m³, RT 0.72 s): t_mp ≈ 40 ms, independent of the position changes tested (Meesawat & Hammershøi 2003).
  - Large auditorium (8,500 m³, RT 2 s): up to 140 ms.
  - Concert-hall auralization split point: 4,000 samples, i.e. 83 ms.
  - Lecture hall (420 m³, RT 1.0 s): 80 ms was sufficient for less critical material.

  — [Lindau et al. 2012](https://depositonce.tu-berlin.de/items/47045cb9-0ae3-489e-9e87-b175e0f5ae02)
- [STANDARD via secondary] EBU Tech 3276 critical listening rooms:
  - Nominal Tm = mean of the 1/3-octave RTs from 200 Hz to 4 kHz, required to satisfy **0.2 < Tm < 0.4 s**.
  - Tm ≈ 0.25·(V/V0)^(1/3), with V0 apparently 100 m³ (the extracted text was garbled; verify).
  - A tolerance mask applies from 63 Hz to 8 kHz, and sudden band-to-band changes should be avoided.
  — [EBU Technical Review 274](https://tech.ebu.ch/files/live/sites/tech/files/shared/techreview/trev_274-hoeg.pdf) (via search)
- [PAPER/press] Plate geometry and decay:
  - EMT 140: "about 1×2 meters and half a millimeter in thickness" (developed by W. Kuhl, IRT Hamburg) — [Mix Online](https://www.mixonline.com/?p=83760), via search.
  - Bilbao: plates "sometimes up to two meters long"; one extreme virtual example has a 60 dB decay of "roughly one minute" — [Bilbao plate page](https://www2.ph.ed.ac.uk/~sbilbao/platerevpage.htm).
  - A vendor statement that EMT 140 decay "tops out at about five seconds at 500 Hz" appeared only in a search summary with unclear attribution: **unverified**.
- [PAPER: Parker & Bilbao 2009] Measured spring geometry:
  - Leem Pro KA-1210 (3 springs): helix length 16.3 cm, helix diameters 0.44/0.45/0.46 cm, 303/280/351 turns, wire diameter 0.035 cm.
  - Olson X-82 (2 springs): helix length 6.5 cm, helix diameters 0.54/0.61 cm, 148/133 turns, wire diameter 0.035 cm.
  — [Parker & Bilbao, DAFx-09](https://www.pure.ed.ac.uk/ws/portalfiles/portal/12456049/Spring_Reverbation_A_Physical_Perspective.pdf)

### Inferences
- [HYPOTHESIS] Report plugin accuracy in JND units, as Christensen et al. do. Use ISO JNDs as tight regression tolerances (5 % T, 1 dB C80) and the larger empirical JNDs (about 18 % EDT, about 3 dB C80, 3–25 % RT) to judge perceptual relevance.
- [HYPOTHESIS] For long-tail presets (cathedral, plate, "infinite"), use relative criteria (5 % of Ts) rather than ISO's absolute 10 ms Ts JND.
- [HYPOTHESIS] The cited data support four archetypes:

  | Archetype | Volume | RT |
  |---|---|---|
  | Critical listening room / control room | — | 0.2–0.4 s |
  | Small room | about 200 m³ | 0.4–0.8 s |
  | Hall / church | 3,000–8,500 m³ | 1.1–2.4 s |
  | Very large church / mosque | about 10⁵ m³ | about 10 s mid-frequency |

### Gaps
- Not found:
  - Beranek-type concert-hall tables (occupied RT of famous halls).
  - A cathedral corpus.
  - A documented EMT 140 decay-time range.
  - Spring decay times.
- JND values not found:
  - IACC: 0.075 is often quoted, **unverified**.
  - LF.
  - L_J: ISO is believed to give none, **unverified**.
  - C50 for speech: Bradley et al. 1999, not accessed.
- STI typical values were not researched.

---

## 4. Echo density, mixing-time measures, Schroeder's criteria and causes of metallic, ringing, fluttery or grainy tails

### Takeaway
Abel & Huang's normalized echo density (NED) works as follows:
- It is the fraction of samples outside ±1 local standard deviation in a window of about 20 ms, divided by the Gaussian value erfc(1/√2) ≈ 0.317.
- It rises from about 0 to about 1 as the field becomes Gaussian.
- It is insensitive to EQ and RT, and it was the best signal-based predictor of perceptual mixing time (t_mp50 = 0.8·t_mix − 8 ms).

Perceptual mixing time follows room geometry (t_mp50 = 20·V/S + 12 ms), not RT.

Separate criteria govern smoothness:
- Schroeder: at least 1000 echoes/s and modal density ≥ 0.15·T60 modes/Hz.
- Karjalainen & Järveläinen: more than 6000 modes for a "rather colorless" response.
- Huang & Abel: "smooth" texture above about 20,000 echoes/s.

Metallic ringing comes from too few modes, uneven modal excitation and strongly recirculating short delays.

### Cited Findings
- [PAPER: Abel & Huang 2006, abstract] A "simple, robust" echo-density measure:
  - Based on the idea that a fully mixed reverberant field becomes Gaussian.
  - Counts samples lying outside one standard deviation in a window and normalizes by the count expected for Gaussian noise.
  - "Insensitive to equalization and reverberation time".
  - Listening tests indicate a correlation with perceived temporal quality or texture.
  — [AES Conv. 121, paper 6985](https://www.aes.org/e-lib/browse.cfm?elib=13819)
- [PAPER, secondary formula] **η(t) = (1/erfc(1/√2))·Σ_τ w(τ)·1{|h(τ)| > σ(t)}**, with σ(t) the local standard deviation over a window of about 20 ms. The scale runs from near 0 (few echoes) to about 1 (Gaussian). — as reproduced in [arXiv 2404.00082](https://arxiv.org/pdf/2404.00082) (via search snippet). [ESTABLISHED math] erfc(1/√2) = 1 − 0.682689 = 0.317311.
- [PAPER: Lindau 2012] Abel & Huang settings used by Lindau:
  - Sliding rectangular window of 500–2000 samples; chosen value **2^10 samples (23 ms)** "as suggested by the authors", referring to auditory temporal resolution.
  - Criterion I: t_mix is the first time the profile reaches 1.
  - Criterion II: t_mix is when it is within 1·σ_late of 1, with σ_late computed from the last 20 % of the IR before the noise floor.
  - Other estimators in the same study:
    - Stewart & Sandler 2007: normalized kurtosis **γ4n = E{(x−μ)⁴}/σ⁴ − 3**, with mixing taken where it first reaches 0.
    - Hidaka et al. 2007: **E(t,ω) = |∫_t^∞ p(τ)e^{jωτ}dτ|²**, with the transition where Pearson's r(t) between E(0:∞,Δω) and E(t:∞,Δω) first falls to **≤ e⁻¹ = 0.368** (Lindau used octave bands from 125 Hz to 16 kHz with 2.3 ms resolution).
    - Defrance et al. 2009: matching pursuit with SRR = 5 dB.
  — [Lindau et al. 2012](https://depositonce.tu-berlin.de/items/47045cb9-0ae3-489e-9e87-b175e0f5ae02)
- [PAPER: Lindau 2012] Listening test:
  - 9 shoebox-like rooms (182–8,500 m³); dynamic binaural synthesis with head tracking.
  - Adaptive 3-AFC with a Bayesian ZEST-like threshold, 20 trials per room.
  - 10 screened expert listeners; transient-rich drum stimulus.
  - The volume effect was significant (p = 0.001); no effect of average absorption was found.
- [PAPER: Lindau 2012] Regression results:

  | Formula | R² |
  |---|---|
  | **t_mp50 = 20·V/S + 12** (ms) | 81.5 % |
  | **t_mp50 = 0.58·√V + 21.2** | 78.6 % |
  | **t_mp95 = 0.0117·V + 50.1** | 78.7 % |
  | **t_mp50 = 0.8·t_mix,AbelI − 8** | 74.7 % |
  | **t_mp95 = 1.8·t_mix,AbelI − 38** | 83.7 % |

  - RT is "unsuitable" as a predictor: R² = 53.4 %, attributable to its covariation with volume.
  - α_mean shows almost no relation. The text says R² = 0.8 %, while Table 2 and Fig. 6 say 4.3 %, an internal inconsistency.
  - The kurtosis regression was not significant. Matching pursuit gave implausibly low values (2–5 ms) and was excluded.
  - Signal-based t_m varied by factors of 2–3 between positions, so the authors recommend averaging over positions.
  - Inferred just-audible reflection density: **≈171 s⁻¹**. "A reflection density of less than 200 s⁻¹ is perceived as diffuse even by trained listeners", after about two mean free paths.
  — [Lindau et al. 2012](https://depositonce.tu-berlin.de/items/47045cb9-0ae3-489e-9e87-b175e0f5ae02)
- [PAPER: Lindau 2012, literature list] Reflection densities claimed sufficient for stochastic tails:
  - 250 s⁻¹: Schmidt & Ahnert 1973
  - 400 s⁻¹: Reichardt & Lehmann; Polack
  - **1000 s⁻¹: Schroeder 1962** ("Natural sounding artificial reverberation", JAES 10:219–223)
  - 2000 s⁻¹: Schreiber 1960
  - 4000 s⁻¹: Rubak & Johansen 1999
  - 10,000 s⁻¹: Griesinger 1989

  Ad hoc mixing times proposed in the literature: 50 ms, 80 ms, 100–150 ms, 150–200 ms and 50–200 ms. — [Lindau et al. 2012](https://depositonce.tu-berlin.de/items/47045cb9-0ae3-489e-9e87-b175e0f5ae02)
- [PAPER: Huang & Abel 2007, abstract via search] A continuum of perceived texture runs from "sputtery" at about 100 echoes/s to "smooth" above about 20,000 echoes/s. — [AES "Aspects of Reverberation Echo Density" (e-lib 14221; ID mapping inferred from search)](https://www.aes.org/e-lib/browse.cfm?elib=14221)
- [PAPER: Huang, Abel, Terasawa & Berger 2008, abstract via search] Results of "Reverberation Echo Density Psychoacoustics" (AES Conv. 125, paper 7583):
  - Listeners reported breakpoints in echo-pattern character at **NED = 0.3 and 0.7**.
  - With 25 subjects, dissimilarity tracked the absolute NED difference with R² = 93 %.
  - For evolving densities, the log ratio of late-field onset times matched dissimilarities with R² = 90 %.
  — [AES e-lib 14735](https://www.aes.org/e-lib/browse.cfm?elib=14735); [AES 125 programme](https://aes.org/events/125/papers/session.cfm?code=P14)
- [PAPER/BOOK: J. O. Smith, *Physical Audio Signal Processing*] Schroeder's mode-density requirement for a lossless FDN of order M = Σ M_i:
  - If modes were uniformly spread, the density would be M/fs modes per Hz.
  - Requirement: **M ≥ 0.15·T60·fs** (Schroeder & Logan 1961), because mode widths shrink as T60 grows.
  - Examples: 0.3 modes/Hz for T60 = 2 s; M ≥ 7500 for fs = 50 kHz and T60 = 1 s.
  — [CCRMA PASP: Mode Density Requirement](https://ccrma.stanford.edu/~jos/pasp/Mode_Density_Requirement.html)
- [PAPER/BOOK: Smith, PASP] Delay lengths should give "sufficiently high mode density in all frequency bands". Too little mode density "can be heard as 'ringing tones' or an uneven amplitude modulation in the late reverberation impulse response". Mutually prime lengths maximize the number of samples before the lossless prototype's IR repeats. — [CCRMA PASP: Choice of Delay Lengths](https://ccrma.stanford.edu/~jos/pasp/Choice_Delay_Lengths.html)
- [PAPER: Dal Santo, Prawda, Schlecht & Välimäki 2024] Causes of coloration:
  - Coloration "often manifest[s] as audible metallic ringing" and is "detrimental to perceived sound quality", particularly in the tail.
  - "More than 6000 modes are needed for an IR to be perceived as rather colorless" (Karjalainen & Järveläinen 2001).
  - Coloration becomes noticeable when some modes have residue magnitudes far above the mean (a wide spread of modal excitation; Heldmann & Schlecht, DAFx 2021).
  - "Shorter delays contribute more energy and produce strongly audible metallic-sounding comb peaks", so strongly recirculating short delays should be avoided.
  - Metrics used: spectral flatness loss, matrix sparsity, Abel–Huang echo density, and the standard deviation of 20·log10|residues|. For example, N = 4 went from 7.83 dB to 4.45 dB after optimization.
  — [arXiv 2402.11216v2](https://arxiv.org/html/2402.11216v2)
- [PAPER: Schlecht & Habets] Related work:
  - Delay feedback matrices raise echo density "at the cost of non-uniform modal decays" — [WASPAA 2019 record](https://cris.fau.de/publications/256927581) (via search snippet).
  - Time-varying feedback matrices for FDNs: JASA 138(3):1389–1398, 2015 — [FAU record](https://cris.fau.de/publications/212195437) (abstract not retrieved).
  - FDN echo density and mixing time: IEEE/ACM TASLP 25(2):374–383 — reference via [Dal Santo et al. 2024](https://arxiv.org/html/2402.11216v2).

### Inferences
- [HYPOTHESIS] Three different criteria should not be confused:
  - **Mixing**: the tail cannot be told apart from another position or orientation; about 171–200 s⁻¹ is enough (Lindau).
  - **Smoothness**: no graininess; Huang & Abel's "smooth" above about 20,000 echoes/s, and Griesinger's 10,000 s⁻¹.
  - **Colorlessness**: a modal property; Schroeder's 0.15·T60 modes/Hz and more than 6000 modes.

  An artificial tail can be "mixed" by Lindau's criterion yet sound grainy, or dense yet metallic.
- [HYPOTHESIS] Likely causes of each artifact:
  - *Grainy/sputtery*: echo density too low (NED stays well below about 0.7).
  - *Fluttery*: periodic recirculation in short delays, or common factors between delay lengths.
  - *Metallic/ringing*: too few modes, uneven modal excitation, or uneven modal decay rates (Schlecht & Habets 2019 note the latter as a side effect of some density-raising designs).
- [HYPOTHESIS] NED is insensitive to EQ and RT, so it can compare tails across presets with different tone and decay. It is not a coloration metric; pair it with modal and spectral metrics.

### Gaps
- No source was verified for the perceptual effect of **modulation** (time-varying delays or matrices) on metallic ringing. That modulation reduces ringing is **[LORE]** in this session. Pointers: J. Dattorro, "Effect Design, Part 1: Reverberator and Other Filters," JAES 45(9):660–684, 1997, and Schlecht & Habets 2015 (above).
- The primary Abel & Huang 2006 text (exact window shape and recommended length) was not accessed; Lindau's description and a secondary formula were used.
- The Huang et al. 2008 experimental details are known only from abstracts.

---

## 5. Perception: room size, distance, pre-delay and precedence, intelligibility, width and envelopment, coloration, modulation, evaluation methods

### Takeaway
- Sensitivity to the fine structure of reverberation falls as the decay progresses: masking, the precedence effect and programme material all matter, and transient-rich signals are the most critical.
- Precedence: reflections arriving within about 1–5 ms (clicks) or up to about 40 ms (speech/music) fuse with the direct sound. A single reflection 5–30 ms late can be up to 10 dB louder without being heard as an echo.
- Distance: the D/R JND is about 2–3 dB near D/R = 0 to +10 dB.
- Width and envelopment depend on interaural correlation. Listeners are very sensitive to correlation changes near 1 and insensitive near 0, and envelopment is most affected when the correlation of the whole response changes.
- Coloration (metallic ringing) degrades perceived quality and is evaluated with MUSHRA-type tests. Thresholds are measured with adaptive forced-choice tests.

### Cited Findings
- [PAPER: Lindau 2012] Fine-structure sensitivity:
  - Perceptual sensitivity to temporal and spectral structure decreases during the decay, and reflections become less distinguishable. Masking, the precedence effect and audio content (Olive & Toole 1989) affect the audibility of fine structure.
  - Listeners were most sensitive with a drum sample with strong transients.
  - Low-frequency differences between tails from different positions were "clearly audible" (modes below the Schroeder frequency).
  - Small differences in background-noise level or coloration between BRIRs were audible, so the BRIRs were truncated to keep about 60 dB of decay.
  — [Lindau et al. 2012](https://depositonce.tu-berlin.de/items/47045cb9-0ae3-489e-9e87-b175e0f5ae02)
- [ESTABLISHED via secondary] Precedence effect:
  - Summing localization below about 2 ms; localization dominance at 2–5 ms (Litovsky et al. 1999).
  - Wallach et al. (1949): clicks fused at lags of 1–5 ms; speech and piano music fused up to about 40 ms, and longer lags were heard as echoes.
  - Precedence window about 2–50 ms for speech, up to nearly 100 ms for music (Blauert 1983).
  - Echoes are perceived above about 50 ms for impulse-like signals.
  - Haas (1951): a single reflection 5–30 ms after the direct sound (the page also says 10–30 ms in another section, an internal inconsistency) can be up to 10 dB louder without being heard as an echo.
  - Precedence breaks down if the second sound is at least 15 dB louder (Langmuir 1944, cited by Wallach).
  — [Wikipedia: Precedence effect](https://en.wikipedia.org/wiki/Precedence_effect), which cites Litovsky, Colburn, Yost & Guzman, JASA 106(4):1633–1654 (1999) and Haas, JAES 20:146–159 (1972, translation). A later review reports echo thresholds from 2 ms to over 100 ms depending on stimulus, task and criterion — [PMC4310855](https://pmc.ncbi.nlm.nih.gov/articles/PMC4310855) (via search snippet; full text blocked).
- [PAPER: Larsen et al. 2008] Distance cue: D/R JND of 2–3 dB at D/R 0 and +10 dB, much poorer at −10 and +20 dB, mainly from spectral cues. — [PMC2677334](https://pmc.ncbi.nlm.nih.gov/articles/PMC2677334)
- [PAPER: Klockgether & van de Par, DAGA 2014] Width and envelopment:
  - ASW is usually linked to early reflections (Hidaka et al. 1995) and LEV to the diffuse tail (Beranek 2008).
  - Method: interaural cross-correlation was raised by cross-mixing L/R in ERB bands with RMS normalization, applied to the front part, the tail (split at Lindau's upper perceptual mixing threshold) or the full BRIR. 12 subjects rated 3 instruments 3 times each over headphones at 65 dB SPL.
  - LEV, ASW and presence ratings all fell as correlation rose.
  - LEV was "strongly influenced ... only when it is changed throughout the full BRIR". The front-only and tail-only effects on LEV were similar and smaller. ASW also fell a little when only the tail correlation rose.
  - "Subjects are highly sensitive to small correlation differences at high correlation levels but very insensitive to changes at low correlation levels."
  — [DAGA 2014 paper](https://pub.dega-akustik.de/DAGA_2014/data/articles/000112.pdf)
- [PAPER: Huang et al. 2007/2008] Texture follows echo density: "sputtery" at about 100 echoes/s, "smooth" above about 20,000 echoes/s, with perceptual breakpoints at NED 0.3 and 0.7. — [AES e-lib 14221](https://www.aes.org/e-lib/browse.cfm?elib=14221); [AES e-lib 14735](https://www.aes.org/e-lib/browse.cfm?elib=14735)
- [PAPER: Dal Santo et al. 2024] Coloration evaluation:
  - MUSHRA per ITU-R BS.1534-3 (webMUSHRA): similarity to a reference on a 0–100 scale, with a hidden reference and a **Schroeder series-allpass anchor**.
  - 14 listeners; Shapiro–Wilk, Wilcoxon signed-rank and Bonferroni statistics.
  - Optimized FDNs scored higher medians than random orthogonal baselines (for example, medians of 74/82.5/70 for N = 4/6/8).
  — [arXiv 2402.11216v2](https://arxiv.org/html/2402.11216v2)
- [PAPER: Lindau 2012; Klockgether 2014; Huang 2008] Evaluation designs seen in the sources:
  - Adaptive 3-AFC with Bayesian (ZEST-like) tracking, expert screening and about 60 min sessions ([Lindau](https://depositonce.tu-berlin.de/items/47045cb9-0ae3-489e-9e87-b175e0f5ae02)).
  - Attribute sliders for LEV, ASW and presence ([Klockgether](https://pub.dega-akustik.de/DAGA_2014/data/articles/000112.pdf)).
  - Pairwise dissimilarity ratings for texture ([Huang 2008](https://www.aes.org/e-lib/browse.cfm?elib=14735)).
- [STANDARD via secondary] Conventionally, C50/D50 target speech and C80 targets music, with 50 and 80 ms early limits. — [I-Simpa](https://i-simpa-wiki.readthedocs.io/fr/latest/room_acoustics_parameters.html) (the speech/music assignment is conventional, **[ESTABLISHED]**, and not explicitly on that page).

### Inferences
- [HYPOTHESIS] Pre-delay:
  - Up to about 40 ms keeps a fused "room" for speech and music.
  - Above about 50 ms the onset of the tail tends to separate into an audible echo, which suits clarity but is no longer room-like.
  - Use shorter limits for percussive material, given 1–5 ms click fusion.
  - Using pre-delay to separate a vocal from its reverb is [LORE] practice, consistent with these thresholds.
- [HYPOTHESIS] A "width" control should be mapped perceptually: finer resolution near full correlation, coarser near zero. Envelopment depends on the correlation of the whole response, so early-reflection decorrelation and tail decorrelation should be controllable together and separately.
- [HYPOTHESIS] A "distance" control can be driven by D/R. Steps of about 2–3 dB are just noticeable around D/R = 0 to +10 dB, which in diffuse theory corresponds to a distance change of about 26–41 % (20·log10 ratio).
- [HYPOTHESIS] The plugin's low end should stay consistent when presets or stereo positions change, because listeners hear low-frequency differences between tails.

### Gaps
- No sources were fetched on:
  - room-size perception;
  - STI and speech intelligibility versus RT (IEC 60268-16);
  - a quantitative IACC-to-ASW mapping;
  - initial-time-delay-gap preferences (Beranek).
- No study was found that measures how modulation in tails affects perception (chorusing, pitch wobble thresholds, audibility of modulation depth and rate).
- Attribute inventories (for example SAQI, Lindau et al. 2014) and Kaplanis et al.'s 2014 literature review on small-room reverb perception were not accessed.

---

## 6. Physics of plate and spring reverberators

### Takeaway
Both are dispersive mechanical waveguides.

**Springs** (helical) give repeated chirped echoes:
- Low-frequency dispersive echoes below a transition frequency F_C (minimum group velocity), and weaker, faster-repeating echoes above it.
- The echo period follows T_D ≈ 4LR/(r√(E/ρ)).
- The transition frequency follows F_C ≈ 3r√(E/ρ)/(16√5·π·R²).

**Plates** (thin steel, about 1 × 2 m × 0.5 mm in the EMT 140) are governed by Kirchhoff flexural waves:
- Phase velocity ∝ √f.
- Nearly uniform (frequency-independent) modal density.
- No strong early reflections.
- Frequency-dependent decay set by internal and external damping.

### Cited Findings
- [PAPER: Parker & Bilbao, DAFx-09] Spring impulse response:
  - The response shows "highly dispersive behaviour", with two regions: lower-frequency dispersive echoes and high-frequency, less dispersive echoes that repeat faster.
  - The transition F_C corresponds to the "point of minimum propagation velocity". Above F_C the echoes are usually much weaker, so the character "is mainly related to the region below F_C".
  - The sound can be described by F_C and the echo period T_D.
  — [Parker & Bilbao 2009](https://www.pure.ed.ac.uk/ws/portalfiles/portal/12456049/Spring_Reverbation_A_Physical_Perspective.pdf)
- [PAPER: Parker & Bilbao 2009] Model and results:
  - Model: Fletcher et al.'s curved-rod equations, with the helix angle neglected:
    - ∂²u/∂t² = (E/ρ)(∂²u/∂s² − κ∂v/∂s)
    - ∂²v/∂t² = −(Er²/4ρ)(∂⁴v/∂s⁴ + 2κ²∂²v/∂s² + κ⁴v) + (Eκ/ρ)(∂u/∂s − κv)
  - The dispersion relation is multi-valued below F_C, with three propagation velocities per frequency.
  - Loss was added ad hoc as −2σ·∂x/∂t terms.
  - Derived parameters:
    - **T_D ≈ 4LR/(r·√(E/ρ))**, with **L = √((2πRN)² + H_L²)** (R = helix radius, r = wire radius, N = turns, H_L = helix length).
    - **F_C ≈ 3r·√(E/ρ)/(16√5·π·R²)**.
  - Material constants: steel with ρ = 7800 kg/m³ and E printed as "2^11 N/m²", evidently 2×10¹¹.
  - A MATLAB finite-difference scheme took about 1 minute to compute 3 s of audio at 44.1 kHz on a 2 GHz CPU.
  - Prior signal-processing approach: Abel, Berners, Costello & Smith, "Spring reverb emulation using dispersive allpass filters in a waveguide structure", AES 121 (2006).
  — [Parker & Bilbao 2009](https://www.pure.ed.ac.uk/ws/portalfiles/portal/12456049/Spring_Reverbation_A_Physical_Perspective.pdf)
- [PAPER: Bilbao] Plate reverb character:
  - Comes from "the inherently dispersive nature of wave propagation in a plate".
  - Modal distribution "nearly uniform"; strong early reflections absent.
  - Large plates up to about 2 m, with a driver and a pickup point.
  - In a virtual model, pickup positions can move and parameters can exceed physical limits.
  — [Bilbao plate reverberation page](https://www2.ph.ed.ac.uk/~sbilbao/platerevpage.htm)
- [PAPER: Arcas & Chaigne 2010, abstract] Flexural vibrations of metallic reverberation plates were compared with room reverberation using **modal density and reflection density**. Internal and external damping "determine the frequency dependence of the reverberation time", and the theory was validated on an EMT 140. — [Applied Acoustics 71(2):147–156, HAL](https://hal-ensta.archives-ouvertes.fr/hal-00626968)
- [ESTABLISHED; not re-verified] Kirchhoff thin-plate results:
  - Bending stiffness D = E·h³/(12(1−ν²)).
  - Flexural dispersion ω = √(D/(ρh))·k².
  - Phase velocity c_p = (D/ρh)^¼·√ω; group velocity c_g = 2·c_p.
  - Asymptotic modal density n(f) = (S/2)·√(ρh/D) modes/Hz, independent of frequency.
  — L. Cremer, M. Heckl, B. A. T. Petersson, *Structure-Borne Sound*, 3rd ed., Springer, 2005.

### Inferences
- [Computed] Spring 3 of the Leem unit (R = 2.3 mm, r = 0.175 mm, N = 351, H_L = 0.163 m, steel):
  - L ≈ 5.07 m, √(E/ρ) ≈ 5064 m/s.
  - **T_D ≈ 53 ms** and **F_C ≈ 4.5 kHz**, consistent with the transition around 4–4.5 kHz in the paper's Fig. 2 spectrogram (read visually).
- [Computed, assuming ν = 0.3] An EMT 140-like steel plate (S = 2 m², h = 0.5 mm, E = 2×10¹¹ Pa, ρ = 7800 kg/m³):
  - D ≈ 2.29 N·m, ρh = 3.9 kg/m².
  - Modal density **≈1.3 modes/Hz at all frequencies**, which exceeds Schroeder's 0.15·T60 requirement for T60 up to about 8.7 s.
  - Phase velocity ≈ 69 m/s at 1 kHz and ≈ 220 m/s at 10 kHz; group velocity ≈ 139 m/s at 1 kHz.
  - High frequencies arrive first, so an impulse smears into a descending chirp, and the 2 m plate is crossed in roughly 14 ms at 1 kHz.
  - This explains the instant high density and the missing discrete early reflections.
- [HYPOTHESIS] Plate and spring modes in the plugin should be specified by physically meaningful parameters (spring: T_D, F_C, number of springs; plate: size, thickness, damping-versus-frequency, pickup position) rather than room parameters. ISO 3382 room metrics such as C80 and LF have no physical meaning for these devices beyond T30(f) and EDC shape.

### Gaps
- No source was verified for EMT 140 decay-time range, damper behaviour, or measured T60(f).
- Spring decay times and drive/pickup transducer coupling were not quantified.
- Bilbao's plate algorithm paper (likely JAES 55(3), 2007, AES e-lib 14153 as linked from his page) and Välimäki, Parker & Abel, "Parametric spring reverberation effect" (JAES 58(7/8), 2010) were not accessed.

---

## 7. Implications for ZYGOTE REVERB

### Takeaway
Base the plugin's defaults and its test harness on verifiable quantities:
- **Modal density:** total feedback delay M ≥ max(6000, 0.15·T60·fs) samples.
- **Echo density:** NED reaches about 0.7 by the perceptual mixing time and about 1 shortly after; a smooth tail is well above 1000 echoes/s and ideally of order 10⁴ echoes/s.
- **Early/late crossover:** tied to virtual room size, t_mp50 = 20·V/S + 12 ms (and t_mp95 = 0.0117·V + 50.1 ms as the conservative bound), not to RT.
- **Decay versus frequency:** physically plausible, via Sabine/Eyring with ISO 9613-1 air absorption.
- **Width:** decorrelation controls mapped to listeners' non-linear sensitivity to correlation.

The harness should implement the ISO 3382-1 pipeline (onset, IEC 61260 filtering, Schroeder EDC with Lundeby truncation and compensation, EDT/T20/T30, C50/C80/D50/Ts, IACC) plus NED-based mixing time, modal and coloration metrics, and JND-normalized reporting.

### Cited Findings
- Modal density M ≥ 0.15·T60·fs ([CCRMA PASP](https://ccrma.stanford.edu/~jos/pasp/Mode_Density_Requirement.html)); more than 6000 modes for "rather colorless" ([Dal Santo et al. 2024](https://arxiv.org/html/2402.11216v2)); short recirculating delays give metallic comb peaks ([Dal Santo et al. 2024](https://arxiv.org/html/2402.11216v2)).
- Echo density: ≥1000 s⁻¹ (Schroeder 1962, via [Lindau 2012](https://depositonce.tu-berlin.de/items/47045cb9-0ae3-489e-9e87-b175e0f5ae02)); "smooth" above about 20,000 echoes/s ([AES 14221](https://www.aes.org/e-lib/browse.cfm?elib=14221)); NED breakpoints at 0.3 and 0.7 ([AES 14735](https://www.aes.org/e-lib/browse.cfm?elib=14735)).
- Mixing-time regressions and Abel–Huang settings: [Lindau et al. 2012](https://depositonce.tu-berlin.de/items/47045cb9-0ae3-489e-9e87-b175e0f5ae02).
- ISO 3382-1 definitions, JNDs, filtering, onset and noise procedures: [Christensen et al. 2013](https://odeon.dk/pdf/ISRA2013_Paper_The_ISO_3382_parameters_Can_we_simulate_them_Can_we_measure_them.pdf); [I-Simpa](https://i-simpa-wiki.readthedocs.io/fr/latest/room_acoustics_parameters.html); [pyrato](https://pyrato.readthedocs.io/en/latest/_modules/pyrato/edc.html).
- Correlation sensitivity: [Klockgether & van de Par 2014](https://pub.dega-akustik.de/DAGA_2014/data/articles/000112.pdf). Precedence and echo thresholds: [Wikipedia, citing Wallach 1949, Haas 1951, Litovsky 1999](https://en.wikipedia.org/wiki/Precedence_effect).
- f_Sch = 2000·√(T/V) ([Christensen et al. 2013](https://odeon.dk/pdf/ISRA2013_Paper_The_ISO_3382_parameters_Can_we_simulate_them_Can_we_measure_them.pdf)); ISO 9613-1 air absorption ([SonarDocs](https://gorbatschow.github.io/SonarDocs/sound_absorption_air_iso.en)).
- Spring T_D/F_C formulas ([Parker & Bilbao 2009](https://www.pure.ed.ac.uk/ws/portalfiles/portal/12456049/Spring_Reverbation_A_Physical_Perspective.pdf)); plate damping sets RT(f) ([Arcas & Chaigne 2010](https://hal-ensta.archives-ouvertes.fr/hal-00626968)).
- MUSHRA design with a Schroeder-allpass anchor ([Dal Santo et al. 2024](https://arxiv.org/html/2402.11216v2)); adaptive 3-AFC/ZEST ([Lindau 2012](https://depositonce.tu-berlin.de/items/47045cb9-0ae3-489e-9e87-b175e0f5ae02)).

### Inferences

**A. Design targets** (all [HYPOTHESIS] unless noted; the numbers in the table are computed from the cited formulas)

1. **Modal density floor.**
   - M_total (sum of recirculating delay lengths, in samples) ≥ max(6000, 0.15·T60_max·fs).
   - At 48 kHz this is 6000 samples for T60 ≤ 0.83 s, 14,400 samples (0.30 s) for T60 = 2 s, and 57,600 samples (1.2 s) for T60 = 8 s.
   - For very long or "freeze" decays the static requirement grows without bound. Time variation, or a deliberate plate-like modal design, is then the realistic route; its perceptual effect is unverified (see Q4 gaps).
2. **Colorlessness rules.**
   - Mutually prime delay lengths.
   - No strongly recirculating short delays.
   - Equalized modal excitation: minimize the spread of 20·log10|residues|.
   - Uniform per-band pole radii, so modal decay rates match the target T60(f).
3. **Echo density targets.**
   - Late-tail NED ≥ 0.7 by t_mp50 of the chosen archetype.
   - NED ≈ 1 (criterion I) at about t_mix = (t_mp50 + 8)/0.8, inverting Lindau eq. 15, when a room-like onset is wanted.
   - Absolute density well above 1000 s⁻¹, ideally of order 10⁴ s⁻¹, for a "smooth" texture on percussive material.
   - Lower densities can be offered deliberately as "grainy/vintage" options.
4. **Early/late timing defaults per room archetype.** Example dimensions and RTs are chosen inside the ranges cited in Q3. The cathedral row extrapolates far beyond Lindau's tested range (≤8,500 m³) and is shown only to illustrate how the estimators diverge.

   | Archetype (example dims, m) | V (m³) | V/S (m) | √V rule (ms) | 47·V/S (ms) | t_mp50 = 20·V/S+12 (ms) | t_mp50 = 0.58√V+21.2 (ms) | t_mp95 = 0.0117V+50.1 (ms) | example T (s) | 80·T (ms) | f_Sch (Hz) | r_c (m) |
   |---|---|---|---|---|---|---|---|---|---|---|---|
   | Small room/booth (5×4×3) | 60 | 0.64 | 7.7 | 30 | 24.8 | 25.7 | 50.8 | 0.3 | 24 | 141 | 0.81 |
   | Studio live room (8×6.25×4) | 200 | 0.93 | 14.1 | 44 | 30.7 | 29.4 | 52.4 | 0.6 | 48 | 110 | 1.04 |
   | Medium hall (25×16×10) | 4,000 | 2.47 | 63 | 116 | 61.4 | 57.9 | 96.9 | 1.6 | 128 | 40 | 2.85 |
   | Large hall (32×20×12.5) | 8,000 | 3.10 | 89 | 146 | 74.0 | 73.1 | 143.7 | 2.0 | 160 | 32 | 3.61 |
   | Cathedral (75×30×22.2), extrapolated | ≈50,000 | 5.45 | 224 | 256 | 121 | 151 | 635 | 8.0 | 640 | 25 | 4.51 |

   - Proposed default: render the deterministic early-reflection pattern up to about t_mp50 and cross-fade into the stochastic tail between t_mp50 and t_mp95.
   - Expose a "room size" control that moves the crossover via V/S, independent of the decay control (Lindau: RT is not a valid predictor).
   - f_Sch tells each small-room preset where a real room would be sparse and position-dependent. A designer may emulate low-frequency modal behaviour below f_Sch or keep it smooth, but must keep it consistent across preset and stereo changes.
5. **Pre-delay ranges** (from precedence data).
   - "Fused room" range: about 0–40 ms for speech and music (Wallach), shorter for transient material.
   - Above about 50 ms the onset becomes an echo, and the delay/ping-pong engines should own that territory.
   - Early reflections may be up to about 10 dB above the direct sound within 5–30 ms without echo perception (Haas). Do not rely on this for the tail onset.
6. **Decorrelation and width.**
   - Make late-tail inter-channel coherence (per 1/3-octave band) and early-reflection correlation separate, calibrated controls.
   - Map the width control so that steps near full correlation are fine and steps near zero are coarse.
   - Default "full width": the lowest achievable broadband late-tail coherence, with early reflections carrying ASW cues. Real diffuse fields have frequency-dependent coherence that rises at low frequencies; the classical sin(kd)/(kd) model (Cook et al., JASA 27:1072–1077, 1955) is not re-verified here.
7. **Decay versus frequency.**
   - Check every room-type preset against Sabine/Eyring with an ISO 9613-1 air term (4mV) at a stated temperature and humidity (for example 20 °C, 50 % RH), so that HF decay in large virtual spaces stays physically plausible.
   - Plate presets follow damping-dominated RT(f) (Arcas & Chaigne). Spring presets are parameterized by T_D (about 50 ms class) and F_C (about 4.5 kHz class) using Parker & Bilbao's formulas.
8. **Distance control.**
   - DRR ≈ 20·log10(r_c/r) with r_c ≈ 0.057·√(V/T).
   - Steps of about 2–3 dB are just noticeable near DRR 0 to +10 dB (Larsen et al.).

**B. Measurement harness: algorithms to implement** (Python reference plus a C++ port for CI; all windows defined in ms so results are sample-rate independent)

1. **Acquisition.**
   - Time-invariant engine: render a unit impulse in 64-bit float at 44.1, 48 and 96 kHz, for at least 1.5×T60_max plus pre-delay.
   - Time-variant (modulated) engine: render K ≥ 8 impulse responses at random modulation phases, or exponential sweeps (Farina 2000; Müller & Massarani, JAES 49:443–471, 2001, cited by Christensen et al.). Optionally average interrupted-noise decays, which Schroeder equivalence makes comparable to backward-integrated IRs.
   - Report the ensemble mean and spread of every metric.
2. **Onset.**
   - Broadband detection at the first sample within 20 dB of the direct-path peak (ISO 3382-1 via Christensen et al.); optional −40 dB trigger.
   - For plugin IRs, also check the result against the known latency plus pre-delay.
3. **Band filtering.**
   - IEC 61260 octave bands from 63 Hz to 8 kHz (plus 16 kHz) and 1/3-octave bands.
   - Decay metrics: reverse-then-forward (zero-phase) filtering, discarding filter-transient tails.
   - Energy ratios: window-before-filtering with the filter's effective length appended.
4. **Noise floor** (only when a noise floor exists).
   - Lundeby iteration with pyrato's constants: 30 ms or (800/f + 10) ms initial smoothing; noise from the last 10 %; 5 intervals per 10 dB; late fit from noise+30 dB to noise+10 dB; convergence below 0.01 s; at most 30 iterations.
   - Truncation compensation C = E_noise·T_late/(6·ln10).
   - Optional Chu subtraction.
   - Report PSNR/INR, and mark T30 invalid if the EDC does not reach −35 dB with the chosen margin. pyrato uses 15 dB as its default; the ISO requirement is unverified.
5. **EDC and decay metrics.**
   - E(t) = ∫_t^∞ p²dτ.
   - EDT (0 to −10 dB), T20 (−5 to −25 dB), T30 (−5 to −35 dB) by least squares, T = 60/slope.
   - Flags: |EDT/T30 − 1| > 5 %; |T20/T30 − 1| > 5 %; EDC curvature (double slope).
   - Compare per-band T30 with the preset's target T60(f) and report the error in units of 5 %.
6. **Energy and time parameters.**
   - C50, C80, D50 (with the C50 = 10·log10(D50/(1−D50)) consistency check) and Ts.
   - A wet/dry energy ratio as the plugin analogue of G.
   - Report C80 for long build-up presets (cathedral) with a warning, since it fails in coupled spaces.
7. **Stereo/binaural.**
   - IACF with lags |τ| ≤ 1 ms; IACC_E (0–80 ms) and IACC_L (80 ms to end) on L/R outputs and on HRTF-binauralized renders.
   - Magnitude-squared inter-channel coherence per 1/3-octave band for the late tail.
8. **Echo density and mixing time.**
   - Abel–Huang NED with a rectangular window of 23 ms (2^10 samples at 44.1 kHz; scale in ms), local σ = RMS within the window, normalized by erfc(1/√2) = 0.31731.
   - Outputs: NED(t); t_mix by criterion I (first NED ≥ 1) and criterion II (within 1·σ_late, with σ_late from the last 20 % before the floor).
   - Predicted perceptual mixing: t_mp50 = 0.8·t_mix − 8 ms and t_mp95 = 1.8·t_mix − 38 ms, averaged over channels and realizations.
   - Diagnostics: kurtosis profile γ4n and Hidaka r(t) ≤ 0.368 (weaker predictors; not acceptance criteria).
9. **Modal and coloration metrics for the time-invariant core.**
   - Poles and residues (modal decomposition, Schlecht & Habets 2019 as a pointer).
   - Check mode count ≥ max(6000, 0.15·T60·fs).
   - Spread of 20·log10|residues| in dB (Dal Santo et al. report reductions such as 7.8 to 4.5 dB as meaningful).
   - Spectral-flatness error of the lossless prototype.
   - Per-band pole-radius consistency with T60(f).
   - Strict stability: all |poles| < 1.
   - Time-varying configurations: long white-noise and impulse soak tests with energy-bound assertions (an engineering choice).
10. **Reporting.**
    - Every metric as an absolute value and in JNDs: ISO values (5 % T, 1 dB C, 0.05 D50, 10 ms or 5 % Ts) for regressions, and the empirical JNDs (18 % EDT, 3 dB C80, 3–25 % RT, 2–3 dB DRR) for perceptual relevance.
    - Keep golden-file baselines per preset.
11. **Listening tests.**
    - MUSHRA (ITU-R BS.1534-3) with a hidden reference and a low anchor (Schroeder series allpass) for coloration and quality; Wilcoxon signed-rank tests with Bonferroni correction.
    - Adaptive 3-AFC with Bayesian tracking for thresholds (crossover time, modulation audibility, width steps).
    - Dissimilarity ratings for texture and echo density.
    - Always include transient-rich stimuli (drums, castanets), which the sources identify as the most critical.

### Gaps
- Not verified in this session:
  - the perceptual effect of tail modulation (rate and depth thresholds, whether it reduces metallic ringing);
  - IACC, LF and LG JNDs;
  - ISO 3382-1/-2 dynamic-range rules;
  - EMT 140 and spring decay specifications;
  - STI relations;
  - room-size perception;
  - Kuttruff/Cremer textbook formulas against the books.
- The Lindau regressions come from 9 shoebox rooms (182–8,500 m³) with binaural, head-tracked rendering. Their transfer to stereo loudspeaker or headphone reverb plugins, and to non-shoebox or very large spaces, is untested.
- The Abel–Huang 2006 primary text and the Huang 2008 experimental details are known only from abstracts or secondary descriptions.
