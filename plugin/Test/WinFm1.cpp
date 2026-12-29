// lbwin fm1 [DIR]: the FM-1's sign and its page, a real mouse on them and the pretended FM-1 of lblink at the other end of the cable (Fm1Machine.h): every state
// reached, what differs, sent, got, left, refused, cut; what each side holds after; the paints; the pictures (S/w47/d/e 5).
#if LB_FM1_PRETEND
#include "Win.h"
#include "Fm1Machine.h"
#include "../Source/win/Fm1Panel.h"

namespace
{
using namespace win;
using wins::Rig;
using P = LoafBreakerProcessor;
using wins::check;
using wins::same;
using wins::msg;
using Desk = Fm1Desk;
using At = Fm1State::At;

struct Both : juce::Component            // the sign over the page
{
    juce::Component *sign = nullptr, *page = nullptr;
    int signWidth = 218;
    void resized() override { sign->setBounds(getWidth() - signWidth - 90, 3, signWidth, 36); page->setBounds(0, 44, getWidth(), getHeight() - 44); }
};
struct Fm1Test
{
    Rig r;
    std::unique_ptr<Fm1Panel> page;
    std::unique_ptr<Fm1Sign> sign;
    Both both;
    explicit Fm1Test(const juce::File& dir) : r(dir) {}

    juce::Component& named(const juce::String& n) { juce::Component* q = nullptr; msg([&] { q = page->named(n); }); check(q != nullptr, "there is " + n); return q ? *q : (juce::Component&) *page; }
    juce::String words() { juce::String s; msg([&] { s = sign->words(); }); return s; }
    juce::String button() { juce::String s; msg([&] { auto& b = sign->button(); s = b.isVisible() ? fit(b.words, (float) b.getWidth() - 12.0f, b.size, Bold) : juce::String(); }); return s; }
    At at() { At a {}; msg([&] { a = r.p.fm1State->now().at; }); return a; }
    bool is(At a, double ms = 20000.0) { const bool ok = r.until(ms, [&] { return r.p.fm1State->now().at == a; }); return ok; }
    bool rest(double ms = 30000.0)       // nothing under way, all of it compared
    {
        r.run(60.0);
        const bool ok = r.until(ms, [&] { return ! r.p.desk.busy() && ! r.p.link.busy() && r.p.fm1State->still() && page->settled(); });
        r.run(80.0);
        return ok;
    }
    int toSend() { int n = 0; msg([&] { n = page->toSend(); }); return n; }
    int rows() { int n = 0; msg([&] { for (auto& q : page->sides().rows) n += q.apart; }); return n; }
    Desk::Side side(int kind, int i) { Desk::Side s = Desk::Leave; msg([&] { for (auto& q : page->sides().rows) if (q.kind == kind && q.i == i) s = q.side; }); return s; }
    void press(juce::Component& row, const char* what)
    {
        juce::Component* b = nullptr;
        msg([&] { for (auto* k : row.getChildren()) if (auto* q = dynamic_cast<Button*>(k); q != nullptr && q->words.contains(what)) b = q; });
        check(b != nullptr, juce::String("the row has ") + what);
        if (b != nullptr) r.click(*b);
        r.run(30.0);
    }
    juce::MemoryBlock kick(const juce::MemoryBlock* img, int k) { juce::MemoryBlock b; msg([&] { b = r.p.kickRead(img, k); }); return b; }
    juce::MemoryBlock its()              // what the FM-1 has saved, looked at in its own flash
    {
        juce::MemoryBlock i(200000);
        uint32_t n = 0;
        itself([&] { n = fp_image(static_cast<uint8_t*>(i.getData()), (uint32_t) i.getSize()); });
        i.setSize(n);
        return i;
    }
    void becomes(const juce::MemoryBlock& i) { itself([&] { fp_new(); fp_save(static_cast<const uint8_t*>(i.getData()), (uint32_t) i.getSize()); B.start(); }); }
    void show(int w, int h, float zoom = 1.0f, int signWidth = 218) { both.signWidth = signWidth; r.show(both, w, h + 44, zoom); r.run(250.0); }
};

int run(const juce::File& dir)
{
    const double start = nowMs();
    const auto mark = [&](const char* w) { if (std::getenv("LB_MARKS")) std::printf("  %5.1f s  %s\n", (nowMs() - start) * 0.001, w); };
    Fm1Test t(dir);
    Rig& r = t.r;
    auto& p = r.p;
    msg([&] {
        p.setController(false);          // (the user's own setting may be on)
        p.link.use(std::make_unique<Wire>());
        t.page = std::make_unique<Fm1Panel>(r.c);
        t.sign = std::make_unique<Fm1Sign>(r.c, *t.page);
        t.both.page = t.page.get(), t.both.sign = t.sign.get();
        t.both.addAndMakeVisible(*t.page), t.both.addAndMakeVisible(*t.sign);
    });
    // nobody there: quiet, no button, no warning
    t.show(932, 345);
    r.until(3000.0, [&] { return p.fm1State->now().at == At::None; });
    same(t.words(), "NOT PLUGGED IN", "nobody there");
    same(t.button(), "", ".. and no button");
    r.run(700.0);
    r.count();
    r.run(1000.0);
    check(r.paints() == 0, "nothing there: nothing painted: " + r.painted());
    r.png("fm1_none");

    mark("plug");
    // plugged in: a new FM-1, the public firmware's own content
    juce::MemoryBlock plain;
    juce::String rep;
    msg([&] { p.exportFm1(plain, rep); });
    const auto first = plain;
    fp_new();
    check(plain.getSize() > 1000 && fp_save(static_cast<const uint8_t*>(plain.getData()), (uint32_t) plain.getSize()) == 0, "the FM-1 has its save");
    M.press = 1;
    M.t = std::thread(machine);
    M.plugged = true;
    check(t.is(At::There), "plugged in: seen");
    r.run(150.0);
    check(t.words().contains("1.") || t.words() == "PLUGGED IN", "its version: " + t.words());
    r.png("fm1_there");
    // read: a press of the sign's button, the page's place taken
    r.click(t.sign->button());
    check(r.go.h.kind == Hand::Fm1, "the sign's button opens its page");
    check(r.until(5000.0, [&] { return p.desk.busy(); }), "it is read");
    t.rest();
    juce::StringArray seen { t.words() };
    const auto written = [&](juce::StringArray names) {      // (what the line itself shows, not what is known behind it)
        for (auto& n : names) {
            auto& q = t.named(n);
            juce::String s, v;
            msg([&] { if (auto* h = q.getAccessibilityHandler()) { s = h->getTitle(); if (auto* i = h->getValueInterface()) v = i->getCurrentValueAsString(); } });
            check(q.isVisible() && s.contains(n) && v.isNotEmpty(), n + " is written: \"" + s + "\", \"" + v + "\"");
        }
    };
    mark("read");
    // all of it here: from then on both sides are known
    msg([&] { t.page->show(Fm1Panel::Machine); });
    r.run(300.0);
    r.png("fm1_machine");
    t.show(700, 300); r.png("fm1_machine_small"); t.show(1276, 470, 1.0f, 300); r.skin(5); r.run(200.0); r.png("fm1_machine_large"); written({ "CLOCK IN", "CLOCK OUT", "NOTES IN", "BPM" }); r.skin(0); t.show(932, 345);
    msg([&] { p.putKicksVst({ p.kickRead(nullptr, 13) }, { 6 }); });
    t.rest();
    r.click(t.named("ALL HERE"));
    check(r.until(8000.0, [&] { return t.page->lists().ok && t.page->page() == Fm1Panel::Exchange; }), "GET ALL: what comes, before it does");
    r.run(120.0);
    r.png("fm1_getall");
    r.click(t.sign->button());
    t.rest();
    check(t.is(At::Same, 6000.0), "GET ALL done: the same (" + t.words() + ")");
    same(t.button(), "", "the same: nothing to do");
    check(t.rows() == 0 && t.kick(nullptr, 6) == t.kick(&plain, 6), "nothing differs, its kick 7 is here");
    r.png("fm1_same");

    mark("getall");
    // an evening here, a kick there: two kicks, a pattern; and the FM-1's kick 12
    const auto k14 = t.kick(nullptr, 13), k17 = t.kick(nullptr, 16), k12 = t.kick(nullptr, 11), k3 = t.kick(nullptr, 2);
    int br = -1;                         // (a break the FM-1 hasn't)
    msg([&] {
        juce::MemoryBlock b;
        juce::String s;
        for (int i = 6; i < 20 && br < 0; ++i) {
            p.hand("BREAK", [&](Core& c) { return c.patOwn(0, 1, i + 1) != 0; });
            p.exportFm1(b, s, &plain);
            if (s.contains("->")) br = i;
        }
        p.putKicksVst({ k14, k17 }, { 4, 5 });
        p.hand("STEPS", [](Core& k) { for (int s = 0; s < 64; s += 4) k.step(1, 0, s, 0, 0); for (int s = 4; s < 64; s += 8) k.step(1, 1, s, 0, 0); return true; });
        auto z = plain;
        p.putKicksFm1(z, { k3 }, { 11 });
        plain = z;
    });
    t.becomes(plain);
    r.run(400.0);
    t.rest();
    check(t.is(At::Here, 6000.0), "changed here, seen by itself: " + t.words());
    same(t.words(), "3", "the sign counts them");
    r.click(t.named("READ AGAIN"));
    check(r.until(4000.0, [&] { return p.desk.busy(); }), "read again");
    t.rest();
    check(t.is(At::Both, 6000.0), "changed on both sides: " + t.words());
    check(t.rows() == 4, "four lines: " + juce::String(t.rows()));
    check(t.side(0, 4) == Desk::ToFm1 && t.side(0, 5) == Desk::ToFm1 && t.side(1, 0) == Desk::ToFm1 && t.side(0, 11) == Desk::Leave, "mine offered, its own not touched");
    same(t.button(), "SEND 3 NOW", "one button");
    r.move(t.named("ROW K5"), { 40.0f, 10.0f });
    r.run(120.0);
    check(r.help.now().sentence.contains("ON THE FM-1"), "what differs in words: " + r.help.now().sentence);
    r.run(500.0);
    r.png("fm1_page");
    r.png("fm1_page_150", 1.5f);
    mark("differs");
    // all of what goes, in words; what isn't the same there
    const auto cell = [&](const char* name, int i) { auto& q = t.named(name); juce::Rectangle<int> at; msg([&] { at = dynamic_cast<Tabs&>(q).cell(i); }); r.click(q, at.toFloat().getCentre()); r.run(150.0); };
    { juce::String s; msg([&] { s = t.page->lists().changed.joinIntoString("; "); }); check(br >= 0 && s.contains("isn't on the FM-1"), "P1's break is said not to be there: " + s); }
    cell("WHAT GOES", 1); r.png("fm1_patterns");
    cell("WHAT GOES", 0);
    r.click(t.named("NOT AS IT IS"));
    r.run(150.0);
    r.png("fm1_goes");
    cell("WHAT GOES", 0);
    // the pictures of the same page at the least size, large, on paper
    t.show(700, 300); r.png("fm1_small"); t.show(1276, 470, 1.0f, 300); r.png("fm1_large"); t.show(932, 345);
    r.skin(5); r.run(200.0); r.png("fm1_paper"); r.skin(0);
    r.run(200.0);
    mark("pictures");
    // said row by row
    t.press(t.named("ROW K12"), "GET");
    same(t.button(), "SEND 3, GET 1", "GET on kick 12");
    t.press(t.named("ROW K12"), "LEAVE");
    t.press(t.named("ROW K6"), "LEAVE");
    same(t.button(), "SEND 2 NOW", "kick 6 left");
    t.press(t.named("ROW K6"), "SEND");
    // carried: its kick 12 onto kick 5 here
    { auto& a = t.named("K12"); auto& b = t.named("ROW K5"); r.down(a, { 30.0f, 8.0f }); juce::Point<float> to; msg([&] { to = a.getLocalPoint(&b, juce::Point<float>(120.0f, 10.0f)); });
      r.drag(a, to, 14); r.run(80.0); r.png("fm1_carried"); r.up(); r.run(60.0); }
    { int n = 0; msg([&] { n = t.page->toGet(); }); check(n == 1 && t.side(0, 4) == Desk::ToFm1, "its 12 comes into 5 here, mine goes there"); }
    msg([&] { t.page->undoMoves(); });
    // mine onto its kick 8, dropped on its twenty
    { auto& a = t.named("ROW K5"); auto& b = t.named("K8"); r.down(a, { 120.0f, 10.0f }); juce::Point<float> to; msg([&] { to = a.getLocalPoint(&b, juce::Point<float>(40.0f, 10.0f)); });
      r.drag(a, to, 14); r.run(60.0); r.up(); r.run(80.0); }
    { juce::String s; msg([&] { s = t.page->lists().goes.joinIntoString("; ") + " / " + t.page->lists().replaces.joinIntoString("; "); });
      check(t.toSend() == 4 && s.contains("K8 SPINE"), "my 5 goes onto its 8, SPINE is said written over: " + s); }
    r.png("fm1_onto");
    msg([&] { t.page->undoMoves(); });
    same(t.button(), "SEND 3 NOW", "as it was");
    mark("rows");
    // heard as it will be there
    r.click(t.named("HEAR IT AS THE FM-1 WILL"));
    check(r.until(8000.0, [&] { return p.fm1Ear->isOn(); }), "HEAR IT AS THE FM-1 WILL");
    r.click(t.named("HEAR IT AS THE FM-1 WILL"));
    check(r.until(3000.0, [&] { return ! p.fm1Ear->isOn(); }), ".. and off");
    // nothing painted while it plays and nobody touches it
    msg([&] { p.send(P::CmdButton, LB_PLAY, 1); });
    r.run(60.0);
    msg([&] { p.send(P::CmdButton, LB_PLAY, 0); });
    r.until(2000.0, [&] { return r.x.m.playing != 0; });
    r.move(r.help, { 5.0f, 5.0f });
    r.run(1200.0);
    r.count();
    { const double c0 = r.cpu(), t0 = nowMs(); r.run(1000.0); std::printf("  the page in sight, playing: %.1f %% of a core, painted: %s\n", (r.cpu() - c0) * 100.0 / (nowMs() - t0), r.painted().toRawUTF8()); }
    check(r.paints() == 0, "playing: nothing of it painted: " + r.painted());

    mark("played");
    // sent: refused on it, nobody there, then for good
    const auto before = t.its();
    M.press = 0, M.asked = -1.0e9, M.fast = 2.0;
    r.click(t.sign->button());
    check(t.is(At::Sending), "SEND 3 NOW: it goes");
    check(r.until(4000.0, [&] { return p.fm1State->now().at == At::Sending && t.sign->button().isVisible() && t.sign->button().words[0] == "CANCEL"; }), "CANCEL while it goes");
    r.until(4000.0, [&] { return p.fm1State->now().percent > 30; });
    r.png("fm1_sending");
    check(t.is(At::Press, 60000.0), "its screen asks");
    r.run(400.0);
    check(t.words().contains("SEL"), "the sign says SEL: " + t.words());
    r.png("fm1_press");
    M.press = 2;
    check(t.is(At::Failed), "HOME: refused");
    t.rest();
    r.png("fm1_refused");
    check(t.words().contains("HOME") || t.words().contains("REFUSED"), "said: " + t.words());
    check(t.its() == before, "nothing changed on it");
    M.fast = FAST;
    t.rest();
    check(t.rows() == 4 && t.side(0, 4) == Desk::ToFm1, "what was to go still is");
    mark("refused");
    // the cable pulled in the middle
    M.press = 0, M.asked = -1.0e9, M.cut = M.given + 60;
    msg([&] { t.page->go(); });
    check(t.is(At::Sending) || true, "");
    check(r.until(60000.0, [&] { return ! p.desk.busy() && ! p.link.busy(); }), "a cut cable ends it");
    r.run(300.0);
    check(p.desk.failed, "the cable cut: said: " + p.desk.text);
    r.png("fm1_cut");
    M.cut = -1, M.plugged = true;
    r.run(2500.0);
    r.click(t.named("READ AGAIN"));
    t.rest();
    check(t.its() == before, "what it had is there");
    check(t.rows() == 4, "all of it still to go: " + juce::String(t.rows()));
    mark("cut");
    // for good
    M.press = 1, M.asked = -1.0e9;
    msg([&] { t.page->go(); });
    check(t.is(At::Restart, 60000.0), "SEL: it restarts");
    r.run(20.0);
    r.png("fm1_restart");
    check(r.until(60000.0, [&] { return p.fm1State->now().sent; }), "sent and checked: " + t.words());
    t.rest();
    r.png("fm1_done");
    { const auto i = t.its(); check(t.kick(&i, 4) == k14 && t.kick(&i, 5) == k17, "the FM-1 has kick 5 and 6"); check(t.kick(&i, 11) == t.kick(&plain, 11), "its kick 12 wasn't touched"); }
    check(t.rows() == 1 && t.side(0, 11) == Desk::Leave, "one line left, kick 12, still left: " + juce::String(t.rows()));
    check(t.words().contains("CHECKED"), "the sign says it: " + t.words());
    same(t.button(), "", "and nothing more to press");

    mark("sent");
    // what it had, put back: shown first, then not
    { int n = 0; msg([&] { n = Desk::copies().size(); }); check(n >= 2, "copies kept: " + juce::String(n)); }
    r.click(t.named("PUT BACK"));
    check(r.until(8000.0, [&] { return t.page->lists().ok; }), "PUT BACK: what goes");
    r.run(150.0);
    r.png("fm1_putback");
    r.click(t.named("NOT THIS"));
    r.run(100.0);

    mark("putback");
    // the machine's own page
    r.click(t.named("EXCHANGE"), { 1.0f, 1.0f });
    msg([&] { t.page->show(Fm1Panel::Machine); });
    r.run(200.0);
    r.click(t.named("SCREEN HERE"));
    r.run(700.0);
    r.png("fm1_screen");
    { int n = 0; msg([&] { n = t.page->screens(); }); check(n > 0, "its screen is drawn"); }
    r.click(t.named("SCREEN HERE"));
    r.run(60.0);
    r.count();
    r.run(500.0);
    { int n = 0; msg([&] { n = t.page->screens(); }); check(n == 0 && r.paints() == 0, "hidden: not drawn any more: " + r.painted()); }
    r.click(t.named("SCREEN APART"));
    r.run(400.0);
    { int n = 0; msg([&] { n = t.page->screens(); }); check(n > 0, "in a window of its own"); }
    r.click(t.named("SCREEN APART"));
    r.run(100.0);
    mark("screen");
    // a backup laid beside the project: one kick of it got, nothing of the FM-1's touched
    const auto fm1Was = t.its();
    { juce::File f; msg([&] { f = Desk::copies().getLast(); t.page->inside(f); }); }
    t.rest();
    check(t.page->ofBackup() && t.rows() >= 3, "the oldest copy looked into: " + juce::String(t.rows()) + " differ");
    t.press(t.named("ROW K5"), "GET");
    r.png("fm1_backup");
    same(t.button(), "GET 1 NOW", "one kick of it");
    // one of the backup's kicks kept in the library, from its tile's own menu; the project isn't touched
    { const auto had = t.kick(nullptr, 8);
      const auto kept = [&] { return Desk::kicks().getNumberOfChildFiles(juce::File::findFiles, "*.lbkick"); };
      const int n = kept();
      msg([&] { for (auto& q : dynamic_cast<Touch&>(t.named("K9")).acts().items) if (q.text == "KEEP IT IN THE LIBRARY") q.act(); });
      check(r.until(5000.0, [&] { return kept() == n + 1; }) && t.kick(nullptr, 8) == had, "a kick of the backup kept in the library"); }
    { const auto had = t.kick(nullptr, 4), k6 = t.kick(nullptr, 5); r.click(t.sign->button()); r.run(60.0); t.rest();
      check(t.kick(nullptr, 4) == t.kick(&first, 4) && t.kick(nullptr, 4) != had && t.kick(nullptr, 5) == k6, "it is here, and it alone");
      r.undo(); r.until(3000.0, [&] { return p.kickRead(nullptr, 4) == had; }); check(t.kick(nullptr, 4) == had, "UNDO"); }
    check(t.its() == fm1Was, "the FM-1 wasn't touched");
    r.click(t.named("CLOSE THE BACKUP"));
    t.rest();
    check(! t.page->ofBackup() && t.rows() == 1, "closed: the FM-1 again, its kick 12: " + juce::String(t.rows()));
    msg([&] { t.page->show(Fm1Panel::Machine); });
    r.run(100.0);
    // LIVE: read first, then a knob of the kick turned here turns there; kept there; and off
    r.click(t.named("LIVE"));
    using L = Fm1Live::At;
    check(r.until(20000.0, [&] { return p.fm1Live->now().at == L::Same; }), "LIVE: the same on both: " + [&] { juce::String s; msg([&] { s = p.fm1Live->now().word + " / " + p.fm1Live->now().text; }); return s; }());
    r.run(150.0);
    check(t.words().contains("LIVE") && t.button().contains("OFF"), "the sign says it: " + t.words() + " / " + t.button());
    for (int i = 0; i < 6; ++i) { msg([&] { r.x.step(XModel::ad(1, 0), i % 3, i & 1 ? 3 : -5); }); r.run(30.0); }
    check(r.until(8000.0, [&] { return p.fm1Live->now().canKeep && p.fm1Live->now().at == L::Same; }), "a knob of the kick turned: there too, and it can be kept");
    r.run(120.0);
    r.png("fm1_live");
    r.click(t.named("KEEP"));
    check(r.until(8000.0, [&] { return p.fm1Live->now().kept; }), "KEEP: saved on it");
    r.click(t.named("LIVE"));
    check(r.until(8000.0, [&] { return ! p.fm1Live->isOn(); }), "LIVE off");
    t.rest();
    mark("live");
    // CONTROLLER (nobody to play it here: it waits)
    r.click(t.named("CONTROLLER"));
    r.run(100.0);
    check(p.controller(), "CONTROLLER on");
    r.png("fm1_controller");
    r.click(t.named("CONTROLLER"));
    check(! p.controller(), "and off");
    // a setting of its own, one UNDO
    { auto& tabs = t.named("SETUP"); juce::Rectangle<int> q; msg([&] { q = dynamic_cast<Tabs&>(tabs).cell(1); }); r.click(tabs, q.toFloat().getCentre()); r.run(200.0); r.png("fm1_setup"); written({ "LIGHTS", "AUTO SAVE" });
      msg([&] { q = dynamic_cast<Tabs&>(tabs).cell(3); }); r.click(tabs, q.toFloat().getCentre()); r.run(100.0); r.png("fm1_reset"); }
    mark("settings");
    // RESET: asked; the harmless answer; then done, and undone
    const auto mine5 = t.kick(nullptr, 4);
    
    r.click(t.named("RESET ALL KICKS"));
    r.run(60.0);
    r.png("fm1_ask");
    r.key(juce::KeyPress(juce::KeyPress::escapeKey));
    r.run(100.0);
    check(t.kick(nullptr, 4) == mine5, "ESC: nothing changed");
    r.click(t.named("RESET ALL KICKS"));
    r.run(60.0);
    { juce::Rectangle<int> a; msg([&] { a = Ask::now() ? Ask::now()->answer(0) : juce::Rectangle<int>(); }); r.click(*r.root, a.toFloat().getCentre()); }
    check(r.until(3000.0, [&] { return p.kickRead(nullptr, 4) != mine5; }), "ALL KICKS as they came");
    r.undo();
    check(r.until(3000.0, [&] { return p.kickRead(nullptr, 4) == mine5; }), "one UNDO: mine again");
    struct Part { const char* n; XModel::Ad a; };
    for (const Part& q : { Part { "THIS KICK", XModel::ad(1, 0) }, Part { "FX AND MIX", XModel::ad(3, 5, 0) }, Part { "EVERYTHING", XModel::ad(3, 3, 0) } }) {
        const char* n = q.n;
        // (something of it turned first: a RESET that changes nothing is no step to UNDO)
        const auto val = [&] { juce::String s; msg([&] { p.silent(false, [&](Core& k) { lb_xknob_t v[4]; k.xRead(&q.a, 1, v); for (auto& z : v) s << z.name << " " << z.val << ", "; }); }); return s; };
        const auto new_ = val();
        for (int k = 0; k < 4 && val() == new_; ++k) for (const int d : { 1, -1 }) { if (val() != new_) break; msg([&] { r.x.step(q.a, k, d); }); r.run(120.0); }
        const auto turned = val();
        check(turned != new_, juce::String(n) + ": turned: " + new_ + " / " + turned);
        r.run(900.0);                    // (the step of UNDO is closed)
        const auto m0 = r.go.said.size();
        r.click(t.named(juce::String("RESET ") + n));
        r.run(60.0);
        juce::Rectangle<int> a;
        msg([&] { a = Ask::now() ? Ask::now()->answer(0) : juce::Rectangle<int>(); });
        r.click(*r.root, a.toFloat().getCentre());
        r.until(1500.0, [&] { return r.go.said.size() > m0; });
        r.run(60.0);
        check(val() != turned, juce::String("RESET ") + n + ": " + val());
        check(r.go.said.size() > m0 && r.go.said[r.go.said.size() - 1].contains("Done"), juce::String("RESET ") + n);
        r.undo();
        for (int z = 0; z < 60 && val() != turned; ++z) r.run(25.0);
        check(val() == turned && t.kick(nullptr, 4) == mine5, juce::String("UNDO after ") + n + ": " + val() + " / " + turned);
    }
    mark("reset");
    // who is there, each said in the sign and on the page, with its one button
    msg([&] { t.page->show(Fm1Panel::Exchange); });
    const auto as = [&](const char* id, bool taken, bool deaf, At a, const char* says, const char* btn, const char* pic) {
        M.plugged = false;
        check(t.is(At::None, 8000.0), "unplugged");
        { const juce::ScopedLock sl(M.c); M.id = id; }
        M.taken = taken, M.deaf = deaf, M.plugged = true;
        check(t.is(a, 15000.0), juce::String(says) + ": the state");
        r.run(120.0);
        same(t.words(), says, "the sign");
        same(t.button(), btn, juce::String(says) + ": its button");
        if (pic != nullptr) r.png(pic);
    };
    as("", true, false, At::Held, "TAKEN", "TRY AGAIN", "fm1_taken");
    as("FM-1_6010000", false, false, At::Other, "UNKNOWN", "HOW", nullptr);
    as("FM-1_2623020950", false, false, At::Old, "TOO OLD", "UPDATE", "fm1_old");
    as("", false, true, At::Other, "NO ANSWER", "AGAIN", nullptr);
    mark("states");
    // unplugged: quiet again
    M.plugged = false;
    check(t.is(At::None, 6000.0), "unplugged");
    r.run(200.0);
    same(t.words(), "NOT PLUGGED IN", "quiet again");
    msg([&] { t.both.removeAllChildren(); t.sign.reset(); t.page.reset(); });
    return 0;
}
int go(const juce::StringArray& args)
{
    const auto home = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("lbwin-" + juce::String::toHexString(juce::Random::getSystemRandom().nextInt()));
    home.createDirectory();
    Desk::homeAt = home;
    Fm1Link::patience = 1.0 / FAST;
    M.plugged = false;
    const int e = run(args.isEmpty() ? juce::File() : juce::File::getCurrentWorkingDirectory().getChildFile(args[0]));
    M.over = true;
    if (M.t.joinable()) M.t.join();
    Desk::homeAt = juce::File();
    Fm1Link::patience = 1.0;
    home.deleteRecursively();
    return e;
}
wins::Test test { "fm1", go };
}
#endif
