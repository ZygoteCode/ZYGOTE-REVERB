# Reading delay, ping-pong, chorus and flanger from a recording (state of December 2026)

Study only. No program, model or measurement was run on this computer for these notes.

**Task judged here ("take the space").** The user drags a recording (voice, instrument, loop, stem; mono or stereo; sometimes also the dry version). The plug-in finds which time effects are on it and sets its own knobs: delay, ping-pong, chorus, flanger. Reverb is covered in [`blind_matching_estimation.md`](../Intelligenza%20artificiale%20nel%20riverbero/blind_matching_estimation.md) and appears here only where it disturbs, or is disturbed by, the other effects.

**Marks used on every claim**
- [READ]: the page or the PDF was opened. "PDF" is added when the pages themselves were read; the others went through a page-extraction tool, so check a table against the paper before quoting it in public.
- [READ-FIG]: read by eye off a plotted figure.
- [SNIPPET]: seen only in a search result.
- [INFERENCE]: my own reasoning or arithmetic. The formulas in §1.5, §1.7 and §2.4 were derived by hand and need a unit test before use.
- "PubMed" marks an abstract retrieved from PubMed, with the DOI.

**Decision numbers**
1. **Delay time is read in the lag domain, not in a spectrogram.** A ResNet-18 on log-mel spectra could read the delay time only on a 100 ms grid, an audio transformer was no better, and only explicit autocorrelation information brought the error down [READ, PDF] ([Hinrichs et al., 23 Dec 2026](https://arxiv.org/pdf/2612.34637)).
2. **A wrong delay is judged worse than no delay**: similarity 28.7 with substantially altered settings, 36.0 with no effect, 91.9 for the reference (10 listeners, 4 s of guitar) [READ, PDF] ([same](https://arxiv.org/pdf/2612.34637)).
3. **LFO from the wet signal alone is possible with one voice.** 1.3 M parameters, 2 s, 0.5–3 Hz: trajectory error 3.1 % with dry and wet, about 3 points more with the wet alone; chorus on drums 11–12 % [READ, PDF] ([Mitcheltree et al. 2023](https://arxiv.org/pdf/2305.13262)).
4. **For chorus the side channel is worth a factor of about three.** Wet only, 2 s of speech: rate off by ×1.16, depth 0.20 ms, delay 1.3 ms, mix 0.03 with the side channel; ×1.6, 0.77 ms, 2.5 ms, 0.09 without it [READ] ([student-size open project, one synthetic chorus, not peer reviewed](https://github.com/leeeeeeeeeem/chorus-param-estimation)).
5. **Refining by rendering helps, but not for the LFO rate.** At most about 370 renders raised the match from 18.2 to 22.6 dB; the chorus rate had to be left out because its landscape is too steep [READ, PDF] ([Okita & Katayose 2026](https://arxiv.org/pdf/2604.22276)).
6. **Precision is not the problem, picking the right peak is.** Ten seconds of broadband sound time an echo at −20 dB to about 0.04 samples [INFERENCE, §1.7].
7. **No published method was found** for telling an echo from a rhythm in finished recordings, for ping-pong from two channels, for the tone of the repeats, for the number of chorus voices, or for chorus against a real double.

---

## 1. Echo and ping-pong

### Takeaway
The literature gives good lag-domain tools (underwater acoustics, aircraft noise, seismology, dereverberation) and almost nothing on music. Published accuracy on delay settings comes from isolated guitar notes with one synthetic delay. The hard part, echo against rhythm, has only two small open-source reports. The tests in §1.6 are therefore mostly ours to build and to prove.

### Cited findings

**1.1 Delay settings read from audio: everything that was found**

| Work | Signal and conditions | Result | Breaks when | Mark |
|---|---|---|---|---|
| [Jürgens et al. 2020](https://dafx2020.mdw.ac.at/proceedings/papers/DAFx2020_paper_2.pdf), onset features + 32-neuron network | single guitar notes, 2 s, one repeat, 0–1000 ms, synthetic | time MAE 0.06 of the range (60 ms), wet level MAE 0.16, outliers above 0.7 | low wet level, time under 50 ms (acts as a comb) | [READ, PDF] |
| [Hinrichs et al. 2022](https://link.springer.com/article/10.1186/s13636-022-00257-4), CNN 0.04–2 M | guitar in a mix with keys, bass, drums; 2 s, single repeat, synthetic | MAE under 0.04 of the knob for time and mix; 0.049 → **0.144** when three effects are chained; errors up to 0.8 on time at the lowest mix | other effects before it, loud backing, a plug-in not seen in training (stated by the authors, not tested) | [READ] |
| [Student paper, 2025](https://cs231n.stanford.edu/2025/papers/text_file_840592643-CS231n_Final_Paper__digital_audio_effects-4.pdf), CNN | acoustic guitar, 2 s, eight times from 0 to 250 ms, feedback fixed at 0.7 | right class above 156 ms, neighbour confusions (31 ms) below | short delays | [READ, PDF] |
| [Hinrichs et al. 2026](https://arxiv.org/pdf/2612.34637), ResNet-18 + weight generator | 4 s of guitar at 16 kHz, three unseen guitars, nine delay times 100 ms apart, feedback 0.1–0.4, mix 0.15–0.5 | clones rated 91.1 against 91.9 for the reference; distance between clone and target as read by a second network: 0.0009 s, 0.037 feedback, 0.019 mix | free delay times; other implementations of the same effect; anything that moves | [READ, PDF] |
| [ST-ITO 2024](https://arxiv.org/html/2410.21233) | one knob at a time | correlation 0.815 for delay *mix*; delay time not reported | – | [READ] |
| [Graph estimation 2023](https://arxiv.org/html/2303.08610) | 3.6 s stereo, singing and drums, ping-pong among 33 processors | wrong processor 24 % (unseen singers), 45 % (unseen drums); a ping-pong was found but in the wrong order | drums, order | [READ] |

- [READ] An open project that estimates delay with "physical cues" reports precision 1.00 and recall 0.70 on 225 clips (192 synthetic plucks, 33 guitar). Its older classifier took **held notes for delay**; the new cues did so in 0 of 56 cases. Chorus was never found; reverb had precision 0.59 and recall 0.74. — [pull request](https://github.com/pronane/c_games/pull/1128)
- [READ] Presence only, no settings: F1 0.958 for delay, 0.981 for chorus, 0.999 for reverb with a CNN of **68,213 parameters** on realistic guitar (400 improvisations, held-out guitar, random order and settings, 2 s segments with majority vote of five), but one implementation per effect. — [Rossi et al. 2025, PDF](https://dafx25.dii.univpm.it/wp-content/uploads/2025/09/DAFx25_paper_16.pdf)

**1.2 Lag-domain tools proven in other fields**

- [READ, PDF] Real boats, 0.1 s clips, one hydrophone. Mean error of the echo delay at 30 dB SNR: raw power cepstrum about 67 µs, autocorrelation 57 µs, **cepstrum minus its long-time mean 38 µs** [READ-FIG]. Best subtraction factor 1.5. The trick works because the delay *moves*: over a long time the moving peak averages out and only the source remains; over a short time it erases the echo too. Raw cepstrum is worse than autocorrelation. — [Ferguson et al. 2018](https://arxiv.org/pdf/1810.11990)
- [READ, PDF] An echo of gain α gives cepstral peaks at the multiples of the delay with strength (2/n)(−1)ⁿ⁺¹αⁿ: the signs alternate. — [same](https://arxiv.org/pdf/1810.11990)
- [READ] A network fed with cepstrum and cross-correlation maps beats peak picking on range and bearing in multipath (100,000 training examples, tested on another boat); the best one uses both maps. — [Ferguson et al. 2018b](https://ar5iv.labs.arxiv.org/html/1710.10948)
- [SNIPPET] Seismology looks for the surface echo of an earthquake with a **cepstral F-statistic**: cepstra of many sensors are averaged and compared with their scatter, which gives a test with a known false-alarm rate. Tapering reduced false alarms; at regional distances the method still gives multiple false detections. — [array table](https://www.researchgate.net/figure/Locations-of-Arrays-Used-in-the-Cepstral-F-Statistic-Analysis_tbl1_245440243), [critique](https://academic.oup.com/gji/article/185/1/365/603317)
- [SNIPPET] Detection of hidden echoes in audio (steganalysis) uses the histogram of cepstral peak positions in a sliding window. Reported correct classification about 80 % (600 training and 600 test clips) to 88 %, for millisecond echoes. — [sliding-window cepstrum](https://www.researchgate.net/publication/223477360_An_active_steganalysis_approach_for_echo_hiding_based_on_Sliding_Windowed_Cepstrum)
- [READ] GCC-PHAT between two microphones: accuracy follows bandwidth. Bass was worst, snare best; a Hann window removed the false peak at zero lag. — [ARP journal](https://www.arpjournal.com/asarpwp/reducing-comb-filtering-on-different-musical-instruments-using-time-delay-estimation/)
- [READ] Dereverberation by delayed linear prediction divides the prediction error of each frame by the momentary variance of the source and iterates (about 5 times). — [online WPE](https://ar5iv.labs.arxiv.org/html/1812.08471). Without that weight loud events would decide everything; the same weighting suits echo detection [INFERENCE].
- [READ] Bound on any delay estimate: var ≥ [2T ∫(2πf)² γ²/(1−γ²) df]⁻¹, with T the observation time and γ² the coherence. — [formula as printed here](https://arxiv.org/html/2512.05355)
- [SNIPPET] In rooms, no common criterion detects flutter echo reliably. — [HAW Hamburg thesis](https://reposit.haw-hamburg.de/handle/20.500.12738/7920)

**1.3 Echo against rhythm: the only figures found**

[READ] A design note of an open-source project gives a toy test: sparse bass plucks on a sixteenth grid at 120 BPM, delay with a 3 kHz low-pass in the loop. "Residual" is the envelope at note + lag divided by the envelope at the note, skipping notes whose echo would fall on another note. — [issue 89](https://github.com/Akurganow/sound-to-serum/issues/89)

| Case | Top lag of the envelope autocorrelation (height) | Residual |
|---|---|---|
| **No delay** | **0.375 s (0.13)** | 0.058 |
| Dotted eighth, feedback 0.45, ping-pong | 0.375 s (0.26) | 0.231 |
| Dotted eighth, feedback 0.45, mono | 0.375 s (0.48) | 0.449 |
| Quarter, feedback 0.6, ping-pong | 0.5 s (0.33) | 0.334 |

- [READ] Its lessons: rhythm alone puts a peak at the same lag as a real delay, so never threshold the autocorrelation alone; skip lags shorter than the note's own decay (otherwise the test chose 62 ms); dense lines, pads and chords bury the echo; ping-pong shows as left-to-right correlation above left-to-left at the delay time. — [same](https://github.com/Akurganow/sound-to-serum/issues/89)
- [SNIPPET] Loop-based music repeats loops identically, and decomposition methods rely on it. — [ISMIR 2016](https://archives.ismir.net/ismir2016/paper/000065.pdf)

**1.4 Feedback, tone, stereo**
- [READ] In a string model (a delay with a loss filter in the loop) each period of the energy decay obeys E(m+1, f) = |H(f)|²·E(m, f), so the loss filter is read from the slope per band. — [J. O. Smith](https://ccrma.stanford.edu/~jos/pasp/EDR_Based_Loop_Filter_Design.html). A feedback delay is the same circuit [INFERENCE].
- [READ] Two channels fed by one source satisfy h₂ ∗ x₁ = h₁ ∗ x₂ **whatever the source is**; the channels are identifiable if they share no zeros and the source is rich enough. — [description of the cross-relation method](https://ar5iv.labs.arxiv.org/html/1303.3525)
- [READ] A dry-to-wet fit of 435 vocal tracks with a ping-pong delay and a reverb: longer delay times go with less feedback (Spearman −0.58 on 365 tracks, −0.20 on the other 70) and darker repeats with less feedback (0.49 and 0.41). Removing the delay from the model barely changed the losses (0.75 → 0.76 and 0.39 → 0.40). — [DiffVox 2025](https://arxiv.org/html/2504.14735). So spectral losses hardly see a delay when a reverb is present [INFERENCE].

### Inferences

**1.5 Identities worth coding** (direct sound 1, first repeat m, gain per pass g, delay D, one loop) [INFERENCE]

- Impulse response: 1, then m·gᵏ⁻¹ at k·D.
- **Autocorrelation ladder.** For every k ≥ 1, r((k+1)D) / r(kD) = g exactly. The first step is r(D)/r(0) = [m(1−g²) + m²g] / (1−g²+m²). A single repeat has no second step. A perfect loop has steps close to 1.
- **Tone.** Taken band by band, the same ratio is g·F(f), the loop filter; r(D)/r(0) per band gives the tone of the first repeat. In our engines the first repeat is *not* filtered and the filters act from the second on (`DelayEngine.h`, `PingPongEngine.h`), so a dark first repeat must go to the delay EQ, not to the loop cuts.
- **Cepstral triplet.** With c₁, c₂, c₃ the peaks at D, 2D, 3D: m = c₁, g = c₂/c₁ + c₁/2, and then c₃ must equal m³/3 − m²g + mg². The third peak is a free lie detector. c₂ is negative when the mix dominates (g < m/2, a single repeat has −m²/2) and positive when the feedback does (g > m/2). A perfect loop reads m = 1, g = 1, i.e. "frozen delay", which is what it physically is. Valid for |m − g| < 1; the analysis window must span at least 4 D, so for long delays the ladder is the first choice and the triplet serves flangers and slapback.
- **Exact removal.** x̂(t) = y(t) − g·y(t−D) − (m−g)·x̂(t−D), stable for |m − g| < 1 (with g·F in place of g when the loop has filters). This is how a found delay is peeled off before looking for the next effect, and the null test of the reading.
- **Ambiguity.** Second-order statistics cannot tell a repeat of gain m from one of gain 1/m (repeat louder than the dry). The order in time decides: look at the first sound after a silence.
- **Ping-pong, left first.** With S and M the side and mid signals and z one hop, S/M = (m/2)·z·(1−gz) / [(1+gz)(1−(g−m/2)z)]. A delay panned left gives (m/2)·z / [1−(g−m/2)z]. The two families coincide when there is one repeat only, and then they also sound the same.

**1.6 What separates a true echo from a rhythm** [INFERENCE, except where linked]

| Test | True echo | Played repetition | Identical samples, loops | Held notes, pads |
|---|---|---|---|---|
| Phase coherence at the lag, per band, same complex gain for every event | high, constant | low above a few hundred Hz | high | high at every lag |
| Ladder r(2D)/r(D) = r(3D)/r(2D) | constant, below 1 | irregular | near 1 | smooth decay with lag |
| Cepstral triplet agrees | yes | no | only at m = g = 1 | no |
| **Arrow of time**: lowest level at +D after loud events against the lowest level at −D | bounded after, free before | same on both sides | same on both sides | nearly same |
| Orphans: copies where no note is played ([issue 89](https://github.com/Akurganow/sound-to-serum/issues/89)) | present | absent | absent | – |
| Every loud event has its copy, at the same gain | yes, except automated throws | no | breaks where the pattern changes | – |
| Lag off the tempo grid | proof if off grid | – | never off grid | – |
| Stereo null (§9, idea 1) | deep | no effect of rhythm | no effect of loops | no effect |

An off-grid lag speaks for an echo, but an on-grid lag proves nothing: a practice guide calls the synced quarter or dotted eighth the standard vocal delay, with 2–3 repeats, and slapback 80–120 ms with one ([guide](https://beatkitchen.io/guides/mixing-masterclass/08-delay-and-time-based-effects/) [READ]). No statistics of real settings were found.

**1.7 Floor of the method** [INFERENCE]
- Noise of a normalised autocorrelation of a white source: 1/√(2BT). With B = 8 kHz and T = 10 s: 0.0025. Searching 96,000 lags needs about 5.5 times that, so an echo of −37 dB is visible *in principle*. Real sources are far from white; expect 10–20 dB less.
- With an echo at −20 dB, the same B and T, the bound of §1.2 gives 0.86 µs, or 0.04 samples at 48 kHz.
- A feedback delay looks like reverb to a decay meter: T60 = −3D/log₁₀g. 375 ms at 35 % reads as 2.5 s.

### Gaps
- No paper on detecting a delay effect, or its time, in full recordings; none on "echo or rhythm"; none on ping-pong from two channels; none on the tone of the repeats; no dataset of DJ effects.
- The DAFx archive server did not answer, so [Take et al. 2024](https://www.dafx.de/paper-archive/2024/papers/DAFx24_paper_53.pdf) and Guo & McFee 2023 are known only through later papers.

---

## 2. Chorus and flanger (phaser only to tell it apart)

### Takeaway
One trajectory network, one small open project and a family of aircraft and sonar methods are all there is. They agree: the information is a moving ridge in the lag–time plane, it lives in the lower part of the spectrum, and stereo makes it easy.

### Cited findings

**2.1 The trajectory network (2023)** — all [READ, PDF], [Mitcheltree et al.](https://arxiv.org/pdf/2305.13262)

| Test (2 s, one voice, wet equal to dry, 0.5–3 Hz, six shapes) | Flanger | Chorus | Phaser |
|---|---|---|---|
| Guitar, varying settings, L1 error of the 0–1 trajectory | 2.9 % | 4.3 % | 2.1 % |
| Saw shapes | 4.5–4.7 % | 6.9–7.3 % | – |
| Unseen bass / keys | 2.6 / 2.5 % | 4.7 / 4.0 % | 2.3 / 2.3 % |
| Unseen singing | 4.2 % | 5.8 % | 2.7 % |
| Unseen drums | 5.8 % | **11.3 %** | 2.7 % |
| Quasi-periodic (cycles stretched 10–33 %) | 4.5 % | 7.0 % | – |

- The authors call an error under 5 % very accurate and under 10 % acceptable. The output is normalised 0–1: **it gives shape, rate and phase, not depth or base delay in ms.**
- Without the dry channel the error rises by about 3 points.
- Real pedals, single notes: the phaser is modelled, the chorus poorly, the flanger not at all because it contains *two* modulations; power-supply noise disturbs.
- Chorus and flanger overlap in the network's inner space; the phaser stands apart.
- Code under MPL-2.0 with models in the [repository](https://github.com/christhetree/mod_extraction) [READ]; the training guitar set is [CC BY-NC-ND](https://zenodo.org/records/7544110) [READ], so the weights are for tests, not for shipping [INFERENCE].
- [READ] Follow-up (2025): the same extractor inside a synthesiser match (3 s, 48 kHz, about 1 M parameters); chorus and flanger are not treated, and found curves may come out shifted, flipped or scaled. — [Modulation discovery](https://arxiv.org/html/2510.06204v1)

**2.2 Knobs in physical units from the wet signal** — [READ] [project page](https://github.com/leeeeeeeeeem/chorus-param-estimation), [specification](https://raw.githubusercontent.com/leeeeeeeeeem/chorus-param-estimation/master/SPEC.md)

| Test on 2,000 clips of speech, 2 s, training on singing and guitar | Rate | Depth | Base delay | Mix |
|---|---|---|---|---|
| Always answering the average | ×2.6 | 1.27 ms | 4.5 ms | 0.25 |
| Stereo file | ×1.16 | 0.20 ms | 1.3 ms | 0.03 |
| Mono file | ×1.6 | 0.77 ms | 2.5 ms | 0.09 |

- Conditions: one sine LFO, 0.1–5 Hz, depth 0–5 ms, base 7–25 ms, right LFO a quarter cycle ahead, one synthetic chorus, 2.5 M parameters, 26,000 clips.
- Mid and side as input 0.033 (overall validation error), left and right 0.060, left only 0.147. Longer training, larger spectrograms and phase did not help.
- Models trained on mono sources **fail completely on stereo sources** until panned, doubled and two-microphone material is added.
- With mix near 1 the base delay cannot be heard without the dry signal, so nothing can read it.
- Declared blind spots: mix under 0.1, depth under 0.5 ms, rate under 0.3 Hz.
- Its hand-made competitor (which also hears the dry signal) whitens both signals with the dry's LPC filter, low-passes at 1 kHz, correlates in 23 ms frames, removes the dry's own autocorrelation and **searches the sine path (centre, depth, rate, phase) that collects most correlation**, then fits the mix by least squares. It is better than the network on base delay and worse on the rest.
- No licence is stated: ideas only, no code.

**2.3 The acoustic flanger of moving sources**
- [SNIPPET] A jet over a microphone on the ground makes a moving comb. Two solutions were published in 2002: follow the notches and fit the model by nonlinear least squares, or integrate the time-frequency picture along every candidate curve (generalised Hough transform). A Cramér-Rao analysis is included. — [doi 10.1109/7.993235](https://doi.org/10.1109/7.993235)
- [SNIPPET] With the cepstral delay and least squares, speed and altitude over ten passes had relative deviations of 7.4 % and 9.1 %. — [Lo et al. 2003, figure page](https://www.researchgate.net/figure/Source-sensor-geometry-for-calculation-of-multipath-delay-at-time-t-where-t-R_fig3_3003567)
- [READ, PDF] Subtracting the mean cepstrum removes everything that stands still (§1.2).
- [READ] A band-stop filter along time, one quefrency at a time, removes moving combs; it lowers spectral distortion by a further 4–8 % when adaptive, and hurts slightly when there is no comb. — [2025](https://arxiv.org/html/2512.11165)
- [READ] Searching weak pulsars in binary orbits is the same problem: a sinusoidal delay of unknown rate, size and phase. Cutting the data in N pieces of length T and adding powers gives a sensitivity that grows as N^¼·T^½, against (N·T)^½ for a fully coherent search. — [Wette 2011](https://ar5iv.labs.arxiv.org/html/1111.5650). Pruning the candidates stage by stage kept over 90 % detection at threshold and saved up to ten orders of magnitude (July 2026). — [Kumar & Zackay](https://arxiv.org/abs/2607.07700)

### Inferences

**2.4 Arithmetic for the map** [INFERENCE]
- A sine LFO of rate r and peak depth A moves the delay by up to 2πrA·L inside a frame of length L. The ridge stays sharp only up to f ≈ 1/(4πrA·L).

| Rate, depth | Frame 23 ms | Frame 46 ms |
|---|---|---|
| 0.35 Hz, 2.5 ms | 4.0 kHz | 2.0 kHz |
| 1 Hz, 2 ms | 1.7 kHz | 0.9 kHz |
| 3 Hz, 2 ms | 0.6 kHz | 0.3 kHz |

  This explains why the open project's best low-pass was 1 kHz and why gradient fits need low-frequency weighting (§4). High frequencies come back only after the found movement has been undone.
- Ten seconds in 23 ms frames of 1.7 kHz bandwidth give, along the right path, a noise of about 0.005: a delayed copy at −30 dB is detectable for a white source. Audibility begins at −13 to −18 dB (§7), so there is margin; the enemy is pitch, not noise.
- Needed length: at least 1.5 LFO cycles. 1.5 s at 1 Hz, 4.3 s at 0.35 Hz, 15 s at 0.1 Hz. If the ridge scatters by 20 % of the depth, 10 s fix the rate to about 0.001 Hz.
- **Stereo.** The short-lag map of S against M shows the left voice as a positive ridge and the right voice as a negative one. Base delay, depth, rate and left-right offset are read directly, and the dry sits at lag zero as the ruler.
- **100 % wet.** Only the *difference* between the two sides moves: for a quarter-cycle offset it swings by √2·A around zero. Depth and rate survive, base delay does not. Mono and 100 % wet is a vibrato: only the pitch wobble 1200·log₂(1 + 2πrA) cents remains (9.5 cents at 0.35 Hz and 2.5 ms).
- **Flanger.** Work on the cepstrum minus its mean, ridge at τ plus ridges at 2τ and 3τ. Sign and height of the 2τ ridge separate mix from feedback (§1.5). Under about 0.2 ms only one notch falls in an 8 kHz band and the ridge merges with the source.

**2.5 Failure cases to expect** [INFERENCE unless linked]
- Pitched sources: a 50–200 Hz voice has autocorrelation peaks at 5–20 ms, exactly where chorus lives. Remove them with a pitch track and with the mean, not with LPC whitening, which keeps pitch.
- Vibrato: singers run at 5–7 Hz [SNIPPET] ([review](https://pmc.ncbi.nlm.nih.gov/articles/PMC8995401)) and restart with each note; an LFO is usually under 3 Hz and keeps one phase through pauses (the same cue is proposed in [issue 153](https://github.com/Akurganow/sound-to-serum/issues/153) [READ]).
- Several voices with random movement: no method found. Two crossing ridges are readable; from four voices up only average delay, spread and width are.
- Real doubles: two takes are not coherent, so there is no ridge at all. Spaced microphones and Haas widening give a ridge that stands still.
- Phaser: notches not equally spaced, so no ridge in lag. Report it as "a phaser, not available here" instead of forcing a flanger.
- Tremolo or auto-pan at the same rate: moves level, not lag.

### Gaps
- No recording-based study of chorus or flanger settings, no ridge tracking on music, no measured curve of tape doubling from a released record, no work on voice count.
- No listening threshold for LFO rate or depth of chorus and flanger was found.

---

## 3. Neural estimation of effect type and settings

### Takeaway
Finding *which* effects are present works in the laboratory (75–99 % depending on how close the test is to the training). Finding the *time* settings does not, unless the network is shown lags. Almost all figures are synthetic, with one implementation per effect.

### Cited findings

| Work | Effects | Size | Data and licence | Result | Real or synthetic; what breaks | Mark |
|---|---|---|---|---|---|---|
| [Comunità et al. 2021](https://ar5iv.labs.arxiv.org/html/2012.03216) | 13 drives, **no time effects** | 2 conv + 3 dense layers | notes through plug-ins, source CC BY-NC-ND | 81–91 % type; MAE about 0.04 on gain and tone | synthetic | [READ] |
| [Hinrichs et al. 2022](https://link.springer.com/article/10.1186/s13636-022-00257-4) | incl. slapback, chorus, phaser, reverb, tremolo | 0.04–2 M | rendered mixes, 268,800 samples of 2 s | MAE under 0.05 for chorus, phaser, reverb; phaser rate worst (0.06) | synthetic, simple music; error doubles or triples with loud backing | [READ] |
| [RemFX 2023](https://arxiv.org/html/2308.16177) | delay, chorus, reverb, distortion, compression | detector on a large audio net; removers 7.7–84 M | voice, guitar, bass, drums; repository [Apache 2.0](https://github.com/mhrice/RemFx) | presence: delay 74 %, chorus 75 %, reverb 85 %. Removal gains only 2.3 dB (delay) and 2.8 dB (chorus) | synthetic; chorus and delay remain the hardest | [READ] |
| [Peladeau & Peeters 2023](https://arxiv.org/html/2310.11781v1) | EQ, compressor, clipper: **no time effects** | encoders 2.8–88 M | full mixes, 10 s, non-commercial set | training on the sound gives better sound, training on the knobs better knobs | synthetic | [READ] |
| [Lee et al. 2023](https://arxiv.org/html/2303.08610) | 33 processors, incl. ping-pong and chorus/flanger/vibrato | not reported | singing (50 h), drums; 750,000 synthetic pairs | wrong processor 24 % / 45 %; similarity 75.6 / 46.4 of 100 on unseen singers / drums | synthetic; order, drums, multi-band reverb | [READ] |
| [Take et al. 2024](https://sarulab-speech.github.io/afxchest-dryrec/) | delay, reverb, chorus, distortion | large separation net | guitar phrases | peels the last effect, repeats | figures not reachable | [READ] (demo page) |
| [ST-ITO 2024](https://arxiv.org/html/2410.21233) | any plug-in | 1,600 renders at most, about 1 min | 60 h, 63 plug-ins; [Apache 2.0](https://github.com/csteinmetz1/st-ito) | knob correlation: chorus wet 0.95 (seen), chorus mix **0.41** (unseen), delay mix 0.82 | rate and time not tested | [READ] |
| [Wada et al. 2025](https://arxiv.org/html/2507.20624) | delay, chorus, distortion with order | large pre-trained music model + small head | CC BY-NC-ND source | types 0.987, exact chain 0.756 (F1) | chorus and delay in one chain are confused: a slow chorus sounds like a delay | [READ] |
| [Rossi et al. 2025](https://dafx25.dii.univpm.it/wp-content/uploads/2025/09/DAFx25_paper_16.pdf) | overdrive, chorus, tremolo, delay, reverb | **68 k** | own recordings, on Zenodo | F1 0.94–1.00; exact chain 79 % | synthetic effects, one implementation each | [READ, PDF] |
| [Fx-Encoder++ 2025](https://arxiv.org/html/2507.02273) | incl. delay and reverb, no chorus | large audio net | [CC BY-NC 4.0](https://github.com/SonyResearch/Fx-Encoder_PlusPlus) | retrieval 19 % at rank 1 in mixes | authors: weak on single effects and on knobs | [READ] |
| [LLM2Fx-Tools 2025](https://arxiv.org/html/2512.01559v2) | nine modules incl. delay and reverb | 4 B language model | 100,800 dialogues | right modules 80 %, order correlation 0.56; similarity 62.8 against 81.5 for the reference | one-to-many mapping; no figure on delay | [READ] |
| [Text2FX](https://arxiv.org/html/2409.18847), [LLM2Fx](https://arxiv.org/html/2505.20770) | EQ and reverb only | – | – | not applicable to delay or chorus | – | [READ] |
| [Okita & Katayose 2026](https://arxiv.org/pdf/2604.22276) | chorus, distortion, reverb | large separation net + search | 2,231 guitar clips of 10 s | exact chain 77 % | synthetic; chorus rate fixed | [READ, PDF] |
| [TAPE 2026](https://arxiv.org/html/2610.40759) | 68 processors, **no delay, no LFO stage** in its chain | conformer, 5 s | 2 M renders | names the plug-in 73–79 %, its setting almost never | modulation only approximated | [READ] |
| [PEACE 2026](https://arxiv.org/html/2610.03405) | 21 effects | 78 M + 35 M | 200,000 pairs | right one among 1,024 (better of two encoders): delay 35 %, chorus 35 %, flanger 32 %, phaser 29 % | log-mel input named as a limit | [READ] |

- [READ] Real hardware is harder. Embeddings trained on 13 emulated drives classify them at 91 %, but recordings of 12 real effects (time effects included) at 68 %; embeddings trained on those very recordings reach only 64 %, so the set itself is difficult (single notes, noisy). — [Open-Amp, table II](https://arxiv.org/html/2411.14972). No study trains on software delays and choruses and tests on real ones.
- [READ, PDF] Blind cloning by "remove the effect, then learn it" works for a phaser and a slapback delay, but needs a considerable length of target signal, too much for ordinary songs. — [as judged by its own authors in 2026](https://arxiv.org/pdf/2612.34637)
- [READ] **Real recordings with a usable licence**: [EGFxSet](https://zenodo.org/records/7044411), CC BY 4.0, single guitar notes, clean and through real chorus, flanger, phaser, digital delay, tape echo, sweep echo and three reverbs, one setting each with its values. The best-known synthetic set ([IDMT audio effects](https://zenodo.org/records/7544032)) is CC BY-NC-ND.

### Inferences
- [INFERENCE] A network is useful as a **judge**, not as a ruler: it looks at lag pictures (ladder, S/M response, lag–time map) and says "echo, loop, chorus, double, nothing, unsure". 50–300 k parameters are enough on the evidence of Rossi et al. Settings are read by formula.
- [INFERENCE] Labels are free: our own engines render any setting on clean-licence sources. Other implementations must be mixed in (open-source delays and choruses, different interpolation, filters, pan laws, random LFOs): nearly every work above names the single implementation as its own weak point.

### Gaps
- No network was tested on finished songs for delay or chorus settings. No calibration test ("80 % sure" is right 80 % of the time) for any of them.

---

## 4. Dry and wet both available

### Takeaway
Alignment and the linear part are solved problems. Movement can be followed to well under a sample in the laboratory, if the lag is searched and not reached by gradient descent. Feedback in a moving comb is still the weak point.

### Cited findings
- [READ, PDF] **Alignment and drift.** Resample by grid search on the correlation, then local lag every second over 4 s windows (±100 ms), then one complex filter that minimises the **L1** norm of the STFT difference, robust when one signal contains extra material. On speech the resampling factor was found exactly in 72 of 100 cases, and the residual fell from 0.174 to 0.016 RMS. — [Raffel & Ellis 2014](https://www.ee.columbia.edu/~dpwe/pubs/RaffelE14-remix.pdf)
- [READ, PDF] **Codec.** MP3 at 64 / 160 / 320 kbit/s leaves about 54 / 64 / 80 dB between impulse response and noise [READ-FIG]; at 160 kbit/s reverberation time changed by less than 1 % and clarity by less than 0.1 dB (sweep and noise sequences, not music). Content above about 19 kHz is lost. — [Hak & Vertegaal 2007](https://www.acoustics-engineering.com/files/MP3%20STIMULI%20IN%20ROOM%20ACOUSTICS.pdf)
- Regularised deconvolution from ordinary music is covered in the reverb note (§2.2, 30 s are enough).
- [READ, PDF] **Special probe signals.** Chirps every 10–30 ms, notch followed inside a predicted range, sine fitted by least squares: the delay curve of a digital flanger within 0.15–0.5 % (feed-forward) and 1.3–1.9 % (feedback 0.95), LFO rate within 5·10⁻⁶ Hz over 20 s. On a real pedal with more feedback and range the rate came out up to 4 % low, and the model's error rose from under 10 % to 16–57 %. — [Wright & Välimäki 2021](https://acris.aalto.fi/ws/portalfiles/portal/66761998/JAES_V69_7_8_PG517.pdf). The chirp-train idea is from Kiiski, Esqueda & Välimäki 2016 [SNIPPET] ([record](https://dafx.de/paper-archive/details/YQxIY-tGU00qXdao_AuPyw)).
- [READ, PDF] **Gradient fits (2026).** With a flat spectrum the search finds the delay only if it starts within **±1 sample**; a low-pass weight of N samples widens the basin to about N samples. Without it the flanger fits failed. On an analogue flanger without feedback the error is −16 dB at best (−12.4 dB for the version that was listened to: similarity 92.9 against 98.8 for the original); with maximum feedback −6 dB at best (−4.5 dB: **42.0**). The path is right, the feedback is underestimated. A chorus needs two parallel channels in the model, and different settings give the same sound. 5.9 s of probe signal, 15,000 iterations, 30 starts, 10 listeners. — [Carson et al.](https://arxiv.org/pdf/2601.04867)
- [READ] The earlier phaser version recovered a 0.5 Hz LFO from a first guess of 0.06 Hz, but the authors still set the target rate by hand for the best results, and feedback raised the error from 1.5 % to 10 %. — [Carson et al. 2023](https://ar5iv.labs.arxiv.org/html/2306.01332). A frame-based network handles phaser and flanger from 6.7 s of chirps and gets worse at high LFO rates; chorus is not covered. — [ConMod 2024](https://arxiv.org/html/2406.13935)
- [READ] **Adaptive tracking.** All-pass NLMS filters follow a moving delay with a mean error of 0.05–0.5 samples (5–30 dB SNR, noise source, steps up to 1.5 samples); the most precise one loses lock on a jump of 5 samples. — [2021](https://ar5iv.labs.arxiv.org/html/2101.02406)
- [READ] Delay time was learned in DiffVox through a damped-sinusoid stand-in from a 400 ms start: 2,000 steps, 20–40 min per track on a large GPU. — [DiffVox](https://arxiv.org/html/2504.14735)

### Inferences
- [INFERENCE] Order for our case: polarity and coarse lag from the correlation peak (its sign is the polarity) → drift as the slope of the local lag → L1 filter with a long window → impulse response. Fixed echoes are read as peaks; a residual that is large at high frequencies only, and shrinks with short windows, says "something moves" → local correlation map with the dry → sine-path search → least squares for mix → feedback from the ridge at 2τ.
- [INFERENCE] Expected: delay time to the sample, repeats within 0.5 dB down to about −40 dB, loop filter within a sixth of an octave where the source has energy, LFO rate within 1 %, depth and centre within 0.05 ms, mix within 0.05. Feedback of a moving comb: ±0.1 at best.
- [INFERENCE] A limiter after the effect breaks superposition mainly on loud events. Weight the fit towards moderate levels, estimate a slow gain curve first, and check that the ladder has the same ratio on quiet and loud phrases.

### Gaps
- Nothing found on how a limiter, loudness normalisation or joint-stereo coding biases delay, chorus or flanger estimates.

---

## 5. Several effects together

### Cited findings
- [READ] In a chain of three effects the error on slapback rose from 0.049 to 0.144 and on tremolo depth from 0.049 to 0.09; the position in the chain matters more than its length. — [Hinrichs et al. 2022](https://link.springer.com/article/10.1186/s13636-022-00257-4)
- [READ] When *removing* effects, a random order costs at most 0.6 dB against the true order; with four or five effects performance falls sharply. — [RemFX](https://arxiv.org/html/2308.16177)
- [READ, PDF] Predicting the *set* of effects first and leaving order and settings to a search beat peeling them one by one (exact chain 77.4 % against 70–72 %), because peeling accumulates errors. — [Okita & Katayose 2026](https://arxiv.org/pdf/2604.22276)
- [READ] Chorus and delay in the same chain are the typical confusion ([Wada](https://arxiv.org/html/2507.20624)); a delay is almost invisible to spectral losses beside a reverb ([DiffVox](https://arxiv.org/html/2504.14735)).

### Inferences: who spoils whom [INFERENCE]

| Present | Damage to the estimate of | Remedy |
|---|---|---|
| Feedback delay | reverb time (375 ms at 35 % reads as 2.5 s), direct-to-reverberant ratio | read delay first, take its repeats out or mask their times |
| Reverb | second and later repeats; early reflections of 5–80 ms look like slapback or a still chorus tap | use the first 20–40 ms after onsets, ask for the ladder and for a gain equal in all events |
| Chorus **after** delay or reverb | echo coherence above 1–2 kHz, since direct and repeat meet the LFO at different phases (up to 2A apart) | detect the echo on 100–1500 Hz and on envelopes |
| Chorus **before** the delay | nothing: the repeat is an exact copy of the chorused sound | none |
| Modulated reverb tail | false chorus with random movement | read chorus on onsets and direct sound only |
| Ping-pong | reverb width and chorus width | read S/M at long lags first |
| Ducked or automated delay | ladder and constant gain | judge phrase by phrase, report "on some phrases" |

- **Order proposed:** long lags (delay, ping-pong) → peel off → short moving lags (flanger, chorus) → peel off → reverb on what remains → small joint correction by rendering. Long lags first because they are isolated from pitch and formants and because their error spoils everything after them.

---

## 6. Refining by rendering with the real engine

### Cited findings

| Work | Search | Renders | Distance | Gain | Mark |
|---|---|---|---|---|---|
| [ST-ITO](https://arxiv.org/html/2410.21233) | CMA-ES, population 64 | up to 1,600, about 1 min | learned effect embedding | better than a direct network in 3 of 10 listening cases, otherwise hard to tell | [READ] |
| [Okita & Katayose](https://arxiv.org/pdf/2604.22276) | CMA-ES, 20·d^1.5 trials | about 100 (3 knobs) to 370 (7) | waveform SI-SDR | 18.2 → 22.6 dB with the same predictor (true dry used for scoring) | [READ, PDF] |
| [Plate challenge 2026](https://arxiv.org/pdf/2608.28818) | CMA-ES with restarts, then a one-dimensional search | up to 30,000 per restart, 33 s median on GPU | L1 of **linear** STFT magnitude | 100 % solved; with log magnitude **0–2 %**; two stages faster than one | [READ, PDF] |
| [Compressor matching 2026](https://arxiv.org/html/2607.19645) | pattern search / Bayesian | 300 / 80 | level histograms | Bayesian about 3 times faster, slightly worse on compression; better when started from a network | [READ] |
| [FxSearcher 2025](https://arxiv.org/html/2511.14138v2) | Bayesian | 100, about 72 s | text-audio embedding | beats gradient search for listeners | [READ] |
| [Vocal transfer 2025](https://arxiv.org/html/2505.11315v1) | gradient, 1,000 steps, prior from 365 presets | – | effect embedding | knob error down by up to a third against no prior, yet only equal to always choosing the average preset (5.2 against 5.3); listeners' preference over plain regression not significant | [READ] |
| [TAPE](https://arxiv.org/html/2610.40759) | embedding search against its own decoder | – | – | search 275 times slower and *worse* | [READ] |
| [DeepAFx-ST](https://ar5iv.labs.arxiv.org/html/2207.08759) | SPSA against exact gradients and neural stand-ins (used in training) | – | STFT | exact gradients best; SPSA beats the stand-ins but is unstable and needs a ten times smaller step; EQ and compressor only | [READ] |

- Which distance for movement? Contradictory. Joint time-frequency scattering finds modulation rates where multi-scale spectra fail, and ignores time shifts ([Vahidi et al.](https://arxiv.org/html/2301.10183) [READ]); in 300 trials per case it was *flat* for amplitude modulation, and time-warped **envelopes** won ([Salimi et al. 2025](https://arxiv.org/html/2506.22628v2) [READ]). Both agree that plain multi-scale spectra are bad guides for LFO rate.
- [READ] For a delay with feedback (string model), spectral losses do not find the delay; it has to be supervised or measured, and delay and feedback are strongly coupled. — [2026](https://arxiv.org/html/2610.28043)

### Inferences [INFERENCE]
- Do not search time, rate or phase by rendering. Measure them in the lag domain, then render to correct the *smooth* knobs (levels, feedback, filters, width, depth).
- Compare **the same statistics** on both sides (ladder, S/M response, ridge height, tone per repeat), not raw spectra: only a rough dry signal is needed, and each statistic should move one way with its knob (to be checked), so 5–10 renders per knob should do instead of hundreds.
- Linear magnitudes when the model can match exactly (dry and wet given), envelopes when it cannot.
- A pseudo-dry signal from a removal network is good enough to feed these statistics, not to compare waveforms: whole chains are removed at 14–15 dB SI-SDR in the laboratory ([Okita & Katayose](https://arxiv.org/pdf/2604.22276), guitar, no delay among the effects). Before relying on any de-reverberation network for this, test whether it touches repeats 250–500 ms apart at all (one trained on rooms only may leave them, or cut them as a second voice). If it leaves them, the exact removal of §1.5 takes them out.
- Accuracy of knobs and closeness of sound are two different goals ([Peladeau](https://arxiv.org/html/2310.11781v1), [compressor study](https://arxiv.org/html/2607.19645)): decide which one is shown to the user.

---

## 7. What accuracy is enough

- PubMed: tempo of regular sequences is discriminated at 6 % with one interval, 4 % with two, 3 % with six, and down to 1.5 % between 300 and 800 ms ([doi 10.3758/bf03205262](https://doi.org/10.3758/bf03205262), abstract) [READ]. A delay with several repeats is such a sequence, so **1 % on time** is safe alone; against a host tempo aim at 1 ms [INFERENCE].
- [READ, PDF] A still comb is just heard when the copy is at −13 dB (piano), −18 dB (snare), −16 dB (speech at 15 ms); the best single listener −27 dB; 36 listeners, 0.1–15 ms. — [Brunner et al. 2007](https://www2.users.ak.tu-berlin.de/akgroup/ak_pub/2007/Brunner%20Maempel%20Weinzierl%202007_On%20the%20audibility%20of%20comb%20filter%20distortions%20AES.pdf)
- [READ, PDF] Expert knob precision is taken as 0.05 of the range, without a listening test. — [Jürgens et al. 2020](https://dafx2020.mdw.ac.at/proceedings/papers/DAFx2020_paper_2.pdf)
- **When to dare** [INFERENCE from decision number 2, assuming that an echo added where none exists is as bad as a wrong echo]: with p the chance that the settings are right, switch the delay on only if the chance that an echo exists exceeds 1/(p + 0.88): 53 % for p = 1, 63 % for p = 0.7, 72 % for p = 0.5. Under that, leave it off and say so.

---

## 8. What to build first [INFERENCE]

| Effect | First method | Pilot target (unmeasured) | Evidence |
|---|---|---|---|
| Delay, mono or centred | weighted, whitened autocorrelation in 4–5 bands over 10–30 s; ladder for feedback, ratio per band for tone; arrow of time and triplet as gates | right peak in 95 % of solo takes with a repeat at −20 dB or louder, 80 % on programmed loops; then time ±0.1 ms, feedback ±0.05, level ±1.5 dB, loop cut ± a third of an octave | §1.2, §1.5 |
| Delay left ≠ right, ping-pong | S/M response with a long window; stereo null with our engine's own impulse responses | time ±1 sample, first side always right, feedback ±0.05, width ±10 % | cross-relation, §1.4 |
| Flanger | cepstrum minus mean, path search with overtones, second ridge for the feedback | rate ±3 %, centre ±0.1 ms, depth ±10 %, mix ±0.1, feedback ±0.15 | §2.3, §4 |
| Chorus, stereo | short-lag S/M map, two ridges of opposite sign, path search | rate within ×1.15, depth ±0.25 ms, base ±1.3 ms, mix ±0.05 | §2.2 |
| Chorus, mono | same search on the autocorrelation, pitch masked; small network as judge | rate within ×1.6, depth ±0.8 ms, base ±2.5 ms, mix ±0.1; often "not sure" | §2.2 |
| Dry given | §4 chain | §4 figures | §4 |

**Audio to ask for:** at least 10 s, better 30 s, with a few phrase ends for delay; at least 1.5 LFO cycles for chorus and flanger. Shorter files give an answer marked as unsure.

**Reach of our own engines** (read in the source, to be settled before any analysis code):
- The chorus detunes neighbouring voices by 7 % (`rate·(1 + 0.07·(v − (V−1)/2))`), spreads phases evenly and blends in 25 % random movement by default. A very common target, one voice per side with **one shared LFO and a fixed offset**, is therefore not reachable: with two voices the sides start in antiphase and drift. The flanger engine has the locked offset (`flaPhase`) but its centre stops at 10 ms. A "locked" chorus mode would remove a floor that no estimator can remove.
- First repeat unfiltered: see §1.5.
- Test to run first: fit our engines, dry given, to other implementations. What remains is the best any blind copy can do.

---

## 9. Original ideas (all INFERENCE; no source found that does them for audio effects)

1. **Swap null.** For stereo files with a centred or amplitude-panned source, feed an impulse to our own engine with candidate settings, get h_L and h_R, and compute ‖h_R∗L − h_L∗R‖² divided by the energy of the two terms, against the same figure for "no effect". With the right settings it collapses **whatever the music is**: rhythm, loops, pitch and any EQ common to both sides cancel. One impulse render, two FFTs and two spectral products per candidate, no dry signal, no network. It covers different left and right times, ping-pong, feedback, loop filters, width and pan law, because the engine itself supplies them. It is the cross-relation of blind channel identification (§1.4) with the plug-in as the model. Limits: blind to whatever is identical on both sides; fails on true stereo sources, and then the null stays shallow, which is itself the warning. For chorus the same swap (left file through the right voice and vice versa) holds approximately below about 1 kHz.
2. **Echo floor and arrow of time**, for mono files and loops. Take the loudest third of the frames and look, per band, at the lowest decile of the level change D seconds *later*. A repeat puts a floor under it: level(t+D) hardly ever falls below level(t) by more than the repeat's own loss (only when a new sound happens to cancel it). Do the same D seconds *earlier*: no floor there, because nothing need come before a note. Both curves also contain the smooth decay of the instrument, so look for a local peak, not for a value. The difference of the two curves against D peaks at the delay time; its height gives the level of the first repeat, and the step from D to 2D gives the feedback. A rhythm, even of identical samples, is the same in both directions. No phase is used, so it survives chorus, tape wobble, pitch-shifted and diffused repeats. Related statistics exist for underwater explosions [SNIPPET] ([arrow-of-time metrics](https://pdfs.semanticscholar.org/81fa/7679f772681811714cd57057328e848bc10c.pdf)).
3. **LFO as a binary pulsar, then peel off.** Search rate, depth, centre, phase and side offset on the lag–time map, pieces first and pruned step by step; add the ridges at 2τ and 3τ; mask the pitch. Then prove the result: undo the found effect with the engine's own delay line, x̂(t) = y(t) − m·x̂(t − d(t)) (stable for |m| < 1), and look again. The ridge must be gone and high-frequency coherence must have returned. What disappears is the confidence shown to the user.
4. **Calibration by the engine (indirect inference).** Measure a few statistics on the recording; move our knobs until our engine, fed with a rough dry estimate, gives the *same measured statistics*. Every bias of the reader (filters, interpolation, pan law, codec, limiter if simulated) cancels, since it acts on both sides. Known in econometrics with exactly this bias-correcting property [SNIPPET] ([Gouriéroux, Monfort & Renault 1993](https://ideas.repec.org/a/jae/japmet/v8y1993isps85-118.html)).
5. **Phrases as an array.** Treat each phrase as one sensor of the seismologists' array (§1.2): the echo is the only thing all phrases share. The F-statistic gives a false-alarm rate that can be stated.
6. **Cepstral triplet as a lie detector** (§1.5): two peaks give mix and feedback in closed form, the third must agree. A rhythm has no reason to obey.
7. **Mean-cepstrum subtraction for flangers** (§1.2): formants, EQ, room and still combs vanish, the moving comb stays.
8. **A small judge that sees lags**: three pictures (ladder per band, S/M response, lag–time map) into 50–300 k parameters, trained on our own engines plus open implementations, with "unsure" as a class.
9. **Presence per phrase**: probability of echo for each phrase, to recognise thrown delays and copy the settings from the phrases that have them.

---

## 10. Traps to put in the test battery [INFERENCE]

1. Programmed drums with identical samples, no effect; the same with a synced delay.
2. Four-on-the-floor with eighth hats; arpeggiator with equal velocities.
3. Repeated words, counting, a sung phrase repeated exactly.
4. Held notes, pads, organ, bowed strings, distorted guitar with sustain.
5. Synced delay whose repeats fall on the next notes.
6. Repeat louder than the dry; 100 % wet.
7. Long reverb with delay; delay into reverb; reverb into delay.
8. Early reflections at 10–40 ms; two spaced microphones; Haas widening; polarity-flipped side.
9. Real double of a voice; choir; unison synthesiser.
10. Natural vibrato, tremolo, auto-pan, rotating speaker, phaser.
11. Voice whose pitch period crosses the chorus delay (50–200 Hz against 5–20 ms).
12. LFO slower than the excerpt; triangle, saw, random; two LFOs.
13. Flanger with negative mix, through-zero, feedback ±0.9, delays under 0.5 ms.
14. Chorus with 2, 4 and 8 voices.
15. Ducked delay, thrown delay, delay time automated, tape wobble, pitched, reversed or diffused repeats.
16. MP3 and AAC at 96–128 kbit/s with joint stereo; limiter with 6 dB of reduction; loudness normalisation; 44.1 kHz file in a 48 kHz session.
17. File cut before the tail; file starting inside a repeat; 3, 6, 12 and 30 s excerpts.
18. Stem separated from a full song.
19. Nothing at all: dry voice, dry guitar, dry drums. **The false-alarm rate here is the first figure to publish.**

**Material:** EGFxSet for real hardware (§3); clean-licence sources listed in the reverb note, §5; our own engines and open-source delays and choruses for the rest. Split by singer, player and implementation, never by clip.
