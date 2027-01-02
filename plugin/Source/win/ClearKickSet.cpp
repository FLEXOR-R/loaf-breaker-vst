// KICK, ALL ITS SETTINGS (2 Jan 2027): half a panel under the wave, a tab a part. A part has one row of words and four dials; what a kick may also have waits in the foot with
// a + : a click puts it in (one step of UNDO), its value then stands there, and a click on that opens its own page, TAKE IT OUT at the same place on each of them.
// What a page shows is a line of a table below; every name of a value comes from the core's own lists.
#include "ClearKick.h"
#include "Controls.h"
#include "Curves.h"
#include "Main.h"
#include "Menu.h"

namespace win::clear
{
using P = LoafBreakerProcessor;
using Ad = XModel::Ad;
namespace
{
using Says = std::vector<std::pair<const char*, const char*>>;
struct Row { const char* label; Ad a; int k; const Says* says; const char* line; bool list, leave; };   // (line: one sentence for all; list: a button with its list; leave: OFF isn't one of them here)
struct Dial { const char* name; Ad a; int k; bool two = false; const char* under = ""; const char* to = ""; };   // (to: the part "@TAIL", or the page, its name opens)
struct Page
{
    const char* name;
    int part;
    const char* say;
    const char* plus = "";               // three words beside its +
    Ad a {};                             // what says it is in: that setting isn't `off`
    int k = 0;
    const char* off = "OFF";
    const char* start = "";              // what + gives it
    std::vector<Row> rows {};
    std::vector<Dial> dials {};
    std::vector<const char*> foot {};    // the names of its pieces
    bool one = false;                    // one dial: the part stays, its value in the foot
    bool keep = false;                   // it is always there: no TAKE IT OUT
    bool onoff = false;                  // ON | OFF
    bool p909 = false, click = false;    // on the 909 only, on a CLICK only
};

const Says HITS = { { "CLICK", "THE CLICK, IN THE DIRT" }, { "KNOCK", "A KNOCK ON TOP" }, { "SNAP", "A DRY SNAP ON TOP" }, { "BRK KICK", "THE BREAK'S KICK" }, { "BRK SNR", "THE BREAK'S SNARE" } };
const Says PUNCHES = { { "909", "THE 909'S THUMP" }, { "808", "A LONG BEND DOWN" }, { "WOOD", "A SHORT LOW TONE" }, { "WHIP", "FROM VERY HIGH, FAST" }, { "STAIRS", "DOWN IN STEPS" }, { "RIP", "ROUGH ON THE HIT" }, { "DOUBLE", "TWICE, LIKE A FLAM" } };
const Says SUBS = { { "909", "THE 909'S ROUND SUB" }, { "SAW", "FATTER, WITH AN EDGE" }, { "DEEP", "AN OCTAVE UNDER IT" }, { "REESE", "TWO SUBS OUT OF TUNE" }, { "GROWL", "IT GROWLS UNDERNEATH" }, { "MOTOR", "A SUB IN PULSES" }, { "GRAVEL", "ROUGH AND BROKEN UP" },
                    { "PITCH DN", "FALLS AT EACH STEP" }, { "PITCH UP", "CLIMBS AT EACH STEP" }, { "MOTOR UP", "PULSES THAT SPEED UP" }, { "CRACKLE", "SCATTERED KNOCKS" }, { "GRIND", "TWO DIRTS, BY TURNS" } };
const Says MODES = { { "CLASSIC", "FADES, AND ITS DIRT CHANGES COLOUR" }, { "CLEAN", "ONE STEADY NOTE TO THE END" }, { "SPLIT", "A DIRTY BODY, THEN A CLEAN SUB" }, { "DIRTY", "A TIGHT HIT, THEN MORE AND MORE DIRT" }, { "CHOP", "FALLS AWAY FAST, SHORT AND TIGHT" } };
const Says CURVES = { { "EXP", "FAST FIRST, THEN SLOWER" }, { "LINEAR", "AS FAST ALL THE WAY" }, { "SNAP", "ALMOST AT ONCE" } };
const Says MOVES = { { "SLAM 1/2", "DIRT GONE, THEN BACK" }, { "SLAM 3/4", "DIRT GONE, BACK LATER" }, { "STROKES 3", "THREE HITS OF DIRT" }, { "STROKES 4", "FOUR HITS OF DIRT" }, { "SWELL", "THE SUB BREAKS UP" }, { "3+3+2", "TWO BLOWS, UNEVEN" } };
const Says LASTS = { { "ROUND", "THE LOWS PUSH IT" }, { "PULSE", "BREATHES WITH THE SUB" }, { "TORN", "STICKS, THEN JUMPS" }, { "RIPS", "CRACKS UP TO THE NEXT" } };
const char* const TABS[KickScreen::PARTS] = { "HIT", "PUNCH", "PITCH DROP", "SUB", "TAIL", "DRIVE", "DISTO", "EQ", "FX", "VOLUME", "MORE" };

enum { HIT = KickScreen::HIT, PUNCH = KickScreen::PUNCH, DROP = KickScreen::DROP, SUB = KickScreen::SUB, TAIL = KickScreen::TAIL, DRIVE = KickScreen::DRIVE, DISTO = KickScreen::DISTO, VOLUME = KickScreen::VOLUME, MORE = KickScreen::MORE };
const std::vector<Page>& pages()
{
    static const std::vector<Page> ALL = {
        // ---- the parts ----
        { "HIT", HIT, "THE VERY START OF THE KICK", "", {}, 0, "", "", { { "KIND", K(64), 3, &HITS, "", false, false } }, { { "", K(68), 0 }, { "", K(68), 1 }, { "", K(68), 2 }, { "", K(68), 3 } }, { "TOK", "HIT FX" } },
        { "PUNCH", PUNCH, "THE THUMP RIGHT AFTER THE HIT", "", {}, 0, "", "", { { "KIND", K(64), 2, &PUNCHES, "", false, false } }, { { "", K(69), 0 }, { "", K(69), 1 }, { "", K(69), 2 }, { "", K(69), 3 } }, { "PUNCH DRIVE", "GRIT", "PUNCH FX" } },
        { "PITCH DROP", DROP, "HOW HIGH THE KICK STARTS, BEFORE IT FALLS ONTO ITS NOTE", "", {}, 0, "", "", { { "CURVE", K(106), 1, &CURVES, "", false, false }, { "NOTE", K(72), 2, nullptr, "", true, false } },
          { { "HOW FAR", K(72), 0, true }, { "TIME", K(72), 1 }, { "TUNE", K(72), 3, true }, { "SHAPE", K(73), 0, true } }, { "HOLD", "ASYMMETRY", "GLIDE" } },
        { "SUB", SUB, "THE LOW NOTE UNDER THE KICK", "", {}, 0, "", "", { { "KIND", K(64), 1, &SUBS, "", false, false } }, { { "LEVEL", K(71), 0 }, { "PITCH", K(71), 1 }, { "", K(71), 3 }, { "TAIL", K(71), 2, false, "", "@TAIL" } }, { "RUMBLE", "CLEAN SUB", "SUB DRIVE", "SUB FX" } },
        { "TAIL", TAIL, "HOW LONG THE LOW END LASTS, UP TO THE NEXT KICK", "", {}, 0, "", "", { { "MODE", K(76), 0, &MODES, "", false, false } }, { { "LENGTH", K(76), 3 }, { "FILTER", K(77), 1 }, { "FILTER TIME", K(77), 2, false, "TO CLOSE" }, { "TAIL DRIVE", K(76), 2 } },
          { "MODE'S OWN", "END", "GATE", "REVERSE BASS", "MOVE", "SUB IN ROLLS" } },
        { "DRIVE", DRIVE, "THE WHOLE KICK PUSHED: ROUND FIRST, THEN LONG AND HARD", "", K(80), 0, "OFF", "30%", {}, { { "HOW MUCH", K(80), 0 }, { "SCREAM", K(82), 0, false, "THE HIGHS ONLY", "SCREAM" }, { "LAST CLIP", K(86), 0, false, "AT THE VERY END", "LAST CLIP" }, { "CLEAN LOWS", K(85), 0, false, "AND BELOW", "CLEAN LOWS" } },
          { "HARMONICS", "WRECK", "CLIP", "DIRT OVER TIME" }, false, true, true },
        { "DISTO", DISTO, "A SECOND DISTORTION, AFTER DRIVE", "", K(80), 3, "OFF", "28%", { { "SHAPE", K(80), 1, nullptr, "", false, false }, { "TABLE", K(87), 3, nullptr, "", true, false } }, { { "HOW MUCH", K(80), 3 }, { "GAIN", K(81), 0, true }, { "FIZZ", K(81), 2, true }, { "KEEP SUB", K(81), 1, false, "CLEAN BELOW" } },
          { "BETWEEN SHAPES", "SCREECH", "SUSTAIN", "DARKER TAIL", "SHAPE OVER TIME" }, false, true, true },
        { "VOLUME", VOLUME, "THIS KICK ALONE, OR ALL YOUR KICKS AT ONCE", "", {}, 0, "", "", { { "AUTO GAIN", K(66), 1, nullptr, "BRINGS ALL THE KICKS TO ONE LOUDNESS", false, false } }, { { "THIS KICK", K(66), 3 }, { "ALL KICKS", K(66), 0 }, { "TRIM", K(66), 2, true, "FINE, THIS KICK" } } },
        { "MORE", MORE, "", "", {}, 0, "", "", { { "START FROM", K(64), 0, nullptr, "", false, false } }, { { "DARK TO RAW", K(65), 2, true } }, { "ATTACK FROM", "MORPH" } },
        // ---- their pieces ----
        { "TOK", HIT, "A SHORT KNOCK WITH A NOTE, BESIDE THE HIT", "A SHORT KNOCK", K(70), 0, "OFF", "30%", { { "TYPE", K(70), 1, nullptr, "", false, false } }, { { "LEVEL", K(70), 0 }, { "PITCH", K(70), 2 }, { "LENGTH", K(70), 3 } } },
        { "HIT FX", HIT, "AN EFFECT ON THE HIT ALONE", "", K(103), 1, "OFF", "DRIVE", { { "EFFECT", K(103), 1, nullptr, "", false, true } }, { { "", K(103), 2 }, { "", K(103), 3 } }, {}, false, false, false, false, true },
        { "PUNCH DRIVE", PUNCH, "DRIVE ON THE PUNCH ONLY", "", K(69), 3, "OFF", "30%", {}, { { "HOW MUCH", K(69), 3 } }, {}, true, false, false, true },
        { "GRIT", PUNCH, "A DIRTY LAYER OVER THE SUB", "A DIRTY LAYER", K(75), 0, "0%", "40%", {}, { { "LEVEL", K(75), 0 }, { "", K(75), 1 }, { "", K(75), 2 }, { "", K(75), 3 } }, { "GRIT FX" } },
        { "GRIT FX", PUNCH, "AN EFFECT ON THE DIRTY LAYER ALONE", "", K(102), 1, "OFF", "CRUNCH", { { "EFFECT", K(102), 1, nullptr, "", false, true } }, { { "", K(102), 2 }, { "", K(102), 3 } } },
        { "PUNCH FX", PUNCH, "AN EFFECT ON THE PUNCH ALONE", "", K(104), 1, "OFF", "FILTER", { { "EFFECT", K(104), 1, nullptr, "", false, true } }, { { "", K(104), 2 }, { "", K(104), 3 } }, {}, false, false, false, true },
        { "HOLD", DROP, "HELD AT FULL BEFORE IT FALLS: THE GABBER BOOM", "BEFORE IT FALLS", K(73), 1, "OFF", "80 MS", {}, { { "HOW LONG", K(73), 1, true } }, {}, true },
        { "ASYMMETRY", DROP, "THE WAVE MADE UNEVEN: WARMER", "", K(73), 2, "OFF", "36%", {}, { { "HOW MUCH", K(73), 2 } }, {}, true },
        { "GLIDE", DROP, "A SLIDE FROM ONE NOTE TO THE NEXT", "", K(106), 2, "OFF", "100 MS", {}, { { "HOW LONG", K(106), 2 } }, {}, true },
        { "RUMBLE", SUB, "A LOW RUMBLE UNDER THE KICK, INTO THE NEXT ONE", "", K(74), 0, "OFF", "36%", {}, { { "LEVEL", K(74), 0 }, { "LENGTH", K(74), 1 } } },
        { "CLEAN SUB", SUB, "A CLEAN ROUND SUB UNDER ALL THE DIRT", "", K(109), 1, "0%", "40%", {}, { { "HOW MUCH", K(109), 1 } }, {}, true },
        { "SUB DRIVE", SUB, "THE SUB DRIVEN FIRST, BEFORE EVERYTHING ELSE", "", K(80), 2, "OFF", "30%", {}, { { "HOW MUCH", K(80), 2 } }, {}, true },
        { "SUB FX", SUB, "AN EFFECT ON THE SUB ALONE", "", K(101), 1, "OFF", "RING MOD", { { "EFFECT", K(101), 1, nullptr, "", false, true } }, { { "", K(101), 2 }, { "", K(101), 3 } } },
        { "MODE'S OWN", TAIL, "", "", K(76), 1, "", "", {}, { { "", K(76), 1 } }, {}, true, true },
        { "END", TAIL, "WHERE THE KICK IS CUT. LEFT OF OFF: OVER BEFORE THE NEXT KICK", "WHERE IT STOPS", K(77), 0, "OFF", "280 MS", {}, { { "IT STOPS AT", K(77), 0, true } }, {}, true },
        { "GATE", TAIL, "THE TAIL CHOPPED IN TIME", "", K(78), 0, "OFF", "1/16", { { "EVERY", K(78), 0, nullptr, "", false, true } }, { { "LENGTH", K(78), 1 }, { "FADE IN", K(78), 2 } } },
        { "REVERSE BASS", TAIL, "A BASS THAT SWELLS UP BETWEEN THE KICKS", "", K(74), 2, "OFF", "40%", { { "CURVE", K(107), 1, nullptr, "", false, false } }, { { "LEVEL", K(74), 2 }, { "START", K(74), 3, false, "OF THE BEAT" } } },
        { "MOVE", TAIL, "HOW THE DIRT OF THE TAIL COMES AND GOES", "OF THE DIRT", K(77), 3, "OFF", "SWELL", { { "", K(77), 3, &MOVES, "", false, true } } },
        { "SUB IN ROLLS", TAIL, "EACH KICK OF A ROLL KEEPS ITS LOW END", "", K(78), 3, "OFF", "50%", {}, { { "HOW MUCH", K(78), 3 } }, {}, true },
        { "SCREAM", DRIVE, "ANOTHER DISTORTION, FOR THE HIGHS ONLY", "", K(82), 0, "OFF", "8%", {}, { { "HOW MUCH", K(82), 0 }, { "FROM", K(111), 2, false, "AND ABOVE" }, { "TO THE HIT", K(82), 1 }, { "FADE", K(82), 2, false, "ON THE TAIL" } }, { "PUSH", "TAME", "KEEP SUB" }, false, true, true },
        { "PUSH", DRIVE, "HOW HARD THE HIGHS ARE PUSHED INTO IT", "", K(111), 3, "", "", {}, { { "PUSH", K(111), 3, true } }, {}, true, true },
        { "TAME", DRIVE, "THE HARSH HIGHS HELD BACK", "", K(82), 3, "", "", {}, { { "TAME", K(82), 3 } }, {}, true, true },
        { "KEEP SUB", DRIVE, "UNDER THIS, SCREAM TOUCHES NOTHING", "", K(111), 1, "", "", {}, { { "KEEP SUB", K(111), 1 } }, {}, true, true },
        { "LAST CLIP", DRIVE, "AFTER EVERYTHING ELSE. EVOLVE: MORE ON THE HIT, OR ON THE TAIL", "", K(86), 0, "OFF", "30%", { { "TYPE", K(86), 1, &LASTS, "", false, false } }, { { "HOW MUCH", K(86), 0 }, { "EVOLVE", K(86), 2, true, "HIT OR TAIL" } }, {}, false, true, true },
        { "CLEAN LOWS", DRIVE, "THE LOWS UNDER THIS GO ROUND ALL THE DIRT, CLEAN", "", K(85), 0, "OFF", "45HZ", {}, { { "UNDER", K(85), 0 }, { "LEVEL", K(85), 1 }, { "DIRT", K(85), 2 }, { "DECAY", K(85), 3 } }, {}, false, true, true },
        { "HARMONICS", DRIVE, "TONES ADDED AT 2, 3, 4 AND 5 TIMES THE SUB'S PITCH", "", K(83), -1, "OFF", "+30%|+20%|-20%|+6%", {}, { { "2ND", K(83), 0, true }, { "3RD", K(83), 1, true }, { "4TH", K(83), 2, true }, { "5TH", K(83), 3, true } } },
        { "WRECK", DRIVE, "ONE MORE DIRT, WITH ITS OWN SOUND", "ONE MORE DIRT", K(84), 0, "OFF", "TAPE", { { "TYPE", K(84), 0, nullptr, "", false, true } }, { { "AMOUNT", K(84), 1 }, { "TONE", K(84), 2 }, { "MIX", K(84), 3 } } },
        { "CLIP", DRIVE, "A CLIP BEFORE THE KICK EQ: LOUDER, WITH AN EDGE", "", K(110), 1, "OFF", "HARD", { { "", K(110), 1, nullptr, "", false, true } }, { { "PUSH", K(110), 2 }, { "OUT", K(110), 3 } } },
        { "DIRT OVER TIME", DRIVE, "THE DRIVE MOVES WHILE THE KICK RINGS", "", K(88), 0, "OFF", "ATTACK", { { "DIRTY", K(88), 0, nullptr, "", false, true }, { "HEARD ON", K(88), 3, nullptr, "", false, false } }, { { "DEPTH", K(88), 1 }, { "TIME", K(88), 2 } } },
        { "BETWEEN SHAPES", DISTO, "ANYWHERE BETWEEN ONE SHAPE AND THE NEXT", "", K(87), 0, "*", "* 40", {}, { { "HOW FAR", K(87), 0, false, "ON TO THE NEXT" } }, {}, true },
        { "SCREECH", DISTO, "A WHISTLE ON TOP OF THE DISTORTION", "", K(81), 3, "OFF", "1580 HZ", {}, { { "PITCH", K(81), 3 } }, {}, true },
        { "SUSTAIN", DISTO, "THE DIRT STAYS AS STRONG WHILE THE KICK RINGS", "", K(105), 1, "0", "+20", {}, { { "HOW MUCH", K(105), 1, true } }, {}, true },
        { "DARKER TAIL", DISTO, "LESS OF THE DIRT'S HIGHS ON THE TAIL", "", K(105), 2, "0", "-20", {}, { { "HOW MUCH", K(105), 2, true } }, {}, true },
        { "SHAPE OVER TIME", DISTO, "THE HIT GETS ANOTHER SHAPE THAN THE TAIL", "", K(87), 2, "OFF", "+RECT", {}, { { "HOW FAR", K(87), 2, true, "ON THE HIT" } }, {}, true },
        { "ATTACK FROM", MORE, "ANOTHER KICK'S START, ON THIS ONE'S TAIL", "ANOTHER KICK", K(79), 0, "OFF", "+1", { { "FROM", K(79), 0, nullptr, "", true, false }, { "HEAR", K(79), 3, nullptr, "", false, false } }, { { "CROSS", K(79), 1 }, { "FADE", K(79), 2 } } },
        { "MORPH", MORE, "THIS KICK ON ITS WAY TO ANOTHER ONE: A BIT OF BOTH", "TO ANOTHER KICK", K(109), 2, "0%", "34%", { { "TO KICK", K(109), 3, nullptr, "", true, false } }, { { "MORPH", K(109), 2 } } },
    };
    return ALL;
}
const Page* page(const juce::String& n) { for (auto& p : pages()) if (n == p.name) return &p; return nullptr; }
const std::vector<Ad>& under(int part)   // what a tab has under it, to say if it was changed
{
    static const std::vector<Ad> U[KickScreen::PARTS] = { { K(64), K(68), K(70), K(103) }, { K(64), K(69), K(108), K(75), K(102), K(104) }, { K(72), K(73), K(106) }, { K(64), K(71), K(74), K(109), K(101) }, { K(76), K(77), K(78), K(107) }, { K(80), K(82), K(111), K(86), K(85), K(83), K(84), K(110), K(88) },
        { K(80), K(81), K(87), K(105) }, { K(89, 1), K(89, 2), K(89, 3), K(90, 1), K(90, 2), K(90, 3), K(90, 4), K(91, 1), K(91, 2), K(91, 3), K(91, 4), K(92, 1), K(92, 2), K(92, 3), K(92, 4) }, {}, { K(66) }, { K(64), K(65), K(79), K(109) } };
    return U[part];
}
XModel::Ad slot(int i) { return XModel::ad(1, 13 + i); }

// ---- a picture of what a piece does, from its own values ----
class Drawn : public juce::Component
{
public:
    explicit Drawn(std::function<void(juce::Graphics&, juce::Rectangle<float>)> f) : face(std::move(f)) { setInterceptsMouseClicks(false, false); setName("drawn"); }
    void paint(juce::Graphics& g) override { g.setColour(col(Role::bg)); g.fillRoundedRectangle(getLocalBounds().toFloat(), 5.0f); face(g, getLocalBounds().toFloat().reduced(8.0f)); }
    std::function<void(juce::Graphics&, juce::Rectangle<float>)> face;
};
float num(XModel& x, Ad a, int k) { const float n = x.norm(a, k); return n < 0.0f ? 0.0f : n; }
void blob(juce::Graphics& g, juce::Rectangle<float> r, std::function<float(float)> level, juce::Colour c0)   // a level over the time, both sides of the middle
{
    juce::Path p;
    const int n = juce::jmax(8, (int) r.getWidth() / 2);
    for (int i = 0; i <= n; ++i) { const float t = (float) i / (float) n, y = r.getCentreY() - level(t) * r.getHeight() * 0.48f; if (i == 0) p.startNewSubPath(r.getX(), y); else p.lineTo(r.getX() + t * r.getWidth(), y); }
    for (int i = n; i >= 0; --i) { const float t = (float) i / (float) n; p.lineTo(r.getX() + t * r.getWidth(), r.getCentreY() + level(t) * r.getHeight() * 0.48f); }
    p.closeSubPath();
    g.setColour(c0), g.fillPath(p);
}
} // namespace

class KickSettings : public Sheet
{
public:
    KickSettings(KickScreen& s, const juce::String& to) : Sheet(s.c, s.z, [&s] { s.open(KickScreen::Nothing); }, P::PcModel | P::PcEq), k(s)
    {
        tabs = &board.add<Heads>(z, juce::StringArray(TABS, KickScreen::PARTS), [this](int i) { show(i, {}); });
        tabs->inPanel = true;
        tabs->setComponentID("tabs");
        another();
        board.told = [this](const XModel::Moved&) { changed(); };
        for (int i = 0; i < KickScreen::PARTS; ++i) for (auto& a : under(i)) board.watch(a);
        for (int i : { 0, 1 }) board.watch(slot(i)), board.watch(XModel::ad(0x81, 13 + i));
        show(k.part, to);
    }

    // ---- which page ----
    void show(int part, const juce::String& p)
    {
        at = part, sub = p;
        k.part = part;
        rebuild();
        k.spots();
        if (getWidth() > 0) resized();
        repaint();
    }
    // (what was in sight goes a moment later: the click that changes the page may be one of its own)
    void another()
    {
        if (body != nullptr) {
            body->told = {};
            for (auto& q : body->parts()) q->setVisible(false);
            dead.push_back(std::move(body));
            for (auto* q : { &pic, &card, &thumb }) if (*q != nullptr) { (*q)->setVisible(false); old.push_back(std::move(*q)); }
            juce::MessageManager::callAsync([me = juce::Component::SafePointer<KickSettings>(this)] { if (me != nullptr) me->dead.clear(), me->old.clear(); });
        }
        body = std::make_unique<Board>(c, *this, P::PcModel | P::PcEq | P::PcTwenty);
        body->told = [this](const XModel::Moved& m) { told(m); };
    }
    void rebuild()
    {
        tabs->show(at);
        another();
        rows.clear(), feet.clear(), rounds.clear(), ends.clear(), tiles.clear(), top.clear(), upper.clear(), labels.clear(), back = nullptr, black = nullptr, endOf = nullptr, type = nullptr, eqp = nullptr, mid_ = false, name = {}, sentence = {}, foot = {}, mini.clear(), heads.clear();
        shape = signature();
        if (at == KickScreen::EQ) { equal(); return; }
        if (at == KickScreen::FX) { effects(); return; }
        const auto* p = page(sub.isNotEmpty() ? sub : juce::String(TABS[at]));
        if (p == nullptr) return;
        plain(*p);
    }
    // what a page is made with: another one of these, and it is made again
    juce::String signature()
    {
        auto& x = c.x;
        juce::String s;
        s << at << "/" << sub << "/" << x.val(K(64), 2) << "/" << x.val(K(64), 3) << "/" << (x.val(K(76), 0) == "CLEAN" ? 1 : 0) << "/" << x.name(K(76), 1) << "/" << x.state(K(66), 2);
        if (const auto* p = page(sub.isNotEmpty() ? sub : juce::String(TABS[at]))) { if (at != KickScreen::EQ && at != KickScreen::FX) for (auto* f : p->foot) if (auto* q = page(f)) s << (in(*q) ? "1" : "0"); for (auto& r : p->rows) s << (x.list(r.a, r.k) != nullptr ? "l" : "-"); }
        if (sub == "ATTACK FROM") s << x.val(K(79), 0);
        if (at == KickScreen::FX) { for (int i : { 0, 1 }) s << "/" << x.effect(slot(i)) << (x.effects(slot(i)) != nullptr ? "+" : "-"); for (auto* f : { "HIT FX", "PUNCH FX", "SUB FX", "GRIT FX" }) s << (in(*page(f)) ? "1" : "0"); s << fxPage; }
        if (at == KickScreen::EQ) s << "/" << eqAt;
        return s;
    }
    void told(const XModel::Moved&)
    {
        if (c.proc.handsOn.load() == 0 && signature() != shape) { rebuild(); if (getWidth() > 0) resized(); repaint(); }
        for (auto* d : rounds) d->look();
        for (auto& f : feet) f.say();
        bool lay = false;                            // (a value wider than the one before: the row again)
        for (auto& r : rows) if (auto* q = dynamic_cast<Small*>(r.w)) lay = lay || q->wanted() != q->getWidth();
        for (auto* q : mini) if (auto* m2 = dynamic_cast<Small*>(q)) lay = lay || m2->wanted() != m2->getWidth();
        if (endOf != nullptr) lay = lay || endOf->wanted() != endOf->getWidth();
        if (lay) layRow(), repaint();
        for (auto& r : rows) if (r.say) { const auto t = r.say(); if (t != r.now) { r.now = t; layRow(); repaint(); } }
        if (at == KickScreen::EQ) sayBands();
        if (pic != nullptr) pic->repaint();
    }
    // a dot beside a tab: something under it isn't as it was when the kick was taken
    void changed()
    {
        std::vector<bool> m((size_t) KickScreen::PARTS, false);
        if (const int s = c.x.m.kslot; s != first) { first = s; was.clear(); settle = juce::Time::getMillisecondCounterHiRes() + 900.0; }
        const bool quiet = juce::Time::getMillisecondCounterHiRes() < settle && c.proc.handsOn.load() == 0;
        for (int i = 0; i < KickScreen::PARTS; ++i) {
            auto look = [&](Ad a, int q) {
                const auto key = XModel::knobKey(a, q);
                const auto v = c.x.val(a, q);
                auto& w = was[key];
                if (w.isEmpty() || (quiet && ! m[(size_t) i])) w = v; else if (v != w && v.isNotEmpty() && c.x.state(a, q) < 3) m[(size_t) i] = true;
            };
            for (auto& a : under(i)) for (int q = 0; q < 4; ++q) {
                if (a.a == 64 && q != (i == HIT ? 3 : i == PUNCH ? 2 : i == SUB ? 1 : 0)) continue;
                if (a.a == 109 && (q == 1) != (i == SUB)) continue;
                if (a.a == 80 && ((i == DISTO) != (q == 1 || q == 3))) continue;
                if (a.a == 65 && q != 2) continue;
                look(a, q);
            }
        }
        if (tabs->marks != m) { tabs->marks = m; tabs->repaint(); }
    }

    // ---- is a piece in, put it in, take it out ----
    bool in(const Page& p)
    {
        if (p.k < 0) { for (int i = 0; i < 4; ++i) if (const auto v = c.x.val(p.a, i); v.isNotEmpty() && v != p.off) return true; return false; }
        const auto v = c.x.val(p.a, p.k);
        if (p.keep && ! p.onoff) return c.x.state(p.a, p.k) < 3 && v.isNotEmpty();
        if (juce::String(p.off) == "*") return v.containsAnyOf("0123456789");   // (between two shapes: "FOLD 40")
        return v.isNotEmpty() && v != p.off && c.x.state(p.a, p.k) < 3;
    }
    juce::String cant(const Page& p)
    {
        if (p.p909 && c.x.val(K(64), 2) != "909") return juce::String(p.name) + " WORKS ON THE 909 ONLY";
        if (p.click && c.x.val(K(64), 3) != "CLICK") return juce::String(p.name) + " WORKS ON A CLICK ONLY";
        return {};
    }
    void give(const Page& p, bool on)
    {
        Written w;
        auto words = juce::StringArray::fromTokens(on ? p.start : p.off, "|", "");
        if (p.k < 0) { for (int i = 0; i < 4; ++i) w.all.push_back({ p.a, i, words[juce::jmin(i, words.size() - 1)] }); }
        else {
            auto v = words[0];
            if (v.startsWith("*")) v = c.x.val(p.a, p.k).retainCharacters("ABCDEFGHIJKLMNOPQRSTUVWXYZ+- ").trim() + (on ? v.substring(1) : juce::String());
            if (const auto* l = c.x.list(p.a, p.k)) {
                if (v == "+1") { const int me = k.kick() + 1; v = l->v[1]; for (auto& s : l->v) if (s.getTrailingIntValue() == me % 20 + 1) v = s; }   // (the kick after this one)
                if (const int i = c.x.nearest(p.a, p.k, v); i >= 0) v = l->v[i];
            }
            w.all.push_back({ p.a, p.k, v });
        }
        // (its lists first: a value is put by its place among them)
        int left = 0;
        for (auto& q : w.all) left += c.x.list(q.a, q.k) == nullptr;
        if (left > 0) {
            auto done = std::make_shared<int>(left);
            for (auto& q : w.all) if (c.x.list(q.a, q.k) == nullptr) c.x.whenListed(q.a, q.k, [me = juce::Component::SafePointer<KickSettings>(this), done, &p, on] { if (--*done == 0 && me != nullptr) me->give(p, on); });
            return;
        }
        win::put(c, w, juce::String(on ? "+ " : "NO ") + p.name);
        if (! k.plays()) juce::Timer::callAfterDelay(160, [me = juce::Component::SafePointer<KickSettings>(this)] { if (me != nullptr) me->c.proc.hear(0); });
    }

    // ---- a part, a piece ----
    Round& dial(const Dial& d)
    {
        auto& r = body->add<Round>(z, knob(c, d.a, d.k), Role::kick, true);
        if (d.name[0] != 0) r.names = juce::StringArray(juce::String(d.name));
        r.side = d.two ? Control::Two : Control::One;
        const juce::String to(d.to), un(d.under);
        r.note = [this, d, un]() -> juce::String { return un.isNotEmpty() ? un : noteOf(d); };
        if (to.isNotEmpty()) { r.onName = [this, to] { if (to[0] == '@') show(tabOf(to.substring(1)), {}); else show(at, to); }; r.onNote = r.onName; }
        rounds.push_back(&r);
        return r;
    }
    static int tabOf(const juce::String& n) { for (int i = 0; i < KickScreen::PARTS; ++i) if (n == TABS[i]) return i; return 0; }
    juce::String noteOf(const Dial& d)
    {
        auto& x = c.x;
        const auto n = x.name(d.a, d.k);
        if (d.a.a == 71 && d.k == 1) return {};                     // (its value says the note too)
        if (d.a.a == 71 && d.k == 3) { const auto s = x.val(K(64), 1); return s == "909" ? juce::String() : s == "MOTOR UP" ? "HOW MANY" : s == "CRACKLE" ? "KNOCKS A SECOND" : s == "REESE" || s == "MOTOR" || s == "GRAVEL" || s == "PITCH DN" || s == "PITCH UP" || s == "GRIND" ? "ITS SPEED" : "HOW FAR IT GOES"; }
        if (d.a.a == 68 && d.k == 3) return x.val(K(64), 3) == "CLICK" ? "" : "KICK STEPS BACK";
        if (d.a.a == 69 && d.k == 3 && x.val(K(64), 2) != "909") return n == "HANG" ? "HELD UP FIRST" : n == "FALL" ? "HOW SOFTLY" : n == "BODY" ? "SUB UNDER IT" : n == "FLOORS" ? "STEPS DOWN" : n == "GRAIN" ? "HOW ROUGH" : "";
        if (x.state(d.a, d.k) == 1 && (d.a.a == 69 || d.a.a == 75)) return "NOT HEARD NOW";
        return {};
    }
    static juce::String saidOf(const Says* s, const juce::String& v) { if (s != nullptr) for (auto& [a, b] : *s) if (v == a) return b; return {}; }
    void row(const Row& r)
    {
        RowOf q;
        if (r.list) {
            auto& b = body->add<Small>(z, knob(c, r.a, r.k), juce::String(r.label));
            b.arrow = true, b.onPanel = true;
            const bool note = r.a.a == 72;
            b.onOpen = [this, r, &b, note] { pickTile(b, r, note); };
            q.w = &b;
        } else {
            auto& w = body->add<Words>(z, knob(c, r.a, r.k), juce::String(r.label));
            w.spread = false;
            if (r.leave) w.say = { "" };
            if (r.a.a == 64 && r.k == 0) for (int i = 0; i < 40; ++i) w.say.add(i < 12 ? START[i] : "");   // (COPY K1 .. K20: COPY and PASTE do that here)
            if (r.a.a == 80) w.picture = [](juce::Graphics& g, juce::Rectangle<float> b, int i, juce::Colour q2) { shapeOf(g, b, i, q2); };
            w.chosen = [this](int) { if (! k.plays()) c.proc.hear(0); };
            q.w = &w;
            const juce::String one(r.line);
            if (r.says != nullptr || one.isNotEmpty()) q.say = [this, r, one] { return one.isNotEmpty() ? one : saidOf(r.says, c.x.val(r.a, r.k)); }, q.now = q.say();
        }
        if (c.x.list(r.a, r.k) == nullptr) c.x.whenListed(r.a, r.k, [me = juce::Component::SafePointer<KickSettings>(this)] { if (me != nullptr) me->layRow(), me->repaint(); });
        rows.push_back(std::move(q));
    }
    static inline const char* const START[12] = { "OWN", "909", "909 DRIVE", "TECHNO", "EARLY HC", "ROTTERDAM", "INDUSTRIAL", "TERROR", "SPINE", "GABBER", "MILLENNIUM", "DOOMCORE" };
    static void shapeOf(juce::Graphics& g, juce::Rectangle<float> r, int i, juce::Colour q)   // what comes out for what goes in, of the shape i
    {
        juce::Path p;
        auto f = [i](float x) {
            const float d = x * 2.6f;
            switch (i) {
            case 0: { float y = std::fmod(d + 1.0f, 4.0f); if (y < 0.0f) y += 4.0f; return y < 2.0f ? y - 1.0f : 3.0f - y; }
            case 1: return juce::jlimit(-1.0f, 1.0f, d);
            case 2: return std::round(juce::jlimit(-1.0f, 1.0f, d) * 2.0f) * 0.5f;
            case 3: return juce::jmin(1.0f, std::abs(d)) * 2.0f - 1.0f;
            case 4: return d > 0.0f ? std::tanh(d) : std::tanh(d * 0.5f);
            case 5: return d > 0.0f ? std::tanh(d) : 0.0f;
            case 6: return std::sin(d * 2.2f);
            case 7: { float y = std::fmod(d + 1.0f, 2.0f); if (y < 0.0f) y += 2.0f; return y - 1.0f; }
            default: return d > 0.0f ? juce::jmin(1.0f, std::sqrt(d)) : -juce::jmin(1.0f, std::sqrt(-d));
            }
        };
        const auto b = r.withSizeKeepingCentre(r.getWidth() * 0.8f, juce::jmin(r.getHeight(), r.getWidth()) * 0.62f);
        for (int j = 0; j <= 28; ++j) { const float x = (float) j / 14.0f - 1.0f, X = b.getCentreX() + x * b.getWidth() * 0.5f, Y = b.getCentreY() - f(x) * b.getHeight() * 0.5f; if (j == 0) p.startNewSubPath(X, Y); else p.lineTo(X, Y); }
        g.setColour(q), g.strokePath(p, juce::PathStrokeType(1.6f));
    }
    // (a note: twelve of them, its octaves under; anything else: its list)
    void pickTile(Small& b, const Row& r, bool note)
    {
        const auto* l = c.x.list(r.a, r.k);
        if (l == nullptr) { c.x.whenListed(r.a, r.k, [me = juce::Component::SafePointer<Small>(&b)] { if (me != nullptr && me->onOpen) { const auto f = me->onOpen; f(); } }); return; }
        MenuAsk a;
        a.title = note ? "CLICK A NOTE: THE KICK LANDS ON IT" : r.label;
        a.columns = note ? 4 : l->v.size() > 12 ? 4 : 1;
        const int has = c.x.index(r.a, r.k);
        for (int i = 0; i < l->v.size(); ++i) {
            auto t = l->v[i];
            if (r.a.a == 79 || r.a.a == 109) { const int n = t.getTrailingIntValue(); if (n > 0) t = juce::String(n) + "  " + k.called(n - 1); }
            a.items.push_back({ .text = t, .act = [this, r, i] { c.x.begin(r.a, r.k), c.x.set(r.a, r.k, i), c.x.end(r.a, r.k); if (! k.plays()) c.proc.hear(0); }, .on = i == has });
        }
        Menu::open(b, std::move(a), &c.help);
    }
    // a piece in the foot: its + , or its value
    void piece(const Page& p, bool dim = false)
    {
        const bool there = in(p);
        if (! there && p.keep && ! p.onoff) return;
        Foot f;
        const juce::String n(p.name);
        const auto named = [this, &p, n] { return n == "MODE'S OWN" ? c.x.name(p.a, p.k) : n; };
        auto& b = body->add<Big>(z, juce::String(), [this, &p, there, n] {
            if (there) { show(at == KickScreen::FX ? p.part : at, n); return; }
            if (const auto w = cant(p); w.isNotEmpty()) { c.go.say(w, Tone::Bad); return; }
            give(p, true);
            if (! p.one) show(at == KickScreen::FX ? p.part : at, n);
        }, there ? Big::Plain : Big::Plus);
        b.onPanel = true, b.setComponentID("foot:" + n);
        b.help = { named(), sentenceOf(p), {}, { "CLICK", there ? "ITS OWN PAGE" : "PUT IT IN" }, {} };
        if (there) { b.dot = ! p.keep, b.opens = true; if (! p.keep || p.onoff) b.acts = [this, &p] { MenuAsk a; a.items = { { .text = "TAKE IT OUT", .act = [this, &p] { give(p, false); } } }; return a; }; }
        b.nothing(dim || cant(p).isNotEmpty() ? (cant(p).isNotEmpty() ? cant(p) : juce::String()) : juce::String());
        f.b = &b;
        f.say = [this, &b, &p, there, named] {
            if (! there) return;
            const auto v = worth(p);
            if (b.before != named() || b.words[0] != v) { b.say(named(), v); layFoot(); }
        };
        if (! there) b.say({}, "+ " + named(), p.plus);
        f.say();
        feet.push_back(std::move(f));
    }
    juce::String sentenceOf(const Page& p)
    {
        if (juce::String(p.name) != "MODE'S OWN") return p.say;
        const auto n = c.x.name(p.a, p.k);
        return n.startsWith("SPLIT") ? "WHERE THE DIRTY BODY GIVES WAY TO THE CLEAN SUB" : n.startsWith("DIRT") ? "HOW LONG THE DIRT TAKES TO COME UP" : n.startsWith("CHOP") ? "WHERE THE KICK FALLS AWAY" : "THE MODE'S OWN SETTING";
    }
    juce::String worth(const Page& p)
    {
        if (p.k < 0) return "ON";
        auto v = c.x.val(p.a, p.k);
        if (juce::String(p.off) == "*") v = v.retainCharacters("0123456789");
        return v;
    }
    void endButton(const juce::String& t, const juce::String& say, std::function<void()> f) { auto& b = body->add<Big>(z, t, std::move(f)); b.onPanel = true, b.help = { t, say, {}, {}, {} }; b.setComponentID("end:" + t); ends.push_back(&b); }
    void onOff(const Page& p)
    {
        const bool on = in(p);
        for (int i : { 1, 0 }) {
            auto& b = body->add<Big>(z, juce::String(i != 0 ? "ON" : "OFF"), [this, &p, i] {
                if ((i != 0) == in(p)) return;
                if (i == 0) { kept()[XModel::knobKey(p.a, p.k)] = c.x.val(p.a, p.k); give(p, false); return; }
                const auto it = kept().find(XModel::knobKey(p.a, p.k));
                if (it == kept().end()) { give(p, true); return; }
                Written w; w.all.push_back({ p.a, p.k, it->second });
                win::put(c, w, juce::String("+ ") + p.name);
            }, (i != 0) == on ? Big::Main : Big::Plain);
            b.onPanel = true, b.join = i != 0 ? 1 : 2;
            b.help = { juce::String(p.name) + (i != 0 ? " ON" : " OFF"), i != 0 ? "As it was before OFF." : "Out of the way; ON brings it back as it was.", {}, {}, {} };
            b.setComponentID(i != 0 ? "ON" : "OFF");
            ends.push_back(&b);
        }
    }
    static std::map<uint64_t, juce::String>& kept() { static std::map<uint64_t, juce::String> m; return m; }   // what OFF took, for ON

    void plain(const Page& p)
    {
        const bool whole = sub.isEmpty();
        foot = p.say;
        if (! whole) {
            auto& b = body->add<Big>(z, Icon::left, juce::String(at == KickScreen::FX ? "FX" : TABS[at]), [this] { const auto up = sub == "GRIT FX" ? "GRIT" : sub == "PUSH" || sub == "TAME" || sub == "KEEP SUB" ? "SCREAM" : ""; show(at, up); });
            b.onPanel = true, b.help = { "BACK", "To the part it belongs to.", {}, { "ESC", "THE SAME" }, {} };
            if (sub == "GRIT FX") b.say({}, "GRIT"); else if (sub == "PUSH" || sub == "TAME" || sub == "KEEP SUB") b.say({}, "SCREAM");
            back = &b;
            name = juce::String(p.name) == "MODE'S OWN" ? c.x.name(p.a, p.k) : juce::String(p.name);
            foot = sentenceOf(p);
        }
        for (auto& r : p.rows) row(r);
        if (whole && at == DRIVE) { sentence = "ON ONE PART ONLY"; mid_ = true; } else mid_ = false;
        // ---- its dials ----
        const bool p9 = c.x.val(K(64), 2) == "909";
        for (auto d : p.dials) {
            if (d.a.a == 69 && d.k == 3 && whole) { if (p9) d.a = K(108), d.k = 1; }   // (the 909's fourth is its tone: PUNCH DRIVE is a piece)
            if (c.x.state(d.a, d.k) == 3) continue;
            dial(d);
        }
        if (p.onoff) onOff(p);
        if (! whole && ! p.keep) endButton("TAKE IT OUT", "As if it had never been there. UNDO brings it back.", [this, &p] { give(p, false); show(at, sub == "GRIT FX" ? "GRIT" : ""); });
        // ---- its foot ----
        if (whole && at == PUNCH) { for (auto* f : p.foot) if (! (juce::String(f) == "PUNCH DRIVE" && ! p9)) piece(*page(f)); }
        else if (whole && at == DRIVE) { for (auto* f : { "TAIL DRIVE", "SUB DRIVE", "PUNCH DRIVE" }) onePart(f); for (auto* f : p.foot) piece(*page(f)); }
        else for (auto* f : p.foot) piece(*page(f));
        if (whole && at == VOLUME) pic = std::make_unique<Drawn>([this](juce::Graphics& g, juce::Rectangle<float> r) { twenty(g, r); });
        if (whole && at == MORE) more();
        if (at == DRIVE || at == DISTO) { int fn = at == DISTO ? 13 : sub == "SCREAM" ? 39 : sub == "CLEAN LOWS" ? 27 : sub == "HARMONICS" ? 38 : sub == "WRECK" ? 42 : 15; blackKey(fn); }
        if (! whole) picture(p);
        if (pic != nullptr) addAndMakeVisible(*pic);
        wanted(p);
    }
    // the pictures its drawing is made from, asked for
    void wanted(const Page& p)
    {
        std::vector<P::PicAsk> q;
        if (at == VOLUME && sub.isEmpty()) for (int i = 0; i < 20; ++i) q.push_back({ .of = P::PicAsk::Memory, .i = i, .ms = 500, .n = 240, .block = nullptr });
        else if (sub == "ATTACK FROM") { for (int i : { c.x.val(K(79), 0).getTrailingIntValue() - 1, k.kick() }) if (i >= 0) q.push_back({ .of = P::PicAsk::Memory, .i = i, .ms = 180, .n = 360, .block = nullptr }); }
        else if (sub.isNotEmpty() && pic != nullptr && p.dials.size() <= 2) {
            q.push_back({ .of = P::PicAsk::InHand, .ms = 500, .n = 240, .block = nullptr });
            if (const auto b = k.was().keptSound()) q.push_back({ .of = P::PicAsk::Block, .ms = 500, .n = 240, .block = b });
        }
        body->view.pictures(q);
    }
    void onePart(const juce::String& n)
    {
        if (n == "TAIL DRIVE") {
            auto& s = body->add<Small>(z, knob(c, K(76), 2), n);
            s.opens = true, s.onPanel = true, s.onOpen = [this] { show(TAIL, {}); };
            mini.push_back(&s);
            return;
        }
        const auto& p = *page(n);
        if (n == "PUNCH DRIVE" && c.x.val(K(64), 2) != "909") return;
        const size_t was_ = feet.size();
        piece(p);
        if (feet.size() > was_) { auto* b = feet.back().b; const bool there = in(p); b->onClick = [this, &p, there, n] { if (there) show(p.part, n); else if (const auto w = cant(p); w.isNotEmpty()) c.go.say(w, Tone::Bad); else give(p, true); }; mini.push_back(b); upper.push_back(b); }
    }
    void blackKey(int fn)
    {
        auto& b = body->add<Big>(z, juce::String("BLACK KEY"), [this, fn] { juce::ignoreUnused(fn); k.w.today("THE BLACK KEYS", [](Main& m) { m.take({ Hand::Keys, 0, 0, {} }); }); });
        b.onPanel = true, b.opens = true, b.help = { "BLACK KEY", "A black key that switches this on and off while you play.", {}, {}, {} };
        black = &b;
    }
    void more()
    {
        auto add = [this](const juce::String& t, const juce::String& say, std::function<void()> f) { auto& b = body->add<Big>(z, t, std::move(f)); b.onPanel = true; b.help = { t, say, {}, {}, {} }; return &b; };
        m3[0] = add("BEFORE", "As it was when you took it in hand: only heard, nothing moves.", [this] { k.was().before(true); ba(); }), m3[1] = add("AFTER", "As it is now.", [this] { k.was().before(false); ba(); });
        m3[0]->join = 1, m3[1]->join = 2;
        m3[2] = add("ONE BACK", "What the dice gave before.", [this] { k.dice(-1); });
        m3[3] = add("KEEP IT IN THE LIBRARY", "A file of it, for your other projects.", [this] { for (auto& i : k.acts(k.kick(), *m3[3]).items) if (i.text == "KEEP IT IN THE LIBRARY") { const auto f = i.act; f(); break; } });
        ba();
    }
    void ba() { if (at == MORE && sub.isEmpty()) { const bool b = k.was().isBefore(); m3[0]->kind = b ? Big::Main : Big::Plain, m3[1]->kind = b ? Big::Plain : Big::Main; m3[0]->repaint(), m3[1]->repaint(); } repaint(); }
    void twenty(juce::Graphics& g, juce::Rectangle<float> r)
    {
        // how loud each is, as the silent core measures them; the one in hand lit
        float most = 0.0f, v[20] {};
        for (int i = 0; i < 20; ++i) if (const auto q = c.x.pic({ .of = P::PicAsk::Memory, .i = i, .ms = 500, .n = 240, .block = nullptr })) { float s = 0.0f; for (size_t j = 0; j + 4 < q->c.size(); j += 5) s += q->c[j + 1] - q->c[j]; v[i] = s; most = juce::jmax(most, s); }
        const auto h = r.removeFromTop(z.f2 * 1.3f), f = r.removeFromBottom(z.f4 * 1.5f);
        text(g, "YOUR 20 KICKS", h, z.f2, Bold, Role::ink, juce::Justification::centred);
        says(g, "HOW LOUD EACH IS, " + juce::String(k.kick() + 1) + " LIT", f, z, juce::Justification::centred);
        r.reduce(0.0f, 6.0f);
        const float w = r.getWidth() / 20.0f;
        for (int i = 0; i < 20; ++i) { const float a = most > 0.0f ? juce::jmax(0.04f, v[i] / most) : 0.04f; g.setColour(i == k.kick() ? col(Role::kick) : mix(sheet(), soft(), 0.5f)); g.fillRoundedRectangle(r.getX() + w * (float) i + 1.0f, r.getBottom() - a * r.getHeight(), w - 2.0f, a * r.getHeight(), 1.5f); }
    }

    // ---- what a piece does, drawn beside its dials ----
    void picture(const Page& p)
    {
        const juce::String n(p.name);
        auto& x = c.x;
        auto words = [this](juce::Graphics& g, const juce::String& t, juce::Rectangle<float> r, bool strong = false, juce::Justification j = juce::Justification::topLeft) { text(g, t, r.withHeight(z.f4 * 1.2f), z.f4, Semi, strong ? col(Role::ink) : soft(), j); };
        auto grey = [] { return mix(col(Role::bg), soft(), 0.5f); };
        auto hit = [](float t) { return std::exp(-t * 4.2f); };
        if (n == "DIRT OVER TIME") { thumb = win::picture(c, "ENV", {}, Form::Full); }
        if (thumb != nullptr) { addAndMakeVisible(*thumb); return; }
        if (n == "RUMBLE") pic = std::make_unique<Drawn>([&x, words, grey, hit](juce::Graphics& g, juce::Rectangle<float> r) {
            const float l = num(x, K(74), 0), len = 0.15f + 0.85f * num(x, K(74), 1);
            auto h = r.removeFromTop(18.0f);
            for (int i = 0; i < 2; ++i) { const auto b = r.withWidth(r.getWidth() * 0.5f).translated((float) i * r.getWidth() * 0.5f, 0.0f); blob(g, b, hit, grey());
                blob(g, b, [l, len](float t) { const float e = juce::jmin(1.0f, t * 5.0f) * (t < len ? 1.0f : std::exp(-(t - len) * 8.0f)); return l * 0.75f * e * std::abs(std::sin(t * 28.0f)); }, col(Role::kick)); }
            words(g, "THE KICK", h), words(g, "THE NEXT ONE", h.withTrimmedLeft(r.getWidth() * 0.5f)); });
        else if (n == "REVERSE BASS") pic = std::make_unique<Drawn>([&x, words, grey, hit](juce::Graphics& g, juce::Rectangle<float> r) {
            const float l = num(x, K(74), 2), s = 0.05f + 0.6f * num(x, K(74), 3); const auto cv = x.val(K(107), 1); const float e = cv == "SLOW" ? 1.0f : cv == "SOFT" ? 1.6f : cv == "SHARP" ? 2.6f : 5.0f;
            auto h = r.removeFromTop(18.0f); const float w = r.getWidth() * 0.84f; const auto b = r.withWidth(w);
            blob(g, b, hit, grey()), blob(g, r.withTrimmedLeft(w), [hit](float t) { return hit(t * 0.2f); }, grey());
            blob(g, b, [l, s, e](float t) { return t < s ? 0.0f : std::pow((t - s) / (1.0f - s), e) * l * (0.55f + 0.45f * std::abs(std::sin(t * 30.0f))); }, col(Role::kick));
            words(g, "THE KICK", h), words(g, "THE NEXT ONE", h, false, juce::Justification::topRight); });
        else if (n == "GATE") pic = std::make_unique<Drawn>([&x, words](juce::Graphics& g, juce::Rectangle<float> r) {
            const int every = juce::jmax(1, x.val(K(78), 0).fromFirstOccurrenceOf("/", false, false).getIntValue()); const float len = 0.08f + 0.9f * num(x, K(78), 1), cnt = (float) every / 4.0f;
            auto h = r.removeFromTop(18.0f); words(g, "ONE BEAT", h);
            blob(g, r, [](float t) { return std::exp(-t * 1.2f); }, mix(col(Role::bg), soft(), 0.22f));
            blob(g, r, [len, cnt](float t) { const float q = t * cnt, w = q - std::floor(q); return q < 1.0f || w < len ? std::exp(-t * 1.2f) : 0.0f; }, col(Role::kick)); });
        else if (n == "MOVE") pic = std::make_unique<Drawn>([&x, words](juce::Graphics& g, juce::Rectangle<float> r) {
            const auto v = x.val(K(77), 3);
            blob(g, r, [](float t) { return 0.95f - 0.15f * t; }, mix(col(Role::bg), soft(), 0.16f));
            juce::Path line_;
            auto f = [v](float t) -> float {
                if (v.startsWith("SLAM")) { const float a = v.contains("3/4") ? 0.75f : 0.5f; return t < 0.12f ? 1.0f : t < a ? 0.04f : 0.95f; }
                if (v.startsWith("STROKES")) { const float m = (float) v.getTrailingIntValue(), q = t * m; return std::exp(-(q - std::floor(q)) * 3.0f); }
                if (v == "3+3+2") { const float q = t * 8.0f, w = q < 3.0f ? q / 3.0f : q < 6.0f ? (q - 3.0f) / 3.0f : (q - 6.0f) / 2.0f; return std::exp(-w * 3.0f); }
                return t * t * 0.95f + 0.02f;
            };
            for (int i = 0; i <= 200; ++i) { const float t = (float) i / 200.0f, X = r.getX() + t * r.getWidth(), Y = r.getBottom() - 14.0f - f(t) * (r.getHeight() - 28.0f); if (i == 0) line_.startNewSubPath(X, Y); else line_.lineTo(X, Y); }
            g.setColour(col(Role::kick)), g.strokePath(line_, juce::PathStrokeType(3.0f));
            words(g, "DIRTY", r), words(g, "CLEAN", r.withTop(r.getBottom() - 16.0f)), words(g, "NEXT KICK", r.withTop(r.getBottom() - 16.0f), false, juce::Justification::topRight); });
        else if (n == "ATTACK FROM") pic = std::make_unique<Drawn>([&x, words, this](juce::Graphics& g, juce::Rectangle<float> r) {
            // the other kick's start, then this one: where one gives way to the other, out of 180 ms
            const int from = x.val(K(79), 0).getTrailingIntValue();
            const float at_ = juce::jlimit(0.06f, 0.94f, (float) x.val(K(79), 1).getDoubleValue() / 180.0f), X = r.getX() + r.getWidth() * at_;
            auto h = r.removeFromTop(20.0f);
            auto wave = [&](P::PicAsk a, juce::Rectangle<float> clip, juce::Colour c0) {
                const auto q = x.pic(a);
                if (q == nullptr || q->c.size() < 10 || q->peak <= 0.0f) return;
                const juce::Graphics::ScopedSaveState keep(g);
                g.reduceClipRegion(clip.getSmallestIntegerContainer());
                const int n2 = (int) q->c.size() / 5;
                blob(g, r, [&](float t) { const int i = juce::jlimit(0, n2 - 1, (int) (t * (float) n2)); return juce::jmax(-q->c[(size_t) i * 5], q->c[(size_t) i * 5 + 1]) / q->peak; }, c0);
            };
            if (from > 0) wave({ .of = P::PicAsk::Memory, .i = from - 1, .ms = 180, .n = 360, .block = nullptr }, r.withRight(X), col(Role::ink));
            wave({ .of = P::PicAsk::Memory, .i = k.kick(), .ms = 180, .n = 360, .block = nullptr }, r.withLeft(X), col(Role::kick));
            g.setColour(soft()), g.fillRect(X - 0.5f, r.getY(), 1.0f, r.getHeight());
            words(g, from > 0 ? k.called(from - 1) : juce::String(), h, true), words(g, "THIS KICK", h, false, juce::Justification::topRight); });
        else if (n == "MORPH") pic = std::make_unique<Drawn>([&x, words, this](juce::Graphics& g, juce::Rectangle<float> r) {
            const float m = num(x, K(109), 2); const int to = juce::jlimit(1, 20, x.val(K(109), 3).getTrailingIntValue());
            auto h = r.removeFromTop(20.0f); words(g, k.called(k.kick()), h, m < 0.5f), words(g, k.called(to - 1), h, m >= 0.5f, juce::Justification::topRight);
            const auto q = r.withSizeKeepingCentre(r.getWidth(), 6.0f); g.setColour(faint()), g.fillRoundedRectangle(q, 3.0f); g.setColour(col(Role::kick)), g.fillRoundedRectangle(q.withWidth(juce::jmax(6.0f, q.getWidth() * m)), 3.0f);
            g.fillEllipse(juce::Rectangle<float>(20.0f, 20.0f).withCentre({ q.getX() + q.getWidth() * m, q.getCentreY() })); });
        else if (p.one || n == "LAST CLIP" || n == "CLIP" || n == "WRECK") {
            // (the kick itself, as it is now: what one dial does to it is over the panel, and here against how it was)
            if (p.dials.size() <= 2) pic = std::make_unique<Drawn>([this, words](juce::Graphics& g, juce::Rectangle<float> r) { asItWas(g, r, words); });
        }
    }
    template <class W> void asItWas(juce::Graphics& g, juce::Rectangle<float> r, W& words)
    {
        auto h = r.removeFromTop(z.f4 * 1.4f);
        words(g, "AS IT WAS", h), words(g, "NOW", h.withTrimmedLeft(width("AS IT WAS", z.f4, Semi) + z.f4), true);
        const auto was_ = k.was().keptSound();
        const auto a0 = was_ != nullptr ? c.x.pic({ .of = P::PicAsk::Block, .ms = 500, .n = 240, .block = was_ }) : nullptr, a1 = c.x.pic({ .of = P::PicAsk::InHand, .ms = 500, .n = 240, .block = nullptr });
        const float top_ = juce::jmax(0.05f, a0 != nullptr ? a0->peak : 0.0f, a1 != nullptr ? a1->peak : 0.0f);   // (one scale for the two: louder is seen)
        auto draw = [&](std::shared_ptr<const P::Pic> q, juce::Colour c0, bool line) {
            if (q == nullptr || q->c.size() < 10) return;
            const int n = (int) q->c.size() / 5;
            auto at_ = [&](int i) { return juce::jmin(1.0f, juce::jmax(-q->c[(size_t) i * 5], q->c[(size_t) i * 5 + 1]) / top_); };
            juce::Path up, all;
            for (int i = 0; i < n; ++i) { const float X = r.getX() + r.getWidth() * (float) i / (float) (n - 1), Y = r.getCentreY() - at_(i) * r.getHeight() * 0.48f; if (i == 0) up.startNewSubPath(X, Y); else up.lineTo(X, Y); }
            all = up;
            for (int i = n - 1; i >= 0; --i) { const float X = r.getX() + r.getWidth() * (float) i / (float) (n - 1); all.lineTo(X, r.getCentreY() + at_(i) * r.getHeight() * 0.48f); }
            all.closeSubPath();
            g.setColour(c0);
            if (line) g.strokePath(all, juce::PathStrokeType(2.0f)); else g.fillPath(all);
        };
        draw(a0, mix(col(Role::bg), soft(), 0.35f), false);
        draw(a1, col(Role::kick), true);
    }

    // ---- the three EQs: the curve, its point in hand in three dials ----
    void equal()
    {
        auto v = own("EQ", { "PRE EQ", "MID EQ", "KICK EQ" }, [this] { return eqAt; }, [this](int i) { eqAt = i; juce::MessageManager::callAsync([me = juce::Component::SafePointer<KickSettings>(this)] { if (me != nullptr) me->show(KickScreen::EQ, {}); }); });
        v->says = "Before the drive, between drive and disto, or on the whole kick after the dirt.";
        auto& w = body->add<Words>(z, ValueRef(v), juce::String());
        w.spread = false;
        static const char* const SAY[3] = { "BEFORE THE DRIVE. DRAG A POINT: UP IS LOUDER, RIGHT IS HIGHER", "BETWEEN DRIVE AND DISTO. DRAG A POINT: UP IS LOUDER, RIGHT IS HIGHER", "ON THE WHOLE KICK, AFTER THE DIRT. DRAG A POINT: UP IS LOUDER" };
        RowOf q; q.w = &w, q.now = SAY[eqAt];
        rows.push_back(std::move(q));
        auto e = std::make_unique<Eq>(c, eqAt == 0 ? Eq::Pre : eqAt == 1 ? Eq::Mid : Eq::Kick, Form::Full);
        eqp = e.get();
        eqp->onTake = [this](int i) { band[eqAt] = i; bandDials(); if (getWidth() > 0) resized(); repaint(); };
        card = std::move(e);
        addAndMakeVisible(*card);
        for (int i = 0; i < eqp->bands() + (eqAt == 2 ? 1 : 0); ++i) {
            auto& b = body->add<Big>(z, juce::String(), [this, i] { if (i < eqp->bands()) eqp->take(i); band[eqAt] = i; bandDials(); resized(); repaint(); }, Big::Bare);
            b.em = z.f4, b.onPanel = true, b.setComponentID("band:" + juce::String(i));
            b.help = { bandName(i), "A click takes this point in hand.", {}, {}, {} };
            tiles.push_back(&b);
        }
        if (band[eqAt] < eqp->bands()) eqp->take(band[eqAt]);
        bandDials();
    }
    juce::String bandName(int i) const { static const char* const L[4] = { "LOW", "MID", "HIGH", "ALL" }; return eqAt == 1 ? juce::String(i + 1) : juce::String(L[juce::jlimit(0, 3, i)]); }
    Ad bandAd(int i) const { return K(eqAt == 0 ? 89 : eqAt == 1 ? 90 : 92, i + 1); }
    void bandDials()
    {
        if (at != KickScreen::EQ) return;
        const int b = band[eqAt];
        const Ad a = bandAd(b);
        const bool all = eqAt == 2 && b == 3;
        if (rounds.empty()) {
            dial({ "LEVEL", a, 0, true }), dial({ "FREQ", a, 1 }), dial({ "Q", a, 2, false, "HOW NARROW" });
            if (eqAt == 1) { type = &body->add<Words>(z, knob(c, K(91, b + 1), 0), juce::String()); type->spread = false; }
        } else {
            for (int i = 0; i < (all ? 1 : 3); ++i) rounds[(size_t) i]->turns(knob(c, a, i));
            if (type != nullptr) type->turns(knob(c, K(91, b + 1), 0));
            body->fresh();
        }
        for (int i : { 1, 2 }) rounds[(size_t) i]->setVisible(! all);
        sayBands();
    }
    void sayBands()
    {
        for (size_t i = 0; i < tiles.size(); ++i) {
            auto* b = dynamic_cast<Big*>(tiles[i]);
            if (b == nullptr) continue;
            const Ad a = bandAd((int) i);
            b->say(bandName((int) i), c.x.val(a, 0).replace(" DB", "") + " DB", eqAt == 2 && i == 3 ? juce::String() : c.x.val(a, 1));
            b->line = (int) i == band[eqAt];
        }
    }

    // ---- FX: two on the whole kick, four on one part ----
    void effects()
    {
        mid_ = false;
        static const Page* const OF[4] = { page("HIT FX"), page("PUNCH FX"), page("SUB FX"), page("GRIT FX") };
        for (int i : { 0, 1 }) {
            const int e = c.x.effect(slot(i));
            const auto* l = c.x.effects(slot(i));
            if (l == nullptr) c.x.whenListed(slot(i), 4, [me = juce::Component::SafePointer<KickSettings>(this)] { if (me != nullptr && me->at == KickScreen::FX && me->signature() != me->shape) me->show(KickScreen::FX, {}); });
            const auto n = l != nullptr && e >= 0 ? l->v[e] : juce::String("EMPTY");
            const bool there = n != "EMPTY";
            auto& b = body->add<Big>(z, juce::String(), [this, i] { fxAt = i, fxPage = 0; show(KickScreen::FX, {}); }, there ? Big::Plain : Big::Plus);
            b.onPanel = true, b.dot = there, b.line = fxAt == i, b.setComponentID("FX " + juce::String(i + 1));
            b.help = { "FX " + juce::String(i + 1), i == 0 ? "An effect on the whole kick, the first of two." : "The second one, after the first.", {}, { "CLICK", "ITS SETTINGS" }, {} };
            if (there) b.say("FX " + juce::String(i + 1), n); else b.say({}, "+ FX " + juce::String(i + 1));
            top.push_back(&b);
        }
        const Ad s = slot(fxAt);
        const auto* l = c.x.effects(s);
        const int e = c.x.effect(s);
        const bool there = l != nullptr && e >= 0 && l->v[e] != "EMPTY";
        if (there && ! fxList) {
            const auto n = l->v[e];
            static const char* const PG[4] = { "MAIN", "MORE", "MOVES", "HIGH BAND" };
            juce::StringArray pg;
            std::vector<int> of;
            for (int i = 0; i < 4; ++i) { Ad a = s; a.c = (uint8_t) i; if (i == 3 && n != "COMP") continue; bool any = false; for (int q = 0; q < 4; ++q) any = any || c.x.state(a, q) < 3; if (any) { pg.add(n == "COMP" && i > 0 ? (i == 1 ? "LOW BAND" : i == 2 ? "MID BAND" : "HIGH BAND") : juce::String(PG[i])); of.push_back(i); } }
            fxPage = juce::jlimit(0, juce::jmax(0, pg.size() - 1), fxPage);
            auto v = own("PAGE", pg, [this] { return fxPage; }, [this](int i) { fxPage = i; juce::MessageManager::callAsync([me = juce::Component::SafePointer<KickSettings>(this)] { if (me != nullptr) me->show(KickScreen::FX, {}); }); });
            auto& w = body->add<Words>(z, ValueRef(v), juce::String());
            w.spread = false;
            RowOf q; q.w = &w;
            rows.push_back(std::move(q));
            Ad a = s; a.c = (uint8_t) (of.empty() ? 0 : of[(size_t) fxPage]);
            for (int i = 0; i < 4; ++i) if (c.x.state(a, i) < 3) dial({ "", a, i });
            auto& o = body->add<Small>(z, slotOn(c, s), juce::String("SWITCH"));
            o.onPanel = true;
            endOf = &o;
            auto& ch = body->add<Big>(z, juce::String("ANOTHER EFFECT"), [this] { fxList = true; show(KickScreen::FX, {}); });
            ch.onPanel = true, ch.help = { "ANOTHER EFFECT", "All eleven, by family.", {}, {}, {} };
            ends.push_back(&ch);
            endButton("TAKE IT OUT", "The slot is empty again. UNDO brings it back.", [this, s] { const auto* l2 = c.x.effects(s); if (l2 != nullptr) { c.x.setEffect(s, l2->v.indexOf("EMPTY")); fxList = false; } });
            if (rounds.size() <= 2) { thumb = win::picture(c, "FX", s, Form::Full); if (thumb != nullptr) addAndMakeVisible(*thumb); }
        } else if (l != nullptr) {
            static const struct { const char* fam; const char* in[4]; } F[4] = { { "DIRT", { "DRIVE", "CRUNCH", "TAPE", "CLIP" } }, { "MOVEMENT", { "FLANGER", "TREMOLO", "RING MOD", nullptr } }, { "TONE", { "FILTER", "EQ", nullptr, nullptr } }, { "LEVEL", { "PUNCH", "COMP", nullptr, nullptr } } };
            juce::StringArray done;
            auto tile = [&](const juce::String& n, const char* fam) {
                const int i = l->v.indexOf(n);
                if (i < 0) return;
                done.add(n);
                auto& t = body->add<Tile>(z);
                t.name = n, t.em = z.f3, t.in = i == e;
                t.setComponentID("fx:" + n);
                t.draw = [n](juce::Graphics& g, juce::Rectangle<float> r, bool on) { fx::icon(g, r.withSizeKeepingCentre(juce::jmin(r.getWidth(), 68.0f), juce::jmin(r.getHeight(), 32.0f)), fx::kindOf(n), on ? col(Role::ink) : soft()); };
                t.help = { n, "On the whole kick, in FX " + juce::String(fxAt + 1) + ".", {}, { "CLICK", "PUT IT IN" }, {} };
                t.onClick = [this, s, i] { c.x.setEffect(s, i); fxList = false; if (! k.plays()) juce::Timer::callAfterDelay(200, [me = juce::Component::SafePointer<KickSettings>(this)] { if (me != nullptr) me->c.proc.hear(0); }); };
                heads.push_back({ fam, &t });
            };
            for (auto& f : F) for (auto* n : f.in) if (n != nullptr) tile(n, f.fam);
            for (auto& n : l->v) if (n != "EMPTY" && ! done.contains(n)) tile(n, "MORE");   // (another edition's)
            RowOf q; q.now = there ? "PICK ANOTHER ONE FOR FX " + juce::String(fxAt + 1) : "PICK ONE FOR FX " + juce::String(fxAt + 1) + ": IT GOES ON THE WHOLE KICK";
            rows.push_back(std::move(q));
            if (there) endButton("AS IT IS", "Back to its settings.", [this] { fxList = false; show(KickScreen::FX, {}); });
        }
        foot = "ON ONE PART ONLY";
        for (auto* p : OF) piece(*p);
    }

    // ---- where all stands ----
    void layRow()
    {
        if (getWidth() < 50) return;
        auto r = line(1);
        const int gap = z.gap(), rh = z.row();
        auto place = [&](juce::Component* q, int w, int h) { w = juce::jmin(w, juce::jmax(0, r.getWidth())); q->setBounds(r.getX(), r.getY() + (r.getHeight() - h) / 2, w, h); r.removeFromLeft(w + gap); };
        for (auto i = ends.rbegin(); i != ends.rend(); ++i) { const int w = (*i)->wanted(); (*i)->setBounds(r.removeFromRight(w)); r.removeFromRight((*i)->join == 2 ? 2 : gap); }
        if (endOf != nullptr) { const int w = endOf->wanted(); endOf->setBounds(r.removeFromRight(w)); r.removeFromRight(gap); }
        if (back != nullptr) { place(back, back->wanted(), z.b); nameAt = r.withWidth(juce::roundToInt(width(name, z.f2, Bold)) + 2); r.removeFromLeft(nameAt.getWidth() + gap); }
        for (auto* t : top) place(t, t->wanted(), z.b);
        if (mid_) { nameAt = r.withWidth(juce::roundToInt(width(sentence, z.f4, Semi)) + 2); r.removeFromLeft(nameAt.getWidth() + gap); for (auto* m : mini) place(m, wantedOf(*m), z.b); }
        // (a button with its list keeps its place; the words take what is left, and ALL where they don't all go in)
        int kept_ = 0;
        for (auto& q : rows) if (dynamic_cast<Small*>(q.w) != nullptr) kept_ += wantedOf(*q.w) + gap;
        for (auto& q : rows) {
            if (q.w != nullptr && dynamic_cast<Small*>(q.w) == nullptr) { const auto was_ = r; r.removeFromRight(kept_); const int x = r.getX(); place(q.w, wantedOf(*q.w), rh); const int used = r.getX() - x; r = was_.withTrimmedLeft(juce::jmin(was_.getWidth(), used)); continue; }
            if (q.w != nullptr) kept_ -= wantedOf(*q.w) + gap, place(q.w, wantedOf(*q.w), dynamic_cast<Small*>(q.w) != nullptr ? z.b : rh);
        }
        // (one sentence after them: the last row's that says something, if it goes in whole)
        sayAt = r.withTrimmedLeft(juce::roundToInt(z.f4 * 0.3f));
    }
    void layFoot()
    {
        if (getWidth() < 50) return;
        auto r = line(2);
        if (black != nullptr) { const int w = black->wanted(); black->setBounds(r.removeFromRight(w)); r.removeFromRight(z.gap()); }
        footAt = {};
        if (at == KickScreen::FX) { footAt = r.withWidth(juce::roundToInt(width(foot, z.f4, Semi)) + 2); r.removeFromLeft(footAt.getWidth() + z.gap()); }
        int need = -z.gap();
        std::vector<Big*> all;
        for (auto& f : feet) if (std::find(upper.begin(), upper.end(), f.b) == upper.end()) all.push_back(f.b);
        for (auto* b : all) need += b->wanted() + z.gap();
        if (need > r.getWidth()) { for (auto* b : all) if (b->kind == Big::Plus && b->after.isNotEmpty()) b->say({}, b->words[0]); }   // (no room: their names alone)
        for (auto* b : all) { const int w = juce::jmin(b->wanted(), juce::jmax(10, r.getWidth())); b->setBounds(r.removeFromLeft(w)); r.removeFromLeft(z.gap()); }
        if (all.empty() && at != KickScreen::FX) footAt = r;
    }
    void resized() override
    {
        if (getWidth() < 50) return;
        const auto h = line(0);
        close->setBounds(h.withTrimmedLeft(h.getWidth() - close->wanted()));
        tabs->setBounds(h.withWidth(juce::jmin(tabs->wanted(), h.getWidth() - close->getWidth() - z.g)));
        layRow(), layFoot();
        const auto m = middle(true, true);
        if (at == KickScreen::EQ) { layEq(middle(true, false)); return; }
        if (! heads.empty()) { layTiles(m); return; }
        const int n = 4, dh = juce::jmin(m.getHeight(), rounds.empty() ? m.getHeight() : rounds[0]->wantedHeight());
        auto col_ = [&](int a, int b) { return juce::Rectangle<int>(m.getX() + a * m.getWidth() / n, m.getY(), (b - a) * m.getWidth() / n, m.getHeight()); };
        int i = 0;
        for (auto* d : rounds) { if (i >= 4) break; d->setBounds(col_(i, i + 1).withSizeKeepingCentre(m.getWidth() / n, dh)); ++i; }
        if (at == MORE && sub.isEmpty()) {
            for (int j = 0; j < 4; ++j) m3[j]->setBounds(0, 0, m3[j]->wanted(), z.b);
            auto a = col_(1, 2); const int w = m3[0]->getWidth() + 2 + m3[1]->getWidth(), y = m.getCentreY() - z.b;
            m3[0]->setTopLeftPosition(a.getCentreX() - w / 2, y), m3[1]->setTopLeftPosition(m3[0]->getRight() + 2, y);
            m3[2]->setTopLeftPosition(col_(2, 3).getCentreX() - m3[2]->getWidth() / 2, y), m3[3]->setTopLeftPosition(juce::jmin(col_(3, 4).getCentreX() - m3[3]->getWidth() / 2, m.getRight() - m3[3]->getWidth()), y);
        }
        const auto rest = col_(i, 4).reduced(juce::roundToInt(z.g * 0.3f), 0);
        if (pic != nullptr) { const bool tw = at == VOLUME && sub.isEmpty(); pic->setBounds(tw ? col_(juce::jmax(i, 3), 4) : rest); pic->setVisible((tw ? 4 - i : rest.getWidth()) > 0); }
        if (thumb != nullptr) thumb->setBounds(rest);
    }
    void layEq(juce::Rectangle<int> m)
    {
        auto l = m.removeFromLeft(juce::roundToInt((float) m.getWidth() * 0.585f));
        card->setBounds(l);
        m.removeFromLeft(z.g);
        eqHead = m.removeFromTop(z.row());
        if (type != nullptr) { const int w = juce::jmin(type->wanted(), m.getWidth() * 2 / 3); type->setBounds(eqHead.withTrimmedLeft(eqHead.getWidth() - w)); }
        auto f = m.removeFromBottom(juce::roundToInt(z.f4 * 1.9f));
        const int n = juce::jmax(1, (int) tiles.size());
        for (int i = 0; i < n && i < (int) tiles.size(); ++i) tiles[(size_t) i]->setBounds(f.getX() + i * f.getWidth() / n, f.getY(), (i + 1) * f.getWidth() / n - i * f.getWidth() / n, f.getHeight());
        const int dh = rounds.empty() ? 0 : juce::jmin(m.getHeight(), rounds[0]->wantedHeight());
        for (int i = 0; i < (int) rounds.size(); ++i) rounds[(size_t) i]->setBounds(m.getX() + i * m.getWidth() / 3, m.getCentreY() - dh / 2, m.getWidth() / 3, dh);
    }
    void layTiles(juce::Rectangle<int> m)
    {
        // seven a row; a family's name over its first
        const int per = 7, g = juce::roundToInt(z.g * 0.5f), rowsN = ((int) heads.size() + per - 1) / per, lab = juce::roundToInt(z.f4 * 1.35f);
        const int th = juce::jmin(juce::roundToInt((float) z.b * 1.75f), (m.getHeight() - rowsN * lab - (rowsN - 1) * g / 2) / juce::jmax(1, rowsN));
        labels.clear();
        for (int i = 0; i < (int) heads.size(); ++i) {
            const int x = i % per, y = i / per, w = (m.getWidth() + g) / per - g;
            const juce::Rectangle<int> r(m.getX() + x * (w + g), m.getY() + y * (th + lab + g / 2) + lab, w, th);
            heads[(size_t) i].t->setBounds(r);
            heads[(size_t) i].t->resized();
            if (i == 0 || x == 0 || juce::String(heads[(size_t) i].fam) != heads[(size_t) i - 1].fam) labels.push_back({ heads[(size_t) i].fam, r.withY(r.getY() - lab).withHeight(lab) });
        }
    }
    void face(juce::Graphics& g) override
    {
        if (back != nullptr) text(g, name, nameAt.toFloat(), z.f2, Bold, Role::ink);
        else if (mid_) says(g, sentence, nameAt.toFloat(), z);
        juce::String s;
        for (auto& q : rows) if (q.now.isNotEmpty()) s = q.now;
        if (at != KickScreen::EQ && at != KickScreen::FX && ! rounds.empty()) {   // (what is turned here isn't heard: why, in the sentence's place)
            bool none = true;
            juce::String why;
            for (auto* d : rounds) if (const auto& v = d->v; v) { const int st = v->state(); none = none && st == 1; if (st == 1 && why.isEmpty()) why = v->why(); }
            if (none && why.isNotEmpty()) s = why.toUpperCase();
        }
        if (k.was().isBefore()) s = "YOU HEAR BEFORE. TURN ANYTHING: AFTER";
        if (s.isNotEmpty()) for (const auto& t : { s, s.upToFirstOccurrenceOf(". ", false, false), s.upToFirstOccurrenceOf(",", false, false) }) if (width(t, z.f4, Semi) <= (float) sayAt.getWidth()) { says(g, t, sayAt.toFloat(), z); break; }
        if (! footAt.isEmpty()) {
            auto t = foot;
            if (sub == "MOVE") { const auto v = c.x.val(K(77), 3); t = v + ": " + saidOf(&MOVES, v); }
            if (at == SUB && sub.isEmpty()) t = {};
            says(g, t, footAt.toFloat(), z);
        }
        for (auto& [t, r] : labels) if (! heads.empty()) says(g, t, r.toFloat(), z);
        if (at == KickScreen::EQ) {
            const auto n = bandName(band[eqAt]), t = eqAt == 1 ? "POINT " + n : n;
            text(g, t, eqHead.toFloat(), z.f2, Bold, Role::ink);
            if (eqAt != 1) says(g, eqAt == 2 && band[2] == 3 ? "THE WHOLE KICK" : "THE POINT IN HAND", eqHead.toFloat().withTrimmedLeft(width(t, z.f2, Bold) + z.f4), z);
        }
        if (at == MORE && sub.isEmpty()) {
            auto under_ = [&](juce::Rectangle<int> b, const juce::String& a, const juce::String& d) { const auto q = juce::Rectangle<float>((float) b.getCentreX() - 200.0f, (float) b.getBottom() + z.f4 * 0.6f, 400.0f, z.f4 * 1.25f); says(g, a, q, z, juce::Justification::centred); says(g, d, q.translated(0.0f, z.f4 * 1.25f), z, juce::Justification::centred); };
            under_(m3[0]->getBounds().getUnion(m3[1]->getBounds()), "AS YOU TOOK IT,", "OR AS IT IS NOW");
            under_(m3[2]->getBounds(), "THE KICK THE DICE", "GAVE BEFORE");
            under_(m3[3]->getBounds(), "A FILE OF IT,", "FOR YOUR OTHER PROJECTS");
        }
    }
    bool up() override                               // ESC: a piece's page first
    {
        if (at == KickScreen::FX && fxList && c.x.effect(slot(fxAt)) > 0) { fxList = false; show(at, {}); return true; }
        if (sub.isEmpty() || back == nullptr) return false;
        const auto f = back->onClick; f();
        return true;
    }
    Board& parts() { return *body; }
    juce::String sub;
    int at = 0;
private:
    KickScreen& k;
    struct RowOf { juce::Component* w = nullptr; std::function<juce::String()> say; juce::String now; };
    struct Foot { Big* b; std::function<void()> say; };
    struct Fam { const char* fam; Tile* t; };
    Heads* tabs;
    std::unique_ptr<Board> body;
    std::vector<RowOf> rows;
    std::vector<Foot> feet;
    std::vector<Round*> rounds;
    std::vector<Big*> ends, top, upper;
    std::vector<juce::Component*> mini;
    std::vector<juce::Component*> tiles;
    std::vector<Fam> heads;
    std::vector<std::pair<juce::String, juce::Rectangle<int>>> labels;
    Big *back = nullptr, *black = nullptr, *m3[4] {};
    Small* endOf = nullptr;
    Words* type = nullptr;
    std::unique_ptr<juce::Component> pic, card, thumb;
    std::vector<std::unique_ptr<Board>> dead;
    std::vector<std::unique_ptr<juce::Component>> old;
    Eq* eqp = nullptr;
    juce::Rectangle<int> nameAt, sayAt, footAt, eqHead;
    juce::String name, sentence, foot, shape;
    bool mid_ = false, fxList = false;
    int eqAt = 0, band[3] {}, fxAt = 0, fxPage = 0, first = -1;
    double settle = 0.0;
    std::map<uint64_t, juce::String> was;
};
std::unique_ptr<Sheet> kickSettings(KickScreen& s, const juce::String& p) { return std::make_unique<KickSettings>(s, p); }
} // namespace win::clear
