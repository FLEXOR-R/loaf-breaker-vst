// LOAF BREAKER VST (28 Dec 2026): the silent core, the worker and the history (PluginProcessor.h says what each is).
// Whoever holds two locks takes them in this order: twinLock, histLock, jobLock, lock; dataLock, menuLock, xLock for a copy only.
#include "Served.h"
#include "Exporter.h"
#include "Fm1State.h"
#include "Fm1Ear.h"
#include "Fm1Live.h"
#include "HostSide.h"
#include "Library.h"
#include "OwnBreaks.h"

static double nowMs() { return juce::Time::getMillisecondCounterHiRes(); }
static juce::SpinLock startsLock;        // (a new FM-1's values: readStarts)
static std::shared_ptr<const LoafBreakerProcessor::Starts> startsRead;
static std::atomic<bool> startsTried { false };

// ---- from the core that plays (all under `lock`: the audio thread, or the window's timer while no audio runs) ----

bool LoafBreakerProcessor::pushClone(uint8_t tag)
{
    const bool hist = (tag & (TagBefore | TagAfter)) != 0;
    if (twinState.load() != 1 || freeQ.getNumReady() < (hist ? 1 : 2)) return false;   // (one buffer kept for the history)
    int i = -1;
    {
        const auto f = freeQ.read(1);
        if (f.blockSize1 > 0) i = freeI[f.startIndex1];
        else if (f.blockSize2 > 0) i = freeI[f.startIndex2];
    }
    if (i < 0) return false;
    Clone& c = clones[i];
    const uint64_t id = (uint64_t) coreGen.load() << 32 | core.twinSerial(LB_TWIN_SOUND);
    if ((id != soundGiven || soundAsk.load()) && ! soundFull.load()) {   // (another break, or more of it: its sound, once)
        core.twinTake(LB_TWIN_SOUND, soundBuf.data());
        soundBufId = soundGiven = id;
        soundAsk = false;
        soundFull.store(true);
    }
    core.twinTake(LB_TWIN_STATE, c.b.data());
    c.gen = coreGen.load();
    c.sound = id;
    c.cmds = cmdsDone * 2u + (tag == TagHand ? 1u : 0u);   // (after TagHand's, the next is looked at whole again: what the firmware does at its next frame is in it)
    c.ext = extDone;
    c.no = ++cloneNo;
    c.tag = tag;
    c.hands = gestHands;
    c.at = nowMs();
    const auto r = readyQ.write(1);
    if (r.blockSize1 > 0) readyI[r.startIndex1] = i;
    else if (r.blockSize2 > 0) readyI[r.startIndex2] = i;
    return true;
}

void LoafBreakerProcessor::gesture(uint8_t hands)   // a command comes: the state just before the first of them
{
    if (! gestOpen) {
        gestHands = 0;
        gestOpen = pushClone(TagBefore);
    }
    gestHands = (uint8_t) (gestHands | hands);
    gestLast = nowMs();
    cmdsDone++;
}

void LoafBreakerProcessor::gestureTick()     // (each block) the hand gone for a moment: the state it left
{
    if (gestOpen && heldOct == 0 && handsOn.load() <= 0 && nowMs() - gestLast > 450.0 && pushClone(TagAfter))
        gestOpen = false;
}

void LoafBreakerProcessor::runJob()
{
    if (auto* j = jobAsk.exchange(nullptr)) {
        j->fn(core, j->arg);
        j->done.store(true);             // (the last thing: the job is its asker's, gone right after)
    }
}

bool LoafBreakerProcessor::onCoreRaw(void (*fn)(Core&, void*), void* arg)
{
    const juce::ScopedLock jl(jobLock);
    CoreJob j { fn, arg };
    const double t0 = nowMs(), wait = juce::jlimit(20.0, 300.0, 3.0 * bufferMs() + 10.0);
    if (t0 - lastAudioMs.load() < wait) {   // audio runs: at the end of its block, never in its way
        jobAsk.store(&j);
        while (nowMs() - t0 < wait) {
            if (j.done.load()) return true;
            juce::Thread::sleep(1);
        }
        if (jobAsk.exchange(nullptr) == nullptr) {   // (taken just now)
            while (! j.done.load()) juce::Thread::sleep(1);
            return true;
        }
    }
    const juce::ScopedLock sl(lock);
    if (! ready || ! core.loaded()) return false;
    fn(core, arg);
    return true;
}

// ---- the silent core (twinLock held) ----

bool LoafBreakerProcessor::twinReady()
{
    if (twinState.load() == 2 && nowMs() < twinAgain) return false;
    if (twin.loaded()) return true;
    juce::String e;
    twinAgain = nowMs() + 10000.0;       // (29 Dec 2026: a disk that was full for a moment left the window without UNDO nor A | B for good: tried again)
    if (! twin.load(e)) { twinState = 2; return false; }
    twin.give(bankNow != nullptr ? bankNow : Core::plugins());
    twin.roles(1);
    twin.init(100);
    const size_t n = twin.twinSize(LB_TWIN_STATE);
    if (n == 0) { twin.unload(); twinState = 2; return false; }
    twinSound = twinImage = 0;
    soundAsk = true;
    if (askClone.b.empty()) {            // (the first time: its buffers, kept)
        for (auto& c : clones) c.b.resize(n);
        askClone.b.resize(n);
        soundBuf.resize(twin.twinSize(LB_TWIN_SOUND));
        imageBuf.resize(twin.twinSize(LB_TWIN_IMAGE));
        for (auto* v : { &stRaw, &stPlain, &stOut, &stA, &stB, &stC, &stD }) v->resize(twin.stateSize());
        for (int i = 0; i < NCLONE; ++i) freeClone(i);
    }
    twinState = 1;
    return true;
}

bool LoafBreakerProcessor::popClone(int& i)
{
    const auto r = readyQ.read(1);
    if (r.blockSize1 > 0) i = readyI[r.startIndex1];
    else if (r.blockSize2 > 0) i = readyI[r.startIndex2];
    else return false;
    return true;
}

void LoafBreakerProcessor::freeClone(int i)
{
    const auto w = freeQ.write(1);
    if (w.blockSize1 > 0) freeI[w.startIndex1] = i;
    else if (w.blockSize2 > 0) freeI[w.startIndex2] = i;
}

bool LoafBreakerProcessor::twinPut(const Clone& c)
{
    if (soundFull.load()) {              // (its break's sound first, when it is a new one)
        if (twin.twinPut(LB_TWIN_SOUND, soundBuf.data())) twinSound = soundBufId;
        soundFull.store(false);
    }
    return c.gen == coreGen.load() && twin.twinPut(LB_TWIN_STATE, c.b.data()) != 0;
}

bool LoafBreakerProcessor::freshTwin(bool image, bool* cut)
{
    if (! twinReady()) return false;
    bool img = false, open = false;
    uint64_t id = 0;
    auto take = [&](Core& c) {
        askClone.gen = coreGen.load();
        askClone.ext = extDone;
        askClone.no = ++cloneNo;
        askClone.hands = gestHands;
        askClone.sound = (uint64_t) askClone.gen << 32 | c.twinSerial(LB_TWIN_SOUND);
        c.twinTake(LB_TWIN_STATE, askClone.b.data());
        if (image) {
            id = (uint64_t) askClone.gen << 32 | c.twinSerial(LB_TWIN_IMAGE);
            if (id != twinImage) { c.twinTake(LB_TWIN_IMAGE, imageBuf.data()); img = true; }
        }
        open = gestOpen;
        if (cut != nullptr) gestOpen = false;
    };
    if (! onCore(take)) return false;
    if (cut != nullptr) *cut = open;
    if (img && twin.twinPut(LB_TWIN_IMAGE, imageBuf.data())) twinImage = id;
    return twinPut(askClone);
}

// (28 Dec 2026) for the library's own core (Hear.cpp): the one that plays as it is between two blocks, and where it is
bool LoafBreakerProcessor::aheadSeed(AheadSeed& s)
{
    const bool sync = params.getRawParameterValue("sync")->load() > 0.5f;
    Core::Bank bank;                     // (none yet: nothing for the audio thread to let go of)
    auto take = [&](Core& c) {
        bank = c.held();
        s.gen = coreGen.load();
        s.epoch = aheadEpoch();
        s.frames = coreFrames;
        s.ms = coreMsDone;
        s.tick = ahead.tick.load();
        s.sync = sync;
        s.playing = c.playing() != 0;
        c.twinTake(LB_TWIN_STATE, s.state.data());
        const auto id = [&](int what) { return (uint64_t) (s.gen + 1u) << 32 | c.twinSerial(what); };
        if (const auto i = id(LB_TWIN_SOUND); i != s.soundId) { c.twinTake(LB_TWIN_SOUND, s.sound.data()); s.soundId = i; }
        if (const auto i = id(LB_TWIN_IMAGE); i != s.imageId) { c.twinTake(LB_TWIN_IMAGE, s.image.data()); s.imageId = i; }
    };
    if (! onCore(take)) return false;
    s.bank = std::move(bank);
    return true;
}

bool LoafBreakerProcessor::swapBreaks(const Core::Bank& next, const std::function<void()>& f)
{
    const juce::ScopedLock tl(twinLock);
    if (next != bankNow) {
        histDrain();                     // (what was taken from the core before)
        if (twin.loaded()) twin.give(next);   // (first: it is told of the new numbers with the core's next copy)
        auto b = next;
        bool ok = false;                 // (an FM-1's own breaks, brought with its backup, come after the bank's: they would change numbers)
        auto swap = [&](Core& c) { if (c.breaks() == Core::slots(c.held())) ok = c.swapTo(b); aheadRt++; };
        if (! onCore(swap) || ! ok) {
            if (twin.loaded()) twin.give(bankNow);
            return false;
        }
        bankNow = next;                  // (b is the one of before now, let go of at the end)
        histDrain();
        if (freshTwin(false)) bankWas.reset(); else bankWas = b;
    }
    if (f) f();
    if (twin.loaded() || freshTwin(false)) readBreaks(twin);
    else { const juce::ScopedLock sl(lock); readBreaks(core); }
    return true;
}

void LoafBreakerProcessor::breaksChanged()
{
    if (library) library->look();
    dirtyMark.mark();
}

template <class F> bool LoafBreakerProcessor::onSilent(bool image, F f)
{
    ++twinAsked;
    const juce::ScopedLock tl(twinLock);
    --twinAsked;
    if (freshTwin(image)) { f(twin); return true; }
    const juce::ScopedLock sl(lock);     // (no silent core: in the one that plays, as until 0.9.138)
    if (! ready || ! core.loaded()) return false;
    f(core);
    return true;
}

bool LoafBreakerProcessor::silent(bool image, const std::function<void(Core&)>& f) { return onSilent(image, f); }

bool LoafBreakerProcessor::hand(const juce::String& step, const std::function<bool(Core&)>& f)
{
    if (step.isNotEmpty()) editName(step);
    bool ok = false;
    auto g = [&](Core& c) { gesture(2); ok = f(c); };
    return onCore(g) && ok;
}

juce::MemoryBlock LoafBreakerProcessor::silentImage(Core& c)
{
    juce::MemoryBlock b;
    c.save();
    b.setSize(c.flashSize());
    c.flashGet(static_cast<uint8_t*>(b.getData()), (uint32_t) b.getSize());
    return b;
}

// ---- the worker ----

void LoafBreakerProcessor::work(Worker& t)
{
    uint32_t cmds = 0;                   // (a hand turns: looked at three times as often, for half a second)
    double handAt = -1e9;
    while (! t.threadShouldExit()) {
        const bool seen = windows.load() > 0, on = seen || ctlWant.load();
        t.wait(seen && nowMs() - handAt < 500.0 ? 2 : on ? 6 : readyQ.getNumReady() > 0 ? 20 : 400);
        if (t.threadShouldExit()) break;
        if (! ready) continue;
        if (twinState.load() != 1) {
            if (! on) continue;
            const juce::ScopedLock tl(twinLock);
            if (! twinReady()) continue;
        }
        if (twinState.load() != 1) continue;   // (all is done in the core that plays: coreMs)
        if (! seen) sv->openAt = 0.0;
        else if (sv->openAt == 0.0) sv->openAt = nowMs();
        else if (want.load() != 0 && ! startsTried.load() && nowMs() - sv->openAt > 3000.0) readStarts();
        for (int h = 0; h < 4; ++h)
            if (histAsk[h].load() > 0) { histAsk[h]--; histDo(h + 1); --h; }
        const juce::ScopedLock tl(twinLock);
        for (int i; popClone(i); freeClone(i)) {
            const Clone& c = clones[i];
            const bool last = readyQ.getNumReady() == 0;
            if ((! last && (c.tag & (TagBefore | TagAfter)) == 0) || ! twinReady() || ! twinPut(c)) continue;
            if (c.tag & (TagBefore | TagAfter)) {
                histClone(c);
                if (! last || ! seen || ! twinPut(c)) continue;
            }
            if (! seen) continue;
            serveWindow(twin, c.cmds, twinSound == c.sound, c.at);
            servePictures(twin);
            if (cmds != c.cmds / 2u) cmds = c.cmds / 2u, handAt = nowMs();
            // (29 Dec 2026: one a round, 30 a second, the window opened with its twenty kicks was 0.8 s without all its waves)
            while (drawPictures(twin, c.cmds) && readyQ.getNumReady() == 0 && twinAsked.load() == 0 && ! t.threadShouldExit()) {}
            if (c.tag == 0 && ++sv->evalAge >= 8) {   // (four times a second)
                sv->evalAge = 0;
                const juce::ScopedLock hl(histLock);
                if ((histLate || askedBreak.load() >= 0) && ! histOpen) { histNow(); histEval(c.ext); }
            }
        }
    }
}

// where the music is, out of what the FM-1's pages say, and those pages without it: a number that moved while nothing but the playhead did had the
// window drawn whole 30 times a second (28 Dec 2026)
using Bt = LoafBreakerProcessor::Beat;
static void still(lb_model_t& m, Bt& b)
{
    b.playing = m.playing, b.step = m.step, b.bar16 = m.bar16, b.slice = m.slice, b.pos = m.pos, b.chainAt = m.ch_at;
    m.step = m.bar16 = m.slice = m.ch_at = -1, m.pos = 0.0f;
}
static void still(lb_seq_t& q, Bt& b) { b.bar64 = q.bar64, b.bstep = q.bstep, q.bar64 = q.bstep = -1; }
static void still(lb_bseq_t& q, Bt& b) { for (int l = 0; l < 5; ++l) b.bseq[l] = q.head[l], q.head[l] = -1; }
static void still(lb_view_t& v, Bt& b)
{
    if (v.kind == 3) b.motion = v.mo_pos, v.mo_pos = -1;
    if (v.kind == 4) b.chaos = v.ch_step, v.ch_step = -1;
    if (v.kind == 6) b.drop = v.dr_prog, v.dr_prog = 0.0f;
    if (v.kind == 7) b.stepPage = v.stp_head, v.stp_head = -1;
}

// all that the window reads, looked at 30 times a second in a core made the same as the one that plays (`at`: when it was so); each piece handed over
// in a moment, its number moved only when it changed
void LoafBreakerProcessor::serveWindow(Core& c, uint32_t cmds, bool soundThere, double at)
{
    Served& v = *sv;
    const int kw = kkWant.load(), vk = viewWanted.load();
    const uint32_t w = want.load();
    const bool again = v.cmds != cmds;   // (an edit since: the windows of before told all again, they draw over what they have)
    v.cmds = cmds;
    c.model(&v.m);
    const bool haveKk = kw >= 0 && c.keyKnobs(kw >> 5, kw & 31, &v.kk) != 0;   // the key looked at: its settings
    c.seq(&v.q);
    const bool oldB = bseqWanted.load(), wantB = oldB || (w & PcBseq) != 0;
    if (wantB) c.bseq(&v.bq);            // (HOME › BRK SEQ shown: its grid)
    if (vk > 0) c.view(vk, &v.vw);       // (a page's own view shown)
    const bool wantP = again || ++v.patsAge >= 30 || v.q.pat != v.lastPat;   // (a second, an edit, another pattern)
    if (wantP) {
        c.patterns(v.pats.b);
        if (w & PcOwns) c.patOwns(v.owns.b);
        v.patsAge = 0, v.lastPat = v.q.pat;
    }
    const bool wantT = tracksWanted.load() && (v.tracksCmds != cmds || ++v.tracksAge >= 4);
    if (wantT) {                         // (the arranger shown: the tracks 7 times a second)
        for (int t = 0; t < 8; ++t) c.track(t, &v.tr.t[t]);
        v.tracksCmds = cmds, v.tracksAge = 0;
    }
    {
        const juce::SpinLock::ScopedLockType sl(dataLock);
        tModel.put(v.m, again);
        if (haveKk) tKey.put(v.kk, again);
        tSeq.put(v.q, again);
        if (oldB) tBseq.put(v.bq, again);
        if (vk > 0) tView.put(v.vw, again);
        if (wantP) tPats.put(v.pats);
        if (wantT) tTracks.put(v.tr, again);
    }
    serveNew(c, w, wantP, at);
    // the page as menus: scanned again when a hand has turned something, or every few frames; then the lists asked for
    if (v.partsCmds != cmds || ++v.partsAge >= 4) {
        v.nParts = c.scan(v.parts, MAX_PARTS);
        if (v.partsCmds != cmds || ++v.fxAge >= 4) {   // (an effect's page: the effects PRESETS goes through, twice a second)
            v.nFx = c.fxList(v.fx, 32, &v.fxCur);
            v.fxAge = 0;
        }
        v.partsCmds = cmds, v.partsAge = 0;
        const juce::SpinLock::ScopedLockType tl(menuLock);
        if (again || nParts != v.nParts || nFx != v.nFx || fxCur != v.fxCur || std::memcmp(fxNames, v.fx, sizeof fxNames) != 0
            || std::memcmp(partsBuf, v.parts, sizeof(lb_part_t) * (size_t) v.nParts) != 0) {
            std::memcpy(partsBuf, v.parts, sizeof(lb_part_t) * (size_t) v.nParts);
            std::memcpy(fxNames, v.fx, sizeof fxNames);
            nParts = v.nParts, nFx = v.nFx, fxCur = v.fxCur;
            partsSerial++;
        }
    }
    for (int k = 0; k < 3; ++k) {
        OptAsk a;
        {
            const juce::SpinLock::ScopedLockType tl(menuLock);
            if (nAsks <= 0) break;
            a = asks[0];
            for (int i = 1; i < nAsks; ++i) asks[i - 1] = asks[i];
            nAsks--;
        }
        const bool ok = a.part < v.nParts && std::strcmp(v.parts[a.part].part, a.pname) == 0
                        && std::strcmp(v.parts[a.part].kname[a.knob & 3], a.kname) == 0 && c.options(a.part, a.knob, &v.o) > 0;
        const juce::SpinLock::ScopedLockType tl(menuLock);
        auto& r = answers[a.id % 16];
        r.id = a.id;
        r.ok = ok;
        if (ok) r.o = v.o;
    }
    if (xOn.load()) serveX(c, cmds);
    const uint64_t ws = (uint64_t) coreGen.load() << 32 | c.twinSerial(LB_TWIN_SOUND);
    if (soundThere && ws != v.wave) {    // another break: its waveform, once
        float sl[32];
        int ns = 0;
        v.w.cols.resize(4 * WAVE_COLS);
        c.wave(v.w.cols.data(), WAVE_COLS, sl, &ns);
        v.w.slices.assign(sl, sl + ns);
        v.w.mm.resize(2 * WAVE_COLS);
        c.waveMM(v.w.mm.data(), WAVE_COLS);
        v.wave = ws;
        const juce::SpinLock::ScopedLockType tl(dataLock);
        std::swap(waveBuf.cols, v.w.cols), std::swap(waveBuf.slices, v.w.slices), std::swap(waveBuf.mm, v.w.mm);
        waveBuf.serial++;
    }
}

// the one window's own pieces (28 Dec 2026): those it shows (`want`), their places in the beat
void LoafBreakerProcessor::serveNew(Core& c, uint32_t w, bool pats, double at)
{
    if (w == 0) return;
    Served& v = *sv;
    Beat b;
    still(v.m, b), still(v.q, b);
    if (w & PcBseq) still(v.bq, b);
    for (int k = 0; k < 8; ++k)
        if (w & PcView << k) {
            c.view(k == 1 ? 0x202 : k == 7 ? 0x102 : k + 1, &v.page[k]);
            still(v.page[k], b);
        }
    if (w & PcChains) {
        c.chains(&v.chains);
        b.chain = v.chains.run, b.chainPos = v.chains.pos, b.chainRound = v.chains.round;
        v.chains.pos = v.chains.round = 0;
    }
    if (w & PcDrop) {
        c.drop(&v.drop);
        b.drop = v.drop.prog, v.drop.prog = 0.0f;
    }
    if (w & PcKKeys) c.kkeys(&v.kkeys);
    if (w & PcLook) {
        c.look(&v.look);
        b.look = v.look.head, v.look.head = -1;
    }
    if (w & PcFns) v.fns.n = c.fnOn(v.fns.on, (int) sizeof v.fns.on);
    if (w & PcShaper) v.shaper.on = c.wt(v.shaper.y, v.shaper.hit, 81, v.shaper.table, v.shaper.place, (int) sizeof v.shaper.table), c.wtShapes(&v.shaper.each[0][0], 41);
    if ((w & PcTwenty) && &c == &twin && c.kickName != nullptr && c.kickRead != nullptr) {   // (never where the sound is made: without a silent core the window asks, as before)
        std::memset(&v.twenty, 0, sizeof v.twenty);
        v.blob.resize(juce::jmax(v.blob.size(), (size_t) c.kickSize()));
        for (int k = 0; k < 20; ++k)
            if (c.kickRead(nullptr, 0, k, v.blob.data()) != 0) c.kickName(v.blob.data(), v.twenty.name[k], sizeof v.twenty.name[k]), v.twenty.crc[k] = c.pieceCrc(v.blob.data());
        v.twenty.there = 1;
    }
    b.len = (float) c.get(3);
    for (int k = 0; k < 3; ++k)
        if (w & PcEq << k) {
            v.eq.on = c.xCurve(k, v.eq.db, EQ_N);
            const juce::SpinLock::ScopedLockType sl(dataLock);
            tEq[k].put(v.eq);
        }
    const juce::SpinLock::ScopedLockType sl(dataLock);
    tModelStill.put(v.m);
    tSeqStill.put(v.q);
    if (w & PcBseq) tBseqStill.put(v.bq);
    for (int k = 0; k < 8; ++k) if (w & PcView << k) tPage[k].put(v.page[k]);
    if (w & PcChains) tChains.put(v.chains);
    if (w & PcDrop) tDrop.put(v.drop);
    if (w & PcKKeys) tKKeys.put(v.kkeys);
    if (w & PcLook) tLook.put(v.look);
    if (w & PcFns) tFns.put(v.fns);
    if (w & PcShaper) tShaper.put(v.shaper);
    if ((w & PcTwenty) && v.twenty.there) tTwenty.put(v.twenty);
    if (pats && (w & PcOwns)) tOwns.put(v.owns);
    b.at = tBeat.v.at;                   // (when it was so is nothing new by itself)
    if (std::memcmp(&b, &tBeat.v, sizeof b) != 0) { b.at = at; tBeat.put(b); }
}

// the settings shown, by address; then the lists and the sentences asked for
void LoafBreakerProcessor::serveX(Core& c, uint32_t cmds)
{
    Served& v = *sv;
    const int pa = xPartsAsk.exchange(0);
    int n;
    bool says, asked, askedSay;
    {
        const juce::SpinLock::ScopedLockType tl(xLock);
        n = xN, says = xSayOn, asked = xNew, askedSay = xSayNew;
        std::memcpy(v.ads, xAds, sizeof(lb_xaddr_t) * (size_t) n);
    }
    if (n > 0) c.xRead(v.ads, n, v.vals);
    const bool moved = asked || std::memcmp(v.vals, v.lastVals, sizeof(lb_xknob_t) * 4u * (size_t) n) != 0;
    // (why a knob isn't heard hangs on others: looked at when any moved, after an edit, and three times a second)
    const bool look = says && n > 0 && (moved || askedSay || v.saysCmds != cmds || ++v.saysAge >= 10);
    if (look) {
        c.xSay(v.ads, n, v.says);
        v.saysCmds = cmds, v.saysAge = 0;
    }
    const bool said = look && (askedSay || std::memcmp(v.says, v.lastSays, sizeof(lb_xsay_t) * (size_t) n) != 0);
    {
        const juce::SpinLock::ScopedLockType tl(xLock);
        if (n == xN && std::memcmp(v.ads, xAds, sizeof(lb_xaddr_t) * (size_t) n) == 0) {   // (what it shows hasn't changed since)
            if (moved) {
                std::memcpy(xVals, v.vals, sizeof(lb_xknob_t) * 4u * (size_t) n);
                std::memcpy(v.lastVals, v.vals, sizeof(lb_xknob_t) * 4u * (size_t) n);
                xNew = false;
                xSerial++;
            }
            if (said) {
                std::memcpy(xSays, v.says, sizeof(lb_xsay_t) * (size_t) n);
                std::memcpy(v.lastSays, v.says, sizeof(lb_xsay_t) * (size_t) n);
                xSayNew = false;
                xSaySerial++;
            }
        }
    }
    for (int k = 0; k < 3; ++k) {
        XAsk a;
        {
            const juce::SpinLock::ScopedLockType tl(xLock);
            if (xNasks <= 0) break;
            a = xAsks[0];
            for (int i = 1; i < xNasks; ++i) xAsks[i - 1] = xAsks[i];
            xNasks--;
        }
        char t[sizeof XAnswer::say] {};
        bool ok;
        if (a.what == AskSay) ok = c.xVsay(a.a, a.knob, t, (int) sizeof t) > 0;
        else if (a.what == AskList) ok = c.xList(a.a, a.knob, &v.l) > 0;
        else {
            char names[64][16] {};
            int cur = -1;
            v.l.o.n = juce::jlimit(0, 64, c.xFxList(a.a, names, 64, &cur));
            v.l.o.wrap = v.l.o.more = 0;
            for (int i = 0; i < v.l.o.n; ++i) std::memcpy(v.l.o.v[i], names[i], juce::jmin(sizeof v.l.o.v[i], sizeof names[i]));
            v.l.at[0] = (float) cur;
            ok = v.l.o.n > 0;
        }
        const juce::SpinLock::ScopedLockType tl(xLock);
        auto& r = xAnswers[a.id % XASKS];
        r.id = a.id;
        r.ok = ok;
        if (a.what == AskSay) std::memcpy(r.say, t, sizeof t);
        else if (ok) r.l = v.l;
    }
    for (int w = 0; w < 4; ++w)
        if (pa >> w & 1) {
            const int k = c.xParts(w, v.xp, 64);
            const juce::SpinLock::ScopedLockType tl(xLock);
            std::memcpy(xPartBuf[w], v.xp, sizeof(lb_xpart_t) * (size_t) juce::jlimit(0, 64, k));
            xPartN[w] = juce::jlimit(0, 64, k);
        }
}

// ---- the pictures asked by PicAsk (28 Dec 2026): the sound itself played once, unheard, and looked at ----
static uint64_t hashOf(const void* p, size_t n, uint64_t h = 1469598103934665603ull)
{
    for (auto* b = static_cast<const uint8_t*>(p); n > 0; --n) h = (h ^ *b++) * 1099511628211ull;
    return h;
}
uint64_t LoafBreakerProcessor::PicAsk::key() const
{
    const int a[4] = { of, i + (part << 8), ms, n };
    const uint64_t h = hashOf(a, sizeof a);
    return of == Block && block != nullptr ? hashOf(block->getData(), block->getSize(), h) : h;
}

// the kick in hand with one layer left (28 Dec 2026, the picture's PARTS): the others' LEVEL at 0 in the silent core, read, and the kick put back as it was
static void alone(Core& c, int slot, int part, std::vector<uint8_t>& blob)
{
    static const uint8_t LAYER[4][2] = { { 68, 70 }, { 69, 0 }, { 71, 0 }, { 75, 0 } };
    const auto whole = blob;
    for (int j = 0; j < 4; ++j)
        for (uint8_t a : LAYER[j]) if (j != part - 1 && a != 0) c.xPut({ 1, a, 0, 0 }, 0, 0.0f, 400, nullptr);
    if (c.kickRead(nullptr, 0, slot, blob.data()) == 0) blob = whole;
    c.kickPut(-1, whole.data());
}

// .. with another BASE or another DIRT (2 Jan 2027, the clear window's tiles): turned there in the silent core, read, and the kick put back as it was
static void worded(Core& c, int slot, int word, std::vector<uint8_t>& blob)
{
    const auto whole = blob;
    const int k = word >= 32 ? 1 : 0, i = word & 31;
    auto l = std::make_unique<lb_xlist_t>();
    if (c.xList == nullptr || c.xPick == nullptr || ! c.xList({ 1, 65, 0, 0 }, k, l.get()) || i >= l->o.n) return;
    c.xPick({ 1, 65, 0, 0 }, k, l->o.v[i], nullptr);
    if (c.kickRead(nullptr, 0, slot, blob.data()) == 0) blob = whole;
    c.kickPut(-1, whole.data());
}

static void measure(LoafBreakerProcessor::Pic& p)   // its peak and its length
{
    for (int i = 0; i < p.n; ++i) p.peak = juce::jmax(p.peak, -p.c[(size_t) i * 5], p.c[(size_t) i * 5 + 1]);
    for (int i = p.n; --i >= 0 && p.len == 0;)
        if (juce::jmax(-p.c[(size_t) i * 5], p.c[(size_t) i * 5 + 1]) > p.peak * 0.005f) p.len = p.ms * (i + 1) / p.n;
}

// lr: `frames` of it, stereo; the bands as the FM-1's own coloured waves have them (kick_rgb: under 200 Hz, between, over 2.5 kHz, each followed 15 ms down)
std::shared_ptr<LoafBreakerProcessor::Pic> soundPicture(const float* lr, int frames, int ms, int n)
{
    auto p = std::make_shared<LoafBreakerProcessor::Pic>();
    p->ms = ms, p->n = n;
    p->c.assign((size_t) n * 5, 0.0f);
    float l1 = 0.0f, l2 = 0.0f, e[3] = {};
    for (int i = 0; i < n; ++i) {
        const int a = (int) ((int64_t) frames * i / n), b = juce::jmax(a + 1, (int) ((int64_t) frames * (i + 1) / n));
        float* o = p->c.data() + i * 5;
        o[0] = 9.0f, o[1] = -9.0f;
        for (int k = a; k < b && k < frames; ++k) {
            const float x = 0.5f * (lr[2 * k] + lr[2 * k + 1]);
            o[0] = juce::jmin(o[0], x), o[1] = juce::jmax(o[1], x);
            l1 += (x - l1) * 0.0285f, l2 += (x - l2) * 0.356f;
            const float d[3] = { std::abs(l1), std::abs(l2 - l1), std::abs(x - l2) };
            for (int j = 0; j < 3; ++j) { e[j] = d[j] > e[j] ? d[j] : e[j] * 0.9985f; o[2 + j] = juce::jmax(o[2 + j], e[j]); }
        }
        if (o[1] < o[0]) o[0] = o[1] = 0.0f;
    }
    measure(*p);
    return p;
}

void LoafBreakerProcessor::picsWant(const std::vector<PicAsk>& a)
{
    auto b = a;
    for (auto& q : b) q.ms = juce::jlimit(20, 4000, q.ms), q.n = juce::jlimit(8, 2000, q.n);
    std::stable_partition(b.begin(), b.end(), [](const PicAsk& q) { return q.of == PicAsk::InHand; });   // (the kick in hand waits behind none)
    const juce::SpinLock::ScopedLockType sl(picLock);
    picAsks.swap(b);
}
bool LoafBreakerProcessor::picsIfNew(uint32_t& serial, std::map<uint64_t, std::shared_ptr<const Pic>>& out)
{
    const juce::SpinLock::ScopedLockType sl(picLock);
    if (serial == picsSerial) return false;
    out = picGot;
    serial = picsSerial;
    return true;
}

// at most one drawn a call (a kick of 1.5 s takes 18 ms), the first asked first
bool LoafBreakerProcessor::drawPictures(Core& c, uint32_t cmds)
{
    Served& v = *sv;
    {
        const juce::SpinLock::ScopedLockType sl(picLock);
        v.asks = picAsks;
    }
    if (v.asks.empty()) { if (! v.drawn.empty()) { v.drawn.clear(); const juce::SpinLock::ScopedLockType sl(picLock); picGot.clear(); } return false; }
    // what each sound is now: looked at after an edit, else once a second
    const size_t kn = c.kickSize(), dn = c.drumSize();
    v.blob.resize(juce::jmax(kn, dn, (size_t) 1));
    const bool look = v.picCmds != cmds || ++v.picAge >= 30;
    if (look) {
        v.picCmds = cmds, v.picAge = 0;
        bool mem = false, dr[3] = {};
        for (auto& q : v.asks) { mem = mem || q.of == PicAsk::Memory; if (q.of == PicAsk::Drum) dr[juce::jlimit(1, 3, q.i) - 1] = true; }
        for (int k = 0; k < 20; ++k)
            if (mem || k == v.m.kslot - 1) v.kickIs[k] = c.kickRead(nullptr, 0, k, v.blob.data()) ? hashOf(v.blob.data(), kn) : 0;
        for (int d = 0; d < 3; ++d)
            if (dr[d]) v.drumIs[d] = dn > 0 && c.drumRead(d, -1, v.blob.data()) ? hashOf(v.blob.data(), dn, 7) : (uint64_t) c.picSig(d + 1) << 8 | 1u;
    }
    const int beat = juce::roundToInt(v.m.bpm * 10.0f);
    bool news = false, more = false;
    std::map<uint64_t, std::shared_ptr<const Pic>> got;
    std::set<uint64_t> used;
    for (auto& q : v.asks) {
        const int slot = juce::jlimit(0, 19, q.of == PicAsk::InHand ? v.m.kslot - 1 : q.i), d = juce::jlimit(1, 3, q.i) - 1;
        uint64_t id = q.of == PicAsk::Drum ? v.drumIs[d] : q.of != PicAsk::Block ? v.kickIs[slot]
                      : q.block != nullptr && q.block->getSize() == kn ? hashOf(q.block->getData(), kn) : 0;
        if (id == 0) continue;           // (none there)
        const int sz[3] = { q.ms, q.n, q.of == PicAsk::InHand ? beat + (q.part << 20) : 0 };   // (a kick whose SUB or tail follows the tempo)
        id = hashOf(sz, sizeof sz, id);
        used.insert(id);
        auto it = v.drawn.find(id);
        if (it == v.drawn.end() && news) more = true;
        else if (it == v.drawn.end()) {
            const int f = (int) ((int64_t) q.ms * 441 / 10);
            v.lr.assign((size_t) f * 2, 0.0f);
            std::shared_ptr<Pic> p;
            if (q.of != PicAsk::Drum) {
                if (q.of == PicAsk::Block ? q.block != nullptr : c.kickRead(nullptr, 0, slot, v.blob.data()) != 0) {
                    if (q.of == PicAsk::InHand && q.part > 0 && q.part <= 4) alone(c, slot, q.part, v.blob);
                    if (q.of == PicAsk::InHand && q.part >= PicAsk::WORDED) worded(c, slot, q.part - PicAsk::WORDED, v.blob);
                    c.kickRender(q.of == PicAsk::Block ? static_cast<const uint8_t*>(q.block->getData()) : v.blob.data(), v.lr.data(), (uint32_t) f);
                    p = soundPicture(v.lr.data(), f, q.ms, q.n);
                }
            } else if (dn > 0 && c.drumRead(d, -1, v.blob.data()) && c.drumRender(d, v.blob.data(), v.lr.data(), (uint32_t) f) > 0)
                p = soundPicture(v.lr.data(), f, q.ms, q.n);
            else {                       // (a core that can't play a drum alone: its own picture of it)
                std::vector<float> t((size_t) q.n * 5);
                if (c.pic(d + 1, q.n, q.ms, t.data())) {
                    p = std::make_shared<Pic>();
                    p->ms = q.ms, p->n = q.n;
                    p->c.resize(t.size());
                    for (int i = 0; i < q.n; ++i) {
                        const float* a = t.data() + i * 5;
                        float* o = p->c.data() + i * 5;
                        o[0] = -a[4], o[1] = a[4], o[2] = a[1], o[3] = a[2], o[4] = a[3];
                    }
                    measure(*p);
                }
            }
            if (p != nullptr) it = v.drawn.emplace(id, std::move(p)).first, news = true;
        }
        if (it != v.drawn.end()) got[q.key()] = it->second;
    }
    if (v.drawn.size() > 160) for (auto it = v.drawn.begin(); it != v.drawn.end();) it = used.count(it->first) ? std::next(it) : v.drawn.erase(it);
    const juce::SpinLock::ScopedLockType sl(picLock);
    for (auto& [k, p] : picGot) if (auto it = got.find(k); it == got.end()) for (auto& q : v.asks) if (q.key() == k) { got[k] = p; break; }   // (the one before, until it is drawn)
    if (got != picGot) { picGot.swap(got); picsSerial++; }
    return more;
}

// ---- a new FM-1's values (28 Dec 2026): for "as at the start", and what a knob's middle click or its menu goes back to ----
std::shared_ptr<const LoafBreakerProcessor::Starts> LoafBreakerProcessor::starts() { const juce::SpinLock::ScopedLockType sl(startsLock); return startsRead; }

void LoafBreakerProcessor::readStarts()
{
    if (startsTried.exchange(true)) return;   // (one for all the plugins open)
    Core c;
    juce::String e;
    if (! c.load(e)) return;
    c.give(Core::plugins());
    c.roles(1);
    c.init(100);
    auto r = std::make_shared<Starts>();
    std::vector<lb_xaddr_t> kicks, rest;
    auto add = [](std::vector<lb_xaddr_t>& v, int kind, int a, int b, int cc) { v.push_back({ (uint8_t) kind, (uint8_t) a, (uint8_t) b, (uint8_t) cc }); };
    for (int a = 0; a < 112; ++a) for (int p = 0; p < 5; ++p) add(kicks, 1, a, 0, p);
    for (int a : { 13, 14, 93, 94 }) add(kicks, 1 | 0x80, a, 0, 0);
    for (int d = 1; d < 4; ++d) for (int a = 0; a < 16; ++a) add(rest, 2, a, d, 0);
    for (int a = 0; a < 16; ++a) for (int b = 0; b < 10; ++b) for (int p = 0; p < (a == 2 ? 4 : 1); ++p) add(rest, 3, a, b, p);
    for (int b = 0; b < 4; ++b) add(rest, 3 | 0x80, 2, b, 0);
    for (int a = 0; a < 2; ++a) add(rest, 4, a, 0, 0);
    std::vector<lb_xknob_t> k(juce::jmax(kicks.size(), rest.size()) * 4);
    auto take = [&](const std::vector<lb_xaddr_t>& v, int kick) {
        c.xRead(v.data(), (int) v.size(), k.data());
        for (size_t i = 0; i < v.size(); ++i) {
            auto* q = k.data() + i * 4;
            if (q[0].name[0] == 0 && q[1].name[0] == 0 && q[2].name[0] == 0 && q[3].name[0] == 0) continue;
            auto& o = r->v[Starts::key(kick, v[i])];
            for (size_t j = 0; j < 4; ++j) o[j] = q[j];
        }
    };
    take(rest, 255);
    lb_model_t m {};
    c.model(&m);
    for (int kick = 0; kick < 20; ++kick) {
        c.xTurn({ 1, 64, 0, 0 }, 6, kick + 1 - m.kslot, nullptr);
        c.model(&m);
        if (m.kslot == kick + 1) take(kicks, kick);
    }
    const juce::SpinLock::ScopedLockType sl(startsLock);
    startsRead = r;
}

// the pictures: the sound looked at 25 times a second (its signature), drawn again when it, or what is wanted, changed
void LoafBreakerProcessor::servePictures(Core& c)
{
    Served& v = *sv;
    const int what = picWhat, ms = picMs, n = juce::jlimit(16, 2048, (int) picN);
    const double now = nowMs();
    if (what < 0 || now - v.picAt < 36.0) return;
    v.picAt = now;
    bool wtNew = false;
    {                                    // DISTO's wavetable (the kick playing's): 81 points, looked at each time (its place is no part of picSig)
        char tb[32] = {}, pl[32] = {};
        v.wy.assign(81, 0.0f), v.wya.assign(81, 0.0f);
        const bool on = c.wt(v.wy.data(), v.wya.data(), 81, tb, pl, (int) sizeof tb) != 0;
        const juce::String t(tb), p(pl);
        wtNew = v.wy != v.lastWy || v.wya != v.lastWya || t != v.lastTb || p != v.lastPl || on != v.lastOn;
        if (wtNew) v.lastWy = v.wy, v.lastWya = v.wya, v.lastTb = t, v.lastPl = p, v.lastOn = on;
    }
    const uint32_t sig = c.picSig(what);
    bool picNew = ! (sig == v.sig && what == v.what && ms == v.ms && n == v.n);
    if (picNew || (&c == &twin && now - v.drawnAt > 400.0)) {   // (again 0.4 s later, and on: picSig doesn't tell all a sound is made of)
        v.tmp.assign((size_t) n * 5, 0.0f);
        c.pic(what, n, ms, v.tmp.data());
        v.sig = sig, v.what = what, v.ms = ms, v.n = n, v.drawnAt = now;
        picNew = picNew || v.tmp != v.shown;
        if (picNew) v.shown = v.tmp;
    }
    if (! picNew && ! wtNew) return;
    const juce::SpinLock::ScopedLockType sl(picLock);
    if (picNew) {
        picBuf.cols.swap(v.tmp);
        picBuf.what = what, picBuf.ms = ms, picBuf.n = n;
    }
    picBuf.wy = v.lastWy, picBuf.wya = v.lastWya, picBuf.wtable = v.lastTb, picBuf.wplace = v.lastPl;
    picBuf.won = v.lastOn;
    picBuf.serial++;
}

// ---- the history: UNDO, REDO, A | B ----
// A step is one gesture of a hand (the window's, or the FM-1's playing it): the state before its first command and the state a moment
// after its last, when they differ. What plays by itself, the DAW's automation and its notes make no step; an undone step leaves what
// they changed since (lb_state_step puts back only what the step moved).

void LoafBreakerProcessor::editName(const juce::String& s)
{
    const juce::SpinLock::ScopedLockType nl(nameLock);
    Named* n = nullptr;
    char t[sizeof n->t] {};
    s.copyToUTF8(t, sizeof t);
    for (int i = 0; i < nNames; ++i) if (std::strcmp(names[i].t, t) == 0) n = &names[i];
    if (n == nullptr) {
        if (nNames == 8) { std::memmove(names, names + 1, 7 * sizeof names[0]); nNames = 7; }
        n = &names[nNames++];
        std::memcpy(n->t, t, sizeof t);
    }
    n->at = nowMs();
}

void LoafBreakerProcessor::editStep(const juce::String& s)
{
    const juce::SpinLock::ScopedLockType nl(nameLock);
    whole = {};
    s.copyToUTF8(whole.t, sizeof whole.t);
    whole.at = nowMs();
}

juce::String LoafBreakerProcessor::histCall(double from, uint32_t d)   // the step's name: what was turned since the gesture began, else what changed
{
    juce::StringArray a;
    {
        const juce::SpinLock::ScopedLockType nl(nameLock);
        if (whole.t[0] != 0 && whole.at >= from - 400.0) return juce::String::fromUTF8(whole.t);
        for (int i = 0; i < nNames; ++i) if (names[i].at >= from - 400.0) a.add(juce::String::fromUTF8(names[i].t));   // (a gesture ends 450 ms after its last command)
    }
    return a.size() == 1 || a.size() == 2 ? a.joinIntoString(" + ") : histKinds(d);
}

juce::String LoafBreakerProcessor::histKinds(uint32_t d) const
{
    static const char* N[LB_ST_N] = { "", "KICK", "BREAK", "DRUMS", "EFFECTS", "PATTERN", "BRK SEQ", "KEYS", "MIX", "DROP", "TEMPO", "SETTINGS", "KICK PICKED", "BREAK PICKED" };
    juce::StringArray a;
    for (int i = 1; i < LB_ST_N; ++i) if (d >> i & 1u) a.add(N[i]);
    if (a.size() > 1) { a.removeString("KICK PICKED"); a.removeString("BREAK PICKED"); }
    if (a.size() > 3) return "SEVERAL SETTINGS";
    return a.joinIntoString(" + ");
}

void LoafBreakerProcessor::histNow() { twin.stateGet(stRaw.data(), stPlain.data()); }

void LoafBreakerProcessor::histKeep(StateFull& s, const StateFull* like)
{
    s.raw.set(stRaw.data(), stRaw.size(), like ? &like->raw : nullptr);
    s.plain.set(stPlain.data(), stPlain.size(), like ? &like->plain : nullptr);
}

void LoafBreakerProcessor::histClone(const Clone& c)
{
    const juce::ScopedLock hl(histLock);
    histNow();
    if (c.tag == TagBefore) {
        if (! histOpen) histEval(c.ext);
        histKeep(histBefore, &histBefore);
        histOpen = true;
        histFrom = c.at;
    } else
        histClose(c.ext, c.hands);
}

void LoafBreakerProcessor::histClose(uint32_t ext, uint8_t hands)
{
    if (! histOpen) return;
    histOpen = false;
    histBefore.plain.get(stB.data());
    const uint32_t d = twin.stateDiff(stB.data(), stPlain.data()), sel = 1u << LB_ST_KICKSEL | 1u << LB_ST_BRKSEL;
    histMade = false;
    histLate = true, histExt = ext, histAt = nowMs();
    histName = histCall(histFrom, d);
    const bool taken = breakCame(d);
    if (taken) askedBreak.store(-1);
    if (d == 0 || (! (d & ~sel) && hands == 1 && ! taken)) return;   // (keys played while a song moves on: nobody's step)
    auto s = std::make_unique<HistoryStep>();
    s->from = histBefore;
    histKeep(s->to, &histBefore);
    s->what = histName;
    hist.push(std::move(s));
    histMade = true;
    histSay({});
    dirtyMark.mark();
}

bool LoafBreakerProcessor::breakCame(uint32_t d) const
{
    if (! (d & 1u << LB_ST_BRKSEL)) return false;
    int32_t k = 0, b = -1, p = 0;
    twin.stateAt(stPlain.data(), &k, &b, &p);
    return b == askedBreak.load();
}

// what a gesture sets going lands later by itself (MATCH ALL hears twenty kicks): still its step, for a while, as long as nobody touches anything
void LoafBreakerProcessor::histEval(uint32_t ext)
{
    if (askedBreak.load() >= 0 && nowMs() - askedAt.load() > 30000.0) askedBreak.store(-1);
    if (askedBreak.load() >= 0) {        // (29 Dec 2026: a break taken while it plays lands at the loop's end, whatever was touched since: UNDO brings the other back)
        histBefore.plain.get(stB.data());
        const uint32_t d = twin.stateDiff(stB.data(), stPlain.data());
        if (breakCame(d)) {
            const bool same = histMade && hist.last() != nullptr;
            const StateFull ref = same ? hist.last()->to : histBefore;
            askedBreak.store(-1);
            if (same && askedOwn.load())     // (given to the pattern that plays: its step brings the break back too)
                histKeep(hist.undoStep().to, &ref);
            else {
                auto s = std::make_unique<HistoryStep>();
                s->from = ref;
                histKeep(s->to, &ref);
                s->what = "BREAK PICKED";
                hist.push(std::move(s));
            }
            histMade = true;
            histSay({});
            dirtyMark.mark();
            return;
        }
    }
    if (! histLate) return;
    if (ext != histExt || nowMs() - histAt > 12000.0) { histLate = false; return; }
    const uint32_t sel = 1u << LB_ST_KICKSEL | 1u << LB_ST_BRKSEL;
    const bool grow = histMade && hist.last() != nullptr;
    const StateFull& ref = grow ? hist.last()->to : histBefore;
    ref.plain.get(stB.data());
    const uint32_t d = twin.stateDiff(stB.data(), stPlain.data());
    if (! (d & ~sel)) return;
    if (grow)
        histKeep(hist.undoStep().to, &ref);
    else {
        auto s = std::make_unique<HistoryStep>();
        s->from = histBefore;
        histKeep(s->to, &histBefore);
        s->what = histName.isNotEmpty() ? histName : histKinds(d);
        hist.push(std::move(s));
        histMade = true;
    }
    histSay({});
    dirtyMark.mark();
}

void LoafBreakerProcessor::histSay(const juce::String& s)
{
    HistView v;
    v.undo = hist.canUndo(), v.redo = hist.canRedo();
    if (v.undo) v.undoWhat = hist.undoStep().what;
    if (v.redo) v.redoWhat = hist.redoStep().what;
    v.ab = abNow;
    v.abSame = abSide[1 - abNow].empty();
    v.said = s;
    const juce::SpinLock::ScopedLockType sl(dataLock);
    // (always told: only a step calls this, and one named as the one before is a step too. PUNCH turned, sent to the FM-1, turned again: not told, it was said the
    // same as here, not heard as on the FM-1, not followed by LIVE: 29 Dec 2026)
    v.serial = histView.serial + 1;
    std::swap(histView, v);
}

// (29 Dec 2026) what UNDO would take back one after the other, or REDO do again: the list under their right click
juce::StringArray LoafBreakerProcessor::histNames(bool undo, int most)
{
    const juce::ScopedLock hl(histLock);
    return hist.names(undo, most);
}

bool LoafBreakerProcessor::histIfNew(uint32_t& serial, HistView& out)
{
    const juce::SpinLock::ScopedLockType sl(dataLock);
    if (serial == histView.serial) return false;
    out = histView;
    serial = histView.serial;
    return true;
}

void LoafBreakerProcessor::histReset()   // (another project: nothing of the one before)
{
    const juce::ScopedLock hl(histLock);
    hist.clear();
    histOpen = histLate = histMade = false;
    histBefore = {};
    abSide[0] = {}, abSide[1] = {};
    abNow = 0;
    histSay({});
}

void LoafBreakerProcessor::history(Hist h)
{
    if (twinState.load() == 2) {         // (no silent core: the pattern's own UNDO, as until 0.9.138)
        if (h == HistUndo) step(6, 0, 0, 0, 0);
        return;
    }
    if (fm1Live) fm1Live->undone();
    histAsk[h - 1]++;
    if (worker) worker->notify();
}

bool LoafBreakerProcessor::histDrain(const Clone* until)   // (twinLock held)
{
    bool any = false;
    for (;;) {
        {
            int s1, n1, s2, n2;
            readyQ.prepareToRead(1, s1, n1, s2, n2);
            if (n1 + n2 == 0 || (until != nullptr && (int32_t) (clones[readyI[n1 > 0 ? s1 : s2]].no - until->no) > 0)) return any;
        }
        int i;
        if (! popClone(i)) return any;
        any = true;
        if (clones[i].tag && twinPut(clones[i])) histClone(clones[i]);
        freeClone(i);
    }
}

// (29 Dec 2026) a hand that began while UNDO worked: the state it began on is none any more, and what it had done in those few milliseconds went with it. Its
// next command begins again; left as it was, its step was UNDO's own work the other way round, and REDO's list went
void LoafBreakerProcessor::gestCut() { gestOpen = false; cutNo = ++cloneNo; }   // (with the state put, in the core that plays)
void LoafBreakerProcessor::histDrop()    // (twinLock held)
{
    for (;;) {
        int s1, n1, s2, n2, i;
        readyQ.prepareToRead(1, s1, n1, s2, n2);
        if (n1 + n2 == 0 || (int32_t) (clones[readyI[n1 > 0 ? s1 : s2]].no - cutNo) > 0 || ! popClone(i)) return;
        freeClone(i);
    }
}

static juce::MemoryBlock deflate(const juce::MemoryBlock& b)
{
    juce::MemoryBlock z;
    { juce::MemoryOutputStream o(z, false); juce::GZIPCompressorOutputStream g(o, 6); g.write(b.getData(), b.getSize()); }
    return z;
}
static juce::MemoryBlock inflate(const juce::MemoryBlock& z)
{
    juce::MemoryBlock b;
    juce::MemoryInputStream i(z, false);
    juce::GZIPDecompressorInputStream g(i);
    g.readIntoMemoryBlock(b);
    return b;
}

void LoafBreakerProcessor::histDo(int what)
{
    const juce::ScopedLock tl(twinLock);
    const juce::ScopedLock hl(histLock);
    histDrain();
    bool open = false;
    if (! freshTwin(false, &open)) { histSay("NOT NOW: TRY AGAIN"); return; }
    if (histDrain(&askClone)) twinPut(askClone);   // (29 Dec 2026: a hand that began meanwhile, its gesture cut by this: left in the queue, what it did was in no step)
    histNow();
    if (histOpen) histClose(askClone.ext, askClone.hands);   // (the hand still on it: its step ends here)
    else histEval(askClone.ext);
    histLate = false;
    auto put = [this](int how) {         // (stOut into the core that plays)
        int r = 0;
        auto f = [&](Core& c) { r = c.statePut(stOut.data(), how); aheadRt++; if (r != 0) gestCut(); };
        askedBreak.store(-1);            // (29 Dec 2026: a break taken before, in another pattern, is no longer waited for: UNDO bringing it back made a step, and REDO's list went)
        if (! onCore(f) || r == 0) return false;
        histDrop();
        return true;
    };
    juce::String said;
    if (what == HistUndo || what == HistRedo) {
        const bool un = what == HistUndo;
        if (un ? ! hist.canUndo() : ! hist.canRedo()) { histSay(un ? "NOTHING TO UNDO" : "NOTHING TO REDO"); return; }
        HistoryStep& s = un ? hist.undoStep() : hist.redoStep();
        if (s.whole) {                   // (the core started again on the other image: the message thread's work)
            if (! juce::MessageManager::getInstance()->isThisTheMessageThread()) { histWhole = what; dirtyMark.triggerAsyncUpdate(); return; }
            pendingFlash = inflate(un ? s.imgFrom : s.imgTo);
            rolesWant = un ? s.rolesFrom : s.rolesTo;
            if (s.ownFrom != nullptr) {
                (un ? s.ownTo : s.ownFrom) = ownBreaks->now();   // (breaks may have come since)
                ownBreaks->want(un ? s.ownFrom : s.ownTo);
            }
            boot();
        } else {
            if (s.ownFrom != nullptr) {
                (un ? s.ownTo : s.ownFrom) = ownBreaks->now();
                ownBreaks->back(*(un ? s.ownFrom : s.ownTo));
            }
            const StateFull &to = un ? s.from : s.to, &from = un ? s.to : s.from;
            from.raw.get(stA.data()), from.plain.get(stB.data()), to.raw.get(stC.data()), to.plain.get(stD.data());
            for (int k = 0;; ++k) {
                twin.stateStep(stOut.data(), stRaw.data(), stPlain.data(), stA.data(), stB.data(), stC.data(), stD.data());
                if (put(k < 5 ? 1 : 2) || k > 6) break;
                if (freshTwin(false)) histNow();   // (it has moved on to another pattern, kick or break since)
            }
            if (s.ownFrom != nullptr) readBreaks(twin);
        }
        if (s.ownFrom != nullptr && library) library->look();
        if (un ? s.parFrom.isNotEmpty() : s.parTo.isNotEmpty()) parWant = un ? s.parFrom : s.parTo;
        if (s.abFrom >= 0) abNow = un ? s.abFrom : s.abTo;
        said = juce::String(un ? "UNDONE: " : "DONE AGAIN: ") + s.what;
        if (un) hist.undone(); else hist.redone();
    } else {
        const int other = 1 - abNow;
        static const char* SN[2] = { "A", "B" };
        abSide[abNow].set(stRaw.data(), stRaw.size(), &abSide[abNow]);
        if (what == HistCopy || abSide[other].empty()) {
            abSide[other] = abSide[abNow];
            if (what == HistCopy) said = juce::String(SN[abNow]) + " COPIED TO " + SN[other];
            else { abNow = other; said = juce::String(SN[other]) + ": THE SAME FOR NOW, CHANGE IT AND COMPARE"; }
        } else {
            auto s = std::make_unique<HistoryStep>();
            histKeep(s->from, nullptr);
            abSide[other].get(stC.data());
            for (int k = 0;; ++k) {
                twin.stateWhole(stOut.data(), stRaw.data(), stC.data(), 1);
                if (put(k < 5 ? 1 : 2) || k > 6) break;
                if (freshTwin(false)) histNow();
            }
            s->abFrom = abNow, s->abTo = other;
            abNow = other;
            s->what = juce::String(SN[s->abFrom]) + " > " + SN[other];
            said = juce::String("NOW ") + SN[other];
            if (freshTwin(false)) { histNow(); histKeep(s->to, &s->from); hist.push(std::move(s)); }
        }
    }
    histSay(said);
    dirtyMark.mark();
}

// ---- a project, an FM-1's backup or kicks from the library put in ----
// The image is started in the silent core as in a new one (its own checks and conversions), its state then put in the core that plays: the
// music goes on, one step for UNDO. An image with breaks of the player's own that the project hasn't: the core started again on it.

bool LoafBreakerProcessor::placeImage(const juce::MemoryBlock& image, int roles, bool keep, const juce::String& what, const juce::String& parFrom, const juce::String& parTo)
{
    const juce::ScopedLock tl(twinLock);
    const juce::ScopedLock hl(histLock);
    auto s = std::make_unique<HistoryStep>();
    bool open = false, placed = false;
    const auto next = ownBreaks->wanted();   // (another project's own breaks; none: those there are)
    histDrain();
    if (freshTwin(true, &open)) {
        if (histDrain(&askClone)) twinPut(askClone);   // (as histDo's)
        histNow();
        if (histOpen) histClose(askClone.ext, askClone.hands);
        else histEval(askClone.ext);
        histLate = false;
        histKeep(s->from, nullptr);
        s->rolesFrom = twin.rolesNow();
        s->rolesTo = roles;
        s->what = what;
        s->parFrom = parFrom, s->parTo = parTo;
        twinPut(askClone);
        const auto was = silentImage(twin);
        const size_t st = twin.flashStore();
        juce::String e;
        if (next != nullptr) s->ownFrom = ownBreaks->now(), s->ownTo = next;
        if ((next == nullptr || ownBreaks->takeWanted()) && image.getSize() == was.getSize() && image.getSize() > st
            && std::memcmp(static_cast<const char*>(image.getData()) + st, static_cast<const char*>(was.getData()) + st, image.getSize() - st) == 0
            && twin.load(e)) {
            twinSound = twinImage = 0;
            soundAsk = true;
            twin.flashSet(static_cast<const uint8_t*>(image.getData()), (uint32_t) image.getSize());
            twin.give(bankNow);
            twin.roles(roles);
            twin.init(5000);
            twin.stateGet(stC.data(), nullptr);
            for (int k = 0; k < 8 && ! placed; ++k) {
                if (! freshTwin(false)) break;
                histNow();
                twin.stateWhole(stOut.data(), stRaw.data(), stC.data(), keep ? 1 : 0);
                int r = 0;
                auto f = [&](Core& c) { r = c.statePut(stOut.data(), k < 5 ? 1 : 2); aheadRt++; if (r != 0) gestCut(); };
                placed = onCore(f) && r != 0;
                if (placed) histDrop();
            }
            if (placed) rolesWant = roles;
        }
        if (! placed) { s->whole = true; s->imgFrom = deflate(was); s->imgTo = deflate(image); }
    }
    if (! placed) {
        pendingFlash = image;
        rolesWant = roles;
        if (next != nullptr) ownBreaks->want(next);
        if (! boot()) return false;
    }
    if (! placed || ! keep) {            // (another project: nothing to compare with yet)
        abSide[0] = {}, abSide[1] = {};
        abNow = 0;
    }
    if (! s->from.raw.empty() && freshTwin(false)) {
        histNow();
        histKeep(s->to, &s->from);
        hist.push(std::move(s));
    }
    if (next != nullptr && library) library->look();
    histSay({});
    dirtyMark.mark();
    return true;
}

// a project's image is all there: the check at its deflated bytes' end is this one's
static bool unpacked(const juce::MemoryBlock& z, const juce::MemoryBlock& b)
{
    if (z.getSize() < 6) return false;
    uint32_t s = 1, t = 0;
    const auto* p = static_cast<const uint8_t*>(b.getData());
    for (size_t i = 0, n = b.getSize(); i < n;) {
        for (const size_t to = juce::jmin(n, i + 5552); i < to; ++i) s += p[i], t += s;   // (as far as 32 bits hold)
        s %= 65521u, t %= 65521u;
    }
    return juce::ByteOrder::bigEndianInt(static_cast<const uint8_t*>(z.getData()) + z.getSize() - 4) == (t << 16 | s);
}
constexpr size_t IMAGE = 1u << 20;       // (lb_flash_size, the same in every version)

// a project's block: "LBRK", 1, the parameters, the image deflated; since 28 Dec 2026 then "LBX1", its bytes, how its slices are told; then a piece
// for each part of the plugin that has one: its four letters, its bytes (Parts.h). (29 Dec 2026) One cut short opened as an empty one, in the place of what was
// there: refused. `whole`: a file that somebody opens, refused too with a byte of it damaged (a DAW's project: what can be read of it is better than nothing)
template <class V> static bool readProject(const void* data, int size, bool whole, juce::String& par, juce::MemoryBlock& flash, int& roles, V& pieces)
{
    juce::MemoryInputStream in(data, (size_t) size, false);
    if (in.readInt() != 0x4C42524B || in.readInt() != 1)
        return false;
    par = in.readString();
    const auto zn = in.readInt64();
    if (zn < 0 || zn > in.getNumBytesRemaining()) return false;
    juce::MemoryBlock z;
    in.readIntoMemoryBlock(z, (int) zn);   // (the image deflated: well under 2 GB)
    flash = inflate(z);
    if (! unpacked(z, flash) && (whole || flash.getSize() < IMAGE)) return false;
    roles = 0;                           // (a project of 0.9.138 or before: its slices told as then)
    if (in.getNumBytesRemaining() >= 12 && in.readInt() == 0x4C425831 && in.readInt() >= 4)
        roles = in.readInt() != 0 ? 1 : 0;
    while (in.getNumBytesRemaining() >= 8) {
        const auto tag = (uint32_t) in.readInt();
        const int n = in.readInt();
        if (n < 0 || n > in.getNumBytesRemaining()) break;
        juce::MemoryBlock b;
        in.readIntoMemoryBlock(b, n);
        pieces.push_back({ tag, b });
    }
    return ! whole || in.getNumBytesRemaining() == 0;
}

void LoafBreakerProcessor::getStateInformation(juce::MemoryBlock& dest)
{
    juce::MemoryBlock flash;
    int roles = rolesWant;
    hostSide->settle();                  // (a value the DAW has just set, heard by no block yet, is in it)
    auto take = [&](Core& c) { flash = silentImage(c); roles = c.rolesNow(); };
    if (lastAudioMs.load() == 0.0 && twinState.load() != 1) {   // (nothing heard yet, no window: no need of a second core)
        const juce::ScopedLock sl(lock);
        if (ready && core.loaded()) take(core);
        else flash = pendingFlash;
    } else if (! onSilent(true, take))
        flash = pendingFlash;
    juce::MemoryOutputStream out(dest, false);
    out.writeInt(0x4C42524B);            // "LBRK"
    out.writeInt(1);
    auto p = params.copyState().createXml();
    out.writeString(p ? p->toString() : juce::String());
    const auto z = deflate(flash);
    out.writeInt64((int64_t) z.getSize());
    out.write(z.getData(), z.getSize());
    out.writeInt(0x4C425831);            // "LBX1"
    out.writeInt(4);
    out.writeInt(roles);
    partsOut(out);
}

std::vector<ProjectPart*> LoafBreakerProcessor::projectParts()
{
    return { hostSide.get(), ownBreaks.get(), library.get(), exporter.get(), fm1State.get(), &chainMarks };
}

void LoafBreakerProcessor::partsOut(juce::OutputStream& out)
{
    auto put = [&](uint32_t tag, const juce::MemoryBlock& b) {
        if (b.isEmpty()) return;
        out.writeInt((int) tag);
        out.writeInt((int) b.getSize());
        out.write(b.getData(), b.getSize());
    };
    for (auto* q : projectParts()) put(q->tag(), q->save());
    const juce::ScopedLock sl(strangeLock);
    for (auto& s : strange) put(s.tag, s.b);
}

void LoafBreakerProcessor::partsIn(const std::vector<Strange>& pieces)
{
    std::vector<Strange> left = pieces;
    for (auto* q : projectParts()) {
        juce::MemoryBlock b;
        for (auto it = left.begin(); it != left.end();)
            if (it->tag == q->tag()) { b = it->b; it = left.erase(it); } else ++it;
        q->load(b);
    }
    const juce::ScopedLock sl(strangeLock);
    strange.swap(left);
}

void LoafBreakerProcessor::setStateInformation(const void* data, int size)
{
    juce::String par;
    juce::MemoryBlock flash;
    int roles = 0;
    std::vector<Strange> pieces;
    if (! readProject(data, size, false, par, flash, roles, pieces)) return;
    partsIn(pieces);
    if (auto x = juce::parseXML(par))
        params.replaceState(juce::ValueTree::fromXml(*x));
    pendingFlash = flash;
    rolesWant = roles;
    boot();                              // a fresh core with this project's image
    hostSide->heldBack();
    histReset();
}

bool LoafBreakerProcessor::openProject(const juce::MemoryBlock& b, const juce::String& name)
{
    juce::String par;
    juce::MemoryBlock flash;
    int roles = 0;
    std::vector<Strange> pieces;
    if (! readProject(b.getData(), (int) b.getSize(), true, par, flash, roles, pieces)) return false;
    partsIn(pieces);
    juce::String was;
    if (auto x = params.copyState().createXml()) was = x->toString();
    const bool ok = placeImage(flash, roles, false, name, was, par);
    if (auto x = juce::parseXML(par)) {
        params.replaceState(juce::ValueTree::fromXml(*x));
        parseMacros();
    }
    return ok;
}

// ---- the FM-1's backups, the manager: worked out in the silent core ----

bool LoafBreakerProcessor::exportFm1(juce::MemoryBlock& image, juce::String& report, const juce::MemoryBlock* fm1)
{
    uint32_t n = 0;
    char rep[1024] = {};
    image.setSize(100000);
    const bool daw = params.getRawParameterValue("sync")->load() > 0.5f;
    if (! onSilent(true, [&](Core& c) {
            c.sync(0);                   // (the DAW's clock followed here is not the FM-1's SYNC: its own is kept, a new one's is off)
            n = c.fm1ExportFor(fm1 ? static_cast<const uint8_t*>(fm1->getData()) : nullptr, fm1 ? (uint32_t) fm1->getSize() : 0u,
                               static_cast<uint8_t*>(image.getData()), (uint32_t) image.getSize(), rep, sizeof rep);
            c.sync(daw ? 1 : 0); }))
        return false;
    image.setSize(n);
    report = juce::String(rep);
    return n > 0;
}

float LoafBreakerProcessor::tempoNow()
{
    float b = hostBpm.load();
    if (b >= 40.0f && b <= 300.0f) return b;
    lb_model_t m {};
    onSilent(false, [&](Core& c) { c.model(&m); });
    return m.bpm > 0.0f ? m.bpm : 170.0f;
}

bool LoafBreakerProcessor::importFm1(const juce::MemoryBlock& image, juce::String& report, bool only)
{
    juce::MemoryBlock flash;
    int r = -1;
    char rep[1024] = {};
    if (! onSilent(true, [&](Core& c) {
            if (only && &c != &twin) return;   // (no silent core: nothing is tried in the one that plays)
            r = c.fm1Import(static_cast<const uint8_t*>(image.getData()), (uint32_t) image.getSize(), rep, sizeof rep);
            if (r != 0) return;
            flash.setSize(c.flashSize());
            c.flashGet(static_cast<uint8_t*>(flash.getData()), (uint32_t) flash.getSize());
            if (only) twinImage = 0; }))   // (the silent core's store is another's now: the project's put back in it the next time)
        return false;
    report = r == 0 ? juce::String(rep) : r == 1 ? juce::String("This is not a LOAF BREAKER backup.") : juce::String("Damaged backup.");
    if (only) return r == 0;
    return r == 0 && placeImage(flash, 1, false, "MY FM-1 IN", {}, {});   // (its slices told as it tells them)
}

bool LoafBreakerProcessor::listFm1(const juce::MemoryBlock* image, lb_list_t& out)
{
    int r = -1;
    return onSilent(true, [&](Core& c) { r = c.fm1List(image ? static_cast<const uint8_t*>(image->getData()) : nullptr, image ? (uint32_t) image->getSize() : 0u, &out); })
           && r == 0;
}

bool LoafBreakerProcessor::fm1Diff(const juce::MemoryBlock& a, const juce::MemoryBlock& b, lb_diff_t& d)
{
    lb_diff_t o {};
    int r = -1;
    if (! onSilent(false, [&](Core& c) { r = c.fm1Diff(static_cast<const uint8_t*>(a.getData()), (uint32_t) a.getSize(),
                                                       static_cast<const uint8_t*>(b.getData()), (uint32_t) b.getSize(), &o); }) || r != 0)
        return false;
    d = o;
    return true;
}

bool LoafBreakerProcessor::putFm1(const juce::MemoryBlock& fm1, const std::vector<lb_pick_t>& picks, juce::MemoryBlock& out, juce::String& report)
{
    uint32_t n = 0;
    char rep[512] = {};
    out.setSize(200000);
    if (! onSilent(true, [&](Core& c) {
            n = c.fm1Put(static_cast<const uint8_t*>(fm1.getData()), (uint32_t) fm1.getSize(), picks.data(), (int) picks.size(),
                         static_cast<uint8_t*>(out.getData()), (uint32_t) out.getSize(), rep, sizeof rep); }))
        return false;
    out.setSize(n);
    report = rep;
    return n > 0;
}

bool LoafBreakerProcessor::takeFm1(const juce::MemoryBlock& fm1, const std::vector<lb_pick_t>& picks, juce::String& report)
{
    juce::MemoryBlock flash;
    int r = -1, roles = rolesWant;
    char rep[512] = {};
    if (! onSilent(true, [&](Core& c) {
            r = c.fm1Take(static_cast<const uint8_t*>(fm1.getData()), (uint32_t) fm1.getSize(), picks.data(), (int) picks.size(), rep, sizeof rep);
            roles = c.rolesNow();
            if (r < 0) return;
            flash.setSize(c.flashSize());
            c.flashGet(static_cast<uint8_t*>(flash.getData()), (uint32_t) flash.getSize()); }))
        return false;
    report = r < 0 ? juce::String("This is not a LOAF BREAKER backup.") : juce::String(rep);
    return r >= 0 && placeImage(flash, roles, true, juce::String((int) picks.size()) + " FROM THE FM-1", {}, {});
}

juce::MemoryBlock LoafBreakerProcessor::kickRead(const juce::MemoryBlock* fm1, int k)
{
    juce::MemoryBlock b;
    int ok = 0;
    onSilent(true, [&](Core& c) {
        b.setSize(c.kickSize());
        ok = c.kickRead(fm1 ? static_cast<const uint8_t*>(fm1->getData()) : nullptr, fm1 ? (uint32_t) fm1->getSize() : 0u, k, static_cast<uint8_t*>(b.getData())); });
    return ok ? b : juce::MemoryBlock();
}

// (0.9.82: a .lbkick saved before the kicks' PRE EQ and SUB SPLIT is shorter: padded to the core's size, the core
// reading its own length in it and leaving them off)
static juce::MemoryBlock kickPadded(const juce::MemoryBlock& b, size_t n)
{
    juce::MemoryBlock o(b);
    if (o.getSize() < n) o.setSize(n, true);
    return o;
}

void LoafBreakerProcessor::kickHear(const juce::MemoryBlock& blob0)
{
    std::vector<float> lr(2 * 66150);    // (1.5 s)
    bool ok = false;
    onSilent(false, [&](Core& c) {
        if (blob0.getSize() < 8 || blob0.getSize() > c.kickSize()) return;
        const juce::MemoryBlock blob = kickPadded(blob0, c.kickSize());
        ok = c.kickRender(static_cast<const uint8_t*>(blob.getData()), lr.data(), 66150) != 0; });
    if (ok) hearOver(std::move(lr));
}

void LoafBreakerProcessor::hearOver(std::vector<float>&& lr)
{
    const juce::SpinLock::ScopedLockType pl(previewLock);
    std::swap(preview, lr);
    previewN = preview.size() / 2;
    previewAt = 0.0;
    for (int c = 0; c < 2; ++c) { previewEase[c] += previewWas[c]; previewWas[c] = 0.0f; }
}

bool LoafBreakerProcessor::putKicksFm1(juce::MemoryBlock& fm1, const std::vector<juce::MemoryBlock>& blobs, const std::vector<uint8_t>& to)
{
    if (blobs.empty()) return false;
    juce::MemoryBlock out(200000);
    uint32_t n = 0;
    onSilent(true, [&](Core& c) {
        juce::MemoryBlock all;
        for (auto& b0 : blobs) { const auto b = kickPadded(b0, c.kickSize()); all.append(b.getData(), c.kickSize()); }
        n = c.fm1PutKicks(static_cast<const uint8_t*>(fm1.getData()), (uint32_t) fm1.getSize(), static_cast<const uint8_t*>(all.getData()),
                          to.data(), (int) blobs.size(), static_cast<uint8_t*>(out.getData()), (uint32_t) out.getSize()); });
    if (! n) return false;
    out.setSize(n);
    fm1 = out;
    return true;
}

juce::MemoryBlock LoafBreakerProcessor::patRead(const juce::MemoryBlock* fm1, int p)
{
    juce::MemoryBlock b;
    int ok = 0;
    onSilent(fm1 == nullptr, [&](Core& c) {
        b.setSize(c.patSize());
        ok = c.patRead(fm1 ? static_cast<const uint8_t*>(fm1->getData()) : nullptr, fm1 ? (uint32_t) fm1->getSize() : 0u, p, static_cast<uint8_t*>(b.getData())); });
    return ok ? b : juce::MemoryBlock();
}

bool LoafBreakerProcessor::mixFm1(juce::MemoryBlock& fm1, const juce::MemoryBlock& from, uint32_t pieces)
{
    juce::MemoryBlock out(200000);
    uint32_t n = 0;
    onSilent(false, [&](Core& c) {
        n = c.fm1Mix(static_cast<const uint8_t*>(fm1.getData()), (uint32_t) fm1.getSize(), static_cast<const uint8_t*>(from.getData()), (uint32_t) from.getSize(), pieces,
                     static_cast<uint8_t*>(out.getData()), (uint32_t) out.getSize()); });
    if (! n) return false;
    out.setSize(n);
    fm1 = out;
    return true;
}

bool LoafBreakerProcessor::putPatsFm1(juce::MemoryBlock& fm1, const std::vector<juce::MemoryBlock>& blobs, const std::vector<uint8_t>& to)
{
    juce::MemoryBlock out(200000), all;
    uint32_t n = 0;
    onSilent(false, [&](Core& c) {
        for (auto& b : blobs) if (b.getSize() == c.patSize()) all.append(b.getData(), b.getSize());
        if (! blobs.empty() && all.getSize() == blobs.size() * c.patSize())
            n = c.fm1PutPats(static_cast<const uint8_t*>(fm1.getData()), (uint32_t) fm1.getSize(), static_cast<const uint8_t*>(all.getData()), to.data(),
                             (int) blobs.size(), static_cast<uint8_t*>(out.getData()), (uint32_t) out.getSize()); });
    if (! n) return false;
    out.setSize(n);
    fm1 = out;
    return true;
}

bool LoafBreakerProcessor::putKicksVst(const std::vector<juce::MemoryBlock>& blobs, const std::vector<uint8_t>& to)
{
    if (blobs.empty()) return false;
    juce::MemoryBlock flash;
    int n = 0, roles = rolesWant;
    onSilent(true, [&](Core& c) {
        juce::MemoryBlock all;
        for (auto& b0 : blobs) { const auto b = kickPadded(b0, c.kickSize()); all.append(b.getData(), c.kickSize()); }
        n = c.vstPutKicks(static_cast<const uint8_t*>(all.getData()), to.data(), (int) blobs.size());
        roles = c.rolesNow();
        if (n <= 0) return;
        flash.setSize(c.flashSize());
        c.flashGet(static_cast<uint8_t*>(flash.getData()), (uint32_t) flash.getSize()); });
    return n > 0 && placeImage(flash, roles, true, n == 1 ? juce::String("KICK FROM THE LIBRARY") : juce::String(n) + " KICKS FROM THE LIBRARY", {}, {});
}

void LoafBreakerProcessor::startWorker()
{
    sv = std::make_unique<Served>();
    worker = std::make_unique<Worker>(*this);
    worker->startThread(juce::Thread::Priority::low);
}
LoafBreakerProcessor::~LoafBreakerProcessor()
{
    ctlWant = false;
    fm1Live->stop();
    fm1State->stop();
    ctl.stop();
    if (worker) worker->stopThread(4000);
    fm1Ear->stop();                      // (after whoever plays the core)
    dirtyMark.cancelPendingUpdate();
    ownBreaks->stop();                   // (its thread, the library's and the exporter's ask this plugin)
    library.reset();
    exporter.reset();
    const juce::ScopedLock tl(twinLock);
    twin.unload();
    const juce::ScopedLock sl(lock);
    core.unload();
}
