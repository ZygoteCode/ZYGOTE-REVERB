# ZYGOTE REVERB — Parametri

Tabella generata da `zygote_reverb_paramdoc` a partire dalla stessa specifica usata dal plug-in
(`Source/DSP/Engine/ParameterSpecs.*`). Gli ID sono stabili: host e sessioni li memorizzano, non vanno
mai rinominati né riusati. I parametri di gruppo *Routing* `snd_<sorgente>_<destinazione>` sono le mandate
della matrice ZUEIM (vedi [ROUTING.md](ROUTING.md)). Bypass, Cycle Guard e protezione d'uscita non sono
salvati nei preset. Il gruppo *Convolution* (v0.2) controlla il nodo CONV: sorgente IR, start, lunghezza,
reverse, modo, split e ordine a 4 canali ricostruiscono il kernel fuori dall'audio thread (vedi
[CONVOLUTION_ENGINE.md](CONVOLUTION_ENGINE.md)); gli altri controlli agiscono in tempo reale.

Gruppi aggiunti nella v0.3 (vedi [EQ.md](EQ.md) e [SMART.md](SMART.md)): *EQ* (`eq<In|Er|Late|Dly|Out|Fb>…`,
interruttore generale e, per banda, on, tipo, frequenza, guadagno, Q e modo stereo; 8 bande per posizione,
3 per il feedback), *GEQ* (`geq<In|Out>…`, numero di bande, range, modo stereo e 31 cursori ISO in
percentuale del range: con 10 o 15 bande sono usati solo gli slot della griglia scelta), *DecayEq*
(10 moltiplicatori di T60 d'ottava e 2 bande parametriche di decadimento), *Smart* (ducking, guardia dei
transienti, chiarezza vocale, damping adattivo) e *Modulation* (modulation EQ di chorus e flanger).
Tutti i nuovi parametri hanno valori predefiniti neutri: un preset o una sessione della v0.2 suona
identico nella v0.3.

Aggiunti nella v0.4: `engine` (motore sonoro: *Current* o *Classic 0.3*; le sessioni e i preset salvati
prima della v0.4 si caricano con *Classic 0.3*), `freezeMode`, il gruppo *Shape* (pendenze del decadimento e
shimmer, vedi [FDN_THEORY.md](FDN_THEORY.md)), `dlyReverse`, e nel gruppo *Convolution* `convSourceB`,
`convMorph` e i cinque parametri della molla (`spr…`). `dlyTimeMode` ha tre scelte in più (Tape, Jump, Hold)
e `convSource` una (Spring Tank): i valori salvati in preset e sessioni restano validi, un'automazione
dell'host scritta su questi due parametri a scelta va invece riscritta, perché l'host la memorizza come
frazione dell'intervallo.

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
| `dlyTimeMode` | Time Change | choice | Crossfade / Glide / Tape / Jump / Hold | Crossfade |  | Delay |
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
| `convSource` | IR Source | choice | User IR File / Velvet Room / Velvet Hall / Velvet Cathedral / Velvet Plate / Dark Velvet Chamber / Gated Room / Gated Hall / Reverse Swell / Reverse Long / Nonlinear Burst / Bloom Space / Sparse Grain / Spring Tank | Velvet Hall |  | Convolution |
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
| `decEq01` | Decay 31 Hz | float | 0.25 .. 4 (skewed) | 1 | x | DecayEq |
| `decEq02` | Decay 63 Hz | float | 0.25 .. 4 (skewed) | 1 | x | DecayEq |
| `decEq03` | Decay 125 Hz | float | 0.25 .. 4 (skewed) | 1 | x | DecayEq |
| `decEq04` | Decay 250 Hz | float | 0.25 .. 4 (skewed) | 1 | x | DecayEq |
| `decEq05` | Decay 500 Hz | float | 0.25 .. 4 (skewed) | 1 | x | DecayEq |
| `decEq06` | Decay 1 kHz | float | 0.25 .. 4 (skewed) | 1 | x | DecayEq |
| `decEq07` | Decay 2 kHz | float | 0.25 .. 4 (skewed) | 1 | x | DecayEq |
| `decEq08` | Decay 4 kHz | float | 0.25 .. 4 (skewed) | 1 | x | DecayEq |
| `decEq09` | Decay 8 kHz | float | 0.25 .. 4 (skewed) | 1 | x | DecayEq |
| `decEq10` | Decay 16 kHz | float | 0.25 .. 4 (skewed) | 1 | x | DecayEq |
| `decB1On` | Decay Band 1 On | bool | off / on | off |  | DecayEq |
| `decB1Freq` | Decay Band 1 Freq | float | 20 .. 16000 (skewed) | 400 | Hz | DecayEq |
| `decB1Q` | Decay Band 1 Q | float | 0.2 .. 12 (skewed) | 1 |  | DecayEq |
| `decB1Scale` | Decay Band 1 | float | 0.1 .. 4 (skewed) | 1 | x | DecayEq |
| `decB2On` | Decay Band 2 On | bool | off / on | off |  | DecayEq |
| `decB2Freq` | Decay Band 2 Freq | float | 20 .. 16000 (skewed) | 3000 | Hz | DecayEq |
| `decB2Q` | Decay Band 2 Q | float | 0.2 .. 12 (skewed) | 1 |  | DecayEq |
| `decB2Scale` | Decay Band 2 | float | 0.1 .. 4 (skewed) | 1 | x | DecayEq |
| `modXover` | Mod Crossover | float | 50 .. 2000 (skewed) | 300 | Hz | Modulation |
| `modLowDepth` | Mod Low Depth | float | 0 .. 100 | 100 | % | Modulation |
| `duckRange` | Duck Range | float | 0 .. 24 | 0 | dB | Smart |
| `duckThresh` | Duck Threshold | float | -60 .. 0 | -24 | dB | Smart |
| `duckAttack` | Duck Attack | float | 0.1 .. 100 (skewed) | 5 | ms | Smart |
| `duckHold` | Duck Hold | float | 0 .. 500 (skewed) | 50 | ms | Smart |
| `duckRelease` | Duck Release | float | 20 .. 2000 (skewed) | 300 | ms | Smart |
| `duckSource` | Duck Source | choice | Input / Sidechain | Input |  | Smart |
| `duckTarget` | Duck Target | choice | Wet / Reverb / Late | Late |  | Smart |
| `tgAmount` | Transient Guard | float | 0 .. 24 | 0 | dB | Smart |
| `tgSensitivity` | Guard Sensitivity | float | 0 .. 100 | 50 | % | Smart |
| `tgRecovery` | Guard Recovery | float | 10 .. 500 (skewed) | 80 | ms | Smart |
| `clrDeEss` | Clarity De-Ess | float | 0 .. 18 | 0 | dB | Smart |
| `clrDeEssFreq` | De-Ess Frequency | float | 3000 .. 12000 (skewed) | 6000 | Hz | Smart |
| `clrMud` | Clarity Low-Mid | float | 0 .. 12 | 0 | dB | Smart |
| `clrMudFreq` | Low-Mid Frequency | float | 120 .. 800 (skewed) | 300 | Hz | Smart |
| `adDepth` | Adaptive Damping | float | 0 .. 18 | 0 | dB | Smart |
| `adFreq` | Damping Frequency | float | 100 .. 12000 (skewed) | 2500 | Hz | Smart |
| `adQ` | Damping Q | float | 0.3 .. 8 (skewed) | 1 |  | Smart |
| `adSensitivity` | Damping Sensitivity | float | 0 .. 100 | 50 | % | Smart |
| `adAttack` | Damping Attack | float | 1 .. 200 (skewed) | 20 | ms | Smart |
| `adRelease` | Damping Release | float | 20 .. 2000 (skewed) | 300 | ms | Smart |
| `freezeMod` | Freeze Modulation | bool | off / on | off |  | Reverb |
| `engine` | Sound Engine | choice | Current / Classic 0.3 | Current |  | Reverb |
| `freezeMode` | Freeze Mode | choice | Freeze / Infinite / Near-Infinite / Kill Input | Freeze |  | Reverb |
| `slopes` | Decay Slopes | choice | Single / Double / Triple | Single |  | Shape |
| `slope2Time` | Slope 2 Time | float | 0.05 .. 10 (skewed) | 2.5 | x | Shape |
| `slope2Level` | Slope 2 Level | float | -60 .. 6 | -15 | dB | Shape |
| `slope3Time` | Slope 3 Time | float | 0.05 .. 10 (skewed) | 0.35 | x | Shape |
| `slope3Level` | Slope 3 Level | float | -60 .. 6 | -6 | dB | Shape |
| `shimAmount` | Shimmer | float | 0 .. 100 | 0 | % | Shape |
| `shimPitch` | Shimmer Pitch | int | -24 .. 24 | 12 | st | Shape |
| `shimTone` | Shimmer Tone | float | 1000 .. 16000 (skewed) | 7000 | Hz | Shape |
| `dlyReverse` | Reverse | bool | off / on | off |  | Delay |
| `convSourceB` | IR Source B | choice | User IR File / Velvet Room / Velvet Hall / Velvet Cathedral / Velvet Plate / Dark Velvet Chamber / Gated Room / Gated Hall / Reverse Swell / Reverse Long / Nonlinear Burst / Bloom Space / Sparse Grain / Spring Tank | Velvet Plate |  | Convolution |
| `convMorph` | IR Morph | float | 0 .. 100 | 0 | % | Convolution |
| `sprDecay` | Spring Decay | float | 0.3 .. 6 (skewed) | 2.2 | s | Convolution |
| `sprEcho` | Spring Echo Time | float | 15 .. 90 | 42 | ms | Convolution |
| `sprTone` | Spring Transition | float | 1500 .. 6000 (skewed) | 4200 | Hz | Convolution |
| `sprCount` | Springs | int | 1 .. 3 | 3 |  | Convolution |
| `sprWash` | Spring Wash | float | 0 .. 100 | 50 | % | Convolution |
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
| `eqInOn` | Input EQ On | bool | off / on | off |  | EQ |
| `eqInB1On` | Input EQ B1 On | bool | off / on | off |  | EQ |
| `eqInB1Type` | Input EQ B1 Type | choice | Bell / Low Shelf / High Shelf / Low Cut 12 / Low Cut 24 / High Cut 12 / High Cut 24 / Notch / Band Pass / Tilt | Low Cut 12 |  | EQ |
| `eqInB1Freq` | Input EQ B1 Freq | float | 10 .. 20000 (skewed) | 40 | Hz | EQ |
| `eqInB1Gain` | Input EQ B1 Gain | float | -24 .. 24 | 0 | dB | EQ |
| `eqInB1Q` | Input EQ B1 Q | float | 0.1 .. 18 (skewed) | 0.707 |  | EQ |
| `eqInB1Stereo` | Input EQ B1 Stereo | choice | Stereo / Mid / Side / Left / Right | Stereo |  | EQ |
| `eqInB2On` | Input EQ B2 On | bool | off / on | off |  | EQ |
| `eqInB2Type` | Input EQ B2 Type | choice | Bell / Low Shelf / High Shelf / Low Cut 12 / Low Cut 24 / High Cut 12 / High Cut 24 / Notch / Band Pass / Tilt | Low Shelf |  | EQ |
| `eqInB2Freq` | Input EQ B2 Freq | float | 10 .. 20000 (skewed) | 120 | Hz | EQ |
| `eqInB2Gain` | Input EQ B2 Gain | float | -24 .. 24 | 0 | dB | EQ |
| `eqInB2Q` | Input EQ B2 Q | float | 0.1 .. 18 (skewed) | 0.707 |  | EQ |
| `eqInB2Stereo` | Input EQ B2 Stereo | choice | Stereo / Mid / Side / Left / Right | Stereo |  | EQ |
| `eqInB3On` | Input EQ B3 On | bool | off / on | off |  | EQ |
| `eqInB3Type` | Input EQ B3 Type | choice | Bell / Low Shelf / High Shelf / Low Cut 12 / Low Cut 24 / High Cut 12 / High Cut 24 / Notch / Band Pass / Tilt | Bell |  | EQ |
| `eqInB3Freq` | Input EQ B3 Freq | float | 10 .. 20000 (skewed) | 300 | Hz | EQ |
| `eqInB3Gain` | Input EQ B3 Gain | float | -24 .. 24 | 0 | dB | EQ |
| `eqInB3Q` | Input EQ B3 Q | float | 0.1 .. 18 (skewed) | 1 |  | EQ |
| `eqInB3Stereo` | Input EQ B3 Stereo | choice | Stereo / Mid / Side / Left / Right | Stereo |  | EQ |
| `eqInB4On` | Input EQ B4 On | bool | off / on | off |  | EQ |
| `eqInB4Type` | Input EQ B4 Type | choice | Bell / Low Shelf / High Shelf / Low Cut 12 / Low Cut 24 / High Cut 12 / High Cut 24 / Notch / Band Pass / Tilt | Bell |  | EQ |
| `eqInB4Freq` | Input EQ B4 Freq | float | 10 .. 20000 (skewed) | 800 | Hz | EQ |
| `eqInB4Gain` | Input EQ B4 Gain | float | -24 .. 24 | 0 | dB | EQ |
| `eqInB4Q` | Input EQ B4 Q | float | 0.1 .. 18 (skewed) | 1 |  | EQ |
| `eqInB4Stereo` | Input EQ B4 Stereo | choice | Stereo / Mid / Side / Left / Right | Stereo |  | EQ |
| `eqInB5On` | Input EQ B5 On | bool | off / on | off |  | EQ |
| `eqInB5Type` | Input EQ B5 Type | choice | Bell / Low Shelf / High Shelf / Low Cut 12 / Low Cut 24 / High Cut 12 / High Cut 24 / Notch / Band Pass / Tilt | Bell |  | EQ |
| `eqInB5Freq` | Input EQ B5 Freq | float | 10 .. 20000 (skewed) | 2000 | Hz | EQ |
| `eqInB5Gain` | Input EQ B5 Gain | float | -24 .. 24 | 0 | dB | EQ |
| `eqInB5Q` | Input EQ B5 Q | float | 0.1 .. 18 (skewed) | 1 |  | EQ |
| `eqInB5Stereo` | Input EQ B5 Stereo | choice | Stereo / Mid / Side / Left / Right | Stereo |  | EQ |
| `eqInB6On` | Input EQ B6 On | bool | off / on | off |  | EQ |
| `eqInB6Type` | Input EQ B6 Type | choice | Bell / Low Shelf / High Shelf / Low Cut 12 / Low Cut 24 / High Cut 12 / High Cut 24 / Notch / Band Pass / Tilt | Bell |  | EQ |
| `eqInB6Freq` | Input EQ B6 Freq | float | 10 .. 20000 (skewed) | 5000 | Hz | EQ |
| `eqInB6Gain` | Input EQ B6 Gain | float | -24 .. 24 | 0 | dB | EQ |
| `eqInB6Q` | Input EQ B6 Q | float | 0.1 .. 18 (skewed) | 1 |  | EQ |
| `eqInB6Stereo` | Input EQ B6 Stereo | choice | Stereo / Mid / Side / Left / Right | Stereo |  | EQ |
| `eqInB7On` | Input EQ B7 On | bool | off / on | off |  | EQ |
| `eqInB7Type` | Input EQ B7 Type | choice | Bell / Low Shelf / High Shelf / Low Cut 12 / Low Cut 24 / High Cut 12 / High Cut 24 / Notch / Band Pass / Tilt | High Shelf |  | EQ |
| `eqInB7Freq` | Input EQ B7 Freq | float | 10 .. 20000 (skewed) | 10000 | Hz | EQ |
| `eqInB7Gain` | Input EQ B7 Gain | float | -24 .. 24 | 0 | dB | EQ |
| `eqInB7Q` | Input EQ B7 Q | float | 0.1 .. 18 (skewed) | 0.707 |  | EQ |
| `eqInB7Stereo` | Input EQ B7 Stereo | choice | Stereo / Mid / Side / Left / Right | Stereo |  | EQ |
| `eqInB8On` | Input EQ B8 On | bool | off / on | off |  | EQ |
| `eqInB8Type` | Input EQ B8 Type | choice | Bell / Low Shelf / High Shelf / Low Cut 12 / Low Cut 24 / High Cut 12 / High Cut 24 / Notch / Band Pass / Tilt | High Cut 12 |  | EQ |
| `eqInB8Freq` | Input EQ B8 Freq | float | 10 .. 20000 (skewed) | 16000 | Hz | EQ |
| `eqInB8Gain` | Input EQ B8 Gain | float | -24 .. 24 | 0 | dB | EQ |
| `eqInB8Q` | Input EQ B8 Q | float | 0.1 .. 18 (skewed) | 0.707 |  | EQ |
| `eqInB8Stereo` | Input EQ B8 Stereo | choice | Stereo / Mid / Side / Left / Right | Stereo |  | EQ |
| `eqErOn` | Early EQ On | bool | off / on | off |  | EQ |
| `eqErB1On` | Early EQ B1 On | bool | off / on | off |  | EQ |
| `eqErB1Type` | Early EQ B1 Type | choice | Bell / Low Shelf / High Shelf / Low Cut 12 / Low Cut 24 / High Cut 12 / High Cut 24 / Notch / Band Pass / Tilt | Low Cut 12 |  | EQ |
| `eqErB1Freq` | Early EQ B1 Freq | float | 10 .. 20000 (skewed) | 40 | Hz | EQ |
| `eqErB1Gain` | Early EQ B1 Gain | float | -24 .. 24 | 0 | dB | EQ |
| `eqErB1Q` | Early EQ B1 Q | float | 0.1 .. 18 (skewed) | 0.707 |  | EQ |
| `eqErB1Stereo` | Early EQ B1 Stereo | choice | Stereo / Mid / Side / Left / Right | Stereo |  | EQ |
| `eqErB2On` | Early EQ B2 On | bool | off / on | off |  | EQ |
| `eqErB2Type` | Early EQ B2 Type | choice | Bell / Low Shelf / High Shelf / Low Cut 12 / Low Cut 24 / High Cut 12 / High Cut 24 / Notch / Band Pass / Tilt | Low Shelf |  | EQ |
| `eqErB2Freq` | Early EQ B2 Freq | float | 10 .. 20000 (skewed) | 120 | Hz | EQ |
| `eqErB2Gain` | Early EQ B2 Gain | float | -24 .. 24 | 0 | dB | EQ |
| `eqErB2Q` | Early EQ B2 Q | float | 0.1 .. 18 (skewed) | 0.707 |  | EQ |
| `eqErB2Stereo` | Early EQ B2 Stereo | choice | Stereo / Mid / Side / Left / Right | Stereo |  | EQ |
| `eqErB3On` | Early EQ B3 On | bool | off / on | off |  | EQ |
| `eqErB3Type` | Early EQ B3 Type | choice | Bell / Low Shelf / High Shelf / Low Cut 12 / Low Cut 24 / High Cut 12 / High Cut 24 / Notch / Band Pass / Tilt | Bell |  | EQ |
| `eqErB3Freq` | Early EQ B3 Freq | float | 10 .. 20000 (skewed) | 300 | Hz | EQ |
| `eqErB3Gain` | Early EQ B3 Gain | float | -24 .. 24 | 0 | dB | EQ |
| `eqErB3Q` | Early EQ B3 Q | float | 0.1 .. 18 (skewed) | 1 |  | EQ |
| `eqErB3Stereo` | Early EQ B3 Stereo | choice | Stereo / Mid / Side / Left / Right | Stereo |  | EQ |
| `eqErB4On` | Early EQ B4 On | bool | off / on | off |  | EQ |
| `eqErB4Type` | Early EQ B4 Type | choice | Bell / Low Shelf / High Shelf / Low Cut 12 / Low Cut 24 / High Cut 12 / High Cut 24 / Notch / Band Pass / Tilt | Bell |  | EQ |
| `eqErB4Freq` | Early EQ B4 Freq | float | 10 .. 20000 (skewed) | 800 | Hz | EQ |
| `eqErB4Gain` | Early EQ B4 Gain | float | -24 .. 24 | 0 | dB | EQ |
| `eqErB4Q` | Early EQ B4 Q | float | 0.1 .. 18 (skewed) | 1 |  | EQ |
| `eqErB4Stereo` | Early EQ B4 Stereo | choice | Stereo / Mid / Side / Left / Right | Stereo |  | EQ |
| `eqErB5On` | Early EQ B5 On | bool | off / on | off |  | EQ |
| `eqErB5Type` | Early EQ B5 Type | choice | Bell / Low Shelf / High Shelf / Low Cut 12 / Low Cut 24 / High Cut 12 / High Cut 24 / Notch / Band Pass / Tilt | Bell |  | EQ |
| `eqErB5Freq` | Early EQ B5 Freq | float | 10 .. 20000 (skewed) | 2000 | Hz | EQ |
| `eqErB5Gain` | Early EQ B5 Gain | float | -24 .. 24 | 0 | dB | EQ |
| `eqErB5Q` | Early EQ B5 Q | float | 0.1 .. 18 (skewed) | 1 |  | EQ |
| `eqErB5Stereo` | Early EQ B5 Stereo | choice | Stereo / Mid / Side / Left / Right | Stereo |  | EQ |
| `eqErB6On` | Early EQ B6 On | bool | off / on | off |  | EQ |
| `eqErB6Type` | Early EQ B6 Type | choice | Bell / Low Shelf / High Shelf / Low Cut 12 / Low Cut 24 / High Cut 12 / High Cut 24 / Notch / Band Pass / Tilt | Bell |  | EQ |
| `eqErB6Freq` | Early EQ B6 Freq | float | 10 .. 20000 (skewed) | 5000 | Hz | EQ |
| `eqErB6Gain` | Early EQ B6 Gain | float | -24 .. 24 | 0 | dB | EQ |
| `eqErB6Q` | Early EQ B6 Q | float | 0.1 .. 18 (skewed) | 1 |  | EQ |
| `eqErB6Stereo` | Early EQ B6 Stereo | choice | Stereo / Mid / Side / Left / Right | Stereo |  | EQ |
| `eqErB7On` | Early EQ B7 On | bool | off / on | off |  | EQ |
| `eqErB7Type` | Early EQ B7 Type | choice | Bell / Low Shelf / High Shelf / Low Cut 12 / Low Cut 24 / High Cut 12 / High Cut 24 / Notch / Band Pass / Tilt | High Shelf |  | EQ |
| `eqErB7Freq` | Early EQ B7 Freq | float | 10 .. 20000 (skewed) | 10000 | Hz | EQ |
| `eqErB7Gain` | Early EQ B7 Gain | float | -24 .. 24 | 0 | dB | EQ |
| `eqErB7Q` | Early EQ B7 Q | float | 0.1 .. 18 (skewed) | 0.707 |  | EQ |
| `eqErB7Stereo` | Early EQ B7 Stereo | choice | Stereo / Mid / Side / Left / Right | Stereo |  | EQ |
| `eqErB8On` | Early EQ B8 On | bool | off / on | off |  | EQ |
| `eqErB8Type` | Early EQ B8 Type | choice | Bell / Low Shelf / High Shelf / Low Cut 12 / Low Cut 24 / High Cut 12 / High Cut 24 / Notch / Band Pass / Tilt | High Cut 12 |  | EQ |
| `eqErB8Freq` | Early EQ B8 Freq | float | 10 .. 20000 (skewed) | 16000 | Hz | EQ |
| `eqErB8Gain` | Early EQ B8 Gain | float | -24 .. 24 | 0 | dB | EQ |
| `eqErB8Q` | Early EQ B8 Q | float | 0.1 .. 18 (skewed) | 0.707 |  | EQ |
| `eqErB8Stereo` | Early EQ B8 Stereo | choice | Stereo / Mid / Side / Left / Right | Stereo |  | EQ |
| `eqLateOn` | Late EQ On | bool | off / on | off |  | EQ |
| `eqLateB1On` | Late EQ B1 On | bool | off / on | off |  | EQ |
| `eqLateB1Type` | Late EQ B1 Type | choice | Bell / Low Shelf / High Shelf / Low Cut 12 / Low Cut 24 / High Cut 12 / High Cut 24 / Notch / Band Pass / Tilt | Low Cut 12 |  | EQ |
| `eqLateB1Freq` | Late EQ B1 Freq | float | 10 .. 20000 (skewed) | 40 | Hz | EQ |
| `eqLateB1Gain` | Late EQ B1 Gain | float | -24 .. 24 | 0 | dB | EQ |
| `eqLateB1Q` | Late EQ B1 Q | float | 0.1 .. 18 (skewed) | 0.707 |  | EQ |
| `eqLateB1Stereo` | Late EQ B1 Stereo | choice | Stereo / Mid / Side / Left / Right | Stereo |  | EQ |
| `eqLateB2On` | Late EQ B2 On | bool | off / on | off |  | EQ |
| `eqLateB2Type` | Late EQ B2 Type | choice | Bell / Low Shelf / High Shelf / Low Cut 12 / Low Cut 24 / High Cut 12 / High Cut 24 / Notch / Band Pass / Tilt | Low Shelf |  | EQ |
| `eqLateB2Freq` | Late EQ B2 Freq | float | 10 .. 20000 (skewed) | 120 | Hz | EQ |
| `eqLateB2Gain` | Late EQ B2 Gain | float | -24 .. 24 | 0 | dB | EQ |
| `eqLateB2Q` | Late EQ B2 Q | float | 0.1 .. 18 (skewed) | 0.707 |  | EQ |
| `eqLateB2Stereo` | Late EQ B2 Stereo | choice | Stereo / Mid / Side / Left / Right | Stereo |  | EQ |
| `eqLateB3On` | Late EQ B3 On | bool | off / on | off |  | EQ |
| `eqLateB3Type` | Late EQ B3 Type | choice | Bell / Low Shelf / High Shelf / Low Cut 12 / Low Cut 24 / High Cut 12 / High Cut 24 / Notch / Band Pass / Tilt | Bell |  | EQ |
| `eqLateB3Freq` | Late EQ B3 Freq | float | 10 .. 20000 (skewed) | 300 | Hz | EQ |
| `eqLateB3Gain` | Late EQ B3 Gain | float | -24 .. 24 | 0 | dB | EQ |
| `eqLateB3Q` | Late EQ B3 Q | float | 0.1 .. 18 (skewed) | 1 |  | EQ |
| `eqLateB3Stereo` | Late EQ B3 Stereo | choice | Stereo / Mid / Side / Left / Right | Stereo |  | EQ |
| `eqLateB4On` | Late EQ B4 On | bool | off / on | off |  | EQ |
| `eqLateB4Type` | Late EQ B4 Type | choice | Bell / Low Shelf / High Shelf / Low Cut 12 / Low Cut 24 / High Cut 12 / High Cut 24 / Notch / Band Pass / Tilt | Bell |  | EQ |
| `eqLateB4Freq` | Late EQ B4 Freq | float | 10 .. 20000 (skewed) | 800 | Hz | EQ |
| `eqLateB4Gain` | Late EQ B4 Gain | float | -24 .. 24 | 0 | dB | EQ |
| `eqLateB4Q` | Late EQ B4 Q | float | 0.1 .. 18 (skewed) | 1 |  | EQ |
| `eqLateB4Stereo` | Late EQ B4 Stereo | choice | Stereo / Mid / Side / Left / Right | Stereo |  | EQ |
| `eqLateB5On` | Late EQ B5 On | bool | off / on | off |  | EQ |
| `eqLateB5Type` | Late EQ B5 Type | choice | Bell / Low Shelf / High Shelf / Low Cut 12 / Low Cut 24 / High Cut 12 / High Cut 24 / Notch / Band Pass / Tilt | Bell |  | EQ |
| `eqLateB5Freq` | Late EQ B5 Freq | float | 10 .. 20000 (skewed) | 2000 | Hz | EQ |
| `eqLateB5Gain` | Late EQ B5 Gain | float | -24 .. 24 | 0 | dB | EQ |
| `eqLateB5Q` | Late EQ B5 Q | float | 0.1 .. 18 (skewed) | 1 |  | EQ |
| `eqLateB5Stereo` | Late EQ B5 Stereo | choice | Stereo / Mid / Side / Left / Right | Stereo |  | EQ |
| `eqLateB6On` | Late EQ B6 On | bool | off / on | off |  | EQ |
| `eqLateB6Type` | Late EQ B6 Type | choice | Bell / Low Shelf / High Shelf / Low Cut 12 / Low Cut 24 / High Cut 12 / High Cut 24 / Notch / Band Pass / Tilt | Bell |  | EQ |
| `eqLateB6Freq` | Late EQ B6 Freq | float | 10 .. 20000 (skewed) | 5000 | Hz | EQ |
| `eqLateB6Gain` | Late EQ B6 Gain | float | -24 .. 24 | 0 | dB | EQ |
| `eqLateB6Q` | Late EQ B6 Q | float | 0.1 .. 18 (skewed) | 1 |  | EQ |
| `eqLateB6Stereo` | Late EQ B6 Stereo | choice | Stereo / Mid / Side / Left / Right | Stereo |  | EQ |
| `eqLateB7On` | Late EQ B7 On | bool | off / on | off |  | EQ |
| `eqLateB7Type` | Late EQ B7 Type | choice | Bell / Low Shelf / High Shelf / Low Cut 12 / Low Cut 24 / High Cut 12 / High Cut 24 / Notch / Band Pass / Tilt | High Shelf |  | EQ |
| `eqLateB7Freq` | Late EQ B7 Freq | float | 10 .. 20000 (skewed) | 10000 | Hz | EQ |
| `eqLateB7Gain` | Late EQ B7 Gain | float | -24 .. 24 | 0 | dB | EQ |
| `eqLateB7Q` | Late EQ B7 Q | float | 0.1 .. 18 (skewed) | 0.707 |  | EQ |
| `eqLateB7Stereo` | Late EQ B7 Stereo | choice | Stereo / Mid / Side / Left / Right | Stereo |  | EQ |
| `eqLateB8On` | Late EQ B8 On | bool | off / on | off |  | EQ |
| `eqLateB8Type` | Late EQ B8 Type | choice | Bell / Low Shelf / High Shelf / Low Cut 12 / Low Cut 24 / High Cut 12 / High Cut 24 / Notch / Band Pass / Tilt | High Cut 12 |  | EQ |
| `eqLateB8Freq` | Late EQ B8 Freq | float | 10 .. 20000 (skewed) | 16000 | Hz | EQ |
| `eqLateB8Gain` | Late EQ B8 Gain | float | -24 .. 24 | 0 | dB | EQ |
| `eqLateB8Q` | Late EQ B8 Q | float | 0.1 .. 18 (skewed) | 0.707 |  | EQ |
| `eqLateB8Stereo` | Late EQ B8 Stereo | choice | Stereo / Mid / Side / Left / Right | Stereo |  | EQ |
| `eqDlyOn` | Delay EQ On | bool | off / on | off |  | EQ |
| `eqDlyB1On` | Delay EQ B1 On | bool | off / on | off |  | EQ |
| `eqDlyB1Type` | Delay EQ B1 Type | choice | Bell / Low Shelf / High Shelf / Low Cut 12 / Low Cut 24 / High Cut 12 / High Cut 24 / Notch / Band Pass / Tilt | Low Cut 12 |  | EQ |
| `eqDlyB1Freq` | Delay EQ B1 Freq | float | 10 .. 20000 (skewed) | 40 | Hz | EQ |
| `eqDlyB1Gain` | Delay EQ B1 Gain | float | -24 .. 24 | 0 | dB | EQ |
| `eqDlyB1Q` | Delay EQ B1 Q | float | 0.1 .. 18 (skewed) | 0.707 |  | EQ |
| `eqDlyB1Stereo` | Delay EQ B1 Stereo | choice | Stereo / Mid / Side / Left / Right | Stereo |  | EQ |
| `eqDlyB2On` | Delay EQ B2 On | bool | off / on | off |  | EQ |
| `eqDlyB2Type` | Delay EQ B2 Type | choice | Bell / Low Shelf / High Shelf / Low Cut 12 / Low Cut 24 / High Cut 12 / High Cut 24 / Notch / Band Pass / Tilt | Low Shelf |  | EQ |
| `eqDlyB2Freq` | Delay EQ B2 Freq | float | 10 .. 20000 (skewed) | 120 | Hz | EQ |
| `eqDlyB2Gain` | Delay EQ B2 Gain | float | -24 .. 24 | 0 | dB | EQ |
| `eqDlyB2Q` | Delay EQ B2 Q | float | 0.1 .. 18 (skewed) | 0.707 |  | EQ |
| `eqDlyB2Stereo` | Delay EQ B2 Stereo | choice | Stereo / Mid / Side / Left / Right | Stereo |  | EQ |
| `eqDlyB3On` | Delay EQ B3 On | bool | off / on | off |  | EQ |
| `eqDlyB3Type` | Delay EQ B3 Type | choice | Bell / Low Shelf / High Shelf / Low Cut 12 / Low Cut 24 / High Cut 12 / High Cut 24 / Notch / Band Pass / Tilt | Bell |  | EQ |
| `eqDlyB3Freq` | Delay EQ B3 Freq | float | 10 .. 20000 (skewed) | 300 | Hz | EQ |
| `eqDlyB3Gain` | Delay EQ B3 Gain | float | -24 .. 24 | 0 | dB | EQ |
| `eqDlyB3Q` | Delay EQ B3 Q | float | 0.1 .. 18 (skewed) | 1 |  | EQ |
| `eqDlyB3Stereo` | Delay EQ B3 Stereo | choice | Stereo / Mid / Side / Left / Right | Stereo |  | EQ |
| `eqDlyB4On` | Delay EQ B4 On | bool | off / on | off |  | EQ |
| `eqDlyB4Type` | Delay EQ B4 Type | choice | Bell / Low Shelf / High Shelf / Low Cut 12 / Low Cut 24 / High Cut 12 / High Cut 24 / Notch / Band Pass / Tilt | Bell |  | EQ |
| `eqDlyB4Freq` | Delay EQ B4 Freq | float | 10 .. 20000 (skewed) | 800 | Hz | EQ |
| `eqDlyB4Gain` | Delay EQ B4 Gain | float | -24 .. 24 | 0 | dB | EQ |
| `eqDlyB4Q` | Delay EQ B4 Q | float | 0.1 .. 18 (skewed) | 1 |  | EQ |
| `eqDlyB4Stereo` | Delay EQ B4 Stereo | choice | Stereo / Mid / Side / Left / Right | Stereo |  | EQ |
| `eqDlyB5On` | Delay EQ B5 On | bool | off / on | off |  | EQ |
| `eqDlyB5Type` | Delay EQ B5 Type | choice | Bell / Low Shelf / High Shelf / Low Cut 12 / Low Cut 24 / High Cut 12 / High Cut 24 / Notch / Band Pass / Tilt | Bell |  | EQ |
| `eqDlyB5Freq` | Delay EQ B5 Freq | float | 10 .. 20000 (skewed) | 2000 | Hz | EQ |
| `eqDlyB5Gain` | Delay EQ B5 Gain | float | -24 .. 24 | 0 | dB | EQ |
| `eqDlyB5Q` | Delay EQ B5 Q | float | 0.1 .. 18 (skewed) | 1 |  | EQ |
| `eqDlyB5Stereo` | Delay EQ B5 Stereo | choice | Stereo / Mid / Side / Left / Right | Stereo |  | EQ |
| `eqDlyB6On` | Delay EQ B6 On | bool | off / on | off |  | EQ |
| `eqDlyB6Type` | Delay EQ B6 Type | choice | Bell / Low Shelf / High Shelf / Low Cut 12 / Low Cut 24 / High Cut 12 / High Cut 24 / Notch / Band Pass / Tilt | Bell |  | EQ |
| `eqDlyB6Freq` | Delay EQ B6 Freq | float | 10 .. 20000 (skewed) | 5000 | Hz | EQ |
| `eqDlyB6Gain` | Delay EQ B6 Gain | float | -24 .. 24 | 0 | dB | EQ |
| `eqDlyB6Q` | Delay EQ B6 Q | float | 0.1 .. 18 (skewed) | 1 |  | EQ |
| `eqDlyB6Stereo` | Delay EQ B6 Stereo | choice | Stereo / Mid / Side / Left / Right | Stereo |  | EQ |
| `eqDlyB7On` | Delay EQ B7 On | bool | off / on | off |  | EQ |
| `eqDlyB7Type` | Delay EQ B7 Type | choice | Bell / Low Shelf / High Shelf / Low Cut 12 / Low Cut 24 / High Cut 12 / High Cut 24 / Notch / Band Pass / Tilt | High Shelf |  | EQ |
| `eqDlyB7Freq` | Delay EQ B7 Freq | float | 10 .. 20000 (skewed) | 10000 | Hz | EQ |
| `eqDlyB7Gain` | Delay EQ B7 Gain | float | -24 .. 24 | 0 | dB | EQ |
| `eqDlyB7Q` | Delay EQ B7 Q | float | 0.1 .. 18 (skewed) | 0.707 |  | EQ |
| `eqDlyB7Stereo` | Delay EQ B7 Stereo | choice | Stereo / Mid / Side / Left / Right | Stereo |  | EQ |
| `eqDlyB8On` | Delay EQ B8 On | bool | off / on | off |  | EQ |
| `eqDlyB8Type` | Delay EQ B8 Type | choice | Bell / Low Shelf / High Shelf / Low Cut 12 / Low Cut 24 / High Cut 12 / High Cut 24 / Notch / Band Pass / Tilt | High Cut 12 |  | EQ |
| `eqDlyB8Freq` | Delay EQ B8 Freq | float | 10 .. 20000 (skewed) | 16000 | Hz | EQ |
| `eqDlyB8Gain` | Delay EQ B8 Gain | float | -24 .. 24 | 0 | dB | EQ |
| `eqDlyB8Q` | Delay EQ B8 Q | float | 0.1 .. 18 (skewed) | 0.707 |  | EQ |
| `eqDlyB8Stereo` | Delay EQ B8 Stereo | choice | Stereo / Mid / Side / Left / Right | Stereo |  | EQ |
| `eqOutOn` | Output EQ On | bool | off / on | off |  | EQ |
| `eqOutB1On` | Output EQ B1 On | bool | off / on | off |  | EQ |
| `eqOutB1Type` | Output EQ B1 Type | choice | Bell / Low Shelf / High Shelf / Low Cut 12 / Low Cut 24 / High Cut 12 / High Cut 24 / Notch / Band Pass / Tilt | Low Cut 12 |  | EQ |
| `eqOutB1Freq` | Output EQ B1 Freq | float | 10 .. 20000 (skewed) | 40 | Hz | EQ |
| `eqOutB1Gain` | Output EQ B1 Gain | float | -24 .. 24 | 0 | dB | EQ |
| `eqOutB1Q` | Output EQ B1 Q | float | 0.1 .. 18 (skewed) | 0.707 |  | EQ |
| `eqOutB1Stereo` | Output EQ B1 Stereo | choice | Stereo / Mid / Side / Left / Right | Stereo |  | EQ |
| `eqOutB2On` | Output EQ B2 On | bool | off / on | off |  | EQ |
| `eqOutB2Type` | Output EQ B2 Type | choice | Bell / Low Shelf / High Shelf / Low Cut 12 / Low Cut 24 / High Cut 12 / High Cut 24 / Notch / Band Pass / Tilt | Low Shelf |  | EQ |
| `eqOutB2Freq` | Output EQ B2 Freq | float | 10 .. 20000 (skewed) | 120 | Hz | EQ |
| `eqOutB2Gain` | Output EQ B2 Gain | float | -24 .. 24 | 0 | dB | EQ |
| `eqOutB2Q` | Output EQ B2 Q | float | 0.1 .. 18 (skewed) | 0.707 |  | EQ |
| `eqOutB2Stereo` | Output EQ B2 Stereo | choice | Stereo / Mid / Side / Left / Right | Stereo |  | EQ |
| `eqOutB3On` | Output EQ B3 On | bool | off / on | off |  | EQ |
| `eqOutB3Type` | Output EQ B3 Type | choice | Bell / Low Shelf / High Shelf / Low Cut 12 / Low Cut 24 / High Cut 12 / High Cut 24 / Notch / Band Pass / Tilt | Bell |  | EQ |
| `eqOutB3Freq` | Output EQ B3 Freq | float | 10 .. 20000 (skewed) | 300 | Hz | EQ |
| `eqOutB3Gain` | Output EQ B3 Gain | float | -24 .. 24 | 0 | dB | EQ |
| `eqOutB3Q` | Output EQ B3 Q | float | 0.1 .. 18 (skewed) | 1 |  | EQ |
| `eqOutB3Stereo` | Output EQ B3 Stereo | choice | Stereo / Mid / Side / Left / Right | Stereo |  | EQ |
| `eqOutB4On` | Output EQ B4 On | bool | off / on | off |  | EQ |
| `eqOutB4Type` | Output EQ B4 Type | choice | Bell / Low Shelf / High Shelf / Low Cut 12 / Low Cut 24 / High Cut 12 / High Cut 24 / Notch / Band Pass / Tilt | Bell |  | EQ |
| `eqOutB4Freq` | Output EQ B4 Freq | float | 10 .. 20000 (skewed) | 800 | Hz | EQ |
| `eqOutB4Gain` | Output EQ B4 Gain | float | -24 .. 24 | 0 | dB | EQ |
| `eqOutB4Q` | Output EQ B4 Q | float | 0.1 .. 18 (skewed) | 1 |  | EQ |
| `eqOutB4Stereo` | Output EQ B4 Stereo | choice | Stereo / Mid / Side / Left / Right | Stereo |  | EQ |
| `eqOutB5On` | Output EQ B5 On | bool | off / on | off |  | EQ |
| `eqOutB5Type` | Output EQ B5 Type | choice | Bell / Low Shelf / High Shelf / Low Cut 12 / Low Cut 24 / High Cut 12 / High Cut 24 / Notch / Band Pass / Tilt | Bell |  | EQ |
| `eqOutB5Freq` | Output EQ B5 Freq | float | 10 .. 20000 (skewed) | 2000 | Hz | EQ |
| `eqOutB5Gain` | Output EQ B5 Gain | float | -24 .. 24 | 0 | dB | EQ |
| `eqOutB5Q` | Output EQ B5 Q | float | 0.1 .. 18 (skewed) | 1 |  | EQ |
| `eqOutB5Stereo` | Output EQ B5 Stereo | choice | Stereo / Mid / Side / Left / Right | Stereo |  | EQ |
| `eqOutB6On` | Output EQ B6 On | bool | off / on | off |  | EQ |
| `eqOutB6Type` | Output EQ B6 Type | choice | Bell / Low Shelf / High Shelf / Low Cut 12 / Low Cut 24 / High Cut 12 / High Cut 24 / Notch / Band Pass / Tilt | Bell |  | EQ |
| `eqOutB6Freq` | Output EQ B6 Freq | float | 10 .. 20000 (skewed) | 5000 | Hz | EQ |
| `eqOutB6Gain` | Output EQ B6 Gain | float | -24 .. 24 | 0 | dB | EQ |
| `eqOutB6Q` | Output EQ B6 Q | float | 0.1 .. 18 (skewed) | 1 |  | EQ |
| `eqOutB6Stereo` | Output EQ B6 Stereo | choice | Stereo / Mid / Side / Left / Right | Stereo |  | EQ |
| `eqOutB7On` | Output EQ B7 On | bool | off / on | off |  | EQ |
| `eqOutB7Type` | Output EQ B7 Type | choice | Bell / Low Shelf / High Shelf / Low Cut 12 / Low Cut 24 / High Cut 12 / High Cut 24 / Notch / Band Pass / Tilt | High Shelf |  | EQ |
| `eqOutB7Freq` | Output EQ B7 Freq | float | 10 .. 20000 (skewed) | 10000 | Hz | EQ |
| `eqOutB7Gain` | Output EQ B7 Gain | float | -24 .. 24 | 0 | dB | EQ |
| `eqOutB7Q` | Output EQ B7 Q | float | 0.1 .. 18 (skewed) | 0.707 |  | EQ |
| `eqOutB7Stereo` | Output EQ B7 Stereo | choice | Stereo / Mid / Side / Left / Right | Stereo |  | EQ |
| `eqOutB8On` | Output EQ B8 On | bool | off / on | off |  | EQ |
| `eqOutB8Type` | Output EQ B8 Type | choice | Bell / Low Shelf / High Shelf / Low Cut 12 / Low Cut 24 / High Cut 12 / High Cut 24 / Notch / Band Pass / Tilt | High Cut 12 |  | EQ |
| `eqOutB8Freq` | Output EQ B8 Freq | float | 10 .. 20000 (skewed) | 16000 | Hz | EQ |
| `eqOutB8Gain` | Output EQ B8 Gain | float | -24 .. 24 | 0 | dB | EQ |
| `eqOutB8Q` | Output EQ B8 Q | float | 0.1 .. 18 (skewed) | 0.707 |  | EQ |
| `eqOutB8Stereo` | Output EQ B8 Stereo | choice | Stereo / Mid / Side / Left / Right | Stereo |  | EQ |
| `eqFbOn` | Feedback EQ On | bool | off / on | off |  | EQ |
| `eqFbB1On` | Feedback EQ B1 On | bool | off / on | off |  | EQ |
| `eqFbB1Type` | Feedback EQ B1 Type | choice | Bell / Low Shelf / High Shelf / Low Cut 12 / Low Cut 24 / High Cut 12 / High Cut 24 / Notch / Band Pass / Tilt | Low Shelf |  | EQ |
| `eqFbB1Freq` | Feedback EQ B1 Freq | float | 10 .. 20000 (skewed) | 300 | Hz | EQ |
| `eqFbB1Gain` | Feedback EQ B1 Gain | float | -24 .. 24 | 0 | dB | EQ |
| `eqFbB1Q` | Feedback EQ B1 Q | float | 0.1 .. 18 (skewed) | 0.707 |  | EQ |
| `eqFbB1Stereo` | Feedback EQ B1 Stereo | choice | Stereo / Mid / Side / Left / Right | Stereo |  | EQ |
| `eqFbB2On` | Feedback EQ B2 On | bool | off / on | off |  | EQ |
| `eqFbB2Type` | Feedback EQ B2 Type | choice | Bell / Low Shelf / High Shelf / Low Cut 12 / Low Cut 24 / High Cut 12 / High Cut 24 / Notch / Band Pass / Tilt | Bell |  | EQ |
| `eqFbB2Freq` | Feedback EQ B2 Freq | float | 10 .. 20000 (skewed) | 1500 | Hz | EQ |
| `eqFbB2Gain` | Feedback EQ B2 Gain | float | -24 .. 24 | 0 | dB | EQ |
| `eqFbB2Q` | Feedback EQ B2 Q | float | 0.1 .. 18 (skewed) | 1 |  | EQ |
| `eqFbB2Stereo` | Feedback EQ B2 Stereo | choice | Stereo / Mid / Side / Left / Right | Stereo |  | EQ |
| `eqFbB3On` | Feedback EQ B3 On | bool | off / on | off |  | EQ |
| `eqFbB3Type` | Feedback EQ B3 Type | choice | Bell / Low Shelf / High Shelf / Low Cut 12 / Low Cut 24 / High Cut 12 / High Cut 24 / Notch / Band Pass / Tilt | High Shelf |  | EQ |
| `eqFbB3Freq` | Feedback EQ B3 Freq | float | 10 .. 20000 (skewed) | 6000 | Hz | EQ |
| `eqFbB3Gain` | Feedback EQ B3 Gain | float | -24 .. 24 | 0 | dB | EQ |
| `eqFbB3Q` | Feedback EQ B3 Q | float | 0.1 .. 18 (skewed) | 0.707 |  | EQ |
| `eqFbB3Stereo` | Feedback EQ B3 Stereo | choice | Stereo / Mid / Side / Left / Right | Stereo |  | EQ |
| `geqInBands` | Input GEQ Bands | choice | Off / 10 Bands / 15 Bands / 31 Bands | Off |  | GEQ |
| `geqInRange` | Input GEQ Range | choice | 6 dB / 12 dB / 18 dB | 12 dB |  | GEQ |
| `geqInStereo` | Input GEQ Stereo | choice | Stereo / Mid / Side / Left / Right | Stereo |  | GEQ |
| `geqInS01` | Input GEQ 20 Hz | float | -100 .. 100 | 0 | % | GEQ |
| `geqInS02` | Input GEQ 25 Hz | float | -100 .. 100 | 0 | % | GEQ |
| `geqInS03` | Input GEQ 31.5 Hz | float | -100 .. 100 | 0 | % | GEQ |
| `geqInS04` | Input GEQ 40 Hz | float | -100 .. 100 | 0 | % | GEQ |
| `geqInS05` | Input GEQ 50 Hz | float | -100 .. 100 | 0 | % | GEQ |
| `geqInS06` | Input GEQ 63 Hz | float | -100 .. 100 | 0 | % | GEQ |
| `geqInS07` | Input GEQ 80 Hz | float | -100 .. 100 | 0 | % | GEQ |
| `geqInS08` | Input GEQ 100 Hz | float | -100 .. 100 | 0 | % | GEQ |
| `geqInS09` | Input GEQ 125 Hz | float | -100 .. 100 | 0 | % | GEQ |
| `geqInS10` | Input GEQ 160 Hz | float | -100 .. 100 | 0 | % | GEQ |
| `geqInS11` | Input GEQ 200 Hz | float | -100 .. 100 | 0 | % | GEQ |
| `geqInS12` | Input GEQ 250 Hz | float | -100 .. 100 | 0 | % | GEQ |
| `geqInS13` | Input GEQ 315 Hz | float | -100 .. 100 | 0 | % | GEQ |
| `geqInS14` | Input GEQ 400 Hz | float | -100 .. 100 | 0 | % | GEQ |
| `geqInS15` | Input GEQ 500 Hz | float | -100 .. 100 | 0 | % | GEQ |
| `geqInS16` | Input GEQ 630 Hz | float | -100 .. 100 | 0 | % | GEQ |
| `geqInS17` | Input GEQ 800 Hz | float | -100 .. 100 | 0 | % | GEQ |
| `geqInS18` | Input GEQ 1 kHz | float | -100 .. 100 | 0 | % | GEQ |
| `geqInS19` | Input GEQ 1.2 kHz | float | -100 .. 100 | 0 | % | GEQ |
| `geqInS20` | Input GEQ 1.6 kHz | float | -100 .. 100 | 0 | % | GEQ |
| `geqInS21` | Input GEQ 2 kHz | float | -100 .. 100 | 0 | % | GEQ |
| `geqInS22` | Input GEQ 2.5 kHz | float | -100 .. 100 | 0 | % | GEQ |
| `geqInS23` | Input GEQ 3.1 kHz | float | -100 .. 100 | 0 | % | GEQ |
| `geqInS24` | Input GEQ 4 kHz | float | -100 .. 100 | 0 | % | GEQ |
| `geqInS25` | Input GEQ 5 kHz | float | -100 .. 100 | 0 | % | GEQ |
| `geqInS26` | Input GEQ 6.3 kHz | float | -100 .. 100 | 0 | % | GEQ |
| `geqInS27` | Input GEQ 8 kHz | float | -100 .. 100 | 0 | % | GEQ |
| `geqInS28` | Input GEQ 10 kHz | float | -100 .. 100 | 0 | % | GEQ |
| `geqInS29` | Input GEQ 12 kHz | float | -100 .. 100 | 0 | % | GEQ |
| `geqInS30` | Input GEQ 16 kHz | float | -100 .. 100 | 0 | % | GEQ |
| `geqInS31` | Input GEQ 20 kHz | float | -100 .. 100 | 0 | % | GEQ |
| `geqOutBands` | Output GEQ Bands | choice | Off / 10 Bands / 15 Bands / 31 Bands | Off |  | GEQ |
| `geqOutRange` | Output GEQ Range | choice | 6 dB / 12 dB / 18 dB | 12 dB |  | GEQ |
| `geqOutStereo` | Output GEQ Stereo | choice | Stereo / Mid / Side / Left / Right | Stereo |  | GEQ |
| `geqOutS01` | Output GEQ 20 Hz | float | -100 .. 100 | 0 | % | GEQ |
| `geqOutS02` | Output GEQ 25 Hz | float | -100 .. 100 | 0 | % | GEQ |
| `geqOutS03` | Output GEQ 31.5 Hz | float | -100 .. 100 | 0 | % | GEQ |
| `geqOutS04` | Output GEQ 40 Hz | float | -100 .. 100 | 0 | % | GEQ |
| `geqOutS05` | Output GEQ 50 Hz | float | -100 .. 100 | 0 | % | GEQ |
| `geqOutS06` | Output GEQ 63 Hz | float | -100 .. 100 | 0 | % | GEQ |
| `geqOutS07` | Output GEQ 80 Hz | float | -100 .. 100 | 0 | % | GEQ |
| `geqOutS08` | Output GEQ 100 Hz | float | -100 .. 100 | 0 | % | GEQ |
| `geqOutS09` | Output GEQ 125 Hz | float | -100 .. 100 | 0 | % | GEQ |
| `geqOutS10` | Output GEQ 160 Hz | float | -100 .. 100 | 0 | % | GEQ |
| `geqOutS11` | Output GEQ 200 Hz | float | -100 .. 100 | 0 | % | GEQ |
| `geqOutS12` | Output GEQ 250 Hz | float | -100 .. 100 | 0 | % | GEQ |
| `geqOutS13` | Output GEQ 315 Hz | float | -100 .. 100 | 0 | % | GEQ |
| `geqOutS14` | Output GEQ 400 Hz | float | -100 .. 100 | 0 | % | GEQ |
| `geqOutS15` | Output GEQ 500 Hz | float | -100 .. 100 | 0 | % | GEQ |
| `geqOutS16` | Output GEQ 630 Hz | float | -100 .. 100 | 0 | % | GEQ |
| `geqOutS17` | Output GEQ 800 Hz | float | -100 .. 100 | 0 | % | GEQ |
| `geqOutS18` | Output GEQ 1 kHz | float | -100 .. 100 | 0 | % | GEQ |
| `geqOutS19` | Output GEQ 1.2 kHz | float | -100 .. 100 | 0 | % | GEQ |
| `geqOutS20` | Output GEQ 1.6 kHz | float | -100 .. 100 | 0 | % | GEQ |
| `geqOutS21` | Output GEQ 2 kHz | float | -100 .. 100 | 0 | % | GEQ |
| `geqOutS22` | Output GEQ 2.5 kHz | float | -100 .. 100 | 0 | % | GEQ |
| `geqOutS23` | Output GEQ 3.1 kHz | float | -100 .. 100 | 0 | % | GEQ |
| `geqOutS24` | Output GEQ 4 kHz | float | -100 .. 100 | 0 | % | GEQ |
| `geqOutS25` | Output GEQ 5 kHz | float | -100 .. 100 | 0 | % | GEQ |
| `geqOutS26` | Output GEQ 6.3 kHz | float | -100 .. 100 | 0 | % | GEQ |
| `geqOutS27` | Output GEQ 8 kHz | float | -100 .. 100 | 0 | % | GEQ |
| `geqOutS28` | Output GEQ 10 kHz | float | -100 .. 100 | 0 | % | GEQ |
| `geqOutS29` | Output GEQ 12 kHz | float | -100 .. 100 | 0 | % | GEQ |
| `geqOutS30` | Output GEQ 16 kHz | float | -100 .. 100 | 0 | % | GEQ |
| `geqOutS31` | Output GEQ 20 kHz | float | -100 .. 100 | 0 | % | GEQ |

570 parameters (166 fixed, 72 routing sends, 264 parametric EQ, 68 graphic EQ).
