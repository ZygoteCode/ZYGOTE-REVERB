#pragma once

#include <array>

namespace zygote::reverb
{
/** Effect nodes of the ZYGOTE Unified Effect Interaction Matrix (ZUEIM, docs/ROUTING.md).
    The order is also the per-sample evaluation order: an edge from a node to an earlier node is a
    "back edge" and carries a one-sample delay, which makes every graph causal and independent of
    the host block size. */
enum class Node : int
{
    EarlyReflections = 0,
    LateTail,
    Delay,
    PingPong,
    Chorus,
    Flanger,
    Diffusion,
    Convolution, // partitioned convolution / hybrid node (v0.2)
    Count
};

inline constexpr int kNumNodes = static_cast<int> (Node::Count);
inline constexpr int kInputSource = kNumNodes; // row index of the plug-in input in the send matrix
inline constexpr int kWetOutput = kNumNodes;   // column index of the wet output bus

/** Name of node `node`; for kNumNodes it returns "Input" (the row index of the input). Callers that
    mean the wet output (the same index as a column) must name it themselves. */
const char* nodeName (int node) noexcept;

/** Send levels sends[source][destination] (linear gain, 0 .. 1). Sources: the nodes and the input;
    destinations: the nodes and the wet output. Self-sends are ignored (every node has its own
    internal feedback control). */
struct RoutingMatrix
{
    std::array<std::array<double, kNumNodes + 1>, kNumNodes + 1> sends {};
    std::array<bool, kNumNodes> enabled {};

    [[nodiscard]] double send (int source, int destination) const noexcept
    {
        return sends[(std::size_t) source][(std::size_t) destination];
    }

    void setSend (int source, int destination, double gain) noexcept
    {
        sends[(std::size_t) source][(std::size_t) destination] = (source == destination) ? 0.0 : gain;
    }

    /** Effective send: zero when either end is disabled or the edge is a self-loop. */
    [[nodiscard]] double activeSend (int source, int destination) const noexcept;

    [[nodiscard]] bool operator== (const RoutingMatrix&) const = default;
};

/** Result of the stability analysis of a routing graph. */
struct StabilityReport
{
    enum class Status
    {
        Acyclic,          // no feedback path between nodes: stable because every node is stable
        GuaranteedStable, // cycles present, small-gain bound rho < 1
        NotGuaranteed,    // cycles present, bound rho >= 1: the Cycle Guard protects the output
    };

    Status status = Status::Acyclic;
    double gainBound = 0.0;            // rho(G), spectral radius of the gain-bound matrix
    double marginDb = 0.0;             // -20 log10(rho): headroom before the bound is reached
    std::array<bool, kNumNodes> inCycle {};
};

/** Small-gain analysis (docs/ROUTING.md section 3). Each node i, on its own, is a stable system
    whose gain at any frequency is at most gamma_i (bounds derived from its parameters). With
    G[j][i] = s_ij gamma_i for the active edges i -> j between nodes, the interconnection is stable
    if the spectral radius rho(G) < 1 (small-gain theorem for networks of stable systems; for the
    non-negative matrix G, rho is its Perron root). rho is bounded from above with the
    Collatz-Wielandt formula rho = min over v > 0 of max_i (G v)_i / v_i, iterated from v = 1, so
    the reported bound is never optimistic. Cycles are detected by transitive closure. */
StabilityReport analyseStability (const RoutingMatrix& routing, const std::array<double, kNumNodes>& nodeGainBounds) noexcept;

/** Routing presets of the specification (section 11.3). */
enum class RoutingPreset
{
    ClassicSerial,    // input -> early -> late -> out, delay and modulation off
    ParallelSpace,    // input feeds every enabled node in parallel
    ReverbIntoDelay,  // late tail feeds the delay
    DelayIntoReverb,  // delay repeats feed the late tail
    ModulatedReverb,  // chorus on the early/late outputs
    StereoFeedback,   // ping-pong <-> late tail feedback loop (small sends)
    DiffusedDelay,    // delay -> diffusion -> out
    Experimental,     // flanged reflections into a modulated tail with delay feedback
    ConvolutionSpace, // input -> convolution -> out
    ConvolutionTail,  // convolution early field extended by the algorithmic late tail
    Count
};

const char* routingPresetName (RoutingPreset preset) noexcept;
RoutingMatrix makeRoutingPreset (RoutingPreset preset) noexcept;

} // namespace zygote::reverb
