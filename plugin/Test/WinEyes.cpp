// lbwin eyes [DIR]: what the eye sees (29 Dec 2026). The whole window through what a hand can take, open and fill, at the sizes, zooms and skins there are; at each stop
// every part is painted once more by itself, its letters and signs written down (Look.h, Eyes) and held against the picture without them: a word wider or higher than
// its place, cut by what is around it, hidden in part, two words over one another, under 4.5 to 1 on what is behind it (a sign: 3 to 1), a part out of the one it is in.
#include "Win.h"
#if LB_FM1_PRETEND
 #include "Fm1Machine.h"
#endif
#include <juce_audio_formats/juce_audio_formats.h>
#include <set>
#include "../Source/OwnBreaks.h"
#include "../Source/win/Ask.h"
#include "../Source/win/Editor.h"
#include "../Source/win/Fm1Panel.h"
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

namespace wins
{
std::map<juce::String, Fault>& faults() { static std::map<juce::String, Fault> f; return f; }
namespace
{
struct Word                              // one of them, in the window's own pixels
{
    win::Lettered t;
    juce::Rectangle<float> ink, box, clip;
    juce::Component* of;
    juce::String place;
    bool seen = true;
};
juce::String placeOf(juce::Component& k, juce::Component& top)
{
    juce::StringArray a;
    for (auto* p = &k; p != nullptr && p != &top; p = p->getParentComponent()) if (p->getName().isNotEmpty() && p->getName() != "main" && p->getName() != "root") a.insert(0, p->getName());
    return a.joinIntoString(" > ");
}
void tell(const juce::String& kind, const Word& w, const juce::String& where, const juce::String& more)
{
    const auto s = w.t.s.isNotEmpty() ? "\"" + w.t.s + "\"" : juce::String("a sign");
    auto& f = faults()[kind + "|" + w.place + "|" + w.t.s.retainCharacters("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz ")];
    if (f.n++ == 0) f.what = kind + ": " + s + " in " + w.place + ", " + more, f.where = where;
}
void read(juce::Component& k, juce::Component& top, juce::Rectangle<float> around, std::vector<Word>& all, const juce::String& where)
{
    if (! k.isVisible() || k.getWidth() <= 0 || k.getHeight() <= 0) return;
    const auto at = top.getLocalArea(&k, k.getLocalBounds().toFloat());
    if (auto* p = k.getParentComponent(); p != nullptr && &k != &top && ! p->getLocalBounds().expanded(1).contains(k.getBoundsInParent())) {
        Word w { {}, at, at, at, &k, placeOf(k, top) };
        // (a list's lines come and go at its edges: what matters there is what is written)
        const auto n = p->getName().isNotEmpty() || p->getParentComponent() == nullptr ? p->getName() : p->getParentComponent()->getName();
        if (k.getName() != "handle" && ! n.containsIgnoreCase("list") && n != "fm1 its" && n != "fm1 table")   // (nor a handle whose place is past the picture's end)
            tell("OUT OF ITS PART", w, where, k.getBoundsInParent().toString() + " in " + p->getName() + " " + juce::String(p->getWidth()) + " x " + juce::String(p->getHeight()));
    }
    const auto clip = around.getIntersection(at);
    if (! clip.isEmpty()) {
        const float z = at.getWidth() / (float) k.getWidth();
        win::Eyes e;
        e.blank = true;
        win::eyes = &e;
        juce::Image i(juce::Image::ARGB, juce::jmax(1, (int) std::ceil(at.getWidth())), juce::jmax(1, (int) std::ceil(at.getHeight())), true);
        {
            juce::Graphics g(i);
            g.addTransform(juce::AffineTransform::scale(z));
            { const juce::Graphics::ScopedSaveState s(g); k.paint(g); }
        }
        win::eyes = nullptr;
        const auto place = placeOf(k, top);
        for (auto& t : e.seen) {
            auto to = [&](juce::Rectangle<float> r) { return top.getLocalArea(&k, r); };
            all.push_back({ t, to(t.ink), to(t.box), to(t.clip).getIntersection(clip), &k, place });
        }
        for (auto* c : k.getChildren()) read(*c, top, clip, all, where);
    }
}
// a window laid over the rest (the menu, a question, a page, the first word): what is under it isn't there to be read
juce::Component* cover(juce::Component& top)
{
    juce::Component* c = nullptr;
    const std::function<void(juce::Component&)> in = [&](juce::Component& k) {
        for (auto* q : k.getChildren()) {
            if (! q->isVisible()) continue;
            const auto n = q->getName();
            if (juce::StringArray { "menu's ground", "question's ground", "hello", "page", "words", "computer's keys", "the daw", "old saves", "drop page" }.contains(n)) c = q;
            else in(*q);
        }
    };
    in(top);
    return c;
}
float far(juce::Colour a, juce::Colour b) { return juce::jmax(std::abs(a.getFloatRed() - b.getFloatRed()), std::abs(a.getFloatGreen() - b.getFloatGreen()), std::abs(a.getFloatBlue() - b.getFloatBlue())); }
}

void look(juce::Component& top, const juce::String& where)
{
    auto* keep = std::exchange(win::paintCount, nullptr);
    const auto whole = top.getLocalBounds().toFloat();
    std::vector<Word> all;
    read(top, top, whole, all, where);
    win::Eyes blind;
    blind.blank = true;
    win::eyes = &blind;
    const auto B = top.createComponentSnapshot(top.getLocalBounds(), true, 1.0f);
    win::eyes = nullptr;
    const auto A = top.createComponentSnapshot(top.getLocalBounds(), true, 1.0f);
    win::paintCount = keep;
    const juce::Image::BitmapData a(A, juce::Image::BitmapData::readOnly), b(B, juce::Image::BitmapData::readOnly);
    const auto px = [&](const juce::Image::BitmapData& d, int x, int y) { return d.getPixelColour(juce::jlimit(0, d.width - 1, x), juce::jlimit(0, d.height - 1, y)); };
    auto* const over = cover(top);
    for (auto& w : all) {
        if (over != nullptr && w.of != over && ! over->isParentOf(w.of)) { w.seen = false; continue; }
        const bool listed = w.place.contains("list") || w.place.contains("its kicks") || w.place.contains("its patterns");   // (a list goes on under its edge: that's what its bar says)
        const auto r = w.ink.getSmallestIntegerContainer().getIntersection(A.getBounds());
        const bool word = w.t.s.trim().isNotEmpty();
        if (r.isEmpty()) { w.seen = false; if (word && ! w.ink.isEmpty() && w.clip.isEmpty()) continue; continue; }
        // is it there to be seen, all along (another part may lie over it)
        const int parts = ! word ? 1 : juce::jlimit(1, 8, r.getWidth() / juce::jmax(4, r.getHeight()));   // (each wider than a space)
        int there = 0;
        for (int p = 0; p < parts; ++p) {
            float most = 0.0f;
            for (int x = r.getX() + r.getWidth() * p / parts; x < r.getX() + r.getWidth() * (p + 1) / parts; ++x) for (int y = r.getY(); y < r.getBottom(); ++y) most = juce::jmax(most, far(px(a, x, y), px(b, x, y)));
            there += most > 0.06f;
        }
        w.seen = there > 0;
        // how it reads: its colour against each pixel behind it, the worst fifth left out
        std::vector<float> c;
        for (int y = r.getY(); y < r.getBottom(); y += 1) for (int x = r.getX(); x < r.getRight(); x += 2) { const auto g = px(b, x, y); c.push_back(win::contrast(g.overlaidWith(w.t.c), g)); }
        std::sort(c.begin(), c.end());
        const float k = c.empty() ? 21.0f : c[c.size() / 5], least = word ? 4.5f : 3.0f;
        const auto hidden = ! w.seen && k > 1.6f;    // (something lies over it: nothing to read there)
        if (hidden) continue;
        w.seen = true;
        if (k < least - 0.05f) tell("PALE", w, where, juce::String(k, 1) + " to 1, " + w.t.c.toDisplayString(false) + ", size " + juce::String(w.t.size, 1));
        if (! word) continue;
        if (there < parts && ! listed) tell("HIDDEN IN PART", w, where, "only " + juce::String(there) + " of its " + juce::String(parts) + " parts");
        const auto n = w.ink.reduced(0.6f, 0.6f);
        if (auto cl = listed ? w.clip.withY(0.0f).withHeight(1.0e5f) : w.clip; ! cl.contains(n)) {
            const auto o = cl.getIntersection(n);
            tell("CUT", w, where, juce::String(juce::roundToInt(n.getWidth() - o.getWidth())) + " across, " + juce::String(juce::roundToInt(n.getHeight() - o.getHeight())) + " high of " + juce::String(n.getWidth(), 0) + " x " + juce::String(n.getHeight(), 0));
        }
        if (w.t.ink.getWidth() > w.t.box.getWidth() + 1.0f) tell("WIDER THAN ITS PLACE", w, where, juce::String(w.t.ink.getWidth(), 1) + " in " + juce::String(w.t.box.getWidth(), 1));
        const auto own = w.of->getLocalBounds().toFloat();
        // (a label has no edge of its own; a chain of thirty-two in a small window has 15 pixels a place)
        if (std::abs(w.t.box.getWidth() - own.getWidth()) < 1.0f && w.t.ink.getX() < 1.2f && w.t.ink.getRight() > own.getWidth() - 1.2f && ! juce::StringArray { "label", "chain place" }.contains(w.of->getName())) tell("AGAINST ITS EDGES", w, where, juce::String(w.t.ink.getWidth(), 1) + " in " + juce::String(own.getWidth(), 1));
        if (w.t.ink.getHeight() > w.t.box.getHeight() + 1.0f) tell("HIGHER THAN ITS PLACE", w, where, juce::String(w.t.ink.getHeight(), 1) + " in " + juce::String(w.t.box.getHeight(), 1));
        if (w.t.size < 12.5f) tell("SMALL", w, where, "size " + juce::String(w.t.size, 1));
    }
    for (size_t i = 0; i < all.size(); ++i) {
        const auto& p = all[i];
        if (! p.seen) continue;
        for (size_t j = 0; j < i; ++j) {
            const auto& q = all[j];
            if (! q.seen || (p.t.s.isEmpty() && q.t.s.isEmpty())) continue;
            const auto o = p.ink.getIntersection(p.clip).getIntersection(q.ink.getIntersection(q.clip));
            if (o.getWidth() > 1.2f && o.getHeight() > 1.2f) tell("OVER ANOTHER", p, where, "over " + (q.t.s.isNotEmpty() ? "\"" + q.t.s + "\"" : juce::String("a sign")) + " of " + q.place + ", " + juce::String(o.getWidth(), 0) + " x " + juce::String(o.getHeight(), 0));
        }
    }
}

namespace
{
using namespace win;
using Ad = XModel::Ad;
juce::PropertiesFile& kept() { return *ui::settings().getUserSettings(); }
juce::String tidy(const juce::String& s) { return s.toLowerCase().retainCharacters("abcdefghijklmnopqrstuvwxyz0123456789"); }
struct Tour                              // the plugin's own editor, its Documents the check's own
{
    juce::File was = Fm1Desk::homeAt, home = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("lbwin-eyes-" + juce::Uuid().toString());
    Rig r;
    wins::Kept<win::Editor> e;
    juce::String size, state;
    int stops = 0;
    explicit Tour(const juce::StringArray& a, bool first = false) : r(a.isEmpty() || a[0] == "-" ? juce::File() : juce::File(a[0]))
    {
        msg([&] {
            home.createDirectory(), Fm1Desk::homeAt = home;
            kept().setValue("oneBefore", false), kept().setValue("oneClear", false), kept().setValue("helloSeen", ! first), kept().setValue("importAsked", ! first), kept().setValue("oneW", 1200), kept().setValue("oneH", 750);
            zoom::set(0);
            e.reset(dynamic_cast<win::Editor*>(r.p.createEditor())); e->addToDesktop(ALONE); e->setTopLeftPosition(0, 0); e->setVisible(true);
        });
        r.drive(e.get());
        r.until(20000.0, [&] { return r.p.library->list()->whole && ! r.p.library->busy(); });
        r.run(400.0);
    }
    ~Tour() { r.drive(nullptr); msg([&] { e.reset(); zoom::set(0); }); home.deleteRecursively(); Fm1Desk::homeAt = was; }
    Main& m() { return *e->main(); }
    XModel& x() { return m().ctx().x; }
    void to(int w, int h, int z = 0)
    {
        msg([&] { zoom::set(z); e->setSize(w, h); m().outside.zoomed(); });
        size = juce::String(w) + "x" + juce::String(h) + (z > 0 ? "z" + juce::String(z) : "");
        r.run(250.0);
    }
    void stop(const juce::String& n, double wait = 160.0, bool pic = true)
    {
        r.run(wait);
        const auto name = tidy(state) + (state.isEmpty() ? "" : "_") + tidy(n) + "_" + size;
        msg([&] { wins::look(*e, name); });
        ++stops;
        if (pic) r.png(name);
    }
    void take(const Hand& h) { msg([&] { m().take(h); }); }
    void esc() { r.key(juce::KeyPress(juce::KeyPress::escapeKey)); r.run(60.0); }
    std::vector<juce::Component*> all() { std::vector<juce::Component*> v; const std::function<void(juce::Component&)> in = [&](juce::Component& c) { for (auto* k : c.getChildren()) if (k->isVisible()) v.push_back(k), in(*k); }; msg([&] { in(*e); }); return v; }

    // ---- what a hand takes ----
    void hands(bool wide)                // wide: every kick, every key and layer; else one of each kind
    {
        for (int k : wide ? std::vector<int> { 0, 4, 9, 14, 19 } : std::vector<int> { 4 }) { take({ Hand::Kick, k }); stop("kick " + juce::String(k + 1), 700.0); }
        for (int d : { 1, 2, 3 }) { take({ Hand::Drum, d }); stop("drum " + juce::String(d), 500.0); }
        take({ Hand::Break }), stop("break", 500.0);
        take({ Hand::BrkSeq, -1 }), stop("brkseq the break");
        take({ Hand::BrkSeq, 0 }), stop("brkseq bp1");
        take({ Hand::Out }), stop("out");
        int n = 0;
        for (int k = 0; k < 27; ++k) if (keyAt(k).black && (wide || n < 2)) { ++n; for (int l = 0; l < (wide || n == 1 ? 4 : 1); ++l) take({ Hand::Keys, k, l }), stop("key " + juce::String(k) + " layer " + juce::String(l)); }
        take({ Hand::Drops, 0 }), stop("drops lands 0");
        for (int t : { 0, 1 }) for (int q : { 0, 1 }) { msg([&] { m().drops()->tab(t), m().drops()->part(q); }); stop("drops " + juce::String(t) + " " + juce::String(q)); }
        take({ Hand::Library }), stop("library");
        take({ Hand::Fm1 }), stop("fm1");
        msg([&] { m().fm1().show(Fm1Panel::Machine); }), stop("fm1 machine");
        if (auto* tabs = named("SETUP")) if (auto* t = dynamic_cast<Tabs*>(tabs)) for (int i = 0; i < t->names.size(); ++i) { juce::Rectangle<int> q; msg([&] { q = t->cell(i); }); r.click(*t, q.toFloat().getCentre()); stop("fm1 machine " + juce::String(i)); }
        msg([&] { m().fm1().show(Fm1Panel::Exchange); });
        take({ Hand::Kick, 4 });
    }
    juce::Component* named(const juce::String& n) { for (auto* k : all()) if (auto* t = dynamic_cast<Touch*>(k); t != nullptr && (t->getName() == n || t->help.name == n)) return k; return nullptr; }
    void opened()                        // every group of every sheet
    {
        for (auto [kind, n, name] : { std::tuple<Hand::Kind, int, const char*> { Hand::Kick, 4, "kick" }, { Hand::Drum, 1, "snare" }, { Hand::Drum, 2, "hat" }, { Hand::Drum, 3, "clap" }, { Hand::Break, 0, "break" }, { Hand::Out, 0, "out" } })
            for (auto& g : groups(kind, n)) { Hand h { kind, n }; h.group = g; take(h); stop(juce::String(name) + " " + g, 200.0); }
        take({ Hand::Kick, 4 });
    }
    void shelves()
    {
        static const char* const N[] = { "kicks", "kicklib", "kits", "drumlib", "ofbreak", "breaks", "mine", "playlist", "seqs", "effects", "presets", "pats", "patlib" };
        for (int i = 0; i < Shelf::TABS; ++i) {
            take(i <= 1 ? Hand { Hand::Kick, 4 } : i <= 3 ? Hand { Hand::Drum, 1 } : i <= 7 ? Hand { Hand::Break } : i == 8 ? Hand { Hand::BrkSeq, 0 } : i == 9 ? Hand { Hand::Out } : Hand { Hand::Kick, 4 });
            msg([&] { if (i >= Shelf::Pats) m().shelf().show({ Hand::Pattern, 0 }); m().shelf().open((Shelf::Tab) i); });
            stop(juce::String("shelf ") + N[i], 500.0);
        }
        msg([&] { m().shelf().open(Shelf::Kicks); });
        r.key(juce::KeyPress('f', juce::ModifierKeys::commandModifier, 0)), r.run(100.0), r.type("ZZQ"), stop("shelf nothing found", 400.0), esc(), esc();
    }
    void pages()
    {
        for (auto [n, f] : { std::pair<const char*, void (*)(Main&)> { "about", MainMenu::about }, { "news", MainMenu::news }, { "computer keys", MainMenu::keys }, { "daw", MainMenu::daw }, { "old saves", MainMenu::oldSaves } })
            msg([&, f = f] { f(m()); }), stop(juce::String("page ") + n, 250.0), esc();
        msg([&] { MainMenu::open(m()); });
        stop("menu");
        // (each of its lines that opens another)
        int lines = 0;
        msg([&] { if (auto* q = Menu::now()) lines = q->size(); });
        for (int i = 0; i < lines; ++i) {
            juce::Rectangle<int> z;
            Menu* q = nullptr;
            msg([&] { q = Menu::now(); if (q != nullptr) z = q->line(i); });
            if (q == nullptr) break;
            if (z.isEmpty()) continue;
            const int before = childBoxes();
            r.move(*q, z.toFloat().getCentre()), r.run(450.0);
            if (childBoxes() != before) stop("menu " + juce::String(i));
        }
        msg([] { Menu::shut(); });
        msg([&] { m().ask(m().head(), "THE KICKS OF THIS PROJECT, AS THEY CAME?", "All twenty kicks go back to what they were on a new FM-1. UNDO brings them all back. The FM-1 itself is not touched.", { "ALL TWENTY KICKS", "ONLY THIS ONE", "LEAVE THEM" }, [](int) {}); });
        stop("question");
        esc();
        // a sound file let go on the window
        const auto f = aLoop(home.getChildFile("A LOOP FROM ELSEWHERE 170.wav"), 3);
        msg([&] { m().filesDropped(juce::StringArray(f.getFullPathName()), 400, 300); });
        stop("a break dropped", 2500.0);
        esc(), take({ Hand::Kick, 4 });
    }
    int childBoxes() { int n = 0; msg([&] { if (auto* q = Menu::now()) n = q->getNumChildComponents(); }); return n; }
    void lists()                         // each list that a click opens, each right click's
    {
        std::set<juce::String> seen;
        for (auto h : { Hand { Hand::Kick, 4 }, Hand { Hand::Drum, 1 }, Hand { Hand::Break }, Hand { Hand::BrkSeq, 0 }, Hand { Hand::Out }, Hand { Hand::Keys, 2 }, Hand { Hand::Drops, 0 }, Hand { Hand::Fm1 }, Hand { Hand::Library } }) {
            take(h), r.run(400.0);
            for (int side = 0; side < 2; ++side) for (size_t i = 0;; ++i) {
                const auto v = all();
                if (i >= v.size()) break;
                auto* k = v[i];
                juce::String n;
                bool pick = false, in = false;
                msg([&] {
                    auto* t = dynamic_cast<Touch*>(k);
                    in = t != nullptr && k->isShowing() && e->getLocalBounds().contains(e->getLocalArea(k, k->getLocalBounds()).getCentre());
                    if (in) pick = dynamic_cast<Pick*>(k) != nullptr, n = placeOf(*k, *e) + (dynamic_cast<Control*>(k) != nullptr ? static_cast<Control*>(k)->v->name() : t->help.name);
                });
                if (! in || (side == 0 && ! pick) || ! seen.insert(juce::String(side) + n).second) continue;
                if (side == 0) r.click(*k); else { juce::Point<float> c; msg([&] { c = k->getLocalBounds().toFloat().getCentre(); }); r.right(*k, c); }
                bool open = false;
                r.run(80.0);
                msg([&] { open = Menu::now() != nullptr; });
                if (open) stop(juce::String(side == 0 ? "list " : "right ") + n.fromLastOccurrenceOf(" > ", false, false), 120.0);
                msg([] { Menu::shut(); });
                r.run(40.0);
            }
        }
        take({ Hand::Kick, 4 });
    }

    static juce::File aLoop(const juce::File& to, int f)   // (made here: nobody's)
    {
        juce::WavAudioFormat w;
        const int n = 44100 * 60 * 8 / 170;
        juce::AudioBuffer<float> b(1, n);
        for (int i = 0; i < n; ++i) { const int per = 44100 * 60 / 170 / 2, k = i % per; b.setSample(0, i, 0.7f * std::exp(-(float) k / (2500.0f - 400.0f * (float) f)) * std::sin((float) k * ((i / per) % 2 ? 0.21f : 0.013f + 0.004f * (float) f))); }
        if (std::unique_ptr<juce::AudioFormatWriter> o(w.createWriterFor(new juce::FileOutputStream(to), 44100.0, 1, 16, {}, 0)); o != nullptr) o->writeFromAudioSampleBuffer(b, 0, n);
        return to;
    }
    // ---- everything in use, everything long ----
    void full()
    {
        // the player's own breaks, their names as long as they go
        const auto from = home.getChildFile("elsewhere");
        from.createDirectory();
        for (int f = 0; f < 3; ++f) {
            const auto wav = aLoop(from.getChildFile(juce::String("WWMMWWMMWWM") + juce::String(f) + " A VERY LONG FILE NAME 170 BPM.wav"), f);
            int id = 0;
            OwnBreaks::Draft d;
            msg([&] { id = r.p.ownBreaks->drop(wav); });
            uint32_t at = 0;
            r.until(8000.0, [&] { r.p.ownBreaks->draftIfNew(id, at, d); return d.state == OwnBreaks::Draft::Ready || d.state == OwnBreaks::Draft::Refused; });
            bool done = false;
            msg([&] { r.p.ownBreaks->setName(id, juce::String("WWMMWWMMWWM") + juce::String(f)); r.p.ownBreaks->add(id, [&](bool ok, int, const juce::String& s) { done = true; check(ok, "a break of one's own: " + s); }); });
            r.until(8000.0, [&] { return done; });
        }
        // twenty kicks named, each effect of the kick and the mix on
        msg([&] { for (int k = 0; k < 20; ++k) r.p.library->setName(LibSound::Kick, k, (juce::String("WARMWOMMWARMWOMM") + juce::String(k + 1) + " MAXIMUM").substring(0, 24)); });
        for (auto kind : { Hand::Kick, Hand::Drum, Hand::Break, Hand::Out }) if (const auto* t = table(kind, kind == Hand::Drum ? 1 : 0)) for (auto& col : *t) if (col.slot.kind != 0) {
            msg([&] { x().effects(col.slot); });
            r.until(1500.0, [&] { const auto* l = x().effects(col.slot); return l != nullptr && ! l->v.isEmpty(); });
            msg([&] { if (const auto* l = x().effects(col.slot)) { int best = 0; for (int i = 0; i < l->v.size(); ++i) if (l->v[i].length() > l->v[best].length()) best = i; x().setEffect(col.slot, best); } });
            r.run(120.0);
        }
        // steps everywhere, repeated and moved; the patterns full; a chain of eight; each pattern its own sounds
        r.p.hand("STEPS", [](Core& k) {
            for (int d = 0; d < 4; ++d) for (int s = d; s < 64; s += d + 1) { k.step(1, d, s, 0, 0); k.step(2, d, s, 1, 2); k.step(2, d, s, 0, d & 1 ? 7 : -7); k.step(2, d, s, 2, 1); }
            for (int s = 0; s < 32; ++s) { k.step(4, s, 0, 0, s * 5 % 9 + 1); if (s % 3 == 0) k.step(4, s, 0, 1, -7); if (s % 5 == 0) k.step(4, s, 0, 2, 3); if (s % 7 == 0) k.step(4, s, 0, 3, 1); }
            for (int p = 0; p < 16; ++p) for (int w = 0; w < 3; ++w) k.patOwn(p, w, 1 + p);
            for (int i = 0; i < 8; ++i) k.chainDo(1, 0, i, 15 - i), k.chainDo(1, 1, i, i);
            k.chainDo(3, 0, 0, 0);
            return true;
        });
        msg([&] { for (int p = 1; p < 16; ++p) m().patterns().onto(0, p); });
        r.run(1500.0);
        // every value at the longest it is written
        int n = 0;
        for (auto kind : { Hand::Kick, Hand::Drum, Hand::Break, Hand::Out }) {
            take({ kind, kind == Hand::Drum ? 1 : kind == Hand::Kick ? 4 : 0 }), r.run(200.0);
            for (auto* k : all()) {
                auto* q = dynamic_cast<Control*>(k);
                if (q == nullptr || q->v == nullptr || q->v->address() == nullptr || (kind == Hand::Kick ? q->v->address()->kind != 1 : kind == Hand::Drum ? q->v->address()->kind != 2 : q->v->address()->kind == 1 || q->v->address()->kind == 2)) continue;
                msg([&] { if (const auto* l = q->v->list(); l != nullptr && l->size() > 1) { int best = l->size() - 1; for (int i = l->size(); --i >= 0;) if ((*l)[i].length() > (*l)[best].length()) best = i; if (l->size() < 60) { q->v->begin(), q->v->set(best), q->v->end(), ++n; } } });
                r.run(12.0);
            }
        }
        check(n > 60, "every setting in sight at its longest value: " + juce::String(n));
        r.run(600.0);
    }
};
// what was found by looking, 29 Dec 2026, each asked for by itself
void found(Tour& t)
{
    auto& r = t.r;
    t.to(1200, 750);
    const auto lit = [&] {               // the lanes whose heads are filled, as painted
        juce::StringArray n;
        for (auto* k : t.all()) if (k->getName() == "head" && dynamic_cast<Touch*>(k) != nullptr) msg([&] {
            const auto i = k->createComponentSnapshot(k->getLocalBounds(), true, 1.0f);
            if (contrast(i.getPixelAt(6, 2), col(Role::panel)) > 1.6f) n.add(static_cast<Touch*>(k)->help.name);
        });
        return n.joinIntoString(",");
    };
    t.take({ Hand::Break }), r.run(200.0), same(lit(), "BREAK", "the break in hand: its lane alone is filled");
    t.take({ Hand::Keys, 1 }), r.run(200.0), same(lit(), "", "a key in hand: no lane is filled");
    t.take({ Hand::Library }), r.run(200.0), same(lit(), "", "the library: no lane is filled");
    // a filled lane's fader: how far it is up is seen in every colour (PAPER's lane is black)
    const int skin = ui::curIndex();
    t.take({ Hand::Out });
    for (int k = 0; k <= ui::persoIndex(); ++k) {
        msg([&] { ui::setSkin(k); skinChanged(*t.e); }), r.run(60.0);
        float far = 0.0f;
        for (auto* q : t.all()) if (auto* l = dynamic_cast<Level*>(q); l != nullptr && l->onFill != Role::N && l->names.contains("MAX OUT")) msg([&] {
            const auto i = l->createComponentSnapshot(l->getLocalBounds(), true, 1.0f);
            far = contrast(i.getPixelAt(3, 3), i.getPixelAt(l->getWidth() - l->valueWidth - 8, 3));
        });
        if (far < 1.15f || k == 5) check(far >= 1.15f, "skin " + juce::String(k) + ": MAX OUT's fader on its filled lane, " + juce::String(far, 2) + " to 1");
    }
    msg([&] { ui::setSkin(skin); skinChanged(*t.e); });
    // steps framed on the break's lane, then the kick in hand: the frame isn't the tools' any more
    bool any = true;
    t.take({ Hand::Break }), r.run(200.0);
    msg([&] { t.m().grid().steps.frame(Steps::Break, Steps::Break, 2, 5), any = t.m().grid().steps.any(); });
    check(any, "four steps of the break framed");
    t.take({ Hand::Kick, 4 }), r.run(200.0);
    msg([&] { any = t.m().grid().steps.any(); });
    check(! any, "the kick in hand: they are let go");
    // and a lane's own right click takes the tools there: a step framed on another one isn't theirs
    msg([&] { t.m().grid().steps.frame(Steps::Hat, Steps::Hat, 16, 16); }), r.run(60.0);
    for (auto* k : t.all()) if (k->getName() == "head" && dynamic_cast<Touch*>(k) != nullptr && static_cast<Touch*>(k)->help.name == "SNARE") { r.right(*k, { 30.0f, 8.0f }); break; }
    r.run(120.0);
    msg([&] { any = t.m().grid().steps.any(); Menu::shut(); });
    check(! any && t.m().grid().steps.hand == Steps::Snare, "the snare lane's right click: the hat's step is let go");
    t.take({ Hand::Kick, 4 });
    // KIT's right click: its list as its click gives it, each number with its three names. BASE's list is a list, not as wide as its row
    const auto listOf = [&](juce::Component& k, juce::Point<float> p) {
        std::pair<juce::StringArray, int> a { {}, 0 };
        r.right(k, p), r.run(200.0);
        std::vector<juce::Component*> v;
        msg([&] { if (auto* m = Menu::now()) for (auto* q : m->getChildren()) v.push_back(q), a.second = juce::jmax(a.second, q->getWidth()); });
        for (auto* q : v) { Eyes e; msg([&] { eyes = &e; q->createComponentSnapshot(q->getLocalBounds()); eyes = nullptr; }); for (auto& w : e.seen) a.first.add(w.s); }
        msg([] { Menu::shut(); });
        return a;
    };
    for (auto* k : t.all()) if (auto* p = dynamic_cast<Pick*>(k); p != nullptr && p->v->name() == "KIT") {
        const auto a = listOf(*p, { 20.0f, 8.0f });
        check(a.first.contains("909, 909 CH, 909"), "KIT's right click: the names beside the numbers (" + juce::String(a.first.size()) + " words)");
        break;
    }
    for (auto* k : t.all()) if (auto* p = dynamic_cast<Dial*>(k); p != nullptr && ! p->names.isEmpty() && p->names[0] == "HOW MUCH") {
        const auto a = listOf(*p, { 20.0f, 20.0f });
        check(a.first[0] == "DRIVE, HOW MUCH" || a.first[0] == "DISTO, HOW MUCH", "a kick's DRIVE, right clicked: the list says whose it is, " + a.first[0]);
        break;
    }
    for (auto* k : t.all()) if (auto* p = dynamic_cast<Choice*>(k); p != nullptr && p->label == "BASE") {
        const auto a = listOf(*p, { 60.0f, 8.0f });
        check(a.first.contains("OLDSKOOL") && a.second <= 300, "BASE's list: " + juce::String(a.second) + " wide");
        break;
    }
    // CHANCE has its name in the smallest window
    t.to(1000, 650);
    const auto says = [&](juce::Component& k) { Eyes e; msg([&] { eyes = &e; k.createComponentSnapshot(k.getLocalBounds()); eyes = nullptr; }); juce::StringArray a; for (auto& w : e.seen) a.add(w.s); return a; };
    // a new project's patterns are all empty, the sixteens never opened too
    r.run(300.0);
    { int lit = 0; msg([&] { for (int p = 0; p < 64; ++p) lit += XModel::written(t.x().pats[p]); }); check(lit == 0, "a new project: " + juce::String(lit) + " of its 64 patterns said written"); }
    // the library opens on the kick in hand, the one its list frames, not on the one looked at last time
    t.take({ Hand::Library }), r.run(300.0), t.take({ Hand::Kick, 7 }), r.run(400.0), t.take({ Hand::Library }), r.run(400.0);
    for (auto* k : t.all()) if (k->getName() == "library page") { const auto w = says(*k); same(w[w.indexOf("LIBRARY") + 1], "SPINE", "kick 8 in hand, the library opened: what it shows"); }
    // sixteen patterns in sight, the last in hand, then eight: it is still there
    t.to(1200, 750), msg([&] { t.m().patterns().go(15); }), r.run(400.0), t.to(1000, 650), r.run(300.0);
    { bool there = false; for (auto* k : t.all()) if (k->getName() == "pattern") there = there || says(*k).contains("P16"); check(there, "P16 in hand, the window made smaller: it is among the eight in sight"); }
    msg([&] { t.m().patterns().go(0); }), r.run(400.0), t.take({ Hand::Kick, 0 }), r.run(200.0);
    juce::Component* chance = nullptr;
    msg([&] { chance = t.m().grid().tool("CHANCE"); });
    check(chance != nullptr && says(*chance).contains("CHANCE"), "1000 x 650: CHANCE is written before its value: " + (chance != nullptr ? says(*chance).joinIntoString(" ") : juce::String()));
    // an effect with two pages has the whole width for them; an empty place has no rule of its own
    const auto widest = [&](int effect) {
        const Ad slot = XModel::ad(3, 2, 0, 0);
        msg([&] { const auto* l = t.x().effects(slot); if (l != nullptr && l->v.size() > effect) t.x().setEffect(slot, effect); });
        Hand h { Hand::Out, 0 }; h.group = "FX 1"; t.take(h), r.run(500.0);
        int last = 0, w = 1;
        msg([&] { w = t.m().sheet().getWidth(); for (auto* k : t.m().sheet().getChildren()) if (k->getName() == "title" && k->isVisible() && k->getY() > 0) last = juce::jmax(last, k->getX()); });
        return 100 * last / w;
    };
    t.to(1200, 750);
    r.until(1500.0, [&] { const auto* l = t.x().effects(XModel::ad(3, 2, 0, 0)); return l != nullptr && ! l->v.isEmpty(); });
    const int two = widest(1);
    check(two >= 60, "an effect other than COMP: its last page begins at " + juce::String(two) + "% of the sheet, no empty column after it");
    widest(0);
    // OLD SAVES: each dial has its word
    msg([&] { MainMenu::oldSaves(t.m()); }), r.run(200.0);
    int dials = 0, worded = 0;
    for (auto* k : t.all()) if (auto* d = dynamic_cast<Dial*>(k); d != nullptr && d->getParentComponent()->getName() == "old saves") { ++dials; if (says(*d).size() >= 2) ++worded; }
    check(dials > 0 && worded == dials, "OLD SAVES: " + juce::String(worded) + " of " + juce::String(dials) + " dials say what they are");
    t.esc();
    // THE MACHINE in a big window: its lower third
    t.to(1600, 1000), t.take({ Hand::Fm1 });
    msg([&] { t.m().fm1().show(Fm1Panel::Machine); }), r.run(400.0);
    for (auto* k : t.all()) if (k->getName() == "fm1 machine") {
        int low = 0, h = 1;
        msg([&] { h = k->getHeight(); for (auto* q : k->getChildren()) if (q->isVisible()) low = juce::jmax(low, q->getBottom()); });
        check(100 * low / h >= 85, "THE MACHINE at 1600 x 1000 (" + juce::String(k->getWidth()) + " x " + juce::String(h) + "): it goes down to " + juce::String(100 * low / h) + "%");
    }
    msg([&] { t.m().fm1().show(Fm1Panel::Exchange); });
    same(win::apart("70 %"), "70%", "a percentage is written one way"), same(win::apart("680MS"), "680 MS", "milliseconds keep away from their number, as drawn"), same(win::apart("100 HZ"), "100HZ", "hertz stand against theirs, as drawn");
    t.take({ Hand::Kick, 4 });
}
// an FM-1 plugged in: read, two kicks changed here, sent, asked for on it, taken; each stop looked at
void machineToo(Tour& t, bool whole)
{
   #if LB_FM1_PRETEND
    using At = Fm1State::At;
    auto& r = t.r;
    auto& p = r.p;
    const auto is = [&](At a, double ms) { return r.until(ms, [&] { return p.fm1State->now().at == a; }); };
    const auto rest = [&] { r.until(60000.0, [&] { return ! p.desk.busy() && ! p.link.busy() && p.fm1State->caughtUp() && t.m().fm1().settled(); }), r.run(300.0); };
    juce::MemoryBlock plain;
    juce::String rep;
    msg([&] { p.setController(false); p.link.use(std::make_unique<Wire>()); p.exportFm1(plain, rep); });
    fp_new();
    check(plain.getSize() > 1000 && fp_save(static_cast<const uint8_t*>(plain.getData()), (uint32_t) plain.getSize()) == 0, "the FM-1 has its save");
    M.press = 0, M.over = false, M.t = std::thread(::machine), M.plugged = true;
    check(r.until(20000.0, [&] { return p.fm1State->now().at != At::None; }), "plugged in: seen");
    const auto sizes = whole ? std::vector<std::pair<int, int>> { { 1200, 750 }, { 1000, 650 }, { 1600, 1000 }, { 1920, 1080 } } : std::vector<std::pair<int, int>> { { 1200, 750 }, { 1000, 650 }, { 1600, 1000 } };
    const auto all = [&](const juce::String& n) { for (auto [W, H] : sizes) t.to(W, H), t.stop(n, 150.0); };
    t.take({ Hand::Fm1 }), rest();
    if (p.fm1State->now().at == At::There) { juce::Component* b = nullptr; msg([&] { b = t.m().fm1().named("READ AGAIN"); }); r.click(*b); r.until(5000.0, [&] { return p.desk.busy(); }); rest(); }
    all("fm1 read");
    msg([&] { p.putKicksVst({ p.kickRead(nullptr, 13), p.kickRead(nullptr, 16) }, { 4, 5 }); });
    r.run(400.0), rest();
    check(is(At::Here, 20000.0), "changed here");
    all("fm1 changed here");
    // (29 Dec 2026: the list of what differs went as it was sent, and the wall said the twenty the same)
    const auto marks = [&](const char* when) {
        juce::String m;
        bool known = false;
        msg([&] { t.m().shelf().open(Shelf::Kicks); });
        r.run(150.0);
        msg([&] { known = t.m().shelf().comparing(); for (int i = 0; i < 20; ++i) if (const auto* q = t.m().shelf().thing(i); q != nullptr) m << (int) q->fm1; });
        check(known && m == "00001100000000000000", juce::String(when) + ": the wall says which two differ: " + m);
    };
    marks("changed here");
    M.asked = -1.0e9, M.fast = 1.0;
    msg([&] { t.m().fm1().go(); });
    check(is(At::Sending, 8000.0), "it goes"), marks("it goes"), t.stop("fm1 sending", 60.0);
    check(is(At::Press, 60000.0), "its screen asks"), marks("SEL is waited for");
    all("fm1 press sel");                // (its clock the true one meanwhile: the question has thirty seconds)
    M.back = false, M.press = 1;         // (away for as long as it takes to be seen gone: it comes back in 40 ms here)
    check(is(At::Restart, 60000.0), "SEL: it restarts"), marks("it restarts"), t.stop("fm1 restarts", 20.0);
    M.back = true;
    M.fast = FAST;
    check(r.until(60000.0, [&] { return p.fm1State->now().sent; }), "sent and checked");
    rest(), all("fm1 sent");
    M.over = true;
    if (M.t.joinable()) M.t.join();
   #else
    juce::ignoreUnused(t, whole);
   #endif
}
int eyes(const juce::StringArray& a)
{
    const bool whole = a.size() > 1 && a[1] == "whole";
    const int was = ui::curIndex();
    if (a.size() > 1 && a[1] == "found") { Tour t(a); found(t); for (auto& [k, f] : faults()) check(false, f.what + ", at " + f.where); return 0; }
    if (a.size() > 1 && a[1] == "machine") { Tour t(a); t.to(1200, 750), t.state = "machine", machineToo(t, false); for (auto& [k, f] : faults()) check(false, f.what + ", at " + f.where); return 0; }
    { Tour t(a, true); t.state = "first"; for (auto [W, H] : { std::pair<int, int> { 1200, 750 }, { 1000, 650 }, { 1600, 1000 } }) t.to(W, H), t.stop("hello", 300.0); }
    Tour t(a);
    auto everywhere = [&](bool wide) {
        if (whole) for (auto [W, H] : { std::pair<int, int> { 1100, 700 }, { 1600, 1000 }, { 2560, 1440 }, { 3840, 2160 }, { 1500, 700 }, { 1100, 1000 } }) t.to(W, H), t.hands(false), t.opened();
        t.to(1200, 750), t.hands(wide), t.opened(), t.shelves(), t.pages();
        t.to(1000, 650), t.hands(false), t.opened(), t.shelves(), t.pages();
        if (whole) t.to(1600, 1000), t.shelves(), t.pages(), t.to(1000, 650), t.lists(), t.to(1600, 1000), t.lists();
    };
    found(t);
    t.state = "new", everywhere(whole);
    // the other colours: each thing once
    for (int k = 0; k <= ui::persoIndex(); ++k) {
        if (! whole && k > 5 && k != ui::persoIndex()) continue;
        msg([&] { ui::setSkin(k); skinChanged(*t.e); });
        t.state = "skin" + juce::String(k), t.to(1200, 750);
        const Hand hs[] = { { Hand::Kick, 4 }, { Hand::Drum, 1 }, { Hand::Break }, { Hand::BrkSeq, 0 }, { Hand::Out }, { Hand::Keys, 2 }, { Hand::Drops, 0 }, { Hand::Fm1 }, { Hand::Library } };
        for (auto& h : hs) t.take(h), t.stop("hand " + juce::String((int) h.kind), 300.0, h.kind == Hand::Kick || h.kind == Hand::Out);
        msg([&] { MainMenu::open(t.m()); }), t.stop("menu", 120.0, false), msg([] { Menu::shut(); });
    }
    msg([&] { ui::setSkin(was); skinChanged(*t.e); });
    t.state = "full", t.to(1200, 750), t.full(), everywhere(false);
    // (high and narrow, wide and low, all in use: sixteen patterns' tiles, a chain of eight, the keys' four knobs, the drops' low tiles)
    if (! whole) t.to(1100, 1000), t.hands(false), t.to(1500, 700), t.hands(false);
    if (whole) for (int z : { 80, 90, 110, 125, 150, 175, 200 }) t.to(1000 * juce::jmax(100, z) / 100, 650 * juce::jmax(100, z) / 100, z), t.hands(false);
    t.state = "machine", machineToo(t, whole);
    std::printf("   %d stops\n", t.stops);
    for (auto& [k, f] : faults()) check(false, f.what + ", at " + f.where + " (" + juce::String(f.n) + ")");
    return 0;
}
Test it { "eyes", eyes };
}
}
