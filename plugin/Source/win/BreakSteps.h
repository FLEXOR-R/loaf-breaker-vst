// BREAK STEPS, in the break's sheet (29 Dec 2026, S/w47/d/e/10_break.png): the slice in hand, large; X1 to X4, BACKWARDS, REST; carried onto the BREAK lane, or put there
// step by step by clicks. AS RECORDED puts the pattern's break steps out, YOURS gives them back.
#pragma once
#include "Steps.h"
#include "Waves.h"
#include <array>

namespace win
{
class BreakSteps : public juce::Component
{
public:
    using Wrote = std::map<int, std::array<BrkVal, 32>>;     // by pattern
    BreakSteps(Ctx&, Steps&, BreakView&, Wrote&);
    ~BreakSteps() override;
    int slice() const { return at; }
    juce::Component* part(const juce::String&) const;       // "slice" "X1" .. "X4" "BACKWARDS" "REST" "AS RECORDED" "YOURS" (tests)
    bool hitTest(int x, int y) override;                    // (the column's title is under its first line)
    void paint(juce::Graphics&) override;
    void resized() override;
private:
    class Big;
    void turn(const juce::String& name, const std::function<void(BrkVal&)>&);
    void look();
    bool yours() const;
    Ctx& c;
    Steps& s;
    BreakView& v;
    Wrote& wrote;
    int at = 0;
    std::unique_ptr<Big> big;
    Button *x[4], *back, *rest, *asIs, *own;
    juce::Rectangle<int> words;
    std::function<void()> was;
    std::function<void(const std::set<int>&)> wasPick;
    Board board;
    JUCE_DECLARE_NON_COPYABLE(BreakSteps)
};
} // namespace win
