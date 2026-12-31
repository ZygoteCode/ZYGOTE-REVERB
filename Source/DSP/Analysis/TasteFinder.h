#pragma once

#include <array>
#include <vector>

namespace zygote::reverb
{
/** What a listener wants otherwise than the first proposal: 0 as proposed, 1 clearly more of it, -1 clearly less. */
struct Taste
{
    enum Axis
    {
        Much,   // how loud the reverb is
        Longer, // how long it rings
        Near,   // the source in front of it, or in the middle of it
        Bright
    };
    static constexpr int kAxes = 4;
    static constexpr double kMost = 2.0;
    std::array<double, kAxes> at {};
};

/** Finds a listener's taste from a few comparisons of two settings (docs/ASSISTANT.md).

    The listener has a favourite point t in the four directions and likes a setting x the less the further it lies from it:
    u(x) = -|x - t|^2 / 2. Of a pair they say which is better and whether by much, which is u(B) - u(A) = (B - A) (t - (A + B) / 2) heard
    through noise: every answer cuts the space of all favourites with a soft plane. How sure the listener is of their own ears is found
    along with it. The probability of every favourite is kept on a grid, exactly; the next pair is the one whose answer is expected to
    tell most (in bits). Nothing random: the same answers lead to the same questions. */
class TasteFinder
{
public:
    static constexpr int kAnswers = 5; // A much better, A better, no difference, B better, B much better

    struct Pair
    {
        Taste a, b;
        int axis = 0; // in which they differ most
        double bits = 0.0; // expected from the answer
    };

    TasteFinder();
    /** Starts over from what is known: a favourite and how far from it the listener may be, for each direction. */
    void reset (const Taste& expected, const std::array<double, Taste::kAxes>& spread);
    [[nodiscard]] Pair next() const;
    void answer (const Pair& p, int which);

    [[nodiscard]] Taste best() const;
    /** Standard deviation of the favourite, for each direction. */
    [[nodiscard]] std::array<double, Taste::kAxes> spread() const;
    /** 0 at the start .. 1: another answer would hardly change anything that can be heard. */
    [[nodiscard]] double settled() const;
    [[nodiscard]] int answers() const noexcept { return given; }

private:
    static constexpr int kPoints = 17, kEars = 3;
    static constexpr double kStep = 2.0 * Taste::kMost / (kPoints - 1);
    static constexpr double kNoise[kEars] { 0.15, 0.3, 0.6 };
    /** Chance of each answer when B is better than A by d. */
    static std::array<double, kAnswers> chances (double d, double noise) noexcept;
    [[nodiscard]] double bitsOf (const Pair& p) const;
    void normalise();

    std::vector<double> chance; // [ear][much][longer][near][bright]
    std::array<double, Taste::kAxes> first {};
    int given = 0;
};
} // namespace zygote::reverb
