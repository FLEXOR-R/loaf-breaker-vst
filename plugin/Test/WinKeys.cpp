// lbwin keys [DIR]: the keys, what the white ones play, the drop, with a real mouse; what the core does read back; the pictures beside the drawings (S/w47/d/e 1, 6, 7, 9).
#include "Win.h"
#include "../Source/win/Keys.h"

namespace
{
using namespace win;
using wins::Rig;
using wins::P;
using wins::check;
using wins::same;
using wins::msg;
using Pt = juce::Point<float>;
juce::File dirOf(const juce::StringArray& a) { return a.isEmpty() ? juce::File() : juce::File::getCurrentWorkingDirectory().getChildFile(a[0]); }

struct Row
{
    Rig& r;
    Keys& k;
    juce::Component& key(int n) { juce::Component* q = nullptr; msg([&] { q = &k.key(n); }); return *q; }
    juce::Component& box(const char* n) { juce::Component* q = nullptr; msg([&] { q = &k.named(n); }); return *q; }
    lb_model_t m() { lb_model_t a {}; msg([&] { a = r.x.m; }); return a; }
    lb_kkeys_t kk() { lb_kkeys_t a {}; msg([&] { a = r.x.kkeys; }); return a; }
    WhiteJob::Job job() { WhiteJob::Job j; msg([&] { j = WhiteJob::of(r.x)->now(); }); return j; }
    void holdRight(juce::Component& q) { r.down(q, q.getLocalBounds().toFloat().getCentre(), 0, true); }
};
void play(Rig& r, bool on)
{
    int now = 0;
    msg([&] { now = r.x.m.playing; });
    if ((now != 0) == on) return;
    r.p.send(P::CmdButton, LB_PLAY, 1); r.run(40.0); r.p.send(P::CmdButton, LB_PLAY, 0);
    r.until(1500.0, [&] { return (r.x.m.playing != 0) == on; });
}

int go(const juce::StringArray& args)
{
    Rig r(dirOf(args));
    wins::Kept<Keys> k;
    msg([&] { k = std::make_unique<Keys>(r.c); });
    r.show(*k, 1184, 64);
    Row h { r, *k };
    r.until(4000.0, [&] { return r.x.page[0].nf > 0 && r.x.wave.cols.size() > 0 && r.x.page[6].kind != 0; });
    r.run(200.0);
    for (int n = 0; n < 27; ++n) { const auto a = keyAt(n); check(keyNo(a.black, a.i) == n, "a key's number and back"); int core = -1; msg([&] { core = r.p.keyIndex(a.black, a.i); }); check(core == n, "the same as the core's"); }
    r.png("keys_open");

    // the right button held plays, from key to key; let go, nothing sounds
    h.holdRight(h.key(keyNo(false, 3)));
    check(r.until(1000.0, [&] { return r.x.m.key == 3; }), "right button held on white 4: the core plays it");
    r.png("keys_white4");
    r.drag(h.key(keyNo(false, 3)), h.key(keyNo(false, 3)).getLocalBounds().toFloat().getCentre() + Pt(116.0f, 0.0f), 6);
    check(r.until(1000.0, [&] { return r.x.m.key == 5; }), "slid two keys on: white 6");
    r.up();
    check(r.until(1000.0, [&] { return r.x.m.key < 0; }), "let go: no key down");
    check(r.go.h.kind == Hand::None, "played, not taken in hand");
    // left: in hand, silent
    r.click(h.key(keyNo(true, 5)));
    check(r.go.h == Hand { Hand::Keys, keyNo(true, 5), 0 }, "left click on black 6: in hand");
    msg([&] { k->handMoved(); });
    r.run(100.0);
    r.png("keys_hand");
    // a black key: its function is heard while it is down
    play(r, true);
    int fn = -1;
    msg([&] { fn = fnOf(r.x, 5, 0); });
    h.holdRight(h.key(keyNo(true, 5)));
    check(r.until(1000.0, [&] { return r.x.m.padon[5] != 0; }), "HALF SPEED, held: on");
    r.up();
    check(r.until(1000.0, [&] { return r.x.m.padon[5] == 0; }), "let go: off");

    // what the white keys play
    r.click(h.box("KICK KEYS"));
    check(r.until(2500.0, [&] { return WhiteJob::of(r.x)->now() == WhiteJob::KickKeys; }), "KICK KEYS: the machine is there");
    r.run(150.0);
    h.holdRight(h.key(keyNo(false, 8)));
    check(r.until(1000.0, [&] { return r.x.kkeys.held == 8; }), "white 9 held: its rhythm is heard");
    r.png("keys_kick");
    r.up();
    check(r.until(1000.0, [&] { return r.x.kkeys.held < 0; }), "let go: not any more");
    r.click(h.box("EFFECTS"));
    check(r.until(2500.0, [&] { return WhiteJob::of(r.x)->now() == WhiteJob::Effects; }), "EFFECTS: the machine is there");
    r.run(150.0);
    h.holdRight(h.key(keyNo(false, 1)));
    check(r.until(1000.0, [&] { return (r.x.page[1].ar_on >> 1 & 1) != 0; }), "white 2 held: RISE");
    r.png("keys_effects");
    r.up();
    check(r.until(1000.0, [&] { return r.x.page[1].ar_on == 0; }), "let go: no effect");
    for (const char* n : { "SLICES", "KICK KEYS", "SLICES", "EFFECTS", "KICK KEYS", "SLICES" }) {   // whatever the order
        r.click(h.box(n));
        const auto want = juce::String(n) == "SLICES" ? WhiteJob::Slices : juce::String(n) == "EFFECTS" ? WhiteJob::Effects : WhiteJob::KickKeys;
        check(r.until(2500.0, [&] { return WhiteJob::of(r.x)->now() == want; }), juce::String(n) + ", from anywhere");
        r.run(120.0);
    }
    check(h.kk().mode == 1, "back on the slices, KICK KEYS keeps its mode");

    // the drop
    r.go.h = {};
    msg([&] { k->handMoved(); });
    r.click(h.box("DROP"));
    check(r.until(3000.0, [&] { return r.x.drop.state != 0; }), "DROP: asked");
    check(r.until(5000.0, [&] { return r.x.drop.state == 2 && r.x.beat.drop > 0.05f; }), ".. it builds");
    r.png("keys_drop");
    r.run(600.0);
    r.count();
    r.run(1000.0);
    check(r.paints("DROP") <= 40, "the drop's bar alone moves: " + r.painted());
    check(r.paints("black key") == 0, "no black key is painted for it");
    r.click(h.box("DROP"));
    check(r.until(3000.0, [&] { return r.x.drop.state == 0; }), "one more press: it comes sooner");
    play(r, false);
    r.run(300.0);
    r.count();
    r.run(700.0);
    check(r.paints() == 0, "nothing moves, nothing is painted: " + r.painted());
    { const auto land = XModel::ad(3, 8, 2);   // (30 Dec 2026) its PATTERN left to chance: the button says so
      r.until(3000.0, [&] { return r.x.list(land, 0) != nullptr; });
      const auto words = [&] { juce::String w; msg([&] { if (auto a = h.box("DROP").createAccessibilityHandler()) w = a->getTitle(); }); return w; };
      msg([&] { r.p.hand("ANY", [](Core& k) { return k.dropDo(LB_DR_PATTERN, LB_DR_ANY, 0) != 0; }); });
      check(r.until(1500.0, [&] { return words() == "DROP INTO ANY PATTERN"; }), "a drop into any pattern: " + words());
      r.png("keys_drop_any");
      msg([&] { r.x.begin(land, 0); r.x.setText(land, 0, "SAME"); r.x.end(land, 0); });
      check(r.until(1500.0, [&] { return words().startsWith("DROP INTO P"); }), "and into the same one: " + words()); }

    // the other sizes, zooms and skins
    msg([&] { k->left = 216; });
    r.show(*k, 984, 60);
    r.run(100.0);
    r.png("keys_small");
    msg([&] { k->left = 300; });
    r.show(*k, 1584, 84);
    r.run(100.0);
    r.png("keys_big");
    msg([&] { k->left = 244; });
    r.show(*k, 1184, 64, 1.5f);
    r.run(100.0);
    r.png("keys_x15");
    r.skin(5);
    r.show(*k, 1184, 64);
    r.run(100.0);
    r.png("keys_paper");
    r.skin(0);
    msg([&] { k.reset(); });
    return 0;
}
wins::Test t { "keys", go };
}
