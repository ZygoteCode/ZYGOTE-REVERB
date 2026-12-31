#pragma once

#include "DSP/Analysis/Space/EchoFinder.h"
#include "DSP/Analysis/Space/RoomFinder.h"
#include "DSP/Analysis/Space/SweepFinder.h"

#include <functional>
#include <string>
#include <utility>

namespace zygote::reverb::space
{
/** What was heard on a recording, in the terms of physics. */
struct Findings
{
    bool valid = false;
    std::string problem;     // why not
    double seconds = 0.0;    // analysed
    bool stereo = false;
    Echo echo;
    Sweep sweep;
    Room room;
    bool reverberant = false; // there is a room worth copying
};

/** The same as settings of the plug-in. */
struct Plan
{
    bool valid = false;
    // Space
    int algorithm = 2;
    double size = 50.0, preDelayMs = 20.0, earlyDb = 0.0; // Early Level over Tail Level
    // Tail
    std::array<double, Room::kOctaves> t60 {};            // wanted, 63 Hz .. 16 kHz
    double decay = 2.0, lowDecay = 1.0, highDecay = 1.0;
    std::array<double, 10> decayEq { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 };
    // Tone and level
    std::array<double, 8> toneDb {};                      // bands of the Early and Late EQs, 63 Hz .. 8 kHz
    double reverbDb = -12.0;                              // Wet for the reverb alone
    double width = 100.0;
    bool ownWidth = false;                                // Width takes the effects too: with one the reverb is narrowed in its own EQ
    // Effects, their levels and feedbacks corrected for our engine
    Echo echo;
    Sweep sweep;
    // How closely the plug-in, played with the direct sound, measures like the recording
    double match = 0.0;                                   // 0 .. 1
    double decayErrorPercent = 0.0, levelErrorDb = 0.0;   // typical, over the octaves that are heard
    std::array<double, Room::kOctaves> playedT60 {}, playedDb {}; // what the same ears hear on the plug-in
};

/** What is to be taken over. A part that is chosen becomes what it is on the recording, also when there is nothing of the kind on it: no reverb,
    no echo, no chorus. One that is not chosen stays as its user has it. */
struct Choice
{
    bool space = true, tail = true, tone = true, width = true, level = true, echo = true, sweep = true;
};

/** Called with 0 .. 1 and a few words now and then. */
using Progress = std::function<void (double, const char*)>;

struct Options
{
    bool neural = true;        // the ear; false: the rule
    double mostSeconds = 30.0; // of the recording
};

/** "Take the space" (docs/SPACE.md): everything it does, for a background thread. */
class SpaceFinder
{
public:
    /** Listens to a recording (one or two channels). */
    Findings listen (const std::vector<std::vector<float>>& channels, double sampleRate, const Options& options, Cancel cancel = nullptr, const Progress& progress = {});

    /** Turns the findings into settings: chooses the model and the size whose reflections come closest, then plays the direct sound of the
        recording through our own engine, measures the result with the same ears and corrects the settings until both measure the same.
        What the ears get wrong they get wrong twice, so it cancels. The findings gain from it too: ask for them again afterwards. */
    Plan plan (Cancel cancel = nullptr, const Progress& progress = {});

    /** (index in params::specs(), value) for what is chosen. `own`: all values as the user has them, so that what is not chosen can go on
        sounding as before when Wet and Dry change; without them the rest is taken to be at its defaults and silent. */
    [[nodiscard]] static std::vector<std::pair<int, float>> values (const Findings& f, const Plan& p, const Choice& c, const std::vector<float>* own = nullptr);

    [[nodiscard]] const Findings& findings() const noexcept { return found; }
    /** The recording without its space, as far as it could be freed of it. */
    [[nodiscard]] const Recording& direct() const noexcept { return directOf; }

private:
    /** Listens to the room behind these effects: room and direct sound of `found`. `first`: tells whether the repeats go through it. */
    void listenBehind (Echo& echo, const Sweep& sweep, bool first, Cancel cancel);

    using Moments = std::array<double, Room::kMoments>;
    /** One of our models at one size: how its first reflections and its tail are spread over time in the octaves from 500 Hz to 4 kHz. */
    struct Shape
    {
        int algorithm = 0;
        double size = 50.0;
        std::array<Moments, 4> early {}, late {}; // energy over that of the direct sound, without pre-delay, levels at 0 dB
    };
    void prepareShapes (const Plan& p, Cancel cancel);
    /** What a shape does with this pre-delay and balance: shares as in Room::arrival; the energy over the direct sound of each octave. */
    Moments shapeAt (const Shape& s, double preDelayMs, double earlyDb, std::array<double, 4>* levels = nullptr) const;
    /** Model, size, pre-delay and balance whose reverberation arrives like `wanted`. `keep`: the model and the size stay. */
    void chooseStructure (Plan& p, const Moments& wanted, bool keep) const;
    void shapeDecay (Plan& p) const;
    [[nodiscard]] Recording played (const Plan& p, Cancel cancel) const;

    Findings found;
    Options settings;
    Recording heard, directOf, forRehearsal; // the recording; its direct sound; the same without the last rest of the room
    std::vector<Shape> shapes;
};
} // namespace zygote::reverb::space
