// lbwin curves [DIR [PART]]: what each setting does, drawn. Each picture's numbers against the core's own maths or against what the core plays; its handles pulled by a real
// mouse; what was painted for it.
#include "Win.h"
#include "../Source/win/Curves.h"
#include "../Source/win/Keys.h"
#include "../Source/win/Live.h"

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
juce::String val(Rig& r, XModel::Ad a, int k)
{
    juce::String s, was;
    msg([&] { s = r.x.val(a, k); });
    if (wins::slowness() > 1.0)          // (a machine lent, slow: a value is read once it has been the same for a quarter of a second)
        for (int same = 0, i = 0; same < 5 && i < 60; ++i) { r.run(20.0); was = s; msg([&] { s = r.x.val(a, k); }); same = s == was ? same + 1 : 0; }
    return s;
}
double num(Rig& r, XModel::Ad a, int k) { return XModel::read(val(r, a, k)).v; }
// (a machine that is busy answers a value a moment after the hand)
bool soon(Rig& r, XModel::Ad a, int k, bool (*f)(double)) { return r.until(2000.0, [&] { return f(XModel::read(r.x.val(a, k)).v); }); }
Pt mid(Handle& h) { Pt q; msg([&] { q = h.where(); }); return q; }
void put(Rig& r, XModel::Ad a, int k, const juce::String& v) { msg([&] { r.x.begin(a, k); r.x.setText(a, k, v); r.x.end(a, k); }); r.run(60.0); }
std::vector<float> data(Curve& q) { std::vector<float> d; msg([&] { d = q.data(); }); return d; }
void near(double got, double want, double by, const juce::String& what) { check(std::abs(got - want) <= by, what + ": " + juce::String(got, 3) + ", expected " + juce::String(want, 3)); }

void eqPart(Rig& r)
{
    wins::Kept<EqCard> e;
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
    check(soon(r, ad(1, 92, 0, 2), 0, [](double v) { return v > 3.0; }), "KICK EQ, its MID: " + val(r, ad(1, 92, 0, 2), 0) + " at " + val(r, ad(1, 92, 0, 2), 1));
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
    wins::Kept<Eq> tile;
    msg([&] { tile = std::make_unique<Eq>(r.c, Eq::Pre, Form::Tile); });
    r.show(*tile, 120, 50);
    r.run(200.0);
    r.png("curves_eq_tile", 3.0f);
    msg([&] { tile.reset(); e.reset(); });
}

// a pull of a handle: which way its settings went
void pulled(Rig& r, Curve& q, Handle& h, Pt by, const juce::String& what, bool under = true)
{
    const Pt a = mid(h);
    r.down(q, a);
    r.drag(q, a + by, 8);
    r.run(40.0);
    // (a machine that is busy answers a value late: the ring is where the core has it, then under the hand)
    if (under) for (int i = 0; i < 20 && (mid(h) - (a + by)).getDistanceFromOrigin() >= 8.0f; ++i) r.run(50.0);
    const Pt b = mid(h);
    if (under) check((b - (a + by)).getDistanceFromOrigin() < 8.0f, what + ": it stays under the hand, " + (b - a - by).toString());
}
double harmonic(const float* w, int n, int k)
{
    double a = 0.0, b = 0.0;
    for (int i = 0; i < n; ++i) a += w[i] * std::sin(2.0 * juce::MathConstants<double>::pi * k * i / n), b += w[i] * std::cos(2.0 * juce::MathConstants<double>::pi * k * i / n);
    return std::hypot(a, b) * 2.0 / n;
}
void kickPart(Rig& r)
{
    // DISTO's table: the core's own nine shapes, the one in hand among them, the place between two
    {
        wins::Kept<Shaper> q;
        msg([&] { q = std::make_unique<Shaper>(r.c); });
        r.show(*q, 400, 170);
        const auto wave = ad(1, 87);
        put(r, ad(1, 81), 0, "0"), put(r, ad(1, 80), 3, "40%");
        check(r.until(5000.0, [&] { return r.x.list(wave, 0) != nullptr && std::abs(r.x.shaper.each[3][0]) > 0.01f; }), "the nine shapes come from the core");
        for (int i : { 3, 6 }) {
            Pt at;
            msg([&] { at = q->shapes->cell(i).getCentre(); });
            r.click(*q->shapes, at);
            r.run(250.0);
            auto d = data(*q);
            float worst = 0.0f;
            for (int j = 0; j < 41; ++j) worst = juce::jmax(worst, std::abs(d[(size_t) j * 2] - d[(size_t) (162 + i * 41 + j)]));
            check(worst < 0.002f, "shape " + juce::String(i + 1) + " taken: DISTO's curve is it, " + juce::String(worst, 4));
            near(d[162 + 369], i / 8.0, 0.001, "and POSITION stands there, " + val(r, wave, 0));
        }
        r.png("curves_shaper", 2.0f);
        float step = 0.0f;
        msg([&] { step = q->shapes->cell(1).getX(); });
        r.count();
        pulled(r, *q, *q->between, { -step * 0.5f, 0.0f }, "POSITION between two");
        r.png("curves_shaper_pull", 2.0f);
        r.up();
        r.run(200.0);
        std::printf("  a pull of POSITION: %s\n", r.painted().toRawUTF8());
        const auto s = val(r, wave, 0);
        check(s.endsWith("50"), "half way from one to the next: " + s);
        const double g0 = num(r, wave, 1);
        r.pull(*q, mid(*q->gain), { 0.0f, -14.0f });
        r.run(200.0);
        check(num(r, wave, 1) > g0, "GAIN up: " + val(r, wave, 1));
        wins::Kept<Shaper> t;
        msg([&] { q.reset(); t = std::make_unique<Shaper>(r.c, Form::Tile); });
        r.show(*t, 44, 44);
        r.run(200.0);
        r.png("curves_shaper_tile", 4.0f);
        msg([&] { t.reset(); });
    }
    // HARM: what the wave drawn holds of each harmonic is what each says
    {
        wins::Kept<Harm> q;
        msg([&] { q = std::make_unique<Harm>(r.c); });
        r.show(*q, 400, 150);
        const auto a = ad(1, 83);
        put(r, a, 0, "40%"), put(r, a, 1, "-60%"), put(r, a, 3, "20%");
        r.run(150.0);
        Pt m;
        msg([&] { m = q->bar(2)->getLocalBounds().getCentre().toFloat(); });
        r.pull(*q->bar(2), m, { 0.0f, 30.0f });
        r.run(200.0);
        check(soon(r, a, 2, [](double v) { return v < -20.0; }), "the 4TH pulled down in its column: " + val(r, a, 2));
        auto d = data(*q);
        const double fund = harmonic(d.data() + 4, 128, 1);
        near(fund, 1.0, 0.01, "HARM: the body itself unchanged");
        for (int k = 0; k < 4; ++k) near(harmonic(d.data() + 4, 128, k + 2), std::abs(num(r, a, k)) * 0.01, 0.01, "HARM: how much of its " + juce::String(k + 2) + "th");
        r.png("curves_harm", 2.0f);
        for (int k = 0; k < 4; ++k) put(r, a, k, "OFF");
        msg([&] { q.reset(); });
    }
    // ENV: 5 times the drive at the hit, 5 times less after, 40 dB of the way in TIME
    {
        wins::Kept<Env> q;
        msg([&] { q = std::make_unique<Env>(r.c); });
        r.show(*q, 400, 130);
        const auto a = ad(1, 88);
        check(r.until(4000.0, [&] { return r.x.list(a, 1) && r.x.list(a, 2); }), "ENV's lists come");
        r.run(80.0);
        r.png("curves_env_off", 2.0f);
        put(r, a, 0, "ATTACK"), put(r, a, 1, "100%"), put(r, a, 2, "100 MS");
        r.run(150.0);
        auto d = data(*q);
        const double T = num(r, a, 2);
        near(d[0], 5.0, 0.01, "ENV, ATTACK: 5 times harder at the hit");
        near(20.0 * std::log10((d[48] - 0.2) / 4.8), -40.0 * 100.0 / T, 1.0, "ENV: at 100 ms");
        near(d[96], 0.2, 0.05, "ENV: 5 times less at its end");
        pulled(r, *q, *q->grip, { 40.0f, 14.0f }, "ENV");
        r.png("curves_env", 2.0f);
        r.up();
        check(num(r, a, 2) > T && num(r, a, 1) < 100.0, "longer, less deep: " + val(r, a, 2) + ", " + val(r, a, 1));
        put(r, a, 0, "TAIL");
        r.run(150.0);
        d = data(*q);
        check(d[0] < 1.0f && d[96] > 1.0f, "TAIL: the other way round");
        pulled(r, *q, *q->grip, { 0.0f, -10.0f }, "ENV, TAIL");
        r.up();
        r.run(100.0);
        r.png("curves_env_tail", 2.0f);
        put(r, a, 0, "OFF");
        msg([&] { q.reset(); });
    }
    // XSUB: the two sides cross at -6 dB and sum flat
    {
        wins::Kept<SubSplit> q;
        msg([&] { q = std::make_unique<SubSplit>(r.c); });
        r.show(*q, 400, 140);
        const auto a = ad(1, 85);
        check(r.until(4000.0, [&] { return r.x.list(a, 0) && r.x.list(a, 1); }), "XSUB's lists come");
        r.run(80.0);
        r.png("curves_sub_off", 2.0f);
        put(r, a, 0, "120HZ");
        r.run(150.0);
        auto d = data(*q);
        for (int i : { 5, 30, 55, 80, 110 }) {
            const double lo = std::pow(10.0, d[(size_t) i] / 20.0), hi = std::pow(10.0, d[(size_t) i + SubSplit::N] / 20.0);
            near(20.0 * std::log10(lo + hi), 0.0, 0.1, "XSUB: the two sides sum flat at " + juce::String(SubSplit::hz(i), 0) + " HZ");
        }
        const int x = juce::roundToInt(std::log(num(r, a, 0) / 20.0) / std::log(50.0) * (SubSplit::N - 1));
        near(d[(size_t) x], -6.0, 1.0, "XSUB: where they cross");
        pulled(r, *q, *q->grip, { 45.0f, -12.0f }, "XSUB");
        r.png("curves_sub", 2.0f);
        r.up();
        check(num(r, a, 0) > 120.0 && num(r, a, 1) > 100.0, "higher, louder: " + val(r, a, 0) + ", " + val(r, a, 1));
        r.pull(*q, mid(*q->grip), { -395.0f, 0.0f });
        r.run(150.0);
        same(val(r, a, 0), "OFF", "pulled to its left end: off");
        put(r, a, 1, "100%");
        msg([&] { q.reset(); });
    }
    // PITCH: the drawn fall against the periods of the SUB the core plays
    {
        wins::Kept<Pitch> q;
        msg([&] { q = std::make_unique<Pitch>(r.c); });
        r.show(*q, 400, 150);
        const auto a = ad(1, 72);
        check(r.until(4000.0, [&] { return r.x.list(a, 0) && r.x.list(a, 1); }), "PITCH's lists come");
        XModel::View sub(r.x, [](const XModel::Moved&) {});
        msg([&] { sub.show({ ad(1, 71) }); });
        check(r.until(4000.0, [&] { return r.x.val(ad(1, 71), 1).isNotEmpty(); }), "the SUB's note is known");
        put(r, a, 0, "0"), put(r, a, 1, "120 MS");
        // (the note it falls to, as it plays it: its turns from 250 to 400 ms)
        // where it comes up through 0, once a turn: what its shape adds over its own note taken off first (two poles at 60 HZ, their delay given back)
        auto turnsOf = [](const P::Pic* p, double ms) {
            std::vector<double> t;
            if (p == nullptr || p->n < 100) return t;
            const double dt = ms / p->n, k = 1.0 - std::exp(-juce::MathConstants<double>::twoPi * 60.0 * dt * 0.001);
            double a = 0.0, b = 0.0, was = 0.0, low = 0.0, most = 0.0;
            for (int i = 0; i < p->n; ++i) {
                a += (p->c[(size_t) i * 5 + 1] - a) * k, b += (a - b) * k;
                most = juce::jmax(most * (1.0 - dt / 60.0), std::abs(b)), low = juce::jmin(low, b);
                if (was < 0.0 && b >= 0.0 && low < -0.3 * most) t.push_back((i - 1 + was / (was - b)) * dt), low = 0.0;
                was = b;
            }
            return t;
        };
        double f0 = 0.0;
        {
            const P::PicAsk ask { .of = P::PicAsk::InHand, .i = 0, .ms = 400, .n = 1984, .block = nullptr, .part = 3 };
            std::shared_ptr<const P::Pic> p;
            wins::Look v(r.x);
            msg([&] { v->pictures({ ask }); });
            r.until(4000.0, [&] { p = r.x.pic(ask); return p != nullptr && p->n > 1000; });
            auto t = turnsOf(p.get(), 400.0);
            t.erase(std::remove_if(t.begin(), t.end(), [](double q) { return q < 200.0; }), t.end());
            check(t.size() > 3, "the SUB's note, heard over " + juce::String((int) t.size() - 1) + " turns");
            if (t.size() > 3) f0 = (double) (t.size() - 1) * 1000.0 / (t.back() - t.front());
            near(f0, val(r, ad(1, 71), 1).getDoubleValue(), 1.0, "it is the one written");
        }
        auto periods = [&](const juce::String& nm) {
            const P::PicAsk ask { .of = P::PicAsk::InHand, .i = 0, .ms = 90, .n = 1984, .block = nullptr, .part = 3 };
            std::shared_ptr<const P::Pic> was, p;
            wins::Look v(r.x);
            msg([&] { v->pictures({ ask }); });
            // (as it is once the change is in it: the same one twice, a while apart)
            for (int i = 0; i < 12 && (p == nullptr || p != was); ++i) { was = p; r.run(300.0); msg([&] { p = r.x.pic(ask); }); }
            check(p != nullptr, nm + ": the SUB alone is drawn");
            const double T = num(r, a, 1), dr = num(r, a, 0);
            auto d = data(*q);
            int n = 0;
            auto t = turnsOf(p.get(), 90.0);
            // (each turn's place: the poles hold a turn back by their phase at its pitch, the core all of it by its own delay)
            for (size_t i = 1; i < t.size(); ++i) {
                if (t[i - 1] < 6.0) continue;
                double hz = 1000.0 / (t[i] - t[i - 1]);
                const double late = 2.0 * std::atan(hz / 60.0) / (juce::MathConstants<double>::twoPi * hz) * 1000.0, at2 = (t[i] + t[i - 1]) * 0.5 - late - wave::onset(*p), x = at2 / q->span() * 96.0;
                const int j = juce::jlimit(0, 95, (int) x);
                const double drawn = d[(size_t) j] + (d[(size_t) j + 1] - d[(size_t) j]) * (x - j);
                near(drawn, 12.0 * std::log2(hz / f0), 1.5, nm + ", semitones over the note at " + juce::String(at2, 1) + " MS");
                ++n;
            }
            check(n >= 2, nm + ": " + juce::String(n) + " periods seen");
            msg([&] { v->pictures({}); });
            juce::ignoreUnused(T, dr, was);
        };
        periods("EXP");
        Pt k;
        msg([&] { k = q->curves->cell(1).getCentre(); });
        r.click(*q->curves, k);
        r.run(150.0);
        same(val(r, ad(1, 106), 1), "LINEAR", "its curve taken by a click");
        periods("LINEAR");
        put(r, ad(1, 106), 1, "SNAP");
        periods("SNAP");
        put(r, ad(1, 106), 1, "EXP");
        pulled(r, *q, *q->high, { 0.0f, -20.0f }, "DROP");
        r.up();
        pulled(r, *q, *q->time, { 50.0f, 0.0f }, "TIME", false);
        r.png("curves_pitch", 2.0f);
        r.up();
        check(num(r, a, 0) > 0.0 && num(r, a, 1) > 120.0, "higher, longer: " + val(r, a, 0) + ", " + val(r, a, 1));
        r.show(*q, 260, 100, 1.5f);
        r.skin(5);
        r.run(100.0);
        r.png("curves_pitch_paper_150");
        r.skin(0);
        msg([&] { q.reset(); });
    }
}

void write(const juce::File& f, const juce::Image& i) { f.deleteFile(); if (auto o = f.createOutputStream()) juce::PNGImageFormat().writeImageToStream(i, *o); }
// a slot's settings, all of them here and the same twice, a while apart: a machine that is busy brings them late
void settled(Rig& r, XModel::Ad slot)
{
    juce::String was;
    for (int i = 0; i < 40; ++i) {
        juce::String now;
        msg([&] {
            for (int pg = 0; pg < 2; ++pg)
                for (int k = 0; k < 4; ++k) {
                    const auto a = ad(slot.kind, slot.a, slot.b, pg);
                    const auto* l = r.x.list(a, k);
                    now << r.x.name(a, k) << r.x.val(a, k) << r.x.norm(a, k) << " " << r.x.index(a, k) << " " << (l != nullptr ? l->v.joinIntoString("/") : juce::String()) << ";";
                    if (l != nullptr && l->v.size() > 1 && r.x.name(a, k).isNotEmpty() && r.x.norm(a, k) < 0.0f) now << i;   // (the list of the effect before)
                }
        });
        if (now == was) return;
        was = now;
        r.run(60.0);
    }
}
void effect(Rig& r, XModel::Ad slot, const juce::String& name)
{
    r.until(4000.0, [&] { return r.x.effects(slot) != nullptr && r.x.effects(slot)->v.size() > 1; });
    msg([&] { if (const auto* l = r.x.effects(slot)) for (int i = 0; i < l->v.size(); ++i) if (l->v[i] == name) r.x.setEffect(slot, i); });
    r.run(120.0);
    settled(r, slot);
}
// (a machine that is busy: its page, and its list when it has one, may still be on their way)
float gauge(Rig& r, XModel::Ad a, int k)
{
    r.until(3000.0, [&] { const auto* l = r.x.list(a, k); return r.x.norm(a, k) >= 0.0f || (l != nullptr && l->v.size() > 1) || (r.x.name(a, k).isEmpty() && (r.x.name(a, 0) + r.x.name(a, 1) + r.x.name(a, 2) + r.x.name(a, 3)).isNotEmpty()); });
    float g = 0.0f;
    msg([&] { const auto* l = r.x.list(a, k); g = r.x.norm(a, k); if (g < 0.0f && l != nullptr && l->v.size() > 1) g = (float) juce::jmax(0, r.x.index(a, k)) / (float) (l->v.size() - 1); });
    return g;
}
void to(Rig& r, XModel::Ad a, int k, float g) { msg([&] { r.x.begin(a, k); r.x.put(a, k, g); r.x.end(a, k); }); r.run(40.0); }

#if LB_CURVES_ENGINE
extern "C" double ce_comp(float in, float thr, float ratio, float gain, float amount, float mix);
extern "C" void ce_fx(int type, const float* p, const float* x, const float* mb, float bpm, const float* in, float* l, float* r, int n);
// the slot as it is now, a sound through the engine's own effect
struct Through {
    std::vector<float> l, r;
    Through(Rig& g, XModel::Ad slot, fx::Kind k, const std::vector<float>& in, bool still = false) : l(in.size()), r(in.size())
    {
        auto pg = [&](int p) { return ad(slot.kind, slot.a, slot.b, p); };
        float p[4], x[4], mb[9];
        for (int i = 0; i < 4; ++i) p[i] = gauge(g, pg(0), i), x[i] = gauge(g, pg(1), i);
        if (k == fx::Drive) p[1] = p[2], p[2] = 0.7f;
        if (still) p[0] = 0.0f, x[2] = 0.0f;
        if (k == fx::Comp) for (int b = 0; b < 3; ++b) mb[b] = gauge(g, pg(b + 1), 0), mb[3 + b] = gauge(g, pg(b + 1), 1), mb[6 + b] = gauge(g, pg(4), b);
        float bpm = 170.0f;
        msg([&] { bpm = g.x.m.bpm; });
        ce_fx(k, p, x, k == fx::Comp ? mb : nullptr, bpm, in.data(), l.data(), r.data(), (int) in.size());
    }
};
double levelDb(const std::vector<float>& v, size_t a, size_t b) { double s = 0.0; for (size_t i = a; i < b; ++i) s += (double) v[i] * v[i]; return 10.0 * std::log10(juce::jmax(1.0e-12, s / (double) (b - a))); }
std::vector<float> sine(double hz, double amp, int n) { std::vector<float> v((size_t) n); for (int i = 0; i < n; ++i) v[(size_t) i] = (float) (amp * std::sin(juce::MathConstants<double>::twoPi * hz * i / 44100.0)); return v; }

// a picture against what the engine does: five places each, or what it counts
void against(Rig& r, Fx& q, const juce::String& nm, const juce::String& how)
{
    // (its settings known first, their lists too: a place in a list is drawn at its start until the list is there. A Mac of GitHub's, 29 Dec 2026)
    for (int pg = 0; pg < 2; ++pg) for (int i = 0; i < 4; ++i) (void) gauge(r, ad(q.slot.kind, q.slot.a, q.slot.b, pg), i);
    r.until(3000.0, [&] { const auto a = ad(q.slot.kind, q.slot.a, q.slot.b, 0); return r.x.name(a, 0).isEmpty() || r.x.list(a, 0) != nullptr; });
    r.run(80.0);
    const auto d = data(q);
    const auto k = q.kind();
    const auto w = nm + how;
    auto five = [&](const std::function<double(int)>& got, const std::function<double(int)>& want, std::initializer_list<int> at, double by, const char* of) {
        double worst = 0.0;
        juce::String s;
        for (int i : at) { const double g = got(i), t = want(i); worst = juce::jmax(worst, std::abs(g - t)); s << " " << juce::String(g, 2) << "/" << juce::String(t, 2); }
        check(worst <= by, w + ": " + of + ", drawn/engine" + s + ", off by " + juce::String(worst, 3));
    };
    if (k == fx::Drive || k == fx::Clip || k == fx::Tape)
        five([&](int i) { return d[(size_t) i]; }, [&](int i) { std::vector<float> in(22050, (float) (i - 40) / 40.0f); return (double) Through(r, q.slot, k, in).l.back(); }, { 4, 20, 40, 52, 76 }, 0.02, "what comes out");
    else if (k == fx::Crunch) {
        std::vector<float> in(44100);
        for (size_t i = 0; i < in.size(); ++i) in[i] = d[i % 512];
        const auto o = Through(r, q.slot, k, in);
        auto count = [](const float* v) { int n = 0; for (int i = 1; i < 512; ++i) n += std::abs(v[i] - v[i - 1]) > 1.0e-6f; return n; };
        auto top = [](const float* v) { float t = 0.0f; for (int i = 0; i < 512; ++i) t = juce::jmax(t, v[i]); return t; };
        near(count(d.data() + 512), count(o.l.data() + 40960), 6.0, w + ": how many steps in two turns");
        near(top(d.data() + 512), top(o.l.data() + 40960), 0.02, w + ": its highest step");
    }
    else if (k == fx::Filter || k == fx::Flanger) {
        fx::Set st;
        for (int i = 0; i < 4; ++i) st.p[i] = gauge(r, q.slot, i), st.x[i] = gauge(r, ad(q.slot.kind, q.slot.a, q.slot.b, 1), i);
        for (int sd = 0; sd < 2; ++sd) five([&](int i) {
            if (k == fx::Filter) return (double) d[(size_t) (sd * 240 + i)];
            const double hz = 200.0 * std::pow(100.0, i / 239.0);
            near(d[(size_t) (sd * 240 + i)], fx::flangerDb(st, hz, 0.0, sd == 1), 0.01, w + ": drawn as its sweep begins");
            return fx::flangerDb(st, hz, 0.003, sd == 1);
        }, [&](int i) {
            const double hz = k == fx::Filter ? 20.0 * std::pow(1000.0, i / 239.0) : 200.0 * std::pow(100.0, i / 239.0);
            const auto in = sine(hz, 0.05, 26460);
            if (k == fx::Filter) { const auto o = Through(r, q.slot, k, in); return juce::jmax(-60.0, levelDb(sd ? o.r : o.l, 13230, 26460) - levelDb(in, 13230, 26460)); }
            const auto o = Through(r, q.slot, k, in, true);   // (its sweep all but still, a fiftieth of a turn a second: about 0.15 s, 0.003 of a turn)
            return levelDb(sd ? o.r : o.l, 6174, 7056) - levelDb(in, 6174, 7056);
        }, { 20, 80, 125, 160, 200 }, k == fx::Filter ? 1.3 : 1.1, sd ? "the right, dB" : "the left, dB");
    }
    else if (k == fx::Comp) {
        // each band by the engine's own law; its lows, held still, through the whole of it
        auto pg = [&](int p) { return ad(q.slot.kind, q.slot.a, q.slot.b, p); };
        for (int b = 0; b < 3; ++b) {
            const float th = gauge(r, pg(b + 1), 0), ra = gauge(r, pg(b + 1), 1), ga = gauge(r, pg(4), b), am = gauge(r, pg(0), b), mx = gauge(r, pg(0), 3);
            five([&](int i) { return d[(size_t) (b * 49 + i)]; }, [&](int i) { return ce_comp((float) i - 48.0f, th, ra, ga, am, mx); }, { 0, 12, 24, 36, 48 }, 0.3, b == 0 ? "LOW, dB" : b == 1 ? "MID, dB" : "HIGH, dB");
        }
        five([&](int i) { return d[(size_t) i]; }, [&](int i) { const auto o = Through(r, q.slot, k, std::vector<float>(44100, (float) std::pow(10.0, (i - 48.0) / 20.0))); return 20.0 * std::log10(std::abs(o.l.back())); }, { 12, 24, 30, 36, 42 }, 1.0, "LOW, held, through all of it, dB");
    }
    else if (k == fx::Punch) {
        std::vector<float> in;
        for (int i = 0; i < 160; ++i) in.insert(in.end(), 88, d[(size_t) i]);
        const auto o = Through(r, q.slot, k, in);
        five([&](int i) { return 20.0 * std::log10(d[(size_t) (160 + i)]); }, [&](int i) { return 20.0 * std::log10(o.l[(size_t) (i * 88 + 87)]); }, how.isEmpty() ? std::initializer_list<int> { 10, 12, 20, 60, 150 } : std::initializer_list<int> { 24, 40, 60, 100, 150 }, 1.0, "dB");   // (further: under 0 dB, what comes out over it is held by the chain's end)
    }
    else if (k == fx::Ring) {
        const auto o = Through(r, q.slot, k, std::vector<float>(88200, 1.0f));
        fx::Set s;
        s.p[0] = gauge(r, q.slot, 0), s.p[1] = gauge(r, q.slot, 1);
        for (int sd = 0; sd < 2; ++sd) {
            const auto& v = sd ? o.r : o.l;
            double mean = 0.0, first = -1.0, last = 0.0;
            for (float y : v) mean += y;
            mean /= (double) v.size();
            int n = 0;
            for (size_t i = 1; i < v.size(); ++i) if (v[i - 1] < mean && v[i] >= mean) { if (first < 0.0) first = (double) i; else ++n; last = (double) i; }
            const double got = fx::ringHz(s, sd == 1), eng = n / (last - first) * 44100.0;
            near(got / eng, 1.0, 0.005, w + (sd ? ": the right's " : ": the left's ") + juce::String(got, 1) + " HZ");
        }
    }
    else if (k == fx::Tremolo) {
        double ms = 0.0;
        msg([&] { ms = q.span(); });
        const int N = (int) (ms * 44.1);
        const auto o = Through(r, q.slot, k, std::vector<float>((size_t) N * 2, 0.5f));
        for (int sd = 0; sd < 2; ++sd) {
            const auto& v = sd ? o.r : o.l;
            float lo = 9.0f, hi = -9.0f, dl = 9.0f, dh = -9.0f;
            for (int i = N; i < 2 * N; ++i) lo = juce::jmin(lo, v[(size_t) i] * 2.0f), hi = juce::jmax(hi, v[(size_t) i] * 2.0f);
            for (int i = 20; i < 257; ++i) { const float y = d[(size_t) (sd * 257 + i)]; dl = juce::jmin(dl, y), dh = juce::jmax(dh, y); }
            auto dips = [](auto at, int from, int to, float m) { int n = 0; for (int i = from + 1; i < to; ++i) n += at(i - 1) >= m && at(i) < m; return n; };
            const float m = (lo + hi) * 0.5f;
            near(dl, lo, 0.05, w + (sd ? ", right" : ", left") + ": its lowest");
            near(dh, hi, 0.05, w + (sd ? ", right" : ", left") + ": its highest");
            near(dips([&](int i) { return d[(size_t) (sd * 257 + i)]; }, 0, 257, m), dips([&](int i) { return v[(size_t) i] * 2.0f; }, N, 2 * N, m), 1.0, w + (sd ? ", right" : ", left") + ": holes in a bar");
        }
    }
    else if (k == fx::Reverb) {
        // a noise cut off: how fast what is left goes, its lows and its highs
        juce::Random rnd(7);
        constexpr int ON = 88200;
        std::vector<float> in((size_t) (44100 * 5), 0.0f);
        for (int i = 0; i < ON; ++i) in[(size_t) i] = rnd.nextFloat() * 0.7f - 0.35f;   // (loud and long: under -60 dB its 16-bit lines lose the rest at once)
        const auto o = Through(r, q.slot, k, in);
        for (int hi = 0; hi < 2; ++hi) {
            std::vector<float> v(o.l.size());
            for (int sd = 0; sd < 1; ++sd) {
                double a1 = 0.0, a2 = 0.0, b1 = 0.0, b2 = 0.0, c1 = 0.0, c2 = 0.0;   // (under 500 Hz; about 3 kHz)
                const double g = 1.0 - std::exp(-6.2832 * 500.0 / 44100.0), rr = 0.97, w0 = 6.2832 * 3000.0 / 44100.0;
                for (size_t i = 0; i < v.size(); ++i) {
                    if (! hi) a1 += (o.l[i] - a1) * g, a2 += (a1 - a2) * g, v[i] = (float) a2;
                    else { const double y = o.l[i] + 2.0 * rr * std::cos(w0) * b1 - rr * rr * b2; b2 = b1, b1 = y; const double z = y - o.l[i] + 2.0 * rr * std::cos(w0) * c1 - rr * rr * c2; c2 = c1, c1 = z, v[i] = (float) z; }
                }
            }
            auto lv = [&](double ms) { return levelDb(v, (size_t) ((ms - 100.0) * 44.1) + ON, (size_t) ((ms + 100.0) * 44.1) + ON); };
            double span = 0.0;
            msg([&] { span = q.span(); });
            const double t0 = 250.0, t1 = juce::jmin(1500.0, span * 0.7);
            auto drawn = [&](double ms) { const double x = ms / span * 128.0; const int j = juce::jlimit(0, 127, (int) x); return d[(size_t) (hi * 129 + j)] + (d[(size_t) (hi * 129 + j + 1)] - d[(size_t) (hi * 129 + j)]) * (x - j); };
            const double got = (drawn(t1) - drawn(t0)) / (t1 - t0) * 1000.0, eng = (lv(t1) - lv(t0)) / (t1 - t0) * 1000.0;
            check(std::abs(got / eng - 1.0) < 0.2, w + (hi ? ", its highs" : ", its lows") + ": falls " + juce::String(got, 1) + " dB a second, the engine's " + juce::String(eng, 1));
        }
    }
    else if (k == fx::Delay) {
        constexpr int ON = 88200;        // (its time glides to its place first, as a tape's)
        std::vector<float> in((size_t) (44100 * 5), 0.0f);
        for (int i = 0; i < 88; ++i) in[(size_t) (ON + i)] = 0.2f;
        const auto o = Through(r, q.slot, k, in);
        const double T = d[0];
        bool good = d.size() > 8;
        juce::String s;
        for (int n = 0; good && n < 3; ++n) {
            const double ms = d[(size_t) n * 3], lv = d[(size_t) n * 3 + 1], sd = d[(size_t) n * 3 + 2];
            const size_t a = (size_t) ((ms - T * 0.3) * 44.1) + ON, b = (size_t) ((ms + T * 0.5) * 44.1) + ON;
            double el = 0.0, er = 0.0, tl = 0.0;
            for (size_t i = a; i < b && i < o.l.size(); ++i) { const double x = o.l[i] * o.l[i], y = o.r[i] * o.r[i]; el += x, er += y, tl += (x + y) * (double) i; }
            const double at = (tl / (el + er) - ON) / 44.1;
            good = good && std::abs(at - ms) < 8.0 && (sd < 0.0 ? el > er * 20.0 : sd > 0.0 ? er > el * 20.0 : std::abs(el - er) < 0.05 * el);
            s << " " << juce::String(at, 1) << "/" << juce::String(ms, 1) << (el > er ? "L" : "R") << juce::String(std::sqrt((el + er) / 88.0) / 0.2, 2) << "/" << juce::String(lv, 2);
        }
        check(good, w + ": its first echoes, ms engine/drawn, side, level" + s);
    }
}
#endif

void fxPart(Rig& r)
{
    const auto slot = ad(3, 2, 0);
    static const char* const ALL[] = { "EMPTY", "DRIVE", "CRUNCH", "EQ", "COMP", "FILTER", "PUNCH", "FLANGER", "RING MOD", "TREMOLO", "REVERB", "DELAY", "TAPE", "CLIP" };
    wins::Kept<Fx> q, t;
    msg([&] { q = std::make_unique<Fx>(r.c, slot); });
    r.show(*q, 400, 160);
    int seen = 0;
    for (auto* nm : ALL) {
        effect(r, slot, nm);
        const auto k = q->kind();
        const juce::String n(nm);
        check(k == fx::kindOf(n) && k != fx::Unknown, n + " is in, and drawn");
        if (k != fx::kindOf(n)) continue;    // (said above; the picture is made anew when it comes, its handles with it)
        seen += k != fx::Unknown;
        r.png(("curves_fx_" + n.toLowerCase().replaceCharacter(' ', '_')).toRawUTF8(), 2.0f);
#if LB_CURVES_ENGINE
        against(r, *q, n, "");
        // (and with other settings)
        const auto p0 = ad(3, 2, 0, 0), p1 = ad(3, 2, 0, 1);
        if (k == fx::Drive) to(r, p0, 0, 0.7f), to(r, p1, 0, 1.0f), to(r, p1, 1, 0.3f), to(r, p0, 3, 0.6f);
        if (k == fx::Clip) to(r, p0, 0, 0.6f), to(r, p0, 1, 1.0f), to(r, p0, 2, 0.4f), to(r, p1, 0, 0.3f), to(r, p1, 1, 0.7f);
        if (k == fx::Tape) to(r, p0, 0, 0.8f), to(r, p0, 3, 0.8f);
        if (k == fx::Crunch) to(r, p0, 0, 0.86f), to(r, p0, 1, 0.75f), to(r, p0, 2, 0.4f);
        if (k == fx::Filter) to(r, p0, 0, 0.4f), to(r, p0, 1, 0.7f), to(r, p1, 1, 1.0f), to(r, p1, 2, 0.5f), to(r, p0, 3, 0.7f);
        if (k == fx::Flanger) to(r, p0, 1, 0.0f), to(r, p1, 0, 0.3f), to(r, p0, 2, 0.8f);
        if (k == fx::Comp) to(r, p0, 0, 1.0f), to(r, p0, 1, 0.8f), to(r, p1, 0, 0.6f), to(r, ad(3, 2, 0, 4), 1, 0.7f), to(r, ad(3, 2, 0, 3), 1, 0.4f);
        if (k == fx::Punch) to(r, p0, 0, 0.7f), to(r, p0, 1, 0.6f), to(r, p1, 0, 0.8f), to(r, p1, 1, 0.3f);
        if (k == fx::Ring) to(r, p0, 0, 0.5f), to(r, p0, 1, 0.5f), to(r, p1, 0, 1.0f);
        if (k == fx::Tremolo) to(r, p0, 1, 1.0f), to(r, p0, 2, 1.0f), to(r, p1, 1, 0.3f);
        if (k == fx::Reverb) to(r, p0, 0, 0.8f), to(r, p0, 1, 0.8f), to(r, p0, 2, 0.4f);
        if (k == fx::Delay) to(r, p0, 1, 0.8f);
        if (k != fx::Empty && k != fx::Equal) { r.run(60.0); settled(r, slot); against(r, *q, n, ", further"); r.png(("curves_fx_" + n.toLowerCase().replaceCharacter(' ', '_') + "_2").toRawUTF8(), 2.0f); }
#endif
        if (q->handles().empty()) continue;
        // its first handle pulled, and what it pulls follows
        auto* h = q->handles()[0];
        const auto was = juce::String(gauge(r, slot, 0), 3) + juce::String(gauge(r, slot, 1), 3) + juce::String(gauge(r, slot, 2), 3) + juce::String(gauge(r, slot, 3), 3) + juce::String(gauge(r, ad(3, 2, 0, 1), 0), 3);
        const Pt a = mid(*h);
        const float dy = a.y > 80.0f ? -18.0f : 18.0f, dx = a.x > 200.0f ? -24.0f : 24.0f;
        r.pull(*q, a, { dx, dy });
        r.run(80.0);
        const auto now = juce::String(gauge(r, slot, 0), 3) + juce::String(gauge(r, slot, 1), 3) + juce::String(gauge(r, slot, 2), 3) + juce::String(gauge(r, slot, 3), 3) + juce::String(gauge(r, ad(3, 2, 0, 1), 0), 3);
        check(now != was, n + ": pulled by its handle");
    }
    check(seen == 14, "fourteen pictures: " + juce::String(seen));
    // (29 Dec 2026) DELAY's TIME pulled past 5/16, where its picture shows twice as long: it goes as far as the hand went, however slowly
    {
        effect(r, slot, "DELAY");
        juce::String from, to;
        msg([&] { r.x.set(slot, 0, 2); });
        settled(r, slot);
        r.run(500.0);
        msg([&] { if (const auto* l = r.x.list(slot, 0); l != nullptr && l->v.size() > 4) from = l->v[2], to = l->v[4]; });
        same(val(r, slot, 0), from, "DELAY's TIME, three steps");
        const Pt a = mid(*q->handles()[0]), b { a.x + 3.0f / 16.0f * ((float) q->getWidth() - 12.0f), a.y };
        r.down(*q, a);
        for (int i = 1; i <= 6; ++i) { r.drag(*q, a + (b - a) * ((float) i / 6.0f), 1); r.run(60.0); }
        same(val(r, slot, 0), to, "pulled by three more, slowly");
        r.up();
        r.run(500.0);
        same(val(r, slot, 0), to, "the hand off it");
        const auto z = mid(*q->handles()[0]);
        check(z.x < b.x - 10.0f, "then its picture shows twice as long, " + juce::String(z.x - b.x, 1) + " px");
    }
    // under the hand all the way, both ways at once
    effect(r, slot, "FILTER");
    r.count();
    pulled(r, *q, *q->handles()[0], { -50.0f, -25.0f }, "FILTER");
    r.png("curves_fx_pull", 2.0f);
    r.up();
    std::printf("  a pull of CUTOFF and RESO: %s\n", r.painted().toRawUTF8());
    msg([&] { r.x.set(ad(3 | 0x80, 2, 0), 1, 0); });
    r.run(150.0);
    r.png("curves_fx_off", 2.0f);
    msg([&] { r.x.set(ad(3 | 0x80, 2, 0), 1, 1); q.reset(); });
    // the tiles, side by side; the signs of a list under them
    std::vector<juce::Image> im;
    juce::File tiles;
    for (auto* nm : ALL) {
        effect(r, slot, nm);
        msg([&] { t = std::make_unique<Fx>(r.c, slot, Form::Tile); });
        r.show(*t, 90, 50);
        r.run(120.0);
        msg([&] { im.push_back(t->createComponentSnapshot(t->getLocalBounds(), true, 2.0f)); });
        if (im.size() == 14) tiles = r.png("curves_fx_tiles");
        msg([&] { t.reset(); });
    }
    msg([&] {
        juce::Image all(juce::Image::RGB, 1380, 360, true);
        juce::Graphics g(all);
        g.fillAll(col(Role::card));
        for (int i = 0; i < 14; ++i) g.drawImageAt(im[(size_t) i], 8 + (i % 7) * 196, 8 + (i / 7) * 116);
        g.addTransform(juce::AffineTransform::scale(2.0f));
        for (int i = 0; i < 14; ++i) fx::icon(g, juce::Rectangle<float>(38.0f, 18.0f).withPosition(4.0f + (float) (i % 7) * 98.0f, 124.0f + (float) (i / 7) * 26.0f), (fx::Kind) i, col(Role::ink));
        write(tiles, all);
    });
    effect(r, slot, "EMPTY");
    // the kick's own FX1: another list, the same pictures
    {
        const auto kf = ad(1, 13);
        wins::Kept<Fx> k;
        msg([&] { k = std::make_unique<Fx>(r.c, kf); });
        r.show(*k, 400, 160);
        int n = 0, seen2 = 0;
        r.until(4000.0, [&] { return r.x.effects(kf) != nullptr && r.x.effects(kf)->v.size() > 1; });
        msg([&] { if (const auto* l = r.x.effects(kf)) n = l->v.size(); });
        for (int i = 0; i < n; ++i) {
            msg([&] { r.x.setEffect(kf, i); });
            r.run(120.0);
            msg([&] { seen2 += k->kind() == fx::kindOf(r.x.effects(kf)->v[i]) && k->kind() != fx::Unknown; });
        }
        check(n > 5 && seen2 == n, "the kick's FX1: " + juce::String(seen2) + " of its " + juce::String(n) + " effects drawn");
        effect(r, kf, "DRIVE");
        if (k->kind() == fx::Drive && ! k->handles().empty()) {
            r.run(600.0);                // (a step of its own)
            const float g0 = gauge(r, kf, 0);
            r.pull(*k, mid(*k->handles()[0]), { 0.0f, -14.0f });
            r.run(60.0);
            check(gauge(r, kf, 0) > g0, "the kick's DRIVE pulled up: " + val(r, kf, 0));
            r.undo();
            check(std::abs(gauge(r, kf, 0) - g0) < 0.001f, "one UNDO: as it was, " + val(r, kf, 0));
        }
        msg([&] { r.x.setEffect(kf, 0); k.reset(); });
        r.run(60.0);
    }
    // SPACE: a room taken by a click, its echo pulled
    wins::Kept<Space> sp;
    msg([&] { sp = std::make_unique<Space>(r.c); });
    r.show(*sp, 400, 150);
    const auto S = ad(3, 2, 6);
    r.until(4000.0, [&] { return r.x.list(S, 1) != nullptr && r.x.effects(S) != nullptr; });
    r.run(100.0);
    int dub = -1;
    msg([&] { for (int i = 0; i < sp->rooms->n; ++i) if (r.x.effects(S)->v[i] == "DUB") dub = i; });
    check(dub > 0, "SPACE's rooms to pick from: " + juce::String(sp->rooms->n));
    if (dub > 0) {
        Pt at;
        msg([&] { at = sp->rooms->cell(dub).getCentre(); });
        r.click(*sp->rooms, at);
        r.run(120.0);
        settled(r, S);
        same(val(r, S, 1), "3/8", "DUB taken: its echo's time");
        auto d = data(*sp);
        double st = 0.0;
        msg([&] { st = fx::step16(r.x.m.bpm); });
        near(d[129], 6.0 * st, 0.5, "its first echo, ms");
        near(d[130], num(r, S, 0) * 0.01, 0.01, "as loud as ECHO says");
        r.png("curves_space_dub", 2.0f);
        const double e0 = num(r, S, 0), z0 = num(r, S, 3);
        pulled(r, *sp, *sp->echo, { 0.0f, -20.0f }, "ECHO");
        r.up();
        check(r.until(2000.0, [&] { return num(r, S, 0) > e0; }), "louder: " + val(r, S, 0));
        pulled(r, *sp, *sp->room, { 25.0f, -30.0f }, "REVERB, SIZE");
        r.png("curves_space_pull", 2.0f);
        r.up();
        check(num(r, S, 3) > z0, "bigger: " + val(r, S, 3));
    }
    msg([&] { r.x.setEffect(S, 0); sp.reset(); });
}

void mixPart(Rig& r)
{
    // DUCK: the level drawn against the engine's own two poles, sample by sample
    {
        wins::Kept<Duck> q;
        msg([&] { q = std::make_unique<Duck>(r.c); });
        r.show(*q, 400, 170);
        const auto a = ad(3, 5, 3), b = ad(4, 0);
        r.until(4000.0, [&] { return r.x.list(a, 1) != nullptr && r.x.list(b, 3) != nullptr && r.x.list(a, 2) != nullptr; });
        r.run(80.0);
        r.png("curves_duck_off", 2.0f);
        to(r, a, 0, 0.8f), to(r, a, 1, 0.5f), to(r, b, 3, 0.6f);
        r.run(80.0);
        auto d = data(*q);
        double bpm = 0.0;
        msg([&] { bpm = r.x.m.bpm; });
        const double A = num(r, b, 3), R = num(r, a, 1);
        const float da = (float) (1.0 / (1.0 + A * 44.1)), dr = (float) (1.0 - 1.0 / (R * 44.1)), dep = (float) (num(r, a, 0) * 0.01);
        std::vector<float> g;
        float t = 0.0f, e = 0.0f;        // (from silence: the first kick is one as the others)
        const int beat = (int) (60.0 / bpm * 44100.0);
        for (int i = 0; i < beat * 4 + 1; ++i) { if (i % beat == 0 && i < beat * 4) t = 1.0f; e += (t - e) * da; t *= dr; g.push_back(1.0f - dep * e); }
        double worst = 0.0;
        for (int i : { 3, 20, 63, 100, 150, 170, 235 }) worst = juce::jmax(worst, std::abs(20.0 * std::log10((double) d[(size_t) i] / g[(size_t) (i * (double) (beat * 4) / 240.0)])));
        check(worst < 1.0, "DUCK against the engine's own steps at seven places: " + juce::String(worst, 2) + " dB");
        pulled(r, *q, *q->deep, { 0.0f, -22.0f }, "DUCK");
        r.up();
        check(soon(r, a, 0, [](double v) { return v < 80.0; }), "less of it: " + val(r, a, 0));
        pulled(r, *q, *q->back, { 30.0f, 0.0f }, "RELEASE", false);
        r.png("curves_duck_pull", 2.0f);
        r.up();
        check(num(r, a, 1) > R, "longer: " + val(r, a, 1));
        r.pull(*q, mid(*q->deep), { 14.0f, 0.0f });
        r.run(60.0);
        check(num(r, b, 3) > A, "ATTACK slower: " + val(r, b, 3));
        // SHIFT: a tenth; two clicks: as a new one has it
        const float g0 = gauge(r, a, 0);
        r.pull(*q, mid(*q->deep), { 0.0f, 40.0f }, juce::ModifierKeys::shiftModifier);
        r.run(60.0);
        const float g1 = gauge(r, a, 0);
        check(g1 > g0 && g1 - g0 < 0.08f, "SHIFT: 40 pixels are 4, " + juce::String(g0, 3) + " to " + juce::String(g1, 3));
        juce::String start;              // (known some seconds after a window opens: a core started for that alone)
        r.until(15000.0, [&] { start = r.x.startVal(a, 1); return start.isNotEmpty(); });
        r.twice(*q, mid(*q->back));
        r.run(100.0);
        same(val(r, a, 1), start, "two clicks on RELEASE: as it came");
        put(r, a, 2, "ALL");
        juce::String seen;
        msg([&] { seen = q->takes->v->text(); });
        same(seen, "ALL", "what gives way is written");
        // playing: nothing of it is painted, nothing in it moves
        r.p.send(P::CmdButton, LB_PLAY, 1), r.run(40.0), r.p.send(P::CmdButton, LB_PLAY, 0), r.run(300.0);
        r.count();
        r.run(600.0);
        check(r.paints("duck") == 0 && r.paints("handle") == 0, "DUCK while it plays: nothing painted, " + r.painted());
        r.p.send(P::CmdButton, LB_PLAY, 1), r.run(40.0), r.p.send(P::CmdButton, LB_PLAY, 0), r.run(200.0);
        check(q->takes->isShowing(), "what gives way is there to pick");
        r.png("curves_duck", 2.0f);
        r.show(*q, 260, 110, 1.5f);
        r.skin(5);
        r.run(100.0);
        r.png("curves_duck_paper_150");
        r.skin(0);
        // over the lanes, as OUT shows it: the pattern's own kicks, two bars of them
        wins::Kept<Duck> o;
        msg([&] { q.reset(); o = std::make_unique<Duck>(r.c, Form::Full, true); });
        r.show(*o, 932, 122);
        r.run(400.0);
        r.png("curves_out_none", 1.0f);
        to(r, a, 1, 0.36f), to(r, b, 3, 0.02f), to(r, a, 0, 0.4f);
        msg([&] { r.p.hand("STEPS", [](Core& k) { for (int i : { 0, 4, 8, 12, 16, 20, 24, 28, 30, 31 }) k.step(1, 0, i, 0, 0); return true; }); });
        r.run(700.0);
        size_t nk = 0;
        double k1 = 0.0, sp = 0.0;
        msg([&] { nk = o->kicks().size(); k1 = nk > 1 ? o->kicks()[1] : 0.0; sp = o->span(); });
        near((double) nk, 10, 0, "OUT: the pattern's ten kicks");
        near(k1, sp / 8.0, 0.5, "OUT: the second a beat after the first");
        {
            const auto d2 = data(*o);
            const double A2 = num(r, b, 3), R2 = num(r, a, 1), D2 = num(r, a, 0) * 0.01;
            const float da2 = (float) (1.0 / (1.0 + A2 * 44.1)), dr2 = (float) (1.0 - 1.0 / (R2 * 44.1));
            std::vector<double> at;
            msg([&] { at = o->kicks(); });
            std::vector<float> g2;
            float t2 = 0.0f, e2 = 0.0f;
            size_t n2 = 0;
            for (int i = 0; i < (int) (sp * 44.1); ++i) { while (n2 < at.size() && i >= at[n2] * 44.1) t2 = 1.0f, ++n2; e2 += (t2 - e2) * da2; t2 *= dr2; g2.push_back((float) (1.0 - D2 * e2)); }
            double off = 0.0;
            for (int i : { 5, 40, 50, 100, 170, 300, 343, 355 }) off = juce::jmax(off, std::abs(20.0 * std::log10((double) d2[(size_t) i] / g2[(size_t) (i / 360.0 * (double) (g2.size() - 1))])));
            check(off < 1.0, "OUT: its line at eight places as the engine's, " + juce::String(off, 2) + " dB");
        }
        r.move(*o, { 700.0f, 115.0f });
        r.png("curves_out", 1.0f);
        r.count();
        pulled(r, *o, *o->deep, { 0.0f, 20.0f }, "OUT, DUCK");
        r.png("curves_out_pull", 2.0f);
        r.up();
        r.run(100.0);
        check(num(r, a, 0) > 45.0 && r.paints("handle") > 0, "OUT: DUCK pulled, " + val(r, a, 0) + "; " + r.painted());
        const double r9 = num(r, a, 1);
        r.pull(*o, mid(*o->back), { 30.0f, 0.0f });
        r.run(100.0);
        check(num(r, a, 1) > r9, "OUT: RELEASE pulled, " + val(r, a, 1));
        r.show(*o, 932, 160, 1.5f);
        r.skin(5);
        r.run(200.0);
        r.png("curves_out_paper_150");
        r.skin(0);
        msg([&] { o.reset(); });
        wins::Kept<Duck> s;
        msg([&] { q.reset(); s = std::make_unique<Duck>(r.c, Form::Tile); });
        r.show(*s, 90, 50);
        r.run(100.0);
        r.png("curves_duck_tile", 4.0f);
        msg([&] { s.reset(); r.x.set(a, 2, 0); });
        to(r, a, 0, 0.0f);
    }
    // CROSS
    {
        wins::Kept<Cross> q;
        msg([&] { q = std::make_unique<Cross>(r.c); });
        r.show(*q, 400, 120);
        const auto a = ad(3, 5, 6);
        r.until(4000.0, [&] { return r.x.list(a, 1) != nullptr && r.x.list(a, 2) != nullptr && r.x.list(a, 0) != nullptr; });
        to(r, a, 0, 0.8f);
        r.run(80.0);
        auto d = data(*q);
        const double L = num(r, a, 1), R = num(r, a, 2), am = gauge(r, a, 0);
        near(d[(size_t) (L * 0.5 * 0.8)], 1.0 - am, 0.01, "CROSS: what is left under the snare");
        near(d[(size_t) std::lround((L + R * 0.5) * 0.8)], 1.0 - am * 0.5, 0.05, "CROSS: half way back");
        near(d[(size_t) std::lround((L + R + 4.0) * 0.8)], 1.0, 0.001, "CROSS: back");
        pulled(r, *q, *q->deep, { 40.0f, 8.0f }, "CROSS", false);
        r.png("curves_cross", 2.0f);
        r.up();
        check(num(r, a, 1) > L && gauge(r, a, 0) > am, "longer, deeper: " + val(r, a, 1) + ", " + val(r, a, 0));
        r.pull(*q, mid(*q->back), { 50.0f, 0.0f });
        check(num(r, a, 2) > R, "RETURN: " + val(r, a, 2));
        to(r, a, 0, 0.0f);
        r.run(60.0);
        r.png("curves_cross_off", 2.0f);
        msg([&] { q.reset(); });
    }
    // BRK MIX
    {
        wins::Kept<BreakMix> q;
        msg([&] { q = std::make_unique<BreakMix>(r.c); });
        r.show(*q, 400, 150);
        const auto a = ad(3, 5, 5);
        r.until(6000.0, [&] { return r.x.wave.mm.size() > 100 && r.x.page[3].nsl > 0; });
        r.run(80.0);
        r.png("curves_brkmix_off", 2.0f);
        r.until(4000.0, [&] { return r.x.list(a, 3) != nullptr; });
        msg([&] { r.x.set(a, 3, 1); });
        r.run(80.0);
        pulled(r, *q, *q->level[1], { 0.0f, 25.0f }, "BRK MIX, SNARE");
        r.png("curves_brkmix", 2.0f);
        r.up();
        check(soon(r, a, 1, [](double v) { return v < -3.0; }), "the snares lower: " + val(r, a, 1));
        r.pull(*q, mid(*q->level[2]), { 0.0f, 150.0f });
        r.run(60.0);
        same(val(r, a, 2), "OFF", "the hats pulled down to none");
        near(data(*q)[1], num(r, a, 1), 0.01, "each at its number");
        wins::Kept<BreakMix> s;
        msg([&] { q.reset(); s = std::make_unique<BreakMix>(r.c, Form::Tile); });
        r.show(*s, 90, 50);
        r.run(80.0);
        r.png("curves_brkmix_tile", 4.0f);
        msg([&] { s.reset(); r.x.setText(a, 1, "0.0 DB"); r.x.setText(a, 2, "0.0 DB"); r.x.set(a, 3, 0); });
        r.run(60.0);
    }
    // CHAOS: as many changed as the core says
    {
        wins::Kept<Chaos> q;
        msg([&] { q = std::make_unique<Chaos>(r.c); });
        r.show(*q, 560, 110);
        const auto a = ad(3, 13, 1);
        r.until(6000.0, [&] { return r.x.page[3].nsl > 0; });
        r.run(80.0);
        r.png("curves_chaos_off", 2.0f);
        to(r, a, 0, 0.7f), to(r, a, 2, 0.6f);
        r.run(400.0);
        auto d = data(*q);
        lb_view_t v {};
        msg([&] { v = r.x.page[3]; });
        int n = 0, m = 0, rolls = 0;
        for (int i = 0; i < 32; ++i) n += d[(size_t) i * 4] != d[(size_t) i * 4 + 1], m += v.ch_heard[i] != v.ch_plain[i], rolls += d[(size_t) i * 4 + 3] > 1.0f;
        check(n == m && n > 0 && v.ch_on, "CHAOS: " + juce::String(n) + " steps of 32 play another slice, " + juce::String(rolls) + " rolls");
        r.png("curves_chaos", 2.0f);
        wins::Kept<Chaos> s;
        msg([&] { q.reset(); s = std::make_unique<Chaos>(r.c, Form::Tile); });
        r.show(*s, 120, 44);
        r.run(80.0);
        r.png("curves_chaos_tile", 4.0f);
        msg([&] { s.reset(); });
        to(r, a, 0, 0.0f), to(r, a, 2, 0.0f);
    }
    // SPLIT: its 32 cells, a click, a sweep, UNDO
    {
        wins::Kept<Split> q;
        msg([&] { q = std::make_unique<Split>(r.c); });
        r.show(*q, 560, 110);
        const auto a = ad(3, 12, 1);
        r.until(6000.0, [&] { return r.x.page[4].sp_ok != 0 && r.x.list(a, 0) != nullptr; });
        r.run(80.0);
        r.png("curves_split_off", 2.0f);
        msg([&] { r.x.set(a, 0, 1); });
        r.run(300.0);
        auto mask = [&] { uint32_t m = 0; msg([&] { m = r.x.page[4].sp_mask; }); return m; };
        auto drawn = [&] { const auto d = data(*q); uint32_t m = 0; for (int i = 0; i < 32; ++i) m |= d[(size_t) i] > 0.5f ? 1u << i : 0u; return m; };
        const uint32_t was = mask();
        check(drawn() == was && was != 0, "SPLIT: the cells drawn are the core's, " + juce::String::toHexString((int) was));
        Pt p, e;
        msg([&] { p = q->cell(5).getCentre(), e = q->cell(9).getCentre(); });
        r.click(*q, p);
        r.run(250.0);
        check(mask() == (was ^ 1u << 5) && drawn() == mask(), "a click: the 6th 16th from the other break, " + juce::String::toHexString((int) mask()));
        const uint32_t one = mask();
        const bool toB = ! (one >> 8 & 1u);
        msg([&] { p = q->cell(8).getCentre(), e = q->cell(12).getCentre(); });
        r.down(*q, p);
        r.drag(*q, e, 2);
        r.run(30.0);
        r.png("curves_split", 2.0f);
        r.up();
        r.run(300.0);
        uint32_t want = one;
        for (int i = 8; i <= 12; ++i) want = toB ? want | 1u << i : want & ~(1u << i);
        check(mask() == want && drawn() == want, "a sweep: five alike, " + juce::String::toHexString((int) mask()));
        r.run(400.0);
        wins::Kept<Split> s;
        msg([&] { q.reset(); s = std::make_unique<Split>(r.c, Form::Tile); });
        r.show(*s, 90, 40);
        r.run(80.0);
        r.png("curves_split_tile", 4.0f);
        msg([&] { s.reset(); r.x.set(a, 0, 0); });
        r.run(60.0);
    }
    // FILL: where it lands
    {
        wins::Kept<Fill> q;
        msg([&] { q = std::make_unique<Fill>(r.c); });
        r.show(*q, 400, 90);
        const auto a = ad(3, 13, 3);
        r.until(4000.0, [&] { return r.x.list(a, 0) && r.x.list(a, 1) && r.x.list(a, 2) && r.x.list(a, 3); });
        put(r, a, 0, "DRILL BURST"), put(r, a, 1, "4 BARS"), put(r, a, 2, "AUTO"), put(r, a, 3, "BAR END");
        r.run(80.0);
        auto d = data(*q);
        check(d[0] == 4.0f && d[1] == 56.0f && d[2] == 8.0f, "FILL: the last half bar of four (" + val(r, a, 0) + ", " + val(r, a, 1) + ", " + val(r, a, 2) + ", " + val(r, a, 3) + "), " + juce::String(d[1]) + " for " + juce::String(d[2]));
        r.png("curves_fill", 2.0f);
        put(r, a, 2, "1/4 BAR"), put(r, a, 3, "BAR START"), put(r, a, 1, "1 BAR");
        r.run(80.0);
        d = data(*q);
        check(d[0] == 1.0f && d[1] == 0.0f && d[2] == 4.0f, "FILL: the first beat of each bar");
        put(r, a, 0, "OFF"), put(r, a, 1, "BY KEY"), put(r, a, 2, "AUTO"), put(r, a, 3, "BAR END");
        wins::Kept<Fill> s;
        msg([&] { q.reset(); s = std::make_unique<Fill>(r.c, Form::Tile); });
        r.show(*s, 90, 40);
        put(r, a, 0, "SNARE RUSH");
        r.run(80.0);
        r.png("curves_fill_tile", 4.0f);
        put(r, a, 0, "OFF");
        msg([&] { s.reset(); });
    }
}

void keysPart(Rig& r)
{
    auto many = [](const Doing& d, Struck::Lane l) { int n = 0; for (auto& s : d.hits) n += s.lane == l; return n; };
    auto holes = [](const std::vector<float>& v) { int n = 0; for (size_t i = 1; i < v.size(); ++i) n += v[i] < 0.5f && v[i - 1] >= 0.5f; return n; };
    near(many(keyDoes("ROLL 1/8"), Struck::Brk), 8, 0, "ROLL 1/8 to the bar");
    near(many(keyDoes("ROLL 1/16"), Struck::Brk), 16, 0, "ROLL 1/16 to the bar");
    near(many(keyDoes("ROLL 1/32"), Struck::Brk), 32, 0, "ROLL 1/32 to the bar");
    near(many(keyDoes("KICKS X2"), Struck::Kick), 8, 0, "KICKS X2");
    near(many(keyDoes("KICKS X4"), Struck::Kick), 16, 0, "KICKS X4");
    near(many(keyDoes("TRIPLETS"), Struck::Kick), 12, 0, "TRIPLETS");
    near(holes(keyDoes("GATE").line), 16, 0, "GATE's holes in a bar");
    near(holes(arpDoes("CHOP", 1.0f).line), 16, 0, "CHOP's holes");
    near(holes(arpDoes("GATE", 1.0f).line), 32, 0, "ARP's GATE");
    near(holes(arpDoes("DUCK", 1.0f).line), 4, 0, "DUCK's beats, the next bar's with them");
    // one sentence an effect, wherever it is shown; a black key's, the one of its function (29 Dec 2026)
    for (const char* e : { "DIVE", "RISE", "LOW CUT", "RADIO", "CHOP", "GATE", "DUCK", "PAN", "OCTAVE", "CRUSH", "LO-FI", "DIST", "RING", "BOOM", "JET", "SMASH", "REPEAT", "SUB DROP" })
        check(arpSays(e) == arpDoes(e, 1.0f).says && ! arpSays(e).startsWith("An effect over"), juce::String(e) + ": \"" + arpSays(e) + "\", \"" + arpDoes(e, 1.0f).says + "\"");
    {
        wins::Kept<Held> h;
        msg([&] { h = std::make_unique<Held>(r.c); });
        for (const char* e : { "BREAK TIME", "GATE", "ROLL SUB", "KICK MODES", "SUB FX", "RANDOM" }) { juce::String s; msg([&] { h->key(e); s = h->help.sentence; }); same(s, fnSentence(e), e); }
        msg([&] { h.reset(); });
    }
    // EFFECTS 2 (FLEXOR's own edition has them): each its picture, whatever the edition
    int two = 0;
    for (auto [nm, n] : { std::pair { "REPEAT", 8 }, { "RUSH", 16 }, { "ROLL UP", 16 }, { "DOUBLE", 16 }, { "HALF ALL", 4 }, { "STRETCH", 32 }, { "SCRATCH", 8 }, { "BACKSPIN", 8 }, { "ECHO OUT", 4 }, { "FOLLOW", 8 }, { "SWAP", 6 }, { "DUB ALL", 8 }, { "REV TAIL", 8 }, { "TAIL CUT", 4 }, { "CLIMB", 4 }, { "SUB DROP", 4 } }) {
        const auto d = arpDoes(nm, 1.0f);
        two += d.known && (int) d.hits.size() == n && d.says.isNotEmpty();
        if (! d.known || (int) d.hits.size() != n) std::printf("  %s: %d hits\n", nm, (int) d.hits.size());
    }
    near(two, 16, 0, "EFFECTS 2: each drawn, its hits counted");
    wins::Look v(r.x);
    msg([&] { v->show({}, P::PcView | P::PcView << 1 | P::PcView << 7); });
    check(r.until(5000.0, [&] { return r.x.page[0].nf > 40 && r.x.page[1].ar_name[0][0]; }), "the core's functions and effects are named");
    wins::Kept<Held> q;
    msg([&] { q = std::make_unique<Held>(r.c); });
    r.show(*q, 240, 100);
    std::vector<std::pair<juce::Image, juce::String>> im;
    juce::File f;
    int nf = 0, unknown = 0;
    msg([&] { nf = r.x.page[0].nf; });
    for (int i = 0; i < nf + 32; ++i) {
        juce::String nm;
        msg([&] {
            if (i < nf) { nm = r.x.page[0].flong[i]; if (nm.isNotEmpty() && nm != "NONE") q->key(nm); }
            else { q->arp(i - nf); nm = q->help.name; }
        });
        if (nm.isEmpty() || nm == "NONE" || nm == "MY KEYS") continue;
        bool known = false;
        msg([&] { known = q->doing().known; im.push_back({ q->createComponentSnapshot(q->getLocalBounds(), true, 1.0f), (i < nf ? "" : "ARP ") + nm }); });
        if (! known) ++unknown, std::printf("  no picture for %s\n", nm.toRawUTF8());
    }
    check(unknown == 0, "each function and each effect has its picture: " + juce::String((int) im.size()) + ", without " + juce::String(unknown));
    f = r.png("curves_held");
    msg([&] {
        const int rows = ((int) im.size() + 5) / 6;
        juce::Image all(juce::Image::RGB, 6 * 252 + 12, rows * 128 + 12, true);
        juce::Graphics g(all);
        g.fillAll(col(Role::card));
        for (int i = 0; i < (int) im.size(); ++i) { const int x = 12 + i % 6 * 252, y = 26 + i / 6 * 128; text(g, im[(size_t) i].second, juce::Rectangle<float>((float) x, (float) y - 18.0f, 240.0f, 16.0f), 13.0f, Bold, Role::ink); g.drawImageAt(im[(size_t) i].first, x, y); }
        write(f, all);
        q->key("DUB");
    });
    r.run(60.0);
    r.png("curves_held_dub", 2.0f);
    wins::Kept<Held> t;
    msg([&] { q.reset(); t = std::make_unique<Held>(r.c, Form::Tile); });
    r.show(*t, 90, 50);
    im.clear();
    for (auto* nm : { "ROLL 1/16", "REVERSE", "HALF SPEED", "VINYL BREAK", "GATE", "FILTER", "DUB", "KILL BREAK", "SPLIT", "DISTO", "KILL SNARE", "NOTE" })
        msg([&] { t->key(nm); im.push_back({ t->createComponentSnapshot(t->getLocalBounds(), true, 2.0f), nm }); });
    f = r.png("curves_held_tiles");
    msg([&] {
        juce::Image all(juce::Image::RGB, 6 * 190 + 10, 230, true);
        juce::Graphics g(all);
        g.fillAll(col(Role::card));
        for (int i = 0; i < (int) im.size(); ++i) g.drawImageAt(im[(size_t) i].first, 10 + i % 6 * 190, 10 + i / 6 * 110);
        write(f, all);
        t.reset();
    });
}
void dropPart(Rig& r)
{
    wins::Kept<DropCurve> q;
    msg([&] { q = std::make_unique<DropCurve>(r.c); });
    r.show(*q, 460, 150);
    const auto b = ad(3, 8, 4), s = ad(3, 8, 6), a = ad(3, 8, 2);
    r.until(5000.0, [&] { bool ok = true; for (int k = 0; k < 4; ++k) ok = r.x.list(b, k) != nullptr && ok; return r.x.list(s, 1) != nullptr && ok; });
    put(r, b, 0, "NONE");
    r.png("curves_drop_none", 2.0f);
    put(r, b, 0, "2"), put(r, b, 1, "SNARE ROLL"), put(r, b, 3, "NONE");
    r.run(80.0);
    auto d = data(*q);
    near(d[0], 32, 0, "DROP: a build of two bars, in 16ths");
    // (two beats, four eighths, eight 16ths, sixteen 32nds)
    near(d[2], 30, 0, "its roll's hits");
    double worst = 0.0;
    const size_t sw = 3 + (size_t) d[2] * 2 + 1 + (size_t) d[3 + (size_t) d[2] * 2];
    for (int i : { 0, 16, 32, 48, 64 }) worst = juce::jmax(worst, std::abs(std::log2(d[sw + (size_t) i] / (30.0 * std::exp2(i / 64.0 * 6.5)))));
    check(worst < 0.01, "its high-pass at five places as the engine's, octaves off: " + juce::String(worst, 4));
    r.png("curves_drop", 2.0f);
    put(r, b, 0, "4"), put(r, b, 1, "KICK+SNARE"), put(r, b, 2, "LOW-PASS"), put(r, b, 3, "1 BEAT");
    r.run(80.0);
    d = data(*q);
    check(d[0] == 64.0f && d[1] == 4.0f && d[3 + ((size_t) d[2] - 1) * 2] < 60.0f, "a gap of a beat: nothing in it, " + juce::String(d[3 + ((size_t) d[2] - 1) * 2]));
    pulled(r, *q, *q->riser, { 0.0f, -12.0f }, "RISER");
    r.png("curves_drop_pull", 2.0f);
    r.up();
    check(soon(r, s, 0, [](double v) { return v > 100.0; }), "RISER up: " + val(r, s, 0));
    r.pull(*q, mid(*q->crash), { 0.0f, 14.0f });
    r.run(60.0);
    check(soon(r, a, 3, [](double v) { return v < 100.0; }), "CRASH down: " + val(r, a, 3));
    // (30 Dec 2026) its EFFECT, the FAKE, a kick of the bank
    { const auto e = ad(3, 8, 10);
      const size_t n0 = d.size();
      r.until(3000.0, [&] { return r.x.list(e, 0) != nullptr && r.x.list(e, 1) != nullptr && r.x.list(e, 2) != nullptr; });
      put(r, b, 3, "1/2 BAR"), put(r, e, 0, "REVERSE"), put(r, e, 1, "1 BAR"), put(r, e, 2, "FAKE");
      msg([&] { r.p.hand("ANY", [](Core& k) { k.dropDo(LB_DR_PATTERN, LB_DR_ANY, 0), k.dropDo(LB_DR_KICK, LB_DR_ANY, 0); return true; }); });
      r.until(1500.0, [&] { return r.x.drop.chance != 0 && r.x.drop.know[LB_DR_KICK] == 1; });
      r.run(80.0);
      d = data(*q);
      const size_t w0 = 3 + (size_t) d[2] * 2 + 1 + (size_t) d[3 + (size_t) d[2] * 2];
      check(n0 > 0 && d[w0 + 71] == 16.0f && d[w0 + 72] == 4.0f && d[w0 + 73] == 1.0f, "DROP: a bar of REVERSE up to the GAP, the FAKE a beat of it");
      check(d[w0 + 74] >= 1.0f && d[w0 + 75] == 1.0f, "DROP: any pattern, any kick");
      r.png("curves_drop_effect", 2.0f);
      put(r, e, 1, "1 BEAT");
      msg([&] { r.p.hand("ANY", [](Core& k) { for (int l : { LB_DR_ROLL, LB_DR_GAP, LB_DR_EFFECT, LB_DR_IN_GAP }) k.dropDo(l, LB_DR_ANY, 0); return true; }); });
      r.run(80.0);
      r.png("curves_drop_random", 2.0f);
      put(r, b, 1, "KICK+SNARE"), put(r, e, 0, "NONE"), put(r, e, 2, "NOTHING"), put(r, a, 1, "SAME"), put(r, a, 0, "SAME"); }
    // pressed while it plays: where the build is, moving; the rest of it stands still
    put(r, b, 0, "1"), put(r, b, 3, "1/8");
    auto play = [&] { r.p.send(P::CmdButton, LB_PLAY, 1); r.run(40.0); r.p.send(P::CmdButton, LB_PLAY, 0); r.run(40.0); };
    play();
    msg([&] { r.x.proc.viewEdit(6, 2, 0, 0, 0); });
    const bool built = r.until(8000.0, [&] { return r.x.drop.state == 2 && r.x.beat.drop > 0.2f; });
    check(built, "the build goes: " + juce::String(r.x.beat.drop, 2));
    r.png("curves_drop_going", 2.0f);
    r.until(8000.0, [&] { return r.x.drop.state == 0; });
    play();
    r.show(*q, 300, 100, 1.5f);
    r.skin(5);
    r.run(100.0);
    r.png("curves_drop_paper_150");
    r.skin(0);
    // the pictures by their names
    int n = 0;
    for (auto* k : { "EQ", "EQ PRE", "EQ MID", "EQ KICK", "WAVE", "HARM", "ENV", "XSUB", "PITCH", "FX", "ROOM", "BRK MIX", "SPLIT", "FILL", "CHAOS", "DUCK", "CROSS", "DROP", "OUT" }) msg([&] { n += picture(r.c, k, ad(3, 2, 0)) != nullptr; });
    near(n, 19, 0, "nineteen pictures by their names");
    msg([&] { q.reset(); });
}

int go(const juce::StringArray& args)
{
    Rig r(args.isEmpty() ? juce::File() : juce::File::getCurrentWorkingDirectory().getChildFile(args[0]));
    const bool hid = Control::hidesMouse;
    Control::hidesMouse = false;
    const auto on = [&](const char* s) { return args.size() < 2 || args[1].contains(s); };
    if (on("eq")) eqPart(r);
    if (on("kick")) kickPart(r);
    if (on("mix")) mixPart(r);
    if (on("fx")) fxPart(r);
    if (on("keys")) keysPart(r);
    if (on("drop")) dropPart(r);
    Control::hidesMouse = hid;
    return 0;
}
wins::Test t { "curves", go };
}
