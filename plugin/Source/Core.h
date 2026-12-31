// LOAF BREAKER VST: one firmware core, its own copy of the core library (lbcore.dll / liblbcore.so) loaded from a
// temporary file: each instance of the plugin has its own (the firmware keeps its state in globals). Not thread-safe:
// the processor calls it under its lock.
#pragma once
#include <juce_core/juce_core.h>
#include <atomic>
#include <cstdint>
#include "lbcore.h"

class Core
{
public:
    Core() = default;
    ~Core();
    bool load(juce::String& error);      // a fresh copy of the library, not yet booted
    inline static std::atomic<int> refuse { 0 };   // (the checks': how many copies are said to be refused)
    bool loaded() const { return lib != nullptr; }
    void unload();

    int (*abi)() = nullptr;
    void (*init)(uint32_t ms) = nullptr;
    void (*ms)(int frame) = nullptr;
    void (*audio)(float* lr, uint32_t frames) = nullptr;
    void (*audioEx)(float* lr, float* st, uint32_t frames) = nullptr;   // (ABI 21) and KICK DRUMS BREAK
    int (*midiIn)(uint32_t pkt) = nullptr;
    int (*midiOut)(uint32_t* pkt) = nullptr;
    int (*perfOut)(uint32_t* msg, uint32_t* ago) = nullptr;   // (ABI 29) what the player played, as notes
    void (*button)(int b, int down) = nullptr;
    void (*key)(int k, int down, int vel) = nullptr;
    void (*turn)(int role, int detents) = nullptr;
    void (*tempo)(int detents) = nullptr;
    void (*seq)(lb_seq_t* q) = nullptr;
    int (*step)(int op, int a, int b, int c, int d) = nullptr;
    void (*patterns)(uint8_t* out) = nullptr;
    int (*scan)(lb_part_t* out, int max) = nullptr;
    int (*options)(int part, int knob, lb_opts_t* o) = nullptr;
    int (*set)(int part, int knob, int steps) = nullptr;
    void (*master)(int v) = nullptr;
    uint32_t (*screen)(uint16_t* rgb565) = nullptr;
    uint32_t (*leds)(uint8_t* out, uint32_t n) = nullptr;
    void (*lights)(uint32_t* o) = nullptr;
    void (*turnHw)(int role, int detents) = nullptr;
    void (*ctlKeys)(int on) = nullptr;
    int (*playing)() = nullptr;
    uint32_t (*flashSize)() = nullptr;
    uint32_t (*flashGet)(uint8_t* out, uint32_t n) = nullptr;
    int (*flashSet)(const uint8_t* in, uint32_t n) = nullptr;
    void (*save)() = nullptr;
    void (*sync)(int on) = nullptr;
    void (*hostTempo)(float bpm) = nullptr;
    int (*skN)() = nullptr;
    int (*skName)(int f, char* out, int cap) = nullptr;
    float (*skGet)(int f) = nullptr;
    void (*skSet)(int f, float v) = nullptr;
    void (*bank)(const uint8_t* p, uint32_t n) = nullptr;
    int (*breaks)() = nullptr;
    int (*get)(int what) = nullptr;
    void (*model)(lb_model_t* m) = nullptr;
    void (*bseq)(lb_bseq_t* o) = nullptr;            // (ABI 22: HOME › BRK SEQ)
    int (*bseqNames)(char* out, int max) = nullptr;  // (ABI 38: what BRK SEQ goes through, 16 bytes each)
    int (*bseqEdit)(int op, int a, int b) = nullptr;
    void (*view)(int kind, lb_view_t* o) = nullptr;   // (ABI 23: the pages' own views)
    int (*viewEdit)(int kind, int op, int a, int b, int c) = nullptr;
    uint32_t (*wave)(float* cols, int n, float* slices, int* nslices) = nullptr;
    int (*keyIndex)(int black, int i) = nullptr;
    int (*keyKnobs)(int black, int i, lb_keyknobs_t* o) = nullptr;
    void (*keyKnobTurn)(int black, int i, int k, int d) = nullptr;
    uint32_t (*fm1Export)(uint8_t* out, uint32_t cap, char* report, uint32_t rcap) = nullptr;
    uint32_t (*fm1ExportFor)(const uint8_t* fm1, uint32_t fn, uint8_t* out, uint32_t cap, char* report, uint32_t rcap) = nullptr;
    int (*fm1Edition)(const uint8_t* img, uint32_t n) = nullptr;
    int (*edition)() = nullptr;          // 0 everybody's, 1 FLEXOR's own (core/lbcore.h)
    int (*fm1Import)(const uint8_t* img, uint32_t n, char* report, uint32_t rcap) = nullptr;
    int (*fm1List)(const uint8_t* img, uint32_t n, lb_list_t* o) = nullptr;
    int (*fm1Owns)(const uint8_t* img, uint32_t n) = nullptr;
    int (*fm1Diff)(const uint8_t* a, uint32_t na, const uint8_t* b, uint32_t nb, lb_diff_t* o) = nullptr;   // what differs between two backups
    uint32_t (*fm1Mix)(const uint8_t* a, uint32_t na, const uint8_t* b, uint32_t nb, uint32_t mask, uint8_t* out, uint32_t cap) = nullptr;
    uint32_t (*fm1Put)(const uint8_t* fm1, uint32_t n, const lb_pick_t* p, int np, uint8_t* out, uint32_t cap, char* rep, uint32_t rcap) = nullptr;
    uint32_t (*kickSize)() = nullptr;
    int (*kickRead)(const uint8_t* img, uint32_t n, int k, uint8_t* blob) = nullptr;
    uint32_t (*kickRender)(const uint8_t* blob, float* lr, uint32_t frames) = nullptr;
    uint32_t (*fm1PutKicks)(const uint8_t* fm1, uint32_t n, const uint8_t* blobs, const uint8_t* to, int nk, uint8_t* out, uint32_t cap) = nullptr;
    int (*vstPutKicks)(const uint8_t* blobs, const uint8_t* to, int nk) = nullptr;
    int (*breakName)(int i, char* out, int cap) = nullptr;
    void (*breakGo)(int i) = nullptr;
    void (*track)(int t, lb_track_t* o) = nullptr;
    void (*trackWrite)(const lb_track_t* t) = nullptr;
    void (*trackPlay)(int op, int t) = nullptr;
    uint32_t (*picSig)(int what) = nullptr;
    int (*pic)(int what, int n, int ms, float* out) = nullptr;
    void (*eyes)(int on) = nullptr;      // the FM-1's screen shown or not (its pages' pictures worked out or not)
    int (*wt)(float* y, float* ya, int n, char* table, char* place, int cap) = nullptr;   // (ABI 30: DISTO's wavetable curve)
    int (*waveMM)(float* mm, int n) = nullptr;
    int (*fxList)(char (*names)[16], int max, int* cur) = nullptr;
    void (*drumHit)(int d) = nullptr;
    // (ABI 26) mode X: settings by address
    int (*xRead)(const lb_xaddr_t* ad, int n, lb_xknob_t* out) = nullptr;
    int (*xTurn)(lb_xaddr_t ad, int knob, int detents, lb_xknob_t* after) = nullptr;
    int (*xStep)(lb_xaddr_t ad, int knob, int steps, lb_xknob_t* after) = nullptr;
    int (*xOptions)(lb_xaddr_t ad, int knob, lb_opts_t* o) = nullptr;
    int (*xParts)(int what, lb_xpart_t* out, int max) = nullptr;
    // (ABI 34, 28 Dec 2026) this core's whole state handed to another copy of the library, never heard (core/lbtwin.c), and what a SAVE keeps
    // as one block, for UNDO, REDO, A | B and a project opened while it plays (core/lbstate.c)
    uint32_t (*flashStore)() = nullptr;
    uint32_t (*twinSize)(int what) = nullptr;
    uint32_t (*twinSerial)(int what) = nullptr;
    void (*twinTake)(int what, uint8_t* b) = nullptr;
    int (*twinPut)(int what, const uint8_t* b) = nullptr;
    uint32_t (*stateSize)() = nullptr;
    void (*stateGet)(uint8_t* raw, uint8_t* plain) = nullptr;
    uint32_t (*stateDiff)(const uint8_t* a, const uint8_t* b) = nullptr;
    void (*stateAt)(const uint8_t* b, int32_t* kick, int32_t* brk, int32_t* pat) = nullptr;
    void (*stateStep)(uint8_t* out, const uint8_t* nowRaw, const uint8_t* nowPlain, const uint8_t* fromRaw, const uint8_t* fromPlain,
                      const uint8_t* toRaw, const uint8_t* toPlain) = nullptr;
    void (*stateWhole)(uint8_t* out, const uint8_t* nowRaw, const uint8_t* toRaw, int keep) = nullptr;
    int (*statePut)(const uint8_t* b, int how) = nullptr;
    void (*roles)(int asFm1) = nullptr;
    int (*rolesNow)() = nullptr;
    int (*fm1Take)(const uint8_t* fm1, uint32_t n, const lb_pick_t* p, int np, char* rep, uint32_t rcap) = nullptr;
    // (ABI 37, 28 Dec 2026) what the one window asks: lbcore.h says which only read (the silent core's) and which are the hand's
    int (*xSay)(const lb_xaddr_t* ad, int n, lb_xsay_t* out) = nullptr;
    int (*xVsay)(lb_xaddr_t ad, int knob, char* out, int cap) = nullptr;
    int (*xList)(lb_xaddr_t ad, int knob, lb_xlist_t* l) = nullptr;
    int (*xPut)(lb_xaddr_t ad, int knob, float to, int most, lb_xknob_t* after) = nullptr;
    int (*xPick)(lb_xaddr_t ad, int knob, const char* val, lb_xknob_t* after) = nullptr;
    int (*xFxList)(lb_xaddr_t ad, char (*names)[16], int max, int* cur) = nullptr;
    int (*xCurve)(int what, float* db, int n) = nullptr;
    int (*wtShapes)(float* y, int n) = nullptr;   // (its table's nine curves)
    int (*look)(lb_look_t* o) = nullptr;
    int (*lookKeep)() = nullptr;
    void (*drop)(lb_drop_t* o) = nullptr;
    int (*dropDo)(int list, int op, int v) = nullptr;
    int (*fn)(int f, int down) = nullptr;
    int (*fnOn)(uint8_t* on, int max) = nullptr;
    uint32_t (*patSize)() = nullptr;
    int (*patRead)(const uint8_t* img, uint32_t n, int p, uint8_t* blob) = nullptr;
    int (*patInfo)(const uint8_t* blob, lb_patinfo_t* o) = nullptr;
    int (*patPut)(int p, const uint8_t* blob) = nullptr;
    uint32_t (*fm1PutPats)(const uint8_t* fm1, uint32_t n, const uint8_t* blobs, const uint8_t* to, int np, uint8_t* out, uint32_t cap) = nullptr;
    uint32_t (*patRender)(const uint8_t* blob, float* lr, uint32_t frames) = nullptr;
    void (*patOwns)(uint8_t* out) = nullptr;
    int (*patOwn)(int p, int what, int v) = nullptr;
    void (*chains)(lb_chains_t* o) = nullptr;
    int (*chainDo)(int op, int a, int b, int c) = nullptr;
    void (*kkeys)(lb_kkeys_t* o) = nullptr;
    int (*kkeysDo)(int op, int a, int b) = nullptr;
    uint32_t (*drumSize)() = nullptr;
    int (*drumRead)(int v, int k, uint8_t* blob) = nullptr;
    int (*drumPut)(int v, int k, const uint8_t* blob) = nullptr;
    int (*drumName)(const uint8_t* blob, char* out, int cap) = nullptr;
    uint32_t (*pieceCrc)(const uint8_t* blob) = nullptr;   // the same sound or pattern, the same number
    uint32_t (*drumRender)(int v, const uint8_t* blob, float* lr, uint32_t frames) = nullptr;
    int (*kickPicOf)(const uint8_t* blob, int n, int ms, float* out) = nullptr;
    int (*kickName)(const uint8_t* blob, char* out, int cap) = nullptr;
    int (*kickPut)(int k, const uint8_t* blob) = nullptr;
    int (*kickMix)(const uint8_t* from, const uint8_t* keep, uint32_t parts, uint8_t* out) = nullptr;
    int (*bankSwap)(const uint8_t* p, uint32_t n) = nullptr;
    void (*heard)(int on) = nullptr;     // what is played, hit by hit (core/lbheard.c), and the loop's length: a core of the asker's own
    int (*heardOut)(lb_hit_t* o, int max) = nullptr;
    int (*loop16)(float* bpm) = nullptr;
    void (*heardPlay)(int on) = nullptr;
    int (*stepAt)(uint32_t* step, int* ago) = nullptr;            // a 16th begun: to put two cores in step
    int (*xRuns)(lb_xrun_t* out, int max, int* lost) = nullptr;   // what its knobs were turned by: for a real FM-1 that follows
    uint32_t (*fm1Says)(const uint8_t* in, uint32_t n, uint8_t* out, uint32_t cap) = nullptr;   // (the tests': this core as the FM-1)
    int (*reset)(int what) = nullptr;    // RESET: 0 THIS KICK, 1 ALL KICKS, 2 THE DRUMS, 3 FX AND MIX, 4 KEYS AND KNOBS, 6 EVERYTHING
    // the break bank beside the library (breaks.bank: every break, 44.1 kHz 16-bit), read once, shared by every instance
    static const juce::MemoryBlock& bankFile();
    // (28 Dec 2026, OwnBreaks.h) a core holds the bank it reads for as long as it reads it: the plugin's, or that one and the project's own breaks after it
    using Bank = std::shared_ptr<const juce::MemoryBlock>;
    static Bank plugins() { return { Bank(), &bankFile() }; }   // (the file's: nobody's to let go of)
    void give(Bank b);                   // before init, or to a core whose whole state comes next (twinPut)
    bool swapTo(Bank& b);                // to the one that plays (bankSwap); done: b is the one of before, its asker's to let go of
    const Bank& held() const { return bankHeld; }
    static int slots(const Bank& b) { return b == nullptr || b->getSize() < 16 ? 0 : (int) juce::ByteOrder::littleEndianShort(static_cast<const char*>(b->getData()) + 6); }
    static const std::map<juce::String, std::pair<juce::String, juce::String>>& breakIndex();

private:
    std::unique_ptr<juce::DynamicLibrary> lib;
    juce::File copy;
    Bank bankHeld;
};
