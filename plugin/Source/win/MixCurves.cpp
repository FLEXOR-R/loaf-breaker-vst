// Who gives way to whom, and what becomes of the break (Curves.h): DUCK, CROSS, BRK MIX, CHAOS, SPLIT, FILL, drawn.
#include "Curves.h"

namespace win
{
using P = LoafBreakerProcessor;
namespace
{
const XModel::Ad DK = XModel::ad(3, 5, 3), RE = XModel::ad(4, 0), CR = XModel::ad(3, 5, 6), BM = XModel::ad(3, 5, 5), CH = XModel::ad(3, 13, 1), SPT = XModel::ad(3, 12, 1), FI = XModel::ad(3, 13, 3);
constexpr uint32_t VCHAOS = P::PcView << 3, VSPLIT = P::PcView << 4;
juce::Colour faint(float t) { return mix(col(Role::well), col(Role::ink), t); }
float backwards(const std::function<double(double)>& f, double want)   // the gauge that stands there
{
    double best = 1.0e12;
    float g = 0.0f;
    for (int i = 0; i <= 200; ++i) if (const double d = std::abs(f(i / 200.0) - want); d < best) best = d, g = (float) i / 200.0f;
    return g;
}
double attackMs(double g) { return 0.1 * std::pow(300.0, g); }      // (the core's own gauges: app/ui, att_ms, rel_ms)
double releaseMs(double g) { return 20.0 * std::pow(40.0, g); }
void label(juce::Graphics& g, const juce::String& s, juce::Rectangle<float> r, Role role = Role::dim, juce::Justification j = juce::Justification::centredLeft)   // over a picture: on its own ground
{
    const float tw = width(s, 13.0f, Medium) + 6.0f;
    auto q = j.testFlags(juce::Justification::right) ? r.withLeft(r.getRight() - tw) : r.withWidth(tw);
    g.setColour(col(Role::well).withAlpha(0.85f));
    g.fillRect(q);
    text(g, s, q.reduced(3.0f, 0.0f), 13.0f, Medium, role, j);
}
// a kick's outline, as a lane has it: its body falling away
void kickRow(juce::Graphics& g, juce::Rectangle<float> r, double span, double beat, juce::Colour c)
{
    g.setColour(c);
    for (double t = 0.0; t < span - 0.01 * beat; t += beat) {
        const float x0 = r.getX() + (float) (t / span) * r.getWidth(), w = (float) (beat / span) * r.getWidth();
        for (float x = 0.0f; x < w; x += 1.0f) { const float a = std::exp(-x / w * 3.2f) * (x < 1.0f ? 1.0f : 0.9f) * r.getHeight() * 0.48f; if (a > 0.4f) g.fillRect(x0 + x, r.getCentreY() - a, 1.0f, a * 2.0f); }
    }
}
}

// ---- DUCK ----
struct Duck::Veil : juce::Component
{
    Duck& o;
    Veil(Duck& d) : o(d) { setName("duck line"); setInterceptsMouseClicks(false, false); }
    void paint(juce::Graphics& g) override
    {
        painted(*this);
        if (o.now.empty()) return;
        o.line(g, (float) getWidth(), true);
        label(g, "KICK", { 2.0f, 3.0f, 100.0f, 17.0f }, Role::kick);
        label(g, o.gives(), { 2.0f, o.bottom() - 20.0f, (float) getWidth() - 6.0f, 17.0f }, Role::ink, juce::Justification::centredRight);   // (DUCK is pulled at the left)
        // (their names beside them, until a hand has one: its box says it then)
        for (auto [h, s] : { std::pair { o.deep, "DUCK" }, { o.back, "RELEASE" } }) if (! h->pulling()) {
            const auto p = h->where();
            // (29 Dec 2026: where RELEASE's handle would be over DUCK's name, a narrow window or a short release, the name goes to the other side)
            if (const auto q = o.back->where(); h == o.deep && q.x - p.x < 26.0f + width(s, 14.0f, Bold) && std::abs(q.y - p.y) < 20.0f && p.x > 60.0f) {
                label(g, s, { p.x - 93.0f, juce::jlimit(2.0f, o.bottom() - 19.0f, p.y), 80.0f, 17.0f }, Role::kick, juce::Justification::centredRight);
                continue;
            }
            label(g, s, { p.x + 13.0f, juce::jlimit(2.0f, o.bottom() - 19.0f, h == o.deep || std::abs(o.deep->where().y - p.y) < 3.0f ? p.y : p.y + 2.0f), 80.0f, 17.0f }, Role::kick);
        }
    }
};
void Duck::levels(float* out, int n, double span, const std::vector<double>& kicks, double attack, double release, double depth)
{
    // (app/render_duck.inc, a step every 8 samples: the two poles taken to the 8th)
    const double st = 8.0 / 44.1, a = 1.0 - std::pow(1.0 - 1.0 / (1.0 + attack * 44.1), 8.0), r = std::pow(1.0 - 1.0 / (release * 44.1), 8.0);
    double t = 0.0, e = 0.0, ms = 0.0;
    size_t k = 0;
    for (int i = 0; i < n; ++i) {
        for (const double to = i * span / (n - 1); ms <= to; ms += st) {
            while (k < kicks.size() && ms >= kicks[k]) t = 1.0, ++k;
            e += (t - e) * a;
            t *= r;
        }
        out[i] = (float) (1.0 - depth * e);
    }
}
Duck::Duck(Ctx& cc, Form f, bool lanes) : Curve(cc, "duck", f, lanes ? P::PcModel | P::PcSeq : P::PcModel), wide(lanes && f == Form::Full)
{
    help = { "DUCK", "The break under a bar of kicks: how far each kick pushes it down, how fast it comes back.", {}, {}, {} };
    watch(DK), watch(RE);
    if (! full()) return;
    if (wide) {
        help.sentence = "The kick over the break: how far each kick pushes it down, how fast it comes back.";
        kickLane = std::make_unique<LaneWave>(c, LaneWave::Kick), breakLane = std::make_unique<LaneWave>(c, LaneWave::Break), veil = std::make_unique<Veil>(*this);
        kickLane->bars(2), breakLane->bars(2);
        addAndMakeVisible(*kickLane), addAndMakeVisible(*breakLane), addAndMakeVisible(*veil);
    }
    auto xAt = [this](double ms) { return (float) (ms / span() * getWidth()); };
    deep = &handle(knob(c, RE, 3), knob(c, DK, 0), Role::kick, "DUCK", { "ATTACK, DUCK" });
    deep->help.sentence = "Down: the kick pushes further. Right: slower to give way.";
    // (at the bottom of the second kick's)
    auto dip = [this, xAt](double g) { return xAt(kick(1) + peak(attackMs(g)).x); };
    deep->toX = [dip](juce::Point<float> p) { return backwards(dip, p.x); };
    deep->toY = [this](juce::Point<float> p) { const auto k = peak(attackMs(at(RE, 3))); return juce::jlimit(0.0f, 1.0f, (p.y - top()) / juce::jmax(1.0f, (bottom() - top()) * k.y)); };
    deep->where = [this, dip] { const auto k = peak(attackMs(at(RE, 3))); return juce::Point<float>(dip(at(RE, 3)), top() + at(DK, 0) * (bottom() - top()) * k.y); };
    // (where half of it has come back, after the third; over the lanes, where all but a seventh has, after the same one: on the line as it is)
    back = &handle(knob(c, DK, 1), nullptr, wide ? Role::kick : Role::ink, "DUCK", { "RELEASE" }, wide ? Handle::Ring : Handle::Diamond);
    back->help.sentence = "How long the break takes to come back.";
    auto half = [this, xAt](double g) { return xAt(kick(wide ? 1 : 2) + peak(attackMs(at(RE, 3))).x + releaseMs(g) * (wide ? 1.9459 : 0.6931)); };
    back->toX = [half](juce::Point<float> p) { return backwards(half, p.x); };
    back->where = [this, half] {
        const float x = half(at(DK, 1));
        if (! wide || (int) now.size() < places()) return juce::Point<float>(x, top() + 0.5f * at(DK, 0) * (bottom() - top()) * peak(attackMs(at(RE, 3))).y);
        const int i = juce::jlimit(0, places() - 1, juce::roundToInt(x / juce::jmax(1.0f, (float) getWidth()) * (float) (places() - 1)));
        return juce::Point<float>(x, top() + 1.0f + (1.0f - now[(size_t) i]) * (bottom() - top() - 2.0f));
    };
    if (wide) {
        for (auto* h : { deep, back }) h->onPull = [this, f = h->onPull](juce::Point<float> p) { f(p); veil->repaint(); };   // (its name goes and comes back)
        return;
    }
    takes = &board->add<Pick>(knob(c, DK, 2));
    takes->names = { "TAKES" }, takes->part = "DUCK";
    takes->help.sentence = "What gives way to the kick: all, the break, the break but its snares, only what is under a frequency.";
}
Duck::~Duck() = default;
double Duck::span() const { return (wide ? 480000.0 : 240000.0) / juce::jmax(20.0, (double) c.x.m.bpm); }
double Duck::kick(int i) const { return i < (int) hits.size() ? hits[(size_t) i] : hits.empty() ? i * 60000.0 / juce::jmax(20.0, (double) c.x.m.bpm) : hits.back(); }
juce::Point<float> Duck::peak(double A)
{
    double R = releaseMs(at(DK, 1)), a = A + 1.0 / 44.1;
    if (std::abs(R - a) < 0.01) R += 0.02;
    const double t = a * R / (R - a) * std::log(R / a);
    return { (float) t, (float) ((std::exp(-t / R) - std::exp(-t / a)) * R / (R - a)) };
}
void Duck::resized()
{
    if (takes != nullptr) takes->setBounds(6, getHeight() - 26, juce::jmin(getWidth() - 12, 190), 22);
    if (wide) kickLane->setBounds(0, 0, getWidth(), (int) top() - 3), breakLane->setBounds(0, (int) top(), getWidth(), (int) (bottom() - top())), veil->setBounds(0, 0, getWidth(), (int) bottom());
    Curve::resized();
}
void Duck::read(std::vector<float>& d)
{
    hits.clear();
    if (! wide) for (int i = 0; i < 4; ++i) hits.push_back(i * span() / 4.0);
    else {                               // (the pattern's kicks, a step's own hits with them)
        const auto& q = c.x.seq;
        const int own = 16 * juce::jlimit(1, 4, q.bars[0]);
        for (int i = 0; i < 32; ++i) if (const int s = i % own; q.mask[0][s >> 4] >> (s & 15) & 1) for (int j = 0, n = 1 + (q.sb[0][s] & 3); j < n; ++j) hits.push_back((i + (double) j / n) * span() / 32.0);
    }
    const int n = places();
    d.resize((size_t) n);
    const float dep = at(DK, 0);
    levels(d.data(), n, span(), hits, num(RE, 3, 0.3), num(DK, 1, 75.0), dep);
    const float w = (float) (c.x.val(DK, 2).hashCode() % 65521);
    d.push_back(*std::min_element(d.begin(), d.begin() + n)), d.push_back(dep), d.push_back(w);
}
juce::String Duck::gives()
{
    const auto tk = c.x.val(DK, 2), who = tk.upToFirstOccurrenceOf(" +D", false, false);
    if (at(DK, 0) <= 0.0f) return "DUCK IS OFF";
    if (wide && hits.empty()) return "NO KICK IN THIS PATTERN: NOTHING GIVES WAY";
    if (tk == "ALL") return "THE BREAK AND THE DRUMS";
    return (who == "BREAK" || who.isEmpty() ? juce::String("THE BREAK") : who.startsWith("NO ") ? "THE BREAK, " + who : "THE BREAK UNDER " + who.fromFirstOccurrenceOf(" ", false, false)) + (tk.endsWith(" +D") ? " AND THE DRUMS" : "");
}
void Duck::line(juce::Graphics& g, float w, bool under)
{
    const float y0 = top(), H = bottom() - y0, dep = now[(size_t) places() + 1];
    const int n = places();
    const auto kc = col(Role::kick);
    auto at2 = [&](int i, float v) { return juce::Point<float>((float) i / (float) (n - 1) * w, y0 + 1.0f + (1.0f - v) * (H - 2.0f)); };
    if (dep > 0.0f) {
        juce::Path p;
        p.startNewSubPath(0.0f, y0);
        for (int i = 0; i < n; ++i) p.lineTo(at2(i, now[(size_t) i]));
        p.lineTo(w, y0);
        p.closeSubPath();
        g.setColour(under ? mix(col(Role::well), kc, 0.2f).withAlpha(0.72f) : wash(Role::kick, 0.2f).withAlpha(0.8f));
        g.fillPath(p);
    }
    if (full()) curve::path(g, now.data(), n, at2, col(Role::well), 4.5f);
    curve::path(g, now.data(), n, at2, dep > 0.0f ? kc : col(Role::mid), full() ? 2.0f : 1.5f);
}
void Duck::draw(juce::Graphics& g, juce::Rectangle<float> r)
{
    const float w = r.getWidth(), y0 = top(), y1 = bottom(), H = y1 - y0;
    if (wide) {                          // (the lanes and the line are over it: under them, where the bars are)
        for (int i = 0; i < 8; ++i) {
            const float x = (float) i / 8.0f * w, bw = w / 8.0f;
            const auto s = i % 4 == 0 ? "BAR " + juce::String(i / 4 + 1) : juce::String(i * 4 + 1);
            if (width(s, 13.0f, i % 4 ? Medium : Bold) + 6.0f < bw) text(g, s, { x + 4.0f, y1 + 2.0f, bw, 17.0f }, 13.0f, i % 4 ? Medium : Bold, i % 4 ? Role::dim : Role::ink);
        }
        return;
    }
    const float dep = now[N + 1];
    const auto kc = col(Role::kick);
    kickRow(g, { 0.0f, 2.0f, w, y0 - 6.0f }, 4.0, 1.0, full() ? wash(Role::kick, 0.75f) : kc);
    // the break: a hit an 8th, each as loud as what is left of it
    g.setColour(mix(col(Role::well), col(Role::brk), dep > 0.0f ? 0.5f : 0.3f));
    for (float x = 0.0f; x < w; x += full() ? 3.0f : 2.0f) {
        const float ph = std::fmod(x / w * 8.0f, 1.0f), lv = now[(size_t) juce::jlimit(0, N - 1, (int) (x / w * (N - 1)))];
        const float a = (0.2f + 0.8f * std::exp(-ph * 2.4f)) * (((int) (x / w * 8.0f) & 1) ? 1.0f : 0.8f) * lv * H;
        g.fillRect(x, y1 - a, full() ? 2.0f : 1.0f, a);
    }
    line(g, w, false);
    if (! full()) return;
    label(g, "THE KICKS", { 6.0f, 4.0f, w, 17.0f }, Role::kick);
    label(g, gives(), { 6.0f, y1 - 19.0f, w - 12.0f, 17.0f }, dep > 0.0f ? Role::mid : Role::ink, juce::Justification::centredRight);
}

// ---- CROSS ----
double Cross::gainAt(double t, double amount, double length, double back)
{
    // (app.c xb_: down in 1 ms, kept so long, back in a straight line)
    return t < 1.0 ? 1.0 - amount * t : t < length ? 1.0 - amount : t < length + back ? 1.0 - amount * (1.0 - (t - length) / juce::jmax(0.1, back)) : 1.0;
}
Cross::Cross(Ctx& cc, Form f) : Curve(cc, "cross", f)
{
    help = { "CROSS", "The kick makes room for the snare: how much of it goes, for how long.", {}, {}, {} };
    watch(CR);
    if (! full()) return;
    auto pic = [this] { return (double) getHeight() - 20.0; };
    auto places = [this](int k, double none) { const auto* l = c.x.list(CR, k); return [l, none](double g) { if (l == nullptr || l->v.isEmpty()) return none; const auto q = XModel::read(l->v[juce::jlimit(0, l->v.size() - 1, juce::roundToInt(g * (l->v.size() - 1)))]); return q.ok ? q.v : none; }; };
    deep = &handle(knob(c, CR, 1), knob(c, CR, 0), Role::snare, "CROSS", { "LENGTH, AMOUNT" });
    deep->help.sentence = "Down: more of the kick goes. Right: for longer.";
    deep->toX = [this, places](juce::Point<float> p) { return backwards(places(1, 30.0), p.x / getWidth() * 300.0); };
    deep->toY = [pic](juce::Point<float> p) { return juce::jlimit(0.0f, 1.0f, (float) ((p.y - 12.0) / pic())); };
    deep->where = [this, pic] { return juce::Point<float>((float) (num(CR, 1, 30.0) / 300.0 * getWidth()), (float) (12.0 + at(CR, 0) * pic())); };
    back = &handle(knob(c, CR, 2), nullptr, Role::ink, "CROSS", { "RETURN" }, Handle::Diamond);
    back->help.sentence = "How long the kick takes to come back.";
    back->toX = [this, places](juce::Point<float> p) { return backwards(places(2, 20.0), p.x / getWidth() * 300.0 - num(CR, 1, 30.0)); };
    back->where = [this] { return juce::Point<float>((float) ((num(CR, 1, 30.0) + num(CR, 2, 20.0)) / 300.0 * getWidth()), 12.0f); };
}
void Cross::read(std::vector<float>& d)
{
    const double a = at(CR, 0), L = num(CR, 1, 30.0), R = num(CR, 2, 20.0);
    if (full()) c.x.list(CR, 1), c.x.list(CR, 2);
    for (int i = 0; i < N; ++i) d.push_back((float) gainAt(i * 300.0 / (N - 1), a, L, R));
    d.push_back((float) a);
}
void Cross::draw(juce::Graphics& g, juce::Rectangle<float> r)
{
    const float w = r.getWidth(), h = r.getHeight(), a = now[N], y0 = full() ? 12.0f : 4.0f, m = h * 0.5f;
    for (float x = 0.0f; x < w; x += 1.0f) {
        const float e = std::exp(-x / w * 300.0f / 90.0f) * (m - 6.0f), v = now[(size_t) juce::jlimit(0, N - 1, (int) (x / w * (N - 1)))];
        if (v < 0.999f) { g.setColour(wash(Role::snare, 0.45f)); g.fillRect(x, m - e, 1.0f, e * 2.0f); }
        g.setColour(a > 0.0f ? wash(Role::kick, 0.8f) : wash(Role::kick, 0.35f));
        g.fillRect(x, m - e * v, 1.0f, e * v * 2.0f);
    }
    curve::path(g, now.data(), N, [&](int i, float v) { return juce::Point<float>((float) i / (N - 1) * w, y0 + (1.0f - v) * (h - y0 - (full() ? 8.0f : 4.0f))); }, a > 0.0f ? col(Role::ink) : col(Role::mid), full() ? 2.0f : 1.5f);
    if (! full()) return;
    if (a <= 0.0f) label(g, "CROSS IS OFF", { 0.0f, 18.0f, w - 6.0f, 17.0f }, Role::ink, juce::Justification::centredRight);
    else label(g, "THE KICK UNDER A SNARE, 300 MS", { 0.0f, 18.0f, w - 6.0f, 17.0f }, Role::dim, juce::Justification::centredRight);
}

// ---- BRK MIX ----
BreakMix::BreakMix(Ctx& cc, Form f) : Curve(cc, "brk mix", f, f == Form::Full ? (uint32_t) (P::PcWave | VCHAOS) : 0u)
{
    static const char* const NM[3] = { "KICK", "SNARE", "HAT" };
    static const Role R[3] = { Role::kick, Role::snare, Role::hat };
    help = { "BRK MIX", "How loud the kicks, the snares and the hats inside the break are.", {}, {}, {} };
    watch(BM);
    if (full()) for (int i = 0; i < 3; ++i) {
        auto* h = level[i] = &handle(nullptr, knob(c, BM, i), R[i], "BRK MIX", { NM[i] });
        h->help.sentence = juce::String("How loud the ") + (i == 0 ? "kicks" : i == 1 ? "snares" : "hats") + " that are in the break are. All the way down: none.";
        h->toY = [this](juce::Point<float> p) { const double lo = y(-18.0) + 8.0; return p.y >= lo ? 0.0f : juce::jmax(0.02f, gaugeAt(c.x, BM, 0, 12.0 - (p.y - 8.0) / (y(-18.0) - 8.0) * 30.0)); };
        h->where = [this, i] { return juce::Point<float>(x0(i), c.x.val(BM, i) == "OFF" ? (float) y(-18.0) : y(juce::jlimit(-18.0, 12.0, num(BM, i)))); };
    }
}
float BreakMix::x0(int i) const { const float w = (float) getWidth(); return full() ? w - juce::jlimit(120.0f, 210.0f, w * 0.45f) * (1.0f - ((float) i + 0.5f) / 3.0f) : 3.0f + ((float) i + 0.5f) * (w - 6.0f) / 3.0f; }
void BreakMix::read(std::vector<float>& d)
{
    for (int i = 0; i < 3; ++i) d.push_back(c.x.val(BM, i) == "OFF" ? -90.0f : (float) num(BM, i));
    d.push_back(c.x.val(BM, 3) == "OFF" ? 0.0f : 1.0f);
    if (! full()) return;
    const auto& v = c.x.page[3];
    for (int i = 0; i < 32; ++i) { const int s = v.ch_plain[i]; d.push_back(s < 0 || s >= v.nsl ? -1.0f : (float) v.role[s]); }
    d.push_back((float) c.x.wave.serial);
}
void BreakMix::draw(juce::Graphics& g, juce::Rectangle<float> r)
{
    static const char* const NM[3] = { "KICKS", "SNARES", "HATS" };
    static const Role R[3] = { Role::kick, Role::snare, Role::hat };
    const float w = r.getWidth(), h = r.getHeight(), lo = y(-18.0) + (full() ? 0.0f : 6.0f);
    const bool on = now[3] > 0.5f;
    const float bw = full() ? juce::jlimit(8.0f, 26.0f, (x0(1) - x0(0)) * 0.36f) : juce::jmax(3.0f, (w - 6.0f) / 3.0f * 0.62f);
    for (int i = 0; i < 3; ++i) {
        const float x = x0(i) - bw * 0.5f, t = now[(size_t) i] < -80.0f ? lo : juce::jmin(lo, y(juce::jlimit(-18.0f, 12.0f, now[(size_t) i])));
        g.setColour(faint(0.09f)); g.fillRect(x, y(12.0), bw, lo - y(12.0));
        g.setColour(on ? col(R[i]) : wash(R[i], 0.5f)); g.fillRect(x, t, bw, lo - t);
        g.setColour(faint(0.55f)); g.fillRect(x - 2.0f, std::round(y(0.0)), bw + 4.0f, 1.0f);
        if (full()) text(g, NM[i], { x0(i) - 34.0f, h - 20.0f, 68.0f, 16.0f }, 13.0f, Semi, Role::mid, juce::Justification::centred);
    }
    if (! full()) return;
    // the break's own wave, each slice as loud as its kind
    const juce::Rectangle<float> a(6.0f, 6.0f, x0(0) - 46.0f, h - 32.0f);
    const auto& mm = c.x.wave.mm;
    const int cols = (int) mm.size() / 2;
    if (cols > 0 && a.getWidth() > 40.0f) {
        float top = 0.05f;
        for (int i = 0; i < cols; ++i) top = juce::jmax(top, std::abs(mm[(size_t) i * 2 + 1]), std::abs(mm[(size_t) i * 2]));
        for (int x = 0; x < (int) a.getWidth(); ++x) {
            const int q = juce::jlimit(0, cols - 1, (int) ((float) x * (float) cols / a.getWidth())), rl = (int) now[(size_t) (4 + juce::jlimit(0, 31, (int) ((float) x * 32.0f / a.getWidth())))];
            const int j = rl < 0 ? -1 : rl & 2 ? 1 : rl & 1 ? 0 : rl & 4 ? 2 : -1;
            const float gn = on && j >= 0 ? (now[(size_t) j] < -80.0f ? 0.0f : std::pow(10.0f, now[(size_t) j] / 20.0f)) : 1.0f, m = a.getCentreY(), k = a.getHeight() * 0.36f / top * gn;
            const float hi = juce::jmin(a.getHeight() * 0.5f, mm[(size_t) q * 2 + 1] * k), dn = juce::jmin(a.getHeight() * 0.5f, -mm[(size_t) q * 2] * k);
            g.setColour(j >= 0 ? col(R[j]) : col(Role::mid));
            g.fillRect(a.getX() + (float) x, m - hi, 1.0f, juce::jmax(1.0f, hi + dn));
        }
    }
    text(g, on ? "EACH HIT AT ITS LEVEL" : "WHEN IS OFF: THE BREAK AS IT IS", { 6.0f, h - 20.0f, a.getWidth() + 10.0f, 16.0f }, 13.0f, Medium, on ? Role::dim : Role::ink, juce::Justification::centredLeft);
}

// ---- CHAOS ----
Chaos::Chaos(Ctx& cc, Form f) : Curve(cc, "chaos", f, f == Form::Full ? (uint32_t) (VCHAOS | P::PcBeat) : VCHAOS),
                                here([](juce::Graphics& g, juce::Rectangle<float> r) { g.setColour(col(Role::ink)); g.drawRect(r, 2.0f); })
{
    help = { "CHAOS", "This loop, step by step: bright where CHAOS changed something.", {}, {}, {} };
    watch(CH);
    addChildComponent(here);
}
juce::Rectangle<float> Chaos::cell(int i) const
{
    const auto r = area();
    const float w = (r.getWidth() - (full() ? 8.0f : 2.0f)) / 32.0f, x0 = full() ? 4.0f : 1.0f, y = full() ? 22.0f : 2.0f;
    return { x0 + (float) i * w, y, w, r.getHeight() - y - (full() ? 22.0f : 2.0f) };
}
void Chaos::told(const XModel::Moved& m)
{
    if (! full() || ! m.has(P::PcBeat | VCHAOS)) return;
    const int s = c.x.beat.chaos;
    if (s < 0 || s > 31) here.setVisible(false);
    else if (const auto q = cell(s).toNearestInt(); q != here.getBounds() || ! here.isVisible()) here.put(q);
}
void Chaos::read(std::vector<float>& d)
{
    const auto& v = c.x.page[3];
    for (int i = 0; i < 32; ++i) d.push_back((float) v.ch_heard[i]), d.push_back((float) v.ch_plain[i]), d.push_back((float) v.ch_rev[i]), d.push_back((float) v.ch_rat[i]);
    d.push_back(v.ch_on ? 1.0f : 0.0f);
    for (int i = 0; i < 32; ++i) { const int s = v.ch_heard[i]; d.push_back(s >= 0 && s < v.nsl ? (float) v.role[s] : 0.0f); }
}
void Chaos::draw(juce::Graphics& g, juce::Rectangle<float> r)
{
    const bool on = now[128] > 0.5f;
    int n = 0, rolls = 0;
    for (int i = 0; i < 32; ++i) {
        const auto q = cell(i).reduced(full() ? 1.0f : 0.5f, 0.0f);
        const int s = (int) now[(size_t) i * 4], p = (int) now[(size_t) i * 4 + 1], rev = (int) now[(size_t) i * 4 + 2], rat = (int) now[(size_t) i * 4 + 3];
        const bool changed = s != p || rev || rat > 1;
        n += changed, rolls += rat > 1;
        const auto role = roleOf((uint8_t) now[(size_t) (129 + i)]);
        const auto k = s < 0 ? faint(0.08f) : changed || ! on ? (on ? col(role) : wash(role, 0.45f)) : wash(role, 0.38f);
        g.setColour(k);
        if (rat > 1) for (int j = 0; j < rat; ++j) g.fillRect(q.getX() + (float) j * q.getWidth() / (float) rat, q.getY(), juce::jmax(1.0f, q.getWidth() / (float) rat - 1.0f), q.getHeight());   // (played again: so many in one)
        else if (rev) { juce::Path t; t.addTriangle(q.getRight(), q.getY(), q.getRight(), q.getBottom(), q.getX(), q.getBottom()); g.fillPath(t); }   // (backwards: it swells)
        else g.fillRect(q);
        if (! full() || q.getWidth() < 14.0f || s < 0) continue;
        if (rat <= 1 && ! rev) text(g, juce::String(s + 1), q.expanded(1.0f, 0.0f), 12.0f, Semi, win::over(k), juce::Justification::centred);
        if (s != p && p >= 0 && on) text(g, juce::String(p + 1), q.withY(4.0f).withHeight(16.0f).expanded(2.0f, 0.0f), 12.0f, Medium, Role::dim, juce::Justification::centred);
    }
    if (! full()) return;
    g.setColour(faint(0.3f)); for (int b = 1; b < 8; ++b) g.fillRect(std::round(cell(b * 4).getX()) - 0.5f, cell(0).getY(), 1.0f, b == 4 ? cell(0).getHeight() + 6.0f : 5.0f);
    text(g, ! on ? "CHAOS IS OFF: THE STEPS AS WRITTEN" : n == 0 ? "NOTHING CHANGED IN THIS LOOP" : juce::String(n) + " OF 32 CHANGED" + (rolls ? ", " + juce::String(rolls) + (rolls > 1 ? " ROLLS" : " ROLL") : juce::String()),
         { 6.0f, r.getHeight() - 20.0f, r.getWidth() - 12.0f, 16.0f }, 13.0f, Medium, on ? Role::mid : Role::ink, juce::Justification::centredLeft);
}

// ---- SPLIT ----
Split::Split(Ctx& cc, Form f) : Curve(cc, "split", f, VSPLIT) { watch(SPT); }
Help Split::helpNow()
{
    Help h { "SPLIT", can() ? "Which 16ths come from each break. A click changes one, a sweep several." : "This break can't be split with another.", {}, { "CLICK", "THE OTHER BREAK" }, {} };
    if (under >= 0) h.name = "SPLIT, 16TH " + juce::String(under + 1), h.value = fromB(under) ? "B" : "A";
    return h;
}
juce::Rectangle<float> Split::cell(int i) const
{
    const auto r = area();
    const float x0 = full() ? 4.0f : 1.0f, y = full() ? 23.0f : 2.0f, w = (r.getWidth() - 2.0f * x0) / 32.0f;
    return { x0 + (float) i * w, y, w, r.getHeight() - 2.0f * y };
}
int Split::stepAt(juce::Point<float> p) const { const auto q = cell(0); const int i = (int) std::floor((p.x - q.getX()) / q.getWidth()); return p.y >= q.getY() - 4.0f && p.y <= q.getBottom() + 4.0f ? juce::jlimit(-1, 32, i) : -1; }
void Split::read(std::vector<float>& d)
{
    const auto& v = c.x.page[4];
    uint32_t m = v.sp_mask;
    if (done != 0 && (((m ^ ask) & done) == 0 || juce::Time::getMillisecondCounterHiRes() - when > 1500.0)) done = 0;
    m = (m & ~done) | (ask & done);
    for (int i = 0; i < 32; ++i) d.push_back(m >> i & 1u ? 1.0f : 0.0f);
    d.push_back(v.sp_on ? 1.0f : 0.0f), d.push_back(v.sp_ok ? 1.0f : 0.0f), d.push_back((float) (juce::String(v.sp_a) + "/" + v.sp_b).hashCode() * 1.0e-6f);
}
void Split::put(int i)
{
    if (i < 0 || i > 31 || i == last) return;
    // (a quick hand skips cells: those it crossed too)
    const int from = last < 0 ? i : last < i ? last + 1 : last - 1;
    for (int k = from; ; k += from <= i ? 1 : -1) {
        if (fromB(k) != toB) {
            c.x.proc.viewEdit(5, 2, k, 0, 0);
            ask = (ask & ~(1u << k)) | (toB ? 1u << k : 0u), done |= 1u << k, when = juce::Time::getMillisecondCounterHiRes();
            now[(size_t) k] = toB ? 1.0f : 0.0f;
        }
        if (k == i) break;
    }
    last = i;
    repaint();
    tell();
}
void Split::mouseDown(const juce::MouseEvent& e)
{
    Curve::mouseDown(e);
    last = -1;
    const int i = stepAt(e.position);
    if (e.mods.isPopupMenu() || ! full() || ! can() || i < 0 || i > 31) return;
    toB = ! fromB(i);
    put(i);
}
void Split::pull(const juce::MouseEvent& e) { if (last >= 0) put(juce::jlimit(0, 31, stepAt({ e.position.x, cell(0).getCentreY() }))); }
void Split::letGo(const juce::MouseEvent&) { last = -1; }
void Split::mouseMove(const juce::MouseEvent& e)
{
    Curve::mouseMove(e);
    const int i = full() && can() ? stepAt(e.position) : -1, u = i > 31 ? -1 : i;
    if (u != under) { under = u; repaint(); tell(); }
}
void Split::mouseExit(const juce::MouseEvent& e) { if (under >= 0) { under = -1; repaint(); } Curve::mouseExit(e); }
void Split::draw(juce::Graphics& g, juce::Rectangle<float> r)
{
    const bool on = now[32] > 0.5f, ok = can();
    const auto a = on ? col(Role::brk) : wash(Role::brk, 0.55f), b = on ? col(Role::differ) : wash(Role::differ, 0.55f);
    const float gap = full() ? 1.0f : 0.0f;
    for (int i = 0; i < 32; ++i) {
        const auto q = cell(i).reduced(gap * 0.5f, 0.0f);
        const bool B = now[(size_t) i] > 0.5f;
        const float m = std::round(q.getCentreY());
        const auto up = q.withBottom(m - gap), dn = q.withTop(m + gap);
        g.setColour(! ok ? faint(0.08f) : B ? faint(0.07f) : a);
        g.fillRect(up);
        g.setColour(! ok ? faint(0.08f) : B ? b : faint(0.07f));
        g.fillRect(dn);
        if (i == under) { g.setColour(col(Role::ink)); g.drawRect(B ? up : dn, 1.0f); }
    }
    if (! full()) return;
    g.setColour(col(Role::well)); for (int k = 1; k < 8; ++k) g.fillRect(cell(k * 4).getX() - (k == 4 ? 1.5f : 1.0f), cell(0).getY(), k == 4 ? 3.0f : 2.0f, cell(0).getHeight());
    const auto& v = c.x.page[4];
    const float h = r.getHeight(), w = r.getWidth();
    if (! ok) { text(g, "THIS BREAK CAN'T BE SPLIT", { 6.0f, 3.0f, w - 12.0f, 17.0f }, 13.0f, Bold, Role::ink, juce::Justification::centredLeft); return; }
    text(g, "A  " + juce::String(v.sp_a), { 6.0f, 3.0f, w * 0.6f, 17.0f }, 13.0f, Semi, Role::ink, juce::Justification::centredLeft);
    text(g, "B  " + juce::String(v.sp_b), { 6.0f, h - 20.0f, w * 0.6f, 17.0f }, 13.0f, Semi, Role::ink, juce::Justification::centredLeft);
    text(g, on ? juce::String(v.sp_dname) : juce::String("SPLIT IS OFF"), { w * 0.6f, 3.0f, w * 0.4f - 6.0f, 17.0f }, 13.0f, on ? Medium : Bold, on ? Role::dim : Role::ink, juce::Justification::centredRight);
}

// ---- FILL ----
Fill::Fill(Ctx& cc, Form f) : Curve(cc, "fill", f)
{
    help = { "FILL", "Where the fill lands: the bars, and what of them it takes.", {}, {}, {} };
    watch(FI);
}
void Fill::read(std::vector<float>& d)
{
    // (dsp/brk.c bc_at: AUTO each fill's own length, in 16ths; BAR END the bar before EVERY's, BAR START the first after, NEXT BEAT when it is asked)
static const std::pair<const char*, int> OWN[9] = { { "SNARE RUSH", 4 }, { "DRILL BURST", 8 }, { "REVERSE", 4 }, { "TAPE STOP", 8 }, { "SLICE LOOP", 8 }, { "7/8 BAR", 16 }, { "PITCH DIVE", 8 }, { "GATE CHOP", 8 }, { "SHUFFLE", 16 } };
    if (full()) for (int k = 0; k < 4; ++k) c.x.list(FI, k);
    const auto mv = c.x.val(FI, 0);
    int own = 8;
    for (auto& [n, l] : OWN) if (mv == n) own = l;
    const auto ev = c.x.val(FI, 1), ln = c.x.val(FI, 2), at2 = c.x.val(FI, 3);
    const int bars = ev.endsWith("BAR") || ev.endsWith("BARS") ? juce::jmin(4, ev.getIntValue()) : 1;
    const int L = mv == "SHUFFLE" || ln == "1 BAR" ? 16 : ln == "1/4 BAR" ? 4 : ln == "1/2 BAR" ? 8 : own;
    d.push_back((float) bars), d.push_back((float) (at2 == "BAR END" ? bars * 16 - L : 0)), d.push_back((float) L), d.push_back(mv == "OFF" || mv.isEmpty() ? 0.0f : 1.0f), d.push_back((float) mv.hashCode() * 1.0e-6f);
    d.push_back((float) ev.hashCode() * 1.0e-6f);
}
void Fill::draw(juce::Graphics& g, juce::Rectangle<float> r)
{
    const int bars = (int) now[0], first = (int) now[1], L = now[3] > 0.0f ? (int) now[2] : 0, n = bars * 16;
    const float x0 = full() ? 6.0f : 2.0f, y0 = full() ? 8.0f : 3.0f, h = r.getHeight() - y0 - (full() ? 24.0f : 3.0f), w = (r.getWidth() - 2.0f * x0) / (float) n;
    for (int i = 0; i < n; ++i) {
        const float x = x0 + (float) i * w, a = (i % 4 == 0 ? 1.0f : i % 2 ? 0.35f : 0.6f) * h;
        if (i >= first && i < first + L) { g.setColour(col(Role::brk)); const int k = w > 9.0f ? 3 : 2; for (int j = 0; j < k; ++j) { const float t = ((float) (i - first) + (float) j / (float) k) / (float) L, q = (0.45f + 0.55f * t) * h; g.fillRect(x + (float) j * w / (float) k, y0 + h - q, juce::jmax(1.0f, w / (float) k - 1.0f), q); } }
        else { g.setColour(faint(0.32f)); g.fillRect(x, y0 + h - a, juce::jmax(1.0f, w - (w > 4.0f ? 2.0f : 0.7f)), a); }
        if (full() && i && i % 16 == 0) { g.setColour(faint(0.5f)); g.fillRect(std::round(x) - 1.0f, y0 - 4.0f, 1.0f, h + 8.0f); }
    }
    if (! full()) return;
    const auto ev = c.x.val(FI, 1);
    const auto when = now[3] <= 0.0f ? juce::String("FILL IS OFF") : c.x.val(FI, 0) + (ev == "BY KEY" ? ", WHEN ITS KEY IS PRESSED" : ev == "OFF" ? ", NEVER: EVERY IS OFF" : ev == "RANDOM" ? ", ONE BAR IN FOUR, BY CHANCE" : ", EVERY " + (ev == "1 BAR" ? juce::String("BAR") : ev));
    text(g, when, { 6.0f, r.getHeight() - 21.0f, r.getWidth() - 12.0f, 17.0f }, 13.0f, Medium, now[3] > 0.0f ? Role::mid : Role::ink, juce::Justification::centredLeft);
}
} // namespace win
