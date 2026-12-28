// LOAF BREAKER VST (28 Dec 2026): breaks of the player's own, made from sound files dropped in: cut, their tempo found, kept in the project
#pragma once
#include "Parts.h"

class OwnBreaks : public ProjectPart
{
public:
    explicit OwnBreaks(LoafBreakerProcessor& p) : proc(p) {}
    uint32_t tag() const override { return fourLetters('L', 'B', 'W', '1'); }
    juce::MemoryBlock save() override;
    void load(const juce::MemoryBlock& b) override;

private:
    LoafBreakerProcessor& proc;
};
