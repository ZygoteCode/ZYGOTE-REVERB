# What listeners hear in a late reverb tail, and prior art on making a tail more even than noise

Research date: 2026-12-26. Study only: nothing was run, rendered or measured for these notes.

How to read the tags:
- **[READ]**: I read the paper, page, abstract or claims. "[READ, abstract]" means only the abstract.
- **[SNIPPET]**: seen only in a search result. Treat it as a lead, not a fact.
- **[INFERENCE]**: my own reasoning or arithmetic. The formula is given so it can be checked.
- Web pages passed through an extraction tool that paraphrases.
- Abstracts linked by DOI and marked (PubMed) were retrieved from PubMed.

Two kinds of unevenness are kept apart throughout, because the evidence for them is different:
- **Fast fluctuation** (about 15 to 300 Hz): heard as roughness or grain. The velvet-noise studies are about this.
- **Slow lumps** (below about 8 Hz): heard as wavering, swelling or a note that sticks out. The energy-law regulator acts only on this.

---

## 1. Is a signal that fluctuates less than Gaussian noise heard as smoother, or as better?

### Takeaway
"Smoother" is supported for fast fluctuation, by a small margin: two listening tests rate velvet noise slightly smoother than Gaussian noise. A third one uses decaying noise like a tail, but compares noises whose samples are split over 36 loudspeakers: velvet noise suffers less from the split, and does not score above plain one-channel Gaussian noise, which is the top of its scale (corrected on review). I found no test of slow lumps. "Better" is not supported by any test I found, and a standard text says the opposite: a tail needs some energy fluctuation to sound natural.

### Cited Findings

**Evidence for "smoother than Gaussian noise"**
- Välimäki, Lehtonen and Takanen 2013: listeners compared sparse noises with a Gaussian white noise reference. Velvet noise was smoother than the reference at 2000 pulses/s, and at 4000 pulses/s three other variants were also smoother. [READ, abstract] — [index page](https://manuscript.isc.ac/inventory/49/502.htm), DOI 10.1109/TASL.2013.2255281
- Järveläinen and Karjalainen 2007: velvet noise low-passed at 1.5 kHz sounded smoother than Gaussian noise even at 600 pulses/s, the lowest density they tested. [READ, as reported by a 2017 review] — [Välimäki et al. 2017](https://www.mdpi.com/2076-3417/7/5/483/htm)
- Välimäki and Prawda 2021 sum up both studies more cautiously: velvet noise is slightly less rough than Gaussian noise from 2000 pulses/s upward, at 44.1 kHz. [READ] — [paper](https://acris.aalto.fi/ws/portalfiles/portal/94807831/Late_Reverberation_Synthesis_Using_Interleaved_Velvet_Noise_Sequences.pdf)
- Meyer-Kahlen, Schlecht and Lokki 2021 is the most relevant test, because its noises decay like a tail (T60 = 2 s). Nine experienced listeners, 36 loudspeakers in an anechoic room, scale 0 = very rough, 100 = as smooth as one-channel Gaussian noise. [READ] — [paper](https://acris.aalto.fi/ws/portalfiles/portal/81259748/Perceptual_roughness_of_spatially_assigned_sparse_noise_for_rendering_reverberation.pdf)
  - Samples dealt out evenly to the loudspeakers: Gaussian 48.9 (SD 13.5), dense velvet noise 93.4 (SD 8.6).
  - Samples dealt out at random: Gaussian 36.3 (SD 10.5), dense velvet noise 64.8 (SD 15.9).
  - The authors conclude that both the sample values and the gaps matter, and that noise without random value fluctuation can sound smoother.
- The same paper reports that in pilot listening some processed sequences were smoother than the Gaussian reference, so the authors had to replace that reference to keep room at the top of the scale. [READ] — [paper](https://acris.aalto.fi/ws/portalfiles/portal/81259748/Perceptual_roughness_of_spatially_assigned_sparse_noise_for_rendering_reverberation.pdf)
- Placement matters as much as density: totally random sparse noise still sounds rougher than Gaussian noise at 8000 pulses/s. [READ, citing the 2013 study] — [Meyer-Kahlen et al. 2021](https://acris.aalto.fi/ws/portalfiles/portal/81259748/Perceptual_roughness_of_spatially_assigned_sparse_noise_for_rendering_reverberation.pdf)
- Andrade and Schlecht 2025 minimise a roughness measure (variance over mean of the smoothed envelope) by moving pulses. The result approaches velvet noise but does not beat it: −51.5 dB against −55.2 dB at 1500 pulses/s. Perceptual confirmation was informal only. [READ] — [DAFx25 demo paper](https://dafx25.dii.univpm.it/wp-content/uploads/2025/07/DAFx25_paper_86.pdf)
- Roberts et al. 2023: the density needed for smoothness falls with bandwidth. Medians: 1587 pulses/s broadband, 668 for a 125 Hz low-pass, 290 for the 125 Hz octave band. [READ] — [companion page](https://research.spa.aalto.fi/publications/papers/dafx23-vn-roughness/)
  - The abstract gives averages of 1554, 725 and 401 for the same cases. [SNIPPET] — [record](https://research.aalto.fi/en/publications/how-smooth-do-you-think-i-am-an-analysis-on-the-frequency-depende/)

**Limits on that evidence**
- The roughness of sparse noise is heard with transient input and is inaudible with continuous sounds. [READ] — [Meyer-Kahlen et al. 2021](https://acris.aalto.fi/ws/portalfiles/portal/81259748/Perceptual_roughness_of_spatially_assigned_sparse_noise_for_rendering_reverberation.pdf)
- The extra smoothness is fragile in playback. With 21 listeners on headphones and one-channel velvet noise as the reference, the same loudspeaker signals scored 76.9 through an omnidirectional microphone response and 13.9 through a dummy head. Level differences from the head were the main cause. [READ] — [same paper](https://acris.aalto.fi/ws/portalfiles/portal/81259748/Perceptual_roughness_of_spatially_assigned_sparse_noise_for_rendering_reverberation.pdf)
- They also note that velvet noise is reported to have a different sonic quality from Gaussian noise, so "smoother" may also mean "different in tone". [READ] — [same paper](https://acris.aalto.fi/ws/portalfiles/portal/81259748/Perceptual_roughness_of_spatially_assigned_sparse_noise_for_rendering_reverberation.pdf)
- In a velvet-noise reverb test (12 listeners, ABX), the synthetic tail was told apart from the real one in 86 % of trials, 99 % on drums. The scale measured difference, not preference. [READ] — [Välimäki et al. 2017](https://www.mdpi.com/2076-3417/7/5/483/htm)

**Evidence against "more even is better"**
- J. O. Smith asks for a decay that is smooth but not too smooth, and writes that "some fluctuation in the short-term energy is needed to sound natural". He equates the right amount with that of decaying noise. [READ] — [PASP](https://ccrma.stanford.edu/~jos/pasp/Desired_Qualities_Late_Reverberation.html)
  - His sources are Blesser 2001 and Dattorro 1997. [READ] — [PASP bibliography](https://ccrma.stanford.edu/~jos/pasp/Bibliography.html)
  - No listening data are given for the statement.
- Vickers et al. 2006 built a reverb whose bin magnitudes follow the decay law exactly. A held sine then gave a perfectly smooth envelope, which they call artificially smooth. They warn that a natural reverb should not be too rigid or mechanical. [READ] — [AES 121 paper](https://ccrma.stanford.edu/~larrywu/files/AES_121.pdf)
  - Part of that artificial character came from constant phase increments, not from even level alone.
- Djordjevic et al. 2020 (modified MUSHRA): scattering delay networks were rated about 12 % more natural than FDNs, and the abstract concludes that irregularities improve naturalness. The irregularities there concern room geometry and scattering, not tail level. [SNIPPET] — [AES 20770](https://www.aes.org/e-lib/browse.cfm?elib=20770)
- Traer and McDermott 2016: 271 measured spaces share an exponential decay with frequency-dependent rates. Listeners separated source from room less well when synthetic responses departed from that. [READ, abstract, PubMed] — [DOI](https://doi.org/10.1073/pnas.1612524113)
  - Their synthetic responses were Gaussian noise shaped in sub-bands. After the first moments, real responses are well described by Gaussian statistics. [READ] — [lab page](https://mcdermottlab.mit.edu/Reverb/ReverbFigures.html)

**What the ear keeps of a tail**
- Teret, Pastore and Braasch 2017 used decaying Gaussian noises as rooms and concluded that hearing has no well-developed temporal representation of the diffuse tail. [READ, abstract, PubMed] — [DOI](https://doi.org/10.1121/1.4977748)
- McDermott, Schemitsch and Simoncelli 2013: for noise-like textures of moderate length, listeners keep time-averaged statistics. Telling apart two excerpts of the same texture gets worse as they get longer. [READ, abstract, PubMed] — [DOI](https://doi.org/10.1038/nn.3347)
- Texture identity depends on statistics of the cochlear envelopes, including their sparsity and the correlation between channels. [READ, abstract, PubMed] — [DOI](https://doi.org/10.1016/j.neuron.2011.06.032)

**Terms used by reverb designers**
- Blesser, as reported by Rubak: temporal flutter is heard when the spreading has energy gaps or peaks, or is periodic, or too slow. [READ, secondary] — [Rubak 2004](https://www.akustinenseura.fi/wp-content/uploads/2013/08/o23.pdf)
- The same review: a good artificial tail should be quasi-stationary over short times. Schroeder's all-pass chain failed this, because its late part became coloured. Kohlrausch showed it with 30 ms spectra of the decay-compensated response. [READ] — [Rubak 2004](https://www.akustinenseura.fi/wp-content/uploads/2013/08/o23.pdf)
- Moorer 1979, as reported by Smith: decaying white noise meets the smoothness criteria in time and frequency and sounds quite natural. [READ, secondary] — [PASP](https://ccrma.stanford.edu/~jos/pasp/Desired_Qualities_Late_Reverberation.html)

### Inferences
- [INFERENCE] The velvet-noise result does not transfer to a slow regulator. In an auditory filter of bandwidth B, the share of noise fluctuation power below f_c is 2f_c/B − (f_c/B)². With f_c = 4 Hz that is 20 % at 125 Hz, 6 % at 1 kHz and 2 % at 4 kHz. After regulation, a noise-like tail keeps the same grain and loses only the lumps.
- [INFERENCE] Velvet noise is smoother because of its high channels. At 2000 pulses/s about 4 pulses share one filter response at 4 kHz, but about 50 do at 125 Hz, where the sum is close to Gaussian again. Its evenness is therefore not evidence about slow lumps at low frequency.
- [INFERENCE] If listeners store texture statistics, a single lump in a 2 s tail matters little by itself, but a lower average depth of the lumps could be heard as a different texture.
- [INFERENCE] The claim that some fluctuation is needed comes from expert opinion without data. It is a reason to make the regulation depth adjustable and to test it, not a reason to reject the idea.

### Gaps
- No test found that varies only slow band-level fluctuation in a tail, below or above the level of noise.
- No preference test (as opposed to smoothness or similarity) for tails more even than Gaussian noise.
- The 2013 paper's rating values and the 2007 paper itself were not accessible (HTTP 403 and paywall). The size of the "smoother" effect in mono is unknown to me.
- Nearly all the velvet-noise listening tests come from one research group (Aalto University and its predecessor).
- The text of Moorer 1979 and Blesser 2001 was not read directly.

---

## 2. Low-noise noise: how it is made, how it sounds, what is known

### Takeaway
Low-noise noise is noise with an almost flat envelope. The ear clearly notices the difference: narrow-band maskers of this kind mask about 5 to 10 dB less. The advantage disappears when the noise is wider than an auditory filter, because the ear's own filtering brings the fluctuation back. A regulator must therefore work in bands about as narrow as auditory filters.

### Cited Findings
- Hartmann and Pumplin 1988: low-noise noise has very small fluctuation by three measures (fourth moment of the waveform, fourth moment of the envelope, crest factor). [READ, abstract, PubMed] — [DOI](https://doi.org/10.1121/1.396358)
  - For maskers narrower than the critical band, the tone threshold is about 5 dB lower than in Gaussian noise.
  - For wider maskers there is no difference. The authors conclude that auditory filtering reintroduces the fluctuation.
- Kohlrausch 1996, maskers centred at 1 kHz with fresh noise on each trial: about 5 dB difference at 100 Hz bandwidth, up to 9.5 dB at 10 Hz. It grows from 5 dB for a 500 ms signal to 7.6 dB for a 20 ms signal. [READ, abstract] — [ASA abstract](https://auditory.org/asamtgs/asa96ind/4aPP/4aPP15.html)
- Kohlrausch et al. 1997: in low-noise noise the listener detects the tone through the envelope fluctuation it adds, not through its energy. [SNIPPET] — [record](https://research.tue.nl/en/publications/detection-of-tones-in-low-noise-noise-further-evidence-for-the-ro/)
- How it is made: Pumplin's 1985 method minimises the fourth moment by adjusting phases. It is cited as the generator in later work. [READ, abstract, PubMed] — [Eddins 2001](https://doi.org/10.1121/1.1352083)
- Hilkhuysen and Macherey 2014 state the general rule: lowering the physical fluctuation of a broadband signal need not change what is heard, because auditory filtering can restore it. [READ, abstract, PubMed] — [DOI](https://doi.org/10.1121/1.4890642)
  - Their pulse-spreading harmonic complexes are designed to stay even after auditory filtering.
  - In a modulation-detection test at 8 to 128 Hz they gave the lowest thresholds of all broadband carriers, below random noise and low-noise noise.
- Low-fluctuation maskers harm speech less. Stone et al. 2011 (vocoded speech, target 7 dB below the background): intelligibility was very poor in ordinary steady noise and close to ceiling once its random fluctuation was removed. [READ, abstract, PubMed] — [DOI](https://doi.org/10.1121/1.3641371)
- Stone et al. 2012 confirmed it without vocoding (28 channels, target at −5 or −10 dB). Intelligibility fell as masker fluctuation rose, comparing sinusoids, low-noise noise and Gaussian noise. [READ, abstract, PubMed] — [DOI](https://doi.org/10.1121/1.4725766)
- Mesnildrey et al. 2016: 12 listeners understood sentences in noise better with a low-fluctuation vocoder carrier than with a noise carrier. [READ, abstract, PubMed] — [DOI](https://doi.org/10.1121/1.4941451)

### Inferences
- [INFERENCE] The audible gain of evenness is set at the output of the ear's filters. One broadband gain is nearly useless, and third-octave or ERB-spaced bands are the natural choice.
- [INFERENCE] A side benefit may be easier to prove than "smoother": a more even tail should mask the dry voice less at the same reverb level. The cited work used noise maskers, not reverb, and speech at negative ratios, so this is a hypothesis with a clear test (speech reception threshold with a regulated and a plain tail).
- [INFERENCE] Two evenly regulated signals do not add up to an even one. If left and right each have exactly the target energy in a band but are independent, the energy of their sum still varies by 1/√(2BT) (relative standard deviation), against 1/√(BT) for plain noise. On loudspeakers, where each ear hears both channels, separate regulation removes only half of the fluctuation power. On headphones it removes all of it.

### Gaps
- No abstract describes how low-noise noise sounds in words (steadier, more tonal). I found no rating study.
- The numerical fourth moment reached by low-noise noise was not verified. The 1988 paper is a scan that I could not read. For Gaussian noise the value is 3 by definition.
- No use of low-noise noise in a reverberator was found.

---

## 3. Thresholds: level fluctuation, colouration and repetition

### Takeaway
At the rates of slow lumps, hearing detects about 1 dB peak-to-trough on a steady broadband noise (a value I saw only in a search snippet). Computed band by band, the natural lumps of a noise tail are well above that limit in the lows and only just above it in the highs. For repetition, the limits I could find or derive are 0.06 to 0.1 of the main autocorrelation peak at short lags, and roughly 0.2 to 0.25 at 75 to 315 ms. Random peaks in a broadband noise tail are far below both.

### Cited Findings

**Level fluctuation and amplitude modulation**
- Viemeister 1979: modulation thresholds on wideband noise are low-pass in modulation rate, are independent of level except at very low levels, and improve with longer duration, mostly at low rates. [READ, abstract, PubMed] — [DOI](https://doi.org/10.1121/1.383531)
- Value on broadband noise: about −25 dB (20 log m), constant from 2 to 10 Hz, rising by about 3 dB at 50 Hz and then about 4 dB per octave. [SNIPPET] — from a review in the results, either [PMC2981107](https://pmc.ncbi.nlm.nih.gov/articles/PMC2981107) (would not load) or [PMC3135146](https://pmc.ncbi.nlm.nih.gov/articles/PMC3135146) (not opened)
- Dau et al. 1997: the low-pass shape comes from the carrier's own random fluctuation masking the modulation, not from a sluggish ear. Their model uses modulation filters 5 Hz wide below 10 Hz and constant Q = 2 above. [READ, abstract, PubMed] — [DOI](https://doi.org/10.1121/1.420344)
- Dau, Verhey and Kohlrausch 1999 (carriers of 1 to 6000 Hz bandwidth, and 50 Hz bands at 5 kHz with Gaussian, multiplied and low-noise noise): the carrier's envelope power inside the matching modulation filter predicts the threshold well. [READ, abstract, PubMed] — [DOI](https://doi.org/10.1121/1.428103)
- Strickland and Viemeister 1997: sensitivity improves with noise bandwidth and does not differ between low and high frequency regions. [READ, abstract, PubMed] — [DOI](https://doi.org/10.1121/1.419617)
- Ewert and Dau 2004: on broadband noise, a change in modulation depth must be a fixed fraction when the depth is above −8 dB, and a fixed step below that. [READ, abstract, PubMed] — [DOI](https://doi.org/10.1121/1.1737399)
- Fluctuation strength is largest near 4 Hz. Its unit is a 60 dB, 1 kHz tone fully modulated at 4 Hz. [SNIPPET, the page returned 404 when opened] — [Salford page](https://acoustics.salford.ac.uk/?p=716)
- Roughness, by contrast, belongs to modulation between 15 and 300 Hz. [READ, citing Zwicker and Fastl] — [DAFx25 paper](https://dafx25.dii.univpm.it/wp-content/uploads/2025/07/DAFx25_paper_86.pdf)

**Colouration at short lags (below about 25 ms)**
- Atal, Schroeder and Kuttruff 1962, white noise plus one delayed copy: colouration is heard when the short-time spectrum varies by more than 1.1 dB, or when a side peak of the weighted autocorrelation exceeds 0.063 of the main peak. Their criteria fit poorly below about 10 ms. [READ, secondary] — [Rubak 2004](https://www.akustinenseura.fi/wp-content/uploads/2013/08/o23.pdf)
- Kuttruff's temporal diffusion index is the inverse of the same ratio, with a different window. [READ, secondary] — [Rubak 2004](https://www.akustinenseura.fi/wp-content/uploads/2013/08/o23.pdf)
- Salomons 1995, after auditory filtering: 0.072 ± 0.014 (uncorrelated noise) and 0.098 ± 0.011 (correlated noise), or 1.3 ± 0.3 dB and 1.7 ± 0.3 dB of spectral ripple. Valid up to about 20 ms. [READ, secondary] — [Rubak 2004](https://www.akustinenseura.fi/wp-content/uploads/2013/08/o23.pdf)
- Olive and Toole 1989, one reflection, anechoic: about −22 dB near 5 ms for pulses and pink noise. At 20 ms, from about −25 dB for castanets to −10 dB for orchestral music. [READ, secondary] — [Rubak 2004](https://www.akustinenseura.fi/wp-content/uploads/2013/08/o23.pdf)
- Buchholz 2011 (320 ms noise bursts): sensitivity falls with longer delay and narrower band, and low frequencies count more. [READ, abstract, PubMed] — [DOI](https://doi.org/10.1016/j.heares.2011.01.002)
- Yost 1996: the pitch strength of iterated rippled noise grows exponentially with the height of the first autocorrelation peak. The abstract gives no threshold. [READ, abstract, PubMed] — [DOI](https://doi.org/10.1121/1.416973)

**Repetition at longer lags**
- Guttman and Julesz 1963: repeated noise is heard without effort as motorboating at periods of 50 to 250 ms and as whooshing from 250 ms to 1 s. [READ, reported by Warren et al. 2001, PubMed] — [DOI](https://doi.org/10.3758/bf03200511)
- Warren et al. 2001: with cueing, listeners recognise repeats after 10 s or more. The 6 kHz band is the hardest. [READ, abstract, PubMed] — [DOI](https://doi.org/10.3758/bf03200511)
- Agus, Thorpe and Pressnitzer 2010 (noises up to 4 s): repeated exposure to one noise makes its repeats suddenly easy to hear, and the memory lasts weeks. [READ, abstract, PubMed] — [DOI](https://doi.org/10.1016/j.neuron.2010.04.014)
- Agus and Pressnitzer 2013: listeners recognise a learned noise even when it is not repeated. [READ, abstract, PubMed] — [DOI](https://doi.org/10.1121/1.4807641)
- Agus and Pressnitzer 2021: repeats are easier to hear in sparse, strongly modulated sounds than in dense noise-like ones. [READ, abstract, PubMed] — [DOI](https://doi.org/10.1121/10.0005935)
- Rajendran et al. 2016: frozen segments of 200 to 500 ms repeated every 500 ms inside other noise are detected best when the repeats are regular (17 listeners analysed). [READ] — [paper](https://www.frontiersin.org/articles/10.3389/fnins.2016.00009/full)
- Välimäki and Prawda 2021, MUSHRA with 21 listeners analysed, 4 s of steady noise made of M interleaved loops. Smoothness scores: 34.7 for M = 2, 61.5 for M = 3, 82.0 for M = 4, 88.1 for M = 5. [READ] — [paper](https://acris.aalto.fi/ws/portalfiles/portal/94807831/Late_Reverberation_Synthesis_Using_Interleaved_Velvet_Noise_Sequences.pdf)
  - Low-scoring sounds were described as engine-like, buzzy or flutter-like.
  - The authors found repeats easy to hear when any loop is shorter than about 110 ms.
  - Making the noise vary with time removes the flutter but causes warbling on steady sounds.

### Inferences

**Computed fluctuation of a noise tail in one auditory band** [INFERENCE]. Standard deviation of level ≈ 4.34/√(B·T) dB, with B = 24.7(4.37 f/1000 + 1) Hz.

| Band centre | B (Hz) | Averaged over 125 ms | Averaged over 250 ms | Equivalent modulation depth near 4 Hz |
|---|---|---|---|---|
| 125 Hz | 38 | 2.0 dB | 1.4 dB | −9 dB |
| 250 Hz | 52 | 1.7 dB | 1.2 dB | −10 dB |
| 500 Hz | 79 | 1.4 dB | 1.0 dB | −12 dB |
| 1 kHz | 133 | 1.1 dB | 0.8 dB | −14 dB |
| 2 kHz | 241 | 0.8 dB | 0.6 dB | −17 dB |
| 4 kHz | 456 | 0.6 dB | 0.4 dB | −20 dB |
| 8 kHz | 888 | 0.4 dB | 0.3 dB | −22 dB |

- The last column is √(5/B) in dB: the noise's own envelope power inside a 5 Hz modulation filter, expressed as a sine modulation. It assumes the Dau model and is not a measured threshold.
- [INFERENCE] A depth of −25 dB is m = 0.056, or about 1 dB peak-to-trough. Taken one band at a time, the lumps of noise exceed that limit by 11 to 16 dB up to 1 kHz and by only 3 to 5 dB from 4 kHz up. Removing them should be audible first in the lows and low mids.
- [INFERENCE] The comparison is generous. The −25 dB figure is for a listener who uses all bands and long, steady noise. A decaying tail gives one second or so, so real sensitivity is lower.
- [INFERENCE] The same limit applies to the regulator's own errors: gain movement above about ±0.5 dB at a few hertz on an otherwise steady partial can be heard as tremolo.

**Repetition at noise level** [INFERENCE]
- In the loop test each loop carries 1/M of the energy, so the autocorrelation peak at its period is 1/M. The scores then read: 0.50 → 35, 0.33 → 62, 0.25 → 82, 0.20 → 88. Loop periods were about 75 to 315 ms. Loop length and M changed together, so this is only a rough limit.
- A side peak of 0.063 corresponds to one reflection about 24 dB down.
- Random side peaks of a noise tail have a standard deviation of about 1/√(2BT). For 1 s of tail: 0.006 full band (15 kHz), 0.027 in the 1 kHz octave, 0.075 in the 125 Hz octave.
- So small differences between products in full-band autocorrelation, near the level of noise, are far below every limit listed here. In the lowest octaves the random peaks are near the colouration limit, but that limit was measured with broadband noise.

### Gaps
- No threshold found for a weak repeat at 100 ms to 1 s inside otherwise fresh noise (a single delayed copy at −10, −20, −30 dB).
- Numerical thresholds in Viemeister 1979 and Dau et al. 1997 and 1999 are in figures I could not see.
- No fluctuation-strength value for unmodulated narrow-band noise was verified. The relevant Fastl chapters were not accessible.
- The papers of Atal et al., Bilsen, Salomons, and Olive and Toole were read only through Rubak's review.

---

## 4. Unequal support of held notes ("notes that stick out")

### Takeaway
This is where the idea has the most to gain. In any room or noise-like reverb, the level of a held pure tone varies from pitch to pitch with a standard deviation of about 5.6 dB, and its decay wavers. The effect was described as audible in 1961 and again in 2006, and mixing practice treats it with equalisers. I found no controlled listening test.

### Cited Findings
- Schroeder's 1954 theory gives a standard deviation of 5.57 dB for the level of a room's response across frequency, with peaks on average 4/T Hz apart. [READ, secondary] — [akuTEK](https://www.akutek.info/articles_files/stochastics_2.htm)
- Measured on 14 responses in 8 rooms (50 to 19,000 m³, T = 0.3 to 2.0 s, 50 Hz to 4 kHz): 5.1 to 5.6 dB, nearly independent of reverberation time. [READ] — [akuTEK](https://www.akutek.info/articles_files/stochastics_2.htm)
  - The abstract of Schroeder's 1987 paper gives a mean spacing of 7/T instead of 4/T. I did not resolve the conflict. [SNIPPET] — [AES 5208](https://aes.org/publications/elibrary-page/?id=5208)
- Schroeder and Logan 1961: the ear does not notice these irregularities with non-steady sound. They can be heard with a slowly gliding sine wave and one ear. [READ] — [paper](https://hajim.rochester.edu/ece/sites/zduan/teaching/ece472/reading/Schroeder_1961.pdf)
- The same paper presents a flat response to sine waves as the one respect in which an artificial reverberator is superior to a room. "More even than a room" has been a stated design goal since then. [READ] — [paper](https://hajim.rochester.edu/ece/sites/zduan/teaching/ece472/reading/Schroeder_1961.pdf)
- Vickers et al. 2006 make the same point about time. Reverb smooths transients and complex sounds but makes sine-like sounds less smooth. [READ] — [paper](https://ccrma.stanford.edu/~larrywu/files/AES_121.pdf)
  - A tone burst through ideal decaying white noise showed strong amplitude fluctuation, which they compare to Morse code.
  - The fluctuation seemed to grow with decay time, and it was too slow to count as roughness.
  - Good algorithms and real rooms still show some flutter, beating and unevenness despite high echo and mode density.
- Reverb adds strong amplitude variation to notes with vibrato, through interference, and makes relatively little difference to steady notes. The page describes vibrato as making a note more alive, and does not call the result a fault. [READ] — [UNSW](https://newt.phys.unsw.edu.au/jw/violinarticulation.html)
- Berkley 1980: the variance of the room's frequency response, on a dB scale, correlated well with perceived colouration. [READ, secondary] — [Rubak 2004](https://www.akustinenseura.fi/wp-content/uploads/2013/08/o23.pdf)

**Practice**
- Sound On Sound advises high-pass and low-pass filters on the reverb, narrow cuts where the reverb brings out resonances, de-essing, and dynamic EQ or send automation for sibilance. It adds that other tactics often work better than narrow cuts. [READ] — [SOS](https://www.soundonsound.com/techniques/how-optimise-your-reverb-treatments)
- Eventide Temperance (a reverb built from many tuned resonators) sells control over single notes in the tail, to bring them out or hold them back. A reviewer calls its neutral setting smooth and natural. [READ] — [SOS review](https://www.soundonsound.com/reviews/eventide-temperance-pro)
- Zynaptiq Adaptiverb re-creates the steady part of the input with a bank of oscillators and claims to have no resonant frequencies of its own. This is a vendor claim. [SNIPPET] — [Zynaptiq](https://www.zynaptiq.com/adaptiverb/adaptiverb-in-depth)

### Inferences
- [INFERENCE] The leverage is much larger for tones than for noise. The reverberant response to a steady partial is only about 2.2/T60 Hz wide (1.1 Hz for 2 s), so nearly all its fluctuation is slow enough to regulate. In a noise-like tail only 2 to 20 % is (section 1).
- [INFERENCE] The power of a single tone follows an exponential distribution. It is more than 10 dB below the average for 9.5 % of pitches and more than 5 dB above it for 4 %. A gain limited to ±6 dB would bring about three pitches in four exactly to the law. Deep nulls should not be filled completely, because the boosted residue is mostly other sound.
- [INFERENCE] A note with n equal, independent partials varies less in total, by about 4.34/√n dB, but each resolved low partial still varies by 5.6 dB on its own. Expect the effect on flutes, sine-like synths, sung vowels and bass, not on dense mixes.
- [INFERENCE] Several partials in one band share one gain. Correcting one partial then modulates its neighbour, and the ±0.5 dB limit in section 3 applies to that error. Band width is therefore a trade-off.
- [INFERENCE] With vibrato, part of the fluctuation is what players and listeners expect of a hall. Full regulation could make a voice or a violin sound drier or more synthetic.

### Gaps
- No listening test found on note-to-note level differences in reverb, on their detection threshold or on preference.
- The 1955 study by Nickson and Muncey on audible frequency irregularity in rooms, cited by Schroeder and Logan, was not found online.
- No source was found that describes engineers using a dynamic resonance suppressor on reverb returns in any detail.

---

## 5. Side effects: spaciousness and playback

### Takeaway
Fluctuation that differs between the two ears is part of what makes reverb sound spacious and outside the head. Regulating left and right separately removes some of it. A single gain shared by both channels keeps it, but corrects only half of the fluctuation at each ear.

### Cited Findings
- Catic et al. 2013: when the natural fluctuations of the level difference between the ears were restricted (gammatone bands, individual binaural responses, speech), sounds were heard as less external. [READ, abstract, PubMed] — [DOI](https://doi.org/10.1121/1.4812264)
- In a diffuse field these level differences fluctuate with a standard deviation of up to 2 dB (85 ms blocks). The just-noticeable difference is about 0.5 to 1 dB. [READ] — [arXiv 2301.10210](https://ar5iv.labs.arxiv.org/html/2301.10210)
- Low coherence between the ears means strong fluctuation of the time difference, which is linked to spaciousness and envelopment. [READ, citing Faller and Merimaa] — [same paper](https://ar5iv.labs.arxiv.org/html/2301.10210)
- Griesinger relates the sense of room to fluctuations of the level and time differences between the ears. [SNIPPET] — [EBU Technical Review 274](https://tech.ebu.ch/docs/techreview/trev_274-essert.pdf)
- In the more reverberant of two real rooms (about 1.1 s, against 0.4 s), a change of 0.1 s in the synthetic tail's decay time was enough for listeners to notice a different room. Plausibility held up over larger changes. [SNIPPET] — [Acta Acustica 2026](https://acta-acustica.edpsciences.org/10.1051/aacus/2026012)

### Inferences
- [INFERENCE] The choice of stereo link, for two independent channels:

| Scheme | Slow fluctuation power left at each ear, headphones | Left at each ear when both speakers are heard equally | Level difference between the ears |
|---|---|---|---|
| Separate gain for left and right | none | half | slow fluctuation removed (risk) |
| One gain from left + right energy | half | half | unchanged |
| 2 × 2 matrix holding both energies and the correlation | none | none | slow fluctuation removed (risk) |

- [INFERENCE] The shared gain is the safe default. It leaves the differences between the channels untouched, and on loudspeakers it corrects as much as separate gains do.
- [INFERENCE] The matrix scheme is the strongest correction, but it raises the spaciousness risk.

### Gaps
- Griesinger's own papers and the modulation rates he gives were not read.
- No study found on how much slow level fluctuation can be removed before envelopment falls.

---

## 6. Prior art: has a tail been regulated to its expected energy?

### Takeaway
The ingredients are all published: tails that follow the decay law by construction, noise forced to a target energy in every band and frame, gains on all-pass reverberators from envelope ratios, and closed-loop control of reverb level. I found no publication or product that measures the short-time energy of a delay-network tail in bands, compares it with input energy convolved with the decay, and corrects it using the network's own stored sound as look-ahead. That absence reflects these searches only.

### Cited Findings

**Nearest technical publications**
- Vickers, Wu, Krishnan and Sadanandam 2006, "spectral magnitude decay". In each STFT bin the new magnitude is the input magnitude plus the old one times a gain set by the decay time, combined with a synthetic phase. This is the energy-law idea carried to its end: the magnitude is the law. [READ] — [AES 121 paper](https://ccrma.stanford.edu/~larrywu/files/AES_121.pdf)
  - It adds magnitudes, whereas the law under study adds energies. The two build up differently on held sounds.
  - Results: a good impulse response without metallic colour. On music it was reasonably good, but below convolution and the best FDNs.
  - It needed FFTs of about 8192 points. Smaller ones produced a whispering effect. No formal listening test.
- Roth et al. 2026, FDverb (DAFx26, open-source plug-in): an envelope follower per bin, with its release set by the decay time, multiplies random noise. The authors relate it to Vickers. The carrier is random in magnitude, so the output still fluctuates. No listening test is reported. [READ] — [arXiv 2608.27695](https://arxiv.org/html/2608.27695v1)
- Xiang, Trivedi and Xie 2019 use maximum-length sequences, which have constant magnitude, as decorrelated binaural tails. Their hearing tests found the shape of the energy decay and the spatial characteristics decisive for natural envelopment. [READ, abstract, PubMed] — [DOI](https://doi.org/10.1121/1.5095863)
- Perceptual noise substitution in AAC: the Fraunhofer decoder scales the random values of each band to unit energy and then applies the transmitted level. Every band and frame therefore has the exact target energy, not only the right average. [READ] — [source code](https://android.googlesource.com/platform/external/aac/+/android-9.0.0_r3/libAACdec/src/aacdec_pns.cpp)
  - FFmpeg developers argued about this in 2008. One held that rescaling each subset makes the noise no longer random and preferred a constant average. He said to follow the other decoders only if test files sounded better, and doubted that any existed. [READ] — [mailing list](https://www.ffmpeg.org/pipermail/ffmpeg-devel/2008-June/050698.html)
- Dereverberation uses the same energy model in the other direction. The variance of late reverberation in a band is estimated as an exponentially scaled copy of the earlier reverberant variance (Polack, Lebart, Habets), in order to subtract it. [SNIPPET] — [Habets et al. 2009](https://cris.fau.de/publications/212164651), [arXiv 1509.00533](https://arxiv.org/pdf/1509.00533)

**Searches that found nothing on point** (US and English, 2026-12-26)
- A reverberator whose measured envelope is compared with a target decay and corrected. The results were about dereverberation and hearing aids. [SNIPPET]
- An FDN with dynamic gain per band driven by input energy. The results were fixed attenuation designs only. [SNIPPET]
- Look-ahead taken without latency from sound already stored in a delay or reverb line. Only ordinary look-ahead limiters and pre-delay tutorials. [SNIPPET] — [example](https://www.soundonsound.com/node/4931491)
- Diversity combining or fading mitigation applied to reverberator outputs. No results.
- Error feedback or sigma-delta control applied to a signal's envelope or band energy. Only quantisation noise shaping. [SNIPPET]

### Inferences
- [INFERENCE] What looks new is the combination: a running expected-energy target, a delay network that remains the sound source, and look-ahead from its own memory. Each part alone is old.
- [INFERENCE] The AAC practice is the closest precedent for making noise more even than random noise by fixing its band energy. It works in short frames and wide bands, and nobody there reported an audible gain.
- [INFERENCE] Vickers is the most useful warning. Exact obedience to the law with invented phase sounded artificial and lost to good FDNs. Correcting a good FDN with small slow gains is a milder step, but it was not tested by anyone I found.

### Gaps
- MPEG Surround and parametric-stereo standards were not read. They contain related gain rules for decorrelators.
- The workings of commercial products are not published. A rival may already do something similar.

---

## 7. What this means for the decision

### Takeaway
Whether listeners prefer a tail more even than noise is unproven, so the idea should be judged by a small listening test before any product claim. The best chance of a clear win is held notes and low mids, not the noise-like tail of a drum hit.

### Cited Findings
- No new sources. This section combines sections 1 to 6.

### Inferences

| Question | Strength of evidence | Basis |
|---|---|---|
| Can listeners hear less fluctuation than Gaussian noise? | Moderate, for fast fluctuation | Sections 1 and 2 |
| Can they hear less slow lumping in a noise-like tail? | Indirect only: plausible below about 1 kHz, doubtful above 4 kHz | Section 3 table |
| Can they hear more equal support of held notes? | Strong physics (5.6 dB), two expert descriptions, no test | Section 4 |
| Do they prefer it? | None. Expert opinion partly against | Section 1 |
| Are product differences in repetition near noise level audible? | Unlikely in full band | Section 3 |
| Is there a risk to spaciousness? | Real if left and right are regulated separately | Section 5 |

- [INFERENCE] A minimal test that would settle most of this:
  - Sounds: snare hit, sung held vowel, sine-like synth phrase over several pitches, spoken voice with a long tail.
  - Conditions: plain tail, regulation at half and at full depth, and velvet noise as a control already known to sound smoother.
  - Ask "which is smoother" and "which do you prefer" as separate questions, blind and level-matched.
  - Run it on headphones and on loudspeakers, since section 2 predicts a smaller effect on loudspeakers.
- [INFERENCE] If the held-note result is positive and the noise-tail result is null, the feature is still worthwhile, but it should be described as even support for every note, not as a smoother tail.

### Gaps
- Everything in the table about slow lumps and held notes rests on models and descriptions, not on listening data.
