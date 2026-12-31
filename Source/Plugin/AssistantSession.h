#pragma once

#include "DSP/Analysis/Advisor.h"
#include "DSP/Analysis/SpectrumTap.h"
#include "Plugin/Audition.h"
#include "Plugin/EditHistory.h"
#include "Plugin/ParameterLayout.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

namespace zygote::reverb::plugin
{
/** The assistant's session (v0.7, docs/ASSISTANT.md): listens to the input, has settings worked out on a background thread, lets the user
    compare them two at a time and learns from the answers. Everything here runs on the message thread, but for the working out. It
    belongs to the processor: the editor may close and open again in the middle of it.

    What is compared is heard in place of the controls' own values (Audition), and only while the page is in sight. The controls stay where
    they are: whatever happens in the middle of a comparison - a session saved, a render, an undo - knows nothing of it. KEEP moves them, as
    one undo step; BACK has nothing to put back. */
class AssistantSession
{
public:
    enum class Stage
    {
        Idle,      // nothing yet, or finished
        Listening, // to the input
        Working,   // settings are being worked out
        Comparing, // A or B?
        Found      // the setting of the taste found, against the one from before
    };
    enum class Slot
    {
        Before,
        A,
        B
    };

    AssistantSession (juce::AudioProcessorValueTreeState& state, const SpectrumTap& tap, EditHistory& history, Audition& audition, std::function<double()> sampleRate,
                      std::function<double()> tempo);
    ~AssistantSession();

    /** Called some thirty times a second while there is a panel: collects the input, fetches what has been worked out. */
    void update();
    /** The page is in sight, or not: out of sight the plug-in sounds as its controls say, and the session waits. */
    void setAudible (bool inSight);

    void listen();                    // starts over
    void hear (Slot slot);            // one of the settings under comparison
    void answer (int which);          // TasteFinder's answers, 0 .. 4: the next pair is worked out
    void finish();                    // enough questions: the setting for the taste as far as it is known
    void keep();                      // the controls take the setting heard now, as one undo step
    void back();                      // the session is over, or given up in the middle of listening or working
    void forgetTaste();               // what earlier sessions taught
    /** The ears were wrong: this is "drums", "vocal", "sustained", "plucked" or "full mix". The questions start over. */
    void setKind (const std::string& kind);

    [[nodiscard]] Stage getStage() const noexcept { return stage; }
    [[nodiscard]] Slot getHeard() const noexcept { return heard; }
    [[nodiscard]] double getListened() const noexcept; // 0 .. 1
    [[nodiscard]] const juce::String& getProblem() const noexcept { return problem; }
    [[nodiscard]] const SourceProfile& getProfile() const noexcept { return profile; }
    [[nodiscard]] const Proposal& getProposal (Slot slot) const noexcept { return slot == Slot::A ? a : slot == Slot::B ? b : before; }
    [[nodiscard]] int getQuestion() const noexcept { return question; } // 1, 2, ...
    /** What A and B differ in: an axis of Taste, or -1: the model. */
    [[nodiscard]] int getAxis() const noexcept { return axis; }
    [[nodiscard]] double getSettled() const { return finder.settled(); }
    [[nodiscard]] Taste getTaste() const { return finder.best(); }
    [[nodiscard]] std::array<double, Taste::kAxes> getSpread() const { return finder.spread(); }
    [[nodiscard]] long long getSettingsWeighed() const noexcept { return weighed; }
    /** Sessions that the taste for this kind of source has been learnt from. */
    [[nodiscard]] int getSessionsKnown() const noexcept { return known; }
    [[nodiscard]] std::uint64_t getSerial() const noexcept { return serial; }

    /** For tests and tools: listens to this recording instead of the input, and waits for whatever is being worked out. */
    void listenTo (std::vector<float> mono);
    void wait();

    static constexpr double kListenSeconds = 10.0;
    static constexpr int kMostQuestions = 10;
    static juce::File tasteFile();

private:
    struct Work // done by the thread, fetched by update()
    {
        bool heard = false;
        Proposal a, b, before;
        SourceProfile profile;
        std::array<int, 2> characters { 2, 4 };
        long long weighed = 0;
    };
    void start (std::function<void (Work&)> task);
    void fetch (Work& w);
    void begin (std::function<bool()> hearFirst); // works out the first pair
    void ask();                                   // works out the next pair
    void proposeFound(); // works out the setting of the taste
    [[nodiscard]] std::vector<float> valuesNow() const;
    /** Whether several of the controls under comparison have moved at once: another preset or slot, an undo, a session loaded. */
    [[nodiscard]] bool settingReplaced();
    void loadTaste();
    void saveTaste();

    juce::AudioProcessorValueTreeState& state;
    const SpectrumTap& tap;
    EditHistory& history;
    Audition& audition;
    std::function<double()> sampleRate, tempo;
    ParameterReader reader;
    bool audible = false;

    Stage stage = Stage::Idle;
    Slot heard = Slot::Before;
    juce::String problem;
    std::vector<float> recording, valuesBefore, valuesSeen;
    float outputHeard = 0.0f; // where Output stood when the setting heard now was put on: its correction goes from there
    std::int64_t readPosition = -1;
    double recordingRate = 48000.0;
    SourceProfile profile;
    Proposal a, b, before;
    std::array<int, 2> characters { 2, 4 };
    int algorithm = 2, question = 0, axis = -1, known = 0;
    long long weighed = 0;
    TasteFinder finder;
    TasteFinder::Pair pair;
    std::uint64_t serial = 0;

    Advisor advisor; // used by the thread only while it works
    std::thread worker;
    std::atomic<bool> stopping { false }, ready { false };
    Work work;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AssistantSession)
};
} // namespace zygote::reverb::plugin
