"""ZYGOTE REVERB factory preset library — authored table (docs/PRESETS.md).

Every preset is written by hand with a stated goal; this script only serialises the table into
versioned JSON (Resources/Presets/Factory/<category>/<slug>.json). Parameters not listed keep the
plug-in defaults (read from docs/PARAMETERS.md). The C++ test suite loads and renders every file;
Research/Python/validate_presets.py measures them through the real engine.

Names come from the specification's library outline (section 14). Entries that would need
processing the engine does not have yet (granular and spectral transformation) are deliberately left
out instead of being imitated. Convolution presets (v0.2) use only the plug-in's built-in generated
IRs (velvet-noise recipes and the spring tank, docs/CONVOLUTION_ENGINE.md): no recorded or
third-party impulse response is referenced or bundled.

v0.3 adds presets built on the EQ system and the intelligent controls (decay EQ, feedback EQ,
graphic EQ, modulation EQ, ducking with input or sidechain key, transient guard, vocal clarity,
adaptive damping, frozen modulation); every earlier preset is re-serialised with the new parameters at
their neutral defaults (library version 1.1.0).

v0.4 moves the whole library to the new sound engine and adds presets for its new functions (spring
tank, shimmer, reverse delay, delay-time modes, decay slopes, freeze modes, IR morph). The earlier
presets were balanced with the classic engine: level_trims.json holds the measured difference in wet
level (measure_levels.py) and is added here, so they keep their balance (library version 1.2.0).

v0.5 adds presets for the vintage converters, the steel plate and the room designer, the gate, the tail
motion, the room microphones, the tempo pre-delay, decay rates and adaptive decay, the modulation matrix.
Again the earlier presets are trimmed to the level they had with the engine they were balanced with
(Classic 0.3 up to v0.3, Classic 0.4 for those of v0.4; library version 1.3.0).

v0.6 moves the library to the new tail (a ring of all-pass layers) and to walls that scatter, with
half as much of the early reflections in the tail; those of v0.5 are trimmed too (library version 1.4.0).

v0.7 moves the library to the woven tail, as loud as the ring; all earlier presets are trimmed to it (library version 1.5.0).

Run:  .venv\\Scripts\\python.exe Resources\\Presets\\Authoring\\factory_presets.py
"""
from __future__ import annotations

import json
import re
import shutil
from pathlib import Path

from presetlib import (CONV_ONLY, EARLY_ONLY, REVERB, ROOT, TAIL_ONLY, adaptive_decay, band, chorus, clarity, conv, damping, decay_eq,
                       decay_rates, defaults, delay, designed, diffuser, duck, envelope, eq, flanger, frozen, gate, geq, guard, lfo, mics,
                       mod, modeq, morph, motion, out, pingpong, pre_note, routes, shimmer, slopes, space, spring, steel, validate, vintage)

OUT = ROOT / "Resources" / "Presets" / "Factory"
VERSION = "1.5.0"
LIBRARY: list[dict] = []


def P(name: str, category: str, description: str, source: str, result: str, limits: str, *parts: dict, **extra) -> None:
    params = defaults()
    for part in parts:
        params.update(part)
    params.update(extra)
    validate(params)
    LIBRARY.append({"schema": "zygote-reverb-preset", "schemaVersion": 5, "name": name, "category": category,
                    "description": description, "intendedSource": source, "intendedResult": result,
                    "limitations": limits, "author": "ZygoteCode", "version": VERSION, "parameters": params})


V = "Vocal Reverb"
# fmt: off
P("Intimate Vocal", V, "Small, close space with a soft short tail that stays behind a close-miked voice.", "Close vocals, ballads, spoken word.",
  "A sense of space without distance; the voice stays in front.", "Short decay: little bloom on sustained notes.",
  space("room", 22, 0.55, low=1.0, high=0.55, pre=12, diffusion=75, modulation=15, early=-3, distance=20, spread=35, damping=7000),
  REVERB, out(wet=-14, lowcut=180, highcut=9000))
P("Natural Vocal Room", V, "Neutral medium room that sounds like a good recording space.", "Any lead vocal that needs natural air.",
  "Natural room tone, balanced early field and tail.", "Neutral by design: not a special effect.",
  space("room", 45, 0.8, low=1.1, high=0.6, pre=15, distance=35), REVERB, out(wet=-12, lowcut=150, highcut=10000))
P("Studio Vocal", V, "Controlled studio live-room sound with a clean, short tail.", "Pop and rock lead vocals in a dense mix.",
  "Polish and depth without washing out consonants.", "Pre-delay of 25 ms assumes moderate tempos.",
  space("room", 55, 1.0, low=1.0, high=0.55, pre=25, diffusion=80), REVERB, out(wet=-12, lowcut=200, highcut=9000))
P("Warm Vocal Plate", V, "Dense plate with darkened highs for a warm, smooth vocal tail.", "Soul, ballads, warm pop vocals.",
  "Thick, smooth tail with rounded sibilants.", "Plates have no early room cues: combine with a room for depth.",
  space("plate", 55, 1.8, low=1.1, high=0.45, pre=35, diffusion=85, modulation=30, highCross=3500), TAIL_ONLY, out(wet=-12, lowcut=180, highcut=7000))
P("Bright Vocal Plate", V, "Bright, fast plate that adds sheen and air.", "Modern pop and EDM vocals.",
  "Airy shine around the voice; consonants stay crisp thanks to pre-delay.", "Can emphasise sibilance: de-ess before the reverb if needed.",
  space("plate", 50, 1.6, low=0.9, high=0.9, pre=40, diffusion=85, modulation=25, highCross=6000), TAIL_ONLY, out(wet=-13, lowcut=250, highcut=14000))
P("Long Vocal Hall", V, "Large hall with a long, smooth tail for slow songs.", "Ballads, orchestral pop, worship.",
  "Big, enveloping space behind the voice.", "Long tails mask fast phrases: lower the wet level for busy arrangements.",
  space("hall", 75, 3.2, low=1.15, high=0.55, pre=45, diffusion=80, modulation=35, early=-3), REVERB, out(wet=-14, lowcut=180, highcut=9000))
P("Short Vocal Ambience", V, "Very short ambience that thickens a dry voice.", "Dry vocals that sound pasted on.",
  "The voice gains body and a hint of a room.", "Not a reverb tail: no audible decay.",
  space("ambience", 35, 0.35, low=1.0, high=0.6, pre=5, early=0, spread=60), REVERB, out(wet=-12, lowcut=200, highcut=11000))
P("Wide Vocal Space", V, "Wide stereo hall that opens the sides while the voice stays centred.", "Lead vocals in sparse arrangements.",
  "Width around a centred voice.", "Very wide tails narrow on mono playback (correlation shown in the status).",
  space("hall", 60, 2.2, pre=35, spread=90, modulation=40), REVERB, out(wet=-13, width=150, lowcut=200, highcut=10000))
P("Dry Vocal Enhancement", V, "Barely audible early reflections that add realism to a dry booth recording.", "Booth recordings, voice-over.",
  "More natural, less boxy voice without an audible reverb.", "Too subtle for an obvious effect.",
  space("ambience", 30, 0.25, pre=3, early=2, distance=25, spread=40, damping=8000), EARLY_ONLY, out(wet=-16, lowcut=200, highcut=12000))
P("Lead Vocal Presence", V, "Early-reflection-heavy room with a short tail that pushes the vocal forward.", "Lead vocals that sit too far back.",
  "Presence and density at the front of the mix.", "Early reflections colour the voice slightly by design.",
  space("room", 35, 0.7, pre=8, early=3, distance=25, spread=50), REVERB, out(wet=-13, lowcut=250, highcut=10000))
P("Soft Vocal Tail", V, "Gentle, darkened tail that never competes with the words.", "Acoustic vocals, folk, jazz.",
  "Soft halo after each phrase.", "Dark top end: not for bright pop productions.",
  space("hall", 45, 1.6, low=1.1, high=0.4, pre=30, diffusion=85, highCross=3000), TAIL_ONLY, out(wet=-14, lowcut=200, highcut=6500))
P("Modern Pop Vocal", V, "Plate plus slap: short pre-delayed plate with a quiet eighth-note delay into the tail.", "Contemporary pop lead vocals.",
  "Glossy vocal with rhythmic depth.", "Delay synced to the host tempo: set the tempo first.",
  space("plate", 50, 1.4, low=1.0, high=0.75, pre=45, diffusion=85), delay("1/8", feedback=18, lowcut=300, highcut=5000, duck=6),
  routes(("in", "late", 100), ("in", "dly", 40), ("dly", "late", 30), ("dly", "out", 35), ("late", "out", 100)), out(wet=-12, lowcut=220, highcut=12000))
P("Vintage Vocal", V, "Dark, narrow chamber reminiscent of classic echo chambers.", "Retro soul, 60s pop, doo-wop.",
  "Warm, slightly boxy chamber sound.", "Intentionally dark and narrow.",
  space("chamber", 45, 1.5, low=1.1, high=0.45, pre=20, spread=30, damping=5500, highCross=3000), REVERB, out(wet=-12, width=80, lowcut=150, highcut=7000))
P("R&B Vocal", V, "Lush modulated plate with a long pre-delay for smooth R&B leads.", "R&B and neo-soul vocals.",
  "Silky tail that blooms after each phrase.", "Modulation adds slight chorusing on sustained notes.",
  space("plate", 60, 2.2, low=1.1, high=0.6, pre=60, diffusion=85, modulation=55, rate=0.4), TAIL_ONLY, out(wet=-12, lowcut=200, highcut=10000))
P("Rap Vocal", V, "Tight room with short decay that keeps rap vocals articulate.", "Rap verses and fast delivery.",
  "Glue and depth without blurring syllables.", "Very short: add a throw delay for effects.",
  space("room", 30, 0.45, low=0.9, high=0.6, pre=10, diffusion=70, early=-2), REVERB, out(wet=-16, lowcut=250, highcut=9000))
P("Trap Vocal", V, "Dark hall ducked by the voice, with a quarter-note delay feeding it.", "Trap and melodic rap vocals.",
  "Big space that opens in the gaps and clears under the words.", "Ducking reacts to the vocal level: adjust the threshold to the input level.",
  space("hall", 65, 2.4, low=1.0, high=0.5, pre=30, diffusion=80), delay("1/4", feedback=30, lowcut=250, highcut=4500, duck=12, duck_thresh=-28),
  routes(("in", "late", 70), ("in", "dly", 60), ("dly", "late", 40), ("dly", "out", 50), ("late", "out", 100)), out(wet=-12, lowcut=250, highcut=8000))
P("Rock Vocal", V, "Medium plate with a slap-like short room for rock leads.", "Rock vocals over guitars.",
  "Vocal sits inside a loud mix without washing out.", "Moderate width to stay clear of the guitars.",
  space("plate", 45, 1.2, low=1.0, high=0.6, pre=25, diffusion=80), REVERB, out(wet=-14, width=90, lowcut=250, highcut=8000))
P("Cinematic Vocal", V, "Huge hall with long pre-delay and slow modulation.", "Trailer vocals, soundtrack vocals.",
  "Epic space with the voice still intelligible.", "Very long tail: automate the wet level between phrases.",
  space("hall", 90, 4.5, low=1.2, high=0.5, pre=70, diffusion=85, modulation=45, rate=0.3, early=-4), REVERB, out(wet=-12, width=130, lowcut=200, highcut=9000))
P("Dream Vocal", V, "Chorused long plate for a floating, dreamy voice.", "Dream-pop and shoegaze vocals.",
  "Wide, soft, slowly moving tail.", "Chorus on the tail widens and detunes it noticeably.",
  space("plate", 70, 3.0, low=1.0, high=0.5, pre=40, modulation=60, rate=0.3), chorus(voices=4, depth=3.0, rate=0.25, randomness=40),
  routes(("in", "late", 100), ("late", "cho", 80), ("late", "out", 60), ("cho", "out", 70)), out(wet=-11, width=140, lowcut=200, highcut=9000))
P("Ethereal Vocal", V, "Long, bright cathedral-like space with diffused delay feeding it.", "Ambient vocals, choirs, pads.",
  "Ghostly, wide halo with long sustain.", "Long tails: unsuitable for fast material.",
  space("cathedral", 70, 6.0, low=1.0, high=0.7, pre=50, lines=32, modulation=40), delay("1/4", feedback=40, diffusion=60, lowcut=300, highcut=5000),
  routes(("in", "late", 80), ("in", "dly", 50), ("dly", "late", 60), ("late", "out", 100), ("dly", "out", 20)), out(wet=-12, width=140, lowcut=250, highcut=10000))
P("Whisper Space", V, "Dark, soft room that adds intimacy to whispers without hiss.", "Whispered vocals, ASMR, close voice-over.",
  "Air and intimacy; high-frequency noise is not emphasised.", "Dark top end hides breath detail.",
  space("room", 20, 0.6, low=1.0, high=0.35, pre=8, distance=15, damping=5000, highCross=2500), REVERB, out(wet=-15, lowcut=200, highcut=6000))
P("Spoken Word", V, "Small natural room tuned for intelligibility.", "Narration, audiobooks, poetry.",
  "Natural presence with high clarity (short decay, strong early field).", "Keep the wet level low for long-form listening.",
  space("room", 30, 0.45, low=0.9, high=0.6, pre=6, early=0, distance=30), REVERB, out(wet=-17, lowcut=200, highcut=9000))
P("Podcast Room", V, "Treated small room for consistent podcast voices.", "Podcast and interview voices recorded dry.",
  "A plausible shared room for several voices.", "Not a correction for room noise already in the recording.",
  space("room", 28, 0.4, low=0.85, high=0.6, pre=5, distance=35, spread=40), REVERB, out(wet=-18, width=80, lowcut=200, highcut=8500))
P("Broadcast Ambience", V, "Very short ambience for radio and broadcast voices.", "Radio, announcements, ads.",
  "Polished, dense voice with no audible tail.", "Minimal effect by intention.",
  space("ambience", 25, 0.3, pre=3, early=1, distance=25), REVERB, out(wet=-18, lowcut=250, highcut=10000))
P("Background Vocal Space", V, "Wider, darker, longer space that pushes backing vocals behind the lead.", "Backing vocals, harmonies.",
  "Depth separation between lead and backing vocals.", "Use a separate instance from the lead vocal reverb.",
  space("hall", 60, 2.0, low=1.1, high=0.5, pre=15, spread=85, distance=70), REVERB, out(wet=-10, width=140, lowcut=250, highcut=7500))

S = "Singing & Performance"
P("Lead Vocal Hall", S, "Concert-hall support for a sung lead.", "Sung leads, musical theatre.",
  "Natural concert sustain around the voice.", "Medium-long decay for slow to medium tempos.",
  space("hall", 65, 2.4, low=1.15, high=0.55, pre=35, early=-2), REVERB, out(wet=-13, lowcut=180, highcut=9500))
P("Tight Vocal Room", S, "Tight room for energetic sung performances.", "Up-tempo songs, live vocals.",
  "Energy and glue with little tail.", "Short decay.",
  space("room", 35, 0.6, pre=10, early=-1), REVERB, out(wet=-15, lowcut=220, highcut=9000))
P("Natural Sustain", S, "Hall whose tail extends sustained notes naturally.", "Held notes, legato phrases.",
  "Notes ring on naturally after release.", "Not for staccato material.",
  space("hall", 55, 2.0, low=1.1, high=0.6, pre=25, diffusion=80), REVERB, out(wet=-13, lowcut=180, highcut=9000))
P("Long Sustain", S, "Long hall tail for slow, sustained singing.", "Slow ballads, choral leads.",
  "Long, smooth sustain under the melody.", "Long decay builds up on dense material.",
  space("hall", 80, 3.8, low=1.15, high=0.55, pre=40, modulation=35), REVERB, out(wet=-14, lowcut=180, highcut=9000))
P("Airy Vocal", S, "Bright, light plate adding air above the voice.", "Breathy, light singing.",
  "Shimmering top end without boom.", "Bright: watch sibilance.",
  space("plate", 45, 1.5, low=0.8, high=0.95, pre=40, highCross=6500), TAIL_ONLY, out(wet=-14, lowcut=350, highcut=15000))
P("Deep Vocal", S, "Large dark hall that adds depth and weight.", "Low voices, baritone leads.",
  "Weighty, deep space.", "Low-end tail kept in check by the wet low cut.",
  space("hall", 75, 2.8, low=1.3, high=0.45, pre=30, highCross=3500), REVERB, out(wet=-13, lowcut=120, highcut=7000))
P("Dark Vocal", S, "Dark chamber for moody singing.", "Moody, intimate songs.",
  "Smoky, dark ambience.", "Very little high-frequency content in the tail.",
  space("chamber", 50, 1.6, low=1.1, high=0.35, pre=20, damping=4500, highCross=2500), REVERB, out(wet=-13, lowcut=150, highcut=5500))
P("Bright Vocal", S, "Bright room-plate blend for upbeat singing.", "Upbeat pop singing.",
  "Lively, bright space.", "Bright: pairs well with de-essing upstream.",
  space("room", 50, 1.0, low=0.9, high=0.9, pre=20, highCross=6000, damping=14000), REVERB, out(wet=-14, lowcut=250, highcut=14000))
P("Layered Vocal", S, "Wide diffuse hall that blends stacked vocals into one texture.", "Vocal stacks, layered harmonies.",
  "Stacks merge into a single wide texture.", "Wide output narrows in mono.",
  space("hall", 60, 2.2, pre=20, spread=95, diffusion=90, modulation=40), REVERB, out(wet=-11, width=150, lowcut=250, highcut=8500))
P("Vocal Doubles", S, "Subtle multi-voice chorus with a short room: a double-tracked impression.", "Single vocal takes needing thickness.",
  "Thicker vocal, as if double-tracked.", "Chorus is audible on solo vocals; it is an effect, not a real double.",
  space("room", 30, 0.5, pre=8), chorus(voices=2, delay_ms=18, spread=8, depth=1.2, rate=0.2, randomness=50),
  routes(("in", "cho", 100), ("in", "er", 60), ("in", "late", 50), ("er", "out", 60), ("late", "out", 60), ("cho", "out", 60)), out(wet=-8, width=120, lowcut=200, highcut=11000))
P("Choir Space", S, "Large church-like space for choirs.", "Choirs and ensembles.",
  "Blending, reverent acoustic.", "Long decay smears fast passages.",
  space("cathedral", 60, 4.5, low=1.2, high=0.55, pre=30, lines=32), REVERB, out(wet=-10, lowcut=150, highcut=8000))
P("Harmony Space", S, "Medium hall that sits harmonies just behind the lead.", "Harmonies and BV pads.",
  "Harmonies blend and recede slightly.", "Separate from the lead vocal reverb for best depth.",
  space("hall", 50, 1.8, pre=20, distance=65, spread=80), REVERB, out(wet=-11, width=130, lowcut=250, highcut=8000))
P("Vocal Throws", S, "Ducked dotted-eighth delay into a hall, for end-of-phrase throws.", "Vocal throws on chosen words (automate the send).",
  "Repeats bloom only after the phrase ends.", "Ducking needs a clear gap between phrases.",
  space("hall", 60, 2.5, pre=10), delay("1/8D", feedback=45, lowcut=300, highcut=5000, duck=15, duck_thresh=-26),
  routes(("in", "dly", 100), ("dly", "late", 50), ("dly", "out", 80), ("late", "out", 70)), out(dry=0, wet=-10, lowcut=250, highcut=8000))
P("Vocal Bloom", S, "Late-onset hall: long pre-delay and slow diffusion so the tail blooms after the note.", "Ballad climaxes, held final notes.",
  "The tail swells in behind the voice.", "Long pre-delay can sound like an echo on percussive sources.",
  space("hall", 75, 3.0, pre=90, diffusion=90, modulation=40), TAIL_ONLY, out(wet=-12, lowcut=200, highcut=9000))

R = "Room"
P("Small Room", R, "Small room with a lively early field.", "Drums, guitars, voices needing a small space.", "Natural small-room character.", "Small rooms colour the sound by design.",
  space("room", 20, 0.45, pre=3, early=0, distance=30), REVERB, out(wet=-12, lowcut=120, highcut=12000))
P("Medium Room", R, "General-purpose medium room.", "Almost any source.", "Balanced, believable room.", "Generic by design.",
  space("room", 50, 0.75, pre=6), REVERB, out(wet=-12, lowcut=120, highcut=11000))
P("Large Room", R, "Large room approaching a small hall.", "Ensembles, drums, piano.", "Spacious yet controlled.", "Longer early field than smaller rooms.",
  space("room", 85, 1.1, pre=10), REVERB, out(wet=-12, lowcut=120, highcut=10000))
P("Tight Studio", R, "Very tight, treated studio sound.", "Drums and percussion in modern productions.", "Short, dense, punchy room.", "Little tail.",
  space("room", 25, 0.3, low=0.8, high=0.7, pre=2, early=1, damping=10000), REVERB, out(wet=-12, lowcut=150, highcut=12000))
P("Live Room", R, "Lively tracking room with bright reflections.", "Drums, live bands.", "Excitement and life.", "Bright reflections can be harsh on cymbals.",
  space("room", 60, 0.9, low=0.9, high=0.85, pre=5, early=2, damping=14000), REVERB, out(wet=-11, lowcut=120, highcut=13000))
P("Wooden Room", R, "Warm room with absorptive, wood-like damping.", "Acoustic guitar, strings, voices.", "Warm, natural tone.", "Highs damped quickly.",
  space("room", 45, 0.8, low=1.15, high=0.55, pre=6, damping=6500, highCross=3500), REVERB, out(wet=-12, lowcut=120, highcut=9000))
P("Concrete Room", R, "Hard, bright room with long high-frequency decay.", "Drums, industrial textures.", "Hard, reflective character.", "Bright and can sound harsh.",
  space("room", 55, 1.2, low=0.9, high=1.0, pre=6, early=3, damping=16000, diffusion=60), REVERB, out(wet=-12, lowcut=150, highcut=14000))
P("Dead Room", R, "Almost dry: a faint, very short, absorbent space.", "Sources that need realism but no audible room.", "Subtle naturalness.", "Barely audible.",
  space("room", 20, 0.2, low=0.8, high=0.5, pre=2, early=-2, damping=6000), REVERB, out(wet=-16, lowcut=200, highcut=9000))
P("Bright Room", R, "Medium room with bright walls.", "Dull sources needing lift.", "Adds sparkle and space.", "Accentuates sibilance and cymbals.",
  space("room", 50, 0.8, low=0.85, high=0.95, pre=5, damping=16000, highCross=6000), REVERB, out(wet=-12, lowcut=150, highcut=15000))
P("Dark Room", R, "Medium room with absorbent, dark walls.", "Harsh sources.", "Softens and darkens the ambience.", "Little air.",
  space("room", 50, 0.8, low=1.1, high=0.4, pre=5, damping=4500, highCross=2500), REVERB, out(wet=-12, lowcut=120, highcut=6500))
P("Reflection Room", R, "Strong early reflections, almost no tail.", "Mono sources needing width and position.", "Clear position and width.", "Early reflections colour the tone.",
  space("room", 45, 0.3, pre=2, early=4, spread=80, distance=50), EARLY_ONLY, out(wet=-11, lowcut=150, highcut=12000))
P("Natural Ambience", R, "Natural short ambience.", "Dry multitracks.", "Records sound like they were tracked in a room.", "Subtle.",
  space("ambience", 50, 0.4, pre=3), REVERB, out(wet=-14, lowcut=150, highcut=12000))
P("Intimate Room", R, "Small close room with the source near the listener.", "Solo instruments and close voices.", "Close and personal.", "Small space by design.",
  space("room", 25, 0.5, pre=4, distance=15), REVERB, out(wet=-13, lowcut=150, highcut=10000))

H = "Hall"
P("Small Hall", H, "Compact hall for chamber music.", "Chamber ensembles, piano.", "Clear, natural hall acoustic.", "Moderate decay.",
  space("hall", 30, 1.5, pre=15), REVERB, out(wet=-12, lowcut=100, highcut=10000))
P("Concert Hall", H, "Classic concert hall.", "Orchestral and acoustic music.", "Rich, enveloping concert sound.", "Medium-long decay.",
  space("hall", 65, 2.2, low=1.2, high=0.55, pre=25, early=-2), REVERB, out(wet=-11, lowcut=80, highcut=9500))
P("Grand Hall", H, "Very large hall with a long tail.", "Orchestral swells, cinematic pieces.", "Grand, spacious sound.", "Long decay.",
  space("hall", 90, 3.4, low=1.2, high=0.5, pre=35, early=-3), REVERB, out(wet=-11, lowcut=80, highcut=9000))
P("Cathedral", H, "Huge stone cathedral.", "Choirs, organs, ambient pieces.", "Awe-inspiring long reverberation.", "Very long tail.",
  space("cathedral", 85, 7.0, low=1.2, high=0.5, pre=40, lines=32, early=-3), REVERB, out(wet=-10, lowcut=80, highcut=8000))
P("Long Hall", H, "Hall with an extended tail.", "Pads, slow strings.", "Long smooth decay.", "Can wash out dense mixes.",
  space("hall", 75, 4.5, low=1.15, high=0.55, pre=30), REVERB, out(wet=-12, lowcut=100, highcut=9000))
P("Dark Hall", H, "Hall with strong high damping.", "Bright sources, brass.", "Warm, dark hall.", "Little air.",
  space("hall", 65, 2.6, low=1.2, high=0.35, pre=25, highCross=2500, damping=5000), REVERB, out(wet=-11, lowcut=80, highcut=6000))
P("Bright Hall", H, "Hall with long high-frequency decay.", "Dull or dark sources.", "Lively, airy hall.", "Bright tails can be sibilant.",
  space("hall", 60, 2.2, low=0.9, high=0.9, pre=25, highCross=6000, damping=15000), REVERB, out(wet=-12, lowcut=120, highcut=15000))
P("Smooth Hall", H, "High-diffusion hall with gentle modulation.", "Piano, strings, vocals.", "Very smooth tail with no flutter.", "Modulation slightly choruses long notes.",
  space("hall", 65, 2.5, pre=25, diffusion=95, modulation=40), REVERB, out(wet=-12, lowcut=100, highcut=10000))
P("Dense Hall", H, "Hall with 32 lines and full diffusion for maximum density.", "Percussive sources, transients.", "Dense tail without grain.", "Higher CPU use.",
  space("hall", 60, 2.2, pre=20, diffusion=100, lines=32), REVERB, out(wet=-12, lowcut=100, highcut=10000))
P("Wide Hall", H, "Hall with widely spaced early reflections and extra width.", "Stereo pads, strings.", "Very wide, immersive.", "Check mono compatibility.",
  space("hall", 70, 2.6, pre=25, spread=100), REVERB, out(wet=-12, width=160, lowcut=100, highcut=10000))
P("Cinematic Hall", H, "Huge, slow-modulated hall for cinematic beds.", "Trailers, scoring, sound design.", "Massive cinematic space.", "Very long tail.",
  space("hall", 95, 5.0, low=1.25, high=0.5, pre=45, modulation=50, rate=0.25, lines=32), REVERB, out(wet=-11, width=140, lowcut=80, highcut=9000))

PL = "Plate"
P("Vintage Plate", PL, "Dark, dense plate with a classic smooth tail.", "Vocals, snares, guitars.", "Classic studio plate character.", "No room cues: add a room for depth.",
  space("plate", 50, 2.0, low=1.0, high=0.5, pre=10, diffusion=85, modulation=20, highCross=3500), TAIL_ONLY, out(wet=-12, lowcut=150, highcut=7500))
P("Modern Plate", PL, "Clean, bright, fast plate.", "Pop vocals, synths.", "Polished modern sheen.", "Bright: watch sibilance.",
  space("plate", 50, 1.6, low=0.9, high=0.85, pre=20, diffusion=85, highCross=6000), TAIL_ONLY, out(wet=-13, lowcut=250, highcut=14000))
P("Bright Plate", PL, "Very bright plate for sparkle.", "Acoustic guitars, percussion.", "Sparkling, airy plate.", "Harsh on sibilant sources.",
  space("plate", 45, 1.4, low=0.8, high=1.0, pre=15, highCross=7000), TAIL_ONLY, out(wet=-14, lowcut=300, highcut=16000))
P("Dark Plate", PL, "Heavily damped, warm plate.", "Bright vocals, brass.", "Warm and smooth.", "Little top end.",
  space("plate", 55, 2.2, low=1.1, high=0.35, pre=15, highCross=2500), TAIL_ONLY, out(wet=-12, lowcut=150, highcut=6000))
P("Dense Plate", PL, "Maximum-density plate.", "Percussive sources.", "Thick, grain-free plate.", "Can feel heavy in sparse mixes.",
  space("plate", 60, 1.8, pre=10, diffusion=100, lines=32), TAIL_ONLY, out(wet=-13, lowcut=200, highcut=10000))
P("Short Plate", PL, "Short plate for quick ambience.", "Drums, rhythm guitars.", "Short, tight plate burst.", "Little tail.",
  space("plate", 30, 0.8, pre=5), TAIL_ONLY, out(wet=-14, lowcut=200, highcut=11000))
P("Long Plate", PL, "Long plate wash.", "Slow vocals, pads.", "Long, smooth plate wash.", "Long decay.",
  space("plate", 75, 3.5, low=1.0, high=0.6, pre=20, modulation=30), TAIL_ONLY, out(wet=-13, lowcut=200, highcut=10000))
P("Vocal Plate", PL, "Plate voiced for lead vocals: pre-delay, low cut, soft top.", "Lead vocals.", "Smooth vocal plate that keeps words clear.", "Not for low instruments.",
  space("plate", 50, 1.7, low=1.0, high=0.6, pre=50, diffusion=85), TAIL_ONLY, out(wet=-12, lowcut=250, highcut=10000))
P("Snare Plate", PL, "Bright, short plate for snare drums.", "Snare, claps.", "Classic snare plate crack.", "Short by design.",
  space("plate", 40, 1.2, low=0.8, high=0.8, pre=0, diffusion=90), TAIL_ONLY, out(wet=-10, lowcut=300, highcut=12000))
P("Smooth Plate", PL, "Highly diffused, gently modulated plate.", "Keys, guitars, vocals.", "Very smooth, silky plate.", "Modulation can detune piano slightly.",
  space("plate", 55, 2.0, pre=15, diffusion=95, modulation=40, rate=0.35), TAIL_ONLY, out(wet=-13, lowcut=200, highcut=10000))

C = "Chamber"
P("Studio Chamber", C, "Classic studio echo chamber.", "Vocals, strings, drums.", "Dense, characterful chamber.", "Strong early reflections colour the tone.",
  space("chamber", 50, 1.4, pre=10, early=0), REVERB, out(wet=-12, lowcut=150, highcut=9000))
P("Vocal Chamber", C, "Chamber tuned for vocals.", "Lead vocals.", "Warm, dense vocal space.", "Medium decay.",
  space("chamber", 45, 1.3, low=1.0, high=0.55, pre=25), REVERB, out(wet=-12, lowcut=220, highcut=9000))
P("Dark Chamber", C, "Dark, absorbent chamber.", "Bright sources.", "Smooth dark ambience.", "Little air.",
  space("chamber", 50, 1.6, low=1.1, high=0.35, pre=10, damping=4500, highCross=2500), REVERB, out(wet=-12, lowcut=150, highcut=6000))
P("Bright Chamber", C, "Bright, reflective chamber.", "Acoustic instruments.", "Lively, bright chamber.", "Bright reflections.",
  space("chamber", 45, 1.2, low=0.9, high=0.9, pre=8, damping=15000), REVERB, out(wet=-12, lowcut=180, highcut=14000))
P("Vintage Chamber", C, "Narrow, dark chamber with vintage colour.", "Retro productions.", "Old-school chamber vibe.", "Narrow stereo image.",
  space("chamber", 40, 1.5, low=1.1, high=0.45, pre=15, spread=25, damping=5500), REVERB, out(wet=-12, width=70, lowcut=200, highcut=7000))
P("Large Chamber", C, "Big chamber with a longer tail.", "Strings, choirs.", "Large, dense chamber.", "Longer tail than typical chambers.",
  space("chamber", 85, 2.2, pre=15), REVERB, out(wet=-12, lowcut=120, highcut=9000))
P("Intimate Chamber", C, "Small chamber with close source position.", "Solo voice or instrument.", "Close, dense chamber.", "Small space.",
  space("chamber", 25, 1.0, pre=6, distance=20), REVERB, out(wet=-13, lowcut=180, highcut=10000))

A = "Ambient & Cinematic"
P("Infinite Ambient", A, "Very long cathedral tail with freeze available for infinite sustain.", "Pads, drones, ambient guitar.", "Endless ambient wash (engage Freeze to hold it).", "Freeze holds the current tail; new input is muted while frozen.",
  space("cathedral", 100, 20.0, low=1.1, high=0.6, pre=30, lines=32, modulation=50, rate=0.2), TAIL_ONLY, out(dry=-6, wet=-8, width=140, lowcut=120, highcut=9000))
P("Deep Space", A, "Huge dark space with slow modulation.", "Synths, sound design.", "Vast, dark void.", "Very long tail.",
  space("cathedral", 95, 12.0, low=1.2, high=0.4, pre=60, lines=32, modulation=55, rate=0.15, highCross=3000), TAIL_ONLY, out(wet=-9, width=150, lowcut=80, highcut=6500))
P("Dreamscape", A, "Chorused long hall with diffused ping-pong feeding it.", "Ambient guitars and keys.", "Dreamy, moving space.", "Busy routing: keep input simple.",
  space("hall", 85, 5.0, pre=40, modulation=60), chorus(voices=4, depth=3.5, rate=0.2, randomness=50), pingpong("1/4", feedback=45, diffusion=60, lowcut=250, highcut=5000),
  routes(("in", "late", 80), ("in", "pp", 50), ("pp", "late", 40), ("late", "cho", 70), ("late", "out", 60), ("cho", "out", 60), ("pp", "out", 25)), out(wet=-9, width=150, lowcut=150, highcut=9000))
P("Atmospheric Cloud", A, "Diffused delay into a long hall: a cloud with no distinct echoes.", "Pads, textures.", "Soft, cloud-like texture.", "Echoes are smeared by design.",
  space("hall", 80, 6.0, pre=20, diffusion=100), delay("1/8D", feedback=50, diffusion=80, lowcut=200, highcut=6000), diffuser(80, 8, 30),
  routes(("in", "dly", 100), ("dly", "dif", 100), ("dif", "late", 80), ("late", "out", 100), ("dif", "out", 30)), out(dry=-3, wet=-9, width=140, lowcut=150, highcut=9000))
P("Ethereal Hall", A, "Bright, long hall with slow modulation.", "Ambient vocals, pads.", "Ethereal shimmering tail (no pitch shifting).", "Very long tail.",
  space("hall", 85, 6.5, low=0.9, high=0.8, pre=50, modulation=55, rate=0.25, lines=32), TAIL_ONLY, out(wet=-10, width=140, lowcut=200, highcut=13000))
P("Frozen Space", A, "Freeze engaged: holds the current tail indefinitely.", "Sound design, drones.", "Sustained, frozen texture of what was playing.", "Input is muted while frozen; disengage Freeze to play again.",
  space("hall", 80, 8.0, pre=20, modulation=30, freeze=True), TAIL_ONLY, out(dry=-60, wet=-6, width=140, lowcut=100, highcut=10000))
P("Massive Cinematic", A, "Enormous space with strong low end for impacts.", "Trailer hits, drums, sound design.", "Massive, powerful tail.", "Huge low-frequency tail: use with care in dense mixes.",
  space("cathedral", 100, 8.0, low=1.4, high=0.5, pre=30, lines=32, early=-2), REVERB, out(wet=-9, width=140, lowcut=40, highcut=9000))
P("Dark Cinematic", A, "Dark, long space for tense scores.", "Scores, drones, low instruments.", "Ominous, dark ambience.", "Very little top end.",
  space("cathedral", 90, 9.0, low=1.3, high=0.3, pre=50, lines=32, highCross=2000), TAIL_ONLY, out(wet=-9, width=130, lowcut=60, highcut=5000))
P("Evolving Texture", A, "Hall tail through a slowly sweeping flanger.", "Pads and drones.", "Slowly evolving, moving texture.", "Comb filtering is audible by design.",
  space("hall", 80, 5.5, pre=30), flanger(manual=4.0, depth=70, rate=0.05, feedback=40, mix=80),
  routes(("in", "late", 100), ("late", "fla", 70), ("late", "out", 60), ("fla", "out", 60)), out(wet=-9, width=140, lowcut=120, highcut=9000))
P("Endless Tail", A, "Very long decay that fades over half a minute.", "Single notes, chords, ambience.", "A tail that seems never to end.", "Extremely long tail.",
  space("cathedral", 100, 28.0, low=1.0, high=0.6, pre=30, lines=32, modulation=45), TAIL_ONLY, out(wet=-12, width=140, lowcut=120, highcut=9000))
P("Floating Ambience", A, "Light, airy modulated plate wash.", "Keys and guitars.", "Weightless, floating space.", "Modulation is noticeable on sustained notes.",
  space("plate", 80, 4.0, low=0.8, high=0.85, pre=40, modulation=65, rate=0.3), TAIL_ONLY, out(wet=-10, width=150, lowcut=250, highcut=12000))
P("Vast Environment", A, "Wide, far-away cathedral with distant source position.", "Sound design, distant sources.", "Huge outdoor-like distance.", "Distance reduces clarity by design.",
  space("cathedral", 95, 6.0, pre=70, distance=100, spread=100, lines=32), REVERB, out(wet=-9, width=160, lowcut=100, highcut=7500))

D = "Delay"
P("Clean Stereo Delay", D, "Clean, synced stereo delay.", "Any source.", "Clear repeats.", "No filtering colour.",
  delay("1/8D", feedback=35, lowcut=60, highcut=16000), routes(("in", "dly", 100), ("dly", "out", 100)), out(wet=-10))
P("Vintage Delay", D, "Darkened repeats with gentle saturation.", "Guitars, vocals.", "Warm, retro echoes.", "Saturation adds harmonics to the repeats.",
  delay("1/4", feedback=40, lowcut=200, highcut=3500, drive=35), routes(("in", "dly", 100), ("dly", "out", 100)), out(wet=-10))
P("Tape-Inspired Delay", D, "Wow, flutter, saturation and dark repeats inspired by tape echo.", "Guitars, vocals, synths.", "Wobbly, warm tape-like echoes.", "Inspired by tape behaviour, not a model of a specific machine.",
  delay("1/4", feedback=45, lowcut=150, highcut=3200, drive=45, wow=35, flutter=25, time_mode="Glide"), routes(("in", "dly", 100), ("dly", "out", 100)), out(wet=-10))
P("Analog-Inspired Delay", D, "Dark, slightly saturated repeats with soft modulation.", "Synths, guitars.", "Murky analog-style repeats.", "Inspired by analog delays, not a circuit model.",
  delay("1/8D", feedback=50, lowcut=120, highcut=2800, drive=30, wow=15), routes(("in", "dly", 100), ("dly", "out", 100)), out(wet=-10))
P("Dark Feedback", D, "Long dark feedback trail.", "Ambient guitar, pads.", "Repeats that darken as they fade.", "Long trail.",
  delay("1/4D", feedback=70, lowcut=150, highcut=2200), routes(("in", "dly", 100), ("dly", "out", 100)), out(wet=-11))
P("Bright Feedback", D, "Bright, long feedback trail.", "Plucks, percussion.", "Repeats that stay crisp.", "Bright trails can clutter the top end.",
  delay("1/8", feedback=65, lowcut=300, highcut=14000), routes(("in", "dly", 100), ("dly", "out", 100)), out(wet=-12))
P("Filtered Delay", D, "Band-limited repeats like a telephone echo.", "Vocals, effects.", "Thin, filtered echoes.", "Strong filtering by design.",
  delay("1/8D", feedback=45, lowcut=700, highcut=2500), routes(("in", "dly", 100), ("dly", "out", 100)), out(wet=-9))
P("Diffused Delay", D, "Repeats smeared by allpass diffusion in the feedback path.", "Pads, vocals.", "Soft, diffuse echoes.", "Repeats lose definition by design.",
  delay("1/4", feedback=55, diffusion=70, lowcut=150, highcut=6000), routes(("in", "dly", 100), ("dly", "out", 100)), out(wet=-10))
P("Rhythmic Delay", D, "Multi-tap rhythmic pattern.", "Drums, percussion, synth stabs.", "Syncopated rhythmic echoes.", "Taps follow the left delay time.",
  delay("1/2", feedback=20, mode="Multi-Tap", lowcut=150, highcut=8000, taps=(60, 40, 70, 30)), routes(("in", "dly", 100), ("dly", "out", 100)), out(wet=-10))
P("Slapback", D, "Single short slap echo.", "Rockabilly vocals, guitars.", "Classic slapback.", "Fixed 110 ms (not synced).",
  delay(sync=False, ms_l=110, ms_r=115, feedback=8, lowcut=150, highcut=6000, drive=15), routes(("in", "dly", 100), ("dly", "out", 100)), out(wet=-8))
P("Multi-Tap", D, "Four spaced taps panned across the field.", "Vocals, guitars.", "Wide cascading taps.", "Taps follow the left delay time.",
  delay("1/4", feedback=15, mode="Multi-Tap", lowcut=150, highcut=9000, taps=(45, 55, 40, 35)), routes(("in", "dly", 100), ("dly", "out", 100)), out(wet=-10, width=130))
P("Ducking Delay", D, "Delay that ducks under the input.", "Vocals and lead instruments.", "Echoes only in the gaps.", "Threshold depends on the input level.",
  delay("1/4", feedback=45, lowcut=200, highcut=6000, duck=18, duck_thresh=-30), routes(("in", "dly", 100), ("dly", "out", 100)), out(wet=-8))
P("Long Feedback", D, "Very long feedback for dub-style trails.", "Dub, effects.", "Long, evolving trails.", "Feedback near the top of its range builds up.",
  delay("1/4D", feedback=82, lowcut=200, highcut=4000, drive=25, wow=10), routes(("in", "dly", 100), ("dly", "out", 100)), out(wet=-12))
P("Short Delay", D, "Short doubling delay.", "Vocals, guitars.", "Thickening short echo.", "Close to a doubler.",
  delay(sync=False, ms_l=45, ms_r=62, feedback=10, lowcut=200, highcut=9000), routes(("in", "dly", 100), ("dly", "out", 100)), out(wet=-9, width=130))
P("Freeze Delay", D, "Delay buffer held in an infinite loop.", "Sound design, live looping.", "The current echo pattern repeats forever.", "Input is muted while frozen.",
  delay("1/2", feedback=50, lowcut=100, highcut=9000, freeze=True), routes(("in", "dly", 100), ("dly", "out", 100)), out(dry=0, wet=-8))

PP = "Ping Pong"
P("Classic Ping Pong", PP, "Left-right bouncing eighths.", "Any source.", "Classic stereo bounce.", "Repeats are hard-panned.",
  pingpong("1/8", feedback=50), routes(("in", "pp", 100), ("pp", "out", 100)), out(wet=-10))
P("Wide Ping Pong", PP, "Dotted bounces with full width.", "Vocals, guitars.", "Wide stereo bounce.", "Hard-panned repeats.",
  pingpong("1/8D", feedback=55, width=100), routes(("in", "pp", 100), ("pp", "out", 100)), out(wet=-10, width=130))
P("Rhythmic Ping Pong", PP, "Three-stage ring with asymmetric timing.", "Percussion, synth arps.", "Syncopated bouncing pattern.", "Asymmetry shifts every second hop.",
  pingpong("1/16", feedback=55, stages=3, asym=25), routes(("in", "pp", 100), ("pp", "out", 100)), out(wet=-10))
P("Diffused Ping Pong", PP, "Bounces smeared by diffusion.", "Pads, vocals.", "Soft, diffuse bouncing.", "Repeats lose definition.",
  pingpong("1/4", feedback=55, diffusion=70), routes(("in", "pp", 100), ("pp", "out", 100)), out(wet=-10))
P("Filtered Ping Pong", PP, "Band-limited bounces.", "Effects, vocals.", "Thin bouncing echoes.", "Strong filtering.",
  pingpong("1/8", feedback=50, lowcut=600, highcut=3000), routes(("in", "pp", 100), ("pp", "out", 100)), out(wet=-9))
P("Vocal Ping Pong", PP, "Mono-safe, moderately wide bounces voiced for vocals.", "Lead vocals.", "Vocal bounces that fold to mono cleanly.", "Reduced width for mono compatibility.",
  pingpong("1/8D", feedback=40, width=70, mono=80, lowcut=300, highcut=6000), routes(("in", "pp", 100), ("pp", "out", 100)), out(wet=-11))
P("Stereo Cascade", PP, "Four-stage ring spreading repeats inwards.", "Plucks, keys.", "Cascading repeats across the field.", "Inner stages sit closer to the centre.",
  pingpong("1/16", feedback=60, stages=4), routes(("in", "pp", 100), ("pp", "out", 100)), out(wet=-10))
P("Multi-Stage Ping Pong", PP, "Stereo input bouncing through three stages.", "Stereo sources.", "Complex stereo bounce of a stereo input.", "Keeps the input's stereo image in the first hops.",
  pingpong("1/8T", feedback=55, inp="Stereo", stages=3), routes(("in", "pp", 100), ("pp", "out", 100)), out(wet=-10))
P("Long Ping Pong", PP, "Long, slowly decaying bounces.", "Ambient, dub.", "Long bouncing trails.", "High feedback.",
  pingpong("1/4", feedback=75, lowcut=200, highcut=5000, mod=20), routes(("in", "pp", 100), ("pp", "out", 100)), out(wet=-12))

CH = "Chorus"
P("Classic Chorus", CH, "Two-voice classic chorus.", "Guitars, keys.", "Classic shimmering chorus.", "Pitch movement is audible by design.",
  chorus(voices=2, delay_ms=12, spread=4, depth=2.0, rate=0.6, randomness=10), routes(("in", "cho", 100), ("cho", "out", 100)), out(dry=0, wet=-4))
P("Wide Chorus", CH, "Four voices spread across the field.", "Pads, synths.", "Very wide chorus.", "Mono sum is less wide by nature.",
  chorus(voices=4, delay_ms=15, spread=10, depth=2.5, rate=0.35, width=100), routes(("in", "cho", 100), ("cho", "out", 100)), out(dry=0, wet=-4, width=140))
P("Vintage Chorus", CH, "Slow, deep two-voice chorus with a triangle LFO.", "Electric piano, guitars.", "Lush vintage-style chorus.", "Inspired by classic choruses, not a model of one.",
  chorus(voices=2, delay_ms=10, spread=3, depth=3.0, rate=0.5, shape="Triangle", randomness=5), routes(("in", "cho", 100), ("cho", "out", 100)), out(dry=0, wet=-3))
P("Ensemble", CH, "Six detuned voices with random modulation: string-ensemble texture.", "Strings, pads, organs.", "Rich ensemble shimmer.", "Strong effect on solo sources.",
  chorus(voices=6, delay_ms=16, spread=12, depth=3.5, rate=0.7, randomness=45, feedback=10), routes(("in", "cho", 100), ("cho", "out", 100)), out(dry=-2, wet=-3, width=130))
P("Subtle Vocal Chorus", CH, "Gentle chorus for vocal thickening.", "Lead and backing vocals.", "Discreet thickening.", "Barely audible by design.",
  chorus(voices=2, delay_ms=18, spread=6, depth=0.8, rate=0.25, randomness=40), routes(("in", "cho", 100), ("cho", "out", 100)), out(dry=0, wet=-10))
P("Thick Synth Chorus", CH, "Eight-voice thick chorus.", "Synth leads and pads.", "Huge, thick sound.", "Heavy effect.",
  chorus(voices=8, delay_ms=14, spread=14, depth=3.0, rate=0.45, randomness=30, feedback=15), routes(("in", "cho", 100), ("cho", "out", 100)), out(dry=-2, wet=-2, width=150))
P("Stereo Guitar Chorus", CH, "Three-voice wide chorus for clean guitars.", "Clean electric guitars.", "Sparkling wide guitar.", "Wide image.",
  chorus(voices=3, delay_ms=11, spread=6, depth=2.2, rate=0.8, randomness=15), routes(("in", "cho", 100), ("cho", "out", 100)), out(dry=0, wet=-4, width=140))
P("Slow Chorus", CH, "Very slow, deep movement.", "Pads, ambient guitars.", "Slow undulation.", "Slow drift in pitch.",
  chorus(voices=3, delay_ms=16, spread=6, depth=4.0, rate=0.1, randomness=30), routes(("in", "cho", 100), ("cho", "out", 100)), out(dry=0, wet=-4))
P("Fast Chorus", CH, "Fast, vibrato-like chorus.", "Organs, leads.", "Fast warble.", "Fast pitch modulation.",
  chorus(voices=2, delay_ms=8, spread=2, depth=1.0, rate=4.0, randomness=5), routes(("in", "cho", 100), ("cho", "out", 100)), out(dry=0, wet=-4))
P("Deep Chorus", CH, "Deep modulation with feedback.", "Synths, effects.", "Seasick, deep chorus.", "Very obvious pitch modulation.",
  chorus(voices=3, delay_ms=20, spread=8, depth=7.0, rate=0.3, randomness=20, feedback=25), routes(("in", "cho", 100), ("cho", "out", 100)), out(dry=0, wet=-3))
P("Multi-Voice Chorus", CH, "Five voices with sample-and-hold movement smoothed.", "Pads, textures.", "Complex, non-periodic chorus.", "Random movement is reproducible but irregular.",
  chorus(voices=5, delay_ms=15, spread=10, depth=2.5, rate=0.6, shape="Sample & Hold", randomness=30), routes(("in", "cho", 100), ("cho", "out", 100)), out(dry=0, wet=-4, width=130))

F = "Flanger"
P("Classic Flanger", F, "Classic sweeping flanger.", "Guitars, drums, synths.", "Jet-like sweep.", "Comb filtering by design.",
  flanger(manual=2.0, depth=85, rate=0.2, feedback=40), routes(("in", "fla", 100), ("fla", "out", 100)), out(dry=-60, wet=-6))
P("Through-Zero", F, "Through-zero flanging with complete cancellation at the zero point.", "Drums, full mixes, guitars.", "Tape-style through-zero sweep.", "Output lags the input by the manual delay (wet path).",
  flanger(mode="Through-Zero", manual=3.0, depth=100, rate=0.12, mix=-100), routes(("in", "fla", 100), ("fla", "out", 100)), out(dry=-60, wet=-6))
P("Deep Flanger", F, "Strong feedback, wide sweep.", "Synths, effects.", "Intense resonant sweep.", "Resonant peaks can be loud.",
  flanger(manual=4.0, depth=95, rate=0.15, feedback=75), routes(("in", "fla", 100), ("fla", "out", 100)), out(dry=-60, wet=-9))
P("Subtle Flanger", F, "Gentle, slow flanger.", "Vocals, keys.", "Light movement.", "Subtle by design.",
  flanger(manual=1.5, depth=40, rate=0.1, feedback=10, mix=50), routes(("in", "fla", 100), ("fla", "out", 100)), out(dry=-60, wet=-4))
P("Stereo Flanger", F, "Flanger with 180 degree stereo phase.", "Stereo sources.", "Wide, swirling sweep.", "Sides move in opposite directions.",
  flanger(manual=2.5, depth=80, rate=0.25, feedback=30, phase=180), routes(("in", "fla", 100), ("fla", "out", 100)), out(dry=-60, wet=-6))
P("Feedback Flanger", F, "Negative feedback for hollow resonance.", "Drums, synths.", "Hollow, metallic sweep.", "Negative feedback emphasises odd harmonics.",
  flanger(manual=3.0, depth=80, rate=0.3, feedback=-70), routes(("in", "fla", 100), ("fla", "out", 100)), out(dry=-60, wet=-8))
P("Metallic Flanger", F, "Short manual delay with high feedback: metallic ringing.", "Sound design.", "Metallic, robotic tone.", "Strong resonance.",
  flanger(manual=0.6, depth=50, rate=0.08, feedback=85), routes(("in", "fla", 100), ("fla", "out", 100)), out(dry=-60, wet=-10))
P("Vocal Flanger", F, "Light flanger voiced for vocals.", "Vocal effects.", "Moving vocal colour.", "Comb filtering affects intelligibility at high depth.",
  flanger(manual=1.8, depth=60, rate=0.18, feedback=20, mix=60), routes(("in", "fla", 100), ("fla", "out", 100)), out(dry=-60, wet=-5))
P("Synth Flanger", F, "Tempo-free fast flanger for synths.", "Synth leads, arps.", "Fast animated sweep.", "Fast modulation.",
  flanger(manual=2.0, depth=90, rate=1.2, feedback=55), routes(("in", "fla", 100), ("fla", "out", 100)), out(dry=-60, wet=-7))
P("Diffused Flanger", F, "Flanger followed by allpass diffusion.", "Pads, textures.", "Softer, smeared sweep.", "Diffusion blurs transients.",
  flanger(manual=3.0, depth=80, rate=0.2, feedback=45), diffuser(70, 6, 15), routes(("in", "fla", 100), ("fla", "dif", 100), ("dif", "out", 100)), out(dry=-60, wet=-6))

HY = "Hybrid & Integrated"
P("Chorus Reverb", HY, "Hall tail through a chorus.", "Pads, guitars, vocals.", "Lush, moving reverb.", "Chorus detunes the tail.",
  space("hall", 60, 2.5, pre=25), chorus(voices=3, depth=2.5, rate=0.3), routes(("in", "er", 80), ("in", "late", 100), ("er", "out", 80), ("late", "cho", 80), ("late", "out", 60), ("cho", "out", 70)), out(wet=-10))
P("Flanger Reverb", HY, "Plate tail through a slow flanger.", "Synths, guitars.", "Sweeping reverb tail.", "Comb filtering on the tail.",
  space("plate", 60, 2.5, pre=20), flanger(manual=3.0, depth=70, rate=0.1, feedback=35, mix=70), routes(("in", "late", 100), ("late", "fla", 80), ("late", "out", 50), ("fla", "out", 70)), out(wet=-10))
P("Delay Reverb", HY, "Delay repeats feeding a hall.", "Vocals, leads.", "Echoes that dissolve into space.", "Delay follows the host tempo.",
  space("hall", 65, 2.6, pre=15), delay("1/4", feedback=40, lowcut=200, highcut=6000), routes(("in", "er", 60), ("in", "late", 60), ("in", "dly", 100), ("dly", "late", 70), ("er", "out", 60), ("dly", "out", 60), ("late", "out", 100)), out(wet=-10))
P("Ping Pong Reverb", HY, "Ping-pong bounces feeding a stereo hall.", "Vocals, synths.", "Wide bouncing space.", "Wide image.",
  space("hall", 65, 2.4, pre=15), pingpong("1/8D", feedback=45), routes(("in", "late", 60), ("in", "pp", 100), ("pp", "late", 60), ("pp", "out", 60), ("late", "out", 100)), out(wet=-10, width=130))
P("Modulated Hall", HY, "Hall with deep internal modulation and a chorus on the tail.", "Piano, strings, pads.", "Very smooth, moving hall.", "Modulation is clearly audible on sustained notes.",
  space("hall", 70, 3.0, pre=25, modulation=80, rate=0.4), chorus(voices=2, depth=1.5, rate=0.2, randomness=50),
  routes(("in", "er", 80), ("in", "late", 100), ("er", "out", 80), ("late", "cho", 60), ("late", "out", 80), ("cho", "out", 50)), out(wet=-10))
P("Infinite Delay Reverb", HY, "Long feedback delay into a very long hall.", "Ambient guitars.", "Endless echoing space.", "Long tails accumulate.",
  space("hall", 85, 8.0, pre=20, lines=32), delay("1/4D", feedback=70, lowcut=250, highcut=4000), routes(("in", "dly", 100), ("in", "late", 60), ("dly", "late", 70), ("dly", "out", 40), ("late", "out", 100)), out(dry=-2, wet=-11))
P("Spatial Chorus", HY, "Chorus on the early reflections only.", "Guitars, keys.", "Wide, moving early field with a clean tail.", "Effect concentrated on the early field.",
  space("room", 50, 1.2, pre=10), chorus(voices=3, depth=2.0, rate=0.5), routes(("in", "er", 100), ("in", "late", 80), ("er", "cho", 100), ("cho", "out", 80), ("late", "out", 80)), out(wet=-10, width=130))
P("Flanged Reflections", HY, "Early reflections through a flanger into the tail (scenario E).", "Drums, guitars.", "Metallic, moving reflections.", "Comb filtering on reflections.",
  space("room", 55, 1.6, pre=8, early=2), flanger(manual=2.5, depth=80, rate=0.2, feedback=35), routes(("in", "er", 100), ("er", "fla", 100), ("fla", "late", 70), ("fla", "out", 70), ("late", "out", 80)), out(wet=-10))
P("Ambient Feedback", HY, "Ping-pong and hall in a guaranteed-stable feedback loop.", "Ambient textures.", "Self-reinforcing ambience that still decays.", "Small loop sends by design (stability margin shown in the graph view).",
  space("hall", 70, 3.5, pre=20), pingpong("1/4", feedback=45, lowcut=250, highcut=5000), routes(("in", "late", 80), ("in", "pp", 60), ("pp", "late", 27), ("late", "pp", 5), ("pp", "out", 40), ("late", "out", 100)), out(wet=-11))
P("Rhythmic Space", HY, "Multi-tap delay into ping-pong into a room (scenario C).", "Drums, percussion.", "Rhythmic, spatial pattern.", "Taps follow the delay time.",
  space("room", 60, 1.4, pre=5), delay("1/4", feedback=15, mode="Multi-Tap", taps=(50, 40, 40, 30)), pingpong("1/8", feedback=35),
  routes(("in", "dly", 100), ("dly", "pp", 70), ("pp", "late", 50), ("dly", "out", 40), ("pp", "out", 50), ("late", "out", 70)), out(wet=-10))
P("Complex Stereo Space", HY, "Diffuser, chorus and hall in parallel and series.", "Stereo pads and synths.", "Rich, complex stereo field.", "Dense routing increases CPU.",
  space("hall", 75, 3.0, pre=25, spread=90), chorus(voices=4, depth=2.0, rate=0.3), diffuser(70, 6, 25),
  routes(("in", "dif", 100), ("dif", "late", 80), ("in", "cho", 60), ("cho", "late", 40), ("late", "out", 100), ("cho", "out", 40), ("dif", "out", 20)), out(wet=-10, width=150))

I = "Instruments"
P("Acoustic Guitar", I, "Warm medium room for acoustic guitar.", "Acoustic guitar.", "Natural, warm guitar space.", "Neutral room.",
  space("room", 45, 0.9, low=1.1, high=0.6, pre=10, damping=8000), REVERB, out(wet=-12, lowcut=150, highcut=10000))
P("Electric Guitar", I, "Plate with slight pre-delay for electric guitar.", "Electric guitars.", "Guitar sits in its own space.", "Moderate width.",
  space("plate", 45, 1.3, pre=20), TAIL_ONLY, out(wet=-12, lowcut=200, highcut=8000))
P("Bass", I, "Very short, low-cut ambience for bass.", "Bass guitar, synth bass.", "A hint of space without mud.", "Low end is kept dry by the wet low cut.",
  space("ambience", 30, 0.3, low=0.6, high=0.6, pre=2), REVERB, out(wet=-16, width=60, lowcut=250, highcut=6000))
P("Piano", I, "Concert hall voiced for piano.", "Acoustic piano.", "Rich, natural piano hall.", "Low modulation to keep the pitch stable.",
  space("hall", 60, 2.2, low=1.15, high=0.55, pre=20, modulation=8), REVERB, out(wet=-12, lowcut=80, highcut=10000))
P("Electric Piano", I, "Chorused plate for electric piano.", "Electric piano.", "Vintage keys shimmer.", "Chorus is part of the sound.",
  space("plate", 50, 1.8, pre=15), chorus(voices=2, depth=2.0, rate=0.6), routes(("in", "cho", 100), ("in", "late", 70), ("cho", "late", 30), ("cho", "out", 60), ("late", "out", 80)), out(dry=0, wet=-8))
P("Synth Lead", I, "Delay plus plate for synth leads.", "Mono synth leads.", "Lead with rhythmic depth.", "Delay follows host tempo.",
  space("plate", 45, 1.4, pre=20), delay("1/8D", feedback=35, lowcut=200, highcut=7000), routes(("in", "late", 70), ("in", "dly", 70), ("dly", "late", 30), ("dly", "out", 60), ("late", "out", 80)), out(wet=-10))
P("Synth Pad", I, "Long modulated hall for pads.", "Synth pads.", "Wide, smooth pad space.", "Long tail.",
  space("hall", 80, 4.0, pre=20, modulation=50), TAIL_ONLY, out(wet=-10, width=140, lowcut=150, highcut=10000))
P("Strings", I, "Concert hall for strings.", "String sections.", "Lush orchestral space.", "Medium-long decay.",
  space("hall", 70, 2.5, low=1.2, high=0.5, pre=25, early=-1), REVERB, out(wet=-11, lowcut=80, highcut=9000))
P("Brass", I, "Hall with darker highs for brass.", "Brass sections.", "Big brass hall without harshness.", "Damped top end.",
  space("hall", 65, 2.2, low=1.15, high=0.45, pre=20, highCross=3000), REVERB, out(wet=-11, lowcut=80, highcut=7500))
P("Kick", I, "Tiny room for kick drums.", "Kick drum.", "Short room punch.", "Very short.",
  space("room", 25, 0.25, low=0.7, high=0.6, pre=0, early=2), REVERB, out(wet=-16, lowcut=60, highcut=5000))
P("Snare", I, "Bright room-plate for snares.", "Snare drum.", "Snare crack with room.", "Bright.",
  space("room", 40, 0.9, low=0.8, high=0.85, pre=0, early=1, damping=14000), REVERB, out(wet=-10, lowcut=250, highcut=12000))
P("Toms", I, "Medium room for toms.", "Toms.", "Full, resonant toms.", "Medium room.",
  space("room", 50, 0.8, low=1.0, high=0.6, pre=2), REVERB, out(wet=-12, lowcut=80, highcut=8000))
P("Overheads", I, "Wide natural room for overheads.", "Drum overheads.", "Open, natural kit image.", "Wide.",
  space("room", 60, 1.0, pre=4, spread=80), REVERB, out(wet=-14, width=120, lowcut=200, highcut=13000))
P("Percussion", I, "Bright ambience for percussion.", "Hand percussion.", "Lively, sparkling percussion.", "Bright.",
  space("ambience", 45, 0.6, low=0.8, high=0.9, pre=3, early=2), REVERB, out(wet=-12, lowcut=250, highcut=14000))
P("Drum Bus", I, "Short dense room for the drum bus.", "Drum bus.", "Glue and size for the whole kit.", "Short decay keeps the groove tight.",
  space("room", 50, 0.6, pre=2, early=1, diffusion=85), REVERB, out(dry=0, wet=-16, lowcut=200, highcut=10000))
P("Instrument Bus", I, "Neutral small hall for instrument groups.", "Instrument buses.", "Cohesive shared space.", "Neutral.",
  space("hall", 40, 1.4, pre=15), REVERB, out(wet=-16, lowcut=150, highcut=10000))

M = "Mastering & Bus"
P("Subtle Room", M, "Barely audible room for a full mix.", "Mix bus.", "A touch of cohesion.", "Very subtle.",
  space("room", 40, 0.6, pre=5), REVERB, out(wet=-24, lowcut=250, highcut=9000))
P("Stereo Ambience", M, "Wide ambience at low level.", "Mix bus, stems.", "Slightly wider, more open mix.", "Check mono compatibility.",
  space("ambience", 50, 0.4, spread=90), REVERB, out(wet=-24, width=130, lowcut=300, highcut=10000))
P("Gentle Plate", M, "Low-level plate for glue.", "Mix bus, vocal bus.", "Gentle glue and sheen.", "Subtle.",
  space("plate", 45, 1.2, pre=15), TAIL_ONLY, out(wet=-26, lowcut=300, highcut=10000))
P("Wide Hall", M, "Low-level wide hall for stems.", "Orchestral or ambient stems.", "Depth and width.", "Long tail at low level.",
  space("hall", 65, 2.0, pre=20, spread=90), REVERB, out(wet=-24, width=130, lowcut=200, highcut=9000))
P("Low Density Space", M, "Eco density ambience for subtle depth.", "Mix bus.", "Transparent depth.", "Lower density: very low level recommended.",
  space("room", 40, 0.7, lines=8, diffusion=50), REVERB, out(wet=-26, lowcut=250, highcut=9000))
P("Controlled Tail", M, "Short tail with strong low and high damping.", "Mix bus.", "Space without mud or harshness.", "Restrained by design.",
  space("room", 45, 0.8, low=0.7, high=0.5, pre=10, highCross=3500), REVERB, out(wet=-22, lowcut=300, highcut=8000))
P("Soft High End", M, "Dark ambience that softens the top.", "Bright mixes.", "Smoother top end.", "Dark.",
  space("ambience", 40, 0.5, high=0.4, damping=5000, highCross=2500), REVERB, out(wet=-22, lowcut=250, highcut=6000))
P("Transparent Space", M, "Neutral, very short space.", "Mix bus.", "Transparent depth.", "Minimal effect.",
  space("ambience", 35, 0.3, pre=3), REVERB, out(wet=-26, lowcut=250, highcut=12000))
P("Minimal Stereo Enhancement", M, "Early reflections only, wide, at low level.", "Mix bus, mono-ish stems.", "Subtle width.", "Monitor mono compatibility.",
  space("ambience", 40, 0.2, early=0, spread=100), EARLY_ONLY, out(wet=-24, width=140, lowcut=300, highcut=12000))

X = "Experimental"
P("Metallic Space", X, "Short dense lines with high feedback flanger: metallic room.", "Sound design.", "Metallic, ringing space.", "Strong resonances.",
  space("plate", 20, 2.5, diffusion=30, modulation=0, lines=8), flanger(manual=0.8, depth=30, rate=0.05, feedback=80),
  routes(("in", "late", 100), ("late", "fla", 80), ("fla", "out", 80), ("late", "out", 40)), out(wet=-12))
P("Alien Environment", X, "Sample-and-hold chorus into a modulated cathedral.", "Sound design, sci-fi.", "Unpredictable, alien ambience.", "Random movement is reproducible but irregular.",
  space("cathedral", 80, 6.0, modulation=100, rate=2.0, lines=32), chorus(voices=4, depth=6.0, rate=1.5, shape="Sample & Hold", randomness=80),
  routes(("in", "cho", 100), ("cho", "late", 80), ("late", "out", 100), ("cho", "out", 30)), out(wet=-10, width=150))
P("Glitch Reverb", X, "Short ping-pong bursts through a stepped chorus into a plate.", "Electronic music.", "Stuttering, glitchy space.", "Irregular by design.",
  space("plate", 40, 1.2), pingpong("1/32", feedback=60, stages=3, asym=40), chorus(voices=2, depth=4.0, rate=6.0, shape="Sample & Hold", randomness=60),
  routes(("in", "pp", 100), ("pp", "cho", 80), ("cho", "late", 60), ("cho", "out", 60), ("late", "out", 60)), out(wet=-10))
P("Chaotic Feedback", X, "Delay, chorus and tail in a loop with the Cycle Guard as a safety net.", "Sound design.", "Self-feeding, unstable-sounding texture.", "Stability is NOT guaranteed (shown in the graph view); the Cycle Guard limits the loop.",
  space("hall", 70, 6.0, lines=32), delay("1/8D", feedback=70, drive=40), chorus(voices=3, depth=3.0, rate=0.7),
  routes(("in", "dly", 100), ("dly", "late", 60), ("late", "cho", 60), ("cho", "dly", 40), ("late", "out", 80), ("dly", "out", 40)), out(dry=-6, wet=-14))
P("Infinite Modulation", X, "Frozen tail through a slow chorus: endless moving drone.", "Drones, sound design.", "Endless, evolving drone.", "Freeze mutes new input.",
  space("hall", 80, 10.0, modulation=80, rate=0.2, freeze=True), chorus(voices=4, depth=3.5, rate=0.15, randomness=60),
  routes(("in", "late", 100), ("late", "cho", 100), ("cho", "out", 80), ("late", "out", 40)), out(dry=-60, wet=-8, width=150))
P("Experimental Stereo", X, "Asymmetric four-stage ping-pong into a wide diffuser.", "Stereo experiments.", "Unusual stereo movement.", "Check mono compatibility.",
  pingpong("1/16T", feedback=60, stages=4, asym=45, width=100), diffuser(60, 5, 35),
  routes(("in", "pp", 100), ("pp", "dif", 80), ("dif", "out", 80), ("pp", "out", 40)), out(wet=-10, width=180))
P("Synthetic Environment", X, "Eco-density hall with zero diffusion: deliberately artificial.", "Lo-fi, sound design.", "Grainy, artificial reverb.", "Intentionally sparse and grainy.",
  space("hall", 50, 2.5, diffusion=0, modulation=0, lines=8), TAIL_ONLY, out(wet=-12))
P("Comb Resonator Space", X, "Flanger with extreme feedback before a short room: tuned comb resonance.", "Percussion, sound design.", "Pitched, resonant space.", "Very resonant.",
  space("room", 30, 0.8), flanger(manual=1.2, depth=0, rate=0.01, feedback=92, mix=100),
  routes(("in", "fla", 100), ("fla", "er", 60), ("fla", "late", 60), ("er", "out", 60), ("late", "out", 60)), out(dry=-60, wet=-14))
P("Diffusion Cascade", X, "Delay into two diffusion stages into a long tail: smeared echo cascade.", "Pads, ambient.", "Cascading smeared echoes.", "Echoes lose all definition.",
  space("hall", 75, 4.0, diffusion=100), delay("1/4", feedback=55, diffusion=60), diffuser(85, 8, 45),
  routes(("in", "dly", 100), ("dly", "dif", 100), ("dif", "late", 80), ("late", "out", 100), ("dif", "out", 25)), out(wet=-11))

# --- v0.2: convolution and hybrid (built-in synthetic IRs only) -----------------------------------
P("Velvet Room", R, "Convolution with the built-in Velvet Room IR: a dense, static small room with discrete early reflections.",
  "Drums, guitars, dry vocals.", "Natural small-room ambience with an exactly repeatable decay.",
  "Static (no modulation). The IR is synthetic velvet noise, not a recording of a real room.",
  conv("Velvet Room", pre=5, lowcut=60), CONV_ONLY, out(wet=-12))
P("Velvet Concert Hall", H, "Full convolution with the built-in Velvet Hall IR (2.6 s mid-band decay, darker highs).",
  "Orchestral, piano, choir.", "Large, smooth hall with a fixed early pattern and exponential band decays.",
  "Static IR: the decay is set by the IR (shorten it with IR Length, or use a Hybrid preset to change it freely).",
  conv("Velvet Hall", pre=20, lowcut=50), CONV_ONLY, out(wet=-13))
P("Velvet Cathedral", H, "Full convolution with the built-in Velvet Cathedral IR: 6 s mid-band decay, 10 s long.",
  "Choir, organ, slow pads.", "Vast, dense space with a very long exponential tail.",
  "The longest built-in IR (the heaviest convolution); long tails mask fast passages.",
  conv("Velvet Cathedral", pre=30), CONV_ONLY, out(wet=-15, lowcut=40))
P("Velvet Plate", PL, "Convolution with the built-in Velvet Plate IR: dense from the first millisecond, bright 2 s decay.",
  "Vocals, snare, synths.", "Plate-like dense tail without the modulation of the algorithmic plate.",
  "A synthetic plate character, not a model of a physical plate.",
  conv("Velvet Plate", pre=25, lowcut=150, highcut=14000), CONV_ONLY, out(wet=-14))
P("Dark Velvet Chamber", C, "Convolution with the Dark Velvet Chamber IR: early reflections and highs that die away in 0.6 s.",
  "Vocals, strings, mellow drums.", "Warm, dark chamber.", "Static IR (no modulation).",
  conv("Dark Velvet Chamber", pre=12, lowcut=80), CONV_ONLY, out(wet=-12))
P("Velvet Vocal Plate", V, "Velvet Plate IR with 40 ms pre-delay and band limits that keep consonants clear.",
  "Lead vocals.", "Dense, even plate behind the voice.", "No modulation: sustained notes do not shimmer.",
  conv("Velvet Plate", pre=40, lowcut=220, highcut=9000), CONV_ONLY, out(wet=-15))
P("Hybrid Vocal Hall", V, "Hybrid: the first 80 ms of the Velvet Hall IR, then an algorithmic tail matched to the IR and shortened to 85 %.",
  "Ballads, pop vocals.", "Hall depth with a tail that can be trimmed in real time (Hybrid Decay, Hybrid Tail Level).",
  "The matched tail follows the IR's band decays and level, not its exact fine structure.",
  conv("Velvet Hall", mode="Hybrid", pre=35, lowcut=180, highcut=10000, split=80, tail_decay=0.85), CONV_ONLY, out(wet=-14))
P("Hybrid Cathedral", HY, "Hybrid: 120 ms of the Velvet Cathedral IR handing over to a matched, gently modulated algorithmic tail.",
  "Pads, choir, ambient guitars.", "A very large space whose tail moves slightly instead of repeating a fixed recording.",
  "Matching is done in three bands; IRs that do not decay exponentially match less closely at the split.",
  conv("Velvet Cathedral", mode="Hybrid", pre=25, split=120), CONV_ONLY, out(wet=-14))
P("Hybrid Extended Hall", HY, "Hybrid: Velvet Hall early field with the matched tail stretched to twice the IR's decay time.",
  "Slow pads, cinematic beds.", "A hall that keeps the IR's early character but decays twice as long.",
  "Stretching beyond the IR changes the space; the early part stays fixed.",
  conv("Velvet Hall", mode="Hybrid", split=100, tail_decay=2.0), CONV_ONLY, out(wet=-15))
P("Convolution Into Tail", HY, "Velvet Room convolution feeding the algorithmic hall tail (routing preset Convolution Into Tail).",
  "Drums, piano.", "A small-room early field extended by a long algorithmic tail.",
  "Two reverbs in series: lower the wet level when both are long.",
  space("hall", 70, 2.2, low=1.1, high=0.55, pre=10), conv("Velvet Room"),
  routes(("in", "conv", 100), ("conv", "late", 30), ("in", "late", 20), ("conv", "out", 100), ("late", "out", 60)), out(wet=-12))
P("Gated Snare Room", I, "Gated Room IR: a dense reverb cut off at 320 ms (the gated drum sound, from a synthetic IR).",
  "Snare, toms, claps.", "A big room that ends abruptly.",
  "The gate is part of the IR: it does not follow the input level like a noise gate.",
  conv("Gated Room", lowcut=150, highcut=12000), CONV_ONLY, out(wet=-10))
P("Gated Hall Drums", I, "Gated Hall IR: a wide 600 ms gated space.", "Drum bus, toms.", "Huge but tight drum space.",
  "Fixed gate time (600 ms) regardless of tempo.", conv("Gated Hall", lowcut=120), CONV_ONLY, out(wet=-11))
P("Nonlinear Drum Burst", I, "Nonlinear Burst IR: rising, then linearly falling envelope over 450 ms.", "Snare, percussion.",
  "An explosive, unnatural reverb burst.", "Deliberately unnatural.", conv("Nonlinear Burst", lowcut=150), CONV_ONLY, out(wet=-11))
P("Reverse Swell", A, "Reverse Swell IR: the reverb energy rises for about 2 s, then stops (reverse-reverb effect).",
  "Vocals, guitars, transitions.", "A swell that follows each note and cuts off.",
  "Real-time processing is causal: the swell follows the note instead of leading into it (no look-ahead).",
  conv("Reverse Swell", lowcut=120), CONV_ONLY, out(dry=-6, wet=-10))
P("Reverse Long", A, "Reverse Long IR: a 4.5 s rising swell.", "Pads, sound design, transitions.", "Slow, dramatic reverse build-up.",
  "Causal: the swell follows the input; very long build-up.", conv("Reverse Long", lowcut=100), CONV_ONLY, out(dry=-6, wet=-12))
P("Bloom Pad", A, "Bloom Space IR: a slow 0.4 s attack into a 4 s decay.", "Pads, ambient guitars.",
  "A soft bloom with no hard reflections.", "The bloom attack smears transients.",
  conv("Bloom Space", width=140, lowcut=80), CONV_ONLY, out(wet=-11))
P("Sparse Grain Space", X, "Sparse Grain IR: velvet noise at only 300 pulses per second, so individual grains are audible.",
  "Sound design, percussion.", "A granular, crackling reverb.", "Intentionally grainy: unsuitable for natural spaces.",
  conv("Sparse Grain"), CONV_ONLY, out(wet=-12))
P("Reversed Cathedral", X, "Velvet Cathedral IR played backwards and cut to 60 % of its length.", "Sound design, transitions.",
  "A massive reverse swell.", "Causal processing: the swell follows the input; long build-up.",
  conv("Velvet Cathedral", reverse=True, length=60), CONV_ONLY, out(dry=-6, wet=-14))
P("Convolution Glue Room", M, "Velvet Room IR cut to 40 % with a 200 Hz low cut, at a very low level.", "Mix bus, drum bus.",
  "Subtle shared ambience.", "Keep it low: a static room on a whole mix is easily audible.",
  conv("Velvet Room", length=40, lowcut=200, highcut=12000), CONV_ONLY, out(wet=-24))
# --- v0.3: EQ system and intelligent controls (docs/EQ.md, docs/SMART.md) ----------------------------
DLY_ONLY = routes(("in", "dly", 100), ("dly", "out", 100))
PP_ONLY = routes(("in", "pp", 100), ("pp", "out", 100))
CHO_ONLY = routes(("in", "cho", 100), ("cho", "out", 100))
FLA_ONLY = routes(("in", "fla", 100), ("fla", "out", 100))

P("Clear Vocal Plate", V, "Plate whose feed is de-essed and whose low-mids are kept from building up.", "Lead vocals with strong sibilants.",
  "A smooth plate behind the voice with no hissing esses and no boxy bloom.", "De-essing acts only on what feeds the plate: the dry voice keeps its own sibilants.",
  space("plate", 50, 1.6, low=1.0, high=0.8, pre=35, diffusion=85, modulation=25, highCross=6000), TAIL_ONLY,
  clarity(deess=9, deess_freq=5500, mud=4, mud_freq=320), out(wet=-12, lowcut=180, highcut=14000))
P("Ducked Vocal Hall", V, "Hall whose late field ducks while the singer sings and blooms in the gaps.", "Lead vocals in busy arrangements.",
  "Words stay clear; the hall opens up at the end of each phrase.", "Ducking follows the input level: adjust the threshold to the track.",
  space("hall", 70, 2.8, low=1.1, high=0.55, pre=40, diffusion=80, modulation=30), REVERB,
  duck(9, thresh=-30, attack=5, hold=80, release=350, target="Late"), out(wet=-12, lowcut=180, highcut=9500))
P("Vocal Clarity Room", V, "Room fed through an input EQ that removes rumble and boxiness before the reverb.", "Vocals recorded in untreated rooms.",
  "Room tone without low-mid mud.", "The input EQ shapes only what enters the effects, not the dry voice.",
  space("room", 45, 0.9, low=1.0, high=0.6, pre=15), REVERB, eq("in", band(1, "Low Cut 24", 160), band(3, "Bell", 350, -4, 1.2)),
  clarity(mud=3), out(wet=-12, highcut=10000))
P("Air Plate", V, "Plate with a high-shelf lift on the tail and a de-esser on its feed, so the air does not hiss.", "Breathy pop vocals.",
  "Open, airy top end around the voice.", "The shelf lifts noise and breaths in the tail as well.",
  space("plate", 45, 1.8, low=1.0, high=0.9, pre=40, diffusion=85), TAIL_ONLY, eq("late", band(7, "High Shelf", 8000, 4)),
  clarity(deess=8, deess_freq=6500), out(wet=-14, lowcut=250))
P("Rap Vocal Space", V, "Short, tight ambience that ducks while the rapper speaks.", "Rap and fast spoken vocals.",
  "Depth between lines without blurring fast words.", "Very short by design: no audible tail.",
  space("ambience", 35, 0.5, pre=8), REVERB, duck(8, thresh=-28, attack=2, hold=30, release=200, target="Wet"),
  clarity(deess=6), out(wet=-13, lowcut=220, highcut=9000))
P("Dark Decay Vocal Hall", V, "Hall whose highs decay faster than its mids (decay EQ), so the tail darkens as it fades.", "Ballad vocals.",
  "A bright start that mellows naturally, without a dull static EQ.", "Darkening is gradual: the first reflections stay bright.",
  space("hall", 65, 2.4, low=1.0, high=1.0, pre=35), REVERB, decay_eq({4000: 0.6, 8000: 0.45, 16000: 0.35}),
  out(wet=-13, lowcut=180))
P("Sibilance-Safe Bright Plate", V, "Bright plate with strong de-essing on its feed.", "Bright pop vocals.",
  "Shine without esses splashing into the reverb.", "Strong settings can dull bright consonants in the tail.",
  space("plate", 50, 1.5, low=0.9, high=0.95, pre=45, highCross=6500), TAIL_ONLY, clarity(deess=12, deess_freq=5000),
  eq("late", band(7, "High Shelf", 6000, 3)), out(wet=-13, lowcut=250, highcut=16000))
P("Ballad Hall Guarded", V, "Long hall with a transient guard, so plosives and hard attacks do not splash into the tail.", "Slow vocals, piano ballads.",
  "Long smooth tail that does not flare on 'p' and 'b' sounds.", "The guard softens the attack of the reverb, not of the dry voice.",
  space("hall", 80, 3.5, low=1.15, high=0.5, pre=50), REVERB, guard(6, sensitivity=55, recovery=90), clarity(deess=6),
  out(wet=-14, lowcut=180, highcut=9000))

P("Live Vocal Ducked Slap", S, "Room with a quiet sixteenth-note slap, both ducked under the singing.", "Live and rock vocals.",
  "Slap and room fill the gaps, not the words.", "The slap is synced to the host tempo.",
  space("room", 40, 0.8, pre=10), delay("1/16", feedback=10, lowcut=250, highcut=4500),
  routes(("in", "er", 100), ("in", "late", 100), ("er", "late", 15), ("er", "out", 100), ("late", "out", 100), ("in", "dly", 100), ("dly", "out", 70)),
  duck(6, thresh=-30, target="Wet"), out(wet=-12))
P("Choir Clarity Hall", S, "Large hall with the low-mid tamer, so dense choir chords do not muddy the tail.", "Choirs, vocal groups.",
  "Big hall with clear harmonies.", "The tamer reacts to the tail's own balance: a very bass-heavy choir is cut more.",
  space("hall", 85, 3.2, low=1.1, high=0.55, pre=30, modulation=25), REVERB, clarity(mud=5, mud_freq=250),
  out(wet=-11, lowcut=120, highcut=9000))
P("Spoken Word Room", S, "Small natural room with an input low cut and sibilance control.", "Podcasts, voice-over, audiobooks.",
  "A believable room around the voice without rumble or hiss.", "Subtle by design.",
  space("room", 30, 0.45, pre=6), REVERB, eq("in", band(1, "Low Cut 24", 120)), clarity(deess=6),
  out(wet=-16, lowcut=200, highcut=9000))
P("Musical Theatre Hall", S, "Stage hall whose late field ducks under the lyrics.", "Musical theatre and cabaret vocals.",
  "Lyrics stay clear while the hall blooms between lines.", "Late-only ducking keeps the early sense of the stage.",
  space("hall", 75, 2.2, pre=35), REVERB, duck(6, thresh=-32, release=450, target="Late"), out(wet=-12, lowcut=160, highcut=10000))

P("Drum Room Guarded", R, "Drum room with a transient guard: hits enter the room softer, the room tone stays.", "Drum kits, percussion.",
  "Punchy drums with a room that does not splash on every hit.", "Stronger guard settings make the room less audible on hits.",
  space("room", 50, 0.9, pre=5, diffusion=70), REVERB, guard(9, sensitivity=60, recovery=70), out(wet=-10, lowcut=120, highcut=10000))
P("Tight Room No Boxiness", R, "Room with a static cut at 400 Hz on the tail and adaptive damping on the low-mids.", "Any source in a small room.",
  "Room ambience without the cardboard-box tone.", "Removes some warmth along with the boxiness.",
  space("room", 35, 0.7), REVERB, eq("late", band(3, "Bell", 400, -4, 1.4)), damping(5, freq=450, q=1.2), out(wet=-12, lowcut=150))
P("Wooden Room Warm Decay", R, "Room whose 125-250 Hz octaves ring longer (decay EQ).", "Acoustic instruments, vocals.",
  "Warm bloom in the low mids, like a wooden room.", "Longer low mids can crowd a dense mix.",
  space("room", 55, 1.1, low=1.0, high=0.6), REVERB, decay_eq({125: 1.4, 250: 1.3}), out(wet=-12, lowcut=80, highcut=9000))

P("Dark Tail Hall", H, "Hall whose decay shortens step by step above 2 kHz (decay EQ).", "Orchestral and acoustic sources.",
  "A natural hall tail that darkens as it fades.", "Darkening is in the decay, not in the level: the onset stays bright.",
  space("hall", 75, 3.0, low=1.0, high=1.0, pre=40), REVERB, decay_eq({2000: 0.85, 4000: 0.65, 8000: 0.45, 16000: 0.3}),
  out(wet=-12, lowcut=120))
P("Bright Tail Hall", H, "Hall whose highs last as long as its mids while the lows decay faster.", "Strings, synths, airy vocals.",
  "An open, shimmering tail without boom.", "Bright tails emphasise sibilance: consider the clarity de-esser.",
  space("hall", 70, 2.6, low=1.0, high=1.0, pre=30), REVERB, decay_eq({31.5: 0.5, 63: 0.6, 125: 0.8, 4000: 1.1, 8000: 1.1}),
  out(wet=-12, lowcut=100))
P("Concert Hall Bass Bloom", H, "Large hall whose lowest octaves ring longer (decay EQ).", "Orchestras, organ, cinematic scores.",
  "Rich low-end bloom typical of large concert halls.", "Long lows need room in the mix.",
  space("hall", 85, 2.4, low=1.0, high=0.6, pre=35), REVERB, decay_eq({63: 1.5, 125: 1.4, 250: 1.2}), out(wet=-12, lowcut=40, highcut=10000))
P("Clean Low Hall", H, "Hall with an input low cut and a decay EQ that shortens everything below 125 Hz.", "Full arrangements, bass-heavy sources.",
  "A big hall that never rumbles.", "Less low-end weight than a natural hall.",
  space("hall", 70, 2.5, low=1.0, high=0.6), REVERB, eq("in", band(1, "Low Cut 24", 90)),
  decay_eq({31.5: 0.5, 63: 0.6, 125: 0.8}), out(wet=-12, highcut=10000))

P("Steel Plate Tamed", PL, "Bright plate with adaptive damping around 3.5 kHz that tames ringing only when it builds up.", "Snare, vocals, guitars.",
  "Brilliant plate without harsh ring.", "Damping reacts to the tail's balance: very bright sources are cut more often.",
  space("plate", 55, 2.2, low=1.0, high=0.95, diffusion=80, highCross=7000), TAIL_ONLY, damping(6, freq=3500, q=1.5, sensitivity=60),
  out(wet=-12, lowcut=200))
P("Plate Short Lows", PL, "Plate whose low octaves decay quickly (decay EQ).", "Dense mixes, vocals, keys.",
  "Plate sheen without low-end wash.", "Thin on bass-heavy sources by design.",
  space("plate", 50, 1.8, low=1.0, high=0.7), TAIL_ONLY, decay_eq({31.5: 0.4, 63: 0.45, 125: 0.6, 250: 0.8}), out(wet=-12, lowcut=60))
P("Drum Plate Guarded", PL, "Snare plate with a transient guard: the hit feeds the plate softer, the tail stays.", "Snare, toms, claps.",
  "Plate tail without a splashy front.", "The guard reduces the reverb of the attack, not the attack itself.",
  space("plate", 45, 1.4, low=1.0, high=0.7, pre=10), TAIL_ONLY, guard(8, sensitivity=55, recovery=60), out(wet=-10, lowcut=200, highcut=11000))

P("Vocal Chamber Clarity", C, "Chamber with clarity de-essing and low-mid taming.", "Vocals, spoken word.",
  "A dense chamber that keeps consonants clean.", "Clarity stages act on the reverb only.",
  space("chamber", 50, 1.4, pre=25), REVERB, clarity(deess=7, mud=3), out(wet=-12, lowcut=180, highcut=10000))
P("Chamber Mid Focus", C, "Chamber shaped by a 10-band graphic EQ on the wet: thin lows, focused mids, soft top.", "Guitars, keys, backing vocals.",
  "A chamber that sits behind the source in the mids.", "Strong shaping: not a neutral chamber.",
  space("chamber", 55, 1.5, pre=20), REVERB, geq("out", 10, {31.5: -60, 63: -40, 125: -15, 1000: 20, 2000: 25, 8000: -30, 16000: -50}),
  out(wet=-12))

P("Frozen Still Pad", A, "Frozen hall tail with the delay-line modulation held as well: a static drone without pitch drift.", "Pads, drones, sound design.",
  "An infinite, motionless sustain of whatever was playing when frozen.", "Frozen means no decay: switch Freeze off to release it.",
  space("hall", 90, 8.0, low=1.1, high=0.6, modulation=40, freeze=True), TAIL_ONLY, out(dry=-60, wet=-6, width=130, lowcut=100, highcut=10000),
  freezeMod=True)
P("Glacier Decay", A, "Very long cathedral whose highs outlast the lows (decay EQ).", "Ambient pads, piano, textures.",
  "A cold, glistening tail that keeps its air.", "Long bright tails accumulate: keep the wet level low on busy material.",
  space("cathedral", 95, 9.0, low=1.0, high=0.8, modulation=45, lines=32), REVERB, decay_eq({31.5: 0.6, 63: 0.7, 4000: 1.3, 8000: 1.4, 16000: 1.2}),
  out(wet=-10, lowcut=120))
P("Cinematic Swell Ducked", A, "Huge space ducked by the input, so it swells after each phrase.", "Cinematic leads, vocals, solo instruments.",
  "A wash that rises in the silences.", "Ducking depth depends on the input level.",
  space("cathedral", 90, 6.0, modulation=40), REVERB, duck(15, thresh=-35, attack=10, hold=120, release=900, target="Wet"),
  out(wet=-8, lowcut=120))
P("Sidechain Pump Hall", A, "Hall ducked by the sidechain input: feed a kick or a rhythm to make the reverb pump.", "Electronic music, pads, vocals.",
  "Rhythmic pumping of the reverb in time with the key.", "Needs a key on the sidechain input; without one the plug-in input keys the ducking (shown in the Smart panel).",
  space("hall", 75, 3.0), REVERB, duck(12, thresh=-24, attack=1, hold=20, release=180, source="Sidechain", target="Wet"), out(wet=-9))

P("Ducked Vocal Delay", D, "Quarter-note delay ducked by the input on the whole wet bus.", "Vocals, lead instruments.",
  "Repeats appear between phrases, not over them.", "Synced to the host tempo.",
  delay("1/4", feedback=35, lowcut=200, highcut=5000), DLY_ONLY, duck(12, thresh=-30, attack=3, hold=60, release=250, target="Wet"), out(wet=-10))
P("Telephone Delay", D, "Delay whose feedback EQ thins every repeat a little more (low and high shelves cut, mids lifted).", "Vocals, guitars, effects.",
  "Repeats that turn into a distant, narrow-band echo.", "The feedback is limited so the loop always stays stable.",
  delay("1/8D", feedback=45, lowcut=300, highcut=4000), DLY_ONLY,
  eq("fb", band(1, "Low Shelf", 500, -6), band(2, "Bell", 1500, 3, 1.0), band(3, "High Shelf", 3000, -6)), out(wet=-10))
P("Resonant Dub Delay", D, "Dark, driven delay with a feedback EQ peak at 800 Hz that colours every repeat.", "Dub, reggae, snare and vocal throws.",
  "Repeats that resonate more and more as they fade.", "Feedback is capped by the loop's peak gain: the resonance comes from the EQ, not from runaway feedback.",
  delay("1/4D", feedback=75, lowcut=150, highcut=3500, drive=20), DLY_ONLY, eq("fb", band(2, "Bell", 800, 4, 2.0)), out(wet=-11))
P("Darkening Repeats", D, "Delay with a high-shelf cut inside the loop: each repeat is darker than the one before.", "Guitars, synths, vocals.",
  "Natural darkening of the echo trail.", "Long trail at high feedback.",
  delay("1/4", feedback=60, lowcut=100, highcut=12000), DLY_ONLY, eq("fb", band(3, "High Shelf", 2500, -3)), out(wet=-10))
P("Kick-Keyed Delay", D, "Dotted-eighth delay ducked by the sidechain.", "Electronic music: synths and vocals over a kick.",
  "Repeats that breathe with the kick.", "Needs a key on the sidechain input; without one the plug-in input keys the ducking.",
  delay("1/8D", feedback=45), DLY_ONLY, duck(15, thresh=-24, attack=1, hold=30, release=200, source="Sidechain", target="Wet"), out(wet=-9))

P("Ping Pong Ducked", PP, "Eighth-note ping-pong ducked by the input.", "Vocals, leads.",
  "Bouncing repeats in the gaps only.", "Synced to the host tempo.",
  pingpong("1/8", feedback=50), PP_ONLY, duck(12, thresh=-30, release=250, target="Wet"), out(wet=-10))
P("Ping Pong Thinning", PP, "Ping-pong with a low-shelf cut inside the loop: repeats lose their bass as they bounce.", "Full-range sources, keys.",
  "Wide repeats that do not build up low end.", "The first repeat is already slightly thinner.",
  pingpong("1/8D", feedback=55), PP_ONLY, eq("fb", band(1, "Low Shelf", 400, -3)), out(wet=-10))

P("Bass-Safe Chorus", CH, "Chorus whose modulation stops below 200 Hz (modulation EQ).", "Bass guitar, full mixes, synth bass.",
  "Chorus shimmer on top, steady and in-tune low end.", "The split is phase-coherent but the low band is not chorused at all.",
  chorus(voices=3, depth=3.0, rate=0.5), modeq(200, 0), CHO_ONLY, out(dry=0, wet=-4))
P("Steady Low Ensemble", CH, "Six-voice ensemble with a quarter of the modulation below 300 Hz.", "Strings, pads, organs.",
  "Rich ensemble with a stable foundation.", "Strong effect on solo sources.",
  chorus(voices=6, delay_ms=16, spread=12, depth=3.5, rate=0.7, randomness=45, feedback=10), modeq(300, 25), CHO_ONLY,
  out(dry=-2, wet=-3, width=130))
P("Keys Chorus Clean Lows", CH, "Two-voice triangle chorus with little modulation below 250 Hz.", "Electric piano, clavinet, organ.",
  "Classic keys chorus without wobbly bass notes.", "Inspired by classic choruses, not a model of one.",
  chorus(voices=2, delay_ms=11, spread=3, depth=2.8, rate=0.45, shape="Triangle", randomness=5), modeq(250, 20), CHO_ONLY, out(dry=0, wet=-3))

P("Bass-Safe Flanger", F, "Flanger that leaves the band below 250 Hz unflanged.", "Bass, drums, full mixes.",
  "Jet sweep on top, solid low end.", "Comb filtering above the crossover by design.",
  flanger(manual=2.5, depth=80, rate=0.2, feedback=40), modeq(250, 0), FLA_ONLY, out(dry=-60, wet=-6))
P("Drum Bus Flanger", F, "Slow, half-mix flanger with steady lows for drum buses.", "Drum buses, loops.",
  "Movement on cymbals and snare while the kick stays put.", "Through the whole bus: use sparingly.",
  flanger(manual=1.5, depth=70, rate=0.1, feedback=30, mix=60), modeq(150, 10), FLA_ONLY, out(dry=-60, wet=-6))

P("Hybrid Hall Clear", HY, "Velvet Hall IR with a tuned FDN tail, de-essed and kept free of low-mid build-up.", "Vocals, acoustic instruments.",
  "A dense convolution hall that stays clear.", "Clarity stages act on the feed and the wet bus, not on the IR itself.",
  conv("Velvet Hall", mode="Hybrid"), CONV_ONLY, clarity(deess=6, mud=3), out(wet=-11))
P("Delay into Ducked Hall", HY, "Quarter-note delay feeding a hall whose late field ducks under the source.", "Vocals, leads.",
  "Echoes that bloom into a hall in the gaps.", "Synced delay: set the host tempo.",
  space("hall", 70, 2.5), delay("1/4", feedback=30, lowcut=200, highcut=6000),
  routes(("in", "dly", 100), ("dly", "out", 70), ("dly", "late", 60), ("in", "er", 100), ("er", "late", 15), ("er", "out", 80), ("late", "out", 100)),
  duck(9, thresh=-30, target="Late"), out(wet=-11))

P("Acoustic Guitar Clarity", I, "Room with an input low cut and the low-mid tamer.", "Acoustic guitar, mandolin.",
  "Natural space without body boom.", "Less warmth than the plain acoustic guitar room.",
  space("room", 45, 1.0, low=1.0), REVERB, eq("in", band(1, "Low Cut 24", 120)), clarity(mud=4, mud_freq=250), out(wet=-12, highcut=10000))
P("Piano Hall Clean Low-Mids", I, "Piano hall with the low-mid tamer and low modulation.", "Acoustic piano.",
  "Full piano hall without a woolly left hand.", "Low modulation keeps the pitch stable.",
  space("hall", 75, 2.2, modulation=10), REVERB, clarity(mud=4, mud_freq=280), out(wet=-12, lowcut=80))
P("Drum Hall Guarded", I, "Large hall for drums with a strong transient guard.", "Drums, percussion.",
  "Big drum space whose hits do not flood the hall.", "The hall is quieter on loud hits by design.",
  space("hall", 70, 2.0, pre=10), REVERB, guard(12, sensitivity=65, recovery=60), out(wet=-12, lowcut=150))
P("Synth Pad Space Damped", I, "Pad hall with slow adaptive damping in the upper mids.", "Synth pads, strings.",
  "Lush space that does not get harsh when the pad opens up.", "Slow damping: fast changes pass before it reacts.",
  space("hall", 80, 4.0, modulation=45), REVERB, damping(6, freq=2000, q=0.8, sensitivity=55, attack=40, release=500), out(wet=-10, lowcut=150))

P("Mix Glue Graphic Ambience", M, "Low-level ambience shaped by a 10-band graphic EQ that removes lows and the top of the wet.", "Mix bus, stems.",
  "Cohesion without mud or hiss.", "Very subtle.",
  space("ambience", 45, 0.5), REVERB, geq("out", 10, {31.5: -100, 63: -80, 125: -40, 8000: -30, 16000: -60}), out(wet=-24))
P("Bus Room Late Duck", M, "Mix-bus room whose late field ducks on loud passages.", "Mix bus, drum bus.",
  "Room glue that gets out of the way when the mix is loud.", "Ducking follows the bus level: adjust the threshold.",
  space("room", 45, 0.8), REVERB, duck(6, thresh=-20, release=400, target="Late"), out(wet=-22, lowcut=250, highcut=9000))

P("Resonant Decay Bell", X, "Hall with a parametric decay band at 700 Hz that rings three times longer than the rest.", "Sound design, drones, experimental mixes.",
  "A tail that sings one note as it fades (the tail analysis finds it).", "Deliberately resonant: not for natural spaces.",
  space("hall", 70, 2.5), REVERB, decay_eq(b1=(700, 6, 3.0)), out(wet=-10))

FIRST_V04 = len(LIBRARY)  # the presets above were balanced with the engine of v0.3
# --- v0.4 -------------------------------------------------------------------------------------------
SP = "Spring"
P("Spring Tank Classic", SP, "Three medium springs side by side, as in a guitar amplifier's tank.", "Electric guitar, organ, vocals.",
  "Springy, slightly metallic tail with audible chirps on attacks.", "Computed from the physics of a wire, not a model of a specific tank.",
  spring(2.2, 42, 4200, 3, 40), CONV_ONLY, out(wet=-12, lowcut=100))
P("Short Spring", SP, "Two short springs with a quick decay.", "Rhythm guitar, snare, clavinet.",
  "A splash of spring without a long tail.", "Bright attacks chirp clearly.",
  spring(1.1, 33, 4600, 2, 35), CONV_ONLY, out(wet=-12, lowcut=150))
P("Long Dark Spring", SP, "Long, loose springs that carry little treble.", "Pads, slow guitar, vocals.",
  "Deep, murky spring wash.", "Dark by nature: nothing above about 2.6 kHz.",
  spring(3.8, 62, 2600, 3, 55), CONV_ONLY, out(wet=-11, lowcut=80))
P("Dripping Spring", SP, "A single, perfectly regular wire: every echo is a separate chirp.", "Percussion, sound design, dub.",
  "The 'drip' of a spring, laid bare.", "Mono by construction (one wire, no irregularity).",
  spring(2.6, 55, 4800, 1, 0), CONV_ONLY, out(wet=-10, lowcut=120))
P("Surf Guitar Spring", SP, "Bright, regular springs, mixed high.", "Clean electric guitar with tremolo picking.",
  "Wet surf tone where each note splashes.", "Deliberately prominent.",
  spring(2.8, 38, 5200, 2, 20), CONV_ONLY, out(wet=-7, lowcut=150))
P("Dub Spring Echo", SP, "Dotted-eighth echo whose repeats fall into a spring tank.", "Dub, reggae, vocal and snare throws.",
  "Repeats that crumble into metal.", "Long build-up at high feedback: ride the send.",
  spring(2.4, 48, 3600, 3, 45), delay("1/8D", feedback=55, lowcut=250, highcut=3500, drive=25),
  routes(("in", "dly", 100), ("dly", "out", 70), ("dly", "conv", 80), ("in", "conv", 25), ("conv", "out", 100)), out(wet=-11))
P("Spring into Plate", SP, "Spring tank feeding a dense plate.", "Vocals, guitar, keys.",
  "Spring character on the attack, a smooth plate behind it.", "Two reverbs in series: more diffuse than either.",
  space("plate", 45, 1.6, high=0.5), spring(1.6, 40, 4400, 2, 40),
  routes(("in", "conv", 100), ("conv", "out", 60), ("conv", "late", 50), ("late", "out", 80)), out(wet=-12, lowcut=150))
P("Amp Spring Mono", SP, "One spring in the middle, band-limited like a small combo amplifier.", "DI guitar, harmonica.",
  "Vintage amplifier reverb in mono.", "No stereo width on purpose.",
  spring(1.9, 36, 4000, 1, 45, width=0, lowcut=150, highcut=4500), CONV_ONLY, out(wet=-10))

P("Octave Shimmer", A, "Large hall whose tail climbs an octave with every pass.", "Pads, guitar swells, piano.",
  "A glowing halo above the source.", "Clearly pitched: keep it away from dense harmony.",
  space("hall", 80, 6.0, pre=30, modulation=35, early=-6), REVERB, shimmer(45, 12, 6500), out(wet=-13, width=130, lowcut=200))
P("Fifth Shimmer", A, "Cathedral tail that stacks fifths.", "Drones, choirs, cinematic beds.",
  "Rich, organ-like overtones that keep growing upwards.", "Stacked fifths leave the key after a few passes.",
  space("cathedral", 75, 7.0, pre=40, early=-6), REVERB, shimmer(40, 7, 5000), out(wet=-13, width=130, lowcut=250))
P("Descending Shimmer", A, "Dark hall that sinks an octave with every pass.", "Synths, trailers, horror textures.",
  "A tail that opens downwards.", "Builds low end: mind the low cut.",
  space("hall", 85, 6.5, low=0.8, early=-6), REVERB, shimmer(50, -12, 3500), out(wet=-13, lowcut=60))
P("Subtle Shimmer Plate", V, "Vocal plate with a hint of the octave above.", "Pop and worship vocals.",
  "Extra air that seems to float above the voice.", "Meant to be felt, not heard: raise Shimmer for an obvious effect.",
  space("plate", 60, 2.6, pre=40, diffusion=85), TAIL_ONLY, shimmer(25, 12, 6000), out(wet=-13, lowcut=250, highcut=12000))
P("Shimmer in the Gaps", A, "Long octave shimmer that ducks under the source.", "Lead vocals, lead guitar.",
  "Heaven between the phrases, silence under them.", "Needs pauses to be heard.",
  space("cathedral", 80, 8.0, pre=60, early=-8), REVERB, shimmer(55, 12, 7000), duck(12, thresh=-30, release=600), out(wet=-11, lowcut=250))

P("Reverse Eighths", D, "Eighth-note chunks played backwards.", "Vocals, guitar, percussion loops.",
  "Swells that pull into each beat.", "Synced to the host tempo.",
  delay("1/8", feedback=30, highcut=8000), routes(("in", "dly", 100), ("dly", "out", 100)), out(wet=-8), dlyReverse=True)
P("Reverse Quarter Swell", D, "Quarter-note reverse delay, diffused and dark.", "Pads, vocals, slow guitar.",
  "Soft backwards swells behind the source.", "Diffusion blurs the individual words.",
  delay("1/4", feedback=45, diffusion=55, lowcut=200, highcut=4500), routes(("in", "dly", 100), ("dly", "out", 100)), out(wet=-8), dlyReverse=True)
P("Reverse into Hall", D, "Reversed half-second chunks feeding a hall.", "Transitions, vocal throws, sound design.",
  "Backwards phrases that melt into space.", "Not synced: set the time to taste.",
  space("hall", 75, 3.0), delay(sync=False, ms_l=520, feedback=25), routes(("in", "dly", 100), ("dly", "out", 60), ("dly", "late", 70), ("late", "out", 100)),
  out(wet=-10), dlyReverse=True)
P("Backwards Tape Loop", D, "Long reverse delay with tape wear in the loop.", "Ambient guitar, drones, experimental pop.",
  "A slowly decaying loop that always runs backwards.", "High feedback: it takes a while to clear.",
  delay(sync=False, ms_l=1100, ms_r=1230, feedback=72, highcut=3500, wow=35, flutter=20, drive=25), routes(("in", "dly", 100), ("dly", "out", 100)),
  out(wet=-8), dlyReverse=True)
P("Tape Echo Bend", D, "Tape-style echo: turning the time bends the pitch like a machine changing speed.", "Dub, guitar, synth leads.",
  "Warm repeats, playable time knob.", "The bend is limited to one octave.",
  delay(sync=False, ms_l=330, feedback=48, highcut=4200, lowcut=140, drive=35, wow=30, flutter=25, time_mode="Tape"),
  routes(("in", "dly", 100), ("dly", "out", 100)), out(wet=-9))
P("Stepped Time Delay", D, "Sixteenth-note delay that jumps to every new time at once.", "Glitch, automation of the delay time.",
  "Rhythmic jumps without pitch glides.", "The point is to automate Delay Time or Note.",
  delay("1/16", feedback=55, time_mode="Jump"), routes(("in", "dly", 100), ("dly", "out", 100)), out(wet=-10))
P("Patient Time Delay", D, "Delay that waits for the control to rest before it changes its time.", "Live tempo and division changes.",
  "Clean switches between two repeats while you turn the knob.", "The change comes up to one repeat later.",
  delay("1/8D", feedback=40, time_mode="Hold"), routes(("in", "dly", 100), ("dly", "out", 100)), out(wet=-10))

P("Coupled Halls", H, "A hall that opens into a larger one: the decay starts fast and goes on slowly.", "Orchestral, choir, solo instruments.",
  "Clarity while playing, a long quiet tail afterwards.", "The second decay is only heard in pauses.",
  space("hall", 65, 1.5, pre=25), REVERB, slopes((3.2, -15)), out(wet=-11, lowcut=100))
P("Church with Side Chapels", C, "Chamber with two further decays behind it.", "Organ, vocal ensembles, strings.",
  "A decay that keeps slowing down as it fades.", "Three slopes need all 32 lines: more CPU.",
  space("chamber", 80, 1.1, pre=20, lines=32), REVERB, slopes((2.5, -9), (6.0, -24)), out(wet=-11, lowcut=120))
P("Room by a Stairwell", R, "Small room with a stairwell ringing behind the door.", "Drums, foley, dialogue.",
  "Dry and close at first, then a distant ring.", "The ring sits about 20 dB down.",
  space("room", 35, 0.45), REVERB, slopes((6.0, -20)), out(wet=-11, lowcut=120))
P("Two-Speed Plate", PL, "Plate with a tight body and a long thin tail.", "Snare, vocals, percussion.",
  "Punch and sustain from one plate.", "Raise 2 Level for a more obvious second stage.",
  space("plate", 45, 0.7), TAIL_ONLY, slopes((4.0, -14)), out(wet=-11, lowcut=180))
P("Clear Voice, Long Tail", V, "Short decay under the words, a long faint one behind them.", "Ballads, spoken word, solo voice.",
  "Depth that never covers a consonant.", "The long tail is quiet on purpose.",
  space("hall", 55, 0.9, pre=30, diffusion=80), REVERB, slopes((5.0, -20)), out(wet=-12, lowcut=200, highcut=9500))

P("Infinite Layers", A, "Infinite freeze: every note stays and the next ones are added.", "Building drones from single notes.",
  "An evolving chord that never ends.", "Engaged from the start: play sparsely; a governor keeps the level.",
  space("hall", 85, 5.0, modulation=30, early=-10), TAIL_ONLY, frozen("Infinite"), out(wet=-14, lowcut=80))
P("Near-Infinite Pad", A, "Ninety-second decay for slow washes.", "Ambient pads, bowed strings.",
  "Almost endless sustain that still clears by itself.", "Harmonies pile up: change chords slowly.",
  space("cathedral", 80, 9.0, modulation=30, early=-10), TAIL_ONLY, frozen("Near-Infinite"), out(wet=-16, lowcut=120))

P("Plate to Cathedral Morph", HY, "Halfway between a synthetic plate and a synthetic cathedral.", "Vocals, strings, pads.",
  "A dense space with a decay neither of the two has.", "A designed response, not a real place.",
  conv("Velvet Plate"), morph("Velvet Cathedral", 50), CONV_ONLY, out(wet=-12))
P("Spring to Hall Morph", HY, "A spring tank on its way to becoming a hall.", "Guitar, keys.",
  "Chirpy attack, hall-like tail.", "Move IR Morph to travel between the two.",
  spring(2.0, 42, 4400, 3, 40), morph("Velvet Hall", 40), CONV_ONLY, out(wet=-12))
P("Room to Gate Morph", HY, "Room and gated hall blended in level and shape.", "Drums, percussion.",
  "A tight burst with a soft edge.", "Less abrupt than a true gate.",
  conv("Velvet Room"), morph("Gated Hall", 55), CONV_ONLY, out(wet=-10))
P("Grain to Bloom Morph", HY, "From sparse grains to a slow bloom.", "Sound design, ambient textures.",
  "Grainy onset that swells into a smooth space.", "Late onset: not for rhythmic parts.",
  conv("Sparse Grain"), morph("Bloom Space", 60), CONV_ONLY, out(wet=-9))

FIRST_V05 = len(LIBRARY)  # the presets from FIRST_V04 up to here were balanced with the engine of v0.4
# --- v0.5 -------------------------------------------------------------------------------------------
VD = "Vintage Digital"
P("Early Digital Hall", VD, "Large hall through the converters of an early digital reverb: 24 kHz clock, twelve bits.", "Vocals, snare, synths, anything that should sound like 1980.",
  "Dark, grainy depth that sits behind the source by itself.", "Nothing above about 11 kHz by design.",
  space("hall", 65, 2.8, low=1.3, high=0.5, pre=24, diffusion=80, modulation=40, rate=0.7), REVERB, vintage(24000, 12, 20), out(wet=-12, lowcut=100))
P("Grainy Dark Hall", VD, "Slow clock and ten bits: the noise of the converters rides on the tail.", "Pads, vocals, drums in dark productions.",
  "A tail with a texture you can almost touch.", "Grain follows the level of the tail: it is part of the sound.",
  space("hall", 75, 3.4, low=1.3, high=0.6, pre=30, modulation=45, rate=0.6), REVERB, vintage(15000, 10, 15), out(wet=-11, lowcut=90))
P("Twelve-Bit Plate", VD, "Bright plate algorithm behind a 32 kHz clock.", "Vocals, snare, electric piano.",
  "The smooth, slightly hard plate of early rack units.", "Clean enough for daily use; raise Aliasing for more edge.",
  space("plate", 50, 1.9, low=1.0, high=0.75, pre=18, diffusion=85, highCross=6000), TAIL_ONLY, vintage(32000, 12, 30), out(wet=-13, lowcut=180))
P("Dusty Vocal Chamber", VD, "Small chamber with a 20 kHz clock and eleven bits.", "Vocals, spoken samples, horns.",
  "Close, dusty space with a soft top.", "Narrow band: leave the air to the dry signal.",
  space("chamber", 40, 1.2, low=1.05, high=0.55, pre=18), REVERB, vintage(20000, 11, 20), out(wet=-12, width=85, lowcut=180))
P("Eight-Bit Room", VD, "Tiny room with eight bits and an 11 kHz clock.", "Drum machines, chiptune leads, lo-fi loops.",
  "Crunchy ambience like a cheap sampler.", "Coarse on purpose.",
  space("room", 35, 0.6, low=1.0, high=0.8, pre=4), REVERB, vintage(11000, 8, 60), out(wet=-10, lowcut=150))
P("Folded Ambience", VD, "Short ambience with wide open converter filters: the treble folds back.", "Hi-hats, percussion, noise, sound design.",
  "Metallic glitter that is not in the source.", "Inharmonic by design; dull sources give little to fold.",
  space("ambience", 45, 0.5, pre=3, damping=16000), REVERB, vintage(14000, 12, 100), out(wet=-11, lowcut=300))
P("Rack Gate Snare", VD, "Vintage plate cut off by a gate, as on many snares of the eighties.", "Snare, toms, claps.",
  "A block of sound that stops dead.", "Set the gate threshold to the level of the snare.",
  space("plate", 60, 2.4, low=1.0, high=0.8, pre=0, diffusion=90), REVERB, vintage(28000, 12, 25), gate(220, 25, -34), out(wet=-7, lowcut=200))
P("Drifting Clock", VD, "The converter clock wanders at random: the tail floats around its pitch.", "Synth pads, tape-like loops, guitar.",
  "Seasick, faded, slowly moving space.", "Pitch drift is the effect: not for exact tuning.",
  space("hall", 60, 3.0, pre=20, high=0.6), REVERB, vintage(19000, 11, 20), lfo(1, "Smooth Random", 0.35), mod(1, "LFO 1", "vinRate", 9), out(wet=-10, lowcut=120))
P("Broken Sampler", VD, "Stepped clock and seven bits: the space changes its bandwidth on every beat.", "Loops, glitch, transitions.",
  "A reverb falling apart in tempo.", "Extreme: use it on a send.",
  space("room", 60, 1.4, high=0.9), REVERB, vintage(13000, 7, 70), lfo(1, "Sample & Hold", note="1/8"), mod(1, "LFO 1", "vinRate", 32), out(wet=-10, lowcut=120))

P("Studio Steel Plate", PL, "A steel plate of about three square metres, computed mode by mode.", "Vocals, snare, strings, piano.",
  "Real plate behaviour: treble arrives first, then the density builds.", "Computed from physics, not a model of a specific unit.",
  steel(55, 2.6, 4200, 75, pre=10), CONV_ONLY, out(wet=-13, lowcut=150))
P("Damped Steel Plate", PL, "The same steel with the damper close to the sheet.", "Drums, rhythm guitar, busy vocals.",
  "Short, dense, metallic but soft.", "Little sustain by design.",
  steel(45, 1.1, 5000, 70), CONV_ONLY, out(wet=-12, lowcut=180))
P("Small Bright Steel", PL, "Small, lightly damped sheet: fewer modes at the bottom, a clear ring on top.", "Percussion, acoustic guitar, claps.",
  "Bright, slightly tuned splash.", "Single modes are audible at the lowest frequencies.",
  steel(5, 1.7, 8500, 80), CONV_ONLY, out(wet=-13, lowcut=250))
P("Thunder Sheet", PL, "The largest plate with almost no damping.", "Impacts, booms, sound design.",
  "A long, dark roar.", "Fills the low end: keep it alone.",
  steel(100, 8.0, 1800, 90), CONV_ONLY, out(wet=-11, lowcut=40))
P("Mono Steel Send", PL, "One pickup, narrow band: a plate as it was returned to a mono desk.", "Vintage vocals, horns, dub sirens.",
  "Focused plate that stays in the middle.", "No width on purpose.",
  steel(50, 2.2, 3500, 0, width=0, lowcut=180, highcut=7000), CONV_ONLY, out(wet=-12))
P("Steel with a Hall Behind", HY, "The attack of the steel plate, then an endless-density hall tail.", "Lead vocals, snare in ballads.",
  "Plate character that opens into a hall.", "The tail follows the plate's decay times 1.6.",
  steel(55, 2.4, 4200, 75, mode="Hybrid", split=180, tail_decay=1.6), CONV_ONLY, out(wet=-13, lowcut=150))

P("Concrete Stairwell", R, "Three by five metres, fourteen metres high, concrete everywhere.", "Vocals, claps, foley, trumpet.",
  "The long, hard ring of a stairwell.", "Low, narrow modes ring: high-pass bass sources.",
  designed(3, 5, 14, "Concrete", "Concrete", "Concrete", 45), CONV_ONLY, out(wet=-15, lowcut=180))
P("Marble Bathroom", R, "Tiled bathroom, 2.2 by 3 metres.", "Vocals, foley, dialogue scenes.",
  "Small, bright, unmistakable.", "Strongly coloured.",
  designed(2.2, 3, 2.6, "Marble", "Marble", "Plaster", 35), CONV_ONLY, out(wet=-14, lowcut=200))
P("Living Room", R, "Five by seven metres with plaster and a carpet.", "Dialogue, acoustic guitar, home recordings.",
  "The room next door, not a studio.", "Hardly noticed until it is switched off.",
  designed(5, 7, 2.7, "Plaster", "Carpet", "Plaster", 35), CONV_ONLY, out(wet=-13, lowcut=120))
P("Curtained Booth", R, "Vocal booth with heavy curtains, carpet and acoustic tiles.", "Dialogue replacement, voice-over.",
  "The last bit of air a dead recording lacks.", "Almost inaudible alone.",
  designed(2.2, 2.6, 2.4, "Heavy Curtains", "Carpet", "Acoustic Tiles", 30), CONV_ONLY, out(wet=-10, lowcut=150))
P("Wooden Recital Room", R, "Chamber-music room, 11 by 17 metres, panelled in wood.", "String quartet, piano, classical guitar.",
  "Warm but light in the bass, as wood panels are.", "Panels absorb low frequencies: little rumble.",
  designed(11, 17, 7, "Wood Panels", "Wood Panels", "Plaster", 45), CONV_ONLY, out(wet=-13, lowcut=60))
P("Brick Cellar", R, "Low vaulted cellar in brick and concrete.", "Double bass, sax, drums, jazz vocals.",
  "Close walls with a tail that stays low.", "The low ceiling colours the early sound.",
  designed(8, 12, 2.8, "Brick", "Concrete", "Brick", 40), CONV_ONLY, out(wet=-15, lowcut=90))
P("Full Concert Hall", H, "Shoebox hall of 24 by 44 by 17 metres with its audience.", "Orchestra, choir, solo piano.",
  "A believable seat in the stalls.", "The audience absorbs: rather clear than lush.",
  designed(24, 44, 17, "Plaster", "Audience", "Plaster", 45), CONV_ONLY, out(wet=-12, lowcut=40))
P("Marble Church, Full Pews", H, "Marble walls and a plaster vault over a full congregation.", "Choir, organ, brass.",
  "Long, bright reverberation that people keep under control.", "Empty the pews (Floor: Marble) for a much longer tail.",
  designed(18, 45, 16, "Marble", "Audience", "Plaster", 55), CONV_ONLY, out(wet=-13, lowcut=60))
P("Designed Room, Endless Tail", HY, "The first reflections of a wooden room, a tail three times as long.", "Piano, guitar, ambient strings.",
  "A small place with an impossible afterglow.", "The tail no longer belongs to the room.",
  designed(9, 13, 5, "Wood Panels", "Wood Panels", "Plaster", 40, mode="Hybrid", split=90, tail_decay=3.0), CONV_ONLY, out(wet=-13, lowcut=120))
P("Steel to Stone Morph", HY, "Half steel plate, half marble church.", "Vocals, pads, trailers.",
  "A dense space that is neither metal nor stone.", "Move IR Morph to travel between the two.",
  {**steel(60, 3.0, 4000, 80), **{k: v for k, v in designed(18, 45, 16, "Marble", "Audience", "Plaster", 55).items() if k.startswith("rd")}},
  morph("Room Designer", 50), CONV_ONLY, out(wet=-13, lowcut=100))

P("Gated Arena Snare", I, "Large hall opened for a quarter of a second by every hit.", "Snare, toms.",
  "Arena size without the arena's tail.", "Needs a clean, separate drum track as input.",
  space("hall", 85, 3.5, low=1.1, high=0.7, pre=0, diffusion=90, early=2), REVERB, gate(260, 30, -34), out(wet=-6, lowcut=120))
P("Tom Tom Gate", I, "Plate with full lows and a slower gate.", "Toms, floor tom, concert bass drum.",
  "Big tails that clear the way for the next hit.", "Tune Hold to the tempo.",
  space("plate", 70, 2.8, low=1.4, high=0.6, pre=0, diffusion=90), REVERB, gate(380, 80, -36), out(wet=-7, lowcut=60))
P("Gated Vocal Plate", V, "Plate that closes softly after each word.", "Eighties pop vocals, chants, ad-libs.",
  "Size on the word, silence in the gap.", "The gate follows the level of the voice: set the threshold.",
  space("plate", 60, 2.6, high=0.7, pre=20, diffusion=85), TAIL_ONLY, gate(160, 140, -38), out(wet=-9, lowcut=220))
P("Hall without the Whisper", H, "Hall whose last, faintest part is cut by a gate that listens to the reverb itself.", "Dense mixes, live sound, dialogue.",
  "A full hall that never leaves a haze behind.", "Quiet passages get less reverb: lower the threshold for them.",
  space("hall", 65, 2.6, pre=25), REVERB, gate(60, 260, -46, "Wet"), out(wet=-11, lowcut=100, highcut=10000))

P("Living Hall", H, "Hall whose tail keeps moving but never detunes a note.", "Piano, mallets, organ, acoustic guitar.",
  "The life of a modulated reverb with the pitch of a still one.", "Motion turns the network, not the delay lines: no chorus shimmer.",
  space("hall", 70, 2.8, pre=22, diffusion=85), REVERB, motion(55, 0.4), out(wet=-11, lowcut=90, highcut=11000))
P("Silk Motion Plate", PL, "Smooth plate with strong pitch-free movement.", "Vocals, strings, electric piano.",
  "Silky, breathing tail without beating.", "Slow tremble on very long notes.",
  space("plate", 60, 2.4, high=0.65, pre=18, diffusion=90), TAIL_ONLY, motion(80, 0.3), out(wet=-13, lowcut=180, highcut=12000))
P("Turning Cathedral", A, "Vast space that turns slowly on itself.", "Pads, choirs, drones.",
  "Endless variation in a constant pitch.", "Long: one chord at a time.",
  space("cathedral", 90, 8.5, high=0.5, pre=40, lines=32), TAIL_ONLY, motion(100, 0.12), out(wet=-12, width=130, lowcut=100, highcut=9000))

P("Cardioid Pair Room", R, "Medium room recorded with two cardioids at ninety degrees; the walls diffuse.", "Drums, acoustic guitar, percussion.",
  "Direct, stable stereo picture with little sound from behind.", "Early reflections only change with the microphones, the tail does not.",
  space("room", 55, 0.9, pre=4, early=2, spread=40), REVERB, mics("Cardioid", 45), out(wet=-11, lowcut=100, highcut=13000))
P("Crossed Figure-8 Room", R, "Two crossed figure-8 microphones in a wooden-sounding room.", "Solo instruments, vocal groups, foley.",
  "Room tone from the sides and the back, focused and wide.", "Reflections from the exact sides cancel.",
  space("room", 60, 1.0, pre=5, early=3, damping=7500, spread=30), REVERB, mics("Figure-8", 45), out(wet=-12, lowcut=110, highcut=11000))
P("Diffusing Stage", H, "Stage with fully diffusing walls: early energy without single echoes.", "Orchestra sections, brass, choir.",
  "Presence and body, no slap from any wall.", "Softens the sense of distance a little.",
  space("hall", 60, 1.9, pre=12, early=3, distance=55), REVERB, mics("Wide Cardioid", 50), out(wet=-11, lowcut=80, highcut=11000))

P("In-Time Vocal Hall", V, "Hall that waits a thirty-second note before it answers.", "Lead vocals at any tempo.",
  "The word first, the space in time after it.", "Follows the host tempo.",
  space("hall", 60, 2.2, pre=60, diffusion=85), TAIL_ONLY, pre_note("1/32"), out(wet=-10, lowcut=200, highcut=10000))
P("Eighth Answer Plate", V, "Plate that starts an eighth note late: half reverb, half echo.", "Vocal throws, snare, guitar stabs.",
  "The room replies on the off-beat.", "Audible as an echo on short sounds.",
  space("plate", 55, 1.8, pre=250, diffusion=90), TAIL_ONLY, pre_note("1/8"), out(wet=-12, lowcut=220, highcut=11000))

P("Self-Taming Hall", H, "Hall that shortens its own upper mids when they build up.", "Bright vocals, cymbals, distorted guitars.",
  "Air on soft parts, no glare on loud ones.", "The decay itself changes, not the level: the start of the tail keeps its tone.",
  space("hall", 70, 3.0, high=0.85, pre=25), REVERB, adaptive_decay(12, 3000), out(wet=-12, lowcut=120, highcut=13000))
P("Boom-Proof Church", H, "Cathedral that lets go of the low mids as soon as they pile up.", "Choir, organ, male voices.",
  "Weight without mud.", "Works on what plays: silent on light material.",
  space("cathedral", 75, 5.0, low=1.3, high=0.5, pre=35), REVERB, adaptive_decay(14, 220, q=0.6, release=800), out(wet=-13, lowcut=60, highcut=9000))
P("Fast Bottom Hall", H, "Long hall whose bass decays thirty decibels per second faster.", "Full mixes, bass-heavy productions.",
  "Size above, order below.", "Set in dB per second: it keeps its strength when Decay changes.",
  space("hall", 75, 3.8, low=1.1, high=0.55, pre=25), REVERB, decay_rates((110, 0.6, 30)), out(wet=-12, highcut=10000))
P("Even-Energy Hall", H, "Dark, heavy hall with the tone correction that keeps its energy even over frequency.", "Strings, piano, choir.",
  "Bass that lasts without being louder.", "Sounds brighter at the start than the same hall without correction.",
  space("hall", 70, 2.8, low=1.6, high=0.4, pre=22, highCross=3500), REVERB, out(wet=-12, lowcut=50), toneCorrection=True)

P("Breathing Hall", A, "The level of the tail rises and falls once every ten seconds.", "Drones, pads, ambient guitar.",
  "A space that breathes by itself.", "Slow: static on short sounds.",
  space("hall", 80, 5.5, pre=30, modulation=35), REVERB, lfo(1, "Sine", 0.1), mod(1, "LFO 1", "lateLevel", 16), mod(2, "LFO 1", "highDecay", 10), out(wet=-11, width=130, lowcut=100, highcut=9000))
P("Soft Notes Bloom", H, "The louder the input, the shorter the decay.", "Piano, solo strings, expressive synths.",
  "Quiet notes float, loud ones stay clear.", "Depends on the input level: aim for peaks around -10 dBFS.",
  space("hall", 70, 4.5, pre=25), REVERB, envelope(8, 700), mod(1, "Envelope", "decay", -45), out(wet=-12, lowcut=100, highcut=10000))
P("Loud Notes Shimmer", A, "Shimmer that only opens when you play hard.", "Piano, guitar, synth leads.",
  "Clean space at rest, glow on accents.", "Set your input level first.",
  space("hall", 80, 5.0, pre=30, early=-4), REVERB, shimmer(5, 12, 6500), envelope(15, 900), mod(1, "Envelope", "shimAmount", 70), out(wet=-13, width=130, lowcut=180))
P("Wandering Band", X, "A resonant band travels at random through the tail.", "Noise, pads, sound design.",
  "Vowels that nobody spoke.", "Clearly audible filtering.",
  space("hall", 75, 5.0, pre=15), TAIL_ONLY, eq("out", band(4, "Bell", 900, 14, 3.5)), lfo(1, "Smooth Random", 0.4), mod(1, "LFO 1", "eqOutB4Freq", 28), out(wet=-13, width=130, lowcut=120))
P("Eighth-Note Pulse", X, "Plate that pulses in eighths with the song.", "Pads, vocals, long chords.",
  "A rhythmic space made from a sustained sound.", "Follows the host tempo.",
  space("plate", 65, 3.5, pre=5, diffusion=90), TAIL_ONLY, lfo(1, "Saw Down", note="1/8"), mod(1, "LFO 1", "lateLevel", 30), out(wet=-11, lowcut=150))
P("Random Width", X, "Room whose width never stands still.", "Percussion loops, foley, textures.",
  "Space that opens and closes unpredictably.", "Goes down to mono at times.",
  space("room", 70, 1.6, pre=5, spread=80), REVERB, lfo(1, "Smooth Random", 0.6), mod(1, "LFO 1", "width", 45), out(wet=-10, lowcut=120))

P("Club-Safe Hall", M, "Discreet hall that is mono below 150 Hz.", "Mix bus of club and vinyl masters.",
  "Width above, a solid centre below.", "Very low mix level by design.",
  space("hall", 55, 1.4, low=0.8, high=0.6, pre=18, early=-2), REVERB, out(wet=-23, lowcut=60, highcut=11000), bassMono=True, bassMonoFreq=150.0)
P("Exact Modulated Echo", D, "Tape-like wow with the third-order Lagrange reading: flat response at every delay.", "Clean guitar, electric piano, vocals.",
  "Movement without the dulling of the usual interpolation.", "Differences are small on dark sources.",
  delay("1/8D", feedback=42, lowcut=90, highcut=14000, wow=30, flutter=12), routes(("in", "dly", 100), ("dly", "out", 100)), out(wet=-10), dlyInterp="Lagrange")
# fmt: on

# --- transposed repeats (Repeat Pitch)
P("Octave Ladder", D, "Quarter-note echoes that climb an octave each time.", "Guitar, synth plucks, vocal throws.",
  "Repeats that rise out of the way of the source.", "Above the third repeat little is left: the highs are cut.",
  delay("1/4", feedback=58, lowcut=150, highcut=7000, diffusion=20), routes(("in", "dly", 100), ("dly", "out", 100)), out(wet=-9), dlyPitch=12)
P("Falling Fourths", D, "Dotted echoes that sink by a fourth with every repeat.", "Electric piano, guitar, percussion.",
  "A slow descent into the low register.", "Harmonic only on open chords and single notes.",
  delay("1/8D", feedback=62, lowcut=60, highcut=5500, diffusion=25), routes(("in", "dly", 100), ("dly", "out", 100)), out(wet=-8), dlyPitch=-5)
P("Crystal Backwards", D, "Reversed chunks an octave up into a hall.", "Ambient guitar, pads, piano.",
  "Glassy swells rising behind the source.", "A colour of its own: use it on a send.",
  space("hall", 75, 4.5, pre=20), delay("1/4", feedback=45, lowcut=200, highcut=8000), routes(("in", "dly", 100), ("dly", "out", 40), ("dly", "late", 80), ("late", "out", 100)),
  out(wet=-10), dlyReverse=True, dlyPitch=12)
P("Sinking Tape", X, "Tape-like echoes that lose a semitone at every pass.", "Drones, dub, horror scoring.",
  "A machine running down.", "Out of tune on purpose.",
  delay("1/8", feedback=78, lowcut=80, highcut=3500, drive=30, wow=25, flutter=15), routes(("in", "dly", 100), ("dly", "out", 100)), out(wet=-9), dlyPitch=-1)
P("Fifths into Cathedral", HY, "Stacked fifths from the delay feeding a cathedral.", "Solo voice, bowed strings, synth leads.",
  "An organ-like halo around single notes.", "Chords turn dense quickly: play single lines.",
  space("cathedral", 80, 7.0, pre=40), delay("1/4", feedback=40, lowcut=200, highcut=6000, diffusion=40), routes(("in", "dly", 100), ("in", "late", 40), ("dly", "late", 80), ("late", "out", 100)),
  out(wet=-11, lowcut=180), dlyPitch=7)

FIRST_V06 = len(LIBRARY)  # those from FIRST_V05 up to here with the engine of v0.5
TRIMS = Path(__file__).with_name("level_trims.json")


def build(trims: dict | None = None) -> list[dict]:
    """The library with the wet-level trims of the presets that were balanced with an earlier engine."""
    if trims is None:
        trims = json.loads(TRIMS.read_text(encoding="utf-8")) if TRIMS.exists() else {}
    out_list = []
    for i, p in enumerate(LIBRARY):
        q = {**p, "parameters": dict(p["parameters"])}
        if i < FIRST_V06:
            q["parameters"]["wet"] = max(-60.0, min(6.0, q["parameters"]["wet"] + trims.get(f"{p['category']}/{p['name']}", 0.0)))
        out_list.append(q)
    return out_list


def slug(text: str) -> str:
    return re.sub(r"[^a-z0-9]+", "-", text.lower()).strip("-")


def main() -> None:
    names = set()
    for p in LIBRARY:
        key = (p["category"], p["name"])
        if key in names:
            raise ValueError(f"duplicate preset {key}")
        names.add(key)
    if OUT.exists():
        shutil.rmtree(OUT)
    for p in build():
        folder = OUT / slug(p["category"])
        folder.mkdir(parents=True, exist_ok=True)
        (folder / f"{slug(p['category'])}--{slug(p['name'])}.json").write_text(json.dumps(p, indent=2) + "\n", encoding="utf-8")
    by_cat: dict[str, int] = {}
    for p in LIBRARY:
        by_cat[p["category"]] = by_cat.get(p["category"], 0) + 1
    for c, n in by_cat.items():
        print(f"{n:3d}  {c}")
    print(f"{len(LIBRARY)} presets written to {OUT}")


if __name__ == "__main__":
    main()
