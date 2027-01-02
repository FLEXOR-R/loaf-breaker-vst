// The one window's controls (28 Dec 2026): every gesture written once, the same everywhere (S/w47/w/brief.md 1): click, right click, drag, SHIFT, double click, a number typed,
// the wheel that never changes a value, TAB and the arrows. Each paints only when what it shows moved.
#pragma once
#include "Ask.h"
#include "Carry.h"
#include "Help.h"
#include "Menu.h"

namespace win
{
// ---- what a control turns: a setting of the core, or anything else that has values ----
struct Value
{
    virtual ~Value() = default;
    virtual juce::String name() = 0;
    virtual juce::String text() = 0;                 // its value as it is said
    virtual float at() = 0;                          // its gauge, 0..1; -1: none
    virtual const juce::StringArray* list() { return nullptr; }   // every value it takes (null: not there yet; asked for)
    virtual int index() { return -1; }
    virtual void whenListed(std::function<void()> f) { f(); }
    virtual bool wraps() { return false; }
    virtual int state() { return 0; }                // 0 heard; 1 it turns and isn't heard now; 2 it can't turn; 3 there is no such thing
    virtual juce::String why() { return {}; }        // .. why
    virtual juce::String sentence() { return {}; }
    virtual juce::String start() { return {}; }      // as it came ("": nothing to go back to)
    virtual void begin() {}                          // a hand on it: one step of UNDO until end()
    virtual void end() {}
    virtual void set(int) = 0;                       // to a value of its list
    virtual void put(float) = 0;                     // to a place of its gauge
    virtual void step(int n) = 0;
    virtual int nearest(const juce::String& typed);  // the place in its list of what was typed; -1: it isn't one
    virtual bool toStart() { return false; }
    virtual bool concerns(const XModel::Moved&) { return true; }
    virtual const XModel::Ad* address() const { return nullptr; }
};
using ValueRef = std::shared_ptr<Value>;
ValueRef knob(Ctx&, XModel::Ad, int k);              // a setting of the core
juce::String says(const XModel::Ad&, int k, const juce::String& name);   // the same without the effects' own ("": it has none)
juce::String settingSays(const XModel::Ad&, int k, const juce::String& name, const juce::String& effect);   // what a setting does, in a sentence (its name now; the effect in its slot): Says.cpp
struct Own : Value                                   // anything else: its values, where it is, what a hand does
{
    juce::String called, says;
    juce::StringArray values;
    std::function<int()> get;
    std::function<void(int)> to;
    std::function<void(bool)> hand;                  // (begin, end)
    std::function<int()> st;                         // state(), 0 without
    std::function<juce::String()> whyNot;
    int from = -1;                                   // its start
    bool round = false;
    juce::String name() override { return called; }
    juce::String text() override { return values[get()]; }
    float at() override { const int n = values.size(); return n > 1 ? (float) get() / (float) (n - 1) : -1.0f; }
    const juce::StringArray* list() override { return &values; }
    int index() override { return get(); }
    bool wraps() override { return round; }
    int state() override { return st ? st() : 0; }
    juce::String why() override { return whyNot ? whyNot() : juce::String(); }
    juce::String sentence() override { return says; }
    juce::String start() override { return values[from]; }
    void begin() override { if (hand) hand(true); }
    void end() override { if (hand) hand(false); }
    void set(int i) override { i = juce::jlimit(0, juce::jmax(0, values.size() - 1), i); if (i != get()) to(i); }
    void put(float f) override { set(juce::roundToInt(f * (float) (values.size() - 1))); }
    void step(int n) override { const int c = values.size(); if (c > 0) set(round ? ((get() + n) % c + c) % c : get() + n); }
    bool toStart() override { if (from < 0) return false; set(from); return true; }
};
std::shared_ptr<Own> own(const juce::String& name, const juce::StringArray& values, std::function<int()> get, std::function<void(int)> to, int from = -1);
juce::StringArray numbers(double lo, double hi, double step, const juce::String& unit = {}, bool sign = false);   // "-12 DB" .. "+12 DB"

// ---- whatever the mouse and the keyboard touch ----
class Touch : public juce::Component
{
public:
    explicit Touch(Ctx&);
    ~Touch() override;
    Ctx& c;
    Help help;                                       // what the foot says of it
    std::function<MenuAsk()> acts;                   // the right click: its few acts (left out: nothing)
    std::function<Cargo()> cargo;                    // it can be carried
    std::function<void()> onClick, onTwice;          // left click (at the button's release, if it didn't move); double click
    virtual Help helpNow() { return help; }
    void tell();                                     // its help said again, if it is the one shown
    bool isOver() const { return over; }
    bool isHeld() const { return down; }
    void pressed();                                  // as a click does (ENTER, a reader of the screen)
    void mouseEnter(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    bool keyPressed(const juce::KeyPress&) override;
    void focusGained(FocusChangeType) override;
    void focusLost(FocusChangeType) override;
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;
protected:
    virtual void click(const juce::MouseEvent&) { if (onClick) onClick(); }
    virtual void twice(const juce::MouseEvent&) { if (onTwice) onTwice(); }
    virtual void right(const juce::MouseEvent&);     // (at the button's press)
    virtual void pull(const juce::MouseEvent&) {}    // each move of a left drag, from the first pixel, when it isn't carried
    virtual void letGo(const juce::MouseEvent&) {}   // its end
    virtual bool pulls() const { return false; }     // (a drag is not a click)
    virtual juce::AccessibilityRole role() const { return juce::AccessibilityRole::button; }
    virtual juce::String said() { return help.name; }
    bool ringed() const { return hasKeyboardFocus(false) && keyboard; }   // (only when TAB brought it: a click never takes the keyboard)
    bool over = false, down = false, moved = false, rightDown = false, keyboard = false;
private:
    JUCE_DECLARE_NON_COPYABLE(Touch)
};

// ---- a thing that is turned: the gestures of every dial, line, level, choice and handle ----
class Control : public Touch
{
public:
    Control(Ctx&, ValueRef, Role = Role::ink);
    ~Control() override;
    ValueRef v;
    Role colour;
    juce::StringArray names;                         // what it is called here, the longest first, a shorter one when the room is short (none: its own name)
    juce::String part;                               // of what it is: "TAIL" ("TAIL, END" at the foot)
    enum Side : uint8_t { Auto, One, Two } side = Auto;   // two-sided: its start is in the middle (Auto: its values have a sign)
    void turns(ValueRef);                            // another setting in its place
    bool refresh();                                  // read again; painted if what it shows moved
    virtual void refreshed() {}                      // (it did)
    void typing();                                   // its number written by hand
    bool isTyping() const { return field != nullptr; }
    bool pulling() const { return held; }            // a hand has it now (a picture doesn't change its ruler under it)
    void listed(bool withValues = true);             // the right click's list: COPY, PASTE, AS IT CAME and all its values
    Help helpNow() override;
    bool keyPressed(const juce::KeyPress&) override;
    void resized() override;
    void lookAndFeelChanged() override;
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;
    static MenuAsk values(Control&, ValueRef);       // that list
    static bool hidesMouse;                          // the arrow hidden while a value is pulled, back where it was after (false: tests)
protected:
    struct Shown { juce::String name, text; float at = -1.0f; int state = 0; bool two = false; bool operator==(const Shown&) const = default; } now;
    virtual Shown read();
    virtual juce::Rectangle<int> written() const { return getLocalBounds(); }   // where its value is written: a click there types it
    virtual float reach(int n) const { return n > 1 ? juce::jmin(18.0f * (float) (n - 1), 200.0f) : 200.0f; }   // pixels from end to end for n values (0: not known): four are four clear places
    virtual bool hides() const { return true; }      // the arrow goes away while it is pulled (not where the hand is on the thing itself)
    bool pulls() const override { return true; }
    virtual bool opens() const { return false; }     // a click opens its list instead
    bool off() const;                                // its value is OFF, or it isn't heard: dim
    juce::String called(float width, float size, int weight) const;
    void click(const juce::MouseEvent&) override;
    void twice(const juce::MouseEvent&) override;
    void right(const juce::MouseEvent&) override;
    void pull(const juce::MouseEvent&) override;
    void letGo(const juce::MouseEvent&) override;
    juce::AccessibilityRole role() const override { return juce::AccessibilityRole::slider; }
    juce::String said() override;
    void grab();
    void drop();
    void to(ValueRef&, int i);                       // one act: that value of its list
private:
    struct Field;
    void typed(const juce::String&, int then);       // then: 0 done, 1 to the next one, -1 the one before
    std::unique_ptr<Field> field;
    bool held = false, hid = false;
    juce::Point<float> last, screen;                 // the hand's last place; where it went down
    float place = 0.0f;                              // where the hand is between its values, 0..1
    int count = 0;                                   // the values it went by (0: its gauge)
    juce::String from;                               // what it said when the hand took it
    float went = 0.0f;                               // how far the hand went since, in pixels
};

class Dial : public Control              // 40, 56, 72 (or any): an arc in its colour, its value beside, under or inside
{
public:
    enum Where : uint8_t { Beside, Under, Inside };
    Dial(Ctx&, ValueRef, Role = Role::ink, Where = Beside, bool named = false);   // named: its name over its value (Beside), over the dial (Under, Inside)
    Where where;
    bool named;
    int size = 0;                        // its diameter (0: what the bounds give)
    juce::Rectangle<int> round() const;  // the dial itself
    void paint(juce::Graphics&) override;
protected:
    juce::Rectangle<int> written() const override;
};
class Line : public Control              // a name, a value, a thin line under them: 20 to 26 high
{
public:
    Line(Ctx&, ValueRef, Role = Role::ink);
    bool lit = false;                    // in hand
    void paint(juce::Graphics&) override;
protected:
    juce::Rectangle<int> written() const override;
};
class Pick : public Control              // a name, a value, a small arrow: a click opens the list under it
{
public:
    enum Kind : uint8_t { Plain, Boxed };   // as a Line; in a frame (ATTACK FROM)
    Pick(Ctx&, ValueRef, Kind = Plain, Role = Role::ink);
    Kind kind;
    float size = 15.0f;                  // its value's letters
    bool lit = false;
    std::function<void(Pick&)> open;     // another list in place of its own (the shelf's)
    void paint(juce::Graphics&) override;
protected:
    bool opens() const override { return true; }
    void click(const juce::MouseEvent&) override;
    void right(const juce::MouseEvent&) override;
    juce::AccessibilityRole role() const override { return juce::AccessibilityRole::comboBox; }
};
class Choice : public Control            // all its answers in sight, the one it has lit; as many rows as its width asks
{
public:
    Choice(Ctx&, ValueRef, const juce::String& label = {});
    juce::String label;                  // at the left ("BASE")
    int labelWidth = 44, row = 22, most = 3;   // a row's height; the most rows: beyond, ALL opens the whole list
    float size = 13.0f;
    bool even = true;                    // the row filled, the room shared between the words (false: each as wide as its word)
    juce::StringArray words;             // other words for its values, in their order (none: its own)
    int wantedHeight(int width);
    juce::Rectangle<int> cell(int i) const;   // (tests)
    void resized() override;
    void paint(juce::Graphics&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override;
protected:
    Shown read() override;
    void click(const juce::MouseEvent&) override;
    void twice(const juce::MouseEvent&) override {}
    void pull(const juce::MouseEvent&) override {}
    bool pulls() const override { return false; }
    juce::AccessibilityRole role() const override { return juce::AccessibilityRole::comboBox; }
private:
    int layout(int width, bool keep);    // the rows used
    int hit(juce::Point<int>) const;
    juce::StringArray all;
    std::vector<juce::Rectangle<int>> cells;
    std::vector<int> ids;                // which value each is; -1: ALL, when there is no room for each
    int under = -1;
};
class Switch : public Control            // a small square before its name: filled when on. One click
{
public:
    Switch(Ctx&, ValueRef, float size = 14.0f);
    float size;
    bool on();
    void paint(juce::Graphics&) override;
protected:
    void click(const juce::MouseEvent&) override;
    void twice(const juce::MouseEvent&) override {}
    void pull(const juce::MouseEvent&) override {}
    bool pulls() const override { return false; }
    juce::AccessibilityRole role() const override { return juce::AccessibilityRole::toggleButton; }
};
class Level : public Control             // a level, a bar one grabs anywhere: its name on it, its value after it, what is heard along its top
{
public:
    Level(Ctx&, ValueRef, Role, bool upright = false);
    bool upright;                        // a fader
    int valueWidth = 38;                 // (0: the bar alone)
    Role onFill = Role::N;               // the lane it is on is filled with this (N: it isn't)
    void heard(float peak);              // 0..1, as the meters say: only that thin line is painted
    void paint(juce::Graphics&) override;
    void resized() override;
protected:
    float reach(int) const override;     // (its own length: its edge goes with the hand)
    bool hides() const override { return false; }
    juce::Rectangle<int> written() const override;
    juce::Rectangle<int> track() const;
private:
    Overlay peak;
    float hv = 0.0f;
};
class Handle : public Control            // what is pulled on a picture: `v` sideways, `up` up and down, either one or both
{
public:
    enum Shape : uint8_t { Ring, Diamond, Bar };
    Handle(Ctx&, ValueRef sideways, ValueRef up, Role, Shape = Ring);
    ~Handle() override;
    ValueRef up;
    Shape shape;
    std::function<float(juce::Point<float>)> toX, toY;       // from a place of the picture (its parent's coordinates) to the setting's gauge, 0..1 (left out: 200 px from end to end)
    std::function<juce::Point<float>()> where;               // where it stands, in its parent
    juce::String words;                                      // a box beside it while pulled ("END 180 MS"; "" its value)
    bool before = false;                                     // that box at its left (what stands at its right is not to be covered)
    int stem = -1, foot = -1;                                // a thin line up to this y of its parent, and one down to that (-1: none)
    std::function<void(juce::Point<float>)> onPull;          // where the hand is, at once: the picture's own drawing follows it
    struct Spot { float em = 0.0f; juce::String tag; juce::Rectangle<float> at; } spot;   // (2 Jan 2027, the clear window) a large dot, its name beside it: its letters (0: as ever), the name, its place from the dot's middle
    void place();                                            // put where `where` says (after the values moved, or the size)
    bool hitTest(int x, int y) override;
    void refreshed() override { place(); }
    bool keyPressed(const juce::KeyPress&) override;
    void paint(juce::Graphics&) override;
    Help helpNow() override;
protected:
    Shown read() override;
    void click(const juce::MouseEvent&) override {}
    void twice(const juce::MouseEvent&) override;
    void pull(const juce::MouseEvent&) override;
    void letGo(const juce::MouseEvent&) override;
    void right(const juce::MouseEvent&) override;
    bool hides() const override { return false; }
private:
    juce::Point<float> middle() const;
    juce::Rectangle<float> said_() const;
    bool side = false;                                       // it has a sideways
    juce::Point<float> hand, lastAt;                         // where it would be without catching on a value, the mouse's last place
    bool pulled = false;
    juce::Component::SafePointer<juce::Component> above;      // what stood over it before the pull: while it is pulled nothing covers its words
};

// ---- things that act ----
class Button : public Touch              // words, a sign, or both. One act
{
public:
    Button(Ctx&, const juce::String& words, std::function<void()> act = {});
    Button(Ctx&, Icon, const juce::String& words = {}, std::function<void()> act = {});
    juce::StringArray words;             // the longest first
    bool signed_ = false;                // it has a sign
    Icon sign = Icon::play;
    Role signColour = Role::N;           // (N: as its words)
    Face face;                           // main: the one white thing; its field and edge
    float size = 14.0f;
    std::function<void(bool)> onHold;    // it acts while it is held instead
    void set(const juce::String& w) { if (words.size() != 1 || words[0] != w) { words = w; repaint(); } }
    void on(bool b) { if (face.on != b) { face.on = b; repaint(); } }
    void nothing(const juce::String& why);   // there is nothing to do, and why ("": there is)
    int wantedWidth() const;
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    Help helpNow() override;
protected:
    void click(const juce::MouseEvent&) override;
    void letGo(const juce::MouseEvent&) override;
    juce::String said() override;
private:
    juce::String none;
};
class Tabs : public Touch                // names side by side, a line under the one shown
{
public:
    Tabs(Ctx&, const juce::StringArray&, std::function<void(int)>);
    juce::StringArray names;
    float size = 14.0f;
    int at = 0;
    void show(int i) { if (at != i) { at = i; repaint(); } }
    juce::Rectangle<int> cell(int i) const;
    void paint(juce::Graphics&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override;
    bool keyPressed(const juce::KeyPress&) override;
protected:
    void click(const juce::MouseEvent&) override;
    juce::AccessibilityRole role() const override { return juce::AccessibilityRole::group; }
    juce::String said() override { return help.name.isNotEmpty() ? help.name : names.joinIntoString(", "); }
private:
    std::function<void(int)> pick;
    int under = -1;
};
class Stepper : public Touch             // - name +, or < name >: a step a click, more while held
{
public:
    enum Signs : uint8_t { PlusMinus, Arrows };
    Stepper(Ctx&, const juce::String& name, std::function<void(int)> by, Signs = PlusMinus);
    ~Stepper() override;
    juce::String name;                   // between the two buttons; `before`: at their left ("HITS")
    bool before = true;
    void paint(juce::Graphics&) override;
    int wantedWidth() const;
    juce::Rectangle<int> side(bool plus) const;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override;
    bool keyPressed(const juce::KeyPress&) override;
protected:
    void letGo(const juce::MouseEvent&) override;
private:
    struct Again;
    std::function<void(int)> by;
    Signs signs;
    int under = 0;
    std::unique_ptr<Again> again;
};
class Name : public Touch                // a title; a double click renames it
{
public:
    Name(Ctx&, float size, int weight = Bold, Role = Role::ink);
    float size;
    int weight, most = 24;               // the letters it can have
    Role colour;
    std::function<void(juce::String)> onRename;   // (left out: it can't be)
    void set(const juce::String&);
    juce::String text() const { return t; }
    void rename();
    void paint(juce::Graphics&) override;
    void resized() override;
    juce::TextEditor* editor() const { return field.get(); }
protected:
    void twice(const juce::MouseEvent&) override { rename(); }
    juce::String said() override { return help.name.isNotEmpty() ? help.name : t; }
private:
    juce::String t;
    std::unique_ptr<juce::TextEditor> field;
};
class Search : public juce::Component    // a field, its glass, a cross to empty it
{
public:
    Search(Ctx&, const juce::String& hint, std::function<void(juce::String)> changed);
    ~Search() override;
    juce::String text() const;
    void clear();
    void take();                         // the keyboard in it (CTRL F)
    void letters(float);                 // (2 Jan 2027, the clear window) as large as this (0: as ever)
    std::function<void()> onEnter, onDown;   // ENTER; the down arrow: into what was found
    void paint(juce::Graphics&) override;
    void resized() override;
    void lookAndFeelChanged() override;
    void mouseUp(const juce::MouseEvent&) override;
private:
    struct Field;
    Ctx& c;
    juce::String hint;
    std::function<void(juce::String)> changed;
    std::unique_ptr<Field> field;
    float em = 0.0f;
};
void dress(juce::TextEditor&, float size, int weight = Bold);   // the skin's letters and colours on a text field

// ---- the controls of a part: one View for all, each told only of its own setting ----
class Board : private juce::ComponentMovementWatcher
{
public:
    Board(Ctx&, juce::Component& owner, uint32_t pieces = 0);   // pieces: the others the part shows (XModel's Pc*)
    ~Board() override;
    template <class T, class... A> T& add(A&&... a)  // made, put in the part, kept here
    {
        auto p = std::make_unique<T>(c, std::forward<A>(a)...);
        T& t = *p;
        owner.addAndMakeVisible(t);
        if (auto* q = dynamic_cast<Control*>(&t)) controls.push_back(q);
        all.push_back(std::move(p));
        fresh();
        return t;
    }
    void clear();
    void watch(XModel::Ad);                          // an address of its own beside its controls'
    std::function<void(const XModel::Moved&)> told;  // after its controls
    void fresh();                                    // what it shows changed (a control added, turned to another setting, hidden)
    const std::vector<std::unique_ptr<juce::Component>>& parts() const { return all; }
    XModel::View view;
private:
    void componentMovedOrResized(bool, bool) override {}
    void componentPeerChanged() override { fresh(); }
    void componentVisibilityChanged() override { fresh(); }
    using juce::ComponentMovementWatcher::componentVisibilityChanged;
    using juce::ComponentMovementWatcher::componentMovedOrResized;
    void show();
    Ctx& c;
    juce::Component& owner;
    uint32_t pieces;
    std::vector<std::unique_ptr<juce::Component>> all;
    std::vector<Control*> controls;
    std::vector<XModel::Ad> extra;
    bool showing = false;
    std::shared_ptr<bool> alive = std::make_shared<bool>(true);
    bool asked = false;
};
} // namespace win
