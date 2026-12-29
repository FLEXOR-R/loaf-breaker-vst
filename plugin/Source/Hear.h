// LOAF BREAKER VST (28 Dec 2026): a sound of the library heard before it is taken (Ahead.h says how): the music plays, in the loop, from the next beat,
// in the place of the kick, the drum, the pattern or the break in hand; stopped, alone, once. Worked out by a thread and a core of its own (made when it
// is first asked for, let go of after a minute without use): the project, its UNDO, the DAW and the window's pictures know nothing of it.
#pragma once
#include "Ahead.h"
#include "Library.h"

class Hear : private juce::Thread
{
public:
    explicit Hear(LoafBreakerProcessor& p);
    ~Hear() override;
    enum After { AtOnce, NextBeat, OnceIn };      // the loop that plays again: now; on a beat; once what was taken has come in (a break: at the loop's end)
    void want(const LibSound& s);                 // any thread; the last one asked is the one heard
    void leave(After how);
    enum State { Nothing, Getting, InTheBeat, Alone };
    State state() const { return (State) shown.load(); }
    // (the tests', and whoever wants to say it) how long the last one took from being asked to being ready, ms; the frame it is heard from
    double readyMs() const { return took.load(); }
    int64_t from() const { return begins.load(); }
    int64_t seededAt() const { return seeded.load(); }   // (.. and the frame it starts from the core that plays)
    int loops() const { return nLoops.load(); }   // (how many loops were worked out since it was first asked)
    double aheadMs() const;                       // how much of it is worked out before it is needed
    bool loaded() const { return made.load(); }
    static std::atomic<int> keepMs;              // (its core kept so long after the last use)

private:
    void run() override;
    bool ready();                                 // the core there, clean: nothing of the loop before in its DELAY
    bool seed();                                  // it is the one that plays, as it is this instant
    bool put();                                   // the sound in the place of the one in hand
    bool begin();                                 // a loop ahead made and given
    void go(int64_t frames, Ahead* to);           // the core on by that many frames
    void topUp();
    void once();
    void drop();
    LoafBreakerProcessor& proc;
    Core core;
    AheadSeed s;
    Ahead pool[3];
    Ahead* cur = nullptr;                         // the one being written (the audio thread's until it is Free again)
    juce::CriticalSection askLock;
    LibSound ask, snd;                            // (ask: under askLock)
    std::atomic<int> asked { 0 }, left { -1 };    // (written under it, looked at before it is taken: a sound asked for; how it was let go, -1 it wasn't)
    std::atomic<double> askAt { 0.0 };
    bool have = false, clean = false;
    int blend = 0;                                // (a break that comes in over so many loops)
    // where the core ahead is: its count as it goes on from the one that plays, `shift` frames later than what it gives
    int64_t cf = 0, cms = 0, shift = 0;
    double nextTick = 0.0, spt = 0.0;
    bool ticks = false;
    double beat0 = 0.0, beatLen = 0.0;
    double lastMade = 0.0;
    int64_t goodbye = 0;                          // (the frame from which it is left; 0: not yet)
    uint32_t byeEpoch = 0;
    std::vector<float> lr, st;
    std::unique_ptr<lb_view_t> vw;
    std::atomic<int> shown { Nothing };
    std::atomic<double> took { 0.0 };
    std::atomic<int64_t> begins { 0 }, written { 0 }, seeded { 0 };
    std::atomic<bool> made { false };
    std::atomic<int> nLoops { 0 };
};
