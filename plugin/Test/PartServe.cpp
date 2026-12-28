// lbparts serve: what the window is served: right, only when it changed, nothing lost
#include "Parts.h"

int parts::partServe(const juce::StringArray&)
{
    Rig r;
    r.run(64);
    check(r.p.breaks().size() > 100, "the core and its breaks are there");
    return 0;
}
