// The clear window under a hand (2 Jan 2027): every button pressed with a real mouse, what it did read in the core, UNDO.
//   clearkick   KICK: its dials, its buttons, its panels, every control of every page of ITS SETTINGS turned
//   clearsteps  PATTERN: every gesture on the steps, the lanes' names, the step's line
//   clearpanels PATTERN: THIS PATTERN's five tabs, the 64, the slices, the chain, DROP, the strip
//   clearfirst  the first page and its buttons; what isn't built yet, opened in the window of one view, and back
//   clearsmall  a window left at its smallest, opened again
//   clearlook   every screen and panel under the eyes, in SKIN (0 to 5) at SIZE (0 to 3): each word whole, in its place, readable
#include "WinClear.h"

using namespace win;
using namespace wins;
using namespace wins::cl;
namespace
{
using juce::String;
// every setting of the core's in sight against the core (as the random hands do it)
// a button's letters keep off its edges, its soft words left out (2 Jan 2027: AS THE LOOP filled its box at 800 wide)
void tight(juce::Component& k, const String& where)
{
    for (auto* q : k.getChildren()) {
        if (! q->isShowing()) continue;
        if (auto* b = dynamic_cast<clear::Big*>(q)) if (b->getWidth() > 0 && b->picture == nullptr) {
            const float s = b->em > 0.0f ? b->em : b->z.f3, soft = (b->before.isEmpty() ? 0.0f : width(b->before, s, Semi) + s * 0.32f) + (b->after.isEmpty() ? 0.0f : width(b->after, s, Semi) + s * 0.32f);
            const float need = (float) b->wanted() - soft - (b->kind == clear::Big::Bare ? 0.0f : (float) b->z.b * 0.34f);
            check((float) b->getWidth() >= need - 1.0f, "TIGHT: \"" + b->words[0] + "\" at " + where + ": " + String(b->getWidth()) + " wide, " + String(need, 1) + " wanted");
        }
        if (auto* b = dynamic_cast<clear::Small*>(q)) if (b->getWidth() > 0) {
            const float need = (float) (b->wanted() - b->nameWide()) - (float) b->z.b * 0.34f;
            check((float) b->getWidth() >= need - 1.0f, "TIGHT: \"" + b->getName() + "\" at " + where + ": " + String(b->getWidth()) + " wide, " + String(need, 1) + " wanted");
        }
        tight(*q, where);
    }
}
int truth(Plain& q, const String& where)
{
    juce::StringArray wrong;
    int n = 0;
    std::function<void(juce::Component&, std::vector<juce::Component*>&)> deep = [&](juce::Component& c, std::vector<juce::Component*>& v) { for (auto* k : c.getChildren()) if (k->isVisible()) { v.push_back(k); deep(*k, v); } };
    q.r.until(2500.0, [&] {
        wrong.clear(), n = 0;
        std::vector<juce::Component*> v;
        deep(*q.e, v);
        q.r.p.silent(false, [&](Core& k) {
            for (auto* p : v) if (auto* c = dynamic_cast<Control*>(p); c != nullptr && c->isShowing() && c->v != nullptr && c->v->address() != nullptr) {
                lb_xknob_t z[4] {};
                k.xRead(c->v->address(), 1, z);
                for (auto& s : z) if (String::fromUTF8(s.name).trim() == c->v->name().trim() && s.name[0] != 0) { ++n; if (const auto is = String::fromUTF8(s.val).trim(); is != c->v->text().trim()) wrong.add(c->v->name() + " shows " + c->v->text() + ", the core has " + is); break; }
            }
        });
        return wrong.isEmpty();
    });
    check(wrong.isEmpty(), where + ": " + wrong.joinIntoString("; "));
    return n;
}
struct H                                 // a few words for the checks below
{
    Plain& q;
    juce::Random rnd { 7 };
    String said(juce::Component* c) { String t; msg([&] { if (auto* k = dynamic_cast<Control*>(c)) t = k->v->text(); else if (auto* b = dynamic_cast<Big*>(c)) t = b->words.joinIntoString(" "); }); return t; }
    using Big = clear::Big;
    void at(juce::Component* c, juce::Point<float> p, int mods = 0) { check(c != nullptr && c->isShowing(), "something to click that isn't there"); if (c == nullptr) return; q.r.click(*c, p, mods); q.r.run(110.0); }
    void word(const String& n, int value)    // one of its words
    {
        auto* w = dynamic_cast<clear::Words*>(q.at(n));
        check(w != nullptr, n + " isn't a row of words");
        if (w == nullptr) return;
        juce::Rectangle<int> r;
        msg([&] { r = w->cell(value); });
        check(! r.isEmpty(), n + ": no room for its value " + String(value));
        if (! r.isEmpty()) at(w, r.toFloat().getCentre());
    }
    void head(juce::Component* c, int i) { auto* t = dynamic_cast<clear::Heads*>(c); check(t != nullptr, "no tabs"); if (t == nullptr) return; juce::Rectangle<int> r; msg([&] { r = t->cell(i); }); at(t, r.toFloat().getCentre()); }
    String last() { String t; msg([&] { t = q.r.p.histNames(true, 4).joinIntoString(" | "); }); return t; }
    void undo() { if (std::getenv("LB_SAY") != nullptr) { q.r.run(520.0); std::printf("      UNDO of: %s\n", last().toRawUTF8()); } q.r.undo(); q.r.run(120.0); }
    // (a hand just gone is a step half a second later)
    void stepped(int s0, int n, const String& what) { q.r.until(1500.0, [&] { return q.r.p.histNames(true, 1000).size() >= s0 + n; }); check(steps() == s0 + n, what + ": " + String(steps() - s0) + " steps of UNDO, not " + String(n)); }
    int steps() { int n = 0; msg([&] { n = q.r.p.histNames(true, 1000).size(); }); return n; }
    int kick() { int k = 0; msg([&] { k = q.w().x.m.kslot; }); return k; }
    // turned by a hand, then UNDO: another value, then the first; its steps of UNDO: one
    void turned(juce::Component* c, const String& n)
    {
        if (c == nullptr) return;
        const auto was = said(c);
        const int s0 = steps();
        bool low = false;
        msg([&] { if (auto* k = dynamic_cast<Control*>(c)) low = k->v->at() < 0.5f; });
        const auto mid = juce::Point<float>((float) c->getWidth() * 0.5f, (float) c->getHeight() * (dynamic_cast<clear::Round*>(c) != nullptr ? 0.5f : 0.6f));
        q.r.pull(*c, mid, { 0.0f, low ? -60.0f : 60.0f });
        q.r.run(160.0);
        const auto is = said(c);
        check(is != was, n + " doesn't turn: " + was);
        stepped(s0, 1, n + ", one turn");
        undo();
        q.r.until(1500.0, [&] { return said(c) == was; });
        same(said(c), was, n + " after UNDO");
    }
};
juce::MemoryBlock kickOf(Plain& q, int k) { juce::MemoryBlock b; msg([&] { b = q.r.p.kickRead(nullptr, k); }); return b; }

// ---- KICK ----
int kickHand(const juce::StringArray& a)
{
    Plain q(a, 1200, 750);
    H h { q };
    msg([&] { q.w().take({ Hand::Kick, 3, 0, {} }); });
    q.wait(900.0);
    std::atomic<float> loud { 0.0f };
    q.r.ear = [&](juce::AudioBuffer<float>& b, juce::MidiBuffer&, bool after) { if (after) loud = juce::jmax(loud.load(), b.getMagnitude(0, b.getNumSamples())); };
    for (auto* n : { "HIT", "PUNCH", "PITCH DROP", "SUB", "TAIL", "DRIVE", "VOLUME", "RAW" }) h.turned(q.at(n), n);
    truth(q, "KICK");
    // (the loop is stopped: nothing was heard of it but what a hand asked for)
    q.wait(900.0), loud = 0.0f;
    q.click("HEAR"), q.wait(200.0);
    check(loud > 0.05f, "HEAR plays nothing");
    q.wait(900.0), loud = 0.0f;
    q.click("PICTURE"), q.wait(200.0);
    check(loud > 0.05f, "a click on the picture plays nothing");
    q.click("K>"), q.wait();
    check(h.kick() == 5, "the next kick: " + String(h.kick()));
    q.click("K<"), q.wait();
    check(h.kick() == 4, "the kick before: " + String(h.kick()));
    q.click("COPY"), q.click("K>"), q.wait();
    const auto k5 = kickOf(q, 4);
    q.click("PASTE"), q.wait();
    check(kickOf(q, 4) != k5, "PASTE: kick 5 is as it was");
    h.undo(), q.wait();
    check(kickOf(q, 4) == k5, "PASTE, UNDO: kick 5 isn't as it was");
    q.click("K<"), q.wait();
    const auto k4 = kickOf(q, 3);
    h.word("BASE", 1), q.wait(700.0);
    h.word("BASE", 4), q.wait(700.0);
    check(kickOf(q, 3) != k4, "BASE: nothing is another");
    h.undo(), h.undo(), q.wait();
    check(kickOf(q, 3) == k4 || h.steps() == 0, "BASE, UNDO: the kick isn't as it was");
    q.click("DICE"), q.wait();
    check(kickOf(q, 3) != k4, "DICE: nothing is another");
    const auto d1 = kickOf(q, 3);
    q.click("DICE"), q.wait();
    q.click("ONE BACK"), q.wait();
    check(kickOf(q, 3) == d1, "ONE BACK isn't the throw before");
    truth(q, "KICK, after DICE");
    using Opens = std::pair<const char*, KS::Open>;
    for (auto& [n, o] : { Opens { "DIRT", KS::Made }, Opens { "ALL KICKS", KS::Twenty }, Opens { "SETTINGS", KS::Settings } }) {
        q.click(n), q.wait(600.0);
        check(q.k().opened() == o, String(n) + " opens nothing");
        truth(q, n);
        q.r.key(juce::KeyPress(juce::KeyPress::escapeKey)), q.wait(200.0);
        check(q.k().opened() == KS::Nothing, String(n) + ": ESC doesn't shut it");
    }
    q.click("BEFORE"), q.wait(500.0);
    q.click("AFTER"), q.wait(300.0);
    check(h.kick() == 4, "another kick at the end: " + String(h.kick()));
    q.r.png("kick-after");
    return 0;
}
// every page of ITS SETTINGS: each control turned, UNDO; what is switched on or chosen is the core's
int kickPages(const juce::StringArray& a)
{
    Plain q(a, 1200, 750);
    H h { q };
    msg([&] { q.w().take({ Hand::Kick, 3, 0, {} }); });
    q.wait(900.0);
    const auto only = juce::SystemStats::getEnvironmentVariable("ONLY", "").getIntValue();   // 0 all, 1, 2, 3: a third each
    const auto k0 = kickOf(q, 3);
    q.click("SETTINGS"), q.wait(300.0);
    int turned = 0, seen = 0;
    for (int part = 0; part < KS::PARTS; ++part) {
        if (only > 0 && part % 3 != only - 1) continue;
        juce::Component* tabs = nullptr;
        msg([&] { tabs = q.k().panel()->findChildWithID("tabs"); });
        check(tabs != nullptr, "ITS SETTINGS have no tabs");
        if (tabs == nullptr) break;
        h.head(tabs, part), q.wait(250.0);
        check(q.k().part == part, "a click on a tab: part " + String(q.k().part) + ", not " + String(part));
        // (the page is made again under a hand, so its controls are found again at each turn, by their place in the list)
        for (int i = 0; i < 40; ++i) {
            std::vector<Control*> all;
            juce::String n;
            bool turns = false, words = false;
            msg([&] {
                std::function<void(juce::Component&)> in = [&](juce::Component& c) { for (auto* k : c.getChildren()) if (k->isVisible()) { if (auto* t = dynamic_cast<Control*>(k); t != nullptr && t->v != nullptr) all.push_back(t); in(*k); } };
                in(*q.k().panel());
                if (i < (int) all.size() && all[(size_t) i]->v->state() < 2) { n = all[(size_t) i]->v->name(), turns = dynamic_cast<clear::Round*>(all[(size_t) i]) != nullptr || dynamic_cast<clear::Small*>(all[(size_t) i]) != nullptr, words = dynamic_cast<clear::Words*>(all[(size_t) i]) != nullptr; }
            });
            if (i >= (int) all.size()) break;
            ++seen;
            const auto where = String(part) + " " + n;
            if (turns) { h.turned(all[(size_t) i], where); ++turned; }
            else if (words) {
                auto* w = static_cast<clear::Words*>(all[(size_t) i]);
                const auto was = h.said(w);
                int to = -1;
                bool page = false;       // (a row that only chooses what the page shows: no step. Asked before the click: after it the row may have gone)
                juce::Rectangle<int> r;
                msg([&] { page = w->v->address() == nullptr; const int is = w->v->index(), cnt = w->v->list() != nullptr ? w->v->list()->size() : 0; for (int k = cnt - 1; k >= 0 && to < 0; --k) if (k != is && ! w->cell(k).isEmpty()) to = k, r = w->cell(k); });
                if (to < 0) continue;
                const int w0 = h.steps();
                h.at(w, r.toFloat().getCentre()), q.wait(200.0);
                ++turned;
                if (page) { q.wait(300.0); continue; }
                h.stepped(w0, 1, where + ", a word clicked");
                h.undo(), q.wait(250.0);
            }
        }
        truth(q, "ITS SETTINGS, part " + String(part));
    }
    check(seen > (only == 0 ? 40 : 10), "only " + String(seen) + " controls seen in ITS SETTINGS");
    check(kickOf(q, 3) == k0, "each turn undone, the kick isn't as it was");
    std::printf("   %d controls in sight, %d turned\n", seen, turned);
    return 0;
}

// ---- PATTERN: the steps ----
int stepsHand(const juce::StringArray& a)
{
    Plain q(a, 1200, 750);
    H h { q };
    auto& s = q.w().steps();
    h.head(q.at("TABS"), 3), q.wait(500.0);
    check(q.w().task() == clear::Window::Pattern, "a click on PATTERN opens another screen");
    auto* lanes = q.at("STEPS");
    if (lanes == nullptr) return 0;
    const auto mid = [&](int l, int i) { juce::Rectangle<int> r; msg([&] { r = pat(q).cell(l, i); }); return r.toFloat().getCentre(); };
    const auto on = [&](int l, int i) { bool b = false; msg([&] { b = s.on(l, i); }); return b; };
    const auto hits = [&](int l) { int n = 0; msg([&] { for (int i = 0; i < s.longest(); ++i) n += s.on(l, i); }); return n; };
    const auto click = [&](int l, int i, int mods = 0) { q.r.click(*lanes, mid(l, i), mods); q.r.run(110.0); };
    const auto pull = [&](int l, int i, int l1, int i1, int mods = 0) { const auto p = mid(l, i), t = mid(l1, i1); q.r.pull(*lanes, p, t - p, mods, 10); q.r.run(160.0); };
    // an empty pattern says its two ways in
    q.click("4X4"), q.wait(200.0);
    check(hits(Steps::Kick) == 8 && on(0, 0) && on(0, 28), "+ 4X4 KICK: " + String(hits(Steps::Kick)) + " hits");
    h.undo(), q.wait(200.0);
    check(hits(Steps::Kick) == 0, "+ 4X4 KICK, UNDO: hits are left");
    // a click puts a hit, on each lane; the next click has it in hand, the next takes it out
    for (int l = 0; l < 4; ++l) {
        const String n = Steps::name(l);
        click(l, 5);
        check(on(l, 5) && hits(l) == 1, n + ": a click puts no hit");
        check(s.hand == l, n + " isn't the lane in hand after a click on it");
        click(l, 5);
        check(! on(l, 5), n + ": a click on the hit in hand doesn't take it out");
        h.undo(), h.undo();
        check(hits(l) == 0, n + ": UNDO leaves hits");
    }
    // drawn by a drag, one step of UNDO
    int s0 = h.steps();
    pull(Steps::Hat, 2, Steps::Hat, 9);
    check(hits(Steps::Hat) == 8, "drawn from 3 to 10: " + String(hits(Steps::Hat)) + " hits");
    h.stepped(s0, 1, "a drawing");
    h.undo(), q.wait(200.0);
    // a hit pulled goes where it is let go, with CTRL a copy of it
    click(Steps::Snare, 4);
    msg([&] { s.none(); });
    pull(Steps::Snare, 4, Steps::Snare, 12);
    check(! on(1, 4) && on(1, 12), "a hit pulled isn't where it was let go");
    msg([&] { s.none(); });
    pull(Steps::Snare, 12, Steps::Snare, 20, juce::ModifierKeys::commandModifier);   // (CMD on a Mac, where CTRL and a click are a right click)
    check(on(1, 12) && on(1, 20), "a hit pulled with CTRL isn't a copy");
    // SHIFT and a drag: framed; DELETE
    msg([&] { s.none(); });
    pull(Steps::Snare, 10, Steps::Snare, 22, juce::ModifierKeys::shiftModifier);
    check(s.any(), "SHIFT and a drag frames nothing");
    q.r.key(juce::KeyPress(juce::KeyPress::deleteKey)), q.wait(200.0);
    check(hits(Steps::Snare) == 0, "DELETE leaves " + String(hits(Steps::Snare)) + " hits framed");
    // the rhythms, ROTATE, BARS
    msg([&] { s.none(); });
    q.click("HEAD SNARE"), q.wait(200.0);
    check(s.hand == Steps::Snare, "a click on SNARE's name doesn't put it in hand");
    h.word("RHYTHM", 1), q.wait(200.0);
    check(on(1, 4) && on(1, 12) && on(1, 20) && on(1, 28) && hits(1) == 4, "5+13: " + String(hits(1)) + " hits");
    q.click("ROTATE>"), q.wait(150.0);
    check(on(1, 5) && ! on(1, 4), "ROTATE goes nowhere");
    q.click("ROTATE<"), q.wait(150.0);
    h.word("BARS", 0), q.wait(200.0);
    check(s.len(1) == 16, "BARS 1: " + String(s.len(1)) + " steps");
    h.undo(), q.wait(200.0);
    check(s.len(1) == 32, "BARS, UNDO: " + String(s.len(1)) + " steps");
    // what a step is: HITS, NOTE, CHANCE, NUDGE, the hat's
    click(Steps::Kick, 0), msg([&] { s.none(); }), click(Steps::Kick, 0);
    for (auto* n : { "NOTE", "CHANCE", "NUDGE" }) h.turned(q.at(n), String("a kick's ") + n);
    h.word("HITS", 2), q.wait(200.0);
    { int k = 0; msg([&] { k = s.drum(0, 0).hits; }); check(k == 2, "HITS 3: " + String(k + 1)); }
    click(Steps::Hat, 2), msg([&] { s.none(); }), click(Steps::Hat, 2);
    h.word("HAT", 1), q.wait(200.0);
    { bool o = false; msg([&] { o = s.drum(2, 2).open; }); check(o, "the hat isn't open"); }
    truth(q, "PATTERN, a hat in hand");
    // the break: in hand, its slice, its pitch, REVERSE, REST, AS THE LOOP; a drag up is its pitch, along a silence
    const auto brk = [&](int i) { BrkVal v; msg([&] { v = s.brk(i); }); return v; };
    click(Steps::Break, 10);
    check(s.hand == Steps::Break && (s.sel[Steps::Break] >> 10 & 1), "a click on a step of the break doesn't put it in hand");
    check(brk(10) == BrkVal {}, "a click on the break alone writes something");
    h.turned(q.at("SLICE"), "the SLICE of a step");
    h.turned(q.at("PITCH"), "the PITCH of a step");
    q.click("REVERSE");
    check((brk(10).flags & 1) != 0, "REVERSE: not backwards");
    q.click("REST");
    check(brk(10).slice == 0, "REST: not silent");
    h.word("TIMES", 1), q.wait(150.0);
    q.click("AS THE LOOP");
    check(brk(10) == BrkVal {}, "AS THE LOOP: something is left");
    msg([&] { s.none(); });
    s0 = h.steps();
    { const auto p = mid(Steps::Break, 6); q.r.pull(*lanes, p, { 0.0f, -30.0f }, 0, 10); q.r.run(160.0); }
    check(brk(6).pitch > 0, "pulled up, a step of the break: pitch " + String((int) brk(6).pitch));
    h.stepped(s0, 1, "its pitch pulled");
    h.undo(), q.wait(200.0);
    check(brk(6) == BrkVal {}, "its pitch, UNDO: something is left");
    msg([&] { s.none(); });
    pull(Steps::Break, 16, Steps::Break, 19);
    { int n = 0; for (int i = 16; i < 20; ++i) n += brk(i).slice == 0; check(n == 4, "drawn along the break: " + String(n) + " silences of 4"); }
    h.undo(), q.wait(200.0);
    h.word("LOOP PLAYS", 1), q.wait(200.0);
    h.word("LOOP PLAYS", 0), q.wait(200.0);
    q.click("KEEP"), q.wait(300.0);
    // the ruler: that bar
    msg([&] { s.none(); s.take(Steps::Kick); });
    { const auto p = mid(Steps::Kick, 18); q.r.click(*lanes, { p.x, 4.0f }); q.r.run(150.0); }
    { uint64_t m = 0; msg([&] { m = s.sel[Steps::Kick]; }); check(m == 0xffff0000ull, "a click on BAR 2 frames 0x" + String::toHexString((juce::int64) m)); }
    // a right click: its list, and nothing else
    s0 = h.steps();
    q.r.right(*lanes, mid(Steps::Kick, 0)), q.wait(250.0);
    { bool up = false; msg([&] { up = Menu::now() != nullptr; }); check(up, "a right click on a step: no list"); }
    q.r.key(juce::KeyPress(juce::KeyPress::escapeKey)), q.wait(150.0);
    check(h.steps() == s0, "a right click on a step did something");
    // ESC: nothing in hand, and the arrows
    q.r.key(juce::KeyPress(juce::KeyPress::escapeKey)), q.wait(150.0);
    check(! s.any(), "ESC leaves steps in hand");
    truth(q, "PATTERN");
    q.r.png("steps-after");
    // UNDO all the way: nothing left
    for (int i = 0; i < 200 && h.steps() > 0; ++i) h.undo();
    { bool e = false; msg([&] { e = pat(q).empty(); }); check(e, "UNDO all the way leaves something in P1"); }
    return 0;
}

// ---- PATTERN: its panels, its patterns, the strip ----
int panelsHand(const juce::StringArray& a)
{
    Plain q(a, 1200, 750);
    H h { q };
    auto& s = q.w().steps();
    drawn(q);
    auto& p = q.w().patterns();
    const auto hand = [&] { int i = 0; msg([&] { i = p.inHand(); }); return i; };
    const auto wr = [&](int i) { bool b = false; msg([&] { b = p.written(i); }); return b; };
    const auto hits = [&](int l) { int n = 0; msg([&] { for (int i = 0; i < s.longest(); ++i) n += s.on(l, i); }); return n; };
    const auto soon = [&](std::function<bool()> f, const String& w) { check(q.r.until(2500.0, f), w); };   // (what the window shows follows the core by a moment)
    // the row
    q.click("P2"), q.wait();
    check(hand() == 1, "a click on P2: P" + String(hand() + 1));
    q.click("P1"), q.wait();
    q.click("<"), q.wait(), check(hand() == 0, "before P1 there is nothing");
    q.click(">"), q.wait(), check(hand() == 1, "the next pattern: P" + String(hand() + 1));
    q.click("P1"), q.wait();
    // one pulled onto another: a copy
    { auto *one = q.at("P1"), *to = q.at("P5"); juce::Point<float> by; msg([&] { by = (to->getScreenBounds().getCentre() - one->getScreenBounds().getCentre()).toFloat(); }); q.r.pull(*one, one->getLocalBounds().toFloat().getCentre(), by, 0, 12); q.wait(); }
    soon([&] { return p.written(4); }, "P1 pulled onto P5: no copy");
    h.undo(), q.wait();
    soon([&] { return ! p.written(4); }, "P1 pulled onto P5, UNDO: P5 is written");
    // THIS PATTERN
    q.click("THIS PATTERN"), q.wait(300.0);
    check(pat(q).opened() == PS::This, "THIS PATTERN opens nothing");
    auto tab = [&](int t) { juce::Component* c = nullptr; msg([&] { c = pat(q).panel() != nullptr ? pat(q).panel()->named("TABS") : nullptr; }); h.head(c, t); q.wait(300.0); check(pat(q).tab == t, "a tab of THIS PATTERN: " + String(pat(q).tab) + ", not " + String(t)); };
    tab(0);
    q.click("SMALL HAT"), q.wait(200.0);
    check(s.hand == Steps::Hat, "a small lane doesn't put it in hand");
    q.click("TILE EVERY STEP"), q.wait(200.0);
    check(hits(Steps::Hat) == 32, "EVERY STEP: " + String(hits(Steps::Hat)));
    h.undo(), q.wait(200.0);
    q.click("FEWER STEPS"), q.wait(200.0);
    check(hits(Steps::Hat) < 8, "FEWER STEPS: " + String(hits(Steps::Hat)) + " hits");
    h.undo(), q.wait(200.0);
    h.word("PANEL BARS", 2), q.wait(200.0);
    check(s.len(Steps::Hat) == 64, "BARS 4: " + String(s.len(Steps::Hat)));
    h.undo(), q.wait(200.0);
    q.click("PANEL ROTATE>"), q.wait(150.0), h.undo(), q.wait(150.0);
    tab(1);
    const auto own = [&](int w) { int v = 0; msg([&] { v = q.w().x.owns[0][w]; }); return v; };
    h.word("ITS KICK", 2), q.wait(400.0);
    soon([&] { return q.w().x.owns[0][0] != 0; }, "ITS KICK 2: P1 brings none");
    h.undo(), q.wait(400.0);
    soon([&] { return q.w().x.owns[0][0] == 0; }, "ITS KICK, UNDO: P1 brings " + String(own(0)));
    for (auto* n : { "ALL KICK", "ALL BREAK", "ALL BRK SEQ" }) {
        q.click(n), q.wait(600.0);
        q.click("LIST 2"), q.wait(400.0);
        const int w = String(n) == "ALL KICK" ? 0 : String(n) == "ALL BREAK" ? 1 : 2;
        soon([&, w] { return q.w().x.owns[0][w] != 0; }, String(n) + ": a click on the second, P1 brings none");
        h.undo(), q.wait(300.0);
        { juce::Component* b = nullptr; msg([&] { b = pat(q).panel()->named("BACK"); }); if (b != nullptr) q.click(b), q.wait(300.0); }
    }
    h.word("ITS MOTION", 1), q.wait(300.0), h.undo(), q.wait(200.0);
    tab(2);
    q.click("COPY P"), q.wait(200.0);
    q.click("P6"), q.wait();
    tab(2), q.click("PASTE P"), q.wait(300.0);
    check(wr(5), "COPY P1, PASTE in P6: nothing there");
    q.click("CLEAR P"), q.wait(300.0);
    { bool ask = false; msg([&] { ask = Ask::now() != nullptr; }); if (ask) check(false, "CLEAR asks something, UNDO is there for that"); }
    check(! wr(5), "CLEAR P6: something is left");
    q.click("P1"), q.wait();
    msg([&] { s.none(); s.take(Steps::Snare); }), q.wait(150.0);
    q.click("COPY STEPS"), q.click("CLEAR STEPS"), q.wait(200.0);
    check(hits(Steps::Snare) == 0, "CLEAR STEPS: " + String(hits(Steps::Snare)) + " left");
    q.click("PASTE STEPS"), q.wait(200.0);
    check(hits(Steps::Snare) == 4, "PASTE STEPS: " + String(hits(Steps::Snare)) + " hits");
    q.click("CLEAR BAR"), q.wait(200.0);
    check(hits(Steps::Snare) == 2, "CLEAR BAR 1: " + String(hits(Steps::Snare)) + " hits left");
    h.undo(), q.wait(200.0), q.click("BAR TO ALL"), q.wait(200.0);
    check(hits(Steps::Snare) == 4, "BAR 1 TO ALL: " + String(hits(Steps::Snare)));
    q.click("KEEP IT"), q.wait(900.0);
    { bool ask = false; msg([&] { ask = Ask::now() != nullptr; if (ask) Ask::shut(); }); }
    tab(3);
    {   // pulled out: a file each
        juce::StringArray got;
        msg([&] { Carry::out = [&](const juce::StringArray& f, juce::Component&) { got.addArray(f); return true; }; });
        for (auto* n : { "AUDIO", "MIDI" }) { auto* c = q.at(n); got.clear(); if (c != nullptr) { q.r.down(*c, c->getLocalBounds().toFloat().getCentre()); q.r.drag(*c, { 60.0f, 400.0f }, 10); q.r.drag(*q.e, { -90.0f, -60.0f }, 6); q.r.until(20000.0, [&] { return got.size() > 0; }); q.r.up(); } q.wait(300.0); check(got.size() == 1 && juce::File(got[0]).getSize() > 30, String(n) + " pulled out: " + String(got.size()) + " files"); }
        msg([&] { Carry::out = nullptr; });
    }
    tab(4);
    const auto chain = [&] { int n = 0; msg([&] { n = (int) p.byHand().size(); }); return n; };
    int n0 = chain();
    check(n0 == 4, "the chain of the drawings has " + String(n0) + " places");
    q.click("ADD P2"), q.wait(300.0);
    check(chain() == n0 + 1, "+ P2: " + String(chain()) + " places");
    h.undo(), q.wait(300.0);
    h.word("THEN", 1), q.wait(300.0), h.word("THEN", 0), q.wait(300.0);
    q.click("C2"), q.wait(300.0);
    check(chain() == 0, "C2 has " + String(chain()) + " places");
    q.click("C1"), q.wait(300.0);
    q.click("EMPTY"), q.wait(300.0), check(chain() == 0, "EMPTY leaves " + String(chain()) + " places");
    h.undo(), q.wait(300.0), check(chain() == 4, "EMPTY, UNDO: " + String(chain()) + " places");
    q.click("CLOSE"), q.wait(300.0);
    check(pat(q).opened() == PS::Nothing, "CLOSE doesn't");
    // MORE: the 64
    q.click("MORE"), q.wait(300.0);
    check(pat(q).opened() == PS::More, "MORE opens nothing");
    q.click("WALL P20"), q.wait();
    check(hand() == 19, "a click on P20 of the 64: P" + String(hand() + 1));
    q.click("WALL P1"), q.wait();
    h.word("SIGHT", 1), q.wait(300.0);
    check(pat(q).sight == 16, "STEPS IN SIGHT 16: " + String(pat(q).sight));
    h.word("SIGHT", 0), q.wait(300.0);
    q.r.key(juce::KeyPress(juce::KeyPress::escapeKey)), q.wait(250.0);
    check(pat(q).opened() == PS::Nothing, "ESC doesn't shut the 64");
    // the strip: + and the line that says which one comes next, a cross takes one out, PLAY CHAIN, DROP
    q.click("+"), q.wait(300.0);
    check(pat(q).picking(), "+ asks for no pattern");
    q.click("NEXT P2"), q.wait(300.0);
    check(chain() == 5, "+, then P2: " + String(chain()) + " places");
    q.click("SHUT"), q.wait(200.0);
    check(! pat(q).picking(), "CLOSE leaves the line there");
    h.undo(), q.wait(300.0);
    q.click("PLAY CHAIN"), q.wait(600.0);
    check(q.w().x.beat.playing != 0, "PLAY CHAIN doesn't play");
    q.r.png("chain-plays");
    q.click("PLAY"), q.wait(600.0);
    check(q.w().x.beat.playing == 0, "STOP doesn't stop");
    q.click("PLAY"), q.wait(900.0);
    q.click("DROP"), q.wait(500.0);
    { int st = 0; msg([&] { st = q.w().x.drop.state; }); check(st != 0, "DROP while it plays: nothing comes"); }
    q.r.png("drop-comes");
    q.click("PLAY"), q.wait(600.0);
    truth(q, "PATTERN's panels");
    return 0;
}

// ---- the eyes ----
void judged()                            // what the looks found
{
    for (auto& [k, f] : faults()) {
        // (not faults: the break's wave is longer than what is seen of it when fewer steps are in sight, and its place cuts it)
        if (f.what.contains("OUT OF ITS PART") && f.what.contains("the break")) continue;
        check(false, f.what + ", at " + f.where + " (" + String(f.n) + ")");
    }
}
int looks(const juce::StringArray& a)
{
    const int skin = juce::SystemStats::getEnvironmentVariable("SKIN", "0").getIntValue();
    static const int W[4][2] = { { 800, 520 }, { 1000, 650 }, { 1600, 1000 }, { 2400, 1400 } };
    const int z = juce::jlimit(0, 3, juce::SystemStats::getEnvironmentVariable("SIZE", "1").getIntValue());
    Plain q(a, W[z][0], W[z][1]);
    q.r.skin(skin);
    q.wait(300.0);
    int n = 0;
    const auto pngs = juce::SystemStats::getEnvironmentVariable("PNG", "").isNotEmpty();
    const auto see = [&](const String& w, double ms = 250.0) { q.wait(ms); msg([&] { wins::look(*q.e, w); tight(*q.e, w); }); if (pngs) q.r.png(w); ++n; };
    msg([&] { q.w().take({ Hand::Kick, 3, 0, {} }); });
    see("kick", 900.0);
    for (auto& [o, w] : { std::pair<KS::Open, const char*> { KS::Made, "made" }, { KS::Seen, "seen" }, { KS::Twenty, "twenty" } }) { msg([&] { q.k().open(o); }); see(w, 900.0); }
    for (int i = 0; i < KS::PARTS; ++i) { msg([&] { q.k().open(KS::Settings, i); }); see("set" + String(i)); }
    msg([&] { q.k().open(KS::Nothing); q.w().go(clear::Window::Pattern); });
    see("p-empty");
    drawn(q);
    see("p-next");
    const auto frame = [&](int l, int st) { msg([&] { auto& s = q.w().steps(); s.none(); s.take(l); if (st >= 0) s.frame(l, l, st, st); s.cursor = st; }); };
    for (int l = 0; l < Steps::Lanes; ++l) for (int st : { -1, l == Steps::Kick ? 8 : l == Steps::Snare ? 4 : l == Steps::Hat ? 2 : 28 }) { frame(l, st); see("p-" + String(Steps::name(l)) + String(st + 1)); }
    msg([&] { pat(q).pick(true); }), see("p-pick"), msg([&] { pat(q).pick(false); });
    for (int l : { (int) Steps::Kick, (int) Steps::Break }) {
        frame(l, -1);
        for (int t = 0; t < 5; ++t) { msg([&] { pat(q).open(PS::This, t); }); see("t" + String(t) + "-" + Steps::name(l)); }
    }
    for (int i = 0; i < 3; ++i) { msg([&] { pat(q).open(PS::This, PS::Sounds, i); }); see("list" + String(i), 900.0); }
    msg([&] { pat(q).open(PS::More); }), see("more");
    frame(Steps::Break, 4), msg([&] { pat(q).open(PS::Slice); }), see("slice");
    msg([&] { pat(q).open(PS::Nothing); pat(q).look(16, 16); }), see("p-16"), msg([&] { pat(q).look(0, 0); });
    msg([&] { q.w().play(); }), see("plays", 700.0), msg([&] { q.w().patterns().go(1); }), see("waits", 100.0);
    msg([&] { pat(q).drop(); }), see("drop", 200.0);
    judged();
    std::printf("   %d places looked at, skin %d, %d x %d\n", n, skin, W[z][0], W[z][1]);
    return 0;
}
// each window opened again at the smallest size it was left at: laid out, not empty (2 Jan 2027: it was)
int smallest(const juce::StringArray& a)
{
    Plain q(a, 800, 520);
    for (int k = 0; k < 2; ++k) {
        msg([&] { kept().setValue("oneClear", k == 0), kept().setValue("oneW", 800), kept().setValue("oneH", 520); });
        q.shut(), q.open();
        int w = 0, h = 0;
        msg([&] { juce::Component* c = q.e->clear(); if (c == nullptr) c = q.e->main(); w = c->getWidth(), h = c->getHeight(); });
        check(w >= 800 && h >= 520, String(k == 0 ? "the clear window" : "the window of one view") + " opened at 800 x 520: " + String(w) + " x " + String(h));
    }
    return 0;
}
wins::Test a6("clearsmall", smallest);
// a button of the clear window's by its words, one of the window's own by their start
clear::Big* big(juce::Component& k, const String& t)
{
    for (auto* q : k.getChildren()) {
        if (! q->isVisible()) continue;
        if (auto* b = dynamic_cast<clear::Big*>(q)) if (b->words[0] == t) return b;
        if (auto* b = big(*q, t)) return b;
    }
    return nullptr;
}
juce::Button* plain(juce::Component& k, const String& t)
{
    for (auto* q : k.getChildren()) {
        if (! q->isVisible()) continue;
        if (auto* b = dynamic_cast<juce::Button*>(q)) if (b->getButtonText().startsWith(t)) return b;
        if (auto* b = plain(*q, t)) return b;
    }
    return nullptr;
}
// the first opening: its page, where each of its buttons leads; then what isn't built yet, opened in the window of one view, and back where the hand was
int first(const juce::StringArray& a)
{
    Plain q(a);
    const auto there = [&] { bool b = false; msg([&] { b = q.e->clear() != nullptr && big(*q.e->clear(), "START") != nullptr; }); return b; };
    const auto again = [&](int w, int h) { msg([&] { kept().setValue("helloSeen", false), kept().setValue("importAsked", false), kept().setValue("oneClear", true), kept().setValue("oneW", w), kept().setValue("oneH", h); }); q.shut(); msg([&] { q.r.p.seen = {}; }); q.open(); q.wait(600.0); };   // (seen: what was in hand when it was shut; a first opening has none)
    const auto press = [&](const String& t) { juce::Component* b = nullptr; msg([&] { b = q.e->clear() != nullptr ? (juce::Component*) big(*q.e->clear(), t) : nullptr; }); check(b != nullptr, "the first page has no " + t); if (b != nullptr) q.click(b); q.wait(500.0); };
    const auto back = [&](const String& w, int task) {
        juce::Component* b = nullptr;
        bool visit = false;
        msg([&] { visit = q.e->main() != nullptr && q.e->clear() == nullptr; b = plain(*q.e, "BACK TO "); });
        check(visit, w + ": it doesn't open"), check(b != nullptr, w + ": no way back");
        if (b == nullptr) return;
        q.click(b), q.wait(500.0);
        int at = -1;
        msg([&] { if (q.e->clear() != nullptr) at = (int) q.e->clear()->task(); });
        check(at == task, w + ", back: screen " + String(at) + ", not " + String(task));
    };
    q.r.skin(juce::SystemStats::getEnvironmentVariable("SKIN", "0").getIntValue());
    const int sizes[3][2] = { { 800, 520 }, { 1200, 750 }, { 1600, 1000 } };
    for (auto& z : sizes) {
        again(z[0], z[1]);
        check(there(), "a first opening at " + String(z[0]) + ": no first page");
        q.wait(700.0);
        msg([&] { wins::look(*q.e, "first"); tight(*q.e, "first"); });
        q.r.png("first-" + String(z[0]));
    }
    judged();
    press("START");
    check(! there(), "START: the first page stays");
    msg([&] { check(q.e->clear() != nullptr && q.e->clear()->task() == clear::Window::Kick, "START: not on KICK"); });
    q.shut(), q.open();
    check(! there(), "opened a second time: the first page again");
    again(1200, 750), press("PATTERN");
    msg([&] { check(q.e->clear() != nullptr && q.e->clear()->task() == clear::Window::Pattern, "PATTERN: not on PATTERN"); });
    for (auto* n : { "DRUMS", "BREAK", "FROM MY FM-1" }) { again(1200, 750), press(n); back("the first page, " + String(n), (int) clear::Window::Kick); check(! there(), String(n) + ", back: the first page again"); }
    // from each of the two screens, what isn't there yet
    for (int t : { (int) clear::Window::Kick, (int) clear::Window::Pattern }) {
        msg([&] { q.w().go((clear::Window::Task) t); });
        q.wait();
        for (auto* n : { "KEYS", "FX", "MIX" }) { q.click(n), q.wait(600.0); back(String(n) + " from " + String(t), t); }
        for (int k : { 1, 2, 4 }) { clear::Heads* h = nullptr; juce::Rectangle<int> r; msg([&] { h = dynamic_cast<clear::Heads*>(q.w().named("TABS")); if (h != nullptr) r = h->cell(k); }); check(h != nullptr && ! r.isEmpty(), "no tab " + String(k)); if (h != nullptr) { q.r.click(*h, r.toFloat().getCentre()); q.wait(600.0); back("tab " + String(k) + " from " + String(t), t); } }
    }
    return 0;
}
wins::Test a7("clearfirst", first);

wins::Test a1("clearkick", kickHand);
wins::Test a2("clearpages", kickPages);
wins::Test a3("clearsteps", stepsHand);
wins::Test a4("clearpanels", panelsHand);
wins::Test a5("clearlook", looks);
} // namespace
