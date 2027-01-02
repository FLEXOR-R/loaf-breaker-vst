// ClearParts.h says what this is
#include "ClearParts.h"

namespace win::clear
{
Measure Measure::of(int W, int H)
{
    Measure q;
    q.W = W, q.H = H;
    const float t = q.t = juce::jlimit(0.0f, 1.0f, juce::jmin((float) (W - 1000) / 600.0f, (float) (H - 650) / 350.0f));
    auto i = [t](int a, int b) { return juce::roundToInt((float) a + (float) (b - a) * t); };
    auto f = [t](float a, float b) { return std::round((a + (b - a) * t) * 2.0f) * 0.5f; };
    q.m = i(24, 48), q.top = i(52, 72), q.strip = i(86, 124), q.b = i(34, 46), q.g = i(13, 24), q.dial = i(76, 118), q.pd = i(92, 132), q.tg = i(20, 34);
    q.half = i(299, 456), q.full = i(439, 684), q.r = i(5, 7);
    q.f1 = f(29, 44), q.f2 = f(19, 26), q.f3 = f(16, 21), q.f4 = f(15, 18);
    return q;
}

juce::Colour bar() { return mix(ui::cur().bg, ui::cur().ink, 0.038f); }
juce::Colour button(bool on) { return mix(ui::cur().panel2, ui::cur().ink, on ? 0.10f : 0.028f); }
juce::Colour sheet() { return mix(ui::cur().panel, ui::cur().panel2, 0.72f); }
juce::Colour faint() { return mix(ui::cur().panel2, ui::cur().ink, 0.078f); }
juce::Colour soft() { return onto(mix(col(Role::dim), col(Role::ink), 0.12f), button(true), 4.5f); }
juce::Colour hue(Role r) { return r == Role::brk ? onto(juce::Colour(0xff8fce5a), col(Role::panel), 4.5f) : col(r); }
juce::Colour edge() { return mix(ui::cur().line, ui::cur().ink, 0.08f); }

void says(juce::Graphics& g, const juce::String& s, juce::Rectangle<float> r, const Measure& z, juce::Justification j)
{
    if (s.isNotEmpty() && width(s, z.f4, Semi) <= r.getWidth() + 0.5f) text(g, s, r, z.f4, Semi, soft(), j);
}
void sign(juce::Graphics& g, Icon i, juce::Point<float> middle, float f3, juce::Colour c)   // (drawn for letters of 14: larger with them)
{
    const auto q = iconIn(i, {});
    const float k = f3 / 14.5f;
    icon(g, i, juce::Rectangle<float>(q.getWidth() * k, q.getHeight() * k).withCentre(middle), c);
}
static float signWide(Icon i, float f3) { return iconIn(i, {}).getWidth() * f3 / 14.5f; }
static void tile(juce::Graphics& g, juce::Rectangle<float> r, float corner, int join)
{
    if (join == 0) { g.fillRoundedRectangle(r, corner); return; }
    juce::Path p;
    p.addRoundedRectangle(r.getX(), r.getY(), r.getWidth(), r.getHeight(), corner, corner, join == 1, join == 2, join == 1, join == 2);
    g.fillPath(p);
}

// ---- a button ----
Big::Big(Ctx& cc, const Measure& m, const juce::String& w, std::function<void()> f, Kind k) : Button(cc, w, std::move(f)), z(m), kind(k) { face.main = k == Main; }
Big::Big(Ctx& cc, const Measure& m, Icon i, const juce::String& w, std::function<void()> f, Kind k) : Button(cc, i, w, std::move(f)), z(m), kind(k) { face.main = k == Main; }
void Big::say(const juce::String& b, const juce::String& w, const juce::String& a)
{
    if (before == b && after == a && words.size() == 1 && words[0] == w) return;
    before = b, after = a, words = w;
    repaint();
}
int Big::wanted() const
{
    const float s = size_(), q = s * 0.32f;
    float w = words[0].isEmpty() ? 0.0f : width(words[0], s, Bold);
    if (before.isNotEmpty()) w += width(before, s, Semi) + q;
    if (after.isNotEmpty()) w += width(after, s, Semi) + q;
    if (signed_) w += signWide(sign, s) + (words[0].isEmpty() ? 0.0f : s * 0.45f);
    if (dot) w += s * 0.5f + q;
    if (arrow || opens) w += s * 0.5f + q;
    return juce::roundToInt(std::ceil(w + (kind == Bare ? (float) z.b * 0.3f : (float) z.b * 0.84f)));
}
void Big::paint(juce::Graphics& g)
{
    painted(*this);
    const auto r = getLocalBounds().toFloat();
    const float s = size_(), q = s * 0.32f;
    const auto ink = col(Role::ink);
    juce::Colour fill, w = ink, second = soft();
    const bool lit = face.main || kind == Main || face.on;
    if (lit) fill = kind == Main ? col(Role::accent) : ink, w = kind == Main ? col(Role::onAccent) : win::over(fill), second = mix(w, fill, 0.22f);
    else if (kind == Hot || kind == Own) fill = col(kind == Hot ? Role::kick : colour), w = second = win::over(fill);
    else if (kind == Plus) fill = juce::Colours::transparentBlack, w = soft();
    else if (kind == Bare) fill = juce::Colours::transparentBlack;
    else fill = button(onPanel);
    if (face.dim) w = second = onto(mix(w, fill.isTransparent() ? sheet() : fill, 0.45f), fill.isTransparent() ? sheet() : fill, 4.5f);
    else if (over || down) {
        if (fill.isTransparent()) fill = button(onPanel || kind == Plus), w = ink; else fill = mix(fill, lit || kind == Hot || kind == Own ? col(Role::bg) : ink, down ? 0.18f : 0.08f);
    }
    if (! fill.isTransparent()) { g.setColour(fill); tile(g, r, (float) z.r, join); }
    if (kind == Plus && ! face.dim) { g.setColour(edge()); g.drawRoundedRectangle(r.reduced(0.75f), (float) z.r - 0.5f, 1.5f); }
    if (line) { g.setColour(hue(colour)); g.drawRoundedRectangle(r.reduced(1.5f), (float) z.r - 1.0f, 3.0f); }
    if (ringed()) ring(g, r);
    if (picture) {
        auto in = r.reduced((float) z.g * 0.35f, (float) z.g * 0.22f);
        const auto t = in.removeFromTop(s * 1.15f);
        text(g, words[0], t, s, Bold, w);
        if (const float x = width(words[0], s, Bold) + s * 0.5f; after.isNotEmpty() && x + width(after, s, Semi) <= t.getWidth()) text(g, after, t.withTrimmedLeft(x), s, Semi, second);
        picture(g, in.withTrimmedTop(1.0f));
        return;
    }
    const float pad = kind == Bare ? 2.0f : 4.0f;
    const float bw = before.isNotEmpty() ? width(before, s, Semi) + q : 0.0f, aw = after.isNotEmpty() ? width(after, s, Semi) + q : 0.0f;
    const float iw = signed_ ? signWide(sign, s) : 0.0f, ig = signed_ && words[0].isNotEmpty() ? s * 0.45f : 0.0f, dw = dot ? s * 0.5f + q : 0.0f, tw = arrow || opens ? s * 0.5f + q : 0.0f;
    const float room = r.getWidth() - 2.0f * pad - iw - ig - dw - tw;
    bool b2 = bw > 0.0f, a2 = aw > 0.0f;
    auto t = fit(words, room - (b2 ? bw : 0.0f) - (a2 ? aw : 0.0f), s, Bold);
    if (b2 && width(t, s, Bold) > room - bw - (a2 ? aw : 0.0f)) b2 = false;   // (no room for both: its own words first)
    if (a2 && width(t, s, Bold) > room - (b2 ? bw : 0.0f) - aw) a2 = false;
    const float all = iw + ig + dw + tw + (b2 ? bw : 0.0f) + (a2 ? aw : 0.0f) + (t.isEmpty() ? 0.0f : width(t, s, Bold));
    float x = at.testFlags(juce::Justification::left) ? r.getX() + (float) z.b * 0.42f : std::round(r.getCentreX() - all * 0.5f);
    const float y = r.getCentreY();
    if (dot) { const float d = z.t > 0.5f ? 9.0f : 8.0f; g.setColour(lit ? w : col(kind == Plain || kind == Bare ? colour : Role::kick)); g.fillEllipse(x, y - d * 0.5f, d, d); x += dw; }
    if (signed_) { clear::sign(g, sign, { x + iw * 0.5f, y }, s, signColour == Role::N || face.dim ? w : col(signColour)); x += iw + ig; }
    if (b2) { text(g, before, r.withLeft(x), s, Semi, second); x += bw; }
    if (t.isNotEmpty()) { text(g, t, r.withLeft(x), s, Bold, w); x += width(t, s, Bold); }
    if (a2) { text(g, after, r.withLeft(x + q), s, Semi, second); x += aw; }
    if (arrow || opens) clear::sign(g, arrow ? Icon::down : Icon::right, { x + q + s * 0.22f, y + (arrow ? 1.0f : 0.0f) }, s * 0.85f, second);
}

// ---- a dial ----
Round::Round(Ctx& cc, const Measure& m, ValueRef q, Role r, bool p) : Control(cc, std::move(q), r), z(m), panel(p) { setName("dial"); }
int Round::wantedHeight() const { const int d = panel ? z.pd : z.dial; return juce::roundToInt(z.f2 * 1.1f + (float) z.g * 0.3f + (float) d + z.f4 * 1.05f); }
juce::Rectangle<int> Round::ring() const
{
    const int d = juce::jmin(panel ? z.pd : z.dial, getHeight() - juce::roundToInt(z.f2 * 1.1f + z.f4 * 1.05f));
    const int y = (getHeight() - wantedHeight()) / 2 + juce::roundToInt(z.f2 * 1.1f + (float) z.g * 0.3f);
    return { (getWidth() - d) / 2, juce::jmax(juce::roundToInt(z.f2 * 1.1f), y), d, d };
}
juce::Rectangle<int> Round::name_() const { const auto d = ring(); const int h = juce::roundToInt(z.f2 * 1.25f); return { 0, juce::jmax(0, d.getY() - h - juce::roundToInt((float) z.g * 0.1f)), getWidth(), h }; }
juce::Rectangle<int> Round::note_() const { const auto d = ring(); const int h = juce::roundToInt(z.f4 * 1.3f); return { 0, juce::jmin(getHeight() - h, d.getBottom() - juce::roundToInt((float) z.g * 0.3f)), getWidth(), h }; }
juce::Rectangle<int> Round::written() const { const auto d = ring(); return d.withSizeKeepingCentre(juce::roundToInt((float) d.getWidth() * 0.72f), juce::roundToInt((float) d.getHeight() * 0.36f)); }
int Round::place(juce::Point<int> p) const { return onName && name_().contains(p) ? 1 : onNote && under.isNotEmpty() && note_().contains(p) ? 2 : 0; }
void Round::mouseMove(const juce::MouseEvent& e) { if (const int k = place(e.getPosition()); k != on) { on = k; repaint(); } }
void Round::mouseExit(const juce::MouseEvent& e) { on = 0; Control::mouseExit(e); }
void Round::click(const juce::MouseEvent& e)
{
    const int k = place(e.getPosition());
    if (k == 1) { const auto f = onName; f(); } else if (k == 2) { const auto f = onNote; f(); } else Control::click(e);
}
bool Round::look() { const auto s = note ? note() : juce::String(); if (s == under) return false; under = s; repaint(); return true; }
void Round::paint(juce::Graphics& g)
{
    painted(*this);
    const auto d = ring().toFloat();
    const bool dim = off(), none = now.text == "OFF";
    const float S = d.getWidth(), w = S * 0.095f, rad = S * 0.5f - w, pi = juce::MathConstants<float>::pi, a0 = pi * 1.25f;
    const auto c0 = d.getCentre();
    if (over || down) { g.setColour(mix(panel ? sheet() : col(Role::bg), col(Role::ink), down ? 0.075f : 0.045f)); g.fillEllipse(d.reduced(w * 1.4f)); }
    juce::Path p;
    const juce::PathStrokeType pen(w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    p.addCentredArc(c0.x, c0.y, rad, rad, 0.0f, a0, pi * 2.75f, true);
    g.setColour(faint());
    g.strokePath(p, pen);
    if (now.at >= 0.0f && ! none) {
        p.clear();
        const float a = a0 + pi * 1.5f * juce::jlimit(0.0f, 1.0f, now.at), b = now.two ? pi * 2.0f : a0;
        p.addCentredArc(c0.x, c0.y, rad, rad, 0.0f, juce::jmin(a, b) - 0.004f, juce::jmax(a, b) + 0.004f, true);
        g.setColour(dim ? edge() : hue(colour));
        g.strokePath(p, pen);
    }
    if (! isTyping()) {
        const auto t = apart(now.text);
        const int n = t.length();
        const float in = S - 4.0f * w;
        float fs = S * (n > 5 ? 0.195f : n > 4 ? 0.215f : 0.25f);
        while (fs > 13.0f && width(t, fs, Bold) > in) fs -= 0.5f;
        text(g, width(t, fs, Bold) > in ? shortValue(now.text, in, fs) : t, d, fs, Bold, dim ? col(Role::dim) : col(Role::ink), juce::Justification::centred);
    }
    const auto nr = name_().toFloat();
    float fs = z.f2;
    auto n = called(nr.getWidth() - 4.0f, fs, Bold);
    while (fs > 13.0f && width(n, fs, Bold) > nr.getWidth() - 2.0f) fs -= 0.5f;
    if (on == 1) { g.setColour(button(panel)); g.fillRoundedRectangle(nr.withSizeKeepingCentre(juce::jmin(nr.getWidth(), width(n, fs, Bold) + z.f2 * 0.8f), nr.getHeight()), (float) z.r); }
    text(g, n, nr, fs, Bold, dim ? soft() : col(Role::ink), juce::Justification::centred);
    if (under.isNotEmpty()) {
        const auto r = note_().toFloat();
        float f = z.f4;
        while (f > 13.0f && width(under, f, Semi) > r.getWidth()) f -= 0.5f;
        if (on == 2) { g.setColour(button(panel)); g.fillRoundedRectangle(r.withSizeKeepingCentre(juce::jmin(r.getWidth(), width(under, f, Semi) + z.f4), r.getHeight()), (float) z.r); }
        if (width(under, f, Semi) <= r.getWidth() + 0.5f) text(g, under, r, f, Semi, on == 2 ? col(Role::ink) : soft(), juce::Justification::centred);
    }
    if (ringed()) win::ring(g, getLocalBounds().toFloat());
}

// ---- a value in a button ----
Small::Small(Ctx& cc, const Measure& m, ValueRef q, const juce::String& n) : Control(cc, std::move(q)), z(m), called_(n) { setName("small"); if (n.isNotEmpty()) names = { n }; }
juce::String Small::value() const { return as ? as(now.text) : apart(now.text); }
int Small::wanted() const
{
    const float s = z.f3, q = s * 0.32f;
    const auto n = called_.isNotEmpty() ? called_ : now.name;
    return juce::roundToInt(std::ceil(width(n, s, Semi) + q + width(value(), s, Bold) + (dot ? s * 0.5f + q : 0.0f) + (arrow || opens ? s * 0.5f + q : 0.0f) + (float) z.b * 0.84f));
}
int Small::nameWide() const { return juce::roundToInt(width(called_.isNotEmpty() ? called_ : now.name, z.f3, Semi) + z.f3 * 0.32f); }
void Small::click(const juce::MouseEvent& e)
{
    if (onOpen) { const auto f = onOpen; f(); return; }
    if (now.state >= 2) { Control::click(e); return; }
    listed(false);
}
void Small::paint(juce::Graphics& g)
{
    painted(*this);
    auto r = getLocalBounds().toFloat();
    const float s = z.f3, q = s * 0.32f;
    auto fill = button(onPanel);
    if (dot) fill = mix(fill, col(Role::ink), 0.06f);
    if (over || down) fill = mix(fill, col(Role::ink), down ? 0.16f : 0.08f);
    g.setColour(fill);
    g.fillRoundedRectangle(r, (float) z.r);
    if (line) { g.setColour(col(dotColour)); g.drawRoundedRectangle(r.reduced(1.5f), (float) z.r - 1.0f, 3.0f); }
    if (ringed()) ring(g, r);
    if (isTyping()) return;
    const auto v = value();
    auto n = called_.isNotEmpty() ? called_ : now.name;
    const float vw = width(v, s, Bold), tail = (arrow || opens ? s * 0.5f + q : 0.0f), dw = dot ? s * 0.5f + q : 0.0f;
    float nw = width(n, s, Semi) + q;
    if (nw + vw + tail + dw > r.getWidth() - 8.0f) n = {}, nw = 0.0f;
    if (rail) {                          // (where it is, under its value: the drawings' own measures)
        const float b = z.t > 0.5f ? 3.0f : 2.0f, x0 = r.getX() + (float) z.b * 0.42f, w = r.getWidth() - (float) z.b * 0.84f, y = r.getBottom() - 4.0f - 2.0f * z.t - b;
        const float f = juce::jlimit(0.0f, 1.0f, now.at), a = middle ? 0.5f : 0.0f;
        g.setColour(mix(fill, col(Role::ink), 0.12f));
        g.fillRoundedRectangle(x0, y, w, b, b * 0.5f);
        g.setColour(now.state == 1 || now.state == 2 ? soft() : col(dotColour));
        if (std::abs(f - a) * w > b) g.fillRoundedRectangle(x0 + w * juce::jmin(a, f), y, w * std::abs(f - a), b, b * 0.5f);
        else g.fillEllipse(x0 + w * f - b - 0.5f, y + b * 0.5f - b - 0.5f, 2.0f * b + 1.0f, 2.0f * b + 1.0f);
        r = r.withTrimmedBottom(3.0f + z.t);
    }
    float x = std::round(r.getCentreX() - (nw + vw + tail + dw) * 0.5f);
    if (dot) { const float d = z.t > 0.5f ? 9.0f : 8.0f; g.setColour(col(dotColour)); g.fillEllipse(x, r.getCentreY() - d * 0.5f, d, d); x += dw; }
    if (nw > 0.0f) { text(g, n, r.withLeft(x), s, Semi, soft()); x += nw; }
    text(g, v, r.withLeft(x), s, Bold, now.state == 1 || now.state == 2 ? soft() : col(Role::ink));
    x += vw;
    if (arrow || opens) sign(g, arrow ? Icon::down : Icon::right, { x + q + s * 0.22f, r.getCentreY() + (arrow ? 1.0f : 0.0f) }, s * 0.85f, soft());
}

// ---- a line of words ----
Words::Words(Ctx& cc, const Measure& m, ValueRef q, const juce::String& l) : Control(cc, std::move(q)), z(m), label(l) { setName("words"); if (l.isNotEmpty()) names = { l }; }
Control::Shown Words::read()
{
    auto s = Control::read();
    const auto* l = v->list();
    if (l == nullptr) { v->whenListed([me = juce::Component::SafePointer<Words>(this)] { if (me != nullptr) { me->now = {}; me->refresh(); } }); return s; }
    if (all != *l) { all = *l; lay(); repaint(); }
    return s;
}
int Words::wanted()
{
    refresh();
    float w = label.isEmpty() ? 0.0f : width(label, z.f3, Bold) + z.f3 * 0.9f;
    for (int i = 0; i < all.size(); ++i) { const auto& t = i < say.size() ? say[i] : all[i]; if (t.isNotEmpty()) w += width(t, z.f3, Bold) + z.f3 * 1.5f + (picture ? z.f3 * 2.1f : 0.0f) + (float) z.g * 0.3f; }
    return juce::roundToInt(std::ceil(w));
}
void Words::lay()
{
    cells.clear();
    const int H = getHeight(), W = getWidth();
    if (W <= 0 || all.isEmpty()) return;
    const int x0 = label.isEmpty() ? 0 : spread ? juce::roundToInt(z.f3 * labelEm) : juce::roundToInt(width(label, z.f3, Bold) + z.f3 * 0.9f);
    std::vector<std::pair<int, float>> w;
    float sum = 0.0f;
    const float pic = picture ? z.f3 * 2.1f : 0.0f;
    for (int i = 0; i < all.size(); ++i) { const auto& t = i < say.size() ? say[i] : all[i]; if (t.isNotEmpty()) { const float q = width(t, z.f3, Bold) + pic + (spread ? z.f3 * 0.5f : z.f3 * 1.5f); w.push_back({ i, q }); sum += q; } }
    const float gap = spread ? 0.0f : (float) z.g * 0.3f, room = (float) (W - x0) - gap * (float) juce::jmax(0, (int) w.size() - 1);
    if (sum > room + 0.5f) {             // (no room for each: as many as go in, the one it has with them, then ALL)
        const float more = width("ALL", z.f3, Bold) + z.f3 * 1.6f;
        const int has = v->index();
        std::vector<std::pair<int, float>> in;
        float s = more;
        for (auto& q : w) if (q.first == has) s += q.second + gap;
        for (auto& q : w) { if (q.first == has) { in.push_back(q); continue; } if (s + q.second + gap <= (float) (W - x0)) { in.push_back(q); s += q.second + gap; } else s = 1.0e6f; }
        in.push_back({ -1, more });
        w = in, sum = 0.0f;
        for (auto& q : w) sum += q.second;
    }
    const float each = spread ? juce::jmax(0.0f, room - sum) / (float) juce::jmax<size_t>(1, w.size()) : 0.0f;
    float x = (float) x0;
    for (auto& [i, q] : w) { const int a = juce::roundToInt(x), b = juce::roundToInt(x + q + each); cells.push_back({ i, { a, 0, b - a, H } }); x += q + each + gap; }
}
void Words::resized() { lay(); Control::resized(); }
juce::Rectangle<int> Words::cell(int i) const { for (auto& q : cells) if (q.of == i) return q.r; return {}; }
int Words::hit(juce::Point<int> p) const { for (size_t i = 0; i < cells.size(); ++i) if (cells[i].r.contains(p)) return (int) i; return -1; }
void Words::mouseMove(const juce::MouseEvent& e) { if (const int h = hit(e.getPosition()); h != under) { under = h; repaint(); } }
void Words::mouseExit(const juce::MouseEvent& e) { under = -1; Control::mouseExit(e); }
void Words::click(const juce::MouseEvent& e)
{
    const int h = hit(e.getPosition());
    if (h < 0) return;
    if (now.state >= 2) { Control::click(e); return; }
    const int i = cells[(size_t) h].of;
    if (i < 0) { listed(false); return; }
    if (i != v->index()) to(v, i);
    if (chosen) { const auto f = chosen; f(i); }
}
void Words::paint(juce::Graphics& g)
{
    painted(*this);
    const auto r = getLocalBounds().toFloat();
    if (label.isNotEmpty()) text(g, label, r, z.f3, Bold, soft());
    const int has = v->index();
    if (! cells.empty() && cell(has).isEmpty() && has >= 0) lay();   // (the one it has now wasn't among those that go in)
    for (size_t k = 0; k < cells.size(); ++k) {
        const auto& q = cells[k];
        const bool is = q.of == has && q.of >= 0;
        const auto b = q.r.toFloat();
        juce::Colour ink = soft();
        if (is) { const auto f = col(Role::ink); g.setColour(now.state == 1 ? mix(f, sheet(), 0.35f) : f); g.fillRoundedRectangle(b, (float) z.r); ink = win::over(f); }
        else if ((int) k == under) { g.setColour(button(true)); g.fillRoundedRectangle(b, (float) z.r); ink = col(Role::ink); }
        const auto t = q.of < 0 ? juce::String("ALL") : q.of < say.size() ? say[q.of] : all[q.of];
        if (q.of < 0) { text(g, t, b.withTrimmedRight(z.f3 * 0.6f), z.f3, Bold, ink, juce::Justification::centred); sign(g, Icon::down, { b.getRight() - z.f3 * 0.5f, b.getCentreY() + 1.0f }, z.f3 * 0.85f, ink); continue; }
        if (picture) {
            const float tw = width(t, z.f3, Bold), pw = z.f3 * 1.6f, x = std::round(b.getCentreX() - (tw + pw + z.f3 * 0.45f) * 0.5f);
            picture(g, { x, b.getCentreY() - z.f3 * 0.45f, pw, z.f3 * 0.9f }, q.of, ink);
            text(g, t, b.withLeft(x + pw + z.f3 * 0.45f), z.f3, Bold, ink);
        } else text(g, t, b, z.f3, Bold, ink, juce::Justification::centred);
    }
    if (ringed()) ring(g, r);
}

// ---- names side by side ----
Heads::Heads(Ctx& cc, const Measure& m, const juce::StringArray& n, std::function<void(int)> f) : Touch(cc), z(m), names(n), pick(std::move(f)) { setName("heads"); }
int Heads::wanted() const
{
    const float gap = inPanel ? (float) z.tg : (float) z.g * 1.75f;
    float w = -gap;
    for (auto& n : names) w += width(n, z.f2, Bold) + gap;
    return juce::roundToInt(std::ceil(w)) + 2 + (badge.isNotEmpty() ? juce::roundToInt(z.f2 * 1.6f) : 0);
}
float Heads::em(int W) const             // (a narrower room: its letters smaller before its gaps, never under 15)
{
    float s = z.f2;
    const float gap = inPanel ? (float) z.tg : (float) z.g * 1.75f;
    auto all = [&](float q) { float w = 0.0f; for (auto& n : names) w += width(n, q, Bold); return w + gap * 0.72f * (float) (names.size() - 1); };
    while (s > 15.0f && all(s) > (float) W) s -= 0.5f;
    return s;
}
juce::Rectangle<int> Heads::cell(int i) const
{
    const float s = em(getWidth());
    float sum = 0.0f;
    for (auto& n : names) sum += width(n, s, Bold);
    const float most = inPanel ? (float) z.tg : (float) z.g * 1.75f, extra = badge.isNotEmpty() ? z.f2 * 1.6f : 0.0f;
    const float gap = names.size() > 1 ? juce::jmin(most, ((float) getWidth() - sum - extra) / (float) (names.size() - 1)) : 0.0f;
    float x = 0.0f;
    for (int k = 0; k < i; ++k) x += width(names[k], s, Bold) + gap;
    return juce::Rectangle<float>(x, 0.0f, width(names[i], s, Bold), (float) getHeight()).getSmallestIntegerContainer();
}
void Heads::paint(juce::Graphics& g)
{
    painted(*this);
    const float s = em(getWidth());
    for (int i = 0; i < names.size(); ++i) {
        const auto r = cell(i).toFloat();
        const bool is = i == at, hot = i == under;
        text(g, names[i], r.withTrimmedBottom(4.0f).expanded(2.0f, 0.0f), s, Bold, is || hot ? col(Role::ink) : soft(), juce::Justification::centred);
        if (is) { g.setColour(hue(colour)); g.fillRect(r.getX(), r.getBottom() - 4.0f, r.getWidth(), 4.0f); }
        if (i < (int) marks.size() && marks[(size_t) i]) { g.setColour(hue(colour)); const float d = z.t > 0.5f ? 7.0f : 6.0f; g.fillEllipse(r.getRight() + 3.0f, r.getCentreY() - 2.0f - s * 0.42f, d, d); }
    }
    if (badge.isNotEmpty()) {
        const auto r = cell(names.size() - 1).toFloat();
        const float f = juce::jmax(15.0f, z.f2 * 0.72f), w = juce::jmax(f * 1.35f, width(badge, f, Bold) + f * 0.8f);
        const juce::Rectangle<float> b(r.getRight() + z.f2 * 0.3f, r.getCentreY() - 2.0f - f * 0.68f, w, f * 1.36f);
        g.setColour(col(Role::ink)); g.fillRoundedRectangle(b, b.getHeight() * 0.5f);
        text(g, badge, b, f, Bold, win::over(col(Role::ink)), juce::Justification::centred);
    }
    if (ringed()) ring(g, getLocalBounds().toFloat());
}
void Heads::mouseMove(const juce::MouseEvent& e) { int h = -1; for (int i = 0; i < names.size(); ++i) if (cell(i).expanded(z.tg / 2, 0).contains(e.getPosition())) { h = i; break; } if (h != under) { under = h; repaint(); } }
void Heads::mouseExit(const juce::MouseEvent& e) { under = -1; Touch::mouseExit(e); }
void Heads::click(const juce::MouseEvent& e)
{
    for (int i = 0; i < names.size(); ++i) if (cell(i).expanded(z.tg / 2, 0).contains(e.getPosition())) { if (pick) { const auto f = pick; f(i); } return; }
}
bool Heads::keyPressed(const juce::KeyPress& k)
{
    if (! keyboard) return false;
    const int by = k.isKeyCode(juce::KeyPress::rightKey) ? 1 : k.isKeyCode(juce::KeyPress::leftKey) ? -1 : 0;
    if (by == 0) return Touch::keyPressed(k);
    if (const int i = juce::jlimit(0, names.size() - 1, at + by); i != at && pick) { const auto f = pick; f(i); }
    return true;
}

// ---- what is in hand, large ----
Title::Title(Ctx& cc, const Measure& m) : Name(cc, m.f1, Bold), z(m) { setName("title"); }
int Title::wanted() const { return juce::roundToInt(std::ceil((number.isEmpty() ? 0.0f : width(number, z.f1, Bold) + z.f1 * 0.3f) + width(text(), z.f1, Bold) + z.f1 * 0.4f)); }
void Title::paint(juce::Graphics& g)
{
    painted(*this);
    if (editor() != nullptr) return;
    auto r = getLocalBounds().toFloat();
    if (over) { g.setColour(button(false)); g.fillRoundedRectangle(r, (float) z.r); }
    r.removeFromLeft(z.f1 * 0.16f);
    float s = z.f1;
    const float nw = number.isEmpty() ? 0.0f : width(number, s, Bold) + s * 0.3f;
    if (nw > 0.0f) win::text(g, number, r.removeFromLeft(nw), s, Bold, strong);
    const auto t = text();
    while (s > z.f2 && width(t, s, Bold) > r.getWidth()) s -= 1.0f;
    win::text(g, cut(t, r.getWidth(), s, Bold), r, s, Bold, Role::ink);
    if (ringed()) ring(g, getLocalBounds().toFloat());
}

// ---- a panel ----
Sheet::Sheet(Ctx& cc, const Measure& m, std::function<void()> shut, uint32_t pieces) : c(cc), z(m), board(cc, *this, pieces)
{
    setName("sheet");
    setOpaque(true);
    close = &board.add<Big>(m, juce::String("CLOSE"), std::move(shut), Big::Main);
    close->signed_ = true, close->sign = Icon::close;
    close->help = { "CLOSE", "It goes, what you did stays.", {}, { "ESC", "THE SAME" }, {} };
}
juce::Rectangle<int> Sheet::inside() const { return getLocalBounds().reduced(z.g, juce::roundToInt((float) z.g * 0.75f)); }
juce::Rectangle<int> Sheet::line(int i) const
{
    const auto r = inside();
    const int q = juce::roundToInt((float) z.g * 0.75f);
    return i == 2 ? r.withTop(r.getBottom() - z.b) : r.withHeight(z.b).translated(0, i * (z.b + q));
}
juce::Rectangle<int> Sheet::middle(bool second, bool foot) const
{
    const int q = juce::roundToInt((float) z.g * 0.75f);
    auto r = inside().withTop(line(second ? 1 : 0).getBottom() + q);
    return foot ? r.withBottom(line(2).getY() - q) : r;
}
void Sheet::paint(juce::Graphics& g)
{
    painted(*this);
    const auto r = getLocalBounds().toFloat();
    g.fillAll(col(Role::bg));
    g.setColour(sheet());
    g.fillRoundedRectangle(r, (float) z.r);
    juce::Path p;
    p.addRoundedRectangle(0.0f, 0.0f, r.getWidth(), 12.0f, (float) z.r, (float) z.r, true, true, false, false);
    { const juce::Graphics::ScopedSaveState keep(g); g.reduceClipRegion(0, 0, getWidth(), 3); g.setColour(hue(colour)); g.fillPath(p); }
    face(g);
}
int wantedOf(juce::Component& k)
{
    if (auto* q = dynamic_cast<Big*>(&k)) return q->wanted();
    if (auto* q = dynamic_cast<Small*>(&k)) return q->wanted();
    if (auto* q = dynamic_cast<Words*>(&k)) return q->wanted();
    if (auto* q = dynamic_cast<Heads*>(&k)) return q->wanted();
    return k.getWidth();
}
void Sheet::across(juce::Rectangle<int> r, int gap, std::initializer_list<juce::Component*> l)
{
    for (auto* k : l) { if (k == nullptr || ! k->isVisible()) continue; const int w = juce::jmin(wantedOf(*k), r.getWidth()); k->setBounds(r.removeFromLeft(w)); r.removeFromLeft(gap); }
}
} // namespace win::clear
