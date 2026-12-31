# An engineered late tail computed live: prior art, sequence design, perception, numerical traps

Research date: 2026-12-30. Study only: nothing was run, rendered or measured for this note.

How to read the tags:
- **[READ]**: I read the paper, page or code. "[READ, abstract]" means only the abstract. Web pages and code went through an extraction tool that paraphrases; the papers marked "full paper" were read page by page.
- **[SNIPPET]**: seen only in a search result. A lead, not a fact.
- **[INFERENCE]**: my own reasoning or arithmetic. The formula is given so it can be checked.
- Abstracts marked (PubMed) were retrieved from PubMed and are linked by DOI.

What is already in [`tail_perception_and_prior_art.md`](../Coda%20più%20regolare%20del%20rumore/tail_perception_and_prior_art.md) and in [EVEN_TAIL_STUDY.md](../../../EVEN_TAIL_STUDY.md) is not repeated, only pointed to.

The design under study, in four parts:
1. **Decaying memory.** The spectra of the last 1–2 s of input blocks are kept, and at every step each one is multiplied by a real gain per bin, `a(k) = 10^(−3B/(fs·T60(f_k)))`.
2. **Engineered noise.** The output is that memory times fixed spectra of a sequence designed off line: flat level in every auditory band, nothing repeated between 2 and 100 ms, little in common between the channels.
3. **Continuation.** What is older than the memory goes on in a recursive network.
4. **Energy-true output.** Per band, the output energy is compared with the energy stored in the memory, and a slow, bounded, common gain removes the difference.

---

## 0. Answers first

1. **The skeleton of parts 1 and 2 is public since 2009.** Tsingos published a real-time reverberator in which past input spectra are multiplied by a real decay gain per band and by pre-transformed noise blocks, then added up. What I did not find anywhere: the gain carried by the *stored sound* (a product of all the gains since it entered), noise that is *designed* instead of drawn, and an output corrected against the energy of its own memory.
2. **Long partitions and a second term for the slope inside them are the right pair.** Aliasing caused by a gain per bin falls with the square of the partition length; the staircase of the decay grows with it, and one extra set of fixed spectra (noise times a ramp) removes it.
3. **The empty 100 ms zone already evens held notes**, as a by-product: from 5.6 dB to about 1.1 dB per ear at T60 0.5 s, 2.3 dB at 1 s, 3.5 dB at 2 s. Going to 330 ms at one or two design decays brings 2 s down to 1.4 dB, with no adaptive gain at all.
4. **For the design, use gradient or majorisation-minimisation on the lags, not WeCAN.** With fewer conditions than free samples, published zones reach −160 to −175 dB. With flat band levels asked at the same time no figure is published; −60 dB per lag is my target, and more than enough.
5. **Do not modulate the memory.** A finite, fixed memory gives a held note a perfectly steady level. Turning its phases would make that level wander (5.6 dB per ear), far above the audible limit of about 2.3 dB peak to trough at 1 Hz. Modulation is needed only where sound recirculates.
6. **Nobody has shown that listeners prefer a tail smoother than noise.** In the one test close to the question, 20,000 equally strong modes were judged *less* colourless than decaying Gaussian noise (69–72 against 100).

---

## 1. Prior art, part by part (task A)

### Takeaway
Every part has ancestors; the combination does not. The nearest single work is Tsingos 2009. The nearest mathematics for the decay is Aknin and Badeau 2021–2022 and Luo 2026. The nearest practice for the energy law is the decorrelator of MPEG Surround.

### 1.1 A memory with a gain per bin

**Cited findings**
- Tsingos 2009, "Pre-computing geometry-based reverberation effects for games". [READ, full paper] — [paper](http://www-sop.inria.fr/reves/Nicolas.Tsingos/publis/ntsin_aes35_reverb.pdf)
  - Its figure 4 is a "block-based, Fourier-domain, artificial reverberator": a noise sequence is weighted by the real-valued decay profile, then multiplied by the input spectrum; several past input blocks go through this and add up.
  - Blocks of 1024 samples at 44.1 kHz with 50 % overlap; the decay profile is updated at the same 86 Hz.
  - The noise is a circular array of white-noise blocks, already transformed. Each output channel starts at a different random block.
  - The gains are 15 per block, interpolated from 4 stored values.
  - An MDCT version replaces the complex product with a scalar one and ran up to 6 times faster.
- Vickers et al. 2006 keep one magnitude per bin that decays by itself, with an invented phase. [READ] — [paper](https://ccrma.stanford.edu/~larrywu/files/AES_121.pdf), details in the earlier note.
- The "spectral reverb" of the open-source library Resonance Audio (2018, Apache 2.0) does the same with FFT 4096 and hop 1024. It keeps three magnitude spectra, `M_new = |X| + g(k)·M_old`, with `g` from the T60 of each octave, and takes random phases from a table. A second table corrects the level so that it depends little on T60. [READ, code] — [source](https://codebrowser.dev/qt6/qtmultimedia/src/3rdparty/resonance-audio/resonance_audio/dsp/spectral_reverb.cc.html)
- FDverb (DAFx26): one envelope follower per bin times fresh random noise per block. Freeze holds the envelope. No listening test. [READ] — [arXiv 2608.27695](https://arxiv.org/html/2608.27695v1)
- Vilkamo, Neugebauer and Plogsties 2010–2011: a reverberator in QMF bands, with a feedback loop and a sparse decorrelator per band. It was judged equal to decaying Gaussian noise in bands, which the authors take as the ideal. [SNIPPET] — [JAES record](https://publica.fraunhofer.de/entities/publication/051676c4-2fb0-4730-963f-e6ad257b6c9d). It is the basis of the late reverberation of the MPEG-H binaural renderer. [SNIPPET] — [Bleidt et al. 2017](https://www.iis.fraunhofer.de/content/dam/iis/en/doc/ame/Conference-Paper/BleidtR-IEEE-2017-Development-of-MPEG-H-TV-Audio-System-for-ATSC-3-0.pdf)
- Brandtsegg, Saue and Lazzarini 2018 replace a long response partition by partition while it plays. They discuss no gain per partition, and report clicks when the filter is frozen at an arbitrary point. [READ] — [paper](https://www.mdpi.com/2076-3417/8/1/103)

**Exact frequency-dependent decay**
- Luo 2026: `F(z) = Σ h_(m+1) z^(−m) G(z)^(m+1)`. Each sample of a fixed noise or response passes through its own power of one short filter `G`, so the decay is exact from sample to sample. A divide-and-conquer version uses FFTs. It is meant for making responses off line. Two warnings carry over: `|G|` must stay below 1, and any fitting error of `G` grows with the power. [READ] — [arXiv 2609.24809](https://arxiv.org/html/2609.24809)
- Aknin and Badeau 2021–2022, as explained by Rodrigues et al. 2026: the same decay is computed quickly by a Taylor expansion around one mean decay. Each term is one FFT of the noise times a power of time, and few terms are enough if the mean sits midway between the extremes. [READ, full paper] — [Taylor-SWFT, arXiv 2604.21382](https://arxiv.org/abs/2604.21382), [Aknin and Badeau 2022](https://telecom-paris.hal.science/hal-03559398)

**Inferences**
- [INFERENCE] The difference from Tsingos is where the gain lives. There it is a profile indexed by age and applied to the noise, so changing the decay changes the past too. Here it is a product of the gains met since the block entered, so the sound already in the room keeps the history it had. That is how a delay network behaves, and it is what makes decay automation and freeze exact.
- [INFERENCE] Tsingos accepts circular convolution and hides it with a window. An exact version (zero padding or guard) is an improvement, not a new idea.

### 1.2 Designed noise as a reverberation response
- Maximum-length sequences have been used as decorrelated binaural tails: Xiang, Trivedi and Xie 2019. [READ, abstract, PubMed] — [DOI](https://doi.org/10.1121/1.5095863)
- Velvet noise and its optimised versions act on sparse pulses. The 2018 decorrelators are short and optimised for a flat spectrum. [SNIPPET] — [record](https://research.aalto.fi/en/publications/optimized-velvet-noise-decorrelator/)
- Searches for reverberation responses designed for minimal fluctuation or minimal repetition, and for hyperuniform or blue-noise sequences used in a tail, found nothing beyond velvet noise. [SNIPPET, absence]

### 1.3 Finite memory plus recursive network
- Convolution for the start and a delay network for the tail, joined by a crossfade, is established: Greenblatt, Abel and Berners 2010 [SNIPPET] — [ICASSP 2010 index](https://dblp.uni-trier.de/db/conf/icassp/icassp2010.html); Carpentier, Noisternig and Warusfel 2014 [SNIPPET] — [DAFx-14](https://www.dafx14.fau.de/papers/dafx14_thibaut_carpentier_hybrid_reverberation_proc.pdf).
- [INFERENCE] Feeding the network with the oldest block of a memory that has already decayed is the same as a delayed and filtered input. It is new only as bookkeeping: the energy that leaves the memory is known exactly (§5, idea 4).

### 1.4 Output energy tied to what it should be
- MPEG Surround corrects its decorrelators this way, and the code is public. Per parameter band, the energies of the direct and of the decorrelated signal are smoothed (factor 0.8 per frame). [READ, code] — [FDK AAC, `FDK_decorrelate.cpp`](https://android.googlesource.com/platform/external/aac/+/aaf1bf5465277b414529ce4326a7bbf3cf121600/libFDK/src/FDK_decorrelate.cpp)
  - If the decorrelated signal exceeds 1.5 times the direct one, the gain is `√(1.5·D/R)`.
  - If the direct signal exceeds 1.5 times the decorrelated one, the gain rises, by a factor of 2 at most.
  - In between the gain is 1. The variant for parametric stereo only attenuates.
- Equalising a mix per band so that it keeps the energy of its parts is another old relative: Baumgarte, Faller and Kroon 2004. [SNIPPET] — [paper](https://core.ac.uk/download/pdf/147904723.pdf)
- The static counterpart is a network optimised to a flat response: Dal Santo et al. train small networks until `|H| = 1` at random frequencies. [READ] — [arXiv 2402.11216](https://arxiv.org/html/2402.11216v1)
- [INFERENCE] In MPEG Surround the reference is the *input of now*. For a tail the right reference is the input *with its decay*, and here the memory holds it exactly.

### 1.5 Known and apparently new

| Element | Status |
|---|---|
| Past input spectra × real gain × fixed noise spectra, added up | Known (Tsingos 2009) |
| Decay per bin, changing while it plays | Known for magnitudes (Vickers 2006); the profile version in Tsingos 2009 |
| Gain carried by the stored sound, with phases kept | Not found |
| Slope inside a partition by noise × powers of time | Known off line for a whole response (Aknin and Badeau); not found per partition in real time |
| Noise flat in every auditory band *and* without repetition *and* with low channel correlation | Not found |
| Band gain from input and output energies, smoothed and limited | Known (MPEG Surround decorrelators) |
| The same gain with the decaying memory as reference | Not found |

"Not found" reflects these searches only.

---

## 2. Sequence design (task C)

### Takeaway
The lag conditions are the easy part: when they are fewer than the free samples, published algorithms empty a zone to numerical zero. The hard part is asking for flat bands at the same time, for which I found no published figure. Plain gradient descent with FFTs fits this case better than the radar algorithms, because a real audio signal should not have constant samples.

### 2.1 What is possible at all

**Cited findings**
- A zone can be emptied if the conditions are fewer than the freedoms. Song, Babu and Palomar take N = 100 and the lags 1–20 and 51–70: 80 real conditions against 99 free phases. The authors say the sum "can be driven to 0 in principle", and reach about −160 dB. [READ] — [arXiv 1506.04234](https://arxiv.org/abs/1506.04234)
- Over *all* lags a set of M sequences of length N cannot do better than `Σ|r|² = N²M(M−1)`, and the algorithms get within about one part in 10⁴ of it. [READ] — [arXiv 1510.01899](https://arxiv.org/abs/1510.01899)
- Zone in delay *and* in Doppler shift (low ambiguity zone), for M sequences with cross terms included: it can be exactly empty only if `M·Zx·Zy ≤ N`, for delays within ±Zx samples and shifts within ±Zy bins. [READ] — [arXiv 2202.04793](https://arxiv.org/abs/2202.04793)

**Inferences**
- [INFERENCE] In physical units that bound is `τ·ν ≤ 1/M`. For one channel it is the "area 4" of our earlier study. For two channels whose cross terms must vanish too, **the budget halves**: nothing repeated within 100 ms is compatible with exact evenness only for variations slower than 5 Hz, not 10.
- [INFERENCE] A zone that is really empty stays empty under any smooth equaliser: only its last `1/bandwidth` seconds are lost. It stays empty under any decay only if it is empty *locally*, in every window of a few hundred milliseconds, not just over the whole sequence.

### 2.2 The algorithms

| Algorithm | Asks for | Cost per iteration | Reached | Source |
|---|---|---|---|---|
| CAN | all lags low, constant modulus | 2 FFTs of 2N | near the bound | [READ] [arXiv 1501.02252](https://arxiv.org/abs/1501.02252) |
| WeCAN | chosen lags | N FFTs of 2N (one sequence); 2MN FFTs and 2N small SVDs (set) | over 1000 s for N = 100; still far off after 10,000 s for 3 × 256 | [READ] [1506.04234](https://arxiv.org/abs/1506.04234), [1510.01899](https://arxiv.org/abs/1510.01899) |
| MWISL, accelerated | chosen lags, one sequence | 4 FFTs of 2N | −160 dB in 0.06–0.07 s (N = 100) | [READ] [1506.04234](https://arxiv.org/abs/1506.04234) |
| MM-WeCorr, accelerated | chosen lags, set with cross terms | about 3M² + 4M FFTs of 2N | −175 dB in 11 s (3 × 256, lags 51–80) | [READ] [1510.01899](https://arxiv.org/abs/1510.01899) |
| Gradient, L-BFGS | any smooth cost | a few FFTs per term | listed among the efficient methods for constant-modulus design; no figure found for a case like ours | [SNIPPET] [arXiv 2409.17707](https://arxiv.org/pdf/2409.17707) |
| Low-noise noise, iterative (Kohlrausch et al. 1997) | flat envelope in one band | filter, divide by the envelope | normalised fourth moment 1.526 after 10 rounds; 3 is Gaussian, 1.5 is a sine, 1.580 is the 1988 method | [SNIPPET] [Kohlrausch and van de Par](https://univerlag.uni-goettingen.de/bitstream/handle/3/isbn-978-3-938616-96-3/oscillations.pdf) |
| Crest-factor minimisation of multisines | flat line spectrum, low peak | FFT swaps with clipping | crest factor 1.405 with 31 equal tones (a sine has 1.414) | [SNIPPET] [survey example](https://www.radioeng.cz/fulltexts/2023/23_02_0264_0272.pdf) |

- In the iterative low-noise noise each filtering brings back some fluctuation and each division widens the spectrum; the two steps pull against each other. [SNIPPET] — [Kohlrausch et al. 1997](https://www.researchgate.net/publication/233554131_Detection_of_Tones_in_Low-noise_Noise_Further_Evidence_for_the_Role_of_Envelope_Fluctuations)
- No source found for low-noise noise in many bands at once, for noise-like signals of 1–3 s, or for the two goals together. Stone et al. use separate bands, each on its own auditory filter. [SNIPPET] — [record](https://research.manchester.ac.uk/en/publications/notionally-steady-background-noise-acts-primarily-as-a-modulation/)

**Inferences**
- [INFERENCE] The radar algorithms assume samples of constant modulus. For a real signal that means ±1, which flattens only the full-band envelope. Drop that constraint and put the band levels in the cost instead.
- [INFERENCE] Low-noise noise and the empty zone together are possible because they use different freedoms. In our earlier count they take 46 % of the samples.

### 2.3 Why the zone evens held notes [INFERENCE]

Take a tail `h = e^(−αt)·n(t)` with `α = 6.91/T60`. The power that a held tone receives, `|H(f)|²`, has relative variance `V = Σ r(τ)²/r(0)²` over all lags τ ≠ 0. For noise the sum is exactly 1, which is the known 5.57 dB. If the lags up to `τc` are empty, what remains is

    V = e^(−13.8·τc/T60)

Standard deviation of the level from note to note (gamma model, `4.34·√ψ₁(1/V)` dB):

| T60 | Noise, per ear | Zone 100 ms, per ear | Zone 100 ms, two channels together | Zone 330 ms, per ear |
|---|---|---|---|---|
| 0.5 s | 5.6 dB | 1.1 | 0.8 | 0.1 |
| 1 s | 5.6 dB | 2.3 | 1.6 | 0.4 |
| 2 s | 5.6 dB | 3.5 | 2.3 | 1.4 |
| 3 s | 5.6 dB | 4.0 | 2.6 | 2.1 |
| 4 s | 5.6 dB | 4.4 | 2.8 | 2.7 |

- **Longer lags are cheaper if they are asked only of the decayed sequence**, not of every window. One condition per lag and per design decay `T_k`: share of the freedoms = `K·τc/L`, with K design decays and L the length. For 330 ms, 2 s and K = 1: 17 % per channel.
- **Away from the design decays** the evenness is lost slowly. With a sequence exact at `T_1 … T_K`, used at T60:

      V = e^(−13.8·τc/T60) + (1 − e^(−13.8·τc/T60)) · Π_k ((T60 − T_k)/(T60 + T_k))²

  A factor of 1.4 in T60 leaves 3 % of the variance, a factor of 2 leaves 11 % (1.5 dB). Two design decays a factor of 4 apart cover a range of about 16 with 7 % or less.
- This corrects one reading of EVEN_TAIL_STUDY §3.3 ("flat or dense, not both"). That proposition is about recursive lossless networks. A finite memory is not bound by it: it can be dense and *nearly* flat, at the price above.
- **Spend the freedom band by band.** The share is the same in every band, so it can go to held notes below 2–4 kHz, where partials are resolved, and to flat envelopes above, where grain is heard.

### 2.4 What to expect with real signals of 1–3 s [INFERENCE]

| Quantity | Plain noise | Aim | Why that much |
|---|---|---|---|
| One lag of the autocorrelation, window 0.5 s, 48 kHz, full band | −44 dB typical, −32 dB the largest of 4,700 | −60 dB | the audible limit for one peak is about −24 dB (0.06, earlier note) |
| One lag of the *decayed* autocorrelation, 16,000 lags | sum of squares = 1 | −65 dB each | then all of them together add 1 % of variance |
| Level in one auditory band, 100 ms steps | see EVEN_TAIL_STUDY §6 | a third to a tenth of noise | predicted there |
| Left–right correlation, one auditory band, 100 ms | 0.31 at 250 Hz, 0.19 at 1 kHz, 0.10 at 4 kHz | cap at 0.2–0.3 | listeners need about 0.3 to notice a change from zero (§3) |

- The last row is an economy: above 500 Hz natural chance is already under the threshold, so conditions on channel correlation there buy nothing.

**Side effects to look for** [INFERENCE]
- A hard edge at 100 ms can pile up correlation just outside, at 100–130 ms. Fade the weight out, for example from 90 to 150 ms.
- The closer the conditions get to the number of samples, the more the sequence turns into a pattern: slow convergence, then line spectra. Keep the total under about 70 %.
- One fixed sequence is one fixed noise. Repeated exposure teaches a noise to the listener (Agus et al. 2010, earlier note). Two or four sets chosen at random at each instance, or used in turn, avoid it.

### 2.5 Recommended recipe [INFERENCE]
1. Start from Gaussian noise, all channels together, and run 10–20 rounds of band-wise low-noise noise: divide each auditory band by its own slow level, sum, restore a flat smoothed spectrum.
2. Then minimise by L-BFGS, with every term and its gradient computed by FFT:
   - band levels: `Σ_b Σ_t (E_b(t)/Ē_b − 1)²`, highs weighted more;
   - local lags 1 sample to 100 ms, in half-overlapping windows of 0.5 s: `Σ_w Σ_τ |r_w(τ)|²`, with the soft edge (include the lags under 2 ms: they are the broad colour, and they cost nothing);
   - decayed lags up to 330 ms at one or two design decays, below 2–4 kHz;
   - a cap, not a zero, on the correlation between channels.
3. Stop when the band levels stop improving, not when the lags do. The lags reach their aim long before.
4. If the lags alone must be pushed further, finish with a few steps of the MM iteration of [arXiv 1510.01899](https://arxiv.org/abs/1510.01899).
5. Check on *decayed* and *equalised* copies (T60 0.3, 1, 3, 8 s; dark and bright), because that is how the sequence will be heard.

---

## 3. Perception (task D)

### Takeaway
No study from 2015–2026 was found in which listeners preferred a tail smoother than noise. Two results caution against expecting it. Thresholds for slow level and pitch movement are available and tell how far the energy gain and any modulation may go.

### Cited findings

**Smoother than noise?**
- Heldmann and Schlecht 2021, 11 experienced listeners, remote test, T60 1.44 s. Reference (100, "certainly colorless") = decaying Gaussian noise. [READ, full paper] — [DAFx20in21](https://dafx2020.mdw.ac.at/proceedings/papers/DAFx20in21_paper_17.pdf)
  - 10,000 and 20,000 equally strong modes: medians 72 and 69. 1,000 modes: certainly coloured.
  - The wider the spread of mode strengths, the more coloured. A few strong modes do more harm than many weak ones.
  - An all-pass network with nearly equal modes: 68, the best of five networks. None reached the noise.
  - The authors note that spectral flatness does not solve temporal roughness.
- Dal Santo et al. 2024, 14 listeners, reference = Gaussian noise: small networks optimised for a flat response had medians of 74, 82.5 and 70 (4, 6 and 8 lines, without decay), all better than before optimisation and all below the reference. [READ] — [arXiv 2402.11216](https://arxiv.org/html/2402.11216v1)
- In both tests noise is the top of the scale by design, so "better than noise" could not show up.

**Held notes**
- Griesinger 1995 replaced the steady background between louder tone bursts with decaying reverberation that varied at random. Listeners still heard a tone of constant level. [SNIPPET] — [paper](http://ecousticsystems.com/sites/default/files/library/howloud.pdf)
- A 2006 thesis on a hybrid reverberator reports that on flute, piano and voice its tail was sometimes preferred to the convolution, because it did not copy the modes of the room. [SNIPPET, not checked in the text] — [Stewart](https://theleadingzero.com/research/papers/mscthesis.pdf)
- Still no controlled test of note-to-note differences in reverberation.

**Slow movement of level and pitch**
- Whiteford and Oxenham 2015, 100 young listeners, 500 Hz tone. [READ] — [PMC4654737](https://pmc.ncbi.nlm.nih.gov/articles/PMC4654737/), [DOI](https://doi.org/10.1121/1.4935018) (PubMed)
  - Frequency modulation: 0.6 % peak to peak at 1 Hz, 0.81 % at 20 Hz.
  - Amplitude modulation: −17.6 dB at 1 Hz, −25.0 dB at 20 Hz (20 log m).
- Schlecht and Habets 2015: turning the feedback matrix makes many small amplitude modulations at once; their complexity makes artefacts less noticeable, and a listening test found the tail improved. [READ, abstract, PubMed] — [DOI](https://doi.org/10.1121/1.4928394)
- Griesinger 1991 on moving delays: in one channel the margin between "free from colour" and "audible pitch problems" on piano or clarinet is small. [SNIPPET] — [paper](https://www.academia.edu/105910718/Improving_room_acoustics_through_time_variant_synthetic_reverberation)

**Correlation between the ears**
- The smallest noticeable change is about 0.015 from a correlation of +1, but 0.65 upwards and 0.80 downwards from 0. [SNIPPET] — [Lüddemann et al. 2009](https://proceedings.isaar.eu/index.php/isaarproc/article/download/2009-19/191/406). Other papers quote 0.3 to 0.5 from 0. [SNIPPET, seen in the same searches, original not opened]
- Walther and Faller 2013 measured it from the correlation of a real diffuse field, in single auditory bands from 165 to 1500 Hz. [READ, abstract, PubMed] — [DOI](https://doi.org/10.1121/1.4790473)
- Differences of decay between *directions* are heard, and more so the larger they are: Alary et al. 2021. [READ, abstract, PubMed] — [DOI](https://doi.org/10.1121/10.0004770)

### Inferences
- [INFERENCE] −17.6 dB is 2.3 dB peak to trough; −25 dB is 1 dB. On a held tone the energy gain may move by about ±1 dB at 1 Hz, and by less than ±0.5 dB at 20 Hz, without being heard. This replaces the rougher "±0.5 dB at a few hertz" of the earlier note.
- [INFERENCE] 0.6 % is ±5 cents, that is ±1.5 Hz at 500 Hz and ±0.3 Hz at 100 Hz.
- [INFERENCE] The two noise-referenced tests argue for density first and evenness second. A tail that is even *because it has few modes* loses to noise; the design here keeps the density of noise.
- [INFERENCE] The honest claim, if the listening tests agree, is "every note gets the same reverb", not "smoother than noise".

---

## 4. Numerical traps (task E)

### Takeaway
Four things can spoil the design: the staircase of the decay inside a partition, the circular wrap caused by a gain per bin, steps at every hop when gains or phases change, and the comb of any loop placed after the memory. Each has a cheap cure.

### 4.1 Staircase decay inside a partition
- One gain per step means a decay in steps of `D = 60·B/(fs·T60)` dB: 1.3 dB for B = 1024 at 48 kHz and T60 = 1 s; 5 dB for B = 2048 and T60 = 0.5 s. [INFERENCE]
- Its first harmonic modulates the level by `m ≈ 0.037·D`. It meets the 20 Hz threshold above (m = 0.056) at D ≈ 1.5 dB. Without a cure, stay under 0.75 dB, that is `B ≤ fs·T60/80`. [INFERENCE]
- **How others did it.** Tsingos relies on 50 % overlap-add to smooth the steps. [READ] — [paper](http://www-sop.inria.fr/reves/Nicolas.Tsingos/publis/ntsin_aes35_reverb.pdf). Aknin and Badeau use powers of time (§1.1).
- **Cure** [INFERENCE]: two sets of fixed spectra, `H0` from the noise and `H1` from the noise times time counted from the middle of the partition. Then `Y = S0 − α(k)·S1`, where `S0` and `S1` are the two sums over the memory and `α = 6.91/(fs·T60)`.
  - Remaining error `0.0144·D²` dB: 0.13 dB at D = 3, 0.36 dB at D = 5. A third set (time squared) brings D = 5 to 0.03 dB.
  - Because `α(k)` is the same for all partitions, it multiplies once, after the sums.

### 4.2 Circular wrap from a gain per bin
- A frame of length N is free from time aliasing only if `N ≥ M + L − 1`, with M the block and L the filter. [READ] — [J. O. Smith, SASP](https://ccrma.stanford.edu/~jos/sasp/Time_Varying_OLA_Modifications.html). A gain that varies from bin to bin lengthens the filter; smoothing it across frequency shortens it again. [SNIPPET] — [Allen 2017](https://www.jamminpower.org/PDF/JAM/Implementation%20Note%20for%20STFT%20Processing%202017.pdf)
- Tsingos multiplied spectra without zero padding and found that a Hann window "limits audible aliasing". [READ] — [paper](http://www-sop.inria.fr/reves/Nicolas.Tsingos/publis/ntsin_aes35_reverb.pdf)
- **How long the filter becomes** [INFERENCE]. After an age `t` the accumulated gain is `exp(−6.91·t/T60(f))`. Its impulse response is centred on zero, with an r.m.s. half-width

      τ(t) = 1.10 · (t/T60) · |d ln T60/df|      seconds

  For a curve that changes by a factor of 2 in one octave around `f0`, and at −30 dB, that is `0.54/f0`: 5.4 ms at 100 Hz, 1.1 ms at 500 Hz, 0.3 ms at 2 kHz.
- **How much wraps** [INFERENCE]. With blocks of P samples, partitions of M and a guard of G samples on each side, the share of that partition's energy that lands in the wrong place is `⟨(|n| − G)₊²⟩ / (2PM)`: half the square of (spread beyond the guard / partition length). For P = M = 2048 at 48 kHz, the same curve and a bell-shaped spread:

| Guard | around 100 Hz | around 500 Hz |
|---|---|---|
| 0 | −21 dB | −35 dB |
| 128 samples | −25 dB | −60 dB |
| 512 samples | −40 dB | below −80 dB |

  These are relative to a partition already 30 dB down. Summed over the whole tail, without a guard: `((fs/(4πM))·|d ln T60/df|)²`, or −35 dB at 100 Hz.
- **Cures** [INFERENCE], in order of price:
  1. Long partitions: the wrap falls with the square of their length. That is why §4.1 matters.
  2. Limit the slope of the T60 curve in *hertz*, not in octaves: guard ≥ `1.4·|d ln T60/df|` seconds covers 2.6 half-widths at −30 dB. A guard of 128 samples (2.7 ms) is right above about 500 Hz for 2:1 per octave. Below that, ease the curve or widen the guard.
  3. Centre the partition in its frame. The spread is symmetric, and the half that points backwards in time is harmless because these partitions start late.
- Applying the gain again at every step does not build up any further error: j steps are one gain `a^j`, and the formulas above already describe it for any age. [INFERENCE]

### 4.3 Steps at every hop
- Changing a filter instantly at a block border makes a discontinuity; the known remedies are a crossfade or partition-by-partition replacement. [READ] — [Brandtsegg et al. 2018](https://www.mdpi.com/2076-3417/8/1/103). A synthesis window acts as a low-pass on the movement of every tap. [READ] — [SASP](https://ccrma.stanford.edu/~jos/sasp/Time_Varying_OLA_Modifications.html)
- Phase turned in steps leaves an error of `2π·f_d·B/fs/√12`: −39 dB for 0.3 Hz and B = 1024, −28 dB for 1 Hz, −27 dB for 0.3 Hz and B = 4096. [INFERENCE]
- **Cure** [INFERENCE]: for output gains, two inverse transforms per hop (old and new gain) joined by a crossfade in time. It costs one more inverse transform per channel, nothing next to the products. For movement, split the partitions into a few groups with their own inverse transform, and move each group in the time domain.
- A phase that jumps from bin to bin has an impulse response as long as the frame, so it wraps completely (§4.2). Only a phase that is constant or a straight line across a wide band is safe. [INFERENCE]

### 4.4 What comes after the memory
- **A loop adds a comb.** If the content re-enters after L seconds with gain `ρ = 10^(−3L/T60)`, held notes vary by about `6.1·ρ` dB (standard deviation) on top of the rest. For L = 2 s: 0.2 dB at T60 4 s, 1.1 dB at 8 s, 2.5 dB at 15 s. Longer decays need the energy law, or a dense network instead of a loop. [INFERENCE]
- **Freeze is not solved by `a = 1` alone.** The gain keeps the memory intact, but after L seconds the block leaves it. Level then depends on the hand-over, band by band. [INFERENCE] See idea 7.

### 4.5 Smaller ones [INFERENCE]
- **Rewriting the memory** at every hop costs a store per value, rounds again and again, and makes denormal numbers. Idea 1 avoids all three.
- **Leakage in the energy comparison.** A block without a window leaks strong lows into quiet highs. Compare energies taken from the same frames, with the same leakage on both sides, and ignore bands more than about 40 dB under the loudest neighbour.
- **Borders between partition sizes.** The age at which a gain is applied must be the same on both sides, or the decay has a step there.
- **Smoothing T60 curves** should act on `1/T60` (the decay rate), which is what adds up, not on T60.

---

## 5. Original ideas suggested by the gaps (all INFERENCE)

1. **A memory that is never rewritten.** Store the *curves*, not the products: `Y = X₀H₀ + a_m·(X₁H₁ + a_(m−1)·(X₂H₂ + …))`, evaluated from the oldest block inwards (Horner). It gives exactly the product of the gains each block has met. Two real multiplications per bin and block, one shared history of curves for all channels, no rounding that builds up, and freeze is just a run of ones.
2. **Two sums instead of two partitions.** `Y = S0 − α·S1` (§4.1): the decay slope inside long partitions with one extra product per block, the correction applied once.
3. **Growth without risk.** A finite memory is stable for `a > 1`. Swells, reversed and gated tails, or lows that bloom while highs fall, become curves that can be automated. The recursive part must still receive `a ≤ 1`.
4. **The energy law for two multiplications.** The energy a band should have obeys `E_m(k) = |X_m(k)|² + a_m(k)²·E_(m−1)(k)`. That one-pole law covers the whole tail, network included. Subtracting what leaves the memory gives the share of the memory; the difference is what the network must deliver. So the hand-over can be levelled live, band by band.
5. **Even notes by design first, by gain after.** Put the evenness into the sequence (§2.3), and let the adaptive gain handle only long decays and the loop. Its range can then shrink from ±6 to about ±2–3 dB, with less risk of pumping.
6. **Freedom spent by band**: held notes in the lows and mids, flat envelopes in the highs, nothing on channel correlation above 500 Hz (§2.3, §2.4).
7. **Freeze by reading on.** Hold the stored blocks and let the *index of the fixed spectra* advance: `Y_m = Σ_j X_j·H_((j+m) mod J)`. It continues exactly the tail with `a = 1`, at exact level, without touching the network. To avoid hearing the same noise again after one round, turn the stereo plane by 90° at each round (left becomes right, right becomes minus left): with uncorrelated channels each ear meets new noise for two rounds, and the total energy does not change for any source position.
8. **The turn, not a dispersion, against repetition.** The same 90° turn works for any loop placed after the memory. It delays no frequency, so it adds no smear and leaves the timing of the decay alone.
9. **Several slopes for free.** The gain of block j can be any sum `Σ_s w_s·a_s^j`. Coupled spaces need no second engine.
10. **A test that separates the two evennesses.** Four tails at equal spectrum: noise; empty zone only; flat bands only; both. Held flute or voice for the first, snare for the second. It shows which half of the budget is worth keeping.

---

## 6. Gaps

- Not read directly: Vilkamo et al. 2011, Kohlrausch et al. 1997 and the book chapter, Greenblatt et al. 2010, Griesinger 1991 and 1995, the 2006 thesis, Lüddemann et al. 2009 (search extracts only). The two "held note" items in §3 should be checked in the text before anyone quotes them.
- The papers on crossfading inside the DFT domain (Wefers and Vorländer 2014; Franck 2014) were seen only as abstracts. [SNIPPET] — [Wefers](https://www.researchgate.net/publication/280979516_Efficient_time-varying_FIR_filtering_using_crossfading_implemented_in_the_DFT_domain), [Franck](https://publica.fraunhofer.de/handle/publica/390664)
- No published figure for low-noise noise in many bands at once, or for bands and lags together. The residuals in §2.4 are aims, not results.
- The formulas of §2.3, §4 and §5 were derived on paper. The variance formula assumes a sequence that is noise-like outside the conditions; the wrap table assumes a bell-shaped spread. Both take minutes to check on a computer.
- No listening data on a loop of 1–3 s hidden by a turn of the stereo plane.
- Searches were in English, with one query each in Chinese and Japanese.
