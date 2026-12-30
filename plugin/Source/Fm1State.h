// LOAF BREAKER VST (28 Dec 2026): where the FM-1 is and what differs from it: one state at any time, its words, the one useful thing to do.
// The cable: the list of devices once a second while a window is open; its ports opened for a question (Fm1Link::look) when it appears and on a click, and
// shut at once. A stopped FM-1 is never read by itself: being read, it saves.
// The content: what the last exchange left on each FM-1, kept in the project with its date ("LBF1"), and against it, here: worked out by a thread of its own
// on the silent core, half a second after the last change. Between two readings what somebody does on the FM-1 is not known, and that is what is said.
// All of it the message thread's, but save and load (whoever does a project).
#pragma once
#include "Parts.h"
#include "Fm1Link.h"
#include "lbcore.h"
#include <memory>
#include <vector>

class Fm1State : public ProjectPart, public juce::ChangeBroadcaster, private juce::Timer, private juce::ChangeListener, private juce::Thread
{
public:
    enum class At { None, Held, Other, Old, There, Reading, Same, Here, Moved, Both, Sending, Press, Restart, Done, Failed, Controller, Live };
    enum class Tone { Nothing, Fine, Look, Busy, Wrong };    // what the colour says
    // what one click does. The window's own to do: OpenBackup (a file asked for), Install and Update (the site), How (where SEL and HOME are), Compare once
    // the FM-1 has been read (the two sides shown); SendThese, Get, PutBack (Fm1Desk::prepare's lists shown, then its go); the others act() does
    enum class Act { Nothing, OpenBackup, TryAgain, Install, Update, Compare, Cancel, SendThese, Get, PutBack, How, Again, StopAndSend, GiveBack, LiveOff };
    struct Item { int kind, i; juce::String name; };         // kind 0 a kick, 1 a pattern, 3 a piece of the rest (LB_PIECE_*, named)
    struct Now
    {
        At at = At::None;
        Tone tone = Tone::Nothing;
        juce::String word, line;                             // the small place in the header; what is true now, a sentence or two
        Act act = Act::Nothing;
        juce::String label;                                  // the button's
        int percent = -1;                                    // of a transfer (-1: not known)
        int seconds = -1;                                    // left to press SEL
        std::vector<Item> here, there;                       // changed on this side, on that one, since the last exchange
        juce::String version;                                // "1.0.1"
        int edition = 0, playing = -1;                       // 1 everybody's, 2 a CUSTOM; as last asked
        bool asking = false;                                 // (which FM-1 is it?)
        bool sent = false;                                   // the last thing done: sent, read again, the same as what was sent (whatever else differs)
        bool operator==(const Now& o) const;
    };
    explicit Fm1State(LoafBreakerProcessor& p);
    ~Fm1State() override { stop(); }
    void start();                                            // (the processor made whole)
    void stop();                                             // (before its cores go)

    const Now& now() const { return shown; }                 // (a change message when it isn't what it was)
    Act act();                                               // the button pressed: done; or handed back, the window's to do
    void ask();                                              // a click elsewhere on it: who it is, playing or not
    static const char* const SITE;

    // ---- the desk says ----
    using Image = std::shared_ptr<const juce::MemoryBlock>;
    void read(const Image& i, bool sameOne = false);         // the FM-1 just read (sameOne: the one just sent to, whatever is in it now)
    uint32_t project() const { const juce::ScopedLock sl(c); return loads; }   // (moves as another project is opened in this plugin)
    void exchanged(const std::vector<Item>& items, bool whole);   // that image's items now the same on both sides (whole: all it holds)

    uint32_t tag() const override { return fourLetters('L', 'B', 'F', '1'); }
    juce::MemoryBlock save() override;
    void load(const juce::MemoryBlock& b) override;

    static constexpr int MACHINES = 4;                       // FM-1s remembered by a project: the last ones
    struct Memory { int edition = 0; juce::String version; juce::int64 when = 0; juce::MemoryBlock z; };   // (z: its backup, deflated)
    std::vector<Memory> memories() const { const juce::ScopedLock sl(c); return mem; }
    bool still() const { return working.load() == 0; }       // nothing being worked out
    bool caughtUp() const;                                   // still, and the last change made here is in what is said (the message thread; the checks')
    void whenStill(std::function<void()> f, bool again = false);   // done once it is (the message thread; again: compared once more first)
    Image lastExchange(juce::String& when) const;            // what the last exchange left on the FM-1, and here; none
    void hear(const juce::MemoryBlock& block);               // a kick's or a pattern's (kickRead, patRead), over the output; rendered on this thread
    Image known(juce::String& asOf) const;                   // what the FM-1 has: just read (asOf empty), or as the last exchange left it; none

private:
    struct Job { enum { See, Exchanged, Compare, Hear } kind; Image img; int edition = 0; juce::String version; std::vector<Item> items; bool whole = false; };
    struct Found { bool told = false, memory = false, read = false; lb_diff_t here {}, there {}, apart {}; lb_list_t names {}, names2 {}; juce::int64 when = 0; };
    void timerCallback() override;
    void changeListenerCallback(juce::ChangeBroadcaster*) override;
    void run() override;
    void cable();                                            // is it there: once a second
    void look();
    void left();                                             // it isn't there any more
    void transferOver();
    void push(Job j);
    void tell();                                             // `shown` made again
    Now make();
    void content(Now& n);
    // the thread's
    void see(const Job& j);
    void change(const Job& j);
    void compare();
    int nearest(const juce::MemoryBlock& img, int edition);
    juce::MemoryBlock base(int k) const;

    LoafBreakerProcessor& proc;
    Now shown;
    bool isThere = false, on = false;
    int tries = 0;                                           // questions asked by itself since it appeared
    double appeared = 0.0, nextLook = 0.0, listed = 0.0;
    Fm1Link::Why lookWhy = Fm1Link::Why::Done, badWhy = Fm1Link::Why::Done;
    bool looked = false, bad = false, done = false;
    juce::String badText;
    uint32_t heard = 0;                                      // the desk's last words read
    bool deskBad = false;                                    // it stopped of its own: the cable had nothing wrong
    uint32_t histSeen = 0;
    double moved = 0.0;                                      // when something changed here (0: worked out since)

    mutable juce::CriticalSection c;                         // what follows: this thread's, the message thread's, a project's
    std::vector<Memory> mem;
    int cur = -1;                                            // the one plugged in, or the last one
    uint32_t loads = 0;
    std::vector<Job> jobs;
    Image last;                                              // the FM-1 as it is now, read since it was plugged in
    Found found;
    std::atomic<int> working { 0 };
    juce::WaitableEvent more;
    std::vector<std::function<void()>> waiting;
    std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>>(true);
};
