#pragma once

#include "DSP/Analysis/Space/SpaceSignal.h"

namespace zygote::reverb::space
{
/** A delay or a ping-pong found on a recording, in the terms of our own engines (DelayEngine, PingPongEngine). */
struct Echo
{
    enum class Kind
    {
        None,
        Delay,
        PingPong
    };
    Kind kind = Kind::None;
    double timeMs[2] {};        // Delay: left and right; PingPong: one hop (twice)
    double level = 0.0;         // first repeat over direct sound, a gain
    double feedback = 0.0;      // from one repeat to the next, a gain
    double highCutHz = 20000.0, lowCutHz = 10.0; // of the loop
    double width = 1.0;         // PingPong
    bool rightFirst = false;    // PingPong
    bool throughRoom = false;   // the repeats have the room on them too; else room and echo stand side by side (findRoom tells)
    bool central = false;       // Delay: only what is in the middle is repeated: the echo took the dry sound, and most likely the room is beside it
    double simpler = 0.0;       // how much simpler the sound is without it: mean fall of ln |X|^2 over the spectrum
    double steadiness = 0.0;    // 0 .. 1: share of the recording in which its lag holds

    [[nodiscard]] bool found() const noexcept { return kind != Kind::None; }
};

/** Finds the delay on a recording (docs/SPACE.md section 3).

    1. Candidates. The whitened channels are correlated with their own past, half a second at a time, up to 2 s back. Each piece
       is measured in units of its own noise and limited before they are added: a lag has to hold for most of the recording. Two
       similar plucks or a loop that comes round do not.
    2. Proof. For each candidate our own delay is undone, X = Y (1 - G z) / (1 + (m - G) z), G = g F(f), and what is left has to be
       simpler: J = mean ln (|X|^2 + floor) falls. A wrong lag, level or feedback adds sound and J rises. This is maximum likelihood
       for a source whose level changes from moment to moment.
    3. The best of delay (each side its own time) and ping-pong is refined over level, feedback, loop filters and width.
    4. A dry sound in the middle that goes into an echo and, beside it, into a room: the echo repeats nothing of what the room adds to
       the sides. Undoing it on the middle alone then leaves a simpler sound than undoing it on both channels; if the echo went through the
       room it is the other way round. So the wiring shows, and the level is no longer that of a compromise.
    5. A loop, a drum machine and a held note repeat themselves without end, and as well backwards as forwards; an echo dies away, and it
       only follows. */
Echo findEcho (const Recording& x, const Recording& white, Cancel cancel = nullptr);

/** The same echo measured again on another recording: `start` gives its kind and (nearly) its times. */
Echo measuredEcho (const Recording& x, const Echo& start);

/** The level of an echo as it is. Beside a strong room it is heard too low: the past it is measured against holds the room as well, and a
    regression against something with noise on it comes out short. By how much is found out on the recording itself: an echo of known level, of
    the `direct` sound, is put into what is left of it (`rest`) at another lag and measured in the same way. */
double trueLevel (const Echo& heard, const Recording& rest, const Recording& direct);

/** What withoutEcho() makes of a diffuse sound that never was in the echo, the reverberation of a room beside it: repeats of its own, turned
    over. Their energy, moment by moment: `energy` in steps of `hop` samples, one band around `hz`. */
std::vector<double> energyThroughInverse (const std::vector<double>& energy, const Echo& e, double hz, int hop);

/** Energy of the repeats themselves, of a sound with this energy. */
std::vector<double> energyOfRepeats (const std::vector<double>& energy, const Echo& e, double hz, int hop);

/** The recording without the echo: the engine run backwards, exact for an echo made by it. */
Recording withoutEcho (const Recording& x, const Echo& e);
} // namespace zygote::reverb::space
