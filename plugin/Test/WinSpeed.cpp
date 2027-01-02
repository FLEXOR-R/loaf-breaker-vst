// How fast the window answers (29 Dec 2026): the message thread's share, stopped, playing, under a hand; from a hand's move to the picture and to the sound; what opening costs.
//   lbwin speed [DIR|-] [laws|shares|hands|opening|live]   (the first four; LBWIN_LONG=1: all, longer, for figures to compare)
// The sound card is a thread of its own, a block of 256 every 5.8 ms, as a DAW's. The figures are printed and fail on nothing but what a hand would feel on any machine;
// what must hold on a loaded one is counted in blocks, in copies of the core, in who waits for whom (laws).
#include "Win.h"
#include "Fm1Machine.h"
#include "../Source/Fm1Live.h"
#include "../Source/Fm1State.h"
#include "../Source/Library.h"
#include "../Source/win/Editor.h"
#include "../Source/win/Grid.h"
#include "../Source/win/Patterns.h"
#include "../Source/win/Sheets.h"
#include "../Source/win/Shelf.h"
#include "../Source/win/TopBar.h"
#include "../Source/win/Waves.h"

using namespace win;
using wins::Rig;
using wins::msg;
using wins::check;
namespace
{
double ms() { return juce::Time::getMillisecondCounterHiRes(); }
bool longer() { static const bool b = juce::SystemStats::getEnvironmentVariable("LBWIN_LONG", {}).isNotEmpty(); return b; }
struct Card                              // the sound card: when each block was asked, when its first sound comes out of it
{
    Rig& r;
    std::atomic<bool> stop { false };
    std::atomic<double> loud { 0.0 };    // (when a sound came after a silence, on the clock: the block's start and its place in it)
    std::vector<float> took;
    double asked = 0.0;
    std::thread t;
    explicit Card(Rig& q) : r(q)
    {
        took.reserve(1 << 18);
        r.ear = [this](juce::AudioBuffer<float>& b, juce::MidiBuffer&, bool after) {
            if (! after || loud.load() != 0.0) return;
            for (int i = 0; i < b.getNumSamples(); ++i) if (std::abs(b.getSample(0, i)) > 0.001f) { loud = asked + i / 44.1; break; }
        };
        r.aside = true;
        t = std::thread([this] {
            double due = ms();
            while (! stop) {
                asked = ms();
                r.block();
                if (took.size() < took.capacity()) took.push_back((float) (ms() - asked));
                due += 256.0 / 44.1;
                if (const double d = due - ms(); d > 0.0) std::this_thread::sleep_for(std::chrono::microseconds((int) (d * 1000.0))); else if (d < -50.0) due = ms();
            }
        });
    }
    ~Card() { stop = true; t.join(); r.ear = {}; r.aside = false; }
};
struct Watch : juce::Timer               // looked at every millisecond, between two messages: when `f` was first true
{
    std::function<bool()> f;
    std::atomic<double> at { 0.0 };
    void timerCallback() override { if (f && f()) { at = ms(); f = {}; stopTimer(); } }
    double until(Rig& r, double t0, double most, std::function<bool()> g)   // ms from t0; -1: never
    {
        msg([&] { at = 0.0; f = std::move(g); startTimer(1); });
        while (at.load() == 0.0 && ms() - t0 < most) r.run(1.0);
        msg([&] { f = {}; stopTimer(); });
        return at.load() > 0.0 ? at.load() - t0 : -1.0;
    }
};
struct Still : juce::Timer               // the longest the window stood still, looked at every millisecond
{
    double last = 0.0, most = 0.0;
    void timerCallback() override { const double n = ms(); most = juce::jmax(most, n - last); last = n; }
    double during(Rig& r, double t) { msg([this] { most = 0.0, last = ms(); startTimer(1); }); r.run(t); double m = 0.0; msg([&] { stopTimer(); m = most; }); return m; }
};
struct Many
{
    std::vector<double> v;
    int lost = 0;
    void add(double x) { if (x >= 0.0) v.push_back(x); else ++lost; }
    double q(double p) { auto s = v; std::sort(s.begin(), s.end()); return s.empty() ? -1.0 : s[(size_t) (p * (double) (s.size() - 1) + 0.5)]; }
    void say(const char* what) { std::printf("   %-44s median %5.1f ms, 90 %% %5.1f, worst %5.1f (%d%s)\n", what, q(0.5), q(0.9), q(1.0), (int) v.size(), lost > 0 ? (", " + std::to_string(lost) + " never").c_str() : ""); }
};
struct Open
{
    Rig& r;
    wins::Kept<win::Editor> e;
    double made = 0.0;
    Open(Rig& q, int w, int h) : r(q)
    {
        msg([&] {
            auto& s = *ui::settings().getUserSettings();
            s.setValue("oneBefore", false), s.setValue("oneClear", false), s.setValue("helloSeen", true), s.setValue("oneW", w), s.setValue("oneH", h);
            zoom::set(0);
            const double t0 = ms();
            e.reset(dynamic_cast<win::Editor*>(r.p.createEditor()));
            e->addToDesktop(wins::ALONE), e->setTopLeftPosition(0, 0), e->setVisible(true), e->setSize(w, h);
            made = ms() - t0;
        });
        r.drive(e.get());
    }
    ~Open() { r.drive(nullptr); msg([&] { e.reset(); }); r.run(30.0); }
    Main& m() { return *e->main(); }
    void take(Hand h) { msg([&] { m().take(h); }); }
    void play(bool on) { bool is = false; msg([&] { is = m().ctx().x.beat.playing != 0; }); if (is != on) r.key(juce::KeyPress(juce::KeyPress::spaceKey)); r.run(400.0); }
};
juce::Point<float> middle(juce::Component& k) { juce::Point<float> p; msg([&] { auto* d = dynamic_cast<Dial*>(&k); p = (d != nullptr ? d->round() : k.getLocalBounds()).toFloat().getCentre(); }); return p; }

juce::Point<float> stands(Handle& h) { juce::Point<float> p; msg([&] { p = h.where(); }); return p; }

// ---- what must hold, whatever the machine's speed ----
void laws(Rig& r)
{
    auto& p = r.p;
    r.run(300.0);
    r.aside = true;                      // (the blocks are made here, one by one: the worker has all the time it wants between two)
    juce::AudioBuffer<float> b(juce::jmax(2, p.getTotalNumOutputChannels()), 64);
    auto blocks = [&](int n) { for (juce::MidiBuffer m; n > 0; --n) b.clear(), p.processBlock(b, m); };
    auto wait = [](double most, const std::function<bool()>& f) { for (const double end = ms() + most; ! f(); juce::Thread::sleep(1)) if (ms() > end) return false; return true; };
    {   // a hand's word is in the window's hands without waiting for one of its 30 looks a second: how much sound goes by first, the copies' place in it taken all along
        const lb_xaddr_t ad { 1, 80, 0, 0 };
        uint32_t serial = 0;
        std::vector<lb_xknob_t> v;
        msg([&] { p.xWant({ ad }); p.xOn = true; });
        blocks(200);
        check(wait(3000.0, [&] { blocks(1); return p.xIfNew(serial, v) && v.size() == 4 && v[0].name[0] != 0; }), "DRIVE is read");
        int all = 0;
        for (int i = 0; i < 12; ++i) {
            blocks(40 + 2 * i), juce::Thread::sleep(40);
            const float to = i & 1 ? 0.2f : 0.8f;
            p.xPut(ad, 0, to);
            int n = 0;
            for (bool there = false; ! there && n < 40;) blocks(1), ++n, there = wait(60.0, [&] { return p.xIfNew(serial, v) && v.size() == 4 && std::abs(v[0].norm - to) < 0.05f; });
            all += n;
        }
        std::printf("   a hand's word, in the window's copy after %.1f ms of sound\n", all / 12.0 * 64.0 / 44.1);
        check(all <= 64, "a hand's word waits for " + juce::String(all / 12.0 * 64.0 / 44.1, 1) + " ms of sound before the window has it");
    }
    {   // all the pictures asked come out of one look at the core
        std::vector<LoafBreakerProcessor::PicAsk> a;
        for (int i = 0; i < 20; ++i) a.push_back({ .of = LoafBreakerProcessor::PicAsk::Memory, .i = i, .ms = 300, .n = 200 });
        uint32_t serial = 0;
        std::map<uint64_t, std::shared_ptr<const LoafBreakerProcessor::Pic>> got;
        wait(100.0, [] { return false; });
        p.picsWant(a);
        blocks(24);                      // (35 ms: one or two copies)
        check(wait(8000.0, [&] { p.picsIfNew(serial, got); return got.size() == a.size(); }), "twenty pictures asked, " + juce::String((int) got.size()) + " drawn while no sound goes by");
        p.picsWant({});
    }
    {   // two plugins and the same hands, one of them with a window that looks: the same sound to the sample
        std::unique_ptr<LoafBreakerProcessor> q[2];
        std::vector<float> x[2];
        for (int k = 0; k < 2; ++k) {
            msg([&] { q[k] = std::make_unique<LoafBreakerProcessor>(); q[k]->prepareToPlay(44100.0, 64); if (k) q[k]->xWant({ { 1, 80, 0, 0 } }), q[k]->xOn = true, q[k]->windowOpen(true); });
            juce::MidiBuffer m;
            for (int i = 0; i < 3000; ++i) {
                if (i == 100) q[k]->send(LoafBreakerProcessor::CmdButton, LB_PLAY, 1);
                if (i == 110) q[k]->send(LoafBreakerProcessor::CmdButton, LB_PLAY, 0);
                if (i > 200 && i % 7 == 0) q[k]->xPut({ 1, 80, 0, 0 }, i / 7 % 4, 0.5f + 0.4f * std::sin((float) i * 0.013f));
                b.clear(), q[k]->processBlock(b, m);
                x[k].insert(x[k].end(), b.getReadPointer(0), b.getReadPointer(0) + 64);
                if (i % 8 == 0) juce::Thread::sleep(1);   // (time for the worker to look, and draw)
            }
            msg([&] { if (k) q[k]->windowOpen(false); q[k].reset(); });
        }
        float loud = 0.0f;
        for (float v : x[0]) loud = juce::jmax(loud, std::abs(v));
        check(loud > 0.05f, "it plays, " + juce::String(loud, 3));
        check(x[0] == x[1], "a window that looks changes the sound");
    }
    r.aside = false;
    {   // the kicks' names said again (after each step of a hand): the window waits for nobody, not even for whoever draws in the silent core
        Open w(r, 1200, 750);
        w.take({ Hand::Kick, 4 });
        r.until(5000.0, [&] { return w.m().ctx().x.twenty.there != 0; });
        std::atomic<bool> has { false }, over { false };
        std::thread t([&] { const juce::ScopedLock sl(p.breaksLock()); has = true; for (int i = 0; i < 400 && ! over; ++i) juce::Thread::sleep(10); });
        while (! has) juce::Thread::sleep(1);
        auto held = [&] { if (! p.breaksLock().tryEnter()) return true; p.breaksLock().exit(); return false; };
        msg([&] {
            p.library->sendSynchronousChangeMessage();   // (heard by the patterns)
            check(held(), "the patterns' names wait for the silent core");
            p.fm1State->sendSynchronousChangeMessage();  // (.. by the kicks' list)
            check(held(), "the kicks' list waits for the silent core");
        });
        over = true;
        t.join();
        // .. and they are the core's
        juce::StringArray n;
        p.silent(false, [&](Core& c) { std::vector<uint8_t> k(c.kickSize()); for (int i = 0; i < 20; ++i) { char q[64] {}; if (c.kickRead(nullptr, 0, i, k.data())) c.kickName(k.data(), q, sizeof q); n.add(q); } });
        msg([&] { for (int i = 0; i < 20; ++i) check(n[i] == juce::String(w.m().ctx().x.twenty.name[i]), "KICK " + juce::String(i + 1) + " is " + n[i] + ", told " + juce::String(w.m().ctx().x.twenty.name[i])); });
    }
}

// ---- the message thread's share ----
void shares(Rig& r)
{
    const double span = longer() ? 4000.0 : 450.0, rest = longer() ? 1200.0 : 300.0;
    Card card(r);                        // (on the hand's own thread no block comes while the window asks for one: it waited 27 ms for nothing)
    for (auto [W, H] : { std::pair<int, int> { 1200, 750 }, { 1600, 1000 } }) {
        if (W != 1200 && ! longer()) break;
        Open w(r, W, H);
        r.run(longer() ? 1500.0 : 600.0);
        auto measure = [&](const char* what, const std::function<void(double)>& each = {}) {   // (each: every 8 ms, a mouse's)
            if (! each) r.run(rest);
            r.count();
            std::atomic<double> hold { 0.0 };
            const double c0 = r.cpu(), t0 = ms();
            for (double n = t0; n - t0 < span; n += 8.0) {
                const double a = ms();
                if (each) each(n - t0); else msg([] {});
                hold = juce::jmax(hold.load(), ms() - a);
                if (const double d = n + 8.0 - ms(); d > 0.0) r.run(d); else n = ms();
            }
            const double pct = 100.0 * (r.cpu() - c0) / (ms() - t0);
            std::printf("   %4d %-34s %5.1f %% of a core, held %4.1f ms at most, %4d paints\n", W, what, pct, hold.load(), r.paints());
            check(r.cpu() < 0.0 || pct < 95.0, juce::String(W) + " " + what + ": " + juce::String(pct, 1) + " %");
        };
        auto pulled = [&](const char* what, juce::Component& k, juce::Point<float> a, juce::Point<float> by) {   // there and back, all along
            r.down(k, a);
            measure(what, [&](double t) { r.drag(k, a + by * (0.5f - 0.5f * std::cos((float) t * 0.0045f)), 1); });
            r.up(), r.run(100.0);
        };
        for (const bool on : { false, true }) {
            w.play(on);
            const juce::String s(on ? "playing, " : "stopped, ");
            auto say = [&](const char* t) { return s + t; };
            w.take({ Hand::Break }), measure(say("the break").toRawUTF8());
            w.take({ Hand::BrkSeq }), measure(say("BRK SEQ").toRawUTF8());
            w.take({ Hand::Out }), measure(say("OUT").toRawUTF8());
            w.take({ Hand::Kick, 4 }), measure(say("the kick").toRawUTF8());
            Control* d = nullptr;
            msg([&] { d = w.m().sheet().find({ 1, 80, 0, 0 }, 0); });
            check(d != nullptr, "the kick's DRIVE is there");
            if (d != nullptr) pulled(say("a pull of a dial").toRawUTF8(), *d, middle(*d), { 0.0f, -60.0f });
            auto& k = w.m().kick();
            pulled(say("a pull on the kick's picture").toRawUTF8(), k, stands(*k.sub), { 0.0f, 22.0f });
            // a list opened and shut, twice a second
            int n = 0;
            const auto at = d != nullptr ? middle(*d) : juce::Point<float>();
            if (d != nullptr) measure(say("a list opened, shut").toRawUTF8(), [&](double t) { if (t < 250.0 * n) return; if (n++ & 1) r.key(juce::KeyPress(juce::KeyPress::escapeKey)); else r.right(*d, at); });
            msg([] { Menu::shut(); });
            // steps drawn along a lane, put and taken
            juce::Rectangle<int> c0, c1;
            msg([&] { c0 = w.m().grid().cell(1, 0), c1 = w.m().grid().cell(1, 15); });
            pulled(say("steps drawn").toRawUTF8(), w.m().grid(), c0.toFloat().getCentre(), { (float) (c1.getCentreX() - c0.getCentreX()), 0.0f });
            for (int i = 0; i < 12; ++i) msg([&] { r.p.history(LoafBreakerProcessor::HistUndo); }), r.run(80.0);
        }
        w.play(false);
    }
}

// ---- from a hand's move to the picture, to the sound ----
void hands(Rig& r)
{
    const int times = longer() ? 60 : 4;
    juce::Random rnd(5);
    Watch look;
    auto painted = [](const char* what) { int s = 0; if (paintCount != nullptr) for (auto& [k, q] : *paintCount) if (k == what) s += q; return s; };
    Card card(r);
    for (auto [W, H] : { std::pair<int, int> { 1200, 750 }, { 1600, 1000 } }) {
        if (W != 1200 && ! longer()) break;
        Open w(r, W, H);
        w.take({ Hand::Kick, 4 });
        r.run(longer() ? 1800.0 : 600.0);
        auto& k = w.m().kick();
        r.until(4000.0, [&] { return k.picture() != nullptr; });
        const juce::String at = juce::String(W) + " ";
        for (const bool on : { false, true }) {
            w.play(on);
            const juce::String s = at + (on ? "playing, " : "stopped, ");
            Control* d = nullptr;
            msg([&] { d = w.m().sheet().find({ 1, 80, 0, 0 }, 0); });
            if (d == nullptr) { check(false, "the kick's DRIVE is there"); return; }
            // a dial: itself, then the wave that is the kick as it is now
            Many own, wave, own2, wave2;
            {
                const auto a = middle(*d);
                r.down(*d, a);
                r.run(200.0);
                for (int i = 0; i < times; ++i) {
                    r.run(150.0 + rnd.nextInt(40));
                    const void* was = nullptr;
                    int p0 = 0, d0 = 0;
                    msg([&] { was = k.picture().get(), p0 = painted("dial"), d0 = k.drawn(); });
                    const double t0 = ms();
                    r.drag(*d, a + juce::Point<float>(0.0f, i & 1 ? 0.0f : -40.0f), 1);
                    own.add(look.until(r, t0, 600.0, [&] { return painted("dial") != p0; }));
                    wave.add(look.until(r, t0, 600.0, [&] { return k.picture().get() != was && k.drawn() != d0; }));
                }
                r.up(), r.run(100.0);
            }
            {   // the same on the picture's own handle
                const auto a = stands(*k.sub);
                r.down(k, a);
                r.run(200.0);
                for (int i = 0; i < times; ++i) {
                    r.run(150.0 + rnd.nextInt(40));
                    const void* was = nullptr;
                    int p0 = 0, d0 = 0;
                    msg([&] { was = k.picture().get(), p0 = painted("kick"), d0 = k.drawn(); });
                    const double t0 = ms();
                    r.drag(k, a + juce::Point<float>(0.0f, i & 1 ? 0.0f : 18.0f), 1);
                    own2.add(look.until(r, t0, 600.0, [&] { return painted("kick") != p0; }));
                    wave2.add(look.until(r, t0, 600.0, [&] { return k.picture().get() != was && k.drawn() != d0; }));
                }
                r.up(), r.run(100.0);
            }
            own.say((s + "a dial pulled: itself").toRawUTF8()), wave.say((s + "a dial pulled: the kick's wave").toRawUTF8());
            own2.say((s + "the picture pulled: itself").toRawUTF8()), wave2.say((s + "the picture pulled: the wave").toRawUTF8());
            check(wave.lost + wave2.lost <= times / 2 && wave.q(0.5) < 400.0 && wave2.q(0.5) < 400.0, s + "the wave follows the hand: median " + juce::String(wave.q(0.5), 0) + " and " + juce::String(wave2.q(0.5), 0) + " ms, "
                      + juce::String(wave.lost + wave2.lost) + " of " + juce::String(2 * times) + " never seen");
            // the dial left elsewhere: a step of UNDO is made, the twenty kicks' names are read again
            Many stood;
            Still still;
            for (int i = 0; i < (longer() ? 20 : 2); ++i) {
                const auto a = middle(*d);
                r.pull(*d, a, { 0.0f, i & 1 ? 30.0f : -30.0f });
                stood.add(still.during(r, 900.0));
            }
            stood.say((s + "a dial let go: the window stands").toRawUTF8());
            // a step put: seen
            Many step;
            juce::Rectangle<int> c;
            msg([&] { c = w.m().grid().cell(1, 6); });
            for (int i = 0; i < times; ++i) {
                r.run(90.0 + rnd.nextInt(40));
                int p0 = 0;
                msg([&] { p0 = painted("steps"); });
                const double t0 = ms();
                r.click(w.m().grid().lanes(), w.m().grid().lanes().getLocalPoint(&w.m().grid(), c.toFloat().getCentre()));
                step.add(look.until(r, t0, 600.0, [&] { return painted("steps") != p0; }));
            }
            step.say((s + "a step put: seen").toRawUTF8());
        }
        w.play(false);
        // to the sound: the kick's picture clicked, a key played, in a silence
        Many click, key;
        auto quiet = [&] { r.run(900.0 + rnd.nextInt(6)); card.loud = 0.0; };
        for (int i = 0; i < juce::jmin(times, 25); ++i) {
            quiet();
            double t0 = ms();
            r.click(k, { (float) k.getWidth() * 0.5f, 30.0f });
            r.until(500.0, [&] { return card.loud.load() != 0.0; });
            click.add(card.loud.load() > 0.0 ? card.loud.load() - t0 : -1.0);
            quiet();
            t0 = ms();
            msg([&] { r.p.send(LoafBreakerProcessor::CmdKey, r.p.keyIndex(false, 0), 100); });
            r.until(500.0, [&] { return card.loud.load() != 0.0; });
            msg([&] { r.p.send(LoafBreakerProcessor::CmdKey, r.p.keyIndex(false, 0), 0); });
            key.add(card.loud.load() > 0.0 ? card.loud.load() - t0 : -1.0);
        }
        click.say((at + "a click on the kick: heard").toRawUTF8()), key.say((at + "a white key: heard").toRawUTF8());
    }
    auto t = card.took;
    std::sort(t.begin(), t.end());
    if (! t.empty()) std::printf("   a block of 5.80 ms meanwhile: median %.2f ms, 99.9 %% %.2f, worst %.2f (%d)\n", t[t.size() / 2], t[(size_t) (0.999 * (double) (t.size() - 1))], t.back(), (int) t.size());
}

// ---- the opening ----
void opening(Rig& r)
{
    const int times = longer() ? 8 : 1;
    Card card(r);
    Many made, seen, whole, shut, plug, proj;
    juce::MemoryBlock b;
    msg([&] { r.p.getStateInformation(b); });
    for (int i = 0; i < times; ++i) {
        const double t0 = ms();
        msg([&] { r.p.seen = { (int) Hand::Kick, 4, 0, {} }; });
        r.count();
        {
            Open w(r, 1200, 750);
            made.add(w.made);
            Watch look;
            seen.add(look.until(r, t0, 5000.0, [] { int s = 0; if (paintCount != nullptr) for (auto& [k, q] : *paintCount) s += q; return s > 0; }));
            // all of it there: the wave, and the twenty small ones of the list
            whole.add(look.until(r, t0, 9000.0, [&] { return w.m().kick().picture() != nullptr && w.m().kick().drawn() > 0 && [&] { auto& l = w.m().shelf(); for (int i = 0; i < juce::jmin(20, l.things()); ++i) if (! l.pictured(i)) return false; return l.things() > 0; }(); }));
            r.run(300.0);
            const double t1 = ms();
            msg([&] { r.p.setStateInformation(b.getData(), (int) b.getSize()); });
            proj.add(ms() - t1);
            r.run(400.0);
            const double t2 = ms();
            r.drive(nullptr);
            msg([&] { w.e.reset(); });
            shut.add(ms() - t2);
        }
        std::unique_ptr<LoafBreakerProcessor> q;
        const double t3 = ms();
        msg([&] { q = std::make_unique<LoafBreakerProcessor>(); q->prepareToPlay(44100.0, 256); });
        plug.add(ms() - t3);
        msg([&] { q.reset(); });
        r.run(200.0);
    }
    plug.say("a plugin put in the DAW"), made.say("its window made"), seen.say("its window: first picture"), whole.say("its window: every wave there"), proj.say("a project opened"), shut.say("the window shut");
}

// ---- LIVE, the pretended FM-1 at the other end ----
void live(Rig& r)
{
   #if LB_FM1_PRETEND
    M.fast = 1.0;                        // (its own speed: the share of the time is what is asked)
    auto& p = r.p;
    juce::MemoryBlock plain;
    juce::String rep;
    msg([&] { p.setController(false); p.link.use(std::make_unique<Wire>()); p.exportFm1(plain, rep); });
    fp_new();
    check(fp_save(static_cast<const uint8_t*>(plain.getData()), (uint32_t) plain.getSize()) == 0, "the FM-1 has its save");
    M.press = 1, M.t = std::thread(machine), M.plugged = true;
    {
        Card card(r);
        Open w(r, 1200, 750);
        w.take({ Hand::Kick, 4 });
        r.until(20000.0, [&] { return p.fm1State->now().at != Fm1State::At::None; });
        r.until(60000.0, [&] { return ! p.desk.busy() && ! p.link.busy() && p.fm1State->caughtUp(); });
        w.play(true);
        for (const bool on : { false, true }) {
            if (on) {
                msg([&] { p.importFm1(plain, rep); });   // (the pull above made another kick of it: the same on both again)
                r.run(500.0);
                msg([&] { p.desk.read(); });
                r.run(300.0);
                r.until(60000.0, [&] { return ! p.desk.busy() && ! p.link.busy() && p.fm1State->caughtUp(); });
                msg([&] { p.fm1Live->on(); });
                const bool ok = r.until(90000.0, [&] { return p.fm1Live->now().at == Fm1Live::At::Same; });
                juce::String s;
                msg([&] { s = p.fm1Live->now().text; });
                check(ok, "LIVE starts: " + s);
            }
            r.run(1000.0);
            for (const bool hand : { false, true }) {
                Control* d = nullptr;
                msg([&] { d = w.m().sheet().find({ 1, 80, 0, 0 }, 0); });
                if (d == nullptr) { check(false, "the kick's DRIVE is there"); break; }
                const auto a = middle(*d);
                if (hand) r.down(*d, a);
                double most = 0.0;
                const double c0 = r.cpu(), t0 = ms();
                for (double n = t0; n - t0 < (longer() ? 5000.0 : 900.0); n += 8.0) {
                    const double q = ms();
                    if (hand) r.drag(*d, a + juce::Point<float>(0.0f, -30.0f + 30.0f * std::cos((float) (n - t0) * 0.0045f)), 1); else msg([] {});
                    most = juce::jmax(most, ms() - q);
                    if (const double e = n + 8.0 - ms(); e > 0.0) r.run(e); else n = ms();
                }
                std::printf("   1200 playing, LIVE %s, %-22s %5.1f %% of a core, held %4.1f ms at most\n", on ? "on " : "off", hand ? "a pull of a dial" : "the hands off", 100.0 * (r.cpu() - c0) / (ms() - t0), most);
                if (hand) r.up();
                r.run(400.0);
            }
        }
        msg([&] { p.fm1Live->off(); });
        r.until(20000.0, [&] { return ! p.fm1Live->isOn(); });
        w.play(false);
    }
    M.plugged = false, M.over = true;
    M.t.join();
   #else
    juce::ignoreUnused(r);
    std::printf("   no FM-1 to pretend here\n");
   #endif
}
int go(const juce::StringArray& a)
{
    juce::PropertiesFile& s = *ui::settings().getUserSettings();
    const auto w0 = s.getValue("oneW"), h0 = s.getValue("oneH");
    struct Home { juce::File was = Fm1Desk::homeAt, dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("lbwin-speed-" + juce::Uuid().toString()); Home() { dir.createDirectory(); Fm1Desk::homeAt = dir; } ~Home() { dir.deleteRecursively(); Fm1Desk::homeAt = was; } } home;
    const juce::String which = a.size() > 1 ? a[1] : juce::String();
    for (auto [n, f] : { std::pair<const char*, void (*)(Rig&)> { "laws", laws }, { "shares", shares }, { "hands", hands }, { "opening", opening }, { "live", live } })
        if (which.isEmpty() ? f != live || longer() : which == n) { Rig r; f(r); }
    s.setValue("oneW", w0), s.setValue("oneH", h0);
    return 0;
}
wins::Test t { "speed", go };
}
