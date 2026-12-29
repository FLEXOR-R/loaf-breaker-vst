// Steps.h says what this is
#include "Steps.h"

namespace win
{
static double nowMs() { return juce::Time::getMillisecondCounterHiRes(); }
juce::String chance(int k) { static const char* const N[6] = { "100%", "75%", "50%", "25%", "1:2", "2:2" }; return N[juce::jlimit(0, 5, k)]; }

// ---- a plan ----
void Plan::put(int l, int s, const StepVal& w)
{
    s &= 63;
    at[l] |= 1ull << s;
    v[l][s] = w;
    if (l == Steps::Kick) return;
    // (the snare, the hat and the clap: bars 3 and 4 have the settings of 1 and 2)
    auto& o = v[l][s ^ 32];
    if (at[l] >> (s ^ 32) & 1) { const bool on = o.on; o = w; o.on = on; }
}
void Plan::onto(lb_seq_t& q) const
{
    for (int l = 0; l < 4; ++l) {
        if (bars[l] > 0) q.bars[l] = bars[l];
        for (int s = 0; s < 64; ++s) {
            if (! (at[l] >> s & 1)) continue;
            const auto& w = v[l][s];
            auto& m = q.mask[l][s >> 4];
            const auto b = (uint16_t) (1u << (s & 15));
            m = (uint16_t) (w.on ? m | b : m & ~b);
            q.sb[l][l == Steps::Kick ? s : s & 31] = w.sb();
            if (l == Steps::Kick) q.note[s] = w.note;
            if (l == Steps::Hat) q.hopen[s & 31] = w.open ? 1 : 0;
        }
    }
    for (int s = 0; s < 32; ++s)
        if (brkAt >> s & 1u) { q.brk[s][0] = brk[s].slice; q.brk[s][1] = (uint8_t) brk[s].pitch; q.brk[s][2] = brk[s].flags; }
}
bool writePlan(Core& k, const Plan& p)
{
    lb_seq_t q;
    k.seq(&q);
    for (int l = 0; l < 4; ++l)
        for (int n = 0; p.bars[l] > 0 && q.bars[l] != p.bars[l] && n < 3; ++n) { k.step(3, l, 0, 3, p.bars[l] > q.bars[l] ? 1 : -1); k.seq(&q); }
    for (int l = 0; l < 4; ++l)
        for (int s = 0; s < 64; ++s) {
            if (! (p.at[l] >> s & 1)) continue;
            const auto& w = p.v[l][s];
            const int i = l == Steps::Kick ? s : s & 31;
            bool on = Steps::on(q, l, s);
            // (a setting turned puts its step on: put out after, if it must be)
            auto turn = [&](int c, int from, int to) { for (; from != to; from += to > from ? 1 : -1) { k.step(2, l, s, c, to > from ? 1 : -1); on = true; } };
            StepVal h;
            h.sb(q.sb[l][i]);
            turn(1, h.hits, w.hits), turn(2, h.cond, w.cond), turn(3, h.nudge, w.nudge);
            q.sb[l][i] = w.sb();
            if (l == Steps::Kick) { turn(0, q.note[s], w.note); q.note[s] = w.note; }
            if (l == Steps::Hat && (q.hopen[i] != 0) != w.open) { k.step(2, l, s, 0, w.open ? 1 : -1); on = true; q.hopen[i] = w.open ? 1 : 0; }
            if (on != w.on) k.step(1, l, s, 0, 0);
            auto& m = q.mask[l][s >> 4];
            const auto b = (uint16_t) (1u << (s & 15));
            m = (uint16_t) (w.on ? m | b : m & ~b);
        }
    for (int s = 0; s < 32; ++s) {
        if (! (p.brkAt >> s & 1u)) continue;
        const auto& w = p.brk[s];
        const int slice = q.brk[s][0], pitch = (int8_t) q.brk[s][1], f = q.brk[s][2];
        if (slice != w.slice) k.step(4, 0, s, 0, w.slice - slice);
        if (pitch != w.pitch) k.step(4, 0, s, 1, w.pitch - pitch);
        for (int n = f >> 1 & 3, to = w.flags >> 1 & 3; n != to; n += to > n ? 1 : -1) k.step(4, 0, s, 2, to > n ? 1 : -1);
        if ((f & 1) != (w.flags & 1)) k.step(4, 0, s, 3, w.flags & 1 ? 1 : -1);
    }
    // (as it was asked for? The break's slices end where that break's do)
    lb_seq_t got, want;
    k.seq(&got);
    want = got;
    p.onto(want);
    return std::memcmp(got.mask, want.mask, sizeof got.mask) == 0 && std::memcmp(got.sb, want.sb, sizeof got.sb) == 0 && std::memcmp(got.note, want.note, sizeof got.note) == 0
        && std::memcmp(got.brk, want.brk, sizeof got.brk) == 0 && std::memcmp(got.hopen, want.hopen, sizeof got.hopen) == 0 && std::memcmp(got.bars, want.bars, sizeof got.bars) == 0;
}

// ---- the hand ----
Steps::Steps(Ctx& cc) : c(cc) { q = c.x.seq; for (int i = 0; i < 4; ++i) q.bars[i] = juce::jmax(1, q.bars[i]); }
const char* Steps::name(int l) { static const char* const N[Lanes + 1] = { "KICK", "SNARE", "HAT", "CLAP", "BREAK", "OUT" }; return N[juce::jlimit(0, (int) Lanes, l)]; }
Role Steps::role(int l) { static const Role R[Lanes + 1] = { Role::kick, Role::snare, Role::hat, Role::clap, Role::brk, Role::mid }; return R[juce::jlimit(0, (int) Lanes, l)]; }
static bool sameSteps(const lb_seq_t& a, const lb_seq_t& b)
{
    return std::memcmp(a.mask, b.mask, sizeof a.mask) == 0 && std::memcmp(a.sb, b.sb, sizeof a.sb) == 0 && std::memcmp(a.note, b.note, sizeof a.note) == 0
        && std::memcmp(a.brk, b.brk, sizeof a.brk) == 0 && std::memcmp(a.hopen, b.hopen, sizeof a.hopen) == 0 && std::memcmp(a.bars, b.bars, sizeof a.bars) == 0;
}
bool Steps::told(const XModel::Moved& m)
{
    if (! m.has(LoafBreakerProcessor::PcSeq)) return false;
    const auto& n = c.x.seq;
    if (n.bars[0] < 1) return false;     // (nothing read yet)
    if (n.pat != q.pat) { until = 0.0; std::fill(sel, sel + Lanes, 0ull); }
    else if (nowMs() < until && ! sameSteps(n, q)) return false;   // (read just before the hand's last edit)
    q = n;
    moved();
    return true;
}
void Steps::settle()
{
    until = nowMs() + 240.0;
    juce::Timer::callAfterDelay(260, [this, a = std::weak_ptr<bool>(alive)] {
        if (a.expired() || nowMs() < until) return;
        if (c.x.seq.pat == q.pat && ! sameSteps(c.x.seq, q)) { q = c.x.seq; moved(); }
    });
}
StepVal Steps::drum(int l, int s) const
{
    const int k = in(l, s), i = l == Kick ? k : k & 31;
    StepVal v;
    v.on = on(q, l, k);
    v.sb(q.sb[l][i]);
    if (l == Kick) v.note = q.note[k];
    if (l == Hat) v.open = q.hopen[i] != 0;
    return v;
}
BrkVal Steps::brk(int s) const { s &= 31; return { q.brk[s][0], (int8_t) q.brk[s][1], q.brk[s][2] }; }
int Steps::longest() const { int n = 32; for (int l = 0; l < 4; ++l) n = juce::jmax(n, len(l)); return n; }

void Steps::take(int l)
{
    // (29 Dec 2026: steps framed on other lanes are let go. The break's tools stood under KICK, STEPS 61 TO 64, and a lane's right click put the snare's under HAT, STEP 17)
    if (any() && sel[l] == 0) { const int cur = cursor; none(); cursor = cur; }
    if (hand != l) { hand = l; moved(); }
}
void Steps::frame(int l0, int l1, int s0, int s1)
{
    if (l1 < l0) std::swap(l0, l1);
    if (s1 < s0) std::swap(s0, s1);
    s0 = juce::jlimit(0, 63, s0), s1 = juce::jlimit(0, 63, s1);
    uint64_t m = 0, w[Lanes];
    for (int s = s0; s <= s1; ++s) m |= 1ull << s;
    for (int l = 0; l < Lanes; ++l) w[l] = l >= l0 && l <= l1 ? m : 0;
    if (std::equal(w, w + Lanes, sel)) return;
    std::copy(w, w + Lanes, sel);
    if (hand < l0 || hand > l1) hand = l0;
    moved();
}
void Steps::none() { if (any() || cursor >= 0) { std::fill(sel, sel + Lanes, 0ull); cursor = -1; moved(); } }
Steps::Box Steps::box() const
{
    Box b { Lanes, -1, 64, -1 };
    for (int l = 0; l < Lanes; ++l)
        for (int s = 0; s < 64; ++s) if (sel[l] >> s & 1) { b.l0 = juce::jmin(b.l0, l), b.l1 = juce::jmax(b.l1, l), b.s0 = juce::jmin(b.s0, s), b.s1 = juce::jmax(b.s1, s); }
    return b;
}
juce::String Steps::what() const
{
    if (! any()) return juce::String(name(hand)) + " LANE";
    const auto b = box();
    const auto n = b.l0 == b.l1 ? juce::String(name(b.l0)) : juce::String(name(b.l0)) + " TO " + name(b.l1);
    return n + (b.s0 == b.s1 ? ", STEP " + juce::String(b.s0 + 1) : ", STEPS " + juce::String(b.s0 + 1) + " TO " + juce::String(b.s1 + 1));
}
std::vector<int> Steps::places(int l) const
{
    std::vector<int> p;
    const int n = len(l);
    if (sel[l] == 0) { for (int s = 0; s < n; ++s) p.push_back(s); return p; }
    uint64_t seen = 0;
    for (int s = 0; s < 64; ++s) if (sel[l] >> s & 1) { const int k = s % n; if (! (seen >> k & 1)) { seen |= 1ull << k; p.push_back(k); } }
    return p;
}

// ---- acts ----
void Steps::write(const juce::String& n, const Plan& p)
{
    if (! p.any()) return;
    p.onto(q);
    settle();
    if (! c.proc.hand(n, [&](Core& k) { return writePlan(k, p); })) until = 0.0;   // (refused somewhere: as the core has it, at once)
    moved();
}
bool Steps::put(int l, int s, bool o)
{
    if (l == Break) {
        s &= 31;
        const auto was = brk(s);
        BrkVal w = brkPen;
        if (! o) w = brkPen.slice >= 2 ? BrkVal { 1, 0, 0 } : BrkVal { 0, 0, 0 };
        if (was == w) return false;
        Plan p;
        p.put(s, w);
        write(brkPen.slice >= 2 && o ? "BREAK SLICES" : "BREAK STEPS", p);
        return true;
    }
    s = in(l, s);
    auto v = drum(l, s);
    if (v.on == o) return false;
    if (o) {
        auto w = pen;
        w.on = true;
        if (l != Kick) w.note = 0;
        if (l != Hat) w.open = false;
        v.on = true;
        if (! (w == v)) { Plan p; p.put(l, s, w); write(juce::String(name(l)) + " STEPS", p); return true; }
    }
    auto& m = q.mask[l][s >> 4];
    m = (uint16_t) (m ^ 1u << (s & 15));
    c.proc.step(1, l, s, 0, 0);
    c.proc.editName(juce::String(name(l)) + " STEPS");
    settle();
    moved();
    return true;
}
void Steps::setDrums(const juce::String& n, const std::function<void(StepVal&, int)>& f)
{
    Plan p;
    for (int l = 0; l < 4; ++l) {
        if (sel[l] == 0) continue;
        for (int s : places(l)) {
            auto v = drum(l, s);
            if (! v.on) { v = {}; v.on = true; }
            f(v, l);
            if (l != Kick) v.note = 0;
            if (l != Hat) v.open = false;
            p.put(l, s, v);
        }
    }
    write(n, p);
}
void Steps::setBreak(const juce::String& n, const std::function<void(BrkVal&)>& f)
{
    Plan p;
    if (sel[Break] != 0) for (int s : places(Break)) { auto v = brk(s); f(v); p.put(s, v); }
    write(n, p);
}
void Steps::length(int bars)
{
    if (hand == Break || bars == q.bars[hand]) return;
    Plan p;
    p.bars[hand] = bars;
    const int was = len(hand);
    for (int s = was; s < bars * 16; ++s) {
        if (q.mask[hand][s >> 4] != 0) continue;   // (something was written there already: it comes back)
        auto v = drum(hand, s % was);
        if (hand == Kick || s < 32) p.put(hand, s, v);
        else { auto w = v; const int i = s & 31; w.sb(i < was ? q.sb[hand][i] : v.sb()); p.put(hand, s, w); }
    }
    write(juce::String(name(hand)) + " LENGTH", p);
}
void Steps::rhythm(uint16_t bits, const juce::String& n)
{
    if (hand == Break) return;
    Plan p;
    for (int s : places(hand)) {
        auto v = drum(hand, s);
        const bool o = (bits >> (s & 15) & 1) != 0;
        if (o && ! v.on) { v = pen; if (hand != Kick) v.note = 0; if (hand != Hat) v.open = false; }
        v.on = o;
        p.put(hand, s, v);
    }
    write(juce::String(name(hand)) + " " + n, p);
}
void Steps::hits(int by)
{
    if (hand == Break) return;
    const auto at = places(hand);
    const int all = (int) at.size(), n = sel[hand] != 0 ? all : 16;   // (a lane: bar by bar, each the same number)
    if (n < 1) return;
    int k = 0;
    for (int i = 0; i < juce::jmin(n, all); ++i) k += drum(hand, at[(size_t) i]).on ? 1 : 0;
    k = juce::jlimit(0, n, k + by);
    Plan p;
    for (int i = 0; i < all; ++i) {
        auto v = drum(hand, at[(size_t) i]);
        const bool o = (i % n) * k % n < k;
        if (o && ! v.on) { v = pen; if (hand != Kick) v.note = 0; if (hand != Hat) v.open = false; }
        v.on = o;
        p.put(hand, at[(size_t) i], v);
    }
    write(juce::String(name(hand)) + " HITS", p);
}
void Steps::rotate(int by)
{
    const auto at = places(hand);
    const int n = (int) at.size();
    if (n < 2) return;
    Plan p;
    for (int i = 0; i < n; ++i) {
        const int from = at[(size_t) (((i - by) % n + n) % n)], to = at[(size_t) i];
        if (hand == Break) p.put(to, brk(from)); else p.put(hand, to, drum(hand, from));
    }
    write(juce::String(name(hand)) + " ROTATED", p);
}
void Steps::clear()
{
    Plan p;
    const bool some = any();
    for (int l = 0; l < Lanes; ++l) {
        if (some ? sel[l] == 0 : l != hand) continue;
        for (int s : places(l)) { if (l == Break) p.put(s, BrkVal {}); else p.put(l, s, StepVal {}); }
    }
    write(some ? juce::String("STEPS CLEARED") : juce::String(name(hand)) + " CLEARED", p);
}
void Steps::clearBar(int bar)
{
    Plan p;
    for (int s = bar * 16; s < bar * 16 + 16 && s < len(hand); ++s) { if (hand == Break) p.put(s, BrkVal {}); else p.put(hand, s, StepVal {}); }
    write(juce::String(name(hand)) + " BAR CLEARED", p);
}
void Steps::barToAll(int bar)
{
    Plan p;
    for (int s = 0; s < len(hand); ++s) {
        const int from = bar * 16 + (s & 15);
        if (hand == Break) p.put(s, brk(from)); else p.put(hand, s, drum(hand, from));
    }
    write(juce::String(name(hand)) + " BAR " + juce::String(bar + 1) + " TO ALL", p);
}

// ---- what COPY took: for every window of this process ----
static struct Clip { int l0 = 0, n = 0, bars = 0; std::vector<std::array<StepVal, 64>> d; std::vector<BrkVal> b; std::array<uint64_t, Steps::Lanes> has {}; juce::String say; } clip;
juce::String Steps::copied() { return clip.say; }
bool Steps::canPaste() const { return clip.n > 0; }
void Steps::copy()
{
    Clip k;
    const bool some = any();
    const auto b = some ? box() : Box { hand, hand, 0, len(hand) - 1 };
    k.l0 = b.l0, k.n = b.s1 - b.s0 + 1, k.bars = some ? 0 : hand == Break ? 2 : q.bars[hand];
    k.d.resize(4);
    k.b.resize(64);
    for (int l = b.l0; l <= b.l1; ++l)
        for (int i = 0; i < k.n; ++i) {
            if (some && ! (sel[l] >> (b.s0 + i) & 1)) continue;
            k.has[(size_t) l] |= 1ull << i;
            if (l == Break) k.b[(size_t) i] = brk(b.s0 + i); else k.d[(size_t) l][(size_t) i] = drum(l, b.s0 + i);
        }
    k.say = some ? juce::String(k.n) + (k.n == 1 ? " STEP OF " : " STEPS OF ") + name(b.l0) + (b.l1 > b.l0 ? juce::String(" TO ") + name(b.l1) : juce::String()) : "THE " + juce::String(name(hand)) + " LANE";
    clip = std::move(k);
    c.go.say("COPIED: " + clip.say);
    moved();
}
void Steps::paste(int s)
{
    if (clip.n == 0) { c.go.say("NOTHING IS COPIED YET"); return; }
    Plan p;
    const bool some = any();
    const auto b = box();
    int one = -1, many = 0;
    for (int l = 0; l < Lanes; ++l) if (clip.has[(size_t) l] != 0) { ++many; one = l; }
    const int to = some ? b.l0 : hand, at = clip.bars > 0 && ! some ? 0 : some ? b.s0 : juce::jmax(0, s);
    // several lanes go back where they are from; one goes to the lane in hand
    if (many == 1 && (one == Break) != (to == Break)) { c.go.say(one == Break ? "THE BREAK'S STEPS GO ON THE BREAK'S LANE" : "A DRUM'S STEPS GO ON A DRUM'S LANE"); return; }
    for (int l = 0; l < Lanes; ++l) {
        if (clip.has[(size_t) l] == 0) continue;
        const int d = many == 1 ? to : l;
        if (clip.bars > 0 && ! some && d != Break) p.bars[d] = clip.bars;
        const int n = p.bars[d < 4 ? d : 0] > 0 && d < 4 ? p.bars[d] * 16 : len(d);
        for (int i = 0; i < clip.n; ++i) {
            if (! (clip.has[(size_t) l] >> i & 1) || at + i > 63) continue;
            const int k = (at + i) % n;
            if (d == Break) p.put(k, clip.b[(size_t) i]);
            else { auto v = clip.d[(size_t) l][(size_t) i]; if (d != Kick) v.note = 0; if (d != Hat) v.open = false; p.put(d, k, v); }
        }
    }
    write("STEPS PASTED", p);
}
void Steps::carry(int by, int toLane, bool copyIt)
{
    if (! any()) return;
    const auto b = box();
    const int d = b.l0 == b.l1 && b.l0 != Break && toLane < Break ? toLane - b.l0 : 0;
    by = juce::jlimit(-b.s0, 63 - b.s1, by);
    if (by == 0 && d == 0) return;
    Plan p;
    uint64_t w[Lanes] {};
    if (! copyIt)
        for (int l = b.l0; l <= b.l1; ++l) if (sel[l] != 0) for (int s : places(l)) { if (l == Break) p.put(s, BrkVal {}); else p.put(l, s, StepVal {}); }
    for (int l = b.l0; l <= b.l1; ++l)
        for (int s = 0; s < 64; ++s) {
            if (! (sel[l] >> s & 1)) continue;
            const int t = s + by;
            w[l + d] |= 1ull << t;
            if (l == Break) p.put(t & 31, brk(s));
            else { auto v = drum(l, s); if (l + d != Kick) v.note = 0; if (l + d != Hat) v.open = false; p.put(l + d, in(l + d, t), v); }
        }
    write(copyIt ? "STEPS COPIED" : "STEPS MOVED", p);
    std::copy(w, w + Lanes, sel);
    hand += d;
    moved();
}
} // namespace win
