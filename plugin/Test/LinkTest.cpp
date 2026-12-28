// lblink: the exchange with an FM-1 (Fm1Link, Fm1Desk), the processor's own, against a pretended one: the machine's transfer code itself (Fm1Pretend.c) on
// a thread of its own, its cable two queues, its hands and its bad luck this test's (28 Dec 2026). lblink FM1.bak: what that FM-1 holds. Time runs FAST
// times faster on both sides. lblink FM1.bak pics DIR: the windows as they look during an exchange, as pictures there.
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include "../Source/Exchange.h"
#include "Fm1Pretend.h"
#include <cstdio>
#include <deque>
#include <thread>

using P = LoafBreakerProcessor;
using D = Fm1Desk;
static constexpr double FAST = 8.0;
static int oks = 0, fails = 0;
static void told(bool ok, const juce::String& what) { if (ok) ++oks; else { ++fails; std::printf("FAIL: %s\n", what.toRawUTF8()); } }
#define check(ok, what) do { const bool ok_ = (ok); told(ok_, what); } while (0)   // (what is said, after what is done)
static double nowMs() { return juce::Time::getMillisecondCounterHiRes(); }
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
    std::atomic<int> press { 1 }, boots { 0 }, asks { 0 }, frames { 0 }, lost { -1 }, bad { -1 }, pulled { -1 }, answers { 0 }, given { 0 }, cut { -1 };
    std::atomic<double> fast { FAST };
    std::thread t;
    double last = 0.0, clock = 0.0, asked = 0.0;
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
    const juce::ScopedLock sl(M.c);
    if (M.in.empty()) return 0;
    const auto v = std::move(M.in.front());
    M.in.pop_front();
    if (v.size() > max) return 0;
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

    // ------------------------------------------------------------------------------------------------- reading ---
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
        M.given = 0, M.cut = k;                              // (piece 0: the reading's request, 1 the sending's)
        check(! done([&] { p.desk.sendAll(); }) && said("went away: nothing changed"), "unplugged as it is sent: told (" + text + ")");
        M.cut = -1, M.plugged = true;
        const double t = nowMs();
        const bool as = holds() == was;
        check(as, "unplugged as it is sent: the FM-1 is as it was");
        check(nowMs() - t < 12000.0 / FAST + 500.0, "and answers again soon: " + juce::String(nowMs() - t, 0) + " ms here");
    };
    cutAt(3), cutAt(25), cutAt(60);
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
        std::thread hand([&] { while (p.link.where() != Fm1Link::Asking) juce::Thread::sleep(1); M.back = false; });
        juce::MemoryBlock old;
        D::copies().getLast().loadFileAsData(old);
        check(old == first, "the first copy is still there");
        check(! done([&] { p.desk.sendFile(D::copies().getLast()); }) && said("not come back"), "gone after SEL and never back: told (" + text + ")");
        hand.join();
        M.back = true;
    }
    settled();
    check(same(holds(), first).isEmpty(), "what it had is put back: " + same(holds(), first));
    check(done([&] { p.desk.sendFile(D::copies().getLast()); }) && said("already"), "put back again: nothing to do (" + text + ")");

    // ------------------------------------------------------------------------------------------------ the plan ---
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
    check(done([&] { p.desk.getAll(); }) && said("in the VST"), "the FM-1 whole into the VST (" + text + ")");
    juce::Thread::sleep(300);
    { juce::MemoryBlock b; juce::String rep; msg([&] { p.exportFm1(b, rep, p.desk.image().get()); }); check(same(b, holds()).isEmpty(), "the VST is the FM-1: " + same(b, holds())); if (keep) { home.getSiblingFile(keep).withFileExtension("a").replaceWithData(b.getData(), b.getSize()); const auto h = holds(); home.getSiblingFile(keep).withFileExtension("b").replaceWithData(h.getData(), h.getSize()); } }
    msg([&] { p.desk.getFile(file); check(! p.desk.failed, "a .bak into the VST: " + p.desk.text); });
    check(copies() >= 4, "every state it had is kept: " + juce::String(copies()));

    // -------------------------------------------------------------------------- the VST shut in the middle of it ---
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

int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    juce::ScopedLowPowerModeDisabler awake;   // (a Mac puts a program without a window to sleep: a wait of 20 ms then lasts seconds)
    std::setvbuf(stdout, nullptr, _IOLBF, 1024);
    if (argc < 2) { std::printf("lblink FM1.bak\n"); return 2; }
    int out = 1;
    std::thread t([&] { out = run(argv[1], argc > 2 ? argv[2] : nullptr, argc > 3 ? argv[3] : "pics"); juce::MessageManager::getInstance()->stopDispatchLoop(); });
    juce::MessageManager::getInstance()->runDispatchLoop();
    t.join();
    return out;
}
