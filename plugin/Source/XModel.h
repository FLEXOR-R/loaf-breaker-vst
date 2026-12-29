// LOAF BREAKER VST (28 Dec 2026): what the one window shows and turns, shared by its panels: each setting by its address (its value, its gauge, its list, why
// it isn't heard), the pattern, the chains, the pictures; read from the worker (Silent.cpp), every piece with a number that moves only when it changed.
// All of it on the message thread. A panel makes a View, says what it shows, and is told when a part of that changed: nothing else of the window is
// drawn for it. One clock: 30 a second while something plays or moves, 5 when nothing does; a hand's turn is shown at once.
#pragma once
#include "PluginProcessor.h"
#include <deque>
#include <map>
#include <set>

class XModel : private juce::Timer
{
public:
    using P = LoafBreakerProcessor;
    using Ad = lb_xaddr_t;
    static Ad ad(int kind, int a, int b = 0, int c = 0) { return { (uint8_t) kind, (uint8_t) a, (uint8_t) b, (uint8_t) c }; }
    static uint32_t adKey(Ad x) { return (uint32_t) x.kind << 24 | (uint32_t) x.a << 16 | (uint32_t) x.b << 8 | x.c; }
    static uint64_t knobKey(Ad x, int k) { return (uint64_t) adKey(x) << 8 | (uint8_t) k; }

    explicit XModel(P& pp);
    ~XModel() override;
    P& proc;

    // ---- a panel ----
    struct Moved {
        uint32_t pieces = 0;             // P::Piece
        bool pics = false;               // one of its pictures
        bool settings = false;           // one of its settings (its value, its list, why it isn't heard)
        bool all = false;                // (the first time after show)
        const std::set<uint64_t>* knobs = nullptr;
        bool has(uint32_t p) const { return all || (pieces & p) != 0; }
        bool knob(Ad a, int k) const { return all || (knobs != nullptr && knobs->count(knobKey(a, k)) != 0); }
    };
    class View
    {
    public:
        View(XModel& mm, std::function<void(const Moved&)> onMoved);
        ~View();
        void show(const std::vector<Ad>& settings, uint32_t pieces = 0);   // in place of what it showed; all of it told at once after
        void hide() { show({}, 0); pictures({}); }
        void pictures(const std::vector<P::PicAsk>& p);   // those it shows, first ones first
    private:
        friend class XModel;
        XModel& m;
        std::function<void(const Moved&)> told;
        std::vector<Ad> ads;
        std::set<uint32_t> keys;
        uint32_t pieces = 0;
        std::vector<P::PicAsk> pics;
        bool fresh = true;
        JUCE_DECLARE_NON_COPYABLE(View)
    };
    void clock(bool on);                 // its own clock (off: whoever calls poll())
    void poll();                         // all that is new taken, the panels told
    void reread(uint32_t pieces);        // told again as they are (a panel that drew an edit before the core said it)

    // ---- the pieces, as they were last told ----
    uint32_t heardWave = 0;
    juce::String heardBrk;               // the break that is heard: m.brk moves as another is asked for, its wave as that one comes in, at the loop's end
    juce::String nextBrk() const { return heardBrk != juce::String(m.brk) ? juce::String(m.brk) : juce::String(); }   // the one that waits, "" none
    lb_model_t m {};                     // (the header, the pads' names: its places are the beat's)
    P::Beat beat;
    lb_seq_t seq {};
    lb_bseq_t bseq {};
    uint8_t pats[64][40] {}, owns[64][3] {};
    P::Twenty twenty;                    // (there 0: not told yet)
    // anything put in that pattern, by its picture. (Its first four bytes are its drums' bars, 1 at least: none, its sixteen were never saved, all is zero.
    // P17 to P64 of a new project were lit as if written, 29 Dec 2026)
    static bool written(const uint8_t* b)
    {
        if (b[0] == 0) return false;
        for (int i = 4; i < 36; ++i) if (b[i] != 0) return true;
        return b[36] != 0xFF || b[37] != 0xFF || b[38] != 0xFF || b[39] != 0xFF;
    }
    lb_chains_t chains {};
    lb_drop_t drop {};
    lb_kkeys_t kkeys {};
    lb_look_t look {};
    P::Fns fns;
    P::EqCurve eq[3];                    // PRE, MID, KICK EQ
    P::Shaper shaper;
    lb_view_t page[8] {};                // lb_view's 1..7, EFFECTS 2's
    lb_keyknobs_t key {};
    P::WaveView wave;
    P::HistView hist;
    std::vector<lb_xpart_t> parts[4];    // the kick's parts, SN HH CP's
    float level[5] {};                   // L R KICK DRUMS BREAK: peaks, falling
    bool heard(int fn) const { return fn >= 0 && fn < 96 && fns.on[fn] != 0; }   // a black key's function, by BKF_* number
    std::shared_ptr<const P::Pic> pic(const P::PicAsk& a) const;   // (null: not drawn yet)
    const lb_xpart_t* part(int what, const juce::String& name) const;

    // ---- a setting (k 0..3; the names of 4, 5, 6: lb_x_turn) ----
    juce::String name(Ad a, int k);
    juce::String val(Ad a, int k);       // (a hand's value at once)
    float norm(Ad a, int k);             // its gauge 0..1; no gauge: its place in its list; -1 neither
    double number(Ad a, int k);          // its value as a number (NaN: a word)
    int state(Ad a, int k);              // 0 it is heard, 1 it turns and isn't heard now, 2 it can't turn, 3 no such knob
    bool label(Ad a, int k);             // it only says which one the address is (MORE's SETTING by its number, a band's BAND): nothing to turn
    juce::String why(Ad a, int k);       // ("": it is heard)
    juce::String sentence(Ad a);         // the page's
    juce::String valueSentence(Ad a, int k);   // of the value it has ("" none, or not there yet)
    struct List { juce::StringArray v; std::vector<float> at; bool wrap = false, more = false; };
    const List* list(Ad a, int k);       // every value it takes (null: asked, not there yet)
    void whenListed(Ad a, int k, std::function<void()> f);   // at once if it is there
    int index(Ad a, int k);              // where it is in its list, -1
    bool action(Ad a, int k);            // it does something at each turn (MAKE, MUTATE, RESET): one value, or none; a detent does it
    const List* effects(Ad a);           // those of its slot (an FX page's address), as the FM-1 goes through them (null: not there yet, or no slot)
    int effect(Ad a);                    // the one in it, in that list; -1
    void setEffect(Ad a, int i);
    juce::String startVal(Ad a, int k);  // as on a new FM-1 (that kick's own; "" not there yet, or there is none)

    // ---- a hand on it ----
    std::function<void(Ad, int, bool begin)> onGesture;   // (the DAW's: HostSide)
    void begin(Ad a, int k);
    void end(Ad a, int k);
    void step(Ad a, int k, int n);       // values on
    void turn(Ad a, int k, int n);       // detents
    void put(Ad a, int k, float to);     // to a place of its gauge, 0..1
    void set(Ad a, int k, int i);        // to a value of its list
    void setText(Ad a, int k, const juce::String& v);
    bool toStart(Ad a, int k);           // a new FM-1's value (false: there is none)
    void named(Ad a, int k);             // the next step of UNDO is that knob's

    // a value's text as a number in its unit: "578 MS", "1.2 K", "+3.5 DB", "1/4"
    struct Num { double v = 0.0; enum Unit { None, Hz, Ms, Db, Semi, Percent, Times, Note } unit = None; bool ok = false; };
    static Num read(const juce::String& text);
    static int nearest(const juce::StringArray& values, const juce::String& typed);   // (of any list)
    int nearest(Ad a, int k, const juce::String& typed);   // the place in its list of what was typed: the same text, else the nearest number of its unit; -1

private:
    struct Knob {
        lb_xknob_t v {};
        uint8_t st = 0;
        juce::String why;
        List l;
        bool have = false, wanted = false, old = false;   // its list: there, asked for, to be asked again
        juce::String lName, lBad;        // the name it was read under; a value it hadn't, looked at already
        int ask = -1, sayAsk = -1;
        std::vector<std::function<void()>> then;
        juce::String say, sayOf;         // the value's sentence, the value it is of
        bool held = false;               // a hand's value, until the core's is the same
        juce::String hText;
        float hNorm = -1.0f;
        int hIndex = -1;
        double hAt = 0.0;
    };
    Knob& kn(Ad a, int k) { return knobs[knobKey(a, k)]; }
    void timerCallback() override { poll(); }
    void shown();                        // the union of what the panels show, asked for
    void settings();                     // the values, then the lists asked and come
    void forget(Ad slot);                // (another effect in it: the lists of its knobs)
    void ask(uint64_t key, bool say);
    void hold(Ad a, int k, const juce::String& text, float norm, int index);
    void awake();
    static bool slotOf(Ad a, Ad& slot);  // (an effect's page: the address its name is read at)
    std::map<uint64_t, Knob> knobs;
    std::map<uint32_t, juce::String> says;
    std::vector<Ad> sent;                // as xWant was last given them
    std::set<uint64_t> hands;            // (those held)
    std::vector<View*> views;
    std::deque<std::pair<uint64_t, bool>> asks;   // (the knob, its value's sentence or its list)
    std::set<uint64_t> moved;            // since the panels were last told
    std::set<uint64_t> movedPics;
    uint32_t movedPieces = 0, wanted = 0;
    bool viewsNew = true, mineClock = false, telling = false;
    static constexpr int HAND = 60;      // (29 Dec 2026) looks a second while a hand turns something, 30 while anything moves, 5 at rest
    int rate = 0;
    bool odd = false;
    double handAt = -1e9;
    double lastMove = 0.0;
    uint32_t sX = 0, sSay = 0, sPics = 0, s[32] {};
    std::map<uint64_t, std::shared_ptr<const P::Pic>> pics;
    std::shared_ptr<const P::Starts> starts;
    JUCE_DECLARE_NON_COPYABLE(XModel)
};
