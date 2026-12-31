#include "GUI/Panels.h"

#include "DSP/Engine/ParameterSpecs.h"
#include "DSP/Routing/InteractionMatrix.h"

#include <map>

namespace zygote::ui
{
namespace params = zygote::reverb::params;

juce::String parameterTooltip (const juce::String& id, const juce::String& fallback)
{
    static const std::map<juce::String, juce::String> help {
        { "algorithm", "Kind of space. Room, Chamber, Hall and Cathedral are rooms of growing size; Plate has no room reflections and is dense at once; Ambience is a very small space carried by its early reflections." },
        { "modRate", "Speed of Modulation and of Motion." },
        { "lateLevel", "Level of the tail (the decaying part of the reverb)." },
        { "earlyLevel", "Level of the early reflections." },
        { "dlyMode", "Stereo: two independent delays. Mono: one delay, the same on both sides. Multi-Tap: stereo with four extra taps at fractions of the time." },
        { "dlySync", "Delay times follow the tempo of the host (the notes) instead of milliseconds." },
        { "dlyTimeL", "Delay time of the left channel when Sync is off (and of both in Mono)." },
        { "dlyTimeR", "Delay time of the right channel when Sync is off." },
        { "dlyDivL", "Note value of the left channel when Sync is on (D dotted, T triplet)." },
        { "dlyDivR", "Note value of the right channel when Sync is on (D dotted, T triplet)." },
        { "dlyLowCut", "Takes the lows out of the repeats, a little more at every pass." },
        { "dlyHighCut", "Takes the highs out of the repeats, a little more at every pass." },
        { "dlyDrive", "Soft saturation inside the feedback loop: later repeats get warmer and rounder." },
        { "dlyDiffusion", "Smears the repeats a little more at every pass, until they melt into a wash." },
        { "dlyWow", "Slow, irregular drift of the pitch, as from a worn tape machine (up to 3 ms)." },
        { "dlyFlutter", "Fast, shallow wobble of the pitch (7.5 Hz)." },
        { "dlyDuckThresh", "Input level above which Ducking lowers the repeats." },
        { "dlyFreeze", "Holds what is in the delay and loops it; new input is muted." },
        { "dlyTap1", "Level of an extra tap at a quarter of the delay time (Multi-Tap mode)." },
        { "dlyTap2", "Level of an extra tap at half the delay time (Multi-Tap mode)." },
        { "dlyTap3", "Level of an extra tap at three quarters of the delay time (Multi-Tap mode)." },
        { "dlyTap4", "Level of an extra tap at one and a half times the delay time (Multi-Tap mode)." },
        { "ppInput", "Where the first repeat appears: left, right, or both sides crossing over (Stereo)." },
        { "ppStages", "Positions the repeats visit before they come back to the first one." },
        { "ppSync", "The time follows the tempo of the host (the note) instead of milliseconds." },
        { "ppTime", "Time between two repeats when Sync is off." },
        { "ppDiv", "Note value between two repeats when Sync is on (D dotted, T triplet)." },
        { "ppAsym", "Makes the steps uneven: one longer, the next shorter, for a swinging pattern." },
        { "ppFeedback", "How much of each repeat goes on to the next stage. It always dies away." },
        { "ppWidth", "How far the repeats move to the sides." },
        { "ppLowCut", "Takes the lows out of the repeats, a little more at every step." },
        { "ppHighCut", "Takes the highs out of the repeats, a little more at every step." },
        { "ppDiffusion", "Smears the repeats a little more at every step." },
        { "ppMod", "Slow movement of the delay times (up to 2 ms): a gentle chorus on the repeats." },
        { "ppFreeze", "Holds what is in the ping-pong and loops it; new input is muted." },
        { "choVoices", "Number of voices." },
        { "choDelay", "Mean delay of the voices. Short: closer to a flanger; long: an audible doubling." },
        { "choSpread", "How far apart the delays of the voices are." },
        { "choDepth", "How far the delays move: the amount of detuning." },
        { "choRate", "Speed of the movement." },
        { "choShape", "Shape of the movement. Sample & Hold jumps, with softened steps." },
        { "choStereo", "How far the voices are spread between left and right." },
        { "choFeedback", "Feeds the voices back into the chorus; negative values invert it." },
        { "choMode", "Ensemble: voices spread across the field, each at a speed of its own. Classic: the chorus of the old boxes, one LFO for all; left and "
                     "right have the same voices (up to four each), the right side ahead by the Stereo Phase." },
        { "choPhase", "Classic mode: how far the right side is ahead of the left one. 90 degrees is the usual stereo chorus, 180 the widest." },
        { "flaManual", "Resting point of the sweep: the shortest delay it moves around." },
        { "flaDepth", "How far the sweep moves." },
        { "flaRate", "Speed of the sweep." },
        { "flaShape", "Shape of the sweep." },
        { "flaFeedback", "Sharpens the comb; negative values move its peaks." },
        { "flaMix", "Level of the moving copy; negative values turn peaks into notches." },
        { "flaPhase", "Offset of the sweep between left and right." },
        { "difAmount", "How strongly the diffuser smears what is sent through it." },
        { "difStages", "Number of all-pass stages: more give a denser, longer smear." },
        { "difSize", "Length of the stages: small thickens, large turns into a short burst." },
        { "convMode", "Convolution: the whole impulse response. Hybrid: its beginning, then an algorithmic tail matched to it in ten octaves; the decay becomes a live control and long responses cost less CPU." },
        { "inputGain", "Gain in front of everything, dry signal included." },
        { "dry", "Level of the unprocessed signal. Fully down when the plug-in sits on a send." },
        { "wet", "Level of everything the effects send to the output." },
        { "outputGain", "Gain after dry and wet have been mixed." },
        { "wetLowCut", "Takes the lows out of the whole wet signal (an ordinary filter, not a decay control)." },
        { "wetHighCut", "Takes the highs out of the whole wet signal (an ordinary filter, not a decay control)." },
        { "bypass", "Passes the input through unchanged (20 ms crossfade)." },
        { "size", "Size of the space: scales the late-network delay lines and the early-reflection room." },
        { "decay", "Mid-band decay time T60 of the late tail (60 dB of decay)." },
        { "lowDecay", "Decay time below the low crossover, as a multiple of the mid decay (decay EQ, not an output EQ)." },
        { "highDecay", "Decay time above the high crossover, as a multiple of the mid decay: lower values make the tail darken as it decays." },
        { "lowCross", "Crossover between the low and mid decay bands." },
        { "highCross", "Crossover between the mid and high decay bands." },
        { "preDelay", "Time between the dry sound and the first reflection." },
        { "diffusion", "How dense the beginning of the tail is. From 60 % on it is dense at once; below, its first 85 ms thin out into "
                       "separate grains. The decay time does not change." },
        { "modulation", "Slow random movement of the tail (depth scaled per algorithm): every frequency wanders between the ears on a way "
                        "of its own, the level of a held note stays." },
        { "quality", "How finely Modulation moves the tail: 3, 5 or 7 stages. Without Modulation the three sound the same. In the "
                     "classic engines, with Shimmer and with Decay Slopes: the delay lines of the network (more lines, more "
                     "resonances, more CPU)." },
        { "freezeMod", "While Freeze is fully engaged, also holds the delay-line modulation: the frozen tail stops drifting in pitch." },
        { "modXover", "Modulation EQ: crossover below which the chorus and flanger modulation is scaled by Low Depth." },
        { "modLowDepth", "Modulation EQ: chorus and flanger amount below the crossover, relative to above it (100 % = full band, "
                         "0 % = steady low end)." },
        { "duckRange", "Reverb ducking: largest gain reduction of the ducked signal while the key is above the threshold (0 = off). "
                       "Broadband; the dry signal is never touched." },
        { "duckThresh", "Key level above which the reverb starts to duck (the reduction grows over the next 12 dB, soft knee)." },
        { "duckAttack", "Time the ducking takes to reach its reduction once the key rises." },
        { "duckHold", "Time the reduction is held after the key falls, before the release starts." },
        { "duckRelease", "Time the reverb takes to come back after the hold." },
        { "duckSource", "Key of the ducking: the plug-in input, or the sidechain input (if no sidechain is connected the input is used "
                        "and the Smart panel says so)." },
        { "duckTarget", "What ducks: the whole wet bus, the reverb nodes only (early, late, convolution), or the late field only "
                        "(early reflections keep the sense of space)." },
        { "tgAmount", "Transient guard: largest reduction of the feed into the early, late and convolution nodes on attacks, so "
                      "drums and plosives do not flood the reverb (0 = off). Zero latency." },
        { "tgSensitivity", "How sharp a jump in level must be to count as an attack (higher = reacts to smaller jumps)." },
        { "tgRecovery", "Time the guard takes to return to the full feed after an attack." },
        { "clrDeEss", "Vocal clarity: largest reduction of sibilant energy fed into the reverb, keyed by the feed itself (0 = off). "
                      "The dry sound is not affected." },
        { "clrDeEssFreq", "Lower edge of the sibilance band watched by the clarity de-esser." },
        { "clrMud", "Vocal clarity: largest cut of the low-mid band of the wet signal while it builds up beyond a pink-noise "
                    "balance (0 = off)." },
        { "clrMudFreq", "Centre of the low-mid band watched by the clarity tamer." },
        { "adDepth", "Adaptive damping: largest dynamic cut of one band of the wet signal while it rings above a pink-noise "
                     "balance (0 = off)." },
        { "adFreq", "Centre of the band watched and cut by the adaptive damping." },
        { "adQ", "Width of the adaptive damping band." },
        { "adSensitivity", "How far above balance the band must be before the damping acts (higher = acts sooner)." },
        { "adAttack", "Time the adaptive damping takes to cut." },
        { "adRelease", "Time the adaptive damping takes to let go." },
        { "adMode", "Wet EQ: a dynamic cut of the band on the wet (outside the tail). Decay: the same detection shortens the "
                    "decay of that band inside the late network (Adaptive Decay), so the ringing stops sooner instead of only "
                    "sounding quieter. It can only shorten, slowly (150 ms), and never makes the tail unstable." },
        { "freeze", "Holds the current tail indefinitely and mutes new input into the tail." },
        { "earlyShape", "Proportions of the virtual room of the early reflections." },
        { "earlyDistance", "Source distance from the listener inside the room." },
        { "earlySpread", "Spacing of the two virtual microphones: stereo width of the early reflections." },
        { "earlyDamping", "High-frequency absorption of the walls (stronger for later reflections)." },
        { "preDelaySync", "The pre-delay follows the tempo of the host (note value below) instead of milliseconds." },
        { "preDelayDiv", "Note value of the synchronised pre-delay (at most 500 ms)." },
        { "gateOn", "Gate on the reverb (the gated-reverb sound): the wet stays open while the key is above the threshold and "
                    "for the hold time after, then closes in the release time." },
        { "gateThreshold", "Key level that opens the gate." },
        { "vinOn", "The converters of an early digital reverb around the early reflections and the tail: a slow clock, few bits, fold-over. Off: the reverb is untouched." },
        { "vinRate", "Clock of the converters: the reverb's bandwidth is a little under half of it. Modulate it for a drifting clock." },
        { "vinBits", "Resolution of the gain-ranging converters: fewer bits, more grain, always in proportion to the level of the tail." },
        { "vinAlias", "0 %: the filters stop before half the clock. Up: they let more through, which folds over on the way in and leaves images on the way out." },
        { "bassMono", "Folds the wet signal to mono below the frequency on the right (24 dB/oct, phase-coherent split): a solid low end on "
                      "vinyl, club systems and mono playback. The dry signal is untouched." },
        { "bassMonoFreq", "Below this frequency the wet signal is mono." },
        { "gateHold", "How long the gate stays open after the key falls below the threshold." },
        { "gateRelease", "How fast the gate closes after the hold." },
        { "gateKey", "What opens the gate: the input (each hit opens it, the classic sound) or the wet signal itself." },
        { "lfo1Shape", "Shape of LFO 1. Smooth Random glides to a new random value every cycle; Sample & Hold jumps." },
        { "lfo2Shape", "Shape of LFO 2. Smooth Random glides to a new random value every cycle; Sample & Hold jumps." },
        { "lfo1Rate", "Speed of LFO 1 (when not synchronised)." },
        { "lfo2Rate", "Speed of LFO 2 (when not synchronised)." },
        { "lfo1Sync", "LFO 1 follows the tempo; while the host plays it is locked to the beat." },
        { "lfo2Sync", "LFO 2 follows the tempo; while the host plays it is locked to the beat." },
        { "lfo1Div", "Length of one cycle of LFO 1 when synchronised." },
        { "lfo2Div", "Length of one cycle of LFO 2 when synchronised." },
        { "envAttack", "How fast the input envelope rises (it maps -60..0 dBFS of the input to 0..1)." },
        { "envRelease", "How fast the input envelope falls." },
        { "centerWet", "Surround and immersive layouts: wet level of the centre speaker (the dry is never touched)." },
        { "surroundWet", "Surround and immersive layouts: wet level of the surround speakers, each with its own decorrelated tail." },
        { "heightWet", "Immersive layouts (7.1.2, 7.1.4, 9.1.6...): wet level of the height speakers, each decorrelated." },
        { "plSize", "Physical Plate: size of the steel plate (1.0 x 0.5 m .. 2.4 x 1.2 m); bigger plates have denser, lower modes. Rebuilds the IR." },
        { "plDecay", "Physical Plate: decay time at low frequencies (the damping pad). Rebuilds the IR." },
        { "plDamping", "Physical Plate: above this frequency the decay shortens (the pad damps the highs). Rebuilds the IR." },
        { "plWidth", "Physical Plate: spacing of the two pickups (stereo width). Rebuilds the IR." },
        { "rdWidth", "Room Designer: width of the room. Rebuilds the IR." },
        { "rdLength", "Room Designer: length of the room. Rebuilds the IR." },
        { "rdHeight", "Room Designer: height of the room. Rebuilds the IR." },
        { "rdWalls", "Room Designer: material of the walls (absorption per octave from published tables)." },
        { "rdFloor", "Room Designer: material of the floor." },
        { "rdCeiling", "Room Designer: material of the ceiling." },
        { "rdDistance", "Room Designer: distance of the source from the listener. The gap before the first reflection follows (the dry signal is the direct sound)." },
        { "abMorph", "Moves continuously from the slot you are editing (0 %) to the other A/B slot (100 %): every continuous "
                     "control glides along its own range; choices, switches and the impulse response change half way. Automatable; MIDI can drive it." },
        { "midiFreeze", "MIDI notes freeze the tail. Hold: frozen while any note is down. Toggle: each note switches the freeze. "
                        "The FREEZE button is unaffected (either one freezes)." },
        { "midiMorphCc", "A MIDI controller that drives the A/B Morph (0..127 -> 0..100 %), e.g. the mod wheel, until the MORPH control itself moves." },
        { "toneCorrection", "Jot's tonal correction: the tail's energy becomes flat over frequency, so a band that rings longer "
                            "(Low Decay above 1, decay EQ boosts) no longer sounds louder too. Changes the colour, not the decay." },
        { "motion", "Movement of the tail without detuning: its stereo picture turns slowly, before and after the modulation (speed: "
                    "Mod Rate). Unlike Modulation it changes no delay, so pitch stays put." },
        { "erMicPattern", "Polar pattern of the two virtual microphones. Omni hears every reflection alike; directional patterns "
                          "favour the reflections from the front and change the stereo image (figure-8: rear ones with inverted "
                          "polarity). The early level stays the same." },
        { "erMicAngle", "How far each microphone turns from the source towards its side (45 = an XY pair, 55 = ORTF). "
                        "No effect with Omni." },
        { "erScatter", "Diffusing walls: share of every reflection that the walls scatter instead of mirroring. Scattered "
                       "sound arrives as a short diffuse burst; higher orders are scattered more. 0 % = mirrors, with every echo distinct." },
        { "dlyFeedback", "Repeats feedback. The feedback path is passive (filters, saturation, cross-feed), so it stays stable below 100 %." },
        { "dlyCross", "Share of the feedback sent to the opposite channel." },
        { "dlyTimeMode", "What a new delay time does. Crossfade: clean change in 40 ms. Glide: pitch bend proportional to the change. Tape: "
                         "the head speeds up and slows down like a machine (an octave at most). Jump: immediate, 3 ms fade. Hold: the "
                         "repeats keep their time until the control rests, then change between two repeats." },
        { "dlyReverse", "Plays every repeat backwards, in chunks of the delay time." },
        { "dlyPitch", "Transposes every repeat, again at every pass: +12 climbs an octave per repeat, -5 falls by fourths, small "
                      "intervals drift. 0 = off. The repeats stay in time from 30 ms up (played backwards they come 30 ms late); the taps of Multi-Tap keep their pitch." },
        { "dlyInterp", "How the delay and ping-pong lines are read between samples (modulation, glides, tape). Hermite: "
                       "smooth when the time moves. Lagrange: flatter at high frequencies for repeats that sit between samples." },
        { "engine", "Current: the v0.7 sound (a designed tail: its level stays level in every band, it never repeats itself, and every held "
                    "note gets the same reverb). Classic 0.6, 0.5, 0.4 and 0.3: the sound of those versions; sessions and presets saved with them load this way." },
        { "freezeMode", "What FREEZE does. Freeze: holds the tail, mutes the input. Infinite: holds the tail and keeps adding the input. "
                        "Near-Infinite: 90 s decay, input on. Kill Input: mutes the input and lets the tail ring out." },
        { "slopes", "Number of decay slopes of the late tail: the energy falls at several rates at once, as in coupled rooms." },
        { "slope2Time", "Decay time of the second slope, as a multiple of Decay." },
        { "slope2Level", "Level of the second slope at the start, relative to the first." },
        { "slope3Time", "Decay time of the third slope, as a multiple of Decay." },
        { "slope3Level", "Level of the third slope at the start, relative to the first." },
        { "shimAmount", "Shimmer: share of the recirculating tail that is transposed at every pass (0 = off). Passive: it never adds energy." },
        { "shimPitch", "Interval of the shimmer, added again at every pass." },
        { "shimTone", "Low-pass on the transposed part of the shimmer." },
        { "convSourceB", "Second impulse response of the morph." },
        { "convMorph", "Moves between the two IRs: levels and decay times in between (not a crossfade of two spaces). Rebuilds the IR." },
        { "sprDecay", "Spring Tank: decay time of the springs. Rebuilds the IR." },
        { "sprEcho", "Spring Tank: time between two echoes at low frequencies (length of the wire). Rebuilds the IR." },
        { "sprTone", "Spring Tank: transition frequency, the highest the springs carry (stiffer wire: brighter). Rebuilds the IR." },
        { "sprCount", "Spring Tank: springs side by side, each slightly different. Rebuilds the IR." },
        { "sprWash", "Spring Tank: irregularity of the wire. Low: distinct chirps. High: they smear into a wash. Rebuilds the IR." },
        { "dlyDuck", "Lowers the repeats while the input is loud." },
        { "ppMono", "Blends the pan law towards linear so repeats keep their levels when folded to mono." },
        { "choRandom", "Seeded random modulation mixed into the LFO: less periodic, reproducible movement." },
        { "flaMode", "Through-zero: the swept path crosses a delayed reference, giving complete cancellation at the zero point." },
        { "cycleGuard", "Protects feedback cycles between nodes when stability cannot be guaranteed. Idle below +12 dBFS." },
        { "protection", "Output protection above +6 dBFS (clipping prevention). Idle in normal use." },
        { "width", "Mid/Side width of the wet signal (0 % mono, 200 % extra wide)." },
        { "convSource", "Impulse response of the convolution node: your file, one of the built-in synthetic IRs (velvet noise, generated here; no "
                        "third-party recordings), or one computed from physics: Spring Tank (a helical wire), Physical Plate (a steel plate, mode by "
                        "mode), Room Designer (a room from its shape and materials)." },
        { "convOrder", "Channel order of 4-channel (true-stereo) files: source left to mic left/right, then source right; or per microphone." },
        { "convReverse", "Plays the impulse response backwards (reverse-reverb swell). Rebuilds the IR." },
        { "convLevel", "Output level of the convolution node. IRs are normalised to unit energy, so 0 dB keeps a noise-like input at about the same loudness." },
        { "convPreDelay", "Delay before the convolution node (and its hybrid tail)." },
        { "convStart", "Skips the beginning of the IR (after its onset). Rebuilds the IR." },
        { "convLength", "Keeps this share of the IR, with a short fade at the cut. Rebuilds the IR." },
        { "convWidth", "Mid/Side width of the convolution node output (0 % mono, 200 % extra wide)." },
        { "convLowCut", "High-pass on the convolution node output (an output filter, not a decay control)." },
        { "convHighCut", "Low-pass on the convolution node output (an output filter, not a decay control)." },
        { "convSplit", "Hybrid mode: time where the IR hands over to the algorithmic tail (it closes as fast as the tail builds up). Rebuilds the IR." },
        { "convTailDecay", "Hybrid mode: multiplies the tail decay measured from the IR (T30 in ten octave bands). Real time." },
        { "convTailLevel", "Hybrid mode: trim of the tail level matched to the IR's late energy. Real time." },
        { "onConv", "Switches the convolution node on or off (20 ms fade)." },
    };
    if (auto it = help.find (id); it != help.end())
        return it->second;
    static const std::map<juce::String, juce::String> switched { { "onEarly", "early reflections" }, { "onLate", "tail" },     { "onDelay", "delay" },
                                                                 { "onPingPong", "ping-pong" },     { "onChorus", "chorus" }, { "onFlanger", "flanger" },
                                                                 { "onDiffusion", "diffuser" } };
    if (auto it = switched.find (id); it != switched.end())
        return "Switches the " + it->second + " on or off (20 ms fade). An effect that is off costs no CPU.";
    if (id.startsWith ("mod") && id.length() >= 7 && juce::CharacterFunctions::isDigit (id[3]))
    {
        const auto slot = id.substring (3, 4);
        if (id.endsWith ("Src"))
            return "Source of slot " + slot + ": an LFO (swings both ways) or the input envelope (0 at -60 dBFS, 1 at 0 dBFS).";
        if (id.endsWith ("Dst"))
            return "Control that slot " + slot + " moves.";
        return "How far slot " + slot + " moves its target along its range (100 % = the whole range).";
    }
    if (id.startsWith ("decEq"))
        return fallback.fromFirstOccurrenceOf ("Decay ", false, false) + ": decay time multiplier of this octave band inside the late network "
               "(x1 = the decay set above). Changes how long the band rings, not its level.";
    if (id.startsWith ("decB"))
        return "Parametric decay band: " + fallback.fromFirstOccurrenceOf ("Band ", true, false)
               + ". Changes the decay time around one frequency (inside the late network, not an output EQ).";
    if (id.startsWith ("geq"))
        return fallback + " (graphic EQ: designed as a whole, so the response follows the sliders).";
    if (id.startsWith ("eq"))
        return fallback + " (parametric EQ band; also editable in the EQ display).";
    return fallback;
}

//==================================================================================================
namespace
{
    /** The label of a control on the panel of its own effect: "Delay Feedback" is "Feedback" there. */
    juce::String shortName (const juce::String& group, const juce::String& name)
    {
        static const std::map<juce::String, juce::String> prefixes { { "Delay", "Delay " },     { "PingPong", "Ping-Pong " },
                                                                     { "Chorus", "Chorus " },   { "Flanger", "Flanger " },
                                                                     { "Diffusion", "Diffuser " }, { "Early", "Early " } };
        const auto it = prefixes.find (group);
        return it != prefixes.end() && name.startsWith (it->second) ? name.substring (it->second.length()) : name;
    }
} // namespace

ModulePanel::ModulePanel (juce::AudioProcessorValueTreeState& state, const juce::String& group, juce::Colour a,
                          const juce::StringArray& excluded)
    : accent (a)
{
    for (const auto& s : params::specs())
    {
        const juce::String id (s.id);
        if (juce::String (s.group) != group || excluded.contains (id))
            continue;
        const juce::String full (s.name);
        const auto tip = parameterTooltip (id, full);
        const auto name = shortName (group, full);
        juce::Component* c = nullptr;
        switch (s.kind)
        {
            case params::Kind::Float:
            case params::Kind::Int:
            {
                auto* knob = new Knob (state, s.id.c_str(), name, accent, tip);
                knob->slider.setTitle (full); // (screen readers get the whole name)
                c = knob;
                break;
            }
            case params::Kind::Bool:   c = new Toggle (state, s.id.c_str(), name.toUpperCase(), tip); break;
            case params::Kind::Choice: c = new ChoiceBox (state, s.id.c_str(), name, tip); break;
        }
        controls.add (c);
        addAndMakeVisible (c);
    }
}

void ModulePanel::paint (juce::Graphics& g)
{
    drawPanel (g, getLocalBounds().toFloat());
    g.setColour (accent.withAlpha (0.8f));
    g.fillRect (getLocalBounds().toFloat().removeFromTop (2.0f).reduced (8.0f, 0.0f));
}

void ModulePanel::resized()
{
    auto r = getLocalBounds().reduced (10, 8);
    const int n = controls.size();
    if (n == 0)
        return;
    const int rows = n > 10 ? 2 : 1;
    const int perRow = (n + rows - 1) / rows;
    const int cellW = r.getWidth() / juce::jmax (1, perRow);
    const int cellH = r.getHeight() / rows;
    for (int i = 0; i < n; ++i)
    {
        const int row = i / perRow, col = i % perRow;
        auto cell = juce::Rectangle<int> (r.getX() + col * cellW, r.getY() + row * cellH, cellW, cellH).reduced (4, 2);
        auto* c = controls[i];
        if (dynamic_cast<Knob*> (c) != nullptr)
            c->setBounds (cell.withSizeKeepingCentre (juce::jmin (cell.getWidth(), 96), cell.getHeight()));
        else
            c->setBounds (cell.withSizeKeepingCentre (juce::jmin (cell.getWidth(), 130), juce::jmin (cell.getHeight(), 48)));
    }
}

//==================================================================================================
namespace
{
    // Display order: input first, then the nodes; destinations: the nodes, then the output.
    constexpr int kMatrix = reverb::kNumNodes + 1;
    int rowSource (int i) noexcept { return i == 0 ? reverb::kInputSource : i - 1; }
    int columnDestination (int i) noexcept { return i < reverb::kNumNodes ? i : reverb::kWetOutput; }
    const char* const kShort[reverb::kNumNodes] = { "EARLY", "TAIL", "DELAY", "P-PONG", "CHORUS", "FLANGER", "DIFFUSE", "CONV" };
    const char* const kSwitchIds[reverb::kNumNodes] = { "onEarly",   "onLate",    "onDelay",     "onPingPong",
                                                        "onChorus",  "onFlanger", "onDiffusion", "onConv" };
    const char* const kSwitchNames[reverb::kNumNodes] = { "EARLY", "TAIL", "DELAY", "PING-PONG", "CHORUS", "FLANGER", "DIFFUSER", "CONVOLUTION" };
    const char* rowName (int src) noexcept { return src == reverb::kInputSource ? "INPUT" : kShort[src]; }
    const char* columnName (int dst) noexcept { return dst == reverb::kWetOutput ? "OUT" : kShort[dst]; }
} // namespace

RoutingPanel::RoutingPanel (juce::AudioProcessorValueTreeState& s) : state (s)
{
    const auto& table = params::specs();
    for (int ri = 0; ri < kMatrix; ++ri)
        for (int ci = 0; ci < kMatrix; ++ci)
        {
            const int src = rowSource (ri), dst = columnDestination (ci);
            const int idx = params::sendIndex (src, dst);
            if (idx < 0)
                continue;
            Cell cell { src, dst, std::make_unique<ParameterSlider>(), nullptr };
            auto& sl = *cell.slider;
            sl.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            sl.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            sl.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
            sl.setColour (juce::Slider::rotarySliderFillColourId, src == reverb::kInputSource ? colours::input : nodeColour (src));
            sl.setPopupDisplayEnabled (true, true, this);
            sl.setTooltip (juce::String (table[(std::size_t) idx].name));
            sl.setTitle (juce::String (table[(std::size_t) idx].name));
            sl.setWantsKeyboardFocus (true);
            sl.setParameterMenu (state, juce::String (table[(std::size_t) idx].id));
            addAndMakeVisible (sl);
            cell.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, juce::String (table[(std::size_t) idx].id), sl);
            if (auto* p = state.getParameter (juce::String (table[(std::size_t) idx].id)))
                sl.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
            cells.push_back (std::move (cell));
        }

    for (int n = 0; n < reverb::kNumNodes; ++n)
        addAndMakeVisible (switches.add (new Toggle (state, kSwitchIds[n], kSwitchNames[n], parameterTooltip (kSwitchIds[n], kSwitchNames[n]))));
    guard = std::make_unique<Toggle> (state, "cycleGuard", "CYCLE GUARD", parameterTooltip ("cycleGuard", "Cycle Guard"));
    addAndMakeVisible (*guard);

    for (int p = 0; p < (int) reverb::RoutingPreset::Count; ++p)
        presetBox.addItem (reverb::routingPresetName ((reverb::RoutingPreset) p), p + 1);
    presetBox.setTextWhenNothingSelected ("Routing presets...");
    presetBox.setTooltip ("Loads a routing graph (send levels and node switches). Effect settings are kept.");
    presetBox.onChange = [this] {
        const int id = presetBox.getSelectedId();
        if (id > 0)
            applyPreset (id - 1);
        presetBox.setSelectedId (0, juce::dontSendNotification);
    };
    addAndMakeVisible (presetBox);
    // v0.5: the same sends drawn as a graph that can be edited with the mouse.
    graphEditor = std::make_unique<RoutingGraphEditor> (state);
    addChildComponent (*graphEditor);
    for (auto* b : { &matrixView, &graphView })
    {
        b->setClickingTogglesState (false);
        addAndMakeVisible (b);
    }
    matrixView.setTooltip ("The sends as a matrix of knobs (rows: sources, columns: destinations).");
    graphView.setTooltip ("The sends as a graph: drag from node to node to connect, click a connection to set its level.");
    matrixView.onClick = [this] { showGraph (false); };
    graphView.onClick = [this] { showGraph (true); };
    showGraph (true);
}

void RoutingPanel::showGraph (bool graph)
{
    graphShown = graph;
    graphEditor->setVisible (graph);
    for (auto& c : cells)
        c.slider->setVisible (! graph);
    matrixView.setToggleState (! graph, juce::dontSendNotification);
    graphView.setToggleState (graph, juce::dontSendNotification);
    repaint();
}

void RoutingPanel::applyPreset (int index)
{
    const OneUndoStep step (state);
    const auto m = reverb::makeRoutingPreset ((reverb::RoutingPreset) index);
    const auto& table = params::specs();
    auto set = [this] (const juce::String& id, float plain) {
        if (auto* p = state.getParameter (id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (plain));
            p->endChangeGesture();
        }
    };
    for (int s = 0; s <= reverb::kNumNodes; ++s)
        for (int d = 0; d <= reverb::kNumNodes; ++d)
        {
            const int idx = params::sendIndex (s, d);
            if (idx >= 0)
                set (juce::String (table[(std::size_t) idx].id), (float) (100.0 * m.send (s, d)));
        }
    for (int n = 0; n < reverb::kNumNodes; ++n)
        set (kSwitchIds[n], m.enabled[(std::size_t) n] ? 1.0f : 0.0f);
}

void RoutingPanel::resized()
{
    auto r = getLocalBounds().reduced (10, 8);
    auto side = r.removeFromRight (190);
    {
        auto views = side.removeFromTop (24);
        matrixView.setBounds (views.removeFromLeft (views.getWidth() / 2 - 2));
        views.removeFromLeft (4);
        graphView.setBounds (views);
        side.removeFromTop (6);
    }
    presetBox.setBounds (side.removeFromTop (28));
    side.removeFromTop (8);
    guard->setBounds (side.removeFromTop (24));
    side.removeFromTop (8);
    const int switchH = juce::jmin (22, side.getHeight() / reverb::kNumNodes); // (the same height for all)
    for (auto* t : switches)
        t->setBounds (side.removeFromTop (switchH));

    if (graphEditor != nullptr)
        graphEditor->setBounds (r.withTrimmedRight (8));
    matrixArea = r.withTrimmedLeft (70).withTrimmedTop (18);
    const int cw = matrixArea.getWidth() / kMatrix, ch = matrixArea.getHeight() / kMatrix;
    for (auto& c : cells)
    {
        int ri = 0, ci = 0;
        for (int i = 0; i < kMatrix; ++i)
        {
            if (rowSource (i) == c.source)
                ri = i;
            if (columnDestination (i) == c.destination)
                ci = i;
        }
        c.slider->setBounds (juce::Rectangle<int> (matrixArea.getX() + ci * cw, matrixArea.getY() + ri * ch, cw, ch).reduced (2));
    }
}

void RoutingPanel::paint (juce::Graphics& g)
{
    drawPanel (g, getLocalBounds().toFloat());
    if (matrixArea.isEmpty() || graphShown)
        return;
    const int cw = matrixArea.getWidth() / kMatrix, ch = matrixArea.getHeight() / kMatrix;
    g.setFont (font (10.0f, true));
    for (int i = 0; i < kMatrix; ++i)
    {
        const int dst = columnDestination (i);
        g.setColour (dst == reverb::kWetOutput ? colours::output : nodeColour (dst));
        g.drawText (columnName (dst), matrixArea.getX() + i * cw, matrixArea.getY() - 16, cw, 14, juce::Justification::centred);
        const int src = rowSource (i);
        g.setColour (src == reverb::kInputSource ? colours::input : nodeColour (src));
        g.drawText (rowName (src), matrixArea.getX() - 70, matrixArea.getY() + i * ch, 64, ch, juce::Justification::centredRight);
    }
    g.setColour (colours::panelEdge.withAlpha (0.5f));
    for (int i = 0; i <= kMatrix; ++i)
    {
        g.drawHorizontalLine (matrixArea.getY() + i * ch, (float) matrixArea.getX(), (float) matrixArea.getX() + kMatrix * cw);
        g.drawVerticalLine (matrixArea.getX() + i * cw, (float) matrixArea.getY(), (float) matrixArea.getY() + kMatrix * ch);
    }
    g.setColour (colours::textMuted);
    g.setFont (font (9.5f));
    g.drawText ("FROM \\ TO", matrixArea.getX() - 70, matrixArea.getY() - 16, 66, 14, juce::Justification::centredRight);
}

} // namespace zygote::ui
