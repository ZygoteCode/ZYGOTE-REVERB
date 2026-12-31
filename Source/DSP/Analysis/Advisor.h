#pragma once

#include "DSP/Analysis/Assistant.h"
#include "DSP/Analysis/Rehearsal.h"
#include "DSP/Analysis/TasteFinder.h"

#include <array>
#include <atomic>
#include <string>
#include <utility>
#include <vector>

namespace zygote::reverb
{
/** A setting worked out for one recording, with what it does to it. */
struct Proposal
{
    bool valid = false;
    std::vector<std::pair<int, float>> values; // index in params::specs(), plain value
    Taste taste;
    int algorithm = 2;
    double decayS = 0.0, preDelayMs = 0.0, size = 50.0, highDecay = 0.5;
    double amountLu = 0.0;   // loudness of the reverb against the source, measured on the engine
    double togetherLu = 0.0; // loudness of all that is heard against the source as it comes in, for a comparison at equal loudness
    double covered = 0.0;    // 0 .. 1: how much of the source's detail the reverb covers
    std::vector<std::string> reasons;
};

/** The assistant that calculates (v0.7, docs/ASSISTANT.md).

    A reverberation is a sum of many small random waves, so energies add: in every band
        dE / dt = -(13.8 / T60) E + G |source|^2 .
    With it the reverb of a setting on a recording is known without playing it, in microseconds, and thousands of settings can be weighed:
    how much space is heard between the sounds, how much of the source is covered, how many old notes ring under new ones, what the
    lows and the sibilants pile up. The practice of engineers says where to look, the recording where to stop. The setting that wins is
    then played by our own engine, its loudness is measured, and the Wet level is corrected to it. */
class Advisor
{
public:
    /** Hears a source without reverb, at least one second of it. `present`: the values of all parameters now. */
    bool listen (const std::vector<float>& played, double sampleRate, double tempoBpm, const std::vector<float>& present, space::Cancel cancel = nullptr);

    [[nodiscard]] const SourceProfile& profile() const noexcept { return source; }
    /** Overrules the ears: "drums", "vocal", "sustained", "plucked" or "full mix". */
    void setKind (const std::string& kind);
    /** The two of our models that suit this kind of source best. */
    [[nodiscard]] std::array<int, 2> characters() const noexcept;
    /** The best setting for this taste with this model. */
    [[nodiscard]] Proposal propose (const Taste& t, int algorithm, space::Cancel cancel = nullptr);
    /** A setting as it is (all values): what it does, and which taste would have led to it. */
    [[nodiscard]] Proposal judge (const std::vector<float>& values, space::Cancel cancel = nullptr) const;
    /** Settings weighed so far. */
    [[nodiscard]] long long settingsWeighed() const noexcept { return weighed; }

private:
    static constexpr int kBands = 25, kTimes = 28; // third octaves; decay times of the table

    /** What one of our models makes of a click: energy by octave of its first reflections and, per second of decay time, of its tail. */
    struct Model
    {
        int algorithm = 0;
        double size = 50.0;
        std::array<double, kRehearsalOctaves> early {}, tail {};
        double earlyMs = 0.0, tailMs = 0.0; // when they come, without pre-delay
    };
    static const std::vector<Model>& models();

    struct Setting
    {
        const Model* model = nullptr;
        double decay = 2.0, low = 1.0, high = 0.5, preDelayMs = 20.0, lowCut = 20.0, highCut = 20000.0, earlyDb = 0.0;
    };
    struct Effect
    {
        double space = 0.0, covered = 0.0, clash = 0.0, mud = 0.0, splash = 0.0; // see weigh()
        double score = -1.0e30;
    };
    struct Habit // where engineers would look first for this kind of source
    {
        double amountLu = -14.0, decay = 2.0, preDelayMs = 20.0, high = 0.55, low = 1.0, lowCut = 60.0, size = 50.0, duck = 0.0, guard = 0.0;
    };
    [[nodiscard]] Habit habit (int algorithm) const;
    [[nodiscard]] Effect weigh (const Setting& s, double amountLu) const;
    [[nodiscard]] double timeOf (const Setting& s, int band) const noexcept;
    /** The best of a list of settings, weighed on all cores but a few. */
    [[nodiscard]] std::pair<Setting, Effect> bestOf (const std::vector<std::pair<Setting, double>>& settings, double amountLu, double near, space::Cancel cancel);
    /** Decay time the recording asks for with this model, before any taste. */
    [[nodiscard]] double decayFor (int algorithm, space::Cancel cancel);
    /** All settings around the habits of this kind of source, moved by the taste, with what speaks for them beforehand. */
    [[nodiscard]] std::vector<std::pair<Setting, double>> around (const Habit& h, int algorithm, const Taste& t, const std::vector<double>& decays) const;
    /** Plays `values` on the recording; with a target the Wet level is corrected to it. */
    void play (Proposal& p, std::vector<float> values, const double* targetLu, space::Cancel cancel) const;

    SourceProfile source;
    double tempo = 120.0;
    std::vector<float> now;
    space::Recording heard;
    double heardLu = -120.0;
    int frames = 0;
    std::vector<float> direct, detail;             // [band][frame]: energy weighted as the ear does, and its 0.3rd power
    std::vector<float> sum;                        // [frame] of direct
    std::vector<float> active;                     // [frame] 0 .. 1: the source sounds
    std::array<double, kBands> total {};           // of direct
    double loudness = 0.0, detailAll = 0.0;        // means and sums that the measures refer to
    std::vector<float> ringing;                    // [decay time][band][frame]: the tail of a room of energy 1
    std::array<double, 6> decayFound {};           // for each algorithm, 0: not looked for yet
    std::atomic<long long> weighed { 0 };
};
} // namespace zygote::reverb
