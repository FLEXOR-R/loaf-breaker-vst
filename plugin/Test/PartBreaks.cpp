// lbparts breaks: the player's own breaks (OwnBreaks.h, BreakCut.h). Every sound here is made here: kicks, snares and hats out of sines and noise.
#include "Parts.h"
#include "../Source/BreakCut.h"
#include <cmath>

namespace parts
{
namespace
{
constexpr double PI2 = 6.283185307179586;
struct Noise { uint32_t s = 0x1234567u; float operator()() { s ^= s << 13, s ^= s >> 17, s ^= s << 5; return (float) (int32_t) s / 2147483648.0f; } };

struct Made                                       // a loop as it is asked for
{
    double bpm = 175.0, rate = 44100.0, before = 0.0, swing = 0.5, tail = 0.0;   // (before: silence; swing: where the 16th between two 8ths falls; tail: more of it than its bars, s)
    int bars = 2, pickup = 0;                     // (pickup: 16ths played before bar 1)
    float level = 0.7f;
    double one() const { return before + pickup * 15.0 / bpm; }                  // where its bar 1 is
};
void hit(std::vector<float>& x, double rate, double at, int kind, float g, Noise& r)   // 0 a kick, 1 a snare, 2 a hat
{
    double ph = 0.0;
    float was = 0.0f;
    const auto i0 = (size_t) std::ceil(at * rate);
    for (size_t i = i0; i < x.size(); ++i) {
        const double t = (double) i / rate - at;
        if (t > 0.25) break;
        float y = 0.0f;
        if (kind == 0) { ph += (48.0 + 260.0 * std::exp(-t / 0.012)) / rate; y = (float) (std::cos(PI2 * ph) * std::exp(-t / 0.09)); }
        else { const float n = r(); y = kind == 1 ? (float) (0.6 * n * std::exp(-t / 0.05) + 0.5 * std::cos(PI2 * 190.0 * t) * std::exp(-t / 0.06)) : (float) (0.4 * (n - was) * std::exp(-t / 0.015)); was = n; }
        x[i] += g * y;
    }
}
std::vector<float> loop(const Made& m)
{
    const double s16 = 15.0 / m.bpm;
    std::vector<float> x((size_t) std::llround((m.one() + m.bars * 16 * s16 + m.tail) * m.rate));
    Noise r;
    static const char* const K = "x-x-----x-x-----", *const K2 = "x-x-------xx----", *const S = "----x--x-x--x--x", *const H = "x-x-x-x-x-x-x-x-";
    for (int k = -m.pickup; k * s16 < m.bars * 16 * s16 + m.tail; ++k) {
        const int p = k & 15;
        const double at = m.one() + (k & 1 ? k - 1 + 2.0 * m.swing : (double) k) * s16;
        if (k < 0) { hit(x, m.rate, at, k == -1 ? 1 : 2, 0.35f * m.level, r); continue; }
        if (((k >> 4) & 1 ? K2 : K)[p] == 'x') hit(x, m.rate, at, 0, m.level, r);
        if (S[p] == 'x') hit(x, m.rate, at, 1, m.level * (p % 8 == 4 ? 1.0f : 0.25f), r);
        if (H[p] == 'x') hit(x, m.rate, at, 2, 0.5f * m.level, r);
    }
    return x;
}
breakcut::Guess heard(const std::vector<float>& x, double rate, double hint = 0.0) { return breakcut::guess(x.data(), x.size(), rate, hint); }
juce::String said(const char* what, const Made& m, const breakcut::Guess& g)
{
    return juce::String(what) + " at " + juce::String(m.bpm, 2) + ", " + juce::String((int) m.rate) + " Hz: found " + juce::String(g.bpm, 2) + ", bar 1 at " + juce::String(g.start, 4)
        + " for " + juce::String(m.one(), 4) + ", " + juce::String(g.barsThere) + " bars, what " + juce::String((int) g.what) + ", sure " + juce::String(g.sure, 2);
}
void clean(const char* what, const Made& m)
{
    const auto g = heard(loop(m), m.rate);
    check(std::abs(g.bpm - m.bpm) <= 0.1 && std::abs(g.start - m.one()) <= 0.002 && g.bars == juce::jmin(2, m.bars) && g.what == breakcut::Guess::Found && g.sure > 0.4f, said(what, m, g));
}

void tempos()
{
    int k = 0;
    for (double bpm = 120.0; bpm < 239.0; bpm += 7.37, ++k) {
        const double r = k % 3 == 0 ? 44100.0 : k % 3 == 1 ? 48000.0 : 96000.0;
        clean("a loop", { bpm, r });
        clean("four bars, silence before, more after", { bpm, r, 0.3 + 0.041 * k, 0.5, 0.35, 4 });
        clean("a pick-up", { bpm, r, k & 1 ? 0.0 : 0.21, 0.5, 0.2, 2, 1 + k % 3 });
        clean("swing", { bpm, r, 0.0, 0.54 + 0.01 * (k % 7), 0.13, 2 });
    }
    clean("one bar", { 174.0, 44100.0, 0.0, 0.5, 0.0, 1 });
    clean("22 kHz", { 181.5, 22050.0, 0.4, 0.5, 0.1, 2 });
    clean("quiet", { 163.0, 44100.0, 0.0, 0.5, 0.0, 2, 0, 0.004f });
    {   // a loop at 90 is 180; a gabber at 250, a kick on every beat, isn't 125
        const Made m { 90.0 };
        const auto g = heard(loop(m), m.rate);
        check(std::abs(g.bpm - 180.0) < 0.1 && g.start == 0.0 && g.barsThere == 4, said("half as fast", m, g));
        std::vector<float> x((size_t) (16 * 60.0 / 250.0 * 44100.0));
        Noise r;
        for (int b = 0; b < 16; ++b) hit(x, 44100.0, b * 60.0 / 250.0, 0, 0.7f, r), hit(x, 44100.0, (b + 0.5) * 60.0 / 250.0, 2, 0.4f, r);
        const auto q = heard(x, 44100.0);
        check(std::abs(q.bpm - 250.0) < 0.1 && q.start == 0.0, "a gabber at 250 found at " + juce::String(q.bpm, 2));
    }
}

void others()                                     // what isn't a loop: said, never a crash
{
    using G = breakcut::Guess;
    Noise r;
    std::vector<float> x;
    check(heard(x, 44100.0).what == G::Silent, "no sound at all");
    x.assign(44100, 0.0f);
    check(heard(x, 44100.0).what == G::Silent, "silence");
    hit(x, 44100.0, 0.1, 0, 0.8f, r);
    check(heard(x, 44100.0).what == G::OneHit, "one kick");
    x.assign(30, 0.5f);
    check(heard(x, 44100.0).what == G::Silent, "thirty samples");
    x.assign(200000, 0.5f);
    heard(x, 44100.0);
    for (auto& v : x) v = r();
    { const auto g = heard(x, 44100.0); check(g.what != G::Found || g.sure < 0.5f, "noise isn't a loop for sure: " + juce::String(g.bpm) + " " + juce::String(g.sure)); }
    for (size_t i = 0; i < x.size(); ++i) x[i] = (float) std::sin(PI2 * 55.0 * (double) i / 44100.0);
    { const auto g = heard(x, 44100.0); check(g.what != G::Found || g.sure < 0.5f, "nor a hum: " + juce::String(g.bpm) + " " + juce::String(g.sure)); }
    {   // hits at no tempo
        x.assign(300000, 0.0f);
        double t = 0.05;
        for (int k = 0; t < 6.5; ++k) { hit(x, 44100.0, t, k % 3, 0.7f, r); t += 0.09 + 0.16 * std::abs(r()); }
        const auto g = heard(x, 44100.0);
        check(g.what != G::Found || g.sure < 0.6f, "hits at no tempo: " + juce::String(g.bpm) + " " + juce::String(g.sure));
    }
    {   // a song of five minutes, at another rate: a quiet start, then the beat
        Made m { 172.0, 22050.0, 3.0 };
        m.bars = 200;
        auto s = loop(m);
        s.resize((size_t) (300 * 22050), 0.0f);
        for (size_t i = 0; i < s.size(); ++i) s[i] += 0.02f * (float) std::sin(PI2 * 110.0 * (double) i / 22050.0);
        const double t0 = nowMs();
        const auto g = heard(s, m.rate);
        const double bar = 240.0 / 172.0, off = std::remainder(g.start - 3.0, bar);
        check(g.what == G::Long && std::abs(g.bpm - 172.0) <= 0.1 && std::abs(off) < 0.004, said("a song", m, g) + ", off by " + juce::String(off, 4));
        std::printf("a song of five minutes heard in %.0f ms\n", nowMs() - t0);
    }
    std::atomic<bool> stop { true };
    x = loop({});
    breakcut::guess(x.data(), x.size(), 44100.0, 0.0, &stop);
    check(breakcut::cut(x.data(), x.size(), 44100.0, 175.0, 0.0, 2, &stop).empty(), "given up when asked");
    // the name's tempo
    struct N { const char* n; double b; const char* name; };
    static const N NAMES[] = { { "MyLoop_175bpm", 175, "MYLOOP 175" }, { "loop 90 BPM hard", 90, "LOOPHAR 180" }, { "amen 2 bars", 0, "AMEN2BA 180" }, { "break 172.5", 172.5, "BREAK 173" }, { "\xc3\xa9\xc3\xa8", 0, "BREAK 180" },
                               { "808 kit", 0, "808KIT 180" }, { "175", 175, "BREAK 175" }, { "Track07", 0, "TRACK07 180" } };
    for (auto& q : NAMES) {
        const double b = breakcut::bpmOfName(q.n), a = b == 90.0 || b == 0.0 ? 180.0 : b;
        check(std::abs(b - q.b) < 1e-9 && breakcut::nameOf(q.n, a) == q.name, juce::String(juce::CharPointer_UTF8(q.n)) + ": " + juce::String(b) + ", " + juce::String(breakcut::nameOf(q.n, a)));
    }
    check(breakcut::cleaned("  my-break_no 12345678") == "MY-BREAK NO", "a typed name: " + juce::String(breakcut::cleaned("  my-break_no 12345678")));
}

void cuts()                                       // what is cut: as long as its bars, as loud as the others, what was there
{
    for (double rate : { 44100.0, 48000.0, 96000.0, 22050.0 })
        for (float level : { 0.8f, 0.05f }) {
            Made m { 173.0, rate, 0.37 };
            m.level = level;
            const auto x = loop(m);
            const auto c = breakcut::cut(x.data(), x.size(), rate, m.bpm, m.one(), 2);
            check((int) c.size() == (int) std::lround(480.0 / 173.0 * 44100.0), "its length");
            std::vector<float> f(c.begin(), c.end());
            for (auto& v : f) v /= 32768.0f;
            const double l = breakcut::loudness(f.data(), f.size(), 44100.0);
            check(std::abs(l + 12.0) < 0.3, "as loud as the others: " + juce::String(l, 2));
            const auto a = juce::FloatVectorOperations::findMinAndMax(f.data(), (int) f.size());
            check(a.getEnd() < 0.985f && a.getStart() > -0.985f, "its peaks held");
        }
    // at its own rate and its own level, nothing is touched but the volume: the same shape to the sample
    const auto x = loop({});
    const auto c = breakcut::cut(x.data(), x.size(), 44100.0, 175.0, 0.0, 1);
    double ab = 0, aa = 0, bb = 0;
    for (size_t i = 0; i < c.size(); ++i) ab += c[i] * (double) x[i], aa += c[i] * (double) c[i], bb += x[i] * (double) x[i];
    check(ab / std::sqrt(aa * bb) > 0.97, "the same sound");
    check(breakcut::cut(x.data(), x.size(), 44100.0, 20.0, 0.0, 2).empty() && breakcut::cut(x.data(), x.size(), 44100.0, 175.0, 900.0, 2).empty(), "nothing to cut");
    check(breakcut::barsFrom(x.size(), 44100.0, 175.0, 0.0) == 2 && breakcut::barsFrom(x.size(), 44100.0, 175.0, 0.5) == 1 && breakcut::barsFrom(x.size(), 44100.0, 175.0, 60.0) == 0, "the bars there are");
    check(std::abs(breakcut::attackNear(x.data(), x.size(), 44100.0, 0.33, 0.05) - 4 * 15.0 / 175.0) < 0.002, "the nearest hit");
}
}

int partBreaks(const juce::StringArray&)
{
    tempos();
    others();
    cuts();
    return 0;
}
}
