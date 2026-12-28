// LOAF BREAKER VST (28 Dec 2026): LIVE: the kick in hand here and on the real FM-1 at the same time: each detent a knob of it really makes here (the core's own
// count: lb_x_runs) makes the same knob there move by as much, through the FM-1's own Studio messages (ED_KNOB); nothing is sent nor restarted, the music goes on.
// One question at a time, the turns made meanwhile added up; each answer says the names and the values there, compared with those here once the hand rests.
// A knob the FM-1 holds back for a moment (at OFF, at 40 HZ: 0.3 s, for a hand's sake) gets there by the list of its values.
// UNDO and REDO follow too: every knob there turned to where it is here. Not live: MAKE, DICE, a preset, a kick pasted (no knob turned them): said, and
// `follow` does the same for them, if the player wants it.
// The start: the FM-1 read (kept, dated), its knobs those of this version, the kick the same to the byte; else refused, in a sentence.
// All of it the message thread's; the port is Fm1Link's, held as long as it is on.
#pragma once
#include "Fm1Desk.h"
#include "lbcore.h"
#include <deque>
#include <map>
#include <set>

class Fm1Live : public juce::ChangeBroadcaster, private juce::Timer
{
public:
    // Refused: `text` why (sendFirst: `kick` is to be sent first, Fm1Desk::prepare's SendKick; when Parted, off first). Same: what is here is there. Moving: a hand turns, or
    // it is being looked at. Parted: `text` where, `apart` all of it
    enum class At { Off, Starting, Refused, Same, Moving, Parted };
    struct Now
    {
        At at = At::Off;
        juce::String word, text;                             // "SAME ON THE FM-1"; a sentence or two (Off: how it ended; empty: never on)
        juce::StringArray apart;                             // "DRIVE: GAIN 40% here, 35% there"
        int kick = -1;                                       // 0..19
        bool sendFirst = false, canFollow = false;
        bool canKeep = false, kept = false;                  // something turned and not kept yet; kept since its last turn
        bool canPutBack = false;                             // something turned: the FM-1 as it was when LIVE began, in one send (SEL there)
        bool operator==(const Now& o) const { return at == o.at && word == o.word && text == o.text && apart == o.apart && kick == o.kick && sendFirst == o.sendFirst
                                                     && canFollow == o.canFollow && canKeep == o.canKeep && kept == o.kept && canPutBack == o.canPutBack; }
    };
    explicit Fm1Live(LoafBreakerProcessor& p) : proc(p) {}
    ~Fm1Live() override { stop(); }
    void stop();                                             // (before the processor's cores go)

    void on();
    void off();                                              // the FM-1 is left as it plays: what was turned isn't saved there unless kept
    void keep();                                             // its SAVE
    void putBack();                                          // off, then the FM-1 as it was read when LIVE began (sent: a press of SEL)
    void undone() { undo = running; }                        // (the processor's: UNDO, REDO or A | B asked for)
    void follow();                                           // what no knob turned: every knob there turned until it says what it says here
    bool isOn() const { return shown.at == At::Starting || running; }
    const Now& now() const { return shown; }

private:
    struct Page { lb_xaddr_t ad; juce::String part, knob[4]; bool band = false; int bands = 0; };   // (band: its K4 chooses the band the three others are of)
    enum class Q { None, Go, Turn, Band, Look, Save, Ask };
    void timerCallback() override;
    void started();
    bool refuse(const juce::String& t, bool send = false);
    void ended(bool ok, const juce::String& t);
    void turns();                                            // those the core has written down since
    void next();                                             // the next question, if none waits
    void answered(bool ok, const std::vector<uint8_t>& a);
    void knob(const lb_xaddr_t& ad, int k, int n, Q what);
    bool towards(const lb_xaddr_t& ad);                      // its band in hand there; false: a question asked for it
    void other(int k);                                       // another kick in hand here
    void look(const lb_xaddr_t& ad);                         // to be compared (once)
    void compare(const lb_xaddr_t& ad, const std::vector<uint8_t>& a);
    void walk(bool mend);                                    // every page looked at
    void tell();
    const Page* page(int a) const { for (auto& p : pages) if (p.ad.a == a) return &p; return nullptr; }
    static juce::uint32 key(const lb_xaddr_t& a, int k) { return (juce::uint32) a.a << 16 | (juce::uint32) a.c << 8 | (juce::uint32) k; }

    LoafBreakerProcessor& proc;
    Now shown;
    bool running = false, reading = false, linked = false;
    Fm1Desk::Image was;                                      // the FM-1 as LIVE found it
    juce::uint32 same = 0;                                   // its kicks that are those here, a bit each
    int kick = 0, there = -1;                                // the one in hand here; there
    std::vector<Page> pages;
    std::deque<lb_xrun_t> todo;                              // turned here, not sent yet
    std::deque<lb_xaddr_t> looks;                            // to be compared
    std::map<int, int> bandAt;                               // by page: 1 + the band in hand there
    struct Mend { bool is = false; lb_xaddr_t ad {}; int k = 0, tries = 0; double at = 0.0; } mend;   // a knob on its way to where it is here
    bool mending = false;                                    // (looked at to be mended: a knob just turned, or `follow`)
    std::map<juce::uint32, juce::String> apart;
    Q asked = Q::None;
    lb_xaddr_t askedAd {};
    int misses = 0;
    juce::uint32 touched = 0, turned = 0;                    // the kicks turned since the last KEEP, since the start
    int goes = 0;                                            // the kick asked for there, in a row
    bool save = false, notKnobs = false;
    bool away = false;                                       // the kick in hand here isn't the one there
    bool fresh = false;                                      // nothing turned yet: a knob of another name is another version's
    std::set<juce::uint32> stuck;                            // the knobs that turned there don't get where they are here
    bool sure = true;                                        // each turn went as it was made: the same to the byte, not in words alone
    bool undo = false;
    bool others = false, silent = false;                     // why it stops: not the same knobs; no answer
    juce::uint32 histSeen = 0;
    double histAt = 0.0, quiet = 0.0, askAt = 0.0;
    juce::String said;                                       // of a KEEP
    std::shared_ptr<bool> alive = std::make_shared<bool>(true);
};
