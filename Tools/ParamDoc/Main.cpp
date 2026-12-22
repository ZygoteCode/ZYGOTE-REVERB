// zygote_reverb_paramdoc - prints the parameter table (docs/PARAMETERS.md) from the same
// specification the plug-in uses, so the documentation cannot drift from the code.
#include "DSP/Engine/ParameterSpecs.h"

#include <cstdio>
#include <string>

int main()
{
    using namespace zygote::reverb::params;
    const char* kinds[] = { "float", "bool", "choice", "int" };
    std::printf ("| ID | Name | Type | Range | Default | Unit | Group |\n|---|---|---|---|---|---|---|\n");
    for (const auto& s : specs())
    {
        std::string range, def;
        if (s.kind == Kind::Choice)
        {
            for (std::size_t i = 0; i < s.choices.size(); ++i)
                range += (i ? " / " : "") + s.choices[i];
            def = s.choices[(std::size_t) s.def];
        }
        else if (s.kind == Kind::Bool)
        {
            range = "off / on";
            def = s.def >= 0.5f ? "on" : "off";
        }
        else
        {
            char buf[96];
            std::snprintf (buf, sizeof buf, "%g .. %g%s", s.min, s.max, s.skewCentre > 0.0f ? " (skewed)" : "");
            range = buf;
            std::snprintf (buf, sizeof buf, "%g", s.def);
            def = buf;
        }
        std::printf ("| `%s` | %s | %s | %s | %s | %s | %s |\n", s.id.c_str(), s.name.c_str(), kinds[(int) s.kind], range.c_str(),
                     def.c_str(), s.unit.c_str(), s.group.c_str());
    }
    int sends = 0, eqs = 0, geqs = 0;
    for (const auto& s : specs())
    {
        sends += s.group == "Routing" && s.id.rfind ("snd_", 0) == 0;
        eqs += s.group == "EQ";
        geqs += s.group == "GEQ";
    }
    std::printf ("\n%d parameters (%d fixed, %d routing sends, %d parametric EQ, %d graphic EQ).\n", numParameters(), (int) kNumFixed,
                 sends, eqs, geqs);
    // The values of "Mod 1 Target" .. "Mod 6 Target": positions in this list (it only grows at its end).
    const auto& targets = modulationTargets();
    std::printf ("\n## Modulation targets\n\n%d targets, numbered from 0:\n\n", (int) targets.size());
    for (std::size_t i = 0; i < targets.size(); ++i)
        std::printf ("%s%d `%s`", i == 0 ? "" : (i % 8 == 0 ? ",\n" : ", "), (int) i, specs()[(std::size_t) targets[i]].id.c_str());
    std::printf (".\n");
    return 0;
}
