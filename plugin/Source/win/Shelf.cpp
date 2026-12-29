// Shelf.h says what this is. Here: the list itself, its cells, how each thing is drawn. What each tab holds and what a hand does to a thing: ShelfKinds.cpp
#include "ShelfParts.h"
#include "../Fm1State.h"

namespace win
{
using P = LoafBreakerProcessor;
static double nowMs() { return juce::Time::getMillisecondCounterHiRes(); }
static uint64_t mixed(uint64_t h, uint64_t v) { return (h ^ v) * 1099511628211ull; }

// ---- small pictures ----
std::shared_ptr<const P::Pic> smallPic(Ctx& c, const LibEntry& e) { return c.proc.library->small(e.kind, e.sub, e.crc, e.block); }
void paintSmall(juce::Graphics& g, juce::Rectangle<float> r, const P::Pic& p, Ctx& c, float alpha, bool drum, bool grey)
{
    wave::Canvas cv(g, r);
    wave::Ink k;
    k.alpha = alpha, k.gain = 0.98f / juce::jmax(0.02f, p.peak), k.body = 0.3f, k.bodyMs = drum ? 6.0f : 20.0f, k.msPerPx = (float) p.ms / r.getWidth();
    if (grey) k.flat = col(Role::faint);
    cv.wave(r, p.c.data(), p.n, wave::onset(p) * p.n / p.ms, p.n, wave::style(wave::Sounds, c.x.m.wstyle), k);
}
// a pattern's first bar: the kick's hits, the snare's, the hat's under them (LibEntry::look, XModel::pats)
static void paintSteps(juce::Graphics& g, juce::Rectangle<float> r, const uint8_t* b)
{
    static const Role R[3] = { Role::kick, Role::snare, Role::hat };
    static const int AT[3] = { 4, 12, 20 };
    const float w = r.getWidth() / 16.0f, h = std::floor(r.getHeight() / 3.0f);
    for (int l = 0; l < 3; ++l) {
        const int m = b[AT[l]] | b[AT[l] + 1] << 8;
        for (int i = 0; i < 16; ++i) {
            const bool on = (m >> i & 1) != 0;
            g.setColour(on ? col(R[l]) : mix(col(Role::panel), col(Role::ink), i % 4 ? 0.07f : 0.16f));
            g.fillRect(std::round(r.getX() + (float) i * w), r.getY() + (float) l * h, juce::jmax(1.0f, std::floor(w) - 1.0f), h - 1.0f);
        }
    }
}
// the effects' signs, as the drawing has them: a curve of what each does
static void paintEffect(juce::Graphics& g, juce::Rectangle<float> r, const juce::String& n)
{
    const float w = r.getWidth(), h = r.getHeight(), x0 = r.getX(), y0 = r.getY();
    juce::Path p;
    auto curve = [&](const std::function<float(float)>& f) { for (int i = 0; i <= (int) w; ++i) { const juce::Point<float> q(x0 + (float) i, y0 + h * 0.5f - f((float) i / w) * h * 0.42f); if (i) p.lineTo(q); else p.startNewSubPath(q); } };
    auto bars = [&](int count, const std::function<float(int)>& f, bool both) {
        for (int i = 0; i < count; ++i) { const float v = f(i) * h * (both ? 0.48f : 0.95f), x = x0 + (float) i * w / (float) count; g.fillRect(std::round(x), both ? y0 + h * 0.5f - v : y0 + h - v, both ? 1.0f : 3.0f, juce::jmax(1.0f, both ? 2.0f * v : v)); }
    };
    if (n == "DRIVE") curve([](float t) { return juce::jlimit(-1.0f, 1.0f, (t * 2.0f - 1.0f) * 2.2f); });
    else if (n == "TAPE") curve([](float t) { return std::tanh((t * 2.0f - 1.0f) * 3.2f); });
    else if (n == "CRUNCH") curve([](float t) { return std::round(std::sin(std::floor(t * 7.0f) / 7.0f * 12.56f) * 3.0f) / 3.0f; });
    else if (n == "EQ") curve([](float t) { const float q = (t - 0.5f) * 2.2f; return std::sin(t * 9.0f) * std::exp(-q * q); });
    else if (n == "COMP") { p.startNewSubPath(x0, y0 + h); p.lineTo(x0 + w * 0.42f, y0 + h * 0.4f); p.lineTo(x0 + w, y0 + h * 0.15f); }
    else if (n == "FILTER") { p.startNewSubPath(x0, y0 + h * 0.45f); p.lineTo(x0 + w * 0.45f, y0 + h * 0.45f); p.quadraticTo(x0 + w * 0.62f, y0 - h * 0.1f, x0 + w * 0.7f, y0 + h * 0.5f); p.lineTo(x0 + w * 0.85f, y0 + h); }
    else if (n == "PUNCH") { p.startNewSubPath(x0, y0 + h); p.lineTo(x0 + 2.0f, y0 + 1.0f); p.lineTo(x0 + w * 0.35f, y0 + h * 0.6f); p.lineTo(x0 + w, y0 + h * 0.75f); }
    else if (n == "FLANGER") curve([](float t) { return std::abs(std::cos(std::pow(t, 0.7f) * 11.0f)) * 1.6f - 0.8f; });
    else if (n == "RING MOD") curve([w](float t) { return std::sin(t * w * 0.9f) * std::sin(t * 6.28f); });
    else if (n == "CLIP") curve([](float t) { return juce::jlimit(-0.7f, 0.7f, std::sin(t * 12.56f) * 1.3f); });
    else if (n == "TREMOLO") bars((int) (w / 2.0f), [w](int i) { return std::abs(std::sin((float) i * 2.0f / w * 9.42f)); }, true);
    else if (n == "REVERB") bars((int) (w / 2.0f), [w](int i) { return std::exp(-(float) i * 2.0f / w * 2.6f) * (0.6f + 0.4f * std::abs(std::sin((float) i * 15.4f))); }, true);
    else if (n == "DELAY") bars(5, [](int i) { return std::pow(0.7f, (float) i); }, false);
    else curve([](float t) { return std::sin(t * 6.28f); });   // (another edition's)
    g.strokePath(p, juce::PathStrokeType(1.5f));
}
// a break out of the bank takes a millisecond or two to read: five at most a frame, the others in the next ones; those read once cost nothing
static bool mayRead()
{
    static double from = 0.0;
    const double t = nowMs();
    if (t - from > 14.0) from = t;
    return t - from < 5.0;
}

// ================ a cell ================
Shelf::Cell::Cell(Shelf& ss) : Touch(ss.c), s(ss)
{
    setName("cell");
    setWantsKeyboardFocus(false);        // (the list has it, one ring for all)
    cargo = [this] { return s.cargo(t, *this); };
}
void Shelf::Cell::is(const Thing& q, Style y, int i, Role r)
{
    const bool other = q.kind != t.kind || q.n != t.n || q.name != t.name || (q.e != t.e && (q.e == nullptr || t.e == nullptr || q.e->crc != t.e->crc || q.e->key != t.e->key));
    const bool same = ! other && q.same(t) && y == style && r == role;
    if (other) { cols = nullptr; read = false; if (held) { held = false; s.leave(); } }
    t = q, style = y, index = i, role = r;
    const auto f = looks();
    if (same && f == face) return;
    face = f;
    if (c.help.shows(*this)) tell();
    repaint();
}
uint32_t Shelf::Cell::looks() const { return (s.inHand(t) ? 1u : 0u) | (s.waits(t) ? 2u : 0u) | (s.againstFm1 && (s.against.known || s.fm1) ? 4u : 0u) | (s.list->cursor == index && s.list->hasKeyboardFocus(false) ? 8u : 0u) | (t.kind == Thing::Kit ? s.kitUse(t.n) << 4 : 0u) | wave::stamp() << 8; }
void Shelf::Cell::again() { if (const auto f = looks(); f != face) { face = f; repaint(); } }
std::shared_ptr<const P::Pic> Shelf::Cell::picture(int j) const
{
    if (t.kind == Thing::Kick) return c.x.pic({ .of = P::PicAsk::Memory, .i = t.n, .ms = 500, .n = 240 });
    if (t.kind == Thing::Piece) return s.hitPic(t.n);
    if (t.kind == Thing::Kit) return c.proc.library->small(LibSound::Drum, j, t.crc[j], t.block[j]);
    return t.e != nullptr && (t.e->kind == LibSound::Kick || t.e->kind == LibSound::Drum) ? smallPic(c, *t.e) : nullptr;
}
void Shelf::Cell::fresh() { for (int j = 0; j < (t.kind == Thing::Kit ? 3 : 1); ++j) if (const auto p = picture(j); p != nullptr && p.get() != drawn[j]) { repaint(); return; } }
bool Shelf::Cell::starAt(juce::Point<int> p) const { return t.stars && p.x >= getWidth() - 26; }
void Shelf::Cell::mouseDown(const juce::MouseEvent& e)
{
    if (! e.mods.isPopupMenu()) { Touch::mouseDown(e); return; }
    // the right button: held, it is heard; let go at once, its acts
    if (! c.help.shows(*this)) c.help.over(*this, helpNow());
    rightDown = true, held = false;
    const int k = ++press;
    if (s.listens(t))
        juce::Timer::callAfterDelay(HOLD, [me = juce::Component::SafePointer<Cell>(this), k] {
            if (me != nullptr && me->rightDown && me->press == k && me->s.listen(me->t)) { me->held = true; me->repaint(); me->tell(); }
        });
}
void Shelf::Cell::mouseUp(const juce::MouseEvent& e)
{
    if (! rightDown) { Touch::mouseUp(e); return; }
    rightDown = false, ++press;
    if (held) { held = false; s.leave(); repaint(); tell(); return; }
    if (! getLocalBounds().contains(e.getPosition())) return;
    if (auto a = s.acts(t, *this); ! a.items.empty() || ! a.head.empty()) Menu::open(*this, juce::Rectangle<int>(e.x, e.y, 1, 1), std::move(a), &c.help);
}
void Shelf::Cell::click(const juce::MouseEvent& e)
{
    s.list->cursor = index;
    if (starAt(e.getPosition())) { s.star(t); return; }
    const auto q = t;                    // (the list may be made again under it)
    s.take(q, *this);
}
void Shelf::Cell::twice(const juce::MouseEvent& e) { if (! starAt(e.getPosition())) { const auto q = t; s.rename(q, *this); } }
Help Shelf::Cell::helpNow() { auto h = s.help(t); if (held) h.value = "HEARD, NOT TAKEN"; return h; }
bool Shelf::Cell::takes(const Cargo& k, juce::Point<int>) { return s.takes(t, k); }
juce::String Shelf::Cell::would(const Cargo& k, juce::Point<int>) { return s.would(t, k); }
void Shelf::Cell::aimed(const Cargo* k, juce::Point<int>) { if (aim != (k != nullptr)) { aim = k != nullptr; repaint(); } }
void Shelf::Cell::given(const Cargo& k, juce::Point<int>) { aimed(nullptr, {}); const auto q = t; s.given(q, k); }

// its sound, drawn: kept as it is until it is another (or the skin, the look of the waves). False: not there yet
bool Shelf::Cell::sound(juce::Graphics& g, juce::Rectangle<float> r, int j, float alpha)
{
    if (r.getWidth() < 8.0f || r.getHeight() < 4.0f) return true;
    std::shared_ptr<const P::Pic> p;
    const bool grey = quiet();
    bool dr = false;
    if (t.kind == Thing::Break) {
        if (cols == nullptr && ! read) {
            if (! mayRead()) { juce::Timer::callAfterDelay(14, [me = juce::Component::SafePointer<Cell>(this)] { if (me != nullptr) me->repaint(); }); return false; }
            cols = breakCols(c, t.name), read = true;
        }
        if (cols == nullptr) return true;
        still[j].draw(g, r.toNearestInt(), mixed(mixed((uint64_t) (uintptr_t) cols.get(), (uint64_t) (alpha * 100.0f)), wave::stamp()), [&](juce::Graphics& q) {
            const auto b = juce::Rectangle<int>(r.toNearestInt().getWidth(), r.toNearestInt().getHeight()).toFloat();
            wave::Canvas cv(q, b);
            wave::Ink k;
            k.alpha = alpha, k.solid = false, k.gain = 0.98f / juce::jmax(0.02f, cols->peak());
            cv.wave(b, cols->c.data(), cols->n(), 0.0, cols->n(), wave::style(wave::Breaks, c.x.m.wstyle), k);
        });
        return true;
    }
    p = picture(j), drawn[j] = p.get(), dr = t.kind == Thing::Kit || t.kind == Thing::Piece || (t.e != nullptr && t.e->kind == LibSound::Drum);
    if (p == nullptr) return false;
    still[j].draw(g, r.toNearestInt(), mixed(mixed(mixed((uint64_t) (uintptr_t) p.get(), (uint64_t) (alpha * 100.0f)), wave::stamp()), grey ? 1 : 0), [&](juce::Graphics& q) {
        paintSmall(q, juce::Rectangle<int>(r.toNearestInt().getWidth(), r.toNearestInt().getHeight()).toFloat(), *p, c, alpha, dr, grey);
    });
    return true;
}
juce::Image Shelf::Cell::ghost(float scale)
{
    if (t.kind == Thing::Effect || t.kind == Thing::Seq || t.kind == Thing::Kit || t.kind == Thing::Piece || t.kind == Thing::File) return {};
    juce::Image im(juce::Image::ARGB, juce::roundToInt(112.0f * scale), juce::roundToInt(26.0f * scale), true);
    juce::Graphics g(im);
    g.addTransform(juce::AffineTransform::scale(scale));
    const juce::Rectangle<float> r(0.0f, 0.0f, 112.0f, 26.0f);
    if (const auto* b = steps()) paintSteps(g, r.reduced(0.0f, 2.0f), b);
    else if (t.kind == Thing::Break) { if (cols != nullptr) { wave::Canvas cv(g, r); wave::Ink k; k.solid = false, k.gain = 0.98f / juce::jmax(0.02f, cols->peak()); cv.wave(r, cols->c.data(), cols->n(), 0.0, cols->n(), wave::style(wave::Breaks, c.x.m.wstyle), k); } }
    else if (const auto p = t.kind == Thing::Kick ? c.x.pic({ .of = P::PicAsk::Memory, .i = t.n, .ms = 500, .n = 240 }) : t.e != nullptr ? smallPic(c, *t.e) : nullptr) paintSmall(g, r, *p, c, 1.0f, t.e != nullptr && t.e->kind == LibSound::Drum);
    return im;
}
const uint8_t* Shelf::Cell::steps() const { return t.kind == Thing::Pattern ? c.x.pats[t.n & 63] : t.kind == Thing::Kept && t.e != nullptr && t.e->kind == LibSound::Pattern ? t.e->look : nullptr; }
bool Shelf::Cell::quiet() const { return s.againstFm1 && (s.against.known || s.fm1) && t.kind == Thing::Kick && t.fm1 == 0; }

void Shelf::Cell::paint(juce::Graphics& g)
{
    painted(*this);
    const auto r = getLocalBounds().toFloat();
    const float w = r.getWidth(), h = r.getHeight();
    const bool in = (face & 1) != 0, nx = (face & 2) != 0, low = s.small();
    const Role ink = in || nx || aim ? Role::value : quiet() ? Role::mid : Role::ink;
    if (style == Tile || style == Word || style == Small || style == PatRow) card(g, r, in, over || held, aim);
    else {
        box(g, r, in || aim ? Role::raised : over || held ? Role::field : (index & 1) != 0 ? Role::card : Role::panel, in ? Role::accent : aim || nx ? Role::value : Role::N, 3.0f, in ? 2.0f : 1.0f, (aim || nx) && ! in);
    }
    auto named = [&](juce::Rectangle<float> q, float size) { text(g, cut(fit({ t.name, t.name.replace(" + ", "+"), t.name.replace(" + ", "+").replace(" ", "") }, q.getWidth(), size, Bold), q.getWidth(), size, Bold), q, size, Bold, ink); };
    auto starred = [&](float x, float y) { icon(g, t.star ? Icon::star : Icon::starOff, { x, y, 13.0f, 13.0f }, col(t.star ? Role::ink : Role::dim)); };
    const juce::String word = held ? "HEARD" : nx ? "NEXT" : juce::String();
    switch (style) {
    case Tile: {
        const auto n = juce::String(t.n + 1);
        const float size = low ? 13.0f : 14.0f, tx = low ? 6.0f : 25.0f;
        const bool thin = h < 34.0f;                 // (its number beside its name then)
        if (low) text(g, n, { w - 22.0f, h - (thin ? 19.0f : 17.0f), 18.0f, 16.0f }, 13.0f, Semi, Role::dim, juce::Justification::centredRight);
        else text(g, n, { 5.0f, 2.0f, 16.0f, 16.0f }, 13.0f, Semi, Role::dim, juce::Justification::centredRight);
        if (low) text(g, cut(fit({ t.name.replace(" + ", "+"), t.name.replace(" + ", "+").replace(" ", "") }, w - tx - (thin ? 22.0f : 1.0f), size, Bold), w - tx - (thin ? 22.0f : 1.0f), size, Bold), { tx, 1.0f, w - tx, 16.0f }, size, Bold, ink);
        else named({ tx, 2.0f, w - tx - 3.0f, 16.0f }, size);
        const bool mark = t.changed || t.fm1 != 0;
        if (h > 23.0f) sound(g, { 6.0f, thin ? 16.0f : 18.0f, w - 12.0f - (low ? 18.0f : mark ? 12.0f : 0.0f), h - (thin ? 18.0f : 21.0f) }, 0, in ? 1.0f : 0.85f);
        const juce::Point<float> dot(w - 9.0f, low ? h - 23.0f : h - 9.0f);
        if (t.fm1 != 0) diff(g, dot, t.fm1 == 2);
        else if (t.changed) { g.setColour(col(Role::mid)); g.fillEllipse(dot.x - 2.5f, dot.y - 2.5f, 5.0f, 5.0f); }
        break;
    }
    case Row: {
        const float rw = word.isNotEmpty() || t.right.isNotEmpty() ? width(word.isNotEmpty() ? word : t.right, 13.0f, Medium) + 8.0f : 0.0f;
        named({ 8.0f, 1.0f, w - 14.0f - rw, 16.0f }, 14.0f);
        text(g, word.isNotEmpty() ? word : t.right, { 8.0f, 1.0f, w - 14.0f, 16.0f }, 13.0f, Medium, word.isNotEmpty() ? Role::value : Role::dim, juce::Justification::centredRight);
        const juce::Rectangle<float> q(8.0f, 18.0f, w - (t.kind == Thing::Piece ? 16.0f : 36.0f), h - 21.0f);
        if (const auto* b = steps()) paintSteps(g, q.withTrimmedTop(1.0f), b);
        else if (t.e != nullptr && t.e->kind == LibSound::Preset) text(g, juce::Time(t.e->date).formatted("%d %b %Y").toUpperCase(), q, 13.0f, Medium, Role::dim);
        else sound(g, q, 0, in ? 1.0f : 0.85f);
        if (t.stars) starred(w - 20.0f, h - 17.0f);
        break;
    }
    case BreakRow: {
        const auto tempo = t.name.fromLastOccurrenceOf(" ", false, false);
        const bool has = t.kind == Thing::Break && tempo.containsOnly("0123456789") && tempo.isNotEmpty();
        const float bx = low ? 80.0f : 86.0f, wx = low ? 113.0f : 119.0f;
        const auto nm = has ? t.name.upToLastOccurrenceOf(" ", false, false) : t.name;
        const float nr = (has || t.right.isNotEmpty() ? bx : wx) - 16.0f;
        text(g, cut(fit({ nm, nm.replace(" ", "") }, nr, 14.0f, Bold), nr, 14.0f, Bold), { 12.0f, 0.0f, nr + 1.0f, h }, 14.0f, Bold, ink);
        text(g, has ? tempo : t.right, { bx, 0.0f, 28.0f, h }, 14.0f, Medium, Role::mid, juce::Justification::centredRight);
        if (word.isNotEmpty()) { const float tw = width(word, 13.0f, Bold) + 6.0f; text(g, word, { w - 28.0f - tw, 0.0f, tw, h }, 13.0f, Bold, Role::value, juce::Justification::centredRight); sound(g, { wx, 3.0f, w - wx - 30.0f - tw, h - 6.0f }, 0, 1.0f); }
        else if (t.kind == Thing::Break) sound(g, { wx, 3.0f, w - wx - (t.stars ? 24.0f : 6.0f), h - 6.0f }, 0, in ? 1.0f : 0.8f);
        else if (t.kind == Thing::File) text(g, fit({ "NOT IN THIS PROJECT", "NOT IN IT YET" }, w - wx - 8.0f, 13.0f, Medium), { wx, 0.0f, w - wx - 8.0f, h }, 13.0f, Medium, Role::dim, juce::Justification::centredRight);
        if (t.stars) starred(w - 20.0f, std::round(h * 0.5f) - 6.5f);
        break;
    }
    case KitRow: {
        const float nw = getWidth() >= 280 ? 126.0f : low ? 92.0f : 104.0f, cw = std::floor((w - nw - 6.0f) / 3.0f);
        text(g, juce::String(t.n + 1), { 4.0f, 0.0f, 18.0f, h }, 13.0f, Semi, Role::dim, juce::Justification::centredRight);
        named({ 27.0f, 0.0f, nw - 26.0f, h }, 14.0f);
        static const Role R[3] = { Role::snare, Role::hat, Role::clap };
        const uint32_t use = face >> 4 & 7u;
        for (int j = 0; j < 3; ++j) {
            const float x = nw + 4.0f + (float) j * (cw + 1.0f);
            sound(g, { x + 4.0f, 2.0f, cw - 6.0f, h - 4.0f }, j, 1.0f);
            g.setColour(col((use >> j & 1u) != 0 ? R[j] : Role::faint));
            g.fillRect(x, 2.0f, 2.0f, h - 4.0f);
        }
        break;
    }
    case Small: {
        const float tw = juce::jmin(width(t.name, 13.0f, Bold) + 2.0f, w - 8.0f);
        named({ 5.0f, 0.0f, w - 8.0f, h }, 13.0f);
        if (const float mw = w - tw - 11.0f; mw > 12.0f) sound(g, { 7.0f + tw, 2.0f, mw, h - 4.0f }, 0, 1.0f);
        break;
    }
    case Word:
        text(g, fit({ t.n == 0 ? juce::String("THE BREAK, AS IT WAS RECORDED") : t.name, t.name, t.name.replace(" ", "") }, w - 4.0f, 13.0f, Bold), r, 13.0f, Bold, in || nx ? Role::value : t.empty ? Role::dim : Role::ink, juce::Justification::centred);
        break;
    case FxRow:
        g.setColour(col(Role::mid));
        paintEffect(g, { 10.0f, std::round(h * 0.5f) - 7.0f, 34.0f, 14.0f }, t.name);
        named({ 54.0f, 0.0f, w - 130.0f, h }, 14.0f);
        text(g, t.right, { 54.0f, 0.0f, w - 64.0f, h }, 13.0f, t.empty ? Medium : Bold, t.empty ? Role::dim : Role::ink, juce::Justification::centredRight);
        break;
    case PatRow:
        text(g, t.name, { 6.0f, 1.0f, 30.0f, 16.0f }, 14.0f, Bold, t.empty && ! in ? Role::dim : ink);
        if (t.fm1 != 0) diff(g, { w - 9.0f, h - 9.0f }, t.fm1 == 2);
        text(g, fit({ t.right, t.right.upToFirstOccurrenceOf(",", false, false) }, w - 44.0f, 13.0f, Medium), { 36.0f, 1.0f, w - 42.0f, 16.0f }, 13.0f, Medium, Role::dim, juce::Justification::centredRight);
        if (const auto* b = steps(); b != nullptr && ! t.empty) paintSteps(g, { 6.0f, 19.0f, w - (t.fm1 != 0 ? 24.0f : 12.0f), h - 22.0f }, b);
        break;
    }
    if ((face & 8) != 0) ring(g, r);
}

// ================ the list ================
Shelf::List::List(Shelf& ss) : s(ss)
{
    setName("list");
    setWantsKeyboardFocus(true);
    setMouseClickGrabsKeyboardFocus(false);
    bar.setName("scroll");
    bar.draw = [](juce::Graphics& g, juce::Rectangle<float> r) { g.setColour(col(Role::dim)); g.fillRoundedRectangle(r, 2.0f); };
    addChildComponent(bar);
}
void Shelf::List::set(std::vector<Section>&& v, bool keep)
{
    // the same thing under the ring, wherever it went
    const Thing* q = keep ? thing(cursor) : nullptr;
    const Thing was = q != nullptr ? *q : Thing();
    const bool had = q != nullptr;
    auto shape = [](const std::vector<Section>& q) { juce::String o; for (auto& a : q) o << a.title << "," << a.note << "," << a.titleH << "," << a.rowH << "," << a.cols << "," << (int) a.v.size() << ";"; return o; };
    const auto s0 = shape(sections);
    sections = std::move(v);
    const bool moved = s0 != shape(sections) || ! keep || count() == 0;
    if (! keep) y = 0.0f, cursor = -1;
    else if (had) { cursor = -1; int i = 0; for (auto& a : sections) for (auto& t : a.v) { if (cursor < 0 && t.kind == was.kind && t.n == was.n && t.name == was.name) cursor = i; ++i; } }
    measure();
    lay();
    if (moved) repaint();                // (else the cells that changed, alone)
}
int Shelf::List::count() const { int n = 0; for (auto& a : sections) n += (int) a.v.size(); return n; }
const Shelf::Thing* Shelf::List::thing(int i) const { for (auto& a : sections) { if (i < 0) return nullptr; if (i < (int) a.v.size()) return &a.v[(size_t) i]; i -= (int) a.v.size(); } return nullptr; }
void Shelf::List::measure()
{
    int t = 0;
    for (auto& a : sections) { t += a.titleH; a.top = t; t += a.rows() * a.rowH; }
    tall = t;
    y = juce::jlimit(0.0f, (float) juce::jmax(0, tall - getHeight()), y);
}
juce::Rectangle<int> Shelf::List::placeOf(const Section& a, int i) const   // (in the list's whole length)
{
    const int rows = a.rows(), cl = a.down ? i / juce::jmax(1, rows) : i % a.cols, rw = a.down ? i % juce::jmax(1, rows) : i / a.cols;
    const int w = getWidth() - (tall > getHeight() ? 8 : 0);
    const int x0 = cl * (w + 2) / a.cols, x1 = (cl + 1) * (w + 2) / a.cols - 2;
    return { x0, a.top + rw * a.rowH, x1 - x0, a.rowH - 2 };
}
juce::Rectangle<int> Shelf::List::place(int i) const
{
    for (auto& a : sections) { if (i < (int) a.v.size()) return i < 0 ? juce::Rectangle<int>() : placeOf(a, i).translated(0, -juce::roundToInt(y)); i -= (int) a.v.size(); }
    return {};
}
// the cells of what is in sight, those already on a thing staying on it: a list of 5,000 has some twenty of them
void Shelf::List::lay()
{
    const int top = juce::roundToInt(y), h = getHeight();
    struct Want { const Section* a; int i, flat; };
    std::vector<Want> want;
    int base = 0;
    for (auto& a : sections) {
        const int n = (int) a.v.size(), rows = a.rows();
        const int r0 = juce::jmax(0, (top - a.top) / a.rowH), r1 = juce::jmin(rows - 1, (top + h - 1 - a.top) / a.rowH);
        if (n > 0 && top + h > a.top)
            for (int r = r0; r <= r1; ++r) for (int cl = 0; cl < a.cols; ++cl) { const int i = a.down ? cl * rows + r : r * a.cols + cl; if (i < n) want.push_back({ &a, i, base + i }); }
        base += n;
    }
    std::vector<Cell*> on(want.size(), nullptr);
    std::vector<Cell*> loose;
    std::map<int, size_t> at;
    for (size_t k = 0; k < want.size(); ++k) at[want[k].flat] = k;
    for (auto& q : cells) { const auto it = q->isVisible() ? at.find(q->index) : at.end(); if (it != at.end() && on[it->second] == nullptr) on[it->second] = q.get(); else loose.push_back(q.get()); }
    for (size_t k = 0; k < want.size(); ++k) {
        if (on[k] == nullptr) {
            if (loose.empty()) { cells.push_back(std::make_unique<Cell>(s)); addChildComponent(*cells.back()); loose.push_back(cells.back().get()); }
            on[k] = loose.back(), loose.pop_back();
        }
        auto& q = *on[k];
        q.is(want[k].a->v[(size_t) want[k].i], want[k].a->style, want[k].flat, want[k].a->role);
        q.setBounds(placeOf(*want[k].a, want[k].i).translated(0, -top));
        q.setVisible(true);
    }
    for (auto* q : loose) q->setVisible(false);
    if (tall > h && h > 0) { const int bh = juce::jmax(24, h * h / tall); bar.put({ getWidth() - 5, (int) ((float) (h - bh) * y / (float) (tall - h)), 5, bh }); bar.toFront(false); }
    else bar.setVisible(false);
}
void Shelf::List::to(float v)
{
    v = juce::jlimit(0.0f, (float) juce::jmax(0, tall - getHeight()), v);
    if (juce::roundToInt(v) == juce::roundToInt(y)) { y = v; return; }
    y = v;
    lay();
    repaint();
}
void Shelf::List::sight(int i)
{
    const auto r = place(i);
    if (r.getY() < 0) to(y + (float) r.getY() - 2.0f); else if (r.getBottom() > getHeight()) to(y + (float) (r.getBottom() - getHeight()) + 2.0f);
}
void Shelf::List::paint(juce::Graphics& g)
{
    painted(*this);
    const int top = juce::roundToInt(y);
    const float w = (float) getWidth() - (tall > getHeight() ? 8.0f : 0.0f);
    for (auto& a : sections) {
        if (a.titleH == 0) continue;
        const juce::Rectangle<float> r(2.0f, (float) (a.top - a.titleH - top), w - 6.0f, (float) a.titleH);
        if (r.getBottom() < 0.0f || r.getY() > (float) getHeight()) continue;
        const bool drum = a.role != Role::dim;
        text(g, a.title, r, drum ? 14.0f : 13.0f, drum ? Bold : Semi, a.role);
        text(g, a.note, r, 13.0f, Medium, Role::dim, juce::Justification::centredRight);
    }
    if (tall > getHeight()) { g.setColour(col(Role::rail)); g.fillRoundedRectangle((float) getWidth() - 5.0f, 0.0f, 5.0f, (float) getHeight(), 2.0f); }
    if (count() == 0) {
        // nothing: why, and what to do
        float ty = juce::jmin(40.0f, (float) getHeight() * 0.2f);
        for (int i = 0; i < s.empty.size(); ++i)
            for (auto& l : lines(s.empty[i], w - 24.0f, i == 0 ? 15.0f : 14.0f, i == 0 ? Bold : Medium, 6)) { text(g, l, { 12.0f, ty, w - 24.0f, 18.0f }, i == 0 ? 15.0f : 14.0f, i == 0 ? Bold : Medium, i == 0 ? Role::ink : Role::mid); ty += i == 0 ? 22.0f : 18.0f; }
    }
}
void Shelf::List::mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& d)
{
    if (tall <= getHeight() || Carry::now() != nullptr) return;
    to(y - (d.isReversed ? -d.deltaY : d.deltaY) * (d.isSmooth ? 420.0f : 300.0f));
}
void Shelf::List::mouseDown(const juce::MouseEvent& e)
{
    pull = tall > getHeight() && e.x >= getWidth() - 9;
    if (! pull) return;
    if (! bar.getBounds().expanded(4, 0).contains(e.getPosition())) to((float) (e.y - bar.getHeight() / 2) * (float) (tall - getHeight()) / (float) juce::jmax(1, getHeight() - bar.getHeight()));
    from = y, fromY = e.y;
}
void Shelf::List::mouseDrag(const juce::MouseEvent& e) { if (pull) to(from + (float) (e.y - fromY) * (float) (tall - getHeight()) / (float) juce::jmax(1, getHeight() - bar.getHeight())); }
bool Shelf::List::keyPressed(const juce::KeyPress& k)
{
    if (k.getModifiers().isAnyModifierKeyDown()) return false;
    if (k.isKeyCode(juce::KeyPress::downKey)) return s.step(0, 1);
    if (k.isKeyCode(juce::KeyPress::upKey)) return s.step(0, -1);
    if (k.isKeyCode(juce::KeyPress::leftKey)) return s.step(-1, 0);
    if (k.isKeyCode(juce::KeyPress::rightKey)) return s.step(1, 0);
    if (k.isKeyCode(juce::KeyPress::returnKey)) return s.enter();
    if (k.isKeyCode(juce::KeyPress::escapeKey)) return s.escape();
    if (k.isKeyCode(juce::KeyPress::pageDownKey)) { to(y + (float) getHeight() * 0.9f); return true; }
    if (k.isKeyCode(juce::KeyPress::pageUpKey)) { to(y - (float) getHeight() * 0.9f); return true; }
    return false;
}
void Shelf::List::focusGained(FocusChangeType) { if (cursor < 0 && count() > 0) { cursor = 0; int i = 0; for (auto& a : sections) for (auto& t : a.v) { if (s.inHand(t)) { cursor = i; break; } ++i; } } again(); if (cursor >= 0) sight(cursor); }
void Shelf::List::focusLost(FocusChangeType) { s.leave(); again(); }
int Shelf::List::beside(int i, int dx, int dy) const      // the one beside it, -1: none
{
    int base = 0;
    for (size_t k = 0; k < sections.size(); ++k) {
        const auto& a = sections[k];
        const int n = (int) a.v.size();
        if (i < base + n) {
            const int q = i - base, rows = a.rows();
            int to = q;
            if (a.down) to = dx != 0 ? q + dx * rows : q + dy;
            else if (dx != 0) to = q + dx; else to = q + dy * a.cols;
            if (to >= 0 && to < n) return base + to;
            if (a.down && dx != 0) return -1;
            const int cl = a.down ? 0 : q % a.cols;
            if (dx > 0 || dy > 0) {
                if (dy > 0 && ! a.down && q / a.cols < rows - 1) return base + n - 1;
                for (size_t m = k + 1, b = (size_t) (base + n); m < sections.size(); ++m) { if (! sections[m].v.empty()) return (int) b + juce::jmin(dy > 0 ? cl : 0, (int) sections[m].v.size() - 1); b += sections[m].v.size(); }
                return -1;
            }
            for (int m = (int) k - 1, b = base; m >= 0; --m) {
                const auto& o = sections[(size_t) m];
                const int c0 = (int) o.v.size();
                b -= c0;
                if (c0 > 0) return b + (dy < 0 ? juce::jmin(c0 - 1, (o.rows() - 1) * o.cols + cl) : c0 - 1);
            }
            return -1;
        }
        base += n;
    }
    return -1;
}

// ================ the whole ================
Shelf::Shelf(Ctx& cc) : c(cc), view(cc.x, [this](const XModel::Moved& m) { told(m); })
{
    setName("shelf");
    list = std::make_unique<List>(*this);
    addAndMakeVisible(*list);
    tabs = std::make_unique<Tabs>(c, juce::StringArray { "KICKS", "LIBRARY" }, [this](int i) { open(tabsOf(family(hand.kind))[(size_t) i]); });
    tabs->help = { "WHAT TO CHOOSE FROM", "What the list under it shows. What plays doesn't change.", {}, {}, {} };
    addAndMakeVisible(*tabs);
    search = std::make_unique<Search>(c, "FIND", [this](juce::String) { fill(false); });
    search->onEnter = [this] { if (list->count() > 0) { if (list->cursor < 0) list->cursor = 0; enter(); } };
    search->onDown = [this] { if (list->count() > 0) { list->cursor = juce::jmax(0, list->cursor); list->grabKeyboardFocus(); } };
    addChildComponent(*search);
    count.setName("found");
    count.draw = [this](juce::Graphics& g, juce::Rectangle<float> r) { if (width(search->text(), 15.0f, Semi) < (float) search->getWidth() - r.getWidth() - 40.0f) text(g, said, r, 13.0f, Medium, Role::dim, juce::Justification::centredRight); };
    addChildComponent(count);
    starB = std::make_unique<Button>(c, Icon::starOff, juce::String(), [this] { starred = ! starred; head(); fill(false); });
    starB->help = { "WITH A STAR", "Only those you gave a star.", {}, {}, {} };
    addChildComponent(*starB);
    for (int i = 0; i < 6; ++i) {
        tagB.push_back(std::make_unique<Button>(c, juce::String(), [this, i] { const auto w = tagB[(size_t) i]->help.name; auto q = tags; if (q.contains(w)) q.removeString(w); else q.add(w); tagged(q); }));
        tagB.back()->size = 13.0f;
        addChildComponent(*tagB.back());
    }
    more = std::make_unique<Button>(c, Icon::more, juce::String(), [this] {
        MenuAsk a;
        a.title = "ONLY THOSE THAT ARE";
        for (auto& w : tagsThere()) a.items.push_back({ .text = w, .act = [this, w] { auto q = tags; if (q.contains(w)) q.removeString(w); else q.add(w); tagged(q); }, .on = tags.contains(w) });
        a.items.push_back({ .text = "IN ORDER OF", .title = true });
        for (auto o : { ByName, ByLength, ByDate, ByUse }) if (o != ByLength || at == KickLib) a.items.push_back({ .text = o == ByName ? "NAME" : o == ByLength ? "LENGTH" : o == ByDate ? "DATE" : "LAST USED", .act = [this, o] { order(o); }, .on = order() == o });
        Menu::open(*more, std::move(a), &c.help);
    });
    more->help = { "ALL THE TAGS, THE ORDER", "Every tag there is, and the order they come in.", {}, {}, {} };
    addChildComponent(*more);
    folderV = own("CATEGORY", { "ALL CATEGORIES" }, [this] { return juce::jmax(0, folderV->values.indexOf(category)); }, [this](int i) { category = i <= 0 ? juce::String() : folderV->values[i]; fill(false); }, 0);
    folderV->says = "The breaks of one folder, or all of them; and the order they come in.";
    folderP = std::make_unique<Pick>(c, folderV, Pick::Boxed);
    folderP->names = { "" }, folderP->size = 14.0f;
    folderP->open = [this](Pick& k) {
        MenuAsk a;
        for (int i = 0; i < folderV->values.size(); ++i) a.items.push_back({ .text = folderV->values[i], .act = [this, i] { folderV->to(i); folderP->refresh(); }, .on = i == folderV->get() });
        a.items.push_back({ .text = "IN ORDER OF", .title = true });
        for (auto o : { AsTheyCome, ByName, ByTempo }) a.items.push_back({ .text = o == AsTheyCome ? "AS THE FM-1 HAS THEM" : o == ByName ? "NAME" : "TEMPO", .act = [this, o] { order(o); }, .on = order() == o });
        Menu::open(k, std::move(a), &c.help);
    };
    addChildComponent(*folderP);
    back = std::make_unique<Button>(c, "PUT IT BACK", [this] { c.proc.library->putBack(answer()); });
    back->help.sentence = "What was just taken out of the library, back in its place.";
    addChildComponent(*back);
    static const Tab FIRST[8] = { Kicks, Kits, Breaks, Seqs, Effects, Pats, Kicks, Kicks };
    std::copy(FIRST, FIRST + 8, lastOf);
    c.proc.library->addChangeListener(this);
    c.proc.fm1State->addChangeListener(this), compared();
    hand.kind = Hand::Kick;
    head();
    watch();
    if (at == Kits || at == DrumLib) readDrums();
    fill(false);
}
Shelf::~Shelf() { c.proc.fm1State->removeChangeListener(this); c.proc.library->removeChangeListener(this); }

int Shelf::family(Hand::Kind k)
{
    return k == Hand::Drum ? 1 : k == Hand::Break ? 2 : k == Hand::BrkSeq ? 3 : k == Hand::Out ? 4 : k == Hand::Pattern ? 5 : 0;
}
std::vector<Shelf::Tab> Shelf::tabsOf(int f)
{
    switch (f) {
    case 1: return { Kits, DrumLib, OfBreak };
    case 2: return { Breaks, Mine, Playlist };
    case 3: return { Breaks, Seqs, Mine };
    case 4: return { Effects, Presets };
    case 5: return { Pats, PatLib };
    default: return { Kicks, KickLib };
    }
}
void Shelf::show(const Hand& h)
{
    if (shown && h == hand) return;
    const auto was = hand;
    const int f0 = family(was.kind), f = family(h.kind);
    hand = h;
    auto to = at;
    if (h.kind == Hand::Library) to = KickLib;
    else if (! shown || f != f0) to = lastOf[f];
    else if (was.kind == Hand::Library) to = Kicks;
    shown = true;
    const bool other = to != at || f != f0;
    at = to, lastOf[f] = to;
    if (other) { tags.clear(); starred = false; }
    if (other || (f == 1 && was.n != h.n)) { head(); watch(); fill(false); } else list->again();
}
void Shelf::open(Tab t)
{
    const auto was = at;
    at = t, lastOf[family(hand.kind)] = t;
    if (was != t) { tags.clear(); starred = false; leave(); }
    head();
    watch();
    fill(false);
    if (was != t && (t == KickLib || (t == Kicks && hand.kind == Hand::Library))) { hand.kind = t == KickLib ? Hand::Library : Hand::Kick; hand.n = juce::jmax(0, c.x.m.kslot - 1); hand.group.clear(); c.go.take(hand); }
}
// the search, the star, the tags, the folder: those this tab has, as wide as the letters ask
void Shelf::head()
{
    const auto all = tabsOf(family(hand.kind));
    juce::StringArray n;
    int k = 0;
    static const char* const NAMES[TABS] = { "KICKS", "LIBRARY", "KITS", "YOURS", "FROM A BREAK", "BREAKS", "YOURS", "PLAYLIST", "BRK SEQ", "EFFECTS", "PRESETS", "PATTERNS", "LIBRARY" };
    for (size_t i = 0; i < all.size(); ++i) { n.add(NAMES[all[i]]); if (all[i] == at) k = (int) i; }
    if (tabs->names != n) { tabs->names = n; tabs->repaint(); }
    tabs->show(k);
    search->setVisible(searches());
    count.setVisible(searches());
    starB->setVisible(searches() && at != Mine);
    starB->on(starred), starB->sign = starred ? Icon::star : Icon::starOff;
    folderP->setVisible(at == Breaks);
    back->setVisible(tagsHere() && c.proc.library->takenOut().isNotEmpty());
    resized();
}
void Shelf::resized()
{
    const int w = getWidth(), h = getHeight(), th = tall() ? 30 : 26, rh = tall() ? 28 : 24;
    if (w < 20) return;
    tabs->setBounds(4, 0, w - 8, th);
    int y = th + (searches() ? 4 : 2);
    if (searches()) {
        search->setBounds(4, y, w - 8, rh);
        count.setBounds(w - 4 - 24 - 96, y, 96, rh);
        y += rh + 3;
        if (at != Mine) {
            starB->setBounds(4, y, 30, rh);
            int x = 36;
            if (at == Breaks) folderP->setBounds(x, y, w - x - 4, rh);
            // those that are on first, then the most frequent, as many as go in
            juce::StringArray v = tagsHere() ? tags : juce::StringArray();
            const auto there = tagsHere() ? tagsThere() : juce::StringArray();
            for (auto& q : there) v.addIfNotAlreadyThere(q);
            const int end = w - 4 - 30;
            int n = 0, need = 0;
            const int most = juce::jmin((int) tagB.size(), v.size());
            for (; n < most; ++n) { const int a = juce::roundToInt(win::width(v[n], 13.0f, Semi)) + 14; if (need + a > end - x) break; need += a; }
            const int spare = n > 0 ? (end - x - need) / n : 0;
            for (int i = 0; i < (int) tagB.size(); ++i) {
                auto& b = *tagB[(size_t) i];
                b.setVisible(i < n);
                if (i >= n) continue;
                const int bw = juce::roundToInt(win::width(v[i], 13.0f, Semi)) + 14 + spare;
                b.set(v[i]), b.on(tags.contains(v[i])), b.help = { v[i], "Only those that are " + v[i] + ". A second one with it: both.", {}, {}, {} };
                b.setBounds(x, y, bw - 2, rh);
                x += bw;
            }
            more->setVisible(at != Breaks);
            more->setBounds(w - 4 - 28, y, 28, rh);
            y += rh + 4;
        } else { for (auto& b : tagB) b->setVisible(false); more->setVisible(false); }
    } else { for (auto& b : tagB) b->setVisible(false); more->setVisible(false); }
    int bottom = h - 2 - foot();
    if (back->isVisible()) { back->setBounds(w - 4 - 86, bottom - rh, 86, rh - 2); bottom -= rh; }
    const auto r = juce::Rectangle<int>(4, y, w - 8, juce::jmax(0, bottom - y));
    if (r != list->getBounds()) { list->setBounds(r); fill(true); }
}
void Shelf::paint(juce::Graphics& g)
{
    painted(*this);
    const auto r = getLocalBounds().toFloat();
    panel(g, r);
    if (back->isVisible()) text(g, fit({ c.proc.library->takenOut() + " IS TAKEN OUT", "TAKEN OUT" }, r.getWidth() - 106.0f, 13.0f, Semi), { 10.0f, (float) back->getY(), r.getWidth() - 106.0f, (float) back->getHeight() }, 13.0f, Semi, Role::mid);
    if (foot() > 0) {
        const auto q = juce::Rectangle<float>(4.0f, r.getBottom() - (float) foot() + 1.0f, r.getWidth() - 8.0f, (float) foot() - 4.0f);
        box(g, q, Role::well, dropping ? Role::value : Role::faint, 3.0f, 1.0f, true);
        text(g, fit({ "DROP A WAV HERE: IT IS CUT FOR YOU", "DROP A WAV HERE" }, q.getWidth() - 8.0f, 13.0f, Semi), q, 13.0f, Semi, dropping ? Role::value : Role::mid, juce::Justification::centred);
    } else if (dropping) box(g, list->getBounds().toFloat().expanded(2.0f), Role::N, Role::value, 3.0f, 1.0f, true);
}

// ---- the keyboard ----
void Shelf::find()
{
    if (! searches()) { const auto all = tabsOf(family(hand.kind)); for (auto t : all) if (t == Breaks || t == KickLib || t == DrumLib || t == PatLib || t == Presets) { open(t); break; } }
    if (searches()) search->take();
}
bool Shelf::step(int dx, int dy)
{
    auto& l = *list;
    if (l.count() == 0) return false;
    if (l.cursor < 0) { int i = 0; for (auto& a : l.sections) for (auto& t : a.v) { if (l.cursor < 0 && inHand(t)) l.cursor = i; ++i; } }
    const int to = l.cursor < 0 ? 0 : l.beside(l.cursor, dx, dy);
    if (to < 0) return true;
    l.cursor = to;
    l.sight(to);
    l.again();
    const auto t = *l.thing(to);
    if (t.kind == Thing::Kept) listen(t);
    else if (t.kind != Thing::Effect && t.kind != Thing::File && t.kind != Thing::Pattern) take(t, *this);
    if (auto* q = cell(to)) c.help.over(*list, static_cast<Cell*>(q)->helpNow());
    return true;
}
bool Shelf::enter() { if (const auto* t = list->thing(list->cursor)) { const auto q = *t; take(q, *this); return true; } return false; }
bool Shelf::escape()
{
    if (heard) { leave(); return true; }
    if (searches() && search->text().isNotEmpty()) { search->clear(); return true; }
    return false;
}

// ---- tests ----
int Shelf::things() const { return list->count(); }
const Shelf::Thing* Shelf::thing(int i) const { return list->thing(i); }
juce::Rectangle<int> Shelf::place(int i) const { return list->place(i).translated(list->getX(), list->getY()); }
juce::Component* Shelf::cell(int i) { list->sight(i); for (auto& q : list->cells) if (q->isVisible() && q->index == i) return q.get(); return nullptr; }
bool Shelf::pictured(int i) const { for (auto& q : list->cells) if (q->isVisible() && q->index == i) return q->seen(); return false; }
int Shelf::cells() const { return (int) list->cells.size(); }
float Shelf::scrolled() const { return list->y; }
juce::Component* Shelf::part(const juce::String& n) const
{
    if (n == "tabs") return tabs.get();
    if (n == "search") return search.get();
    if (n == "star") return starB.get();
    if (n == "folder") return folderP.get();
    if (n == "more") return more.get();
    if (n == "back") return back.get();
    if (n == "list") return list.get();
    if (n.startsWith("tag ")) { const int i = n.getTrailingIntValue(); return i < (int) tagB.size() && tagB[(size_t) i]->isVisible() ? tagB[(size_t) i].get() : nullptr; }
    return nullptr;
}
} // namespace win
