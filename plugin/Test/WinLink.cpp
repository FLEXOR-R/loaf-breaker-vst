// lbwin link: the FM-1 through its page's own buttons, and whatever can go wrong on the way (29 Dec 2026), the machine's own transfer code at the other end (Fm1Machine.h):
// one kick, one pattern, one drum there and back, compared to the byte; one of its twenty got; what it had put back; the cable pulled at every tenth; nobody at SEL,
// HOME; the FM-1 playing; its port held; the window shut, another project opened in the middle; two plugins; an FM-1 swapped behind a shut window; no room for the copy.
// Each time: a dated copy is there before anything is written, the words are true, nothing is lost on either side.
// Among all the others (lbwin all) half a minute of it, one check at least for every repair of that day; LB_ONLY=all every part whole, LB_ONLY=two,cable those,
// LB_MARKS=1 how long each takes
#if LB_FM1_PRETEND
#include "WinFm1.h"

namespace
{
void told(bool ok, const juce::String& what) { check(ok, what); }
#define check(ok, ...) do { const bool ok_ = (ok); told(ok_, __VA_ARGS__); } while (0)   // (what is said is asked after it has been, not before)

struct Link : Fm1Test
{
    P& p;
    juce::MemoryBlock plain;             // the FM-1's content each part starts from, the project's too
    Link() : Fm1Test({}), p(r.p)
    {
        juce::String rep;
        msg([&] {
            p.setController(false);
            p.link.use(std::make_unique<Wire>());
            p.exportFm1(plain, rep);
            p.putKicksFm1(plain, { p.kickRead(nullptr, 2) }, { 11 });
        });
        open();
        fp_new();
        fp_save(static_cast<const uint8_t*>(plain.getData()), (uint32_t) plain.getSize());
        M.press = 1;
        M.t = std::thread(machine);
        M.plugged = true;
        check(is(At::There), "plugged in: seen");
        r.run(100.0);
    }
    ~Link() { shut(); M.over = true; if (M.t.joinable()) M.t.join(); }
    void open()
    {
        msg([&] {
            page = std::make_unique<Fm1Panel>(r.c), sign = std::make_unique<Fm1Sign>(r.c, *page);
            both.page = page.get(), both.sign = sign.get();
            both.addAndMakeVisible(*page), both.addAndMakeVisible(*sign);
            both.resized();
            page->show(Fm1Panel::Exchange);
        });
        show(932, 345);
    }
    void shut() { msg([&] { both.removeAllChildren(); sign.reset(); page.reset(); }); }

    juce::MemoryBlock here(const juce::MemoryBlock& fm1) { juce::MemoryBlock b; juce::String s; msg([&] { p.exportFm1(b, s, &fm1); }); return b; }   // this project, as that FM-1 would have it
    juce::MemoryBlock pat(const juce::MemoryBlock* i, int k) { juce::MemoryBlock b; msg([&] { b = p.patRead(i, k); }); return b; }
    // (30 Dec 2026) the same save: a table cut before KICK KEYS' banks (id 0x14, from byte 2170) is made whole by LOAF BREAKER as it restarts; not a byte else may differ
    static bool same(const juce::MemoryBlock& a, const juce::MemoryBlock& b)
    {
        const auto rd = [](const juce::MemoryBlock& m, size_t at) { return (size_t) (uint8_t) m[(int) at] | (size_t) (uint8_t) m[(int) at + 1] << 8; };
        size_t x = 16, y = 16;
        if (a.getSize() < 20 || b.getSize() < 20 || std::memcmp(a.getData(), b.getData(), 16) != 0) return false;
        for (size_t n = rd(a, 6); n-- > 0;) {
            if (x + 8 > a.getSize() || y + 8 > b.getSize() || rd(a, x) != rd(b, y)) return false;
            const size_t la = rd(a, x + 2), lb = rd(b, y + 2);
            if (x + 8 + la > a.getSize() || y + 8 + lb > b.getSize()) return false;
            if (la != lb && (rd(a, x) != 0x14 || juce::jmin(la, lb) < 2170)) return false;
            if (std::memcmp(static_cast<const char*>(a.getData()) + x + 8, static_cast<const char*>(b.getData()) + y + 8, la != lb ? 2170 : la) != 0) return false;
            x += 8 + la, y += 8 + lb;
        }
        return true;
    }
    juce::String differ(const juce::MemoryBlock& a, const juce::MemoryBlock& b) { juce::String s; msg([&] { s = p.desk.differs(a, b); }); return s; }
    juce::String text() { juce::String s; msg([&] { s = p.desk.text; }); return s; }
    juce::String line() { juce::String s; msg([&] { s = p.fm1State->now().line; }); return s; }
    Fm1State::Now now() { Fm1State::Now n; msg([&] { n = p.fm1State->now(); }); return n; }
    void kickHere(int from, int to) { msg([&] { p.putKicksVst({ p.kickRead(nullptr, from) }, { (uint8_t) to }); }); }
    void kickThere(int from, int to) { auto i = its(); msg([&] { p.putKicksFm1(i, { p.kickRead(&plain, from) }, { (uint8_t) to }); }); becomes(i); }
    void kicksThere(const juce::MemoryBlock& i) { becomes(i); }
    int copies() { int n = 0; msg([&] { n = Desk::copies().size(); }); return n; }
    bool kept(const juce::MemoryBlock& i)                    // a dated copy has it, to the byte
    {
        bool ok = false;
        msg([&] { for (auto& f : Desk::copies()) { juce::MemoryBlock b; ok = ok || (f.loadFileAsData(b) && b == i); } });
        return ok;
    }
    void read()                                              // (greyed for a moment as the FM-1 is seen again: pressed once more, as a hand would)
    {
        auto& b = named("READ AGAIN");
        for (int i = 0; i < 5; ++i) {
            r.until(4000.0, [&] { return b.isEnabled(); });
            r.click(b);
            if (r.until(1000.0, [&] { return p.desk.busy(); })) break;
        }
        rest();
    }
    void start()                                             // both the same, read, nothing in the way
    {
        M.press = 1, M.asked = -1.0e9, M.cut = -1, M.pulled = -1, M.playing = false, M.taken = false, M.mute = false, M.back = true, M.plugged = true, M.fast = FAST, M.older = false, M.custom = false;
        { const juce::ScopedLock sl(M.c); M.id = {}; }
        rest();
        r.until(4000.0, [&] { return mUsb() != 0; });
        becomes(plain);
        juce::String rep;
        msg([&] { p.importFm1(plain, rep); page->undoMoves(); page->show(Fm1Panel::Exchange); if (page->lists().ok) page->letGo(); });
        rest();
        read();
        check(is(At::Same, 6000.0), "a start: the same on both (" + words() + ": " + line() + " / " + text() + ")");
        msg([&] { p.fm1State->exchanged({}, true); });       // (as if that came from an exchange: the part before's is no part of this one)
    }
    bool ends(double ms = 60000.0) { const bool ok = r.until(ms, [&] { return ! p.desk.busy() && ! p.link.busy(); }); rest(); return ok; }
    void pressed(int k) { M.press = k, M.asked = -1.0e9; }   // 0 nobody, 1 SEL, 2 HOME
};

int run()
{
    const auto only = juce::StringArray::fromTokens(juce::String(std::getenv("LB_ONLY")), ",", "");
    Link t;
    Rig& r = t.r;
    auto& p = r.p;
    const double t0 = nowMs();
    const bool whole = ! only.isEmpty();
    static const juce::StringArray quick { "cable", "sel", "plays", "alike", "swap", "project", "copy", "behind", "custom", "older" };
    const auto part = [&](const char* n, const std::function<void()>& f) {
        if (whole ? ! only.contains(n) && ! only.contains("all") : ! quick.contains(n)) return;
        const int bad = wins::fails;
        t.start();
        const double at = nowMs();
        f();
        if (std::getenv("LB_MARKS")) std::printf("  %5.1f s  %-8s %4.1f s%s\n", (at - t0) * 0.001, n, (nowMs() - at) * 0.001, wins::fails > bad ? "  FAILS" : ""), std::fflush(stdout);
    };
    using D = Fm1Desk;

    // ---- one kick, one pattern, one drum: sent, read back; all the rest of it to the byte as it was; then put back, to the byte
    part("one", [&] {
        const auto had = t.its();
        const auto k14 = t.kick(nullptr, 13);
        t.kickHere(13, 4);
        msg([&] {
            p.hand("STEPS", [](Core& k) { for (int s = 0; s < 64; s += 4) k.step(1, 0, s, 0, 0); return true; });
            for (int i = 0; i < 4; ++i) r.x.step(XModel::ad(2, 2, 1), i, 3);
        });
        t.rest();
        juce::StringArray names;
        msg([&] { for (auto& q : t.page->sides().rows) if (q.apart) names.add(q.name); });
        check(names.contains("K5") && names.contains("P1") && names.contains("DRUMS") && names.size() == 3, "K5, P1, DRUMS differ, nothing else: " + names.joinIntoString(", "));
        const auto want = t.here(had);
        r.click(t.sign->button());
        check(t.ends(), "sent");
        const auto now = t.its();
        check(t.now().sent, "sent and checked: " + t.words() + " / " + t.text());
        check(now == want, "the FM-1 has what was here, to the byte: " + t.differ(now, want));
        check(t.differ(had, now) == "K5, P1, DRUMS", "and nothing else of it moved: " + t.differ(had, now));
        check(t.kick(&now, 4) == k14, "its kick 5 is mine");
        check(t.kept(had), "what it had is in a dated copy");
        check(t.rows() == 0, "the same on both: " + juce::String(t.rows()));
        // put back, with the button that says so
        r.click(t.named("PUT BACK WHAT IT HAD"));
        check(r.until(8000.0, [&] { return t.page->lists().ok && t.page->lists().way == D::Way::PutBack; }), "PUT BACK WHAT IT HAD: what goes, shown first");
        r.click(t.sign->button());
        check(t.ends() && t.now().sent, "put back: " + t.text());
        check(t.its() == had, "it has what it had, to the byte: " + t.differ(t.its(), had));
        check(t.kept(now), "and what it had meanwhile is kept too");
        check(t.here(had) == want, "nothing moved here");
    });

    // ---- one of its twenty got: that one here, nothing else on either side; UNDO
    part("get", [&] {
        t.kickThere(6, 11);
        const auto had = t.its(), was = t.here(had);
        t.read();
        check(t.rows() == 1, "one line, K12: " + juce::String(t.rows()));
        t.press(t.named("ROW K12"), "GET");
        r.click(t.sign->button());
        r.run(100.0);
        t.rest();
        check(t.its() == had, "GET writes nothing on it");
        check(t.differ(was, t.here(had)) == "K12" && t.here(had) == had, "its kick 12 is here, and it alone: " + t.differ(was, t.here(had)));
        r.undo();
        r.until(3000.0, [&] { return p.kickRead(nullptr, 11) != p.kickRead(&had, 11); });
        t.rest();
        check(t.here(had) == was, "UNDO: this project as it was");
    });

    // ---- the cable pulled at every tenth of a reading, of a sending, and as its screen asks
    part("cable", [&] {
        t.kickHere(13, 4);
        t.rest();
        const auto had = t.its(), was = t.here(had);
        const auto back = [&] { M.cut = -1, M.pulled = -1, M.plugged = true; check(r.until(8000.0, [&] { return t.p.fm1State->now().at != At::None && ! p.link.busy(); }), "plugged in again, seen"); t.rest(); };
        int f0 = M.frames;
        r.click(t.named("READ AGAIN"));
        r.until(2000.0, [&] { return p.desk.busy(); });
        t.ends();
        const int in = M.frames - f0;
        for (int k = 1; k < 10; ++k) {
            if (! whole && k != 5) continue;
            M.pulled = M.frames + juce::jmax(1, in * k / 10);
            r.click(t.named("READ AGAIN"));
            r.until(2000.0, [&] { return p.desk.busy(); });
            check(t.ends() && p.desk.failed && t.text().contains("went away"), "pulled at " + juce::String(k) + "0 % of a reading, said: " + t.text());
            back();
        }
        check(t.its() == had && t.here(had) == was, "ten readings cut: nothing moved on either side");
        t.read();
        f0 = M.given;
        t.pressed(2);
        r.click(t.sign->button());
        check(t.ends() && t.text().contains("HOME"), "HOME: " + t.text());
        const int all = M.given - f0;
        for (int k = 1; k < 10; ++k) {
            if (! whole && k != 5) continue;
            t.read();
            check(t.toSend() == 1, "K5 still to go: " + juce::String(t.toSend()));
            M.cut = M.given + all * k / 10;
            r.click(t.sign->button());
            check(t.ends() && p.desk.failed, "pulled at " + juce::String(k) + "0 % of a sending: " + t.text());
            check(! t.text().contains("took it") && t.now().at != At::Done, "nothing said taken: " + t.text());
            back();
            check(t.its() == had, "and it has what it had");
        }
        check(t.kept(had), "what it had is kept");
        // pulled as its screen asks: the question goes with the cable, nothing was taken
        t.read();
        t.pressed(0);
        r.click(t.sign->button());
        check(t.is(At::Press), "its screen asks");
        M.plugged = false;
        check(t.is(At::Restart, 8000.0), "gone after the question: it may have been SEL");
        const auto n = t.now();
        check(! n.line.contains("took it") && ! t.text().contains("SEL:"), "nobody has pressed SEL, and nobody says so: " + n.line + " / " + t.text());
        M.plugged = true;
        check(t.ends() && p.desk.failed && t.text().contains("did not take it"), "read back: " + t.text());
        check(t.its() == had && t.here(had) == was, "the same on both sides as before");
        t.pressed(1);
        r.click(t.sign->button());
        check(t.ends() && t.now().sent && t.same(t.its(), was), "and SEND AGAIN sends it: " + t.text());
    });

    // ---- SEL never pressed, HOME pressed: nothing changed, what it had before the last send is still one press away
    part("sel", [&] {
        const auto had = t.its();
        t.kickHere(13, 4);
        t.rest();
        r.click(t.sign->button());
        check(t.ends() && t.now().sent, "sent once: " + t.text());
        const auto now = t.its();
        check(! t.same(now, had), "it has something else than before");
        for (int k : { 0, 2 }) {
            r.until(1000.0, [&] { return ! p.desk.busy(); });
            msg([&] { t.page->prepare({ D::Way::PutBack }); });
            check(r.until(8000.0, [&] { return t.page->lists().ok; }), "PUT BACK: what goes");
            t.pressed(k);
            r.click(t.sign->button());
            check(t.ends() && t.its() == now, juce::String(k ? "HOME" : "nobody at SEL") + ": nothing changed: " + t.text());
            check(t.text().contains(k ? "HOME" : "Nobody"), "said: " + t.text());
            juce::MemoryBlock b;
            juce::String what;
            msg([&] { p.desk.prepare({ D::Way::PutBack }, [&](const D::Lists& l) { what = l.what; if (l.out != nullptr) b = *l.out; }); });
            check(b == had, "PUT BACK still has what it had before the send: " + what);
        }
        t.pressed(1);
        msg([&] { t.page->letGo(); t.page->prepare({ D::Way::PutBack }); });
        r.until(8000.0, [&] { return t.page->lists().ok; });
        r.click(t.sign->button());
        check(t.ends() && t.same(t.its(), had), "then SEL: it has it back: " + t.text());
    });

    // ---- the FM-1 playing: told, stopped by the player's own word; one that can't say it plays, stopped in the middle: what it hasn't saved is not lost
    part("plays", [&] {
        const auto had = t.its();
        t.kickHere(13, 4);
        t.rest();
        itself([] { M.playing = true; });
        r.click(t.sign->button());
        check(t.is(At::Failed, 20000.0) && t.words().contains("PLAYING"), "it plays: " + t.words() + " / " + t.text());
        check(t.its() == had, "nothing was sent");
        t.rest();
        r.click(t.named("STOP IT AND SEND"));
        check(t.ends() && t.now().sent && ! M.playing, "STOP IT AND SEND: " + t.text());
        { const auto i = t.its(); check(t.kick(&i, 4) == t.kick(nullptr, 4), "it has it"); }
        // a CUSTOM without the Studio's answers: it plays, turned and not saved, and stops as what is sent goes
        t.start();
        const auto k14 = t.kick(nullptr, 13), k9 = t.kick(nullptr, 8);
        t.kickHere(13, 4);
        t.rest();
        M.mute = true;
        itself([&] { M.playing = true; B.play(true); B.c.kickPut(7, static_cast<const uint8_t*>(k9.getData())); });
        const auto saved = t.its();
        r.click(t.sign->button());
        check(r.until(4000.0, [&] { return p.desk.busy(); }), "asked for");   // (once compared: not at the click itself)
        const int f0 = M.frames;
        r.until(20000.0, [&] { return ! p.desk.busy() || p.link.where() == Fm1Link::Sending || M.frames > f0 + 20; });
        itself([] { M.playing = false; });               // (its reading has begun without what isn't saved; still playing at the sending's first word, it would refuse by itself)
        t.ends();
        const auto after = t.its();
        bool unsavedKept = t.kick(&after, 7) == k9;
        msg([&] { for (auto& f : D::copies()) { juce::MemoryBlock b; if (f.loadFileAsData(b)) unsavedKept = unsavedKept || p.kickRead(&b, 7) == k9; } });
        if (std::getenv("LB_MARKS")) std::printf("  stopped as it was read: %s\n", t.text().toRawUTF8());
        check(after == saved || unsavedKept, "its kick 8, turned and not saved, isn't lost: " + t.text());
        check(after != saved || p.desk.failed, "said: " + t.text());
        M.mute = false;
    });

    // ---- another program has its port, then lets it go
    part("held", [&] {
        const auto had = t.its();
        t.kickHere(13, 4);
        t.rest();
        M.taken = true;
        r.click(t.sign->button());
        t.ends(8000.0);
        check(t.now().at == At::Held && t.words() == "TAKEN", "held: " + t.words() + " / " + t.text());
        check(t.its() == had, "nothing was sent");
        M.taken = false;
        r.click(t.named("TRY AGAIN"));
        t.rest();
        r.run(300.0);
        t.rest();
        check(t.toSend() == 1, "free again: K5 is still to go: " + juce::String(t.toSend()) + " " + t.words());
        r.click(t.sign->button());
        check(t.ends() && t.now().sent, "sent: " + t.text());
    });

    // ---- the window shut as it goes, opened again: at the sending, at the question; the exchange is the plugin's, not the window's
    part("shut", [&] {
        for (const auto when : { Fm1Link::Sending, Fm1Link::Asking }) {
            const auto had = t.its();
            t.kickHere(when == Fm1Link::Sending ? 13 : 14, 4);
            t.rest();
            const auto want = t.here(had);
            t.pressed(0);
            check(r.until(2000.0, [&] { return t.button().contains("NOW"); }), "changed here, said so in the window opened again: " + t.words());   // (looked at a few times a second)
            r.click(t.sign->button());
            check(r.until(30000.0, [&] { return p.link.where() == when; }), "it goes: " + t.text());
            t.shut();
            msg([&] { p.windowOpen(false); });
            t.pressed(1);
            check(r.until(60000.0, [&] { return ! p.desk.busy() && ! p.link.busy(); }), "it ends without the window");
            msg([&] { p.windowOpen(true); });
            t.open();
            t.rest();
            check(t.its() == want, "sent to its end: " + t.text());
            check(t.now().at == At::Done || t.now().at == At::Same, "said as the window opens: " + t.words());
            check(t.rows() == 0 && t.kept(had), "nothing differs, what it had is kept");
        }
    });

    // ---- the same thing done twice in a row (two steps of UNDO of one name), a send between them: the second is seen too
    part("alike", [&] {
        for (const int from : { 13, 14 }) {
            t.kickHere(from, 4);
            check(r.until(6000.0, [&] { return t.button().contains("SEND 1 NOW"); }), "K5 changed" + juce::String(from == 14 ? " again, the same way" : "") + ": said: " + t.words());
            r.click(t.sign->button());
            check(t.ends() && t.now().sent, "sent: " + t.text());
        }
        using E = Fm1Ear::At;
        msg([&] { p.fm1Ear->on(); });
        for (const int from : { 13, 14 }) {
            check(r.until(15000.0, [&] { return p.fm1Ear->now().at == E::Ready || p.fm1Ear->now().at == E::Heard; }), "heard as on the FM-1");
            t.kickHere(from, 4);
            check(r.until(4000.0, [&] { return p.fm1Ear->now().at == E::Making; }), "and made again after each change");
        }
        msg([&] { p.fm1Ear->off(); });
    });

    // ---- another FM-1 plugged in, or this one changed, while no window is open: nothing is said the same that isn't
    part("swap", [&] {
        t.shut();
        msg([&] { p.windowOpen(false); });
        r.run(200.0);
        M.plugged = false;
        r.run(1600.0);
        t.kickThere(6, 11);
        M.plugged = true;
        r.run(400.0);
        msg([&] { p.windowOpen(true); });
        t.open();
        r.run(600.0);
        t.rest();
        const auto n = t.now();
        check(! (n.at == At::Same && n.act == Fm1State::Act::Nothing), "changed while nobody looked: not said the same: " + n.word + " / " + n.line);
    });

    // ---- another project opened in the middle: what was shown goes, or nothing does; what is there stays; nobody says they are the same
    part("project", [&] {
        juce::MemoryBlock other;
        const auto knew = t.its();                           // (its own last exchange, saved in it)
        t.kickHere(3, 9);
        t.rest();
        msg([&] { p.getStateInformation(other); });
        const auto put = [&] { msg([&] { p.setStateInformation(other.getData(), (int) other.getSize()); }); };
        struct Way { const char* name; D::Way way; bool sends; };
        for (const Way& w : { Way { "SEND ALL", D::Way::SendAll, true }, Way { "SEND K5", D::Way::SendKick, true }, Way { "GET ALL", D::Way::GetAll, false }, Way { "GET K12", D::Way::GetKick, false } })
            for (const auto when : { Fm1Link::Reading, Fm1Link::Sending }) {
                if ((! w.sends || ! whole) && when == Fm1Link::Sending) continue;
                if (! whole && w.way != D::Way::SendAll) continue;
                t.start();
                t.kickHere(13, 4);
                t.kickThere(6, 11);
                t.read();
                msg([&] { t.page->prepare({ w.way, w.sends ? 4 : 11 }); });
                check(r.until(8000.0, [&] { return t.page->lists().ok && t.page->lists().way == w.way; }), juce::String(w.name) + ": what goes");
                const auto had = t.its();
                juce::MemoryBlock shown;
                msg([&] { if (t.page->lists().out) shown = *t.page->lists().out; });
                r.click(t.sign->button());
                if (w.way != D::Way::GetKick) check(r.until(20000.0, [&] { return p.link.where() == when; }), "it goes");
                put();
                const auto opened = t.here(had);
                t.ends();
                const auto now = t.its();
                const juce::String of = juce::String(w.name) + (when == Fm1Link::Reading ? ", a project opened as it is read: " : ", a project opened as it goes: ");
                check(t.same(now, had) || (w.sends && t.same(now, shown)), of + "it has what it had, or what was shown: " + t.differ(now, had) + " / " + t.differ(now, shown) + ": " + t.text());
                if (w.way != D::Way::GetKick) check(t.here(had) == opened, of + "the project opened is as it was: " + t.differ(t.here(had), opened) + ": " + t.text());
                bool same_ = false;
                msg([&] { juce::String day; auto e = p.fm1State->lastExchange(day); same_ = e == nullptr || *e == knew; });
                if (w.way != D::Way::GetKick) check(same_, of + "no exchange is remembered that the project never had");
            }
    });

    // ---- two plugins, one FM-1: the second is told, the first goes on; then the second sends its own
    part("two", [&] {
        const auto had = t.its();
        std::unique_ptr<P> q;
        msg([&] { q = std::make_unique<P>(); q->prepareToPlay(44100.0, 256); q->setController(false); q->link.use(std::make_unique<Wire>()); });
        t.kickHere(13, 4);
        t.rest();
        const auto want = t.here(had);
        t.pressed(0);
        r.click(t.sign->button());
        check(t.is(At::Sending), "the first sends");
        for (int i = 0; i < 3; ++i) {
            msg([&] { if (i == 0) q->desk.sendAll(); else if (i == 1) q->desk.read(); else q->fm1Live->on(); });
            const double from = nowMs();
            check(r.until(8000.0, [&] { return ! q->desk.busy(); }) && q->desk.failed && q->desk.text.contains("Another LOAF BREAKER"), "the second is told who has it: " + q->desk.text);
            if (std::getenv("LB_MARKS")) std::printf("  told in %.1f s, the first at %d\n", (nowMs() - from) * 0.001, (int) p.link.where());
        }
        t.pressed(1);
        check(t.ends() && t.its() == want, "the first isn't troubled: " + t.text());
        msg([&] { q->putKicksVst({ q->kickRead(nullptr, 15) }, { 9 }); q->desk.sendAll(); });
        M.asked = -1.0e9;
        check(r.until(60000.0, [&] { return ! q->desk.busy(); }) && ! q->desk.failed, "then the second: " + q->desk.text);
        check(t.kept(want), "what the first had put there is kept");
        t.read();
        check(t.rows() > 0 && t.now().at == At::Moved, "the first sees it has moved there: " + t.words());
        msg([&] { q.reset(); });
        // a plugin taken out of the DAW in the middle: the FM-1 has what it had, and is read again by the other at once
        for (const auto when : { Fm1Link::Reading, Fm1Link::Sending, Fm1Link::Asking }) {
            const auto now = t.its();
            msg([&] { q = std::make_unique<P>(); q->prepareToPlay(44100.0, 256); q->setController(false); q->link.use(std::make_unique<Wire>()); });
            t.pressed(0);
            msg([&] { q->putKicksVst({ q->kickRead(nullptr, 14) }, { 10 }); q->desk.sendAll(); });
            check(r.until(30000.0, [&] { return q->link.where() == when; }), "the other one's on its way");
            msg([&] { q.reset(); });
            t.pressed(2);
            t.read();
            for (int i = 0; i < 6 && p.desk.failed; ++i) { r.run(700.0); t.read(); }
            check(! p.desk.failed && t.its() == now, "a plugin taken out in the middle: it is read, as it was: " + t.text());
            check(t.kept(now), "and kept");
        }
        t.pressed(1);
    });

    // ---- no dated copy can be written (a full disk, a folder that isn't one's own): nothing goes over what it has
    part("copy", [&] {
        t.kickHere(13, 4);
        t.rest();
        const auto had = t.its();
        const auto dir = D::backups(), aside = D::home().getChildFile("aside");
        dir.moveFileTo(aside);
        dir.replaceWithText("not a folder");
        r.click(t.sign->button());
        t.ends();
        check(t.its() == had, "no copy, nothing sent: " + t.text());
        check(p.desk.failed && t.text().contains("copy"), "and said: " + t.text());
        r.click(t.named("READ AGAIN"));
        t.ends();
        check(! t.text().contains("a dated copy kept"), "a reading doesn't say kept what isn't: " + t.text());
        msg([&] { p.fm1Live->on(); });
        r.until(20000.0, [&] { return ! p.desk.busy(); });
        r.run(100.0);
        juce::String live;
        msg([&] { live = p.fm1Live->now().text; });
        check(! p.fm1Live->isOn(), "LIVE doesn't start without it: " + live);
        msg([&] { p.fm1Live->off(); });
        t.rest();
        dir.deleteFile();
        aside.moveFileTo(dir);
        t.read();
        r.click(t.sign->button());
        check(t.ends() && t.now().sent, "the folder back: sent: " + t.text());
        check(t.kept(had), "with its copy");
    });

    // ---- LIVE and AS ON THE FM-1 in the middle of it all
    part("live", [&] {
        const auto had = t.its();
        // heard as on the FM-1 while it is sent
        t.kickHere(13, 9);
        t.rest();
        const auto want = t.here(had);
        r.click(t.named("HEAR IT AS THE FM-1 WILL"));
        r.click(t.sign->button());
        check(t.is(At::Sending), "sent as it is heard");
        r.click(t.named("HEAR IT AS THE FM-1 WILL"));
        r.run(50.0);
        r.click(t.named("HEAR IT AS THE FM-1 WILL"));
        msg([&] { p.fm1Live->on(); });
        check(! p.fm1Live->isOn(), "LIVE waits for its end");
        check(t.ends() && t.its() == want, "all of it there: " + t.text());
        msg([&] { p.fm1Ear->off(); });
        // LIVE: a send refused, the FM-1 as it was; the cable pulled in it; the project changed under it
        msg([&] { t.page->show(Fm1Panel::Machine); });
        r.run(80.0);
        r.click(t.named("LIVE"));
        using L = Fm1Live::At;
        check(r.until(20000.0, [&] { return p.fm1Live->now().at == L::Same; }), "LIVE: " + [&] { juce::String s; msg([&] { s = p.fm1Live->now().text; }); return s; }());
        msg([&] { p.desk.sendAll(); });
        r.run(50.0);
        check(p.desk.failed && ! p.desk.busy() && p.fm1Live->isOn(), "a send asked in LIVE: told: " + t.text());
        juce::MemoryBlock other;
        msg([&] { p.getStateInformation(other); });
        const auto flash = t.its();
        int k = 0;
        msg([&] { lb_list_t l {}; p.listFm1(nullptr, l); k = l.kick_live; });
        t.kickHere(k == 13 ? 12 : 13, k);
        r.run(500.0);
        msg([&] { p.setStateInformation(other.getData(), (int) other.getSize()); });
        r.run(500.0);
        check(t.its() == flash, "a project opened in LIVE writes nothing it saves");
        M.plugged = false;
        check(r.until(8000.0, [&] { return ! p.fm1Live->isOn(); }), "pulled in LIVE: it ends");
        M.plugged = true;
        r.until(8000.0, [&] { return p.fm1State->now().at != At::None; });
        t.rest();
        check(t.its() == flash, "its saves are as they were");
    });

    // ---- a request as the plugin's own question goes on: it waits, whichever it is, and one alone
    part("behind", [&] {
        const auto had = t.its();
        t.kickHere(13, 4);
        t.rest();
        const auto want = t.here(had);
        bool looking = false;
        msg([&] { t.page->prepare({ D::Way::SendAll }); });
        r.until(8000.0, [&] { return t.page->lists().ok; });
        msg([&] { p.fm1State->ask(); looking = p.link.where() == Fm1Link::Looking; t.page->go(); check(p.desk.busy(), "SEND ALL waits its turn"); p.fm1Live->on(); check(! p.fm1Live->isOn(), "LIVE is told: " + p.fm1Live->now().text); });
        check(looking, "the plugin asks by itself");
        check(t.ends() && t.same(t.its(), want), "then it goes: " + t.text());
        // the window shut, the project changed, the cable pulled as it waits
        t.kickHere(14, 4);
        t.rest();
        msg([&] { p.fm1State->ask(); p.desk.sendAll(); });
        M.plugged = false;
        check(t.ends(20000.0) && p.desk.failed, "pulled as it waits: " + t.text());
        M.plugged = true;
        r.until(8000.0, [&] { return p.fm1State->now().at != At::None; });
        t.rest();
        check(t.same(t.its(), want), "nothing sent");
        // LIVE asked for the port in it, then something sent: the one word said is the true one, LIVE isn't lost
        msg([&] { p.fm1State->ask(); bool ok = true; juce::String s; p.link.live([](bool, const juce::String&, const juce::MemoryBlock&) {}); p.desk.sendAll(); ok = ! p.desk.busy(); s = p.desk.text; check(ok && p.desk.failed, "one thing waits, not two: " + s); });
        check(r.until(8000.0, [&] { return p.link.where() == Fm1Link::Live; }), "the first that waited has it");
        msg([&] { p.link.cancel(); });
        t.rest();
        check(t.same(t.its(), want), "and nothing was sent");
    });

    // ---- the project saved, opened in another plugin: what the last exchange left is known there
    part("saved", [&] {
        t.kickHere(13, 4);
        t.rest();
        r.click(t.sign->button());
        check(t.ends() && t.now().sent, "sent");
        juce::MemoryBlock b;
        msg([&] { p.getStateInformation(b); });
        M.plugged = false;
        t.is(At::None);
        t.kickThere(6, 11);
        std::unique_ptr<P> q;
        msg([&] { q = std::make_unique<P>(); q->prepareToPlay(44100.0, 256); q->setController(false); q->link.use(std::make_unique<Wire>()); q->setStateInformation(b.getData(), (int) b.getSize()); q->windowOpen(true); });
        t.shut();
        msg([&] { p.windowOpen(false); });
        M.plugged = true;
        const auto say = [&] { return q->fm1State->now().word + " / " + q->fm1State->now().line; };
        check(r.until(8000.0, [&] { return q->fm1State->now().at == At::Same; }), "known from the project: " + say());
        check(q->fm1State->now().act == Fm1State::Act::Compare, "as of then, not of now");
        msg([&] { q->desk.read(); });
        r.until(20000.0, [&] { return ! q->desk.busy() && q->fm1State->still(); });
        check(r.until(4000.0, [&] { return q->fm1State->now().at == At::Moved && q->fm1State->now().there.size() == 1; }), "its kick 12, changed since, is told: " + say());
        msg([&] { q->windowOpen(false); q.reset(); p.windowOpen(true); });
        t.open();
    });

    // ---- a CUSTOM facing everybody's plugin: its breaks are its own, a pattern's break isn't the same one there: said before anything goes or comes
    part("custom", [&] {
        if (p.ownEdition()) return;
        M.plugged = false;
        t.is(At::None);
        M.custom = true, M.plugged = true;
        check(r.until(8000.0, [&] { return p.fm1State->now().edition == 2; }), "a CUSTOM, known");
        t.read();
        const auto had = t.its();
        msg([&] { p.hand("STEPS", [](Core& k) { for (int s = 0; s < 64; s += 4) k.step(1, 0, s, 0, 0); return true; }); });
        t.kickHere(13, 4);
        t.rest();
        for (const auto& a : { D::Ask { D::Way::SendPattern, 0 }, D::Ask { D::Way::SendAll }, D::Ask { D::Way::GetPattern, 0 }, D::Ask { D::Way::SendKick, 4 } }) {
            juce::String s;
            msg([&] { p.desk.prepare(a, [&](const D::Lists& l) { s = l.changed.joinIntoString("; "); }); });
            const bool says = s.contains("CUSTOM");
            check(says == (a.way != D::Way::SendKick), "its breaks said not to be these: " + s);
        }
        check(t.its() == had, "nothing written");
        M.plugged = false;
        t.is(At::None);
        M.custom = false, M.plugged = true;
        r.until(8000.0, [&] { return p.fm1State->now().edition == 1; });
    });

    // ---- an FM-1 on an older firmware: its objects shorter (a kick's newer settings, the last of its save, not there): one kick sent, all the rest of it to the byte
    part("older", [&] {
        struct Old { const char *name, *id; std::map<int, int> to; };
        // (its lengths, sizeof in each release's own app.c: KFXM 16, DX 17, KX2 18, KLAB and set2 19)
        for (const Old& o : { Old { "0.9.137", "FM-1_2623021037", { { 16, 3256 }, { 17, 772 }, { 18, 2312 }, { 19, 3800 } } },
                              Old { "0.9.112", "FM-1_2623021012", { { 16, 2964 }, { 17, 772 }, { 18, 2172 }, { 19, 3552 } } },
                              Old { "0.9.82", "FM-1_2623020982", { { 16, 2964 }, { 17, 772 }, { 18, 2172 }, { 19, 136 } } } }) {
            t.start();
            const auto old = shorter(t.plain, o.to);
            M.plugged = false;
            t.is(At::None);
            itself([&] { M.keeps = o.to; });
            { const juce::ScopedLock sl(M.c); M.id = o.id; }
            M.older = true, M.plugged = true;
            check(r.until(8000.0, [&] { return p.fm1State->now().version == o.name; }), juce::String(o.name) + ": known: " + p.fm1State->now().version);
            t.becomes(old);
            t.read();
            const juce::String of = juce::String(o.name) + ": ";
            check(t.its() == old, of + "it reads, nothing changes on it");
            juce::StringArray differ;
            msg([&] { for (auto& q : t.page->sides().rows) if (q.apart) differ.add(q.name); });
            std::printf("  %s: %s | %s\n", o.name, differ.joinIntoString(", ").toRawUTF8(), t.words().toRawUTF8());
            t.kickHere(13, 4);
            t.rest();
            msg([&] { t.page->prepare({ D::Way::SendKick, 4 }); });
            juce::String why;
            check(r.until(8000.0, [&] { why = t.page->lists().what; return t.page->lists().ok; }), of + "K5 to it: " + why);
            juce::String less;
            msg([&] { less = t.page->lists().changed.joinIntoString(" | "); });
            check(less.contains("older") && less.contains("K5"), of + "what it can't keep of it is said before: " + less);
            r.click(t.sign->button());
            check(t.ends() && ! p.desk.failed, of + "K5 sent: " + t.text());
            const auto now = t.its();
            check(t.text().contains("read back and checked"), of + "said as it is: " + t.text());
            { const auto k = t.kick(&now, 4), w = t.kick(nullptr, 4), had = t.kick(&old, 4); check(std::memcmp(k.begin() + 8, w.begin() + 8, 100) == 0 && k != had, of + "it has it"); }
            check(t.differ(old, now) == "K5", of + "nothing else moved: " + t.differ(old, now));
            check(t.kept(old), of + "what it had is kept, as it was");
            // (a pattern's own KICK and BREAK, 24 Dec 2026: this firmware has no place for them, and nothing said so)
            juce::MemoryBlock saved;
            msg([&] { p.getStateInformation(saved); });
            msg([&] { p.hand("OWN", [](Core& k) { return k.patOwn(0, 0, 5) + k.patOwn(0, 1, 2) > 0; }); });
            t.rest();
            for (const bool step : { false, true }) {
                if (step) { msg([&] { p.hand("STEPS", [](Core& k) { for (int s = 1; s < 32; s += 6) k.step(1, 0, s, 0, 0); return true; }); }); t.rest(); }
                juce::String s;
                msg([&] { p.desk.prepare({ D::Way::SendPattern, 0 }, [&s](const D::Lists& l) { s = l.what + " | " + l.changed.joinIntoString(" | "); }); });
                r.until(6000.0, [&] { return s.isNotEmpty(); });
                check((s.contains("P1's KICK, BREAK") || s.contains("TOO OLD")) && ! s.contains("isn't on the FM-1"), of + (step ? "P1 to it, its own KICK and BREAK said lost before" : "P1, nothing else of it new: its own KICK and BREAK said lost") + ": " + s);
            }
            msg([&] { t.page->prepare({ D::Way::SendAll }); });
            r.until(8000.0, [&] { return t.page->lists().ok; });
            msg([&] { less = t.page->lists().changed.joinIntoString(" | "); });
            check(less.contains("P1's KICK, BREAK"), of + "SEND ALL: the same said: " + less);
            msg([&] { p.setStateInformation(saved.getData(), (int) saved.getSize()); });
            t.rest();
            if (! whole) break;
            msg([&] { t.page->prepare({ D::Way::PutBack }); });
            r.until(8000.0, [&] { return t.page->lists().ok; });
            r.click(t.sign->button());
            check(t.ends() && t.its() == old, of + "put back, to the byte: " + t.text());
            msg([&] { t.page->prepare({ D::Way::SendAll }); });
            r.until(8000.0, [&] { return t.page->lists().ok; });
            r.click(t.sign->button());
            check(t.ends() && ! p.desk.failed, of + "SEND ALL: " + t.text());
            juce::StringArray kicks;
            msg([&] { for (auto& q : t.page->sides().rows) if (q.apart && q.kind != 0) kicks.add(q.name); });
            check(kicks.isEmpty(), of + "the same on both, but what a kick can't keep there: " + kicks.joinIntoString(", "));
        }
        // (its firmware is today's, its save still the older one's: nobody pressed SAVE on it since the update; it isn't said to be older)
        t.start();
        const auto old = shorter(t.plain, { { 16, 3256 } });
        M.plugged = false;
        t.is(At::None);
        itself([&] { M.keeps.clear(); });
        { const juce::ScopedLock sl(M.c); M.id = "FM-1_2623022001"; }
        M.older = false, M.plugged = true;
        check(r.until(8000.0, [&] { return p.fm1State->now().version == "1.0.1"; }), "updated: known: " + p.fm1State->now().version);
        t.becomes(old);
        t.read();
        msg([&] { p.hand("OWN", [](Core& k) { return k.patOwn(0, 0, 5) + k.patOwn(0, 1, 2) > 0; }); });
        t.rest();
        juce::String s;
        msg([&] { p.desk.prepare({ D::Way::SendPattern, 0 }, [&s](const D::Lists& l) { s = l.what + " | " + l.changed.joinIntoString(" | "); }); });
        r.until(6000.0, [&] { return s.isNotEmpty(); });
        check(s.contains("P1's KICK, BREAK") && s.contains("Press SAVE on it") && ! s.contains("older") && ! s.contains("isn't on the FM-1"), "updated, nothing saved since: said as it is: " + s);
    });
    return 0;
}
int go(const juce::StringArray&)
{
    const auto home = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("lbwin-" + juce::String::toHexString(juce::Random::getSystemRandom().nextInt()));
    home.createDirectory();
    Desk::homeAt = home;
    Fm1Link::patience = 1.0 / FAST;
    M.plugged = false;
    const int e = run();
    Desk::homeAt = juce::File();
    Fm1Link::patience = 1.0;
    home.deleteRecursively();
    return e;
}
wins::Test test { "link", go };
}
#endif
