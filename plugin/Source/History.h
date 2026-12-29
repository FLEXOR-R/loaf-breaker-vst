// LOAF BREAKER VST (28 Dec 2026, FLEXOR: "undo / redo global, A/B"): every step of the sound, kept whole. A state is the core's own
// block (lbcore lb_state_*: everything a SAVE keeps), as it is and "plain" (what two are compared by), in pieces of 1 KB shared with the
// state before: a step costs what it changed. Nothing here is the audio thread's.
#pragma once
#include <juce_core/juce_core.h>
#include <array>
#include <memory>
#include <vector>

struct StateBlob
{
    using Piece = std::array<uint8_t, 1024>;
    std::vector<std::shared_ptr<const Piece>> p;
    size_t n = 0;
    bool empty() const { return n == 0; }
    void set(const uint8_t* s, size_t bytes, const StateBlob* like)   // (like: the pieces that are the same are its own)
    {
        std::vector<std::shared_ptr<const Piece>> q((bytes + 1023) / 1024);
        for (size_t i = 0; i < q.size(); ++i) {
            const size_t k = juce::jmin((size_t) 1024, bytes - i * 1024);
            if (like != nullptr && like->n == bytes && std::memcmp(like->p[i]->data(), s + i * 1024, k) == 0) { q[i] = like->p[i]; continue; }
            auto x = std::make_shared<Piece>();
            x->fill(0);
            std::memcpy(x->data(), s + i * 1024, k);
            q[i] = std::move(x);
        }
        p.swap(q);
        n = bytes;
    }
    void get(uint8_t* d) const
    {
        for (size_t i = 0; i < p.size(); ++i) std::memcpy(d + i * 1024, p[i]->data(), juce::jmin((size_t) 1024, n - i * 1024));
    }
};

struct StateFull { StateBlob raw, plain; };

struct OwnSet;                           // (OwnBreaks.h) the project's own breaks
struct HistoryStep
{
    StateFull from, to;
    std::shared_ptr<const OwnSet> ownFrom, ownTo;   // another project: its own breaks and those of the one before (none: not touched)
    juce::String what;                   // what it changed, as the window says it ("KICK: DRIVE")
    // a project or an FM-1 whose own breaks came with it: the whole image, the core started again on it
    bool whole = false;
    juce::MemoryBlock imgFrom, imgTo;    // (deflated)
    int rolesFrom = 1, rolesTo = 1;
    juce::String parFrom, parTo;         // the plugin's own part of a project (its parameters, macros, playlist); empty: not touched
    int abFrom = -1, abTo = -1;          // A | B: the side before and after (-1: not one)
};

class History
{
public:
    static constexpr size_t MAX_STEPS = 300;
    bool canUndo() const { return at > 0; }
    bool canRedo() const { return at < steps.size(); }
    HistoryStep& undoStep() { return *steps[at - 1]; }
    HistoryStep& redoStep() { return *steps[at]; }
    const HistoryStep* last() const { return at > 0 ? steps[at - 1].get() : nullptr; }
    void push(std::unique_ptr<HistoryStep> s)
    {
        steps.resize(at);
        steps.push_back(std::move(s));
        if (steps.size() > MAX_STEPS) steps.erase(steps.begin());
        at = steps.size();
    }
    juce::StringArray names(bool undo, int most) const   // (the next one first)
    {
        juce::StringArray a;
        for (size_t i = 0; (int) i < most && (undo ? i < at : at + i < steps.size()); ++i) a.add(steps[undo ? at - 1 - i : at + i]->what);
        return a;
    }
    void undone() { --at; }
    void redone() { ++at; }
    void clear() { steps.clear(); at = 0; }
    size_t size() const { return steps.size(); }
    size_t where() const { return at; }

private:
    std::vector<std::unique_ptr<HistoryStep>> steps;
    size_t at = 0;                       // the steps done: [0, at)
};
