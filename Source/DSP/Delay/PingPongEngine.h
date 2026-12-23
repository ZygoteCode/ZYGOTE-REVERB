#pragma once

#include "DSP/Core/DelayLine.h"
#include "DSP/Core/Smoothing.h"
#include "DSP/Delay/FeedbackEq.h"
#include "DSP/Eq/ParametricEq.h"
#include "DSP/Filters/Svf.h"
#include "DSP/Modulation/Lfo.h"
#include "DSP/Reverb/Diffusion/AllpassDiffuser.h"

#include <array>

namespace zygote::reverb
{
enum class PingPongInput
{
    LeftFirst,   // mono sum enters the first (left) stage: L, R, L, R ...
    RightFirst,  // mono sum enters the stage panned right first
    StereoInput, // left input enters the left stage, right input the right stage
};

struct PingPongSettings
{
    PingPongInput input = PingPongInput::LeftFirst;
    int stages = 2;              // 2 .. 4 stages in the ring, panned alternately
    double timeS = 0.25;         // time of one hop
    double asymmetry = 0.0;      // -0.5 .. 0.5: odd hops longer, even hops shorter (or vice versa)
    double feedback = 0.5;       // gain per hop, 0 .. 0.98
    double width = 1.0;          // 0 .. 1: pan spread of the stages
    double monoCompat = 0.0;     // 0: constant-power pan, 1: linear pan (mono sum level independent of pan)
    double lowCutHz = 100.0, highCutHz = 8000.0;
    double diffusion = 0.0;      // allpass coefficient per stage
    double modDepthMs = 0.0, modRateHz = 0.5;
    bool freeze = false;
    bool lagrange = false;       // v0.5: 3rd-order Lagrange fractional reads instead of Hermite
    // Feedback EQ (v0.3): the same parametric bands on every hop, after the cuts.
    ParametricEqSettings feedbackEq;
};

/** Ping-pong delay as a ring of K delay stages (docs/MODULATION.md section 4):
        u_k[n] = fb F_k( r_{k-1}[n] ) + i_k[n],     r_k = read_k(t_k)
        y_L = sum_k l_k r_k,  y_R = sum_k q_k r_k   (stage pans alternate left/right, scaled by width)
    Each hop multiplies by fb, so one trip round the ring has gain fb^K < 1: unconditionally stable
    (F_k are |H| <= 1 filters/allpasses). With a boosting feedback EQ in F_k, fb is limited to
    0.98 / max|F_k| (feedbackLimit()), so every hop stays a contraction. Mono compatibility blends the pan law from constant power
    (cos/sin) to linear ((1 - p)/2, (1 + p)/2), whose L + R sum is the same for every pan position,
    so repeats keep their relative levels when the mix is folded to mono. Pans, input weights and the
    size of the ring change in 20 ms; a stage that joins the ring starts empty. */
class PingPongEngine
{
public:
    static constexpr int kMaxStages = 4;
    static constexpr double kMaxTimeS = 4.0;

    void prepare (double sampleRate);
    void reset (bool clearMemory = true) noexcept;
    template <typename F>
    void forEachBuffer (F&& f) noexcept // the large memories (see DelayLine)
    {
        for (auto& c : stages)
            c.line.forEachBuffer (f);
    }
    void setSettings (const PingPongSettings& s) noexcept;
    void process (double inL, double inR, double& outL, double& outR) noexcept;

    [[nodiscard]] double feedbackLimit() const noexcept { return fbLimit; }
    /** Upper bound of the gain of one hop (feedback times the path's peak gain); 1 when frozen. */
    [[nodiscard]] double loopGainBound() const noexcept { return settings.freeze ? 1.0 : settings.feedback * loopPeak; }

private:
    struct Stage
    {
        DelayLine<float> line;
        OnePoleTpt lowCut, highCut;
        AllpassDiffuser diffuser;
        int diffuserDelays[3] {};
        double readA = 0.0, readB = 0.0;
        SoftSmoother panL, panR, fromL, fromR; // output pan, weights of the two inputs
        int age = kSettledAge;                    // samples written since the stage joined the ring
    };
    static constexpr int kSettledAge = 1 << 30;
    double readStage (const Stage& s, double position) const noexcept;
    void arrange() noexcept;

    double fs = 48000.0;
    PingPongSettings settings;
    std::array<Stage, kMaxStages> stages;
    ControlRateLfo lfo;
    double xfade = 1.0, xfadeStep = 0.0, xmix = 0.0; // xmix: softStep (xfade)
    int ring = 2, ringBefore = 2;                 // stages now, and before the running change
    double ringFade = 1.0, ringStep = 0.0;
    bool running = false;
    SoftSwitch freezeMix;
    SoftSmoother modDepth;
    std::array<ParametricEq, 2> fbEq; // stage pairs (0,1) and (2,3)
    LoopGain loopGain;
    bool rearrange = false; // a crossfade has just ended
    ParametricEqSettings cachedEq;
    double cachedLowCut = -1.0, cachedHighCut = -1.0, loopPeak = 1.0, fbLimit = 0.98;
};

} // namespace zygote::reverb
