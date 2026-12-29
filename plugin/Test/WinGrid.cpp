// lbwin grid [DIR]: the pattern written by hand, with a real mouse and keyboard: each gesture's result read back in the core, UNDO after it, what was painted for it,
// two hundred gestures at random and UNDO back to the first; the pictures beside the drawings (S/w47/d/e 1, 4, 7, 9).
#include "Win.h"
#include "../Source/win/Grid.h"

namespace
{
using namespace win;
using wins::Rig;
using wins::P;
using wins::check;
using wins::same;
using wins::msg;
using Pt = juce::Point<float>;
const int CTRL = juce::ModifierKeys::commandModifier, SHIFT = juce::ModifierKeys::shiftModifier;

struct Hand1                             // the grid in its window, a finger on its steps
{
    Rig& r;
    Grid& g;
    lb_seq_t core() { lb_seq_t q {}; r.p.silent(false, [&](Core& k) { k.seq(&q); }); return q; }   // (what the one that plays has: a read, no step of UNDO)
    juce::Component& a() { return g.lanes(); }
    Pt at(int l, int s) { Pt p; msg([&] { p = (g.cell(l, s) - g.lanes().getPosition()).toFloat().getCentre(); }); return p; }
    Pt bar(int s) { Pt p; msg([&] { p = { (float) (g.cell(0, s) - g.lanes().getPosition()).getX() + 3.0f, 8.0f }; }); return p; }
    void click(int l, int s, int mods = 0) { r.click(a(), at(l, s), mods); }
    void drag(int l, int s, int l1, int s1, int mods = 0) { r.down(a(), at(l, s), mods); r.drag(a(), at(l1, s1), 12); r.up(); }
    void frame(int l, int s, int l1, int s1) { drag(l, s, l1, s1, SHIFT); }
    juce::Component* tool(const char* n) { juce::Component* k = nullptr; msg([&] { k = g.tool(n); }); check(k != nullptr, juce::String("a tool called ") + n); return k; }
    void press(const char* n) { if (auto* k = tool(n)) r.click(*k); r.run(30.0); }
    void side(const char* n, bool plus) { if (auto* k = dynamic_cast<Stepper*>(tool(n))) { Pt p; msg([&] { p = k->side(plus).toFloat().getCentre(); }); r.click(*k, p); r.run(30.0); } }
    void choose(const char* n, int i) { if (auto* k = dynamic_cast<Choice*>(tool(n))) { Pt p; msg([&] { p = k->cell(i).toFloat().getCentre(); }); r.click(*k, p); r.run(30.0); } }
    juce::uint16 mask(int l, int b) { r.run(30.0); return core().mask[l][b]; }
    void esc() { r.key(juce::KeyPress(juce::KeyPress::escapeKey)); }
};
juce::String bits(juce::uint16 m) { juce::String s; for (int i = 0; i < 16; ++i) s += m >> i & 1 ? "x" : "."; return s; }
juce::MemoryBlock state(const lb_seq_t& q)
{
    juce::MemoryBlock b;
    b.append(q.bars, sizeof q.bars), b.append(q.mask, sizeof q.mask), b.append(q.sb, sizeof q.sb), b.append(q.note, sizeof q.note), b.append(q.brk, sizeof q.brk), b.append(q.hopen, sizeof q.hopen);
    return b;
}
void play(Rig& r) { r.p.send(P::CmdButton, LB_PLAY, 1); r.run(40.0); r.p.send(P::CmdButton, LB_PLAY, 0); r.run(40.0); }   // (PLAY, or STOP)
juce::File dirOf(const juce::StringArray& a) { return a.isEmpty() ? juce::File() : juce::File::getCurrentWorkingDirectory().getChildFile(a[0]); }

void drums(Hand1& h)
{
    auto& r = h.r;
    // a click puts it, another takes it, UNDO gives it back
    h.click(0, 0);
    same(bits(h.mask(0, 0)), "x...............", "a click puts a kick");
    h.click(0, 0);
    same(bits(h.mask(0, 0)), "................", "a click takes it");
    r.run(500.0);
    // a drag draws; the first step says whether it puts or takes
    h.drag(1, 4, 1, 11);
    same(bits(h.mask(1, 0)), "....xxxxxxxx....", "a drag draws snares");
    r.run(600.0);
    h.drag(1, 6, 1, 8);
    same(bits(h.mask(1, 0)), "....xx...xxx....", "a drag from a step that is on takes them");
    r.undo();
    same(bits(h.mask(1, 0)), "....xxxxxxxx....", "UNDO: a drag is one step of it");
    r.undo();
    same(bits(h.mask(1, 0)), "................", "UNDO: the first drag");
    // steps framed, an empty one set comes on
    h.click(0, 0);
    r.run(500.0);
    h.frame(0, 12, 0, 15);
    msg([&] { same(h.g.steps.what(), "KICK, STEPS 13 TO 16", "what is framed"); });
    h.choose("HITS IN THE STEP", 2);
    same(bits(h.mask(0, 0)), "x...........xxxx", "HITS given to empty steps puts them on");
    auto q = h.core();
    check((q.sb[0][12] & 3) == 2 && (q.sb[0][15] & 3) == 2 && (q.sb[0][0] & 3) == 0, "three hits in each step framed, and in no other");
    r.run(500.0);
    if (auto* k = h.tool("NOTE")) { r.pull(*k, { 10.0f, 8.0f }, { 0.0f, -40.0f }); r.run(40.0); }
    q = h.core();
    check(q.note[12] > 0 && q.note[12] == q.note[15] && q.note[0] == 0, "NOTE pulled: every step framed, " + juce::String((int) q.note[12]));
    r.run(500.0);
    if (auto* k = h.tool("CHANCE")) { r.pull(*k, { 10.0f, 8.0f }, { 0.0f, 30.0f }); r.run(40.0); q = h.core(); check((q.sb[0][13] >> 2 & 7) == 0, "CHANCE stays at 100% pulled down"); r.pull(*k, { 10.0f, 8.0f }, { 0.0f, -30.0f }); r.run(40.0); }
    q = h.core();
    check((q.sb[0][13] >> 2 & 7) > 0 && (q.sb[0][13] & 3) == 2, "CHANCE pulled up, its hits kept");
    r.undo(); r.undo();
    q = h.core();
    check((q.sb[0][13] >> 2 & 7) == 0 && q.note[13] == 0 && (q.sb[0][13] & 3) == 2, "UNDO twice: CHANCE, then NOTE, all the steps at once");
    // carried
    h.drag(0, 13, 0, 5);
    same(bits(h.mask(0, 0)), "x...xxxx........", "the frame pulled: moved");
    check((h.core().sb[0][4] & 3) == 2, "with its hits");
    h.r.down(h.a(), h.at(0, 5), CTRL); h.r.drag(h.a(), h.at(1, 13), 10); h.r.up();
    same(bits(h.mask(1, 0)), "............xxxx", "with CTRL onto the snare's lane: copied");
    same(bits(h.mask(0, 0)), "x...xxxx........", ".. the kick's are still there");
    h.esc();
    msg([&] { check(! h.g.steps.any(), "ESC: none is framed"); });
    // the next ones
    msg([&] { h.g.steps.take(0); h.g.steps.length(4); });
    r.run(60.0);
    h.click(2, 40);                      // (repeated: its step 9)
    same(bits(h.mask(2, 0)), "........x.......", "a click where the lane starts again: its own step");
    h.click(2, 8);
    h.choose("HITS IN THE STEP", 1);
    h.click(2, 2);
    q = h.core();
    check((q.sb[2][2] & 3) == 1 && (q.mask[2][0] & 4) != 0, "NEXT STEPS: the hat put has two hits");
    h.choose("HITS IN THE STEP", 0);
    r.run(500.0);
}
void lanes(Hand1& h)
{
    auto& r = h.r;
    msg([&] { h.g.steps.none(); h.g.steps.take(0); });
    h.press("CLEAR");
    h.press("4X4");
    same(bits(h.mask(0, 0)), "x...x...x...x...", "4X4");
    h.choose("BARS", 2);
    auto q = h.core();
    check(q.bars[0] == 4 && q.mask[0][3] == 0x1111, "4 BARS: the kick goes on in the new ones");
    h.side("ROTATE", true);
    same(bits(h.mask(0, 3)), ".x...x...x...x..", "ROTATE, the fourth bar too");
    h.side("ROTATE", false);
    h.side("HITS", true);
    check(juce::BigInteger((int) h.mask(0, 2)).countNumberOfSetBits() == 5, "HITS +: five a bar");
    h.side("HITS", false);
    same(bits(h.mask(0, 0)), "x...x...x...x...", "HITS -: four again, spread");
    // FLEXOR's four bars and a roll: the last beat framed, three hits
    h.frame(0, 60, 0, 63);
    h.choose("HITS IN THE STEP", 2);
    q = h.core();
    check(q.mask[0][3] == 0xF111 && (q.sb[0][63] & 3) == 2, "four bars and a roll at the end");
    if (auto* k = h.tool("NUDGE")) { r.pull(*k, { 10.0f, 8.0f }, { 0.0f, -30.0f }); r.run(60.0); }
    q = h.core();
    check((q.sb[0][60] >> 5 & 7) != 0 && (q.sb[0][60] & 3) == 2, "NUDGE pulled: " + juce::String(q.sb[0][60] >> 5 & 7) + ", its hits kept");
    h.press("COPY STEPS");
    h.esc();
    h.frame(0, 28, 0, 28);
    h.press("PASTE");
    q = h.core();
    check(q.mask[0][1] == 0xF111 && (q.sb[0][31] & 3) == 2, "COPY, PASTE at the frame's first step");
    h.esc();
    // a bar to all the others
    msg([&] { h.g.steps.take(0); h.g.steps.barToAll(1); });
    q = h.core();
    check(q.mask[0][0] == 0xF111 && q.mask[0][2] == 0xF111 && (q.sb[0][15] & 3) == 2, "BAR 2 TO ALL");
    msg([&] { h.g.steps.clearBar(2); });
    check(h.core().mask[0][2] == 0, "CLEAR BAR 3");
    // the ruler: every lane
    r.down(h.a(), h.bar(0)); r.drag(h.a(), h.bar(15) , 8); r.up();
    msg([&] { check(h.g.steps.sel[0] == 0xFFFF && h.g.steps.sel[4] == 0xFFFF, "along the ruler: a bar of every lane"); });
    h.esc();
    r.click(h.a(), h.bar(16));
    msg([&] { same(h.g.steps.what(), "KICK, STEPS 17 TO 32", "a bar's number: that bar of the lane in hand"); });
    h.esc();
    r.run(500.0);
}
void breaks(Hand1& h)
{
    auto& r = h.r;
    r.run(500.0);
    // a kit: the snare, the hat and the clap of one number, one step of UNDO
    const auto s0 = h.core();
    if (auto* k = dynamic_cast<Control*>(h.tool("KIT"))) msg([&] { k->v->set(2); });
    r.run(80.0);
    auto s1 = h.core();
    check(juce::String(s1.snd[1]).getTrailingIntValue() == 3 && juce::String(s1.snd[2]).getTrailingIntValue() == 3 && juce::String(s1.snd[3]).getTrailingIntValue() == 3, "KIT 3: " + juce::String(s1.snd[1]) + ", " + juce::String(s1.snd[2]) + ", " + juce::String(s1.snd[3]));
    r.undo();
    s1 = h.core();
    check(! std::strcmp(s0.snd[1], s1.snd[1]) && ! std::strcmp(s0.snd[3], s1.snd[3]), "UNDO: the three as before");
    r.run(500.0);
    h.click(4, 4);
    check(h.core().brk[4][0] == 0, "a click on the break: silent there");
    h.click(4, 4);
    check(h.core().brk[4][0] == 1, "again: as the loop");
    h.frame(4, 8, 4, 9);
    if (auto* k = dynamic_cast<Control*>(h.tool("SLICE"))) msg([&] { k->v->begin(); k->v->set(4); k->v->end(); });
    h.choose("TIMES", 1);
    h.press("REVERSE");
    auto q = h.core();
    check(q.brk[8][0] == 4 && q.brk[9][0] == 4 && (q.brk[8][2] & 7) == 3, "slice 3, twice, backwards, on the steps framed: " + juce::String((int) q.brk[8][0]) + " " + juce::String((int) q.brk[8][2]));
    r.run(120.0);
    msg([&] { check(r.x.look.s[8].slice == 2 && r.x.look.s[8].who == 1, "what is heard there says so"); });
    h.press("ROTATE"); // (between its two signs: nothing)
    h.press("REST");
    check(h.core().brk[9][0] == 0, "REST");
    h.press("AS THE LOOP");
    check(h.core().brk[9][0] == 1, "AS THE LOOP");
    h.esc();
    // up on a step: its pitch
    r.down(h.a(), h.at(4, 12)); r.drag(h.a(), h.at(4, 12) + Pt(0.0f, -30.0f), 10); r.up();
    r.run(40.0);
    check((int8_t) h.core().brk[12][1] > 0, "pulled up: its pitch, " + juce::String((int) (int8_t) h.core().brk[12][1]));
    // a slice let go on it
    msg([&] { Cargo k; k.kind = Cargo::Slice; k.index = 6; k.name = "7"; auto* t = dynamic_cast<Target*>(&h.a()); const auto p = h.g.cell(4, 20).getCentre() - h.g.lanes().getPosition(); check(t != nullptr && t->takes(k, p), "the lane takes a slice"); t->given(k, p); });
    check(h.core().brk[20][0] == 8, "a slice let go on a step is written there");
    msg([&] { h.g.steps.none(); h.g.steps.take(4); });
    h.press("CLEAR");
    r.run(500.0);
    // KEEP: what CHAOS plays, written; CHAOS out
    msg([&] { ++r.p.handsOn; r.x.turn(XModel::ad(3, 13, 1), 0, 100); --r.p.handsOn; });
    r.run(200.0);
    const auto before = r.x.look;
    int byChaos = 0;
    for (auto& k : before.s) byChaos += k.who == 4;
    check(byChaos > 0, "CHAOS has its say on " + juce::String(byChaos) + " steps");
    r.run(500.0);
    h.press("KEEP WHAT IS HEARD");
    r.run(200.0);
    int kept = 0, still = 0, off = 0;
    for (int i = 0; i < 32; ++i) { still += r.x.look.s[i].who == 4; kept += r.x.look.s[i].slice == before.s[i].slice; off += r.x.look.s[i].slice != before.s[i].slice && before.s[i].slice >= 0; }
    check(still == 0 && off == 0, "KEEP: written in the steps, CHAOS is out (" + juce::String(kept) + " of 32 the same)");
    r.undo();
    int back = 0;
    for (auto& k : r.x.look.s) back += k.who == 4;
    check(back == byChaos, "UNDO: CHAOS again");
    r.undo();
    r.run(500.0);
    msg([&] { h.g.steps.take(4); });
    h.press("CLEAR");
    q = h.core();
    bool all = true;
    for (auto& b : q.brk) all = all && b[0] == 1;
    check(all, "the break's lane cleared: as the loop");
    r.run(500.0);
}
// the break's lane as BRK SEQ's rows: drawn along one, each its own length
void rows(Hand1& h)
{
    auto& r = h.r;
    msg([&] { h.g.steps.none(); h.g.steps.take(4); h.g.bseqRows = true; h.g.raise(4); });
    r.run(60.0);
    auto st = [&](int i) { int v = 0; r.run(60.0); msg([&] { v = r.x.bseq.st[2][i]; }); return v; };
    const int was = st(3);
    h.click(4, 3);
    check((st(3) != 0) != (was != 0), "a click in the HAT row puts it or takes it");
    r.png("grid_rows");
    r.undo();
    check((st(3) != 0) == (was != 0), "UNDO: as before");
    r.run(500.0);
    msg([&] { h.g.bseqRows = false; h.g.raise(-1); });
}
// how a step shows what it has: its hits, its chance's height, its nudge's shift, its note; three lanes, and the keyboard's own step
void shown(Hand1& h)
{
    msg([&] {
        auto& s = h.g.steps;
        for (int l = 0; l < 4; ++l) { s.take(l); s.none(); s.clear(); }
        Plan p;
        for (int i = 0; i < 8; ++i) {
            StepVal v;
            v.on = true;
            v.hits = (uint8_t) (i < 4 ? i : 0), v.cond = (uint8_t) (i > 2 && i < 8 ? i - 2 : 0), v.nudge = (uint8_t) (i == 1 ? 3 : i == 6 ? 7 : 0), v.note = (int8_t) (i == 2 ? 7 : i == 5 ? -5 : 0);
            p.put(0, i * 2, v), p.put(1, i * 2, v), v.open = i % 2 == 1, p.put(2, i * 2, v);
        }
        s.write("STEPS", p);
        h.g.raise(1);
    });
    h.r.run(300.0);
    h.r.png("grid_steps");
    msg([&] { h.g.raise(-1); for (int l = 0; l < 3; ++l) { h.g.steps.take(l); h.g.steps.clear(); } });
    h.r.run(500.0);
}
void keys(Hand1& h)
{
    auto& r = h.r;
    using K = juce::KeyPress;
    msg([&] { h.g.steps.none(); h.g.steps.take(3); h.g.steps.clear(); });
    r.run(500.0);
    h.click(3, 0); h.click(3, 0);
    r.key(K(K::rightKey)); r.key(K(K::rightKey));
    r.key(K(K::returnKey));
    const auto was = h.mask(3, 0);
    check(juce::BigInteger((int) was).countNumberOfSetBits() == 1, "the arrows and ENTER write: " + bits(was));
    r.key(K('3'));
    int at = 0;
    while (at < 15 && ! (was >> at & 1)) ++at;
    check((h.core().sb[3][at] & 3) == 2, "3: three hits in it");
    r.key(K('A', CTRL, 'a'));
    msg([&] { check(h.g.steps.any() && h.g.steps.sel[3] != 0 && h.g.steps.sel[2] == 0, "CTRL A: the lane"); });
    r.key(K('X', CTRL, 'x'));
    check(h.mask(3, 0) == 0, "CTRL X: gone");
    r.key(K('V', CTRL, 'v'));
    check(h.mask(3, 0) == was, "CTRL V: back");
    r.run(520.0);
    r.key(K('Z', CTRL, 'z'));
    r.run(300.0);
    check(h.mask(3, 0) == 0 || h.mask(3, 0) == was, "CTRL Z");
    h.esc();
    r.run(500.0);
}
// two hundred gestures at random, then UNDO as far as it goes: the pattern as it was
void any(Hand1& h)
{
    auto& r = h.r;
    r.run(600.0);
    const auto first = state(h.core());
    juce::Random rnd(20261228);
    int done = 0;
    P::HistView before = r.x.hist;
    std::vector<juce::MemoryBlock> was;
    for (int i = 0; i < 200; ++i) {
        const int l = rnd.nextInt(5), s = rnd.nextInt(h.g.seen()), e = juce::jmin(h.g.seen() - 1, s + rnd.nextInt(9));
        switch (rnd.nextInt(12)) {
        case 0: case 1: case 2: h.click(l, s); break;
        case 3: h.drag(l, s, l, e); break;
        case 4: h.frame(l, s, juce::jmin(4, l + rnd.nextInt(2)), e); break;
        case 5: msg([&] { auto& t = h.g.steps; if (t.hand == 4) t.setBreak("BREAK STEP TIMES", [&](BrkVal& v) { v = { (uint8_t) rnd.nextInt(10), (int8_t) (rnd.nextInt(9) - 4), (uint8_t) rnd.nextInt(8) }; }); else t.setDrums("STEPS' HITS", [&](StepVal& v, int k) { v.sb((uint8_t) (rnd.nextInt(4) | rnd.nextInt(6) << 2 | rnd.nextInt(8) << 5)); if (k == 0) v.note = (int8_t) (rnd.nextInt(16) - 8); if (k == 2) v.open = rnd.nextBool(); }); }); break;
        case 6: msg([&] { h.g.steps.rotate(rnd.nextBool() ? 1 : -1); }); break;
        case 7: msg([&] { h.g.steps.hits(rnd.nextBool() ? 1 : -1); }); break;
        case 8: msg([&] { h.g.steps.copy(); }); break;
        case 9: msg([&] { h.g.steps.paste(s); }); break;
        case 10: msg([&] { auto& t = h.g.steps; if (t.hand < 4) t.length(1 << rnd.nextInt(3)); }); break;
        case 11: msg([&] { h.g.steps.carry(rnd.nextInt(9) - 4, rnd.nextInt(4), rnd.nextBool()); }); break;
        }
        r.run(12.0);
        ++done;
        // what the hand has is what the core has
        if (i % 20 == 19) {
            r.run(60.0);                 // (at once: what is drawn is still the hand's own, not read back)
            const auto a = state(h.core());
            juce::MemoryBlock b;
            msg([&] { b = state(h.g.steps.q); });
            if (a != b) { check(false, "gesture " + juce::String(i) + ": what the hand did isn't what the core has"); return; }
            r.run(450.0);
        }
    }
    check(done == 200, "200 gestures, the window and the core the same after each twenty");
    r.run(600.0);
    int n = 0;
    for (; n < 120 && state(h.core()) != first; ++n) { msg([&] { r.p.history(P::HistUndo); }); r.run(90.0); }
    check(state(h.core()) == first, "UNDO " + juce::String(n) + " times: the pattern of before");
    std::printf("grid: UNDO %d times after 200 gestures\n", n);
}

int go(const juce::StringArray& args)
{
    Rig r(dirOf(args));
    std::unique_ptr<Grid> g;
    msg([&] { g = std::make_unique<Grid>(r.c); });
    r.show(*g, 1184, Grid::wantedHeight(false));
    r.run(400.0);
    Hand1 h { r, *g };
    drums(h);
    lanes(h);
    breaks(h);
    rows(h);
    shown(h);
    keys(h);
    // the drawing 4: four bars, a roll framed, written slices
    msg([&] {
        auto& s = g->steps;
        s.none();
        for (int l = 0; l < 5; ++l) { s.take(l); s.clear(); if (l < 4) s.length(l == 0 ? 4 : l == 3 ? 4 : 2); }
        s.take(0); s.rhythm(0x1111, "4X4"); s.frame(0, 0, 60, 63); s.setDrums("HITS", [](StepVal& v, int) { v.hits = 2; });
        s.take(1); s.none(); s.rhythm(0x1010, "5+13"); s.take(2); s.rhythm(0x4444, "OFFBEAT"); s.take(3); s.frame(3, 3, 52, 52); s.setDrums("HITS", [](StepVal&, int) {}); s.frame(3, 3, 60, 60); s.setDrums("HITS", [](StepVal&, int) {});
        s.none();
        Plan p; p.put(4, { 4, 0, 3 }); p.put(12, { 12, 0, 0 }); p.put(20, { 4, 0, 0 }); p.put(28, { 12, 0, 6 });
        s.write("BREAK SLICES", p);
        s.take(0); s.frame(0, 0, 60, 63);
    });
    play(r);
    r.until(3000.0, [&] { return r.x.beat.bar64 >= 21 && r.x.beat.bar64 < 24; });
    r.png("grid_4");
    r.count();
    const double p0 = r.cpu();
    r.run(1000.0);
    const auto painted = r.painted();
    std::printf("grid: painted in a second of playing: %s; %.1f ms of the message thread\n", painted.toRawUTF8(), r.cpu() - p0);
    play(r);
    msg([&] { g->steps.none(); });
    r.run(1600.0);
    for (int i = 0; i < 8; ++i) { r.count(); r.run(400.0); if (r.paints() == 0) break; }   // (what was heard dies away: the level falls to nothing first)
    r.count();
    const double c0 = r.cpu();
    r.run(1000.0);
    check(r.paints() == 0, "at rest nothing is painted: " + r.painted());
    std::printf("grid: a second at rest: %.1f ms of the message thread\n", r.cpu() - c0);
    r.show(*g, 984, Grid::leastHeight());
    msg([&] { g->left = 216; g->resized(); g->steps.take(4); g->steps.frame(4, 4, 12, 13); });
    r.run(100.0);
    r.png("grid_9_small");
    r.show(*g, 1584, Grid::wantedHeight(true), 1.5f);
    msg([&] { g->left = 300; g->resized(); g->steps.none(); g->steps.take(1); });
    r.run(200.0);
    r.png("grid_7_big");
    r.skin(5);
    r.show(*g, 1184, Grid::wantedHeight(false));
    msg([&] { g->left = 244; g->resized(); g->steps.take(2); });
    r.run(200.0);
    r.png("grid_paper");
    r.skin(0);
    msg([&] { g.reset(); });
    return 0;
}
int goAny(const juce::StringArray& args)
{
    Rig r(dirOf(args));
    std::unique_ptr<Grid> g;
    msg([&] { g = std::make_unique<Grid>(r.c); });
    r.show(*g, 1184, Grid::wantedHeight(false));
    r.run(400.0);
    Hand1 h { r, *g };
    msg([&] { for (int l = 0; l < 4; ++l) { g->steps.take(l); g->steps.length(4); g->steps.rhythm(l == 0 ? 0x1111 : l == 1 ? 0x1010 : 0x4444, "RHYTHM"); } });
    any(h);
    msg([&] { g.reset(); });
    return 0;
}
wins::Test t { "grid", go }, u { "gridany", goAny };
}
