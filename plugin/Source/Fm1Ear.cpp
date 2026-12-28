#include "Fm1Ear.h"
#include "PluginProcessor.h"
#include "Fm1State.h"

double Fm1Ear::keepMs = 60000.0;
static double nowMs() { return juce::Time::getMillisecondCounterHiRes(); }

void Fm1Ear::stop()
{
    stopTimer();
    want = false;
    signalThreadShouldExit();
    more.signal();
    stopThread(4000);
    for (auto* a : { &next, &gone, &live }) delete a->exchange(nullptr);   // (no audio any more)
    delete waiting;
    waiting = nullptr;
}

// ---------------------------------------------------------------------------------------------- the message thread ---
void Fm1Ear::on()
{
    { const juce::ScopedLock sl(c); image = nullptr; }
    whole = true;
    ask(false);
}

void Fm1Ear::on(std::shared_ptr<const juce::MemoryBlock> i, const juce::StringArray& replaced)
{
    if (i == nullptr || i->isEmpty()) return;
    { const juce::ScopedLock sl(c); image = std::move(i); notes = replaced; }
    whole = false;
    ask(false);
}

void Fm1Ear::ask(bool again)
{
    LoafBreakerProcessor::HistView h;
    if (! again) proc.histIfNew(histSeen, h);
    stale = false;
    changedAt = 0.0;
    { const juce::ScopedLock sl(c); ++asked; }
    want = true;
    state = 1;
    if (! isThreadRunning()) startThread();
    more.signal();
    startTimer(50);
    timerCallback();
}

void Fm1Ear::off()
{
    if (! want.exchange(false)) return;
    offAt = nowMs();
    timerCallback();
}

void Fm1Ear::timerCallback()
{
    const double t = nowMs();
    LoafBreakerProcessor::HistView h;
    if (want && proc.histIfNew(histSeen, h)) { stale = true; changedAt = t; }
    if (want && lost.exchange(false)) { state = 1; { const juce::ScopedLock sl(c); ++asked; } more.signal(); }   // (as it is now: another tempo, another start)
    if (want && stale && whole && t - changedAt > 500.0) ask(true);
    if (! want && heard <= 0.0f && t - offAt > keepMs && has) { drop = true; more.signal(); }
    Now n;
    n.stale = stale && ! whole;
    const int st = state;
    const bool plays = mainStep.load() >= 0;
    { const juce::ScopedLock sl(c); n.replaced = notes; }
    if (! want) {
        n.at = heard > 0.0f ? At::Leaving : At::Off;
        n.replaced.clear();
        if (n.at == At::Leaving) n.text = "Back to the plugin's own sound at the end of the loop.";
        else if (! has) stopTimer();
    } else if (st == 3) { n.at = At::Failed; const juce::ScopedLock sl(c); n.text = why; }
    else if (heard > 0.0f) { n.at = At::Heard; n.text = "As on the FM-1: very close, not the same (its longest echoes and its output aren't in it)."; }
    else if (st == 1) { n.at = At::Making; n.text = "Making what the FM-1 would play..."; }
    else if (plays) { n.at = At::Next; n.text = "As on the FM-1 from the end of the loop."; }
    else { n.at = At::Ready; n.text = "Press PLAY: heard as on the FM-1."; }
    if (n.stale) n.text << " Something has changed here since: ask again to hear it.";
    if (n.at == shown.at && n.text == shown.text && n.replaced == shown.replaced && n.stale == shown.stale) return;
    shown = n;
    sendChangeMessage();
}

// -------------------------------------------------------------------------------------------------- its own thread ---
void Fm1Ear::give(Stream& s, int m, float* lr, float* st)    // m frames of it, its milliseconds in their places
{
    while (m > 0) {
        const uint64_t due = (s.msDone + 1) * 441u / 10u;
        if (s.frames >= due) { s.core.ms(0); ++s.msDone; continue; }
        const int k = (int) std::min<uint64_t>((uint64_t) m, due - s.frames);
        s.core.audioEx(lr, st, (uint32_t) k);
        s.frames += (uint64_t) k;
        m -= k, lr += 2 * k, st += 3 * k;
    }
}

std::unique_ptr<Fm1Ear::Stream> Fm1Ear::make(const juce::MemoryBlock& img, float bpm, uint32_t from, juce::String& no)
{
    auto s = std::make_unique<Stream>();
    Core& k = s->core;
    char rep[1024] = {};
    no = "This can't be played as on the FM-1 on this computer.";
    if (! k.load(no)) return {};
    k.roles(1);                                              // (never a bank given: the breaks it has are the FM-1's)
    k.init(100);
    if (k.fm1Import(static_cast<const uint8_t*>(img.getData()), (uint32_t) img.getSize(), rep, sizeof rep) != 0) return {};
    std::vector<uint8_t> f(k.flashSize());
    k.flashGet(f.data(), (uint32_t) f.size());
    if (! k.load(no)) return {};
    k.flashSet(f.data(), (uint32_t) f.size());
    k.roles(1);
    k.init(2500);
    k.master(1023);
    k.sync(1);
    k.hostTempo(bpm);
    float lr[2 * 64], st[3 * 64];
    give(*s, 64, lr, st);
    k.button(LB_PLAY, 1);
    s->core.ms(0);
    k.button(LB_PLAY, 0);
    uint32_t n = 0;
    int ago = 0;
    for (long done = 0; ! threadShouldExit(); done += 64) {  // played up to its 16th `from`: with the echoes of a loop before it, as the one playing has
        give(*s, 64, lr, st);
        if (k.stepAt(&n, &ago) && n == from) break;
        if (done > 44100L * 40) { no = "What would be sent doesn't start to play."; return {}; }
    }
    // (that 16th is `ago` frames behind what has been given, or ahead of it: the first frame kept is its own)
    float a[2], b[3];
    for (; ago < 0; ++ago) give(*s, 1, a, b);
    uint32_t w = 0;
    for (int i = 64 - juce::jmin(64, ago); i < 64; ++i, ++w)
        for (int j = 0; j < 5; ++j) s->ring[(size_t) w * 5 + (size_t) j] = j < 2 ? lr[2 * i + j] : st[3 * i + j - 2];
    s->from = s->stepN = from;
    s->stepAt[from & 255] = 0;
    s->w = w;
    no.clear();
    return s;
}

void Fm1Ear::fill(Stream& s)
{
    float lr[2 * 64], st[3 * 64];
    while ((uint32_t) (s.w.load() - s.r.load()) <= (uint32_t) ROOM - 64u && ! threadShouldExit()) {
        const uint32_t w = s.w.load();
        give(s, 64, lr, st);
        for (uint32_t i = 0; i < 64; ++i) {
            float* o = s.ring.data() + ((w + i) & (uint32_t) (ROOM - 1)) * 5;
            o[0] = lr[2 * i], o[1] = lr[2 * i + 1], o[2] = st[3 * i], o[3] = st[3 * i + 1], o[4] = st[3 * i + 2];
        }
        uint32_t n = 0;
        int ago = 0;
        if (s.core.stepAt(&n, &ago) && n != s.stepN) { s.stepAt[n & 255] = w + 64u - (uint32_t) ago; s.stepN = n; }   // (written before the frames it is of)
        s.w = w + 64u;
    }
}

void Fm1Ear::run()
{
    uint32_t did = 0;
    while (! threadShouldExit()) {
        delete gone.exchange(nullptr);
        uint32_t a;
        std::shared_ptr<const juce::MemoryBlock> img;
        { const juce::ScopedLock sl(c); a = asked; img = image; }
        if (a != did && want) {
            did = a;
            juce::String no;
            juce::MemoryBlock b;
            if (img == nullptr) {                            // all of this project, as SEND ALL makes it: for the FM-1 that is known, else for any
                juce::String asOf, rep;
                const auto on = proc.fm1State->known(asOf);
                if (! proc.exportFm1(b, rep, on.get())) no = "This project could not be made into an FM-1's save.";
                const juce::ScopedLock sl(c);
                notes = Fm1Desk::notThere(rep);
            } else b = *img;
            const float bpm = proc.tempoNow();
            const int st = mainStep.load();
            // where the one playing begins the half of its loop that comes in half a second or more: there too, and a half or a whole loop played before it
            const uint32_t from = st < 0 ? 0u : ((st + 8) / HALF + 1) % 2 ? (uint32_t) HALF : (uint32_t) LOOP;
            std::unique_ptr<Stream> s;
            if (no.isEmpty()) s = make(b, bpm, from, no);
            if (s == nullptr) {
                { const juce::ScopedLock sl(c); why = no; }
                state = 3;
            } else {
                fill(*s);
                delete next.exchange(s.release());
                { const juce::ScopedLock sl(c); if (asked == did) state = 2; }
            }
        }
        if (auto* s = live.load()) fill(*s);                 // (deleted by this thread alone, once in `gone`)
        has = live.load() != nullptr || next.load() != nullptr || held.load();
        if (! has) { drop = false; if (! want) state = 0; }
        more.wait(has || want ? 20.0 : -1.0);
    }
}

// ------------------------------------------------------------------------------------------------ the audio thread ---
void Fm1Ear::mix(Core& k, float* lr, float* st, int m, uint64_t at, bool bounce)
{
    const bool plays = k.playing() != 0;
    uint32_t n = 0;
    int ago = 0;
    if (! plays) mainStep = -1, stepDue = false;
    else if (k.stepAt(&n, &ago)) {
        const uint64_t f = at + (uint64_t) ((int64_t) m - ago);
        if (n != stepNo || f != stepFrame) stepNo = n, stepFrame = f, stepDue = true;
    }
    if (gone.load() == nullptr)
        if (auto* w = next.load() != nullptr ? next.exchange(nullptr) : nullptr) gone = waiting, waiting = w, held = true;
    if (drop && waiting != nullptr && gone.load() == nullptr) gone = waiting, waiting = nullptr, held = false;
    Stream* s = live.load();
    if (s != nullptr && (bounce || ! plays)) out = true;     // (heard live only; stopped, it starts again with the next PLAY)
    if (s == nullptr && waiting == nullptr) {
        if (plays && stepDue) mainStep = (int) stepNo, stepDue = false;
        return;
    }
    static constexpr float RAMP = 1.0f / 88.0f;              // (2 ms)
    for (int i = 0; i < m; ++i) {
        if (stepDue && at + (uint64_t) i >= stepFrame) {     // a 16th begins at this very frame
            stepDue = false;
            mainStep = (int) stepNo;
            if (s != nullptr) {
                const uint32_t here = s->from + (stepNo - began);
                if ((uint32_t) std::abs((int32_t) (s->r.load(std::memory_order_relaxed) - s->stepAt[here & 255].load(std::memory_order_relaxed))) > (uint32_t) LATE) out = true;
            }
            if (waiting != nullptr && ! bounce && stepNo % LOOP == waiting->from % LOOP && gone.load() == nullptr) {
                gone = s;
                s = waiting, waiting = nullptr, held = false;
                live = s;
                began = stepNo;
                out = false;
            }
            if (stepNo % HALF == 0) to = want;
        }
        if (s == nullptr) continue;
        const uint32_t r = s->r.load(std::memory_order_relaxed);
        if (r == s->w.load(std::memory_order_acquire)) { out = true; x = 0.0f; break; }   // (its thread is late)
        x = to && ! out ? juce::jmin(1.0f, x + RAMP) : juce::jmax(0.0f, x - RAMP);
        if (x > 0.0f) {
            const float* e = s->ring.data() + (size_t) (r & (uint32_t) (ROOM - 1)) * 5;
            for (int j = 0; j < 2; ++j) lr[2 * i + j] += x * (e[j] - lr[2 * i + j]);
            for (int j = 0; j < 3; ++j) st[3 * i + j] += x * (e[2 + j] - st[3 * i + j]);
        }
        s->r.store(r + 1, std::memory_order_release);
    }
    if (s != nullptr && x <= 0.0f && (out || drop) && gone.load() == nullptr) {
        live = nullptr;
        gone = s;
        if (out) lost = true;
        out = to = false;
    }
    heard = x;
}
