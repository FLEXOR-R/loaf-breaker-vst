// lbsafe: the plugin's own processor, played by a thread as a DAW does, while UNDO, REDO, A | B, projects opened, the FM-1's
// backups and the library's kicks go through it (28 Dec 2026). Every state is compared by a core of the test's own. lbsafe [seed] [gestures] [OUT]: the
// project of the gestures kept too, as a plugin of before the 28th wrote it (for lbrender)
#include "Loop.h"
#include "../Source/PluginProcessor.h"
#include <cstdio>
#include <random>
#include <thread>

namespace {   // (its names stay its own: LinkTest.cpp)

using P = LoafBreakerProcessor;
static int oks = 0, fails = 0;
static void check(bool ok, const char* what) { if (ok) ++oks; else { ++fails; std::printf("FAIL: %s\n", what); } }
static double nowMs() { return juce::Time::getMillisecondCounterHiRes(); }
static void at(const juce::String& what)   // (where it is and since when: a check that hangs elsewhere than here says it by its last line)
{
    static const double t0 = nowMs();
    std::printf("%6.1f s  %s\n", (nowMs() - t0) / 1000.0, what.toRawUTF8());
}
static void wait(int ms) { juce::Thread::sleep(ms); }   // (the test has a thread of its own, the window's messages run on the main one)
template <class F> static void msg(F f)  // done on the message thread, as the window does
{
    juce::WaitableEvent e;
    juce::MessageManager::callAsync([&] { f(); e.signal(); });
    e.wait();
}

struct Player                            // the DAW's audio thread: blocks at `speed` times the real time
{
    P& p;
    std::atomic<bool> stop { false };
    std::atomic<double> worst { 0.0 };
    std::atomic<uint64_t> blocks { 0 }, silent { 0 }, longest { 0 };
    int block;
    double rate;
    std::vector<double> took;
    std::thread t;
    Player(P& pr, double r, int b, double speed) : p(pr), block(b), rate(r)
    {
        p.prepareToPlay(r, b);
        took.reserve(1 << 20);
        t = std::thread([this, speed] {
            juce::AudioBuffer<float> buf(juce::jmax(2, p.getTotalNumOutputChannels()), block);
            juce::MidiBuffer m;
            const double t0 = nowMs();
            uint64_t still = 0;
            for (uint64_t n = 0; ! stop; ++n) {
                const double due = t0 + (double) n * block * 1000.0 / rate / speed, now = nowMs();
                if (due > now) juce::Thread::sleep((int) juce::jmax(1.0, due - now));
                buf.clear();
                m.clear();
                const double a = nowMs();
                p.processBlock(buf, m);
                const double d = nowMs() - a;
                if (took.size() < took.capacity()) took.push_back(d);
                if (d > worst) worst = d;
                blocks++;
                if (buf.getMagnitude(0, 0, block) < 1.0e-5f) { still++; silent++; if (still > longest) longest = still; }
                else still = 0;
            }
        });
    }
    ~Player() { stop = true; t.join(); }
    double pct(double q) { auto v = took; std::sort(v.begin(), v.end()); return v.empty() ? 0.0 : v[(size_t) (q * (double) (v.size() - 1))]; }
};

struct Judge                             // two images: is it the same project?
{
    Core c;
    std::vector<uint8_t> raw, a, b;
    bool ok = false;
    Judge()
    {
        juce::String e;
        ok = c.load(e);
        if (! ok) { std::printf("FAIL: %s\n", e.toRawUTF8()); return; }
        raw.resize(c.stateSize()), a.resize(raw.size()), b.resize(raw.size());
        c.unload();
    }
    void state(const juce::MemoryBlock& im, std::vector<uint8_t>& out)
    {
        juce::String e;
        c.load(e);
        c.flashSet(static_cast<const uint8_t*>(im.getData()), (uint32_t) im.getSize());
        const auto& bank = Core::bankFile();
        c.bank(static_cast<const uint8_t*>(bank.getData()), (uint32_t) bank.getSize());
        c.roles(1);
        c.init(100);
        c.stateGet(raw.data(), out.data());
        c.unload();
    }
    bool picture(const juce::MemoryBlock& im, int what, int n, int ms, std::vector<float>& out)   // the kick's or a drum's, by a core that does nothing else
    {
        juce::String e;
        c.load(e);
        c.flashSet(static_cast<const uint8_t*>(im.getData()), (uint32_t) im.getSize());
        const auto& bank = Core::bankFile();
        c.bank(static_cast<const uint8_t*>(bank.getData()), (uint32_t) bank.getSize());
        c.roles(1);
        c.init(100);
        out.assign((size_t) n * 5, 0.0f);
        c.pic(what, n, ms, out.data());
        c.unload();
        return true;
    }
    uint32_t diff(const juce::MemoryBlock& x, const juce::MemoryBlock& y)
    {
        if (x == y) return 0;
        juce::String e;
        state(x, a), state(y, b);
        c.load(e);
        const uint32_t d = c.stateDiff(a.data(), b.data());
        c.unload();
        return d;
    }
};

static juce::MemoryBlock project(P& p) { juce::MemoryBlock b; p.getStateInformation(b); return b; }
static juce::MemoryBlock image(const juce::MemoryBlock& pr, int* roles = nullptr)
{
    juce::MemoryInputStream in(pr, false);
    juce::MemoryBlock z, o;
    in.readInt(), in.readInt(), in.readString();
    const auto n = in.readInt64();
    in.readIntoMemoryBlock(z, (int) n);
    juce::MemoryInputStream zi(z, false);
    juce::GZIPDecompressorInputStream g(zi);
    g.readIntoMemoryBlock(o);
    if (roles) *roles = in.getNumBytesRemaining() >= 12 && in.readInt() == 0x4C425831 && in.readInt() == 4 ? in.readInt() : -1;
    return o;
}
static P::HistView view(P& p) { static P::HistView v; uint32_t s = 0xFFFFFFFFu; p.histIfNew(s, v); return v; }
static bool ask(P& p, P::Hist h)         // asked, and done
{
    const uint32_t s = view(p).serial;
    const double t = nowMs();
    p.history(h);
    while (nowMs() - t < 3000.0) { wait(5); if (view(p).serial != s) return true; }
    return false;
}
static void press(P& p, int b, int ms = 30) { p.send(P::CmdButton, b, 1); wait(ms); p.send(P::CmdButton, b, 0); wait(ms); }

static int run(uint32_t seed, int G, const char* keep)
{
    std::mt19937 rnd(seed);
    auto r = [&](int n) { return (int) (rnd() % (uint32_t) n); };
    std::unique_ptr<P> pp;
    at("a new plugin");
    msg([&] { pp = std::make_unique<P>(); });
    P& p = *pp;
    at("made");
    Judge J;
    if (! J.ok || p.breaks().empty()) { std::printf("FAIL: no core: %s\n", p.status().toRawUTF8()); return 1; }
    p.windowOpen(true);
    auto pl = std::make_unique<Player>(p, 44100.0, 256, 3.0);
    wait(700);
    int roles = -1;
    const auto fresh = project(p), im0 = image(fresh, &roles);
    check(roles == 1, "a new project tells its slices as the FM-1 does");
    check(J.diff(im0, image(project(p))) == 0, "a project saved twice is the same");
    press(p, LB_PLAY);
    wait(600);
    at("it plays: gestures, each undone and done again");

    // gestures, each undone and done again
    static const int PAGES[] = { LB_HOME, LB_FX, LB_ENV, LB_LFO, LB_EDIT, LB_ARP, LB_SEQ, LB_GLO };
    std::vector<juce::MemoryBlock> kept;
    std::vector<juce::String> names;
    int moved = 0, same = 0;
    for (int g = 0; g < G; ++g) {
        if (g > 0 && g % 5 == 0) at(juce::String(g) + " gestures");
        if (r(3) == 0) press(p, PAGES[r(7)], 20);
        if (r(4) == 0) { p.send(P::CmdTurn, LB_SELECT, r(5) - 2); wait(30); }
        wait(550);
        const auto a = image(project(p));
        const bool had = view(p).undo;
        const auto was = view(p).undoWhat;
        p.editName("HAND " + juce::String(g));
        const int n = 1 + r(4), kind = r(6);
        for (int i = 0; i < n; ++i) {
            if (kind == 0) p.step(0, r(16), r(4), 1 + r(3), 0);
            else if (kind == 1) p.xTurn({ 1, (uint8_t) (64 + r(12)), 0, 0 }, r(4), r(9) - 4);
            else if (kind == 2) p.xTurn({ 4, (uint8_t) r(2), 0, 0 }, r(4), r(9) - 4);
            else p.send(P::CmdTurn, LB_K1 + r(4), r(9) - 4);
            wait(25 + r(40));
            p.editName("HAND " + juce::String(g));
        }
        wait(560);
        const auto b = image(project(p));
        const uint32_t d = J.diff(a, b);
        const auto v = view(p);
        if (d == 0) { ++same; check(v.undo == had && v.undoWhat == was, "a gesture that changes nothing makes no step"); continue; }
        ++moved;
        check(v.undo && v.undoWhat == "HAND " + juce::String(g), ("the gesture is a step of its name: " + v.undoWhat + ", " + juce::String(g)).toRawUTF8());
        check(ask(p, P::HistUndo), "UNDO answers");
        const uint32_t du = J.diff(a, image(project(p)));
        check(du == 0, ("UNDO gives back what was: " + juce::String::toHexString((int) du) + ", kind " + juce::String(kind)).toRawUTF8());
        check(ask(p, P::HistRedo), "REDO answers");
        const uint32_t dr = J.diff(b, image(project(p)));
        check(dr == 0, ("REDO does it again: " + juce::String::toHexString((int) dr) + ", kind " + juce::String(kind)).toRawUTF8());
        if (kept.empty()) kept.push_back(a);
        kept.push_back(b);
    }
    std::printf("gestures: %d that change something, %d that do not\n", moved, same);
    if (moved > 0) {                     // all of them back, one by one, then all again
        int n = 0;
        while (view(p).undo && n < 400) { if (! ask(p, P::HistUndo)) break; ++n; }
        check(! kept.empty() && J.diff(kept[0], image(project(p))) == 0, "every step undone: the project of the start");
        const int back = n;
        while (view(p).redo && n > 0) { if (! ask(p, P::HistRedo)) break; --n; }
        check(! kept.empty() && J.diff(kept.back(), image(project(p))) == 0, "every step done again: the project of the end");
        std::printf("all undone and done again: %d steps\n", back);
    }

    if (keep != nullptr) {
        const auto pr = project(p);
        juce::File::getCurrentWorkingDirectory().getChildFile(keep).replaceWithData(pr.getData(), pr.getSize() - 12);
    }
    at("A | B");
    // A | B
    {
        const auto a = image(project(p));
        check(ask(p, P::HistAB) && view(p).ab == 1, "B, a copy of A at first");
        check(J.diff(a, image(project(p))) == 0, "B starts as A");
        p.xTurn({ 1, 64, 0, 0 }, 0, 6);
        p.xTurn({ 1, 65, 0, 0 }, 1, -5);
        wait(700);
        const auto b = image(project(p));
        check(J.diff(a, b) != 0, "B changed");
        for (int i = 0; i < 3; ++i) {
            check(ask(p, P::HistAB) && view(p).ab == 0 && J.diff(a, image(project(p))) == 0, "A is A");
            check(ask(p, P::HistAB) && view(p).ab == 1 && J.diff(b, image(project(p))) == 0, "B is B");
        }
        check(ask(p, P::HistUndo) && view(p).ab == 0 && J.diff(a, image(project(p))) == 0, "UNDO goes back from B to A");
        check(ask(p, P::HistRedo) && view(p).ab == 1, "REDO to B");
        check(ask(p, P::HistCopy) && ask(p, P::HistAB) && view(p).ab == 0 && J.diff(b, image(project(p))) == 0, "COPY: A as B");
    }
    at("a project opened, undone");
    // a project opened (a preset), undone
    {
        const auto b = image(project(p));
        const uint64_t s0 = pl->longest;
        const double t = nowMs();
        bool did = false;
        msg([&] { did = p.openProject(fresh, "PRESET"); });
        check(did, "a preset opens");
        const double took = nowMs() - t;
        check(J.diff(im0, image(project(p))) == 0, "it is the preset");
        check(view(p).undoWhat == "PRESET" && ask(p, P::HistUndo) && J.diff(b, image(project(p))) == 0, "UNDO of a preset opened");
        std::printf("a preset opened in %.0f ms, longest silence %.0f ms (before %.0f)\n", took, (double) pl->longest * 256.0 / 44.1, (double) s0 * 256.0 / 44.1);
    }
    at("the pictures");
    // the sound's big picture while everything goes on (28 Dec 2026: drawn with holes 6 openings of 13): the right one, soon (0.4 s when only a second
    // look tells, more on a machine that has much to do)
    {
        int good = 0, all = 0;
        double slow = 0.0;
        P::PicView v;
        std::vector<float> want;
        for (int i = 0; i < 14; ++i) {
            static const int MS[4] = { 60, 400, 700, 1500 };
            const int what = i % 7 == 6 ? 1 + r(3) : 0, ms = MS[r(4)];
            p.picWant(what, ms, 1000);
            for (int k = 0; k < 6; ++k) { p.xTurn(what ? lb_xaddr_t { 2, 0, (uint8_t) what, 0 } : lb_xaddr_t { 1, (uint8_t) (64 + r(6)), 0, 0 }, r(4), r(7) - 3); wait(20); }
            const double t = nowMs();
            wait(250);
            J.picture(image(project(p)), what, 1000, ms, want);
            double far = 1.0;
            for (bool right = false; ! right && nowMs() - t < 3000.0; ) {
                uint32_t s = 0;
                p.picIfNew(s, v);
                right = v.what == what && v.ms == ms && v.cols.size() == want.size();
                far = 0.0;                   // (a drum's hit is made of noise drawn at random: two pictures of one sound are near, never the same)
                for (size_t j = 0; right && j < want.size(); ++j) far += std::abs((double) v.cols[j] - want[j]);
                far /= (double) juce::jmax((size_t) 1, want.size());
                right = right && (what ? far < 0.02 : v.cols == want);
                if (right) { ++good; slow = juce::jmax(slow, nowMs() - t); } else wait(40);
            }
            ++all;
            if (good != all) std::printf("picture %d: asked %d %d ms, had %d %d ms, %.4f off\n", i, what, ms, v.what, v.ms, far);
        }
        check(good == all, ("the picture is the sound's: " + juce::String(good) + " of " + juce::String(all) + ", the slowest " + juce::String((int) slow) + " ms").toRawUTF8());
    }
    at("the FM-1 out and in");
    // the FM-1: out, in, the same, to the byte: stopped, then as it plays (a kick then writes down by itself how loud AUTO GAIN hears it, here and
    // on an FM-1, set2.kps old[3] and old[5]: the FM-1's own are kept for a kick that is still its)
    {
        juce::MemoryBlock bak, bak2;
        juce::String rep;
        const bool went = p.status().startsWith("PLAYING");
        for (int i = 0; i < 2; ++i) {
            if (p.status().startsWith("PLAYING") != (i != 0)) press(p, LB_PLAY);
            wait(700);
            check(p.status().startsWith("PLAYING") == (i != 0), i ? "it plays" : "stopped");
            check(p.exportFm1(bak, rep), ("an FM-1's backup made: " + rep).toRawUTF8());
            bool did = false;
            msg([&] { did = p.importFm1(bak, rep); });
            check(did, ("and taken in: " + rep).toRawUTF8());
            if (i) wait(1500);
            check(p.exportFm1(bak2, rep, &bak), "and out again");
            if (bak != bak2) {               // (said, so that a run on another machine tells which)
                const auto* x = (const uint8_t*) bak.getData();
                const auto* y = (const uint8_t*) bak2.getData();
                int n = 0;
                for (size_t b = 0; b < juce::jmin(bak.getSize(), bak2.getSize()); ++b) if (x[b] != y[b] && n++ < 24) std::printf("byte %06x: %02x, then %02x\n", (unsigned) b, x[b], y[b]);
                std::printf("%d bytes differ (%d and %d long)\n", n, (int) bak.getSize(), (int) bak2.getSize());
                if (const char* d = std::getenv("LBSAFE_KEEP")) { juce::File(d).getChildFile("a.bak").replaceWithData(x, bak.getSize()); juce::File(d).getChildFile("b.bak").replaceWithData(y, bak2.getSize()); }
            }
            bool same = bak.getSize() == bak2.getSize();     // (all but the breaks' PITCH, byte 6 of the settings: 0 at every start, on an FM-1 as here; and the two sums it is in)
            for (size_t b = 0; same && b < bak.getSize(); ++b) same = bak[b] == bak2[b] || (b == 24 + 6 && bak2[b] == 0) || (bak[24 + 6] != bak2[24 + 6] && ((b >= 20 && b < 24) || b + 4 >= bak.getSize()));
            check(same, i ? "to the byte, playing" : "to the byte");
        }
        if (! went) press(p, LB_PLAY);
        const auto k = p.kickRead(nullptr, 0);
        check(k.getSize() > 8, "a kick read");
        const auto b = image(project(p));
        bool did = false;
        msg([&] { did = p.putKicksVst({ k }, { 5 }); });
        check(did && ask(p, P::HistUndo) && J.diff(b, image(project(p))) == 0, "a kick put in place 6, undone");
        p.kickHear(k);
        wait(300);
    }
    at("the project shut and opened again");
    // the project shut and opened again; one of before the 28th (no word on its slices)
    {
        const auto pr = project(p);
        std::unique_ptr<P> q;
        msg([&] { q = std::make_unique<P>(); });
        q->setStateInformation(pr.getData(), (int) pr.getSize());
        int ro = -1;
        const auto im = image(project(*q), &ro);
        check(J.diff(image(pr), im) == 0 && ro == 1, "saved, opened in another window: the same");
        juce::MemoryInputStream in(pr, false);       // (cut after its image: the slices' word is followed by the parts' pieces since the 28th)
        in.readInt(), in.readInt(), in.readString();
        const auto z = in.readInt64();
        q->setStateInformation(pr.getData(), (int) (in.getPosition() + z));
        const auto old = image(project(*q), &ro);
        check(ro == (p.ownEdition() ? 1 : 0), "a project of before: its slices as then");
        msg([&] { q.reset(); });
    }
    at("several at once");
    // several at once, opened and shut while the first plays
    {
        std::vector<std::unique_ptr<P>> v;
        std::vector<std::unique_ptr<Player>> pv;
        for (int i = 0; i < 4; ++i) {
            msg([&] { v.push_back(std::make_unique<P>()); });
            v.back()->windowOpen(true);
            pv.push_back(std::make_unique<Player>(*v.back(), 48000.0, 512, 1.0));
            v.back()->send(P::CmdButton, LB_PLAY, 1);
        }
        wait(1500);
        for (int i = 0; i < 4; ++i) { v[(size_t) i]->xTurn({ 1, 64, 0, 0 }, 0, 3 + i); }
        wait(700);
        for (int i = 0; i < 4; ++i) check(ask(*v[(size_t) i], P::HistUndo) && ! view(*v[(size_t) i]).undo, "each its own UNDO");
        while (! v.empty()) { v.back()->windowOpen(false); pv.pop_back(); msg([&] { v.pop_back(); }); }
    }
    std::printf("blocks %llu: median %.2f ms, 99.9 %% %.2f, worst %.2f (a block %.2f ms)\n", (unsigned long long) pl->blocks.load(), pl->pct(0.5), pl->pct(0.999), pl->worst.load(), 256.0 / 44.1);
    pl.reset();
    wait(300);
    check(ask(p, P::HistUndo), "UNDO with no audio running");
    p.windowOpen(false);
    msg([&] { pp.reset(); });
    std::printf("lbsafe: %d ok, %d FAIL\n", oks, fails);
    return fails ? 1 : 0;
}

} // namespace

int main(int argc, char** argv)
{
    const uint32_t seed = argc > 1 ? (uint32_t) std::atoi(argv[1]) : 1u;
    const int G = argc > 2 ? std::atoi(argv[2]) : 24;
    return besideTheLoop([&] { return run(seed, G, argc > 3 ? argv[3] : nullptr); });
}
