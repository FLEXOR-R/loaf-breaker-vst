// LOAF BREAKER VST (28 Dec 2026): where the FM-1 is and what differs from it: one state at any time, its words, the one useful thing to do
#pragma once
#include "Parts.h"

class Fm1State : public ProjectPart
{
public:
    explicit Fm1State(LoafBreakerProcessor& p) : proc(p) {}
    uint32_t tag() const override { return fourLetters('L', 'B', 'F', '1'); }
    juce::MemoryBlock save() override;
    void load(const juce::MemoryBlock& b) override;

private:
    LoafBreakerProcessor& proc;
};
