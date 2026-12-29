// The effects, drawn (Curves.h). The engine's own steps (firmware/app/dsp/brk_fx.c) on the values XModel says; Test/WinCurves.cpp puts a sound through that file itself and
// holds each picture against what comes out.
#include "Curves.h"
#include <complex>

namespace win
{
namespace fx
{
constexpr double SR = 44100.0;
const double DELAYS[8] = { 1.0, 2.0, 3.0, 4.0, 6.0, 8.0, 4.0 / 3.0, 8.0 / 3.0 }, TREMS[6] = { 8.0, 4.0, 2.0, 1.0, 0.5, 4.0 / 3.0 }, SWEEPS[6] = { 0.0, 64.0, 32.0, 16.0, 8.0, 4.0 };
const float RATIOS[15] = { 1.0f, 1.2f, 1.5f, 2.0f, 2.5f, 3.0f, 4.0f, 5.0f, 6.0f, 8.0f, 10.0f, 12.0f, 16.0f, 20.0f, 1000.0f };
static float soft(float x) { return x / (1.0f + std::abs(x)); }
static float two(float x) { return std::exp2(x); }
static int one(float v, int n) { return juce::jlimit(0, n - 1, (int) (juce::jlimit(0.0f, 1.0f, v) * (float) (n - 1) + 0.5f)); }
static float turn(float ph) { return std::sin(ph * juce::MathConstants<float>::twoPi); }
static float wave(int shape, float ph)           // 0 SINE, 1 TRI, 2 SQUARE, 3 SAW
{
    ph -= std::floor(ph);
    return shape == 0 ? turn(ph) : shape == 1 ? (ph < 0.5f ? 4.0f * ph - 1.0f : 3.0f - 4.0f * ph) : shape == 2 ? (ph < 0.5f ? 1.0f : -1.0f) : 1.0f - 2.0f * ph;
}
double step16(double bpm) { return 15000.0 / juce::jlimit(20.0, 400.0, bpm > 0.0 ? bpm : 170.0); }
Kind kindOf(const juce::String& n)
{
    static const std::pair<const char*, Kind> T[] = { { "EMPTY", Empty }, { "DRIVE", Drive }, { "CRUNCH", Crunch }, { "EQ", Equal }, { "COMP", Comp }, { "FILTER", Filter }, { "PUNCH", Punch }, { "FLANGER", Flanger },
                                                      { "RING MOD", Ring }, { "TREMOLO", Tremolo }, { "REVERB", Reverb }, { "DELAY", Delay }, { "TAPE", Tape }, { "CLIP", Clip } };
    for (auto& [w, k] : T) if (n == w || (k != Empty && k != Equal && n.startsWith(w))) return k;
    return Unknown;
}
float driven(const Set& s, float in)
{
    const float g = 1.0f + 29.0f * s.p[0] * s.p[0], a = (0.25f + 0.75f * s.p[2]) * (1.0f + 0.3f * s.p[0]), bias = 0.6f * s.x[1];
    auto f = [&](float u) {
        switch (one(s.x[0], 4)) {
            case 1: return u >= 0.0f ? soft(u) : soft(1.8f * u) * 0.5556f;
            case 2: return juce::jlimit(-0.8f, 0.8f, u);
            case 3: return 0.8f * turn(0.25f * u);
            default: return soft(u);
        }
    };
    return in + ((f(in * g + bias) - f(bias)) * a - in) * s.p[3];
}
float clipped(const Set& s, float in)
{
    const float a = two(-s.p[2] * 12.0f * 0.1661f), g = two(s.p[0] * 24.0f * 0.1661f) / a, bias = 0.5f * s.x[0], out = two((s.x[1] - 1.0f) * 12.0f * 0.1661f);
    auto f = [&](float u) { u = juce::jlimit(-1.5f, 1.5f, u); const float q = u - 0.14814815f * u * u * u; return q + (juce::jlimit(-1.0f, 1.0f, u) - q) * s.p[1]; };
    return in + ((f(in * g + bias) - f(bias)) * a * out - in) * s.p[3];
}
float taped(const Set& s, float in)
{
    const float g = 0.3f * two(s.p[0] * 24.0f * 0.1661f), a = 0.9f / (soft(g * 0.9f + 0.12f) - soft(0.12f));
    return in + ((soft(in * g + 0.12f) - soft(0.12f)) * a - in) * s.p[3];
}
void crunched(const Set& s, const float* in, float* out, int n)
{
    const float a = two(15.0f - 14.0f * s.p[0]), b = two(-s.p[1] * 5.46f), g = 1.0f + 8.0f * s.p[2];
    const float t = s.x[0] > 0.99f ? 1.0f : juce::jlimit(0.02f, 1.0f, (float) std::tan(juce::MathConstants<double>::pi * 1000.0 * std::exp2(s.x[0] * 4.32) / SR) * 2.0f);
    float ph = 1.0f, held = 0.0f, lp = 0.0f;
    for (int i = 0; i < n; ++i) {
        ph += b;
        if (ph >= 1.0f) ph -= std::floor(ph), held = (float) (int) (soft(in[i] * g) * a) / a;
        lp += (held - lp) * t;
        out[i] = in[i] + (lp - in[i]) * s.p[3];
    }
}
void punched(const Set& s, const float* in, float* out, int n, int every)
{
    static const float R[8] = { 1.5f, 2.0f, 3.0f, 4.0f, 6.0f, 8.0f, 12.0f, 20.0f };
    const float th = two(-s.p[0] * 5.0f), at = 1.0f / (1.0f + (0.1f + 29.9f * s.p[1] * s.p[1]) * 44.1f), re = 1.0f / (1.0f + (20.0f + 480.0f * s.p[2]) * 44.1f), q = 1.0f / R[one(s.x[0], 8)];
    const float up = two(s.x[1] * 12.0f * 0.1661f) / (th + (1.0f - th) * q);
    float env = 0.0f, gr = 1.0f;
    for (int i = 0; i < n; ++i) {
        const float x = in[i];
        for (int k = 0; k < every; ++k) {
            env += (std::abs(x) - env) * (std::abs(x) > env ? at : re);
            gr += ((env > th ? (th + (env - th) * q) / env : 1.0f) - gr) * 0.02f;
        }
        out[i] = x + (x * gr * up - x) * s.p[3];
    }
}
double filterDb(const Set& s, double f, bool right)
{
    using C = std::complex<double>;
    const double pi = juce::MathConstants<double>::pi, hz = juce::jlimit(20.0, 18000.0, 30.0 * std::exp2(s.p[0] * 9.06) * (right && s.x[2] > 0.005f ? std::exp2(2.0 * s.x[2]) : 1.0));
    const double k = 2.0 - 2.0 * juce::jlimit(0.0, 0.95, (double) s.p[1] * 0.95);
    const C w(0.0, std::tan(pi * juce::jmin(f, 22000.0) / SR) / std::tan(pi * hz / SR));
    const C d = 1.0 + k * w + w * w;
    C h = s.p[2] < 0.33f ? 1.0 / d : s.p[2] < 0.67f ? k * w / d : w * w / d;
    if (s.x[1] >= 0.5f) h *= h;
    return 20.0 * std::log10(juce::jmax(1.0e-5, std::abs(1.0 + (h - 1.0) * (double) s.p[3])));
}
double flangerDelay(const Set& s, double t, bool right)
{
    double q0 = 9.0 + 111.0 * s.x[0], b = (0.2 + 4.8 * s.p[1]) * 44.1;
    if (q0 + b > 250.0) b = 250.0 - q0;
    return (q0 + b * (0.5 + 0.5 * std::sin((t + (right ? 0.5 * s.x[1] : 0.0)) * juce::MathConstants<double>::twoPi))) / 44.1;
}
double flangerDb(const Set& s, double f, double t, bool right)
{
    using C = std::complex<double>;
    const C z = std::polar(1.0, -juce::MathConstants<double>::twoPi * f * flangerDelay(s, t, right) * 0.001);
    const C h = 0.5 * (1.0 + z / (1.0 - (2.0 * s.p[2] - 1.0) * 0.9 * z));
    return 20.0 * std::log10(juce::jmax(1.0e-4, std::abs(1.0 + (h - 1.0) * (double) s.p[3])));
}
void trembled(const Set& s, float* l, float* r, int n, double ms)
{
    const int sh = one(s.x[0], 4), many = juce::jmax(1, (int) (ms * 44.1 / juce::jmax(1, n - 1)));
    const float a = (float) (1.0 / (TREMS[one(s.p[0], 6)] * step16(s.bpm) * 44.1)), q = 1.0f / (1.0f + s.x[1] * s.x[1] * 400.0f);
    static const float START[4] = { 0.75f, 0.0f, 0.5f, 0.75f };   // (from its open side, as a kick's begins)
    float ph = START[sh], gl = 1.0f, gr = 1.0f;
    for (int i = 0; i < n; ++i) {
        l[i] = 1.0f + (gl - 1.0f) * s.p[3], r[i] = 1.0f + (gr - 1.0f) * s.p[3];
        for (int k = 0; k < many; ++k) {
            const float m = 0.5f + 0.5f * wave(sh, ph);
            gl += (1.0f - s.p[1] * m - gl) * q;
            gr += (1.0f - s.p[1] * (s.p[2] * (1.0f - m) + (1.0f - s.p[2]) * m) - gr) * q;
            if ((ph += a) >= 1.0f) ph -= 1.0f;
        }
    }
}
double ringHz(const Set& s, bool right) { return 20.0 * std::exp2(s.p[0] * 6.64) * (right ? 1.0 + s.p[1] : 1.0); }
double roomDb(const Set& s, double ms, bool highs)
{
    // (the tank: four times its decay a round of 0.7254 s, twice its pole)
    const double t = ms - s.p[2] * 660.0 / 11.025, a = 0.25 + 0.72 * s.p[0], d = 0.0005 + 0.7 * s.p[1], dd = d * d;
    if (t < 0.0) return -90.0;
    double round = 4.0 * 20.0 * std::log10(a);
    if (highs) round += 2.0 * 20.0 * std::log10((1.0 - dd) / std::abs(1.0 - std::polar(dd, -juce::MathConstants<double>::twoPi * 3000.0 / 11025.0)));
    return juce::jmax(-90.0, round * t / 725.4);
}
double pressed(double in, double thr, double ratio, double amount)
{
    const double r = 1.0 + (ratio - 1.0) * amount, slope = 1.0 - 1.0 / r, th = thr * amount;
    return in - juce::jmax(0.0, in - th) * slope + 0.5 * -th * slope;
}

void icon(juce::Graphics& g, juce::Rectangle<float> r, Kind k, juce::Colour c)
{
    const float w = r.getWidth(), h = r.getHeight();
    float v[65];
    auto line = [&](const std::function<float(float)>& f) {
        for (int i = 0; i <= 64; ++i) v[i] = f((float) i / 64.0f);
        curve::path(g, v, 65, [&](int i, float q) { return juce::Point<float>(r.getX() + (float) i / 64.0f * w, r.getY() + juce::jlimit(0.0f, 1.0f, q) * h); }, c, 1.5f);
    };
    auto bars = [&](int n, float wide, const std::function<float(float)>& f, bool both) {
        g.setColour(c);
        for (int i = 0; i < n; ++i) { const float q = f((float) i / (float) n) * h; g.fillRect(r.getX() + (float) i * w / (float) n, both ? r.getCentreY() - q * 0.5f : r.getBottom() - q, wide, q); }
    };
    switch (k) {
        case Drive: line([](float t) { return 0.5f - juce::jlimit(-1.0f, 1.0f, (t * 2.0f - 1.0f) * 2.2f) * 0.42f; }); break;
        case Crunch: line([](float t) { return 0.5f - std::round(std::sin(t * 12.56f) * 2.0f) * 0.21f; }); break;
        case Equal: line([](float t) { return 0.5f - std::sin(t * 9.0f) * 0.4f * std::exp(-std::pow((t - 0.5f) * 2.2f, 2.0f)); }); break;
        case Comp: line([](float t) { return 1.0f - (t < 0.55f ? t : 0.55f + (t - 0.55f) * 0.3f); }); break;
        case Filter: line([](float t) { return t < 0.45f ? 0.45f : t < 0.62f ? 0.45f - 0.35f * std::sin((t - 0.45f) / 0.17f * 1.57f) : 0.1f + (t - 0.62f) * 3.6f; }); break;
        case Punch: line([](float t) { return t < 0.05f ? 1.0f - t * 19.0f : t < 0.35f ? 0.05f + (t - 0.05f) * 1.9f : 0.62f + (t - 0.35f) * 0.25f; }); break;
        case Flanger: line([](float t) { return 0.72f - std::abs(std::cos(std::pow(t, 0.7f) * 11.0f)) * 0.55f; }); break;
        case Ring: bars(17, 1.0f, [](float t) { return std::abs(std::sin(t * 6.28f)) * 0.9f + 0.05f; }, true); break;
        case Tremolo: bars(17, 1.0f, [](float t) { return std::abs(std::sin(t * 9.42f)) * 0.9f + 0.05f; }, true); break;
        case Reverb: bars(17, 1.0f, [](float t) { return std::exp(-t * 2.6f) * 0.95f; }, true); break;
        case Delay: bars(5, 3.0f, [](float t) { return std::pow(0.7f, t * 5.0f); }, false); break;
        case Tape: line([](float t) { return 0.5f - std::tanh((t * 2.0f - 1.0f) * 1.8f) * 0.45f; }); break;
        case Clip: line([](float t) { return 0.5f - juce::jlimit(-1.0f, 1.0f, std::sin(t * 12.56f) * 1.6f) * 0.42f; }); break;
        case Empty: line([](float) { return 0.5f; }); break;
        default: line([](float t) { return 0.5f - std::sin(t * 6.28f) * 0.3f; }); break;
    }
}
} // namespace fx

namespace
{
juce::Colour faint(float t) { return mix(col(Role::well), col(Role::ink), t); }
// a word from a list as a value that has a place: pulled by its place in it (a TIME, a RATE: the core has no gauge for them)
struct Listed : Value
{
    explicit Listed(ValueRef v) : k(std::move(v)) {}
    ValueRef k;
    int n() { auto* l = k->list(); return l != nullptr ? l->size() : 0; }
    juce::String name() override { return k->name(); }
    juce::String text() override { return k->text(); }
    float at() override { const int q = n(); return q > 1 ? (float) juce::jmax(0, k->index()) / (float) (q - 1) : 0.0f; }
    const juce::StringArray* list() override { return k->list(); }
    int index() override { return k->index(); }
    void whenListed(std::function<void()> f) override { k->whenListed(std::move(f)); }
    int state() override { return k->state(); }
    juce::String why() override { return k->why(); }
    juce::String sentence() override { return k->sentence(); }
    juce::String start() override { return k->start(); }
    void begin() override { k->begin(); }
    void end() override { k->end(); }
    void set(int i) override { k->set(i); }
    void put(float g) override { if (const int q = n(); q > 1) if (const int i = juce::jlimit(0, q - 1, juce::roundToInt(g * (float) (q - 1))); i != k->index()) k->set(i); }
    void step(int s) override { k->step(s); }
    int nearest(const juce::String& t) override { return k->nearest(t); }
    bool toStart() override { return k->toStart(); }
    bool concerns(const XModel::Moved& m) override { return k->concerns(m); }
    const XModel::Ad* address() const override { return k->address(); }
};
float backwards(const std::function<double(double)>& f, double want)   // the gauge that stands there
{
    double best = 1.0e12;
    float g = 0.0f;
    for (int i = 0; i <= 200; ++i) if (const double d = std::abs(f(i / 200.0) - want); d < best) best = d, g = (float) i / 200.0f;
    return g;
}
constexpr int N = 240;
double hzAt(int i) { return 20.0 * std::pow(1000.0, (double) i / (N - 1)); }
float side(juce::Rectangle<float> r) { return juce::jmin(r.getHeight() - 12.0f, r.getWidth() * 0.45f); }   // the square of a curve in and out, at the left
constexpr double OUT = 0.4;             // (how high 1 stands in it: TAPE goes to 1.2)
}

Fx::Fx(Ctx& cc, XModel::Ad s, Form f) : Curve(cc, "fx", f, LoafBreakerProcessor::PcModel), slot(XModel::ad(s.kind & 0x7f, s.a, s.b, 0))
{
    for (int p = 0; p < 5; ++p) watch(page(p));
    watch(XModel::ad(slot.kind | 0x80, slot.a, slot.b, 0));
}
Fx::~Fx() = default;
void Fx::choice(int p, int k) { c.x.list(page(p), k); }
fx::Set Fx::set()
{
    fx::Set s;
    for (int i = 0; i < 4; ++i) s.p[i] = at(page(0), i), s.x[i] = at(page(1), i);
    if (is == fx::Drive) s.p[2] = 0.7f, s.p[1] = at(page(0), 2, 0.6f);   // (its page: GAIN SHAPE TONE MIX; its LEVEL stays where a new one has it)
    s.bpm = c.x.m.bpm;
    return s;
}
void Fx::hook(int px, int kx, Fn x, int py, int ky, Fn y, const juce::StringArray& nm, const char* say)
{
    auto value = [&](int p, int k) -> ValueRef { auto v = knob(c, page(p), k); return (is == fx::Tremolo || is == fx::Delay) && p == 0 && k == 0 ? std::make_shared<Listed>(v) : v; };
    const ValueRef vx = px >= 0 ? value(px, kx) : nullptr, vy = py >= 0 ? value(py, ky) : nullptr;
    auto& h = handle(vx, vy, Role::ink, "", nm);
    h.part = c.x.val(XModel::ad(slot.kind | 0x80, slot.a, slot.b, 0), 0);
    h.help.sentence = say;
    if (vx) h.toX = [x](juce::Point<float> p) { return backwards(x, p.x); };
    if (vy) h.toY = [y](juce::Point<float> p) { return backwards(y, p.y); };
    h.where = [x, y, vx, vy] { return juce::Point<float>((float) x(vx ? juce::jmax(0.0f, vx->at()) : 0.0), (float) y(vy ? juce::jmax(0.0f, vy->at()) : 0.0)); };
}
void Fx::build()
{
    hooks.clear();
    board->clear();
    bands.reset();
    if (is == fx::Equal) {
        bands = std::make_unique<Eq>(c, Eq::Effect, form, slot);
        addAndMakeVisible(*bands);
        bands->setBounds(getLocalBounds());
    }
    const auto nm = c.x.val(XModel::ad(slot.kind | 0x80, slot.a, slot.b, 0), 0);
    help = { is == fx::Empty ? juce::String("EMPTY") : nm, is == fx::Empty ? "No effect here. Its name opens the list." : "What it does to what goes through it.", {}, {}, {} };
    if (! full()) return;
    auto W = [this] { return (double) getWidth(); };
    auto H = [this] { return (double) getHeight(); };
    auto sq = [this] { return side(area()); };
    auto yOut = [this, sq](double v) { return getHeight() * 0.5 - v * sq() * OUT; };
    auto xIn = [sq](double v) { return 6.0 + (v + 1.0) * 0.5 * sq(); };
    auto xHz = [W](double f) { return std::log(f / 20.0) / std::log(1000.0) * W(); };
    switch (is) {
        case fx::Drive:
            hook(-1, 0, [xIn](double) { return xIn(0.3); }, 0, 0, [this, yOut](double g) { auto s = set(); s.p[0] = (float) g; return yOut(fx::driven(s, 0.3f)); }, { "GAIN" }, "Up: harder into its shape.");
            break;
        case fx::Tape:
            hook(-1, 0, [xIn](double) { return xIn(0.35); }, 0, 0, [this, yOut](double g) { auto s = set(); s.p[0] = (float) g; return yOut(fx::taped(s, 0.35f)); }, { "DRIVE" }, "Up: the quiet parts come forward, the loud ones round off.");
            break;
        case fx::Clip:
            hook(-1, 0, [xIn](double) { return xIn(0.25); }, 0, 0, [this, yOut](double g) { auto s = set(); s.p[0] = (float) g; return yOut(fx::clipped(s, 0.25f)); }, { "DRIVE" }, "Up: more of it over the edge.");
            hook(-1, 0, [xIn](double) { return xIn(0.94); }, 0, 2, [this, yOut](double g) { return yOut(std::exp2(-g * 12.0 * 0.1661 + (set().x[1] - 1.0) * 12.0 * 0.1661)); }, { "CEILING" }, "How loud it can get. Down: lower.");
            break;
        case fx::Crunch:
            hook(0, 1, [W](double g) { return 6.0 + std::exp2(g * 5.46) / 128.0 * (W() - 12.0); }, 0, 0, [H](double g) { return H() * 0.5 - 6.0 - g * (H() * 0.5 - 14.0); }, { "BITS, RATE" }, "Sideways longer steps, up fewer and higher ones.");
            break;
        case fx::Comp:
            for (int b = 0; b < 3; ++b) {
                static const char* const BN[3] = { "LOW", "MID", "HIGH" };
// (where the band begins to bend: AMOUNT brings THRESH down with it)
                auto th = [this, b] { return num(page(b + 1), 0, -30.0); };
                hook(0, b, [W, b, th](double g) { const double w = W() / 3.0; return b * w + 6.0 + (1.0 + th() * g / 48.0) * (w - 12.0); },
                     4, b, [this, H, b, th](double g) {
                         const float a = set().p[b], q = fx::RATIOS[(size_t) juce::jlimit(0, 14, juce::roundToInt(at(page(b + 1), 1, 0.643f) * 14.0f))];
                         return H() - 20.0 - (1.0 + (fx::pressed(th() * a, th(), q, a) + (g - 0.5) * 24.0) / 48.0) * (H() - 34.0);
                     }, { juce::String(BN[b]) + ", GAIN" }, "Left: this band is pressed from lower down, and harder. Up: it comes out louder.");
            }
            break;
        case fx::Filter:
            hook(0, 0, [xHz](double g) { return xHz(30.0 * std::exp2(g * 9.06)); }, 0, 1, [H](double g) { return H() * 0.62 - g * (H() * 0.62 - 12.0); }, { "CUTOFF, RESO" }, "Sideways where it cuts, up how much it rings there.");
            break;
        case fx::Punch: {
            auto xt = [W](double t) { return 6.0 + t / 320.0 * (W() - 12.0); };
            auto yl = [H](double v) { return H() - 4.0 - juce::jlimit(0.0, 1.0, (30.0 + 20.0 * std::log10(juce::jmax(1.0e-4, v))) / 48.0) * (H() - 8.0); };
            hook(0, 1, [xt](double g) { return xt(20.0 + 0.1 + 29.9 * g * g); }, 0, 0, [yl](double g) { return yl(std::exp2(-g * 5.0)); }, { "AMOUNT, ATTACK" }, "Down: more of the hit is pressed. Right: more of its first crack goes by.");
            hook(0, 2, [xt](double g) { return xt(140.0 + (20.0 + 480.0 * g) * 0.33); }, -1, 0, [this, yl](double) { const auto& d = data(); return d.size() < 322 ? 0.0 : yl(d[(size_t) (160 + juce::jlimit(0, 159, juce::roundToInt((140.0 + (20.0 + 480.0 * set().p[2]) * 0.33) / 320.0 * 159.0)))]); }, { "RELEASE" }, "How long it takes to let go.");
            break;
        }
        case fx::Flanger:
            hook(0, 0, [W](double g) { const double x0 = W() * 0.5 + 6.0; return x0 + (1.0 - g) * (W() - 14.0 - x0) * 0.9 + 4.0; }, 0, 1, [this, H](double g) { auto s = set(); s.p[1] = (float) g; return H() - 8.0 - fx::flangerDelay(s, 0.25, false) / 6.0 * (H() - 18.0); }, { "RATE, DEPTH" }, "Up: a deeper sweep. Left: a faster one.");
            break;
        case fx::Ring:
            hook(0, 0, [W](double g) { return 6.0 + 1000.0 / (20.0 * std::exp2(g * 6.64)) / 25.0 * (W() - 12.0); }, -1, 0, [H](double) { return H() * 0.1 + 6.0; }, { "FREQ" }, "One turn of the note it is multiplied by. Left: higher.");
            break;
        case fx::Tremolo:
            hook(0, 0, [W](double g) { return 6.0 + fx::TREMS[(size_t) juce::jlimit(0, 5, (int) (g * 5.0 + 0.5))] / 16.0 * 0.5 * (W() - 12.0); }, 0, 1, [H](double g) { return 8.0 + g * (H() - 16.0); }, { "RATE, DEPTH" }, "Down: a deeper hole. Left: a faster one.");
            break;
        case fx::Reverb:
            // (where its tail is 20 dB down)
            hook(0, 0, [this, W](double g) { return 6.0 + (set().p[2] * 59.9 + -20.0 / (80.0 * std::log10(0.25 + 0.72 * g)) * 725.4) / ms * (W() - 12.0); }, -1, 0, [this, H](double) { return H() - 4.0 - (1.0 + (-20.0 + 20.0 * std::log10(juce::jmax(0.03f, set().p[3]))) / 50.0) * (H() - 12.0); }, { "SIZE" }, "How long it rings.");
            hook(0, 2, [this, W](double g) { return 6.0 + g * 59.9 / ms * (W() - 12.0); }, 0, 3, [H](double g) { return H() - 4.0 - juce::jmax(0.0, 1.0 + 20.0 * std::log10(juce::jmax(0.0032, g)) / 50.0) * (H() - 12.0); }, { "PRE, MIX" }, "Up: louder. Right: it waits longer after the hit.");
            break;
        case fx::Delay:
            hook(0, 0, [this, W](double g) { return 6.0 + fx::DELAYS[(size_t) juce::jlimit(0, 7, (int) (g * 7.0 + 0.5))] * fx::step16(c.x.m.bpm) / ms * (W() - 12.0); }, 0, 3, [H](double g) { return H() * 0.5 - g * (H() * 0.5 - 10.0); }, { "TIME, SEND" }, "Sideways when it comes back, up how loud.");
            hook(-1, 0, [this, W](double) { return 6.0 + 3.0 * fx::DELAYS[(size_t) juce::jlimit(0, 7, (int) (set().p[0] * 7.0f + 0.5f))] * fx::step16(c.x.m.bpm) / ms * (W() - 12.0); }, 0, 1, [this, H](double g) { return H() * 0.5 - set().p[3] * g * 0.95 * (H() * 0.5 - 10.0); }, { "FEEDBK" }, "How much of each echo comes round again.");
            break;
        default: break;
    }
}
void Fx::resized() { if (bands != nullptr) bands->setBounds(getLocalBounds()); Curve::resized(); }
void Fx::read(std::vector<float>& d)
{
    const auto door = XModel::ad(slot.kind | 0x80, slot.a, slot.b, 0);
    const auto nm = c.x.val(door, 0);
    const auto k = nm.isEmpty() ? fx::Empty : fx::kindOf(nm);
    if (k != is) { is = k; build(); lists = false; }
    if (! std::exchange(lists, true)) { choice(0, 0), choice(0, 1), choice(0, 2), choice(1, 0), choice(1, 1); if (is == fx::Comp) for (int b = 1; b < 4; ++b) choice(b, 0), choice(b, 1); }
    const auto s = set();
    auto held = [this] { return std::any_of(hooks.begin(), hooks.end(), [](auto* h) { return h->pulling(); }); };
    switch (is) {
        case fx::Drive: case fx::Clip: case fx::Tape:
            for (int i = 0; i <= 80; ++i) { const float u = (float) (i - 40) / 40.0f; d.push_back(is == fx::Drive ? fx::driven(s, u) : is == fx::Clip ? fx::clipped(s, u) : fx::taped(s, u)); }
            break;
        case fx::Crunch:
            d.resize(1024);
            for (int i = 0; i < 512; ++i) d[(size_t) i] = 0.9f * std::sin((float) i / 256.0f * juce::MathConstants<float>::twoPi);
            fx::crunched(s, d.data(), d.data() + 512, 512);
            break;
        case fx::Comp:
            for (int b = 0; b < 3; ++b) {
                const double th = num(page(b + 1), 0, -30.0), am = s.p[b], ga = num(page(4), b);
                const float r = fx::RATIOS[(size_t) juce::jlimit(0, 14, juce::roundToInt(at(page(b + 1), 1, 0.643f) * 14.0f))];
                for (int i = 0; i <= 48; ++i) {
                    const double in = i - 48.0, wet = fx::pressed(in, th, r, am) + ga;
                    d.push_back((float) (20.0 * std::log10(juce::jmax(1.0e-6, std::pow(10.0, in / 20.0) * (1.0 - s.p[3]) + std::pow(10.0, wet / 20.0) * s.p[3]))));
                }
            }
            break;
        case fx::Filter: for (int q = 0; q < 2; ++q) for (int i = 0; i < N; ++i) d.push_back((float) fx::filterDb(s, hzAt(i), q == 1)); break;
        case fx::Flanger: for (int q = 0; q < 2; ++q) for (int i = 0; i < N; ++i) d.push_back((float) fx::flangerDb(s, 200.0 * std::pow(100.0, (double) i / (N - 1)), 0.0, q == 1)); break;
        case fx::Punch:
            d.resize(320);
            for (int i = 0; i < 160; ++i) d[(size_t) i] = i < 10 ? 0.02f : 0.9f * std::exp(-(float) (i - 10) / 45.0f);
            fx::punched(s, d.data(), d.data() + 160, 160, 88);
            break;
        case fx::Ring: {
            const int sh = fx::one(s.x[0], 3);
            const bool am = s.x[1] >= 0.5f;
            d.resize(1024);
            for (int i = 0; i < 512; ++i) {
                const double t = i / 511.0 * 25.0;
                float q = fx::wave(sh, (float) (t * 0.001 * fx::ringHz(s, false)));
                if (am) q = 0.5f + 0.5f * q;
                d[(size_t) i] = 0.9f * std::sin((float) (t * 0.12 * juce::MathConstants<double>::twoPi));
                d[(size_t) i + 512] = d[(size_t) i] * (1.0f + (q - 1.0f) * s.p[3]);
            }
            break;
        }
        case fx::Tremolo: d.resize(514); ms = 16.0 * fx::step16(s.bpm); fx::trembled(s, d.data(), d.data() + 257, 257, ms); break;
        case fx::Reverb: {
            const double far = -40.0 / (80.0 * std::log10(0.25 + 0.72 * s.p[0])) * 725.4;
            if (! held()) ms = far < 500.0 ? 600.0 : far < 1200.0 ? 1500.0 : far < 3000.0 ? 3500.0 : 9000.0;
            for (int q = 0; q < 2; ++q) for (int i = 0; i <= 128; ++i) d.push_back((float) (fx::roomDb(s, i / 128.0 * ms, q == 1) + 20.0 * std::log10(juce::jmax(0.001f, s.p[3]))));
            break;
        }
        case fx::Delay: {
            const double T = fx::DELAYS[(size_t) fx::one(s.p[0], 8)] * fx::step16(s.bpm);
            // (29 Dec 2026: as the reverb's, it stays while a hand pulls: past 5/16 the picture shrank by half under a hand that didn't move, and its TIME jumped)
            if (! held()) ms = 16.0 * fx::step16(s.bpm) * (T > 5.0 * fx::step16(s.bpm) ? 2.0 : 1.0);
            // (dsp/brk_fx.c dl_tick: the left hears what comes in and what comes back from the right; the right, the left's echo)
            for (int n = 1; n * T < ms && n < 40; ++n) d.push_back((float) (n * T)), d.push_back((float) (s.p[3] * std::pow(s.p[1] * 0.95, (n - 1) / 2))), d.push_back(s.x[0] < 0.02f ? 0.0f : n % 2 ? -1.0f : 1.0f);
            break;
        }
        case fx::Equal: if (bands != nullptr) d = bands->data(); break;
        default: break;
    }
    d.push_back((float) is), d.push_back(c.x.val(door, 1) == "OFF" ? 0.0f : 1.0f);
}
void Fx::draw(juce::Graphics& g, juce::Rectangle<float> r)
{
    const float w = r.getWidth(), h = r.getHeight();
    const bool on = now.back() > 0.0f;
    const auto k = on ? col(Role::ink) : col(Role::mid), grey = mix(col(Role::well), col(Role::ink), 0.38f), grid = faint(0.09f);
    const float thick = full() ? 2.25f : 1.75f;
    auto words = [&](const juce::String& s, juce::Rectangle<float> q, juce::Justification j = juce::Justification::centredLeft) { if (full() && q.getWidth() > 20.0f) text(g, s, q, 13.0f, Medium, Role::dim, j); };
    auto db240 = [&](const float* v, float range, float mid, juce::Colour q, float t, float x0 = 0.0f, float x1 = -1.0f) {
        if (x1 < 0.0f) x1 = w;
        curve::path(g, v, N, [&](int i, float y) { return juce::Point<float>(x0 + (float) i / (N - 1) * (x1 - x0), juce::jlimit(-6.0f, h + 6.0f, h * mid - y / range * h * mid)); }, q, t);
    };
    switch (is) {
        case fx::Empty: {
            if (! full()) { box(g, r.reduced(0.5f), Role::N, Role::line, 3.0f, 1.0f, true); icon(g, Icon::plus, iconIn(Icon::plus, r), col(Role::mid)); return; }
            icon(g, Icon::plus, iconIn(Icon::plus, r.withSizeKeepingCentre(20.0f, 20.0f).translated(0.0f, -12.0f)), col(Role::mid));
            text(g, "NO EFFECT HERE", r.withTrimmedTop(h * 0.5f).withHeight(20.0f), 14.0f, Bold, Role::mid, juce::Justification::centred);
            return;
        }
        case fx::Drive: case fx::Clip: case fx::Tape: {
            const float sz = full() ? side(r) : juce::jmin(w, h) - 6.0f;
            const auto s = full() ? juce::Rectangle<float>(sz, sz).withPosition(6.0f, (h - sz) * 0.5f) : r.withSizeKeepingCentre(sz, sz);
            g.setColour(grey);
            g.drawLine(s.getX(), s.getCentreY() + s.getHeight() * (float) OUT, s.getRight(), s.getCentreY() - s.getHeight() * (float) OUT, 1.0f);
            if (full()) { g.setColour(grid); g.fillRect(std::round(s.getCentreX()), s.getY(), 1.0f, s.getHeight()); g.fillRect(s.getX(), std::round(s.getCentreY()), s.getWidth(), 1.0f); }
            curve::path(g, now.data(), 81, [&](int i, float v) { return juce::Point<float>(s.getX() + (float) i / 80.0f * s.getWidth(), s.getCentreY() - v * s.getHeight() * (float) OUT); }, k, thick);
            if (! full()) return;
            const auto q = juce::Rectangle<float>(s.getRight() + 14.0f, s.getY(), w - s.getRight() - 22.0f, s.getHeight());
            if (q.getWidth() < 50.0f) return;
            g.setColour(grid); g.fillRect(q.getX(), std::round(q.getCentreY()), q.getWidth(), 1.0f);
            float a[161], b[161];
            const auto st = set();
            for (int i = 0; i <= 160; ++i) a[i] = 0.9f * std::sin((float) i / 80.0f * juce::MathConstants<float>::twoPi) * (1.0f - (float) i / 240.0f), b[i] = is == fx::Drive ? fx::driven(st, a[i]) : is == fx::Clip ? fx::clipped(st, a[i]) : fx::taped(st, a[i]);
            auto wv = [&](int i, float v) { return juce::Point<float>(q.getX() + (float) i / 160.0f * q.getWidth(), q.getCentreY() - v * q.getHeight() * 0.44f); };
            curve::path(g, a, 161, wv, grey, 1.25f);
            curve::path(g, b, 161, wv, on ? col(Role::fx) : k, thick);
            break;
        }
        case fx::Crunch: {
            const int n = full() ? 512 : 256;
            auto at2 = [&](int i, float v) { return juce::Point<float>(3.0f + (float) i / (float) (n - 1) * (w - 6.0f), h * 0.5f - v * h * 0.44f); };
            curve::path(g, now.data(), n, at2, grey, 1.0f);
            juce::Path p;
            p.startNewSubPath(at2(0, now[512]));
            for (int i = 1; i < n; ++i) { const auto a = at2(i, now[(size_t) (512 + i - 1)]), b = at2(i, now[(size_t) (512 + i)]); if (std::abs(a.y - b.y) > 0.01f || i == n - 1) p.lineTo(a), p.lineTo(b); }
            g.setColour(k);
            g.strokePath(p, juce::PathStrokeType(thick, juce::PathStrokeType::mitered));
            break;
        }
        case fx::Comp: {
            static const char* const B[3] = { "LOW", "MID", "HIGH" };
            if (! full()) {              // (its three bands one over the other)
                const float sz = juce::jmin(w, h) - 6.0f;
                const auto s = r.withSizeKeepingCentre(sz, sz);
                g.setColour(grey); g.drawLine(s.getX(), s.getBottom(), s.getRight(), s.getY(), 1.0f);
                for (int b : { 0, 2, 1 }) curve::path(g, now.data() + b * 49, 49, [&](int i, float v) { return juce::Point<float>(s.getX() + (float) i / 48.0f * s.getWidth(), s.getBottom() - juce::jmax(0.0f, 1.0f + v / 48.0f) * s.getHeight()); }, b == 1 ? k : col(Role::mid), b == 1 ? thick : 1.25f);
                return;
            }
            for (int b = 0; b < 3; ++b) {
                const float bw = w / 3.0f, x0 = (float) b * bw + 6.0f, x1 = x0 + bw - 12.0f, y1 = h - 20.0f, y0 = 14.0f;
                g.setColour(grid); g.fillRect(x1 + 5.0f, 0.0f, 1.0f, h);
                g.setColour(grey); g.drawLine(x0, y1, x1, y0, 1.0f);
                curve::path(g, now.data() + b * 49, 49, [&](int i, float v) { return juce::Point<float>(x0 + (float) i / 48.0f * (x1 - x0), juce::jmin(h, y1 - (1.0f + v / 48.0f) * (y1 - y0))); }, k, thick);
                text(g, B[b], { x0, h - 18.0f, bw - 12.0f, 16.0f }, 13.0f, Semi, Role::mid, juce::Justification::centred);
            }
            break;
        }
        case fx::Filter: {
            if (full()) { g.setColour(grid); for (double f : { 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0 }) g.fillRect(std::round((float) (std::log(f / 20.0) / std::log(1000.0)) * w), 0.0f, 1.0f, h); }
            g.setColour(faint(0.2f)); g.fillRect(0.0f, std::round(h * 0.4f), w, 1.0f);
            if (! std::equal(now.begin(), now.begin() + N, now.begin() + N)) db240(now.data() + N, 24.0f, 0.4f, grey, 1.25f);
            db240(now.data(), 24.0f, 0.4f, k, thick);
            if (h >= 90.0f) for (auto [f, t] : { std::pair { 50.0, "50 HZ" }, { 200.0, "200" }, { 1000.0, "1K" }, { 5000.0, "5K" } }) words(t, { (float) (std::log(f / 20.0) / std::log(1000.0)) * w - 24.0f, h - 17.0f, 48.0f, 16.0f }, juce::Justification::centred);
            break;
        }
        case fx::Flanger: {
            const float x1 = full() ? w * 0.5f : w;
            db240(now.data(), 24.0f, 0.4f, k, full() ? 1.75f : 1.5f, 2.0f, x1 - 4.0f);
            if (! full()) break;
            g.setColour(grid); g.fillRect(std::round(x1), 0.0f, 1.0f, h);
            const auto s = set();
            const float x0 = x1 + 6.0f, xe = w - 10.0f, g0 = s.p[0];
            // (its sweep: where RATE's ring stands is the first top)
            const float turnPx = 4.0f * ((1.0f - g0) * (xe - 4.0f - x0) * 0.9f + 4.0f);
            for (int q = 1; q >= 0; --q) {
                float v[129];
                for (int i = 0; i <= 128; ++i) v[i] = (float) fx::flangerDelay(s, (double) ((float) i / 128.0f * (xe - x0) / turnPx), q == 1);
                curve::path(g, v, 129, [&](int i, float y) { return juce::Point<float>(x0 + (float) i / 128.0f * (xe - x0), h - 8.0f - y / 6.0f * (h - 18.0f)); }, q ? grey : on ? col(Role::fx) : k, q ? 1.25f : thick);
            }
            words("WHAT IT HOLLOWS", { 6.0f, h - 18.0f, x1 - 12.0f, 16.0f });
            words("ITS SWEEP", { x0, h - 18.0f, xe - x0, 16.0f }, juce::Justification::centredRight);
            break;
        }
        case fx::Punch: {
            auto xt = [&](int i) { return 6.0f + (float) i / 159.0f * (w - 12.0f); };
            auto yl = [&](float v) { return h - 4.0f - juce::jlimit(0.0f, 1.0f, (30.0f + 20.0f * std::log10(juce::jmax(1.0e-4f, v))) / 48.0f) * (h - 8.0f); };   // (from -30 dB to +18)
            if (full()) { const float y = yl(std::exp2(-set().p[0] * 5.0f)); g.setColour(grey); for (float x = 6.0f; x < w - 6.0f; x += 8.0f) g.fillRect(x, std::round(y), 4.0f, 1.0f); }
            curve::path(g, now.data() + 9, 151, [&](int i, float v) { return juce::Point<float>(xt(i + 9), yl(v)); }, grey, 1.25f);
            curve::path(g, now.data() + 169, 151, [&](int i, float v) { return juce::Point<float>(xt(i + 9), yl(v)); }, on && full() ? col(Role::fx) : k, thick);
            break;
        }
        case fx::Ring: {
            const int n = full() ? 512 : 256;
            auto at2 = [&](int i, float v) { return juce::Point<float>(6.0f + (float) i / (float) (n - 1) * (w - 12.0f), h * 0.5f - v * h * 0.44f); };
            curve::path(g, now.data(), n, at2, grey, 1.25f);
            curve::path(g, now.data() + 512, n, at2, on && full() ? col(Role::fx) : k, full() ? 1.75f : 1.25f);
            break;
        }
        case fx::Tremolo: {
            // (its gain as a hole in a band)
            auto at2 = [&](int i, float v) { return juce::Point<float>(6.0f + (float) i / 256.0f * (w - 12.0f), 8.0f + (1.0f - v) * (h - 16.0f)); };
            if (full()) { g.setColour(grid); for (int i = 1; i < 16; ++i) g.fillRect(std::round(6.0f + (float) i / 16.0f * (w - 12.0f)), i % 4 ? h - 6.0f : 0.0f, 1.0f, i % 4 ? 6.0f : h); }
            if (full()) {
                juce::Path p;
                p.startNewSubPath(6.0f, h - 8.0f);
                for (int i = 0; i <= 256; ++i) p.lineTo(at2(i, now[(size_t) i]));
                p.lineTo(w - 6.0f, h - 8.0f);
                p.closeSubPath();
                g.setColour(wash(Role::fx, on ? 0.3f : 0.12f));
                g.fillPath(p);
            }
            if (! std::equal(now.begin(), now.begin() + 257, now.begin() + 257)) curve::path(g, now.data() + 257, 257, at2, grey, 1.25f);
            curve::path(g, now.data(), 257, at2, k, thick);
            break;
        }
        case fx::Reverb: {
            auto y = [&](float d) { return h - 4.0f - juce::jlimit(0.0f, 1.0f, 1.0f + d / 50.0f) * (h - 12.0f); };
            const int bars = full() ? 64 : 16;
            for (int q : { 0, 1 }) for (int i = 0; i < bars; ++i) {
                const float v = now[(size_t) (q * 129 + i * 128 / bars)], top = y(v), x = 6.0f + ((float) i + 0.15f) / (float) bars * (w - 12.0f);
                if (top >= h - 4.5f) continue;
                g.setColour(q ? k : mix(col(Role::well), k, 0.4f));
                g.fillRect(x, top, juce::jmax(1.5f, (w - 12.0f) / (float) bars * 0.62f), h - 4.0f - top);
            }
            words("LIGHT: ITS HIGHS", { w * 0.4f, 4.0f, w * 0.6f - 8.0f, 16.0f }, juce::Justification::centredRight);
            break;
        }
        case fx::Delay: {
            const float m = h * 0.5f;
            if (full()) { const double st = fx::step16(c.x.m.bpm); g.setColour(grid); for (int i = 0; i * st * 4.0 < ms; ++i) g.fillRect(std::round(6.0f + (float) (i * st * 4.0 / ms) * (w - 12.0f)), 0.0f, 1.0f, h); }
            g.setColour(faint(0.2f)); g.fillRect(0.0f, std::round(m), w, 1.0f);
            g.setColour(grey); g.fillRect(4.0f, 10.0f, full() ? 4.0f : 3.0f, h - 20.0f);
            for (size_t i = 0; i + 4 < now.size(); i += 3) {
                const float x = 6.0f + now[i] / (float) ms * (w - 12.0f), v = juce::jmax(1.0f, now[i + 1] * (m - 10.0f)), sd = now[i + 2], bw = full() ? 5.0f : 3.0f;
                g.setColour(k);
                if (sd <= 0.0f) g.fillRect(x - bw * 0.5f, m - v, bw, v);
                if (sd >= 0.0f) g.fillRect(x - bw * 0.5f, m, bw, v);
            }
            if (full() && h > 80.0f) words("LEFT", { w - 60.0f, 4.0f, 52.0f, 16.0f }, juce::Justification::centredRight), words("RIGHT", { w - 60.0f, h - 20.0f, 52.0f, 16.0f }, juce::Justification::centredRight);
            break;
        }
        case fx::Equal: return;
        default: fx::icon(g, r.reduced(w * 0.2f, h * 0.25f), fx::Unknown, k); break;
    }
    if (full() && ! on) text(g, help.name + " IS OFF", { 8.0f, 3.0f, w - 16.0f, 18.0f }, 13.0f, Bold, Role::ink, juce::Justification::centredRight);
}

// ---- SPACE ----
namespace { const XModel::Ad SP = XModel::ad(3, 2, 6); }
Space::Space(Ctx& cc, Form f) : Curve(cc, "space", f, LoafBreakerProcessor::PcModel)
{
    help = { "SPACE", "The echo and the reverb behind the break, after its effects.", {}, {}, {} };
    watch(SP), watch(XModel::ad(3 | 0x80, 2, 6));
    if (! full()) return;
    echo = &handle(std::make_shared<Listed>(knob(c, SP, 1)), knob(c, SP, 0), Role::ink, "SPACE", { "TIME, ECHO" });
    echo->help.sentence = "Sideways when the echo comes, up how loud.";
    echo->toX = [this](juce::Point<float> p) {
        const auto* l = c.x.list(SP, 1);
        if (l == nullptr || l->v.size() < 2) return echo->v->at();
        double best = 1.0e9;
        int at2 = 0;
        for (int i = 0; i < l->v.size(); ++i) if (const auto q = XModel::read(l->v[i]); q.ok) if (const double d = std::abs(q.v * 16.0 * fx::step16(c.x.m.bpm) / ms * (getWidth() - 12.0) + 6.0 - p.x); d < best) best = d, at2 = i;
        return (float) at2 / (float) (l->v.size() - 1);
    };
    echo->toY = [this](juce::Point<float> p) { return juce::jlimit(0.0f, 1.0f, (high() - 4.0f - p.y) / (high() - 14.0f)); };
    echo->where = [this] { return juce::Point<float>(6.0f + (float) (num(SP, 1, 0.1875) * 16.0 * fx::step16(c.x.m.bpm) / ms) * ((float) getWidth() - 12.0f), high() - 4.0f - at(SP, 0) * (high() - 14.0f)); };
    room = &handle(knob(c, SP, 3), knob(c, SP, 2), Role::ink, "SPACE", { "SIZE, REVERB" }, Handle::Diamond);
    room->help.sentence = "Sideways how long it rings, up how loud.";
    auto xt = [this](double g) { return 6.0 + -10.0 / (80.0 * std::log10(0.25 + 0.72 * g)) * 725.4 / ms * (getWidth() - 12.0); };
    room->toX = [xt](juce::Point<float> p) { return backwards(xt, p.x); };
    auto yv = [this](double g) { return (double) high() - 4.0 - std::sqrt(g) * 0.5623 * (high() - 14.0); };   // (on its tail, where it is 10 dB down)
    room->toY = [yv](juce::Point<float> p) { return backwards(yv, p.y); };
    room->where = [this, xt, yv] { return juce::Point<float>((float) xt(at(SP, 3)), (float) yv(at(SP, 2))); };
    rooms = std::make_unique<Picks>(c, 1, [this](juce::Graphics& g, juce::Rectangle<float> r, int i, juce::Colour k) {
        const auto* l = c.x.effects(SP);
        if (l == nullptr || i >= l->v.size()) return;
        const auto& w = l->v[i];
        const auto ink = k == col(Role::ink) ? Role::ink : Role::mid;
        r = r.expanded(3.0f, 3.0f);
        // (on two lines when it has two words and no room: SNARE ROOM and SNARE DUB are two rooms)
        if (! w.contains(" ") || width(w, 12.0f, Semi) <= r.getWidth()) { text(g, w, r, 12.0f, Semi, ink, juce::Justification::centred); return; }
        text(g, w.upToFirstOccurrenceOf(" ", false, false), r.removeFromTop(r.getHeight() * 0.5f).translated(0.0f, 0.5f), 12.0f, Semi, ink, juce::Justification::centred);
        text(g, w.fromFirstOccurrenceOf(" ", false, false), r.translated(0.0f, -0.5f), 12.0f, Semi, ink, juce::Justification::centred);
    }, [this](int i) { c.x.setEffect(SP, i); });
    rooms->help = { "SPACE", "A room taken whole: its echo, its reverb, what goes into it.", {}, { "CLICK", "TAKE IT" }, {} };
    addAndMakeVisible(*rooms);
}
void Space::resized() { if (rooms != nullptr) rooms->setBounds(6, getHeight() - 34, getWidth() - 12, 30); Curve::resized(); }
void Space::read(std::vector<float>& d)
{
    // (ui/fx.c spc_push: each level its square, the plate's 0.6 of it; the echo is the DUB key's line)
    const double st = fx::step16(c.x.m.bpm), T = num(SP, 1, 0.1875) * 16.0 * st, e = at(SP, 0), v = at(SP, 2);
    ms = 16.0 * st;
    fx::Set s;
    s.p[0] = at(SP, 3);
    for (int i = 0; i <= 128; ++i) d.push_back((float) (fx::roomDb(s, i / 128.0 * ms, false) + (v > 0.0 ? 20.0 * std::log10(v) : -90.0)));
    for (int n = 1; n * T < ms && n < 40; ++n) d.push_back((float) (n * T)), d.push_back((float) (e * std::pow(0.5, (n - 1) / 2)));
    d.push_back((float) e), d.push_back((float) v), d.push_back((float) c.x.effect(SP));
    if (full()) c.x.list(SP, 1);
    if (rooms != nullptr) if (const auto* l = c.x.effects(SP); l != nullptr && l->v.size() > 0) {
        if (rooms->n != l->v.size()) rooms->n = l->v.size(), rooms->names = l->v, rooms->repaint();
        rooms->show(c.x.effect(SP));
    }
}
void Space::draw(juce::Graphics& g, juce::Rectangle<float> r)
{
    const float w = r.getWidth(), h = high(), m = h - 4.0f;
    const float e = now[now.size() - 3], v = now[now.size() - 2];
    if (full()) { g.setColour(faint(0.09f)); for (int i = 0; i <= 4; ++i) g.fillRect(std::round(6.0f + (float) i * 0.25f * (w - 12.0f)), 0.0f, 1.0f, h); }
    if (v > 0.0f) {
        const int bars = full() ? 64 : 14;
        g.setColour(mix(col(Role::well), col(Role::ink), full() ? 0.35f : 0.6f));
        for (int i = 0; i < bars; ++i) { const float q = std::pow(10.0f, now[(size_t) (i * 128 / bars)] / 40.0f) * (h - 14.0f); if (q > 0.7f) g.fillRect(6.0f + ((float) i + 0.15f) / (float) bars * (w - 12.0f), m - q, juce::jmax(1.5f, (w - 12.0f) / (float) bars * 0.6f), q); }
    }
    g.setColour(col(Role::mid)); g.fillRect(4.0f, 8.0f, full() ? 4.0f : 3.0f, m - 8.0f);
    if (e > 0.0f) for (size_t i = 129; i + 4 < now.size(); i += 2) { const float q = juce::jmax(1.0f, now[i + 1] * (h - 14.0f)), bw = full() ? 5.0f : 3.0f; g.setColour(col(Role::ink)); g.fillRect(6.0f + now[i] / (float) ms * (w - 12.0f) - bw * 0.5f, m - q, bw, q); }
    if (e <= 0.0f && v <= 0.0f && full()) text(g, "SPACE IS OFF", { 16.0f, 3.0f, w - 24.0f, 18.0f }, 13.0f, Bold, Role::ink, juce::Justification::centredRight);
}
} // namespace win
