// lbwin live [DIR]: the keys' page and the drops' list with a real mouse; what the core holds after, one UNDO a gesture, the paints, the pictures (S/w47/d/e 6, 9).
#include "Win.h"
#include "../Source/win/Live.h"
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
Pt mid(juce::Rectangle<int> r) { return r.toFloat().getCentre(); }

struct Page
{
    Rig& r;
    KeysPage& k;
    Keys& row;
    juce::Component& named(const char* n) { juce::Component* q = nullptr; msg([&] { q = k.named(n); }); check(q != nullptr, juce::String("there is ") + n); return q ? *q : (juce::Component&) k; }
    bool seen(const char* n) { bool b = false; msg([&] { auto* q = k.named(n); b = q != nullptr && q->isVisible() && k.getLocalBounds().contains(q->getBounds()); }); return b; }
    Pt cell(int fn) { juce::Rectangle<int> a; msg([&] { a = k.cellOf(fn); }); return mid(a); }
    Pt step(int key, int s) { juce::Rectangle<int> a; msg([&] { a = k.stepOf(key, s); }); return mid(a); }
    int fn(int b, int l) { int f = 0; msg([&] { f = fnOf(r.x, b, l); }); return f; }
    int number(const char* n) { int f = -9; msg([&] { for (int i = 0; i < 80; ++i) if (fnName(r.x, i) == n) { f = i; break; } }); return f; }
    void hand(int n, int layer = 0) { msg([&] { r.go.take({ Hand::Keys, n, layer }); k.handMoved(); row.handMoved(); }); r.run(120.0); }
    void sync() { msg([&] { k.handMoved(); row.handMoved(); }); }
};

int go(const juce::StringArray& args)
{
    Rig r(args.isEmpty() ? juce::File() : juce::File::getCurrentWorkingDirectory().getChildFile(args[0]));
    wins::Kept<KeysPage> k;
    wins::Kept<Keys> row;
    struct Both : juce::Component { juce::Component *a = nullptr, *b = nullptr; int low = 64; int left = 244; void resized() override { a->setBounds(left + 8, 0, getWidth() - left - 8, getHeight() - low - 6); b->setBounds(0, getHeight() - low, getWidth(), low); } };
    wins::Kept<Both> bothOwn { new Both };
    Both& both = *bothOwn;
    r.until(4000.0, [&] { return r.x.page[0].nf > 0 && r.x.wave.cols.size() > 0; });
    msg([&] { r.go.h = { Hand::Keys, keyNo(true, 5), 0 }; k = std::make_unique<KeysPage>(r.c); row = std::make_unique<Keys>(r.c); row->left = 244; row->handMoved(); both.a = k.get(), both.b = row.get(); both.addAndMakeVisible(*k); both.addAndMakeVisible(*row); });
    r.show(both, 1184, 345 + 70);
    Page p { r, *k, *row };
    r.run(400.0);
    r.png("live_page");
    const int freeze = p.number("FREEZE"), rev = p.number("REVERSE"), gate = p.number("GATE");
    const int was = p.fn(5, 0);

    // a click gives the function to the key in hand, one UNDO takes it back
    r.click(*k, p.cell(freeze));
    check(r.until(1000.0, [&] { return fnOf(r.x, 5, 0) == freeze; }), "FREEZE clicked: black 6 has it");
    r.run(150.0);
    r.png("live_given");
    r.undo();
    check(r.until(1000.0, [&] { return fnOf(r.x, 5, 0) == was; }), "one UNDO: HALF SPEED again");
    // carried onto another key
    { r.down(*k, p.cell(gate)); Pt to; msg([&] { auto& q = row->key(keyNo(true, 2)); to = k->getLocalPoint(&q, q.getLocalBounds().toFloat().getCentre()); }); r.drag(*k, to, 12); r.run(60.0); r.png("live_carried"); r.up(); }
    check(r.until(1000.0, [&] { return fnOf(r.x, 2, 0) == gate; }), "GATE carried onto black 3");
    r.undo();
    check(r.until(1000.0, [&] { return fnOf(r.x, 2, 0) != gate; }), "UNDO: black 3 as it was");
    // the layers
    r.click(p.named("WITH SEL"));
    r.run(100.0);
    r.click(*k, p.cell(rev));
    check(r.until(1000.0, [&] { return fnOf(r.x, 5, 1) == rev; }), "WITH SEL, REVERSE: black 6 has it there");
    check(p.fn(5, 0) == was, ".. and what it does alone stays");
    r.run(150.0);
    r.png("live_sel");
    r.click(*k, p.cell(-2));
    check(r.until(1000.0, [&] { return fnOf(r.x, 5, 1) < 0; }), "ITS OWN: the layer is empty again");
    r.click(p.named("OCT+"));
    r.run(60.0);
    r.click(*k, p.cell(freeze));
    check(r.until(1000.0, [&] { return fnOf(r.x, 12, 1) == freeze; }), "OCT+ with SEL: FREEZE");
    r.click(p.named("PRESSED ALONE"));
    p.hand(keyNo(true, 5));
    // tried: the right button held on a function that a key has
    { const int f = p.fn(0, 0); msg([&] { r.p.send(P::CmdButton, LB_PLAY, 1); }); r.run(40.0); msg([&] { r.p.send(P::CmdButton, LB_PLAY, 0); }); r.until(1500.0, [&] { return r.x.m.playing != 0; });
      r.down(*k, p.cell(f), 0, true); check(r.until(1000.0, [&] { return r.x.heard(f); }), "right button held on a function: heard"); r.up(); check(r.until(1500.0, [&] { return ! r.x.heard(f); }), "let go: not any more");
      check(p.fn(5, 0) == was, ".. and no key was given it"); }
    // a key's own setting (GATE's are numbers and words): a drag, one UNDO
    { const int f0 = p.fn(5, 0);
      msg([&] { r.p.viewEdit(1, 2, 5, 0, gate); });
      r.until(1000.0, [&] { return fnOf(r.x, 5, 0) == gate && juce::String::fromUTF8(r.x.key.fn) == "GATE"; });
      r.run(100.0);
      juce::String a, b;
      int line = -1;
      msg([&] { for (int i = 0; i < 4 && line < 0; ++i) if (r.x.key.name[i][0] != 0) line = i; if (line >= 0) a = juce::String::fromUTF8(r.x.key.val[line]); });
      check(line >= 0, "GATE has settings");
      juce::StringArray l;
      l = KeysPage::values(r.p, true, 5, juce::jmax(0, line));
      check(l.size() > 1 && l.contains(a), "every value of it is known, the one it has among them: " + l.joinIntoString(" "));
      r.png("live_gate");
      const int at0 = l.indexOf(a), d = at0 + 1 < l.size() ? 1 : -1;
      msg([&] { r.p.keyKnobTurn(1, 5, line, d); });
      check(r.until(1000.0, [&] { return juce::String::fromUTF8(r.x.key.val[line]) == l[at0 + d]; }), "a detent: the list's next one");
      msg([&] { r.p.keyKnobTurn(1, 5, line, -d); r.p.viewEdit(1, 2, 5, 0, f0); }); }
    r.until(1000.0, [&] { return fnOf(r.x, 5, 0) == was; });
    // the ARP key: its own effect
    { const int arp = p.number("ARP"); int at = -1; msg([&] { for (int i = 0; i < 11; ++i) if (fnOf(r.x, i, 0) == arp) at = i; });
      check(at >= 0, "a key has ARP");
      p.hand(keyNo(true, at));
      const auto val = [&] { return juce::String::fromUTF8(r.x.key.val[0]); };
      r.until(1000.0, [&] { return juce::String::fromUTF8(r.x.key.name[0]) == "EFFECT"; });
      juce::String e; msg([&] { e = val(); });
      check(p.seen("BLACK 0") && e.isNotEmpty(), "ARP in hand: its effect is shown, " + e);
      r.png("live_arp");
      msg([&] { r.p.keyKnobTurn(1, at, 0, 1); });
      check(r.until(1000.0, [&] { return val() != e; }), "another effect on it");
      r.run(800.0);
      r.undo();
      check(r.until(1000.0, [&] { return val() == e; }), "UNDO: " + e);
      p.hand(keyNo(true, 5)); }
    // (30 Dec 2026) GATE, DUB, REVERSE, FREEZE, HALF SPEED, RANDOM: one choice for the six, the drums too or not
    { const int gate = p.number("GATE"), was8 = fnOf(r.x, 7, 0);
      p.hand(keyNo(true, 7));
      msg([&] { r.p.viewEdit(1, 2, 7, 0, gate); });
      check(r.until(1500.0, [&] { return fnOf(r.x, 7, 0) == gate; }), "GATE on key 8");
      const auto q = XModel::ad(3, 9, 1, 7);
      r.until(3000.0, [&] { return r.x.list(q, 3) != nullptr; });
      check(p.seen("ROLLS") && r.x.val(q, 3) == "BREAK", "GATE in hand: it takes " + r.x.val(q, 3));
      r.png("live_gate");
      msg([&] { r.x.begin(q, 3); r.x.setText(q, 3, "BRK+DRUMS"); r.x.end(q, 3); });
      check(r.until(1500.0, [&] { return r.x.val(q, 3) == "BRK+DRUMS"; }), ".. the drums too");
      r.run(150.0);
      r.png("live_gate_drums");
      juce::String s; msg([&] { s = says(q, 3, "TAKES"); });
      check(s.startsWith("GATE, DUB"), "its sentence: " + s);
      msg([&] { r.x.begin(q, 3); r.x.setText(q, 3, "BREAK"); r.x.end(q, 3); r.p.viewEdit(1, 2, 7, 0, was8); });
      r.until(1500.0, [&] { return fnOf(r.x, 7, 0) == was8; });
      p.hand(keyNo(true, 5)); }
    // LAYOUT, K1's dial
    { const auto lay = XModel::ad(3, 9, 1, 0);
      std::array<int, 11> k0 {}, k1 {};
      const auto keys = [&] { std::array<int, 11> q {}; msg([&] { for (int i = 0; i < 11; ++i) q[(size_t) i] = fnOf(r.x, i, 0); }); return q; };
      juce::String l0;
      k0 = keys();
      msg([&] { l0 = r.x.val(lay, 0); r.x.whenListed(lay, 0, [&] { r.x.set(lay, 0, r.x.val(lay, 0) == "FLEXOR" ? 0 : 1); }); });
      check(r.until(1000.0, [&] { return r.x.val(lay, 0) != l0; }), "LAYOUT moves");
      r.run(800.0);
      k1 = keys();
      check(k1 != k0, ".. another layout's keys");
      r.png("live_layout");
      r.undo();
      r.run(300.0);
      check(keys() == k0, "UNDO: the keys as they were, " + l0); }
    { juce::String a; const auto home = XModel::ad(3, 0, 0); msg([&] { a = r.x.val(home, 1); }); r.pull(p.named("K2"), { 20.0f, 20.0f }, { 0.0f, -40.0f }); check(r.until(1000.0, [&] { return r.x.val(home, 1) != a; }), "K2 turned: BRK FLT moves"); r.undo(); check(r.until(1000.0, [&] { return r.x.val(home, 1) == a; }), "one UNDO: as it was"); }

    // ---- KICK KEYS
    p.hand(keyNo(false, 2));
    r.run(100.0);
    r.png("live_rhythms");
    lb_kkeys_t kk {};
    const auto now = [&] { msg([&] { kk = r.x.kkeys; }); return kk; };
    r.click(p.named("MODE 1"));
    check(r.until(2500.0, [&] { return WhiteJob::of(r.x)->now() == WhiteJob::KickKeys; }), "REPLACE: the white keys play the kicks");
    r.run(100.0);
    // the base can't be written: asked, and bank 1 taken
    now();
    if (kk.bank != 0) { msg([&] { r.p.hand("BANK", [](Core& c) { return c.kkeysDo(3, 0, 0) != 0; }); }); r.until(1000.0, [&] { return r.x.kkeys.bank == 0; }); }
    { const auto m0 = now().m[2]; r.click(*k, p.step(2, 3)); r.run(100.0); check(r.go.asked.size() == 1, "BASE: it asks"); check(now().m[2] == m0, ".. and nothing is written"); r.png("live_base"); r.key(juce::KeyPress(juce::KeyPress::escapeKey)); r.run(60.0); }
    msg([&] { r.p.hand("BANK", [](Core& c) { return c.kkeysDo(3, 1, 0) != 0; }); });
    r.until(1000.0, [&] { return r.x.kkeys.bank == 1; });
    r.run(800.0);
    { const auto m0 = now().m[2]; const int s = m0 & 8 ? 5 : 3;
      r.click(*k, p.step(2, s));
      check(r.until(1000.0, [&] { return r.x.kkeys.m[2] == (uint16_t) (m0 ^ 1 << s); }), "a step clicked: written, and that one alone");
      r.undo();
      check(r.until(1000.0, [&] { return r.x.kkeys.m[2] == m0; }), "UNDO");
      // painted across: one UNDO
      const auto m1 = now().m[4];
      const bool on = ! (m1 & 1);
      r.down(*k, p.step(4, 0)); r.drag(*k, p.step(4, 7), 14); r.up();
      check(r.until(1000.0, [&] { return (r.x.kkeys.m[4] & 0xff) == (on ? 0xff : 0) && (r.x.kkeys.m[4] >> 8) == (m1 >> 8); }), "drawn across eight steps");
      r.png("live_drawn");
      r.undo();
      check(r.until(1000.0, [&] { return r.x.kkeys.m[4] == m1; }), "one UNDO for the whole gesture");
      const int t0 = now().tri >> 6 & 1;
      r.click(*k, p.step(6, 16));
      check(r.until(1000.0, [&] { return (r.x.kkeys.tri >> 6 & 1) != t0; }), "T: triplets"); }
    check(r.until(500.0, [&] { return r.go.h.n == keyNo(false, 6); }), "the rhythm touched is the key in hand");
    { int w = -1; msg([&] { w = k->whiteKey(); }); check(w == 6, ".. and the page's"); }
    { const int l = now().lat; r.click(p.named("LATCH")); check(r.until(1000.0, [&] { return r.x.kkeys.lat != l; }), "LATCH"); r.click(p.named("LATCH")); r.until(1000.0, [&] { return r.x.kkeys.lat == l; }); }
    // held by the right button, a rhythm is heard
    r.down(*k, p.step(8, -1).withX(p.step(8, 0).x - 20.0f), 0, true);
    check(r.until(2500.0, [&] { return r.x.kkeys.held == 8; }), "right button held on a rhythm: it plays");
    r.up();
    check(r.until(1000.0, [&] { return r.x.kkeys.held < 0; }), "let go: no more");
    for (int i = 0; i < now().nmode; ++i) if (juce::String::fromUTF8(kk.modename[i]) == "CHAIN") {
        r.click(p.named(("MODE " + juce::String(i)).toRawUTF8()));
        check(r.until(1500.0, [&] { return r.x.kkeys.mode == i; }), "CHAIN");
        r.run(100.0);
        r.png("live_chain");
    }
    r.click(p.named("MODE 0"));
    check(r.until(2500.0, [&] { return WhiteJob::of(r.x)->now() == WhiteJob::Slices; }), "OFF: the slices");
    p.hand(keyNo(false, 15));
    r.png("live_key16");
    check(p.seen("16 PITCH"), "key 16: its three settings are shown");
    p.hand(keyNo(true, 5));
    // nothing moves: nothing is painted
    msg([&] { r.p.send(P::CmdButton, LB_PLAY, 1); }); r.run(40.0); msg([&] { r.p.send(P::CmdButton, LB_PLAY, 0); }); r.until(1500.0, [&] { return r.x.m.playing == 0; });
    r.run(500.0);
    r.count();
    r.run(700.0);
    check(r.paints() == 0, "nothing moves, nothing is painted: " + r.painted());
    // sizes, zooms, skins
    msg([&] { both.low = 60; row->left = both.left = 216; });
    r.show(both, 984, 247 + 66);
    r.run(120.0);
    r.png("live_small");
    p.hand(keyNo(false, 2));
    r.png("live_small_kk");
    check(p.seen("WHITE 3"), "small: a white key's four settings are all there");
    p.hand(keyNo(true, 5));
    msg([&] { both.low = 84; row->left = both.left = 300; });
    r.show(both, 1584, 484 + 90);
    r.run(120.0);
    r.png("live_big");
    msg([&] { both.low = 64; row->left = both.left = 244; });
    r.show(both, 1184, 345 + 70, 1.5f);
    r.run(120.0);
    r.png("live_x15");
    r.skin(5);
    r.show(both, 1184, 345 + 70);
    r.run(120.0);
    r.png("live_paper");
    r.skin(1);
    p.hand(keyNo(false, 2));
    r.png("live_blood_kk");
    r.skin(0);
    msg([&] { k.reset(); row.reset(); });
    return 0;
}
wins::Test t { "live", go };

// ================ the drops
int drops(const juce::StringArray& args)
{
    Rig r(args.isEmpty() ? juce::File() : juce::File::getCurrentWorkingDirectory().getChildFile(args[0]));
    r.until(4000.0, [&] { return r.x.page[5].kind == 6; });
    wins::Kept<Drops> d;
    msg([&] { d = std::make_unique<Drops>(r.c); });
    r.show(*d, 244, 415);
    std::shared_ptr<DropBank> b;
    msg([&] { b = DropBank::of(r.x); });
    r.until(3000.0, [&] { return b->have; });
    check(b->have, "the eight are read");
    r.run(100.0);
    r.png("drops_open");
    msg([&] { r.go.line = nullptr; });
    { double t = 0.0; msg([&] { t = wins::nowMs(); b->read(); t = wins::nowMs() - t; }); std::printf("drops: the eight read in %.1f ms\n", t); }
    juce::StringArray seen;
    msg([&] { for (auto& q : b->d) seen.addIfNotAlreadyThere(q.bars + " " + q.roll); });
    check(seen.size() >= 7, "each its own: " + seen.joinIntoString(", "));
    const auto tile = [&](int i) -> juce::Component& { juce::Component* q = nullptr; msg([&] { q = &d->tile(i); }); return *q; };
    const auto named = [&](const char* n) -> juce::Component& { juce::Component* q = nullptr; msg([&] { q = d->named(n); }); return *q; };
    // one in hand: the machine is on it, its page left again
    for (int n : { 3, 7, 0, 4 }) {
        r.click(tile(n));
        check(r.until(3000.0, [&] { return r.x.drop.sel == n; }), "drop " + juce::String(n + 1) + " in hand");
        check(r.until(2500.0, [&] { return WhiteJob::of(r.x)->now() == WhiteJob::Slices; }), ".. and the white keys play what they played");
        juce::String bars;
        msg([&] { bars = r.x.val(XModel::ad(3, 8, 4), 0); });
        same(bars, b->d[n].bars, ".. its bars as they were read");
    }
    check(r.go.h.kind == Hand::Drops && r.go.h.n == 4, "in the window's hand");
    r.png("drops_sweep");
    // its bars by the list, one UNDO, the tile follows
    { const auto was = b->d[4].bars;
      const auto a = XModel::ad(3, 8, 4);
      r.run(700.0);
      r.wheel(named("BARS"), { 100.0f, 10.0f }, 1.0f);
      r.run(120.0);
      juce::String s; msg([&] { s = r.x.val(a, 0); });
      same(s, was, "the wheel changes nothing");
      msg([&] { r.x.begin(a, 0); r.x.setText(a, 0, "8"); r.x.end(a, 0); });
      check(r.until(1000.0, [&] { return b->d[4].bars == "8"; }), "8 bars: its tile says so");
      r.run(700.0);
      r.undo();
      check(r.until(1000.0, [&] { return b->d[4].bars == was; }), "UNDO"); }
    // carried onto another: a copy
    { r.click(tile(1)); r.until(3000.0, [&] { return r.x.drop.sel == 1; }); r.until(2500.0, [&] { return WhiteJob::of(r.x)->now() == WhiteJob::Slices; }); r.run(200.0);
      juce::Component &f = tile(4), &t2 = tile(5);
      Pt to; msg([&] { to = f.getLocalPoint(&t2, t2.getLocalBounds().toFloat().getCentre()); });
      r.down(f, f.getLocalBounds().toFloat().getCentre()); r.drag(f, to, 10); r.run(60.0); r.png("drops_carried"); r.up();
      check(r.until(6000.0, [&] { return b->d[5] == b->d[4]; }), "drop 5 carried onto drop 6: the same build");
      r.run(300.0); }
    // (30 Dec 2026) its four parts: every row in the panel, none over another; EFFECT, what may come list by list (VERSION 45), how far each drop's kick moves
    const auto partIs = [&](int i, const char* png) {
        juce::Point<float> at;
        msg([&] { auto& t = dynamic_cast<Tabs&>(*d->named("PARTS")); at = t.cell(i).toFloat().getCentre(); });
        r.click(named("PARTS"), at);
        r.run(100.0);
        r.png(png);
        juce::String bad;
        msg([&] {
            std::vector<juce::Component*> v;
            for (auto* k : d->getChildren()) if (k->isVisible()) v.push_back(k);
            for (size_t a = 0; a < v.size(); ++a) {
                if (! d->getLocalBounds().contains(v[a]->getBounds())) bad << "out " << v[a]->getBounds().toString() << "; ";
                for (size_t b = a + 1; b < v.size(); ++b) if (v[a]->getBounds().intersects(v[b]->getBounds())) bad << v[a]->getBounds().toString() << " over " << v[b]->getBounds().toString() << "; ";
            }
        });
        check(bad.isEmpty(), juce::String(png) + ": its rows apart and in the panel " + bad);
    };
    for (int h : { 415, 560 }) {
        if (h > 500) r.show(*d, 300, h);
        for (int i = 0; i < 4; ++i) partIs(i, (juce::String(h > 500 ? "drops_tall_" : "drops_part_") + juce::String(i)).toRawUTF8());
    }
    r.show(*d, 200, 380);
    for (int i = 0; i < 4; ++i) partIs(i, ("drops_small_" + juce::String(i)).toRawUTF8());
    r.show(*d, 244, 415);
    { r.click(tile(2)), r.until(3000.0, [&] { return r.x.drop.sel == 2; }), r.until(2500.0, [&] { return WhiteJob::of(r.x)->now() == WhiteJob::Slices; });
      r.run(700.0);
      partIs(3, "drops_chance");
      auto& k = named("BOXES");
      const auto a = XModel::ad(3, 8, 2), e = XModel::ad(3, 8, 10), ch = XModel::ad(3, 8, 11);
      r.until(3000.0, [&] { return r.x.list(a, 1) != nullptr && r.x.list(a, 2) != nullptr && r.x.list(e, 0) != nullptr && r.x.list(ch, 0) != nullptr; });
      const auto set = [&](XModel::Ad q, int n, const char* w) { msg([&] { r.x.begin(q, n); r.x.setText(q, n, w); r.x.end(q, n); }); r.run(120.0); };
      const auto box = [&](const juce::String& w) {      // (where the box with this word is, in the boxes)
          int n = -1;
          msg([&] { for (int i = 0; i < r.x.drop.of.n; ++i) if (juce::String::fromUTF8(r.x.drop.of.box[i]).trim() == w) n = i; });
          return n; };
      const auto press = [&](int i, bool rightOne = false) { juce::Point<float> at; msg([&] { at = d->boxAt(i).toFloat().getCentre(); }); if (rightOne) r.right(k, at); else r.click(k, at); r.run(60.0); };
      const auto lit = [&] { uint32_t m = 0; msg([&] { m = r.x.drop.of.lit; }); return m; };
      set(ch, 0, "KICK");
      check(r.until(1500.0, [&] { return r.x.drop.list == LB_DR_KICK && r.x.drop.of.n == 21; }), "WHAT MAY COME on KICK: SAME and the twenty");
      check(lit() == 1u, "SAME alone lit");
      press(7);
      check(r.until(1500.0, [&] { return r.x.drop.of.lit == 1u << 7 && ! r.x.drop.of.chance; }), "KICK 7 pressed: always it, SAME gone");
      press(14), press(20);
      check(r.until(1500.0, [&] { return r.x.drop.of.lit == (1u << 7 | 1u << 14 | 1u << 20) && r.x.drop.know[LB_DR_KICK] == 1; }), "14 and 20 with it: by chance");
      r.run(700.0);
      press(14);
      check(r.until(1500.0, [&] { return r.x.drop.of.lit == (1u << 7 | 1u << 20); }), "14 out of it");
      r.png("drops_chance_kicks");
      r.run(700.0);
      r.undo();
      check(r.until(1500.0, [&] { return r.x.drop.of.lit == (1u << 7 | 1u << 14 | 1u << 20); }), "UNDO: 14 back in it");
      { juce::String v; msg([&] { d->part(2); }); r.until(1500.0, [&] { return r.x.val(a, 1) == "RANDOM 3"; }); msg([&] { v = r.x.val(a, 1); d->part(3); }); check(v == "RANDOM 3", "THEN KICK says it: " + v); }
      set(ch, 3, "IN TURN");
      check(r.until(1500.0, [&] { return r.x.drop.of.order == 1; }), "ORDER: IN TURN");
      { juce::String v; msg([&] { d->part(2); }); r.until(1500.0, [&] { return r.x.val(a, 1) == "IN TURN 3"; }); msg([&] { v = r.x.val(a, 1); d->part(3); }); check(v == "IN TURN 3", "THEN KICK says it too: " + v); }
      set(ch, 0, "PATTERN");
      r.until(1500.0, [&] { return r.x.drop.list == LB_DR_PATTERN; });
      { int none = -1; msg([&] { for (int i = 2; i < r.x.drop.of.n && none < 0; ++i) if (! (r.x.drop.of.there >> i & 1u)) none = i; });
        const auto was = lit(); press(none); check(none > 0 && lit() == was, "an empty pattern isn't put in"); r.png("drops_chance_patterns"); }
      set(ch, 0, "BREAK");
      check(r.until(1500.0, [&] { return r.x.drop.list == LB_DR_BREAK; }), "WHAT MAY COME on BREAK");
      { const int n0 = r.x.drop.of.n; press(2); press(n0 - 1);
        check(r.until(1500.0, [&] { return r.x.drop.of.lit == (4u | 1u << (n0 - 1)); }), "two of the FM-1's breaks");
        press(n0);                       // (+ BREAK: the library's)
        Menu* m = nullptr; msg([&] { m = Menu::now(); });
        check(m != nullptr, "+ BREAK opens the library's");
        r.png("drops_chance_library");
        if (m != nullptr) {
            int i = -1; juce::String w; msg([&] { for (int q = juce::jmax(0, m->lit()); q < m->size() && i < 0; ++q) if (box(m->textOf(q).upToLastOccurrenceOf(" ", false, false)) < 0 && box(m->textOf(q)) < 0) i = q, w = m->textOf(q); });
            juce::Rectangle<int> z; msg([&] { z = m->line(i); });
            r.click(*m, z.toFloat().getCentre()), r.run(100.0);
            r.run(200.0); if (box(w) < 0) w = w.upToLastOccurrenceOf(" ", false, false);
            check(r.until(1500.0, [&] { return box(w) > 0 && (r.x.drop.of.lit >> box(w) & 1u) != 0; }), w + ", another of the library, may come");
            const int at1 = box(w); r.png("drops_chance_breaks"); check(at1 > 0, "it has its box"); }
        Cargo q; q.kind = Cargo::Break, q.index = 20, q.name = "A BREAK";
        msg([&] { if (auto* t = dynamic_cast<Target*>(&k); t != nullptr && t->takes(q, { 5, 5 })) t->given(q, { 5, 5 }); });
        check(r.until(1500.0, [&] { int n = 0; for (int i = 0; i < r.x.drop.of.n; ++i) if (r.x.drop.of.place[i] == 22 && (r.x.drop.of.lit >> i & 1u)) ++n; return n == 1; }), "one let go on the boxes too"); }
      for (const char* w : { "ROLL", "SWEEP", "GAP", "EFFECT", "IN GAP", "ENTRY" }) {
          set(ch, 0, w);
          check(r.until(1500.0, [&] { return juce::String(r.x.drop.of.name) == w; }), juce::String("WHAT MAY COME on ") + w);
          r.run(700.0);
          press(1);
          check(r.until(1500.0, [&] { return (r.x.drop.of.lit >> 1 & 1u) != 0; }), ".. its second box");
          r.png((juce::String("drops_chance_") + juce::String(w).toLowerCase().replaceCharacter(' ', '_')).toRawUTF8());
          r.run(700.0); r.undo(); r.run(100.0);
      }
      set(ch, 0, "DROPS");
      check(r.until(1500.0, [&] { return r.x.drop.list == LB_DR_DROPS && r.x.drop.of.n == 8 && r.x.drop.of.lit == 1u << 2; }), "the DROPS themselves: the one in hand");
      press(2); r.run(60.0);
      check(lit() == 1u << 2, "the last one stays");
      press(5);
      check(r.until(1500.0, [&] { return r.x.drop.turns == (1u << 2 | 1u << 5); }), "DROP 3 and 6 come by chance");
      r.click(tile(7));
      check(r.until(1500.0, [&] { return r.x.drop.sel == 7 && r.x.drop.turns == (1u << 2 | 1u << 5); }), "DROP 8 looked at: 3 and 6 still come by chance");
      r.png("drops_chance_drops");
      r.click(tile(2)); r.until(1500.0, [&] { return r.x.drop.sel == 2; });
      set(e, 0, "REVERSE");
      check(r.until(1500.0, [&] { return r.x.val(e, 0) == "REVERSE"; }), "EFFECT on REVERSE");
      r.run(700.0); }
    partIs(2, "drops_lands");
    // the effects
    r.click(named("TABS"), { 180.0f, 12.0f });
    r.run(150.0);
    r.png("drops_effects");
    r.click(tile(7));
    check(r.until(1500.0, [&] { return r.x.page[1].ar_last == 7; }), "an effect in hand");
    check(r.until(500.0, [&] { return r.x.page[1].ar_on == 0; }), ".. and it isn't on");
    { auto& q = tile(1); r.down(q, q.getLocalBounds().toFloat().getCentre(), 0, true); check(r.until(1000.0, [&] { return (r.x.page[1].ar_on >> 1 & 1) != 0; }), "right button held: RISE is on"); r.png("drops_rise"); r.up(); check(r.until(1000.0, [&] { return r.x.page[1].ar_on == 0; }), "let go: off"); }
    int pages = 0;
    msg([&] { pages = r.x.page[1].ar_pages; });
    if (pages > 1) {                     // (FLEXOR's own edition: sixteen more)
        r.click(named("PAGES"), { 180.0f, 9.0f });
        r.until(1500.0, [&] { return r.x.page[7].ar_name[0][0] != 0; });
        r.run(100.0);
        r.click(tile(3));
        check(r.until(1500.0, [&] { return r.x.page[7].ar_last == 3; }), "EFFECTS 2: the fourth in hand");
        r.run(150.0);
        r.png("drops_effects2");
    }
    msg([&] { d->tab(0); d->part(0); });
    // it builds: the tile's bar alone moves
    msg([&] { r.p.send(P::CmdButton, LB_PLAY, 1); }); r.run(40.0); msg([&] { r.p.send(P::CmdButton, LB_PLAY, 0); }); r.until(1500.0, [&] { return r.x.m.playing != 0; });
    r.run(200.0);
    msg([&] { r.p.viewEdit(6, 2, 0, 0, 0); });
    if (r.until(5000.0, [&] { return r.x.drop.state == 2 && r.x.beat.drop > 0.05f; })) {
        r.png("drops_builds");
        r.count();
        r.run(500.0);
        check(r.paints("drop") <= 40, "the building one alone is painted: " + r.painted());
        msg([&] { r.p.viewEdit(6, 2, 0, 0, 0); });
    } else check(false, "it builds");
    r.show(*d, 216, 313);
    r.run(100.0);
    r.png("drops_small");
    r.show(*d, 300, 580);
    r.run(100.0);
    r.png("drops_big");
    r.show(*d, 244, 415, 1.5f);
    r.skin(5);
    r.run(100.0);
    r.png("drops_x15_paper");
    r.skin(0);
    msg([&] { d.reset(); });
    return 0;
}
wins::Test t2 { "drops", drops };
}
