// lbwin waves [DIR]: the sounds as pictures. Each opened at two sizes, two zooms, two skins; its handles pulled by a real mouse on real settings; what the core holds after
// it, what was painted for it, how long from the hand to the new wave.
#include "Win.h"
#include "../Source/win/Waves.h"
#include "../Source/win/Carry.h"

namespace
{
using namespace win;
using P = LoafBreakerProcessor;
using wins::Rig;
using wins::check;
using wins::same;
using wins::msg;
using wins::nowMs;
using Pt = juce::Point<float>;
XModel::Ad ad(int kind, int a, int b = 0, int c = 0) { return XModel::ad(kind, a, b, c); }
juce::String val(Rig& r, XModel::Ad a, int k) { juce::String s; msg([&] { s = r.x.val(a, k); }); return s; }
double num(Rig& r, XModel::Ad a, int k) { return XModel::read(val(r, a, k)).v; }
Pt mid(Rig&, Handle& h) { Pt q; msg([&] { q = h.where(); }); return q; }
// h pulled from where it is by d (in its picture)
void pull(Rig& r, juce::Component& pic, Handle& h, Pt d, int mods = 0) { r.pull(pic, mid(r, h), d, mods); }

void kickPart(Rig& r)
{
    KickView* k = nullptr;
    msg([&] { k = new KickView(r.c); });
    std::unique_ptr<KickView> own(k);
    r.show(*k, 932, 116);
    check(r.until(6000.0, [&] { return k->picture() != nullptr && r.x.list(ad(1, 77), 0) != nullptr && r.x.list(ad(1, 71), 2) != nullptr && r.x.list(ad(1, 72), 1) != nullptr && r.x.list(ad(1, 69), 2) != nullptr
                                        && r.x.list(ad(1, 72), 0) != nullptr; }), "the kick's picture and its lists come");
    r.run(100.0);
    msg([&] { const auto& q = *k->picture(); int i = 0; while (i < q.n && q.c[(size_t) i * 5 + 1] - q.c[(size_t) i * 5] < 0.002f) ++i; std::printf("  the wave begins at %.2f ms\n", (double) i * q.ms / q.n); });
    r.png("waves_kick", 2.0f);
    double gap = 0.0;
    msg([&] { gap = k->nextMs(); });
    float bpm = 0.0f;
    msg([&] { bpm = r.x.m.bpm; });
    check(std::abs(gap - 60000.0 / bpm) < 1.0, "a beat to the next kick: " + juce::String(gap, 1) + " at " + juce::String(bpm, 1));

    // END: pulled to 180 ms, onto AIR, beyond, back
    const auto e0 = val(r, ad(1, 77), 0);
    Pt p = mid(r, *k->end), q;
    msg([&] { q = { k->xAt(180.0), p.y }; });
    r.count();
    r.down(*k, p);
    r.drag(*k, q, 10);
    r.run(40.0);
    r.png("waves_kick_end", 2.0f);
    same(val(r, ad(1, 77), 0), "180MS", "END pulled to 180 ms");
    msg([&] { q = { k->xAt(gap * 0.95), p.y }; });
    r.drag(*k, q, 10);
    r.run(30.0);
    same(val(r, ad(1, 77), 0), "10%", "END caught on AIR 10 %");
    r.png("waves_kick_air", 2.0f);
    r.up();
    r.run(500.0);
    same(val(r, ad(1, 77), 0), "10%", "the core has it so: AIR 10 %, not the 200 MS that stands at the same place of its gauge");
    int len0 = 0;
    msg([&] { len0 = k->picture()->len; });
    check(std::abs(len0 - gap * 0.95) < 20.0, "and the wave ends there: " + juce::String(len0) + " ms");
    std::printf("  a pull of END: %d paints of the picture, %d of handles, wave painted %d times\n", r.paints("kick"), r.paints("handle"), k->drawn());
    r.undo();
    same(val(r, ad(1, 77), 0), e0, "one UNDO for the whole pull");

    // each handle: the setting of its dial, and it stays under the hand
    struct T { Handle* h; int a, n; Pt by; const char* what; };
    for (const T& t : { T { k->punch, 69, 0, { 0.0f, 9.0f }, "PUNCH down" }, T { k->punch, 69, 2, { 40.0f, 0.0f }, "PUNCH longer" }, T { k->sub, 71, 0, { 0.0f, 12.0f }, "SUB down" }, T { k->tail, 76, 3, { -60.0f, 4.0f }, "TAIL shorter" },
                        T { k->time, 72, 1, { 50.0f, 0.0f }, "TIME longer" }, T { k->drop, 72, 0, { 0.0f, -14.0f }, "PITCH from higher" }, T { k->hit, 68, 0, { 0.0f, -12.0f }, "HIT up" }, T { k->grit, 75, 2, { 30.0f, 0.0f }, "GRIT longer" } }) {
        const auto v0 = val(r, ad(1, t.a), t.n);
        const auto a = mid(r, *t.h);
        r.down(*k, a);
        r.drag(*k, a + t.by, 8);
        r.run(20.0);
        const auto b = mid(r, *t.h);
        r.up();
        r.run(160.0);
        const auto v1 = val(r, ad(1, t.a), t.n);
        const bool up = XModel::read(v1).v > XModel::read(v0).v, want = t.by.x > 0.0f || (juce::roundToInt(t.by.x) == 0 && t.by.y < 0.0f);
        check(v1 != v0 && up == want, juce::String(t.what) + ": " + v0 + " to " + v1);
        check((b - (a + t.by)).getDistanceFromOrigin() < 7.0f, juce::String(t.what) + ": it stands under the hand, " + (b - (a + t.by)).toString());
        r.undo();
        same(val(r, ad(1, t.a), t.n), v0, juce::String(t.what) + ", undone");
    }
    // SHIFT finer
    {
        const double v0 = num(r, ad(1, 71), 0);
        pull(r, *k, *k->sub, { 0.0f, 12.0f }, juce::ModifierKeys::shiftModifier);
        r.run(120.0);
        const double v1 = num(r, ad(1, 71), 0);
        check(v0 - v1 >= 0.0 && v0 - v1 <= 6.0, "SHIFT: finer, " + juce::String(v0) + " to " + juce::String(v1));
        r.undo();
    }
    // the dial moves, the handle follows; a double click: as it came
    {
        const auto a = mid(r, *k->sub);
        msg([&] { r.x.begin(ad(1, 71), 0); r.x.setText(ad(1, 71), 0, "40%"); r.x.end(ad(1, 71), 0); });
        r.run(200.0);
        const auto b = mid(r, *k->sub);
        check(b.y > a.y + 8.0f, "the SUB's dial turned down: its handle comes down");
        juce::Rectangle<int> bd;
        msg([&] { bd = k->sub->getBounds(); });
        check(bd.toFloat().contains(b), "and is there");
        r.twice(*k, b);
        r.run(200.0);
        const auto s = val(r, ad(1, 71), 0);
        juce::String want;
        msg([&] { want = r.x.startVal(ad(1, 71), 0); });
        if (want.isNotEmpty()) same(s, want, "a double click on it: as it came");
    }
    // hand to pixel: a setting changed by a hand, the wave of it painted
    {
        double worst = 0.0, sum = 0.0;
        int n = 0;
        for (int i = 0; i < 12; ++i) {
            const auto a = mid(r, *k->sub);
            r.down(*k, a);
            std::shared_ptr<const Pics::Pic> was;
            msg([&] { was = k->picture(); });
            r.count();
            const double t0 = nowMs();
            r.drag(*k, a + Pt(0.0f, i & 1 ? -10.0f : 10.0f), 1);
            double got = -1.0;
            r.until(600.0, [&] { if (k->picture() != was) { got = nowMs() - t0; return true; } return false; });
            if (got > 0.0) worst = juce::jmax(worst, got), sum += got, ++n;
            r.up();
            r.run(60.0);
        }
        std::printf("  hand to the new wave: %.0f ms on average, %.0f at worst, %d of 12\n", n > 0 ? sum / n : -1.0, worst, n);
        check(n >= 11 && sum / juce::jmax(1, n) < 600.0, "the wave follows the hand");
    }
    // PARTS, the look, the ruler, the zoom, alone, BEFORE
    r.click(*k->bParts);
    check(r.until(4000.0, [&] { return k->parts(); }), "PARTS on");
    r.run(700.0);
    r.png("waves_kick_parts", 2.0f);
    r.click(*k->bParts);
    msg([&] { q = { k->xAt(100.0), (float) k->getHeight() - 8.0f }; });
    r.click(*k, q);
    r.run(40.0);
    r.png("waves_kick_ms", 1.0f);
    float z0 = 0.0f, z1 = 0.0f;
    msg([&] { z0 = k->zoom(); });
    r.pull(*k, q, { 120.0f, 0.0f });
    msg([&] { z1 = k->zoom(); });
    check(z1 > z0 * 1.2f, "the ruler pulled: closer");
    r.run(300.0);
    r.png("waves_kick_close", 1.0f);
    msg([&] { k->zoom(1.0f); });
    r.click(*k->bNext);
    r.run(500.0);
    double last = 0.0, len = 0.0;
    msg([&] { last = k->msAt((float) k->getWidth()); len = k->picture()->len; });
    check(last >= len, "alone: to its last ms, " + juce::String(len) + " of " + juce::String(last, 0));
    r.png("waves_kick_alone", 1.0f);
    r.click(*k->bNext);
    auto kept = std::make_shared<juce::MemoryBlock>();
    r.p.silent(false, [&](Core& c) { kept->setSize(c.kickSize()); int s = 0; lb_model_t m {}; c.model(&m); s = m.kslot - 1; c.kickRead(nullptr, 0, s, static_cast<uint8_t*>(kept->getData())); });
    msg([&] { k->before(kept); k->inMs(false); r.x.begin(ad(1, 77), 0); r.x.setText(ad(1, 77), 0, "10%"); r.x.end(ad(1, 77), 0); });
    r.run(700.0);
    r.png("waves_kick_before", 2.0f);
    msg([&] { k->showBefore(true); });
    r.png("waves_kick_as_kept", 1.0f);
    msg([&] { k->showBefore(false); k->before(nullptr); });
    r.undo();
    r.run(300.0);
    // the looks
    for (int i = 0; i < ui::WAVE_N; ++i) { msg([&] { wave::pick(wave::Sounds, i); k->repaint(); }); r.run(20.0); r.png("waves_kick_look_" + wave::names()[i].replaceCharacter(' ', '_').toLowerCase(), 1.0f); }
    msg([&] { wave::pick(wave::Sounds, ui::WAVE_RGB); k->repaint(); });
    // sizes, zoom, skins
    r.show(*k, 1254, 170);
    r.run(300.0);
    r.png("waves_kick_1600");
    r.show(*k, 520, 96, 1.5f);
    r.run(300.0);
    r.png("waves_kick_small_150");
    r.show(*k, 932, 116);
    r.skin(5);
    r.run(100.0);
    r.png("waves_kick_paper");
    r.skin(0);
    // nothing moves: nothing painted
    r.run(400.0);
    r.count();
    r.run(1000.0);
    check(r.paints() == 0, "at rest nothing is painted: " + r.painted());
    // heard on a click
    r.click(*k, { 400.0f, 50.0f });
    double loud = 0.0;
    r.run(150.0, [&] { loud = juce::jmax(loud, (double) r.x.level[2]); });
    msg([&] { own.reset(); });
}

// a break as the drawings have it, and a pattern under it
void written(Rig& r, bool on)
{
    r.p.hand("", [&](Core& c) {
        if (on) {
            for (int s = 0; s < 32; s += 4) c.step(1, 0, s, 0, 0);
            c.step(1, 0, 30, 0, 0), c.step(2, 0, 30, 1, 1);
            c.step(4, 0, 8, 0, 3), c.step(4, 0, 24, 0, 2), c.step(4, 0, 24, 2, 3), c.step(4, 0, 28, 0, 7), c.step(4, 0, 28, 3, 1);
        } else c.step(13, 0, 0, 0, 0);
        return true;
    });
    r.run(300.0);
}

void breakPart(Rig& r)
{
    msg([&] { wave::pick(wave::Breaks, ui::WAVE_ACTUEL); });   // (the look of the drawings)
    BreakView* b = nullptr;
    msg([&] { b = new BreakView(r.c); b->name = [&r] { return juce::String(r.x.seq.brkname); }; });
    std::unique_ptr<BreakView> own(b);
    r.show(*b, 932, 118);
    check(r.until(5000.0, [&] { return b->slices() == 16 && r.x.page[3].nsl == 16; }), "sixteen slices, each with its role");
    r.run(150.0);
    Pt q[16];
    msg([&] { for (int i = 0; i < 16; ++i) q[i] = b->cell(i).getCentre(); });
    std::set<int> got;
    int calls = 0;
    msg([&] { b->onChoose = [&](const std::set<int>& s) { got = s, ++calls; }; });
    r.click(*b, q[2]);
    check(calls == 1 && got == std::set<int> { 2 }, "a click takes slice 3");
    r.png("waves_break", 2.0f);
    r.click(*b, q[5], juce::ModifierKeys::shiftModifier);
    check(got == std::set<int> { 2, 3, 4, 5 }, "SHIFT: up to 6");
    r.click(*b, q[9], juce::ModifierKeys::commandModifier);
    check(got == std::set<int> { 2, 3, 4, 5, 9 }, "CTRL: one more");
    r.click(*b, q[3], juce::ModifierKeys::commandModifier);
    check(got == std::set<int> { 2, 4, 5, 9 }, "CTRL: one less");
    r.png("waves_break_several");
    r.click(*b, q[2]);
    r.click(*b, q[2]);
    check(got.empty(), "the only one clicked again: none");
    // carried
    r.down(*b, q[6]);
    r.drag(*b, q[6] + Pt(60.0f, 10.0f), 8);
    Cargo k;
    msg([&] { if (Carry::now() != nullptr) k = *Carry::now(); });
    check(k.kind == Cargo::Slice && k.index == 6 && k.picture.isValid(), "slice 7 carried, its wave with it");
    r.png("waves_break_carried");
    r.key(juce::KeyPress(juce::KeyPress::escapeKey));
    r.up();
    // the marks of the player's own break
    int m = -1;
    float to = 0.0f;
    msg([&] { b->onMark = [&](int i, float x) { m = i, to = x; }; });
    float x5 = 0.0f;
    msg([&] { x5 = b->cell(5).getX(); });
    r.pull(*b, { x5, 60.0f }, { 14.0f, 0.0f });
    check(m == 5 && std::abs(to - (x5 + 14.0f) / 932.0f) < 0.002f, "a mark pulled: slice 6 begins 14 pixels later");
    msg([&] { b->onMark = {}; });
    // BRK MIX
    msg([&] { b->byRole(true); r.x.begin(ad(3, 5, 5), 1); });
    r.run(300.0);
    msg([&] { r.x.put(ad(3, 5, 5), 1, 0.2f); r.x.end(ad(3, 5, 5), 1); });
    r.run(200.0);
    r.png("waves_break_roles");
    r.undo();
    msg([&] { b->byRole(false); });
    // SPLIT, its other break
    r.p.hand("", [](Core& c) { c.viewEdit(5, 1, 1, 3, 0); c.viewEdit(5, 1, 0, 1, 0); return true; });
    r.run(500.0);
    bool on = false;
    juce::String bn;
    msg([&] { on = r.x.page[4].sp_on != 0; bn = r.x.page[4].sp_b; });
    check(on && breakCols(bn) != nullptr, "SPLIT on, its other break read: " + bn);
    r.png("waves_break_split");
    r.p.hand("", [](Core& c) { c.viewEdit(5, 1, 0, -1, 0); return true; });
    r.run(200.0);
    // it plays: its head moves, the picture isn't painted again
    int d0 = 0, d1 = 0;
    msg([&] { d0 = b->drawn(); });
    r.p.send(P::CmdButton, LB_PLAY, 1);
    r.run(30.0);
    r.p.send(P::CmdButton, LB_PLAY, 0);
    r.run(700.0);
    r.png("waves_break_plays");
    r.count();
    const double c0 = r.cpu();
    r.run(1000.0);
    const double c1 = r.cpu();
    msg([&] { d1 = b->drawn(); });
    std::printf("  a second of a playing break: %d paints of it, %d of its head, wave drawn %d times, %.1f ms of the message thread\n", r.paints("break"), r.paints("playhead"), d1 - d0, c1 - c0);
    check(d1 == d0 && r.paints("playhead") > 15, "the head moves over a still picture");
    r.p.send(P::CmdButton, LB_PLAY, 1);
    r.run(30.0);
    r.p.send(P::CmdButton, LB_PLAY, 0);
    r.run(200.0);
    r.show(*b, 420, 70, 1.5f);
    r.run(60.0);
    r.png("waves_break_small_150");
    r.show(*b, 932, 118);
    r.skin(5);
    r.run(60.0);
    r.png("waves_break_paper");
    r.skin(0);
    msg([&] { own.reset(); });

    // the lanes
    struct Two : juce::Component { LaneWave k, b, bs; Two(Ctx& c) : k(c, LaneWave::Kick), b(c, LaneWave::Break), bs(c, LaneWave::Break) { for (auto* q : { &k, &b, &bs }) addAndMakeVisible(q); }
                                   void resized() override { k.setBounds(0, 0, getWidth(), 30); b.setBounds(0, 34, getWidth(), 50); bs.setBounds(0, 88, getWidth(), 28); } };
    Two* t = nullptr;
    msg([&] { t = new Two(r.c); t->b.named(true); });
    std::unique_ptr<Two> own2(t);
    r.show(*t, 932, 120);
    written(r, true);
    r.run(400.0);
    int n = 0;
    msg([&] { n = t->b.bars(); t->b.hold(8, 9); });
    check(n == 2, "two bars");
    r.png("waves_lanes", 2.0f);
    // a snare's step isn't the kick lane's business
    r.run(100.0);
    r.count();
    r.p.hand("", [](Core& c) { c.step(1, 1, 4, 0, 0); return true; });
    r.run(250.0);
    check(r.paints("kick lane") == 0, "a snare put: the kick's lane isn't drawn again");
    r.p.hand("", [](Core& c) { c.step(3, 0, 0, 3, 1); return true; });
    r.run(300.0);
    msg([&] { n = t->k.bars(); });
    std::printf("  the kick's lane made longer: %d bars\n", n);
    msg([&] { t->k.bars(4); t->b.bars(4); t->bs.bars(4); });
    r.run(300.0);
    msg([&] { t->k.repaint(); });
    r.png("waves_lanes_4bars", 2.0f);
    written(r, false);
    msg([&] { own2.reset(); wave::pick(wave::Breaks, ui::WAVE_RGB); });
}

int go(const juce::StringArray& args)
{
    Rig r(args.isEmpty() ? juce::File() : juce::File::getCurrentWorkingDirectory().getChildFile(args[0]));
    const bool hid = Control::hidesMouse;
    Control::hidesMouse = false;
    const auto on = [&](const char* s) { return args.size() < 2 || args[1] == s; };
    if (on("kick")) kickPart(r);
    if (on("break")) breakPart(r);
    Control::hidesMouse = hid;
    return 0;
}
wins::Test t { "waves", go };
}
