// lbparts host: the DAW's named settings and its transport
#include "Parts.h"

int parts::partHost(const juce::StringArray&)
{
    Rig r;
    r.run(64);
    check(r.p.breaks().size() > 100, "the core and its breaks are there");
    return 0;
}
