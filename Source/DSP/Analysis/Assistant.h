#pragma once

#include <string>
#include <utility>
#include <vector>

namespace zygote::reverb
{
/** v0.5 assistant: what a few seconds of the source tell about it. */
struct SourceProfile
{
    bool valid = false;
    double seconds = 0.0;
    double levelDb = -120.0;        // RMS of the active part
    double crestDb = 0.0;           // dynamic crest: loudest point of the 30 ms envelope over each second's mean, median
    double onsetsPerSecond = 0.0;   // rises of 9 dB above the previous 80 ms (at most one per 100 ms); pauses over 1 s do not count
    double centroidHz = 1000.0;     // spectral centroid of the long-term spectrum
    double tiltDbPerOctave = 0.0;   // slope of the third-octave levels (pink noise: 0)
    double voiceShare = 0.0;        // energy share 200 Hz .. 4 kHz with syllabic level changes (0 .. 1)
    std::vector<double> thirdOctaveDb; // 31 ISO bands, 20 Hz .. 20 kHz, relative to pink (mean 0)
    std::string kind;               // "drums", "vocal", "sustained", "plucked", "full mix"
};

/** Profile of a mono recording (sample rate fs). Needs at least 1 s of signal above -60 dBFS. */
SourceProfile analyseSource (const std::vector<float>& mono, double fs);

/** Suggested settings for the profile, as (parameter ID, plain value) pairs, with a one-line reason
    per group of settings. The rules are explicit (docs/ASSISTANT.md): the kind of source chooses
    the space, its decay and pre-delay (tempo-aware for vocals), its brightness the high decay, its
    transients the transient guard, its voice share the clarity controls, and the "free the source"
    EQ cuts the wet by 2..5 dB in the two third-octave regions (200 Hz .. 5 kHz) where the source is
    strongest against pink noise, so the reverb leaves room for it. */
struct Suggestion
{
    std::vector<std::pair<std::string, float>> values;
    std::vector<std::string> reasons;
};
Suggestion suggestSettings (const SourceProfile& profile, double tempoBpm);

} // namespace zygote::reverb
