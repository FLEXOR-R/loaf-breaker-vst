// LOAF BREAKER VST: what goes between the VST, the FM-1 and the kicks' library (28 Dec 2026, out of the manager's window: shut, it took the plan and
// what it had read with it). One a processor, no window: the FM-1 as it was last read, the changes planned, and their carrying out.
// The rules, FLEXOR's and the exchange's own faults of before:
//  - the FM-1 is read again just before it is written, and only what is planned changes in it; what somebody changed on it since it was read, at a
//    place the plan writes, stops it all: named, looked at first
//  - every FM-1 read is kept, dated (Documents/LOAF BREAKER/Backups): what it had can always be put back, as it is
//  - nothing is said done that was not read back; refused, or lost on the way: nothing has changed anywhere, the plan is still there
//  - what comes from the FM-1 is what was seen and heard when it was picked, whatever is read after
#pragma once
#include <juce_events/juce_events.h>
#include "lbcore.h"
#include <functional>
#include <memory>
#include <vector>

class LoafBreakerProcessor;

class Fm1Desk : public juce::ChangeBroadcaster
{
public:
    enum { VST, FM1, LIB };                                  // the three sides
    using Image = std::shared_ptr<const juce::MemoryBlock>;
    struct Change                                            // a kick (kind 0), a pattern (1), a track (2), a piece of the rest (3: LB_PIECE_*, from and to it) put somewhere
    {
        int kind, src, from, dst, to;                        // (to a library: to -1)
        juce::File file;                                     // from the library
        juce::String name, was;                              // what goes there, what it replaces
        Image img;                                           // from the FM-1: as it was picked
    };
    explicit Fm1Desk(LoafBreakerProcessor& p) : proc(p) {}
    ~Fm1Desk() override { *alive = false; }

    // the FM-1 as last read (or a .bak in its place)
    bool have() const { return img != nullptr; }
    bool fromFile() const { return file; }
    Image image() const { return img; }
    const lb_list_t& list() const { return have1; }
    // the plan (the message thread's, as everything here): never changed while it is being carried out
    const std::vector<Change>& planned() const { return plan; }
    bool add(const Change& c);                               // (at a place already planned: in its stead)
    bool drop(int kind, int dst, int to);
    bool clear();
    juce::File libTo;                                        // the folder the library's new kicks go into

    void read(std::function<void(bool)> then = {});                                           // over USB; the plan stays
    bool open(const juce::File& bak);                        // a .bak in the FM-1's place
    void apply(const juce::File& bak = {});                  // the plan (bak: where to, when a .bak is in the FM-1's place)
    bool toBak() const;                                      // (that file is wanted)
    void sendAll();                                          // the VST whole to the FM-1
    void getAll();                                           // the FM-1 whole into the VST
    bool getFile(const juce::File& bak);                     // a .bak into the VST
    void sendFile(const juce::File& bak);                    // a .bak to the FM-1 as it is: what it had, put back
    void putBack(const Image& i);                            // this, that it had
    void putBack();                                          // what the FM-1 had before the last send
    bool canPutBack() const { return had != nullptr; }
    void again(bool stopIt);                                 // the last thing asked of the FM-1, once more (stopIt: a playing FM-1 stopped first: the player's own word)
    bool aboutFm1() const { return withFm1; }                // what `text` says is of the FM-1 (not of a file)

    // ---- the shortest ways: each one call, and before it what it will do, said (28 Dec 2026) ----
    // prepare works out the lists (reading the FM-1 first if nothing is known of what it has); the window shows them; go does that, and that alone: an FM-1
    // that isn't as the lists say any more stops it, named. The manager's own plan is left as it is
    enum class Way { SendKick, SendPattern, SendChanged, SendAll, PutBack, SendFile, GetKick, GetPattern, GetChanged, GetAll, Chosen };
    struct Ask { Way way; int from = 0, to = -1; juce::File file {}; };   // from, to: a kick 0..19, a pattern 0..63 (to -1: the same number)
    struct Lists
    {
        Way way = Way::SendAll;
        bool ok = false;                                     // (false: `what` says why there is nothing to do)
        juce::String what, button;                           // "SEND K4 GABBER TO THE FM-1'S K4", "SEND"
        juce::StringArray goes, changed, stays, replaces;    // as it is; not the same there, and how; not taken along; what is written over, by name
        juce::String then;                                   // the press, the restart; or UNDO
        juce::String asOf;                                   // the FM-1's side as it was then (empty: just read)
        bool playing = false;                                // the FM-1 plays: go(l, true) stops it first, go(l) says so and does nothing
        std::vector<Change> picks;                           // (empty: whole)
        Image on, out;                                       // the FM-1 the lists are about; what is sent to it
        uint32_t project = 0;                                // the project they were made of (Fm1State::project)
    };
    void prepare(const Ask& a, std::function<void(const Lists&)> then);
    void go(const Lists& l, bool stopIt = false);
    Lists lists(const std::vector<Change>& picks, const Image& on, Way way = Way::Chosen);   // of a choice made piece by piece (either way across, both at once)

    // ---- side by side: every kick, every pattern, the rest in its pieces, here and on the FM-1 (28 Dec 2026) ----
    enum Side { Leave, ToFm1, ToHere };
    struct Row
    {
        int kind, i;                                         // (as a Change's)
        juce::String name;                                   // "K4", "P12", "DRUMS"
        juce::String here, last, there;                      // in words: a kick's name, a pattern's break and hits; last: as the last exchange left it
        bool apart = false, hereMoved = false, thereMoved = false;   // not the same on both; not as at the last exchange, here, there
        Side side = Leave;                                   // what is to be done with it: the window's to change; at first what only one side has changed
    };
    struct Sides { juce::String why, asOf, when; Image here, last, there; std::vector<Row> rows; };   // (rows empty: why. asOf: the FM-1 not read since; when: the last exchange's date)
    enum class Of { Here, Last, There };
    void sides(bool readIt, std::function<void(const Sides&)> then);   // (readIt: the FM-1 read first; else what is known of it)
    Sides beside(const Image& backup) { return table(backup, {}); }   // a backup in the FM-1's place, only to be got from (rows empty: not one)
    Lists chosen(const Sides& s);                            // what the rows' sides say, in lists, for go()
    void hear(const Sides& s, const Row& r, Of of);          // a kick alone, a pattern once through (with the kicks and drums of here)

    bool busy() const { return working; }
    void cancel();

    juce::String text;                                       // what is going on, or how it ended
    int percent = -1;                                        // of it (-1: none)
    bool failed = false;
    uint32_t serial = 0;                                     // moves with each text

    static juce::String label(int kind, int i) { return kind == 3 ? piece(i) : (kind == 0 ? "K" : kind == 1 ? "P" : "TRACK ") + juce::String(i + 1); }
    static juce::String piece(int i);                        // "DRUMS"
    static juce::String name(const lb_list_t& l, int kind, int i);
    static juce::File home();                                // Documents/LOAF BREAKER
    static juce::File kicks() { return home().getChildFile("Kicks"); }
    static juce::File backups() { return home().getChildFile("Backups"); }
    static juce::File homeAt;                                // (the tests': another one)
    static bool keep(const juce::MemoryBlock& image);        // a dated copy, unless it is what the last one has; false: it could not be written
    void readWas(const juce::MemoryBlock& image) { copied = keep(image); }   // (the link's: each FM-1 read whole, before anything is done with it)
    bool kept() const { return copied; }                     // the FM-1 as last read has its dated copy: without it nothing goes to it (29 Dec 2026: a full disk, and
                                                             // the send went on over what nobody had kept)
    static juce::String notKept();                           // why, in words
    static juce::Array<juce::File> copies();                 // the dated copies, the newest first
    static juce::String when(const juce::File& copy);        // "28 Dec 2026  18:42"
    static juce::StringArray notThere(const juce::String& report);   // exportFm1's report: the breaks the FM-1 doesn't have, and what plays there instead
    static juce::MemoryBlock asItKeeps(const juce::MemoryBlock& sent, const juce::MemoryBlock& back);   // what was sent, as long as the FM-1's own firmware keeps it
    juce::String differs(const juce::MemoryBlock& a, const juce::MemoryBlock& b, uint32_t butRest = 0);   // "K4, P12, its settings"; empty: the same

private:
    void tell(const juce::String& t, int pct = -1, bool bad = false);
    void ended(const juce::String& t, bool bad) { working = false; if (asided) { plan = aside; aside.clear(); asided = false; } tell(t, -1, bad); if (auto f = std::exchange(readThen, {})) f(! bad); }
    std::function<void(bool)> readThen;                    // (of a reading: whoever asked for it)
    bool begin(bool fm1 = true);                             // (false: something is under way, said)
    void took(const juce::MemoryBlock& i, bool isFile);
    void fetch(std::function<void()> then, bool toSend = false);   // the FM-1 read (img it), then (toSend: it can't be playing)
    void sendImage(const juce::MemoryBlock& b, Image seen = {});   // a backup to the FM-1 as it is
    void sendWhole(Image seen, Image shown = {});            // (shown: what the lists said goes: that, whatever is turned or opened here since)
    bool elsewhere(bool said = false);                       // another project was opened in this plugin since it was asked for (said: told, ended)
    void getWhole(Image seen);
    void applyOn(Image seen);                                // the plan, on the FM-1 as it was then
    bool moved(const Image& seen);                           // it isn't as it was seen any more: said, stopped
    void said(Lists& l, const juce::MemoryBlock& out);       // (the lists of a send: `out` in the place of l.on)
    void taken(Lists& l, const juce::MemoryBlock& from);
    void itsAge(Lists& l);                                   // (an older firmware: what of a kick it can't keep, said)
    void itsBreaks(Lists& l);                                // (a CUSTOM beside everybody's plugin: its breaks, said)
    Lists make(const Ask& a, const Image& on, const juce::String& asOf);
    Sides table(const Image& there, const juce::String& asOf);
    void same(const std::vector<Change>& v, bool whole);     // (to Fm1State: these are now the same on both sides)
    void put(const juce::MemoryBlock& i, const juce::String& after, std::function<void(const juce::String&)> then);
    bool build(const std::vector<Change>& v, const juce::MemoryBlock& on, juce::MemoryBlock& out, juce::String& said);
    lb_diff_t diff(const juce::MemoryBlock& a, const juce::MemoryBlock& b);
    void carry(const juce::String& first);                   // the library's and the VST's part of the plan
    static bool none(const lb_diff_t& d) { return (d.kick | d.pat[0] | d.pat[1] | d.rest) == 0u; }
    static bool has(const lb_diff_t& d, const Change& c) { return c.kind == 0 ? (d.kick >> c.to & 1u) != 0 : c.kind == 1 ? (d.pat[c.to >> 5 & 1] >> (c.to & 31) & 1u) != 0 : c.kind == 3 ? (d.rest >> c.to & 1u) != 0 : d.rest != 0; }

    LoafBreakerProcessor& proc;
    std::vector<Change> plan, aside;
    bool asided = false;                                     // (the manager's plan put by while one of the short ways goes)
    Image img;
    lb_list_t have1 {};
    bool file = false, working = false, withFm1 = false, stopFirst = false, copied = true;
    uint32_t opened = 0;                                     // the project it was asked in
    Image had;                                               // the FM-1 before the last send
    std::function<void()> order;
    std::shared_ptr<bool> alive = std::make_shared<bool>(true);
};
