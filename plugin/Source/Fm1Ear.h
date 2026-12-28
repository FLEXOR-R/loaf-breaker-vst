// LOAF BREAKER VST (28 Dec 2026): AS ON THE FM-1: what would be sent, heard before it is: the very backup that would go, played by a core of its own that has
// the FM-1's own breaks and no other, in step to the frame with the one playing, crossed to at the loop's end, and back at a loop's end.
// Very close, not the same: that core is the PC's build (its echoes go up to 2 s, the FM-1's to 0.55), and there is no converter, no speaker in it.
// Who does what: a thread of its own makes that core, plays it ahead of time up to the loop's start asked for, then keeps a third of a second of it ready;
// the audio thread only takes frames of it (`mix`): nothing worked out there, nothing allocated, no lock. Never in a DAW's bounce.
#pragma once
#include "Core.h"
#include <juce_events/juce_events.h>
#include <atomic>
#include <memory>
#include <vector>

class LoafBreakerProcessor;

class Fm1Ear : public juce::ChangeBroadcaster, private juce::Thread, private juce::Timer
{
public:
    enum class At { Off, Making, Ready, Next, Heard, Leaving, Failed };   // Ready: at PLAY; Next: from the loop's end; Leaving: back at the loop's end
    struct Now
    {
        At at = At::Off;
        juce::String text;                                   // a sentence of it
        juce::StringArray replaced;                          // what isn't the same there: the breaks it doesn't have, and what plays instead
        bool stale = false;                                  // something has changed here since that backup was made (it is of a choice: ask again)
    };
    explicit Fm1Ear(LoafBreakerProcessor& p) : juce::Thread("As on the FM-1"), proc(p) {}
    ~Fm1Ear() override { stop(); }
    void stop();                                             // (the processor goes)

    // the message thread's
    void on();                                               // all this project has, as SEND ALL would send it; made again half a second after each change
    void on(std::shared_ptr<const juce::MemoryBlock> image, const juce::StringArray& replaced);   // that backup (Fm1Desk::Lists: out, changed)
    void off();                                              // back at the loop's end; its core goes a minute after
    bool isOn() const { return want.load(); }
    const Now& now() const { return shown; }
    static double keepMs;                                    // that minute (the tests': less)
    bool made() const { return has.load(); }                 // (its core is there)

    // the audio thread's, each time the core that plays has given m frames (the first is number `at`): those it is to hear are put in their place
    void mix(Core& c, float* lr, float* st, int m, uint64_t at, bool bounce);

private:
    static constexpr int LOOP = 64, HALF = 32, ROOM = 1 << 14, LATE = 132;   // in 16ths; frames kept ready; frames apart (3 ms): not in step any more
    struct Stream                                            // one core that plays ahead, from its 16th `from` on
    {
        Core core;
        uint32_t from = 0;                                   // the 16th its first frame begins (0, or a place in a loop of 64)
        uint64_t frames = 0, msDone = 0;                     // its clock
        std::vector<float> ring { std::vector<float>((size_t) ROOM * 5) };   // left, right, KICK, DRUMS, BREAK
        std::atomic<uint32_t> w { 0 }, r { 0 };              // frames written, read
        std::atomic<uint32_t> stepAt[256] {};                // where its last 16ths begin, in frames written; [step & 255]
        uint32_t stepN = 0;
    };
    void run() override;
    void timerCallback() override;
    std::unique_ptr<Stream> make(const juce::MemoryBlock& img, float bpm, uint32_t from, juce::String& why);
    static void give(Stream& s, int m, float* lr, float* st);
    void fill(Stream& s);
    void ask(bool again);

    LoafBreakerProcessor& proc;
    Now shown;
    std::atomic<bool> want { false }, has { false };
    std::atomic<int> state { 0 };                            // the thread's: 0 nothing, 1 making, 2 made, 3 can't
    juce::CriticalSection c;                                 // what is asked of the thread
    std::shared_ptr<const juce::MemoryBlock> image;          // null: this project's own, made by the thread
    juce::StringArray notes;
    juce::String why;
    uint32_t asked = 0, histSeen = 0;
    bool whole = true, stale = false;
    double changedAt = 0.0, offAt = 0.0;
    juce::WaitableEvent more;

    // between the thread and the audio's
    std::atomic<Stream*> next { nullptr }, gone { nullptr }; // made, waiting for its loop's start; done with, to be deleted
    std::atomic<bool> drop { false };                        // the one playing: not needed any more
    std::atomic<bool> lost { false };                        // out of step (a tempo turned, a DAW that jumped, a stop): made again
    std::atomic<float> heard { 0.0f };
    std::atomic<int> mainStep { -1 };                        // the 16th the playing one is on (-1 stopped)
    std::atomic<Stream*> live { nullptr };
    // the audio thread's own
    std::atomic<bool> held { false };                        // (`waiting` is there)
    Stream* waiting = nullptr;                               // the next one, until a loop's start that is its own
    float x = 0.0f;                                          // how much of it is heard
    bool to = false, out = false, stepDue = false;           // to be heard; not in step any more
    uint64_t stepFrame = 0;
    uint32_t stepNo = 0, began = 0;                          // the playing one's last 16th; the one it was on as the other came in
};
