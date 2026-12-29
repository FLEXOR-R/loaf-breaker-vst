// lbparts host: the DAW's named settings and its transport
#include "Parts.h"
#include "../Source/HostSide.h"
#include "../Source/HostTable.h"
#include <cmath>
#include <cstdlib>
#include <new>

// (29 Dec 2026) what is asked of the memory while the sound is made: counted, on that thread alone, between two words
static thread_local int newsCounted = -1;
void* operator new(std::size_t n) { if (newsCounted >= 0) ++newsCounted; if (auto* p = std::malloc(n > 0 ? n : 1)) return p; throw std::bad_alloc(); }
void* operator new(std::size_t n, const std::nothrow_t&) noexcept { if (newsCounted >= 0) ++newsCounted; return std::malloc(n > 0 ? n : 1); }
void operator delete(void* p) noexcept { if (newsCounted >= 0 && p != nullptr) ++newsCounted; std::free(p); }
void operator delete(void* p, const std::nothrow_t&) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { if (newsCounted >= 0 && p != nullptr) ++newsCounted; std::free(p); }

namespace
{
using namespace parts;
// a DAW that tells what it is told to: its bars, its loop said or not, turned round inside a block or between two, no place at all; and what came out
struct Daw : Rig
{
    explicit Daw(double r = 44100.0, int b = 512, const juce::MemoryBlock* pr = nullptr) : Rig(r, b, pr)
    {
        auto lay = p.getBusesLayout();                                    // (KICK, DRUMS, BREAK too)
        for (int k = 1; k < lay.outputBuses.size(); ++k) lay.outputBuses.getReference(k) = juce::AudioChannelSet::stereo();
        p.setBusesLayout(lay);
        p.setRateAndBufferSizeDetails(r, b);
        p.prepareToPlay(r, b);
        buf.setSize(p.getTotalNumOutputChannels(), b);
    }
    bool saysLoop = true, saysPpq = true, saysBpm = true, exact = true;   // (exact: it loops to the sample; else at the end of the block that passes its loop's)
    bool bypassed = false;
    std::function<double(double)> tempo;                                  // (a tempo that moves: at that quarter note)
    std::vector<float> out, drums;                                        // the main output, the DRUMS'
    std::vector<int64_t> beats, bars;                                     // the samples its beats and its bar lines are on
    juce::Optional<PositionInfo> getPosition() const override
    {
        if (! says) return {};
        PositionInfo i;
        i.setIsPlaying(playing);
        if (saysBpm) i.setBpm(bpm);
        if (saysPpq) i.setPpqPosition(ppq);
        i.setTimeSignature(TimeSignature { num, den });
        if (tellsBar) i.setPpqPositionOfLastBarStart(barStart + std::floor((ppq - barStart) / barLen() + 1e-9) * barLen());
        i.setIsLooping(looping && saysLoop);
        if (looping && saysLoop) i.setLoopPoints(LoopPoints { loopA, loopB });
        return i;
    }
    double barLen() const { return 4.0 * num / den; }
    void lines(double from, double to, int64_t at, double perQ)           // (those of [from, to), the first at the sample `at`)
    {
        for (double b = std::ceil(from - 1e-9); b < to - 1e-9; b += 1.0) beats.push_back(at + (int64_t) std::llround((b - from) * perQ));
        for (double b = barStart + std::ceil((from - barStart) / barLen() - 1e-9) * barLen(); b < to - 1e-9; b += barLen()) bars.push_back(at + (int64_t) std::llround((b - from) * perQ));
    }
    void go(double seconds)
    {
        for (int k = (int) std::ceil(seconds * rate / block); k > 0; --k) {
            if (tempo) bpm = tempo(ppq);
            const double perQ = rate * 60.0 / bpm, to = ppq + block / perQ;
            const auto at = (int64_t) out.size();
            buf.clear();
            if (bypassed) p.processBlockBypassed(buf, midi); else p.processBlock(buf, midi);
            midi.clear();
            out.insert(out.end(), buf.getReadPointer(0), buf.getReadPointer(0) + block);
            drums.insert(drums.end(), buf.getReadPointer(4), buf.getReadPointer(4) + block);
            if (! playing) continue;
            if (looping && ppq < loopB && to >= loopB && exact) {
                lines(ppq, loopB, at, perQ);
                lines(loopA, loopA + to - loopB, at + (int64_t) std::llround((loopB - ppq) * perQ), perQ);
                ppq = loopA + (to - loopB);
            } else {
                lines(ppq, to, at, perQ);
                ppq = looping && ppq < loopB && to >= loopB ? loopA : to;
            }
        }
    }
    void play(double at, double seconds) { ppq = at; playing = true; go(seconds); }
    void stop() { playing = false; go(1.5); beats.clear(); bars.clear(); }
    void hats(int every, int steps)                                       // the drums cleared, a hat every so many 16ths
    {
        p.step(11, 0, 0, 0, 0);
        for (int s = 0; s < steps; s += every) p.step(1, 2, s, 0, 0);
        go(0.2);
    }
    int64_t now() const { return (int64_t) out.size(); }
    static int64_t onset(const std::vector<float>& v, int64_t from, float over = 1.0e-4f)
    {
        while (from < (int64_t) v.size() && std::abs(v[(size_t) from]) < over) ++from;
        return from;
    }
    // the hats heard from there on: each one's first sample
    std::vector<int64_t> heard(int64_t from) const
    {
        std::vector<int64_t> v;
        for (int64_t i = from, quiet = 1000000; i < (int64_t) drums.size(); ++i)
            if (std::abs(drums[(size_t) i]) > 2.0e-3f) { if (quiet > (int64_t) (rate * 0.02)) v.push_back(i); quiet = 0; } else ++quiet;
        return v;
    }
};
bool plays(P& p) { bool on = false; p.silent(false, [&](Core& c) { on = c.playing() != 0; }); return on; }
bool loud = false;                       // (lbparts host v: what was measured)
double ms(double samples, double rate) { return samples * 1000.0 / rate; }
// how far the hats are from the beats between two samples, the worst, in ms; every beat must have its hat
double worst(const Daw& d, int64_t from, int64_t to, int& n)
{
    double w = 0.0;
    n = 0;
    const auto h = d.heard(from);
    for (const auto b : d.beats) {
        if (b < from || b > to) continue;
        double near = 1.0e9;
        for (const auto x : h) if (std::abs((double) (x - b)) < std::abs(near)) near = (double) (x - b);
        w = juce::jmax(w, std::abs(ms(near - d.p.getLatencySamples(), d.rate)));
        ++n;
    }
    return w;
}

void transport()
{
    // PLAY from anywhere: its bar 1 on the DAW's next line, whatever the rate, the block, the bar
    struct Case { double from; int num, den; double bar0; bool tells; double line; };
    static const Case CASES[] = { { 0.0, 4, 4, 0.0, false, 0.0 }, { 0.3, 4, 4, 0.0, false, 4.0 }, { 5.5, 4, 4, 0.0, true, 8.0 }, { -1.0, 4, 4, 0.0, false, 0.0 },
        { 4.3, 3, 4, 0.0, true, 6.0 }, { 4.0, 3, 4, 1.0, true, 4.0 }, { 4.2, 3, 4, 1.0, true, 7.0 }, { 3.6, 7, 8, 0.0, true, 7.0 }, { 3.5, 7, 8, 0.0, false, 3.5 }, { 8.004, 4, 4, 0.0, true, 8.004 } };
    static const double RATES[] = { 44100.0, 48000.0, 96000.0 };
    static const int BLOCKS[] = { 512, 64, 1037 };
    int which = 0;
    for (const auto& c : CASES) {
        const int w = which++ % 3;
        Daw d(RATES[w], BLOCKS[w]);
        d.hats(4, 64);
        d.num = c.num, d.den = c.den, d.barStart = c.bar0, d.tellsBar = c.tells;
        const int64_t a = d.now();
        d.play(c.from, 3.0);
        const double line = (double) a + (c.line - c.from) * 60.0 / d.bpm * d.rate + d.p.getLatencySamples();
        const auto h = d.heard(a);
        const double off = h.empty() ? 1.0e9 : ms((double) h[0] - line, d.rate), main = ms((double) Daw::onset(d.out, a) - line, d.rate);
        const juce::String who = "PLAY from " + juce::String(c.from) + " in " + juce::String(c.num) + "/" + juce::String(c.den);
        if (loud) std::printf("  %s: %.2f ms, the main output %.2f ms\n", who.toRawUTF8(), off, main);
        check(std::abs(off) < 1.0, who + ": bar 1 " + juce::String(off, 2) + " ms from the DAW's line");
        check(d.p.hostSide->doing() == HostSide::Following, who + ": followed");
    }
}

struct Room                              // LOAF BREAKER playing in a DAW from a quarter note on, a hat a beat; what it is asked of it, then every beat checked
{
    Daw d;
    int64_t from = 0;
    explicit Room(double r = 44100.0, int b = 512) : d(r, b) { d.hats(4, 64); }
    void play(double at, double seconds) { from = d.now(); d.play(at, seconds); }
    void beats(const char* who, double most, int least)
    {
        int n = 0;
        const double w = worst(d, from, d.now() - (int64_t) (d.rate * 0.05), n);
        const int more = (int) d.heard(from).size() - n;
        if (loud) std::printf("  %s: %d beats, %.2f ms at the most, %d hats too many\n", who, n, w, more);
        check(n >= least && w < most && more <= 1, juce::String(who) + ": " + juce::String(n) + " beats, " + juce::String(w, 2) + " ms, " + juce::String(more) + " too many");
    }
};

void loops()
{
    {
        Room r;
        r.d.looping = true, r.d.loopA = 4.0, r.d.loopB = 8.0;
        r.play(4.0, 6.0);
        r.beats("a loop of a bar", 1.0, 15);
    }
    {
        Room r(48000.0, 256);
        r.d.looping = true, r.d.loopA = 8.0, r.d.loopB = 11.0;
        r.play(8.0, 6.0);
        r.beats("a loop of three beats", 1.0, 15);
    }
    {
        Room r;
        r.d.looping = true, r.d.exact = false, r.d.loopA = 0.0, r.d.loopB = 4.0;
        r.play(0.0, 6.0);
        r.beats("a loop turned round between two blocks", 1000.0 * 512 / 44100.0, 12);   // (nobody can know which block it will be)
    }
    {
        Room r(44100.0, 256);
        r.d.looping = true, r.d.saysLoop = false, r.d.loopA = 0.0, r.d.loopB = 4.0;
        r.play(0.0, 6.0);
        r.beats("a loop it doesn't tell", 1000.0 * 256 / 44100.0 + 1.0, 14);
    }
    {
        Room r(44100.0, 441);
        r.d.num = 7, r.d.den = 8, r.d.tellsBar = true, r.d.looping = true, r.d.loopA = 7.0, r.d.loopB = 14.0;
        r.play(7.0, 6.0);
        const auto h = r.d.heard(r.from);
        double w = 0.0;
        int n = 0;
        for (const auto b : r.d.bars) {  // (its bar 1 where the loop begins, every time it comes back; the bars of the FM-1 go on by sixteen steps between)
            if (std::fmod((double) n++, 2.0) != 0.0 || b > r.d.now() - 2000) continue;
            double near = 1.0e9;
            for (const auto x : h) if (std::abs((double) (x - b)) < std::abs(near)) near = (double) (x - b);
            w = juce::jmax(w, std::abs(ms(near - r.d.p.getLatencySamples(), r.d.rate)));
        }
        if (loud) std::printf("  a loop of two bars of 7/8: %d bars, bar 1 at %.2f ms\n", n, w);
        check(n >= 4 && w < 1.0, "a loop of two bars of 7/8: " + juce::String(w, 2) + " ms");
    }
    {                                    // not begun on a bar: silent from there to the bar, and never after
        Room r;
        r.d.looping = true, r.d.loopA = 2.0, r.d.loopB = 6.0;
        r.play(4.0, 6.0);
        const auto h = r.d.heard(r.from);
        const double beat = 60.0 / r.d.bpm * r.d.rate;
        int n = 0, bad = 0;
        for (const auto b : r.d.beats) {
            const double q = std::fmod((double) (b - r.from) / beat + 1.0e-3, 4.0);   // (0, 1: beats 4 and 5; 2, 3: beats 2 and 3)
            bool on = false;
            for (const auto x : h) on = on || std::abs((double) (x - r.d.p.getLatencySamples() - b)) < 44.0;
            if (b < r.d.now() - 2000) bad += on != (q < 1.5), ++n;
        }
        check(n >= 14 && bad == 0, "a loop begun in the middle of a bar: silent to the bar, " + juce::String(bad) + " of " + juce::String(n) + " wrong");
    }
    {                                    // no bar line in it at all: a bar 1 where it begins, never silent for ever
        Room r;
        r.d.looping = true, r.d.loopA = 5.0, r.d.loopB = 7.0;
        r.play(4.0, 5.0);
        r.beats("a loop inside a bar", 1.0, 12);
    }
}

void jumps()
{
    for (const double to : { 17.3, 32.0, 1.0, 6.02 }) {
        Room r;
        r.play(0.0, 2.0);
        r.d.beats.clear();
        r.d.ppq = to;
        r.d.go(3.0);
        const double beat = 60.0 / r.d.bpm * r.d.rate, line = std::ceil((to - 0.02) / 4.0) * 4.0;
        const auto cut = r.d.now() - (int64_t) (std::ceil(3.0 * r.d.rate / r.d.block) * r.d.block);
        std::erase_if(r.d.beats, [&](int64_t b) { return b < cut + (int64_t) ((line - to) * beat) - 100; });
        const auto h = r.d.heard(cut + 2000);
        r.from = cut + (int64_t) ((line - to) * beat) - 200;
        r.beats(("a jump to " + juce::String(to)).toRawUTF8(), 1.0, 4);
        check(! h.empty() && (double) (h[0] - cut) > juce::jmin(beat, (line - to) * beat) - 200.0, "a jump to " + juce::String(to) + ": silent up to the bar");
        check(line == to || std::abs(Daw::onset(r.d.out, cut + (int64_t) (0.35 * r.d.rate), 3.0e-3f) - (double) cut) > 0.3 * r.d.rate, "a jump: nothing left hanging");
        r.d.stop();
        check(! plays(r.d.p) && r.d.p.hostSide->doing() == HostSide::Own, "the DAW's STOP stops it");
    }
    {                                    // stopped by the player's own hand while the DAW plays: a jump doesn't start it again
        Room r;
        r.play(0.0, 1.0);
        r.d.p.send(P::CmdButton, LB_PLAY, 1), r.d.go(0.05), r.d.p.send(P::CmdButton, LB_PLAY, 0), r.d.go(0.05);
        check(! plays(r.d.p) && r.d.p.hostSide->doing() == HostSide::Own, "stopped by hand under the DAW");
        r.d.ppq = 32.0;
        r.d.go(0.5);
        check(! plays(r.d.p), "stopped by hand: a jump leaves it so");
    }
}

void tempos()
{
    {
        Room r;
        r.d.tempo = [](double q) { return 120.0 + 5.0 * juce::jlimit(0.0, 12.0, q); };
        r.play(0.0, 8.0);
        r.beats("a tempo that climbs from 120 to 180", 6.0, 16);
        const auto h = r.d.heard(r.from);
        check(! h.empty() && std::abs(ms((double) (h[0] - r.from), r.d.rate)) < 1.0, "a tempo that climbs: bar 1");
    }
    {
        Room r;
        r.d.tempo = [](double q) { return q < 8.0 ? 170.0 : 200.0; };
        r.play(0.0, 6.0);
        r.beats("a tempo that jumps from 170 to 200", 6.0, 15);
    }
    {
        Room r;                          // (no place told: from its PLAY)
        r.d.saysPpq = false;
        r.play(9.0, 4.0);
        r.beats("a DAW that doesn't say where it is", 1.0, 10);
    }
    {
        Room r;                          // (no tempo told: from its places)
        r.d.saysBpm = false;
        r.play(0.0, 4.0);
        r.beats("a DAW that doesn't say its tempo", 1.0, 10);
    }
    {
        Room r;                          // (no tempo, and one that isn't the project's: heard from the second block on)
        r.d.saysBpm = false, r.d.bpm = 150.0;
        r.play(0.0, 4.0);
        r.beats("a DAW at 150 that doesn't say its tempo", 12.0, 9);
    }
}

void bypasses()
{
    Room r;
    r.play(0.0, 2.0);
    const auto a = r.d.now();
    r.d.bypassed = true;
    r.d.go(2.0);
    float most = 0.0f;
    for (auto i = a + (int64_t) (0.006 * r.d.rate); i < r.d.now(); ++i) most = juce::jmax(most, std::abs(r.d.out[(size_t) i]), std::abs(r.d.drums[(size_t) i]));
    check(most == 0.0f, "bypassed: silence");
    float jump = 0.0f, before = 0.0f;
    for (auto i = a - 4410; i < a + 441; ++i) {
        const float j = std::abs(r.d.out[(size_t) i] - r.d.out[(size_t) i - 1]);
        (i < a - 1 ? before : jump) = juce::jmax(i < a - 1 ? before : jump, j);
    }
    check(jump <= before * 1.5f, "bypassed: no click");
    check(plays(r.d.p), "bypassed: the clock still followed");
    r.d.bypassed = false;
    r.from = r.d.now();
    r.d.go(2.0);
    std::erase_if(r.d.beats, [&](int64_t b) { return b < r.from; });
    r.beats("back from bypass", 1.0, 5);
}

// the DAW leaves it alone: by its own PLAY, from the DAW's next bar
void ownPlay()
{
    Room r;
    r.d.p.hostSide->setDawPlays(false);
    r.play(0.0, 1.0);
    check(! plays(r.d.p) && r.d.heard(r.from).empty(), "the DAW's PLAY doesn't start it");
    r.d.p.send(P::CmdButton, LB_PLAY, 1), r.d.go(0.03), r.d.p.send(P::CmdButton, LB_PLAY, 0);
    check(r.d.p.hostSide->doing() == HostSide::Waiting && ! plays(r.d.p), "its own PLAY waits for the bar");
    const double line = std::ceil(r.d.ppq / 4.0) * 4.0;
    r.d.go(3.0);
    std::erase_if(r.d.beats, [&](int64_t b) { return b < (int64_t) (line * 60.0 / r.d.bpm * r.d.rate) + r.from - 100; });
    r.from = r.d.beats.empty() ? 0 : r.d.beats[0] - 200;
    r.beats("its own PLAY", 1.0, 6);
    r.d.playing = false;
    r.d.go(0.3);
    check(plays(r.d.p), "the DAW's STOP leaves it playing");
    // the setting in the project, and a project without it
    juce::MemoryBlock m;
    r.d.p.getStateInformation(m);
    Rig o;                               // (29 Dec 2026: made and undone on the message thread, as a DAW does it: here, its timer could be in it as it went)
    auto& q = o.p;
    check(q.hostSide->dawPlays() && ! q.hostSide->asBefore(), "a new project: the DAW's PLAY starts it");
    q.setStateInformation(m.getData(), (int) m.getSize());
    check(! q.hostSide->dawPlays(), "the setting is in the project");
}

// a project of 0.9.138: everything after its image cut off
juce::MemoryBlock cutOld(P& p)
{
    juce::MemoryBlock m;
    p.getStateInformation(m);
    juce::MemoryInputStream in(m, false);
    in.readInt(), in.readInt(), in.readString();
    const auto n = in.readInt64();
    return { m.getData(), (size_t) (in.getPosition() + n) };
}

// it is followed as it was: a loop going back isn't seen, no tick until the DAW has caught up; and it says nothing of it when it is saved again
void oldOne()
{
    juce::MemoryBlock pr;
    { Daw d; d.hats(4, 64); pr = cutOld(d.p); }
    Daw d(44100.0, 512, &pr);
    check(d.p.hostSide->asBefore() && d.p.hostSide->dawPlays() && d.p.hostSide->save().isEmpty(), "an older project: followed as before");
    const auto a = d.now();
    d.looping = true, d.loopA = 0.0, d.loopB = 4.0;
    d.play(0.0, 4.0);
    int n = 0;
    check(worst(d, a, d.now() - 2000, n) > 1.0 || d.heard(a).size() != d.beats.size(), "an older project: its clock isn't the new one");
    check(plays(d.p) && d.p.hostSide->doing() == HostSide::Following, "an older project plays");
    d.p.hostSide->setDawPlays(true);     // (asked for by the player: from now on, really)
    d.stop();
    const auto b = d.now();
    d.play(0.0, 4.0);
    const double w = worst(d, b, d.now() - 2000, n);
    check(n > 9 && w < 1.0 && ! d.p.hostSide->save().isEmpty(), "an older project, its setting touched: " + juce::String(w, 2) + " ms");
}

// a render gives what playing gives
void renders()
{
    std::vector<float> v[2];
    for (int k = 0; k < 2; ++k) {
        Daw d;
        d.p.setNonRealtime(k != 0);
        d.looping = true, d.loopA = 2.0, d.loopB = 9.0;
        d.play(1.0, 5.0);
        v[k] = d.out;
    }
    check(v[0] == v[1], "a render, the same to the sample");
}

// a DAW's clip looped with a note held, then ALL NOTES OFF: its slice let go
void hanging()
{
    Daw d;
    d.midi.addEvent(juce::MidiMessage::noteOn(1, 52, (juce::uint8) 100), 0);
    d.go(0.1);
    d.midi.addEvent(juce::MidiMessage::allNotesOff(1), 0);
    d.go(2.0);
    check(Daw::onset(d.out, d.now() - 4410, 1.0e-3f) == d.now(), "ALL NOTES OFF lets a slice go");
}

// ---- the settings the DAW automates ----
// the list as it is released: a DAW's projects are made of it. A line of this may never change: new settings are added after it, here and in HostTable.h
const char* const FROZEN =
    "kick:0:0:1.68.0.0:6:1.0 pattern:1:0:0.0.0.0:-1:1.0 break:2:0:0.0.0.0:-1:1.0 drop:3:0:0.0.0.0:-1:1.0 fill:4:34:0.0.0.0:-1:1.0 "
    "roll:5:0:0.0.0.0:-1:1.0 kicks_off:6:12:0.0.0.0:-1:1.0 kill_break:6:20:0.0.0.0:-1:1.0 mix_kick:10:0:3.5.0.0:1:1.0 "
    "mix_break:10:0:3.5.0.0:0:1.0 mix_drums:10:0:3.5.0.0:2:1.0 mix_fx:10:0:3.5.0.0:3:1.0 max_out:10:0:3.5.2.0:1:1.0 comp:9:2:3.5.2.0:0:1.0 "
    "duck:9:0:3.5.3.0:0:1.0 duck_release:10:0:3.5.3.0:1:1.0 filter_break:9:28:3.0.0.0:1:1.0 filter_drums:9:18:3.0.0.0:2:1.0 "
    "cross:10:0:3.5.6.0:0:1.0 hit:10:0:1.68.0.0:0:1.0 punch:10:0:1.69.0.0:0:1.0 sub:10:0:1.71.0.0:0:1.0 grit:10:0:1.75.0.0:0:1.0 "
    "sub_pitch:10:0:1.71.0.0:1:1.0 sub_decay:9:10:1.71.0.0:2:1.0 tune:9:9:1.72.0.0:3:1.0 pitch_drop:9:15:1.72.0.0:0:1.0 hold:9:19:1.73.0.0:1:1.0 "
    "glide:9:12:1.106.0.0:2:1.0 tail_drive:10:0:1.76.0.0:2:1.0 tail_filter:10:0:1.77.0.0:1:1.0 drive:9:5:1.80.0.0:0:1.0 "
    "drive_type:9:6:1.80.0.0:1:1.0 disto:9:3:1.80.0.0:3:1.0 gain:9:4:1.81.0.0:0:1.0 screech:9:7:1.81.0.0:3:0.6 scream:9:1:1.82.0.0:0:0.6 "
    "tone:9:34:1.65.0.0:2:1.0 rumble:9:16:1.74.0.0:0:1.0 rev_bass:9:11:1.74.0.0:2:1.0 clean_sub:9:13:1.109.0.0:1:1.0 morph:9:14:1.109.0.0:2:1.0 "
    "pre_low:9:22:1.89.0.1:0:1.0 pre_mid:9:23:1.89.0.2:0:1.0 pre_high:9:24:1.89.0.3:0:1.0 break_pitch:10:0:4.1.0.0:3:1.0 gate:9:30:3.0.0.0:0:1.0 "
    "stretch:10:0:3.3.1.0:0:1.0 chaos:10:0:3.13.1.0:0:1.0 split:7:0:3.12.1.0:0:1.0 brk_seq:8:0:0.0.0.0:-1:1.0 break_kicks:10:0:3.5.5.0:0:1.0 "
    "break_snares:10:0:3.5.5.0:1:1.0 break_hats:10:0:3.5.5.0:2:1.0 fx1:10:0:3.2.0.0:3:1.0 fx2:10:0:3.2.1.0:3:1.0 fx3:10:0:3.2.2.0:3:1.0 "
    "fx4:10:0:3.2.3.0:3:1.0 echo:10:0:3.2.6.0:0:1.0 reverb:10:0:3.2.6.0:2:1.0 ";
juce::AudioProcessorParameter* named(P& p, const char* id)
{
    for (int i = 0; i < host::N; ++i) if (std::strcmp(host::TABLE[i].id, id) == 0) return p.hostSide->setting(i);
    return nullptr;
}
void frozen()
{
    juce::String s;
    for (const auto& d : host::TABLE)
        s << d.id << ":" << (int) d.how << ":" << d.f << ":" << d.a.kind << "." << d.a.a << "." << d.a.b << "." << d.a.c << ":" << d.knob << ":" << juce::String(d.top, 1) << " ";
    if (loud && ! s.startsWith(FROZEN)) for (int i = 0; i < s.length(); ++i) if (s[i] != FROZEN[i]) { std::printf("%s\n", s.substring(i - 20, i + 60).toRawUTF8()); break; }
    check(s.startsWith(FROZEN), "HostTable.h: a line of the list was changed, moved or taken out");
    Rig r;
    static const char* const FIRST[] = { "volume", "sync", "daw", "macro1", "macro2", "macro3", "macro4", "macro5", "macro6", "macro7", "macro8" };
    juce::StringArray ids, names;
    for (auto* q : r.p.getParameters()) {
        auto* w = dynamic_cast<juce::AudioProcessorParameterWithID*>(q);
        ids.add(w != nullptr ? w->paramID : "?");
        names.addIfNotAlreadyThere(q->getName(100));
    }
    bool ok = ids.size() == 11 + host::N && names.size() == ids.size();
    for (int i = 0; i < 11 && ok; ++i) ok = ids[i] == FIRST[i];
    for (int i = 0; i < host::N && ok; ++i) ok = ids[11 + i] == host::TABLE[i].id;
    check(ok, "the DAW's list: the eleven of before, then HostTable.h's, no name twice");
    r.run(20);
    for (int i = 0; i < host::N; ++i) {          // a new FM-1's values, and each one's text to a value and back
        auto* q = r.p.hostSide->setting(i);
        const juce::String who(host::TABLE[i].name);
        check(std::abs(q->getValue() - q->getDefaultValue()) < 0.004f, who + ": " + juce::String(q->getValue(), 3) + " on a new one, " + juce::String(q->getDefaultValue(), 3) + " by the list");
        for (float x : { 0.0f, 0.3f, 0.52f, 0.9f, 1.0f }) {
            const auto t = q->getText(x, 100);
            check(t.isNotEmpty() && q->getText(q->getValueForText(t), 100) == t, who + ": " + t + " typed in gives " + q->getText(q->getValueForText(t), 100));
        }
    }
    check(named(r.p, "sub_decay")->getCurrentValueAsText() == "578 MS" && named(r.p, "drive_type")->getText(0.0f, 100) == "FOLD"
              && named(r.p, "filter_break")->getCurrentValueAsText() == "OFF", "as the FM-1 writes them");
    check(std::abs(named(r.p, "sub_decay")->getValueForText("580") - 0.6f) < 0.011f, "a number typed in: the nearest");
    check(HostSide::named({ 1, 71, 0, 0 }, 2) == 24 && HostSide::named({ 1, 80, 0, 0 }, 6) == 0 && HostSide::named({ 1, 71, 0, 0 }, 3) == -1, "the DAW's setting that a knob is");
}

// what the DAW is told: the values, the gestures
struct Ear : juce::AudioProcessorListener
{
    P& p;
    std::atomic<int> told { 0 }, begun { 0 }, ended { 0 }, last { -1 };
    explicit Ear(P& q) : p(q) { p.addListener(this); }
    ~Ear() override { p.removeListener(this); }
    void audioProcessorParameterChanged(juce::AudioProcessor*, int i, float) override { ++told; last = i; if (loud) std::printf("  told: %s %s\n", p.getParameters()[i]->getName(40).toRawUTF8(), p.getParameters()[i]->getCurrentValueAsText().toRawUTF8()); }
    void audioProcessorChanged(juce::AudioProcessor*, const ChangeDetails&) override {}
    void audioProcessorParameterChangeGestureBegin(juce::AudioProcessor*, int) override { ++begun; }
    void audioProcessorParameterChangeGestureEnd(juce::AudioProcessor*, int) override { ++ended; }
};
// blocks as they come in a DAW, in real time, until `done` or that long
template <class F> bool live(Rig& r, double most, F done)
{
    const double t0 = nowMs();
    while (nowMs() - t0 < most) {
        r.run(2);
        wait(8);
        if (done()) return true;
    }
    return done();
}
lb_xknob_t knob(P& p, const lb_xaddr_t& a, int k)
{
    lb_xknob_t v[4] {};
    p.silent(false, [&](Core& c) { c.xRead(&a, 1, v); });
    return v[k & 3];
}

// each one set by the DAW: the FM-1 has it, and writes it as the DAW reads it
void thereAndBack()
{
    Rig r;
    r.p.setNonRealtime(true);                    // (faster than real time here: every block waits for the core, as in a render)
    for (int s = 0; s < 4; ++s) r.p.xTurn({ 3, 2, (uint8_t) s, 0 }, 4, 1 + s);   // (an effect in each slot)
    r.run(100);
    for (int i = 0; i < host::N; ++i) {
        const auto& d = host::TABLE[i];
        if (d.how != host::Fn && d.how != host::Put) continue;
        auto* q = r.p.hostSide->setting(i);
        for (float x : { 0.9f, 0.1f, 0.62f, 1.0f, 0.0f, d.def }) {
            q->setValue(x);
            r.run(4);
            const auto k = knob(r.p, d.a, d.knob);
            const float is = juce::jlimit(0.0f, 1.0f, k.norm / d.top);
            const juce::String who = juce::String(d.name) + " set to " + juce::String(x, 2) + ": ";
            check(k.norm > -0.5f && std::abs(is - x) < 0.075f, who + "the FM-1 has " + juce::String(is, 3) + " " + k.val);
            r.run(12);
            check(std::abs(q->getValue() - is) < 1e-4f && q->getCurrentValueAsText() == juce::String::fromUTF8(k.val), who + "the DAW reads " + juce::String(q->getValue(), 3) + " " + q->getCurrentValueAsText() + ", not " + k.val);
        }
    }
    auto put = [&](const char* id, float x) { named(r.p, id)->setValue(x); r.run(20); return named(r.p, id)->getValue(); };
    auto get = [&](int what) { int v = 0; r.p.silent(false, [&](Core& c) { v = c.get(what); }); return v; };
    for (int k : { 19, 0, 7 }) check(std::abs(put("kick", (float) k / 19.0f) - (float) k / 19.0f) < 1e-4f && get(6) == k, "KICK " + juce::String(k + 1));
    for (int k : { 63, 0, 17 }) check(std::abs(put("pattern", (float) k / 63.0f) - (float) k / 63.0f) < 1e-4f && get(7) == k, "PATTERN " + juce::String(k + 1));
    for (int k : { 100, 0, 4 }) check(std::abs(put("break", (float) k / 255.0f) - (float) k / 255.0f) < 1e-4f && get(0) == k, "BREAK " + juce::String(k + 1));
    check(put("break", 1.0f) < 1.0f && get(0) == get(1) - 1, "BREAK past the last one: the last one");
    check(named(r.p, "break")->getText(put("break", 0.0f), 100) == r.p.breaks()[0].name, "BREAK, by its name");
    for (float x : { 1.0f, 0.0f, 1.0f, 0.0f })
        for (const char* id : { "split", "brk_seq", "kicks_off", "kill_break" }) check(put(id, x) == x, juce::String(id) + (x > 0.5f ? " on" : " off"));
    check(put("kicks_off", 1.0f) == 1.0f && put("kill_break", 1.0f) == 1.0f && put("roll", 1.0f / 3.0f) > 0.3f && (get(10) & 7) == 7, "KICKS OFF, KILL BREAK and a ROLL at once");
    check(std::abs(put("roll", 1.0f) - 1.0f) < 1e-4f && (get(10) & 28) == 16, "a ROLL to another");
    juce::MemoryBlock b = project(r.p);
    Rig o(44100.0, 256, &b);                     // (a project saved while the DAW holds them)
    int on = 0;
    for (int i = 0; i < 40 && (on & 31) != 19; ++i) {   // (a block that finds the core busy asks at the next one: on a loaded machine it takes more of them)
        o.run(20);
        o.p.silent(false, [&](Core& c) { on = c.get(10); });
    }
    check((on & 31) == 19 && named(o.p, "roll")->getValue() > 0.99f, "held by the DAW, held again when its project is opened");
    for (const char* id : { "kicks_off", "kill_break", "roll" }) { named(o.p, id)->setValue(0.0f); o.run(20); }
    o.p.silent(false, [&](Core& c) { on = c.get(10); });
    check((on & 31) == 0, "and let go");
}

// what they cost a block of 5.8 ms (lbparts host v: a figure, no bound)
void cost()
{
    if (! loud) return;
    Rig r;
    r.run(50);
    juce::Random rnd(7);
    r.p.silent(false, [&](Core& c) {             // (in the silent core: the same work)
        for (int all = 0; all < 2; ++all) {
            double sum = 0.0, most = 0.0;
            for (int k = 0; k < 800; ++k) {
                if (all) for (int i = 6; i < host::N; ++i) r.p.hostSide->setting(i)->setValue(rnd.nextFloat());
                const double t0 = nowMs();
                r.p.hostSide->settings(c, 5.8);
                const double us = (nowMs() - t0) * 1000.0;
                sum += us, most = juce::jmax(most, us);
                for (int m = 0; m < 6; ++m) c.ms(0);
            }
            std::printf("  %s: %.1f us a block, %.1f at the most\n", all ? "54 settings moved by the DAW at every block" : "nothing moves", sum / 800.0, most);
        }
    });
}

// no window, no silent core: the texts of a setting that has become another thing (an effect just put) are read in the core that plays, at the end of a block. That
// block makes the sound: nothing is asked of the memory in it
void quiet()
{
    Rig r;
    r.run(50);
    int most = 0;
    const auto go = [&](double ms) {
        for (const double t0 = nowMs(); nowMs() - t0 < ms; wait(4)) {
            r.buf.clear(), r.midi.clear();
            newsCounted = 0;
            r.p.processBlock(r.buf, r.midi);
            most = juce::jmax(most, std::exchange(newsCounted, -1));
        }
    };
    go(1200.0);                                  // (all it had to say at the start said)
    most = 0;
    auto* fx = r.p.hostSide->setting(HostSide::named({ 3, 2, 0, 0 }, 3));
    const auto was = fx->getText(0.5f, 100);
    r.p.xTurn({ 3, 2, 0, 0 }, 4, 3);
    go(1800.0);
    check(fx->getText(0.5f, 100) != was, "an effect put in FX 1: its AMOUNT is written as that effect writes it, \"" + was + "\" until then");
    check(most == 0, "a block that asks " + juce::String(most) + " times for memory, or gives it back");
}

// heard: at the next block; a value no block has taken yet is in the project all the same; nothing for UNDO
void heardAndKept()
{
    Daw d(44100.0, 256);
    d.p.setNonRealtime(true);
    d.p.step(1, 0, 0, 0, 0);
    d.play(0.0, 2.0);
    auto loudest = [&](int blocks) {
        float m = 0.0f;
        for (int k = 0; k < blocks; ++k) { d.go((double) d.block / d.rate * 0.9); m = juce::jmax(m, d.buf.getMagnitude(6, 0, d.block)); }   // (the BREAK output)
        return m;
    };
    check(loudest(60) > 0.01f, "the break is heard");
    named(d.p, "mix_break")->setValue(0.0f);
    loudest(40);                                 // (its fade, and the break's own ring)
    const float quiet = loudest(60);
    check(quiet < 1.0e-4f, "BREAK LEVEL at 0 by the DAW: silent; " + juce::String(quiet, 5));
    named(d.p, "mix_break")->setValue(0.8f);
    loudest(8);
    check(loudest(60) > 0.01f, "and back");
    named(d.p, "kill_break")->setValue(1.0f);
    loudest(260);                                // (at its place in the bar, as its key's)
    const float killed = loudest(60);
    check(killed < 1.0e-3f, "KILL BREAK by the DAW; " + juce::String(killed, 5));
    named(d.p, "kill_break")->setValue(0.0f);
    named(d.p, "drop")->setValue(1.0f);
    d.go(0.5);
    check(named(d.p, "drop")->getValue() > 0.5f, "DROP: on while it builds");
    d.go(12.0);
    check(named(d.p, "drop")->getValue() < 0.5f && plays(d.p), "DROP: off by itself once it has landed");
    for (const char* id : { "disto", "sub_pitch", "echo", "split" }) named(d.p, id)->setValue(1.0f);
    const auto pr = project(d.p);
    Rig o(44100.0, 256, &pr);
    for (const char* id : { "disto", "sub_pitch", "echo", "split" }) check(named(o.p, id)->getValue() > 0.999f, juce::String(id) + ": set, then saved with no block between: in the project; " + named(o.p, id)->getCurrentValueAsText());
    P::HistView h;
    uint32_t ser = 0;
    d.p.histIfNew(ser, h);
    check(! h.undo, "nothing the DAW moves is a step for UNDO");
}

// the core is the truth: told once when a hand moved it, in a gesture; not a word when nothing did
void told()
{
    juce::MemoryBlock pr;
    { Daw d; d.p.xTurn({ 1, 80, 0, 0 }, 3, 10); d.p.xTurn({ 1, 71, 0, 0 }, 0, -5); d.hats(4, 16); pr = cutOld(d.p); }
    Rig r(44100.0, 256, &pr);
    check(cutOld(r.p) == pr, "an older project: the same image to the byte");
    live(r, 200.0, [] { return false; });        // (its values told, once open)
    Ear e(r.p);
    r.playing = true;
    live(r, 700.0, [] { return false; });
    check(e.told == 0 && e.begun == 0, "nothing moved: the DAW isn't told anything, " + juce::String(e.told.load()) + " told");
    check(cutOld(r.p) == pr, "an older project played: the same image to the byte");
    auto* sub = named(r.p, "sub");
    const float was = sub->getValue();
    check(std::abs(was - 0.8f) < 1e-4f, "an older project: its own values, " + juce::String(was, 3));
    r.p.xTurn({ 1, 71, 0, 0 }, 0, -2);            // (a hand, two detents)
    check(live(r, 3000.0, [&] { return e.ended.load() == 1; }), "a hand's turn: its gesture ends");
    check(e.told == 1 && e.begun == 1 && e.last == sub->getParameterIndex() && std::abs(sub->getValue() - was + 0.04f) < 1e-4f, "a hand's turn: told once, in its gesture; " + juce::String(e.told.load()) + " told");
    e.told = e.begun = e.ended = 0;
    r.p.xTurn({ 1, 68, 0, 0 }, 6, 1);             // (another kick: the KICK in a gesture, what else it changes just told)
    check(live(r, 3000.0, [&] { return e.ended.load() == 1; }) && e.begun == 1, "another kick by hand: one gesture, the KICK's; " + juce::String(e.begun.load()));
    e.told = e.begun = e.ended = 0;
    sub->setValue(0.5f);
    live(r, 500.0, [] { return false; });
    check(e.told == 0 && e.begun == 0 && std::abs(sub->getValue() - 0.5f) < 1e-4f, "what the DAW sets isn't told back to it");
    named(r.p, "fx1")->setValue(0.7f);            // (no effect in that slot)
    check(live(r, 1500.0, [&] { return e.told.load() == 1; }) && named(r.p, "fx1")->getValue() == 0.0f, "refused: the DAW is told what it is");
    r.p.setMacro(2, 5);
    live(r, 1500.0, [&] { return r.p.getParameters()[5]->getName(100) != "MACRO 3"; });
    check(r.p.getParameters()[5]->getName(100) == "MACRO 3: " + r.p.skNames[5] && r.p.getParameters()[4]->getName(100) == "MACRO 2", "a macro named after what it moves: " + r.p.getParameters()[5]->getName(100));
}
}

int parts::partHost(const juce::StringArray& args)
{
    loud = args.contains("v");
    frozen();
    thereAndBack();
    heardAndKept();
    told();
    cost();
    quiet();
    if (args.contains("s")) return 0;
    transport();
    loops();
    jumps();
    tempos();
    bypasses();
    ownPlay();
    oldOne();
    renders();
    hanging();
    return 0;
}
