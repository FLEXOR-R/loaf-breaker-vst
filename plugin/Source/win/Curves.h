// LOAF BREAKER VST, the one window (28 Dec 2026, FLEXOR: "avoir des visuels sur les courbes des trucs que je modifie", "chaque effet puisse avoir un visuel qui est attaché
// quand c'est pertinent"): what a setting does, drawn. Each takes any size; a hand pulls a value where it is seen (Handle), and nothing where nothing can be pulled. Every
// curve is the engine's own maths (firmware/app/dsp) on the values XModel says, so a hand's turn is seen at once.
#pragma once
#include "Controls.h"
#include "Waves.h"

namespace win
{
// ---- what they share: told by XModel, painted again only when a number it draws from is another ----
enum class Form : uint8_t { Tile, Full };        // a small picture in a column (34 x 34 to 160 x 56): nothing to pull, no words; whole: its grid, its words, its handles
class Curve : public Touch
{
public:
    Curve(Ctx&, const char* name, Form, uint32_t pieces = 0);
    ~Curve() override;
    const Form form;
    const std::vector<float>& data() const { return now; }   // what it draws from, in its own order (each class says it)
    void again();                                // read again at once (its setting is another)
    void paint(juce::Graphics&) override;
    void resized() override { place(); }
protected:
    virtual void read(std::vector<float>&) = 0;
    virtual void draw(juce::Graphics&, juce::Rectangle<float>) = 0;   // (its hole is there already)
    virtual void place();                        // its handles
    virtual void told(const XModel::Moved&) {}
    bool full() const { return form == Form::Full; }
    bool pulls() const override { return false; }
    Handle& handle(ValueRef sideways, ValueRef up, Role, const char* part, const juce::StringArray& names, Handle::Shape = Handle::Ring);
    void watch(XModel::Ad);                      // a setting it reads
    double num(XModel::Ad, int k, double none = 0.0);   // its value's number
    float at(XModel::Ad, int k, float none = 0.0f);     // its gauge, 0..1
    std::unique_ptr<Board> board;
    std::vector<Handle*> hooks;
    std::vector<float> now;
    juce::Rectangle<float> area() const;         // what a tile or a whole one draws in
private:
    juce::String heardNow;
};
float gaugeAt(XModel&, XModel::Ad, int k, double value);   // the place of the gauge whose value is the nearest to this one
namespace curve                                  // the maths (Test/WinCurves.cpp holds each against the engine)
{
void path(juce::Graphics&, const float* v, int n, const std::function<juce::Point<float>(int i, float v)>& at, juce::Colour, float thick);   // a line through n values
double bandDb(double f, double hz, double db, double q, int kind);   // an EQ's band at f: 0 a bell, 1 a low shelf, 2 a high one
}

// small pictures side by side to pick from: a click takes one
class Picks : public Touch
{
public:
    Picks(Ctx&, int n, std::function<void(juce::Graphics&, juce::Rectangle<float>, int, juce::Colour)> draw, std::function<void(int)> pick);
    int n, at = -1;                              // how many; the one in hand (-1: between two, or none)
    juce::StringArray names;                     // under each, if there is room
    std::function<juce::String(int)> says;       // its sentence, under the mouse
    void show(int i) { if (at != i) { at = i; repaint(); } }
    juce::Rectangle<float> cell(int i) const;
    void paint(juce::Graphics&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override;
    Help helpNow() override;
    bool keyPressed(const juce::KeyPress&) override;
protected:
    void click(const juce::MouseEvent&) override;
private:
    std::function<void(juce::Graphics&, juce::Rectangle<float>, int, juce::Colour)> draw;
    std::function<void(int)> pick;
    int under = -1;
};

// ---- the EQs ----
// data(): the curve in dB, 240 places even in octaves from 20 Hz to 20 kHz (`Eq::hz`), then for each band its gain, its frequency, its Q
class Eq : public Curve
{
public:
    enum What : uint8_t { Pre, Mid, Kick, Effect };   // the kick's three; an effect that is an EQ, by its slot
    Eq(Ctx&, What, Form = Form::Full, XModel::Ad slot = {});
    static constexpr int N = 240;
    static double hz(int i) { return 20.0 * std::pow(1000.0, (double) i / (N - 1)); }
    const What what;
    int bands() const { return (int) b.size(); }
    int inHand() const { return sel; }
    void take(int band);                         // in hand: bigger, its Q's two marks
    std::function<void(int)> onTake;
    struct Band { XModel::Ad db, hz, q; int kDb = 0, kHz = 0, kQ = 0; int kind = 0; bool hasQ = true, hasHz = true; Handle* ring = nullptr; Handle* wide[2] {}; };
    const Band& band(int i) const { return b[(size_t) i]; }
    float xOf(double f) const;
    float yOf(double db) const;
    static constexpr int leastWidth = 180, leastHeight = 90;
protected:
    void read(std::vector<float>&) override;
    void draw(juce::Graphics&, juce::Rectangle<float>) override;
    void place() override;
    void told(const XModel::Moved&) override;
private:
    double octaves(int band);                    // how wide it is, half of it on each side
    void sound();                                // the kick's own spectrum, from its picture: worked out when the kick is another
    std::vector<Band> b;
    int sel = 0;
    double range = 18.0;
    std::vector<float> spec;                     // 0..1, N places
    std::shared_ptr<const LoafBreakerProcessor::Pic> body, front;
};
// the kick's three EQs, one at a time: its tabs, the picture, a card a band (LEVEL FREQ Q, the MID's TYPE)
class EqCard : public Touch
{
public:
    EqCard(Ctx&, int which = 0);                 // 0 PRE, 1 MID, 2 KICK
    ~EqCard() override;
    void show(int which);
    int shown() const { return which; }
    Eq& eq() { return *plot; }
    static constexpr int leastWidth = 260, leastHeight = 260;
    void resized() override;
    void paint(juce::Graphics&) override;
private:
    struct Card;
    int which = -1;
    std::unique_ptr<Tabs> tabs;
    std::unique_ptr<Eq> plot;
    std::vector<std::unique_ptr<Card>> cards;
};
// ---- the kick's dirt, its body, its fall ----
// DISTO's table. data(): the curve, 81 places from -1 to 1; the hit's (SCAN), 81; the nine to pick from, 41 each; POSITION's gauge; on
class Shaper : public Curve
{
public:
    Shaper(Ctx&, Form = Form::Full);
    static constexpr int leastWidth = 220, leastHeight = 96;
    void resized() override;
    Handle* between = nullptr;                   // POSITION, pulled between two shapes
    Handle* gain = nullptr;
    std::unique_ptr<Picks> shapes;
protected:
    void read(std::vector<float>&) override;
    void draw(juce::Graphics&, juce::Rectangle<float>) override;
    void place() override;
private:
    juce::Rectangle<float> square() const;
};
// HARM: the 2nd to the 5th harmonic, both ways, and what a round wave becomes. data(): the four, -1..1, then the wave, 128 places
class Harm : public Curve
{
public:
    Harm(Ctx&, Form = Form::Full);
    static constexpr int leastWidth = 160, leastHeight = 70;
    void resized() override;
    Control* bar(int i) const { return bars[i]; }
protected:
    void read(std::vector<float>&) override;
    void draw(juce::Graphics&, juce::Rectangle<float>) override;
private:
    float wide() const;                          // the bars' share of it
    Control* bars[4] {};
};
// ENV: how hard the kick is driven, over its time. data(): the gain at 97 places over `span()` ms; its two ends; its time
class Env : public Curve
{
public:
    Env(Ctx&, Form = Form::Full);
    static constexpr int leastWidth = 160, leastHeight = 70;
    double span() const { return ms; }
    static double gainAt(bool tail, double depth, double share);   // so many TIMEs after the hit
    Handle* grip = nullptr;                      // DEPTH up and down, TIME sideways
protected:
    void read(std::vector<float>&) override;
    void draw(juce::Graphics&, juce::Rectangle<float>) override;
private:
    double ms = 300.0;
};
// XSUB: what goes round the dirt and stays clean, what goes into it. data(): the lows in dB, 120 places from 20 Hz to 1 kHz (`hz`), the rest; X FREQ (0: off), LEVEL, DIRT
class SubSplit : public Curve
{
public:
    SubSplit(Ctx&, Form = Form::Full);
    static constexpr int N = 120, leastWidth = 180, leastHeight = 80;
    static double hz(int i) { return 20.0 * std::pow(50.0, (double) i / (N - 1)); }
    Handle* grip = nullptr;                      // X FREQ sideways, LEVEL up and down
protected:
    void read(std::vector<float>&) override;
    void draw(juce::Graphics&, juce::Rectangle<float>) override;
private:
    float xOf(double f) const { return (float) (std::log(juce::jmax(20.0, f) / 20.0) / std::log(50.0) * getWidth()); }
    float yOf(double db) const { return (float) (getHeight() * (0.32 - db / 60.0)); }
};
// PITCH: the note's fall. data(): semitones over the note at 97 places over `span()` ms; the curve's number
class Pitch : public Curve
{
public:
    Pitch(Ctx&, Form = Form::Full);
    static constexpr int leastWidth = 160, leastHeight = 80;
    static double semis(int curve, double drop, double ms, double t);
    double span() const { return ms; }
    void resized() override;
    Handle* high = nullptr; Handle* time = nullptr;
    std::unique_ptr<Picks> curves;               // EXP LINEAR SNAP
protected:
    void read(std::vector<float>&) override;
    void draw(juce::Graphics&, juce::Rectangle<float>) override;
private:
    double floor() const { return getHeight() - (full() && getHeight() >= 80 ? 20.0 : 6.0); }   // (its note; the times under it)
    float yOf(double st) const { return (float) (floor() - st / 40.0 * (floor() - 8.0)); }
    float xOf(double t) const { return 6.0f + (float) (t / ms) * ((float) getWidth() - 12.0f); }
    double ms = 150.0;
};
// ---- who gives way to whom, and what becomes of the break ----
// DUCK (kind 3 a 5 b 3): what is left under a bar of kicks; `lanes`: under the pattern's own, two bars of them, over the kick's lane and the break's as they play (the big
// picture of OUT; then no TAKES of its own: the row of choices has it). data(): the level at 241 places over a bar with a kick a beat; the kick it is at its lowest; DUCK's gauge; TAKES
class Duck : public Curve
{
public:
    Duck(Ctx&, Form = Form::Full, bool lanes = false);
    ~Duck() override;
    static constexpr int N = 241, leastWidth = 220, leastHeight = 84;   // (lanes: 361 places; 480 x 100)
    static void levels(float* out, int n, double span, const std::vector<double>& kicks, double attack, double release, double depth);   // ms
    const std::vector<double>& kicks() const { return hits; }           // where they fall, ms
    void resized() override;
    double span() const;                         // ms
    Handle* deep = nullptr; Handle* back = nullptr;   // DUCK up and down, ATTACK sideways; RELEASE sideways
    Pick* takes = nullptr;                       // ALL, BREAK, NO SNARE, LOW 400 ...
protected:
    void read(std::vector<float>&) override;
    void draw(juce::Graphics&, juce::Rectangle<float>) override;
private:
    struct Veil;                                 // the line over the lanes
    float top() const { return wide ? std::round((float) (getHeight() - 20) * 0.33f) + 3.0f : full() ? 34.0f : (float) getHeight() * 0.3f; }
    float bottom() const { return (float) getHeight() - (wide ? 20.0f : takes != nullptr ? 28.0f : 3.0f); }
    juce::Point<float> peak(double attack);      // where a kick has the most away: its ms after the hit, how much of DUCK (0..1)
    double kick(int i) const;                    // the i-th, ms (none: on its beat)
    juce::String gives();                        // "THE BREAK, NO SNARE"
    void line(juce::Graphics&, float w, bool under);
    int places() const { return wide ? 361 : N; }
    const bool wide;
    std::vector<double> hits;
    std::unique_ptr<LaneWave> kickLane, breakLane;
    std::unique_ptr<Veil> veil;
};
// CROSS (kind 3 a 5 b 6): the kick makes room for the snare. data(): the kick's level at 241 places over 300 ms from a snare; AMOUNT's gauge
class Cross : public Curve
{
public:
    Cross(Ctx&, Form = Form::Full);
    static constexpr int N = 241, leastWidth = 180, leastHeight = 72;
    static double gainAt(double ms, double amount, double length, double back);
    Handle* deep = nullptr; Handle* back = nullptr;   // AMOUNT up and down, LENGTH sideways; RETURN sideways
protected:
    void read(std::vector<float>&) override;
    void draw(juce::Graphics&, juce::Rectangle<float>) override;
};
// BRK MIX (kind 3 a 5 b 5): the kicks, the snares, the hats that are in the break, each at its level. data(): the three in dB, WHEN isn't OFF, then the loop's 32 roles
class BreakMix : public Curve
{
public:
    BreakMix(Ctx&, Form = Form::Full);
    static constexpr int leastWidth = 180, leastHeight = 84;
    Handle* level[3] {};
protected:
    void read(std::vector<float>&) override;
    void draw(juce::Graphics&, juce::Rectangle<float>) override;
private:
    float x0(int i) const;                       // a bar's middle
    float y(double db) const { return (float) (8.0 + (12.0 - db) / 30.0 * (getHeight() - (full() ? 30.0 : 14.0))); }
};
// CHAOS (kind 3 a 13): the loop's 32 steps as it plays them this time. data(): for each step its slice, the one written, 1 reversed, how many times; CHAOS on
class Chaos : public Curve
{
public:
    Chaos(Ctx&, Form = Form::Full);
    static constexpr int leastWidth = 240, leastHeight = 64;
    juce::Rectangle<float> cell(int step) const;
protected:
    void read(std::vector<float>&) override;
    void draw(juce::Graphics&, juce::Rectangle<float>) override;
    void told(const XModel::Moved&) override;
private:
    Overlay here;                                // the step heard
};
// SPLIT (kind 3 a 12 b 1): the loop's 32 16ths, each from the break in hand (above) or from BREAK B (below): a click, a sweep, changes them. data(): 32 of 0 or 1; on; can be
class Split : public Curve
{
public:
    Split(Ctx&, Form = Form::Full);
    static constexpr int leastWidth = 240, leastHeight = 72;
    juce::Rectangle<float> cell(int step) const;
    bool fromB(int step) const { return step >= 0 && step < 32 && now[(size_t) step] > 0.5f; }
    Help helpNow() override;
protected:
    void read(std::vector<float>&) override;
    void draw(juce::Graphics&, juce::Rectangle<float>) override;
    bool pulls() const override { return full() && can(); }
    void mouseDown(const juce::MouseEvent&) override;
    void pull(const juce::MouseEvent&) override;
    void letGo(const juce::MouseEvent&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override;
private:
    bool can() const { return now.size() < 34 || now[33] > 0.5f; }
    int stepAt(juce::Point<float>) const;
    void put(int step);
    int under = -1, last = -1;
    bool toB = false;
    uint32_t ask = 0;                            // what the hand has put, until the core says it
    uint32_t done = 0;
    double when = 0.0;
};
// FILL (kind 3 a 13 b 3): where it lands. data(): the bars shown, 1 to 4; its first 16th, how many; FILL's number in its list (0 OFF)
class Fill : public Curve
{
public:
    Fill(Ctx&, Form = Form::Full);
    static constexpr int leastWidth = 160, leastHeight = 48;
protected:
    void read(std::vector<float>&) override;
    void draw(juce::Graphics&, juce::Rectangle<float>) override;
};
// ---- the effects ----
namespace fx
{
enum Kind : uint8_t { Empty, Drive, Crunch, Equal, Comp, Filter, Punch, Flanger, Ring, Tremolo, Reverb, Delay, Tape, Clip, Unknown };
Kind kindOf(const juce::String& name);           // as a slot names it ("COMP 3 BANDS" too)
void icon(juce::Graphics&, juce::Rectangle<float>, Kind, juce::Colour);   // its sign in a list (34 x 16)
// the engine's own steps (dsp/brk_fx.c slot_block, slot_run), its settings 0..1 as they are there: p[0..2] and MIX, then MORE's four
struct Set { float p[4] {}, x[4] {}; float bpm = 170.0f; };
float driven(const Set&, float in);              // DRIVE, one sample (its tone and its low cut left out)
float clipped(const Set&, float in);
float taped(const Set&, float in);
void crunched(const Set&, const float* in, float* out, int n);   // at 44.1 kHz
void punched(const Set&, const float* in, float* out, int n, int every = 1);   // (every: a step is so many samples)
double filterDb(const Set&, double hz, bool right);
double flangerDb(const Set&, double hz, double turn, bool right);   // turn: where its sweep is, 0..1
double flangerDelay(const Set&, double turn, bool right);           // ms
void trembled(const Set&, float* left, float* right, int n, double ms);   // its gain at n places over ms
double ringHz(const Set&, bool right);
double roomDb(const Set&, double ms, bool highs);                   // the plate's level, 0 at its start: after PRE
double step16(double bpm);                       // ms
extern const double DELAYS[8], TREMS[6], SWEEPS[6];                 // in 16ths
extern const float RATIOS[15];                   // COMP's
double pressed(double in, double thr, double ratio, double amount); // COMP's band, dB in, dB out (its make-up in it)
}
// An effect in its slot (kind 3 a 2 b 0..3; kind 1 a 13, 14): what it does, its two main settings pulled. Another effect put in: another picture. data() by kind: DRIVE, CLIP,
// TAPE what comes out at 81 places from -1 to 1; CRUNCH a wave of 512 samples in, then out; COMP its three bands' 49 places from -48 to 0 dB; FILTER, FLANGER 240 places in
// dB, the left then the right; PUNCH a hit's level in, then out, 160 places over 320 ms; RING MOD 512 samples in, out; TREMOLO its gain at 257 places over a bar, left then
// right; REVERB its level in dB, lows then highs, 129 places over `span()`; DELAY for each echo its ms, its level, its side. The kind and ON at the end
class Fx : public Curve
{
public:
    Fx(Ctx&, XModel::Ad slot, Form = Form::Full);
    ~Fx() override;
    static constexpr int leastWidth = 180, leastHeight = 84;
    const XModel::Ad slot;
    fx::Kind kind() const { return is; }
    double span() const { return ms; }
    const std::vector<Handle*>& handles() const { return hooks; }
    Eq* eq() const { return bands.get(); }
    void resized() override;
protected:
    void read(std::vector<float>&) override;
    void draw(juce::Graphics&, juce::Rectangle<float>) override;
private:
    using Fn = std::function<double(double gauge)>;
    void build();                                // its handles, for the effect that is in
    void hook(int pageX, int kX, Fn x, int pageY, int kY, Fn y, const juce::StringArray& names, const char* say);   // where a gauge is on the picture (page -1: that side isn't pulled: its place)
    XModel::Ad page(int p) const { return XModel::ad(slot.kind, slot.a, slot.b, p); }
    fx::Set set();
    void choice(int page, int k);
    fx::Kind is = fx::Unknown;
    double ms = 1000.0;
    std::unique_ptr<Eq> bands;
    bool lists = false;
};
// SPACE (kind 3 a 2 b 6), or any of its rooms: the hit, its echoes, its reverb. data(): the plate's level in dB at 129 places over `span()`, each echo's ms and level
class Space : public Curve
{
public:
    Space(Ctx&, Form = Form::Full);
    static constexpr int leastWidth = 200, leastHeight = 96;
    double span() const { return ms; }
    Handle* echo = nullptr; Handle* room = nullptr;   // TIME sideways, ECHO up; SIZE sideways, REVERB up
    std::unique_ptr<Picks> rooms;
    void resized() override;
protected:
    void read(std::vector<float>&) override;
    void draw(juce::Graphics&, juce::Rectangle<float>) override;
private:
    float high() const { return (float) getHeight() - (rooms != nullptr ? 38.0f : 0.0f); }
    double ms = 1600.0;
};
// ---- the black keys, ARP's effects: what one does to a bar of the break while it is held ----
struct Struck                                    // a hit of that bar, where it falls in 16ths, how long it is heard
{
    enum Lane : uint8_t { Brk, BrkB, Kick, Snare, Hat, Clap };
    float at = 0.0f, len = 1.0f;
    int slice = 0;                               // 0..7: which of the bar's eighths it is
    float level = 1.0f, speed = 1.0f;            // speed: how fast it runs (0.5 an octave down and twice as long)
    bool back = false;                           // backwards
    Lane lane = Brk;
    int side = 0;                                // -1 left, 1 right
};
struct Doing                                     // a bar with the key held
{
    enum Over : uint8_t { Nothing, Level, Cut, Shape, Band, Climb };
    std::vector<Struck> hits;
    Over over = Nothing;                         // and what lies over it: Level its loudness (Cut: what is heard of its highs, Rise: of its lows), at 65 places over the bar (Climb: how high, its pitch or the hand's)
    std::vector<float> line, line2;              // (line2: the right side's, when it is another)
    int sign = 0;                                // Shape: fx::Kind, what it does to the wave
    juce::String says;                           // in words, short
    bool known = false;
};
Doing keyDoes(const juce::String& longName);     // a black key's function, by the core's own word ("ROLL 1/16", "REVERSE" ...), its settings as they come
Doing arpDoes(const juce::String& name, float amount);   // one of ARP's effects, held a bar, its AMOUNT 0..1
// data(): for each hit where, how long, its slice, its level, its speed; then the line
class Held : public Curve
{
public:
    Held(Ctx&, Form = Form::Full);
    static constexpr int leastWidth = 200, leastHeight = 76;
    void key(const juce::String& longName);
    void arp(int effect);                        // 0..15 ARP's; 16..31 EFFECTS 2's
    const Doing& doing() const { return d; }
protected:
    void read(std::vector<float>&) override;
    void draw(juce::Graphics&, juce::Rectangle<float>) override;
private:
    void hit(juce::Graphics&, juce::Rectangle<float> bar, const Struck&, juce::Colour, float loud);
    juce::String name;
    int e = -1;
    Doing d;
};
// ---- the drop in hand (kind 3 a 8 b 4 BUILD, 6 SOUND, 2 AFTER) ----
// The bars before it, its roll closer and closer, the break under it, the sweep, the gap, then where it lands. data(): the build's 16ths (0: no build), the gap's; how many
// hits, then for each where it falls and who (Struck::Lane); how many of the break's, where each falls; the sweep's Hz at 65 places over the build (0: none); RISER, CRASH
// (0..1); the pattern it lands on, 1 it is empty; asked or building
class DropCurve : public Curve
{
public:
    DropCurve(Ctx&, Form = Form::Full);
    ~DropCurve() override;
    static constexpr int leastWidth = 260, leastHeight = 100;
    static std::vector<Struck> roll(const juce::String& style, int len, int gap);   // (app.c, the build: a quarter of it each: beats, eighths, 16ths, 32nds)
    static double sweepHz(const juce::String& kind, double p);          // p: how far in the build
    Handle* riser = nullptr; Handle* crash = nullptr;
protected:
    void read(std::vector<float>&) override;
    void draw(juce::Graphics&, juce::Rectangle<float>) override;
    void told(const XModel::Moved&) override;
private:
    float x0() const { return full() ? 56.0f : 2.0f; }
    float x1() const { return (float) getWidth() * (full() ? 0.76f : 0.82f); }   // the drop
    juce::Rectangle<float> row(int i) const;
    int bars = 0;
    Overlay here;                                // where the build is
};

// a picture by its key in a table of settings (SheetView::pictures): "EQ" "EQ PRE" "EQ MID" "EQ KICK" "WAVE" "HARM" "ENV" "XSUB" "PITCH" "FX" (its slot) "ROOM" "BRK MIX" "SPLIT"
// "FILL" "CHAOS" "DUCK" "CROSS" "DROP", "OUT" (the big DUCK over the lanes); small: a tile; null: none of that name
std::unique_ptr<juce::Component> picture(Ctx&, const juce::String& key, XModel::Ad, Form = Form::Tile);
} // namespace win
