// ClearPattern.h says what this is. The gestures are the grid's own (Grid.cpp) but one: a click on a hit takes it in hand, its settings are then under the lanes; a second
// click takes it out (FLEXOR, 1 Jan 2027: "Quelqu'un qui ouvre la VST pour la première fois comprend quoi faire en 10 secondes, et fait un kick puis un pattern sans aide").
#include "ClearPattern.h"
#include "Main.h"
#include "Menu.h"
#include "../Exporter.h"

namespace win::clear
{
using P = LoafBreakerProcessor;
static juce::String P_(int p) { return "P" + juce::String(p + 1); }
static double nowMs() { return juce::Time::getMillisecondCounterHiRes(); }
static int sz(const Measure& z, float small, float large) { return juce::roundToInt(small + (large - small) * z.t); }
static const uint16_t RHYTHMS[4] = { 0x1111, 0x1010, 0x4444, 0xffff };
static const char* const RNAMES[4] = { "4X4", "5+13", "OFFBEAT", "EVERY STEP" };

// ---- a pattern ----
PatTile::PatTile(Ctx& cc, const Measure& m, Patterns& pp, int i, bool w) : Touch(cc), z(m), all(pp), p(i), wall(w)
{
    setName("pattern");
    onClick = [this] { if (hit) hit(); else all.go(p); };
    cargo = [this] { Cargo k; k.kind = Cargo::Pattern, k.index = p, k.name = P_(p); return k; };
    acts = [this] { return all.menu(p); };
}
void PatTile::look()
{
    const bool cur = c.x.seq.pat == p, wait = all.asked() == p && ! cur;
    const uint64_t h = 1u + (uint64_t) p * 64u + (cur ? 1u : 0u) * 2u + (wait ? 4u : 0u) + (all.written(p) ? 8u : 0u) + (free ? 16u : 0u) + (lands ? 32u : 0u) + (c.x.beat.playing ? 8192u : 0u);
    if (h != seen) { seen = h; repaint(); }
}
void PatTile::paint(juce::Graphics& g)
{
    painted(*this);
    const auto r = getLocalBounds().toFloat();
    const bool cur = c.x.seq.pat == p, wr = all.written(p), wait = all.asked() == p && ! cur;
    const float R = (float) z.r, s = wall ? z.f4 : empties ? z.f3 : z.f2;
    juce::Colour fill, ink = wr || cur || free ? col(Role::ink) : soft();
    if (cur && ! wall) fill = col(Role::ink), ink = win::over(fill);
    else if (wr || wall || empties) fill = wall && wr ? mix(button(true), col(Role::ink), 0.05f) : wall ? mix(sheet(), col(Role::ink), 0.035f) : button(empties);
    if (over) { if (fill.isTransparent()) fill = button(false); else if (! (cur && ! wall)) fill = mix(fill, col(Role::ink), 0.08f); ink = cur && ! wall ? ink : col(Role::ink); }
    if (! fill.isTransparent()) { g.setColour(fill); g.fillRoundedRectangle(r, R); }
    if (free && ! cur && ! wall) { g.setColour(edge()); g.drawRoundedRectangle(r.reduced(0.75f), R - 0.5f, 1.5f); }
    if (cur && wall) { g.setColour(col(Role::kick)); g.drawRoundedRectangle(r.reduced(1.5f), R - 1.0f, 3.0f); }
    if (wait || lands || aim) { g.setColour(aim ? col(Role::ink) : col(Role::kick)); g.drawRoundedRectangle(r.reduced(1.5f), R - 1.0f, 3.0f); }
    if (empties && ! wr) {
        const float a = z.f4, all_ = s * 0.9f + a * 0.95f, y = r.getCentreY() - all_ * 0.5f;
        text(g, P_(p), r.withY(y).withHeight(s * 0.95f), s * 0.9f, Bold, soft(), juce::Justification::centred);
        text(g, "EMPTY", r.withY(y + s * 0.9f).withHeight(a), a, Semi, soft(), juce::Justification::centred);
    } else text(g, P_(p), r, juce::jmin(s, r.getWidth() * 0.55f), Bold, ink, juce::Justification::centred);
    if (ringed()) ring(g, r);
}

// ---- small pictures ----
void sixteen(juce::Graphics& g, juce::Rectangle<float> r, uint16_t bits, juce::Colour lit)
{
    const float q = r.getWidth() < 200.0f ? 2.0f : 3.0f, w = (r.getWidth() + q) / 16.0f;
    for (int i = 0; i < 16; ++i) {
        g.setColour((bits >> i & 1) ? lit : mix(sheet(), col(Role::ink), i / 4 % 2 ? 0.04f : 0.16f));
        g.fillRoundedRectangle(r.getX() + (float) i * w, r.getY(), w - q, r.getHeight(), q * 0.8f);
    }
}
void patternSmall(juce::Graphics& g, juce::Rectangle<float> r, const PatternScreen& sc, int part, bool notes)
{
    const auto& s = sc.s;
    const int N = s.longest();
    const float q = r.getHeight() < 60.0f ? 1.5f : 4.0f, h = (r.getHeight() - 4.0f * q) / 5.0f, w = r.getWidth() / (float) N;
    auto pen = [&](int l, int st) { const bool lit = part == 0 || (l == s.hand && (part == 1 || st < 16)); g.setColour(lit ? hue(Steps::role(l)) : mix(button(true), col(Role::ink), 0.14f)); };
    for (int l = 0; l < 4; ++l) for (int i = 0; i < N; ++i) if (s.on(l, i)) { pen(l, i); g.fillRect(r.getX() + (float) i * w, r.getY() + (float) l * (h + q) + (notes ? h * 0.15f : 0.0f), juce::jmax(1.0f, w * 0.86f), notes ? h * 0.7f : h); }
    const float y = r.getY() + 4.0f * (h + q);
    const auto& L = sc.c.x.look;
    for (int i = 0; i < N; ++i) {
        const auto& t = L.s[i & 31];
        if (L.n > 0 && (t.slice == -1 || (notes && t.slice == -2))) continue;
        pen(Steps::Break, i);
        if (notes) { int e = i + 1; while (e < N && L.n > 0 && L.s[e & 31].slice == -2) ++e; g.fillRect(r.getX() + (float) i * w, y + h * 0.15f, (float) (e - i) * w - juce::jmax(1.0f, w * 0.2f), h * 0.7f); continue; }
        // the break's own wave, its loudest sample a column
        const auto& W = sc.c.x.wave;
        const int cols = (int) W.cols.size() / 4, sl = sc.sliceAt(i & 31);
        if (cols <= 0) continue;
        int a0 = i & 31;
        while (a0 > 0 && L.n > 0 && L.s[a0].slice == -2) --a0;
        const float p0 = sl < (int) W.slices.size() ? W.slices[(size_t) sl] : (float) sl / 16.0f;
        for (float x = 0.0f; x < w; x += 1.0f) {
            const float u = p0 + ((float) ((i & 31) - a0) + x / w) / 32.0f, v = u + 1.0f / w / 32.0f;
            float m = 0.0f;
            for (int k = juce::jlimit(0, cols - 1, (int) (u * (float) cols)), e = juce::jlimit(k + 1, cols, (int) (v * (float) cols)); k < e; ++k) m = juce::jmax(m, W.cols[(size_t) (4 * k)]);
            g.fillRect(r.getX() + (float) i * w + x, y + h * (0.5f - 0.5f * juce::jmin(1.0f, m)), 1.0f, juce::jmax(1.0f, h * juce::jmin(1.0f, m)));
        }
    }
}
void rollPicture(juce::Graphics& g, juce::Rectangle<float> r, int roll, int bars, float at)
{
    // (the build on its first three quarters, the silence, then what it lands on)
    const float w = r.getWidth(), x1 = w * 0.74f, x2 = w * 0.82f, n = (float) (16 * juce::jmax(1, bars)), h = r.getHeight();
    const auto red = hue(roll == 0 || roll == 5 ? Role::snare : roll == 6 || roll == 8 ? Role::brk : Role::kick);
    if (bars > 0 && roll != 4) {
        static const float PART[4][3] = { { 0.0f, 0.34f, 4.0f }, { 0.34f, 0.67f, 2.0f }, { 0.67f, 0.84f, 1.0f }, { 0.84f, 1.0f, 0.5f } };
        for (auto& q : PART) for (float t = std::round(q[0] * n); t < std::round(q[1] * n) - 0.001f; t += q[2]) {
            const float u = t / n, k = 0.2f + 0.8f * u, bw = juce::jmax(1.5f, q[2] / n * x1 - 3.0f);
            g.setColour(mix(col(Role::bg), red, at > u ? 1.0f : 0.5f));
            g.fillRoundedRectangle(r.getX() + u * x1, r.getBottom() - k * h, juce::jmin(bw, 10.0f), k * h, 1.5f);
        }
    } else if (bars > 0) { juce::Path p; p.addTriangle(r.getX(), r.getBottom(), r.getX() + x1, r.getY(), r.getX() + x1, r.getBottom()); g.setColour(mix(col(Role::bg), col(Role::ink), 0.4f)); g.fillPath(p); }
    g.setColour(col(Role::ink));
    for (int i = 0; i < 4; ++i) g.fillRoundedRectangle(r.getX() + x2 + (float) i * (w - x2) * 0.25f, r.getY(), (w - x2) * 0.25f - 3.0f, h, 2.0f);
}

// ---- the lanes' steps: every gesture on them ----
class PatternScreen::Lanes : public Touch, public Target
{
public:
    explicit Lanes(PatternScreen& ss) : Touch(ss.c), sc(ss), s(ss.s), z(ss.z), wave(ss.c, LaneWave::Break)
    {
        setName("lanes");
        hold.setName("the break");
        hold.setInterceptsMouseClicks(false, false), wave.setInterceptsMouseClicks(false, false);
        addAndMakeVisible(hold);
        hold.addAndMakeVisible(wave);
        veil.setName("over the break");
        addAndMakeVisible(veil);
        addChildComponent(head);
        head.setName("where it is");
        head.draw = [this](juce::Graphics& g, juce::Rectangle<float> r) {
            const float w = (float) sz(z, 3, 4), a = (float) sz(z, 8, 11);
            g.setColour(juce::Colours::white);
            g.fillRoundedRectangle(r.getCentreX() - w * 0.5f, r.getY() + a * 0.6f, w, r.getHeight() - a * 0.6f, 2.0f);
            juce::Path p;
            p.addTriangle(r.getCentreX() - a, r.getY(), r.getCentreX() + a, r.getY(), r.getCentreX(), r.getY() + a);
            g.fillPath(p);
        };
    }
    PatternScreen& sc;
    Steps& s;
    const Measure& z;
    struct Row { int y = 0, h = 0; } row[Steps::Lanes];   // (h 0: out of sight)
    int top = 0;                         // the ruler's foot
    bool mute = false;                   // behind a panel that isn't the lane's: half as strong, no click

    // ---- where things are ----
    int n() const { const int N = s.longest(); return sc.sight > 0 ? juce::jmin(sc.sight, N) : N; }
    int pad() const { return sz(z, 5, 7); }
    void lay(int ruler)
    {
        top = ruler;
        veil.setBounds(getLocalBounds());
        const int N = n();
        const float k = N > 32 ? 0.6f : 1.0f;
        cg = (float) sz(z, 3, 4) * k, be = (float) sz(z, 3, 5) * k, ba = (float) sz(z, 6, 5) * k;
        sw = ((float) (getWidth() - 2 * pad()) - (float) (N - 1) * cg - (float) (N / 4 - 1) * be - (float) (N / 16 - 1) * ba) / (float) N;
        waves();
        repaint();
        beat();
    }
    float at(int i) const { return (float) i * (sw + cg) + (float) (i >> 2) * be + (float) (i >> 4) * ba; }   // (from the pattern's first step)
    float x(int i) const { return std::round((float) pad() + at(i) - at(sc.from)); }
    float e(int i) const { return std::round((float) pad() + at(i) - at(sc.from) + sw); }
    juce::Rectangle<float> cell(int l, int i) const { return { x(i), (float) row[l].y, e(i) - x(i), (float) row[l].h }; }
    int names() const { return s.hand == Steps::Break && ! mute && row[Steps::Break].h > 60 ? sz(z, 21, 28) : 0; }   // (the row of names under the break)
    int stepAt(int px) const { int i = sc.from; while (i < sc.from + n() - 1 && (float) px >= (e(i) + x(i + 1)) * 0.5f) ++i; return i; }
    int laneAt(int py) const
    {
        int best = s.hand, d = 1 << 20;
        for (int l = 0; l < Steps::Lanes; ++l) if (row[l].h > 0) if (const int q = py < row[l].y ? row[l].y - py : py >= row[l].y + row[l].h ? py - row[l].y - row[l].h + 1 : 0; q < d) d = q, best = l;
        return best;
    }
    void waves()
    {
        const auto& r = row[Steps::Break];
        hold.setVisible(r.h > 0);
        if (r.h <= 0) return;
        const int N = s.longest(), all = juce::roundToInt(std::ceil(at(N - 1) + sw)), h = r.h - names();
        hold.setBounds(pad(), r.y, getWidth() - 2 * pad(), h);
        wave.setBounds(-juce::roundToInt(at(sc.from)), sz(z, 3, 5), all, h - 2 * sz(z, 3, 5));
        wave.bars(N / 16);
        const auto cc = mix(col(Role::bg), hue(Role::brk), s.hand == Steps::Break && ! mute ? 1.0f : mute && s.hand == Steps::Break ? 0.5f : 0.45f);
        wave.plain(cc, [this](double st, bool end) { const int i = (int) st; const float f = (float) (st - (double) i); return end && f == 0.0f ? std::round(at(i - 1) + sw) : std::round(at(i) + f * sw); });
    }
    void beat()
    {
        const auto& b = c.x.beat;
        if (! b.playing || b.bar64 < 0 || sw <= 0.0f) { head.setVisible(false); hs = -1; return; }
        const int N = s.longest(), st = b.bar64 % N;
        const double t = nowMs(), each = 60000.0 / juce::jmax(30.0, (double) c.x.m.bpm) / 4.0;
        if (st != hs) { hs = st, hat = b.at > 0.0 ? b.at : t; }
        if (st < sc.from || st >= sc.from + n()) { head.setVisible(false); return; }
        const float f = (float) juce::jlimit(0.0, 1.0, (t - hat) / each), next = st + 1 < sc.from + n() ? x(st + 1) : e(st);
        const int w = 2 * sz(z, 8, 11), px = juce::roundToInt(x(st) + f * (next - x(st)));
        int y1 = top;
        for (auto& r : row) if (r.h > 0) y1 = juce::jmax(y1, r.y + r.h);
        const int y0 = juce::jmax(0, top - sz(z, 11, 14));
        head.put({ px - w / 2, y0, w, y1 - y0 });
    }

    // ---- drawn ----
    juce::Colour ground(int i) const { return mix(col(Role::bg), col(Role::ink), (i >> 2) % 2 ? 0.06f : 0.105f); }
    void paint(juce::Graphics& g) override
    {
        painted(*this);
        const auto clip = g.getClipBounds();
        if (clip.getY() < top) {
            const float h = (float) top;
            for (int i = sc.from; i < sc.from + n(); i += 4) {
                const bool bar = i % 16 == 0;
                text(g, bar ? "BAR " + juce::String(i / 16 + 1) : juce::String(i + 1), { x(i), 0.0f, x(juce::jmin(i + 4, sc.from + n())) - x(i) + 20.0f, h }, z.f4, bar ? Bold : Semi, bar && ! mute ? col(Role::ink) : soft());
            }
        }
        for (int l = 0; l < Steps::Lanes; ++l) {
            if (row[l].h <= 0 || ! clip.intersects(juce::Rectangle<int>(0, row[l].y, getWidth(), row[l].h))) continue;
            lane(g, l, clip);
        }
    }
    void lane(juce::Graphics& g, int l, juce::Rectangle<int> clip)
    {
        const float R = (float) sz(z, 3, 5), y = (float) row[l].y, h = (float) row[l].h;
        const int len = s.len(l), to = sc.from + n();
        const bool me = s.hand == l, ghosts = l == Steps::Kick && sc.empty() && ! mute;
        const auto c0 = hue(Steps::role(l));
        for (int i = sc.from; i < to; ++i) {
            const auto r = cell(l, i);
            if (r.getRight() + sw + cg + 2.0f < (float) clip.getX() || r.getX() > (float) clip.getRight()) continue;
            const auto b = ground(i);
            g.setColour(mute ? mix(col(Role::bg), b, 0.5f) : b);
            g.fillRoundedRectangle(r, juce::jmin(R, r.getWidth() * 0.3f));
            if (ghosts && i % 4 == 0) {
                juce::Path p, q;
                p.addRoundedRectangle(r.reduced(1.5f), R);
                const float D[2] = { (float) sz(z, 5, 8), (float) sz(z, 4, 6) };
                juce::PathStrokeType(z.t > 0.5f ? 2.5f : 2.0f).createDashedStroke(q, p, D, 2);
                g.setColour(c0);
                g.fillPath(q);
            }
            if (l == Steps::Break || ! s.on(l, i)) continue;
            const auto v = s.drum(l, i);
            const auto lit = mix(b, c0, (me ? 1.0f : 0.45f) * (i >= len ? 0.45f : 1.0f) * (mute ? 0.5f : 1.0f));
            // (its CHANCE: how high it stands, its whole place in a line; late: further right)
            static const float H[6] = { 1.0f, 0.75f, 0.5f, 0.25f, 0.5f, 0.5f };
            const float off = std::round(sw * (float) v.nudge / 16.0f), hh = std::round(h * H[v.cond]), yy = v.cond == 5 ? y : y + h - hh;
            const int k = v.hits + 1;
            if (l == Steps::Hat && v.open && i + 1 < to) { g.setColour(mix(b, lit, 0.5f)); g.fillRect(r.getCentreX() + off, y + h * 0.3f, e(i + 1) - r.getCentreX() - off, h * 0.4f); }
            if (v.cond != 0) { g.setColour(mix(b, lit, 0.7f)); g.drawRoundedRectangle(r.translated(off, 0.0f).reduced(0.75f), R, 1.5f); }
            g.setColour(lit);
            const float gap = k > 1 ? (float) sz(z, 2, 3) : 0.0f, bw = (r.getWidth() - gap * (float) (k - 1)) / (float) k;
            for (int j = 0; j < k; ++j) g.fillRoundedRectangle(r.getX() + off + (float) j * (bw + gap), yy, juce::jmax(1.5f, bw), hh, k > 1 ? 1.5f : juce::jmin(R, bw * 0.3f));
            if (v.note != 0) {
                const auto t = (v.note > 0 ? "+" : "") + juce::String((int) v.note);
                const float f = juce::jmin(z.f4, 15.0f + 3.0f * z.t);
                if (k == 1 && width(t, f, Bold) + 2.0f <= r.getWidth() && hh > f * 1.3f) text(g, t, { r.getX() + off, y + h - f * 1.5f, r.getWidth(), f * 1.2f }, f, Bold, win::over(lit), juce::Justification::centred);
                else { g.setColour(win::over(lit)); g.fillRect(r.getX() + off + 2.0f, std::round(y + h * (0.5f - (float) v.note / 20.0f)) - 1.0f, r.getWidth() - 4.0f, 3.0f); }
            }
        }
        if (l != Steps::Break) again(g, l);
    }
    // a lane shorter than the pattern: where it starts again
    void again(juce::Graphics& g, int l) const
    {
        const int len = s.len(l), to = sc.from + n();
        if (len >= s.longest()) return;
        const float y = (float) row[l].y, h = (float) row[l].h, w = width("AGAIN", z.f4, Semi) + 8.0f;
        for (int st = len; st < to; st += len) {
            if (st < sc.from) continue;
            g.setColour(mute ? soft() : col(Role::ink));
            g.fillRect(x(st) - cg * 0.5f - be * 0.5f - 1.5f, y, z.t > 0.5f ? 2.0f : 1.5f, h);
            if (st != len && st != sc.from) continue;
            for (int a = st; a < juce::jmin(to, st + 16); ++a) {
                int b = a;
                while (b < to && ! s.on(l, b) && e(b) - x(a) < w) ++b;
                if (b < to && ! s.on(l, b)) { text(g, "AGAIN", { x(a) + 5.0f, y, w, juce::jmin(h, z.f4 * 1.7f) }, z.f4, Semi, soft()); break; }
                if (b >= to) break;
                a = b;
            }
        }
    }
    struct Seg { int a = 0, e = 0, slice = 0, reps = 1, who = 0; bool rev = false; };
    std::vector<Seg> segs() const
    {
        std::vector<Seg> v;
        const auto& L = c.x.look;
        for (int i = 0; i < 32; ++i) {
            const auto& t = L.s[i];
            if (L.n > 0 && t.slice == -2 && ! v.empty()) { v.back().e = i + 1; continue; }
            if (L.n > 0) v.push_back({ i, i + 1, t.slice, juce::jmax(1, (int) t.reps), t.who, t.rev != 0 }); else v.push_back({ i, i + 1, i / 2, 1, 0, false });
        }
        return v;
    }
    // over the break's wave and under the white line: the gaps, the names, what is framed, what is pulled
    void above(juce::Graphics& g)
    {
        const auto clip = g.getClipBounds();
        const auto& r = row[Steps::Break];
        if (r.h > 0 && clip.intersects(juce::Rectangle<int>(0, r.y, getWidth(), r.h))) {
            // (the wave is one piece: the room between the steps given back)
            g.setColour(col(Role::bg));
            for (int i = sc.from; i + 1 < sc.from + n(); ++i) g.fillRect(e(i), (float) r.y, x(i + 1) - e(i), (float) r.h);
            if (names() > 0) written(g);
        }
        const float R = (float) sz(z, 6, 9), o = (float) sz(z, 4, 6), t = (float) sz(z, 3, 4);
        auto frameOf = [&](int l, uint64_t m, bool dashed) {
            if (row[l].h <= 0) return;
            for (int i = sc.from, to = sc.from + n(); i < to;) {
                if (! (m >> i & 1)) { ++i; continue; }
                int b = i;
                while (b < to && (m >> b & 1)) ++b;
                auto q = cell(l, i).withRight(e(b - 1));
                if (l == Steps::Break && names() > 0) q.removeFromBottom((float) names() + o - 1.0f);   // (the names keep their line)
                q = q.expanded(o).reduced(t * 0.5f);
                g.setColour(col(Role::ink));
                if (dashed) { juce::Path p, d; p.addRoundedRectangle(q, R); const float D[2] = { 8.0f, 6.0f }; juce::PathStrokeType(t).createDashedStroke(d, p, D, 2); g.fillPath(d); }
                else g.drawRoundedRectangle(q, R, t);
                i = b;
            }
        };
        if (! mute) for (int l = 0; l < Steps::Lanes; ++l) frameOf(l, s.sel[l], false);
        if (mode == Held && gl >= 0) {   // (pulled: where it would go)
            const auto k = s.box();
            const int d = k.l0 == k.l1 && k.l0 != Steps::Break ? juce::jmin(gl, 3) - k.l0 : 0, by = juce::jlimit(-k.s0, 63 - k.s1, gs - s0);
            for (int l = 0; l < Steps::Lanes; ++l) if (l - d >= 0 && l - d < Steps::Lanes) { const auto m = s.sel[l - d]; if (m != 0) frameOf(l, by >= 0 ? m << by : m >> -by, true); }
        }
        if (aim >= 0) frameOf(Steps::Break, 1ull << aim, true);
        if (keys && s.cursor >= sc.from && s.cursor < sc.from + n() && row[s.hand].h > 0) ring(g, cell(s.hand, s.cursor).expanded(2.0f));
    }
    // under the break: what each piece is, or who decided it
    void written(juce::Graphics& g) const
    {
        const auto& r = row[Steps::Break];
        const auto clip = g.getClipBounds();
        const float h = (float) names(), y = (float) (r.y + r.h) - h;
        static const char* const WHO[6] = { "", "", "BRK SEQ", "SPLIT", "CHAOS", "FILL" };
        for (int lp = 0; lp < juce::jmax(1, s.longest() / 32); ++lp)
            for (auto& q : segs()) {
                const int a = q.a + 32 * lp, b = q.e + 32 * lp - 1;
                if (a < sc.from || b >= sc.from + n()) continue;
                const float x0 = x(a), w = e(b) - x0;
                if (x0 - 4.0f > (float) clip.getRight() || x0 + w + 4.0f < (float) clip.getX()) continue;
                juce::StringArray t;
                auto ink = lp > 0 ? soft() : col(Role::ink);
                if (q.slice == -1) t = { "REST", "-" }, ink = soft();
                else if (q.who == 1) { const auto m = juce::String(q.slice + 1) + (q.reps > 1 ? " X" + juce::String(q.reps) : juce::String()) + (q.rev ? " <" : ""); t = { m, juce::String(q.slice + 1) }; ink = lp > 0 ? soft() : hue(Role::brk); }
                else if (q.who > 1) t = { WHO[juce::jlimit(0, 5, q.who)], juce::String(WHO[juce::jlimit(0, 5, q.who)]).substring(0, 2) };
                else { const auto ro = roleOf(sc.roleAt(q.slice)); t = { roleName(ro, false), roleName(ro, true) }; ink = lp > 0 ? soft() : soft(); }
                const auto said = fit(t, w + 2.0f, z.f4, q.who == 1 ? Bold : Semi);
                if (width(said, z.f4, q.who == 1 ? Bold : Semi) <= w + 2.0f) text(g, said, { x0 - 4.0f, y, w + 8.0f, h }, z.f4, q.who == 1 ? Bold : Semi, ink, juce::Justification::centred);
            }
    }

    // ---- the mouse ----
    void mouseDown(const juce::MouseEvent& ev) override
    {
        Touch::mouseDown(ev);
        if (rightDown || ! down || mute) return;
        if (keys) { keys = false; s.cursor = -1; }
        l0 = laneAt(ev.y), s0 = stepAt(ev.x), last = -1, gl = -1, mode = None, mine = false, rule = ev.y < top;
        if (rule || ev.mods.isShiftDown()) { mode = Frame; if (! rule) s.frame(l0, l0, s0, s0); return; }
        s.cursor = s0;
        if (s.sel[l0] >> s0 & 1) { mode = Held, mine = true; return; }
        if (l0 == Steps::Break) { s.none(); s.take(l0); s.cursor = s0; mode = OnBreak; return; }
        if (s.on(l0, s0)) { s.none(); s.take(l0); s.frame(l0, l0, s0, s0); s.cursor = s0; mode = Held; return; }   // (a hit: in hand; pulled, it goes along)
        s.none();
        s.take(l0);
        s.cursor = s0;
        mode = Draw, puts = true, last = s0;
        s.begin();
        s.put(l0, s0, true);             // (at the press: it is heard at once)
        tell();
    }
    bool pulls() const override { return true; }
    void drawTo(int st)
    {
        if (st == last) return;
        const int d = st > last ? 1 : -1;
        while (last != st) { last += d; s.put(l0, last, puts); }
        tell();
    }
    bool breakPuts(int st) const { const auto v = s.brk(st); return v.slice == 0 || v.slice >= 2; }
    void pull(const juce::MouseEvent& ev) override
    {
        if (mute) return;
        const int st = stepAt(ev.x), l = laneAt(ev.y);
        on = { l, st };
        switch (mode) {
        case Draw: if (ev.getDistanceFromDragStart() >= 3 || st != s0) drawTo(st); break;
        case Frame: if (rule) s.frame(0, Steps::Break, s0, st); else s.frame(l0, l, s0, st); break;
        case Held:
            if (ev.getDistanceFromDragStart() < Carry::FROM && gl < 0) break;
            if (gl != l || gs != st) { gl = l, gs = st; repaint(); }
            setMouseCursor(ev.mods.isCommandDown() || ev.mods.isAltDown() ? juce::MouseCursor::CopyingCursor : juce::MouseCursor::DraggingHandCursor);
            break;
        case OnBreak:                    // up and down its pitch, along it silences or gives back
            if (ev.getDistanceFromDragStart() < Carry::FROM) break;
            s.begin();
            if (std::abs(ev.getDistanceFromDragStartY()) > std::abs(ev.getDistanceFromDragStartX())) { mode = Pitch, was = s.brk(s0).pitch; pull(ev); }
            else { mode = Draw, last = s0, puts = breakPuts(s0); s.put(l0, s0, puts); drawTo(st); }
            break;
        case Pitch: {
            const int to = juce::jlimit(-12, 12, was - ev.getDistanceFromDragStartY() / (ev.mods.isShiftDown() ? 24 : 6));
            auto v = s.brk(s0);
            if (v.pitch == to) break;
            if (v.slice < 2) v.slice = (uint8_t) (2 + sc.sliceAt(s0));   // (as the loop: it becomes its own slice, so that it has a pitch)
            v.pitch = (int8_t) to;
            Plan q;
            q.put(s0, v);
            s.write("BREAK STEP PITCH", q);
            tell();
            break;
        }
        case None: break;
        }
    }
    void letGo(const juce::MouseEvent& ev) override
    {
        if (mode == Draw || mode == Pitch) { s.end(); if (mode == Pitch || (last == s0 && puts && l0 != Steps::Break)) { s.frame(l0, l0, s0, s0); s.cursor = s0; } }
        else if (mode == Held) {
            if (gl >= 0) s.carry(gs - s0, gl, ev.mods.isCommandDown() || ev.mods.isAltDown());
            else if (mine && ! moved) sc.repeat(l0, s0, true);
        }
        else if (mode == OnBreak) { s.frame(l0, l0, s0, s0); s.cursor = s0; }
        else if (mode == Frame && rule && ! moved) s.frame(s.hand, s.hand, s0 / 16 * 16, s0 / 16 * 16 + 15);   // (a bar's number: that bar of the lane in hand)
        mode = None, gl = -1;
        setMouseCursor(juce::MouseCursor::NormalCursor);
        repaint();
        tell();
    }
    void mouseMove(const juce::MouseEvent& ev) override
    {
        const juce::Point<int> q { ev.y < top ? -1 : laneAt(ev.y), stepAt(ev.x) };
        if (q != on) { on = q; tell(); }
    }
    void mouseEnter(const juce::MouseEvent& ev) override { over = true; mouseMove(ev); c.help.over(*this, helpNow()); }
    void mouseExit(const juce::MouseEvent&) override { over = false; on = { -1, -1 }; if (! keys) c.help.gone(*this); }
    void mouseWheelMove(const juce::MouseEvent& ev, const juce::MouseWheelDetails& d) override   // (never a value: the bars in sight, when some are out of it)
    {
        if (n() >= s.longest()) { Touch::mouseWheelMove(ev, d); return; }
        wheel += (std::abs(d.deltaX) > std::abs(d.deltaY) ? d.deltaX : -d.deltaY) * (d.isReversed ? -1.0f : 1.0f);
        if (const int by = (int) (wheel * 8.0f); by != 0) { wheel = 0.0f; sc.look(sc.sight, sc.from + 4 * (by > 0 ? 1 : -1)); }
    }
    void focusGained(FocusChangeType t) override { Touch::focusGained(t); if (keyboard) { keys = true; if (s.cursor < 0) s.cursor = sc.from; repaint(); } }
    void focusLost(FocusChangeType t) override { Touch::focusLost(t); if (keys) { keys = false; repaint(); } }
    bool keyPressed(const juce::KeyPress& k) override { return sc.key(k); }

    Help helpNow() override
    {
        Help h;
        const int l = keys ? s.hand : on.x, st = keys ? s.cursor : on.y;
        if (l < 0 || st < 0) {
            h.name = "THE STEPS' NUMBERS", h.sentence = "Drag along them: every lane's steps are framed. BAR 2: that bar of the lane in hand.";
            h.key = { "RIGHT CLICK", "HOW MANY IN SIGHT" };
            return h;
        }
        h.name = juce::String(Steps::name(l)) + ", STEP " + juce::String(st + 1);
        const bool mine_ = (s.sel[l] >> st & 1) != 0;
        if (l == Steps::Break) {
            const auto& t = c.x.look.s[st & 31];
            static const char* const WHO[6] = { "AS THE LOOP", "WRITTEN", "BRK SEQ", "SPLIT", "CHAOS", "FILL" };
            h.value = t.slice >= 0 ? "SLICE " + juce::String(t.slice + 1) + (t.rev ? ", BACKWARDS" : "") + (t.reps > 1 ? ", X" + juce::String((int) t.reps) : juce::String()) : juce::String(t.slice == -1 ? "REST" : "IT RINGS ON");
            h.value += ", " + juce::String(t.slice == -2 && t.who == 0 ? "AS THE LOOP" : WHO[juce::jlimit(0, 5, (int) t.who)]);
            h.sentence = mine_ ? "It is in hand: its slice is under the lanes. A click: nothing plays there; once more: as the loop." : "A click: it is in hand, its slice and its pitch are under the lanes.";
            h.key = { "UP AND DOWN", "ITS PITCH", "SHIFT + DRAG", "SEVERAL", "RIGHT CLICK", "ITS SETTINGS" };
            return h;
        }
        const auto v = s.drum(l, st);
        juce::StringArray a { v.on ? "ON" : "OFF" };
        if (v.on) { if (v.hits) a.add(juce::String(v.hits + 1) + " HITS"); if (v.note) a.add((v.note > 0 ? "+" : "") + juce::String((int) v.note) + " ST"); if (v.open) a.add("OPEN"); if (v.cond) a.add(win::chance(v.cond)); if (v.nudge) a.add("LATE " + juce::String((int) v.nudge) + "/16"); }
        h.value = a.joinIntoString(", ");
        h.sentence = st >= s.len(l) ? "The lane starts again: this is its step " + juce::String(s.in(l, st) + 1) + "." : mine_ ? juce::String("It is in hand: its settings are under the lanes. A click takes it out.") : v.on ? juce::String("A click: it is in hand, its settings are under the lanes.") : juce::String("A click puts a hit.");
        h.key = v.on ? juce::StringArray { "PULL", "MOVES IT", "CTRL + PULL", "A COPY", "RIGHT CLICK", "ITS SETTINGS" } : juce::StringArray { "DRAG", "DRAWS", "SHIFT + DRAG", "SEVERAL", "RIGHT CLICK", "ITS SETTINGS" };
        return h;
    }
    void right(const juce::MouseEvent& ev) override
    {
        if (mute) return;
        MenuAsk a;
        if (ev.y < top) {
            a.title = "STEPS IN SIGHT";
            a.items.push_back({ .text = "ALL OF IT", .act = [this] { sc.look(0, 0); }, .on = sc.sight == 0 });
            for (int k : { 16, 32, 64 }) a.items.push_back({ .text = juce::String(k) + " STEPS", .act = [this, k, st = stepAt(ev.x)] { sc.look(k, st / 16 * 16); }, .on = sc.sight == k });
            Menu::open(*this, { ev.x, ev.y, 1, 1 }, std::move(a), &c.help);
            return;
        }
        const int l = laneAt(ev.y), st = stepAt(ev.x);
        if (! (s.sel[l] >> st & 1)) { s.none(); s.take(l); s.frame(l, l, st, st); }
        a.title = s.what();
        a.head = { { .text = "COPY", .act = [this] { s.copy(); } }, { .text = "PASTE", .act = [this] { s.paste(); }, .dim = ! s.canPaste(), .why = "NOTHING IS COPIED YET" }, { .text = "CLEAR", .act = [this] { s.clear(); } } };
        auto branch = [&](StepKnob::What w) {
            auto k = sc.knob(w);
            std::vector<Item> v;
            const int now_ = k->index();
            for (int i = 0; i < k->list()->size(); ++i) v.push_back({ .text = k->all[i], .act = [k, i] { k->set(i); }, .on = i == now_ });
            a.items.push_back({ .text = w == StepKnob::Hits ? "HITS" : k->called, .right = k->text(), .sub = std::move(v) });
        };
        if (l == Steps::Break) {
            for (auto w : { StepKnob::Slice, StepKnob::BPitch, StepKnob::Times }) branch(w);
            auto act = [&](const char* n_, std::function<void(BrkVal&)> f, bool r = false) { a.items.push_back({ .text = n_, .act = [this, n_ = juce::String(n_), f] { s.setBreak("BREAK STEP " + n_, f); }, .rule = r }); };
            act("REVERSE", [](BrkVal& v) { v.flags ^= 1; }, true);
            act("REST", [](BrkVal& v) { v = { 0, 0, 0 }; });
            act("AS THE LOOP", [](BrkVal& v) { v = {}; });
        } else {
            branch(StepKnob::Hits);
            if (l == Steps::Kick) branch(StepKnob::Note);
            if (l == Steps::Hat) { const bool o = s.drum(l, st).open; a.items.push_back({ .text = o ? "CLOSED" : "OPEN", .act = [this, o] { s.setDrums(o ? "HAT CLOSED" : "HAT OPEN", [o](StepVal& v, int k) { if (k == Steps::Hat) v.open = ! o; }); } }); }
            branch(StepKnob::Chance), branch(StepKnob::Nudge);
        }
        Menu::open(*this, { ev.x, ev.y, 1, 1 }, std::move(a), &c.help);
    }

    // ---- a slice let go on a step of the break, a break on its lane ----
    bool takes(const Cargo& k, juce::Point<int> q) override { return ! mute && q.y >= top && laneAt(q.y) == Steps::Break && (k.kind == Cargo::Slice || k.kind == Cargo::Break); }
    juce::String would(const Cargo& k, juce::Point<int> q) override { return k.kind == Cargo::Break ? "Let go: " + k.name + " plays from the loop's end." : "Let go: slice " + juce::String(k.index + 1) + " is written on step " + juce::String((stepAt(q.x) & 31) + 1) + "."; }
    void aimed(const Cargo* k, juce::Point<int> q) override { const int t = k != nullptr && k->kind == Cargo::Slice ? stepAt(q.x) : -1; if (t != aim) { aim = t; repaint(); } }
    void given(const Cargo& k, juce::Point<int> q) override
    {
        aimed(nullptr, {});
        if (k.kind == Cargo::Break) { c.proc.breakGo(k.index); return; }
        const int st = stepAt(q.x) & 31;
        auto v = s.brk(st);
        v.slice = (uint8_t) juce::jlimit(2, 65, k.index + 2), v.flags = k.sub > 0 ? (uint8_t) (k.sub - 1) : 0;
        Plan w;
        w.put(st, v);
        s.none(), s.take(Steps::Break);
        s.write("SLICE ON A STEP", w);
        s.frame(Steps::Break, Steps::Break, st, st);
    }
    bool keys = false;                   // the arrows are in use: their step is shown
    bool busy() const { return down; }
    float sw = 0.0f, cg = 4.0f, be = 5.0f, ba = 5.0f;
    Overlay head;
protected:
    juce::String said() override { return "THE STEPS, " + sc.lane(); }
private:
    juce::Component hold;
    Overlay veil { [this](juce::Graphics& g, juce::Rectangle<float>) { above(g); } };
    LaneWave wave;
    enum Mode : uint8_t { None, Draw, Frame, Held, OnBreak, Pitch } mode = None;
    int l0 = 0, s0 = 0, last = -1, gl = -1, gs = 0, was = 0, aim = -1, hs = -1;
    bool puts = true, mine = false, rule = false;
    juce::Point<int> on { -1, -1 };
    float wheel = 0.0f;
    double hat = 0.0;
};

// ---- a lane's head: its name, its sound ----
class PatternScreen::Head : public Touch, public Target
{
public:
    Head(PatternScreen& ss, int lane) : Touch(ss.c), sc(ss), z(ss.z), l(lane)
    {
        setName("head");
        acts = [this] { return menu(); };
    }
    PatternScreen& sc;
    const Measure& z;
    int l;
    bool high = false, mute = false, aim = false, onSound = false;
    juce::String number, sound;
    void look()
    {
        juce::String n, t;
        const auto& m = c.x.m;
        if (l == Steps::Kick) { n = juce::String(m.kslot); t = c.proc.library->nameOf(LibSound::Kick, m.kslot - 1); if (t.isEmpty()) t = m.kpre; }
        else if (l < Steps::Break) { t = m.dpre[l - 1]; if (t.isEmpty() || t == "OWN") t = juce::String(sc.s.q.snd[l]); }
        else t = c.x.heardBrk.isNotEmpty() ? c.x.heardBrk : juce::String(m.brk);
        if (n != number || t != sound) { number = n, sound = t; repaint(); }
    }
    float nameEm() const { return high ? z.f1 * 0.95f : z.f2 * 1.07f; }
    bool two() const { return (float) getHeight() >= nameEm() * 1.05f + z.f4 * 1.25f + 2.0f; }
    juce::Rectangle<float> under() const
    {
        const float a = nameEm() * 1.05f, b = z.f4 * 1.25f, gap = (float) sz(z, 2, 5) * 0.6f, y = ((float) getHeight() - a - b - gap) * 0.5f;
        return { pad(), y + a + gap, (float) getWidth() - pad() - 4.0f, b };
    }
    float pad() const { return (float) sz(z, 14, 22); }
    void paint(juce::Graphics& g) override
    {
        painted(*this);
        const auto r = getLocalBounds().toFloat();
        const bool me = sc.s.hand == l && ! mute;
        const auto c0 = hue(Steps::role(l)), b = mix(col(Role::bg), col(Role::ink), me ? 0.085f : over && ! mute ? 0.075f : 0.045f);
        const float R = (float) z.r, w = (float) sz(z, 4, 6);
        g.setColour(b);
        g.fillRoundedRectangle(r, R);
        { const juce::Graphics::ScopedSaveState keep(g); g.reduceClipRegion(0, 0, juce::roundToInt(w), getHeight()); g.setColour(mix(b, c0, me ? 1.0f : 0.45f)); g.fillRoundedRectangle(r, R); }
        const float s = nameEm(), a = s * 1.05f;
        const auto ink = me ? c0 : mute ? soft() : col(Role::ink);
        if (! two()) { text(g, Steps::name(l), r.withLeft(pad()), juce::jmin(s, r.getHeight() * 0.9f), Bold, ink); }
        else {
            const auto u = under();
            text(g, Steps::name(l), { pad(), u.getY() - (float) sz(z, 2, 5) * 0.6f - a, r.getWidth() - pad(), a }, s, Bold, ink);
            float x = u.getX();
            const auto second = onSound ? col(Role::ink) : soft();
            if (number.isNotEmpty()) { text(g, number, u, z.f4, Semi, second); x += width(number, z.f4, Semi) + z.f4 * 0.5f; }
            const auto t = cut(sound, u.getRight() - x, z.f4, Semi);
            text(g, t, u.withLeft(x), z.f4, Semi, second);
            if (onSound) { g.setColour(second); g.fillRect(u.getX(), u.getBottom() - 1.0f, x - u.getX() + width(t, z.f4, Semi), 1.0f); }
        }
        if (aim) { g.setColour(col(Role::ink)); g.drawRoundedRectangle(r.reduced(1.5f), R - 1.0f, 3.0f); }
        if (ringed()) ring(g, r);
    }
    void mouseMove(const juce::MouseEvent& e) override { const bool o = two() && ! mute && under().expanded(4.0f, 2.0f).contains(e.position); if (o != onSound) { onSound = o; repaint(); tell(); } }
    void mouseExit(const juce::MouseEvent& e) override { if (onSound) { onSound = false; repaint(); } Touch::mouseExit(e); }
    void click(const juce::MouseEvent& e) override
    {
        if (two() && under().expanded(4.0f, 2.0f).contains(e.position)) { go(); return; }
        if (sc.s.hand != l || sc.s.any()) { sc.s.none(); sc.s.take(l); }
    }
    void go() { c.go.take(l == Steps::Kick ? Hand { Hand::Kick, juce::jmax(0, c.x.m.kslot - 1), 0, {} } : l < 4 ? Hand { Hand::Drum, l, 0, {} } : Hand { Hand::Break, 0, 0, {} }); }
    Help helpNow() override
    {
        Help h;
        h.name = onSound ? juce::String(Steps::name(l)) + "'S SOUND" : juce::String(Steps::name(l)) + " LANE";
        h.value = (number.isNotEmpty() ? number + " " : juce::String()) + sound;
        h.sentence = onSound ? "A click opens its screen." : sc.s.hand == l ? "It is in hand: the line under the lanes is its." : "A click: it is in hand.";
        h.key = { "ITS SOUND'S NAME", "ITS SCREEN", "RIGHT CLICK", "COPY, PASTE, CLEAR" };
        return h;
    }
    MenuAsk menu()
    {
        auto& s = sc.s;
        s.none(), s.take(l);
        MenuAsk a;
        a.title = juce::String(Steps::name(l)) + " LANE";
        a.head = { { .text = "COPY", .act = [&s] { s.none(); s.copy(); } }, { .text = "PASTE", .act = [&s] { s.none(); s.paste(); }, .dim = ! s.canPaste(), .why = "NOTHING IS COPIED YET" }, { .text = "CLEAR", .act = [&s] { s.none(); s.clear(); } } };
        if (l != Steps::Break) for (int b : { 1, 2, 4 }) a.items.push_back({ .text = b == 1 ? "1 BAR" : juce::String(b) + " BARS", .act = [&s, b] { s.length(b); }, .on = s.q.bars[l] == b });
        a.items.push_back({ .text = "ITS SOUND", .act = [this] { go(); }, .rule = true });
        a.items.push_back({ .text = "ALL OF THE LANE", .act = [q = juce::Component::SafePointer<PatternScreen>(&sc)] { if (q != nullptr) q->open(This, Lane); } });
        return a;
    }
    // (a kick or a break let go on its lane: this pattern's own)
    bool takes(const Cargo& k, juce::Point<int>) override { return k.from == Cargo::Here && k.index >= 0 && ((l == Steps::Kick && k.kind == Cargo::Kick) || (l == Steps::Break && k.kind == Cargo::Break)); }
    juce::String would(const Cargo& k, juce::Point<int>) override { return "Let go: " + sc.mine() + " brings " + k.name + " with it."; }
    void aimed(const Cargo* k, juce::Point<int>) override { if (aim != (k != nullptr)) { aim = k != nullptr; repaint(); } }
    void given(const Cargo& k, juce::Point<int>) override { aimed(nullptr, {}); sc.pats.own(sc.p(), l == Steps::Kick ? 0 : 1, k.index + 1); }
protected:
    juce::String said() override { return juce::String(Steps::name(l)) + " LANE"; }
};

// ---- the strip: the chain, DROP ----
class PatternScreen::Strip : public juce::Component
{
public:
    // a place of the chain, or its +
    class Link : public Touch, public Target
    {
    public:
        enum Kind : uint8_t { Gone, Put, Auto, Plus, Empty } kind = Gone;
        Link(Strip& ss, int i) : Touch(ss.sc.c), st(ss), index(i)
        {
            setName("chain place");
            onClick = [this] { if (kind == Put) { if (cross() && onX) st.sc.pats.unlink(index); else st.sc.pats.go(at); } else if (kind != Auto) st.sc.pick(! st.sc.picking()); };
            cargo = [this] { Cargo k; if (kind == Put) k.kind = Cargo::Link, k.index = index, k.name = P_(at); return k; };
            acts = [this] { return menu(); };
        }
        Strip& st;
        int index, at = 0, join = 0;
        bool plays = false, lit = false, aim = false, onX = false;
        bool cross() const { return kind == Put && (st.sc.picking() || (st.sc.opened() == This && st.sc.tab == Chains)); }
        void is(Kind k, int p, bool on, bool crossed, int j) { const uint64_t h = (uint64_t) k | (uint64_t) p << 8 | (uint64_t) on << 20 | (uint64_t) crossed << 21 | (uint64_t) j << 22 | (uint64_t) (kind == Plus && st.sc.picking()) << 25; kind = k, at = p, plays = on, join = j; if (h != seen) { seen = h; repaint(); } }
        juce::Rectangle<float> xs() const { const float a = st.sc.z.f4; return { (float) getWidth() - a * 1.35f, 0.0f, a * 1.35f, (float) getHeight() }; }
        void mouseMove(const juce::MouseEvent& e) override { const bool o = cross() && xs().contains(e.position); if (o != onX) { onX = o; repaint(); tell(); } }
        void mouseExit(const juce::MouseEvent& e) override { onX = false; Touch::mouseExit(e); repaint(); }
        void paint(juce::Graphics& g) override
        {
            painted(*this);
            const auto& z = st.sc.z;
            const auto r = getLocalBounds().toFloat();
            const float R = (float) z.r;
            if (kind == Empty) { juce::Path p, d; p.addRoundedRectangle(r.reduced(1.0f), R); const float D[2] = { 6.0f, 5.0f }; juce::PathStrokeType(1.5f).createDashedStroke(d, p, D, 2); g.setColour(over || aim ? col(Role::ink) : edge()); g.fillPath(d);
                                 text(g, fit({ "PULL PATTERNS HERE, OR CLICK +", "PATTERNS HERE, OR CLICK +", "CLICK +", "+" }, r.getWidth() - 10.0f, z.f4, Semi), r, z.f4, Semi, soft(), juce::Justification::centred); return; }
            juce::Path box;
            const bool lf = join == 1 || join == 0, rt = join == 2 || join == 0;
            box.addRoundedRectangle(r.getX(), r.getY(), r.getWidth(), r.getHeight(), R, R, lf, rt, lf, rt);
            if (kind == Plus) {
                const bool open = st.sc.picking();
                if (over || open) { g.setColour(button(true)); g.fillPath(box); }
                g.setColour(open ? col(Role::kick) : aim ? col(Role::ink) : edge());
                g.strokePath(box, juce::PathStrokeType(open ? 4.0f : 2.0f), {});
                clear::sign(g, Icon::plus, r.getCentre(), z.f3, col(Role::ink));
                return;
            }
            const auto fill = mix(button(true), col(Role::ink), over ? 0.08f : kind == Auto ? -0.0f : 0.02f);
            g.setColour(kind == Auto ? mix(button(false), bar(), 0.3f) : fill);
            g.fillPath(box);
            if (plays) { const juce::Graphics::ScopedSaveState keep(g); g.reduceClipRegion(0, 0, getWidth(), sz(z, 4, 5)); g.setColour(col(Role::kick)); g.fillPath(box); }
            if (aim) { g.setColour(col(Role::ink)); g.drawRoundedRectangle(r.reduced(1.5f), R - 1.0f, 3.0f); }
            const bool x = cross() && r.getWidth() > z.f3 * 2.7f;
            const float s = juce::jmin(z.f3, r.getWidth() * 0.5f);
            text(g, P_(at), x ? r.withTrimmedRight(z.f4) : r, s, Bold, kind == Auto ? soft() : col(Role::ink), juce::Justification::centred);
            if (x) clear::sign(g, Icon::close, { xs().getCentreX() - 1.0f, r.getCentreY() }, z.f4 * 0.8f, onX ? col(Role::ink) : soft());
            if (ringed()) ring(g, r);
        }
        Help helpNow() override
        {
            Help h;
            const auto cn = "CHAIN C" + juce::String(st.sc.pats.chain() + 1);
            h.name = cn + (kind == Put || kind == Auto ? ", PLACE " + juce::String(index + 1) : juce::String());
            if (kind == Put) { h.value = P_(at) + (plays ? ", IT PLAYS" : ""); h.sentence = onX ? "A click takes it out." : "A click goes to it; a pattern let go here takes its place."; h.key = { "CARRY", "ELSEWHERE", "RIGHT CLICK", "TAKE IT OUT" }; }
            else if (kind == Auto) h.value = "AUTO", h.sentence = "A chain plays 4 or 8 patterns: yours again until there are four. The next one you put takes its place.";
            else h.sentence = "A click: which one comes next. Or pull a pattern here.";
            return h;
        }
        MenuAsk menu()
        {
            MenuAsk a;
            auto& t = st.sc.pats;
            const int i = index;
            if (kind == Put) {
                a.title = "PLACE " + juce::String(i + 1);
                a.items.push_back({ .text = "TAKE IT OUT", .act = [&t, i] { t.unlink(i); } });
                a.items.push_back({ .text = P_(t.inHand()) + " IN ITS PLACE", .act = [&t, i] { t.link(i, t.inHand()); } });
            }
            a.items.push_back({ .text = P_(t.inHand()) + " AT THE END", .act = [&t] { t.link(8, t.inHand()); }, .dim = t.byHand().size() > 7, .why = "THE CHAIN IS FULL: EIGHT PATTERNS" });
            a.items.push_back({ .text = "EMPTY THE CHAIN", .act = [&t] { t.emptyChain(); }, .dim = t.byHand().empty(), .why = "IT IS EMPTY", .rule = true });
            return a;
        }
        bool takes(const Cargo& k, juce::Point<int>) override { return (k.kind == Cargo::Pattern && k.from == Cargo::Here) || k.kind == Cargo::Link; }
        juce::String would(const Cargo& k, juce::Point<int>) override { return kind == Put ? "Let go: " + k.name + " plays here, in place of " + P_(at) + "." : "Let go: " + k.name + " plays after the others."; }
        void aimed(const Cargo* k, juce::Point<int>) override { if (aim != (k != nullptr)) { aim = k != nullptr; repaint(); } }
        void given(const Cargo& k, juce::Point<int>) override { aimed(nullptr, {}); st.sc.pats.placed(kind == Put ? index : 8, k); }
    protected:
        juce::String said() override { return kind == Put ? "PLACE " + juce::String(index + 1) + ", " + P_(at) : juce::String("ONE MORE"); }
    private:
        uint64_t seen = 0;
    };

    explicit Strip(PatternScreen& ss) : sc(ss), z(ss.z), board(ss.c, *this)
    {
        setName("chain and drop");
        setInterceptsMouseClicks(false, true);
        auto add = [this](const juce::String& n, const char* s_, std::function<void()> f, Big::Kind k = Big::Plain) -> Big* { auto& b = board.add<Big>(z, n, std::move(f), k); b.help.name = n, b.help.sentence = s_; return &b; };
        play = add("PLAY CHAIN", "Its patterns one after the other, from the first.", [this] { sc.pats.playChain(); });
        play->signed_ = true, play->sign = Icon::play;
        which = add("C1", "Eight chains, each up to eight patterns: which ones, and what comes after.", [this] { const bool on = sc.opened() == This && sc.tab == Chains; sc.open(on ? Nothing : This, Chains); });
        which->arrow = true;
        for (int i = 0; i < 9; ++i) { links.push_back(std::make_unique<Link>(*this, i)); addChildComponent(*links.back()); }
        drop = add("DROP", "", [this] { sc.drop(); });
        drop->join = 1, drop->dot = true;
        dropMore = add("", "Its roll, its silence, its effect, where it lands: the eight drops.", [this] { sc.w.today("DROP", [](Main& m) { m.take({ Hand::Drops }); }); });
        dropMore->signed_ = true, dropMore->sign = Icon::down, dropMore->join = 2, dropMore->help.name = "THE EIGHT DROPS";
    }
    PatternScreen& sc;
    const Measure& z;
    void look()
    {
        const auto w = sc.written();
        const auto v = sc.pats.byHand();
        const int nv = (int) v.size(), ch = sc.pats.chain();
        const bool two = w.size() > 1 || nv > 0;
        if (two != shows) { shows = two; }
        const bool on = sc.c.x.beat.chain == ch && sc.c.x.beat.playing;
        play->sign = on ? Icon::stop : Icon::play;
        play->set(on ? "STOP CHAIN" : "PLAY CHAIN"), play->help.name = on ? "STOP CHAIN" : "PLAY CHAIN";
        play->nothing(nv > 0 ? "" : "NO PATTERN IS IN THE CHAIN YET");
        which->set("C" + juce::String(ch + 1)), which->help.name = "CHAIN C" + juce::String(ch + 1);
        const auto wk = sc.opened() == This && sc.tab == Chains ? Big::Main : Big::Plain;
        if (which->kind != wk) { which->kind = wk; which->repaint(); }
        // DROP: red while the loop runs; what it lands on; once asked, how long until it comes
        const auto& d = sc.c.x.drop;
        const bool runs = sc.c.x.beat.playing != 0;
        const auto into = sc.dropsIntoAny() ? juce::String("INTO ANY") : "INTO " + P_(d.to);
        const int left = d.state == 2 ? juce::jmax(1, (int) std::ceil((float) d.bars * (1.0f - sc.c.x.beat.drop) - 0.001f)) : d.bars;
        const auto word = d.state == 0 ? into : d.bars == 0 || d.state == 1 ? juce::String("COMES") : "IN " + juce::String(left) + (left == 1 ? " BAR" : " BARS");
        drop->say({}, "DROP", word);
        drop->dot = ! runs;
        for (auto* b : { drop, dropMore }) if (const auto k = runs ? Big::Hot : Big::Plain; b->kind != k) { b->kind = k; b->repaint(); }
        drop->help.sentence = d.state == 2 ? "One more press: sooner, at the loop's end. STOP: no drop." : d.state == 1 ? juce::String("It is coming. STOP: no drop.")
                            : ! runs ? juce::String("It works while the loop runs: PLAY, then DROP.") : "The music builds, a silence, then " + (sc.dropsIntoAny() ? juce::String("any pattern") : P_(d.to)) + (d.empty ? ", which is empty." : ".");
        if (getWidth() > 0) lay(v);
        repaint();
    }
    void lay(const std::vector<uint8_t>& v)
    {
        const int b = z.b, y = (getHeight() - b) / 2, gap = juce::roundToInt((float) z.g * 0.7f);
        for (auto* k : { (juce::Component*) play, (juce::Component*) which, (juce::Component*) drop, (juce::Component*) dropMore }) k->setVisible(shows);
        for (auto& l : links) if (! shows) l->setVisible(false);
        if (! shows) return;
        int x = 0, r = getWidth();
        auto from = [&](Big* k, int w) { r -= w; k->setBounds(r, y, w, b); };
        from(dropMore, sz(z, 30, 40)), r -= 2;
        from(drop, juce::jmax(drop->wanted(), sz(z, 120, 168)));
        r -= gap;
        auto put = [&](Big* k, int w) { k->setBounds(x, y, w, b); x += w + gap; };
        // (a narrow strip: PLAY keeps its sign and its first word)
        const int n = (int) v.size(), least = n == 0 ? sz(z, 90, 200) : (n + 1) * 28;
        const int whole_ = play->wanted();
        const bool brief = x + whole_ + gap + which->wanted() + gap + least > r;
        if (brief) play->set(play->sign == Icon::stop ? "STOP" : "PLAY");
        put(play, play->wanted()), put(which, which->wanted());
        const auto* it = sc.c.x.chains.it[sc.pats.chain()];
        int autos = 0;
        while (n + autos < 8 && it[n + autos] != 0) ++autos;
        const int pos = sc.c.x.beat.chain == sc.pats.chain() && sc.c.x.beat.playing ? sc.c.x.beat.chainPos : -1;
        const bool crosses = sc.picking() || (sc.opened() == This && sc.tab == Chains);
        if (n == 0) { auto& e = *links[0]; e.is(Link::Empty, 0, false, crosses, 0); e.setBounds(x, y, juce::jmin(r - x, sz(z, 210, 330)), b); e.setVisible(r - x > 20); for (size_t i = 1; i < 9; ++i) links[i]->setVisible(false); return; }
        // (the places the core fills by itself are drawn only while the chain plays: they are where it is then)
        const int ghosts = pos >= n ? autos : 0, plus = n < 8 && ! (sc.opened() == This && sc.tab == Chains) ? 1 : 0, all = n + ghosts + plus;
        const int cw = juce::jmin((r - x + 2) / juce::jmax(1, all) - 2, n > 4 ? sz(z, 40, 62) : sz(z, 50, 76));
        for (int i = 0; i < 9; ++i) {
            auto& l = *links[(size_t) i];
            const auto k = i < n ? Link::Put : i < n + ghosts ? Link::Auto : i < all ? Link::Plus : Link::Gone;
            l.setVisible(k != Link::Gone);
            if (k == Link::Gone) { l.is(k, 0, false, false, 0); continue; }
            l.is(k, k == Link::Put ? v[(size_t) i] : k == Link::Auto ? juce::jmax(0, it[i] - 1) : 0, i == pos, crosses, all == 1 ? 0 : i == 0 ? 1 : i == all - 1 ? 2 : 3);
            l.setBounds(x + i * (cw + 2), y, cw, b);
        }
    }
    void resized() override { look(); }
    void paint(juce::Graphics& g) override { if (! shows) clear::says(g, fit({ "CHAIN AND DROP COME WITH A SECOND PATTERN", "A SECOND PATTERN: CHAIN AND DROP COME" }, (float) getWidth(), z.f4, Semi), getLocalBounds().toFloat(), z); }
    juce::Component* named(const juce::String& n)
    {
        const std::pair<const char*, Big*> q[] = { { "PLAY CHAIN", play }, { "CHAIN", which }, { "DROP", drop }, { "DROPS", dropMore } };
        for (auto& [k, b] : q) if (n == k) return b;
        if (n == "+") { for (auto& l : links) if (l->isVisible() && (l->kind == Link::Plus || l->kind == Link::Empty)) return l.get(); return nullptr; }
        if (n.startsWith("PLACE ")) return links[(size_t) juce::jlimit(0, 8, n.getTrailingIntValue() - 1)].get();
        return nullptr;
    }
private:
    Board board;
    std::vector<std::unique_ptr<Link>> links;
    Big *play, *which, *drop, *dropMore;
    bool shows = true;
};

// ---- the whole ----
// the step's pitch: one that plays as the loop becomes its own slice first (the same one), so that it has one
struct PitchKnob : StepKnob
{
    PatternScreen& sc;
    explicit PitchKnob(PatternScreen& q) : StepKnob(q.s, BPitch), sc(q) {}
    int state() override { return chosen() ? 0 : 2; }
    juce::String why() override { return "NO STEP OF THE BREAK IS IN HAND"; }
    void turn(const std::function<int(int)>& f)
    {
        if (! chosen()) return;
        Plan p;
        for (int k : s.places(Steps::Break)) {
            auto v = s.brk(k);
            const int to_ = juce::jlimit(-12, 12, f(v.pitch));
            if (to_ == v.pitch) continue;
            if (v.slice < 2) v.slice = (uint8_t) (2 + sc.sliceAt(k));
            v.pitch = (int8_t) to_;
            p.put(k, v);
        }
        if (p.any()) s.write("BREAK STEP PITCH", p);
    }
    void set(int i) override { turn([i](int) { return i - 12; }); }
    void put(float f) override { set(juce::roundToInt(f * 24.0f)); }
    void step(int n) override { turn([n](int v) { return v + n; }); }
    bool toStart() override { turn([](int) { return 0; }); return true; }
};
std::shared_ptr<StepKnob> PatternScreen::knob(int what)
{
    if (what == StepKnob::BPitch) return std::make_shared<PitchKnob>(*this);
    return std::make_shared<StepKnob>(s, (StepKnob::What) what);
}

PatternScreen::PatternScreen(Window& ww) : Screen(ww), s(ww.steps()), pats(ww.patterns()), board(ww.ctx(), *this, P::PcModel | P::PcBeat | P::PcSeq | P::PcPats | P::PcOwns | P::PcChains | P::PcDrop | P::PcLook | P::PcWave | P::PcTwenty | P::PcView << 2 | P::PcView << 3)
{
    setName("pattern screen");
    setInterceptsMouseClicks(false, true);
    pats.files = [this](int pat, bool midi) {
        Exporter::What q;
        q.kind = midi ? Exporter::Notes : Exporter::Loop, q.at = pat;
        auto f = c.proc.exporter->take(q, 900);
        if (f.isEmpty()) c.go.say("ITS FILE IS BEING MADE: PULL IT AGAIN IN A SECOND");
        return f;
    };
    area = std::make_unique<Lanes>(*this);
    addAndMakeVisible(*area);
    for (int l = 0; l < Steps::Lanes; ++l) { heads[l] = std::make_unique<Head>(*this, l); heads[l]->high = l == 0; addAndMakeVisible(*heads[l]); }
    for (int i = 0; i < 16; ++i) { row.push_back(std::make_unique<PatTile>(c, z, pats, i)); addAndMakeVisible(*row.back()); }
    for (int i = 0; i < 16; ++i) { asks.push_back(std::make_unique<PatTile>(c, z, pats, i)); auto& t = *asks.back(); t.empties = true; t.hit = [this, &t] { pats.link(8, t.p); look(); }; addChildComponent(t); }
    strip = std::make_unique<Strip>(*this);
    w.addChildComponent(*strip);
    auto add = [this](const juce::String& n, const char* s_, std::function<void()> f, Big::Kind k = Big::Plain) -> Big* { auto& b = board.add<Big>(z, n, std::move(f), k); b.help.name = n, b.help.sentence = s_; return &b; };
    more = add("MORE", "All the sixty-four, how many steps in sight, COPY and PASTE.", [this] { open(now == More ? Nothing : More); });
    more->arrow = true;
    left = add("", "The steps before.", [this] { look(sight, from - 16); }, Big::Bare), right = add("", "The steps after.", [this] { look(sight, from + 16); }, Big::Bare);
    for (auto* b : { left, right }) b->signed_ = true, b->sign = b == left ? Icon::left : Icon::right, b->help.name = b == left ? "THE BARS BEFORE" : "THE BARS AFTER", b->help.key = { "WHEEL OVER THE STEPS", "THE SAME" };
    // the line of the lane
    juce::StringArray rn;
    for (auto* n : RNAMES) rn.add(n);
    auto rv = own("RHYTHM", rn, [this] { return rhythmIs(); }, [this](int i) { rhythm(i); });
    rv->says = "The lane whole: on every beat, on the 2nd and the 4th, between the beats, on each step.";
    rhythms = &board.add<Words>(z, rv), rhythms->spread = false;
    auto bv = own("BARS", { "1", "2", "4" }, [this] { const int b = s.q.bars[juce::jmin(3, s.hand)]; return b == 1 ? 0 : b == 2 ? 1 : b == 4 ? 2 : -1; }, [this](int i) { s.length(1 << i); });
    bv->says = "How long this lane is before it starts over: each has its own.";
    bars = &board.add<Words>(z, bv, "BARS"), bars->spread = false, bars->labelEm = 2.3f;
    loops = &board.add<Words>(z, pats.value(Patterns::ItsSteps)), loops->spread = false;
    keep = add("KEEP WHAT IS HEARD", "What CHAOS, FILL and BRK SEQ play now is written on its steps, and they are off.", [this] { keepHeard(); });
    rotL = add("", "Each step one earlier; the first goes to the end.", [this] { rotate(-1); }), rotR = add("", "Each step one later; the last comes first.", [this] { rotate(1); });
    for (auto* b : { rotL, rotR }) b->signed_ = true, b->sign = b == rotL ? Icon::left : Icon::right, b->help.name = "ROTATE", b->help.value = b == rotL ? "EARLIER" : "LATER";
    // the line of the step
    hits = &board.add<Words>(z, knob(StepKnob::Hits), "HITS"), hits->spread = false, hits->labelEm = 2.1f;
    times = &board.add<Words>(z, knob(StepKnob::Times), "HITS"), times->spread = false, times->labelEm = 2.1f, times->say = { "1", "2", "3", "4" };
    auto hv = own("HAT", { "CLOSED", "OPEN" }, [this] { if (s.sel[Steps::Hat] == 0) return s.pen.open ? 1 : 0; for (int k : s.places(Steps::Hat)) if (const auto v = s.drum(Steps::Hat, k); v.on) return v.open ? 1 : 0; return 0; },
                  [this](int i) { if (s.sel[Steps::Hat] == 0) { s.pen.open = i != 0; if (s.changed) s.changed(); } else s.setDrums(i ? "HAT OPEN" : "HAT CLOSED", [i](StepVal& v, int k) { if (k == Steps::Hat) v.open = i != 0; }); });
    hv->says = "OPEN: it rings on until the next one.";
    hat = &board.add<Words>(z, hv), hat->spread = false;
    auto small = [this](int what, const juce::String& n, bool mid) { auto& k = board.add<Small>(z, knob(what), n); k.rail = true, k.middle = mid; return &k; };
    note = small(StepKnob::Note, "NOTE", true), chance = small(StepKnob::Chance, "CHANCE", false), nudge = small(StepKnob::Nudge, "NUDGE", false);
    slice = &board.add<Small>(z, knob(StepKnob::Slice), "SLICE");
    slice->arrow = true;
    slice->onOpen = [this] { open(now == Slice ? Nothing : Slice); };
    slice->as = [this](const juce::String& t) {
        if (s.sel[Steps::Break] == 0) return t;
        const int k = s.places(Steps::Break).front();
        const auto v = s.brk(k);
        if (t == "...") return t;
        if (v.slice == 0) return juce::String("REST");
        const int i = v.slice == 1 ? sliceAt(k) : v.slice - 2;
        return juce::String(i + 1) + " " + roleName(roleOf(roleAt(i)));
    };
    pitch = small(StepKnob::BPitch, "PITCH", true);
    reverse = add("REVERSE", "The slice backwards.", [this] { s.setBreak("BREAK STEP REVERSE", [on = ! reverse->face.on](BrkVal& v) { v.flags = (uint8_t) ((v.flags & ~1) | (on ? 1 : 0)); }); });
    rest = add("REST", "Nothing plays there.", [this] { s.setBreak("BREAK STEP REST", [](BrkVal& v) { v = { 0, 0, 0 }; }); });
    loop = add("AS THE LOOP", "Nothing written there: the break goes on by itself, or as CHAOS has it.", [this] { s.setBreak("BREAK STEPS AS THE LOOP", [](BrkVal& v) { v = {}; }); });
    all = add("THIS PATTERN", "Its lanes whole, the sounds it brings, COPY and CLEAR, its files for your DAW, the chains.", [this] { open(This, tab); });
    all->opens = true, all->onPanel = true;
    four = add("4X4 KICK", "A kick on every beat, in this pattern.", [this] { s.none(); s.take(Steps::Kick); s.rhythm(RHYTHMS[0], RNAMES[0]); }, Big::Plus);
    four->signed_ = true, four->sign = Icon::plus;
    same = add("SAME AS P1", "A copy of it, to change.", [this] { const auto v = written(); for (int q : v) if (q != p()) { pats.onto(q, p()); return; } }, Big::Plus);
    same->signed_ = true, same->sign = Icon::plus;
    shut = add("CLOSE", "The line of the step in hand again.", [this] { pick(false); }, Big::Main);
    shut->signed_ = true, shut->sign = Icon::close;
    board.told = [this](const XModel::Moved& m) { told(m); };
}
PatternScreen::~PatternScreen() { pats.files = nullptr; }

// ---- what its parts share ----
juce::String PatternScreen::called(int k) const
{
    auto& l = *c.proc.library;           // (as the KICK screen has them)
    if (const auto q = l.nameOf(LibSound::Kick, k - 1); q.isNotEmpty()) return q;
    if (c.x.twenty.there) if (const auto q = juce::String(juce::CharPointer_UTF8(c.x.twenty.name[k - 1])).trim(); q.isNotEmpty()) return q;
    return l.proposed(LibSound::Kick, k - 1);
}
bool PatternScreen::emptyLane(int l) const
{
    if (l == Steps::Break) { for (int i = 0; i < 32; ++i) if (! (s.brk(i) == BrkVal {})) return false; return true; }
    for (int i = 0; i < s.len(l); ++i) if (s.on(l, i)) return false;
    return true;
}
bool PatternScreen::empty() const { for (int l = 0; l < Steps::Lanes; ++l) if (! emptyLane(l)) return false; return true; }
std::vector<int> PatternScreen::written() const { std::vector<int> v; for (int i = 0; i < 64; ++i) if (pats.written(i)) v.push_back(i); return v; }
int PatternScreen::firstFree() const { for (int i = 0; i < 64; ++i) if (! pats.written(i)) return i; return -1; }
int PatternScreen::sliceAt(int step) const { const auto& L = c.x.look; if (L.n <= 0) return (step & 31) / 2; for (int i = step & 31; i >= 0; --i) if (L.s[i].slice >= 0) return L.s[i].slice; return 0; }
uint8_t PatternScreen::roleAt(int i) const { const auto& q = c.x.page[3]; return i >= 0 && i < q.nsl && i < 64 ? q.role[i] : 8; }
bool PatternScreen::one() const { int n = 0; for (auto m : s.sel) for (; m != 0; m &= m - 1) ++n; return n == 1; }
int PatternScreen::rhythmIs() const
{
    if (s.hand == Steps::Break) return -1;
    for (int r = 0; r < 4; ++r) {
        bool yes = true;
        for (int i = 0; i < s.len(s.hand) && yes; ++i) yes = s.on(s.hand, i) == ((RHYTHMS[r] >> (i & 15) & 1) != 0);
        if (yes) return r;
    }
    return -1;
}
void PatternScreen::rhythm(int i) { if (i < 0 || i > 3) return; whole(); s.rhythm(RHYTHMS[i], RNAMES[i]); }
void PatternScreen::keepHeard()
{
    auto& x = c.x;
    bool chaos = false;
    for (auto& t : x.look.s) chaos = chaos || t.who == 4;
    ++c.proc.handsOn;
    int left_ = -1;
    c.proc.hand("WHAT IS HEARD KEPT", [&](Core& k) { left_ = k.lookKeep != nullptr ? k.lookKeep() : -1; return left_ >= 0; });
    if (left_ < 0) c.go.say("NOTHING TO KEEP: THE PATTERN PLAYS IT ALREADY");
    else {
        if (! x.bseq.off && x.bseq.name[0] && x.bseq.cur != 0) c.proc.bseqEdit(5, 0, 0);
        if (chaos) for (int k = 0; k < 3; ++k) x.turn(XModel::ad(3, 13, 1), k, -200);
        c.proc.editName("WHAT IS HEARD KEPT");
        c.go.say(left_ == 0 ? juce::String("KEPT: IT IS WRITTEN IN THE PATTERN'S STEPS") : "KEPT, BUT " + juce::String(left_) + (left_ == 1 ? " STEP DOES" : " STEPS DO") + " MORE THAN A PATTERN CAN HOLD", left_ == 0 ? Tone::Good : Tone::Said);
    }
    --c.proc.handsOn;
}
void PatternScreen::repeat(int l, int st, bool)
{
    if (! one()) { s.frame(l, l, st, st); s.cursor = st; return; }   // (one of several: it alone)
    if (l != Steps::Break) { s.put(l, st, false); s.none(); return; }
    const auto v = s.brk(st);
    Plan q;
    q.put(st & 31, v.slice == 0 ? BrkVal {} : BrkVal { 0, 0, 0 });
    s.write(v.slice == 0 ? "BREAK STEPS AS THE LOOP" : "BREAK STEP REST", q);
}
void PatternScreen::look(int n, int f)
{
    const int N = s.longest(), k = n > 0 ? juce::jmin(n, N) : N;
    sight = n, from = juce::jlimit(0, juce::jmax(0, N - k), f) / 4 * 4;
    resized();
}
void PatternScreen::drop()
{
    if (! c.x.beat.playing) { c.go.say("DROP WORKS WHILE THE LOOP RUNS: PRESS PLAY, THEN DROP"); return; }
    c.proc.viewEdit(6, 2, 0, 0, 0);
}
juce::String PatternScreen::dropSays() const
{
    const auto& d = c.x.drop;
    const auto to = dropsIntoAny() ? juce::String("A PATTERN BY CHANCE") : clear::P_(d.to);
    juce::String t = d.bars == 0 ? "THE NEXT BAR" : juce::String(d.word[0]).isNotEmpty() ? juce::String(d.word[0]) + " FOR " + juce::String(d.bars) + (d.bars == 1 ? " BAR" : " BARS") : juce::String(d.bars) + (d.bars == 1 ? " BAR" : " BARS");
    const juce::String gap(d.word[2]);
    if (gap.isNotEmpty() && gap != "NONE" && gap != "0") t += ", A SILENCE";
    return t + ", THEN " + to;
}

// ---- what it says ----
PatternScreen::Line PatternScreen::line() const
{
    if (coming()) return Coming;
    if (picks) return Next;
    if (const int a = pats.asked(); a >= 0 && a != p() && c.x.beat.playing) return Waits;
    if (empty() && ! s.any()) return Blank;
    if (s.sel[Steps::Break] != 0 && ! s.drums()) return BrkStep;
    if (s.drums()) return DrumStep;
    return s.hand == Steps::Break ? BrkNext : DrumNext;
}
void PatternScreen::look()
{
    const int N = s.longest(), k = sight > 0 ? juce::jmin(sight, N) : N;
    from = juce::jlimit(0, juce::jmax(0, N - k), from) / 4 * 4;
    const int q = p(), fr = firstFree();
    const bool playing = c.x.beat.playing != 0;
    for (int i = 0; i < 16; ++i) { auto& t = *row[(size_t) i]; t.p = i == 15 && q > 15 ? q : i; t.free = t.p == fr; t.lands = coming() && ! dropsIntoAny() && c.x.drop.to == t.p; t.look(); }
    more->kind = now == More ? Big::Main : Big::Plain, more->repaint();
    juce::ignoreUnused(playing);
    for (auto& h : heads) h->look(), h->repaint();
    for (auto* w_ : { (Control*) rhythms, (Control*) bars, (Control*) loops, (Control*) hits, (Control*) times, (Control*) hat, (Control*) note, (Control*) chance, (Control*) nudge, (Control*) slice, (Control*) pitch }) w_->refresh(), w_->repaint();
    const auto r = role();
    for (auto* b : { note, chance, nudge, pitch }) b->dotColour = r;
    if (s.sel[Steps::Break] != 0) {
        bool rev = true, silent = true, as = true;
        for (int i : s.places(Steps::Break)) { const auto v = s.brk(i); rev = rev && (v.flags & 1) != 0; silent = silent && v.slice == 0; as = as && v == BrkVal {}; }
        reverse->on(rev), rest->on(silent), loop->on(as);
    }
    const auto l = line();
    label = l == Coming ? juce::String("DROP") : l == Next ? juce::String(pats.byHand().empty() ? "WHICH ONE COMES FIRST" : "WHICH ONE COMES NEXT") : l == Waits ? clear::P_(pats.asked()) + " COMES AT THE END OF THE LOOP" : l == Blank || l == BrkNext ? juce::String("CLICK A STEP") : l == DrumNext ? juce::String("NEXT STEPS") : s.what();
    says_ = l == Coming ? dropSays() + ".  DROP AGAIN: SOONER" : l == Waits ? mine() + " PLAYS UNTIL THEN" : l == DrumNext ? juce::String("A CLICK ON A STEP PUTS A HIT") : l == BrkNext ? juce::String("THEN ITS SLICE. CLICK IT AGAIN: NOTHING PLAYS THERE") : l == Next ? juce::String("EACH CLICK ADDS ONE") : juce::String();
    if (const auto v = written(); l == Blank) { int from_ = -1; for (int i : v) if (i != q) { from_ = i; break; } same->set("SAME AS " + clear::P_(juce::jmax(0, from_))); same->face.dim = false; same->setVisible(from_ >= 0); }
    if (getWidth() > 50) resized();
    if (sheet != nullptr) sheet->fresh();
    strip->look();
    repaint();
}
void PatternScreen::told(const XModel::Moved& m)
{
    if (m.has(P::PcBeat)) area->beat();
    if (m.has(P::PcModel | P::PcSeq | P::PcPats | P::PcOwns | P::PcChains | P::PcDrop | P::PcLook | P::PcWave | P::PcTwenty | P::PcView << 2 | P::PcView << 3) || m.all) { if (area->busy() && ! m.has(P::PcSeq | P::PcLook)) return; look(); return; }
    if (m.has(P::PcBeat)) {
        const auto& b = c.x.beat;
        const int h = (b.playing ? 1 : 0) | (b.chain + 1) << 1 | (b.chainPos + 1) << 5 | (pats.asked() + 1) << 9 | (int) (b.drop * 16.0f) << 16;
        if (h != beatIs) { beatIs = h; look(); }
    }
}

// ---- its panels ----
void PatternScreen::open(Open o, int t, int l)
{
    picks = false;
    if (t >= 0) tab = t;
    list = l;
    now = o;
    if (sheet != nullptr) {
        sheet->setVisible(false);
        dead.push_back(std::move(sheet));
        juce::MessageManager::callAsync([me = juce::Component::SafePointer<PatternScreen>(this)] { if (me != nullptr) me->dead.clear(); });
    }
    if (o != Nothing) { sheet = patternPanel(*this); addAndMakeVisible(*sheet); }
    look();
}
void PatternScreen::pick(bool b)
{
    if (b && now != Nothing) open(Nothing);
    picks = b;
    look();
}
bool PatternScreen::escape()
{
    if (area->keys) { area->keys = false; s.none(); return true; }
    if (picks) { pick(false); return true; }
    if (now != Nothing) { if (sheet != nullptr && sheet->up()) return true; open(Nothing); return true; }
    if (s.any()) { s.none(); return true; }
    return false;
}
juce::Component* PatternScreen::foot() { const bool here = isVisible(); strip->setVisible(here); return here ? strip.get() : nullptr; }
bool PatternScreen::copy(bool paste)
{
    if (paste) { if (s.any() || s.canPaste()) s.paste(s.cursor); else pats.paste(p()); } else if (s.any()) s.copy(); else pats.copy(p());
    return true;
}
// the keyboard on the steps: as in the other window
bool PatternScreen::key(const juce::KeyPress& k)
{
    using K_ = juce::KeyPress;
    const auto mods = k.getModifiers();
    const int N = s.longest(), code = k.getKeyCode();
    auto show = [&] {
        area->keys = true;
        if (s.cursor < from || s.cursor >= from + area->n()) look(sight, s.cursor / 16 * 16); else look();
        area->repaint();
        c.help.over(*area, area->helpNow());
        return true;
    };
    auto go = [&](int dx, int dy) {
        const int was_ = juce::jmax(0, s.cursor);
        if (! area->keys && s.cursor < 0) { s.cursor = from; return show(); }
        s.cursor = ((was_ + dx) % N + N) % N;
        const int cur = s.cursor;
        if (mods.isShiftDown() && dx != 0) {
            const auto b = s.box();
            if (! s.any()) s.frame(s.hand, s.hand, was_, cur); else s.frame(b.l0, b.l1, was_ == b.s1 ? b.s0 : was_ == b.s0 ? b.s1 : juce::jmin(b.s0, cur), cur);
        } else {
            if (dy != 0) s.take(juce::jlimit(0, (int) Steps::Break, s.hand + dy));
            s.none();
            if (s.hand == Steps::Break || s.on(s.hand, cur)) s.frame(s.hand, s.hand, cur, cur);   // (a hit: in hand, as a click has it)
        }
        s.cursor = cur;
        return show();
    };
    if (now == Nothing || (now == This && tab == Lane) || now == Slice) {
        if (k.isKeyCode(K_::leftKey)) return go(-1, 0);
        if (k.isKeyCode(K_::rightKey)) return go(1, 0);
        if (k.isKeyCode(K_::upKey)) return go(0, -1);
        if (k.isKeyCode(K_::downKey)) return go(0, 1);
    }
    if (mods.isCommandDown()) {
        if (code == 'A') { s.frame(s.hand, s.hand, 0, s.len(s.hand) - 1); return true; }
        if (code == 'X') { s.copy(); s.clear(); return true; }
        return false;
    }
    if (s.cursor < 0 && ! s.any()) return false;
    if (k == K_::returnKey && s.cursor >= 0) {
        const int cur = s.cursor;
        if (s.hand == Steps::Break || s.on(s.hand, cur)) { if (! s.any()) s.frame(s.hand, s.hand, cur, cur); else repeat(s.hand, cur, true); } else { s.put(s.hand, cur, true); s.frame(s.hand, s.hand, cur, cur); }
        s.cursor = cur;
        return show();
    }
    if (k.isKeyCode(K_::deleteKey) || k.isKeyCode(K_::backspaceKey)) { const int cur = s.cursor; if (! s.any()) s.frame(s.hand, s.hand, cur, cur); s.clear(); s.none(); s.cursor = cur; return true; }
    if (code >= '1' && code <= '4' && (s.any() || area->keys)) {   // (1 to 4 are the black keys when no step is in hand)
        const int cur = s.cursor;
        if (! s.any()) s.frame(s.hand, s.hand, cur, cur);
        knob(s.hand == Steps::Break ? StepKnob::Times : StepKnob::Hits)->set(code - '1');
        return true;
    }
    return false;
}
juce::Rectangle<int> PatternScreen::cell(int l, int i) const { return area->cell(l, i).getSmallestIntegerContainer(); }
juce::Component* PatternScreen::named(const juce::String& n)
{
    const std::pair<const char*, juce::Component*> q[] = { { "MORE", more }, { "THIS PATTERN", all }, { "RHYTHM", rhythms }, { "BARS", bars }, { "ROTATE<", rotL }, { "ROTATE>", rotR }, { "LOOP PLAYS", loops }, { "KEEP", keep }, { "HITS", hits },
        { "TIMES", times }, { "HAT", hat }, { "NOTE", note }, { "CHANCE", chance }, { "NUDGE", nudge }, { "SLICE", slice }, { "PITCH", pitch }, { "REVERSE", reverse }, { "REST", rest }, { "AS THE LOOP", loop }, { "4X4", four }, { "SAME AS", same },
        { "SHUT", shut }, { "STEPS", area.get() }, { "PANEL", sheet.get() }, { "<BARS", left }, { "BARS>", right } };
    for (auto& [k, c_] : q) if (n == k) return c_;
    for (int l = 0; l < Steps::Lanes; ++l) if (n == "HEAD " + juce::String(Steps::name(l))) return heads[l].get();
    if (n.startsWith("NEXT P")) { for (auto& t : asks) if (t->isVisible() && t->p == n.getTrailingIntValue() - 1) return t.get(); return nullptr; }
    if (n.startsWithChar('P') && n.substring(1).containsOnly("0123456789")) { for (auto& t : row) if (t->p == n.getTrailingIntValue() - 1) return t.get(); return nullptr; }
    if (auto* k = strip->named(n)) return k;
    return sheet != nullptr ? sheet->named(n) : nullptr;
}

// ---- where things are ----
void PatternScreen::resized()
{
    if (getWidth() < 50 || getHeight() < 50) return;
    auto r = getLocalBounds().reduced(z.m, z.g);
    const int HW = sz(z, 148, 232), GP = sz(z, 12, 20), LG = sz(z, 6, 10), RUL = sz(z, 17, 20), RG = sz(z, 5, 9), R3 = sz(z, 29, 40);
    auto h = r.removeFromTop(z.b);
    more->setBounds(h.removeFromRight(more->wanted()));
    h.removeFromRight(z.gap());
    for (int i = 0; i < 16; ++i) { const int a = i * (h.getWidth() + z.gap() / 2) / 16, b = (i + 1) * (h.getWidth() + z.gap() / 2) / 16 - z.gap() / 2; row[(size_t) i]->setBounds(h.getX() + a, h.getY(), b - a, h.getHeight()); }
    r.removeFromTop(z.g);
    // the high lane ends where a half panel begins: nothing over a panel moves as it opens
    const int half = juce::jlimit(200, juce::jmax(200, r.getHeight() - z.g - 84), z.half), high = juce::jmax(30, r.getHeight() - half - z.g - RUL - RG);
    const bool open_ = now != Nothing, slim = open_ && ! (now == Slice || (now == This && tab == Lane));
    if (open_) sheet->setBounds(r.withTop(r.getBottom() - half));
    auto line_ = r.removeFromBottom(z.b);
    r.removeFromBottom(z.g);
    auto tools = r.removeFromBottom(R3);
    r.removeFromBottom(z.g);
    const int pad = area->pad(), top = RUL + RG, low = juce::jmax(40, r.getHeight() - top - high - 4 * LG);
    const float one_ = (float) low / 4.75f;
    int y = top;
    for (int l = 0; l < Steps::Lanes; ++l) {
        const bool in = open_ ? l == s.hand : true;
        const int hh = open_ || l == 0 ? high : l == Steps::Break ? r.getHeight() - y : juce::roundToInt(one_);
        area->row[l] = { in ? (open_ ? top : y) : 0, in ? hh : 0 };
        heads[l]->high = open_ || l == 0, heads[l]->mute = slim;
        heads[l]->setVisible(in);
        if (in) heads[l]->setBounds(r.getX(), r.getY() + area->row[l].y, HW, hh);
        if (! open_) y += hh + LG;
    }
    area->mute = slim;
    const juce::Rectangle<int> a(r.getX() + HW + GP - pad, r.getY(), r.getWidth() - HW - GP + 2 * pad, (open_ ? top + high : r.getHeight()) + pad);
    if (area->getBounds() != a) area->setBounds(a);
    area->lay(top);
    if (sheet != nullptr) sheet->toFront(false);
    // the bars out of sight: where one is, in the corner over the names
    const bool some = area->n() < s.longest();
    left->setVisible(some), right->setVisible(some);
    sightAt = { r.getX(), r.getY(), HW, RUL };
    if (some) { const int k = juce::roundToInt(z.f4 * 1.3f); left->em = right->em = z.f4; left->setBounds(r.getX(), r.getY() - 2, k, RUL + 4), right->setBounds(r.getX() + k, r.getY() - 2, k, RUL + 4); sightAt = sightAt.withTrimmedLeft(2 * k + 4); left->nothing(from > 0 ? "" : "THESE ARE THE FIRST"), right->nothing(from + area->n() < s.longest() ? "" : "THESE ARE THE LAST"); }
    lay(tools, line_);
}
void PatternScreen::lay(juce::Rectangle<int> t, juce::Rectangle<int> f)
{
    const bool plain = now == Nothing, brk = s.hand == Steps::Break;
    const int HW = sz(z, 148, 232) + sz(z, 12, 20), gap = z.gap();
    // the lane's line
    for (auto* k : { (juce::Component*) rhythms, (juce::Component*) bars }) k->setVisible(plain && ! brk);
    for (auto* k : { (juce::Component*) loops, (juce::Component*) keep }) k->setVisible(plain && brk);
    for (auto* k : { rotL, rotR }) k->setVisible(plain);
    toolLab = t.withWidth(HW - gap);
    auto m = t.withTrimmedLeft(HW);
    for (auto* b : { rotR, rotL }) { b->setBounds(m.removeFromRight(t.getHeight())); m.removeFromRight(gap); }
    rotLab = m.removeFromRight(juce::roundToInt(width("ROTATE", z.f4, Semi) + 4.0f));
    m.removeFromRight(z.g);
    if (! brk) { bars->setBounds(m.removeFromRight(bars->wanted())); rhythms->setBounds(m.removeFromLeft(juce::jmin(m.getWidth(), rhythms->wanted()))); }
    else { loops->setBounds(m.removeFromLeft(juce::jmin(m.getWidth(), loops->wanted()))); m.removeFromLeft(gap); keep->setBounds(m.removeFromLeft(juce::jmin(m.getWidth(), keep->wanted()))); }
    // the step's line, whatever it is about
    const auto l = line();
    auto see = [&](juce::Component* k, bool b) { k->setVisible(plain && b); };
    const bool dr = l == DrumStep || l == DrumNext, bs = l == BrkStep;
    see(hits, dr), see(note, dr && s.hand == Steps::Kick), see(hat, dr && s.hand == Steps::Hat), see(chance, dr), see(nudge, dr);
    see(slice, bs), see(pitch, bs), see(times, bs), see(reverse, bs), see(rest, bs), see(loop, bs);
    see(four, l == Blank), see(all, l != Next), see(shut, l == Next);
    if (l != Blank || ! plain) same->setVisible(false);
    for (auto& k : asks) k->setVisible(false);
    pic = sayAt = {};
    auto x = f;
    if (l == Next) { shut->setBounds(x.removeFromRight(shut->wanted())); x.removeFromRight(z.g); } else { all->setBounds(x.removeFromRight(all->wanted())); x.removeFromRight(z.g); }
    const int lw = juce::roundToInt(std::ceil(juce::jmax(width(label, z.f2, Bold), l == Blank ? width("A HIT GOES IN.  OR:", z.f4, Semi) : 0.0f))) + z.g;
    lab = x.removeFromLeft(l == Waits || l == Next || l == Blank ? lw : juce::jmax(HW, lw));
    auto put = [&](juce::Component* k) { if (! k->isVisible()) return; const int w_ = juce::jmin(wantedOf(*k), x.getWidth()); k->setBounds(x.removeFromLeft(w_)); x.removeFromLeft(gap); };
    if (dr) { put(hits); x.removeFromLeft(gap / 2); put(note), put(hat), put(chance), put(nudge); }
    else if (bs) {
        // (in a small window the slice's number says enough without its word, rather than the last button's letters against its edges)
        int all_ = gap / 2;
        for (auto* k : { (juce::Component*) slice, (juce::Component*) pitch, (juce::Component*) times, (juce::Component*) reverse, (juce::Component*) rest, (juce::Component*) loop }) all_ += wantedOf(*k) + gap;
        if (all_ - gap > x.getWidth()) { slice->setBounds(x.removeFromLeft(slice->wanted() - slice->nameWide())); x.removeFromLeft(gap); } else put(slice);
        put(pitch), put(times); x.removeFromLeft(gap / 2); put(reverse), put(rest), put(loop); }
    else if (l == Blank) {
        // (the two large ones are a little higher than the line)
        const int hh = sz(z, 44, 64);
        auto big = [&](Big* b, const juce::String& under, int w_) { if (! b->isVisible()) return; b->after = under; b->setBounds(juce::Rectangle<int>(x.getX(), f.getCentreY() - hh / 2, juce::jmin(w_, x.getWidth()), hh)); x.removeFromLeft(b->getWidth() + gap); };
        sayAt = {};
        x.removeFromLeft(z.g);
        big(four, "ON EVERY BEAT", four->wanted() + z.b), big(same, "A COPY, TO CHANGE", same->wanted() + z.b);
    } else if (l == Coming) { pic = x.removeFromLeft(sz(z, 180, 400)).reduced(0, z.b / 10); x.removeFromLeft(z.g); }
    else if (l == Next) {
        auto v = written();
        for (int i = 0; i < 64 && v.size() < 16; ++i) if (! pats.written(i)) v.push_back(i);
        const int tw = sz(z, 50, 76), sayW = juce::roundToInt(width(says_, z.f4, Semi)) + z.g;
        int n = juce::jmin(16, (int) v.size(), (x.getWidth() + gap) / (tw + gap));
        if ((int) v.size() > n && n > 5) n = juce::jmin(n, juce::jmax(5, (x.getWidth() - sayW + gap) / (tw + gap)));
        for (int i = 0; i < n; ++i) { auto& k = *asks[(size_t) i]; k.is(v[(size_t) i]); k.look(); k.setVisible(plain); k.setBounds(x.removeFromLeft(tw)); x.removeFromLeft(gap); }
    }
    if (l != Blank) sayAt = x;
}
void PatternScreen::paint(juce::Graphics& g)
{
    painted(*this);
    if (left->isVisible()) text(g, "BARS " + juce::String(from / 16 + 1) + "-" + juce::String((from + area->n() + 15) / 16) + " OF " + juce::String(s.longest() / 16), sightAt.toFloat(), z.f4, Semi, soft());
    if (now != Nothing) return;
    const bool several = s.any() && ! one();
    text(g, s.hand == Steps::Break ? juce::String("THE LOOP PLAYS") : several ? juce::String("THESE STEPS") : lane() + " LANE", toolLab.toFloat(), z.f3, Bold, soft());
    text(g, "ROTATE", rotLab.toFloat(), z.f4, Semi, soft(), juce::Justification::centredRight);
    const auto l = line();
    if (l == Blank) says(g, "A HIT GOES IN.  OR:", juce::Rectangle<int>(lab.getX(), lab.getCentreY() + juce::roundToInt(z.f2 * 0.42f), lab.getWidth(), juce::roundToInt(z.f4 * 1.5f)).toFloat(), z);
    const bool cold = l == DrumNext || l == BrkNext || l == Blank || l == Next || l == Waits;
    text(g, label, (l == Blank ? lab.translated(0, -juce::roundToInt(z.f4 * 0.75f)) : lab).toFloat(), z.f2, Bold, cold ? col(Role::ink) : hue(l == Coming ? Role::kick : role()));
    if (! sayAt.isEmpty()) clear::says(g, fit({ says_, says_.upToFirstOccurrenceOf(".", false, false) }, (float) sayAt.getWidth(), z.f4, Semi), sayAt.toFloat(), z);
    if (l == Coming && ! pic.isEmpty()) {
        int roll = 0;
        static const char* const R[10] = { "SNARE ROLL", "KICK ROLL", "KICK+SNARE", "STUTTER", "NO ROLL", "SNARE+BRK", "KICK+BRK", "ALL ROLL", "BRK ROLLS", "KICK CLIMB" };
        for (int i = 0; i < 10; ++i) if (juce::String(c.x.drop.word[0]) == R[i]) roll = i;
        rollPicture(g, pic.toFloat(), roll, c.x.drop.bars, c.x.beat.drop);
    }
}
std::unique_ptr<Screen> patternScreen(Window& w) { return std::make_unique<PatternScreen>(w); }
} // namespace win::clear
