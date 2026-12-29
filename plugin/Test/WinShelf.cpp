// lbwin shelf [DIR]: the list at the left (win/Shelf) with a real mouse and keyboard, each gesture read back in the core; how much it paints and what it costs with 5,000
// sounds; the pictures beside the drawings (S/w47/d/e 2, 7, 8, 9, 10, 11, 12, 13).
#include "Win.h"
#include "../Source/Hear.h"
#include "../Source/OwnBreaks.h"
#include "../Source/win/LibraryPage.h"
#include <juce_audio_formats/juce_audio_formats.h>

namespace
{
using namespace win;
using wins::Rig;
using wins::P;
using wins::check;
using wins::same;
using wins::msg;
using Pt = juce::Point<float>;

struct Main1 : wins::Said                // what the window does of it: a kick taken in hand is the core's too
{
    Ctx* c = nullptr;
    Shelf* s = nullptr;
    int takes = 0;
    void take(const Hand& q) override { h = q; ++takes; if (q.kind == Hand::Kick) kickTo(*c, q.n); if (s != nullptr) s->show(q); }
};
struct Bench
{
    Rig& r;
    Main1 go;
    Ctx c { r.p, r.x, r.help, go };
    wins::Kept<Shelf> s;
    explicit Bench(Rig& rr) : r(rr) { go.c = &c, go.line = &r.help; msg([&] { s = std::make_unique<Shelf>(c); go.s = s.get(); }); }
    ~Bench() { msg([&] { s = nullptr; }); }
    int slot() { lb_model_t m {}; r.p.silent(false, [&](Core& k) { k.model(&m); }); return m.kslot - 1; }
    juce::String brk() { lb_model_t m {}; r.p.silent(false, [&](Core& k) { k.model(&m); }); return m.brk; }
    uint32_t crc(int k) { uint32_t v = 0; r.p.silent(false, [&](Core& q) { std::vector<uint8_t> b(q.kickSize()); if (q.kickRead(nullptr, 0, k, b.data())) v = q.pieceCrc(b.data()); }); return v; }
    uint32_t drum(int d, int k) { uint32_t v = 0; r.p.silent(false, [&](Core& q) { std::vector<uint8_t> b(q.drumSize()); if (q.drumRead(d, k, b.data())) v = q.pieceCrc(b.data()); }); return v; }
    int n() { int v = 0; msg([&] { v = s->things(); }); return v; }
    int at(const juce::String& name) { int v = -1; msg([&] { for (int i = 0; i < s->things() && v < 0; ++i) if (s->thing(i)->name == name) v = i; }); return v; }
    std::shared_ptr<const LibEntry> entry(const juce::String& name) { std::shared_ptr<const LibEntry> e; const int i = at(name); msg([&] { if (i >= 0) e = s->thing(i)->e; }); return e; }
    Pt mid(int i) { Pt p; msg([&] { s->cell(i); const auto q = s->place(i); p = { (float) q.getX() + (float) q.getWidth() * 0.4f, (float) q.getCentreY() }; }); return p; }
    Pt starOf(int i) { Pt p; msg([&] { s->cell(i); const auto q = s->place(i); p = { (float) q.getRight() - 12.0f, (float) q.getBottom() - 9.0f }; }); return p; }
    void click(int i) { r.click(*s, mid(i)); r.run(60.0); }
    juce::Component* part(const char* n) { juce::Component* k = nullptr; msg([&] { k = s->part(n); }); check(k != nullptr, juce::String("a part called ") + n); return k; }
    void open(Shelf::Tab t) { msg([&] { s->open(t); }); r.run(60.0); }
    void look(Hand h) { msg([&] { s->show(h); }); r.run(80.0); }
    // the short right click, then one of the list that opens: a button on top (-1, -2 ..), or a line by the letters it begins with
    void act(int i, const juce::String& text) { r.right(*s, mid(i)); r.run(40.0); pick(text); }
    void pick(const juce::String& text)
    {
        // (clicked as a hand does it: on a Mac a branch opens under the resting pointer, and letters typed then are its own)
        int on = text == "COPY" ? -1 : text == "PASTE" ? -2 : 0;
        Pt q;
        Menu* m = nullptr;
        if (! r.until(2000.0, [] { return Menu::now() != nullptr; })) { check(false, "a list opens, for " + text); return; }
        msg([&] { m = Menu::now(); });
        if (int n = 0; msg([&] { n = m->getNumChildComponents(); }), n > 1) r.key(juce::KeyPress(juce::KeyPress::leftKey));   // (a branch: shut)
        msg([&] {
            if (on == 0) { on = m->size(); for (int i = m->size(); --i >= 0;) if (m->textOf(i).startsWith(text)) on = i; }
            q = m->line(on).toFloat().getCentre();
            juce::String has; for (int i = 0; i < m->size(); ++i) has << m->textOf(i) << " / ";
            check(on < m->size(), "the list has " + text + ": " + has);
        });
        r.click(*m, q);
        r.run(80.0);
    }
    void whole() { r.until(20000.0, [&] { return r.p.library->list()->whole && ! r.p.library->busy(); }); r.run(80.0); }
    void pics() { r.run(120.0); r.until(8000.0, [&] { return ! r.p.library->busy(); }); r.run(150.0); }
};
bool shots = false;                      // (a folder given: the pictures of every size too, for the eye alone)
juce::File dirOf(const juce::StringArray& a) { return a.isEmpty() ? juce::File() : juce::File::getCurrentWorkingDirectory().getChildFile(a[0]); }
void play(Rig& r) { r.p.send(P::CmdButton, LB_PLAY, 1); r.run(40.0); r.p.send(P::CmdButton, LB_PLAY, 0); r.run(60.0); }

// ---- KEEP, RENAME, TAKE OUT and back, files dropped ----
void files(Bench& b)
{
    auto& r = b.r;
    auto& s = *b.s;
    const int n0 = b.n();
    r.x.turn(XModel::ad(1, 71), 1, 2);
    r.run(300.0);
    bool ok = false, done = false;
    msg([&] { r.p.library->keepFrom(LibSound::Kick, 0, -1, "TESTER", [&](bool o, const juce::String&) { ok = o, done = true; }); });
    r.until(5000.0, [&] { return done; });
    b.whole();
    check(ok && b.at("TESTER") >= 0 && b.n() == n0 + 1, "KEEP: it is in the list, " + juce::String(b.n()) + " of them");
    // double click: another name
    r.twice(s, b.mid(b.at("TESTER")));
    r.run(60.0);
    msg([&] { check(b.go.asked.contains("NAME"), "a double click asks for its name"); });
    r.key(juce::KeyPress('a', juce::ModifierKeys::commandModifier, 0));
    r.type("SECOND");
    r.key(juce::KeyPress(juce::KeyPress::returnKey));
    r.run(100.0);
    b.whole();
    check(b.at("SECOND") >= 0 && b.at("TESTER") < 0, "RENAME: SECOND");
    // out, and back
    const auto e = b.entry("SECOND");
    const auto file = e != nullptr ? e->file : juce::File();
    {   // the pointer at rest where the click was: no branch opens by itself; moved on a line that has one, it does
        const auto z = b.mid(b.at("SECOND"));
        auto boxes = [] { int n = 0; msg([&] { if (auto* q = Menu::now()) n = q->getNumChildComponents(); }); return n; };
        r.right(s, z);
        r.until(2000.0, [] { return Menu::now() != nullptr; });
        for (int i = 0; i < 3; ++i) r.move(s, z), r.run(20.0);
        same(juce::String(boxes()), "1", "a list under the pointer at rest: no branch opens by itself");
        Pt q;
        Menu* m = nullptr;
        msg([&] { m = Menu::now(); for (int i = 0; i < m->size(); ++i) if (m->textOf(i) == "TAGS") q = m->line(i).toFloat().getCentre(); });
        r.move(*m, q);
        r.run(40.0);
        same(juce::String(boxes()), "2", "the pointer moved onto TAGS: its branch opens");
        r.key(juce::KeyPress(juce::KeyPress::escapeKey));
        r.move(*m, q);                   // (a pointer at rest, told again: what a Mac and Windows do when what is under it changes)
        r.run(40.0);
        same(juce::String(boxes()), "1", "ESC: the branch is shut, and stays so under a pointer at rest");
        r.key(juce::KeyPress(juce::KeyPress::escapeKey));
        same(juce::String(boxes()), "0", "ESC again: the list");
    }
    b.act(b.at("SECOND"), "TAKE IT OUT");
    r.until(3000.0, [&] { return ! file.existsAsFile(); });   // (a slow Mac: the list's answer comes after the hand)
    b.whole();
    check(b.at("SECOND") < 0 && ! file.existsAsFile(), "TAKE OUT: gone from the list and from the folder; " + file.getFullPathName() + (file.existsAsFile() ? " is there" : " isn't") + ", in the list at " + juce::String(b.at("SECOND")) + "; said " + b.go.said.joinIntoString(" / "));
    r.click(*b.part("back"));
    r.run(100.0);
    r.until(3000.0, [&] { return file.existsAsFile(); });
    b.whole();
    check(b.at("SECOND") >= 0 && file.existsAsFile(), "PUT IT BACK: there again");
    // a file from elsewhere, dropped; the same again: not twice; another of the same name: beside it
    const auto from = Fm1Desk::homeAt.getChildFile("elsewhere");
    from.createDirectory();
    file.copyFileTo(from.getChildFile("DROPPED.lbkick"));
    juce::MemoryBlock was;
    file.loadFileAsData(was);
    msg([&] { r.p.library->takeOut(*b.s->thing(b.at("SECOND"))->e, {}); });
    r.run(100.0);
    b.whole();
    msg([&] { check(s.isInterestedInFileDrag({ from.getFullPathName() }), "a folder can be dropped"); s.filesDropped({ from.getFullPathName() }, 10, 10); });
    r.run(200.0);
    b.whole();
    same(juce::String(b.n()), juce::String(n0 + 1), "a folder dropped: its kick is in the list");
    msg([&] { s.filesDropped({ from.getFullPathName() }, 10, 10); });
    r.run(200.0);
    b.whole();
    same(juce::String(b.n()), juce::String(n0 + 1), "dropped again: not twice");
    r.undo();
}

// ---- the 134 ----
void breaks(Bench& b)
{
    auto& r = b.r;
    auto& s = *b.s;
    b.look({ Hand::Break, 0, 0, {} });
    r.run(1200.0);
    msg([&] { check(s.tab() == Shelf::Breaks && s.things() > 100 && s.cells() < 60, "the breaks: " + juce::String(s.things()) + ", " + juce::String(s.cells()) + " cells"); });
    const int all = b.n();
    r.png("breaks_244");
    const auto was = b.brk();
    b.click(3);
    juce::String third;
    msg([&] { third = s.thing(3)->name; });
    r.until(3000.0, [&] { return juce::String(r.x.m.brk) == third; });
    same(b.brk(), third, "stopped, a click: the break is in hand");
    // while it plays: at the loop's end, NEXT until then
    play(r);
    r.run(300.0);
    b.click(6);
    juce::String six;
    bool waits = false;
    waits = r.until(600.0, [&] { return s.coming() == s.thing(6)->name; });
    check(waits, "while it plays, a click: NEXT is written on it");
    msg([&] { six = s.thing(6)->name; });
    r.png("breaks_next");
    check(r.until(9000.0, [&] { return s.coming().isEmpty(); }) && b.brk() == six, ".. until it comes in, at the loop's end");
    play(r);
    // by its tempo, by a word
    msg([&] { s.find(); });
    r.type("95");
    r.run(100.0);
    bool good = true;
    msg([&] { for (int i = 0; i < s.things(); ++i) good = good && s.thing(i)->name.contains("95"); });
    check(good && b.n() > 0 && b.n() < all, "95 typed: " + juce::String(b.n()));
    msg([&] { dynamic_cast<Search*>(s.part("search"))->clear(); s.order(Shelf::ByTempo); });
    r.run(80.0);
    good = true;
    msg([&] { for (int i = 1; i < s.things(); ++i) good = good && s.thing(i - 1)->name.getTrailingIntValue() <= s.thing(i)->name.getTrailingIntValue(); });
    check(good, "in the order of their tempo");
    msg([&] { s.order(Shelf::AsTheyCome); });
    r.run(50.0);
    // the playlist
    juce::StringArray three;
    msg([&] { for (int i : { 2, 5, 9 }) three.add(s.thing(i)->name); });
    for (int i : { 2, 5, 9 }) b.act(i, "TO THE PLAYLIST");
    b.open(Shelf::Playlist);
    same(juce::String(b.n()), "3", "TO THE PLAYLIST, three times");
    r.down(s, b.mid(2));
    r.drag(s, b.mid(0), 8);
    r.up();
    r.run(80.0);
    msg([&] { same(r.p.playlist().joinIntoString(","), three[2] + "," + three[0] + "," + three[1], "the third pulled over the first"); });
    r.png("playlist");
    b.act(1, "TAKE IT OUT");
    msg([&] { same(juce::String(r.p.playlist().size()), "2", "one out"); r.p.setPlaylist({}); });
    // a sound file: read, cut, in the project
    b.open(Shelf::Mine);
    msg([&] { check(s.nothing().size() == 2, "none of yours: it says what to do"); });
    r.png("yours_none");
    const auto wav = Fm1Desk::homeAt.getChildFile("MY LOOP.wav");
    {
        juce::AudioBuffer<float> a(2, (int) (44100.0 * 60.0 / 160.0 * 8.0));
        a.clear();
        juce::Random rnd(7);
        for (int h = 0; h < 32; ++h) for (int i = 0; i < 4000; ++i) { const float q = (rnd.nextFloat() * 2.0f - 1.0f) * std::exp(-(float) i / (h % 4 ? 300.0f : 1500.0f)) * (h % 4 ? 0.4f : 0.9f); const int at = (int) (44100.0 * 60.0 / 160.0 / 4.0 * h) + i; if (at < a.getNumSamples()) { a.addSample(0, at, q); a.addSample(1, at, q); } }
        std::unique_ptr<juce::OutputStream> o = wav.createOutputStream();
        if (auto w = std::unique_ptr<juce::AudioFormatWriter>(juce::WavAudioFormat().createWriterFor(o.get(), 44100.0, 2, 16, {}, 0))) { o.release(); w->writeFromAudioSampleBuffer(a, 0, a.getNumSamples()); }
    }
    msg([&] { s.filesDropped({ wav.getFullPathName() }, 10, 10); });
    check(r.until(15000.0, [&] { return s.things() == 1; }), "a sound file dropped is a break of yours");
    r.run(300.0);
    r.png("yours_one");
}

// ---- the kits, the ready ones ----
void drums(Bench& b)
{
    auto& r = b.r;
    auto& s = *b.s;
    b.look({ Hand::Drum, 1, 0, {} });
    b.whole();
    b.pics();
    msg([&] { check(s.tab() == Shelf::Kits && s.things() > 20, "the kits and the ready snares: " + juce::String(s.things())); });
    r.png("kits_244");
    auto three = [&] { juce::String v; msg([&] { for (int j = 1; j < 4; ++j) v << r.x.seq.snd[j] << " "; }); return v; };
    const auto was = three();
    b.click(4);
    r.until(2000.0, [&] { return three() != was; });   // (a machine at its limit answers later than 100 ms, 29 Dec 2026)
    msg([&] { same(juce::String(r.x.seq.snd[1]).getLastCharacters(1) + juce::String(r.x.seq.snd[2]).getLastCharacters(1) + juce::String(r.x.seq.snd[3]).getLastCharacters(1), "555", "KIT 5: its three are in hand"); });
    r.undo();
    r.run(80.0);
    r.run(200.0);
    same(three(), was, "UNDO, once: the three as they were");
    r.until(4000.0, [&] { return r.x.list(XModel::ad(2, 11, 1), 0) != nullptr; });
    r.run(100.0);
    const int i = b.at("GRINDER");
    const auto grinder = b.entry("GRINDER");
    b.click(i);
    r.run(200.0);
    check(grinder != nullptr && b.drum(0, -1) == grinder->crc, "a ready snare, a click: it is in hand (" + b.go.said[b.go.said.size() - 1] + ")");
    msg([&] { check(s.held(i), "and framed: " + s.thing(i)->name + ", KIT 1 " + s.thing(0)->name); });
    r.undo();
    const auto e = b.entry("PISTON");
    r.down(s, b.mid(b.at("PISTON")));
    r.drag(s, b.mid(7), 10);
    r.up();
    r.run(80.0);
    check(e != nullptr && b.drum(0, 7) == e->crc, "PISTON let go on KIT 8: it is its snare");
    r.undo();
    b.open(Shelf::OfBreak);
    check(r.until(8000.0, [&] { return s.pictured(0) && s.pictured(1) && s.pictured(2) && s.pictured(3); }), "FROM A BREAK: its four snares are drawn");
    b.click(1);
    r.run(60.0);
    msg([&] { same(r.x.val(XModel::ad(2, 11, 1), 0), "BREAK 2", "FROM A BREAK: the second snare of it"); });
    r.png("of_break");
    r.undo();
}

// ---- BRK SEQ, the effects, the patterns ----
void others(Bench& b)
{
    auto& r = b.r;
    auto& s = *b.s;
    b.look({ Hand::BrkSeq, -1, 0, {} });
    r.run(200.0);
    msg([&] { check(s.tab() == Shelf::Seqs && s.things() == 65, "BRK SEQ: " + juce::String(s.things()) + " places"); });
    msg([&] { bool none = true; for (int i = 1; i < 25; ++i) none = none && s.thing(i)->empty; check(none && ! s.thing(0)->empty && ! s.thing(25)->empty, "a new FM-1: BP1 to BP16 and their chains are dim, there is nothing in them"); });
    b.click(3);
    msg([&] { r.p.editName("BP3"); r.p.bseqEdit(1, 0, 0); });
    r.until(3000.0, [&] { return ! s.thing(3)->empty; });
    msg([&] { check(! s.thing(3)->empty && s.thing(2)->empty, "a step put in BP3: it alone is not dim"); });
    r.png("brkseq_bp3");
    r.undo();
    r.run(200.0);
    msg([&] { check(s.thing(3)->empty, "UNDO: dim again"); });
    {
        double worst = 0.0;
        msg([&] { const double t = juce::Time::getMillisecondCounterHiRes(); for (int i = 0; i < 10; ++i) s.open(Shelf::Seqs); worst = (juce::Time::getMillisecondCounterHiRes() - t) / 10.0; });
        std::printf("  BRK SEQ's list made again: %.2f ms\n", worst);
    }
    b.click(b.at("JUNGLE"));
    r.until(3000.0, [&] { return r.x.bseq.at == 3; });
    msg([&] { same(juce::String(r.x.bseq.at), "3", "a ready one taken"); });
    r.png("brkseq_244");
    b.click(0);
    r.run(100.0);
    b.look({ Hand::Out, 0, 0, {} });
    r.run(200.0);
    const int drive = b.at("DRIVE");
    check(drive >= 0, "the effects: " + juce::String(b.n()));
    b.click(drive);
    r.run(150.0);
    int in = -1;
    msg([&] { for (int k = 0; k < 4; ++k) if (r.x.effect(XModel::ad(3, 2, k)) == s.thing(drive)->n) in = k; check(in >= 0 && s.thing(drive)->right == "IN FX " + juce::String(in + 1), "DRIVE is in an empty place, and its line says so: " + s.thing(drive)->right); });
    r.png("effects_244");
    r.undo();
    b.look({ Hand::Pattern, 0, 0, {} });
    r.run(200.0);
    b.click(2);
    r.until(1000.0, [&] { return r.x.seq.pat == 2; });
    msg([&] { check(b.go.h.kind == Hand::Pattern && b.go.h.n == 2 && r.x.seq.pat == 2, "a pattern: P" + juce::String(r.x.seq.pat + 1)); });
    r.png("patterns_244");
    b.click(0);
}

// ---- the library's page ----
void page(Bench& b)
{
    auto& r = b.r;
    wins::Kept<juce::Component> bothOwn { new juce::Component };
    auto& both = *bothOwn;
    wins::Kept<LibraryPage> pg;
    msg([&] { b.go.take({ Hand::Library, 4, 0, {} }); pg = std::make_unique<LibraryPage>(b.c, *b.s); both.addAndMakeVisible(*b.s); both.addAndMakeVisible(*pg); });
    r.show(both, 1184, 402);
    msg([&] { b.s->setBounds(0, 0, 244, 402); pg->setBounds(252, 0, 932, 344); });
    b.whole();
    b.pics();
    const auto c6 = b.crc(6);
    r.down(*b.s, b.mid(b.at("REESE + HARD")));
    juce::Component* pl = nullptr;
    msg([&] { pl = pg->place(6); });
    r.drag(*pl, { 40.0f, 30.0f }, 12);
    r.run(60.0);
    r.png("page_drop");
    r.up();
    r.run(100.0);
    const auto e = b.entry("REESE + HARD");
    check(e != nullptr && b.crc(6) == e->crc && b.crc(6) != c6, "let go on the seventh place: it is KICK 7");
    r.undo();
    check(b.crc(6) == c6, "UNDO: what was there");
    r.down(*b.s, b.mid(b.at("REESE + HARD")), 0, true);
    r.run(500.0);
    r.png("page_heard");
    r.up();
    r.run(60.0);
    msg([&] { check(pg->entry() != nullptr && pg->entry()->name == "REESE + HARD", "the page shows what is heard"); });
    r.click(*pg->part("tag 0"));
    r.run(80.0);
    const int k = b.n();
    r.click(*pg->part("all"));
    r.run(80.0);
    check(k > 0 && k < b.n(), "a style: " + juce::String(k) + " of " + juce::String(b.n()));
    r.click(*pg->part("by length"));
    r.run(80.0);
    msg([&] { check(b.s->order() == Shelf::ByLength && b.s->thing(0)->right.isNotEmpty(), "by length"); b.s->order(Shelf::ByName); });
    // the other sizes and skins
    r.skin(5);
    r.run(500.0);
    r.png("page_paper");
    r.skin(0);
    msg([&] { both.setSize(1584, 700); });
    r.show(both, 1584, 560);
    msg([&] { b.s->setBounds(0, 0, 300, 560); pg->setBounds(308, 0, 1276, 470); });
    b.pics();
    r.png("page_big");
    r.show(both, 984, 340);
    msg([&] { b.s->setBounds(0, 0, 216, 340); pg->setBounds(224, 0, 760, 300); });
    b.pics();
    r.png("page_small");
    // a file before it is a break
    wins::Kept<DropPage> d;
    int added = -2;
    msg([&] { pg->setVisible(false); d = std::make_unique<DropPage>(b.c, [&](int n) { added = n; }); both.addAndMakeVisible(*d); d->setBounds(224, 0, 760, 230); d->show(r.p.ownBreaks->drop(Fm1Desk::homeAt.getChildFile("MY LOOP.wav"))); });
    r.run(1500.0);
    r.png("drop_page");
    r.click(*d->part("half"));
    r.run(200.0);
    r.click(*d->part("leave"));
    r.run(60.0);
    check(added == -1, "LEAVE IT: nothing added");
    msg([&] { both.removeAllChildren(); d = nullptr; pg = nullptr; });
    if (shots) for (auto& z : { std::pair<int, int>(216, 312), std::pair<int, int>(300, 560) }) for (int t = 0; t < 4; ++t) {
        static const Hand::Kind K[4] = { Hand::Kick, Hand::Break, Hand::Drum, Hand::BrkSeq };
        r.show(*b.s, z.first, z.second, 1.5f);
        b.look({ K[t], t == 2 ? 1 : 4, 0, {} });
        r.run(300.0);
        b.pics();
        r.png(juce::String("s") + juce::String(z.first) + "_" + juce::String(t));
    }
}

// ---- 5,000 ----
void many(Bench& b)
{
    auto& r = b.r;
    auto& s = *b.s;
    const auto k0 = r.p.kickRead(nullptr, 0);
    const auto d = Fm1Desk::kicks().getChildFile("MANY");
    d.createDirectory();
    for (int i = 0; i < 5000; ++i) {             // (five thousand different ones: SUB's PITCH)
        juce::MemoryBlock q(k0);
        const float f = 0.0001f * (float) (i + 1);
        std::memcpy(static_cast<char*>(q.getData()) + 8, &f, 4);
        d.getChildFile("K " + juce::String(i) + ".lbkick").replaceWithData(q.getData(), q.getSize());
    }
    r.show(s, 244, 402);
    msg([&] { b.go.take({ Hand::Library, 4, 0, {} }); r.p.library->look(); });
    r.run(300.0);
    b.whole();
    const int n = b.n();
    int cells = 0;
    msg([&] { cells = s.cells(); });
    check(n > 5000 && cells < 90, juce::String(n) + " lines, " + juce::String(cells) + " of them made");
    auto* l = b.part("list");
    float y0 = 0.0f, y1 = 0.0f;
    msg([&] { y0 = s.scrolled(); });
    const double c0 = r.cpu();
    double worst = 0.0;
    const int turns = 60;
    for (int i = 0; i < turns; ++i) { const double t = r.cpu(); r.wheel(*l, { 100.0f, 200.0f }, i < 50 ? -1.0f : -20.0f); r.run(16.0); if (r.cpu() >= 0.0) worst = juce::jmax(worst, r.cpu() - t); }
    const double each = c0 < 0.0 ? -1.0 : (r.cpu() - c0) / turns;
    msg([&] { y1 = s.scrolled(); });
    check(y1 > y0 + 4000.0f, "the wheel goes through them");
    check(each < 12.0, "a turn of the wheel costs less than a frame: " + juce::String(each, 2) + " ms, the worst " + juce::String(worst, 1));
    double find = 0.0;
    msg([&] { s.find(); });
    const double t = r.cpu();
    r.type("K 49");
    r.run(60.0);
    find = (r.cpu() - t) / 4.0;
    msg([&] { check(s.things() > 90 && s.things() < 400, "K 49 typed: " + s.counted()); });
    check(find < 60.0, "a letter typed: " + juce::String(find, 1) + " ms");
    b.pics();
    r.png("many");
    std::printf("  %d lines, %d made; a turn of the wheel %.2f ms (the worst %.1f), a letter typed %.1f ms\n", n, cells, each, worst, find);
}

int go(const juce::StringArray& args)
{
    const auto home0 = Fm1Desk::homeAt;
    const auto home = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("lbshelf_" + juce::String::toHexString(juce::Random::getSystemRandom().nextInt()));
    Fm1Desk::homeAt = home;
    {
    shots = ! args.isEmpty();
    Rig r(dirOf(args));
    Bench b(r);
    auto& s = *b.s;
    r.show(s, 244, 402);
    b.whole();
    b.pics();

    // ---- the twenty ----
    same(juce::String(b.n()), "20", "the twenty kicks");
    r.png("kicks_244");
    const int s0 = b.slot();
    b.click(4);
    same(juce::String(b.slot()), "4", "a click: KICK 5 is in the core's hand");
    msg([&] { check(b.go.h.kind == Hand::Kick && b.go.h.n == 4, "and the window's"); });
    r.undo();
    same(juce::String(b.slot()), juce::String(s0), "UNDO: the one before");
    b.click(4);
    // held: heard, not taken
    const auto c4 = b.crc(4);
    r.down(s, b.mid(8), 0, true);
    r.run(400.0);
    msg([&] { check(r.p.library->ear().state() != Hear::Nothing, "the right button held: KICK 9 is heard"); check(Menu::now() == nullptr, ".. and no list opens"); });
    r.up();
    r.run(100.0);
    msg([&] { check(Menu::now() == nullptr, "let go: nothing opens"); });
    check(b.slot() == 4 && b.crc(4) == c4, ".. nothing was taken, nothing changed");
    // its acts
    b.act(8, "COPY");
    b.act(4, "PASTE");
    check(b.crc(4) == b.crc(8), "COPY, PASTE: KICK 9 is in KICK 5's place");
    msg([&] { check(b.go.said.size() > 0 && b.go.said[b.go.said.size() - 1].contains("IN PLACE OF"), "what was there is said: " + b.go.said[b.go.said.size() - 1]); });
    r.undo();
    check(b.crc(4) == c4, "UNDO: KICK 5 is back");
    // carried onto another
    r.down(s, b.mid(0));
    r.drag(s, b.mid(6), 10);
    r.run(30.0);
    r.png("kicks_carried");
    r.up();
    r.run(80.0);
    check(b.crc(6) == b.crc(0), "KICK 1 let go on KICK 7: a copy");
    r.undo();
    check(b.crc(6) != b.crc(0), "UNDO: KICK 7 is back");
    // the arrows
    msg([&] { s.step(0, 1); });
    r.run(80.0);
    same(juce::String(b.slot()), "5", "the arrow down: KICK 6");
    msg([&] { s.step(1, 0); });
    r.run(80.0);
    same(juce::String(b.slot()), "15", "the arrow right: KICK 16, beside it");
    b.click(4);
    // a setting changed: not the one kept any more
    msg([&] { r.x.turn(XModel::ad(1, 71), 1, 3); });
    r.run(700.0);
    msg([&] { check(s.thing(4)->changed && ! s.thing(3)->changed, "a knob turned: KICK 5 alone has the dot of what isn't kept"); });
    r.undo();
    r.run(200.0);
    msg([&] { check(! s.thing(4)->changed, "UNDO: no dot"); });
    msg([&] { int dots = 0; for (int i = 0; i < 20; ++i) dots += s.thing(i)->changed; same(juce::String(dots), "0", "as they came: no dot on any of the twenty"); });
    // what a click paints: the two that change, no more
    r.run(300.0);
    const auto m9 = b.mid(9), m10 = b.mid(10);
    r.click(s, m9);
    r.run(300.0);
    r.count();
    r.click(s, m10);
    r.run(300.0);
    msg([&] { check(r.paints("cell") <= 8, "a click paints a few cells: " + r.painted()); });
    r.count();
    play(r);
    r.run(600.0);
    msg([&] { check(r.paints("cell") <= 4, "while it plays nothing is painted here: " + r.painted()); });
    play(r);

    // the FM-1's mark, as the window's own desk says it
    msg([&] { s.fm1 = [](int kind, int i) { return kind == 0 && i == 2 ? 1 : kind == 0 && i == 7 ? 2 : 0; }; s.open(Shelf::Kicks); check(s.thing(2)->fm1 == 1 && s.thing(7)->fm1 == 2 && s.thing(1)->fm1 == 0, "KICK 3 changed here, KICK 8 there"); s.againstFm1 = true; s.repaint(); });
    r.run(100.0);
    r.png("kicks_fm1");
    msg([&] { s.fm1 = nullptr; s.againstFm1 = false; s.open(Shelf::Kicks); });

    // ---- the library ----
    r.click(*b.part("tabs"), { 180.0f, 12.0f });
    r.run(120.0);
    b.pics();
    msg([&] { check(s.tab() == Shelf::KickLib && b.go.h.kind == Hand::Library, "LIBRARY opens, the window knows"); });
    const int all = b.n();
    check(all >= 20, "what the plugin comes with is there: " + juce::String(all));
    r.png("library_244");
    msg([&] { s.find(); });
    r.type("hard");
    r.run(120.0);
    b.pics();
    const int hard = b.n();
    msg([&] { check(hard > 3 && hard < all && s.counted() == juce::String(hard) + " OF " + juce::String(all), "HARD typed: " + s.counted()); });
    r.png("library_find");
    const int i0 = b.at("REESE + HARD");
    check(i0 >= 0, "REESE + HARD is found");
    const auto e0 = b.entry("REESE + HARD");
    b.click(i0);
    msg([&] { check(e0 != nullptr && b.crc(b.slot()) == e0->crc, "a click: it is in the memory in hand"); });
    r.undo();
    r.type("zzz");
    r.run(80.0);
    same(juce::String(b.n()), "0", "nothing is called so");
    msg([&] { check(s.nothing().size() == 2 && s.nothing()[0].contains("HARDZZZ"), "and it is said: " + s.nothing().joinIntoString(" / ")); });
    r.png("library_nothing");
    r.key(juce::KeyPress(juce::KeyPress::escapeKey));
    msg([&] { dynamic_cast<Search*>(s.part("search"))->clear(); });
    r.run(80.0);
    same(juce::String(b.n()), juce::String(all), "the search emptied: all of them");
    if (auto* t = b.part("tag 0")) { r.click(*t); r.run(80.0); const int k = b.n(); check(k > 0 && k < all, "a tag: " + juce::String(k)); r.png("library_tag"); r.click(*b.part("tag 0")); r.run(80.0); same(juce::String(b.n()), juce::String(all), "the tag again: all of them"); }
    // the star
    const int t0 = b.at("TERROR");
    r.click(s, b.starOf(t0));
    r.run(150.0);
    msg([&] { check(s.thing(b.at("TERROR"))->star, "the star given"); });
    r.click(*b.part("star"));
    r.run(100.0);
    same(juce::String(b.n()), "1", "those with a star: one");
    r.click(*b.part("star"));
    r.run(100.0);
    files(b);
    breaks(b);
    drums(b);
    others(b);
    page(b);
    many(b);
    }
    Fm1Desk::homeAt = home0;
    home.deleteRecursively();
    return 0;
}
static wins::Test t { "shelf", go };
}
