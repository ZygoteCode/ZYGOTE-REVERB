# Finding the right reverb setting: mixing practice, perceptual models, automatic reverb, preference search (state of December 2026)

Research date: 2026-12-26. Study only: no program, model or measurement was run on this computer. Every number comes from a cited source or is arithmetic marked as such.

Labels:
- **[READ]** the page or PDF was opened and read in this session.
- **[READ\*]** the page was opened through a fetch tool that returned an extract made by a small model, not the full text. Check the page before using the number in public.
- **[READ, second-hand]** the fact was read in another paper that reports it.
- **[SNIPPET]** seen only in a search-engine summary.
- **[INFERENCE]** own deduction or arithmetic.

Terms:
- **RRL**, relative reverb loudness: loudness of all the reverb minus loudness of the rest, averaged over time, in loudness units (LU, same size as dB).
- **EDT**, early decay time: six times the time the first 10 dB of decay take. **T60**: time for 60 dB of decay.
- **DRR**, direct-to-reverberant ratio in dB. **r**: correlation. **RMSE**: typical size of the error.

The three ideas under study:
- **(a)** render many candidate settings, judge them with perceptual models, show the best few.
- **(b)** the user picks the better of two or three renders and a statistical model of taste converges in about ten choices.
- **(c)** measure the reverb already in the recording and compensate for it.

---

## 1. Which of the three ideas rests on solid ground?

### Takeaway
(b) is the best supported as a method, but ten choices are enough only if the search has two or three dimensions or five to seven candidates. (a) is solid for the amount of reverb and unsupported for which reverb people will like. (c) is not supported on music, except as a rough warning.

### Cited Findings

| Idea | Best evidence for | Best evidence against | Ground |
|---|---|---|---|
| (a) | A published rule separates mixes judged too wet from too dry ([De Man 2017](http://www.brechtdeman.com/publications/pdf/jaes-DREAMS-hires.pdf)) [READ]. A loudness model predicts the perceived amount with r 0.85 and RMSE 10.6 of 100 (Uhle, Paulus, Herre; section 3) [READ] | A general audio-text judge got 51.6 % and 53.2 % positive votes on reverb against 49.0 % for random settings ([Text2FX](https://arxiv.org/html/2409.18847v2)) [READ\*] | Solid for amount, weak for choice |
| (b) | 20 people, 3 parameters, 20 choices: rated quality of music rose from 60.0 to 66.5 of 100 over the automatic setting, double-blind ([Jensen 2019](https://doi.org/10.1177/2331216519847413)) [READ] | Hearing aids, not reverb. Two of the 20 people ended worse. No pair-choice study on a reverb was found | Best supported method |
| (c) | Engineers' research names the need ([De Man 2017](http://www.brechtdeman.com/publications/pdf/jaes-DREAMS-hires.pdf)) [READ] | On music, blind estimates of decay are wrong by 126-152 % and of DRR by 5.0-5.7 dB ([Callens and Cernak 2020](https://ar5iv.labs.arxiv.org/html/2010.11167)) [READ\*] | Not supported as a number |

### Inferences
- [INFERENCE] The evidence favours joining (a) and (b). The judge of (a) throws out candidates that most engineers would call too wet and spreads five to seven good ones; the user's ear does the rest.
- [INFERENCE] **No source shows that a neural network is what helps.** The methods that worked are small: three coefficients (De Man), straight-line regression (Sabin and Pardo), a Gaussian process (hearing aids).
- [INFERENCE] A small network could replace the hand-set thresholds that recognise the source, or flag a voice that is already wet. Nothing published shows that this leads to settings people prefer. Only a blind test against the present rules could show it.
- [INFERENCE] Hearing the mix probably matters more than a cleverer model of the single track: the only validated rule is about the whole mix (section 2), and engineers complain that tools ignore the mix (section 8).

### Gaps
- No study was found that compares (a), (b) and (c) with each other, or any of them with a good preset list.

---

## 2. What do engineers really do, and is there a right setting at all?

### Takeaway
There is a right zone, not a right setting. Trained engineers agree strongly on whether a mix is too wet or too dry. The zone depends on level and decay together and is only a few LU wide. Too much reverb is punished and too little hardly is. Untrained listeners differ far more.

### Cited Findings

**De Man, McNally and Reiss 2017**, open access CC BY — [author's PDF](http://www.brechtdeman.com/publications/pdf/jaes-DREAMS-hires.pdf), [DOI](https://doi.org/10.17743/jaes.2016.0062)
- [READ] Conditions: 10 songs, 80 mixes by 24 master students (5.1 ± 1.9 years of experience), judged by 34 people (the students plus 10 instructors), 12 to 16 per song, on loudspeakers in a professional room. Reverb was never mentioned to them. For 71 mixes the wet and dry parts could be separated exactly.
- [READ] Reverb is named in 35 % of the comments and in all but 2 of the 80 mixes. People contradicted each other on too much or too little in only 4 of 525 comments. (The paper's figures do not fit together: 35.44 % of 1326 comments is 470, not 525.)
- [READ] Every mix with an RRL of -9 LU or more was judged too wet. About -14 LU is the more desirable value.
- [READ] Rule fitted by the authors for too wet against not wet enough: `logit = 0.4866*RRL + 2.5619*log(EDT) + 6.7767`. Standard errors are 0.089, 1.043 and 1.282. Adding EDT to RRL improves the fit (p = 0.005).
- [READ] Mixes called too wet were rated clearly lower. Read off their Fig. 3, on a 0-1 scale: about 0.35 for too much, 0.48 for not enough, 0.49 for neither. The authors advise erring on the dry side.
- [READ] They conclude that one universally preferred amount is unlikely to exist, while upper and lower limits can be found.
- [READ] Differences between mixes are about as large as the smallest audible difference. They cite 5-6 dB for DRR (Zahorik 2002).

**Other levels in the literature**
- [READ, second-hand] Pestana and Reiss 2014 had put the best reverb return at -9 LU. — [De Man 2017](http://www.brechtdeman.com/publications/pdf/jaes-DREAMS-hires.pdf)
- [READ] Human mixes of six sessions average -12 LU. — [Benito and Reiss 2017](https://joshreiss.github.io/documents/2017/Benito%20Reiss%20-%20AES%20Semantic%20Audio.pdf)

**Disagreement between listeners**
- [READ, second-hand] The spread of the preferred level is much larger in Paulus et al. 2016, possibly because those listeners were untrained. — [De Man 2017](http://www.brechtdeman.com/publications/pdf/jaes-DREAMS-hires.pdf)
- [READ\*, abstract only] In that study people set their own wet level, then rated deviations from the average. Ratings fall faster towards more reverb than towards less. — [record on OpenAlex](https://api.openalex.org/works?search=preferred%20level%20of%20late%20reverberation%20in%20speech%20and%20music), [AES page](https://www.aes.org/e-lib/browse.cfm?elib=18063)
- [READ] Concert halls: 17 listeners set early and late level with two knobs in 24 tasks. Medians fell near the real hall, with a large spread. The paper recalls older work that found two taste groups, one for definition or intimacy and one for reverberance. — [Haapaniemi and Lokki 2015](https://acris.aalto.fi/ws/portalfiles/portal/28945048/SCI_Haapaniemi_The_Preferred_Level_2015pmmb.pdf)
- [READ] Agreement grows with skill: the Mix Evaluation Dataset reports agreement ratios of 0.767 for amateurs, 0.800 for students and 0.885 for professionals. — [De Man and Reiss 2017](http://www.brechtdeman.com/publications/pdf/DAFx-17.pdf)
- [SNIPPET] Listeners add significantly different amounts of reverb on headphones and on loudspeakers. The size in dB was not visible. — [Leonard, King and Sikora 2013](https://www.aes.org/e-lib/browse.cfm?elib=16787)

**Decay time and tempo**
- [SNIPPET] Two tests with trained young adults: preferred delay time follows the tempo clearly, preferred reverb time does not. In interviews they said style and genre matter too. — [Pestana, Reiss and Barbosa 2017](https://aes2.org/publications/elibrary-page/?id=18547)
- [READ] The regression often quoted (r = -0.89, coefficients -1.1 and 136.1) comes from piano duos who slowed down in longer reverb. It does not come from listeners choosing a decay. — [Moffat and Sandler 2019](https://djmoffat.github.io/files/20637.pdf)

**Rules collected from handbooks and from Pestana's 2013 thesis**
- [READ] Percussive sources: shorter and denser. Voices: more early reflections, short tail. — [Benito and Reiss 2017](https://joshreiss.github.io/documents/2017/Benito%20Reiss%20-%20AES%20Semantic%20Audio.pdf)
- [READ] Send less low end. Sparse mixes allow longer decays; busy signals and faster tempo call for shorter ones. Dull sounds may take a bright reverb and the reverse. — [same paper](https://joshreiss.github.io/documents/2017/Benito%20Reiss%20-%20AES%20Semantic%20Audio.pdf)
- [READ] Pre-delay just past the point where echo and source fuse, and for some engineers at the nearest subdivision of the beat above it. — [same paper](https://joshreiss.github.io/documents/2017/Benito%20Reiss%20-%20AES%20Semantic%20Audio.pdf). Moffat and Sandler use the smallest beat fraction above 30 ms. — [paper](https://djmoffat.github.io/files/20637.pdf)
- [READ] Decay rarely above about 3 s. — [Moffat and Sandler 2019](https://djmoffat.github.io/files/20637.pdf)

### Inferences
- [INFERENCE] The logarithm in the rule must be base 10: only then does it reproduce the line drawn in the paper's Fig. 5.
- [INFERENCE] What the rule says in practice, for the reverb of a whole mix. It was fitted only on complaints, so the shares are of the people who complained either way, not of all listeners:

| EDT | RRL where complaints split 50/50 | RRL where only 25 % of complaints are too wet |
|---|---|---|
| 0.5 s | -12.3 LU | -14.6 LU |
| 1 s | -13.9 LU | -16.2 LU |
| 2 s | -15.5 LU | -17.8 LU |
| 3 s | -16.4 LU | -18.7 LU |

- [INFERENCE] Doubling the decay moves the limit by only 1.6 LU. Going from 25 % to 75 % of complaints being too wet takes 4.5 LU. At EDT 1 s that share is 92 % at -9 LU, 72 % at -12 LU and 27 % at -16 LU.
- [INFERENCE] The three published levels (-9, -12, -14 LU) span 5 LU, about the width of the whole zone. Use the zone to exclude bad candidates, never to claim an optimum.
- [INFERENCE] The tempo regression should not be copied. Its text does not say which variable is which, and both readings give useless decays: 14.6 s or 4.1 s at 120 bpm, 32.8 s or 26.1 s at 100 bpm.
- [INFERENCE] The rule needs the level of the reverb against the mix. On a track insert the plug-in knows the ratio for that track only. On a fully wet return it knows neither, unless the mix arrives on a side-chain.
- [INFERENCE] The assistant should ask whether the user is on headphones or loudspeakers.

### Gaps
- Pestana, Reiss and Barbosa 2017 could not be opened: CORE and the Queen Mary repository refused automated access and the Portuguese repository showed a bot check. Number of subjects, preferred seconds and spread are therefore missing.
- No test of the rule on a single track, on headphones, on untrained listeners or by genre was found.
- No study with ratings of pre-delay in a mix was found.

---

## 3. Which perceptual models predict amount, clarity and masking, and how well?

### Takeaway
The perceived amount of reverb can be predicted about as well as an average listener judges it, using only the loudness of dry and wet plus the decay time. The formula is public. In full mixes the refined partial-loudness version failed, and a plain loudness difference plus EDT worked. No validated model was found for colour or for liking.

### Cited Findings

**Uhle, Paulus, Herre and colleagues** (figures from a document by the authors)
- [READ] Core quantity: `dN = N(reverb masked by dry) - N(dry masked by reverb)`, both partial loudness after Moore, Glasberg and Baer 1997. 40 auditory bands, 21 ms frames at 48 kHz, 25 ms release.
- [READ] Simple model: `R = 48.2 + 14.0*mean(dN)`. Extended model: `R = 48.2 + 12.9*mean(dN) + 10.2*T60`, with R from 0 to 100.
- [READ] Accuracy on test data:

| Model | r | Mean error | RMSE |
|---|---|---|---|
| Extended (partial loudness and T60) | 0.85 | 8.3 | 10.6 |
| Simple (partial loudness only) | 0.76 | 10.4 | 12.6 |
| Loudness of reverb minus loudness of dry | 0.83 | 9.1 | 11.1 |
| Loudness of mix minus loudness of dry | 0.81 | 9.0 | 11.1 |
| Loudness of reverb minus loudness of mix | 0.80 | 10.1 | 12.7 |

- [READ] The spread between listeners on the same item is 13.4 and 13.6 points, larger than the model's error.
- [READ] Conditions: two tests, 14 audio professionals each, 54 and 60 signals of about 4 s (speech, single instruments, music). The first used T60 of 1, 1.6 and 2.4 s and DRR of 3, 7.5 and 12 dB. The reverb was decaying noise without early reflections.
- [READ] Recordings sound more reverberant at normal to loud playback (from about 75-80 dB) than 12-20 dB lower.

**Independent checks**
- [READ] In full mixes, De Man and colleagues tried partial-loudness features of this kind and dropped them for weak correlation with perception. The plain loudness difference worked better. — [De Man 2017](http://www.brechtdeman.com/publications/pdf/jaes-DREAMS-hires.pdf)
- [READ] Speech through ten measured room responses, T60 0.17-1.16 s, 24 listeners kept of 28, headphones. Correlation with perceived reverb: T60 0.84, C50 0.59, DRR 0.10. — [Javed et al. 2017](https://eprints.whiterose.ac.uk/id/eprint/160874/)
- [READ] Same test, combined measures: a formula built on T60^0.6 and DRR^0.15 reached 0.85; the signal-based wRDT 0.80; the older rule of Paulus et al., `19.2*dT60 - 2.35*dDRR`, only 0.46; the speech-quality score PESQ 0.41. This is the simple rule, not the loudness model. — [Javed et al. 2017](https://eprints.whiterose.ac.uk/id/eprint/160874/)
- [READ] The authors warn that an earlier, smaller test had given the opposite order for T60 and DRR. — [Javed et al. 2017](https://eprints.whiterose.ac.uk/id/eprint/160874/)

**Lee, van Dorp Schuitman, Cabrera, Qiu and Burnett 2017** — [JASA paper](https://opus.lib.uts.edu.au/bitstream/10453/123888/4/Leeetal2017.pdf)
- [READ] Correlation with rated reverberance in four tests (5 experts in the first two, 15 people in the last two, 8-10 rooms):

| Measure | Cello | Speech |
|---|---|---|
| Loudness-based early decay (EDTN) | 0.89 / 0.32 / 0.93 / 0.87 | 0.85 / -0.31 / 0.84 / 0.85 |
| Auditory model PREV | 0.99 / 0.87 / 0.77 / 0.95 | 0.96 / 0.88 / 0.81 / 0.96 |
| Plain decay time T20 | 0.84 / 0.96 / 0.86 / 0.79 | 0.79 / -0.30 / 0.74 / 0.73 |

- [READ] PREV is fragile: one second of added silence raises it by 15 %, a 1 or 2 dB calibration error by 7 % or 14 %. The authors advise EDTN for music and PREV for speech.
- [READ] Listeners are fragile too: 4 of 20 and 4 of 15 people were excluded because they could not match two identical sounds within 10 %.

**Other models**
- [READ, abstract from PubMed] Zarouchas and Mourjopoulos 2009 draw time-frequency maps of masking by reverb. Their figures grow with room decay and depend on the signal. The abstract gives no correlation with listeners. — [DOI 10.1121/1.3129382](https://doi.org/10.1121/1.3129382)
- [READ, second-hand] Griesinger 1995: because of masking, the audibility of reverb falls 4 dB for each dB of lower reverb level. — [De Man 2017](http://www.brechtdeman.com/publications/pdf/jaes-DREAMS-hires.pdf)
- [SNIPPET] Griesinger also holds that the loudness of reverb while music plays predicts preference best, and that the preferred level depends strongly on decay and pre-delay. — [IOA 1995](https://www.ioa.org.uk/system/files/proceedings/d_griesinger_further_investigation_into_the_loudness_of_running_reverberation.pdf) (page returned an error)
- [READ\*] Mix clarity from a masking model: rank correlation -0.838 with 15 listeners, but only 16 excerpts, and the authors say it may be overfitted. Formulas public (CC BY), no code named. — [Applied Sciences 11(20) 9578](https://www.mdpi.com/2076-3417/11/20/9578/htm)
- [READ] A model trained on 16 listeners and 30 sounds sorted perceived reverb correctly in 83.3 % of cases with two classes and 60 % with three. — [Safavi et al. 2018](https://personalpages.surrey.ac.uk/w.wang/papers/SafaviPWP_Asilomar_2018.pdf)
- [READ\*] AudioCommons offers a free yes/no detector of reverberant sound (Apache 2.0), no longer maintained, no accuracy on its page. — [repository](https://github.com/AudioCommons/timbral_models)

### Inferences
- [INFERENCE] For idea (a) the useful judge is the simplest one: loudness of wet minus loudness of dry, plus EDT. It loses little on single sources (r 0.83 against 0.85) and is the version that held up in full mixes.
- [INFERENCE] The published exchange rates between level and decay disagree. Going from 1 s to 2 s is worth 8.2 dB of level in Paulus's rule and 1.6 LU in De Man's. They measure different things (perceived amount on one source, acceptability in a mix), so the exchange rate needs own listening data.
- [INFERENCE] These models predict the average listener. They say nothing about one user's taste, which is what (b) is for.

### Gaps
- No validated model of colour, or of how much a reverb is liked in music, was found.
- The IEEE paper of Uhle et al. 2011 was not opened. The data come from the document by the authors named in section 3.
- Speech intelligibility models (STI and similar) were not covered, beyond the C50 figure above.
- A 2026 article in Acta Acustica on perceived reverberation refused access and was not read ([page](https://acta-acustica.edpsciences.org/10.1051/aacus/2026012)).

---

## 4. Automatic reverb: what did listening tests show against rules or presets?

### Takeaway
No published listening test was found in which automatic reverb settings beat a preset, a fixed rule or the engineer's own choice. The three dedicated systems were either not tested or only tested for similarity to their trainer, with unclear results. Recent mixing networks come close to human mixes in small tests, but none isolates the reverb.

### Cited Findings

**Dedicated systems**
- [READ] **Chourdakis and Reiss 2017**: 31 audio features choose among settings learned from a person. In cross-validation the best two classifiers agree with the trainer at F1 0.77-0.87. — [paper](https://joshreiss.github.io/documents/2017/Chourdakis%20Reiss%20JAES%202017.pdf)
- [READ] Its listening test: 3 expert trainers, 27 training files each, 6 excerpts, 16 listeners. The question was how close each version sounds to the trainer's, not which is better. No preset was included, only a dry version. The authors say the test fails to give very clear results. — [same paper](https://joshreiss.github.io/documents/2017/Chourdakis%20Reiss%20JAES%202017.pdf)
- [READ] In its graph, models of a different trainer come closer than the right trainer's on one voice and on bass. On piano the plain dry version scores as close as the right trainer's models, or closer (read off the graph). — [same paper](https://joshreiss.github.io/documents/2017/Chourdakis%20Reiss%20JAES%202017.pdf)
- [READ] **Benito and Reiss 2017**: 17 rules of practice as weighted logic, 148 tracks of 6 sessions. The mixes came out at +4.5 LU against -12 LU for human mixes and needed the wet turned down to reach -15 LU. The paper has no listening test and says the result may not match a human mix. — [paper](https://joshreiss.github.io/documents/2017/Benito%20Reiss%20-%20AES%20Semantic%20Audio.pdf)
- [READ] **Moffat and Sandler 2019**: 12 rules drive a Dattorro reverb on percussion. Only informal listening was done, and a formal test is listed as still needed. The manuscript was not fully peer reviewed. — [paper](https://djmoffat.github.io/files/20637.pdf)
- [SNIPPET] An older system (Peters, Choi and Lei 2012) recommends the plug-in preset closest to a given room recording. — [AES page](https://www.aes.org/e-lib/browse.cfm?elib=16443)

**Mixing networks**
- [READ] **Diff2Mix 2026**: 20 people with professional mixing experience, 3 songs. One version did not differ significantly from the human mix and beat plain equal loudness (p < 0.001) and MEGAMI (p < 0.01). FxNorm-Automix scored below equal loudness (p < 0.05). Reverb is one send in the chain and is not judged alone. — [paper](https://joshreiss.github.io/documents/2026/Zong2026Diff2Mix.pdf)
- [READ\*] **MEGAMI 2025**: 12 listeners, 7 songs, wide intervals that depend on the song. Equal loudness did unexpectedly well on some. No reverb-specific result. — [paper](https://arxiv.org/html/2511.08040v1)
- [READ\*] **Diff-MST 2024**: its console has no reverb, which the authors name as a limit, and no listening test was run. — [paper](https://arxiv.org/html/2407.08889)

**Search guided by a learned judge, the scheme of idea (a)**
- [READ\*] **Text2FX 2025**: settings optimised to match a text description, 167 people, 924 ratings. Share of positive votes, two methods against random settings: EQ 48.3 % and 45.5 % against 22.2 %; reverb 51.6 % and 53.2 % against 49.0 %. No significance test. — [paper](https://arxiv.org/html/2409.18847v2)
- [READ\*] **LLM2Fx 2025**: language models choose settings from words, scored by a distance with no listening test. On reverb, models without examples scored 0.45 to 0.70 against 0.75 for random settings; examples and context brought the best to 0.27 (lower is better). — [paper](https://arxiv.org/html/2505.20770v2)
- [READ\*] **ST-ITO 2024**: searches the parameters of ordinary plug-ins to match a reference recording. Its effect-specific judge followed a reverb's room size with a correlation of 0.955, against 0.822 for a general one. 23 audio engineers rated similarity to the reference. About one minute per item. — [paper](https://arxiv.org/html/2410.21233)
- [READ] **Verma and Berger 2022**: a learned quality judge ranks 60,000 room responses for a piece of music. The chosen rooms were not checked with listeners. — [paper](https://arxiv.org/pdf/2208.07994)

### Inferences
- [INFERENCE] The scheme of (a) works technically when there is a target to match. It is unproven when the target is simply good.
- [INFERENCE] A judge must be made for reverb. General audio-text judges cannot tell a fitting reverb from a random one.
- [INFERENCE] Matching the reverb of a reference track the user supplies is better supported than guessing a good reverb from nothing.
- [INFERENCE] A blind test of a reverb assistant against a fixed preset, the present rules and random picks inside the zone of section 2 would answer a question the literature leaves open. The random picks matter: with reverb, random already gets about half of the positive votes.

### Gaps
- No independent listening test of a commercial reverb assistant was found (one general search and product pages, not an exhaustive hunt).
- The numerical scores of ST-ITO's listening test appear only in a figure and were not read.

---

## 5. Interactive and semantic control: how many choices, how many dimensions, how satisfied?

### Takeaway
People can teach a system what they mean in 10 to 25 answers, including on a reverb. Preference search by pairs needs 10 to 20 graded answers for up to four parameters, or a median of 25 plain ones for 15 presets. Answers are noisy and taste shifts during the search. Novices prefer a map of words to sliders on a reverb.

### Cited Findings

**On a reverb**
- [READ] **Sabin, Rafii and Pardo 2011**: 17 listeners, 5 reverb measures (decay, echo density, clarity, central time, brightness), 5 words, one sung phrase. The learned model predicts new ratings with r 0.74. The same person asked twice reaches 0.76. The curve flattens after 10-15 ratings; the authors speak of under 25, about 2 minutes. — [paper](https://users.cs.northwestern.edu/~zra446/doc/Sabin-Rafii-Pardo%20-%20Weighting-Function%96Based%20Rapid%20Mapping%20of%20Descriptors%20to%20Audio%20Processing%20Parameters%20-%20JAES%202011.pdf)
- [READ] The method suits words that grow steadily with a parameter. The authors say it misses qualities that rise and then fall. — [same paper](https://users.cs.northwestern.edu/~zra446/doc/Sabin-Rafii-Pardo%20-%20Weighting-Function%96Based%20Rapid%20Mapping%20of%20Descriptors%20to%20Audio%20Processing%20Parameters%20-%20JAES%202011.pdf)
- [READ] **Rafii and Pardo 2009**: 22 people, 2 min 20 s per word, final control rated 7.4 of 10. For the word boomy, the strongest cue was a different measure for different people. — [poster](https://users.cs.northwestern.edu/~zra446/doc/Rafii-Pardo%20-%20Learning%20to%20Control%20a%20Reverberator%20using%20Subjective%20Perceptual%20Descriptors%20-%20ISMIR%202009%20%28poster%29.pdf)
- [READ] **Audealize 2016**, 432 sessions with non-experts, 108 per condition. Reverb controlled by a word map or by ordinary sliders, answers on a 0-1 scale — [paper](https://pseeth.github.io/public/papers/seetharaman_pardo_audealize_jaes.pdf):

| Question (task: make it sound like a word) | Word map | Sliders |
|---|---|---|
| Reached the goal | 0.833 | 0.712 |
| Satisfied with the result | 0.768 | 0.679 |
| Easy to find the sound | 0.749 | 0.628 |
| Enjoyed it | 0.782 | 0.688 |
| Understood the tool | 0.856 | 0.735 |

- [READ] All five differences have p < 0.05. In the harder task of matching a given sound, only satisfaction differed (0.653 against 0.596). Median time was 61.4 s against 71.4 s. — [same paper](https://pseeth.github.io/public/papers/seetharaman_pardo_audealize_jaes.pdf)
- [READ] Names of commercial presets share only 10.2 % of the words lay people use. — [same paper](https://pseeth.github.io/public/papers/seetharaman_pardo_audealize_jaes.pdf)

**Preference search by pairs (hearing aids, both papers retrieved from PubMed)**
- [READ] **Jensen et al. 2019**: 20 people, gain in 3 bands, 20 comparisons per scene with a slider for how much better. Music quality: 32.6 basic, 60.0 with automatic scene recognition, 66.5 after the personal search (all pairs p < 0.05). — [DOI 10.1177/2331216519847413](https://doi.org/10.1177/2331216519847413)
- [READ] Comfort improved in one scene of four and speech clarity not at all. Two people were worse off on every attribute; 18 gained on at least one, six on all three. The final settings followed no common pattern. The authors ask for an indicator of whether the search has converged. — [same paper](https://doi.org/10.1177/2331216519847413)
- [READ, second-hand] The method usually converges within 20 comparisons (Nielsen et al. 2015). An earlier test gained 8.9 points. When people turn the controls themselves, the result depends strongly on the starting point. — [same paper](https://doi.org/10.1177/2331216519847413)
- [SNIPPET] Nielsen et al. 2015: ten people, 10-20 comparisons, 5-10 minutes, up to four parameters. — [record](https://search.isc.ac/Inventory/49/75630.htm)
- [READ] **Personalizing over-the-counter hearing aids, 2021**: 35 people, 15 presets, each pair judged four times. Answers were firm for 41 % of pairs, weak for 40 % and split evenly for 19 % (medians). Only 8 of 35 people had one preset that beat all others. — [DOI 10.1016/j.smhl.2021.100231](https://doi.org/10.1016/j.smhl.2021.100231)
- [READ] In simulation from those answers, the best method needed a median of 25 comparisons and the next best 50. With 5 to 7 presets every method finished in a few. — [same paper](https://doi.org/10.1016/j.smhl.2021.100231)

**Other audio work**
- [READ] **Pardo, Little and Gergle 2012** (EQ, 35 people): reusing other users' answers cuts about 25 ratings to about 3. Read off the graph, r is then only about 0.5, and already 0.48 after one rating. — [paper](http://www.nime.org/proceedings/2012/nime2012_74.pdf)
- [READ] **OracleBO 2023**: 3 volunteers, a filter with thousands of points. After 5 or 15 queries it could not beat the simple baseline on the hearing profile; after 25 it matched or beat it. — [preprint](https://rrajalaxmi.web.illinois.edu/papers/OracleBO_ML4A.pdf)
- [READ] **Huang et al. 2014**, synthesizer, two composers: tastes form during the search, so earlier ratings need revising. The authors call their user study preliminary. — [paper](https://kgajos.seas.harvard.edu/papers/huang14knobs.pdf)

### Inferences
- [INFERENCE] **What ten choices can carry.** With the firmness of answers measured above, one plain A/B answer is worth at most about 0.49 bit (0.41 x 1 + 0.40 x 0.19 + 0.19 x 0). Ten answers separate about 29 settings: five steps on each of two axes, or three on each of three. Twenty separate about 840, or nine steps on each of three axes. This is an ideal upper limit.
- [INFERENCE] So ten choices are credible for amount and length, perhaps with brightness, starting from a good proposal. They are not credible for the full set of a reverb's controls.
- [INFERENCE] Design points that follow from the evidence:
  - ask how much better, not only which;
  - match the loudness of all renders, or the louder one may win;
  - keep the starting setting among the options and never end on something worse than it;
  - repeat one pair to see how firm the user is, and show when the search has settled;
  - allow stopping at any time, since 20 comparisons took hearing-aid users up to 10 minutes.
- [INFERENCE] In the hearing-aid study scene recognition was worth far more than the personal search (27 points against 6.5). The first figure is inflated, because the basic setting wrongly applied noise reduction to music. The order still suggests a good first proposal matters more than the refinement.
- [INFERENCE] For beginners, a two-dimensional map of named reverbs has the largest direct evidence on a reverb and needs neither a network nor a search.

### Gaps
- No study of pair-choice search on reverb parameters was found, nor any with professional engineers, nor a comparison with simply turning the knobs.
- Best of three renders: no data found.

---

## 6. How well can the reverb already in a recording be measured?

### Takeaway
On speech the estimates are rough but usable for a warning. On music they are not usable as numbers. The one published system that compensates for existing reverb was never tested.

### Cited Findings
- [READ\*] **Callens and Cernak 2020**, networks of 0.37 to 1.74 million weights, fed 8 s of audio — [paper](https://ar5iv.labs.arxiv.org/html/2010.11167):

| Trained and tested on | T60 error | DRR RMSE | C50 RMSE |
|---|---|---|---|
| Speech | 54-65 % | 3.0-3.2 dB | 6.5-6.7 dB |
| Music | 126-152 % | 5.0-5.7 dB | 10.9-12.0 dB |

- [READ\*] The authors say music suits this task less: notes stop abruptly less often than speech, and produced music already contains reverb. — [same paper](https://ar5iv.labs.arxiv.org/html/2010.11167)
- [READ] Perceived reverb in two classes 83.3 % right, in three classes 60 %. — [Safavi et al. 2018](https://personalpages.surrey.ac.uk/w.wang/papers/SafaviPWP_Asilomar_2018.pdf)
- [SNIPPET] One entry in the ACE speech challenge reports a DRR error of 3.84 dB. — [paper](https://ar5iv.arxiv.org/html/1510.04616)
- [READ] Moffat and Sandler subtract an estimated DRR of the input from the reverb gain, arguing that a track already wet needs less. No test. The estimator they cite was made for noisy speech. — [paper](https://djmoffat.github.io/files/20637.pdf)
- [READ] De Man and colleagues list the reverb already in the dry tracks as future work. — [paper](http://www.brechtdeman.com/publications/pdf/jaes-DREAMS-hires.pdf)
- [SNIPPET] A blind method that recovers both room and dry signal has been extended to singing (BUDDy). It removes reverb; it does not choose settings. — [paper](https://arxiv.org/abs/2408.07472v1)

### Inferences
- [INFERENCE] An error of 5 dB is wider than the 4.5 LU that separate 25 % from 75 % of too-wet votes in section 2. Compensating a music track from such an estimate would be close to guessing.
- [INFERENCE] What remains defensible is a cautious message on voices, such as this track already sounds wet, that lowers the proposed amount only if the user agrees.
- [INFERENCE] A cheaper, exact alternative is to ask the user, or to measure the decay in real pauses of the input when they exist.

### Gaps
- No figures for sung voice alone, or for artificial instead of room reverb, were found.
- No study shows that compensating improves the result for a listener.

---

## 7. Is there a public dataset of dry track, chosen reverb and rating that allows shipping trained weights in an AGPL plug-in?

### Takeaway
No such dataset was found. The nearest is the Mix Evaluation Dataset: six songs under CC BY 4.0 with sessions, dry and wet signals and ratings. The ratings are for whole mixes, and the size is far too small to train a network.

### Cited Findings

| Dataset | Content | Ratings | Licence |
|---|---|---|---|
| [Mix Evaluation Dataset](http://www.brechtdeman.com/publications/pdf/DAFx-17.pdf) [READ] | 181 mixes of 18 songs, sessions with settings, dry and wet sums | 4873 by 150 people, whole mix, plus comments | 6 of the 10 new songs CC BY 4.0, others restricted |
| [DiffVox](https://huggingface.co/datasets/aim-qmul/diffvox) [READ\*] | 435 vocal effect settings with a delay-network reverb, fitted to produced vocals (70 from MedleyDB, 365 from a private collection) | None | MIT tag on settings and code, no audio |
| [SocialFX, reverb part](https://pseeth.github.io/public/papers/zheng_seetharaman_pardo_acmmm.pdf) [READ] | 256 settings, 3 sounds, 513 people, 2861 words | How strongly the effect changes the sound, not liking | None stated in the paper |
| [SAFE](https://qmro.qmul.ac.uk/xmlui/bitstream/123456789/22150/1/De%20Man%20Semantic%20description%20of%20timbral%202016%20Accepted.pdf) [SNIPPET] | 2694 settings with words, reverb is one of four groups | None seen | Not found, site did not answer |
| [MixologyDB](https://huggingface.co/datasets/mclemcrew/MixologyDB) [READ\*] | 114 mixes planned, gain, pan and EQ | Some mixes | MIT tag, reverb not mentioned |
| MedleyDB, Cambridge multitracks [READ\* in [Diff-MST](https://arxiv.org/html/2407.08889)], [MoisesDB](https://github.com/moises-ai/moises-db) [SNIPPET] | Multitracks | None | Non-commercial |

- [READ\*] The DiffVox paper gives no statistics of decay times, only that its average setting decays in about 2 s. It has no listening test. — [paper](https://arxiv.org/html/2504.14735v2)
- [READ] De Man and colleagues released sources, mixes, sessions and separated wet and dry signals for the six CC songs. — [paper](http://www.brechtdeman.com/publications/pdf/jaes-DREAMS-hires.pdf)

### Inferences
- [INFERENCE] Non-commercial data are a poor base for weights shipped under AGPL, since the licence lets anyone use the program commercially. Whether weights inherit the data's terms is unsettled. Avoid the question by not using such data. Not legal advice.
- [INFERENCE] Physical labels need no dataset: for its own reverb the plug-in can compute decay and loudness of any setting exactly. Only taste must be collected from people.
- [INFERENCE] The six CC songs are a usable check that an implementation of the section 2 rule gives sensible values. They are not training material.
- [INFERENCE] If users' choices are stored to improve the first proposal, keep them on the user's computer unless the user explicitly agrees to share them.

### Gaps
- The present download page and licence file of SocialFX were not found; the repository address tried returned an error, and the lab's dataset page does not list it.
- The origin of the 365 private DiffVox tracks is not explained beyond the MIT tag.

---

## 8. Do professional and home users accept such assistants?

### Takeaway
Beginners welcome automation. Experienced engineers mostly reject tools that set an effect on one track without hearing the mix, and accept proposals they can choose from and adjust. Survey figures for wider use come mostly from vendors.

### Cited Findings
- [READ] **Vanka et al. 2023**, 22 experienced engineers. Do they use AI tools in mixing: 54 % no, 32 % sometimes, 14 % yes. — [paper](https://arxiv.org/pdf/2304.03407)
- [READ] By type of tool in the same survey (yes / no / other): automatic audio effects 23 / 64 / 13 %, automatic mixing 27 / 50 / 23 %, mastering 45 / 36 / 19 %, labelling tracks 55 / 31 / 14 %. Automatic effects are the least wanted of the four. — [same paper](https://arxiv.org/pdf/2304.03407)
- [READ] The reason suggested is that such tools analyse only the given track and miss the context of the mix, which lowers trust. Interviewees liked receiving many ideas to choose from and a processed starting point with open controls. — [same paper](https://arxiv.org/pdf/2304.03407)
- [READ] In the same study, amateurs on forums were positive and wanted a one-button result of decent quality. — [same paper](https://arxiv.org/pdf/2304.03407)
- [READ\*] Five professionals observed or interviewed (paper of 2025, on arXiv since May 2026): they keep tools that are quick and predictable, distrust what they cannot check, and fear uniform results. Reverb is not discussed. — [McClellan and Morreale](https://arxiv.org/html/2605.29931)
- [READ\*, abstract] 76 sound designers surveyed and 20 interviewed: they prefer assistive tools for one task over systems that do everything. — [Garcia and Reiss 2026](https://arxiv.org/abs/2605.27174)
- [READ\*] Vendor survey, 1,194 producers and engineers: 38 % use mixing assistants, 58 % audio restoration; 57.9 % see AI as a tool, 8.8 % expect full automation. — [Sonarworks with Sound On Sound 2026](https://www.sonarworks.com/blog/research/future-music-production-human-producer-survey-2026)
- [READ\*] Vendor-commissioned survey, 1,525 musicians: 78 % of professionals and 60 % of hobbyists have used AI; of the users, 32 % for mixing and mastering. — [Water and Music for Moises](https://moises.ai/insights/musician-ai-report-water-and-music)
- [READ] The learning method of Sabin and Pardo was sold as an equaliser plug-in, with thousands of downloads according to its authors. — [Pardo et al. 2012](http://www.nime.org/proceedings/2012/nime2012_74.pdf)

### Inferences
- [INFERENCE] One complete setting proposed from one track, which is what the present assistant does, is the form engineers trust least. Several proposals with a reason each, all controls visible, and the mix as an optional input answer the stated objections.
- [INFERENCE] The two audiences want different things: one good button for beginners, choice and control for engineers. The same candidates can serve both.
- [INFERENCE] The reasons shown should be measured facts, such as the reverb sits 13 dB under this track and the zone for this decay ends near 14. They should not be claims of quality.

### Gaps
- No study of a reverb assistant with professionals or home users was found, nor any figure on how often people keep the proposed setting.
- The 22 engineers of 2023 are a small, invited group, and opinions may have moved since.
