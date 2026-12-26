# Small real-time networks that decide what enters a reverb, and how to train them fast on one 6 GB card

State: 26 December 2026. Study only: nothing was run, trained or downloaded in bulk for these notes.

How to read the marks:
- **[READ]** = the page was opened and the figure is on it. Most pages were read through a fetch tool that extracts the text with a small model, so a figure that will drive a decision deserves one more look at the source. **[READ-PDF]** = the PDF itself was opened page by page (most reliable).
- **[SNIPPET]** = seen only in a search result, not on the page.
- **[INFERENCE]** = reasoning or arithmetic of these notes, not a published statement.

Conventions: V/D/B/O = vocals, drums, bass, other. "cSDR" = median over tracks of the median over 1 s chunks, MUSDB18-HQ test set (50 songs) unless noted. "Latency" = algorithmic latency (window plus look-ahead), without computing time. RTF = computing time / audio time on one CPU thread unless noted.

---

## 0. Do the two arguments of the idea hold? (pre-delay pays for the look-ahead; the reverb hides the artefacts)

### Takeaway
Argument 1 holds only when the pre-delay in use is at least about 21-35 ms (a 1024-sample window at 48 kHz is already 21.3 ms). It fails for short rooms, ambiences and any preset with 0-20 ms of pre-delay, unless the window is shortened (11.6 ms and 5.8 ms have been shown to work for vocals, at more computing).
Argument 2 is well supported for the topology "intact original + estimated component", but no listening test with a reverb in the path was found. Theory says the reverb smooths fast mask flutter by 17-29 dB, while **leakage of the wrong instrument is not hidden at all**: the network must be trained and judged on leakage, not on artefacts.

### Cited Findings
- [READ-PDF] Closest published experiment to a reverb send. Listeners heard the untouched stereo recording and mixed in an object extracted by blind separation. Mean threshold of audibility **-14.9 dB**, mean threshold of acceptable quality **+0.2 dB** (relative to the reference), 9 valid listeners, speech, room RT60 1.1 s. The extractor used was the worst of the three tested: the extracted object alone had only about 3.5 dB SIR and about -3 dB SDR on that talker (read off the plots). — [Coleman et al., LVA/ICA 2018](https://personalpages.surrey.ac.uk/p.jackson/pub/lva18/ColemanLiuFrancombeJackson_14LVAICA2018_preprint.pdf)
- [READ-PDF] The same paper: with remixing "some separation artefacts may be masked"; when the scene is built only from extracted sources "degradations in the target quality due to the BSS are more exposed". — [Coleman et al.](https://personalpages.surrey.ac.uk/p.jackson/pub/lva18/ColemanLiuFrancombeJackson_14LVAICA2018_preprint.pdf)
- [READ-PDF] Music remix test: vocals raised by 0 / 6 / 12 dB with five separators, 15 listeners, 6 songs, quality scale 0-1 against the true remix. — [Wierstorf et al., AES 143, 2017](https://hagenw.github.io/pubs/wierstorf_et_al-2017-evaluation_of_source_separation_for_remixing.pdf)

| Separator | Vocal SDR | Quality at 0 dB | Quality at +6 dB | Quality at +12 dB |
|---|---|---|---|---|
| UHL3 | 5.3 dB | > 0.98 | >= 0.95 | 0.83 |
| NUG3 | 4.1 dB | > 0.98 | not given in text | not given in text |
| OZE | 1.3 dB | > 0.98 | >= 0.95 | (balance only 0.46: heavy interference) |
| GRA3 | -2.2 dB | > 0.98 | >= 0.95 | not given in text |
| KON | -4.3 dB | 0.75 | 0.53 | 0.34 |

- [READ-PDF] Authors' conclusion: little effect on quality up to +6 dB; at +12 dB all five introduced perceptible artefacts, "indicating that the amount of remixing should be constrained". — [Wierstorf et al.](https://hagenw.github.io/pubs/wierstorf_et_al-2017-evaluation_of_source_separation_for_remixing.pdf)
- [READ] Remixing gain chosen per item by a network that predicts quality; the listening test succeeded with gains that differed by up to **23 dB** between items: the tolerable amount depends strongly on the material. — [Torcoli et al., WASPAA 2021](https://arxiv.org/abs/2107.10151)
- [SNIPPET] FitzGerald, "Upmixing from mono" (DSP 2011): masking resolves most problems from residual bleed and separation artefacts if the separations are made with care. — [core.ac.uk](https://core.ac.uk/download/301304889.pdf) (the page refused the fetch)
- [SNIPPET] 2-to-5 channel upmix study: spectral artefacts and interference are generally masked when the full field plays, but localisation can suffer. — [AES e-lib 15187](https://www.aes.org/e-lib/browse.cfm?elib=15187)
- [READ-PDF] Exponentially decaying reverberation multiplies the modulation depth of an intensity envelope by m(F, T) = [1 + (2*pi*F*T/13.8)^2]^(-1/2), F = modulation frequency, T = reverberation time: "characteristics of low-pass filtering". If the response builds up gradually (order n) the exponent becomes -(2n-1)/2, so the smoothing is even stronger. — [Unoki et al., EUSIPCO 2013, eq. 3 and 11](https://www.eurasip.org/Proceedings/Eusipco/Eusipco2013/papers/1569746153.pdf)
- [READ] A causal vocal separator with a 128-sample hop leaves "a buzz at multiples of 344.5 Hz", the frame rate. — [realtime-vocal-separation](https://github.com/yunqiyunqili/realtime-vocal-separation)
- [READ-PDF] Offline models streamed below their window length leave artefacts "highly noticeable ... a background buzz rather than clicks". — [Sechet et al., Sept 2026](https://arxiv.org/pdf/2609.35397)
- [SNIPPET] Contrary opinion (vendor blog, not a test): a separated vocal "can have drum ghosts or metallic ringing in the reverb tail". — [dj.studio](https://dj.studio/blog/stem-separation-djs-methods-benchmarks)
- [READ] One network can serve several look-aheads: trained with random look-ahead 0-2 frames, quality rises with look-ahead (PESQ 2.76 to 2.82 from 0 to 1 frame) and stays close to networks specialised for each latency (UTMOS 2.31 / 2.37 against 2.36 / 2.42). Speech only. — [One Model, Many Latencies, June 2026](https://arxiv.org/html/2606.25621)

### Inferences
- [INFERENCE] If the estimated stems sum to the mix (the > 0.98 ratings at 0 dB suggest they nearly do), raising one by 6 dB equals "mix + 1.0 x estimate" and +12 dB equals "mix + 3.0 x estimate". So Wierstorf's +6 dB column is a **dry signal plus the estimate at its own natural level, without any reverb**, and even a -2.2 dB SDR separator scored >= 0.95. A normal reverb return sits well below that level and is smeared, so 4-5 dB SDR should be enough for a send. This is the strongest quantitative support for argument 2. (Those SDR values are 2016 campaign averages, not directly comparable with today's medians.)
- [INFERENCE] Modulation loss computed from the formula above, in dB of modulation depth. It says how much a flutter of the mask is smoothed by the late tail:

| Flutter rate | T60 0.5 s | T60 1 s | T60 2 s | T60 3 s |
|---|---|---|---|---|
| 4 Hz | -2.6 | -6.4 | -11.5 | -14.9 |
| 8 Hz | -6.4 | -11.5 | -17.3 | -20.8 |
| 16 Hz | -11.5 | -17.3 | -23.3 | -26.8 |
| 32 Hz | -17.3 | -23.3 | -29.3 | -32.8 |

- [INFERENCE] Limits of that table: it is valid for the diffuse late tail. Early reflections and short rooms (0.3-0.6 s) smooth very little, so artefacts are least hidden exactly where the pre-delay is also shortest.
- [INFERENCE] A steady leak (snare in the "voice only" send at -10 dB) comes out of the reverb still at -10 dB, only longer. The reverb hides **SAR** problems, not **SIR** problems.
- [INFERENCE] Exact algebra for a two-way complementary split x = a + b with sends g1, g2: send = g2*x + (g1-g2)*a_est. The error entering the reverb is (g1-g2) times the separation error. Consequences: with equal sends the network cancels out completely (the plain reverb, no regression); a floor of -12 dB instead of silence lowers the error by 2.5 dB, a floor of -6 dB by 6 dB. "Reduce" is much safer than "remove".
- [INFERENCE] Latency table for the send:

| Design | 44.1 kHz | 48 kHz | Evidence |
|---|---|---|---|
| 256/64 | 5.8 ms | 5.3 ms | vocals only, 3.73 GMAC/s |
| 512/128 | 11.6 ms | 10.7 ms | vocals only, 2.04 GMAC/s |
| 1024/512, no look-ahead | 23.2 ms | 21.3 ms | 4 stems, 1.3-1.6 GMAC/s |
| 1024/512, 1 frame look-ahead | 34.8 ms | 32.0 ms | the useful step (+0.19 dB on the large network) |
| 1024/512, 2 frames look-ahead | 46.4 ms | 42.7 ms | 4 stems, 1.9 GMAC/s |

  Add one hop (10.7 ms at 512) if the network runs in a background thread instead of inside the audio callback.
- [INFERENCE] When the user's pre-delay is shorter than the network needs, there are only three honest choices: report the difference to the host as latency (dry delayed too), let the wet start later than asked, or switch the network off. A look-ahead chosen from the pre-delay (one network trained with random look-ahead) is the elegant form.

### Gaps
- No listening test of "separator into a reverb, dry untouched" was found, with any algorithm. Four differently worded searches returned nothing. This would be original evidence and is cheap to obtain with a few listeners.
- FitzGerald's numbers could not be checked (site refused the fetch).

---

## 1. Low-latency music source separation: quality, latency, size, CPU

### Takeaway
At 23-46 ms, networks under 0.5 M parameters give 4.1-5.5 dB cSDR on four stems. The smallest that has been shown to work runs on a 1 GHz audio DSP: **131 thousand parameters, 1.89 GMAC/s, 4.70 dB** (Sept 2026). Three different designs have been measured in real time on a **single CPU core** (HS-TasNet-Small, causal Conv-TasNet, Band-SCNet). Quality falls steeply when latency goes below the analysis window, and gains less than 1 dB above it.

### Cited Findings

| System | Latency | Params | GMAC/s | cSDR mean (V/D/B/O) | Measured on CPU | Source |
|---|---|---|---|---|---|---|
| Slim, no deep filter | 23 ms | < 129 K | 1.30 | 4.04 | 7.56 ms per 11.6 ms frame on a 1 GHz SHARC-FX | [1] |
| Slim + deep filter, LA 0 | 23 ms | 129 K | 1.55 | 4.10 | 8.98 ms (projected) | [1] |
| Slim + deep filter, LA 2 | 46 ms | 129 K | 1.55 | 4.34 | 8.98 ms (projected) | [1] |
| **Deployed, LA 2** | 46 ms | **131 K** | **1.89** | **4.70** (5.09/5.65/3.87/4.18) | 10.43 ms per frame, 90 % of budget | [1] |
| Full band + deep filter | 35-46 ms | 444 K | 13.31 | 5.49 | too heavy for the DSP | [1] |
| RT-STT | 23 ms | 383 K | 11.39 (measured by [1]) | 5.17 (5.56/5.84/5.26/4.02) | none published; GPU 5.80 ms fp32, 1.01 ms fp16 | [2] |
| HS-TasNet-Small | 23 ms | 16 M | >= 1.38 | 4.48 (5.21/4.89/4.42/3.42) | **3.98 ms, 1 core** i7-12850HX | [3] |
| HS-TasNet | 23 ms | 42 M | >= 3.62 | 4.65 (5.13/5.22/4.59/3.64) | 9.10 ms, 1 core; 4.26 ms, 4 cores | [3] |
| X-UMX made causal | 23 ms | 31 M | 2.71 | 3.93 (4.65/4.36/3.79/2.92) | 9.85 ms, 1 core | [3] |
| TasNet causal | 23 ms | 51 M | >= 4.39 | 4.40 (5.02/4.38/4.73/3.48) | 9.81 ms, 1 core | [3] |
| Conv-TasNet F12 (vocals only) | **11.6 ms** | 6.02 M | 2.04 | V 4.90 | RTF **0.44**, one core Xeon Gold 6150; 0.30 on M2 Pro | [4] |
| Conv-TasNet F6 (vocals only) | **5.8 ms** | 5.49 M | 3.73 | V 4.92 | RTF 0.56 | [4] |
| Conv-TasNet F23 (vocals only) | 23.2 ms | 7.07 M | 1.20 | V 4.46 | RTF 0.43 | [4] |
| MusicSparse S / C (vocals only) | FFT 1024/512 asym. / 512 | 0.63 M | 3.35 / 1.78 | V 2.58 / 2.51 | p99 5.95 / 2.67 ms per 11.6 ms | [4] |
| Deep Latent Masking (MUSDB18, not HQ) | 23 ms | 5.7 M | n/a | 6.47 (6.91/7.05/7.29/4.62) | none published | [5] |
| Online SCNet | 92 ms | 4.36 M | 12.25 GFLOP/s | 7.09 (8.53/8.23/6.16/5.64) | RTF 0.428, 1 thread i7-13700H | [6] |
| **Band-SCNet** | 92 ms | 2.59 M | 17.59 GFLOP/s | **7.79** (8.74/9.44/7.13/5.87) | RTF **0.478**, 1 thread i7-13700H | [6] |
| MMDenseNet + look-back (accompaniment only) | 0.65-1.19 s | 574 K | n/a | accomp. 13.7-14.0 | RTF 0.40-0.44, 1 core Xeon Silver 4116 | [7] |
| HT-Demucs streamed as is | 23 / 93 ms | 42 M | n/a | 6.97 / 8.47 | GPU only (RTF 0.89 on RTX 5080) | [5] |

  Sources, all [READ], those with * [READ-PDF]: [1] [Real-Time MSS on a Low-Power Audio DSP, Sept 2026](https://arxiv.org/html/2609.12201v1); [2] [RT-STT, Nov 2025](https://arxiv.org/html/2511.13146v1); [3] [HS-TasNet, ICASSP 2024](https://arxiv.org/html/2402.17701v1); [4] [realtime-vocal-separation, Apache-2.0](https://github.com/yunqiyunqili/realtime-vocal-separation); [5]* [Adapting offline models, Sept 2026](https://arxiv.org/pdf/2609.35397); [6]* [Band-SCNet, Interspeech 2025](https://www.isca-archive.org/interspeech_2025/yang25d_interspeech.pdf); [7] [MMDenseNet real-time, 2024](https://arxiv.org/html/2407.00657v1).
- [READ] How the 131 K network is built: causal TFC-TDF U-Net on the real-valued STFT 1024/512, keeps 384 bins (0-16.5 kHz; the slim one keeps 192 bins, 0-8.27 kHz) and rebuilds the top from the mixture with **one gain per source**; GRU; complex ratio mask, "so silence maps to silence"; a 5-tap complex filter per bin (58.5 K parameters in the large network). — [2609.12201](https://arxiv.org/html/2609.12201v1)
- [READ] What look-ahead buys there: strictly causal deep filter +0.38 dB over no filter; one future frame another +0.19 dB; then flat. The slim network gains 0.06 dB causal and 0.30 dB only with both future frames. — [2609.12201](https://arxiv.org/html/2609.12201v1)
- [READ] The deep filter does nothing for bass (its blend converges to 0.007; forcing it costs up to 3.8 dB); bass is the weakest stem of the deployed network (3.87 dB). — [2609.12201](https://arxiv.org/html/2609.12201v1)
- [READ-PDF] Quality against latency for three big models: above one analysis window (93-139 ms) the gain up to 3 s is below 1 dB; from 93 to 23 ms all lose about 1.5 dB. Drums profit least from future context, bass most. — [2609.35397](https://arxiv.org/pdf/2609.35397)
- [READ-PDF] Making SCNet causal costs 1.86 dB, of which at least 1.1 dB comes from the smaller causal architecture and at most 0.74 dB from the missing future. A loss restricted to the streamed samples gains at most 0.1 dB. — [2609.35397](https://arxiv.org/pdf/2609.35397)
- [READ-PDF] Band-SCNet's reason for 92 ms: a 23 ms window is "too short for accurately capturing the full dynamics of low-frequency components". — [Band-SCNet](https://www.isca-archive.org/interspeech_2025/yang25d_interspeech.pdf)
- [READ] For vocals, going from 23 to 11.6 and 5.8 ms did **not** lower SDR (4.46 / 4.90 / 4.92 dB): "compute is the real constraint". — [realtime-vocal-separation](https://github.com/yunqiyunqili/realtime-vocal-separation)
- [READ] Listening quality of the 23 ms class is poor by itself: MUSHRA quality 37 +/- 23 for HS-TasNet against 66 +/- 26 for Demucs v4, 16 listeners. — [HS-TasNet](https://arxiv.org/html/2402.17701v1)
- [READ] More songs matter: 150 extra songs lift HS-TasNet from 4.65 to 5.55 dB. — [HS-TasNet](https://arxiv.org/html/2402.17701v1)
- [READ] RT-STT size trade: 2 layers instead of 1 give 5.51 dB at twice the time; joint modelling of the stems gives 5.17 against 4.92 dB. — [RT-STT](https://arxiv.org/html/2511.13146v1)
- [READ] Offline reference for size: Moises-Light-S 2 M x 4 networks 8.65 dB; Moises-Light 5 M x 4, 9.96 dB. — [Moises-Light, WASPAA 2025](https://arxiv.org/html/2510.06785v1)
- [SNIPPET] In the ICASSP 2024 Cadenza challenge the causal systems all did worse than the non-causal ones. — [arXiv 2310.03480](https://arxiv.org/abs/2310.03480v2)

### Inferences
- [INFERENCE] Smallest network that could serve the send: the 130 K class, 1.3-1.9 GMAC/s, about 5 dB for vocals and 5.6 dB for drums at 23-46 ms. Wierstorf's test (section 0) says this class is sufficient as an addition to an intact original.
- [INFERENCE] A send for a reverb does not need four stems. Three outputs (voice, drums, rest = input minus the others) cut the last layers and guarantee that the parts sum exactly to the input.
- [INFERENCE] 192 bins plus one gain for the top suits a reverb, whose highs are damped anyway; the lows below about 150-200 Hz can bypass the network (the window cannot resolve them and most reverbs filter them).
- [INFERENCE] CPU cost cannot be read from GMAC/s: 2.04 GMAC/s takes 44 % of a server core through a generic runtime [4], while 0.8 GMAC/s takes 5 % of a laptop core with hand-written kernels (PercepNet, section 2). The kernels matter as much as the network.

### Gaps
- No published SDR for a network under 100 K parameters on music, and none that uses only per-band gains (RNNoise style) for voice / drums / rest. The ceiling of such band gains can be measured with ideal masks in minutes, without training.
- RT-STT, the DSP network and Deep Latent Masking publish no desktop CPU timing.
- Everything above is trained on MUSDB18-HQ, whose licence excludes it here (section 5). No figure exists for a small causal network trained only on freely licensed data.

---

## 2. Small speech enhancement and dereverberation networks

### Takeaway
Speech clean-up is solved at tiny cost: 22-500 K parameters, RTF 0.01-0.1 on one thread. At 48 kHz the usable references are RNNoise, PercepNet, DeepFilterNet 1-3, DPDFNet and an int8 build of FastEnhancer. **None of them is published for singing or music**, and the two papers that do use singing data are 16 kHz and weak.

### Cited Findings

| Network | Rate | Params | MAC/s | Latency | PESQ (VB-DEMAND) | CPU | Source |
|---|---|---|---|---|---|---|---|
| RNNoise | 48 k | 0.06 M | 0.04 G | n/a | 2.33 | RTF 0.027, i5-8250U | [a] |
| PercepNet | 48 k | 8.0 M | 0.8 G | 40 ms look-ahead [SNIPPET] | 2.73 | 5.2 % of one i7-8565U core [SNIPPET] | [a][b] |
| DeepFilterNet | 48 k | 1.78 M | 0.35 G | 40 ms | 2.81 | RTF 0.11, i5-8250U | [a] |
| DeepFilterNet2 | 48 k | 2.31 M | 0.36 G | 40 ms (20 ms window, 10 ms hop, 2 frames) | 3.08 | RTF 0.04, i5-8250U; 0.42 Raspberry Pi 4 | [a] |
| DeepFilterNet3 | 48 k | 2.14 M | 0.35 G | 2 frames look-ahead | 3.17 | n/a | [c][d] |
| DPDFNet-2 / -8, 48 k HR | 48 k | 2.58 / 3.63 M | 2.42 / 7.17 G | n/a | n/a | n/a | [e] [SNIPPET] |
| Full-band mobile DNN | 48 k | 0.45 M | see note | 2048 window, no look-ahead | 2.82 | RTF 0.014, Pixel 7 | [d] |
| ULCNet | 16 k | 0.69 M | 0.098 G | n/a | 2.87 | RTF 0.02 i5-8250U; 0.127 Cortex-A53 | [f] |
| GTCRN | 16 k | 24 K | 40 M | 0 look-ahead | 2.87 | RTF 0.060 Xeon | [g] |
| FSPEN (re-implemented) | 16 k | 79 K | 64 M | n/a | 3.00 | RTF 0.046 Xeon | [g] |
| LiSenNet (streamable version) | 16 k | 37 K | 56 M | n/a | 2.98 | RTF 0.034 Xeon | [g] |
| UL-UNAS | 16 k | 169 K | 34 M | 0 look-ahead | 3.09 | n/a | [h] |
| FastEnhancer-T / B / S | 16 k | 22 / 92 / 195 K | 55 / 262 / 664 M | n/a | 2.99 / 3.13 / 3.19 | RTF 0.012 / 0.022 / 0.034 Xeon | [g] |
| FastEnhancer-M / L | 16 k | 492 K / 1.1 M | 2.9 / 11 G | n/a | 3.24 / 3.26 | RTF 0.101 / 0.313 Xeon | [g] |
| FastEnhancer-M, int8 C runtime | **48 k** | n/a | n/a | one frame every 6.67 ms; total latency not stated | -0.006 PESQ against fp32 | RTF **0.069** on one M2 core (ONNX fp32: 0.230) | [i] |

  Sources, [READ] unless marked: [a] [DeepFilterNet2](https://ar5iv.labs.arxiv.org/html/2205.05474); [b] [PercepNet](https://arxiv.org/abs/2008.04259v2); [c] [DPDFNet](https://arxiv.org/html/2512.16420v2); [d] [Lightweight full-band DNN](https://arxiv.org/html/2509.05079v1); [e] [DPDFNet model card](https://huggingface.co/Ceva-IP/DPDFNet); [f] [ULCNet](https://ar5iv.labs.arxiv.org/html/2312.08132); [g] [FastEnhancer](https://arxiv.org/html/2509.21867v1); [h] [UL-UNAS](https://arxiv.org/html/2503.00340v1); [i] [faster-enhancer.c](https://arxiv.org/abs/2607.25350).
- [READ] **Fewer MACs did not mean faster**: GTCRN has 40 M and RTF 0.060, FastEnhancer-B has 262 M and RTF 0.022 on the same CPU. Causes given: caching for time kernels > 1, LayerNorm that cannot be fused, sub-band splitting, grouped RNNs. — [FastEnhancer](https://arxiv.org/html/2509.21867v1)
- [READ] Real-time pacing costs more than a benchmark loop: 4.2x more per frame at the audio-callback rhythm; the cheapest core placement misses 96 % of the deadlines. — [faster-enhancer.c, July 2026](https://arxiv.org/abs/2607.25350)
- [READ] Better training alone, same 1.78 M network: PESQ 2.81 to 2.92 (schedules), 2.98 (multi-resolution loss), 3.04 (data and augmentation). — [DeepFilterNet2](https://ar5iv.labs.arxiv.org/html/2205.05474)
- [READ] State problem in long use: after 3-4 s of silence the networks cut the start of speech. Fine-tuning on continuous 30-40 s segments (batch 1, 5,000 iterations, lr 1e-5) cured it. — [DPDFNet](https://arxiv.org/html/2512.16420v2)
- [READ] Singing denoiser: ~450 K parameters, **16 kHz**, window 512 / hop 64, 2.2 ms per frame on an unnamed CPU, trained with GTSinger, VocalSet and others. PESQ 1.55 to 1.76, STOI falls. No baseline. Its "6.2 ms latency" leaves out the 32 ms window. — [arXiv 2603.29326](https://arxiv.org/html/2603.29326v1)
- [READ] Voice / singing dereverberation by a residual mask: **16 kHz**, hop 256, "9 ms" on unnamed hardware, SRMR 3.3 normal and 2.5 heavy, called by the author below the state of the art; no size given. — [arXiv 2510.00356](https://arxiv.org/html/2510.00356v1)
- [SNIPPET] "While Deep Filter Net excels in noise reduction, its dereverberation performance remains limited." — [PMC11820353](https://www.ncbi.nlm.nih.gov/pmc/articles/PMC11820353/)

### Inferences
- [INFERENCE] For "hiss and breaths" and "noise" the RNNoise / FastEnhancer-T size is enough in principle, but it needs its own training on singing and instruments: a speech-trained network treats music as noise.
- [INFERENCE] The "recording's own room" split is the least proven of the five: no small, low-latency, 48 kHz network for music exists in the literature found.
- [INFERENCE] Note on the full-band mobile DNN: the printed 0.0064 GMAC cannot be per second (0.45 M weights used 47 times a second already make 21 M); it is probably per frame.

### Gaps
- No published test of DeepFilterNet, PercepNet or RNNoise on singing at 48 kHz (how much voice or vibrato they remove).
- DeepFilterNet3's own paper could not be read (the fetch returned a compressed file); its figures come from later papers.

---

## 3. Signal-processing baselines for the same split

### Takeaway
For attacks against notes, signal processing is a serious rival: a two-envelope detector costs nothing and has no latency; median-filter splitting is good but slow (Eventide's commercial splitter takes 70-80 ms). For voice / drums / rest there is no signal-processing rival. Where both were measured, a network gained about 2 dB on average and 2-2.6 dB on the percussive part.

### Cited Findings
- [READ] Harmonic / percussive on DSD100, average SDR: kernel additive modelling (a generalised median filter) 4.01 dB against 5.99 dB for a network; percussive part 1.42 against 3.35 dB, in the 46 ms / 9 ms setting. — [Drossos et al. 2018](https://ar5iv.labs.arxiv.org/html/1807.11298)
- [READ] Networks of only 550-610 K parameters reach 6.36-6.71 dB average on MUSDB18 (percussive 3.16-3.70, harmonic 9.56-9.93). — [Lordelo et al. 2019](https://ar5iv.labs.arxiv.org/html/1905.01899)
- [READ] Impulsive / stationary split with band gains (24 ERB bands) plus an 8-tap complex filter up to about 6 kHz: 2.2 M parameters, 44.1 kHz, STFT 2048/512, trained on **50 hours** of synthetic scenes. Higher SI-SDR than median filtering, wavelets and Conv-TasNet (values only in a figure). Median filtering degrades when the impulses contain silences: background leaks into them. — [IS3, 2025](https://arxiv.org/html/2509.02622)
- [READ] SplitEQ latency "about 70ms - 80ms, depending on sample rate" (Eventide staff, 9 Nov 2021); a second staff post gives the same range. — [Eventide forum 1](https://www.eventideaudio.com/?p=160466), [2](https://www.eventideaudio.com/?p=160897)
- [READ] Eventide staff on why: to call a sound tonal the system must see that it is stable and repeating, so the split "inherently requires introducing latency". — [Eventide forum](https://www.eventideaudio.com/?p=162998)
- [SNIPPET] A causal median filter has half the length, so "harmonic separation suffers while the percussive separation quality is acceptable". — [Music-Separation-TF](https://www.github.com/sevagh/Music-Separation-TF)
- [READ] A real-time causal version exists (CUDA and Intel IPP) but publishes no quality figures; "1024-hop" is its sweet spot. — [Zen](https://github.com/sevagh/Zen)
- [SNIPPET] The newest sines / transients / noise method (fuzzy masks, 2023) is still median-filter based and offline; no real-time neural version by the same authors was found. — [Fierro and Valimaki](https://arxiv.org/abs/2210.14041v2)
- [SNIPPET] Real-time harmonic / percussive equaliser by iterating inside a sliding block, no latency figure found. — [Ono et al., ISMIR 2008](https://typeset.io/pdf/a-real-time-equalizer-of-harmonic-and-percussive-components-2olyz4hay4.pdf)

### Inferences
- [INFERENCE] Which tool for which split:

| Split wanted | Cheapest credible tool | When a network is really better |
|---|---|---|
| Attacks / notes, single instrument | two envelopes, 0 ms (already in the project's notes) | hardly ever |
| Attacks / notes, full mix | median filter, 40-130 ms | yes, at the 23 ms the pre-delay allows |
| Voice / drums / rest | none | always: +2 to +4 dB on drums |
| Hiss, breaths, noise | noise gate, spectral subtraction | yes, for breaths and changing noise |
| Own room of the recording | late-energy suppressor | plausible, unproven for music |

- [INFERENCE] The causal 23 ms networks (drums 5.2-5.8 dB) beat the offline median-filter family (1.4 dB) even though they see no future. The test sets differ (MUSDB18-HQ, DSD100), so the gap is indicative.

### Gaps
- No low-latency median-filter figures on MUSDB with SDR, so the baseline for this project must be measured in-house before any training.

---

## 4. Separation used only to feed an effect: papers and products

### Takeaway
The general idea is not new: reverb on separated sources appears in a 2006 paper, DJ programs ship "vocal reverb" on stems, and Eventide sells a transient / tonal splitter with a reverb on each part. The specific form studied here (network only on the reverb send, dry bit-exact, look-ahead paid by the pre-delay, proportional sends) was **not found** anywhere.

### Cited Findings
- [READ-PDF] Woodruff, Pardo and Dannenberg (ISMIR 2006) separated instruments with the help of the score to change levels "or add audio effects such as reverb"; only the separated sources were evaluated, not the remix. Cited in — [Wierstorf et al.](https://hagenw.github.io/pubs/wierstorf_et_al-2017-evaluation_of_source_separation_for_remixing.pdf)
- [READ] VirtualDJ pads "Vocal Echo", "Vocal Reverb", "Instrument Beat Grid" and "Instrument Echo" apply an effect to one separated stem only. — [VirtualDJ manual](https://virtualdj.com/manuals/virtualdj/interface/stems2/)
- [READ] Serato DJ Pro separates four stems in real time and has a "Stems FX" pad mode. — [Serato](https://serato.com/dj/pro/stems); [SNIPPET] with vocal echo, instrumental echo and braker, drums echo — [Digital DJ Tips](https://www.digitaldjtips.com/2022/10/real-time-stems-separation-comes-to-serato-dj-software/)
- [READ] Eventide Physion Mk II: transient and tonal parts, each with its own chain; both lists contain delay and reverb. — [Sound on Sound](https://www.soundonsound.com/reviews/eventide-physion-mk-ii)
- [SNIPPET] Neural plug-ins usually need a background thread because models want fixed block sizes. — [Neutone SDK](https://arxiv.org/pdf/2508.09126)

### Inferences
- [INFERENCE] Original elements that could be claimed as the plug-in's own: the dry signal never touches the network; send = weighted sum of parts that add up exactly to the input; look-ahead chosen from the pre-delay; training target defined after a reverberator instead of on the separated sound (see section 6).

### Gaps
- No product was found that offers "how much of the voice / drums / rest goes into the reverb" on a mix bus.

---

## 5. Datasets: licences that allow distributing trained weights in a free AGPL plug-in

### Takeaway
Drums and "rest" are well covered by CC BY 4.0 data (Slakh2100, AAM, StemGMD, E-GMD). **Singing is the bottleneck**: only VocalSet (10.1 h, exercises) is clean. All the standard real-music sets (MUSDB18-HQ, MoisesDB, MedleyDB, Cambridge-MT / RawStems, MTG-Jamendo) are non-commercial. Training on synthetic data alone is a proven failure mode: in chamber music, 6.2 dB on rendered pieces became 0.3 dB on real recordings.

### Cited Findings

| Dataset | Content | Size | Licence as stated on the page | For AGPL weights |
|---|---|---|---|---|
| MUSDB18-HQ | 150 songs, 4 stems, 44.1 kHz | 22.7 GB, ~10 h | "Other (Non-Commercial)", "educational purposes only", no commercial use without permission; 46 tracks from MedleyDB CC BY-NC-SA | **No** — [Zenodo](https://zenodo.org/records/3338373) [READ] |
| MoisesDB | 240 songs, 45 artists (count from [MSST](https://arxiv.org/html/2607.23395v1)) | n/a | CC BY-NC-SA 4.0 | **No** — [GitHub](https://github.com/moises-ai/moises-db) [READ] |
| MedleyDB | multitracks | restricted access | "non-commercial research use only", CC BY-NC-SA | **No** — [Zenodo](https://zenodo.org/records/1649325) [READ] |
| RawStems v3 | 573 songs, 48 kHz / 24 bit, from Cambridge-MT | n/a | "see-original-files" | **No / unclear** — [Hugging Face](https://huggingface.co/datasets/yongyizang/RawStems) [READ] |
| MTG-Jamendo | 55,000 full tracks, MP3 | n/a | per-track CC, but dataset "solely for non-commercial research" | **No** — [GitHub](https://github.com/MTG/mtg-jamendo-dataset) [READ] |
| URMP | 44 chamber pieces | 12.5 GB | no licence text on the page | **Unclear** — [Rochester](https://labsites.rochester.edu/air/projects/URMP.html) [READ] |
| **Slakh2100** | 2,100 rendered MIDI songs, stems, no voice | **145 h**, 104 GB | CC BY 4.0 | **Yes** — [Zenodo](https://zenodo.org/records/4599666) [READ] |
| **AAM** | 3,000 artificial tracks, multitrack | 210 GB | CC BY 4.0 | **Yes** — [Zenodo](https://zenodo.org/records/5794629) [READ] |
| **StemGMD** | 9 drum pieces, 10 acoustic kits | **1,224 h** (136 h mixes), 1.13 TB | CC BY 4.0 | **Yes** — [Zenodo](https://zenodo.org/records/7860223) [READ] |
| **E-GMD** | human drumming, 43 kits, 24 bit | **444 h**, 90 GB | CC BY 4.0 (Google) | **Yes** — [Magenta](https://magenta.tensorflow.org/datasets/e-gmd) [READ] |
| **VocalSet** | 20 singers, 17 techniques, monophonic | **10.1 h**, 2.1 GB | CC BY 4.0 | **Yes** — [Zenodo](https://zenodo.org/records/1193957) [READ] |
| **FSD50K** | 51,197 sound events | 108 h | per clip: CC0 19,873; CC-BY 23,506; CC-BY-NC 6,041; Sampling+ 1,777 | **Yes for the CC0 and CC-BY clips** (85 %) — [Zenodo](https://zenodo.org/records/4060432) [READ] |
| **Hi-Fi TTS** | speech, 10 speakers, 44.1 kHz | 292 h | CC BY 4.0 | **Yes** — [OpenSLR 109](https://www.openslr.org/109/) [READ] |
| Vocal92 | a cappella singing and speech, 92 singers | 147 h | one listing says CC BY 4.0, the paper says non-commercial | **Ask the authors** — [ResearchGate](https://www.researchgate.net/publication/369042871_Vocal92_Multimodal_Audio_Dataset_with_a_Cappella_Solo_Singing_and_Speech) [SNIPPET] |
| Acappella | YouTube singing | 46 h | CC BY 4.0 but copyright stays with the video owners | **No** — [Acappella](https://ipcv.github.io/Acappella/acappella/) [SNIPPET] |

- [READ] **Synthetic-to-real gap**: a causal Conv-TasNet trained on rendered ensembles gives 6.2 dB on rendered validation and **0.3 dB** on real recordings (non-causal: 6.9 and 0.4). Causes given: few virtual instruments, few rooms, tuning of real players. — [arXiv 2505.17823](https://arxiv.org/html/2505.17823v1)
- [READ] Slakh paper: a model trained on Slakh alone does not separate MUSDB18 well; Slakh **added** to MUSDB18 helps bass by about 0.8 dB and drums by about 1.4 dB SI-SDR, only 0.1 dB more than adding random remixes. (Signs in the web version are garbled; differences computed from the table.) — [ar5iv 1909.08494](https://ar5iv.labs.arxiv.org/html/1909.08494)
- [SNIPPET] Quality and diversity of the stems matter more than quantity; classic augmentation had "a very limited impact" for vocals with a U-Net. — [Pretet et al., ICASSP 2019](https://arxiv.org/abs/1906.02618)
- How other open projects handle weights:
  - [READ] Open-Unmix: repository MIT; UMXL weights "only licensed for non-commercial use (CC BY-NC-SA 4.0)"; UMXHQ is trained on MUSDB18-HQ and has no separate notice. — [README](https://raw.githubusercontent.com/sigsep/open-unmix-pytorch/master/README.md)
  - [READ] HT-Demucs weights carry an MIT tag, but since August users have asked whether that is intended (earlier issues spoke of "research purpose"); eight posts, no answer from the maintainer. — [Hugging Face](https://huggingface.co/adefossez/HTDemucs/discussions/1)
  - [READ] Spleeter: code MIT; the README does not state a licence for the weights. — [GitHub](https://github.com/deezer/spleeter)
  - [READ] DeepFilterNet: "All code and model weights" MIT or Apache-2.0. — [GitHub](https://github.com/Rikorose/DeepFilterNet)
  - [READ] RNNoise publishes the list of public datasets behind its models (OpenSLR sets, Hi-Fi TTS). — [datasets.txt](https://raw.githubusercontent.com/xiph/rnnoise/main/datasets.txt). [READ] At least one of them is ShareAlike (CC BY-SA 4.0). — [OpenSLR 83](https://www.openslr.org/83/)
  - [READ] A recent community separator trained on MUSDB18-HQ publishes its weights as CC BY-NC 4.0. — [Mini-BS-RoFormer-V2](https://huggingface.co/pejrich/Mini-BS-RoFormer-V2-46.8M)
- [READ] Creative Commons' own (deliberately cautious) guidance: licences bind only where copyright permission is needed; if NC material is used, every stage "from copying during training to sharing the trained model" must not be for commercial gain; models based on SA material shared publicly would need the same licence. — [creativecommons.org](https://creativecommons.org/using-cc-licensed-works-for-ai-training-2/)

### Inferences
- [INFERENCE] AGPL-3.0 lets anyone sell copies. Weights made from NC data cannot honestly be placed under it on Creative Commons' reading, whatever other projects do. The clean set is: Slakh2100, AAM, StemGMD, E-GMD, VocalSet, FSD50K (CC0 and CC-BY clips), Hi-Fi TTS, plus the owner's own or bought recordings with a written permission to train.
- [INFERENCE] The voice class can be widened with speech (Hi-Fi TTS, 292 h) and VocalSet through random pitch, EQ, doubling and reverb, but no test of "speech instead of singing" was found. It is the first thing a pilot must measure on real songs.
- [INFERENCE] MUSDB18-HQ can still serve as an *exam* (its terms allow educational use; nothing of it enters the weights), as long as it never touches training or model selection. A cautious reading would ask first.
- [INFERENCE] Attribution duty for CC BY data: one page in the plug-in's documentation listing sets, authors, licences and changes.

### Gaps
- No open singing set above about 10 h with a clean licence was found. EnsembleSet, CadenzaWoodwind, CocoChorales, GuitarSet, Dagstuhl ChoirSet and JamendoMaxCaps were not checked.
- No court or licence body text was found that settles whether weights are a derivative of the data.

---

## 6. Training fast on one 6 GB Turing-class card

### Takeaway
Nobody publishes quality against hours for small separation networks. What is documented: the choice of loss is worth 1.5 dB at zero cost; about 10 % of the "infinite" random mixes is enough; fp16 gave 1.5-5.5x on V100 cards, which like Turing have fp16 tensor cores. The work per second of audio can also be cut 2-4 times with fewer bins and longer hops (arithmetic, not a published figure). New optimisers promise 20-35 % less time, but the latest round of the AlgoPerf wall-clock contest (Oct 2026, self-tuning) still puts Schedule-Free AdamW first. **Distillation, the obvious idea, failed in the only causal-separation study found.**

### Cited Findings

Reported training costs (the nearest things to a yardstick):

| Network | Hardware | Cost reported | Source |
|---|---|---|---|
| Open-Unmix UMXHQ, one target | **RTX 2080** | ~80 s per epoch, at most 1000 epochs, patience 140 | [READ] [training.md](https://raw.githubusercontent.com/sigsep/open-unmix-pytorch/master/docs/training.md) |
| DSP separator, 131-444 K | one T4 (Turing) | batch 6 x 5.8 s, 8.8 GB, mixed precision, AdamW 1e-4; hours not stated | [READ] [2609.12201](https://arxiv.org/html/2609.12201v1) |
| RT-STT, 383 K | 4 x RTX 3090 | batch 8 each; hours not stated | [READ] [2511.13146](https://arxiv.org/html/2511.13146v1) |
| Causal Conv-TasNet F12, 6 M | one GPU | best epoch 75; hours not stated | [READ] [GitHub](https://github.com/yunqiyunqili/realtime-vocal-separation) |
| TFC-TDF v3, 70 M | one 24 GB GPU | 470,000 steps, batch 4 x 6 s | [READ] [2402.18407](https://arxiv.org/html/2402.18407v1) |
| Moises-Light, 5 M x 4 | 2 x H100 80 GB | "approximately 5 days" | [READ] [2510.06785](https://arxiv.org/html/2510.06785v1) |
| Spleeter | one GPU | about a week | [SNIPPET] [JOSS paper](https://www.theoj.org/joss-papers/joss.02154/10.21105.joss.02154.pdf) |
| UL-UNAS final, 169 K, speech | n/a | 250,000 steps, batch 32 | [READ] [2503.00340](https://arxiv.org/html/2503.00340v1) |

Loss:
- [READ] Nineteen losses, same Open-Unmix network, mean SDR: SI-SDR on spectra **5.61**, adversarial 5.58, L2 on spectra **5.53**, log-L1 on spectra 5.53, phase-sensitive 5.44, SI-SDR in time 5.35, L1 on spectra 4.92, multi-resolution 4.80, L1 in time 3.99, L2 in time 3.70, losses on the mask **3.56-3.66**. Best by listeners: L2 and log-L1 on spectra. "Do not recommend using mask-based losses." — [Guso et al., ICASSP 2022](https://ar5iv.labs.arxiv.org/html/2202.07968)
- [READ] For waveform networks the picture differs: SI-SNR and SD-SDR did worse than L1 and converged more slowly. — [HS-TasNet](https://arxiv.org/html/2402.17701v1)
- [READ] Moises-Light ablation (average SDR, base 8.77): multi-resolution loss added to L1 9.12; augmentation 9.26; better split modules 9.25; 9 s instead of 6 s segments +0.24; all together 9.96. — [2510.06785](https://arxiv.org/html/2510.06785v1)

Data:
- [READ] Random mixing against original songs only: **+2.1 dB**. A fixed pool with 10 % of the possible random mixes (188,000 chunks of 6 s, about 310 h) scores 8.2 dB, "almost no decrease"; endless mixes give about 8.3 (derived: 6.2 for originals plus 2.1); with half the songs, 3 % (about 90 h) equals 100 %. Mixing at the level of whole songs instead of chunks collapses (0.72 against 6.05 dB on 2.7 h). The gain comes "from the diversity of songs". — [Why does MSS benefit from cacophony?](https://arxiv.org/html/2402.18407v1)
- [READ] Follow-up (Jan 2026): several segments per target plus a random parametric EQ make 100 songs competitive with a model given 1,750 extra songs; code public. — [MERL TR2026-012](https://merl.com/publications/TR2026-012)
- [SNIPPET] Speech enhancement tends to saturate beyond **157 hours** of training data. [READ] The best 100 h picked by quality beat the full 2,500 h on some no-reference metrics; more noise hours (50 to 200) showed no clear trend. — [Less is More, 2025](https://arxiv.org/html/2506.23859)
- [READ] Training through an effects chain gave no measurable gain (+0.03 dB, better on 28 of 50 tracks). — [realtime-vocal-separation](https://github.com/yunqiyunqili/realtime-vocal-separation)
- [SNIPPET] Default PyTorch loaders can leave the card idle up to 76 % of the time. — [MinatoLoader](https://arxiv.org/html/2509.10712v2)
- [SNIPPET] Room responses can be made on the fly: FRA-RIR is much faster than image-source tools on a CPU; gpuRIR is about 100 times faster than CPU libraries. — [FRA-RIR](https://arxiv.org/pdf/2208.04101.pdf), [gpuRIR](https://arxiv.org/pdf/1810.11359)

Optimisers and schedule:
- [READ] Muon: small convolutional network (CIFAR-10, 94 %) from 3.3 to 2.6 A100-seconds; NanoGPT 1.35x faster. Convolution kernels are flattened to matrices; first and last layers, biases and gains stay on AdamW. — [Keller Jordan](https://kellerjordan.github.io/posts/muon/)
- [READ] SOAP: over 40 % fewer iterations and over 35 % less time than AdamW, large-batch regime. — [arXiv 2409.11321](https://arxiv.org/abs/2409.11321)
- [READ] AlgoPerf, **Oct 2026**, 13 entries, self-tuning, wall-clock to target: **Schedule-Free AdamW first**; matrix-preconditioned methods are sample-efficient but need more engineering to win in time; learning rate and momentum remain very sensitive. — [arXiv 2610.13036](https://arxiv.org/abs/2610.13036)
- [SNIPPET] First AlgoPerf round: Distributed Shampoo 28 % faster than the baseline, Schedule-Free AdamW 8 %. — [ICLR 2025](https://proceedings.iclr.cc/paper_files/paper/2025/hash/6bdde0373d53d4a501249547084bed43-Abstract-Conference.html)
- [READ] For separation the only report is a model card: Muon on the transformer layers "for faster convergence", no comparison. — [Mini-BS-RoFormer-V2](https://huggingface.co/pejrich/Mini-BS-RoFormer-V2-46.8M). [READ] The main training framework supports Muon, Prodigy and 8-bit AdamW, and advises to **start with AdamW**. — [MSST, July 2026](https://arxiv.org/html/2607.23395v1)
- [SNIPPET] Moving average of the weights: 6.63 to 6.83 dB in Hybrid Demucs. — [arXiv 2111.03600](https://arxiv.org/pdf/2111.03600). [SNIPPET] For diffusion speech enhancement short or no averaging was better. — [arXiv 2505.05216](https://arxiv.org/abs/2505.05216v3)
- [READ] FastEnhancer recipe: 2 s segments, batch 64, AdamP 2e-3, cosine schedule with 500 warm-up steps; batch norm (fused at run time) instead of layer norm. — [2509.21867](https://arxiv.org/html/2509.21867v1)

Distillation:
- [SNIPPET] The only study found on a causal music separator: distillation "does not improve the performance of causal music source separation beyond the purely causal baseline". — [Ferrante, Univ. of Miami, 2025](https://scholarship.miami.edu/esploro/outputs/other/Brandon-M-Ferrante--Improving-Real-time/991032663035102976) (72-page thesis, figures not read)

Precision and hardware:
- [READ] Mixed precision was 1.5-5.5x faster than fp32 on V100 cards; fp16 needs gradient scaling; keep sensitive parts out of it. — [PyTorch blog](https://pytorch.org/blog/what-every-user-should-know-about-mixed-precision-training-in-pytorch/)
- [SNIPPET] TF32 exists only from Ampere on; RTX 20 cards use fp16 with a loss scaler. — [NVIDIA](https://developer.nvidia.com/blog/accelerating-ai-training-with-tf32-tensor-cores/)

Predicting the end from the start:
- [READ] UL-UNAS ranked more than 1,200 candidate networks after only **20 epochs** on a data subset, and the winner, trained in full, matched or beat the state of the art at 34 M MAC/s. — [2503.00340](https://arxiv.org/html/2503.00340v1)
- [SNIPPET] Learning-curve extrapolation (LC-PFN) gave 2-6x speed-ups by stopping bad runs, on 45 datasets; no audio among them. — [NeurIPS 2023](https://arxiv.org/abs/2310.20447v1)
- [READ] The exam itself is noisy: on 50 songs the 95 % interval of a 4.70 dB result is 4.21-5.09. — [2609.12201](https://arxiv.org/html/2609.12201v1)

### Inferences
- [INFERENCE] Yardstick: Open-Unmix at 80 s x 1000 epochs = at most 22 h per target on an RTX 2080. An RTX 2060 is slower. A 130 K network with 192 bins has far less work per second of audio than that LSTM of several million weights, so a run of a few hours is plausible, but **no source proves it**; a timed pilot must.
- [INFERENCE] What shortens the training most, in order:
  1. **Right loss from the first step**: L2, log-L1 or SI-SDR on the *source spectra*, never on the mask and never plain L1 in time for a mask network. Up to 1.5 dB for free; no optimiser gives that. (Magnitude compression is usual in speech enhancement; its effect was not checked in these notes: one A/B.)
  2. **Less work per second of audio**: 192-384 bins of 513, hop 512 instead of 128 (4 times fewer frames), three outputs, fp16.
  3. **Data on the card**: 1 h of mono int16 at 44.1 kHz is 318 MB; 3-4 h per block fit beside a small network on 6 GB and can be swapped from system memory (20 h = 6.4 GB). Cutting, gains, EQ, mixing and STFT are batched on the card. No loader processes, which matters most on Windows.
  4. **Stop bad variants early**: rank after about 5 % of the planned steps, per-song paired differences, two seeds for the finalists.
- [INFERENCE] Worth one A/B each in the pilot, not to be assumed: Muon for hidden matrices and convolutions; averaging of weights (0.2 dB, nearly free). Not worth time first: distillation, effects-chain augmentation, a streaming-specific loss (at most 0.1 dB).
- [INFERENCE] **Original loss for this use.** The send is heard only after a reverberator, so compare band energies smoothed over time like a tail does (one-pole decays of about 50, 200 and 800 ms on 24-32 bands), with a heavier price on *leakage* (energy of the wrong class) than on missing energy. This removes phase from the problem, tolerates flutter that the tail hides, and should let a band-gain network of a few tens of thousands of weights suffice. Nothing published was found that trains a separator through a reverberator this way.
- [INFERENCE] Band-gain variant: 32 gains x 3 classes at 94 frames per second (hop 512, 48 kHz) needs an RNNoise-sized network, 0.04 GMAC/s, 30-45 times lighter than the 130 K separator. Ceiling unknown: compute it with ideal gains first.

### Gaps
- No quality-against-hours curve for any small separation network; no rank-correlation figure for early against final results in audio; no Muon / SOAP comparison on audio separation; no training time on an RTX 2060.
- Curriculum learning for separation: only proposed as future work in the cacophony paper, no evidence.

---

## 7. Known mistakes that ruin such trainings, and checks of a few minutes

### Takeaway
Most failures reported are visible before the long run: wrong or leaking stems, streaming code that differs from training code, recurrent state that drifts, latency counted without the window, and an exam too small or contaminated. Each has a check that takes minutes.

### Cited Findings
- [READ] **Dirty stems**: the same Open-Unmix falls from 4.43 dB on clean stems to 3.01 with label errors and 3.60 with bleeding. — [Sound Demixing Challenge 2023](https://arxiv.org/html/2308.06979v4). [SNIPPET] "The convergence behavior of our models was dramatically affected by label errors." — [same](https://arxiv.org/abs/2308.06979v4)
- [READ] **State that grows**: an LSTM cell reached 962 after 120 s of streaming; a GRU state stays within -1 to 1. — [2609.12201](https://arxiv.org/html/2609.12201v1)
- [READ] **Short training segments**: onsets cut after 3-4 s of silence, cured by long segments. — [DPDFNet](https://arxiv.org/html/2512.16420v2)
- [READ] **Not really streamable**: LiSenNet as published needs whole-input normalisation and Griffin-Lim; made streamable its PESQ falls from 3.08 to 2.98. — [FastEnhancer](https://arxiv.org/html/2509.21867v1)
- [READ] **Latency counted without the window**: "6.2 ms" for a network with a 32 ms window. — [2603.29326](https://arxiv.org/html/2603.29326v1)
- [READ] **Frame-rate buzz** at 44,100 / hop. — [realtime-vocal-separation](https://github.com/yunqiyunqili/realtime-vocal-separation)
- [READ] **Metrics that do not compare**: plain-ratio and BSSEval-v4 cSDR differ by -1.33 to +1.21 dB per stem for the same network; a reproduction of RT-STT gave 4.93 instead of 5.17 dB. — [2609.12201](https://arxiv.org/html/2609.12201v1)
- [READ] **SDR is not preference**: the challenge winner by SDR (9.97 dB) came third with listeners; the third by SDR came first. — [SDX 2023](https://arxiv.org/html/2308.06979v4)
- [READ] **8 bits are not free**: RT-STT lost quality in INT8 and no time was gained over fp16 on a GPU (1.06 against 1.01 ms). — [RT-STT](https://arxiv.org/html/2511.13146v1). [READ] With ranges recomputed at each frame FastEnhancer lost only 0.006 PESQ. — [faster-enhancer.c](https://arxiv.org/abs/2607.25350)
- [READ] General drill: fixed seed, loss at the first step equal to the expected value, a baseline with zeroed input, overfit one tiny batch, look at the data just before the network, use gradients to prove which inputs an output depends on. — [Karpathy](https://karpathy.github.io/2019/04/25/recipe/)
- [SNIPPET] fp16 overflows above 65,504; unscale the gradients before clipping them. — [PyTorch AMP notes](https://docs.pytorch.org/docs/main/notes/amp_examples.html)
- [READ] On loss spikes: lower learning rate and clipping; on memory limits: shorten the segment first, then the batch. — [MSST](https://arxiv.org/html/2607.23395v1)

### Inferences
- [INFERENCE] Check list, in the order that saves most time. None needs a long run:

| # | Check | Time | Catches |
|---|---|---|---|
| 1 | Ideal masks (per bin, per band; 512 / 1024 / 2048 windows) on 10 real songs, then through the reverb: is the best possible result good enough? | minutes, CPU | a target or band layout that can never work |
| 2 | Median-filter and two-envelope baselines on the same songs and score | minutes | a network that only equals free signal processing |
| 3 | Parts must sum to the input; silence in gives silence out; equal sends give the plain reverb exactly | seconds | regressions |
| 4 | Listen to 20 random training examples as the network receives them, and to each stem alone | 10 min | dirty stems, wrong rate, clipped or silent stems |
| 5 | Silent-stem share per class (a stem that is often silent breaks SI-SDR and rewards the empty answer) | seconds | collapse to silence |
| 6 | Loss at step 0, zeroed input baseline, overfit 4 examples until the loss is near zero | 2-3 min | wiring and scale errors |
| 7 | Gradient test: does frame t depend on any input after t + look-ahead? | seconds | hidden future, false causality |
| 8 | Block-by-block output against whole-file output, 120 s, plus 10 s of silence and then an onset | 1 min | state drift, streaming differences |
| 9 | fp16 against fp32 on one batch; epsilon of at least 1e-6 (1e-8 becomes zero in fp16); STFT and loss outside autocast | 1 min | NaN after hours |
| 10 | Steps per second and card use with real data | 1 min | loader starvation |
| 11 | Songs and singers disjoint between training, validation and exam; no MedleyDB in training if MUSDB is the exam (46 shared tracks) | seconds | inflated scores |
| 12 | Exam on real songs from day one, never only on rendered music | ready before training | the 6.2-to-0.3 dB trap |
| 13 | Time the C++ kernel with random weights at the pace of an audio callback before training | minutes | an architecture too slow for the plug-in |

- [INFERENCE] Reading a pilot: differences under about 0.5 dB between two averages over 50 songs mean nothing; compare song by song (paired) and count wins.
- [INFERENCE] The decisive exam for this project is not SDR but leakage in the send in dB per class, followed by a blind comparison of the final mix with and without the network.

### Gaps
- No source gives the frequency of these failures; the order above is judgement.

---

## Source list by reliability for this topic
- Strongest (read in full): Wierstorf 2017, Coleman 2018, Sechet 2026, Band-SCNet 2025, Unoki 2013.
- Read through the extraction tool, tables plausible and mutually consistent: DSP separator 2026, RT-STT, HS-TasNet, FastEnhancer, Guso 2022, DeepFilterNet2, SDX 2023, dataset pages.
- To re-read before deciding: cacophony paper (numbers partly garbled in the web version), Slakh table (signs garbled), Ferrante thesis (conclusion only from a snippet; its web page has no abstract).
