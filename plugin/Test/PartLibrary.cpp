// lbparts library: the sounds and patterns kept
#include "Parts.h"

int parts::partLibrary(const juce::StringArray&)
{
    Rig r;
    r.run(64);
    check(r.p.breaks().size() > 100, "the core and its breaks are there");
    return 0;
}
