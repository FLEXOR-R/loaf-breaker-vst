// Sheets.h says what this is; its tables are in SheetTables.cpp
#include "Sheets.h"

namespace win
{
static XModel::Ad slotKey(XModel::Ad s) { s.kind |= 0x80; s.c = 0; return s; }
static bool same(XModel::Ad a, XModel::Ad b) { return XModel::adKey(a) == XModel::adKey(b); }
static bool isSlot(const Column& q) { return q.slot.kind != 0; }
static bool inSlot(XModel::Ad a) { return (a.kind == 1 && (a.a == 13 || a.a == 14)) || (a.kind == 3 && a.a == 2 && a.b < 4); }   // (a setting of an effect: its page is c)

// ---- what a sheet turns beside the core's knobs ----
namespace
{
struct EffectIn : Value                  // the effect in a slot (SPACE's room the same way)
{
    XModel& x;
    XModel::Ad s, key;
    EffectIn(XModel& m, XModel::Ad a) : x(m), s(a), key(slotKey(a)) { s.c = 0; }
    juce::String name() override { return "EFFECT"; }
    juce::String text() override { return x.val(key, 0); }
    float at() override { return -1.0f; }
    const juce::StringArray* list() override { const auto* l = x.effects(s); return l != nullptr ? &l->v : nullptr; }
    int index() override { return x.effect(s); }
    void whenListed(std::function<void()> f) override { x.whenListed(key, 4, std::move(f)); }
    bool wraps() override { return true; }
    juce::String sentence() override { return x.sentence(s); }
    juce::String start() override { const auto* l = list(); return l != nullptr && ! l->isEmpty() ? (*l)[0] : juce::String(); }
    void begin() override { ++x.proc.handsOn; }
    void end() override { --x.proc.handsOn; }
    void set(int i) override { x.setEffect(s, i); }
    void put(float) override {}
    void step(int n) override { const auto* l = list(); const int i = index(); if (l != nullptr && i >= 0) set(((i + n) % l->size() + l->size()) % l->size()); }
    bool toStart() override { set(0); return true; }
    bool concerns(const XModel::Moved& m) override { return m.knob(key, 0) || m.knob(key, 4); }
    const XModel::Ad* address() const override { return &key; }
};
struct OnIn : Value                      // .. on or off
{
    XModel& x;
    XModel::Ad s, key;
    juce::StringArray l { "OFF", "ON" };
    OnIn(XModel& m, XModel::Ad a) : x(m), s(a), key(slotKey(a)) { s.c = 0; }
    juce::String name() override { return "ON"; }
    juce::String text() override { return x.val(key, 1); }
    float at() override { return -1.0f; }
    const juce::StringArray* list() override { return &l; }
    int index() override { return text() == "ON" ? 1 : 0; }
    int state() override { return text() == "-" || text().isEmpty() ? 2 : 0; }
    juce::String why() override { return state() == 2 ? "NO EFFECT IN IT" : juce::String(); }
    void begin() override { ++x.proc.handsOn; }
    void end() override { --x.proc.handsOn; }
    void set(int i) override { x.proc.editName(x.val(key, 0) + (i > 0 ? " ON" : " OFF")); x.turn(s, 5, i > 0 ? 1 : -1); }
    void put(float f) override { set(f > 0.5f ? 1 : 0); }
    void step(int n) override { set(n > 0 ? 1 : 0); }
    bool concerns(const XModel::Moved& m) override { return m.knob(key, 0) || m.knob(key, 1); }
    const XModel::Ad* address() const override { return &key; }
};
juce::StringArray shorter(const char* n) { return n != nullptr ? juce::StringArray::fromTokens(juce::String(n), "|", "") : juce::StringArray(); }
}
ValueRef effectOf(Ctx& c, XModel::Ad s) { return std::make_shared<EffectIn>(c.x, s); }
ValueRef slotOn(Ctx& c, XModel::Ad s) { return std::make_shared<OnIn>(c.x, s); }
static ValueRef volume(Ctx& c)
{
    auto* p = c.proc.params.getParameter("volume");
    auto v = own("VOLUME", numbers(0, 100, 1, "%"), [p] { return juce::roundToInt(p->getValue() * 100.0f); }, [p](int i) { p->setValueNotifyingHost((float) i * 0.01f); }, juce::roundToInt(p->getDefaultValue() * 100.0f));
    v->says = "The plugin's own, the last of all: the FM-1 has its knob, nothing of this is sent to it.";
    v->hand = [p](bool b) { if (b) p->beginChangeGesture(); else p->endChangeGesture(); };
    return v;
}
ValueRef valueOf(Ctx& c, const Set& s) { return s.k == 7 ? volume(c) : s.k == 4 ? effectOf(c, s.a) : s.k == 5 ? slotOn(c, s.a) : knob(c, s.a, s.k); }

// ---- settings written down, and put back ----
Written write(XModel& x, const std::vector<Set>& v)
{
    Written w;
    for (auto& s : v) {
        const auto a = s.k >= 4 ? slotKey(s.a) : s.a;
        const int k = s.k >= 4 ? s.k - 4 : s.k;
        if (const auto t = x.val(a, k); t.isNotEmpty() && x.state(a, k) < 2) w.all.push_back({ s.a, s.k, t, x.norm(a, k) });
    }
    return w;
}
Written writeSlot(XModel& x, XModel::Ad s)
{
    std::vector<Set> v { { Set::Pick, s, 4, nullptr }, { Set::Pick, s, 5, nullptr } };
    for (int c = 0; c < 4; ++c) for (int k = 0; k < 4; ++k) { s.c = (uint8_t) c; v.push_back({ Set::Line, s, k, nullptr }); }
    return write(x, v);
}
namespace
{
// one after the other, each when its list is there; the effects first, for the settings hang on them. One hand all the while: one step of UNDO
struct Putter : std::enable_shared_from_this<Putter>, juce::ComponentListener
{
    Ctx& c;
    LoafBreakerProcessor& proc;
    std::vector<Written::One> todo;
    std::unique_ptr<XModel::View> view;   // (null: done, or the window gone)
    juce::String step;
    size_t i = 0;
    int waited = 0, settle = 0;
    bool twice = false;
    double from = juce::Time::getMillisecondCounterHiRes();
    Putter(Ctx& cc, Written w, const juce::String& s) : c(cc), proc(cc.proc), view(std::make_unique<XModel::View>(cc.x, nullptr)), step(s)
    {
        for (auto& o : w.all) if (o.k == 4) todo.push_back(o);
        for (auto& o : w.all) if (o.k < 4) todo.push_back(o);
        for (auto& o : w.all) if (o.k == 5) todo.push_back(o);
        std::vector<XModel::Ad> ads;
        for (auto& o : todo) ads.push_back(o.k >= 4 ? slotKey(o.a) : o.a);
        view->show(ads);
        ++proc.handsOn;
        c.help.addComponentListener(this);
    }
    ~Putter() override { done(); }
    void done() { if (view == nullptr) return; view.reset(); --proc.handsOn; c.help.removeComponentListener(this); }
    void componentBeingDeleted(juce::Component&) override { done(); }   // (the help line goes before the model does)
    void go()
    {
        if (view == nullptr) return;
        auto& x = c.x;
        const double t = juce::Time::getMillisecondCounterHiRes();
        for (; i < todo.size(); ++i, waited = 0) {
            const auto& o = todo[i];
            if (o.k >= 4) {
                const auto v = valueOf(c, { Set::Pick, o.a, o.k, nullptr });
                if (v->text() == o.v) {          // (its settings read a moment later: those of the effect before are still there)
                    if (waited > 0 && settle < 6) { ++settle; return again(); }
                    settle = 0;
                    continue;
                }
                if (waited == 0) {
                    const auto* l = v->list();
                    if (l == nullptr || v->index() < 0) { if (t - from < 4000.0) return again(); continue; }
                    if (const int at = l->indexOf(o.v); at >= 0) { proc.editStep(step); v->set(at); } else continue;
                }
                if (++waited < 60) return again();   // (its settings are the effect's: only once it is there)
                continue;
            }
            if (x.val(o.a, o.k) == o.v || x.state(o.a, o.k) >= 2) { if (x.state(o.a, o.k) < 3 || ++waited > 12) continue; return again(); }
            if (o.at >= 0.0f && std::abs(x.norm(o.a, o.k) - o.at) < 0.0005f) continue;   // (the same place, its text rounded the other way: 3.45 is 3.4 or 3.5)
            const auto* l = x.list(o.a, o.k);
            if (l == nullptr && t - from < 6000.0) return again();
            if (l != nullptr && l->v.contains(o.v)) x.set(o.a, o.k, l->v.indexOf(o.v)); else x.setText(o.a, o.k, o.v);
            proc.editStep(step);
        }
        // (once more, when they are read back: COMP says its bands' amounts by its ratio, which came after them)
        if (++settle < 8) return again();
        if (! twice) { twice = true, settle = 0, i = 0; return go(); }
    }
    void again() { juce::Timer::callAfterDelay(15, [me = shared_from_this()] { me->go(); }); }
};
}
void put(Ctx& c, Written w, const juce::String& step)
{
    if (! w.all.empty()) std::make_shared<Putter>(c, std::move(w), step)->go();
}

// ---- how much shows ----
Fold Fold::of(int h)
{
    if (h >= 200) {
        const Fold a { 24, 56, 23, (h - 24 - 56 - 8) / 23 }, b { 24, 50, 23, (h - 24 - 50 - 8) / 23 };
        return b.lines > a.lines ? b : a;
    }
    if (h >= 108) return { 20, 42, 20, (h - 20 - 42 - 8) / 20 };
    return { 20, 36, 20, juce::jmax(1, (h - 20 - 36 - 8) / 20) };
}
Fold Fold::drawn(int wh, bool small, bool side)
{
    if (small) return { 20, 36, 20, 1 };
    if (wh >= 900) return { 24, side ? 50 : 56, 23, wh >= 1040 ? 7 : 6 };
    return { 20, 42, 20, 4 };
}

// ---- a column's name: a click opens what is folded under it ----
struct SheetView::Title : Touch
{
    juce::String text, plus;
    Role role = Role::ink;
    float size = 14.0f;
    bool more = false, open = false, away = false, room = false;   // (something under it; open; another is open; the room for its square)
    std::function<bool(const Cargo&)> takes;
    Title(Ctx& cc) : Touch(cc) { setName("title"); }
    void set(const juce::String& t, const juce::String& p)
    {
        if (t == text && p == plus) return;
        text = t, plus = p;
        help.name = text;
        tell();
        repaint();
    }
    void paint(juce::Graphics& g) override
    {
        painted(*this);
        auto r = getLocalBounds().toFloat();
        if (over && more && ! open) box(g, r.withTrimmedTop(1.0f), Role::field, Role::N, 2.0f);
        if (more) {
            const auto z = r.removeFromRight(12.0f);
            if (open) icon(g, Icon::up, iconIn(Icon::up, z.withTrimmedLeft(1.0f)), col(Role::ink));
            else if (width(text, 13.0f, Bold) + (room ? 16.0f : 4.0f) <= r.getWidth()) {   // (no room for the arrow: the name says it, lit under the mouse)
                juce::Path p;
                const float x = std::round(z.getCentreX()) - 1.0f, y = std::round(z.getCentreY());
                p.startNewSubPath(x, y - 4.0f), p.lineTo(x + 4.0f, y), p.lineTo(x, y + 4.0f);
                g.setColour(col(over ? Role::ink : Role::mid));
                g.strokePath(p, juce::PathStrokeType(1.4f));
            } else r = r.withRight(r.getRight() + 12.0f);
        }
        r.removeFromLeft(4.0f);
        float pw = plus.isNotEmpty() ? width(plus, 13.0f, Semi) + 3.0f : 0.0f;
        // (the count beside a name with no room for both: PITCH DROP is PITCH, as the drawing's 1000 x 650 has it; else the count goes)
        juce::String t = text;
        if (pw > 0.0f && width(t, 13.0f, Bold) > r.getWidth() - pw - (room ? 12.0f : 0.0f) + 0.5f) { if (t == "PITCH DROP") t = "PITCH"; else pw = 0.0f; }
        if (pw > 0.0f) win::text(g, plus, r.removeFromRight(pw), 13.0f, Semi, Role::mid, juce::Justification::centredRight);
        if (room) r.removeFromLeft(12.0f);
        win::text(g, t, r, width(t, size, Bold) <= r.getWidth() + 0.5f ? size : 13.0f, Bold, away ? onto(mix(col(role), col(Role::panel), 0.28f), col(Role::panel)) : open ? onto(col(role), col(Role::held)) : col(role));
        if (ringed()) ring(g, getLocalBounds().toFloat());
    }
};

// ---- its square: on or off, without its settings lost ----
struct SheetView::Square : Touch
{
    bool lit = false, there = true;
    Role role = Role::ink;
    Square(Ctx& cc) : Touch(cc) { setName("square"); }
    void set(bool l, bool t) { if (l != lit || t != there) { lit = l, there = t; repaint(); } }
    void paint(juce::Graphics& g) override
    {
        painted(*this);
        const auto q = juce::Rectangle<float>(4.0f, std::round((float) getHeight() * 0.5f) - 4.0f, 8.0f, 8.0f);
        g.setColour(col(lit ? role : over && there ? Role::ink : there ? Role::mid : Role::faint));
        if (lit) g.fillRoundedRectangle(q, 2.0f); else g.drawRoundedRectangle(q.reduced(0.5f), 2.0f, 1.0f);
        if (ringed()) ring(g, getLocalBounds().toFloat());
    }
};

// ---- an effect's place: its curve, or an empty place that takes one ----
struct SheetView::Tile : Touch, Target
{
    ValueRef v;
    XModel::Ad slot;
    std::unique_ptr<juce::Component> pic;
    bool empty = true, aim = false;
    std::function<void(const Cargo&)> give;
    std::function<void()> list;
    Tile(Ctx& cc, XModel::Ad s) : Touch(cc), v(effectOf(cc, s)), slot(s) { setName("tile"); }
    void set(bool e) { if (e != empty) { empty = e; if (pic != nullptr) pic->setVisible(! e); repaint(); } }
    void resized() override { if (pic != nullptr) pic->setBounds(getLocalBounds()); }
    void paint(juce::Graphics& g) override
    {
        painted(*this);
        const auto r = getLocalBounds().toFloat();
        if (empty) {
            box(g, r, over ? Role::field : Role::well, aim ? Role::ink : over ? Role::mid : Role::line, 3.0f, 1.0f, true);
            icon(g, Icon::plus, iconIn(Icon::plus, r), col(over || aim ? Role::ink : Role::mid));
        } else {
            box(g, r, Role::well, aim ? Role::ink : Role::N);
            if (pic == nullptr) text(g, "PICK ANOTHER", r, 13.0f, Medium, over ? Role::ink : Role::dim, juce::Justification::centred);
        }
        if (ringed()) ring(g, r);
    }
    bool takes(const Cargo& k, juce::Point<int>) override { return k.kind == Cargo::Effect && ! (k.from == Cargo::Here && k.index == (int) XModel::adKey(slot)); }
    juce::String would(const Cargo& k, juce::Point<int>) override { return empty ? k.name + " GOES HERE" : "IT TAKES THE PLACE OF " + v->text(); }
    void aimed(const Cargo* k, juce::Point<int>) override { if ((k != nullptr) != aim) { aim = k != nullptr; repaint(); } }
    void given(const Cargo& k, juce::Point<int>) override { if (give) give(k); }
};

// ---- a line that says how a group stands, and opens it ----
struct SheetView::Door : Touch
{
    Set s;
    juce::String value;
    std::vector<XModel::Ad> ads;
    Door(Ctx& cc, const Set& q) : Touch(cc), s(q)
    {
        setName("door");
        help.name = juce::String(s.n);
        help.key = { "CLICK", "ITS SETTINGS" };
        if (s.a.a == 83) ads = { s.a }; else for (int b = 1; b <= (s.a.a == 89 ? 3 : 4); ++b) { auto a = s.a; a.c = (uint8_t) b; ads.push_back(a); }
        refresh();
    }
    void refresh()
    {
        juce::String best = s.a.a == 83 ? "OFF" : "FLAT";
        double most = 0.0;
        int n = 0;
        auto look = [&](XModel::Ad a, int k) {
            const double v = c.x.number(a, k);
            if (std::isnan(v) || v == 0.0) return;
            ++n;
            if (std::abs(v) > most) most = std::abs(v), best = c.x.val(a, k);
        };
        for (auto& a : ads) if (s.a.a == 83) for (int k = 0; k < 4; ++k) look(a, k); else look(a, 0);
        if (best == value) return;
        value = best;
        help.value = value;
        help.sentence = n == 0 ? "Nothing is changed in there." : n == 1 ? "One is changed in there." : juce::String(n) + " are changed in there: the largest is said.";
        tell();
        repaint();
    }
    void paint(juce::Graphics& g) override
    {
        painted(*this);
        auto r = getLocalBounds().toFloat();
        if (over || down) box(g, r.withTrimmedBottom(1.0f), down ? Role::raised : Role::field, Role::N, 2.0f);
        r = r.reduced(4.0f, 0.0f).withTrimmedBottom(2.0f);
        icon(g, Icon::right, iconIn(Icon::right, r.removeFromRight(8.0f)), col(over ? Role::ink : Role::dim));
        r.removeFromRight(4.0f);
        const float vw = width(value, 15.0f, Bold);
        text(g, value, r, 15.0f, Bold, value == "FLAT" || value == "OFF" ? Role::dim : Role::value, juce::Justification::centredRight);
        text(g, fit({ juce::String(s.n), juce::String(s.n).upToFirstOccurrenceOf(" ", false, false) }, r.getWidth() - vw - 3.0f, 13.0f, Medium), r, 13.0f, Medium, Role::mid);
        if (ringed()) ring(g, getLocalBounds().toFloat());
    }
};

struct SheetView::Col
{
    Column q;
    std::unique_ptr<Title> title;
    std::unique_ptr<Square> square;
    std::unique_ptr<Tile> tile;
    std::unique_ptr<juce::Component> pic;
    Control* head = nullptr;             // (the board's)
    struct Row { Set s; Control* k = nullptr; std::unique_ptr<Door> door; std::unique_ptr<Button> act; juce::Component* comp() const { return k != nullptr ? k : door != nullptr ? (juce::Component*) door.get() : act.get(); } };
    std::vector<Row> rows;
    std::vector<Set> under;              // what its title hides beside its own lines
    juce::Rectangle<int> at, hole;       // its place; its picture's
    int nl = 0;                          // its lines in sight
    int plus = 0, plusShown = 0;
    juce::Rectangle<int> under0;         // over a group: the end of its value's line, where its "+n" is written
    juce::String sum;                    // HARM: the largest of the four, beside its picture
    bool none = false;                   // a drum that is a hit of a break: the LAB's parts aren't in it
    bool bare = false;                   // (nothing in it: a page of an empty slot, no rule before it)
    bool gone = false;                   // a page the effect in hand has not: its room is the others'
};

// ---- the sheet ----
SheetView::SheetView(Ctx& cc) : c(cc), board(cc, *this, XModel::P::PcFns | XModel::P::PcParts | XModel::P::PcParts << 1 | XModel::P::PcParts << 2 | XModel::P::PcParts << 3)
{
    setName("sheet");
    board.told = [this](const XModel::Moved& m) {
        for (int i = 0; i < 4; ++i) if (m.has(XModel::P::PcParts << i)) looked[i] = false;
        if (extrasNow() != 0) { made = {}; make(); return; }
        if (m.settings) { for (auto& q : columns) for (auto& r : q->rows) { if (r.door != nullptr) r.door->refresh(); if (r.act != nullptr) r.act->nothing(c.x.state(r.s.a, r.s.k) >= 2 ? c.x.why(r.s.a, r.s.k) : juce::String()); } count(); lay(); }
        if (m.has(XModel::P::PcFns)) count();
    };
}
SheetView::~SheetView() { release(); removeMouseListener(this); }
void SheetView::release() { if (const int fn = std::exchange(pressed, -1); fn >= 0) c.proc.hand({}, [fn](Core& q) { return q.fn(fn, 0) != 0; }); }

int SheetView::extrasNow()               // (the core's own list of parts came: those no table names)
{
    const int w = h.kind == Hand::Kick ? 0 : h.kind == Hand::Drum ? juce::jlimit(1, 3, h.n) : -1;
    if (w < 0 || looked[w] || c.x.parts[w].empty()) return 0;
    looked[w] = true;
    auto v = extras(c.x, h.kind, h.n);
    if (v.size() == more.size()) return 0;
    more = std::move(v);
    return 1;
}

void SheetView::show(const Hand& to)
{
    if (h == to && madeBeside == eqBeside) return;
    madeBeside = eqBeside;
    if (h.kind != to.kind || h.n != to.n) { more.clear(); for (auto& b : looked) b = false; }
    h = to;
    extrasNow();
    make();
}

void SheetView::make()
{
    const auto* base = table(h.kind, h.n);
    const bool stage = h.group.isNotEmpty();
    // the columns: the sheet's, a group's, or one of them whole, its settings side by side
    Table t;
    juce::String title;
    if (base != nullptr) {
        if (const auto* g = table(h.kind, h.n, h.group)) t = *g;
        else {                           // ("HIT/TOK": a column of a group; "GATE": of the sheet)
            const auto up = h.group.contains("/") ? h.group.upToLastOccurrenceOf("/", false, false) : juce::String();
            title = h.group.fromLastOccurrenceOf("/", false, false);
            if (const auto* g2 = table(h.kind, h.n, up)) for (auto& q : *g2) if (title == q.title) t = { q };
            if (title == "MORE") t = { { .title = "MORE", .lines = more } };
        }
    }
    if (h.group.isEmpty() && eqBeside)   // (the EQs stand beside the wave: the column is the effects')
        for (auto& q : t) if (juce::String(q.title) == "EQ, FX") {
            q.title = "FX", q.pic = "";
            std::vector<Set> v;
            for (auto& s : q.lines) if (s.kind != Set::Door) v.push_back(s);
            for (const int p : { 103, 104, 101, 102 }) v.push_back({ Set::Pick, XModel::ad(1, p), 1, p == 103 ? "ON HIT" : p == 104 ? "ON PUNCH" : p == 101 ? "ON SUB" : "ON GRIT" });
            q.lines = v;
        }
    std::unique_ptr<juce::Component> steps;
    if (h.kind == Hand::Break && ! stage && pictures && (steps = pictures("BREAK STEPS", {})) != nullptr) t.insert(t.begin() + 1, { .title = "BREAK STEPS", .w = 2.9f, .pic = "BREAK STEPS" });
    if (! more.empty() && ! stage) t.push_back({ .title = "MORE", .group = "MORE", .lines = more });
    juce::String now = juce::String((int) h.kind) + "/" + juce::String(h.n) + "/" + h.group + "/" + juce::String((int) more.size()) + (eqBeside ? "e" : "");
    if (now == made) return;
    made = now;
    stages = stage;
    board.clear();
    columns.clear();
    band.clear();
    cols = t;
    std::set<uint32_t> seen;
    auto watch = [&](XModel::Ad a) { if (seen.insert(XModel::adKey(a)).second) board.watch(a); };
    auto watchSet = [&](const Set& s) { if (s.kind == Set::Door || s.a.kind == 0) return; watch(s.k >= 4 ? slotKey(s.a) : s.a); };
    auto open = [this](const juce::String& g) { c.go.group(h.group == g ? juce::String() : g); };
    // the sheet's own names stay where they are over an open group
    if (stage && base != nullptr)
        for (auto& q : *base) {
            const auto g = juce::String(q.group).isNotEmpty() ? juce::String(q.group) : juce::String(q.title);
            auto b = std::make_unique<Title>(c);
            b->role = q.role;
            b->more = true;
            b->open = h.group == g || h.group.startsWith(g + "/");
            b->away = ! b->open;
            b->set(isSlot(q) ? "FX " + juce::String(q.title) : juce::String(q.title), {});
            b->help.sentence = b->open ? "Shuts it: the whole sheet again." : "Opens all of its settings.";
            b->help.key = { "CLICK", b->open ? "SHUTS IT" : "OPENS IT", "ESC", "SHUTS" };
            b->onClick = [this, g, isOpen = b->open] { c.go.group(isOpen ? juce::String() : g); };
            addAndMakeVisible(*b);
            band.push_back(std::move(b));
        }
    for (auto& q : cols) {
        auto k = std::make_unique<Col>();
        k->q = q;
        const juce::String group = q.group, path = group.isNotEmpty() ? group : stage ? h.group + "/" + q.title : juce::String(q.title);
        const bool whole = title.isNotEmpty();
        k->title = std::make_unique<Title>(c);
        k->title->role = q.role;
        k->title->help.key = { "CLICK", "OPENS IT", "ESC", "SHUTS" };
        k->title->help.sentence = "Opens all of its settings, here.";
        if (! whole) k->title->onClick = [this, path, open] { for (auto& w : columns) if (w->title->isMouseOver() || w->title->hasKeyboardFocus(false)) if (! w->title->more) return; open(path); };
        k->title->set(q.title, {});
        if (isSlot(q)) {
            const auto s = q.slot;
            watch(slotKey(s));
            k->tile = std::make_unique<Tile>(c, s);
            auto* tl = k->tile.get();
            if (pictures) if ((tl->pic = pictures(q.pic, s)) != nullptr) { tl->addChildComponent(*tl->pic); tl->pic->setVisible(false); }
            const juce::Component::SafePointer<Tile> me(tl);
            auto choose = [this, me, s, name = juce::String(q.title)](juce::Component* under) {
                auto v = effectOf(c, s);
                v->whenListed([this, me, v, name, u = juce::Component::SafePointer<juce::Component>(under)] {
                    if (me == nullptr || u == nullptr || ! u->isShowing()) return;
                    MenuAsk a;
                    a.title = "THE EFFECT OF " + (name.length() == 1 ? "FX " + name : name);
                    const auto* l = v->list();
                    const int at = v->index();
                    if (l != nullptr) for (int i = 0; i < l->size(); ++i) a.items.push_back({ .text = (*l)[i], .act = [v, i] { v->begin(); v->set(i); v->end(); }, .on = i == at });
                    Menu::open(*u, std::move(a), &c.help);
                });
            };
            tl->help = { "EFFECT", "A click gives the list; or carry one here.", {}, { "CLICK", "ITS LIST" }, {} };
            tl->onClick = [choose, tl] { choose(tl); };
            tl->give = [this, s](const Cargo& cg) {
                if (cg.from != Cargo::Here) {
                    auto v = effectOf(c, s);
                    v->whenListed([v, n = cg.name] { const auto* l = v->list(); if (l != nullptr) if (const int i = l->indexOf(n); i >= 0) { v->begin(); v->set(i); v->end(); } });
                    return;
                }
                // one of this window's: the two change places, their settings with them
                const auto k2 = (uint32_t) cg.index;
                const auto from = XModel::ad((int) (k2 >> 24), (int) (k2 >> 16 & 255), (int) (k2 >> 8 & 255));
                auto here = writeSlot(c.x, s), there = writeSlot(c.x, from);
                for (auto& o : there.all) { o.a.kind = s.kind, o.a.a = s.a, o.a.b = s.b; }
                if (from.kind == s.kind) for (auto o : here.all) { o.a.kind = from.kind, o.a.a = from.a, o.a.b = from.b; there.all.push_back(o); }
                put(c, there, cg.name + " MOVED");
            };
            for (int p = 0; p < 4; ++p) { auto a = s; a.c = (uint8_t) p; watch(a); }   // (all its pages: they go with it)
            k->title->acts = [this, s] {
                MenuAsk a;
                auto v = effectOf(c, s);
                const auto* l = v->list();
                const int at = v->index();
                if (l != nullptr) for (int i = 0; i < l->size(); ++i) a.items.push_back({ .text = (*l)[i], .act = [v, i] { v->begin(); v->set(i); v->end(); }, .on = i == at });
                a.title = "EFFECT";
                return a;
            };
            k->title->cargo = [this, s] {
                Cargo cg;
                if (c.x.val(slotKey(s), 0) == "EMPTY") return cg;
                cg.kind = Cargo::Effect, cg.index = (int) XModel::adKey(s), cg.name = c.x.val(slotKey(s), 0), cg.role = Role::fx;
                return cg;
            };
            addAndMakeVisible(*k->tile);
            k->square = std::make_unique<Square>(c);
            auto on = slotOn(c, s);
            k->square->help = { "ON, OFF", "The effect as it is, heard or not.", {}, { "CLICK", "ON, OFF" }, {} };
            k->square->onClick = [this, on] { if (on->state() >= 2) c.go.say(on->why()); else { on->begin(); on->set(1 - on->index()); on->end(); } };
        } else if (*q.pic != 0) {
            if (steps != nullptr && juce::String(q.pic) == "BREAK STEPS") k->pic = std::move(steps);
            else if (pictures) k->pic = pictures(q.pic, q.lines.empty() ? XModel::Ad {} : q.lines[0].a);
            if (k->pic != nullptr) addAndMakeVisible(*k->pic);
        }
        if (q.fn >= 0) {
            k->square = std::make_unique<Square>(c);
            const auto hd = q.head;
            k->square->help = { juce::String(q.title) + ", ON OR OFF", "As its black key does: out of the sound, its settings kept.", {}, { "CLICK", "ON, OFF" }, {} };
            k->square->onClick = [this, fn = q.fn, hd, n = juce::String(q.title)] {
                if (hd.kind != Set::None && c.x.val(hd.a, hd.k) == "OFF") { c.go.say(n + " IS AT OFF: TURN IT UP"); return; }
                release();
                if (! c.proc.hand("KICK " + n + (c.x.heard(fn) ? " OFF" : " ON"), [fn](Core& q2) { return q2.fn(fn, 1) != 0; })) { c.go.say("NO BLACK KEY HAS " + n + ": GIVE IT TO ONE IN KEYS"); return; }
                pressed = fn;
                juce::Timer::callAfterDelay(30, [me = juce::Component::SafePointer<SheetView>(this)] { if (me != nullptr) me->release(); });
            };
        }
        if (k->square != nullptr) k->square->role = q.role;
        auto dress = [&](Control& w, const Set& s) {
            w.names = shorter(s.n);
            w.part = isSlot(q) ? juce::String("FX ") + q.title : juce::String(q.title);   // (said once if it is the setting's own name too, Control::said; DRIVE's list was called HOW MUCH, 29 Dec 2026)
        };
        if (q.head.kind == Set::Dial) {
            auto& d = board.add<win::Dial>(valueOf(c, q.head), q.role, win::Dial::Beside, stage);
            dress(d, q.head);
            if (stage) { d.part = juce::String(q.title); d.names = juce::StringArray(juce::String()); }
            k->head = &d;
            watchSet(q.head);            // (hidden, it is still asked for: it comes back)
        } else if (q.head.kind == Set::Pick) {
            auto& d = board.add<win::Pick>(valueOf(c, q.head), win::Pick::Plain, q.role);
            d.part = juce::String(q.title);
            d.names = juce::StringArray(juce::String());
            d.size = 16.0f;
            k->head = &d;
        }
        for (auto& s : q.lines) {
            Col::Row r;
            r.s = s;
            watchSet(s);
            if (s.kind == Set::Line) { auto& w = board.add<win::Line>(valueOf(c, s), q.role); dress(w, s); r.k = &w; }
            else if (s.kind == Set::Pick) { auto& w = board.add<win::Pick>(valueOf(c, s), win::Pick::Plain, q.role); dress(w, s); r.k = &w; }
            else if (s.kind == Set::Button) {
                r.act = juce::String(s.n) == "MAKE" ? std::make_unique<Button>(c, Icon::dice, juce::String(s.n)) : std::make_unique<Button>(c, juce::String(s.n));
                r.act->help.sentence = juce::String(s.n) == "MAKE" ? "Another one of that style, by chance." : juce::String(s.n) == "MUTATE" ? "This one, a little different."
                                     : juce::String(s.n) == "CLAP IN" ? "The clap in hand, laid into this snare." : "The LAB of this sound as it came: nothing added.";
                r.act->onClick = [this, s] { c.x.begin(s.a, s.k); c.x.turn(s.a, s.k, 1); c.x.end(s.a, s.k); };
                addAndMakeVisible(*r.act);
            } else if (s.kind == Set::Door) {
                r.door = std::make_unique<Door>(c, s);
                r.door->onClick = [this, s] { c.go.group(s.a.a == 83 ? juce::String("DRIVE") : "EQ/" + juce::String(s.n)); };
                for (auto& a : r.door->ads) watch(a);
                addAndMakeVisible(*r.door);
            }
            k->rows.push_back(std::move(r));
        }
        // what is under its name beside its own lines: its group's settings that stand nowhere on the sheet
        if (! stage && group.isNotEmpty() && ! isSlot(q))
            for (auto& g : groups(h.kind, h.n))
                if (g == group || g.startsWith(group + "/"))
                    for (auto& w : *table(h.kind, h.n, g)) {
                        // (two columns with one group: each setting under the one it is named after, the others under the last)
                        bool twin = false, last = true;
                        for (auto& o : cols) if (&o != &q && group == o.group) { twin = twin || juce::String(o.title) == w.title; last = last && &o < &q; }
                        if (juce::String(w.title) != q.title && (twin || ! last)) continue;
                        for (auto s : w.lines) if (s.kind != Set::Door && ! isSlot(w)) { watchSet(s); k->under.push_back(s); }
                        if (w.head.kind != Set::None) { watchSet(w.head); k->under.push_back(w.head); }
                    }
        if (isSlot(q)) for (int p = 1; p < 4; ++p) for (int n = 0; n < 4; ++n) { auto a = q.slot; a.c = (uint8_t) p; k->under.push_back({ Set::Line, a, n, nullptr }); }
        addAndMakeVisible(*k->title);
        if (k->square != nullptr) addAndMakeVisible(*k->square);
        columns.push_back(std::move(k));
    }
    if (c.proc.starts() == nullptr) {    // (a new FM-1's values are read a moment after the window opens: then the "+n")
        struct Wait { static void go(juce::Component::SafePointer<SheetView> me) { juce::Timer::callAfterDelay(500, [me] { if (me != nullptr) { if (me->c.proc.starts() != nullptr) me->count(); else if (me->isShowing()) go(me); } }); } };
        Wait::go(this);
    }
    resized();
    count();
    repaint();
}

void SheetView::resized()
{
    if (getWidth() <= 0 || cols.empty()) return;
    fold = Fold::of(getHeight());
    lay();
}

// a setting that isn't there now (a slot without an effect, TAIL's by its MODE, TRIM) leaves no hole
bool SheetView::shows(const Set& s, bool slot) const
{
    if (inSlot(s.a) && s.a.c == 3 && c.x.val(slotKey(s.a), 0) != "COMP") return false;   // (the core reads a page an effect hasn't as its first one: DRIVE's GAIN stood under HIGH BAND too)
    return s.kind >= Set::Button || s.k >= 4 || c.x.state(s.a, s.k) < 3 || (! slot && (c.x.name(s.a, s.k).isNotEmpty() || c.x.val(s.a, s.k).isNotEmpty()));
}
void SheetView::lay()
{
    if (cols.empty() || getWidth() <= 0) return;
    const int W = getWidth(), H = getHeight(), pad = W < 800 ? 6 : 8, top = stages ? fold.title + 3 : 0;
    const bool small = W < 800;
    // (29 Dec 2026: HIGH BAND is COMP's alone: under the other effects its column stood empty, a fifth of the sheet. The others share its room)
    for (auto& k : columns) {
        const auto* l = k->q.lines.empty() ? nullptr : &k->q.lines[0].a;
        const bool gone = stages && ! isSlot(k->q) && l != nullptr && inSlot(*l) && l->c == 3 && c.x.val(slotKey(*l), 0) != "COMP";
        if (std::exchange(k->gone, gone) != gone) repaint();
        k->title->setVisible(! gone);
    }
    float sum = 0.0f;
    for (auto& k : columns) sum += k->gone ? 0.0f : k->q.w;
    // over an open group, the sheet's names in their own places
    if (! band.empty()) {
        const auto& b = *table(h.kind, h.n);
        float s = 0.0f, x = 0.0f;
        for (auto& q : b) s += q.w;
        if (! more.empty()) s += 1.0f;
        for (size_t i = 0; i < b.size(); ++i) {
            const int x0 = juce::roundToInt(x / s * (float) W), x1 = juce::roundToInt((x += b[i].w) / s * (float) W);
            band[i]->setBounds(x0 + pad - 4, 0, x1 - x0 - pad - 1, fold.title);
        }
    }
    const bool whole = cols.size() == 1 && stages;      // one column alone: its settings side by side, none folded
    float at = 0.0f;
    bool moved = false;
    for (auto& k : columns) {
        auto& q = k->q;
        const int x0 = juce::roundToInt(at / sum * (float) W);
        const int x1 = whole ? x0 + 156 : juce::roundToInt((at += k->gone ? 0.0f : q.w) / sum * (float) W);   // (whole: its dial, then its settings beside it)
        k->at = { x0, top, x1 - x0, H - top };
        const int x = x0 + pad, w = x1 - x - pad + 2;
        const bool pic = *q.pic != 0 || k->tile != nullptr, headed = k->head != nullptr;
        int y;
        k->title->room = k->square != nullptr && k->square->isVisible();
        if (! stages) {
            k->title->setBounds(x - 4, 0, x1 - x + 1, fold.title);
            y = fold.title;
            const juce::Rectangle<int> z(x, y + 1, w, q.lines.empty() ? H - y - 7 : fold.dial - 1);   // (BREAK STEPS: the whole of its column)
            k->hole = z.withTrimmedRight(2);
            if (k->tile != nullptr) k->tile->setBounds(z.withTrimmedRight(2));
            else if (k->pic != nullptr && q.lines.empty() && ! headed) { k->pic->getProperties().set("band", y + 1); k->pic->setBounds(z.withTop(0).withTrimmedRight(2)); }   // (its two buttons are beside the title)
            else if (k->pic != nullptr) k->pic->setBounds(z.withTrimmedRight(2));
            if (headed) {
                if (q.head.kind == Set::Dial) k->head->setBounds(x - 2, y, w + 2, fold.dial); else k->head->setBounds(x - 4, y + (fold.dial - 24) / 2, w + 6, 24);
            }
            y += headed || pic ? fold.dial + 4 : 2;
        } else {                         // a stage: its name over its value, beside its dial (under its name in a small window)
            const bool over = small || (H - top) < 84;
            // (W < 900: nine stages in 860 pixels, HARM and WRECK were cut by the next one; 29 Dec 2026)
            const int d = fold.dial == 36 || W < 900 ? 34 : fold.dial == 42 || W < 1100 ? 40 : 50, nh = over ? 17 : 0;
            y = top + nh;
            const bool harm = juce::String(q.pic) == "HARM";
            const bool square = pic && (headed || harm);   // (TABLE, HARM: a small picture in the dial's place, the value beside)
            const bool beside = (headed && q.head.kind == Set::Dial) || square;
            const int tx = over || ! beside ? x : x + d + 3;
            k->title->setBounds(tx - 4, over ? top : y, x1 - tx + (over ? 2 : 4), over ? 18 : beside ? d / 2 : 18);
            if (q.head.kind == Set::Dial) { static_cast<win::Dial*>(k->head)->named = ! over; k->head->setBounds(x - 2, y, w + 2, d); }
            else if (q.head.kind == Set::Pick) {
                if (square) k->head->setBounds(x + d + 1, over ? y + (d - 22) / 2 : y + d / 2 - 1, x1 - x - d - 3, 22);
                else k->head->setBounds(x - 4, over ? y + (d - 22) / 2 : y + d / 2 - 1, w + 6, 22);
            }
            // (a picture under its name: as high as a dial when its lines still go in)
            int lines = 0;
            for (auto& r : k->rows) lines += r.k == nullptr || c.x.state(r.s.a, r.s.k) < 3;
            const int ph = over ? d : (H - y - 18 - d - 4) / fold.line >= lines ? d : d - 18;
            const juce::Rectangle<int> z = square ? juce::Rectangle<int>(x, y + 1, d - 2, d - 2) : juce::Rectangle<int>(x, y + (over ? 0 : 18), w - 2, ph);
            k->hole = z;
            if (k->tile != nullptr) k->tile->setBounds(z); else if (k->pic != nullptr) k->pic->setBounds(z);
            k->under0 = beside && ! over ? juce::Rectangle<int>(tx, y + d / 2, x1 - tx - 5, d / 2 - 1) : harm ? juce::Rectangle<int>(x + d + 2, y + (d - 20) / 2, x1 - x - d - 6, 20) : juce::Rectangle<int>();
            y += headed || harm ? d + 2 : pic ? (over ? d : 18 + ph) + 2 : 2;
            if (! headed && ! pic) y = over ? y : top + 20;
        }
        // (known by its LEVEL having come: else it is only on its way)
        if (const bool none = h.kind == Hand::Drum && headed && q.head.kind == Set::Dial && c.x.state(q.head.a, q.head.k) == 3 && c.x.name(cols[0].head.a, cols[0].head.k).isNotEmpty(); none != k->none) {
            k->none = none, moved = true;
            k->head->setVisible(! none);
            repaint(k->at);
        }
        if (k->square != nullptr) k->square->setBounds(k->title->getX(), k->title->getY(), 15, k->title->getHeight());
        // the lines in sight
        if (whole) y = top + 2;
        const int n = juce::jmax(0, (H - y - 2) / fold.line);
        k->nl = n;
        int there0 = 0;
        for (auto& r : k->rows) there0 += shows(r.s, isSlot(q));
        const int beside = headed || pic ? x1 : x - 4, blocks = juce::jmax(1, (there0 + n - 1) / juce::jmax(1, n));
        int j = 0, xl = whole ? beside : x - 4, wl = whole ? juce::jmin(190, (W - beside - 6) / blocks - 8) : x1 - x + 1;
        bool foldedNow = false;
        juce::StringArray twice;         // (a KIND can give two addresses the same setting: WOOD's FALL. Once is enough. One with a name of its own here is another: TO THE TAIL, TO THE PUNCH)
        for (auto& r : k->rows) {
            auto* z = r.comp();
            bool there = r.k == nullptr || shows(r.s, isSlot(q));
            if (there && r.k != nullptr && r.s.kind == Set::Line && r.s.k < 4 && r.s.n == nullptr) { const auto n2 = c.x.name(r.s.a, r.s.k) + "\n" + c.x.val(r.s.a, r.s.k); if (c.x.name(r.s.a, r.s.k).isNotEmpty() && ! twice.addIfNotAlreadyThere(n2)) there = false; }
            if (whole && there && j >= n) j = 0, xl += wl + 8;
            const bool in = there && j < n;
            foldedNow = foldedNow || (there && ! in);
            if (in) { z->setBounds(xl, y + j * fold.line, wl, r.act != nullptr ? fold.line - 2 : fold.line); if (r.act != nullptr) z->setBounds(z->getBounds().reduced(4, 0)); ++j; }
            if (z->isVisible() != in) { z->setVisible(in); moved = true; }
        }
        const bool under = foldedNow || (! stages && ! k->under.empty()) || (stages && juce::String(q.group).isNotEmpty());
        if (k->title->more != (under && ! whole)) { k->title->more = under && ! whole; k->title->repaint(); }
        k->title->setInterceptsMouseClicks(k->title->more || isSlot(q), false);
    }
    if (moved) { board.fresh(); count(); }
}

// how many were changed under each name, and what the names say
void SheetView::count()
{
    std::set<uint64_t> seen;
    for (auto& k : columns) {
        if (k->q.head.kind != Set::None) seen.insert(XModel::knobKey(k->q.head.a, k->q.head.k));
        for (auto& r : k->rows) if (r.comp()->isVisible()) seen.insert(XModel::knobKey(r.s.a, r.s.k));
    }
    auto changed = [&](const Set& s) {
        if (s.k >= 4 || s.kind == Set::Button || s.kind == Set::Door || ! seen.insert(XModel::knobKey(s.a, s.k)).second) return false;
        if (c.x.state(s.a, s.k) >= 2) return false;
        const auto v = c.x.startVal(s.a, s.k);
        return v.isNotEmpty() && v != c.x.val(s.a, s.k);
    };
    for (auto& k : columns) {
        int n = 0;
        for (auto& r : k->rows) if (! r.comp()->isVisible() && changed(r.s)) ++n;
        for (auto& s : k->under) if (changed(s)) ++n;
        k->plus = n;
        const auto& q = k->q;
        juce::String t(q.title);
        if (isSlot(q)) {
            const auto e = c.x.val(slotKey(q.slot), 0);
            t = t + " " + (e.isEmpty() ? juce::String("EMPTY") : e);
            const bool none = e.isEmpty() || e == "EMPTY";
            k->tile->set(none);
            k->square->set(c.x.val(slotKey(q.slot), 1) == "ON", ! none);
            k->square->setVisible(! none);
            k->title->room = ! none;
        } else if (q.fn >= 0) k->square->set(c.x.heard(q.fn), true);
        else if (! q.lines.empty() && inSlot(q.lines[0].a) && q.lines[0].a.c > 0) {   // (29 Dec 2026: COMP's three pages are its bands'; the other effects have two, EMPTY none)
            const auto e = c.x.val(slotKey(q.lines[0].a), 0);
            const int page = q.lines[0].a.c;
            if (e == "COMP") t = page == 1 ? "LOW BAND" : page == 2 ? "MID BAND" : "HIGH BAND";
            else if (page == 3 || e == "EMPTY") t = {};
            if (std::exchange(k->bare, e == "EMPTY" || e.isEmpty()) != (e == "EMPTY" || e.isEmpty())) repaint();
        }
        if (juce::String(q.pic) == "HARM") {
            juce::String s = "OFF";
            double most = 0.0;
            for (auto& r : k->rows) if (const double v = c.x.number(r.s.a, r.s.k); ! std::isnan(v) && std::abs(v) > most) most = std::abs(v), s = c.x.val(r.s.a, r.s.k);
            if (s != k->sum) { k->sum = s; repaint(k->under0); }
        }
        if (n != k->plusShown && ! k->under0.isEmpty()) repaint(k->under0);
        k->plusShown = n;
        k->title->set(t, n > 0 && k->under0.isEmpty() ? "+" + juce::String(n) : juce::String());
        k->title->help.value = n > 0 ? juce::String(n) + (n == 1 ? " CHANGED UNDER IT" : " CHANGED UNDER IT") : juce::String();
    }
}

bool SheetView::shut()
{
    if (h.group.isEmpty()) return false;
    c.go.group(h.group.contains("/") ? h.group.upToLastOccurrenceOf("/", false, false) : juce::String());
    return true;
}
bool SheetView::keyPressed(const juce::KeyPress& k) { return k == juce::KeyPress::escapeKey && shut(); }

void SheetView::paint(juce::Graphics& g)
{
    painted(*this);
    panel(g, getLocalBounds().toFloat());
    if (! band.empty()) {                // the open one's name on a band, as wide as its columns
        juce::Rectangle<int> r;
        for (auto& b : band) if (b->open) r = r.isEmpty() ? b->getBounds() : r.getUnion(b->getBounds());
        if (! r.isEmpty()) {
            box(g, r.toFloat(), Role::raised, Role::N, 2.0f);
            g.setColour(col(Role::ink));
            g.fillRect(r.getX(), r.getBottom() - 2, r.getWidth(), 2);
        }
    }
    for (size_t i = 0; i < columns.size(); ++i) {
        const auto& k = *columns[i];
        if (i > 0 && ! k.gone && ! k.bare) rule(g, (float) k.at.getX(), (float) k.at.getY() + 8.0f, 1.0f, (float) k.at.getHeight() - 16.0f);
        if (! k.under0.isEmpty()) {
            if (k.plus > 0) text(g, "+" + juce::String(k.plus), k.under0.toFloat(), 13.0f, Semi, Role::mid, juce::Justification::centredRight);
            if (k.sum.isNotEmpty()) text(g, k.sum, k.under0.toFloat(), 16.0f, Bold, k.sum == "OFF" ? Role::dim : Role::value);
        }
        if (k.none) for (int j = 0; j < 2; ++j) text(g, j ? "FROM A BREAK" : "NOT IN A HIT", k.head->getBounds().toFloat().translated(2.0f, 0.0f).withTrimmedTop(3.0f + 16.0f * (float) j).withHeight(16.0f), 13.0f, Medium, Role::dim);
        if (*k.q.pic != 0 && k.pic == nullptr && k.tile == nullptr) {   // (its picture isn't given: its place)
            box(g, k.hole.toFloat(), Role::well);
        }
    }
}

Control* SheetView::find(XModel::Ad a, int k) const
{
    auto is = [&](const Set& s) { return same(s.a, a) && s.k == k; };
    for (auto& q : columns) {
        if (q->head != nullptr && is(q->q.head)) return q->head;
        for (auto& r : q->rows) if (r.k != nullptr && r.k->isVisible() && is(r.s)) return r.k;
    }
    return nullptr;
}
juce::Component* SheetView::title(const juce::String& t) const
{
    for (auto& q : columns) if (t == q->q.title) return q->title.get();
    for (auto& b : band) if (b->text == t) return b.get();
    return nullptr;
}
int SheetView::changed(const juce::String& t) const { for (auto& q : columns) if (t == q->q.title) return q->plus; return -1; }
} // namespace win
