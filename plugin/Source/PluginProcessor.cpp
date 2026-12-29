#include "Served.h"
#include "Ui.h"
#include "PluginEditor.h"
#include "win/Editor.h"
#include "Exporter.h"
#include "Fm1State.h"
#include "Fm1Ear.h"
#include "Fm1Live.h"
#include "HostSide.h"
#include "Library.h"
#include "OwnBreaks.h"

static constexpr double CORE_RATE = 44100.0;
static constexpr uint32_t BOOT_MS = 5000, CORE_BLOCK = 256;   // (the core works its sound out by blocks of 256 samples)
static uint32_t pktRT(uint8_t b) { return 0x0Fu | (uint32_t) b << 8; }

static juce::AudioProcessorValueTreeState::ParameterLayout layout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    l.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { "volume", 1 }, "Volume",
                                                      juce::NormalisableRange<float>(0.0f, 1.0f), 0.8f));
    l.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID { "sync", 1 }, "Host sync", true));
    // (3 Dec 2026, FLEXOR: "un mode mute dans la VST pour que lorsque je joue un pattern midi dans ableton la vst démarre
    // et s'additionne ... déclenché par le clip, un mode DAW"): while the host plays, the VST silent until a clip sends it
    // notes, then heard (its own pattern and the notes over it) until a whole bar has passed without one
    l.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID { "daw", 1 }, "DAW mode", false));
    // (3 Dec 2026, FLEXOR: "met tout") eight macros the DAW automates, each given a knob function of the firmware (MENU ›
    // Macros): the setting moved as SEL + K or a motion moves it, nothing else of the sound changed
    for (int i = 0; i < LoafBreakerProcessor::NMACRO; ++i)
        l.add(std::make_unique<MacroParam>(juce::ParameterID { "macro" + juce::String(i + 1), 1 }, "MACRO " + juce::String(i + 1),
                                           juce::NormalisableRange<float>(0.0f, 1.0f), 0.0f));
    return l;
}

LoafBreakerProcessor::LoafBreakerProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)
                                      .withOutput("Kick", juce::AudioChannelSet::stereo(), false)
                                      .withOutput("Drums", juce::AudioChannelSet::stereo(), false)
                                      .withOutput("Break", juce::AudioChannelSet::stereo(), false)),
      params(*this, nullptr, "LOAF", layout())
{
    for (int i = 0; i < NMACRO; ++i) {
        macroFn[i] = -1; macroSt[i] = 0; macroRead[i] = 0.0f;
        macroParam[i] = params.getRawParameterValue("macro" + juce::String(i + 1));
    }
    fifo.assign(2 * 8192, 0.0f);          // (before any prepareToPlay: the idle pump uses them too)
    tmpL.assign(8192, 0.0f);
    tmpR.assign(8192, 0.0f);
    chunk.assign(2 * 256, 0.0f);
    events.ensureSize(8192);
    perfMidi.ensureSize(4096);
    hostSide = std::make_unique<HostSide>(*this);
    ownBreaks = std::make_unique<OwnBreaks>(*this);
    library = std::make_unique<Library>(*this);
    exporter = std::make_unique<Exporter>(*this);
    fm1State = std::make_unique<Fm1State>(*this);
    fm1Ear = std::make_unique<Fm1Ear>(*this);
    fm1Live = std::make_unique<Fm1Live>(*this);
    boot();
    startWorker();
    ctl.paused = [this] { return link.busy(); };
    link.beforeOpen = [this] { if (ctl.running()) ctl.stop(); };   // (the controller's ports closed first, here)
    link.afterClose = [this] { if (ctlWant.load()) ctl.start(); };
    link.onRead = [this](const juce::MemoryBlock& i) { desk.readWas(i); };
    link.missing = [this](const juce::MemoryBlock& sent, const juce::MemoryBlock& back) { return desk.differs(Fm1Desk::asItKeeps(sent, back), back); };
    fm1State->start();
    if (ui::settings().getUserSettings()->getBoolValue("fm1ctl", false))
        setController(true);
}

bool LoafBreakerProcessor::picIfNew(uint32_t& serial, PicView& out)
{
    const juce::SpinLock::ScopedLockType sl(picLock);
    if (serial == picBuf.serial || picBuf.cols.empty()) return false;
    out = picBuf;
    serial = picBuf.serial;
    return true;
}

bool LoafBreakerProcessor::boot()
{
    const juce::ScopedLock tl(twinLock);  // (the bank's: before the core's own)
    const juce::ScopedLock sl(lock);
    ready = false;
    ++coreGen;                           // (what was taken from the core of before is nothing any more)
    gestOpen = false;
    heldOct = 0;
    if (! core.load(error))
        return false;
    if (pendingFlash.getSize() > 0)
        core.flashSet(static_cast<const uint8_t*>(pendingFlash.getData()), (uint32_t) pendingFlash.getSize());
    bankNow = ownBreaks->bankAtStart();  // (every break, HD, and the project's own: the FM-1's eight compressed ones without it)
    core.give(bankNow);
    if (twin.loaded()) twin.give(bankNow);
    core.roles(rolesWant);
    core.init(BOOT_MS);                  // the start screen run through silently (5 s of the core's time)
    core.master(1023);
    own = core.edition() != 0;
    brkNow = core.get(0);
    readBreaks(core);
    for (int i = 0; i < 16; ++i) whiteKey[i] = core.keyIndex(0, i);
    for (int i = 0; i < 11; ++i) blackKey[i] = core.keyIndex(1, i);
    core.sync(1);
    coreFrames = 0;
    coreMsDone = 0;
    fifoN = 0;
    tailN = tailAt = 0;
    lateN = lateAt = given = 0;
    clockRunning = false;
    hostWasPlaying = false;
    coreScreenWrites = 0xFFFFFFFFu;
    if (skNames.isEmpty() && core.skN != nullptr) {   // (the knob functions' names, for the macros' menu)
        char nm[32];
        for (int f = 0; f < core.skN(); ++f)
            skNames.add(core.skName(f, nm, (int) sizeof nm) ? juce::String(nm) : juce::String());
    }
    parseMacros();
    hostSide->opened(core);
    error.clear();
    ready = true;
    return true;
}

void LoafBreakerProcessor::parseMacros()   // the macros' functions as the project saved them; their values applied anew
{
    const auto t = juce::StringArray::fromTokens(params.state.getProperty("macros").toString(), ",", "");
    for (int i = 0; i < NMACRO; ++i) {
        macroFn[i] = i < t.size() && t[i].isNotEmpty() ? t[i].getIntValue() : -1;
        macroSt[i] = 0;
        macroApplied[i] = -1.0f;         // (-1: none applied yet: the first block puts the host's value)
    }
}

bool LoafBreakerProcessor::isBusesLayoutSupported(const BusesLayout& l) const
{
    if (l.getMainOutputChannelSet() != juce::AudioChannelSet::stereo() || ! l.inputBuses.isEmpty())
        return false;
    for (int b = 1; b < l.outputBuses.size(); ++b)   // (KICK, DRUMS, BREAK: off, or stereo)
        if (! l.outputBuses[b].isDisabled() && l.outputBuses[b] != juce::AudioChannelSet::stereo())
            return false;
    return true;
}

void LoafBreakerProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    const juce::ScopedLock sl(lock);
    hostRate = sampleRate;
    blockSize = samplesPerBlock;
    mwLen = juce::jmax(16, (int) std::lround(sampleRate / 375.0));   // (~375 columns a second, whatever the rate)         // (the host's buffer: most of the delay a key from the FM-1 waits)
    const int maxCore = (int) std::ceil(samplesPerBlock * CORE_RATE / sampleRate) + 64;
    fifo.assign((size_t) (maxCore + 1024) * 2, 0.0f);
    tmpL.assign((size_t) maxCore + 1024, 0.0f);
    tmpR.assign((size_t) maxCore + 1024, 0.0f);
    chunk.assign(2 * 256, 0.0f);
    schunk.assign(3 * 256, 0.0f);
    sfifo.assign((size_t) (maxCore + 1024) * 3, 0.0f);
    for (auto& t : stmp) t.assign((size_t) juce::jmax(samplesPerBlock, 16) + 16, 0.0f);
    volNow = -1.0f;                      // (the first block at its own volume)
    fifoN = 0;
    interp[0].reset();
    interp[1].reset();
    if (sampleRate != CORE_RATE) {       // (3 Dec 2026) a windowed sinc, its half-length's latency told to the host
        rs.prepare(CORE_RATE / sampleRate, maxCore + 1024);
        for (auto& r : rsS) r.prepare(CORE_RATE / sampleRate, maxCore + 1024);
        setLatencySamples((int) std::lround(SincResampler::latency() * sampleRate / CORE_RATE));
    } else
        setLatencySamples(0);
    loud.prepare(sampleRate);
}

void LoafBreakerProcessor::send(Cmd c, int a, int b)
{
    const auto scope = cmdFifo.write(1);
    if (scope.blockSize1 > 0)
        cmdBuf[scope.startIndex1] = { (uint8_t) c, (int8_t) a, (int16_t) b };
    else if (scope.blockSize2 > 0)
        cmdBuf[scope.startIndex2] = { (uint8_t) c, (int8_t) a, (int16_t) b };
}

void LoafBreakerProcessor::bseqEdit(int op, int a, int b)
{
    const auto scope = cmdFifo.write(1);
    const CmdItem it { (uint8_t) CmdBseq, (int8_t) op, (int16_t) a, (int8_t) juce::jlimit(-127, 127, b) };
    if (scope.blockSize1 > 0) cmdBuf[scope.startIndex1] = it;
    else if (scope.blockSize2 > 0) cmdBuf[scope.startIndex2] = it;
}

void LoafBreakerProcessor::viewEdit(int kind, int op, int a, int b, int c)
{
    const auto scope = cmdFifo.write(1);
    CmdItem it { (uint8_t) CmdView, (int8_t) op, (int16_t) a, (int8_t) juce::jlimit(-127, 127, b) };
    it.d = (int8_t) juce::jlimit(-127, 127, c);
    it.e = (int8_t) kind;
    if (scope.blockSize1 > 0) cmdBuf[scope.startIndex1] = it;
    else if (scope.blockSize2 > 0) cmdBuf[scope.startIndex2] = it;
}

bool LoafBreakerProcessor::viewIfNew(uint32_t& serial, lb_view_t& out) { return toldGet(tView, serial, out); }
bool LoafBreakerProcessor::bseqIfNew(uint32_t& serial, lb_bseq_t& out, bool still) { return toldGet(still ? tBseqStill : tBseq, serial, out); }

void LoafBreakerProcessor::step(int op, int a, int b, int c, int d)
{
    const auto scope = cmdFifo.write(1);
    const CmdItem it { (uint8_t) CmdStep, (int8_t) op, (int16_t) a, (int8_t) b, (int8_t) c, (int8_t) juce::jlimit(-127, 127, d) };
    if (scope.blockSize1 > 0) cmdBuf[scope.startIndex1] = it;
    else if (scope.blockSize2 > 0) cmdBuf[scope.startIndex2] = it;
    static const char* N[14] = { "", "STEPS", "STEP SETTINGS", "LANE", "BREAK STEP", "", "", "", "PATTERN PASTED", "LANE SHIFTED", "BAR COPIED", "DRUMS CLEARED", "BREAK STEPS CLEARED", "PATTERN CLEARED" };
    if (op > 0 && op < 14 && N[op][0]) editName(N[op]);
}

void LoafBreakerProcessor::drainCommands()
{
    {                                    // (a track written whole, from the arranger)
        const juce::SpinLock::ScopedTryLockType tl(trackLock);
        if (tl.isLocked() && trackPending) {
            gesture(2);
            for (int t = 0; t < 8; ++t)
                if (trackPending >> t & 1) core.trackWrite(&trackOut[t]);
            trackPending = 0;
        }
    }
    drainX();
    turnsOut();
    const auto scope = cmdFifo.read(cmdFifo.getNumReady());
    auto run = [this](const CmdItem& it) {
        gesture(it.cmd == CmdKey || (it.cmd == CmdButton && it.a == LB_PLAY) ? 1 : 2);
        if (it.cmd == CmdButton && (it.a == LB_OCTDN || it.a == LB_OCTUP))   // (held, it repeats: one gesture until it is let go)
            heldOct = it.b ? heldOct | 1u << it.a : heldOct & ~(1u << it.a);
        if (it.cmd == CmdButton && it.a == LB_PLAY && it.b && hostSide->playPressed(core, params.getRawParameterValue("sync")->load() > 0.5f)) return;
        if (it.cmd == CmdButton) core.button(it.a, it.b);
        else if (it.cmd == CmdKey && it.a < 0) core.drumHit(-1 - it.a);   // (a sound heard alone: drumHit)
        else if (it.cmd == CmdKey) core.key(it.a, it.b != 0, it.b > 0 ? it.b : 100);
        else if (it.cmd == CmdTurn) core.turn(it.a, it.b);
        else if (it.cmd == CmdTempo) core.tempo(it.b);
        else if (it.cmd == CmdStep) { core.step(it.a, it.b, (uint8_t) it.c, it.d, it.e); }
        else if (it.cmd == CmdSet) { core.set(it.a, it.c, it.b); }
        else if (it.cmd == CmdBreak) core.breakGo(it.b);
        else if (it.cmd == CmdTrack) core.trackPlay(it.a, it.b);
        else if (it.cmd == CmdKeyKnob) core.keyKnobTurn(it.a >> 5, it.a & 31, it.c, it.b);
        else if (it.cmd == CmdBseq && core.bseqEdit != nullptr) core.bseqEdit(it.a, it.b, it.c);
        else if (it.cmd == CmdView && core.viewEdit != nullptr) core.viewEdit(it.e, it.a, it.b, it.c, it.d);
    };
    for (int i = 0; i < scope.blockSize1; ++i) run(cmdBuf[scope.startIndex1 + i]);
    for (int i = 0; i < scope.blockSize2; ++i) run(cmdBuf[scope.startIndex2 + i]);
}

void LoafBreakerProcessor::coreMs()
{
    const bool frame = (coreMsDone % 15u) == 0u;
    if (frame) core.eyes(juce::Time::getMillisecondCounterHiRes() - screenAsked.load() < 1000.0 ? 1 : 0);   // (the FM-1's screen: its pictures only while somebody looks)
    core.ms(frame ? 1 : 0);
    coreMsDone++;
    given = 0;                           // (the core has read what it was given)
    while (lateAt < lateN && given < ROOM) { core.midiIn(late[(size_t) lateAt++]); ++given; }
    if (lateAt == lateN) lateAt = lateN = 0;
    if (frame) {                         // the screen and the LEDs, copied when the core drew
        uint32_t w = core.screen(nullptr);
        if (w != coreScreenWrites) {
            const juce::SpinLock::ScopedTryLockType tl(screenLock);
            if (tl.isLocked()) {
                core.screen(screenBuf);
                core.leds(ledBuf, sizeof ledBuf);
                coreScreenWrites = w;
                screenSerial++;
            }
        }
        playingNow = core.playing();
        if (! playingNow.load()) ahead.stop();
        brkNow = core.get(0);
    }
    if (windows.load() > 0) {
        // (29 Dec 2026) a hand's word doesn't wait for the 30 a second: what it did is on its way within the millisecond, 15 ms apart at the most, while the
        // worker keeps up (the kick's wave came 41 ms after the hand, 77 at worst)
        if (cmdsDone != cmdsTold && coreMsDone - toldMs >= 15u && twinState.load() == 1 && readyQ.getNumReady() == 0 && pushClone(TagHand)) cmdsTold = cmdsDone, toldMs = coreMsDone;
        else if (frame && (coreMsDone / 15u) % 2u == 0u) {   // (30 a second while the window is open: all it shows, worked out elsewhere)
            if (twinState.load() == 1) { if (pushClone(0)) cmdsTold = cmdsDone, toldMs = coreMsDone; }
            else if (twinState.load() == 2) {   // (no silent core on this machine: here, as until 0.9.138)
                serveWindow(core, cmdsDone, true, juce::Time::getMillisecondCounterHiRes());
                if (! playingNow.load()) servePictures(core);
            }
        }
    }
}

void LoafBreakerProcessor::produceCore(int n)
{
    while (n > 0) {
        const uint64_t nextMs = (coreMsDone + 1) * 441u / 10u;   // the core's next millisecond, in frames
        if (coreFrames >= nextMs) {
            coreMs();
            continue;
        }
        const int m = (int) std::min<uint64_t>((uint64_t) std::min(n, 256), nextMs - coreFrames);
        core.audioEx(chunk.data(), schunk.data(), (uint32_t) m);
        fm1Ear->mix(core, chunk.data(), schunk.data(), m, coreFrames, isNonRealtime());
        ahead.mix(coreGen.load(), (int64_t) coreFrames, chunk.data(), schunk.data(), m);
        float pk[3] = {};                // (KICK, DRUMS, BREAK for the window's levels: the largest since it last looked)
        for (int i = 0; i < m; ++i)
            for (int c = 0; c < 3; ++c) pk[c] = juce::jmax(pk[c], std::abs(schunk[(size_t) (3 * i + c)]));
        for (int c = 0; c < 3; ++c)
            if (float was = peakStem[c].load(); pk[c] > was && ! peakStem[c].compare_exchange_strong(was, pk[c])) peakStem[c] = pk[c];   // (it looked just now)
        mwWho[(size_t) (coreFrames / 44u) & 255u] = { pk[0], pk[1], pk[2] };
        std::copy(chunk.begin(), chunk.begin() + 2 * m, fifo.begin() + 2 * fifoN);
        std::copy(schunk.begin(), schunk.begin() + 3 * m, sfifo.begin() + 3 * fifoN);
        for (int i = 0; tailAt < tailN && i < m; ++i, ++tailAt) {   // (startHere)
            const float g = 1.0f - (float) (tailAt + 1) / (float) tailN;
            for (int c = 0; c < 2; ++c) fifo[(size_t) (2 * (fifoN + i) + c)] += g * tail[(size_t) (2 * tailAt + c)];
            for (int c = 0; c < 3; ++c) sfifo[(size_t) (3 * (fifoN + i) + c)] += g * stail[(size_t) (3 * tailAt + c)];
        }
        fifoN += m;
        coreFrames += (uint64_t) m;
        n -= m;
    }
}

void LoafBreakerProcessor::sendMidi(uint32_t pkt)
{
    const uint32_t b = pkt >> 8 & 0xFFu;
    if (b == 0xF8u) ahead.tick = (uint64_t) ++tickN << 44 | (coreFrames & 0xFFFFFFFFFFFull);
    else if (b >= 0xFAu) { aheadRt++; ahead.stop(); }   // (it starts again, elsewhere: the loop that plays, until the next beat)
    // (29 Dec 2026) more at once than the FM-1's cable holds, 256 (a DAW's panic: an end for every note of every channel): the rest was lost, a held note's end
    // with it. It waits for the next millisecond; the clock never does
    if (b < 0xF8u && (lateN != 0 || given >= ROOM)) { if (lateN < (int) late.size()) late[(size_t) lateN++] = pkt; return; }
    ++given;
    core.midiIn(pkt);
}

void LoafBreakerProcessor::aheadWatch()
{
    ahead.live = ! isNonRealtime();
    ahead.epoch = aheadEpoch();
    if (! ahead.wanted.load()) { aheadBpm = 0.0f; return; }
    if (auto* ph = getPlayHead())        // (the DAW's tempo turned while the plugin plays by itself: no tick says it)
        if (auto pos = ph->getPosition())
            if (const auto b = pos->getBpm(); b.hasValue() && std::abs((float) *b - aheadBpm) > 0.0f) { if (aheadBpm > 0.0f) aheadRt++; aheadBpm = (float) *b; }
}

// a sound heard alone from the library or a backup, over the output (a DAW mode's silence too)
void LoafBreakerProcessor::heardOver(float* l, float* r, int n, float gain)
{
    const juce::SpinLock::ScopedTryLockType pl(previewLock);
    if (! pl.isLocked() || (previewN == 0 && std::abs(previewEase[0]) + std::abs(previewEase[1]) <= 0.0f)) return;
    const double step = CORE_RATE / hostRate;
    for (int i = 0; i < n; ++i, previewAt += step) {
        const auto k = (size_t) previewAt;
        const auto w = (float) (previewAt - (double) k);
        for (int c = 0; c < 2; ++c) {
            const float a = k < previewN ? preview[2 * k + (size_t) c] : 0.0f, b = k + 1 < previewN ? preview[2 * k + 2 + (size_t) c] : 0.0f;
            previewWas[c] = a + (b - a) * w;
            if (float* o = c == 0 ? l : r) o[i] += (previewWas[c] + previewEase[c]) * gain;
            previewEase[c] = std::abs(previewEase[c]) < 1.0e-5f ? 0.0f : previewEase[c] * 0.975f;
        }
    }
    if (previewAt >= (double) previewN) previewN = 0;
}

// (28 Dec 2026) The core hears a START when its next block of 256 begins, up to 7 ms after it, and takes some beats to catch up. So that its bar 1 is on the
// DAW's line, the block it is in ends here: the rest of it, worked out already, fades out over the new one
void LoafBreakerProcessor::startHere()
{
    const auto gone = (uint32_t) (((uint64_t) BOOT_MS * 441u / 10u + coreFrames) % CORE_BLOCK);
    tailN = tailAt = 0;
    if (gone == 0) return;
    core.audioEx(tail.data(), stail.data(), CORE_BLOCK - gone);
    coreFrames += CORE_BLOCK - gone;
    tailN = (int) (CORE_BLOCK - gone);
}

// (9 Dec 2026) the host's slice and drum notes going into the core: marked, so the core's own report of them (lb_perf_out)
// is not sent back to the DAW (a clip recorded from the VST's output and played into it would come out twice)
void LoafBreakerProcessor::echoNote(int st, int note, int vel)
{
    const bool on = (st & 0xF0) == 0x90 && vel > 0;
    int n = note == 44 ? 42 : note;      // (44: the core plays the hat, reported as 42)
    if (! ((n >= 48 && n < 64) || n == 36 || n == 38 || n == 39 || n == 42 || n == 46)) return;
    if (! on) return;                    // (its end: perfDrain, as its start went)
    echoN[n]++;
    echoT[n] = hostSamples;
}

// the player's notes since, into the block's MIDI out: each at its place in [from, until) (the core's frames back from the
// last one made, at the host's rate)
void LoafBreakerProcessor::perfDrain(int from, int until, double ratio)
{
    if (core.perfOut == nullptr) return;
    uint32_t msg, ago;
    const int64_t keep = (int64_t) (0.25 * hostRate);   // (an echo not seen within a quarter second: forgotten)
    while (core.perfOut(&msg, &ago)) {
        const int st = (int) (msg & 0xFF), note = (int) (msg >> 8 & 0x7F), vel = (int) (msg >> 16 & 0x7F);
        const bool on = (st & 0xF0) == 0x90;
        if (! on && note < 48) {         // a drum's off, right after its on: dropped with it
            if (echoDrop[note]) { echoDrop[note] = false; continue; }
        } else if (! on) {               // (29 Dec 2026) an end goes out if its start did, whoever let go: a key held as the DAW stopped (its own ends sent then)
            if (! perfOn[note]) continue;   // lost the end of its note, on for good in the DAW
            perfOn[note] = false;
        } else {
            if (echoN[note] > 0 && hostSamples - echoT[note] > keep)
                echoN[note] = 0;
            if (echoN[note] > 0) {       // the host's own note, back from the core: not sent again
                echoN[note]--;
                if (note < 48) echoDrop[note] = true;
                continue;
            }
            if (note >= 48) perfOn[note] = true;
        }
        const int at = juce::jlimit(from, juce::jmax(from, until - 1), until - 1 - (int) ((double) ago / ratio));
        const int ch = (st & 0x0F) + 1;
        perfMidi.addEvent(on ? juce::MidiMessage::noteOn(ch, note, (juce::uint8) juce::jmax(1, vel))
                             : juce::MidiMessage::noteOff(ch, note), at);
    }
}

// ---- the FM-1 as the controller (Fm1Ctl.h says the messages) ----
void LoafBreakerProcessor::setController(bool on)
{
    if (on && fm1Live && fm1Live->isOn()) fm1Live->off();   // (one or the other: it silences the FM-1)
    ctlWant = on;
    ui::settings().getUserSettings()->setValue("fm1ctl", on);
    if (on)
        ctl.start();
    else {
        ctl.stop();
        ctlState = 0;
        ctlKeys = ctlBtns = 0;
    }
}

void LoafBreakerProcessor::ctlApply(uint32_t msg)
{
    const int st = (int) (msg & 0xFF), a = (int) (msg >> 8 & 0x7F), v = (int) (msg >> 16 & 0x7F);
    const bool down = st == 0x9F && v > 0;
    if (st == 0x9F || st == 0x8F) {
        if (a < 14) {                    // a button (LB_* = B_*)
            gesture(a == LB_PLAY ? 1 : 2);
            if (a == LB_OCTDN || a == LB_OCTUP) heldOct = down ? heldOct | 1u << a : heldOct & ~(1u << a);
            if (! (a == LB_PLAY && down && hostSide->playPressed(core, params.getRawParameterValue("sync")->load() > 0.5f))) core.button(a, down ? 1 : 0);
            if (down) { fm1EvKind = 1; fm1EvIdx = a; fm1EvD = 0; fm1EvN++; }
            ctlBtns = down ? ctlBtns.load() | 1u << a : ctlBtns.load() & ~(1u << a);
        } else if (a >= 16 && a < 43) {  // a key, F3 .. G5
            gesture(1);
            core.key(a - 16, down, 127);
            if (down) { fm1EvKind = 2; fm1EvIdx = a - 16; fm1EvD = 0; fm1EvN++; }
            ctlKeys = down ? ctlKeys.load() | 1u << (a - 16) : ctlKeys.load() & ~(1u << (a - 16));
        }
    } else if (st == 0xBF) {
        if (a >= 16 && a < 23 && v != 64) {
            const int r = a - 16, d = v - 64;
            gesture(2);
            core.turnHw(r, d);
            fm1EvKind = 3; fm1EvIdx = r; fm1EvD = d; fm1EvN++;           // (LB_SELECT .. LB_K4 = EN_*: as the FM-1 reads them, SELECT the tempo there)
        }
        else if (a == 25)
            ctlMlo = v & 7;
        else if (a == 24)
            core.master(v << 3 | ctlMlo);
        else if (a == 127 && v)
            ctlAnswer = juce::Time::getMillisecondCounterHiRes();
    }
}

void LoafBreakerProcessor::ctlServe()
{
    if (! ctlWant.load()) {
        if (ctlWas) core.ctlKeys(0);     // (the page's keys again)
        ctlWas = false;
        return;
    }
    const double now = juce::Time::getMillisecondCounterHiRes();
    uint32_t msg;
    while (ctl.popIn(msg))
        ctlApply(msg);
    bool pushed = false;
    if (! ctlWas || now - ctlKeepT >= 1000.0) {   // on, and every second: the FM-1 stays CONTROLLER (3 s without: off)
        ctlWas = true;
        ctlKeepT = now;
        ctl.pushOut(0xBF | 127u << 8 | 1u << 16);
        pushed = true;
    }
    const bool alive = now - ctlAnswer < 2500.0;
    if (alive && ctlState.load() != 2)   // (just come into CONTROLLER: it is dark, all its lights again)
        ctlFullT = 0.0;
    ctlState = alive ? 2 : 1;
    core.ctlKeys(alive ? 1 : 0);         // (FLEXOR: "ne pas commander les pas du séquenceur ... avec les 16 white keys": the
                                         // FM-1 playing it, its white keys the slices on SEQ too, as on HOME)
    if (! alive && (ctlKeys.load() | ctlBtns.load())) {   // (gone, unplugged: what it held let go)
        for (int k = 0; k < 27; ++k)
            if (ctlKeys.load() >> k & 1u) core.key(k, false, 0);
        for (int b = 0; b < 14; ++b)
            if (ctlBtns.load() >> b & 1u) core.button(b, 0);
        ctlKeys = ctlBtns = 0;
        heldOct = 0;
    }
    // the lights: every audio block (FLEXOR: "la latence très minimale"), the changed ones; all again every 5 s
    uint32_t o[6] {};
    core.lights(o);
    const bool full = now - ctlFullT >= 5000.0;
    if (full)
        ctlFullT = now;
    for (int i = 0; i < 43; ++i) {
        uint8_t lv = 0;
        if (i <= 14)                     // the buttons, 14 PLAY's green
            lv = o[0] >> i & 1u ? 3 : o[1] >> i & 1u ? 1 : 0;
        else if (i >= 16) {
            const int k = i - 16;
            lv = o[2] >> k & 1u ? 3 : o[3] >> k & 1u ? 2 : o[4] >> k & 1u ? 1 : 0;
        } else
            continue;
        if (lv != ctlSent[i] || full) {
            ctlSent[i] = lv;
            ctl.pushOut(lv ? (0x9Fu | (uint32_t) i << 8 | (uint32_t) lv << 16) : (0x8Fu | (uint32_t) i << 8));
            pushed = true;
        }
    }
    if (pushed)
        ctl.flush();
}

// the host's transport, as LOAF BREAKER's MIDI clock in: started at the host's next bar (4/4), 24 ticks a beat, stopped
// with the host; messages put in `out` at their sample offsets (as the 0xF0.. bytes, sent to the core in order)
void LoafBreakerProcessor::hostClock(int numSamples, juce::MidiBuffer& out)
{
    auto* ph = getPlayHead();
    if (ph == nullptr)
        return;
    const auto pos = ph->getPosition();
    if (! pos.hasValue())
        return;
    const bool playing = pos->getIsPlaying();
    const double bpm = pos->getBpm().orFallback(170.0);
    // (3 Dec 2026, FLEXOR: "sur ableton mac le bpm ne se synchronise pas et ne s'actualise pas correctement"): the
    // host's tempo itself, every block, playing or stopped; the core no longer measures it from the clock's ticks
    if (pos->getBpm().hasValue() && core.hostTempo != nullptr)
        core.hostTempo((float) bpm), hostBpm = (float) bpm;
    const auto ppqOpt = pos->getPpqPosition();
    if (! playing || ! ppqOpt.hasValue()) {
        if (clockRunning || hostWasPlaying)
            out.addEvent(juce::MidiMessage::midiStop(), 0);
        clockRunning = false;
        hostWasPlaying = false;
        return;
    }
    const double ppq0 = *ppqOpt, spq = hostRate * 60.0 / bpm;   // samples a quarter note
    if (! hostWasPlaying) {               // just started: LOAF BREAKER starts at the next bar (now if on one)
        loudResetWanted = true;           // (the integrated loudness from the start)
        const double bar = std::ceil(ppq0 / 4.0 - 1e-6) * 4.0;
        startAtPpq = bar;
        nextTick = (int64_t) std::ceil(ppq0 * 24.0 - 1e-6);
        hostWasPlaying = true;
    }
    const double ppq1 = ppq0 + numSamples / spq;
    if (! clockRunning && startAtPpq < ppq1) {
        const int at = juce::jlimit(0, numSamples - 1, (int) ((startAtPpq - ppq0) * spq));
        out.addEvent(juce::MidiMessage::midiStart(), at);
        clockRunning = true;
        nextTick = (int64_t) std::llround(startAtPpq * 24.0);
    }
    if ((double) nextTick < ppq0 * 24.0 - 48.0)   // (the host jumped: a loop, a locate)
        nextTick = (int64_t) std::ceil(ppq0 * 24.0 - 1e-6);
    while ((double) nextTick / 24.0 < ppq1) {
        const int at = juce::jlimit(0, numSamples - 1, (int) (((double) nextTick / 24.0 - ppq0) * spq));
        out.addEvent(juce::MidiMessage::midiClock(), at);
        nextTick++;
    }
}

void LoafBreakerProcessor::block(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi, bool bypassed)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    buffer.clear();
    std::optional<juce::ScopedLock> whole;   // (a render: nobody listens, and no block may be missing from the file)
    if (isNonRealtime()) whole.emplace(lock);
    const juce::ScopedTryLock sl(lock);
    if (! sl.isLocked() || ! ready || ! core.loaded()) {
        midi.clear();                    // (9 Dec 2026: the VST gives MIDI out now: the host's own never handed back)
        return;
    }
    lastAudioMs = juce::Time::getMillisecondCounterHiRes();
    drainCommands();
    events.clear();
    const bool synced = params.getRawParameterValue("sync")->load() > 0.5f, asBefore = hostSide->asBefore();
    const bool pressed = hostSide->look(n, hostRate, getPlayHead());   // (where the DAW is in this block)
    if (! asBefore) {
        if (pressed) loudResetWanted = true;
        hostSide->clock(core, synced, events);
    } else {
        if (synced) hostClock(n, events);
        else core.hostTempo(0.0f), hostBpm = 0.0f;       // (SYNC off: the VST's own tempo)
        hostSide->sayDoing(synced, hostWasPlaying, clockRunning);
    }
    core.sync(synced);
    if (core.skSet != nullptr)           // (3 Dec 2026) the macros: a host value moved, its function moved there
        for (int i = 0; i < NMACRO; ++i) {
            const int fn = macroFn[i].load();
            if (fn < 0) continue;
            if (macroSt[i].load() == 1) {   // (a function just given: the macro takes its value, nothing moved)
                macroRead[i] = core.skGet(fn);
                macroApplied[i] = macroRead[i];
                macroSt[i] = 2;
                continue;
            }
            if (macroSt[i].load() == 2) continue;
            const float v = macroParam[i]->load();
            if (std::abs(v - macroApplied[i]) > 0.002f) {
                core.skSet(fn, v);
                macroApplied[i] = v;
                extDone++;
            }
        }
    hostSide->settings(core, n * 1000.0 / hostRate);
    const bool ctlOn = ctlWant.load();
    float dawTo = 1.0f;                  // (DAW mode: the gate, worked out before the host's MIDI is taken)
    if (params.getRawParameterValue("daw")->load() > 0.5f) {
        double ppq = -1.0;
        bool hplay = false;
        if (auto* ph = getPlayHead())
            if (auto pos = ph->getPosition()) {
                hplay = pos->getIsPlaying();
                if (auto q = pos->getPpqPosition()) ppq = *q;
            }
        bool note = false;
        if (! asBefore) dawLines += hostSide->barLines();
        for (const auto m : midi) {
            const auto& msg = m.getMessage();
            if (msg.isNoteOn() && ! (ctlOn && msg.getChannel() == 16)) note = true;
        }
        if (! hplay)                     // (the host stopped: heard, to edit and audition)
            dawGate = false, dawTo = 1.0f;
        else {
            if (note) {
                dawGate = true;
                dawLastPpq = ppq;
                dawSince = 0;
                dawLines = 0;
            } else if (dawGate) {
                dawSince += n;
                // off at the bar line once a whole bar has passed without a note (no position: two seconds)
                // (28 Dec 2026: its own bars, 3/4 and the others, counted: the DAW's loop going back is on its way too)
                if (! asBefore && ppq >= 0.0 ? dawLines >= 2
                    : ppq >= 0.0 && dawLastPpq >= 0.0 ? ppq >= (std::floor(dawLastPpq / 4.0) + 2.0) * 4.0 : dawSince > (int64_t) (2.0 * hostRate))
                    dawGate = false;
            }
            dawTo = dawGate ? 1.0f : 0.0f;
        }
        dawShown = hplay ? (dawGate ? 2 : 1) : 2;
    } else {
        dawGate = false;
        dawShown = 0;
    }
    for (const auto m : midi) {
        const auto* d = m.data;          // (29 Dec 2026: not a message made of it: its bytes went with it, before the last line here)
        if (ctlOn && m.numBytes >= 3 && d[0] >= 0x80 && d[0] < 0xF0 && (d[0] & 0x0F) == 0x0F) {
            if (! ctl.inOpen.load())     // (the FM-1 through the DAW: its port is the DAW's; else its own port has it)
                ctlApply((uint32_t) d[0] | (uint32_t) d[1] << 8 | (uint32_t) d[2] << 16);
            continue;                    // (channel 16 is the FM-1's while it plays the VST: never notes)
        }
        events.addEvent(d, m.numBytes, m.samplePosition);
        if (! asBefore) hostSide->note(d, m.numBytes, m.samplePosition, events);
    }
    midi.clear();
    ctlServe();
    aheadWatch();

    const double ratio = CORE_RATE / hostRate;
    float* outL = buffer.getWritePointer(0);
    float* outR = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : nullptr;
    // (29 Dec 2026: turned, it went from one block to the next in one step, a click at each. While it moves it is laid on last; still, it is as it always was)
    const float vol = params.getRawParameterValue("volume")->load();
    if (volNow < 0.0f) volNow = vol;
    const bool volMoves = std::abs(volNow - vol) > 0.0f;
    const float gain = volMoves ? 1.0f : vol;
    // (3 Dec 2026) KICK, DRUMS, BREAK: buses 1-3 when the DAW turned them on; mono stems, the right side a copy
    float* stemOut[3] = { nullptr, nullptr, nullptr };
    for (int c = 0; c < 3; ++c) {
        if (c + 1 < getBusCount(false) && getBus(false, c + 1)->isEnabled()) {
            auto b = getBusBuffer(buffer, false, c + 1);
            if (b.getNumChannels() > 0) {
                stemOut[c] = b.getWritePointer(0);
            }
        }
    }
    int done = 0;
    auto it = events.cbegin();
    const auto due = [&](int at) {       // the events up to there, to the core
        bool begins = false;
        while (it != events.cend() && (*it).samplePosition <= at) {
            const auto msg = (*it).getMessage();
            const auto* d = msg.getRawData();
            const int len = msg.getRawDataSize();
            if (len >= 1 && d[0] >= 0xF8) {
                if ((d[0] == 0xFA || d[0] == 0xFC) && ! asBefore) { begins = true; startHere(); }
                sendMidi(pktRT(d[0]));
            }
            else if (len >= 2 && d[0] >= 0x80 && d[0] < 0xF0) {
                if (len > 2 && (d[0] & 0xE0) == 0x80) echoNote(d[0], d[1], d[2]);
                extDone++;
                sendMidi((uint32_t) (d[0] >> 4) | (uint32_t) d[0] << 8 | (uint32_t) d[1] << 16
                         | (uint32_t) (len > 2 ? d[2] : 0) << 24);
            }
            ++it;
        }
        if (begins) coreMs();            // (its START, its STOP heard now, before its next block)
    };
    while (done < n) {
        // the events due now; then the samples up to the next one
        int until = n;
        due(done);
        if (it != events.cend())
            until = juce::jmin(n, juce::jmax(done + 1, (*it).samplePosition));   // (29 Dec 2026: an event past the end: the sound was written past the DAW's block)
        // (26 Nov 2026, FLEXOR: "compatible avec Ableton et FL Studio": FL Studio, among others, may hand a block longer
        // than prepareToPlay's; the buffers are sized for that one: the samples worked out a prepared block at a time)
        until = juce::jmin(until, done + juce::jmax(16, blockSize.load()));
        const int m = until - done;
        if (hostRate == CORE_RATE) {
            produceCore(m);
            perfDrain(done, until, 1.0);
            for (int i = 0; i < m; ++i) {
                outL[done + i] = fifo[2 * i] * gain;
                if (outR) outR[done + i] = fifo[2 * i + 1] * gain;
            }
            for (int c = 0; c < 3; ++c)
                if (stemOut[c])
                    for (int i = 0; i < m; ++i)
                        stemOut[c][done + i] = sfifo[(size_t) (3 * i + c)] * gain;
            fifoN = 0;
        } else {                         // (3 Dec 2026: a windowed sinc, not Lagrange's four points)
            const int need = rs.needed(ratio, m);
            if (need > 0) {
                produceCore(need);
                perfDrain(done, until, ratio);
                rs.push(fifo.data(), fifoN);
                rsS[0].pushPair(sfifo.data(), fifoN, 3, 0, 1);   // (always fed: the stems in step with the main)
                rsS[1].pushPair(sfifo.data(), fifoN, 3, 2, 2);
                fifoN = 0;
            }
            rs.process(ratio, outL + done, outR ? outR + done : nullptr, m);
            for (int i = 0; i < m; ++i) {
                outL[done + i] *= gain;
                if (outR) outR[done + i] *= gain;
            }
            float* so[3];                // (an output off: into scratch, its input consumed all the same)
            for (int c = 0; c < 3; ++c) so[c] = stemOut[c] ? stemOut[c] + done : stmp[c].data();
            rsS[0].process(ratio, so[0], so[1], m);
            rsS[1].process(ratio, so[2], nullptr, m);
            for (int c = 0; c < 3; ++c)
                if (stemOut[c])
                    for (int i = 0; i < m; ++i)
                        stemOut[c][done + i] *= gain;
        }
        done = until;
    }
    due(std::numeric_limits<int>::max());   // (29 Dec 2026: a block of no sample, an event past the end: a note's end was lost and the note held for ever)
    if (dawTo != 1.0f || dawGain != 1.0f) {   // (DAW mode: in and out over 5 ms, no click)
        const float st = (float) (1.0 / (0.005 * hostRate));
        for (int i = 0; i < n; ++i) {
            dawGain += juce::jlimit(-st, st, dawTo - dawGain);
            outL[i] *= dawGain;
            if (outR) outR[i] *= dawGain;
            for (int c = 0; c < 3; ++c)
                if (stemOut[c]) stemOut[c][i] *= dawGain;
        }
    }
    for (int c = 0; c < 3; ++c)          // (each stem's right side its left: mono, as the FM-1's voices are)
        if (c + 1 < getBusCount(false) && getBus(false, c + 1)->isEnabled()) {
            auto b = getBusBuffer(buffer, false, c + 1);
            if (b.getNumChannels() > 1) {
                b.copyFrom(1, 0, b, 0, 0, n);
            }
        }
    heardOver(outL, outR, n, gain);
    if (volMoves) {
        const float st = (float) (1.0 / (0.010 * hostRate));
        for (int i = 0; i < n; ++i) {
            volNow += juce::jlimit(-st, st, vol - volNow);
            for (int c = 0; c < buffer.getNumChannels(); ++c) buffer.getWritePointer(c)[i] *= volNow;
        }
    }
    if (bypassed || bypGain != 1.0f) {
        const float to = bypassed ? 0.0f : 1.0f, st = (float) (1.0 / (0.005 * hostRate));
        for (int i = 0; i < n; ++i) {
            bypGain += juce::jlimit(-st, st, to - bypGain);
            for (int c = 0; c < buffer.getNumChannels(); ++c) buffer.getWritePointer(c)[i] *= bypGain;
        }
    }
    {                                    // the meters and the scope
        float pl = 0.0f, pr = 0.0f;
        int at = scopeAt.load();
        mwStep = CORE_RATE / hostRate, mwPos = (double) coreFrames - mwStep * n;
        for (int i = 0; i < n; ++i) {
            const float a = outL[i], b = outR ? outR[i] : a;
            pl = juce::jmax(pl, std::abs(a));
            pr = juce::jmax(pr, std::abs(b));
            scopeRing[(size_t) at] = 0.5f * (a + b);
            loud.add(a, b);                  // (the LUFS and true peak: read, never changed)
            at = (at + 1) % (int) scopeRing.size();
            mwFeed(0.5f * (a + b));      // the Master's waveform
        }
        scopeAt = at;
        if (loudResetWanted.exchange(false)) loud.reset();
        lufsM = (float) loud.momentary;
        lufsS = (float) loud.shortTerm;
        lufsI = (float) loud.integrated;
        tpDb = loud.truePeak > 1e-9 ? (float) (20.0 * std::log10(loud.truePeak)) : -100.0f;
        peakL = juce::jmax(peakL.load(), pl);
        peakR = juce::jmax(peakR.load(), pr);
    }
    uint32_t pkt;
    while (core.midiOut(&pkt))           // (the core's MIDI out: not passed on yet)
        ;
    // (9 Dec 2026) what the player played, out to the DAW: Ableton records it on a MIDI track whose MIDI From is this one
    if (! bypassed) midi.addEvents(perfMidi, 0, n, 0);
    else for (const auto e : perfMidi) if (e.getMessage().isNoteOff()) midi.addEvent(e.getMessage(), e.samplePosition);   // (what it had started ends)
    if (n > 0) perfMidi.clear();         // (a block of nothing takes none)
    hostSamples += n;
    gestureTick();
    runJob();                            // (what the silent core asks: a copy of this one's state, a state put in)
}

void LoafBreakerProcessor::idlePump()
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    if (now - lastAudioMs.load() < 250.0) {
        idleFrom = 0.0;
        return;
    }
    if (idleFrom == 0.0) {
        idleFrom = now;
        return;
    }
    const juce::ScopedTryLock sl(lock);
    if (! sl.isLocked() || ! ready || ! core.loaded())
        return;
    if (chunk.size() < 2 * 256 || schunk.size() < 3 * 256 || fifo.size() < 2 * 256 || sfifo.size() < 3 * 256) {
        chunk.assign(2 * 256, 0.0f);     // (4 Dec 2026: no audio device ever opened, so no prepareToPlay: the
        schunk.assign(3 * 256, 0.0f);    // Standalone with no sound card crashed here, its buffers empty)
        fifo.assign(2 * 256, 0.0f);
        sfifo.assign(3 * 256, 0.0f);
        fifoN = 0;
    }
    drainCommands();
    ahead.epoch = aheadEpoch();
    ctlServe();
    const int frames = juce::jlimit(0, 44100 / 4, (int) ((now - idleFrom) * CORE_RATE / 1000.0));
    idleFrom += frames * 1000.0 / CORE_RATE;
    hostSide->settings(core, frames * 1000.0 / CORE_RATE);
    int left = frames;
    while (left > 0) {                   // (the sound drawn and dropped, in pieces the FIFO holds)
        const int m = juce::jmin(left, 256);
        produceCore(m);
        const float g = params.getRawParameterValue("volume")->load();
        mwStep = 1.0, mwPos = (double) coreFrames - m;
        for (int i = 0; i < m; ++i)      // (no audio running: the Master's waveform all the same, as the core plays)
            mwFeed(0.5f * (fifo[(size_t) (2 * i)] + fifo[(size_t) (2 * i + 1)]) * g);
        fifoN = 0;
        left -= m;
    }
    uint32_t msg, ago;                   // (no host to hear them: the player's notes dropped, but the end of one it has, for its next block)
    if (core.perfOut != nullptr)
        while (core.perfOut(&msg, &ago)) {
            const int note = (int) (msg >> 8 & 0x7F);
            if ((msg & 0xF0) == 0x80 && perfOn[note]) perfOn[note] = false, perfMidi.addEvent(juce::MidiMessage::noteOff((int) (msg & 0x0F) + 1, note), 0);
        }
    gestureTick();
    runJob();
}

bool LoafBreakerProcessor::modelIfNew(uint32_t& serial, lb_model_t& out, bool still) { return toldGet(still ? tModelStill : tModel, serial, out); }

bool LoafBreakerProcessor::keyKnobsIfNew(uint32_t& serial, lb_keyknobs_t& out) { return toldGet(tKey, serial, out); }

void LoafBreakerProcessor::keyKnobTurn(int black, int i, int k, int d)
{
    if (d == 0) return;
    const auto scope = cmdFifo.write(1);
    const CmdItem it { (uint8_t) CmdKeyKnob, (int8_t) (black * 32 + i), (int16_t) juce::jlimit(-100, 100, d), (int8_t) k, 0, 0 };
    if (scope.blockSize1 > 0) cmdBuf[scope.startIndex1] = it;
    else if (scope.blockSize2 > 0) cmdBuf[scope.startIndex2] = it;
}

void LoafBreakerProcessor::setValue(int part, int knob, int steps)
{
    if (steps == 0) return;
    const auto scope = cmdFifo.write(1);
    const CmdItem it { (uint8_t) CmdSet, (int8_t) part, (int16_t) juce::jlimit(-1000, 1000, steps), (int8_t) knob, 0, 0 };
    if (scope.blockSize1 > 0) cmdBuf[scope.startIndex1] = it;
    else if (scope.blockSize2 > 0) cmdBuf[scope.startIndex2] = it;
}

bool LoafBreakerProcessor::partsIfNew(uint32_t& serial, PartsView& out)
{
    const juce::SpinLock::ScopedLockType sl(menuLock);
    if (serial == partsSerial) return false;
    out.parts.assign(partsBuf, partsBuf + nParts);
    out.fx.clear();
    for (int i = 0; i < nFx; ++i) out.fx.add(juce::String(fxNames[i]));
    out.fxCur = nFx > 0 ? fxCur : -1;
    out.serial = serial = partsSerial;
    return true;
}

int LoafBreakerProcessor::askOptions(int part, int knob, const char* partName, const char* knobName)
{
    const juce::SpinLock::ScopedLockType sl(menuLock);
    if (nAsks >= 16) return -1;
    OptAsk& a = asks[nAsks++];
    a.id = nextAsk++;
    a.part = part;
    a.knob = knob;
    juce::String(partName).copyToUTF8(a.pname, sizeof a.pname);
    juce::String(knobName).copyToUTF8(a.kname, sizeof a.kname);
    answers[a.id % 16].id = -1;
    return a.id;
}

bool LoafBreakerProcessor::takeOptions(int id, lb_opts_t& out)
{
    const juce::SpinLock::ScopedLockType sl(menuLock);
    auto& r = answers[id % 16];
    if (r.id != id) return false;
    r.id = -1;
    if (! r.ok) { out.n = 0; return true; }
    out = r.o;
    return true;
}

bool LoafBreakerProcessor::tracksIfNew(uint32_t& serial, std::vector<lb_track_t>& out)
{
    const juce::SpinLock::ScopedLockType sl(dataLock);
    if (serial == tTracks.n) return false;
    out.assign(tTracks.v.t, tTracks.v.t + 8);
    serial = tTracks.n;
    return true;
}

void LoafBreakerProcessor::trackWrite(const lb_track_t& t)
{
    const juce::SpinLock::ScopedLockType sl(trackLock);
    const int i = juce::jlimit(0, 7, t.track);
    trackOut[i] = t;
    trackPending = (uint8_t) (trackPending | 1 << i);
}

bool LoafBreakerProcessor::seqIfNew(uint32_t& serial, lb_seq_t& out, bool still) { return toldGet(still ? tSeqStill : tSeq, serial, out); }
bool LoafBreakerProcessor::beatIfNew(uint32_t& serial, Beat& out) { return toldGet(tBeat, serial, out); }
bool LoafBreakerProcessor::chainsIfNew(uint32_t& serial, lb_chains_t& out) { return toldGet(tChains, serial, out); }
bool LoafBreakerProcessor::dropIfNew(uint32_t& serial, lb_drop_t& out) { return toldGet(tDrop, serial, out); }
bool LoafBreakerProcessor::kkeysIfNew(uint32_t& serial, lb_kkeys_t& out) { return toldGet(tKKeys, serial, out); }
bool LoafBreakerProcessor::lookIfNew(uint32_t& serial, lb_look_t& out) { return toldGet(tLook, serial, out); }
bool LoafBreakerProcessor::eqIfNew(int what, uint32_t& serial, EqCurve& out) { return toldGet(tEq[juce::jlimit(0, 2, what)], serial, out); }
bool LoafBreakerProcessor::fnsIfNew(uint32_t& serial, Fns& out) { return toldGet(tFns, serial, out); }
bool LoafBreakerProcessor::pageIfNew(int kind, uint32_t& serial, lb_view_t& out) { return toldGet(tPage[juce::jlimit(1, 8, kind) - 1], serial, out); }
bool LoafBreakerProcessor::twentyIfNew(uint32_t& serial, Twenty& out) { return toldGet(tTwenty, serial, out); }
bool LoafBreakerProcessor::shaperIfNew(uint32_t& serial, Shaper& out) { return toldGet(tShaper, serial, out); }
bool LoafBreakerProcessor::ownsIfNew(uint32_t& serial, uint8_t* out)
{
    const juce::SpinLock::ScopedLockType sl(dataLock);
    if (serial == tOwns.n) return false;
    std::memcpy(out, tOwns.v.b, sizeof tOwns.v.b);
    serial = tOwns.n;
    return true;
}

bool LoafBreakerProcessor::patternsIfNew(uint32_t& serial, uint8_t* out)
{
    const juce::SpinLock::ScopedLockType sl(dataLock);
    if (serial == tPats.n)
        return false;
    std::memcpy(out, tPats.v.b, sizeof tPats.v.b);
    serial = tPats.n;
    return true;
}

bool LoafBreakerProcessor::waveIfNew(uint32_t& serial, WaveView& out)
{
    const juce::SpinLock::ScopedLockType sl(dataLock);
    if (serial == waveBuf.serial || waveBuf.cols.empty())
        return false;
    out = waveBuf;
    serial = waveBuf.serial;
    return true;
}

void LoafBreakerProcessor::meters(float& l, float& r)
{
    l = peakL.exchange(0.0f);
    r = peakR.exchange(0.0f);
}

void LoafBreakerProcessor::stemMeters(float* kdb) { for (int c = 0; c < 3; ++c) kdb[c] = peakStem[c].exchange(0.0f); }

void LoafBreakerProcessor::mwFeed(float x)   // (a column every mwLen samples: its extremes, its three bands' energy)
{
    mwLp1 += (x - mwLp1) * 0.026f;       // (~200 Hz at 48 kHz)
    mwLp2 += (x - mwLp2) * 0.23f;        // (~2 kHz)
    if (mwN == 0) mwAcc.mn = mwAcc.mx = x;
    mwAcc.mn = juce::jmin(mwAcc.mn, x);
    mwAcc.mx = juce::jmax(mwAcc.mx, x);
    mwAcc.lo += mwLp1 * mwLp1;
    mwAcc.mi += (mwLp2 - mwLp1) * (mwLp2 - mwLp1);
    mwAcc.hi += (x - mwLp2) * (x - mwLp2);
    mwPos += mwStep;
    if (++mwN >= mwLen) {
        for (int64_t q = (int64_t) (juce::jmax(mwFrom, mwPos - 44.0 * 200.0) / 44.0), e = (int64_t) (mwPos / 44.0); q <= e; ++q)   // (what sounded in it: a few milliseconds)
            for (int c = 0; q >= 0 && c < 3; ++c) mwAcc.who[c] = juce::jmax(mwAcc.who[c], mwWho[(size_t) q & 255u][(size_t) c]);
        mwFrom = mwPos;
        const float k = 1.0f / (float) mwN;
        MwCol c = mwAcc;
        c.lo = std::sqrt(c.lo * k), c.mi = std::sqrt(c.mi * k), c.hi = std::sqrt(c.hi * k);
        const int w = mwAt.load();
        mw[(size_t) (w % MW_N)] = c;
        mwAt = w + 1;
        mwAcc = MwCol {};
        mwN = 0;
    }
}

int LoafBreakerProcessor::masterCols(MwCol* out, int n) const
{
    const int at = mwAt.load();
    n = juce::jmin(n, MW_N - 1, at);
    for (int i = 0; i < n; ++i)
        out[i] = mw[(size_t) ((at - n + i) % MW_N)];
    return n;
}

void LoafBreakerProcessor::scope(float* out, int n)
{
    const int sz = (int) scopeRing.size(), at = scopeAt.load();
    for (int i = 0; i < n; ++i)
        out[i] = scopeRing[(size_t) ((at - n + i + sz * 2) % sz)];
}

bool LoafBreakerProcessor::screenIfNew(uint32_t& serial, uint16_t* dst)
{
    screenAsked = juce::Time::getMillisecondCounterHiRes();
    const juce::SpinLock::ScopedLockType sl(screenLock);
    if (serial == screenSerial)
        return false;
    std::memcpy(dst, screenBuf, sizeof screenBuf);
    serial = screenSerial;
    return true;
}

void LoafBreakerProcessor::ledsCopy(uint8_t* dst, size_t n)
{
    const juce::SpinLock::ScopedLockType sl(screenLock);
    std::memcpy(dst, ledBuf, juce::jmin(n, sizeof ledBuf));
}

juce::String LoafBreakerProcessor::status() const
{
    if (error.isNotEmpty())
        return error;
    return juce::String(playingNow.load() ? "PLAYING" : "STOPPED") + " · " + juce::String(nBreaks.load()) + " BREAKS";
}

std::vector<LoafBreakerProcessor::BreakInfo> LoafBreakerProcessor::breaks()
{
    const juce::ScopedLock bl(brkLock);
    return brkList;
}

void LoafBreakerProcessor::readBreaks(Core& c)
{
    std::vector<BreakInfo> v;
    const auto& idx = Core::breakIndex();
    const int n = c.breaks();
    for (int i = 0; i < n; ++i) {
        char t[32] = {};
        c.breakName(i, t, sizeof t);
        BreakInfo b { juce::String(t).trim(), "MY BREAKS", {} };   // (not in the index: the player's own)
        auto it = idx.find(b.name);
        if (it != idx.end()) { b.cat = it->second.first; b.title = it->second.second; }
        ownBreaks->tell(i, b.name, b.cat, b.title);
        v.push_back(b);
    }
    nBreaks = n;
    const juce::ScopedLock bl(brkLock);
    brkList.swap(v);
}

int LoafBreakerProcessor::breakNow() { return ready ? brkNow.load() : -1; }

void LoafBreakerProcessor::breakComes(int i, bool own) { if (i != breakNow()) askedAt.store(juce::Time::getMillisecondCounterHiRes()), askedOwn.store(own), askedBreak.store(i); }
void LoafBreakerProcessor::breakGo(int i) { breakComes(i); send(CmdBreak, 0, i); }

juce::StringArray LoafBreakerProcessor::playlist()
{
    return juce::StringArray::fromTokens(params.state.getProperty("playlist").toString(), "|", "");
}

void LoafBreakerProcessor::setPlaylist(const juce::StringArray& names)
{
    params.state.setProperty("playlist", names.joinIntoString("|"), nullptr);
}

void LoafBreakerProcessor::breakStep(int dir)
{
    const auto all = breaks();
    const int now = breakNow();
    if (all.empty() || now < 0) return;
    const auto pl = playlist();
    std::vector<int> order;                  // the playlist's breaks the bank has, in its order (none: every break)
    for (auto& n : pl)
        for (int i = 0; i < (int) all.size(); ++i)
            if (all[(size_t) i].name == n) { order.push_back(i); break; }
    if (order.empty())
        for (int i = 0; i < (int) all.size(); ++i) if (all[(size_t) i].name.isNotEmpty()) order.push_back(i);
    if (order.empty()) return;
    int at = -1;
    for (int k = 0; k < (int) order.size(); ++k) if (order[(size_t) k] == now) at = k;
    const int m = (int) order.size();
    const int next = at < 0 ? (dir > 0 ? 0 : m - 1) : ((at + dir) % m + m) % m;
    breakGo(order[(size_t) next]);
}

juce::AudioProcessorEditor* LoafBreakerProcessor::createEditor() { return new win::Editor(*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new LoafBreakerProcessor(); }

void LoafBreakerProcessor::setMacro(int i, int fn)   // (message thread) a macro given a function, or none (-1)
{
    if (i < 0 || i >= NMACRO) return;
    macroFn[i] = fn;
    macroSt[i] = fn >= 0 ? 1 : 0;
    juce::StringArray t;
    for (int k = 0; k < NMACRO; ++k) t.add(juce::String(macroFn[k].load()));
    params.state.setProperty("macros", t.joinIntoString(","), nullptr);
}

void LoafBreakerProcessor::macroPoll()   // (message thread) a read value handed to the host, the macro where its function is
{
    juce::String par;                    // (a project's own part, back with it: UNDO of a preset opened)
    {
        const juce::ScopedTryLock hl(histLock);
        if (hl.isLocked()) std::swap(par, parWant);
    }
    if (par.isNotEmpty())
        if (auto x = juce::parseXML(par)) {
            params.replaceState(juce::ValueTree::fromXml(*x));
            parseMacros();
        }
    for (int i = 0; i < NMACRO; ++i)
        if (macroSt[i].load() == 2) {
            if (auto* p = params.getParameter("macro" + juce::String(i + 1)))
                p->setValueNotifyingHost(macroRead[i].load());
            macroSt[i] = 0;
        }
}

// ---- any setting by its address (8 Dec 2026): turned in the core that plays, read in the silent one (serveWindow) ----
static bool sameAd(const lb_xaddr_t& a, const lb_xaddr_t& b) { return std::memcmp(&a, &b, sizeof a) == 0; }

bool LoafBreakerProcessor::XOrders::add(const XOp& x)
{
    for (int i = n; --i >= 0;) {
        XOp& w = o[(size_t) i];
        if (w.knob == x.knob && sameAd(w.a, x.a)) {
            if (! x.abs && ((w.dets < 0 && x.dets > 0) || (w.dets > 0 && x.dets < 0))) break;   // (29 Dec 2026: back again: after it, not their sum: past an end it is another place)
            if (x.abs) {
                const int32_t late = x.abs == 2 ? w.steps : 0;   // (picks in a row: the values between the first and the last)
                w = x;
                w.steps += late;
            }
            else {
                w.steps = juce::jlimit(-2000, 2000, w.steps + x.steps);
                w.dets = juce::jlimit(-2000, 2000, w.dets + x.dets);
                std::memcpy(w.end, x.end, sizeof w.end);   // (where the last one wants to be, or nowhere said)
            }
            return true;
        }
        if (w.knob >= 4 || x.knob >= 4) break;   // (another effect, another memory: what the knobs after it are for isn't what those before it were)
    }
    if (n >= XMAX) return false;
    o[(size_t) n++] = x;
    return true;
}

void LoafBreakerProcessor::XOrders::drop(int k)
{
    n -= k;
    if (k > 0 && n > 0) std::memmove(static_cast<void*>(o.data()), o.data() + k, sizeof(XOp) * (size_t) n);
}

// (28 Dec 2026) the audio thread's: what the window asked, taken in a moment, then done for at most about 0.15 ms a block, the rest at the next ones:
// a knob sent from end to end is a hundred turns of the firmware's own code, 2 us each
void LoafBreakerProcessor::drainX()
{
    {
        const juce::SpinLock::ScopedTryLockType tl(xLock);
        if (tl.isLocked() && xWait.n > 0) {
            int k = 0;
            while (k < xWait.n && k < 64 && xRun.add(xWait.o[(size_t) k])) ++k;
            xWait.drop(k);
        }
    }
    if (xRun.n == 0) return;
    gesture(2);
    static constexpr int MOST = 32;      // (turned at once: 60 us)
    const auto until = juce::Time::getHighResolutionTicks() + juce::Time::secondsToHighResolutionTicks(0.00015);
    int done = 0;
    for (bool first = true; done < xRun.n && (first || juce::Time::getHighResolutionTicks() < until); first = false) {   // (one at the least, whatever the block has cost)
        XOp& o = xRun.o[(size_t) done];
        if (o.abs == 1) {
            lb_xknob_t at {};
            const int r = core.xPut(o.a, o.knob, o.to, MOST, &at);
            // (28 Dec 2026: LEVEL goes by 2 %: from 15 its gauge comes to 65, never to the 66 asked in its list, reached from its other end: looked for then)
            if (r == 1 && o.val[0] != 0 && std::strcmp(at.val, o.val) != 0) o.abs = 2;
            else if (r != 0 || ++o.turns > 60) o.abs = 0;   // (0: not there yet; never there: the others' turn)
        } else if (o.abs == 2) {
            if (core.xPick(o.a, o.knob, o.val, nullptr) == 1) o.steps = 0;
            o.abs = 0;
        } else if (o.steps != 0) {
            const int m = juce::jlimit(-MOST / 2, MOST / 2, o.steps);
            lb_xknob_t at {};
            o.steps = core.xStep(o.a, o.knob, m, &at) == std::abs(m) ? o.steps - m : 0;   // (less: the end of its list)
            // (29 Dec 2026: counted from a value the window had from before, on a slow machine: a kick's END stopped one or two values away from the hand)
            if (o.steps == 0 && o.dets == 0 && o.end[0] != 0 && std::strcmp(at.val, o.end) != 0) { std::memcpy(o.val, o.end, sizeof o.val); o.end[0] = 0; o.abs = 2; }
        } else {
            const int m = juce::jlimit(-MOST, MOST, o.dets);
            if (m != 0) core.xTurn(o.a, o.knob, m, nullptr);
            o.dets -= m;
        }
        if (o.abs == 0 && o.steps == 0 && o.dets == 0) ++done;
    }
    xRun.drop(done);
}

// (28 Dec 2026) LIVE's: what the core has noted of its knobs' turns since the last block, handed over (nothing waited for)
void LoafBreakerProcessor::turnsOut()
{
    const bool w = turnsWanted.load(std::memory_order_relaxed);
    if (! w && ! turnsOn) return;
    lb_xrun_t r[64];
    int lost = 0;
    const int n = core.xRuns(r, 64, &lost);
    if (w && turnsOn) {                  // (those of before it was wanted: not its own)
        const auto s = turnFifo.write(n);
        for (int i = 0; i < s.blockSize1; ++i) turnBuf[(size_t) (s.startIndex1 + i)] = r[i];
        for (int i = 0; i < s.blockSize2; ++i) turnBuf[(size_t) (s.startIndex2 + i)] = r[s.blockSize1 + i];
        if (lost || s.blockSize1 + s.blockSize2 < n) turnsGone = true;
    }
    turnsOn = w;
}
int LoafBreakerProcessor::turnsRead(lb_xrun_t* out, int max, bool& gone)
{
    gone = turnsGone.exchange(false);
    const auto s = turnFifo.read(juce::jmin(max, turnFifo.getNumReady()));
    for (int i = 0; i < s.blockSize1; ++i) out[i] = turnBuf[(size_t) (s.startIndex1 + i)];
    for (int i = 0; i < s.blockSize2; ++i) out[s.blockSize1 + i] = turnBuf[(size_t) (s.startIndex2 + i)];
    return s.blockSize1 + s.blockSize2;
}

void LoafBreakerProcessor::xOrder(const XOp& x)
{
    const juce::SpinLock::ScopedLockType sl(xLock);
    xWait.add(x);
}
void LoafBreakerProcessor::xStep(lb_xaddr_t a, int knob, int steps, const juce::String& val)
{
    if (steps == 0) return;
    XOp o { a, (int8_t) knob, 0, 0.0f, {}, steps, 0 };
    val.copyToUTF8(o.end, sizeof o.end);
    xOrder(o);
}
void LoafBreakerProcessor::xTurn(lb_xaddr_t a, int knob, int detents) { if (detents != 0) xOrder({ a, (int8_t) knob, 0, 0.0f, {}, 0, detents }); }
void LoafBreakerProcessor::xPut(lb_xaddr_t a, int knob, float to, const juce::String& val)
{
    XOp o { a, (int8_t) knob, 1, juce::jlimit(0.0f, 1.0f, to), {}, 0, 0 };
    val.copyToUTF8(o.val, sizeof o.val);
    xOrder(o);
}
void LoafBreakerProcessor::xPick(lb_xaddr_t a, int knob, const juce::String& val, int steps)
{
    XOp o { a, (int8_t) knob, 2, 0.0f, {}, steps, 0 };
    val.copyToUTF8(o.val, sizeof o.val);
    xOrder(o);
}

void LoafBreakerProcessor::xWant(const std::vector<lb_xaddr_t>& ads, bool says)
{
    const juce::SpinLock::ScopedLockType sl(xLock);
    xN = juce::jmin((int) ads.size(), XMAX);
    for (int i = 0; i < xN; ++i) xAds[i] = ads[(size_t) i];
    xSayOn = says;
    xNew = xSayNew = true;
}

bool LoafBreakerProcessor::xIfNew(uint32_t& serial, std::vector<lb_xknob_t>& out)
{
    const juce::SpinLock::ScopedLockType sl(xLock);
    if (serial == xSerial || xNew) return false;
    out.assign(xVals, xVals + xN * 4);
    serial = xSerial;
    return true;
}

bool LoafBreakerProcessor::xSaysIfNew(uint32_t& serial, std::vector<lb_xsay_t>& out)
{
    const juce::SpinLock::ScopedLockType sl(xLock);
    if (serial == xSaySerial || xSayNew) return false;
    out.assign(xSays, xSays + xN);
    serial = xSaySerial;
    return true;
}

int LoafBreakerProcessor::xAsk(lb_xaddr_t a, int knob, uint8_t what)
{
    const juce::SpinLock::ScopedLockType sl(xLock);
    if (xNasks >= XASKS) return -1;
    XAsk& q = xAsks[xNasks++];
    q = { xNextAsk++, a, knob, what };
    xAnswers[q.id % XASKS].id = -1;
    return q.id;
}
int LoafBreakerProcessor::xAskList(lb_xaddr_t a, int knob) { return xAsk(a, knob, AskList); }
int LoafBreakerProcessor::xAskSay(lb_xaddr_t a, int knob) { return xAsk(a, knob, AskSay); }
int LoafBreakerProcessor::xAskEffects(lb_xaddr_t a) { return xAsk(a, 4, AskEffects); }

bool LoafBreakerProcessor::xTakeList(int id, lb_xlist_t& out)
{
    const juce::SpinLock::ScopedLockType sl(xLock);
    auto& r = xAnswers[id % XASKS];
    if (r.id != id) return false;
    r.id = -1;
    if (r.ok) out = r.l; else out.o.n = 0;
    return true;
}

bool LoafBreakerProcessor::xTakeSay(int id, juce::String& out)
{
    char t[sizeof XAnswer::say] {};
    {
        const juce::SpinLock::ScopedLockType sl(xLock);
        auto& r = xAnswers[id % XASKS];
        if (r.id != id) return false;
        r.id = -1;
        if (r.ok) std::memcpy(t, r.say, sizeof t);
    }
    out = juce::String::fromUTF8(t);
    return true;
}

bool LoafBreakerProcessor::xParts(int what, std::vector<lb_xpart_t>& out)
{
    const juce::SpinLock::ScopedLockType sl(xLock);
    what = juce::jlimit(0, 3, what);
    if (xPartN[what] < 0) {
        xPartsAsk.fetch_or(1 << what);
        return false;
    }
    out.assign(xPartBuf[what], xPartBuf[what] + xPartN[what]);
    return true;
}
