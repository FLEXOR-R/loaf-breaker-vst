#include "PluginProcessor.h"
#include "Ui.h"
#include "PluginEditor.h"

static constexpr double CORE_RATE = 44100.0;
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
        l.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { "macro" + juce::String(i + 1), 1 },
                                                          "MACRO " + juce::String(i + 1), juce::NormalisableRange<float>(0.0f, 1.0f), 0.0f));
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
    boot();
    picThread = std::make_unique<PicThread>(*this);
    picThread->startThread(juce::Thread::Priority::low);
    ctl.paused = [this] { return link.busy(); };
    link.beforeOpen = [this] { if (ctl.running()) ctl.stop(); };   // (the controller's ports closed first, here)
    link.afterClose = [this] { if (ctlWant.load()) ctl.start(); };
    if (ui::settings().getUserSettings()->getBoolValue("fm1ctl", false))
        setController(true);
}

LoafBreakerProcessor::~LoafBreakerProcessor()
{
    ctlWant = false;
    ctl.stop();
    if (picThread) picThread->stopThread(2000);
    const juce::ScopedLock pl(picLife);
    const juce::ScopedLock sl(lock);
    core.unload();
}

// the pictures: the sound looked at 25 times a second (its signature), drawn again when it, or what is wanted, changed
void LoafBreakerProcessor::PicThread::run()
{
    uint32_t lastSig = 0;
    int lastWhat = -2, lastMs = 0, lastN = 0;
    std::vector<float> tmp, wy, wya, lastWy, lastWya;
    juce::String lastTb, lastPl;
    bool lastOn = false;
    while (! threadShouldExit()) {
        wait(40);
        const int what = proc.picWhat, ms = proc.picMs, n = juce::jlimit(16, 2048, (int) proc.picN);
        if (what < 0) continue;
        const juce::ScopedTryLock life(proc.picLife);
        if (! life.isLocked() || ! proc.ready || ! proc.core.loaded() || ! proc.core.pic) continue;
        bool wtNew = false;
        if (proc.core.wt) {   // DISTO's wavetable (the kick playing's): 81 points, looked at each time (its place is no part of picSig)
            char tb[32] = {}, pl[32] = {};
            wy.assign(81, 0.0f), wya.assign(81, 0.0f);
            const bool on = proc.core.wt(wy.data(), wya.data(), 81, tb, pl, (int) sizeof tb) != 0;
            const juce::String t(tb), p(pl);
            wtNew = wy != lastWy || wya != lastWya || t != lastTb || p != lastPl || on != lastOn;
            if (wtNew) lastWy = wy, lastWya = wya, lastTb = t, lastPl = p, lastOn = on;
        }
        const uint32_t sig = proc.core.picSig(what);
        const bool picNew = ! (sig == lastSig && what == lastWhat && ms == lastMs && n == lastN);
        if (! picNew && ! wtNew) continue;
        if (picNew) {
            tmp.assign((size_t) n * 5, 0.0f);
            proc.core.pic(what, n, ms, tmp.data());
            lastSig = sig, lastWhat = what, lastMs = ms, lastN = n;
        }
        const juce::SpinLock::ScopedLockType sl(proc.picLock);
        if (picNew) {
            proc.picBuf.cols.swap(tmp);
            proc.picBuf.what = what, proc.picBuf.ms = ms, proc.picBuf.n = n;
        }
        proc.picBuf.wy = lastWy, proc.picBuf.wya = lastWya, proc.picBuf.wtable = lastTb, proc.picBuf.wplace = lastPl;
        proc.picBuf.won = lastOn;
        proc.picBuf.serial++;
    }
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
    const juce::ScopedLock pl(picLife);
    const juce::ScopedLock sl(lock);
    ready = false;
    if (! core.load(error))
        return false;
    if (pendingFlash.getSize() > 0)
        core.flashSet(static_cast<const uint8_t*>(pendingFlash.getData()), (uint32_t) pendingFlash.getSize());
    const auto& bank = Core::bankFile();     // (every break, HD: the FM-1's eight compressed ones without it)
    core.bank(static_cast<const uint8_t*>(bank.getData()), (uint32_t) bank.getSize());
    core.init(5000);                     // the start screen run through silently (5 s of the core's time)
    core.master(1023);
    nBreaks = core.breaks();
    for (int i = 0; i < 16; ++i) whiteKey[i] = core.keyIndex(0, i);
    for (int i = 0; i < 11; ++i) blackKey[i] = core.keyIndex(1, i);
    coreWaveSerial = 0;
    core.sync(1);
    coreFrames = 0;
    coreMsDone = 0;
    fifoN = 0;
    clockRunning = false;
    hostWasPlaying = false;
    coreScreenWrites = 0xFFFFFFFFu;
    if (skNames.isEmpty() && core.skN != nullptr) {   // (the knob functions' names, for the macros' menu)
        char nm[32];
        for (int f = 0; f < core.skN(); ++f)
            skNames.add(core.skName(f, nm, (int) sizeof nm) ? juce::String(nm) : juce::String());
    }
    {                                    // the macros' functions as the project saved them; their values applied anew
        const auto t = juce::StringArray::fromTokens(params.state.getProperty("macros").toString(), ",", "");
        for (int i = 0; i < NMACRO; ++i) {
            macroFn[i] = i < t.size() && t[i].isNotEmpty() ? t[i].getIntValue() : -1;
            macroSt[i] = 0;
            macroApplied[i] = -1.0f;     // (-1: none applied yet: the first block puts the host's value)
        }
    }
    error.clear();
    ready = true;
    return true;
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
    gainRamp.assign((size_t) juce::jmax(samplesPerBlock, 16) + 16, 1.0f);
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

bool LoafBreakerProcessor::viewIfNew(uint32_t& serial, lb_view_t& out)
{
    const juce::SpinLock::ScopedLockType sl(screenLock);
    if (serial == viewSerial)
        return false;
    out = viewBuf;
    serial = viewSerial;
    return true;
}

bool LoafBreakerProcessor::bseqIfNew(uint32_t& serial, lb_bseq_t& out)
{
    const juce::SpinLock::ScopedLockType sl(screenLock);
    if (serial == bseqSerial)
        return false;
    out = bseqBuf;
    serial = bseqSerial;
    return true;
}

void LoafBreakerProcessor::step(int op, int a, int b, int c, int d)
{
    const auto scope = cmdFifo.write(1);
    const CmdItem it { (uint8_t) CmdStep, (int8_t) op, (int16_t) a, (int8_t) b, (int8_t) c, (int8_t) juce::jlimit(-127, 127, d) };
    if (scope.blockSize1 > 0) cmdBuf[scope.startIndex1] = it;
    else if (scope.blockSize2 > 0) cmdBuf[scope.startIndex2] = it;
}

void LoafBreakerProcessor::drainCommands()
{
    {                                    // (a track written whole, from the arranger)
        const juce::SpinLock::ScopedTryLockType tl(trackLock);
        if (tl.isLocked() && trackPending) {
            for (int t = 0; t < 8; ++t)
                if (trackPending >> t & 1) core.trackWrite(&trackOut[t]);
            trackPending = 0;
            tracksAge = 99;
        }
    }
    const auto scope = cmdFifo.read(cmdFifo.getNumReady());
    auto run = [this](const CmdItem& it) {
        if (it.cmd == CmdButton) core.button(it.a, it.b);
        else if (it.cmd == CmdKey && it.a < 0) core.drumHit(-1 - it.a);   // (a sound heard alone: drumHit)
        else if (it.cmd == CmdKey) core.key(it.a, it.b != 0, it.b > 0 ? it.b : 100);
        else if (it.cmd == CmdTurn) core.turn(it.a, it.b);
        else if (it.cmd == CmdTempo) core.tempo(it.b);
        else if (it.cmd == CmdStep) { core.step(it.a, it.b, (uint8_t) it.c, it.d, it.e); patsWanted = true; }
        else if (it.cmd == CmdSet) { core.set(it.a, it.c, it.b); partsWanted = true; }
        else if (it.cmd == CmdBreak) core.breakGo(it.b);
        else if (it.cmd == CmdTrack) { core.trackPlay(it.a, it.b); tracksAge = 99; }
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
    core.ms(frame ? 1 : 0);
    coreMsDone++;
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
        if ((coreMsDone / 15u) % 2u == 0u) {   // the page's model, every other frame (30 a second)
            const juce::SpinLock::ScopedTryLockType tl(screenLock);
            if (tl.isLocked()) {
                core.model(&modelBuf);
                modelSerial++;
                if (const int kw = kkWant.load(); kw >= 0) {   // the key looked at: its settings
                    lb_keyknobs_t k {};
                    if (core.keyKnobs(kw >> 5, kw & 31, &k)) { kkBuf = k; kkSerial++; }
                }
                core.seq(&seqBuf);
                seqSerial++;
                if (bseqWanted.load() && core.bseq != nullptr) {   // (HOME › BRK SEQ shown: its grid)
                    core.bseq(&bseqBuf);
                    bseqSerial++;
                }
                if (const int vk = viewWanted.load(); vk > 0 && core.view != nullptr) {   // (a page's own view shown)
                    core.view(vk, &viewBuf);
                    viewSerial++;
                }
                if (patsWanted || ++patsAge >= 30 || seqBuf.pat != lastPat) {   // (a second, an edit, another pattern)
                    core.patterns(patsBuf);
                    patsSerial++;
                    patsAge = 0;
                    patsWanted = false;
                    lastPat = seqBuf.pat;
                }
                serveMenus();
                if (xOn.load()) serveX();
                if (tracksWanted && ++tracksAge >= 4) {   // (the arranger shown: the tracks 7 times a second)
                    for (int t = 0; t < 8; ++t) core.track(t, &tracksBuf[t]);
                    tracksSerial++;
                    tracksAge = 0;
                }
                const uint32_t ws = core.wave(nullptr, 0, nullptr, nullptr);
                if (ws != coreWaveSerial) {   // another break: its waveform, once
                    float sl[32];
                    int ns = 0;
                    waveBuf.cols.resize(4 * WAVE_COLS);
                    core.wave(waveBuf.cols.data(), WAVE_COLS, sl, &ns);
                    waveBuf.slices.assign(sl, sl + ns);
                    waveBuf.mm.resize(2 * WAVE_COLS);
                    core.waveMM(waveBuf.mm.data(), WAVE_COLS);
                    waveBuf.serial++;     // (the plugin's own count: a fresh core, an FM-1 taken in, counts from the start again: the old waveform stayed)
                    coreWaveSerial = ws;
                }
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
        std::copy(chunk.begin(), chunk.begin() + 2 * m, fifo.begin() + 2 * fifoN);
        std::copy(schunk.begin(), schunk.begin() + 3 * m, sfifo.begin() + 3 * fifoN);
        fifoN += m;
        coreFrames += (uint64_t) m;
        n -= m;
    }
}

void LoafBreakerProcessor::sendMidi(uint32_t pkt) { core.midiIn(pkt); }

// (9 Dec 2026) the host's slice and drum notes going into the core: marked, so the core's own report of them (lb_perf_out)
// is not sent back to the DAW (a clip recorded from the VST's output and played into it would come out twice)
void LoafBreakerProcessor::echoNote(int st, int note, int vel)
{
    const bool on = (st & 0xF0) == 0x90 && vel > 0;
    int n = note == 44 ? 42 : note;      // (44: the core plays the hat, reported as 42)
    if (! ((n >= 48 && n < 64) || n == 36 || n == 38 || n == 39 || n == 42 || n == 46)) return;
    if (! on && n < 48) return;          // (a drum's own off comes with its on)
    echoN[on ? 0 : 1][n]++;
    echoT[on ? 0 : 1][n] = hostSamples;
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
        } else {
            const int w = on ? 0 : 1;
            if (echoN[w][note] > 0 && hostSamples - echoT[w][note] > keep)
                echoN[w][note] = 0;
            if (echoN[w][note] > 0) {    // the host's own note, back from the core: not sent again
                echoN[w][note]--;
                if (on && note < 48) echoDrop[note] = true;
                continue;
            }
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
            core.button(a, down ? 1 : 0);
            if (down) { fm1EvKind = 1; fm1EvIdx = a; fm1EvD = 0; fm1EvN++; }
            ctlBtns = down ? ctlBtns.load() | 1u << a : ctlBtns.load() & ~(1u << a);
        } else if (a >= 16 && a < 43) {  // a key, F3 .. G5
            core.key(a - 16, down, 127);
            if (down) { fm1EvKind = 2; fm1EvIdx = a - 16; fm1EvD = 0; fm1EvN++; }
            ctlKeys = down ? ctlKeys.load() | 1u << (a - 16) : ctlKeys.load() & ~(1u << (a - 16));
        }
    } else if (st == 0xBF) {
        if (a >= 16 && a < 23 && v != 64) {
            const int r = a - 16, d = v - 64;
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
        core.hostTempo((float) bpm);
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

void LoafBreakerProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    buffer.clear();
    const juce::ScopedTryLock sl(lock);
    if (! sl.isLocked() || ! ready || ! core.loaded()) {
        midi.clear();                    // (9 Dec 2026: the VST gives MIDI out now: the host's own never handed back)
        return;
    }
    lastAudioMs = juce::Time::getMillisecondCounterHiRes();
    drainCommands();
    juce::MidiBuffer events;
    if (params.getRawParameterValue("sync")->load() > 0.5f)
        hostClock(n, events);
    else if (core.hostTempo != nullptr)
        core.hostTempo(0.0f);            // (SYNC off: the VST's own tempo)
    core.sync(params.getRawParameterValue("sync")->load() > 0.5f);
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
            }
        }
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
            } else if (dawGate) {
                dawSince += n;
                // off at the bar line once a whole bar has passed without a note (no position: two seconds)
                if (ppq >= 0.0 && dawLastPpq >= 0.0 ? ppq >= (std::floor(dawLastPpq / 4.0) + 2.0) * 4.0 : dawSince > (int64_t) (2.0 * hostRate))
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
        const auto* d = m.getMessage().getRawData();
        if (ctlOn && m.getMessage().getRawDataSize() >= 3 && d[0] >= 0x80 && d[0] < 0xF0 && (d[0] & 0x0F) == 0x0F) {
            if (! ctl.inOpen.load())     // (the FM-1 through the DAW: its port is the DAW's; else its own port has it)
                ctlApply((uint32_t) d[0] | (uint32_t) d[1] << 8 | (uint32_t) d[2] << 16);
            continue;                    // (channel 16 is the FM-1's while it plays the VST: never notes)
        }
        events.addEvent(m.getMessage(), m.samplePosition);
    }
    midi.clear();
    ctlServe();

    const double ratio = CORE_RATE / hostRate;
    float* outL = buffer.getWritePointer(0);
    float* outR = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : nullptr;
    const float gain = params.getRawParameterValue("volume")->load();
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
    while (done < n) {
        // the events due now, to the core; then the samples up to the next one
        int until = n;
        while (it != events.cend() && (*it).samplePosition <= done) {
            const auto msg = (*it).getMessage();
            const auto* d = msg.getRawData();
            const int len = msg.getRawDataSize();
            if (len >= 1 && d[0] >= 0xF8)
                sendMidi(pktRT(d[0]));
            else if (len >= 2 && d[0] >= 0x80 && d[0] < 0xF0) {
                if (len > 2 && (d[0] & 0xE0) == 0x80) echoNote(d[0], d[1], d[2]);
                sendMidi((uint32_t) (d[0] >> 4) | (uint32_t) d[0] << 8 | (uint32_t) d[1] << 16
                         | (uint32_t) (len > 2 ? d[2] : 0) << 24);
            }
            ++it;
        }
        if (it != events.cend())
            until = juce::jmax(done + 1, (*it).samplePosition);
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
    {                                    // a kick heard from the library or a backup, over it
        const juce::SpinLock::ScopedTryLockType pl(previewLock);
        if (pl.isLocked() && ! preview.empty()) {
            const double step = CORE_RATE / hostRate;
            const size_t frames = preview.size() / 2;
            for (int i = 0; i < n && previewAt < (double) frames; ++i, previewAt += step) {
                const size_t k = (size_t) previewAt;
                outL[i] += preview[2 * k] * gain;
                if (outR) outR[i] += preview[2 * k + 1] * gain;
            }
            if (previewAt >= (double) frames) preview.clear();
        }
    }
    {                                    // the meters and the scope
        float pl = 0.0f, pr = 0.0f;
        int at = scopeAt.load();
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
    midi.addEvents(perfMidi, 0, n, 0);
    perfMidi.clear();
    hostSamples += n;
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
    ctlServe();
    const int frames = juce::jlimit(0, 44100 / 4, (int) ((now - idleFrom) * CORE_RATE / 1000.0));
    idleFrom += frames * 1000.0 / CORE_RATE;
    int left = frames;
    while (left > 0) {                   // (the sound drawn and dropped, in pieces the FIFO holds)
        const int m = juce::jmin(left, 256);
        produceCore(m);
        const float g = params.getRawParameterValue("volume")->load();
        for (int i = 0; i < m; ++i)      // (no audio running: the Master's waveform all the same, as the core plays)
            mwFeed(0.5f * (fifo[(size_t) (2 * i)] + fifo[(size_t) (2 * i + 1)]) * g);
        fifoN = 0;
        left -= m;
    }
    uint32_t msg, ago;                   // (no host to hear them: the player's notes dropped)
    if (core.perfOut != nullptr)
        while (core.perfOut(&msg, &ago)) {}
}

bool LoafBreakerProcessor::modelIfNew(uint32_t& serial, lb_model_t& out)
{
    const juce::SpinLock::ScopedLockType sl(screenLock);
    if (serial == modelSerial)
        return false;
    out = modelBuf;
    serial = modelSerial;
    return true;
}

bool LoafBreakerProcessor::keyKnobsIfNew(uint32_t& serial, lb_keyknobs_t& out)
{
    const juce::SpinLock::ScopedLockType sl(screenLock);
    if (serial == kkSerial)
        return false;
    out = kkBuf;
    serial = kkSerial;
    return true;
}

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

// (the audio thread, 30 times a second, the screen lock held): the page scanned again when it may have changed (an
// edit, or every few frames), then one setting's values looked at, if asked
void LoafBreakerProcessor::serveMenus()
{
    const juce::SpinLock::ScopedTryLockType tl(menuLock);
    if (! tl.isLocked()) return;
    if (partsWanted || ++partsAge >= 4) {
        nParts = core.scan(partsBuf, MAX_PARTS);
        if (++fxAge >= 4 || partsWanted) {   // (an effect's page: the effects PRESETS goes through, twice a second)
            nFx = core.fxList(fxNames, 32, &fxCur);
            fxAge = 0;
        }
        partsSerial++;
        partsAge = 0;
        partsWanted = false;
    }
    if (nAsks > 0) {
        const OptAsk a = asks[0];
        for (int i = 1; i < nAsks; ++i) asks[i - 1] = asks[i];
        nAsks--;
        auto& r = answers[a.id % 16];
        r.id = a.id;
        r.ok = a.part < nParts && std::strcmp(partsBuf[a.part].part, a.pname) == 0
               && std::strcmp(partsBuf[a.part].kname[a.knob & 3], a.kname) == 0
               && core.options(a.part, a.knob, &r.o) > 0;
    }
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
    const juce::SpinLock::ScopedLockType sl(screenLock);
    if (serial == tracksSerial) return false;
    out.assign(tracksBuf, tracksBuf + 8);
    serial = tracksSerial;
    return true;
}

void LoafBreakerProcessor::trackWrite(const lb_track_t& t)
{
    const juce::SpinLock::ScopedLockType sl(trackLock);
    const int i = juce::jlimit(0, 7, t.track);
    trackOut[i] = t;
    trackPending = (uint8_t) (trackPending | 1 << i);
}

bool LoafBreakerProcessor::seqIfNew(uint32_t& serial, lb_seq_t& out)
{
    const juce::SpinLock::ScopedLockType sl(screenLock);
    if (serial == seqSerial)
        return false;
    out = seqBuf;
    serial = seqSerial;
    return true;
}

bool LoafBreakerProcessor::patternsIfNew(uint32_t& serial, uint8_t* out)
{
    const juce::SpinLock::ScopedLockType sl(screenLock);
    if (serial == patsSerial)
        return false;
    std::memcpy(out, patsBuf, sizeof patsBuf);
    serial = patsSerial;
    return true;
}

bool LoafBreakerProcessor::waveIfNew(uint32_t& serial, WaveView& out)
{
    const juce::SpinLock::ScopedLockType sl(screenLock);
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
    if (++mwN >= mwLen) {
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

// the project's state: the firmware's saved objects (SAVE done first), deflated; the plugin's parameters
void LoafBreakerProcessor::getStateInformation(juce::MemoryBlock& dest)
{
    juce::MemoryBlock flash;
    {
        const juce::ScopedLock sl(lock);
        if (ready && core.loaded()) {
            core.save();
            flash.setSize(core.flashSize());
            core.flashGet(static_cast<uint8_t*>(flash.getData()), (uint32_t) flash.getSize());
        } else
            flash = pendingFlash;
    }
    juce::MemoryOutputStream out(dest, false);
    out.writeInt(0x4C42524Bu);           // "LBRK"
    out.writeInt(1);
    auto p = params.copyState().createXml();
    out.writeString(p ? p->toString() : juce::String());
    juce::MemoryBlock z;
    {
        juce::MemoryOutputStream zs(z, false);
        juce::GZIPCompressorOutputStream gz(zs, 6);
        gz.write(flash.getData(), flash.getSize());
    }
    out.writeInt64((int64_t) z.getSize());
    out.write(z.getData(), z.getSize());
}

void LoafBreakerProcessor::setStateInformation(const void* data, int size)
{
    juce::MemoryInputStream in(data, (size_t) size, false);
    if (in.readInt() != 0x4C42524B || in.readInt() != 1)
        return;
    if (auto x = juce::parseXML(in.readString()))
        params.replaceState(juce::ValueTree::fromXml(*x));
    const auto zn = in.readInt64();
    juce::MemoryBlock z;
    in.readIntoMemoryBlock(z, (int) zn);   // (the image deflated: well under 2 GB)
    juce::MemoryInputStream zi(z, false);
    juce::GZIPDecompressorInputStream gz(zi);
    juce::MemoryBlock flash;
    gz.readIntoMemoryBlock(flash);
    pendingFlash = flash;
    boot();                              // a fresh core with this project's image
}

bool LoafBreakerProcessor::exportFm1(juce::MemoryBlock& image, juce::String& report, const juce::MemoryBlock* fm1)
{
    const juce::ScopedLock sl(lock);
    if (! ready || ! core.loaded())
        return false;
    image.setSize(100000);
    char rep[1024] = {};
    const uint32_t n = core.fm1ExportFor(fm1 ? static_cast<const uint8_t*>(fm1->getData()) : nullptr, fm1 ? (uint32_t) fm1->getSize() : 0u,
                                         static_cast<uint8_t*>(image.getData()), (uint32_t) image.getSize(), rep, sizeof rep);
    image.setSize(n);
    report = juce::String(rep);
    return n > 0;
}

bool LoafBreakerProcessor::importFm1(const juce::MemoryBlock& image, juce::String& report)
{
    {
        const juce::ScopedLock pl(picLife);  // (26 Nov 2026: the pictures' thread held off while the core is rewritten)
        const juce::ScopedLock sl(lock);
        if (! ready || ! core.loaded())
            return false;
        char rep[1024] = {};
        const int r = core.fm1Import(static_cast<const uint8_t*>(image.getData()), (uint32_t) image.getSize(), rep, sizeof rep);
        report = r == 0 ? juce::String(rep) : r == 1 ? juce::String("This is not a LOAF BREAKER backup.")
                                                     : juce::String("Damaged backup.");
        if (r != 0)
            return false;
        juce::MemoryBlock flash(core.flashSize());
        core.flashGet(static_cast<uint8_t*>(flash.getData()), (uint32_t) flash.getSize());
        pendingFlash = flash;
    }
    boot();                              // a fresh core with it
    return true;
}

bool LoafBreakerProcessor::listFm1(const juce::MemoryBlock* image, lb_list_t& out)
{
    const juce::ScopedLock sl(lock);
    if (! ready || ! core.loaded())
        return false;
    return core.fm1List(image ? static_cast<const uint8_t*>(image->getData()) : nullptr, image ? (uint32_t) image->getSize() : 0u, &out) == 0;
}

bool LoafBreakerProcessor::putFm1(const juce::MemoryBlock& fm1, const std::vector<lb_pick_t>& picks, juce::MemoryBlock& out, juce::String& report)
{
    const juce::ScopedLock sl(lock);
    if (! ready || ! core.loaded())
        return false;
    out.setSize(200000);
    char rep[512] = {};
    const uint32_t n = core.fm1Put(static_cast<const uint8_t*>(fm1.getData()), (uint32_t) fm1.getSize(), picks.data(), (int) picks.size(),
                                   static_cast<uint8_t*>(out.getData()), (uint32_t) out.getSize(), rep, sizeof rep);
    out.setSize(n);
    report = rep;
    return n > 0;
}

bool LoafBreakerProcessor::takeFm1(const juce::MemoryBlock& fm1, const std::vector<lb_pick_t>& picks, juce::String& report)
{
    {
        const juce::ScopedLock pl(picLife);
        const juce::ScopedLock sl(lock);
        if (! ready || ! core.loaded())
            return false;
        char rep[512] = {};
        const int r = core.fm1Take(static_cast<const uint8_t*>(fm1.getData()), (uint32_t) fm1.getSize(), picks.data(), (int) picks.size(), rep, sizeof rep);
        report = r < 0 ? juce::String("This is not a LOAF BREAKER backup.") : juce::String(rep);
        if (r < 0)
            return false;
        juce::MemoryBlock flash(core.flashSize());
        core.flashGet(static_cast<uint8_t*>(flash.getData()), (uint32_t) flash.getSize());
        pendingFlash = flash;
    }
    boot();                              // a fresh core with them
    return true;
}

std::vector<LoafBreakerProcessor::BreakInfo> LoafBreakerProcessor::breaks()
{
    std::vector<BreakInfo> v;
    const juce::ScopedLock sl(lock);
    if (! ready || ! core.loaded())
        return v;
    const auto& idx = Core::breakIndex();
    const int n = core.breaks();
    for (int i = 0; i < n; ++i) {
        char t[32] = {};
        core.breakName(i, t, sizeof t);
        BreakInfo b { juce::String(t).trim(), "MY BREAKS", {} };   // (not in the index: the player's own)
        auto it = idx.find(b.name);
        if (it != idx.end()) { b.cat = it->second.first; b.title = it->second.second; }
        v.push_back(b);
    }
    return v;
}

int LoafBreakerProcessor::breakNow()
{
    const juce::ScopedLock sl(lock);
    return ready && core.loaded() ? core.get(0) : -1;
}

void LoafBreakerProcessor::breakGo(int i) { send(CmdBreak, 0, i); }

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
        for (int i = 0; i < (int) all.size(); ++i) order.push_back(i);
    int at = -1;
    for (int k = 0; k < (int) order.size(); ++k) if (order[(size_t) k] == now) at = k;
    const int m = (int) order.size();
    const int next = at < 0 ? (dir > 0 ? 0 : m - 1) : ((at + dir) % m + m) % m;
    breakGo(order[(size_t) next]);
}

juce::MemoryBlock LoafBreakerProcessor::kickRead(const juce::MemoryBlock* fm1, int k)
{
    const juce::ScopedLock sl(lock);
    if (! ready || ! core.loaded())
        return {};
    juce::MemoryBlock b(core.kickSize());
    if (! core.kickRead(fm1 ? static_cast<const uint8_t*>(fm1->getData()) : nullptr, fm1 ? (uint32_t) fm1->getSize() : 0u, k,
                        static_cast<uint8_t*>(b.getData())))
        return {};
    return b;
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
    {
        const juce::ScopedLock sl(lock);
        if (! ready || ! core.loaded() || blob0.getSize() < 8 || blob0.getSize() > core.kickSize())
            return;
        const juce::MemoryBlock blob = kickPadded(blob0, core.kickSize());
        if (! core.kickRender(static_cast<const uint8_t*>(blob.getData()), lr.data(), 66150))
            return;
    }
    const juce::SpinLock::ScopedLockType pl(previewLock);
    preview = std::move(lr);
    previewAt = 0.0;
}

bool LoafBreakerProcessor::putKicksFm1(juce::MemoryBlock& fm1, const std::vector<juce::MemoryBlock>& blobs, const std::vector<uint8_t>& to)
{
    const juce::ScopedLock sl(lock);
    if (! ready || ! core.loaded() || blobs.empty())
        return false;
    juce::MemoryBlock all;
    for (auto& b0 : blobs) { const auto b = kickPadded(b0, core.kickSize()); all.append(b.getData(), core.kickSize()); }
    juce::MemoryBlock out(200000);
    const uint32_t n = core.fm1PutKicks(static_cast<const uint8_t*>(fm1.getData()), (uint32_t) fm1.getSize(), static_cast<const uint8_t*>(all.getData()),
                                        to.data(), (int) blobs.size(), static_cast<uint8_t*>(out.getData()), (uint32_t) out.getSize());
    if (! n) return false;
    out.setSize(n);
    fm1 = out;
    return true;
}

bool LoafBreakerProcessor::putKicksVst(const std::vector<juce::MemoryBlock>& blobs, const std::vector<uint8_t>& to)
{
    {
        const juce::ScopedLock sl(lock);
        if (! ready || ! core.loaded() || blobs.empty())
            return false;
        juce::MemoryBlock all;
        for (auto& b0 : blobs) { const auto b = kickPadded(b0, core.kickSize()); all.append(b.getData(), core.kickSize()); }
        if (core.vstPutKicks(static_cast<const uint8_t*>(all.getData()), to.data(), (int) blobs.size()) <= 0)
            return false;
        juce::MemoryBlock flash(core.flashSize());
        core.flashGet(static_cast<uint8_t*>(flash.getData()), (uint32_t) flash.getSize());
        pendingFlash = flash;
    }
    boot();
    return true;
}

juce::AudioProcessorEditor* LoafBreakerProcessor::createEditor() { return new LoafBreakerEditor(*this); }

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
    for (int i = 0; i < NMACRO; ++i)
        if (macroSt[i].load() == 2) {
            if (auto* p = params.getParameter("macro" + juce::String(i + 1)))
                p->setValueNotifyingHost(macroRead[i].load());
            macroSt[i] = 0;
        }
}

// ---- mode X (8 Dec 2026): any setting by its address, served on the audio thread ----
void LoafBreakerProcessor::serveX()
{
    const juce::SpinLock::ScopedTryLockType tl(xLock);
    if (! tl.isLocked() || core.xRead == nullptr) return;
    for (int i = 0; i < xNops; ++i) {
        const XOp& o = xOps[i];
        if (o.detents) core.xTurn(o.a, o.knob, o.n, nullptr);
        else core.xStep(o.a, o.knob, o.n, nullptr);
    }
    const bool edited = xNops > 0;
    xNops = 0;
    if (xNasks > 0) {                    // (one list a frame: the look-ahead takes a few ms)
        const XAsk a = xAsks[0];
        for (int i = 1; i < xNasks; ++i) xAsks[i - 1] = xAsks[i];
        xNasks--;
        auto& r = xAnswers[a.id % 8];
        r.id = a.id;
        r.ok = core.xOptions(a.a, a.knob, &r.o) > 0;
    }
    if (const int pa = xPartsAsk.exchange(0)) {
        for (int w = 0; w < 4; ++w)
            if (pa >> w & 1) xPartN[w] = core.xParts(w, xPartBuf[w], 64);
    }
    if (xN > 0) core.xRead(xAds, xN, xVals);
    core.view(4, &xRoleBuf);
    xRoleSerial++;
    xSerial++;
    juce::ignoreUnused(edited);
}

void LoafBreakerProcessor::xWant(const std::vector<lb_xaddr_t>& ads)
{
    const juce::SpinLock::ScopedLockType sl(xLock);
    xN = juce::jmin((int) ads.size(), XMAX);
    for (int i = 0; i < xN; ++i) xAds[i] = ads[(size_t) i];
}

bool LoafBreakerProcessor::xIfNew(uint32_t& serial, std::vector<lb_xknob_t>& out)
{
    const juce::SpinLock::ScopedLockType sl(xLock);
    if (serial == xSerial) return false;
    out.assign(xVals, xVals + xN * 4);
    serial = xSerial;
    return true;
}

void LoafBreakerProcessor::xStep(lb_xaddr_t a, int knob, int steps)
{
    const juce::SpinLock::ScopedLockType sl(xLock);
    if (steps == 0) return;
    if (xNops > 0 && ! xOps[xNops - 1].detents && std::memcmp(&xOps[xNops - 1].a, &a, sizeof a) == 0
        && xOps[xNops - 1].knob == knob) {   // (a drag's steps merged)
        xOps[xNops - 1].n = (int16_t) juce::jlimit(-400, 400, xOps[xNops - 1].n + steps);
        return;
    }
    if (xNops >= 64) return;
    xOps[xNops++] = { a, (int8_t) knob, (int16_t) juce::jlimit(-400, 400, steps), 0 };
}

void LoafBreakerProcessor::xTurn(lb_xaddr_t a, int knob, int detents)
{
    const juce::SpinLock::ScopedLockType sl(xLock);
    if (detents == 0 || xNops >= 64) return;
    xOps[xNops++] = { a, (int8_t) knob, (int16_t) juce::jlimit(-400, 400, detents), 1 };
}

int LoafBreakerProcessor::xAskOptions(lb_xaddr_t a, int knob)
{
    const juce::SpinLock::ScopedLockType sl(xLock);
    if (xNasks >= 8) return -1;
    XAsk& q = xAsks[xNasks++];
    q.id = xNextAsk++;
    q.a = a;
    q.knob = knob;
    xAnswers[q.id % 8].id = -1;
    return q.id;
}

bool LoafBreakerProcessor::xTakeOptions(int id, lb_opts_t& out)
{
    const juce::SpinLock::ScopedLockType sl(xLock);
    auto& r = xAnswers[id % 8];
    if (r.id != id) return false;
    r.id = -1;
    if (! r.ok) { out.n = 0; return true; }
    out = r.o;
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

bool LoafBreakerProcessor::xRolesIfNew(uint32_t& serial, lb_view_t& out)
{
    const juce::SpinLock::ScopedLockType sl(xLock);
    if (serial == xRoleSerial) return false;
    out = xRoleBuf;
    serial = xRoleSerial;
    return true;
}
