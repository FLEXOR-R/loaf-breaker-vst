// lbparts breaks: the player's own breaks
#include "Parts.h"

int parts::partBreaks(const juce::StringArray&)
{
    Rig r;
    r.run(64);
    check(r.p.breaks().size() > 100, "the core and its breaks are there");
    return 0;
}
