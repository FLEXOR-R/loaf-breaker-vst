// HostSide.h says what this is
#include "PluginProcessor.h"
#include "HostSide.h"

juce::MemoryBlock HostSide::save() { return {}; }
void HostSide::load(const juce::MemoryBlock&) {}
