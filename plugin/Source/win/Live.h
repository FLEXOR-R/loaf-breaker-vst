// Playing it, the settings of it (28 Dec 2026): what each key does, the KICK KEYS' rhythms, HOME's four knobs, at the sound's place while a key is in hand; the eight
// drops and ARP's effects, at the list's place. The keys themselves: Keys.h.
#pragma once
#include "Keys.h"

namespace win
{
class DropBank;

// ---- the sound's three places with a key in hand: the window's right part, from under the top bar to over the patterns ----
class KeysPage : public juce::Component
{
public:
    explicit KeysPage(Ctx&);
    ~KeysPage() override;
    enum View : int8_t { Functions, Rhythms };
    void handMoved();                    // the window's: another thing in hand (a black key: its functions; a white one: its rhythm)
    void show(View);
    View shown() const { return view; }
    int blackKey() const { return black; }    // 0..10, 11 OCT-, 12 OCT+ (with SEL or REC)
    int whiteKey() const { return white; }
    int layer() const { return lay; }
    juce::Component* named(const juce::String&) const;   // a button or a setting by its name (tests, a tour)
    juce::Rectangle<int> cellOf(int fn) const;           // a function's place in this component (-2 ITS OWN)
    juce::Rectangle<int> stepOf(int key, int step) const;
    static juce::StringArray values(LoafBreakerProcessor&, bool black, int i, int k);   // every value a key's setting takes, read in the silent core
    void resized() override;
    void paint(juce::Graphics&) override;
private:
    class Table;
    class Editor;
    class Title;
    struct Col { juce::String title; float w = 1.0f; bool shown = true; juce::Rectangle<int> r; std::vector<juce::Component*> rows; juce::Component* dial = nullptr; std::function<void(juce::Graphics&, juce::Rectangle<float>)> pic; Title* opens = nullptr; };
    enum { ColKey, ColSlice, ColRoll, ColArp, ColKicks, ColK16, ColK1, ColK2, ColK3, ColK4, Cols };
    void told(const XModel::Moved&);
    void look();                         // what is shown follows the key in hand
    void lay_();
    void setKey(int black, int white, int layer);
    void setMode(int);
    bool ownChoice() const;              // the key in hand has one: ARP's effect, the note; what GATE, DUB, REVERSE, FREEZE, HALF SPEED, RANDOM take
    int rollKey() const;                 // the key whose own choice is shown: what a roll takes, ARP's effect, the note
    void picture(juce::Graphics&, juce::Rectangle<float>) const;
    juce::String title() const;
    Ctx& c;
    std::shared_ptr<WhiteJob> job;
    Playing play;
    Board board;
    std::unique_ptr<Table> table;
    std::unique_ptr<Editor> editor;
    std::vector<std::unique_ptr<Title>> titles;
    std::vector<std::pair<juce::String, juce::Component*>> names;
    Col col_[Cols];
    Button *fnB, *kkB, *layerB[4], *octB[2], *modeB[6], *latchB;
    Pick *layout, *rolls;
    Control *keyLine[2][4], *keyPick[2][4];
    View view = Functions;
    int black = 0, white = 0, lay = 0;
    juce::String was[Layers][13], had[Layers][13];   // each key's function before the one it has
    juce::String head, sayS, sayMode, rollSeen;
    std::pair<uint16_t, int> kkSeen { 0, 0 };
    int headEnd = 0, whiteAt = -1;
    bool small = false;
    int hh = 28, st = 22, tt = 20, dl = 42, lnh = 20, nl = 4, sheetY = 0;
    JUCE_DECLARE_NON_COPYABLE(KeysPage)
};

// ---- the list's place: the eight drops, how one builds and where it lands; ARP's effects ----
class Drops : public juce::Component
{
public:
    explicit Drops(Ctx&);
    ~Drops() override;
    void handMoved();
    void tab(int);                       // 0 DROPS, 1 ARP EFFECTS
    void part(int);                      // 0 BUILD, 1 EFFECT, 2 LANDS, 3 KICKS (its bank, and how far each drop's kick moves)
    void take(int drop);                 // that one in hand, 0..7
    juce::Component& tile(int i) const;  // (tests: the tab shown's)
    juce::Component* named(const juce::String&) const;
    void resized() override;
    void paint(juce::Graphics&) override;
private:
    class Tile;
    class Kicks;
    void told(const XModel::Moved&);
    void look();
    Ctx& c;
    std::shared_ptr<DropBank> bank;
    Board board;
    Tabs *tabs, *parts, *pages;
    std::vector<std::unique_ptr<Tile>> tiles[2];
    std::vector<Control*> builds, lands, ends, vary, arp, shown;
    Kicks* kicks = nullptr;
    uint32_t histAt = 0;
    std::vector<std::pair<juce::String, juce::Component*>> names;
    int at = 0, side = 0, page = 0, titleY = 0, fx = 0, underY = 0;
    juce::String words;
    JUCE_DECLARE_NON_COPYABLE(Drops)
};

// ---- the eight drops: the machine shows one at a time and turns PRESETS on its page to go to another. The others are read in the silent core ----
class DropBank : private juce::Timer
{
public:
    struct Look { juce::String bars, roll, gap; bool operator==(const Look&) const = default; };
    explicit DropBank(XModel& m) : x(m) {}
    static std::shared_ptr<DropBank> of(XModel&);
    Look d[8];
    bool have = false;
    void read();                         // all eight again
    void seen();                         // the model moved: the one in hand as it is now
    void take(int n, std::function<void()> then = {});
    int shown() const { return want >= 0 ? want : x.drop.sel; }
    std::function<void()> moved;
private:
    void timerCallback() override;
    XModel& x;
    int want = -1, tries = 0, wait = 0;
    WhiteJob::Job back = WhiteJob::Slices;
    std::function<void()> then;
};
juce::String arpSays(const juce::String& effect);   // one of ARP's effects, in a sentence
// a drop's build drawn: what rolls, thicker and thicker, the silence before it, the drop
void buildPicture(juce::Graphics&, juce::Rectangle<float>, const DropBank::Look&);
} // namespace win
