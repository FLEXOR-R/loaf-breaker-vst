// The pieces of the FM-1's page (28 Dec 2026), for its own files alone: Fm1Panel.cpp (the page, what differs), Fm1Its.cpp (all it has), Fm1Stage.cpp (the three steps, the copies),
// Fm1Mine.cpp (the machine). Fm1Panel.h says what it is.
#pragma once
#include "Fm1Panel.h"
#include "../Library.h"
#include "Menu.h"

namespace win
{
using Desk = Fm1Desk;
juce::String longName(int kind, int i);  // "KICK 5", "P3", "DRUMS": as the page says it
juce::String shortName(int kind, int i); // a piece's in one word, "SETTINGS"
juce::String sentences(juce::String, float w, float size, int weight, int most);              // as many whole sentences as go in so many lines (one at least)
void fm1Drawn(juce::Graphics&, juce::Point<float> corner, float k, int sel, bool asks);   // the machine, 1000 x 640 times k; sel: its SEL lit (1), asked for now (2); asks: the question on its screen
void patDrawn(juce::Graphics&, juce::Rectangle<float>, const uint8_t* pic, bool lit);     // a pattern's first four bars: its kicks, its snares
struct Bar                               // what is under the last row in sight: a thin mark at the right
{
    static void draw(juce::Graphics&, juce::Rectangle<int> r, float y, int tall);
};

// ---- what differs, a line each ----
class Fm1Panel::Row : public Touch, public Target
{
public:
    Row(Ctx&, Fm1Panel&);
    void put(const Line* l);             // (null: none)
    void looks();                        // its buttons, its colours
    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    Help helpNow() override;
    bool takes(const Cargo&, juce::Point<int>) override;
    juce::String would(const Cargo&, juce::Point<int>) override;
    void aimed(const Cargo*, juce::Point<int>) override;
    void given(const Cargo&, juce::Point<int>) override;
    juce::Rectangle<int> sideAt(bool there) const { return { there ? c1 : c0, 0, half - 4, getHeight() }; }
    const Desk::Row* row() const;        // (null: one put at another number)
    const Desk::Change* change() const;
    Button *send, *get, *leave;
    bool right = false;                  // where the mouse went down: its FM-1 side
protected:
    void click(const juce::MouseEvent&) override;
    juce::String said() override;
private:
    Cargo carried();
    MenuAsk menu();
    int kind() const;
    Fm1Panel& p;
    Line line;
    bool is = false;
    int aim = 0, c0 = 78, c1 = 200, half = 100;
    std::unique_ptr<Board> board;
    std::unique_ptr<Thumb> here, there;
    juce::String words;                  // their difference, once asked
    uint32_t wordsOf = 0;
    uint64_t shownOf = ~0ull;            // what its two pictures are of
    uint8_t pics[2][40] {};
};
class Fm1Panel::Table : public juce::Component
{
public:
    Table(Ctx&, Fm1Panel&);
    void tell();
    void resized() override;
    void paint(juce::Graphics&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    Row* rowOf(int kind, int i) const;
    void to(int n);                      // that line in sight
    int total() const { return (int) p.shown.size(); }
    std::vector<std::unique_ptr<Row>> rows;
    Button* all;                         // WHAT TO DO: for all of them at once
    juce::String foot() const;
private:
    void lay();
    Ctx& c;
    Fm1Panel& p;
    juce::Component clip;
    Board board;
    int rh = 30, y = 0;
};

// ---- all it has: its twenty kicks, its patterns, what goes ----
class Fm1Panel::Tile : public Touch, public Target
{
public:
    Tile(Ctx&, Fm1Panel&, int kind, int i);
    void looks();
    void paint(juce::Graphics&) override;
    void resized() override;
    Help helpNow() override;
    bool takes(const Cargo&, juce::Point<int>) override;
    juce::String would(const Cargo&, juce::Point<int>) override;
    void aimed(const Cargo* k, juce::Point<int>) override { if (aim != (k != nullptr)) { aim = k != nullptr; repaint(); } }
    void given(const Cargo&, juce::Point<int>) override;
    int kind, i;
    uint8_t pic[40] {};
    bool written = false;
private:
    Fm1Panel& p;
    std::unique_ptr<Thumb> wave;
    juce::String name;
    int state = 0;                       // 1 changed here, 2 there, 4 not the same (whose, nobody knows), 8 to be sent, 16 to be got
    uint32_t seen = 0;
    bool aim = false;
};
class Fm1Panel::Its : public juce::Component
{
public:
    Its(Ctx&, Fm1Panel&);
    void tell();
    void show(int tab);                  // 0 ITS KICKS, 1 ITS PATTERNS, 2 WHAT GOES
    int tab() const { return tabs->at; }
    void resized() override;
    void paint(juce::Graphics&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    Tile* tile(int kind, int i) const { auto& v = kind == 0 ? kicks : pats; return i < (int) v.size() ? v[(size_t) i].get() : nullptr; }
private:
    struct Say { juce::String s; Role c; bool title; };
    std::vector<Say> list(int width) const;
    Ctx& c;
    Fm1Panel& p;
    Board board;
    Tabs* tabs;
    juce::Component clip;                // the tiles', under the tabs
    std::vector<std::unique_ptr<Tile>> kicks, pats;
    std::vector<Say> goes;
    uint32_t patsOf = 0;
    int y = 0, tall = 0;                 // scrolled by; what there is to scroll
};

// ---- the three steps, before and while it goes; how it ended ----
class Fm1Panel::Stage : public juce::Component
{
public:
    Stage(Ctx&, Fm1Panel&);
    void tell();
    void resized() override;
    void paint(juce::Graphics&) override;
    Button *box, *does, *no, *all, *allIn;   // what doesn't go as it is; the state's own; CANCEL, NOT THIS; SEND ALL, GET ALL
    juce::String title() const { return s.t[0]; }
    juce::String sentence() const { return s.say[0].joinIntoString(" "); }
private:
    struct Shown                         // all that is drawn: painted again when it isn't the same
    {
        juce::String t[3];               // the titles
        juce::StringArray say[3];        // under them
        int on = -1;                     // the step it is at (-1: none yet)
        Tone tone = Tone::Said;
        int percent = -1, sel = 1, done = 0;   // done: the steps over
        bool asks = false, plain = false;      // plain: no steps, only what is to be known
        juce::String big;                // the seconds left
        bool operator==(const Shown&) const = default;
    } s;
    Shown make();
    int xOf(int i) const;
    juce::Rectangle<int> machineAt(float& k) const;
    Ctx& c;
    Fm1Panel& p;
    Board board;
    Still still;
    double since = 0.0;
};
class Fm1Panel::Copies : public juce::Component
{
public:
    Copies(Ctx&, Fm1Panel&);
    void tell();
    void resized() override;
    void paint(juce::Graphics&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    juce::Array<juce::File> files;
    std::vector<std::unique_ptr<Button>> back;
private:
    int rowsSeen() const { return juce::jmax(1, (getHeight() - 34) / 27); }
    MenuAsk menu(int i);
    Ctx& c;
    Fm1Panel& p;
    int first = 0;
    bool now = false;                    // the newest is what the FM-1 has now: nothing to put back
    const void* nowOf = nullptr;         // .. of that reading
};

// ---- the machine: played with, looked at, its settings, all of it ----
class Fm1Panel::Mine : public juce::Component
{
public:
    Mine(Ctx&, Fm1Panel&);
    ~Mine() override;
    void tell();
    void resized() override;
    void paint(juce::Graphics&) override;
    juce::Component* named(const juce::String&) const;
    void screen(int where);              // 0 none, 1 here, 2 a window of its own
    int screenAt() const { return win != nullptr ? 2 : scr != nullptr ? 1 : 0; }
    int shownScreens() const;            // pictures of it taken (tests)
    void settings(int tab);              // 0 SYNC, 1 SETUP, 2 SCREEN, 3 RESET
private:
    class Screen;
    class Apart;
    void reset(int i);
    void lay();                          // the settings that are, one under the other
    void words(juce::Graphics&, const juce::String&, juce::Rectangle<int>, Role);
    Ctx& c;
    Fm1Panel& p;
    Board board;
    std::unique_ptr<Board> lines;        // SYNC's, SETUP's or SCREEN's
    std::vector<Control*> set;
    Button *ctl, *live, *keep, *back, *mend, *here, *apart, *getAll, *sendAll, *open, *save, *folder, *resets[6];
    Tabs* sets;
    std::unique_ptr<Screen> scr;
    std::unique_ptr<Apart> win;
    Still still;
    juce::String ctlSays, liveSays, liveWord;
    juce::Rectangle<int> col_[4], liveText, ctlText;
    float drawn = 0.1f;                  // the machine's scale
    int liveY = 0;
};
} // namespace win
