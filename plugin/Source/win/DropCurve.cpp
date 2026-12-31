// The drop in hand, bar by bar (Curves.h), and the pictures by their names.
#include "Curves.h"
#include "Live.h"

namespace win
{
using P = LoafBreakerProcessor;
namespace
{
const XModel::Ad EN = XModel::ad(3, 8, 10), BU = XModel::ad(3, 8, 4), SO = XModel::ad(3, 8, 6), AF = XModel::ad(3, 8, 2);
juce::Colour faint(float t) { return mix(col(Role::well), col(Role::ink), t); }
int gap16(const juce::String& s) { return s == "1/16" ? 1 : s == "1/8" ? 2 : s == "1 BEAT" || byChance(s) ? 4 : s == "1/2 BAR" ? 8 : s == "1 BAR" ? 16 : 0; }
int fx16(const juce::String& s) { return s == "1 BEAT" ? 4 : s == "1/2 BAR" ? 8 : s == "1 BAR" ? 16 : s == "2 BARS" ? 32 : 128; }   // (drop2.c, DF_LEN)
}
std::vector<Struck> DropCurve::roll(const juce::String& style, int len, int gap)
{
    std::vector<Struck> v;
    const auto w = rollsOf(style);
    if ((! w.snare && ! w.kick) || len <= 0) return v;
    const bool k = ! w.snare, both = w.snare && w.kick;
    for (int s = 0; s < len; ++s) {
        const int q = s * 4 / len, div = q < 1 ? 4 : q < 2 ? 2 : 1;
        if (s % div || len - s <= gap) continue;
        Struck h;
        h.at = (float) s, h.len = q >= 3 ? 0.5f : (float) div;
        h.lane = k || (both && ! (s / div & 1)) ? Struck::Kick : Struck::Snare;
        if (h.lane == Struck::Kick) h.len = juce::jmin(2.0f, (float) div);
        v.push_back(h);
        if (q >= 3 && h.lane == Struck::Snare) h.at += 0.5f, v.push_back(h);   // (32nds: the snare's second)
    }
    return v;
}
double DropCurve::sweepHz(const juce::String& k, double p) { return k == "HIGH-PASS" ? 30.0 * std::exp2(p * 6.5) : k == "LOW-PASS" ? 18000.0 * std::exp2(-p * 5.5) : 0.0; }

DropCurve::DropCurve(Ctx& cc, Form f) : Curve(cc, "drop", f, f == Form::Full ? (uint32_t) (P::PcDrop | P::PcBeat) : 0u),
                                        here([](juce::Graphics& g, juce::Rectangle<float> r) { g.setColour(col(Role::ink)); g.fillRect(r.withSizeKeepingCentre(2.0f, r.getHeight())); })
{
    help = { "DROP", "The bars before the drop, then what it brings.", {}, {}, {} };
    watch(BU), watch(SO), watch(AF), watch(EN);
    addChildComponent(here);
    if (! full()) return;
    auto upIn = [this](int r) { return [this, r](juce::Point<float> p) { const auto q = row(r); return juce::jlimit(0.0f, 1.0f, (q.getBottom() - p.y) / q.getHeight()); }; };
    riser = &handle(nullptr, knob(c, SO, 0), Role::fx, "DROP", { "RISER" });
    riser->before = true;                // (the drop and its crash are at its right)
    riser->help.sentence = "How loud the noise that climbs with the build is.";
    // (on its climb, where the gap begins)
    auto till = [this] { const auto& d = data(); return d.size() > 2 && d[0] > 0.0f ? (d[0] - d[1]) / d[0] : 1.0f; };
    riser->toY = [this, till](juce::Point<float> p) { const auto q = row(2); return juce::jlimit(0.0f, 1.0f, (q.getBottom() - p.y) / (q.getHeight() * juce::jmax(0.1f, till() * till()))); };
    riser->where = [this, till] { const auto q = row(2); const float t = till(); return juce::Point<float>(juce::jmin(x1() - 12.0f, x0() + t * (x1() - x0())), q.getBottom() - at(SO, 0) * t * t * q.getHeight()); };
    crash = &handle(nullptr, knob(c, AF, 3), Role::ink, "DROP", { "CRASH" });
    crash->help.sentence = "How loud the crash on the drop is.";
    crash->toY = upIn(2);
    crash->where = [this] { const auto q = row(2); return juce::Point<float>(x1() + 14.0f, q.getBottom() - at(AF, 3) * q.getHeight()); };
}
DropCurve::~DropCurve() = default;
juce::Rectangle<float> DropCurve::row(int i) const
{
    const float y = full() ? 22.0f : 2.0f, h = ((float) getHeight() - y - (full() ? 4.0f : 2.0f)) / 3.0f;
    return { x0(), y + (float) i * h + (full() ? 2.0f : 1.0f), x1() - x0(), h - (full() ? 4.0f : 2.0f) };
}
void DropCurve::told(const XModel::Moved& m)
{
    if (! full() || ! m.has(P::PcBeat | P::PcDrop)) return;
    const float p = c.x.beat.drop;
    if (bars <= 0 || c.x.drop.state != 2 || p <= 0.0f) { here.setVisible(false); return; }
    const juce::Rectangle<int> r(juce::roundToInt(x0() + p * (x1() - x0())) - 2, 20, 4, getHeight() - 22);
    if (! here.isVisible() || here.getBounds() != r) here.put(r);
}
void DropCurve::read(std::vector<float>& d)
{
    bars = c.x.val(BU, 0).getIntValue();
    // (31 Dec 2026) by chance: what was drawn, once it is said (a build going on)
    const auto& o = c.x.drop;
    const auto said = [&](int l, XModel::Ad a, int k) { return o.know[l] == 2 ? juce::String::fromUTF8(o.word[l]).trim() : c.x.val(a, k); };
    const auto style = said(LB_DR_ROLL, BU, 1), sw = said(LB_DR_SWEEP, BU, 2), gap = said(LB_DR_GAP, BU, 3), keep = said(LB_DR_IN_GAP, EN, 2);
    const int len = bars * 16, gp = juce::jmin(len, gap16(gap));
    const auto rolls = rollsOf(style);
    d.push_back((float) len), d.push_back((float) gp);
    const auto h = roll(style, len, keep == "DRUMS" || keep == "FAKE+DRUMS" ? 0 : gp);
    d.push_back((float) h.size());
    for (const auto& s : h) d.push_back(s.at), d.push_back((float) s.lane);
    // the break's: as it is (an eighth each), or rolled with them; STUTTER the break itself
    const int from = rolls.stutter || rolls.brk ? 0 : len, stop = keep == "BREAK" || keep == "FAKE+BRK" ? len : len - gp;
    std::vector<float> b;
    for (int s = 0; s < stop; ++s) {
        const int q = len > 0 ? s * 4 / len : 0, div = s < from ? 2 : q < 1 ? 4 : q < 2 ? 2 : 1;
        if (s % div) continue;
        b.push_back((float) s);
        if (s >= from && q >= 3) b.push_back((float) s + 0.5f);
    }
    d.push_back((float) b.size());
    d.insert(d.end(), b.begin(), b.end());
    for (int i = 0; i <= 64; ++i) d.push_back(len > 0 ? (float) sweepHz(sw, i / 64.0) : 0.0f);
    d.push_back(at(SO, 0)), d.push_back(at(AF, 3)), d.push_back((float) c.x.drop.to), d.push_back(c.x.drop.empty ? 1.0f : 0.0f), d.push_back((float) c.x.drop.state);
    d.push_back((float) (style + sw + keep + c.x.val(AF, 0) + c.x.val(AF, 1) + c.x.val(AF, 2)).hashCode() * 1.0e-6f);
    // (30 Dec 2026) its EFFECT, up to the GAP: how long (0 none); the FAKE's hit in the GAP: how long, 1 it is sure; the pattern by chance; the kick by chance, and which once it is drawn
    const auto fx = said(LB_DR_EFFECT, EN, 0);
    const bool some = fx.isNotEmpty() && fx != "NONE", faked = gp > 0 && (keep.startsWith("FAKE") || byChance(keep));
    d.push_back(some ? (float) juce::jlimit(0, juce::jmax(0, len - gp - 1), fx16(c.x.val(EN, 1))) : 0.0f);
    d.push_back(! faked ? 0.0f : gp > 7 ? 4.0f : juce::jmax(1.0f, (float) (gp / 2))), d.push_back(byChance(keep) ? 0.0f : 1.0f);
    d.push_back(o.chance ? (float) o.on[LB_DR_PATTERN] : 0.0f), d.push_back(o.know[LB_DR_KICK] == 0 ? 0.0f : o.know[LB_DR_KICK] == 1 ? 1.0f : 1.0f + (float) o.place[LB_DR_KICK]);
    d.push_back((float) (fx + said(LB_DR_ENTRY, EN, 3) + juce::String((int) o.on[LB_DR_KICK]) + "/" + juce::String((int) o.on[LB_DR_ROLL]) + "/" + juce::String((int) o.on[LB_DR_EFFECT])).hashCode() * 1.0e-6f);
    if (riser != nullptr) riser->setVisible(len > 0);
}
void DropCurve::draw(juce::Graphics& g, juce::Rectangle<float> r)
{
    const float a = x0(), b = x1(), w = r.getWidth(), h = r.getHeight();
    const int len = (int) now[0], gp = (int) now[1], n = (int) now[2];
    const float* hits = now.data() + 3;
    const int nb = (int) hits[n * 2];
    const float* brk = hits + n * 2 + 1;
    const float* sw = brk + nb;
    const float rise = sw[65], cr = sw[66];
    const int to = (int) sw[67];
    const bool empty = sw[68] > 0.5f, going = sw[69] > 0.5f, asked = going && sw[69] < 1.5f;
    const float fxl = sw[71], fkl = sw[72];
    const bool sure = sw[73] > 0.5f, chance = sw[74] > 0.5f;
    const int any = (int) sw[74], drawn = (int) sw[75];   // (0: always its one; 1: not drawn yet; else 1 + the kick)
    auto xs = [&](float t) { return a + (b - a) * t / (float) juce::jmax(1, len); };
    if (full()) {
        static const char* const NM[3] = { "DRUMS", "BREAK", "SWEEP" };
        for (int i = 0; i < 3; ++i) text(g, NM[i], { 6.0f, row(i).getY(), 50.0f, row(i).getHeight() }, 13.0f, Semi, Role::mid, juce::Justification::centredLeft);
    }
    if (len == 0) {
        if (full()) text(g, "NO BUILD: IT DROPS AT THE LOOP'S END", { a, 22.0f, b - a, h - 26.0f }, 13.0f, Bold, Role::ink, juce::Justification::centred);
        else { g.setColour(faint(0.2f)); g.fillRect(a, h * 0.5f, b - a, 1.0f); }
    }
    else {
        const float px = (b - a) / (float) len;
        for (int i = 0; i < 3; ++i) { g.setColour(faint(0.045f)); g.fillRect(row(i)); }
        const auto r0 = row(0), r1 = row(1), r2 = row(2);
        for (int i = 0; i < n; ++i) {    // (louder and louder is not so: each as loud; closer and closer)
            const bool k = (int) hits[i * 2 + 1] == Struck::Kick;
            const float bw = juce::jlimit(1.0f, 5.0f, px * 0.45f - 0.2f), y = r0.getHeight();
            g.setColour(col(k ? Role::kick : Role::snare));
            g.fillRect(xs(hits[i * 2]), k ? r0.getY() + y * 0.3f : r0.getY(), bw, k ? y * 0.7f : y);
        }
        if (const auto& o = c.x.drop; full() && o.know[LB_DR_ROLL] == 1)   // (not drawn yet: how many it draws from)
            text(g, fit({ "ONE OF " + juce::String((int) o.on[LB_DR_ROLL]) + " ROLLS, DRAWN AS IT BEGINS", "ONE OF " + juce::String((int) o.on[LB_DR_ROLL]) + " ROLLS" }, xs((float) (len - gp)) - a - 8.0f, 13.0f, Semi), r0.withRight(xs((float) (len - gp))), 13.0f, Semi, Role::ink, juce::Justification::centred);
        g.setColour(col(Role::brk));
        for (int i = 0; i < nb; ++i) { const float q = r1.getHeight() * (0.55f + 0.45f * (float) (((int) brk[i] * 7) % 5) / 4.0f); g.fillRect(xs(brk[i]), r1.getBottom() - q, juce::jlimit(1.0f, 5.0f, px * 0.45f - 0.2f), q); }
        // the noise that climbs, the filter over it
        if (rise > 0.0f) {
            juce::Path p;
            const float e = xs((float) (len - gp));
            p.startNewSubPath(a, r2.getBottom());
            for (int i = 0; i <= 32; ++i) { const float t = (float) i / 32.0f * (e - a) / (b - a); p.lineTo(a + t * (b - a), r2.getBottom() - t * t * rise * r2.getHeight()); }
            p.lineTo(e, r2.getBottom());
            p.closeSubPath();
            g.setColour(wash(Role::fx, 0.4f));
            g.fillPath(p);
        }
        if (sw[0] > 0.0f) curve::path(g, sw, 65, [&](int i, float hz) { return juce::Point<float>(a + (float) i / 64.0f * (b - a), r2.getBottom() - 1.0f - (float) (std::log(juce::jmax(20.0f, hz) / 20.0f) / std::log(1000.0)) * (r2.getHeight() - 2.0f)); }, col(Role::ink), full() ? 2.0f : 1.5f);
        if (gp > 0) {
            const juce::Rectangle<float> q(xs((float) (len - gp)), full() ? 20.0f : 2.0f, b - xs((float) (len - gp)), h - (full() ? 22.0f : 4.0f));
            g.setColour(faint(0.25f)); g.fillRect(q.getX() - 1.0f, q.getY(), 1.0f, q.getHeight());
        }
        if (fkl > 0.0f) { g.setColour(sure ? col(Role::kick) : wash(Role::kick, 0.5f)); g.fillRect(xs((float) (len - gp)), r0.getY(), juce::jmax(2.0f, px * fkl - 1.0f), r0.getHeight()); }
        if (fxl > 0.0f) {                    // (its effect: a strip under the build, its name in it, else before it)
            const float e = xs((float) (len - gp)), f = xs((float) len - (float) gp - fxl), sh = juce::jmin(full() ? 17.0f : 5.0f, r2.getHeight());
            const juce::Rectangle<float> q(f, r2.getBottom() - sh, e - f, sh);
            g.setColour(col(Role::accent)); g.fillRect(q);
            if (full() && sh > 14.0f) {
                const auto& o = c.x.drop;
                const auto t = o.know[LB_DR_EFFECT] == 1 ? "ONE OF " + juce::String((int) o.on[LB_DR_EFFECT]) : juce::String::fromUTF8(o.word[LB_DR_EFFECT]).trim();
                const float tw0 = width(t, 13.0f, Bold) + 8.0f;
                if (tw0 <= q.getWidth()) text(g, t, q, 13.0f, Bold, onto(col(Role::well), col(Role::accent)), juce::Justification::centred);
                else if (f - a > tw0) { const juce::Rectangle<float> p(f - tw0, q.getY(), tw0, sh); g.setColour(col(Role::well)); g.fillRect(p); text(g, t, p, 13.0f, Bold, Role::accent, juce::Justification::centred); }
            }
        }
        for (int k = 0; full() && k < len / 16; ++k) {
            const float x = xs((float) (k * 16)), bw = (b - a) / (float) (len / 16);
            g.setColour(faint(k ? 0.22f : 0.0f)); g.fillRect(std::round(x), 20.0f, 1.0f, h - 22.0f);
            const bool gapped = gp > 0 && k == len / 16 - 1 && bw < 90.0f;
            if (! gapped) text(g, fit({ "BAR " + juce::String(k + 1), juce::String(k + 1) }, bw - 6.0f, 13.0f, Medium), { x + 4.0f, 2.0f, bw - 4.0f, 17.0f }, 13.0f, Medium, Role::dim, juce::Justification::centredLeft);
        }
        if (full() && gp > 0) text(g, "GAP", { xs((float) (len - gp)) - 60.0f, 2.0f, 60.0f + (b - xs((float) (len - gp))) - 5.0f, 17.0f }, 13.0f, Semi, Role::mid, juce::Justification::centredRight);
    }
    // the drop, its crash, what it brings
    g.setColour(empty ? col(Role::bad) : col(Role::ink));
    g.fillRect(std::round(b), full() ? 20.0f : 2.0f, full() ? 3.0f : 2.0f, h - (full() ? 22.0f : 4.0f));
    const auto q = row(2).withX(b + 4.0f).withWidth(w - b - 8.0f);
    if (cr > 0.0f) {
        g.setColour(faint(0.4f));
        for (float x = 0.0f; x < q.getWidth(); x += 2.0f) { const float y = std::exp(-x / q.getWidth() * 2.2f) * cr * q.getHeight() * (0.8f + 0.2f * std::sin(x * 1.7f)); g.fillRect(q.getX() + x, q.getBottom() - y, 1.0f, y); }
    }
    if (! full()) return;
    const float tx = b + 10.0f, tw = w - tx - 4.0f;
    text(g, asked ? "ASKED" : "DROP", { b, 1.0f, tw, 18.0f }, 14.0f, Bold, going ? Role::accent : Role::ink, juce::Justification::centredLeft);
    text(g, fit(chance ? any > 1 ? juce::StringArray { "ONE OF " + juce::String(any) + " PATTERNS", "ONE OF " + juce::String(any), "ANY" } : juce::StringArray { "RANDOM", "ANY" } : juce::StringArray { "PATTERN " + juce::String(to + 1), "P" + juce::String(to + 1) }, tw, 15.0f, Bold), { tx, row(0).getY(), tw, 18.0f }, 15.0f, Bold, Role::value, juce::Justification::centredLeft);
    if (row(1).getHeight() < 16.0f) return;
    juce::String s = empty ? juce::String("EMPTY") : drawn > 1 ? "KICK " + juce::String(drawn - 1) : drawn > 0 ? "ONE OF " + juce::String((int) c.x.drop.on[LB_DR_KICK]) + " KICKS" : c.x.val(AF, 1) != "SAME" ? c.x.val(AF, 1) : c.x.val(AF, 2) != "SAME" ? c.x.val(AF, 2) : juce::String("SAME KICK");
    text(g, fit({ s, s.replace("ONE OF ", ""), "" }, tw, 13.0f, Semi), { tx, row(1).getY(), tw, 17.0f }, 13.0f, Semi, empty ? Role::bad : Role::mid, juce::Justification::centredLeft);
}

std::unique_ptr<juce::Component> picture(Ctx& c, const juce::String& k, XModel::Ad a, Form f)
{
    if (k == "EQ PRE" || k == "PRE EQ") return std::make_unique<Eq>(c, Eq::Pre, f);
    if (k == "EQ MID" || k == "MID EQ") return std::make_unique<Eq>(c, Eq::Mid, f);
    if (k == "EQ KICK" || k == "KICK EQ") return std::make_unique<Eq>(c, Eq::Kick, f);
    if (k == "EQ") return a.kind == 1 && (a.a == 89 || a.a == 90 || a.a == 92) ? std::make_unique<Eq>(c, a.a == 89 ? Eq::Pre : a.a == 90 ? Eq::Mid : Eq::Kick, f) : std::make_unique<Eq>(c, Eq::Pre, f);
    if (k == "WAVE") return std::make_unique<Shaper>(c, f);
    if (k == "HARM") return std::make_unique<Harm>(c, f);
    if (k == "ENV") return std::make_unique<Env>(c, f);
    if (k == "XSUB") return std::make_unique<SubSplit>(c, f);
    if (k == "PITCH") return std::make_unique<Pitch>(c, f);
    if (k == "FX") return std::make_unique<Fx>(c, a, f);
    if (k == "ROOM" || k == "SPACE") return std::make_unique<Space>(c, f);
    if (k == "BRK MIX") return std::make_unique<BreakMix>(c, f);
    if (k == "SPLIT") return std::make_unique<Split>(c, f);
    if (k == "FILL") return std::make_unique<Fill>(c, f);
    if (k == "CHAOS") return std::make_unique<Chaos>(c, f);
    if (k == "DUCK") return std::make_unique<Duck>(c, f);
    if (k == "OUT") return std::make_unique<Duck>(c, Form::Full, true);
    if (k == "CROSS") return std::make_unique<Cross>(c, f);
    if (k == "DROP") return std::make_unique<DropCurve>(c, f);
    return {};
}
} // namespace win
