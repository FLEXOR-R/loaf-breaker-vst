// The whole window by hand (29 Dec 2026).
//   tasks [DIR]       what the twenty jobs done by hand showed to be wrong, each made to happen again
//   byhand DIR FILE   the window kept open, its hands moved by lines read from FILE as they come (a pipe): c X Y a click, r a right click, d a double one, pull X Y X Y,
//                     down X Y / to X Y / up, k KEY, t TEXT, run MS, png NAME, size W H, bak FILE, fm1 FILE a pretended FM-1 holding that backup plugged in, pick WORDS a line of the menu open, menu, ls NAME, bye. After each: what is said.
#include "Win.h"
#include "Fm1Machine.h"
#include "../Source/HostSide.h"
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
#include <fstream>

using namespace win;
using namespace wins;
namespace
{
juce::PropertiesFile& kept() { return *ui::settings().getUserSettings(); }
struct Window                            // the plugin's own editor, as a DAW opens it: its Documents are the test's own
{
    juce::File was = Fm1Desk::homeAt, home = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("lbwin-tasks-" + juce::Uuid().toString());
    Rig r;
    wins::Kept<win::Editor> e;
    explicit Window(const juce::StringArray& a, bool first = false, int w = 1200, int h = 750) : r(a.isEmpty() || a[0] == "-" ? juce::File() : juce::File(a[0]))
    {
        msg([&] {
            home.createDirectory(), Fm1Desk::homeAt = home;
            kept().setValue("oneBefore", false), kept().setValue("oneClear", false), kept().setValue("helloSeen", ! first), kept().setValue("importAsked", ! first), kept().setValue("oneW", w), kept().setValue("oneH", h);
            zoom::set(0);
            e.reset(dynamic_cast<win::Editor*>(r.p.createEditor())); e->addToDesktop(0); e->setTopLeftPosition(0, 0); e->setVisible(true);
        });
        r.drive(e.get());
        size(w, h);
        r.until(20000.0, [&] { return r.p.library->list()->whole && ! r.p.library->busy(); });
        r.run(300.0);
    }
    ~Window() { r.drive(nullptr); msg([&] { e.reset(); }); home.deleteRecursively(); Fm1Desk::homeAt = was; }
    void size(int w, int h) { msg([&] { e->setSize(w, h); }); r.run(200.0); }
    Main& m() { return *e->main(); }
    XModel& x() { return m().ctx().x; }
    juce::Point<float> in(juce::Component& k, juce::Rectangle<int> b) { juce::Point<float> p; msg([&] { p = e->getLocalPoint(&k, b.toFloat().getCentre()); }); return p; }
    void click(juce::Point<float> p, int mods = 0) { r.click(*e, p, mods); r.run(150.0); }
    void click(juce::Component* k) { check(k != nullptr && k->isShowing(), "something to click that isn't there"); if (k != nullptr) click(in(*k, k->getLocalBounds())); }
    static void deep(juce::Component& c, std::vector<juce::Component*>& v) { for (auto* k : c.getChildren()) if (k->isVisible()) { v.push_back(k); deep(*k, v); } }
    juce::String told()
    {
        juce::String s;
        msg([&] {
            auto& h = m().help();
            const auto& n = h.now();
            auto& X = x();
            const auto un = r.p.histNames(true, 1);
            static const char* const K[] = { "-", "KICK", "DRUM", "BREAK", "BRKSEQ", "OUT", "KEYS", "DROPS", "PATTERN", "FM1", "LIBRARY" };
            auto* o = e->getComponentAt(at.toInt());
            s << "   on " << (o != nullptr ? o->getName() : "nothing") << " | help \"" << n.name << "\" " << (n.why.isNotEmpty() ? "WHY " + n.why : n.sentence) << " [" << n.value << "] <" << n.key.joinIntoString(" ") << ">";
            if (h.message().isNotEmpty()) s << " | SAID " << h.message();
            const auto H = m().hand();
            s << "\n   hand " << K[H.kind] << " " << H.n << " " << H.group << " | kick " << X.m.kslot << " P" << (int) X.seq.pat + 1 << " " << juce::String(X.m.brk) << (X.beat.playing ? " PLAYS" : " stopped") << " | undo " << un.joinIntoString(",") << " | kicks "
              << juce::String::toHexString((int) X.seq.mask[0][0]) << " " << juce::String::toHexString((int) X.seq.mask[0][1]) << " " << juce::String::toHexString((int) X.seq.mask[0][2]) << " " << juce::String::toHexString((int) X.seq.mask[0][3]);
            if (auto* q = Menu::now()) s << " | MENU of " << q->size();
            if (Ask::now() != nullptr) s << " | A QUESTION";
        });
        return s;
    }
    juce::Point<float> at;
};
juce::KeyPress keyOf(const juce::String& s)
{
    const juce::String k = s.fromLastOccurrenceOf("+", false, false);
    int mods = 0;
    if (s.contains("ctrl+")) mods |= juce::ModifierKeys::ctrlModifier;
    if (s.contains("shift+")) mods |= juce::ModifierKeys::shiftModifier;
    using K = juce::KeyPress;
    for (auto [n, c] : { std::pair<const char*, int> { "esc", K::escapeKey }, { "space", K::spaceKey }, { "ret", K::returnKey }, { "tab", K::tabKey }, { "left", K::leftKey }, { "right", K::rightKey }, { "up", K::upKey }, { "down", K::downKey }, { "del", K::deleteKey }, { "back", K::backspaceKey }, { "F1", K::F1Key } })
        if (k == n) return { c, juce::ModifierKeys(mods), c == K::spaceKey ? (juce::juce_wchar) ' ' : 0 };
    return { (int) k[0], juce::ModifierKeys(mods), mods & juce::ModifierKeys::ctrlModifier ? 0 : k[0] };
}
int byhand(const juce::StringArray& a)
{
    if (a.size() < 2) return 0;
    Window w(a, true);
    auto& r = w.r;
    std::printf("ready\n");
    std::ifstream f;
    for (;;) {
        if (! f.is_open() || f.eof() || ! f.good()) { f.close(); f.clear(); f.open(a[1].toStdString()); }
        std::string l;
        // (the sound goes on while the hand thinks: another thread reads)
        std::atomic<bool> there { false };
        bool ok = false;
        std::thread t([&] { ok = (bool) std::getline(f, l); there = true; });
        while (! there) r.run(20.0);
        t.join();
        if (! ok) continue;
        juce::StringArray q; q.addTokens(juce::String(l), " ", "");
        const juce::String o = q[0], rest = juce::String(l).fromFirstOccurrenceOf(" ", false, false);
        auto P = [&](int i) { return juce::Point<float>(q[i].getFloatValue(), q[i + 1].getFloatValue()); };
        const int mods = (juce::String(l).contains("shift") ? juce::ModifierKeys::shiftModifier : 0) | (juce::String(l).contains("ctrl") ? juce::ModifierKeys::ctrlModifier : 0);
        std::printf("> %s\n", l.c_str());
        bool tell = true;
        if (o == "bye") break;
        else if (o == "c") r.click(*w.e, w.at = P(1), mods);
        else if (o == "r") r.right(*w.e, w.at = P(1));
        else if (o == "d") r.twice(*w.e, w.at = P(1));
        else if (o == "m") r.move(*w.e, w.at = P(1));
        else if (o == "down") r.down(*w.e, w.at = P(1), mods);
        else if (o == "to") r.drag(*w.e, w.at = P(1), 12);
        else if (o == "up") r.up();
        else if (o == "w") r.wheel(*w.e, w.at = P(1), q[3].getFloatValue());
        else if (o == "pull") { r.down(*w.e, P(1), mods); r.drag(*w.e, w.at = P(3), 14); r.run(60.0); r.up(); }
        else if (o == "k") r.key(keyOf(rest));
        else if (o == "t") r.type(rest);
        else if (o == "run") r.run(q[1].getDoubleValue());
        else if (o == "png") r.png(q[1]), tell = false;
        else if (o == "size") w.size(q[1].getIntValue(), q[2].getIntValue());
        else if (o == "zoom") msg([&] { zoom::set(q[1].getIntValue()); w.m().outside.zoomed(); });
        else if (o == "bak") msg([&] { r.p.desk.getFile(juce::File(rest)); });
        else if (o == "fm1" && ! M.t.joinable()) {
            juce::MemoryBlock b;
            juce::File(rest).loadFileAsData(b);
            msg([&] { r.p.setController(false); r.p.link.use(std::make_unique<Wire>()); });
            fp_new();
            if (fp_save(static_cast<const uint8_t*>(b.getData()), (uint32_t) b.getSize()) != 0) std::printf("   NOT A BACKUP\n");
            M.press = 1, M.t = std::thread(machine), M.plugged = true;
        }
        else if (o == "drop") msg([&] { const juce::StringArray fs(rest); if (w.m().isInterestedInFileDrag(fs)) w.m().filesDropped(fs, 400, 300); else std::printf("   not taken\n"); });
        else if (o == "project") { juce::MemoryBlock b; msg([&] { r.p.getStateInformation(b); juce::File(rest).replaceWithData(b.getData(), b.getSize()); }); }
        else if (o == "menu") { tell = false; msg([&] { if (auto* k = Menu::now()) for (int i = 0; i < k->size(); ++i) { const auto z = w.e->getLocalArea(k, k->line(i)); std::printf("   %d \"%s\" at %d %d\n", i, k->textOf(i).toRawUTF8(), z.getCentreX(), z.getCentreY()); } }); }
        else if (o == "pick") {
            juce::Point<float> p { -1.0f, 0.0f };
            msg([&] { if (auto* k = Menu::now()) for (int i = 0; i < k->size() && p.x < 0.0f; ++i) if (k->textOf(i) == rest) p = w.e->getLocalArea(k, k->line(i)).toFloat().getCentre(); });
            if (p.x < 0.0f) std::printf("   NO SUCH LINE\n"); else r.click(*w.e, w.at = p);
        }
        else if (o == "ls") {
            tell = false;
            msg([&] { std::vector<juce::Component*> v; Window::deep(*w.e, v); for (auto* k : v) if (k->isShowing() && (rest.isEmpty() || k->getName().containsIgnoreCase(rest) || (dynamic_cast<Touch*>(k) != nullptr && static_cast<Touch*>(k)->help.name.containsIgnoreCase(rest)))) {
                const auto z = w.e->getLocalArea(k, k->getLocalBounds());
                std::printf("   %s [%s] %d %d %d x %d\n", k->getName().toRawUTF8(), dynamic_cast<Touch*>(k) != nullptr ? static_cast<Touch*>(k)->help.name.toRawUTF8() : "", z.getCentreX(), z.getCentreY(), z.getWidth(), z.getHeight()); } });
        }
        else if (o == "steps") { tell = false; msg([&] { std::printf("   %s\n", r.p.histNames(true, 30).joinIntoString(" < ").toRawUTF8()); }); }
        else std::printf("   what?\n");
        if (tell) { r.run(o == "m" ? 60.0 : 250.0); std::printf("%s\n", w.told().toRawUTF8()); }
        std::printf(".\n");
        std::fflush(stdout);
    }
    if (M.t.joinable()) M.over = true, M.t.join();
    return 0;
}

// ---- what the hand found (29 Dec 2026) ----
bool alike(const juce::Image& a, const juce::Image& b)
{
    if (a.getBounds() != b.getBounds()) return false;
    for (int y = 0; y < a.getHeight(); ++y) for (int x = 0; x < a.getWidth(); ++x) if (a.getPixelAt(x, y) != b.getPixelAt(x, y)) return false;
    return true;
}
juce::Image seen(juce::Component& k) { juce::Image i; msg([&] { i = k.createComponentSnapshot(k.getLocalBounds()); }); return i; }
void heardAnyway(Window& w)              // a kick, a snare taken while a pattern that has none of it plays
{
    juce::Component* pic = nullptr;
    msg([&] { w.x().put(XModel::ad(3, 5, 0), 0, 0.0f); w.m().take({ Hand::Kick, 0 }); });   // (the break silent)
    w.r.run(400.0);
    w.r.key(juce::KeyPress(juce::KeyPress::spaceKey));
    w.r.run(800.0);
    float most = 0.0f;
    auto listen = [&](int s) { most = 0.0f; w.r.run(700.0, [&] { msg([&] { most = juce::jmax(most, w.x().level[s]); }); }); return most; };
    bool on = false;
    msg([&] { on = w.x().beat.playing != 0 && w.x().seq.mask[0][0] == 0; });
    check(on, "it plays, and the pattern has no kick");
    check(listen(2) < 0.001f, "no kick before a click: " + juce::String(most));
    msg([&] { pic = w.m().shelf().cell(5); });
    w.r.move(*pic, { 20.0f, 20.0f }), w.r.run(60.0);
    { juce::String q; msg([&] { q = w.m().help().now().sentence; }); check(q == "A click: it is in hand, and heard.", "what the click does is said as it is: " + q); }
    w.click(pic);
    check(listen(2) > 0.05f, "KICK 6 taken while the pattern has no kick: it is heard once, " + juce::String(most));
    msg([&] { w.m().take({ Hand::Drum, 1 }); }), w.r.run(400.0);
    msg([&] { pic = w.m().shelf().cell(2); });
    w.click(pic);
    check(listen(3) > 0.02f, "a kit taken while the pattern has no drum: heard once, " + juce::String(most));
    // with kicks in it, the pattern plays it: not doubled
    msg([&] { w.m().take({ Hand::Kick, 5 }); }), w.r.run(300.0);
    w.r.key(juce::KeyPress(juce::KeyPress::spaceKey)), w.r.run(300.0);
}
void saysItself(Window& w)               // each setting of the sheets says what IT does
{
    std::vector<std::pair<XModel::Ad, int>> all;
    juce::StringArray none, twice;
    msg([&] {
        for (auto [h, n] : { std::pair<Hand::Kind, int> { Hand::Kick, 0 }, { Hand::Drum, 1 }, { Hand::Drum, 2 }, { Hand::Drum, 3 }, { Hand::Break, 0 }, { Hand::Out, 0 } }) {
            auto gs = groups(h, n);
            gs.push_back({});
            auto put = [&](const Set& s) { if (s.kind != Set::None && s.kind != Set::Door && s.kind != Set::Button && s.k < 4) all.push_back({ s.a, s.k }); };
            for (auto& g : gs) for (auto& q : *table(h, n, g)) { put(q.head); for (auto& s : q.lines) if (! (s.a.kind == 3 && s.a.a == 2 && s.a.b < 4) && ! (s.a.kind == 1 && (s.a.a == 13 || s.a.a == 14))) put(s); }
            for (auto& s : rowSets(h, n)) put(s);
        }
    });
    int seen = 0;
    std::map<juce::String, juce::String> by;
    w.r.p.silent(false, [&](Core& q) {
        auto look = [&] {
            for (auto& [a, k] : all) {
                if (a.kind == 0) continue;
                lb_xknob_t v[4] {};
                q.xRead(&a, 1, v);
                const juce::String n(v[k].name);
                if (n.isEmpty() || (a.kind == 1 && a.a >= 101 && a.a <= 104 && k > 1)) continue;   // (an effect's own setting, by its effect)
                const auto s = says(a, k, n);
                const auto at = juce::String(a.kind) + "," + juce::String(a.a) + "," + juce::String(a.b) + "," + juce::String(a.c) + " " + juce::String(k) + " " + n;
                ++seen;
                if (s.isEmpty()) none.addIfNotAlreadyThere(at);
                else if (s.length() > 64 || ! s.endsWithChar('.')) twice.addIfNotAlreadyThere(at + ": " + s);
            }
        };
        look();
        lb_xknob_t k {};
        for (const int kind : { 1, 2, 3 }) { for (int i = 0; i < 14; ++i) { q.xTurn(XModel::ad(1, 64), kind, i == 0 ? -20 : 1, &k); look(); } q.xTurn(XModel::ad(1, 64), kind, -20, &k); }   // (the names that move with a KIND, with the tail's MODE)
        for (int i = 0; i < 8; ++i) { q.xTurn(XModel::ad(1, 76), 0, i == 0 ? -20 : 1, &k); look(); }
    });
    check(seen > 1000, "settings read: " + juce::String(seen));
    check(none.isEmpty(), juce::String(none.size()) + " settings have no sentence of their own: " + none.joinIntoString("; "));
    check(twice.isEmpty(), "too long, or no sentence: " + twice.joinIntoString("; "));
    // under the hand
    msg([&] { w.m().take({ Hand::Break }); }), w.r.run(400.0);
    Control* k = nullptr;
    msg([&] { k = w.m().sheet().find(XModel::ad(3, 0, 0), 0); });
    check(k != nullptr, "the break's GATE is on its sheet");
    if (k == nullptr) return;
    w.r.move(*k, { 10.0f, 8.0f }), w.r.run(200.0);
    juce::String s;
    msg([&] { s = w.m().help().now().sentence; });
    check(s == "Every slice of the break cut short.", "the break's GATE says what it does: " + s);
}
void titleStays(Window& w)               // a setting that isn't heard, pointed at: its column keeps its name, the help line says why
{
    w.size(1600, 1000);
    msg([&] { w.m().take({ Hand::Kick, 0 }); }), w.r.run(500.0);
    juce::Component* t = nullptr;
    Control* k = nullptr;
    msg([&] { t = w.m().sheet().title("SUB"), k = w.m().sheet().find(XModel::ad(1, 74), 1); });
    check(t != nullptr && k != nullptr && k->isShowing(), "SUB's column, RUMBLE'S LENGTH in it");
    if (t == nullptr || k == nullptr) return;
    w.r.move(w.m().head(), { 300.0f, 12.0f }), w.r.run(150.0);
    const auto a = seen(*t);
    w.r.move(*k, { 10.0f, 8.0f }), w.r.run(200.0);
    juce::String why;
    msg([&] { why = w.m().help().now().why; });
    check(why == "RUMBLE IS OFF", "the help line says why it isn't heard: " + why);
    check(alike(a, seen(*t)), "SUB is still written over its column");
    w.size(1200, 750);
}
void picture(Window& w)                  // TAIL pulled up to the END: neither its name nor its words are covered
{
    msg([&] { w.m().take({ Hand::Kick, 4 }); }), w.r.run(900.0);
    auto& v = w.m().kick();
    auto *tail = v.tail, *end = v.end;
    check(tail != nullptr && end != nullptr, "TAIL and END on the kick's picture");
    if (tail == nullptr || end == nullptr) return;
    juce::Point<float> p, q;
    int before = 0, over = 0, after = 0, endAt = 0;
    msg([&] { p = v.getLocalPoint(tail, tail->getLocalBounds().toFloat().getCentre()); if (tail->where) p = tail->where(); q = end->where(); before = v.getIndexOfChildComponent(tail); });
    w.r.down(v, p), w.r.drag(v, { p.x - 60.0f, p.y }, 4), w.r.drag(v, { q.x - 40.0f, p.y }, 8), w.r.run(200.0);
    msg([&] { over = v.getIndexOfChildComponent(tail), endAt = v.getIndexOfChildComponent(end); });
    check(over > endAt, "while TAIL is pulled its words are over END: " + juce::String(over) + ", " + juce::String(endAt));
    w.r.png("pulled");
    w.r.drag(v, { q.x, p.y }, 4), w.r.up(), w.r.run(500.0);
    msg([&] { after = v.getIndexOfChildComponent(tail), q = end->where(), p = tail->where(); });
    check(after == before, "let go, it is where it was among the others: " + juce::String(before) + ", " + juce::String(after));
    w.r.png("names");
    const auto i = seen(v);
    const auto c = col(Role::tail);
    int red = 0;
    const int x1 = juce::roundToInt(q.x) - 2, x0 = x1 - 26;
    for (int y = 1; y < 15; ++y) for (int x = x0; x < x1; ++x) { const auto z = i.getPixelAt(x, y); if (std::abs(z.getRed() - c.getRed()) + std::abs(z.getGreen() - c.getGreen()) + std::abs(z.getBlue() - c.getBlue()) < 40) ++red; }
    check(red == 0, "TAIL's name isn't written over END's (" + juce::String(red) + " of its points there; the handle at " + juce::String(p.x) + ", END at " + juce::String(q.x) + ")");
}
void lists(Window& w)                    // a list of the twenty kicks says which they are
{
    msg([&] { w.m().take({ Hand::Kick, 0 }); }), w.r.run(400.0);
    Control* k = nullptr;
    msg([&] { k = dynamic_cast<Control*>(w.m().head().part("from")); if (k != nullptr) k->v->whenListed([] {}); });
    check(k != nullptr, "ATTACK FROM is in the head line");
    if (k == nullptr) return;
    w.r.until(5000.0, [&] { return k->v->list() != nullptr; });
    juce::String s;
    int bare = 0;
    msg([&] { for (auto& i : Control::values(*k, k->v).items) { if (i.text == "KICK 9") s = i.right; if (i.text.startsWith("KICK ") && i.right.isEmpty()) ++bare; } });
    check(s == "GABBER" && bare == 0, "ATTACK FROM's list: KICK 9 is " + s + ", " + juce::String(bare) + " without a name");
}
void preset(Window& w)                   // a whole project opened over the one in hand: UNDO brings it back, and the question says so
{
    bool done = false;
    msg([&] { w.r.p.library->keepPreset("TASKS SET", [&](bool, const juce::String&) { done = true; }); });
    w.r.until(10000.0, [&] { return done && ! w.r.p.library->busy(); });
    msg([&] { w.x().put(XModel::ad(3, 5, 0), 1, 0.25f); w.m().take({ Hand::Kick, 11 }); }), w.r.run(600.0);
    const auto of = [&] { juce::String s; msg([&] { s << w.x().m.kslot << " " << w.x().val(XModel::ad(3, 5, 0), 1); }); return s; };
    const auto was = of();
    std::shared_ptr<const LibEntry> e;
    msg([&] { for (auto& i : w.r.p.library->list()->all) if (i->name == "TASKS SET") e = i; });
    check(e != nullptr, "the preset is in the library");
    if (e == nullptr) return;
    done = false;
    msg([&] { w.r.p.library->openPreset(*e, [&](bool, const juce::String&) { done = true; }); });
    w.r.until(10000.0, [&] { return done; });
    w.r.run(800.0);
    check(of() != was, "it is opened: " + of());
    w.r.undo(), w.r.run(600.0);
    check(of() == was, "UNDO brings back what was there: " + was + ", now " + of());
    int at = -1;
    juce::String ask;
    msg([&] { w.m().take({ Hand::Out }); w.m().shelf().open(Shelf::Presets); }), w.r.run(900.0);
    msg([&] { auto& l = w.m().shelf(); for (int i = 0; i < l.things(); ++i) if (l.thing(i)->name == "TASKS SET") at = i; });
    check(at >= 0, "the preset is in its list");
    if (at < 0) return;
    juce::Component* k = nullptr;
    msg([&] { k = w.m().shelf().cell(at); }), w.click(k), w.r.run(300.0);
    msg([&] { if (Ask::now() == nullptr) w.m().shelf().enter(); }), w.r.run(300.0);
    msg([&] { if (auto* a = Ask::now()) ask = a->getTitle() + " " + a->getDescription(); });
    check(ask.contains("TASKS SET") && ask.contains("UNDO brings back"), "a click on it asks first, and says so: " + ask);
    msg([] { if (auto* a = Ask::now()) a->keyPressed(juce::KeyPress(juce::KeyPress::escapeKey)); }), w.r.run(300.0);
    check(of() == was, "ESC: nothing opened: " + of());
}
void whites(Window& w)                   // what the white keys play, chosen while nothing plays: each key's picture and words follow
{
    auto& k = w.m().keys();
    auto over = [&](const char* job) {
        juce::Component* b = nullptr;
        msg([&] { b = &k.named(job); });
        const auto want = juce::String(job) == "SLICES" ? WhiteJob::Slices : WhiteJob::KickKeys;
        w.click(b);
        check(w.r.until(6000.0, [&] { return WhiteJob::of(w.x())->now() == want; }), juce::String(job) + ": the engine has it");
        w.r.run(700.0);
        w.r.move(k.key(keyNo(false, 2)), { 10.0f, 20.0f }), w.r.run(150.0);
        juce::String n;
        msg([&] { n = w.m().help().now().name; });
        return n;
    };
    over("SLICES");
    const auto a = seen(k.key(keyNo(false, 2)));
    const auto n = over("KICK KEYS");
    check(n == "WHITE KEY 3", "KICK KEYS chosen, white key 3 is a rhythm of kicks: " + n);
    check(! alike(a, seen(k.key(keyNo(false, 2)))), "and its picture isn't the slice's any more");
    const auto s = over("SLICES");
    check(s == "SLICE 3", "SLICES again: " + s);
}
void ownNames(Window& w)                 // the kick a pattern brings is called as it is in the twenty, whatever was done to them since
{
    bool ok = false;
    msg([&] {
        w.m().patterns().own(0, 0, 14);
    });
    w.r.run(700.0);
    juce::String was, now, own;
    auto read = [&](juce::String& into) { msg([&] { into = dynamic_cast<Control&>(*w.m().patterns().named("KICK")).v->text(); }); };
    read(was);
    check(was.startsWith("14 ") && was.length() > 3, "P1 brings KICK 14, by its name: " + was);
    msg([&] { ok = w.r.p.hand("KICK 14 ANOTHER", [](Core& k) { std::vector<uint8_t> b(k.kickSize()); return k.kickRead(nullptr, 0, 8, b.data()) != 0 && k.kickPut(13, b.data()) != 0; }); });
    w.r.run(900.0);
    read(now);
    check(ok && now == "14 GABBER", "KICK 9 put in KICK 14's place: P1 brings " + now);
    msg([&] { w.m().take({ Hand::Kick, 13 }); }), w.r.run(900.0);
    juce::Component* h = nullptr;
    msg([&] { for (auto* q : w.m().grid().getChildren()) if (q->getName() == "head" && h == nullptr) h = q; });
    if (h == nullptr) { check(false, "KICK's lane"); return; }
    auto& lane = *h;
    const auto lane0 = seen(lane);
    msg([&] { w.r.p.library->setName(LibSound::Kick, 13, "MINE"); });
    w.r.run(900.0);
    read(own);
    check(own == "14 MINE", "KICK 14 given a name by the hand: P1 brings " + own);
    check(! alike(lane0, seen(lane)), "and its lane says it too");
}
void kitTwice(Window& w)                 // a second click where one was enough: the same kit, one step of UNDO
{
    juce::StringArray was, now, again;
    juce::Component* k = nullptr;
    msg([&] { w.m().take({ Hand::Drum, 1 }); }), w.r.run(900.0);
    msg([&] { k = w.m().shelf().cell(0); }), w.click(k), w.r.run(600.0);
    msg([&] { k = w.m().shelf().cell(3), was = w.r.p.histNames(true, 12); });
    w.r.twice(*k, k->getLocalBounds().toFloat().getCentre()), w.r.run(900.0);
    juce::String s;
    msg([&] { for (int j = 1; j < 4; ++j) s << w.x().seq.snd[j] << " "; now = w.r.p.histNames(true, 12); });
    check(s == "SNARE 4 HAT 4 CLAP 4 ", "KIT 4 clicked twice fast: " + s);
    check(now.size() == was.size() + 1 && now[0] == "KIT 4", "one step of UNDO: " + now.joinIntoString(", ").substring(0, 60));
    w.click(k), w.r.run(700.0);
    msg([&] { again = w.r.p.histNames(true, 12); });
    check(again.size() == now.size(), "the kit in use clicked again: no step made");
}
float unlike(const P::Pic& a, const P::Pic& b)      // how unlike two pictures of a sound are: 0 the same
{
    float d = 0.0f, l = 0.0001f;
    if (a.n != b.n || a.ms != b.ms) return 1.0f;
    for (int i = 0; i < a.n; ++i) d += std::abs(a.c[(size_t) i * 5 + 1] - b.c[(size_t) i * 5 + 1]), l += std::abs(b.c[(size_t) i * 5 + 1]);
    return d / l;
}
void undoneElsewhere(Window& w)          // UNDO while another sound is in hand; taken again, it is drawn as it is heard
{
    std::shared_ptr<const P::Pic> was, other, back;
    juce::Component* k = nullptr;
    msg([&] { w.m().take({ Hand::Drum, 3 }); }), w.r.run(900.0);
    msg([&] { k = w.m().shelf().cell(1); }), w.click(k), w.r.run(1500.0);
    msg([&] { was = w.m().drum().picture(); });
    msg([&] { k = w.m().shelf().cell(4); }), w.click(k), w.r.run(1500.0);
    msg([&] { other = w.m().drum().picture(); w.m().take({ Hand::Keys, 1 }); }), w.r.run(600.0);
    w.r.undo(), w.r.run(900.0);
    msg([&] { w.m().take({ Hand::Drum, 3 }); }), w.r.run(2500.0);
    msg([&] { back = w.m().drum().picture(); });
    check(was != nullptr && other != nullptr && back != nullptr, "the clap is drawn");
    if (was == nullptr || other == nullptr || back == nullptr) return;
    check(unlike(*other, *was) > 0.1f, "KIT 5's clap doesn't look like KIT 2's: " + juce::String(unlike(*other, *was)));
    check(unlike(*back, *was) < 0.02f, "KIT 5 undone with a key in hand, the clap taken again: KIT 2's is drawn, " + juce::String(unlike(*back, *was)));
    // the kick the same
    msg([&] { w.m().take({ Hand::Kick, 3 }); }), w.r.run(1500.0);
    msg([&] { was = w.m().kick().picture(), w.x().put(XModel::ad(1, 71), 0, 0.1f); }), w.r.run(1500.0);
    msg([&] { other = w.m().kick().picture(); w.m().take({ Hand::Break }); }), w.r.run(600.0);
    w.r.undo(), w.r.run(900.0);
    msg([&] { w.m().take({ Hand::Kick, 3 }); }), w.r.run(2500.0);
    msg([&] { back = w.m().kick().picture(); });
    if (was == nullptr || other == nullptr || back == nullptr) { check(false, "the kick is drawn"); return; }
    check(unlike(*other, *was) > 0.1f && unlike(*back, *was) < 0.02f, "the kick's SUB undone with the break in hand: " + juce::String(unlike(*other, *was)) + ", then " + juce::String(unlike(*back, *was)));
}
void aHit(Window& w)                     // a clap that is a hit of a break has none of the LAB's parts: no dial that does nothing
{
    msg([&] { w.m().take({ Hand::Drum, 3 }); }), w.r.run(700.0);
    juce::Component* k = nullptr;
    msg([&] { k = w.m().shelf().cell(0); }), w.click(k), w.r.run(900.0);
    auto dials = [&] { int n = 0, dead = 0; msg([&] { for (auto* q : w.m().sheet().getChildren()) if (auto* d = dynamic_cast<Dial*>(q); d != nullptr && d->isVisible()) ++n, dead += d->v->name().isEmpty(); }); return std::make_pair(n, dead); };
    const auto a = dials();
    msg([&] { w.x().setText(XModel::ad(2, 11, 3), 0, "BREAK 3"); }), w.r.run(1200.0);
    const auto b = dials();
    w.r.png("a_hit");
    check(a.first >= 8 && a.second == 0, "the 909's clap: " + juce::String(a.first) + " dials");
    check(b.first >= 3 && b.first < a.first && b.second == 0, "a break's hit: " + juce::String(b.first) + " dials, " + juce::String(b.second) + " that turn nothing");
    w.r.undo(), w.r.run(1200.0);
    const auto c = dials();
    check(c == a, "UNDO: they are back, " + juce::String(c.first));
}
juce::Component* within(juce::Component& c, const juce::String& n)
{
    for (auto* k : c.getChildren()) { if (k->getName() == n && k->isShowing()) return k; if (auto* q = within(*k, n)) return q; }
    return nullptr;
}
void dropSaid(Window& w)                 // DROP pressed once more brings the drop sooner, as on the FM-1: the help line doesn't say it is called off; STOP calls it off
{
    juce::Component* k = nullptr;
    juce::String s;
    int at = 0, to = -1;
    msg([&] { k = within(w.m(), "DROP"); });
    if (k == nullptr) { check(false, "DROP is on the window"); return; }
    w.r.run(500.0);
    auto play = [&](bool on) { bool is = false; msg([&] { is = w.x().m.playing != 0; }); if (is != on) w.r.key(keyOf("space")), w.r.run(100.0); };
    play(true);
    auto pat = [&] { int q = -1; msg([&] { q = w.x().seq.pat; }); return q; };
    w.r.run(700.0), at = pat();
    w.click(k);
    check(w.r.until(4000.0, [&] { return w.x().drop.state == 2; }), "DROP: it builds");
    msg([&] { s = w.m().help().now().sentence; });
    check(s.contains("sooner") && ! s.contains("called off"), "one more press, the help line says: " + s);
    w.click(k);
    check(w.r.until(4000.0, [&] { return w.x().drop.state == 0; }), "it came at the loop's end, four bars weren't over");
    w.r.run(300.0), to = pat();
    check(to != at, "and it landed: from P" + juce::String(at + 1) + " into P" + juce::String(to + 1));
    w.click(k);
    w.r.until(4000.0, [&] { return w.x().drop.state == 2; });
    play(false), w.r.run(400.0);
    play(true), w.r.run(6500.0);
    check(pat() == to, "stopped, played again: no drop");
    play(false), w.r.run(300.0);
}
void diceSaid(Window& w)                 // DICE throws the BASE and the DIRT too: its words don't say it keeps them
{
    msg([&] { w.m().take({ Hand::Kick, 5 }); }), w.r.run(900.0);
    juce::Component* k = nullptr;
    juce::String s;
    msg([&] { std::vector<juce::Component*> v; Window::deep(w.m(), v); for (auto* q : v) if (auto* t = dynamic_cast<Touch*>(q); t != nullptr && t->help.name == "DICE" && q->isShowing()) k = q, s = t->help.sentence; });
    if (k == nullptr) { check(false, "DICE is on the window"); return; }
    auto now = [&] { juce::String q; msg([&] { q = w.x().val(XModel::ad(1, 65), 0) + " " + w.x().val(XModel::ad(1, 65), 1); }); return q; };
    juce::StringArray seen;
    seen.add(now());
    for (int i = 0; i < 3; ++i) w.click(k), w.r.run(600.0), seen.addIfNotAlreadyThere(now());
    check(seen.size() > 1, "DICE three times: " + seen.joinIntoString(", "));
    check(! s.contains("this BASE"), "and it says so: " + s);
    for (int i = 0; i < 3; ++i) w.r.undo();
}
void smallWords(Window& w)                // what had no words, or the wrong ones
{
    check(! arpSays("JET").containsIgnoreCase("plane"), "JET, one of ARP's: " + arpSays("JET"));
    juce::StringArray none;
    auto look = [&] { msg([&] { std::vector<juce::Component*> v; Window::deep(w.m(), v); for (auto* q : v) if (auto* t = dynamic_cast<Touch*>(q); t != nullptr && q->isShowing()) { const auto h = t->helpNow(); if (h.name.isNotEmpty() && h.sentence.isEmpty() && h.why.isEmpty()) none.addIfNotAlreadyThere(h.name); } }); };
    for (auto h : { Hand { Hand::Kick, 1, 0, {} }, Hand { Hand::Drum, 1, 0, {} }, Hand { Hand::Drum, 3, 0, {} }, Hand { Hand::Break, 0, 0, {} }, Hand { Hand::Out, 0, 0, {} }, Hand { Hand::Keys, 1, 0, {} }, Hand { Hand::Drops, 0, 0, {} } })
        msg([&] { w.m().take(h); }), w.r.run(900.0), look();
    check(none.isEmpty(), "under the hand and without a sentence: " + none.joinIntoString(", "));
}
void whitesLate(Window& w)               // the same choice while the sound comes late (a DAW's big buffers, a busy machine): it goes there, and stays there
{
    auto job = WhiteJob::of(w.x());
    juce::StringArray wrong;
    const std::pair<const char*, WhiteJob::Job> J[3] = { { "KICK KEYS", WhiteJob::KickKeys }, { "EFFECTS", WhiteJob::Effects }, { "SLICES", WhiteJob::Slices } };
    for (int late : { 40, 70, 90, 110, 130, 160, 200, 260 })
        for (auto& j : J) {
            const juce::String n(j.first);
            const auto want = j.second;
            juce::Component* b = nullptr;
            msg([&] { b = &w.m().keys().named(n); });
            w.click(b);
            for (const double t0 = nowMs(); nowMs() - t0 < 1500.0;) juce::Thread::sleep(late), w.r.block();
            WhiteJob::Job is {};
            w.r.run(500.0);
            msg([&] { is = job->now(); });
            if (is != want) wrong.add(n + " at " + juce::String(late) + " MS");
        }
    check(wrong.isEmpty(), "what the white keys play, chosen while the sound comes late: " + juce::String(wrong.size()) + " of 24 not taken: " + wrong.joinIntoString(", "));
}
int tasks(const juce::StringArray& a)
{
    Window w(a);
    heardAnyway(w);
    saysItself(w);
    titleStays(w);
    picture(w);
    lists(w);
    preset(w);
    whites(w);
    whitesLate(w);
    ownNames(w);
    kitTwice(w);
    undoneElsewhere(w);
    aHit(w);
    dropSaid(w);
    diceSaid(w);
    smallWords(w);
    return 0;
}
}
static wins::Test tByHand { "byhand", byhand };
static wins::Test tTasks { "tasks", tasks };
