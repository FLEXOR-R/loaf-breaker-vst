// LOAF BREAKER VST, the clear window (2 Jan 2027): PATTERN. Its patterns in a row, five lanes of steps (the one in hand in its strong colour), one line under them: the step
// in hand, or what to do. The chain and DROP have the strip. All the rest in THIS PATTERN, half a panel over the lower lanes: nothing above it moves.
#pragma once
#include "Carry.h"
#include "Clear.h"
#include "ClearKick.h"
#include "Patterns.h"
#include "StepKnob.h"
#include "Waves.h"

namespace win::clear
{
class PatternScreen;
// a pattern, wherever it stands: P1. In hand, written, empty; the one that comes, the one a drop lands on
class PatTile : public Touch, public Target
{
public:
    PatTile(Ctx&, const Measure&, Patterns&, int p, bool wall = false);
    const Measure& z;
    Patterns& all;
    int p;
    bool wall;                           // one of the sixty-four: every one on a ground
    bool free = false;                   // the first one nobody wrote: a line round it
    bool empties = false;                // EMPTY under its number (the chain's picker)
    bool lands = false;                  // a drop, or the loop's end, brings it
    std::function<void()> hit;           // in place of taking it in hand
    void is(int pattern) { if (p != pattern) { p = pattern; seen = 0; look(); } }
    void look();                         // painted again if what it shows moved
    void paint(juce::Graphics&) override;
    Help helpNow() override { return all.help(p); }
    bool takes(const Cargo& k, juce::Point<int>) override { return all.takes(p, k); }
    juce::String would(const Cargo& k, juce::Point<int>) override { return all.would(p, k); }
    void aimed(const Cargo* k, juce::Point<int>) override { if (aim != (k != nullptr)) { aim = k != nullptr; repaint(); } }
    void given(const Cargo& k, juce::Point<int>) override { aimed(nullptr, {}); all.given(p, k); }
protected:
    juce::String said() override { return "PATTERN " + juce::String(p + 1); }
private:
    bool aim = false;
    uint64_t seen = 0;
};

// one of its panels
struct PatSheet : Sheet
{
    using Sheet::Sheet;
    virtual void fresh() {}              // what it shows may have moved
    virtual juce::Component* named(const juce::String&) { return nullptr; }
};

class PatternScreen : public Screen
{
public:
    enum Open : uint8_t { Nothing, This, More, Slice };
    enum Tab : uint8_t { Lane, Sounds, Takes, Daw, Chains, TABS };
    enum List : int8_t { None = -1, Kicks, Breaks, Seqs, Motions };
    explicit PatternScreen(Window&);
    ~PatternScreen() override;
    class Lanes;
    class Head;
    class Strip;

    Steps& s;
    Patterns& pats;
    void open(Open, int tab = -1, int list = None);
    Open opened() const { return now; }
    int tab = Lane, list = None;                     // THIS PATTERN's, as it was left; the whole list of one of ITS SOUNDS
    PatSheet* panel() { return sheet.get(); }
    void pick(bool);                                 // WHICH ONE COMES NEXT in the chain, in place of the line under the lanes
    bool picking() const { return picks; }
    Lanes& lanes() { return *area; }
    juce::Rectangle<int> cell(int lane, int step) const;   // in "STEPS" (the checks')

    // ---- what its parts share ----
    int p() const { return pats.inHand(); }
    juce::String mine() const { return "P" + juce::String(p() + 1); }   // "P1": the one in hand
    juce::String lane() const { return Steps::name(s.hand); }
    juce::String called(int kick) const;             // the kick 1..20: its name
    bool empty() const;                              // no hit in it, its break as the loop
    bool emptyLane(int l) const;
    std::vector<int> written() const;                // the patterns that have something
    int firstFree() const;                           // (-1: none)
    int sliceAt(int step) const;                     // the one heard there
    uint8_t roleAt(int slice) const;
    void whole() { if (one()) s.none(); }            // an act of the lane: a step in hand isn't a choice of steps (several framed are)
    bool one() const;
    int rhythmIs() const;                            // which of the four the lane in hand is (-1)
    void rhythm(int);
    void rotate(int by) { whole(); s.rotate(by); }
    void keepHeard();                                // what CHAOS and FILL play now, written
    void repeat(int lane, int step, bool mine);      // a click on a step of the break: in hand, silent, as the loop
    int sight = 0, from = 0;                         // how many steps in sight (0: all), the first
    void look(int sight_, int from_);
    void chain(int c) { pats.takeChain(c); look(); }
    void drop();
    juce::String dropSays() const;                   // "KICK ROLL FOR 2 BARS, A SILENCE, THEN P2"
    bool coming() const { return c.x.drop.state != 0; }
    bool dropsIntoAny() const { return c.x.drop.chance != 0; }
    std::shared_ptr<StepKnob> knob(int what);        // (StepKnob::What)

    void look();                                     // everything read again
    void shown() override { look(); }
    bool escape() override;
    bool key(const juce::KeyPress&) override;
    bool copy(bool paste) override;
    juce::Component* foot() override;
    Role role() const override { return Steps::role(s.hand); }
    juce::Component* named(const juce::String&) override;
    void resized() override;
    void paint(juce::Graphics&) override;
private:
    void told(const XModel::Moved&);
    void lay(juce::Rectangle<int> tools, juce::Rectangle<int> line);
    enum Line : uint8_t { Coming, Next, Waits, Blank, DrumStep, BrkStep, DrumNext, BrkNext };
    Line line() const;
    Board board;
    std::vector<std::unique_ptr<PatTile>> row, asks;
    std::unique_ptr<Lanes> area;
    std::unique_ptr<Head> heads[Steps::Lanes];
    std::unique_ptr<Strip> strip;
    Big *more, *left, *right, *rotL, *rotR, *keep, *reverse, *rest, *loop, *four, *same, *all, *shut;
    Words *rhythms, *bars, *loops, *hits, *times, *hat;
    Small *note, *chance, *nudge, *slice, *pitch;
    std::unique_ptr<PatSheet> sheet;
    std::vector<std::unique_ptr<PatSheet>> dead;
    Open now = Nothing;
    bool picks = false;
    juce::Rectangle<int> lab, toolLab, rotLab, sayAt, sightAt, pic;
    juce::String says_, label;
    int beatIs = -1;
};
std::unique_ptr<PatSheet> patternPanel(PatternScreen&);   // ClearPatternSet.cpp: the one of opened()

// small pictures, drawn from the pattern's own steps
void sixteen(juce::Graphics&, juce::Rectangle<float>, uint16_t bits, juce::Colour lit);   // a rhythm
void patternSmall(juce::Graphics&, juce::Rectangle<float>, const PatternScreen&, int part, bool notes);   // part: 0 all, 1 the lane in hand alone lit, 2 that lane's first bar
void rollPicture(juce::Graphics&, juce::Rectangle<float>, int roll, int bars, float at);   // the drop's: closer and closer, the silence, what it lands on
} // namespace win::clear
