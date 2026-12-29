// lbparts breaks: the player's own breaks (OwnBreaks.h, BreakCut.h). Every sound here is made here: kicks, snares and hats out of sines and noise.
#include "Parts.h"
#include "../Source/BreakCut.h"
#include "../Source/OwnBreaks.h"
#include "../Source/Hear.h"
#include <juce_audio_formats/juce_audio_formats.h>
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
    for (double gap : { 0.046, 0.048, 0.052 })   // (29 Dec 2026) three hits in a row in a file of a quarter of a second: no tempo falls out of it, and none was looked for in vain
        for (double tail : { 0.004, 0.02 }) {
            x.assign(10584, 0.0f);
            for (int k = 0; k < 3; ++k)
                for (size_t i = (size_t) (k * gap * 44100.0); i < x.size(); ++i) { const double t = (double) i / 44100.0 - k * gap; x[i] += (float) (0.8 * std::exp(-t / tail) * std::cos(PI2 * 1000.0 * t)); }
            const auto g = heard(x, 44100.0);
            check(g.what == G::TooShort || g.what == G::OneHit, "three hits " + juce::String(gap, 3) + " s apart: what " + juce::String((int) g.what));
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

// ---- files, the project, the cores ----
struct Home                                       // a folder of its own for what the plugin would keep in the player's Documents
{
    juce::File was = Fm1Desk::homeAt, dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("lbparts-breaks-" + juce::Uuid().toString());
    Home() { dir.createDirectory(); Fm1Desk::homeAt = dir; }
    ~Home() { dir.deleteRecursively(); Fm1Desk::homeAt = was; }
};
juce::File sound(const juce::File& f, const std::vector<float>& x, double rate, int chans = 1, int bits = 16, float right = 1.0f)
{
    f.getParentDirectory().createDirectory();
    f.deleteFile();
    juce::AudioFormatManager m;
    m.registerBasicFormats();
    std::unique_ptr<juce::OutputStream> o = f.createOutputStream();
    juce::AudioBuffer<float> b(chans, (int) x.size());
    for (int c = 0; c < chans; ++c) for (size_t i = 0; i < x.size(); ++i) b.setSample(c, (int) i, c ? right * x[i] : x[i]);
    auto w = m.findFormatForFileExtension(f.getFileExtension())->createWriterFor(o, juce::AudioFormatWriterOptions().withSampleRate(rate).withNumChannels(chans).withBitsPerSample(bits));
    check(w != nullptr && w->writeFromAudioSampleBuffer(b, 0, b.getNumSamples()), "written: " + f.getFileName());
    return f;
}
OwnBreaks::Draft drafted(P& p, int id)            // (once it isn't being read, nor added)
{
    OwnBreaks::Draft d;
    for (const double t0 = nowMs(); nowMs() - t0 < 60000.0; wait(2)) {
        uint32_t n = 0;
        if (p.ownBreaks->draftIfNew(id, n, d) && d.state != OwnBreaks::Draft::Reading && d.state != OwnBreaks::Draft::Adding) return d;
    }
    check(false, "a draft that never ends");
    return d;
}
struct Did { std::atomic<bool> there { false }; bool ok = false; int number = -1; juce::String say; };
template <class F> std::shared_ptr<Did> did(F f)   // (what answers later)
{
    auto d = std::make_shared<Did>();
    f([d](bool ok, int n, const juce::String& s) { d->ok = ok, d->number = n, d->say = s; d->there = true; });
    for (const double t0 = nowMs(); ! d->there && nowMs() - t0 < 60000.0;) wait(2);
    check(d->there, "answered");
    return d;
}
std::shared_ptr<Did> added(P& p, int id) { return did([&](OwnBreaks::Then t) { p.ownBreaks->add(id, t); }); }
std::shared_ptr<Did> out(P& p, int n) { return did([&](OwnBreaks::Then t) { p.ownBreaks->takeOut(n, t); }); }
std::vector<float> played(Rig& r, int blocks)
{
    std::vector<float> v;
    r.run(blocks, [&](const juce::AudioBuffer<float>& b, const juce::MidiBuffer&) { for (int i = 0; i < b.getNumSamples(); ++i) v.push_back(b.getSample(0, i)); });
    return v;
}
double loud(const std::vector<float>& v) { double s = 0.0; for (float x : v) s += (double) x * x; return std::sqrt(s / juce::jmax((size_t) 1, v.size())); }
int inHand(P& p) { int n = -1; p.silent(false, [&](Core& c) { n = c.get(0); }); return n; }
juce::String nameAt(P& p, int i) { char t[32] = {}; p.silent(false, [&](Core& c) { c.breakName(i, t, sizeof t); }); return juce::String(t).trim(); }

void files(const Home& h, P& p)                   // every format, what is said, the numbers a hand changes
{
    using D = OwnBreaks::Draft;
    auto& o = *p.ownBreaks;
    const auto dir = h.dir.getChildFile("dropped");
    const Made m { 176.0, 48000.0 };
    const auto x = loop(m);
    int n = 0;
    for (const char* e : { ".wav", ".aiff", ".flac", ".ogg" }) {
        const auto f = sound(dir.getChildFile("My Loop" + juce::String(e)), x, m.rate, 2, 16, n++ & 1 ? -1.0f : 1.0f);   // (its sides each other's opposite: still a sound)
        check(OwnBreaks::reads(f.getFullPathName()), "a sound's name");
        const int id = o.drop(f);
        const auto d = drafted(p, id);
        check(d.state == D::Ready && std::abs(d.bpm - 176.0) <= 0.1 && d.start < 0.002 && d.bars == 2 && d.name == "MYLOOP 176" && d.pic.size() == 2 * OwnBreaks::COLS && d.number < 0,
              juce::String(e) + ": " + juce::String(d.bpm) + " " + juce::String(d.start) + " " + d.name + " " + d.say);
        o.close(id);
    }
    check(! OwnBreaks::reads("/a/b.txt") && ! OwnBreaks::reads("wav"), "not a sound's name");
    {   // by hand: at once, said
        const int id = o.drop(sound(dir.getChildFile("loop90.wav"), loop({ 90.0 }), 44100.0));
        auto d = drafted(p, id);
        check(std::abs(d.bpm - 180.0) < 0.05 && d.say == "A loop of 4 bars at 180 BPM, the first two taken.", d.say);
        o.half(id);
        d = drafted(p, id);
        check(std::abs(d.bpm - 90.0) < 0.05 && d.barsThere == 2 && d.bars == 2 && d.name == "LOOP90 90" && d.say == "2 bars from there at 90 BPM.", d.name + " " + d.say);
        o.twice(id), o.setStart(id, 4 * 15.0 / 180.0 * 16 / 4 * 3 + 0.01);   // (bar 4, a little late)
        d = drafted(p, id);
        check(d.bars == 1 && std::abs(d.start - 4.0) < 0.002 && d.say == "1 bar from there at 180 BPM. One bar plays twice.", juce::String(d.start, 4) + " " + d.say);
        o.setStart(id, d.seconds), o.setBpm(id, 1000.0), o.setName(id, "a name too long for it");
        d = drafted(p, id);
        check(d.bpm <= 300.0 && d.name == "A NAME TOO L" && d.barsThere == 0 && d.say.startsWith("Less than one bar"), d.name + " " + d.say);
        const auto a = added(p, id);
        check(! a->ok && a->say.startsWith("Less than one bar"), a->say);
        o.setName(id, "");
        check(drafted(p, id).name == "LOOP90 300", "its own name again");
        o.close(id);
        uint32_t s = 0;
        check(! o.draftIfNew(id, s, d) && ! added(p, id)->ok, "closed: gone");
    }
    {   // what can't be one
        struct Bad { const char* name; std::function<void(const juce::File&)> make; const char* say; };
        const Bad BAD[] = {
            { "silence.wav", [&](auto& f) { sound(f, std::vector<float>(90000, 0.0f), 44100.0); }, "There is no sound in this file." },
            { "none.wav", [&](auto& f) { sound(f, {}, 44100.0); }, "There is no sound in this file." },
            { "kick.wav", [&](auto& f) { std::vector<float> k(40000, 0.0f); Noise r; hit(k, 44100.0, 0.0, 0, 0.8f, r); sound(f, k, 44100.0); }, "This is one hit, not a loop." },
            { "text.wav", [&](auto& f) { f.replaceWithText("not a sound"); }, "This file can't be read." },
            { "empty.flac", [&](auto& f) { f.create(); }, "This file can't be read." },
            { "gone.wav", [&](auto&) {}, "The file isn't there any more." },
            { "long.wav", [&](auto& f) { sound(f, std::vector<float>(4000 * 60 * 12, 0.1f), 4000.0); }, "This file lasts 12 minutes." } };
        for (auto& b : BAD) {
            const auto f = dir.getChildFile(b.name);
            b.make(f);
            const int id = o.drop(f);
            const auto d = drafted(p, id);
            check(d.state == D::Refused && d.say.startsWith(b.say), juce::String(b.name) + ": " + d.say);
            check(! added(p, id)->ok, "and not added");
            o.close(id);
        }
        // a file cut in its middle: an answer, whatever it is
        juce::MemoryBlock whole;
        const auto f = sound(dir.getChildFile("cut.flac"), x, m.rate);
        f.loadFileAsData(whole);
        f.replaceWithData(whole.getData(), whole.getSize() / 2);
        const int id = o.drop(f);
        check(drafted(p, id).say.isNotEmpty(), "a file cut short: something said");
        o.close(id);
    }
}

void kept(const Home& h)                          // into the project and the cores, played, saved, opened again, taken out
{
    const auto dir = h.dir.getChildFile("dropped");
    Rig a;                                        // a project as it was before there were own breaks: its sound is what it was, to the sample
    a.press(LB_PLAY);
    a.run(40);
    const auto before = project(a.p);
    const int BANK = (int) a.p.breaks().size();
    Rig q(44100.0, 256, &before), r(44100.0, 256, &before);
    q.press(LB_PLAY), r.press(LB_PLAY);
    auto same = [&](int blocks, const char* what) {
        const auto x = played(q, blocks), y = played(r, blocks);
        size_t at = 0;
        while (at < x.size() && x[at] == y[at]) ++at;
        check(at == x.size() && loud(x) > 0.01, juce::String(what) + ": not the same from frame " + juce::String((juce::int64) at) + ", loud " + juce::String(loud(x)));
    };
    same(300, "two of one project");
    auto& o = *r.p.ownBreaks;
    const int id = o.drop(sound(dir.getChildFile("Mine 185bpm.wav"), loop({ 185.0, 48000.0, 0.2 }), 48000.0));
    auto d = drafted(r.p, id);
    double t0 = nowMs();
    const auto in = added(r.p, id);
    std::printf("cut, coded, put in the core and its file kept in %.0f ms\n", nowMs() - t0);
    check(in->ok && in->number == BANK && in->say == "MINE 185 is in the project.", in->say);
    same(500, "a break added while it plays");
    check((int) r.p.breaks().size() == BANK + 1 && r.p.breaks().back().name == "MINE 185" && r.p.breaks().back().cat == "MY BREAKS" && nameAt(r.p, BANK) == "MINE 185" && nameAt(r.p, BANK - 1) == a.p.breaks().back().name,
          "it has the number after the plugin's last: " + r.p.breaks().back().name + " " + nameAt(r.p, BANK));
    check(o.list().size() == 1 && o.list()[0].bytes > 1000, "listed");
    std::printf("a break of 2 bars at 185 BPM: %d KB in a project, %.0f KB as it is\n", (int) o.list()[0].bytes / 1024, 2 * 240.0 / 185.0 * 88.2 / 1.024);
    d = drafted(r.p, id);
    check(d.state == OwnBreaks::Draft::Added && d.number == BANK, "its draft says so");
    std::weak_ptr<const juce::MemoryBlock> bank;
    { const juce::ScopedLock sl(r.p.breaksLock()); bank = r.p.breaksBank(); }
    {   // the same file again: the same break
        const int again = o.drop(h.dir.getChildFile("dropped/Mine 185bpm.wav"));
        d = drafted(r.p, again);
        check(d.number == BANK && d.say == "Already in this project: MINE 185." && added(r.p, again)->number == BANK && (int) r.p.breaks().size() == BANK + 1, "twice the same: " + d.say);
        o.setBars(again, 1);                      // cut otherwise: another one, under another name
        const auto b = added(r.p, again);
        check(b->ok && b->number == BANK + 1 && r.p.breaks().back().name == "MINE2 185", "cut otherwise: " + b->say + " " + r.p.breaks().back().name);
        const auto k = o.kept();
        check(k.size() == 1 && k[0].bpm == 185.0 && k[0].bars == 1 && k[0].name == "MINE2 185", "one file in the folder");
        o.close(again), o.close(id);
    }
    check(bank.expired(), "the bank of before is let go of");
    r.p.hand({}, [&](Core& c) { auto b = c.held(); t0 = nowMs(); const bool ok = c.swapTo(b); t0 = nowMs() - t0; return ok; });
    std::printf("a bank given to the core that plays: %.0f us of its thread\n", 1000.0 * t0);
    {   // heard in the beat before it is taken, by the library's own core
        LibSound s;
        s.kind = LibSound::Break, s.sub = BANK, s.name = "MINE 185";
        bool ok = false;
        msg([&] { ok = r.p.library->listen(s); });
        t0 = nowMs();
        while (r.p.library->ear().state() != Hear::InTheBeat && nowMs() - t0 < 20000.0) r.run(1), wait(1);
        check(ok && r.p.library->ear().state() == Hear::InTheBeat && inHand(r.p) != BANK, "heard in the beat, not taken");
        r.run(100);
        r.p.library->leave();
        r.run(200);
    }
    // played
    r.p.breakGo(BANK);
    r.run(700);
    check(inHand(r.p) == BANK, "it plays");
    float w[2 * 64] {};
    int bars = 0;
    r.p.silent(false, [&](Core& c) { c.waveMM(w, 64); lb_model_t m; c.model(&m); bars = c.get(3); });
    check(bars == (int) std::lround(480.0 / 185.0 * 44100.0), "as long as it was cut: " + juce::String(bars));
    const auto lone = played(r, 300);
    check(loud(lone) > 0.01, "and is heard");
    {   // used: not taken out; the pattern that asks for it is told
        check(r.p.hand("P5'S BREAK", [&](Core& c) { return c.patOwn(4, 1, BANK + 1) != 0; }), "a pattern's own break");
        auto t = out(r.p, BANK);
        check(! t->ok && t->say == "MINE 185 is used by PATTERN 5, THE BREAK IN HAND. Give them another break first.", t->say);
        t = out(r.p, BANK + 1);
        check(t->ok && r.p.breaks()[(size_t) BANK + 1].name.isEmpty() && o.list().size() == 1, t->say);
        check(! out(r.p, BANK + 1)->ok && ! out(r.p, 3)->ok, "nor twice, nor the plugin's");
    }
    // saved, opened again: here by another instance, and by one that plays
    const auto saved = project(r.p);
    const auto one = played(r, 400);
    {
        Rig s(44100.0, 256, &saved);
        check((int) s.p.breaks().size() == BANK + 2 && s.p.breaks()[(size_t) BANK].name == "MINE 185" && s.p.breaks()[(size_t) BANK + 1].name.isEmpty() && inHand(s.p) == BANK && s.p.ownBreaks->list().size() == 1,
              "opened again: its breaks at their numbers");
        s.press(LB_PLAY);
        s.run(400);
        check(loud(played(s, 300)) > 0.01, "and heard");
        const auto pcm = [](P& p, int n) { const auto z = p.ownBreaks->now(); return z->v[(size_t) (n - z->base)].b->pcm; };
        check(pcm(s.p, BANK) == pcm(r.p, BANK), "the same to the last bit");
        // another one there: the number taken out isn't given again
        const int nid = s.p.ownBreaks->drop(sound(dir.getChildFile("Other.wav"), loop({ 200.0 }), 44100.0));
        const auto n = drafted(s.p, nid);
        const auto w3 = added(s.p, nid);
        check(w3->ok && w3->number == BANK + 2 && s.p.breaks().back().name == "OTHER 200", "a number is given once: " + juce::String(w3->number) + " " + w3->say);
        check(loud(played(s, 400)) > 0.01 && inHand(s.p) == BANK, "its own break plays on, out of the new bank");
        // the numbers given last time come with the file
        const int kid = s.p.ownBreaks->drop(h.dir.getChildFile("dropped/Mine 185bpm.wav"));
        check(drafted(s.p, kid).number == BANK, "known again");
        check(project(s.p).getSize() > saved.getSize(), "saved with it");
    }
    {   // while it plays: the project of before, no own break; UNDO: they are back
        bool ok = false;
        msg([&] { ok = r.p.openProject(before, "BEFORE"); });
        check(ok && o.list().empty() && r.p.breaks()[(size_t) BANK].name.isEmpty() && r.p.corePlays(), "a project without them opened over it, the music going on");
        const auto b2 = project(r.p);
        check(b2.getSize() < saved.getSize() - 10000, "nothing of theirs in it");
        r.p.history(P::HistUndo);
        for (int k = 0; k < 400 && o.list().empty(); ++k) r.run(1), wait(5);
        check(o.list().size() == 1 && inHand(r.p) == BANK && r.p.breaks()[(size_t) BANK].name == "MINE 185", "UNDO: its breaks are there again");
        r.p.history(P::HistRedo);
        for (int k = 0; k < 400 && ! o.list().empty(); ++k) r.run(1), wait(5);
        check(o.list().empty(), "DONE AGAIN: gone");
        msg([&] { ok = r.p.openProject(saved, "SAVED"); });
        check(ok && o.list().size() == 1 && inHand(r.p) == BANK, "and opened over it");
    }
    {   // two breaks for one number: the core starts again on the other project, UNDO goes back
        Rig z(44100.0, 256, &before);
        const int zid = z.p.ownBreaks->drop(sound(dir.getChildFile("Third.wav"), loop({ 150.0 }), 44100.0));
        drafted(z.p, zid);
        check(added(z.p, zid)->number == BANK, "another project's break at the same number");
        const auto other = project(z.p);
        bool ok = false;
        msg([&] { ok = r.p.openProject(other, "OTHER"); });
        check(ok && r.p.breaks()[(size_t) BANK].name == "THIRD 150" && nameAt(r.p, BANK) == "THIRD 150" && (int) r.p.breaks().size() == BANK + 1, "opened, its break at that number");
        r.run(100);
        r.p.history(P::HistUndo);
        for (int k = 0; k < 600 && r.p.breaks()[(size_t) BANK].name != "MINE 185"; ++k) r.run(1), wait(5);
        check(nameAt(r.p, BANK) == "MINE 185" && inHand(r.p) == BANK, "UNDO across it: " + nameAt(r.p, BANK));
    }
    // damaged, unknown: opened all the same
    for (const int cut : { 1, 5, 9, 14, 30, 200, 5000 }) {
        juce::MemoryBlock b = r.p.ownBreaks->save();
        b.setSize(juce::jmin(b.getSize(), (size_t) cut));
        OwnBreaks fresh(q.p);
        fresh.load(b);
        check(fresh.wanted() != nullptr && fresh.bankAtStart() != nullptr, "cut at " + juce::String(cut));
    }
    juce::MemoryBlock later;
    { juce::MemoryOutputStream w2(later, false); w2.writeInt(7); w2.writeInt(1234); }
    OwnBreaks fresh(q.p);
    fresh.load(later);
    check(fresh.save() == later, "a later version's own breaks: written again as they came");
}

// ---- the plugin's own bank, written to files and dropped back ----
struct Slot { juce::String name; double bpm = 0.0; int bars = 0; std::vector<float> x; };
Slot slotOf(int i)
{
    const auto* b = static_cast<const char*>(Core::bankFile().getData());
    const auto* s = b + 16 + 168 * i;
    auto u = [&](int at) { return (int) juce::ByteOrder::littleEndianInt(s + at); };
    Slot o { juce::String(s, (size_t) 12).trim(), u(12) / 100.0, (int) s[32], {} };
    for (int k = 0; k < u(20); ++k) o.x.push_back((float) (int16_t) juce::ByteOrder::littleEndianShort(b + u(24) + 2 * k) / 32768.0f);
    return o;
}
// its loop from `lead` seconds before its bar 1 (0: from bar 1) to `more` seconds after its end, at another rate, as a sampler would play it
std::vector<float> resampled(const Slot& s, double rate, double lead, double more)
{
    const double n = (double) s.x.size();
    std::vector<float> y((size_t) ((n / 44100.0 + lead + more) * rate));
    const double c = juce::jmin(1.0, rate / 44100.0);
    for (size_t i = 0; i < y.size(); ++i) {
        const double t = ((double) i / rate - lead) * 44100.0;
        double a = 0.0;
        for (int k = (int) std::floor(t) - 23; k <= (int) std::floor(t) + 24; ++k) {
            const double d = (t - k) * c, w = std::abs(d) < 24.0 * c ? 0.5 + 0.5 * std::cos(PI2 / 2.0 * (t - k) / 24.0) : 0.0;
            a += c * w * (std::abs(d) < 1e-9 ? 1.0 : std::sin(PI2 / 2.0 * d) / (PI2 / 2.0 * d)) * s.x[(size_t) (((k % (int) n) + (int) n) % (int) n)];
        }
        y[i] = (float) a;
    }
    return y;
}
double heardAs(double bpm) { return bpm < 119.95 ? 2.0 * bpm : bpm; }   // (a loop at 95 is 190)

void table(int rate)                              // by hand: lbparts breaks table [48000]
{
    const int n = Core::slots(Core::plugins());
    int right = 0, first = 0, said = 0;
    double ms = 0.0;
    for (int i = 0; i < n; ++i) {
        const auto s = slotOf(i);
        const auto x = resampled(s, rate, 0.0, 0.0);
        const double t0 = nowMs();
        const auto g = heard(x, rate);
        ms += nowMs() - t0;
        const bool ok = std::abs(g.bpm - heardAs(s.bpm)) <= 0.1, one = g.start <= 0.002;
        right += ok, first += one, said += ! ok && (g.what != breakcut::Guess::Found || g.sure < 0.4f);
        std::printf("%-12s %6.2f  found %6.2f  bar 1 %.3f  %d bars  sure %.2f%s\n", s.name.toRawUTF8(), s.bpm, g.bpm, g.start, g.barsThere, g.sure, ok ? one ? "" : "  BAR 1" : "  TEMPO");
    }
    std::printf("%d breaks at %d Hz: tempo right %d, bar 1 right %d, %d of the wrong ones said not sure; %.1f ms each\n", n, rate, right, first, said, ms / n);
}

void theirs(const Home& h)                        // two of them dropped back; what the FM-1 and an older plugin make of a project with breaks of its own
{
    Rig r;
    auto& o = *r.p.ownBreaks;
    const int BANK = (int) r.p.breaks().size();
    const int two[] = { BANK / 3, BANK - 2 };
    int got[2] {};
    for (int k = 0; k < 2; ++k) {
        const auto s = slotOf(two[k]);
        const double rate = k ? 48000.0 : 32000.0;
        const int id = o.drop(sound(h.dir.getChildFile("dropped/" + s.name + ".wav"), resampled(s, rate, 0.0, 0.0), rate, 1, 24));
        const auto d = drafted(r.p, id);
        check(std::abs(d.bpm - s.bpm) <= 0.1 && d.start <= 0.002 && d.barsThere == s.bars, s.name + " dropped back: " + juce::String(d.bpm, 2) + " for " + juce::String(s.bpm, 2) + ", bar 1 at " + juce::String(d.start, 4));
        const auto a = added(r.p, id);
        got[k] = a->number;
        check(a->ok && a->number == BANK + k && r.p.breaks().back().name != s.name && a->say.contains(" is in the project."), a->say);
        // the same sound as the plugin's, but for the way there and back
        const auto& c = o.now()->v[(size_t) k].b->pcm;
        double ab = 0, aa = 0, bb = 0;
        for (size_t i = 0; i < juce::jmin(c.size(), s.x.size()); ++i) ab += c[i] * (double) s.x[i], aa += c[i] * (double) c[i], bb += s.x[i] * (double) s.x[i];
        check(ab / std::sqrt(aa * bb) > 0.95, s.name + ": its sound, " + juce::String(ab / std::sqrt(aa * bb), 4));
    }
    r.press(LB_PLAY);
    r.p.breakGo(got[1]);
    r.run(900);
    check(inHand(r.p) == got[1] && r.p.hand("P2'S BREAK", [&](Core& c) { return c.patOwn(1, 1, got[0] + 1) != 0; }), "both used");
    // the exchange: each named, the FM-1's nearest in its place
    juce::MemoryBlock img;
    juce::String rep;
    check(r.p.exportFm1(img, rep) && rep.contains("BREAKS NOT ON THE FM-1: ") && rep.contains(o.list()[0].name + " -> ") && rep.contains(o.list()[1].name + " -> "), "the report names them: " + rep);
    // a pattern given to another pattern finds its break by its name
    std::vector<uint8_t> blob;
    r.p.silent(false, [&](Core& c) { blob.resize(c.patSize()); c.patRead(nullptr, 0, 1, blob.data()); });
    check(r.p.hand("PASTE", [&](Core& c) { return c.patPut(6, blob.data()) != 0; }) && o.usedBy(got[0]).joinIntoString(",") == "PATTERN 2,PATTERN 7", "a pattern pasted: " + o.usedBy(got[0]).joinIntoString(","));
    // the plugin of before, that knows nothing of them: the project opens, plays, and is kept as it was
    auto all = project(r.p);
    const uint32_t tag = fourLetters('L', 'B', 'W', '1');
    const auto* b = static_cast<const char*>(all.getData());
    size_t at = 0;
    for (size_t i = 0; i + 8 < all.getSize() && at == 0; ++i) if (juce::ByteOrder::littleEndianInt(b + i) == tag) at = i;
    check(at > 0, "its piece is in the project");
    const size_t len = 8 + juce::ByteOrder::littleEndianInt(b + at + 4);
    all.removeSection(at, len);
    Rig old(44100.0, 256, &all);
    old.press(LB_PLAY);
    old.run(300);
    const auto v = played(old, 300);
    const int now = inHand(old.p);
    check((int) old.p.breaks().size() == BANK && now >= 0 && now < BANK && loud(v) > 0.01, "without its breaks: opened, playing break " + juce::String(now));
}

void fm1(const Home& h, const juce::File& bak)    // by hand: lbparts breaks fm1 /.../core/fm1_own.bak: an FM-1 that has breaks of its own, the plugin given the same ones
{
    Rig r;
    juce::MemoryBlock img;
    juce::String rep;
    bool ok = bak.loadFileAsData(img);
    msg([&] { ok = ok && r.p.importFm1(img, rep); });
    const auto names = juce::StringArray::fromTokens(rep.fromFirstOccurrenceOf("PLACE): ", false, false), ",", "");
    check(ok && names.size() > 0 && names[0].isNotEmpty(), "its own breaks named: " + rep);
    for (auto& n : names) {
        const int id = r.p.ownBreaks->drop(sound(h.dir.getChildFile("dropped/" + n.trim() + ".wav"), loop({ 160.0 + 7.0 * names.indexOf(n) }), 44100.0));
        drafted(r.p, id);
        r.p.ownBreaks->setName(id, n.trim());
        const auto a = added(r.p, id);
        check(a->ok && r.p.breaks().back().name == n.trim(), a->say);
    }
    msg([&] { ok = r.p.importFm1(img, rep); });
    check(ok && rep.contains("YOUR OWN BREAKS FOUND BY NAME."), rep);
    std::printf("%s\n", rep.toRawUTF8());
    // a pattern of the plugin's on one of them, sent to that FM-1 and fetched again: on the same
    const int own = r.p.ownBreaks->list()[0].number;
    check(r.p.hand("P4'S BREAK", [&](Core& c) { return c.patOwn(3, 1, own + 1) != 0; }), "a pattern's own break");
    juce::MemoryBlock back;
    check(r.p.exportFm1(back, rep, &img) && ! rep.contains("BREAKS NOT ON"), "to that FM-1: " + rep);
    check(r.p.hand("P4'S BREAK", [&](Core& c) { return c.patOwn(3, 1, 0) != 0; }) && r.p.ownBreaks->usedBy(own).isEmpty(), "taken off it");
    msg([&] { ok = r.p.importFm1(back, rep); });
    check(ok && r.p.ownBreaks->usedBy(own).joinIntoString(",") == "PATTERN 4", "and back: " + r.p.ownBreaks->usedBy(own).joinIntoString(","));
}

void full(const Home& h)                          // by hand: lbparts breaks full: as many as a project can hold, and one more; saved, opened
{
    Rig r;
    int n = (int) r.p.breaks().size();
    juce::String said;
    const double t0 = nowMs();
    for (int k = 0; k < 80; ++k) {
        const int id = r.p.ownBreaks->drop(sound(h.dir.getChildFile("dropped/F" + juce::String(k) + ".wav"), loop({ 150.0 + 0.5 * k }), 44100.0));
        drafted(r.p, id);
        const auto a = added(r.p, id);
        r.p.ownBreaks->close(id);
        said = a->say;
        if (! a->ok) break;
        check(a->number == n, "number " + juce::String(a->number));
        ++n;
    }
    check(n == OwnBreaks::MOST && said.startsWith("This project holds 192 breaks"), juce::String(n) + ": " + said);
    r.p.breakGo(n - 1);
    r.press(LB_PLAY);
    r.run(600);
    check(inHand(r.p) == n - 1 && loud(played(r, 200)) > 0.01, "the last one plays");
    const auto b = project(r.p);
    std::printf("%d of the player's own in %.1f s; the project: %.1f MB\n", (int) r.p.ownBreaks->list().size(), (nowMs() - t0) / 1000.0, (double) b.getSize() / 1048576.0);
    const double t1 = nowMs();
    Rig s(44100.0, 256, &b);
    std::printf("opened in %.0f ms\n", nowMs() - t1);
    check((int) s.p.breaks().size() == n && s.p.breaks().back().name == r.p.breaks().back().name && inHand(s.p) == n - 1, "opened again");
}

// a project whose list of breaks says that the plugin's own are none, and starts with a number that is nobody's: the bank made of it has no break before its first
// to copy (29 Dec 2026)
void damaged()
{
    Rig r;
    juce::MemoryOutputStream o;
    o.writeInt(1), o.writeInt(0), o.writeInt(1), o.writeByte((char) OwnBreak::Gone);
    r.p.ownBreaks->load(o.getMemoryBlock());
    const auto w = r.p.ownBreaks->wanted();
    check(w != nullptr && w->base >= 1, "the first number is one of the plugin's, whatever the project says");
    if (w == nullptr || w->base < 1) return;
    const auto b = OwnBreaks::bankOf(*w);
    check(b != nullptr && b->getSize() > 1000000, "the bank is made");
}
}

int partBreaks(const juce::StringArray& args)
{
    if (args.size() > 0 && args[0] == "full") { Home h; full(h); return 0; }
    if (args.size() > 1 && args[0] == "fm1") { Home h; fm1(h, juce::File(args[1])); return 0; }
    if (args.size() > 0 && args[0] == "table") { table(args.size() > 1 ? args[1].getIntValue() : 48000); return 0; }
    tempos();
    others();
    cuts();
    Home h;
    {
        Rig r;
        files(h, r.p);
    }
    kept(h);
    theirs(h);
    damaged();
    return 0;
}
}
