# Blind estimation and matching of reverberation from a recording (state of December 2026)

Study only. No program, model or benchmark was run on this computer for these notes.

**Idea judged here ("hear a space"):** from a dialogue take, a vocal, a stem or a whole song, estimate T60 per band, direct-to-reverberant ratio (DRR), pre-delay, colour and width, set the plug-in's own controls, and show an honest uncertainty.

**Marks used on every claim**
- [READ]: on the page or in the PDF itself. HTML pages were read through a page-extraction tool, so check a table against the paper before quoting it in public. PDFs were read directly.
- [READ-FIG]: read by eye off a plotted figure, about ±2 units.
- [SNIPPET]: seen only in a search result.
- [INFERENCE]: my own reasoning or arithmetic.
- Items marked "PubMed" come from abstracts retrieved from PubMed, with the DOI.

**Decision numbers (sources in the sections below)**
1. The closest published system (2.05 M parameters, 4 s of speech at 48 kHz, drives an 8-line FDN with octave-band decay) has a median T30 error of about 22 % at 125 Hz, 15 % at 250 Hz and 10–12 % from 500 Hz to 8 kHz [READ-FIG].
2. A network of only 8,737 parameters reaches T60 RMSE 0.16 s, correlation 0.92, and DRR RMSE 3.0 dB on real rooms never heard before, from 4 s of speech. Size is not the bottleneck [READ].
3. On music the only neural test (2020, 8 s excerpts) fails: T60 error 126–152 %, DRR RMSE 5.0–5.7 dB. A 2014 signal-processing method with 2–5 minutes of anechoic music at DRR 0 dB gets 22 % on T30 and 11 % on EDT [READ].
4. The ear: 5 % is the ISO figure; laboratory studies go from 3 % [SNIPPET] to 39 % [READ]; with speech in a realistic scene 15–33 % is needed to notice a T60 difference (4 listeners) [READ]. DRR: 2–3 dB in the best case or 5–6 dB, depending on the study [READ].
5. An expert with 2 minutes and a commercial reverb scores about 63/100 for similarity to the target; the 2020 iZotope network about 61 overall, but only 55 on real field recordings [READ-FIG]. The product built on it is no longer sold [READ].
6. The Cramér-Rao bound says that one clean 20 dB decay in a 1 s room cannot give T60 better than about 14 % at 125 Hz and 5 % at 1 kHz (one standard deviation). With only 10 dB visible: 39 % and 14 % [INFERENCE, formula checked against two sources].

---

## 1. Blind estimation of T60 (full band and per band), DRR, clarity and volume, from speech and from music

### Takeaway
For speech the problem is half solved: small networks beat classic methods clearly, but no credible result on unseen rooms reaches 5 % per band. Music has almost no literature, and the only neural result is bad.

### Cited Findings

**1.1 Common benchmark: ACE Challenge evaluation set (real rooms, speech, ambient / fan / babble noise, SNR −1, 12, 18 dB)**

| Method | Parameters | T60 bias (s) | T60 MSE (RMSE) | T60 ρ | DRR bias / MSE / ρ | Mark |
|---|---|---|---|---|---|---|
| QA Reverb, sub-band signal processing (best T60 of the challenge) | – | −0.068 | 0.0648 (0.25 s) | 0.778 | 2.51 / 23.6 / 0.058 | [READ] |
| Octave sub-band method, row B | – | −0.104 | 0.0731 (0.27 s) | 0.738 | – | [READ] |
| Best machine-learning entry of 2015 (MLP) | – | −0.0967 | 0.104 (0.32 s) | 0.48 | −1.14 / 15.9 / 0.405 | [READ] |
| Best DRR of the challenge (beamspace, 3 microphones) | – | – | – | – | 1.07 / 8.14 / 0.577 | [READ] |
| Best single-microphone DRR (NIRAv2) | – | −0.179 | 0.198 | −0.02 | −1.85 / 14.8 / 0.558 | [READ] |
| Closed-form maximum likelihood, 2018 | – | −0.13 | 0.09 (0.30 s) | 0.69 | – | [READ] |
| CNN, Gamper & Tashev 2018 | 2,541 | 0.0304 | 0.0384 (0.20 s) | 0.836 | – | [READ] |
| CNN + augmentation, Bryan 2020 | 8,737 | −0.0264 | 0.0261 (0.16 s) | 0.920 | 0.81 / 8.98 (3.0 dB) / 0.708 | [READ] |

- Sources: [ACE report, 31 T60 and 33 DRR entries](https://ar5iv.labs.arxiv.org/html/1606.03365); [Löllmann et al., EUSIPCO 2018](https://new.eurasip.org/Proceedings/Eusipco/Eusipco2018/papers/1570437986.pdf); [Gamper & Tashev, IWAENC 2018](https://microsoft.com/en-us/research/uploads/prod/2018/09/Blind_reverberation_time_estimation_Gamper_IWAENC_2018.pdf); [Bryan, arXiv 1909.03642](https://ar5iv.labs.arxiv.org/html/1909.03642). RMSE values are my square roots [INFERENCE].
- [READ] Gamper & Tashev: on the training set the same network has MSE 0.0125 and ρ 0.953, so generalisation, not fitting, is the limit. Errors grow with T60. More parameters brought little or overfitting. Speed about 20× real time, 95 % of it in feature preparation. — [PDF](https://microsoft.com/en-us/research/uploads/prod/2018/09/Blind_reverberation_time_estimation_Gamper_IWAENC_2018.pdf)
- [READ] Bryan's gain came from data, not architecture. He took **16 measured impulse responses**, changed each one's T60 (0.1–1.5 s, uniform) and DRR (−6 to 18 dB, uniform) parametrically, 500 times each, and obtained 8,000 responses. The same augmentation raised the older network from ρ 0.836 to 0.909. — [arXiv 1909.03642](https://ar5iv.labs.arxiv.org/html/1909.03642)
- [SNIPPET] A 2012 comparison of three classic methods: within 0.2 s for T60 ≤ 0.8 s and SNR ≥ 30 dB. — [Gaubitch et al. 2012](https://www.commsp.ee.ic.ac.uk/~ndg/papers/Gaubitch2012.pdf)

**1.2 Per octave band (what this plug-in needs)**

| Band | T60 MAE, blind (s) | T60 ρ, blind | Same pipeline fed with the true IR (s) | C50 MAE, blind (dB) | Median T30 error of the FDN system | Older ARP-net |
|---|---|---|---|---|---|---|
| 125 Hz | 0.130 | 0.911 | 0.073 | 2.99 | ~22 % | ~31 % |
| 250 Hz | 0.107 | 0.940 | 0.058 | 2.34 | ~15 % | ~28 % |
| 500 Hz | 0.101 | 0.956 | 0.054 | 2.09 | ~11 % | ~29 % |
| 1 kHz | 0.095 | 0.962 | 0.050 | 2.05 | ~11 % | ~29 % |
| 2 kHz | 0.091 | 0.963 | 0.051 | 2.08 | ~10 % | ~29 % |
| 4 kHz | 0.085 | 0.952 | 0.051 | 2.23 | ~10 % | ~29 % |
| 8 kHz | 0.089 | 0.901 | 0.052 | 2.72 | ~12 % | ~41 % |

- Columns 2–5 [READ]: 4 s of speech, 6,269 measured IRs from eight sources, eight-fold cross-validation; test IRs and speech unseen, but the page does not say that whole *rooms* are held out. — [Götz et al., IWAENC 2024](https://arxiv.org/html/2407.19989v1)
- Columns 6–7 [READ-FIG]: 4 s of speech at 48 kHz, IRs from eleven named public sets, disjoint splits of IRs and speech. The error distributions have long tails above 50 %. C50 median error about 4 dB at 125 Hz and about 2 dB elsewhere. The authors say the lowest and highest bands are the hardest because speech does not excite them. — [Götz, Dal Santo, Schlecht, Välimäki, Habets, arXiv 2510.23158](https://arxiv.org/pdf/2510.23158)
- [READ] Two-channel network with Gaussian outputs (mean and variance), 3 s, simulated rooms: MAE 0.39 / 0.31 / 0.23 / 0.19 / 0.17 / 0.14 s from 125 Hz to 4 kHz with one position; 0.32 / 0.25 / 0.17 / 0.15 / 0.12 / 0.11 s with five positions. In three configurations of a real room: 0.134 s (one position) and 0.062 s (five positions, inter-channel features). — [Srivastava et al., WASPAA 2021](https://ar5iv.labs.arxiv.org/html/2107.13832)
- No published blind result was found for the 31.5, 63 Hz and 16 kHz bands.

**1.3 Larger, transformer and self-supervised models, 2021–2026 (all on speech)**
- [READ] Attention-only model, **85.3 M** parameters, 4 s, 21 real rooms: T60 ρ 0.968, median error 0.31 s, MAE 0.61 s over a very wide range; volume ρ 0.83–0.89. The CNN of 13 k parameters in the same table has ρ 0.913. — [Wang et al. 2024](https://arxiv.org/html/2402.16003v2)
- [READ] Self-supervised version (SS-BRPE): T60 ρ 0.972, median error 0.08 s, MAE 0.39 s, rooms of 12–21,000 m³ and T60 0.41–19.7 s. With half of the labelled rooms ρ stays at 0.966. Pre-trained on about 2 million AudioSet clips and LibriSpeech. — [arXiv 2409.05212](https://arxiv.org/html/2409.05212v1)
- [READ] DARAS, split by room (55 real rooms, 5 s, 16 kHz, no noise):

  | System | T60 ρ | T60 error | DRR RMSE | DRR bias |
  |---|---|---|---|---|
  | FiNS | 0.817 | 14.1 % | 7.4 dB | −5.0 dB |
  | BERP | 0.921 | −6.7 % | 6.3 dB | −4.3 dB |
  | DARAS | 0.932 | −5.9 % | 4.4 dB | −3.3 dB |

  — [arXiv 2507.08135](https://arxiv.org/html/2507.08135). The percentages look like signed means, so they hide the spread [INFERENCE].
- [READ] BERP reports T60 MAE 0.016 s and C80 MAE 0.23 dB on "real" data. **Do not use as a target**: clips are split at random, IRs are repeated, and the page describes no split by room. — [arXiv 2405.04476v7](https://arxiv.org/html/2405.04476v7)
- [READ] Rec-RIR (3.1 M parameters, 35.2 GMAC/s, 16 kHz, offline) has the best credible figures found: measured ACE responses, speech, 20 dB SNR: **T60 MAE 0.069 s, DRR MAE 0.68 dB, C50 MAE 0.86 dB**. Same test: FiNS 0.113 s / 2.15 dB / 6.49 dB; BUDDy 0.122 s / 3.67 dB / 4.11 dB. Trained only on simulated IRs with T60 0.2–1.5 s; output limited to about 0.96 s. — [arXiv 2509.15628v2](https://arxiv.org/html/2509.15628v2)
- [READ] Contrastive embedding (237 k parameters, 4 s, simulated rooms): T60 RMSE 0.21 s, C50 RMSE 1.76–2.08 dB. — [arXiv 2302.11205](https://ar5iv.labs.arxiv.org/html/2302.11205)
- [READ] Phase features at low frequency: T60 ρ 0.916 → 0.946, volume ρ 0.574 → 0.648 (16 real test rooms). — [Ick et al. 2023](https://ar5iv.labs.arxiv.org/html/2303.07449)
- [READ] CRNN of 369 k parameters, 8 s, non-stationary noise: MAE T60 0.21 s, DRR 2.91, C50 5.95, C80 6.60 (dB assumed). — [López, Callens, Cernak 2021](https://ar5iv.labs.arxiv.org/html/2109.14436)
- [READ] CRNN of 5,611 parameters: error 18.9 % and ρ 0.93 in a static room, 50.9 % when the room changes during the take, reduced to 23.9 % by training on changing rooms. — [Götz et al. 2022](https://arxiv.org/pdf/2202.11790)
- [READ] Reverberant speech plus a floor plan lowers the T30 error from 31.5 % to 19.9 % (November 2026). — [arXiv 2611.11834](https://arxiv.org/abs/2611.11834)

**1.4 Music: everything that was found**

| Study | Signal and conditions | Result | Mark |
|---|---|---|---|
| Callens & Cernak 2020, CRNN 0.37–1.74 M | MUSAN music, 8 s, 306 training and 100 test IRs, SNR 0–15 dB, six octave bands averaged | T60 error **126–152 %**, RMSE 0.6 s; C50 RMSE 10.9–12.0 dB; DRR RMSE **5.0–5.7 dB** | [READ] |
| Same networks on speech | same | T60 50–65 %, RMSE 0.3–0.4 s; C50 RMSE 6.4–6.9 dB; DRR RMSE 3.0–3.3 dB | [READ] |
| Adrian & Bitzer 2014, cepstral mean, no network | anechoic orchestra and choir, **2–5 minutes**, 33 test IRs, T30 0.3–3 s, DRR forced to 0 dB, no noise | T30: median deviation **22 %**, spread 0.37 s, ρ 0.90. EDT: **11 %**, 0.13 s, ρ 0.98 | [READ] |
| Maximum likelihood / spectral decay, same music | same | T30: 53 % / 46 %, ρ 0.59 / 0.42 | [READ] |
| Kendrick et al. 2008 (network on envelope spectrum; maximum likelihood) | speech and music | Speech: T60 within one difference limen. Music: nearly all EDT within a limen, the rest not good enough; clarity spoiled by the natural decay of the sources | [READ, PubMed abstract] |
| Kendrick thesis | speech and music | needs hours of music or many minutes of speech | [SNIPPET] |

- Sources: [Callens & Cernak](https://arxiv.org/pdf/2010.11167); [Adrian & Bitzer, EUSIPCO 2014](https://new.eurasip.org/Proceedings/Eusipco/Eusipco2014/HTML/papers/1569924725.pdf); Kendrick et al., JASA 124(1), [doi 10.1121/1.2931960](https://doi.org/10.1121/1.2931960); [thesis record](https://salford-repository.worktribe.com/output/1452157/blind-estimation-of-room-acoustic-parameters-from-speech-and-music-signals).
- [READ] Reasons given for the failure: instruments do not stop sharply, so few free decays exist, and commercial music already carries added reverb, which biases training labels. Adding music to the training set *improved* results on speech (T60 54 → 50 %). — [Callens & Cernak](https://arxiv.org/pdf/2010.11167)
- [READ] The cepstral method works only when reverb is strong: above 0 dB DRR the room leaves too little trace. — [Adrian & Bitzer](https://new.eurasip.org/Proceedings/Eusipco/Eusipco2014/HTML/papers/1569924725.pdf)
- [READ, PubMed abstract] Speech is the better probe because of its silences, but music is needed to measure low frequencies. — [doi 10.1121/1.2931960](https://doi.org/10.1121/1.2931960)

**1.5 Seconds of audio**
- [READ] 4 s is the usual input (Gamper, Bryan, Götz, Wang); 8 s for Callens; 5 s for DARAS and Gencho; 2.7 s for FiNS.
- [READ] To reach the same volume error as the 85 M model with 1.2 s, the CRNN needs 2.0 s and the small CNN 2.8 s. — [Wang et al. 2024](https://arxiv.org/html/2402.16003v2)
- [READ] iZotope asked for at least 3 s of reverberant dialogue, no long silences, no stationary noise, and advised trying several regions because the suggestion changes with the region. — [iZotope](https://www.izotope.com/en/learn/the-technology-behind-the-reverb-module.html)

### Inferences
- [INFERENCE] For dialogue and solo voice, a target worth a pilot is a median T60 error ≤ 12 % from 500 Hz to 8 kHz, ≤ 20 % at 125–250 Hz, and DRR RMSE ≤ 3 dB, on **rooms never seen in training**. Anything better than that on a first try suggests a leak in the split.
- [INFERENCE] 10 k–500 k parameters are enough. From 2.5 k to 85 M the correlation goes from about 0.84–0.92 to 0.97, while the data recipe alone moved it from 0.84 to 0.91.
- [INFERENCE] Bryan's recipe fits this plug-in unusually well: its engine already realises any T60(f) law, so it can generate the labelled data itself, exactly, without dataset licences.
- [INFERENCE] "Hear a full song" has no support in the literature. EDT-like quantities are more reachable than late T60, and only with minutes of audio and audible reverb.
- [INFERENCE] The bands at 31.5, 63 Hz and 16 kHz should be extrapolated by rule and shown as "not measured".

### Gaps
- No neural study of blind T60 / DRR on music after 2020, and none on singing, drums or full mixes, was found in searches of December 2026.
- ACE sub-band (1/3-octave) result tables were not retrieved.
- No study of the effect of bus compression or limiting on blind estimates was found.
- No published calibration test (does a stated 80 % interval contain the truth 80 % of the time?) was found for any blind room estimator.
- Error against seconds of audio beyond 8 s is unpublished for neural models.

---

## 2. Blind impulse-response estimation, acoustic matching, reverb conversion, differentiable reverbs

### Takeaway
Listeners judge the best systems "close, not identical": 60–77 out of 100 where scores are published. The gap between training material and real recordings is the main failure, followed by music, dry mixes, extreme bands and processing after the reverb.

### Cited Findings

**2.1 Systems that set the controls of a reverb (closest to our idea)**

| System | What it does | Data | Result | Mark |
|---|---|---|---|---|
| iZotope, Sarroff & Michaels, DAFx 2020 | 2-layer bidirectional GRU on a 16 kHz STFT → 21 parameters or 90 presets of a commercial reverb, plus wet mix | VCTK and emotional speech through the plug-in | similarity 0–100, 28 listeners, 16 trials of 3–10 s: reference ~95, **human expert (max 120 s) ~63**, regression ~61, preset classifier ~54, random ~18 | [READ-FIG] |
| Same, 8 synthetic trials | | | human ~63, regression ~68 | [READ-FIG] |
| Same, 8 **real field recordings** | | | human ~64, regression **~55**, classifier ~43, random ~24; all differences significant | [READ-FIG] |
| ARP-net, Lee, Choi, Lee, TASLP 2022 | 7.3 M encoder → differentiable velvet-noise or FDN reverb | 2.5 s, 48 kHz, 200 k simulated IRs | end-to-end median about 70–80, matching parameters only: below 60; 11 listeners | [READ] |
| Götz et al. 2025, FDN | 2.05 M → tone filter, per-line octave decay filters, feedback matrix, direct gain; fixed delays | about 18 h, EARS speech | errors in 1.2; Fréchet distance 0.109 against 0.523 for ARP-net; **no listening test** | [READ] |
| ST-ITO, ISMIR 2024 | optimises plug-in parameters at inference, about 1 minute per match | music and speech | one parameter at a time, 3 trials × 4 settings, different source: reverb size / decay ρ 0.945–0.969 | [READ] |
| Vocal effect transfer with a prior, WASPAA 2025 | 130 parameters incl. FDN reverb and delay, single vocals | 365 private presets | 16 listeners, best system rated highest but not significantly better than plain regression (p = 0.117); parameter error only 33 % lower than ST-ITO | [READ] |
| Blind effect-graph estimation, ICASSP 2023 | finds the chain and its settings | singing / drums | similarity 75.6 on unseen singers, **46.4 on unseen drums** (69.8 seen); reverb split by band was missed | [READ] |

- Sources: [Sarroff & Michaels](http://dafx2020.mdw.ac.at/proceedings/papers/DAFx2020_paper_5.pdf); [Lee et al. 2022](https://ar5iv.labs.arxiv.org/html/2105.13940); [Götz et al. 2025](https://arxiv.org/html/2510.23158); [ST-ITO](https://arxiv.org/html/2410.21233); [Yu et al. 2025](https://arxiv.org/html/2505.11315); [Lee et al. 2023, graphs](https://ar5iv.labs.arxiv.org/html/2303.08610).
- [READ] iZotope's Dialogue Match, the product built on the first system, is no longer sold (support ran until 24 September 2026). The maker warned that stationary noise makes the network overestimate the reverb and that quiet tails reduce accuracy. — [iZotope](https://www.izotope.com/en/learn/the-technology-behind-the-reverb-module.html)
- [SNIPPET] Accentize Chameleon is the main product alive: profile "in seconds", training on more than 30,000 rooms, also sets dry/wet, width and pre-delay, exports the IR as WAV. No accuracy figures and no minimum length published. — [KVR](https://www.kvraudio.com/product/chameleon-by-accentize); [Gearnews](https://www.gearnews.com/accentize-chameleon-reverb-matching-plug-in/)

**2.2 Systems that output an impulse response or transform the audio**

| System | Test | Result | Mark |
|---|---|---|---|
| Su, Jin, Finkelstein, ICASSP 2020: 16-number embedding + nearest stored IR, or a WaveNet | speech, 70 held-out IRs, seamlessness 1–5, 3,000 crowd tasks | nearest IR ~4.2, network ~3.7–4.1, untreated ~2.6–2.7, reference ~4.6; with real noise the nearest-IR method falls to ~3.6–3.9 | [READ-FIG] |
| FiNS, WASPAA 2021 | 48 kHz, 2.7 s; trained on one company's measured IRs, also tested on ACE | in domain T60 ρ 0.65, DRR RMSE 2.1 dB; **on ACE DRR bias −5.8 dB, RMSE 6.6 dB**; best system for listeners but distinguishable from the reference | [READ] |
| Lee, Choi, Lee, WASPAA 2023 (token transformer) | 44.1 kHz, 1.1 s IR, 47 test rooms | T30 error 12 %, DRR 3.25 dB, C50 1.69 dB, similarity **74.9 ± 5.1**; matching from another speaker 66.2 ± 6.3; velvet-noise baseline 57.3 | [READ] |
| BUDDy, IWAENC 2024 / TASLP 2025 (diffusion, unsupervised) | speech and singing | the room is an exponential decay with one weight and one rate in 26 bands (39 for singing at 44.1 kHz): **the same law as this plug-in**. Beats FiNS at low and mid frequencies in unseen conditions, weaker at high frequencies; many optimisation steps on a workstation GPU | [READ] |
| Gencho, ICASSP 2026 (diffusion transformer) | 48 kHz, 5 s, 1 s IR, unseen domain | T60 error 13.6 %, EDT 35 %, DRR MAE 4.0 dB; improved FiNS 14.2 % / 15.5 % / 2.3 dB; original FiNS **52 %** | [READ] |
| MMAudioReverbs 2026 | simulated scenes, 2.56 s | T60 MAE 52 ms, DRR 2.4 dB from audio alone; a picture did not help T60 | [READ] |
| PromptReverb 2025 (text / image → IR) | 1,957 IRs | mean T60 error +8.8 % but **median −34 %**; 1.5 billion parameters; 9 listeners rated it above the true responses (3.79 against 3.32 out of 5), a result the authors themselves doubt | [READ] |
| Koo, Paik, Lee, ICASSP 2021 (reverb conversion of vocals) | 32 h of dry vocals, commercial plug-in reverbs, 20 listeners | output judged closer in space to the target than to the untreated input: 64.8 % of cases; 85.7 % when drying, **43.9 % when adding reverb** (guessing would be 50 %, my reading) | [READ] |
| Verma, Chafe, Berger 2022 (classical music) | 3 s patches, 200 simulated rooms | opinion score 3.6 against 4.1 for the truth, about 100 ratings; learned distance to the target room only reduced from 0.95 to 0.6 | [READ] |
| AnyRIR 2025 (**not blind**: needs the clean version of the music) | 30 s of music | IR error −42 dB in stationary noise, −36 dB with coughs and steps | [READ] |

- Sources: [Su et al.](https://pixl.cs.princeton.edu/gfx/pubs/Su_2020_AMB/Su_Acoustic_Matching_ICASSP2020.pdf); [FiNS](https://ar5iv.labs.arxiv.org/html/2107.07503); [Lee 2023](https://ar5iv.labs.arxiv.org/html/2311.02581); [BUDDy](https://arxiv.org/html/2408.07472v2); [Gencho](https://arxiv.org/html/2602.09233v1); [MMAudioReverbs](https://arxiv.org/html/2605.00431); [PromptReverb](https://arxiv.org/html/2510.22439v2); [Koo et al.](https://ar5iv.labs.arxiv.org/html/2103.02147); [Verma et al.](https://ar5iv.labs.arxiv.org/html/2210.15750); [AnyRIR](https://arxiv.org/html/2510.17788v1).

**2.3 Differentiable FDN work with a known impulse response (the ceiling of the synthesis side)**
- [SNIPPET] RIR2FDN (DAFx 2024): seven rooms, three sources, rated closer to the target than the end-to-end network in most conditions; an indistinguishable copy of a measured room remains an open problem. — [Aalto](https://research.aalto.fi/en/publications/rir2fdn-an-improved-room-impulse-response-analysis-and-synthesis/)
- [READ] Fitting FDN filters to noisy IRs: T60 error 2.9–5.5 % when the loss models the noise; up to 105–121 % with a logarithmic or spectral loss that ignores it (attenuation-only test). — [arXiv 2512.16318](https://arxiv.org/html/2512.16318)
- [READ] The 2024 paper on similarity metrics for late reverberation contains no listening test. — [arXiv 2408.14836](https://arxiv.org/html/2408.14836)
- [READ] DecayFitNet (677 k parameters) finds up to three slopes from an energy decay curve with a median error of 0.27–0.47 dB, about 30× faster than the Bayesian method. It needs the IR. — [arXiv 2205.09644](https://arxiv.org/html/2205.09644)

**2.4 What fails, with evidence**
- [READ] **Training on the wrong kind of reverb.** Dereverberation of singing with plug-in reverbs: PESQ 2.23 when trained on natural rooms, 2.63 when trained on plug-in responses; magnitude error 0.14 against 0.08. — [ReverbFX 2025](https://arxiv.org/html/2505.20533v2)
- [READ] **Leaving the training rooms**: FiNS on ACE, original FiNS in Gencho's test, iZotope on field recordings (tables above).
- [READ] **Dry mixes**: above 0 dB DRR the cepstral method loses the room. — [Adrian & Bitzer](https://new.eurasip.org/Proceedings/Eusipco/Eusipco2014/HTML/papers/1569924725.pdf)
- [READ] **EQ and compression around the reverb**: named as an obstacle, never measured. — [Koo et al.](https://ar5iv.labs.arxiv.org/html/2103.02147)
- [READ] **Drums**: models made for speech lose their quality on drum stems, and early reflections are heard as part of the drum, so the "dry" target is ambiguous. — [arXiv 2605.10256](https://arxiv.org/html/2605.10256)
- [READ-FIG] **Long decays**: in Callens' plot the estimates saturate near 1.7 s for true values up to 2.8 s. — [PDF](https://arxiv.org/pdf/2010.11167)

**2.5 Open models**
- [READ] Rec-RIR: MIT, checkpoint in the repository ([GitHub](https://github.com/Audio-WestlakeU/Rec-RIR)); its training speech includes the whole EARS set, which is non-commercial ([paper](https://arxiv.org/html/2509.15628v2)). BERP: AGPL-3.0-or-later, weights on Hugging Face ([GitHub](https://github.com/Alizeded/BERP)). DecayFitNet: MIT ([GitHub](https://github.com/georg-goetz/DecayFitNet)). FLAMO: MIT ([GitHub](https://github.com/gdalsanto/flamo)).

### Inferences
- [INFERENCE] The realistic promise is "a starting point as good as an engineer's first two minutes", not "the same room".
- [INFERENCE] Training must mix natural rooms, artificial reverbs (free from the plug-in's own engine and other open reverbs) and post-processing: EQ, compression, limiting, codec, noise. The iZotope and ReverbFX results show what happens otherwise.
- [INFERENCE] A cheaper and more accurate mode needs no network. If the user owns the **dry and the wet version** of the same take, a regularised deconvolution gives the IR, and the plug-in's existing IR analysis does the rest. AnyRIR shows that 30 s of ordinary music is enough when the clean version is known.
- [INFERENCE] Nearest-neighbour search in a small embedding (Su et al.) maps naturally to "propose the three closest presets", a more forgiving product than exact numbers.
- [INFERENCE] Rec-RIR and BERP can serve as zero-training baselines when running programs is allowed again. A network of ours makes sense only if it beats them on unseen rooms and on music.

### Gaps
- No published test of blind matching on a full mix with several reverbs, or on heavily limited material.
- No accuracy figures for blind pre-delay or for stereo width of the reverb.
- Exact listening scores of FiNS, DARAS, BUDDy and ST-ITO exist only in figures that were not read.
- Accentize publishes no measurements.

---

## 3. What accuracy is enough for the ear

### Takeaway
Under laboratory comparison a T60 change of 3–6 % can be heard; with noise bands 22–25 %; with speech in a realistic scene 15–33 %. A blind estimate with 10–12 % error in the middle bands is therefore usually acceptable for voice and usually audible on percussion.

### Cited Findings

**3.1 Reverberation time and early decay time**

| Study | Conditions | Just noticeable difference | Mark |
|---|---|---|---|
| ISO 3382-1, after Seraphim 1958 | noise pulses | 5 % | [READ] via Blevins |
| Tsolias & Davies 2014 | music in five modelled halls, RT 0.89–2.3 s, 10 listeners | 3.2 % ± 0.6 % | [SNIPPET] |
| Same paper, review of others | – | small group 3.3, 4, 6 %; large group 9.6, 10, 24.5, 26 % | [SNIPPET] |
| Frissen et al. 2009 | noise burst and spoken word, RT about 1.8 s | about 6 % | [SNIPPET] |
| Blevins et al. 2013 | noise, RT 1, 2, 3 s | 22 % (earlier white-noise study, 30 listeners); others from 6 to 39 % | [READ] |
| Niaounakis & Davies 2002 | music in a control room, RT < 0.6 s | 0.042 s ± 0.015 s | [SNIPPET] |
| Klein et al. 2021 | binaural scene, sources at different positions, RT 0.39–0.62 s, only 4 experts | castanets 8–15 %, **speech 15–33 %, three voices 23 %**, all together 15 % | [READ] |
| Schneiderwind et al. 2026 | two seminar rooms, 0.4 s and 1.1 s | 0.1 s is enough to notice in the 1.1 s room; the source stays plausible with larger changes in the 0.4 s room | [READ] abstract page |
| Del Solar Dorrego & Vigeant 2022 | orchestra, three halls, 21 reliable listeners | **EDT 18 %** broadband, larger in single bands | [READ, PubMed] |

- Sources: [Blevins et al.](https://digitalcommons.unl.edu/archengfacpub/63); [Tsolias & Davies](https://salford-repository.worktribe.com/output/1379994/difference-limen-for-reverberation-time-in-auditoria); [Frissen et al.](https://hal.sorbonne-universite.fr/hal-01784628); [Niaounakis & Davies](https://salford-repository.worktribe.com/output/1466111/perception-of-reverberation-time-in-small-listening-rooms); [Klein et al.](https://research.facebook.com/file/1784430561898527/Towards-determining-thresholds-for-room-divergence--A-pilot-study-on-detection-thresholds.pdf); [Schneiderwind et al.](https://openresearch.surrey.ac.uk/esploro/outputs/journalArticle/Perceptual-effects-of-modified-late-reverberation/991096829002346); Del Solar Dorrego & Vigeant, [doi 10.1121/10.0009167](https://doi.org/10.1121/10.0009167).

**3.2 Clarity, DRR, pre-delay, width**

| Quantity | Finding | Mark |
|---|---|---|
| C80 | about 3 dB for concert and chamber halls, against 1 dB in ISO 3382 | [READ, PubMed] Vigeant et al. 2015, [doi 10.1121/1.4922955](https://doi.org/10.1121/1.4922955) |
| C80 | 0.7 dB (Cox 1993), 0.9 dB (Bradley 1999), 3.8 dB (Vigeant & Celmer 2010) | [SNIPPET] [Penn State](https://pure.psu.edu/en/publications/effect-of-experimental-design-on-the-results-of-clarity-index-jus/) |
| DRR | 2–3 dB around 0 and +10 dB; much worse at −10 and +20 dB; heard mainly through colour | [READ, PubMed] Larsen et al. 2008, [doi 10.1121/1.2936368](https://doi.org/10.1121/1.2936368) |
| DRR | 5–6 dB from 0 to 20 dB, for bursts, a syllable and an impulse | [READ, PubMed] Zahorik 2002, [doi 10.1121/1.1506692](https://doi.org/10.1121/1.1506692) |
| DRR, plausibility | experts notice only from −6 dB or +4.5 dB; slightly *more* reverb than real (−1.5 dB) was preferred | [READ] [Neidhardt & Schneiderwind 2021](https://pub.dega-akustik.de/DAGA_2021/data/articles/000527.pdf) |
| Initial time gap (nearest to pre-delay) | 7.4 ± 2.8 ms (cello), 10.2 ± 3.5 ms (trumpet), 17 listeners, gaps 22–220 ms | [READ] [Chen 2023](https://mdpi.com/2076-3417/13/21/11856) |
| Interaural correlation (width) | listeners are rather insensitive, except close to fully correlated | [READ, PubMed] Klockgether & van de Par 2016, [doi 10.1121/1.4964844](https://doi.org/10.1121/1.4964844) |

**3.3 Needed against achieved (speech, unseen data)**

| Quantity | Strict limit | In-context limit | Published blind error | Verdict [INFERENCE] |
|---|---|---|---|---|
| T60, 500 Hz–8 kHz | 5 % | 15–33 % (speech) | median 10–12 % | acceptable for voice, not for A/B on percussion |
| T60, 125–250 Hz | 5 % | not studied | median 15–22 % | borderline |
| DRR | 2–3 dB | −6 / +4.5 dB | RMSE 3.0 dB (8.7 k parameters); MAE 0.7 dB (3.1 M, laboratory test) | reachable |
| C50 / C80 | 1 dB | about 3 dB | MAE 2.0–3.0 dB per octave; 0.9 dB full band (Rec-RIR) | borderline |
| Pre-delay | 7–10 ms | – | nothing published | unknown |
| Width | – | low sensitivity | nothing published for stereo mixes | low risk, low value |

### Inferences
- [INFERENCE] A T60 error has little effect on the amount of reverb. With this plug-in's law (late energy proportional to T60) an error of +20 % adds 10·log10(1.2) = 0.8 dB, well under the DRR limen. The level is the more audible control and also the easier one to estimate.
- [INFERENCE] Judge the feature in limens per band, with two rulers: 5 % (strict) and 15 % (voice in context).
- [INFERENCE] A bias towards slightly more reverb is safer than towards less, given the plausibility result.

### Gaps
- No limen table per octave band for T60 was found, nor for narrow errors in a T60(f) curve.
- The "limited acceptable range" of reverb loudness in music mixes ([De Man et al. 2017](https://aes.org/publications/elibrary-page/?id=18548)) is known only from the abstract [SNIPPET]; the figures in LU were not reachable.
- Several key papers (Tsolias & Davies, Niaounakis & Davies, Frissen) could not be opened in full.

---

## 4. Theoretical limits

### Takeaway
The decay rate of a free decay has a simple Cramér-Rao bound. It depends on bandwidth, visible decay and number of decays, and it already forbids 5 % accuracy in the low bands from a few seconds of speech. No network can beat it without prior knowledge.

### Cited Findings
- [READ, PubMed abstract] Ratnam et al. 2003 model the tail as exponentially damped Gaussian white noise, estimate its time constant by maximum likelihood continuously, and use an order-statistics filter to pick the value from the accumulated estimates. — JASA 114(5), [doi 10.1121/1.1616578](https://doi.org/10.1121/1.1616578). The PDF could not be opened, so any bound given inside it is unverified.
- [READ] For a log-normal version of the model the bound for the per-sample decay β from N samples is 12σ² / (N(N² − 1)). The closed-form estimator reaches it without bias; the older Gaussian estimators reach it but are unbiased only for long N. — [Löllmann, Brendel, Kellermann 2018](https://new.eurasip.org/Proceedings/Eusipco/Eusipco2018/papers/1570437986.pdf)
- [READ] Straight-line regression on the log energy has a variance about 4 dB above the bound without noise, and a large bias with noise. Maximum likelihood that ignores noise gets *worse* as the window grows into the noise. — [Schüldt & Händel 2015](https://arxiv.org/pdf/1510.00266)
- [READ] ISO 3382-2 gives the standard deviation of a measured T60: 0.88·T·√((1 + 1.90/n) / (N·B·T)) from 20 dB and 0.55·T·√((1 + 1.52/n) / (N·B·T)) from 30 dB, with B the bandwidth, n decays per position and N positions. — [Larson Davis slides quoting ISO 3382-2:2008](https://www.larsondavis.com/ContentStore/mktg/LD_Manuals/831-RT_metrics.pdf)
- [READ] The same standard asks for 35 dB (T20) or 45 dB (T30) between signal and background. — [same slides](https://www.larsondavis.com/ContentStore/mktg/LD_Manuals/831-RT_metrics.pdf)

### Inferences

**4.1 The bound in practical units.** [INFERENCE] For band-limited Gaussian noise with unknown level the Fisher information gives var(β) ≥ 6 / (N(N² − 1)) with N = 2·B·D independent samples in a decay of D seconds. For the relative standard deviation of T60 from one decay that shows L decibels:

  σ(T60) / T60 ≥ 0.2507 / ( √(B·T60) · (L/60)^1.5 )

  that is 3.69/√(B·T60) for 10 dB, 1.30/√(B·T60) for 20 dB, 0.71/√(B·T60) for 30 dB. K independent decays divide it by √K.

- Check 1: the ratio between the regression variance (π²/8 per log sample) and this bound is 2.47, or 3.9 dB, as Schüldt & Händel state. At N = 1000 the formula gives −82 dB, the value on their plotted curve.
- Check 2: the decay-to-decay part of the ISO formulas is 0.55·√1.52 = 0.68 for 30 dB and 0.88·√1.90 = 1.21 for 20 dB, within 7 % of 0.71 and 1.30.

**4.2 One clean decay, T60 = 1 s, octave bands (one standard deviation).** [INFERENCE] Multiply by 1.41 for T60 = 0.5 s and by 0.71 for 2 s.

| Band | 10 dB visible | 20 dB visible | 30 dB visible | Floor from having one microphone position, endless decays (ISO, 30 dB) | Decays of 20 dB needed for 5 % | Decays of 10 dB needed for 5 % |
|---|---|---|---|---|---|---|
| 31.5 Hz | 78 % | 28 % | 15 % | 12 % | 31 | 244 |
| 63 Hz | 55 % | 20 % | 11 % | 8.2 % | 16 | 122 |
| 125 Hz | 39 % | 14 % | 7.5 % | 5.9 % | 8 | 62 |
| 250 Hz | 28 % | 9.8 % | 5.3 % | 4.1 % | 4 | 31 |
| 500 Hz | 20 % | 6.9 % | 3.8 % | 2.9 % | 2 | 16 |
| 1 kHz | 14 % | 4.9 % | 2.7 % | 2.1 % | 1 | 8 |
| 2 kHz | 9.8 % | 3.5 % | 1.9 % | 1.5 % | 1 | 4 |
| 4 kHz | 6.9 % | 2.5 % | 1.3 % | 1.0 % | 1 | 2 |
| 8 kHz | 4.9 % | 1.7 % | 0.9 % | 0.7 % | 1 | 1 |
| 16 kHz | 3.5 % | 1.2 % | 0.7 % | 0.5 % | 1 | 1 |

**4.3 Consequences** [INFERENCE]
- A pause of D seconds shows L = 60·D/T60 decibels. A 0.3 s pause shows 30 dB in a 0.6 s room, 10 dB in a 1.8 s hall, 6 dB in a 3 s church. **Long reverbs are the hard case for dialogue, not short ones.**
- Example: ten seconds of dialogue in a 1.8 s hall with five usable 0.3 s pauses. Best possible: 2.3 % at 4 kHz, 4.6 % at 1 kHz, 13 % at 125 Hz, 18 % at 63 Hz.
- Very short rooms fail for another reason. The voice's own release is as long as the decay, so the model "free decay" is wrong; Kendrick et al. blame exactly this for their clarity errors.
- Published networks on 4 s of speech (median 11 % at 1 kHz, 22 % at 125 Hz) are perhaps 3–4 times above the bound for two or three clean decays. More seconds of audio will probably pay more than a bigger network.
- The bound can be computed *inside the plug-in* from the free decays actually found in the user's recording. An original and honest rule follows: the displayed uncertainty of each band is never smaller than this bound, and a band with no usable decay is shown as "not measured" and filled by a stated rule.
- The bound does not cover DRR, pre-delay or colour. The colour of a reverb is identifiable only relative to the direct sound, because any filter can be moved from the room to the source without changing the recording.

### Gaps
- No bound for speech- or music-driven decays with unknown source release was found; the figures above are optimistic.
- No Cramér-Rao treatment of DRR from a single channel was found.
- The statistical analysis in Schüldt & Händel, IEEE TASLP 22(8), 2014, was not accessible.

---

## 5. Data whose licence allows free weights in an AGPL plug-in

### Takeaway
Enough clean material exists: CC BY 4.0 or CC0 rooms, dry speech, singing, instruments and drums. Many of the most quoted sets (EARS, DAPS, MAESTRO, MUSDB18, C4DM, GWA, SoundSpaces, EchoThief, MIT) are non-commercial or have no licence and should be left out.

### Cited Findings

**5.1 Impulse responses**

| Name | Content | Size | Licence and page | Use |
|---|---|---|---|---|
| **BUT ReverbDB** | 9 rooms of about 40–2,000 m³ (offices, stairs, hotel, meeting, conference, lecture); 31 microphones × 46 source positions = 1,426 IRs (my product), plus room noise | 8.7 GB (IR part) | CC BY 4.0 [READ] [page](https://speech.fit.vut.cz/software/but-speech-fit-reverb-database) | yes |
| **ACE corpus** | 7 rooms, 2 positions, 1–32 microphones, noise, anechoic speech of 14 talkers, measured T60 and DRR also per ISO band | 24.5 GB | CC BY 4.0 [READ] [Zenodo](https://zenodo.org/records/6257551) | yes, but keep it as the **test set** |
| **Multi-Room Transition** | 3 indoor environments, 4,032 IRs, binaural + first-order ambisonics, 48 kHz / 24 bit; decays with several slopes | 3.1 GB | CC BY 4.0 [READ] [Zenodo](https://zenodo.org/records/13341566) | yes, matches the two- and three-slope controls |
| **Detmold** | concert hall (600 seats), chamber hall (100), theatre (300); about 600 multichannel IRs | 1.0 GB | CC BY 4.0 [READ] [Zenodo](https://zenodo.org/records/4116247) | yes, the only clean halls |
| **PaRIRset** 2026 | stereo IRs of 40 concert venues through their sound systems (9 outdoors), 44.1 kHz; tails cut at the noise floor | 0.3 GB | CC0 1.0 on the card [READ] [Hugging Face](https://huggingface.co/datasets/enricguso/parirset); [paper](https://arxiv.org/html/2607.27828) | yes for its own venues; the train split also mixes in ACE, SLR28 and the unlicensed MIT set: take those out |
| Arni | one variable-acoustics room, 5,342 panel settings, 132,037 IRs | 50.9 GB | CC BY 4.0 [READ] [Zenodo](https://zenodo.org/records/6985104) | yes, a small sample is enough |
| Motus | one room, 830 furniture settings, 3,320 ambisonic IRs | 63.6 GB | CC BY 4.0 [READ] [Zenodo](https://zenodo.org/records/4923187) | yes, a small sample |
| AIR (Aachen) | binaural; meeting and lecture rooms, stairway, corridor, large former church | not stated | MIT licence file [READ] [RWTH](https://www.iks.rwth-aachen.de/en/research/tools-downloads/databases/aachen-impulse-response-database/) | yes |
| OpenSLR 28 | RWCP, REVERB 2014 and AIR responses, simulated ones, noises; 16 kHz | 1.2 GB | Apache 2.0 [READ] [page](https://www.openslr.org/28/) | yes, 16 kHz only |
| dEchorate / MeshRIR / HOMULA-RIR | one or two rooms each | 84 / 11.3 / 0.1 GB | CC BY 4.0 [READ] [1](https://zenodo.org/records/5562386) [2](https://zenodo.org/records/5500451) [3](https://zenodo.org/records/10479726) | yes, little variety |
| OpenAIR | many halls, churches, open spaces | – | chosen item by item by the uploader, from CC BY to all rights reserved [SNIPPET] [site](https://www.openair.hosted.york.ac.uk/?page_id=2) | **check each space**; the site's certificate had expired |
| UPV_RIR_DB 2026 | 3 university rooms, 18,976 IRs | – | not stated in the [paper](https://arxiv.org/html/2603.25947v1) [READ] | check on Zenodo |
| MIT IR Survey | 271 everyday places | 8 MB | **no licence** on the [page](https://mcdermottlab.mit.edu/Reverb/IR_Survey.html); mirror says [unknown](https://huggingface.co/datasets/davidscripka/MIT_environmental_impulse_responses) [READ] | no, or ask |
| EchoThief | unusual spaces | – | copyright notice, commercial use by request [READ] [site](http://www.echothief.com/) | no, or ask |
| C4DM (Queen Mary) | Great Hall, Octagon, classroom; 468 positions, 96 kHz | – | CC BY-NC-SA [READ] [page](http://isophonics.net/content/room-impulse-response-data-set) | no |
| GWA | over 2 million simulated IRs | – | data CC BY-NC 4.0, code CC BY [READ] [GitHub](https://github.com/GAMMA-UMD/GWA) | no |
| SoundSpaces | simulated in scanned houses | – | code CC BY 4.0; Matterport data under its own terms and CC BY-NC-SA 3.0 [READ] [GitHub](https://github.com/facebookresearch/sound-spaces) | no |
| Treble10 | 10 furnished rooms, 32 kHz | – | CC BY-NC-SA 4.0 [READ] [card](https://huggingface.co/datasets/treble-technologies/Treble10-RIR) | no |
| TAU-SRIR / OperaRIR | 9 campus rooms / one opera house | 23 / 23 GB | custom non-commercial / CC BY-NC 4.0 [READ] [1](https://zenodo.org/records/6408611) [2](https://zenodo.org/records/8096639) | no |
| ReverbFX | 1,846 responses of four plug-ins, T60 0.31–52 s | 4.7 GB | **contradictory**: the text says CC BY-NC, the rights field CC BY 4.0 [READ] [Zenodo](https://zenodo.org/records/16186381) | no, or ask |

**5.2 Dry sources**

| Name | Content | Dryness | Licence and page | Use |
|---|---|---|---|---|
| **VCTK 0.92** | 110 English speakers, about 400 sentences each, 48 kHz | hemi-anechoic chamber | CC BY 4.0 [READ] [page](https://datashare.ed.ac.uk/handle/10283/3443), [licence file](https://datashare.ed.ac.uk/bitstream/handle/10283/3443/license_text.txt) | yes |
| **URMP** | 44 chamber pieces, isolated tracks of 13 instruments, 48 kHz / 24 bit, 12.1 GB | anechoic sound booth ([paper](https://arxiv.org/html/1612.08727)) | on [Dryad](https://datadryad.org/stash/dataset/doi:10.5061/dryad.ng3r749), whose [terms](https://datadryad.org/stash/terms) are CC0 [READ]; the project's own page states none | yes |
| **VocalSet** | 10.1 h, 20 professional singers, 17 techniques; mostly scales, few songs | studio booth, close microphone ([paper](https://ismir2018.ismir.net/doc/pdfs/114_Paper.pdf)) | CC BY 4.0 [READ] [Zenodo](https://zenodo.org/records/1442513) | yes |
| **GuitarSet** | guitar with a six-channel pickup, 8.2 GB | pickup signal free of the room [INFERENCE] | CC BY 4.0 [READ] [Zenodo](https://zenodo.org/records/3371780) | yes, pickup tracks |
| **E-GMD** / Groove | 444 h, 43 kits / 13.6 h, human drumming | electronic kit; kit sounds may contain ambience | CC BY 4.0 [READ] [1](https://magenta.tensorflow.org/datasets/e-gmd) [2](https://magenta.tensorflow.org/datasets/groove) | yes, drums |
| StemGMD | 1,224 h of isolated drum stems, 10 acoustic kits, 1.13 TB | sampled kits; ambience not documented | CC BY 4.0 [READ] [Zenodo](https://zenodo.org/records/7860223) | yes, a small part |
| EGFxSet | clean electric guitar plus 12 hardware effects incl. reverb, 5.8 GB | clean set is dry | CC BY 4.0 [READ] [Zenodo](https://zenodo.org/records/7044411) | yes |
| TinySOL | 2,913 orchestral notes, 44.1 kHz | room not described | CC BY 4.0 [READ] [Zenodo](https://zenodo.org/records/3685367) | after a dryness check |
| Slakh2100 | 145 h of mixes with stems from virtual instruments, 104 GB | instrument patches may include reverb [INFERENCE] | CC BY 4.0 [READ] [Zenodo](https://zenodo.org/records/4599666) | after a dryness check; useful for full mixes |
| Hi-Fi TTS / LibriTTS-R | 292 h at 44.1 kHz / 585 h at 24 kHz | audiobooks from homes; the second restored by a neural network | CC BY 4.0 [READ] [1](https://www.openslr.org/109/) [2](https://www.openslr.org/141/) | after a dryness check |
| NSynth | 305,979 notes of 4 s, **16 kHz** | 16.8 % carry a "reverb" label | CC BY 4.0 [READ] [page](https://magenta.tensorflow.org/datasets/nsynth) | weak |
| FSD50K | 51,197 clips, 108 h | mixed | per clip: CC0 19,873, CC BY 23,506; exclude CC BY-NC 6,041 and Sampling+ 1,777 [READ] [Zenodo](https://zenodo.org/records/4060432) | filtered only |
| EARS | 100 h, 107 speakers, 48 kHz | anechoic | **CC BY-NC 4.0** [READ] [GitHub](https://github.com/facebookresearch/ears_dataset) | no |
| DAPS | 20 speakers, 15 versions of 4.5 h | studio | **CC BY-NC 4.0** [READ] [Zenodo](https://zenodo.org/records/4660670) | no |
| MAESTRO | 199 h of concert piano | reverberant [INFERENCE] | **CC BY-NC-SA 4.0** [READ] [page](https://magenta.tensorflow.org/datasets/maestro) | no |
| MUSDB18-HQ, Dagstuhl ChoirSet v1.1 | songs with stems; choir | not dry | **non-commercial** [READ] [1](https://zenodo.org/records/3338373) [2](https://zenodo.org/records/3956666) | no |
| Aalto anechoic orchestra | anechoic symphonic parts | anechoic | free for academic research [SNIPPET] [page](https://users.aalto.fi/~ktlokki/Sinfrec/sinfrec.html) | ask |

**5.3 What the licences ask**
- [READ] Creative Commons' own, deliberately cautious guidance: with NC data every stage, including sharing the trained model, must be non-commercial; with SA data a published model should carry the same licence; for BY a link to the dataset may be enough. It also says that the licence conditions matter only where copyright permission is needed. — [Creative Commons](https://creativecommons.org/using-cc-licensed-works-for-ai-training-2/)

### Inferences
- [INFERENCE] The AGPL lets anyone use the plug-in commercially, so weights trained on NC data would contradict the cautious reading. Leaving NC data out costs little here.
- [INFERENCE] Clean-licence real rooms add up to only about 70–80 (my count), of which 40 are venues heard through their sound systems. The variety must come from parametric augmentation of T60(f), DRR and slopes, and from the plug-in's own engine.
- [INFERENCE] Suggested split: train on BUT, Multi-Room Transition, Detmold, PaRIRset's own venues, small samples of Arni and Motus, AIR, plus engine-made reverbs; test on ACE and on whole rooms held out of the other sets. Split by room, singer and player, never by clip.
- [INFERENCE] Give credit in the plug-in's licence file for every CC BY set used.
- Not legal advice.

### Gaps
- PaRIRset publishes no T60 values; its tails are gated, so the late part must be checked before use.
- The licence of each OpenAIR space must be read by hand once the site works.
- No clean-licence dry set of *sung songs* (rather than scales) was found.
- Dryness of the E-GMD, StemGMD, Slakh and TinySOL material is undocumented and would need a measurement.
