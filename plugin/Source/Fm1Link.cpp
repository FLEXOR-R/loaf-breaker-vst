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
juce::String restoreError(uint32_t code)
{
    switch (code) {
        case 10: return "The FM-1 is playing: stop it (PLAY), then try again.";
        case 11: return "Refused on the FM-1 (HOME): nothing changed.";
        case 3:  return "The FM-1 doesn't have the same LOAF BREAKER version (update it).";
        case 4: case 5: case 6: case 2: return "Transfer damaged: nothing changed, try again.";
        case 7: case 8: case 9: return "The FM-1 could not write its memory: nothing changed.";
        default: return "Failed (code " + juce::String((int) code) + "): nothing changed.";
    }
}
} // namespace

juce::String Fm1Link::portName()
{
    for (auto& d : juce::MidiOutput::getAvailableDevices())
        if (d.name.containsIgnoreCase("FM-1") || d.name.containsIgnoreCase("LOAF BREAKER"))
            return d.name;
    return {};
}

bool Fm1Link::begin(Progress p, Done d)
{
    if (busy()) return false;
    onProgress = std::move(p);
    onDone = std::move(d);
    if (beforeOpen) beforeOpen();
    juce::String why;
    if (! open(why)) {
        auto cb = onDone;
        auto ac = afterClose;
        auto a = alive;
        juce::MessageManager::callAsync([a, ac, cb, why] { if (! *a) return; if (ac) ac(); if (cb) cb(false, why, {}); });
        return false;
    }
    startThread();
    return true;
}

void Fm1Link::fetch(Progress p, Done d)
{
    if (busy()) return;
    sending = false;
    begin(std::move(p), std::move(d));
}

void Fm1Link::send(const juce::MemoryBlock& img, Progress p, Done d)
{
    if (busy()) return;
    sending = true;
    image = img;
    begin(std::move(p), std::move(d));
}

bool Fm1Link::open(juce::String& why)
{
    juce::MidiDeviceInfo oi, ii;
    for (auto& d : juce::MidiOutput::getAvailableDevices())
        if (d.name.containsIgnoreCase("FM-1") || d.name.containsIgnoreCase("LOAF BREAKER")) { oi = d; break; }
    for (auto& d : juce::MidiInput::getAvailableDevices())
        if (d.name.containsIgnoreCase("FM-1") || d.name.containsIgnoreCase("LOAF BREAKER")) { ii = d; break; }
    if (oi.identifier.isEmpty() || ii.identifier.isEmpty()) {
        why = "FM-1 not found: plug it in over USB (LOAF BREAKER on).";
        return false;
    }
    out = juce::MidiOutput::openDevice(oi.identifier);
    in = juce::MidiInput::openDevice(ii.identifier, this);
    if (! out || ! in) {
        close();
        why = "The FM-1's port is already taken (Ableton?): turn the FM-1 off in Ableton's MIDI preferences "
              "for the transfer, or use the standalone version.";
        return false;
    }
    in->start();
    return true;
}

void Fm1Link::close()
{
    if (in) in->stop();
    in.reset();
    out.reset();
    const juce::ScopedLock sl(qLock);
    queue.clear();
}

void Fm1Link::handleIncomingMidiMessage(juce::MidiInput*, const juce::MidiMessage& m)
{
    if (! m.isSysEx()) return;
    const juce::ScopedLock sl(qLock);
    queue.emplace_back(m.getSysExData(), m.getSysExData() + m.getSysExDataSize());
    got.signal();
}

bool Fm1Link::nextSysex(std::vector<uint8_t>& o, int ms)
{
    const auto until = juce::Time::getMillisecondCounter() + (uint32_t) ms;
    for (;;) {
        {
            const juce::ScopedLock sl(qLock);
            if (! queue.empty()) { o = std::move(queue.front()); queue.pop_front(); return true; }
        }
        const auto now = juce::Time::getMillisecondCounter();
        if (now >= until || threadShouldExit()) return false;
        got.wait((int) (until - now));
    }
}

void Fm1Link::sendFrame(uint8_t cmd, const std::vector<uint8_t>& body)
{
    std::vector<uint8_t> msg { 0x00, 0x59, cmd, (uint8_t) body.size(), (uint8_t) (body.size() >> 8), 0 };
    uint32_t sum = 0;
    for (auto b : body) { msg.push_back(b); sum += b; }
    msg.push_back((uint8_t) (~sum & 0xFF));
    auto p = pack7(msg);
    out->sendMessageNow(juce::MidiMessage::createSysExMessage(p.data(), (int) p.size()));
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
    out->sendMessageNow(juce::MidiMessage::createSysExMessage(p.data(), (int) p.size()));
}

void Fm1Link::progress(int pct, const juce::String& t)
{
    auto cb = onProgress;
    juce::MessageManager::callAsync([cb, pct, t] { if (cb) cb(pct, t); });
}

void Fm1Link::finish(bool ok, const juce::String& t, const juce::MemoryBlock& img)
{
    auto cb = onDone;
    auto ac = afterClose;
    auto a = alive;
    Fm1Link* self = this;                // (closed on the message thread, the controller then back)
    juce::MessageManager::callAsync([a, self, ac, cb, ok, t, img] {
        if (! *a) return;
        self->waitForThreadToExit(1000);
        self->close();
        if (ac) ac();
        if (cb) cb(ok, t, img);
    });
}

void Fm1Link::run()
{
    if (sending) doSend(); else doFetch();
}

void Fm1Link::doFetch()
{
    progress(0, "Reading the FM-1...");
    sendFrame(BU_REQ, { MAGIC[0], MAGIC[1], MAGIC[2], MAGIC[3] });
    std::vector<uint8_t> img, s;
    bool first = true;
    for (;;) {
        if (! nextSysex(s, first ? 3000 : 10000)) {
            finish(false, first ? "The FM-1 doesn't answer: it needs LOAF BREAKER with the USB backup (update it)."
                                : "The FM-1 stopped sending: try again.");
            return;
        }
        auto u = unpack7(s.data(), s.size());
        if (u.size() < 7 || u[0] != 0x00 || u[1] != 0x59) continue;
        const uint32_t n = u[3] | u[4] << 8 | u[5] << 16;
        if (n + 7 != u.size()) continue;
        uint32_t sum = 0;
        for (uint32_t i = 0; i < n; ++i) sum += u[6 + i];
        if ((uint8_t) (~sum & 0xFF) != u[6 + n]) continue;
        const uint8_t cmd = u[2];
        const uint8_t* body = u.data() + 6;
        if (cmd == BU_REQ && n >= 4) {
            first = false;
            if (rd32(body) != img.size()) { finish(false, "A chunk got lost on the way: try again."); return; }
            img.insert(img.end(), body + 4, body + n);
            progress(juce::jmin(99, (int) (img.size() / 800)), "Reading the FM-1... " + juce::String((int) img.size() / 1024) + " KB");
        } else if (cmd == BU_END && n >= 10) {
            const uint32_t len = rd32(body), crc = rd32(body + 4);
            if (body[8] != 0) { finish(false, "The FM-1 could not read its memory."); return; }
            if (len != img.size() || crc != crc32(img.data(), img.size())) { finish(false, "Arrived damaged: try again."); return; }
            finish(true, juce::String(body[9] & 1 ? "Read (the FM-1 was playing: its changes not saved yet are not in it)."
                                                  : "Read."), juce::MemoryBlock(img.data(), img.size()));
            return;
        }
    }
}

void Fm1Link::doSend()
{
    const auto* img = static_cast<const uint8_t*>(image.getData());
    const uint32_t n = (uint32_t) image.getSize(), crc = crc32(img, n);
    progress(0, "Sending to the FM-1...");
    sendFrame(RS_REQ, { (uint8_t) n, (uint8_t) (n >> 8), (uint8_t) (n >> 16), (uint8_t) (n >> 24),
                        (uint8_t) crc, (uint8_t) (crc >> 8), (uint8_t) (crc >> 16), (uint8_t) (crc >> 24) });
    std::vector<uint8_t> s;
    int idle = 3000;
    bool asked = false;
    for (;;) {
        if (! nextSysex(s, idle)) {
            finish(false, asked ? "The FM-1 stopped asking: nothing changed."
                                : "The FM-1 doesn't answer: it needs LOAF BREAKER with the USB backup (update it).");
            return;
        }
        auto u = unpack7(s.data(), s.size());
        if (u.size() != 15 || u[0] != 0x00 || u[1] != 0x59 || u[2] != 0x30) continue;
        uint32_t sum = 0;
        for (int i = 6; i < 14; ++i) sum += u[i];
        if ((uint8_t) (~sum & 0xFF) != u[14]) continue;
        const uint8_t fl = u[6];
        const uint32_t addr = rd32(u.data() + 7), len = u[11] | u[12] << 8 | u[13] << 16;
        asked = true;
        idle = 10000;
        const uint32_t top = addr & 0xFF000000u;
        if (top == OK_ADDR || top == FAIL_ADDR || top == ASK_ADDR) {
            static const uint8_t ok[8] = { 's', 'u', 'c', 'c', 'e', 's', 's', 0 };
            sendResponse(addr, ok, 8, fl);
            if (top == ASK_ADDR) {
                progress(100, "Checked. On the FM-1: RESTORE FROM USB? SEL = yes, HOME = no.");
                idle = 75000;
                continue;
            }
            if (top == OK_ADDR) finish(true, "Sent: the FM-1 restarts with it.");
            else finish(false, restoreError((addr & 0xFFFF) ? (addr & 0xFFFF) : 99));
            return;
        }
        if (len > 512 || addr >= n) { finish(false, "The FM-1 asked for a chunk outside the file."); return; }
        std::vector<uint8_t> d(len, 0);
        std::memcpy(d.data(), img + addr, juce::jmin<size_t>(len, n - addr));
        sendResponse(addr, d.data(), len, fl);
        progress((int) (juce::jmin<uint64_t>(addr + len, n) * 99 / n), "Sending to the FM-1...");
    }
}
