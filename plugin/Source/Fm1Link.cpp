#include "Fm1Link.h"

namespace {
const uint8_t RS_REQ = 0x41, BU_REQ = 0x42, BU_END = 0x43;
const uint32_t OK_ADDR = 0xC0000000u, ASK_ADDR = 0xC1000000u, FAIL_ADDR = 0xCF000000u;
const uint8_t MAGIC[4] = { 'L', 'B', 'R', 'K' };   // app.h APP_BACKUP_MAGIC

std::vector<uint8_t> pack7(const std::vector<uint8_t>& d)
{
    std::vector<uint8_t> o;
    uint32_t acc = 0, nb = 0;
    for (auto b : d) {
        acc |= (uint32_t) b << nb;
        nb += 8;
        while (nb >= 7) { o.push_back((uint8_t) (acc & 0x7F)); acc >>= 7; nb -= 7; }
    }
    if (nb) o.push_back((uint8_t) (acc & 0x7F));
    return o;
}
std::vector<uint8_t> unpack7(const uint8_t* s, size_t n)
{
    std::vector<uint8_t> o;
    uint32_t acc = 0, nb = 0;
    for (size_t i = 0; i < n; ++i) {
        acc |= (uint32_t) (s[i] & 0x7F) << nb;
        nb += 7;
        while (nb >= 8) { o.push_back((uint8_t) (acc & 0xFF)); acc >>= 8; nb -= 8; }
    }
    return o;
}
// the Studio's own packing (app/ui/studio.c pack7): the high bits of seven bytes first
std::vector<uint8_t> studio7(const std::vector<uint8_t>& d)
{
    std::vector<uint8_t> o;
    for (size_t i = 0; i < d.size(); i += 7) {
        const size_t hi = o.size();
        o.push_back(0);
        for (size_t j = 0; j < 7 && i + j < d.size(); ++j) {
            o[hi] = (uint8_t) (o[hi] | (d[i + j] >> 7) << j);
            o.push_back((uint8_t) (d[i + j] & 0x7F));
        }
    }
    return o;
}
std::vector<uint8_t> unstudio7(const uint8_t* s, size_t n)
{
    std::vector<uint8_t> o;
    for (size_t i = 0; i < n; i += 8)
        for (size_t j = 1; j < 8 && i + j < n; ++j) o.push_back((uint8_t) (s[i + j] | (s[i] >> (j - 1) & 1) << 7));
    return o;
}
uint32_t crc32(const uint8_t* p, size_t n)
{
    uint32_t c = 0xFFFFFFFFu;
    while (n--) {
        c ^= *p++;
        for (int k = 0; k < 8; ++k) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
    }
    return ~c;
}
uint32_t rd32(const uint8_t* p) { return (uint32_t) p[0] | (uint32_t) p[1] << 8 | (uint32_t) p[2] << 16 | (uint32_t) p[3] << 24; }
bool isFm1(const juce::String& n) { return n.containsIgnoreCase("FM-1") || n.containsIgnoreCase("LOAF BREAKER"); }
// what the FM-1 says when it does not take it (backup.c RS_E_*): up to the question it writes beside what it has, so nothing has changed
Fm1Link::Why restoreWhy(uint32_t code)
{
    using W = Fm1Link::Why;
    switch (code) {
        case 2: return W::Lost;
        case 4: case 5: case 6: return W::Damaged;
        case 10: return W::Playing;
        case 11: return W::SaidNo;
        case 13: return W::Nobody;
        default: return W::Refused;
    }
}
juce::String restoreError(uint32_t code)
{
    switch (code) {
        case 1:  return "The FM-1 refuses this file's size: nothing changed.";
        case 2:  return "The FM-1 did not get all of it: nothing changed, send it again.";
        case 3:  return "The FM-1 has another version of LOAF BREAKER (update it): nothing changed.";
        case 4: case 5: case 6: return "It arrived damaged: nothing changed, send it again.";
        case 7: case 8: case 9: return "The FM-1 could not write its memory: nothing changed.";
        case 10: return "The FM-1 is playing: stop it (PLAY), then send it again.";
        case 11: return "HOME was pressed on the FM-1: nothing changed.";
        case 13: return "Nobody pressed SEL on the FM-1 (60 seconds): nothing changed.";
        case 14: return "The FM-1 has no room for it: nothing changed.";
        default: return "The FM-1 refused it (code " + juce::String((int) code) + ").";
    }
}

// the FM-1's own USB-MIDI ports
struct UsbCable : Fm1Cable, private juce::MidiInputCallback
{
    std::unique_ptr<juce::MidiOutput> out;
    std::unique_ptr<juce::MidiInput> in;
    Heard heard;
    template <typename L> static juce::MidiDeviceInfo find(const L& list)
    {
        for (auto& d : list)
            if (isFm1(d.name)) return d;
        return {};
    }
    bool there() override
    {
        return find(juce::MidiOutput::getAvailableDevices()).identifier.isNotEmpty() && find(juce::MidiInput::getAvailableDevices()).identifier.isNotEmpty();
    }
    Opened open(Heard h) override
    {
        close();
        const auto oi = find(juce::MidiOutput::getAvailableDevices()), ii = find(juce::MidiInput::getAvailableDevices());
        if (oi.identifier.isEmpty() || ii.identifier.isEmpty()) return Absent;
        heard = std::move(h);
        out = juce::MidiOutput::openDevice(oi.identifier);
        in = juce::MidiInput::openDevice(ii.identifier, this);
        if (! out || ! in) { close(); return Taken; }
        in->start();
        return Open;
    }
    void close() override
    {
        if (in) in->stop();
        in.reset();
        out.reset();
    }
    void send(const std::vector<uint8_t>& d) override { if (out) out->sendMessageNow(juce::MidiMessage::createSysExMessage(d.data(), (int) d.size())); }
    void handleIncomingMidiMessage(juce::MidiInput*, const juce::MidiMessage& m) override
    {
        if (m.isSysEx() && heard) heard(m.getSysExData(), (size_t) m.getSysExDataSize());
    }
};
const char* const ABSENT = "FM-1 not found: plug it in over USB, with LOAF BREAKER on it.";
const char* const TAKEN = "The FM-1's port is taken by another program (your DAW?): switch the FM-1 off in its MIDI preferences for the transfer, "
                          "or use the standalone version.";
const char* const OTHERS = "Another LOAF BREAKER of this program is using the FM-1 (an exchange, or CONTROLLER): stop it there first.";
const char* const PLAYS = "The FM-1 is playing: stop it (PLAY), then send it again.";
const char* const NOT_OURS = "This FM-1 doesn't run LOAF BREAKER: install it from the site first.";
const char* const TOO_OLD = "This FM-1's LOAF BREAKER is too old to be read (before 0.9.76): update it from the site.";

// its version from its package's number (firmware/scripts/loaf_version.sh): FM-1_2623XXYYZZ, X.Y.Z
void version(Fm1Link::Who& w)
{
    if (! w.id.startsWith("FM-1_2623") || w.id.length() < 15) return;
    const int x = w.id.substring(9, 11).getIntValue(), y = w.id.substring(11, 13).getIntValue(), z = w.id.substring(13, 15).getIntValue();
    int a = 0, b = 0, c = 0;
    if (x == 2 && y >= 9 && y < 20) b = 9, c = (y - 9) * 100 + z;
    else if ((x == 2 && y >= 20) || (x == 3 && y < 20)) { const int m = x == 2 ? y - 20 : y + 80; a = 1, b = m / 10, c = m % 10 * 100 + z; }
    else if (x >= 3) a = x - 2, b = y / 10, c = y % 10 * 100 + z;
    else c = 0;                          // (0.02 to 0.267, November 2026's first)
    w.number = a * 1000000 + b * 1000 + c;
    w.version = w.number ? juce::String(a) + "." + juce::String(b) + "." + juce::String(c) : juce::String("0.2");
    w.ours = true;
    w.old = w.number < 9076;
}
} // namespace

std::unique_ptr<Fm1Cable> fm1UsbCable() { return std::make_unique<UsbCable>(); }
double Fm1Link::patience = 1.0;

// ---------------------------------------------------------------------------- the message thread: ports, phases ---
void Fm1Link::begin(Phase ph, Progress p, Done d)
{
    auto a = alive;
    if (busy()) {                        // (28 Dec 2026: a second one was dropped without a word)
        juce::MessageManager::callAsync([a, d] { if (*a && d) d(false, "One transfer at a time: the last one is not over.", {}); });   // (why: the other's)
        return;
    }
    onProgress = std::move(p);
    onDone = std::move(d);
    gone = false;
    stopped = false;
    awayN = 0;
    out = {};
    phase = ph;
    if (beforeOpen) beforeOpen();
    const auto o = plug();
    if (o == Fm1Cable::Open) { startThread(); startTimer(juce::jmax(1, juce::roundToInt(250.0 * patience))); return; }
    const bool other = Fm1Port::another(this);
    juce::MessageManager::callAsync([a, this, o, other] {
        if (! *a) return;
        if (o == Fm1Cable::Absent) finish(Why::NotThere, ABSENT);
        else finish(other ? Why::OtherWindow : Why::Taken, other ? OTHERS : TAKEN);
    });
}

bool Fm1Link::behind(std::function<void()> f)
{
    if (phase != Looking || next) return false;
    next = std::move(f);
    nextStops = false;
    return true;
}

Fm1Cable::Opened Fm1Link::plug()
{
    { const juce::ScopedLock sl(qLock); queue.clear(); ask = {}; }
    if (! cable->there()) return Fm1Cable::Absent;
    if (! Fm1Port::take(this)) return Fm1Cable::Taken;
    const auto o = cable->open([this](const uint8_t* p, size_t n) {
        const juce::ScopedLock sl(qLock);
        queue.emplace_back(p, p + n);
        got.signal();
    });
    if (o != Fm1Cable::Open) Fm1Port::leave(this);
    return o;
}

void Fm1Link::look(Done d) { begin(Looking, {}, std::move(d)); }
void Fm1Link::fetch(Progress p, Done d, Need n)
{
    if (behind([this, p, d, n] { fetch(p, d, n); })) return;
    if (! busy()) need = n;
    begin(Reading, std::move(p), std::move(d));
}

void Fm1Link::send(const juce::MemoryBlock& img, Progress p, Done d)
{
    if (behind([this, img, p, d] { send(img, p, d); })) return;
    if (! busy()) image = img;
    begin(Sending, std::move(p), std::move(d));
}

bool Fm1Link::cancel()
{
    const auto ph = phase.load();
    if (ph == Idle) return true;
    if (ph == Looking && next) { nextStops = true; return true; }
    if (ph == Asking) return false;      // (the question is on the FM-1's screen: HOME there says no)
    if (ph == Restarting) { finish(Why::NotBack, "The FM-1 went away after the question, as it does to restart. Not read back: read it to see what it has."); return true; }
    stopped = true;
    got.signal();
    return true;
}

// the thread has done its part
void Fm1Link::ended()
{
    const auto ph = phase.load();
    if (ph == Idle || ph == Restarting) return;
    waitForThreadToExit(1000);
    const juce::MemoryBlock img = out.img;
    if (out.asked) { known = out.who; known.at = nowMs(); }
    if (ph == Looking || ph == Live) { finish(out.why, out.text); return; }
    if (stopped && ! out.ok && ! out.restarts) {   // (given up by the player)
        finish(ph == Checking ? Why::NotBack : Why::GivenUp, ph == Reading ? "Stopped." : ph == Checking ? "The FM-1 went away after the question and is back. Not read back: read it to see what it has." : "Stopped: nothing changed.");
        return;
    }
    if (ph == Reading || (ph == Checking && out.ok)) {
        if (out.ok) { usual = img.getSize(); if (onRead) onRead(img); }
        if (ph == Reading) {
            if (out.ok) before = img;
            finish(out.why, out.text, img);
            return;
        }
        const auto no = missing ? missing(image, img) : juce::String();
        const bool asWas = no.isNotEmpty() && before.getSize() > 0 && missing(before, img).isEmpty();
        before = img;
        finish(no.isEmpty() ? Why::Done : asWas ? Why::NotTaken : Why::NotAsSent, no.isEmpty() ? juce::String("Sent. The FM-1 has restarted with it (read back and checked).")
                           : asWas        ? juce::String("The FM-1 did not take it: it has what it had. Send it again.")
                                          : "The FM-1 has restarted, but this is not what was sent: " + no + ". Send it again.", img);
        return;
    }
    if (ph == Checking) { away(); return; }              // (not ready yet, or a piece lost: tried again)
    if (out.restarts) { since = nowMs(); cameBack = false; triedAt = 0.0; progress(-1, "The FM-1 has gone, as it does after SEL to restart with it: it is read again once it is back..."); away(); return; }
    finish(out.why, out.text);
}

// the FM-1 is away, restarting: its ports closed, looked for by the timer
void Fm1Link::away()
{
    shut();
    phase = Restarting;
    backAt = 0.0;
}

void Fm1Link::timerCallback()
{
    const auto ph = phase.load();
    const double now = nowMs();
    if (ph == Idle) { stopTimer(); return; }
    if (ph != Restarting) {              // (the thread at work: is the FM-1 still there? twice no: no)
        if (gone || (ph != Asking && ++looks % 4)) return;
        if (cable->there()) { awayN = 0; return; }
        if (++awayN < 2) return;
        gone = true;
        got.signal();
        return;
    }
    // (80 s, not 60: 29 Dec 2026. Its cable off and on again as its screen asked, it goes on asking until 60 s are over, and answers nothing before)
    if (now - since > 80000.0 * patience) {
        finish(Why::NotBack, cameBack ? "The FM-1 is there but doesn't answer (does its screen still ask? is its port taken by another program?): read it to see what it has."
                                   : "The FM-1 went away after the question and has not come back: plug it in, then read it to see what it has.");
        return;
    }
    if (! cable->there()) { backAt = 0.0; return; }
    if (backAt <= 0.0) backAt = now, cameBack = true;
    if (now - backAt < 1500.0 * patience || now - triedAt < 2000.0 * patience) return;   // (its start-up screen first)
    triedAt = now;
    if (plug() != Fm1Cable::Open) return;
    gone = false;
    awayN = 0;
    out = {};
    phase = Checking;
    startThread();
}

void Fm1Link::finish(Why w, const juce::String& t, const juce::MemoryBlock& img)
{
    stopTimer();
    shut();
    whyLast = w;
    lastly = phase;
    if (w == Why::Done && phase == Checking) known.playing = known.unsaved = 0;   // (it has just started)
    if (w == Why::Done && phase == Reading && known.playing == 0) known.unsaved = 0;   // (being read, a stopped one saves)
    { const juce::ScopedLock sl(qLock); queue.clear(); }
    auto cb = std::move(onDone);
    onDone = {};
    onProgress = {};
    phase = Idle;
    if (afterClose) afterClose();
    if (onEnd) onEnd();
    auto a = alive;
    if (cb) cb(w == Why::Done, t, img);              // (it may start the next one at once)
    if (! *a || ! next) return;
    const auto f = std::move(next);
    next = {};
    f();
    if (std::exchange(nextStops, false)) cancel();
}

// ---------------------------------------------------------------------------------------------- the link's thread ---
void Fm1Link::run()
{
    if (phase == Sending) doSend(); else if (phase == Looking) doLook(); else if (phase == Live) doLive(); else doFetch();
    auto a = alive;
    juce::MessageManager::callAsync([a, this] { if (*a) ended(); });
}

bool Fm1Link::nextSysex(std::vector<uint8_t>& o, double ms, bool on)
{
    const double until = nowMs() + ms * patience;
    for (;;) {
        {
            const juce::ScopedLock sl(qLock);
            if (! queue.empty() && (on || ! stopped)) { o = std::move(queue.front()); queue.pop_front(); return true; }
        }
        const double left = until - nowMs();
        if (left <= 0.0 || gone || (stopped && ! on) || threadShouldExit()) return false;
        got.wait(juce::jmax(1.0, left));
    }
}

void Fm1Link::sendFrame(uint8_t cmd, const std::vector<uint8_t>& body)
{
    std::vector<uint8_t> msg { 0x00, 0x59, cmd, (uint8_t) body.size(), (uint8_t) (body.size() >> 8), 0 };
    uint32_t sum = 0;
    for (auto b : body) { msg.push_back(b); sum += b; }
    msg.push_back((uint8_t) (~sum & 0xFF));
    auto p = pack7(msg);
    cable->send(p);
}

void Fm1Link::sendResponse(uint32_t addr, const uint8_t* data, size_t n, uint8_t fl)
{
    std::vector<uint8_t> body { 0x00, 0x59, 0x30, (uint8_t) ((n + 8) & 0xFF), (uint8_t) (((n + 8) >> 8) & 0xFF), 0, fl,
                                (uint8_t) addr, (uint8_t) (addr >> 8), (uint8_t) (addr >> 16), (uint8_t) (addr >> 24),
                                (uint8_t) (n & 0xFF), (uint8_t) ((n >> 8) & 0xFF), 0 };
    body.insert(body.end(), data, data + n);
    uint32_t sum = 0;
    for (size_t i = 6; i < body.size(); ++i) sum += body[i];
    body.push_back((uint8_t) (~sum & 0xFF));
    auto p = pack7(body);
    cable->send(p);
}

bool Fm1Link::pull(const std::vector<uint8_t>& u, Pull& q)
{
    if (u.size() != 15 || u[0] != 0x00 || u[1] != 0x59 || u[2] != 0x30) return false;
    uint32_t sum = 0;
    for (size_t i = 6; i < 14; ++i) sum += u[i];
    if ((uint8_t) (~sum & 0xFF) != u[14]) return false;
    q.fl = u[6];
    q.addr = rd32(u.data() + 7);
    q.len = (uint32_t) u[11] | (uint32_t) u[12] << 8 | (uint32_t) u[13] << 16;
    const uint32_t top = q.addr & 0xFF000000u;
    q.note = top == OK_ADDR || top == FAIL_ADDR || top == ASK_ADDR;
    return true;
}

static const uint8_t HEARD[8] = { 's', 'u', 'c', 'c', 'e', 's', 's', 0 };
void Fm1Link::letGo(const Pull& q)
{
    static const uint8_t none[512] = {};
    if (q.note) sendResponse(q.addr, HEARD, 8, q.fl);
    else sendResponse(q.addr, none, juce::jmin<size_t>(q.len, sizeof none), q.fl);
}

void Fm1Link::progress(int pct, const juce::String& t)
{
    auto a = alive;
    juce::MessageManager::callAsync([a, this, pct, t] { if (*a && busy() && onProgress) onProgress(pct, t); });
}

bool Fm1Link::studio(uint8_t cmd, const std::vector<uint8_t>& data, std::vector<uint8_t>& answer, double ms, bool letThem)
{
    std::vector<uint8_t> m { 0x7D, 0x43, 0x48, cmd }, s;
    const auto p = studio7(data);
    m.insert(m.end(), p.begin(), p.end());
    cable->send(m);
    for (const double until = nowMs() + ms * patience;;) {
        const double left = until - nowMs();
        if (left <= 0.0 || ! nextSysex(s, left / patience)) return false;
        if (s.size() < 5 || s[0] != 0x7D || s[1] != 0x43 || s[2] != 0x48 || s[3] != (0x40 | (cmd == 9 ? 7 : cmd))) continue;   // (an ACT is answered by INFO)
        answer = unstudio7(s.data() + 5, s.size() - 5);
        if (cmd == 13 && ! answer.empty() && ! data.empty() && answer[0] != data[0]) continue;   // (another program's question)
        return s[4] == 0 || letThem;
    }
}

bool Fm1Link::hello(uint8_t full, juce::String& id)
{
    std::vector<uint8_t> s;
    sendFrame(0x11, full ? std::vector<uint8_t> { 1 } : std::vector<uint8_t> {});
    for (const double until = nowMs() + 700.0 * patience;;) {
        const double left = until - nowMs();
        if (left <= 0.0 || ! nextSysex(s, left / patience)) return false;
        const auto u = unpack7(s.data(), s.size());
        if (u.size() < 7 + 5 || u[0] != 0x00 || u[1] != 0x59 || u[2] != 0x11) continue;
        const size_t n = u[3] | (size_t) u[4] << 8;
        if (n + 7 != u.size()) continue;
        id = {};
        for (size_t i = 0; i < juce::jmin<size_t>(n, 24) && u[6 + i] > 32 && u[6 + i] < 127; ++i) id << juce::String::charToString((juce::juce_wchar) u[6 + i]);
        return true;
    }
}

static juce::String textAt(const std::vector<uint8_t>& a, size_t at, size_t n)
{
    juce::String t;
    for (size_t i = at; i < at + n && i < a.size() && a[i] >= 32 && a[i] < 127; ++i) t << juce::String::charToString((juce::juce_wchar) a[i]);
    return t;
}

std::vector<uint8_t> Fm1Link::dataOf(const uint8_t* p, size_t n) { return n > 7 ? unstudio7(p + 6, n - 7) : std::vector<uint8_t>(); }
std::vector<Fm1Link::Who::Part> Fm1Link::partsOf(const uint8_t* p, size_t size, size_t* end)
{
    const std::vector<uint8_t> a(p, p + size);
    std::vector<Who::Part> v;
    size_t k = 4;
    for (int s = 0; size > 4 && s < a[3] && k + 9 <= size; ++s) {
        const int n = a[k + 8];
        k += 9;
        for (int i = 0; i < n && k + 14 <= size; ++i, k += 14) v.push_back({ a[k], textAt(a, k + 1, 12) });
    }
    if (end != nullptr) *end = k;
    return v;
}

bool Fm1Link::info(Who& w)
{
    std::vector<uint8_t> a;
    if (! studio(7, {}, a, 2100.0) || a.size() < 4) return false;   // (a slow answer is no firmware that has none: 29 Dec 2026)
    w.talks = true;
    w.kick = a[1];
    w.playing = a[2] ? 1 : 0;
    size_t k = 0;
    w.parts = partsOf(a.data(), a.size(), &k);
    if (k + 2 <= a.size() && a[k] == 0xC5) w.edition = a[k + 1] & 0x80 ? 1 : 2;
    else if (w.number > 0 && w.number < 1000000) w.edition = 1;   // (0.9.138 and before say nothing of it; a CUSTOM of then said what it had not)
    return true;
}

bool Fm1Link::status(Who& w)
{
    std::vector<uint8_t> a;
    if (! studio(13, { 1, 0 }, a, 2100.0) || a.size() < 23 || a[1] != 1) return false;
    w.playing = a[2] ? 1 : 0;
    w.pattern = a[10];
    w.kick = a[20];
    w.unsaved = a[22] & 3;
    return true;
}

// the four questions. Nothing of it changes: a page it shows, its music, what it hasn't saved
void Fm1Link::askWho(Who& w, bool ending)
{
    std::vector<uint8_t> s;
    out.asked = true;
    if (! hello(1, w.id) && ! hello(1, w.id) && ! hello(0, w.id)) return;
    if (w.id.startsWith("FM-1_2623")) version(w);
    else if (w.id == "FM-1_262") w.ours = w.old = true;      // (it says its first three digits only: from before the whole was told)
    if (! w.ours || w.old) return;
    if (! info(w) && ending) {                               // (cut in the middle of a transfer, it waits for the rest: that one ended, then asked again)
        for (const double until = nowMs() + 12000.0 * patience; nowMs() < until && nextSysex(s, 6000);)
            if (Pull q; pull(unpack7(s.data(), s.size()), q)) { letGo(q); if (q.note) break; }
        info(w);
    }
    if (w.talks) status(w);
}

void Fm1Link::doLook()
{
    Who& w = out.who;
    askWho(w, false);
    auto end = [this](Why y, const char* t) { out.ok = y == Why::Done; out.why = y; out.text = t; };
    if (gone) end(Why::WentAway, "The FM-1 went away.");
    else if (stopped) end(Why::GivenUp, "Stopped.");
    else if (w.id.isEmpty()) end(Why::Deaf, "The FM-1 is plugged in and doesn't answer.");
    else if (! w.ours) end(Why::NotOurs, NOT_OURS);
    else if (w.old) end(Why::TooOld, TOO_OLD);
    else end(Why::Done, "");
}

bool Fm1Link::question(uint8_t cmd, const std::vector<uint8_t>& data, double ms)
{
    const juce::ScopedLock sl(qLock);
    if (phase != Live || ask.is) return false;
    ask.is = true, ++ask.n, ask.cmd = cmd, ask.data = data, ask.ms = ms;
    got.signal();
    return true;
}

// (29 Dec 2026) A question whose answer is late. The FM-1 answers in order: not answered in its time, INFO is asked after it, and what comes first says which it
// is: its answer, late, or INFO's: it was never heard. Before, a late answer was given up, then taken for the next question's: "doesn't have the same knobs",
// a turn thought lost made once more. Neither comes: it is gone
bool Fm1Link::inTurn(uint8_t cmd, const std::vector<uint8_t>& data, std::vector<uint8_t>& answer, double ms)
{
    std::vector<uint8_t> m { 0x7D, 0x43, 0x48, cmd }, s;
    const auto p = studio7(data);
    m.insert(m.end(), p.begin(), p.end());
    cable->send(m);
    bool after = false;
    for (double until = nowMs() + ms * patience;;) {
        const double left = until - nowMs();
        if (left <= 0.0 || ! nextSysex(s, left / patience)) {
            if (gone || stopped || threadShouldExit()) return false;
            if (nowMs() < until) continue;
            if (after) { mute = true; return false; }
            after = true;
            until = nowMs() + 2100.0 * patience;
            cable->send({ 0x7D, 0x43, 0x48, 7 });
            continue;
        }
        if (s.size() < 5 || s[0] != 0x7D || s[1] != 0x43 || s[2] != 0x48) continue;
        if (s[3] == 0x47) {                                  // (one still owed is of a question before)
            if (owed > 0) { --owed; continue; }
            if (after) return false;
            continue;
        }
        if (s[3] != (0x40 | cmd)) continue;
        answer = unstudio7(s.data() + 5, s.size() - 5);
        if (! answer.empty() && ! data.empty() && answer[0] != data[0]) continue;                                    // (another program's question)
        if (cmd == 8 && answer.size() > 1 && data.size() > 1 && answer[1] != data[1]) continue;
        if (after) ++owed;
        return s[4] == 0;
    }
}

void Fm1Link::doLive()
{
    mute = false, owed = 0;
    { const juce::ScopedLock sl(qLock); queue.clear(); }
    auto a = alive;
    uint32_t n = 0;                                          // the last one asked
    while (! gone && ! stopped && ! threadShouldExit()) {
        uint8_t cmd = 0;
        std::vector<uint8_t> data, answer;
        double ms = 0.0;
        {
            const juce::ScopedLock sl(qLock);
            if (ask.is && ask.n != n) n = ask.n, cmd = ask.cmd, data = ask.data, ms = ask.ms;
        }
        if (cmd == 0) { got.wait(50.0); continue; }
        const bool ok = cmd == 9 ? studio(cmd, data, answer, ms) : inTurn(cmd, data, answer, ms);
        juce::MessageManager::callAsync([a, this, ok, answer] {
            if (! *a || phase != Live) return;
            { const juce::ScopedLock sl(qLock); ask.is = false; }
            if (onAnswer) onAnswer(ok, answer);
        });
    }
    out.why = gone ? Why::WentAway : Why::Done;
    out.ok = ! gone;
    out.text = gone ? "The FM-1 went away." : "";
}

void Fm1Link::doFetch()
{
    const bool check = phase == Checking;
    const juce::String doing = check ? "Reading it back to check..." : "Reading the FM-1...";
    auto no = [this](Why y, const char* t) { out.ok = false; out.why = y; out.text = t; };
    progress(0, doing);
    if (! check) {                       // (who it is first: what can't be done is said at once)
        Who& w = out.who;
        askWho(w, true);
        if (gone) { no(Why::WentAway, "The FM-1 went away while it was read: plug it in and read it again."); return; }
        if (stopped) { no(Why::GivenUp, "Stopped."); return; }
        if (w.id.isNotEmpty() && ! w.ours) { no(Why::NotOurs, NOT_OURS); return; }
        if (w.old) { no(Why::TooOld, TOO_OLD); return; }
        if (need.stopped && w.playing == 1) {
            std::vector<uint8_t> a;
            if (need.stopIt) {
                progress(0, "Stopping the FM-1...");
                studio(9, { 4, 0 }, a);  // (its PLAY key: sent once, it is a switch)
                for (const double until = nowMs() + 3000.0 * patience; nowMs() < until && w.playing == 1 && ! gone && ! stopped;) { wait(20); info(w); }
                progress(0, doing);
            }
            if (w.playing == 1) { no(Why::Playing, PLAYS); return; }
        }
    }
    auto askIt = [this] { sendFrame(BU_REQ, { MAGIC[0], MAGIC[1], MAGIC[2], MAGIC[3] }); };
    askIt();
    std::vector<uint8_t> img, s;
    bool first = true;
    for (int said = 0, tries = 1;;) {
        if (! nextSysex(s, first ? 3000 : 10000)) {
            if (first && ! gone && ! stopped && ! threadShouldExit() && tries < (check ? 1 : out.who.ours ? 2 : 4)) {
                if (++tries == 2) progress(0, "Waiting for the FM-1 to answer...");
                askIt();
                continue;
            }
            no(gone ? Why::WentAway : ! first ? Why::Lost : out.who.ours ? Why::Occupied : Why::Deaf,
               gone ? "The FM-1 went away while it was read: plug it in and read it again."
               : first && out.who.ours ? "The FM-1 is busy with something else (another program, a question on its screen): try again when it is over."
               : first ? "The FM-1 doesn't answer: it needs LOAF BREAKER with the USB backup (update it)."
                       : "The FM-1 stopped sending: read it again.");
            return;
        }
        auto u = unpack7(s.data(), s.size());
        if (Pull q; pull(u, q)) {        // (cut in the middle of a transfer, it still waits for the rest, half a minute long: that one ended, then asked)
            if (first && tries > 1) { letGo(q); if (q.note && (q.addr & 0xFF000000u) == FAIL_ADDR) askIt(); }
            continue;
        }
        if (u.size() < 7 || u[0] != 0x00 || u[1] != 0x59) continue;
        const uint32_t n = u[3] | u[4] << 8 | u[5] << 16;
        if (n + 7 != u.size()) continue;
        uint32_t sum = 0;
        for (uint32_t i = 0; i < n; ++i) sum += u[6 + i];
        if ((uint8_t) (~sum & 0xFF) != u[6 + n]) continue;
        const uint8_t cmd = u[2];
        const uint8_t* body = u.data() + 6;
        if (first && (cmd == BU_END || (cmd == BU_REQ && n >= 4 && rd32(body) != 0))) continue;   // (the end of a reading given up just before: ours begins at 0)
        if (cmd == BU_REQ && n >= 4) {
            first = false;
            if (rd32(body) == 0) img.clear();        // (asked twice, it starts again)
            if (rd32(body) != img.size()) { no(Why::Lost, "A piece got lost on the way: read it again."); return; }
            img.insert(img.end(), body + 4, body + n);
            const int pct = juce::jmin(99, (int) (img.size() * 100 / juce::jmax<size_t>(1, usual)));
            if (pct != said) progress(said = pct, doing);
        } else if (cmd == BU_END && n >= 10) {
            const uint32_t len = rd32(body), crc = rd32(body + 4);
            if (body[8] != 0) { no(Why::Refused, "The FM-1 could not read its own memory: read it again."); return; }
            if (len != img.size() || crc != crc32(img.data(), img.size())) { no(Why::Damaged, "It arrived damaged: read it again."); return; }
            // (29 Dec 2026) before a send, a reading that lacks what it hasn't saved: its music began since it was asked, or it is a CUSTOM that doesn't say it plays.
            // Stopped before SEL, that would be gone at its restart, in no copy
            if ((body[9] & 1) && ! check && need.stopped) { no(Why::Playing, PLAYS); return; }
            out.ok = true;
            out.text = body[9] & 1 ? "Read. The FM-1 was playing: what it has not saved yet is not in it." : "Read.";
            out.img = juce::MemoryBlock(img.data(), img.size());
            return;
        }
    }
}

void Fm1Link::doSend()
{
    const auto* img = static_cast<const uint8_t*>(image.getData());
    const uint32_t n = (uint32_t) image.getSize(), crc = crc32(img, n);
    auto no = [this](Why y, const juce::String& t) { out.ok = false; out.why = y; out.text = t; };
    progress(0, "Sending to the FM-1...");
    sendFrame(RS_REQ, { (uint8_t) n, (uint8_t) (n >> 8), (uint8_t) (n >> 16), (uint8_t) (n >> 24),
                        (uint8_t) crc, (uint8_t) (crc >> 8), (uint8_t) (crc >> 16), (uint8_t) (crc >> 24) });
    std::vector<uint8_t> s;
    double idle = 3000;
    bool first = true, asked = false;
    for (int said = 0;;) {
        if (! nextSysex(s, idle, true)) {
            // (after the question: gone, it restarts; silent for 75 s, when even "nobody pressed SEL" is said at 60: its restart was not seen)
            if (asked) out.restarts = true;
            else no(gone ? Why::WentAway : first ? Why::Deaf : Why::Lost, gone ? "The FM-1 went away: nothing changed. Plug it in and send it again."
                    : first ? "The FM-1 doesn't answer: it needs LOAF BREAKER with the USB backup (update it)."
                            : "The FM-1 stopped asking: nothing changed, send it again.");
            return;
        }
        Pull q;
        if (! pull(unpack7(s.data(), s.size()), q)) continue;
        const uint32_t addr = q.addr, len = q.len;
        first = false;
        idle = asked ? 75000 : 10000;
        if (q.note) {
            const uint32_t top = addr & 0xFF000000u;
            sendResponse(addr, HEARD, 8, q.fl);
            if (top == ASK_ADDR) {
                asked = true;
                stopped = false;         // (given up as the last piece went: too late, the question is there)
                idle = 75000;
                askedAt = nowMs();
                phase = Asking;
                progress(100, "On the FM-1: RESTORE FROM USB?  SEL = yes, HOME = no.");
                continue;
            }
            const uint32_t code = addr & 0xFFFFu;
            if (top == OK_ADDR || code == 12) out.restarts = true;   // (a firmware that says it before it restarts; 12: its commit is finished at its start)
            else no(restoreWhy(code), restoreError(code));
            return;
        }
        if (stopped) { letGo(q); continue; }   // (given up: it is told so, instead of being left to wait)
        if (len > 512 || addr >= n) { no(Why::Refused, "The FM-1 asked for a piece outside the file: nothing changed."); return; }
        std::vector<uint8_t> d(len, 0);
        std::memcpy(d.data(), img + addr, juce::jmin<size_t>(len, n - addr));
        sendResponse(addr, d.data(), len, q.fl);
        const int pct = (int) (juce::jmin<uint64_t>(addr + len, n) * 99 / n);
        if (pct != said) progress(said = pct, "Sending to the FM-1...");
    }
}
