// LOAF BREAKER VST (28 Dec 2026): the silent core, the worker and the history (PluginProcessor.h says what each is).
// Whoever holds two locks takes them in this order: twinLock, histLock, jobLock, lock; dataLock, menuLock, xLock for a copy only.
#include "Served.h"
#include "Exporter.h"
#include "Fm1State.h"
#include "HostSide.h"
#include "Library.h"
#include "OwnBreaks.h"

static double nowMs() { return juce::Time::getMillisecondCounterHiRes(); }

// ---- from the core that plays (all under `lock`: the audio thread, or the window's timer while no audio runs) ----

bool LoafBreakerProcessor::pushClone(uint8_t tag)
{
    if (twinState.load() != 1 || freeQ.getNumReady() < (tag ? 1 : 2)) return false;   // (one buffer kept for the history)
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
    c.cmds = cmdsDone;
    c.ext = extDone;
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
    if (gestOpen && heldOct == 0 && nowMs() - gestLast > 450.0 && pushClone(TagAfter))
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
    if (twinState.load() == 2) return false;
    if (twin.loaded()) return true;
    juce::String e;
    const auto& bank = Core::bankFile();
    if (! twin.load(e)) { twinState = 2; return false; }
    twin.bank(static_cast<const uint8_t*>(bank.getData()), (uint32_t) bank.getSize());
    twin.roles(1);
    twin.init(100);
    const size_t n = twin.twinSize(LB_TWIN_STATE);
    if (n == 0) { twin.unload(); twinState = 2; return false; }
    twinSound = twinImage = 0;
    soundAsk = true;
    if (twinState.load() == 0) {         // (the first time: its buffers, kept)
        for (auto& c : clones) c.b.resize(n);
        askClone.b.resize(n);
        soundBuf.resize(twin.twinSize(LB_TWIN_SOUND));
        imageBuf.resize(twin.twinSize(LB_TWIN_IMAGE));
        for (auto* v : { &stRaw, &stPlain, &stOut, &stA, &stB, &stC, &stD }) v->resize(twin.stateSize());
        for (int i = 0; i < NCLONE; ++i) freeClone(i);
        twinState = 1;
    }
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

template <class F> bool LoafBreakerProcessor::onSilent(bool image, F f)
{
    const juce::ScopedLock tl(twinLock);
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
    while (! t.threadShouldExit()) {
        const bool seen = windows.load() > 0, on = seen || ctlWant.load();
        t.wait(on ? 6 : readyQ.getNumReady() > 0 ? 20 : 400);
        if (t.threadShouldExit()) break;
        if (! ready) continue;
        if (twinState.load() == 0) {
            if (! on) continue;
            const juce::ScopedLock tl(twinLock);
            if (! twinReady()) continue;
        }
        if (twinState.load() != 1) continue;   // (all is done in the core that plays: coreMs)
        for (int h = 0; h < 4; ++h)
            if (histAsk[h].load() > 0) { histAsk[h]--; histDo(h + 1); --h; }
        const juce::ScopedLock tl(twinLock);
        for (int i; popClone(i); freeClone(i)) {
            const Clone& c = clones[i];
            const bool last = readyQ.getNumReady() == 0;
            if ((! last && c.tag == 0) || ! twinReady() || ! twinPut(c)) continue;
            if (c.tag) {
                histClone(c);
                if (! last || ! seen || ! twinPut(c)) continue;
            }
            if (! seen) continue;
            serveWindow(twin, c.cmds, twinSound == c.sound);
            servePictures(twin);
            if (c.tag == 0 && ++sv->evalAge >= 8) {   // (four times a second)
                sv->evalAge = 0;
                const juce::ScopedLock hl(histLock);
                if (histLate && ! histOpen) { histNow(); histEval(c.ext); }
            }
        }
    }
}

// all that the window reads, 30 times a second, from a core made the same as the one that plays; each piece handed over in a moment
void LoafBreakerProcessor::serveWindow(Core& c, uint32_t cmds, bool soundThere)
{
    Served& v = *sv;
    const int kw = kkWant.load(), vk = viewWanted.load();
    c.model(&v.m);
    const bool haveKk = kw >= 0 && c.keyKnobs(kw >> 5, kw & 31, &v.kk) != 0;   // the key looked at: its settings
    c.seq(&v.q);
    const bool wantB = bseqWanted.load();
    if (wantB) c.bseq(&v.bq);            // (HOME › BRK SEQ shown: its grid)
    if (vk > 0) c.view(vk, &v.vw);       // (a page's own view shown)
    const bool wantP = v.patsCmds != cmds || ++v.patsAge >= 30 || v.q.pat != v.lastPat;   // (a second, an edit, another pattern)
    if (wantP) {
        c.patterns(v.pats);
        v.patsCmds = cmds, v.patsAge = 0, v.lastPat = v.q.pat;
    }
    const bool wantT = tracksWanted.load() && (v.tracksCmds != cmds || ++v.tracksAge >= 4);
    if (wantT) {                         // (the arranger shown: the tracks 7 times a second)
        for (int t = 0; t < 8; ++t) c.track(t, &v.tr[t]);
        v.tracksCmds = cmds, v.tracksAge = 0;
    }
    {
        const juce::SpinLock::ScopedLockType sl(dataLock);
        modelBuf = v.m;
        modelSerial++;
        if (haveKk) { kkBuf = v.kk; kkSerial++; }
        seqBuf = v.q;
        seqSerial++;
        if (wantB) { bseqBuf = v.bq; bseqSerial++; }
        if (vk > 0) { viewBuf = v.vw; viewSerial++; }
        if (wantP) { std::memcpy(patsBuf, v.pats, sizeof patsBuf); patsSerial++; }
        if (wantT) { std::memcpy(tracksBuf, v.tr, sizeof tracksBuf); tracksSerial++; }
    }
    // the page as menus: scanned again when a hand has turned something, or every few frames; then the lists asked for
    if (v.partsCmds != cmds || ++v.partsAge >= 4) {
        v.nParts = c.scan(v.parts, MAX_PARTS);
        if (v.partsCmds != cmds || ++v.fxAge >= 4) {   // (an effect's page: the effects PRESETS goes through, twice a second)
            v.nFx = c.fxList(v.fx, 32, &v.fxCur);
            v.fxAge = 0;
        }
        v.partsCmds = cmds, v.partsAge = 0;
        const juce::SpinLock::ScopedLockType tl(menuLock);
        std::memcpy(partsBuf, v.parts, sizeof(lb_part_t) * (size_t) v.nParts);
        std::memcpy(fxNames, v.fx, sizeof fxNames);
        nParts = v.nParts, nFx = v.nFx, fxCur = v.fxCur;
        partsSerial++;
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
    // mode X: the settings it shows, by address
    if (xOn.load()) {
        int n, pa = xPartsAsk.exchange(0);
        {
            const juce::SpinLock::ScopedLockType tl(xLock);
            n = xN;
            std::memcpy(v.ads, xAds, sizeof(lb_xaddr_t) * (size_t) n);
        }
        if (n > 0) c.xRead(v.ads, n, v.vals);
        c.view(4, &v.roles);
        {
            const juce::SpinLock::ScopedLockType tl(xLock);
            if (n == xN && std::memcmp(v.ads, xAds, sizeof(lb_xaddr_t) * (size_t) n) == 0) {   // (what it shows hasn't changed since)
                std::memcpy(xVals, v.vals, sizeof(lb_xknob_t) * 4u * (size_t) n);
                xSerial++;
            }
            xRoleBuf = v.roles;
            xRoleSerial++;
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
            const bool ok = c.xOptions(a.a, a.knob, &v.o) > 0;
            const juce::SpinLock::ScopedLockType tl(xLock);
            auto& r = xAnswers[a.id % 8];
            r.id = a.id;
            r.ok = ok;
            if (ok) r.o = v.o;
        }
        for (int w = 0; w < 4; ++w)
            if (pa >> w & 1) {
                const int k = c.xParts(w, v.xp, 64);
                const juce::SpinLock::ScopedLockType tl(xLock);
                std::memcpy(xPartBuf[w], v.xp, sizeof(lb_xpart_t) * (size_t) juce::jlimit(0, 64, k));
                xPartN[w] = k;
            }
    }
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

juce::String LoafBreakerProcessor::histCall(double from, uint32_t d)   // the step's name: what was turned since the gesture began, else what changed
{
    juce::StringArray a;
    {
        const juce::SpinLock::ScopedLockType nl(nameLock);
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
    if (d == 0 || (! (d & ~sel) && hands == 1)) return;   // (keys played while a song moves on: nobody's step)
    auto s = std::make_unique<HistoryStep>();
    s->from = histBefore;
    histKeep(s->to, &histBefore);
    s->what = histName;
    hist.push(std::move(s));
    histMade = true;
    histSay({});
    dirtyMark.mark();
}

// what a gesture sets going lands later by itself (MATCH ALL hears twenty kicks): still its step, for a while, as long as nobody touches anything
void LoafBreakerProcessor::histEval(uint32_t ext)
{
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
    v.serial = histView.serial + 1;
    std::swap(histView, v);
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
    histAsk[h - 1]++;
    if (worker) worker->notify();
}

void LoafBreakerProcessor::histDrain()   // (twinLock held)
{
    for (int i; popClone(i); freeClone(i))
        if (clones[i].tag && twinPut(clones[i])) histClone(clones[i]);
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
    histNow();
    if (histOpen) histClose(askClone.ext, askClone.hands);   // (the hand still on it: its step ends here)
    else histEval(askClone.ext);
    histLate = false;
    auto put = [this](int how) {         // (stOut into the core that plays)
        int r = 0;
        auto f = [&](Core& c) { r = c.statePut(stOut.data(), how); };
        return onCore(f) && r != 0;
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
            boot();
        } else {
            const StateFull &to = un ? s.from : s.to, &from = un ? s.to : s.from;
            from.raw.get(stA.data()), from.plain.get(stB.data()), to.raw.get(stC.data()), to.plain.get(stD.data());
            for (int k = 0;; ++k) {
                twin.stateStep(stOut.data(), stRaw.data(), stPlain.data(), stA.data(), stB.data(), stC.data(), stD.data());
                if (put(k < 5 ? 1 : 2) || k > 6) break;
                if (freshTwin(false)) histNow();   // (it has moved on to another pattern, kick or break since)
            }
        }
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
    histDrain();
    if (freshTwin(true, &open)) {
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
        const auto& bank = Core::bankFile();
        if (image.getSize() == was.getSize() && image.getSize() > st
            && std::memcmp(static_cast<const char*>(image.getData()) + st, static_cast<const char*>(was.getData()) + st, image.getSize() - st) == 0
            && twin.load(e)) {
            twinSound = twinImage = 0;
            soundAsk = true;
            twin.flashSet(static_cast<const uint8_t*>(image.getData()), (uint32_t) image.getSize());
            twin.bank(static_cast<const uint8_t*>(bank.getData()), (uint32_t) bank.getSize());
            twin.roles(roles);
            twin.init(5000);
            twin.stateGet(stC.data(), nullptr);
            for (int k = 0; k < 8 && ! placed; ++k) {
                if (! freshTwin(false)) break;
                histNow();
                twin.stateWhole(stOut.data(), stRaw.data(), stC.data(), keep ? 1 : 0);
                int r = 0;
                auto f = [&](Core& c) { r = c.statePut(stOut.data(), k < 5 ? 1 : 2); };
                placed = onCore(f) && r != 0;
            }
            if (placed) rolesWant = roles;
        }
        if (! placed) { s->whole = true; s->imgFrom = deflate(was); s->imgTo = deflate(image); }
    }
    if (! placed) {
        pendingFlash = image;
        rolesWant = roles;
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
    histSay({});
    dirtyMark.mark();
    return true;
}

// a project's block: "LBRK", 1, the parameters, the image deflated; since 28 Dec 2026 then "LBX1", its bytes, how its slices are told; then a piece
// for each part of the plugin that has one: its four letters, its bytes (Parts.h)
template <class V> static bool readProject(const void* data, int size, juce::String& par, juce::MemoryBlock& flash, int& roles, V& pieces)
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
    return true;
}

void LoafBreakerProcessor::getStateInformation(juce::MemoryBlock& dest)
{
    juce::MemoryBlock flash;
    int roles = rolesWant;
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
    return { hostSide.get(), ownBreaks.get(), library.get(), exporter.get(), fm1State.get() };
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
    if (! readProject(data, size, par, flash, roles, pieces)) return;
    partsIn(pieces);
    if (auto x = juce::parseXML(par))
        params.replaceState(juce::ValueTree::fromXml(*x));
    pendingFlash = flash;
    rolesWant = roles;
    boot();                              // a fresh core with this project's image
    histReset();
}

bool LoafBreakerProcessor::openProject(const juce::MemoryBlock& b, const juce::String& name)
{
    juce::String par;
    juce::MemoryBlock flash;
    int roles = 0;
    std::vector<Strange> pieces;
    if (! readProject(b.getData(), (int) b.getSize(), par, flash, roles, pieces)) return false;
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

bool LoafBreakerProcessor::importFm1(const juce::MemoryBlock& image, juce::String& report)
{
    juce::MemoryBlock flash;
    int r = -1;
    char rep[1024] = {};
    if (! onSilent(true, [&](Core& c) {
            r = c.fm1Import(static_cast<const uint8_t*>(image.getData()), (uint32_t) image.getSize(), rep, sizeof rep);
            if (r != 0) return;
            flash.setSize(c.flashSize());
            c.flashGet(static_cast<uint8_t*>(flash.getData()), (uint32_t) flash.getSize()); }))
        return false;
    report = r == 0 ? juce::String(rep) : r == 1 ? juce::String("This is not a LOAF BREAKER backup.") : juce::String("Damaged backup.");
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
    fm1State->stop();
    ctl.stop();
    if (worker) worker->stopThread(4000);
    dirtyMark.cancelPendingUpdate();
    const juce::ScopedLock tl(twinLock);
    twin.unload();
    const juce::ScopedLock sl(lock);
    core.unload();
}
