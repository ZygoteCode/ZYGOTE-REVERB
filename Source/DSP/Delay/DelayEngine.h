#pragma once

#include "DSP/Core/DelayLine.h"
#include "DSP/Core/Smoothing.h"
#include "DSP/Delay/FeedbackEq.h"
#include "DSP/Delay/ReverseChunks.h"
#include "DSP/Dynamics/EnvelopeFollower.h"
#include "DSP/Eq/ParametricEq.h"
#include "DSP/Filters/Svf.h"
#include "DSP/Modulation/Lfo.h"
#include "DSP/Reverb/Diffusion/AllpassDiffuser.h"
#include "DSP/Reverb/FDN/PitchVoice.h"

#include <array>

namespace zygote::reverb
{
enum class DelayMode
{
    Stereo,   // independent left/right lines
    Mono,     // mono sum in, same repeats on both sides
    MultiTap, // stereo lines plus up to four rhythmic taps
};

/** What happens when the delay time changes. */
enum class TimeChange
{
    Glide,     // the read position slews exponentially (pitch bend proportional to the change)
    Crossfade, // a second read head fades in at the new time over 40 ms (clean, no pitch change)
    Tape,      // the read head has inertia and a speed limit: the pitch bends by an octave at most
    Jump,      // the read head jumps, with a 3 ms fade
    Hold,      // the repeats keep their time until the control rests for 150 ms and a repeat ends
};

struct DelaySettings
{
    DelayMode mode = DelayMode::Stereo;
    double timeLeftS = 0.375, timeRightS = 0.375;
    double feedback = 0.35;      // 0 .. 0.98
    double crossFeedback = 0.0;  // 0 .. 1: share of the feedback sent to the other side
    double lowCutHz = 80.0;      // feedback-path filters (TPT one-poles: |H| <= 1)
    double highCutHz = 9000.0;
    double drive = 0.0;          // 0 .. 1 feedback saturation (tanh family, slope <= 1)
    double diffusion = 0.0;      // 0 .. 0.8 allpass coefficient in the feedback path
    double wowDepthMs = 0.0, wowRateHz = 0.6;
    double flutterDepthMs = 0.0, flutterRateHz = 7.0;
    TimeChange timeChange = TimeChange::Crossfade;
    double glideS = 0.15;
    bool freeze = false;
    bool reverse = false;        // the repeats play backwards (chunks of the delay time)
    bool softWindows = false;    // v0.6: the chunks fade into each other without corners
    bool lagrange = false;       // v0.5: 3rd-order Lagrange fractional reads instead of Hermite
    double pitchSemitones = 0.0; // v0.5: transposition of every repeat, again at every pass (-24 .. 24, 0 = off)
    // Ducking of the delay output by the input level.
    double duckRangeDb = 0.0, duckThresholdDb = -30.0, duckAttackS = 0.010, duckReleaseS = 0.250;
    // Multi-tap: tap k at tapTime[k] * timeLeft, level and pan (-1 .. 1).
    std::array<double, 4> tapTime { 0.25, 0.5, 0.75, 1.5 }, tapLevel { 0, 0, 0, 0 }, tapPan { -0.5, 0.5, -0.25, 0.25 };
    // Feedback EQ (v0.3): parametric bands inside the loop, after the cuts and before saturation.
    ParametricEqSettings feedbackEq;
};

/** Delay engine (docs/MODULATION.md section 3). Per channel c:

        r_c[n]   = read_c(tau_c(n) + wow(n) + flutter(n))            Hermite (or v0.5 Lagrange-3) fractional read
        f_c[n]   = sat( EQ( HP( LP( D_c( r_c ) ) ) ) )               feedback path, D = allpass diffuser
        w_c[n]   = x_c[n] g_in + fb ((1 - k) f_c[n] + k f_{c'}[n])   k = cross-feedback
        y_c[n]   = r_c[n] (1 - duck(n)) + taps                       with Reverse: B_c(w_c) instead of r_c,
                                                                      B plays w backwards in chunks (ReverseChunks)

    With a Repeat Pitch (v0.5) P(r_c) takes the place of r_c, both heard and in the feedback path: the first
    repeat is transposed once, the second twice... P is the passive shifter of the shimmer (PitchVoice, norm
    <= 1); it reads the line earlier by its own mean delay (30 ms), so the repeats stay in time (times below
    30 ms repeat every 30 ms; repeats played backwards come 30 ms late: what they need has not been
    recorded yet). While frozen the loop itself is not transposed: the held repeats keep their pitch.

    Stability: the one-pole filters and the allpass diffuser have |H| <= 1, the saturation has
    slope <= 1 through the origin, and the 2x2 feedback matrix fb [[1-k, k], [k, 1-k]] has spectral
    norm fb (k in [0, 1]); with fb < 1 the loop is a contraction. The feedback EQ may boost, so the
    effective feedback is limited to 0.98 / max|EQ HP LP| (feedbackLimit(); loopGainBound() is
    fb * that maximum): resonant feedback, never a runaway, also while the EQ, the cuts or Freeze
    are on their way (LoopGain). Freeze bypasses filters, EQ and saturation, mutes the input and sets
    the loop gain to 1 - 1e-6. */
class DelayEngine
{
public:
    static constexpr double kMaxTimeS = 6.0;
    static constexpr double kPitchDelayS = 0.030; // mean delay of the Repeat Pitch shifters

    void prepare (double sampleRate);
    void reset (bool clearMemory = true) noexcept;
    template <typename F>
    void forEachBuffer (F&& f) noexcept // the large memories (see DelayLine)
    {
        for (auto& c : ch)
            c.line.forEachBuffer (f);
    }
    void setSettings (const DelaySettings& s) noexcept;

    void process (double inL, double inR, double& outL, double& outR) noexcept;

    /** Largest feedback the feedback EQ allows (0.98 without boosts). */
    [[nodiscard]] double feedbackLimit() const noexcept { return fbLimit; }
    /** Upper bound of the loop gain (feedback times the path's peak gain); 1 when frozen. */
    [[nodiscard]] double loopGainBound() const noexcept { return settings.freeze ? 1.0 : settings.feedback * loopPeak; }

private:
    struct Channel
    {
        DelayLine<float> line;
        OnePoleTpt lowCut, highCut;
        AllpassDiffuser diffuser;
        int diffuserDelays[4] {};
        double readA = 0.0, readB = 0.0, glideTarget = 0.0;
        double speed = 0.0; // Tape and Glide: movement of the read head, samples per sample
        ReverseChunks backwards;
        PitchVoice pitch, pitchBackwards;
    };

    double readChannel (Channel& c, double modulation) noexcept; // moves the read heads
    [[nodiscard]] double readOffset (const Channel& c, double offset) const noexcept; // where they are now
    [[nodiscard]] double fractional (const DelayLine<float>& line, double d) const noexcept;
    static double saturate (double x, double drive) noexcept;

    double fs = 48000.0;
    DelaySettings settings;
    std::array<Channel, 2> ch;
    ControlRateLfo wow, flutter;
    EnvelopeFollower duckDetector;
    void startCrossfade (double seconds) noexcept;
    void arrive() noexcept;

    double xfade = 1.0, xfadeStep = 0.0, xmix = 0.0, glideW = 0.0, glideDecay = 0.0, aTape = 0.0; // xmix: softStep (xfade)
    double lastTargets[2] {};      // Hold: the newest times and for how long they have not moved
    int settledFor = 0, sinceRepeat = 0;
    SoftSwitch reverseMix, pitchMix, freezeMix;
    bool reversing = false;
    double tunedTo = 0.0;
    bool transposing = false, transposingBackwards = false;
    SignalFollower duckGain;
    SoftSmoother duckRange, duckThreshold; // dB
    SoftSmoother crossGain, wowDepth, flutterDepth, monoMix, driveAmount, driveMix;
    std::array<SoftSmoother, 4> tapGain;
    ParametricEq fbEq;
    LoopGain loopGain;
    bool running = false; // something was played since the last reset
    ParametricEqSettings cachedEq;
    double cachedLowCut = -1.0, cachedHighCut = -1.0, loopPeak = 1.0, fbLimit = 0.98;
};

} // namespace zygote::reverb
