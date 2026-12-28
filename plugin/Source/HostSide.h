// LOAF BREAKER VST (28 Dec 2026): the DAW's side: the settings it can automate under their own names, its transport followed (loops, jumps, bars, bypass)
#pragma once
#include "Parts.h"

class HostSide : public ProjectPart
{
public:
    explicit HostSide(LoafBreakerProcessor& p) : proc(p) {}
    uint32_t tag() const override { return fourLetters('L', 'B', 'H', '1'); }
    juce::MemoryBlock save() override;
    void load(const juce::MemoryBlock& b) override;

private:
    LoafBreakerProcessor& proc;
};
