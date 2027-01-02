// PATTERN's panels (2 Jan 2027): THIS PATTERN, five tabs (the lane in hand, what the pattern brings, COPY and CLEAR, its files for the DAW, the chains), the sixty-four
// patterns, a step's slice. All half a panel over the lower lanes: the patterns and the lane in hand stay in sight above them.
#include "ClearPattern.h"
#include "Main.h"
#include "Menu.h"

namespace win::clear
{
using P = LoafBreakerProcessor;
namespace
{
int sz(const Measure& z, float small, float large) { return juce::roundToInt(small + (large - small) * z.t); }
juce::String Pn(int p) { return "P" + juce::String(p + 1); }
// a break's name without its tempo
juce::String bare(const juce::String& s) { const auto l = s.fromLastOccurrenceOf(" ", false, false); return l.isNotEmpty() && l.containsOnly("0123456789") && s.containsChar(' ') ? s.upToLastOccurrenceOf(" ", false, false) : s; }
// n of them in r, so many across
juce::Rectangle<int> cellOf(juce::Rectangle<int> r, int i, int across, int down, int g)
{
    const int x = i % across, y = i / across;
    const int a = x * (r.getWidth() + g) / across, b = (x + 1) * (r.getWidth() + g) / across - g, e = y * (r.getHeight() + g) / down, f = (y + 1) * (r.getHeight() + g) / down - g;
    return { r.getX() + a, r.getY() + e, b - a, f - e };
}
// the order the slices are played in: a bar a slice, as high as it is late in the break
void stairs(juce::Graphics& g, juce::Rectangle<float> r, const XModel& x, bool asRecorded, juce::Colour cc)
{
    g.setColour(cc);
    const float w = r.getWidth() / 32.0f;
    const int n = juce::jmax(1, (int) x.page[3].nsl);
    for (int i = 0; i < 32;) {
        int e = i + 1, s = i / 2;
        if (asRecorded || x.look.n <= 0) e = i / 2 * 2 + 2, s = i * n / 32;
        else { s = x.look.s[i].slice; while (e < 32 && x.look.s[e].slice == -2) ++e; }
        if (s >= 0) { const float h = r.getHeight() * (0.16f + 0.84f * (float) (s + 1) / (float) n); g.fillRect(r.getX() + (float) i * w, r.getBottom() - h, juce::jmax(1.0f, (float) (e - i) * w - 1.5f), h); }
        i = e;
    }
}

// ---- what the five tabs have in common ----
class Tabbed : public PatSheet
{
public:
    Tabbed(PatternScreen& s, int i, uint32_t pieces = 0) : PatSheet(s.c, s.z, [&s] { s.open(PatternScreen::Nothing); }, pieces), sc(s)
    {
        heads = &board.add<Heads>(z, juce::StringArray { s.lane() + " LANE", "ITS SOUNDS", "COPY, CLEAR", "INTO YOUR DAW", "CHAINS" }, [&s](int k) { if (k != s.tab || s.list >= 0) s.open(PatternScreen::This, k); });
        heads->inPanel = true, heads->at = i, heads->help.name = "THIS PATTERN", heads->help.sentence = "Five pages about the pattern in hand.";
    }
    PatternScreen& sc;
    Heads* heads;
    void fresh() override
    {
        const auto n = sc.lane() + " LANE";
        if (heads->names[0] != n) { heads->names.set(0, n); heads->repaint(); }
        heads->colour = colour = sc.role();
        repaint();
    }
    juce::Component* named(const juce::String& n) override { return n == "TABS" ? heads : n == "CLOSE" ? (juce::Component*) close : nullptr; }
    void resized() override
    {
        if (getWidth() < 50) return;
        auto h = line(0);
        close->setBounds(h.removeFromRight(close->wanted()));
        h.removeFromRight(z.g);
        heads->setBounds(h.withWidth(juce::jmin(h.getWidth(), heads->wanted())));
        lay();
    }
    Big* big(const juce::String& n, const char* s, std::function<void()> f, Big::Kind k = Big::Plain)
    {
        auto& b = board.add<Big>(z, n, std::move(f), k);
        b.onPanel = true, b.help.name = n, b.help.sentence = s;
        return &b;
    }
protected:
    virtual void lay() = 0;
};

// ---- the lane in hand: how long, its rhythms, more and fewer steps, turned; the break's: as recorded, or yours ----
class Small5 : public Touch              // one of the five, small
{
public:
    Small5(Ctx& cc, PatternScreen& s, int k) : Touch(cc), sc(s), l(k)
    {
        setName("small lane");
        onClick = [this] { sc.s.none(); sc.s.take(l); };
        help = { juce::String(Steps::name(l)) + " LANE", "A click: it is in hand.", {}, {}, {} };
    }
    PatternScreen& sc;
    int l;
    void paint(juce::Graphics& g) override
    {
        painted(*this);
        const auto& z = sc.z;
        const auto r = getLocalBounds().toFloat();
        const bool me = sc.s.hand == l;
        g.setColour(over ? mix(button(true), col(Role::ink), 0.06f) : mix(sheet(), button(true), me ? 0.8f : 0.5f));
        g.fillRoundedRectangle(r, (float) z.r);
        if (me) { g.setColour(hue(Steps::role(l))); g.drawRoundedRectangle(r.reduced(1.5f), (float) z.r - 1.0f, 3.0f); }
        const float nw = (float) sz(z, 54, 84), pad = (float) sz(z, 8, 12);
        text(g, Steps::name(l), r.withLeft(pad), juce::jmin(z.f4, r.getHeight() * 0.8f), Bold, me || over ? col(Role::ink) : soft());
        const auto p = r.withLeft(nw).withTrimmedRight(pad).reduced(0.0f, r.getHeight() * 0.22f);
        const auto cc = mix(sheet(), hue(Steps::role(l)), me ? 1.0f : 0.65f);
        const int N = sc.s.longest();
        const float w = p.getWidth() / (float) N;
        if (l < Steps::Break) {
            for (int i = 0; i < N; ++i) { const bool on = sc.s.on(l, i); g.setColour(on ? mix(sheet(), cc, i >= sc.s.len(l) ? 0.5f : 1.0f) : mix(sheet(), col(Role::ink), i / 4 % 2 ? 0.03f : 0.1f)); g.fillRect(p.getX() + (float) i * w, p.getY(), juce::jmax(1.0f, w - 1.5f), p.getHeight()); }
            return;
        }
        const auto& W = c.x.wave;
        const int cols = (int) W.cols.size() / 4;
        g.setColour(cc);
        g.fillRect(p.getX(), p.getCentreY(), p.getWidth(), 1.0f);
        for (float x = 0.0f; cols > 0 && x < p.getWidth(); x += 1.0f) {
            float m = 0.0f;
            for (int k = (int) (x / p.getWidth() * (float) cols), e = juce::jlimit(k + 1, cols, (int) ((x + 1.0f) / p.getWidth() * (float) cols)); k < e; ++k) m = juce::jmax(m, W.cols[(size_t) (4 * k)]);
            const float h = p.getHeight() * juce::jmin(1.0f, m);
            g.fillRect(p.getX() + x, p.getCentreY() - h * 0.5f, 1.0f, h);
        }
    }
protected:
    juce::String said() override { return juce::String(Steps::name(l)) + " LANE"; }
};
class LaneTab : public Tabbed
{
public:
    explicit LaneTab(PatternScreen& s) : Tabbed(s, PatternScreen::Lane, P::PcSeq | P::PcLook | P::PcWave)
    {
        auto bv = own("BARS", { "1", "2", "4" }, [&s] { const int b = s.s.q.bars[juce::jmin(3, s.s.hand)]; return b == 1 ? 0 : b == 2 ? 1 : b == 4 ? 2 : -1; }, [&s](int i) { s.whole(); s.s.length(1 << i); });
        bv->says = "How long this lane is before it starts over: each has its own.";
        bars = &board.add<Words>(z, bv, "BARS"), bars->spread = false;
        for (int l = 0; l < Steps::Lanes; ++l) five[l] = &board.add<Small5>(s, l);
        static const char* const N[4] = { "4X4", "5+13", "OFFBEAT", "EVERY STEP" };
        static const char* const U[4] = { "EVERY BEAT", "THE 2ND AND 4TH BEATS", "BETWEEN THE BEATS", "1 TO 16" };
        static const uint16_t B[4] = { 0x1111, 0x1010, 0x4444, 0xffff };
        for (int i = 0; i < 4; ++i) {
            auto& t = board.add<Tile>(z);
            t.name = N[i], t.under = U[i], t.em = z.f2;
            t.draw = [&s, i](juce::Graphics& g, juce::Rectangle<float> r, bool in) { sixteen(g, r, B[i], in ? hue(s.role()) : mix(sheet(), col(Role::ink), 0.68f)); };
            t.onClick = [&s, i] { s.rhythm(i); };
            t.help = { N[i], "The lane whole, in one click. UNDO: as it was.", {}, {}, {} };
            four[i] = &t;
        }
        for (int i = 0; i < 2; ++i) {
            auto& t = board.add<Tile>(z, Role::brk);
            t.name = i == 0 ? "AS RECORDED" : "YOURS", t.em = z.f2;
            t.draw = [this, i](juce::Graphics& g, juce::Rectangle<float> r, bool in) { stairs(g, r.reduced(0.0f, 2.0f), c.x, i == 0, in ? hue(Role::brk) : mix(sheet(), col(Role::ink), 0.4f)); };
            t.onClick = [this, i] { auto v = sc.pats.value(Patterns::ItsSteps); if (v->index() != i) v->set(i); };
            t.help = { t.name, i == 0 ? "The pieces of the break in their own order: the steps written on it go. UNDO gives them back." : "In the order written on its lane.", {}, {}, {} };
            two[i] = &t;
        }
        fewer = big("FEWER STEPS", "One hit less in each bar, spread evenly.", [&s] { s.whole(); s.s.hits(-1); });
        morer = big("MORE STEPS", "One hit more in each bar, spread evenly.", [&s] { s.whole(); s.s.hits(1); });
        keep = big("KEEP WHAT IS HEARD", "What CHAOS, FILL and BRK SEQ play now is written on its steps, and they are off.", [&s] { s.keepHeard(); });
        rotL = big("", "Each step one earlier; the first goes to the end.", [&s] { s.rotate(-1); }), rotR = big("", "Each step one later; the last comes first.", [&s] { s.rotate(1); });
        for (auto* b : { rotL, rotR }) b->signed_ = true, b->sign = b == rotL ? Icon::left : Icon::right, b->help.name = "ROTATE", b->help.value = b == rotL ? "EARLIER" : "LATER";
        fresh();
    }
    bool brk() const { return sc.s.hand == Steps::Break; }
    void fresh() override
    {
        Tabbed::fresh();
        const int r = sc.rhythmIs();
        for (int i = 0; i < 4; ++i) { four[i]->colour = sc.role(); four[i]->show(i == r); four[i]->repaint(); }
        const int y = sc.pats.value(Patterns::ItsSteps)->index();
        two[0]->under = "ITS PIECES IN THEIR ORDER", two[1]->under = y == 1 ? "WITH THE STEPS YOU WROTE" : "NO STEP WRITTEN YET: CLICK ONE ON THE LANE";
        for (int i = 0; i < 2; ++i) two[i]->show(i == y), two[i]->repaint();
        for (auto* f : five) f->repaint();
        bars->refresh(), bars->repaint();
        if (was != (brk() ? 1 : 0)) { was = brk() ? 1 : 0; if (getWidth() > 50) lay(); }
    }
    void lay() override
    {
        const bool b = brk();
        bars->setVisible(! b), fewer->setVisible(! b), morer->setVisible(! b), keep->setVisible(b);
        for (auto* t : four) t->setVisible(! b);
        for (auto* t : two) t->setVisible(b);
        auto h = line(1);
        bars->setBounds(h.withWidth(bars->wanted()));
        sayAt = b ? h : h.withTrimmedLeft(bars->getWidth() + z.g);
        auto r = middle();
        const int G = juce::roundToInt((float) z.g * 0.65f), g5 = sz(z, 4, 6);
        auto l = r.removeFromLeft(sz(z, 252, 400));
        for (int i = 0; i < Steps::Lanes; ++i) five[i]->setBounds(cellOf(l, i, 1, 5, g5));
        r.removeFromLeft(G);
        for (int i = 0; i < 4; ++i) four[i]->em = z.f2, four[i]->setBounds(cellOf(r, i, 4, 1, G)), four[i]->resized();
        for (int i = 0; i < 2; ++i) two[i]->em = z.f2, two[i]->setBounds(cellOf(r, i, 2, 1, G)), two[i]->resized();
        auto f = line(2);
        rotR->setBounds(f.removeFromRight(f.getHeight())), f.removeFromRight(z.gap()), rotL->setBounds(f.removeFromRight(f.getHeight())), f.removeFromRight(z.gap());
        rotAt = f;
        if (b) { across(f, z.gap(), { keep }); footAt = f.withTrimmedLeft(keep->getWidth() + z.g).withTrimmedRight(juce::roundToInt(width("ROTATE", z.f4, Semi)) + z.g); } else { across(f, z.gap(), { fewer, morer }); footAt = {}; }
    }
    void face(juce::Graphics& g) override
    {
        text(g, "ROTATE", rotAt.toFloat(), z.f4, Semi, soft(), juce::Justification::centredRight);
        const float w = (float) sayAt.getWidth();
        if (brk()) {
            says(g, fit({ "UNDER EACH STEP, WHAT PLAYS, OR WHO DECIDES IT: CHAOS, FILL, SPLIT, BRK SEQ. A GREEN NUMBER: YOU", "UNDER EACH STEP, WHAT PLAYS, OR WHO DECIDES IT" }, w, z.f4, Semi), sayAt.toFloat(), z);
            says(g, fit({ "WHAT CHAOS AND FILL PLAY NOW IS WRITTEN ON ITS STEPS", "WRITTEN ON ITS STEPS" }, (float) footAt.getWidth(), z.f4, Semi), footAt.toFloat(), z);
        } else says(g, fit({ "HOW LONG THE " + sc.lane() + " LANE IS BEFORE IT STARTS OVER. EACH LANE HAS ITS OWN", "HOW LONG THE LANE IS. EACH HAS ITS OWN" }, w, z.f4, Semi), sayAt.toFloat(), z);
    }
    juce::Component* named(const juce::String& n) override
    {
        for (int l = 0; l < Steps::Lanes; ++l) if (n == "SMALL " + juce::String(Steps::name(l))) return five[l];
        for (auto* t : four) if (n == "TILE " + t->name) return t;
        for (auto* t : two) if (n == "TILE " + t->name) return t;
        return n == "FEWER STEPS" ? (juce::Component*) fewer : n == "MORE STEPS" ? morer : n == "KEEP" ? keep : n == "PANEL BARS" ? bars : n == "PANEL ROTATE<" ? rotL : n == "PANEL ROTATE>" ? rotR : Tabbed::named(n);
    }
private:
    Words* bars;
    Small5* five[Steps::Lanes];
    Tile *four[4], *two[2];
    Big *fewer, *morer, *keep, *rotL, *rotR;
    juce::Rectangle<int> sayAt, rotAt, footAt;
    int was = -1;
};

// ---- what it brings when it starts ----
class SoundsTab : public Tabbed
{
public:
    explicit SoundsTab(PatternScreen& s) : Tabbed(s, PatternScreen::Sounds, P::PcOwns | P::PcTwenty | P::PcLook | P::PcView << 2 | P::PcModel)
    {
        static const char* const WHAT[3] = { "The kick this pattern brings as it begins. SAME: the one that plays goes on.", "The break it brings, from its first step. SAME: the one that plays goes on.", "The order of the slices it brings. SAME: the one that plays goes on." };
        for (int i = 0; i < 4; ++i) {
            words[i] = &board.add<Words>(z, s.pats.value((Patterns::Field) (i == 3 ? Patterns::ItsMotion : Patterns::ItsKick + i)));
            words[i]->spread = false;
            if (i < 3) {
                all[i] = big("ALL", WHAT[i], [&s, i] { s.open(PatternScreen::This, PatternScreen::Sounds, i); });
                all[i]->arrow = true;
            }
        }
        for (int i = 0; i < 2; ++i) { pics[i] = std::make_unique<Thumb>(c); addAndMakeVisible(*pics[i]); }
        rec = big("REC", "The dials you turn are recorded in its motion, and played back with the pattern.", [this] { c.proc.viewEdit(3, 1, c.x.page[2].mo_rec ? -1 : 1, 0, 0); });
        rec->dot = true;
        fresh();
    }
    void fresh() override
    {
        Tabbed::fresh();
        for (int i = 0; i < 4; ++i) {
            auto v = sc.pats.value((Patterns::Field) (i == 3 ? Patterns::ItsMotion : Patterns::ItsKick + i));
            const auto l = *v->list();
            const int has = juce::jmax(0, v->index());
            value[i] = i == 3 ? l[has] : has == 0 ? juce::String("SAME") : i == 0 ? sc.called(has) : l[has];
            if (i < 3) all[i]->set("ALL " + juce::String(l.size() - 1)), all[i]->help.name = i == 0 ? "ALL THE KICKS" : i == 1 ? "ALL THE BREAKS" : "ALL THE ORDERS";
            names[i].clear();
            for (int k = 0; k < l.size(); ++k) names[i].add(k == 0 || i >= 2 ? l[k] : i == 0 ? juce::String(k) : bare(l[k]));
        }
        const auto& o = c.x.owns[sc.p()];
        pics[0]->kick(o[0] > 0 ? o[0] - 1 : -1), pics[0]->dim(o[0] == 0);
        pics[1]->brk(o[1] > 0 ? value[1] : c.x.heardBrk), pics[1]->dim(o[1] == 0);
        if (const auto k = c.x.page[2].mo_rec ? Big::Hot : Big::Plain; rec->kind != k) { rec->kind = k; rec->dot = k == Big::Plain; rec->repaint(); }
        if (getWidth() > 50) lay();
        repaint();
    }
    void lay() override
    {
        auto r = inside().withTop(line(1).getBottom() + juce::roundToInt((float) z.g * 0.5f));
        const int G = sz(z, 5, 8), label = sz(z, 120, 192), pw = sz(z, 84, 150), pad = sz(z, 11, 18), in = sz(z, 4, 6);
        int aw = rec->wanted();
        for (auto* b : all) if (b != nullptr) aw = juce::jmax(aw, b->wanted());
        for (int i = 0; i < 4; ++i) {
            rows[i] = cellOf(r, i, 1, 4, G);
            auto q = rows[i].reduced(pad, 0);
            auto b = q.removeFromRight(aw).withSizeKeepingCentre(aw, juce::jmin(z.row(), rows[i].getHeight() - 2 * in));
            (i < 3 ? all[i] : rec)->setBounds(b);
            q.removeFromRight(z.gap());
            pic[i] = q.removeFromRight(pw).reduced(0, juce::jmax(2, rows[i].getHeight() / 7));
            if (i < 2) pics[i]->setBounds(pic[i]);
            q.removeFromRight(z.g);
            q.removeFromLeft(label);
            // (the first ones in sight, the one it has among them: the others are behind ALL)
            auto& w = *words[i];
            auto cellW = [&](const juce::String& t) { return width(t, z.f3, Bold) + z.f3 * 1.5f + (float) z.g * 0.3f; };
            const auto l = names[i];
            const int has = juce::jmax(0, sc.pats.value((Patterns::Field) (i == 3 ? Patterns::ItsMotion : Patterns::ItsKick + i))->index());
            float left = (float) q.getWidth() - cellW(l[0]) - (has > 0 ? cellW(l[has]) : 0.0f);
            juce::StringArray say;
            say.add(l[0]);
            for (int k = 1; k < l.size(); ++k) { const bool me = k == has, fits = me || cellW(l[k]) <= left; if (! me) left = fits ? left - cellW(l[k]) : -1.0f; say.add(fits ? l[k] : juce::String()); }
            w.say = say;
            w.setBounds(q.withSizeKeepingCentre(q.getWidth(), b.getHeight()));
            w.resized(), w.repaint();
        }
    }
    void face(juce::Graphics& g) override
    {
        says(g, "WHAT " + sc.mine() + " BRINGS WHEN IT STARTS.  SAME: IT KEEPS WHAT PLAYS ALREADY", line(1).toFloat(), z);
        static const char* const N[4] = { "KICK", "BREAK", "BRK SEQ", "MOTION" };
        for (int i = 0; i < 4; ++i) {
            const auto r = rows[i].toFloat();
            g.setColour(mix(sheet(), button(true), 0.35f));
            g.fillRoundedRectangle(r, (float) z.r);
            const float pad = (float) sz(z, 11, 18), a = juce::jmin(z.f4 * 1.2f, r.getHeight() * 0.48f), e = juce::jmin(z.f4, a * 0.9f), y = r.getCentreY() - a;
            const float w = (float) sz(z, 114, 184);
            text(g, N[i], { r.getX() + pad, y, w, a }, e, Semi, soft());
            text(g, cut(value[i], w, e, Bold), { r.getX() + pad, y + a, w, a }, e, Bold, col(Role::ink));
        }
        const bool own_ = c.x.owns[sc.p()][2] != 0, rec_ = value[2] == "THE BREAK";
        if (! own_ || rec_) stairs(g, pic[2].toFloat(), c.x, rec_, own_ ? hue(Role::brk) : mix(sheet(), col(Role::ink), 0.35f));
        // what its motion holds: where its four dials go; flat: nothing recorded
        const auto& q = c.x.page[2];
        const auto m = pic[3].toFloat();
        bool any = false;
        const int n = juce::jlimit(1, 64, q.mo_len);
        for (int l = 0; l < 4; ++l) {
            juce::Path p;
            bool on = false;
            for (int i = 0; i < n; ++i) if (q.mo_v[l][i] != 255) { const juce::Point<float> at(m.getX() + m.getWidth() * (float) i / (float) n, m.getBottom() - m.getHeight() * (float) q.mo_v[l][i] / 200.0f); if (on) p.lineTo(at); else p.startNewSubPath(at); on = true; }
            if (on) { any = true; g.setColour(hue(l == 0 ? Role::kick : l == 1 ? Role::hat : l == 2 ? Role::brk : Role::clap)); g.strokePath(p, juce::PathStrokeType(2.0f)); }
        }
        if (! any) { g.setColour(mix(sheet(), col(Role::ink), 0.3f)); g.fillRect(m.getX(), m.getCentreY(), m.getWidth(), 1.5f); }
    }
    juce::Component* named(const juce::String& n) override
    {
        static const char* const N[4] = { "ITS KICK", "ITS BREAK", "ITS BRK SEQ", "ITS MOTION" };
        for (int i = 0; i < 4; ++i) { if (n == N[i]) return words[i]; if (i < 3 && n == "ALL " + juce::String(N[i]).substring(4)) return all[i]; }
        return n == "REC" ? rec : Tabbed::named(n);
    }
private:
    Words* words[4];
    Big *all[3] {}, *rec;
    std::unique_ptr<Thumb> pics[2];
    juce::String value[4];
    juce::StringArray names[4];
    juce::Rectangle<int> rows[4], pic[4];
};
// the whole list of one of them: three rows of seven, SAME first and always there
class SoundList : public Tabbed
{
public:
    static constexpr int PAGE = 20;
    SoundList(PatternScreen& s, int k) : Tabbed(s, PatternScreen::Sounds, P::PcOwns | P::PcTwenty), what(k)
    {
        v = s.pats.value((Patterns::Field) (Patterns::ItsKick + k));
        list = *v->list();
        back = big("ITS SOUNDS", "Back to the four.", [&s] { s.open(PatternScreen::This, PatternScreen::Sounds); });
        back->signed_ = true, back->sign = Icon::left;
        prev = big("", "Those before.", [this] { go(first - PAGE); }), next = big("", "Those after.", [this] { go(first + PAGE); });
        for (auto* b : { prev, next }) b->signed_ = true, b->sign = b == prev ? Icon::left : Icon::right, b->help.name = b == prev ? "BEFORE" : "AFTER", b->help.key = { "WHEEL", "THE SAME" };
        for (int i = 0; i <= PAGE; ++i) { auto& t = board.add<Tile>(z, k == 0 ? Role::kick : Role::brk); t.em = z.f4; tiles.push_back(&t); }
        const int has = juce::jmax(0, v->index());
        first = has > 0 ? (has - 1) / PAGE * PAGE : 0;
        fill();
    }
    bool up() override { sc.open(PatternScreen::This, PatternScreen::Sounds); return true; }
    int count() const { return list.size() - 1; }
    void go(int f) { f = juce::jlimit(0, juce::jmax(0, (count() - 1) / PAGE * PAGE), f); if (f != first) { first = f; fill(); if (getWidth() > 50) lay(); } }
    void take(int i) { if (v->index() != i) v->set(i); sc.open(PatternScreen::This, PatternScreen::Sounds); }
    void fill()
    {
        const int has = juce::jmax(0, v->index());
        static const char* const KEEPS[3] = { "THE KICK THAT PLAYS", "THE BREAK THAT PLAYS", "THE ORDER THAT PLAYS" };
        for (int i = 0; i <= PAGE; ++i) {
            auto& t = *tiles[(size_t) i];
            const int at = i == 0 ? 0 : first + i;
            t.setVisible(at <= count());
            if (at > count()) continue;
            t.name = i == 0 ? juce::String("SAME") : what == 0 ? sc.called(at) : list[at];
            t.number = what == 0 && i > 0 ? juce::String(at) : juce::String();
            t.under = i == 0 ? KEEPS[what] : "";
            if (i > 0 && what < 2) { if (what == 0) t.wave().kick(at - 1); else t.wave().brk(list[at]); }
            t.show(at == has);
            t.onClick = [this, at] { take(at); };
            t.help = { t.name, i == 0 ? "The pattern doesn't change it." : "The pattern brings it when it starts.", {}, { "CLICK", "TAKE IT" }, {} };
            t.setComponentID("list:" + juce::String(at));
            t.resized(), t.repaint();
        }
        prev->nothing(first > 0 ? "" : "THESE ARE THE FIRST"), next->nothing(first + PAGE < count() ? "" : "THESE ARE THE LAST");
        prev->setVisible(count() > PAGE), next->setVisible(count() > PAGE);
        repaint();
    }
    void fresh() override { Tabbed::fresh(); const int has = juce::jmax(0, v->index()); for (int i = 0; i <= PAGE; ++i) tiles[(size_t) i]->show((i == 0 ? 0 : first + i) == has); }
    void lay() override
    {
        auto h = line(1);
        back->setBounds(h.removeFromLeft(back->wanted())), h.removeFromLeft(z.g);
        if (next->isVisible()) { next->setBounds(h.removeFromRight(h.getHeight())), h.removeFromRight(z.gap()), prev->setBounds(h.removeFromRight(h.getHeight())), h.removeFromRight(z.gap()); countAt = h.removeFromRight(juce::roundToInt(width("100 TO 120 OF 134", z.f4, Semi)) + z.g); } else countAt = {};
        sayAt = h;
        const auto r = middle(true, false);
        for (int i = 0; i <= PAGE; ++i) tiles[(size_t) i]->setBounds(cellOf(r, i, 7, 3, sz(z, 5, 8))), tiles[(size_t) i]->resized();
    }
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& d) override { wheel += d.deltaY * (d.isReversed ? -1.0f : 1.0f); if (std::abs(wheel) > 0.3f) { const int by = wheel > 0.0f ? -PAGE : PAGE; wheel = 0.0f; go(first + by); } }
    void face(juce::Graphics& g) override
    {
        static const char* const W[3] = { "KICK ", "BREAK ", "ORDER OF THE SLICES " };
        says(g, fit({ "THE " + juce::String(W[what]) + sc.mine() + " STARTS WITH.  CLICK: TAKE IT.  UNDO: BACK", "CLICK: TAKE IT.  UNDO: BACK" }, (float) sayAt.getWidth(), z.f4, Semi), sayAt.toFloat(), z);
        if (! countAt.isEmpty()) says(g, juce::String(first + 1) + " TO " + juce::String(juce::jmin(count(), first + PAGE)) + " OF " + juce::String(count()), countAt.toFloat(), z, juce::Justification::centredRight);
    }
    juce::Component* named(const juce::String& n) override
    {
        for (auto* b : { back, prev, next }) if (n == (b == back ? "BACK" : b == prev ? "LIST<" : "LIST>")) return b;
        if (n.startsWith("LIST ")) { for (auto* t : tiles) if (t->isVisible() && t->getComponentID() == "list:" + n.substring(5)) return t; return nullptr; }
        return Tabbed::named(n);
    }
private:
    int what, first = 0;
    ValueRef v;
    juce::StringArray list;
    Big *back, *prev, *next;
    std::vector<Tile*> tiles;
    juce::Rectangle<int> sayAt, countAt;
    float wheel = 0.0f;
};

// ---- COPY, CLEAR: what each one takes, in colour ----
class TakesTab : public Tabbed
{
public:
    explicit TakesTab(PatternScreen& s) : Tabbed(s, PatternScreen::Takes, P::PcSeq | P::PcLook | P::PcWave | P::PcPats)
    {
        auto p = [&s] { return s.p(); };
        auto lane = [&s] { s.s.none(); };
        act[0][0] = big("COPY", "The pattern whole: its steps, and what it brings.", [&s, p] { s.pats.copy(p()); s.look(); });
        act[0][1] = big("PASTE", "In place of this one; heard from its next step.", [&s, p] { s.pats.paste(p()); });
        act[0][2] = big("CLEAR", "All its steps, all it brings. UNDO gives them back.", [&s, p] { s.pats.clear(p()); });
        act[1][0] = big("COPY STEPS", "The steps of the lane in hand.", [&s, lane] { lane(); s.s.copy(); s.look(); });
        act[1][1] = big("PASTE STEPS", "On the lane in hand, from its first step.", [&s, lane] { lane(); s.s.paste(0); });
        act[1][2] = big("CLEAR STEPS", "All the lane's. UNDO gives them back.", [&s, lane] { lane(); s.s.clear(); });
        act[2][0] = big("BAR 1 TO ALL", "Its first bar in every bar of the lane.", [&s, lane] { lane(); s.s.barToAll(0); });
        act[2][1] = big("CLEAR BAR 1", "The first bar alone.", [&s, lane] { lane(); s.s.clearBar(0); });
        act[2][2] = nullptr;
        keep = big("KEEP IT", "The pattern in the library: for any project.", [this] {
            const int q = sc.p();
            c.go.rename(*keep, c.proc.library->proposed(LibSound::Pattern, q), [me = juce::Component::SafePointer<PatternScreen>(&sc), q](juce::String n) { if (me != nullptr) me->c.proc.library->keepFrom(LibSound::Pattern, 0, q, n, [me](bool ok, const juce::String& t) { if (me != nullptr && t.isNotEmpty()) me->c.go.say(t, ok ? Tone::Good : Tone::Bad); }); });
        });
        fresh();
    }
    bool drums() const { return sc.s.hand != Steps::Break; }
    void fresh() override
    {
        Tabbed::fresh();
        const auto n = sc.mine();
        act[0][0]->set("COPY " + n), act[0][1]->set("PASTE " + n), act[0][2]->set("CLEAR " + n), keep->set("KEEP " + n + " IN THE LIBRARY");
        const auto got = Patterns::copied();
        act[0][1]->nothing(got.isEmpty() ? "NO PATTERN IS COPIED YET" : ""), act[0][2]->nothing(sc.pats.written(sc.p()) ? "" : "NOTHING IS WRITTEN IN IT");
        const bool e = sc.emptyLane(sc.s.hand);
        act[1][1]->nothing(sc.s.canPaste() ? "" : "NO STEP IS COPIED YET");
        for (auto* b : { act[1][2], act[2][0], act[2][1] }) b->nothing(e ? "NO STEP IS WRITTEN ON THIS LANE" : "");
        if (drums() && sc.s.len(sc.s.hand) <= 16) act[2][0]->nothing("THE LANE IS ONE BAR LONG: IT REPEATS BY ITSELF");
        keep->nothing(sc.pats.written(sc.p()) ? "" : "NOTHING IS WRITTEN IN IT");
        if (getWidth() > 50) lay();
    }
    void lay() override
    {
        const int G = juce::roundToInt((float) z.g * 0.65f), n = drums() ? 3 : 2, in = sz(z, 9, 15);
        for (int i = 0; i < 3; ++i) {
            card[i] = i < n ? cellOf(middle(), i, n, 1, G) : juce::Rectangle<int>();
            for (auto* b : act[i]) if (b != nullptr) b->setVisible(i < n);
            if (i >= n) continue;
            auto r = card[i].reduced(in, juce::roundToInt((float) in * 0.8f));
            auto f = r.removeFromBottom(z.row());
            r.removeFromBottom(in / 2);
            name[i] = r.removeFromTop(juce::roundToInt(z.f2 * 1.25f)), r.removeFromTop(in / 3);
            pic[i] = r;
            const int k = i == 2 ? 2 : 3;
            for (int j = 0; j < k; ++j) act[i][j]->em = juce::jmin(z.f3, (float) f.getWidth() / (float) k / 6.2f), act[i][j]->setBounds(cellOf(f, j, k, 1, z.gap() / 2));
        }
        across(line(2), z.gap(), { keep });
    }
    void face(juce::Graphics& g) override
    {
        const auto got = Patterns::copied();
        says(g, got.isNotEmpty() ? got + " IS COPIED AND WAITS: TAKE ANOTHER PATTERN ABOVE, THEN PASTE" : juce::String("IN COLOUR: WHAT EACH ONE TAKES.  UNDO GIVES BACK WHAT YOU CLEAR"), line(1).toFloat(), z);
        const juce::String N[3] = { "ALL OF " + sc.mine(), "THE " + sc.lane() + " LANE", "BAR 1 OF THE " + sc.lane() + " LANE" };
        for (int i = 0; i < 3; ++i) {
            if (card[i].isEmpty()) continue;
            g.setColour(mix(sheet(), button(true), 0.5f));
            g.fillRoundedRectangle(card[i].toFloat(), (float) z.r);
            text(g, fit({ N[i] }, (float) name[i].getWidth(), z.f2, Bold), name[i].toFloat(), juce::jmin(z.f2, (float) name[i].getWidth() / juce::jmax(1.0f, width(N[i], 1.0f, Bold))), Bold, Role::ink);
            patternSmall(g, pic[i].toFloat(), sc, i, false);
        }
    }
    juce::Component* named(const juce::String& n) override
    {
        static const char* const N[3][3] = { { "COPY P", "PASTE P", "CLEAR P" }, { "COPY STEPS", "PASTE STEPS", "CLEAR STEPS" }, { "BAR TO ALL", "CLEAR BAR", "" } };
        for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) if (act[i][j] != nullptr && n == N[i][j]) return act[i][j];
        return n == "KEEP IT" ? keep : Tabbed::named(n);
    }
private:
    Big *act[3][3], *keep;
    juce::Rectangle<int> card[3], name[3], pic[3];
};

// ---- INTO YOUR DAW: two things to pull out ----
class Pulled : public Touch
{
public:
    Pulled(Ctx& cc, PatternScreen& s, bool m) : Touch(cc), sc(s), midi(m)
    {
        setName("into the daw");
        setMouseCursor(juce::MouseCursor::DraggingHandCursor);
        onClick = [this] { c.go.say("PULL IT OUT OF THE WINDOW, INTO THE DAW OR A FOLDER"); };
        cargo = [this] { Cargo k; if (sc.pats.files) { k.kind = Cargo::Files, k.name = sc.mine() + (midi ? " MIDI" : " AUDIO"); k.files = [f = sc.pats.files, q = sc.p(), m = midi] { return f(q, m); }; } return k; };
    }
    PatternScreen& sc;
    bool midi;
    Still still;
    uint64_t rev = 1;
    std::shared_ptr<const P::Pic> of[4];
    Help helpNow() override { return { midi ? "MIDI" : "AUDIO", midi ? "The pattern's notes as a MIDI file." : "The pattern as you hear it, a loop: a WAV at its tempo.", sc.mine(), { "PULL", "OUT OF THE WINDOW" }, {} }; }
    void paint(juce::Graphics& g) override
    {
        painted(*this);
        still.draw(g, getLocalBounds(), rev * 8 + (over ? 1 : 0) + (down ? 2 : 0), [this](juce::Graphics& q) { face(q); }, false);
        if (ringed()) ring(g, getLocalBounds().toFloat());
    }
    void face(juce::Graphics& g)
    {
        const auto& z = sc.z;
        auto r = getLocalBounds().toFloat();
        g.setColour(over || down ? mix(button(true), col(Role::ink), down ? 0.1f : 0.05f) : mix(sheet(), button(true), 0.5f));
        g.fillRoundedRectangle(r, (float) z.r);
        r = r.reduced((float) sz(z, 11, 18), (float) sz(z, 8, 14));
        auto h = r.removeFromTop(z.f2 * 1.2f);
        clear::sign(g, Icon::grip, { h.getX() + z.f2 * 0.45f, h.getCentreY() }, z.f2, soft());
        text(g, midi ? "MIDI" : "AUDIO", h.withTrimmedLeft(z.f2 * 1.25f), z.f2, Bold, Role::ink);
        says(g, midi ? "THE NOTES OF " + sc.mine() : sc.mine() + " AS YOU HEAR IT, A LOOP", r.removeFromTop(z.f4 * 1.3f), z);
        r.removeFromTop(z.f4 * 0.5f);
        if (midi) patternSmall(g, r, sc, 0, true); else loop(g, r);
    }
    // the loop: each column the loudest of what plays there, in its colour, its real sounds one over the other
    void loop(juce::Graphics& g, juce::Rectangle<float> r) const
    {
        const auto& s = sc.s;
        const auto& x = c.x;
        const int N = s.longest(), W = juce::roundToInt(r.getWidth());
        const float step = 60000.0f / juce::jmax(30.0f, (float) x.m.bpm) / 4.0f, ms = step * (float) N / (float) W;
        const int cols = (int) x.wave.cols.size() / 4;
        std::vector<std::pair<float, Role>> at;
        for (int px = 0; px < W; ++px) {
            const float t = (float) px * ms;
            at.clear();
            const int st = juce::jlimit(0, N - 1, (int) (t / step)), b = st & 31;
            if (cols > 0 && ! (x.look.n > 0 && x.look.s[b].slice == -1)) {
                int a = b;
                while (a > 0 && x.look.n > 0 && x.look.s[a].slice == -2) --a;
                const int sl = sc.sliceAt(b);
                const float u = (x.look.n > 0 && sl < (int) x.wave.slices.size() ? x.wave.slices[(size_t) sl] : (float) a / 32.0f) + (t / step - (float) (st - b + a)) / 32.0f;
                at.push_back({ x.wave.cols[(size_t) (4 * juce::jlimit(0, cols - 1, (int) (u * (float) cols)))] * 0.55f, Role::brk });
            }
            for (int l = 0; l < 4; ++l) {
                if (of[l] == nullptr || of[l]->n <= 0) continue;
                for (int k = st, back = 0; back < 16 && k >= 0; --k, ++back) {
                    if (! s.on(l, k)) continue;
                    const float in = t - (float) k * step;
                    const int q = (int) (in / (float) of[l]->ms * (float) of[l]->n);
                    if (q >= 0 && q < of[l]->n) at.push_back({ juce::jmax(-of[l]->c[(size_t) (5 * q)], of[l]->c[(size_t) (5 * q + 1)]) / juce::jmax(0.05f, of[l]->peak) * (l == 0 ? 1.0f : l == 2 ? 0.45f : 0.8f), Steps::role(l) });
                    break;
                }
            }
            std::sort(at.begin(), at.end(), [](auto& a, auto& b_) { return a.first > b_.first; });
            for (auto& [a, ro] : at) { const float h = juce::jmax(1.0f, r.getHeight() * juce::jlimit(0.0f, 1.0f, a)); g.setColour(hue(ro)); g.fillRect(r.getX() + (float) px, r.getCentreY() - h * 0.5f, 1.0f, h); }
        }
    }
protected:
    juce::String said() override { return midi ? "MIDI" : "AUDIO"; }
};
class DawTab : public Tabbed
{
public:
    explicit DawTab(PatternScreen& s) : Tabbed(s, PatternScreen::Daw, P::PcSeq | P::PcLook | P::PcWave | P::PcModel)
    {
        for (int i = 0; i < 2; ++i) k[i] = &board.add<Pulled>(s, i == 1);
        board.told = [this](const XModel::Moved& m) {
            if (m.all) ask();
            bool got = false;
            for (int l = 0; l < 4; ++l) if (auto p = c.x.pic(want(l)); p != nullptr && p != k[0]->of[l]) k[0]->of[l] = p, got = true;
            if (got || m.has(P::PcSeq | P::PcLook | P::PcWave)) for (auto* q : k) ++q->rev, q->repaint();
        };
        fresh();
    }
    static P::PicAsk want(int l) { return { .of = l == 0 ? P::PicAsk::InHand : P::PicAsk::Drum, .i = l, .ms = l == 0 ? 700 : 400, .n = l == 0 ? 700 : 400, .block = nullptr }; }
    void ask() { board.view.pictures({ want(0), want(1), want(2), want(3) }); }
    void fresh() override { Tabbed::fresh(); for (auto* q : k) ++q->rev, q->repaint(); }
    void lay() override { const auto r = middle(true, false).withTrimmedBottom(z.g); for (int i = 0; i < 2; ++i) k[i]->setBounds(cellOf(r, i, 2, 1, juce::roundToInt((float) z.g * 0.65f))); }
    void face(juce::Graphics& g) override { says(g, "PULL ONE OUT OF THE WINDOW, INTO YOUR DAW OR A FOLDER", line(1).toFloat(), z); }
    juce::Component* named(const juce::String& n) override { return n == "AUDIO" ? k[0] : n == "MIDI" ? k[1] : Tabbed::named(n); }
private:
    Pulled* k[2];
};

// ---- CHAINS: the eight; what comes after ----
class ChainTile : public Touch, public Target
{
public:
    ChainTile(Ctx& cc, PatternScreen& s, int k) : Touch(cc), sc(s), i(k) { setName("chain"); onClick = [this] { sc.chain(i); }; }
    PatternScreen& sc;
    int i;
    bool aim = false;
    juce::StringArray in() const { juce::StringArray a; const auto* it = c.x.chains.it[i]; if (i == sc.pats.chain()) for (int p : sc.pats.byHand()) a.add(Pn(p)); else for (int k = 0; k < 8 && it[k] != 0; ++k) a.add(Pn(it[k] - 1)); return a; }
    Help helpNow() override { const auto l = in(); return { "CHAIN C" + juce::String(i + 1), i == sc.pats.chain() ? "It is in hand: its places are in the strip, a cross takes one out." : "A click: it is in hand.", l.isEmpty() ? juce::String("EMPTY") : l.joinIntoString(" "), { "PULL A PATTERN HERE", "ONE MORE" }, {} }; }
    void paint(juce::Graphics& g) override
    {
        painted(*this);
        const auto& z = sc.z;
        const auto r = getLocalBounds().toFloat();
        const auto l = in();
        const bool me = i == sc.pats.chain(), plays = c.x.beat.playing && c.x.beat.chain == i;
        if (me || ! l.isEmpty() || over) { g.setColour(mix(sheet(), button(true), over ? 0.8f : 0.55f)); g.fillRoundedRectangle(r, (float) z.r); }
        if (me || aim) { g.setColour(col(aim ? Role::ink : Role::kick)); g.drawRoundedRectangle(r.reduced(1.5f), (float) z.r - 1.0f, 3.0f); }
        else if (l.isEmpty()) { g.setColour(edge()); g.drawRoundedRectangle(r.reduced(0.75f), (float) z.r - 0.5f, 1.5f); }
        if (plays) { g.setColour(col(Role::kick)); g.fillRect(r.getX() + (float) z.r, r.getY(), r.getWidth() - 2.0f * (float) z.r, (float) sz(z, 4, 5)); }
        const float pad = (float) sz(z, 12, 20), s = z.f2;
        const auto n = "C" + juce::String(i + 1);
        text(g, n, r.withTrimmedLeft(pad), s, Bold, me || ! l.isEmpty() ? col(Role::ink) : soft());
        const auto q = r.withTrimmedLeft(pad + width(n, s, Bold) + z.f3 * 0.8f).withTrimmedRight(pad * 0.5f);
        if (l.isEmpty()) { says(g, "EMPTY", q, z); return; }
        const auto t = l.joinIntoString("  ");
        const float e = juce::jmin(z.f3, q.getWidth() / juce::jmax(1.0f, width(t, 1.0f, Semi)));
        if (e >= z.f4 * 0.86f) text(g, t, q, e, Semi, col(Role::ink));
        else { const int h = (l.size() + 1) / 2; const float a = z.f4, y = q.getCentreY() - a * 1.15f; text(g, juce::StringArray(l.begin(), h).joinIntoString("  "), q.withY(y).withHeight(a * 1.15f), a, Semi, col(Role::ink)); text(g, juce::StringArray(l.begin() + h, l.size() - h).joinIntoString("  "), q.withY(y + a * 1.15f).withHeight(a * 1.15f), a, Semi, col(Role::ink)); }
        if (ringed()) ring(g, r);
    }
    bool takes(const Cargo& k, juce::Point<int>) override { return k.kind == Cargo::Pattern && k.from == Cargo::Here; }
    juce::String would(const Cargo& k, juce::Point<int>) override { return "Let go: " + k.name + " plays last in C" + juce::String(i + 1) + "."; }
    void aimed(const Cargo* k, juce::Point<int>) override { if (aim != (k != nullptr)) { aim = k != nullptr; repaint(); } }
    void given(const Cargo& k, juce::Point<int>) override { aimed(nullptr, {}); sc.chain(i); sc.pats.link(8, k.index); }
protected:
    juce::String said() override { return "CHAIN C" + juce::String(i + 1); }
};
class ChainsTab : public Tabbed
{
public:
    explicit ChainsTab(PatternScreen& s) : Tabbed(s, PatternScreen::Chains, P::PcChains | P::PcPats | P::PcOwns | P::PcBeat)
    {
        for (int i = 0; i < 8; ++i) add_[i] = big("", "It plays after the others of the chain.", [this, i] { sc.pats.link(8, to[i]); }, Big::Plus), add_[i]->signed_ = true, add_[i]->sign = Icon::plus;
        for (int i = 0; i < 8; ++i) tiles[i] = &board.add<ChainTile>(s, i);
        // (the core's ten words, LOOP to X8 DROP and STOP, in two choices: what comes, after how many times)
        auto k = own("THEN", { "LOOP", "NEXT", "DROP", "STOP" }, [this] { return kind(); }, [this](int i) { put(i, times()); });
        k->says = "After its last pattern: it starts over, goes on to the chain after it, goes there by a drop, or stops.";
        then = &board.add<Words>(z, k, "THEN"), then->spread = false;
        auto t = own("AFTER", { "1", "2", "4", "8" }, [this] { return times(); }, [this](int i) { put(kind(), i); });
        t->says = "How many times the chain plays before that.";
        after = &board.add<Words>(z, t, "AFTER"), after->spread = false;
        empty = big("EMPTY C1", "All its places. UNDO gives them back.", [&s] { s.pats.emptyChain(); });
        board.told = [this](const XModel::Moved&) { for (auto* q : tiles) q->repaint(); };
        fresh();
    }
    juce::String word() const { return juce::String(c.x.chains.thenname[juce::jlimit(0, 11, (int) c.x.chains.then[sc.pats.chain()])]); }
    int kind() const { const auto w = word(); return w.endsWith("NEXT") ? 1 : w.endsWith("DROP") ? 2 : w == "STOP" ? 3 : 0; }
    int times() const { const auto w = word(); return w.startsWith("X2") ? 1 : w.startsWith("X4") ? 2 : w.startsWith("X8") ? 3 : 0; }
    void put(int k, int t)
    {
        static const char* const K[4] = { "LOOP", "NEXT", "DROP", "STOP" };
        static const char* const T[4] = { "", "X2 ", "X4 ", "X8 " };
        const auto want = (k == 1 || k == 2 ? juce::String(T[t]) : juce::String()) + K[k];
        for (int i = 0; i < c.x.chains.nthen; ++i) if (want == c.x.chains.thenname[i]) { sc.pats.value(Patterns::Then)->set(i); return; }
    }
    void fresh() override
    {
        Tabbed::fresh();
        auto w = sc.written();
        if (w.empty()) w.push_back(sc.p());
        const auto n = "C" + juce::String(sc.pats.chain() + 1);
        full = sc.pats.byHand().size() > 7;
        for (int i = 0; i < 8; ++i) {
            const bool on = ! full && i < (int) w.size();
            add_[i]->setVisible(on);
            if (on) { add_[i]->set(Pn(w[(size_t) i])), add_[i]->help.name = Pn(w[(size_t) i]) + " INTO " + n; add_[i]->setComponentID("add:" + juce::String(w[(size_t) i] + 1)); to[i] = w[(size_t) i]; }
        }
        empty->set("EMPTY " + n), empty->setVisible(! sc.pats.byHand().empty());
        then->refresh(), then->repaint(), after->refresh(), after->repaint();
        for (auto* q : tiles) q->repaint();
        if (getWidth() > 50) lay();
    }
    void lay() override
    {
        auto h = line(1);
        const auto n = "C" + juce::String(sc.pats.chain() + 1);
        addAt = h.withWidth(juce::roundToInt(width("ADD TO " + n, z.f4, Semi)) + z.gap());
        h.removeFromLeft(addAt.getWidth());
        for (auto* b : add_) if (b->isVisible()) { const int w = juce::jmin(h.getWidth(), b->wanted()); if (w < 30) { b->setVisible(false); continue; } b->setBounds(h.removeFromLeft(w)), h.removeFromLeft(z.gap()); }
        h.removeFromLeft(z.gap());
        sayAt = h;
        for (int i = 0; i < 8; ++i) tiles[i]->setBounds(cellOf(middle(), i, 4, 2, juce::roundToInt((float) z.g * 0.55f)));
        auto f = line(2);
        empty->setBounds(f.withTrimmedLeft(f.getWidth() - empty->wanted()));
        if (empty->isVisible()) f.removeFromRight(empty->getWidth() + z.g);
        then->setBounds(f.removeFromLeft(then->wanted())), f.removeFromLeft(z.g);
        const int k = kind();
        after->setVisible(k == 1 || k == 2);
        if (after->isVisible()) { after->setBounds(f.removeFromLeft(after->wanted())); f.removeFromLeft(z.gap() / 2); timesAt = f.removeFromLeft(juce::roundToInt(width("TIMES", z.f4, Semi)) + z.g); } else timesAt = {};
        footAt = f;
    }
    void face(juce::Graphics& g) override
    {
        const auto n = "C" + juce::String(sc.pats.chain() + 1);
        if (full) says(g, n + " IS FULL: EIGHT PATTERNS", line(1).toFloat(), z);
        else {
            text(g, "ADD TO " + n, addAt.toFloat(), z.f4, Semi, soft());
            const auto t = fit({ "IT PLAYS 4 OR 8 PLACES: A SHORTER CHAIN IS FILLED BY ITSELF", "A SHORTER CHAIN IS FILLED BY ITSELF", "" }, (float) sayAt.getWidth(), z.f4, Semi);
            if (t.isNotEmpty()) says(g, t, sayAt.toFloat(), z);
        }
        if (! timesAt.isEmpty()) says(g, times() == 0 ? "TIME" : "TIMES", timesAt.toFloat(), z);
        static const char* const S_[4] = { "IT STARTS OVER", "ON TO THE NEXT CHAIN", "A DROP INTO THE NEXT CHAIN", "IT STOPS THERE" };
        const auto t = fit({ S_[kind()], "" }, (float) footAt.getWidth(), z.f4, Semi);
        if (t.isNotEmpty()) says(g, t, footAt.toFloat(), z);
    }
    juce::Component* named(const juce::String& n) override
    {
        if (n.startsWith("ADD P")) { for (auto* b : add_) if (b->isVisible() && b->getComponentID() == "add:" + n.substring(5)) return b; return nullptr; }
        if (n.length() == 2 && n[0] == 'C') return tiles[juce::jlimit(0, 7, n.getTrailingIntValue() - 1)];
        return n == "THEN" ? (juce::Component*) then : n == "AFTER" ? after : n == "EMPTY" ? empty : Tabbed::named(n);
    }
private:
    Big *add_[8], *empty;
    int to[8] {};
    ChainTile* tiles[8];
    Words *then, *after;
    juce::Rectangle<int> addAt, sayAt, timesAt, footAt;
    bool full = false;
};

// ---- MORE: the sixty-four ----
class MoreSheet : public PatSheet
{
public:
    explicit MoreSheet(PatternScreen& s) : PatSheet(s.c, s.z, [&s] { s.open(PatternScreen::Nothing); }, P::PcPats | P::PcOwns), sc(s)
    {
        for (int i = 0; i < 64; ++i) tiles.push_back(&board.add<PatTile>(z, s.pats, i, true));
        auto v = own("STEPS IN SIGHT", { "ALL OF IT", "16", "32", "64" }, [&s] { return s.sight == 16 ? 1 : s.sight == 32 ? 2 : s.sight == 64 ? 3 : 0; }, [&s](int i) { s.look(i == 0 ? 0 : 8 << i, s.from); });
        v->says = "How many steps the lanes show; the wheel over them moves to the others.";
        sight = &board.add<Words>(z, v, "STEPS IN SIGHT"), sight->spread = false;
        copy = &board.add<Big>(z, juce::String("COPY"), [&s] { s.pats.copy(s.p()); s.look(); }), paste = &board.add<Big>(z, juce::String("PASTE"), [&s] { s.pats.paste(s.p()); });
        for (auto* b : { copy, paste }) b->onPanel = true;
        copy->help.sentence = "The pattern in hand, all of it.", paste->help.sentence = "In place of the pattern in hand.";
        fresh();
    }
    PatternScreen& sc;
    void fresh() override
    {
        for (auto* t : tiles) t->look();
        copy->set("COPY " + sc.mine()), paste->set("PASTE " + sc.mine()), copy->help.name = "COPY", paste->help.name = "PASTE";
        paste->nothing(Patterns::copied().isEmpty() ? "NO PATTERN IS COPIED YET" : "");
        sight->refresh(), sight->repaint();
        if (getWidth() > 50) resized();
    }
    void resized() override
    {
        if (getWidth() < 50) return;
        const auto h = line(0);
        close->setBounds(h.withTrimmedLeft(h.getWidth() - close->wanted()));
        const auto r = middle(false, true);
        for (int i = 0; i < 64; ++i) tiles[(size_t) i]->setBounds(cellOf(r, i, 16, 4, sz(z, 5, 8)));
        auto f = line(2);
        paste->setBounds(f.removeFromRight(paste->wanted())), f.removeFromRight(z.gap()), copy->setBounds(f.removeFromRight(copy->wanted())), f.removeFromRight(z.g);
        sight->setBounds(f.withWidth(juce::jmin(f.getWidth(), sight->wanted())));
    }
    void face(juce::Graphics& g) override
    {
        const auto h = line(0).toFloat();
        text(g, "THE 64 PATTERNS", h, z.f2, Bold, Role::ink);
        const auto r = h.withTrimmedLeft(width("THE 64 PATTERNS", z.f2, Bold) + z.f4).withTrimmedRight((float) close->getWidth() + z.f4);
        says(g, fit({ "CLICK ONE: IT IS IN HAND.  PULL ONE ONTO ANOTHER: A COPY OF IT", "PULL ONE ONTO ANOTHER: A COPY" }, r.getWidth(), z.f4, Semi), r, z);
    }
    juce::Component* named(const juce::String& n) override
    {
        if (n.startsWith("WALL P")) return tiles[(size_t) juce::jlimit(0, 63, n.getTrailingIntValue() - 1)];
        return n == "SIGHT" ? (juce::Component*) sight : n == "MORE COPY" ? copy : n == "MORE PASTE" ? paste : n == "CLOSE" ? close : nullptr;
    }
private:
    std::vector<PatTile*> tiles;
    Words* sight;
    Big *copy, *paste;
};

// ---- SLICE: what the break plays on the step in hand ----
class SliceSheet : public PatSheet
{
public:
    explicit SliceSheet(PatternScreen& s) : PatSheet(s.c, s.z, [&s] { s.open(PatternScreen::Nothing); }, P::PcWave | P::PcView << 3), sc(s)
    {
        colour = Role::brk;
        n = juce::jlimit(1, 64, (int) c.x.page[3].nsl);
        for (int i = 0; i < n; ++i) {
            auto& t = board.add<Tile>(z, Role::brk);
            t.wave().slice(i);
            t.onClick = [this, i] { write("SLICE ON A STEP", [i](BrkVal& v) { if (v.slice == 0) v = {}; v.slice = (uint8_t) (i + 2); }); };
            t.cargo = [this, i] { Cargo k; k.kind = Cargo::Slice, k.index = i, k.name = "SLICE " + juce::String(i + 1); return k; };
            t.help = { "SLICE " + juce::String(i + 1), "It is written on the step in hand.", {}, { "PULL IT", "ONTO A STEP" }, {} };
            tiles.push_back(&t);
        }
        rest = &board.add<Big>(z, juce::String("REST"), [this] { write("BREAK STEP REST", [](BrkVal& v) { v = { 0, 0, 0 }; }); });
        loop = &board.add<Big>(z, juce::String("AS THE LOOP"), [this] { write("BREAK STEPS AS THE LOOP", [](BrkVal& v) { v = {}; }); });
        for (auto* b : { rest, loop }) b->onPanel = true;
        fresh();
    }
    PatternScreen& sc;
    int step() const { return sc.s.sel[Steps::Break] != 0 ? sc.s.places(Steps::Break).front() : -1; }
    void write(const char* name, const std::function<void(BrkVal&)>& f)
    {
        if (step() < 0) { c.go.say("CLICK A STEP OF THE BREAK FIRST"); return; }
        sc.s.setBreak(name, f);
    }
    void fresh() override
    {
        const int st = step();
        const auto v = st >= 0 ? sc.s.brk(st) : BrkVal {};
        for (int i = 0; i < (int) tiles.size(); ++i) {
            auto& t = *tiles[(size_t) i];
            t.number = juce::String(i + 1), t.name = roleName(roleOf(sc.roleAt(i))), t.em = n > 16 ? z.f4 : z.f3;
            t.show(st >= 0 && v.slice == i + 2);
            t.repaint();
        }
        rest->on(st >= 0 && v.slice == 0), loop->on(st >= 0 && v == BrkVal {});
        repaint();
    }
    void resized() override
    {
        if (getWidth() < 50) return;
        const auto h = line(0);
        close->setBounds(h.withTrimmedLeft(h.getWidth() - close->wanted()));
        const int across_ = n > 32 ? 16 : 8, down = (n + across_ - 1) / across_;
        for (int i = 0; i < n; ++i) tiles[(size_t) i]->setBounds(cellOf(middle(false, true), i, across_, down, sz(z, 5, 8))), tiles[(size_t) i]->resized();
        auto f = line(2);
        rest->setBounds(f.removeFromLeft(rest->wanted())), f.removeFromLeft(z.gap());
        restAt = f.removeFromLeft(juce::roundToInt(width("NOTHING ON THIS STEP", z.f4, Semi)) + z.g * 2);
        loop->setBounds(f.removeFromLeft(loop->wanted())), f.removeFromLeft(z.gap());
        loopAt = f;
    }
    void face(juce::Graphics& g) override
    {
        const auto h = line(0).toFloat();
        const int st = step();
        const auto t = st < 0 ? juce::String("CLICK A STEP OF THE BREAK") : sc.one() ? "THE SLICE ON STEP " + juce::String(st + 1) : juce::String("THE SLICE ON THESE STEPS");
        text(g, t, h, z.f2, Bold, Role::ink);
        says(g, "CLICK: TAKE IT", h.withTrimmedLeft(width(t, z.f2, Bold) + z.f4), z);
        says(g, "NOTHING ON THIS STEP", restAt.toFloat(), z);
        if (st < 0) return;
        static const char* const WHO[6] = { "", "", "BRK SEQ", "SPLIT", "CHAOS", "FILL" };
        const auto& k = c.x.look.s[st & 31];
        const int sl = sc.sliceAt(st);
        const auto w = sc.s.brk(st) == BrkVal {} ? (k.who > 1 ? juce::String(WHO[juce::jlimit(0, 5, (int) k.who)]) + " DECIDES" : juce::String(sl + 1) + " " + roleName(roleOf(sc.roleAt(sl))) + (k.slice == -2 ? " RINGS ON" : " PLAYS")) : juce::String("THE BREAK GOES ON BY ITSELF");
        says(g, fit({ "NOTHING WRITTEN: " + w, "NOTHING WRITTEN" }, (float) loopAt.getWidth(), z.f4, Semi), loopAt.toFloat(), z);
    }
    juce::Component* named(const juce::String& q) override
    {
        if (q.startsWith("SLICE ")) { const int i = q.getTrailingIntValue() - 1; return i >= 0 && i < n ? tiles[(size_t) i] : nullptr; }
        return q == "PANEL REST" ? (juce::Component*) rest : q == "PANEL LOOP" ? loop : q == "CLOSE" ? close : nullptr;
    }
private:
    int n = 16;
    std::vector<Tile*> tiles;
    Big *rest, *loop;
    juce::Rectangle<int> restAt, loopAt;
};
} // namespace

std::unique_ptr<PatSheet> patternPanel(PatternScreen& s)
{
    if (s.opened() == PatternScreen::More) return std::make_unique<MoreSheet>(s);
    if (s.opened() == PatternScreen::Slice) return std::make_unique<SliceSheet>(s);
    if (s.tab == PatternScreen::Sounds && s.list >= 0) return std::make_unique<SoundList>(s, juce::jmin(2, s.list));
    switch (s.tab) {
    case PatternScreen::Sounds: return std::make_unique<SoundsTab>(s);
    case PatternScreen::Takes: return std::make_unique<TakesTab>(s);
    case PatternScreen::Daw: return std::make_unique<DawTab>(s);
    case PatternScreen::Chains: return std::make_unique<ChainsTab>(s);
    default: return std::make_unique<LaneTab>(s);
    }
}
} // namespace win::clear
