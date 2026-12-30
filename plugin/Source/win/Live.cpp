// Live.h says what this is
#include "Live.h"

namespace win
{
using P = LoafBreakerProcessor;
using R = juce::Rectangle<float>;
static R at(float x, float y, float w, float h) { return { x, y, w, h }; }
static R f(juce::Rectangle<int> r) { return r.toFloat(); }
static const auto RIGHT = juce::Justification::centredRight, MID = juce::Justification::centred;
// where the machine keeps them (lb_xaddr_t kind 3: page, part, key)
enum { PgHome = 0, PgTrack = 8, PgOvl = 9 };
static const XModel::Ad HOME = XModel::ad(3, PgHome, 0), ARPFX = XModel::ad(3, PgOvl, 0), ARPFX2 = XModel::ad(3, PgOvl, 9),
                        BUILD = XModel::ad(3, PgTrack, 4), LANDS = XModel::ad(3, PgTrack, 2), SOUND = XModel::ad(3, PgTrack, 6);
static XModel::Ad keyAd(int layer, int key) { return XModel::ad(3, PgOvl, 1 + juce::jlimit(0, 2, layer), key); }
static bool chooses(const juce::String& fn) { return fn == "ARP" || fn == "NOTE"; }
// (30 Dec 2026, the firmware's VERSION 42) one choice for these six: the break alone, or the break and the drums
static bool drumsToo(const juce::String& fn) { for (auto* q : { "GATE", "DUB", "REVERSE", "FREEZE", "HALF SPEED", "RANDOM" }) if (fn == q) return true; return false; }
static juce::String keyName(int b) { return b == 11 ? "OCT-" : b == 12 ? "OCT+" : "KEY " + juce::String(b + 1); }

// ================ a key's own settings: the machine turns them by detents and shows one key at a time; their values are read in the silent core
juce::StringArray KeysPage::values(P& proc, bool black, int i, int k)
{
    juce::StringArray v;
    proc.silent(false, [&](Core& co) {
        const auto val = [&] { lb_keyknobs_t o {}; co.keyKnobs(black ? 1 : 0, i, &o); return juce::String::fromUTF8(o.val[k]).trim(); };
        const auto first = val();
        int still = 0;
        for (int n = 0; n < 300 && still < 2; ++n) {
            const auto b = val();
            co.keyKnobTurn(black ? 1 : 0, i, k, -1);
            const auto a = val();
            still = a == b ? still + 1 : 0;
            if (n > 0 && a == first && still == 0) break;   // (it goes round)
        }
        v.add(val());
        still = 0;
        for (int n = 0; n < 300 && still < 2; ++n) {
            co.keyKnobTurn(black ? 1 : 0, i, k, 1);
            const auto a = val();
            if (a == v[v.size() - 1]) { ++still; continue; }
            still = 0;
            if (a == v[0]) break;
            v.add(a);
        }
    });
    return v;
}
namespace
{
struct KeyKnob : Value
{
    Ctx& c;
    const bool black;
    const int k;
    std::function<int()> key;            // which one it is now
    juce::StringArray l;
    juce::String of, hand;               // the key, its function, for which `l` was read; what a hand just gave it
    double handAt = 0.0;
    KeyKnob(Ctx& cc, bool b, int kk, std::function<int()> i) : c(cc), black(b), k(kk), key(std::move(i)) {}
    juce::String id() const { return juce::String(key()) + " " + juce::String::fromUTF8(c.x.key.fn) + " " + juce::String::fromUTF8(c.x.key.name[k]); }
    bool fresh() const { const auto s = juce::String::fromUTF8(c.x.key.fn); return black || s == "KEY " + juce::String(key() + 1) || s == "RHYTHM " + juce::String(key() + 1); }   // (the core says it a moment after the hand)
    juce::String core() const { return juce::String::fromUTF8(c.x.key.val[k]).trim(); }
    void read() { if (const auto s = id(); s != of) { of = s, hand = {}, l = KeysPage::values(c.proc, black, key(), k); } }
    juce::String name() override { return juce::String::fromUTF8(c.x.key.name[k]).trim(); }
    juce::String text() override
    {
        if (hand.isNotEmpty() && (hand == core() || of != id() || juce::Time::getMillisecondCounterHiRes() - handAt > 500.0)) hand = {};
        return hand.isNotEmpty() ? hand : core();
    }
    float at() override { return l.size() > 5 && of == id() && index() >= 0 ? (float) index() / (float) (l.size() - 1) : -1.0f; }
    const juce::StringArray* list() override { if (state() > 1) return nullptr; read(); return &l; }
    void whenListed(std::function<void()> g) override { read(); g(); }
    int index() override { return l.indexOf(text()); }
    int state() override { return name().isEmpty() || ! fresh() ? 3 : 0; }
    juce::String sentence() override { return black ? fnSentence(juce::String::fromUTF8(c.x.key.fn)) : juce::String("This key's own: how it plays its slice while it is down."); }
    void begin() override { ++c.proc.handsOn; c.proc.editName((black ? keyName(key()) : "SLICE " + juce::String(key() + 1)) + ", " + name()); }
    void end() override { --c.proc.handsOn; }
    void set(int i) override
    {
        read();
        const int now = index();
        if (now < 0 || i < 0 || i >= l.size() || i == now) return;
        c.proc.keyKnobTurn(black ? 1 : 0, key(), k, i - now);
        hand = l[i], handAt = juce::Time::getMillisecondCounterHiRes();
    }
    void put(float p) override { read(); set(juce::roundToInt(p * (float) (l.size() - 1))); }
    void step(int n) override { read(); set(juce::jlimit(0, juce::jmax(0, l.size() - 1), index() + n)); }
    bool concerns(const XModel::Moved& m) override { return m.has(P::PcKey); }
};
}

// a sentence in a picture's place, three lines at most: what comes after its last full stop that fits is left out
static void words(juce::Graphics& g, R r, juce::String s)
{
    auto L = lines(s, r.getWidth(), 13.0f, Medium, 3);
    while (L.size() == 3 && width(L[2], 13.0f, Medium) > r.getWidth() && s.dropLastCharacters(1).containsChar('.')) s = s.dropLastCharacters(1).upToLastOccurrenceOf(".", true, false), L = lines(s, r.getWidth(), 13.0f, Medium, 3);
    for (int i = 0; i < L.size(); ++i) text(g, L[i], at(r.getX(), r.getY() + 15.0f * (float) i, r.getWidth(), 15.0f), 13.0f, Medium, Role::mid);
}

// ================ small pictures of what a function does, on the break playing
static void waveBit(juce::Graphics& g, R r, const XModel& x, float from, float to, float alpha = 1.0f, const std::function<float(float)>& loud = {})
{
    const auto& W = x.wave;
    const int cols = (int) W.cols.size() / 4, w = (int) r.getWidth();
    if (cols == 0 || w < 1) return;
    float peak = 0.001f;
    for (int i = 0; i < cols; ++i) peak = juce::jmax(peak, W.cols[(size_t) (4 * i)]);
    for (int i = 0; i < w; ++i) {
        float a = from + (to - from) * (float) i / (float) w, b = from + (to - from) * (float) (i + 1) / (float) w;
        if (a > b) std::swap(a, b);
        const int k0 = juce::jlimit(0, cols - 1, (int) (a * (float) cols)), k1 = juce::jlimit(k0 + 1, cols, (int) (b * (float) cols));
        float m = 0.0f, lo = 0.0f, mi = 0.0f, hi = 0.0f;
        for (int k = k0; k < k1; ++k) { const auto* v = &W.cols[(size_t) (4 * k)]; m = juce::jmax(m, v[0]), lo = juce::jmax(lo, v[1]), mi = juce::jmax(mi, v[2]), hi = juce::jmax(hi, v[3]); }
        const float y = juce::jmax(0.5f, m / peak * r.getHeight() * 0.5f) * (loud ? loud((float) i / (float) w) : 1.0f);
        g.setColour(ui::rgb(lo, mi, hi).withAlpha(alpha));
        g.fillRect(r.getX() + (float) i, r.getCentreY() - y, 1.0f, 2.0f * y);
    }
}
static float sliceStart(const XModel& x, int s) { return s < (int) x.wave.slices.size() ? x.wave.slices[(size_t) s] : juce::jmin(1.0f, (float) s / 16.0f); }
static bool fnPicture(juce::Graphics& g, R r, const XModel& x, const juce::String& n)   // false: nothing to draw
{
    const float w = r.getWidth(), a = sliceStart(x, 5), b = sliceStart(x, 6), y = r.getY(), h = r.getHeight(), x0 = r.getX();
    const auto well = [&] { g.setColour(col(Role::well)); g.fillRect(r); };
    const auto each = [&](int k, const std::function<void(int, R)>& d) { for (int i = 0; i < k; ++i) { const float p = std::round(x0 + (float) i * w / (float) k), q = std::round(x0 + (float) (i + 1) * w / (float) k); d(i, at(p, y + 2.0f, q - p - 2.0f, h - 4.0f)); } };
    if (n == "FREEZE") { well(); each(4, [&](int, R q) { waveBit(g, q, x, a, b); }); }
    else if (n.startsWith("ROLL 1/")) { well(); const int k = n == "ROLL 1/8" ? 4 : n == "ROLL 1/16" ? 8 : 16; each(k, [&](int i, R q) { waveBit(g, q, x, a, a + (b - a) * (float) juce::jmin(4, k) / (float) k * 1.0f, 0.55f + 0.45f * (float) (i + 1) / (float) k); }); }
    else if (n == "REVERSE") { well(); waveBit(g, at(x0, y + 2.0f, w, h - 4.0f), x, sliceStart(x, 8), sliceStart(x, 4)); }
    else if (n == "HALF SPEED") { well(); waveBit(g, at(x0, y + 2.0f, w, h - 4.0f), x, sliceStart(x, 4), sliceStart(x, 6)); }
    else if (n == "GATE") { well(); const float p0 = sliceStart(x, 4), p1 = sliceStart(x, 8); each(8, [&](int i, R q) { waveBit(g, q.withWidth(q.getWidth() * 0.55f), x, p0 + (p1 - p0) * (float) i / 8.0f, p0 + (p1 - p0) * ((float) i + 0.55f) / 8.0f); }); }
    else if (n == "RANDOM") { well(); static const int S[8] = { 6, 1, 12, 3, 3, 9, 14, 0 }; each(8, [&](int i, R q) { waveBit(g, q, x, sliceStart(x, S[i]), sliceStart(x, S[i] + 1)); }); }
    else if (n == "VINYL BREAK") { well(); waveBit(g, at(x0, y + 2.0f, w * 0.75f, h - 4.0f), x, sliceStart(x, 4), sliceStart(x, 7), 1.0f, [](float t) { return 1.0f - 0.9f * t * t; }); g.setColour(col(Role::dim)); g.fillRect(x0, r.getCentreY(), w, 1.0f); }
    else if (n == "DUB") { well(); each(6, [&](int i, R q) { waveBit(g, q, x, a, b, std::pow(0.7f, (float) i), [i](float) { return std::pow(0.72f, (float) i); }); }); }
    else if (n == "KILL BREAK") { well(); waveBit(g, at(x0, y + 2.0f, w * 0.45f, h - 4.0f), x, sliceStart(x, 0), sliceStart(x, 4), 1.0f, [](float t) { return 1.0f - t; }); g.setColour(col(Role::dim)); g.fillRect(x0, r.getCentreY(), w, 1.0f); }
    else if (n == "FILTER") {
        well(); waveBit(g, at(x0, y + 2.0f, w, h - 4.0f), x, sliceStart(x, 0), sliceStart(x, 4), 0.35f);
        juce::Path p; p.startNewSubPath(x0, y + h * 0.35f); p.lineTo(x0 + w * 0.45f, y + h * 0.35f); p.quadraticTo(x0 + w * 0.6f, y - h * 0.1f, x0 + w * 0.7f, y + h * 0.5f); p.lineTo(x0 + w * 0.82f, y + h - 2.0f);
        g.setColour(col(Role::ink)); g.strokePath(p, juce::PathStrokeType(1.75f));
    }
    else if (n == "KICKS X2" || n == "KICKS X4" || n == "TRIPLETS") { well(); rhythmPicture(g, at(x0 + 4.0f, y + 4.0f, w - 8.0f, h - 8.0f), n == "KICKS X4" ? 0xffffu : 0x5555u, n == "TRIPLETS", col(Role::kick), col(Role::rail), 3.0f, 4.0f); }
    else if (n == "KICKS OFF") { well(); rhythmPicture(g, at(x0 + 4.0f, y + 4.0f, w - 8.0f, h - 8.0f), 0u, false, col(Role::kick), mix(col(Role::well), col(Role::kick), 0.55f), 3.0f, 6.0f); }
    else if (n == "SPLIT") { well(); waveBit(g, at(x0, y + 2.0f, std::round(w * 0.5f) - 1.0f, h - 4.0f), x, 0.0f, 0.5f); waveBit(g, at(x0 + std::round(w * 0.5f) + 2.0f, y + 2.0f, std::round(w * 0.5f) - 2.0f, h - 4.0f), x, 0.5f, 1.0f, 0.4f); g.setColour(col(Role::mid)); g.fillRect(x0 + std::round(w * 0.5f) - 1.0f, y, 2.0f, h); }
    else return false;
    return true;
}

// ================ the functions, by family
class KeysPage::Table : public Touch
{
public:
    explicit Table(KeysPage& pp) : Touch(pp.c), p(pp)
    {
        setName("functions");
        cargo = [this] {
            Cargo q;
            const int fn = pressedFn();
            if (fn == NONE || (fn == OWN && p.lay == 0)) return q;
            q.kind = Cargo::Function, q.index = fn == OWN ? -1 : fn, q.sub = p.lay, q.name = nameOf(fn);
            return q;
        };
    }
    enum { NONE = -1, OWN = -2 };
    KeysPage& p;
    int under = -1, pressCell = -1, trying = -1;   // cells (0..49), and the function heard
    float fw() const { return p.small ? 50.0f : 60.0f; }
    juce::Rectangle<int> cell(int i) const
    {
        const float cw = ((float) getWidth() - fw() - 2.0f) / 10.0f, rh = ((float) getHeight() - 2.0f) / 5.0f;
        const int k = i % 10, r = i / 10, x0 = juce::roundToInt(fw() + (float) k * cw), y0 = juce::roundToInt(2.0f + (float) r * rh);
        return { x0, y0, juce::roundToInt(fw() + (float) (k + 1) * cw) - x0 - 3, juce::roundToInt(2.0f + (float) (r + 1) * rh) - y0 - 3 };
    }
    int fnAt(int i) const
    {
        if (i < 0 || i >= 50) return NONE;
        if (p.lay > 0 && i == own()) return OWN;
        const int fn = c.x.page[0].grid[i];
        if (fn < 0 || (fnName(c.x, fn) == "MY KEYS" && ! p.job->hasMine())) return NONE;
        return fn;
    }
    // with a layer: ITS OWN, OCT-, OCT+ in the last row's three places no function takes (none free: the row before's)
    int own() const { const auto* g = c.x.page[0].grid; for (int r = 4; r >= 0; --r) if (g[10 * r + 7] < 0 && g[10 * r + 8] < 0 && g[10 * r + 9] < 0) return 10 * r + 7; return 47; }
    int cellAt(juce::Point<int> q) const { for (int i = 0; i < 50; ++i) if (fnAt(i) != NONE && cell(i).contains(q)) return i; return -1; }
    juce::String nameOf(int fn) const { return fn == OWN ? "ITS OWN" : fnName(c.x, fn); }
    int pressedFn() const { return fnAt(pressCell); }
    // ---- the hand ----
    void mouseMove(const juce::MouseEvent& e) override { if (const int i = cellAt(e.getPosition()); i != under) { under = i; repaint(); tell(); } }
    void mouseExit(const juce::MouseEvent& e) override { under = -1; Touch::mouseExit(e); }
    void mouseDown(const juce::MouseEvent& e) override { pressCell = under = cellAt(e.getPosition()); Touch::mouseDown(e); }
    void mouseUp(const juce::MouseEvent& e) override { quiet(); Touch::mouseUp(e); }
    void click(const juce::MouseEvent& e) override { if (const int i = cellAt(e.getPosition()); i >= 0 && i == pressCell) giveFn(c, *this, p.black, p.lay, fnAt(i) == OWN ? -1 : fnAt(i)); }
    void right(const juce::MouseEvent&) override
    {
        const int fn = pressedFn();
        if (fn < 0) return;
        if (c.proc.hand({}, [fn](Core& k) { return k.fn(fn, 1) == 1; })) trying = fn;
        else c.go.say(nameOf(fn) + ": GIVE IT TO A KEY TO HEAR IT");
    }
    void quiet() { if (const int fn = std::exchange(trying, -1); fn >= 0) c.proc.hand({}, [fn](Core& k) { return k.fn(fn, 0) == 1; }); }
    ~Table() override { quiet(); }
    bool keyPressed(const juce::KeyPress& k) override
    {
        const int d = k == juce::KeyPress::leftKey ? -1 : k == juce::KeyPress::rightKey ? 1 : k == juce::KeyPress::upKey ? -10 : k == juce::KeyPress::downKey ? 10 : 0;
        if (keyboard && d != 0) { int i = under < 0 ? 0 : under + d; while (i >= 0 && i < 50 && fnAt(i) == NONE) i += d; if (i >= 0 && i < 50) { under = i; repaint(); tell(); } return true; }
        if (keyboard && k == juce::KeyPress::returnKey && fnAt(under) != NONE) { giveFn(c, *this, p.black, p.lay, fnAt(under) == OWN ? -1 : fnAt(under)); return true; }
        return Touch::keyPressed(k);
    }
    Help helpNow() override
    {
        const int fn = fnAt(under);
        if (fn == NONE) return { "FUNCTIONS", "What a black key can do. Click one: " + keyName(p.black) + " takes it.", {}, {}, {} };
        Help h { nameOf(fn), fn == OWN ? "With this layer the key does what it does alone." : fnSentence(nameOf(fn)), {}, { "CLICK", keyName(p.black) + " TAKES IT", "RIGHT CLICK, HELD", "HEAR IT" }, {} };
        if (fn == OWN) h.key = { "CLICK", keyName(p.black) + " TAKES IT" };
        return h;
    }
    juce::String said() override { const int fn = fnAt(under); return fn == NONE ? juce::String("FUNCTIONS") : nameOf(fn); }
    juce::AccessibilityRole role() const override { return juce::AccessibilityRole::group; }
    // ---- painted ----
    struct See { int have = -9; std::array<uint8_t, 50> lit {}; std::array<int, 50> fn {}; bool operator==(const See&) const = default; } s;
    void show()
    {
        See q;
        const int l = p.lay;
        q.have = fnOf(c.x, p.black, l);
        for (int i = 0; i < 50; ++i) {
            const int fn = q.fn[(size_t) i] = fnAt(i);
            if (fn == NONE) continue;
            bool given = false;
            for (int b = 0; b < (l ? 13 : 11); ++b) given = given || (fn != OWN && fnOf(c.x, b, l) == fn);
            q.lit[(size_t) i] = (uint8_t) ((fn == OWN ? q.have < 0 : q.have == fn) ? 2 : given ? 1 : 0) | (uint8_t) (c.x.heard(fn) && (given || trying == fn) ? 4 : 0);
        }
        if (! (q == s)) { s = q; repaint(); }
    }
    void paint(juce::Graphics& g) override
    {
        painted(*this);
        g.fillAll(col(Role::well));
        const float rh = ((float) getHeight() - 2.0f) / 5.0f, w0 = fw(), cw = ((float) getWidth() - w0 - 2.0f) / 10.0f;
        const auto& v = c.x.page[0];
        for (int r = 0; r < 5;) {        // (a family: the rows it has one after the other)
            const auto n = juce::String::fromUTF8(v.fam[r]).trim();
            int e = r + 1;
            while (e < 5 && (v.fam[e][0] == 0 || n == juce::String::fromUTF8(v.fam[e]).trim())) ++e;
            const float y0 = std::round(2.0f + (float) r * rh), y1 = std::round(2.0f + (float) e * rh) - 3.0f;
            box(g, at(2.0f, y0, w0 - 6.0f, y1 - y0), Role::panel);
            g.setColour(col(Role::rail));
            g.fillRect(2.0f, y0, 3.0f, y1 - y0);
            text(g, n == "BRK" ? juce::String("BREAK") : n == "DRM" ? juce::String("DRUMS") : n, at(8.0f, y0, w0 - 12.0f, y1 - y0), 14.0f, Bold, Role::ink);
            r = e;
        }
        const float z = p.small ? 13.0f : 14.0f;
        for (int i = 0; i < 50; ++i) {
            const int fn = s.fn[(size_t) i], lit = s.lit[(size_t) i] & 3;
            if (fn == NONE) continue;
            const auto b = cell(i).toFloat();
            const bool hot = i == under && lit != 2;
            box(g, b, lit == 2 ? Role::accent : hot ? Role::raised : lit ? Role::held : Role::card, lit == 2 ? Role::accent : lit || hot ? Role::heldLine : Role::line);
            const auto ink = lit == 2 ? Role::onAccent : lit || hot ? Role::ink : Role::mid;
            const auto nm = nameOf(fn);
            const int cut = nm.indexOfChar(' ');
            if (b.getHeight() < 24.0f) text(g, fit({ nm, nm.replace("BREAK", "BRK") }, b.getWidth() - 7.0f, z, Bold), b.withTrimmedLeft(5.0f).withTrimmedBottom(1.0f), z, Bold, ink);
            else if (cut > 0 && width(nm, z, Bold) + 8.0f > b.getWidth()) {
                const float ch = b.getHeight(), lh = ch < 29.0f ? 12.0f : ch > 38.0f ? 18.0f : 15.0f, m = std::round(b.getCentreY());
                text(g, nm.substring(0, cut), at(b.getX() + 6.0f, m - lh, b.getWidth() - 7.0f, lh), ch < 24.0f ? 13.0f : z, Bold, ink);
                text(g, nm.substring(cut + 1), at(b.getX() + 6.0f, m, b.getWidth() - 7.0f, lh), ch < 24.0f ? 13.0f : z, Bold, ink);
            } else text(g, nm, b.withTrimmedLeft(6.0f).withTrimmedBottom(1.0f), z, Bold, ink);
            if (s.lit[(size_t) i] & 4) { g.setColour(col(lit == 2 ? Role::onAccent : Role::accent)); g.fillRect(b.getX() + 2.0f, b.getBottom() - 3.0f, b.getWidth() - 4.0f, 2.0f); }
        }
        if (ringed() && under >= 0) ring(g, cell(under).toFloat());
        // the two lines of words, in the corner no function takes
        const float in = s.fn[37] == NONE ? 7.0f : 8.0f, a = std::round(w0 + in * cw) + 6.0f, y = std::round(2.0f + 3.0f * rh) + 3.0f, ww = (10.0f - in) * cw - 10.0f;   // (MY KEYS takes the first)
        text(g, fit({ "CLICK ONE, OR DRAG IT ONTO ANY KEY", "CLICK, OR DRAG ONTO A KEY", "CLICK, OR DRAG" }, ww, 14.0f), at(a, y, ww, rh - 6.0f), 14.0f, Semi, Role::mid);
        if (p.lay == 0) text(g, "SHADED: ON A KEY ALREADY", at(a, y + rh, ww, rh - 6.0f), 13.0f, Medium, Role::dim);
    }
};

// ================ the fifteen rhythms of a bank, by hand
class KeysPage::Editor : public Touch
{
public:
    explicit Editor(KeysPage& pp) : Touch(pp.c), p(pp) { setName("rhythms"); }
    KeysPage& p;
    int underKey = -1, underStep = -1, lastStep = -1, lastKey = -1, wait = -1;
    bool puts = false;
    juce::Rectangle<int> row(int k) const
    {
        const float w = ((float) getWidth() - 4.0f) / 3.0f, h = ((float) getHeight() - 2.0f) / 5.0f;
        const int x0 = juce::roundToInt(2.0f + (float) (k / 5) * w), y0 = juce::roundToInt(2.0f + (float) (k % 5) * h);
        return { x0, y0, juce::roundToInt(2.0f + (float) (k / 5 + 1) * w) - x0 - 4, juce::roundToInt(2.0f + (float) (k % 5 + 1) * h) - y0 - 3 };
    }
    float sw(juce::Rectangle<int> r) const { return std::floor(((float) r.getWidth() - 26.0f - 24.0f - 58.0f - 6.0f) / 16.0f); }   // (its number, its triplets, its name)
    juce::Rectangle<int> step(int k, int s) const
    {
        const auto r = row(k);
        const float w = sw(r);
        return juce::Rectangle<float>((float) r.getX() + 26.0f + (float) s * w + (float) (s / 4) * 2.0f, (float) r.getY() + 3.0f, w - 1.0f, (float) r.getHeight() - 6.0f).getSmallestIntegerContainer();
    }
    juce::Rectangle<int> tri(int k) const { const auto r = row(k); return { step(k, 15).getRight() + 4, r.getY() + 2, 20, r.getHeight() - 4 }; }
    int keyAtPos(juce::Point<int> q) const { for (int k = 0; k < 15; ++k) if (row(k).contains(q)) return k; return -1; }
    int stepAtPos(int k, juce::Point<int> q) const { if (k < 0) return -1; for (int s = 0; s < 16; ++s) if (step(k, s).expanded(1, 3).contains(q)) return s; return tri(k).contains(q) ? 16 : -1; }
    bool fixed() const { return c.x.kkeys.bank == 0; }
    void hover(juce::Point<int> q)
    {
        const int k = keyAtPos(q), s = stepAtPos(k, q);
        if (k != underKey || s != underStep) { underKey = k, underStep = s; repaint(); tell(); }
    }
    void mouseMove(const juce::MouseEvent& e) override { hover(e.getPosition()); }
    void mouseExit(const juce::MouseEvent& e) override { underKey = underStep = -1; Touch::mouseExit(e); }
    bool pulls() const override { return true; }
    void write(int k, int s, bool on)
    {
        if ((c.x.kkeys.m[k] >> s & 1) == (on ? 1 : 0) && ! (c.x.kkeys.tri >> k & 1)) return;
        c.proc.hand("KICK KEY " + juce::String(k + 1), [k, s, on](Core& co) {
            lb_kkeys_t q;
            co.kkeys(&q);
            if (q.tri >> k & 1 && ! co.kkeysDo(2, k, 0)) return false;
            co.kkeys(&q);
            return (q.m[k] >> s & 1) == (on ? 1 : 0) || co.kkeysDo(0, k, s) != 0;
        });
    }
    void mouseDown(const juce::MouseEvent& e) override
    {
        hover(e.getPosition());
        lastKey = underKey, lastStep = -1;
        Touch::mouseDown(e);
        if (! down || underKey < 0) return;
        c.go.take({ Hand::Keys, keyNo(false, underKey), 0, {} });
        p.setKey(p.black, underKey, p.lay);
        if (underStep < 0) return;
        if (fixed()) { ask(); lastKey = -1; return; }
        const int k = underKey;
        if (underStep == 16) { const int on = c.x.kkeys.tri >> k & 1 ? 0 : 1; c.proc.hand("KICK KEY " + juce::String(k + 1) + ", TRIPLETS", [k, on](Core& co) { return co.kkeysDo(2, k, on) != 0; }); lastKey = -1; return; }
        puts = ! (c.x.kkeys.m[k] >> underStep & 1) || (c.x.kkeys.tri >> k & 1) != 0;
        write(k, lastStep = underStep, puts);
    }
    void pull(const juce::MouseEvent& e) override
    {
        if (lastKey < 0 || lastStep < 0) return;
        for (int s = 0; s < 16; ++s) { const auto b = step(lastKey, s); if (e.x >= b.getX() && e.x < b.getRight() + 1 && s != lastStep) { write(lastKey, lastStep = s, puts); return; } }
    }
    void letGo(const juce::MouseEvent&) override { lastKey = lastStep = -1; }
    void click(const juce::MouseEvent&) override {}
    void ask()
    {
        auto* cc = &c;
        const juce::Component::SafePointer<Editor> me(this);
        c.go.ask(*this, "BASE STAYS AS IT IS", "The FM-1's own fifteen rhythms can't be written over. Banks 1 to 4 are yours.", { "GO TO BANK 1", "NO" }, [cc, me](int a) { if (a == 0) cc->proc.hand("KICK KEYS, BANK 1", [](Core& k) { return k.kkeysDo(3, 1, 0) != 0; }); });
    }
    void twice(const juce::MouseEvent& e) override
    {
        const int k = keyAtPos(e.getPosition());
        if (k < 0 || stepAtPos(k, e.getPosition()) >= 0 || fixed()) return;
        c.proc.hand("KICK KEY " + juce::String(k + 1) + " AS IT CAME", [k](Core& co) { return co.kkeysDo(5, k, 0) != 0; });
    }
    // held by the right button: that key plays, the white keys made to if they did something else
    void right(const juce::MouseEvent&) override
    {
        if (underKey < 0) return;
        if (p.job->now() == WhiteJob::KickKeys) { p.play.down(keyNo(false, underKey)); return; }
        wait = underKey;
        p.job->go(WhiteJob::KickKeys);
    }
    void mouseUp(const juce::MouseEvent& e) override { wait = -1; p.play.up(); Touch::mouseUp(e); }
    void show()
    {
        if (wait >= 0 && p.job->now() == WhiteJob::KickKeys) p.play.down(keyNo(false, std::exchange(wait, -1)));
        struct See { lb_kkeys_t k; int white; int step; };
        static_assert(std::is_trivially_copyable_v<See>);
        See q;
        std::memset(&q, 0, sizeof q);
        q.k = c.x.kkeys, q.white = p.white, q.step = c.x.kkeys.held >= 0 && c.x.beat.playing ? c.x.beat.bar16 : -1;
        if (std::memcmp(&q, last.getData(), sizeof q) != 0) { std::memcpy(last.getData(), &q, sizeof q); repaint(); tell(); }
    }
    juce::HeapBlock<char> last { sizeof(lb_kkeys_t) + 64, true };
    Help helpNow() override
    {
        if (underKey < 0) return { "KICK KEYS", "Fifteen rhythms of kicks, one a white key. Click its steps.", {}, { "RIGHT CLICK, HELD", "PLAY IT" }, {} };
        Help h { "WHITE KEY " + juce::String(underKey + 1), {}, juce::String::fromUTF8(c.x.kkeys.name[underKey]).trim(), { "RIGHT CLICK, HELD", "PLAY IT" }, {} };
        h.sentence = fixed() ? "The FM-1's own rhythm: to write one, take bank 1 to 4." : underStep == 16 ? "Eighth triplets in place of its steps." : underStep >= 0 ? "Click or drag: its kicks, over one bar." : "Double click its name: as it came.";
        return h;
    }
    juce::AccessibilityRole role() const override { return juce::AccessibilityRole::group; }
    void paint(juce::Graphics& g) override
    {
        painted(*this);
        g.fillAll(col(Role::well));
        const auto& q = c.x.kkeys;
        const bool fx = fixed();
        for (int k = 0; k < 15; ++k) {
            const auto r = row(k);
            const bool hand = k == p.white, held = q.held == k || q.latched == k, tr = q.tri >> k & 1;
            box(g, f(r), k == underKey ? Role::field : Role::card, hand ? Role::accent : Role::N, 3.0f, hand ? 2.0f : 1.0f);
            text(g, juce::String(k + 1), at((float) r.getX() + 5.0f, (float) r.getY(), 20.0f, (float) r.getHeight()), 14.0f, Bold, held ? Role::accent : Role::ink);
            const auto on = fx ? mix(col(Role::panel), col(Role::kick), 0.78f) : col(Role::kick);
            if (tr) {
                const auto a = step(k, 0).toFloat(), b = step(k, 15).toFloat();
                const float w = (b.getRight() - a.getX()) / 12.0f;
                for (int s = 0; s < 12; ++s) { g.setColour(on); g.fillRect(std::round(a.getX() + (float) s * w), a.getY(), std::floor(w) - 1.0f, a.getHeight()); }
            } else
                for (int s = 0; s < 16; ++s) {
                    const bool hit = q.m[k] >> s & 1, over1 = k == underKey && s == underStep;
                    auto cc = hit ? on : col(s % 8 < 4 ? Role::raised : Role::field);
                    if (over1) cc = mix(cc, col(Role::ink), 0.3f);
                    g.setColour(cc);
                    g.fillRect(step(k, s));
                }
            const auto t = tri(k).toFloat();
            text(g, "T", t, 13.0f, Bold, tr ? onto(col(Role::kick), col(Role::held)) : col(k == underKey && underStep == 16 ? Role::ink : Role::dim), MID);
            const float nx = t.getRight() + 3.0f, nw = (float) r.getRight() - nx - 4.0f;
            auto nm = juce::String::fromUTF8(q.name[k]).trim();
            if (width(nm, 13.0f, Semi) > nw) nm = nm.contains("FILL") ? juce::String("4/4 FILL") : juce::String(juce::BigInteger((int) q.m[k]).countNumberOfSetBits()) + " KICKS";
            if (width(nm, 13.0f, Semi) <= nw) text(g, nm, at(nx, (float) r.getY(), nw, (float) r.getHeight()), 13.0f, Semi, hand ? Role::ink : Role::mid, RIGHT);
        }
        if (ringed()) ring(g, getLocalBounds().toFloat());
    }
};

// a column's title that opens something
class KeysPage::Title : public Touch
{
public:
    Title(Ctx& cc, std::function<void()> a) : Touch(cc) { onClick = std::move(a); setName("title"); }
    juce::String t;
    float size = 14.0f;
    void set(const juce::String& s, const Help& h) { if (s != t) { t = s; repaint(); } help = h; }
    void paint(juce::Graphics& g) override
    {
        painted(*this);
        const auto r = getLocalBounds().toFloat();
        text(g, t, r, size, Bold, Role::ink);
        icon(g, Icon::right, at(r.getRight() - 9.0f, r.getCentreY() - 5.0f, 8.0f, 10.0f), col(over ? Role::ink : Role::dim));
        if (ringed()) ring(g, r);
    }
};

// ================ the page
KeysPage::KeysPage(Ctx& cc) : c(cc), job(WhiteJob::of(cc.x)), play(cc), board(cc, *this, P::PcKKeys | P::PcWave | P::PcKey | P::PcFns | P::PcView | P::PcView << 1 | P::PcView << 6)
{
    setName("keys' page");
    table = std::make_unique<Table>(*this);
    editor = std::make_unique<Editor>(*this);
    addAndMakeVisible(*table);
    addChildComponent(*editor);
    const auto put = [this](const juce::String& n, juce::Component& k) { names.emplace_back(n, &k); };
    // the head
    fnB = &board.add<Button>("FUNCTIONS", [this] { show(Functions); });
    fnB->help = { "FUNCTIONS", "What each black key does, and its settings.", {}, {}, {} };
    kkB = &board.add<Button>("RHYTHMS", [this] { show(Rhythms); });
    kkB->help = { "RHYTHMS", "The KICK KEYS: the rhythm of kicks each white key brings, to write.", {}, {}, {} };
    put("FUNCTIONS", *fnB), put("RHYTHMS", *kkB);
    static const char* const SHORT[4] = { "ALONE", "+ SEL", "+ REC", "+ BOTH" };
    static const char* const SAYS[4] = { "What the key does when it is pressed alone.", "What it does while SEL is held.", "What it does while REC is held.", "What it does while SEL and REC are held together." };
    for (int i = 0; i < 4; ++i) {
        layerB[i] = &board.add<Button>(layerName(i), [this, i] { c.go.take({ Hand::Keys, black < 11 ? keyNo(true, black) : keyNo(true, 0), i, {} }); setKey(black, white, i); });
        layerB[i]->words.add(SHORT[i]);
        layerB[i]->help = { layerName(i), SAYS[i], {}, {}, {} };
        put(layerName(i), *layerB[i]);
    }
    layout = &board.add<Pick>(knob(c, keyAd(0, 0), 0), Pick::Boxed);
    put("LAYOUT", *layout);
    for (int i = 0; i < 2; ++i) {
        octB[i] = &board.add<Button>(i ? "OCT+" : "OCT-", [this, i] { setKey(11 + i, white, juce::jmax(1, lay)); });
        octB[i]->help = { i ? "OCT+" : "OCT-", "The FM-1's own button can do something too while SEL or REC is held.", {}, {}, {} };
        put(i ? "OCT+" : "OCT-", *octB[i]);
    }
    // KICK KEYS, what they do to the pattern's kicks
    for (int i = 0; i < 6; ++i) { modeB[i] = &board.add<Button>("", [this, i] { setMode(i); }); modeB[i]->size = 13.0f; put("MODE " + juce::String(i), *modeB[i]); }
    latchB = &board.add<Button>("LATCH", [this] { const int on = c.x.kkeys.lat ? 0 : 1; c.proc.hand("KICK KEYS, LATCH", [on](Core& k) { return k.kkeysDo(6, on, 0) != 0; }); });
    latchB->size = 13.0f;
    latchB->help = { "LATCH", "A rhythm goes on once its key is let go. The same key ends it.", {}, {}, {} };
    put("LATCH", *latchB);
    // ---- the sheet
    for (int b = 0; b < 2; ++b)
        for (int k = 0; k < 4; ++k) {
            const auto v = std::make_shared<KeyKnob>(c, b == 1, k, [this, b] { return b ? black : white; });
            keyLine[b][k] = &board.add<Line>(v);
            keyPick[b][k] = &board.add<Pick>(v);
            col_[b ? ColKey : ColSlice].rows.push_back(keyLine[b][k]);   // (a number is a line, words a list: look())
            put((b ? "BLACK " : "WHITE ") + juce::String(k), *keyLine[b][k]);
            put((b ? "BLACK " : "WHITE ") + juce::String(k), *keyPick[b][k]);
        }
    col_[ColKey].w = 1.25f, col_[ColKey].pic = [this](juce::Graphics& g, R r) { picture(g, r); };
    col_[ColSlice].w = 1.25f, col_[ColSlice].pic = [this](juce::Graphics& g, R r) { g.setColour(col(Role::well)); g.fillRect(r); slicePicture(g, r.reduced(2.0f), c.x, white); };
    rolls = &board.add<Pick>(knob(c, keyAd(0, 0), 3));
    put("ROLLS", *rolls);
    col_[ColRoll].title = "A ROLL TAKES", col_[ColRoll].w = 1.15f, col_[ColRoll].rows = { rolls };
    col_[ColRoll].pic = [this](juce::Graphics& g, R r) {
        if (const auto* a = rolls->v->address(); a != nullptr && lay == 1 && chooses(title()) && a->c == black) {   // (ARP's effect, the note: in words)
            words(g, r, title() == "ARP" ? arpSays(c.x.val(*a, 3)) : fnSentence("NOTE"));
            return;
        }
        const auto* ra = rolls->v->address();
        const auto t = ra != nullptr ? c.x.val(*ra, 3) : juce::String();
        const bool k = t.contains("KICK") || t == "ALL", b = t.contains("BR") || t == "ALL", d = t.contains("DRUMS") || t == "ALL";
        std::vector<Role> w;
        if (k) w.push_back(Role::kick);
        if (d) w.push_back(Role::snare);
        if (b) w.push_back(Role::brk);
        for (int i = 0; i < 8 && ! w.empty(); ++i) { g.setColour(col(w[(size_t) i % w.size()])); const float s = r.getWidth() / 8.0f; g.fillRect(std::round(r.getX() + (float) i * s), r.getY() + 4.0f, std::round(s) - 3.0f, r.getHeight() - 10.0f); }
    };
    auto& arpD = board.add<Dial>(knob(c, ARPFX, 0));
    col_[ColArp].w = 1.05f, col_[ColArp].dial = &arpD;
    put("ARP AMOUNT", arpD);
    for (int k = 1; k < 4; ++k) { auto& q = board.add<Pick>(knob(c, ARPFX, k)); col_[ColArp].rows.push_back(&q); put("ARP " + juce::String(k), q); }
    const auto bankO = own("BANK", { "BASE", "1", "2", "3", "4" }, [this] { return juce::jlimit(0, 4, c.x.kkeys.bank); }, [this](int b) { c.proc.hand("KICK KEYS, BANK", [b](Core& k) { return k.kkeysDo(3, b, 0) != 0; }); });
    bankO->says = "Fifteen rhythms of the FM-1's own, or one of your four times fifteen.";
    auto& bank = board.add<Pick>(bankO);
    put("BANK", bank);
    auto& kicks = board.add<Pick>(own("KICKS", { "" }, [] { return 0; }, [](int) {}));
    struct Its : Own { std::function<juce::String()> t; juce::String text() override { return t(); } float at() override { return -1.0f; } };
    const auto its = std::make_shared<Its>();
    its->called = "KICKS", its->values = { "" }, its->get = [] { return 0; }, its->to = [](int) {}, its->says = "The steps of the bar where this key puts a kick.";
    its->t = [this] { const auto n = juce::String::fromUTF8(c.x.kkeys.name[white]).trim(); return width(n, 15.0f, Bold) < 74.0f ? n : juce::String(juce::BigInteger((int) c.x.kkeys.m[juce::jmin(14, white)]).countNumberOfSetBits()); };
    kicks.turns(its);
    kicks.open = [this](Pick&) { show(Rhythms); };
    put("KICKS", kicks);
    col_[ColKicks].w = 1.15f, col_[ColKicks].rows = { &bank, &kicks };
    col_[ColKicks].pic = [this](juce::Graphics& g, R r) { const auto& k = c.x.kkeys; rhythmPicture(g, r.withTrimmedTop(4.0f).withTrimmedBottom(6.0f), white < 15 ? k.m[white] : 1u, white < 15 && (k.tri >> white & 1) != 0, col(Role::kick), col(Role::rail), 3.0f, 14.0f); };
    // key 16, one kick by hand: when, again and again, how high
    static const char* const K16[3] = { "TIMING", "REPEAT", "PITCH" };
    for (int k = 0; k < 3; ++k) {
        struct Key16 : Value {
            Ctx& c; int k; juce::StringArray l;
            Key16(Ctx& cc, int kk) : c(cc), k(kk) {}
            juce::String name() override { return K16[k]; }
            juce::String text() override { return juce::String::fromUTF8(c.x.kkeys.k16[k][1]).trim(); }
            float at() override { return l.size() > 6 && index() >= 0 ? (float) index() / (float) (l.size() - 1) : -1.0f; }
            const juce::StringArray* list() override
            {
                if (l.isEmpty()) c.proc.silent(false, [&](Core& co) {
                    const auto val = [&] { lb_kkeys_t q; co.kkeys(&q); return juce::String::fromUTF8(q.k16[k][1]).trim(); };
                    for (int n = 0; n < 100; ++n) { const auto b = val(); co.kkeysDo(7, k, -1); if (val() == b) break; }
                    l.add(val());
                    for (int n = 0; n < 100; ++n) { co.kkeysDo(7, k, 1); if (const auto a = val(); a == l[l.size() - 1] || a == l[0]) break; else l.add(a); }
                });
                return &l;
            }
            int index() override { return l.indexOf(text()); }
            juce::String sentence() override { return k == 0 ? "When key 16's kick falls: at once, or on the next step in time." : k == 1 ? "Key 16 held: its kick again and again, in time." : "How high key 16's kick is, in semitones."; }
            void begin() override { ++c.proc.handsOn; c.proc.editName("KEY 16, " + name()); }
            void end() override { --c.proc.handsOn; }
            void set(int i) override { list(); const int d = i - index(); if (d != 0 && index() >= 0) c.proc.hand("KEY 16, " + name(), [this, d](Core& co) { for (int n = 0; n < std::abs(d); ++n) co.kkeysDo(7, k, d > 0 ? 1 : -1); return true; }), c.x.reread(P::PcKKeys); }
            void put(float p) override { list(); set(juce::roundToInt(p * (float) (l.size() - 1))); }
            void step(int n) override { list(); set(juce::jlimit(0, juce::jmax(0, l.size() - 1), index() + n)); }
            bool concerns(const XModel::Moved& m) override { return m.has(P::PcKKeys); }
        };
        auto& q = board.add<Pick>(std::make_shared<Key16>(c, k));
        col_[ColK16].rows.push_back(&q);
        put(juce::String("16 ") + K16[k], q);
    }
    col_[ColK16].title = "KEY 16", col_[ColK16].w = 1.05f;
    col_[ColK16].pic = [](juce::Graphics& g, R r) { rhythmPicture(g, r.withTrimmedTop(4.0f).withTrimmedBottom(6.0f), 1u, false, col(Role::kick), col(Role::rail), 3.0f, 14.0f); };
    for (int k = 0; k < 4; ++k) {
        auto& d = board.add<Dial>(knob(c, HOME, k));
        d.part = "K" + juce::String(k + 1);
        auto& q = col_[ColK1 + k];
        q.title = "K" + juce::String(k + 1), q.dial = &d, q.w = k == 3 ? 1.1f : 1.0f;
        put(q.title, d);
    }
    // the titles that open
    const auto open = [this](int co, std::function<void()> a) { titles.push_back(std::make_unique<Title>(c, std::move(a))); addAndMakeVisible(*titles.back()); col_[co].opens = titles.back().get(); };
    open(ColKicks, [this] { show(Rhythms); });
    names.emplace_back("KICKS TITLE", titles.back().get());
    board.told = [this](const XModel::Moved& m) { told(m); };
    handMoved();
    look();
}
KeysPage::~KeysPage() { if (isVisible()) c.proc.keyKnobsWant(-1, 0); }
juce::Component* KeysPage::named(const juce::String& n) const
{
    if (n == "TABLE") return table.get();
    if (n == "EDITOR") return editor.get();
    juce::Component* any = nullptr;      // (a line and a list may have one name: the one shown)
    for (auto& q : names) if (q.first == n) { if (q.second->isVisible()) return q.second; any = q.second; }
    return any;
}
juce::Rectangle<int> KeysPage::cellOf(int fn) const { for (int i = 0; i < 50; ++i) if (table->fnAt(i) == fn && fn != Table::NONE) return table->cell(i) + table->getPosition(); return {}; }
juce::Rectangle<int> KeysPage::stepOf(int k, int s) const { return (s < 0 ? editor->row(k) : s > 15 ? editor->tri(k) : editor->step(k, s)) + editor->getPosition(); }
bool KeysPage::ownChoice() const
{
    const int f = lay < 3 ? fnOf(c.x, black, lay) : -1;
    return black < 11 && f >= 0 && ((lay == 1 && chooses(fnName(c.x, f))) || drumsToo(fnName(c.x, f)));
}
int KeysPage::rollKey() const
{
    if (ownChoice()) return black;
    if (black < 11 && lay == 0 && rollFn(fnOf(c.x, black, 0))) return black;
    for (int b = 0; b < 11; ++b) if (rollFn(fnOf(c.x, b, 0))) return b;
    return -1;
}
void KeysPage::handMoved()
{
    const auto h = c.go.hand();
    if (h.kind != Hand::Keys) return;
    const auto k = keyAt(h.n);
    if (k.black) { view = Functions; setKey(k.i, white, h.sub); } else { view = Rhythms; setKey(black, k.i, lay); }
}
void KeysPage::show(View v)
{
    if (v == view && ! (v == Functions && ! keyAt(c.go.hand().n).black)) return;
    view = v;
    c.go.take({ Hand::Keys, v == Functions ? keyNo(true, juce::jmin(10, black)) : keyNo(false, white), v == Functions ? lay : 0, {} });
    look();
}
void KeysPage::setKey(int b, int w, int l)
{
    if (l == 0 && b > 10) b = 0;
    black = b, white = w, lay = juce::jlimit(0, juce::jmax(3, c.x.page[0].bk_rows) - 1, l);
    look();
}
void KeysPage::setMode(int m)
{
    // (OFF: the white keys play the slices again, as on the machine's PERFORM; the way chosen before is kept)
    if (m == 0) { job->go(WhiteJob::Slices); look(); return; }
    if (c.x.kkeys.mode != m) c.proc.hand("KICK KEYS: " + juce::String::fromUTF8(c.x.kkeys.modename[juce::jlimit(0, 5, m)]), [m](Core& k) { return k.kkeysDo(4, m, 0) != 0; });
    job->go(WhiteJob::KickKeys);
    look();
}
juce::String KeysPage::title() const
{
    if (view == Rhythms) {
        const auto n = juce::String::fromUTF8(c.x.kkeys.name[white]).trim();
        return white == 15 ? juce::String("THE KICK, ONCE") : n.isNotEmpty() && n.containsOnly("0123456789 ") ? "KICKS ON " + n : n;
    }
    const int fn = fnOf(c.x, black, lay);
    return fn < 0 ? juce::String("ITS OWN") : fnName(c.x, fn);
}
void KeysPage::told(const XModel::Moved& m)
{
    job->seen();
    if (m.has(P::PcView))
        for (int l = 0; l < Layers; ++l) for (int b = 0; b < 13; ++b) {
            const auto n = fnOf(c.x, b, l) < 0 ? juce::String("ITS OWN") : fnName(c.x, fnOf(c.x, b, l));
            if (c.x.page[0].nf == 0 || n == had[l][b]) continue;
            if (had[l][b].isNotEmpty() && ! m.all) was[l][b] = had[l][b];
            had[l][b] = n;
        }
    look();
    // (what isn't a setting of an address: said again here)
    if (m.has(P::PcKey) && view == Functions && title() == "ARP") repaint(col_[ColKey].r);
    if (m.has(P::PcKey)) for (int b = 0; b < 2; ++b) for (int k = 0; k < 4; ++k) for (Control* q : { keyLine[b][k], keyPick[b][k] }) if (q->isVisible()) q->refresh(), q->tell();
    if (m.has(P::PcKKeys)) for (int co : { ColKicks, ColK16 }) for (auto* q : col_[co].rows) static_cast<Control*>(q)->refresh();
    if (m.has(P::PcWave)) repaint(0, sheetY, getWidth(), getHeight() - sheetY);
    if (m.settings) for (int k = 0; k < 4; ++k) if (m.knob(HOME, k)) repaint(col_[ColK1 + k].r);
}
void KeysPage::look()
{
    const auto& x = c.x;
    const bool fn = view == Functions, deep = lay > 0;
    c.proc.keyKnobsWant(fn ? 1 : 0, fn ? juce::jmin(10, black) : white);
    fnB->on(fn), kkB->on(! fn);
    const int rows = juce::jmax(3, x.page[0].bk_rows);
    bool lay2 = false;
    const auto vis = [&](juce::Component& k, bool b) { if (k.isVisible() != b) { k.setVisible(b); lay2 = true; } };
    vis(*table, fn), vis(*editor, ! fn);
    for (int i = 0; i < 4; ++i) { vis(*layerB[i], fn && i < rows); layerB[i]->on(i == lay); }
    vis(*layout, fn);
    for (int i = 0; i < 2; ++i) { vis(*octB[i], fn && deep); octB[i]->on(black == 11 + i); }
    const auto& k = x.kkeys;
    const bool kicks = job->shown() == WhiteJob::KickKeys;
    static const std::map<juce::String, std::pair<const char*, const char*>> MODES {
        { "OFF", { "THE WHITE KEYS PLAY THE SLICES", "The white keys play the break's slices." } },
        { "REPLACE", { "THE KEY'S KICKS, NOT THE PATTERN'S", "The key's rhythm in place of the pattern's kicks." } },
        { "R KILL", { "THE SAME, AND KICKS OFF SILENCES THEM", "As REPLACE; the black key KICKS OFF silences the key's rhythm too." } },
        { "ADD", { "ON TOP OF THE PATTERN'S KICKS", "The key's rhythm on top of the pattern's kicks." } },
        { "KEYS ONLY", { "NO KICK BUT THE KEYS'", "The pattern's kicks are out: the keys alone bring some." } },
        { "CHAIN", { "UP TO FOUR KEYS, A BAR EACH", "Press up to four keys, one after the other: a bar each, round and round. The same key again leaves." } } };
    for (int i = 0; i < 6; ++i) {
        const auto n = i < k.nmode ? juce::String::fromUTF8(k.modename[i]) : juce::String();
        vis(*modeB[i], n.isNotEmpty());
        if (n.isEmpty()) continue;
        if (modeB[i]->words[0] != n) lay2 = true;
        modeB[i]->set(n);
        modeB[i]->on(i == (kicks ? k.mode : 0));
        if (const auto q = MODES.find(n); q != MODES.end()) modeB[i]->help = { "KICK KEYS, " + n, q->second.second, {}, {}, {} };
    }
    latchB->on(k.lat != 0);
    juce::String s;
    if (k.nmode > 0) if (const auto q = MODES.find(juce::String::fromUTF8(k.modename[kicks ? juce::jlimit(0, 5, k.mode) : 0])); q != MODES.end()) s = q->second.first;
    if (kicks && k.chn > 0 && s.startsWith("UP TO")) { s = "KEYS "; for (int i = 0; i < juce::jmin(4, k.chn); ++i) s += (i ? ", THEN " : "") + juce::String(k.chain[i] + 1); }
    // ---- the columns
    const int rk = rollKey();
    const bool one = ownChoice();   // (alone, they are among its settings)
    const auto ra = keyAd(one ? lay : 0, juce::jmax(0, rk));
    if (rk >= 0 && (rolls->v->address() == nullptr || ! (XModel::adKey(*rolls->v->address()) == XModel::adKey(ra)))) rolls->turns(knob(c, ra, 3)), board.fresh();
    const auto shown = [&](int co, bool b) { if (col_[co].shown != b) { col_[co].shown = b; lay2 = true; } };
    shown(ColKey, fn), shown(ColSlice, ! fn && ! kicks), shown(ColRoll, fn && rk >= 0 && (! small || one)), shown(ColArp, fn), shown(ColK16, ! fn);
    const auto t1 = (black > 10 ? keyName(black) : "KEY " + juce::String(black + 1)) + " " + title();
    const auto t2 = job->shown() == WhiteJob::Effects ? "ARP: " + juce::String::fromUTF8(x.page[1].ar_name[white]).trim() : "SLICE " + juce::String(white + 1);
    const auto t3 = "ARP: " + juce::String::fromUTF8(x.page[1].ar_name[juce::jlimit(0, 15, x.page[1].ar_last)]).trim();
    const auto t4 = "KEY " + juce::String(white + 1) + ", KICKS";
    bool words = false;
    const auto put = [&](int co, const juce::String& t) { if (col_[co].title != t) { col_[co].title = t; words = true; } };
    put(ColKey, t1), put(ColSlice, t2), put(ColArp, t3), put(ColRoll, ! one ? juce::String("A ROLL TAKES") : drumsToo(title()) ? title() + " TAKES" : "KEY " + juce::String(black + 1) + (title() == "ARP" ? " HOLDS" : " PLAYS")), put(ColKicks, t4);
    // a key's settings are the machine's only where it has the function alone: elsewhere they are said to be
    for (int b = 0; b < 2; ++b) {
        const bool here = (b == 1) == fn && (b == 0 || (lay == 0 && black < 11));
        for (int i = 0; i < 4; ++i) {
            const bool have = here && x.key.name[i][0] != 0 && (b == 1 ? juce::String::fromUTF8(x.key.fn) == title() : juce::String::fromUTF8(x.key.fn) == "KEY " + juce::String(white + 1));
            const auto val = juce::String::fromUTF8(x.key.val[i]);
            const bool num = XModel::read(val).ok && ! val.containsAnyOf("/");
            vis(*keyLine[b][i], have && num), vis(*keyPick[b][i], have && ! num);
        }
    }
    const auto h1 = (black > 10 ? keyName(black) : view == Rhythms ? "KEY " + juce::String(white + 1) : "KEY " + juce::String(black + 1));
    const auto kb = keySays(fn ? (black < 11 ? keyNo(true, black) : -1) : keyNo(false, white));
    juce::String said = kb.isEmpty() ? juce::String() : "THE COMPUTER'S " + kb;
    if (fn && was[lay][black].isNotEmpty()) said += (said.isEmpty() ? "" : ". ") + juce::String("WAS ") + was[lay][black];
    if (fn && lay == 2 && x.page[0].nf > 0 && x.page[0].bk_recmode == 0) said = "NOT HEARD YET: THE FM-1'S REC MODE IS RECORD";
    const auto hd = h1 + "\n" + title();
    if (hd != head || said != sayS || s != sayMode) { head = hd, sayS = said, sayMode = s; words = true; }
    if (col_[ColKicks].opens != nullptr) col_[ColKicks].opens->set(t4, { t4, "Its rhythm, to write by hand.", {}, {}, {} });
    if (lay2) resized();
    if (lay2 || whiteAt != white + 100 * black) whiteAt = white + 100 * black, board.fresh();
    if (words || lay2) repaint();
    table->show();
    editor->show();
    if (kkSeen != std::make_pair(white < 15 ? k.m[white] : (uint16_t) 1, (int) (k.tri >> white & 1))) { kkSeen = { white < 15 ? k.m[white] : (uint16_t) 1, (int) (k.tri >> white & 1) }; repaint(col_[ColKicks].r); }
    if (rk >= 0) if (const auto t = c.x.val(ra, 3); t != rollSeen) { rollSeen = t; repaint(col_[ColRoll].r); }
}
void KeysPage::resized()
{
    const int w = getWidth(), h = getHeight();
    const bool tall = h >= 420;
    small = w < 800 || h < 300;
    // (a window high and narrow: a big dial left "HP 5.9KHZ" 30 pixels; 29 Dec 2026)
    hh = tall ? 34 : 28, st = small ? 20 : tall ? 24 : 22, tt = tall ? 24 : 20, dl = small ? 36 : tall && w >= 1000 ? 56 : 42, lnh = tall ? 23 : 20;
    nl = tall ? juce::jlimit(4, 7, (h - hh - 180 - 2 * st - tt - dl - 14) / lnh) : small ? 1 : 4;
    const int sh = tt + dl + 4 + nl * lnh + 4;
    sheetY = h - sh;
    // the head, from the right
    int x = w - 4;
    const int by = 3, bh = hh - 6;
    if (layout->isVisible()) { const int lw = small ? 108 : 158; x -= lw; layout->setBounds(x, by, lw, bh); x -= 6; layout->names = small ? juce::StringArray { "" } : juce::StringArray { "LAYOUT" }; }
    for (int i = 4; --i >= 0;) if (layerB[i]->isVisible()) {
        const int lw = small ? (i == 3 ? 52 : 46) : i == 0 ? 100 : i == 1 ? 66 : i == 2 ? 68 : 76;
        x -= lw; layerB[i]->setBounds(x, by, lw, bh); x -= 2;
        layerB[i]->size = small ? 13.0f : 14.0f;
    }
    if (layerB[0]->isVisible()) x -= 6;
    kkB->setBounds(x -= 74, by, 74, bh);
    fnB->setBounds(x -= 82, by, 80, bh);
    headEnd = x - 8;
    // the functions or the rhythms, then KICK KEYS' line
    const int ky = sheetY - 2 - st, ty = hh;
    table->setBounds(0, ty, w, ky - 4 - ty);
    editor->setBounds(table->getBounds());
    if (octB[0]->isVisible()) { for (int i = 0; i < 2; ++i) octB[i]->setBounds(table->cell(table->own() + 1 + i).translated(0, ty)); }
    const int sw = juce::roundToInt((float) w * (small ? 0.74f : 0.6f));
    float ws = 0.0f; int n = 0;
    for (auto* b : modeB) if (b->isVisible()) ws += width(b->words[0], 13.0f, Bold), ++n;
    const float pad = n > 0 ? ((float) (sw - 78 + 2) - ws) / (float) n : 0.0f;
    float q = 78.0f;
    for (auto* b : modeB) if (b->isVisible()) { const int a = juce::roundToInt(q); q += width(b->words[0], 13.0f, Bold) + pad; b->setBounds(a, ky, juce::roundToInt(q) - a - 2, st); }
    latchB->setBounds(sw + 6, ky, 62, st);
    lay_();
}
void KeysPage::lay_()
{
    col_[ColRoll].shown = view == Functions && rollKey() >= 0 && (! small || ownChoice());
    float sum = 0.0f, a = 0.0f;
    for (auto& k : col_) if (k.shown) sum += k.w;
    const int w = getWidth(), h = getHeight() - sheetY, pw0 = small ? 6 : 8;
    for (int i = 0; i < Cols; ++i) {
        auto& k = col_[i];
        if (! k.shown) { k.r = {}; for (auto* q : k.rows) q->setVisible(false); if (k.dial) k.dial->setVisible(false); if (k.opens) k.opens->setVisible(false); continue; }
        const int x0 = juce::roundToInt(a / sum * (float) w), x1 = juce::roundToInt((a += k.w) / sum * (float) w), px = x0 + pw0, pw = x1 - x0 - 2 * pw0;
        k.r = { x0, sheetY, x1 - x0, h };
        if (k.opens) { k.opens->setVisible(true); k.opens->setBounds(px, sheetY + 2, pw, tt - 2); k.opens->size = tt > 20 ? 16.0f : 14.0f; }
        const int dy = sheetY + tt;
        if (k.dial) { k.dial->setVisible(true); k.dial->setBounds(px - 2, dy, pw + 4, dl); static_cast<Dial*>(k.dial)->size = dl; }
        // (a small window has room for one line under a picture: the settings take the picture's place)
        const bool over = small && k.dial == nullptr;
        int y = over ? dy : dy + dl + 4;
        int most = over ? 3 : nl, n = 0, lh = lnh;
        if (over && (i == ColKey || i == ColSlice)) {   // (four settings: closer, all of them there)
            int have = 0;
            for (int j = 0; j < 4; ++j) have += keyLine[i == ColKey ? 1 : 0][j]->isVisible() || keyPick[i == ColKey ? 1 : 0][j]->isVisible() ? 1 : 0;
            if (have > 3) most = 4, lh = 16;
        }
        for (size_t j = 0; j < k.rows.size(); ++j) {
            const int kn = (int) j;
            std::vector<juce::Component*> both { k.rows[j] };
            if (i == ColKey || i == ColSlice) both.push_back(keyPick[i == ColKey ? 1 : 0][kn]);
            const bool mine = i == ColKey || i == ColSlice;
            bool any = false;
            for (auto* q : both) { if (! mine) q->setVisible(n < most); if (q->isVisible() || ! mine) any = true; q->setBounds(px, y, pw, lh); if (mine && n >= most) q->setBounds(-500, 0, pw, lh); }
            if (any) y += lh, ++n;
        }
    }
}
void KeysPage::picture(juce::Graphics& g, R r) const
{
    const auto n = title();
    if (lay == 0 && black < 11 && fnPicture(g, r, c.x, n)) return;
    words(g, r, lay > 0 && fnOf(c.x, black, lay) < 0 ? juce::String("The same as when it is pressed alone.") : lay == 0 && n == "ARP" ? arpSays(juce::String::fromUTF8(c.x.key.val[0])) : fnSentence(n));
}
void KeysPage::paint(juce::Graphics& g)
{
    painted(*this);
    const float w = (float) getWidth();
    const auto clip = g.getClipBounds();
    if (clip.getY() < hh) {
        panel(g, at(0.0f, 0.0f, w, (float) hh));
        const float z = hh > 30 ? 24.0f : 20.0f;
        const auto a = head.upToFirstOccurrenceOf("\n", false, false), b = head.fromFirstOccurrenceOf("\n", false, false);
        const float end = run(g, at(10.0f, 0.0f, (float) headEnd - 10.0f, (float) hh - 1.0f), { { a, z, Bold, Role::ink, 8.0f }, { b, z, Semi, Role::ink, 14.0f } });
        const float room = (float) headEnd - end - 14.0f;
        juce::StringArray s { sayS, sayS.fromFirstOccurrenceOf(". ", false, false), sayS.replace("THE COMPUTER'S ", "KEY ") };
        s.removeEmptyStrings();
        if (const auto t = s.isEmpty() ? juce::String() : fit(s, room, 14.0f); t.isNotEmpty() && width(t, 14.0f) <= room) text(g, t, at(end + 14.0f, 0.0f, room, (float) hh - 1.0f), 14.0f, Semi, Role::mid);
    }
    const int ky = sheetY - 2 - st;
    if (clip.getBottom() > ky && clip.getY() < sheetY) {
        text(g, "KICK KEYS", at(6.0f, (float) ky, 72.0f, (float) st), 14.0f, Bold, Role::ink);
        const float x = (float) latchB->getRight() + 10.0f;
        if (width(sayMode, 13.0f) < w - x) text(g, sayMode, at(x, (float) ky, w - x, (float) st), 13.0f, Semi, Role::mid);
    }
    if (clip.getBottom() <= sheetY) return;
    panel(g, at(0.0f, (float) sheetY, w, (float) (getHeight() - sheetY)));
    bool first = true;
    for (int i = 0; i < Cols; ++i) {
        const auto& k = col_[i];
        if (! k.shown) continue;
        if (! first) rule(g, (float) k.r.getX(), (float) sheetY + 8.0f, 1.0f, (float) k.r.getHeight() - 16.0f);
        first = false;
        const float px = (float) k.r.getX() + (small ? 6.0f : 8.0f), pw = (float) k.r.getWidth() - (small ? 12.0f : 16.0f), y = (float) sheetY;
        if (k.opens == nullptr) { const float z = tt > 20 ? 16.0f : 14.0f; juce::StringArray t { k.title, k.title.fromFirstOccurrenceOf(" ", false, false).trim() }; if (t[1].isEmpty()) t.remove(1); if (i == ColKey) t.add("KEY " + juce::String(black + 1)); text(g, fit(t, pw, z, Bold), at(px, y + 2.0f, pw, (float) tt - 2.0f), z, Bold, Role::ink); }
        if (k.pic && ! (small && ! k.rows.empty())) k.pic(g, at(px, y + (float) tt, pw, (float) dl));
        if (i >= ColK1) {
            const int n = i - ColK1;
            const float ty = y + (float) (tt + dl) + 4.0f;
            text(g, c.x.name(HOME, n), at(px, ty, pw, (float) lnh - 2.0f), 13.0f, Semi, Role::mid);
            if (nl > 1) text(g, "FIXED ON HOME", at(px, ty + (float) lnh, pw, (float) lnh - 2.0f), 13.0f, Medium, Role::dim);
        }
    }
}
} // namespace win
