// lbparts export: what is dragged out: the WAVs against the plugin's own sound, the notes against the steps and played back into the plugin
#include "Parts.h"
#include "../Source/Exporter.h"
#include "../Source/OwnBreaks.h"
#include "../Source/Fm1Desk.h"
#include <juce_audio_formats/juce_audio_formats.h>

namespace
{
using namespace parts;
using What = Exporter::What;
struct Home                                       // (the player's Documents, for the time of the test)
{
    juce::File was = Fm1Desk::homeAt, dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("lbparts-export-" + juce::Uuid().toString());
    Home() { dir.createDirectory(); Fm1Desk::homeAt = dir; }
    ~Home() { dir.deleteRecursively(); Fm1Desk::homeAt = was; }
};
struct Wav { juce::AudioBuffer<float> b; double rate = 0; int bits = 0; std::unordered_map<juce::String, juce::String> md; bool ok = false; int n() const { return b.getNumSamples(); } };
Wav read(const juce::String& f)
{
    Wav w;
    juce::WavAudioFormat fmt;
    std::unique_ptr<juce::AudioFormatReader> r(fmt.createReaderFor(juce::File(f).createInputStream().release(), true));
    if (r == nullptr) return w;
    w.b.setSize((int) r->numChannels, (int) r->lengthInSamples);
    w.ok = r->read(&w.b, 0, (int) r->lengthInSamples, 0, true, true);
    w.rate = r->sampleRate;
    w.bits = (int) r->bitsPerSample;
    for (const auto& k : r->metadataValues.getAllKeys()) w.md[k] = r->metadataValues[k];
    return w;
}
std::shared_ptr<Exporter::Job> done(P& p, const What& w, bool wants = true)
{
    auto j = p.exporter->make(w);
    for (int i = 0; i < 600 && ! j->over(); ++i) j->wait(100);
    check((j->state.load() == Exporter::Job::Ready) == wants, "an export " + juce::String(wants ? "is made" : "is refused") + ": " + j->said);
    return j;
}
void bare(P& p)                                   // the pattern in hand: no drum, the break as it is
{
    p.hand("CLEAR", [&](Core& c) { c.patPut(0, nullptr); return true; });
}
std::vector<float> heard(Rig& r, int64_t from, int64_t n)   // the plugin's own sound since PLAY
{
    std::vector<float> x;
    r.press(LB_PLAY);
    int64_t at = 0;
    while (at < from + n) {
        r.run(1, [&](const juce::AudioBuffer<float>& b, const juce::MidiBuffer&) {
            for (int i = 0; i < b.getNumSamples(); ++i, ++at) if (at >= from && at < from + n) { x.push_back(b.getSample(0, i)); x.push_back(b.getSample(1, i)); } });
    }
    r.press(LB_PLAY);
    r.run(400);
    return x;
}
// how far y (from the PLAY button on) is from the file, at the place where they fit best
double apart(const std::vector<float>& x, const Wav& w, int64_t& at, int64_t most)
{
    double best = 1e9;
    const int n = w.n();
    for (int64_t s = 0; s < most; ++s) {
        double d = 0.0;
        for (int i = 0; i < 4096 && d < best; i += 3) d = juce::jmax(d, (double) std::abs(x[(size_t) (2 * (s + i))] - w.b.getSample(0, i)));
        if (d < best) { best = d; at = s; }
    }
    best = 0.0;
    for (int i = 0; i < n; ++i) for (int c = 0; c < 2; ++c) best = juce::jmax(best, (double) std::abs(x[(size_t) (2 * (at + i) + c)] - w.b.getSample(c, i)));
    return best;
}
double seam(const Wav& w)                         // the step from its last sample to its first against the largest inside the 10 ms around
{
    double worst = 0.0;
    for (int c = 0; c < w.b.getNumChannels(); ++c) {
        const float* x = w.b.getReadPointer(c);
        const int n = w.n(), k = (int) (w.rate / 100.0);
        double in = 1.0e-4;
        for (int i = 1; i < k; ++i) in = juce::jmax(in, (double) std::abs(x[i] - x[i - 1]), (double) std::abs(x[n - i] - x[n - i - 1]));
        worst = juce::jmax(worst, std::abs((double) x[0] - x[n - 1]) / in);
    }
    return worst;
}

void loop(Rig& r)
{
    const auto mine = project(r.p);
    What w;
    auto j = done(r.p, w);
    if (j->files.isEmpty()) return;
    std::printf("  a loop in %.0f ms, %.2f s of sound: %s\n", j->tookMs, j->seconds, j->said.toRawUTF8());
    const auto f = read(j->files[0]);
    const auto want = (int) std::llround(j->bars * 16 * 44100.0 * 15.0 / j->bpm);
    check(f.ok && f.rate == 44100.0 && f.bits == 24 && f.b.getNumChannels() == 2, "44.1 kHz, 24 bit, stereo");
    check(f.n() == want, "its length is its bars to the sample (" + juce::String(f.n()) + ", " + juce::String(want) + ")");
    check(f.b.getMagnitude(0, f.n()) > 0.05f, "it isn't silent");
    check(seam(f) < 1.5, "no step where it joins itself (" + juce::String(seam(f), 2) + ")");
    check(juce::File(j->files[0]).getFileName() == "LOAF BREAKER P1 170 BPM.wav" || std::abs(j->bpm - 170.0) > 0.01, "its name: " + juce::File(j->files[0]).getFileName());
    auto md = f.md;
    check(std::abs(md[juce::WavAudioFormat::acidTempo].getFloatValue() - (float) j->bpm) < 0.01f && md[juce::WavAudioFormat::acidBeats].getIntValue() == 4 * j->bars, "its tempo and its beats are in the file");
    check(project(r.p) == mine, "the project is as it was");
    const auto x = heard(r, f.n() - 8192, f.n() + 16384);
    int64_t at = 0;
    const double d = apart(x, f, at, 12288);
    check(d < 1.0e-6 + 1.0 / 8388608.0, "the loop is what the plugin plays the second time round (" + juce::String(d, 6) + " at " + juce::String(at) + ")");
}
void kicks(Rig& r)
{
    for (int k : { -1, 0, 7, 19 }) {
        What w;
        w.kind = Exporter::Kick;
        w.at = k;
        auto j = done(r.p, w);
        if (j->files.isEmpty()) return;
        const auto f = read(j->files[0]);
        std::printf("  %s (%.0f ms) %s\n", j->said.toRawUTF8(), j->tookMs, juce::File(j->files[0]).getFileName().toRawUTF8());
        std::vector<float> x(2 * 44100 * 3);
        lb_model_t m;
        r.p.silent(true, [&](Core& c) { c.model(&m); });
        const auto b = r.p.kickRead(nullptr, k < 0 ? m.kslot - 1 : k);
        r.p.silent(true, [&](Core& c) { c.kickRender(static_cast<const uint8_t*>(b.getData()), x.data(), (uint32_t) (x.size() / 2)); });
        size_t s0 = 0;
        while (s0 < 2000 && x[2 * s0] == 0.0f && x[2 * s0 + 1] == 0.0f) ++s0;
        double d = 0.0, rest = 0.0;
        for (size_t i = 0; s0 + i < x.size() / 2; ++i) for (size_t c = 0; c < 2; ++c) {
            const double v = x[2 * (s0 + i) + c];
            if ((int) i < f.n()) d = juce::jmax(d, std::abs(v - f.b.getSample((int) c, (int) i))); else rest = juce::jmax(rest, std::abs(v));
        }
        check(f.ok && f.bits == 24 && f.n() > 2000 && d < 2.0e-7, "kick " + juce::String(k) + " is the core's own (" + juce::String(d, 8) + ")");
        check(rest < 2.0e-5, "and all of it (" + juce::String(rest, 6) + " left out)");
    }
}
void apartOnes(Rig& r)                            // KICK DRUMS BREAK: before the effects they are the plugin's own outputs; through them, each without the others
{
    r.p.hand("STEPS", [&](Core& c) { for (int i = 0; i < 4; ++i) { c.step(1, 0, i * 4, 0, 0); c.step(1, 1, i * 4 + 2, 0, 0); } return true; });
    r.run(8);
    for (bool fx : { false, true }) {
        What w;
        w.part = Exporter::Apart;
        w.effects = fx;
        auto j = done(r.p, w);
        check(j->files.size() == 3, "three files");
        if (j->files.size() != 3) return;
        std::printf("  %s (%.0f ms)\n", j->said.toRawUTF8(), j->tookMs);
        std::vector<Wav> v;
        for (auto& f : j->files) { v.push_back(read(f)); std::printf("    %s  peak %.3f\n", juce::File(f).getFileName().toRawUTF8(), v.back().b.getMagnitude(0, v.back().n())); }
        check(v[0].b.getNumChannels() == (fx ? 2 : 1) && v[0].n() == v[1].n() && v[1].n() == v[2].n(), "of one length");
        check(juce::File(j->files[0]).getFileName().contains("KICK") && juce::File(j->files[1]).getFileName().contains("DRUMS") && juce::File(j->files[2]).getFileName().contains("BREAK"), "named");
        for (int i = 0; i < 3; ++i) check(v[(size_t) i].b.getMagnitude(0, v[(size_t) i].n()) > 0.02f, "sound " + juce::String(i) + " is there");
        for (auto& x : v) check(seam(x) < 1.5, "no step where a part joins itself (" + juce::String(seam(x), 2) + ")");
        const int s16 = v[0].n() / 32;            // (the kick falls on the 1, the snare on the 3: neither has the other's; the kick alone is silent just before its hit)
        check(v[1].b.getMagnitude(0, s16) < 0.5f * v[1].b.getMagnitude(2 * s16, s16), "the kick isn't in DRUMS");
    }
}
struct Note { int note, ch, on, off, vel; };
struct Clip { std::vector<Note> n; int end = 0, ppq = 0; double bpm = 0; bool ok = false; };
Clip clip(const juce::String& f)
{
    Clip c;
    juce::FileInputStream in { juce::File(f) };
    juce::MidiFile m;
    if (! in.openedOk() || ! m.readFrom(in, true) || m.getNumTracks() != 1) return c;
    c.ppq = m.getTimeFormat();
    const auto& t = *m.getTrack(0);
    for (int i = 0; i < t.getNumEvents(); ++i) {
        const auto& e = *t.getEventPointer(i);
        if (e.message.isTempoMetaEvent()) c.bpm = 60.0 / e.message.getTempoSecondsPerQuarterNote();
        if (e.message.isEndOfTrackMetaEvent()) c.end = (int) e.message.getTimeStamp();
        if (e.message.isNoteOn()) c.n.push_back({ e.message.getNoteNumber(), e.message.getChannel(), (int) e.message.getTimeStamp(),
                                                  e.noteOffObject != nullptr ? (int) e.noteOffObject->message.getTimeStamp() : -1, e.message.getVelocity() });
    }
    c.ok = true;
    return c;
}
int at(const Clip& c, int note, int tick, int most = 1) { int k = 0; for (auto& n : c.n) k += n.note == note && std::abs(n.on - tick) <= most ? 1 : 0; return k; }
int all(const Clip& c, int note) { int k = 0; for (auto& n : c.n) k += n.note == note ? 1 : 0; return k; }
juce::String said(const Clip& c) { juce::String s; for (auto& n : c.n) s << n.note << "@" << juce::String(n.on / 240.0, 2) << "-" << juce::String(n.off / 240.0, 2) << " "; return s; }

// the clip against the steps written: each drum's note where its step, its NUDGE and its HITS say, no more and no less; the break's against what lb_look says it plays
void against(Rig& r, const Clip& c, const juce::String& what)
{
    lb_seq_t q;
    lb_look_t l;
    r.p.silent(true, [&](Core& k) { k.seq(&q); k.look(&l); });
    static const int NOTE[4] = { 36, 38, 42, 39 };
    const int steps = c.end * 4 / c.ppq;
    int want = 0, met = 0;
    for (int d = 0; d < 4; ++d)
        for (int i = 0; i < steps; ++i) {
            const int k = i % (16 * q.bars[d]);
            if (! (q.mask[d][k >> 4] >> (k & 15) & 1)) continue;
            const int hits = (q.sb[d][k] & 3) + 1, late = q.sb[d][k] >> 5;
            for (int h = 0; h < hits; ++h) { ++want; met += at(c, d == 2 && q.hopen[k & 31] ? 46 : NOTE[d], i * 240 + late * 15 + h * 240 / hits, 2) == 1 ? 1 : 0; }
        }
    int drums = 0, slices = 0, good = 0, ends = 0;
    for (auto& n : c.n) {
        (n.ch == 10 ? drums : slices)++;
        if (n.ch == 10) continue;
        for (auto& m : c.n) if (m.ch == 1 && &m != &n && m.on < n.off && m.on > n.on) ++ends;
        // the slice its step begins, one of its repeats, or, on a step that says nothing, the one the slice before runs on into
        int st = n.on / 240 % 32, in = n.on % 240, was = -9;
        if (in > 238) st = (st + 1) % 32, in = 0;
        for (auto& m : c.n) if (m.ch == 1 && m.on < n.on) was = m.note;
        const auto& x = l.s[st];
        good += (x.slice == n.note - 48 && (in <= 2 || (x.reps > 1 && std::abs(in * x.reps % 240) <= 4))) || (x.slice == -2 && n.note == was + 1) ? 1 : 0;
    }
    check(want == met && drums == want, what + ": every drum of the steps is there, at its time, and no other (" + juce::String(met) + " of " + juce::String(want) + ", " + juce::String(drums) + ")");
    check(good == slices && slices > 0, what + ": each slice is the one that step plays (" + juce::String(good) + " of " + juce::String(slices) + ")");
    check(ends == 0, what + ": a slice ends where the next begins");
}
// dropped back on the plugin's track, its pattern empty: what the voices are given then, and when
void again(Rig& r, const Clip& c, const juce::String& what)
{
    std::vector<lb_hit_t> got;
    r.p.silent(true, [&](Core& k) {
        std::vector<float> lr(512), st(768);
        struct E { int64_t at; uint32_t pkt; };
        std::vector<E> ev;
        const double spt = 44100.0 * 60.0 / c.bpm / c.ppq;
        for (auto& n : c.n) {
            const uint32_t ch = (uint32_t) n.ch - 1u;
            ev.push_back({ (int64_t) std::llround(n.on * spt) * 2 + 1, 0x09u | (0x90u | ch) << 8 | (uint32_t) n.note << 16 | (uint32_t) n.vel << 24 });
            ev.push_back({ (int64_t) std::llround(n.off * spt) * 2, 0x08u | (0x80u | ch) << 8 | (uint32_t) n.note << 16 });
        }
        std::stable_sort(ev.begin(), ev.end(), [](const E& a, const E& b) { return a.at < b.at; });
        k.heardPlay(0);
        for (int i = 0; i < 100; ++i) { k.ms(0); k.audioEx(lr.data(), st.data(), 44); }
        k.heard(1);
        size_t e = 0;
        int64_t f = 0;
        lb_hit_t h[32];
        for (int64_t end = (int64_t) (c.end * spt); f < end; ) {
            for (; e < ev.size() && ev[e].at / 2 <= f; ++e) k.midiIn(ev[e].pkt);
            k.ms(0);
            k.audioEx(lr.data(), st.data(), 44);
            f += 44;
            while (const int n = k.heardOut(h, 32)) got.insert(got.end(), h, h + n);
        }
        k.heard(0);
        for (; e < ev.size(); ++e) k.midiIn(ev[e].pkt);
        for (int i = 0; i < 100; ++i) { k.ms(0); k.audioEx(lr.data(), st.data(), 44); }
        int met = 0, more = 0;
        double worst = 0.0;
        for (auto& n : c.n) {
            double best = 1e9;
            for (auto& g : got) {
                static const int NOTE[] = { 0, 36, 38, 42, 39, 46 };
                const int note = g.what == LB_HIT_SLICE ? 48 + g.n : g.what >= LB_HIT_KICK && g.what <= LB_HIT_OPEN ? NOTE[g.what] : -1;
                if (note == n.note) best = juce::jmin(best, std::abs((double) g.at - n.on * spt));
            }
            met += best < 320.0 ? 1 : 0;           // (the engine reads the notes once a block of 256, as from a keyboard)
            if (best < 320.0) worst = juce::jmax(worst, best);
        }
        for (auto& g : got) more += g.what != LB_HIT_REST && g.what != LB_HIT_RUN && g.what != LB_HIT_STEP ? 1 : 0;
        if (met != (int) c.n.size() || more != met) {
            for (auto& g : got) std::printf("%d:%d@%.2f ", g.what, g.n, g.at / spt / 240.0);
            std::printf("\n  %s\n", said(c).toRawUTF8());
        }
        check(met == (int) c.n.size() && more == met, what + ": played back, the same sounds at the same times (" + juce::String(met) + " of " + juce::String((int) c.n.size()) + ", " + juce::String(more)
              + " heard, " + juce::String(worst / 44.1, 2) + " ms at the most)"); });
}
// the same through the plugin itself: the DAW's notes in, its sound out, against the loop's WAV: how loud each 10 ms is
void sounds(Rig& r, const Clip& c, const juce::String& what)
{
    auto j = done(r.p, {});
    if (j->files.isEmpty()) return;
    const auto w = read(j->files[0]);
    const double spt = 44100.0 * 60.0 / c.bpm / c.ppq;
    std::vector<float> x;
    int64_t f = 0;
    for (int i = 0; i < w.n() / r.block + 1; ++i, f += r.block)
        for (int pass = 0; pass < 2; ++pass)       // (at the same sample the notes let go first)
            for (auto& n : c.n) {
                const auto t = (int64_t) std::llround((pass ? n.on : n.off) * spt);
                if (t >= f && t < f + r.block) r.midi.addEvent(pass ? juce::MidiMessage::noteOn(n.ch, n.note, (juce::uint8) n.vel) : juce::MidiMessage::noteOff(n.ch, n.note), (int) (t - f));
                if (pass == 1 && &n == &c.n.back()) r.run(1, [&](const juce::AudioBuffer<float>& b, const juce::MidiBuffer&) { x.insert(x.end(), b.getReadPointer(0), b.getReadPointer(0) + b.getNumSamples()); });
            }
    r.midi.clear();
    for (auto& n : c.n) r.midi.addEvent(juce::MidiMessage::noteOff(n.ch, n.note), 0);
    r.run(200);
    double ab = 0, aa = 0, bb = 0;
    const int W = 441;
    for (int i = 0; (i + 1) * W <= w.n() && (size_t) ((i + 1) * W) <= x.size(); ++i) {
        double a = 0, b = 0;
        for (int k = i * W; k < (i + 1) * W; ++k) { a += w.b.getSample(0, k) * w.b.getSample(0, k); b += x[(size_t) k] * x[(size_t) k]; }
        a = std::sqrt(a), b = std::sqrt(b), ab += a * b, aa += a * a, bb += b * b;
    }
    const double like = aa > 0 && bb > 0 ? ab / std::sqrt(aa * bb) : 0.0;
    std::printf("  %s, the clip through the plugin: alike %.4f, level %.2f dB\n", what.toRawUTF8(), like, 10.0 * std::log10(bb / juce::jmax(1e-12, aa)));
    check(like > 0.95, what + ": dropped back into the plugin it sounds as the loop does (" + juce::String(like, 4) + ")");
}
Clip kept(Rig& r, const juce::String& what, std::shared_ptr<Exporter::Job>* out = nullptr)
{
    What w;
    w.kind = Exporter::Notes;
    auto j = done(r.p, w);
    if (out != nullptr) *out = j;
    if (j->files.isEmpty()) return {};
    auto c = clip(j->files[0]);
    std::printf("  %s (%.0f ms)\n", j->said.toRawUTF8(), j->tookMs);
    if (false) std::printf("  %s\n", said(c).toRawUTF8());
    check(c.ok && c.end == j->bars * 16 * 240 && std::abs(c.bpm - j->bpm) < 0.001, what + ": its length is its bars to the tick, its tempo in it");
    return c;
}
void notes(Rig& r)
{
    r.p.hand("STEPS", [&](Core& c) {
        c.step(13, 0, 0, 0, 0);
        for (int i : { 0, 8, 16, 24 }) c.step(1, 0, i, 0, 0);
        c.step(1, 1, 4, 0, 0);
        for (int i = 0; i < 6; ++i) c.step(2, 1, 4, 3, 1);   // (the snare's NUDGE)
        c.step(1, 1, 12, 0, 0);
        for (int i = 0; i < 6; ++i) c.step(2, 1, 12, 1, 1);  // (its HITS)
        c.step(1, 2, 6, 0, 0);
        c.step(1, 3, 10, 0, 0);
        return true; });
    r.run(8);
    auto c = kept(r, "steps");
    if (! c.ok) return;
    against(r, c, "steps");
    again(r, c, "steps");
    sounds(r, c, "steps");
    // the break's steps: other slices, one backwards, one higher, one said twice, one silent
    r.p.hand("STEPS", [&](Core& k) {
        for (int i = 0; i < 9; ++i) k.step(4, 0, 0, 0, 1);
        for (int i = 0; i < 5; ++i) k.step(4, 0, 6, 0, 1);
        k.step(4, 0, 6, 3, 1);
        for (int i = 0; i < 4; ++i) k.step(4, 0, 10, 0, 1);
        for (int i = 0; i < 3; ++i) k.step(4, 0, 10, 1, 1);
        for (int i = 0; i < 4; ++i) k.step(4, 0, 14, 0, 1);
        k.step(4, 0, 14, 2, 1);
        k.step(4, 0, 20, 0, -1);
        return true; });
    r.run(8);
    std::shared_ptr<Exporter::Job> j;
    c = kept(r, "slices", &j);
    if (! c.ok) return;
    against(r, c, "slices");
    again(r, c, "slices");
    check(j->said.contains("1 slice played backwards") && j->said.contains("the pitch of 1 step") && j->lost == 2, "what MIDI can't carry is counted and said: " + j->said);
}
void steps(Rig& r, int pattern, int seed)
{
    r.p.hand("STEPS", [&](Core& c) { c.step(5, pattern, 0, 0, 0); return true; });
    r.run(40);
    r.p.hand("STEPS", [&](Core& c) { c.step(13, 0, 0, 0, 0); for (int i = 0; i < 4; ++i) c.step(1, i % 2, (i * 4 + seed) % 16, 0, 0); return true; });
    r.run(40);
}
int inHand(Rig& r) { lb_model_t m; r.p.silent(false, [&](Core& c) { c.model(&m); }); return m.pattern; }
std::vector<uint8_t> image(P& p) { const auto b = project(p); return { static_cast<const uint8_t*>(b.getData()), static_cast<const uint8_t*>(b.getData()) + b.getSize() }; }

void others(Rig& r)                               // another pattern than the one in hand, a chain, one step in two
{
    for (int k = 0; k < 4; ++k) steps(r, k, k);
    r.p.hand("CHAIN", [&](Core& c) { c.chainDo(5, 2, 0, 0); for (int k = 0; k < 4; ++k) c.chainDo(0, 2, k, k); return true; });
    r.run(40);
    const auto was = image(r.p);
    const int hand = inHand(r);
    What w;
    w.at = 1;
    auto j = done(r.p, w);
    if (j->files.isEmpty()) return;
    std::printf("  %s (%.0f ms)\n", j->said.toRawUTF8(), j->tookMs);
    check(juce::File(j->files[0]).getFileName().contains("P2 "), "another pattern under its own name");
    What wm = w;
    wm.kind = Exporter::Notes;
    auto m = done(r.p, wm);
    if (! m->files.isEmpty()) {
        const auto c = clip(m->files[0]);
        check(at(c, 36, 240) == 1 && at(c, 36, 9 * 240) == 1 && at(c, 38, 5 * 240) == 1 && at(c, 38, 13 * 240) == 1 && at(c, 36, 0) == 0, "and its own notes: " + said(c));
    }
    What wc;
    wc.kind = Exporter::Chain;
    wc.at = 2;
    auto ch = done(r.p, wc);
    if (! ch->files.isEmpty()) {
        std::printf("  %s (%.0f ms, %.1f s)\n", ch->said.toRawUTF8(), ch->tookMs, ch->seconds);
        const auto f = read(ch->files[0]);
        check(ch->bars == 8 && f.n() == (int) std::llround(128 * 44100.0 * 15.0 / ch->bpm), "a chain of four is eight bars long (" + juce::String(ch->bars) + ")");
        check(seam(f) < 1.5, "and joins itself (" + juce::String(seam(f), 2) + ")");
        // its second pattern's place is that pattern: the same sound as its own loop (what rings from the pattern before is quieter)
        const auto p2 = read(j->files[0]);
        double ab = 0, aa = 0, bb = 0;
        const int n = p2.n();
        for (int i = 0; i + 441 <= n; i += 441) {
            const double a = f.b.getRMSLevel(0, n + i, 441), b = p2.b.getRMSLevel(0, i, 441);
            ab += a * b, aa += a * a, bb += b * b;
        }
        check(ab / std::sqrt(aa * bb) > 0.98, "each pattern in its place in the chain (" + juce::String(ab / std::sqrt(aa * bb), 4) + ")");
    }
    wc.at = 5;
    auto none = done(r.p, wc, false);
    check(none->said.contains("4 or 8"), "a chain that can't play says so: " + none->said);
    check(image(r.p) == was && inHand(r) == hand, "the project, the pattern in hand are as they were");
}
// HOME, BREAK TIME: the break half or twice as fast; KIL latched: no kick; an effect latched: said
bool breakTime(Rig& r, const char* want)
{
    juce::String val;
    r.p.hand("BREAK TIME", [&](Core& c) {
        const lb_xaddr_t ad { 3, 3, 1, 0 };
        lb_xknob_t k[4];
        c.xRead(&ad, 1, k);
        for (int i = 0; i < 4; ++i) if (juce::String(k[i].name).contains("TIME")) { for (int n = 0; n < 8 && c.xPick(ad, i, want, &k[0]) == 0; ++n) {} c.xRead(&ad, 1, k); val = juce::String(k[i].val).trim(); }
        return true; });
    r.run(30);
    check(val == want, "BREAK TIME is " + juce::String(want) + ": " + val);
    return val == want;
}
void paces(Rig& r)
{
    steps(r, 0, 0);
    struct { const char* name; int bars; } ways[] = { { "HALF", 4 }, { "DOUBLE", 1 }, { "NORMAL", 2 } };
    for (auto& x : ways) {
        if (! breakTime(r, x.name)) continue;
        std::shared_ptr<Exporter::Job> j;
        const auto c = kept(r, x.name, &j);
        if (! c.ok) return;
        check(j->bars >= x.bars && j->slices >= 8, juce::String(x.name) + ": the clip holds the break's whole loop (" + juce::String(j->bars) + " bars, " + juce::String(j->slices) + " slices)");
        again(r, c, x.name);
        auto l = done(r.p, {});
        if (! l->files.isEmpty()) { const auto f = read(l->files[0]); check(seam(f) < 1.5 && l->bars == j->bars, juce::String(x.name) + ": the loop too"); }
    }
    const auto key = [&](int f, bool down) { bool ok = false; r.p.hand("KEY", [&](Core& c) { ok = c.fn(f, down ? 1 : 0) != 0; return true; }); r.run(40); return ok; };
    std::shared_ptr<Exporter::Job> j;
    if (key(12, true)) {                           // (KIL)
        kept(r, "KIL", &j);
        check(j->kicks == 0 && j->slices > 0, "KIL held: no kick in the clip (" + juce::String(j->kicks) + ")");
        key(12, false);
        if (j->kicks == 0) { kept(r, "KIL let go", &j); if (j->kicks == 0) { key(12, true); key(12, false); } }   // (latched, as on a new FM-1: pressed again)
    }
    if (key(1, true)) {                            // (a ROLL: the slice again and again, each time its note)
        const auto c = kept(r, "ROLL", &j);
        check(j->slices > 20, "a ROLL held: its notes (" + juce::String(j->slices) + ")");
        again(r, c, "ROLL");
        key(1, false);
    }
    if (key(9, true)) {                            // (FILTER)
        kept(r, "FILTER", &j);
        check(j->said.contains("1 effect held"), "an effect held is said: " + j->said);
        key(9, false);
    }
    kept(r, "let go", &j);
    check(j->lost == 0 && j->kicks == 2, "all let go: nothing left of them (" + juce::String(j->lost) + ", " + juce::String(j->kicks) + ")");
}
// the DAW's own tempo, whatever it is: the file's, its length, its notes
void tempos(Rig& r)
{
    steps(r, 0, 0);
    for (double bpm : { 173.37, 92.5, 280.0, 170.0 }) {
        r.bpm = bpm;
        r.run(40);
        std::shared_ptr<Exporter::Job> j;
        const auto c = kept(r, "tempo", &j);
        if (! c.ok) return;
        check(std::abs(j->bpm - bpm) < 0.001, "the DAW's tempo to the hundredth: " + juce::String(j->bpm, 3));
        again(r, c, juce::String(bpm) + " BPM");
        auto l = done(r.p, {});
        if (l->files.isEmpty()) return;
        const auto f = read(l->files[0]);
        check(f.n() == (int) std::llround(l->bars * 16 * 44100.0 * 15.0 / bpm) && seam(f) < 1.5, juce::String(bpm) + " BPM: the loop to the sample, no step (" + juce::String(seam(f), 2) + ")");
    }
}
void oneInTwo(Rig& r)
{
    steps(r, 0, 0);
    r.p.hand("STEPS", [&](Core& c) { c.step(1, 3, 2, 0, 0); for (int i = 0; i < 8; ++i) { lb_seq_t q; c.seq(&q); if ((q.sb[3][2] >> 2 & 7) == 4) break; c.step(2, 3, 2, 2, 1); } return true; });
    r.run(20);
    lb_seq_t q;
    r.p.silent(false, [&](Core& c) { c.seq(&q); });
    check((q.sb[3][2] >> 2 & 7) == 4, "a step on CHANCE 1:2");
    What w;
    w.kind = Exporter::Notes;
    auto j = done(r.p, w);
    if (j->files.isEmpty()) return;
    const auto c = clip(j->files[0]);
    std::printf("  %s (%.0f ms)\n", j->said.toRawUTF8(), j->tookMs);
    check(j->bars == 8 && c.end == 128 * 240 && at(c, 39, 2 * 240) == 1 && all(c, 39) == 128 / 16 / q.bars[3] / 2, "one time in two: eight bars, half of its hits (" + juce::String(all(c, 39)) + ")");
}
void rates(Rig& r)
{
    for (double rate : { 48000.0, 96000.0 }) {
        What a, b;
        a.rate = 44100.0;
        b.rate = rate;
        auto j = done(r.p, a), k = done(r.p, b);
        if (j->files.isEmpty() || k->files.isEmpty()) return;
        const auto x = read(j->files[0]), y = read(k->files[0]);
        check(y.rate == rate && y.n() == (int) std::llround(x.n() * rate / 44100.0), "at " + juce::String(rate) + " the same length in time");
        check(seam(y) < 1.5, "and no step where it joins itself (" + juce::String(seam(y), 2) + ")");
        double worst = 0.0;
        for (int i = 0; i < 50; ++i) {
            const int n = x.n() / 50;
            const double p = x.b.getRMSLevel(0, i * n, n), q = y.b.getRMSLevel(0, (int) (i * n * rate / 44100.0), (int) (n * rate / 44100.0));
            worst = juce::jmax(worst, std::abs(p - q));
        }
        check(worst < 0.004, "and the same sound (" + juce::String(worst, 5) + ")");
    }
    What k;
    k.kind = Exporter::Kick;
    k.rate = 48000.0;
    auto j = done(r.p, k);
    k.rate = 44100.0;
    auto i = done(r.p, k);
    check(std::abs(j->seconds - i->seconds) < 0.001, "a kick at 48 kHz as long as at 44.1");
}

void files(Rig& r)                                // asked for by the mouse: ready, taken, kept, let go
{
    auto& e = *r.p.exporter;
    What w;
    auto a = e.ready(w);
    check(a->wait(20000), "ready for the hand");
    check(e.ready(w) == a, "the mouse again over the handle: the same");
    const double t0 = nowMs();
    const auto got = e.take(w);
    std::printf("  taken in %.1f ms: %s\n", nowMs() - t0, got.joinIntoString(" ").toRawUTF8());
    check(got.size() == 1 && juce::File(got[0]).isAChildOf(Exporter::dragged()) && juce::File(got[0]).hasIdenticalContentTo(juce::File(a->files[0])), "dropped, it is kept in Documents");
    check(e.take(w) == got, "dragged twice, one file");
    r.p.hand("STEPS", [&](Core& c) { c.step(1, 0, 3, 0, 0); return true; });
    r.run(8);
    const auto b = e.ready(w);
    check(b != a && b->wait(20000), "a step added: made again");
    e.take(w);
    e.take(w);
    e.notDropped(e.take(w));
    auto two = e.take(w);
    check(two.size() == 1 && juce::File(two[0]).existsAsFile(), "a file dropped once stays, whatever became of the same drag later");
    if (two.size() == 1) juce::File(two[0]).deleteFile();
    two = e.take(w);
    check(two.size() == 1 && two != got && juce::File(got[0]).existsAsFile(), "the first one dropped is still there: " + two.joinIntoString(" "));
    if (auto* v = r.p.params.getParameter("volume")) {
        const auto c = e.ready(w);
        c->wait(20000);
        const float was = v->getValue();
        v->setValueNotifyingHost(0.5f * was);
        r.run(8);
        check(e.ready(w) != c, "the volume turned: made again");
        v->setValueNotifyingHost(was);
        r.run(8);
        e.ready(w)->wait(20000);
    }
    e.notDropped(two);
    check(! juce::File(two[0]).exists() && juce::File(got[0]).existsAsFile(), "a drag that nothing took leaves nothing");
    const auto dir = juce::File(a->files[0]).getParentDirectory();
    What wn;
    wn.kind = Exporter::Notes;
    auto s = e.make(wn);
    auto t = e.make(wn);
    t->cancel();
    for (int i = 0; i < 200 && ! (s->over() && t->over()); ++i) wait(10);
    check(s->state.load() == Exporter::Job::Ready && t->state.load() == Exporter::Job::Stopped && t->files.isEmpty(), "one stopped before its turn, the other made");
    const auto old = Exporter::temp().getChildFile("lbparts-old");
    old.createDirectory();
    old.getChildFile("x.wav").create();
    old.setLastModificationTime(juce::Time::getCurrentTime() - juce::RelativeTime::days(2));
    const bool dated = old.getLastModificationTime() < juce::Time::getCurrentTime() - juce::RelativeTime::days(1);   // (a system that doesn't date folders by hand: not seen)
    Exporter::clean();
    check(! dated || ! old.exists(), "what was left there more than a day ago goes");
    old.deleteRecursively();
    check(dir.exists() || a.use_count() > 0, "what is asked for stays");
}
double memory()                                   // MB held by the process, where the system says it so (Linux)
{
    const auto t = juce::StringArray::fromTokens(juce::File("/proc/self/statm").loadFileAsString(), false);
    return t.size() > 1 ? t[1].getDoubleValue() * 4096.0 / 1048576.0 : 0.0;
}
void ownBreak()                                   // a break of the player's own: the exporter's engine has it too, and what is exported is what is heard
{
    Rig r(44100.0, 441);
    r.run(64);
    const auto f = Fm1Desk::homeAt.getChildFile("own.wav");
    juce::AudioBuffer<float> x(1, (int) std::llround(32 * 44100.0 * 15.0 / 170.0));
    for (int i = 0, st = -1, at = 0; i < x.getNumSamples(); ++i, ++at) {   // (a note of its own on every eighth)
        if (const int e = (int) (i / (2 * 44100.0 * 15.0 / 170.0)); e != st) { st = e; at = 0; }
        x.setSample(0, i, 0.8f * std::exp(-(float) at / 3000.0f) * std::sin((float) at * 0.0142f * (float) (2 + st)));
    }
    {
        std::unique_ptr<juce::OutputStream> o = f.createOutputStream();
        auto w = juce::WavAudioFormat().createWriterFor(o, juce::AudioFormatWriterOptions().withSampleRate(44100.0).withNumChannels(1).withBitsPerSample(24));
        check(w != nullptr && w->writeFromAudioSampleBuffer(x, 0, x.getNumSamples()), "a break of one's own, written");
    }
    const int id = r.p.ownBreaks->drop(f);
    OwnBreaks::Draft d;
    for (const double t0 = nowMs(); nowMs() - t0 < 30000.0; wait(2)) { uint32_t n = 0; if (r.p.ownBreaks->draftIfNew(id, n, d) && d.state != OwnBreaks::Draft::Reading) break; }
    r.p.ownBreaks->setBpm(id, 170.0);
    auto n = std::make_shared<std::atomic<int>>(-2);
    r.p.ownBreaks->add(id, [n](bool ok, int k, const juce::String&) { *n = ok ? k : -1; });
    for (const double t0 = nowMs(); *n == -2 && nowMs() - t0 < 30000.0;) { r.run(1); wait(2); }
    check(*n >= 0, "it is the project's");
    if (*n < 0) return;
    done(r.p, {});                                 // (the exporter awake on the plugin's own breaks first)
    // kept by P2 as its own, another one in hand: the exporter's engine has to read it itself
    r.p.hand("ITS OWN", [&](Core& c) { c.patPut(0, nullptr); c.patPut(1, nullptr); return c.patOwn(1, 1, *n + 1) != 0; });
    r.run(40);
    What w2;
    w2.at = 1;
    auto j2 = done(r.p, w2);
    r.p.breakGo(*n);
    r.run(200);
    int is = -1;
    r.p.silent(false, [&](Core& c) { is = c.get(0); });
    check(is == *n, "it is in hand");
    loop(r);
    auto j1 = done(r.p, {});
    if (j1->files.isEmpty() || j2->files.isEmpty()) return;
    const auto f1 = read(j1->files[0]), f2 = read(j2->files[0]);
    double most = 0.0;
    for (int c = 0; c < 2 && f1.n() == f2.n(); ++c) for (int i = 0; i < f1.n(); ++i) most = std::max(most, (double) std::abs(f1.b.getSample(c, i) - f2.b.getSample(c, i)));
    check(f1.n() == f2.n() && most < 1.0e-3, "a pattern's own break, another one in hand, is the same sound (" + juce::String(most, 5) + ")");
}
void asleep(Rig& r)
{
    Exporter::keepMs = 20;
    for (int i = 0; i < 500 && r.p.exporter->awake(); ++i) wait(10);
    check(! r.p.exporter->awake(), "its engine is let go when nobody asks any more");
}
void playing(Rig& r)                              // twenty in a row while it plays: the audio thread's blocks, the memory, the project
{
    const auto was = image(r.p);
    r.press(LB_PLAY);
    double alone = 0.0, with = 0.0, sumA = 0.0, sumW = 0.0;
    int na = 0, nw = 0;
    const auto block = [&](double& most, double& sum, int& n) {
        const double t = nowMs();
        r.run(1);
        const double d = nowMs() - t;
        most = juce::jmax(most, d);
        sum += d;
        ++n;
    };
    for (int i = 0; i < 400; ++i) { block(alone, sumA, na); wait(1); }
    int made = 0;
    for (int i = 0; i < 20; ++i) {
        What w;
        w.kind = i % 4 == 3 ? Exporter::Kick : i % 4 == 2 ? Exporter::Notes : Exporter::Loop;
        if (w.kind == Exporter::Loop && i % 4 == 1) w.part = Exporter::Apart;
        auto j = r.p.exporter->make(w);
        while (! j->over()) { block(with, sumW, nw); wait(1); }
        made += j->state.load() == Exporter::Job::Ready ? 1 : 0;
        if (i == 0) check(! j->said.isEmpty(), "said");
    }
    std::printf("  a block of 10 ms while it plays: %.2f ms on average, %.2f at the most; with exports beside: %.2f, %.2f\n", sumA / na, alone, sumW / nw, with);
    asleep(r);
    Exporter::keepMs = 60000;
    const double low = memory();
    done(r.p, {});
    const double high = memory();
    for (int i = 0; i < 20; ++i) done(r.p, {});
    asleep(r);
    Exporter::keepMs = 60000;
    std::printf("  memory: %.0f MB asleep, %.0f awake, %.0f asleep again after twenty more\n", low, high, memory());
    check(memory() < low + 8.0, "the memory is back to where it was");
    check(made == 20, "twenty exports while it plays (" + juce::String(made) + ")");
    check(r.p.corePlays(), "and it still plays");
    r.press(LB_PLAY);
    r.run(20);
    check(image(r.p) == was, "the project is as it was");
}
}

int parts::partExport(const juce::StringArray&)
{
    Home home;
    Rig r(44100.0, 441);                           // (the core's own milliseconds fall where the export's do: sample for sample means so)
    r.run(64);
    check(r.p.breaks().size() > 100, "the core and its breaks are there");
    loop(r);
    kicks(r);
    apartOnes(r);
    notes(r);
    others(r);
    paces(r);
    tempos(r);
    oneInTwo(r);
    rates(r);
    files(r);
    ownBreak();
    playing(r);
    std::shared_ptr<Exporter::Job> j;             // (a plugin taken away in the middle of an export)
    {
        Rig q(48000.0, 512);
        q.run(8);
        What w;
        w.part = Exporter::Apart;
        w.effects = true;
        for (int i = 0; i < 3; ++i) j = q.p.exporter->make(w);
        wait(20);
    }
    check(j->state.load() == Exporter::Job::Stopped, "taken away in the middle: stopped");
    return 0;
}
