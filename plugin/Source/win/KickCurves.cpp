// What the kick's settings do, drawn (Curves.h): its dirt's shape, its harmonics, how hard it is driven over its time, its split sub, its fall.
#include "Curves.h"

namespace win
{
namespace
{
XModel::Ad K(int a, int part = 0) { return XModel::ad(1, a, 0, part); }
juce::Colour faint(float t) { return mix(col(Role::well), col(Role::ink), t); }
float through(const float* y, int n, float x)       // a curve of n places from -1 to 1, read at x
{
    const float p = juce::jlimit(0.0f, 1.0f, (x + 1.0f) * 0.5f) * (float) (n - 1);
    const int i = juce::jmin(n - 2, (int) p);
    return y[i] + (y[i + 1] - y[i]) * (p - (float) i);
}
}

// ---- DISTO's table ----
Shaper::Shaper(Ctx& cc, Form f) : Curve(cc, "shaper", f, LoafBreakerProcessor::PcShaper)
{
    help = { "DISTO", "A round wave goes in, what comes out is drawn over it.", {}, {}, {} };
    watch(K(87)), watch(K(81)), watch(K(80));
    if (! full()) return;
    // (its nine shapes stand at each tenth step of POSITION)
    shapes = std::make_unique<Picks>(c, 9, [this](juce::Graphics& g, juce::Rectangle<float> r, int i, juce::Colour k) {
        if (now.size() < 162 + 9 * 41) return;
        const float q = juce::jmin(r.getWidth(), r.getHeight()), x0 = r.getCentreX() - q * 0.5f, y0 = r.getCentreY();
        curve::path(g, now.data() + 162 + i * 41, 41, [&](int j, float v) { return juce::Point<float>(x0 + (float) j / 40.0f * q, y0 - v * q * 0.48f); }, k, 1.5f);
    }, [this](int i) { c.x.begin(K(87), 0); if (const auto* l = c.x.list(K(87), 0); l != nullptr && l->v.size() == 81) c.x.set(K(87), 0, i * 10); else c.x.put(K(87), 0, (float) i / 8.0f); c.x.end(K(87), 0); });
    shapes->help.name = "DISTO, SHAPE";
    shapes->help.sentence = "The shapes of this table. Pull the mark under them to stand between two.";
    addAndMakeVisible(*shapes);
    gain = &handle(nullptr, knob(c, K(87), 1), Role::ink, "DISTO", { "GAIN" });
    gain->help.sentence = "How far the kick goes into the shape.";
    gain->where = [this] { const auto s = square(); return juce::Point<float>(s.getX() + s.getWidth() * 0.62f, s.getCentreY() - (now.size() > 81 ? through(now.data(), 81, 0.24f) : 0.0f) * s.getHeight() * 0.48f); };
    between = &handle(knob(c, K(87), 0), nullptr, Role::ink, "DISTO", { "POSITION" }, Handle::Diamond);
    between->help.sentence = "Between two shapes: a share of each.";
    between->toX = [this](juce::Point<float> p) { const float a = shapes->cell(0).getCentreX(), z = shapes->cell(8).getCentreX(); return juce::jlimit(0.0f, 1.0f, (p.x - (float) shapes->getX() - a) / juce::jmax(1.0f, z - a)); };
    between->where = [this] { const float a = shapes->cell(0).getCentreX(), z = shapes->cell(8).getCentreX(); return juce::Point<float>((float) shapes->getX() + a + (z - a) * at(K(87), 0), (float) shapes->getBottom() + 7.0f); };
}
juce::Rectangle<float> Shaper::square() const
{
    const float h = (float) getHeight() - (full() ? 60.0f : 0.0f), s = juce::jmin(h - (full() ? 8.0f : 6.0f), (float) getWidth() * (full() ? 0.42f : 1.0f) - 6.0f);
    return juce::Rectangle<float>(s, s).withPosition(full() ? 6.0f : ((float) getWidth() - s) * 0.5f, (h - s) * 0.5f);
}
void Shaper::resized()
{
    if (shapes != nullptr) shapes->setBounds(6, getHeight() - 56, getWidth() - 12, 38);
    Curve::resized();
}
void Shaper::place()
{
    if (shapes != nullptr) {
        const int p = juce::roundToInt(at(K(87), 0) * 80.0f);
        shapes->show(p % 10 == 0 ? p / 10 : -1);
        if (const auto* l = c.x.list(K(87), 0); l != nullptr && l->v.size() == 81) {   // (each TABLE has nine of its own)
            juce::StringArray nm;
            for (int i = 0; i < 9; ++i) nm.add(l->v[i * 10]);
            shapes->names.swapWith(nm);
        }
        shapes->repaint();
    }
    Curve::place();
}
void Shaper::read(std::vector<float>& d)
{
    const auto& s = c.x.shaper;
    d.assign(std::begin(s.y), std::end(s.y));
    d.insert(d.end(), std::begin(s.hit), std::end(s.hit));
    d.insert(d.end(), &s.each[0][0], &s.each[0][0] + 9 * 41);
    d.push_back(at(K(87), 0)), d.push_back((float) s.on);
    if (full()) c.x.list(K(87), 0);
}
void Shaper::draw(juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto s = square();
    const bool on = now.back() > 0.0f, scan = ! std::equal(now.begin(), now.begin() + 81, now.begin() + 81);
    g.setColour(faint(0.2f));
    g.drawLine(s.getX(), s.getBottom(), s.getRight(), s.getY(), 1.0f);
    if (full()) { g.setColour(faint(0.1f)); g.fillRect(std::round(s.getCentreX()), s.getY(), 1.0f, s.getHeight()); g.fillRect(s.getX(), std::round(s.getCentreY()), s.getWidth(), 1.0f); }
    auto in = [&](int i, float v) { return juce::Point<float>(s.getX() + (float) i / 80.0f * s.getWidth(), s.getCentreY() - v * s.getHeight() * 0.48f); };
    if (scan) curve::path(g, now.data() + 81, 81, in, col(Role::dim), 1.25f);
    curve::path(g, now.data(), 81, in, col(on ? Role::ink : Role::mid), full() ? 2.25f : 2.0f);
    if (! full()) return;
    const auto w = juce::Rectangle<float>(s.getRight() + 12.0f, s.getY(), r.getWidth() - s.getRight() - 20.0f, s.getHeight());
    if (w.getWidth() < 40.0f) return;
    g.setColour(faint(0.1f)); g.fillRect(w.getX(), std::round(w.getCentreY()), w.getWidth(), 1.0f);
    float a[161], b[161];
    for (int i = 0; i <= 160; ++i) a[i] = 0.9f * std::sin((float) i / 160.0f * juce::MathConstants<float>::twoPi), b[i] = through(now.data(), 81, a[i]);
    auto wv = [&](int i, float v) { return juce::Point<float>(w.getX() + (float) i / 160.0f * w.getWidth(), w.getCentreY() - v * w.getHeight() * 0.42f); };
    curve::path(g, a, 161, wv, col(Role::dim), 1.25f);
    curve::path(g, b, 161, wv, on ? col(Role::dirt) : col(Role::mid), 2.25f);
    if (! on) text(g, "DISTO IS OFF", w.withHeight(18.0f), 13.0f, Bold, Role::ink, juce::Justification::centredRight);
}

// ---- HARM ----
namespace
{
const char* const NTH[4] = { "2ND", "3RD", "4TH", "5TH" };
// one bar, pulled anywhere in its column, both ways from its middle
struct HarmBar : Control
{
    HarmBar(Ctx& cc, ValueRef r, int n) : Control(cc, std::move(r), Role::dirt), i(n) { setName("harm bar"); }
    int i;
    float mid() const { return ((float) getHeight() - 32.0f) * 0.5f + 2.0f; }
    float reach(int) const override { return juce::jmax(30.0f, (float) getHeight() - 34.0f); }
    bool hides() const override { return false; }
    juce::Rectangle<int> written() const override { return getLocalBounds().removeFromBottom(16); }
    void paint(juce::Graphics& g) override
    {
        painted(*this);
        const float w = (float) getWidth(), h = (float) getHeight(), m = mid(), len = (now.at < 0.0f ? 0.0f : now.at * 2.0f - 1.0f) * (m - 3.0f);
        box(g, { 2.0f, 2.0f, w - 4.0f, h - 34.0f }, isOver() || isHeld() ? Role::held : Role::field);
        g.setColour(faint(0.25f)); g.fillRect(2.0f, std::round(m), w - 4.0f, 1.0f);
        g.setColour(col(Role::dirt)); g.fillRect(3.0f, juce::jmin(m, m - len), w - 6.0f, std::abs(len));
        g.setColour(col(Role::ink)); g.fillRect(3.0f, std::round(m - len) - 1.0f, w - 6.0f, 2.0f);
        text(g, NTH[i], { 0.0f, h - 32.0f, w, 16.0f }, 13.0f, Semi, Role::mid, juce::Justification::centred);
        text(g, shortValue(now.text, w, 14.0f), { 0.0f, h - 17.0f, w, 16.0f }, 14.0f, Bold, off() ? Role::dim : Role::value, juce::Justification::centred);
        if (ringed()) ring(g, getLocalBounds().toFloat().reduced(1.0f));
    }
};
}
Harm::Harm(Ctx& cc, Form f) : Curve(cc, "harm", f)
{
    help = { "HARM", "What it adds over the body, before the drive.", {}, {}, {} };
    watch(K(83));
    if (full()) for (int i = 0; i < 4; ++i) {
        bars[i] = &board->add<HarmBar>(knob(c, K(83), i), i);
        bars[i]->part = "HARM", bars[i]->names = { NTH[i] };
        bars[i]->side = Control::Two;
        bars[i]->help.sentence = i % 2 ? "It makes the wave squarer, or pointed the other way." : "It leans the wave to one side: warmer.";
    }
}
float Harm::wide() const { return ! full() ? (float) getWidth() : getWidth() >= 300 ? (float) getWidth() * 0.5f : (float) getWidth(); }
void Harm::resized()
{
    if (full()) { const float w = (wide() - 8.0f) / 4.0f; for (int i = 0; i < 4; ++i) if (bars[i] != nullptr) bars[i]->setBounds(juce::Rectangle<float>(4.0f + (float) i * w, 4.0f, w - 4.0f, (float) getHeight() - 6.0f).toNearestInt()); }
    Curve::resized();
}
void Harm::read(std::vector<float>& d)
{
    for (int i = 0; i < 4; ++i) d.push_back((float) num(K(83), i) * 0.01f);
    // (dsp/kick.c, the Chebyshev polynomials of a wave at its full height: each harmonic alone; their offset taken off)
    double off = 0.0;
    std::array<double, 128> h {};
    for (int i = 0; i < 128; ++i) {
        const double u = std::sin(i / 128.0 * juce::MathConstants<double>::twoPi), u2 = u * u;
        h[(size_t) i] = d[0] * (2.0 * u2 - 1.0) + d[2] * (8.0 * u2 * (u2 - 1.0) + 1.0) + u * (d[1] * (4.0 * u2 - 3.0) + d[3] * (u2 * (16.0 * u2 - 20.0) + 5.0));
        off += h[(size_t) i] / 128.0;
        h[(size_t) i] += u;
    }
    for (double v : h) d.push_back((float) (v - off));
}
void Harm::draw(juce::Graphics& g, juce::Rectangle<float> r)
{
    if (! full()) {
        const float w = r.getWidth() / 4.0f, m = r.getCentreY();
        g.setColour(faint(0.2f)); g.fillRect(0.0f, std::round(m), r.getWidth(), 1.0f);
        g.setColour(col(Role::ink));
        for (int i = 0; i < 4; ++i) { const float h = now[(size_t) i] * (m - 3.0f); g.fillRect((float) i * w + 3.0f, juce::jmin(m, m - h) - (std::abs(h) < 1.0f ? 0.5f : 0.0f), w - 6.0f, juce::jmax(1.5f, std::abs(h))); }
        return;
    }
    if (wide() >= r.getWidth()) return;
    const auto w = r.withTrimmedLeft(wide() + 8.0f).reduced(6.0f, 8.0f);
    float most = 1.0f;
    for (int i = 0; i < 128; ++i) most = juce::jmax(most, std::abs(now[(size_t) i + 4]));
    g.setColour(faint(0.1f)); g.fillRect(w.getX(), std::round(w.getCentreY()), w.getWidth(), 1.0f);
    float a[129], b[129];
    for (int i = 0; i <= 128; ++i) a[i] = std::sin((float) i / 128.0f * juce::MathConstants<float>::twoPi), b[i] = now[(size_t) (i % 128) + 4];
    auto at2 = [&](int i, float v) { return juce::Point<float>(w.getX() + (float) i / 128.0f * w.getWidth(), w.getCentreY() - v / most * w.getHeight() * 0.48f); };
    curve::path(g, a, 129, at2, col(Role::dim), 1.25f);
    curve::path(g, b, 129, at2, col(Role::dirt), 2.25f);
}

// ---- ENV ----
Env::Env(Ctx& cc, Form f) : Curve(cc, "env", f)
{
    help = { "ENV", "How hard the kick is driven, from its hit to its tail.", {}, {}, {} };
    watch(K(88));
    if (! full()) return;
    grip = &handle(knob(c, K(88), 2), knob(c, K(88), 1), Role::dirt, "ENV", { "DEPTH, TIME" });
    grip->help.sentence = "Up and down how much more, or less, it is driven; sideways how long it takes.";
    // (it stands a quarter of the way: right on the line)
    auto tail = [this] { return c.x.val(K(88), 0) == "TAIL"; };
    grip->toX = [this](juce::Point<float> p) { return gaugeAt(c.x, K(88), 2, juce::jmax(0.0, (double) (p.x - 6.0f) / (getWidth() - 12.0) * ms) * 4.0); };
    grip->toY = [this, tail](juce::Point<float> p) {
        const double want = std::pow(2.0, (getHeight() * 0.5 - p.y) / (getHeight() * 0.5 - 4.0) * 2.6);
        double best = 1.0e9;
        float g = 0.0f;
        for (int i = 0; i <= 100; ++i) if (const double d = std::abs(std::log2(gainAt(tail(), i, 0.25) / want)); d < best) best = d, g = (float) i * 0.01f;
        return g;
    };
    grip->where = [this, tail] {
        const double g = gainAt(tail(), num(K(88), 1, 50.0), 0.25);
        return juce::Point<float>(6.0f + (float) (num(K(88), 2, 100.0) * 0.25 / ms) * ((float) getWidth() - 12.0f), (float) (getHeight() * 0.5 - std::log2(g) / 2.6 * (getHeight() * 0.5 - 4.0)));
    };
}
// (dsp/kick.c kc_make: from 1 + 4 x DEPTH times the drive to as many times less, or the other way; TIME: 40 dB of the way)
double Env::gainAt(bool tail, double depth, double share)
{
    const double hi = 1.0 + 0.04 * depth, a = tail ? 1.0 / hi : hi, z = 1.0 / a;
    return z + (a - z) * std::pow(10.0, -2.0 * share);
}
void Env::read(std::vector<float>& d)
{
    const auto mode = c.x.val(K(88), 0);
    const bool tail = mode == "TAIL";
    const double depth = num(K(88), 1, 50.0), T = num(K(88), 2, 100.0);
    if (grip == nullptr || ! grip->pulling()) ms = T <= 160.0 ? 200.0 : T <= 420.0 ? 500.0 : 1000.0;
    for (int i = 0; i <= 96; ++i) d.push_back(mode == "OFF" || mode.isEmpty() ? 1.0f : (float) gainAt(tail, depth, i / 96.0 * ms / T));
    d.push_back((float) gainAt(tail, depth, 0.0)), d.push_back((float) gainAt(tail, depth, 100.0)), d.push_back((float) T), d.push_back(mode == "OFF" ? 0.0f : 1.0f);
    const auto to = c.x.val(K(88), 3);
    d.push_back(to == "DRIVE" ? 1.0f : to == "DISTO" ? 2.0f : 0.0f);
}
void Env::draw(juce::Graphics& g, juce::Rectangle<float> r)
{
    const float h = r.getHeight(), x0 = full() ? 6.0f : 3.0f, w = r.getWidth() - 2.0f * x0, m = h * 0.5f;
    auto y = [&](double v) { return (float) (m - std::log2(v) / 2.6 * (m - 4.0f)); };
    const bool on = now[100] > 0.0f;
    if (full()) {
        for (double t = ms / 4.0; t < ms; t += ms / 4.0) { g.setColour(faint(0.07f)); g.fillRect(std::round(x0 + (float) (t / ms) * w), 0.0f, 1.0f, h); }
        for (double v : { 0.25, 0.5, 2.0, 4.0 }) { g.setColour(faint(0.07f)); g.fillRect(0.0f, std::round(y(v)), r.getWidth(), 1.0f); }
    }
    g.setColour(faint(0.2f)); g.fillRect(0.0f, std::round(m), r.getWidth(), 1.0f);
    juce::Path p;
    p.startNewSubPath(x0, m);
    for (int i = 0; i <= 96; ++i) p.lineTo(x0 + (float) i / 96.0f * w, y(now[(size_t) i]));
    p.lineTo(x0 + w, m);
    p.closeSubPath();
    if (on) { g.setColour(wash(Role::dirt, 0.3f)); g.fillPath(p); }
    curve::path(g, now.data(), 97, [&](int i, float v) { return juce::Point<float>(x0 + (float) i / 96.0f * w, y(v)); }, col(on ? full() ? Role::dirt : Role::ink : Role::mid), 2.0f);
    if (! full() || h < 80.0f) return;
    // (beyond its two ends: the line never goes there)
    text(g, "DRIVEN X4", { 6.0f, juce::jmax(0.0f, y(4.0) - 16.0f), r.getWidth() - 12.0f, 16.0f }, 13.0f, Medium, Role::dim, juce::Justification::centredRight);
    text(g, "X1/4", { 6.0f, juce::jmin(h - 17.0f, y(0.25) + 1.0f), r.getWidth() - 12.0f, 16.0f }, 13.0f, Medium, Role::dim, juce::Justification::centredRight);
    text(g, juce::String(juce::roundToInt(ms * 0.5)) + " MS", { r.getWidth() * 0.5f - 30.0f, h - 17.0f, 60.0f, 16.0f }, 13.0f, Medium, Role::dim, juce::Justification::centred);
    if (! on) text(g, "ENV IS OFF", { x0 + 4.0f, 3.0f, 120.0f, 18.0f }, 13.0f, Bold, Role::ink);
}

// ---- XSUB ----
SubSplit::SubSplit(Ctx& cc, Form f) : Curve(cc, "sub split", f)
{
    help = { "XSUB", "Under this frequency the sub goes round the dirt and stays clean.", {}, {}, {} };
    watch(K(85));
    if (! full()) return;
    grip = &handle(knob(c, K(85), 0), knob(c, K(85), 1), Role::sub, "XSUB", { "X FREQ, LEVEL" });
    grip->help.sentence = "Sideways where the sub is cut from the rest, up and down its level. At the left end it is off.";
    grip->toX = [this](juce::Point<float> p) { const double f0 = 20.0 * std::pow(50.0, (double) p.x / juce::jmax(1, getWidth())); return f0 < 37.0 ? 0.0f : gaugeAt(c.x, K(85), 0, f0); };
    grip->toY = [this](juce::Point<float> p) { return gaugeAt(c.x, K(85), 1, 100.0 * std::pow(10.0, (0.32 - (double) p.y / juce::jmax(1, getHeight())) * 60.0 / 20.0)); };
    grip->where = [this] { return juce::Point<float>(xOf(num(K(85), 0, 34.0)), juce::jlimit(8.0f, (float) getHeight() - 8.0f, yOf(20.0 * std::log10(juce::jmax(0.01, num(K(85), 1, 100.0) * 0.01))))); };
}
void SubSplit::read(std::vector<float>& d)
{
    // (dsp/kick.c: two Butterworths each side, the two sides summing flat; -6 dB where they cross)
    const auto x = XModel::read(c.x.val(K(85), 0));
    const double lev = 20.0 * std::log10(juce::jmax(0.001, num(K(85), 1, 100.0) * 0.01)), pi = juce::MathConstants<double>::pi;
    std::vector<float> hi;
    for (int i = 0; i < N; ++i) {
        const double w = x.ok ? std::tan(pi * hz(i) / 44100.0) / std::tan(pi * x.v / 44100.0) : 1.0e3, w4 = w * w * w * w;
        d.push_back((float) juce::jmax(-90.0, lev - 20.0 * std::log10(1.0 + w4)));
        hi.push_back((float) juce::jmax(-90.0, 20.0 * std::log10(w4 / (1.0 + w4))));
    }
    d.insert(d.end(), hi.begin(), hi.end());
    d.push_back(x.ok ? (float) x.v : 0.0f), d.push_back((float) lev), d.push_back((float) num(K(85), 2));
}
void SubSplit::draw(juce::Graphics& g, juce::Rectangle<float> r)
{
    const float h = r.getHeight(), w = r.getWidth();
    const bool on = now[2 * N] > 0.0f;
    if (full()) { g.setColour(faint(0.07f)); for (double f : { 50.0, 100.0, 200.0, 500.0 }) g.fillRect(std::round(xOf(f)), 0.0f, 1.0f, h); }
    auto side = [&](const float* v, Role k) {
        juce::Path p;
        p.startNewSubPath(0.0f, h);
        for (int i = 0; i < N; ++i) p.lineTo((float) i / (N - 1) * w, juce::jmin(h + 2.0f, yOf(v[i])));
        p.lineTo(w, h);
        p.closeSubPath();
        g.setColour(wash(k, 0.35f)); g.fillPath(p);
        curve::path(g, v, N, [&](int i, float q) { return juce::Point<float>((float) i / (N - 1) * w, juce::jmin(h + 4.0f, yOf(q))); }, col(k), full() ? 2.25f : 1.75f);
    };
    side(now.data() + N, Role::dirt);
    if (on) side(now.data(), Role::sub);
    if (! full()) return;
    if (h >= 90.0f) for (auto [f, t] : { std::pair { 50.0, "50 HZ" }, { 100.0, "100" }, { 200.0, "200" }, { 500.0, "500" } }) text(g, t, { xOf(f) - 24.0f, h - 17.0f, 48.0f, 16.0f }, 13.0f, Medium, Role::mid, juce::Justification::centred);
    if (! on) { text(g, "XSUB IS OFF: ALL OF IT INTO THE DIRT", { 8.0f, 4.0f, w - 16.0f, 18.0f }, 13.0f, Bold, Role::ink); return; }
    const float x = xOf(now[2 * N]);
    const auto low = now[2 * N + 2] > 0.0f ? "THE SUB, DRIVEN " + c.x.val(K(85), 2) : juce::String("THE SUB, CLEAN");
    const float ty = yOf(0.0) + 5.0f;    // (high: over the slope)
    if (x > 110.0f) text(g, low, { 8.0f, ty, x - 20.0f, 18.0f }, 14.0f, Bold, Role::ink);
    else text(g, low, { 8.0f, 4.0f, 160.0f, 18.0f }, 14.0f, Bold, Role::ink);
    text(g, fit({ "THE REST, INTO THE DIRT", "INTO THE DIRT", "" }, w - x - 30.0f, 14.0f, Bold), { x + 20.0f, ty, w - x - 28.0f, 18.0f }, 14.0f, Bold, Role::ink, juce::Justification::centredRight);
}

// ---- PITCH ----
namespace { const char* const FALL[3] = { "EXP", "LINEAR", "SNAP" }; }
double Pitch::semis(int q, double drop, double T, double t)   // (dsp/kick.c: DROP 0 falls from three times the note, TIME to a hundredth of it; LINEAR and SNAP are on it at half TIME)
{
    const double u = juce::jlimit(0.0, 1.0, t / (T * 0.5)), f = q == 1 ? 1.0 - u : q == 2 ? 1.0 - u * u * u : std::exp(-4.605 * t / T);
    return 12.0 * std::log2(1.0 + 2.0 * std::pow(2.0, drop * 0.04) * f);
}
Pitch::Pitch(Ctx& cc, Form f) : Curve(cc, "pitch", f)
{
    help = { "PITCH", "How high the kick begins, and how it falls to its note.", {}, {}, {} };
    watch(K(72)), watch(K(106));
    if (! full()) return;
    high = &handle(nullptr, knob(c, K(72), 0), Role::pitch, "PITCH", { "DROP" });
    high->help.sentence = "How high it begins over its note.";
    high->where = [this] { return juce::Point<float>(xOf(0.0) + 4.0f, yOf(now.empty() ? 19.0 : now[0])); };
    high->toY = [this](juce::Point<float> p) { const double s = juce::jmax(0.0, (floor() - p.y) / (floor() - 8.0) * 40.0), r = (std::pow(2.0, s / 12.0) - 1.0) * 0.5; return gaugeAt(c.x, K(72), 0, r <= 0.0 ? -50.0 : juce::jlimit(-50.0, 50.0, std::log2(r) / 0.04)); };
    high->onPull = [this](juce::Point<float>) { high->words = "DROP " + c.x.val(K(72), 0); again(); };
    time = &handle(knob(c, K(72), 1), nullptr, Role::pitch, "PITCH", { "TIME" });
    time->help.sentence = "How long the fall takes.";
    time->toX = [this](juce::Point<float> p) { return gaugeAt(c.x, K(72), 1, (p.x - 6.0) / juce::jmax(1.0, getWidth() - 12.0) * ms * 2.0); };
    time->where = [this] { const double T = num(K(72), 1, 120.0); return juce::Point<float>(xOf(T * 0.5), yOf(semis(now.empty() ? 0 : (int) now.back(), num(K(72), 0), T, T * 0.5))); };
    time->onPull = [this](juce::Point<float>) { time->words = "TIME " + c.x.val(K(72), 1); again(); };
    curves = std::make_unique<Picks>(c, 3, [](juce::Graphics& g, juce::Rectangle<float> r, int i, juce::Colour k) {
        float v[25];
        for (int j = 0; j < 25; ++j) v[j] = (float) (semis(i, 0.0, 1.6, j / 24.0) / 19.02);
        curve::path(g, v, 25, [&](int j, float q) { return juce::Point<float>(r.getX() + (float) j / 24.0f * r.getWidth(), r.getBottom() - q * r.getHeight()); }, k, 1.5f);
    }, [this](int i) { c.x.begin(K(106), 1); c.x.setText(K(106), 1, FALL[i]); c.x.end(K(106), 1); });
    curves->names = { "EXP", "LINEAR", "SNAP" };
    curves->help = { "PITCH, CURVE", "How it falls.", {}, { "CLICK", "TAKE IT" }, {} };
    curves->says = [](int i) { return juce::String(i == 0 ? "Fast at first, then slower and slower." : i == 1 ? "Straight down to the note." : "It stays up, then drops at once."); };
    addAndMakeVisible(*curves);
}
void Pitch::resized()
{
    if (curves != nullptr) { const int w = juce::jmin(150, getWidth() - 60), h = getHeight() >= 110 ? 38 : 24; curves->setBounds(getWidth() - w - 5, 5, w, h); }
    Curve::resized();
}
void Pitch::read(std::vector<float>& d)
{
    const auto w = c.x.val(K(106), 1);
    const int q = w == "LINEAR" ? 1 : w == "SNAP" ? 2 : 0;
    const double T = num(K(72), 1, 120.0), dr = num(K(72), 0);
    if (time == nullptr || ! time->pulling()) ms = T <= 60.0 ? 60.0 : T <= 150.0 ? 150.0 : T <= 260.0 ? 260.0 : juce::jmax(400.0, T * 0.6);
    for (int i = 0; i <= 96; ++i) d.push_back((float) semis(q, dr, T, i / 96.0 * ms));
    d.push_back((float) T), d.push_back((float) q);
    if (curves != nullptr) curves->show(q);
}
void Pitch::draw(juce::Graphics& g, juce::Rectangle<float> r)
{
    const float h = r.getHeight();
    if (full()) {
        g.setColour(faint(0.07f));
        for (int s : { 12, 24, 36 }) g.fillRect(0.0f, std::round(yOf(s)), r.getWidth(), 1.0f);
        for (int i = 1; i < 4; ++i) g.fillRect(std::round(xOf(ms * i / 4.0)), 0.0f, 1.0f, h);
    }
    g.setColour(faint(0.2f)); g.fillRect(0.0f, std::round(yOf(0.0)), r.getWidth(), 1.0f);
    auto p = [&](int i, float v) { return juce::Point<float>(xOf(i / 96.0 * ms), yOf(v)); };
    curve::path(g, now.data(), 97, p, col(full() ? Role::pitch : Role::ink), 2.0f);
    if (! full() || h < 80.0f) return;
    // (at the right, where the line is low; not under the curves to pick)
    for (int s : { 12, 24, 36 }) if (const float y = yOf(s) - 17.0f; y > (curves != nullptr ? (float) curves->getBottom() - 1.0f : 0.0f)) text(g, "+" + juce::String(s), { r.getWidth() - 40.0f, y, 34.0f, 16.0f }, 13.0f, Medium, Role::dim, juce::Justification::centredRight);
    for (int i : { 1, 2, 3 }) text(g, juce::String(juce::roundToInt(ms * i / 4.0)) + (i == 2 ? " MS" : ""), { xOf(ms * i / 4.0) - 30.0f, h - 17.0f, 60.0f, 16.0f }, 13.0f, Medium, Role::dim, juce::Justification::centred);
}
} // namespace win
