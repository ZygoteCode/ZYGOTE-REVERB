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
    X (dlyTimeMode,    "dlyTimeMode",    "Time Change",      Choice,   0.0f,   4.0f,    0.0f,   0.0f, "",    "Delay") \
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
    X (convSource,     "convSource",     "IR Source",        Choice,   0.0f,  15.0f,    2.0f,   0.0f, "",    "Convolution") \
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
    X (onConv,         "onConv",         "Convolution On",   Bool,     0.0f,   1.0f,    0.0f,   0.0f, "",    "Routing") \
    /* decay EQ (v0.3): T60 multipliers at the ISO octave centres and two parametric decay bands */ \
    X (decEq01,        "decEq01",        "Decay 31 Hz",      Float,   0.25f,   4.0f,    1.0f,   1.0f, "x",   "DecayEq") \
    X (decEq02,        "decEq02",        "Decay 63 Hz",      Float,   0.25f,   4.0f,    1.0f,   1.0f, "x",   "DecayEq") \
    X (decEq03,        "decEq03",        "Decay 125 Hz",     Float,   0.25f,   4.0f,    1.0f,   1.0f, "x",   "DecayEq") \
    X (decEq04,        "decEq04",        "Decay 250 Hz",     Float,   0.25f,   4.0f,    1.0f,   1.0f, "x",   "DecayEq") \
    X (decEq05,        "decEq05",        "Decay 500 Hz",     Float,   0.25f,   4.0f,    1.0f,   1.0f, "x",   "DecayEq") \
    X (decEq06,        "decEq06",        "Decay 1 kHz",      Float,   0.25f,   4.0f,    1.0f,   1.0f, "x",   "DecayEq") \
    X (decEq07,        "decEq07",        "Decay 2 kHz",      Float,   0.25f,   4.0f,    1.0f,   1.0f, "x",   "DecayEq") \
    X (decEq08,        "decEq08",        "Decay 4 kHz",      Float,   0.25f,   4.0f,    1.0f,   1.0f, "x",   "DecayEq") \
    X (decEq09,        "decEq09",        "Decay 8 kHz",      Float,   0.25f,   4.0f,    1.0f,   1.0f, "x",   "DecayEq") \
    X (decEq10,        "decEq10",        "Decay 16 kHz",     Float,   0.25f,   4.0f,    1.0f,   1.0f, "x",   "DecayEq") \
    X (decB1On,        "decB1On",        "Decay Band 1 On",  Bool,     0.0f,   1.0f,    0.0f,   0.0f, "",    "DecayEq") \
    X (decB1Freq,      "decB1Freq",      "Decay Band 1 Freq",Float,   20.0f, 16000.0f, 400.0f, 1000.0f, "Hz", "DecayEq") \
    X (decB1Q,         "decB1Q",         "Decay Band 1 Q",   Float,    0.2f,  12.0f,    1.0f,   1.0f, "",    "DecayEq") \
    X (decB1Scale,     "decB1Scale",     "Decay Band 1",     Float,    0.1f,   4.0f,    1.0f,   1.0f, "x",   "DecayEq") \
    X (decB2On,        "decB2On",        "Decay Band 2 On",  Bool,     0.0f,   1.0f,    0.0f,   0.0f, "",    "DecayEq") \
    X (decB2Freq,      "decB2Freq",      "Decay Band 2 Freq",Float,   20.0f, 16000.0f, 3000.0f, 1000.0f, "Hz", "DecayEq") \
    X (decB2Q,         "decB2Q",         "Decay Band 2 Q",   Float,    0.2f,  12.0f,    1.0f,   1.0f, "",    "DecayEq") \
    X (decB2Scale,     "decB2Scale",     "Decay Band 2",     Float,    0.1f,   4.0f,    1.0f,   1.0f, "x",   "DecayEq") \
    /* modulation EQ (v0.3): chorus / flanger depth below the crossover */ \
    X (modXover,       "modXover",       "Mod Crossover",    Float,   50.0f, 2000.0f, 300.0f, 300.0f, "Hz",  "Modulation") \
    X (modLowDepth,    "modLowDepth",    "Mod Low Depth",    Float,    0.0f, 100.0f,  100.0f,   0.0f, "%",   "Modulation") \
    /* intelligent controls (v0.3) */ \
    X (duckRange,      "duckRange",      "Duck Range",       Float,    0.0f,  24.0f,    0.0f,   0.0f, "dB",  "Smart") \
    X (duckThresh,     "duckThresh",     "Duck Threshold",   Float,  -60.0f,   0.0f,  -24.0f,   0.0f, "dB",  "Smart") \
    X (duckAttack,     "duckAttack",     "Duck Attack",      Float,    0.1f, 100.0f,    5.0f,  10.0f, "ms",  "Smart") \
    X (duckHold,       "duckHold",       "Duck Hold",        Float,    0.0f, 500.0f,   50.0f,  50.0f, "ms",  "Smart") \
    X (duckRelease,    "duckRelease",    "Duck Release",     Float,   20.0f, 2000.0f, 300.0f, 300.0f, "ms",  "Smart") \
    X (duckSource,     "duckSource",     "Duck Source",      Choice,   0.0f,   1.0f,    0.0f,   0.0f, "",    "Smart") \
    X (duckTarget,     "duckTarget",     "Duck Target",      Choice,   0.0f,   2.0f,    2.0f,   0.0f, "",    "Smart") \
    X (tgAmount,       "tgAmount",       "Transient Guard",  Float,    0.0f,  24.0f,    0.0f,   0.0f, "dB",  "Smart") \
    X (tgSensitivity,  "tgSensitivity",  "Guard Sensitivity",Float,    0.0f, 100.0f,   50.0f,   0.0f, "%",   "Smart") \
    X (tgRecovery,     "tgRecovery",     "Guard Recovery",   Float,   10.0f, 500.0f,   80.0f,  80.0f, "ms",  "Smart") \
    X (clrDeEss,       "clrDeEss",       "Clarity De-Ess",   Float,    0.0f,  18.0f,    0.0f,   0.0f, "dB",  "Smart") \
    X (clrDeEssFreq,   "clrDeEssFreq",   "De-Ess Frequency", Float, 3000.0f, 12000.0f, 6000.0f, 6000.0f, "Hz", "Smart") \
    X (clrMud,         "clrMud",         "Clarity Low-Mid",  Float,    0.0f,  12.0f,    0.0f,   0.0f, "dB",  "Smart") \
    X (clrMudFreq,     "clrMudFreq",     "Low-Mid Frequency",Float,  120.0f, 800.0f,  300.0f, 300.0f, "Hz",  "Smart") \
    X (adDepth,        "adDepth",        "Adaptive Damping", Float,    0.0f,  18.0f,    0.0f,   0.0f, "dB",  "Smart") \
    X (adFreq,         "adFreq",         "Damping Frequency",Float,  100.0f, 12000.0f, 2500.0f, 2000.0f, "Hz", "Smart") \
    X (adQ,            "adQ",            "Damping Q",        Float,    0.3f,   8.0f,    1.0f,   1.0f, "",    "Smart") \
    X (adSensitivity,  "adSensitivity",  "Damping Sensitivity",Float,  0.0f, 100.0f,   50.0f,   0.0f, "%",   "Smart") \
    X (adAttack,       "adAttack",       "Damping Attack",   Float,    1.0f, 200.0f,   20.0f,  20.0f, "ms",  "Smart") \
    X (adRelease,      "adRelease",      "Damping Release",  Float,   20.0f, 2000.0f, 300.0f, 300.0f, "ms",  "Smart") \
    X (freezeMod,      "freezeMod",      "Freeze Modulation",Bool,     0.0f,   1.0f,    0.0f,   0.0f, "",    "Reverb") \
    /* v0.4: sound engine (sessions saved by earlier versions load as Classic), freeze modes */ \
    X (engine,         "engine",         "Sound Engine",     Choice,   0.0f,   4.0f,    0.0f,   0.0f, "",    "Reverb") \
    X (freezeMode,     "freezeMode",     "Freeze Mode",      Choice,   0.0f,   3.0f,    0.0f,   0.0f, "",    "Reverb") \
    /* decay slopes: times relative to Decay, levels relative to the first slope */ \
    X (slopes,         "slopes",         "Decay Slopes",     Choice,   0.0f,   2.0f,    0.0f,   0.0f, "",    "Shape") \
    X (slope2Time,     "slope2Time",     "Slope 2 Time",     Float,   0.05f,  10.0f,    2.5f,   1.0f, "x",   "Shape") \
    X (slope2Level,    "slope2Level",    "Slope 2 Level",    Float,  -60.0f,   6.0f,  -15.0f,   0.0f, "dB",  "Shape") \
    X (slope3Time,     "slope3Time",     "Slope 3 Time",     Float,   0.05f,  10.0f,   0.35f,   1.0f, "x",   "Shape") \
    X (slope3Level,    "slope3Level",    "Slope 3 Level",    Float,  -60.0f,   6.0f,   -6.0f,   0.0f, "dB",  "Shape") \
    /* shimmer: pitch-shifted recirculation inside the late network */ \
    X (shimAmount,     "shimAmount",     "Shimmer",          Float,    0.0f, 100.0f,    0.0f,   0.0f, "%",   "Shape") \
    X (shimPitch,      "shimPitch",      "Shimmer Pitch",    Int,    -24.0f,  24.0f,   12.0f,   0.0f, "st",  "Shape") \
    X (shimTone,       "shimTone",       "Shimmer Tone",     Float, 1000.0f, 16000.0f, 7000.0f, 5000.0f, "Hz", "Shape") \
    /* reverse delay */ \
    X (dlyReverse,     "dlyReverse",     "Reverse",          Bool,     0.0f,   1.0f,    0.0f,   0.0f, "",    "Delay") \
    /* IR morphing: second source and position between the two */ \
    X (convSourceB,    "convSourceB",    "IR Source B",      Choice,   0.0f,  15.0f,    4.0f,   0.0f, "",    "Convolution") \
    X (convMorph,      "convMorph",      "IR Morph",         Float,    0.0f, 100.0f,    0.0f,   0.0f, "%",   "Convolution") \
    /* spring tank (IR source "Spring Tank", generated from its physics) */ \
    X (sprDecay,       "sprDecay",       "Spring Decay",     Float,    0.3f,   6.0f,    2.2f,   2.0f, "s",   "Convolution") \
    X (sprEcho,        "sprEcho",        "Spring Echo Time", Float,   15.0f,  90.0f,   42.0f,   0.0f, "ms",  "Convolution") \
    X (sprTone,        "sprTone",        "Spring Transition",Float, 1500.0f, 6000.0f, 4200.0f, 3500.0f, "Hz", "Convolution") \
    X (sprCount,       "sprCount",       "Springs",          Int,      1.0f,   3.0f,    3.0f,   0.0f, "",    "Convolution") \
    X (sprWash,        "sprWash",        "Spring Wash",      Float,    0.0f, 100.0f,   50.0f,   0.0f, "%",   "Convolution") \
    /* v0.5: early-reflection microphones and walls (defaults: the omni pair and plain walls of v0.4) */ \
    X (erMicPattern,   "erMicPattern",   "Mic Pattern",      Choice,   0.0f,   5.0f,    0.0f,   0.0f, "",    "Early") \
    X (erMicAngle,     "erMicAngle",     "Mic Angle",        Float,    0.0f,  90.0f,   45.0f,   0.0f, "deg", "Early") \
    X (erScatter,      "erScatter",      "Wall Diffusion",   Float,    0.0f, 100.0f,  100.0f,   0.0f, "%",   "Early") \
    /* v0.5: tail motion without detuning (rotating feedback matrix, rate: Mod Rate) */ \
    X (motion,         "motion",         "Motion",           Float,    0.0f, 100.0f,    0.0f,   0.0f, "%",   "Reverb") \
    /* v0.5: fractional reads of the delay and ping-pong lines */ \
    X (dlyInterp,      "dlyInterp",      "Delay Interpolation", Choice, 0.0f,  1.0f,    0.0f,   0.0f, "",    "Delay") \
    /* v0.5: Jot's tonal correction of the tail (energy flat over frequency) */ \
    X (toneCorrection, "toneCorrection", "Tone Correction",  Bool,     0.0f,   1.0f,    0.0f,   0.0f, "",    "Reverb") \
    /* v0.5: parametric decay bands as a change of decay rate (dB/s) instead of a multiplier */ \
    X (decBandUnit,    "decBandUnit",    "Decay Band Unit",  Choice,   0.0f,   1.0f,    0.0f,   0.0f, "",    "DecayEq") \
    X (decB1Rate,      "decB1Rate",      "Decay Band 1 Rate",Float,  -60.0f, 240.0f,    0.0f,   0.0f, "dB/s", "DecayEq") \
    X (decB2Rate,      "decB2Rate",      "Decay Band 2 Rate",Float,  -60.0f, 240.0f,    0.0f,   0.0f, "dB/s", "DecayEq") \
    /* v0.5: Adaptive Decay (the damping shortens the decay of its band inside the network) */ \
    X (adMode,         "adMode",         "Damping Mode",     Choice,   0.0f,   1.0f,    0.0f,   0.0f, "",    "Smart") \
    /* v0.5: A/B morph (towards the other compare slot) and MIDI control (session settings, not in presets) */ \
    X (abMorph,        "abMorph",        "A/B Morph",        Float,    0.0f, 100.0f,    0.0f,   0.0f, "%",   "Output") \
    X (midiFreeze,     "midiFreeze",     "MIDI Freeze",      Choice,   0.0f,   2.0f,    0.0f,   0.0f, "",    "Output") \
    X (midiMorphCc,    "midiMorphCc",    "MIDI Morph CC",    Choice,   0.0f,   5.0f,    0.0f,   0.0f, "",    "Output") \
    /* v0.5: tempo pre-delay and the gate on the reverb */ \
    X (preDelaySync,   "preDelaySync",   "Pre-Delay Sync",   Bool,     0.0f,   1.0f,    0.0f,   0.0f, "",    "Reverb") \
    X (preDelayDiv,    "preDelayDiv",    "Pre-Delay Note",   Choice,   0.0f,  18.0f,    5.0f,   0.0f, "",    "Reverb") \
    X (gateOn,         "gateOn",         "Gate",             Bool,     0.0f,   1.0f,    0.0f,   0.0f, "",    "Shape") \
    X (gateThreshold,  "gateThreshold",  "Gate Threshold",   Float,  -80.0f,   0.0f,  -40.0f,   0.0f, "dB",  "Shape") \
    X (gateHold,       "gateHold",       "Gate Hold",        Float,    0.0f, 2000.0f, 300.0f, 300.0f, "ms",  "Shape") \
    X (gateRelease,    "gateRelease",    "Gate Release",     Float,    1.0f, 1000.0f,  40.0f,  60.0f, "ms",  "Shape") \
    X (gateKey,        "gateKey",        "Gate Key",         Choice,   0.0f,   1.0f,    0.0f,   0.0f, "",    "Shape") \
    /* v0.5: the wet bus in mono below a frequency */ \
    X (bassMono,       "bassMono",       "Wet Bass Mono",    Bool,     0.0f,   1.0f,    0.0f,   0.0f, "",    "Output") \
    X (bassMonoFreq,   "bassMonoFreq",   "Bass Mono Below",  Float,   40.0f, 400.0f,  120.0f, 120.0f, "Hz",  "Output") \
    /* v0.5: modulation matrix - two LFOs, an envelope follower of the input, six slots (source, target, amount) */ \
    X (lfo1Shape,      "lfo1Shape",      "LFO 1 Shape",      Choice,   0.0f,   6.0f,    0.0f,   0.0f, "",    "Modulation") \
    X (lfo1Rate,       "lfo1Rate",       "LFO 1 Rate",       Float,   0.01f,  20.0f,    0.5f,   1.0f, "Hz",  "Modulation") \
    X (lfo1Sync,       "lfo1Sync",       "LFO 1 Sync",       Bool,     0.0f,   1.0f,    0.0f,   0.0f, "",    "Modulation") \
    X (lfo1Div,        "lfo1Div",        "LFO 1 Note",       Choice,   0.0f,  18.0f,   14.0f,   0.0f, "",    "Modulation") \
    X (lfo2Shape,      "lfo2Shape",      "LFO 2 Shape",      Choice,   0.0f,   6.0f,    0.0f,   0.0f, "",    "Modulation") \
    X (lfo2Rate,       "lfo2Rate",       "LFO 2 Rate",       Float,   0.01f,  20.0f,    0.13f,   1.0f, "Hz",  "Modulation") \
    X (lfo2Sync,       "lfo2Sync",       "LFO 2 Sync",       Bool,     0.0f,   1.0f,    0.0f,   0.0f, "",    "Modulation") \
    X (lfo2Div,        "lfo2Div",        "LFO 2 Note",       Choice,   0.0f,  18.0f,   17.0f,   0.0f, "",    "Modulation") \
    X (envAttack,      "envAttack",      "Envelope Attack",  Float,    1.0f, 500.0f,   10.0f,  50.0f, "ms",  "Modulation") \
    X (envRelease,     "envRelease",     "Envelope Release", Float,   10.0f, 5000.0f, 300.0f, 400.0f, "ms",  "Modulation") \
    X (mod1Src,        "mod1Src",        "Mod 1 Source",     Choice,   0.0f,   3.0f,    0.0f,   0.0f, "",    "Modulation") \
    X (mod1Dst,        "mod1Dst",        "Mod 1 Target",     Int,      0.0f, 1023.0f,   0.0f,   0.0f, "",    "Modulation") \
    X (mod1Amt,        "mod1Amt",        "Mod 1 Amount",     Float, -100.0f, 100.0f,    0.0f,   0.0f, "%",   "Modulation") \
    X (mod2Src,        "mod2Src",        "Mod 2 Source",     Choice,   0.0f,   3.0f,    0.0f,   0.0f, "",    "Modulation") \
    X (mod2Dst,        "mod2Dst",        "Mod 2 Target",     Int,      0.0f, 1023.0f,   0.0f,   0.0f, "",    "Modulation") \
    X (mod2Amt,        "mod2Amt",        "Mod 2 Amount",     Float, -100.0f, 100.0f,    0.0f,   0.0f, "%",   "Modulation") \
    X (mod3Src,        "mod3Src",        "Mod 3 Source",     Choice,   0.0f,   3.0f,    0.0f,   0.0f, "",    "Modulation") \
    X (mod3Dst,        "mod3Dst",        "Mod 3 Target",     Int,      0.0f, 1023.0f,   0.0f,   0.0f, "",    "Modulation") \
    X (mod3Amt,        "mod3Amt",        "Mod 3 Amount",     Float, -100.0f, 100.0f,    0.0f,   0.0f, "%",   "Modulation") \
    X (mod4Src,        "mod4Src",        "Mod 4 Source",     Choice,   0.0f,   3.0f,    0.0f,   0.0f, "",    "Modulation") \
    X (mod4Dst,        "mod4Dst",        "Mod 4 Target",     Int,      0.0f, 1023.0f,   0.0f,   0.0f, "",    "Modulation") \
    X (mod4Amt,        "mod4Amt",        "Mod 4 Amount",     Float, -100.0f, 100.0f,    0.0f,   0.0f, "%",   "Modulation") \
    X (mod5Src,        "mod5Src",        "Mod 5 Source",     Choice,   0.0f,   3.0f,    0.0f,   0.0f, "",    "Modulation") \
    X (mod5Dst,        "mod5Dst",        "Mod 5 Target",     Int,      0.0f, 1023.0f,   0.0f,   0.0f, "",    "Modulation") \
    X (mod5Amt,        "mod5Amt",        "Mod 5 Amount",     Float, -100.0f, 100.0f,    0.0f,   0.0f, "%",   "Modulation") \
    X (mod6Src,        "mod6Src",        "Mod 6 Source",     Choice,   0.0f,   3.0f,    0.0f,   0.0f, "",    "Modulation") \
    X (mod6Dst,        "mod6Dst",        "Mod 6 Target",     Int,      0.0f, 1023.0f,   0.0f,   0.0f, "",    "Modulation") \
    X (mod6Amt,        "mod6Amt",        "Mod 6 Amount",     Float, -100.0f, 100.0f,    0.0f,   0.0f, "%",   "Modulation") \
    /* v0.5: surround and immersive layouts (up to 9.1.6): wet levels of the other speakers */ \
    X (centerWet,      "centerWet",      "Centre Wet",       Float,  -60.0f,   6.0f,   -6.0f,   0.0f, "dB",  "Output") \
    X (surroundWet,    "surroundWet",    "Surround Wet",     Float,  -60.0f,   6.0f,    0.0f,   0.0f, "dB",  "Output") \
    X (heightWet,      "heightWet",      "Height Wet",       Float,  -60.0f,   6.0f,   -3.0f,   0.0f, "dB",  "Output") \
    /* v0.5: IR sources computed from physics - the plate and the room designer */ \
    X (plSize,         "plSize",         "Plate Size",       Float,    0.0f, 100.0f,   50.0f,   0.0f, "%",   "Convolution") \
    X (plDecay,        "plDecay",        "Plate Decay",      Float,    0.5f,  10.0f,    3.5f,   3.0f, "s",   "Convolution") \
    X (plDamping,      "plDamping",      "Plate Damping",    Float, 1000.0f, 12000.0f, 4000.0f, 4000.0f, "Hz", "Convolution") \
    X (plWidth,        "plWidth",        "Plate Pickups",    Float,    0.0f, 100.0f,   70.0f,   0.0f, "%",   "Convolution") \
    X (rdWidth,        "rdWidth",        "Room Width",       Float,    2.0f,  50.0f,   12.0f,  12.0f, "m",   "Convolution") \
    X (rdLength,       "rdLength",       "Room Length",      Float,    2.0f,  80.0f,   20.0f,  20.0f, "m",   "Convolution") \
    X (rdHeight,       "rdHeight",       "Room Height",      Float,    2.0f,  30.0f,    8.0f,   6.0f, "m",   "Convolution") \
    X (rdWalls,        "rdWalls",        "Walls",            Choice,   0.0f,   9.0f,    2.0f,   0.0f, "",    "Convolution") \
    X (rdFloor,        "rdFloor",        "Floor",            Choice,   0.0f,   9.0f,    3.0f,   0.0f, "",    "Convolution") \
    X (rdCeiling,      "rdCeiling",      "Ceiling",          Choice,   0.0f,   9.0f,    2.0f,   0.0f, "",    "Convolution") \
    X (rdDistance,     "rdDistance",     "Room Distance",    Float,    0.0f, 100.0f,   40.0f,   0.0f, "%",   "Convolution") \
    /* v0.5: vintage digital character - the converters of an early digital reverb around the reverb nodes */ \
    X (vinOn,          "vinOn",          "Vintage Digital",  Bool,     0.0f,   1.0f,    0.0f,   0.0f, "",    "Shape") \
    X (vinRate,        "vinRate",        "Converter Clock",  Float, 4000.0f, 40000.0f, 24000.0f, 16000.0f, "Hz", "Shape") \
    X (vinBits,        "vinBits",        "Converter Bits",   Int,      6.0f,  16.0f,   12.0f,   0.0f, "bit", "Shape") \
    X (vinAlias,       "vinAlias",       "Aliasing",         Float,    0.0f, 100.0f,   25.0f,   0.0f, "%",   "Shape") \
    X (dlyPitch,       "dlyPitch",       "Repeat Pitch",     Int,    -24.0f,  24.0f,    0.0f,   0.0f, "st",  "Delay") \
    /* v0.7: the chorus of the classic boxes (one LFO, the right side ahead by a fixed angle) */ \
    X (choMode,        "choMode",        "Chorus Mode",      Choice,   0.0f,   1.0f,    0.0f,   0.0f, "",    "Chorus") \
    X (choPhase,       "choPhase",       "Chorus Stereo Phase", Float, 0.0f, 180.0f,   90.0f,   0.0f, "deg", "Chorus")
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

/** Parametric EQ parameters (v0.3) follow the sends. Slots: input (feeds the graph), early,
    late, delay (delay and ping-pong outputs), output (wet bus), feedback (inside the delay and
    ping-pong loops, 3 bands). IDs: eq<Slot>On, eq<Slot>B<k><Field>, e.g. "eqOutB1Freq". */
enum class EqSlot : int { Input = 0, Early, Late, Delay, Output, Feedback, Count };
inline constexpr int kEqSlots = (int) EqSlot::Count;
inline constexpr int kEqMaxBands = 8;
enum class EqField : int { On = 0, Type, Freq, Gain, Q, Stereo, Count };
inline constexpr int kEqFields = (int) EqField::Count;
[[nodiscard]] constexpr int eqSlotBands (int slot) noexcept { return slot == (int) EqSlot::Feedback ? 3 : kEqMaxBands; }
const char* eqSlotId (int slot) noexcept;   // "In", "Er", "Late", "Dly", "Out", "Fb"
const char* eqSlotName (int slot) noexcept; // "Input", "Early", ...
int eqOnIndex (int slot) noexcept;
int eqBandIndex (int slot, int band, EqField field) noexcept;

/** Graphic EQ parameters (v0.3) follow: input and output. IDs geq<Slot>Bands / Range / Stereo
    and geq<Slot>S01 .. S31 (sliders in % of the range, one per ISO 1/3-octave slot). */
enum class GeqSlot : int { Input = 0, Output, Count };
inline constexpr int kGeqSlots = (int) GeqSlot::Count;
enum class GeqField : int { Bands = 0, Range, Stereo, Count };
int geqIndex (int slot, GeqField field) noexcept;
int geqSliderIndex (int slot, int isoSlot) noexcept;

/** Choice lists shared by the generated parameters (and the GUI). */
const std::vector<std::string>& eqTypeNames();
const std::vector<std::string>& eqStereoNames();

/** Full table (fixed parameters, then sends). Built once; thread-safe after first use. */
const std::vector<Spec>& specs();

/** Musical note divisions for tempo sync (labels and lengths in quarter notes). */
const std::vector<std::string>& noteDivisionNames();

/** v0.5 modulation matrix: the parameters a slot can modulate (indices into specs()), in a fixed
    order: the bands of the parametric EQs (frequency, gain, Q), the graphic EQ sliders, the sends, then
    every continuous or integer parameter of the fixed table except the matrix's own and those an
    impulse response is built from (buildsImpulse). Later versions only append, so a saved target index
    keeps its meaning. */
const std::vector<int>& modulationTargets();
/** Parameters the impulse response of the convolution node is built from, off the audio thread: they
    can be set and automated, but not modulated from block to block. */
bool buildsImpulse (int index) noexcept;
inline constexpr int kModSlots = 6;
int modSourceIndex (int slot) noexcept; // parameter index of slot's source / target / amount
int modTargetIndex (int slot) noexcept;
int modAmountIndex (int slot) noexcept;
double noteDivisionBeats (int index) noexcept;

/** Default send matrix of a fresh instance (Classic Serial routing). */
double defaultSend (int source, int destination) noexcept;

} // namespace zygote::reverb::params
