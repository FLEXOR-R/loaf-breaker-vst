// Hear.h says what this is
#include "PluginProcessor.h"
#include "Hear.h"

static constexpr double SR = 44100.0;
static constexpr int64_t LEAD = 2 * 44100;        // (worked out that far ahead: another one can be made and wait for its beat meanwhile)
std::atomic<int> Hear::keepMs { 60000 };
static double nowMs() { return juce::Time::getMillisecondCounterHiRes(); }

Hear::Hear(LoafBreakerProcessor& p) : juce::Thread("LOAF BREAKER listening"), proc(p) {}
Hear::~Hear() { stopThread(4000); }

double Hear::aheadMs() const { return shown.load() == InTheBeat ? (double) (written.load() - proc.ahead.now()) * 1000.0 / SR : 0.0; }

void Hear::want(const LibSound& x)
{
    proc.ahead.wanted = true;
    {
        const juce::ScopedLock sl(askLock);
        ask = x;
        asked = 1;
        left = -1;
        askAt = nowMs();
        shown = Getting;
    }
    if (! isThreadRunning()) startThread(juce::Thread::Priority::high);
    notify();
}

void Hear::leave(After how)
{
    {
        const juce::ScopedLock sl(askLock);
        asked = 0;
        left = how;
    }
    if (how == AtOnce || ! proc.corePlays() || shown.load() == Alone) proc.hearOver({});
    if (isThreadRunning()) notify(); else shown = Nothing;
}

void Hear::run()
{
    double usedAt = nowMs();
    while (! threadShouldExit()) {
        if (asked == 0 && left < 0) wait(have || cur != nullptr ? 25 : 1000);
        if (threadShouldExit()) break;
        bool fresh = false;
        int bye = -1;
        {
            const juce::ScopedLock sl(askLock);
            if (asked) { snd = ask; asked = 0; have = fresh = true; left = -1; }
            else if (left >= 0) { bye = left; left = -1; }
        }
        const bool plays = proc.corePlays() && proc.dawState() != 1;   // (DAW mode, silent: nobody hears the loop, it is heard alone)
        if (fresh) goodbye = 0;
        if (bye >= 0) {
            have = false;
            if (cur == nullptr || bye == AtOnce || beatLen <= 0.0) { proc.ahead.letGo(proc.ahead.now()); cur = nullptr; shown = Nothing; }
            else {                               // (on a beat; a break's: when the loop has gone round, and what is left of a BLEND)
                const double at = (double) proc.ahead.now() + 0.03 * SR + (bye == OnceIn ? beatLen * 8.0 * (1.0 + juce::jmax(0, blend)) : 0.0);
                goodbye = (int64_t) (beat0 + beatLen * std::ceil((at - beat0) / beatLen)) - AheadBox::FADE;
                byeEpoch = proc.ahead.epoch.load() + 1u;   // (what is taken moves it once itself)
                if (bye == NextBeat) { proc.ahead.letGo(goodbye); }
            }
        }
        if (cur != nullptr && cur->st.load() == Ahead::Free) cur = nullptr;   // (let go of by the audio thread: stopped, or another core plays)
        if (! have && cur == nullptr && shown.load() == InTheBeat) shown = Nothing;
        if (cur != nullptr && goodbye != 0) {
            topUp();
            if ((int32_t) (proc.ahead.epoch.load() - byeEpoch) > 0 && goodbye > proc.ahead.now() + (int64_t) beatLen) {   // (a hand on something else already: the next beat)
                const double at = (double) proc.ahead.now() + 0.03 * SR;
                goodbye = (int64_t) (beat0 + beatLen * std::ceil((at - beat0) / beatLen)) - AheadBox::FADE;
            }
            if (proc.ahead.now() > goodbye - (int64_t) (0.2 * SR)) proc.ahead.letGo(goodbye);
        }
        if (have) {
            usedAt = nowMs();
            if (plays) {
                bool make = fresh || cur == nullptr;
                if (! fresh && nowMs() - lastMade < 200.0) make = false;
                else if (! make) {               // what it was made from moved: a hand, the DAW's notes, its tempo or its place
                    if ((int32_t) (proc.ahead.epoch.load() - s.epoch) > 0) make = true;
                    const uint64_t t = proc.ahead.tick.load();
                    if (ticks && (t >> 44) >= (s.tick >> 44)) {
                        const double should = (double) (s.tick & 0xFFFFFFFFFFFull) + spt * (double) ((t >> 44) - (s.tick >> 44));
                        if (std::abs((double) (t & 0xFFFFFFFFFFFull) - should) > 48.0) make = true;
                    }
                }
                if (make && begin()) shown = InTheBeat;
                else if (cur != nullptr) topUp();
            } else if (fresh) {
                proc.ahead.letGo(proc.ahead.now());
                cur = nullptr;
                once();
                shown = Alone;
            }
        } else if (cur == nullptr) {
            proc.ahead.wanted = false;
            if (core.loaded() && ! clean) ready();   // (nobody waits: clean for the next one)
            if (core.loaded() && nowMs() - usedAt > (double) keepMs.load()) drop();
        }
    }
    proc.ahead.letGo(proc.ahead.now());
}

bool Hear::ready()
{
    if (! core.loaded()) {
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
        for (auto& a : pool) a.f.assign((size_t) Ahead::N * Ahead::W, 0.0f);
        lr.assign(2 * 256, 0.0f);
        st.assign(3 * 256, 0.0f);
        vw = std::make_unique<lb_view_t>();
        made = true;
    } else if (! clean)
        core.init(0);                             // (what a copy of the state leaves out: the DELAY's line, empty again)
    clean = true;
    return true;
}

void Hear::drop()                                 // (every loop ahead is the writer's again: cur is none, and none waits)
{
    for (auto& a : pool) if (a.st.load() != Ahead::Free) return;
    core.unload();
    for (auto& a : pool) std::vector<float>().swap(a.f);
    s = {};
    clean = false;
    made = false;
}

bool Hear::seed()
{
    if (! proc.aheadSeed(s)) return false;
    if (s.bank != nullptr && s.bank != core.held()) core.give(s.bank);   // (breaks of the project's own)
    if (s.soundId != 0) core.twinPut(LB_TWIN_SOUND, s.sound.data());
    if (s.imageId != 0) core.twinPut(LB_TWIN_IMAGE, s.image.data());
    if (! core.twinPut(LB_TWIN_STATE, s.state.data())) return false;
    core.eyes(0);
    cf = (int64_t) s.frames;
    cms = (int64_t) s.ms;
    shift = 0;
    lb_model_t m;
    core.model(&m);
    const double bpm = juce::jlimit(40.0, 300.0, (double) m.bpm);
    beatLen = SR * 60.0 / bpm;
    spt = beatLen / 24.0;
    const auto t = (double) (s.tick & 0xFFFFFFFFFFFull);
    ticks = s.sync && s.playing && s.tick != 0 && (double) cf - t < 2.0 * spt;   // (the DAW's clock goes on as it goes)
    nextTick = t + spt;
    blend = 0;
    return true;
}

bool Hear::put()
{
    const auto* b = static_cast<const uint8_t*>(snd.block.getData());
    if (snd.kind == LibSound::Kick) return snd.block.getSize() >= core.kickSize() && core.kickPut(-1, b) != 0;
    if (snd.kind == LibSound::Drum) return snd.block.getSize() == core.drumSize() && core.drumPut(snd.sub, -1, b) != 0;
    if (snd.kind == LibSound::Pattern) {
        lb_seq_t q;
        core.seq(&q);
        return snd.block.getSize() == core.patSize() && core.chainDo(4, 0, 0, 0) != 0 && core.patPut(q.pat, b) != 0;   // (that one, round and round: no chain)
    }
    if (snd.kind == LibSound::Break) {
        if (snd.sub < 0 || snd.sub >= core.breaks()) return false;
        core.chainDo(4, 0, 0, 0);
        core.breakGo(snd.sub);
        return true;
    }
    return false;
}

void Hear::go(int64_t frames, Ahead* to)
{
    uint32_t pkt, ago;
    while (frames > 0) {                          // (as the processor's produceCore, to the sample)
        if (ticks && nextTick <= (double) cf) { core.midiIn(0x0Fu | 0xF8u << 8); nextTick += spt; }
        const int64_t nextMs = (cms + 1) * 441 / 10;
        if (cf >= nextMs) {
            core.ms(cms % 15 == 0 ? 1 : 0);
            cms++;
            while (core.midiOut(&pkt)) {}
            while (core.perfOut(&pkt, &ago)) {}
            continue;
        }
        int64_t m = juce::jmin(frames, (int64_t) 256, nextMs - cf);
        if (ticks) m = juce::jlimit((int64_t) 1, m, (int64_t) std::ceil(nextTick) - cf);
        core.audioEx(lr.data(), st.data(), (uint32_t) m);
        if (to != nullptr) {
            for (int64_t i = 0; i < m; ++i) {
                float* x = to->at(cf - shift + i);
                x[0] = lr[(size_t) (2 * i)], x[1] = lr[(size_t) (2 * i + 1)];
                for (int k = 0; k < 3; ++k) x[2 + k] = st[(size_t) (3 * i + k)];
            }
            to->to.store(cf - shift + m);
        }
        cf += m;
        frames -= m;
    }
}

bool Hear::begin()
{
    lastMade = nowMs();
    if (! ready()) return false;
    Ahead* w = nullptr;
    for (int k = 0; k < 200 && w == nullptr; ++k) {   // (three: the one heard, the one that waits, this one)
        for (auto& a : pool) if (a.st.load() == Ahead::Free && &a != cur) { w = &a; break; }
        if (w == nullptr) { if (threadShouldExit()) return false; sleep(2); }
    }
    clean = false;
    if (w == nullptr || ! seed() || ! s.playing) return false;
    lb_seq_t q;
    core.seq(&q);
    if (snd.kind == LibSound::Break) { core.view(5, vw.get()); blend = vw->sp_chg >= 2 ? 1 << (vw->sp_chg - 1) : 0; }
    int bars = juce::jmax(juce::jmax(q.bars[0], q.bars[1]), juce::jmax(q.bars[2], q.bars[3]));
    bool later = snd.kind == LibSound::Break;     // it comes in at the loop's end: gone there first, then heard where the loop is
    if (snd.kind == LibSound::Pattern) {
        lb_patinfo_t in {};
        if (snd.block.getSize() != core.patSize() || ! core.patInfo(static_cast<const uint8_t*>(snd.block.getData()), &in)) return false;
        bars = in.bars;
        later = in.brk != 0 || in.bseq != 0;
    }
    if (! put()) return false;
    if (later) {
        const int loop = bars > 2 ? 64 : 32;
        const int steps = (32 * (1 + blend) + loop - 1) / loop * loop;
        const auto n = (int64_t) std::llround(beatLen * 0.25 * steps);
        go(n, nullptr);
        shift = n;
    }
    w->gen = s.gen;
    w->to = cf - shift;
    // a beat late enough to be ready for, and a good piece after it
    const int64_t block = (int64_t) (proc.bufferMs() * SR / 1000.0);
    int64_t at = -1, was = cf - shift;
    int b16 = -1;
    beat0 = 0.0;
    while (! threadShouldExit() && cf - shift - (int64_t) s.frames < Ahead::N - 16384) {
        go(220, w);
        core.seq(&q);
        if (q.bar64 >= 0 && b16 >= 0 && q.bar64 / 4 != b16) {
            beat0 = (double) was;
            if (was - AheadBox::FADE > proc.ahead.now() + block + 256) { at = was; break; }
        }
        b16 = q.bar64 >= 0 ? q.bar64 / 4 : -1;
        was = cf - shift;
    }
    if (at < 0) return false;                     // (nothing plays, or it is too late for three seconds of it)
    go(juce::jmax((int64_t) 0, at + 8192 + 2 * block - (cf - shift)), w);
    w->begin = at;
    cur = w;
    begins = at;
    seeded = (int64_t) s.frames;
    written = w->to.load();
    proc.ahead.give(w);
    nLoops++;
    took = nowMs() - askAt;
    return true;
}

void Hear::topUp()
{
    const int64_t most = juce::jmin(proc.ahead.now() + LEAD, proc.ahead.now() + (int64_t) Ahead::N - 16384), have1 = cf - shift;
    if (have1 < most) go(juce::jmin(most - have1, (int64_t) 44100), cur);
    written = cur->to.load();
}

void Hear::once()                                 // stopped: it alone, once
{
    if (! ready() || ! seed()) return;
    std::vector<float> x;
    const auto* b = static_cast<const uint8_t*>(snd.block.getData());
    uint32_t n = 0;
    if (snd.kind == LibSound::Kick && snd.block.getSize() >= core.kickSize()) {
        x.resize(2 * 66150);
        n = core.kickRender(b, x.data(), 66150);
    } else if (snd.kind == LibSound::Drum && snd.block.getSize() == core.drumSize()) {
        x.resize(2 * 44100);
        n = core.drumRender(snd.sub, b, x.data(), 44100);
    } else if (snd.kind == LibSound::Pattern && snd.block.getSize() == core.patSize()) {
        x.resize(2 * 44100 * 12);
        n = core.patRender(b, x.data(), 44100 * 12);
    } else if (snd.kind == LibSound::Break && snd.sub < core.breaks()) {   // (a pattern with nothing in it but that break)
        lb_seq_t q;
        core.seq(&q);
        juce::MemoryBlock p(core.patSize());
        auto* pb = static_cast<uint8_t*>(p.getData());
        if (core.patPut(q.pat, nullptr) && core.patOwn(q.pat, 1, snd.sub + 1) && core.patRead(nullptr, 0, q.pat, pb)) {
            x.resize(2 * 44100 * 12);
            n = core.patRender(pb, x.data(), 44100 * 12);
        }
        clean = false;
    }
    x.resize(2 * (size_t) n);
    for (size_t i = 0, k = 441; i < k && 2 * k < x.size(); ++i)   // (a loop once round is cut where it would begin again: 10 ms)
        for (size_t c = 0; c < 2; ++c) x[x.size() - 2 * (i + 1) + c] *= (float) i / (float) k;
    took = nowMs() - askAt;
    const juce::ScopedLock sl(askLock);           // (let go of meanwhile, or another asked: not heard)
    if (n > 0 && ! asked && left < 0) proc.hearOver(std::move(x));
}
