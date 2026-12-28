// lbparts export: what is dragged out: the WAVs against the plugin's own sound, the notes against the steps and played back into the plugin
#include "Parts.h"
#include "../Source/Exporter.h"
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
    return 0;
}
