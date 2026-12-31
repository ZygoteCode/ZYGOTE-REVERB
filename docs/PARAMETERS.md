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

Aggiunti nella v0.5: `engine` ha una terza scelta (*Classic 0.4*, con cui si caricano le sessioni della v0.4);
nel gruppo *Reverb* `motion`, `toneCorrection`, `preDelaySync`/`preDelayDiv`; nel gruppo *Early* i microfoni e
la diffusione delle pareti (`erMicPattern`, `erMicAngle`, `erScatter`); nel gruppo *Shape* il gate (`gate…`) e
i convertitori vintage (`vin…`, vedi [CHARACTER.md](CHARACTER.md)); nel gruppo *DecayEq* le bande in dB/s
(`decBandUnit`, `decB1Rate`, `decB2Rate`); `adMode` in *Smart* (Adaptive Decay); `dlyInterp`; `bassMono…`,
`abMorph`, il controllo MIDI e i livelli di centro, surround e altezza in *Output*; la matrice di modulazione
(`lfo…`, `env…`, `mod1…6Src/Dst/Amt`, vedi [MODULATION.md](MODULATION.md)) in *Modulation*; le due sorgenti
fisiche di IR (`pl…`, `rd…`, vedi [CONVOLUTION_ENGINE.md](CONVOLUTION_ENGINE.md)) in *Convolution*. Tutti hanno
valori predefiniti neutri. `abMorph` e i parametri MIDI appartengono alla sessione, non ai preset. In fondo alla
tabella c'è l'elenco dei bersagli della matrice di modulazione, con il numero che `mod1Dst` … `mod6Dst` salvano:
cresce solo in fondo, quindi i numeri salvati restano validi.

Dalla v0.6: `engine` ha una quarta scelta (*Classic 0.5*, con cui si caricano le sessioni della v0.5); i valori predefiniti di `erScatter` (*Wall
Diffusion*) e di `snd_er_late` passano da 0 a 100 % e da 30 a 15 %. Uno stato di una versione precedente in cui un parametro manca prende il valore
predefinito di allora. Nessun parametro nuovo, nessun ID cambiato.

Dalla v0.7: `engine` ha una quinta scelta (*Classic 0.6*, con cui si caricano le sessioni della v0.6).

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
| `convSource` | IR Source | choice | User IR File / Velvet Room / Velvet Hall / Velvet Cathedral / Velvet Plate / Dark Velvet Chamber / Gated Room / Gated Hall / Reverse Swell / Reverse Long / Nonlinear Burst / Bloom Space / Sparse Grain / Spring Tank / Physical Plate / Room Designer | Velvet Hall |  | Convolution |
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
| `engine` | Sound Engine | choice | Current / Classic 0.3 / Classic 0.4 / Classic 0.5 / Classic 0.6 | Current |  | Reverb |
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
| `convSourceB` | IR Source B | choice | User IR File / Velvet Room / Velvet Hall / Velvet Cathedral / Velvet Plate / Dark Velvet Chamber / Gated Room / Gated Hall / Reverse Swell / Reverse Long / Nonlinear Burst / Bloom Space / Sparse Grain / Spring Tank / Physical Plate / Room Designer | Velvet Plate |  | Convolution |
| `convMorph` | IR Morph | float | 0 .. 100 | 0 | % | Convolution |
| `sprDecay` | Spring Decay | float | 0.3 .. 6 (skewed) | 2.2 | s | Convolution |
| `sprEcho` | Spring Echo Time | float | 15 .. 90 | 42 | ms | Convolution |
| `sprTone` | Spring Transition | float | 1500 .. 6000 (skewed) | 4200 | Hz | Convolution |
| `sprCount` | Springs | int | 1 .. 3 | 3 |  | Convolution |
| `sprWash` | Spring Wash | float | 0 .. 100 | 50 | % | Convolution |
| `erMicPattern` | Mic Pattern | choice | Omni / Wide Cardioid / Cardioid / Supercardioid / Hypercardioid / Figure-8 | Omni |  | Early |
| `erMicAngle` | Mic Angle | float | 0 .. 90 | 45 | deg | Early |
| `erScatter` | Wall Diffusion | float | 0 .. 100 | 100 | % | Early |
| `motion` | Motion | float | 0 .. 100 | 0 | % | Reverb |
| `dlyInterp` | Delay Interpolation | choice | Hermite / Lagrange | Hermite |  | Delay |
| `toneCorrection` | Tone Correction | bool | off / on | off |  | Reverb |
| `decBandUnit` | Decay Band Unit | choice | Multiplier / Decay Rate | Multiplier |  | DecayEq |
| `decB1Rate` | Decay Band 1 Rate | float | -60 .. 240 | 0 | dB/s | DecayEq |
| `decB2Rate` | Decay Band 2 Rate | float | -60 .. 240 | 0 | dB/s | DecayEq |
| `adMode` | Damping Mode | choice | Wet EQ / Decay | Wet EQ |  | Smart |
| `abMorph` | A/B Morph | float | 0 .. 100 | 0 | % | Output |
| `midiFreeze` | MIDI Freeze | choice | Off / Hold (any note) / Toggle (any note) | Off |  | Output |
| `midiMorphCc` | MIDI Morph CC | choice | Off / CC1 Mod Wheel / CC2 Breath / CC4 Foot / CC11 Expression / CC64 Sustain | Off |  | Output |
| `preDelaySync` | Pre-Delay Sync | bool | off / on | off |  | Reverb |
| `preDelayDiv` | Pre-Delay Note | choice | 1/64 / 1/32T / 1/32 / 1/16T / 1/32D / 1/16 / 1/8T / 1/16D / 1/8 / 1/4T / 1/8D / 1/4 / 1/2T / 1/4D / 1/2 / 1/1T / 1/2D / 1/1 / 2/1 | 1/16 |  | Reverb |
| `gateOn` | Gate | bool | off / on | off |  | Shape |
| `gateThreshold` | Gate Threshold | float | -80 .. 0 | -40 | dB | Shape |
| `gateHold` | Gate Hold | float | 0 .. 2000 (skewed) | 300 | ms | Shape |
| `gateRelease` | Gate Release | float | 1 .. 1000 (skewed) | 40 | ms | Shape |
| `gateKey` | Gate Key | choice | Input / Wet | Input |  | Shape |
| `bassMono` | Wet Bass Mono | bool | off / on | off |  | Output |
| `bassMonoFreq` | Bass Mono Below | float | 40 .. 400 (skewed) | 120 | Hz | Output |
| `lfo1Shape` | LFO 1 Shape | choice | Sine / Triangle / Saw Up / Saw Down / Square / Smooth Random / Sample & Hold | Sine |  | Modulation |
| `lfo1Rate` | LFO 1 Rate | float | 0.01 .. 20 (skewed) | 0.5 | Hz | Modulation |
| `lfo1Sync` | LFO 1 Sync | bool | off / on | off |  | Modulation |
| `lfo1Div` | LFO 1 Note | choice | 1/64 / 1/32T / 1/32 / 1/16T / 1/32D / 1/16 / 1/8T / 1/16D / 1/8 / 1/4T / 1/8D / 1/4 / 1/2T / 1/4D / 1/2 / 1/1T / 1/2D / 1/1 / 2/1 | 1/2 |  | Modulation |
| `lfo2Shape` | LFO 2 Shape | choice | Sine / Triangle / Saw Up / Saw Down / Square / Smooth Random / Sample & Hold | Sine |  | Modulation |
| `lfo2Rate` | LFO 2 Rate | float | 0.01 .. 20 (skewed) | 0.13 | Hz | Modulation |
| `lfo2Sync` | LFO 2 Sync | bool | off / on | off |  | Modulation |
| `lfo2Div` | LFO 2 Note | choice | 1/64 / 1/32T / 1/32 / 1/16T / 1/32D / 1/16 / 1/8T / 1/16D / 1/8 / 1/4T / 1/8D / 1/4 / 1/2T / 1/4D / 1/2 / 1/1T / 1/2D / 1/1 / 2/1 | 1/1 |  | Modulation |
| `envAttack` | Envelope Attack | float | 1 .. 500 (skewed) | 10 | ms | Modulation |
| `envRelease` | Envelope Release | float | 10 .. 5000 (skewed) | 300 | ms | Modulation |
| `mod1Src` | Mod 1 Source | choice | Off / LFO 1 / LFO 2 / Envelope | Off |  | Modulation |
| `mod1Dst` | Mod 1 Target | int | 0 .. 1023 | 0 |  | Modulation |
| `mod1Amt` | Mod 1 Amount | float | -100 .. 100 | 0 | % | Modulation |
| `mod2Src` | Mod 2 Source | choice | Off / LFO 1 / LFO 2 / Envelope | Off |  | Modulation |
| `mod2Dst` | Mod 2 Target | int | 0 .. 1023 | 0 |  | Modulation |
| `mod2Amt` | Mod 2 Amount | float | -100 .. 100 | 0 | % | Modulation |
| `mod3Src` | Mod 3 Source | choice | Off / LFO 1 / LFO 2 / Envelope | Off |  | Modulation |
| `mod3Dst` | Mod 3 Target | int | 0 .. 1023 | 0 |  | Modulation |
| `mod3Amt` | Mod 3 Amount | float | -100 .. 100 | 0 | % | Modulation |
| `mod4Src` | Mod 4 Source | choice | Off / LFO 1 / LFO 2 / Envelope | Off |  | Modulation |
| `mod4Dst` | Mod 4 Target | int | 0 .. 1023 | 0 |  | Modulation |
| `mod4Amt` | Mod 4 Amount | float | -100 .. 100 | 0 | % | Modulation |
| `mod5Src` | Mod 5 Source | choice | Off / LFO 1 / LFO 2 / Envelope | Off |  | Modulation |
| `mod5Dst` | Mod 5 Target | int | 0 .. 1023 | 0 |  | Modulation |
| `mod5Amt` | Mod 5 Amount | float | -100 .. 100 | 0 | % | Modulation |
| `mod6Src` | Mod 6 Source | choice | Off / LFO 1 / LFO 2 / Envelope | Off |  | Modulation |
| `mod6Dst` | Mod 6 Target | int | 0 .. 1023 | 0 |  | Modulation |
| `mod6Amt` | Mod 6 Amount | float | -100 .. 100 | 0 | % | Modulation |
| `centerWet` | Centre Wet | float | -60 .. 6 | -6 | dB | Output |
| `surroundWet` | Surround Wet | float | -60 .. 6 | 0 | dB | Output |
| `heightWet` | Height Wet | float | -60 .. 6 | -3 | dB | Output |
| `plSize` | Plate Size | float | 0 .. 100 | 50 | % | Convolution |
| `plDecay` | Plate Decay | float | 0.5 .. 10 (skewed) | 3.5 | s | Convolution |
| `plDamping` | Plate Damping | float | 1000 .. 12000 (skewed) | 4000 | Hz | Convolution |
| `plWidth` | Plate Pickups | float | 0 .. 100 | 70 | % | Convolution |
| `rdWidth` | Room Width | float | 2 .. 50 (skewed) | 12 | m | Convolution |
| `rdLength` | Room Length | float | 2 .. 80 (skewed) | 20 | m | Convolution |
| `rdHeight` | Room Height | float | 2 .. 30 (skewed) | 8 | m | Convolution |
| `rdWalls` | Walls | choice | Concrete / Brick / Plaster / Wood Panels / Glass / Carpet / Heavy Curtains / Acoustic Tiles / Audience / Marble | Plaster |  | Convolution |
| `rdFloor` | Floor | choice | Concrete / Brick / Plaster / Wood Panels / Glass / Carpet / Heavy Curtains / Acoustic Tiles / Audience / Marble | Wood Panels |  | Convolution |
| `rdCeiling` | Ceiling | choice | Concrete / Brick / Plaster / Wood Panels / Glass / Carpet / Heavy Curtains / Acoustic Tiles / Audience / Marble | Plaster |  | Convolution |
| `rdDistance` | Room Distance | float | 0 .. 100 | 40 | % | Convolution |
| `vinOn` | Vintage Digital | bool | off / on | off |  | Shape |
| `vinRate` | Converter Clock | float | 4000 .. 40000 (skewed) | 24000 | Hz | Shape |
| `vinBits` | Converter Bits | int | 6 .. 16 | 12 | bit | Shape |
| `vinAlias` | Aliasing | float | 0 .. 100 | 25 | % | Shape |
| `dlyPitch` | Repeat Pitch | int | -24 .. 24 | 0 | st | Delay |
| `choMode` | Chorus Mode | choice | Ensemble / Classic | Ensemble |  | Chorus |
| `choPhase` | Chorus Stereo Phase | float | 0 .. 180 | 90 | deg | Chorus |
| `snd_er_late` | Send Early Reflections > Late Tail | float | 0 .. 100 | 15 | % | Routing |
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

641 parameters (237 fixed, 72 routing sends, 264 parametric EQ, 68 graphic EQ).

## Modulation targets

397 targets, numbered from 0:

0 `eqInB1Freq`, 1 `eqInB1Gain`, 2 `eqInB1Q`, 3 `eqInB2Freq`, 4 `eqInB2Gain`, 5 `eqInB2Q`, 6 `eqInB3Freq`, 7 `eqInB3Gain`,
8 `eqInB3Q`, 9 `eqInB4Freq`, 10 `eqInB4Gain`, 11 `eqInB4Q`, 12 `eqInB5Freq`, 13 `eqInB5Gain`, 14 `eqInB5Q`, 15 `eqInB6Freq`,
16 `eqInB6Gain`, 17 `eqInB6Q`, 18 `eqInB7Freq`, 19 `eqInB7Gain`, 20 `eqInB7Q`, 21 `eqInB8Freq`, 22 `eqInB8Gain`, 23 `eqInB8Q`,
24 `eqErB1Freq`, 25 `eqErB1Gain`, 26 `eqErB1Q`, 27 `eqErB2Freq`, 28 `eqErB2Gain`, 29 `eqErB2Q`, 30 `eqErB3Freq`, 31 `eqErB3Gain`,
32 `eqErB3Q`, 33 `eqErB4Freq`, 34 `eqErB4Gain`, 35 `eqErB4Q`, 36 `eqErB5Freq`, 37 `eqErB5Gain`, 38 `eqErB5Q`, 39 `eqErB6Freq`,
40 `eqErB6Gain`, 41 `eqErB6Q`, 42 `eqErB7Freq`, 43 `eqErB7Gain`, 44 `eqErB7Q`, 45 `eqErB8Freq`, 46 `eqErB8Gain`, 47 `eqErB8Q`,
48 `eqLateB1Freq`, 49 `eqLateB1Gain`, 50 `eqLateB1Q`, 51 `eqLateB2Freq`, 52 `eqLateB2Gain`, 53 `eqLateB2Q`, 54 `eqLateB3Freq`, 55 `eqLateB3Gain`,
56 `eqLateB3Q`, 57 `eqLateB4Freq`, 58 `eqLateB4Gain`, 59 `eqLateB4Q`, 60 `eqLateB5Freq`, 61 `eqLateB5Gain`, 62 `eqLateB5Q`, 63 `eqLateB6Freq`,
64 `eqLateB6Gain`, 65 `eqLateB6Q`, 66 `eqLateB7Freq`, 67 `eqLateB7Gain`, 68 `eqLateB7Q`, 69 `eqLateB8Freq`, 70 `eqLateB8Gain`, 71 `eqLateB8Q`,
72 `eqDlyB1Freq`, 73 `eqDlyB1Gain`, 74 `eqDlyB1Q`, 75 `eqDlyB2Freq`, 76 `eqDlyB2Gain`, 77 `eqDlyB2Q`, 78 `eqDlyB3Freq`, 79 `eqDlyB3Gain`,
80 `eqDlyB3Q`, 81 `eqDlyB4Freq`, 82 `eqDlyB4Gain`, 83 `eqDlyB4Q`, 84 `eqDlyB5Freq`, 85 `eqDlyB5Gain`, 86 `eqDlyB5Q`, 87 `eqDlyB6Freq`,
88 `eqDlyB6Gain`, 89 `eqDlyB6Q`, 90 `eqDlyB7Freq`, 91 `eqDlyB7Gain`, 92 `eqDlyB7Q`, 93 `eqDlyB8Freq`, 94 `eqDlyB8Gain`, 95 `eqDlyB8Q`,
96 `eqOutB1Freq`, 97 `eqOutB1Gain`, 98 `eqOutB1Q`, 99 `eqOutB2Freq`, 100 `eqOutB2Gain`, 101 `eqOutB2Q`, 102 `eqOutB3Freq`, 103 `eqOutB3Gain`,
104 `eqOutB3Q`, 105 `eqOutB4Freq`, 106 `eqOutB4Gain`, 107 `eqOutB4Q`, 108 `eqOutB5Freq`, 109 `eqOutB5Gain`, 110 `eqOutB5Q`, 111 `eqOutB6Freq`,
112 `eqOutB6Gain`, 113 `eqOutB6Q`, 114 `eqOutB7Freq`, 115 `eqOutB7Gain`, 116 `eqOutB7Q`, 117 `eqOutB8Freq`, 118 `eqOutB8Gain`, 119 `eqOutB8Q`,
120 `eqFbB1Freq`, 121 `eqFbB1Gain`, 122 `eqFbB1Q`, 123 `eqFbB2Freq`, 124 `eqFbB2Gain`, 125 `eqFbB2Q`, 126 `eqFbB3Freq`, 127 `eqFbB3Gain`,
128 `eqFbB3Q`, 129 `geqInS01`, 130 `geqInS02`, 131 `geqInS03`, 132 `geqInS04`, 133 `geqInS05`, 134 `geqInS06`, 135 `geqInS07`,
136 `geqInS08`, 137 `geqInS09`, 138 `geqInS10`, 139 `geqInS11`, 140 `geqInS12`, 141 `geqInS13`, 142 `geqInS14`, 143 `geqInS15`,
144 `geqInS16`, 145 `geqInS17`, 146 `geqInS18`, 147 `geqInS19`, 148 `geqInS20`, 149 `geqInS21`, 150 `geqInS22`, 151 `geqInS23`,
152 `geqInS24`, 153 `geqInS25`, 154 `geqInS26`, 155 `geqInS27`, 156 `geqInS28`, 157 `geqInS29`, 158 `geqInS30`, 159 `geqInS31`,
160 `geqOutS01`, 161 `geqOutS02`, 162 `geqOutS03`, 163 `geqOutS04`, 164 `geqOutS05`, 165 `geqOutS06`, 166 `geqOutS07`, 167 `geqOutS08`,
168 `geqOutS09`, 169 `geqOutS10`, 170 `geqOutS11`, 171 `geqOutS12`, 172 `geqOutS13`, 173 `geqOutS14`, 174 `geqOutS15`, 175 `geqOutS16`,
176 `geqOutS17`, 177 `geqOutS18`, 178 `geqOutS19`, 179 `geqOutS20`, 180 `geqOutS21`, 181 `geqOutS22`, 182 `geqOutS23`, 183 `geqOutS24`,
184 `geqOutS25`, 185 `geqOutS26`, 186 `geqOutS27`, 187 `geqOutS28`, 188 `geqOutS29`, 189 `geqOutS30`, 190 `geqOutS31`, 191 `snd_er_late`,
192 `snd_er_dly`, 193 `snd_er_pp`, 194 `snd_er_cho`, 195 `snd_er_fla`, 196 `snd_er_dif`, 197 `snd_er_conv`, 198 `snd_er_out`, 199 `snd_late_er`,
200 `snd_late_dly`, 201 `snd_late_pp`, 202 `snd_late_cho`, 203 `snd_late_fla`, 204 `snd_late_dif`, 205 `snd_late_conv`, 206 `snd_late_out`, 207 `snd_dly_er`,
208 `snd_dly_late`, 209 `snd_dly_pp`, 210 `snd_dly_cho`, 211 `snd_dly_fla`, 212 `snd_dly_dif`, 213 `snd_dly_conv`, 214 `snd_dly_out`, 215 `snd_pp_er`,
216 `snd_pp_late`, 217 `snd_pp_dly`, 218 `snd_pp_cho`, 219 `snd_pp_fla`, 220 `snd_pp_dif`, 221 `snd_pp_conv`, 222 `snd_pp_out`, 223 `snd_cho_er`,
224 `snd_cho_late`, 225 `snd_cho_dly`, 226 `snd_cho_pp`, 227 `snd_cho_fla`, 228 `snd_cho_dif`, 229 `snd_cho_conv`, 230 `snd_cho_out`, 231 `snd_fla_er`,
232 `snd_fla_late`, 233 `snd_fla_dly`, 234 `snd_fla_pp`, 235 `snd_fla_cho`, 236 `snd_fla_dif`, 237 `snd_fla_conv`, 238 `snd_fla_out`, 239 `snd_dif_er`,
240 `snd_dif_late`, 241 `snd_dif_dly`, 242 `snd_dif_pp`, 243 `snd_dif_cho`, 244 `snd_dif_fla`, 245 `snd_dif_conv`, 246 `snd_dif_out`, 247 `snd_conv_er`,
248 `snd_conv_late`, 249 `snd_conv_dly`, 250 `snd_conv_pp`, 251 `snd_conv_cho`, 252 `snd_conv_fla`, 253 `snd_conv_dif`, 254 `snd_conv_out`, 255 `snd_in_er`,
256 `snd_in_late`, 257 `snd_in_dly`, 258 `snd_in_pp`, 259 `snd_in_cho`, 260 `snd_in_fla`, 261 `snd_in_dif`, 262 `snd_in_conv`, 263 `inputGain`,
264 `dry`, 265 `wet`, 266 `outputGain`, 267 `width`, 268 `wetLowCut`, 269 `wetHighCut`, 270 `size`, 271 `decay`,
272 `lowDecay`, 273 `highDecay`, 274 `lowCross`, 275 `highCross`, 276 `preDelay`, 277 `diffusion`, 278 `modulation`, 279 `modRate`,
280 `lateLevel`, 281 `earlyLevel`, 282 `earlyShape`, 283 `earlyDistance`, 284 `earlySpread`, 285 `earlyDamping`, 286 `dlyTimeL`, 287 `dlyTimeR`,
288 `dlyFeedback`, 289 `dlyCross`, 290 `dlyLowCut`, 291 `dlyHighCut`, 292 `dlyDrive`, 293 `dlyDiffusion`, 294 `dlyWow`, 295 `dlyFlutter`,
296 `dlyDuck`, 297 `dlyDuckThresh`, 298 `dlyTap1`, 299 `dlyTap2`, 300 `dlyTap3`, 301 `dlyTap4`, 302 `ppStages`, 303 `ppTime`,
304 `ppAsym`, 305 `ppFeedback`, 306 `ppWidth`, 307 `ppMono`, 308 `ppLowCut`, 309 `ppHighCut`, 310 `ppDiffusion`, 311 `ppMod`,
312 `choVoices`, 313 `choDelay`, 314 `choSpread`, 315 `choDepth`, 316 `choRate`, 317 `choRandom`, 318 `choStereo`, 319 `choFeedback`,
320 `flaManual`, 321 `flaDepth`, 322 `flaRate`, 323 `flaFeedback`, 324 `flaMix`, 325 `flaPhase`, 326 `difAmount`, 327 `difStages`,
328 `difSize`, 329 `convLevel`, 330 `convPreDelay`, 331 `convLowCut`, 332 `convHighCut`, 333 `convWidth`, 334 `convTailDecay`, 335 `convTailLevel`,
336 `decEq01`, 337 `decEq02`, 338 `decEq03`, 339 `decEq04`, 340 `decEq05`, 341 `decEq06`, 342 `decEq07`, 343 `decEq08`,
344 `decEq09`, 345 `decEq10`, 346 `decB1Freq`, 347 `decB1Q`, 348 `decB1Scale`, 349 `decB2Freq`, 350 `decB2Q`, 351 `decB2Scale`,
352 `modXover`, 353 `modLowDepth`, 354 `duckRange`, 355 `duckThresh`, 356 `duckAttack`, 357 `duckHold`, 358 `duckRelease`, 359 `tgAmount`,
360 `tgSensitivity`, 361 `tgRecovery`, 362 `clrDeEss`, 363 `clrDeEssFreq`, 364 `clrMud`, 365 `clrMudFreq`, 366 `adDepth`, 367 `adFreq`,
368 `adQ`, 369 `adSensitivity`, 370 `adAttack`, 371 `adRelease`, 372 `slope2Time`, 373 `slope2Level`, 374 `slope3Time`, 375 `slope3Level`,
376 `shimAmount`, 377 `shimPitch`, 378 `shimTone`, 379 `erMicAngle`, 380 `erScatter`, 381 `motion`, 382 `decB1Rate`, 383 `decB2Rate`,
384 `abMorph`, 385 `gateThreshold`, 386 `gateHold`, 387 `gateRelease`, 388 `bassMonoFreq`, 389 `centerWet`, 390 `surroundWet`, 391 `heightWet`,
392 `vinRate`, 393 `vinBits`, 394 `vinAlias`, 395 `dlyPitch`, 396 `choPhase`.
