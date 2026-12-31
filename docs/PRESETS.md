# ZYGOTE REVERB — Libreria di preset

Generato da `Resources/Presets/Authoring/make_presets_doc.py`. Ogni preset è un file JSON versionato
(`schema: zygote-reverb-preset`, `schemaVersion: 5`) con nome, categoria, descrizione, caso d'uso
(*intendedSource*), risultato previsto (*intendedResult*), limiti (*limitations*), autore, versione e
**tutti** i parametri (algoritmo, decadimento, EQ, tempi e sincronizzazione, stereo, grafo di routing
completo con le 72 mandate e gli interruttori degli 8 nodi). I valori mancanti in un file prendono il default;
le scelte sono salvate per nome. Bypass, Cycle Guard e protezione d'uscita non fanno parte dei preset.

## Validazione

- Lo script di authoring valida ogni valore contro tipi, range e scelte della specifica dei parametri.
- Il test d'integrazione carica ogni preset nel plug-in reale e lo rende (burst di rumore a −12 dBFS e
  coda): uscita finita, sotto il tetto di protezione, e routing aciclico o stabile garantito dal bound
  del piccolo guadagno — tranne *Chaotic Feedback*, che lo dichiara nei suoi limiti.
- I preset di convoluzione usano solo IR generate dal plug-in (velvet noise, molla, piastra, stanza): nessuna
  IR registrata o di terzi è referenziata o distribuita. Il test d'integrazione attende la costruzione dell'IR
  prima del rendering.
- I preset della v0.3 usano il sistema EQ (decay EQ, feedback EQ, EQ grafici e parametrici, modulation
  EQ) e i controlli intelligenti. I preset con ducking da sidechain sono misurati senza chiave: il
  ducking ripiega sull'ingresso, come nel plug-in quando nessun sidechain è collegato.
- Tutta la libreria usa il motore *Current*. I preset delle versioni precedenti erano bilanciati con il motore
  di allora: `measure_levels.py` misura la differenza di livello del wet (burst di rumore, pesatura K, *Classic 0.3*
  per i preset fino alla v0.3, *Classic 0.4* e *Classic 0.5* per quelli delle due versioni dopo) e la compensa preset per
  preset (`level_trims.json`, da −4,0 a +2,0 dB, media −0,34 dB).
- I preset della v0.4 usano molla, shimmer, delay al contrario, modi di cambio tempo, pendenze del
  decadimento, modi di freeze e morphing di IR; quelli della v0.5 convertitori d'epoca, gate, piastra e stanza
  da leggi fisiche, Motion, microfoni direzionali, pareti diffondenti, pre-delay a tempo, bande in dB/s,
  Adaptive Decay, matrice di modulazione, bassi in mono e ripetizioni intonate. Dalla v0.6 le pareti di tutti i preset
  diffondono e la coda riceve metà delle riflessioni di prima. La colonna T60 riporta il
  decadimento della prima pendenza; T30/EDT misurano la curva intera.
- Le colonne T30/EDT sotto sono misurate su questa build (impulso, solo wet, freeze disattivato per la
  misura). Per i preset di delay, chorus e flanger senza coda riverberante le misure non sono
  significative e sono omesse. Per le IR non esponenziali (gated, reverse, nonlinear, bloom) T30/EDT
  descrivono la curva di Schroeder misurata, non un decadimento esponenziale.

**335 preset** in 17 categorie (obiettivo della specifica: 250 preset originali).

## Ambient & Cinematic (28)

| Preset | Descrizione | Uso | Algoritmo | T60 impostato | T30 misurato | EDT | Routing |
|---|---|---|---|---|---|---|---|
| **Atmospheric Cloud** | Diffused delay into a long hall: a cloud with no distinct echoes. | Pads, textures. | Hall | 6.00 s | 5.47 s | 5.98 s | no cycle |
| **Bloom Pad** | Bloom Space IR: a slow 0.4 s attack into a 4 s decay. | Pads, ambient guitars. | Conv · Bloom Space | IR | 3.93 s | 4.53 s | no cycle |
| **Breathing Hall** | The level of the tail rises and falls once every ten seconds. | Drones, pads, ambient guitar. | Hall | 5.50 s | 4.75 s | 3.99 s | no cycle |
| **Cinematic Swell Ducked** | Huge space ducked by the input, so it swells after each phrase. | Cinematic leads, vocals, solo instruments. | Cathedral | 6.00 s | 4.76 s | 4.10 s | no cycle |
| **Dark Cinematic** | Dark, long space for tense scores. | Scores, drones, low instruments. | Cathedral | 9.00 s | 8.69 s | 5.53 s | no cycle |
| **Deep Space** | Huge dark space with slow modulation. | Synths, sound design. | Cathedral | 12.00 s | 10.63 s | 8.10 s | no cycle |
| **Descending Shimmer** | Dark hall that sinks an octave with every pass. | Synths, trailers, horror textures. | Hall | 6.50 s | 4.28 s | 4.14 s | no cycle |
| **Dreamscape** | Chorused long hall with diffused ping-pong feeding it. | Ambient guitars and keys. | Hall | 5.00 s | 4.42 s | 4.24 s | no cycle |
| **Endless Tail** | Very long decay that fades over half a minute. | Single notes, chords, ambience. | Cathedral | 28.00 s | 23.87 s | 22.02 s | no cycle |
| **Ethereal Hall** | Bright, long hall with slow modulation. | Ambient vocals, pads. | Hall | 6.50 s | 5.75 s | 5.71 s | no cycle |
| **Evolving Texture** | Hall tail through a slowly sweeping flanger. | Pads and drones. | Hall | 5.50 s | 4.78 s | 4.32 s | no cycle |
| **Fifth Shimmer** | Cathedral tail that stacks fifths. | Drones, choirs, cinematic beds. | Cathedral | 7.00 s | 4.87 s | 4.56 s | no cycle |
| **Floating Ambience** | Light, airy modulated plate wash. | Keys and guitars. | Plate | 4.00 s | 3.64 s | 3.65 s | no cycle |
| **Frozen Space** | Freeze engaged: holds the current tail indefinitely. | Sound design, drones. | Hall | 8.00 s | 6.89 s | 6.26 s | no cycle |
| **Frozen Still Pad** | Frozen hall tail with the delay-line modulation held as well: a static drone without pitch drift. | Pads, drones, sound design. | Hall | 8.00 s | 6.85 s | 6.25 s | no cycle |
| **Glacier Decay** | Very long cathedral whose highs outlast the lows (decay EQ). | Ambient pads, piano, textures. | Cathedral | 9.00 s | 9.78 s | 9.52 s | no cycle |
| **Infinite Ambient** | Very long cathedral tail with freeze available for infinite sustain. | Pads, drones, ambient guitar. | Cathedral | 20.00 s | 17.27 s | 15.78 s | no cycle |
| **Infinite Layers** | Infinite freeze: every note stays and the next ones are added. | Building drones from single notes. | Hall | 5.00 s | 4.03 s | 3.56 s | no cycle |
| **Loud Notes Shimmer** | Shimmer that only opens when you play hard. | Piano, guitar, synth leads. | Hall | 5.00 s | 3.90 s | 3.34 s | no cycle |
| **Massive Cinematic** | Enormous space with strong low end for impacts. | Trailer hits, drums, sound design. | Cathedral | 8.00 s | 7.37 s | 5.91 s | no cycle |
| **Near-Infinite Pad** | Ninety-second decay for slow washes. | Ambient pads, bowed strings. | Cathedral | 9.00 s | 7.19 s | 6.43 s | no cycle |
| **Octave Shimmer** | Large hall whose tail climbs an octave with every pass. | Pads, guitar swells, piano. | Hall | 6.00 s | 4.12 s | 3.89 s | no cycle |
| **Reverse Long** | Reverse Long IR: a 4.5 s rising swell. | Pads, sound design, transitions. | Conv · Reverse Long | IR | 0.16 s | 6.55 s | no cycle |
| **Reverse Swell** | Reverse Swell IR: the reverb energy rises for about 2 s, then stops (reverse-reverb effect). | Vocals, guitars, transitions. | Conv · Reverse Swell | IR | 0.08 s | 3.86 s | no cycle |
| **Shimmer in the Gaps** | Long octave shimmer that ducks under the source. | Lead vocals, lead guitar. | Cathedral | 8.00 s | 5.20 s | 4.91 s | no cycle |
| **Sidechain Pump Hall** | Hall ducked by the sidechain input: feed a kick or a rhythm to make the reverb pump. | Electronic music, pads, vocals. | Hall | 3.00 s | 2.39 s | 1.86 s | no cycle |
| **Turning Cathedral** | Vast space that turns slowly on itself. | Pads, choirs, drones. | Cathedral | 8.50 s | 7.33 s | 6.26 s | no cycle |
| **Vast Environment** | Wide, far-away cathedral with distant source position. | Sound design, distant sources. | Cathedral | 6.00 s | 5.25 s | 4.05 s | no cycle |

## Chamber (11)

| Preset | Descrizione | Uso | Algoritmo | T60 impostato | T30 misurato | EDT | Routing |
|---|---|---|---|---|---|---|---|
| **Bright Chamber** | Bright, reflective chamber. | Acoustic instruments. | Chamber | 1.20 s | 1.12 s | 0.73 s | no cycle |
| **Chamber Mid Focus** | Chamber shaped by a 10-band graphic EQ on the wet: thin lows, focused mids, soft top. | Guitars, keys, backing vocals. | Chamber | 1.50 s | 1.29 s | 0.74 s | no cycle |
| **Church with Side Chapels** | Chamber with two further decays behind it. | Organ, vocal ensembles, strings. | Chamber | 1.10 s | 2.58 s | 0.71 s | no cycle |
| **Dark Chamber** | Dark, absorbent chamber. | Bright sources. | Chamber | 1.60 s | 1.28 s | 0.57 s | no cycle |
| **Dark Velvet Chamber** | Convolution with the Dark Velvet Chamber IR: early reflections and highs that die away in 0.6 s. | Vocals, strings, mellow drums. | Conv · Dark Velvet Chamber | IR | 1.54 s | 0.98 s | no cycle |
| **Intimate Chamber** | Small chamber with close source position. | Solo voice or instrument. | Chamber | 1.00 s | 0.84 s | 0.59 s | no cycle |
| **Large Chamber** | Big chamber with a longer tail. | Strings, choirs. | Chamber | 2.20 s | 1.88 s | 1.25 s | no cycle |
| **Studio Chamber** | Classic studio echo chamber. | Vocals, strings, drums. | Chamber | 1.40 s | 1.19 s | 0.68 s | no cycle |
| **Vintage Chamber** | Narrow, dark chamber with vintage colour. | Retro productions. | Chamber | 1.50 s | 1.26 s | 0.83 s | no cycle |
| **Vocal Chamber** | Chamber tuned for vocals. | Lead vocals. | Chamber | 1.30 s | 1.06 s | 0.58 s | no cycle |
| **Vocal Chamber Clarity** | Chamber with clarity de-essing and low-mid taming. | Vocals, spoken word. | Chamber | 1.40 s | 1.18 s | 0.67 s | no cycle |

## Chorus (14)

| Preset | Descrizione | Uso | Algoritmo | T60 impostato | T30 misurato | EDT | Routing |
|---|---|---|---|---|---|---|---|
| **Bass-Safe Chorus** | Chorus whose modulation stops below 200 Hz (modulation EQ). | Bass guitar, full mixes, synth bass. | — | — | — | — | no cycle |
| **Classic Chorus** | Two-voice classic chorus. | Guitars, keys. | — | — | — | — | no cycle |
| **Deep Chorus** | Deep modulation with feedback. | Synths, effects. | — | — | — | — | no cycle |
| **Ensemble** | Six detuned voices with random modulation: string-ensemble texture. | Strings, pads, organs. | — | — | — | — | no cycle |
| **Fast Chorus** | Fast, vibrato-like chorus. | Organs, leads. | — | — | — | — | no cycle |
| **Keys Chorus Clean Lows** | Two-voice triangle chorus with little modulation below 250 Hz. | Electric piano, clavinet, organ. | — | — | — | — | no cycle |
| **Multi-Voice Chorus** | Five voices with sample-and-hold movement smoothed. | Pads, textures. | — | — | — | — | no cycle |
| **Slow Chorus** | Very slow, deep movement. | Pads, ambient guitars. | — | — | — | — | no cycle |
| **Steady Low Ensemble** | Six-voice ensemble with a quarter of the modulation below 300 Hz. | Strings, pads, organs. | — | — | — | — | no cycle |
| **Stereo Guitar Chorus** | Three-voice wide chorus for clean guitars. | Clean electric guitars. | — | — | — | — | no cycle |
| **Subtle Vocal Chorus** | Gentle chorus for vocal thickening. | Lead and backing vocals. | — | — | — | — | no cycle |
| **Thick Synth Chorus** | Eight-voice thick chorus. | Synth leads and pads. | — | — | — | — | no cycle |
| **Vintage Chorus** | Slow, deep two-voice chorus with a triangle LFO. | Electric piano, guitars. | — | — | — | — | no cycle |
| **Wide Chorus** | Four voices spread across the field. | Pads, synths. | — | — | — | — | no cycle |

## Delay (31)

| Preset | Descrizione | Uso | Algoritmo | T60 impostato | T30 misurato | EDT | Routing |
|---|---|---|---|---|---|---|---|
| **Analog-Inspired Delay** | Dark, slightly saturated repeats with soft modulation. | Synths, guitars. | — | — | — | — | no cycle |
| **Backwards Tape Loop** | Long reverse delay with tape wear in the loop. | Ambient guitar, drones, experimental pop. | — | — | — | — | no cycle |
| **Bright Feedback** | Bright, long feedback trail. | Plucks, percussion. | — | — | — | — | no cycle |
| **Clean Stereo Delay** | Clean, synced stereo delay. | Any source. | — | — | — | — | no cycle |
| **Crystal Backwards** | Reversed chunks an octave up into a hall. | Ambient guitar, pads, piano. | Hall | 4.50 s | 3.65 s | 10.24 s | no cycle |
| **Dark Feedback** | Long dark feedback trail. | Ambient guitar, pads. | — | — | — | — | no cycle |
| **Darkening Repeats** | Delay with a high-shelf cut inside the loop: each repeat is darker than the one before. | Guitars, synths, vocals. | — | — | — | — | no cycle |
| **Diffused Delay** | Repeats smeared by allpass diffusion in the feedback path. | Pads, vocals. | — | — | — | — | no cycle |
| **Ducked Vocal Delay** | Quarter-note delay ducked by the input on the whole wet bus. | Vocals, lead instruments. | — | — | — | — | no cycle |
| **Ducking Delay** | Delay that ducks under the input. | Vocals and lead instruments. | — | — | — | — | no cycle |
| **Exact Modulated Echo** | Tape-like wow with the third-order Lagrange reading: flat response at every delay. | Clean guitar, electric piano, vocals. | — | — | — | — | no cycle |
| **Falling Fourths** | Dotted echoes that sink by a fourth with every repeat. | Electric piano, guitar, percussion. | — | — | — | — | no cycle |
| **Filtered Delay** | Band-limited repeats like a telephone echo. | Vocals, effects. | — | — | — | — | no cycle |
| **Freeze Delay** | Delay buffer held in an infinite loop. | Sound design, live looping. | — | — | — | — | no cycle |
| **Kick-Keyed Delay** | Dotted-eighth delay ducked by the sidechain. | Electronic music: synths and vocals over a kick. | — | — | — | — | no cycle |
| **Long Feedback** | Very long feedback for dub-style trails. | Dub, effects. | — | — | — | — | no cycle |
| **Multi-Tap** | Four spaced taps panned across the field. | Vocals, guitars. | — | — | — | — | no cycle |
| **Octave Ladder** | Quarter-note echoes that climb an octave each time. | Guitar, synth plucks, vocal throws. | — | — | — | — | no cycle |
| **Patient Time Delay** | Delay that waits for the control to rest before it changes its time. | Live tempo and division changes. | — | — | — | — | no cycle |
| **Resonant Dub Delay** | Dark, driven delay with a feedback EQ peak at 800 Hz that colours every repeat. | Dub, reggae, snare and vocal throws. | — | — | — | — | no cycle |
| **Reverse Eighths** | Eighth-note chunks played backwards. | Vocals, guitar, percussion loops. | — | — | — | — | no cycle |
| **Reverse Quarter Swell** | Quarter-note reverse delay, diffused and dark. | Pads, vocals, slow guitar. | — | — | — | — | no cycle |
| **Reverse into Hall** | Reversed half-second chunks feeding a hall. | Transitions, vocal throws, sound design. | Hall | 3.00 s | 2.87 s | 3.76 s | no cycle |
| **Rhythmic Delay** | Multi-tap rhythmic pattern. | Drums, percussion, synth stabs. | — | — | — | — | no cycle |
| **Short Delay** | Short doubling delay. | Vocals, guitars. | — | — | — | — | no cycle |
| **Slapback** | Single short slap echo. | Rockabilly vocals, guitars. | — | — | — | — | no cycle |
| **Stepped Time Delay** | Sixteenth-note delay that jumps to every new time at once. | Glitch, automation of the delay time. | — | — | — | — | no cycle |
| **Tape Echo Bend** | Tape-style echo: turning the time bends the pitch like a machine changing speed. | Dub, guitar, synth leads. | — | — | — | — | no cycle |
| **Tape-Inspired Delay** | Wow, flutter, saturation and dark repeats inspired by tape echo. | Guitars, vocals, synths. | — | — | — | — | no cycle |
| **Telephone Delay** | Delay whose feedback EQ thins every repeat a little more (low and high shelves cut, mids lifted). | Vocals, guitars, effects. | — | — | — | — | no cycle |
| **Vintage Delay** | Darkened repeats with gentle saturation. | Guitars, vocals. | — | — | — | — | no cycle |

## Experimental (16)

| Preset | Descrizione | Uso | Algoritmo | T60 impostato | T30 misurato | EDT | Routing |
|---|---|---|---|---|---|---|---|
| **Alien Environment** | Sample-and-hold chorus into a modulated cathedral. | Sound design, sci-fi. | Cathedral | 6.00 s | 4.90 s | 4.45 s | no cycle |
| **Chaotic Feedback** | Delay, chorus and tail in a loop with the Cycle Guard as a safety net. | Sound design. | Hall | 6.00 s | 6.59 s | 5.84 s | cycle, not guaranteed |
| **Comb Resonator Space** | Flanger with extreme feedback before a short room: tuned comb resonance. | Percussion, sound design. | Room | 0.80 s | 0.60 s | 0.49 s | no cycle |
| **Diffusion Cascade** | Delay into two diffusion stages into a long tail: smeared echo cascade. | Pads, ambient. | Hall | 4.00 s | 5.28 s | 5.01 s | no cycle |
| **Eighth-Note Pulse** | Plate that pulses in eighths with the song. | Pads, vocals, long chords. | Plate | 3.50 s | 2.79 s | 2.49 s | no cycle |
| **Experimental Stereo** | Asymmetric four-stage ping-pong into a wide diffuser. | Stereo experiments. | — | — | — | — | no cycle |
| **Glitch Reverb** | Short ping-pong bursts through a stepped chorus into a plate. | Electronic music. | Plate | 1.20 s | 0.97 s | 2.69 s | no cycle |
| **Infinite Modulation** | Frozen tail through a slow chorus: endless moving drone. | Drones, sound design. | Hall | 10.00 s | 8.26 s | 7.27 s | no cycle |
| **Metallic Space** | Short dense lines with high feedback flanger: metallic room. | Sound design. | Plate | 2.50 s | 2.09 s | 1.81 s | no cycle |
| **Random Width** | Room whose width never stands still. | Percussion loops, foley, textures. | Room | 1.60 s | 1.25 s | 0.87 s | no cycle |
| **Resonant Decay Bell** | Hall with a parametric decay band at 700 Hz that rings three times longer than the rest. | Sound design, drones, experimental mixes. | Hall | 2.50 s | 2.93 s | 1.50 s | no cycle |
| **Reversed Cathedral** | Velvet Cathedral IR played backwards and cut to 60 % of its length. | Sound design, transitions. | Conv · Velvet Cathedral (rev.) | IR | 0.47 s | 13.91 s | no cycle |
| **Sinking Tape** | Tape-like echoes that lose a semitone at every pass. | Drones, dub, horror scoring. | — | — | — | — | no cycle |
| **Sparse Grain Space** | Sparse Grain IR: velvet noise at only 300 pulses per second, so individual grains are audible. | Sound design, percussion. | Conv · Sparse Grain | IR | 1.29 s | 1.13 s | no cycle |
| **Synthetic Environment** | Eco-density hall with zero diffusion: deliberately artificial. | Lo-fi, sound design. | Hall | 2.50 s | 2.01 s | 1.76 s | no cycle |
| **Wandering Band** | A resonant band travels at random through the tail. | Noise, pads, sound design. | Hall | 5.00 s | 4.39 s | 3.86 s | no cycle |

## Flanger (12)

| Preset | Descrizione | Uso | Algoritmo | T60 impostato | T30 misurato | EDT | Routing |
|---|---|---|---|---|---|---|---|
| **Bass-Safe Flanger** | Flanger that leaves the band below 250 Hz unflanged. | Bass, drums, full mixes. | — | — | — | — | no cycle |
| **Classic Flanger** | Classic sweeping flanger. | Guitars, drums, synths. | — | — | — | — | no cycle |
| **Deep Flanger** | Strong feedback, wide sweep. | Synths, effects. | — | — | — | — | no cycle |
| **Diffused Flanger** | Flanger followed by allpass diffusion. | Pads, textures. | — | — | — | — | no cycle |
| **Drum Bus Flanger** | Slow, half-mix flanger with steady lows for drum buses. | Drum buses, loops. | — | — | — | — | no cycle |
| **Feedback Flanger** | Negative feedback for hollow resonance. | Drums, synths. | — | — | — | — | no cycle |
| **Metallic Flanger** | Short manual delay with high feedback: metallic ringing. | Sound design. | — | — | — | — | no cycle |
| **Stereo Flanger** | Flanger with 180 degree stereo phase. | Stereo sources. | — | — | — | — | no cycle |
| **Subtle Flanger** | Gentle, slow flanger. | Vocals, keys. | — | — | — | — | no cycle |
| **Synth Flanger** | Tempo-free fast flanger for synths. | Synth leads, arps. | — | — | — | — | no cycle |
| **Through-Zero** | Through-zero flanging with complete cancellation at the zero point. | Drums, full mixes, guitars. | — | — | — | — | no cycle |
| **Vocal Flanger** | Light flanger voiced for vocals. | Vocal effects. | — | — | — | — | no cycle |

## Hall (28)

| Preset | Descrizione | Uso | Algoritmo | T60 impostato | T30 misurato | EDT | Routing |
|---|---|---|---|---|---|---|---|
| **Boom-Proof Church** | Cathedral that lets go of the low mids as soon as they pile up. | Choir, organ, male voices. | Cathedral | 5.00 s | 4.40 s | 3.39 s | no cycle |
| **Bright Hall** | Hall with long high-frequency decay. | Dull or dark sources. | Hall | 2.20 s | 2.07 s | 1.61 s | no cycle |
| **Bright Tail Hall** | Hall whose highs last as long as its mids while the lows decay faster. | Strings, synths, airy vocals. | Hall | 2.60 s | 2.71 s | 2.47 s | no cycle |
| **Cathedral** | Huge stone cathedral. | Choirs, organs, ambient pieces. | Cathedral | 7.00 s | 6.14 s | 5.19 s | no cycle |
| **Cinematic Hall** | Huge, slow-modulated hall for cinematic beds. | Trailers, scoring, sound design. | Hall | 5.00 s | 4.34 s | 3.17 s | no cycle |
| **Clean Low Hall** | Hall with an input low cut and a decay EQ that shortens everything below 125 Hz. | Full arrangements, bass-heavy sources. | Hall | 2.50 s | 2.07 s | 1.43 s | no cycle |
| **Concert Hall** | Classic concert hall. | Orchestral and acoustic music. | Hall | 2.20 s | 1.88 s | 1.33 s | no cycle |
| **Concert Hall Bass Bloom** | Large hall whose lowest octaves ring longer (decay EQ). | Orchestras, organ, cinematic scores. | Hall | 2.40 s | 2.15 s | 1.34 s | no cycle |
| **Coupled Halls** | A hall that opens into a larger one: the decay starts fast and goes on slowly. | Orchestral, choir, solo instruments. | Hall | 1.50 s | 2.77 s | 0.94 s | no cycle |
| **Dark Hall** | Hall with strong high damping. | Bright sources, brass. | Hall | 2.60 s | 2.21 s | 1.09 s | no cycle |
| **Dark Tail Hall** | Hall whose decay shortens step by step above 2 kHz (decay EQ). | Orchestral and acoustic sources. | Hall | 3.00 s | 2.44 s | 1.26 s | no cycle |
| **Dense Hall** | Hall with 32 lines and full diffusion for maximum density. | Percussive sources, transients. | Hall | 2.20 s | 1.87 s | 1.25 s | no cycle |
| **Diffusing Stage** | Stage with fully diffusing walls: early energy without single echoes. | Orchestra sections, brass, choir. | Hall | 1.90 s | 1.54 s | 0.74 s | no cycle |
| **Even-Energy Hall** | Dark, heavy hall with the tone correction that keeps its energy even over frequency. | Strings, piano, choir. | Hall | 2.80 s | 2.12 s | 1.20 s | no cycle |
| **Fast Bottom Hall** | Long hall whose bass decays thirty decibels per second faster. | Full mixes, bass-heavy productions. | Hall | 3.80 s | 2.93 s | 2.25 s | no cycle |
| **Full Concert Hall** | Shoebox hall of 24 by 44 by 17 metres with its audience. | Orchestra, choir, solo piano. | Conv · Room Designer | IR | 2.23 s | 1.90 s | no cycle |
| **Grand Hall** | Very large hall with a long tail. | Orchestral swells, cinematic pieces. | Hall | 3.40 s | 2.93 s | 2.19 s | no cycle |
| **Hall without the Whisper** | Hall whose last, faintest part is cut by a gate that listens to the reverb itself. | Dense mixes, live sound, dialogue. | Hall | 2.60 s | 1.10 s | 1.34 s | no cycle |
| **Living Hall** | Hall whose tail keeps moving but never detunes a note. | Piano, mallets, organ, acoustic guitar. | Hall | 2.80 s | 2.36 s | 1.69 s | no cycle |
| **Long Hall** | Hall with an extended tail. | Pads, slow strings. | Hall | 4.50 s | 3.84 s | 3.03 s | no cycle |
| **Marble Church, Full Pews** | Marble walls and a plaster vault over a full congregation. | Choir, organ, brass. | Conv · Room Designer | IR | 2.39 s | 2.12 s | no cycle |
| **Self-Taming Hall** | Hall that shortens its own upper mids when they build up. | Bright vocals, cymbals, distorted guitars. | Hall | 3.00 s | 2.76 s | 2.38 s | no cycle |
| **Small Hall** | Compact hall for chamber music. | Chamber ensembles, piano. | Hall | 1.50 s | 1.26 s | 0.77 s | no cycle |
| **Smooth Hall** | High-diffusion hall with gentle modulation. | Piano, strings, vocals. | Hall | 2.50 s | 2.12 s | 1.47 s | no cycle |
| **Soft Notes Bloom** | The louder the input, the shorter the decay. | Piano, solo strings, expressive synths. | Hall | 4.50 s | 3.84 s | 3.14 s | no cycle |
| **Velvet Cathedral** | Full convolution with the built-in Velvet Cathedral IR: 6 s mid-band decay, 10 s long. | Choir, organ, slow pads. | Conv · Velvet Cathedral | IR | 5.46 s | 3.86 s | no cycle |
| **Velvet Concert Hall** | Full convolution with the built-in Velvet Hall IR (2.6 s mid-band decay, darker highs). | Orchestral, piano, choir. | Conv · Velvet Hall | IR | 2.33 s | 1.74 s | no cycle |
| **Wide Hall** | Hall with widely spaced early reflections and extra width. | Stereo pads, strings. | Hall | 2.60 s | 2.20 s | 1.51 s | no cycle |

## Hybrid & Integrated (24)

| Preset | Descrizione | Uso | Algoritmo | T60 impostato | T30 misurato | EDT | Routing |
|---|---|---|---|---|---|---|---|
| **Ambient Feedback** | Ping-pong and hall in a guaranteed-stable feedback loop. | Ambient textures. | Hall | 3.50 s | 3.34 s | 3.29 s | cycle, guaranteed |
| **Chorus Reverb** | Hall tail through a chorus. | Pads, guitars, vocals. | Hall | 2.50 s | 2.01 s | 1.59 s | no cycle |
| **Complex Stereo Space** | Diffuser, chorus and hall in parallel and series. | Stereo pads and synths. | Hall | 3.00 s | 2.40 s | 2.47 s | no cycle |
| **Convolution Into Tail** | Velvet Room convolution feeding the algorithmic hall tail (routing preset Convolution Into Tail). | Drums, piano. | Hall + Conv · Velvet Room | 2.20 s | 0.84 s | 0.59 s | no cycle |
| **Delay Reverb** | Delay repeats feeding a hall. | Vocals, leads. | Hall | 2.60 s | 3.28 s | 3.37 s | no cycle |
| **Delay into Ducked Hall** | Quarter-note delay feeding a hall whose late field ducks under the source. | Vocals, leads. | Hall | 2.50 s | 2.68 s | — | no cycle |
| **Designed Room, Endless Tail** | The first reflections of a wooden room, a tail three times as long. | Piano, guitar, ambient strings. | Hybrid · Room Designer | IR × 3.00 | 5.89 s | 4.84 s | no cycle |
| **Fifths into Cathedral** | Stacked fifths from the delay feeding a cathedral. | Solo voice, bowed strings, synth leads. | Cathedral | 7.00 s | 5.74 s | 7.41 s | no cycle |
| **Flanged Reflections** | Early reflections through a flanger into the tail (scenario E). | Drums, guitars. | Room | 1.60 s | 1.62 s | 0.61 s | no cycle |
| **Flanger Reverb** | Plate tail through a slow flanger. | Synths, guitars. | Plate | 2.50 s | 2.04 s | 1.81 s | no cycle |
| **Grain to Bloom Morph** | From sparse grains to a slow bloom. | Sound design, ambient textures. | Conv · Sparse Grain > Bloom Space 60 % | IR | 2.35 s | 2.65 s | no cycle |
| **Hybrid Cathedral** | Hybrid: 120 ms of the Velvet Cathedral IR handing over to a matched, gently modulated algorithmic tail. | Pads, choir, ambient guitars. | Hybrid · Velvet Cathedral | IR × 1.00 | 5.60 s | 3.83 s | no cycle |
| **Hybrid Extended Hall** | Hybrid: Velvet Hall early field with the matched tail stretched to twice the IR's decay time. | Slow pads, cinematic beds. | Hybrid · Velvet Hall | IR × 2.00 | 4.89 s | 3.52 s | no cycle |
| **Hybrid Hall Clear** | Velvet Hall IR with a tuned FDN tail, de-essed and kept free of low-mid build-up. | Vocals, acoustic instruments. | Hybrid · Velvet Hall | IR × 1.00 | 2.52 s | 1.96 s | no cycle |
| **Infinite Delay Reverb** | Long feedback delay into a very long hall. | Ambient guitars. | Hall | 8.00 s | 10.55 s | 8.67 s | no cycle |
| **Modulated Hall** | Hall with deep internal modulation and a chorus on the tail. | Piano, strings, pads. | Hall | 3.00 s | 2.40 s | 1.98 s | no cycle |
| **Ping Pong Reverb** | Ping-pong bounces feeding a stereo hall. | Vocals, synths. | Hall | 2.40 s | 2.83 s | 3.41 s | no cycle |
| **Plate to Cathedral Morph** | Halfway between a synthetic plate and a synthetic cathedral. | Vocals, strings, pads. | Conv · Velvet Plate > Velvet Cathedral 50 % | IR | 2.55 s | 2.34 s | no cycle |
| **Rhythmic Space** | Multi-tap delay into ping-pong into a room (scenario C). | Drums, percussion. | Room | 1.40 s | 2.08 s | 4.04 s | no cycle |
| **Room to Gate Morph** | Room and gated hall blended in level and shape. | Drums, percussion. | Conv · Velvet Room > Gated Hall 55 % | IR | 1.12 s | 0.97 s | no cycle |
| **Spatial Chorus** | Chorus on the early reflections only. | Guitars, keys. | Room | 1.20 s | 0.94 s | 0.47 s | no cycle |
| **Spring to Hall Morph** | A spring tank on its way to becoming a hall. | Guitar, keys. | Conv · Spring Tank > Velvet Hall 40 % | IR | 1.97 s | 2.15 s | no cycle |
| **Steel to Stone Morph** | Half steel plate, half marble church. | Vocals, pads, trailers. | Conv · Physical Plate > Room Designer 50 % | IR | 2.34 s | 2.03 s | no cycle |
| **Steel with a Hall Behind** | The attack of the steel plate, then an endless-density hall tail. | Lead vocals, snare in ballads. | Hybrid · Physical Plate | IR × 1.60 | 3.29 s | 2.38 s | no cycle |

## Instruments (25)

| Preset | Descrizione | Uso | Algoritmo | T60 impostato | T30 misurato | EDT | Routing |
|---|---|---|---|---|---|---|---|
| **Acoustic Guitar** | Warm medium room for acoustic guitar. | Acoustic guitar. | Room | 0.90 s | 0.74 s | 0.36 s | no cycle |
| **Acoustic Guitar Clarity** | Room with an input low cut and the low-mid tamer. | Acoustic guitar, mandolin. | Room | 1.00 s | 0.82 s | 0.42 s | no cycle |
| **Bass** | Very short, low-cut ambience for bass. | Bass guitar, synth bass. | Ambience | 0.30 s | 0.21 s | 0.15 s | no cycle |
| **Brass** | Hall with darker highs for brass. | Brass sections. | Hall | 2.20 s | 1.79 s | 0.93 s | no cycle |
| **Drum Bus** | Short dense room for the drum bus. | Drum bus. | Room | 0.60 s | 0.48 s | 0.21 s | no cycle |
| **Drum Hall Guarded** | Large hall for drums with a strong transient guard. | Drums, percussion. | Hall | 2.00 s | 1.55 s | 1.11 s | no cycle |
| **Electric Guitar** | Plate with slight pre-delay for electric guitar. | Electric guitars. | Plate | 1.30 s | 1.13 s | 1.05 s | no cycle |
| **Electric Piano** | Chorused plate for electric piano. | Electric piano. | Plate | 1.80 s | 1.42 s | 1.24 s | no cycle |
| **Gated Arena Snare** | Large hall opened for a quarter of a second by every hit. | Snare, toms. | Hall | 3.50 s | 0.81 s | 1.53 s | no cycle |
| **Gated Hall Drums** | Gated Hall IR: a wide 600 ms gated space. | Drum bus, toms. | Conv · Gated Hall | IR | 1.34 s | 2.02 s | no cycle |
| **Gated Snare Room** | Gated Room IR: a dense reverb cut off at 320 ms (the gated drum sound, from a synthetic IR). | Snare, toms, claps. | Conv · Gated Room | IR | 0.65 s | 1.53 s | no cycle |
| **Instrument Bus** | Neutral small hall for instrument groups. | Instrument buses. | Hall | 1.40 s | 1.17 s | 0.73 s | no cycle |
| **Kick** | Tiny room for kick drums. | Kick drum. | Room | 0.25 s | 0.14 s | 0.17 s | no cycle |
| **Nonlinear Drum Burst** | Nonlinear Burst IR: rising, then linearly falling envelope over 450 ms. | Snare, percussion. | Conv · Nonlinear Burst | IR | 0.51 s | 1.54 s | no cycle |
| **Overheads** | Wide natural room for overheads. | Drum overheads. | Room | 1.00 s | 0.80 s | 0.38 s | no cycle |
| **Percussion** | Bright ambience for percussion. | Hand percussion. | Ambience | 0.60 s | 0.55 s | 0.26 s | no cycle |
| **Piano** | Concert hall voiced for piano. | Acoustic piano. | Hall | 2.20 s | 1.85 s | 1.18 s | no cycle |
| **Piano Hall Clean Low-Mids** | Piano hall with the low-mid tamer and low modulation. | Acoustic piano. | Hall | 2.20 s | 1.73 s | 1.21 s | no cycle |
| **Snare** | Bright room-plate for snares. | Snare drum. | Room | 0.90 s | 0.81 s | 0.39 s | no cycle |
| **Strings** | Concert hall for strings. | String sections. | Hall | 2.50 s | 2.13 s | 1.39 s | no cycle |
| **Synth Lead** | Delay plus plate for synth leads. | Mono synth leads. | Plate | 1.40 s | 2.13 s | — | no cycle |
| **Synth Pad** | Long modulated hall for pads. | Synth pads. | Hall | 4.00 s | 3.43 s | 3.12 s | no cycle |
| **Synth Pad Space Damped** | Pad hall with slow adaptive damping in the upper mids. | Synth pads, strings. | Hall | 4.00 s | 3.14 s | 2.58 s | no cycle |
| **Tom Tom Gate** | Plate with full lows and a slower gate. | Toms, floor tom, concert bass drum. | Plate | 2.80 s | 0.98 s | 1.85 s | no cycle |
| **Toms** | Medium room for toms. | Toms. | Room | 0.80 s | 0.66 s | 0.28 s | no cycle |

## Mastering & Bus (13)

| Preset | Descrizione | Uso | Algoritmo | T60 impostato | T30 misurato | EDT | Routing |
|---|---|---|---|---|---|---|---|
| **Bus Room Late Duck** | Mix-bus room whose late field ducks on loud passages. | Mix bus, drum bus. | Room | 0.80 s | 0.66 s | 0.28 s | no cycle |
| **Club-Safe Hall** | Discreet hall that is mono below 150 Hz. | Mix bus of club and vinyl masters. | Hall | 1.40 s | 1.12 s | 0.80 s | no cycle |
| **Controlled Tail** | Short tail with strong low and high damping. | Mix bus. | Room | 0.80 s | 0.59 s | 0.23 s | no cycle |
| **Convolution Glue Room** | Velvet Room IR cut to 40 % with a 200 Hz low cut, at a very low level. | Mix bus, drum bus. | Conv · Velvet Room | IR | 0.72 s | 0.64 s | no cycle |
| **Gentle Plate** | Low-level plate for glue. | Mix bus, vocal bus. | Plate | 1.20 s | 1.01 s | 0.93 s | no cycle |
| **Low Density Space** | Eco density ambience for subtle depth. | Mix bus. | Room | 0.70 s | 0.58 s | 0.25 s | no cycle |
| **Minimal Stereo Enhancement** | Early reflections only, wide, at low level. | Mix bus, mono-ish stems. | Ambience | 0.20 s | 0.07 s | 0.16 s | no cycle |
| **Mix Glue Graphic Ambience** | Low-level ambience shaped by a 10-band graphic EQ that removes lows and the top of the wet. | Mix bus, stems. | Ambience | 0.50 s | 0.38 s | 0.29 s | no cycle |
| **Soft High End** | Dark ambience that softens the top. | Bright mixes. | Ambience | 0.50 s | 0.37 s | 0.17 s | no cycle |
| **Stereo Ambience** | Wide ambience at low level. | Mix bus, stems. | Ambience | 0.40 s | 0.31 s | 0.18 s | no cycle |
| **Subtle Room** | Barely audible room for a full mix. | Mix bus. | Room | 0.60 s | 0.49 s | 0.22 s | no cycle |
| **Transparent Space** | Neutral, very short space. | Mix bus. | Ambience | 0.30 s | 0.22 s | 0.16 s | no cycle |
| **Wide Hall** | Low-level wide hall for stems. | Orchestral or ambient stems. | Hall | 2.00 s | 1.68 s | 1.06 s | no cycle |

## Ping Pong (11)

| Preset | Descrizione | Uso | Algoritmo | T60 impostato | T30 misurato | EDT | Routing |
|---|---|---|---|---|---|---|---|
| **Classic Ping Pong** | Left-right bouncing eighths. | Any source. | — | — | — | — | no cycle |
| **Diffused Ping Pong** | Bounces smeared by diffusion. | Pads, vocals. | — | — | — | — | no cycle |
| **Filtered Ping Pong** | Band-limited bounces. | Effects, vocals. | — | — | — | — | no cycle |
| **Long Ping Pong** | Long, slowly decaying bounces. | Ambient, dub. | — | — | — | — | no cycle |
| **Multi-Stage Ping Pong** | Stereo input bouncing through three stages. | Stereo sources. | — | — | — | — | no cycle |
| **Ping Pong Ducked** | Eighth-note ping-pong ducked by the input. | Vocals, leads. | — | — | — | — | no cycle |
| **Ping Pong Thinning** | Ping-pong with a low-shelf cut inside the loop: repeats lose their bass as they bounce. | Full-range sources, keys. | — | — | — | — | no cycle |
| **Rhythmic Ping Pong** | Three-stage ring with asymmetric timing. | Percussion, synth arps. | — | — | — | — | no cycle |
| **Stereo Cascade** | Four-stage ring spreading repeats inwards. | Plucks, keys. | — | — | — | — | no cycle |
| **Vocal Ping Pong** | Mono-safe, moderately wide bounces voiced for vocals. | Lead vocals. | — | — | — | — | no cycle |
| **Wide Ping Pong** | Dotted bounces with full width. | Vocals, guitars. | — | — | — | — | no cycle |

## Plate (21)

| Preset | Descrizione | Uso | Algoritmo | T60 impostato | T30 misurato | EDT | Routing |
|---|---|---|---|---|---|---|---|
| **Bright Plate** | Very bright plate for sparkle. | Acoustic guitars, percussion. | Plate | 1.40 s | 1.39 s | 1.41 s | no cycle |
| **Damped Steel Plate** | The same steel with the damper close to the sheet. | Drums, rhythm guitar, busy vocals. | Conv · Physical Plate | IR | 0.94 s | 0.73 s | no cycle |
| **Dark Plate** | Heavily damped, warm plate. | Bright vocals, brass. | Plate | 2.20 s | 1.84 s | 1.33 s | no cycle |
| **Dense Plate** | Maximum-density plate. | Percussive sources. | Plate | 1.80 s | 1.54 s | 1.39 s | no cycle |
| **Drum Plate Guarded** | Snare plate with a transient guard: the hit feeds the plate softer, the tail stays. | Snare, toms, claps. | Plate | 1.40 s | 1.20 s | 1.16 s | no cycle |
| **Long Plate** | Long plate wash. | Slow vocals, pads. | Plate | 3.50 s | 2.95 s | 2.70 s | no cycle |
| **Modern Plate** | Clean, bright, fast plate. | Pop vocals, synths. | Plate | 1.60 s | 1.47 s | 1.47 s | no cycle |
| **Mono Steel Send** | One pickup, narrow band: a plate as it was returned to a mono desk. | Vintage vocals, horns, dub sirens. | Conv · Physical Plate | IR | 1.93 s | 1.69 s | no cycle |
| **Plate Short Lows** | Plate whose low octaves decay quickly (decay EQ). | Dense mixes, vocals, keys. | Plate | 1.80 s | 1.46 s | 1.42 s | no cycle |
| **Short Plate** | Short plate for quick ambience. | Drums, rhythm guitars. | Plate | 0.80 s | 0.67 s | 0.62 s | no cycle |
| **Silk Motion Plate** | Smooth plate with strong pitch-free movement. | Vocals, strings, electric piano. | Plate | 2.40 s | 2.04 s | 1.88 s | no cycle |
| **Small Bright Steel** | Small, lightly damped sheet: fewer modes at the bottom, a clear ring on top. | Percussion, acoustic guitar, claps. | Conv · Physical Plate | IR | 1.48 s | 1.29 s | no cycle |
| **Smooth Plate** | Highly diffused, gently modulated plate. | Keys, guitars, vocals. | Plate | 2.00 s | 1.71 s | 1.55 s | no cycle |
| **Snare Plate** | Bright, short plate for snare drums. | Snare, claps. | Plate | 1.20 s | 1.06 s | 1.06 s | no cycle |
| **Steel Plate Tamed** | Bright plate with adaptive damping around 3.5 kHz that tames ringing only when it builds up. | Snare, vocals, guitars. | Plate | 2.20 s | 2.12 s | 2.15 s | no cycle |
| **Studio Steel Plate** | A steel plate of about three square metres, computed mode by mode. | Vocals, snare, strings, piano. | Conv · Physical Plate | IR | 2.18 s | 1.62 s | no cycle |
| **Thunder Sheet** | The largest plate with almost no damping. | Impacts, booms, sound design. | Conv · Physical Plate | IR | 6.80 s | 4.57 s | no cycle |
| **Two-Speed Plate** | Plate with a tight body and a long thin tail. | Snare, vocals, percussion. | Plate | 0.70 s | 1.98 s | 0.67 s | no cycle |
| **Velvet Plate** | Convolution with the built-in Velvet Plate IR: dense from the first millisecond, bright 2 s decay. | Vocals, snare, synths. | Conv · Velvet Plate | IR | 1.82 s | 1.80 s | no cycle |
| **Vintage Plate** | Dark, dense plate with a classic smooth tail. | Vocals, snares, guitars. | Plate | 2.00 s | 1.66 s | 1.42 s | no cycle |
| **Vocal Plate** | Plate voiced for lead vocals: pre-delay, low cut, soft top. | Lead vocals. | Plate | 1.70 s | 1.42 s | 1.31 s | no cycle |

## Room (26)

| Preset | Descrizione | Uso | Algoritmo | T60 impostato | T30 misurato | EDT | Routing |
|---|---|---|---|---|---|---|---|
| **Brick Cellar** | Low vaulted cellar in brick and concrete. | Double bass, sax, drums, jazz vocals. | Conv · Room Designer | IR | 4.66 s | 2.85 s | no cycle |
| **Bright Room** | Medium room with bright walls. | Dull sources needing lift. | Room | 0.80 s | 0.77 s | 0.38 s | no cycle |
| **Cardioid Pair Room** | Medium room recorded with two cardioids at ninety degrees; the walls diffuse. | Drums, acoustic guitar, percussion. | Room | 0.90 s | 0.72 s | 0.26 s | no cycle |
| **Concrete Room** | Hard, bright room with long high-frequency decay. | Drums, industrial textures. | Room | 1.20 s | 1.18 s | 0.47 s | no cycle |
| **Concrete Stairwell** | Three by five metres, fourteen metres high, concrete everywhere. | Vocals, claps, foley, trumpet. | Conv · Room Designer | IR | 9.49 s | 4.27 s | no cycle |
| **Crossed Figure-8 Room** | Two crossed figure-8 microphones in a wooden-sounding room. | Solo instruments, vocal groups, foley. | Room | 1.00 s | 0.82 s | 0.26 s | no cycle |
| **Curtained Booth** | Vocal booth with heavy curtains, carpet and acoustic tiles. | Dialogue replacement, voice-over. | Conv · Room Designer | IR | 0.43 s | 0.12 s | no cycle |
| **Dark Room** | Medium room with absorbent, dark walls. | Harsh sources. | Room | 0.80 s | 0.62 s | 0.24 s | no cycle |
| **Dead Room** | Almost dry: a faint, very short, absorbent space. | Sources that need realism but no audible room. | Room | 0.20 s | 0.12 s | 0.15 s | no cycle |
| **Drum Room Guarded** | Drum room with a transient guard: hits enter the room softer, the room tone stays. | Drum kits, percussion. | Room | 0.90 s | 0.74 s | 0.35 s | no cycle |
| **Intimate Room** | Small close room with the source near the listener. | Solo instruments and close voices. | Room | 0.50 s | 0.42 s | 0.21 s | no cycle |
| **Large Room** | Large room approaching a small hall. | Ensembles, drums, piano. | Room | 1.10 s | 0.91 s | 0.37 s | no cycle |
| **Live Room** | Lively tracking room with bright reflections. | Drums, live bands. | Room | 0.90 s | 0.80 s | 0.27 s | no cycle |
| **Living Room** | Five by seven metres with plaster and a carpet. | Dialogue, acoustic guitar, home recordings. | Conv · Room Designer | IR | 0.97 s | 0.59 s | no cycle |
| **Marble Bathroom** | Tiled bathroom, 2.2 by 3 metres. | Vocals, foley, dialogue scenes. | Conv · Room Designer | IR | 3.05 s | 2.02 s | no cycle |
| **Medium Room** | General-purpose medium room. | Almost any source. | Room | 0.75 s | 0.61 s | 0.27 s | no cycle |
| **Natural Ambience** | Natural short ambience. | Dry multitracks. | Ambience | 0.40 s | 0.31 s | 0.18 s | no cycle |
| **Reflection Room** | Strong early reflections, almost no tail. | Mono sources needing width and position. | Room | 0.30 s | 0.08 s | 0.19 s | no cycle |
| **Room by a Stairwell** | Small room with a stairwell ringing behind the door. | Drums, foley, dialogue. | Room | 0.45 s | 1.53 s | 0.21 s | no cycle |
| **Small Room** | Small room with a lively early field. | Drums, guitars, voices needing a small space. | Room | 0.45 s | 0.36 s | 0.19 s | no cycle |
| **Tight Room No Boxiness** | Room with a static cut at 400 Hz on the tail and adaptive damping on the low-mids. | Any source in a small room. | Room | 0.70 s | 0.53 s | 0.27 s | no cycle |
| **Tight Studio** | Very tight, treated studio sound. | Drums and percussion in modern productions. | Room | 0.30 s | 0.21 s | 0.17 s | no cycle |
| **Velvet Room** | Convolution with the built-in Velvet Room IR: a dense, static small room with discrete early reflections. | Drums, guitars, dry vocals. | Conv · Velvet Room | IR | 0.69 s | 0.58 s | no cycle |
| **Wooden Recital Room** | Chamber-music room, 11 by 17 metres, panelled in wood. | String quartet, piano, classical guitar. | Conv · Room Designer | IR | 2.52 s | 1.84 s | no cycle |
| **Wooden Room** | Warm room with absorptive, wood-like damping. | Acoustic guitar, strings, voices. | Room | 0.80 s | 0.64 s | 0.27 s | no cycle |
| **Wooden Room Warm Decay** | Room whose 125-250 Hz octaves ring longer (decay EQ). | Acoustic instruments, vocals. | Room | 1.10 s | 0.97 s | 0.45 s | no cycle |

## Singing & Performance (18)

| Preset | Descrizione | Uso | Algoritmo | T60 impostato | T30 misurato | EDT | Routing |
|---|---|---|---|---|---|---|---|
| **Airy Vocal** | Bright, light plate adding air above the voice. | Breathy, light singing. | Plate | 1.50 s | 1.45 s | 1.47 s | no cycle |
| **Bright Vocal** | Bright room-plate blend for upbeat singing. | Upbeat pop singing. | Room | 1.00 s | 0.94 s | 0.58 s | no cycle |
| **Choir Clarity Hall** | Large hall with the low-mid tamer, so dense choir chords do not muddy the tail. | Choirs, vocal groups. | Hall | 3.20 s | 2.68 s | 1.86 s | no cycle |
| **Choir Space** | Large church-like space for choirs. | Choirs and ensembles. | Cathedral | 4.50 s | 3.88 s | 3.06 s | no cycle |
| **Dark Vocal** | Dark chamber for moody singing. | Moody, intimate songs. | Chamber | 1.60 s | 1.29 s | 0.58 s | no cycle |
| **Deep Vocal** | Large dark hall that adds depth and weight. | Low voices, baritone leads. | Hall | 2.80 s | 2.41 s | 1.37 s | no cycle |
| **Harmony Space** | Medium hall that sits harmonies just behind the lead. | Harmonies and BV pads. | Hall | 1.80 s | 1.51 s | 0.77 s | no cycle |
| **Layered Vocal** | Wide diffuse hall that blends stacked vocals into one texture. | Vocal stacks, layered harmonies. | Hall | 2.20 s | 1.86 s | 1.21 s | no cycle |
| **Lead Vocal Hall** | Concert-hall support for a sung lead. | Sung leads, musical theatre. | Hall | 2.40 s | 2.01 s | 1.48 s | no cycle |
| **Live Vocal Ducked Slap** | Room with a quiet sixteenth-note slap, both ducked under the singing. | Live and rock vocals. | Room | 0.80 s | 0.62 s | — | no cycle |
| **Long Sustain** | Long hall tail for slow, sustained singing. | Slow ballads, choral leads. | Hall | 3.80 s | 3.20 s | 2.40 s | no cycle |
| **Musical Theatre Hall** | Stage hall whose late field ducks under the lyrics. | Musical theatre and cabaret vocals. | Hall | 2.20 s | 1.84 s | 1.22 s | no cycle |
| **Natural Sustain** | Hall whose tail extends sustained notes naturally. | Held notes, legato phrases. | Hall | 2.00 s | 1.68 s | 1.09 s | no cycle |
| **Spoken Word Room** | Small natural room with an input low cut and sibilance control. | Podcasts, voice-over, audiobooks. | Room | 0.45 s | 0.36 s | 0.18 s | no cycle |
| **Tight Vocal Room** | Tight room for energetic sung performances. | Up-tempo songs, live vocals. | Room | 0.60 s | 0.50 s | 0.22 s | no cycle |
| **Vocal Bloom** | Late-onset hall: long pre-delay and slow diffusion so the tail blooms after the note. | Ballad climaxes, held final notes. | Hall | 3.00 s | 2.59 s | 2.35 s | no cycle |
| **Vocal Doubles** | Subtle multi-voice chorus with a short room: a double-tracked impression. | Single vocal takes needing thickness. | Room | 0.50 s | 0.33 s | 0.13 s | no cycle |
| **Vocal Throws** | Ducked dotted-eighth delay into a hall, for end-of-phrase throws. | Vocal throws on chosen words (automate the send). | Hall | 2.50 s | 2.88 s | 28.17 s | no cycle |

## Spring (8)

| Preset | Descrizione | Uso | Algoritmo | T60 impostato | T30 misurato | EDT | Routing |
|---|---|---|---|---|---|---|---|
| **Amp Spring Mono** | One spring in the middle, band-limited like a small combo amplifier. | DI guitar, harmonica. | Conv · Spring Tank | IR | 1.63 s | 1.32 s | no cycle |
| **Dripping Spring** | A single, perfectly regular wire: every echo is a separate chirp. | Percussion, sound design, dub. | Conv · Spring Tank | IR | 2.25 s | 2.25 s | no cycle |
| **Dub Spring Echo** | Dotted-eighth echo whose repeats fall into a spring tank. | Dub, reggae, vocal and snare throws. | Conv · Spring Tank | IR | 3.68 s | 4.89 s | no cycle |
| **Long Dark Spring** | Long, loose springs that carry little treble. | Pads, slow guitar, vocals. | Conv · Spring Tank | IR | 3.15 s | 3.45 s | no cycle |
| **Short Spring** | Two short springs with a quick decay. | Rhythm guitar, snare, clavinet. | Conv · Spring Tank | IR | 0.99 s | 1.01 s | no cycle |
| **Spring Tank Classic** | Three medium springs side by side, as in a guitar amplifier's tank. | Electric guitar, organ, vocals. | Conv · Spring Tank | IR | 1.88 s | 2.08 s | no cycle |
| **Spring into Plate** | Spring tank feeding a dense plate. | Vocals, guitar, keys. | Plate + Conv · Spring Tank | 1.60 s | 1.69 s | 1.76 s | no cycle |
| **Surf Guitar Spring** | Bright, regular springs, mixed high. | Clean electric guitar with tremolo picking. | Conv · Spring Tank | IR | 2.30 s | 2.41 s | no cycle |

## Vintage Digital (9)

| Preset | Descrizione | Uso | Algoritmo | T60 impostato | T30 misurato | EDT | Routing |
|---|---|---|---|---|---|---|---|
| **Broken Sampler** | Stepped clock and seven bits: the space changes its bandwidth on every beat. | Loops, glitch, transitions. | Room | 1.40 s | 1.27 s | 1.02 s | no cycle |
| **Drifting Clock** | The converter clock wanders at random: the tail floats around its pitch. | Synth pads, tape-like loops, guitar. | Hall | 3.00 s | 2.59 s | 1.89 s | no cycle |
| **Dusty Vocal Chamber** | Small chamber with a 20 kHz clock and eleven bits. | Vocals, spoken samples, horns. | Chamber | 1.20 s | 0.99 s | 0.54 s | no cycle |
| **Early Digital Hall** | Large hall through the converters of an early digital reverb: 24 kHz clock, twelve bits. | Vocals, snare, synths, anything that should sound like 1980. | Hall | 2.80 s | 2.38 s | 1.48 s | no cycle |
| **Eight-Bit Room** | Tiny room with eight bits and an 11 kHz clock. | Drum machines, chiptune leads, lo-fi loops. | Room | 0.60 s | 0.53 s | 0.26 s | no cycle |
| **Folded Ambience** | Short ambience with wide open converter filters: the treble folds back. | Hi-hats, percussion, noise, sound design. | Ambience | 0.50 s | 0.38 s | 0.19 s | no cycle |
| **Grainy Dark Hall** | Slow clock and ten bits: the noise of the converters rides on the tail. | Pads, vocals, drums in dark productions. | Hall | 3.40 s | 3.05 s | 2.30 s | no cycle |
| **Rack Gate Snare** | Vintage plate cut off by a gate, as on many snares of the eighties. | Snare, toms, claps. | Plate | 2.40 s | 0.56 s | 1.55 s | no cycle |
| **Twelve-Bit Plate** | Bright plate algorithm behind a 32 kHz clock. | Vocals, snare, electric piano. | Plate | 1.90 s | 1.65 s | 1.63 s | no cycle |

## Vocal Reverb (40)

| Preset | Descrizione | Uso | Algoritmo | T60 impostato | T30 misurato | EDT | Routing |
|---|---|---|---|---|---|---|---|
| **Air Plate** | Plate with a high-shelf lift on the tail and a de-esser on its feed, so the air does not hiss. | Breathy pop vocals. | Plate | 1.80 s | 1.67 s | 1.69 s | no cycle |
| **Background Vocal Space** | Wider, darker, longer space that pushes backing vocals behind the lead. | Backing vocals, harmonies. | Hall | 2.00 s | 1.63 s | 0.79 s | no cycle |
| **Ballad Hall Guarded** | Long hall with a transient guard, so plosives and hard attacks do not splash into the tail. | Slow vocals, piano ballads. | Hall | 3.50 s | 2.93 s | 2.05 s | no cycle |
| **Bright Vocal Plate** | Bright, fast plate that adds sheen and air. | Modern pop and EDM vocals. | Plate | 1.60 s | 1.51 s | 1.52 s | no cycle |
| **Broadcast Ambience** | Very short ambience for radio and broadcast voices. | Radio, announcements, ads. | Ambience | 0.30 s | 0.23 s | 0.15 s | no cycle |
| **Cinematic Vocal** | Huge hall with long pre-delay and slow modulation. | Trailer vocals, soundtrack vocals. | Hall | 4.50 s | 3.82 s | 3.08 s | no cycle |
| **Clear Vocal Plate** | Plate whose feed is de-essed and whose low-mids are kept from building up. | Lead vocals with strong sibilants. | Plate | 1.60 s | 1.48 s | 1.46 s | no cycle |
| **Clear Voice, Long Tail** | Short decay under the words, a long faint one behind them. | Ballads, spoken word, solo voice. | Hall | 0.90 s | 2.52 s | 0.68 s | no cycle |
| **Dark Decay Vocal Hall** | Hall whose highs decay faster than its mids (decay EQ), so the tail darkens as it fades. | Ballad vocals. | Hall | 2.40 s | 2.04 s | 0.99 s | no cycle |
| **Dream Vocal** | Chorused long plate for a floating, dreamy voice. | Dream-pop and shoegaze vocals. | Plate | 3.00 s | 2.50 s | 2.15 s | no cycle |
| **Dry Vocal Enhancement** | Barely audible early reflections that add realism to a dry booth recording. | Booth recordings, voice-over. | Ambience | 0.25 s | 0.07 s | 0.15 s | no cycle |
| **Ducked Vocal Hall** | Hall whose late field ducks while the singer sings and blooms in the gaps. | Lead vocals in busy arrangements. | Hall | 2.80 s | 2.33 s | 1.58 s | no cycle |
| **Eighth Answer Plate** | Plate that starts an eighth note late: half reverb, half echo. | Vocal throws, snare, guitar stabs. | Plate | 1.80 s | 1.52 s | 1.37 s | no cycle |
| **Ethereal Vocal** | Long, bright cathedral-like space with diffused delay feeding it. | Ambient vocals, choirs, pads. | Cathedral | 6.00 s | 5.33 s | 5.65 s | no cycle |
| **Gated Vocal Plate** | Plate that closes softly after each word. | Eighties pop vocals, chants, ad-libs. | Plate | 2.60 s | 0.72 s | 1.48 s | no cycle |
| **Hybrid Vocal Hall** | Hybrid: the first 80 ms of the Velvet Hall IR, then an algorithmic tail matched to the IR and shortened to 85 %. | Ballads, pop vocals. | Hybrid · Velvet Hall | IR × 0.85 | 2.12 s | 1.68 s | no cycle |
| **In-Time Vocal Hall** | Hall that waits a thirty-second note before it answers. | Lead vocals at any tempo. | Hall | 2.20 s | 1.88 s | 1.71 s | no cycle |
| **Intimate Vocal** | Small, close space with a soft short tail that stays behind a close-miked voice. | Close vocals, ballads, spoken word. | Room | 0.55 s | 0.46 s | 0.30 s | no cycle |
| **Lead Vocal Presence** | Early-reflection-heavy room with a short tail that pushes the vocal forward. | Lead vocals that sit too far back. | Room | 0.70 s | 0.57 s | 0.23 s | no cycle |
| **Long Vocal Hall** | Large hall with a long, smooth tail for slow songs. | Ballads, orchestral pop, worship. | Hall | 3.20 s | 2.71 s | 2.20 s | no cycle |
| **Modern Pop Vocal** | Plate plus slap: short pre-delayed plate with a quiet eighth-note delay into the tail. | Contemporary pop lead vocals. | Plate | 1.40 s | 1.21 s | 1.50 s | no cycle |
| **Natural Vocal Room** | Neutral medium room that sounds like a good recording space. | Any lead vocal that needs natural air. | Room | 0.80 s | 0.66 s | 0.31 s | no cycle |
| **Podcast Room** | Treated small room for consistent podcast voices. | Podcast and interview voices recorded dry. | Room | 0.40 s | 0.31 s | 0.18 s | no cycle |
| **R&B Vocal** | Lush modulated plate with a long pre-delay for smooth R&B leads. | R&B and neo-soul vocals. | Plate | 2.20 s | 1.87 s | 1.70 s | no cycle |
| **Rap Vocal** | Tight room with short decay that keeps rap vocals articulate. | Rap verses and fast delivery. | Room | 0.45 s | 0.36 s | 0.19 s | no cycle |
| **Rap Vocal Space** | Short, tight ambience that ducks while the rapper speaks. | Rap and fast spoken vocals. | Ambience | 0.50 s | 0.42 s | 0.19 s | no cycle |
| **Rock Vocal** | Medium plate with a slap-like short room for rock leads. | Rock vocals over guitars. | Plate | 1.20 s | 1.02 s | 0.96 s | no cycle |
| **Short Vocal Ambience** | Very short ambience that thickens a dry voice. | Dry vocals that sound pasted on. | Ambience | 0.35 s | 0.27 s | 0.17 s | no cycle |
| **Sibilance-Safe Bright Plate** | Bright plate with strong de-essing on its feed. | Bright pop vocals. | Plate | 1.50 s | 1.46 s | 1.46 s | no cycle |
| **Soft Vocal Tail** | Gentle, darkened tail that never competes with the words. | Acoustic vocals, folk, jazz. | Hall | 1.60 s | 1.33 s | 1.05 s | no cycle |
| **Spoken Word** | Small natural room tuned for intelligibility. | Narration, audiobooks, poetry. | Room | 0.45 s | 0.36 s | 0.18 s | no cycle |
| **Studio Vocal** | Controlled studio live-room sound with a clean, short tail. | Pop and rock lead vocals in a dense mix. | Room | 1.00 s | 0.81 s | 0.34 s | no cycle |
| **Subtle Shimmer Plate** | Vocal plate with a hint of the octave above. | Pop and worship vocals. | Plate | 2.60 s | 2.17 s | 2.03 s | no cycle |
| **Trap Vocal** | Dark hall ducked by the voice, with a quarter-note delay feeding it. | Trap and melodic rap vocals. | Hall | 2.40 s | 2.62 s | 5.89 s | no cycle |
| **Velvet Vocal Plate** | Velvet Plate IR with 40 ms pre-delay and band limits that keep consonants clear. | Lead vocals. | Conv · Velvet Plate | IR | 1.86 s | 1.84 s | no cycle |
| **Vintage Vocal** | Dark, narrow chamber reminiscent of classic echo chambers. | Retro soul, 60s pop, doo-wop. | Chamber | 1.50 s | 1.21 s | 0.64 s | no cycle |
| **Vocal Clarity Room** | Room fed through an input EQ that removes rumble and boxiness before the reverb. | Vocals recorded in untreated rooms. | Room | 0.90 s | 0.72 s | 0.34 s | no cycle |
| **Warm Vocal Plate** | Dense plate with darkened highs for a warm, smooth vocal tail. | Soul, ballads, warm pop vocals. | Plate | 1.80 s | 1.52 s | 1.25 s | no cycle |
| **Whisper Space** | Dark, soft room that adds intimacy to whispers without hiss. | Whispered vocals, ASMR, close voice-over. | Room | 0.60 s | 0.46 s | 0.20 s | no cycle |
| **Wide Vocal Space** | Wide stereo hall that opens the sides while the voice stays centred. | Lead vocals in sparse arrangements. | Hall | 2.20 s | 1.84 s | 1.22 s | no cycle |

