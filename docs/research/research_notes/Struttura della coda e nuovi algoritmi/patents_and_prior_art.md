# Patents and prior art for ZYGOTE REVERB v0.4: spring, density without modulation, multi-slope, shimmer, reverse delay, IR morphing, freeze, tail-resonance detection

Research date: 2026-12-21. Research notes only. **This is not legal advice**: risk ratings are an engineer's reading of the claims.

How to read the tags:
- **[CLAIMS READ]**: I read the claim text itself, on Google Patents or on the USPTO page scans.
- **[INDEX]**: status or content seen only through a search index of the Google Patents page, not on the page itself.
- **[COMPUTED]**: expiry calculated from the filing date plus the term adjustment printed on the patent.
- **[INFERENCE]**: my reading or a design suggestion.

"Active" and expiry dates on Google Patents are Google's assumption, not a legal conclusion. Section 8 lists what could not be verified.

---

## 0. Answers first

1. **Spring.** Build design (b), the offline impulse response played by partitioned convolution, **with one chirp series only** (the main one below the transition frequency). Design (c) with one series is the fallback if spring parameters must move in real time.
   - The patent does not turn on loops or allpass filters. All three independent claims require **two or more propagation modes** of the spring.
   - The patent's own text calls the weak wideband chirp series above the cutoff another propagation mode. So the two-loop model in our earlier notes (low loop plus wideband loop) is the design to avoid.
   - Changing the structure does not help by itself: claim 1 has no loop, allpass or waveguide limit, so a two-series IR played by convolution could still fall inside it.
2. **The engine already shipped needs a small change.** In v0.3.0 the left and right outputs are exactly two entries of the Hadamard feedback product. Taking the reverb from a subset of the matrix outputs is what separates US 8,345,887 (Sony, listed active, about 2030-08-31) from an ordinary FDN. Section 2 has a tested one-line fix.
3. **Density without modulation is free to build.** A unitary matrix with delays inside it, and one whose coefficients rotate over time, were both published in June 2002.
4. **Reverse delay.** Do not run forward and reverse from one shared ring buffer: US 9,899,013 (EarthQuaker Devices) is listed active to 2037-03-28. Two separate memories that alternate are free (patent filed in 1992, expired).
5. **Shimmer, freeze, multi-slope, IR morphing by envelopes, tail-resonance detection.** I found no active patent that clearly reads on what we plan. For morphing, do not match individual early reflections between the two responses.
6. **Avoid a parallel bank of mode filters** for any feature. At least nine active US patents by Jonathan Abel cover that architecture, the newest granted in October 2026 (table in section 7). A tenth, [US 10,199,024](https://patents.google.com/patent/US10199024B1/en), was not read.

---

## 1. Spring

### US 8,391,504 B1, "Method and system for artificial reverberation employing dispersive delays"

- Holder: Universal Audio. Inventors: Jonathan S. Abel and David P. Berners. [CLAIMS READ] — [Google Patents](https://patents.google.com/patent/US8391504B1/en)
- Priority 2006-12-29 (provisional 60/882,724), filed 2007-12-31, granted 2013-03-05, extended by 1,405 days, no terminal disclaimer printed on the front page. — [patent PDF](https://patentimages.storage.googleapis.com/55/cc/31/0a31c6aa7f27c1/US8391504.pdf)
- Status: **active, adjusted expiry 2031-11-05**. The 12th-year fee was paid on 2024-08-16, which is the last one due. — [Google Patents](https://patents.google.com/patent/US8391504B1/en)
- Family: Google lists only the US application. — [Google Patents](https://patents.google.com/patent/US8391504B1/en). [INFERENCE] That lowers exposure in Europe, but our GitHub releases can be downloaded and used in the US.

**What the independent claims require, in plain words** — [claims 1, 16, 21](https://patents.google.com/patent/US8391504B1/en)
- **Claim 1 (method).** Three steps:
  - identify "more than one propagation modes" of a spring;
  - determine a dispersive delay for one or more of them;
  - model the spring digitally so the input is affected by *all* the identified modes, including that dispersive delay.

  It says nothing about waveguides, loops, allpass filters or real time.
- **Claim 16 (apparatus).** A waveguide that emulates a spring unit, including a determined dispersive delay, with one waveguide section for a first mode and a second section for a different mode.
- **Claim 21 (apparatus).** The same waveguide, with elements (not necessarily sections) for a first and a second, different mode.
- Filters, coupling between modes, group-delay matching and "kick" effects appear only in dependent claims, which also need the two modes.

**What the description says about modes** — [description](https://patents.google.com/patent/US8391504B1/en)
- It names transverse, longitudinal and torsional modes.
- It describes the weak, faster, wideband arrivals above the cutoff as another propagation mode. It suggests either adding a second parallel waveguide for it, or ignoring it because it is quiet.
- It attributes the growing "wash" of later echoes to coupling with the longitudinal mode, and models that with a second path.
- It also shows a torsional-only model and says that version sounded close to the real unit.
- Its background section names convolution with a measured impulse response as a possible approach, and objects only to cost and inflexibility.

### Our three designs against the claims [INFERENCE]

- **(a) Real-time feedback loop with stretched allpass filters**
  - One chirp series per spring: outside claims 1, 16 and 21, because there is no second mode.
  - Two series (low loop plus wideband loop, as in the parametric model in our notes): inside all three as I read them. It is the second parallel waveguide that the patent describes. **Do not build this.**
- **(b) Offline impulse response from the dispersion relation, played by convolution**
  - One series: outside all three. Claims 16 and 21 also fail because a convolver is not a waveguide with sections per mode. This is the only design with two separate reasons on those claims.
  - Two series: still outside 16 and 21, but **claim 1 could cover it**, since it covers any digital model of two modes.
- **(c) Feed-forward chirp FIR, then an ordinary delay loop**
  - One series: outside all three, and it closely follows older published designs (next list).
  - Two series: claim 1 could cover it, and the loop invites an argument on 16 and 21.

A counter-argument exists for the two-series model, but I would not rely on it. Parker and Bilbao treat both echo families as one audible mode of vibration with several wave speeds. — [Parker & Bilbao, DAFx-09](https://www.pure.ed.ac.uk/ws/portalfiles/portal/12456049/Spring_Reverbation_A_Physical_Perspective.pdf). [INFERENCE] A court would look first at how the patent itself uses the word.

For counsel: the patent describes a single-mode model but never claims it. US case law says that what a patent discloses without claiming is given to the public and cannot be recovered as an "equivalent". — [Johnson & Johnston v. R.E. Service, Fed. Cir. 2002](https://law.resource.org/pub/us/case/reporter/F3/285/285.F3d.1046.99-1180.99-1179.99-1076.html)

### Older published spring designs (free to build on)

All three were published well before the 2006 priority date.
- **Yamaha US 6,580,796 B1**, priority 1998-01-27. Three delay loops, one per coil spring, each with a pair of allpass filters in the loop, plus cross-feed between loops. Lapsed 2015-06-17 for unpaid fees. This is prior art for (a). — [Google Patents](https://patents.google.com/patent/US6580796B1/en)
- **Cirrus Logic WO 01/82287**, published 2001-11-01. A chirp-generating FIR whose coefficients come from measured spring responses, then an allpass and a delay with feedback; also a chirp part mixed with a reverb part. Ceased. This is prior art for (c). — [Google Patents](https://patents.google.com/patent/WO2001082287A2/en)
- **Roland JP 3,935,007 B2**, published 2004-02-19. A dispersion stage of four cascaded allpass filters, then a lowpass whose cutoff follows the attack level, then a comb/delay loop. Lapsed 2016-03-30. This is prior art for (c), including the attack "splash". — [Google Patents](https://patents.google.com/patent/JP3935007B2/en)

### Other patents on digital spring reverb

- I found **no other active patent aimed at a digital spring structure**. The searches covered digital, allpass, dispersive and simulation wording, plus one Japanese query. A Nantong University filing from 2015 was withdrawn. — [CN105336320A](https://patents.google.com/patent/CN105336320A/en)
- The **Abel modal family** could reach a spring built from parallel resonators, because it claims reverberation of a "resonating object" through many parallel mode filters. [CLAIMS READ] — [US 9,805,704](https://patents.google.com/patent/US9805704B1/en), [US 11,049,482](https://patents.google.com/patent/US11049482B1/en), [US 12,770,598](https://patents.google.com/patent/US12770598B1/en)

### Build recommendation [INFERENCE]

- Use only the first branch of the dispersion curve, from zero up to the transition frequency. Echo k arrives at (2k+1) times the one-way group delay. Roll off smoothly above that frequency and add no second series.
- Two or three springs in parallel are fine, each with its own single series. The convolution version is safest here, because it has no waveguide sections that could be called "different modes".
- Make later echoes smear with generic diffusion that grows with k. Do not add sub-echoes spaced by a second travel time.
- For brightness above the transition frequency use the ordinary diffuse tail or EQ, not a second spring wave.
- For a "kick" effect, send a noise burst through the same response. Do not model a transverse or longitudinal wave.
- Dropping the wideband series costs some realism, but it is at least 30 dB weaker than the main one. — [Parker 2011](https://acris.aalto.fi/ws/portalfiles/portal/13004391/art_10.1155_2011_646134.pdf)

---

## 2. Density without modulation

### Finding that concerns v0.3.0: where the output is taken

- **US 8,345,887 B1**, "Computationally efficient synthetic reverberation", Sony Computer Entertainment America. Filed 2007-02-23, extended by 1,285 days. [CLAIMS READ] — [USPTO PDF](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/8345887)
- Expiry **2030-08-31** [COMPUTED]. Listed as active [INDEX]; I did not see fee records. — [Google Patents](https://patents.google.com/patent/US8345887)
- The independent claims (1, 9, 15) describe an ordinary FDN: delay lines, a matrix transform, and the results mixed back with the input. The distinguishing element is that "a subset of elements" of the matrix output becomes the multi-channel reverb. Dependent claims name Hadamard, 16×16 Hadamard and the fast Walsh-Hadamard transform.
- **Our code.** `updateGainVectors()` sets the output gains to rows n/2+1 and n/2+2 of the same Hadamard matrix that drives the feedback. The output is therefore equal to two entries of that matrix product. I checked it numerically for 4, 8, 16 and 32 lines: the difference is rounding error (about 1e-16).
  - v0.3.0: `Source/DSP/Reverb/FDN/FeedbackDelayNetwork.cpp`, lines 86–87 and 209–210.
  - The v0.4 working tree (read on 2026-12-21) uses the same rows. With scattering on, the output equals two entries of the first Hadamard stage, and with several slopes it equals a sum of single entries, one per group. More than one output tap per line breaks the identity.
  - Householder mode is not affected.
- [INFERENCE] As I read it, Hadamard mode matches claim 1 in effect, even though we compute the output as a separate sum. I rate this **high until changed, low after**.

**Fix [INFERENCE, tested numerically].** Multiply both output rows by one fixed sign pattern, separately for each group of lines. Left and right stay orthogonal and keep their level, and each output becomes a mix of *all* the matrix outputs.

- 4 lines: `+---`
- 8 lines: `+-------`
- 16 lines: `---+--+-+++---+-`
- 32 lines: `-+++++++-+-++++-++-+---++-++++--`

The largest weight of any single matrix output drops from 1.00 to 0.50, 0.75, 0.25 and 0.31 respectively, with none unused. The output signal will change slightly, so reference renders need a new baseline. Apply the same rule to every Hadamard stage inside a scattering matrix.

### Scattering, delays inside the matrix, time-varying matrices: free

- **Paranjpe, US 2002/0067836 A1**, published 2002-06-06, describes both ideas. — [USPTO PDF](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/20020067836)
  - A unitary feedback matrix whose entries are gains *with delays*, built from 2×2 blocks and extended to 4×4, 6×6 and 8×8.
  - Cosine/sine coefficients whose angle changes over time while the matrix stays unitary, to reduce coloration.
  - I found no granted patent from it. One would have reached 20 years from filing on 2021-08-07, before any adjustment.
- Time-varying FDNs were also published by Frenette (thesis, 2000), Paranjpe (AES, 2001) and Choi et al. (AES, 2005), all listed as references on the Neunaber patent. — [US 8,204,240 front page](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/8204240)
- Väänänen et al. had already put allpass filters inside the delay loops for faster density, as described in a 1998 paper. — [Piirilä, Lokki, Välimäki, DAFx-98](https://users.aalto.fi/~ktlokki/Publs/paper100.pdf)
- **No Schlecht, Habets or Fraunhofer filing on scattering or time-varying matrices turned up.** An inventor search for Schlecht gave four audio filings, none of them on these topics. — [the query](https://patents.google.com/?inventor=Sebastian+Schlecht)
  - The closest, **US 9,961,473 B2**, needs FDN taps that switch with the position of a virtual source or with its reflection characteristic. [CLAIMS READ] — [USPTO PDF](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/9961473)

### Neighbouring FDN patents (stay clear of the specific arrangement)

- **US 8,908,875 B2**, scattering delay network. Every independent claim needs junctions on the walls of a virtual room, each linked to all the others, plus source and receiver nodes. Our matrix has none of that. [CLAIMS READ] — [USPTO PDF](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/8908875)
- **US 8,204,240 B2** (Neunaber). A Householder-style network in which one line gets no direct input and feeds the output. Relevant only if Householder mode were wired that way. [CLAIMS READ] — [USPTO PDF](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/8204240)
- **US 10,043,509 B2 and US 9,747,888 B2** (Fraunhofer). Different loop delays for different frequency sub-bands, each with a tapped delay line. We stay outside while the FDN runs full-band. Do not split bands into loops with different delays. [CLAIMS READ] — [10,043,509](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/10043509), [9,747,888](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/9747888)
- **CN105916095A**. Picks the delay set with the highest spectral flatness, under limits on total length, coprimality and longest/shortest ratio. [INDEX] — [Google Patents](https://patents.google.com/patent/CN105916095A/en). [INFERENCE] China only. Rank our delay sets by another measure, such as the autocorrelation of the compensated tail.

### Velvet noise

- I found no active patent on a velvet-noise reverberator or diffuser as such.
- The closest claim was **US 8,041,045 B2** (Burwen): a tapped delay line whose gains have mixed polarity, summed with the dry signal, which describes a velvet-noise FIR. [CLAIMS READ] — [USPTO PDF](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/8041045). It **lapsed on 2023-11-20** for unpaid fees [INDEX], so it now helps us as prior art. — [Google Patents](https://patents.google.com/patent/US8041045B2/en)
- Recent applications that mention velvet noise claim something else [CLAIMS READ]: headphone rendering tied to microphones ([Sonos](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/20260238955)), binaural externalization ([Virtuel Works](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/20260164211)), and looped IR partitions ([Microsoft](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/20250338077), see section 6).

---

## 3. Multi-slope decays

- I found **no patent on grouped or coupled FDNs**. The work of Das, Abel and Canfield-Dafilou appeared only as papers. — [DAFx-20](https://dafx.de/paper-archive/details/Q6ywQiLZJOJ_M741fIj3eQ)
- Older publications on non-exponential and two-stage decay:
  - Piirilä, Lokki and Välimäki, 1998. — [paper](https://users.aalto.fi/~ktlokki/Publs/paper100.pdf)
  - Lee and Abel, 2010: parallel comb filters give two decay rates, series combs delay the onset. — [CCRMA project page](https://ccrma.stanford.edu/~keunsup/earlypart_control.html)
- I found no patent on fitting a user-drawn decay curve with a sum of exponentials.
- **Limit.** US 11,087,733 covers fitting mode parameters through Hankel matrices built from an impulse response. [CLAIMS READ] — [Google Patents](https://patents.google.com/patent/US11087733B1/en). [INFERENCE] Fit the drawn curve with non-negative least squares on a fixed set of decay times, and realize it with FDN groups rather than mode filters.

---

## 4. Shimmer

- I found **no active patent on a pitch shifter inside an FDN or convolution feedback path**, after five searches with different wording.
- The nearest active claim is **US 10,019,980 B1** (Abel, to 2036-07-01): pitch shifting inside a bank of mode filters, by using one frequency to demodulate and another to remodulate each mode. [CLAIMS READ] — [Google Patents](https://patents.google.com/patent/US10019980B1/en). A delay-line shifter in our loop does not do that.
- Prior practice is old and public:
  - the octave shifter plus long reverb in a feedback loop, traced to Eno and Lanois in 1983–84, described in a 2010 post (search snippet only, the site refuses automated reading). — [Valhalla DSP](https://valhalladsp.com/2010/05/11/enolanois-shimmer-sound-how-it-is-made/)
  - the Eventide H3000, with per-voice pitch, delay and feedback, reviewed in January 1989 (search snippet only). — [RAP Magazine](https://www.rapmag.com/a/89/jan89/eventide-h3000-ultra-harmonizer-review)
- [INFERENCE] Use our own two-grain delay-line shifter. Keep "Eno", "Lanois", "ShimmerVerb" and other product names out of preset names.

---

## 5. Reverse delay, IR morphing, freeze, tail-resonance detection

### Reverse delay

- **US 9,899,013 B1**, EarthQuaker Devices and Pittsburgh Digital. Filed 2017-03-28, no term extension. [CLAIMS READ] — [USPTO PDF](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/9899013). Listed active to **2037-03-28** [INDEX], fee records not seen. — [Google Patents](https://patents.google.com/patent/US9899013B1/en)
  - Claim 1 needs one main buffer that holds a forward segment plus two reverse segments. Both reverse segments are shorter than the forward one and overlap it, and they overlap each other.
  - Claim 14 adds a forward/reverse switch and sets the reverse segments to about half the forward length.
  - Claim 25 covers instant switching to reverse and a switch back at the end of a half-buffer.
- [INFERENCE] The obvious way to add reverse to `DelayEngine`, two overlapping backward read heads on the same ring buffer, would match claim 1.
- **Free structure:** US 5,245,663 (filed 1992, term over). Two separate memories: one fills while the other plays backwards, then they swap. — [USPTO PDF](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/5245663)
- Also free: US 6,479,740 (filed 2001, term over), reversing each note after its end is detected. — [USPTO PDF](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/6479740). US 10,224,014, chains of reversed fragments, is listed as lapsed for fees [INDEX]. — [Google Patents](https://patents.google.com/patent/US10224014)
- [INFERENCE] **Build:** a separate reverse module with its own two memories and a short crossfade. The forward delay keeps its own buffer. Crossfade the two *outputs* when the user changes mode.

### IR morphing

- **US 8,644,520 B2** (Lockheed Martin). Expiry 2032-01-25; listed active, but a fee reminder was sent on 2025-09-22 and no payment showed up [INDEX]. — [Google Patents](https://patents.google.com/patent/US8644520B2/en)
- Its independent claims need responses taken at two locations or listener configurations of a simulated space. Claims 1, 7 and 13 also match early-reflection points in both and interpolate between them. Claim 12 crossfades the late part for the current listener location. [CLAIMS READ] — [USPTO PDF](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/8644520)
- [INFERENCE] Morphing two arbitrary responses by band-wise energy envelopes is outside. Do not match or slide individual early reflections, and do not present the control as moving the listener between two positions.

### Freeze and infinite

- I found no patent on a frozen tail, an infinite mode with an energy governor, or a limiter inside the reverb loop.
- For a spectral freeze, US 2008/0085008 A1 describes holding one spectral frame as already known in its time. Status not verified. [INDEX] — [Google Patents](https://patents.google.com/patent/US20080085008A1/en)

### Tail-resonance detection while the input is silent

- The "howl detection" document from our earlier notes is now **US 12,658,870 B2** (Nuance Hearing, granted 2026-06-16). Its claims need microphones, a speaker, and a test for components spaced by a constant frequency difference. It does not touch us. [CLAIMS READ] — [USPTO PDF](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/12658870)
- [INFERENCE] Keep our detector based on level, persistence and prominence of single peaks. Do not add an "evenly spaced peaks" test.

---

## 6. Side findings for other v0.4 items

- **Tail onset.** Nokia's US 2024/0379089 A1 (filed 2024-05-03) claims a parallel delay-plus-gain "control line" that cancels the first late-reverb echoes so they do not clash with early reflections. The claims are as published and may change; current status not verified. [CLAIMS READ] — [USPTO PDF](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/20240379089). [INFERENCE] Correct the onset through delay lengths, pre-delay and input diffusion instead.
- **Lighter convolution for long responses.** Microsoft's US 2025/0338077 A1 claims splitting an impulse response into partitions and looping each one through its own recursive decay filter. Published 2025-10-30, current status not verified. [CLAIMS READ] — [USPTO PDF](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/20250338077). [INFERENCE] Use larger late partitions or lower-rate late bands. Our hybrid mode (short convolution plus an FDN tail) is a different structure.
- **Hybrid with modes.** US 11,488,574 and US 12,087,267 claim a modal processor in parallel with a short convolver. Our hybrid uses an FDN, so it is outside. [CLAIMS READ] — [US 11,488,574](https://patents.google.com/patent/US11488574B2/en), [US 12,087,267](https://patents.google.com/patent/US12087267B2/en)

---

## 7. Table

| Patent | Holder | Status / expiry | What it covers | Which of our designs it touches | Risk |
|---|---|---|---|---|---|
| [US 8,391,504 B1](https://patents.google.com/patent/US8391504B1/en) | Universal Audio | Active, 2031-11-05; fees complete; US only | Digital spring model with two or more propagation modes | Spring | **High** with two chirp series; **low** with one |
| [US 8,345,887 B1](https://patents.google.com/patent/US8345887) | Sony (filed by Sony Computer Entertainment America) | Active [INDEX]; 2030-08-31 [COMPUTED] | FDN whose reverb output is a subset of the matrix outputs | Output rows in v0.3.0 and in the v0.4 tree | **High** until changed; low after |
| [US 9,899,013 B1](https://patents.google.com/patent/US9899013B1/en) | EarthQuaker Devices, Pittsburgh Digital | Active [INDEX], 2037-03-28 | One buffer with a forward and two overlapping reverse segments | Reverse delay | **High** on a shared buffer; low with two separate memories |
| [US 9,805,704](https://patents.google.com/patent/US9805704B1/en), [10,262,645](https://patents.google.com/patent/US10262645B1/en), [10,825,443](https://patents.google.com/patent/US10825443B2/en), [11,049,482](https://patents.google.com/patent/US11049482B1/en), [11,087,733](https://patents.google.com/patent/US11087733B1/en), [11,488,574](https://patents.google.com/patent/US11488574B2/en), [12,087,267](https://patents.google.com/patent/US12087267B2/en) | Jonathan S. Abel | Active, 2034-12-02 | Reverb as parallel mode filters; fitting them; modal plus short convolution | Only a modal bank (spring, multi-slope) | Low as planned; **high** if we built a modal bank |
| [US 12,770,598 B1](https://patents.google.com/patent/US12770598B1/en) | Jonathan S. Abel | Active, 2035-09-28; granted October 2026 | Very broad claims on configuring mode filters for a reverb | Same | Low as planned; **high** for a modal bank |
| [US 10,019,980 B1](https://patents.google.com/patent/US10019980B1/en) | Jonathan S. Abel | Active, 2036-07-01 | Pitch shift, gating, distortion inside mode filters | Shimmer, only if modal | Low |
| [US 8,204,240 B2](https://patents.google.com/patent/US8204240) | Brian C. Neunaber | Active [INDEX], 2031-04-06 | Householder-style network, one line without input that feeds the output | Householder option | Low |
| [US 8,908,875 B2](https://patents.google.com/patent/US8908875) | King's College London; 2018 transfer to the inventors | Active [INDEX], 2032-11-28 | Delay network joining points on the walls of a virtual room | Scattering, early reflections | Low |
| [US 10,043,509 B2](https://patents.google.com/patent/US10043509), [9,747,888 B2](https://patents.google.com/patent/US9747888) | Fraunhofer | Active [INDEX]; 2030-10-06 seen for 10,043,509 | Sub-band loops with different delays and tapped lines | Per-band decay, velvet taps | Low while full-band |
| [US 9,961,473 B2](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/9961473) | Fraunhofer (Schlecht, Habets and others) | Status not checked; 2035-10-29 [COMPUTED] | FDN taps switched by virtual source position | Early reflections fed from the FDN | Low |
| [US 8,644,520 B2](https://patents.google.com/patent/US8644520B2/en) | Lockheed Martin | Listed active, 2032-01-25; last fee not confirmed | Morphing responses of two simulated positions by matching early reflections | IR morphing | Low with envelope morphing |
| [US 12,658,870 B2](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/12658870) | Nuance Hearing | Granted 2026-06-16; 2044-12-11 [COMPUTED] | Howl detection with microphones and speaker | Tail-resonance detection | Low |
| [US 2024/0379089 A1](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/20240379089) | Nokia Technologies | Application; status not verified | Cancelling the first late echoes with a parallel line | Tail onset | Unknown; avoid that method |
| [US 2025/0338077 A1](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/20250338077) | Microsoft | Application; status not verified | Looping IR partitions with recursive filters | Lighter convolution | Unknown; avoid that method |
| [CN105916095A](https://patents.google.com/patent/CN105916095A/en) | Not verified | Listed granted [INDEX]; priority 2016-05-31 | Choosing FDN delays by spectral flatness | Offline tuning of delays | Low (China) |
| [WO 2024/190172](https://patents.google.com/patent/WO2024190172A1), [WO 2025/120910](https://patents.google.com/patent/WO2025120910A1) | Sony Group | International applications, priority 2023; **claims not read** | Reverb processing that matched an FDN-scattering search | FDN matrix | **Unknown** |
| [US 12,308,011 B2](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/12308011) | Magic Leap | Granted 2025-05-20; status not checked | Reverb level normalization on a wearable head device | Level compensation | Low |
| [US 8,041,045 B2](https://patents.google.com/patent/US8041045B2/en) | Richard S. Burwen Living Trust | Lapsed 2023-11-20 [INDEX] | Tapped delay line with mixed-polarity gains | Velvet-noise FIR | Low; now prior art |
| [US 2002/0067836 A1](https://patents.google.com/patent/US20020067836A1/en) | Shreyas Paranjpe / Parthus | 2002 application; no grant found | Unitary matrix with delays, coefficients varying over time | Scattering, rotation | Low; prior art in our favour |
| [US 6,580,796 B1](https://patents.google.com/patent/US6580796B1/en), [WO 01/82287](https://patents.google.com/patent/WO2001082287A2/en), [JP 3,935,007 B2](https://patents.google.com/patent/JP3935007B2/en) | Yamaha; Cirrus Logic; Roland | Lapsed 2015; ceased; lapsed 2016 | Digital spring reverbs with allpass loops or chirp FIR plus loop | Spring (a) and (c) | Low; prior art |
| [US 5,245,663](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/5245663), [US 6,479,740](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/6479740) | Omar Green; Schwartz and Hohl | 20 years from filing passed (2012, 2021) | Two alternating memories; per-note reversal | Reverse delay | Low; free to use |

---

## 8. What was not verified

- **Google Patents blocked this network** after about 80 scripted requests ("automated queries" page). I stopped there. Status and dates tagged [INDEX] come from search-index copies of those pages, so recheck them by hand: US 8,345,887, 9,899,013, 8,644,520, 10,043,509, 8,204,240, 8,908,875.
- **Maintenance fees** were seen only for US 8,391,504, the Abel family and US 8,204,240.
- **Prosecution history of US 8,391,504.** USPTO Patent Center refused access. It would show whether the "more than one mode" limit was added to get past Yamaha's patent, which would strengthen the single-series position. This is the most useful thing to ask a patent attorney.
- **Sony Group WO 2024/190172 and WO 2025/120910.** WIPO refused access and I found no US counterpart. The 2002 and 2020 publications on delay matrices predate both.
- **Coverage.** The searches were mostly US and English, with one Japanese query. No systematic search of the European, Japanese or Chinese registers.
- **Not opened:** Dolby's family on binaural rendering with an FDN ([example](https://patents.google.com/patent/CA3043057A1/en)) and Fraunhofer's filings on spatially extended sound sources. Their titles concern headphone or object rendering.
- **2006 AES paper by the same inventors.** Only the abstract was seen, through a search snippet. It reports several dispersive modes with coupling. — [AES 6954](https://aes.org/publications/elibrary-page/?id=13788)
- "No patent found" means these searches found none. It does not prove that none exists.
