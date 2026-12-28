// Exporter.h says what this is
#include "PluginProcessor.h"
#include "Exporter.h"
#include "Fm1Desk.h"
#include "Dsp.h"
#include <juce_audio_formats/juce_audio_formats.h>

static constexpr double SR = 44100.0;
static constexpr int EDGE = 512;                  // (kept before and after the loop: the sinc's reach, the seam's)
std::atomic<int> Exporter::keepMs { 60000 };
static double nowMs() { return juce::Time::getMillisecondCounterHiRes(); }
static juce::String bpmText(double b) { return std::abs(b - std::round(b)) < 0.05 ? juce::String((int) std::lround(b)) : juce::String(b, 1); }
static juce::String count(int n, const char* one, const char* many) { return juce::String(n) + " " + (n == 1 ? one : many); }

bool Exporter::Job::wait(int ms) const
{
    if (! over() && ms > 0) end.wait(ms);
    return state.load() == Ready;
}

Exporter::Exporter(LoafBreakerProcessor& p) : juce::Thread("LOAF BREAKER export"), proc(p) {}
Exporter::~Exporter()
{
    {
        const juce::ScopedLock sl(askLock);
        for (auto& j : asked) j->cancel();
        for (auto& j : made) j->cancel();
    }
    stopThread(10000);
}

juce::File Exporter::dragged() { return Fm1Desk::home().getChildFile("Dragged"); }
juce::File Exporter::temp() { return juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("LOAF BREAKER export"); }
void Exporter::clean()
{
    const auto old = juce::Time::getCurrentTime() - juce::RelativeTime::days(1);
    for (const auto& d : temp().findChildFiles(juce::File::findDirectories, false)) if (d.getLastModificationTime() < old) d.deleteRecursively();
}

juce::String Exporter::about(const What& w)
{
    if (w.kind == Kick) return "The kick alone, to its end.";
    if (w.kind == Notes) return "The notes as they play, for this plugin's own track. They are not a melody.";
    if (w.part == All) return w.kind == Chain ? "The chain, from its first pattern to its last. It loops without a gap." : "The loop as you hear it. It loops without a gap.";
    return w.effects ? "Each sound alone, through the effects. The compressor and the limiter hear one sound at a time, so the three together come close to the mix, "
                       "not equal to it."
                     : "Each sound as it goes into the effects, in mono.";
}

juce::String Exporter::kept()
{
    return "What you drag out is kept in Documents/LOAF BREAKER/Dragged. Your DAW may play it from there: delete a file only when no song uses it.";
}

static juce::String keyOf(const Exporter::What& w)
{
    juce::String k;
    k << (int) w.kind << "/" << w.at << "/" << w.part << "/" << (w.effects ? 1 : 0) << "/" << w.rate << "/" << (int) w.kick.getSize();
    if (! w.kick.isEmpty()) k << "/" << juce::String::toHexString((juce::int64) w.kick.toBase64Encoding().hashCode64());
    return k;
}

std::shared_ptr<Exporter::Job> Exporter::make(const What& w0)
{
    auto j = std::make_shared<Job>();
    j->what = w0;
    if (j->what.rate <= 0.0) j->what.rate = proc.getSampleRate() > 0.0 ? proc.getSampleRate() : SR;
    j->what.rate = juce::jlimit(8000.0, 384000.0, j->what.rate);
    j->key = keyOf(j->what);
    {
        const juce::ScopedLock sl(askLock);
        asked.push_back(j);
        waiting = (int) asked.size();
    }
    if (! isThreadRunning()) startThread(juce::Thread::Priority::normal);
    notify();
    return j;
}

bool Exporter::still(const Job& j) const           // what it was made from hasn't moved: a hand, the DAW's notes, its transport
{
    const int st = j.state.load();
    if (st == Job::Failed || st == Job::Stopped || j.stop.load()) return false;
    if (! j.seeded.load()) return true;
    if (j.from != proc.madeOf() || j.volume != proc.params.getRawParameterValue("volume")->load()) return false;
    if (j.what.at >= 0 || j.what.kind == Chain || patternNow == 0) return true;
    return j.what.kind == Kick ? j.slot == slotNow || ! j.what.kick.isEmpty() : j.pattern == patternNow;
}

std::shared_ptr<Exporter::Job> Exporter::ready(const What& w0)
{
    What w = w0;
    if (w.rate <= 0.0) w.rate = proc.getSampleRate() > 0.0 ? proc.getSampleRate() : SR;
    const auto key = keyOf(w);
    {
        const juce::ScopedLock sl(askLock);
        if (lb_model_t m; proc.modelIfNew(modelSerial, m)) { patternNow = m.pattern; slotNow = m.kslot; }
        for (size_t i = 0; i < made.size(); ++i) {
            if (made[i]->key != key) continue;
            if (still(*made[i])) return made[i];
            made[i]->cancel();
            made.erase(made.begin() + (long) i);
            break;
        }
    }
    auto j = make(w);
    const juce::ScopedLock sl(askLock);
    made.push_back(j);
    if (made.size() > 4) { made.front()->cancel(); made.erase(made.begin()); }
    return j;
}

juce::StringArray Exporter::take(const What& w, int ms)
{
    auto j = ready(w);
    if (! j->wait(ms)) return {};
    juce::StringArray out, fresh;
    const auto dir = dragged();
    for (const auto& f : j->files) {               // (a copy that stays: many DAWs play a dropped file from where it is)
        const juce::File from(f);
        juce::File to = dir.getChildFile(from.getFileName());
        if (dir.createDirectory().wasOk()) {
            for (int n = 2; to.existsAsFile() && ! to.hasIdenticalContentTo(from) && n < 10000; ++n)
                to = dir.getChildFile(from.getFileNameWithoutExtension() + " " + juce::String(n) + from.getFileExtension());
            const bool there = to.existsAsFile();  // (the same thing dragged before: a DAW may be playing it)
            if (there || from.copyFileTo(to)) { out.add(to.getFullPathName()); if (! there) fresh.add(to.getFullPathName()); continue; }
        }
        out.add(f);                                // (Documents can't be written: the plugin's own file, there as long as the plugin is)
    }
    const juce::ScopedLock sl(askLock);
    given = fresh;
    return out;
}

void Exporter::notDropped(const juce::StringArray& files)
{
    const juce::ScopedLock sl(askLock);
    for (const auto& f : files) if (given.contains(f)) juce::File(f).deleteFile();
    given.clear();
}

// ---- its thread ----

void Exporter::run()
{
    clean();
    double usedAt = nowMs();
    while (! threadShouldExit()) {
        std::shared_ptr<Job> j;
        {
            const juce::ScopedLock sl(askLock);
            if (! asked.empty()) { j = asked.front(); asked.erase(asked.begin()); working = true; }
            waiting = (int) asked.size();
        }
        if (j == nullptr) {
            if (core.loaded() && nowMs() - usedAt > (double) keepMs.load()) { core.unload(); s = {}; loaded = false; }
            wait(core.loaded() ? juce::jlimit(10, 200, keepMs.load()) : 2000);
            continue;
        }
        if (! j->stop.load()) work(*j);
        else j->state = Job::Stopped;
        j->end.signal();
        usedAt = nowMs();
        j.reset();
        working = false;
    }
    const juce::ScopedLock sl(askLock);
    for (auto& j : asked) { j->state = Job::Stopped; j->end.signal(); }
    asked.clear();
    core.unload();
}

void Exporter::work(Job& j)
{
    const double t0 = nowMs();
    j.state = Job::Working;
    j.dir = temp().getChildFile(juce::Uuid().toString());
    bool ok = false;
    if (! wake()) j.said = "This machine has no room for a second engine: nothing was made.";
    else if (! seed(j)) j.said = "The plugin was busy. Try again.";
    else if (j.dir.createDirectory().failed()) j.said = "The folder for temporary files can't be written.";
    else ok = j.what.kind == Kick ? kick(j) : j.what.kind == Notes ? notes(j) : sound(j);
    j.tookMs = nowMs() - t0;
    const bool out = j.stop.load() || threadShouldExit();
    if (! ok && ! out && j.said.isEmpty()) j.said = "It could not be made. Try again.";
    j.progress = 1.0f;
    j.state = out ? Job::Stopped : ok ? Job::Ready : Job::Failed;
}

bool Exporter::wake()
{
    if (core.loaded()) return true;
    juce::String e;
    if (! core.load(e)) return false;
    core.give(Core::plugins());
    core.roles(1);
    core.init(1);
    if (core.twinSize(LB_TWIN_STATE) == 0) { core.unload(); return false; }
    s = {};
    s.state.resize(core.twinSize(LB_TWIN_STATE));
    s.sound.resize(core.twinSize(LB_TWIN_SOUND));
    s.image.resize(core.twinSize(LB_TWIN_IMAGE));
    lrBuf.assign(2 * 256, 0.0f);
    stBuf.assign(3 * 256, 0.0f);
    loaded = true;
    return true;
}

bool Exporter::seed(Job& j)                        // the core that plays as it is; the hands off it, no song, stopped
{
    if (! j.seeded.load()) {
        if (! proc.aheadSeed(s)) return false;
        j.from = (uint64_t) s.gen << 32 | s.epoch;
        j.volume = proc.params.getRawParameterValue("volume")->load();
    }
    if (s.bank != nullptr && s.bank != core.held()) core.give(s.bank);   // (breaks of the project's own)
    core.init(0);                                  // (what a copy leaves out: the DELAY's line, empty)
    if (s.soundId != 0) core.twinPut(LB_TWIN_SOUND, s.sound.data());
    if (s.imageId != 0) core.twinPut(LB_TWIN_IMAGE, s.image.data());
    if (! core.twinPut(LB_TWIN_STATE, s.state.data())) return false;
    core.eyes(0);
    if (! j.seeded.load()) {
        lb_model_t m;
        core.model(&m);
        j.pattern = m.pattern;
        j.slot = m.kslot;
        j.seeded = true;
    }
    cf = (int64_t) s.frames;
    cms = (int64_t) s.ms;
    core.heard(0);
    core.sync(0);
    for (int n = 48; n < 75; ++n) core.midiIn(0x08u | 0x80u << 8 | (uint32_t) n << 16);
    for (int k = 0; k < 27; ++k) core.key(k, 0, 0);
    for (int b = LB_FX; b <= LB_OCTUP; ++b) core.button(b, 0);
    core.trackPlay(2, 0);
    core.heardPlay(0);
    go(4 * 441);
    return true;
}

void Exporter::go(int64_t frames, std::vector<float>* lr, std::vector<float>* st, std::vector<lb_hit_t>* hits)
{
    uint32_t pkt, ago;
    lb_hit_t h[64];
    while (frames > 0) {                           // (as the processor's produceCore, to the sample)
        const int64_t nextMs = (cms + 1) * 441 / 10;
        if (cf >= nextMs) {
            core.ms(cms % 15 == 0 ? 1 : 0);
            cms++;
            while (core.midiOut(&pkt)) {}
            while (core.perfOut(&pkt, &ago)) {}
            continue;
        }
        const auto m = (size_t) juce::jmin(frames, (int64_t) 256, nextMs - cf);
        core.audioEx(lrBuf.data(), stBuf.data(), (uint32_t) m);
        if (lr != nullptr) lr->insert(lr->end(), lrBuf.begin(), lrBuf.begin() + (long) (2 * m));
        if (st != nullptr) st->insert(st->end(), stBuf.begin(), stBuf.begin() + (long) (3 * m));
        if (hits != nullptr) while (const int n = core.heardOut(h, 64)) hits->insert(hits->end(), h, h + n);
        cf += (int64_t) m;
        frames -= (int64_t) m;
    }
}

bool Exporter::play(Job& j, int only, Sound& o, float from, float to)
{
    if (! seed(j)) return false;
    const auto& w = j.what;
    lb_model_t m;
    lb_seq_t q;
    float bpm = 0.0f;
    core.chainDo(4, 0, 0, 0);
    core.model(&m);
    auto pick = [&](int p) {
        if (m.pattern == p + 1) return true;
        core.step(5, p, 0, 0, 0);
        for (int i = 0; i < 40 && m.pattern != p + 1; ++i) { go(441); core.model(&m); }
        go(4 * 441);
        return m.pattern == p + 1;
    };
    bool pairs = false;                            // (a step that plays one time in two: its pattern comes round again after eight bars, not before)
    if (w.kind == Chain) {
        lb_chains_t c;
        core.chains(&c);
        const int a = juce::jlimit(0, 7, w.at);
        std::vector<int> ps;
        for (int i = 0; i < 8; ++i) if (c.it[a][i] > 0) ps.push_back(c.it[a][i] - 1);
        if (ps.size() != 4 && ps.size() != 8) { j.said = "A chain plays with 4 or 8 patterns in it. This one has " + juce::String((int) ps.size()) + "."; return false; }
        for (int p : ps) {
            if (! pick(p)) { j.said = "Pattern P" + juce::String(p + 1) + " could not be opened."; return false; }
            o.steps += core.loop16(&bpm);
        }
        if (! seed(j)) return false;               // (each pattern looked at brought its own kick and break: back to how it was)
        core.chainDo(4, 0, 0, 0);
        core.chainDo(2, a, 0, 0);                  // (round and round, whatever comes after it)
        if (! core.chainDo(3, a, 0, 0)) { j.said = "This chain could not be played."; return false; }
        go(20 * 441);
        patName = "CHAIN " + juce::String(a + 1);
    } else {
        if (w.at >= 0 && ! pick(w.at)) { j.said = "Pattern P" + juce::String(w.at + 1) + " could not be opened."; return false; }
        o.steps = core.loop16(&bpm);
        core.seq(&q);
        for (int d = 0; d < 4; ++d)
            for (int i = 0; i < 16 * juce::jlimit(1, 4, q.bars[d]); ++i)
                if ((q.mask[d][i >> 4] >> (i & 15) & 1) != 0) pairs = pairs || (q.sb[d][i] >> 2 & 7) == 4 || (q.sb[d][i] >> 2 & 7) == 5;
        if (pairs) o.steps = 128;
        patName = "P" + juce::String(m.pattern);
    }
    if (only != All)                               // (MIX, LEVELS: the two others at 0)
        for (int k = 0; k < 3; ++k) {
            static const int WHO[3] = { BreakOnly, KickOnly, DrumsOnly };
            lb_xknob_t kn;
            if (WHO[k] != only) for (int i = 0; i < 20 && core.xPut({ 3, 5, 0, 0 }, k, 0.0f, 200, &kn) == 0; ++i) go(441);
        }
    go(441);
    core.loop16(&bpm);
    o.bpm = juce::jlimit(40.0, 300.0, (double) bpm);
    o.len = (int64_t) std::llround(o.steps * SR * 15.0 / o.bpm);
    // round once first: what rang from the bar before, the DELAY's repeats and the reverb are in the one that is kept (twice or more, the short ones)
    const int before = o.steps * (int) juce::jmax((int64_t) 1, (int64_t) std::ceil(2.5 * SR / (double) o.len));
    core.heard(1);
    heardAt = cf;
    core.heardPlay(1);
    const int64_t limit = (int64_t) ((double) o.len * (double) (before + o.steps) / o.steps) + (int64_t) (2.0 * SR);
    int seen = 0;
    size_t looked = 0;
    int64_t a = -1, b = -1, recAt = 0;
    bool rec = false;
    while (b < 0) {
        if (j.stop.load() || threadShouldExit() || cf - heardAt > limit) return false;
        if (rec) go(441, &o.lr, &o.st, &o.hits); else go(441, nullptr, nullptr, &o.hits);
        for (; looked < o.hits.size(); ++looked) {
            if (o.hits[looked].what != LB_HIT_STEP) continue;
            if (seen == before) a = (int64_t) o.hits[looked].at;
            if (seen == before + o.steps) b = (int64_t) o.hits[looked].at;
            ++seen;
        }
        if (! rec && seen >= before - 1) { rec = true; recAt = cf - heardAt; }
        if (a >= 0 && o.look.n == 0) { core.look(&o.look); lb_view_t v; core.view(2, &v); o.held = v.ar_on | v.ar_lat;
            uint8_t f[64] = {};                    // (and the black keys' that no note says: FREEZE, HALF SPEED, VINYL BREAK, GATE, FILTER, DUB)
            const int n = core.fnOn(f, 64);
            for (int k : { 4, 5, 6, 7, 9, 10 }) if (k < n && f[k] != 0) o.held |= 1 << (16 + k); }
        j.progress = juce::jlimit(0.0f, 1.0f, from + (to - from) * (float) seen / (float) (before + o.steps));
    }
    go(2 * EDGE, &o.lr, &o.st, &o.hits);
    o.start = a - recAt;
    o.next = b - recAt;
    core.heard(0);
    if (o.start < EDGE) return false;              // (never: a 16th is 2205 samples at the least)
    // the hits: from the loop's start
    std::vector<lb_hit_t> kept;
    for (auto h : o.hits)
        if (h.what != LB_HIT_STEP && (int64_t) h.at >= a && (int64_t) h.at < b) { h.at -= (uint32_t) a; kept.push_back(h); }
    std::stable_sort(kept.begin(), kept.end(), [](const lb_hit_t& x, const lb_hit_t& y) { return x.at < y.at; });
    o.hits = std::move(kept);
    o.gain = j.volume;
    return true;
}

// one round of a sound cut out of the music that goes on (channels ch of `x`'s stride): joined to itself, at the rate asked
static std::vector<float> round(const std::vector<float>& x, int stride, int first, int ch, int64_t start, int64_t len, int64_t next, double rate, float gain)
{
    const auto at = [&](int64_t i, int c) { return x[(size_t) (i * stride + first + c)] * gain; };
    std::vector<float> o((size_t) (len * ch));
    for (int64_t i = 0; i < len; ++i) for (int c = 0; c < ch; ++c) o[(size_t) (i * ch + c)] = at(start + i, c);
    // its end runs into its own start as the music ran into the next round (the same to a sample: the 16ths fall on whole ones); where the two differ (CHANCE, an
    // effect that turns on its own), the last 3 ms go over to what came before the start. (next: where the next round begins)
    constexpr int W = 132;
    float d = 1.0e9f;
    for (int slip = -1; slip <= 1; ++slip) {
        float e = 0.0f;
        for (int i = -4; i <= W; ++i) for (int c = 0; c < ch; ++c) e = juce::jmax(e, std::abs(at(next - i + slip, c) - at(start - i, c)));
        d = juce::jmin(d, e);
    }
    if (d > 1.0e-3f)
        for (int i = 1; i <= W; ++i) {
            const float g = 0.5f + 0.5f * std::cos(juce::MathConstants<float>::pi * (float) (i - 1) / (float) W);
            for (int c = 0; c < ch; ++c) { auto& v = o[(size_t) ((len - i) * ch + c)]; v += g * (at(start - i, c) - v); }
        }
    if (rate == SR) return o;
    const auto n = (int64_t) std::llround((double) len * rate / SR);
    const double ratio = (double) len / (double) n;
    std::vector<float> out((size_t) (n * ch)), L(1024), R(1024), in;
    SincResampler rs;
    rs.prepare(ratio, (int) len + 2 * EDGE);
    in.reserve((size_t) (2 * (len + 2 * EDGE)));
    for (int64_t i = -EDGE; i < len + EDGE; ++i) {  // (what is before its start is its end, what is after its end its start)
        const auto k = (size_t) (((i % len) + len) % len * ch);
        in.push_back(o[k]);
        in.push_back(o[k + (size_t) (ch - 1)]);
    }
    rs.push(in.data(), (int) (in.size() / 2));
    rs.pos += EDGE;
    for (int64_t i = 0; i < n; i += 1024) {
        const int m = (int) juce::jmin((int64_t) 1024, n - i);
        rs.process(ratio, L.data(), R.data(), m);
        for (int k = 0; k < m; ++k) { out[(size_t) ((i + k) * ch)] = L[(size_t) k]; if (ch > 1) out[(size_t) ((i + k) * ch + 1)] = R[(size_t) k]; }
    }
    return out;
}

bool Exporter::sound(Job& j)
{
    struct F { juce::String name; std::vector<float> x; int ch; };
    std::vector<F> fs;
    static const char* const PN[] = { "", " KICK", " DRUMS", " BREAK" };
    const auto& w = j.what;
    const int p0 = w.part == Apart ? 1 : w.part, p1 = w.part == Apart ? 3 : w.part;
    Sound a;
    if (w.part == All || ! w.effects) {
        if (! play(j, All, a, 0.0f, 0.95f)) return false;
        for (int p = p0; p <= p1; ++p)
            fs.push_back({ titleOf(j) + " " + bpmText(a.bpm) + " BPM" + PN[p], p == 0 ? round(a.lr, 2, 0, 2, a.start, a.len, a.next, w.rate, a.gain)
                                                                                     : round(a.st, 3, p - 1, 1, a.start, a.len, a.next, w.rate, a.gain), p == 0 ? 2 : 1 });
    } else
        for (int p = p0; p <= p1; ++p) {
            Sound b;
            if (! play(j, p, b, 0.95f * (float) (p - p0) / (float) (p1 - p0 + 1), 0.95f * (float) (p - p0 + 1) / (float) (p1 - p0 + 1))) return false;
            fs.push_back({ titleOf(j) + " " + bpmText(b.bpm) + " BPM" + PN[p] + " FX", round(b.lr, 2, 0, 2, b.start, b.len, b.next, w.rate, b.gain), 2 });
            a.bpm = b.bpm, a.len = b.len, a.steps = b.steps;
        }
    j.bpm = a.bpm;
    j.seconds = (double) a.len / SR;
    j.bars = a.steps / 16;
    float top = 0.0f;                              // (before the limiter a sound may go past full scale: all of them down by as much, together still the same mix)
    for (auto& f : fs) for (float v : f.x) top = juce::jmax(top, std::abs(v));
    const float db = top > 0.9999f ? std::ceil(juce::Decibels::gainToDecibels(top) * 10.0f + 0.1f) / 10.0f : 0.0f;
    if (db > 0.0f) for (auto& f : fs) for (auto& v : f.x) v *= juce::Decibels::decibelsToGain(-db);
    for (auto& f : fs) if (! write(j, f.name, f.x, f.ch, w.rate, true)) return false;
    j.said = patName + ", " + count(j.bars, "bar", "bars") + " at " + bpmText(a.bpm) + " BPM. " + (w.part == All ? "It loops without a gap." : about(w));
    if (db > 0.0f) j.said << " Turned down by " << juce::String(db, 1) << " dB, so that nothing clips.";
    if (w.kind == Loop && a.steps == 128) j.said << " A step plays one time in two: the loop is eight bars long, to hold both.";
    return true;
}

bool Exporter::kick(Job& j)
{
    juce::MemoryBlock b(core.kickSize(), true);
    auto* p = static_cast<uint8_t*>(b.getData());
    lb_model_t m;
    core.model(&m);
    if (! j.what.kick.isEmpty()) {
        if (j.what.kick.getSize() > b.getSize()) { j.said = "This kick comes from a newer LOAF BREAKER."; return false; }
        b.copyFrom(j.what.kick.getData(), 0, j.what.kick.getSize());
    } else if (! core.kickRead(nullptr, 0, j.what.at >= 0 ? j.what.at : m.kslot - 1, p)) return false;
    char t[32] = {};
    core.kickName(p, t, sizeof t);
    const juce::String name = juce::String(t).trim();
    std::vector<float> x;
    size_t n = 0, first = 0;
    constexpr float QUIET = 1.6e-5f;               // (-96 dB)
    bool cut = false;
    for (double secs : { 3.0, 12.0 }) {            // (a kick that isn't over by then rings on: a small fade where it is cut)
        x.assign((size_t) (2 * (int) (secs * SR)), 0.0f);
        if (! core.kickRender(p, x.data(), (uint32_t) (x.size() / 2))) return false;
        for (n = x.size() / 2; n > 0 && std::abs(x[2 * n - 1]) < QUIET && std::abs(x[2 * n - 2]) < QUIET;) --n;
        cut = n + 441 > x.size() / 2;
        if (! cut || j.stop.load()) break;
        j.progress = 0.4f;
    }
    while (first < n && x[2 * first] == 0.0f && x[2 * first + 1] == 0.0f) ++first;
    if (n <= first) { j.said = "This kick is silent."; return false; }
    x.erase(x.begin() + (long) (2 * n), x.end());
    x.erase(x.begin(), x.begin() + (long) (2 * first));
    n -= first;
    if (cut) for (size_t i = 0; i < 882 && i < n; ++i) for (size_t c = 0; c < 2; ++c) x[2 * (n - 1 - i) + c] *= (float) i / 882.0f;
    if (j.what.rate != SR) {
        const double ratio = SR / j.what.rate;
        const int out = (int) std::ceil((double) n / ratio);
        std::vector<float> L((size_t) out), R((size_t) out);
        x.resize(x.size() + 2 * 64, 0.0f);
        SincResampler rs;
        rs.prepare(ratio, (int) n + 64);
        rs.push(x.data(), (int) n + 64);
        rs.process(ratio, L.data(), R.data(), out);
        x.resize((size_t) (2 * out));
        for (size_t i = 0; i < (size_t) out; ++i) { x[2 * i] = L[i]; x[2 * i + 1] = R[i]; }
    }
    j.seconds = (double) x.size() / 2.0 / j.what.rate;
    if (! write(j, "LOAF BREAKER " + (name.isEmpty() ? juce::String("KICK") : name.startsWithIgnoreCase("KICK") ? name : "KICK " + name), x, 2, j.what.rate, false)) return false;
    j.said = (name.isEmpty() ? juce::String("The kick") : name) + ", " + juce::String(j.seconds, 2) + " seconds" + (cut ? ". It rings on for longer: it fades out there." : ", to its end.");
    return true;
}

juce::String Exporter::titleOf(const Job&) const { return "LOAF BREAKER " + patName; }

bool Exporter::write(Job& j, const juce::String& name, const std::vector<float>& x, int ch, double rate, bool loop)
{
    const auto f = j.dir.getChildFile(juce::File::createLegalFileName(name) + ".wav");
    const auto n = (int) (x.size() / (size_t) ch);
    std::unordered_map<juce::String, juce::String> md;
    if (loop) {                                    // (its tempo and its beats, as DAWs read them: the acid chunk; its two ends: smpl's)
        md[juce::WavAudioFormat::acidStretch] = "1";
        md[juce::WavAudioFormat::acidizerFlag] = "1";
        md[juce::WavAudioFormat::acidBeats] = juce::String(4 * j.bars);
        md[juce::WavAudioFormat::acidNumerator] = "4";
        md[juce::WavAudioFormat::acidDenominator] = "4";
        md[juce::WavAudioFormat::acidTempo] = juce::String(j.bpm, 4);
        md["NumSampleLoops"] = "1";
        md["Loop0Type"] = "0";
        md["Loop0Start"] = "0";
        md["Loop0End"] = juce::String(n - 1);
    } else
        md[juce::WavAudioFormat::acidOneShot] = "1";
    std::unique_ptr<juce::OutputStream> out(f.createOutputStream());
    if (out == nullptr) { j.said = "The file can't be written: " + f.getFullPathName(); return false; }
    juce::WavAudioFormat wav;
    auto wr = wav.createWriterFor(out, juce::AudioFormatWriterOptions().withSampleRate(rate).withNumChannels(ch).withBitsPerSample(24).withMetadataValues(md));
    if (wr == nullptr) return false;
    juce::AudioBuffer<float> b(ch, n);
    for (int c = 0; c < ch; ++c) for (int i = 0; i < n; ++i) b.setSample(c, i, x[(size_t) (i * ch + c)]);
    if (! wr->writeFromAudioSampleBuffer(b, 0, n) || ! wr->flush()) { j.said = "The disk is full: nothing was made."; return false; }
    wr.reset();
    j.files.add(f.getFullPathName());
    return true;
}

// ---- the notes: what the engine itself gave its voices, hit by hit (lbheard.c) ----

bool Exporter::notes(Job& j)
{
    Sound a;
    if (! play(j, All, a, 0.0f, 0.95f)) return false;
    j.bpm = a.bpm;
    j.seconds = (double) a.len / SR;
    j.bars = a.steps / 16;
    constexpr int PPQ = 960;
    const int total = a.steps * PPQ / 4;
    juce::MidiMessageSequence mt;
    const auto put = [&](int ch, int note, int on, int off) {
        mt.addEvent(juce::MidiMessage::noteOn(ch, note, (juce::uint8) 100), on);
        mt.addEvent(juce::MidiMessage::noteOff(ch, note), juce::jmax(on + 1, juce::jmin(off, total)));
    };
    const auto tick = [&](uint32_t at) { return (int) std::llround((double) at * total / (double) a.len); };
    // (a key held says its slice again when it is over, and the engine reads the notes once a block, 256 frames, after its millisecond: a slice is let go 7 ms before
    // the next, or its first moment would be heard again just before it)
    const int gap = (int) std::ceil(0.007 * a.bpm / 60.0 * PPQ);
    int back = 0, far = 0, tuned = 0, pitched = 0;
    for (size_t i = 0; i < a.hits.size(); ++i) {
        const auto& h = a.hits[i];
        const int t = tick(h.at);
        if (t >= total) continue;
        const bool slice = h.what == LB_HIT_SLICE || h.what == LB_HIT_RUN;
        int off = slice ? total : t + PPQ / 8;     // (a slice: until the next, or the silence; a drum: a 32nd, or until it is hit again)
        for (size_t k = i + 1; k < a.hits.size(); ++k) {
            const auto& g = a.hits[k];
            const bool other = slice ? g.what == LB_HIT_SLICE || g.what == LB_HIT_RUN || g.what == LB_HIT_REST : g.what == h.what;
            if (other && g.at > h.at) { off = juce::jmin(off, tick(g.at)); break; }
        }
        if (h.what == LB_HIT_RUN && off - t <= 2 * gap) continue;   // (it ran a hair past its end just before the next one's step: nothing of its own)
        if (slice) off -= gap;
        static const int NOTE[] = { 0, 36, 38, 42, 39, 46 };
        if (slice) {
            if (h.what == LB_HIT_SLICE && h.rev != 0) ++back;
            if (h.n > 15) { ++far; continue; }
            put(1, 48 + h.n, t, off);
            if (h.what == LB_HIT_SLICE) ++j.slices;
        } else if (h.what >= LB_HIT_KICK && h.what <= LB_HIT_OPEN) {
            put(10, NOTE[h.what], t, off);
            if (h.what == LB_HIT_KICK) { ++j.kicks; if (h.semi != 0) ++tuned; } else ++j.drums;
        }
    }
    for (int i = 0; i < juce::jmin(a.look.n, 32); ++i) if (a.look.s[i].slice >= 0 && a.look.s[i].pitch != 0) ++pitched;
    juce::MidiMessageSequence seq;
    seq.addEvent(juce::MidiMessage::textMetaEvent(3, titleOf(j)), 0.0);
    seq.addEvent(juce::MidiMessage::tempoMetaEvent((int) std::llround(60000000.0 / a.bpm)), 0.0);
    seq.addEvent(juce::MidiMessage::timeSignatureMetaEvent(4, 4), 0.0);
    // (at the same tick the notes that end come before those that begin: a slice played twice in a row is let go, then pressed)
    std::vector<juce::MidiMessage> ev;
    for (int i = 0; i < mt.getNumEvents(); ++i) ev.push_back(mt.getEventPointer(i)->message);
    std::stable_sort(ev.begin(), ev.end(), [](const auto& x, const auto& y) {
        return x.getTimeStamp() != y.getTimeStamp() ? x.getTimeStamp() < y.getTimeStamp() : x.isNoteOff() && y.isNoteOn(); });
    juce::MemoryOutputStream trk;
    int last = 0;
    const auto var = [&](int v) { uint8_t b[5]; int n = 0; do { b[n++] = (uint8_t) (v & 127); v >>= 7; } while (v > 0); while (n-- > 0) trk.writeByte((char) (b[n] | (n > 0 ? 128 : 0))); };
    const auto one = [&](const juce::MidiMessage& e, int t) { var(t - last); last = t; trk.write(e.getRawData(), (size_t) e.getRawDataSize()); };
    for (int i = 0; i < seq.getNumEvents(); ++i) one(seq.getEventPointer(i)->message, 0);
    for (auto& e : ev) one(e, (int) e.getTimeStamp());
    one(juce::MidiMessage::endOfTrack(), total);   // (the clip's length: the loop's, to the tick)
    const auto f = j.dir.getChildFile(juce::File::createLegalFileName(titleOf(j) + " " + bpmText(a.bpm) + " BPM") + ".mid");
    {
        juce::FileOutputStream out(f);
        if (out.failedToOpen()) { j.said = "The file can't be written: " + f.getFullPathName(); return false; }
        out.write("MThd", 4); out.writeIntBigEndian(6); out.writeShortBigEndian(0); out.writeShortBigEndian(1); out.writeShortBigEndian(PPQ);
        out.write("MTrk", 4); out.writeIntBigEndian((int) trk.getDataSize());
        out << trk;
        out.flush();
        if (out.getStatus().failed()) { j.said = "The disk is full: nothing was made."; return false; }
    }
    j.files.add(f.getFullPathName());
    juce::StringArray no;                          // what MIDI has no word for
    if (back > 0) no.add(count(back, "slice played backwards", "slices played backwards"));
    if (far > 0) no.add(count(far, "slice past the sixteenth", "slices past the sixteenth"));
    if (pitched > 0) no.add("the pitch of " + count(pitched, "step", "steps"));
    if (tuned > 0) no.add("the note of " + count(tuned, "kick", "kicks"));
    int fx = 0;
    for (int b = 0; b < 32; ++b) fx += a.held >> b & 1;
    if (fx > 0) no.add(count(fx, "effect held", "effects held"));
    j.lost = back + far + pitched + tuned + fx;
    j.said = patName + " as it plays, " + count(j.bars, "bar", "bars") + " at " + bpmText(a.bpm) + " BPM: " + count(j.slices, "slice", "slices") + ", " + count(j.kicks, "kick", "kicks") + ", "
           + count(j.drums, "drum hit", "drum hits") + ".";
    if (! no.isEmpty()) j.said << " MIDI can't carry " << (no.size() > 1 ? no.joinIntoString(", ", 0, no.size() - 1) + " and " + no[no.size() - 1] : no[0]) << ".";
    if (a.steps == 128) j.said << " A step plays one time in two: the clip is eight bars long, to hold both.";
    return true;
}
