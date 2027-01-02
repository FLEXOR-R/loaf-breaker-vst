#include "Waves.h"
#include "Carry.h"
#include "../OwnBreaks.h"

namespace win
{
// ---- any break's wave, from the bank's own file ----
namespace
{
struct Slot { char name[12]; uint32_t bpm, rate, len, off, bytes; uint8_t bars, nslices; uint16_t rsv; uint32_t slice[33]; };   // (tools/prep_breaks.py's: 168 bytes)
static_assert(sizeof(Slot) == 168);
std::map<juce::String, std::shared_ptr<const wave::Cols>>& shelf() { static std::map<juce::String, std::shared_ptr<const wave::Cols>> s; return s; }
std::map<std::weak_ptr<const OwnBreak>, std::shared_ptr<const wave::Cols>, std::owner_less<>>& owns() { static std::map<std::weak_ptr<const OwnBreak>, std::shared_ptr<const wave::Cols>, std::owner_less<>> s; return s; }
const Slot* slotOf(const juce::String& name, const juce::MemoryBlock& f)
{
    if (f.getSize() < 16 + sizeof(Slot)) return nullptr;
    const auto* b = static_cast<const uint8_t*>(f.getData());
    const uint32_t magic = juce::ByteOrder::littleEndianInt(b), n = juce::ByteOrder::littleEndianShort(b + 6);
    if (magic != 0x31424843 || 16 + (size_t) n * sizeof(Slot) > f.getSize()) return nullptr;
    const auto* s = reinterpret_cast<const Slot*>(b + 16);
    for (uint32_t i = 0; i < n; ++i)
        if (name.equalsIgnoreCase(juce::String(s[i].name, 12).trim()) && (size_t) s[i].off + s[i].bytes <= f.getSize() && (s[i].rsv & 1) != 0 && s[i].bytes >= s[i].len * 2) return s + i;
    return nullptr;
}
}
std::shared_ptr<const wave::Cols> breakCols(Ctx& c, const juce::String& name)
{
    const auto k = name.trim().toUpperCase();
    if (k.isEmpty()) return nullptr;
    // the player's own first (its name may have been another one's before: kept by the sound itself, those gone let go)
    if (c.proc.ownBreaks != nullptr)
        if (const auto set = c.proc.ownBreaks->now(); set != nullptr)
            for (auto& a : set->v)
                if (a.s == OwnSet::Here && a.b != nullptr && a.b->kind == OwnBreak::Own && a.b->name.trim().equalsIgnoreCase(k) && ! a.b->pcm.empty()) {
                    auto& o = owns();
                    for (auto i = o.begin(); i != o.end();) i = i->first.expired() ? o.erase(i) : std::next(i);
                    if (auto i = o.find(a.b); i != o.end()) return i->second;
                    atEnd([] { shelf().clear(), owns().clear(); });
                    return o[a.b] = std::make_shared<wave::Cols>(wave::ofSamples(a.b->pcm.data(), (int) a.b->pcm.size(), 1408, 44100.0f));
                }
    if (auto i = shelf().find(k); i != shelf().end()) return i->second;
    std::shared_ptr<const wave::Cols> p;
    const auto& f = Core::bankFile();
    if (const auto* s = slotOf(k, f)) p = std::make_shared<wave::Cols>(wave::ofSamples(reinterpret_cast<const int16_t*>(static_cast<const uint8_t*>(f.getData()) + s->off), (int) s->len, 1408, (float) s->rate));
    atEnd([] { shelf().clear(), owns().clear(); });
    return shelf()[k] = p;
}
bool BreakPics::take(Ctx& c)
{
    auto& x = c.x;
    bool n = false;
    if (x.wave.serial != serial || (a == nullptr && ! x.wave.cols.empty())) {
        serial = x.wave.serial;
        auto q = std::make_shared<wave::Cols>(wave::of(x.wave));
        gainA = 1.0f / juce::jmax(0.05f, q->peak());
        a = std::move(q);
        cuts = x.wave.slices;
        if (! cuts.empty()) cuts.push_back(1.0f);
        n = true;
    }
    const auto& sp = x.page[4];
    auto o = sp.sp_on != 0 ? breakCols(c, juce::String(sp.sp_b)) : nullptr;
    if (o != b) { b = std::move(o); gainB = b != nullptr ? 1.0f / juce::jmax(0.05f, b->peak()) : 1.0f; n = true; }
    return n;
}
Role roleOf(uint8_t r) { return r & 2 ? Role::snare : r & 1 ? Role::kick : r & 4 ? Role::hat : Role::perc; }
const char* roleName(Role r, bool brief) { return r == Role::snare ? (brief ? "S" : "SNARE") : r == Role::kick ? (brief ? "K" : "KICK") : r == Role::hat ? (brief ? "H" : "HAT") : brief ? "P" : "PERC"; }

// ---- the break in hand ----
BreakView::BreakView(Ctx& cc) : Touch(cc)
{
    setName("break");
    setOpaque(true);
    help = { "THE BREAK", "Two bars, cut in slices. A click takes one; drag it onto a lane.", {}, { "SHIFT", "UP TO THERE", "CTRL", "ONE MORE" }, {} };
    board = std::make_unique<Board>(c, *this, Pics::PcModel | Pics::PcWave | Pics::PcBeat | (Pics::PcView << 3) | (Pics::PcView << 4));
    for (int k = 0; k < 1; ++k) board->watch(XModel::ad(3, 5, 5));   // (MIX, BRK MIX: its levels)
    lit.setName("slice lit");
    lit.draw = [](juce::Graphics& g, juce::Rectangle<float> r) { g.setColour(juce::Colours::white.withAlpha(0.13f)); g.fillRect(r); g.setColour(col(Role::ink)); g.fillRect(r.withHeight(2.0f)); };
    addChildComponent(lit);
    addChildComponent(head);
    cargo = [this] {
        Cargo k;
        const auto at = getMouseXYRelative().toFloat();
        const int s = under >= 0 ? under : sliceAt(at.x);
        if (s < 0 || mark > 0) return k;
        k.kind = Cargo::Slice, k.index = s;
        k.name = "SLICE " + juce::String(s + 1) + (pick.size() > 1 && pick.count(s) ? " AND " + juce::String((int) pick.size() - 1) + " MORE" : "");
        k.id = name ? name() : juce::String();
        k.role = roleOf(s < c.x.page[3].nsl ? c.x.page[3].role[s] : 8);
        // its picture: the slice's own wave
        if (pics.a != nullptr) {
            juce::Image im(juce::Image::ARGB, 116, 60, true);
            juce::Graphics g(im);
            g.addTransform(juce::AffineTransform::scale(2.0f));
            wave::Canvas cv(g, { 0.0f, 0.0f, 58.0f, 30.0f });
            wave::Ink ink;
            ink.solid = false, ink.gain = pics.gainA;
            cv.wave({ 0.0f, 0.0f, 58.0f, 30.0f }, pics.a->c.data(), pics.a->n(), (double) pics.cuts[(size_t) s] * pics.a->n(), (double) pics.cuts[(size_t) s + 1] * pics.a->n(), wave::style(wave::Breaks, c.x.m.wstyle), ink);
            k.picture = im, k.scale = 2.0f;
        }
        return k;
    };
    acts = [this] {
        MenuAsk a;
        a.title = "THE BREAK";
        Item l { .text = "HOW WAVES ARE DRAWN", .right = wave::names()[wave::picked(wave::Breaks)] };
        for (int i = 0; i < ui::WAVE_N; ++i) l.sub.push_back({ .text = wave::names()[i], .act = [this, i] { wave::pick(wave::Breaks, i); repaint(); }, .on = wave::picked(wave::Breaks) == i });
        a.items.push_back(std::move(l));
        return a;
    };
    board->told = [this](const XModel::Moved& m) { told(m); };
}
void BreakView::told(const XModel::Moved& m)
{
    bool n = false;
    if (m.has(Pics::PcWave | (Pics::PcView << 4))) { if (pics.take(c)) n = true, pick.clear(); }
    if (m.has(Pics::PcView << 3 | Pics::PcView << 4)) n = true;
    if (m.has(Pics::PcModel) && looks != wave::stamp()) n = true;
    if (roles && (m.settings || m.all)) n = true;
    if (n) { ++rev; repaint(); }
    if (m.has(Pics::PcBeat) || n) beat();
}
void BreakView::beat()
{
    const auto& b = c.x.beat;
    const bool on = b.playing != 0 && b.len > 1.0f && slices() > 0;
    if (! on) { head.away(); lit.setVisible(false); litNow = -1; return; }
    const float at = juce::jlimit(0.0f, 1.0f, b.pos / b.len);
    head.at(at * (float) getWidth(), 0, getHeight());
    int s = b.slice;
    if (s < 0 || s >= slices()) { s = 0; while (s + 1 < slices() && pics.cuts[(size_t) s + 1] <= at) ++s; }
    if (s != litNow) { litNow = s; lit.put(cell(s).getSmallestIntegerContainer()); }
}
juce::Rectangle<float> BreakView::cell(int s) const
{
    if (s < 0 || s >= slices()) return {};
    auto at = [&](int i) { return std::round((mark > 0 && i == mark ? markTo : pics.cuts[(size_t) i]) * (float) getWidth()); };
    return { at(s), 0.0f, at(s + 1) - at(s), (float) getHeight() };
}
int BreakView::sliceAt(float x) const { for (int i = 0; i < slices(); ++i) if (const auto r = cell(i); x >= r.getX() && x < r.getRight()) return i; return -1; }
int BreakView::markAt(float x) const
{
    if (! onMark) return -1;
    for (int i = 1; i < slices(); ++i) if (std::abs(pics.cuts[(size_t) i] * (float) getWidth() - x) <= 4.0f) return i;
    return -1;
}
void BreakView::choose(const std::set<int>& s) { if (pick == s) return; pick = s; ++rev; repaint(); }
void BreakView::byRole(bool b) { if (roles == b) return; roles = b; ++rev; repaint(); }
void BreakView::resized() { ++rev; litNow = -1; beat(); }
Help BreakView::helpNow()
{
    auto h = help;
    if (under >= 0) h.name = "SLICE " + juce::String(under + 1) + ", " + roleName(roleOf(under < c.x.page[3].nsl ? c.x.page[3].role[under] : 8));
    if (onMark) h.sentence = "Pull a mark to cut the break elsewhere. A click takes a slice; drag it onto a lane.";
    return h;
}
void BreakView::mouseMove(const juce::MouseEvent& e)
{
    setMouseCursor(markAt(e.position.x) > 0 ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
    if (const int s = sliceAt(e.position.x); s != under) { under = s; tell(); }
}
void BreakView::mouseDown(const juce::MouseEvent& e)
{
    mark = e.mods.isPopupMenu() ? -1 : markAt(e.position.x);
    marked = mark > 0;
    under = sliceAt(e.position.x);
    if (mark > 0) markTo = pics.cuts[(size_t) mark];
    Touch::mouseDown(e);
}
void BreakView::pull(const juce::MouseEvent& e)
{
    if (mark <= 0) return;
    const float w = (float) juce::jmax(1, getWidth()), gap = 0.004f;
    markTo = juce::jlimit(pics.cuts[(size_t) mark - 1] + gap, pics.cuts[(size_t) mark + 1] - gap, pics.cuts[(size_t) mark] + (float) e.getDistanceFromDragStartX() / w * (e.mods.isShiftDown() ? 0.1f : 1.0f));
    ++rev;
    repaint();
}
void BreakView::letGo(const juce::MouseEvent&)
{
    if (mark <= 0) return;
    const int m = std::exchange(mark, -1);
    if (std::abs(markTo - pics.cuts[(size_t) m]) > 1.0e-5f) { pics.cuts[(size_t) m] = markTo; if (onMark) onMark(m, markTo); }   // (drawn there at once; the break cut so comes after)
    ++rev;
    repaint();
}
void BreakView::click(const juce::MouseEvent& e)
{
    const int s = sliceAt(e.position.x);
    if (s < 0) return;
    if (e.mods.isShiftDown() && last >= 0) { if (! e.mods.isCommandDown()) pick.clear(); for (int i = juce::jmin(last, s); i <= juce::jmax(last, s); ++i) pick.insert(i); }
    else if (e.mods.isCommandDown()) { if (! pick.erase(s)) pick.insert(s); last = s; }
    else { const bool only = pick.size() == 1 && pick.count(s); pick.clear(); if (! only) pick.insert(s); last = s; }
    ++rev;
    repaint();
    if (onChoose) onChoose(pick);
}
void BreakView::paint(juce::Graphics& g)
{
    painted(*this);
    if (looks != wave::stamp()) looks = wave::stamp(), ++rev;
    still.draw(g, getLocalBounds(), rev, [this](juce::Graphics& q) { waves(q); }, true);
}
void BreakView::waves(juce::Graphics& g)
{
    const float h = (float) getHeight(), w = (float) getWidth();
    g.fillAll(col(Role::well));
    const int n = slices();
    if (n == 0 || pics.a == nullptr) { text(g, "THE BREAK IS BEING READ", { 14.0f, h * 0.5f - 9.0f, 220.0f, 18.0f }, 13.0f, Medium, Role::dim); return; }
    const auto ink = col(Role::ink), well = col(Role::well);
    const auto& rl = c.x.page[3];
    const auto& sp = c.x.page[4];
    auto role = [&](int i) { return roleOf(i < rl.nsl ? rl.role[i] : 8); };
    const juce::Rectangle<float> r(0.0f, TOP - 1.0f, w, h - TOP - FOOT + 2.0f);
    for (int i = 0; i < n; ++i) {
        const auto q = cell(i);
        g.setColour(pick.count(i) ? mix(well, ink, 0.17f) : mix(well, ink, i % 2 ? 0.015f : 0.035f));
        g.fillRect(q);
    }
    {
        float gain[3] = { 1.0f, 1.0f, 1.0f };
        const auto mixAd = XModel::ad(3, 5, 5);
        const bool act = roles && c.x.val(mixAd, 3) != "OFF";
        for (int j = 0; act && j < 3; ++j) { const auto q = XModel::read(c.x.val(mixAd, j)); gain[j] = c.x.val(mixAd, j) == "OFF" ? 0.0f : q.ok ? (float) std::pow(10.0, q.v / 20.0) : 1.0f; }
        const int st = wave::style(wave::Breaks, c.x.m.wstyle);
        wave::Canvas cv(g, r);
        for (int i = 0; i < n; ++i) {
            const auto q = cell(i);
            const auto rr = role(i);
            const float a0 = mark > 0 && i == mark ? markTo : pics.cuts[(size_t) i], a1 = mark > 0 && i + 1 == mark ? markTo : pics.cuts[(size_t) i + 1];
            wave::Ink k;
            k.solid = false;
            k.alpha = pick.empty() || pick.count(i) ? 1.0f : 0.75f;
            // (SPLIT: a bit a 16th of the loop says which break is heard there; the other one's own wave at the same place)
            const int s0 = juce::roundToInt(a0 * 32.0f), s1 = juce::jmax(s0 + 1, juce::roundToInt(a1 * 32.0f));
            for (int s = s0; s < s1; ++s) {
                const float f0 = a0 + (a1 - a0) * (float) (s - s0) / (float) (s1 - s0), f1 = a0 + (a1 - a0) * (float) (s + 1 - s0) / (float) (s1 - s0);
                const bool b = pics.b != nullptr && sp.sp_on != 0 && s < 32 && (sp.sp_mask >> s & 1u) != 0;
                const auto& cols = b ? *pics.b : *pics.a;
                k.gain = b ? pics.gainB : pics.gainA;
                if (roles) { k.flat = col(rr); if (rr != Role::perc) k.gain *= gain[rr == Role::kick ? 0 : rr == Role::snare ? 1 : 2]; else k.alpha = 0.6f; }
                cv.wave(r.withX(q.getX() + q.getWidth() * (float) (s - s0) / (float) (s1 - s0)).withWidth(q.getWidth() / (float) (s1 - s0)), cols.c.data(), cols.n(), (double) f0 * cols.n(), (double) f1 * cols.n(), st, k);
            }
        }
    }
    // SPLIT: which one is heard, over its steps
    if (pics.b != nullptr && sp.sp_on != 0)
        for (int s = 0; s < 32;) {
            int e = s;
            const bool b = (sp.sp_mask >> s & 1u) != 0;
            while (e < 32 && ((sp.sp_mask >> e & 1u) != 0) == b) ++e;
            const float x0 = std::round(w * (float) s / 32.0f), x1 = std::round(w * (float) e / 32.0f);
            g.setColour(mix(well, ink, b ? 0.62f : 0.3f));
            g.fillRect(x0, TOP - 3.0f, x1 - x0 - 1.0f, 2.0f);
            const auto t = fit({ juce::String(b ? sp.sp_b : sp.sp_a), b ? "B" : "A" }, x1 - x0 - 26.0f, 13.0f, Semi);
            const juce::Rectangle<float> z(x0 + 5.0f, TOP + 1.0f, width(t, 13.0f, Semi) + 8.0f, 16.0f);
            if (x1 - x0 > z.getWidth() + 8.0f) { g.setColour(well.withAlpha(0.8f)); g.fillRect(z); text(g, t, z.withTrimmedLeft(4.0f), 13.0f, Semi, b ? Role::ink : Role::mid); }
            s = e;
        }
    const bool room = w / (float) n >= 21.0f, brief = w / (float) n < width("SNARE", 13.0f, Bold) + 9.0f;
    for (int i = 0; i < n; ++i) {
        const auto q = cell(i);
        const auto rr = role(i);
        const bool in = pick.count(i) != 0;
        if (i > 0) { g.setColour(onMark ? ink.withAlpha(0.8f) : mix(well, ink, i % 4 ? 0.15f : 0.38f)); g.fillRect(q.getX() - 1.0f, onMark ? 0.0f : 0.0f, onMark ? 2.0f : 1.0f, h); }
        g.setColour(col(rr));
        g.fillRect(q.getX() + 1.0f, h - 3.0f, q.getWidth() - 2.0f, 3.0f);
        const juce::String t(roleName(rr, brief));
        if (width(t, 13.0f, Bold) <= q.getWidth() - 3.0f) text(g, t, { q.getX() + 6.0f, h - 19.0f, q.getWidth() - 4.0f, 15.0f }, 13.0f, Bold, rr);
        if (room || i % 2 == 0) text(g, juce::String(i + 1), { q.getX() + 6.0f, 1.0f, 24.0f, 16.0f }, 14.0f, Bold, in ? Role::ink : Role::value);
    }
    // the ones in hand: one white edge round each run of them
    g.setColour(ink);
    for (auto i = pick.begin(); i != pick.end();) {
        const int a = *i;
        int b = a;
        while (++i != pick.end() && *i == b + 1) ++b;
        g.drawRect(cell(a).getUnion(cell(b)), 2.0f);
    }
}

// ---- a file dropped in ----
DraftView::DraftView(Ctx& cc) : Touch(cc)
{
    setName("draft");
    setOpaque(true);
    help = { "THE FILE", "Pull BAR 1 to where the first bar begins. A click plays what would be cut.", {}, { "SHIFT", "FINER", "CTRL", "NOT ONTO A HIT" }, {} };
}
void DraftView::show(int d) { id = d, serial = 0, ready = bad = false, to = -1.0; cols.clear(); say = {}; ++rev; again(); repaint(); }
void DraftView::again()
{
    if (id == 0 || c.proc.ownBreaks == nullptr) return;
    OwnBreaks::Draft d;
    if (c.proc.ownBreaks->draftIfNew(id, serial, d)) {
        const bool was = ready;
        ready = d.state == OwnBreaks::Draft::Ready || d.state == OwnBreaks::Draft::Adding || d.state == OwnBreaks::Draft::Added;
        bad = d.state == OwnBreaks::Draft::Refused;
        const bool moved = std::abs(at - d.start) > 1.0e-6;
        bpm = d.bpm, at = d.start, len = d.seconds, bars = d.bars, say = d.say, cols = std::move(d.pic);
        if (! mine) to = -1.0;
        ++rev;
        repaint();
        if (onChange && (ready != was || moved || bad)) onChange();
    }
    if (! ready && ! bad && ! std::exchange(looks, true)) juce::Timer::callAfterDelay(60, [me = juce::Component::SafePointer<DraftView>(this)] { if (me != nullptr) me->looks = false, me->again(); });
}
double DraftView::start() const { return to >= 0.0 ? to : at; }
double DraftView::taken() const { return bpm > 0.0 ? bars * 240.0 / bpm : 0.0; }
float DraftView::xAt(double s) const { return 8.0f + (float) (s / juce::jmax(0.01, len)) * ((float) getWidth() - 16.0f); }
double DraftView::secondsAt(float x) const { return (double) (x - 8.0f) / juce::jmax(1.0, (double) getWidth() - 16.0) * len; }
void DraftView::mouseMove(const juce::MouseEvent& e) { setMouseCursor(ready && std::abs(e.position.x - xAt(start())) <= 7.0f ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor); }
void DraftView::mouseDown(const juce::MouseEvent& e)
{
    const float x = xAt(start());            // (its line, or its flag beside it)
    mine = ready && ! e.mods.isPopupMenu() && (std::abs(e.position.x - x) <= 7.0f || (e.position.y < 20.0f && e.position.x > x && e.position.x < x + 48.0f));
    to = -1.0;
    Touch::mouseDown(e);
}
void DraftView::pull(const juce::MouseEvent& e)
{
    if (! mine) return;
    to = juce::jlimit(0.0, juce::jmax(0.0, len - 0.05), at + (double) e.getDistanceFromDragStartX() / juce::jmax(1.0, (double) getWidth() - 16.0) * len * (e.mods.isShiftDown() ? 0.1 : 1.0));
    ++rev;
    repaint();
}
void DraftView::letGo(const juce::MouseEvent& e)
{
    if (! std::exchange(mine, false) || to < 0.0) return;
    if (c.proc.ownBreaks != nullptr) { at = to; c.proc.ownBreaks->setStart(id, to, ! e.mods.isCommandDown()); }
    again();
    juce::Timer::callAfterDelay(120, [me = juce::Component::SafePointer<DraftView>(this)] { if (me != nullptr) me->again(); });   // (onto the hit beside it)
    if (onChange) onChange();
}
void DraftView::click(const juce::MouseEvent&) { if (ready && c.proc.ownBreaks != nullptr) c.proc.ownBreaks->hear(id); }
void DraftView::paint(juce::Graphics& g) { painted(*this); still.draw(g, getLocalBounds(), rev, [this](juce::Graphics& q) { waves(q); }, true); }
void DraftView::waves(juce::Graphics& g)
{
    const auto well = col(Role::well), ink = col(Role::ink);
    const float w = (float) getWidth(), h = (float) getHeight(), top = 20.0f, mid = top + (h - top - 4.0f) * 0.5f, amp = (h - top - 4.0f) * 0.5f;
    g.fillAll(well);
    if (cols.size() < 4 || len <= 0.0) { if (id != 0) text(g, win::fit({ bad ? say : "THE FILE IS BEING READ", "NOT READ" }, w - 20.0f, 13.0f, Medium), { 10.0f, mid - 9.0f, w - 20.0f, 18.0f }, 13.0f, Medium, Role::value); return; }
    const float x0 = xAt(start()), x1 = juce::jmin(w - 8.0f, xAt(start() + taken()));
    if (ready) {
        g.setColour(mix(well, ink, 0.13f));
        g.fillRect(x0, top, x1 - x0, h - top);
        // its beats, its bars
        const double beat = 60.0 / juce::jmax(1.0, bpm);
        if (xAt(beat) - xAt(0.0) >= 4.0f)
            for (int i = 1; i < bars * 4; ++i) { const float x = std::round(xAt(start() + i * beat)); if (x < w - 8.0f) { g.setColour(mix(well, ink, i % 4 ? 0.28f : 0.55f)); g.fillRect(x, top, 1.0f, h - top); } }
    }
    const int n = (int) cols.size() / 2;
    float pk = 0.01f;
    for (float v : cols) pk = juce::jmax(pk, std::abs(v));
    juce::RectangleList<float> in, out;
    for (float x = 8.0f; x < w - 8.0f; x += 1.0f) {
        const int a = juce::jlimit(0, n - 1, (int) ((x - 8.0f) / (w - 16.0f) * (float) n)), b = juce::jlimit(a + 1, n, (int) std::ceil((x - 7.0f) / (w - 16.0f) * (float) n));
        float lo = 0.0f, hi = 0.0f;
        for (int i = a; i < b; ++i) lo = juce::jmin(lo, cols[(size_t) i * 2]), hi = juce::jmax(hi, cols[(size_t) i * 2 + 1]);
        const float y0 = mid - hi / pk * amp, y1 = mid - lo / pk * amp;
        (ready && x >= x0 && x < x1 ? in : out).addWithoutMerging({ x, y0, 1.0f, juce::jmax(1.0f, y1 - y0) });
    }
    g.setColour(mix(well, ink, 0.4f)); g.fillRectList(out);
    g.setColour(col(Role::brk)); g.fillRectList(in);
    if (! ready) return;
    g.setColour(ink);
    g.fillRect(x0 - 1.0f, 2.0f, 2.0f, h - 2.0f);
    const float fw = width("BAR 1", 13.0f, Bold) + 10.0f, fx = juce::jmin(x0 - 1.0f, w - fw);
    g.fillRect(fx, 2.0f, fw, 16.0f);
    text(g, "BAR 1", { fx + 5.0f, 2.0f, fw, 16.0f }, 13.0f, Bold, well);
    const auto t = juce::String(bars) + (bars > 1 ? " BARS, " : " BAR, ") + juce::String(bpm, 1) + " BPM";
    const float tw = width(t, 13.0f, Semi);
    if (tw + fw + 20.0f < w) text(g, t, { fx + fw + 8.0f + tw < w ? fx + fw + 8.0f : fx - tw - 8.0f, 2.0f, tw + 2.0f, 16.0f }, 13.0f, Semi, Role::value);
}

// ---- a lane's wave ----
LaneWave::LaneWave(Ctx& cc, Lane l) : c(cc), lane(l), view(cc.x, [this](const XModel::Moved& m) { told(m); })
{
    setName(l == Kick ? "kick lane" : "break lane");
    setInterceptsMouseClicks(false, false);
    setOpaque(true);
    view.show({}, Pics::PcModel | Pics::PcSeq | (l == Break ? Pics::PcLook | Pics::PcWave | Pics::PcView << 3 | Pics::PcView << 4 : 0u));
}
float LaneWave::xOf(double s) const { return (float) std::round(s * (double) getWidth() / (16.0 * nBars)); }
void LaneWave::plain(juce::Colour one, std::function<float(double, bool)> at)
{
    atX = std::move(at);
    only = one;
    setOpaque(false);                    // (what is behind it stays in sight)
    ++rev;
    repaint();
}
void LaneWave::named(bool b) { if (names == b) return; names = b; ++rev; repaint(); }
void LaneWave::hold(int a, int b) { if (h0 == a && h1 == b) return; h0 = a, h1 = b; ++rev; repaint(); }
void LaneWave::told(const XModel::Moved& m)
{
    const auto& q = c.x.seq;
    int b = fixedBars;
    if (b <= 0) { b = lane == Break ? 2 : 1; for (int j = 0; j < 4; ++j) b = juce::jmax(b, q.bars[j]); b = b > 2 ? 4 : b; }
    // (only what this lane shows: a snare's step isn't the kick's)
    uint64_t h = 1469598103934665603ull;
    auto add = [&](const void* p, size_t n) { auto* s = static_cast<const uint8_t*>(p); for (size_t i = 0; i < n; ++i) h = (h ^ s[i]) * 1099511628211ull; };
    add(&b, sizeof b);
    if (lane == Kick) {
        add(q.mask[0], sizeof q.mask[0]), add(q.sb[0], sizeof q.sb[0]), add(&q.bars[0], sizeof q.bars[0]);
        const float bpm = c.x.m.bpm > 0.0f ? c.x.m.bpm : 170.0f;
        add(&bpm, sizeof bpm), add(&c.x.m.kslot, sizeof c.x.m.kslot);
        int l = 4000;
        for (int z : { 2300, 1600, 1150, 800, 550, 380 }) if ((double) z >= 60000.0 / bpm + 8.0) l = z;
        if (const Pics::PicAsk a { .of = Pics::PicAsk::InHand, .ms = l, .n = 700 }; a.key() != asked.key() || m.all) { asked = a; view.pictures({ a }); }
        if (auto p = c.x.pic(asked); p != nullptr) pic = p;
        const auto* p = pic.get();
        add(&p, sizeof p);
    } else {
        pics.take(c);
        add(c.x.look.s, sizeof c.x.look.s), add(c.x.page[3].role, sizeof c.x.page[3].role), add(&pics.serial, sizeof pics.serial);
        for (int s = 0; s < 32; ++s) add(q.brk[s], 3);
        const auto* p = pics.b.get();
        add(&p, sizeof p);
    }
    if (h == was) return;
    was = h, nBars = b, ++rev;
    repaint();
}
void LaneWave::paint(juce::Graphics& g)
{
    painted(*this);
    if (looks != wave::stamp()) looks = wave::stamp(), ++rev;
    still.draw(g, getLocalBounds(), rev, [this](juce::Graphics& q) { if (lane == Kick) kicks(q); else pieces(q); }, only.isTransparent());
}
void LaneWave::kicks(juce::Graphics& g)
{
    const auto well = col(Role::well), ink = col(Role::ink), red = col(Role::kick);
    const float h = (float) getHeight(), w = (float) getWidth();
    const auto& q = c.x.seq;
    const int all = 16 * nBars, own = 16 * juce::jlimit(1, 4, q.bars[0]);
    g.fillAll(well);
    for (int i = 0; i < all; ++i) {
        const float x = xOf(i), x1 = xOf(i + 1) - (i % 4 == 3 ? 2.0f : 1.0f);
        g.setColour(mix(well, ink, i % 16 < 8 ? 0.085f : 0.055f));
        g.fillRect(x, 0.0f, x1 - x, h);
        if (i % 4 == 0) { g.setColour(mix(well, ink, 0.16f)); g.fillRect(x, 0.0f, x1 - x, 1.0f); }
    }
    struct Hit { double at, len; bool again; };
    std::vector<Hit> v;
    for (int i = 0; i < all; ++i) {
        const int s = i % own;
        if ((q.mask[0][s >> 4] >> (s & 15) & 1) == 0) continue;
        const int n = 1 + (q.sb[0][s] & 3);
        for (int j = 0; j < n; ++j) v.push_back({ i + (double) j / n, 1.0 / n, i >= own });
    }
    const double st = 15000.0 / juce::jlimit(20.0, 400.0, c.x.m.bpm > 0.0f ? (double) c.x.m.bpm : 170.0);
    {
        // what rings after each hit, up to the next one, which cuts it
        wave::Canvas cv(g, getLocalBounds().toFloat());
        for (size_t i = 0; pic != nullptr && i < v.size(); ++i) {
            const double a = v[i].at + v[i].len, b = i + 1 < v.size() ? v[i + 1].at : (double) all;
            const float x0 = xOf(a), x1 = xOf(b) - 1.0f;
            if (x1 - x0 < 2.0f) continue;
            const double per = (double) pic->n / pic->ms, late = wave::onset(*pic);
            wave::Ink k;
            k.flat = mix(well, red, 0.48f), k.body = 1.0f, k.bodyMs = 24.0f, k.msPerPx = (float) (st * (b - a) / (x1 - x0)), k.gain = 0.96f / juce::jmax(0.05f, pic->peak);
            if (v[i].again) k.flat = mix(well, red, 0.3f);
            cv.wave({ x0, 1.0f, x1 - x0, h - 2.0f }, pic->c.data(), pic->n, ((a - v[i].at) * st + late) * per, ((b - v[i].at) * st + late) * per, 0, k);
        }
    }
    for (auto& t : v) {
        const float x0 = xOf(t.at), x1 = juce::jmax(x0 + 2.0f, xOf(t.at + t.len) - 1.0f);
        g.setColour(t.again ? mix(well, red, 0.6f) : red);
        g.fillRect(x0, 0.0f, x1 - x0, h);
    }
    if (own < all) text(g, "AGAIN", { xOf(own) + 5.0f, 1.0f, 50.0f, 14.0f }, 13.0f, Semi, well.getPerceivedBrightness() > 0.5f ? Role::ink : Role::value);
    if (h0 >= 0) { g.setColour(ink); g.drawRect(juce::Rectangle<float>(xOf(h0), 0.0f, xOf(h1 + 1) - xOf(h0), h).getIntersection({ 0.0f, 0.0f, w, h }), 2.0f); }
}
void LaneWave::pieces(juce::Graphics& g)
{
    const auto well = col(Role::well), ink = col(Role::ink);
    const float h = (float) getHeight(), w = (float) getWidth(), sw = w / (16.0f * (float) nBars);
    const bool bare = ! only.isTransparent();
    if (! bare) g.fillAll(well);
    const int n = (int) pics.cuts.size() - 1;
    const auto& L = c.x.look;
    const auto& q = c.x.seq;
    const auto& rl = c.x.page[3];
    if (pics.a == nullptr || n <= 0) return;
    // its pieces: each from the step that starts it to the next one that does
    struct Piece { int a, e, slice, reps; bool rev, b, own, stop; uint8_t roll; };
    std::vector<Piece> v;
    for (int s = 0; s < 32; ++s) {
        const auto& t = L.s[s];
        if (t.slice == -2 && ! v.empty()) { v.back().e = s + 1; continue; }
        const auto* k = q.brk[s];
        v.push_back({ s, s + 1, t.slice == -2 ? juce::jmin(n - 1, s * n / 32) : (int) t.slice, juce::jmax(1, (int) t.reps), t.rev != 0, t.b != 0, t.who != 0 || k[0] != 1 || (k[2] & 7) != 0, t.stop != 0, t.roll });
    }
    const float top = bare ? 0.0f : h > 34.0f ? 14.0f : 0.0f, foot = bare ? 0.0f : names && h > 34.0f ? 16.0f : 3.0f;
    const juce::Rectangle<float> r(0.0f, top, w, h - top - foot);
    auto X = [&](double step, bool end) { return bare && atX ? atX(step, end) : xOf(step); };
    const int st = wave::style(wave::Breaks, c.x.m.wstyle);
    const int loops = juce::jmax(1, nBars / 2);
    auto role = [&](int s) { return s < 0 ? Role::N : roleOf(s < rl.nsl ? rl.role[s] : 8); };
    for (int lp = 0; lp < loops && ! bare; ++lp)
        for (auto& p : v) {
            const float x0 = xOf(lp * 32 + p.a), x1 = xOf(lp * 32 + p.e);
            g.setColour(mix(well, ink, p.own ? 0.17f : (p.a / 2) % 2 ? 0.015f : 0.035f));
            g.fillRect(x0, 0.0f, x1 - x0, h);
        }
    {
        wave::Canvas cv(g, r);
        for (int lp = 0; lp < loops; ++lp)
            for (auto& p : v) {
                if (p.slice < 0 || p.slice >= n) continue;
                const auto& cols = p.b && pics.b != nullptr ? *pics.b : *pics.a;
                const float x0 = X(lp * 32 + p.a, false), x1 = X(lp * 32 + p.e, true);
                wave::Ink k;
                k.flat = only;
                k.solid = false, k.alpha = lp > 0 && ! bare ? 0.5f : 1.0f, k.gain = p.b && pics.b != nullptr ? pics.gainB : pics.gainA;
                const double len = (double) (p.e - p.a) / 32.0 / p.reps, a = pics.cuts[(size_t) p.slice], b = juce::jmin(1.0, a + len);
                for (int j = 0; j < p.reps; ++j) {
                    const float y0 = x0 + (x1 - x0) * (float) j / (float) p.reps, y1 = x0 + (x1 - x0) * (float) (j + 1) / (float) p.reps;
                    cv.wave(r.withX(y0).withRight(y1), cols.c.data(), cols.n(), (p.rev ? b : a) * cols.n(), (p.rev ? a : b) * cols.n(), st, k);
                }
            }
    }
    if (bare) return;
    for (int lp = 0; lp < loops; ++lp)
        for (auto& p : v) {
            const float x0 = xOf(lp * 32 + p.a), x1 = xOf(lp * 32 + p.e), a = lp > 0 ? 0.5f : 1.0f;
            const auto rr = role(p.slice);
            if (rr != Role::N) { g.setColour(col(rr).withMultipliedAlpha(a)); g.fillRect(x0 + 1.0f, h - 2.0f, x1 - x0 - 2.0f, 2.0f); }
            for (int j = 1; j < p.reps; ++j) { g.setColour(ink.withAlpha(0.85f * a)); g.fillRect(std::round(x0 + (x1 - x0) * (float) j / (float) p.reps), top, 1.0f, h - top - foot); }
            if (p.own) { g.setColour(mix(well, ink, 0.45f).withMultipliedAlpha(a)); g.drawRect(juce::Rectangle<float>(x0, 0.0f, x1 - x0, h), 1.0f); }
            else { g.setColour(juce::Colour(0xff090909).withAlpha(0.6f)); g.fillRect(x1 - 1.0f, 0.0f, 1.0f, h); }
            if (top > 0.0f && (p.own || names) && (lp == 0 || p.own)) {
                // its number, a mark when it goes backwards, how many times
                const auto cc = col(Role::ink).withMultipliedAlpha(lp > 0 ? 0.7f : 1.0f);
                const auto t = p.slice < 0 ? juce::String(x1 - x0 > 34.0f ? "REST" : "-") : juce::String(p.slice + 1);
                float x = x0 + 4.0f;
                text(g, t, { x, 0.0f, x1 - x, 14.0f }, 13.0f, Bold, cc);
                x += width(t, 13.0f, Bold) + 3.0f;
                if (p.rev && x + 6.0f < x1) { juce::Path z; z.addTriangle(x + 6.0f, 3.0f, x + 6.0f, 11.0f, x, 7.0f); g.setColour(cc); g.fillPath(z); x += 8.0f; }
                if (p.reps > 1) { const auto m = "X" + juce::String(p.reps); const float mw = width(m, 13.0f, Bold); if (x + mw + 3.0f <= x1) text(g, m, { x1 - mw - 4.0f, 0.0f, mw + 2.0f, 14.0f }, 13.0f, Bold, cc); }
            }
            if (foot > 4.0f && rr != Role::N) { const juce::String t(roleName(rr, sw * 2.0f < width("SNARE", 13.0f, Bold) + 6.0f)); if (width(t, 13.0f, Bold) < x1 - x0 - 2.0f) text(g, t, { x0 + 4.0f, h - 17.0f, x1 - x0, 14.0f }, 13.0f, Bold, col(rr).withMultipliedAlpha(a)); }
        }
    if (loops > 1 && top > 0.0f && (v.empty() || ! v[0].own)) text(g, "AGAIN", { xOf(32) + 4.0f, 0.0f, 50.0f, 14.0f }, 13.0f, Semi, Role::mid);
    if (h0 >= 0) { g.setColour(ink); g.drawRect(juce::Rectangle<float>(xOf(h0), 0.0f, xOf(h1 + 1) - xOf(h0), h).getIntersection({ 0.0f, 0.0f, w, h }), 2.0f); }
}
}
