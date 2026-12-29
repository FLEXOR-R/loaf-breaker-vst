// Grid.h says what this is
#include "Grid.h"
#include "Shelf.h"
#include "../Library.h"
#include "Waves.h"

namespace win
{
using P = LoafBreakerProcessor;
static double nowMs() { return juce::Time::getMillisecondCounterHiRes(); }
static juce::Rectangle<float> R(float x, float y, float w, float h) { return { x, y, w, h }; }
static uint64_t hashOf(uint64_t h, const void* p, size_t n) { auto* b = static_cast<const uint8_t*>(p); for (size_t i = 0; i < n; ++i) h = (h ^ b[i]) * 1099511628211ull; return h; }
template <class T> static uint64_t hashOf(uint64_t h, const T& v) { return hashOf(h, &v, sizeof v); }
static Role sliceRole(int bits) { return roleOf((uint8_t) bits); }          // (the picture above says the same)
static const char* sliceName(int bits) { return roleName(roleOf((uint8_t) bits)); }
// who decided a step of the break (lb_look): its line over the wave, its words at the foot
static Role whoRole(int w) { static const Role N[6] = { Role::N, Role::value, Role::hit, Role::punch, Role::fx, Role::tok }; return N[juce::jlimit(0, 5, w)]; }
static const char* whoName(int w) { static const char* const N[6] = { "AS THE LOOP", "WRITTEN HERE", "BRK SEQ", "SPLIT", "CHAOS", "FILL" }; return N[juce::jlimit(0, 5, w)]; }
static const char* const BSEQ[5] = { "KICK", "SNARE", "HAT", "SLICES", "FX" };
static Role bseqRole(int r) { static const Role N[5] = { Role::kick, Role::snare, Role::hat, Role::brk, Role::fx }; return N[r]; }
static XModel::Ad mix(int part) { return XModel::ad(3, 5, part); }   // MIX: 0 LEVELS, 2 MASTER, 3 DUCK

// ---- the ruler and the lanes: one place for the mouse ----
class Grid::Area : public Touch, public Target
{
public:
    explicit Area(Grid& gg) : Touch(gg.c), g(gg), s(gg.steps)
    {
        setName("steps");
        setOpaque(true);
        setMouseClickGrabsKeyboardFocus(true);
        help.name = "STEPS";
        addChildComponent(head);
        // (29 Dec 2026) nothing in the four lanes: a kick on every beat is one click away, where the ear waits for it
        offer.setName("+ 4X4 KICK");
        offer.help.name = "+ 4X4 KICK", offer.help.sentence = "A kick on every beat, in this pattern.";
        offer.face.edge = Role::kick;
        offer.onClick = [this] {
            Plan p;
            for (int i = 0; i < s.len(Steps::Kick); i += 4) { auto v = s.pen; v.on = true; p.put(Steps::Kick, i, v); }
            s.write("KICK 4X4", p);
        };
        addChildComponent(offer);
    }
    ~Area() override { if (mode == Draw || mode == Pitch) s.end(); }   // (29 Dec 2026: the window shut on a hand that draws; else UNDO waits for it for ever)
    bool offers() const { for (auto& l : s.q.mask) for (auto m : l) if (m != 0) return false; return g.shown == Steps::Break || g.shown == Steps::Kick; }
    void offerNow()
    {
        const bool on = c.x.seq.pat >= 0 && offers();
        const auto r = laneRow(0);
        const int x = n() >= 64 ? X(4) : X(1), w = juce::jmax(X(4) - X(1), offer.wantedWidth());
        offer.setBounds(x, r.getY() + 1, w, juce::jmin(28, r.getHeight() - 2));
        if (on == offer.isVisible()) return;
        offer.setVisible(on);
        repaint(r);
    }
    Grid& g;
    Steps& s;
    Button offer { g.c, "+ 4X4 KICK" };
    Playhead head;
    Still still[Rows], ruled;
    enum Mode : uint8_t { None, Draw, Frame, Held, OnBreak, Pitch } mode = None;
    int l0 = 0, s0 = 0, last = -1, was = 0, gl = -1, gs = 0;   // where the hand went down; its last step; what it draws; where a carried frame is
    bool puts = true;
    juce::Point<int> at { -1, -1 };      // the lane and step under the mouse
    juce::Point<int> aim { -1, -1 };     // .. a carried thing would go to

    // ---- where things are (its own coordinates: the ruler at the top) ----
    int n() const { return g.seen(); }
    float sw() const { return (float) getWidth() / (float) n(); }
    int X(int i) const { return juce::roundToInt((float) i * sw()); }
    int top(int l) const { return g.y[l] - g.ry; }
    juce::Rectangle<int> laneRow(int l) const { return { 0, top(l), getWidth(), g.h[l] - 2 }; }
    int laneAt(int yy) const { for (int l = Rows; --l >= 0;) if (yy >= top(l)) return l; return 0; }
    int stepAt(int xx) const { return g.from + juce::jlimit(0, n() - 1, (int) ((float) juce::jlimit(0, getWidth() - 1, xx) / sw())); }
    bool between(int yy) const { for (int l = 1; l < Rows; ++l) if (yy >= top(l) - 2 && yy <= top(l)) return true; return false; }

    // ---- painted ----
    void paint(juce::Graphics& gr) override
    {
        painted(*this);
        gr.fillAll(col(Role::bg));
        const auto clip = gr.getClipBounds();
        const juce::Rectangle<int> r(0, 0, getWidth(), g.y[0] - g.ry);
        if (clip.intersects(r)) ruled.draw(gr, r, hashOf(hashOf(7, n()), g.from), [&](juce::Graphics& q) { ruler(q, r.toFloat()); });
        for (int l = 0; l < Rows; ++l) {
            const auto b = laneRow(l);
            if (! clip.intersects(b)) continue;
            still[l].draw(gr, b, content(l), [&](juce::Graphics& q) { lane(q, l, (float) b.getWidth(), (float) b.getHeight()); }, true);
            if (l < Steps::Lanes) chosen(gr, l, b.toFloat());
        }
    }
    uint64_t content(int l) const
    {
        uint64_t h = hashOf(hashOf(hashOf(1469598103934665603ull, n()), g.from), g.h[l]);
        auto& x = c.x;
        if (l < 4) {
            h = hashOf(h, s.q.mask[l], sizeof s.q.mask[l]), h = hashOf(h, s.q.sb[l], 64), h = hashOf(h, s.q.bars[l]);
            if (l == 0) { h = hashOf(h, s.q.note, 64), h = hashOf(h, pic.get()), h = hashOf(h, x.m.bpm); }
            if (l == 2) h = hashOf(h, s.q.hopen, 32);
            return hashOf(hashOf(h, s.hand == l), l == 0 && offers());
        }
        if (l == Steps::Break) {
            h = hashOf(h, g.bseqRows);
            if (g.bseqRows) { h = hashOf(h, x.bseq.n, sizeof x.bseq.n), h = hashOf(h, x.bseq.st, sizeof x.bseq.st), h = hashOf(h, x.bseq.mark, sizeof x.bseq.mark); return hashOf(hashOf(h, x.bseq.off), x.bseq.cur); }
            h = hashOf(h, x.look.n), h = hashOf(h, x.look.s, sizeof x.look.s), h = hashOf(h, s.q.brk, sizeof s.q.brk), h = hashOf(h, x.wave.serial);
            return hashOf(hashOf(h, x.page[6].role, 64), s.hand == l);
        }
        return h;
    }
    void ruler(juce::Graphics& q, juce::Rectangle<float> r)
    {
        const int each = n() == 16 ? 1 : 4;
        for (int i = 0; i < n(); i += each) {
            const int st = g.from + i;
            const bool bar = st % 16 == 0;
            text(q, bar ? "BAR " + juce::String(st / 16 + 1) : juce::String(st + 1), R((float) X(i), 0.0f, (float) each * sw() - 4.0f, r.getHeight() - 1.0f), 13.0f, bar ? Bold : Medium, bar ? Role::ink : Role::dim);
        }
    }
    void ground(juce::Graphics& q, float h) const
    {
        const auto a = win::mix(col(Role::panel), col(Role::ink), 0.065f), b = win::mix(col(Role::panel), col(Role::ink), 0.03f), t = win::mix(col(Role::panel), col(Role::ink), 0.155f);
        for (int i = 0; i < n(); ++i) {
            const float x = (float) X(i), w = (float) (X(i + 1) - X(i) - (i % 4 == 3 ? 2 : 1));
            q.setColour((g.from + i) % 16 < 8 ? a : b);
            q.fillRect(x, 0.0f, w, h);
            if (i % 4 == 0) { q.setColour(t); q.fillRect(x, 0.0f, w, 1.0f); }
        }
    }
    std::shared_ptr<const P::Pic> pic;   // the kick in hand
    void lane(juce::Graphics& q, int l, float w, float h)
    {
        q.fillAll(col(Role::well));
        if (l == Out) { if (g.strip == nullptr) text(q, "WHAT GOES OUT IS DRAWN HERE", R(6.0f, 0.0f, w, h), 13.0f, Medium, Role::dim); return; }
        if (l == Steps::Break) { g.bseqRows ? rows(q, w, h) : brk(q, w, h); return; }
        ground(q, h);
        if (l == 0 && offers()) {        // (where they would go)
            q.setColour(win::mix(col(Role::panel), col(Role::kick), 0.75f));
            for (int i = 0; i < n(); i += 4) { const float D[2] = { 3.0f, 3.0f }; const auto b = R((float) X(i) + 0.5f, 0.5f, (float) (X(i + 1) - X(i)) - 2.0f, h - 1.0f); for (auto e : { juce::Line<float>(b.getTopLeft(), b.getTopRight()), juce::Line<float>(b.getTopRight(), b.getBottomRight()), juce::Line<float>(b.getBottomLeft(), b.getBottomRight()), juce::Line<float>(b.getTopLeft(), b.getBottomLeft()) }) q.drawDashedLine(e, D, 2, 1.0f); }
        }
        const auto c0 = col(Steps::role(l)), well = col(Role::well);
        const int len = s.len(l);
        // the hits there are, in sight: each kick's sound behind it, until the next
        struct Hit { float at; int step, k; };
        std::vector<Hit> hit;
        for (int i = g.from - 16; i < g.from + n(); ++i)
            if (i >= 0 && s.on(l, i)) { const auto v = s.drum(l, i); for (int k = 0; k <= v.hits; ++k) hit.push_back({ (float) (i - g.from) + (float) v.nudge / 16.0f + (float) k / (float) (v.hits + 1), i, k }); }
        if (l == 0 && pic != nullptr && pic->peak > 0.0f && pic->n > 0) {
            const float stepMs = 60000.0f / juce::jmax(30.0f, c.x.m.bpm) / 4.0f, perPx = stepMs / sw() * (float) pic->n / (float) pic->ms;
            for (size_t j = 0; j < hit.size(); ++j) {
                const float x0 = hit[j].at * sw(), x1 = juce::jmin(w, (j + 1 < hit.size() ? hit[j + 1].at : (float) n()) * sw() - 1.0f);
                q.setColour(win::mix(well, c0, hit[j].step >= len ? 0.26f : 0.48f));
                for (float x = juce::jmax(0.0f, std::round(x0)); x < x1; x += 1.0f) {
                    const int a = juce::jmax(0, (int) ((x - x0) * perPx)), b = juce::jmax(a + 1, (int) ((x + 1.0f - x0) * perPx));
                    if (a >= pic->n) break;
                    float m = 0.0f;
                    for (int k = a; k < juce::jmin(b, pic->n); ++k) m = juce::jmax(m, std::abs(pic->c[(size_t) (5 * k)]), std::abs(pic->c[(size_t) (5 * k + 1)]));
                    if (const float z = m / pic->peak * h * 0.5f; z > 0.6f) q.fillRect(x, h * 0.5f - z, 1.0f, 2.0f * z);
                }
            }
        }
        for (int i = 0; i < n(); ++i) {
            const int st = g.from + i;
            if (! s.on(l, st)) continue;
            const auto v = s.drum(l, st);
            const float x = (float) X(i), cw = (float) (X(i + 1) - X(i) - (i % 4 == 3 ? 2 : 1)), off = std::round(sw() * (float) v.nudge / 16.0f);
            const auto lit = st >= len ? win::mix(well, c0, 0.5f) : c0;
            const int k = v.hits + 1;
            // CHANCE: how high it stands; every other loop, the half it plays in
            static const float H[6] = { 1.0f, 0.75f, 0.5f, 0.25f, 0.5f, 0.5f };
            const float hh = std::round(h * H[v.cond]), yy = v.cond == 5 ? 0.0f : h - hh;
            if (l == Steps::Hat && v.open) { q.setColour(win::mix(well, lit, 0.42f)); q.fillRect(x + off, h * 0.25f, (float) (X(i + 2) - X(i)) - 1.0f, h * 0.5f); }
            if (v.cond != 0) { q.setColour(win::mix(well, lit, 0.62f)); q.drawRect(R(x + off, 0.0f, juce::jmin(cw, w - x - off), h), 1.0f); }
            q.setColour(lit);
            for (int j = 0; j < k; ++j) {
                const float a = x + off + std::round((float) j * sw() / (float) k), b = x + off + std::round((float) (j + 1) * sw() / (float) k);
                q.fillRect(a, yy, k == 1 ? cw : juce::jmax(2.0f, b - a - 1.0f), hh);
            }
            if (v.note != 0) {           // its note: a black mark higher or lower, its number when there is room
                const auto ink = win::over(lit);
                const auto t = (v.note > 0 ? "+" : "") + juce::String((int) v.note);
                q.setColour(ink);
                if (cw >= width(t, 13.0f, Bold) + 3.0f && h >= 26.0f && k == 1 && v.cond == 0) text(q, t, R(x + off, h - 15.0f, cw, 14.0f), 13.0f, Bold, ink, juce::Justification::centred);
                q.fillRect(x + off + 1.0f, juce::jlimit(1.0f, h - 3.0f, std::round(h * (0.5f - (float) v.note / 20.0f)) - 1.0f), juce::jmax(4.0f, cw - 2.0f), 2.0f);
            }
        }
        if (len < n() + g.from) again(q, l, h, [&](int st) { return s.on(l, st) || (l == 0 && pic != nullptr); });
    }
    // where a lane shorter than the pattern starts again: a line, and its word where nothing is written
    void again(juce::Graphics& q, int l, float h, const std::function<bool(int)>& taken) const
    {
        const int len = s.len(l), need = (int) std::ceil(40.0f / sw());
        for (int st = juce::jmax(len, g.from / len * len); st < g.from + n(); st += len) {
            if (st < g.from) continue;
            q.setColour(col(Role::mid));
            q.fillRect((float) X(st - g.from) - 1.0f, 0.0f, 1.0f, h);
            if (st != len || h < 16.0f) continue;
            for (int a = st; a + need <= g.from + n() && a < st + 16; ++a) {
                bool free = true;
                for (int k = a; k < a + need; ++k) free = free && ! taken(k);
                if (free) { text(q, "AGAIN", R((float) X(a - g.from) + 4.0f, 0.0f, 60.0f, juce::jmin(h, 20.0f)), 13.0f, Semi, Role::mid); break; }
            }
        }
    }
    // the break: what is heard at each step (lb_look), a slice until the next one, its wave in colour; over it who decided it, under it what the slice holds
    struct Seg { int a = 0, e = 0, slice = 0, reps = 1, who = 0, pitch = 0; bool rev = false, cut = false; };
    std::vector<Seg> segs() const
    {
        std::vector<Seg> v;
        const auto& L = c.x.look;
        const int N = L.n > 0 ? juce::jmin(32, L.n) : 32;
        for (int i = 0; i < N; ++i) {
            Seg z { i, i + 1 };
            if (L.n > 0) { const auto& t = L.s[i]; z.slice = t.slice, z.reps = juce::jmax(1, (int) t.reps), z.who = t.who, z.pitch = t.pitch, z.rev = t.rev != 0, z.cut = t.cut != 0; }
            else z.slice = i;
            if (z.slice == -2 && ! v.empty()) { v.back().e = i + 1; continue; }
            v.push_back(z);
        }
        return v;
    }
    void brk(juce::Graphics& q, float w, float h) const
    {
        const auto& W = c.x.wave;
        const auto Z = segs();
        const int cols = (int) W.cols.size() / 4, loops = (g.from + n() + 31) / 32;
        const bool names = s.hand == Steps::Break && h >= 40.0f && sw() >= 13.0f;
        bool written = false;
        for (auto& z : Z) written = written || z.who != 0;
        const float topH = written && h > 34.0f ? 14.0f : 1.0f, bot = names ? 15.0f : 3.0f;
        auto x = [&](float st) { return std::round((st - (float) g.from) * sw()); };
        float peak = 0.001f;
        for (int i = 0; i < cols; ++i) peak = juce::jmax(peak, W.cols[(size_t) (4 * i)]);
        for (int r = 0; r < loops; ++r)
            for (auto& z : Z) {
                const float a = x((float) (z.a + 32 * r)), e = x((float) (z.e + 32 * r)), al = r > 0 ? 0.5f : 1.0f;
                if (e <= 0.0f || a >= w) continue;
                const int bits = z.slice >= 0 && z.slice < 64 ? c.x.page[6].role[z.slice] : 0;
                const auto rc = win::mix(col(Role::well), col(sliceRole(bits)), r > 0 ? 0.5f : 1.0f);
                q.setColour(z.who != 0 ? win::mix(col(Role::panel), col(Role::ink), r > 0 ? 0.05f : 0.12f) : win::mix(col(Role::panel), col(Role::ink), z.a % 16 < 8 ? 0.02f : 0.0f));
                q.fillRect(a, 0.0f, e - a - 1.0f, h);
                if (z.slice < 0) { text(q, "REST", R(a + 4.0f, 0.0f, 60.0f, h), 13.0f, Semi, e - a > 34.0f ? Role::dim : Role::N); }
                else if (cols > 0) {
                    const float p0 = z.slice < (int) W.slices.size() ? W.slices[(size_t) z.slice] : (float) z.slice / 16.0f;
                    const float p1 = z.slice + 1 < (int) W.slices.size() ? W.slices[(size_t) z.slice + 1] : 1.0f;
                    const float first = (x((float) (z.a + 32 * r) + 1.0f) - a) / (float) z.reps, wh = h - topH - bot - 1.0f, my = topH + wh * 0.5f;
                    for (int t = 0; t < z.reps; ++t) {
                        const float xa = a + std::round((float) t * first), xe = t + 1 < z.reps ? a + std::round((float) (t + 1) * first) : e - 1.0f;
                        for (float px = juce::jmax(0.0f, xa); px < juce::jmin(xe, w); px += 1.0f) {
                            const float f = (px - xa) / sw() / 32.0f, d = 1.0f / sw() / 32.0f, u = z.rev ? p1 - f - d : p0 + f;
                            if (u < 0.0f || u >= 1.0f) break;
                            const int k0 = juce::jlimit(0, cols - 1, (int) (u * (float) cols)), k1 = juce::jlimit(k0 + 1, cols, (int) ((u + d) * (float) cols));
                            float m = 0.0f, lo = 0.0f, mi = 0.0f, hi = 0.0f;
                            for (int k = k0; k < k1; ++k) { const auto* p = &W.cols[(size_t) (4 * k)]; m = juce::jmax(m, p[0]), lo = juce::jmax(lo, p[1]), mi = juce::jmax(mi, p[2]), hi = juce::jmax(hi, p[3]); }
                            const float y2 = juce::jmax(0.5f, m / peak * wh * 0.5f);
                            q.setColour(ui::rgb(lo, mi, hi).withAlpha(al));
                            q.fillRect(px, my - y2, 1.0f, 2.0f * y2);
                        }
                        if (t > 0) { q.setColour(col(r > 0 ? Role::dim : Role::value)); q.fillRect(xa, topH, 1.0f, wh); }
                    }
                    q.setColour(rc);
                    q.fillRect(a, h - 2.0f, e - a - 1.0f, 2.0f);
                    const char* nm = sliceName(bits);
                    if (names && e - a > 14.0f) text(q, e - a > width(nm, 13.0f, Bold) + 8.0f ? juce::String(nm) : juce::String::charToString((juce::juce_wchar) nm[0]), R(a + 4.0f, h - 16.0f, e - a, 14.0f), 13.0f, Bold, rc);
                }
            }
        // the steps, thin; then what stands out: a written one's frame, its number, backwards, how many times
        q.setColour(col(Role::bg).withAlpha(0.6f));
        for (int i = 1; i < n(); ++i) q.fillRect((float) X(i) - 1.0f, written ? topH : 0.0f, 1.0f, h - (written ? topH : 0.0f) - bot);
        struct Num { float a, all, nw, xw, step; juce::String num, rep; bool rev; int r; };
        std::vector<Num> nums;               // (drawn last, over the lines between the steps: 29 Dec 2026, cut by them on four bars)
        for (int r = 0; r < loops; ++r) {
            float room = -1.0f;
            for (auto& z : Z) {
                const float a = x((float) (z.a + 32 * r)), e = x((float) (z.e + 32 * r));
                if (e <= 0.0f || a >= w) continue;
                q.setColour(col(Role::bg));
                q.fillRect(a - 1.0f, 0.0f, 1.0f, h);
                if (z.who == 0) continue;
                const auto wc = win::mix(col(Role::well), col(whoRole(z.who)), r > 0 ? 0.5f : 1.0f);
                if (z.who == 1 && r == 0) { q.setColour(win::mix(col(Role::panel), wc, 0.75f)); q.drawRect(R(a, 0.0f, e - a - 1.0f, h), 1.0f); }
                q.setColour(wc);
                q.fillRect(a, 0.0f, e - a - 1.0f, z.who == 1 ? 1.0f : 2.0f);
            }
            for (auto& z : Z) {          // (the numbers once all that is there: the next slice's edge went through "16" and "8X2", 29 Dec 2026)
                const float a = x((float) (z.a + 32 * r)), e = x((float) (z.e + 32 * r));
                if (e <= 0.0f || a >= w || z.who == 0 || h <= 34.0f || z.slice < 0 || a < room) continue;
                // (over its neighbours when it is narrow; the next number waits for room)
                const auto num = juce::String(z.slice + 1), rep = z.reps > 1 ? "X" + juce::String(z.reps) : juce::String();
                const float nw = width(num, 13.0f, Bold), xw = rep.isEmpty() ? 0.0f : width(rep, 13.0f, Bold) + 3.0f, all = nw + (z.rev ? 9.0f : 0.0f) + xw + 6.0f;
                nums.push_back({ a, all, nw, xw, e - a, num, rep, z.rev, r });
                room = a + all;
            }
            if (r > 0) { q.setColour(col(Role::mid)); q.fillRect(x((float) (32 * r)) - 1.0f, 0.0f, 1.0f, h); }
        }
        for (auto& [a, all, nw, xw, step, num, rep, rev, r] : nums) {
            const auto ink = col(r > 0 ? Role::dim : Role::value);
            if (all > step - 1.0f) { q.setColour(win::mix(col(Role::panel), col(Role::ink), r > 0 ? 0.05f : 0.12f)); q.fillRect(a + 1.0f, 2.0f, all - 1.0f, 12.0f); }
            text(q, num, R(a + 4.0f, 1.0f, nw + 4.0f, 13.0f), 13.0f, Bold, ink);
            if (rev) { juce::Path p; const float t = a + nw + 6.0f; p.addTriangle(t + 6.0f, 3.5f, t + 6.0f, 11.5f, t, 7.5f); q.setColour(ink); q.fillPath(p); }
            if (rep.isNotEmpty()) text(q, rep, R(a + all - xw, 1.0f, xw, 13.0f), 13.0f, Bold, ink);
        }
        if (n() + g.from > 32 && ! (Z.empty() || Z[0].who != 0) && h > 34.0f && ! written) text(q, "AGAIN", R(x(32.0f) + 4.0f, 0.0f, 60.0f, 14.0f), 13.0f, Semi, Role::mid);
    }
    void rows(juce::Graphics& q, float, float h) const   // BRK SEQ's five rows, each its own length
    {
        const auto& b = c.x.bseq;
        for (int r = 0; r < 5; ++r) {
            const float a = std::round(h * (float) r / 5.0f), e = std::round(h * (float) (r + 1) / 5.0f) - 1.0f;
            const int len = juce::jlimit(1, 64, b.n[r]);
            for (int i = 0; i < n(); ++i) {
                const int st = g.from + i, k = st % len;
                const float x = (float) X(i), cw = (float) (X(i + 1) - X(i) - (i % 4 == 3 ? 2 : 1));
                const bool on = b.st[r][k] != 0;
                auto full = col(bseqRole(r));
                if (b.off) full = win::mix(col(Role::well), full, 0.35f);
                q.setColour(on ? win::mix(col(Role::well), full, st >= len ? 0.5f : 1.0f) : win::mix(col(Role::panel), col(Role::ink), st % 16 < 8 ? 0.065f : 0.03f));
                q.fillRect(x, a, cw, e - a);
            }
            if (e - a >= 12.0f) {        // (its name, over the first step in sight)
                q.setColour(col(Role::panel).withAlpha(0.8f));
                q.fillRect(0.0f, a, width(BSEQ[r], 12.0f, Bold) + 6.0f, e - a);
                text(q, BSEQ[r], R(3.0f, a, 60.0f, e - a), 12.0f, Bold, bseqRole(r));
            }
        }
    }
    // over a lane: what is chosen, the step a thing would go to, the keyboard's step
    void chosen(juce::Graphics& gr, int l, juce::Rectangle<float> b)
    {
        const auto keep = gr.getClipBounds();
        if (! keep.intersects(b.toNearestInt())) return;
        auto frameOf = [&](uint64_t m, bool dashed) {
            for (int i = 0; i < n();) {
                if (! (m >> (g.from + i) & 1)) { ++i; continue; }
                int e = i;
                while (e < n() && (m >> (g.from + e) & 1)) ++e;
                const auto r = R((float) X(i), b.getY(), (float) (X(e) - X(i)) - 1.0f, b.getHeight());
                if (dashed) box(gr, r, Role::N, Role::value, 0.5f, 2.0f, true);
                else { gr.setColour(juce::Colour(0xff0b0b0a)); gr.drawRect(r.reduced(1.0f), 3.0f); gr.setColour(juce::Colours::white); gr.drawRect(r, 2.0f); }
                i = e;
            }
        };
        frameOf(s.sel[l], false);
        if (mode == Held && gl >= 0) {   // (carried: where it would go)
            const auto k = s.box();
            const int d = k.l0 == k.l1 && k.l0 != Steps::Break ? juce::jmin(gl, 3) - k.l0 : 0, by = juce::jlimit(-k.s0, 63 - k.s1, gs - s0);
            if (l - d >= 0 && l - d < Steps::Lanes) { const auto m = s.sel[l - d]; frameOf(by >= 0 ? m << by : m >> -by, true); }
        }
        if (aim.x == l) {
            const int i = aim.y - g.from;
            if (i >= 0 && i < n()) box(gr, R((float) X(i), b.getY(), (float) (X(i + 1) - X(i)) - 1.0f, b.getHeight()), Role::N, Role::value, 0.0f, 2.0f);
        }
        if (s.cursor >= 0 && s.hand == l && keys) if (const int i = s.cursor - g.from; i >= 0 && i < n()) ring(gr, R((float) X(i), b.getY(), (float) (X(i + 1) - X(i)), b.getHeight()));
    }
    bool keys = false;                   // the arrows are in use: their step is shown

    // ---- the mouse ----
    int modeRow(int yy) const { return juce::jlimit(0, 4, (yy - top(Steps::Break)) * 5 / juce::jmax(1, g.h[Steps::Break] - 2)); }
    void mouseDown(const juce::MouseEvent& e) override
    {
        Touch::mouseDown(e);
        if (rightDown || ! down) return;
        if (keys) { keys = false; s.cursor = -1; }
        l0 = laneAt(e.y), s0 = stepAt(e.x), last = -1, gl = -1, mode = None;
        const bool rule = e.y < g.y[0] - g.ry;
        if (rule || e.mods.isShiftDown() || between(e.y)) {
            mode = Frame;
            if (rule) l0 = 0;
            else if (e.mods.isShiftDown() && ! between(e.y)) { l0 = juce::jmin(l0, (int) Steps::Break); s.frame(l0, l0, s0, s0); }
            was = rule ? 1 : 0;
            return;
        }
        if (l0 == Out) return;
        s.cursor = s0;
        if (g.bseqRows && l0 == Steps::Break) {
            const int r = modeRow(e.y), k = s0 % juce::jlimit(1, 64, c.x.bseq.n[r]);
            take(l0);
            was = r, puts = c.x.bseq.st[r][k] == 0, mode = Draw, last = s0;
            s.begin();
            rowPut(k);
            return;
        }
        if (s.sel[l0] >> s0 & 1) { mode = Held; return; }   // (a click there puts it or takes it, a drag carries the frame)
        s.none();
        s.cursor = s0;
        take(l0);
        if (l0 == Steps::Break) { mode = OnBreak; return; }
        mode = Draw, puts = ! s.on(l0, s0), last = s0;
        s.begin();
        s.put(l0, s0, puts);             // (at the press: it is heard at once)
        tell();
    }
    void rowPut(int k)
    {
        auto& b = c.x.bseq;
        if ((b.st[was][k] != 0) == puts) return;
        b.st[was][k] = puts ? 1 : 0;     // (shown at once; the core says it after)
        c.proc.bseqEdit(1, was, k);
        repaint(laneRow(Steps::Break));
    }
    void take(int l)
    {
        s.take(l);
    }
    // (its name clicked: its sound in hand too; a step never does that)
    void sound(int l)
    {
        if (l < Out) take(l);
        c.go.take(l == Out ? Hand { Hand::Out } : l == Steps::Kick ? Hand { Hand::Kick, juce::jmax(0, c.x.m.kslot - 1), 0, {} } : l < 4 ? Hand { Hand::Drum, l, 0, {} } : Hand { Hand::Break, 0, 0, {} });
    }
    bool pulls() const override { return true; }
    void drawTo(int st)
    {
        if (st == last) return;
        const int d = st > last ? 1 : -1;
        while (last != st) {
            last += d;
            if (g.bseqRows && l0 == Steps::Break) rowPut(last % juce::jlimit(1, 64, c.x.bseq.n[was])); else s.put(l0, last, puts);
        }
        tell();
    }
    void pull(const juce::MouseEvent& e) override
    {
        const int st = stepAt(e.x), l = juce::jlimit(0, (int) Steps::Break, laneAt(e.y));
        at = { l, st };
        switch (mode) {
        case Draw: drawTo(st); break;
        case Frame: if (was) s.frame(0, Steps::Break, s0, st); else s.frame(juce::jmin(l0, (int) Steps::Break), l, s0, st); break;
        case Held:
            if (e.getDistanceFromDragStart() < Carry::FROM && gl < 0) break;
            if (gl != l || gs != st) { gl = l, gs = st; repaint(); }
            setMouseCursor(e.mods.isCommandDown() || e.mods.isAltDown() ? juce::MouseCursor::CopyingCursor : juce::MouseCursor::DraggingHandCursor);
            break;
        case OnBreak:                    // up and down its pitch, along it draws
            if (e.getDistanceFromDragStart() < Carry::FROM) break;
            s.begin();
            if (std::abs(e.getDistanceFromDragStartY()) > std::abs(e.getDistanceFromDragStartX())) { mode = Pitch, was = s.brk(s0).pitch; pull(e); }
            else { mode = Draw, last = s0, puts = breakPuts(s0); s.put(l0, s0, puts); drawTo(st); }
            break;
        case Pitch: {
            const int to = juce::jlimit(-12, 12, was - e.getDistanceFromDragStartY() / (e.mods.isShiftDown() ? 24 : 6));
            auto v = s.brk(s0);
            if (v.pitch == to) break;
            if (v.slice < 2) v.slice = (uint8_t) (2 + sliceAt(s0));   // (as the loop: it becomes its own slice, so that it has a pitch)
            v.pitch = (int8_t) to;
            Plan p;
            p.put(s0, v);
            s.write("BREAK STEP PITCH", p);
            tell();
            break;
        }
        case None: break;
        }
    }
    int sliceAt(int st) const { const auto& L = c.x.look; for (int i = st & 31; i >= 0; --i) if (L.s[i].slice >= 0) return L.s[i].slice; return 0; }
    bool breakPuts(int st) const { const auto v = s.brk(st); return s.brkPen.slice >= 2 ? ! (v == s.brkPen) : v.slice == 0 || v.slice >= 2; }
    void letGo(const juce::MouseEvent& e) override
    {
        if (mode == Draw || mode == Pitch) s.end();
        else if (mode == Held) {
            if (gl >= 0) s.carry(gs - s0, gl, e.mods.isCommandDown() || e.mods.isAltDown());
            else if (l0 == Steps::Break) s.put(l0, s0, breakPuts(s0));
            else s.put(l0, s0, ! s.on(l0, s0));
        }
        else if (mode == OnBreak) s.put(l0, s0, breakPuts(s0));
        else if (mode == Frame && was && ! moved) s.frame(s.hand, s.hand, s0 / 16 * 16, s0 / 16 * 16 + 15);   // (a bar's number: that bar of the lane in hand)
        else if (mode == Frame && ! was && ! moved && ! e.mods.isShiftDown()) s.none();
        mode = None, gl = -1;
        setMouseCursor(juce::MouseCursor::NormalCursor);
        repaint();
        tell();
    }
    void mouseMove(const juce::MouseEvent& e) override
    {
        const juce::Point<int> p { e.y < g.y[0] - g.ry ? -1 : laneAt(e.y), stepAt(e.x) };
        const int r = p.x == Steps::Break && g.bseqRows ? modeRow(e.y) : 0;
        if (p != at || r != overRow) { at = p, overRow = r; tell(); }
    }
    int overRow = 0;                     // (of BRK SEQ's)
    void mouseEnter(const juce::MouseEvent& e) override { over = true; mouseMove(e); c.help.over(*this, helpNow()); }
    void mouseExit(const juce::MouseEvent&) override { over = false; at = { -1, -1 }; if (! keys) c.help.gone(*this); }
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& d) override   // (never a value: the bars in sight, when some are out of it)
    {
        const int all = s.longest();
        if (n() >= all) { Touch::mouseWheelMove(e, d); return; }
        wheel += (std::abs(d.deltaX) > std::abs(d.deltaY) ? d.deltaX : -d.deltaY) * (d.isReversed ? -1.0f : 1.0f);
        if (const int by = (int) (wheel * 8.0f); by != 0) { wheel = 0.0f; g.look(g.sight, g.from + 4 * (by > 0 ? 1 : -1)); }
    }
    float wheel = 0.0f;
    void focusGained(FocusChangeType t) override { Touch::focusGained(t); if (keyboard) { keys = true; if (s.cursor < 0) { s.cursor = g.from; } repaint(); } }
    void focusLost(FocusChangeType t) override { Touch::focusLost(t); if (keys) { keys = false; repaint(); } }
    bool keyPressed(const juce::KeyPress& k) override { return g.keyPressed(k); }

    Help helpNow() override
    {
        Help h;
        const int l = keys ? s.hand : at.x, st = keys ? s.cursor : at.y;
        if (l < 0 || l == Out || st < 0) {
            if (l == Out) { h.name = "OUT", h.sentence = "What goes out, as it plays."; return h; }
            h.name = "RULER", h.sentence = "Drag along it: every lane's steps are framed. A bar's number: that bar of the lane in hand.";
            h.key = { "RIGHT CLICK", "HOW MUCH IN SIGHT" };
            return h;
        }
        const auto step = ", STEP " + juce::String(st + 1);
        if (l == Steps::Break && g.bseqRows) {
            const int r = keys ? 0 : overRow, k = st % juce::jlimit(1, 64, c.x.bseq.n[r]);
            h.name = juce::String("BRK SEQ, ") + BSEQ[r] + ", " + juce::String(k + 1);
            h.sentence = "A click puts it or takes it; a ready one goes on as your first empty BP.";
            h.value = c.x.bseq.st[r][k] ? "ON" : "OFF";
            return h;
        }
        h.name = Steps::name(l) + step;
        h.key = { "DRAG", "DRAWS", "SHIFT + DRAG", "FRAMES", "RIGHT CLICK", "ITS SETTINGS" };
        if (l == Steps::Break) {
            const auto& L = c.x.look;
            const int i = st & 31;
            if (L.n > i) {
                const auto& t = L.s[i];
                if (t.slice >= 0) h.value = "SLICE " + juce::String(t.slice + 1) + (t.rev ? ", BACKWARDS" : "") + (t.reps > 1 ? ", X" + juce::String((int) t.reps) : juce::String()) + (t.pitch != 0 ? ", " + juce::String(t.pitch > 0 ? "+" : "") + juce::String((int) t.pitch) + " ST" : juce::String());
                else h.value = t.slice == -1 ? "REST" : "IT RINGS ON";
                h.value += juce::String(", ") + (t.slice == -2 && t.who == 0 ? "AS THE LOOP" : whoName(t.who));
            }
            h.sentence = s.brkPen.slice >= 2 ? "A click writes slice " + juce::String(s.brkPen.slice - 1) + ", or takes it out." : juce::String("A click silences it, or gives it back; a slice let go here is written.");
            h.key = { "UP AND DOWN", "ITS PITCH", "SHIFT + DRAG", "FRAMES", "RIGHT CLICK", "ITS SETTINGS" };
            return h;
        }
        h.value = stepSaid(l, st);
        if (st >= s.len(l)) h.sentence = "The lane starts again: this is its step " + juce::String(s.in(l, st) + 1) + "."; else h.sentence = (s.sel[l] >> st & 1) ? "It is framed: the settings in the line above go to all the framed steps." : "A click puts it or takes it.";
        if (s.sel[l] >> st & 1) h.key = { "PULL", "MOVES THEM", "CTRL + PULL", "COPIES THEM", "ESC", "NONE" };
        return h;
    }
    juce::String stepSaid(int l, int st) const
    {
        const auto v = s.drum(l, st);
        if (! v.on) return "OFF";
        juce::StringArray a { "ON" };
        if (v.hits) a.add(juce::String(v.hits + 1) + " HITS");
        if (v.note) a.add((v.note > 0 ? "+" : "") + juce::String((int) v.note) + " ST");
        if (v.open) a.add("OPEN");
        if (v.cond) a.add(chance(v.cond));
        if (v.nudge) a.add("LATE " + juce::String((int) v.nudge) + "/16");
        return a.joinIntoString(", ");
    }
    void right(const juce::MouseEvent& e) override;

    // ---- things let go on a step of the break, or on its lane ----
    bool takes(const Cargo& k, juce::Point<int> p) override
    {
        const int l = laneAt(p.y);
        return l == Steps::Break && p.y >= top(0) && ((k.kind == Cargo::Slice && ! g.bseqRows) || k.kind == Cargo::Break);
    }
    juce::String would(const Cargo& k, juce::Point<int> p) override
    {
        return k.kind == Cargo::Break ? "Let go: " + k.name + " plays from the loop's end." : "Let go: slice " + juce::String(k.index + 1) + " is written on step " + juce::String((stepAt(p.x) & 31) + 1) + ".";
    }
    void aimed(const Cargo* k, juce::Point<int> p) override
    {
        const juce::Point<int> t = k != nullptr && k->kind == Cargo::Slice ? juce::Point<int>(Steps::Break, stepAt(p.x)) : juce::Point<int>(-1, -1);
        if (t != aim) { aim = t; repaint(laneRow(Steps::Break)); }
    }
    void given(const Cargo& k, juce::Point<int> p) override
    {
        aimed(nullptr, {});
        if (k.kind == Cargo::Break) { c.proc.breakGo(k.index); return; }
        const int st = stepAt(p.x) & 31;
        auto v = s.brk(st);
        v.slice = (uint8_t) juce::jlimit(2, 65, k.index + 2);
        v.flags = k.sub > 0 ? (uint8_t) (k.sub - 1) : s.brkPen.flags;   // (from BREAK STEPS: backwards, how many times; from the wave: as THE NEXT ONES are)
        Plan q;
        q.put(st, v);
        take(Steps::Break);
        s.write("SLICE ON A STEP", q);
    }
    // the playhead goes on between two answers of the core, a step at the most
    void beat()
    {
        const auto& b = c.x.beat;
        if (! b.playing || b.bar64 < 0) { head.away(); hs = -1; return; }
        const int N = s.longest(), st = b.bar64 % N;
        const double t = nowMs(), each = 60000.0 / juce::jmax(30.0, (double) c.x.m.bpm) / 4.0;
        if (st != hs) { hs = st, hat = b.at > 0.0 ? b.at : t; }
        const float f = (float) st + (float) juce::jlimit(0.0, 1.0, (t - hat) / each) - (float) g.from;
        if (f < 0.0f || f > (float) n()) { head.away(); return; }
        head.at(f * sw(), top(0) - 6, top(Out) + g.h[Out] - 2 - top(0) + 6);
    }
    int hs = -1;
    double hat = 0.0;
};

// ---- a lane's head: its name, its sound, its level ----
class Grid::Head : public Touch, public Target
{
public:
    Head(Grid& gg, int lane) : Touch(gg.c), g(gg), l(lane)
    {
        setName("head");
        onClick = [this] { g.area->sound(l); };
        onTwice = [this] { g.raise(g.tall == l ? -1 : l); };
        auto lv = [&](XModel::Ad a, int k, Role r, const juce::StringArray& names, const juce::String& part) {
            auto t = std::make_unique<Level>(c, knob(c, a, k), r);
            t->names = names, t->part = part;
            addAndMakeVisible(*t);
            levels.push_back(std::move(t));
        };
        const auto soft = Role::mid;
        if (l == 0) lv(mix(0), 1, Role::kick, { "" }, "KICK LEVEL");
        else if (l < 4) lv(XModel::ad(2, 11, l), 3, Steps::role(l), { "" }, juce::String(Steps::name(l)) + " LEVEL");
        else if (l == Steps::Break) { lv(mix(0), 0, soft, { "" }, "BREAK LEVEL"); lv(mix(3), 0, Role::kick, { "DUCK" }, ""); lv(mix(3), 1, soft, { "RELEASE", "REL" }, "DUCK"); }
        else { lv(mix(2), 1, soft, { "MAX OUT", "MAX" }, ""); lv(mix(0), 3, soft, { "FX" }, "FX LEVEL"); }
        help.name = Steps::name(l);
        help.sentence = l == Out ? "All that leaves: its effects, the room, the duck." : "A click: it is in hand, the tools and the sheet are its.";
        if (l != Out) help.key = { "DOUBLE CLICK", "HIGHER", "RIGHT CLICK", "ITS LANE" };
        if (l != Out) acts = [this] { return menu(); }; else onTwice = nullptr;
    }
    Grid& g;
    int l;
    std::vector<std::unique_ptr<Level>> levels;
    bool aim = false;
    int first() const { return l == Steps::Break && getHeight() >= 34 ? juce::roundToInt((float) getHeight() * 0.5f) : getHeight(); }
    int faderWidth() const { return g.th >= 28 ? 104 : g.left < 230 ? 62 : 82; }
    void resized() override
    {
        const int w = getWidth(), h = getHeight(), h1 = first(), fh = juce::jmin(g.th >= 28 ? 22 : 16, h1 - 3), fy = (h1 - fh) / 2, right = w - 4, vw = g.left < 230 ? 34 : 38;
        if (l == Out) {
            const int a = 10 + juce::roundToInt(width("OUT", 14.0f, Bold)) + 8, e = right, w1 = juce::roundToInt((float) (e - a - 5) * 0.57f);
            levels[0]->setBounds(a, fy, w1, fh), levels[1]->setBounds(a + w1 + 5, fy, e - a - w1 - 5, fh);
        } else {
            levels[0]->setBounds(right - faderWidth() - (vw - 38) , fy, faderWidth() + (vw - 38), fh);
            if (l == Steps::Break) {
                const bool two = h1 < h;
                levels[1]->setVisible(two), levels[2]->setVisible(two);
                const int a = 10, W = right - a, w1 = juce::roundToInt((float) W * 0.46f), y2 = h1 + (h - h1 - fh) / 2 - 1;
                levels[1]->setBounds(a, y2, w1, fh), levels[2]->setBounds(a + w1 + 5, y2, W - w1 - 5, fh);
            }
        }
        for (auto& k : levels) k->valueWidth = l == Out && k == levels[0] ? 38 : vw;
    }
    void lit()
    {
        const bool on = g.lit(l);
        for (auto& k : levels) if (const auto r = on ? fill() : Role::N; k->onFill != r) { k->onFill = r; k->repaint(); }
        repaint();
    }
    Role fill() const { return l < 4 ? Steps::role(l) : Role::ink; }
    juce::String sound() const { return l < 4 ? juce::String(g.steps.q.snd[l]) : l == Steps::Break ? g.c.x.heardBrk : juce::String(); }
    void paint(juce::Graphics& q) override
    {
        painted(*this);
        const auto r = getLocalBounds().toFloat();
        const bool on = g.lit(l);
        const auto c0 = Steps::role(l);
        q.setColour(on ? col(fill()) : win::mix(col(Role::panel), col(Role::ink), over ? 0.06f : 0.0f));
        q.fillRoundedRectangle(r, 3.0f);
        if (! on) { q.setColour(col(c0)); q.fillRect(0.0f, 0.0f, 3.0f, r.getHeight()); }
        const auto ink = on ? win::over(col(fill())) : col(l >= 4 ? Role::ink : c0);
        const float ns = g.th >= 28 ? 16.0f : 14.0f, h1 = (float) first(), x = 10.0f + width(Steps::name(l), ns, Bold) + 6.0f;
        text(q, Steps::name(l), R(10.0f, 0.0f, 90.0f, h1), ns, Bold, ink);
        if (l == Out) return;
        // (its sound: "4 909" beside KICK; a drum's own number alone)
        const float room = (float) levels[0]->getX() - x - 4.0f;
        auto n = sound();
        if (l < 4) n = n.fromFirstOccurrenceOf(" ", false, false);
        juce::String own(l == 0 ? c.x.m.kpre : l < 4 ? c.x.m.dpre[l - 1] : "");
        if (l == 0) if (const auto mine = c.proc.library->nameOf(LibSound::Kick, c.x.m.kslot - 1); mine.isNotEmpty()) own = mine;   // (the one its player gave it, as in the list and over the sheet)
        if (own.isNotEmpty()) {
            const float left = room - width(n + " ", 13.0f);
            if (const auto s = cut(own, left, 13.0f); s == own || (s.length() >= 5 && left >= 40.0f)) n += " " + s;   // (29 Dec 2026: a name with no room for all of it was not there at all)
        }
        if (width(n, 13.0f) <= room) text(q, n, R(x, 0.0f, room, h1), 13.0f, Semi, on ? ink : col(Role::mid));
        if (aim) box(q, r, Role::N, Role::value, 3.0f, 2.0f, true);
        if (ringed()) ring(q, r);
    }
    MenuAsk menu()
    {
        g.area->take(l);
        MenuAsk a;
        a.title = juce::String(Steps::name(l)) + " LANE";
        auto& s = g.steps;
        a.head = { { .text = "COPY", .act = [&s] { s.none(); s.copy(); } }, { .text = "PASTE", .act = [&s] { s.none(); s.paste(); }, .dim = ! s.canPaste(), .why = "NOTHING IS COPIED YET" }, { .text = "CLEAR", .act = [&s] { s.none(); s.clear(); } } };
        if (l == Steps::Break) a.items.push_back({ .text = "BRK SEQ'S ROWS", .act = [this] { g.bseqRows = ! g.bseqRows; g.steps.none(); g.area->repaint(); }, .on = g.bseqRows });
        else for (int b : { 1, 2, 4 }) a.items.push_back({ .text = b == 1 ? "1 BAR" : juce::String(b) + " BARS", .act = [&s, b] { s.length(b); }, .on = s.q.bars[l] == b });
        a.items.push_back({ .text = g.tall == l ? "AS HIGH AS THE OTHERS" : "HIGHER THAN THE OTHERS", .act = [this] { g.raise(g.tall == l ? -1 : l); }, .rule = true });
        return a;
    }
    bool takes(const Cargo& k, juce::Point<int>) override { return (l == 0 && k.kind == Cargo::Kick && k.from == Cargo::Here) || (l == Steps::Break && k.kind == Cargo::Break); }
    juce::String would(const Cargo& k, juce::Point<int>) override { return "Let go: " + k.name + " plays here."; }
    void aimed(const Cargo* k, juce::Point<int>) override { if (aim != (k != nullptr)) { aim = k != nullptr; repaint(); } }
    void given(const Cargo& k, juce::Point<int>) override { aimed(nullptr, {}); if (l == 0) c.go.take({ Hand::Kick, k.index, 0, {} }); else c.proc.breakGo(k.index); }
};

// ---- what is turned for the steps chosen, or for the next ones ----
struct StepKnob : Value
{
    Steps& s;
    enum What : uint8_t { Hits, Note, Chance, Nudge, Slice, BPitch, Times } w;
    juce::StringArray all;
    juce::String called, says;
    StepKnob(Steps& ss, What ww) : s(ss), w(ww)
    {
        switch (w) {
        case Hits: called = "HITS IN THE STEP", says = "How many hits in the step, evenly."; all = { "1", "2", "3", "4" }; break;
        case Note: called = "NOTE", says = "The kick's note on it, in semitones."; all = numbers(-8, 7, 1, {}, true); break;
        case Chance: called = "CHANCE", says = "How often it plays; 1:2 the first loop of two, 2:2 the second."; for (int i = 0; i < 6; ++i) all.add(chance(i)); break;
        case Nudge: called = "NUDGE", says = "How late it comes, in sixteenths of a step."; all = numbers(0, 7, 1); break;
        case Slice: called = "SLICE", says = "What the break plays there: a slice, the loop's own, or nothing."; all = { "REST", "LOOP" }; for (int i = 1; i <= 32; ++i) all.add(juce::String(i)); break;
        case BPitch: called = "PITCH", says = "The slice's pitch, in semitones."; all = numbers(-12, 12, 1, {}, true); break;
        case Times: called = "TIMES", says = "The slice again inside its step."; all = { "X1", "X2", "X3", "X4" }; break;
        }
    }
    bool brk() const { return w >= Slice; }
    int of(const StepVal& v) const { return w == Hits ? v.hits : w == Note ? v.note + 8 : w == Chance ? v.cond : v.nudge; }
    int of(const BrkVal& v) const { return w == Slice ? v.slice : w == BPitch ? v.pitch + 12 : v.flags >> 1 & 3; }
    void to(StepVal& v, int i) const { if (w == Hits) v.hits = (uint8_t) i; else if (w == Note) v.note = (int8_t) (i - 8); else if (w == Chance) v.cond = (uint8_t) i; else v.nudge = (uint8_t) i; }
    void to(BrkVal& v, int i) const { if (w == Slice) v.slice = (uint8_t) i; else if (w == BPitch) v.pitch = (int8_t) (i - 12); else v.flags = (uint8_t) ((v.flags & 1) | i << 1); }
    bool chosen() const { return brk() ? s.sel[Steps::Break] != 0 : s.drums(); }
    // the first one's; `differ`: not all the same
    int read(bool* differ = nullptr) const
    {
        int a = -1;
        if (differ) *differ = false;
        if (brk()) {
            if (! chosen()) return of(s.brkPen);
            for (int k : s.places(Steps::Break)) { const int v = of(s.brk(k)); if (a < 0) a = v; else if (differ && v != a) *differ = true; }
            return a;
        }
        if (! chosen()) return of(s.pen);
        for (int l = 0; l < 4; ++l) if (s.sel[l]) for (int k : s.places(l)) if (const auto d = s.drum(l, k); d.on) { const int v = of(d); if (a < 0) a = v; else if (differ && v != a) *differ = true; }
        return a < 0 ? of(StepVal {}) : a;   // (only empty ones: what they would begin with)
    }
    void sync() { if (const int n = 2 + juce::jmax(1, s.q.slices); w == Slice && all.size() != n) { all = { "REST", "LOOP" }; for (int i = 1; i < n - 1; ++i) all.add(juce::String(i)); } }
    juce::String name() override { return called; }
    juce::String text() override { sync(); bool d; const int i = read(&d); return d ? "..." : all[i]; }
    float at() override { return (float) read() / (float) (all.size() - 1); }
    const juce::StringArray* list() override { sync(); return &all; }
    int index() override { return read(); }
    juce::String sentence() override { return says + (chosen() ? " Every step framed takes it; an empty one comes on." : " No step is framed: the next ones put are so."); }
    juce::String start() override { return all[brk() ? of(BrkVal {}) : of(StepVal {})]; }
    int state() override { return w == Note && (chosen() ? s.sel[0] == 0 : s.hand != 0) ? 2 : w >= BPitch && ! chosen() && s.brkPen.slice < 2 ? 1 : 0; }
    juce::String why() override { return w == Note ? "ONLY THE KICK HAS NOTES" : w >= BPitch ? "NO SLICE IS IN HAND: IT TURNS WITH ONE" : ""; }
    void begin() override { s.begin(); }
    void end() override { s.end(); }
    void each(const std::function<int(int)>& f)
    {
        sync();
        const int top = all.size() - 1;
        if (! chosen()) { if (brk()) to(s.brkPen, juce::jlimit(0, top, f(of(s.brkPen)))); else to(s.pen, juce::jlimit(0, top, f(of(s.pen)))); if (s.changed) s.changed(); return; }
        if (brk()) s.setBreak(juce::String("BREAK STEP ") + (w == Slice ? juce::String("SLICES") : called), [&](BrkVal& v) { to(v, juce::jlimit(0, top, f(of(v)))); });
        else s.setDrums(juce::String("STEPS' ") + (w == Hits ? juce::String("HITS") : called), [&](StepVal& v, int l) { if (w != Note || l == 0) to(v, juce::jlimit(0, top, f(of(v)))); });
    }
    void set(int i) override { each([i](int) { return i; }); }
    void put(float f) override { set(juce::roundToInt(f * (float) (all.size() - 1))); }
    void step(int n) override { each([n](int v) { return v + n; }); }
    bool toStart() override { set(brk() ? of(BrkVal {}) : of(StepVal {})); return true; }
};
// a value in a well, its name before it: as a Line, without its rule
class Well : public Control
{
public:
    Well(Ctx& cc, ValueRef q) : Control(cc, std::move(q)) { setName("well"); }
    void paint(juce::Graphics& g) override
    {
        painted(*this);
        const auto r = getLocalBounds().toFloat();
        const bool dim = now.state >= 2;
        box(g, r, over && ! dim ? Role::field : Role::well, down ? Role::value : over && ! dim ? Role::heldLine : Role::line);
        const auto in = r.reduced(6.0f, 0.0f);
        const float vw = width(now.text, 15.0f, Bold);
        const auto n = called(in.getWidth() - vw - 3.0f, 13.0f, Semi);
        if (width(n, 13.0f, Semi) + vw + 2.0f <= in.getWidth()) text(g, n, in, 13.0f, Semi, dim ? Role::faint : Role::mid);
        text(g, dim ? juce::String("-") : now.text, in, 15.0f, Bold, dim ? Role::faint : now.state == 1 ? Role::dim : Role::value, juce::Justification::centredRight);
        if (ringed()) ring(g, r);
    }
};

// ---- the tools line ----
struct Grid::Tools
{
    Grid& g;
    Steps& s;
    Ctx& c;
    Board b;
    struct Title : Touch                 // what the line is about: the lane in hand, or the steps framed
    {
        Grid& g;
        Title(Ctx& cc, Grid& gg) : Touch(cc), g(gg)
        {
            setName("tools' title");
            help.sentence = "What this line is about: the lane in hand, or the steps framed.";
            onClick = [this] { g.steps.none(); };
        }
        Help helpNow() override { help.name = g.steps.what(); help.key = g.steps.any() ? juce::StringArray { "CLICK", "NONE FRAMED" } : juce::StringArray(); return help; }
        void paint(juce::Graphics& q) override
        {
            painted(*this);
            const auto r = getLocalBounds().toFloat();
            const auto c0 = col(Steps::role(g.steps.hand));
            const bool some = g.steps.any();
            q.setColour(some ? win::mix(col(Role::panel), c0, 0.3f) : col(Role::panel));
            q.fillRoundedRectangle(r, 3.0f);
            q.setColour(c0);
            q.fillRect(0.0f, 0.0f, 3.0f, r.getHeight());
            text(q, fit({ g.steps.what(), g.steps.what().replace(" TO ", "-") }, r.getWidth() - 14.0f, 14.0f, Bold), r.withTrimmedLeft(10.0f), 14.0f, Bold, some ? win::mix(c0, col(Role::ink), 0.55f) : c0);
        }
    };
    struct Label : juce::Component { juce::String t; Role r = Role::mid; int weight = Semi; Label() { setName("label"); setInterceptsMouseClicks(false, false); } void paint(juce::Graphics& q) override { painted(*this); text(q, t, getLocalBounds().toFloat(), 13.0f, weight, r); } };
    Title* title;
    Label barsL, what;
    Choice *bars, *hits, *times;
    Button *beat, *beats, *copy, *paste, *clear, *open, *rev, *rest, *loop, *keep;
    Stepper *fill, *rot;
    Well *note, *chanceW, *nudge, *slice, *pitch;
    static uint16_t own(int l) { static const uint16_t B[4] = { 0x1111, 0x1010, 0x4444, 0x1010 }; return B[l & 3]; }
    static juce::String ownName(int l) { static const char* const N[4] = { "4X4", "5+13", "OFFBEAT", "5+13" }; return N[l & 3]; }

    explicit Tools(Grid& gg) : g(gg), s(gg.steps), c(gg.c), b(gg.c, gg)
    {
        title = &b.add<Title>(g);
        g.addAndMakeVisible(barsL), g.addAndMakeVisible(what);
        barsL.t = "BARS";
        auto lane = win::own("BARS", { "1", "2", "4" }, [this] { return s.hand == Steps::Break ? 1 : s.q.bars[s.hand] >= 4 ? 2 : s.q.bars[s.hand] - 1; }, [this](int i) { s.length(1 << i); });
        lane->says = "The lane's length. Longer: it goes on as it was, then you change it.";
        lane->st = [this] { return s.hand == Steps::Break ? 2 : 0; };
        lane->whyNot = [this] { return s.hand == Steps::Break ? juce::String("THE BREAK IS TWO BARS") : juce::String(); };
        bars = &b.add<Choice>(lane);
        bars->size = 14.0f;
        beat = &b.add<Button>("4X4", [this] { s.rhythm(own(s.hand), ownName(s.hand)); });
        beat->help.sentence = "That rhythm over the lane, or over what is framed.";
        beats = &b.add<Button>(Icon::down, juce::String(), std::function<void()>([this] { rhythms(); }));
        beats->help = { "RHYTHMS", "The ready ones; a bar to all the others.", {}, {}, {} };
        fill = &b.add<Stepper>("HITS", [this](int n) { s.hits(n); });
        fill->help.sentence = "One hit more or one less in each bar, spread evenly.";
        rot = &b.add<Stepper>("ROTATE", [this](int n) { s.rotate(n); }, Stepper::Arrows);
        rot->help.sentence = "The lane, or what is framed, a step earlier or later.";
        copy = &b.add<Button>("COPY STEPS", [this] { s.copy(); });
        copy->words = { "COPY STEPS", "COPY" };
        copy->help.sentence = "What is framed; nothing framed, the whole lane.";
        paste = &b.add<Button>("PASTE", [this] { s.paste(); });
        paste->help.sentence = "At the frame's first step; nothing framed, over the lane in hand.";
        clear = &b.add<Button>("CLEAR", [this] { s.clear(); });
        clear->help.sentence = "What is framed; nothing framed, the lane in hand.";
        auto K = [this](StepKnob::What w) { return std::make_shared<StepKnob>(s, w); };
        hits = &b.add<Choice>(K(StepKnob::Hits)), hits->size = 14.0f;
        times = &b.add<Choice>(K(StepKnob::Times)), times->size = 13.0f;
        note = &b.add<Well>(K(StepKnob::Note)), chanceW = &b.add<Well>(K(StepKnob::Chance)), nudge = &b.add<Well>(K(StepKnob::Nudge));
        slice = &b.add<Well>(K(StepKnob::Slice)), pitch = &b.add<Well>(K(StepKnob::BPitch));
        open = &b.add<Button>("OPEN", [this] { opened(); });
        open->help.sentence = "The hat open on these steps, or closed.";
        rev = &b.add<Button>("REVERSE", [this] { turnBreak("BREAK STEP REVERSE", [on = ! rev->face.on](BrkVal& v) { v.flags = (uint8_t) ((v.flags & 6) | (on ? 1 : 0)); }); });
        rev->words = { "REVERSE", "REV" };
        rev->help.sentence = "These slices backwards.";
        rest = &b.add<Button>("REST", [this] { turnBreak("BREAK STEP REST", [](BrkVal& v) { v = { 0, 0, 0 }; }); });
        rest->help.sentence = "Nothing of the break on these steps.";
        loop = &b.add<Button>("AS THE LOOP", [this] { turnBreak("BREAK STEPS AS THE LOOP", [](BrkVal& v) { v = {}; }); });
        loop->words = { "AS THE LOOP", "LOOP" };
        loop->help.sentence = "What was written there taken out: the break goes on.";
        keep = &b.add<Button>("KEEP WHAT IS HEARD", [this] { kept(); });
        keep->words = { "KEEP WHAT IS HEARD", "KEEP IT", "KEEP" };
        keep->help = { "KEEP WHAT IS HEARD", "What BRK SEQ, CHAOS, FILL and SPLIT play now is written in the pattern's steps, then they are put out; SPLIT stays.", {}, {}, {} };
        for (auto* q : { copy, paste, clear, open, rev, rest, loop, keep }) q->size = 13.0f;
        b.told = [this](const XModel::Moved& m) { g.told(m); };
    }
    void turnBreak(const juce::String& n, const std::function<void(BrkVal&)>& f)
    {
        if (s.sel[Steps::Break] != 0) s.setBreak(n, f); else { f(s.brkPen); if (s.changed) s.changed(); }
    }
    void opened()
    {
        const bool to = ! open->face.on;
        if (s.sel[Steps::Hat] != 0) s.setDrums(to ? "HAT OPEN" : "HAT CLOSED", [&](StepVal& v, int l) { if (l == Steps::Hat) v.open = to; });
        else { s.pen.open = to; if (s.changed) s.changed(); }
    }
    void kept()
    {
        int left = -1;
        bool chaos = false;
        for (auto& k : c.x.look.s) chaos = chaos || k.who == 4;
        ++c.proc.handsOn;
        const std::unique_ptr<int, std::function<void(int*)>> let(&left, [this](int*) { --c.proc.handsOn; });
        c.proc.hand("WHAT IS HEARD KEPT", [&](Core& k) {
            left = k.lookKeep != nullptr ? k.lookKeep() : -1;
            return left >= 0;
        });
        if (left < 0) { c.go.say("NOTHING TO KEEP: THE PATTERN PLAYS IT ALREADY"); return; }
        if (! c.x.bseq.off && c.x.bseq.name[0] && c.x.bseq.cur != 0) c.proc.bseqEdit(5, 0, 0);
        if (chaos) for (int k = 0; k < 3; ++k) c.x.turn(XModel::ad(3, 13, 1), k, -200);   // (CHAOS: its three amounts to none)
        c.proc.editName("WHAT IS HEARD KEPT");
        c.go.say(left == 0 ? "KEPT: IT IS WRITTEN IN THE PATTERN'S STEPS" : "KEPT, BUT " + juce::String(left) + (left == 1 ? " STEP DOES" : " STEPS DO") + " MORE THAN A PATTERN CAN HOLD", left == 0 ? Tone::Good : Tone::Said);
    }
    void rhythms()
    {
        MenuAsk a;
        a.title = s.what();
        for (int i = 0; i < 3; ++i) a.items.push_back({ .text = ownName(i), .right = i == 0 ? "EVERY BEAT" : i == 1 ? "THE 2ND AND 4TH BEATS" : "BETWEEN THE BEATS", .act = [this, i] { s.rhythm(own(i), ownName(i)); } });
        a.items.push_back({ .text = "EVERY STEP", .act = [this] { s.rhythm(0xFFFF, "EVERY STEP"); } });
        if (! fill->isVisible()) {       // (no room for them on the line)
            a.items.push_back({ .text = "ONE HIT MORE", .act = [this] { s.hits(1); }, .rule = true });
            a.items.push_back({ .text = "ONE HIT LESS", .act = [this] { s.hits(-1); } });
            a.items.push_back({ .text = "A STEP LATER", .act = [this] { s.rotate(1); } });
            a.items.push_back({ .text = "A STEP EARLIER", .act = [this] { s.rotate(-1); } });
        }
        const int n = s.len(s.hand) / 16;
        for (int i = 0; n > 1 && i < n; ++i) a.items.push_back({ .text = "BAR " + juce::String(i + 1) + " TO ALL", .act = [this, i] { s.barToAll(i); }, .rule = i == 0 });
        for (int i = 0; n > 1 && i < n; ++i) a.items.push_back({ .text = "CLEAR BAR " + juce::String(i + 1), .act = [this, i] { s.clearBar(i); }, .rule = i == 0 });
        Menu::open(*beats, std::move(a), &c.help);
    }
    void show()                          // which are there, what they say
    {
        const bool brk = s.hand == Steps::Break, some = s.any(), hat = s.drums() ? s.sel[2] != 0 && s.sel[0] == 0 : s.hand == Steps::Hat;
        beat->set(ownName(s.hand));
        paste->nothing(s.canPaste() ? "" : "NOTHING IS COPIED YET");
        open->on(s.sel[2] != 0 ? [this] { for (int k : s.places(2)) if (const auto v = s.drum(2, k); v.on) return v.open; return false; }() : s.pen.open);
        rev->on(s.sel[4] != 0 ? (s.brk(s.places(4)[0]).flags & 1) != 0 : (s.brkPen.flags & 1) != 0);
        rest->nothing(some ? "" : "FRAME THE STEPS FIRST"), loop->nothing(some || s.brkPen.slice != 1 ? "" : "FRAME THE STEPS FIRST");
        for (auto* q : { static_cast<juce::Component*>(hits), static_cast<juce::Component*>(chanceW), static_cast<juce::Component*>(nudge), static_cast<juce::Component*>(beat), static_cast<juce::Component*>(beats) }) q->setVisible(! brk);
        note->setVisible(! brk && ! hat), open->setVisible(! brk && hat);
        for (auto* q : { static_cast<juce::Component*>(slice), static_cast<juce::Component*>(pitch), static_cast<juce::Component*>(times), static_cast<juce::Component*>(rev), static_cast<juce::Component*>(rest), static_cast<juce::Component*>(loop), static_cast<juce::Component*>(keep) }) q->setVisible(brk);
        for (auto* q : { static_cast<Control*>(bars), static_cast<Control*>(hits), static_cast<Control*>(times), static_cast<Control*>(note), static_cast<Control*>(chanceW), static_cast<Control*>(nudge), static_cast<Control*>(slice), static_cast<Control*>(pitch) }) q->refresh();
        lay();
        title->repaint();
        title->tell();
    }
    int state = -1;
    void lay()                           // from the left the lane's tools, from the right the steps' values (the drawings' widths)
    {
        const int W = g.getWidth(), y = g.ty, h = g.th - 4, x0 = g.left + 8, bw = W - x0;
        const bool small = bw < 860, big = bw >= 1100, brk = s.hand == Steps::Break, some = s.any();
        const int gap = big ? 14 : 5;
        title->setBounds(0, y, g.left, h);
        int x = x0;
        auto put = [&](juce::Component& q, int w, int after = 2) { q.setBounds(x, y, w, h); x += w + after; };
        const int lw = juce::roundToInt(std::ceil(width("BARS", 13.0f))) + 4;
        barsL.setBounds(x, y, lw, h), x += lw;
        put(*bars, 73, gap);
        const bool roomy = ! small;
        fill->setVisible(roomy && ! brk), rot->setVisible(roomy);
        if (! brk) { put(*beat, juce::jmax(38, juce::roundToInt(width(beat->words[0], 14.0f, Bold)) + 12)); put(*beats, 18, gap); }
        if (fill->isVisible()) put(*fill, fill->wantedWidth(), gap);
        if (rot->isVisible()) put(*rot, rot->wantedWidth(), gap);
        put(*copy, small && brk ? 44 : 74), put(*paste, 42), put(*clear, 42, gap);
        if (brk) put(*keep, big ? 140 : roomy ? 62 : 44, gap);
        // the right
        int r = W;
        auto back = [&](juce::Component& q, int w, int before = 2) { r -= w; q.setBounds(r, y, w, h); r -= before; };
        const int hw = 4 * 23 - 2;
        if (brk) { back(*loop, big ? 86 : 44), back(*rest, 42), back(*rev, big ? 66 : 36, gap), back(*times, 4 * 25), back(*pitch, 70), back(*slice, 80, 4); }
        else { back(*nudge, 62), back(*chanceW, 90); if (open->isVisible()) back(*open, 52, gap); else back(*note, 58, gap); back(*hits, hw, 4); }
        const juce::StringArray L = brk ? some ? juce::StringArray { "THESE STEPS" , "THESE" } : juce::StringArray { "THE NEXT ONES", "NEXT ONES", "NEXT" }
                                        : some ? juce::StringArray { "HITS IN THE STEP", "IN THE STEP", "HITS" } : juce::StringArray { "NEXT STEPS: HITS", "NEXT: HITS", "NEXT" };
        const auto t = fit(L, (float) (r - x), 13.0f, some ? Semi : Bold);
        const int tw = juce::roundToInt(std::ceil(width(t, 13.0f, some ? Semi : Bold))) + 1;
        what.setBounds(r - tw, y, tw, h);
        what.setVisible(r - tw >= x - 4);
        if (what.t != t || what.weight != (some ? Semi : Bold)) { what.t = t, what.weight = some ? Semi : Bold; what.r = some ? Role::mid : Role::ink; what.repaint(); }
    }
};

void Grid::Area::right(const juce::MouseEvent& e)
{
    MenuAsk a;
    if (e.y < g.y[0] - g.ry) {
        a.title = "IN SIGHT";
        a.items.push_back({ .text = "AS LONG AS THE PATTERN", .act = [this] { g.look(0, 0); }, .on = g.sight == 0 });
        for (int k : { 16, 32, 64 }) a.items.push_back({ .text = juce::String(k) + " STEPS", .act = [this, k, st = stepAt(e.x)] { g.look(k, st / 16 * 16); }, .on = g.sight == k });
        Menu::open(*this, { e.x, e.y, 1, 1 }, std::move(a), &c.help);
        return;
    }
    const int l = laneAt(e.y), st = stepAt(e.x);
    if (l == Out) return;
    take(l);
    if (l == Steps::Break && g.bseqRows) return;
    if (! (s.sel[l] >> st & 1)) s.frame(l, l, st, st);   // (its settings are at once on the line over it)
    a.title = s.what();
    a.head = { { .text = "COPY", .act = [this] { s.copy(); } }, { .text = "PASTE", .act = [this] { s.paste(); }, .dim = ! s.canPaste(), .why = "NOTHING IS COPIED YET" }, { .text = "CLEAR", .act = [this] { s.clear(); } } };
    auto branch = [&](StepKnob::What w) {
        auto k = std::make_shared<StepKnob>(s, w);
        std::vector<Item> v;
        const int now = k->index();
        for (int i = 0; i < k->list()->size(); ++i) v.push_back({ .text = k->all[i], .act = [k, i] { k->set(i); }, .on = i == now });
        a.items.push_back({ .text = w == StepKnob::Hits ? "HITS" : k->called, .right = k->text(), .sub = std::move(v) });
    };
    if (l == Steps::Break) {
        for (auto w : { StepKnob::Slice, StepKnob::BPitch, StepKnob::Times }) branch(w);
        auto act = [&](const char* n, std::function<void(BrkVal&)> f, bool r = false) { a.items.push_back({ .text = n, .act = [this, n = juce::String(n), f] { s.setBreak("BREAK STEP " + n, f); }, .rule = r }); };
        act("REVERSE", [](BrkVal& v) { v.flags ^= 1; }, true);
        act("REST", [](BrkVal& v) { v = { 0, 0, 0 }; });
        act("AS THE LOOP", [](BrkVal& v) { v = {}; });
    } else {
        branch(StepKnob::Hits);
        if (l == Steps::Kick) branch(StepKnob::Note);
        if (l == Steps::Hat) { const bool o = s.drum(l, st).open; a.items.push_back({ .text = o ? "CLOSED" : "OPEN", .act = [this, o] { s.setDrums(o ? "HAT CLOSED" : "HAT OPEN", [o](StepVal& v, int k) { if (k == Steps::Hat) v.open = ! o; }); } }); }
        branch(StepKnob::Chance), branch(StepKnob::Nudge);
    }
    Menu::open(*this, { e.x, e.y, 1, 1 }, std::move(a), &c.help);
}

// ---- the whole ----
// the ruler's left end: the drums as one, their KIT (the snare, the hat and the clap of the same number in the FM-1's memories: it has no kits of its own) and their level
class Grid::Drums : public juce::Component
{
public:
    explicit Drums(Grid& gg) : g(gg)
    {
        setInterceptsMouseClicks(false, true);
        k = win::own("KIT", {}, [this] { return at(); }, [this](int i) { go(i); }, 0);
        for (int i = 1; i <= 10; ++i) k->values.add(juce::String(i));
        k->values.add("OWN");
        k->says = "The snare, the hat and the clap of one number, taken together; each can still have its own.";
        kit = std::make_unique<Pick>(g.c, k, Pick::Plain);
        kit->size = 13.0f;
        kit->open = [this](Pick& f) { Menu::open(f, ask(), &g.c.help); };
        level = std::make_unique<Level>(g.c, knob(g.c, mix(0), 2), Role::mid);
        level->names = { "DRUMS" }, level->part = "DRUMS LEVEL", level->valueWidth = 38;
        addAndMakeVisible(*kit), addAndMakeVisible(*level);
        told();
    }
    Grid& g;
    std::shared_ptr<Own> k;
    std::unique_ptr<Pick> kit;
    std::unique_ptr<Level> level;
    int of(int l) const { return juce::String(g.steps.q.snd[l]).getTrailingIntValue(); }
    // "1 909" when the three have one name, else "1 MIXED" (29 Dec 2026: the number alone read as a name cut)
    void told()
    {
        const int i = at();
        auto n = [&](int l) { return juce::String(g.c.x.m.dpre[l]).upToLastOccurrenceOf(" ", false, false); };
        if (i < 10) k->values.set(i, juce::String(i + 1) + (n(0) == n(1) && n(0) == n(2) && n(0).isNotEmpty() ? " " + n(0) : juce::String(" MIXED")));
        kit->refresh();
    }
    int at() const { return of(1) >= 1 && of(1) <= 10 && of(1) == of(2) && of(1) == of(3) ? of(1) - 1 : 10; }
    void go(int i)
    {
        if (i > 9) return;
        kitTo(g.c, i);
    }
    MenuAsk ask()
    {
        MenuAsk a;
        a.title = "KIT: SNARE, HAT, CLAP";
        juce::StringArray n[3];
        g.c.proc.silent(false, [&](Core& q) {
            std::vector<uint8_t> b(q.drumSize != nullptr ? q.drumSize() : 0);
            char t[32];
            for (int v = 0; v < 3 && ! b.empty(); ++v) for (int i = 0; i < 10; ++i) { t[0] = 0; n[v].add(q.drumRead(v, i, b.data()) && q.drumName(b.data(), t, sizeof t) ? juce::String(t) : juce::String("-")); }
        });
        for (int i = 0; i < 10; ++i) a.items.push_back({ .text = juce::String(i + 1), .right = n[0][i] + ", " + n[1][i] + ", " + n[2][i], .act = [this, i] { go(i); }, .on = at() == i });
        return a;
    }
    void resized() override
    {
        const int w = getWidth(), lw = juce::jlimit(90, 130, w * 46 / 100);
        kit->setBounds(4, 0, w - lw - 10, getHeight());
        level->setBounds(w - lw - 4, 1, lw, getHeight() - 2);
    }
};
Grid::Grid(Ctx& cc) : steps(cc), c(cc)
{
    setName("grid");
    c.proc.library->addChangeListener(this);
    area = std::make_unique<Area>(*this);
    addAndMakeVisible(*area);
    for (int l = 0; l < Rows; ++l) { heads.push_back(std::make_unique<Head>(*this, l)); addAndMakeVisible(*heads.back()); }
    drums = std::make_unique<Drums>(*this);
    addAndMakeVisible(*drums);
    tools = std::make_unique<Tools>(*this);
    tall = juce::jlimit(-1, (int) Steps::Break, ui::settings().getUserSettings()->getIntValue("oneTallLane", -1));
    board = std::make_unique<Board>(c, *this, P::PcSeq | P::PcBeat | P::PcModel | P::PcLook | P::PcWave | P::PcBseq | P::PcView << 6 | P::PcLevels);
    for (auto& k : heads) for (auto& v : k->levels) board->watch(*v->v->address());
    board->watch(mix(0));
    board->told = [this](const XModel::Moved& m) { told(m); };
    steps.changed = [this] { again(); };
}
Grid::~Grid() { c.proc.library->removeChangeListener(this); steps.changed = nullptr; }
void Grid::changeListenerCallback(juce::ChangeBroadcaster*) { heads[0]->repaint(); }
juce::Component& Grid::lanes() { return *area; }
juce::Component* Grid::tool(const juce::String& n) const
{
    if (n == "KIT") return drums->kit.get();
    if (n == "+ 4X4 KICK") return area->offer.isVisible() ? &area->offer : nullptr;
    for (auto& k : tools->b.parts()) if (k->isVisible()) {
        if (auto* q = dynamic_cast<Button*>(k.get()); q != nullptr && (q->words[0] == n || q->help.name == n)) return q;
        if (auto* q = dynamic_cast<Stepper*>(k.get()); q != nullptr && q->name == n) return q;
        if (auto* q = dynamic_cast<Control*>(k.get()); q != nullptr && q->v->name() == n) return q;
    }
    return nullptr;
}
int Grid::seen() const { return sight > 0 ? juce::jmin(sight, 64) : steps.longest(); }
void Grid::look(int k, int first)
{
    sight = k;
    const int all = juce::jmax(steps.longest(), seen());
    from = juce::jlimit(0, juce::jmax(0, all - seen()), first / 4 * 4);
    area->repaint();
    area->beat();
}
void Grid::raise(int l)
{
    tall = l;
    ui::settings().getUserSettings()->setValue("oneTallLane", l);
    resized();
    repaint();
}
bool Grid::lit(int l) const { return shown < -1 ? steps.hand == l : shown == l; }
void Grid::inHand(const Hand& h)
{
    const int l = h.kind == Hand::Kick ? (int) Steps::Kick : h.kind == Hand::Drum ? h.n : h.kind == Hand::Break || h.kind == Hand::BrkSeq ? (int) Steps::Break : h.kind == Hand::Out ? (int) Out : -1;
    if (l >= 0 && l < Out) steps.take(l);
    if (l != shown) { shown = l; for (auto& k : heads) k->lit(); area->offerNow(); area->repaint(area->laneRow(0)); }
}
void Grid::outStrip(juce::Component* s) { strip = s; if (s != nullptr) { addAndMakeVisible(*s); s->toFront(false); } resized(); area->repaint(); }
juce::Rectangle<int> Grid::row(int l) const { return { left + 8, y[l], getWidth() - left - 8, h[l] - 2 }; }
juce::Rectangle<int> Grid::cell(int l, int s) const { const int i = s - from; return { left + 8 + area->X(i), y[l], area->X(i + 1) - area->X(i), h[l] - 2 }; }
juce::Rectangle<int> Grid::ruler() const { return { left + 8, ry, getWidth() - left - 8, y[0] - ry }; }
void Grid::resized()
{
    // the drawings' own rows, at the three sizes they are drawn at; what is over goes to the kick's and the break's
    static const int N[3][Rows] = { { 28, 19, 19, 19, 44, 18 }, { 32, 20, 20, 20, 50, 18 }, { 48, 30, 30, 30, 74, 28 } };
    const int H = getHeight();
    th = H >= 270 ? 28 : 24;
    ty = 0, ry = th;
    int room = H - th - 18, k = room >= 240 ? 2 : room >= 160 ? 1 : 0, sum = 0;
    for (int l = 0; l < Rows; ++l) sum += h[l] = N[k][l];
    if (tall >= 0) {                     // one lane higher: what it takes comes from the others
        int took = 0;
        for (int l = 0; l < Rows; ++l) if (l != tall) { const int least = l == Steps::Break ? 24 : 15, t = juce::jmax(0, (h[l] - least) * 2 / 3); h[l] -= t, took += t; }
        h[tall] += took;
    }
    const int over = room - sum;
    h[Steps::Break] += over / 2, h[tall >= 0 ? tall : 0] += over - over / 2;
    int at = ry + 18;
    for (int l = 0; l < Rows; ++l) { y[l] = at, at += h[l]; }
    area->setBounds(left + 8, ry, getWidth() - left - 8, at - ry);
    for (int l = 0; l < Rows; ++l) heads[(size_t) l]->setBounds(0, y[l], left, h[l] - 2);
    drums->setBounds(0, ry, left, 17);
    if (strip != nullptr) strip->setBounds(row(Out));
    tools->lay();
    area->beat();
    area->offerNow();
}
void Grid::paint(juce::Graphics&) { painted(*this); }
void Grid::lookAndFeelChanged() { repaint(); }
void Grid::told(const XModel::Moved& m)
{
    auto& x = c.x;
    if (m.all) board->view.pictures({ { P::PicAsk::InHand, 0, 1400, 560, nullptr } });
    if (m.pics || m.all) if (auto p = x.pic({ P::PicAsk::InHand, 0, 1400, 560, nullptr }); p != area->pic) { area->pic = p; area->repaint(area->laneRow(0)); }
    const int pat = steps.q.pat, seenWas = seen();
    if (steps.told(m) && (pat != steps.q.pat || seen() != seenWas)) { from = juce::jlimit(0, juce::jmax(0, steps.longest() - seen()), from); area->repaint(); }
    if (m.has(P::PcModel)) for (int l = 0; l <= Steps::Break; ++l) heads[(size_t) l]->repaint();
    if (m.has(P::PcLook | P::PcWave | P::PcBseq | P::PcView << 6)) area->repaint(area->laneRow(Steps::Break));
    if (m.has(P::PcBeat)) area->beat();
    if (m.has(P::PcLevels)) { heads[0]->levels[0]->heard(x.level[2]), heads[(size_t) Steps::Break]->levels[0]->heard(x.level[4]); }
    for (auto& k : heads) for (auto& v : k->levels) if (v->v->concerns(m)) v->refresh();
    if (drums->level->v->concerns(m)) drums->level->refresh();
    if (m.has(P::PcSeq | P::PcModel)) drums->told(), area->offerNow();
}
void Grid::again()
{
    tools->show();
    for (auto& k : heads) k->lit();
    area->repaint();
    area->offerNow();
    area->tell();
}

// ---- the keyboard: where the lanes have it ----
bool Grid::keyPressed(const juce::KeyPress& k)
{
    auto& s = steps;
    const int all = juce::jmax(s.longest(), from + seen());
    const auto mods = k.getModifiers();
    auto show = [&] {
        area->keys = true;
        if (s.cursor < from || s.cursor >= from + seen()) look(sight, s.cursor / 16 * 16);
        again();
        c.help.over(*area, area->helpNow());
        return true;
    };
    auto go = [&](int dx, int dy) {
        const int was = juce::jmax(0, s.cursor);
        if (! area->keys && s.cursor < 0) { s.cursor = from; return show(); }
        s.cursor = ((was + dx) % all + all) % all;
        if (dy != 0) { const int l = juce::jlimit(0, (int) Steps::Break, s.hand + dy); const int cur = s.cursor; if (! mods.isShiftDown()) { s.none(); s.cursor = cur; } area->take(l); }
        if (mods.isShiftDown() && dx != 0) {   // (the frame grows, or gives back)
            const auto b = s.box();
            const int cur = s.cursor;
            if (! s.any()) s.frame(s.hand, s.hand, was, cur); else s.frame(b.l0, b.l1, was == b.s1 ? b.s0 : was == b.s0 ? b.s1 : juce::jmin(b.s0, cur), cur);
            s.cursor = cur;
        }
        return show();
    };
    if (k.isKeyCode(juce::KeyPress::leftKey)) return go(-1, 0);
    if (k.isKeyCode(juce::KeyPress::rightKey)) return go(1, 0);
    if (k.isKeyCode(juce::KeyPress::upKey)) return go(0, -1);
    if (k.isKeyCode(juce::KeyPress::downKey)) return go(0, 1);
    if (k.isKeyCode(juce::KeyPress::escapeKey)) {
        if (area->mode == Area::Held && area->gl >= 0) { area->gl = -1; area->mode = Area::None; area->repaint(); return true; }
        if (! s.any() && ! area->keys) return false;
        area->keys = false;
        s.none();
        again();
        return true;
    }
    const int code = k.getKeyCode();
    if (mods.isCommandDown()) {
        if (code == 'A') { s.frame(s.hand, s.hand, 0, s.len(s.hand) - 1); return true; }
        if (code == 'C') { s.copy(); return true; }
        if (code == 'V') { s.paste(s.cursor); return true; }
        if (code == 'X') { s.copy(); s.clear(); return true; }
        if (code == 'Z') { c.proc.history(mods.isShiftDown() ? P::HistRedo : P::HistUndo); return true; }
        return false;
    }
    if (s.cursor < 0 && ! s.any()) return false;
    if (k == juce::KeyPress::returnKey && s.cursor >= 0) { if (s.hand == Steps::Break) s.put(s.hand, s.cursor, area->breakPuts(s.cursor)); else s.put(s.hand, s.cursor, ! s.on(s.hand, s.cursor)); return show(); }
    if (k.isKeyCode(juce::KeyPress::deleteKey) || k.isKeyCode(juce::KeyPress::backspaceKey)) {
        if (s.any()) s.clear(); else { s.frame(s.hand, s.hand, s.cursor, s.cursor); s.clear(); const int cur = s.cursor; s.none(); s.cursor = cur; }
        return true;
    }
    // (1 to 4 are the window's black keys when no step is chosen)
    if (code >= '1' && code <= '4' && (s.any() || area->keys)) {
        const bool one = ! s.any();
        const int cur = s.cursor;
        if (one) s.frame(s.hand, s.hand, cur, cur);
        StepKnob(s, s.hand == Steps::Break ? StepKnob::Times : StepKnob::Hits).set(code - '1');
        if (one) { s.none(); s.cursor = cur; again(); }
        return true;
    }
    return false;
}
} // namespace win
