// LOAF BREAKER VST (28 Dec 2026): how much of a chain a hand wrote. A chain plays with 4 or 8 patterns: with three the window writes a fourth, the last one again
// (FLEXOR: « Le dernier deux fois, marqué AUTO »). The chain itself is the FM-1's, whole; what is AUTO in it is only known here, by what the chain is: an UNDO, a
// project, another window find it again; a chain that came as it is from an FM-1 has none.
#pragma once
#include "Parts.h"
#include <array>
#include <vector>

class ChainMarks : public ProjectPart
{
public:
    using Chain = std::array<uint8_t, 8>;    // (lb_chains_t's: 0 none, 1 + the pattern)
    // the chain a hand of `n` patterns plays as: four or eight places
    static Chain whole(const uint8_t* by, int n)
    {
        Chain c {};
        const int to = n <= 0 ? 0 : n <= 4 ? 4 : 8;
        for (int i = 0; i < to; ++i) c[(size_t) i] = i < n ? by[i] : n < 3 ? by[i % n] : by[n - 1];
        return c;
    }
    void wrote(const Chain& c, int n)
    {
        const juce::ScopedLock sl(lock);
        for (auto it = all.begin(); it != all.end();) it = it->first == c ? all.erase(it) : it + 1;
        all.push_back({ c, n });
        if (all.size() > 64) all.erase(all.begin());
    }
    int byHand(const uint8_t* it) const      // its places a hand wrote; the rest is AUTO
    {
        Chain c;
        std::copy(it, it + 8, c.begin());
        const juce::ScopedLock sl(lock);
        for (auto& [k, n] : all) if (k == c) return n;
        int n = 0;
        while (n < 8 && it[n] != 0) ++n;
        return n;
    }
    uint32_t tag() const override { return fourLetters('L', 'B', 'C', '1'); }
    juce::MemoryBlock save() override
    {
        const juce::ScopedLock sl(lock);
        juce::MemoryBlock b;
        for (auto& [k, n] : all) { b.append(k.data(), 8); const auto v = (uint8_t) n; b.append(&v, 1); }
        return b;
    }
    void load(const juce::MemoryBlock& b) override
    {
        const juce::ScopedLock sl(lock);
        all.clear();
        const auto* p = static_cast<const uint8_t*>(b.getData());
        for (size_t i = 0; i + 9 <= b.getSize() && all.size() < 64; i += 9) {
            Chain c;
            std::copy(p + i, p + i + 8, c.begin());
            const int n = p[i + 8];
            if (n >= 1 && n <= 7 && whole(c.data(), n) == c) all.push_back({ c, n });   // (what isn't so was never written here)
        }
    }
private:
    mutable juce::CriticalSection lock;
    std::vector<std::pair<Chain, int>> all;
};
