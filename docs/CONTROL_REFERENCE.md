# ZYGOTE REVERB - Control reference

Every control, with its range, its default and the help text shown in the plug-in. Written by `zygote_reverb_ui_snapshot docs/CONTROL_REFERENCE.md` from the plug-in itself. How to use them is in the [user manual](USER_MANUAL.md); the identifiers for hosts and preset files are in [PARAMETERS.md](PARAMETERS.md).

On its own panel an effect's name is left out of the labels: *Delay Feedback* is *FEEDBACK* there.

## REVERB (with Algorithm, Density and FREEZE above)

| Control | Range | Default | What it does |
|---|---|---|---|
| **Algorithm** | Room, Chamber, Hall, Cathedral, Plate, Ambience | Hall | Kind of space. Room, Chamber, Hall and Cathedral are rooms of growing size; Plate has no room reflections and is dense at once; Ambience is a very small space carried by its early reflections. |
| **Size** | 0 % to 100 % | 50 % | Size of the space: scales the late-network delay lines and the early-reflection room. |
| **Decay** | 0.10 s to 30.0 s | 2.50 s | Mid-band decay time T60 of the late tail (60 dB of decay). |
| **Low Decay** | 0.25x to 4.00x | 1.20x | Decay time below the low crossover, as a multiple of the mid decay (decay EQ, not an output EQ). |
| **High Decay** | 0.10x to 2.00x | 0.55x | Decay time above the high crossover, as a multiple of the mid decay: lower values make the tail darken as it decays. |
| **Low Crossover** | 50.0 Hz to 1.00 kHz | 250 Hz | Crossover between the low and mid decay bands. |
| **High Crossover** | 1.00 kHz to 16.0 kHz | 4.50 kHz | Crossover between the mid and high decay bands. |
| **Pre-Delay** | 0.00 ms to 500 ms | 20.0 ms | Time between the dry sound and the first reflection. |
| **Diffusion** | 0 % to 100 % | 70 % | How dense the beginning of the tail is. From 60 % on it is dense at once; below, its first 85 ms thin out into separate grains. The decay time does not change. |
| **Modulation** | 0 % to 100 % | 30 % | Slow random movement of the tail (depth scaled per algorithm): every frequency wanders between the ears on a way of its own, the level of a held note stays. |
| **Mod Rate** | 0.05 Hz to 5.00 Hz | 0.50 Hz | Speed of Modulation and of Motion. |
| **Density** | Eco (8 lines), Standard (16 lines), High (32 lines) | Standard (16 lines) | How finely Modulation moves the tail: 3, 5 or 7 stages. Without Modulation the three sound the same. In the classic engines, with Shimmer and with Decay Slopes: the delay lines of the network (more lines, more resonances, more CPU). |
| **Freeze** | off, on | off | Holds the current tail indefinitely and mutes new input into the tail. |
| **Tail Level** | -24.0 dB to 12.0 dB | 0.0 dB | Level of the tail (the decaying part of the reverb). |
| **Freeze Modulation** | off, on | off | While Freeze is fully engaged, also holds the delay-line modulation: the frozen tail stops drifting in pitch. |
| **Sound Engine** | Current, Classic 0.3, Classic 0.4, Classic 0.5, Classic 0.6 | Current | Current: the v0.7 sound (a designed tail: its level stays level in every band, it never repeats itself, and every held note gets the same reverb). Classic 0.6, 0.5, 0.4 and 0.3: the sound of those versions; sessions and presets saved with them load this way. |
| **Freeze Mode** | Freeze, Infinite, Near-Infinite, Kill Input | Freeze | What FREEZE does. Freeze: holds the tail, mutes the input. Infinite: holds the tail and keeps adding the input. Near-Infinite: 90 s decay, input on. Kill Input: mutes the input and lets the tail ring out. |
| **Motion** | 0 % to 100 % | 0 % | Movement of the tail without detuning: its stereo picture turns slowly, before and after the modulation (speed: Mod Rate). Unlike Modulation it changes no delay, so pitch stays put. |
| **Tone Correction** | off, on | off | Jot's tonal correction: the tail's energy becomes flat over frequency, so a band that rings longer (Low Decay above 1, decay EQ boosts) no longer sounds louder too. Changes the colour, not the decay. |
| **Pre-Delay Sync** | off, on | off | The pre-delay follows the tempo of the host (note value below) instead of milliseconds. |
| **Pre-Delay Note** | note values, 1/64 to 2/1 | 1/16 | Note value of the synchronised pre-delay (at most 500 ms). |

## SHAPE

| Control | Range | Default | What it does |
|---|---|---|---|
| **Decay Slopes** | Single, Double, Triple | Single | Number of decay slopes of the late tail: the energy falls at several rates at once, as in coupled rooms. |
| **Slope 2 Time** | 0.05x to 10.00x | 2.50x | Decay time of the second slope, as a multiple of Decay. |
| **Slope 2 Level** | -inf dB to 6.0 dB | -15.0 dB | Level of the second slope at the start, relative to the first. |
| **Slope 3 Time** | 0.05x to 10.00x | 0.35x | Decay time of the third slope, as a multiple of Decay. |
| **Slope 3 Level** | -inf dB to 6.0 dB | -6.0 dB | Level of the third slope at the start, relative to the first. |
| **Shimmer** | 0 % to 100 % | 0 % | Shimmer: share of the recirculating tail that is transposed at every pass (0 = off). Passive: it never adds energy. |
| **Shimmer Pitch** | -24 st to 24 st | 12 st | Interval of the shimmer, added again at every pass. |
| **Shimmer Tone** | 1.00 kHz to 16.0 kHz | 7.00 kHz | Low-pass on the transposed part of the shimmer. |
| **Gate** | off, on | off | Gate on the reverb (the gated-reverb sound): the wet stays open while the key is above the threshold and for the hold time after, then closes in the release time. |
| **Gate Threshold** | -inf dB to 0.0 dB | -40.0 dB | Key level that opens the gate. |
| **Gate Hold** | 0.00 ms to 2000 ms | 300 ms | How long the gate stays open after the key falls below the threshold. |
| **Gate Release** | 1.00 ms to 1000 ms | 40.0 ms | How fast the gate closes after the hold. |
| **Gate Key** | Input, Wet | Input | What opens the gate: the input (each hit opens it, the classic sound) or the wet signal itself. |
| **Vintage Digital** | off, on | off | The converters of an early digital reverb around the early reflections and the tail: a slow clock, few bits, fold-over. Off: the reverb is untouched. |
| **Converter Clock** | 4.00 kHz to 40.0 kHz | 24.0 kHz | Clock of the converters: the reverb's bandwidth is a little under half of it. Modulate it for a drifting clock. |
| **Converter Bits** | 6 bit to 16 bit | 12 bit | Resolution of the gain-ranging converters: fewer bits, more grain, always in proportion to the level of the tail. |
| **Aliasing** | 0 % to 100 % | 25 % | 0 %: the filters stop before half the clock. Up: they let more through, which folds over on the way in and leaves images on the way out. |

## EARLY

| Control | Range | Default | What it does |
|---|---|---|---|
| **Early Level** | -24.0 dB to 12.0 dB | 0.0 dB | Level of the early reflections. |
| **Room Shape** | 0 % to 100 % | 50 % | Proportions of the virtual room of the early reflections. |
| **Distance** | 0 % to 100 % | 40 % | Source distance from the listener inside the room. |
| **Early Width** | 0 % to 100 % | 50 % | Spacing of the two virtual microphones: stereo width of the early reflections. |
| **Early Damping** | 1.00 kHz to 20.0 kHz | 9.00 kHz | High-frequency absorption of the walls (stronger for later reflections). |
| **Mic Pattern** | Omni, Wide Cardioid, Cardioid, Supercardioid, Hypercardioid, Figure-8 | Omni | Polar pattern of the two virtual microphones. Omni hears every reflection alike; directional patterns favour the reflections from the front and change the stereo image (figure-8: rear ones with inverted polarity). The early level stays the same. |
| **Mic Angle** | 0 ° to 90 ° | 45 ° | How far each microphone turns from the source towards its side (45 = an XY pair, 55 = ORTF). No effect with Omni. |
| **Wall Diffusion** | 0 % to 100 % | 100 % | Diffusing walls: share of every reflection that the walls scatter instead of mirroring. Scattered sound arrives as a short diffuse burst; higher orders are scattered more. 0 % = mirrors, with every echo distinct. |

## DELAY

| Control | Range | Default | What it does |
|---|---|---|---|
| **Delay Mode** | Stereo, Mono, Multi-Tap | Stereo | Stereo: two independent delays. Mono: one delay, the same on both sides. Multi-Tap: stereo with four extra taps at fractions of the time. |
| **Delay Sync** | off, on | on | Delay times follow the tempo of the host (the notes) instead of milliseconds. |
| **Delay Time L** | 1.00 ms to 4000 ms | 375 ms | Delay time of the left channel when Sync is off (and of both in Mono). |
| **Delay Time R** | 1.00 ms to 4000 ms | 375 ms | Delay time of the right channel when Sync is off. |
| **Delay Note L** | note values, 1/64 to 2/1 | 1/8D | Note value of the left channel when Sync is on (D dotted, T triplet). |
| **Delay Note R** | note values, 1/64 to 2/1 | 1/8D | Note value of the right channel when Sync is on (D dotted, T triplet). |
| **Delay Feedback** | 0 % to 98 % | 35 % | Repeats feedback. The feedback path is passive (filters, saturation, cross-feed), so it stays stable below 100 %. |
| **Cross Feedback** | 0 % to 100 % | 0 % | Share of the feedback sent to the opposite channel. |
| **Delay Low Cut** | 10.0 Hz to 2.00 kHz | 80.0 Hz | Takes the lows out of the repeats, a little more at every pass. |
| **Delay High Cut** | 500 Hz to 20.0 kHz | 9.00 kHz | Takes the highs out of the repeats, a little more at every pass. |
| **Delay Drive** | 0 % to 100 % | 0 % | Soft saturation inside the feedback loop: later repeats get warmer and rounder. |
| **Delay Diffusion** | 0 % to 100 % | 0 % | Smears the repeats a little more at every pass, until they melt into a wash. |
| **Wow** | 0 % to 100 % | 0 % | Slow, irregular drift of the pitch, as from a worn tape machine (up to 3 ms). |
| **Flutter** | 0 % to 100 % | 0 % | Fast, shallow wobble of the pitch (7.5 Hz). |
| **Delay Ducking** | 0.0 dB to 24.0 dB | 0.0 dB | Lowers the repeats while the input is loud. |
| **Duck Threshold** | -inf dB to 0.0 dB | -30.0 dB | Input level above which Ducking lowers the repeats. |
| **Time Change** | Crossfade, Glide, Tape, Jump, Hold | Crossfade | What a new delay time does. Crossfade: clean change in 40 ms. Glide: pitch bend proportional to the change. Tape: the head speeds up and slows down like a machine (an octave at most). Jump: immediate, 3 ms fade. Hold: the repeats keep their time until the control rests, then change between two repeats. |
| **Delay Freeze** | off, on | off | Holds what is in the delay and loops it; new input is muted. |
| **Tap 1/4** | 0 % to 100 % | 0 % | Level of an extra tap at a quarter of the delay time (Multi-Tap mode). |
| **Tap 1/2** | 0 % to 100 % | 0 % | Level of an extra tap at half the delay time (Multi-Tap mode). |
| **Tap 3/4** | 0 % to 100 % | 0 % | Level of an extra tap at three quarters of the delay time (Multi-Tap mode). |
| **Tap 3/2** | 0 % to 100 % | 0 % | Level of an extra tap at one and a half times the delay time (Multi-Tap mode). |
| **Reverse** | off, on | off | Plays every repeat backwards, in chunks of the delay time. |
| **Delay Interpolation** | Hermite, Lagrange | Hermite | How the delay and ping-pong lines are read between samples (modulation, glides, tape). Hermite: smooth when the time moves. Lagrange: flatter at high frequencies for repeats that sit between samples. |
| **Repeat Pitch** | -24 st to 24 st | 0 st | Transposes every repeat, again at every pass: +12 climbs an octave per repeat, -5 falls by fourths, small intervals drift. 0 = off. The repeats stay in time from 30 ms up (played backwards they come 30 ms late); the taps of Multi-Tap keep their pitch. |

## PING-PONG

| Control | Range | Default | What it does |
|---|---|---|---|
| **Ping-Pong Input** | Left First, Right First, Stereo | Left First | Where the first repeat appears: left, right, or both sides crossing over (Stereo). |
| **Stages** | 2 to 4 | 2 | Positions the repeats visit before they come back to the first one. |
| **Ping-Pong Sync** | off, on | on | The time follows the tempo of the host (the note) instead of milliseconds. |
| **Ping-Pong Time** | 1.00 ms to 2000 ms | 250 ms | Time between two repeats when Sync is off. |
| **Ping-Pong Note** | note values, 1/64 to 2/1 | 1/8 | Note value between two repeats when Sync is on (D dotted, T triplet). |
| **Asymmetry** | -50 % to 50 % | 0 % | Makes the steps uneven: one longer, the next shorter, for a swinging pattern. |
| **Ping-Pong Feedback** | 0 % to 98 % | 50 % | How much of each repeat goes on to the next stage. It always dies away. |
| **Ping-Pong Width** | 0 % to 100 % | 100 % | How far the repeats move to the sides. |
| **Mono Compat** | 0 % to 100 % | 0 % | Blends the pan law towards linear so repeats keep their levels when folded to mono. |
| **Ping-Pong Low Cut** | 10.0 Hz to 2.00 kHz | 100.0 Hz | Takes the lows out of the repeats, a little more at every step. |
| **Ping-Pong High Cut** | 500 Hz to 20.0 kHz | 8.00 kHz | Takes the highs out of the repeats, a little more at every step. |
| **Ping-Pong Diffusion** | 0 % to 100 % | 0 % | Smears the repeats a little more at every step. |
| **Ping-Pong Mod** | 0 % to 100 % | 0 % | Slow movement of the delay times (up to 2 ms): a gentle chorus on the repeats. |
| **Ping-Pong Freeze** | off, on | off | Holds what is in the ping-pong and loops it; new input is muted. |

## CHORUS

| Control | Range | Default | What it does |
|---|---|---|---|
| **Voices** | 1 to 8 | 3 | Number of voices. |
| **Chorus Delay** | 1.00 ms to 40.0 ms | 14.0 ms | Mean delay of the voices. Short: closer to a flanger; long: an audible doubling. |
| **Voice Spread** | 0.00 ms to 20.0 ms | 6.00 ms | How far apart the delays of the voices are. |
| **Chorus Depth** | 0.00 ms to 10.0 ms | 2.50 ms | How far the delays move: the amount of detuning. |
| **Chorus Rate** | 0.01 Hz to 10.0 Hz | 0.35 Hz | Speed of the movement. |
| **Chorus Shape** | Sine, Triangle, Saw, Smooth Random, Sample & Hold | Sine | Shape of the movement. Sample & Hold jumps, with softened steps. |
| **Randomness** | 0 % to 100 % | 25 % | Seeded random modulation mixed into the LFO: less periodic, reproducible movement. |
| **Chorus Width** | 0 % to 100 % | 100 % | How far the voices are spread between left and right. |
| **Chorus Feedback** | -70 % to 70 % | 0 % | Feeds the voices back into the chorus; negative values invert it. |
| **Chorus Mode** | Ensemble, Classic | Ensemble | Ensemble: voices spread across the field, each at a speed of its own. Classic: the chorus of the old boxes, one LFO for all; left and right have the same voices (up to four each), the right side ahead by the Stereo Phase. |
| **Chorus Stereo Phase** | 0 ° to 180 ° | 90 ° | Classic mode: how far the right side is ahead of the left one. 90 degrees is the usual stereo chorus, 180 the widest. |

## FLANGER

| Control | Range | Default | What it does |
|---|---|---|---|
| **Flanger Mode** | Classic, Through-Zero | Classic | Through-zero: the swept path crosses a delayed reference, giving complete cancellation at the zero point. |
| **Manual** | 0.10 ms to 10.0 ms | 2.00 ms | Resting point of the sweep: the shortest delay it moves around. |
| **Flanger Depth** | 0 % to 100 % | 80 % | How far the sweep moves. |
| **Flanger Rate** | 0.01 Hz to 10.0 Hz | 0.25 Hz | Speed of the sweep. |
| **Flanger Shape** | Sine, Triangle, Saw, Smooth Random, Sample & Hold | Triangle | Shape of the sweep. |
| **Flanger Feedback** | -95 % to 95 % | 0 % | Sharpens the comb; negative values move its peaks. |
| **Flanger Mix** | -100 % to 100 % | 100 % | Level of the moving copy; negative values turn peaks into notches. |
| **Stereo Phase** | 0 ° to 180 ° | 90 ° | Offset of the sweep between left and right. |

## DIFFUSER

| Control | Range | Default | What it does |
|---|---|---|---|
| **Diffuser Amount** | 0 % to 100 % | 60 % | How strongly the diffuser smears what is sent through it. |
| **Diffuser Stages** | 2 to 8 | 6 | Number of all-pass stages: more give a denser, longer smear. |
| **Diffuser Size** | 2.00 ms to 60.0 ms | 18.0 ms | Length of the stages: small thickens, large turns into a short burst. |

## CONVOLUTION

| Control | Range | Default | What it does |
|---|---|---|---|
| **Conv Mode** | Convolution, Hybrid | Convolution | Convolution: the whole impulse response. Hybrid: its beginning, then an algorithmic tail matched to it in ten octaves; the decay becomes a live control and long responses cost less CPU. |
| **IR Source** | User IR File, Velvet Room, Velvet Hall, Velvet Cathedral, Velvet Plate, Dark Velvet Chamber, Gated Room, Gated Hall, Reverse Swell, Reverse Long, Nonlinear Burst, Bloom Space, Sparse Grain, Spring Tank, Physical Plate, Room Designer | Velvet Hall | Impulse response of the convolution node: your file, one of the built-in synthetic IRs (velvet noise, generated here; no third-party recordings), or one computed from physics: Spring Tank (a helical wire), Physical Plate (a steel plate, mode by mode), Room Designer (a room from its shape and materials). |
| **4-Channel Order** | LL LR RL RR, LL RL LR RR | LL LR RL RR | Channel order of 4-channel (true-stereo) files: source left to mic left/right, then source right; or per microphone. |
| **Conv Level** | -24.0 dB to 12.0 dB | 0.0 dB | Output level of the convolution node. IRs are normalised to unit energy, so 0 dB keeps a noise-like input at about the same loudness. |
| **Conv Pre-Delay** | 0.00 ms to 500 ms | 0.00 ms | Delay before the convolution node (and its hybrid tail). |
| **IR Start** | 0.00 ms to 500 ms | 0.00 ms | Skips the beginning of the IR (after its onset). Rebuilds the IR. |
| **IR Length** | 1 % to 100 % | 100 % | Keeps this share of the IR, with a short fade at the cut. Rebuilds the IR. |
| **IR Reverse** | off, on | off | Plays the impulse response backwards (reverse-reverb swell). Rebuilds the IR. |
| **Conv Low Cut** | 20.0 Hz to 1.00 kHz | 20.0 Hz | High-pass on the convolution node output (an output filter, not a decay control). |
| **Conv High Cut** | 1.00 kHz to 20.0 kHz | 20.0 kHz | Low-pass on the convolution node output (an output filter, not a decay control). |
| **Conv Width** | 0 % to 200 % | 100 % | Mid/Side width of the convolution node output (0 % mono, 200 % extra wide). |
| **Hybrid Split** | 40.0 ms to 500 ms | 80.0 ms | Hybrid mode: time where the IR hands over to the algorithmic tail (it closes as fast as the tail builds up). Rebuilds the IR. |
| **Hybrid Decay** | 0.25x to 4.00x | 1.00x | Hybrid mode: multiplies the tail decay measured from the IR (T30 in ten octave bands). Real time. |
| **Hybrid Tail Level** | -24.0 dB to 12.0 dB | 0.0 dB | Hybrid mode: trim of the tail level matched to the IR's late energy. Real time. |
| **IR Source B** | User IR File, Velvet Room, Velvet Hall, Velvet Cathedral, Velvet Plate, Dark Velvet Chamber, Gated Room, Gated Hall, Reverse Swell, Reverse Long, Nonlinear Burst, Bloom Space, Sparse Grain, Spring Tank, Physical Plate, Room Designer | Velvet Plate | Second impulse response of the morph. |
| **IR Morph** | 0 % to 100 % | 0 % | Moves between the two IRs: levels and decay times in between (not a crossfade of two spaces). Rebuilds the IR. |
| **Spring Decay** | 0.30 s to 6.00 s | 2.20 s | Spring Tank: decay time of the springs. Rebuilds the IR. |
| **Spring Echo Time** | 15.0 ms to 90.0 ms | 42.0 ms | Spring Tank: time between two echoes at low frequencies (length of the wire). Rebuilds the IR. |
| **Spring Transition** | 1.50 kHz to 6.00 kHz | 4.20 kHz | Spring Tank: transition frequency, the highest the springs carry (stiffer wire: brighter). Rebuilds the IR. |
| **Springs** | 1 to 3 | 3 | Spring Tank: springs side by side, each slightly different. Rebuilds the IR. |
| **Spring Wash** | 0 % to 100 % | 50 % | Spring Tank: irregularity of the wire. Low: distinct chirps. High: they smear into a wash. Rebuilds the IR. |
| **Plate Size** | 0 % to 100 % | 50 % | Physical Plate: size of the steel plate (1.0 x 0.5 m .. 2.4 x 1.2 m); bigger plates have denser, lower modes. Rebuilds the IR. |
| **Plate Decay** | 0.50 s to 10.0 s | 3.50 s | Physical Plate: decay time at low frequencies (the damping pad). Rebuilds the IR. |
| **Plate Damping** | 1.00 kHz to 12.0 kHz | 4.00 kHz | Physical Plate: above this frequency the decay shortens (the pad damps the highs). Rebuilds the IR. |
| **Plate Pickups** | 0 % to 100 % | 70 % | Physical Plate: spacing of the two pickups (stereo width). Rebuilds the IR. |
| **Room Width** | 2.0 m to 50 m | 12 m | Room Designer: width of the room. Rebuilds the IR. |
| **Room Length** | 2.0 m to 80 m | 20 m | Room Designer: length of the room. Rebuilds the IR. |
| **Room Height** | 2.0 m to 30 m | 8.0 m | Room Designer: height of the room. Rebuilds the IR. |
| **Walls** | Concrete, Brick, Plaster, Wood Panels, Glass, Carpet, Heavy Curtains, Acoustic Tiles, Audience, Marble | Plaster | Room Designer: material of the walls (absorption per octave from published tables). |
| **Floor** | Concrete, Brick, Plaster, Wood Panels, Glass, Carpet, Heavy Curtains, Acoustic Tiles, Audience, Marble | Wood Panels | Room Designer: material of the floor. |
| **Ceiling** | Concrete, Brick, Plaster, Wood Panels, Glass, Carpet, Heavy Curtains, Acoustic Tiles, Audience, Marble | Plaster | Room Designer: material of the ceiling. |
| **Room Distance** | 0 % to 100 % | 40 % | Room Designer: distance of the source from the listener. The gap before the first reflection follows (the dry signal is the direct sound). |

## EQ: DECAY page

| Control | Range | Default | What it does |
|---|---|---|---|
| **Decay 31 Hz** | 0.25x to 4.00x | 1.00x | 31 Hz: decay time multiplier of this octave band inside the late network (x1 = the decay set above). Changes how long the band rings, not its level. |
| **Decay 63 Hz** | 0.25x to 4.00x | 1.00x | 63 Hz: decay time multiplier of this octave band inside the late network (x1 = the decay set above). Changes how long the band rings, not its level. |
| **Decay 125 Hz** | 0.25x to 4.00x | 1.00x | 125 Hz: decay time multiplier of this octave band inside the late network (x1 = the decay set above). Changes how long the band rings, not its level. |
| **Decay 250 Hz** | 0.25x to 4.00x | 1.00x | 250 Hz: decay time multiplier of this octave band inside the late network (x1 = the decay set above). Changes how long the band rings, not its level. |
| **Decay 500 Hz** | 0.25x to 4.00x | 1.00x | 500 Hz: decay time multiplier of this octave band inside the late network (x1 = the decay set above). Changes how long the band rings, not its level. |
| **Decay 1 kHz** | 0.25x to 4.00x | 1.00x | 1 kHz: decay time multiplier of this octave band inside the late network (x1 = the decay set above). Changes how long the band rings, not its level. |
| **Decay 2 kHz** | 0.25x to 4.00x | 1.00x | 2 kHz: decay time multiplier of this octave band inside the late network (x1 = the decay set above). Changes how long the band rings, not its level. |
| **Decay 4 kHz** | 0.25x to 4.00x | 1.00x | 4 kHz: decay time multiplier of this octave band inside the late network (x1 = the decay set above). Changes how long the band rings, not its level. |
| **Decay 8 kHz** | 0.25x to 4.00x | 1.00x | 8 kHz: decay time multiplier of this octave band inside the late network (x1 = the decay set above). Changes how long the band rings, not its level. |
| **Decay 16 kHz** | 0.25x to 4.00x | 1.00x | 16 kHz: decay time multiplier of this octave band inside the late network (x1 = the decay set above). Changes how long the band rings, not its level. |
| **Decay Band 1 On** | off, on | off | Parametric decay band: Band 1 On. Changes the decay time around one frequency (inside the late network, not an output EQ). |
| **Decay Band 1 Freq** | 20.0 Hz to 16.0 kHz | 400 Hz | Parametric decay band: Band 1 Freq. Changes the decay time around one frequency (inside the late network, not an output EQ). |
| **Decay Band 1 Q** | 0.20 to 12.00 | 1.00 | Parametric decay band: Band 1 Q. Changes the decay time around one frequency (inside the late network, not an output EQ). |
| **Decay Band 1** | 0.10x to 4.00x | 1.00x | Parametric decay band: Band 1. Changes the decay time around one frequency (inside the late network, not an output EQ). |
| **Decay Band 2 On** | off, on | off | Parametric decay band: Band 2 On. Changes the decay time around one frequency (inside the late network, not an output EQ). |
| **Decay Band 2 Freq** | 20.0 Hz to 16.0 kHz | 3.00 kHz | Parametric decay band: Band 2 Freq. Changes the decay time around one frequency (inside the late network, not an output EQ). |
| **Decay Band 2 Q** | 0.20 to 12.00 | 1.00 | Parametric decay band: Band 2 Q. Changes the decay time around one frequency (inside the late network, not an output EQ). |
| **Decay Band 2** | 0.10x to 4.00x | 1.00x | Parametric decay band: Band 2. Changes the decay time around one frequency (inside the late network, not an output EQ). |
| **Decay Band Unit** | Multiplier, Decay Rate | Multiplier | Parametric decay band: Band Unit. Changes the decay time around one frequency (inside the late network, not an output EQ). |
| **Decay Band 1 Rate** | -60 dB/s to +240 dB/s | -0.0 dB/s | Parametric decay band: Band 1 Rate. Changes the decay time around one frequency (inside the late network, not an output EQ). |
| **Decay Band 2 Rate** | -60 dB/s to +240 dB/s | -0.0 dB/s | Parametric decay band: Band 2 Rate. Changes the decay time around one frequency (inside the late network, not an output EQ). |

## SMART

| Control | Range | Default | What it does |
|---|---|---|---|
| **Duck Range** | 0.0 dB to 24.0 dB | 0.0 dB | Reverb ducking: largest gain reduction of the ducked signal while the key is above the threshold (0 = off). Broadband; the dry signal is never touched. |
| **Duck Threshold** | -inf dB to 0.0 dB | -24.0 dB | Key level above which the reverb starts to duck (the reduction grows over the next 12 dB, soft knee). |
| **Duck Attack** | 0.10 ms to 100 ms | 5.00 ms | Time the ducking takes to reach its reduction once the key rises. |
| **Duck Hold** | 0.00 ms to 500 ms | 50.0 ms | Time the reduction is held after the key falls, before the release starts. |
| **Duck Release** | 20.0 ms to 2000 ms | 300 ms | Time the reverb takes to come back after the hold. |
| **Duck Source** | Input, Sidechain | Input | Key of the ducking: the plug-in input, or the sidechain input (if no sidechain is connected the input is used and the Smart panel says so). |
| **Duck Target** | Wet, Reverb, Late | Late | What ducks: the whole wet bus, the reverb nodes only (early, late, convolution), or the late field only (early reflections keep the sense of space). |
| **Transient Guard** | 0.0 dB to 24.0 dB | 0.0 dB | Transient guard: largest reduction of the feed into the early, late and convolution nodes on attacks, so drums and plosives do not flood the reverb (0 = off). Zero latency. |
| **Guard Sensitivity** | 0 % to 100 % | 50 % | How sharp a jump in level must be to count as an attack (higher = reacts to smaller jumps). |
| **Guard Recovery** | 10.0 ms to 500 ms | 80.0 ms | Time the guard takes to return to the full feed after an attack. |
| **Clarity De-Ess** | 0.0 dB to 18.0 dB | 0.0 dB | Vocal clarity: largest reduction of sibilant energy fed into the reverb, keyed by the feed itself (0 = off). The dry sound is not affected. |
| **De-Ess Frequency** | 3.00 kHz to 12.0 kHz | 6.00 kHz | Lower edge of the sibilance band watched by the clarity de-esser. |
| **Clarity Low-Mid** | 0.0 dB to 12.0 dB | 0.0 dB | Vocal clarity: largest cut of the low-mid band of the wet signal while it builds up beyond a pink-noise balance (0 = off). |
| **Low-Mid Frequency** | 120 Hz to 800 Hz | 300 Hz | Centre of the low-mid band watched by the clarity tamer. |
| **Adaptive Damping** | 0.0 dB to 18.0 dB | 0.0 dB | Adaptive damping: largest dynamic cut of one band of the wet signal while it rings above a pink-noise balance (0 = off). |
| **Damping Frequency** | 100 Hz to 12.0 kHz | 2.50 kHz | Centre of the band watched and cut by the adaptive damping. |
| **Damping Q** | 0.30 to 8.00 | 1.00 | Width of the adaptive damping band. |
| **Damping Sensitivity** | 0 % to 100 % | 50 % | How far above balance the band must be before the damping acts (higher = acts sooner). |
| **Damping Attack** | 1.00 ms to 200 ms | 20.0 ms | Time the adaptive damping takes to cut. |
| **Damping Release** | 20.0 ms to 2000 ms | 300 ms | Time the adaptive damping takes to let go. |
| **Damping Mode** | Wet EQ, Decay | Wet EQ | Wet EQ: a dynamic cut of the band on the wet (outside the tail). Decay: the same detection shortens the decay of that band inside the late network (Adaptive Decay), so the ringing stops sooner instead of only sounding quieter. It can only shorten, slowly (150 ms), and never makes the tail unstable. |

## MOD (and EQ: MODULATION page)

| Control | Range | Default | What it does |
|---|---|---|---|
| **Mod Crossover** | 50.0 Hz to 2.00 kHz | 300 Hz | Modulation EQ: crossover below which the chorus and flanger modulation is scaled by Low Depth. |
| **Mod Low Depth** | 0 % to 100 % | 100 % | Modulation EQ: chorus and flanger amount below the crossover, relative to above it (100 % = full band, 0 % = steady low end). |
| **LFO 1 Shape** | Sine, Triangle, Saw Up, Saw Down, Square, Smooth Random, Sample & Hold | Sine | Shape of LFO 1. Smooth Random glides to a new random value every cycle; Sample & Hold jumps. |
| **LFO 1 Rate** | 0.01 Hz to 20.0 Hz | 0.50 Hz | Speed of LFO 1 (when not synchronised). |
| **LFO 1 Sync** | off, on | off | LFO 1 follows the tempo; while the host plays it is locked to the beat. |
| **LFO 1 Note** | note values, 1/64 to 2/1 | 1/2 | Length of one cycle of LFO 1 when synchronised. |
| **LFO 2 Shape** | Sine, Triangle, Saw Up, Saw Down, Square, Smooth Random, Sample & Hold | Sine | Shape of LFO 2. Smooth Random glides to a new random value every cycle; Sample & Hold jumps. |
| **LFO 2 Rate** | 0.01 Hz to 20.0 Hz | 0.13 Hz | Speed of LFO 2 (when not synchronised). |
| **LFO 2 Sync** | off, on | off | LFO 2 follows the tempo; while the host plays it is locked to the beat. |
| **LFO 2 Note** | note values, 1/64 to 2/1 | 1/1 | Length of one cycle of LFO 2 when synchronised. |
| **Envelope Attack** | 1.00 ms to 500 ms | 10.0 ms | How fast the input envelope rises (it maps -60..0 dBFS of the input to 0..1). |
| **Envelope Release** | 10.0 ms to 5000 ms | 300 ms | How fast the input envelope falls. |
| **Mod 1 Source** | Off, LFO 1, LFO 2, Envelope | Off | Source of slot 1: an LFO (swings both ways) or the input envelope (0 at -60 dBFS, 1 at 0 dBFS). |
| **Mod 1 Target** | any continuous control | none | Control that slot 1 moves. |
| **Mod 1 Amount** | -100 % to 100 % | 0 % | How far slot 1 moves its target along its range (100 % = the whole range). |
| **Mod 2 Source** | Off, LFO 1, LFO 2, Envelope | Off | Source of slot 2: an LFO (swings both ways) or the input envelope (0 at -60 dBFS, 1 at 0 dBFS). |
| **Mod 2 Target** | any continuous control | none | Control that slot 2 moves. |
| **Mod 2 Amount** | -100 % to 100 % | 0 % | How far slot 2 moves its target along its range (100 % = the whole range). |
| **Mod 3 Source** | Off, LFO 1, LFO 2, Envelope | Off | Source of slot 3: an LFO (swings both ways) or the input envelope (0 at -60 dBFS, 1 at 0 dBFS). |
| **Mod 3 Target** | any continuous control | none | Control that slot 3 moves. |
| **Mod 3 Amount** | -100 % to 100 % | 0 % | How far slot 3 moves its target along its range (100 % = the whole range). |
| **Mod 4 Source** | Off, LFO 1, LFO 2, Envelope | Off | Source of slot 4: an LFO (swings both ways) or the input envelope (0 at -60 dBFS, 1 at 0 dBFS). |
| **Mod 4 Target** | any continuous control | none | Control that slot 4 moves. |
| **Mod 4 Amount** | -100 % to 100 % | 0 % | How far slot 4 moves its target along its range (100 % = the whole range). |
| **Mod 5 Source** | Off, LFO 1, LFO 2, Envelope | Off | Source of slot 5: an LFO (swings both ways) or the input envelope (0 at -60 dBFS, 1 at 0 dBFS). |
| **Mod 5 Target** | any continuous control | none | Control that slot 5 moves. |
| **Mod 5 Amount** | -100 % to 100 % | 0 % | How far slot 5 moves its target along its range (100 % = the whole range). |
| **Mod 6 Source** | Off, LFO 1, LFO 2, Envelope | Off | Source of slot 6: an LFO (swings both ways) or the input envelope (0 at -60 dBFS, 1 at 0 dBFS). |
| **Mod 6 Target** | any continuous control | none | Control that slot 6 moves. |
| **Mod 6 Amount** | -100 % to 100 % | 0 % | How far slot 6 moves its target along its range (100 % = the whole range). |

## OUTPUT and the levels beside the display

| Control | Range | Default | What it does |
|---|---|---|---|
| **Input** | -24.0 dB to 24.0 dB | 0.0 dB | Gain in front of everything, dry signal included. |
| **Dry** | -inf dB to 6.0 dB | 0.0 dB | Level of the unprocessed signal. Fully down when the plug-in sits on a send. |
| **Wet** | -inf dB to 6.0 dB | -6.0 dB | Level of everything the effects send to the output. |
| **Output** | -24.0 dB to 24.0 dB | 0.0 dB | Gain after dry and wet have been mixed. |
| **Width** | 0 % to 200 % | 100 % | Mid/Side width of the wet signal (0 % mono, 200 % extra wide). |
| **Wet Low Cut** | 20.0 Hz to 1.00 kHz | 20.0 Hz | Takes the lows out of the whole wet signal (an ordinary filter, not a decay control). |
| **Wet High Cut** | 1.00 kHz to 20.0 kHz | 20.0 kHz | Takes the highs out of the whole wet signal (an ordinary filter, not a decay control). |
| **Output Protection** | off, on | on | Output protection above +6 dBFS (clipping prevention). Idle in normal use. |
| **Bypass** | off, on | off | Passes the input through unchanged (20 ms crossfade). |
| **A/B Morph** | 0 % to 100 % | 0 % | Moves continuously from the slot you are editing (0 %) to the other A/B slot (100 %): every continuous control glides along its own range; choices, switches and the impulse response change half way. Automatable; MIDI can drive it. |
| **MIDI Freeze** | Off, Hold (any note), Toggle (any note) | Off | MIDI notes freeze the tail. Hold: frozen while any note is down. Toggle: each note switches the freeze. The FREEZE button is unaffected (either one freezes). |
| **MIDI Morph CC** | Off, CC1 Mod Wheel, CC2 Breath, CC4 Foot, CC11 Expression, CC64 Sustain | Off | A MIDI controller that drives the A/B Morph (0..127 -> 0..100 %), e.g. the mod wheel, until the MORPH control itself moves. |
| **Wet Bass Mono** | off, on | off | Folds the wet signal to mono below the frequency on the right (24 dB/oct, phase-coherent split): a solid low end on vinyl, club systems and mono playback. The dry signal is untouched. |
| **Bass Mono Below** | 40.0 Hz to 400 Hz | 120 Hz | Below this frequency the wet signal is mono. |
| **Centre Wet** | -inf dB to 6.0 dB | -6.0 dB | Surround and immersive layouts: wet level of the centre speaker (the dry is never touched). |
| **Surround Wet** | -inf dB to 6.0 dB | 0.0 dB | Surround and immersive layouts: wet level of the surround speakers, each with its own decorrelated tail. |
| **Height Wet** | -inf dB to 6.0 dB | -3.0 dB | Immersive layouts (7.1.2, 7.1.4, 9.1.6...): wet level of the height speakers, each decorrelated. |

## ROUTING

| Control | Range | Default | What it does |
|---|---|---|---|
| **Cycle Guard** | off, on | on | Protects feedback cycles between nodes when stability cannot be guaranteed. Idle below +12 dBFS. |
| **Early On** | off, on | on | Switches the early reflections on or off (20 ms fade). An effect that is off costs no CPU. |
| **Tail On** | off, on | on | Switches the tail on or off (20 ms fade). An effect that is off costs no CPU. |
| **Delay On** | off, on | off | Switches the delay on or off (20 ms fade). An effect that is off costs no CPU. |
| **Ping-Pong On** | off, on | off | Switches the ping-pong on or off (20 ms fade). An effect that is off costs no CPU. |
| **Chorus On** | off, on | off | Switches the chorus on or off (20 ms fade). An effect that is off costs no CPU. |
| **Flanger On** | off, on | off | Switches the flanger on or off (20 ms fade). An effect that is off costs no CPU. |
| **Diffuser On** | off, on | off | Switches the diffuser on or off (20 ms fade). An effect that is off costs no CPU. |
| **Convolution On** | off, on | off | Switches the convolution node on or off (20 ms fade). |

**Sends.** 72 controls *Send ... > ...*, 0 to 100 %: from the input or any effect to any other effect or to the output.

## EQ: parametric pages

INPUT, EARLY, LATE, DELAY (delay and ping-pong) and OUTPUT have eight bands each, FEEDBACK three. Every page has an **EQ ON** switch, every band:

| Control | Range | Default |
|---|---|---|
| **On** | off, on | off |
| **Type** | Bell, Low Shelf, High Shelf, Low Cut 12, Low Cut 24, High Cut 12, High Cut 24, Notch, Band Pass, Tilt | Low Cut 12 |
| **Freq** | 10.0 Hz to 20.0 kHz | 40.0 Hz |
| **Gain** | -24.0 dB to 24.0 dB | 0.0 dB |
| **Q** | 0.10 to 18.00 | 0.71 |
| **Stereo** | Stereo, Mid, Side, Left, Right | Stereo |

The default frequency differs from band to band.

## EQ: GRAPHIC IN and GRAPHIC OUT

**Bands** off, 10, 15 or 31; **Range** +-6, +-12 or +-18 dB; **Stereo** as above; one slider per band, from minus to plus the range. **FLAT** sets them all to 0 dB.
