// lbparts export: what is dragged out
#include "Parts.h"

int parts::partExport(const juce::StringArray&)
{
    Rig r;
    r.run(64);
    check(r.p.breaks().size() > 100, "the core and its breaks are there");
    return 0;
}
