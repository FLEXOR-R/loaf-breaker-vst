// lbparts host: the DAW's named settings and its transport
#include "Parts.h"
#include "../Source/HostSide.h"
#include <cmath>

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
    LoafBreakerProcessor q;
    q.setRateAndBufferSizeDetails(44100.0, 512);
    q.prepareToPlay(44100.0, 512);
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
}

int parts::partHost(const juce::StringArray& args)
{
    loud = args.contains("v");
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
