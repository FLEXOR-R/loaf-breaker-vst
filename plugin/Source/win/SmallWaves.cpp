#include "Waves.h"

namespace win
{
namespace
{
Role ofDrum(int d) { return d == 1 ? Role::snare : d == 2 ? Role::hat : Role::clap; }
const char* const DRUM[4] = { "KICK", "SNARE", "HAT", "CLAP" };
float gaugeAt(XModel& x, XModel::Ad a, int k, double v)
{
    const auto* l = x.list(a, k);
    float g = juce::jmax(0.0f, x.norm(a, k));
    if (l == nullptr) return g;
    double best = 1.0e9;
    for (int i = 0; i < l->v.size() && i < (int) l->at.size(); ++i)
        if (const auto q = XModel::read(l->v[i]); q.ok && std::abs(q.v - v) < best) best = std::abs(q.v - v), g = l->at[(size_t) i];
    return g;
}
}

// ---- the snare, the hat, the clap ----
DrumView::DrumView(Ctx& cc, int drum) : Touch(cc), d(juce::jlimit(1, 3, drum))
{
    setName("drum");
    setOpaque(true);
    help.key = { "CLICK", "PLAY IT" };
    acts = [this] {
        MenuAsk a;
        a.title = DRUM[d];
        a.items.push_back({ .text = "PLAY IT", .act = [this] { c.proc.hear(d); } });
        Item l { .text = "HOW WAVES ARE DRAWN", .right = wave::names()[wave::picked(wave::Sounds)], .rule = true };
        for (int i = 0; i < ui::WAVE_N; ++i) l.sub.push_back({ .text = wave::names()[i], .act = [this, i] { wave::pick(wave::Sounds, i); repaint(); }, .on = wave::picked(wave::Sounds) == i });
        a.items.push_back(std::move(l));
        return a;
    };
    build();
}
void DrumView::show(int drum) { drum = juce::jlimit(1, 3, drum); if (drum == d) return; d = drum; pic = nullptr, span = 400; build(); tell(); }
void DrumView::build()
{
    help.name = juce::String("THE ") + DRUM[d];
    help.sentence = "As it is heard. A click plays it.";
    snap = drop = lift = decay = nullptr;
    board = std::make_unique<Board>(c, *this, Pics::PcModel);
    const auto snd = XModel::ad(2, 11, d), shp = XModel::ad(2, 12, d), spc = XModel::ad(2, 2, d);
    auto hook = [&](ValueRef x, ValueRef y, Role r, const juce::StringArray& names) {
        auto* h = &board->add<Handle>(std::move(x), std::move(y), r);
        h->part = DRUM[d], h->names = names, h->stem = (int) TOP - 4;
        h->onPull = [this, h](juce::Point<float>) {
            h->words = (h->up != nullptr ? h->up->name() + " " + h->up->text() + ", " : h->names.isEmpty() ? h->v->name() + " " : h->names[0] + " ") + h->v->text();
            for (auto* o : { snap, drop, lift, decay }) if (o != nullptr && o != h) o->place();
            repaint();
        };
        return h;
    };
    const auto up = [this](juce::Point<float> p) { return juce::jlimit(0.0f, 1.0f, (cy() - p.y) / (amp() - 4.0f)); };
    // what it bites with: SNAP, CUT, SPREAD
    snap = hook(nullptr, knob(c, shp, 2), Role::ink, {});
    snap->toY = up;
    snap->where = [this, shp] { return juce::Point<float>(xAt(6.0 * span / 400.0), cy() - juce::jmax(0.0f, c.x.norm(shp, 2)) * (amp() - 4.0f)); };
    if (d == 1) {
        // its pitch falls: from how high, for how long
        drop = hook(knob(c, spc, 1), knob(c, spc, 0), Role::ink, { "PITCH DROP" });
        drop->toX = [this, spc](juce::Point<float> p) { return gaugeAt(c.x, spc, 1, msAt(p.x)); };
        drop->toY = up;
        drop->where = [this, spc] {
            const auto q = XModel::read(c.x.val(spc, 1));
            return juce::Point<float>(xAt(q.ok ? q.v : 18.0 * span / 400.0), cy() - juce::jmax(0.0f, c.x.norm(spc, 0)) * (amp() - 4.0f));
        };
    }
    lift = hook(nullptr, knob(c, spc, 2), ofDrum(d), { "LIFT" });
    lift->toY = up;
    lift->where = [this, spc] { return juce::Point<float>(xAt(118.0 * span / 400.0), cy() - juce::jmax(0.0f, c.x.norm(spc, 2)) * (amp() - 4.0f)); };
    decay = hook(knob(c, snd, 2), knob(c, snd, 3), ofDrum(d), { "DECAY" });
    decay->toX = [this, snd](juce::Point<float> p) { return gaugeAt(c.x, snd, 2, msAt(p.x)); };
    decay->toY = up;
    decay->where = [this, snd] { const auto q = XModel::read(c.x.val(snd, 2)); return juce::Point<float>(xAt(q.ok ? q.v : 100.0), cy() - juce::jmax(0.0f, c.x.norm(snd, 3)) * (amp() - 4.0f)); };
    for (auto a : { snd, shp, spc }) board->watch(a);   // (asked for whatever is hidden: a handle hidden before its value came would never have come back)
    board->told = [this](const XModel::Moved& m) { told(m); };
    lay();
}
void DrumView::told(const XModel::Moved& m)
{
    const auto snd = XModel::ad(2, 11, d), spc = XModel::ad(2, 2, d);
    if (m.all) { c.x.list(snd, 2), c.x.list(snd, 3); if (d == 1) c.x.list(spc, 0), c.x.list(spc, 1); }
    if (m.all && asked.of == Pics::PicAsk::Drum) board->view.pictures({ asked });   // (shown again: it let its picture go while it was hidden, and what was drawn then stayed)
    if (auto p = c.x.pic(asked); p != nullptr && p != pic) {
        pic = p, ++rev;
        rule();
    }
    for (auto* h : { snap, drop, lift, decay }) if (h != nullptr) { const bool there = h->v->text().isEmpty() || h->v->state() < 3; if (h->isVisible() != there) h->setVisible(there); h->place(); }
    repaint();
}
// as long as it rings: 0.4 s, or twice, or four times; never while a hand has a handle, which would go from under it
void DrumView::rule()
{
    if (pic == nullptr) return;
    const int l = pic->len, want = l > 780 ? 1600 : l > 385 ? 800 : 400;
    if (want == span || (want < span && l > span * 45 / 100)) return;
    for (auto* h : { snap, drop, lift, decay })
        if (h != nullptr && h->pulling()) {
            if (! std::exchange(waiting, true)) juce::Timer::callAfterDelay(80, [me = juce::Component::SafePointer<DrumView>(this)] { if (me != nullptr) me->waiting = false, me->rule(); });
            return;
        }
    span = want;
    lay();
}
void DrumView::resized() { lay(); }
void DrumView::lay()
{
    if (getWidth() < 40 || board == nullptr) return;
    px = ((float) getWidth() - x0 - 40.0f) / (float) span;
    Pics::PicAsk a { .of = Pics::PicAsk::Drum, .i = d, .ms = span == 400 ? 440 : span + 40, .n = 1600 };
    if (a.key() != asked.key() || pic == nullptr) { asked = a; board->view.pictures({ a }); }
    for (auto* h : { snap, drop, lift, decay }) if (h != nullptr) h->place();
    ++rev;
    repaint();
}
void DrumView::waves(juce::Graphics& g)
{
    const float w = (float) getWidth(), h = (float) getHeight(), bot = h - FOOT;
    const auto well = col(Role::well), ink = col(Role::ink), cc = col(ofDrum(d));
    g.fillAll(well);
    const int by = px * 100.0f >= 70.0f ? 100 : px * 200.0f >= 70.0f ? 200 : 400;
    for (int t = 0; xAt(t) < w; t += by) {
        const float x = std::round(xAt(t));
        g.setColour(mix(well, ink, 0.09f));
        g.fillRect(x, TOP - 4.0f, 1.0f, h - TOP + 4.0f);
        if (const auto s = juce::String(t) + " MS"; x + 6.0f + width(s, 13.0f, Medium) < w) text(g, s, { x + 5.0f, bot + 1.0f, 80.0f, 16.0f }, 13.0f, Medium, Role::dim);
    }
    g.setColour(mix(well, ink, 0.15f));
    g.fillRect(0.0f, std::round(cy()), w, 1.0f);
    if (pic == nullptr) { text(g, juce::String("THE ") + DRUM[d] + " IS BEING DRAWN", { x0, cy() - 20.0f, 220.0f, 18.0f }, 13.0f, Medium, Role::dim); return; }
    const double late = wave::onset(*pic), per = (double) pic->n / pic->ms;
    {
        wave::Canvas cv(g, { 0.0f, cy() - amp(), w, amp() * 2.0f });
        wave::Ink k;
        k.gain = 0.97f / juce::jmax(0.02f, pic->peak), k.body = 0.75f, k.bodyMs = 7.0f, k.msPerPx = 1.0f / px;   // (a noise: its level is what is seen of it)
        cv.wave({ x0, cy() - amp(), w - x0, amp() * 2.0f }, pic->c.data(), pic->n, late * per, (msAt(w) + late) * per, wave::style(wave::Sounds, c.x.m.wstyle), k);
    }
    // round it, in its colour: how tall it is, over a turn of its note, without steps
    const int W = juce::jmax(1, 6 * pic->n / pic->ms);
    std::vector<float> top((size_t) pic->n), e((size_t) pic->n);
    for (int i = 0; i < pic->n; ++i) for (int u = juce::jmax(0, i - W); u <= juce::jmin(pic->n - 1, i + W); ++u) top[(size_t) i] = juce::jmax(top[(size_t) i], -pic->c[(size_t) u * 5], pic->c[(size_t) u * 5 + 1]);
    for (int i = 0; i < pic->n; ++i) { float v = 0.0f; for (int u = i - W; u <= i + W; ++u) v += top[(size_t) juce::jlimit(0, pic->n - 1, u)]; e[(size_t) i] = v / (float) (2 * W + 1) / juce::jmax(0.02f, pic->peak); }
    auto env = [&](double ms) { return e[(size_t) juce::jlimit(0, pic->n - 1, (int) (ms * per))]; };
    for (float s : { 1.0f, -1.0f }) {
        juce::Path p;
        for (float x = x0; x < w; x += 2.0f) { const float y = cy() - s * juce::jmin(1.0f, env(msAt(x) + late) * 0.97f) * amp(); if (x > x0) p.lineTo(x, y); else p.startNewSubPath(x, y); }
        g.setColour(well.withAlpha(0.8f)); g.strokePath(p, juce::PathStrokeType(4.0f));
        g.setColour(cc); g.strokePath(p, juce::PathStrokeType(1.5f));
    }
}
void DrumView::paint(juce::Graphics& g)
{
    painted(*this);
    if (looks != wave::stamp()) looks = wave::stamp(), ++rev;
    still.draw(g, getLocalBounds(), rev, [this](juce::Graphics& q) { waves(q); }, true);
    if (drop != nullptr && drop->isVisible() && drop->up->text() != "OFF") {
        // (its pitch: from the ring down to the note)
        const auto q = drop->where();
        juce::Path p;
        const float y0 = q.y, y1 = cy() + amp() - 3.0f, T = juce::jmax(4.0f, q.x - x0);
        for (float x = x0; x < (float) getWidth() - 40.0f; x += 2.0f) { const float y = y1 + (y0 - y1) * std::exp(-2.2f * juce::jmax(0.0f, x - x0 - T) / T); if (x > x0) p.lineTo(x, y); else p.startNewSubPath(x, y); }
        g.setColour(col(Role::well).withAlpha(0.8f)); g.strokePath(p, juce::PathStrokeType(4.25f));
        g.setColour(col(Role::ink)); g.strokePath(p, juce::PathStrokeType(1.75f));
    }
    float at = 2.0f;
    std::vector<Handle*> v;
    for (auto* h : { snap, drop, lift, decay }) if (h != nullptr && h->isVisible()) v.push_back(h);
    std::stable_sort(v.begin(), v.end(), [](auto* a, auto* b) { return a->where().x < b->where().x; });
    for (auto* h : v) {
        const auto s = h->names.isEmpty() ? h->v->name() : h->names[0];
        const float ww = width(s, 13.0f, Bold) + 2.0f;
        at = juce::jmax(at, juce::jmin(h->where().x - ww * 0.5f, (float) getWidth() - ww - 2.0f));
        if (at + ww > (float) getWidth()) break;
        text(g, s, { at, 1.0f, ww, 15.0f }, 13.0f, Bold, h->colour);
        at += ww + 5.0f;
    }
}

// ---- any sound, small ----
Thumb::Thumb(Ctx& cc) : c(cc), view(cc.x, [this](const XModel::Moved& m) { told(m); })
{
    setName("thumb");
    setInterceptsMouseClicks(false, false);
}
void Thumb::set(What w, Pics::PicAsk a, const juce::String& n, int i)
{
    if (w == what && a.key() == ask.key() && n == name && i == index) return;
    what = w, ask = std::move(a), name = n, index = i;
    if (what != Sound) pic = nullptr;
    if (what != Bank) cols = nullptr;    // (else the one before, until the new one is there)
    view.show({}, what == Slice ? (uint32_t) Pics::PcWave | (uint32_t) (Pics::PcView << 4) : (uint32_t) Pics::PcModel);
    view.pictures(what == Sound ? std::vector<Pics::PicAsk> { ask } : std::vector<Pics::PicAsk> {});
    waits = what == Bank;
    ++rev;
    repaint();
}
void Thumb::kick(int k) { set(Sound, { .of = k < 0 ? Pics::PicAsk::InHand : Pics::PicAsk::Memory, .i = juce::jmax(0, k), .ms = 500, .n = 240 }, {}, k); }
void Thumb::word(int k, int i) { set(Sound, { .of = Pics::PicAsk::InHand, .ms = 360, .n = 200, .part = (uint8_t) (Pics::PicAsk::WORDED + 32 * (k & 1) + (i & 31)) }, {}, -3); }
void Thumb::drum(int k) { set(Sound, { .of = Pics::PicAsk::Drum, .i = juce::jlimit(1, 3, k), .ms = 300, .n = 240 }, {}, k); }
void Thumb::kick(std::shared_ptr<const juce::MemoryBlock> b) { if (b == nullptr) nothing(); else set(Sound, { .of = Pics::PicAsk::Block, .ms = 500, .n = 240, .block = std::move(b) }, {}, -2); }
void Thumb::brk(const juce::String& n) { set(Bank, {}, n, 0); }
void Thumb::slice(int s) { set(Slice, {}, {}, s); }
void Thumb::nothing() { set(Nothing, {}, {}, -1); }
void Thumb::dim(bool b) { if (faint == b) return; faint = b; ++rev; repaint(); }
void Thumb::grey(bool b) { if (plain == b) return; plain = b; ++rev; repaint(); }
void Thumb::told(const XModel::Moved& m)
{
    bool n = m.has(Pics::PcModel) && looks != wave::stamp();
    if (what == Sound) if (auto p = c.x.pic(ask); p != nullptr && p != pic) pic = std::move(p), n = true;
    if (what == Slice && (m.has(Pics::PcWave) || hand.a == nullptr)) n |= hand.take(c);
    if (n) { ++rev; repaint(); }
}
void Thumb::wave(juce::Graphics& g, juce::Rectangle<float> r)
{
    wave::Canvas cv(g, r);
    wave::Ink k;
    k.alpha = faint ? 0.45f : 1.0f;
    if (plain) k.flat = col(Role::faint);
    if (what == Sound && pic != nullptr) {
        k.gain = 0.98f / juce::jmax(0.02f, pic->peak), k.body = 0.3f, k.bodyMs = ask.of == Pics::PicAsk::Drum ? 6.0f : 20.0f, k.msPerPx = (float) pic->ms / r.getWidth();
        cv.wave(r, pic->c.data(), pic->n, wave::onset(*pic) * pic->n / pic->ms, pic->n, wave::style(wave::Sounds, c.x.m.wstyle), k);
    } else if (what == Bank && cols != nullptr) {
        k.solid = false, k.gain = 0.98f / juce::jmax(0.02f, cols->peak());
        cv.wave(r, cols->c.data(), cols->n(), 0.0, cols->n(), wave::style(wave::Breaks, c.x.m.wstyle), k);
    } else if (what == Slice && hand.a != nullptr && index >= 0 && index + 1 < (int) hand.cuts.size()) {
        k.solid = false, k.gain = hand.gainA * 0.98f;
        cv.wave(r, hand.a->c.data(), hand.a->n(), (double) hand.cuts[(size_t) index] * hand.a->n(), (double) hand.cuts[(size_t) index + 1] * hand.a->n(), wave::style(wave::Breaks, c.x.m.wstyle), k);
    }
}
void Thumb::paint(juce::Graphics& g)
{
    painted(*this);
    if (waits) {
        // (a break read from the bank: a millisecond or two; one a frame, the others at the next ones, their place as it was until then)
        static double lastMade = 0.0;
        const double now = juce::Time::getMillisecondCounterHiRes();
        if (now - lastMade < 10.0) juce::Timer::callAfterDelay(12, [me = juce::Component::SafePointer<Thumb>(this)] { if (me != nullptr) me->repaint(); });
        else { if (auto p = breakCols(c, name); p != nullptr) cols = p; else cols = nullptr; waits = false, ++rev; lastMade = juce::Time::getMillisecondCounterHiRes(); }
    }
    if (looks != wave::stamp()) looks = wave::stamp(), ++rev;
    if (what == Nothing) return;
    still.draw(g, getLocalBounds(), rev, [this](juce::Graphics& q) { wave(q, getLocalBounds().toFloat()); });
}
juce::Image Thumb::picture(float s)
{
    juce::Image im(juce::Image::ARGB, juce::jmax(1, juce::roundToInt((float) getWidth() * s)), juce::jmax(1, juce::roundToInt((float) getHeight() * s)), true);
    juce::Graphics g(im);
    g.addTransform(juce::AffineTransform::scale(s));
    wave(g, getLocalBounds().toFloat());
    return im;
}

// ---- what goes out ----
OutStrip::OutStrip(Ctx& cc) : c(cc), view(cc.x, [this](const XModel::Moved& m) { told(m); })
{
    setName("out");
    setOpaque(true);
    setInterceptsMouseClicks(false, false);
    view.show({}, Pics::PcModel | Pics::PcBeat | Pics::PcLevels);
}
void OutStrip::seconds(double s) { if (std::abs(s - wide) > 0.001) { wide = s; fit(); } }
void OutStrip::fit()
{
    if (getWidth() < 2 || getHeight() < 2) { ring = {}; return; }
    const int w = juce::jmax(2, juce::roundToInt((float) getWidth() * px)), h = juce::jmax(2, juce::roundToInt((float) getHeight() * px));
    if ((int) kept.size() != w) {        // (what was there kept, the newest at the right)
        std::vector<Col> k((size_t) w);
        const int n = juce::jmin(w, (int) kept.size());
        for (int i = 0; i < n; ++i) k[(size_t) (w - n + i)] = kept[(size_t) ((at + (int) kept.size() - n + i) % (int) kept.size())];
        kept.swap(k);
        at = 0;
    }
    ring = juce::Image(juce::Image::RGB, w, h, false);
    juce::Image::BitmapData d(ring, juce::Image::BitmapData::writeOnly);
    for (int x = 0; x < w; ++x) line(d, x, kept[(size_t) x]);
    skin = skinStamp();
    repaint();
}
void OutStrip::line(juce::Image::BitmapData& d, int x, const Col& q) const
{
    // one column: its colour is that of what sounded in it, the louder the more
    const auto well = col(Role::well);
    const float k = q.who[0] * q.who[0] * 1.6f, dr = q.who[1] * q.who[1], b = q.who[2] * q.who[2], s = k + dr + b;
    juce::Colour cc = col(Role::dim);
    if (s > 1.0e-7f) {
        const auto K = col(Role::kick), D = col(Role::snare), B = col(Role::brk);
        auto m = [&](float a, float e, float f) { return (juce::uint8) juce::jlimit(0.0f, 255.0f, (a * k + e * dr + f * b) / s * 0.85f); };
        cc = juce::Colour(m(K.getRed(), D.getRed(), B.getRed()), m(K.getGreen(), D.getGreen(), B.getGreen()), m(K.getBlue(), D.getBlue(), B.getBlue()));
    }
    const float mid = (float) d.height * 0.5f;
    // (its peak, the same up and down: in so few pixels a kick's turns would only be a saw. A little taller than it is when it is soft, so that a break under a kick is seen)
    const float tall = q.pk < 0.0f ? 0.0f : juce::jmax(px * 0.5f, std::pow(juce::jmin(1.0f, q.pk), 0.7f) * mid), y0 = mid - tall, y1 = mid + tall;
    const bool over = q.pk >= 1.0f;
    const int a = juce::roundToInt(y0), e = juce::roundToInt(y1), red = juce::jmax(1, juce::roundToInt(2.0f * px));
    auto rgb = [](juce::Colour x) { juce::PixelRGB z; z.setARGB(255, x.getRed(), x.getGreen(), x.getBlue()); return z; };
    const auto w8 = rgb(well), in = rgb(cc), top = rgb(col(Role::bad));
    auto* p = d.getPixelPointer(x, 0);
    for (int y = 0; y < d.height; ++y, p += d.lineStride) *reinterpret_cast<juce::PixelRGB*>(p) = over && (y < red || y >= d.height - red) ? top : y >= a && y < e ? in : w8;
}
void OutStrip::take()
{
    const int now = c.proc.masterAt();
    if (ring.isNull() || kept.empty()) return;
    const double beat = 60.0 / juce::jlimit(20.0, 400.0, c.x.m.bpm > 0.0f ? (double) c.x.m.bpm : 170.0), per = juce::jmax(0.05, (wide > 0.0 ? wide : beat * 8.0) * c.proc.masterColsPerSec() / (double) kept.size());
    if (next < 0.0 || next > (double) now + 1.0 || (double) now - next > (double) Pics::MW_N * 0.9) next = (double) now;
    const int from = (int) next, n = juce::jmin(Pics::MW_N - 1, now - from);
    if (n <= 0) return;
    static thread_local std::vector<Pics::MwCol> m;
    m.resize((size_t) n);
    const int got = c.proc.masterCols(m.data(), n), first = c.proc.masterAt() - got;   // (a column may have come meanwhile: a pixel's worth)
    juce::ignoreUnused(first);
    juce::Image::BitmapData d(ring, juce::Image::BitmapData::readWrite);
    int drawn = 0;
    while (next + per <= (double) now) {
        const int a = (int) next - from, b = juce::jmax(a + 1, (int) (next + per) - from);
        next += per;
        Col q;
        q.pk = 0.0f;
        for (int i = a; i < juce::jmin(b, got); ++i) {
            const auto& z = m[(size_t) i];
            q.pk = juce::jmax(q.pk, -z.mn, z.mx);
            for (int j = 0; j < 3; ++j) q.who[j] = juce::jmax(q.who[j], z.who[j]);
        }
        // (silence: a little of it is drawn, then it rests on what was heard)
        quiet = q.pk < 0.0002f ? quiet + 1 : 0;
        held = q.pk = juce::jmax(q.pk, held * (float) std::exp(-per / c.proc.masterColsPerSec() / 0.012));   // (over a turn of a kick's note)
        if (quiet > juce::roundToInt(6.0f * px)) continue;
        kept[(size_t) at] = q;
        line(d, at, q);
        at = (at + 1) % (int) kept.size();
        ++made, ++drawn;
    }
    if (drawn > 0) repaint();
}
void OutStrip::told(const XModel::Moved&)
{
    if (! isShowing()) return;
    take();
    if (const double now = juce::Time::getMillisecondCounterHiRes(); told_ && now - readAt > 250.0) {   // (four times a second: read, not watched)
        readAt = now;
        const float l = c.proc.lufsS.load(), p = c.proc.tpDb.load();
        const auto s = l > -69.0f ? juce::String(l, 1) + " LUFS   PEAK " + juce::String(p, 1) + " DB" : juce::String();
        if (s != said) said = s, ++rev, repaint();
    }
}
void OutStrip::paint(juce::Graphics& g)
{
    painted(*this);
    const float s = juce::jlimit(0.25f, 8.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    if (std::abs(s - px) > 0.0005f || skin != skinStamp()) { px = s; fit(); }
    if (ring.isNull()) return;
    {
        const juce::Graphics::ScopedSaveState keep(g);
        g.setImageResamplingQuality(juce::Graphics::lowResamplingQuality);
        const int w = ring.getWidth();
        // (its two halves: the oldest from `at`)
        g.drawImageTransformed(ring, juce::AffineTransform::translation((float) -at, 0.0f).scaled(1.0f / px));
        if (at > 0) g.drawImageTransformed(ring, juce::AffineTransform::translation((float) (w - at), 0.0f).scaled(1.0f / px));
    }
    const float h = (float) getHeight(), w = (float) getWidth();
    if (made == 0) text(g, win::fit({ "WHAT GOES OUT IS DRAWN HERE", "OUT" }, w - 12.0f, 13.0f, Medium), { 6.0f, 0.0f, w - 12.0f, h }, 13.0f, Medium, Role::dim);
    else if (told_ && h >= 16.0f && said.isNotEmpty()) {
        const float ww = width(said, 13.0f, Semi) + 12.0f;
        if (ww < w * 0.4f)
            figs.draw(g, { 0, 0, (int) std::ceil(ww), getHeight() }, rev, [&](juce::Graphics& q) { q.fillAll(col(Role::well).withAlpha(0.72f)); text(q, said, { 6.0f, 0.0f, ww, h }, 13.0f, Semi, Role::value); });
    }
}
}
