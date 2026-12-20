# ZYGOTE REVERB — Libreria di preset

Generato da `Resources/Presets/Authoring/make_presets_doc.py`. Ogni preset è un file JSON versionato
(`schema: zygote-reverb-preset`, `schemaVersion: 1`) con nome, categoria, descrizione, caso d'uso
(*intendedSource*), risultato previsto (*intendedResult*), limiti (*limitations*), autore, versione e
**tutti** i parametri (algoritmo, decadimento, EQ, tempi e sincronizzazione, stereo, grafo di routing
completo con le 72 mandate e gli interruttori degli 8 nodi). I valori mancanti in un file prendono il default;
le scelte sono salvate per nome. Bypass, Cycle Guard e protezione d'uscita non fanno parte dei preset.

## Validazione

- Lo script di authoring valida ogni valore contro tipi, range e scelte della specifica dei parametri.
- Il test d'integrazione carica ogni preset nel plug-in reale e lo rende (burst di rumore a −12 dBFS e
  coda): uscita finita, sotto il tetto di protezione, e routing aciclico o stabile garantito dal bound
  del piccolo guadagno — tranne *Chaotic Feedback*, che lo dichiara nei suoi limiti.
- I preset di convoluzione (v0.2) usano solo le IR sintetiche incorporate (ricette velvet noise generate
  dal plug-in): nessuna IR registrata o di terzi è referenziata o distribuita. Il test d'integrazione
  attende la costruzione dell'IR prima del rendering.
- Le colonne T30/EDT sotto sono misurate su questa build (impulso, solo wet, freeze disattivato per la
  misura). Per i preset di delay, chorus e flanger senza coda riverberante le misure non sono
  significative e sono omesse. Per le IR non esponenziali (gated, reverse, nonlinear, bloom) T30/EDT
  descrivono la curva di Schroeder misurata, non un decadimento esponenziale.

**201 preset** in 15 categorie. Obiettivo della specifica: 250 preset originali;
le voci che richiedono elaborazioni non ancora implementate (reverse delay, shimmer con pitch shift, granulare,
trasformazioni spettrali) arriveranno con quelle funzioni, non come imitazioni.

## Ambient & Cinematic (15)

| Preset | Descrizione | Uso | Algoritmo | T60 impostato | T30 misurato | EDT | Routing |
|---|---|---|---|---|---|---|---|
| **Atmospheric Cloud** | Diffused delay into a long hall: a cloud with no distinct echoes. | Pads, textures. | Hall | 6.00 s | 5.77 s | 6.85 s | no cycle |
| **Bloom Pad** | Bloom Space IR: a slow 0.4 s attack into a 4 s decay. | Pads, ambient guitars. | Conv · Bloom Space | IR | 3.93 s | 4.53 s | no cycle |
| **Dark Cinematic** | Dark, long space for tense scores. | Scores, drones, low instruments. | Cathedral | 9.00 s | 9.25 s | 7.03 s | no cycle |
| **Deep Space** | Huge dark space with slow modulation. | Synths, sound design. | Cathedral | 12.00 s | 11.48 s | 9.12 s | no cycle |
| **Dreamscape** | Chorused long hall with diffused ping-pong feeding it. | Ambient guitars and keys. | Hall | 5.00 s | 4.79 s | 4.41 s | no cycle |
| **Endless Tail** | Very long decay that fades over half a minute. | Single notes, chords, ambience. | Cathedral | 28.00 s | 25.84 s | 22.85 s | no cycle |
| **Ethereal Hall** | Bright, long hall with slow modulation. | Ambient vocals, pads. | Hall | 6.50 s | 6.02 s | 5.63 s | no cycle |
| **Evolving Texture** | Hall tail through a slowly sweeping flanger. | Pads and drones. | Hall | 5.50 s | 5.09 s | 4.64 s | no cycle |
| **Floating Ambience** | Light, airy modulated plate wash. | Keys and guitars. | Plate | 4.00 s | 3.67 s | 3.32 s | no cycle |
| **Frozen Space** | Freeze engaged: holds the current tail indefinitely. | Sound design, drones. | Hall | 8.00 s | 7.39 s | 6.56 s | no cycle |
| **Infinite Ambient** | Very long cathedral tail with freeze available for infinite sustain. | Pads, drones, ambient guitar. | Cathedral | 20.00 s | 18.54 s | 16.39 s | no cycle |
| **Massive Cinematic** | Enormous space with strong low end for impacts. | Trailer hits, drums, sound design. | Cathedral | 8.00 s | 7.74 s | 7.34 s | no cycle |
| **Reverse Long** | Reverse Long IR: a 4.5 s rising swell. | Pads, sound design, transitions. | Conv · Reverse Long | IR | 0.16 s | 6.55 s | no cycle |
| **Reverse Swell** | Reverse Swell IR: the reverb energy rises for about 2 s, then stops (reverse-reverb effect). | Vocals, guitars, transitions. | Conv · Reverse Swell | IR | 0.08 s | 3.86 s | no cycle |
| **Vast Environment** | Wide, far-away cathedral with distant source position. | Sound design, distant sources. | Cathedral | 6.00 s | 5.52 s | 4.55 s | no cycle |

## Chamber (8)

| Preset | Descrizione | Uso | Algoritmo | T60 impostato | T30 misurato | EDT | Routing |
|---|---|---|---|---|---|---|---|
| **Bright Chamber** | Bright, reflective chamber. | Acoustic instruments. | Chamber | 1.20 s | 1.12 s | 0.89 s | no cycle |
| **Dark Chamber** | Dark, absorbent chamber. | Bright sources. | Chamber | 1.60 s | 1.42 s | 0.84 s | no cycle |
| **Dark Velvet Chamber** | Convolution with the Dark Velvet Chamber IR: early reflections and highs that die away in 0.6 s. | Vocals, strings, mellow drums. | Conv · Dark Velvet Chamber | IR | 1.54 s | 0.98 s | no cycle |
| **Intimate Chamber** | Small chamber with close source position. | Solo voice or instrument. | Chamber | 1.00 s | 0.90 s | 0.85 s | no cycle |
| **Large Chamber** | Big chamber with a longer tail. | Strings, choirs. | Chamber | 2.20 s | 1.99 s | 1.54 s | no cycle |
| **Studio Chamber** | Classic studio echo chamber. | Vocals, strings, drums. | Chamber | 1.40 s | 1.27 s | 0.89 s | no cycle |
| **Vintage Chamber** | Narrow, dark chamber with vintage colour. | Retro productions. | Chamber | 1.50 s | 1.37 s | 1.15 s | no cycle |
| **Vocal Chamber** | Chamber tuned for vocals. | Lead vocals. | Chamber | 1.30 s | 1.18 s | 0.89 s | no cycle |

## Chorus (11)

| Preset | Descrizione | Uso | Algoritmo | T60 impostato | T30 misurato | EDT | Routing |
|---|---|---|---|---|---|---|---|
| **Classic Chorus** | Two-voice classic chorus. | Guitars, keys. | — | — | — | — | no cycle |
| **Deep Chorus** | Deep modulation with feedback. | Synths, effects. | — | — | — | — | no cycle |
| **Ensemble** | Six detuned voices with random modulation: string-ensemble texture. | Strings, pads, organs. | — | — | — | — | no cycle |
| **Fast Chorus** | Fast, vibrato-like chorus. | Organs, leads. | — | — | — | — | no cycle |
| **Multi-Voice Chorus** | Five voices with sample-and-hold movement smoothed. | Pads, textures. | — | — | — | — | no cycle |
| **Slow Chorus** | Very slow, deep movement. | Pads, ambient guitars. | — | — | — | — | no cycle |
| **Stereo Guitar Chorus** | Three-voice wide chorus for clean guitars. | Clean electric guitars. | — | — | — | — | no cycle |
| **Subtle Vocal Chorus** | Gentle chorus for vocal thickening. | Lead and backing vocals. | — | — | — | — | no cycle |
| **Thick Synth Chorus** | Eight-voice thick chorus. | Synth leads and pads. | — | — | — | — | no cycle |
| **Vintage Chorus** | Slow, deep two-voice chorus with a triangle LFO. | Electric piano, guitars. | — | — | — | — | no cycle |
| **Wide Chorus** | Four voices spread across the field. | Pads, synths. | — | — | — | — | no cycle |

## Delay (15)

| Preset | Descrizione | Uso | Algoritmo | T60 impostato | T30 misurato | EDT | Routing |
|---|---|---|---|---|---|---|---|
| **Analog-Inspired Delay** | Dark, slightly saturated repeats with soft modulation. | Synths, guitars. | — | — | — | — | no cycle |
| **Bright Feedback** | Bright, long feedback trail. | Plucks, percussion. | — | — | — | — | no cycle |
| **Clean Stereo Delay** | Clean, synced stereo delay. | Any source. | — | — | — | — | no cycle |
| **Dark Feedback** | Long dark feedback trail. | Ambient guitar, pads. | — | — | — | — | no cycle |
| **Diffused Delay** | Repeats smeared by allpass diffusion in the feedback path. | Pads, vocals. | — | — | — | — | no cycle |
| **Ducking Delay** | Delay that ducks under the input. | Vocals and lead instruments. | — | — | — | — | no cycle |
| **Filtered Delay** | Band-limited repeats like a telephone echo. | Vocals, effects. | — | — | — | — | no cycle |
| **Freeze Delay** | Delay buffer held in an infinite loop. | Sound design, live looping. | — | — | — | — | no cycle |
| **Long Feedback** | Very long feedback for dub-style trails. | Dub, effects. | — | — | — | — | no cycle |
| **Multi-Tap** | Four spaced taps panned across the field. | Vocals, guitars. | — | — | — | — | no cycle |
| **Rhythmic Delay** | Multi-tap rhythmic pattern. | Drums, percussion, synth stabs. | — | — | — | — | no cycle |
| **Short Delay** | Short doubling delay. | Vocals, guitars. | — | — | — | — | no cycle |
| **Slapback** | Single short slap echo. | Rockabilly vocals, guitars. | — | — | — | — | no cycle |
| **Tape-Inspired Delay** | Wow, flutter, saturation and dark repeats inspired by tape echo. | Guitars, vocals, synths. | — | — | — | — | no cycle |
| **Vintage Delay** | Darkened repeats with gentle saturation. | Guitars, vocals. | — | — | — | — | no cycle |

## Experimental (11)

| Preset | Descrizione | Uso | Algoritmo | T60 impostato | T30 misurato | EDT | Routing |
|---|---|---|---|---|---|---|---|
| **Alien Environment** | Sample-and-hold chorus into a modulated cathedral. | Sound design, sci-fi. | Cathedral | 6.00 s | 5.47 s | 6.88 s | no cycle |
| **Chaotic Feedback** | Delay, chorus and tail in a loop with the Cycle Guard as a safety net. | Sound design. | Hall | 6.00 s | 6.88 s | 23.86 s | cycle, not guaranteed |
| **Comb Resonator Space** | Flanger with extreme feedback before a short room: tuned comb resonance. | Percussion, sound design. | Room | 0.80 s | 0.75 s | 0.24 s | no cycle |
| **Diffusion Cascade** | Delay into two diffusion stages into a long tail: smeared echo cascade. | Pads, ambient. | Hall | 4.00 s | 5.56 s | 5.96 s | no cycle |
| **Experimental Stereo** | Asymmetric four-stage ping-pong into a wide diffuser. | Stereo experiments. | — | — | — | — | no cycle |
| **Glitch Reverb** | Short ping-pong bursts through a stepped chorus into a plate. | Electronic music. | Plate | 1.20 s | 1.07 s | 1.62 s | no cycle |
| **Infinite Modulation** | Frozen tail through a slow chorus: endless moving drone. | Drones, sound design. | Hall | 10.00 s | 9.39 s | 7.52 s | no cycle |
| **Metallic Space** | Short dense lines with high feedback flanger: metallic room. | Sound design. | Plate | 2.50 s | 2.35 s | 1.93 s | no cycle |
| **Reversed Cathedral** | Velvet Cathedral IR played backwards and cut to 60 % of its length. | Sound design, transitions. | Conv · Velvet Cathedral (rev.) | IR | 0.47 s | 13.91 s | no cycle |
| **Sparse Grain Space** | Sparse Grain IR: velvet noise at only 300 pulses per second, so individual grains are audible. | Sound design, percussion. | Conv · Sparse Grain | IR | 1.29 s | 1.13 s | no cycle |
| **Synthetic Environment** | Eco-density hall with zero diffusion: deliberately artificial. | Lo-fi, sound design. | Hall | 2.50 s | 2.23 s | 1.92 s | no cycle |

## Flanger (10)

| Preset | Descrizione | Uso | Algoritmo | T60 impostato | T30 misurato | EDT | Routing |
|---|---|---|---|---|---|---|---|
| **Classic Flanger** | Classic sweeping flanger. | Guitars, drums, synths. | — | — | — | — | no cycle |
| **Deep Flanger** | Strong feedback, wide sweep. | Synths, effects. | — | — | — | — | no cycle |
| **Diffused Flanger** | Flanger followed by allpass diffusion. | Pads, textures. | — | — | — | — | no cycle |
| **Feedback Flanger** | Negative feedback for hollow resonance. | Drums, synths. | — | — | — | — | no cycle |
| **Metallic Flanger** | Short manual delay with high feedback: metallic ringing. | Sound design. | — | — | — | — | no cycle |
| **Stereo Flanger** | Flanger with 180 degree stereo phase. | Stereo sources. | — | — | — | — | no cycle |
| **Subtle Flanger** | Gentle, slow flanger. | Vocals, keys. | — | — | — | — | no cycle |
| **Synth Flanger** | Tempo-free fast flanger for synths. | Synth leads, arps. | — | — | — | — | no cycle |
| **Through-Zero** | Through-zero flanging with complete cancellation at the zero point. | Drums, full mixes, guitars. | — | — | — | — | no cycle |
| **Vocal Flanger** | Light flanger voiced for vocals. | Vocal effects. | — | — | — | — | no cycle |

## Hall (13)

| Preset | Descrizione | Uso | Algoritmo | T60 impostato | T30 misurato | EDT | Routing |
|---|---|---|---|---|---|---|---|
| **Bright Hall** | Hall with long high-frequency decay. | Dull or dark sources. | Hall | 2.20 s | 2.07 s | 2.00 s | no cycle |
| **Cathedral** | Huge stone cathedral. | Choirs, organs, ambient pieces. | Cathedral | 7.00 s | 6.54 s | 6.41 s | no cycle |
| **Cinematic Hall** | Huge, slow-modulated hall for cinematic beds. | Trailers, scoring, sound design. | Hall | 5.00 s | 4.59 s | 3.31 s | no cycle |
| **Concert Hall** | Classic concert hall. | Orchestral and acoustic music. | Hall | 2.20 s | 2.03 s | 2.00 s | no cycle |
| **Dark Hall** | Hall with strong high damping. | Bright sources, brass. | Hall | 2.60 s | 2.39 s | 1.75 s | no cycle |
| **Dense Hall** | Hall with 32 lines and full diffusion for maximum density. | Percussive sources, transients. | Hall | 2.20 s | 1.99 s | 1.35 s | no cycle |
| **Grand Hall** | Very large hall with a long tail. | Orchestral swells, cinematic pieces. | Hall | 3.40 s | 3.17 s | 3.08 s | no cycle |
| **Long Hall** | Hall with an extended tail. | Pads, slow strings. | Hall | 4.50 s | 4.11 s | 3.67 s | no cycle |
| **Small Hall** | Compact hall for chamber music. | Chamber ensembles, piano. | Hall | 1.50 s | 1.36 s | 1.20 s | no cycle |
| **Smooth Hall** | High-diffusion hall with gentle modulation. | Piano, strings, vocals. | Hall | 2.50 s | 2.27 s | 2.13 s | no cycle |
| **Velvet Cathedral** | Full convolution with the built-in Velvet Cathedral IR: 6 s mid-band decay, 10 s long. | Choir, organ, slow pads. | Conv · Velvet Cathedral | IR | 5.46 s | 3.86 s | no cycle |
| **Velvet Concert Hall** | Full convolution with the built-in Velvet Hall IR (2.6 s mid-band decay, darker highs). | Orchestral, piano, choir. | Conv · Velvet Hall | IR | 2.33 s | 1.74 s | no cycle |
| **Wide Hall** | Hall with widely spaced early reflections and extra width. | Stereo pads, strings. | Hall | 2.60 s | 2.36 s | 2.34 s | no cycle |

## Hybrid & Integrated (14)

| Preset | Descrizione | Uso | Algoritmo | T60 impostato | T30 misurato | EDT | Routing |
|---|---|---|---|---|---|---|---|
| **Ambient Feedback** | Ping-pong and hall in a guaranteed-stable feedback loop. | Ambient textures. | Hall | 3.50 s | 3.58 s | 4.01 s | cycle, guaranteed |
| **Chorus Reverb** | Hall tail through a chorus. | Pads, guitars, vocals. | Hall | 2.50 s | 2.25 s | 2.18 s | no cycle |
| **Complex Stereo Space** | Diffuser, chorus and hall in parallel and series. | Stereo pads and synths. | Hall | 3.00 s | 2.70 s | 3.30 s | no cycle |
| **Convolution Into Tail** | Velvet Room convolution feeding the algorithmic hall tail (routing preset Convolution Into Tail). | Drums, piano. | Hall + Conv · Velvet Room | 2.20 s | 0.97 s | 0.59 s | no cycle |
| **Delay Reverb** | Delay repeats feeding a hall. | Vocals, leads. | Hall | 2.60 s | 3.46 s | 21.61 s | no cycle |
| **Flanged Reflections** | Early reflections through a flanger into the tail (scenario E). | Drums, guitars. | Room | 1.60 s | 1.77 s | 1.48 s | no cycle |
| **Flanger Reverb** | Plate tail through a slow flanger. | Synths, guitars. | Plate | 2.50 s | 2.37 s | 1.87 s | no cycle |
| **Hybrid Cathedral** | Hybrid: 120 ms of the Velvet Cathedral IR handing over to a matched, gently modulated algorithmic tail. | Pads, choir, ambient guitars. | Hybrid · Velvet Cathedral | IR × 1.00 | 5.47 s | 3.52 s | no cycle |
| **Hybrid Extended Hall** | Hybrid: Velvet Hall early field with the matched tail stretched to twice the IR's decay time. | Slow pads, cinematic beds. | Hybrid · Velvet Hall | IR × 2.00 | 4.87 s | 3.28 s | no cycle |
| **Infinite Delay Reverb** | Long feedback delay into a very long hall. | Ambient guitars. | Hall | 8.00 s | 10.93 s | 11.06 s | no cycle |
| **Modulated Hall** | Hall with deep internal modulation and a chorus on the tail. | Piano, strings, pads. | Hall | 3.00 s | 2.72 s | 2.59 s | no cycle |
| **Ping Pong Reverb** | Ping-pong bounces feeding a stereo hall. | Vocals, synths. | Hall | 2.40 s | 3.01 s | 6.61 s | no cycle |
| **Rhythmic Space** | Multi-tap delay into ping-pong into a room (scenario C). | Drums, percussion. | Room | 1.40 s | 2.14 s | 3.96 s | no cycle |
| **Spatial Chorus** | Chorus on the early reflections only. | Guitars, keys. | Room | 1.20 s | 1.07 s | 0.57 s | no cycle |

## Instruments (19)

| Preset | Descrizione | Uso | Algoritmo | T60 impostato | T30 misurato | EDT | Routing |
|---|---|---|---|---|---|---|---|
| **Acoustic Guitar** | Warm medium room for acoustic guitar. | Acoustic guitar. | Room | 0.90 s | 0.79 s | 0.59 s | no cycle |
| **Bass** | Very short, low-cut ambience for bass. | Bass guitar, synth bass. | Ambience | 0.30 s | 0.27 s | 0.14 s | no cycle |
| **Brass** | Hall with darker highs for brass. | Brass sections. | Hall | 2.20 s | 1.96 s | 1.49 s | no cycle |
| **Drum Bus** | Short dense room for the drum bus. | Drum bus. | Room | 0.60 s | 0.53 s | 0.27 s | no cycle |
| **Electric Guitar** | Plate with slight pre-delay for electric guitar. | Electric guitars. | Plate | 1.30 s | 1.20 s | 1.12 s | no cycle |
| **Electric Piano** | Chorused plate for electric piano. | Electric piano. | Plate | 1.80 s | 1.63 s | 1.32 s | no cycle |
| **Gated Hall Drums** | Gated Hall IR: a wide 600 ms gated space. | Drum bus, toms. | Conv · Gated Hall | IR | 1.34 s | 2.02 s | no cycle |
| **Gated Snare Room** | Gated Room IR: a dense reverb cut off at 320 ms (the gated drum sound, from a synthetic IR). | Snare, toms, claps. | Conv · Gated Room | IR | 0.65 s | 1.54 s | no cycle |
| **Instrument Bus** | Neutral small hall for instrument groups. | Instrument buses. | Hall | 1.40 s | 1.27 s | 1.19 s | no cycle |
| **Kick** | Tiny room for kick drums. | Kick drum. | Room | 0.25 s | 0.22 s | 0.11 s | no cycle |
| **Nonlinear Drum Burst** | Nonlinear Burst IR: rising, then linearly falling envelope over 450 ms. | Snare, percussion. | Conv · Nonlinear Burst | IR | 0.51 s | 1.54 s | no cycle |
| **Overheads** | Wide natural room for overheads. | Drum overheads. | Room | 1.00 s | 0.89 s | 0.64 s | no cycle |
| **Percussion** | Bright ambience for percussion. | Hand percussion. | Ambience | 0.60 s | 0.55 s | 0.36 s | no cycle |
| **Piano** | Concert hall voiced for piano. | Acoustic piano. | Hall | 2.20 s | 2.00 s | 1.76 s | no cycle |
| **Snare** | Bright room-plate for snares. | Snare drum. | Room | 0.90 s | 0.82 s | 0.57 s | no cycle |
| **Strings** | Concert hall for strings. | String sections. | Hall | 2.50 s | 2.30 s | 2.21 s | no cycle |
| **Synth Lead** | Delay plus plate for synth leads. | Mono synth leads. | Plate | 1.40 s | 2.18 s | — | no cycle |
| **Synth Pad** | Long modulated hall for pads. | Synth pads. | Hall | 4.00 s | 3.66 s | 3.34 s | no cycle |
| **Toms** | Medium room for toms. | Toms. | Room | 0.80 s | 0.72 s | 0.48 s | no cycle |

## Mastering & Bus (10)

| Preset | Descrizione | Uso | Algoritmo | T60 impostato | T30 misurato | EDT | Routing |
|---|---|---|---|---|---|---|---|
| **Controlled Tail** | Short tail with strong low and high damping. | Mix bus. | Room | 0.80 s | 0.68 s | 0.40 s | no cycle |
| **Convolution Glue Room** | Velvet Room IR cut to 40 % with a 200 Hz low cut, at a very low level. | Mix bus, drum bus. | Conv · Velvet Room | IR | 0.72 s | 0.65 s | no cycle |
| **Gentle Plate** | Low-level plate for glue. | Mix bus, vocal bus. | Plate | 1.20 s | 1.09 s | 1.00 s | no cycle |
| **Low Density Space** | Eco density ambience for subtle depth. | Mix bus. | Room | 0.70 s | 0.63 s | 0.55 s | no cycle |
| **Minimal Stereo Enhancement** | Early reflections only, wide, at low level. | Mix bus, mono-ish stems. | Ambience | 0.20 s | 0.06 s | 0.10 s | no cycle |
| **Soft High End** | Dark ambience that softens the top. | Bright mixes. | Ambience | 0.50 s | 0.45 s | 0.22 s | no cycle |
| **Stereo Ambience** | Wide ambience at low level. | Mix bus, stems. | Ambience | 0.40 s | 0.36 s | 0.20 s | no cycle |
| **Subtle Room** | Barely audible room for a full mix. | Mix bus. | Room | 0.60 s | 0.53 s | 0.32 s | no cycle |
| **Transparent Space** | Neutral, very short space. | Mix bus. | Ambience | 0.30 s | 0.26 s | 0.15 s | no cycle |
| **Wide Hall** | Low-level wide hall for stems. | Orchestral or ambient stems. | Hall | 2.00 s | 1.81 s | 1.79 s | no cycle |

## Ping Pong (9)

| Preset | Descrizione | Uso | Algoritmo | T60 impostato | T30 misurato | EDT | Routing |
|---|---|---|---|---|---|---|---|
| **Classic Ping Pong** | Left-right bouncing eighths. | Any source. | — | — | — | — | no cycle |
| **Diffused Ping Pong** | Bounces smeared by diffusion. | Pads, vocals. | — | — | — | — | no cycle |
| **Filtered Ping Pong** | Band-limited bounces. | Effects, vocals. | — | — | — | — | no cycle |
| **Long Ping Pong** | Long, slowly decaying bounces. | Ambient, dub. | — | — | — | — | no cycle |
| **Multi-Stage Ping Pong** | Stereo input bouncing through three stages. | Stereo sources. | — | — | — | — | no cycle |
| **Rhythmic Ping Pong** | Three-stage ring with asymmetric timing. | Percussion, synth arps. | — | — | — | — | no cycle |
| **Stereo Cascade** | Four-stage ring spreading repeats inwards. | Plucks, keys. | — | — | — | — | no cycle |
| **Vocal Ping Pong** | Mono-safe, moderately wide bounces voiced for vocals. | Lead vocals. | — | — | — | — | no cycle |
| **Wide Ping Pong** | Dotted bounces with full width. | Vocals, guitars. | — | — | — | — | no cycle |

## Plate (11)

| Preset | Descrizione | Uso | Algoritmo | T60 impostato | T30 misurato | EDT | Routing |
|---|---|---|---|---|---|---|---|
| **Bright Plate** | Very bright plate for sparkle. | Acoustic guitars, percussion. | Plate | 1.40 s | 1.32 s | 1.24 s | no cycle |
| **Dark Plate** | Heavily damped, warm plate. | Bright vocals, brass. | Plate | 2.20 s | 2.02 s | 1.56 s | no cycle |
| **Dense Plate** | Maximum-density plate. | Percussive sources. | Plate | 1.80 s | 1.66 s | 1.51 s | no cycle |
| **Long Plate** | Long plate wash. | Slow vocals, pads. | Plate | 3.50 s | 3.17 s | 2.75 s | no cycle |
| **Modern Plate** | Clean, bright, fast plate. | Pop vocals, synths. | Plate | 1.60 s | 1.49 s | 1.41 s | no cycle |
| **Short Plate** | Short plate for quick ambience. | Drums, rhythm guitars. | Plate | 0.80 s | 0.73 s | 0.67 s | no cycle |
| **Smooth Plate** | Highly diffused, gently modulated plate. | Keys, guitars, vocals. | Plate | 2.00 s | 1.84 s | 1.63 s | no cycle |
| **Snare Plate** | Bright, short plate for snare drums. | Snare, claps. | Plate | 1.20 s | 1.08 s | 1.06 s | no cycle |
| **Velvet Plate** | Convolution with the built-in Velvet Plate IR: dense from the first millisecond, bright 2 s decay. | Vocals, snare, synths. | Conv · Velvet Plate | IR | 1.83 s | 1.81 s | no cycle |
| **Vintage Plate** | Dark, dense plate with a classic smooth tail. | Vocals, snares, guitars. | Plate | 2.00 s | 1.82 s | 1.54 s | no cycle |
| **Vocal Plate** | Plate voiced for lead vocals: pre-delay, low cut, soft top. | Lead vocals. | Plate | 1.70 s | 1.56 s | 1.41 s | no cycle |

## Room (14)

| Preset | Descrizione | Uso | Algoritmo | T60 impostato | T30 misurato | EDT | Routing |
|---|---|---|---|---|---|---|---|
| **Bright Room** | Medium room with bright walls. | Dull sources needing lift. | Room | 0.80 s | 0.75 s | 0.55 s | no cycle |
| **Concrete Room** | Hard, bright room with long high-frequency decay. | Drums, industrial textures. | Room | 1.20 s | 1.15 s | 0.61 s | no cycle |
| **Dark Room** | Medium room with absorbent, dark walls. | Harsh sources. | Room | 0.80 s | 0.69 s | 0.39 s | no cycle |
| **Dead Room** | Almost dry: a faint, very short, absorbent space. | Sources that need realism but no audible room. | Room | 0.20 s | 0.19 s | 0.14 s | no cycle |
| **Intimate Room** | Small close room with the source near the listener. | Solo instruments and close voices. | Room | 0.50 s | 0.46 s | 0.45 s | no cycle |
| **Large Room** | Large room approaching a small hall. | Ensembles, drums, piano. | Room | 1.10 s | 0.98 s | 0.55 s | no cycle |
| **Live Room** | Lively tracking room with bright reflections. | Drums, live bands. | Room | 0.90 s | 0.81 s | 0.38 s | no cycle |
| **Medium Room** | General-purpose medium room. | Almost any source. | Room | 0.75 s | 0.66 s | 0.44 s | no cycle |
| **Natural Ambience** | Natural short ambience. | Dry multitracks. | Ambience | 0.40 s | 0.35 s | 0.17 s | no cycle |
| **Reflection Room** | Strong early reflections, almost no tail. | Mono sources needing width and position. | Room | 0.30 s | 0.08 s | 0.13 s | no cycle |
| **Small Room** | Small room with a lively early field. | Drums, guitars, voices needing a small space. | Room | 0.45 s | 0.40 s | 0.36 s | no cycle |
| **Tight Studio** | Very tight, treated studio sound. | Drums and percussion in modern productions. | Room | 0.30 s | 0.27 s | 0.12 s | no cycle |
| **Velvet Room** | Convolution with the built-in Velvet Room IR: a dense, static small room with discrete early reflections. | Drums, guitars, dry vocals. | Conv · Velvet Room | IR | 0.69 s | 0.58 s | no cycle |
| **Wooden Room** | Warm room with absorptive, wood-like damping. | Acoustic guitar, strings, voices. | Room | 0.80 s | 0.70 s | 0.47 s | no cycle |

## Singing & Performance (14)

| Preset | Descrizione | Uso | Algoritmo | T60 impostato | T30 misurato | EDT | Routing |
|---|---|---|---|---|---|---|---|
| **Airy Vocal** | Bright, light plate adding air above the voice. | Breathy, light singing. | Plate | 1.50 s | 1.41 s | 1.32 s | no cycle |
| **Bright Vocal** | Bright room-plate blend for upbeat singing. | Upbeat pop singing. | Room | 1.00 s | 0.93 s | 0.76 s | no cycle |
| **Choir Space** | Large church-like space for choirs. | Choirs and ensembles. | Cathedral | 4.50 s | 4.10 s | 3.84 s | no cycle |
| **Dark Vocal** | Dark chamber for moody singing. | Moody, intimate songs. | Chamber | 1.60 s | 1.43 s | 0.86 s | no cycle |
| **Deep Vocal** | Large dark hall that adds depth and weight. | Low voices, baritone leads. | Hall | 2.80 s | 2.59 s | 2.12 s | no cycle |
| **Harmony Space** | Medium hall that sits harmonies just behind the lead. | Harmonies and BV pads. | Hall | 1.80 s | 1.64 s | 1.34 s | no cycle |
| **Layered Vocal** | Wide diffuse hall that blends stacked vocals into one texture. | Vocal stacks, layered harmonies. | Hall | 2.20 s | 1.99 s | 1.94 s | no cycle |
| **Lead Vocal Hall** | Concert-hall support for a sung lead. | Sung leads, musical theatre. | Hall | 2.40 s | 2.19 s | 2.15 s | no cycle |
| **Long Sustain** | Long hall tail for slow, sustained singing. | Slow ballads, choral leads. | Hall | 3.80 s | 3.45 s | 3.15 s | no cycle |
| **Natural Sustain** | Hall whose tail extends sustained notes naturally. | Held notes, legato phrases. | Hall | 2.00 s | 1.83 s | 1.77 s | no cycle |
| **Tight Vocal Room** | Tight room for energetic sung performances. | Up-tempo songs, live vocals. | Room | 0.60 s | 0.54 s | 0.42 s | no cycle |
| **Vocal Bloom** | Late-onset hall: long pre-delay and slow diffusion so the tail blooms after the note. | Ballad climaxes, held final notes. | Hall | 3.00 s | 2.76 s | 2.66 s | no cycle |
| **Vocal Doubles** | Subtle multi-voice chorus with a short room: a double-tracked impression. | Single vocal takes needing thickness. | Room | 0.50 s | 0.41 s | 0.08 s | no cycle |
| **Vocal Throws** | Ducked dotted-eighth delay into a hall, for end-of-phrase throws. | Vocal throws on chosen words (automate the send). | Hall | 2.50 s | 2.93 s | 35.93 s | no cycle |

## Vocal Reverb (27)

| Preset | Descrizione | Uso | Algoritmo | T60 impostato | T30 misurato | EDT | Routing |
|---|---|---|---|---|---|---|---|
| **Background Vocal Space** | Wider, darker, longer space that pushes backing vocals behind the lead. | Backing vocals, harmonies. | Hall | 2.00 s | 1.81 s | 1.45 s | no cycle |
| **Bright Vocal Plate** | Bright, fast plate that adds sheen and air. | Modern pop and EDM vocals. | Plate | 1.60 s | 1.50 s | 1.43 s | no cycle |
| **Broadcast Ambience** | Very short ambience for radio and broadcast voices. | Radio, announcements, ads. | Ambience | 0.30 s | 0.27 s | 0.21 s | no cycle |
| **Cinematic Vocal** | Huge hall with long pre-delay and slow modulation. | Trailer vocals, soundtrack vocals. | Hall | 4.50 s | 4.16 s | 3.94 s | no cycle |
| **Dream Vocal** | Chorused long plate for a floating, dreamy voice. | Dream-pop and shoegaze vocals. | Plate | 3.00 s | 2.75 s | 2.38 s | no cycle |
| **Dry Vocal Enhancement** | Barely audible early reflections that add realism to a dry booth recording. | Booth recordings, voice-over. | Ambience | 0.25 s | 0.05 s | 0.08 s | no cycle |
| **Ethereal Vocal** | Long, bright cathedral-like space with diffused delay feeding it. | Ambient vocals, choirs, pads. | Cathedral | 6.00 s | 5.56 s | 5.81 s | no cycle |
| **Hybrid Vocal Hall** | Hybrid: the first 80 ms of the Velvet Hall IR, then an algorithmic tail matched to the IR and shortened to 85 %. | Ballads, pop vocals. | Hybrid · Velvet Hall | IR × 0.85 | 2.00 s | 1.63 s | no cycle |
| **Intimate Vocal** | Small, close space with a soft short tail that stays behind a close-miked voice. | Close vocals, ballads, spoken word. | Room | 0.55 s | 0.49 s | 0.51 s | no cycle |
| **Lead Vocal Presence** | Early-reflection-heavy room with a short tail that pushes the vocal forward. | Lead vocals that sit too far back. | Room | 0.70 s | 0.61 s | 0.46 s | no cycle |
| **Long Vocal Hall** | Large hall with a long, smooth tail for slow songs. | Ballads, orchestral pop, worship. | Hall | 3.20 s | 2.91 s | 2.92 s | no cycle |
| **Modern Pop Vocal** | Plate plus slap: short pre-delayed plate with a quiet eighth-note delay into the tail. | Contemporary pop lead vocals. | Plate | 1.40 s | 1.28 s | 1.27 s | no cycle |
| **Natural Vocal Room** | Neutral medium room that sounds like a good recording space. | Any lead vocal that needs natural air. | Room | 0.80 s | 0.71 s | 0.55 s | no cycle |
| **Podcast Room** | Treated small room for consistent podcast voices. | Podcast and interview voices recorded dry. | Room | 0.40 s | 0.36 s | 0.22 s | no cycle |
| **R&B Vocal** | Lush modulated plate with a long pre-delay for smooth R&B leads. | R&B and neo-soul vocals. | Plate | 2.20 s | 2.02 s | 1.83 s | no cycle |
| **Rap Vocal** | Tight room with short decay that keeps rap vocals articulate. | Rap verses and fast delivery. | Room | 0.45 s | 0.40 s | 0.31 s | no cycle |
| **Rock Vocal** | Medium plate with a slap-like short room for rock leads. | Rock vocals over guitars. | Plate | 1.20 s | 1.10 s | 1.06 s | no cycle |
| **Short Vocal Ambience** | Very short ambience that thickens a dry voice. | Dry vocals that sound pasted on. | Ambience | 0.35 s | 0.31 s | 0.18 s | no cycle |
| **Soft Vocal Tail** | Gentle, darkened tail that never competes with the words. | Acoustic vocals, folk, jazz. | Hall | 1.60 s | 1.47 s | 1.37 s | no cycle |
| **Spoken Word** | Small natural room tuned for intelligibility. | Narration, audiobooks, poetry. | Room | 0.45 s | 0.39 s | 0.35 s | no cycle |
| **Studio Vocal** | Controlled studio live-room sound with a clean, short tail. | Pop and rock lead vocals in a dense mix. | Room | 1.00 s | 0.91 s | 0.62 s | no cycle |
| **Trap Vocal** | Dark hall ducked by the voice, with a quarter-note delay feeding it. | Trap and melodic rap vocals. | Hall | 2.40 s | 2.69 s | 9.31 s | no cycle |
| **Velvet Vocal Plate** | Velvet Plate IR with 40 ms pre-delay and band limits that keep consonants clear. | Lead vocals. | Conv · Velvet Plate | IR | 1.87 s | 1.85 s | no cycle |
| **Vintage Vocal** | Dark, narrow chamber reminiscent of classic echo chambers. | Retro soul, 60s pop, doo-wop. | Chamber | 1.50 s | 1.34 s | 1.00 s | no cycle |
| **Warm Vocal Plate** | Dense plate with darkened highs for a warm, smooth vocal tail. | Soul, ballads, warm pop vocals. | Plate | 1.80 s | 1.66 s | 1.42 s | no cycle |
| **Whisper Space** | Dark, soft room that adds intimacy to whispers without hiss. | Whispered vocals, ASMR, close voice-over. | Room | 0.60 s | 0.53 s | 0.43 s | no cycle |
| **Wide Vocal Space** | Wide stereo hall that opens the sides while the voice stays centred. | Lead vocals in sparse arrangements. | Hall | 2.20 s | 1.98 s | 1.96 s | no cycle |

