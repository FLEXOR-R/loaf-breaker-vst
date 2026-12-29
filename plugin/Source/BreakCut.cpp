// BreakCut.h says what this is
#include "BreakCut.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <initializer_list>
#include <numeric>

namespace breakcut
{
namespace
{
constexpr double PI = 3.14159265358979323846;
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    double operator()(double x) { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
    static Biquad pass(double f, double rate, bool high, double q = 0.70710678)
    {
        const double w = 2.0 * PI * std::min(f, 0.45 * rate) / rate, c = std::cos(w), al = std::sin(w) / (2.0 * q), a0 = 1.0 + al;
        Biquad b;
        b.b0 = b.b2 = (high ? 1.0 + c : 1.0 - c) / 2.0 / a0;
        b.b1 = (high ? -(1.0 + c) : 1.0 - c) / a0;
        b.a1 = -2.0 * c / a0, b.a2 = (1.0 - al) / a0;
        return b;
    }
};

struct Hit { double t = 0.0; float w = 0.0f, low = 0.0f, mid = 0.0f, high = 0.0f; };   // an attack: when, how strong, and in which part of the sound

// the sound in hops of about 3 ms: how much each of four bands grows, a number a hop
struct Hops
{
    double dt = 0.0;
    int n = 0;
    std::vector<float> d[4], all;        // under 130 Hz (kicks), 180 to 900 (a snare's body), 1.5 to 5 kHz (its noise), over 6.5 kHz (hats)
};
bool given(const std::atomic<bool>* s) { return s != nullptr && s->load(); }

bool hopsOf(const float* x, size_t n, double rate, Hops& o, const std::atomic<bool>* stop)
{
    const int hop = std::max(16, (int) std::lround(rate / 344.53));
    o.n = (int) (n / (size_t) hop);
    o.dt = hop / rate;
    Biquad f[4][2] = { { Biquad::pass(130, rate, false), Biquad::pass(130, rate, false) }, { Biquad::pass(180, rate, true), Biquad::pass(900, rate, false) },
                       { Biquad::pass(1500, rate, true), Biquad::pass(5000, rate, false) }, { Biquad::pass(6500, rate, true), Biquad::pass(6500, rate, true) } };
    std::vector<float> e[4];
    for (auto& v : e) v.resize((size_t) o.n);
    for (int k = 0; k < o.n; ++k) {
        if ((k & 1023) == 0 && given(stop)) return false;
        const float* p = x + (size_t) k * (size_t) hop;
        double s[4] {};
        for (int i = 0; i < hop; ++i)
            for (int b = 0; b < 4; ++b) { const double y = f[b][1](f[b][0](p[i])); s[b] += y * y; }
        for (int b = 0; b < 4; ++b) e[b][(size_t) k] = (float) (s[b] / hop);
    }
    // each band against its own loud moments, falling back slowly (a bass's waves are not hits), then how much it grows in two hops
    static constexpr float WEIGHT[4] = { 1.0f, 0.8f, 0.8f, 0.5f };
    const float fall = (float) std::exp(-o.dt / 0.03);
    double whole = 0.0;
    float loud[4];
    for (int b = 0; b < 4; ++b) {
        auto v = e[b];
        const auto at = (size_t) ((double) v.size() * 0.97);
        if (v.empty()) { loud[b] = 0.0f; continue; }
        std::nth_element(v.begin(), v.begin() + (long) at, v.end());
        loud[b] = v[at];
        whole = std::max(whole, (double) loud[b]);
    }
    o.all.assign((size_t) o.n, 0.0f);
    for (int b = 0; b < 4; ++b) {
        auto& d = o.d[b];
        d.assign((size_t) o.n, 0.0f);
        const float ref = std::max(loud[b], (float) (whole * 1.0e-3)) * 0.01f + 1.0e-12f;   // (a band with next to nothing in it says nothing)
        float env = 0.0f, l1 = 0.0f, l2 = 0.0f;
        for (int k = 0; k < o.n; ++k) {
            env = std::max(e[b][(size_t) k], env * fall);
            const float l = std::log10(1.0f + env / ref);
            d[(size_t) k] = std::max(0.0f, l - std::min(l1, l2)) * WEIGHT[b];
            l2 = l1, l1 = l;
            o.all[(size_t) k] += d[(size_t) k];
        }
    }
    return true;
}

// where the sound near hop time `t` really starts: back from its peak to where it leaves what was there before
double attack(const float* x, size_t n, double rate, double t, double before, double after)
{
    const int blk = std::max(4, (int) std::lround(rate / 5512.0));   // (0.18 ms)
    const auto lo = (long) std::floor((t - before - 0.008) * rate / blk), hi = (long) std::ceil((t + after) * rate / blk);
    const long end = (long) (n / (size_t) blk);
    std::vector<float> a;
    for (long k = lo; k < hi; ++k) {
        float m = 0.0f;
        if (k >= 0 && k < end) for (int i = 0; i < blk; ++i) m = std::max(m, std::abs(x[(size_t) k * (size_t) blk + (size_t) i]));
        a.push_back(m);
    }
    const auto from = (size_t) std::lround(0.008 * rate / blk);
    if (a.size() < from + 4) return t;
    float base = 0.0f, top = 0.0f;
    for (size_t k = 0; k < from; ++k) base = std::max(base, a[k]);
    size_t at = from;
    for (size_t k = from; k < a.size(); ++k) if (a[k] > top) top = a[k], at = k;
    if (top < base * 1.25f) {            // (over something as loud: where it grows the most)
        float best = 0.0f;
        for (size_t k = from; k + 1 < a.size(); ++k) if (a[k + 1] - a[k - 1] > best) best = a[k + 1] - a[k - 1], at = k;
        return std::max(0.0, (double) (lo + (long) at) * blk / rate);
    }
    const float th = base + 0.12f * (top - base);
    size_t k = from;
    while (k < at && a[k] < th) ++k;
    const size_t s0 = (size_t) std::max(0L, (lo + (long) k - 1) * blk);
    size_t s = s0;                       // (to the sample)
    while (s + 1 < n && s < s0 + 3 * (size_t) blk && std::abs(x[s]) < th) ++s;
    return (double) s / rate;
}

std::vector<Hit> hitsOf(const float* x, size_t n, double rate, const Hops& h, const std::atomic<bool>* stop)
{
    std::vector<Hit> v;
    if (h.n < 8) return v;
    auto s = h.all;
    const auto p99 = (size_t) ((double) s.size() * 0.99);
    std::nth_element(s.begin(), s.begin() + (long) p99, s.end());
    const float th = 0.12f * std::max(s[p99], 0.25f * *std::max_element(h.all.begin(), h.all.end()));
    const int near = std::max(2, (int) std::lround(0.020 / h.dt));
    for (int k = 0; k < h.n; ++k) {
        const float o = h.all[(size_t) k];
        if (o <= th) continue;
        bool top = true;
        for (int j = std::max(0, k - near); top && j <= std::min(h.n - 1, k + near); ++j) top = h.all[(size_t) j] < o || (h.all[(size_t) j] <= o && j >= k);
        if (! top) continue;
        if (given(stop)) return {};
        Hit q;
        q.w = o;
        for (int j = std::max(0, k - 2); j <= std::min(h.n - 1, k + 3); ++j)
            q.low = std::max(q.low, h.d[0][(size_t) j]), q.mid = std::max(q.mid, 0.5f * (h.d[1][(size_t) j] + h.d[2][(size_t) j])), q.high = std::max(q.high, h.d[3][(size_t) j]);
        q.t = attack(x, n, rate, k * h.dt, 0.006, 0.012);
        v.push_back(q);
    }
    return v;
}

double angle(const std::vector<Hit>& v, size_t a, size_t b, double period, double& strength)   // how well hits fall every `period`: 0..1, and where
{
    std::complex<double> z;
    double w = 0.0;
    for (size_t i = a; i < b; ++i) { z += (double) v[i].w * std::polar(1.0, 2.0 * PI * std::fmod(v[i].t / period, 1.0)); w += v[i].w; }
    strength = w > 0.0 ? std::abs(z) / w : 0.0;
    const double p = std::arg(z) / (2.0 * PI) * period;
    return p < 0.0 ? p + period : p;
}
struct Fall { double c16, c8, c4; double sum() const { return c16 + 0.8 * c8 + 0.5 * c4; } };
Fall falls(const std::vector<Hit>& v, size_t a, size_t b, double beat)
{
    Fall f {};
    angle(v, a, b, beat / 4.0, f.c16), angle(v, a, b, beat / 2.0, f.c8), angle(v, a, b, beat, f.c4);
    return f;
}

double alike(const Hops& h, int from, int to, double lag)   // the sound of a moment against that `lag` later, -1..1
{
    const double k = lag / h.dt;
    const int i0 = (int) k;
    const auto fr = (float) (k - i0);
    double ab = 0, aa = 0, bb = 0;
    auto soft = [&](const std::vector<float>& d, int i) { auto g = [&](int j) { return j >= 0 && j < h.n ? d[(size_t) j] : 0.0f; };
        return g(i - 2) + 2.0f * g(i - 1) + 3.0f * g(i) + 2.0f * g(i + 1) + g(i + 2); };
    for (auto& d : h.d) {
        double m = 0;
        for (int i = from; i < to; ++i) m += d[(size_t) i];
        m = 9.0 * m / std::max(1, to - from);
        for (int i = from; i + i0 + 1 < to; ++i) {
            const double a = soft(d, i) - m, b = (1.0f - fr) * soft(d, i + i0) + fr * soft(d, i + i0 + 1) - m;
            ab += a * b, aa += a * a, bb += b * b;
        }
    }
    return aa > 0 && bb > 0 ? ab / std::sqrt(aa * bb) : 0.0;
}

double fold(double bpm)                  // as a hardcore producer counts it
{
    while (bpm > 0.0 && bpm < HEARD_LOW) bpm *= 2.0;
    while (bpm >= 2.0 * HEARD_LOW) bpm /= 2.0;
    return bpm;
}

struct Line { double at = 0.0, beat = 0.0, off = 0.0, unsure = 0.0; int used = 0; };   // the grid through the hits: hit = at + k * beat / 4
Line lineOf(const std::vector<Hit>& v, size_t a, size_t b, double at, double beat, double reach)
{
    Line l { at, beat, 0.0, 1.0, 0 };
    for (int go = 0; go < 6; ++go) {
        double sw = 0, sk = 0, st = 0, skk = 0, skt = 0, sr = 0;
        const double g = l.beat / 4.0, mid = 0.5 * (v[a].t + v[b - 1].t);
        const double k0 = std::round((mid - l.at) / g);
        int used = 0;
        for (size_t i = a; i < b; ++i) {
            const double k = std::round((v[i].t - l.at) / g), r = v[i].t - l.at - k * g;
            if (std::abs(r) > reach) continue;
            const double q = r / (0.35 * reach);
            const double w = v[i].w * (((long) k & 1) != 0 ? 0.15 : 1.0) / (1.0 + q * q);   // (those between two 8ths may swing)
            const double kk = k - k0;
            sw += w, sk += w * kk, st += w * v[i].t, skk += w * kk * kk, skt += w * kk * v[i].t, sr += w * r * r;
            ++used;
        }
        const double den = sw * skk - sk * sk;
        if (used < 3 || den <= 1.0e-12) return l;
        const double slope = (sw * skt - sk * st) / den, at0 = (st - slope * sk) / sw;
        if (std::abs(slope * 4.0 / beat - 1.0) > 0.02) return l;
        l.beat = 4.0 * slope, l.at = at0 - k0 * slope;
        l.off = std::sqrt(sr / sw), l.used = used;
        l.unsure = std::max(l.off, 5.0e-5) / std::sqrt(den / sw / sw * used) / slope;   // (of the tempo, a share of it)
        reach = std::max(0.004, std::min(reach, 4.0 * l.off));
    }
    return l;
}
}

int barsFrom(size_t n, double rate, double bpm, double start)
{
    const double bar = 240.0 / bpm;
    return std::max(0, (int) std::floor(((double) n / rate - start) / bar + 1.0 / 16.0 + 1.0e-6));
}

double attackNear(const float* x, size_t n, double rate, double at, double reach)
{
    const auto a = (long) ((at - reach - 0.05) * rate), b = (long) ((at + reach + 0.05) * rate);
    const size_t lo = (size_t) std::max(0L, a), hi = std::min(n, (size_t) std::max(0L, b));
    if (hi <= lo + 64) return at;
    Hops h;
    if (! hopsOf(x + lo, hi - lo, rate, h, nullptr)) return at;
    double best = at, far = reach;
    for (auto& q : hitsOf(x + lo, hi - lo, rate, h, nullptr)) {
        const double t = q.t + (double) lo / rate;
        if (std::abs(t - at) <= far) far = std::abs(t - at), best = t;
    }
    return best;
}

Guess guess(const float* x, size_t n, double rate, double hint, const std::atomic<bool>* stop)
{
    Guess g;
    float peak = 0.0f;
    for (size_t i = 0; i < n; ++i) peak = std::max(peak, std::abs(x[i]));
    if (n < 64 || peak < 3.0e-4f) return g;                        // (under -70 dB: nothing)
    const double length = (double) n / rate;
    Hops h;
    if (! hopsOf(x, n, rate, h, stop)) return g;
    const auto hits = hitsOf(x, n, rate, h, stop);
    if (given(stop)) return g;
    float big = 0.0f;
    for (auto& q : hits) big = std::max(big, q.w);
    int strong = 0;
    for (auto& q : hits) strong += q.w > 0.3f * big ? 1 : 0;
    auto rms = [&](double a, double b) {
        const auto i0 = (size_t) std::clamp(a * rate, 0.0, (double) n), i1 = (size_t) std::clamp(b * rate, 0.0, (double) n);
        double s = 0.0;
        for (size_t i = i0; i < i1; ++i) s += (double) x[i] * x[i];
        return i1 > i0 ? std::sqrt(s / (double) (i1 - i0)) : 0.0;
    };
    const double level = rms(0.0, length);
    if (hits.size() < 3 || (strong < 3 && (length < 0.7 || rms(length * 0.7, length) < 0.06 * level))) {   // (it rings and dies)
        g.what = Guess::OneHit;
        g.start = hits.empty() ? 0.0 : hits.front().t;
        return g;
    }
    // cut by a hand as a loop: a hit on its first sample, sound up to its last
    const bool edges = hits.front().t < 0.012 && rms(length - 0.03 * std::min(length, 4.0), length) > 0.02 * level;

    // the busiest moments: 40 seconds are enough to hear a tempo, 10 to begin with
    auto busiest = [&](size_t a0, size_t b0, double span) {
        size_t a = a0, ba = a0, bb = b0;
        double sum = 0, best = -1;
        if (hits[b0 - 1].t - hits[a0].t <= span) return std::pair<size_t, size_t> { a0, b0 };
        for (size_t b = a0; b < b0; ++b) {
            sum += hits[b].w;
            while (hits[b].t - hits[a].t > span) sum -= hits[a++].w;
            if (sum > best) best = sum, ba = a, bb = b + 1;
        }
        return std::pair<size_t, size_t> { ba, bb };
    };
    const auto wide = busiest(0, hits.size(), 40.0), first = busiest(wide.first, wide.second, 10.0);
    const double span = std::max(0.2, hits[first.second - 1].t - hits[first.first].t);

    // every tempo from 120 to 240 tried: do the hits fall on its 16ths, its 8ths, its beats?
    struct Try { double bpm, score; bool len; };
    std::vector<Try> tries;
    const double step = std::exp(std::log(2.0) / std::ceil(std::log(2.0) / std::min(0.004, 0.08 / (span * 16.0))));
    std::vector<double> bpms, fall;
    for (double b = HEARD_LOW / step; b < 2.0 * HEARD_LOW * step * 1.0001; b *= step) bpms.push_back(b), fall.push_back(falls(hits, first.first, first.second, 60.0 / b).sum());
    for (size_t i = 1; i + 1 < bpms.size(); ++i) if (fall[i] >= fall[i - 1] && fall[i] > fall[i + 1]) tries.push_back({ bpms[i], fall[i], false });
    std::sort(tries.begin(), tries.end(), [](const Try& a, const Try& b) { return a.score > b.score; });
    if (tries.size() > 10) tries.resize(10);
    // on 40 seconds each of them more finely
    for (auto& t : tries) {
        for (double s = 10.0; s <= 40.0; s *= 2.0) {
            const auto r = busiest(wide.first, wide.second, s);
            const double sp = std::max(0.2, hits[r.second - 1].t - hits[r.first].t), d = 0.02 / (sp * 16.0);
            double best = -1.0, at = t.bpm;
            for (int k = -14; k <= 14; ++k) { const double b = t.bpm * (1.0 + k * d), f = falls(hits, r.first, r.second, 60.0 / b).sum(); if (f > best) best = f, at = b; }
            t.bpm = at, t.score = best;
            if (s >= hits[wide.second - 1].t - hits[wide.first].t) break;
        }
    }
    // a file that is a loop: 1, 2, 4, 8 or 16 bars long to the sample
    for (int b = 1; b <= 16; b *= 2)
        if (const double q = 240.0 * b / length; q >= HEARD_LOW * 0.999 && q < 2.0 * HEARD_LOW)
            tries.push_back({ q, falls(hits, wide.first, wide.second, 60.0 / q).sum(), true });
    const int h0 = std::max(0, (int) (hits[wide.first].t / h.dt) - 4), h1 = std::min(h.n, (int) (hits[wide.second - 1].t / h.dt) + 40);
    const double said = hint > 0.0 ? fold(hint) : 0.0;
    for (auto& t : tries) {
        const double beat = 60.0 / t.bpm, there = (h1 - h0) * h.dt;
        double sim = 0.0, w = 0.0;
        for (double k : { 1.0, 2.0, 4.0, 8.0 }) if (k * beat < 0.66 * there) { const double q = k >= 4.0 ? 1.0 : 0.4; sim += q * alike(h, h0, h1, k * beat); w += q; }
        const double o = std::log2(t.bpm / 165.0) / 0.5;
        t.score += (w > 0.0 ? 0.9 * sim / w : 0.0) - 0.12 * o * o;
        if (t.len) t.score += edges ? 1.1 : 0.15;
        if (said > 0.0 && std::abs(t.bpm / said - 1.0) < 0.012) t.score += 0.8;
        if (given(stop)) return g;
    }
    std::sort(tries.begin(), tries.end(), [](const Try& a, const Try& b) { return a.score > b.score; });
    if (tries.empty()) {                 // (29 Dec 2026: three hits in a tenth of a second, less than a second in all: the slower the better, and no length that says a tempo)
        g.what = Guess::TooShort, g.bars = 1;
        g.start = hits.front().t;
        return g;
    }
    const Try best = tries.front();
    double next = 0.0;
    for (auto& t : tries) if (std::abs(t.bpm / best.bpm - 1.0) > 0.03) { next = t.score; break; }

    // the grid through the hits, to a fraction of a millisecond; then what the file's length, its name and a round number say, where they agree with it
    double beat = 60.0 / best.bpm, c = 0.0;
    double at = angle(hits, wide.first, wide.second, beat / 2.0, c);
    if (const auto f = falls(hits, wide.first, wide.second, beat); f.c8 < 0.25 && f.c16 > f.c8) at = angle(hits, wide.first, wide.second, beat / 4.0, c);
    Line l = lineOf(hits, wide.first, wide.second, at, beat, std::min(0.018, beat / 14.0));
    const double fit = 60.0 / l.beat, slack = std::max(3.0e-4, 4.0 * l.unsure);
    auto settle = [&](double bpm) {       // (that tempo instead: the grid turned about the middle of what was heard)
        const double mid = 0.5 * (hits[wide.first].t + hits[wide.second - 1].t), was = l.beat / 4.0, now = 15.0 / bpm;
        const double k = std::round((mid - l.at) / was);
        l.at += k * was - k * now;
        l.beat = 60.0 / bpm;
    };
    double bpm = fit;
    auto fallsAt = [&](double b) { return falls(hits, wide.first, wide.second, 60.0 / b).sum(); };
    if (const double whole = std::round(length * fit / 240.0); whole > 0.5) {
        // (a drummer's hits lie about the grid, and the file's length is told truer than they are, where they don't deny it; a machine's are the grid)
        const double q = 240.0 * whole / length, off = std::abs(fit / q - 1.0), f = fallsAt(fit);
        const bool even = whole < 1.5 || ((long) whole & 1) == 0, loose = l.off > 0.0005;
        g.trimmed = even && (edges ? off < slack || (loose && off < 0.03 && fallsAt(q) > (0.7 + 0.27 * std::clamp(f - 0.6, 0.0, 1.0)) * f) : off < std::min(slack, 0.0015));
        if (g.trimmed) bpm = q;
    }
    if (g.trimmed) {}
    else if (said > 0.0 && std::abs(fit / said - 1.0) < std::max(slack, 0.004)) bpm = said;
    if (const double r = std::round(bpm); ! (g.trimmed && std::abs(r / bpm - 1.0) * length > 0.0015) && std::abs(r / bpm - 1.0) < (l.off > 0.0005 ? 1.2e-3 : std::min(3.0 * l.unsure, 2.0e-4))) bpm = r;
    if (bpm > 239.8) bpm *= 0.5, l.beat *= 2.0;   // (120 is 240 too: the slower, but with a kick on every beat: below)
    settle(bpm);

    // bar 1: a kick on 1, a snare on 5 and 13 (its 16ths counted from 1), and where a hand would have cut it
    const double g16 = l.beat / 4.0;
    double sh[3][16] {}, all[16] {}, tot[3] {};
    const long k0 = (long) std::round((hits[wide.first].t - l.at) / g16);
    for (size_t i = wide.first; i < wide.second; ++i) {
        const double k = std::round((hits[i].t - l.at) / g16);
        if (std::abs(hits[i].t - l.at - k * g16) > 0.3 * g16) continue;
        const auto p = (size_t) ((((long) k - k0) % 16 + 16) % 16);
        const float b[3] = { hits[i].low, hits[i].mid, hits[i].high };
        for (int q = 0; q < 3; ++q) sh[q][p] += b[q], tot[q] += b[q];
        all[p] += hits[i].w;
    }
    for (int q = 0; q < 3; ++q) for (auto& v : sh[q]) v = tot[q] > 0.0 ? 16.0 * v / tot[q] : 0.0;   // (1 the same on every 16th)
    const long slot0 = (long) std::round((0.0 - l.at) / g16) - k0;      // (where the file begins)
    const bool onGrid = std::abs(l.at + (double) (slot0 + k0) * g16) < 0.012;
    long firstHit = 0;                                                  // (the first hit that counts)
    for (auto& q : hits) if (q.w > 0.35f * big) { firstHit = (long) std::round((q.t - l.at) / g16) - k0; break; }
    double top = -1.0e9;
    int one = 0;
    for (int p = 0; p < 16; ++p) {
        auto L = [&](int k) { return sh[0][(p + k) & 15]; };
        auto S = [&](int k) { return sh[1][(p + k) & 15]; };
        double s = L(0) + 0.35 * L(8) + 0.25 * L(2) + 0.25 * L(10) - 0.6 * L(4) - 0.6 * L(12) + 0.8 * S(4) + 0.8 * S(12) - 0.6 * S(0) - 0.4 * S(8);
        if (((slot0 - p) & 15) == 0 && onGrid) s += g.trimmed ? 6.0 : 0.5;
        if (((firstHit - p) & 15) == 0) s += 3.0;
        if (s > top) top = s, one = p;
    }
    // its first bar: the one that the first hit is in, or the next when that one has but a pick-up in it
    double t0 = l.at + (double) (k0 + one) * g16;
    const double bar = 4.0 * l.beat, t1 = l.at + (double) (k0 + firstHit) * g16;
    t0 -= std::ceil((t0 - t1) / bar - 1.0e-6) * bar;                    // (at or before the first hit)
    if (t1 - t0 > 1.01 * l.beat || t0 < -0.35 * g16) t0 += bar;
    int there = barsFrom(n, rate, bpm, std::max(0.0, t0));
    if (there < 1 && t0 - bar > -0.35 * g16) t0 -= bar, there = barsFrom(n, rate, bpm, std::max(0.0, t0));
    g.what = Guess::Found;
    if (length > 45.0 && there > 8) {     // a song: the two bars with the most going on
        std::vector<double> busy((size_t) there, 0.0);
        for (auto& q : hits) if (const double k = (q.t + 0.01 - t0) / bar; k >= 0.0 && k < there) busy[(size_t) k] += q.low + q.mid + q.high;
        double most = -1.0;
        size_t sel = 0;
        for (size_t k = 0; k + 2 <= busy.size(); k += 2) if (const double s = busy[k] + busy[k + 1]; s > most * 1.03) most = s, sel = k;
        t0 += (double) sel * bar;
        g.what = Guess::Long;
        there -= (int) sel;
    }
    // a drummer who moves: the bars taken by themselves
    {
        size_t a = 0, b = 0;
        const double lo = t0 - 0.02, hi = t0 + std::min(2, std::max(1, there)) * bar + 0.02;
        while (a < hits.size() && hits[a].t < lo) ++a;
        for (b = a; b < hits.size() && hits[b].t <= hi;) ++b;
        if (b > a + 7 && ! g.trimmed) {
            const Line m = lineOf(hits, a, b, t0, l.beat, 0.022);
            const double off = std::abs(m.beat / l.beat - 1.0);
            if (m.used >= 7 && off > 0.0025 && off > 5.0 * m.unsure && m.off < 0.7 * l.off) {
                bpm = 60.0 / m.beat, t0 = m.at;
                if (g.what == Guess::Found) g.what = Guess::Moves;
            }
        }
    }
    // (its first hit whole: a drummer's comes a little before or after the beat they all lie about)
    if (const Hit* by = nullptr; ! g.trimmed) {
        for (auto& q : hits) if (std::abs(q.t - t0) < std::min(0.016, 0.25 * g16) && (by == nullptr || q.w > by->w)) by = &q;
        if (by != nullptr && by->w > 0.25f * big) t0 = by->t;
    }
    if (g.trimmed && g.what != Guess::Long && (edges || (onGrid && ((slot0 - one) & 15) == 0))) t0 = 0.0;
    else {                                // (its attack whole, when it comes a little before the grid)
        for (auto& q : hits) if (q.t < t0 && t0 - q.t < 0.008 && q.w > 0.2f * big) { t0 = q.t; break; }
    }
    g.start = std::max(0.0, t0);
    g.bpm = std::round(bpm * 100.0) / 100.0;
    auto kicks = [&](std::initializer_list<int> at4) { for (int k : at4) if (sh[0][(one + k) & 15] <= 0.6) return false; return true; };
    // twice as fast after all: a kick on every beat of it (250, not 125)
    if (g.bpm * 2.0 < HEARD_HIGH && kicks({ 0, 2, 6, 8, 10, 14 })) g.bpm *= 2.0;
    there = barsFrom(n, rate, g.bpm, g.start);
    g.barsThere = there;
    if (there < 1) { g.what = Guess::TooShort; g.bars = 1; return g; }
    g.bars = std::min(2, there);
    const auto f = falls(hits, wide.first, wide.second, l.beat);
    const double clean = std::clamp((f.c16 + f.c8 - 0.35) / 0.9, 0.0, 1.0), apart = std::clamp((best.score - next) / 0.5, 0.0, 1.0);
    // (a hum or a noise has a length too: only hits that fall where they should make it sure)
    g.sure = std::min(1.0f, (float) strong / 6.0f) * (float) std::clamp(0.55 * clean + 0.45 * apart * std::min(1.0, 3.0 * clean) + (g.trimmed ? std::min(0.25, 2.0 * clean) : 0.0) + (said > 0.0 && std::abs(g.bpm / said - 1.0) < 0.01 ? 0.3 : 0.0), 0.0, 1.0);
    if (g.sure < 0.35f && g.what == Guess::Found) g.what = Guess::Unsure;
    return g;
}

// ---- cut and levelled as prep_breaks.py does ----
namespace
{
std::vector<float> weighted(const float* x, size_t n, double rate)   // (BS.1770's K weighting at any rate)
{
    Biquad s, p;
    {
        const double A = std::pow(10.0, 3.99984385397 / 40.0), w = 2.0 * PI * 1681.97445095 / rate, c = std::cos(w), al = std::sin(w) / (2.0 * 0.7071752369554193), q = 2.0 * std::sqrt(A) * al;
        const double a0 = (A + 1) - (A - 1) * c + q;
        s.b0 = A * ((A + 1) + (A - 1) * c + q) / a0, s.b1 = -2 * A * ((A - 1) + (A + 1) * c) / a0, s.b2 = A * ((A + 1) + (A - 1) * c - q) / a0;
        s.a1 = 2 * ((A - 1) - (A + 1) * c) / a0, s.a2 = ((A + 1) - (A - 1) * c - q) / a0;
    }
    p = Biquad::pass(38.13547087613982, rate, true, 0.5003270373253953);
    std::vector<float> y(n);
    for (size_t i = 0; i < n; ++i) y[i] = (float) p(s(x[i]));
    return y;
}

std::vector<float> limited(const std::vector<float>& x, double g, double rate, float ceiling)   // 2 ms ahead, 40 ms back, never over the ceiling
{
    const size_t n = x.size(), la = std::max<size_t>(1, (size_t) (rate * 0.002));
    std::vector<float> want(n), held(n), out(n);
    std::vector<size_t> q(n);
    for (size_t i = 0; i < n; ++i) { const float v = std::abs((float) (x[i] * g)); want[i] = v > ceiling ? ceiling / v : 1.0f; }
    size_t h = 0, e = 0;
    for (size_t i = n; i-- > 0;) {
        while (e > h && want[q[e - 1]] >= want[i]) --e;
        q[e++] = i;
        while (q[h] > i + la - 1) ++h;
        held[i] = want[q[h]];
    }
    const double rel = 1.0 - std::exp(-1.0 / (rate * 0.04));
    double env = 1.0, acc = (double) la;
    for (size_t i = 0; i < n; ++i) { env = held[i] < env ? held[i] : env + (1.0 - env) * rel; held[i] = (float) env; }
    for (size_t i = 0; i < n; ++i) {
        acc += held[i] - (i >= la ? held[i - la] : 1.0f);
        out[i] = (float) (x[i] * g * std::min(acc / (double) la, (double) want[i]));
    }
    return out;
}
}

double loudness(const float* x, size_t n, double rate)
{
    const auto y = weighted(x, n, rate);
    const size_t len = std::max<size_t>(1, (size_t) (rate * 0.4)), hop = std::max<size_t>(1, (size_t) (rate * 0.1));
    std::vector<double> z;
    for (size_t i = 0; i == 0 || i + len <= n; i += hop) {
        const size_t m = std::min(len, n - i);
        double s = 0.0;
        for (size_t k = 0; k < m; ++k) s += (double) y[i + k] * y[i + k];
        z.push_back(s / (double) std::max<size_t>(1, m));
    }
    auto lk = [](double e) { return -0.691 + 10.0 * std::log10(std::max(1.0e-12, e)); };
    auto mean = [&](double over) { double s = 0.0; int k = 0; for (double e : z) if (lk(e) > over) s += e, ++k; return k > 0 ? s / k : -1.0; };
    double m = mean(-70.0);
    if (m < 0.0) return lk(std::accumulate(z.begin(), z.end(), 0.0) / (double) z.size());
    const double r = mean(lk(m) - 10.0);
    return lk(r < 0.0 ? m : r);
}

std::vector<int16_t> cut(const float* x, size_t n, double rate, double bpm, double start, int bars, const std::atomic<bool>* stop)
{
    if (! (bpm >= BPM_LOW && bpm <= BPM_HIGH) || bars < 1 || bars > 2 || n < 64 || rate < 1000.0) return {};
    const auto len = (size_t) std::llround(bars * 240.0 / bpm * RATE);
    if (len > (size_t) MAX_LEN) return {};
    // the bars at 44.1 kHz: a windowed sinc, 16 crossings a side, its top at the lower of the two rates'
    const double from = start * rate, ratio = rate / RATE, low = std::min(1.0, 1.0 / ratio), whole = std::round(from);
    std::vector<float> y(len, 0.0f);
    if (std::abs(ratio - 1.0) < 1.0e-12) {                   // (nothing to work out: its samples as they are)
        for (size_t i = 0; i < len; ++i) if (const auto k = (int64_t) whole + (int64_t) i; k >= 0 && k < (int64_t) n) y[i] = x[k];
    } else {
        constexpr int HALF = 16, FINE = 512;
        std::vector<float> w((size_t) (HALF * FINE + 2));
        for (size_t i = 0; i < w.size(); ++i) {
            const double d = (double) i / FINE;
            w[i] = (float) (d >= HALF ? 0.0 : (i == 0 ? 1.0 : std::sin(PI * d) / (PI * d)) * (0.5 + 0.5 * std::cos(PI * d / HALF)));
        }
        const int reach = (int) std::ceil(HALF / low);
        for (size_t i = 0; i < len; ++i) {
            if ((i & 16383) == 0 && given(stop)) return {};
            const double t = from + (double) i * ratio;
            const auto mid = (int64_t) std::floor(t);
            double a = 0.0, s = 0.0;
            for (int64_t k = mid - reach; k <= mid + reach + 1; ++k) {
                const double d = std::abs(t - (double) k) * low * FINE;
                const auto j = (size_t) d;
                if (j + 1 >= w.size()) continue;
                const double c = w[j] + (d - (double) j) * (w[j + 1] - w[j]);
                s += c;
                if (k >= 0 && k < (int64_t) n) a += c * x[k];
            }
            y[i] = (float) (s > 1.0e-9 ? a / s : 0.0);
        }
    }
    float peak = 0.0f;
    for (float v : y) peak = std::max(peak, std::abs(v));
    if (peak < 1.0e-5f) return {};
    double g = std::pow(10.0, (-12.0 - loudness(y.data(), len, RATE)) / 20.0);
    std::vector<float> o;
    for (int k = 0; k < 6; ++k) {
        if (given(stop)) return {};
        o = limited(y, g, RATE, 0.98f);
        const double err = -12.0 - loudness(o.data(), len, RATE);
        if (std::abs(err) < 0.1) break;
        g = std::min(g * std::pow(10.0, err / 20.0), 1.0e4);
    }
    std::vector<int16_t> r(len);
    for (size_t i = 0; i < len; ++i) r[i] = (int16_t) std::clamp((int) std::lround(o[i] * 32767.0f), -32768, 32767);
    return r;
}

// ---- the names ----
double bpmOfName(const std::string& s)
{
    auto letter = [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); };
    double found = 0.0;
    int rank = 0;
    for (size_t i = 0; i < s.size();) {
        if (s[i] < '0' || s[i] > '9') { ++i; continue; }
        size_t j = i;
        while (j < s.size() && s[j] >= '0' && s[j] <= '9') ++j;
        const size_t w = j - i;
        double v = w <= 3 ? std::atof(s.substr(i, w).c_str()) : 0.0;
        if (w <= 3 && j + 1 < s.size() && s[j] == '.' && s[j + 1] >= '0' && s[j + 1] <= '9') {
            size_t e = j + 1;
            while (e < s.size() && s[e] >= '0' && s[e] <= '9') ++e;
            if (e - j <= 3) v = std::strtod((s.substr(i, w) + "." + s.substr(j + 1, e - j - 1)).c_str(), nullptr), j = e;
        }
        size_t k = j;
        while (k < s.size() && (s[k] == ' ' || s[k] == '_' || s[k] == '-')) ++k;
        std::string after;
        for (size_t q = k; q < s.size() && after.size() < 3; ++q) after += (char) (s[q] | 32);
        const bool alone = (i == 0 || ! letter(s[i - 1])) && (j == s.size() || ! letter(s[j]));
        const int r = after == "bpm" ? 2 : alone && w >= 2 ? 1 : 0;
        if (v >= 60.0 && v <= 300.0 && r > 0 && r >= rank) found = v, rank = r;
        i = j;
    }
    return found;
}

std::string cleaned(const std::string& t)
{
    std::string o;
    for (char c : t) {
        c = c >= 'a' && c <= 'z' ? (char) (c - 32) : c;
        if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '+' || c == '&') o += c;
        else if (! o.empty() && o.back() != ' ') o += ' ';
        if (o.size() >= 12) break;
    }
    while (! o.empty() && o.back() == ' ') o.pop_back();
    return o;
}

std::string nameOf(const std::string& stem, double bpm)
{
    // its words without its tempo's: the first that fit, run together ("Amen Brother 136bpm" -> AMENBRO 136)
    std::string t, w;
    const double said = bpmOfName(stem);
    auto end = [&] {
        std::string low;
        for (char c : w) low += (char) (c | 32);
        const bool num = ! w.empty() && w.find_first_not_of("0123456789") == std::string::npos;
        const size_t b = low.find("bpm");
        if (b != std::string::npos && w.find_first_not_of("0123456789") == b) w.clear();   // ("175bpm", "bpm")
        else if (num && said > 0.0 && std::abs(std::atof(w.c_str()) - std::floor(said)) < 0.5) w.clear();
        t += w;
        w.clear();
    };
    for (size_t i = 0; i < stem.size(); ++i) {
        const char c = stem[i];
        if ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) w += c;
        else if (c == '.' && ! w.empty() && w.find_first_not_of("0123456789") == std::string::npos) while (i + 1 < stem.size() && stem[i + 1] >= '0' && stem[i + 1] <= '9') ++i;   // (172.5)
        else end();
    }
    end();
    const auto n = std::to_string((int) std::lround(bpm));
    t = cleaned(t);
    if (t.empty()) t = "BREAK";
    const size_t room = 11 - 1 - n.size();
    if (t.size() > room) t.resize(room);
    return t + " " + n;
}
}
