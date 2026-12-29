// LOAF BREAKER VST, the one window (28 Dec 2026, ONE VIEW, chosen by FLEXOR on pictures): its look. Colours by what they are for, letters laid out once, the
// boxes and signs everything is made of, a still picture kept, a thin thing that moves over it. Sizes are the drawings' own (their pixels at zoom 1).
// All of it on the message thread; every colour is read when painting, none is kept by a part.
#pragma once
#include "../Ui.h"
#include "../XModel.h"

namespace win
{
class HelpLine;

// ---- what is in hand, and what a part may ask of the window ----
struct Hand                              // one thing at a time: the picture, the two rows and the sheet are its
{
    enum Kind : uint8_t { None, Kick, Drum, Break, BrkSeq, Out, Keys, Drops, Pattern, Fm1, Library } kind = None;
    int n = 0;                           // KICK 0..19; DRUM 1 SNARE, 2 HAT, 3 CLAP; BRK SEQ -1 THE BREAK, 0..15 BP1..; KEYS a key 0..26; DROPS 0..7; PATTERN 0..63
    int sub = 0;                         // KEYS: 0 PRESSED ALONE, 1 WITH SEL, 2 WITH REC, 3 WITH BOTH
    juce::String group;                  // the group open in its sheet ("DRIVE"), "" none
    bool operator==(const Hand& o) const { return kind == o.kind && n == o.n && sub == o.sub && group == o.group; }
    bool operator!=(const Hand& o) const { return ! (*this == o); }
};
enum class Tone : uint8_t { Said, Good, Bad };   // a message: said, done, went wrong

// the window fills it (Main); as it is, it does nothing: what tests give
struct Actions
{
    virtual ~Actions() = default;
    virtual Hand hand() const { return {}; }
    virtual void take(const Hand&) {}                    // that in hand: the three places show it (a kick, a break: also taken by the core)
    virtual void group(const juce::String&) {}           // a group of the sheet opened ("DRIVE"), "" shut
    virtual void say(const juce::String&, Tone = Tone::Said) {}   // a line at the foot, for a few seconds
    virtual void ask(juce::Component& /*over what*/, const juce::String& /*title*/, const juce::String& /*sentence*/, const juce::StringArray& /*the answers, the harmless one last*/,
                     std::function<void(int)>) {}
    virtual void rename(juce::Component&, const juce::String& /*what it is called now*/, std::function<void(juce::String)>) {}
    virtual void files(const juce::StringArray&) {}      // files dropped, whatever they are
};
struct Ctx                               // all a part knows of the window
{
    LoafBreakerProcessor& proc;
    XModel& x;
    HelpLine& help;
    Actions& go;
};

// ---- colours ----
enum class Role : uint8_t {
    bg, panel, well, card, field, raised, held, heldLine, line, rail,   // the ground; a part; a hole (a picture's, a level's); a tile; a button; under the mouse or in hand; a state
                                                                       // that holds (AFTER, HEAVY) and its edge; an edge; the rule under a value
    ink, value, mid, dim, faint, accent, onAccent,   // texts: names, values, a button's or a small name, what is off, what can't be; the one filled thing (PLAY, SEND) and its letters
    kick, snare, hat, clap, perc, brk, fx,           // the sounds
    hit, punch, pitch, sub, dirt, tail, grit, tok,   // a kick's parts
    differ, good, bad, N
};
juce::Colour col(Role);
juce::Colour over(juce::Colour fill);            // letters on a colour: black or white, the one that reads
float contrast(juce::Colour a, juce::Colour b);  // 1 to 21
juce::Colour mix(juce::Colour a, juce::Colour b, float t);
juce::Colour onto(juce::Colour, juce::Colour ground, float least = 4.5f);                            // the same, taken towards the ink until its words read on that ground (a key, a cell in hand)
juce::Colour shade(juce::Colour, float);                                                                       // a mark on a filled lane: darker, lighter where the fill is nearly black (PAPER: its faders were not there)
juce::Colour wash(Role, float amount);           // a sound's colour laid thin on a hole: a level's fill (0.4), a lane's (0.48)
uint32_t skinStamp();                            // moves when a colour of the skin in use did
void skinChanged(juce::Component& root);         // the whole tree painted again, the fields' letters too

// ---- letters: Barlow Condensed, figures all of one width, so that a value doesn't dance ----
enum Weight : int { Medium = 500, Semi = 600, Bold = 700 };
juce::Font font(float size, int weight = Semi);  // size: the drawings' (their px: the letters' em; capitals are 0.7 of it)
float width(const juce::String&, float size, int weight = Semi);
// one line, laid out once and kept (by its letters, size and weight), never cut: say it shorter if it doesn't go in (`fit`)
void text(juce::Graphics&, const juce::String&, juce::Rectangle<float>, float size, int weight, juce::Colour, juce::Justification = juce::Justification::centredLeft);
inline void text(juce::Graphics& g, const juce::String& s, juce::Rectangle<float> r, float size, int weight, Role c, juce::Justification j = juce::Justification::centredLeft)
{
    text(g, s, r, size, weight, col(c), j);
}
struct Run { juce::String s; float size = 14.0f; int weight = Semi; Role c = Role::ink; float gap = 6.0f; };
float run(juce::Graphics&, juce::Rectangle<float>, std::initializer_list<Run>);   // one after the other from the left; where it ended
juce::String fit(const juce::StringArray& longestFirst, float width, float size, int weight = Semi);   // the first that goes in; else the last
juce::String cut(const juce::String& s, float width, float size, int weight = Semi);                     // a player's own name: whole letters, then ".."
juce::String apart(const juce::String& v);                                       // "2.0MS" as "2.0 MS", "100 HZ" as "100HZ": one way to write a value, the drawing's
juce::String shortValue(const juce::String& v, float width, float size, int weight = Bold);            // "1.28 S", "110HZ": without its spaces, then without its unit, when the room is short
juce::StringArray lines(const juce::String&, float width, float size, int weight = Medium, int most = 3);   // a sentence cut at its spaces

// ---- boxes ----
void panel(juce::Graphics&, juce::Rectangle<float>);                        // a part of the window: flat, corners of 4
void box(juce::Graphics&, juce::Rectangle<float>, Role fill, Role edge = Role::N, float corner = 3.0f, float thick = 1.0f, bool dashed = false);   // Role::N: none
void card(juce::Graphics&, juce::Rectangle<float>, bool inHand, bool under = false, bool wouldTake = false);   // a tile: in hand its white edge; a place aimed at, dashed
struct Face { bool on = false, main = false, over = false, down = false, dim = false, focus = false, dashed = false; Role fill = Role::field, edge = Role::line; };
juce::Colour face(juce::Graphics&, juce::Rectangle<float>, const Face&);    // a button's face; the colour of what is written on it
void ring(juce::Graphics&, juce::Rectangle<float>);                         // where the keyboard is
void rule(juce::Graphics&, float x, float y, float w, float h);             // a thin line between two parts
void diff(juce::Graphics&, juce::Point<float> middle, bool there = false);  // differs from the FM-1: changed here a dot, changed there a ring
enum class Icon : uint8_t { undo, redo, play, stop, record, dice, search, star, starOff, close, menu, folder, fm1, down, up, left, right, more, grip, tick, plus, minus, pencil, dot, circle };
void icon(juce::Graphics&, Icon, juce::Rectangle<float>, juce::Colour);
void mark(juce::Graphics&, juce::Rectangle<float>, juce::Colour);                                               // a sign that is a plain square: the checks see it, as an icon
juce::Rectangle<float> iconIn(Icon, juce::Rectangle<float>);                // its own size (the drawings'), in the middle of a box
void dial(juce::Graphics&, juce::Rectangle<float> square, float at, juce::Colour arc, bool twoSided, bool off = false);
void level(juce::Graphics&, juce::Rectangle<float> bar, float at, Role, const juce::String& name = {}, juce::Colour onFill = {});   // (onFill: the lane it is on is filled)
void railed(juce::Graphics&, juce::Rectangle<float>, float at, juce::Colour, bool twoSided);   // the thin line under a value
void hook(juce::Graphics&, juce::Point<float>, juce::Colour, bool pulled);  // a round handle on a picture
void bar(juce::Graphics&, float x, float middle, juce::Colour);             // the other: a grip of 12 x 36 on a line

// ---- what stands still ----
// Drawn once at the screen's real pixels, then only laid down; again when its size, the skin, the screen's scale or `content` (the caller's own number) changed.
class Still
{
public:
    void draw(juce::Graphics&, juce::Rectangle<int> where, uint64_t content, const std::function<void(juce::Graphics&)>& paint, bool opaque = false);   // (paint: 0, 0 its corner)
    void drop() { img = {}; }
    int made() const { return n; }
private:
    juce::Image img;
    juce::Rectangle<int> at;
    uint64_t of = 0;
    uint32_t skin = 0;
    float scale = 0.0f;
    int n = 0;
};
// ---- what moves over it ----
// A thin component: moved, its old and its new place are painted and nothing else. It never takes the mouse.
class Overlay : public juce::Component
{
public:
    explicit Overlay(std::function<void(juce::Graphics&, juce::Rectangle<float>)> f = {}) : draw(std::move(f)) { setInterceptsMouseClicks(false, false); }
    std::function<void(juce::Graphics&, juce::Rectangle<float>)> draw;
    void put(juce::Rectangle<int> r) { setBounds(r); setVisible(true); }
    void paint(juce::Graphics&) override;
};
class Playhead : public Overlay          // the white line and its arrow
{
public:
    Playhead();
    void at(float x, int top, int height);   // (its middle; top: where its arrow stands)
    void away() { setVisible(false); }
};

// ---- the window's root: under the zoom, over everything: menus, questions, what is carried are put in it ----
struct Root : juce::Component { Root() { setName("root"); } };
void atEnd(void (*)());                  // done when JUCE goes (what a file keeps for itself: a list left open)
Root* rootOf(juce::Component&);          // (a part alone in a test: the outermost Root there is, or null)
juce::Component& floor(juce::Component&);   // that root, else its top component

// ---- the zoom ----
namespace zoom
{
juce::Array<int> steps();                // 80 to 200 %; 0: AUTO
int get();                               // (kept for the user, for every instance)
void set(int percent);
float autoFor(int w, int h);             // AUTO: as drawn up to 1920 x 1080, then the whole grows with the window; under 1000 x 650 it shrinks
float now(int w, int h);                 // what is used in a window of w x h
void lay(juce::Component& root, juce::Rectangle<int> window);   // the root filling it: its scale, its size in its own units
}

// ---- what is written, where, on what (29 Dec 2026: the eyes of the checks, Test/WinEyes.cpp; costs a comparison otherwise) ----
struct Lettered
{
    juce::String s;                      // the words ("" a sign)
    juce::Rectangle<float> ink, box, clip;   // the letters themselves (capitals); the place they were given; what is left of it to paint in: the component's own coordinates
    float size = 0.0f;
    juce::Colour c;
};
struct Eyes { std::vector<Lettered> seen; juce::Point<float> at; bool blank = false; };   // (blank: all is painted but the letters and the signs)
extern Eyes* eyes;

// ---- how often each part was painted (the tests count; costs a comparison otherwise) ----
extern std::map<juce::String, int>* paintCount;
inline void painted(const juce::Component& c) { if (paintCount != nullptr) ++(*paintCount)[c.getName()]; }
} // namespace win
