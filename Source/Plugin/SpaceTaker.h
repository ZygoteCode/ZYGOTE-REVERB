#pragma once

#include "DSP/Analysis/Space/SpaceFinder.h"

#include <juce_core/juce_core.h>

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

    // What the panel has done with the result: kept here, because an editor may close and open again.
    using Values = std::vector<std::pair<int, float>>; // index in params::specs(), plain value
    space::Choice choice;
    bool neuralWanted = true;
    Values applied;                // empty: nothing yet
    std::vector<float> before;     // every value before the first APPLY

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

    std::list<std::shared_ptr<Job>> jobs; // the last one counts, the others are on their way out
    mutable std::mutex mutex;             // of the result
    std::shared_ptr<const TakenSpace> result;
    std::atomic<std::uint64_t> serial { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SpaceTaker)
};
} // namespace zygote::reverb::plugin
