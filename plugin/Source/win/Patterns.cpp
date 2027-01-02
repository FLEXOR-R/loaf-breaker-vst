// Patterns.h says what this is
#include "Patterns.h"
#include "TopBar.h"
#include "../Library.h"

namespace win
{
using P = LoafBreakerProcessor;
static double nowMs() { return juce::Time::getMillisecondCounterHiRes(); }
static juce::String P_(int p) { return "P" + juce::String(p + 1); }
static struct { juce::MemoryBlock b; juce::String name; } patClip;   // (COPY of a pattern: for every window of this process)

// ---- a pattern's tile ----
class Patterns::Tile : public Touch, public Target
{
public:
    Tile(Ctx& cc, Patterns& pp, int i) : Touch(cc), all(pp), index(i)
    {
        setName("pattern");
        onClick = [this] { all.go(p()); };
        cargo = [this] {
            Cargo k;
            k.kind = Cargo::Pattern, k.index = p(), k.name = P_(p());
            return k;
        };
        acts = [this] { return all.menu(p()); };
        addChildComponent(bar);
        bar.setName("pattern's place");
        bar.draw = [](juce::Graphics& g, juce::Rectangle<float> r) { g.setColour(col(Role::accent)); g.fillRect(r); };
    }
    Patterns& all;
    int index;
    bool aim = false, wait = false;
    Overlay bar;                         // where the one that plays is
    int p() const { return all.first + index; }
    const uint8_t* pic() const { return c.x.pats[p()]; }
    bool written() const { return all.written(p()); }
    uint64_t seen = 0;
    void look()                          // painted again only if what it shows moved
    {
        if (index >= all.count) return;  // (eight in sight: on the last page the other eight are no pattern's. 29 Dec 2026)
        uint64_t h = 1469598103934665603ull;
        auto add = [&](const uint8_t* q, int n) { for (int i = 0; i < n; ++i) h = (h ^ q[i]) * 1099511628211ull; };
        add(pic(), 40), add(c.x.owns[p()], 3);
        const uint8_t s[4] = { (uint8_t) p(), (uint8_t) (c.x.seq.pat == p()), (uint8_t) (all.asked() == p() ? 1 + all.blink : 0), (uint8_t) aim };
        add(s, 4);
        if (h != seen) { seen = h; repaint(); }
    }
    juce::Rectangle<int> track() const { return { 4, getHeight() - 4, getWidth() - 8, 2 }; }
    void paint(juce::Graphics& g) override
    {
        painted(*this);
        const auto r = getLocalBounds().toFloat();
        const bool cur = c.x.seq.pat == p(), next = all.asked() == p() && ! cur, wr = written();
        box(g, r, cur ? Role::raised : wr || over ? Role::field : Role::card, cur ? Role::accent : next ? (all.blink ? Role::accent : Role::faint) : aim ? Role::value : wr ? Role::line : Role::N, 3.0f, cur || aim ? 2.0f : 1.0f, next || (aim && ! cur));
        const bool low = getHeight() < 30;
        // (sixteen in a narrow window: the name keeps clear of the marks at its right; 29 Dec 2026)
        const bool slim = r.getWidth() < 38.0f, marked = c.x.owns[p()][0] || c.x.owns[p()][1] || c.x.owns[p()][2];
        const auto nr = slim && marked ? r.withTrimmedRight(7.0f).withTrimmedLeft(cur ? 2.0f : 0.0f) : r;
        text(g, P_(p()), wr ? nr.withHeight(low ? 15.0f : 21.0f) : nr, slim && marked && r.getWidth() < 34.0f ? 13.0f : 14.0f, Bold, cur ? win::onto(col(Role::accent), col(Role::raised)) : col(wr ? Role::ink : Role::dim), juce::Justification::centred);
        if (wr) {                        // its first bar: the kick's hits, the snare's under them
            const float mx = std::round((r.getWidth() - 30.0f) * 0.5f), my = r.getBottom() - (low ? 10.0f : 12.0f);
            const int k = pic()[4] | pic()[5] << 8, s = pic()[12] | pic()[13] << 8;
            for (int i = 0; i < 16; ++i) {
                const float x = mx + std::round((float) i * 28.0f / 15.0f);
                g.setColour(mix(col(Role::panel), col(Role::ink), 0.26f));
                g.fillRect(x, my + 5.0f, 1.0f, 1.0f);
                if (k >> i & 1) { g.setColour(col(Role::kick)); g.fillRect(x, my, 2.0f, 3.0f); }
                if (s >> i & 1) { g.setColour(col(Role::snare)); g.fillRect(x, my + 3.0f, 2.0f, 3.0f); }
            }
        }
        if (cur) { g.setColour(col(Role::faint)); g.fillRect(track()); }
        // what it brings with it: its kick, its break, its BRK SEQ
        float y = low ? 3.0f : 5.0f;     // (over the picture's first row, not on it)
        static const Role R3[3] = { Role::kick, Role::brk, Role::hit };
        for (int i = 0; i < 3; ++i) if (c.x.owns[p()][i]) { mark(g, { r.getRight() - 7.0f, y, 3.0f, low ? 2.0f : 3.0f }, col(R3[i])); y += low ? 3.0f : 4.0f; }
        if (ringed()) ring(g, r);
    }
    Help helpNow() override { return all.help(p()); }
    bool takes(const Cargo& k, juce::Point<int>) override { return all.takes(p(), k); }
    juce::String would(const Cargo& k, juce::Point<int>) override { return all.would(p(), k); }
    void aimed(const Cargo* k, juce::Point<int>) override { if (aim != (k != nullptr)) { aim = k != nullptr; look(); } }
    void given(const Cargo& k, juce::Point<int>) override { aimed(nullptr, {}); all.given(p(), k); }
};
// what a pattern says, what it takes (wherever it is drawn: the clear window's row too, 2 Jan 2027)
bool Patterns::written(int p) const { return XModel::written(c.x.pats[p]) || c.x.owns[p][0] || c.x.owns[p][1] || c.x.owns[p][2]; }
juce::String Patterns::copied() { return patClip.b.isEmpty() ? juce::String() : patClip.name; }
Help Patterns::help(int p)
{
    Help h;
    h.name = "PATTERN " + juce::String(p + 1);
    const auto b = brings(p);
    h.value = written(p) ? b : juce::String("EMPTY");
    h.sentence = c.x.seq.pat == p ? "It is the one in hand." : c.x.beat.playing ? "A click: it plays from the loop's end." : "A click: it is in hand.";
    h.key = { "CARRY", "A COPY, OR INTO THE CHAIN", "RIGHT CLICK", "COPY, PASTE, CLEAR" };
    return h;
}
MenuAsk Patterns::menu(int q)
{
    MenuAsk a;
    auto& t = *this;
    a.title = P_(q);
    a.head = { { .text = "COPY", .act = [&t, q] { t.copy(q); } }, { .text = "PASTE", .act = [&t, q] { t.paste(q); }, .dim = patClip.b.isEmpty(), .why = "NO PATTERN IS COPIED YET" }, { .text = "CLEAR", .act = [&t, q] { t.clear(q); } } };
    a.items.push_back({ .text = "INTO CHAIN C" + juce::String(t.ch + 1), .act = [&t, q] { t.link(8, q); } });
    auto branch = [&](const char* n, int what, const juce::StringArray& v, const std::function<int(int)>& code) {
        Item i { .text = n, .right = c.x.owns[q][what] == 0 ? juce::String("SAME") : what == 0 ? t.kickName(c.x.owns[q][0]) : what == 1 ? t.breakName(c.x.owns[q][1]) : t.seqName(c.x.owns[q][2]) };
        for (int k = 0; k < v.size(); ++k) i.sub.push_back({ .text = v[k], .act = [&t, q, what, x = code(k)] { t.own(q, what, x); }, .on = code(k) == c.x.owns[q][what] });
        i.rule = what == 0;
        a.items.push_back(std::move(i));
    };
    branch("ITS KICK", 0, t.kicks(), [](int k) { return k; });
    branch("ITS BREAK", 1, t.breaks(), [](int k) { return k; });
    branch("ITS BRK SEQ", 2, t.seqs(), [](int k) { return k == 1 ? 255 : k == 0 ? 0 : k - 1; });
    return a;
}
bool Patterns::takes(int p, const Cargo& k) const
{
    if (k.kind == Cargo::Pattern) return k.from == Cargo::Here ? k.index != p : k.block != nullptr;
    if (k.kind == Cargo::Link) return true;
    return k.from == Cargo::Here ? (k.kind == Cargo::Kick || k.kind == Cargo::Break || k.kind == Cargo::BrkSeq) && k.index >= 0 : k.kind == Cargo::Break && k.index >= 0;
}
juce::String Patterns::would(int p, const Cargo& k) const
{
    const auto me = P_(p);
    if (k.kind == Cargo::Pattern) return "Let go: " + k.name + " is copied to " + me + (written(p) ? ", in place of what is there." : ".");
    if (k.kind == Cargo::Link) return "Let go: the chain has " + me + " there.";
    return "Let go: " + me + " brings " + k.name + " with it.";
}
void Patterns::given(int q, const Cargo& k)
{
    if (k.kind == Cargo::Pattern && k.from == Cargo::Here) onto(k.index, q);
    else if (k.kind == Cargo::Pattern) { const auto b = k.block; if (c.proc.hand(k.name + " IN " + P_(q), [&](Core& x) { return x.patPut(q, static_cast<const uint8_t*>(b->getData())) != 0; })) c.go.say(k.name + " IS IN " + P_(q), Tone::Good); }
    else if (k.kind == Cargo::Link) { unlink(k.index); link(k.index, q); }
    else own(q, k.kind == Cargo::Kick ? 0 : k.kind == Cargo::Break ? 1 : 2, k.index + 1);
}

// ---- a place of the chain: a pattern a hand put, then all that is AUTO as one, or a + ----
class Patterns::Place : public Touch, public Target
{
public:
    enum Kind : uint8_t { None, Written, Auto, Plus, Empty } kind = None;
    Place(Ctx& cc, Patterns& pp, int i) : Touch(cc), all(pp), index(i)
    {
        setName("chain place");
        onClick = [this] { if (kind == Written) all.go(all.byHand()[(size_t) index]); else all.link(8, all.inHand()); };
        cargo = [this] { Cargo k; if (kind == Written) { k.kind = Cargo::Link, k.index = index, k.name = P_(all.byHand()[(size_t) index]); } return k; };
        acts = [this] { return menu(); };
    }
    Patterns& all;
    int index;
    bool aim = false, on = false;        // (on: it plays)
    juce::String t;
    void is(Kind k, const juce::String& s, bool plays) { if (k == kind && s == t && plays == on) return; kind = k, t = s, on = plays; repaint(); }
    void paint(juce::Graphics& g) override
    {
        painted(*this);
        const auto r = getLocalBounds().toFloat();
        if (kind == Empty) { box(g, r, over ? Role::field : Role::well, aim ? Role::value : Role::faint, 3.0f, aim ? 2.0f : 1.0f, true); text(g, fit({ "DRAG PATTERNS HERE", "DRAG THEM HERE", "DRAG HERE" }, r.getWidth() - 8.0f, 13.0f), r, 13.0f, Semi, Role::mid, juce::Justification::centred); return; }
        const bool small = r.getWidth() < 24.0f;
        if (on && small) { box(g, r, Role::raised, Role::line); g.setColour(col(Role::accent)); g.fillRect(r.withTop(r.getBottom() - 2.0f)); }   // (a chain of eight: "16" stood on its own ring; 29 Dec 2026)
        else box(g, r, on ? Role::raised : Role::field, on ? Role::accent : aim ? Role::value : kind == Written ? Role::line : Role::dim, 3.0f, (on || aim) && ! small ? 2.0f : 1.0f, kind != Written && ! on);
        const auto ink = kind == Written ? over ? Role::value : Role::ink : Role::mid;
        if (kind == Plus) icon(g, Icon::plus, iconIn(Icon::plus, r), col(ink)); else text(g, t, r, small && t.length() > 1 ? 13.0f : 14.0f, Bold, ink, juce::Justification::centred);
        if (ringed()) ring(g, r);
    }
    Help helpNow() override
    {
        Help h;
        h.name = "CHAIN C" + juce::String(all.ch + 1) + (kind == Written ? ", PLACE " + juce::String(index + 1) : juce::String());
        const int n = (int) all.byHand().size();
        if (kind == Written) { h.value = P_(all.byHand()[(size_t) index]) + (on ? ", IT PLAYS" : ""); h.sentence = "A click goes to it; a pattern let go here takes its place."; h.key = { "CARRY", "ELSEWHERE", "RIGHT CLICK", "TAKE IT OUT" }; }
        else if (kind == Auto) { h.value = "AUTO"; h.sentence = n < 3 ? "A chain plays with 4 or 8 patterns: the window plays yours again until there are four." : "A chain plays with 4 or 8 patterns: the last one again until then. The next one you put takes its place."; }
        else if (kind == Plus) h.sentence = "A fifth: the chain has eight places then, the last one again until you fill them.";
        else h.sentence = "Pull patterns here, or click: the one in hand begins the chain.";
        return h;
    }
    MenuAsk menu()
    {
        MenuAsk a;
        auto& t0 = all;
        const int i = index;
        if (kind == Written) {
            a.title = "PLACE " + juce::String(i + 1);
            a.items.push_back({ .text = "TAKE IT OUT", .act = [&t0, i] { t0.unlink(i); } });
            a.items.push_back({ .text = P_(t0.inHand()) + " IN ITS PLACE", .act = [&t0, i] { t0.link(i, t0.inHand()); } });
        }
        a.items.push_back({ .text = P_(t0.inHand()) + " AT THE END", .act = [&t0] { t0.link(8, t0.inHand()); }, .dim = t0.byHand().size() > 7, .why = "THE CHAIN IS FULL: EIGHT PATTERNS" });
        a.items.push_back({ .text = "EMPTY THE CHAIN", .act = [&t0] { t0.emptyChain(); }, .dim = t0.byHand().empty(), .why = "IT IS EMPTY", .rule = true });
        return a;
    }
    bool takes(const Cargo& k, juce::Point<int>) override { return (k.kind == Cargo::Pattern && k.from == Cargo::Here) || k.kind == Cargo::Link; }
    juce::String would(const Cargo& k, juce::Point<int>) override { return kind == Written ? "Let go: " + k.name + " plays here, in place of " + P_(all.byHand()[(size_t) index]) + "." : "Let go: " + k.name + " plays after the others."; }
    void aimed(const Cargo* k, juce::Point<int>) override { if (aim != (k != nullptr)) { aim = k != nullptr; repaint(); } }
    void given(const Cargo& k, juce::Point<int>) override
    {
        aimed(nullptr, {});
        all.placed(kind == Written ? index : 8, k);
    }
};
// MOTION's field: its line drawn between its name and its value
class Patterns::Motion : public Pick
{
public:
    using Pick::Pick;
    void paint(juce::Graphics& g) override
    {
        Pick::paint(g);
        const auto& v = c.x.page[2];
        const float a = 8.0f + width("MOTION", 13.0f, Semi) + 5.0f, b = (float) getWidth() - 8.0f - 11.0f - width(now.text, size, Bold) - 5.0f;
        if (b - a < 8.0f) return;
        const float y = 5.0f, h = (float) getHeight() - 10.0f;
        juce::Path p;
        bool any = false;
        const int n = juce::jlimit(1, 64, v.mo_len > 0 ? v.mo_len : 32);
        if (v.mo_cur != 0)
            for (int l = 0; l < 4 && ! any; ++l)
                for (int i = 0; i < n; ++i)
                    if (v.mo_v[l][i] != 255) { const juce::Point<float> q(a + (b - a) * (float) i / (float) juce::jmax(1, n - 1), y + h * (1.0f - (float) v.mo_v[l][i] / 200.0f)); if (any) p.lineTo(q.x, juce::jlimit(y, y + h, q.y)); else p.startNewSubPath(q.x, juce::jlimit(y, y + h, q.y)); any = true; }
        if (! any) { p.startNewSubPath(a, y + h * 0.5f); p.lineTo(b, y + h * 0.5f); }
        g.setColour(col(any ? Role::ink : Role::faint));
        g.strokePath(p, juce::PathStrokeType(1.5f));
    }
};

// ---- names ----
juce::StringArray Patterns::kicks() { if (kickNames.isEmpty()) named({}); juce::StringArray a { "SAME" }; for (int i = 1; i <= 20; ++i) a.add(kickName(i)); return a; }
juce::StringArray Patterns::breaks() { juce::StringArray a { "SAME" }; for (auto& b : c.proc.breaks()) a.add(b.name); return a; }
juce::StringArray Patterns::seqs() { juce::StringArray a { "SAME", "THE BREAK" }; a.addArray(seqNames); return a; }
juce::String Patterns::kickName(int v) { const auto n = kickNames[v - 1]; return juce::String(v) + (n.isNotEmpty() ? " " + n : juce::String()); }
juce::String Patterns::breakName(int v) { if (brkNames.size() < 2) brkNames = breaks(); return brkNames[v]; }
juce::String Patterns::seqName(int v) { return v == 255 ? juce::String("THE BREAK") : seqNames[v - 1]; }
juce::String Patterns::brings(int p)
{
    const auto* o = c.x.owns[p];
    juce::StringArray a;
    if (o[0]) a.add("KICK " + juce::String((int) o[0]));
    if (o[1]) a.add(breakName(o[1]));
    if (o[2]) a.add(seqName(o[2]));
    return a.isEmpty() ? juce::String("WHAT PLAYS GOES ON") : a.joinIntoString(", ");
}
// the kicks' names, and once BRK SEQ's, asked to the core that isn't heard
static void readNames(P& p, juce::StringArray& kicks, juce::StringArray& seqs);
juce::StringArray kicksNamed(P& p)
{
    juce::StringArray kicks, none { "-" };
    readNames(p, kicks, none);
    return kicks;
}
static void readNames(P& p, juce::StringArray& kicks, juce::StringArray& seqs)
{
    p.silent(false, [&](Core& k) {
        char t[32] {};
        if (k.kickSize != nullptr && k.kickRead != nullptr && k.kickName != nullptr) {
            std::vector<uint8_t> b(k.kickSize());
            juce::StringArray a;
            for (int i = 0; i < 20; ++i) { t[0] = 0; a.add(k.kickRead(nullptr, 0, i, b.data()) && k.kickName(b.data(), t, sizeof t) ? juce::String(t) : juce::String()); if (const auto own = p.library->nameOf(LibSound::Kick, i); own.isNotEmpty()) a.set(i, own); }
            kicks = a;
        }
        if (seqs.isEmpty() && k.patSize != nullptr && k.patOwn != nullptr) {
            std::vector<uint8_t> b(k.patSize());
            lb_patinfo_t o;
            for (int v = 1; v < 255 && k.patOwn(63, 2, v); ++v) seqs.add(k.patRead(nullptr, 0, 63, b.data()) && k.patInfo(b.data(), &o) ? juce::String(o.bseqname) : juce::String(v));
        }
    });
}

// ---- the whole ----
Patterns::Patterns(Ctx& cc) : c(cc), board(cc, *this, P::PcSeq | P::PcBeat | P::PcPats | P::PcOwns | P::PcChains | P::PcModel | P::PcHist | P::PcTwenty | P::PcView << 2)
{
    setName("patterns");
    c.proc.library->addChangeListener(this);
    readNames(c.proc, kickNames, seqNames);
    kickOf = c.x.m.kpre;
    for (int i = 0; i < 16; ++i) { tiles.push_back(std::make_unique<Tile>(c, *this, i)); addAndMakeVisible(*tiles.back()); }
    for (int i = 0; i < 9; ++i) { places.push_back(std::make_unique<Place>(c, *this, i)); addChildComponent(*places.back()); }
    auto pg = win::own("PATTERNS IN SIGHT", { "1-16", "17-32", "33-48", "49-64" }, [this] { return first / count; }, [this](int i) { first = i * count; show(); });
    pg->says = "Sixty-four patterns, a page at a time.";
    pages = &board.add<Pick>(pg, Pick::Boxed), pages->names = { "" }, pages->size = 14.0f;
    auto field = [&](const char* n, int what, std::function<juce::StringArray()> list, std::function<int(int)> code, std::function<int(int)> back) -> Pick* {
        auto o = win::own(n, list(), [this, what, back] { return back(c.x.owns[c.x.seq.pat & 63][what]); }, [this, what, code](int i) { own(c.x.seq.pat & 63, what, code(i)); }, 0);
        o->says = what == 0 ? "The kick this pattern brings as it begins. SAME: the one that plays goes on." : what == 1 ? "The break it brings, from its first step. SAME: the one that plays goes on." : "The BRK SEQ it brings. SAME: what plays goes on; THE BREAK: none.";
        auto& p = board.add<Pick>(o, Pick::Boxed);
        p.names = { n };
        p.size = 14.0f;
        p.open = [this, o, list](Pick& k) { readNames(c.proc, kickNames, seqNames); brkNames = breaks(); o->values = list(); Menu::open(k, Control::values(k, k.v), &c.help); };
        return &p;
    };
    auto same = [](int i) { return i; };
    kick = field("KICK", 0, [this] { return kicks(); }, same, same);
    brk = field("BREAK", 1, [this] { return breaks(); }, same, same);
    seq = field("BRK SEQ", 2, [this] { return seqs(); }, [](int i) { return i == 1 ? 255 : i == 0 ? 0 : i - 1; }, [](int v) { return v == 0 ? 0 : v == 255 ? 1 : v + 1; });
    seq->names = { "BRK SEQ", "SEQ" };
    auto st = win::own("BREAK STEPS", { "AS RECORDED", "YOURS" }, [this] { for (auto& b : c.x.seq.brk) if (b[0] != 1 || b[1] || (b[2] & 7)) return 1; return 0; },
                       [this](int i) { if (i == 0) c.proc.step(12, 0, 0, 0, 0); else c.go.say("WRITE ON THE BREAK'S LANE: IT IS YOURS THEN"); }, 0);
    st->says = "The break as it was recorded, or in the order you wrote on its lane.";
    steps = &board.add<Pick>(st, Pick::Boxed);
    auto mo = win::own("MOTION", { "OFF", "M1", "M2", "M3", "M4", "M1+M2", "M3+M4", "M1>M4", "M5", "M6", "M7", "M8", "M5+M6", "M7+M8", "M5>M8" }, nullptr, nullptr, 0);
    mo->get = [this, m = mo.get()] { return juce::jmax(0, m->values.indexOf(juce::String(c.x.page[2].mo_kindname))); };
    mo->to = [this, m = mo.get()](int i) { const int d = i - m->get(); if (d == 0) return; c.proc.viewEdit(3, 2, d, 0, 0); c.proc.editName(P_(c.x.seq.pat) + "'S MOTION"); };
    mo->says = "The movement of the knobs this pattern plays.";
    motion = &board.add<Motion>(mo, Pick::Boxed);
    motion->size = 14.0f, steps->size = 14.0f;
    juce::StringArray cn;
    for (int i = 1; i <= 8; ++i) cn.add("C" + juce::String(i));
    auto co = win::own("CHAIN", cn, [this] { return ch; }, [this](int i) { ch = i; show(); });
    co->says = "Eight chains, each up to eight patterns, played one after the other.";
    chainP = &board.add<Pick>(co, Pick::Boxed), chainP->size = 14.0f, chainP->names = { "CHAIN", "" };
    juce::StringArray tn { "LOOP" };
    auto to = win::own("THEN", tn, [this] { return juce::jlimit(0, 11, (int) c.x.chains.then[ch]); }, [this](int i) { c.proc.hand("CHAIN'S END", [&](Core& k) { return k.chainDo(2, ch, 0, i) != 0; }); });
    to->says = "After its last pattern: LOOP begins it again; NEXT goes on to the chain after it, X2 after two times; DROP by a drop; STOP ends it.";
    then = &board.add<Pick>(to, Pick::Boxed), then->size = 14.0f;
    then->open = [this, to](Pick& k) { thenNames(*to); Menu::open(k, Control::values(k, k.v), &c.help); };
    auto btn = [&](Button& b, const char* s) { b.size = 13.0f; b.help.sentence = s; return &b; };
    copyB = btn(board.add<Button>("COPY", [this] { copy(inHand()); }), "The pattern in hand, all of it.");
    pasteB = btn(board.add<Button>("PASTE", [this] { paste(inHand()); }), "In place of the pattern in hand; heard from its next step.");
    audio = btn(board.add<Button>(Icon::grip, juce::String("AUDIO"), std::function<void()>()), "The pattern as a loop: pull it into the DAW, or a folder.");
    midi = btn(board.add<Button>(Icon::grip, juce::String("MIDI"), std::function<void()>()), "The pattern's notes: pull them into the DAW, or a folder.");
    for (auto* b : { audio, midi }) {
        b->signColour = Role::dim;
        b->onClick = [this] { c.go.say("PULL IT OUT OF THE WINDOW, INTO THE DAW OR A FOLDER"); };
        b->cargo = [this, m = b == midi] { Cargo k; if (files) { k.kind = Cargo::Files, k.name = P_(inHand()) + (m ? " MIDI" : " AUDIO"); k.files = [this, m, p = inHand()] { return files ? files(p, m) : juce::StringArray(); }; } return k; };
    }
    playB = btn(board.add<Button>(Icon::play, juce::String("PLAY"), std::function<void()>([this] { playChain(); })), "The chain, from its first pattern.");
    board.told = [this](const XModel::Moved& m) { told(m); };
}
Patterns::~Patterns() { c.proc.library->removeChangeListener(this); }
void Patterns::thenNames(Own& o)
{
    juce::StringArray a;
    for (int i = 0; i < juce::jlimit(1, 12, c.x.chains.nthen); ++i) a.add(c.x.chains.thenname[i]);
    if (a.size() > 0 && a[0].isNotEmpty()) o.values = a;
}
int Patterns::asked() const { return want >= 0 && nowMs() - wantAt < 400.0 ? want : c.x.seq.next; }
int Patterns::inHand() const { return c.x.seq.pat & 63; }
juce::Rectangle<int> Patterns::tile(int p) const { return p >= first && p < first + count ? tiles[(size_t) (p - first)]->getBounds() : juce::Rectangle<int>(); }
juce::Rectangle<int> Patterns::place(int i) const { return places[(size_t) i]->isVisible() ? places[(size_t) i]->getBounds() : juce::Rectangle<int>(); }
juce::Component* Patterns::named(const juce::String& n) const
{
    if (n.isEmpty()) return nullptr;
    for (auto& k : board.parts()) if (k->isVisible()) {
        if (auto* q = dynamic_cast<Button*>(k.get()); q != nullptr && q->words[0].startsWith(n)) return q;
        if (auto* q = dynamic_cast<Control*>(k.get()); q != nullptr && q->v->name() == n) return q;
    }
    return nullptr;
}

// ---- acts ----
void Patterns::go(int p)
{
    if (goes) return;                    // (the window, told that it is in hand, asks for it in its turn)
    { const juce::ScopedValueSetter<bool> s(goes, true); c.go.take({ Hand::Pattern, p, 0, {} }); }
    if (p == c.x.seq.pat && asked() < 0) return;
    c.proc.step(5, p, 0, 0, 0);
    if (c.x.beat.playing) want = p, wantAt = nowMs();
    for (auto& t : tiles) t->look();
}
void Patterns::copy(int p)
{
    juce::MemoryBlock b;
    if (! c.proc.silent(false, [&](Core& k) { b.setSize(k.patSize()); if (! k.patRead(nullptr, 0, p, static_cast<uint8_t*>(b.getData()))) b.reset(); }) || b.isEmpty()) return;
    patClip.b = b, patClip.name = P_(p);
    c.go.say(P_(p) + " IS COPIED");
    show();
}
void Patterns::paste(int p)
{
    if (patClip.b.isEmpty()) { c.go.say("NO PATTERN IS COPIED YET"); return; }
    if (c.proc.hand(patClip.name + " PASTED ON " + P_(p), [&](Core& k) { return patClip.b.getSize() == k.patSize() && k.patPut(p, static_cast<const uint8_t*>(patClip.b.getData())) != 0; })) c.go.say(patClip.name + " IS PASTED ON " + P_(p), Tone::Good);
}
void Patterns::clear(int p)
{
    if (c.proc.hand(P_(p) + " CLEARED", [&](Core& k) { return k.patPut(p, nullptr) != 0; })) c.go.say(P_(p) + " IS CLEARED: UNDO GIVES IT BACK");
}
void Patterns::onto(int from, int to)
{
    juce::MemoryBlock b;
    c.proc.silent(false, [&](Core& k) { b.setSize(k.patSize()); if (! k.patRead(nullptr, 0, from, static_cast<uint8_t*>(b.getData()))) b.reset(); });
    if (! b.isEmpty() && c.proc.hand(P_(from) + " COPIED TO " + P_(to), [&](Core& k) { return k.patPut(to, static_cast<const uint8_t*>(b.getData())) != 0; })) c.go.say(P_(from) + " IS COPIED TO " + P_(to), Tone::Good);
}
void Patterns::own(int p, int what, int v)
{
    static const char* const N[3] = { "'S KICK", "'S BREAK", "'S BRK SEQ" };
    if (what == 1 && v > 0 && p == c.x.seq.pat && c.x.owns[p][what] != v) c.proc.breakComes(v - 1, true);
    c.proc.hand(P_(p) + N[what], [&](Core& k) { return k.patOwn(p, what, v) != 0; });
    c.x.owns[p][what] = (uint8_t) v;     // (shown at once)
    show();
}
std::vector<uint8_t> Patterns::byHand(bool now) const
{
    // (now: as the core has it. 29 Dec 2026: what the window shows can be a moment behind, and a second act quick after the first began from the chain of before)
    lb_chains_t o;
    const bool read = now && c.proc.silent(false, [&](Core& k) { k.chains(&o); });
    const auto* it = read ? o.it[ch] : c.x.chains.it[ch];
    std::vector<uint8_t> v;
    const int n = c.proc.chainMarks.byHand(it);
    for (int i = 0; i < n; ++i) v.push_back((uint8_t) (it[i] - 1));
    return v;
}
void Patterns::write(const juce::String& name, const std::vector<uint8_t>& v)
{
    uint8_t one[8] {};
    const int n = juce::jmin(8, (int) v.size());
    for (int i = 0; i < n; ++i) one[i] = (uint8_t) (v[(size_t) i] + 1);
    const auto to = ChainMarks::whole(one, n);
    c.proc.hand(name, [&](Core& k) {
        lb_chains_t o;
        k.chains(&o);
        for (int i = 7; i >= 0; --i) if (to[(size_t) i] == 0 && o.it[ch][i] != 0) k.chainDo(0, ch, i, -1);
        for (int i = 0; i < 8; ++i) if (to[(size_t) i] != 0 && o.it[ch][i] != to[(size_t) i]) k.chainDo(0, ch, i, to[(size_t) i] - 1);
        return true;
    });
    if (n > 0) c.proc.chainMarks.wrote(to, n);
    std::copy(to.begin(), to.end(), c.x.chains.it[ch]);
    show();
}
void Patterns::link(int at, int p)
{
    auto v = byHand(true);
    if (at >= (int) v.size()) { if (v.size() > 7) { c.go.say("THE CHAIN IS FULL: EIGHT PATTERNS"); return; } v.push_back((uint8_t) p); } else v[(size_t) at] = (uint8_t) p;
    write("CHAIN C" + juce::String(ch + 1), v);
}
void Patterns::unlink(int at)
{
    auto v = byHand(true);
    if (at < 0 || at >= (int) v.size()) return;
    v.erase(v.begin() + at);
    write("CHAIN C" + juce::String(ch + 1), v);
}
void Patterns::placed(int at, const Cargo& k)
{
    if (k.kind == Cargo::Pattern) { link(at, k.index); return; }
    auto v = byHand();                   // (one of its own, moved)
    if (k.index >= (int) v.size()) return;
    const auto w = v[(size_t) k.index];
    v.erase(v.begin() + k.index);
    v.insert(v.begin() + juce::jmin(at, (int) v.size()), w);
    write("CHAIN C" + juce::String(ch + 1), v);
}
void Patterns::emptyChain() { write("CHAIN EMPTIED", {}); }
void Patterns::takeChain(int i) { ch = juce::jlimit(0, 7, i); show(); }
// one of its fields, its list as it is now
ValueRef Patterns::value(Field f)
{
    auto fresh = [this](Pick* p, auto list) { readNames(c.proc, kickNames, seqNames); brkNames = breaks(); static_cast<Own*>(p->v.get())->values = list(); return p->v; };
    switch (f) {
    case ItsKick: return fresh(kick, [this] { return kicks(); });
    case ItsBreak: return fresh(brk, [this] { return breaks(); });
    case ItsSeq: return fresh(seq, [this] { return seqs(); });
    case ItsSteps: return steps->v;
    case ItsMotion: return motion->v;
    case Then: thenNames(*static_cast<Own*>(then->v.get())); return then->v;
    }
    return then->v;
}
void Patterns::playChain()
{
    const bool on = c.x.beat.chain == ch;
    if (on) { c.proc.hand("CHAIN STOPPED", [](Core& k) { return k.chainDo(4, 0, 0, 0) != 0; }); return; }
    if (! c.proc.hand("CHAIN PLAYED", [&](Core& k) { return k.chainDo(3, ch, 0, 0) != 0; })) { c.go.say("THE CHAIN CAN'T PLAY: IT NEEDS 4 OR 8 PATTERNS", Tone::Bad); return; }
    if (c.x.beat.playing) return;
    press(c.proc, LB_PLAY);              // (let go at once: 40 ms later, the window could be shut and PLAY stayed down. 29 Dec 2026)
}

// ---- where things are ----
void Patterns::resized()
{
    const int was = count;
    count = getWidth() < 860 ? 8 : 16;
    auto* o = static_cast<Own*>(pages->v.get());
    if (was != count || o->values.size() != 64 / count) {
        o->values.clear();
        for (int i = 0; i < 64; i += count) o->values.add(juce::String(i + 1) + "-" + juce::String(i + count));
        // (eight in place of sixteen: the pattern in hand stays in sight if it was; P16 was left behind 1-8, 29 Dec 2026)
        first = (inHand() >= first && inHand() < first + was ? inHand() : first) / count * count;
    }
    lay();
    show();
}
void Patterns::lay()
{
    const int W = getWidth(), H = getHeight(), a = H * 28 / 54 >= 34 ? 36 : juce::jmin(28, H - 26), y = 3, h = a - 6, x1 = W - 4;
    const bool small = W < 860, big = W >= 1100;
    ownY = a + 2;
    int x = 8 + juce::roundToInt(std::ceil(width("PATTERNS", 14.0f, Bold))) + 6;
    pages->setBounds(x, y, 58, h), x += 62;
    int r = x1;
    auto back = [&](juce::Component& k, int w, int yy, int hh, int gap = 2) { r -= w; k.setBounds(r, yy, w, hh); r -= gap; };
    back(*midi, 46, y, h), back(*audio, 56, y, h, 8), back(*pasteB, 44, y, h), back(*copyB, 62, y, h, 8);
    const int n = count, w = (r - x + 2) / n - 2;
    for (int i = 0; i < 16; ++i) { tiles[(size_t) i]->setVisible(i < n); if (i < n) tiles[(size_t) i]->setBounds(x + i * (w + 2), 2, w, a - 4); }
    const int h2 = juce::jmin(24, H - ownY - 4);
    nameX = 8, x = 34;
    if (small) x = 38;
    auto put = [&](juce::Component& k, int ww) { k.setBounds(x, ownY, ww, h2); x += ww + 4; };
    // (the kick's name gives way first: at 1100 wide a chain of eight had ten pixels a place; 29 Dec 2026)
    put(*kick, small ? 86 : big ? 192 : juce::jlimit(86, 158, 158 - (935 - W))), put(*brk, small ? 112 : big ? 130 : 128), put(*seq, small ? 86 : big ? 116 : 104);
    steps->setVisible(big), motion->setVisible(! small);
    if (big) put(*steps, 168);
    if (! small) put(*motion, big ? 132 : 102);
    r = x1;
    const auto th = then->v->text();
    back(*then, juce::jlimit(small ? 80 : 84, 118, juce::roundToInt(width("THEN " + th, 14.0f, Bold)) + 27), ownY, h2, 4);
    const int cw = big ? 46 : small ? 24 : 28, aw = big ? 88 : small ? 58 : 62;
    dropW = juce::jmin(3 * (cw + 2) + aw, juce::jmax(80, r - 4 - 54 - 2 - (small ? 40 : 86) - x));
    r -= dropW;
    dropX = r;
    r -= 4;
    back(*playB, 54, ownY, h2), back(*chainP, small ? 40 : juce::jmin(86, juce::jmax(40, r - x)), ownY, h2);
}
void Patterns::show()                    // what each says, and where the chain's places are
{
    for (auto& t : tiles) t->look();
    for (auto* k : { pages, kick, brk, seq, steps, static_cast<Pick*>(motion), chainP, then }) k->refresh();
    copyB->set("COPY " + P_(inHand()));
    copyB->nothing(c.x.seq.bars[0] > 0 ? "" : "WAIT");
    pasteB->nothing(patClip.b.isEmpty() ? "NO PATTERN IS COPIED YET" : "");
    for (auto* b : { audio, midi }) b->nothing(files ? "" : "NOT READY YET");
    const auto v = byHand();
    const auto* it = c.x.chains.it[ch];
    const int n = (int) v.size(), all = n > 4 ? 8 : n > 0 ? 4 : 0, h2 = kick->getHeight(), pos = c.x.beat.chain == ch ? c.x.beat.chainPos : -1;
    int autos = 0;
    while (n + autos < 8 && it[n + autos] != 0) ++autos;
    const bool big = getWidth() >= 1100;
    const int cw = n > 4 ? juce::jmin(big ? 26 : 19, dropW / 8 - 2) : n == 4 ? (dropW - 18) / 4 - 2 : juce::jmin(big ? 46 : 28, (dropW - 58) / 3 - 2);
    int x = dropX;
    for (int i = 0; i < 9; ++i) {
        auto& p = *places[(size_t) i];
        const bool there = n == 0 ? i == 0 : i < n || (i == n && (autos > 0 || n == 4));
        if (! there) { p.is(Place::None, {}, false); p.setVisible(false); continue; }
        if (n == 0) { p.is(Place::Empty, {}, false); p.setBounds(dropX, ownY, dropW, h2); }
        else if (i < n) { p.is(Place::Written, n > 4 ? juce::String(v[(size_t) i] + 1) : P_(v[(size_t) i]), pos == i); const int w = n == 8 && i == 7 ? dropX + dropW - x : cw; p.setBounds(x, ownY, w, h2); x += cw + 2; }
        else if (autos > 0) {
            juce::StringArray L { "" };
            for (int k = 0; k < autos; ++k) L.set(0, L[0] + P_(it[n + k] - 1) + " ");
            L.set(0, L[0] + "AUTO");
            L.add(P_(it[n] - 1) + " AUTO"), L.add("AUTO");
            p.is(Place::Auto, fit(L, (float) (dropX + dropW - x) - 4.0f, 14.0f, Bold), pos >= n);
            p.setBounds(x, ownY, dropX + dropW - x, h2);
        } else { p.is(Place::Plus, "+", false); p.setBounds(x, ownY, dropX + dropW - x, h2); }
        p.setVisible(true);
    }
    juce::ignoreUnused(all);
    const bool on = c.x.beat.chain == ch;
    playB->sign = on ? Icon::stop : Icon::play;
    playB->set(on ? "STOP" : "PLAY");
    playB->on(on);
    playB->nothing(n == 0 && ! on ? "PULL PATTERNS INTO THE CHAIN FIRST" : "");
}
void Patterns::paint(juce::Graphics& g)
{
    painted(*this);
    panel(g, getLocalBounds().toFloat());
    text(g, "PATTERNS", juce::Rectangle<float>(8.0f, 0.0f, 90.0f, (float) ownY - 2.0f), 14.0f, Bold, Role::ink);
    text(g, P_(inHand()), juce::Rectangle<float>((float) nameX, (float) ownY, 40.0f, (float) kick->getHeight()), 16.0f, Bold, Role::ink);
}
void Patterns::kicksMoved()              // what the lists call the twenty and the breaks, read again
{
    if (const auto& t = c.x.twenty; t.there && ! seqNames.isEmpty())     // (told: the window waits for nobody)
        for (int k = 0; k < 20; ++k) { const auto own = c.proc.library->nameOf(LibSound::Kick, k); kickNames.set(k, own.isNotEmpty() ? own : juce::String(t.name[k])); }
    else readNames(c.proc, kickNames, seqNames);
    kickOf = c.x.m.kpre, named20 = false;
    if (const int k = c.x.m.kslot - 1; k >= 0 && k < kickNames.size() && c.proc.library->nameOf(LibSound::Kick, k).isEmpty()) kickNames.set(k, kickOf);
    static_cast<Own*>(kick->v.get())->values = kicks();
    static_cast<Own*>(brk->v.get())->values = brkNames = breaks();   // (a break of the player's own came, or went)
}
void Patterns::told(const XModel::Moved& m)
{
    const auto& b = c.x.beat;
    if (m.has(P::PcSeq)) {
        if (want == c.x.seq.pat || want == c.x.seq.next) want = -1;
        if (shown != c.x.seq.pat) {
            shown = c.x.seq.pat;
            const int p = shown / count * count;
            if (p != first && c.x.beat.playing == 0) first = p;
            repaint();
        }
    }
    named20 = named20 || m.has(P::PcTwenty);   // (a hand that turns the kick changes it at each look: read again once it is off)
    if (m.has(P::PcHist) || (named20 && c.proc.handsOn.load() == 0) || (m.has(P::PcModel) && kickOf != c.x.m.kpre)) kicksMoved();   // (a step made: a kick pasted, a project, an FM-1's backup)
    if (m.has(P::PcChains)) { thenNames(*static_cast<Own*>(then->v.get())); lay(); }
    const bool bl = b.playing && b.bar64 >= 0 && (b.bar64 / 4 & 1) == 0;
    const bool chainMoved = chOn != b.chain || chPos != b.chainPos;
    chOn = b.chain, chPos = b.chainPos;
    if (m.has(P::PcSeq | P::PcPats | P::PcOwns | P::PcChains | P::PcModel | P::PcHist | P::PcView << 2) || chainMoved) { blink = bl; show(); }
    else if (bl != blink) { blink = bl; for (auto& t : tiles) t->look(); }
    // where the one that plays is
    for (auto& t : tiles) {
        if (! t->isVisible() || t->p() != c.x.seq.pat || ! b.playing || b.bar64 < 0) { t->bar.setVisible(false); continue; }
        int n = 2;
        for (int l = 0; l < 4; ++l) n = juce::jmax(n, c.x.seq.bars[l]);
        const auto r = t->track();
        t->bar.put(r.withWidth(juce::jmax(1, r.getWidth() * (b.bar64 % (16 * n) + 1) / (16 * n))));
    }
}
} // namespace win
