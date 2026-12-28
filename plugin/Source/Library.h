// LOAF BREAKER VST (28 Dec 2026): the sounds and patterns kept: kicks, patterns, drums, presets, breaks, each with its name, tags and star; found, heard in the beat, loaded
#pragma once
#include "Parts.h"

class Library : public ProjectPart
{
public:
    explicit Library(LoafBreakerProcessor& p) : proc(p) {}
    uint32_t tag() const override { return fourLetters('L', 'B', 'N', '1'); }
    juce::MemoryBlock save() override;
    void load(const juce::MemoryBlock& b) override;

private:
    LoafBreakerProcessor& proc;
};
