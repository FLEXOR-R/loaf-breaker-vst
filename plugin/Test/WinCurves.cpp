// lbwin curves [DIR [PART]]: what each setting does, drawn. Each picture's numbers against the core's own maths or against what the core plays; its handles pulled by a real
// mouse; what was painted for it.
#include "Win.h"
#include "../Source/win/Curves.h"

namespace
{
using namespace win;
using P = LoafBreakerProcessor;
using wins::Rig;
using wins::check;
using wins::same;
using wins::msg;
using Pt = juce::Point<float>;
XModel::Ad ad(int kind, int a, int b = 0, int c = 0) { return XModel::ad(kind, a, b, c); }
juce::String val(Rig& r, XModel::Ad a, int k) { juce::String s; msg([&] { s = r.x.val(a, k); }); return s; }
double num(Rig& r, XModel::Ad a, int k) { return XModel::read(val(r, a, k)).v; }
Pt mid(Handle& h) { Pt q; msg([&] { q = h.where(); }); return q; }
void put(Rig& r, XModel::Ad a, int k, const juce::String& v) { msg([&] { r.x.begin(a, k); r.x.setText(a, k, v); r.x.end(a, k); }); r.run(60.0); }
std::vector<float> data(Curve& q) { std::vector<float> d; msg([&] { d = q.data(); }); return d; }
void near(double got, double want, double by, const juce::String& what) { check(std::abs(got - want) <= by, what + ": " + juce::String(got, 3) + ", expected " + juce::String(want, 3)); }

void eqPart(Rig& r)
{
    std::unique_ptr<EqCard> e;
    msg([&] { e = std::make_unique<EqCard>(r.c); });
    r.show(*e, 344, 432);
    const auto low = ad(1, 89, 0, 1), midB = ad(1, 89, 0, 2);
    check(r.until(6000.0, [&] { return r.x.list(low, 0) && r.x.list(low, 1) && r.x.list(low, 2) && r.x.list(midB, 0) && r.x.list(midB, 1) && r.x.list(midB, 2); }), "the PRE EQ's lists come");
    put(r, midB, 0, "+5 DB"), put(r, midB, 1, "283HZ"), put(r, ad(1, 92, 0, 1), 0, "-2 DB");
    r.run(700.0);
    Eq* q = nullptr;
    msg([&] { q = &e->eq(); });
    // the LOW's ring: both ways, under the hand
    const Pt a = mid(*q->band(0).ring), by { 24.0f, -70.0f };
    r.count();
    r.down(*q, a);
    r.drag(*q, a + by, 10);
    r.run(60.0);
    r.png("curves_eq_pull", 2.0f);
    const auto at = mid(*q->band(0).ring);
    check((at - (a + by)).getDistanceFromOrigin() < 7.0f, "the ring stays under the hand: " + (at - a - by).toString());
    r.up();
    r.run(300.0);
    std::printf("  a pull of a band: %s\n", r.painted().toRawUTF8());
    const double db = num(r, low, 0), hz = num(r, low, 1);
    check(db > 5.0 && hz > 90.0, "up and to the right: " + val(r, low, 0) + " at " + val(r, low, 1));
    // the picture against the engine's band, five places
    auto d = data(*q);
    for (int i : { 10, 60, 90, 140, 220 }) {
        const double want = curve::bandDb(Eq::hz(i), hz, db, num(r, low, 2), 0) + curve::bandDb(Eq::hz(i), num(r, midB, 1), num(r, midB, 0), num(r, midB, 2), 0);
        near(d[(size_t) i], want, 1.0, "PRE EQ at " + juce::String(Eq::hz(i), 0) + " HZ");
    }
    r.undo();
    r.run(100.0);
    same(val(r, low, 0), "0 DB", "one UNDO for both ways");
    // its width: a mark pulled out, then ALT on the ring
    put(r, low, 0, "+7 DB");
    r.run(200.0);
    const double q0 = num(r, low, 2);
    const Pt m = mid(*q->band(0).wide[1]);
    r.pull(*q, m, { 30.0f, 0.0f });
    r.run(200.0);
    const double q1 = num(r, low, 2);
    check(q1 < q0, "a mark pulled outwards: wider, Q " + juce::String(q0) + " to " + juce::String(q1));
    const auto f1 = val(r, low, 1), g1 = val(r, low, 0);
    r.pull(*q, mid(*q->band(0).ring), { 0.0f, -60.0f }, juce::ModifierKeys::altModifier);
    r.run(200.0);
    check(num(r, low, 2) > q1 && val(r, low, 1) == f1 && val(r, low, 0) == g1, "ALT up: narrower, Q " + val(r, low, 2) + ", nothing else moved");
    r.png("curves_eq", 2.0f);
    // the others
    msg([&] { e->show(1); q = &e->eq(); });
    r.until(4000.0, [&] { return r.x.list(ad(1, 90, 0, 3), 0) && r.x.list(ad(1, 90, 0, 3), 1); });
    r.run(300.0);
    r.pull(*q, mid(*q->band(2).ring), { 20.0f, 40.0f });
    r.run(300.0);
    int in = 0;
    msg([&] { in = q->inHand(); });
    check(in == 2 && num(r, ad(1, 90, 0, 3), 0) < -4.0, "MID EQ, band 3 taken and pulled down: " + val(r, ad(1, 90, 0, 3), 0));
    r.png("curves_eq_mid", 2.0f);
    msg([&] { e->show(2); q = &e->eq(); });
    r.until(4000.0, [&] { return r.x.list(ad(1, 92, 0, 2), 0) && r.x.list(ad(1, 92, 0, 2), 1); });
    r.run(200.0);
    r.pull(*q, mid(*q->band(1).ring), { -40.0f, -40.0f });
    r.run(300.0);
    check(num(r, ad(1, 92, 0, 2), 0) > 3.0, "KICK EQ, its MID: " + val(r, ad(1, 92, 0, 2), 0) + " at " + val(r, ad(1, 92, 0, 2), 1));
    r.show(*e, 640, 520, 1.5f);
    r.skin(5);
    r.run(120.0);
    r.png("curves_eq_kick_paper_150");
    r.skin(0);
    // at rest: nothing is painted
    r.run(200.0);
    r.count();
    r.run(500.0);
    check(r.paints() == 0, "at rest nothing is painted: " + r.painted());
    std::unique_ptr<Eq> tile;
    msg([&] { tile = std::make_unique<Eq>(r.c, Eq::Pre, Form::Tile); });
    r.show(*tile, 120, 50);
    r.run(200.0);
    r.png("curves_eq_tile", 3.0f);
    msg([&] { tile.reset(); e.reset(); });
}

int go(const juce::StringArray& args)
{
    Rig r(args.isEmpty() ? juce::File() : juce::File::getCurrentWorkingDirectory().getChildFile(args[0]));
    const bool hid = Control::hidesMouse;
    Control::hidesMouse = false;
    const auto on = [&](const char* s) { return args.size() < 2 || args[1].contains(s); };
    if (on("eq")) eqPart(r);
    Control::hidesMouse = hid;
    return 0;
}
wins::Test t { "curves", go };
}
