// Look.h says what this is
#include "Look.h"
#include "BinaryData.h"
#include <unordered_map>

namespace win
{
std::map<juce::String, int>* paintCount = nullptr;
Eyes* eyes = nullptr;

// ---- colours ----
static float lum(juce::Colour c)
{
    auto f = [](float v) { return v <= 0.04045f ? v / 12.92f : std::pow((v + 0.055f) / 1.055f, 2.4f); };
    return 0.2126f * f(c.getFloatRed()) + 0.7152f * f(c.getFloatGreen()) + 0.0722f * f(c.getFloatBlue());
}
float contrast(juce::Colour a, juce::Colour b)
{
    const float x = lum(a), y = lum(b);
    return (juce::jmax(x, y) + 0.05f) / (juce::jmin(x, y) + 0.05f);
}
juce::Colour mix(juce::Colour a, juce::Colour b, float t)
{
    auto m = [t](juce::uint8 p, juce::uint8 q) { return (juce::uint8) juce::roundToInt((float) p + ((float) q - (float) p) * t); };
    return { m(a.getRed(), b.getRed()), m(a.getGreen(), b.getGreen()), m(a.getBlue(), b.getBlue()) };
}
// taken towards the ink's side (light on a dark ground, dark on paper) until it reads
static juce::Colour readable(juce::Colour c, juce::Colour ground, float least)
{
    const auto to = lum(ground) > 0.18f ? juce::Colours::black : juce::Colours::white;
    const auto c0 = c;
    for (int i = 1; i <= 20 && contrast(c, ground) < least; ++i) c = mix(c0, to, (float) i / 20.0f);
    return c;
}

struct Palette
{
    juce::Colour s[9], c[(size_t) Role::N];
    uint32_t stamp = 0;
    void make(const ui::Skin& k)
    {
        // the drawings' greys, said by the skin's own colours: #131312 #0b0b0a #191816 #1f1e1c #2c2a27 #47443e #958f82 #373531 #34322e, #bfb9ac #9d978b
        auto put = [this](Role r, juce::Colour x) { c[(size_t) r] = x; };
        const auto pan = mix(k.panel, k.panel2, 0.2f);
        put(Role::bg, k.bg);
        put(Role::panel, pan);
        put(Role::well, mix(k.bg, k.panel, 0.25f));
        put(Role::card, mix(k.panel2, k.line, 0.02f));
        put(Role::field, mix(k.panel2, k.ink, 0.028f));
        put(Role::raised, mix(k.panel2, k.ink, 0.09f));
        put(Role::held, mix(k.line, k.ink, 0.14f));
        put(Role::heldLine, mix(k.line, k.ink, 0.56f));
        put(Role::line, mix(k.line, k.ink, 0.055f));
        put(Role::rail, mix(k.line, k.ink, 0.04f));
        const auto ink = readable(k.ink, pan, 9.0f);
        put(Role::ink, ink);
        put(Role::value, readable(mix(ink, k.white, 0.4f), c[(size_t) Role::held], 7.0f));
        // (29 Dec 2026: the palest words, an empty pattern's number, a button that has nothing to do, are read too: 4.5 on a card, 2.8 until then; the
        //  two greys above it keep their distance)
        const auto card = c[(size_t) Role::card];
        put(Role::mid, readable(mix(k.dim, k.ink, 0.56f), card, 7.5f));
        put(Role::dim, readable(mix(k.dim, k.ink, 0.2f), card, 5.8f));
        put(Role::faint, readable(mix(k.line, k.dim, 0.7f), card, 4.5f));
        put(Role::accent, readable(k.accent, pan, 3.0f));
        put(Role::onAccent, win::over(c[(size_t) Role::accent]));
        // the sounds' are the same in every skin, darker on paper until they read
        auto snd = [&](Role r, uint32_t x) { put(r, readable(juce::Colour(x), pan, 4.5f)); };
        snd(Role::kick, 0xffff5848), snd(Role::snare, 0xffffb438), snd(Role::hat, 0xff50ccec), snd(Role::clap, 0xffb87cff);
        snd(Role::perc, 0xffa59f92), snd(Role::fx, 0xff96dc78);
        snd(Role::hit, 0xff6cc4ff), snd(Role::punch, 0xfff5a524), snd(Role::sub, 0xfff0565b), snd(Role::tail, 0xfff0565b), snd(Role::grit, 0xff8fd14f), snd(Role::tok, 0xffc99cff);
        put(Role::brk, ink), put(Role::pitch, ink), put(Role::dirt, ink);
        put(Role::differ, c[(size_t) Role::value]);
        snd(Role::good, 0xff96dc78), snd(Role::bad, 0xffff8a7e);
    }
    static const Palette& now()
    {
        static Palette p;
        const auto& k = ui::cur();
        const juce::Colour x[9] = { k.bg, k.panel, k.panel2, k.line, k.ink, k.dim, k.accent, k.hot, k.white };
        if (p.stamp == 0 || ! std::equal(x, x + 9, p.s)) {
            std::copy(x, x + 9, p.s);
            p.make(k);
            ++p.stamp;
        }
        return p;
    }
};
juce::Colour col(Role r) { return r == Role::N ? juce::Colours::transparentBlack : Palette::now().c[(size_t) r]; }
juce::Colour onto(juce::Colour c, juce::Colour ground, float least) { return readable(c, ground, least); }
juce::Colour shade(juce::Colour f, float t) { return lum(f) < 0.05f ? mix(f, juce::Colours::white, t * 0.8f) : mix(f, juce::Colours::black, t); }
// (dark wherever it reads at 4.5, else the one that reads better: one of the two always does; PLAY on a dark red had 4.3, 29 Dec 2026)
juce::Colour over(juce::Colour f) { const juce::Colour k(0xff0b0b0a), w(0xffffffff); return contrast(k, f) >= juce::jmin(4.5f, contrast(w, f)) ? k : w; }
juce::Colour wash(Role r, float a) { return mix(col(Role::card), col(r), a); }
uint32_t skinStamp() { return Palette::now().stamp; }
void skinChanged(juce::Component& root) { root.sendLookAndFeelChange(); root.repaint(); }

// ---- letters ----
// what is kept of the letters goes with JUCE, before the module does (a DAW that unloads the plugin)
struct Laid { juce::GlyphArrangement g; float w = 0.0f; };
struct TextKey { juce::String s; int k; bool operator==(const TextKey& o) const { return k == o.k && s == o.s; } };
struct TextHash { size_t operator()(const TextKey& k) const { return (size_t) k.s.hashCode64() * 31u + (size_t) k.k; } };
struct Kept : juce::DeletedAtShutdown
{
    std::map<std::pair<int, int>, juce::Font> fonts;
    std::unordered_map<TextKey, Laid, TextHash> texts;
    juce::Typeface::Ptr faces[3];
    std::vector<void (*)()> ends;
    static Kept*& at() { static Kept* k = nullptr; return k; }
    static Kept& get() { if (at() == nullptr) at() = new Kept; return *at(); }
    ~Kept() override { for (auto f : ends) f(); at() = nullptr; }
};
void atEnd(void (*f)()) { auto& e = Kept::get().ends; if (std::find(e.begin(), e.end(), f) == e.end()) e.push_back(f); }
static juce::Typeface::Ptr typeface(int weight)
{
    static const auto load = [](const char* file) -> juce::Typeface::Ptr {
        for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
            if (juce::String(BinaryData::originalFilenames[i]) == file) {
                int n = 0;
                const char* d = BinaryData::getNamedResource(BinaryData::namedResourceList[i], n);
                return juce::Typeface::createSystemTypefaceFor(d, (size_t) n);
            }
        return nullptr;
    };
    const int i = weight >= Bold ? 2 : weight >= Semi ? 1 : 0;
    auto& t = Kept::get().faces[i];
    if (t == nullptr) t = load(i == 2 ? "BarlowCondensed-Bold.ttf" : i == 1 ? "BarlowCondensed-SemiBold.ttf" : "BarlowCondensed-Medium.ttf");
    return t;
}
juce::Font font(float size, int weight)
{
    auto& made = Kept::get().fonts;
    const std::pair<int, int> k { juce::roundToInt(size * 16.0f), weight };
    if (auto it = made.find(k); it != made.end()) return it->second;
    auto o = typeface(weight) != nullptr ? juce::FontOptions(typeface(weight)) : juce::FontOptions();
    // (its line is 1.2 of the letters' em; the drawings put 0.015 em between two letters; its own figures of one width)
    return made.emplace(k, juce::Font(o.withHeight(size * 1.2f).withKerningFactor(0.0125f).withFeatureEnabled("tnum"))).first->second;
}
static const Laid& laid(const juce::String& s, float size, int weight)
{
    auto& kept = Kept::get().texts;
    TextKey k { s, juce::roundToInt(size * 16.0f) * 16 + weight / 100 };
    if (auto it = kept.find(k); it != kept.end()) return it->second;
    if (kept.size() > 6000) kept.clear();
    Laid l;
    const auto f = font(size, weight);
    l.g.addLineOfText(f, s, 0.0f, 0.0f);
    l.w = s.isEmpty() ? 0.0f : l.g.getBoundingBox(0, -1, true).getRight() - 0.015f * size;
    return kept.emplace(std::move(k), std::move(l)).first->second;
}
float width(const juce::String& s, float size, int weight) { return laid(s, size, weight).w; }
void text(juce::Graphics& g, const juce::String& s, juce::Rectangle<float> r, float size, int weight, juce::Colour c, juce::Justification j)
{
    if (s.isEmpty() || c.isTransparent()) return;
    const auto& l = laid(s, size, weight);
    const float px = juce::jmax(0.1f, g.getInternalContext().getPhysicalPixelScaleFactor());
    auto snap = [px](float v) { return std::round(v * px) / px; };
    const float x = j.testFlags(juce::Justification::right) ? r.getRight() - l.w : j.testFlags(juce::Justification::horizontallyCentred) ? r.getCentreX() - l.w * 0.5f : r.getX();
    // (capitals are 0.7 em: their middle is the box's)
    const float y = j.testFlags(juce::Justification::top) ? r.getY() + size * 0.85f : j.testFlags(juce::Justification::bottom) ? r.getBottom() - size * 0.15f : r.getCentreY() + size * 0.35f;
    if (eyes != nullptr) {
        eyes->seen.push_back({ s, juce::Rectangle<float>(x, y - size * 0.7f, l.w, size * 0.7f) + eyes->at, r + eyes->at, g.getClipBounds().toFloat() + eyes->at, size, c });
        if (eyes->blank) return;
    }
    g.setColour(c);
    l.g.draw(g, juce::AffineTransform::translation(snap(x), snap(y)));
}
float run(juce::Graphics& g, juce::Rectangle<float> r, std::initializer_list<Run> L)
{
    float x = r.getX();
    for (auto& q : L) {
        text(g, q.s, r.withLeft(x), q.size, q.weight, q.c);
        x += width(q.s, q.size, q.weight) + q.gap;
    }
    return x;
}
juce::String fit(const juce::StringArray& L, float w, float size, int weight)
{
    for (auto& s : L) if (width(s, size, weight) <= w) return s;
    return L.isEmpty() ? juce::String() : L[L.size() - 1];
}
// a name somebody wrote longer than its place: whole letters, then ".." (29 Dec 2026: it was cut through a letter by the edge, or ran over what is beside it)
juce::String cut(const juce::String& s, float w, float size, int weight)
{
    if (width(s, size, weight) <= w) return s;
    for (int n = s.length() - 1; n > 0; --n) if (const auto q = s.substring(0, n).trimEnd() + ".."; width(q, size, weight) <= w) return q;
    return {};
}
// "2.0MS" beside "3 MS", "100 HZ" beside "400HZ": the firmware's pages write their units both ways, the window one, as drawn: 3 MS, 0.3 DB, 400HZ, 70% (29 Dec 2026)
juce::String apart(const juce::String& v)
{
    int i = v.startsWithChar('-') || v.startsWithChar('+') ? 1 : 0;
    const int d = i;
    while (juce::CharacterFunctions::isDigit(v[i]) || (i > d && v[i] == '.')) ++i;
    if (i == d) return v;
    for (auto* t : { "%", "HZ", "KHZ" }) if (v.substring(i) == juce::String(" ") + t) return v.substring(0, i) + t;
    const auto u = v.substring(i).upToFirstOccurrenceOf(" ", false, false);
    return u == "MS" || u == "DB" || u == "ST" || u == "S" ? v.substring(0, i) + " " + v.substring(i) : v;
}
juce::String shortValue(const juce::String& v0, float w, float size, int weight)
{
    const auto v = apart(v0);
    if (width(v, size, weight) <= w) return v;
    auto tight = v;                      // "1.28 S" -> "1.28S", "42HZ E1" keeps its note apart
    for (auto* u : { " MS", " DB", " S", " HZ", " KHZ", " ST" }) if (v.endsWith(u)) tight = v.dropLastCharacters((int) std::strlen(u)) + juce::String(u).trim();
    if (width(tight, size, weight) <= w) return tight;
    // (a second and more: "1.28 S", as drawn, before a number with no unit; 29 Dec 2026)
    if (const int ms = v.endsWith("MS") ? v.getIntValue() : 0; ms >= 1000) for (auto* u : { " S", "S" }) if (const auto s = juce::String(ms / 1000.0, 2) + u; width(s, size, weight) <= w) return s;
    for (auto* u : { "KHZ", "HZ", "MS", "DB", "ST", "S" })
        if (const auto n = juce::String(u).length(); tight.endsWith(u) && tight.length() > n && juce::CharacterFunctions::isDigit(tight[tight.length() - n - 1])) {
            tight = tight.dropLastCharacters(n) + (juce::String(u) == "KHZ" ? "K" : "");
            break;
        }
    return tight;
}
juce::StringArray lines(const juce::String& s, float w, float size, int weight, int most)
{
    juce::StringArray out, words;
    words.addTokens(s, " ", "");
    juce::String row;
    for (auto& q : words) {
        const auto next = row.isEmpty() ? q : row + " " + q;
        if (row.isNotEmpty() && out.size() + 1 < most && width(next, size, weight) > w) { out.add(row); row = q; } else row = next;
    }
    if (row.isNotEmpty()) out.add(row);
    return out;
}

// ---- boxes ----
void panel(juce::Graphics& g, juce::Rectangle<float> r) { box(g, r, Role::panel, Role::N, 4.0f); }
void box(juce::Graphics& g, juce::Rectangle<float> r, Role fill, Role edge, float corner, float thick, bool dashed)
{
    if (fill != Role::N) { g.setColour(col(fill)); corner > 0.0f ? g.fillRoundedRectangle(r, corner) : g.fillRect(r); }
    if (edge == Role::N) return;
    g.setColour(col(edge));
    const auto e = r.reduced(thick * 0.5f);
    if (dashed) {
        juce::Path p, q;
        p.addRoundedRectangle(e, juce::jmax(0.0f, corner - thick * 0.5f));
        const float d[2] = { 4.0f, 3.0f };
        juce::PathStrokeType(thick).createDashedStroke(q, p, d, 2);
        g.fillPath(q);
    } else if (corner > 0.0f) g.drawRoundedRectangle(e, juce::jmax(0.5f, corner - thick * 0.5f), thick);
    else g.drawRect(r, thick);
}
void card(juce::Graphics& g, juce::Rectangle<float> r, bool inHand, bool under, bool wouldTake)
{
    box(g, r, inHand || wouldTake ? Role::raised : under ? Role::field : Role::card, inHand || wouldTake ? Role::value : Role::N, 3.0f, inHand ? 2.0f : 1.0f, wouldTake && ! inHand);
}
juce::Colour face(juce::Graphics& g, juce::Rectangle<float> r, const Face& f)
{
    juce::Colour fill = col(f.main ? Role::accent : f.on ? Role::held : f.fill), edge = col(f.main ? Role::accent : f.on ? Role::heldLine : f.edge);
    juce::Colour ink = col(f.main ? Role::onAccent : f.on ? Role::value : Role::ink);
    if (f.dim) { ink = f.main ? mix(ink, fill, 0.35f) : onto(col(Role::faint), fill); }
    else if (f.down) fill = mix(fill, f.main ? col(Role::bg) : col(Role::ink), f.main ? 0.2f : 0.16f);
    else if (f.over) { fill = mix(fill, f.main ? col(Role::bg) : col(Role::ink), f.main ? 0.09f : 0.07f); if (! f.main && ! f.on) edge = mix(edge, col(Role::ink), 0.18f); }
    g.setColour(fill);
    g.fillRoundedRectangle(r, 3.0f);
    g.setColour(edge);
    if (f.dashed) box(g, r, Role::N, Role::faint, 3.0f, 1.0f, true); else g.drawRoundedRectangle(r.reduced(0.5f), 2.5f, 1.0f);
    if (f.focus) ring(g, r);
    return ink;
}
void ring(juce::Graphics& g, juce::Rectangle<float> r)
{
    g.setColour(col(Role::bg));
    g.drawRoundedRectangle(r.reduced(1.5f), 2.5f, 3.0f);
    g.setColour(col(Role::hit));
    g.drawRoundedRectangle(r.reduced(1.0f), 2.5f, 2.0f);
}
void rule(juce::Graphics& g, float x, float y, float w, float h) { g.setColour(ui::cur().line); g.fillRect(x, y, w, h); }
void diff(juce::Graphics& g, juce::Point<float> m, bool there)
{
    g.setColour(col(Role::differ));
    if (there) g.drawEllipse(m.x - 3.0f, m.y - 3.0f, 6.0f, 6.0f, 2.0f); else g.fillEllipse(m.x - 4.0f, m.y - 4.0f, 8.0f, 8.0f);
}

juce::Rectangle<float> iconIn(Icon i, juce::Rectangle<float> r)
{
    float w = 12.0f, h = 12.0f;
    switch (i) {
    case Icon::undo: case Icon::redo: w = 15.0f, h = 13.0f; break;
    case Icon::play: case Icon::stop: w = 10.0f, h = 11.0f; break;
    case Icon::record: case Icon::dot: case Icon::circle: w = h = 9.0f; break;
    case Icon::dice: case Icon::star: case Icon::starOff: case Icon::search: w = h = 13.0f; break;
    case Icon::close: w = h = 9.0f; break;
    case Icon::menu: w = 11.0f, h = 10.0f; break;
    case Icon::folder: w = 14.0f, h = 11.0f; break;
    case Icon::fm1: w = 28.0f, h = 19.0f; break;
    case Icon::down: case Icon::up: w = 8.0f, h = 5.0f; break;
    case Icon::left: case Icon::right: w = 6.0f, h = 9.0f; break;
    case Icon::more: w = 6.0f, h = 9.0f; break;
    case Icon::grip: w = 4.0f, h = 10.0f; break;
    case Icon::tick: w = 11.0f, h = 9.0f; break;
    case Icon::plus: case Icon::minus: w = h = 8.0f; break;
    case Icon::pencil: w = h = 11.0f; break;
    }
    return { std::round(r.getCentreX() - w * 0.5f), std::round(r.getCentreY() - h * 0.5f), w, h };
}
void mark(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
{
    if (eyes != nullptr) { eyes->seen.push_back({ {}, r + eyes->at, r + eyes->at, g.getClipBounds().toFloat() + eyes->at, 0.0f, c }); if (eyes->blank) return; }
    g.setColour(c);
    g.fillRect(r);
}
void icon(juce::Graphics& g, Icon i, juce::Rectangle<float> r, juce::Colour c)
{
    if (eyes != nullptr) { eyes->seen.push_back({ {}, r + eyes->at, r + eyes->at, g.getClipBounds().toFloat() + eyes->at, 0.0f, c }); if (eyes->blank) return; }
    g.setColour(c);
    const float x = r.getX(), y = r.getY(), w = r.getWidth(), h = r.getHeight(), R = r.getRight(), B = r.getBottom(), pi = juce::MathConstants<float>::pi;
    juce::Path p;
    auto line = [&](float k) { g.strokePath(p, juce::PathStrokeType(k)); };
    auto tri = [&](float ax, float ay, float bx, float by, float cx, float cy) { p.addTriangle(ax, ay, bx, by, cx, cy); g.fillPath(p); };
    switch (i) {
    case Icon::play: tri(x + 1.0f, y, R, y + h * 0.5f, x + 1.0f, B); break;
    case Icon::stop: g.fillRect(r); break;
    case Icon::down: tri(x, y, R, y, x + w * 0.5f, B); break;
    case Icon::up: tri(x, B, R, B, x + w * 0.5f, y); break;
    case Icon::left: tri(R, y, R, B, x, y + h * 0.5f); break;
    case Icon::right: tri(x, y, x, B, R, y + h * 0.5f); break;
    case Icon::more: p.startNewSubPath(x + 1.0f, y + 1.0f); p.lineTo(R - 1.0f, y + h * 0.5f); p.lineTo(x + 1.0f, B - 1.0f); line(1.5f); break;
    case Icon::record: case Icon::dot: g.fillEllipse(r); break;
    case Icon::circle: g.drawEllipse(r.reduced(1.0f), 2.0f); break;
    case Icon::menu: for (int k = 0; k < 3; ++k) g.fillRect(x, y + (float) k * (h - 2.0f) * 0.5f, w, 2.0f); break;
    case Icon::grip: for (int k = 0; k < 3; ++k) for (int j = 0; j < 2; ++j) g.fillRect(x + (float) j * (w - 2.0f), y + 1.0f + (float) k * (h - 4.0f) * 0.5f, 2.0f, 2.0f); break;
    case Icon::tick: p.startNewSubPath(x + 1.0f, y + h * 0.55f); p.lineTo(x + w * 0.4f, B - 1.5f); p.lineTo(R - 1.0f, y + 1.5f); line(2.0f); break;
    case Icon::plus: g.fillRect(x + w * 0.5f - 1.0f, y, 2.0f, h); g.fillRect(x, y + h * 0.5f - 1.0f, w * 0.5f - 1.0f, 2.0f); g.fillRect(x + w * 0.5f + 1.0f, y + h * 0.5f - 1.0f, w * 0.5f - 1.0f, 2.0f); break;
    case Icon::minus: g.fillRect(x, y + h * 0.5f - 1.0f, w, 2.0f); break;
    case Icon::close: p.startNewSubPath(x + 1.0f, y + 1.0f); p.lineTo(R - 1.0f, B - 1.0f); p.startNewSubPath(R - 1.0f, y + 1.0f); p.lineTo(x + 1.0f, B - 1.0f); line(2.0f); break;
    case Icon::search:
        p.addEllipse(x + w * 0.08f, y + h * 0.08f, w * 0.68f, h * 0.68f);
        p.startNewSubPath(x + w * 0.68f, y + h * 0.68f);
        p.lineTo(R - 1.0f, B - 1.0f);
        line(1.75f);
        break;
    case Icon::undo: case Icon::redo: {
        p.startNewSubPath(3.0f, h * 0.36f);
        p.lineTo(w * 0.58f, h * 0.36f);
        p.addCentredArc(w * 0.58f, h * 0.64f, h * 0.28f, h * 0.28f, 0.0f, 0.0f, pi);
        p.lineTo(w * 0.3f, h * 0.92f);
        juce::Path a;
        juce::PathStrokeType(2.0f).createStrokedPath(a, p);
        a.addTriangle(0.0f, h * 0.36f, 6.0f, 0.0f, 6.0f, h * 0.72f);
        a.setUsingNonZeroWinding(true);
        g.fillPath(a, i == Icon::undo ? juce::AffineTransform::translation(x, y) : juce::AffineTransform::scale(-1.0f, 1.0f).translated(R, y));
        break;
    }
    case Icon::star: case Icon::starOff:
        for (int k = 0; k < 10; ++k) {
            const float a = -pi * 0.5f + (float) k * pi / 5.0f, q = k & 1 ? w * 0.2f : w * (i == Icon::star ? 0.5f : 0.46f);
            const juce::Point<float> z(x + w * 0.5f + q * std::cos(a), y + h * 0.5f + q * std::sin(a) + 0.5f);
            if (k == 0) p.startNewSubPath(z); else p.lineTo(z);
        }
        p.closeSubPath();
        if (i == Icon::star) g.fillPath(p); else line(1.2f);
        break;
    case Icon::dice: {
        g.drawRoundedRectangle(r.reduced(1.0f), 3.0f, 1.5f);
        static const float D[5][2] = { { 0.3f, 0.3f }, { 0.7f, 0.7f }, { 0.5f, 0.5f }, { 0.7f, 0.3f }, { 0.3f, 0.7f } };
        for (auto& q : D) g.fillRect(x + w * q[0] - 1.0f, y + h * q[1] - 1.0f, 2.0f, 2.0f);
        break;
    }
    case Icon::fm1:
        g.drawRect(r.reduced(0.25f), 1.5f);
        g.fillRect(x + 4.0f, y + 4.0f, w * 0.36f, h * 0.34f);
        for (int k = 0; k < 3; ++k) g.fillRect(x + w * 0.36f + 7.0f + (float) k * 4.0f, y + 5.0f, 2.0f, 2.0f);
        for (int k = 0; k < 5; ++k) g.fillRect(x + 4.0f + (float) k * (w - 8.0f) / 5.0f, B - 8.0f, (w - 8.0f) / 5.0f - 1.5f, 4.0f);
        break;
    case Icon::folder:
        p.startNewSubPath(x + 0.75f, B - 0.75f);
        p.lineTo(x + 0.75f, y + 0.75f); p.lineTo(x + w * 0.4f, y + 0.75f); p.lineTo(x + w * 0.52f, y + 2.75f); p.lineTo(R - 0.75f, y + 2.75f); p.lineTo(R - 0.75f, B - 0.75f);
        p.closeSubPath();
        line(1.5f);
        break;
    case Icon::pencil:
        p.startNewSubPath(x + 1.0f, B - 1.0f);
        p.lineTo(x + 1.6f, B - 3.8f); p.lineTo(R - 3.0f, y + 0.8f); p.lineTo(R - 0.8f, y + 3.0f); p.lineTo(x + 3.8f, B - 1.6f);
        p.closeSubPath();
        line(1.5f);
        break;
    }
}

// ---- what a value is drawn with ----
void dial(juce::Graphics& g, juce::Rectangle<float> r, float at, juce::Colour arc, bool two, bool off)
{
    const float d = juce::jmin(r.getWidth(), r.getHeight()), lw = d >= 64.0f ? 6.0f : d >= 36.0f ? 5.0f : 4.0f, q = d * 0.5f - lw * 0.5f - 0.5f, pi = juce::MathConstants<float>::pi;
    const float cx = r.getCentreX(), cy = r.getCentreY(), a0 = pi * 1.25f, a1 = pi * 2.75f, v = juce::jlimit(0.0f, 1.0f, at), a = a0 + (a1 - a0) * v, m = two ? (a0 + a1) * 0.5f : a0;
    juce::Path p;
    p.addCentredArc(cx, cy, q, q, 0.0f, a0, a1, true);
    g.setColour(col(Role::rail));
    g.strokePath(p, juce::PathStrokeType(lw));
    if (std::abs(a - m) > 0.01f) {
        p.clear();
        p.addCentredArc(cx, cy, q, q, 0.0f, juce::jmin(a, m), juce::jmax(a, m), true);
        g.setColour(off ? col(Role::faint) : arc);
        g.strokePath(p, juce::PathStrokeType(lw));
    }
    const float n = q - lw * 0.5f - 2.0f, s = std::sin(a), c = -std::cos(a);
    p.clear();
    p.startNewSubPath(cx + s * n * 0.45f, cy + c * n * 0.45f);
    p.lineTo(cx + s * n, cy + c * n);
    g.setColour(col(off ? Role::dim : Role::ink));
    g.strokePath(p, juce::PathStrokeType(2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}
void level(juce::Graphics& g, juce::Rectangle<float> r, float at, Role c, const juce::String& name, juce::Colour onFill)
{
    const bool lane = ! onFill.isTransparent(), thin = r.getHeight() < 19.0f;
    const float w = std::round(r.getWidth() * juce::jlimit(0.0f, 1.0f, at)), foot = thin ? 2.0f : 3.0f;
    const auto dark = lane ? win::over(onFill) : onto(col(Role::ink), at > 0.0f ? wash(c, 0.4f) : col(Role::card));
    g.setColour(lane ? shade(onFill, 0.16f) : col(Role::card));
    g.fillRoundedRectangle(r, 2.0f);
    if (w > 1.0f) {
        g.setColour(lane ? shade(onFill, 0.38f) : wash(c, 0.4f));
        g.fillRoundedRectangle(r.withWidth(w), 2.0f);
        if (! (lane && thin)) { g.setColour(lane ? dark : col(c)); g.fillRoundedRectangle(r.withWidth(w).withTop(r.getBottom() - foot), 1.0f); }
    }
    if (name.isNotEmpty()) text(g, name, r.withTrimmedLeft(5.0f).translated(0.0f, thin ? -0.5f : -1.0f), 13.0f, Semi, dark);
}
void railed(juce::Graphics& g, juce::Rectangle<float> r, float at, juce::Colour c, bool two)
{
    const float y = r.getBottom() - 2.0f, w = r.getWidth(), q = std::round(w * juce::jlimit(0.0f, 1.0f, at)), x = r.getX();
    g.setColour(col(Role::rail));
    g.fillRect(x, y, w, 1.0f);
    if (two) {
        const float m = std::round(w * 0.5f);
        const bool still = std::abs(q - m) <= 1.0f;
        g.setColour(still ? col(Role::dim) : c);
        if (still) g.fillRect(x + m - 1.0f, y - 1.0f, 2.0f, 2.0f); else g.fillRect(x + juce::jmin(m, q), y - 1.0f, std::abs(q - m), 2.0f);
    } else if (q > 1.0f) { g.setColour(c); g.fillRect(x, y - 1.0f, q, 2.0f); }
}
void hook(juce::Graphics& g, juce::Point<float> m, juce::Colour c, bool on)
{
    auto disc = [&](float r) { g.fillEllipse(m.x - r, m.y - r, 2.0f * r, 2.0f * r); };
    g.setColour(juce::Colour(0xff0b0b0a)); disc(on ? 8.5f : 7.0f);
    g.setColour(c); disc(on ? 6.5f : 5.0f);
    g.setColour(juce::Colour(0xff0b0b0a)); disc(1.75f);
}
void bar(juce::Graphics& g, float x, float m, juce::Colour c)
{
    const auto k = win::over(c);
    g.setColour(k); g.fillRoundedRectangle(x - 8.0f, m - 20.0f, 16.0f, 40.0f, 5.0f);
    g.setColour(c); g.fillRoundedRectangle(x - 6.0f, m - 18.0f, 12.0f, 36.0f, 4.0f);
    g.setColour(k); g.fillRect(x - 3.0f, m - 9.0f, 2.0f, 18.0f); g.fillRect(x + 1.0f, m - 9.0f, 2.0f, 18.0f);
}

// ---- what stands still, what moves ----
void Still::draw(juce::Graphics& g, juce::Rectangle<int> r, uint64_t content, const std::function<void(juce::Graphics&)>& paint, bool opaque)
{
    if (r.isEmpty()) return;
    if (eyes != nullptr) {               // (the checks look at what is painted in it, not at its picture)
        const juce::Graphics::ScopedSaveState keep(g);
        g.addTransform(juce::AffineTransform::translation(r.getPosition()));
        g.reduceClipRegion(0, 0, r.getWidth(), r.getHeight());
        eyes->at += r.getPosition().toFloat();
        paint(g);
        eyes->at -= r.getPosition().toFloat();
        return;
    }
    const float px = juce::jlimit(0.25f, 8.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    if (img.isNull() || at.getWidth() != r.getWidth() || at.getHeight() != r.getHeight() || of != content || skin != skinStamp() || std::abs(scale - px) > 0.0005f) {
        img = juce::Image(opaque ? juce::Image::RGB : juce::Image::ARGB, juce::jmax(1, juce::roundToInt(std::ceil((float) r.getWidth() * px - 0.01f))),
                          juce::jmax(1, juce::roundToInt(std::ceil((float) r.getHeight() * px - 0.01f))), true);
        juce::Graphics q(img);
        q.addTransform(juce::AffineTransform::scale(px));
        if (opaque) q.fillAll(col(Role::bg));
        paint(q);
        of = content, skin = skinStamp(), scale = px;
        ++n;
    }
    at = r;
    // (pixel for pixel: never smoothed, whatever the zoom puts its corner on)
    const juce::Graphics::ScopedSaveState keep(g);
    g.setImageResamplingQuality(juce::Graphics::lowResamplingQuality);
    g.setOpacity(1.0f);
    g.drawImageTransformed(img, juce::AffineTransform::scale(1.0f / px).translated((float) r.getX(), (float) r.getY()));
}
void Overlay::paint(juce::Graphics& g) { painted(*this); if (draw) draw(g, getLocalBounds().toFloat()); }
Playhead::Playhead()
{
    setName("playhead");
    draw = [](juce::Graphics& g, juce::Rectangle<float> r) {
        const auto w = contrast(juce::Colours::white, col(Role::panel)) > 4.0f ? juce::Colours::white : juce::Colours::black;
        g.setColour((w == juce::Colours::white ? juce::Colours::black : juce::Colours::white).withAlpha(0.45f));   // (its edge, so that it is seen on a white step: FLEXOR, 26 Nov 2026)
        g.fillRect(4.0f, 3.0f, 4.0f, r.getHeight() - 3.0f);
        g.setColour(w);
        g.fillRect(5.0f, 3.0f, 2.0f, r.getHeight() - 3.0f);
        juce::Path p;
        p.addTriangle(1.0f, 0.0f, 11.0f, 0.0f, 6.0f, 6.0f);
        g.fillPath(p);
    };
    setVisible(false);
}
void Playhead::at(float x, int top, int height) { put({ juce::roundToInt(x) - 6, top, 12, height }); }

// ---- the root, the zoom ----
Root* rootOf(juce::Component& c)
{
    Root* r = nullptr;
    for (auto* p = &c; p != nullptr; p = p->getParentComponent()) if (auto* q = dynamic_cast<Root*>(p)) r = q;
    return r;
}
juce::Component& floor(juce::Component& c)
{
    if (auto* r = rootOf(c)) return *r;
    return *c.getTopLevelComponent();
}
namespace zoom
{
juce::Array<int> steps() { return { 0, 80, 90, 100, 110, 125, 150, 175, 200 }; }
static int kept = -1;
int get()
{
    if (kept < 0) kept = ui::settings().getUserSettings()->getIntValue("oneZoom", 0);
    return kept == 0 ? 0 : juce::jlimit(80, 200, kept);
}
void set(int p) { kept = p == 0 ? 0 : juce::jlimit(80, 200, p); ui::settings().getUserSettings()->setValue("oneZoom", kept); }
float autoFor(int w, int h)
{
    const float up = juce::jmin((float) w / 1920.0f, (float) h / 1080.0f), down = juce::jmin((float) w / 1000.0f, (float) h / 650.0f);
    const float z = up > 1.0f ? up : down < 1.0f ? down : 1.0f;
    return z >= 1.0f ? std::floor(z * 20.0f + 0.001f) / 20.0f : juce::jmax(0.5f, z);   // (by twentieths, so that the letters don't shiver as the corner is pulled)
}
float now(int w, int h) { const int p = get(); return p == 0 ? autoFor(w, h) : juce::jmin((float) p / 100.0f, juce::jmax(0.8f, juce::jmin((float) w / 1000.0f, (float) h / 650.0f))); }
void lay(juce::Component& root, juce::Rectangle<int> r)
{
    const float z = now(r.getWidth(), r.getHeight());
    root.setTransform(juce::AffineTransform::scale(z).translated((float) r.getX(), (float) r.getY()));
    root.setBounds(0, 0, juce::jmax(1, juce::roundToInt(std::floor((float) r.getWidth() / z + 0.001f))), juce::jmax(1, juce::roundToInt(std::floor((float) r.getHeight() / z + 0.001f))));
}
}
} // namespace win
