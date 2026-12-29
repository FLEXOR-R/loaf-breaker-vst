// What a setting does, drawn (Curves.h): what the pictures share, and the EQs.
#include "Curves.h"
#include <juce_dsp/juce_dsp.h>

namespace win
{
using Pics = LoafBreakerProcessor;
float gaugeAt(XModel& x, XModel::Ad a, int k, double v)
{
    const auto* l = x.list(a, k);
    float g = juce::jmax(0.0f, x.norm(a, k));
    if (l == nullptr) return g;
    double best = 1.0e12;
    for (int i = 0; i < l->v.size() && i < (int) l->at.size(); ++i)
        if (const auto q = XModel::read(l->v[i]); q.ok && std::abs(q.v - v) < best) best = std::abs(q.v - v), g = l->at[(size_t) i];
    return g;
}
double curve::bandDb(double f, double hz, double db, double q, int kind)   // (dsp/kick.c kick_eq_db, dsp/brk_fx.c eq_band: one filter; where its digital self really is)
{
    constexpr double pi = 3.14159265358979, SR = 44100.0;
    if (kind == 2) { return db + bandDb(f, hz, -db, q, 1); }
    const double w = std::tan(pi * juce::jmin(f, SR * 0.49) / SR) / std::tan(pi * hz / SR), a = std::pow(10.0, db / 40.0), x = w * w;
    double u, v;
    if (kind == 1) {
        const double y = a * x / (q * q);
        u = a * a * ((a - x) * (a - x) + y), v = (1.0 - a * x) * (1.0 - a * x) + y;
    } else {
        const double y = (1.0 - x) * (1.0 - x);
        u = y + x * a * a / (q * q), v = y + x / (a * a * q * q);
    }
    return 10.0 * std::log10(u / juce::jmax(v, 1.0e-12));
}

// ---- what they share ----
Curve::Curve(Ctx& cc, const char* name, Form f, uint32_t pieces) : Touch(cc), form(f)
{
    setName(name);
    setOpaque(f == Form::Full);
    board = std::make_unique<Board>(c, *this, pieces);
    board->told = [this](const XModel::Moved& m) { told(m); again(); };
    if (f == Form::Tile) setInterceptsMouseClicks(false, false), setAccessible(false);   // (a click on it is its column's)
}
Curve::~Curve() = default;
void Curve::watch(XModel::Ad a) { board->watch(a); }
double Curve::num(XModel::Ad a, int k, double none) { const auto q = XModel::read(c.x.val(a, k)); return q.ok ? q.v : none; }
float Curve::at(XModel::Ad a, int k, float none) { const float g = c.x.norm(a, k); return g >= 0.0f ? g : none; }
Handle& Curve::handle(ValueRef x, ValueRef y, Role r, const char* part, const juce::StringArray& names, Handle::Shape s)
{
    auto& h = board->add<Handle>(x, y, r, s);
    h.part = part, h.names = names;
    // (what the hand changes said beside it, both ways when there are two)
    h.onPull = [this, &h, x, y](juce::Point<float>) {
        h.words = x != nullptr && y != nullptr ? x->name() + " " + x->text() + "   " + y->name() + " " + y->text() : juce::String();
        again();
    };
    hooks.push_back(&h);
    return h;
}
void Curve::again()
{
    std::vector<float> d;
    read(d);
    if (d == now) return;
    now.swap(d);
    place();
    repaint();
}
void Curve::place() { for (auto* h : hooks) h->place(); }
juce::Rectangle<float> Curve::area() const { return getLocalBounds().toFloat(); }
void Curve::paint(juce::Graphics& g)
{
    painted(*this);
    if (now.empty()) { read(now); place(); }   // (before it was told anything)
    if (full()) g.fillAll(col(Role::well));
    else box(g, area(), Role::well, Role::N, 3.0f);
    juce::Graphics::ScopedSaveState s(g);
    if (! full()) g.reduceClipRegion(getLocalBounds().reduced(1));
    draw(g, area());
}

void curve::path(juce::Graphics& g, const float* v, int n, const std::function<juce::Point<float>(int, float)>& at, juce::Colour k, float thick)
{
    juce::Path p;
    p.preallocateSpace(n * 3 + 8);
    for (int i = 0; i < n; ++i) { const auto q = at(i, v[i]); i ? p.lineTo(q) : p.startNewSubPath(q); }
    g.setColour(k);
    g.strokePath(p, juce::PathStrokeType(thick, juce::PathStrokeType::curved));
}

Picks::Picks(Ctx& cc, int many, std::function<void(juce::Graphics&, juce::Rectangle<float>, int, juce::Colour)> d, std::function<void(int)> p) : Touch(cc), n(many), draw(std::move(d)), pick(std::move(p))
{
    setName("picks");
    help.key = { "CLICK", "TAKE IT" };
}
juce::Rectangle<float> Picks::cell(int i) const { const float w = (float) (getWidth() + 3) / (float) juce::jmax(1, n); return { (float) i * w, 0.0f, w - 3.0f, (float) getHeight() }; }
void Picks::paint(juce::Graphics& g)
{
    painted(*this);
    for (int i = 0; i < n; ++i) {
        const auto r = cell(i).reduced(0.5f);
        const bool on = i == at;
        box(g, r, on ? Role::raised : i == under ? Role::held : Role::field, on ? Role::ink : Role::line);
        const bool words = i < names.size() && r.getHeight() >= 34.0f && width(names[i], 12.0f, Semi) <= r.getWidth() - 2.0f;
        draw(g, r.reduced(4.0f, 3.0f).withTrimmedBottom(words ? 13.0f : 0.0f), i, col(on ? Role::ink : Role::mid));
        if (words) text(g, names[i], r.withTop(r.getBottom() - 16.0f), 12.0f, Semi, on ? Role::ink : Role::mid, juce::Justification::centred);
    }
    if (ringed()) ring(g, getLocalBounds().toFloat());
}
void Picks::mouseMove(const juce::MouseEvent& e)
{
    int u = -1;
    for (int i = 0; i < n; ++i) if (cell(i).contains(e.position)) u = i;
    if (u != under) { under = u; repaint(); tell(); }
}
void Picks::mouseExit(const juce::MouseEvent& e) { if (under != -1) { under = -1; repaint(); } Touch::mouseExit(e); }
Help Picks::helpNow()
{
    auto h = help;
    const int i = under >= 0 ? under : at;
    if (i >= 0 && i < names.size()) h.value = names[i];
    if (says && i >= 0) if (const auto s = says(i); s.isNotEmpty()) h.sentence = s;
    return h;
}
void Picks::click(const juce::MouseEvent& e) { for (int i = 0; i < n; ++i) if (cell(i).contains(e.position)) pick(i); }
bool Picks::keyPressed(const juce::KeyPress& k)
{
    const int d = k.isKeyCode(juce::KeyPress::rightKey) ? 1 : k.isKeyCode(juce::KeyPress::leftKey) ? -1 : 0;
    if (d == 0) return Touch::keyPressed(k);
    pick(juce::jlimit(0, n - 1, at + d));
    return true;
}

// ---- the EQs ----
namespace
{
// a band's ring: pulled with ALT it is its width; taken, it is the band in hand
struct BandRing : Handle
{
    BandRing(Ctx& cc, ValueRef x, ValueRef y, ValueRef qq) : Handle(cc, x != nullptr ? std::move(x) : nullptr, std::move(y), Role::ink), q(std::move(qq)) {}
    ~BandRing() override { if (turning) q->end(); }          // (as Handle's own: the window shut on it)
    ValueRef q;
    std::function<void()> taken;
    void mouseDown(const juce::MouseEvent& e) override { if (taken) taken(); Handle::mouseDown(e); }
    Help helpNow() override
    {
        auto h = Handle::helpNow();
        if (q != nullptr) h.key.insert(2, "ALT PULL"), h.key.insert(3, "Q " + q->text());
        return h;
    }
protected:
    void pull(const juce::MouseEvent& e) override
    {
        if (! turning && ! isMine) { isMine = true; if (e.mods.isAltDown() && q != nullptr) { turning = true; last = e.position.y; q->begin(); g = q->at(); } }
        if (! turning) { Handle::pull(e); return; }
        const float y = e.getEventRelativeTo(getParentComponent()).position.y;
        if (first) last = e.getEventRelativeTo(getParentComponent()).mouseDownPosition.y, first = false;
        g = juce::jlimit(0.0f, 1.0f, g + (last - y) / 200.0f * (e.mods.isShiftDown() ? 0.1f : 1.0f));
        last = y;
        if (std::abs(g - q->at()) > 0.0001f) q->put(g);
        if (onPull) onPull(where());
        tell();
    }
    void letGo(const juce::MouseEvent& e) override
    {
        if (std::exchange(turning, false)) { q->end(); if (onPull) onPull(where()); }
        else Handle::letGo(e);
        isMine = false, first = true;
    }
private:
    bool turning = false, isMine = false, first = true;
    float g = 0.0f, last = 0.0f;
};
// how wide a band is: one of the two short marks at its sides
struct Wing : Handle
{
    Wing(Ctx& cc, ValueRef q) : Handle(cc, std::move(q), nullptr, Role::ink, Handle::Bar) {}
    bool hitTest(int x, int y) override { return std::abs((float) x - (float) getWidth() * 0.5f) <= 9.0f && std::abs((float) y - (float) getHeight() * 0.5f) <= 11.0f; }
    void paint(juce::Graphics& g) override
    {
        painted(*this);
        const auto r = juce::Rectangle<float>(0.0f, 0.0f, isOver() || isHeld() ? 4.0f : 3.0f, 13.0f).withCentre(where() - getPosition().toFloat());
        g.setColour(juce::Colour(0xff0b0b0a)); g.fillRect(r.expanded(1.5f));
        g.setColour(col(isOver() || isHeld() ? Role::ink : Role::mid)); g.fillRect(r);
        if (ringed()) ring(g, r.expanded(5.0f, 4.0f));
    }
};
const char* const SAY[3] = { "Before the drive: what the dirt bites on.", "Between the drive and the DISTO: what the DISTO bites on.", "After the dirt: the whole kick, as it goes out." };
juce::String dbText(double v) { const int n = juce::roundToInt(v); return (n > 0 ? "+" : "") + juce::String(n); }
}

Eq::Eq(Ctx& cc, What w, Form f, XModel::Ad slot) : Curve(cc, w == Effect ? "eq fx" : "eq", f, w == Effect ? 0u : (uint32_t) Pics::PcEq * 7u), what(w)
{
    using X = XModel;
    if (w == Effect) {
        const auto s = X::ad(slot.kind, slot.a, slot.b, 0), m = X::ad(slot.kind, slot.a, slot.b, 1);
        b.push_back({ .db = s, .hz = m, .q = m, .kDb = 0, .kHz = 0, .kind = 1, .hasQ = false });
        b.push_back({ .db = s, .hz = s, .q = m, .kDb = 1, .kHz = 3, .kQ = 1 });
        b.push_back({ .db = s, .hz = m, .q = m, .kDb = 2, .kHz = 2, .kind = 2, .hasQ = false });
        watch(s), watch(m);
    } else {
        const int a = w == Pre ? 89 : w == Mid ? 90 : 92, n = w == Mid ? 4 : 3;
        for (int i = 0; i < n; ++i) { const auto s = X::ad(1, a, 0, i + 1); b.push_back({ .db = s, .hz = s, .q = s, .kDb = 0, .kHz = 1, .kQ = 2, .kind = w == Kick ? (i == 0 ? 1 : i == 2 ? 2 : 0) : 0 }); watch(s); }
        if (w == Kick) watch(X::ad(1, 92, 0, 4));
        help = { w == Pre ? "PRE EQ" : w == Mid ? "MID EQ" : "KICK EQ", SAY[(int) w], {}, {}, {} };
    }
    if (w == Effect) help = { "EQ", "Three bands on what goes through it.", {}, {}, {} };
    if (! full()) return;
    static const char* const LMH[3] = { "LOW", "MID", "HIGH" };
    for (int i = 0; i < bands(); ++i) {
        auto& q = b[(size_t) i];
        const juce::String nm = w == Mid ? "BAND " + juce::String(i + 1) : juce::String(LMH[i]);
        auto& h = board->add<BandRing>(knob(c, q.hz, q.kHz), knob(c, q.db, q.kDb), q.hasQ ? knob(c, q.q, q.kQ) : nullptr);
        h.part = help.name;
        h.names = { nm };
        h.help.sentence = "Its level up and down, its frequency sideways.";
        h.toX = [this, i](juce::Point<float> p) { const auto& t = b[(size_t) i]; return gaugeAt(c.x, t.hz, t.kHz, 20.0 * std::pow(1000.0, (double) p.x / juce::jmax(1, getWidth()))); };
        h.toY = [this, i](juce::Point<float> p) { const auto& t = b[(size_t) i]; const double H = getHeight(); return gaugeAt(c.x, t.db, t.kDb, (H * 0.5 - p.y) / (H * 0.5 - 2.0) * range); };
        h.where = [this, i] { const auto& t = b[(size_t) i]; return juce::Point<float>(xOf(num(t.hz, t.kHz, 1000.0)), yOf(num(t.db, t.kDb))); };
        h.taken = [this, i] { take(i); };
        h.onPull = [this, i, &h](juce::Point<float>) {
            const auto& t = b[(size_t) i];
            h.words = c.x.val(t.db, t.kDb) + "  " + c.x.val(t.hz, t.kHz) + (t.hasQ ? "  Q " + c.x.val(t.q, t.kQ) : juce::String());
            again();
            if (! h.pulling()) repaint();   // (its number back)
        };
        q.ring = &h;
        hooks.push_back(&h);
        if (q.hasQ) for (int s = 0; s < 2; ++s) {
            auto& m = board->add<Wing>(knob(c, q.q, q.kQ));
            m.part = help.name, m.names = { nm + " WIDTH" };
            m.help.sentence = "How wide this band is.";
            m.toX = [this, i](juce::Point<float> p) {
                const auto& t = b[(size_t) i];
                const double o = 2.0 * juce::jmax(0.02, std::abs(std::log2(20.0 * std::pow(1000.0, (double) p.x / juce::jmax(1, getWidth())) / num(t.hz, t.kHz, 1000.0))));
                return gaugeAt(c.x, t.q, t.kQ, 1.0 / (2.0 * std::sinh(0.34657359 * o)));
            };
            m.where = [this, i, s] { const auto& t = b[(size_t) i]; return juce::Point<float>(xOf(num(t.hz, t.kHz, 1000.0) * std::pow(2.0, (s ? 0.5 : -0.5) * octaves(i))), yOf(num(t.db, t.kDb) * 0.5)); };
            m.onPull = [this, i, &m](juce::Point<float>) { const auto& t = b[(size_t) i]; m.words = "Q " + c.x.val(t.q, t.kQ); again(); };
            q.wide[s] = &m;
            hooks.push_back(&m);
            m.setVisible(false);
        }
    }
    for (auto& q : b) q.ring->toFront(false);
    take(0);
}
double Eq::octaves(int i) { const auto& t = b[(size_t) i]; return std::asinh(0.5 / juce::jmax(0.05, num(t.q, t.kQ, 0.8))) / 0.34657359; }
float Eq::xOf(double f) const { return (float) (std::log(juce::jmax(20.0, f) / 20.0) / std::log(1000.0) * getWidth()); }
float Eq::yOf(double d) const { const double H = getHeight(); return (float) (H * 0.5 - d / range * (H * 0.5 - 2.0)); }
void Eq::take(int i)
{
    i = juce::jlimit(0, bands() - 1, i);
    const bool other = sel != i;
    sel = i;
    place();
    if (! other) return;
    repaint();
    board->fresh();
    if (onTake) onTake(i);
}
void Eq::place()
{
    if (! full()) return;
    for (int i = 0; i < bands(); ++i) {
        auto& q = b[(size_t) i];
        q.ring->colour = i == sel ? Role::ink : Role::dim;
        for (auto* m : q.wide) if (m != nullptr) {
            const bool is = i == sel && XModel::read(c.x.val(q.q, q.kQ)).ok && ! c.x.val(q.q, q.kQ).containsIgnoreCase("SH");   // (a shelf has no two sides)
            if (m->isVisible() != is) m->setVisible(is), board->fresh();
        }
    }
    Curve::place();
}
void Eq::told(const XModel::Moved& m)
{
    if (what == Effect || ! full()) return;
    if (m.all) {
        // (the whole kick for its lows; its first 45 ms a sample a column, for its highs)
        board->view.pictures({ { .of = Pics::PicAsk::InHand, .ms = 400, .n = 2000, .block = nullptr }, { .of = Pics::PicAsk::InHand, .ms = 45, .n = 1984, .block = nullptr } });
        for (auto& q : b) c.x.list(q.db, q.kDb), c.x.list(q.hz, q.kHz), c.x.list(q.q, q.kQ);
    }
    if (m.pics || m.all) {
        const auto p = c.x.pic({ .of = Pics::PicAsk::InHand, .ms = 400, .n = 2000, .block = nullptr }), q = c.x.pic({ .of = Pics::PicAsk::InHand, .ms = 45, .n = 1984, .block = nullptr });
        if (p != body || q != front) { body = p, front = q; sound(); repaint(); }
    }
}
void Eq::sound()
{
    spec.clear();
    if (body == nullptr || front == nullptr) return;
    constexpr int O = 12, L = 1 << O;
    static juce::dsp::FFT fft(O);
    auto power = [&](const Pics::Pic& p, bool mids) {   // (the lows: the middle between the lowest and the highest sample of a column)
        std::vector<float> d((size_t) L * 2, 0.0f);
        const int n = juce::jmin(L, p.n);
        for (int i = 0; i < n; ++i) d[(size_t) i] = (mids ? 0.5f * (p.c[(size_t) i * 5] + p.c[(size_t) i * 5 + 1]) : p.c[(size_t) i * 5 + 1]) * (i > n * 3 / 4 ? 0.5f - 0.5f * std::cos((float) (n - i) / (float) (n / 4) * juce::MathConstants<float>::pi) : 1.0f);
        fft.performFrequencyOnlyForwardTransform(d.data(), true);
        return d;
    };
    const auto lo = power(*body, true), hi = power(*front, false);
    const double rl = 1000.0 * body->n / body->ms, rh = 1000.0 * front->n / front->ms;
    auto band = [&](const std::vector<float>& d, double rate, double a, double z) {
        const double i0 = a / rate * L, i1 = juce::jmax(i0 + 1.0, z / rate * L);
        double s = 0.0;
        int k = 0;
        for (int i = juce::jmax(1, (int) i0); i <= (int) i1 && i < L / 2; ++i, ++k) s += (double) d[(size_t) i] * d[(size_t) i];
        return k > 0 ? std::sqrt(s / k * (z - a)) / rate : 0.0;   // (what an equal share of an octave holds, whatever the picture's own steps)
    };
    spec.assign((size_t) N, 0.0f);
    float top = 1.0e-9f;
    for (int i = 0; i < N; ++i) {
        const double a = hz(i) * 0.96, z = hz(i) * 1.04, t = juce::jlimit(0.0, 1.0, std::log2(hz(i) / 350.0));
        spec[(size_t) i] = (float) ((1.0 - t) * band(lo, rl, a, z) + t * band(hi, rh, a, z));
        top = juce::jmax(top, spec[(size_t) i]);
    }
    for (auto& s : spec) s = juce::jlimit(0.0f, 1.0f, 1.0f + 20.0f * std::log10(juce::jmax(1.0e-9f, s / top)) / 54.0f);
}
void Eq::read(std::vector<float>& d)
{
    d.resize((size_t) N);
    if (what == Effect) {
        double g[4], f[3];
        for (int j = 0; j < 3; ++j) g[j] = num(b[(size_t) j].db, b[(size_t) j].kDb), f[j] = num(b[(size_t) j].hz, b[(size_t) j].kHz, j == 0 ? 120.0 : j == 1 ? 1000.0 : 6000.0);
        g[3] = num(b[0].hz, 3);
        const double q = num(b[1].q, b[1].kQ, 0.707);
        for (int i = 0; i < N; ++i) {
            double s = g[3];
            for (int j = 0; j < 3; ++j) s += curve::bandDb(hz(i), f[j], g[j], j == 1 ? q : 0.707, j == 0 ? 1 : j == 2 ? 2 : 0);
            d[(size_t) i] = (float) s;
        }
    } else std::copy(std::begin(c.x.eq[what].db), std::end(c.x.eq[what].db), d.begin());
    double r = 18.0;
    for (auto& t : b) {
        d.push_back((float) num(t.db, t.kDb)), d.push_back((float) num(t.hz, t.kHz, 1000.0)), d.push_back((float) num(t.q, t.kQ, 0.7));
        if (full()) if (const auto* l = c.x.list(t.db, t.kDb); l != nullptr && l->v.size() > 1) r = juce::jmax(r, 1.08 * std::abs(XModel::read(l->v[l->v.size() - 1]).v));   // (as far as its level goes)
    }
    range = full() ? r : 12.0;
    d.push_back((float) range);
    if (what != Effect) for (int o = 0; o < 3; ++o) if (o != (int) what) for (int i = 0; i < N; i += 6) d.push_back(c.x.eq[o].db[i]);
}
void Eq::draw(juce::Graphics& g, juce::Rectangle<float> r)
{
    const float w = r.getWidth(), h = r.getHeight();
    if (full()) {
        g.setColour(mix(col(Role::well), col(Role::ink), 0.07f));
        for (double f : { 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0 }) g.fillRect(std::round(xOf(f)), 0.0f, 1.0f, h);
        for (int d : { -12, -6, 6, 12 }) g.fillRect(0.0f, std::round(yOf(d)), w, 1.0f);
        if (! spec.empty()) {
            juce::Path p;
            p.startNewSubPath(0.0f, h);
            for (int i = 0; i < N; ++i) p.lineTo(xOf(hz(i)), h - spec[(size_t) i] * h * 0.9f);
            p.lineTo(w, h);
            p.closeSubPath();
            g.setColour(mix(col(Role::well), col(Role::ink), 0.14f));
            g.fillPath(p);
        }
    }
    g.setColour(mix(col(Role::well), col(Role::ink), 0.2f));
    g.fillRect(0.0f, std::round(h * 0.5f), w, 1.0f);
    auto line = [&](const float* db, juce::Colour k, float thick) {
        juce::Path p;
        for (int i = 0; i < N; ++i) { const float x = (float) i / (N - 1) * w, y = juce::jlimit(-4.0f, h + 4.0f, yOf(db[i])); i ? p.lineTo(x, y) : p.startNewSubPath(x, y); }
        g.setColour(k);
        g.strokePath(p, juce::PathStrokeType(thick));
    };
    if (what != Effect) for (int o = 0; o < 3; ++o)
        if (o != (int) what && (full() || o != 1)) line(c.x.eq[o].db, mix(col(Role::well), col(Role::mid), 0.75f), 1.25f);
    line(now.data(), col(Role::ink), full() ? 2.0f : 1.75f);
    if (! full()) return;
    // the places: -12 0 +12, 50 HZ .. 5K
    if (h >= 110.0f) for (int d : { 12, 0, -12 }) text(g, dbText(d), { 3.0f, yOf(d) - 17.0f, 26.0f, 16.0f }, 13.0f, Medium, Role::dim);
    if (h >= 80.0f) for (auto [f, t] : { std::pair { 50.0, "50 HZ" }, { 200.0, "200" }, { 1000.0, "1K" }, { 5000.0, "5K" } })
        text(g, t, { xOf(f) - 24.0f, h - 18.0f, 48.0f, 16.0f }, 13.0f, Medium, Role::dim, juce::Justification::centred);
    for (int i = 0; i < bands(); ++i) {
        const auto& t = b[(size_t) i];
        if (t.ring->pulling()) continue;  // (its box says it)
        const double v = num(t.db, t.kDb);
        const auto p = t.ring->where();
        float y = p.y < 32.0f ? p.y + 12.0f : p.y - 29.0f;
        // (the curve is all the bands together: where it goes through the number, the number goes over it, 29 Dec 2026)
        const int at = juce::jlimit(0, N - 1, juce::roundToInt(p.x / w * (N - 1)));
        float hi = yOf(now[(size_t) at]), lo = hi;
        for (int k = juce::jmax(0, at - N / 40); k <= juce::jmin(N - 1, at + N / 40); ++k) hi = juce::jmin(hi, yOf(now[(size_t) k])), lo = juce::jmax(lo, yOf(now[(size_t) k]));
        if (hi < y + 18.0f && lo > y + 1.0f) y = hi > 21.0f ? hi - 20.0f : lo + 2.0f;
        const auto s = dbText(v), nb = what == Mid ? juce::String(i + 1) : juce::String();   // (the MID's four have no name but their number)
        const float a = nb.isEmpty() ? 0.0f : width(nb, 14.0f, Medium) + 5.0f, all = a + width(s, 14.0f, Bold);
        if (a > 0.0f) text(g, nb, { p.x - all * 0.5f, y, a, 18.0f }, 14.0f, Medium, Role::dim);
        text(g, s, { p.x - all * 0.5f + a, y, all - a + 2.0f, 18.0f }, 14.0f, Bold, i == sel ? Role::ink : Role::mid);
    }
}

// ---- the kick's three EQs in one place ----
struct EqCard::Card : Touch
{
    Card(Ctx& cc, EqCard& o, int band, const juce::String& nm) : Touch(cc), owner(o), i(band), title(nm)
    {
        setName("eq band");
        help = { nm, "A click takes this band.", {}, { "CLICK", "TAKE IT" }, {} };
        board = std::make_unique<Board>(c, *this);
        const auto& t = o.eq().band(juce::jmin(band, o.eq().bands() - 1));
        if (band >= o.eq().bands()) add(XModel::ad(1, 92, 0, 4), 0, "LEVEL");   // (KICK EQ's own level)
        else {
            add(t.db, t.kDb, "LEVEL"), add(t.hz, t.kHz, "FREQ"), add(t.q, t.kQ, "Q");
            if (o.shown() == 1) { auto& p = board->add<Pick>(knob(c, XModel::ad(1, 91), band)); p.names = { "TYPE" }, p.part = nm, p.size = 14.0f; p.addMouseListener(this, false); lines.push_back(&p); }
        }
        onClick = [this] { take(); };
    }
    void add(XModel::Ad a, int k, const char* n)
    {
        auto& l = board->add<Line>(knob(c, a, k));
        l.names = { n }, l.part = title;
        l.addMouseListener(this, false);
        lines.push_back(&l);
    }
    void take() { if (i < owner.eq().bands()) owner.eq().take(i); }
    void mouseDown(const juce::MouseEvent& e) override { if (e.eventComponent != this) { take(); return; } Touch::mouseDown(e); }
    void mouseUp(const juce::MouseEvent& e) override { if (e.eventComponent == this) Touch::mouseUp(e); }
    void mouseDrag(const juce::MouseEvent& e) override { if (e.eventComponent == this) Touch::mouseDrag(e); }
    void mouseDoubleClick(const juce::MouseEvent& e) override { if (e.eventComponent == this) Touch::mouseDoubleClick(e); }
    void mouseEnter(const juce::MouseEvent& e) override { if (e.eventComponent == this) Touch::mouseEnter(e); }
    void mouseExit(const juce::MouseEvent& e) override { if (e.eventComponent == this) Touch::mouseExit(e); }
    void resized() override
    {
        const int n = (int) lines.size(), top = 24, row = juce::jmin(24, (getHeight() - top - 2) / juce::jmax(1, n));
        for (int j = 0; j < n; ++j) lines[(size_t) j]->setBounds(7, top + j * row, getWidth() - 14, row);
    }
    void paint(juce::Graphics& g) override
    {
        painted(*this);
        const bool on = owner.eq().inHand() == i;
        box(g, getLocalBounds().toFloat().reduced(0.5f), on ? Role::raised : Role::card, on ? Role::mid : Role::line);
        text(g, title, { 8.0f, 4.0f, (float) getWidth() - 12.0f, 20.0f }, 14.0f, Bold, Role::ink);
    }
    EqCard& owner;
    int i;
    juce::String title;
    std::unique_ptr<Board> board;
    std::vector<juce::Component*> lines;
};
EqCard::EqCard(Ctx& cc, int w) : Touch(cc)
{
    setName("eq card");
    help = { "EQ", "The kick's three EQs: into the drive, into the DISTO, on the whole kick.", {}, {}, {} };
    tabs = std::make_unique<Tabs>(c, juce::StringArray { "PRE", "MID", "KICK" }, [this](int i) { show(i); });
    addAndMakeVisible(*tabs);
    show(w);
}
EqCard::~EqCard() = default;
void EqCard::show(int w)
{
    w = juce::jlimit(0, 2, w);
    if (w == which) return;
    which = w;
    tabs->show(w);
    cards.clear();
    plot = std::make_unique<Eq>(c, (Eq::What) w);
    addAndMakeVisible(*plot);
    const juce::StringArray nm = w == 1 ? juce::StringArray { "BAND 1", "BAND 2", "BAND 3", "BAND 4" } : w == 0 ? juce::StringArray { "LOW", "MID", "HIGH" } : juce::StringArray { "LOW", "MID", "HIGH", "ALL" };
    for (int i = 0; i < nm.size(); ++i) { cards.push_back(std::make_unique<Card>(c, *this, i, nm[i])); addAndMakeVisible(*cards.back()); }
    plot->onTake = [this](int) { for (auto& q : cards) q->repaint(); };
    resized();
    repaint();
}
void EqCard::resized()
{
    const int w = getWidth(), h = getHeight(), n = (int) cards.size(), low = which == 1 ? 112 : 104;
    if (w < 40 || h < 60 || plot == nullptr) return;
    tabs->setBounds(44, 5, juce::jmin(156, w - 48), 26);
    plot->setBounds(8, 36, w - 16, juce::jmax(40, h - 36 - low - 14));
    for (int i = 0; i < n; ++i) { const int x0 = 8 + i * (w - 16 + 4) / n, x1 = 8 + (i + 1) * (w - 16 + 4) / n - 4; cards[(size_t) i]->setBounds(x0, h - low - 8, x1 - x0, low); }
}
void EqCard::paint(juce::Graphics& g)
{
    painted(*this);
    panel(g, getLocalBounds().toFloat());
    text(g, "EQ", { 12.0f, 6.0f, 30.0f, 24.0f }, 18.0f, Bold, Role::ink);
    static const juce::StringArray T[3] = { { "BEFORE THE DRIVE", "INTO THE DRIVE", "" }, { "BEFORE THE DISTO", "INTO THE DISTO", "" }, { "ON THE WHOLE KICK", "THE WHOLE KICK", "" } };
    const float x = 206.0f, room = (float) getWidth() - x - 12.0f;
    if (room > 60.0f) text(g, fit(T[which], room, 13.0f, Medium), { x, 8.0f, room, 20.0f }, 13.0f, Medium, Role::dim, juce::Justification::centredRight);
}
} // namespace win
