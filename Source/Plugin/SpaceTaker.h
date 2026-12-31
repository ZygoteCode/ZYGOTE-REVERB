#pragma once

#include "DSP/Analysis/Space/SpaceFinder.h"

#include <juce_core/juce_core.h>

#include <array>
#include <atomic>
#include <cstdint>
#include <list>
#include <memory>
#include <mutex>
#include <thread>
#include <utility>
#include <vector>

namespace zygote::reverb::plugin
{
/** What "Take the space" heard on a recording and the settings that give the same. */
struct TakenSpace
{
    juce::String name;           // of the file
    juce::String problem;        // why there is nothing to take (else empty)
    bool neural = true;
    double from = 0.0;           // s into the file
    std::vector<float> overview; // peaks of the stretch listened to, 0 .. 1
    space::Findings findings;
    space::Plan plan;
    std::int64_t number = 0;     // of the analysis, for the undo steps
};

/** "Take the space" (docs/SPACE.md) for the plug-in: reads a recording and works on it on a background thread, several seconds long.
    Nothing touches the audio thread. The panel polls it and applies the settings. Message thread, but for the work itself. */
class SpaceTaker
{
public:
    SpaceTaker() = default;
    ~SpaceTaker();

    /** Starts over with this file; an analysis that runs is given up. */
    void start (const juce::File& file, bool neural);
    void cancel();

    [[nodiscard]] bool isBusy() const;
    struct Progress
    {
        double done = 0.0; // 0 .. 1
        juce::String words;
    };
    [[nodiscard]] Progress getProgress() const;
    /** The last finished analysis (null: none yet). */
    [[nodiscard]] std::shared_ptr<const TakenSpace> getResult() const;
    /** Changes whenever one starts, ends or is given up. */
    [[nodiscard]] std::uint64_t getSerial() const noexcept { return serial.load (std::memory_order_acquire); }

    /** The work itself (tests and tools). */
    static std::shared_ptr<TakenSpace> analyse (const juce::File& file, bool neural, space::Cancel cancel = nullptr, const space::Progress& progress = {});

    // What is done with the result: kept here, because an editor may close and open again.
    using Values = std::vector<std::pair<int, float>>; // index in params::specs(), plain value
    space::Choice choice;
    bool neuralWanted = true;
    juce::File lastFile;

    /** What to change now (`now`: the values of all controls) to put the chosen parts of the result in force. */
    [[nodiscard]] Values apply (const std::vector<float>& now);
    /** The last result is in force: it has been applied, and neither undone nor replaced by another setting since. Only then the switches
        act at once. */
    [[nodiscard]] bool isApplied (const std::vector<float>& now) const;
    /** For the undo steps: which result is in force and what of it, "" if none is. restore() takes it back, switches included. */
    [[nodiscard]] juce::String describe() const;
    void restore (const juce::String& description);

    /** The changes that put `next` in force after `last` had been: what is no longer chosen goes back to its value before, what the user
        has turned since (neither as applied nor as before) stays as it is. */
    [[nodiscard]] static Values changes (const Values& last, const Values& next, const std::vector<float>& before, const std::vector<float>& now);

private:
    struct Job
    {
        std::atomic<bool> stop { false }, finished { false };
        std::thread thread;
        std::mutex mutex; // of the progress
        Progress progress;
    };
    void tidy (bool wait);
    [[nodiscard]] Values chosenOf (const TakenSpace& t, const std::vector<float>& own) const;

    struct
    {
        std::shared_ptr<const TakenSpace> of; // the result
        space::Choice choice;                 // what of it (the switches may be ahead)
        Values values;
        std::vector<float> before;            // every control as its user had it
        std::vector<float> own;               // the same at the time of the last change of the switches: what the values go by
        float trim = 0.0f;                    // how far the user has moved Wet away from what was applied, dB
        bool active = false;                  // (an undo step takes it back)
    } applied;

    std::list<std::shared_ptr<Job>> jobs; // the last one counts, the others are on their way out
    mutable std::mutex mutex;             // of the result
    std::shared_ptr<const TakenSpace> result;
    std::atomic<std::uint64_t> serial { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SpaceTaker)
};
} // namespace zygote::reverb::plugin
