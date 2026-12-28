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
} // namespace

std::unique_ptr<Fm1Cable> fm1UsbCable() { return std::make_unique<UsbCable>(); }
double Fm1Link::patience = 1.0;

// ---------------------------------------------------------------------------- the message thread: ports, phases ---
void Fm1Link::begin(Phase ph, Progress p, Done d)
{
    auto a = alive;
    if (busy()) {                        // (28 Dec 2026: a second one was dropped without a word)
        juce::MessageManager::callAsync([a, d] { if (*a && d) d(false, "One transfer at a time: the last one is not over.", {}); });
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
    juce::MessageManager::callAsync([a, this, o] { if (*a) finish(false, o == Fm1Cable::Absent ? ABSENT : TAKEN); });
}

Fm1Cable::Opened Fm1Link::plug()
{
    { const juce::ScopedLock sl(qLock); queue.clear(); }
    return cable->open([this](const uint8_t* p, size_t n) {
        const juce::ScopedLock sl(qLock);
        queue.emplace_back(p, p + n);
        got.signal();
    });
}

void Fm1Link::fetch(Progress p, Done d) { begin(Reading, std::move(p), std::move(d)); }

void Fm1Link::send(const juce::MemoryBlock& img, Progress p, Done d)
{
    if (! busy()) image = img;
    begin(Sending, std::move(p), std::move(d));
}

bool Fm1Link::cancel()
{
    const auto ph = phase.load();
    if (ph == Idle) return true;
    if (ph == Asking) return false;      // (the question is on the FM-1's screen: HOME there says no)
    if (ph == Restarting) { finish(false, "The FM-1 took it and restarts. Not read back: read it to see what it has."); return true; }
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
    if (stopped && ! out.ok) {           // (given up by the player)
        finish(false, ph == Reading ? "Stopped." : ph == Checking ? "The FM-1 took it and restarted. Not read back: read it to see what it has." : "Stopped: nothing changed.");
        return;
    }
    if (ph == Reading || (ph == Checking && out.ok)) {
        if (out.ok) { usual = img.getSize(); if (onRead) onRead(img); }
        if (ph == Reading) {
            if (out.ok) before = img;
            finish(out.ok, out.text, img);
            return;
        }
        const auto no = missing ? missing(image, img) : juce::String();
        const bool asWas = no.isNotEmpty() && before.getSize() > 0 && missing(before, img).isEmpty();
        before = img;
        finish(no.isEmpty(), no.isEmpty() ? juce::String("Sent. The FM-1 has restarted with it (read back and checked).")
                           : asWas        ? juce::String("The FM-1 did not take it: it has what it had. Send it again.")
                                          : "The FM-1 has restarted, but this is not what was sent: " + no + ". Send it again.", img);
        return;
    }
    if (ph == Checking) { away(); return; }              // (not ready yet, or a piece lost: tried again)
    if (out.restarts) { since = nowMs(); triedAt = 0.0; progress(-1, "SEL: the FM-1 writes it and restarts..."); away(); return; }
    finish(false, out.text);
}

// the FM-1 is away, restarting: its ports closed, looked for by the timer
void Fm1Link::away()
{
    cable->close();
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
    if (now - since > 60000.0 * patience) {
        finish(false, backAt > 0.0 ? "The FM-1 took it and restarted, but it can't be read back (is its port taken by another program?): read it to see what it has."
                                   : "The FM-1 went away after the question and has not come back: plug it in, then read it to see what it has.");
        return;
    }
    if (! cable->there()) { backAt = 0.0; return; }
    if (backAt <= 0.0) backAt = now;
    if (now - backAt < 1500.0 * patience || now - triedAt < 2000.0 * patience) return;   // (its start-up screen first)
    triedAt = now;
    if (plug() != Fm1Cable::Open) return;
    gone = false;
    awayN = 0;
    out = {};
    phase = Checking;
    startThread();
}

void Fm1Link::finish(bool ok, const juce::String& t, const juce::MemoryBlock& img)
{
    stopTimer();
    cable->close();
    { const juce::ScopedLock sl(qLock); queue.clear(); }
    auto cb = std::move(onDone);
    onDone = {};
    onProgress = {};
    phase = Idle;
    if (afterClose) afterClose();
    if (cb) cb(ok, t, img);              // (it may start the next one at once)
}

// ---------------------------------------------------------------------------------------------- the link's thread ---
void Fm1Link::run()
{
    if (phase == Sending) doSend(); else doFetch();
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

void Fm1Link::doFetch()
{
    const bool check = phase == Checking;
    const juce::String doing = check ? "Reading it back to check..." : "Reading the FM-1...";
    auto no = [this](const char* t) { out.ok = false; out.text = t; };
    progress(0, doing);
    auto askIt = [this] { sendFrame(BU_REQ, { MAGIC[0], MAGIC[1], MAGIC[2], MAGIC[3] }); };
    askIt();
    std::vector<uint8_t> img, s;
    bool first = true;
    for (int said = 0, tries = 1;;) {
        if (! nextSysex(s, first ? 3000 : 10000)) {
            if (first && ! gone && ! stopped && ! threadShouldExit() && tries < (check ? 1 : 4)) {
                if (++tries == 2) progress(0, "Waiting for the FM-1 to answer...");
                askIt();
                continue;
            }
            no(gone ? "The FM-1 went away while it was read: plug it in and read it again."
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
            if (rd32(body) != img.size()) { no("A piece got lost on the way: read it again."); return; }
            img.insert(img.end(), body + 4, body + n);
            const int pct = juce::jmin(99, (int) (img.size() * 100 / juce::jmax<size_t>(1, usual)));
            if (pct != said) progress(said = pct, doing);
        } else if (cmd == BU_END && n >= 10) {
            const uint32_t len = rd32(body), crc = rd32(body + 4);
            if (body[8] != 0) { no("The FM-1 could not read its own memory: read it again."); return; }
            if (len != img.size() || crc != crc32(img.data(), img.size())) { no("It arrived damaged: read it again."); return; }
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
    auto no = [this](const juce::String& t) { out.ok = false; out.text = t; };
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
            else no(gone ? "The FM-1 went away: nothing changed. Plug it in and send it again."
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
                phase = Asking;
                progress(100, "On the FM-1: RESTORE FROM USB?  SEL = yes, HOME = no.");
                continue;
            }
            const uint32_t code = addr & 0xFFFFu;
            if (top == OK_ADDR || code == 12) out.restarts = true;   // (a firmware that says it before it restarts; 12: its commit is finished at its start)
            else no(restoreError(code));
            return;
        }
        if (stopped) { letGo(q); continue; }   // (given up: it is told so, instead of being left to wait)
        if (len > 512 || addr >= n) { no("The FM-1 asked for a piece outside the file: nothing changed."); return; }
        std::vector<uint8_t> d(len, 0);
        std::memcpy(d.data(), img + addr, juce::jmin<size_t>(len, n - addr));
        sendResponse(addr, d.data(), len, q.fl);
        const int pct = (int) (juce::jmin<uint64_t>(addr + len, n) * 99 / n);
        if (pct != said) progress(said = pct, "Sending to the FM-1...");
    }
}
