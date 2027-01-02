// LOAF BREAKER VST, the one window (28 Dec 2026, ONE VIEW): the sounds as pictures. The kick in hand with its handles; the break in hand and its slices; the snare, the hat,
// the clap; a lane's wave along the pattern; any sound small; what goes out. A wave is the sound itself (the silent core plays it), never a drawing of its settings.
#pragma once
#include "Controls.h"
#include "Wave.h"

namespace win
{
using Pics = LoafBreakerProcessor;

// ---- the kick in hand, as heard, from 0 to a little past the next one. Its handles turn the settings its dials turn (28 Dec 2026) ----
class KickView : public Touch
{
public:
    explicit KickView(Ctx&);
    ~KickView() override;
    static constexpr int leastWidth = 420, leastHeight = 84;
    static int wantedHeight(int width) { return juce::jlimit(110, 260, juce::roundToInt((float) width * 0.118f)); }

    void before(std::shared_ptr<const juce::MemoryBlock> kept);   // the kick as it was KEPT (lb_kick_read's bytes): a dotted outline round the wave; null: none
    void showBefore(bool held);          // BEFORE held: that one drawn in place of the one in hand
    void parts(bool);                    // PARTS: the wave cut in HIT, PUNCH, SUB, TAIL, GRIT, each in its colour; else WAVE (its look: wave::Sounds). Kept for the user
    bool parts() const { return cut; }
    void next(bool);                     // the next kick drawn, or this one alone to its last ms
    void zoom(float times);              // 1: as it opens; more: closer
    float zoom() const { return z; }
    void inMs(bool);                     // the ruler in ms, or in steps and beats
    void stretch(bool on) { rulerOn = on; if (still_.on) { const auto q = still_; still_ = {}; calm(q); } else resized(); }
    // (2 Jan 2027, the clear window) the kick alone, large: no grid, no line, no button; the handles asked for, each a large dot with its name
    enum Spot : uint32_t { Hit = 1, Punch = 2, Drop = 4, Time = 8, Sub = 16, Tail = 32, Split = 64, End = 128, Grit = 256, Cross = 512 };
    struct Calm { bool on = false; uint32_t spots = 0; float em = 18.0f, inset = 12.0f; bool dim = false; bool operator==(const Calm&) const = default; };
    void calm(const Calm&);
    const Calm& calm() const { return still_; }
    bool nextShown() const { return showNext; }
    bool ruled() const { return rulerOn; }
    bool isInMs() const { return isMs; }

    double nextMs() const { return gap; }            // from a kick to the one that cuts it
    float xAt(double ms) const { return x0 + (float) (ms - from) * px; }
    double msAt(float x) const { return from + (double) (x - x0) / px; }
    int drawn() const { return still.made(); }       // (tests: how many times the wave was painted)
    std::shared_ptr<const Pics::Pic> picture() const { return pic; }
    Handle *hit = nullptr, *punch = nullptr, *drop = nullptr, *time = nullptr, *sub = nullptr, *grit = nullptr, *tail = nullptr, *end = nullptr, *cross = nullptr, *split = nullptr;
    Button *bPlus = nullptr, *bMinus = nullptr, *bParts = nullptr, *bNext = nullptr;

    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseDown(const juce::MouseEvent&) override;
protected:
    void click(const juce::MouseEvent&) override;
    void pull(const juce::MouseEvent&) override;
    bool pulls() const override { return onRuler || slides(); }
    juce::String said() override { return "THE KICK, AS HEARD"; }
private:
    void told(const XModel::Moved&);
    void ask();                          // its pictures, for what is seen
    void lay();                          // the scale, then the handles
    void waves(juce::Graphics&);
    void lines(juce::Graphics&);
    void labels(juce::Graphics&);
    float level(int a, int k = 0);
    double ms(int a, int k, double none);
    struct Fall { int way; double T, from; double semis(double t) const; };   // the pitch's fall, as it is set now
    Fall pitch();
    float yPitch(double semi) const;
    double whole() const;                // its last ms
    float x0 = 14.0f, TOP = 20.0f, FOOT = 18.0f;   // (its margins)
    static constexpr float SHAPE = 1.6f;   // (SHAPE: a layer's fall as it is drawn, flatter than the layer's own: the drive holds it up)
    float cy() const { return TOP + ((float) getHeight() - TOP - FOOT) * 0.5f; }
    float amp() const { return juce::jmax(4.0f, ((float) getHeight() - TOP - FOOT) * 0.5f - 2.0f); }
    float ground() const { return (float) getHeight() - FOOT; }

    std::unique_ptr<Board> board;
    Still still;
    std::shared_ptr<const Pics::Pic> pic, kept, alone[4];
    std::shared_ptr<const juce::MemoryBlock> keptIs;
    std::vector<Pics::PicAsk> asks;
    uint64_t rev = 1;
    double gap = 353.0, step = 88.0, from = 0.0, handMs = 0.0, tailT = -1.0;
    float px = 2.0f, z = 1.0f;
    bool cut = false, showNext = true, isMs = false, holdBefore = false, onRuler = false, rulerOn = true;
    int slot = -1;
    uint32_t looks = 0;
    Calm still_;
    bool other = true;                   // another kick's attack is on
    void tags();                         // the dots' names, each where it covers nothing
    bool wants(uint32_t spot) const { return ! still_.on || (still_.spots & spot) != 0; }
    bool slides() const { return still_.on && ! onRuler && z > 1.01f; }   // (closer, and calm: a pull moves along it)
    float edge() const { return still_.on ? (float) getWidth() - x0 : (float) getWidth(); }
};

// ---- the break in hand: its two bars, its slices (28 Dec 2026) ----
// Any break's columns, from the bank's own file (134 of them), from the player's own (OwnBreaks) or from the core (the one in hand): made once, kept by its name. Null: there is none of that name
std::shared_ptr<const wave::Cols> breakCols(Ctx&, const juce::String& name);
struct BreakPics                         // what is drawn of a break: the one in hand, SPLIT's other one
{
    std::shared_ptr<const wave::Cols> a, b;
    std::vector<float> cuts;             // its slices' starts, 0..1, then 1
    uint32_t serial = 0;
    bool take(Ctx&);                     // (true: another one)
    float gainA = 1.0f, gainB = 1.0f;
};
Role roleOf(uint8_t bits);               // a slice's roles (K 1, S 2, H 4, P 8): the one it is drawn as: a snare first, as BREAK MIX turns it (brk.c, app.c); the FM-1's screen writes K for one that is both (screen.c)
const char* roleName(Role, bool brief = false);

class BreakView : public Touch
{
public:
    explicit BreakView(Ctx&);
    static constexpr int leastWidth = 360, leastHeight = 60;
    static int wantedHeight(int width) { return juce::jlimit(110, 260, juce::roundToInt((float) width * 0.118f)); }

    const std::set<int>& chosen() const { return pick; }
    void choose(const std::set<int>&);               // from outside (the lane, a pad): nothing called back
    std::function<void(const std::set<int>&)> onChoose;   // a click: that one; SHIFT: up to there; CTRL (CMD): one more, one less; on nothing else: none
    std::function<juce::String()> name;              // how the break is called ("NEWDAY 95"), for what is carried
    void byRole(bool);                               // BREAK MIX: each slice in its role's colour, as tall as its level there
    // the player's own break: its marks pulled by hand. onMark(slice, 0..1) at the hand's release, once; left out: they stay
    std::function<void(int, float)> onMark;

    int slices() const { return juce::jmax(0, (int) pics.cuts.size() - 1); }
    juce::Rectangle<float> cell(int slice) const;
    int sliceAt(float x) const;
    int drawn() const { return still.made(); }
    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseDown(const juce::MouseEvent&) override;
protected:
    void click(const juce::MouseEvent&) override;
    void pull(const juce::MouseEvent&) override;
    void letGo(const juce::MouseEvent&) override;
    bool pulls() const override { return mark > 0 || marked; }
    juce::String said() override { return "THE BREAK'S SLICES"; }
    Help helpNow() override;
private:
    void told(const XModel::Moved&);
    void beat();
    void waves(juce::Graphics&);
    int markAt(float x) const;
    std::unique_ptr<Board> board;
    Still still;
    BreakPics pics;
    std::set<int> pick;
    Overlay lit;
    Playhead head;
    uint64_t rev = 1;
    uint32_t looks = 0;
    int last = -1, mark = -1, under = -1, litNow = -1;
    float markTo = 0.0f;
    bool roles = false, marked = false;
    static constexpr float TOP = 20.0f, FOOT = 20.0f;
};

// ---- a sound file dropped in, before it is a break (OwnBreaks' draft): the whole of it, the two bars taken, BAR 1 pulled where it begins ----
class DraftView : public Touch
{
public:
    explicit DraftView(Ctx&);
    static constexpr int leastWidth = 300, leastHeight = 60;
    static int wantedHeight(int width) { return BreakView::wantedHeight(width); }
    void show(int draft);                            // (0: none)
    void again();                                    // its tempo or its bars were changed beside it (while it is being read it looks by itself)
    std::function<void()> onChange;                  // it is read, or its BAR 1 was moved
    float xAt(double seconds) const;
    double secondsAt(float x) const;
    void paint(juce::Graphics&) override;
    void resized() override { ++rev; }
    void mouseMove(const juce::MouseEvent&) override;
    void mouseDown(const juce::MouseEvent&) override;
protected:
    void click(const juce::MouseEvent&) override;    // heard as it would be cut
    void pull(const juce::MouseEvent&) override;
    void letGo(const juce::MouseEvent&) override;
    bool pulls() const override { return mine; }
    juce::String said() override { return "THE FILE, ITS BAR 1"; }
private:
    void waves(juce::Graphics&);
    double start() const;
    double taken() const;                            // how long, seconds
    Still still;
    int id = 0;
    uint32_t serial = 0;
    uint64_t rev = 1;
    bool ready = false, bad = false, mine = false, looks = false;
    double bpm = 0.0, at = 0.0, len = 0.0, to = -1.0;
    int bars = 2;
    juce::String say;
    std::vector<float> cols;
};

// ---- a lane's wave: the kick under its hits, or the pieces of the break as they will be heard (lb_look), along the pattern's bars. It never takes the mouse: the grid's hands are ----
class LaneWave : public juce::Component
{
public:
    enum Lane : uint8_t { Kick, Break };
    LaneWave(Ctx&, Lane);
    int bars() const { return nBars; }               // the pattern's: its longest lane's, two at least for a break
    void bars(int fixed) { fixedBars = fixed; ++rev; repaint(); }   // (0: as the pattern has it)
    void named(bool);                                // the pieces' names under them (the lane in hand)
    void hold(int fromStep, int toStep);             // the piece in hand, its white edge (-1: none)
    float xOf(double step) const;                    // where a 16th begins
    // (2 Jan 2027, the clear window) the break's wave alone, in one colour, over what is behind it; at: a 16th's place, when they have gaps between
    void plain(juce::Colour, std::function<float(double step, bool end)> at = {});
    int drawn() const { return still.made(); }
    void paint(juce::Graphics&) override;
private:
    void told(const XModel::Moved&);
    void kicks(juce::Graphics&);
    juce::Colour only;
    std::function<float(double, bool)> atX;
    void pieces(juce::Graphics&);
    Ctx& c;
    Lane lane;
    XModel::View view;
    Still still;
    BreakPics pics;
    std::shared_ptr<const Pics::Pic> pic;
    Pics::PicAsk asked;
    uint64_t rev = 1, was = 0;
    uint32_t looks = 0;
    int nBars = 2, fixedBars = 0, h0 = -1, h1 = -1;
    bool names = false;
};

// ---- the snare, the hat, the clap as heard (28 Dec 2026): 1 SNARE, 2 HAT, 3 CLAP ----
class DrumView : public Touch
{
public:
    DrumView(Ctx&, int drum = 1);
    static constexpr int leastWidth = 300, leastHeight = 70;
    static int wantedHeight(int width) { return KickView::wantedHeight(width); }
    void show(int drum);
    int drum() const { return d; }
    float xAt(double ms) const { return x0 + (float) ms * px; }
    double msAt(float x) const { return (double) (x - x0) / px; }
    std::shared_ptr<const Pics::Pic> picture() const { return pic; }
    int drawn() const { return still.made(); }
    Handle *snap = nullptr, *drop = nullptr, *lift = nullptr, *decay = nullptr;
    void paint(juce::Graphics&) override;
    void resized() override;
protected:
    void click(const juce::MouseEvent&) override { c.proc.hear(d); }
    juce::String said() override { return help.name; }
private:
    void build();
    void rule();
    void told(const XModel::Moved&);
    void lay();
    void waves(juce::Graphics&);
    static constexpr float x0 = 14.0f, TOP = 20.0f, FOOT = 18.0f;
    float cy() const { return TOP + ((float) getHeight() - TOP - FOOT) * 0.5f; }
    float amp() const { return juce::jmax(4.0f, ((float) getHeight() - TOP - FOOT) * 0.5f - 2.0f); }
    std::unique_ptr<Board> board;
    Still still;
    std::shared_ptr<const Pics::Pic> pic;
    Pics::PicAsk asked;
    uint64_t rev = 1;
    uint32_t looks = 0;
    int d = 1, span = 400;
    bool waiting = false;
    float px = 2.0f;

};

// ---- any sound, small: 40 to 120 wide. The one before stays until the new one is there ----
class Thumb : public juce::Component
{
public:
    explicit Thumb(Ctx&);
    void kick(int memory);               // KICK 0..19 (-1: the one in hand)
    void drum(int d);                    // 1 SNARE, 2 HAT, 3 CLAP
    void word(int knob, int i);          // (2 Jan 2027) the one in hand with its BASE (0) or its DIRT (1) at the i-th of the list
    void kick(std::shared_ptr<const juce::MemoryBlock>);   // one of the library's (lb_kick_read's bytes)
    void brk(const juce::String& name);  // a break of the bank
    void slice(int s);                   // of the break in hand
    void nothing();
    void dim(bool);                      // off, at half strength
    void grey(bool);                     // no colours: the same as on the FM-1
    juce::Image picture(float scale = 2.0f);   // for what is carried
    int drawn() const { return still.made(); }
    void paint(juce::Graphics&) override;
private:
    enum What : uint8_t { Nothing, Sound, Bank, Slice } what = Nothing;
    void set(What, Pics::PicAsk, const juce::String&, int);
    void told(const XModel::Moved&);
    void wave(juce::Graphics&, juce::Rectangle<float>);
    Ctx& c;
    XModel::View view;
    Still still;
    Pics::PicAsk ask;
    juce::String name;
    int index = -1;
    std::shared_ptr<const Pics::Pic> pic;
    std::shared_ptr<const wave::Cols> cols;
    BreakPics hand;
    uint64_t rev = 1;
    uint32_t looks = 0;
    bool faint = false, waits = false, plain = false;
};

// ---- what goes out, scrolling: the newest at the right; a kick, a drum, a break told by its colour; its loudness, its peak. It rests on what was heard last when all is silent ----
class OutStrip : public juce::Component
{
public:
    explicit OutStrip(Ctx&);
    void seconds(double s);              // how long it is from edge to edge (0: two bars at the tempo)
    void figures(bool b) { told_ = b; repaint(); }   // LUFS and the peak written on it, when there is room
    void paint(juce::Graphics&) override;
    void resized() override { fit(); }
    int columns() const { return made; } // (tests: how many were drawn since it is there)
private:
    struct Col { float pk = -1.0f, who[3] = {}; };   // (-1: nothing was heard yet)
    void told(const XModel::Moved&);
    void take();
    void fit();
    void line(juce::Image::BitmapData&, int x, const Col&) const;
    Ctx& c;
    XModel::View view;
    juce::Image ring;
    std::vector<Col> kept;               // (a pixel each, oldest first from `at`)
    int at = 0, made = 0, quiet = 0;
    double next = -1.0, wide = 0.0;
    float px = 1.0f, held = 0.0f;
    uint32_t skin = 0;
    bool told_ = true;
    juce::String said;
    Still figs;
    uint64_t rev = 1;
    double readAt = 0.0;
};
}
