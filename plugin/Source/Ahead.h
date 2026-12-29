// LOAF BREAKER VST (28 Dec 2026): a sound tried in the beat before it is taken. The loop as it would be with that sound in is worked out by a core of the
// library's own (Hear.cpp), ahead of the one that plays and to the sample at its place: started from its very state, at a frame of its count. The audio
// thread hands out those frames in place of the ones just made, from a beat on, and crosses back to them; the core that plays never stops nor knows.
#pragma once
#include <juce_core/juce_core.h>
#include <atomic>
#include <limits>
#include <vector>

// one such loop: a ring of frames counted as the core that plays counts its own (coreFrames), written by the library, read by the audio thread
struct Ahead
{
    static constexpr int N = 1 << 17, W = 5;      // (3 s; the main's two sides, then KICK DRUMS BREAK as they go into the effects)
    enum { Free, Given };                         // (Free: the writer's to begin again)
    std::vector<float> f;
    std::atomic<int> st { Free };
    std::atomic<int64_t> to { 0 };                // written up to there
    int64_t begin = 0;                            // it may be heard from there: a beat
    uint32_t gen = 0;                             // which core plays (coreGen)
    const float* at(int64_t frame) const { return f.data() + (size_t) (frame & (N - 1)) * W; }
    float* at(int64_t frame) { return f.data() + (size_t) (frame & (N - 1)) * W; }
};

// what a loop ahead starts from, taken from the core that plays between two blocks. The rooms are made by who asks
struct AheadSeed
{
    std::vector<uint8_t> state, sound, image;
    std::shared_ptr<const juce::MemoryBlock> bank;   // the breaks it reads (Core::Bank): given to the core the copies go in, first, if it hasn't it
    uint64_t soundId = 0, imageId = 0;            // (those the copies have; taken again only when they have changed)
    uint64_t frames = 0, ms = 0, tick = 0;        // its count, its milliseconds; the last clock tick given to it (AheadBox::tick)
    uint32_t gen = 0, epoch = 0;
    bool playing = false, sync = false;
};

class AheadBox
{
public:
    static constexpr int FADE = 220;              // (5 ms)
    static constexpr int64_t NEVER = std::numeric_limits<int64_t>::max();

    // ---- the library's side (one thread) ----
    void give(Ahead* n)                           // heard from its beat on, in place of what is heard then
    {
        n->st = Ahead::Given;
        goAt = NEVER;
        if (auto* old = next.exchange(n)) old->st = Ahead::Free;
    }
    void letGo(int64_t since)                      // back to the loop that plays, from that frame on
    {
        if (auto* old = next.exchange(nullptr)) old->st = Ahead::Free;
        goAt = since;
    }
    int64_t now() const { return frame.load(); }  // the core's next frame
    bool heard() const { return on.load(); }
    std::atomic<uint32_t> epoch { 0 };            // moves with whatever a hand, the DAW's notes or its transport did: what was worked out ahead isn't so any more
    std::atomic<uint64_t> tick { 0 };             // the clock's last tick: its number since the start << 44 | the frame it came in at
    std::atomic<bool> wanted { false };           // (somebody listens)
    std::atomic<bool> live { true };              // (a DAW writing its file: only what the project plays)

    // ---- the audio thread's ----
    void stop() { if (goAt.load() == NEVER && (a != nullptr || next.load() != nullptr)) goAt = frame.load(); }   // (the music stopped)
    void mix(uint32_t gen, int64_t at, float* lr, float* st, int n)   // n frames just made, from frame `at` on
    {
        const bool jumped = frame.exchange(at + n) != at;
        if (a == nullptr && b == nullptr && next.load(std::memory_order_relaxed) == nullptr) return;
        if ((a != nullptr && a->gen != gen) || (b != nullptr && b->gen != gen) || ! live.load()) { drop(); return; }   // (another core plays, or a file is written)
        if (! crossing) {
            const int64_t go = goAt.load();
            auto* nx = next.load();
            if (nx != nullptr && nx->gen == gen && at + n > nx->begin - FADE && nx->to.load() >= at + n + FADE) {
                if (next.compare_exchange_strong(nx, nullptr)) { b = nx; from = juce::jmax(at, nx->begin - FADE); crossing = true; }
            } else if (a != nullptr && (go < at + n || a->to.load() < at + 2 * n + FADE)) {
                b = nullptr;                      // (let go; or the library is late: never a hole)
                from = juce::jmax(at, go == NEVER ? at : go);
                crossing = true;
            }
        }
        if (a == nullptr && b == nullptr) return;
        for (int i = 0; i < n; ++i) {
            const bool cut = i == 0 && jumped && on.load();   // (some of the core's frames were never given out: what was heard last dies away over what comes)
            const float w = ! crossing ? 0.0f : juce::jlimit(0.0f, 1.0f, (float) (at + i - from + 1) * (1.0f / (float) FADE));
            const float *pa = a != nullptr ? a->at(at + i) : nullptr, *pb = crossing && b != nullptr ? b->at(at + i) : nullptr;
            for (int k = 0; k < Ahead::W; ++k) {
                float& x = k < 2 ? lr[2 * i + k] : st[3 * i + k - 2];
                const float real = x, u = pa != nullptr ? pa[k] : real, v = pb != nullptr ? pb[k] : real;
                x = w <= 0.0f ? u : w >= 1.0f ? v : u + (v - u) * w;
                if (cut) ease[k] = was[k] - x;
                was[k] = x += ease[k];
                ease[k] = std::abs(ease[k]) < 1.0e-5f ? 0.0f : ease[k] * 0.975f;
            }
        }
        if (crossing && at + n - from >= FADE) {
            if (a != nullptr) a->st = Ahead::Free;
            a = b, b = nullptr, crossing = false;
            if (a == nullptr) for (auto& e : ease) e = 0.0f;
        }
        on = a != nullptr || (b != nullptr && at + n > from);
    }

private:
    void drop()
    {
        for (auto* x : { a, b }) if (x != nullptr) x->st = Ahead::Free;
        if (auto* x = next.exchange(nullptr)) x->st = Ahead::Free;
        a = b = nullptr;
        crossing = false;
        for (auto& e : ease) e = 0.0f;
        on = false;
    }
    std::atomic<Ahead*> next { nullptr };
    std::atomic<int64_t> goAt { NEVER }, frame { 0 };
    std::atomic<bool> on { false };
    Ahead *a = nullptr, *b = nullptr;             // heard; coming (none: the loop that plays)
    bool crossing = false;
    int64_t from = 0;
    float was[Ahead::W] {}, ease[Ahead::W] {};
};
