// The pretended FM-1 of the tests (28 Dec 2026, out of LinkTest.cpp: the window's page of the FM-1 is tested against it too): the machine's transfer code itself
// (Fm1Pretend.c) on a thread of its own, its cable two queues, its hands and its bad luck the test's. Time runs FAST times faster on both sides.
#pragma once
#include "../Source/PluginProcessor.h"
#include "../Source/Fm1Cable.h"
#include "Fm1Pretend.h"
#include <cstring>
#include <deque>
#include <map>
#include <thread>

namespace {   // (each test its own: this Machine and the editor's were one name for two things, and a Mac took the editor's end for both)

static constexpr double FAST = 8.0;
static double nowMs() { return juce::Time::getMillisecondCounterHiRes(); }

struct Machine
{
    juce::CriticalSection c;
    std::deque<std::vector<uint8_t>> in;                     // from the computer
    Fm1Cable::Heard heard;
    const void* whose = nullptr;                             // the wire that hears it (under c)
    std::function<void()> act;                               // done by its own thread, when it does nothing else
    std::atomic<bool> up { false }, plugged { true }, taken { false }, back { true }, over { false }, playing { false }, pull { false };
    std::atomic<int> press { 1 }, boots { 0 }, asks { 0 }, frames { 0 }, lost { -1 }, bad { -1 }, pulled { -1 }, answers { 0 }, given { 0 }, cut { -1 }, reads { 0 };
    std::atomic<double> fast { FAST };
    std::thread t;
    double last = 0.0, clock = 0.0, asked = 0.0;
    std::atomic<bool> deaf { false }, mute { false };        // nothing answered at all; the Studio's questions alone not (a CUSTOM without it)
    std::atomic<int> late { 0 };                             // its Studio's answers: one in seven, about, never two running, comes so many ms after its time (more than the plugin waits)
    std::atomic<bool> custom { false };                      // it says it is a CUSTOM (INFO's last byte)
    std::atomic<bool> older { false };                       // an older firmware: its save is what it was given, nothing of today's answers nor saves
    std::map<int, int> keeps;                                // .. each part of its save as long as that firmware's own (its thread's)
    juce::String id;                                         // who it says it is, when it is not itself (under c)
};
static Machine M;
static int mUsb() { return M.up && M.plugged; }
static uint32_t mMs()
{
    const double n = nowMs();
    if (M.last > 0.0) M.clock += (n - M.last) * M.fast;
    M.last = n;
    return (uint32_t) (uint64_t) M.clock;
}
static int mSend(const uint8_t* p, uint32_t n);
// a backup whose parts end where an older firmware's do
static juce::MemoryBlock shorter(const juce::MemoryBlock& b, const std::map<int, int>& to)
{
    const auto* q = static_cast<const uint8_t*>(b.getData());
    auto rd = [&](size_t at) { return (int) q[at] | (int) q[at + 1] << 8; };
    auto sum = [](const uint8_t* s, size_t n) { uint32_t c = 0xFFFFFFFFu; while (n--) { c ^= *s++; for (int k = 0; k < 8; ++k) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u))); } return ~c; };
    juce::MemoryBlock o(q, 16);
    size_t at = 16;
    for (int i = 0; i < 20; ++i) {
        const auto z = to.find(i);
        const int n = rd(at + 2), m = z != to.end() ? juce::jmin(n, z->second) : n;
        const uint32_t c = sum(q + at + 8, (size_t) m);
        const uint8_t h[8] = { q[at], q[at + 1], (uint8_t) m, (uint8_t) (m >> 8), (uint8_t) c, (uint8_t) (c >> 8), (uint8_t) (c >> 16), (uint8_t) (c >> 24) };
        o.append(h, 8), o.append(q + at + 8, (size_t) m);
        at += 8 + (size_t) n;
    }
    const uint32_t c = sum(static_cast<const uint8_t*>(o.getData()), o.getSize());
    const uint8_t h[4] = { (uint8_t) c, (uint8_t) (c >> 8), (uint8_t) (c >> 16), (uint8_t) (c >> 24) };
    o.append(h, 4);
    return o;
}
// its Studio (app/ui/studio.c), its music: the firmware itself, a core of its own with the FM-1's own breaks alone, on the machine's thread. What it has saved
// is the machine's flash: read from it at a start, written into it when it saves (its SAVE, or a backup of a stopped one)
static struct Brain
{
    Core c;
    juce::MemoryBlock img { 200000 };
    bool on = false;
    uint32_t at = 0;
    int heard = 0;                                           // the Studio's questions
    std::atomic<bool> odd { false };
    void run(int ms) { float lr[2 * 64]; for (int i = 0; i < ms; ++i) { c.ms(0); c.audio(lr, 44); } }
    void start()
    {
        juce::String e;
        on = false;
        if (M.older) return;
        const uint32_t n = fp_image(static_cast<uint8_t*>(img.getData()), (uint32_t) img.getSize());
        if (! n || ! c.load(e)) return;
        char rep[1024];
        c.init(100);
        if (c.fm1Import(static_cast<const uint8_t*>(img.getData()), n, rep, sizeof rep) != 0) return;
        std::vector<uint8_t> f(c.flashSize());
        c.flashGet(f.data(), (uint32_t) f.size());
        if (! c.load(e)) return;
        c.flashSet(f.data(), (uint32_t) f.size());
        c.roles(1);
        c.init(2500);
        M.playing = false;
        on = true;
    }
    void saved()
    {
        char rep[1024];
        const uint32_t n = fp_image(static_cast<uint8_t*>(img.getData()), (uint32_t) img.getSize());
        std::vector<uint8_t> o(200000);
        const uint32_t k = c.fm1ExportFor(static_cast<const uint8_t*>(img.getData()), n, o.data(), (uint32_t) o.size(), rep, sizeof rep);
        if (k && (k != n || std::memcmp(o.data(), img.getData(), n) != 0)) fp_save(o.data(), k);
    }
    void play(bool p) { if (p != (c.playing() != 0)) { c.button(LB_PLAY, 1); run(4); c.button(LB_PLAY, 0); run(4); } }
    void says(const std::vector<uint8_t>& v)
    {
        static uint8_t o[65536];
        bool was = M.playing;                                // (a hand that starts or stops it while this is answered is the one that counts: it was written over, 30 Dec 2026)
        play(was);
        const uint32_t t = mMs();                            // (its own clock goes on between two questions)
        run((int) juce::jlimit(0u, 400u, t - at)), at = t;
        ++heard;
        uint32_t n = c.fm1Says(v.data(), (uint32_t) v.size(), o, sizeof o);
        if (M.custom && v[3] == 7) {                         // (the byte after its pages' C5, bit 7 off; its data, seven at a time after their high bits, begins at the seventh)
            uint32_t m = 0;
            while (m < n && o[m] != 0xF7) ++m;
            const auto d = Fm1Link::dataOf(o, m + 1);
            size_t k = 0;
            Fm1Link::partsOf(d.data(), d.size(), &k);
            if (k + 1 < d.size() && d[k] == 0xC5) o[6 + (k + 1) / 7 * 8] &= (uint8_t) ~(1u << (k + 1) % 7);
        }
        if (odd && v[3] == 7) for (uint32_t i = 0; i + 5 < n; ++i) if (std::memcmp(o + i, "PUNCH", 5) == 0) o[i] = 'L';
        for (uint32_t i = 0, a = 0; i < n; ++i) if (o[i] == 0xF7) { mSend(o + a, i + 1 - a); a = i + 1; }
        run(8);
        M.playing.compare_exchange_strong(was, c.playing() != 0);
        if (v.size() > 5 && v[3] == 9 && v[5] == 3) { run(60); saved(); }
    }
} B;
static bool frameIs(const std::vector<uint8_t>& v, uint8_t cmd)   // (of the update's: 00 59 cmd, packed low bits first)
{
    return v.size() > 4 && v[0] == 0 && (v[1] | (v[2] & 3) << 7) == (0x59 << 1) && ((v[2] >> 2) | (v[3] & 7) << 5) == cmd;
}
static void saysId()
{
    std::vector<uint8_t> m { 0, 0x59, 0x11, 27, 0, 0 }, o { 0xF0 };
    uint32_t acc = 0, nb = 0, sum = 0;
    for (int i = 0; i < 27; ++i) m.push_back(i < M.id.length() ? (uint8_t) M.id[i] : 0), sum += m.back();
    m.push_back((uint8_t) ~sum);
    for (auto b : m) { acc |= (uint32_t) b << nb; nb += 8; while (nb >= 7) { o.push_back(acc & 0x7F); acc >>= 7; nb -= 7; } }
    if (nb) o.push_back(acc & 0x7F);
    o.push_back(0xF7);
    mSend(o.data(), (uint32_t) o.size());
}
static int mSend(const uint8_t* p, uint32_t n)
{
    if (! mUsb()) return -1;
    const int k = M.frames++;
    if (k == M.lost) return 0;
    std::vector<uint8_t> v(p + 1, p + n - 1);                // (what is between F0 and F7)
    if (k == M.bad) v[v.size() / 2] ^= 0x11;
    if (k == M.pulled) { M.plugged = false; return -1; }
    const juce::ScopedLock sl(M.c);
    if (M.heard) M.heard(v.data(), v.size());
    return 0;
}
static int mGet(uint8_t* dst, uint32_t max)
{
    std::vector<uint8_t> v;
    juce::String as;
    {
        const juce::ScopedLock sl(M.c);
        if (M.in.empty()) return 0;
        v = std::move(M.in.front());
        M.in.pop_front();
        as = M.id;
    }
    if (v.size() > max || M.deaf) return 0;
    if (as.isNotEmpty()) { if (frameIs(v, 0x11)) saysId(); if (! as.startsWith("FM-1_2623")) return 0; if (frameIs(v, 0x11)) return 0; }
    if (v.size() > 3 && v[0] == 0x7D && v[1] == 0x43 && v[2] == 0x48) { if (B.on && ! M.mute && ! fp_taking()) { static juce::Random when(3); static bool was = false; was = M.late > 0 && ! was && when.nextInt(6) == 0; if (was) juce::Thread::sleep(M.late); B.says(v); } return 0; }
    if (frameIs(v, 0x42)) ++M.reads;
    if (frameIs(v, 0x42) && ! M.playing && B.on) B.saved();  // (a stopped one saves before it is read)
    if (frameIs(v, 0x42) && ! M.playing && M.older) {        // (an older one too: each part its own length)
        juce::MemoryBlock i(200000);
        i.setSize(fp_image(static_cast<uint8_t*>(i.getData()), (uint32_t) i.getSize()));
        const auto o = shorter(i, M.keeps);
        if (o != i) fp_save(static_cast<const uint8_t*>(o.getData()), (uint32_t) o.getSize());
    }
    std::memcpy(dst, v.data(), v.size());
    return (int) v.size();
}
static void mIdle()
{
    static int turn = 0;
    if (++turn % 4 == 0) juce::Thread::sleep(1);
    std::function<void()> f;
    {
        const juce::ScopedLock sl(M.c);
        std::swap(f, M.act);
    }
    if (f) f();
}
static int mHand()                       // asked: the hand comes a moment later
{
    const double n = (double) mMs();
    if (n - M.asked > 5000.0) ++M.asks, M.answers = 0;
    M.asked = n;
    return ++M.answers < 40 ? 0 : M.press.load();
}
static int mPlaying() { return M.playing; }
static int mStop() { return M.over; }
static void machine()
{
    const fp_world_t w { mSend, mGet, mUsb, mMs, mIdle, mHand, mPlaying, mStop };
    while (! M.over) {
        juce::Thread::sleep(40);                             // (it starts)
        while (! M.over && ! M.back) juce::Thread::sleep(5);
        B.start();
        M.up = true;
        const int r = fp_run(&w);
        M.up = false;
        if (r != 1) break;
        const juce::ScopedLock sl(M.c);
        M.in.clear();
        ++M.boots;
    }
}
static void itself(std::function<void()> f)                  // something done on the FM-1 by its own hands
{
    juce::WaitableEvent e;
    {
        const juce::ScopedLock sl(M.c);
        M.act = [&] { f(); e.signal(); };
    }
    e.wait();
}

struct Wire : Fm1Cable
{
    bool there() override { return mUsb() != 0; }
    Opened open(Heard h) override
    {
        if (! there()) return Absent;
        if (M.taken) return Taken;
        { const juce::ScopedLock sl(M.c); M.heard = std::move(h), M.whose = this; }
        juce::Thread::sleep(5);                              // (a port takes its time: what the FM-1 still sends is heard meanwhile)
        return Open;
    }
    void close() override { const juce::ScopedLock sl(M.c); if (M.whose == this) M.heard = {}; }   // (another plugin's stays open)
    void send(const std::vector<uint8_t>& d) override
    {
        if (M.given++ == M.cut) M.plugged = false;           // (unplugged at that piece)
        if (there()) { const juce::ScopedLock sl(M.c); M.in.push_back(d); }
    }
};
} // namespace
