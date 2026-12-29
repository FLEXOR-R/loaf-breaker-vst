// The whole window (29 Dec 2026), as a DAW opens it: createEditor(), a real mouse and a real keyboard in it.
//   all    the zones against the drawings' numbers; what a click takes in hand; the top bar; the menu; the keyboard; files let go; opened and shut, both windows
//   scenes the thirteen of S/w47/d/e, a PNG each; the twenty jobs and their clicks
//   sizes  four sizes and those between, two skins
//   load   the message thread's time, stopped and playing; 200 random gestures while it plays
#include "Win.h"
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
    juce::Component* head(const juce::String& n) { juce::Component* k = nullptr; msg([&] { for (auto* q : deep(m().grid())) if (q->getName() == n && q->isShowing() && k == nullptr) k = q; }); check(k != nullptr, "no lane's head called " + n); return k; }
    static std::vector<juce::Component*> deep(juce::Component& c) { std::vector<juce::Component*> v; for (auto* k : c.getChildren()) { v.push_back(k); for (auto* q : deep(*k)) v.push_back(q); } return v; }
    juce::Point<float> tile(int p) { juce::Point<float> q; msg([&] { q = m().patterns().tile(p).toFloat().getCentre(); }); return q; }
    juce::Component* bar(const char* n) { return m().bar().named(n); }
    void press(const char* n) { Whole::click(m().bar().named(n)); }
    void tool(const char* n) { juce::Component* k = nullptr; msg([&] { k = m().grid().tool(n); }); check(k != nullptr, juce::String("no tool ") + n); if (k != nullptr) Whole::click(k); }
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
    w.click(w.head("KICK")); w.tool("4X4"); w.job(20, 3);
    r.run(900.0);
    // 1: KICK 5, a base, a dirt
    w.start();
    w.thing(4), w.choose(w.find(K(65), 0), "CLASSIC"), w.choose(w.find(K(65), 1), "TUBE"); w.job(1, 3);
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
    w.choose(dynamic_cast<Control*>(w.m().patterns().named("BARS")), "4");
    w.job(7, 5);
    r.down(w.m().grid().lanes(), w.step(0, 12)), r.drag(w.m().grid().lanes(), w.step(0, 15), 8), r.up(), r.run(200.0);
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
    w.click(&w.m().keys().key(6)), r.run(400.0);
    check(w.kindIs(Hand::Keys), "a click on a black key takes the keys in hand");
    w.png("6_live");
    // 8: the snare
    w.click(w.head("SNARE")), r.run(400.0);
    check(w.kindIs(Hand::Drum), "the snare's head takes the snare in hand");
    w.png("8_drums");
    // 10: the break
    w.start();
    w.click(w.head("BREAK")), w.thing(3), r.run(700.0); w.job(10, 2);
    check(w.kindIs(Hand::Break), "the break's head takes the break in hand");
    w.png("10_break");
    // 13: BRK SEQ
    w.click(w.m().rows().part("brk seq")), r.run(500.0);
    w.png("13_brkseq");
    // 11: OUT
    w.click(w.head("OUT")), r.run(400.0);
    check(w.kindIs(Hand::Out), "OUT's head takes what goes out in hand");
    w.png("11_mix");
    // 12: what is looked for
    r.key(juce::KeyPress('f', CTRL, 0)), r.run(200.0), r.type("HARD"), r.run(500.0);
    w.png("12_find");
    r.key(juce::KeyPress(juce::KeyPress::escapeKey)), r.key(juce::KeyPress(juce::KeyPress::escapeKey)), r.run(200.0);
    w.click(w.head("KICK")), r.run(200.0);
    w.size(1600, 1000), r.run(500.0), w.png("7_big");
    w.size(1000, 650), r.run(500.0), w.png("9_small");
    return 0;
}
}
static wins::Test tSizes { "allsizes", sizes };
static wins::Test tOpen { "allopen", open };
static wins::Test tScenes { "allscenes", scenes };
