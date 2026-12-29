// LOAF BREAKER VST, the one window (28 Dec 2026, ONE VIEW): the FM-1 at home in it. Its sign, always in the top bar: where it is, how much differs, the one useful button.
// Its page, at the sound's place: what differs, here beside there, each thing SENT, GOT or LEFT; what will be done said before it is; the sending in its three steps;
// what it had, kept with its date. And the machine: playing this window with it, its screen, its settings, all of it both ways.
// What is true is Fm1State's, what is done Fm1Desk's, a knob turned on both Fm1Live's: this shows them. Nothing here moves by itself, nothing is sent without a press.
#pragma once
#include "Waves.h"
#include "../Fm1State.h"
#include "../Fm1Live.h"
#include "../Fm1Ear.h"

namespace win
{
class Fm1Panel : public juce::Component, private juce::ChangeListener
{
public:
    explicit Fm1Panel(Ctx&);
    ~Fm1Panel() override;
    static constexpr int leastWidth = 700, leastHeight = 300;
    static int wantedHeight(int width) { return juce::jlimit(320, 560, juce::roundToInt((float) width * 0.37f)); }   // (the sound's place: its picture, its two rows, its sheet)

    enum Page : uint8_t { Exchange, Machine };
    void show(Page);
    Page page() const { return at; }

    // ---- the one useful button: the sign's ----
    struct Useful { juce::StringArray words; bool main = false; juce::String name, sentence; std::function<void()> act; };   // (words empty: none)
    Useful useful();
    std::function<void()> onMoved;       // it, or what the sign says, isn't what it was

    // ---- what the rows say to do (tests, the window's keys) ----
    using Desk = Fm1Desk;
    const Desk::Sides& sides() const { return both; }
    const Desk::Lists& lists() const { return whole != nullptr ? *whole : now; }
    int toSend() const, toGet() const;
    void side(int kind, int i, Desk::Side);                  // that row's
    void move(int kind, bool send, int from, int to);        // one put at another number
    void prepare(const Desk::Ask&);      // all of it, a copy put back ..: its lists shown, done by the button
    bool inside(const juce::File& backup);                   // a backup beside this project, in the FM-1's place, to get from (false: it isn't one)
    void closeBackup();
    void shelve(int kind, int i, const juce::String& name);  // the other side's own kick or pattern kept in the library, nothing of this project changed
    bool ofBackup() const { return bak != nullptr; }
    void letGo();                        // that one not wanted any more
    void go();                           // what the lists say, now
    void act();                          // the state's own button
    bool settled() const { return ! waiting && ! dirty; }    // compared, nothing newer waits
    void undoMoves() { moves.clear(); said.clear(); again(); fresh(); }   // what was said of the lines and what was put elsewhere, forgotten
    int screens() const;                 // pictures of its screen taken (tests)
    juce::Component* named(const juce::String&) const;       // a button, a tile ("K5"), a row ("ROW K5") by its name (tests, a tour)
    static juce::String differs(LoafBreakerProcessor&, const juce::MemoryBlock& here, const juce::MemoryBlock& there, int most = 3);   // two kicks, knob by knob: "END: AIR 10% HERE, OFF ON THE FM-1"

    void resized() override;
    void paint(juce::Graphics&) override;
    void visibilityChanged() override { looked(); }
    void parentHierarchyChanged() override { looked(); }

    struct Line { bool moved = false; int at = 0; };         // a row of the sides, or one of `moves`
private:
    class Row;
    class Table;
    class Tile;
    class Its;
    class Stage;
    class Copies;
    class Mine;
    friend class Fm1Sign;
    void changeListenerCallback(juce::ChangeBroadcaster*) override;
    void looked();                       // in sight, or not any more
    void fresh();                        // what is here has changed: compared again, once it is still
    void compared(const Desk::Sides&);
    void again();                        // the lists made again, everything told
    void tell();
    std::vector<Desk::Change> picks() const;
    void openBackup();
    void saveBackup();
    juce::String ago() const;            // "READ AT 14:32"

    Ctx& c;
    Page at = Exchange;
    Desk::Sides both;
    Desk::Lists now;                     // the rows'
    std::shared_ptr<Desk::Lists> whole;  // all of it, or a copy, in place of the rows
    juce::String wholeSays;              // .. and its name, when its own is a file's
    Desk::Image bak;                     // a backup, in the FM-1's place
    juce::String bakName;
    std::map<int, Desk::Side> said;      // the player's word on a row (kind * 100 + i), in place of what is offered
    std::vector<Desk::Change> moves;
    std::vector<Line> shown;             // the table's rows
    std::set<int> wasApart;
    bool inSight = false, waiting = false, dirty = true, going = false, sure = false;
    uint32_t serial = 0;                 // moves with `both`
    uint32_t project = 0;                // the one the rows, what was said of them and the lists are of
    juce::String readAt;

    Board board;
    Button *bRead, *bHear;
    Tabs* pages;
    std::unique_ptr<Table> table;
    std::unique_ptr<Its> its;
    std::unique_ptr<Stage> stage;
    std::unique_ptr<Copies> copies;
    std::unique_ptr<Mine> mine;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Rectangle<int> head;
    JUCE_DECLARE_NON_COPYABLE(Fm1Panel)
};

// ---- in the top bar, always there: one line ----
class Fm1Sign : public Touch, private juce::ChangeListener
{
public:
    Fm1Sign(Ctx&, Fm1Panel&);
    ~Fm1Sign() override;
    static constexpr int leastWidth = 150;
    static int wantedWidth(int window) { return window >= 1500 ? 300 : 218; }
    void look();                         // (the window's too, when another thing is in hand)
    juce::String words() const { return said; }
    Button& button() { return *b; }
    void paint(juce::Graphics&) override;
    void resized() override { lay(); }
    Help helpNow() override;
private:
    void changeListenerCallback(juce::ChangeBroadcaster*) override { look(); }
    void lay();
    Fm1Panel& page;
    std::unique_ptr<Button> b;
    juce::StringArray says;
    juce::String said, before;
    Role ink = Role::dim;
    int dot = 0;                         // 1 changed here, 2 changed there, 4 the same
    bool there = false, open = false;
};
} // namespace win
