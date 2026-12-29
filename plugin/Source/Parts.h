// LOAF BREAKER VST (28 Dec 2026): the plugin's parts beside its processor, each in two files of its own and looking after one thing. The processor
// holds them; they reach the core through its silent() and hand() alone.
#pragma once
#include <juce_core/juce_core.h>

class LoafBreakerProcessor;

// a part with something of its own in a project: written after the image under its four letters (one this version doesn't know is kept as it is
// and written again)
struct ProjectPart
{
    virtual ~ProjectPart() = default;
    virtual uint32_t tag() const = 0;
    virtual juce::MemoryBlock save() = 0;                  // whoever saves the project; empty: nothing written
    virtual void load(const juce::MemoryBlock& b) = 0;     // a project just read (empty: it says nothing), before its core or its image is in place
};
constexpr uint32_t fourLetters(char a, char b, char c, char d)
{
    return (uint32_t) (uint8_t) a | (uint32_t) (uint8_t) b << 8 | (uint32_t) (uint8_t) c << 16 | (uint32_t) (uint8_t) d << 24;
}
