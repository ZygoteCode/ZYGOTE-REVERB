# ZYGOTE REVERB

**An original reverb, delay, ping-pong, chorus, flanger and convolution processor built as one routable system — not six effects in a chain.**

ZYGOTE REVERB is a VST3, CLAP and LV2 audio plug-in (Windows x64), also as a standalone application, written in C++20 with JUCE. Algorithmic and convolution reverberation, repetitions, modulation and diffusion are nodes of a single engine; you decide which effect feeds which — serial, parallel, send/return or feedback — and every feedback loop is analysed for stability instead of being hidden behind a limiter.

![ZYGOTE REVERB v0.6](docs/images/zygote_reverb_ui_v0.6.png)

> **Version 0.6.0 — a tail more even than noise, dense from its first milliseconds, and controls that move without clicks.** Zero latency at every setting, 0 % CPU when nothing sounds. Everything under *Features* is implemented, tested and measured; what is missing is listed under *Known limits*. Sessions and presets made with earlier versions keep their sound.

**[User manual](docs/USER_MANUAL.md)** · **[Every control](docs/CONTROL_REFERENCE.md)** · **[Changelog](CHANGELOG.md)** · **[Downloads](https://github.com/ZygoteCode/ZYGOTE-REVERB/releases)**

## Features

### Algorithmic reverb
- **A ring of all-pass layers** (new): 8, 16 or 32 delay lines in a closed chain where every resonance sounds equally loud and nothing returns before it has crossed the whole chain. The outputs are read with **complementary (Golay) signs**, so what two taps have in common cancels. The tail is more even than noise and dense within milliseconds, **without relying on modulation**. [How it works](docs/RING_THEORY.md) (Italian).
- **Six models:** Room, Chamber, Hall, Cathedral, Plate, Ambience, each with its own chain. The decay time changes no delay, so moving it never changes the room.
- **Decay you can shape, not just EQ:** low/mid/high decay times, ten octave multipliers and two parametric bands inside the network — as a multiplier or in **dB per second**. The tail darkens (or brightens) *as it decays*.
- **Motion:** the tail keeps moving without any detuning, because the mixing turns and no delay changes. Classic delay modulation is there too.
- **Tone Correction:** a band that rings longer no longer gets louder as well.
- **Draw the decay:** up to three decay rates at once, as in coupled rooms. **Shimmer** that can never run away. **Four freeze modes.**
- **Early reflections from an image-source model**, with six **microphone patterns** and **walls that scatter** instead of mirroring (new diffusers, on by default).

![Decay shapes, shimmer, gate and vintage converters](docs/images/ui_shape.png)

### Character
- **Vintage Digital:** the converters of an early digital reverb around the reverb nodes — their own clock (4–40 kHz, can be modulated), 6–16 bits with gain ranging, fold-over. A model of the technique, not of a unit.
- **Gated reverb**, keyed by the input or by the reverb itself, drawn on the decay curve.

### Convolution, and spaces computed from physics
- **Zero-latency convolution** up to 10 s at any sample rate; mono, stereo and true stereo; WAV, AIFF, FLAC, also by drag and drop; seamless changes.
- **Hybrid mode:** the beginning of the response, then an algorithmic tail matched to it in ten octaves, without a dip at the hand-over.
- **Room Designer:** a room from its dimensions and the materials of walls, floor and ceiling. Decay per octave from Eyring's formula and the air, mirror reflections, scattering, and a diffuse field with the level, density and stereo coherence that room acoustics predicts.
- **Physical Plate:** a steel plate computed mode by mode, about 17 000 at the default size. **Spring Tank:** the dispersion of helical wires.
- **Match reverb to IR:** sets the algorithmic decay, in ten octaves, to that of a response you load.
- **IR morph, IR browser** with tags, **capture** of the current reverb, analysis with noise-floor detection. Twelve synthetic responses are built in; no recorded or third-party response is included.

![Room Designer](docs/images/ui_convolution.png)

### EQ
- **Parametric EQs at five places**, 8 bands each, matched to their analogue prototypes; per band stereo, mid, side, left or right. **Graphic EQs** with 10, 15 or 31 bands whose curve follows the sliders. **Feedback EQ** in the delay loops, limited so that no boost can run away.
- **Tail analysis** finds the frequencies that ring louder or longer than their neighbourhood and fixes them with one click.

![EQ display and panel](docs/images/ui_eq.png)

### Intelligent controls
- **Ducking** with sidechain, **transient guard**, **vocal clarity**, **adaptive damping** — which can shorten the *decay* of a ringing band (**Adaptive Decay**) instead of only cutting it.
- **Assistant:** listens for eight seconds, names the kind of source and proposes a setting with its reasons, with a small EQ that leaves room for the source. Explicit rules; nothing is learned or sent anywhere.

### Time and modulation effects
- **Delay** with multi-tap, reverse, tape wear, five laws for time changes and **transposed repeats**. **Ping-pong** with 2–4 stages. **Chorus**, **flanger** (true through-zero), **diffuser**.
- **Modulation matrix:** two LFOs and the input envelope on the continuous controls, EQ bands, sends and the A/B Morph included. Right-click a control to assign one.

### Routing
- Eight nodes and **72 automatable sends**: any topology, feedback included. Edit it as a matrix or as a **graph with the mouse**.
- **Stability analysis** with the small-gain theorem tells you whether a loop is *guaranteed* to die away, with its margin in dB. Cycle Guard and output protection are idle — exactly transparent — in normal use.
- The engine's output is **identical for any host buffer size** (the modulation matrix and the Morph move once per buffer).

![Graphical routing](docs/images/ui_graph_routing.png)

### Workflow
- **No control clicks** (new): every change is a fade between two finished states, 30 ms along a curve without corners. Automate anything.
- **335 factory presets** with search, tags and favourites; **Wet Lock** keeps your levels while you browse.
- **Undo/redo**, **A/B compare** and a continuous, automatable **Morph** between the two settings.
- **MIDI:** notes freeze the tail, a controller drives the Morph.
- **Surround and immersive buses up to 9.1.6** (VST3).
- Resizable window (70–200 %), live spectrum, correlation meters, a help text on every control, the host's own parameter menu on right-click.
- **Rests on silence:** no CPU at all once everything has died away; the first sample wakes it.

## Measured

From [docs/VALIDATION.md](docs/VALIDATION.md) (real engine, 48 kHz):

| Measure | v0.5.0 | v0.6.0 |
|---|---|---|
| Spectral spread of the tail at the factory settings, worst model (noise: 5.5 dB; more = single resonances stand out) | 6.3 dB | 5.5 dB |
| The same, mean of Hall, Plate, Room and Ambience | 6.1 dB | 5.3 dB |
| Time until the echo density of noise is reached, Hall | 95 ms | 3 ms |
| Largest repetition within the tail, Room (noise of the same colour: 0.05) | 0.14 | 0.06 |
| Decay accuracy (T30 against the set time, 2 s and 5 s) | within ±0.7 % | within ±0.5 % |
| Level against decay time (energy proportional to T60), 0.15 to 8 s | up to 3 dB off | within 0.2 dB |
| Loudest click of any single control that jumps (1488 tried; output protection aside) | −50 dB | −93 dB |
| Latency | 0 samples | 0 samples |

The engine of 0.5 is still there as *Classic 0.5*: bit-identical to v0.5.0 on its 335 factory presets and 160 random settings (one uses *Bass Mono*, corrected in every engine). 277 automated tests cover the DSP, the plug-in, and the built VST3, CLAP and LV2 binaries, each in a host of its format.

These numbers say how closely the tail resembles steadily decaying noise, not how much you will like it: no listening test has been made.

## Known limits

- Windows x64 only; the binaries are not code-signed and there is no installer.
- The surround reverb is a stereo engine with decorrelated outputs, not one reverb per speaker.
- CPU use has not been measured again since 0.4, whose figures are in the validation report. For 0.6 only the operations were counted: about 40 % fewer than 0.5 at the default density.
- The plug-in has not been tested in every DAW.

## Installation (Windows 10/11 x64)

1. Download the format you need from the [releases](https://github.com/ZygoteCode/ZYGOTE-REVERB/releases).
2. Copy it to its folder (administrator rights required):

   | Format | Copy | To |
   |---|---|---|
   | VST3 | the folder `ZYGOTE REVERB.vst3` | `C:\Program Files\Common Files\VST3\` |
   | CLAP | the file `ZYGOTE REVERB.clap` | `C:\Program Files\Common Files\CLAP\` |
   | LV2 | the folder `ZYGOTE REVERB.lv2` | `C:\Program Files\Common Files\LV2\` |

3. Rescan plug-ins in your host: **ZYGOTE REVERB** by ZygoteCode. To key the ducking from another track, enable the plug-in's sidechain input in the host and set *Key* to *Sidechain* in the SMART panel.

The standalone application runs from anywhere.

## Building from source

Requirements: Visual Studio 2022/2026 with the C++ workload (its bundled CMake and Ninja are used), Git, PowerShell.

```powershell
.\scripts\fetch_dependencies.ps1   # JUCE 9.0.7, Catch2 v3.16.1 and clap-juce-extensions into External/
.\scripts\build.ps1                # Release build of the plug-in, tools and tests, then runs the tests
.\scripts\package_release.ps1      # release zips and SHA256SUMS in dist/
```

Measurement harness (Python 3.11): `Research/Python` (ISO 3382 metrics, echo density, correlation, like-for-like comparison of VST3 plug-ins).

## Documentation

For users: [manual](docs/USER_MANUAL.md) · [control reference](docs/CONTROL_REFERENCE.md).

Technical documents, in Italian: architecture [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) · equations [docs/MATHEMATICAL_MODEL.md](docs/MATHEMATICAL_MODEL.md) · late network [docs/RING_THEORY.md](docs/RING_THEORY.md), that of the classic engines [docs/FDN_THEORY.md](docs/FDN_THEORY.md) · routing and stability [docs/ROUTING.md](docs/ROUTING.md) · convolution, plate and room [docs/CONVOLUTION_ENGINE.md](docs/CONVOLUTION_ENGINE.md) · EQ [docs/EQ.md](docs/EQ.md) · intelligent controls [docs/SMART.md](docs/SMART.md) · character [docs/CHARACTER.md](docs/CHARACTER.md) · assistant [docs/ASSISTANT.md](docs/ASSISTANT.md) · delay and modulation [docs/MODULATION.md](docs/MODULATION.md) · models [docs/ALGORITHMS.md](docs/ALGORITHMS.md) · parameters [docs/PARAMETERS.md](docs/PARAMETERS.md) · presets [docs/PRESETS.md](docs/PRESETS.md) · measurements [docs/MEASUREMENTS.md](docs/MEASUREMENTS.md) and [docs/VALIDATION.md](docs/VALIDATION.md) · research [docs/RESEARCH.md](docs/RESEARCH.md) · roadmap [docs/DEVELOPMENT_ROADMAP.md](docs/DEVELOPMENT_ROADMAP.md).

## License

ZYGOTE REVERB is free software under the **GNU Affero General Public License v3.0** ([LICENSE](LICENSE)). JUCE is used under its AGPLv3 option; the VST3 SDK, CLAP and clap-juce-extensions under MIT; LV2 under ISC. Third-party notices: [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). No third-party impulse responses are included: the built-in ones are generated by the plug-in's own code.

VST is a registered trademark of Steinberg Media Technologies GmbH. Part of the ZYGOTE family of plug-ins by [ZygoteCode](https://github.com/ZygoteCode).
