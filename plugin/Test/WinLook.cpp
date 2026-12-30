// lbwin look [DIR]: the look and the controls everybody uses. The gallery: every control in every state on one page, at two sizes, two zooms, two skins; then each
// gesture done with a real mouse and keyboard on real settings, what the core holds after it, what was painted for it; three hundred controls at rest.
#include "Win.h"

namespace
{
using namespace win;
using wins::Rig;
using wins::check;
using wins::same;
using wins::msg;
using Pt = juce::Point<float>;
juce::Rectangle<float> R(int x, int y, int w, int h) { return { (float) x, (float) y, (float) w, (float) h }; }
XModel::Ad ad(int kind, int a, int b = 0, int c = 0) { return XModel::ad(kind, a, b, c); }

// ---- the gallery ----
struct Target1 : juce::Component, Target   // a tile that takes a kick
{
    Ctx& c;
    juce::String t;
    bool aim = false;
    int got = 0;
    Cargo last;
    Target1(Ctx& q, juce::String s) : c(q), t(std::move(s)) { setName("tile"); }
    bool takes(const Cargo& k, juce::Point<int>) override { return k.kind == Cargo::Kick; }
    juce::String would(const Cargo& k, juce::Point<int>) override { return "Let go: " + k.name + " goes to " + t + "."; }
    void aimed(const Cargo* k, juce::Point<int>) override { if (aim != (k != nullptr)) { aim = k != nullptr; repaint(); } }
    void given(const Cargo& k, juce::Point<int>) override { ++got; last = k; t = k.name; repaint(); }
    void paint(juce::Graphics& g) override
    {
        painted(*this);
        card(g, getLocalBounds().toFloat(), false, false, aim);
        text(g, t, getLocalBounds().toFloat().reduced(8.0f, 0.0f), 14.0f, Bold, Role::ink);
    }
};
struct Faces : juce::Component           // what a hand can't hold still for a picture: the states side by side, the signs, the colours
{
    Faces() { setName("states"); setOpaque(false); }
    void paint(juce::Graphics& g) override
    {
        painted(*this);
        const std::pair<const char*, Face> f[] = { { "REST", {} }, { "UNDER", { .over = true } }, { "PRESSED", { .down = true } }, { "ON", { .on = true } }, { "MAIN", { .main = true } },
                                                   { "NOTHING", { .dim = true } }, { "TAB", { .focus = true } }, { "TAKES IT", { .dashed = true } } };
        float x = 0.0f;
        for (auto& [s, q] : f) { const auto r = juce::Rectangle<float>(x, 0.0f, 76.0f, 24.0f); text(g, s, r, 14.0f, Bold, face(g, r, q), juce::Justification::centred); x += 80.0f; }
        x = 4.0f;
        for (int i = 0; i <= (int) Icon::circle; ++i) { icon(g, (Icon) i, iconIn((Icon) i, { x, 32.0f, 20.0f, 20.0f }), col(Role::ink)); x += 24.0f; }
        x = 0.0f;
        for (int i = 0; i < (int) Role::N; ++i) { g.setColour(col((Role) i)); g.fillRect(x, 58.0f, 17.0f, 14.0f); x += 17.6f; }
        for (int i = 0; i < 3; ++i) card(g, { 650.0f + 84.0f * (float) i, 0.0f, 80.0f, 34.0f }, i == 0, i == 1, i == 2);
        diff(g, { 672.0f, 17.0f }); diff(g, { 756.0f, 17.0f }, true);
    }
};
struct Curve : juce::Component           // a picture with its handles
{
    Curve() { setName("picture"); setOpaque(true); }
    std::function<float()> end;
    Still still;
    void paint(juce::Graphics& g) override
    {
        painted(*this);
        still.draw(g, getLocalBounds(), 1, [this](juce::Graphics& q) {
            q.fillAll(col(Role::well));
            juce::Path p;
            for (int x = 0; x < getWidth(); x += 2) { const float a = std::exp(-(float) x / (float) getWidth() * 2.4f) * (float) getHeight() * 0.42f; q.setColour(wash(Role::tail, 0.4f + 0.6f * a / (float) getHeight())); q.fillRect((float) x, (float) getHeight() * 0.5f - a, 1.0f, 2.0f * a); }
        }, true);
    }
};
#define LBW(...) msg([&] { __VA_ARGS__; })
struct Page : juce::Component
{
    Ctx& c;
    Board b;
    std::vector<Dial*> dials;
    std::vector<Line*> lines;
    Choice *base, *dirt;
    Pick *kind, *boxed;
    Switch *sw, *sw2;
    Level *lv, *lane, *fader;
    Handle *hTail, *hEnd;
    Button *play, *none, *send;
    Tabs* tabs;
    Stepper *hits, *rot;
    Name* title;
    Search* find;
    Curve pic;
    Faces faces;
    Target1 tile;
    int played = 0, stepped = 0, tabbed = 0, eq = 7;
    juce::String found;
    static constexpr int GX = 102;
    explicit Page(Ctx& q) : c(q), b(q, *this), tile(q, "KICK 7 TERROR")
    {
        setName("page");
        setOpaque(true);
        struct G { const char* t; XModel::Ad a; int k; Role r; std::vector<std::tuple<XModel::Ad, int, int>> l; };   // (1: a pick)
        const G gs[] = {
            { "HIT", ad(1, 68), 0, Role::hit, { { ad(1, 64), 0, 1 }, { ad(1, 68), 1, 0 }, { ad(1, 68), 2, 0 }, { ad(1, 70), 3, 0 } } },
            { "PUNCH", ad(1, 69), 0, Role::punch, { { ad(1, 64), 1, 1 }, { ad(1, 69), 1, 0 }, { ad(1, 69), 2, 0 }, { ad(1, 69), 3, 0 } } },
            { "PITCH", ad(1, 72), 0, Role::ink, { { ad(1, 72), 1, 0 }, { ad(1, 72), 3, 0 }, { ad(1, 72), 2, 1 }, { ad(1, 66), 0, 0 } } },
            { "SUB", ad(1, 71), 0, Role::sub, { { ad(1, 64), 2, 1 }, { ad(1, 71), 1, 0 }, { ad(1, 71), 2, 0 }, { ad(1, 71), 3, 0 } } },
            { "TAIL", ad(1, 76), 3, Role::sub, { { ad(1, 77), 0, 0 }, { ad(1, 76), 0, 1 }, { ad(1, 76), 2, 0 }, { ad(1, 77), 1, 0 } } },
            { "DRIVE", ad(1, 80), 0, Role::ink, { { ad(1, 80), 1, 1 }, { ad(1, 80), 2, 0 }, { ad(1, 81), 0, 0 }, { ad(1, 82), 0, 0 } } },
        };
        for (auto& g : gs) {
            auto& t = b.add<Name>(14.0f, Bold, g.r);
            t.set(g.t);
            auto& d = b.add<Dial>(knob(c, g.a, g.k), g.r);
            d.part = g.t;
            dials.push_back(&d);
            for (auto& [a, k, how] : g.l) {
                if (how == 1) { auto& p = b.add<Pick>(knob(c, a, k), Pick::Plain, g.r); p.part = g.t; if (kinds.empty()) kind = &p; kinds.push_back(&p); rows.push_back(&p); }
                else { auto& l = b.add<Line>(knob(c, a, k), g.r); l.part = g.t; lines.push_back(&l); rows.push_back(&l); }
            }
        }
        lines[8]->lit = true;
        base = &b.add<Choice>(knob(c, ad(1, 65), 0), "BASE");
        dirt = &b.add<Choice>(knob(c, ad(1, 65), 1), "DIRT");
        auto pct = numbers(0, 100, 1, "%");
        big[0] = &b.add<Dial>(knob(c, ad(1, 68), 0), Role::hit, Dial::Under, true);
        big[1] = &b.add<Dial>(knob(c, ad(1, 80), 0), Role::punch, Dial::Inside, true);
        auto db = own("PRE EQ", numbers(-12, 12, 1, "DB", true), [this] { return eq + 12; }, [this](int i) { eq = i - 12; }, 12);
        db->says = "Before the dirt: what goes in it.";
        big[2] = &b.add<Dial>(db, Role::ink, Dial::Beside, true);
        big[2]->side = Control::Two;
        big[3] = &b.add<Dial>(own("GONE", { "OFF", "1", "2" }, [] { return 0; }, [](int) {}), Role::sub, Dial::Under, true);
        play = &b.add<Button>(Icon::play, "PLAY IT", [this] { ++played; });
        play->help = { "PLAY IT", "The kick once, as it is.", {}, { "SPACE", "THE LOOP" }, {} };
        none = &b.add<Button>("PASTE", [this] { ++played; });
        none->nothing("NO KICK IS COPIED");
        send = &b.add<Button>("SEND KICK 5", [this] { ++played; });
        send->face.main = true;
        send->help.sentence = "This kick into the FM-1's KICK 5.";
        tabs = &b.add<Tabs>(juce::StringArray { "KICKS", "LIBRARY" }, [this](int) { ++tabbed; });
        hits = &b.add<Stepper>("HITS", [this](int n) { stepped += n; });
        rot = &b.add<Stepper>("ROTATE", [this](int n) { stepped += 100 * n; }, Stepper::Arrows);
        title = &b.add<Name>(20.0f);
        title->set("TERROR + HEAVY");
        title->onRename = [](juce::String) {};
        find = &b.add<Search>("A KICK, A PATTERN, A SETTING", [this](juce::String s) { found = s; });
        boxed = &b.add<Pick>(knob(c, ad(1, 76), 0), Pick::Boxed);
        boxed->names = { "ATTACK FROM", "FROM" };
        sw = &b.add<Switch>(own("AUTO GAIN", { "OFF", "ON" }, [this] { return on; }, [this](int i) { on = i; }));
        sw2 = &b.add<Switch>(own("KEEP SUB", { "OFF", "ON" }, [this] { return 1 - on; }, [this](int i) { on = 1 - i; }));
        lv = &b.add<Level>(own("DRUMS", pct, [this] { return drums; }, [this](int i) { drums = i; }, 80), Role::brk);
        lane = &b.add<Level>(own("KICK 5", pct, [this] { return drums; }, [this](int i) { drums = i; }, 80), Role::kick);
                lane->onFill = Role::kick;
        fader = &b.add<Level>(own("SNARE", pct, [this] { return drums; }, [this](int i) { drums = i; }, 80), Role::snare, true);
        addAndMakeVisible(pic);
        hTail = &b.add<Handle>(nullptr, knob(c, ad(1, 76), 3), Role::sub, Handle::Diamond);
        hTail->part = "TAIL";
        hEnd = &b.add<Handle>(own("END", numbers(0, 100, 1, "MS"), [this] { return endAt; }, [this](int i) { endAt = i; }, 100), nullptr, Role::ink, Handle::Bar);
        hEnd->part = "TAIL";
        hEnd->toX = [this](Pt p) { return (p.x - (float) pic.getX() - 20.0f) / ((float) pic.getWidth() - 40.0f); };
        hEnd->where = [this] { return Pt((float) pic.getX() + 20.0f + ((float) pic.getWidth() - 40.0f) * (float) endAt / 100.0f, (float) pic.getBounds().getCentreY()); };
        hTail->where = [this] { return Pt((float) pic.getX() + (float) pic.getWidth() * 0.35f, (float) pic.getBottom() - 12.0f - ((float) pic.getHeight() - 24.0f) * juce::jmax(0.0f, hTail->v->at())); };
        addAndMakeVisible(faces);
        addAndMakeVisible(tile);
        play->cargo = [this] { Cargo k; k.kind = Cargo::Kick; k.index = 4; k.name = "KICK 5"; k.role = Role::kick; k.files = [] { return juce::StringArray { "/nowhere/KICK 5.wav" }; }; return k; };
    }
    Dial* big[4];
    std::vector<Pick*> kinds;
    std::vector<Control*> rows;
    int on = 1, drums = 80, endAt = 60;
    void resized() override
    {
        const int W = getWidth(), gw = (W - 16) / 6;
        int x = 8, n = 0;
        size_t r = 0, d = 0;
        for (auto& p : b.parts()) if (auto* t = dynamic_cast<Name*>(p.get()); t != nullptr && t != title) { t->setBounds(x + n * gw + 6, 74, 60, 18); ++n; }
        for (n = 0; n < 6; ++n) {
            dials[d++]->setBounds(x + n * gw + 6, 92, gw - 12, 40);
            for (int i = 0; i < 4; ++i) rows[r++]->setBounds(x + n * gw + 2, 136 + i * 20, gw - 4, 20);
        }
        base->setBounds(8, 8, W - 16, 22);
        const int h = dirt->wantedHeight(W - 16);
        dirt->setBounds(8, 34, W - 16, h);
        int y = 226;
        big[0]->size = 56; big[0]->setBounds(8, y, 84, 92);
        big[1]->size = 72; big[1]->setBounds(100, y, 84, 92);
        big[2]->setBounds(192, y + 20, 110, 40);
        big[3]->size = 40; big[3]->setBounds(306, y, 60, 78);
        lv->setBounds(376, y, 120, 20);
        lane->setBounds(376, y + 24, 120, 26);
        sw->setBounds(376, y + 54, 90, 22);
        sw2->setBounds(376, y + 76, 90, 22);
        fader->setBounds(506, y, 30, 98);
        hits->setBounds(546, y, hits->wantedWidth(), 22);
        rot->setBounds(546, y + 26, rot->wantedWidth(), 22);
        tabs->setBounds(546, y + 54, 170, 26);
        play->setBounds(730, y, play->wantedWidth() + 4, 24);
        none->setBounds(730, y + 28, 60, 24);
        send->setBounds(730, y + 56, 104, 26);
        title->setBounds(8, y + 104, 190, 26);
        find->setBounds(206, y + 104, 240, 24);
        boxed->setBounds(454, y + 104, 160, 24);
        tile.setBounds(730, y + 104, 140, 30);
        pic.setBounds(8, y + 140, W - 16, 78);
        hTail->stem = -1;
        hEnd->stem = pic.getY(); hEnd->foot = pic.getBottom();
        hTail->place(); hEnd->place();
        faces.setBounds(8, y + 226, W - 16, 76);
    }
    void paint(juce::Graphics& g) override
    {
        painted(*this);
        g.fillAll(col(Role::bg));
        panel(g, getLocalBounds().toFloat());
        box(g, lane->getBounds().toFloat().expanded(4.0f, 2.0f), Role::kick);
        const int gw = (getWidth() - 16) / 6;
        for (int n = 1; n < 6; ++n) rule(g, (float) (8 + n * gw), 74.0f, 1.0f, 140.0f);
    }
};

// ---- the gestures ----
Pt mid(juce::Component& k) { return k.getLocalBounds().toFloat().getCentre(); }
struct Told { juce::String t; int i = -1, n = 0; };
Told told(Rig& r, Control& k)           // after the core said it (a hand's own value lasts until then)
{
    r.run(220.0);
    r.until(3000.0, [&] { return k.v->list() != nullptr && k.v->index() >= 0; });
    Told t;
    msg([&] { t.t = k.v->text(); t.i = k.v->index(); if (const auto* l = k.v->list()) t.n = l->size(); });
    return t;
}
void turned(Rig& r, Page& p)
{
    auto& d = *p.dials[4];               // TAIL's length
    const auto was = told(r, d);
    check(was.n > 20 && was.i >= 0, "the TAIL's dial has its list (" + juce::String(was.n) + ")");
    auto per = [&](int n) { return juce::jmin(18.0f * (float) (n - 1), 200.0f) / (float) (n - 1); };
    // up is more, sideways too, as many pixels as said
    const int by = was.i > was.n / 2 ? -1 : 1;
    const float px = std::round(40.0f / per(was.n)) * per(was.n);
    r.pull(d, { 20.0f, 20.0f }, { 0.0f, (float) -by * px });
    const auto a = told(r, d);
    check(std::abs(a.i - (was.i + by * juce::roundToInt(px / per(was.n)))) <= 1, "pulled " + juce::String(px) + " px: " + was.t + " to " + a.t + " (" + juce::String(was.i) + " to " + juce::String(a.i) + ")");
    r.undo();
    same(told(r, d).t, was.t, "one UNDO puts the whole pull back");
    // a rest of a second in the middle of it: still one step
    r.down(d, { 20.0f, 20.0f });
    r.drag(d, { 20.0f + (float) by * 20.0f, 20.0f });
    r.run(900.0);
    r.drag(d, { 20.0f + (float) by * 40.0f, 20.0f });
    r.up();
    check(told(r, d).t != was.t, "pulled sideways, it turns");
    r.undo();
    same(told(r, d).t, was.t, "a pull with a rest in it is one step of UNDO");
    // SHIFT in the middle: no jump, then ten times finer
    r.down(d, { 20.0f, 20.0f });
    r.drag(d, { 20.0f + (float) by * 30.0f, 20.0f });
    int i0 = 0, i1 = 0;
    LBW(i0 = d.v->index());
    r.drag(d, { 20.0f + (float) by * 31.0f, 20.0f }, 1, juce::ModifierKeys::shiftModifier);
    LBW(i1 = d.v->index());
    check(std::abs(i1 - i0) <= 1, "SHIFT taken in the middle doesn't jump (" + juce::String(i1 - i0) + ")");
    r.drag(d, { 20.0f + (float) by * 61.0f, 20.0f }, 6, juce::ModifierKeys::shiftModifier);
    LBW(i0 = d.v->index());
    check(std::abs(i0 - i1) <= juce::roundToInt(30.0f / per(was.n) / 10.0f) + 1, "with SHIFT, ten times finer (30 px: " + juce::String(i0 - i1) + " values)");
    r.up();
    // double click: as it came
    r.twice(d, { 20.0f, 20.0f });
    juce::String st;
    LBW(st = d.v->start());
    same(told(r, d).t, st, "a double click: as it came");
    // the wheel never
    r.wheel(d, { 20.0f, 20.0f }, 1.0f);
    r.wheel(*p.lines[4], mid(*p.lines[4]), -1.0f);
    same(told(r, d).t, st, "the wheel changes nothing");
    // a line, the same
    auto& l = *p.lines[2];
    const auto lw = told(r, l);
    r.pull(l, { 12.0f, 8.0f }, { lw.i > lw.n / 2 ? -50.0f : 50.0f, 0.0f });
    check(told(r, l).t != lw.t, "a line turns (" + lw.t + ")");
    r.twice(l, { 12.0f, 8.0f });
    LBW(st = l.v->start());
    same(told(r, l).t, st, "a line's double click: as it came");
}
void written(Rig& r, Page& p)
{
    auto& d = *p.dials[4];
    const Pt num((float) d.getWidth() - 10.0f, (float) d.getHeight() * 0.5f);
    auto put = [&](const juce::String& s, const juce::KeyPress& k) { r.click(d, num); r.run(30.0); r.type(s); r.key(k); };
    const juce::KeyPress enter(juce::KeyPress::returnKey), esc(juce::KeyPress::escapeKey), tab(juce::KeyPress::tabKey, 0, 0);
    auto want = [&](const juce::String& s) { juce::String w; LBW(const int i = d.v->nearest(s); if (const auto* l = d.v->list(); l != nullptr && i >= 0) w = (*l)[i]); return w; };
    r.click(d, num);
    bool ty = false;
    LBW(ty = d.isTyping());
    check(ty, "a click on the number: it is written");
    r.png("typing", 2.0f);
    r.key(esc);
    LBW(ty = d.isTyping());
    check(! ty, "ESC leaves it");
    for (auto s : { "300 ms", "1.2 s", "250", "99999", "-5" }) {
        const auto w = want(s);
        put(s, enter);
        same(told(r, d).t, w, juce::String("typed ") + s);
        check(w.isNotEmpty(), juce::String(s) + " is understood");
        r.run(300.0);                    // (a hand that comes back within half a second goes on with its step of UNDO)
    }
    r.undo();
    same(told(r, d).t, want("99999"), "a number typed is one step of UNDO");
    const auto was = told(r, d).t;
    r.go.said.clear();
    put("hello", enter);
    bool in = false;
    juce::String why;
    LBW(in = d.isTyping(); why = r.go.said.joinIntoString("|"));
    check(in && why.contains("HELLO"), "a word that is no value isn't taken, and it says why: " + why);
    r.png("typing_bad", 2.0f);
    r.key(esc);
    same(told(r, d).t, was, ".. and nothing changed");
    put("400", tab);
    int n = 0;
    LBW(for (auto* k : p.rows) n += k->isTyping() ? 1 : 0; for (auto* k : p.dials) n += k->isTyping() ? 1 : 0; ty = d.isTyping());
    check(n == 1 && ! ty, "TAB does it and goes to the next number (" + juce::String(n) + ")");
    same(told(r, d).t, want("400"), "TAB did it");
    // a click elsewhere keeps what was written
    r.key(esc);
    r.click(d, num);
    r.type("500");
    r.click(*p.play);
    same(told(r, d).t, want("500"), "a click elsewhere keeps what was written");
    // the double click on the number itself
    r.twice(d, num);
    juce::String st;
    LBW(st = d.v->start(); ty = d.isTyping());
    check(! ty, "a double click on the number leaves no field open");
    same(told(r, d).t, st, "a double click on the number: as it came");
}
struct MenuSeen { bool on = false; int n = 0, lit = 0; juce::Rectangle<int> box; };
MenuSeen menu(Rig& r, bool want = true)   // (its values may still be on their way)
{
    r.run(40.0);
    if (want) r.until(2000.0, [] { return Menu::now() != nullptr; });
    MenuSeen m; msg([&] { if (auto* q = Menu::now()) { m.on = true; m.n = q->size(); m.lit = q->lit(); } });
    return m;
}
void lineClick(Rig& r, int i)            // that line of the open list, with the mouse
{
    juce::Rectangle<int> z;
    juce::Component* root = nullptr;
    if (! menu(r).on) { check(false, "a list to click in"); return; }
    msg([&] { z = Menu::now()->line(i); root = r.root.get(); });
    r.move(*root, z.toFloat().getCentre());
    r.click(*root, z.toFloat().getCentre());
}
void lists(Rig& r, Page& p)
{
    const juce::KeyPress enter(juce::KeyPress::returnKey), esc(juce::KeyPress::escapeKey), dn(juce::KeyPress::downKey);
    auto& k = *p.kinds[2];               // SUB's kind
    const auto was = told(r, k);
    r.click(k);
    auto m = menu(r);
    check(m.on && m.n == was.n && m.lit == was.i, "a click on a pick opens its list, the present one lit (" + juce::String(m.n) + " of " + juce::String(was.n) + ", " + juce::String(m.lit) + ")");
    r.png("menu_pick", 1.0f);
    const int to = was.i == 1 ? 2 : 1;
    if (m.on) lineClick(r, to);
    check(told(r, k).i == to, "a line clicked is taken");
    r.undo();
    same(told(r, k).t, was.t, "one UNDO puts it back");
    r.click(k); menu(r); r.key(dn); r.key(enter);
    check(told(r, k).i == (was.i + 1) % was.n, "the down arrow and ENTER");
    r.click(k); menu(r);
    juce::String first;
    LBW(first = (*k.v->list())[was.n - 1]);
    r.type(first.toLowerCase());
    r.key(enter);
    same(told(r, k).t, first, "letters go to the value");
    r.click(k); menu(r); r.key(esc);
    check(! menu(r, false).on && told(r, k).t == first, "ESC shuts it, nothing taken");
    r.click(k); menu(r); r.click(p, { 4.0f, 4.0f });
    check(! menu(r, false).on, "a click elsewhere shuts it");
    // the right click: every value, COPY, PASTE, AS IT CAME
    auto& d = *p.dials[4];
    const auto dw = told(r, d);
    r.right(d, { 20.0f, 20.0f });
    m = menu(r);
    check(m.on && m.n == dw.n && m.lit == dw.i, "the right click on a dial: all its values (" + juce::String(m.n) + ")");
    r.png("menu_values", 1.0f);
    if (m.on) lineClick(r, 3);
    check(told(r, d).i == 3, "one of them taken");
    r.right(d, { 20.0f, 20.0f }); menu(r); lineClick(r, -1);
    r.pull(d, { 20.0f, 20.0f }, { 60.0f, 0.0f });
    check(told(r, d).i != 3, "(moved again)");
    r.right(d, { 20.0f, 20.0f }); menu(r); lineClick(r, -2);
    check(told(r, d).i == 3, "COPY, then PASTE");
    r.right(d, { 20.0f, 20.0f }); menu(r); lineClick(r, -3);
    juce::String st;
    LBW(st = d.v->start());
    same(told(r, d).t, st, "AS IT CAME");
    // near the edge of the window: whole in it
    r.right(*p.rows[23], { 60.0f, 10.0f });
    menu(r);
    bool in = false;
    LBW(if (auto* q = Menu::now()) { in = true; for (auto* b : q->getChildren()) in = in && q->getLocalBounds().contains(b->getBounds()); });
    check(in, "a list is whole inside the window");
    r.png("menu_edge", 1.0f);
    r.key(esc);
    // a tree: a branch opens beside its line, its line does its act
    int did = 0;
    LBW(MenuAsk a;
        a.title = "KICK 5";
        a.items.push_back({ .text = "COPY", .right = "CTRL C" });
        a.items.push_back({ .text = "MAKE IT", .rule = true, .later = [&did] { return std::vector<Item> { { .text = "DARKER", .act = [&did] { did = 1; } }, { .text = "RAWER", .act = [&did] { did = 2; } } }; } });
        a.items.push_back({ .text = "SEND IT", .dim = true, .why = "THE FM-1 ISN'T THERE" });
        Menu::open(*p.title, std::move(a), &r.help));
    menu(r);
    r.key(dn); r.key(dn); r.key(juce::KeyPress(juce::KeyPress::rightKey)); r.key(dn);
    r.png("menu_tree", 1.0f);
    r.key(enter);
    check(did == 2 && ! menu(r, false).on, "a branch opened and picked with the keyboard (" + juce::String(did) + ")");
}
void acts(Rig& r, Page& p)
{
    // all the answers in sight
    auto& ch = *p.base;
    const auto was = told(r, ch);
    const int to = was.i == 4 ? 5 : 4;
    juce::Rectangle<int> z;
    LBW(z = ch.cell(to));
    check(! z.isEmpty(), "BASE has all its answers in sight");
    r.click(ch, z.toFloat().getCentre());
    check(told(r, ch).i == to, "a click on an answer is that answer (" + told(r, ch).t + ")");
    r.undo();
    same(told(r, ch).t, was.t, "one UNDO puts it back");
    // on and off
    const int on = p.on;
    r.click(*p.sw);
    check(p.on == 1 - on, "a switch: one click");
    // a button, one that has nothing to do
    p.played = 0;
    r.click(*p.play);
    check(p.played == 1, "a button acts once");
    r.go.said.clear();
    r.click(*p.none);
    check(p.played == 1 && r.go.said.contains("NO KICK IS COPIED"), "one with nothing to do says why");
    LBW(p.play->cargo = {});
    r.pull(*p.play, { 10.0f, 10.0f }, { 0.0f, 50.0f });
    check(p.played == 1, "let go beside it: nothing");
    // steppers, held
    p.stepped = 0;
    juce::Rectangle<int> plus;
    LBW(plus = p.hits->side(true));
    r.click(*p.hits, plus.toFloat().getCentre());
    check(p.stepped == 1, "a step a click");
    r.down(*p.hits, plus.toFloat().getCentre()); r.run(900.0); r.up();
    check(p.stepped > 4, "more while it is held (" + juce::String(p.stepped) + ")");
    r.click(*p.tabs, { 130.0f, 10.0f });
    check(p.tabbed == 1 && p.tabs->at == 1, "a tab");
    r.click(*p.tabs, { 40.0f, 10.0f });
    // its own names
    juce::String got;
    LBW(p.title->onRename = [&got](juce::String s) { got = s; });
    r.twice(*p.title, { 30.0f, 12.0f });
    r.run(40.0);
    r.type("WAREHOUSE");
    r.key(juce::KeyPress(juce::KeyPress::returnKey));
    r.run(40.0);
    same(got, "WAREHOUSE", "a double click on a name, written, ENTER");
    LBW(p.title->onRename = [](juce::String) {}; p.title->set("TERROR + HEAVY"));
    r.click(*p.find, { 80.0f, 10.0f });
    r.type("sub");
    r.run(30.0);
    same(p.found.toUpperCase(), "SUB", "the search is told at each letter");
    r.key(juce::KeyPress(juce::KeyPress::escapeKey));
    r.run(30.0);
    same(p.found, "", "ESC empties it");
    r.key(juce::KeyPress(juce::KeyPress::escapeKey));
    // a level: its edge goes with the hand
    const int d0 = p.drums;
    float w = 1.0f;
    LBW(w = (float) p.lv->getWidth() - 41.0f);
    r.pull(*p.lv, { 40.0f, 10.0f }, { -w * 0.3f, 0.0f });
    check(std::abs(p.drums - (d0 - 30)) <= 2, "a level goes with the hand (" + juce::String(d0) + " to " + juce::String(p.drums) + ")");
    r.twice(*p.lv, { 40.0f, 10.0f });
    check(p.drums == 80, "its double click");
    const int f0 = p.drums;
    r.pull(*p.fader, { 15.0f, 40.0f }, { 0.0f, 16.0f });
    check(std::abs(p.drums - (f0 - 20)) <= 2, "a fader too (" + juce::String(p.drums) + ")");
    r.twice(*p.fader, { 15.0f, 40.0f });
}
void pulled(Rig& r, Page& p)
{
    auto& h = *p.hEnd;
    const int was = p.endAt;
    const float px = 0.2f * (float) (p.pic.getWidth() - 40);
    r.down(h, mid(h));
    r.drag(h, mid(h) + Pt(px, 0.0f));
    r.png("handle", 1.0f);
    check(std::abs(p.endAt - (was + 20)) <= 1, "a handle goes where the hand goes (" + juce::String(was) + " to " + juce::String(p.endAt) + ")");
    juce::String v;
    LBW(v = r.help.now().value);
    check(v == juce::String(p.endAt) + " MS", "its value at the foot while it is pulled (" + v + ")");
    r.up();
    r.pull(h, mid(h), { 0.1f * (float) (p.pic.getWidth() - 40), 0.0f }, juce::ModifierKeys::shiftModifier);
    check(std::abs(p.endAt - (was + 21)) <= 1, "SHIFT: a tenth (" + juce::String(p.endAt) + ")");
    r.twice(h, mid(h));
    check(p.endAt == 100, "its double click: as it came");
    LBW(p.endAt = was; h.refresh());
    auto& t = *p.hTail;
    const auto tw = told(r, t);
    r.pull(t, mid(t), { 0.0f, tw.i > tw.n / 2 ? 14.0f : -14.0f });
    const auto t1 = told(r, t), d1 = told(r, *p.dials[4]);
    check(t1.t != tw.t && t1.t == d1.t, "the picture's handle and the dial are one setting (" + tw.t + ", " + t1.t + ", " + d1.t + ")");
    r.undo();
    same(told(r, *p.dials[4]).t, tw.t, "one UNDO for both");
}
void carried(Rig& r, Page& p)
{
    LBW(p.play->cargo = [] { Cargo k; k.kind = Cargo::Kick; k.index = 4; k.name = "KICK 5"; k.role = Role::kick; k.files = [] { return juce::StringArray { "KICK 5.wav" }; }; return k; });
    p.played = 0;
    r.pull(*p.play, { 10.0f, 10.0f }, { 3.0f, 0.0f });
    check(p.played == 1 && Carry::now() == nullptr, "three pixels are a click, not a carry");
    Pt to;
    LBW(to = p.play->getLocalPoint(&p.tile, mid(p.tile)));
    r.down(*p.play, { 10.0f, 10.0f });
    r.drag(*p.play, to);
    bool aim = false;
    juce::String say;
    LBW(aim = p.tile.aim; say = r.help.now().sentence);
    check(aim && say.contains("KICK 5"), "the place that takes it is lit and says so (" + say + ")");
    r.png("carry", 1.0f);
    r.up();
    check(p.tile.got == 1 && ! p.tile.aim && p.played == 1, "let go there: given once, and it isn't a click");
    r.down(*p.play, { 10.0f, 10.0f }); r.drag(*p.play, to); r.key(juce::KeyPress(juce::KeyPress::escapeKey)); r.run(30.0);
    bool none = false;
    LBW(none = Carry::now() == nullptr && ! p.tile.aim);
    r.drag(*p.play, to + Pt(4.0f, 0.0f), 2);
    r.up();
    check(none && p.tile.got == 1 && p.played == 1, "ESC lets it go, for good");
    juce::StringArray out;
    const auto keep = Carry::out;
    LBW(Carry::out = [&out](const juce::StringArray& f, juce::Component&) { out = f; return true; });
    r.down(*p.play, { 10.0f, 10.0f }); r.drag(*p.play, { 10.0f, -900.0f }); r.run(40.0); r.up();
    LBW(Carry::out = keep);
    same(out.joinIntoString(","), "KICK 5.wav", "out of the window: its file, once");
    // a question
    int said = -2;
    auto ask = [&] { msg([&] { r.go.ask(*p.play, "REPLACE KICK 7?", "TERROR goes where TECHNO is. UNDO brings it back.", { "REPLACE", "LEAVE IT" }, [&said](int i) { said = i; }); }); r.run(30.0); };
    ask();
    r.png("ask", 1.0f);
    juce::Rectangle<int> z;
    LBW(if (auto* a = Ask::now()) z = a->answer(0));
    r.click(*r.root, z.toFloat().getCentre());
    check(said == 0, "a question's answer clicked");
    ask();
    r.key(juce::KeyPress(juce::KeyPress::escapeKey));
    check(said == 1, "ESC is the harmless one");
    ask();
    r.key(juce::KeyPress(juce::KeyPress::returnKey));
    check(said == 1, "ENTER too, until TAB went to the other");
}
void keyboard(Rig& r, Page& p)
{
    auto& d = *p.dials[1];
    const auto was = told(r, d);
    juce::Component* f = nullptr;
    r.click(p, { 3.0f, 3.0f });
    for (int i = 0; i < 80 && f != &d; ++i) { r.key(juce::KeyPress(juce::KeyPress::tabKey)); LBW(f = juce::Component::getCurrentlyFocusedComponent()); }
    check(f == &d, "TAB comes to every control");
    juce::String n;
    LBW(n = r.help.now().name);
    check(n.contains("PUNCH"), "the foot says the one that has the keyboard (" + n + ")");
    r.png("ring", 1.0f);
    r.key(juce::KeyPress(was.i > 0 ? juce::KeyPress::downKey : juce::KeyPress::upKey));
    check(told(r, d).i == was.i + (was.i > 0 ? -1 : 1), "an arrow is one value");
    r.key(juce::KeyPress(was.i > 0 ? juce::KeyPress::upKey : juce::KeyPress::downKey));
    // what a reader of the screen is told
    LBW(
        for (auto* k : std::initializer_list<juce::Component*> { &d, p.lines[0], p.base, p.kind, p.sw, p.play, p.lv, p.hEnd, p.tabs }) {
            auto* h = k->getAccessibilityHandler();
            check(h != nullptr && h->getTitle().isNotEmpty(), "a reader is told the name of: " + k->getName());
            if (h != nullptr && dynamic_cast<Control*>(k) != nullptr) check(h->getValueInterface() != nullptr && h->getValueInterface()->getCurrentValueAsString().isNotEmpty(), ".. and its value: " + k->getName());
        });
    juce::String v0; juce::String v1;
    LBW(auto* q = d.getAccessibilityHandler()->getValueInterface(); v0 = q->getCurrentValueAsString(); q->setValue(q->getCurrentValue() > 1.0 ? 1.0 : 2.0));
    v1 = told(r, d).t;
    check(v0 != v1, "a reader can change it");
    r.undo();
    r.click(p, { 3.0f, 3.0f });
}
void little(Rig& r, Page& p)
{
    // the foot switched off: what happened, still
    const bool was = HelpLine::isOn();
    LBW(r.help.on(false));
    r.move(*p.dials[0], { 20.0f, 20.0f });
    r.run(1100.0);
    LBW(r.help.say("UNDO: END"));
    r.png("foot_off", 1.0f);
    juce::String m;
    LBW(m = r.help.message(); r.help.hush(); r.help.on(was));
    same(m, "UNDO: END", "the help switched off, a message is still said");
   #if JUCE_LINUX
    // the arrow that went away comes back where it left
    Pt a; Pt b;
    LBW(Control::hidesMouse = true; a = p.dials[0]->localPointToGlobal(Pt(20.0f, 20.0f)));
    r.pull(*p.dials[0], { 20.0f, 20.0f }, { 0.0f, 60.0f });
    r.run(60.0);
    LBW(Control::hidesMouse = false; b = juce::Desktop::getInstance().getMainMouseSource().getScreenPosition());
    check(a.getDistanceFrom(b) < 3.0f, "the arrow comes back where it left (" + a.toString() + " / " + b.toString() + ")");
    r.twice(*p.dials[0], { 20.0f, 20.0f });
   #endif
}
// ---- what it costs ----
void cost(Rig& r, Page& p)
{
    r.move(p, { 2.0f, 2.0f });
    r.run(500.0);
    r.count();
    r.run(1200.0);
    check(r.paints() == 0, "at rest nothing is painted (" + r.painted() + ")");
    auto& d = *p.dials[2];
    r.move(d, { 20.0f, 20.0f });
    r.down(d, { 20.0f, 20.0f });
    r.drag(d, { 24.0f, 20.0f }, 2);
    r.run(100.0);
    r.count();
    r.drag(d, { 80.0f, 20.0f }, 16);
    check(r.paints("dial") > 0 && r.paints() == r.paints("dial") + r.paints("help") + r.paints("page") && r.paints("page") <= r.paints("dial"), "a dial pulled paints itself, the piece of ground under it and the foot (" + r.painted() + ")");
    r.up();
    r.twice(d, { 20.0f, 20.0f });
    // the level heard
    r.move(p, { 2.0f, 2.0f });
    r.run(200.0);
    LBW(p.lv->heard(0.2f));
    r.run(60.0);
    r.count();
    for (int i = 0; i < 20; ++i) { LBW(p.lv->heard(0.3f + 0.02f * (float) (i % 7))); r.run(12.0); }
    check(r.paints("level heard") > 0 && r.paints("level") == 0 && r.paints("page") == 0, "a level heard paints its thin line alone (" + r.painted() + ")");
    LBW(p.lv->heard(0.0f));
}
struct Many : juce::Component
{
    Board b;
    std::vector<Control*> all;
    explicit Many(Ctx& c) : b(c, *this)
    {
        setName("page");
        setOpaque(true);
        for (int i = 0; i < 300; ++i) {
            const auto a = ad(1, 64 + i / 4 % 30);
            auto v = knob(c, a, i % 4);
            all.push_back(i % 3 == 0 ? (Control*) &b.add<Dial>(v, Role::hit) : i % 3 == 1 ? (Control*) &b.add<Line>(v, Role::sub) : (Control*) &b.add<Pick>(v));
        }
    }
    void resized() override { for (int i = 0; i < 300; ++i) all[(size_t) i]->setBounds(4 + i % 15 * 92, 4 + i / 15 * 38, 90, i % 3 ? 20 : 36); }
    void paint(juce::Graphics& g) override { painted(*this); g.fillAll(col(Role::panel)); }
};
void many(Rig& r)
{
    wins::Kept<Many> m;
    LBW(m = std::make_unique<Many>(r.c));
    r.show(*m, 1390, 770);
    r.run(1500.0);
    r.png("many", 1.0f);
    r.count();
    const double c0 = r.cpu(), t0 = wins::nowMs();
    r.run(2500.0);
    const double cpu = (r.cpu() - c0) / (wins::nowMs() - t0) * 100.0;
    check(r.paints() == 0, "300 controls at rest: nothing painted (" + r.painted() + ")");
    if (c0 >= 0.0) { std::printf("300 controls at rest: %.2f %% of a core on the message thread\n", cpu); check(cpu < 1.5, "300 controls at rest cost under 1.5 % (" + juce::String(cpu, 2) + ")"); }   // (30 Dec 2026: the same code measures 0.80 to 1.09 here from one run to the next; it said 1)
    auto& d = *m->all[45];
    r.down(d, { 18.0f, 18.0f });
    r.drag(d, { 22.0f, 18.0f }, 1);
    r.run(200.0);
    r.count();
    r.drag(d, { 60.0f, 18.0f }, 10);
    check(r.paints("dial") > 0 && r.paints("dial") <= 20 && r.paints("line") == 0 && r.paints("pick") == 0 && r.paints("page") <= r.paints("dial"), "a pull among 300 paints one (" + r.painted() + ")");
    r.up();
    r.twice(d, { 18.0f, 18.0f });
    LBW(m.reset());
}

// a setting whose list comes while a hand pulls it, the engine not there yet (GitHub's Macs, 30 Dec 2026): it goes as far as if the list had been there
struct Tardy : Value
{
    juce::StringArray l;
    int in = 40, hand = -1;              // what the engine has; what the hand asked of its list
    float gauge = 0.4f;
    bool there = true;
    Tardy() { for (int i = 0; i <= 100; ++i) l.add(juce::String(i) + "%"); }
    juce::String name() override { return "TARDY"; }
    juce::String text() override { return l[hand >= 0 ? hand : in]; }
    float at() override { return hand >= 0 ? (float) hand * 0.01f : gauge; }
    const juce::StringArray* list() override { return there ? &l : nullptr; }
    int index() override { return ! there ? -1 : hand >= 0 ? hand : in; }
    void set(int i) override { hand = juce::jlimit(0, 100, i); }
    void put(float f) override { gauge = f; }
    void step(int n) override { set(index() + n); }
};
void tardy(Rig& r)
{
    int went[3] {};
    for (int k = 0; k < 3; ++k) {        // its list there; there half way, the engine still behind; .. the engine half way too
        auto v = std::make_shared<Tardy>();
        v->there = k == 0;
        wins::Kept<Dial> d;
        LBW(d = std::make_unique<Dial>(r.c, v, Role::hit, Dial::Under));
        r.show(*d, 72, 100);
        const Pt a { 36.0f, 36.0f };
        r.down(*d, a);
        r.drag(*d, a + Pt(0.0f, -30.0f), 5);
        LBW(v->there = true; if (k == 2) v->in = 48);
        r.drag(*d, a + Pt(0.0f, -48.0f), 3);
        r.up();
        LBW(went[k] = v->hand);
        LBW(d.reset());
    }
    check(went[0] > 55, "a setting pulled up from 40%: " + juce::String(went[0]) + "%");
    for (int k = 1; k < 3; ++k) check(std::abs(went[k] - went[0]) <= 1, "its list came under the hand: " + juce::String(went[k]) + "%, " + juce::String(went[0]) + "% when it was there");
}

int go(const juce::StringArray& args)
{
    const juce::File dir = args.isEmpty() ? juce::File() : juce::File(args[0]);
    const bool hid = std::exchange(Control::hidesMouse, false);
    Rig r(dir);
    LBW(r.go.line = &r.help);
    wins::Kept<Page> pg;
    LBW(pg = std::make_unique<Page>(r.c));
    auto& p = *pg;
    r.show(p, 888, 536);
    check(r.until(6000.0, [&] { return p.dials[0]->v->text().isNotEmpty() && p.base->v->list() != nullptr && p.dirt->v->list() != nullptr; }), "the settings came");
    LBW(p.resized());
    r.run(300.0);
    r.png("look");
    r.png("look_x2", 2.0f);
    turned(r, p);
    written(r, p);
    lists(r, p);
    acts(r, p);
    pulled(r, p);
    carried(r, p);
    keyboard(r, p);
    little(r, p);
    cost(r, p);
    // the sizes, the zooms, the skins
    r.show(p, 700, 536);
    r.png("look_700");
    r.show(p, 888, 536, 1.5f);
    r.png("look_zoom150");
    const auto b0 = told(r, *p.big[0]);
    r.pull(*p.big[0], { 40.0f, 40.0f }, { 0.0f, -30.0f });
    check(std::abs(told(r, *p.big[0]).i - b0.i - juce::roundToInt(30.0f * (float) (b0.n - 1) / 200.0f)) <= 1, "at 150 % a hand turns as far as at 100 %");
    r.show(p, 888, 536);
    r.skin(5);
    r.run(60.0);
    r.png("look_paper");
    r.show(p, 700, 536, 1.5f);
    r.png("look_paper_700_zoom150");
    LBW(for (int i = (int) Role::ink; i < (int) Role::N; ++i) if (i != (int) Role::faint && i != (int) Role::onAccent && i != (int) Role::accent) check(contrast(col((Role) i), col(Role::panel)) >= 4.45f, "on PAPER a colour reads against the panel: " + juce::String(i) + " " + juce::String(contrast(col((Role) i), col(Role::panel)), 2)));
    r.skin(0);
    tardy(r);
    many(r);
    LBW(pg.reset());
    Control::hidesMouse = hid;
    return 0;
}
wins::Test t { "look", go };
}
