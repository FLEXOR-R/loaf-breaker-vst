// A step's value as a knob of the window: what is turned for the steps chosen, or for the next ones (28 Dec 2026, Grid.cpp's; its own file since the clear window
// turns the same ones, 2 Jan 2027)
#pragma once
#include "Controls.h"
#include "Steps.h"

namespace win
{
struct StepKnob : Value
{
    Steps& s;
    enum What : uint8_t { Hits, Note, Chance, Nudge, Slice, BPitch, Times } w;
    juce::StringArray all;
    juce::String called, says;
    StepKnob(Steps& ss, What ww) : s(ss), w(ww)
    {
        switch (w) {
        case Hits: called = "HITS IN THE STEP", says = "How many hits in the step, evenly."; all = { "1", "2", "3", "4" }; break;
        case Note: called = "NOTE", says = "The kick's note on it, in semitones."; all = numbers(-8, 7, 1, {}, true); break;
        case Chance: called = "CHANCE", says = "How often it plays; 1:2 the first loop of two, 2:2 the second."; for (int i = 0; i < 6; ++i) all.add(chance(i)); break;
        case Nudge: called = "NUDGE", says = "How late it comes, in sixteenths of a step."; all = numbers(0, 7, 1); break;
        case Slice: called = "SLICE", says = "What the break plays there: a slice, the loop's own, or nothing."; all = { "REST", "LOOP" }; for (int i = 1; i <= 32; ++i) all.add(juce::String(i)); break;
        case BPitch: called = "PITCH", says = "The slice's pitch, in semitones."; all = numbers(-12, 12, 1, {}, true); break;
        case Times: called = "TIMES", says = "The slice again inside its step."; all = { "X1", "X2", "X3", "X4" }; break;
        }
    }
    bool brk() const { return w >= Slice; }
    int of(const StepVal& v) const { return w == Hits ? v.hits : w == Note ? v.note + 8 : w == Chance ? v.cond : v.nudge; }
    int of(const BrkVal& v) const { return w == Slice ? v.slice : w == BPitch ? v.pitch + 12 : v.flags >> 1 & 3; }
    void to(StepVal& v, int i) const { if (w == Hits) v.hits = (uint8_t) i; else if (w == Note) v.note = (int8_t) (i - 8); else if (w == Chance) v.cond = (uint8_t) i; else v.nudge = (uint8_t) i; }
    void to(BrkVal& v, int i) const { if (w == Slice) v.slice = (uint8_t) i; else if (w == BPitch) v.pitch = (int8_t) (i - 12); else v.flags = (uint8_t) ((v.flags & 1) | i << 1); }
    bool chosen() const { return brk() ? s.sel[Steps::Break] != 0 : s.drums(); }
    // the first one's; `differ`: not all the same
    int read(bool* differ = nullptr) const
    {
        int a = -1;
        if (differ) *differ = false;
        if (brk()) {
            if (! chosen()) return of(s.brkPen);
            for (int k : s.places(Steps::Break)) { const int v = of(s.brk(k)); if (a < 0) a = v; else if (differ && v != a) *differ = true; }
            return a;
        }
        if (! chosen()) return of(s.pen);
        for (int l = 0; l < 4; ++l) if (s.sel[l]) for (int k : s.places(l)) if (const auto d = s.drum(l, k); d.on) { const int v = of(d); if (a < 0) a = v; else if (differ && v != a) *differ = true; }
        return a < 0 ? of(StepVal {}) : a;   // (only empty ones: what they would begin with)
    }
    void sync() { if (const int n = 2 + juce::jmax(1, s.q.slices); w == Slice && all.size() != n) { all = { "REST", "LOOP" }; for (int i = 1; i < n - 1; ++i) all.add(juce::String(i)); } }
    juce::String name() override { return called; }
    juce::String text() override { sync(); bool d; const int i = read(&d); return d ? "..." : all[i]; }
    float at() override { return (float) read() / (float) (all.size() - 1); }
    const juce::StringArray* list() override { sync(); return &all; }
    int index() override { return read(); }
    juce::String sentence() override { return says + (chosen() ? " Every step framed takes it; an empty one comes on." : " No step is framed: the next ones put are so."); }
    juce::String start() override { return all[brk() ? of(BrkVal {}) : of(StepVal {})]; }
    int state() override { return w == Note && (chosen() ? s.sel[0] == 0 : s.hand != 0) ? 2 : w >= BPitch && ! chosen() && s.brkPen.slice < 2 ? 1 : 0; }
    juce::String why() override { return w == Note ? "ONLY THE KICK HAS NOTES" : w >= BPitch ? "NO SLICE IS IN HAND: IT TURNS WITH ONE" : ""; }
    void begin() override { s.begin(); }
    void end() override { s.end(); }
    void each(const std::function<int(int)>& f)
    {
        sync();
        const int top = all.size() - 1;
        if (! chosen()) { if (brk()) to(s.brkPen, juce::jlimit(0, top, f(of(s.brkPen)))); else to(s.pen, juce::jlimit(0, top, f(of(s.pen)))); if (s.changed) s.changed(); return; }
        if (brk()) s.setBreak(juce::String("BREAK STEP ") + (w == Slice ? juce::String("SLICES") : called), [&](BrkVal& v) { to(v, juce::jlimit(0, top, f(of(v)))); });
        else s.setDrums(juce::String("STEPS' ") + (w == Hits ? juce::String("HITS") : called), [&](StepVal& v, int l) { if (w != Note || l == 0) to(v, juce::jlimit(0, top, f(of(v)))); });
    }
    void set(int i) override { each([i](int) { return i; }); }
    void put(float f) override { set(juce::roundToInt(f * (float) (all.size() - 1))); }
    void step(int n) override { each([n](int v) { return v + n; }); }
    bool toStart() override { set(brk() ? of(BrkVal {}) : of(StepVal {})); return true; }
};
} // namespace win
