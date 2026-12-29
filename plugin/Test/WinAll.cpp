// The whole window (29 Dec 2026), as a DAW opens it: createEditor(), a real mouse and a real keyboard in it.
//   all    the zones against the drawings' numbers; what a click takes in hand; the top bar; the menu; the keyboard; files let go; opened and shut, both windows
//   scenes the thirteen of S/w47/d/e, a PNG each; the twenty jobs and their clicks
//   sizes  four sizes and those between, two skins
//   load   the message thread's time, stopped and playing; 200 random gestures while it plays
#include "Win.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include "../Source/HostSide.h"
#include "../Source/KeyMap.h"
#include "../Source/OwnBreaks.h"
#include "../Source/PluginEditor.h"
#include "../Source/win/Ask.h"
#include "../Source/win/Editor.h"
#include "../Source/win/Grid.h"
#include "../Source/win/Help.h"
#include "../Source/win/LibraryPage.h"
#include "../Source/win/Live.h"
#include "../Source/win/MainMenu.h"
#include "../Source/win/Patterns.h"
#include "../Source/win/Sheets.h"
#include "../Source/win/Shelf.h"
#include "../Source/win/TopBar.h"
#include "../Source/win/Waves.h"

using namespace win;
using namespace wins;
namespace
{
juce::PropertiesFile& kept() { return *ui::settings().getUserSettings(); }

struct Whole                             // the plugin's own editor on the screen, the rig's hands in it
{
    Rig r;
    std::unique_ptr<win::Editor> e;
    explicit Whole(const juce::StringArray& a, int w = 1200, int h = 750, const juce::MemoryBlock* project = nullptr) : r(a.isEmpty() ? juce::File() : juce::File(a[0]), project)
    {
        msg([&] {
            kept().setValue("oneBefore", false), kept().setValue("helloSeen", true), kept().setValue("oneW", w), kept().setValue("oneH", h);
            zoom::set(0);
        });
        open();
        size(w, h);
    }
    ~Whole() { shut(); }
    void open()
    {
        msg([&] { e.reset(dynamic_cast<win::Editor*>(r.p.createEditor())); e->addToDesktop(0); e->setTopLeftPosition(0, 0); e->setVisible(true); });
        r.drive(e.get());
        r.run(400.0);
    }
    void shut() { r.drive(nullptr); msg([&] { e.reset(); }); }
    void size(int w, int h) { msg([&] { e->setSize(w, h); }); r.run(200.0); }
    Main& m() { return *e->main(); }
    int clicks = 0;
    void click(juce::Component* k) { check(k != nullptr && k->isShowing(), "something to click that isn't there"); if (k == nullptr) return; r.click(*k); ++clicks; r.run(120.0); }
    void click(juce::Component& k, juce::Rectangle<int> at) { r.click(k, at.toFloat().getCentre()); ++clicks; r.run(120.0); }
    void pull(juce::Component& a, juce::Point<float> from, juce::Component& b, juce::Point<float> to) { r.down(a, from); juce::Point<float> q; msg([&] { q = a.getLocalPoint(&b, to); }); r.drag(a, q, 12); r.up(); ++clicks; r.run(200.0); }
    bool kindIs(Hand::Kind k) { bool ok = false; msg([&] { ok = m().hand().kind == k; }); return ok; }
    // a line of the list open, by its words
    void line(const juce::String& words)
    {
        int at = -1000;
        msg([&] { if (auto* q = Menu::now()) for (int i = 0; i < q->size(); ++i) if (q->textOf(i) == words) at = i; });
        check(at >= 0, "the menu has no \"" + words + "\"");
        if (at < 0) { msg([] { Menu::shut(); }); return; }
        juce::Rectangle<int> z;
        Menu* in = nullptr;
        msg([&] { in = Menu::now(); z = in->line(at); });
        click(*in, z);
    }
    void png(const char* n) { r.png(n); }
};

int sizes(const juce::StringArray& a)
{
    Whole w(a);
    for (auto [W, H] : { std::pair<int, int> { 1000, 650 }, { 1200, 750 }, { 1600, 1000 }, { 1920, 1080 }, { 1100, 700 }, { 1350, 820 }, { 1500, 900 }, { 1280, 1000 }, { 1700, 800 } })
        for (auto [n, h] : { std::pair<const char*, Hand> { "break", { Hand::Break } }, { "kick", { Hand::Kick, 4 } }, { "snare", { Hand::Drum, 1 } }, { "seq", { Hand::BrkSeq } }, { "out", { Hand::Out } }, { "keys", { Hand::Keys, 1 } }, { "fm1", { Hand::Fm1 } }, { "library", { Hand::Library } } }) {
            w.size(W, H);
            msg([&, h = h] { w.m().take(h); });
            w.r.run(250.0);
            w.png((juce::String(n) + "_" + juce::String(W) + "x" + juce::String(H)).toRawUTF8());
            // nothing lies over anything, nothing is outside
            msg([&, n = n, W = W, H = H] {
                auto& m = w.m();
                std::vector<juce::Component*> v;
                for (auto* k : m.getChildren()) if (k->isVisible()) v.push_back(k);
                for (size_t i = 0; i < v.size(); ++i) {
                    const auto t = juce::String(n) + " " + juce::String(W) + "x" + juce::String(H) + ": ";
                    check(m.getLocalBounds().contains(v[i]->getBounds()) && ! v[i]->getBounds().isEmpty(), t + v[i]->getName() + " is out of the window " + v[i]->getBounds().toString());
                    for (size_t j = 0; j < i; ++j) check(! v[i]->getBounds().intersects(v[j]->getBounds()), t + v[i]->getName() + " over " + v[j]->getName());
                }
            });
        }
    return 0;
}

using Ad = XModel::Ad;
const int CTRL = juce::ModifierKeys::ctrlModifier, SHIFT = juce::ModifierKeys::shiftModifier;
constexpr Ad K(int page) { return { 1, (uint8_t) page, 0, 0 }; }
constexpr Ad D(int v, int page) { return { 2, (uint8_t) page, (uint8_t) v, 0 }; }
constexpr Ad G(int a, int b) { return { 3, (uint8_t) a, (uint8_t) b, 0 }; }

struct Player : Whole                    // .. and what a hand does in it, by the names that are read
{
    using Whole::Whole;
    int from = 0;
    void job(int n, int drawn) { check(clicks - from <= drawn, "job " + juce::String(n) + ": " + juce::String(clicks - from) + " gestures, the drawing has " + juce::String(drawn)); std::printf("   job %2d: %d (drawn %d)\n", n, clicks - from, drawn); from = clicks; }
    void start() { from = clicks; }
    Control* find(Ad a, int k) { Control* q = nullptr; msg([&] { q = m().rows().find(a, k); if (q == nullptr) q = m().sheet().find(a, k); }); check(q != nullptr, "no control of " + juce::String(a.kind) + "/" + juce::String(a.a) + " " + juce::String(k)); return q; }
    // an answer among those in sight; a list opened when it isn't
    void choose(Control* q, const juce::String& word)
    {
        if (q == nullptr) return;
        juce::Rectangle<int> at;
        auto* ch = dynamic_cast<Choice*>(q);
        msg([&] { if (const auto* l = q->v->list(); l != nullptr && ch != nullptr) if (const int i = l->indexOf(word); i >= 0) at = ch->cell(i); });
        if (! at.isEmpty()) { Whole::click(*q, at); return; }
        Whole::click(q);
        line(word);
    }
    void value(Control* q, float by) { if (q == nullptr) return; juce::Point<float> at; msg([&] { at = dynamic_cast<Dial*>(q) != nullptr ? static_cast<Dial*>(q)->round().toFloat().getCentre() : q->getLocalBounds().toFloat().getCentre(); }); r.pull(*q, at, { 0.0f, -by }); ++clicks; r.run(200.0); }
    int at(const juce::String& name) { int v = -1; msg([&] { auto& s = m().shelf(); for (int i = 0; i < s.things() && v < 0; ++i) if (s.thing(i)->name == name) v = i; }); check(v >= 0, "the list has no " + name); return v; }
    juce::Point<float> mid(int i) { juce::Point<float> p; msg([&] { auto& s = m().shelf(); s.cell(i); const auto q = s.place(i); p = { (float) q.getX() + (float) q.getWidth() * 0.4f, (float) q.getCentreY() }; }); return p; }
    void thing(int i) { r.click(m().shelf(), mid(i)); ++clicks; r.run(150.0); }
    juce::Point<float> step(int l, int s) { juce::Point<float> p; msg([&] { auto& g = m().grid(); p = g.lanes().getLocalPoint(&g, g.cell(l, s).toFloat().getCentre()); }); return p; }
    void cell(int l, int s) { r.click(m().grid().lanes(), step(l, s)); ++clicks; r.run(80.0); }
    enum { KICK, SNARE, HAT, CLAP, BREAK, OUT };
    void lane(int l) { juce::Point<float> p; msg([&] { p = { 30.0f, (float) m().grid().row(l).getY() + 9.0f }; }); r.click(m().grid(), p); ++clicks; r.run(150.0); }
    static std::vector<juce::Component*> deep(juce::Component& c) { std::vector<juce::Component*> v; for (auto* k : c.getChildren()) { v.push_back(k); for (auto* q : deep(*k)) v.push_back(q); } return v; }
    juce::Point<float> tile(int p) { juce::Point<float> q; msg([&] { q = m().patterns().tile(p).toFloat().getCentre(); }); return q; }
    juce::Component* bar(const char* n) { return m().bar().named(n); }
    void press(const char* n) { Whole::click(m().bar().named(n)); }
    void tool(const char* n) { juce::Component* k = nullptr; msg([&] { k = m().grid().tool(n); }); check(k != nullptr, juce::String("no tool ") + n); if (k != nullptr) Whole::click(k); }
    int black(int i) { int n = 0; for (int k = 0, b = 0; k < 27; ++k) if (keyAt(k).black) { if (b++ == i) n = k; } return n; }   // the FM-1's 27 have it there
    void whole() { r.until(20000.0, [&] { return r.p.library->list()->whole && ! r.p.library->busy(); }); r.run(80.0); }
};

int open(const juce::StringArray& a)
{
    Whole w(a);
    w.png("open");
    return 0;
}
// the thirteen of S/w47/d/e, one after the other, in one plugin that was new at the first
int scenes(const juce::StringArray& a)
{
    Player w(a);
    auto& r = w.r;
    msg([&] { r.move(w.m(), { 700.0f, 742.0f }); });
    w.whole();
    w.start();
    r.move(*w.bar("PLAY"), { 20.0f, 16.0f }), r.run(150.0);
    w.png("1_open");
    // 20: PLAY, + 4X4 KICK
    w.press("PLAY");
    w.lane(Player::KICK); w.tool("4X4"); w.job(20, 3);
    r.run(900.0);
    // 1: KICK 5, a base, a dirt
    w.start();
    w.thing(4), w.choose(w.find(K(65), 0), "TERROR"), w.choose(w.find(K(65), 1), "HEAVY"); w.job(1, 3);
    // 4: END, DRIVE
    w.value(w.find(K(80), 0), 40.0f), w.value(w.find(K(77), 0), 60.0f); w.job(4, 2);
    r.run(500.0);
    w.png("2_kick");
    // 5: BEFORE, AFTER
    w.click(w.m().head().part("before")); w.job(5, 1); w.png("2_before"); w.click(w.m().head().part("after"));
    // 3: a column's title opens its group
    juce::Component* t = nullptr;
    msg([&] { t = w.m().sheet().title("TAIL"); });
    w.click(t), r.run(400.0);
    w.png("3_deep");
    r.key(juce::KeyPress(juce::KeyPress::escapeKey)), r.run(200.0);
    // 7: a pattern: BARS 4 ..
    w.start();
    { juce::Component* k = nullptr; msg([&] { k = w.m().grid().tool("BARS"); }); w.choose(dynamic_cast<Control*>(k), "4"); }
    w.tool("4X4");
    r.down(w.m().grid().lanes(), w.step(0, 60), SHIFT), r.drag(w.m().grid().lanes(), w.step(0, 63), 8), r.up(), r.run(200.0), ++w.clicks;
    { juce::Component* k = nullptr; msg([&] { k = w.m().grid().tool("HITS IN THE STEP"); }); w.choose(dynamic_cast<Control*>(k), "3"); }
    w.job(7, 4);
    r.run(300.0);
    w.png("4_pattern");
    // 5_fm1
    w.start();
    w.press("FM-1"), r.run(700.0);
    w.png("5_fm1");
    r.key(juce::KeyPress(juce::KeyPress::escapeKey)), r.run(300.0);
    check(w.kindIs(Hand::Kick), "ESC goes back from the FM-1's page to the kick");
    // 6: a black key: its settings
    w.start();
    w.click(&w.m().keys().key(w.black(5))), r.run(400.0);
    check(w.kindIs(Hand::Keys), "a click on a black key takes the keys in hand");
    w.png("6_live");
    // 8: the snare
    w.lane(Player::SNARE), r.run(400.0);
    check(w.kindIs(Hand::Drum), "the snare's head takes the snare in hand");
    w.png("8_drums");
    // 10: the break
    w.start();
    w.lane(Player::BREAK), w.thing(3), r.run(700.0); w.job(10, 2);
    check(w.kindIs(Hand::Break), "the break's head takes the break in hand");
    w.png("10_break");
    // 13: BRK SEQ
    w.choose(dynamic_cast<Control*>(w.m().rows().part("brk seq")), "JUNGLE");
    w.click(w.m().rows().part("brk seq title")), r.run(3300.0);
    check(w.kindIs(Hand::BrkSeq), "BRK SEQ's title opens its rows");
    w.png("13_brkseq");
    // 11: OUT
    w.lane(Player::OUT), r.run(400.0);
    check(w.kindIs(Hand::Out), "OUT's head takes what goes out in hand");
    w.png("11_mix");
    // 12: what is looked for
    w.lane(Player::KICK);
    r.key(juce::KeyPress('f', CTRL, 0)), r.run(200.0), r.type("HARD"), r.run(500.0);
    w.png("12_find");
    r.key(juce::KeyPress(juce::KeyPress::escapeKey)), r.key(juce::KeyPress(juce::KeyPress::escapeKey)), r.run(200.0);
    w.lane(Player::KICK), r.run(200.0);
    w.size(1600, 1000), r.run(500.0), w.png("7_big");
    w.size(1000, 650), r.run(500.0), w.png("9_small");
    return 0;
}

// the keyboard, the mouse's rules, the menu's pages, files let go, the windows of before, opened and shut
int hands(const juce::StringArray& a)
{
    Player w(a);
    auto& r = w.r;
    const auto beat = [&] { int v = 0; msg([&] { v = r.p.controller() ? 0 : w.m().ctx().x.beat.playing; }); return v; };
    const juce::KeyPress esc(juce::KeyPress::escapeKey), space(juce::KeyPress::spaceKey);
    // ---- in hand: a step isn't, a name is ----
    w.lane(Player::KICK);
    check(w.kindIs(Hand::Kick), "KICK's name takes the kick in hand");
    w.cell(1, 4);
    check(w.kindIs(Hand::Kick), "a step of the snare leaves the kick in hand");
    w.lane(Player::SNARE);
    check(w.kindIs(Hand::Drum), "SNARE's name takes the snare");
    // ---- the keyboard ----
    r.key(space);
    check(r.until(1500.0, [&] { return w.m().ctx().x.beat.playing != 0; }), "SPACE plays");
    r.key(space);
    check(r.until(3000.0, [&] { return w.m().ctx().x.beat.playing == 0; }), "SPACE again stops");
    juce::String undo;
    r.until(1500.0, [&] { return (undo = w.m().ctx().x.hist.undoWhat).isNotEmpty(); });
    check(undo.isNotEmpty(), "something to take back");
    r.key(juce::KeyPress('z', CTRL, 0));
    check(r.until(2000.0, [&] { return w.m().ctx().x.hist.redo; }), "CTRL Z takes it back");
    r.key(juce::KeyPress('y', CTRL, 0));
    check(r.until(2000.0, [&] { return ! w.m().ctx().x.hist.redo; }), "CTRL Y does it again");
    r.key(juce::KeyPress('z', CTRL, 0)), r.until(2000.0, [&] { return w.m().ctx().x.hist.redo; });
    r.key(juce::KeyPress('z', CTRL | SHIFT, 0));
    check(r.until(2000.0, [&] { return ! w.m().ctx().x.hist.redo; }), "CTRL SHIFT Z too");
    // the letters play; in a field they are written
    { const auto n0 = w.m().played; r.key(juce::KeyPress('q', 0, 'q')); r.run(100.0); check(w.m().played > n0, "Q plays the first white key"); }
    r.key(juce::KeyPress('f', CTRL, 0)), r.run(100.0);
    { const auto n0 = w.m().played; r.type("RUM"); r.run(150.0); check(w.m().played == n0, "letters written in FIND play nothing"); }
    r.key(esc), r.key(esc), r.run(100.0);
    { bool on = false, off = false; msg([&] { on = HelpLine::isOn(); }); r.key(juce::KeyPress(juce::KeyPress::F1Key)); msg([&] { off = HelpLine::isOn(); }); check(on != off, "F1 puts the help out"); r.key(juce::KeyPress(juce::KeyPress::F1Key)); }
    // COPY and PASTE where the hand was last
    w.lane(Player::KICK), w.cell(0, 0), r.run(100.0);
    r.down(w.m().grid().lanes(), w.step(0, 0)), r.drag(w.m().grid().lanes(), w.step(0, 3), 6), r.up(), r.run(100.0);
    // ---- groups, ESC, back ----
    juce::Component* t = nullptr;
    msg([&] { t = w.m().sheet().title("SUB"); });
    r.move(w.m().head(), { 300.0f, 12.0f });
    w.click(t);
    { juce::String g; msg([&] { g = w.m().hand().group; }); check(g == "SUB", "a column's title opens its group"); w.png("h_sub"); }
    r.key(esc);
    { juce::String g; msg([&] { g = w.m().hand().group; }); check(g.isEmpty(), "ESC shuts it"); }
    // ---- the menu, its pages ----
    w.press("MENU"), r.run(100.0), w.png("m_menu");
    r.key(esc);
    for (auto [n, pic] : { std::pair<const char*, const char*> { "ABOUT", "m_about" }, { "WHAT'S NEW", "m_news" }, { "THE COMPUTER'S KEYS", "m_keys" }, { "THE DAW: MACROS, CLOCK, OUTPUTS", "m_daw" } }) {
        w.press("MENU"), w.line(n), r.run(250.0), w.png(pic);
        bool there = false;
        msg([&] { there = w.m().pageNow() != nullptr; });
        check(there, juce::String("the menu's ") + n + " opens its page");
        r.key(esc), r.run(80.0);
        msg([&] { there = w.m().pageNow() != nullptr; });
        check(! there, juce::String(n) + ": ESC goes back to the sound");
    }
    w.press("MENU"), w.line("THE SOUNDS KEPT"), r.run(300.0);
    check(w.kindIs(Hand::Library), "the menu opens the library"), w.png("m_library");
    r.key(esc), r.run(100.0);
    check(w.kindIs(Hand::Kick), "ESC: the kick again");
    // UNDO's right click: the steps
    { auto* k = w.bar("UNDO"); r.right(*k, { 10.0f, 10.0f }); r.run(100.0); int n = 0; msg([&] { n = Menu::now() != nullptr ? Menu::now()->size() : 0; }); check(n >= 1, "UNDO's right click lists the steps"); w.png("m_undo"); r.key(esc); }
    // the tempo typed
    { auto* k = w.bar("TEMPO"); r.click(*k, { 24.0f, 14.0f }); r.run(80.0); r.type("181"); r.key(juce::KeyPress(juce::KeyPress::returnKey)); check(r.until(1500.0, [&] { return std::abs(w.m().ctx().x.m.bpm - 181.0f) < 0.6f; }), "181 typed is the tempo"); }
    // ---- files ----
    const auto tmp = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("lb_all_" + juce::String(juce::Time::currentTimeMillis()));
    tmp.createDirectory();
    const auto bak = tmp.getChildFile("MACHINE.bak"), wav = tmp.getChildFile("LOOP 170.wav"), txt = tmp.getChildFile("NOTES.txt");
    { juce::MemoryBlock b; juce::String why; bool ok = false; msg([&] { ok = r.p.exportFm1(b, why); }); check(ok, "a .bak is made " + why); bak.replaceWithData(b.getData(), b.getSize()); }
    {
        juce::WavAudioFormat f;
        const int n = 44100 * 60 * 8 / 170;
        juce::AudioBuffer<float> b(1, n);
        for (int i = 0; i < n; ++i) { const int per = 44100 * 60 / 170 / 2, k = i % per; b.setSample(0, i, 0.7f * std::exp(-(float) k / 2500.0f) * std::sin((float) k * ((i / per) % 2 ? 0.21f : 0.013f))); }
        std::unique_ptr<juce::AudioFormatWriter> o(f.createWriterFor(new juce::FileOutputStream(wav), 44100.0, 1, 16, {}, 0));
        if (o != nullptr) o->writeFromAudioSampleBuffer(b, 0, n);
    }
    auto let = [&](const juce::File& f) { msg([&] { const juce::StringArray l(f.getFullPathName()); if (w.m().isInterestedInFileDrag(l)) { w.m().fileDragEnter(l, 400, 300); w.m().filesDropped(l, 400, 300); } }); r.run(400.0); };
    let(bak), w.png("f_bak"), r.key(esc), r.run(100.0);
    let(wav), r.run(2500.0), w.png("f_wav");
    { bool on = false; msg([&] { on = w.m().dropped() != nullptr && w.m().dropped()->isShowing(); }); check(on, "a sound let go opens its page"); }
    r.key(esc), r.run(200.0);
    { bool on = true; txt.replaceWithText("x"); msg([&] { on = w.m().isInterestedInFileDrag(juce::StringArray(txt.getFullPathName())); }); check(! on, "a text isn't taken"); }
    tmp.deleteRecursively();
    w.lane(Player::KICK);
    // ---- the zoom, the DAW's scale ----
    msg([&] { zoom::set(150); w.m().outside.zoomed(); }), r.run(200.0), w.png("z_150");
    msg([&] { zoom::set(0); w.m().outside.zoomed(); w.e->setScaleFactor(1.5f); }), r.run(200.0);
    msg([&] { w.e->setScaleFactor(1.0f); });
    // ---- the windows of before, and back ----
    r.drive(nullptr);
    msg([&] { w.e->before(true); });
    r.run(600.0);
    check(w.e->main() == nullptr && w.e->old() != nullptr, "the window of before opens in its place");
    r.drive(w.e.get()), w.png("w_before");
    msg([&] { w.e->before(false); });
    r.run(300.0);
    check(w.e->main() != nullptr && w.kindIs(Hand::Kick), "and back: what was in hand still is");
    // ---- opened and shut fifty times; three of them at once ----
    const double t0 = nowMs();
    for (int i = 0; i < 50; ++i) { w.shut(); msg([&] { w.e.reset(dynamic_cast<win::Editor*>(r.p.createEditor())); w.e->addToDesktop(0); w.e->setVisible(true); }); r.drive(w.e.get()); r.run(10.0); }
    std::printf("   opened and shut 50 times: %.0f ms each\n", (nowMs() - t0) / 50.0);
    r.run(200.0);
    check(w.kindIs(Hand::Kick), "after fifty, the kick is still in hand");
    {
        std::vector<std::unique_ptr<P>> ps;
        std::vector<std::unique_ptr<juce::AudioProcessorEditor>> es;
        msg([&] { for (int i = 0; i < 3; ++i) { ps.push_back(std::make_unique<P>()); ps.back()->prepareToPlay(44100.0, 256); es.emplace_back(ps.back()->createEditor()); es.back()->addToDesktop(0); es.back()->setVisible(true); } });
        r.run(600.0);
        w.lane(Player::SNARE);
        bool alone = true;
        msg([&] { for (auto& e : es) std::printf("   another one: %d\n", (int) static_cast<win::Editor*>(e.get())->main()->hand().kind); });
        msg([&] { for (auto& e : es) alone = alone && static_cast<win::Editor*>(e.get())->main()->hand().kind == Hand::Break; });
        check(alone, "what is in hand in one isn't in the others");
        msg([&] { es.clear(); ps.clear(); });
    }
    return 0;
}
// its engine isn't there: a sentence, and the window lives
int nocore(const juce::StringArray& a)
{
    const auto here = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
    const auto so = here.getChildFile("liblbcore.so"), away = here.getChildFile("liblbcore.away");
    so.moveFileTo(away);
    {
        Player w(a);
        w.r.run(300.0);
        juce::String e;
        msg([&] { e = w.r.p.coreError(); });
        check(e.isNotEmpty(), "the engine's absence is known");
        w.png("nocore");
        w.click(&w.m().keys().key(6)), w.press("MENU"), w.r.key(juce::KeyPress(juce::KeyPress::escapeKey));
        for (auto k : { Hand::Break, Hand::Kick, Hand::Drum, Hand::Out, Hand::Fm1, Hand::Library, Hand::Keys, Hand::BrkSeq, Hand::Drops }) msg([&, k] { w.m().take({ k, 1 }); }), w.r.run(60.0);
        w.size(1600, 1000);
        w.png("nocore_big");
        check(w.e->main() != nullptr, "the window lives");
    }
    away.moveFileTo(so);
    return 0;
}
// the message thread's time; 200 gestures anywhere while it plays, then UNDO to the start
int load(const juce::StringArray& a)
{
    Player w(a);
    auto& r = w.r;
    auto measure = [&](const char* what, double most) {
        r.run(1500.0);
        const double c0 = r.cpu(), t0 = nowMs();
        r.run(4000.0);
        const double pct = 100.0 * (r.cpu() - c0) / (nowMs() - t0);
        std::printf("   %s: %.1f %% of a core\n", what, pct);
        check(r.cpu() < 0.0 || pct < most * 3.0, juce::String(what) + ": " + juce::String(pct, 1) + " %");   // (a loaded machine's numbers are only read)
    };
    for (auto [W, H] : { std::pair<int, int> { 1200, 750 }, { 1920, 1080 } }) {
        w.size(W, H);
        for (auto [n, h] : { std::pair<const char*, Hand> { "break", { Hand::Break } }, { "kick", { Hand::Kick, 4 } }, { "out", { Hand::Out } } }) {
            msg([&, h = h] { w.m().take(h); });
            measure((juce::String(W) + " " + n + ", stopped").toRawUTF8(), 5.0);
            r.key(juce::KeyPress(juce::KeyPress::spaceKey));
            measure((juce::String(W) + " " + n + ", playing").toRawUTF8(), 15.0);
            r.key(juce::KeyPress(juce::KeyPress::spaceKey)), r.run(300.0);
        }
    }
    return 0;
}
int gestures(const juce::StringArray& a)
{
    const int seed = a.size() > 1 ? a[1].getIntValue() : 7, n = a.size() > 2 ? a[2].getIntValue() : 200;
    Player w(a);
    auto& r = w.r;
    juce::Random rnd(seed);
    auto state = [&](std::vector<uint8_t>& out) { msg([&] { r.p.silent(false, [&](Core& k) { std::vector<uint8_t> raw(k.stateSize()); out.resize(raw.size()); k.stateGet(raw.data(), out.data()); }); }); };
    r.key(juce::KeyPress(juce::KeyPress::spaceKey)), r.run(500.0);
    r.key(juce::KeyPress(juce::KeyPress::spaceKey)), r.run(500.0);
    std::vector<uint8_t> s0, s1;
    state(s0);
    int steps0 = 0;
    msg([&] { steps0 = r.p.histNames(true, 1000).size(); });
    r.key(juce::KeyPress(juce::KeyPress::spaceKey));
    std::vector<double> took;
    for (int i = 0; i < n; ++i) {
        const juce::Point<float> at(rnd.nextFloat() * 1200.0f, rnd.nextFloat() * 750.0f);
        juce::String on;
        msg([&] { auto* k = w.m().getComponentAt(at.toInt()); for (auto* q = k; q != nullptr && q != &w.m(); q = q->getParentComponent()) on << q->getName() << " < "; });
        // (what leaves the window: the sign's link, a file's chooser, the DAW's drag: not here)
        if (on.contains("AUDIO") || on.contains("MIDI")) continue;
        const int g = rnd.nextInt(10);
        if (g < 4) r.click(w.m(), at, g == 0 ? SHIFT : 0);
        else if (g < 7) { r.down(w.m(), at); r.drag(w.m(), at + juce::Point<float>(rnd.nextFloat() * 160.0f - 80.0f, rnd.nextFloat() * 160.0f - 80.0f), 8); r.up(); }
        else if (g == 7) { r.right(w.m(), at); r.run(30.0); r.key(juce::KeyPress(rnd.nextBool() ? juce::KeyPress::escapeKey : juce::KeyPress::returnKey)); }
        else if (g == 8) r.twice(w.m(), at);
        else r.wheel(w.m(), at, rnd.nextBool() ? 0.4f : -0.4f);
        const double b0 = nowMs();
        r.block();
        took.push_back(nowMs() - b0);
        r.run(25.0);
        if (i % 5 == 4) r.key(juce::KeyPress(juce::KeyPress::escapeKey));
        bool alive = true;
        msg([&] { alive = w.e->main() != nullptr; });
        if (! alive) { msg([&] { w.e->before(false); }); r.drive(w.e.get()); }
    }
    r.run(500.0);
    std::sort(took.begin(), took.end());
    std::printf("   %d gestures: a block %.2f ms in the middle, %.2f at the most (5.80 there are)\n", n, took[took.size() / 2], took.back());
    w.png("g_after");
    msg([&] { Menu::shut(); });
    if (r.until(10.0, [&] { return w.m().ctx().x.beat.playing != 0; })) r.key(juce::KeyPress(juce::KeyPress::spaceKey));
    r.run(1200.0);
    int back = 0;
    for (; back < 2000; ++back) { int left = 0; msg([&] { left = r.p.histNames(true, 1000).size(); }); if (left <= steps0) break; msg([&] { r.p.history(P::HistUndo); }); const int was = left; r.until(1500.0, [&] { return r.p.histNames(true, 1000).size() < was; }); }
    r.run(500.0);
    state(s1);
    uint32_t d = 1;
    msg([&] { r.p.silent(false, [&](Core& k) { d = k.stateDiff(s0.data(), s1.data()); }); });
    std::printf("   %d steps taken back: what differs from the start: 0x%x\n", back, (unsigned) d);
    check(d == 0, "UNDO to the start is not the state of before: 0x" + juce::String::toHexString((int) d));
    return 0;
}
}
static wins::Test tHands { "allhands", hands };
static wins::Test tNoCore { "allnocore", nocore };
static wins::Test tLoad { "allload", load };
static wins::Test tGestures { "allgestures", gestures };
static wins::Test tSizes { "allsizes", sizes };
static wins::Test tOpen { "allopen", open };
static wins::Test tScenes { "allscenes", scenes };
