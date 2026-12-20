# ZYGOTE REVERB — Parametri

Tabella generata da `zygote_reverb_paramdoc` a partire dalla stessa specifica usata dal plug-in
(`Source/DSP/Engine/ParameterSpecs.*`). Gli ID sono stabili: host e sessioni li memorizzano, non vanno
mai rinominati né riusati. I parametri di gruppo *Routing* `snd_<sorgente>_<destinazione>` sono le mandate
della matrice ZUEIM (vedi [ROUTING.md](ROUTING.md)). Bypass, Cycle Guard e protezione d'uscita non sono
salvati nei preset. Il gruppo *Convolution* (v0.2) controlla il nodo CONV: sorgente IR, start, lunghezza,
reverse, modo, split e ordine a 4 canali ricostruiscono il kernel fuori dall'audio thread (vedi
[CONVOLUTION_ENGINE.md](CONVOLUTION_ENGINE.md)); gli altri controlli agiscono in tempo reale.

| ID | Name | Type | Range | Default | Unit | Group |
|---|---|---|---|---|---|---|
| `inputGain` | Input | float | -24 .. 24 | 0 | dB | Output |
| `dry` | Dry | float | -60 .. 6 | 0 | dB | Output |
| `wet` | Wet | float | -60 .. 6 | -6 | dB | Output |
| `outputGain` | Output | float | -24 .. 24 | 0 | dB | Output |
| `width` | Width | float | 0 .. 200 | 100 | % | Output |
| `wetLowCut` | Wet Low Cut | float | 20 .. 1000 (skewed) | 20 | Hz | Output |
| `wetHighCut` | Wet High Cut | float | 1000 .. 20000 (skewed) | 20000 | Hz | Output |
| `cycleGuard` | Cycle Guard | bool | off / on | on |  | Routing |
| `protection` | Output Protection | bool | off / on | on |  | Output |
| `bypass` | Bypass | bool | off / on | off |  | Output |
| `algorithm` | Algorithm | choice | Room / Chamber / Hall / Cathedral / Plate / Ambience | Hall |  | Reverb |
| `size` | Size | float | 0 .. 100 | 50 | % | Reverb |
| `decay` | Decay | float | 0.1 .. 30 (skewed) | 2.5 | s | Reverb |
| `lowDecay` | Low Decay | float | 0.25 .. 4 (skewed) | 1.2 | x | Reverb |
| `highDecay` | High Decay | float | 0.1 .. 2 (skewed) | 0.55 | x | Reverb |
| `lowCross` | Low Crossover | float | 50 .. 1000 (skewed) | 250 | Hz | Reverb |
| `highCross` | High Crossover | float | 1000 .. 16000 (skewed) | 4500 | Hz | Reverb |
| `preDelay` | Pre-Delay | float | 0 .. 500 (skewed) | 20 | ms | Reverb |
| `diffusion` | Diffusion | float | 0 .. 100 | 70 | % | Reverb |
| `modulation` | Modulation | float | 0 .. 100 | 30 | % | Reverb |
| `modRate` | Mod Rate | float | 0.05 .. 5 (skewed) | 0.5 | Hz | Reverb |
| `quality` | Density | choice | Eco (8 lines) / Standard (16 lines) / High (32 lines) | Standard (16 lines) |  | Reverb |
| `freeze` | Freeze | bool | off / on | off |  | Reverb |
| `lateLevel` | Tail Level | float | -24 .. 12 | 0 | dB | Reverb |
| `earlyLevel` | Early Level | float | -24 .. 12 | 0 | dB | Early |
| `earlyShape` | Room Shape | float | 0 .. 100 | 50 | % | Early |
| `earlyDistance` | Distance | float | 0 .. 100 | 40 | % | Early |
| `earlySpread` | Early Width | float | 0 .. 100 | 50 | % | Early |
| `earlyDamping` | Early Damping | float | 1000 .. 20000 (skewed) | 9000 | Hz | Early |
| `dlyMode` | Delay Mode | choice | Stereo / Mono / Multi-Tap | Stereo |  | Delay |
| `dlySync` | Delay Sync | bool | off / on | on |  | Delay |
| `dlyTimeL` | Delay Time L | float | 1 .. 4000 (skewed) | 375 | ms | Delay |
| `dlyTimeR` | Delay Time R | float | 1 .. 4000 (skewed) | 375 | ms | Delay |
| `dlyDivL` | Delay Note L | choice | 1/64 / 1/32T / 1/32 / 1/16T / 1/32D / 1/16 / 1/8T / 1/16D / 1/8 / 1/4T / 1/8D / 1/4 / 1/2T / 1/4D / 1/2 / 1/1T / 1/2D / 1/1 / 2/1 | 1/8D |  | Delay |
| `dlyDivR` | Delay Note R | choice | 1/64 / 1/32T / 1/32 / 1/16T / 1/32D / 1/16 / 1/8T / 1/16D / 1/8 / 1/4T / 1/8D / 1/4 / 1/2T / 1/4D / 1/2 / 1/1T / 1/2D / 1/1 / 2/1 | 1/8D |  | Delay |
| `dlyFeedback` | Delay Feedback | float | 0 .. 98 | 35 | % | Delay |
| `dlyCross` | Cross Feedback | float | 0 .. 100 | 0 | % | Delay |
| `dlyLowCut` | Delay Low Cut | float | 10 .. 2000 (skewed) | 80 | Hz | Delay |
| `dlyHighCut` | Delay High Cut | float | 500 .. 20000 (skewed) | 9000 | Hz | Delay |
| `dlyDrive` | Delay Drive | float | 0 .. 100 | 0 | % | Delay |
| `dlyDiffusion` | Delay Diffusion | float | 0 .. 100 | 0 | % | Delay |
| `dlyWow` | Wow | float | 0 .. 100 | 0 | % | Delay |
| `dlyFlutter` | Flutter | float | 0 .. 100 | 0 | % | Delay |
| `dlyDuck` | Delay Ducking | float | 0 .. 24 | 0 | dB | Delay |
| `dlyDuckThresh` | Duck Threshold | float | -60 .. 0 | -30 | dB | Delay |
| `dlyTimeMode` | Time Change | choice | Crossfade / Glide | Crossfade |  | Delay |
| `dlyFreeze` | Delay Freeze | bool | off / on | off |  | Delay |
| `dlyTap1` | Tap 1/4 | float | 0 .. 100 | 0 | % | Delay |
| `dlyTap2` | Tap 1/2 | float | 0 .. 100 | 0 | % | Delay |
| `dlyTap3` | Tap 3/4 | float | 0 .. 100 | 0 | % | Delay |
| `dlyTap4` | Tap 3/2 | float | 0 .. 100 | 0 | % | Delay |
| `ppInput` | Ping-Pong Input | choice | Left First / Right First / Stereo | Left First |  | PingPong |
| `ppStages` | Stages | int | 2 .. 4 | 2 |  | PingPong |
| `ppSync` | Ping-Pong Sync | bool | off / on | on |  | PingPong |
| `ppTime` | Ping-Pong Time | float | 1 .. 2000 (skewed) | 250 | ms | PingPong |
| `ppDiv` | Ping-Pong Note | choice | 1/64 / 1/32T / 1/32 / 1/16T / 1/32D / 1/16 / 1/8T / 1/16D / 1/8 / 1/4T / 1/8D / 1/4 / 1/2T / 1/4D / 1/2 / 1/1T / 1/2D / 1/1 / 2/1 | 1/8 |  | PingPong |
| `ppAsym` | Asymmetry | float | -50 .. 50 | 0 | % | PingPong |
| `ppFeedback` | Ping-Pong Feedback | float | 0 .. 98 | 50 | % | PingPong |
| `ppWidth` | Ping-Pong Width | float | 0 .. 100 | 100 | % | PingPong |
| `ppMono` | Mono Compat | float | 0 .. 100 | 0 | % | PingPong |
| `ppLowCut` | Ping-Pong Low Cut | float | 10 .. 2000 (skewed) | 100 | Hz | PingPong |
| `ppHighCut` | Ping-Pong High Cut | float | 500 .. 20000 (skewed) | 8000 | Hz | PingPong |
| `ppDiffusion` | Ping-Pong Diffusion | float | 0 .. 100 | 0 | % | PingPong |
| `ppMod` | Ping-Pong Mod | float | 0 .. 100 | 0 | % | PingPong |
| `ppFreeze` | Ping-Pong Freeze | bool | off / on | off |  | PingPong |
| `choVoices` | Voices | int | 1 .. 8 | 3 |  | Chorus |
| `choDelay` | Chorus Delay | float | 1 .. 40 | 14 | ms | Chorus |
| `choSpread` | Voice Spread | float | 0 .. 20 | 6 | ms | Chorus |
| `choDepth` | Chorus Depth | float | 0 .. 10 (skewed) | 2.5 | ms | Chorus |
| `choRate` | Chorus Rate | float | 0.01 .. 10 (skewed) | 0.35 | Hz | Chorus |
| `choShape` | Chorus Shape | choice | Sine / Triangle / Saw / Smooth Random / Sample & Hold | Sine |  | Chorus |
| `choRandom` | Randomness | float | 0 .. 100 | 25 | % | Chorus |
| `choStereo` | Chorus Width | float | 0 .. 100 | 100 | % | Chorus |
| `choFeedback` | Chorus Feedback | float | -70 .. 70 | 0 | % | Chorus |
| `flaMode` | Flanger Mode | choice | Classic / Through-Zero | Classic |  | Flanger |
| `flaManual` | Manual | float | 0.1 .. 10 (skewed) | 2 | ms | Flanger |
| `flaDepth` | Flanger Depth | float | 0 .. 100 | 80 | % | Flanger |
| `flaRate` | Flanger Rate | float | 0.01 .. 10 (skewed) | 0.25 | Hz | Flanger |
| `flaShape` | Flanger Shape | choice | Sine / Triangle / Saw / Smooth Random / Sample & Hold | Triangle |  | Flanger |
| `flaFeedback` | Flanger Feedback | float | -95 .. 95 | 0 | % | Flanger |
| `flaMix` | Flanger Mix | float | -100 .. 100 | 100 | % | Flanger |
| `flaPhase` | Stereo Phase | float | 0 .. 180 | 90 | deg | Flanger |
| `difAmount` | Diffuser Amount | float | 0 .. 100 | 60 | % | Diffusion |
| `difStages` | Diffuser Stages | int | 2 .. 8 | 6 |  | Diffusion |
| `difSize` | Diffuser Size | float | 2 .. 60 (skewed) | 18 | ms | Diffusion |
| `convMode` | Conv Mode | choice | Convolution / Hybrid | Convolution |  | Convolution |
| `convSource` | IR Source | choice | User IR File / Velvet Room / Velvet Hall / Velvet Cathedral / Velvet Plate / Dark Velvet Chamber / Gated Room / Gated Hall / Reverse Swell / Reverse Long / Nonlinear Burst / Bloom Space / Sparse Grain | Velvet Hall |  | Convolution |
| `convOrder` | 4-Channel Order | choice | LL LR RL RR / LL RL LR RR | LL LR RL RR |  | Convolution |
| `convLevel` | Conv Level | float | -24 .. 12 | 0 | dB | Convolution |
| `convPreDelay` | Conv Pre-Delay | float | 0 .. 500 (skewed) | 0 | ms | Convolution |
| `convStart` | IR Start | float | 0 .. 500 (skewed) | 0 | ms | Convolution |
| `convLength` | IR Length | float | 1 .. 100 | 100 | % | Convolution |
| `convReverse` | IR Reverse | bool | off / on | off |  | Convolution |
| `convLowCut` | Conv Low Cut | float | 20 .. 1000 (skewed) | 20 | Hz | Convolution |
| `convHighCut` | Conv High Cut | float | 1000 .. 20000 (skewed) | 20000 | Hz | Convolution |
| `convWidth` | Conv Width | float | 0 .. 200 | 100 | % | Convolution |
| `convSplit` | Hybrid Split | float | 40 .. 500 (skewed) | 80 | ms | Convolution |
| `convTailDecay` | Hybrid Decay | float | 0.25 .. 4 (skewed) | 1 | x | Convolution |
| `convTailLevel` | Hybrid Tail Level | float | -24 .. 12 | 0 | dB | Convolution |
| `onEarly` | Early On | bool | off / on | on |  | Routing |
| `onLate` | Tail On | bool | off / on | on |  | Routing |
| `onDelay` | Delay On | bool | off / on | off |  | Routing |
| `onPingPong` | Ping-Pong On | bool | off / on | off |  | Routing |
| `onChorus` | Chorus On | bool | off / on | off |  | Routing |
| `onFlanger` | Flanger On | bool | off / on | off |  | Routing |
| `onDiffusion` | Diffuser On | bool | off / on | off |  | Routing |
| `onConv` | Convolution On | bool | off / on | off |  | Routing |
| `snd_er_late` | Send Early Reflections > Late Tail | float | 0 .. 100 | 30 | % | Routing |
| `snd_er_dly` | Send Early Reflections > Delay | float | 0 .. 100 | 0 | % | Routing |
| `snd_er_pp` | Send Early Reflections > Ping Pong | float | 0 .. 100 | 0 | % | Routing |
| `snd_er_cho` | Send Early Reflections > Chorus | float | 0 .. 100 | 0 | % | Routing |
| `snd_er_fla` | Send Early Reflections > Flanger | float | 0 .. 100 | 0 | % | Routing |
| `snd_er_dif` | Send Early Reflections > Diffusion | float | 0 .. 100 | 0 | % | Routing |
| `snd_er_conv` | Send Early Reflections > Convolution | float | 0 .. 100 | 0 | % | Routing |
| `snd_er_out` | Send Early Reflections > Output | float | 0 .. 100 | 100 | % | Routing |
| `snd_late_er` | Send Late Tail > Early Reflections | float | 0 .. 100 | 0 | % | Routing |
| `snd_late_dly` | Send Late Tail > Delay | float | 0 .. 100 | 0 | % | Routing |
| `snd_late_pp` | Send Late Tail > Ping Pong | float | 0 .. 100 | 0 | % | Routing |
| `snd_late_cho` | Send Late Tail > Chorus | float | 0 .. 100 | 0 | % | Routing |
| `snd_late_fla` | Send Late Tail > Flanger | float | 0 .. 100 | 0 | % | Routing |
| `snd_late_dif` | Send Late Tail > Diffusion | float | 0 .. 100 | 0 | % | Routing |
| `snd_late_conv` | Send Late Tail > Convolution | float | 0 .. 100 | 0 | % | Routing |
| `snd_late_out` | Send Late Tail > Output | float | 0 .. 100 | 100 | % | Routing |
| `snd_dly_er` | Send Delay > Early Reflections | float | 0 .. 100 | 0 | % | Routing |
| `snd_dly_late` | Send Delay > Late Tail | float | 0 .. 100 | 0 | % | Routing |
| `snd_dly_pp` | Send Delay > Ping Pong | float | 0 .. 100 | 0 | % | Routing |
| `snd_dly_cho` | Send Delay > Chorus | float | 0 .. 100 | 0 | % | Routing |
| `snd_dly_fla` | Send Delay > Flanger | float | 0 .. 100 | 0 | % | Routing |
| `snd_dly_dif` | Send Delay > Diffusion | float | 0 .. 100 | 0 | % | Routing |
| `snd_dly_conv` | Send Delay > Convolution | float | 0 .. 100 | 0 | % | Routing |
| `snd_dly_out` | Send Delay > Output | float | 0 .. 100 | 0 | % | Routing |
| `snd_pp_er` | Send Ping Pong > Early Reflections | float | 0 .. 100 | 0 | % | Routing |
| `snd_pp_late` | Send Ping Pong > Late Tail | float | 0 .. 100 | 0 | % | Routing |
| `snd_pp_dly` | Send Ping Pong > Delay | float | 0 .. 100 | 0 | % | Routing |
| `snd_pp_cho` | Send Ping Pong > Chorus | float | 0 .. 100 | 0 | % | Routing |
| `snd_pp_fla` | Send Ping Pong > Flanger | float | 0 .. 100 | 0 | % | Routing |
| `snd_pp_dif` | Send Ping Pong > Diffusion | float | 0 .. 100 | 0 | % | Routing |
| `snd_pp_conv` | Send Ping Pong > Convolution | float | 0 .. 100 | 0 | % | Routing |
| `snd_pp_out` | Send Ping Pong > Output | float | 0 .. 100 | 0 | % | Routing |
| `snd_cho_er` | Send Chorus > Early Reflections | float | 0 .. 100 | 0 | % | Routing |
| `snd_cho_late` | Send Chorus > Late Tail | float | 0 .. 100 | 0 | % | Routing |
| `snd_cho_dly` | Send Chorus > Delay | float | 0 .. 100 | 0 | % | Routing |
| `snd_cho_pp` | Send Chorus > Ping Pong | float | 0 .. 100 | 0 | % | Routing |
| `snd_cho_fla` | Send Chorus > Flanger | float | 0 .. 100 | 0 | % | Routing |
| `snd_cho_dif` | Send Chorus > Diffusion | float | 0 .. 100 | 0 | % | Routing |
| `snd_cho_conv` | Send Chorus > Convolution | float | 0 .. 100 | 0 | % | Routing |
| `snd_cho_out` | Send Chorus > Output | float | 0 .. 100 | 0 | % | Routing |
| `snd_fla_er` | Send Flanger > Early Reflections | float | 0 .. 100 | 0 | % | Routing |
| `snd_fla_late` | Send Flanger > Late Tail | float | 0 .. 100 | 0 | % | Routing |
| `snd_fla_dly` | Send Flanger > Delay | float | 0 .. 100 | 0 | % | Routing |
| `snd_fla_pp` | Send Flanger > Ping Pong | float | 0 .. 100 | 0 | % | Routing |
| `snd_fla_cho` | Send Flanger > Chorus | float | 0 .. 100 | 0 | % | Routing |
| `snd_fla_dif` | Send Flanger > Diffusion | float | 0 .. 100 | 0 | % | Routing |
| `snd_fla_conv` | Send Flanger > Convolution | float | 0 .. 100 | 0 | % | Routing |
| `snd_fla_out` | Send Flanger > Output | float | 0 .. 100 | 0 | % | Routing |
| `snd_dif_er` | Send Diffusion > Early Reflections | float | 0 .. 100 | 0 | % | Routing |
| `snd_dif_late` | Send Diffusion > Late Tail | float | 0 .. 100 | 0 | % | Routing |
| `snd_dif_dly` | Send Diffusion > Delay | float | 0 .. 100 | 0 | % | Routing |
| `snd_dif_pp` | Send Diffusion > Ping Pong | float | 0 .. 100 | 0 | % | Routing |
| `snd_dif_cho` | Send Diffusion > Chorus | float | 0 .. 100 | 0 | % | Routing |
| `snd_dif_fla` | Send Diffusion > Flanger | float | 0 .. 100 | 0 | % | Routing |
| `snd_dif_conv` | Send Diffusion > Convolution | float | 0 .. 100 | 0 | % | Routing |
| `snd_dif_out` | Send Diffusion > Output | float | 0 .. 100 | 0 | % | Routing |
| `snd_conv_er` | Send Convolution > Early Reflections | float | 0 .. 100 | 0 | % | Routing |
| `snd_conv_late` | Send Convolution > Late Tail | float | 0 .. 100 | 0 | % | Routing |
| `snd_conv_dly` | Send Convolution > Delay | float | 0 .. 100 | 0 | % | Routing |
| `snd_conv_pp` | Send Convolution > Ping Pong | float | 0 .. 100 | 0 | % | Routing |
| `snd_conv_cho` | Send Convolution > Chorus | float | 0 .. 100 | 0 | % | Routing |
| `snd_conv_fla` | Send Convolution > Flanger | float | 0 .. 100 | 0 | % | Routing |
| `snd_conv_dif` | Send Convolution > Diffusion | float | 0 .. 100 | 0 | % | Routing |
| `snd_conv_out` | Send Convolution > Output | float | 0 .. 100 | 0 | % | Routing |
| `snd_in_er` | Send Input > Early Reflections | float | 0 .. 100 | 100 | % | Routing |
| `snd_in_late` | Send Input > Late Tail | float | 0 .. 100 | 100 | % | Routing |
| `snd_in_dly` | Send Input > Delay | float | 0 .. 100 | 0 | % | Routing |
| `snd_in_pp` | Send Input > Ping Pong | float | 0 .. 100 | 0 | % | Routing |
| `snd_in_cho` | Send Input > Chorus | float | 0 .. 100 | 0 | % | Routing |
| `snd_in_fla` | Send Input > Flanger | float | 0 .. 100 | 0 | % | Routing |
| `snd_in_dif` | Send Input > Diffusion | float | 0 .. 100 | 0 | % | Routing |
| `snd_in_conv` | Send Input > Convolution | float | 0 .. 100 | 0 | % | Routing |

179 parameters (107 fixed, 72 routing sends).
