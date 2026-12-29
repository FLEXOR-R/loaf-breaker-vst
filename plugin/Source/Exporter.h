// LOAF BREAKER VST (28 Dec 2026): what is dragged out of the window: a kick, a pattern as a loop, a chain, KICK DRUMS BREAK apart, the notes. Worked out on a core of
// its own (loaded when first asked, let go after a minute): the one that plays is only read, once, between two blocks; no page moves, nothing goes to UNDO.
#pragma once
#include "Parts.h"
#include "Core.h"
#include "Ahead.h"
#include <atomic>
#include <memory>
#include <vector>

class Exporter : public ProjectPart, private juce::Thread
{
public:
    enum Kind { Kick, Loop, Chain, Notes };
    enum Part { All, KickOnly, DrumsOnly, BreakOnly, Apart };      // (Apart: the three, a file each)
    struct What
    {
        Kind kind = Loop;
        int at = -1;                                               // Kick a memory 0..19, Loop and Notes a pattern 0..63, -1 the one in hand; Chain 0..7
        int part = All;                                            // (Loop and Chain)
        bool effects = false;                                      // the parts: each alone through the effects, or (false) as it goes into them, in mono
        double rate = 0.0;                                         // 0: the DAW's
        juce::MemoryBlock kick;                                    // (Kick: a kick that isn't in a memory, the library's)
    };
    struct Job
    {
        enum State { Waiting, Working, Ready, Failed, Stopped };
        std::atomic<int> state { Waiting };
        std::atomic<float> progress { 0.0f };
        // ---- to be read once it is Ready (said: once Failed too) ----
        juce::StringArray files;
        juce::String said;                                         // what it is and what it could not carry, whole sentences
        double bpm = 0.0, seconds = 0.0;
        int bars = 0, slices = 0, kicks = 0, drums = 0, lost = 0;  // (lost: what MIDI has no word for)
        double tookMs = 0.0;

        ~Job() { dir.deleteRecursively(); }                        // (its files are the plugin's: what was dropped is another copy)
        void cancel() { stop = true; }
        bool over() const { return state.load() >= Ready; }
        bool wait(int ms) const;                                   // Ready within that time
    private:
        friend class Exporter;
        What what;
        juce::String key;
        std::atomic<bool> stop { false }, seeded { false };
        uint64_t from = 0;                                         // (the plugin's madeOf when it was begun; its volume; the pattern and the kick in hand)
        float volume = 1.0f;
        int pattern = 0, slot = 0;
        juce::File dir;
        mutable juce::WaitableEvent end { true };
    };

    explicit Exporter(LoafBreakerProcessor& p);
    ~Exporter() override;

    // any thread but the audio one
    std::shared_ptr<Job> make(const What& w);                      // worked out beside, now or after those asked before
    std::shared_ptr<Job> ready(const What& w);                     // the mouse is over the handle: the one there is if it is still right, or a new one begun
    juce::StringArray take(const What& w, int ms = 300);           // the drag begins: the files to give it, in Documents/LOAF BREAKER/Dragged; none: not ready in that time (ask again)
    void notDropped(const juce::StringArray& files);               // the drag ended where nothing took it (the plugin's own window, Escape): they go
    bool busy() const { return working.load() || waiting.load() > 0; }
    bool awake() const { return loaded.load(); }                   // its core is there
    static juce::File dragged();
    static juce::File temp();
    static void clean();                                           // what a plugin that ended badly left there more than a day ago (once, at the first export)
    static juce::String about(const What& w);                      // what the window says beside the handle
    static juce::String kept();                                    // and where what was dropped is (it stays: a DAW that plays a dropped file from its place would lose it)
    static std::atomic<int> keepMs;                                // its core is let go after that long (a minute; the tests')

    uint32_t tag() const override { return fourLetters('L', 'B', 'E', '1'); }
    juce::MemoryBlock save() override { return {}; }               // (nothing of its own in a project)
    void load(const juce::MemoryBlock&) override {}

private:
    struct Sound
    {
        std::vector<float> lr, st;                                 // what was recorded: the mix, KICK DRUMS BREAK
        std::vector<lb_hit_t> hits;                                // from the loop's start
        int64_t start = 0, len = 0, next = 0;                      // the loop in it; where the next round begins
        int steps = 0, held = 0;                                   // its 16ths; the effects on, a bit each
        double bpm = 0.0;
        float gain = 1.0f;
        lb_look_t look {};
    };
    void run() override;
    void work(Job& j);
    bool wake();
    bool seed(Job& j);
    void go(int64_t frames, std::vector<float>* lr = nullptr, std::vector<float>* st = nullptr, std::vector<lb_hit_t>* hits = nullptr);
    bool play(Job& j, int only, Sound& s, float from, float to);   // the loop asked, gone round; only: a part heard alone (KickOnly .. BreakOnly)
    bool kick(Job& j);
    bool sound(Job& j);
    bool notes(Job& j);
    bool write(Job& j, const juce::String& name, const std::vector<float>& x, int channels, double rate, bool loop);
    juce::String titleOf(const Job& j) const;
    bool still(const Job& j) const;

    LoafBreakerProcessor& proc;
    juce::CriticalSection askLock;
    std::vector<std::shared_ptr<Job>> asked, made;                 // (made: the last few, for take)
    juce::StringArray given;                                       // (the files the last take wrote: not those that were there)
    uint32_t modelSerial = 0;                                      // (the pattern and the kick in hand as the window shows them: a chain moves on by itself)
    int patternNow = 0, slotNow = 0;
    std::atomic<bool> working { false }, loaded { false };
    std::atomic<int> waiting { 0 };
    // ---- its thread's ----
    Core core;
    AheadSeed s;
    std::vector<float> lrBuf, stBuf;
    int64_t cf = 0, cms = 0, heardAt = 0;
    juce::String patName;
};
