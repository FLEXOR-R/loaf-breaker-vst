// LOAF BREAKER VST (28 Dec 2026): what is dragged out of the window: a sound, the loop, KICK DRUMS BREAK apart, the notes
#pragma once
#include "Parts.h"

class Exporter : public ProjectPart
{
public:
    explicit Exporter(LoafBreakerProcessor& p) : proc(p) {}
    uint32_t tag() const override { return fourLetters('L', 'B', 'E', '1'); }
    juce::MemoryBlock save() override;
    void load(const juce::MemoryBlock& b) override;

private:
    LoafBreakerProcessor& proc;
};
