// LOAF BREAKER VST (28 Dec 2026): the DAW's side: its transport followed (loops, jumps, bars, bypass), the settings it can automate under their own names
#pragma once
#include "Parts.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include "../../core/lbcore.h"
#include <atomic>

class Core;

// a macro says in the DAW what it moves: "MACRO 3: DRIVE"
class MacroParam : public juce::AudioParameterFloat
{
public:
    using juce::AudioParameterFloat::AudioParameterFloat;
    juce::String getName(int most) const override;
    bool moves(const juce::String& what);        // true: another function than before
private:
    juce::SpinLock l;
    juce::String fn;
};

class HostSide : public ProjectPart
{
public:
    explicit HostSide(LoafBreakerProcessor& p);  // (its settings are added to the plugin's here, after the eleven of before)
    ~HostSide() override;
    uint32_t tag() const override { return fourLetters('L', 'B', 'H', '1'); }
    juce::MemoryBlock save() override;
    void load(const juce::MemoryBlock& b) override;

    // ---- the transport: any thread ----
    // A new project: the DAW's PLAY starts LOAF BREAKER, its bar 1 on the DAW's next bar line (now, on one); its loop going back and a jump start it again
    // the same way. false: it plays by its own PLAY, in the DAW's tempo and, while the DAW plays, from the DAW's next bar.
    // The FM-1 has no song position: it always starts at its bar 1, whatever bar of the song the DAW is at.
    void setDawPlays(bool on) { how = on ? DawPlays : OwnPlay; }
    bool dawPlays() const { return how.load() != OwnPlay; }
    // a project of 0.9.138 or before: followed as it was then (bars of four beats, a loop going back not seen), until setDawPlays is called
    bool asBefore() const { return how.load() == AsBefore; }
    enum Doing { Own, Waiting, Following };      // by itself (the DAW stopped, SYNC off, stopped by hand); for the bar line; in step with the DAW
    Doing doing() const { return (Doing) state.load(); }

    // ---- the audio thread's (processBlock) ----
    // where the DAW is in these n samples; says true when its PLAY has just been pressed
    bool look(int n, double rate, const juce::AudioPlayHead* ph);
    // the DAW's clock for them, START, STOP and 24 a beat at their places (SYNC on), and its tempo to the core
    void clock(Core& core, bool sync, juce::MidiBuffer& out);
    void sayDoing(bool sync, bool running, bool started);        // (asBefore: the processor's own clock did it)
    bool playPressed(Core& core, bool sync);     // LOAF BREAKER's PLAY: true, kept here (it starts on the DAW's bar line)
    bool dawRuns() const { return runs; }
    bool dawTells() const { return tells; }      // (it says where it is in its bars)
    int barLines() const { return lines; }       // how many of its bar lines these samples cross
    // the DAW's notes: the ones held let go when it says ALL NOTES OFF (the FM-1 knows notes alone)
    void note(const uint8_t* d, int len, int at, juce::MidiBuffer& out);

    // ---- the settings the DAW automates (HostTable.h: the list, fixed for ever). Any thread ----
    // The core is the truth: each says what the FM-1 has, whoever moved it; what the DAW sets goes to the core at the next block.
    static int count();
    bool movedByHost(int i) const;               // the DAW moves it now (a light for the window)
    static int named(lb_xaddr_t a, int knob);    // the DAW's setting that this knob is, -1 none (for "automate this one")
    juce::AudioProcessorParameter* setting(int i) const;
    void hand(int i, bool on);                   // (the message thread) a hand of the window on it, off it: the DAW sees one hand from the first turn to the last
    void settle();                               // (not the audio thread) what the DAW has set and no block has taken yet, taken: before a project is saved
    void heldBack();                             // .. a project opened by the DAW: KICKS OFF, KILL BREAK, a ROLL it held, held again
    void opened(Core& core);                     // (the core's lock held) a core just started
    void settings(Core& core, double ms);        // the audio thread's, each block: what the DAW set, then what the core has

private:
    struct Named;
    struct Settings;
    std::unique_ptr<Settings> set;
    uint8_t heldIn[3] {};
    void heldNow(uint8_t* b) const;
    enum How { AsBefore, DawPlays, OwnPlay };
    LoafBreakerProcessor& proc;
    std::atomic<int> how { DawPlays }, state { Own };
    // the audio thread's own
    struct Piece { int at, n; double ppq, end; bool jumped; };
    Piece pc[4] {};                      // these samples, cut where the DAW's loop goes back
    int nPc = 0, lines = 0;
    bool here = false, tells = false, runs = false, ran = false, fresh = false, unheard = false;   // (unheard: SYNC was off, or a core just started)
    double bpm = 170.0, perQ = 1.0, bar = 4.0, bar0 = 0.0;       // (perQ: samples a quarter note; bar: its length, bar0: one of its lines, in quarter notes)
    bool tempoTold = false;
    double endPpq = 0.0, endLen = 0.0, endBpm = 170.0, loopLen = 0.0;   // where the last block's last piece began, how long it was, in samples over the rate
    double skipped = 0.0;                // what this jump jumps
    double loopA = 0.0, loopB = 0.0;     // the DAW's loop, now
    bool loops() const { return loopB - loopA > 0.06; }
    double before = 0.0;                 // the last block's length, in quarter notes
    bool wrapped = false, waiting = false, ticking = false;
    double tick0 = 0.0;                  // the first tick's place, and how many since
    int64_t ticks = 0;
    uint32_t held[4] {};
    double nextLine(double from) const;
};
