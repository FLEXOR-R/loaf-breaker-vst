// LOAF BREAKER VST (28 Dec 2026): the plugin's parts beside its processor, each in two files of its own and looking after one thing. The processor
// holds them; they reach the core through its silent() and hand() alone.
#pragma once
#include <juce_core/juce_core.h>

class LoafBreakerProcessor;

// a file whole, or as it was before (29 Dec 2026: JUCE's replaceWithData and copyFileTo don't look at what the disk answered: full, it put a file cut short in the
// place of the good one and said that all was well)
inline bool written(const juce::File& f, const void* data, size_t n)
{
    juce::TemporaryFile t(f, juce::TemporaryFile::useHiddenFile);
    bool ok = false;
    { juce::FileOutputStream s(t.getFile()); ok = s.openedOk() && s.write(data, n); s.flush(); ok = ok && s.getStatus().wasOk(); }
    return ok && t.getFile().getSize() == (juce::int64) n && t.overwriteTargetFileWithTemporary();
}
inline bool written(const juce::File& f, const juce::MemoryBlock& b) { return written(f, b.getData(), b.getSize()); }
inline bool copied(const juce::File& from, const juce::File& to)   // (to: not there yet)
{
    if (from.copyFileTo(to) && to.getSize() == from.getSize()) return true;
    to.deleteFile();
    return false;
}

// a part with something of its own in a project: written after the image under its four letters (one this version doesn't know is kept as it is
// and written again)
struct ProjectPart
{
    virtual ~ProjectPart() = default;
    virtual uint32_t tag() const = 0;
    virtual juce::MemoryBlock save() = 0;                  // whoever saves the project; empty: nothing written
    virtual void load(const juce::MemoryBlock& b) = 0;     // a project just read (empty: it says nothing), before its core or its image is in place
};
constexpr uint32_t fourLetters(char a, char b, char c, char d)
{
    return (uint32_t) (uint8_t) a | (uint32_t) (uint8_t) b << 8 | (uint32_t) (uint8_t) c << 16 | (uint32_t) (uint8_t) d << 24;
}
