// Library.h says what this is
#include "PluginProcessor.h"
#include "Library.h"

juce::MemoryBlock Library::save() { return {}; }
void Library::load(const juce::MemoryBlock&) {}
