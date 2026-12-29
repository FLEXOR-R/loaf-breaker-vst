// lbwin patterns [DIR]: the patterns' line, what a pattern brings, the chain, with a real mouse: each gesture read back in the core; the pictures beside the drawings
// (S/w47/d/e 1, 4, 7, 9).
#include "Win.h"
#include "../Source/win/Patterns.h"
#include "../Source/win/Menu.h"

namespace
{
using namespace win;
using wins::Rig;
using wins::P;
using wins::check;
using wins::same;
using wins::msg;
using Pt = juce::Point<float>;

struct Hand2
{
    Rig& r;
    Patterns& g;
    lb_chains_t chains() { lb_chains_t c {}; r.p.silent(false, [&](Core& k) { k.chains(&c); }); return c; }
    juce::String chain(int c = 0) { r.run(40.0); const auto q = chains(); juce::String s; for (int i = 0; i < 8; ++i) if (q.it[c][i]) s += juce::String((int) q.it[c][i]) + " "; return s.trim(); }
    std::array<int, 3> owns(int p) { r.run(40.0); uint8_t o[64][3] {}; r.p.silent(false, [&](Core& k) { k.patOwns(&o[0][0]); }); return { o[p][0], o[p][1], o[p][2] }; }
    juce::MemoryBlock pat(int p) { juce::MemoryBlock b; r.p.silent(false, [&](Core& k) { b.setSize(k.patSize()); k.patRead(nullptr, 0, p, static_cast<uint8_t*>(b.getData())); }); return b; }
    Pt mid(juce::Rectangle<int> q) { return q.toFloat().getCentre(); }
    Pt tile(int p) { Pt a; msg([&] { a = mid(g.tile(p)); }); return a; }
    Pt place(int i) { Pt a; msg([&] { a = mid(g.place(i)); }); return a; }
    void click(Pt a) { r.click(g, a); r.run(40.0); }
    void press(const char* n) { juce::Component* k = nullptr; msg([&] { k = g.named(n); }); check(k != nullptr, juce::String("a button called ") + n); if (k != nullptr) r.click(*k); r.run(40.0); }
    void carry(Pt a, Pt b) { r.down(g, a); r.drag(g, b, 12); r.up(); r.run(60.0); }
    void set(const char* n, int i) { msg([&] { if (auto* k = dynamic_cast<Control*>(g.named(n))) { k->v->begin(); k->v->set(i); k->v->end(); } else check(false, juce::String("a field called ") + n); }); r.run(60.0); }
};
void play(Rig& r) { r.p.send(P::CmdButton, LB_PLAY, 1); r.run(40.0); r.p.send(P::CmdButton, LB_PLAY, 0); r.run(60.0); }
juce::File dirOf(const juce::StringArray& a) { return a.isEmpty() ? juce::File() : juce::File::getCurrentWorkingDirectory().getChildFile(a[0]); }

int go(const juce::StringArray& args)
{
    Rig r(dirOf(args));
    wins::Kept<Patterns> g;
    msg([&] { g = std::make_unique<Patterns>(r.c); });
    r.show(*g, 940, Patterns::wantedHeight(false));
    r.run(300.0);
    Hand2 h { r, *g };
    // some steps in P1, then P2 and P3 from it
    r.p.hand("STEPS", [](Core& k) { for (int s = 0; s < 16; s += 4) k.step(1, 0, s, 0, 0); k.step(1, 1, 4, 0, 0); k.step(1, 1, 12, 0, 0); return true; });
    r.run(100.0);
    r.run(500.0);
    const auto one = h.pat(0);
    h.carry(h.tile(0), h.tile(1));
    check(h.pat(1) == one, "P1 pulled onto P2: a copy, bit for bit");
    r.undo();
    check(h.pat(1) != one, "UNDO: P2 as before");
    r.run(500.0);
    h.press("COPY");
    h.click(h.tile(2));
    r.until(2000.0, [&] { return r.x.seq.pat == 2; });
    msg([&] { check(r.x.seq.pat == 2, "a click, stopped: P3 is in hand"); });
    h.press("PASTE");
    check(h.pat(2) == one, "COPY, PASTE: P1 in P3");
    msg([&] { g->onto(0, 1); });
    // what it brings
    h.set("KICK", 5);
    check(h.owns(2)[0] == 5, "P3 brings KICK 5");
    h.set("BREAK", 3);
    check(h.owns(2)[1] == 3, ".. and a break");
    h.set("BRK SEQ", 1);
    check(h.owns(2)[2] == 255, ".. and THE BREAK in place of a BRK SEQ");
    r.run(500.0);
    h.set("BRK SEQ", 4);
    check(h.owns(2)[2] == 3, ".. and a BRK SEQ");
    r.undo();
    r.run(500.0);
    h.set("BRK SEQ", 0);
    check(h.owns(2)[2] == 0, "SAME: none");
    r.run(500.0);
    msg([&] {
        auto* t = g->getComponentAt(g->tile(1).getCentre());
        auto* q = dynamic_cast<Target*>(t);
        Cargo k; k.kind = Cargo::Kick; k.index = 7; k.name = "KICK 8";
        check(q != nullptr && q->takes(k, {}), "a tile takes a kick");
        if (q != nullptr) q->given(k, {});
    });
    check(h.owns(1)[0] == 8, "a kick let go on P2: its own");
    r.undo();
    check(h.owns(1)[0] == 0, "UNDO: none");
    r.run(500.0);
    // the chain: FLEXOR's three, the last twice
    h.carry(h.tile(0), h.place(0));
    same(h.chain(), "1 1 1 1", "one pattern: four times");
    h.carry(h.tile(1), h.place(1));
    same(h.chain(), "1 2 1 2", "two: twice");
    h.carry(h.tile(2), h.place(2));
    same(h.chain(), "1 2 3 3", "three: the last again, AUTO");
    r.run(100.0);
    r.png("patterns_4");
    msg([&] { check(g->place(3).isEmpty() == false && g->place(4).isEmpty(), "three of the hand and one AUTO"); });
    r.run(500.0);
    h.click(h.tile(3));
    r.until(2000.0, [&] { return r.x.seq.pat == 3; });
    r.run(500.0);
    h.click(h.place(3));                 // (a click on AUTO: the one in hand)
    same(h.chain(), "1 2 3 4", "the fourth takes AUTO's place");
    r.undo();
    same(h.chain(), "1 2 3 3", "UNDO: three and AUTO again");
    msg([&] { check(! g->place(3).isEmpty() && g->place(4).isEmpty(), "which is still told AUTO"); });
    r.run(500.0);
    msg([&] { g->link(8, 4); g->link(8, 5); });
    same(h.chain(), "1 2 3 5 6 6 6 6", "five: the last until the eighth");
    h.carry(h.place(0), h.place(2));
    same(h.chain(), "2 3 1 5 6 6 6 6", "one of its places pulled: moved");
    msg([&] { g->unlink(2); g->unlink(3); });
    same(h.chain(), "2 3 5 5", "two taken out: four places again");
    msg([&] { g->unlink(0); g->unlink(0); g->unlink(0); });
    same(h.chain(), "", "all taken out: empty");
    r.run(500.0);
    msg([&] {
        g->link(8, 0), g->link(8, 1);
        r.x.chains = {};                 // (what the window shows can be a moment behind: the next act begins from what the core has)
        g->link(8, 2);
    });
    same(h.chain(), "1 2 3 3", "three in a row, the window behind: none lost");
    h.set("THEN", 1);
    check(h.chains().then[0] == 1, "THEN NEXT");
    h.set("THEN", 0);
    // what is AUTO is in the project
    {
        r.until(3000.0, [&] { ChainMarks m; m.load(r.p.chainMarks.save()); return m.byHand(h.chains().it[0]) == 3; });
        const auto b = r.p.chainMarks.save();
        ChainMarks m;
        m.load(b);
        const auto q = h.chains();
        check(m.byHand(q.it[0]) == 3, "a project read back: three of the hand's, " + h.chain() + ", " + juce::String(m.byHand(q.it[0])));
        const uint8_t other[8] = { 9, 9, 9, 9, 0, 0, 0, 0 };
        check(m.byHand(other) == 4, "a chain that came from an FM-1: as it is, nothing AUTO");
    }
    // played: the chain goes along; a click asks for the next one, which blinks
    h.click(h.tile(0));
    h.press("PLAY");
    r.until(4000.0, [&] { return r.x.beat.playing != 0 && r.x.beat.chain == 0; });
    msg([&] { check(r.x.beat.playing != 0 && r.x.beat.chain == 0, "PLAY: the chain plays, from a stopped machine"); });
    h.press("STOP");
    r.until(2000.0, [&] { return r.x.beat.chain != 0; });
    msg([&] { check(r.x.beat.chain != 0, "STOP: the chain is let go"); });
    h.click(h.tile(4));
    msg([&] { check(g->asked() == 4 && r.x.seq.pat != 4, "a click while it plays: P5 waits for the loop's end"); });
    r.until(1000.0, [&] { return r.x.beat.bar64 % 32 < 4; });
    r.png("patterns_waits");
    r.count();
    const double t0 = juce::Time::getMillisecondCounterHiRes();
    r.run(1000.0);
    const double secs = juce::jmax(1.0, (juce::Time::getMillisecondCounterHiRes() - t0) / 1000.0);   // (LBWIN_SLOW: a longer one)
    std::printf("patterns: painted in a second of playing: %s\n", r.painted().toRawUTF8());
    check(r.paints("pattern") <= 24.0 * secs, "a second of playing: the one that waits blinks and the place moves, the others are not painted");
    check(r.until(6000.0, [&] { return r.x.seq.pat == 4; }), "then it plays");
    play(r);
    r.run(1200.0);
    r.count();
    r.run(700.0);
    check(r.paints() == 0, "at rest nothing is painted: " + r.painted());
    // an empty one, cleared, and the pictures
    msg([&] { g->clear(1); });
    r.run(60.0);
    check(h.pat(1) == h.pat(40), "CLEAR: as an empty one");
    h.click(h.tile(2));
    r.until(2000.0, [&] { return r.x.seq.pat == 2; });
    r.show(*g, 760, Patterns::wantedHeight(false));
    r.run(100.0);
    r.png("patterns_9_small");
    r.show(*g, 1284, Patterns::wantedHeight(true), 1.5f);
    msg([&] { g->link(8, 3); g->link(8, 4); });
    r.run(100.0);
    r.png("patterns_7_big");
    r.skin(5);
    r.show(*g, 940, Patterns::wantedHeight(false));
    r.run(100.0);
    r.png("patterns_paper");
    r.skin(0);
    msg([&] { g.reset(); });
    return 0;
}
wins::Test t { "patterns", go };
}
