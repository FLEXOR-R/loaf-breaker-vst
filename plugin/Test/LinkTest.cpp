// lblink: the exchange with an FM-1 (Fm1Link, Fm1Desk), the processor's own, against a pretended one: the machine's transfer code itself (Fm1Pretend.c) on
// a thread of its own, its cable two queues, its hands and its bad luck this test's (28 Dec 2026). lblink FM1.bak: what that FM-1 holds. Time runs FAST
// times faster on both sides. lblink FM1.bak live: LIVE, a run of its own (each under 40 s). lblink FM1.bak pics DIR: the windows as they look during an exchange, as pictures there.
#include "Loop.h"
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include "../Source/Exchange.h"
#include "../Source/Fm1State.h"
#include "../Source/Fm1Ear.h"
#include "../Source/Fm1Live.h"
#include "Fm1Pretend.h"
#include <cstdio>
#include <cstring>
#include <deque>
#include <set>
#include <thread>

namespace {   // (28 Dec 2026: a check's own names stay its own. This Machine and the editor's were one name for two things: a Mac took the editor's end for both, and fell)

using P = LoafBreakerProcessor;
using D = Fm1Desk;
static constexpr double FAST = 8.0;
static int oks = 0, fails = 0;
static void told(bool ok, const juce::String& what) { if (ok) ++oks; else { ++fails; std::printf("FAIL: %s\n", what.toRawUTF8()); } }
#define check(ok, what) do { const bool ok_ = (ok); told(ok_, what); } while (0)   // (what is said, after what is done)
static double nowMs() { return juce::Time::getMillisecondCounterHiRes(); }
static void lap(const char* w) { static double t = nowMs(); if (juce::SystemStats::getEnvironmentVariable("LBLINK_LAPS", {}).isNotEmpty()) std::printf("%6.1f s  %s\n", (nowMs() - t) / 1000.0, w); }
template <class F> static void msg(F f)  // done on the message thread, as the window does
{
    juce::WaitableEvent e;
    juce::MessageManager::callAsync([&] { f(); e.signal(); });
    e.wait();
}

struct Machine
{
    juce::CriticalSection c;
    std::deque<std::vector<uint8_t>> in;                     // from the computer
    Fm1Cable::Heard heard;
    std::function<void()> act;                               // done by its own thread, when it does nothing else
    std::atomic<bool> up { false }, plugged { true }, taken { false }, back { true }, over { false }, playing { false }, pull { false };
    std::atomic<int> press { 1 }, boots { 0 }, asks { 0 }, frames { 0 }, lost { -1 }, bad { -1 }, pulled { -1 }, answers { 0 }, given { 0 }, cut { -1 }, reads { 0 };
    std::atomic<double> fast { FAST };
    std::thread t;
    double last = 0.0, clock = 0.0, asked = 0.0;
    std::atomic<bool> deaf { false }, mute { false };        // nothing answered at all; the Studio's questions alone not (a CUSTOM without it)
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
        play(M.playing);
        const uint32_t t = mMs();                            // (its own clock goes on between two questions)
        run((int) juce::jlimit(0u, 400u, t - at)), at = t;
        ++heard;
        uint32_t n = c.fm1Says(v.data(), (uint32_t) v.size(), o, sizeof o);
        if (odd && v[3] == 7) for (uint32_t i = 0; i + 5 < n; ++i) if (std::memcmp(o + i, "PUNCH", 5) == 0) o[i] = 'L';
        for (uint32_t i = 0, a = 0; i < n; ++i) if (o[i] == 0xF7) { mSend(o + a, i + 1 - a); a = i + 1; }
        run(8);
        M.playing = c.playing() != 0;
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
    if (v.size() > 3 && v[0] == 0x7D && v[1] == 0x43 && v[2] == 0x48) { if (B.on && ! M.mute && ! fp_taking()) B.says(v); return 0; }
    if (frameIs(v, 0x42)) ++M.reads;
    if (frameIs(v, 0x42) && ! M.playing && B.on) B.saved();  // (a stopped one saves before it is read)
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
        { const juce::ScopedLock sl(M.c); M.heard = std::move(h); }
        juce::Thread::sleep(5);                              // (a port takes its time: what the FM-1 still sends is heard meanwhile)
        return Open;
    }
    void close() override { const juce::ScopedLock sl(M.c); M.heard = {}; }
    void send(const std::vector<uint8_t>& d) override
    {
        if (M.given++ == M.cut) M.plugged = false;           // (unplugged at that piece)
        if (there()) { const juce::ScopedLock sl(M.c); M.in.push_back(d); }
    }
};

struct Daw                               // the DAW: the VST's own changes go through its blocks
{
    P& p;
    std::atomic<bool> stop { false };
    std::thread t;
    explicit Daw(P& pr) : p(pr)
    {
        p.prepareToPlay(48000.0, 256);
        t = std::thread([this] {
            juce::AudioBuffer<float> b(juce::jmax(2, p.getTotalNumOutputChannels()), 256);
            juce::MidiBuffer m;
            while (! stop) { b.clear(); m.clear(); p.processBlock(b, m); juce::Thread::sleep(4); }
        });
    }
    ~Daw() { stop = true; t.join(); }
};

using S = Fm1State;
struct Seen : juce::ChangeListener       // every state it went through
{
    P& p;
    std::set<S::At> at;
    explicit Seen(P& pr) : p(pr) { p.fm1State->addChangeListener(this); }
    ~Seen() override { p.fm1State->removeChangeListener(this); }
    void changeListenerCallback(juce::ChangeBroadcaster*) override { at.insert(p.fm1State->now().at); }
};
// LIVE: a thousand turns of the kick's knobs made here, each at once on the FM-1; then its kick, saved by itself, is the one here to the byte. And every way it
// can not start, or stop
template <class Holds, class Kick>
static void live(P& p, juce::String& text, Holds holds, Kick kick)
{
    using L = Fm1Live;
    L& v = *p.fm1Live;
    L::Now n;
    auto until = [&](std::function<bool()> f, double ms = 15000.0) {
        for (const double t = nowMs(); nowMs() - t < ms; juce::Thread::sleep(2)) { msg([&] { n = v.now(); }); if (f()) return true; }
        return false;
    };
    auto is = [&](L::At a, const char* word, const char* what) { const bool ok = until([&] { return n.at == a && n.word.contains(word); }); check(ok, juce::String(what) + ": " + n.word + " / " + n.text); return ok; };
    auto on = [&] { msg([&] { v.on(); }); };
    auto no = [&](const char* why, const char* what) { on(); check(until([&] { return n.at == L::At::Refused; }) && n.text.contains(why) && ! n.canKeep, juce::String(what) + ": " + n.word + " / " + n.text); };
    auto now = [&] { lb_model_t m {}; msg([&] { p.silent(false, [&](Core& c) { c.model(&m); }); }); return m.kslot - 1; };
    auto over = [&](std::function<void()> f) {
        M.asked = -1.0e9;
        msg(f);
        for (bool b = true; b; juce::Thread::sleep(3)) msg([&] { b = p.desk.busy() || p.link.busy(); text = p.desk.text; });
    };
    msg([&] { p.desk.getAll(); });
    until([&] { bool b = false; msg([&] { b = p.desk.busy() || p.link.busy() || ! p.fm1State->still(); }); return ! b; });
    const int k = now();

    // it doesn't start
    msg([&] { p.setController(true); });
    no("CONTROLLER is on", "with CONTROLLER");
    msg([&] { p.setController(false); });
    M.plugged = false;
    no("not found", "not plugged in");
    M.plugged = true, M.taken = true;
    no("taken by another program", "held by another program");
    M.taken = false, M.mute = true;
    no("doesn't take a knob", "a CUSTOM without the Studio");
    M.mute = false;
    { const juce::ScopedLock sl(M.c); M.id = "FM-1_2623020950"; }
    no("too old", "too old");
    { const juce::ScopedLock sl(M.c); M.id = ""; }
    B.odd = true;                                            // (a version with a page called otherwise)
    no("doesn't have the same knobs", "another version's knobs");
    B.odd = false;
    const auto other = kick(nullptr, (k + 1) % 20);
    msg([&] { p.putKicksVst({ other }, { (uint8_t) k }); });
    no("Send it first", "another kick here");
    check(n.sendFirst && n.kick == k, "which to send: " + juce::String(n.kick));
    D::Lists l;
    juce::WaitableEvent e;
    msg([&] { p.desk.prepare({ D::Way::SendKick, n.kick }, [&](const D::Lists& q) { l = q; e.signal(); }); });
    e.wait(20000);
    M.press = 1;
    over([&] { p.desk.go(l); });

    // a thousand turns, of every kind, on every page, as fast as the audio takes them
    on();
    if (! is(L::At::Same, "SAME ON THE FM-1", "sent, it starts")) return;
    check(! n.canKeep && ! n.canPutBack, "nothing turned, nothing to keep");
    std::vector<lb_xpart_t> x(128);
    auto lst = std::make_unique<lb_xlist_t>();
    msg([&] { p.silent(false, [&](Core& c) { x.resize((size_t) c.xParts(0, x.data(), (int) x.size())); }); });
    juce::Random r(7);
    int same = 0, parted = 0, rests = 0;
    const double t0 = nowMs();
    for (int i = 0; i < 1000;) {
        lb_xaddr_t a = x[(size_t) r.nextInt((int) x.size())].ad;
        if (a.a == 65) continue;   // (MAKE: it draws)
        const bool fx = a.a == 13 || a.a == 14;
        int q = r.nextInt(fx ? 6 : 4), d = r.nextInt(41) - 20;
        if (a.a == 64 && x[0].kname[q][0] == 'P') continue;  // (PRESET: another kick)
        if (fx) a.c = (uint8_t) r.nextInt(3);
        else if (a.a >= 89 && a.a <= 92) a.c = (uint8_t) r.nextInt(a.a == 89 ? 4 : 5);
        const int how = r.nextInt(5);
        if (how == 2 && q < 4) { bool ok = false; msg([&] { p.silent(false, [&](Core& c) { ok = c.xList(a, q, lst.get()) > 0 && lst->o.n > 0; }); }); if (! ok) continue; }
        msg([&] {
            if (how == 0 && q < 4) p.xStep(a, q, d / 4);
            else if (how == 1 && q < 4) p.xPut(a, q, (float) r.nextInt(101) / 100.0f);
            else if (how == 2 && q < 4) p.xPick(a, q, juce::String(lst->o.v[r.nextInt(lst->o.n)]), 0);
            else p.xTurn(a, q, q == 5 ? 1 : d);
        });
        if (++i % 100) { if (i % 3 == 0) juce::Thread::sleep(1); continue; }
        ++rests;                                             // (the hand rests: it says the same)
        juce::Thread::sleep(20);
        if (until([&] { return n.at == L::At::Same; })) ++same; else if (++parted > 2) break; else { std::printf("  %s\n", n.text.toRawUTF8()); }
    }
    check(same == rests && parted == 0, "a thousand turns: the same at each of " + juce::String(rests) + " rests: " + juce::String(same));
    if (juce::SystemStats::getEnvironmentVariable("LBLINK_LAPS", {}).isNotEmpty()) std::printf("         1000 turns in %.1f s, %d messages\n", (nowMs() - t0) / 1000.0, B.heard);
    check(n.canKeep && n.canPutBack, "to keep, or to put back");
    auto here = kick(nullptr, k);
    { bool ok = false; juce::MemoryBlock b { here.getSize() }; itself([&] { ok = B.c.kickRead(nullptr, 0, k, static_cast<uint8_t*>(b.getData())) != 0; }); check(ok && b == here, "the kick it plays is the one here, to the byte"); }
    msg([&] { v.keep(); });
    check(until([&] { return n.kept && n.at == L::At::Same; }) && ! n.canKeep, "kept: " + n.text);

    // UNDO and REDO, a hand on the FM-1's own knob
    auto turn = [&](int d) { msg([&] { p.xTurn({ 1, 80, 0, 0 }, 0, d); }); juce::Thread::sleep(20); is(L::At::Same, "SAME", "turned"); };
    auto there = [&] { lb_xknob_t q[4] {}; const lb_xaddr_t a { 1, 80, 0, 0 }; itself([&] { B.c.xRead(&a, 1, q); }); return juce::String(q[0].val); };
    auto val = [&] { lb_xknob_t q[4] {}; const lb_xaddr_t a { 1, 80, 0, 0 }; msg([&] { p.silent(false, [&](Core& c) { c.xRead(&a, 1, q); }); }); return juce::String(q[0].val); };
    turn(-60), turn(9);
    const auto v9 = val();
    juce::Thread::sleep(900), turn(-3);
    const auto v6 = val();
    msg([&] { p.history(P::HistUndo); });
    check(until([&] { return n.at == L::At::Same && val() == v9 && there() == v9; }) && v6 != v9, "UNDO follows: " + v6 + " " + val() + " " + there() + " / " + n.text);
    msg([&] { p.history(P::HistRedo); });
    check(until([&] { return n.at == L::At::Same && val() == v6 && there() == v6; }), "REDO too: " + val() + " " + there() + " / " + n.text);
    itself([&] { B.c.xTurn({ 1, 80, 0, 0 }, 0, 4, nullptr); });   // (a hand on the FM-1's own knob, then one here on that page)
    msg([&] { p.xTurn({ 1, 80, 0, 0 }, 0, 2); });
    juce::Thread::sleep(20);
    is(L::At::Same, "SAME", "turned there too: brought back");
    here = kick(nullptr, k);
    check(p.fm1State->now().at == Fm1State::At::Live || until([&] { return p.fm1State->now().at == Fm1State::At::Live; }), "the FM-1's own place says LIVE");
    bool taken = true;
    msg([&] { p.desk.read(); taken = p.desk.busy(); });
    check(! taken && p.link.where() == Fm1Link::Live, "no exchange in the middle of it");
    msg([&] { v.keep(); });
    until([&] { return n.kept; });
    msg([&] { v.off(); });
    is(L::At::Off, "LIVE IS OFF", "off");
    const auto after = holds();
    check(kick(&after, k) == here, "what it kept is the kick here, to the byte");

    on();
    is(L::At::Same, "SAME", "on again");
    // what no knob turned: said, then followed
    msg([&] { p.putKicksVst({ other }, { (uint8_t) k }); });
    check(until([&] { return n.at == L::At::Parted && n.canFollow; }) && n.text.contains("presets aren't live"), "another kick put here: " + n.word + " / " + n.text);
    msg([&] { v.follow(); });
    check(until([&] { return (n.at == L::At::Same || (n.at == L::At::Parted && n.sendFirst)) && ! n.canFollow; }, 20000.0), "made to follow, as far as knobs go: " + n.word + " / " + n.text);
    msg([&] { p.history(P::HistUndo); });
    is(L::At::Same, "SAME", "undone: the same again");
    juce::Thread::sleep(900);
    msg([&] { p.xTurn({ 1, 65, 0, 0 }, 0, 2); });            // (MAKE's BASE)
    check(until([&] { return n.at == L::At::Parted; }) && n.text.contains("MAKE"), "MAKE isn't live, and it is said: " + n.word + " / " + n.text);
    msg([&] { p.history(P::HistUndo); });
    is(L::At::Same, "SAME", "undone too");
    msg([&] { v.off(); });
    is(L::At::Off, "LIVE IS OFF", "off");
    over([&] { p.desk.getAll(); });

    // it goes away, in a turn, in the save; back as it was
    for (int at : { 3, 60 }) {
        on();
        is(L::At::Same, "SAME", "on again");
        M.given = 0, M.cut = at;
        for (int i = 0; i < 60 && M.plugged; ++i) { msg([&] { p.xTurn({ 1, 80, 0, 0 }, 0, i & 1 ? 3 : -3); }); juce::Thread::sleep(3); }
        is(L::At::Off, "LIVE STOPPED", "unplugged in the middle");
        check(n.text.contains("went away") && ! p.turnsWanted, "why: " + n.text);
        M.cut = -1;
        M.plugged = true;
        over([&] { p.desk.getAll(); });
    }
    on();
    is(L::At::Same, "SAME", "on again");
    juce::MemoryBlock had;
    msg([&] { had = *p.desk.image(); });
    msg([&] { p.xTurn({ 1, 80, 0, 0 }, 0, 6); });
    juce::Thread::sleep(20);
    is(L::At::Same, "SAME", "turned");
    M.press = 1, M.asked = -1.0e9;
    msg([&] { v.putBack(); });
    until([&] { return p.desk.busy(); });
    over([] {});
    const auto back = holds();
    check(kick(&back, k) == kick(&had, k), "put back as LIVE found it (" + text + ")");
    over([&] { p.desk.getAll(); });
    M.deaf = true;
    on();
    check(until([&] { return n.at == L::At::Refused; }), "it says nothing: refused: " + n.text);
    M.deaf = false;
    on();
    is(L::At::Same, "", "on");
    M.mute = true;
    msg([&] { p.xTurn({ 1, 80, 0, 0 }, 0, 2); });
    is(L::At::Off, "LIVE STOPPED", "it stops answering");
    check(n.text.contains("doesn't answer"), "why: " + n.text);
    M.mute = false;
}
template <class Done, class Holds, class Kick, class Same>
static void states(P& p, juce::String& text, Done done, Holds holds, const juce::MemoryBlock&, const juce::MemoryBlock& first, Kick kick, Same same)
{
    S& s = *p.fm1State;
    S::Now n;
    std::unique_ptr<Seen> seen;
    auto look = [&] { msg([&] { n = s.now(); }); };
    auto until = [&](std::function<bool()> f, double ms = 20000.0) {
        for (const double t = nowMs(); nowMs() - t < ms; juce::Thread::sleep(3)) { look(); if (f()) return true; }
        return false;
    };
    auto becomes = [&](S::At a, const char* word, const char* what) {
        const bool ok = until([&] { return n.at == a && n.word.contains(word); });
        check(ok, juce::String(what) + ": " + n.word + " / " + n.line);
        return ok;
    };
    auto plug = [&](bool on) { if (on) { M.plugged = true; return; } M.plugged = false; until([&] { return n.at == S::At::None; }); };
    auto act = [&] { S::Act a = S::Act::Nothing; msg([&] { a = s.act(); }); return a; };
    auto itsOwn = [&](const juce::MemoryBlock& i) { itself([&] { fp_new(); fp_save(static_cast<const uint8_t*>(i.getData()), (uint32_t) i.getSize()); B.start(); }); };
    const auto was = holds();
    msg([&] { s.load({}); p.windowOpen(true); seen = std::make_unique<Seen>(p); });

    M.plugged = false;
    becomes(S::At::None, "NOT PLUGGED", "nothing plugged in");
    check(n.act == S::Act::OpenBackup && act() == S::Act::OpenBackup, "a backup opened: the window's to do");
    M.reads = 0;
    M.taken = true, plug(true);
    becomes(S::At::Held, "ANOTHER PROGRAM", "held by another program");
    M.taken = false;
    becomes(S::At::There, "1.0.0", "let go: asked again by itself");
    check(n.edition == 1 && n.playing == 0 && n.act == S::Act::Compare, "which one, stopped, to compare");
    itself([&] { B.play(true); M.playing = true; });
    msg([&] { s.ask(); });
    check(until([&] { return n.playing == 1 && n.line.contains("playing"); }), "playing: known at a click: " + n.line);
    itself([&] { B.play(false); M.playing = false; });
    auto as = [&](const char* id) { plug(false); { const juce::ScopedLock sl(M.c); M.id = id; } plug(true); };
    as("FM-1_6010000"), becomes(S::At::Other, "NO LOAF BREAKER", "another firmware");
    check(n.act == S::Act::Install, "how to install it");
    as("FM-1_2623020950"), becomes(S::At::Old, "0.9.50", "too old");
    as("FM-1_2623"), becomes(S::At::Old, "TOO OLD", "one of the first");
    as("FM-1_2623021037"), becomes(S::At::There, "0.9.137", "the players' until 1.0.0");
    as("FM-1_2623031005"), becomes(S::At::There, "1.9.5", "one of the next");
    as("");
    M.deaf = true, plug(false), plug(true);
    becomes(S::At::Other, "DOESN'T ANSWER", "it says nothing");
    M.deaf = false;
    act();
    becomes(S::At::There, "1.0.0", "asked again, it answers");
    M.mute = true, plug(false), plug(true);
    check(until([&] { return n.at == S::At::There && ! n.asking && n.playing < 0; }), "a CUSTOM without the Studio: playing or not isn't said: " + n.line);
    M.mute = false;
    {
        int other = 0;
        plug(false);
        check(Fm1Port::take(&other), "nobody has the ports between two questions");
        plug(true);
        becomes(S::At::Held, "ANOTHER LOAF BREAKER", "another window of this program has it");
        Fm1Port::leave(&other);
        becomes(S::At::There, "1.0.0", "free again: seen by itself");
    }
    check(M.reads == 0, "never read by itself: " + juce::String(M.reads.load()));

    // read, sent, refused, restarted
    msg([&] { seen->at.clear(); });
    act();
    check(until([&] { return n.at == S::At::Both || n.at == S::At::Same; }) && seen->at.count(S::At::Reading), "read when asked: " + n.word + " / " + n.line);
    M.press = 0, M.asked = -1.0e9;
    msg([&] { p.desk.sendAll(); });
    becomes(S::At::Press, "PRESS SEL", "the question");
    check(n.seconds > 0 && n.seconds <= 60 && n.act == S::Act::How && act() == S::Act::How, "its seconds counted, how to answer: " + juce::String(n.seconds));
    M.press = 2;
    becomes(S::At::Failed, "HOME WAS PRESSED", "refused there");
    check(n.line.contains("HOME was pressed") && n.act == S::Act::Again, "why, and again: " + n.line);
    M.press = 1, M.asked = -1.0e9;
    act();
    becomes(S::At::Done, "SENT AND CHECKED", "sent again");
    check(seen->at.count(S::At::Sending) && seen->at.count(S::At::Restart), "sending and restarting were said");
    check(n.act == S::Act::PutBack, "what it had can be put back");
    M.asked = -1.0e9;
    check(act() == S::Act::PutBack, "what it will do is shown first");
    msg([&] { p.desk.putBack(); });
    check(until([&] { return ! p.desk.busy() && (n.at == S::At::Here || n.at == S::At::Done); }) && same(holds(), was).isEmpty(), "put back: " + n.word + " / " + same(holds(), was));
    itself([&] { B.play(true); M.playing = true; });
    msg([&] { p.desk.sendAll(); });
    becomes(S::At::Failed, "PLAYING", "a playing FM-1");
    check(n.act == S::Act::StopAndSend && M.playing, "stopped only when asked");
    M.asked = -1.0e9;
    act();
    becomes(S::At::Done, "SENT", "stopped, then sent");
    check(! M.playing, "it doesn't play any more");
    M.frames = 0, M.pulled = 40;
    msg([&] { p.desk.read(); });
    becomes(S::At::Failed, "WENT AWAY", "unplugged as it is read");
    check(n.act == S::Act::Nothing, "nothing to press without it");
    M.pulled = -1, M.plugged = true;
    check(until([&] { return n.at != S::At::Failed; }), "back again: " + n.word);

    // ----------------------------------------------------------------- what the last exchange left, in the project ---
    lap("what the last exchange left, in the project");
    auto one = [](const std::vector<S::Item>& v, int kind, int i) { return v.size() == 1 && v[0].kind == kind && v[0].i == i; };
    becomes(S::At::Same, "SAME AS HERE", "plugged in again after an exchange: what is known of it");
    check(n.act == S::Act::Compare && n.line.contains("since is known once it is read"), "and no more is said: " + n.line);
    const auto k2 = kick(&first, 1), k9 = kick(&first, 8);
    msg([&] { p.putKicksVst({ k2 }, { 3 }); });
    becomes(S::At::Here, "1 CHANGED HERE", "a kick changed here");
    check(one(n.here, 0, 3) && n.act == S::Act::SendThese && n.line.contains("K4 "), "which one: " + n.line);
    msg([&] { p.history(P::HistUndo); });
    becomes(S::At::Same, "SAME", "undone: the same again");
    msg([&] { p.putKicksVst({ k2 }, { 3 }); });
    becomes(S::At::Here, "1 CHANGED HERE", "changed again");
    juce::MemoryBlock i = holds();
    msg([&] { p.putKicksFm1(i, { k9 }, { 11 }); });
    itsOwn(i);
    msg([&] { p.desk.read(); });
    becomes(S::At::Both, "1 HERE, 1 THERE", "changed on both sides");
    check(one(n.here, 0, 3) && one(n.there, 0, 11) && n.act == S::Act::Compare && act() == S::Act::Compare, "which ones: " + n.line);
    msg([&] { p.history(P::HistUndo); });
    becomes(S::At::Moved, "1 CHANGED ON THE FM-1", "changed there only");
    check(one(n.there, 0, 11) && n.act == S::Act::Get, "what: " + n.line);
    msg([&] { p.putKicksVst({ p.kickRead(&i, 11) }, { 11 }); });   // (the same change made here)
    check(until([&] { return n.at == S::At::Same && n.here.empty() && n.there.empty(); }), "the same thing on both sides is no difference: " + n.word + " " + n.line);
    msg([&] { p.desk.getAll(); });
    check(until([&] { return n.at == S::At::Same && ! p.desk.busy() && s.still(); }), "everything got: " + n.word + " " + n.line);
    itself([&] { lb_xaddr_t a {}; a.kind = 1; a.a = 0; lb_xknob_t t {}; B.c.xTurn(a, 0, 5, &t); B.run(20); });
    msg([&] { s.ask(); });
    becomes(S::At::Moved, "CHANGED ON THE FM-1", "a knob turned on it, not saved");
    check(n.there.empty() && n.act == S::Act::Compare, "what is not known: " + n.line);
    M.reads = 0;
    msg([&] { p.desk.read(); });
    check(until([&] { return n.at == S::At::Moved && n.there.size() == 1; }), "read: " + n.word + " " + n.line);

    juce::MemoryBlock project, without;                      // the project shut and opened again
    until([&] { return s.still(); });
    const auto had = s.memories();
    msg([&] { p.getStateInformation(project); s.load({}); p.getStateInformation(without); });
    check(had.size() == 1 && project.getSize() > without.getSize() + 1000 && project.getSize() < without.getSize() + 20000,
          "the memory's place in a project: " + juce::String((int) (project.getSize() - without.getSize())) + " bytes");
    plug(false), plug(true);
    becomes(S::At::There, "1.0.0", "a project that knows nothing of it");
    msg([&] { p.setStateInformation(project.getData(), (int) project.getSize()); });
    check(until([&] { return n.at == S::At::Same || n.at == S::At::Moved; }) && s.memories().size() == 1 && s.memories()[0].when == had[0].when, "opened again, it is known: " + n.word + " " + n.line);
    { juce::MemoryBlock bad_(project); static_cast<char*>(bad_.getData())[bad_.getSize() - 40] ^= 0x55; msg([&] { p.setStateInformation(bad_.getData(), (int) bad_.getSize()); }); until([&] { return s.still(); }); }
    msg([&] { p.setStateInformation(project.getData(), (int) project.getSize()); });
    check(until([&] { return n.at == S::At::Same || n.at == S::At::Moved; }), "a project damaged there does nothing worse");

    // two FM-1s, one after the other
    const auto a1 = holds();
    juce::MemoryBlock a2 = first;
    msg([&] {
        std::vector<juce::MemoryBlock> v;
        std::vector<uint8_t> to;
        for (int j = 0; j < 14; ++j) v.push_back(p.kickRead(&a1, (j + 5) % 14)), to.push_back((uint8_t) j);
        p.putKicksFm1(a2, v, to);
    });
    msg([&] { p.desk.getAll(); });
    check(until([&] { return n.at == S::At::Same && ! p.desk.busy(); }), "the first one: " + n.word);
    plug(false), itsOwn(a2), plug(true);
    until([&] { return n.at != S::At::None && ! n.asking; });
    msg([&] { p.desk.read(); });
    check(until([&] { return n.at == S::At::Both && ! p.desk.busy() && s.still(); }) && n.word.contains("NOT THE SAME"), "the second one, never met: " + n.word + " " + n.line);
    M.press = 1, M.asked = -1.0e9;
    msg([&] { p.desk.sendAll(); });
    becomes(S::At::Done, "SENT", "sent to the second");
    check(until([&] { return s.memories().size() == 2; }), "a memory for each: " + juce::String((int) s.memories().size()));
    msg([&] { p.putKicksVst({ p.kickRead(&a2, 5) }, { 4 }); });
    becomes(S::At::Here, "1 CHANGED HERE", "against the second");
    plug(false), itsOwn(a1), plug(true);
    until([&] { return n.at != S::At::None && ! n.asking; });
    msg([&] { p.desk.read(); });
    check(until([&] { return ! p.desk.busy() && s.still() && n.at != S::At::Reading; }) && s.memories().size() == 2, "the first one again: its own memory: " + n.word + " " + n.line);
    check(done([&] { p.desk.getAll(); }), "for what follows (" + text + ")");

    // ---------------------------------------------------------------------------------- the shortest ways, one call each ---
    using W = D::Way;
    D::Lists l;
    auto prep = [&](D::Ask a) {
        juce::WaitableEvent e;
        msg([&] { p.desk.prepare(a, [&](const D::Lists& x) { l = x; e.signal(); }); });
        check(e.wait(20000), "the lists come");
        return l.ok;
    };
    auto all = [](const juce::StringArray& a) { return a.joinIntoString("; "); };
    auto go = [&](bool stopIt = false) { return done([&] { p.desk.go(l, stopIt); }); };
    auto put = [&](int from, int to) { msg([&] { p.putKicksVst({ p.kickRead(&first, from) }, { (uint8_t) to }); }); };
    M.press = 1;
    until([&] { return n.at == S::At::Same && s.still(); });
    juce::MemoryBlock b0 = holds();
    put(1, 2), put(6, 9);
    check(prep({ W::SendKick, 2, 4 }) && l.goes.size() == 1 && l.goes[0].startsWith("K5 ") && l.replaces.size() == 1 && l.replaces[0].startsWith("K5 ") && l.changed.isEmpty(),
          "one kick: " + l.what + " / " + all(l.goes) + " / " + all(l.replaces) + " / " + all(l.changed) + " / " + all(l.stays));
    check(holds() == b0, "shown: nothing has moved");
    msg([&] { p.desk.add({ 0, D::VST, 0, D::FM1, 19, {}, "K1", "", {} }); });
    check(go() && same(b0, holds()) == "K5", "sent, and only that: " + text + " / " + same(b0, holds()));
    check(p.desk.planned().size() == 1, "the manager's own plan is still there");
    check(prep({ W::SendKick, 2, 4 }) == false && l.what.contains("already"), "again: nothing to do (" + l.what + ")");
    msg([&] { p.desk.clear(); });
    check(until([&] { return n.at == S::At::Here && s.still(); }), "what else is not the same: " + n.line);
    check(prep({ W::SendChanged }) && l.goes.size() == (int) n.here.size(), "what changed: " + l.what + " / " + all(l.goes));
    check(go() && until([&] { return n.at == S::At::Done; }), "sent: " + text + " / " + n.word + " " + n.line);
    {                                                        // a pattern whose break the FM-1 hasn't, its own kick another's
        int br = -1;
        juce::String name;
        const auto list = p.breaks();
        msg([&] {
            juce::String rep;
            for (int i = 0; i < (int) list.size() && br < 0; ++i) {
                p.breakGo(i);
                juce::Thread::sleep(60);
                juce::MemoryBlock t;
                p.exportFm1(t, rep, &b0);
                if (rep.contains("->")) br = i, name = list[(size_t) i].name;
            }
        });
        check(br >= 0, "a break the FM-1 hasn't: " + name);
        prep({ W::SendAll });
        check(all(l.changed).contains(name.substring(0, 11)), "the whole: " + all(l.changed) + " / " + all(l.goes) + " / " + all(l.stays));
        msg([&] { p.hand("PATTERN", [&](Core& c) { return c.patOwn(5, 1, br + 1) != 0; }); });
        check(prep({ W::SendPattern, 5, 40 }) && l.changed.size() == 1 && l.changed[0].startsWith("P41: its break " + name.substring(0, 11)), "a pattern: " + all(l.goes) + " / " + all(l.changed) + " / " + all(l.stays));
        const auto b1 = holds();
        check(go() && same(b1, holds()) == "P41", "sent, and only that: " + same(b1, holds()));
        msg([&] { p.breakGo(0); });
    }
    check(prep({ W::PutBack }) && all(l.goes) == "P41", "back: " + l.what + " / " + all(l.goes) + " / " + all(l.replaces));
    const auto b2 = holds();
    check(go() && same(b2, holds()) == "P41", "put back: " + text);
    put(7, 12);
    prep({ W::SendKick, 12, 12 });
    juce::MemoryBlock b3 = holds();
    msg([&] { p.putKicksFm1(b3, { p.kickRead(&first, 3) }, { 12 }); });
    itsOwn(b3);
    const int asks = M.asks;
    check(! go() && text.contains("has changed since you looked: K13 is now") && M.asks == asks, "changed since the lists: nothing sent (" + text + ")");
    becomes(S::At::Failed, "LOOK FIRST", "and what to do");
    prep({ W::SendKick, 12, 12 });
    itself([&] { B.play(true); M.playing = true; });
    msg([&] { s.ask(); });
    until([&] { return n.playing == 1; });
    check(prep({ W::SendKick, 12, 12 }) && l.playing, "it plays: said before");
    check(! go() && text.contains("is playing") && M.playing, "and not stopped: " + text);
    M.cut = -1;
    check(go(true) && ! M.playing, "stopped when asked: " + text);
    put(8, 13);
    prep({ W::SendKick, 13, 13 });
    const auto b4 = holds();
    M.press = 2, M.asked = -1.0e9;
    check(! go() && holds() == b4, "refused: " + text);
    M.press = 1;
    check(done([&] { p.desk.again(false); }) && same(b4, holds()) == "K14", "the same once more: " + text);
    M.given = 0, M.cut = 30;
    put(9, 13);
    prep({ W::SendKick, 13, 13 });
    const auto b5 = holds();
    M.given = 0;
    check(! go() && text.contains("went away"), "unplugged: " + text);
    M.cut = -1, M.plugged = true;
    check(holds() == b5, "it has what it had");
    until([&] { return n.at != S::At::None && ! n.asking; });
    {                                                        // from it
        juce::MemoryBlock b6 = holds();
        msg([&] { p.desk.sendAll(); });
        until([&] { return ! p.desk.busy() && n.at == S::At::Done; });
        b6 = holds();
        msg([&] { p.putKicksFm1(b6, { p.kickRead(&first, 11), p.kickRead(&first, 12) }, { 1, 3 }); });
        itsOwn(b6);
        msg([&] { p.desk.read(); });
        until([&] { return n.at == S::At::Moved && s.still(); });
        check(prep({ W::GetChanged }) && l.goes.size() == 2 && l.replaces.size() == 2 && l.then.contains("UNDO"), "what changed there: " + all(l.goes) + " / " + all(l.replaces));
        check(go() && until([&] { return n.at == S::At::Same; }), "got: " + text + " " + n.word);
        put(1, 5);
        check(prep({ W::GetAll }) && l.goes.size() == 1 && l.replaces.size() == 1 && l.replaces[0].contains("K6 "), "all of it: " + all(l.goes) + " / " + all(l.replaces) + " / " + all(l.changed) + " / " + all(l.stays));
        const auto had6 = kick(nullptr, 5);
        check(go() && until([&] { return n.at == S::At::Same; }) && kick(nullptr, 5) != had6, "got: " + text);
        msg([&] { p.history(P::HistUndo); });
        check(until([&] { return n.at == S::At::Here; }) && kick(nullptr, 5) == had6, "undone");
    }

    // ------------------------------------------------------------------------------------------- side by side ---
    D::Sides t;
    auto sides = [&](bool readIt) {
        juce::WaitableEvent e;
        msg([&] { p.desk.sides(readIt, [&](const D::Sides& x) { t = x; e.signal(); }); });
        check(e.wait(20000), "the two sides come");
        return ! t.rows.empty();
    };
    auto apart = [&] { juce::StringArray a; for (auto& r : t.rows) if (r.apart) a.add(r.name + (r.side == D::ToFm1 ? " >" : r.side == D::ToHere ? " <" : " =")); return a.joinIntoString(", "); };
    auto row = [&](int kind, int i) -> D::Row& { for (auto& r : t.rows) if (r.kind == kind && r.i == i) return r; jassertfalse; return t.rows[0]; };
    msg([&] { p.desk.sendAll(); });
    until([&] { return ! p.desk.busy() && n.at == S::At::Done; });
    check(sides(false) && t.rows.size() == 20 + 64 + LB_PIECES && apart().isEmpty() && t.when.isNotEmpty() && t.asOf.isEmpty(), "the same: " + apart() + t.why);
    {
        juce::MemoryBlock b7 = holds();
        put(3, 7), put(4, 8);
        msg([&] {
            const auto pat = p.patRead(&first, 0);
            p.hand("TEMPO", [&](Core& c) { c.tempo(7); return true; });
            p.hand("PATTERN", [&](Core& c) { return c.patPut(9, static_cast<const uint8_t*>(pat.getData())) != 0; });
        });
        msg([&] { p.putKicksFm1(b7, { p.kickRead(&first, 14), p.kickRead(&first, 12) }, { 1, 8 }); });
        itsOwn(b7);
        itself([&] { lb_xaddr_t a {}; a.kind = 3; a.a = 2; a.b = 6; lb_xknob_t k {}; B.c.xTurn(a, 0, 5, &k); B.run(20); });   // (its ECHO: the mix)
        itself([&] { B.saved(); });
        until([&] { return n.at != S::At::None && ! n.asking; });
        check(sides(true), "read, side by side " + t.why);
        check(apart() == "K2 <, K8 >, K9 =, P10 >, TEMPO AND SETTINGS >, MIX AND EFFECTS <", "each on its side: " + apart());
        check(row(0, 8).here != row(0, 8).there && row(0, 8).last.isNotEmpty(), "K9: " + row(0, 8).here + " / " + row(0, 8).last + " / " + row(0, 8).there);
        check(row(1, 9).here.contains("HIT") && row(1, 9).there == "EMPTY", "P10: " + row(1, 9).here + " / " + row(1, 9).last + " / " + row(1, 9).there);
        row(0, 8).side = D::ToFm1;
        msg([&] { l = p.desk.chosen(t); });
        check(l.ok && l.goes.size() == 6 && l.replaces.size() == 5 && l.button == "DO IT", "both ways: " + l.what + " / " + all(l.goes) + " / " + all(l.replaces) + " / " + all(l.changed) + " / " + all(l.stays));
        check(go() && until([&] { return n.at == S::At::Done || n.at == S::At::Same; }), "done: " + text);
        check(sides(false) && apart().isEmpty(), "and then the same: " + apart());
        check(p.kickRead(nullptr, 1) == p.kickRead(&first, 14) && p.kickRead(nullptr, 7) == p.kickRead(&first, 3), "K2 from there, K8 from here");
        msg([&] { p.history(P::HistUndo); });
        check(until([&] { return n.at == S::At::Here && s.still(); }) && sides(false) && apart() == "K2 >, MIX AND EFFECTS >", "undone, in one: " + n.word + " " + n.line + " / " + (sides(false), apart()));
        for (int i = 0; i < 2; ++i) {                        // heard: a kick, a pattern
            p.hearOver({});
            msg([&] { p.desk.hear(t, row(i, i ? 9 : 1), D::Of::There); });
            check(until([&] { return p.hearing(); }), i ? "a pattern heard" : "a kick heard");
        }
        msg([&] { p.history(P::HistRedo); });
        until([&] { return s.still(); });
    }
    msg([&] { seen.reset(); p.windowOpen(false); });
}

// AS ON THE FM-1: a project of its own, the core that plays driven here: what is heard compared with what it gave, to the frame
static void ears()
{
    using E = Fm1Ear;
    std::unique_ptr<P> q;
    msg([&] { q = std::make_unique<P>(); });
    E& e = *q->fm1Ear;
    std::vector<uint8_t> f;
    auto place = [&](int brk) { q->breakGo(brk); juce::Thread::sleep(120); q->silent(true, [&](Core& c) { c.save(); f.resize(c.flashSize()); c.flashGet(f.data(), (uint32_t) f.size()); }); };
    q->hand("KICKS", [](Core& c) { for (int i = 0; i < 64; i += 4) if (i != 28) c.step(1, 0, i, 0, 0); return true; });
    place(60);
    Core k;
    juce::String err;
    const auto& bank = Core::bankFile();
    check(k.load(err), "a core to play beside it");
    k.flashSet(f.data(), (uint32_t) f.size());
    k.bank(static_cast<const uint8_t*>(bank.getData()), (uint32_t) bank.getSize());
    k.roles(1), k.init(2500), k.master(1023), k.sync(1);
    uint64_t at = 0, msDone = 0;
    std::vector<float> own, out, ks, es;                     // left alone: before, after; the KICK's stem: before, after
    float lr[2 * 64], st[3 * 64];
    auto play = [&](double seconds, std::function<bool()> until, bool bounce = false) {
        own.clear(), out.clear(), ks.clear(), es.clear();
        for (uint64_t end = at + (uint64_t) (seconds * 44100.0); at < end && ! (until && until());) {
            const uint64_t due = (msDone + 1) * 441u / 10u;
            if (at >= due) { k.ms(0); if (++msDone % 4 == 0) juce::Thread::sleep(1); continue; }
            const int m = (int) std::min<uint64_t>(64, due - at);
            k.audioEx(lr, st, (uint32_t) m);
            for (int i = 0; i < m; ++i) own.push_back(lr[2 * i]), ks.push_back(st[3 * i]);
            e.mix(k, lr, st, m, at, bounce);
            for (int i = 0; i < m; ++i) out.push_back(lr[2 * i]), es.push_back(st[3 * i]);
            at += (uint64_t) m;
        }
        return ! until || until();
    };
    auto button = [&] { k.button(LB_PLAY, 1), k.ms(0), k.button(LB_PLAY, 0), k.ms(0); };
    auto now = [&] { E::Now n; msg([&] { n = e.now(); }); return n; };
    auto comes = [&](E::At a, double seconds = 30.0) { int n = 0; bool is = false; return play(seconds, [&] { if (! is && ++n % 64 == 0) is = now().at == a; return is; }); };
    auto off = [&](const std::vector<float>& a, const std::vector<float>& b, int lag) {   // (what is left of b once a, `lag` frames later, is taken from it, against b)
        double d = 0.0, w = 0.0;
        for (size_t i = 64; i + 64 < b.size(); ++i) { const double u = a[(size_t) ((int) i + lag)], v = b[i]; d += (u - v) * (u - v), w += v * v; }
        return w > 0.0 ? d / w : 1.0;
    };
    play(0.2, {});
    check(own == out && now().at == E::At::Off && ! e.made(), "not asked for: nothing touched, no core made");
    msg([&] { e.on(); });
    check(now().at == E::At::Making, "asked for: being made (" + now().text + ")");
    check(comes(E::At::Ready), "stopped: ready for PLAY (" + now().text + ")");
    check(now().replaced.size() == 1 && now().replaced[0].contains("isn't on the FM-1: "), "what isn't the same there: " + now().replaced.joinIntoString("; "));
    button();
    check(comes(E::At::Heard, 2.0), "PLAY: heard (" + now().text + ")");
    play(1.5, {});
    const double kick = off(ks, es, 0), beside = juce::jmin(off(ks, es, 8), off(ks, es, -8)), all = off(own, out, 0);
    check(kick < 1.0e-3 && kick < beside * 0.1, "in step to the frame: its kick is this one's (" + juce::String(kick, 7) + " apart; 8 frames aside " + juce::String(beside, 5) + ")");
    check(all > 0.01, "and its break isn't: the FM-1's own plays (" + juce::String(all, 4) + ")");
    msg([&] { e.off(); });
    play(0.05, {});
    check(own != out && now().at == E::At::Leaving, "off: until the loop's end (" + now().text + ")");
    check(comes(E::At::Off, 8.0), "back at the loop's end");
    play(0.3, {});
    check(own == out && e.made(), "the plugin's own again, that core kept a while");
    msg([&] { e.on(); });
    check(comes(E::At::Heard), "asked again as it plays: from a loop's end");
    play(1.5, {});
    check(off(ks, es, 0) < 1.0e-3, "and in step (" + juce::String(off(ks, es, 0), 7) + ")");
    k.tempo(7);
    check(play(20.0, [&] { return own.size() > 4410 && std::equal(own.end() - 4096, own.end(), out.end() - 4096); }), "another tempo: never heard out of step");
    q->hand("TEMPO", [](Core& c) { c.tempo(7); return true; });
    check(comes(E::At::Heard, 60.0), "made again at that tempo (" + now().text + ")");
    play(1.5, {});
    check(off(ks, es, 0) < juce::jmin(off(ks, es, 8), off(ks, es, -8)) * 0.3, "in step again (" + juce::String(off(ks, es, 0), 7) + ")");
    button();
    play(0.3, {});
    check(std::equal(own.end() - 4096, own.end(), out.end() - 4096), "stopped: the plugin's own");
    check(comes(E::At::Ready), "ready for the next PLAY");
    button();
    check(comes(E::At::Heard, 3.0), "heard again");
    play(0.2, {}, true);
    check(std::equal(own.end() - 4096, own.end(), out.end() - 4096), "a bounce: never in it");
    E::keepMs = 60.0;
    msg([&] { e.off(); });
    check(play(20.0, [&] { return ! e.made(); }), "off for a while: its core is gone");
    E::keepMs = 60000.0;
    msg([&] { e.on(std::make_shared<const juce::MemoryBlock>("nothing", 7), {}); });
    check(comes(E::At::Failed), "not a save: told (" + now().text + ")");
    msg([&] { q.reset(); });
}

static int run(const char* bakPath, const char* keep, const char* picsTo)
{
    const auto home = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("lblink-" + juce::String::toHexString(juce::Random::getSystemRandom().nextInt()));
    home.createDirectory();
    D::homeAt = home;
    Fm1Link::patience = 1.0 / FAST;
    juce::MemoryBlock bak;
    if (! juce::File(bakPath).loadFileAsData(bak)) { std::printf("no %s\n", bakPath); return 2; }
    std::unique_ptr<P> pp;
    msg([&] { pp = std::make_unique<P>(); });
    P& p = *pp;
    msg([&] { p.link.use(std::make_unique<Wire>()); });
    auto daw = std::make_unique<Daw>(p);
    fp_new();
    check(fp_save(static_cast<const uint8_t*>(bak.getData()), (uint32_t) bak.getSize()) == 0, "the FM-1 has its save");
    M.t = std::thread(machine);

    juce::String text;
    bool failed = false;
    int percent = 0, most = 0;
    auto done = [&](std::function<void()> f, double ms = 60000.0) {   // asked of the desk, and over: what it said
        const double t0 = nowMs();
        most = 0;
        M.asked = -1.0e9;
        msg(f);
        for (bool on = true; on && nowMs() - t0 < ms;) {
            juce::Thread::sleep(4);
            msg([&] { on = p.desk.busy(); percent = p.desk.percent; most = juce::jmax(most, percent); });
        }
        msg([&] { text = p.desk.text; failed = p.desk.failed; check(! p.desk.busy(), "it ends: " + text); });
        return ! failed;
    };
    auto settled = [&] { for (double t = nowMs(); ! mUsb() && nowMs() - t < 4000.0;) juce::Thread::sleep(2); };
    auto holds = [&] {                                       // what the FM-1 has now, read by a link of nobody's plan
        settled();
        juce::MemoryBlock b;
        juce::WaitableEvent e;
        msg([&] { p.link.fetch({}, [&](bool ok, const juce::String&, const juce::MemoryBlock& i) { if (ok) b = i; e.signal(); }); });
        e.wait(20000);
        if (b.isEmpty()) std::printf("(the FM-1 could not be read)\n");
        return b;
    };
    auto same = [&](const juce::MemoryBlock& a, const juce::MemoryBlock& b) { juce::String s; msg([&] { s = p.desk.differs(a, b); }); return s; };
    auto kick = [&](const juce::MemoryBlock* i, int k) { juce::MemoryBlock b; msg([&] { b = p.kickRead(i, k); }); return b; };
    auto said = [&](const char* what) { return text.contains(what); };
    auto copies = [&] { return D::copies().size(); };

    if (keep != nullptr && juce::String(keep) == "pics") {
        const auto dir = juce::File::getCurrentWorkingDirectory().getChildFile(picsTo);
        dir.createDirectory();
        std::unique_ptr<juce::AudioProcessorEditor> w;
        std::unique_ptr<ExchangeView> v;
        auto shot = [&](const char* n, juce::Component* c) {
            juce::Thread::sleep(250);
            msg([&] {
                juce::FileOutputStream o(dir.getChildFile(n).withFileExtension("png"));
                o.setPosition(0), o.truncate();
                juce::PNGImageFormat().writeImageToStream(c->createComponentSnapshot(c->getLocalBounds(), false), o);
            });
        };
        auto when = [&](Fm1Link::Phase ph) { for (const double t = nowMs(); p.link.where() != ph && nowMs() - t < 8000.0;) juce::Thread::sleep(1); };
        auto over = [&] { for (bool on = true; on;) { juce::Thread::sleep(4); msg([&] { on = p.desk.busy(); }); } };
        msg([&] { w.reset(p.createEditor()); w->addToDesktop(0); w->setVisible(true); });
        juce::Thread::sleep(1500);
        M.fast = 1.0, M.press = 0, M.asked = -1.0e9;
        msg([&] { p.desk.sendAll(); });
        when(Fm1Link::Sending), shot("1_sending", w.get());
        when(Fm1Link::Asking), shot("2_question", w.get());
        msg([&] { dynamic_cast<LoafBreakerEditor&>(*w).setXMode(true); });
        shot("3_question_x", w.get());
        M.press = 2, over(), shot("4_refused_x", w.get());
        msg([&] {
            p.desk.add({ 0, D::VST, 2, D::FM1, 4, {}, "KICK 3", "KICK 5", {} });
            p.desk.add({ 0, D::FM1, 6, D::VST, 8, {}, "KICK 7", "KICK 9", {} });
            v = std::make_unique<ExchangeView>(p);
            v->addToDesktop(0), v->setVisible(true);
            M.asked = -1.0e9;
            p.desk.apply();
        });
        over(), shot("5_manager_refused", v.get());
        M.press = 0, M.asked = -1.0e9;
        msg([&] { p.desk.apply(); });
        when(Fm1Link::Asking), shot("6_manager_question", v.get());
        M.press = 1, over(), shot("7_manager_done", v.get()), shot("8_done_x", w.get());
        msg([&] { v.reset(), w.reset(); });
        daw.reset();
        msg([&] { pp.reset(); });
        M.over = true;
        M.t.join();
        home.deleteRecursively();
        return 0;
    }

    auto shut = [&] { daw.reset(); msg([&] { pp.reset(); }); M.over = true; M.t.join(); home.deleteRecursively(); std::printf("%d ok, %d FAIL\n", oks, fails); return fails ? 1 : 0; };
    if (keep != nullptr && juce::String(keep) == "live") { settled(); lap("live"); live(p, text, holds, kick); return shut(); }

    // ------------------------------------------------------------------------------------------------- reading ---
    lap("reading");
    juce::Thread::sleep(200);
    settled();
    check(done([&] { p.desk.read(); }), "read: " + text);
    const juce::MemoryBlock first = p.desk.have() ? *p.desk.image() : juce::MemoryBlock();
    check(first.getSize() > 20000 && ! p.desk.fromFile(), "an FM-1 read whole");
    check(most > 50, "its progress told");
    check(copies() == 1, "a dated copy of it is kept");
    { juce::MemoryBlock b; D::copies()[0].loadFileAsData(b); check(b == first, "the copy is what was read"); }
    check(done([&] { p.desk.read(); }) && copies() == 1, "read again, the same: no second copy");
    M.frames = 0, M.lost = 20;
    check(! done([&] { p.desk.read(); }) && said("lost"), "a piece lost: told (" + text + ")");
    for (int was = -1, i = 0; i < 100 && was != M.frames; i++) was = M.frames, juce::Thread::sleep(60);   // (what was still on its way: the next frame counted is the next reading's)
    M.frames = 0, M.lost = -1, M.bad = 33;
    check(! done([&] { p.desk.read(); }) && (said("lost") || said("damaged")), "a piece damaged: told (" + text + ")");
    M.bad = -1;
    M.taken = true;
    check(! done([&] { p.desk.read(); }) && said("taken by another"), "its port taken: told (" + text + ")");
    M.taken = false, M.plugged = false;
    check(! done([&] { p.desk.read(); }) && said("not found"), "not plugged in: told (" + text + ")");
    M.plugged = true;
    M.frames = 0, M.pulled = 40;
    check(! done([&] { p.desk.read(); }) && said("went away"), "unplugged as it is read: told (" + text + ")");
    M.pulled = -1, M.plugged = true;
    check(! done([&] { p.desk.read(); p.desk.sendAll(); check(p.desk.text.startsWith("One transfer"), "a second one: told, not dropped"); p.desk.cancel(); }) && text == "Stopped.", "given up as it is read (" + text + ")");
    check(p.desk.have() && *p.desk.image() == first, "all of it: what was read before is still there");

    for (int k = 5; k <= 45; k += 20) {                      // (the FM-1 still sends the end of the one given up)
        settled();
        std::thread hand([&] { while (M.frames < k) juce::Thread::sleep(1); msg([&] { p.desk.cancel(); }); });
        M.frames = 0;
        check(! done([&] { p.desk.read(); }) && text == "Stopped.", "given up in the middle (" + text + ")");
        hand.join();
        check(done([&] { p.desk.read(); }) && *p.desk.image() == first, "and read again at once: " + text);
    }

    // ------------------------------------------------------------------------------------------------- sending ---
    lap("sending");
    settled();
    const auto was = holds();
    M.press = 2;
    check(! done([&] { p.desk.sendAll(); }) && said("HOME was pressed"), "refused on the FM-1: told (" + text + ")");
    check(holds() == was && M.boots == 0, "refused: the FM-1 is as it was, to the byte");
    M.press = 0;
    {
        std::thread hurry([&] { while (M.asks < 2) juce::Thread::sleep(2); M.fast = 60.0; });   // (nobody for a minute)
        check(! done([&] { p.desk.sendAll(); }) && said("Nobody pressed SEL"), "nobody there: told (" + text + ")");
        hurry.join();
        M.fast = FAST;
    }
    check(holds() == was, "nobody there: the FM-1 is as it was");
    M.playing = true;
    check(! done([&] { p.desk.sendAll(); }) && said("is playing"), "the FM-1 playing: told (" + text + ")");
    M.playing = false;
    check(holds() == was, "playing: the FM-1 is as it was");
    auto cutAt = [&](int k) {
        M.given = 0, M.cut = k;                              // (pieces 0 to 2 who it is, 3 the reading's request, 4 the sending's)
        check(! done([&] { p.desk.sendAll(); }) && said("went away: nothing changed"), "unplugged as it is sent: told (" + text + ")");
        M.cut = -1, M.plugged = true;
        const double t = nowMs();
        const bool as = holds() == was;
        check(as, "unplugged as it is sent: the FM-1 is as it was");
        check(nowMs() - t < 12000.0 / FAST + 500.0, "and answers again soon: " + juce::String(nowMs() - t, 0) + " ms here");
    };
    cutAt(6), cutAt(28), cutAt(63);
    {
        std::thread hand([&] { while (p.link.where() != Fm1Link::Sending) juce::Thread::sleep(1); while (M.given < 30) juce::Thread::sleep(1); msg([&] { p.desk.cancel(); }); });
        M.given = 0;
        check(! done([&] { p.desk.sendAll(); }) && said("Stopped: nothing changed"), "given up as it is sent (" + text + ")");
        hand.join();
    }
    { const double t = nowMs(); check(holds() == was, "given up as it is sent: the FM-1 is as it was"); check(nowMs() - t < 1500.0, "and answers at once"); }
    M.press = 1;
    fp_lose(1);
    check(! done([&] { p.desk.sendAll(); }) && said("it has what it had"), "the power gone as it writes: told (" + text + ")");
    fp_lose(0);
    check(same(holds(), was).isEmpty(), "the power gone: the FM-1 has what it had");
    M.boots = 0;
    check(done([&] { p.desk.sendAll(); }) && said("read back and checked"), "sent whole: told once it is seen (" + text + ")");
    check(M.boots == 1, "it restarted once");
    juce::MemoryBlock want;
    { juce::String rep; msg([&] { p.exportFm1(want, rep, p.desk.image().get()); }); }
    check(same(holds(), want).isEmpty() && same(holds(), was).isNotEmpty(), "the FM-1 has all the VST has: " + same(holds(), want));
    const int asks = M.asks;
    check(done([&] { p.desk.sendAll(); }) && said("already") && M.asks == asks && M.boots == 1, "sent again: nothing to do, nothing asked (" + text + ")");
    {
        std::thread hand([&] { while (p.link.where() != Fm1Link::Asking) juce::Thread::sleep(1); M.back = false; Fm1Link::patience = 1.0 / 60.0; });   // (a minute of waiting)
        juce::MemoryBlock old;
        D::copies().getLast().loadFileAsData(old);
        check(old == first, "the first copy is still there");
        check(! done([&] { p.desk.sendFile(D::copies().getLast()); }) && said("not come back"), "gone after SEL and never back: told (" + text + ")");
        hand.join();
        Fm1Link::patience = 1.0 / FAST;
        M.back = true;
    }
    settled();
    check(same(holds(), first).isEmpty(), "what it had is put back: " + same(holds(), first));
    check(done([&] { p.desk.sendFile(D::copies().getLast()); }) && said("already"), "put back again: nothing to do (" + text + ")");

    // ------------------------------------------------------------------------------------------------ the plan ---
    lap("the plan");
    check(done([&] { p.desk.read(); }), "read before the plan");
    const auto vk3 = kick(nullptr, 2), vk7 = kick(nullptr, 6), fk5 = kick(&first, 4), fk2 = kick(&first, 1);
    check(vk3.getSize() > 0 && vk3 != fk5 && vk7 != fk2, "two kicks to cross");
    const auto lib = D::kicks();
    lib.createDirectory();
    const auto kept = lib.getChildFile("KEPT.lbkick");
    kept.replaceWithData(fk2.getData(), fk2.getSize());
    msg([&] {
        p.desk.add({ 0, D::VST, 2, D::FM1, 4, {}, "VST K3", "", {} });
        p.desk.add({ 0, D::FM1, 4, D::VST, 2, {}, "FM-1 K5", "", {} });
        p.desk.add({ 1, D::FM1, 3, D::VST, 8, {}, "FM-1 P4", "", {} });
        p.desk.add({ 0, D::FM1, 4, D::LIB, -1, {}, "FROM THE FM-1", "", {} });
        p.desk.add({ 0, D::LIB, 0, D::VST, 6, kept, "KEPT", "", {} });
        p.desk.add({ 0, D::LIB, 0, D::FM1, 9, kept, "KEPT", "", {} });
        p.desk.add({ 0, D::VST, 6, D::FM1, 9, {}, "VST K7", "", {} });   // (in the stead of the one before)
        p.desk.add({ 0, D::LIB, 0, D::FM1, 10, kept, "KEPT", "", {} });
        p.desk.libTo = lib;
    });
    check(p.desk.planned().size() == 7, "a place planned twice: the last one");
    const auto before = holds();
    M.press = 2;
    check(! done([&] { p.desk.apply(); }) && said("still there") && p.desk.planned().size() == 7, "the plan refused: kept whole (" + text + ")");
    check(holds() == before && kick(nullptr, 2) == vk3 && ! lib.getChildFile("FROM THE FM-1.lbkick").exists(), "refused: nothing changed on any side");
    itself([&] {                                             // (somebody made another kick on it, where the plan writes one)
        juce::MemoryBlock i = before;
        msg([&] { p.putKicksFm1(i, { fk2 }, { 4 }); });
        fp_save(static_cast<const uint8_t*>(i.getData()), (uint32_t) i.getSize());
        B.start();
    });
    M.press = 1;
    check(! done([&] { p.desk.apply(); }) && said("K5 is now") && p.desk.planned().size() == 7, "changed since: stopped, told (" + text + ")");
    M.boots = 0;
    check(done([&] { p.desk.apply(); }) && M.boots == 1 && p.desk.planned().empty(), "applied (" + text + ")");
    juce::Thread::sleep(300);
    const auto after = holds();
    auto like = [&](const juce::MemoryBlock& blob, const juce::MemoryBlock& i, int k) {   // (the kick at k is this one: put there, nothing would change)
        juce::MemoryBlock o = i;
        bool ok = false;
        msg([&] { ok = p.putKicksFm1(o, { blob }, { (uint8_t) k }); });
        return ok && same(o, i).isEmpty();
    };
    check(like(vk3, after, 4), "crossed: the FM-1's K5 is the VST's old K3");
    check(like(vk7, after, 9) && like(fk2, after, 10), "the FM-1's K10 the VST's, its K11 the library's");
    check(kick(nullptr, 2) == fk5, "crossed: the VST's K3 is the FM-1's old K5, as it was picked");
    check(kick(nullptr, 6) == fk2, "the VST's K7 is the library's");
    { juce::MemoryBlock b; lib.getChildFile("FROM THE FM-1.lbkick").loadFileAsData(b); check(b == fk5, "the library has the FM-1's K5, as it was picked"); }
    { const auto d = same(after, before); check(d == "K5, K10, K11", "nothing else moved on the FM-1: " + d); }

    // ------------------------------------------------------------------------------------ a .bak in its place ---
    lap("a .bak in its place");
    const auto file = home.getChildFile("mine.bak"), to = home.getChildFile("new.bak");
    file.replaceWithData(first.getData(), first.getSize());
    msg([&] { p.desk.add({ 0, D::VST, 0, D::FM1, 0, {}, "VST K1", "", {} }); check(p.desk.open(file) && p.desk.fromFile() && p.desk.planned().empty(), "a .bak open: another machine's plan is not for it"); });
    const auto vk1 = kick(nullptr, 0);
    msg([&] { p.desk.add({ 0, D::VST, 0, D::FM1, 0, {}, "VST K1", "", {} }); check(p.desk.toBak(), "its file is asked for"); });
    check(! done([&] { p.desk.apply(); }) && p.desk.planned().size() == 1, "no file given: the plan kept (" + text + ")");
    M.boots = 0;
    check(done([&] { p.desk.apply(to); }) && M.boots == 0, "the .bak written (" + text + ")");
    { juce::MemoryBlock b; to.loadFileAsData(b); check(like(vk1, b, 0) && same(b, first) == "K1", "the .bak: K1 changed, the rest as it was"); }
    msg([&] { check(! p.desk.open(kept) && p.desk.text.contains("not a LOAF BREAKER backup"), "not a backup: told"); });

    // ----------------------------------------------------------------------------------------- everything back ---
    lap("everything back");
    check(done([&] { p.desk.getAll(); }) && said("in the VST"), "the FM-1 whole into the VST (" + text + ")");
    juce::Thread::sleep(300);
    { juce::MemoryBlock b; juce::String rep; msg([&] { p.exportFm1(b, rep, p.desk.image().get()); }); check(same(b, holds()).isEmpty(), "the VST is the FM-1: " + same(b, holds())); if (keep) { home.getSiblingFile(keep).withFileExtension("a").replaceWithData(b.getData(), b.getSize()); const auto h = holds(); home.getSiblingFile(keep).withFileExtension("b").replaceWithData(h.getData(), h.getSize()); } }
    msg([&] { p.desk.getFile(file); check(! p.desk.failed, "a .bak into the VST: " + p.desk.text); });
    check(copies() >= 4, "every state it had is kept: " + juce::String(copies()));

    // ----------------------------------------------------------------------------------- the state, always known ---
    lap("the state, always known");
    states(p, text, done, holds, bak, first, kick, same);

    lap("as on the FM-1");
    ears();

    // -------------------------------------------------------------------------- the VST shut in the middle of it ---
    lap("the VST shut in the middle of it");
    msg([&] { p.desk.read(); });
    juce::Thread::sleep(30);
    const double t0 = nowMs();
    daw.reset();
    msg([&] { pp.reset(); });
    check(nowMs() - t0 < 1500.0, "shut in the middle of a reading: at once");
    M.over = true;
    M.t.join();
    home.deleteRecursively();
    std::printf("%d ok, %d FAIL\n", oks, fails);
    return fails ? 1 : 0;
}

} // namespace

int main(int argc, char** argv)
{
    if (argc > 2 && juce::String(argv[2]) == "ears")         // (that part alone)
        return besideTheLoop([] { ears(); std::printf("%d ok, %d FAIL\n", oks, fails); return fails ? 1 : 0; });
    if (argc < 2) { std::printf("lblink FM1.bak\n"); return 2; }
    return besideTheLoop([&] { return run(argv[1], argc > 2 ? argv[2] : nullptr, argc > 3 ? argv[3] : "pics"); });
}
