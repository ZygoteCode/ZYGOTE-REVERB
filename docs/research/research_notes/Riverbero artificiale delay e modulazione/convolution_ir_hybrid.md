# Convolution reverberation, IR processing and hybrid convolution/algorithmic reverb (research notes for ZYGOTE REVERB)

Research date: 2026-12-20. Scope: IR acquisition and preprocessing, partitioned convolution, channel configurations (mono, stereo, true stereo, multichannel), IR analysis, IR morphing, hybrid reverberation, licensing (IR collections, hardware-unit IRs, FFT libraries, relevant patents), and design implications for a C++20/JUCE VST3.

**Access limitations (read before relying on these notes).** I could not read these primary sources in full during this session:
- Wefers' thesis PDF (the text extraction came back empty).
- Wefers & Vorländer DAFx-11 (the dafx.de server timed out twice).
- Farina 2000 PDF (the unipr.it server timed out).
- Kearney et al. EUSIPCO 2009 (the request timed out).
- The gnu.org AGPL text (timed out).
- openair.hosted.york.ac.uk (expired TLS certificate).
- echothief.com (fetch blocked).

Where a claim rests on a search-engine snippet or abstract and not on the fetched document, the bullet says "(abstract/snippet)". "Not re-verified" marks a standard result that I know but could not check against the primary text in this session. Verify those before implementing.

Labels used: [ESTABLISHED] = textbook-level result; [PAPER: source]; [VENDOR DOC] = vendor documentation or vendor source code; [LICENSE: source]; [HYPOTHESIS] = my inference or derivation, not from a source; [LORE] = forum or anecdotal.

---

## 1. IR acquisition and preprocessing (ESS vs MLS, deconvolution, onset/alignment, trimming, normalization, noise floor and truncation, dynamic range)

### Takeaway
The exponential sine sweep (ESS) is the preferred capture method in quiet conditions: deconvolution separates harmonic distortion from the linear IR along the time axis. MLS/IRS can be more accurate in non-white background noise. For a plugin, the preprocessing chain that matters is: onset detection (keep inter-channel offsets), noise-floor estimation and truncation (Lundeby-type), a fade at the truncation point, and a deliberate normalization policy. JUCE's built-in choices (absolute −80 dB trim, energy normalization to 0.125) are fixed and simple.

### Cited Findings
- [PAPER: Farina 2000] Farina's swept-sine method targets weakly nonlinear, approximately time-invariant systems. Deconvolving an exponentially swept sine gives the linear IR and a separate IR for each harmonic-distortion order at the same time. Published as AES 108th Convention, Paris, 19–22 Feb 2000, Paper 5093 (abstract/snippet) — [AES e-lib 10211](https://aes2.org/publications/elibrary-page/?id=10211).
- [PAPER: Farina 2000] Motivation (abstract/snippet): distortion in MLS measurements creates spurious peaks. ESS distortion products are separable in time — [AES e-lib 10211](https://aes2.org/publications/elibrary-page/?id=10211).
- [PAPER: Farina 2007] Follow-up paper: "Advancements in Impulse Response Measurements by Sine Sweeps", AES 122nd Convention, Paper 7121, 2007. It appeared in search results only; I did not get a direct link or read it.
- [ESTABLISHED; not re-verified, from Farina 2000] ESS definitions:
  - Sweep: x(t) = sin[(ω1·T/ln(ω2/ω1))·(e^{(t/T)·ln(ω2/ω1)} − 1)].
  - Inverse filter: the time-reversed sweep with an amplitude envelope falling 6 dB per octave. This compensates the sweep's pink (constant energy per octave) spectrum.
  - The k-th harmonic IR appears Δt_k = T·ln(k)/ln(ω2/ω1) before the linear IR, so a time window can remove it.
  - Bibliographic reference: A. Farina, "Simultaneous measurement of impulse response and distortion with a swept-sine technique", AES 108th Conv., Preprint 5093, 2000 — [AES e-lib 10211](https://aes2.org/publications/elibrary-page/?id=10211).
- [PAPER: Stan, Embrechts & Archambeau 2002] The paper compares MLS, IRS, time-stretched pulses and sine sweeps. Per the abstract, MLS and IRS seem more accurate under non-white noise, and the logarithmic sine sweep seems most appropriate in quiet environments. JAES 50(4):249–262 (abstract) — [AES e-lib 11083](https://www.aes.org/e-lib/browse.cfm?elib=11083); [ORBi](https://orbi.uliege.be/handle/2268/34825).
- [PAPER: DTU project] Sweeps reduce distortion compared with MLS/IRS. However, they do not reject every distortion artefact from the causal part of the IR (snippet) — [DTU Orbit project page](https://orbit.dtu.dk/en/projects/methods-of-measuring-impulse-responses-in-architectural-acoustics/).
- [PAPER: Lundeby et al. 1995] Different analysers give systematically different room-acoustic parameters. The causes are windowing, filtering, reverse-time integration and noise compensation. A. Lundeby, T. E. Vigran, H. Bietz, M. Vorländer, "Uncertainties of measurements in room acoustics", Acustica 81(4):344–355, 1995 (abstract) — [index record](https://acnpsearch.tweb-dev.unibo.it/singlejournalindex/30078395).
- [PAPER: secondary description of Lundeby] The method truncates where the main decay meets the noise floor (the "intersection time"). It then adds a correction term for the truncated energy, assuming exponential decay. At the truncation point, signal and noise energy are equal — [MDPI Buildings 12(5):697](https://mdpi.com/2075-5309/12/5/697).
- [VENDOR DOC: pyrato] pyrato has two related functions. One is a truncated Schroeder integration that stops at the noise intersection, with noise estimated by Lundeby's algorithm. The other is `energy_decay_curve_lundeby`, which adds a truncation-correction term — [pyrato edc source docs](https://pyrato.readthedocs.io/en/latest/_modules/pyrato/edc.html); [pyfar gallery](https://pyfar-gallery.readthedocs.io/en/main/gallery/interactive/pyrato_introduction.html).
- [PAPER: ICA 2013] Chu, Lundeby and Hirata are grouped together as noise-compensation methods for decay analysis (snippet) — [271-ICA2013.pdf](https://angelofarina.it/Public/papers/271-ICA2013.pdf).
- [VENDOR DOC: JUCE source] JUCE `dsp::Convolution` preprocessing:
  - Trim: removes leading and trailing samples whose absolute value is below −80 dB (`Decibels::decibelsToGain(-80.0f)`). It cuts at the minimum offset across channels, so no channel loses audio that another needs. An all-silent IR becomes a single sample.
  - Normalise: target = `0.125f / sqrt(sumSquared)`, where sumSquared is the largest per-channel energy. If that energy is below 1e-8, the factor is 1.0.
  - Without normalisation: the IR is scaled by originalSampleRate/processSampleRate.
  - Resampling: uses `ResamplingAudioSource`.
  - Source: [juce_Convolution.cpp](https://raw.githubusercontent.com/juce-framework/JUCE/master/modules/juce_dsp/frequency/juce_Convolution.cpp).
- [VENDOR DOC: JUCE docs] `loadImpulseResponse` takes `Stereo`, `Trim` and `Normalise` flags (Normalise defaults to yes for the file and memory overloads) and a target `size` (0 keeps the original length). Any format JUCE can read is accepted and resampled — [JUCE dsp::Convolution docs](https://docs.juce.com/master/classdsp_1_1Convolution.html).

### Inferences
- [HYPOTHESIS] If ZYGOTE REVERB ever adds an IR capture tool, ESS should be the default and MLS an option for noisy venues. This follows Stan et al. 2002 and the DTU caveat.
- [HYPOTHESIS] JUCE's −80 dB trim threshold is absolute (dBFS), not relative to the IR peak. A quiet IR can therefore lose real early content, and a noisy IR may not be trimmed at all. ZYGOTE should detect onsets relative to the peak, take the minimum across channels to keep inter-channel delays (as JUCE does), and offer user offset and pre-delay controls.
- [HYPOTHESIS] The noise floor in a measured IR, once convolved, becomes a noise tail whose level follows the input level. Truncating at the Lundeby intersection time and applying a short fade (for example half-Hann) avoids an audible noise "shelf". The estimated noise floor and decay range should be shown in the UI, so users see when T30 cannot be estimated.
- [HYPOTHESIS] Energy normalization, as in JUCE, keeps the wet level roughly comparable across IRs of different peak-to-energy ratio. Peak normalization does not. ZYGOTE should store the applied gain so analysis results stay in absolute terms, and offer energy (default), peak, and none.

### Gaps
- I could not re-check Farina's formulas against the PDF (server timeout). Rébillat et al.'s 2010 proof was mentioned in a snippet without a full citation.
- The ISO 3382-1 onset criterion (commonly cited as the point where the IR first rises 20 dB below its peak) is unverified; the standard text was not retrieved.
- Lundeby's exact iteration parameters (interval lengths, dB margins above noise, number of iterations) are unverified; the 1995 paper was not read.
- Minimum dynamic-range requirements for EDT/T20/T30 evaluation (ISO 3382) are unverified.
- Müller & Massarani, "Transfer-function measurement with sweeps" (JAES 2001) is relevant but was not retrieved.

---

## 2. Partitioned convolution (UPOLS and FDL, OLA vs OLS, non-uniform partitions, cost, latency, zero-latency schemes, time distribution, multithreading, JUCE)

### Takeaway
Uniformly partitioned overlap-save (UPOLS) with a frequency-domain delay line (FDL) is the standard building block. Its cost per sample is dominated by complex multiply-accumulates, which scale with N/B, so small partitions for long IRs are expensive. Non-uniform partitioning keeps a small (or direct-form) head for low latency and uses larger partitions later in the IR. The two key patents (Lake/McGrath on low-latency partitioned filtering, Garcia/Microsoft on optimal partitions with FDLs) are listed by Google Patents as expired. JUCE's `dsp::Convolution` has two stages (head plus one uniform tail), at most 2 channels, a fixed 50 ms crossfade on IR swap, and background IR preparation.

### Cited Findings
- [PAPER: Gardner 1995] Gardner combines direct-form and block-FFT processing into a zero-delay convolver that performs significantly better than direct-form methods (abstract). W. G. Gardner, "Efficient convolution without input-output delay", JAES 43(3):127–136, March 1995; earlier AES 97th Convention (Nov 1994), Paper 3897 — [AES e-lib 7957](https://www.aes.org/e-lib/browse.cfm?elib=7957); [AES e-lib 6335](https://www.aes.org/e-lib/browse.cfm?elib=6335).
- [LICENSE: Google Patents] US 5,502,747 (David S. McGrath, Lake DSP; now listed under Dolby Laboratories Licensing Corp).
  - Title: "Method and apparatus for filtering an electronic environment with improved accuracy and efficiency and short flow-through delay".
  - Dates: priority 1992-07-07, filed 1993-07-07, granted 1996-03-26.
  - Status: listed as "Expired – Lifetime", anticipated expiration 2013-07-07. Google notes the status is an assumption, not a legal conclusion.
  - Content: a long filter is built from parallel component filters with different delays. Latency equals the smallest component latency. The lowest-latency component is a time-domain FIR and longer components use FFT convolution. Each component's length matches the delay of the next, and groups share a transform length (examples use 64- and 256-point FFTs).
  - Source: [US5502747A](https://patents.google.com/patent/US5502747A/en).
- [PAPER: Garcia 2002] Given an input/output delay and a filter length, Garcia's algorithm finds the non-uniform partition with the lowest convolution cost. It extends to several parallel long convolutions (for example multi-source 3-D audio) that share one partition. G. García, "Optimal filter partition for efficient convolution with short input/output delay", AES 113th Convention, Los Angeles, Oct 2002, Paper 5660 (abstract) — [AES e-lib 11275](https://www.aes.org/e-lib/browse.cfm?elib=11275).
- [LICENSE: Google Patents] US 6,625,629 B1 (Guillermo Garcia; Microsoft, by assignment from SGI).
  - Dates: filed and priority 2000-05-23, granted 2003-09-23.
  - Status: listed as "Expired – Lifetime", anticipated expiration 2020-05-23 (Google's assumption).
  - Content: the IR is partitioned into blocks transformed by FFT; spectra are multiplied, overlap-added and inverse-transformed; the aim is low latency at minimal cost using frequency-domain delay lines and a dynamic-programming search for the optimal partition.
  - Source: [US6625629B1](https://patents.google.com/patent/US6625629B1/en).
- [LORE] A 2007 coreaudio-api mailing-list post says Gardner's technique was patented under number 6,625,629. That number is Garcia's 2000 patent, not Gardner's, so the attribution is doubtful — [Apple list post](https://lists.apple.com/archives/coreaudio-api/2007/Feb/msg00014.html).
- [LORE] A music-dsp post argues that the block-accumulation (FDL) idea in Garcia's paper already appeared in Kulp's 1988 AES paper. This is one commenter's view, and I did not verify the title of Kulp's paper — [Music-DSP post](https://www.angelofarina.it/Public/AES-113/Music-DSP-post.txt).
- [PAPER: arXiv 2509.04390 (2025), following Wefers] UPOLS as described there:
  - Sub-filter length equals the block length (n_k = n_x), giving the minimum FFT size n_f = 2·n_x.
  - Each input block is shifted into a sliding n_f buffer and real-FFT'd. The spectrum enters an FDL of K slots that shifts by one block per input.
  - Each sub-filter spectrum is multiplied with its FDL slot and the products are accumulated. One IFFT follows, and overlap-save keeps only the last n_x samples.
  - Eq. (6): y = Σ_{k=1..K} IFFT(h̄_k ⊙ x̄) ∗ δ[κ − (k−1)·n_k].
  - Unpartitioned FFT convolution needs n_f ≥ n_h + n_x − 1, which forces long latency for long filters.
  - With non-uniform partitions, sub-filter delays must be realised in the time domain.
  - Source: [arXiv 2509.04390v2](https://arxiv.org/html/2509.04390v2).
- [PAPER: arXiv 2509.04390] Benchmarks (Python/numba on CPU, torch/CUDA on GPU, 48 kHz, default n_x = 128, 10 s filters, 32 output channels):
  - GPU: real time with filters up to 20 s; up to 60× faster than their CPU code.
  - CPU (numba, multithreaded): did not reach real time at the default 32-channel setting, but did for 1 output channel.
  - Measured end-to-end latency: 7.13 ms at 64 samples, 12.26 ms at 128, 26.13 ms at 512, 175.70 ms at 4096.
  - These figures describe their Python implementation, not optimized C++ — [arXiv 2509.04390v2](https://arxiv.org/html/2509.04390v2).
- [PAPER: Wefers & Vorländer, DAFx-11] Per the abstract: partitioning filters always helps real-time FIR filtering. A transform size of K = 2B (B = streaming block length) is a good choice, but an optimal FFT size can give a significant speedup for long filters and low latencies. "Optimal filter partitions for real-time FIR filtering using uniformly-partitioned FFT-based convolution in the frequency-domain", Proc. DAFx-11, Paris, 19–23 Sept 2011 — [PDF](https://www.dafx.de/paper-archive/2011/Papers/74_e.pdf) (server timed out for me); [DAFx archive entry](https://dafx.de/paper-archive/details/fWi-8K36aSnULRLT-W7z2A).
- [PAPER: Wefers & Vorländer, AES] "Optimal filter partitions for non-uniformly partitioned convolution" looks at non-uniform partitions for computational efficiency and also for practical realisability, load distribution, and limits on filter adaptation (abstract) — [AES e-lib 16208](https://www.aes.org/e-lib/browse.cfm?elib=16208).
- [PAPER: Wefers thesis] F. Wefers, *Partitioned convolution algorithms for real-time auralization*, RWTH Aachen. Published by Logos Verlag in 2014 as Aachener Beiträge zur Technischen Akustik vol. 20, ISBN 978-3-8325-3943-6; it is often cited as 2015. It treats three classes: uniformly partitioned, non-uniformly partitioned, and unpartitioned filters. An open-access PDF is listed (record 466561), but I could not extract its text — [RWTH record](https://publications.rwth-aachen.de/record/466561/export/hr?ln=en).
- [PAPER: Battenberg & Avizienis, DAFx-11] Real-time non-uniform partitioned convolution on conventional operating systems, scheduled either time-distributed (cooperative) or multithreaded (preemptive). Avizienis's MS thesis says Battenberg built the preemptive version and Avizienis the cooperative one — [DAFx archive](https://dafx.de/paper-archive/details/S8X2gFWs-CsSUhrhJ7KeWQ); [Avizienis MS thesis](https://people.eecs.berkeley.edu/~krste/papers/rimas-ms.pdf).
- [PAPER: Hurchalla 2010] An FFT that spreads processor and memory load across incoming input blocks, so large partitions can be transformed efficiently. Its stated advantage is running in the same thread as the rest of the convolution, which avoids the problems of combining threads. AES 129th Convention, Paper 8257 (abstract) — [AES e-lib 15679](https://www.aes.org/e-lib/browse.cfm?elib=15679).
- [VENDOR DOC: JUCE docs, `dsp::Convolution`]
  - The default is zero latency with a uniform partitioned algorithm. The `NonUniform{requiredHeadSize}` option gives a two-stage non-uniform partitioned convolution.
  - A head of at least 256 samples is recommended for IRs of 4096 samples or more.
  - `Latency{}` requests a fixed latency, which can reduce CPU; the actual latency is at least the requested value.
  - Frequency-domain processing is more efficient than time-domain FIR once the IR is 64 samples or longer.
  - `process()` supports `float` only.
  - `loadImpulseResponse` is wait-free and asynchronous: a new IR becomes active only once fully prepared. `prepare()` makes the latest IR active immediately.
  - Calls must not interleave, so loads must be synchronized with `process()`.
  - Source: [JUCE docs](https://docs.juce.com/master/classdsp_1_1Convolution.html).
- [VENDOR DOC: JUCE source, `juce_Convolution.cpp`]
  - Uniform engine: overlap-add. `fftSize = 2·blockSize` when blockSize > 128, otherwise `4·blockSize`. `numSegments = numSamples/(fftSize − blockSize) + 1`, so small blocks use partitions of 3·blockSize with a 4·blockSize FFT.
  - Head: rounded up to a power of two, minimum 64.
  - Two stages per channel. The head covers min(irLength, headSize) samples, with partition block equal to `maxBufferSize`. The tail is uniform with block `headSize + (isZeroDelay ? 0 : maxBufferSize)`.
  - Latency: 0 in zero-delay mode, otherwise `maxBufferSize = nextPowerOfTwo(max(maxBlockSize, latency))`.
  - IR loading: commands go through a lock-free `AbstractFifo` queue to a `BackgroundMessageQueue` thread, which sleeps 10 ms when idle. The new engine is built under a `std::mutex`. The audio thread picks it up with a `SpinLock` try-lock and never waits.
  - Swap: the old and new engines crossfade over 0.05 s (`smoother.reset(sampleRate, 0.05)`), and the old engine is freed on the background thread. Dry/wet bypass uses the same 0.05 s ramp.
  - Source: [juce_Convolution.cpp](https://raw.githubusercontent.com/juce-framework/JUCE/master/modules/juce_dsp/frequency/juce_Convolution.cpp).
- [PAPER: Carpentier et al. 2014] IRCAM's hybrid reverberator implements its convolution stage as a zero-latency partitioned FFT algorithm adapted from Gardner — [DAFx-14 PDF](https://dafx14.uni-erlangen.de/papers/dafx14_thibaut_carpentier_hybrid_reverberation_proc.pdf).

### Inferences
- [HYPOTHESIS: derived from the UPOLS description above; constants are assumptions] **Cost model per output sample, per input→output path, for one UPOLS segment** (block B, FFT size 2B, K = ⌈L/B⌉ partitions for an IR segment of length L):
  - One real FFT and one real IFFT of size 2B per block: ≈ 2·C_rfft(2B)/B per sample. If C_rfft(M) ≈ c·M·log2 M, this is ≈ 4c·log2(2B), where c depends on the implementation.
  - K·(B+1) complex multiply-accumulates per block at 8 real flops each: ≈ 8·K·(B+1)/B ≈ 8·L/B flops per sample.
  - So the MAC term dominates for long IRs with small partitions, while the FFT term grows only logarithmically.
- [HYPOTHESIS: derived arithmetic] Worked examples, uniform partitioning, 2 s IR at 48 kHz (N = 96,000), MAC term only:

  | B | K | MAC flops/sample | MFLOP/s at 48 kHz |
  |---|---|---|---|
  | 64 | 1500 | ≈ 12,190 | ≈ 585 |
  | 256 | 375 | ≈ 3,010 | ≈ 145 |
  | 1024 | 94 | ≈ 753 | ≈ 36 |
  | 4096 | 24 | ≈ 192 | ≈ 9.2 |

  At B = 4096 the FFT term (≈ 52c flops/sample) is of the same order as the MAC term.
- [HYPOTHESIS: derived timing analysis; verify against Wefers' thesis and Garcia] **Where a segment may start.** Take a segment with block B_s running under a base or host block B0, where B0 divides B_s. Its first partition may start at IR offset:
  - O_s ≥ B_s − B0 if its FFT/MAC/IFFT runs entirely in the callback that completes its input block. This causes a CPU spike every B_s samples.
  - O_s ≥ 2·B_s − B0 if the work is spread over the following B_s/B0 callbacks (time-distributed, as in Hurchalla) or deferred to a worker thread with a deadline of one segment period (as in Battenberg & Avizienis).
  - Choosing O_s = 2·B_s satisfies both rules and keeps FDL indexing aligned.
- [HYPOTHESIS: derived example] **Non-uniform example**, same 2 s IR, zero added latency beyond a 64-sample host block, block size growing ×4 per segment:

  | Segment | Block | IR range | Partitions K |
  |---|---|---|---|
  | 0 | 64 | 0–512 | 8 |
  | 1 | 256 | 512–2048 | 6 |
  | 2 | 1024 | 2048–8192 | 6 |
  | 3 | 4096 | 8192–96,000 | 22 |

  - MAC term ≈ 65 + 48 + 48 + 176 ≈ 337 flops/sample, versus ≈ 12,190 for uniform B = 64.
  - FFT term ≈ 4c·(7+9+11+13) = 160c flops/sample.
  - If c is about 2–2.5, the total is roughly 16–18× lower than uniform B = 64. Real gains depend on SIMD, cache and memory bandwidth, so this must be benchmarked.
- [HYPOTHESIS: derived] Spectral memory for UPOLS with FFT size 2B is about one complex float per IR sample, that is ≈ 8·N bytes per path. A 10 s IR at 48 kHz (N = 480,000) needs ≈ 3.8 MB per path, so true stereo needs ≈ 15.4 MB for IR spectra. The FDLs need a similar amount per input channel (≈ 7.7 MB for two inputs).
- [HYPOTHESIS] JUCE's use of a 4·B FFT (partitions of 3·B) for blocks ≤ 128 matches Wefers' DAFx-11 finding that K = 2B is not optimal for long filters at low latency.
- [HYPOTHESIS; unverified detail] Overlap-add and overlap-save need the same number of FFTs per block. Overlap-save drops the wrapped half of the IFFT output and needs a sliding input buffer; overlap-add zero-pads input blocks and adds the overlapping tails. Wefers' thesis covers both, but I could not read his comparison.
- [HYPOTHESIS] **Real-time trade-offs.**
  - A worker thread (preemptive) makes the result depend on OS scheduling and the DAW's own thread pools. It also needs a synchronous fallback for offline (non-realtime) bounces, where nothing guarantees the worker keeps pace.
  - Time-distributed work in the audio thread (Hurchalla-style) is deterministic and has bounded per-callback cost. It needs more engineering for variable host block sizes.
- [HYPOTHESIS] "Zero latency" in a plugin means no latency beyond the host's own buffering. UPOLS with block equal to the host block achieves this, which is JUCE's head-partition choice. If host blocks vary or are very small (some hosts split blocks for sample-accurate automation), a direct-form FIR head or partial-block processing is needed to keep that guarantee.

### Gaps
- Wefers' explicit cost formulas, validated optimal partitions and measured speedups were not retrieved (thesis text and DAFx-11 PDF unavailable).
- Gardner's exact block-size pattern (often described as each size used twice, doubling: N, N, 2N, 2N, …) and his numeric cost figure are unverified; the paper is paywalled and was not read.
- No quantitative OLA-vs-OLS comparison from a primary source.
- Battenberg & Avizienis' benchmarks were not read.
- US 6,421,697, "Variants on low-latency convolution — smooth updating of filter response using crossfades", appeared in search results; its assignee, dates and status are unverified and need checking.

---

## 3. Mono, stereo, true-stereo (LL, LR, RL, RR) and multichannel IRs

### Takeaway
A stereo IR is two source→mic paths (usually one source, two mics). Per-channel use (L→L, R→R) discards cross-feed, and mono-sum use fixes the apparent source position. True stereo needs four paths, two sources × two mics, so a hard-panned input produces position-dependent reverb. Four-channel file ordering is a convention that differs between tools. JUCE's convolver handles at most 2 channels and has no cross terms.

### Cited Findings
- [VENDOR DOC: Steinberg REVerence] Steinberg's manual (snippet) describes a 4-channel true-stereo file in a fixed channel order, where each channel is one source→mic path (LL = left source to left mic). Loading a 4-channel IR on a stereo track switches the plugin into true-stereo mode automatically. (A direct fetch returned HTTP 403; this is from the search snippet) — [Steinberg help](https://steinberg.help/dorico_plugin_reference/v4/en/_shared/topics/plug_ref/reverence/reverence_true_stereo_r.html).
- [LORE: Gearspace] True stereo gives each input channel its own stereo convolution and sums the results: two stereo IRs, four convolutions, so a hard-panned input yields a stereo result — [Gearspace thread](https://gearspace.com/threads/pseudo-true-stereo-convolution.405462/). The same arrangement (L→LR and R→LR IRs, summed) appears on KVR — [KVR IRDust thread](https://www.kvraudio.com/forum/viewtopic.php?p=6468603).
- [LORE: Steinberg forum] When converting two stereo IRs into one 4-channel file, channel assignment matters and is easy to get wrong — [Steinberg forum](https://forums.steinberg.net/t/unable-to-figure-out-reverence-loading-custom-impulses/618266).
- [VENDOR DOC: ir.lv2] The `convert4chan` utility exists to merge paired L/R stereo IR files into one 4-channel "True Stereo" file — [Ubuntu manpage](https://manpages.ubuntu.com/manpages/jammy/man1/convert4chan.1.html).
- [VENDOR DOC: Unreal Engine] A "True Stereo" option decides whether IR channels are treated as true stereo or as independent per-channel filters — [Epic docs](https://dev.epicgames.com/documentation/unreal-engine/convolution-reverb-in-unreal-engine); [UE 4.26 API bIsImpulseTrueStereo](https://docs.unrealengine.com/4.26/en-US/API/Plugins/Synthesis/FConvolutionReverbInitData/bIsImpulseTrueStereo/index.html).
- [VENDOR DOC via review] Liquidsonics Reverberate 2 has a "True-stereo Simulation" mode that approximates true stereo from an ordinary stereo IR — [Sound On Sound review](https://www.soundonsound.com/reviews/liquidsonics-reverberate-2).
- [VENDOR DOC: JUCE source] JUCE caps IR channels at min(numChannels, stereo ? 2 : 1) and builds one head/tail engine pair per channel. A mono IR is reused for both channels. Input channel i is convolved only with IR channel i, and there is no 4-channel support — [juce_Convolution.cpp](https://raw.githubusercontent.com/juce-framework/JUCE/master/modules/juce_dsp/frequency/juce_Convolution.cpp).
- [VENDOR DOC: University of York] OpenAIR IRs are offered in stereo, B-format and 5.1 — [York OpenAIR project page](https://www.york.ac.uk/physics-engineering-technology/research/communication-technologies/projects/open-acoustic-impulse-response-library/).
- [PAPER: Carpentier et al. 2014] The FDN's N uncorrelated outputs can be summed to mono or spread over loudspeakers to build a diffuse spatial field from a mono IR — [DAFx-14 PDF](https://dafx14.uni-erlangen.de/papers/dafx14_thibaut_carpentier_hybrid_reverberation_proc.pdf).

### Inferences
- [ESTABLISHED: linearity of convolution; notation mine] True stereo: y_L = x_L∗h_LL + x_R∗h_RL and y_R = x_L∗h_LR + x_R∗h_RR, where h_ab is the path from source a to mic b. Per-channel stereo keeps only y_L = x_L∗h_L and y_R = x_R∗h_R. Mono-in/stereo-out uses y_{L,R} = (x_L+x_R)∗h_{L,R}.
- [HYPOTHESIS: derived] In a partitioned true-stereo engine, each input is FFT'd once per segment block and reused for both output paths, and outputs are accumulated in the frequency domain before a single IFFT per output. The cost is 2 FFT + 2 IFFT + 4·K MACs per segment block, against 2 FFT + 2 IFFT + 2·K for per-channel stereo. True stereo roughly doubles only the MAC term.
- [HYPOTHESIS] With JUCE, true stereo means two stereo `Convolution` instances: one fed (L, L) with IR (LL, LR), the other fed (R, R) with IR (RL, RR), then summed. Because each instance loads asynchronously, the two can swap engines on different blocks and briefly produce an inconsistent matrix. A custom engine that swaps all four paths atomically avoids this.
- [HYPOTHESIS] "LR" is ambiguous in the wild (L-source→R-mic or L-in→R-out), and the forum evidence shows order mistakes happen. The loader should show an explicit channel-order selector with a test-tone preview. It should accept a 4-channel WAV (default LL, LR, RL, RR) or two stereo files (L-source pair, R-source pair), as `convert4chan` does.

### Gaps
- The exact channel-order string in the Steinberg manual, and the conventions of Altiverb, Logic Space Designer, Waves IR and Reverberate, are unverified.
- WAVE_FORMAT_EXTENSIBLE channel masks for 4-channel IR files were not researched.
- Decoding B-format/5.1 IRs to stereo or true stereo for a stereo plugin was not researched.

---

## 4. IR analysis (Schroeder integration, per-band decay, EDR, echo density, early/late split, stereo measures, parameters for an algorithmic tail)

### Takeaway
A sound analysis pipeline uses an energy decay relief (EDR), meaning backward-integrated short-time spectra, restricted to the region of exponential decay, to get RT(f) and the initial power spectrum P(f). Normalized echo density (NED) and mixing-time estimators locate the early/late split, but estimators disagree and depend on their window settings. Inter-channel cross-correlation in early and late windows characterizes stereo spread. These quantities are the ones published hybrid systems use to tune an FDN.

### Cited Findings
- [ESTABLISHED] Schroeder backward integration: M. R. Schroeder, "New method of measuring reverberation time", J. Acoust. Soc. Am. 37(3):409–412, 1965 (bibliographic reference; not fetched this session). pyrato implements truncated Schroeder integration with Lundeby-based noise handling — [pyrato edc docs](https://pyrato.readthedocs.io/en/latest/_modules/pyrato/edc.html).
- [ESTABLISHED: J. O. Smith, *Physical Audio Signal Processing*] EDR(t_n, f_k) is the total signal energy remaining after time t_n in the band centred on f_k. It is computed by summing short-time spectral energy backward from the end and generalizes the energy decay curve to many bands. The STFT typically uses a Hann window of about 30–40 ms — [JOS PASP: Energy Decay Relief](https://ccrma.stanford.edu/~jos/pasp/Energy_Decay_Relief.html).
- [PAPER: Jot, Cerveau & Warusfel 1997] A statistical time-frequency model of late reverberation decay, with an analysis procedure that derives a "time-frequency envelope" from a measured IR using the EDR. AES 103rd Convention, New York, 1997 (abstract/snippet) — [AES e-lib 7150](https://secure.aes.org/forum/pubs/conventions/?elib=7150).
- [PAPER: Carpentier, Noisternig & Warusfel 2014]
  - The EDR is computed by backward integration of the IR's short-time Fourier spectrum, and RT(f) is estimated per frequency.
  - Measurement noise biases decay-time estimates, so the analysis is restricted to a frequency-dependent interval where exponential decay holds.
  - Following Jot, the EDR is characterized by RT(f) and an initial power spectrum P(f).
  - The stochastic late-reverb model is valid only above the Schroeder frequency and after the mixing time t_mix.
  - Source: [DAFx-14 PDF](https://dafx14.uni-erlangen.de/papers/dafx14_thibaut_carpentier_hybrid_reverberation_proc.pdf).
- [PAPER: Carpentier et al. 2014, literature review] Many mixing-time estimators exist, and their results depend strongly on estimation parameters such as analysis window size:
  - Polack 1993 (Applied Acoustics 38).
  - Abel & Huang 2006.
  - Hidaka, Yamada & Nakagawa 2007 (JASA 122(1):326–332).
  - Huang & Abel 2007 (AES 123rd).
  - Stewart & Sandler 2007 (DAFx-07).
  - Defrance, Daudet & Polack 2009 (Acta Acustica 95(6)).
  - Defrance & Polack 2010 (Applied Acoustics 71(9):777–792).
  - For perceptual mixing time: Lindau, Kosanke & Weinzierl 2012, JAES 60(11):878–898.
  - Source: [DAFx-14 PDF, refs 26–33](https://dafx14.uni-erlangen.de/papers/dafx14_thibaut_carpentier_hybrid_reverberation_proc.pdf).
- [PAPER: Abel & Huang 2006] Echo density measure: count the samples in a window that lie beyond one standard deviation, and normalize by the count expected for Gaussian noise. The measure is insensitive to equalization and level. Listening tests correlated it with perceived temporal texture. AES 121st Convention, San Francisco, Oct 2006, Paper 6985 (abstract) — [AES e-lib 13819](https://www.aes.org/e-lib/browse.cfm?elib=13819).
- [ESTABLISHED: Gaussian statistics] The expected fraction of Gaussian samples beyond ±1σ is erfc(1/√2) ≈ 0.3173, the normalizing constant implied by that definition. NED = 1 means the window looks Gaussian.
- [PAPER: Huang, Abel, Terasawa, Berger 2008 (via snippet)] Listeners reported breakpoints in echo-pattern character at NED ≈ 0.3 and 0.7. I could not confirm the exact AES entry; candidates are [AES e-lib 14735](https://www.aes.org/e-lib/browse.cfm?elib=14735) and [14221](https://www.aes.org/e-lib/browse.cfm?elib=14221).
- [VENDOR DOC / secondary] IACC definitions, from secondary sources rather than the ISO text:
  - IACC = max|IACF(τ)| over −1 ms < τ < 1 ms.
  - IACC_E uses 0–80 ms and relates to apparent source width; IACC_L uses 80 ms–1 s and relates to listener envelopment.
  - IACC_E3 averages the 500 Hz, 1 kHz and 2 kHz octave bands. BQI = 1 − IACC.
  - ISO 3382-1:2009 lists IACC and the early lateral energy fraction as spatial-impression measures.
  - Sources: [REW help: IACC](https://www.roomeqwizard.com/betahelp/help/html/iacc.html); [Room Acoustics lecture notes, arXiv 2111.01900](https://arxiv.org/pdf/2111.01900); [Barron, IOA proceedings](https://www.ioa.org.uk/system/files/proceedings/m_barron_lateral_fraction_or_cross-correlation_for_spatial_impression.pdf).
- [PAPER: Coggin & Pirkle 2016] Features extracted from a target room IR guide a genetic-algorithm search for FDN reverb parameters, aiming at efficient reverb that perceptually matches convolution with that IR. AES Convention Paper 9666, 2016 (abstract) — [AES e-lib 18470](https://www.aes.org/e-lib/browse.cfm?elib=18470).
- [PAPER: Ibnyahya & Reiss (QMUL)] A genetic algorithm with an MFCC-based cost function fits FDN parameters to room IRs, evaluated on 82 RIRs. The authors note that Coggin's work was not assessed against an IR dataset — [QMUL PDF](https://www.eecs.qmul.ac.uk/~josh/documents/2022/21917.pdf).
- [PAPER: Mezza et al. 2024] A differentiable FDN with learnable delay lines, optimized by backpropagation, replacing gradient-free (GA) fitting — [arXiv 2404.00082](https://arxiv.org/html/2404.00082v2).
- [PAPER: Heise, Hlatky & Loviscach 2009, via Carpentier] Automatic tuning of an algorithmic reverb to mimic a convolution reverb, using the Euclidean distance between MFCC vectors. AES 126th Convention — [DAFx-14 PDF, ref 14](https://dafx14.uni-erlangen.de/papers/dafx14_thibaut_carpentier_hybrid_reverberation_proc.pdf).

### Inferences
- [HYPOTHESIS] For non-binaural stereo IRs (spaced or coincident mics), the same max-|CCF| computation gives an inter-channel correlation in early and late windows. Call it "ICC_E/ICC_L" in the UI and docs, not IACC, which strictly applies to binaural (ear) signals.
- [HYPOTHESIS] A practical t_mix default is the time at which a smoothed NED first stays near 1 (Gaussian-like). It must allow user override, because estimators disagree and depend on window size (Carpentier's review). The window length and threshold need listening validation.
- [HYPOTHESIS] Parameters to export from analysis for the algorithmic side:
  - RT(f) per band (octave or third-octave);
  - P(f) at t_mix;
  - t_mix;
  - pre-delay (onset);
  - the NED curve;
  - ICC_E and ICC_L;
  - noise floor and usable decay range.

### Gaps
- The normative ISO 3382-1 definitions were not retrieved.
- Abel & Huang's exact NED window length and formula details (paper paywalled) are unverified.
- Lindau et al.'s findings on perceptual mixing time were not read.
- Octave filterbank specifications (IEC 61260) were not researched.
- No source found for which band resolution best predicts perceived decay match. Carpentier cites Kahle (1995) that three bands cover the perceptual attributes for a large set of halls, but that finding is about concert-hall quality, not IR matching in general.

---

## 5. IR interpolation and morphing (crossfades, time- vs frequency-domain interpolation, alignment, phase, energy) and documented limits

### Takeaway
Crossfading two convolution outputs is mathematically the same as convolving with a weighted sum of the two IRs. Both reflection patterns are therefore present at once, and similar-but-shifted IRs produce comb filtering. Published interpolation methods align the sparse early reflections (DTW) and treat the diffuse tail statistically, or interpolate magnitudes and rebuild phase. Their documented limits: early reflections only, small spatial displacements, phase not meaningfully interpolable, and modal methods only below the Schroeder frequency.

### Cited Findings
- [ESTABLISHED: linearity] (1−α)·(x∗h_A) + α·(x∗h_B) = x∗[(1−α)h_A + α·h_B]. If h_B ≈ h_A delayed by M samples, the composite is (1−α)·h_A + α·h_A(n−M): a feedforward comb filter with notches spaced fs/M Hz. Feedforward comb definition: J. O. Smith, *Physical Audio Signal Processing*, "Feedforward Comb Filters" — [JOS PASP](https://ccrma.stanford.edu/~jos/pasp/Feedforward_Comb_Filters.html) (standard reference; page not fetched this session).
- [PAPER: Kearney, Masterson, Adams & Boland, EUSIPCO 2009] "Dynamic time warping for acoustic response interpolation: possibilities and limitations" (abstract/snippet):
  - DTW interpolates only the direct sound and early reflections, aligning the sparse reflections in time automatically.
  - The diffuse tail is synthesized separately.
  - The method is evaluated with a simple acoustic model, and its perceptual limitations are reported.
  - Source: [EUSIPCO 2009 PDF](https://new.eurasip.org/Proceedings/Eusipco/Eusipco2009/contents/papers/1569193060.pdf).
- [PAPER: Masterson, Kearney & Boland, AES 2009] Multichannel extension: DTW for synthesizing early reflections and critical-band analysis for decorrelating the diffuse decay (abstract) — [AES e-lib 15188](https://aes2.org/publications/elibrary-page/?id=15188).
- [PAPER: arXiv 2506.11703 (2025)] The assumptions of DTW-style interpolation limit it to small regions within a room, and its effectiveness in real conditions is still to be validated — [arXiv 2506.11703](https://arxiv.org/html/2506.11703v1). Earlier DTW applications interpolated linearly between two IRs — [arXiv 2411.08477](https://arxiv.org/html/2411.08477v1).
- [PAPER: attribution of each excerpt unverified] Search excerpts from the RIR/HRIR interpolation literature describe two families of workarounds. One pre-aligns the IRs. The other interpolates magnitudes, often after minimum-phase conversion to remove excess phase, and then reconstructs phase. The excerpts also say fluctuating excess phase makes measured phase practically useless for interpolation, and that linear interpolation of unaligned IRs smears reflections. Candidate sources: [EURASIP JASMP 2021](https://link.springer.com/article/10.1186/s13636-021-00223-6); [Microsoft Research, combined head and room IR interpolation](https://www.microsoft.com/en-us/research/?p=161768).
- [PAPER: Meta Reality Labs] Modal interpolation of RIRs works at low frequencies. Above the Schroeder frequency the resonances overlap and individual modes cannot be isolated — [Modal-architecture RIR interpolation PDF](https://research.facebook.com/file/194743556140193/Room-Impulse-Response-Interpolation-From-A-Sparse-Set-Of-Measurements-Using-A-Modal-Architecture.pdf).
- [PAPER: Carpentier et al. 2014, survey of products] Convolution reverbs usually expose few controls. Decay time is typically changed by resampling the IR or applying an exponentially decaying gain to its late part, and the early-to-reverb ratio by section gains — [DAFx-14 PDF](https://dafx14.uni-erlangen.de/papers/dafx14_thibaut_carpentier_hybrid_reverberation_proc.pdf).
- [PAPER: Abel, Berners & Greenblatt 2009, via Carpentier] A power-complementary crossfade joins the convolution and FDN sections — [DAFx-14 PDF, ref 11](https://dafx14.uni-erlangen.de/papers/dafx14_thibaut_carpentier_hybrid_reverberation_proc.pdf).

### Inferences
- [ESTABLISHED: energy arithmetic] For uncorrelated signals such as two late tails, linear gains (1−α, α) give energy (1−α)² + α², a 3 dB dip at α = 0.5; equal-power (cos/sin) gains keep energy constant. For identical, aligned (correlated) components, linear gains keep amplitude constant and equal-power gains add up to +3 dB. ZYGOTE should therefore crossfade early (aligned) and late (diffuse) sections with different laws, which needs an early/late split of each IR.
- [HYPOTHESIS] Reverberation time should be interpolated as decay rate (dB/s = 60/RT) per band, not as RT. Interpolating rate gives a linear change in slope.
- [HYPOTHESIS] Any morph between dissimilar spaces is a designed IR, not a physically valid one. The UI and docs should say so plainly.
- [HYPOTHESIS] Energy normalization of intermediate IRs is needed to avoid level dips. Target energy E(α) can be interpolated in dB between E_A and E_B.

### Gaps
- No systematic review of RIR morphing for music reverb was found.
- No published listening-test thresholds for audibility of comb filtering or doubled reflections during IR crossfades were found.
- The limitations section of Kearney et al. 2009 was not read (fetch timed out).
- Morphing features of commercial reverbs were not researched.

---

## 6. Hybrid reverberation (convolution early part plus FDN late part): transition choice, smoothing, decay and spectrum matching

### Takeaway
Published hybrids truncate the measured IR at the mixing time, render the late part with an FDN whose per-band absorption filters are set from RT(f) estimated from the EDR, and match the FDN's initial spectrum to the measured EDR at t_mix. IRCAM does this with a correction filter (Carpentier et al. 2014). Window crossfades that need a rising window at the start of the late part are hard to do in real time. Two published fixes are power-complementary crossfades (Abel et al. 2009) and windows subtracted from the convolution part (Greenblatt et al. 2010). The reported CPU saving (~35%) depends heavily on the case.

### Cited Findings
- [PAPER: Stewart & Murphy 2007] Per the abstract, a hybrid reverberation algorithm combines convolution with filterbank reverberation. The filterbank parameters are derived from the analyzed IR, and quality is reported as comparable to convolution. AES 122nd Convention, Vienna, May 2007, Paper 7021. Author order conflicts: Carpentier's reference list gives "R. Stewart and D. Murphy", while the search summary said the AES record lists Murphy first — [AES e-lib 14006](https://www.aes.org/e-lib/browse.cfm?elib=14006).
- [PAPER: Carpentier et al. 2014, describing Stewart] Stewart's hybrid:
  - uses a 16-channel FDN with per-band RT estimated from the EDR;
  - ignores the FDN's initial spectrum;
  - smooths the crossfade with a Hann window.
  - Carpentier's critique: this crossfade is poorly suited to real time, because the Hann rising edge must be applied at the start of the late reverberation. To IRCAM's knowledge the design had not been built in practice.
  - Source: [DAFx-14 PDF](https://dafx14.uni-erlangen.de/papers/dafx14_thibaut_carpentier_hybrid_reverberation_proc.pdf).
- [PAPER: Stewart & Sandler 2007, via Carpentier] Decay times estimated in only two bands; a 16-channel FDN matched to the original IR at the transition points; no extra spectral shaping. "Real-time panning convolution reverberation", AES 123rd Convention — [DAFx-14 PDF, ref 10](https://dafx14.uni-erlangen.de/papers/dafx14_thibaut_carpentier_hybrid_reverberation_proc.pdf).
- [PAPER: Abel, Berners & Greenblatt 2009, via Carpentier] An EMT 140 plate emulation with a hybrid structure. Spectral decay times are applied to the FDN, a short FIR derived from a minimum-phase version of the IR equalizes the transition region, and the sections are joined with a power-complementary crossfade. AES 127th Convention — [DAFx-14 PDF, ref 11](https://dafx14.uni-erlangen.de/papers/dafx14_thibaut_carpentier_hybrid_reverberation_proc.pdf).
- [PAPER: Greenblatt, Abel & Berners 2010, via Carpentier] An improved window-based crossfade that allows any window shape and length, because the window is subtracted from the convolution part. "A hybrid reverberation crossfading technique", IEEE ICASSP 2010, pp. 429–432 — [DAFx-14 PDF, ref 12](https://dafx14.uni-erlangen.de/papers/dafx14_thibaut_carpentier_hybrid_reverberation_proc.pdf).
- [PAPER: Lee, Bryan & Abel 2010, via Carpentier] "Approximating measured reverberation using a hybrid fixed/switched convolution structure", DAFx-10, Graz. Early reflections by convolution; late reverb by switched convolution, a recursive comb filter convolved with a short noise segment. The transition uses the crossfade technique of Abel et al. 2009 — [DAFx-14 PDF, ref 13](https://dafx14.uni-erlangen.de/papers/dafx14_thibaut_carpentier_hybrid_reverberation_proc.pdf).
- [PAPER: other hybrids, via Carpentier] Primavera et al. 2010–2013 use a Moorer-structure tail with iterative optimization. Holm-Rasmussen, Lehtonen & Välimäki (DAFx-13) use variable-sparsity convolution with sparse FIRs fitted by linear prediction — [DAFx-14 PDF, refs 15–20](https://dafx14.uni-erlangen.de/papers/dafx14_thibaut_carpentier_hybrid_reverberation_proc.pdf).
- [PAPER: Carpentier, Noisternig & Warusfel 2014] "Hybrid reverberation processor with perceptual control", DAFx-14, Erlangen. Structure:
  - The late part comes from the Spat~ FDN: a lossless unitary feedback-matrix prototype plus absorptive IIR filters, with "early", "cluster" and "late reverb" sections and typically 4–16 feedback channels.
  - The IR is truncated to [0, t_mix] and rendered by zero-latency partitioned convolution.
  - Absorption filter per channel i (Eq. 2): 20·log10|g_i(e^{j2πf})| = −60·τ_i/RT(f), where τ_i is the delay length in seconds. Spat~ implements this as a three-band parametric filter, so RT(f) is averaged into three bands.
  - Transition (spectral correction) filter (Eq. 3): correction(f) = √(EDR_h(t_mix, f)/EDR_FDN(t_mix, f)), implemented as a linear-phase filter on the FDN. It gives a continuous time-frequency envelope at t_mix and corrects deviations caused by the FDN's correction filter and air-absorption filters.
  - Modal density (Eq. 4–5): D_m = Σ τ_k must be at least RT0 (≥ 3:1 modal overlap, per Schroeder's criterion) to set the inner delays.
  - EDR analysis runs offline at load time; processing is real time afterwards.
  - Source: [DAFx-14 PDF](https://dafx14.uni-erlangen.de/papers/dafx14_thibaut_carpentier_hybrid_reverberation_proc.pdf).
- [PAPER: Carpentier et al. 2014, results]
  - Case study: a 9 s factory-hall IR from a commercial library, RT0 ≈ 4.5 s, t_mix ≈ 200 ms, N = 8 feedback channels, crossovers at 2.5 and 7 kHz.
  - The energy decay curves agree well. The 2nd-order shelving filters cannot follow RT(f) accurately in the lowest and highest bands.
  - Informal listening found the result indistinguishable from convolution for impulses, percussion, speech and music; the authors say formal tests are needed.
  - CPU: about 35% saving against an optimized real-time convolution, with the caveat that it depends on IR length, t_mix, number of FDN channels and I/O latency.
  - Limitations: three-band shelving per channel does not always model the late reverb well enough, depending on the EDR profile; more bands cost much more CPU; future work is to estimate the original IR's modal density.
  - Source: [DAFx-14 PDF](https://dafx14.uni-erlangen.de/papers/dafx14_thibaut_carpentier_hybrid_reverberation_proc.pdf).
- [PAPER: Kahle 1995, via Carpentier] Controlling reverberation time in three bands covers the full range of perceptual attributes for a large set of concert halls and opera houses (PhD thesis, Université du Maine) — [DAFx-14 PDF, ref 37](https://dafx14.uni-erlangen.de/papers/dafx14_thibaut_carpentier_hybrid_reverberation_proc.pdf).
- [PAPER: Coggin & Pirkle 2016; Ibnyahya & Reiss; Mezza et al. 2024] Alternatives to analytic matching: fitting FDN parameters by GA or gradient descent — see Section 4 sources.

### Inferences
- [HYPOTHESIS] The FDN path is fed through a pre-delay of about t_mix. Any linear-phase correction filter's group delay can be absorbed into that pre-delay, so Carpentier's linear-phase transition filter adds no plugin latency.
- [HYPOTHESIS: my reading of Greenblatt's subtraction approach] For a time-invariant (unmodulated) FDN, its impulse response h_FDN is deterministic and can be computed offline. With a fade-in window w(t) over [t_mix, t_mix+T_x], use a convolution kernel h_conv = (h − h_FDN)·(1 − w). Then h_conv + h_FDN = h·(1−w) + h_FDN·w exactly, without ever windowing the FDN output in real time. This breaks when FDN modulation is on, or after any FDN parameter change until the kernel is recomputed in the background.
- [HYPOTHESIS] Carpentier's three-band limit argues for more attenuation-filter bands in ZYGOTE's FDN (for example a graphic-EQ-style attenuation filter; see the FDN research notes). Accuracy must be checked as per-band RT error against the analyzed IR.

### Gaps
- Stewart & Murphy's full text, Greenblatt et al.'s exact crossfade derivation and Coggin & Pirkle's results were not read (paywalled).
- No formal listening test of hybrid against full convolution was found.
- No published guidance on t_mix choice for music production (as opposed to room acoustics) was found.

---

## 7. Licensing: IR collections, IRs captured from hardware units, FFT libraries (for an AGPL-3.0 plugin that may later be dual-licensed), and relevant patents

### Takeaway
Only IRs with explicit permissive licences (CC BY, CC0, MIT) can be bundled safely, with attribution and per-file verification. This includes some OpenAIR records, the Aachen AIR database and some CC BY 4.0 academic datasets. EchoThief, the MIT IR survey and Voxengo either do not permit bundling or do so only under conditions that rule out a commercial edition. Bundling hardware-unit IRs has no solid legal footing. For FFT, BSD-licensed libraries (PFFFT, pocketfft, KissFFT) or JUCE's own FFT keep both the AGPL and future proprietary paths open. FFTW (GPL) and Intel IPP (proprietary ISSL) each complicate one of the two paths.

### Cited Findings: IR collections
- [LICENSE: OpenAIR] Most OpenAIR content is under Creative Commons licences, but contributors may choose any CC licence or reserve all rights, so terms vary per record (snippet; the site's TLS certificate had expired when I tried to fetch it) — [OpenAIR about page](https://www.openair.hosted.york.ac.uk/?page_id=2).
- [LICENSE: OpenAIR records] Recent York-hosted records (Jack Lyons Concert Hall, York Minster, Tyndall Bruce Monument) carry a CC BY 4.0 notice and a suggested credit line naming openairlib.net, Audiolab at the University of York, and the contributors (snippet) — [Jack Lyons](https://www.openair.hosted.york.ac.uk/?p=571); [York Minster](https://www.openair.hosted.york.ac.uk/?p=797); [Tyndall Bruce](https://www.openair.hosted.york.ac.uk/?p=764).
- [LICENSE: REF 2021 case study] The OpenAIR dataset was formalised and released online under a Creative Commons licence in 2010 (snippet) — [REF 2021 impact case study](https://results2021.ref.ac.uk/impact/bee6f0ae-98c5-4560-bca9-045852365611/pdf).
- [LICENSE: EchoThief] The licence text, read from a PDF copy on a Boston University course site (the official site could not be fetched), says: "You are welcome to use the EchoThief Impulse Response Library to create derivative work". It gives convolving with other sounds as the example and asks anyone wanting other uses to contact the author — [EchoThief licence PDF (BU mirror)](https://www.cs.bu.edu/fac/snyder/cs583/Homeworks/ImpulseResponses/EchoThiefImpulseResponseLibrary/EchoThief%20License.pdf); official download page (not fetched): [echothief.com/downloads](http://www.echothief.com/downloads/).
- [LICENSE: MIT IR Survey] The survey page states no licence, usage terms or citation requirement. It describes 271 IRs across 301 unique locations (as the page states; the two counts are inconsistent on the page itself), recorded at 1.5 m speaker-to-microphone spacing, with locations chosen by tracking seven volunteers over two weeks. The contact given is the first author — [MIT IR Survey page](https://mcdermottlab.mit.edu/Reverb/IR_Survey.html). Associated paper, not re-verified: Traer & McDermott, "Statistics of natural reverberation enable perceptual separation of sound and space", PNAS, 2016.
- [LICENSE: Aachen AIR] The IKS page refers users to an MIT licence file included in the download, and asks users for feedback. It references Jeub, Schäfer & Vary (DSP 2009, "A binaural room impulse response database for the evaluation of dereverberation algorithms") and Jeub et al. (ICA 2010) — [IKS AIR page](https://www.iks.rwth-aachen.de/en/research/tools-downloads/databases/aachen-impulse-response-database/).
- [LICENSE: Voxengo] Voxengo uses its own terms, with copyright held by Aleksey Vaneev:
  - Royalty-free use for any purpose, commercial use included.
  - No selling the files, and no direct or indirect profit from distributing them.
  - Redistribution only if the notice and terms accompany every copy, copies are complete and unaltered, no charge is made, and the recipient acknowledges the author's ownership.
  - Provided as-is.
  - Source: [Voxengo impulses page](https://www.voxengo.com/impulses/).
- [LICENSE: Detmold SRIR database] Spatial RIRs of three performance rooms at the Detmold University of Music, on Zenodo under CC BY 4.0 (DOI 10.5281/zenodo.4007388) (snippet) — [Zenodo record documentation](https://zenodo.org/records/4007388/files/MainDocumentation_v01.pdf).
- [LICENSE: Aalto] A dataset of measured spatial RIRs for transitions between coupled rooms, listed under CC-BY-4.0 (snippet) — [Aalto research portal](https://research.aalto.fi/en/datasets/a-dataset-of-measured-room-impulse-responses-for-the-transition-b/).
- [LICENSE: other datasets, need verification] The UPV_RIR_DB arXiv page is marked CC BY-NC-SA 4.0, possibly for the paper only — [arXiv 2603.25947](https://arxiv.org/abs/2603.25947). The Hearpiece BRIR database is CC BY-SA 4.0 — [arXiv 2611.06345](https://arxiv.org/pdf/2611.06345).

### Cited Findings: IRs captured from hardware units
- [LORE] A forum post quotes Bricasti (second-hand) as allowing M7 IRs to be created, provided they are not included in any commercial product. A free Bricasti-derived IR library was announced citing the same permission. I did not find the original Bricasti statement — [VSL forum](https://forum.vsl.co.at/post/141537); [KVR free Bricasti IR library thread](https://www.kvraudio.com/forum/viewtopic.php?p=4146062).
- [VENDOR DOC: press] Sound On Sound describes the legitimacy of IR libraries as still debated — [SOS: convolution processing and impulse responses](https://www.soundonsound.com/techniques/convolution-processing-impulse-responses).
- [LORE] Forum arguments: copyright covers designs and algorithms but not "the sound" (unsourced), and EULA clauses against reverse engineering would make this a contract issue rather than copyright — [Gearspace "sampling IRs = stealing?"](https://gearspace.com/threads/sampling-irs-stealing.349369/); [KVR legality thread](https://www.kvraudio.com/forum/viewtopic.php?p=1100092).

### Cited Findings: FFT libraries and frameworks
- [LICENSE: FFTW] GPL version 2, or at the user's option any later version. Non-free licences must be bought from MIT's Technology Licensing Office — [FFTW License and Copyright](https://www.fftw.org/doc/License-and-Copyright.html).
- [LICENSE: PFFFT (marton78 fork)] A BSD-3-style permissive text (the name is my inference from the wording). Copyright: UCAR/NCAR (2004), Julien Pommier (2013), Hayati Ayguen (2019), Dario Mambro (2020). Conditions: keep the notices in source and binary distributions, no endorsement using NCAR/UCAR names, as-is — [PFFFT LICENSE.txt](https://raw.githubusercontent.com/marton78/pffft/master/LICENSE.txt).
- [LICENSE: pocketfft (C++ branch)] BSD 3-Clause, © 2010–2018 Max-Planck-Society — [pocketfft LICENSE.md](https://raw.githubusercontent.com/mreineck/pocketfft/cpp/LICENSE.md).
- [LICENSE: KissFFT] BSD-3-Clause (SPDX), © 2003–2010 Mark Borgerding — [KissFFT COPYING](https://raw.githubusercontent.com/mborgerding/kissfft/master/COPYING).
- [LICENSE: JUCE] The JUCE modules are dual-licensed under AGPLv3 and the commercial JUCE licence (EULA). The examples are ISC. Third-party components are listed in an SPDX bill of materials — [JUCE LICENSE.md](https://raw.githubusercontent.com/juce-framework/JUCE/master/LICENSE.md). The `juce_dsp` module header declares "AGPLv3/Commercial" — [juce_dsp.h](https://raw.githubusercontent.com/juce-framework/JUCE/master/modules/juce_dsp/juce_dsp.h).
- [VENDOR DOC: JUCE] `dsp::FFT` sizes are 2^order. The class is described as not tuned for speed, and one instance should be reused per size because it holds lookup tables. The docs name only the "Fallback" engine — [JUCE dsp::FFT docs](https://docs.juce.com/master/classdsp_1_1FFT.html). Optional config flags `JUCE_DSP_USE_INTEL_MKL`, `JUCE_DSP_USE_SHARED_FFTW` and `JUCE_DSP_USE_STATIC_FFTW` (all off by default) switch JUCE's FFT and convolution to MKL or FFTW — [juce_dsp.h](https://raw.githubusercontent.com/juce-framework/JUCE/master/modules/juce_dsp/juce_dsp.h).
- [LICENSE: Intel ISSL] Intel's Simplified Software License allows use and redistribution of unmodified software. It forbids reverse engineering, decompilation and disassembly. The patent licence covers the software alone, not combinations with it. Third-party components may carry separate terms. Wording differs between versions; the 2022 text bars modification even during execution — [ISSL PDF](https://www.intel.com/content/dam/develop/external/us/en/documents/pdf/intel-simplified-software-license.pdf); [ISSL Oct 2022](https://open.windriver.com/info/uni-license-list/licenses/issl-2022.html); [IPP licensing FAQ](https://www.intel.com/content/www/us/en/developer/articles/tool/intel-integrated-performance-primitives-faq.html).
- [LORE] An Intel community-forum user read the ISSL as allowing free IPP in commercial software. That is a user's interpretation, not an Intel statement — [Intel community thread](https://community.intel.com/t5/Intel-Integrated-Performance/License-Term-for-Intel-IPP-MKL-to-use-in-the-Cloud-for/td-p/1173257).
- [unverified] Apple vDSP is part of the Accelerate framework shipped with macOS/iOS. Apple's page was not fetched this session — [Apple vDSP documentation](https://developer.apple.com/documentation/accelerate/vdsp).
- [unverified] The AGPLv3 text, which defines "System Libraries" and excludes them from Corresponding Source and has a Section 13 clause on combination with GPLv3 works, was not retrieved (timeout) — [GNU AGPLv3](https://www.gnu.org/licenses/agpl-3.0.html).

### Inferences
- [HYPOTHESIS] CC BY IRs that are trimmed, normalized or downmixed before bundling are adaptations. CC BY then requires attribution, a link to the licence, and an indication that changes were made. An `IR_CREDITS.md` and an in-plugin "About IR" panel should carry this per file.
- [HYPOTHESIS] Voxengo's conditions (copies must be complete and unaltered; no charge; no profit) mean that preprocessed copies cannot be bundled at all. Even the unaltered pack conflicts with a future paid edition. Linking to Voxengo's page and letting users load the files is the safe route.
- [HYPOTHESIS] EchoThief's licence covers creating derivative audio, which allows users to load the IRs in ZYGOTE. Shipping the raw IRs inside the plugin is a use outside that grant and needs the author's written permission.
- [HYPOTHESIS] FFTW: because it is GPLv2-or-later, it can probably be combined into an AGPLv3 work through GPLv3 and AGPLv3 §13 (not re-verified). It would block a proprietary dual-licensed edition unless a commercial FFTW licence is bought. Do not enable the JUCE FFTW flags.
- [HYPOTHESIS] Intel IPP is a proprietary binary that probably does not meet the GPLv3/AGPLv3 "System Library" definition, since it is not part of the OS. Linking it into the AGPL build could therefore breach the Corresponding Source requirement unless an additional permission is granted, and JUCE (third-party AGPL code) carries no such exception. Avoid it in the AGPL build; it is possible in a proprietary build if the ISSL terms are followed. Legal review is needed.
- [HYPOTHESIS] Apple vDSP and Accelerate probably qualify as a System Library on macOS. Confirm with counsel before relying on it.

### Gaps
- No court decision or authoritative legal analysis on the copyright status of IRs captured from hardware reverbs was found. The vendor position (Bricasti) is second-hand only.
- The per-record licences of all OpenAIR entries were not enumerated (site certificate problem).
- The MIT IR Survey's code repository licence was not checked.
- The text of the MIT licence bundled in the Aachen AIR download was not read.
- The licences of other well-known IR collections (for example Fokke van Saane, the Samplicity M7 library, the Isophonics/C4DM room IR datasets) were not researched.
- No legal opinion was obtained on Intel IPP or Apple Accelerate under AGPL.

---

## Implications for ZYGOTE REVERB

### Takeaway
Build a custom, real-time-safe partitioned convolution engine rather than relying on `juce::dsp::Convolution`. JUCE's convolver lacks true stereo, limits channels to 2, fixes the swap crossfade at 50 ms and has only two stages, but its architecture is the pattern to copy: background preparation, lock-free handoff, deferred deallocation and crossfaded swaps. Pair the engine with:
- an offline (background-thread) analysis pipeline based on EDR and NED;
- a Carpentier-style hybrid mode (convolution up to t_mix, matched FDN after it);
- morphing presented honestly as crossfade or parametric morph, with its stated limits.

Ship only IRs that are self-recorded or carry a verified CC BY/CC0/MIT licence. Use a BSD-licensed FFT (or JUCE's) so the AGPL and future proprietary paths both stay open.

### Cited Findings
These are the anchors for the design below; details and sources are in Sections 1–7.
- JUCE `dsp::Convolution`:
  - Two-stage non-uniform partitioning, zero or fixed latency, wait-free asynchronous IR loading.
  - Background thread, lock-free FIFO, spin-lock try-lock engine handoff, 0.05 s crossfade, old engine deleted off the audio thread.
  - At most 2 channels, −80 dB absolute trim, 0.125/√E normalization.
  - Sources: [JUCE docs](https://docs.juce.com/master/classdsp_1_1Convolution.html); [juce_Convolution.cpp](https://raw.githubusercontent.com/juce-framework/JUCE/master/modules/juce_dsp/frequency/juce_Convolution.cpp).
- UPOLS with FDL is the standard uniform building block — [arXiv 2509.04390](https://arxiv.org/html/2509.04390v2). An optimal FFT size can beat K = 2B for long filters and low latencies — [Wefers & Vorländer DAFx-11](https://dafx.de/paper-archive/details/fWi-8K36aSnULRLT-W7z2A). Optimal non-uniform partitions exist for a given latency — [Garcia 2002](https://www.aes.org/e-lib/browse.cfm?elib=11275). The low-latency patents of Lake (US 5,502,747) and Garcia (US 6,625,629) are listed as expired — [US5502747A](https://patents.google.com/patent/US5502747A/en); [US6625629B1](https://patents.google.com/patent/US6625629B1/en).
- Time-distributed FFTs avoid multithreading problems — [Hurchalla 2010](https://www.aes.org/e-lib/browse.cfm?elib=15679). Cooperative and preemptive scheduling have both been demonstrated on conventional operating systems — [Battenberg & Avizienis DAFx-11](https://dafx.de/paper-archive/details/S8X2gFWs-CsSUhrhJ7KeWQ).
- Hybrid matching: RT(f) from EDR sets the absorption filters (Eq. 2), a correction filter matches the spectrum at t_mix (Eq. 3), and Σ τ_k ≥ RT0 (Eq. 4–5). In one case study this gave about 35% CPU saving, with a three-band accuracy limit — [Carpentier et al. 2014](https://dafx14.uni-erlangen.de/papers/dafx14_thibaut_carpentier_hybrid_reverberation_proc.pdf). Real-time-capable crossfades: power-complementary (Abel et al. 2009) and window subtracted from the convolution part (Greenblatt et al. 2010) — same source, refs 11–12.
- DTW interpolation is limited to early reflections and small displacements; the diffuse tail is handled statistically — [Kearney et al. 2009](https://new.eurasip.org/Proceedings/Eusipco/Eusipco2009/contents/papers/1569193060.pdf); [arXiv 2506.11703](https://arxiv.org/html/2506.11703v1).
- Licence facts for the IR sources and FFT libraries are in Section 7.

### Inferences (concrete design; all [HYPOTHESIS] unless marked)

**A. Real-time-safe convolution engine ("ZConv")**
1. **Partition scheme: multi-segment non-uniform UPOLS.**
   - Segment 0 has block B0 equal to the internal base block (64 by default).
   - Each later segment s has block B_s = 4^s·B0 and starts at IR offset 2·B_s. Every intermediate segment then has 6 partitions, and the last segment takes the rest of the IR (Section 2 example: ≈ 337 MAC flops/sample for a 2 s IR, against ≈ 12,190 for uniform B = 64).
   - Each segment has its own FDL, and its delay is realized by FDL indexing.
   - Tune the growth factor (×2 or ×4) and FFT size (2B or 4B, following JUCE's small-block choice and Wefers' finding) by benchmark, and later by a Garcia/Wefers-style optimizer run offline at IR load.
2. **Latency modes, always reported to the host with `setLatencySamples`.** This follows the master rule "do not hide latency".
   - *Zero:* no added latency. Segment 0 runs at the host block size, or a short direct-form FIR head (for example 32–64 taps) covers hosts with variable or tiny blocks.
   - *Low / Eco:* fixed latency of 256, 1024 or 2048 samples, where segment 0 starts at the larger block for less CPU. The JUCE docs confirm that fixed latency reduces CPU.
3. **Scheduling.**
   - Default: single-thread, time-distributed computation of large segments (Hurchalla-style). Each segment's FFT/MAC/IFFT is split into B_s/B0 slices with bounded per-callback cost. Use the O_s ≥ 2B_s − B0 rule.
   - Optional worker-thread mode only behind a setting. It must fall back to synchronous computation when the host renders offline, and must never block the audio thread.
   - Measure worst-case per-callback time, not just the average.
4. **Background IR loading.** A loader thread does, in order:
   - decode;
   - high-quality resampling to the session rate;
   - preprocessing (Section B);
   - partitioning and forward FFT of all segments for all paths;
   - building an immutable `IrKernel` object.
   
   Handoff to the audio thread uses an atomic pointer exchange (single-slot mailbox) or an SPSC FIFO. The audio thread never allocates, locks or frees memory. On swap, it crossfades the old and new kernels over a user-adjustable time (JUCE's 50 ms as default). Retired kernels go back to the loader thread for deletion. CPU about doubles during a crossfade, so budget for it. When a sample-rate or block-size change happens in `prepareToPlay`, rebuild synchronously there.
5. **True stereo.** Use a 2×2 path matrix with input spectra computed once per input and frequency-domain accumulation per output: 2 FFT + 2 IFFT + 4K MACs per segment block. All four paths swap atomically as one kernel.
   - Supported IR layouts: mono (mono→stereo duplicated); stereo with a per-channel/parallel mode and a mono-sum mode; true stereo from a 4-channel WAV (default LL, LR, RL, RR) or two stereo files.
   - Provide an explicit channel-order selector with preview.
   - Optional "true-stereo simulation" from a stereo IR (the Liquidsonics precedent), labelled as a simulation.
6. **Numerics.** Use float32 spectra, with optional double accumulation for very long IRs. Use flush-to-zero/denormal protection on the audio thread. Wrap the FFT backend in a thin interface (PFFFT or pocketfft by default, JUCE FFT as fallback) so it can be swapped later.

**B. IR analysis and preprocessing pipeline (loader thread, results published atomically)**
1. Decode → resample → onset detection relative to peak (threshold configurable, about −20 dB to −40 dB re peak; to be validated), using the minimum across channels to keep inter-channel delays → optional pre-delay strip.
2. Noise floor via a Lundeby-type iteration on the smoothed broadband and per-band envelope → truncation at the intersection time → half-Hann fade-out → noise floor and decay range stored for the UI.
3. Normalization: energy (default, as JUCE does), peak or none. Store the gain so analysis stays in absolute terms.
4. Per-band analysis:
   - EDR from an STFT (Hann ≈ 30–40 ms, per JOS) or a zero-phase octave/third-octave filterbank;
   - Schroeder backward integration with Lundeby compensation;
   - EDT, T20, T30 (only if the decay range allows), RT(f), and P(f) at t_mix.
5. NED curve (Abel & Huang) → t_mix estimate (NED near 1, smoothed) with user override.
6. Stereo: ICC_E (0–80 ms) and ICC_L (80 ms+) per band (500 Hz, 1 kHz, 2 kHz averaged, by analogy with IACC_E3), labelled as inter-channel correlation, not IACC.
7. Output a parameter set {RT(f), P(f@t_mix), t_mix, pre-delay, NED, ICC_E/L, noise floor, range}. It drives the hybrid FDN, UI displays and the "match algorithmic reverb to IR" feature. A later option is GA or differentiable fitting (Coggin & Pirkle; Ibnyahya & Reiss; Mezza et al.) as an offline "refine match" button.

**C. Hybrid mode (convolution early + ZYGOTE FDN late)**
1. The split point t_mix comes from analysis (B5), with user override and a crossfade length T_x.
2. Early part: zero-latency ZConv on h(t) for t ∈ [0, t_mix + T_x].
3. Late part: the FDN, fed through a pre-delay of about t_mix.
   - Per-band absorption from RT(f) by Carpentier Eq. 2, using more than three bands to address his stated limitation.
   - Delay set satisfying Σ τ_k ≥ RT0 (Eq. 4–5).
   - Transition/correction filter √(EDR_h/EDR_FDN) at t_mix (Eq. 3) as a linear-phase FIR whose latency hides inside the pre-delay.
4. Crossfade:
   - Unmodulated FDN: Greenblatt-style exact composite with h_conv = (h − h_FDN)·(1 − w), recomputed in the background on parameter change, then crossfaded in.
   - Modulated FDN: fade out the convolution part and match levels with power-complementary laws (Abel et al.), accepting an approximate join.
5. Controls: late decay multiplier per band, early/late balance, t_mix, FDN modulation (late only), width via the FDN output matrix matched to ICC_L, and freeze of the late part.
6. Verification: per-band EDR(hybrid) against EDR(original), reporting ΔRT(f) and ΔP(f) at t_mix; CPU against full convolution on the same IR; blind ABX on a test set. Do not claim indistinguishability without such tests (master rule 12).

**D. Morphing (IR A ↔ IR B), with stated limits**
1. *Crossfade morph* (real time, any IRs): two kernels. Early sections are crossfaded linearly when aligned at onset, late sections with equal power. Stated limits: for intermediate positions the effective IR is a sum, so reflections double and similar-but-shifted IRs comb-filter; CPU doubles. Recommended for automation and transitions, not as a "new space".
2. *Parametric morph* (hybrid mode): interpolate the late-tail parameters continuously. RT as decay rate per band, P(f) in dB, t_mix, ICC_L, and energy interpolated in dB. Crossfade the early convolution parts. Use DTW-aligned early-reflection interpolation only when reflection matching succeeds, with a confidence score. Stated limits: the late tail becomes a statistical FDN approximation; DTW is valid only for similar responses or small displacements (Kearney et al.).
3. *Offline spectral morph → new IR* (background render, then swap via crossfade): per-band EDR envelopes interpolated and imposed on a noise-like late part, plus an aligned early part. Stated limits: measured phase is not interpolable, the result is a designed and non-physical IR, and energy normalization is required.

**E. Licensing recommendation table**

| Source | Licence found | Bundle in AGPL build? | Bundle in future proprietary/dual-licensed build? | Conditions and notes |
|---|---|---|---|---|
| Self-recorded IRs (ESS, own venues, written venue permission) | Own copyright | Yes | Yes | Best path. Consider releasing them as CC BY 4.0 or CC0. |
| OpenAIR records marked CC BY 4.0 (for example Jack Lyons, York Minster, Tyndall Bruce) | CC BY 4.0, per record | Yes, after per-record check | Yes | Credit line as specified on each record; indicate changes (trim, normalize). |
| OpenAIR records under NC, SA or all rights reserved | Varies | No (NC, reserved). SA possible but shares the IR files. | No | Reference or link only. |
| Aachen AIR (RWTH IKS) | MIT, per IKS page (verify the included file) | Yes | Yes | Keep the MIT notice. Content is binaural and speech-dereverberation oriented, so musical suitability is uncertain. |
| Detmold SRIR database (Zenodo 4007388) | CC BY 4.0 | Yes | Yes | Spatial IRs need rendering to stereo or true stereo, an adaptation to be disclosed. |
| Aalto coupled-room SRIR dataset | CC BY 4.0 | Yes | Yes | Same as above. |
| Voxengo free IRs | Custom: free use; redistribution only complete, unaltered, with notice, free of charge, no profit | Only as the complete unaltered pack, free; preprocessed copies not allowed | No | Recommend reference-only: link to the page and let users load the files. |
| EchoThief | Custom: derivative works such as convolution allowed; other uses by permission | No, unless written permission | No, unless written permission | Users may load it themselves; link to the site. |
| MIT IR Survey (Traer & McDermott) | No licence stated | No | No | Reference only; ask the authors. |
| UPV_RIR_DB | Unverified (paper is CC BY-NC-SA) | No, until verified | No | Check the Zenodo record. |
| Hearpiece BRIR DB | CC BY-SA 4.0 | Possible, with share-alike on the IRs | Avoid | Binaural; limited relevance. |
| IRs of commercial hardware (Bricasti, Lexicon, etc.) | No permission; Bricasti reportedly forbids commercial inclusion (second-hand) | No | No | Legal status unsettled; do not bundle. |

| FFT option | Licence | AGPL build | Future proprietary build | Recommendation |
|---|---|---|---|---|
| PFFFT (marton78 fork) | BSD-style | OK | OK (keep notices) | Primary candidate (SIMD); benchmark it. |
| pocketfft (C++) | BSD-3-Clause | OK | OK | Alternative. Arbitrary sizes are claimed but not verified here. |
| KissFFT | BSD-3-Clause | OK | OK | Simple fallback. |
| JUCE `dsp::FFT` | AGPLv3/commercial (with JUCE) | OK | OK with a commercial JUCE licence | Fallback; the docs say it is not speed-tuned. |
| FFTW | GPLv2+; commercial from MIT TLO | Probably OK (not re-verified) | Needs a purchased licence | Avoid; keep the JUCE FFTW flags off. |
| Intel IPP (ISSL) | Proprietary, redistributable unmodified | Risky (System Library question) | OK if ISSL terms are followed | Avoid in the AGPL build. |
| Apple vDSP (Accelerate) | OS framework | Probably OK as a system library (unverified) | OK | Optional macOS backend after legal check. |

Patents: Google Patents lists the Lake/McGrath low-latency partitioned filtering patent (US 5,502,747, anticipated expiry 2013-07-07) and the Garcia/Microsoft optimal-partition and FDL patent (US 6,625,629, anticipated expiry 2020-05-23) as expired. Google notes these statuses are assumptions. Check US 6,421,697 before release.

**F. Measurement and test plan for the engine** (targets are proposals)
1. **Accuracy:** compare against an offline double-precision reference convolution. Use impulses, noise and sweeps, across all latency modes and randomized host block sizes (1–4096, changing every callback). Report the maximum error in dBFS.
2. **Latency truth:** an impulse in must produce a wet onset exactly at the reported latency, in every mode.
3. **Real-time safety:** instrument tests to catch any allocation or lock on the audio thread during play, IR swaps, parameter changes and morphs. Measure worst-case callback time. Time-distributed scheduling should keep the worst-case/average ratio near 1.
4. **Swap and click:** measure the discontinuity energy during IR swaps and crossfades.
5. **Offline determinism:** offline bounce output must equal real-time output.
6. **Analysis validation:** check RT(f) and t_mix estimates against pyrato on the same IRs.

### Gaps
- The partition plan needs Wefers' thesis cost models and real benchmarks on target CPUs (x64 AVX2/AVX-512, Apple Silicon) before the growth factor and FFT sizes are fixed.
- Before shipping any third-party IR: legal review, plus per-file licence capture (download date, licence URL, credit line).
- AGPL implications of the IPP and vDSP backends need counsel.
- t_mix estimator choice and NED window parameters need a small listening study.
- The perceptual audibility thresholds for crossfade morph artefacts are unknown and need ABX testing.
