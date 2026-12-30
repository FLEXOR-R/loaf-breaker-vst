// lbparts serve: what the window is served: right, only when it changed, nothing lost (28 Dec 2026)
#include "Parts.h"
#include "../Source/XModel.h"
#include <cmath>
#include <map>

namespace
{
using P = LoafBreakerProcessor;
lb_xaddr_t ad(int kind, int a, int b = 0, int c = 0) { return { (uint8_t) kind, (uint8_t) a, (uint8_t) b, (uint8_t) c }; }

// the plugin in a DAW that asks a block every 5.8 ms, as a sound card does; the longest one kept
struct Live
{
    parts::Rig r;
    P& p = r.p;
    double worst = 0.0;
    std::vector<double> took;
    explicit Live(const juce::MemoryBlock* pr = nullptr) : r(44100.0, 256, pr) { p.windowOpen(true); }
    ~Live() { p.windowOpen(false); }
    void go(double ms, const std::function<void()>& each = {})
    {
        for (double end = parts::nowMs() + ms, next = parts::nowMs(); parts::nowMs() < end; next += 5.8) {
            if (each) each();
            const double t = parts::nowMs();
            r.run(1);
            took.push_back(parts::nowMs() - t);
            worst = juce::jmax(worst, took.back());
            if (const double w = next + 5.8 - parts::nowMs(); w > 1.0) parts::wait((int) w);
        }
    }
    bool until(double ms, const std::function<bool()>& f)
    {
        for (const double end = parts::nowMs() + ms; parts::nowMs() < end; go(12.0)) if (f()) return true;
        return f();
    }
};

// every piece asked for, how many times each was told
struct Pieces
{
    P& p;
    std::map<juce::String, int> n;
    std::map<juce::String, uint32_t> s;
    lb_model_t m {};
    lb_seq_t q {};
    lb_bseq_t bq {};
    P::Beat beat;
    explicit Pieces(P& pp) : p(pp)
    {
        p.want = P::PcModel | P::PcBeat | P::PcSeq | P::PcPats | P::PcOwns | P::PcChains | P::PcDrop | P::PcKKeys | P::PcLook | P::PcFns | P::PcEq * 7u | P::PcBseq
                 | P::PcView * 0xffu | P::PcShaper;
        p.tracksWanted = true;
        p.xOn = true;
    }
    ~Pieces() { p.want = 0; p.tracksWanted = false; p.xOn = false; }
    template <class T, class F> void one(const char* name, F f) { static T t; if ((p.*f)(s[name], t)) ++n[name]; }
    void look()
    {
        if (p.modelIfNew(s["model"], m, true)) ++n["model"];
        if (p.beatIfNew(s["beat"], beat)) ++n["beat"];
        if (p.seqIfNew(s["seq"], q, true)) ++n["seq"];
        if (p.bseqIfNew(s["bseq"], bq, true)) ++n["bseq"];
        static uint8_t pats[64 * 40], owns[64 * 3];
        if (p.patternsIfNew(s["patterns"], pats)) ++n["patterns"];
        if (p.ownsIfNew(s["owns"], owns)) ++n["owns"];
        one<lb_chains_t>("chains", &P::chainsIfNew);
        one<lb_drop_t>("drop", &P::dropIfNew);
        one<lb_kkeys_t>("kkeys", &P::kkeysIfNew);
        one<lb_look_t>("look", &P::lookIfNew);
        one<P::Fns>("fns", &P::fnsIfNew);
        one<P::Shaper>("shaper", &P::shaperIfNew);
        one<std::vector<lb_xknob_t>>("settings", &P::xIfNew);
        one<std::vector<lb_xsay_t>>("says", &P::xSaysIfNew);
        one<P::WaveView>("wave", &P::waveIfNew);
        one<P::HistView>("history", &P::histIfNew);
        one<P::PicView>("picture", &P::picIfNew);
        for (int k = 0; k < 3; ++k) { static P::EqCurve c; if (p.eqIfNew(k, s["eq" + juce::String(k)], c)) ++n["eq" + juce::String(k)]; }
        for (int k = 1; k <= 8; ++k) { static lb_view_t v; if (p.pageIfNew(k, s["view" + juce::String(k)], v)) ++n["view" + juce::String(k)]; }
    }
    juce::String moved(int upTo = 0, const char* but = "") const
    {
        juce::String t;
        for (auto& [k, v] : n) if (v > upTo && k != but) t << k << " x" << v << " ";
        return t;
    }
};

const std::vector<lb_xaddr_t>& shown()
{
    static const std::vector<lb_xaddr_t> a = [] {
        std::vector<lb_xaddr_t> v;
        for (int k = 64; k < 76; ++k) v.push_back(ad(1, k));
        for (int d = 1; d < 4; ++d) for (int k : { 11, 12, 2 }) v.push_back(ad(2, k, d));
        for (int f = 0; f < 4; ++f) { v.push_back(ad(3, 2, f)); v.push_back(ad(3 | 0x80, 2, f)); }
        for (int k : { 0, 2, 3, 5, 6 }) v.push_back(ad(3, 5, k));
        return v;
    }();
    return a;
}

// ---- the numbers stand still when nothing moves; playing, the beat alone ----
void numbers()
{
    using parts::check;
    Live l;
    Pieces q(l.p);
    l.p.xWant(shown(), true);
    l.go(1200.0, [&] { q.look(); });     // (all of it told once, and what a start settles)
    check(q.n["model"] > 0 && q.n["seq"] > 0 && q.n["settings"] > 0 && q.n["view5"] > 0 && q.n["wave"] > 0, "every piece is told once: " + q.moved());
    q.n.clear();
    l.go(1000.0, [&] { q.look(); });
    check(q.moved().isEmpty(), "stopped, nothing touched: nothing is told again (" + q.moved() + ")");
    l.r.press(LB_PLAY);
    l.go(1200.0, [&] { q.look(); });
    q.n.clear();
    l.go(3000.0, [&] { q.look(); });
    float kdb[3] = {};
    l.p.stemMeters(kdb);
    check(kdb[2] > 0.02f && kdb[2] < 4.0f, "the BREAK's level is told (" + juce::String(kdb[2]) + ")");
    l.p.stemMeters(kdb);
    check(kdb[0] == 0.0f && kdb[1] == 0.0f && kdb[2] == 0.0f, "since the last look alone");
    check(q.n["beat"] > 45, "playing, the beat moves (" + juce::String(q.n["beat"]) + " times in 3 s)");
    check(q.beat.playing == 1 && q.beat.step >= 0 && q.beat.bstep >= 0 && q.beat.at > 0.0, "the beat says where the music is");
    check(q.m.step == -1 && q.m.pos == 0.0f && q.q.bstep == -1 && q.q.bar64 == -1, "the pieces that stand still don't");
    check(q.moved(0, "beat").isEmpty(), "playing, nothing touched: the beat alone (" + q.moved(0, "beat") + ")");
    lb_model_t om {};
    uint32_t os = 0;
    int told = 0;
    for (int i = 0; i < 6 && told <= 8; ++i) l.go(500.0, [&] { told += l.p.modelIfNew(os, om) ? 1 : 0; });
    check(told > 8 && om.step >= 0, "the windows of before have the places in their pieces, moving");
    q.n.clear();
    l.p.xTurn(ad(1, 64), 0, 9);          // (a hand: its settings told at once, then no more)
    const double t = parts::nowMs();
    check(l.until(2000.0, [&] { q.look(); return q.n["settings"] > 0; }), "a knob turned is told");
    const double late = parts::nowMs() - t;
    std::printf("a turn seen after %.0f ms\n", late);
    l.p.step(1, 1, 5, 0, 0);          // (SNARE, its sixth step)
    check(l.until(2000.0, [&] { q.look(); return q.n["seq"] > 0; }), "a step put is told");
    l.go(2200.0, [&] { q.look(); });     // (the page's own words of it stay a second or two)
    q.n.clear();
    l.go(1000.0, [&] { q.look(); });
    check(q.moved(0, "beat").isEmpty(), "and then nothing more (" + q.moved(0, "beat") + ")");
}

// ---- each piece: a hand on it, told within three rounds, as the core says it, and no more after ----
void pieces()
{
    using parts::check;
    Live l;
    Pieces q(l.p);
    l.go(1200.0, [&] { q.look(); });
    // (`has`: the core answers this one; `edit`: the hand)
    auto one = [&](const char* name, const std::function<bool(Core&)>& has, const std::function<bool(Core&)>& edit, const std::function<bool(Core&)>& same) {
        bool there = false, ok = false;
        double ms = 0.0;
        l.p.silent(false, [&](Core& c) {
            there = has(c);
            const double t = parts::nowMs();
            if (there) for (int i = 0; i < 20; ++i) same(c);
            ms = (parts::nowMs() - t) / 20.0;
        });
        if (juce::SystemStats::getEnvironmentVariable("LB_TIMES", {}).isNotEmpty()) std::printf("%s read in %.3f ms\n", name, ms);
        if (! there) { std::printf("(%s: this core doesn't say it yet)\n", name); return; }
        q.n.clear();
        const bool done = l.p.hand({}, edit);
        check(done, juce::String(name) + ": edited");
        check(l.until(1000.0, [&] { q.look(); return q.n[name] > 0; }), juce::String(name) + ": told when it changes");
        l.go(300.0, [&] { q.look(); });
        l.p.silent(false, [&](Core& c) { ok = same(c); });
        check(ok, juce::String(name) + ": as the core says it");
        q.n.clear();
        l.go(200.0, [&] { q.look(); });
        check(q.n[name] == 0, juce::String(name) + ": then not told again");
    };
    static uint8_t owns[192], wo[192];
    one("owns", [](Core& c) { return c.patOwn(6, 0, 3) == 1; }, [](Core& c) { return c.patOwn(6, 0, 4) == 1; },
        [&](Core& c) { uint32_t s = 0; l.p.ownsIfNew(s, owns); c.patOwns(wo); return std::memcmp(owns, wo, sizeof wo) == 0 && wo[18] == 4; });
    static lb_chains_t ch, wc;
    one("chains", [](Core& c) { return c.chainDo(1, 0, 0, 5) == 1; }, [](Core& c) { return c.chainDo(1, 0, 1, 7) == 1; },
        [&](Core& c) { uint32_t s = 0; l.p.chainsIfNew(s, ch); c.chains(&wc); wc.pos = wc.round = 0; return std::memcmp(&ch, &wc, sizeof wc) == 0; });
    static lb_kkeys_t kk, wk;
    one("kkeys", [](Core& c) { return c.kkeysDo(3, 1, 0) == 1; }, [](Core& c) { return c.kkeysDo(3, 1, 0) == 1 && c.kkeysDo(0, 2, 3) == 1; },
        [&](Core& c) { uint32_t s = 0; l.p.kkeysIfNew(s, kk); c.kkeys(&wk); return std::memcmp(&kk, &wk, sizeof wk) == 0; });
    static P::EqCurve eq;
    static float db[P::EQ_N];
    one("eq2", [](Core& c) { c.xCurve(2, db, P::EQ_N); for (float x : db) if (x != 0.0f) return true; c.xTurn(ad(1, 92), 0, 3, nullptr); return c.xCurve(2, db, P::EQ_N) != 0; },
        [](Core& c) { return c.xTurn(ad(1, 92), 0, 5, nullptr) == 1; },
        [&](Core& c) { uint32_t s = 0; l.p.eqIfNew(2, s, eq); c.xCurve(2, db, P::EQ_N); return std::memcmp(eq.db, db, sizeof db) == 0; });
    static lb_look_t lk, wl;
    one("look", [](Core& c) { return c.look(&wl) == 1 || wl.n > 0; }, [](Core& c) { return c.step(4, 0, 3, 0, 1) == 1; },
        [&](Core& c) { uint32_t s = 0; l.p.lookIfNew(s, lk); c.look(&wl); wl.head = -1; return std::memcmp(&lk, &wl, sizeof wl) == 0; });
    static lb_drop_t dw, wd;
    one("drop", [](Core& c) { c.drop(&wd); return wd.bars > 0; },
        [](Core& c) { c.drop(&dw); for (int k = 0; k < 4; ++k) for (int d : { 1, -1 }) { c.viewEdit(6, 1, 0, k, d); c.drop(&wd); if (wd.bars != dw.bars) return true; } return false; },
        [&](Core& c) { uint32_t s = 0; l.p.dropIfNew(s, dw); c.drop(&wd); wd.prog = 0.0f; return std::memcmp(&dw, &wd, sizeof wd) == 0; });
    static uint8_t on[96];
    one("fns", [](Core& c) { return c.fnOn(on, sizeof on) > 0; }, [](Core& c) { return c.fn(1, 1) == 1; },
        [&](Core& c) { uint32_t s = 0; static P::Fns f; l.p.fnsIfNew(s, f); c.fnOn(on, sizeof on); return std::memcmp(f.on, on, sizeof on) == 0 && on[1] != 0; });
}

// ---- no order lost: a storm of them ends at the last value asked ----
void orders()
{
    using parts::check;
    Live l;
    const auto& a = shown();
    l.p.xOn = true;
    l.p.xWant(a);
    std::vector<lb_xknob_t> v;
    uint32_t s = 0;
    check(l.until(3000.0, [&] { l.p.xIfNew(s, v); return v.size() == a.size() * 4 && v[0].name[0] != 0; }), "the settings are read");
    // which knobs have a gauge, turn, and move no other
    std::vector<int> ks;
    l.p.silent(false, [&](Core& c) {
        std::vector<lb_xknob_t> n(v.size()), z(v.size());
        for (int i = 0; i < (int) v.size(); ++i) {
            const auto x = a[(size_t) i / 4];
            bool alone = v[(size_t) i].norm >= 0.0f && v[(size_t) i].name[0] != 0 && (x.kind & 0x80) == 0;
            for (int to = 0; alone && to < 2; ++to) {
                c.xRead(a.data(), (int) a.size(), z.data());
                c.xTurn(x, i & 3, to ? 200 : -200, nullptr);
                c.xRead(a.data(), (int) a.size(), n.data());
                for (int j = 0; j < (int) v.size(); ++j) if (j != i && std::memcmp(&n[(size_t) j], &z[(size_t) j], sizeof n[0]) != 0) alone = false;
            }
            if (alone) ks.push_back(i);
        }
    });
    check(ks.size() >= 20, "twenty knobs with a gauge (" + juce::String((int) ks.size()) + ")");
    // (until nothing moves any more, 200 ms in a row: a busy machine has some still on their way after the time that is enough here)
    const auto calm = [&] {
        std::vector<lb_xknob_t> was;
        for (int i = 0, same = 0; i < 40 && same < 2; ++i) {
            l.p.xIfNew(s, v);
            same = was.size() == v.size() && std::memcmp(was.data(), v.data(), v.size() * sizeof v[0]) == 0 ? same + 1 : 0;
            was = v;
            l.go(100.0);
        }
    };
    const auto low = [&] { for (int i : ks) l.p.xTurn(a[(size_t) i / 4], i & 3, -500); l.go(900.0); calm(); };
    l.p.xPut(a[0], 0, 0.9f);
    l.go(300.0);
    l.p.xIfNew(s, v);
    const float up = v[0].norm;
    l.p.xPut(a[0], 0, 0.1f);
    l.go(300.0);
    l.p.xIfNew(s, v);
    const bool puts = up - v[0].norm > 0.5f;
    if (! puts) std::printf("(this core has no lb_x_put yet: orders by detents alone)\n");
    juce::Random rnd(7);
    std::map<int, float> last;
    int sent = 0;
    l.worst = 0.0, l.took.clear();
    l.go(1000.0, [&] {                    // (1000 orders a second, on all of them)
        for (int k = 0; k < 6; ++k, ++sent) {
            const int i = ks[(size_t) rnd.nextInt((int) ks.size())];
            const float to = (float) rnd.nextInt(101) / 100.0f;
            if (rnd.nextInt(4) == 0) l.p.xTurn(a[(size_t) i / 4], i & 3, rnd.nextInt(9) - 4);
            if (! puts) continue;
            l.p.xPut(a[(size_t) i / 4], i & 3, to);
            last[i] = to;
        }
    });
    l.go(1500.0);
    std::sort(l.took.begin(), l.took.end());
    std::printf("%d orders in a second: the block, median %.2f ms, longest %.2f\n", sent, l.took[l.took.size() / 2], l.worst);
    check(l.took[l.took.size() * 99 / 100] < 5.8, "the audio thread waits for nothing (99 blocks of 100 under " + juce::String(l.took[l.took.size() * 99 / 100], 2) + " ms)");
    l.p.xIfNew(s, v);
    const auto storm = v;                // (put there again in the calm: it is where it was)
    for (auto& [i, to] : last) l.p.xPut(a[(size_t) i / 4], i & 3, to);
    l.go(800.0);
    l.p.xIfNew(s, v);
    int far = 0;
    juce::String which;
    for (auto& [i, to] : last)
        if (std::abs(v[(size_t) i].norm - storm[(size_t) i].norm) > 0.02f) { ++far; which << v[(size_t) i].name << " " << storm[(size_t) i].norm << " for " << to << " (" << v[(size_t) i].norm << "), "; }
    check(far == 0, "the storm ends where it was last asked (" + which + ")");
    // 100 detents one by one, on a hundred knobs at once: each is counted
    low();
    for (int n = 0; n < 10; ++n) for (int i : ks) l.p.xTurn(a[(size_t) i / 4], i & 3, 1);   // (between two blocks: over 64, some were lost)
    l.go(800.0), calm();
    l.p.xIfNew(s, v);
    const auto ten = v;
    low();
    for (int i : ks) { for (int n = 0; n < 10; ++n) { l.p.xTurn(a[(size_t) i / 4], i & 3, 1); } l.go(18.0); }
    l.go(500.0), calm();
    l.p.xIfNew(s, v);
    int wrong = 0;
    for (int i : ks) if (std::strcmp(v[(size_t) i].val, ten[(size_t) i].val) != 0) { ++wrong; std::printf("  %s: %s, one by one %s\n", v[(size_t) i].name, ten[(size_t) i].val, v[(size_t) i].val); }
    check(wrong == 0, "ten detents on every knob between two blocks: none lost (" + juce::String(wrong) + " wrong)");
    // (29 Dec 2026) down past the end and back up between two blocks: as the hand did, one after the other, not their sum (OFF for 18 %)
    low();
    for (int i : ks) l.p.xTurn(a[(size_t) i / 4], i & 3, -60);
    l.go(500.0);
    for (int i : ks) l.p.xTurn(a[(size_t) i / 4], i & 3, 9);
    l.go(500.0), calm();
    l.p.xIfNew(s, v);
    const auto nine = v;
    low();
    for (int i : ks) l.p.xTurn(a[(size_t) i / 4], i & 3, -60), l.p.xTurn(a[(size_t) i / 4], i & 3, 9);
    l.go(500.0), calm();
    l.p.xIfNew(s, v);
    int sums = 0;
    for (int i : ks) if (std::strcmp(v[(size_t) i].val, nine[(size_t) i].val) != 0) { ++sums; std::printf("  %d.%d %s: %s, with time between the two %s\n", a[(size_t) i / 4].a, i & 3, v[(size_t) i].name, v[(size_t) i].val, nine[(size_t) i].val); }
    check(sums == 0, "down past the end and back between two blocks: where the hand is (" + juce::String(sums) + " of " + juce::String((int) ks.size()) + " wrong)");
}

// ---- XModel: what the panels are told is what the core says ----
void model()
{
    using parts::check;
    using parts::msg;
    Live l;
    std::unique_ptr<XModel> m;
    std::unique_ptr<XModel::View> v, other;
    std::atomic<int> told { 0 }, toldOther { 0 };
    const auto& a = shown();
    msg([&] {
        m = std::make_unique<XModel>(l.p);
        m->clock(true);
        v = std::make_unique<XModel::View>(*m, [&](const XModel::Moved&) { ++told; });
        other = std::make_unique<XModel::View>(*m, [&](const XModel::Moved&) { ++toldOther; });
        v->show(a, P::PcModel);
        other->show({ ad(3, 5, 0) }, P::PcSeq);
    });
    struct Want { std::vector<lb_xknob_t> v; std::vector<lb_xsay_t> s; };
    auto core = [&] {
        Want w { std::vector<lb_xknob_t>(a.size() * 4), std::vector<lb_xsay_t>(a.size()) };
        l.p.silent(false, [&](Core& c) { c.xRead(a.data(), (int) a.size(), w.v.data()); c.xSay(a.data(), (int) a.size(), w.s.data()); });
        return w;
    };
    auto text = [](const char* t) { return juce::String::fromUTF8(t).trim(); };
    auto same = [&](const juce::String& when) {
        const auto w = core();
        int bad = 0, why = 0, named = 0;
        msg([&] {
            for (size_t i = 0; i < a.size(); ++i)
                for (int k = 0; k < 4; ++k) {
                    const auto& q = w.v[i * 4 + (size_t) k];
                    named += q.name[0] != 0;
                    if (m->name(a[i], k) != juce::String::fromUTF8(q.name) || m->val(a[i], k) != text(q.val) || (q.norm >= 0.0f && std::abs(m->norm(a[i], k) - q.norm) > 1e-6f)) ++bad;
                    if (m->why(a[i], k) != text(w.s[i].why[k]) || (q.name[0] != 0 && m->state(a[i], k) != (m->label(a[i], k) ? 2 : (int) w.s[i].st[k]))) ++why;
                }
        });
        check(named > 60 && bad == 0 && why == 0, when + ": the model says what the core does (" + juce::String(named) + " knobs, " + juce::String(bad) + " wrong, "
              + juce::String(why) + " reasons)");
    };
    l.go(900.0);
    check(told > 0 && toldOther > 0, "each panel is told what it shows");
    same("at the start");
    told = toldOther = 0;
    l.go(1100.0);
    check(told == 0 && toldOther == 0, "and nothing more while nothing moves (" + juce::String(told.load()) + ")");
    // the lists: the core's, all of them
    std::vector<std::pair<lb_xaddr_t, int>> ks;
    { const auto w = core(); for (size_t i = 0; i < a.size() && ks.size() < 48; ++i) for (int k = 0; k < 4; ++k) if (w.v[i * 4 + (size_t) k].name[0]) ks.push_back({ a[i], k }); }
    msg([&] { for (auto& [x, k] : ks) m->list(x, k); });
    check(l.until(8000.0, [&] { int n = 0; msg([&] { for (auto& [x, k] : ks) n += m->list(x, k) != nullptr; }); return n == (int) ks.size(); }), "every list asked comes");
    int wrong = 0;
    for (auto& [x, k] : ks) {
        auto w = std::make_unique<lb_xlist_t>();
        l.p.silent(false, [&, x = x, k = k](Core& c) { c.xList(x, k, w.get()); });
        msg([&, x = x, k = k] {
            const auto* q = m->list(x, k);
            bool ok = q != nullptr && q->v.size() == w->o.n;
            for (int i = 0; ok && i < w->o.n; ++i) ok = q->v[i] == text(w->o.v[i]) && q->at[(size_t) i] == w->at[i];
            wrong += ok ? 0 : 1;
        });
    }
    // the sentences of the values
    int said = 0, unlike = 0;
    std::vector<juce::String> cores;
    for (auto& [x, k] : ks) {
        char t[128] {};
        l.p.silent(false, [&, x = x, k = k](Core& c) { if (c.xVsay(x, k, t, (int) sizeof t) <= 0) t[0] = 0; });
        cores.push_back(text(t));
        said += t[0] != 0;
    }
    const double asked = parts::nowMs();     // (30 Dec 2026: they come when the worker has them; a second wasn't always enough for one of GitHub's Macs)
    l.until(8000.0, [&] { msg([&] { unlike = 0; for (size_t i = 0; i < ks.size(); ++i) unlike += m->valueSentence(ks[i].first, ks[i].second) != cores[i]; }); return unlike == 0; });
    std::printf("the values' sentences after %.0f ms\n", parts::nowMs() - asked);
    check(unlike == 0, "the values' sentences are the core's (" + juce::String(said) + " of them, " + juce::String(unlike) + " not)");
    check(wrong == 0, "every list is the core's (" + juce::String(wrong) + " not, of " + juce::String((int) ks.size()) + ")");
    if (juce::SystemStats::getEnvironmentVariable("LB_TIMES", {}).isNotEmpty())   // (by hand: what each order costs the audio thread)
        l.p.silent(false, [&](Core& c) {
            auto w = std::make_unique<lb_xlist_t>();
            for (auto& [x, k] : ks) {
                if (c.xList(x, k, w.get()) < 2) continue;
                double pick = 0.0, put = 0.0;
                for (int i = 0; i < w->o.n; i += 1 + w->o.n / 9) { const double t = parts::nowMs(); c.xPick(x, k, w->o.v[i], nullptr); pick = juce::jmax(pick, parts::nowMs() - t); }
                for (int i = 0; i < 9; ++i) { const double t = parts::nowMs(); c.xPut(x, k, (float) (i * 5 % 9) / 8.0f, 32, nullptr); put = juce::jmax(put, parts::nowMs() - t); }
                std::printf("%d.%d.%d.%d %d: %d values, gauge %s, pick %.3f ms, put (32) %.3f\n", x.kind, x.a, x.b, x.c, k, w->o.n, w->at[0] < 0 ? "none" : "yes", pick, put);
            }
        });
    // a hand: seen at once, then the core's; another panel not told of it
    int moved = 0, late = 0;
    for (auto& [x, k] : ks) {
        bool act = false, can = false;
        juce::String to, now, was;
        msg([&, x = x, k = k] {
            act = m->action(x, k);
            const auto* q = m->list(x, k);
            const int i = m->index(x, k);
            can = ! act && q != nullptr && q->v.size() > 3 && i >= 0 && m->state(x, k) < 2;
            if (! can) return;
            was = m->val(x, k);
            to = q->v[(i + q->v.size() / 2) % q->v.size()];
            int hands = 0;
            m->onGesture = [&](lb_xaddr_t g, int gk, bool b) { if (XModel::knobKey(g, gk) == XModel::knobKey(x, k)) hands += b ? 1 : 10; };
            m->begin(x, k);
            m->setText(x, k, to);
            now = m->val(x, k);
            m->end(x, k);
            m->onGesture = nullptr;
            check(hands == 11, "a gesture begins and ends");
        });
        if (! can) continue;
        ++moved;
        check(now == to, "a value set is seen at once (" + now + " for " + to + ")");
        l.go(120.0);
        juce::String is;
        std::vector<lb_xknob_t> q(4);
        l.p.silent(false, [&, x = x](Core& c) { c.xRead(&x, 1, q.data()); });
        is = text(q[(size_t) k].val);
        if (is != to) { ++late; std::printf("  %s: %s, asked %s from %s\n", q[(size_t) k].name, is.toRawUTF8(), to.toRawUTF8(), was.toRawUTF8()); }
        if (moved == 12) break;
    }
    check(moved >= 8 && late == 0, "each is where the hand put it (" + juce::String(late) + " of " + juce::String(moved) + " not)");
    // a value of its list, from a place between them (LEVEL goes by 2 %: 65 for the 66 asked), exactly that one all the same
    int off = 0, seen = 0;
    for (auto& [x, k] : ks) {
        juce::String to;
        msg([&, x = x, k = k] {
            const auto* q = m->list(x, k);
            if (q == nullptr || q->v.size() < 20 || m->action(x, k) || m->state(x, k) > 1 || q->at[1] < 0.0f) return;
            to = q->v[2 * q->v.size() / 3];
            l.p.xPick(x, k, q->v[1]), l.p.xTurn(x, k, 1), l.p.xPut(x, k, 0.537f);
        });
        if (to.isEmpty()) continue;
        l.go(60.0);
        std::vector<lb_xknob_t> q(4);
        l.p.silent(false, [&, x = x](Core& c) { c.xRead(&x, 1, q.data()); });
        const auto stood = text(q[(size_t) k].val);
        juce::String thought;
        for (int i = 0; i < 20; ++i) {   // (the window told of it first: asked for what it still shows, it has nothing to do. GitHub's Mac, 29 Dec 2026: 60 ms weren't enough)
            msg([&, x = x, k = k] { thought = m->val(x, k); });
            if (thought == stood) break;
            l.go(90.0);
        }
        // (its list as it is from there: a knob that goes by 2 % from 55 has the odd ones, from an end the even ones. The same Mac asked for one of the list
        // before, which isn't there any more: the nearest came)
        // (30 Dec 2026: having the value in it wasn't enough: two places one apart both say 54%, and only one of them has a 67% on its way. The core's own)
        auto now = std::make_unique<lb_xlist_t>();
        l.p.silent(false, [&, x = x, k = k](Core& c) { c.xList(x, k, now.get()); });
        for (int i = 0; i < 40; ++i) {
            bool there = false;
            msg([&, x = x, k = k] {
                const auto* w = m->list(x, k);
                there = w != nullptr && w->v.size() == now->o.n;
                for (int j = 0; there && j < now->o.n; ++j) there = w->v[j] == text(now->o.v[j]);
                if (there) to = w->v[2 * w->v.size() / 3];
            });
            if (there) break;
            l.go(90.0);
        }
        msg([&, x = x, k = k] { m->setText(x, k, to); });
        for (int i = 0; i < 20 && text(q[(size_t) k].val) != to; ++i) {   // (90 ms here; a busy machine takes longer)
            l.go(90.0);
            l.p.silent(false, [&, x = x](Core& c) { c.xRead(&x, 1, q.data()); });
        }
        ++seen;
        if (text(q[(size_t) k].val) != to) { ++off; std::printf("  %s (%d/%d/%d/%d.%d): %s, asked %s; it stood at %s, the window said %s\n", q[(size_t) k].name, x.kind, x.a, x.b, x.c, k, q[(size_t) k].val, to.toRawUTF8(), stood.toRawUTF8(), thought.toRawUTF8()); }
    }
    check(seen >= 8 && off == 0, "a value of the list, from between two (" + juce::String(off) + " of " + juce::String(seen) + " not)");
    l.go(700.0);
    same("after the hands");
    // the effect of a slot, by its list
    const auto slot = ad(3, 2, 1);
    bool there = false;
    l.until(1500.0, [&] { msg([&] { there = m->effects(slot) != nullptr && m->effects(slot)->v.size() > 3; }); return there; });
    if (! there) std::printf("(this core has no lb_x_fx_list yet: an effect picked by name not tried)\n");
    else {
        juce::String to, is;
        msg([&] { const int i = (m->effect(slot) + 3) % m->effects(slot)->v.size(); to = m->effects(slot)->v[i]; m->setEffect(slot, i); });
        l.go(400.0);
        msg([&] { is = m->val(ad(3 | 0x80, 2, 1), 0); });
        check(is == to, "an effect picked in its slot (" + is + " for " + to + ")");
        same("after another effect");
    }
    // numbers read
    using N = XModel::Num;
    struct T { const char* t; double v; N::Unit u; };
    for (const T& t : { T { "578 MS", 578, N::Ms }, T { "1.2 K", 1200, N::Hz }, T { "3.0KHZ", 3000, N::Hz }, T { "80HZ", 80, N::Hz }, T { "+3.5 DB", 3.5, N::Db },
                        T { "-12DB", -12, N::Db }, T { "1/4", 0.25, N::Note }, T { "1/8T", 0.125 * 2 / 3, N::Note }, T { "50%", 50, N::Percent }, T { "1,5 s", 1500, N::Ms },
                        T { "x2", 2, N::Times }, T { "-7", -7, N::None }, T { "0.80", 0.8, N::None } }) {
        const auto r = XModel::read(t.t);
        check(r.ok && r.unit == t.u && std::abs(r.v - t.v) < 1e-6, juce::String("read ") + t.t);
    }
    for (const char* t : { "", "SOFT", "909 B", "-", "OFF" }) check(! XModel::read(t).ok, juce::String("no number: ") + t);
    // a new FM-1's values
    check(l.until(9000.0, [&] { return l.p.starts() != nullptr; }), "a new FM-1's values are read");
    int un = 0, none = 0, n = 0;
    l.p.xTurn(ad(1, 64), 6, 3);          // (another kick: its own)
    l.go(700.0);
    msg([&] {
        for (auto& x : a) if (x.kind == 1) for (int k = 0; k < 4; ++k) if (m->state(x, k) != 3) { ++n; const auto s = m->startVal(x, k); none += s.isEmpty(); un += s != m->val(x, k); }
    });
    check(n > 20 && none == 0 && un <= 2, "a kick untouched is as on a new FM-1 (" + juce::String(un) + " of " + juce::String(n) + " not)");
    msg([&] { v.reset(); other.reset(); m.reset(); });
}

// ---- the pictures ----
void pictures()
{
    using parts::check;
    Live l;
    std::vector<P::PicAsk> ask;
    P::PicAsk hand;
    hand.ms = 700, hand.n = 300;
    std::map<uint64_t, std::shared_ptr<const P::Pic>> got;
    uint32_t s = 0;
    auto block = [&](int k) { auto b = std::make_shared<juce::MemoryBlock>(); l.p.silent(false, [&](Core& c) { b->setSize(c.kickSize()); c.kickRead(nullptr, 0, k, (uint8_t*) b->getData()); }); return b; };
    // the lowest and highest sample of each column, the test's own way; the hit falls in its block a little earlier or later from one time to another
    auto right = [&](const P::Pic& p, const juce::MemoryBlock& b, int ms, int n, int drum = -1) {
        const int f = ms * 441 / 10, most = 512;
        std::vector<float> lr((size_t) (f + most) * 2);
        l.p.silent(false, [&](Core& c) {
            if (drum < 0) c.kickRender((const uint8_t*) b.getData(), lr.data(), (uint32_t) (f + most));
            else c.drumRender(drum, (const uint8_t*) b.getData(), lr.data(), (uint32_t) (f + most)); });
        double best = 9.0, big = 0.0;
        for (int late = -most; late <= most; ++late) {
            double far = 0.0;
            for (int c = 0; c < n && far < best; ++c) {
                float lo = 9.0f, hi = -9.0f;
                for (int i = f * c / n; i < f * (c + 1) / n; ++i) {
                    const int at = i + late;
                    const float x = at < 0 ? 0.0f : 0.5f * (lr[(size_t) at * 2] + lr[(size_t) at * 2 + 1]);
                    lo = juce::jmin(lo, x), hi = juce::jmax(hi, x);
                }
                far = juce::jmax(far, (double) std::abs(p.c[(size_t) c * 5] - lo), (double) std::abs(p.c[(size_t) c * 5 + 1] - hi));
                big = juce::jmax(big, (double) hi);
            }
            best = juce::jmin(best, far);
        }
        if (best > 0.03) std::printf("  %f away at best, peak %f\n", best, big);
        return big > 0.05 && best < 0.03;
    };
    l.p.want = P::PcModel;
    l.go(300.0);
    for (int k = 0; k < 20; ++k) { P::PicAsk q; q.of = q.Memory, q.i = k, q.ms = 300, q.n = 40; ask.push_back(q); }
    ask.push_back(hand);
    l.p.picsWant(ask);
    int first = -1, rounds = 0;
    size_t early = 0;
    const double t = parts::nowMs();
    check(l.until(9000.0, [&] {
        if (l.p.picsIfNew(s, got)) {
            ++rounds;
            if (first < 0) first = got.count(hand.key()) ? 1 : 0, early = got.size();
        }
        return got.size() == 21;
    }), "twenty-one pictures (" + juce::String((int) got.size()) + ")");
    std::printf("21 pictures in %.0f ms\n", parts::nowMs() - t);
    check(first == 1, "the kick in hand first, though asked last");
    // (29 Dec 2026: drawn one after the other without a rest between two, each told as soon as it is there: how many looks that takes is the machine's; a
    // second with nothing, then the lot, is what must not be)
    const double took = parts::nowMs() - t;
    check((rounds >= 2 && early < 21) || took < 1000.0, "told as they are drawn, not all at the end (" + juce::String((int) early) + " first, " + juce::String(rounds) + " looks)");
    lb_model_t m {};
    uint32_t ms = 0;
    l.p.modelIfNew(ms, m);
    if (got.count(hand.key())) check(right(*got[hand.key()], *block(m.kslot - 1), hand.ms, hand.n), "the kick in hand as it sounds");
    for (int k : { 0, 7, 19 }) check(got.count(ask[(size_t) k].key()) && right(*got[ask[(size_t) k].key()], *block(k), 300, 40), "KICK " + juce::String(k + 1) + " as it sounds");
    l.go(1500.0);                        // (two of a new FM-1's kicks settle a second after its start)
    l.p.picsIfNew(s, got);
    l.go(1500.0);
    got.clear();
    check(! l.p.picsIfNew(s, got), "nothing drawn again while nothing changes");
    // turned: drawn again, right
    P::PicAsk one;
    one.of = one.Block, one.block = block(4), one.ms = 500, one.n = 200;
    P::PicAsk dr;
    dr.of = dr.Drum, dr.i = 1, dr.ms = 300, dr.n = 100;
    l.p.picsWant({ hand, one, dr });
    check(l.until(12000.0, [&] { l.p.picsIfNew(s, got); return got.count(one.key()) && got.count(dr.key()) && got.count(hand.key()); }), "a block's picture, a drum's");
    if (got.count(one.key())) check(right(*got[one.key()], *one.block, 500, 200), "a block as it sounds");
    auto drum = [&] { juce::MemoryBlock b; l.p.silent(false, [&](Core& c) { b.setSize(c.drumSize(), true); c.drumRead(0, -1, (uint8_t*) b.getData()); }); return b; };
    if (got.count(dr.key())) check(got[dr.key()]->peak > 0.01f && right(*got[dr.key()], drum(), 300, 100, 0), "the snare as it sounds");
    const auto sn = got[dr.key()];
    l.p.xTurn(ad(2, 11, 1), 1, 9);
    check(l.until(2000.0, [&] { l.p.picsIfNew(s, got); return got[dr.key()] != sn; }), "the snare turned: drawn again");
    const auto was = got[hand.key()];
    l.p.xTurn(ad(1, 64), 0, 9);
    check(l.until(2000.0, [&] { l.p.picsIfNew(s, got); return got[hand.key()] != was; }), "turned: drawn again");
    l.go(300.0);
    l.p.picsIfNew(s, got);
    check(got[hand.key()] != nullptr && right(*got[hand.key()], *block(m.kslot - 1), hand.ms, hand.n), "and right");
}
}

int parts::partServe(const juce::StringArray& args)
{
    const juce::String w = args[0];
    if (w.isEmpty() || w == "numbers") numbers();
    if (w.isEmpty() || w == "pieces") pieces();
    if (w.isEmpty() || w == "orders") orders();
    if (w.isEmpty() || w == "model") model();
    if (w.isEmpty() || w == "pictures") pictures();
    return 0;
}
