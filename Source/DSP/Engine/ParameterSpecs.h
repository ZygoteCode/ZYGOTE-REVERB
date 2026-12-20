#pragma once

#include "DSP/Routing/InteractionMatrix.h"

#include <array>
#include <string>
#include <vector>

namespace zygote::reverb::params
{
/** Parameter model of the plug-in, independent of JUCE so that the mapping to the engine can be
    tested without a host (docs/PARAMETERS.md). IDs are stable: hosts store automation and
    sessions by ID — never rename or reuse one. */
enum class Kind
{
    Float,
    Bool,
    Choice,
    Int,
};

struct Spec
{
    std::string id;
    std::string name;
    Kind kind = Kind::Float;
    float min = 0.0f, max = 1.0f, def = 0.0f;
    float skewCentre = 0.0f;       // value placed at the middle of the control (0 = linear)
    std::string unit;
    std::vector<std::string> choices;
    std::string group;             // UI section
};

// clang-format off
#define ZYGOTE_REVERB_PARAMS(X) \
    /* global and output */ \
    X (inputGain,      "inputGain",      "Input",            Float,  -24.0f,  24.0f,    0.0f,   0.0f, "dB",  "Output") \
    X (dry,            "dry",            "Dry",              Float,  -60.0f,   6.0f,    0.0f,   0.0f, "dB",  "Output") \
    X (wet,            "wet",            "Wet",              Float,  -60.0f,   6.0f,   -6.0f,   0.0f, "dB",  "Output") \
    X (outputGain,     "outputGain",     "Output",           Float,  -24.0f,  24.0f,    0.0f,   0.0f, "dB",  "Output") \
    X (width,          "width",          "Width",            Float,    0.0f, 200.0f,  100.0f,   0.0f, "%",   "Output") \
    X (wetLowCut,      "wetLowCut",      "Wet Low Cut",      Float,   20.0f, 1000.0f,  20.0f, 120.0f, "Hz",  "Output") \
    X (wetHighCut,     "wetHighCut",     "Wet High Cut",     Float, 1000.0f, 20000.0f, 20000.0f, 6000.0f, "Hz", "Output") \
    X (cycleGuard,     "cycleGuard",     "Cycle Guard",      Bool,     0.0f,   1.0f,    1.0f,   0.0f, "",    "Routing") \
    X (protection,     "protection",     "Output Protection",Bool,     0.0f,   1.0f,    1.0f,   0.0f, "",    "Output") \
    X (bypass,         "bypass",         "Bypass",           Bool,     0.0f,   1.0f,    0.0f,   0.0f, "",    "Output") \
    /* space: algorithm, late tail, decay EQ */ \
    X (algorithm,      "algorithm",      "Algorithm",        Choice,   0.0f,   5.0f,    2.0f,   0.0f, "",    "Reverb") \
    X (size,           "size",           "Size",             Float,    0.0f, 100.0f,   50.0f,   0.0f, "%",   "Reverb") \
    X (decay,          "decay",          "Decay",            Float,    0.1f,  30.0f,    2.5f,   2.0f, "s",   "Reverb") \
    X (lowDecay,       "lowDecay",       "Low Decay",        Float,   0.25f,   4.0f,    1.2f,   1.0f, "x",   "Reverb") \
    X (highDecay,      "highDecay",      "High Decay",       Float,    0.1f,   2.0f,   0.55f,  0.45f, "x",   "Reverb") \
    X (lowCross,       "lowCross",       "Low Crossover",    Float,   50.0f, 1000.0f, 250.0f, 250.0f, "Hz",  "Reverb") \
    X (highCross,      "highCross",      "High Crossover",   Float, 1000.0f, 16000.0f, 4500.0f, 4000.0f, "Hz", "Reverb") \
    X (preDelay,       "preDelay",       "Pre-Delay",        Float,    0.0f, 500.0f,   20.0f,  60.0f, "ms",  "Reverb") \
    X (diffusion,      "diffusion",      "Diffusion",        Float,    0.0f, 100.0f,   70.0f,   0.0f, "%",   "Reverb") \
    X (modulation,     "modulation",     "Modulation",       Float,    0.0f, 100.0f,   30.0f,   0.0f, "%",   "Reverb") \
    X (modRate,        "modRate",        "Mod Rate",         Float,   0.05f,   5.0f,    0.5f,   0.6f, "Hz",  "Reverb") \
    X (quality,        "quality",        "Density",          Choice,   0.0f,   2.0f,    1.0f,   0.0f, "",    "Reverb") \
    X (freeze,         "freeze",         "Freeze",           Bool,     0.0f,   1.0f,    0.0f,   0.0f, "",    "Reverb") \
    X (lateLevel,      "lateLevel",      "Tail Level",       Float,  -24.0f,  12.0f,    0.0f,   0.0f, "dB",  "Reverb") \
    /* early reflections */ \
    X (earlyLevel,     "earlyLevel",     "Early Level",      Float,  -24.0f,  12.0f,    0.0f,   0.0f, "dB",  "Early") \
    X (earlyShape,     "earlyShape",     "Room Shape",       Float,    0.0f, 100.0f,   50.0f,   0.0f, "%",   "Early") \
    X (earlyDistance,  "earlyDistance",  "Distance",         Float,    0.0f, 100.0f,   40.0f,   0.0f, "%",   "Early") \
    X (earlySpread,    "earlySpread",    "Early Width",      Float,    0.0f, 100.0f,   50.0f,   0.0f, "%",   "Early") \
    X (earlyDamping,   "earlyDamping",   "Early Damping",    Float, 1000.0f, 20000.0f, 9000.0f, 5000.0f, "Hz", "Early") \
    /* delay */ \
    X (dlyMode,        "dlyMode",        "Delay Mode",       Choice,   0.0f,   2.0f,    0.0f,   0.0f, "",    "Delay") \
    X (dlySync,        "dlySync",        "Delay Sync",       Bool,     0.0f,   1.0f,    1.0f,   0.0f, "",    "Delay") \
    X (dlyTimeL,       "dlyTimeL",       "Delay Time L",     Float,    1.0f, 4000.0f, 375.0f, 400.0f, "ms",  "Delay") \
    X (dlyTimeR,       "dlyTimeR",       "Delay Time R",     Float,    1.0f, 4000.0f, 375.0f, 400.0f, "ms",  "Delay") \
    X (dlyDivL,        "dlyDivL",        "Delay Note L",     Choice,   0.0f,  18.0f,   10.0f,   0.0f, "",    "Delay") \
    X (dlyDivR,        "dlyDivR",        "Delay Note R",     Choice,   0.0f,  18.0f,   10.0f,   0.0f, "",    "Delay") \
    X (dlyFeedback,    "dlyFeedback",    "Delay Feedback",   Float,    0.0f,  98.0f,   35.0f,   0.0f, "%",   "Delay") \
    X (dlyCross,       "dlyCross",       "Cross Feedback",   Float,    0.0f, 100.0f,    0.0f,   0.0f, "%",   "Delay") \
    X (dlyLowCut,      "dlyLowCut",      "Delay Low Cut",    Float,   10.0f, 2000.0f,  80.0f, 200.0f, "Hz",  "Delay") \
    X (dlyHighCut,     "dlyHighCut",     "Delay High Cut",   Float,  500.0f, 20000.0f, 9000.0f, 4000.0f, "Hz", "Delay") \
    X (dlyDrive,       "dlyDrive",       "Delay Drive",      Float,    0.0f, 100.0f,    0.0f,   0.0f, "%",   "Delay") \
    X (dlyDiffusion,   "dlyDiffusion",   "Delay Diffusion",  Float,    0.0f, 100.0f,    0.0f,   0.0f, "%",   "Delay") \
    X (dlyWow,         "dlyWow",         "Wow",              Float,    0.0f, 100.0f,    0.0f,   0.0f, "%",   "Delay") \
    X (dlyFlutter,     "dlyFlutter",     "Flutter",          Float,    0.0f, 100.0f,    0.0f,   0.0f, "%",   "Delay") \
    X (dlyDuck,        "dlyDuck",        "Delay Ducking",    Float,    0.0f,  24.0f,    0.0f,   0.0f, "dB",  "Delay") \
    X (dlyDuckThresh,  "dlyDuckThresh",  "Duck Threshold",   Float,  -60.0f,   0.0f,  -30.0f,   0.0f, "dB",  "Delay") \
    X (dlyTimeMode,    "dlyTimeMode",    "Time Change",      Choice,   0.0f,   1.0f,    0.0f,   0.0f, "",    "Delay") \
    X (dlyFreeze,      "dlyFreeze",      "Delay Freeze",     Bool,     0.0f,   1.0f,    0.0f,   0.0f, "",    "Delay") \
    X (dlyTap1,        "dlyTap1",        "Tap 1/4",          Float,    0.0f, 100.0f,    0.0f,   0.0f, "%",   "Delay") \
    X (dlyTap2,        "dlyTap2",        "Tap 1/2",          Float,    0.0f, 100.0f,    0.0f,   0.0f, "%",   "Delay") \
    X (dlyTap3,        "dlyTap3",        "Tap 3/4",          Float,    0.0f, 100.0f,    0.0f,   0.0f, "%",   "Delay") \
    X (dlyTap4,        "dlyTap4",        "Tap 3/2",          Float,    0.0f, 100.0f,    0.0f,   0.0f, "%",   "Delay") \
    /* ping-pong */ \
    X (ppInput,        "ppInput",        "Ping-Pong Input",  Choice,   0.0f,   2.0f,    0.0f,   0.0f, "",    "PingPong") \
    X (ppStages,       "ppStages",       "Stages",           Int,      2.0f,   4.0f,    2.0f,   0.0f, "",    "PingPong") \
    X (ppSync,         "ppSync",         "Ping-Pong Sync",   Bool,     0.0f,   1.0f,    1.0f,   0.0f, "",    "PingPong") \
    X (ppTime,         "ppTime",         "Ping-Pong Time",   Float,    1.0f, 2000.0f, 250.0f, 300.0f, "ms",  "PingPong") \
    X (ppDiv,          "ppDiv",          "Ping-Pong Note",   Choice,   0.0f,  18.0f,    8.0f,   0.0f, "",    "PingPong") \
    X (ppAsym,         "ppAsym",         "Asymmetry",        Float,  -50.0f,  50.0f,    0.0f,   0.0f, "%",   "PingPong") \
    X (ppFeedback,     "ppFeedback",     "Ping-Pong Feedback",Float,   0.0f,  98.0f,   50.0f,   0.0f, "%",   "PingPong") \
    X (ppWidth,        "ppWidth",        "Ping-Pong Width",  Float,    0.0f, 100.0f,  100.0f,   0.0f, "%",   "PingPong") \
    X (ppMono,         "ppMono",         "Mono Compat",      Float,    0.0f, 100.0f,    0.0f,   0.0f, "%",   "PingPong") \
    X (ppLowCut,       "ppLowCut",       "Ping-Pong Low Cut",Float,   10.0f, 2000.0f, 100.0f, 200.0f, "Hz",  "PingPong") \
    X (ppHighCut,      "ppHighCut",      "Ping-Pong High Cut",Float, 500.0f, 20000.0f, 8000.0f, 4000.0f, "Hz", "PingPong") \
    X (ppDiffusion,    "ppDiffusion",    "Ping-Pong Diffusion",Float,  0.0f, 100.0f,    0.0f,   0.0f, "%",   "PingPong") \
    X (ppMod,          "ppMod",          "Ping-Pong Mod",    Float,    0.0f, 100.0f,    0.0f,   0.0f, "%",   "PingPong") \
    X (ppFreeze,       "ppFreeze",       "Ping-Pong Freeze", Bool,     0.0f,   1.0f,    0.0f,   0.0f, "",    "PingPong") \
    /* chorus */ \
    X (choVoices,      "choVoices",      "Voices",           Int,      1.0f,   8.0f,    3.0f,   0.0f, "",    "Chorus") \
    X (choDelay,       "choDelay",       "Chorus Delay",     Float,    1.0f,  40.0f,   14.0f,   0.0f, "ms",  "Chorus") \
    X (choSpread,      "choSpread",      "Voice Spread",     Float,    0.0f,  20.0f,    6.0f,   0.0f, "ms",  "Chorus") \
    X (choDepth,       "choDepth",       "Chorus Depth",     Float,    0.0f,  10.0f,    2.5f,   2.0f, "ms",  "Chorus") \
    X (choRate,        "choRate",        "Chorus Rate",      Float,   0.01f,  10.0f,   0.35f,   0.6f, "Hz",  "Chorus") \
    X (choShape,       "choShape",       "Chorus Shape",     Choice,   0.0f,   4.0f,    0.0f,   0.0f, "",    "Chorus") \
    X (choRandom,      "choRandom",      "Randomness",       Float,    0.0f, 100.0f,   25.0f,   0.0f, "%",   "Chorus") \
    X (choStereo,      "choStereo",      "Chorus Width",     Float,    0.0f, 100.0f,  100.0f,   0.0f, "%",   "Chorus") \
    X (choFeedback,    "choFeedback",    "Chorus Feedback",  Float,  -70.0f,  70.0f,    0.0f,   0.0f, "%",   "Chorus") \
    /* flanger */ \
    X (flaMode,        "flaMode",        "Flanger Mode",     Choice,   0.0f,   1.0f,    0.0f,   0.0f, "",    "Flanger") \
    X (flaManual,      "flaManual",      "Manual",           Float,    0.1f,  10.0f,    2.0f,   2.0f, "ms",  "Flanger") \
    X (flaDepth,       "flaDepth",       "Flanger Depth",    Float,    0.0f, 100.0f,   80.0f,   0.0f, "%",   "Flanger") \
    X (flaRate,        "flaRate",        "Flanger Rate",     Float,   0.01f,  10.0f,   0.25f,   0.5f, "Hz",  "Flanger") \
    X (flaShape,       "flaShape",       "Flanger Shape",    Choice,   0.0f,   4.0f,    1.0f,   0.0f, "",    "Flanger") \
    X (flaFeedback,    "flaFeedback",    "Flanger Feedback", Float,  -95.0f,  95.0f,    0.0f,   0.0f, "%",   "Flanger") \
    X (flaMix,         "flaMix",         "Flanger Mix",      Float, -100.0f, 100.0f,  100.0f,   0.0f, "%",   "Flanger") \
    X (flaPhase,       "flaPhase",       "Stereo Phase",     Float,    0.0f, 180.0f,   90.0f,   0.0f, "deg", "Flanger") \
    /* diffusion node */ \
    X (difAmount,      "difAmount",      "Diffuser Amount",  Float,    0.0f, 100.0f,   60.0f,   0.0f, "%",   "Diffusion") \
    X (difStages,      "difStages",      "Diffuser Stages",  Int,      2.0f,   8.0f,    6.0f,   0.0f, "",    "Diffusion") \
    X (difSize,        "difSize",        "Diffuser Size",    Float,    2.0f,  60.0f,   18.0f,  15.0f, "ms",  "Diffusion") \
    /* convolution node (v0.2): source / order / start / length / reverse / mode / split rebuild the kernel off the audio thread */ \
    X (convMode,       "convMode",       "Conv Mode",        Choice,   0.0f,   1.0f,    0.0f,   0.0f, "",    "Convolution") \
    X (convSource,     "convSource",     "IR Source",        Choice,   0.0f,  12.0f,    2.0f,   0.0f, "",    "Convolution") \
    X (convOrder,      "convOrder",      "4-Channel Order",  Choice,   0.0f,   1.0f,    0.0f,   0.0f, "",    "Convolution") \
    X (convLevel,      "convLevel",      "Conv Level",       Float,  -24.0f,  12.0f,    0.0f,   0.0f, "dB",  "Convolution") \
    X (convPreDelay,   "convPreDelay",   "Conv Pre-Delay",   Float,    0.0f, 500.0f,    0.0f,  60.0f, "ms",  "Convolution") \
    X (convStart,      "convStart",      "IR Start",         Float,    0.0f, 500.0f,    0.0f,  60.0f, "ms",  "Convolution") \
    X (convLength,     "convLength",     "IR Length",        Float,    1.0f, 100.0f,  100.0f,   0.0f, "%",   "Convolution") \
    X (convReverse,    "convReverse",    "IR Reverse",       Bool,     0.0f,   1.0f,    0.0f,   0.0f, "",    "Convolution") \
    X (convLowCut,     "convLowCut",     "Conv Low Cut",     Float,   20.0f, 1000.0f,  20.0f, 120.0f, "Hz",  "Convolution") \
    X (convHighCut,    "convHighCut",    "Conv High Cut",    Float, 1000.0f, 20000.0f, 20000.0f, 6000.0f, "Hz", "Convolution") \
    X (convWidth,      "convWidth",      "Conv Width",       Float,    0.0f, 200.0f,  100.0f,   0.0f, "%",   "Convolution") \
    X (convSplit,      "convSplit",      "Hybrid Split",     Float,   40.0f, 500.0f,   80.0f, 120.0f, "ms",  "Convolution") \
    X (convTailDecay,  "convTailDecay",  "Hybrid Decay",     Float,   0.25f,   4.0f,    1.0f,   1.0f, "x",   "Convolution") \
    X (convTailLevel,  "convTailLevel",  "Hybrid Tail Level",Float,  -24.0f,  12.0f,    0.0f,   0.0f, "dB",  "Convolution") \
    /* node switches */ \
    X (onEarly,        "onEarly",        "Early On",         Bool,     0.0f,   1.0f,    1.0f,   0.0f, "",    "Routing") \
    X (onLate,         "onLate",         "Tail On",          Bool,     0.0f,   1.0f,    1.0f,   0.0f, "",    "Routing") \
    X (onDelay,        "onDelay",        "Delay On",         Bool,     0.0f,   1.0f,    0.0f,   0.0f, "",    "Routing") \
    X (onPingPong,     "onPingPong",     "Ping-Pong On",     Bool,     0.0f,   1.0f,    0.0f,   0.0f, "",    "Routing") \
    X (onChorus,       "onChorus",       "Chorus On",        Bool,     0.0f,   1.0f,    0.0f,   0.0f, "",    "Routing") \
    X (onFlanger,      "onFlanger",      "Flanger On",       Bool,     0.0f,   1.0f,    0.0f,   0.0f, "",    "Routing") \
    X (onDiffusion,    "onDiffusion",    "Diffuser On",      Bool,     0.0f,   1.0f,    0.0f,   0.0f, "",    "Routing") \
    X (onConv,         "onConv",         "Convolution On",   Bool,     0.0f,   1.0f,    0.0f,   0.0f, "",    "Routing")
// clang-format on

enum Index : int
{
#define ZYGOTE_REVERB_INDEX(name, id, label, kind, mn, mx, df, sk, unit, group) name,
    ZYGOTE_REVERB_PARAMS (ZYGOTE_REVERB_INDEX)
#undef ZYGOTE_REVERB_INDEX
    kNumFixed
};

/** Send parameters follow the fixed ones: one per (source, destination) pair, sources = nodes +
    input, destinations = nodes + wet output, without self-sends and without input -> output
    (that is the Dry control). */
inline constexpr int kNumSendSources = kNumNodes + 1;
inline constexpr int kNumSendDestinations = kNumNodes + 1;

/** Index of the send parameter source -> destination, or -1 if the pair has none. */
int sendIndex (int source, int destination) noexcept;
int numParameters() noexcept;

/** Full table (fixed parameters, then sends). Built once; thread-safe after first use. */
const std::vector<Spec>& specs();

/** Musical note divisions for tempo sync (labels and lengths in quarter notes). */
const std::vector<std::string>& noteDivisionNames();
double noteDivisionBeats (int index) noexcept;

/** Default send matrix of a fresh instance (Classic Serial routing). */
double defaultSend (int source, int destination) noexcept;

} // namespace zygote::reverb::params
