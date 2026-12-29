// The one window's sheet (28 Dec 2026): every setting of what is in hand, in its place; the two rows of choices over it; the line over its picture. Three parts,
// stacked by the window (Main): SheetHead, [the picture], ChoiceRows, SheetView. What they show is `Hand` (Look.h): the window gives it with show(), and hears of
// a group opened by Ctx.go.group().
//
// The sheets are tables (Sheets.cpp, table()): columns of settings, each by its address. As many lines a column as the height has (Fold); what is folded is one click
// away, under the column's name, which says how many were changed in there from how it came ("+2").
#pragma once
#include "Controls.h"

namespace win
{
// ---- the tables ----
struct Set                               // one setting, where a sheet shows it
{
    enum Kind : uint8_t { None, Dial, Line, Pick, Button, Door } kind = None;   // (Door: a line that says how a group of them stands, and opens it)
    XModel::Ad a {};
    int k = 0;                           // 0..3; 4: the slot's effect; 5: the slot on or off; 7: the plugin's own volume
    const char* n = nullptr;             // its short name here ("KEEP SUB|KEEP": the longest first); null: its own
};
struct Column
{
    const char* title = "";
    Role role = Role::ink;
    float w = 1.0f;                      // its share of the width
    const char* group = "";              // what its title opens ("DRIVE"; "": itself, whole)
    Set head {};                         // its dial, or its list
    std::vector<Set> lines {};           // in the order of folding: the last ones fold first
    const char* pic = "";                // a picture in the dial's place (SheetView::pictures's key)
    int fn = -1;                         // its square: a black key's function (BKF_*) switches it
    XModel::Ad slot {};                  // an effect's slot (kind 0: it isn't one): its name, its square, what is dropped on it
};
using Table = std::vector<Column>;
// of what is in hand; group "": the sheet itself; "DRIVE": the second table; "EQ/PRE EQ": a third. Null: there is none
const Table* table(Hand::Kind, int n, const juce::String& group = {});
std::vector<juce::String> groups(Hand::Kind, int n);     // those that have a table of their own
std::vector<Set> rowSets(Hand::Kind, int n);             // what ChoiceRows and SheetHead turn
struct Left { XModel::Ad a; int k; const char* why; };   // a knob of the core that is on none of these (k -1: the four), and why
const std::vector<Left>& leftOut();
std::vector<Set> extras(XModel&, Hand::Kind, int n);     // those the core has and no table names (another edition's): the sheet gives them a column, MORE
ValueRef valueOf(Ctx&, const Set&);
ValueRef effectOf(Ctx&, XModel::Ad slot);                // the effect in a slot, from its list; EMPTY one of them
ValueRef slotOn(Ctx&, XModel::Ad slot);                  // .. on or off

// settings written down, and put somewhere: COPY and PASTE of a mix, an effect taken to another slot. One step of UNDO
struct Written { struct One { XModel::Ad a; int k; juce::String v; float at = -1.0f; }; std::vector<One> all; };
Written write(XModel&, const std::vector<Set>&);
Written writeSlot(XModel&, XModel::Ad slot);
void put(Ctx&, Written, const juce::String& step);       // (the effects first, then their settings as their lists come; goes on by itself)

// ---- how much of a sheet its height shows ----
struct Fold
{
    int title = 20, dial = 42, line = 20, lines = 4;
    int height() const { return title + dial + 4 + lines * line + 4; }
    static Fold of(int height);          // the drawings': 84 high one line, 150 four, 230 and over six in larger steps
    static Fold drawn(int windowHeight, bool small, bool eqBeside);   // what the drawings give a window that high (small: its width is under 1160)
};

class SheetView : public juce::Component
{
public:
    explicit SheetView(Ctx&);
    ~SheetView() override;
    void show(const Hand&);
    const Hand& shown() const { return h; }
    bool eqBeside = false;               // (1500 wide and more: the three EQs stand beside the wave; their column shows the effects)
    bool madeBeside = false;             // (what the columns in sight were made with)
    // curves': "EQ" "EQ PRE" "EQ MID" "EQ KICK" "WAVE" "HARM" "FX" (its slot the address) "BRK MIX" "SPLIT" "FILL" "ROOM", from 34 x 34 to 160 x 56; null: a plain hole.
    // "BREAK STEPS": what the grid would show of the slice in hand, a column of its own, 280 x 120: only there when it is given
    std::function<std::unique_ptr<juce::Component>(const juce::String& key, XModel::Ad)> pictures;
    static int wantedHeight(int windowHeight, bool small, bool eqBeside) { return Fold::drawn(windowHeight, small, eqBeside).height(); }
    static int leastWidth() { return 740; }
    bool keyPressed(const juce::KeyPress&) override;   // (ESC: the group shut)
    bool shut();                         // the group open, one step back; false: none was
    void resized() override;
    void paint(juce::Graphics&) override;
    void mouseEnter(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override;
    // (tests) the control that shows a setting now, or null; the title of a column
    Control* find(XModel::Ad, int k) const;
    juce::Component* title(const juce::String&) const;
    int changed(const juce::String& title) const;       // its "+n"
private:
    struct Title;
    struct Square;
    struct Tile;
    struct Door;
    struct Col;
    void make();
    void lay();
    bool shows(const Set&, bool slot) const;
    void count();
    void why();
    int extrasNow();
    void release();
    Ctx& c;
    Hand h;
    juce::String made;                   // what the columns are of
    Table cols;
    std::vector<std::unique_ptr<Col>> columns;
    std::vector<std::unique_ptr<Title>> band;   // a group open: the sheet's own names over it
    std::vector<Set> more;
    bool looked[4] {};                   // (the core's own list of parts looked at)
    Fold fold;
    int pressed = -1;                    // a black key's function held down for a square
    bool stages = false;                 // a group's table: the name beside the dial
    Board board;                         // (last: gone first)
    JUCE_DECLARE_NON_COPYABLE(SheetView)
};

// ---- BRK SEQ ----
int seqPlaces(Ctx&, juce::StringArray& names);           // what it goes through, by place: 0 THE BREAK, the ready ones, those of four bars, BP1 to BP16, their chains B1 to B8 (0: not known yet)
void seqTo(Ctx&, int place);             // .. to that one: at the bar's end while it plays
MenuAsk seqMenu(Ctx&);                   // all of them

// The two rows over the sheet: what a sound starts from (BASE and DIRT, SOUND and DIRT), what a break is played by
class ChoiceRows : public juce::Component
{
public:
    explicit ChoiceRows(Ctx&);
    void show(const Hand&);
    static int wantedHeight(int windowHeight, bool small) { return small ? 42 : windowHeight >= 900 ? 50 : 46; }
    static int leastWidth() { return 740; }
    void resized() override;
    void paint(juce::Graphics&) override;
    Control* find(XModel::Ad, int k) const;   // (tests)
    juce::Component* part(const juce::String& name) const;   // (tests: "dice", "back", "all", "brk seq")
private:
    struct Tilt;
    struct Strip;
    void make();
    void strip();                        // the names BRK SEQ's row has room for
    Control& put(const Set&, const juce::String& label, int labelWidth);
    Ctx& c;
    Hand h;
    int row = 22;
    std::vector<std::pair<Set, Control*>> sets;
    std::vector<int> places;             // (BRK SEQ's row: which each is)
    Choice* seq = nullptr;
    std::shared_ptr<Own> seqValue;
    Button *back = nullptr, *dice = nullptr, *all = nullptr;
    Control* tilt = nullptr;
    juce::Component* title = nullptr;    // BRK SEQ's: it opens its steps
    Board board;
    JUCE_DECLARE_NON_COPYABLE(ChoiceRows)
};

// The line over the picture: what is in hand, by name; what was changed last; heard alone; as it was before; copied, pasted, kept
class SheetHead : public juce::Component
{
public:
    explicit SheetHead(Ctx&);
    ~SheetHead() override;
    void show(const Hand&);
    static int wantedHeight(int windowHeight) { return windowHeight >= 900 ? 34 : 28; }
    static int leastWidth() { return 740; }
    void resized() override;
    void paint(juce::Graphics&) override;
    juce::String title_() const { return title; }         // the name in sight
    juce::String last() const { return said; }           // "END WAS OFF, NOW AIR 10%"
    bool isBefore() const { return heardBefore; }
    std::shared_ptr<const juce::MemoryBlock> keptSound() const { return kept != nullptr ? std::shared_ptr<const juce::MemoryBlock>(kept, &kept->b) : nullptr; }   // as it was then (null: being read)
    std::function<void()> onBefore;      // another one kept, or it is heard, or let go (the picture's outline)
    void before(bool);                   // as it was when it was taken in hand (or last kept), or as it is: only heard, nothing moves
    juce::Component* part(const juce::String& name) const;   // (tests: "play", "before", "after", "copy", "paste", "keep", "from", "name")
private:
    struct Item { Set s; juce::String name; bool row; };
    struct Was { int kind = 0, sub = 0; juce::MemoryBlock b; float db = 0.0f; };
    void make();
    void changes(const XModel::Moved&);
    void look();                         // the name, the words
    void remember();                     // BEFORE is as it is now
    void newSound();                     // another one in hand: its values are no change of anybody's
    int memory() const;                  // the kick's, 0..19
    Button& add(const juce::String& name, const juce::String& words, const juce::String& sentence, std::function<void()>);
    Ctx& c;
    Hand h;
    bool heardBefore = false, small = false;
    int slot = -1;
    juce::String sound, said, saidOf, was, title;        // (sound: which one's values these are)
    bool byRow = false;                                  // (said of BASE or DIRT)
    double at = 0.0, quiet = 0.0;        // the last change; until when values that move are another sound's
    std::vector<Item> items;
    std::map<uint64_t, juce::String> known;
    std::shared_ptr<Was> kept;
    std::map<juce::String, juce::Component*> parts;
    std::unique_ptr<XModel::View> view;
    std::unique_ptr<Name> name;
    Board board;
    juce::ThreadPool pool { 1 };         // (a sound read and measured off the window's thread; last: its work ends before the rest goes)
    JUCE_DECLARE_NON_COPYABLE(SheetHead)
};

// BRK SEQ's own sheet: five rows of steps, what the row in hand is made of, what is the whole's
class SeqSheet : public juce::Component
{
public:
    explicit SeqSheet(Ctx&);
    ~SeqSheet() override;
    static int wantedHeight(int windowHeight, bool small) { return small ? 116 : windowHeight >= 900 ? 200 : 150; }   // (from 100 to 240)
    static int leastWidth() { return 740; }
    void resized() override;
    void paint(juce::Graphics&) override;
    int inHand() const { return row; }
    juce::Rectangle<int> step(int row, int i) const;     // (tests) where a step is
    Control* knobOf(int k) const { return k >= 0 && k < 8 ? knobs[k] : nullptr; }   // LENGTH HITS (EFFECT) - RATE, VARY GAPS PICK LINK
    juce::Component* rotate() const { return turn; }
private:
    struct Rows;
    struct Dials;
    void take(int row);
    Ctx& c;
    int row = 0;
    Control* knobs[8] {};
    Stepper* turn = nullptr;
    std::unique_ptr<Rows> rows;
    int top = 44, line = 20;
    juce::String was;                    // the ready one that was touched: which BP it becomes is said
    double wasAt = 0.0;
    Board board;
    JUCE_DECLARE_NON_COPYABLE(SeqSheet)
};
} // namespace win
