#include "DSP/Routing/InteractionMatrix.h"

#include <algorithm>
#include <cmath>

namespace zygote::reverb
{
const char* nodeName (int node) noexcept
{
    switch (static_cast<Node> (node))
    {
        case Node::EarlyReflections: return "Early Reflections";
        case Node::LateTail:         return "Late Tail";
        case Node::Delay:            return "Delay";
        case Node::PingPong:         return "Ping Pong";
        case Node::Chorus:           return "Chorus";
        case Node::Flanger:          return "Flanger";
        case Node::Diffusion:        return "Diffusion";
        case Node::Convolution:      return "Convolution";
        case Node::Count:            break;
    }
    return node == kInputSource ? "Input" : "Output";
}

double RoutingMatrix::activeSend (int source, int destination) const noexcept
{
    if (source == destination)
        return 0.0;
    if (source < kNumNodes && ! enabled[(std::size_t) source])
        return 0.0;
    if (destination < kNumNodes && ! enabled[(std::size_t) destination])
        return 0.0;
    return std::max (0.0, send (source, destination));
}

StabilityReport analyseStability (const RoutingMatrix& routing, const std::array<double, kNumNodes>& gamma) noexcept
{
    StabilityReport report;
    constexpr int n = kNumNodes;

    // Transitive closure of the node-to-node edge relation.
    bool reach[n][n] {};
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j)
            reach[i][j] = routing.activeSend (i, j) > 0.0;
    for (int k = 0; k < n; ++k)
        for (int i = 0; i < n; ++i)
            for (int j = 0; j < n; ++j)
                reach[i][j] = reach[i][j] || (reach[i][k] && reach[k][j]);

    bool anyCycle = false;
    for (int i = 0; i < n; ++i)
    {
        report.inCycle[(std::size_t) i] = reach[i][i];
        anyCycle = anyCycle || reach[i][i];
    }
    if (! anyCycle)
    {
        report.status = StabilityReport::Status::Acyclic;
        report.gainBound = 0.0;
        report.marginDb = 999.0;
        return report;
    }

    // G[j][i] = s_ij * gamma_i, restricted to edges inside cycles (other edges cannot recirculate).
    double G[n][n] {};
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j)
            if (report.inCycle[(std::size_t) i] && report.inCycle[(std::size_t) j])
                G[j][i] = routing.activeSend (i, j) * std::max (gamma[(std::size_t) i], 0.0);

    // The iteration runs on G + I: same Perron vector, eigenvalues shifted by +1, and primitive
    // even when G is periodic (a two-node cycle alternates forever under plain power iteration,
    // so the max ratio would never drop below the larger of the two edge products).
    double v[n], w[n];
    for (double& x : v)
        x = 1.0;
    double best = 1.0e300;
    for (int iter = 0; iter < 2000; ++iter)
    {
        double ratio = 0.0, norm = 0.0;
        for (int j = 0; j < n; ++j)
        {
            double s = 0.0;
            for (int i = 0; i < n; ++i)
                s += G[j][i] * v[i];
            if (report.inCycle[(std::size_t) j])
                ratio = std::max (ratio, s / v[j]);
            w[j] = s + v[j] + 1.0e-15; // (G + I) v, kept strictly positive
            norm = std::max (norm, w[j]);
        }
        best = std::min (best, ratio); // every positive v gives an upper bound of rho(G)
        for (int j = 0; j < n; ++j)
            v[j] = w[j] / norm;
    }
    report.gainBound = best;
    report.marginDb = (best > 0.0) ? -20.0 * std::log10 (best) : 999.0;
    report.status = (best < 1.0) ? StabilityReport::Status::GuaranteedStable : StabilityReport::Status::NotGuaranteed;
    return report;
}

const char* routingPresetName (RoutingPreset preset) noexcept
{
    switch (preset)
    {
        case RoutingPreset::ClassicSerial:   return "Classic Serial";
        case RoutingPreset::ParallelSpace:   return "Parallel Space";
        case RoutingPreset::ReverbIntoDelay: return "Reverb Into Delay";
        case RoutingPreset::DelayIntoReverb: return "Delay Into Reverb";
        case RoutingPreset::ModulatedReverb: return "Modulated Reverb";
        case RoutingPreset::StereoFeedback:  return "Stereo Feedback";
        case RoutingPreset::DiffusedDelay:   return "Diffused Delay";
        case RoutingPreset::Experimental:    return "Experimental Network";
        case RoutingPreset::ConvolutionSpace: return "Convolution Space";
        case RoutingPreset::ConvolutionTail: return "Convolution Into Tail";
        case RoutingPreset::Count:           break;
    }
    return "Classic Serial";
}

RoutingMatrix makeRoutingPreset (RoutingPreset preset) noexcept
{
    constexpr int ER = (int) Node::EarlyReflections, LT = (int) Node::LateTail, DL = (int) Node::Delay,
                  PP = (int) Node::PingPong, CH = (int) Node::Chorus, FL = (int) Node::Flanger, DF = (int) Node::Diffusion,
                  CV = (int) Node::Convolution;
    constexpr int IN = kInputSource, OUT = kWetOutput;
    RoutingMatrix r;
    auto on = [&r] (std::initializer_list<int> nodes) {
        for (int n : nodes)
            r.enabled[(std::size_t) n] = true;
    };
    switch (preset)
    {
        case RoutingPreset::ClassicSerial:
        case RoutingPreset::Count:
            on ({ ER, LT });
            r.setSend (IN, ER, 1.0); r.setSend (IN, LT, 1.0); r.setSend (ER, LT, 0.15);
            r.setSend (ER, OUT, 1.0); r.setSend (LT, OUT, 1.0);
            break;
        case RoutingPreset::ParallelSpace:
            on ({ ER, LT, DL, CH });
            r.setSend (IN, ER, 1.0); r.setSend (IN, LT, 1.0); r.setSend (IN, DL, 1.0); r.setSend (IN, CH, 1.0);
            r.setSend (ER, OUT, 1.0); r.setSend (LT, OUT, 1.0); r.setSend (DL, OUT, 0.5); r.setSend (CH, OUT, 0.4);
            break;
        case RoutingPreset::ReverbIntoDelay:
            on ({ ER, LT, DL });
            r.setSend (IN, ER, 1.0); r.setSend (IN, LT, 1.0); r.setSend (LT, DL, 0.6);
            r.setSend (ER, OUT, 1.0); r.setSend (LT, OUT, 1.0); r.setSend (DL, OUT, 0.6);
            break;
        case RoutingPreset::DelayIntoReverb:
            on ({ ER, LT, DL });
            r.setSend (IN, ER, 1.0); r.setSend (IN, DL, 1.0); r.setSend (IN, LT, 0.5); r.setSend (DL, LT, 0.7);
            r.setSend (ER, OUT, 0.8); r.setSend (LT, OUT, 1.0); r.setSend (DL, OUT, 0.5);
            break;
        case RoutingPreset::ModulatedReverb:
            on ({ ER, LT, CH });
            r.setSend (IN, ER, 1.0); r.setSend (IN, LT, 1.0); r.setSend (LT, CH, 1.0); r.setSend (ER, CH, 0.3);
            r.setSend (ER, OUT, 0.8); r.setSend (LT, OUT, 0.5); r.setSend (CH, OUT, 0.8);
            break;
        case RoutingPreset::StereoFeedback:
            on ({ ER, LT, PP });
            r.setSend (IN, ER, 1.0); r.setSend (IN, LT, 1.0); r.setSend (IN, PP, 0.6);
            r.setSend (PP, LT, 0.3); r.setSend (LT, PP, 0.04); // guaranteed stable at the default settings
            r.setSend (ER, OUT, 0.8); r.setSend (LT, OUT, 1.0); r.setSend (PP, OUT, 0.6);
            break;
        case RoutingPreset::DiffusedDelay:
            on ({ DL, DF, LT });
            r.setSend (IN, DL, 1.0); r.setSend (DL, DF, 1.0); r.setSend (DF, LT, 0.3);
            r.setSend (DF, OUT, 1.0); r.setSend (LT, OUT, 0.5);
            break;
        case RoutingPreset::Experimental:
            on ({ ER, LT, DL, CH, FL });
            r.setSend (IN, ER, 1.0); r.setSend (ER, FL, 1.0); r.setSend (FL, LT, 0.8); r.setSend (IN, LT, 0.4);
            r.setSend (LT, CH, 0.8); r.setSend (CH, DL, 0.5); r.setSend (DL, LT, 0.02); // guaranteed stable at the default settings
            r.setSend (FL, OUT, 0.5); r.setSend (CH, OUT, 0.8); r.setSend (DL, OUT, 0.4);
            break;
        case RoutingPreset::ConvolutionSpace:
            on ({ CV });
            r.setSend (IN, CV, 1.0); r.setSend (CV, OUT, 1.0);
            break;
        case RoutingPreset::ConvolutionTail:
            on ({ CV, LT });
            r.setSend (IN, CV, 1.0); r.setSend (CV, LT, 0.3); r.setSend (IN, LT, 0.2);
            r.setSend (CV, OUT, 1.0); r.setSend (LT, OUT, 0.6);
            break;
    }
    return r;
}

} // namespace zygote::reverb
