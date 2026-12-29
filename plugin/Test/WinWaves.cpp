// lbwin waves [DIR]: the sounds as pictures. Each opened at two sizes, two zooms, two skins; its handles pulled by a real mouse on real settings; what the core holds after
// it, what was painted for it, how long from the hand to the new wave.
#include "Win.h"
#include "../Source/win/Waves.h"
#include "../Source/win/Carry.h"
#include "../Source/OwnBreaks.h"
#include "../Source/Fm1Desk.h"
#include <juce_audio_formats/juce_audio_formats.h>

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
    msg([&] { ui::settings().getUserSettings()->setValue("oneKickParts", false); k = new KickView(r.c); });   // (another test may have left it on)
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
        r.run(40.0);
        const auto b = mid(r, *t.h);
        r.up();
        r.run(160.0);
        const auto v1 = val(r, ad(1, t.a), t.n);
        const bool up = XModel::read(v1).v > XModel::read(v0).v, want = t.by.x > 0.0f || (juce::roundToInt(t.by.x) == 0 && t.by.y < 0.0f);
        check(v1 != v0 && up == want, juce::String(t.what) + ": " + v0 + " to " + v1);
        check((b - (a + t.by)).getDistanceFromOrigin() < 7.0f, juce::String(t.what) + ": it stands under the hand, " + (b - (a + t.by)).toString());
        if (t.n != 0 || t.a == 68 || t.a == 69) continue;          // (an UNDO waits for a second)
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
        for (int i = 0; i < 6; ++i) {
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
        std::printf("  hand to the new wave: %.0f ms on average, %.0f at worst, %d of 6\n", n > 0 ? sum / n : -1.0, worst, n);
        check(n >= 5 && sum / juce::jmax(1, n) < 600.0, "the wave follows the hand");
    }
    // ATTACK FROM another kick: its seam. The SUB with a split: where the TAIL begins
    msg([&] { r.x.begin(ad(1, 79), 0); r.p.xStep(ad(1, 79), 0, 4); r.x.end(ad(1, 79), 0); });
    r.run(500.0);
    bool seam = false, there = false;
    msg([&] { seam = k->cross->isVisible(); there = k->hit->isVisible(); });
    check(seam && ! there, "ATTACK FROM " + val(r, ad(1, 79), 0) + ": the seam in the place of HIT");
    if (seam) {
        r.until(2000.0, [&] { return r.x.list(ad(1, 79), 1) != nullptr; });
        const auto v0 = val(r, ad(1, 79), 1);
        const auto a = mid(r, *k->cross);
        r.down(*k, a);
        r.drag(*k, a + Pt(70.0f, 0.0f), 8);
        r.run(60.0);
        const auto b = mid(r, *k->cross);
        r.png("waves_kick_seam", 2.0f);
        r.up();
        r.run(300.0);
        const auto v1 = val(r, ad(1, 79), 1);
        check(v0 != v1 && std::abs(b.x - a.x - 70.0f) < 14.0f, "the seam pulled 70 px: " + v0 + " to " + v1 + ", " + juce::String(b.x - a.x - 70.0f, 1) + " px off");
        r.undo();
    }
    r.undo();
    r.run(300.0);
    msg([&] { seam = k->cross->isVisible(); });
    check(! seam, "UNDO: HIT is back");
    // PARTS, the look, the ruler, the zoom, alone, BEFORE
    r.click(*k->bParts);
    check(r.until(4000.0, [&] { return k->parts(); }), "PARTS on");
    r.run(400.0);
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
    r.run(400.0);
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
    check(on && breakCols(r.c, bn) != nullptr, "SPLIT on, its other break read: " + bn);
    r.png("waves_break_split");
    r.p.hand("", [](Core& c) { c.viewEdit(5, 1, 0, -1, 0); return true; });
    r.run(200.0);
    // it plays: its head moves, the picture isn't painted again
    int d0 = 0, d1 = 0;
    msg([&] { d0 = b->drawn(); });
    r.p.send(P::CmdButton, LB_PLAY, 1);
    r.run(30.0);
    r.p.send(P::CmdButton, LB_PLAY, 0);
    r.run(400.0);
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
    r.p.hand("", [](Core& c) { c.step(3, 0, 0, 3, -1); return true; });
    written(r, false);
    msg([&] { own2.reset(); wave::pick(wave::Breaks, ui::WAVE_RGB); });
}

// how many different colours a thumbnail is made of (none: nothing is drawn)
int seen(const juce::Image& im)
{
    std::set<juce::uint32> v;
    for (int y = 0; y < im.getHeight(); y += 2) for (int x = 0; x < im.getWidth(); x += 2) v.insert(im.getPixelAt(x, y).getARGB());
    return (int) v.size();
}

void smallPart(Rig& r)
{
    msg([&] { wave::pick(wave::Sounds, ui::WAVE_ACTUEL); wave::pick(wave::Breaks, ui::WAVE_ACTUEL); });
    struct Wall : juce::Component
    {
        std::vector<std::unique_ptr<Thumb>> t;
        void resized() override { for (int i = 0; i < (int) t.size(); ++i) t[(size_t) i]->setBounds(4 + i % 8 * 80, 4 + i / 8 * 26, i / 8 == 7 ? 40 : 72, 22); }
    };
    Wall* w = nullptr;
    juce::StringArray br;
    msg([&] {
        w = new Wall;
        for (auto& b : r.p.breaks()) br.add(b.name);
        for (int i = 0; i < 64; ++i) {
            auto q = std::make_unique<Thumb>(r.c);
            if (i < 20) q->kick(i); else if (i < 23) q->drum(i - 19); else if (i == 23) q->kick(-1); else if (i < 40) q->slice(i - 24); else q->brk(br[(i * 5) % juce::jmax(1, br.size())]);
            w->addAndMakeVisible(*q);
            w->t.push_back(std::move(q));
        }
    });
    std::unique_ptr<Wall> own(w);
    r.count();
    const double t0 = nowMs();
    r.show(*w, 648, 216);
    auto drawn = [&] { int n = 0; for (auto& t : w->t) n += seen(t->picture(1.0f)) > 2; return n; };
    check(r.until(20000.0, [&] { return drawn() == 64; }), "64 small ones, all drawn");
    std::printf("  64 small ones the first time: %.0f ms\n", nowMs() - t0);
    r.run(200.0);
    r.png("waves_small", 2.0f);
    r.count();
    r.run(500.0);
    check(r.paints("thumb") == 0, "at rest: not one painted");
    // another sound: the one before stays until it is there
    int empty = 0, looks = 0;
    msg([&] { w->t[3]->kick(11); });
    for (int i = 0; i < 12; ++i) { msg([&] { ++looks; empty += seen(w->t[3]->picture(1.0f)) <= 2; }); r.run(10.0); }
    msg([&] { w->t[41]->brk(br[1]); });
    for (int i = 0; i < 12; ++i) { msg([&] { ++looks; empty += seen(w->t[41]->picture(1.0f)) <= 2; }); r.run(10.0); }
    check(empty == 0, "never empty in between, of " + juce::String(looks) + " looks");
    msg([&] { own.reset(); });
    // all 134 of the bank: how long each takes
    double most = 0.0, all = 0.0;
    int none = 0;
    msg([&] { for (auto& n : br) { const double a = nowMs(); if (breakCols(r.c, n) == nullptr) ++none; const double d = nowMs() - a; most = juce::jmax(most, d), all += d; } });
    std::printf("  %d breaks' waves: %.0f ms in all, %.1f at most for one, %d without\n", br.size(), all, most, none);
    check(br.size() > 100 && none == 0, "every break of the bank has its wave");
}

void drumPart(Rig& r)
{
    msg([&] { wave::pick(wave::Sounds, ui::WAVE_ACTUEL); });
    DrumView* v = nullptr;
    msg([&] { v = new DrumView(r.c, 1); });
    std::unique_ptr<DrumView> own(v);
    r.show(*v, 932, 118);
    check(r.until(6000.0, [&] { return v->picture() != nullptr && r.x.list(ad(2, 11, 1), 2) != nullptr && r.x.list(ad(2, 2, 1), 1) != nullptr; }), "the snare's picture and its lists come");
    r.run(150.0);
    r.png("waves_snare", 2.0f);
    struct T { int h, pg, n; Pt by; const char* what; };
    for (const T& t : { T { 0, 12, 2, { 0.0f, -14.0f }, "SNAP" }, T { 1, 2, 0, { 0.0f, -16.0f }, "PITCH DROP from higher" }, T { 1, 2, 1, { 40.0f, 0.0f }, "PITCH DROP longer" }, T { 2, 2, 2, { 0.0f, -16.0f }, "LIFT" },
                        T { 3, 11, 2, { 60.0f, 0.0f }, "DECAY longer" }, T { 3, 11, 3, { 0.0f, 10.0f }, "LEVEL down" } }) {
        Handle* h = nullptr;
        msg([&] { Handle* q[] = { v->snap, v->drop, v->lift, v->decay }; h = q[t.h]; });
        const auto a0 = ad(2, t.pg, 1);
        const auto v0 = val(r, a0, t.n);
        const auto a = mid(r, *h);
        r.down(*v, a);
        r.drag(*v, a + t.by, 8);
        r.run(30.0);
        const auto b = mid(r, *h);
        if (t.h == 3 && t.n == 2) r.png("waves_snare_decay", 2.0f);
        r.up();
        r.run(250.0);
        const auto v1 = val(r, a0, t.n);
        check(v0 != v1, juce::String(t.what) + ": " + v0 + " to " + v1);
        check(b.getDistanceFrom(a + t.by) < 12.0f, juce::String(t.what) + ": under the hand, " + juce::String(b.getDistanceFrom(a + t.by), 1) + " px");
        if (t.h != 0) continue;           // (an UNDO waits for a second: one of them)
        r.undo();
        same(val(r, a0, t.n), v0, juce::String(t.what) + ": UNDO");
    }
    // the hand to the new wave
    double sum = 0.0, most = 0.0;
    int n = 0;
    Pt p = mid(r, *v->decay);
    r.down(*v, p);
    for (int i = 1; i <= 5; ++i) {
        const void* was = nullptr;
        msg([&] { was = v->picture().get(); });
        const double t0 = nowMs();
        r.drag(*v, p + Pt(28.0f * (float) i, 0.0f), 1);
        if (r.until(1000.0, [&] { return v->picture().get() != was; })) { const double d = nowMs() - t0; sum += d, most = juce::jmax(most, d), ++n; }
    }
    r.up();
    r.undo();
    std::printf("  hand to the new wave: %.0f ms on average, %.0f at worst, %d of 5\n", sum / juce::jmax(1, n), most, n);
    check(n >= 3 && sum / n < 600.0, "a new wave for each new value (its list goes by some 13 MS)");
    for (int d = 2; d <= 3; ++d) {
        msg([&] { v->show(d); });
        r.until(3000.0, [&] { return v->picture() != nullptr; });
        r.run(200.0);
        r.png(d == 2 ? "waves_hat" : "waves_clap");
    }
    r.show(*v, 420, 84, 1.5f);
    r.skin(5);
    r.run(100.0);
    r.png("waves_clap_paper_150");
    r.skin(0);
    msg([&] { own.reset(); });
}

void outPart(Rig& r)
{
    OutStrip* o = nullptr;
    msg([&] { o = new OutStrip(r.c); });
    std::unique_ptr<OutStrip> own(o);
    r.show(*o, 932, 18);
    r.run(300.0);
    int rest = 0;
    msg([&] { rest = o->columns(); });
    r.png("waves_out_before", 2.0f);
    written(r, true);
    r.p.hand("", [](Core& c) { c.step(1, 1, 4, 0, 0); c.step(1, 1, 12, 0, 0); return true; });
    auto play = [&] { r.p.send(P::CmdButton, LB_PLAY, 1); r.run(30.0); r.p.send(P::CmdButton, LB_PLAY, 0); };
    play();
    r.run(1000.0);
    int n0 = 0, n1 = 0;
    msg([&] { n0 = o->columns(); });
    r.count();
    const double c0 = r.cpu(), t0 = nowMs();
    r.run(2000.0);
    const double dt = nowMs() - t0;
    double ms = r.cpu() - c0;
    msg([&] { n1 = o->columns(); });
    const int seenPaints = r.paints("out");
    r.png("waves_out", 2.0f);
    const double want = dt / 1000.0 * 932.0 / (8.0 * 60.0 / 170.0);
    msg([&] { o->setVisible(false); });   // (a second without it: what the model costs by itself)
    const double c1 = r.cpu();
    r.run(1000.0);
    const double base = 2.0 * (r.cpu() - c1);
    msg([&] { o->setVisible(true); });
    std::printf("  without it: %.1f ms\n", base);
    ms -= base;
    std::printf("  what goes out: %d columns in %.0f ms (%.0f at the tempo), %d paints, %.1f ms of the message thread: %.2f %% of a core\n", n1 - n0, dt, want, seenPaints, ms, 100.0 * ms / dt);
    check(n1 - n0 > want * 0.7 && n1 - n0 < want * 1.3, "it runs at the tempo, two bars wide");
    check(ms / dt < 0.1, "it costs little");
    // who sounds is told: the kick, the break
    float k = 0.0f, b = 0.0f;
    msg([&] { std::vector<P::MwCol> m(700); const int n = r.p.masterCols(m.data(), 700); for (int i = 0; i < n; ++i) k = juce::jmax(k, m[(size_t) i].who[0]), b = juce::jmax(b, m[(size_t) i].who[2]); });
    check(k > 0.05f && b > 0.05f, "a kick's and a break's share in what goes out: " + juce::String(k, 2) + ", " + juce::String(b, 2));
    play();
    r.run(900.0);
    bool rests = false;                  // (an effect's tail rings a while; then nothing at all)
    for (int i = 0; i < 16 && ! rests; ++i) {
        msg([&] { n0 = o->columns(); });
        r.count();
        r.run(300.0);
        msg([&] { n1 = o->columns(); });
        rests = n1 == n0 && r.paints("out") == 0;
    }
    check(rests, "silent: it rests on what was heard, nothing painted");
    r.show(*o, 500, 30, 1.5f);
    r.skin(5);
    r.run(60.0);
    r.png("waves_out_paper_150");
    r.skin(0);
    written(r, false);
    juce::ignoreUnused(rest);
    msg([&] { own.reset(); });
}

// a sound file of the player's: BAR 1 pulled, added, its wave everywhere a break's is
void draftPart(Rig& r)
{
    // (two bars of short knocks at 150, half a second of nothing before them)
    const auto f = juce::File::createTempFile(".wav");
    {
        juce::AudioBuffer<float> b(1, (int) (44100 * 4.2));
        b.clear();
        for (int i = 0; i < 16; ++i) for (int k = 0; k < 6000; ++k) if (const int at = 22050 + (int) (i * 8820.0) + k; at < b.getNumSamples()) b.setSample(0, at, (i % 2 ? 0.4f : 0.8f) * std::exp(-(float) k / 900.0f) * std::sin((float) k * (i % 4 == 2 ? 0.35f : 0.03f)));
        std::unique_ptr<juce::OutputStream> o = f.createOutputStream();
        if (auto w = juce::WavAudioFormat().createWriterFor(o, juce::AudioFormatWriterOptions().withSampleRate(44100.0).withNumChannels(1).withBitsPerSample(16))) w->writeFromAudioSampleBuffer(b, 0, b.getNumSamples());
    }
    DraftView* v = nullptr;
    int id = 0, told = 0;
    auto& own = *r.p.ownBreaks;
    msg([&] { v = new DraftView(r.c); v->onChange = [&] { ++told; }; id = own.drop(f); v->show(id); });
    std::unique_ptr<DraftView> keep(v);
    r.show(*v, 700, 90);
    OwnBreaks::Draft d;
    uint32_t s = 0;
    check(r.until(8000.0, [&] { own.draftIfNew(id, s, d); return d.state == OwnBreaks::Draft::Ready; }), "the file is read: " + d.say);
    r.until(1000.0, [&] { return told > 0; });
    r.run(100.0);
    r.png("waves_draft", 2.0f);
    const double was = d.start;
    float x = 0.0f, per = 0.0f;
    msg([&] { x = v->xAt(was); per = v->xAt(1.0) - v->xAt(0.0); });
    r.pull(*v, { x, 50.0f }, { per * 0.4f, 0.0f }, juce::ModifierKeys::commandModifier);   // (a beat later)
    r.run(300.0);
    own.draftIfNew(id, s, d);
    check(std::abs(d.start - was - 0.4) < 0.02, "BAR 1 pulled 0.4 s later: " + juce::String(was, 3) + " to " + juce::String(d.start, 3));
    // taken: a break like the others, its wave in the lists
    const auto home = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("lbwin-waves-" + juce::Uuid().toString());
    home.createDirectory();
    const auto before = std::exchange(Fm1Desk::homeAt, home);   // (never in the Documents of who runs the test)
    int number = -1;
    msg([&] { own.setName(id, "KNOCKS"); own.add(id, [&](bool ok, int n, const juce::String&) { number = ok ? n : -2; }); });
    r.until(8000.0, [&] { return number != -1; });
    juce::String nm;
    int cols = 0;
    msg([&] { if (number >= 0 && number < (int) r.p.breaks().size()) nm = r.p.breaks()[(size_t) number].name; if (auto p = breakCols(r.c, nm); p != nullptr) cols = p->n(); });
    check(number >= 0 && cols > 1000, "added: break " + juce::String(number + 1) + ", " + nm + ", with its wave");
    msg([&] { own.close(id); keep.reset(); });
    Fm1Desk::homeAt = before;
    home.deleteRecursively();
    f.deleteFile();
}

int go(const juce::StringArray& args)
{
    Rig r(args.isEmpty() ? juce::File() : juce::File::getCurrentWorkingDirectory().getChildFile(args[0]));
    const bool hid = Control::hidesMouse;
    Control::hidesMouse = false;
    const auto on = [&](const char* s) { return args.size() < 2 || args[1].contains(s); };
    if (on("kick")) kickPart(r);
    if (on("break")) breakPart(r);
    if (on("draft")) draftPart(r);
    if (on("small")) smallPart(r);
    if (on("drum")) drumPart(r);
    if (on("out")) outPart(r);
    Control::hidesMouse = hid;
    return 0;
}
wins::Test t { "waves", go };
}
