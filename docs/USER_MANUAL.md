# ZYGOTE REVERB — User Manual

Version 0.6.0

ZYGOTE REVERB is a reverb, delay, ping-pong, chorus, flanger, diffuser and convolution processor built as **one** system: eight effects ("nodes") and the connections between them. You can use it as a plain vocal plate in ten seconds, or build a space where the reverb feeds a reversed delay that feeds the reverb again.

This manual explains every panel. The complete list of controls with ranges, defaults and help texts is in [CONTROL_REFERENCE.md](CONTROL_REFERENCE.md).

**Contents**

1. [Installation](#1-installation)
2. [Five-minute start](#2-five-minute-start)
3. [The window](#3-the-window)
4. [How the sound flows](#4-how-the-sound-flows)
5. [REVERB — the tail](#5-reverb--the-tail)
6. [SHAPE — slopes, shimmer, gate, vintage converters](#6-shape--slopes-shimmer-gate-vintage-converters)
7. [EARLY — the early reflections](#7-early--the-early-reflections)
8. [DELAY and PING-PONG](#8-delay-and-ping-pong)
9. [CHORUS, FLANGER, DIFFUSER](#9-chorus-flanger-diffuser)
10. [CONVOLUTION — impulse responses, springs, plates, rooms](#10-convolution--impulse-responses-springs-plates-rooms)
11. [EQ — tone and decay](#11-eq--tone-and-decay)
12. [SMART — ducking, clarity, adaptive damping](#12-smart--ducking-clarity-adaptive-damping)
13. [MOD — the modulation matrix](#13-mod--the-modulation-matrix)
14. [ROUTING — connecting the effects](#14-routing--connecting-the-effects)
15. [OUTPUT, MIDI and surround](#15-output-midi-and-surround)
16. [The displays](#16-the-displays)
17. [Presets](#17-presets)
18. [Undo, A/B and Morph](#18-undo-ab-and-morph)
19. [The assistant](#19-the-assistant)
20. [Recipes](#20-recipes)
21. [Latency, CPU and silence](#21-latency-cpu-and-silence)
22. [Sessions from earlier versions](#22-sessions-from-earlier-versions)
23. [Files and folders](#23-files-and-folders)
24. [Troubleshooting](#24-troubleshooting)
25. [Known limits](#25-known-limits)

---

## 1. Installation

Windows 10 or 11, 64 bit. Download the format your host uses from the [releases page](https://github.com/ZygoteCode/ZYGOTE-REVERB/releases) and copy it to its folder (administrator rights are needed), then rescan plug-ins in the host.

| Format | Copy | To |
|---|---|---|
| VST3 | the folder `ZYGOTE REVERB.vst3` | `C:\Program Files\Common Files\VST3\` |
| CLAP | the file `ZYGOTE REVERB.clap` | `C:\Program Files\Common Files\CLAP\` |
| LV2 | the folder `ZYGOTE REVERB.lv2` | `C:\Program Files\Common Files\LV2\` |
| Standalone | `ZYGOTE REVERB.exe` | anywhere |

The plug-in appears as **ZYGOTE REVERB** by ZygoteCode. All formats contain the same code and share presets and folders. The binaries are not code-signed, so Windows may ask for confirmation the first time.

## 2. Five-minute start

**On a send (the usual way).** Put the plug-in on an effect bus, turn **Dry** fully down, leave **Wet** where it is, and set the amount with the sends of your tracks.

**As an insert.** Leave Dry at 0 dB and bring Wet up until you hear the space.

1. Press **FIND** and type what you need, for example `vocal plate`. Click presets while the music plays: they switch without silence.
2. Turn on **LOCK** first if you want to keep your own Dry and Wet levels while you browse.
3. Four controls change a reverb the most, all in the REVERB panel: **Size** (how big), **Decay** (how long), **Pre-Delay** (how far behind the source) and **High Decay** (how fast the highs die).
4. If the reverb covers the source, open **SMART** and raise **Range** under *Reverb ducking*; or press **ASSIST** and let the plug-in listen for eight seconds.
5. **UNDO** (Ctrl+Z) takes back whatever you change, and **A / B** compares two complete settings.

**Working with the controls**

- Drag up, down or sideways. Hold **Shift** for fine steps. Double-click returns to the default. Click the number to type a value.
- **Right-click** any control, buttons and lists included: reset it, modulate it with an LFO or the input envelope (where that makes sense), or open the host's own menu for that parameter (automation, MIDI learn, whatever your host offers).
- Rest the mouse on a control for its explanation.
- On its own panel an effect's name is left out of the labels: the host's *Delay Feedback* is **FEEDBACK** in the DELAY panel.
- Drop a WAV, AIFF or FLAC file anywhere on the window to load it as an impulse response.
- Drag the bottom-right corner to resize the window from 70 % to 200 %. The size is kept with the session.

## 3. The window

![The window](images/manual/window.png)

- **Top line:** preset name (click it to browse by category), star for favourites, previous / next, **FIND**, **LOCK**, **SAVE**, the **...** menu (rename, duplicate, delete, preset folder, this manual, notes about the preset) and **BYPASS**.
- **Second line:** the six algorithms, **UNDO / REDO**, **A / B** and copy, **ASSIST**, **MORPH**, **Density** and **FREEZE**.
- **Middle:** meters for input, wet signal and output; one of five displays (DECAY, EARLY, GRAPH, EQ, SPECTRUM); the levels **Dry**, **Wet**, **Width** and **Output**; output protection, two correlation meters and a status line.
- **Bottom:** fourteen panels, from REVERB to OUTPUT.

The status line shows the latency (always 0 samples), the tempo, "resting" when the plug-in uses no CPU because everything is silent, and what the two safety devices are doing.

## 4. How the sound flows

```
                 ┌───────────────── nodes ─────────────────┐
 input ──sends──▶│ EARLY  TAIL  DELAY  PING-PONG  CHORUS   │──sends──▶ wet ──▶ wet tools ──▶ output
                 │ FLANGER  DIFFUSER  CONV                 │                                   ▲
                 └───────▲───────────sends────────▼────────┘                                   │
                         └────────────────────────┘                                     dry ───┘
```

- Every node has an input and an output. A **send** (0–100 %) connects the input or any node to any node or to the wet output: 72 sends in all.
- A node that is switched off, or that nothing feeds, costs no CPU and makes no sound.
- The default is a classic reverb: input → EARLY and TAIL → output, with a little EARLY into TAIL.
- The wet tools act on the sum of the nodes: output EQ, ducking, gate, cuts, width, bass mono.
- The dry signal is never processed: only its level changes.

Loops are allowed, for example TAIL → DELAY → TAIL. The plug-in checks every loop and tells you whether it is guaranteed to die away (section 14).

## 5. REVERB — the tail

![The REVERB panel](images/manual/reverb.png)

**Algorithm** (second line of the window) chooses the kind of space:

| | |
|---|---|
| **Room** | small to large rooms, dense early reflections |
| **Chamber** | hard-walled echo chamber, strong early sound, smooth decay |
| **Hall** | concert-hall proportions, later reflections, long smooth tail |
| **Cathedral** | very large volumes, sparse early field, very long tails |
| **Plate** | no room reflections, instantly dense |
| **Ambience** | very small spaces; the early reflections do the work |

**Size** scales the room. **Decay** is the time the middle of the spectrum takes to fall by 60 dB. **Low Decay** and **High Decay** are multiples of it below and above the two **Crossover** frequencies: this is real decay, not an EQ, so the tail gets darker *while it rings*. For finer control see the decay EQ in section 11.

**Pre-Delay** separates the source from its reverb, 0–500 ms; with **Pre-Delay Sync** it takes a note value of the host tempo.

**Diffusion** blurs the tail: low, its first echoes stand apart; high, it is dense at once. **Density** sets the number of delay lines. *Standard* is more even than noise at any decay time; *High* doubles the resonances, which is worth it for very long, exposed tails; *Eco* saves CPU. (The classic engines add lines by themselves when a long decay needs them.)

**Three kinds of movement**

- **Modulation** with **Mod Rate** moves the delay lines slowly. Warm and lively, at the price of a slight detuning on long held notes.
- **Motion** turns the mixing inside the network instead of changing any delay: the tail keeps moving, nothing changes pitch. Use it on piano, strings and anything that must stay in tune.
- **Freeze Modulation** stops the modulation while the tail is frozen.

**Tone Correction** makes the tail's energy equal over frequency. Normally a band that rings longer also sounds louder; with this on, a long bass decay stays long without becoming boomy.

**FREEZE** holds the tail. **Freeze Mode** decides how:

| | |
|---|---|
| **Freeze** | holds the tail and mutes new input |
| **Infinite** | holds the tail and keeps adding what you play |
| **Near-Infinite** | a 90-second decay with the input on |
| **Kill Input** | mutes the input and lets the tail die away |

**Sound Engine** is for old sessions: see section 22.

## 6. SHAPE — slopes, shimmer, gate, vintage converters

![The SHAPE panel](images/manual/shape.png)

**Draw the decay.** Drag across the plot from left to right and draw how the energy should fall. The drawing is fitted with one, two or three decay rates and the curve you then see is what the reverb really does. A decay can bend only one way: fast first, slow later, as in rooms that are coupled. The two extra slopes also have their own time and level controls.

**Shimmer** transposes a share of the tail at every pass, from −24 to +24 semitones: +12 is the classic octave shimmer, +7 stacks fifths, −12 sinks. **Tone** darkens the transposed part. It never adds energy, so it cannot run away.

**Gate** gives the gated reverb of 1980s drums. The wet signal stays open while the key is above **Threshold** and for **Hold** after that, then closes in **Release**. The **Key** is the input (each hit opens it) or the wet signal itself. The plot shows where the gate closes.

**Vintage Digital** puts the converters of an early digital reverb around the reflections and the tail:

- **Clock** — the sample rate of the converters, 4–40 kHz. The bandwidth is a little under half of it.
- **Bits** — 6 to 16. The converters change their range with the level, as the originals did, so the grain follows the tail instead of becoming a constant hiss.
- **Aliasing** — how much their filters let through beyond half the clock, which folds back as metallic partials.

The rest of the sound is untouched. The short delay of the converters (1.3 ms at 24 kHz, 18 ms at 4 kHz) is taken off the pre-delay as far as there is any. This is a model of the *technique*, not of a particular unit.

## 7. EARLY — the early reflections

![The EARLY panel](images/manual/early.png)

The first reflections tell the ear how large a room is and where the source stands. They are computed from a rectangular room with a source and two microphones.

- **Early Level**, **Room Shape** (proportions), **Distance** (how far the source stands), **Early Width** (spacing of the microphones), **Early Damping** (how much treble the walls take).
- **Mic Pattern** and **Mic Angle** — omni, wide cardioid, cardioid, supercardioid, hypercardioid or figure-8, turned 0–90° outwards. 45° is an XY pair, 55° the ORTF angle. Directional patterns favour the reflections from the front and make the image more precise; the level stays the same.
- **Wall Diffusion** — how much of each reflection the walls scatter. At 100 %, the default since 0.6, every reflection is a short, soft burst and the room has no slap; at 0 % the walls are mirrors and every echo is distinct.

## 8. DELAY and PING-PONG

![The DELAY panel](images/manual/delay.png)

**Delay.** Left and right times in milliseconds or in note values (**Delay Sync**), or **Mono**, or **Multi-Tap** with four extra taps at ¼, ½, ¾ and 1½ of the delay time.

- **Feedback** goes to 98 % and always dies away. **Cross Feedback** sends repeats to the other side.
- In the loop: low cut, high cut, **Drive** (saturation), **Diffusion** (repeats melt together), **Wow** and **Flutter**, and a three-band **feedback EQ** in the EQ panel.
- **Repeat Pitch** transposes every repeat, and again at every pass: +12 climbs an octave per repeat, −5 falls by fourths, ±1 drifts. 0 is off. Repeats stay in time for delay times above 30 ms; with **Reverse** they come 30 ms late.
- **Reverse** plays each repeat backwards.
- **Time Change** decides what a new delay time does: *Crossfade* (clean), *Glide* (bends the pitch), *Tape* (a machine changing speed, one octave at most), *Jump* (immediate), *Hold* (waits until the control rests and a repeat ends).
- **Delay Ducking** lowers the repeats while the source plays. **Delay Freeze** loops what is in the delay.
- **Delay Interpolation:** *Hermite* is the usual choice; *Lagrange* keeps more treble in repeats whose time moves or falls between samples.

**Ping-pong** has 2–4 stages, starts left, right or in stereo, and can be made uneven with **Asymmetry**. **Mono Compat** keeps the levels of the repeats when the mix is summed to mono.

## 9. CHORUS, FLANGER, DIFFUSER

**Chorus** — 1 to 8 voices with their own delay, spread and movement. **Randomness** makes the movement less regular; it is seeded, so a bounce sounds the same every time.

**Flanger** — *Classic* or *Through-Zero*, where the moving copy crosses the still one and the sound cancels completely for a moment. Feedback and mix can be negative.

**Diffuser** — a chain of all-pass filters that smears whatever you send through it without changing its tone.

Chorus and flanger can leave the low end alone: see *Modulation EQ* in section 11.

## 10. CONVOLUTION — impulse responses, springs, plates, rooms

![The CONVOLUTION panel](images/manual/convolution.png)

Convolution plays your sound through the recorded (or computed) response of a space. It has no latency.

**Where the response comes from**

- **LOAD...**, or dropping a file on the window — a WAV, AIFF or FLAC file with 1, 2 or 4 channels, up to 10 s. Loading connects the node if it had no connections. For 4-channel files check **4-Channel Order**.
- **BROWSE** — the built-in responses and your IR folder with search, tags and sorting; a click loads at once.
- **CAPTURE** — turns the current reverb (everything except this node) into a 4-channel response file and loads it.
- **IR Source** — twelve synthetic responses made by the plug-in, and three computed from physics:

| | |
|---|---|
| **Spring Tank** | one to three helical wires: decay, echo time, transition frequency, wash |
| **Physical Plate** | a steel plate 1–2.4 m long, computed mode by mode (up to 18 kHz): size, decay, damping, pickups |
| **Room Designer** | a room from its width, length and height and the materials of walls, floor and ceiling |

The Room Designer follows room acoustics: the decay of each octave from the absorption of ten materials and of the air, mirror reflections from the geometry, and a diffuse field with the level, density and stereo width the room would have. **Distance** moves the source away from you, and the gap before the first reflection follows: the dry signal is the direct sound. How loud the room is remains your choice (**Wet**, **Conv Level**).

These are models of physics, not of a particular product or place.

**Shaping:** **IR Start** and **IR Length** trim, **Reverse** plays backwards, **Conv Pre-Delay**, **Low Cut**, **High Cut** and **Width** act on the output. **Morph** moves between two sources: levels and decay times in between, one space instead of two on top of each other. What a response is built from (IR Start, IR Length, Reverse, Morph and the controls of spring, plate and room) takes effect a moment after you stop moving it; the others act at once.

**Hybrid** uses the response only up to **Hybrid Split** and continues with an algorithmic tail matched to it in ten octaves. The decay is then a live control (**Hybrid Decay**), and long responses cost far less CPU.

**MATCH REVERB TO IR** sets Decay and the ten octaves of the decay EQ so that the *algorithmic* reverb rings like the loaded response. You can then modulate, freeze or shape a space you only had as a recording.

The display shows the envelope, the measured decay times, the time after which the response is fully mixed, and the correlation of its channels. A noise floor in a recording is recognised and does not lengthen the measured decay.

## 11. EQ — tone and decay

![The EQ panel and display](images/manual/eq.png)

Two different things live here.

**Tone EQs** change level. There are parametric EQs with 8 bands at five places — **INPUT**, **EARLY**, **LATE** (tail), **DELAY** (with the ping-pong) and **OUTPUT** — with bells, shelves, 12 and 24 dB/oct cuts, notch, band pass and tilt, each on stereo, mid, side, left or right. In the EQ display drag a handle for frequency and gain, use the wheel for Q, double-click to add or remove a band. **GRAPHIC IN** and **GRAPHIC OUT** are graphic EQs with 10, 15 or 31 bands and a range of ±6, ±12 or ±18 dB; the curve follows the sliders because the bands are designed together.

**DECAY** changes *how long* each octave rings, not how loud it is: ten sliders from ×0.25 to ×4 and two parametric bands. The parametric bands work as a multiplier or, with **Decay Rate**, in dB per second: a band set to +20 dB/s dies 20 dB per second faster whatever the Decay control says.

**FEEDBACK** shapes the repeats of delay and ping-pong. Boosts are allowed: the feedback is limited so that the loop can never run away.

**MODULATION** keeps the low end of chorus and flanger steady below a crossover.

**TAIL** listens to the reverb itself and lists the frequencies that ring louder or longer than their neighbours. **CUT IN LATE EQ** lowers one, **SHORTEN DECAY** makes it die as fast as its surroundings. *SETTING* repeats the analysis whenever you change something; *AUDIO* analyses the real tail each time the input falls silent.

## 12. SMART — ducking, clarity, adaptive damping

![The SMART panel](images/manual/smart.png)

Every control here is completely transparent at zero, and the panel shows what each one is doing.

- **Ducking** lowers the reverb while the source plays and lets it bloom in the gaps. **Range** is the largest reduction. The **Key** is the input or the sidechain; the **Target** is the whole wet signal, the reverb nodes, or only the tail (the early reflections then keep the sense of space). If no sidechain is connected the plug-in says so and uses the input (CLAP and LV2 hosts do not tell: there it counts as connected once a sound has arrived on it).
- **Transient guard** lets attacks into the reverb more softly, so drums and consonants do not splash. No latency.
- **Vocal clarity:** *De-Ess* keeps sibilants out of the reverb, *Low-Mid* tames the build-up around 300 Hz. The dry voice is not touched.
- **Adaptive Damping** acts on one band only while it rings above balance. As **Wet EQ** it cuts the level of that band; as **Decay** it shortens the band's decay inside the reverb, so the resonance stops sooner instead of just sounding quieter.

## 13. MOD — the modulation matrix

![The MOD panel](images/manual/mod.png)

Two LFOs and the envelope of the input move any continuous control, the sends of the ROUTING panel included. Six slots, each with a source, a target and an amount (100 % = the whole range of the target). Not in the list: what an impulse response is built from (IR start and length, split, IR morph, and the controls of spring, plate and room), because a new response takes a moment to compute.

- The LFOs have seven shapes, free rate or note values. While the host plays, a synchronised LFO is locked to the beat, so a bounce repeats exactly.
- The **input envelope** goes from 0 at −60 dBFS to 1 at full scale.
- The quickest way to a modulation is a **right-click** on the control: *Modulate with > LFO 1*. It uses the first free slot at 25 %; fine-tune it in this panel.
- The control itself does not move: the modulation is added on top.
- An LFO can also drive the **A/B Morph**, and with it a whole setting.

## 14. ROUTING — connecting the effects

![The ROUTING panel](images/manual/routing.png)

**MATRIX** shows all sends as knobs: rows are sources, columns destinations. **GRAPH** shows the same as a drawing:

- drag from one node to another to connect them;
- click a line, then drag up or down or use the wheel to set its level; double-click deletes it; right-click offers levels;
- double-click a node to switch it on or off.

**Routing presets** load a complete graph: serial, parallel, reverb into delay, delay into reverb and others. The settings of the effects stay.

**Loops.** When nodes feed each other, the plug-in computes whether the loop is certain to die away, and by how many dB:

- *stable by small-gain bound* — certain, whatever you play;
- *stability NOT guaranteed* — it may still be fine, but it may also build up. **Cycle Guard** then keeps it below about +12 dBFS. Lower one of the sends in the loop until the display turns green if you want certainty.

## 15. OUTPUT, MIDI and surround

![The OUTPUT panel](images/manual/output.png)

- **Input** gain, **Wet Low Cut**, **Wet High Cut**.
- **Wet Bass Mono** folds the reverb to mono below a frequency: a firm low end for vinyl, clubs and mono playback.
- **PROTECTION** (next to the levels) catches peaks above +6 dBFS. It does nothing in normal use and shows when it acts.

**MIDI.** Route MIDI to the plug-in and set **MIDI Freeze** to *Hold* (the tail is frozen while any note is down) or *Toggle* (each note switches). **MIDI Morph CC** lets the mod wheel, breath, foot, expression or sustain controller drive the A/B Morph, until you move the MORPH control itself.

**Surround and immersive** (VST3; the CLAP and LV2 versions are stereo). On buses from quad to 9.1.6 the dry signal stays in its speakers. Front left and right get the reverb as it is; every other speaker gets its own decorrelated version, so the field surrounds you instead of being copied. **Centre Wet**, **Surround Wet** and **Height Wet** set those speakers. The LFE channel gets no reverb.

## 16. The displays

| | |
|---|---|
| **DECAY** | decay time over frequency, from the filters actually in use, and the response of the wet cuts and EQs |
| **EARLY** | each early reflection in time and level, left up, right down |
| **GRAPH** | the connections and the verdict on loops |
| **EQ** | every EQ with draggable handles; the decay EQ has its own pane |
| **SPECTRUM** | live spectrum of input, wet and output with peak hold |

The two **correlation meters** (wet and output) run from −1 to +1. Around 0 the signal is wide; below 0 the bar turns red: parts of it cancel in mono.

## 17. Presets

335 factory presets in 17 categories, each with a description, the source it is meant for, what to expect and its limits (**...** menu, *About this preset*).

- **FIND** searches name, category, description and tags. Every word must match. Tags narrow the list further.
- **LOCK** keeps your Dry and Wet levels while you load presets. It is saved with the session.
- The **star** adds favourites; they have their own entry in the preset menu.
- **SAVE** writes your own preset to *Documents\ZYGOTE REVERB\Presets\User*. A star (\*) after the name shows unsaved changes.
- Bypass, Cycle Guard, output protection, the A/B Morph and the MIDI settings are not part of a preset.

## 18. Undo, A/B and Morph

- **UNDO** and **REDO** (Ctrl+Z, Ctrl+Y) go back up to 200 steps. A knob movement, a preset, a drawn decay, a loaded impulse response or a routing preset is one step, and so are the notches of the mouse wheel on one control. Steps bring back the preset's name and the impulse-response file too. Automation from the host is not a step, nor is **A > B**.
- **A** and **B** are two complete settings; **A > B** copies the one you hear to the other. Both are saved with the session.
- **MORPH** moves continuously from the slot you hear to the other one. Continuous controls glide; switches, choices and the impulse response change half way. It can be automated, driven by a MIDI controller or by an LFO.

## 19. The assistant

![The assistant](images/manual/assistant.png)

Press **ASSIST**, play the source, press **LISTEN**. After eight seconds the plug-in tells you what it heard (drums, vocal, sustained, plucked, full mix) and proposes a space, decay and pre-delay that fit, transient guard or clarity controls where useful, and small cuts in the reverb where the source is strongest, so that the reverb leaves room for it. **APPLY** is one undo step.

The rules are fixed and the reasons are listed. Nothing is learned and nothing leaves your computer. Take it as a starting point.

## 20. Recipes

**A vocal that stays in front.** Plate, Decay 1.8 s, Pre-Delay synced to 1/32 or 40 ms, Low Decay ×0.8, SMART: ducking Range 6 dB with Target *Late*, De-Ess 6 dB.

**Gated snare.** Room or Plate, Decay 2 s, SHAPE: Gate on, Hold 200 ms, Release 30 ms, Key *Input*. Raise the threshold until only the snare opens it.

**A long tail without mud.** Long Decay, Tone Correction on, DECAY EQ: 125 and 250 Hz at ×0.6. The cut shortens the lows instead of thinning the sound.

**An endless pad.** Freeze Mode *Infinite*, FREEZE on, play chords one after the other. Motion 40 % keeps it alive without detuning.

**An early digital hall.** Hall, Decay 3 s, Vintage Digital on, Clock 24 kHz, Bits 12, Aliasing 25 %. LFO 1 on *Converter Clock* at 5 % for drift.

**A room you can describe.** CONVOLUTION: Room Designer, 6 × 9 × 3.2 m, brick walls, wood floor, acoustic tiles above. Distance decides whether you sit next to the instrument or at the back.

**Climbing echoes.** DELAY 1/4, Feedback 60 %, Repeat Pitch +12, High Cut 6 kHz, sent into a long hall.

**Reverb that breathes with the song.** MOD: LFO 1 synced to 1/1, right-click Tail Level > *Modulate with* > LFO 1, amount −20 %.

**A recorded church you can shape.** Load its response, press MATCH REVERB TO IR, switch the CONV node off and TAIL on in ROUTING. Now Decay, Freeze, Shimmer and Motion work on it.

## 21. Latency, CPU and silence

- The latency is **0 samples** at every setting, convolution included.
- When the input is silent and the tail has died away, the plug-in stops working completely (*resting (0 % CPU)*) and wakes with the first sample. Nothing is cut and nothing is late.
- What costs most: long stereo responses in full convolution (use **Hybrid**), High density, many EQ bands at high sample rates.
- Impulse responses are built in the background. During an offline bounce the plug-in waits for them, so nothing is missing at the start.
- The effects sound the same at every buffer size. The modulation matrix and the Morph move once per buffer.

## 22. Sessions from earlier versions

Every new version may improve the sound of the reverb itself. So that finished songs do not change, sessions and presets load with the **Sound Engine** they were made with: *Classic 0.5*, *Classic 0.4* or *Classic 0.3*, each identical to its version. Switch to *Current* to get the new sound.

What *Current* changes in 0.6: a new network for the tail, dense from its first milliseconds and more even than noise; walls that scatter; a hybrid tail built the same way. The level stays within 1 dB of 0.5, except for decays above 4 s in Room, Plate and Ambience, which are up to 4 dB louder (older sessions can differ by a few dB). The decay times are the same. An old session keeps its own *Wall Diffusion* (0 %) and its EARLY → TAIL send (30 %); the new defaults are 100 % and 15 %.

New functions such as Motion, Tone Correction or the microphone patterns work in *Current*.

The lists of *Sound Engine* (in 0.5 and again in 0.6), *IR Source* and *IR Source B* (in 0.5) have grown. What a session or a preset stores stays valid, but **host automation** written on these three selectors by an earlier version points to other entries now: draw it again.

## 23. Files and folders

Everything is in *Documents\ZYGOTE REVERB*:

| Folder | Content |
|---|---|
| `Presets\User` | your presets, one JSON file each: copy them to share or back up |
| `IRs` | put your impulse responses here (subfolders are fine) and find them with BROWSE |
| `IR Captures` | what CAPTURE has rendered |

A session stores the path of your response file, not the audio in it. Move the file and the plug-in tells you it is missing.

## 24. Troubleshooting

| | |
|---|---|
| **No reverb** | Is Wet up? Is BYPASS or FREEZE on? In ROUTING: is the node on, does something feed it, and does it reach the output? |
| **A new preset sounds dry** | LOCK keeps the old Wet level. |
| **The sidechain does nothing** | Enable the plug-in's sidechain input in the host, set *Key* to *Sidechain* in the SMART panel, raise *Range*. |
| **The tail rings at one pitch** | EQ > TAIL > ANALYSE TAIL, then SHORTEN DECAY. Or add a little Motion. |
| **Long notes sound out of tune** | Lower Modulation, use Motion instead. Vintage Digital with a modulated clock also moves the pitch slightly. |
| **The host says the IR is missing** | The file has moved: load it again. |
| **A click when automation jumps** | Since 0.6 no control clicks: every change takes about 30 ms and starts and ends softly. If you hear one, look at the source, or at the output protection when the level is far too high. The Classic engines keep the gate and the dynamic cuts of their version. |
| **MIDI does nothing** | The host must send MIDI to the plug-in's input; not every host does this for effects. |

Please report problems at [github.com/ZygoteCode/ZYGOTE-REVERB/issues](https://github.com/ZygoteCode/ZYGOTE-REVERB/issues) with the version, the host and the steps.

## 25. Known limits

- Windows only.
- The surround reverb is a stereo engine with decorrelated outputs, not a separate reverb per speaker.
- Impulse responses are limited to 10 s; use *Hybrid* for longer decays.
- The modulation matrix works per audio block, not per sample: it is meant for movement, not for audio-rate effects.
- No formal listening test has been carried out yet; the claims in the documentation are measurements ([VALIDATION.md](VALIDATION.md)).

---

ZYGOTE REVERB is free software under the GNU Affero General Public License v3.0. VST is a registered trademark of Steinberg Media Technologies GmbH.
