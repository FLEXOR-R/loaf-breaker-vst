// Controls.h says what this is
#include "Controls.h"
#include "Patterns.h"

namespace win
{
bool Control::hidesMouse = true;
static struct { juce::String text, name; } copied;   // (COPY of a value: for every window of this process)
static int presses = 0;                  // (a list that comes after another press is for nobody)
static bool isNumber(const juce::String& s) { return XModel::read(s).ok; }

// ---- what is turned ----
int Value::nearest(const juce::String& t) { const auto* l = list(); return l != nullptr ? XModel::nearest(*l, t) : -1; }
namespace
{
struct Setting : Value
{
    XModel& x;
    XModel::Ad a;
    int k;
    Setting(XModel& m, XModel::Ad ad, int kk) : x(m), a(ad), k(kk) {}
    juce::String name() override { return x.name(a, k); }
    juce::String text() override { return x.val(a, k); }
    float at() override { return x.norm(a, k); }
    const juce::StringArray* list() override { const auto* l = x.list(a, k); return l != nullptr ? &l->v : nullptr; }
    int index() override { return x.index(a, k); }
    void whenListed(std::function<void()> f) override { x.whenListed(a, k, std::move(f)); }
    bool wraps() override { const auto* l = x.list(a, k); return l != nullptr && l->wrap; }
    int state() override { return x.state(a, k); }
    juce::String why() override { return x.why(a, k); }
    juce::String sentence() override      // the value's own; else the setting's (Says.cpp); else its page's
    {
        if (const auto s = x.valueSentence(a, k); s.isNotEmpty()) return s;
        const bool slot = (a.kind == 1 && (a.a == 13 || a.a == 14)) || (a.kind == 3 && a.a == 2 && a.b < 4);
        const auto s = settingSays(a, k, name(), slot ? x.val(XModel::ad(a.kind | 0x80, a.a, a.b, 0), 0) : juce::String());
        return s.isNotEmpty() ? s : x.sentence(a);
    }
    juce::String start() override { return x.startVal(a, k); }
    void begin() override { x.begin(a, k); }
    void end() override { x.end(a, k); }
    void set(int i) override { x.set(a, k, i); }
    void put(float f) override { x.put(a, k, f); }
    void step(int n) override { x.step(a, k, n); }
    int nearest(const juce::String& t) override { return x.nearest(a, k, t); }
    bool toStart() override { return x.toStart(a, k); }
    bool concerns(const XModel::Moved& m) override { return m.knob(a, k); }
    const XModel::Ad* address() const override { return &a; }
};
}
ValueRef knob(Ctx& c, XModel::Ad a, int k) { return std::make_shared<Setting>(c.x, a, k); }
std::shared_ptr<Own> own(const juce::String& n, const juce::StringArray& v, std::function<int()> get, std::function<void(int)> to, int from)
{
    auto o = std::make_shared<Own>();
    o->called = n, o->values = v, o->get = std::move(get), o->to = std::move(to), o->from = from;
    return o;
}
juce::StringArray numbers(double lo, double hi, double step, const juce::String& unit, bool sign)
{
    juce::StringArray a;
    const int n = juce::roundToInt((hi - lo) / step), d = step >= 1.0 ? 0 : step >= 0.1 ? 1 : 2;
    a.ensureStorageAllocated(n + 1);
    for (int i = 0; i <= n; ++i) {
        const double v = lo + step * i;
        const auto t = d == 0 ? juce::String(juce::roundToInt(v)) : juce::String(v, d);
        a.add((sign && v > step * 0.5 ? "+" : "") + t + (unit.isNotEmpty() && unit != "%" ? " " + unit : unit));
    }
    return a;
}

// ---- the mouse and the keyboard ----
Touch::Touch(Ctx& cc) : c(cc)
{
    setWantsKeyboardFocus(true);
    setMouseClickGrabsKeyboardFocus(false);
    setRepaintsOnMouseActivity(false);
}
Touch::~Touch() { Carry::gone(*this); c.help.gone(*this); }
void Touch::tell() { if (c.help.shows(*this)) c.help.over(*this, helpNow()); }
void Touch::pressed()
{
    const auto p = getLocalBounds().toFloat().getCentre();
    const auto t = juce::Time::getCurrentTime();
    click(juce::MouseEvent(juce::Desktop::getInstance().getMainMouseSource(), p, {}, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, this, this, t, p, t, 1, false));
}
void Touch::mouseEnter(const juce::MouseEvent&) { over = true; c.help.over(*this, helpNow()); repaint(); }
void Touch::mouseExit(const juce::MouseEvent&)
{
    over = false;
    if (! ringed()) c.help.gone(*this);
    repaint();
}
void Touch::mouseDown(const juce::MouseEvent& e)
{
    // (the ring another one had: the hand is on the mouse again)
    if (auto* f = dynamic_cast<Touch*>(juce::Component::getCurrentlyFocusedComponent()); f != nullptr && f != this && f->keyboard) { f->keyboard = false; f->repaint(); f->giveAwayKeyboardFocus(); }
    moved = false;
    ++presses;
    Carry::begun();
    if (e.mods.isPopupMenu()) { rightDown = true; right(e); return; }
    rightDown = false;
    down = true;
    if (! c.help.shows(*this)) c.help.over(*this, helpNow());
    repaint();
}
void Touch::mouseDrag(const juce::MouseEvent& e)
{
    if (rightDown || ! down) return;
    if (e.getDistanceFromDragStart() >= 3) moved = true;
    if (cargo && Carry::drag(c, *this, e, cargo)) return;
    if (moved || ! pulls()) pull(e);
}
void Touch::mouseUp(const juce::MouseEvent& e)
{
    if (rightDown) { rightDown = false; return; }
    if (! std::exchange(down, false)) return;
    repaint();
    const juce::Component::SafePointer<Touch> me(this);
    if ((cargo || Carry::now() != nullptr) && Carry::drop(e)) return;
    const bool was = moved;
    letGo(e);
    if (me != nullptr && ! (was && pulls()) && getLocalBounds().contains(e.getPosition())) click(e);
}
void Touch::mouseDoubleClick(const juce::MouseEvent& e) { if (! e.mods.isPopupMenu() && ! rightDown) twice(e); }
void Touch::right(const juce::MouseEvent& e)
{
    if (acts) if (auto a = acts(); ! a.items.empty() || ! a.head.empty()) Menu::open(*this, juce::Rectangle<int>(e.x, e.y, 1, 1), std::move(a), &c.help);
}
bool Touch::keyPressed(const juce::KeyPress& k)
{
    if (! keyboard) return false;        // (without its ring, the keys are the window's)
    if (k == juce::KeyPress::returnKey) { pressed(); return true; }
    if (k == juce::KeyPress::escapeKey) { keyboard = false; repaint(); c.help.gone(*this); giveAwayKeyboardFocus(); return true; }
    return false;
}
void Touch::focusGained(FocusChangeType t)
{
    if (t == focusChangedByTabKey) keyboard = true;
    if (keyboard) { c.help.over(*this, helpNow()); repaint(); }
}
void Touch::focusLost(FocusChangeType t)
{
    if (t == focusChangedByTabKey) keyboard = false;
    if (! over) c.help.gone(*this);
    repaint();
}
std::unique_ptr<juce::AccessibilityHandler> Touch::createAccessibilityHandler()
{
    struct Said : juce::AccessibilityHandler
    {
        Touch& t;
        Said(Touch& q, juce::AccessibilityActions a) : AccessibilityHandler(q, q.role(), std::move(a)), t(q) {}
        juce::String getTitle() const override { return t.said(); }
        juce::String getHelp() const override { return t.helpNow().sentence; }
    };
    return std::make_unique<Said>(*this, juce::AccessibilityActions().addAction(juce::AccessibilityActionType::press, [this] { pressed(); }));
}

// a press anywhere else while something is written: it is done (the controls don't take the keyboard, a field wouldn't know)
struct Elsewhere : juce::MouseListener
{
    juce::Component& f;
    std::function<void()> then;
    Elsewhere(juce::Component& c, std::function<void()> t) : f(c), then(std::move(t)) { juce::Desktop::getInstance().addGlobalMouseListener(this); }
    ~Elsewhere() override { juce::Desktop::getInstance().removeGlobalMouseListener(this); }
    void mouseDown(const juce::MouseEvent& e) override { if (e.eventComponent != &f && ! f.isParentOf(e.eventComponent)) { const auto t = then; t(); } }
};

// ---- a value turned ----
struct Control::Field : juce::TextEditor  // its number written by hand, over it
{
    Control& c;
    juce::Component::SafePointer<juce::Component> back;
    double at = juce::Time::getMillisecondCounterHiRes();
    bool over = false;
    Elsewhere away { *this, [this] { done(2); } };
    explicit Field(Control& q) : c(q), back(juce::Component::getCurrentlyFocusedComponent()) { setName("typing"); }
    void done(int then) { if (! std::exchange(over, true)) c.typed(getText(), then); }
    void leave()                         // as it was
    {
        if (std::exchange(over, true)) return;
        c.typed({}, 0);
    }
    bool keyPressed(const juce::KeyPress& k) override
    {
        if (k.isKeyCode(juce::KeyPress::tabKey)) { done(k.getModifiers().isShiftDown() ? -1 : 1); return true; }
        if (k == juce::KeyPress::escapeKey) { leave(); return true; }
        if (k == juce::KeyPress::returnKey) { done(0); return true; }
        return juce::TextEditor::keyPressed(k);
    }
    void focusLost(FocusChangeType t) override { juce::TextEditor::focusLost(t); juce::MessageManager::callAsync([s = SafePointer<Field>(this)] { if (s != nullptr) s->done(2); }); }
    void mouseDoubleClick(const juce::MouseEvent& e) override   // (the second click of a double click on the number: as it came)
    {
        if (juce::Time::getMillisecondCounterHiRes() - at > 700.0) { juce::TextEditor::mouseDoubleClick(e); return; }
        auto& q = c;
        leave();
        q.twice(e);
    }
};
Control::Control(Ctx& cc, ValueRef vv, Role r) : Touch(cc), v(std::move(vv)), colour(r) {}
Control::~Control() { drop(); }
void Control::turns(ValueRef q) { drop(); field.reset(); v = std::move(q); refresh(); tell(); }
Control::Shown Control::read()
{
    Shown s { v->name(), v->text(), v->at(), v->state(), side == Two };
    if (side == Auto && s.at >= 0.0f) {  // (its values have a sign; at 0 only its list can say it: 0 in its middle)
        s.two = now.two && s.name == now.name;
        if (! s.two && s.text[0] == '0' && std::abs(s.at - 0.5f) < 0.1f)
            if (const auto* l = v->list()) for (auto& q : *l) if (q[0] == '-') { s.two = true; break; }
        if (const auto ch = s.text[0]; ch == '-' || ch == '+') s.two = std::abs(s.at - 0.5f) > 0.02f ? (ch == '-') == (s.at < 0.5f) : true;
    }
    return s;
}
bool Control::refresh()
{
    const auto s = read();
    if (s == now) { return false; }
    now = s;
    repaint();
    tell();
    refreshed();
    if (auto* h = getAccessibilityHandler()) h->notifyAccessibilityEvent(juce::AccessibilityEvent::valueChanged);
    return true;
}
bool Control::off() const { return now.state == 1 || now.state == 2 || now.text == "OFF" || now.text == "EMPTY"; }
juce::String Control::called(float w, float size, int weight) const { return names.isEmpty() ? now.name : fit(names, w, size, weight); }
juce::String Control::said()
{
    const auto n = names.isEmpty() ? now.name : names[0];
    return part.isEmpty() ? n : n.isEmpty() || n == part ? part : part + ", " + n;   // ("SUB, SUB", 29 Dec 2026)
}
Help Control::helpNow()
{
    Help h { said(), help.sentence.isNotEmpty() ? help.sentence : v->sentence(), now.text, help.key, now.state > 0 ? v->why() : juce::String() };
    if (h.key.isEmpty() && now.state < 2) {
        const auto s = v->start();
        const bool num = isNumber(now.text);
        h.key = opens() ? juce::StringArray { "CLICK", "ITS LIST" } : num ? juce::StringArray { "TYPE", "A NUMBER" } : juce::StringArray { "RIGHT CLICK", "ITS LIST" };
        if (pulls()) {
            if (s.isNotEmpty()) h.key.addArray({ "DOUBLE CLICK", s == now.text ? juce::String("AS IT CAME") : s });
            if (! opens()) h.key.addArray({ "SHIFT", "FINER" });
        }
    }
    return h;
}
void Control::grab()
{
    if (held) return;
    held = true;
    v->begin();
    count = 0, went = 0.0f, from = v->text();
    const auto* l = v->list();
    if (l != nullptr && l->size() > 1 && v->index() >= 0) { count = l->size(); place = (float) v->index() / (float) (count - 1); } else place = juce::jmax(0.0f, v->at());
}
void Control::drop()
{
    if (! held) return;
    held = false;
    v->end();
    if (hid) {
        hid = false;
        auto m = juce::Desktop::getInstance().getMainMouseSource();
        m.enableUnboundedMouseMovement(false);
        m.setScreenPosition(screen);     // (the arrow back where it left)
    }
}
void Control::pull(const juce::MouseEvent& e)
{
    if (! held) {
        if (now.state >= 2) { if (now.state == 2) c.go.say(v->why().isNotEmpty() ? v->why() : said() + " CAN'T TURN NOW"); return; }
        last = e.mouseDownPosition;
        screen = e.getMouseDownScreenPosition().toFloat();
        grab();
        if (hides() && hidesMouse && e.source.getType() == juce::MouseInputSource::InputSourceType::mouse) { hid = true; e.source.enableUnboundedMouseMovement(true); }
    }
    const auto d = e.position - last;
    last = e.position;
    const auto* l = v->list();
    if (count == 0 && l != nullptr && l->size() > 1 && v->index() >= 0) {
        // (its list came meanwhile. 30 Dec 2026: the engine may not have followed yet, and what the hand had done was lost: from where it took it, all of its way)
        count = l->size();
        const int i = l->indexOf(from);
        place = (float) (i >= 0 ? i : v->index()) / (float) (count - 1) + (i >= 0 ? went / juce::jmax(1.0f, reach(count)) : 0.0f);
    }
    went += (d.x - d.y) * (e.mods.isShiftDown() ? 0.1f : 1.0f);
    float r = juce::jmax(1.0f, reach(count));
    if (e.mods.isShiftDown()) r = count > 1 ? juce::jmax(r, juce::jmin(r * 10.0f, 40.0f * (float) (count - 1))) : r * 10.0f;
    place = juce::jlimit(0.0f, 1.0f, place + (d.x - d.y) / r);
    if (count > 1) { if (const int i = juce::roundToInt(place * (float) (count - 1)); i != v->index()) v->set(i); }
    else if (v->at() >= 0.0f) v->put(place);
    refresh();
}
void Control::letGo(const juce::MouseEvent&) { drop(); refresh(); }
void Control::to(ValueRef& q, int i) { auto keep = q; keep->begin(); keep->set(i); keep->end(); refresh(); }
void Control::click(const juce::MouseEvent& e)
{
    if (now.state >= 2) { if (now.state == 2) c.go.say(v->why().isNotEmpty() ? v->why() : said() + " CAN'T TURN NOW"); return; }
    if (opens()) { listed(false); return; }
    if (! written().contains(e.getPosition())) return;
    const auto* l = v->list();
    bool num = isNumber(now.text);
    if (! num && l != nullptr) for (auto& s : *l) if (isNumber(s)) { num = true; break; }
    if (num) typing(); else listed(false);   // (words aren't typed: chosen)
}
void Control::twice(const juce::MouseEvent&)
{
    if (now.state >= 2) return;
    v->begin();
    const bool ok = v->toStart();
    v->end();
    if (! ok) c.go.say(said() + " HAS NO VALUE TO GO BACK TO");
    refresh();
}
void Control::right(const juce::MouseEvent&) { listed(); }
MenuAsk Control::values(Control& k, ValueRef q)
{
    MenuAsk a;
    const juce::Component::SafePointer<Control> me(&k);
    const auto text = q->text(), name = k.said();
    const auto* l = q->list();
    a.head.push_back({ .text = "COPY", .act = [me, text, name] { copied.text = text, copied.name = name; if (me != nullptr) me->c.go.say("COPIED: " + name + " " + text); } });
    const int p = copied.text.isNotEmpty() ? q->nearest(copied.text) : -1;
    a.head.push_back({ .text = "PASTE", .act = [me, q, p]() mutable { if (me != nullptr) me->to(q, p); }, .dim = p < 0,
                       .why = copied.text.isEmpty() ? juce::String("NOTHING IS COPIED") : copied.text + " ISN'T ONE OF ITS VALUES" });
    const auto s = q->start();
    a.head.push_back({ .text = "AS IT CAME", .act = [me, q] { if (me != nullptr) { q->begin(); q->toStart(); q->end(); me->refresh(); } }, .dim = s.isEmpty() || s == text,
                       .why = s.isEmpty() ? "IT HAS NO VALUE TO GO BACK TO" : "IT IS AS IT CAME" });
    const int now = q->index();
    juce::StringArray kicks;             // (a list of the twenty kicks by their number, ATTACK FROM's and MORPH's: each with its name)
    const juce::String kickN("KICK ");
    if (l != nullptr && l->contains("KICK 20")) kicks = kicksNamed(k.c.proc);
    if (l != nullptr) for (int i = 0; i < l->size(); ++i) a.items.push_back({ .text = apart((*l)[i]), .right = kicks.isEmpty() || ! (*l)[i].startsWith(kickN) ? juce::String() : kicks[(*l)[i].getTrailingIntValue() - 1], .act = [me, q, i]() mutable { if (me != nullptr) me->to(q, i); }, .on = i == now });
    a.title = name;
    a.typed = [q](const juce::String& t) { return q->nearest(t); };
    return a;
}
void Control::listed(bool)
{
    if (now.state >= 2) { if (now.state == 2) c.go.say(v->why()); return; }
    const juce::Component::SafePointer<Control> me(this);
    auto q = v;
    v->whenListed([me, q, n = ++presses] { if (n == presses && me != nullptr && me->v == q && me->isShowing()) Menu::open(*me, me->written(), values(*me, q), &me->c.help); });
}
void Control::typing()
{
    if (field != nullptr) return;
    v->list();                           // (asked for: there when the number is written)
    field = std::make_unique<Field>(*this);
    dress(*field, 15.0f);
    field->setJustification(juce::Justification::centredRight);
    addAndMakeVisible(*field);
    resized();
    field->setText(now.text, false);
    field->selectAll();
    field->grabKeyboardFocus();
    c.help.over(*this, { said(), "Write it, with its unit or without.", {}, { "ENTER", "DOES IT", "ESC", "LEAVES IT", "TAB", "THE NEXT ONE" }, {} });
}
void Control::typed(const juce::String& s, int then)   // (then 2: the hand, or the keyboard, went elsewhere)
{
    if (field == nullptr) return;
    auto shut = [this, then] {
        const auto back = field->back;
        const bool mine = field->hasKeyboardFocus(true);
        field->setVisible(false);
        juce::MessageManager::callAsync([f = std::shared_ptr<Field>(field.release())] {});   // (it may be the one that called)
        if (mine) { if (back != nullptr && back->isShowing()) back->grabKeyboardFocus(); else giveAwayKeyboardFocus(); }
        tell();
        repaint();
    };
    if (s.trim().isEmpty() || s.trim() == now.text) shut();
    else {
        const auto* l = v->list();
        const int i = v->nearest(s);
        if (l == nullptr) {              // (its list isn't there yet: done when it is)
            const juce::Component::SafePointer<Control> me(this);
            auto q = v;
            v->whenListed([me, q, s]() mutable { if (me != nullptr) { if (const int j = q->nearest(s); j >= 0) me->to(q, j); } });
        } else if (i < 0) {
            c.go.say(s.trim().toUpperCase() + " ISN'T A VALUE OF " + said() + (l->size() > 1 ? ": " + (*l)[0] + " TO " + (*l)[l->size() - 1] : juce::String()), Tone::Bad);
            if (then == 2) { shut(); return; }
            field->over = false;
            field->setColour(juce::TextEditor::outlineColourId, col(Role::bad));
            field->setColour(juce::TextEditor::focusedOutlineColourId, col(Role::bad));
            field->selectAll();
            return;
        } else to(v, i);
        shut();
    }
    if (then != 1 && then != -1) return;
    // the next number of the part, as they stand in it
    if (auto* p = getParentComponent())
        for (int n = p->getNumChildComponents(), i0 = p->getIndexOfChildComponent(this), i = 1; i < n; ++i)
            if (auto* k = dynamic_cast<Control*>(p->getChildComponent(((i0 + then * i) % n + n) % n)); k != nullptr && k->isVisible() && k->now.state < 2 && ! k->opens() && k->pulls() && ! k->written().isEmpty() && isNumber(k->now.text)) { k->typing(); return; }
}
void Control::resized()
{
    if (field == nullptr) return;
    auto r = written();
    if (r.getWidth() < 54) r = r.withLeft(juce::jmax(0, r.getRight() - 54));
    if (r.getWidth() < 54) r = r.withWidth(juce::jmin(54, getWidth()));
    field->setBounds(r.withSizeKeepingCentre(r.getWidth(), juce::jmin(getHeight(), 24)));
}
void Control::lookAndFeelChanged() { if (field != nullptr) dress(*field, 15.0f); }
bool Control::keyPressed(const juce::KeyPress& k)
{
    if (! keyboard) return false;
    const int q = k.getKeyCode();
    int by = q == juce::KeyPress::upKey || q == juce::KeyPress::rightKey ? 1 : q == juce::KeyPress::downKey || q == juce::KeyPress::leftKey ? -1
           : q == juce::KeyPress::pageUpKey ? 10 : q == juce::KeyPress::pageDownKey ? -10 : 0;
    if (by != 0) {
        if (now.state < 2) { v->begin(); v->step(by); v->end(); refresh(); }
        return true;
    }
    if (q == juce::KeyPress::deleteKey || q == juce::KeyPress::backspaceKey) { v->begin(); v->toStart(); v->end(); refresh(); return true; }
    if (q == juce::KeyPress::returnKey) { if (opens() || ! isNumber(now.text)) listed(false); else typing(); return true; }
    return Touch::keyPressed(k);
}
std::unique_ptr<juce::AccessibilityHandler> Control::createAccessibilityHandler()
{
    struct Val : juce::AccessibilityValueInterface
    {
        Control& k;
        explicit Val(Control& q) : k(q) {}
        const juce::StringArray* list() const { return k.v->list(); }
        bool isReadOnly() const override { return k.now.state >= 2; }
        double getCurrentValue() const override { return list() != nullptr ? juce::jmax(0, k.v->index()) : juce::jmax(0.0f, k.v->at()); }
        juce::String getCurrentValueAsString() const override { return k.v->text(); }
        void setValue(double x) override { if (list() != nullptr) k.to(k.v, juce::roundToInt(x)); else { k.v->begin(); k.v->put((float) x); k.v->end(); k.refresh(); } }
        void setValueAsString(const juce::String& s) override { if (const int i = k.v->nearest(s); i >= 0) k.to(k.v, i); }
        AccessibleValueRange getRange() const override
        {
            if (const auto* l = list()) return { { 0.0, (double) juce::jmax(1, l->size() - 1) }, 1.0 };
            return { { 0.0, 1.0 }, 0.01 };
        }
    };
    struct Said : juce::AccessibilityHandler
    {
        Control& k;
        Said(Control& q, juce::AccessibilityActions a) : AccessibilityHandler(q, q.role(), std::move(a), Interfaces { std::make_unique<Val>(q) }), k(q) {}
        juce::String getTitle() const override { return k.said(); }
        juce::String getHelp() const override { return k.helpNow().sentence; }
        juce::AccessibleState getCurrentState() const override
        {
            auto s = AccessibilityHandler::getCurrentState();
            if (k.role() != juce::AccessibilityRole::toggleButton) return s;
            s = s.withCheckable();
            return k.now.text != "OFF" && k.v->index() != 0 ? s.withChecked() : s;
        }
    };
    juce::AccessibilityActions a;
    a.addAction(juce::AccessibilityActionType::press, [this] { pressed(); });
    a.addAction(juce::AccessibilityActionType::showMenu, [this] { listed(); });
    if (role() == juce::AccessibilityRole::toggleButton) a.addAction(juce::AccessibilityActionType::toggle, [this] { pressed(); });
    return std::make_unique<Said>(*this, std::move(a));
}

// ---- a dial ----
Dial::Dial(Ctx& cc, ValueRef q, Role r, Where w, bool n) : Control(cc, std::move(q), r), where(w), named(n) { setName("dial"); }
juce::Rectangle<int> Dial::round() const
{
    auto b = getLocalBounds();
    const int name = named && where != Beside ? 17 : 0;
    const int d = size > 0 ? size : where == Beside ? juce::jmin(b.getHeight(), b.getWidth()) : juce::jmin(b.getWidth(), b.getHeight() - name - (where == Under ? 18 : 0));
    if (where == Beside) return b.removeFromLeft(d).withSizeKeepingCentre(d, d);
    return { b.getCentreX() - d / 2, name, d, d };
}
juce::Rectangle<int> Dial::written() const
{
    const auto d = round();
    if (where == Beside) return getLocalBounds().withLeft(d.getRight() + 1).withTop(named ? getHeight() / 2 : 0);
    if (where == Under) return getLocalBounds().withTop(d.getBottom() - 1).withHeight(18);
    return d.withSizeKeepingCentre(d.getWidth() - 14, 20);
}
void Dial::paint(juce::Graphics& g)
{
    painted(*this);
    const auto d = round();
    const bool dim = off();
    const auto r = d.toFloat();
    if (over || down) { g.setColour(col(down ? Role::raised : Role::field)); g.fillEllipse(r.reduced(5.0f)); }
    // inside: the arc alone, its value where the needle would be
    if (where == Inside) {
        const float w = r.getWidth(), lw = w >= 64.0f ? 6.0f : 5.0f, q = w * 0.5f - lw * 0.5f - 0.5f, pi = juce::MathConstants<float>::pi, a0 = pi * 1.25f, a = a0 + pi * 1.5f * juce::jlimit(0.0f, 1.0f, now.at), m = now.two ? pi * 2.0f : a0;
        juce::Path p;
        p.addCentredArc(r.getCentreX(), r.getCentreY(), q, q, 0.0f, a0, pi * 2.75f, true);
        g.setColour(col(Role::rail));
        g.strokePath(p, juce::PathStrokeType(lw));
        p.clear();
        p.addCentredArc(r.getCentreX(), r.getCentreY(), q, q, 0.0f, juce::jmin(a, m) - (now.two ? 0.04f : 0.0f), juce::jmax(a, m) + 0.04f, true);
        g.setColour(dim ? col(Role::faint) : col(colour));
        if (now.at >= 0.0f) g.strokePath(p, juce::PathStrokeType(lw));
    } else dial(g, r, juce::jmax(0.0f, now.at), col(colour), now.two, dim);
    // its value, in full ink; OFF, or what isn't heard, dim
    const auto z = written().toFloat();
    const Role vc = dim ? Role::dim : Role::value;
    if (! isTyping()) {
        const float gap = named && where == Beside ? width(now.text, 14.0f, Bold) > z.getWidth() - 5.0f ? 1.0f : 3.0f : 0.0f, full = z.getWidth() - 2.0f - gap;
        const bool tight = where == Beside && width(now.text, 14.0f, Bold) > full;                 // (nine to a row: the last two pixels, 29 Dec 2026)
        const float w = tight ? full + 2.0f : full;
        const bool big = where == Beside && ! named;
        float s = where == Beside ? named ? d.getHeight() >= 48 ? 17.0f : 16.0f : d.getHeight() >= 48 ? 20.0f : 17.0f : where == Inside && d.getWidth() >= 64 ? 17.0f : 15.0f;
        while (s > (where == Beside ? 13.0f : 14.0f) && width(now.text, s, Bold) > w) s -= 1.0f;   // (14: "100%" ran into its dial in a narrow column, 29 Dec 2026)
        auto t = shortValue(now.text, w, s);
        // (29 Dec 2026: 449 alone, of what? Its unit against it and smaller letters come first)
        if (t.isNotEmpty() && now.text.containsChar(' ') && juce::CharacterFunctions::isDigit(t.getLastCharacter()) && ! juce::CharacterFunctions::isDigit(now.text.getLastCharacter()))
            for (const float q : { 14.0f, 13.0f }) if (const auto u = now.text.removeCharacters(" "); width(u, q, Bold) <= w) { t = u, s = q; break; }
        text(g, t, z.reduced(tight ? 0.0f : 1.0f, 0.0f).withTrimmedLeft(gap).translated(0.0f, named && where == Beside ? -1.0f : 0.0f), s, Bold, vc, big || where != Beside ? juce::Justification::centred : juce::Justification::centredLeft);
    }
    if (named) {
        const auto nz = where == Beside ? z.withY(0.0f).withHeight((float) getHeight() * 0.5f).translated(1.0f, 1.0f).withTrimmedLeft(3.0f) : getLocalBounds().toFloat().withHeight(16.0f);
        text(g, called(nz.getWidth(), 14.0f, Bold), nz, 14.0f, Bold, dim ? Role::mid : colour == Role::ink ? Role::ink : colour, where == Beside ? juce::Justification::centredLeft : juce::Justification::centred);
    }
    if (ringed()) ring(g, getLocalBounds().toFloat());
}

// ---- a line ----
static void lineOf(juce::Graphics& g, juce::Rectangle<float> r, bool lit, bool hover, bool held)
{
    if (! lit && ! hover && ! held) return;
    g.setColour(col(lit || held ? Role::raised : Role::field));
    g.fillRoundedRectangle(r.withTrimmedBottom(1.0f), 2.0f);
}
Line::Line(Ctx& cc, ValueRef q, Role r) : Control(cc, std::move(q), r) { setName("line"); }
juce::Rectangle<int> Line::written() const
{
    const int w = juce::jmax(40, juce::roundToInt(width(now.text, 15.0f, Bold)) + 10);
    return getLocalBounds().withLeft(juce::jmax(0, getWidth() - w));
}
void Line::paint(juce::Graphics& g)
{
    painted(*this);
    // (4 pixels of its own at each side: what lights when a hand is on it)
    const auto r = getLocalBounds().toFloat(), in = r.reduced(4.0f, 0.0f);
    const bool dim = off();
    lineOf(g, r, lit, over, down);
    const auto z = in.withTrimmedBottom(2.0f);
    float vw = width(now.text, 15.0f, Bold);
    juce::String t = now.text, n = called(in.getWidth() - vw - 4.0f, 13.0f, Medium);
    if (const auto a = apart(t); width(n, 13.0f, Medium) + width(a, 15.0f, Bold) + 6.0f <= in.getWidth()) t = a, vw = width(a, 15.0f, Bold);
    if (width(n, 13.0f, Medium) + vw + 3.0f > in.getWidth()) { t = shortValue(t, in.getWidth() - width(n, 13.0f, Medium) - 3.0f, 15.0f); vw = width(t, 15.0f, Bold); n = called(in.getWidth() - vw - 3.0f, 13.0f, Medium); }
    if (width(n, 13.0f, Medium) + vw <= in.getWidth() + 0.5f) text(g, n, z, 13.0f, Medium, Role::mid);   // (no room for both: its name at the foot)
    if (! isTyping()) text(g, t, z, 15.0f, Bold, dim ? Role::dim : Role::value, juce::Justification::centredRight);
    if (now.at >= 0.0f) railed(g, in, now.at, dim ? col(Role::faint) : col(colour), now.two);
    if (ringed()) ring(g, r);
}

// ---- a value picked in a list ----
Pick::Pick(Ctx& cc, ValueRef q, Kind k, Role r) : Control(cc, std::move(q), r), kind(k) { setName("pick"); }
void Pick::click(const juce::MouseEvent& e) { if (open && now.state < 2) open(*this); else Control::click(e); }
// (another list in place of its own: the right click's too. KIT's gave the numbers without their names, a rhythm's one empty line, 29 Dec 2026)
void Pick::right(const juce::MouseEvent& e) { if (open && now.state < 2) open(*this); else Control::right(e); }
void Pick::paint(juce::Graphics& g)
{
    painted(*this);
    const auto r = getLocalBounds().toFloat();
    const bool dim = off();
    auto in = r.reduced(kind == Boxed ? 8.0f : 4.0f, 0.0f);
    if (kind == Boxed) face(g, r, { .over = over, .down = down, .edge = lit ? Role::value : Role::line }); else { lineOf(g, r, lit, over, down); in = in.withTrimmedBottom(2.0f); }
    icon(g, Icon::down, juce::Rectangle<float>(in.getRight() - (kind == Boxed ? 6.0f : 7.0f), std::round(in.getCentreY()) - 2.0f, kind == Boxed ? 8.0f : 7.0f, 5.0f), col(now.state >= 2 ? Role::faint : Role::dim));
    in = in.withTrimmedRight(11.0f);
    const float vw = width(now.text, size, Bold);
    const bool alone = names.size() == 1 && names[0].isEmpty();   // (no name: the title beside it says it)
    const auto n = alone ? juce::String() : called(in.getWidth() - vw - 4.0f, 13.0f, kind == Boxed ? Semi : Medium);
    const float nw = n.isEmpty() ? 0.0f : width(n, 13.0f, kind == Boxed ? Semi : Medium) + 4.0f;
    const bool both = nw + vw <= in.getWidth() + 0.5f;   // (a short column: the value alone, its name at the foot)
    if (both) text(g, n, in, 13.0f, kind == Boxed ? Semi : Medium, Role::mid);
    float vs = size;                     // (its letters a little smaller before any of them goes)
    if (! both) while (vs > 13.0f && width(shortValue(now.text, in.getWidth(), vs), vs, Bold) > in.getWidth()) vs = juce::jmax(13.0f, vs - 1.0f);
    text(g, both ? shortValue(now.text, in.getWidth() - nw, size) : cut(shortValue(now.text, in.getWidth(), vs), in.getWidth(), vs, Bold), in, vs, Bold, dim ? Role::dim : Role::value, n.isEmpty() || ! both ? juce::Justification::centredLeft : juce::Justification::centredRight);
    if (ringed()) ring(g, r);
}

// ---- all its answers in sight ----
Choice::Choice(Ctx& cc, ValueRef q, const juce::String& l) : Control(cc, std::move(q)), label(l) { setName("choice"); if (label.isEmpty()) labelWidth = 0; }
Control::Shown Choice::read()
{
    auto s = Control::read();
    if (const auto* l = v->list(); l != nullptr && *l != all) {
        all = *l;
        layout(getWidth(), true);
        repaint();
    }
    return s;
}
int Choice::layout(int w, bool keep)
{
    const auto& W = words.isEmpty() ? all : words;
    const int n = W.size(), room = juce::jmax(20, w - labelWidth), gap = 2;
    std::vector<float> tw;
    for (auto& s : W) tw.push_back(width(s, size, Bold));
    const float pad = even ? 9.0f : 18.0f;   // (the least around a word)
    // as few rows as hold them, then as even as can be
    auto rowsOf = [&](float limit, std::vector<int>* cut) {
        int rows = 1;
        float x = 0.0f;
        for (int i = 0; i < n; ++i) {
            const float q = tw[(size_t) i] + pad;
            if (x > 0.0f && x + q > limit) { ++rows; x = 0.0f; if (cut != nullptr) cut->push_back(i); }
            x += q + (float) gap;
        }
        return rows;
    };
    int rows = n > 0 ? rowsOf((float) room, nullptr) : 1;
    if (! keep) return juce::jmin(rows, most);
    cells.clear(), ids.clear();
    for (int i = 0; i < n; ++i) ids.push_back(i);
    std::vector<int> cut;
    if (rows > most) {                   // no room for each: those that go in, the present one among them, then ALL
        const float all1 = width("ALL", size, Bold) + pad + 12.0f;
        std::vector<int> in;
        float x = 0.0f;
        int r = 1;
        const int cur = v->index();
        for (int i = 0; i < n; ++i) {
            const float q = tw[(size_t) i] + pad, end = r == most ? (float) room - all1 - (float) gap : (float) room;
            if (x > 0.0f && x + q > end) { if (r == most) break; ++r; x = 0.0f; cut.push_back((int) in.size()); }
            in.push_back(i);
            x += q + (float) gap;
        }
        if (cur >= 0 && std::find(in.begin(), in.end(), cur) == in.end() && ! in.empty()) {
            while (in.size() > 1 && x - tw[(size_t) in.back()] + tw[(size_t) cur] > (float) room - all1) { x -= tw[(size_t) in.back()] + pad + (float) gap; in.pop_back(); }
            in.back() = cur;
        }
        in.push_back(-1);
        ids = in;
        rows = r;
    } else if (rows > 1) {
        float lo = (float) room * 0.3f, hi = (float) room;
        for (int k = 0; k < 14; ++k) { const float m = (lo + hi) * 0.5f; if (rowsOf(m, nullptr) <= rows) hi = m; else lo = m; }
        rowsOf(hi, &cut);
    }
    cut.push_back((int) ids.size());
    int i = 0, y = 0;
    for (const int e : cut) {
        float sum = 0.0f;
        auto wd = [&](int j) { const int id = ids[(size_t) j]; return id < 0 ? width("ALL", size, Bold) + 12.0f : tw[(size_t) id]; };
        for (int j = i; j < e; ++j) sum += wd(j);
        const float extra = even ? ((float) (room + gap) - sum) / (float) juce::jmax(1, e - i) : pad + (float) gap;
        float x = (float) labelWidth;
        for (; i < e; ++i) {
            const int a = juce::roundToInt(x);
            x += wd(i) + extra;
            cells.push_back({ a, y, juce::roundToInt(x) - gap - a, row });
        }
        y += row + gap;
    }
    return rows;
}
int Choice::wantedHeight(int w) { if (all.isEmpty()) refresh(); return layout(w, false) * (row + 2) - 2; }
juce::Rectangle<int> Choice::cell(int i) const { for (size_t k = 0; k < ids.size(); ++k) if (ids[k] == i) return cells[k]; return {}; }
void Choice::resized() { layout(getWidth(), true); }
int Choice::hit(juce::Point<int> p) const { for (size_t k = 0; k < cells.size(); ++k) if (cells[k].contains(p)) return (int) k; return -1; }
void Choice::paint(juce::Graphics& g)
{
    painted(*this);
    if (label.isNotEmpty()) text(g, label, { 6.0f, 0.0f, (float) labelWidth, (float) row }, 14.0f, Bold, Role::ink);
    const auto& W = words.isEmpty() ? all : words;
    const int cur = v->index();
    for (size_t k = 0; k < cells.size(); ++k) {
        const auto r = cells[k].toFloat();
        const int id = ids[k];
        const bool on = id >= 0 && id == cur, ho = under == (int) k;
        auto ink = face(g, r, { .on = on, .over = ho, .down = down && ho, .dim = now.state >= 2, .fill = Role::card, .edge = Role::raised });
        if (! on && ! ho && now.state < 2) ink = col(Role::mid);
        if (id < 0) {
            text(g, "ALL", r.withTrimmedRight(12.0f), size, Bold, ink, juce::Justification::centred);
            icon(g, Icon::down, { r.getCentreX() + 6.0f, std::round(r.getCentreY()) - 2.0f, 7.0f, 5.0f }, ink);
        } else text(g, W[id], r, size, Bold, ink, juce::Justification::centred);
    }
    if (ringed()) ring(g, getLocalBounds().toFloat().withTrimmedLeft((float) juce::jmax(0, labelWidth - 3)));
}
void Choice::mouseMove(const juce::MouseEvent& e) { if (const int h = hit(e.getPosition()); h != under) { under = h; repaint(); } }
void Choice::mouseExit(const juce::MouseEvent& e) { under = -1; Touch::mouseExit(e); }
void Choice::click(const juce::MouseEvent& e)
{
    if (now.state >= 2) { Control::click(e); return; }
    const int h = hit(e.getPosition());
    if (h < 0) return;
    if (ids[(size_t) h] < 0) { listed(false); return; }
    to(v, ids[(size_t) h]);
    repaint();
}

// ---- on or off ----
Switch::Switch(Ctx& cc, ValueRef q, float s) : Control(cc, std::move(q)), size(s) { setName("switch"); }
bool Switch::on() { const auto t = v->text(); return t != "OFF" && (t == "ON" || v->index() != 0); }
void Switch::click(const juce::MouseEvent& e)
{
    if (now.state >= 2) { Control::click(e); return; }
    v->begin();
    const auto* l = v->list();
    if (l != nullptr && l->size() == 2) v->set(1 - juce::jmax(0, v->index())); else v->step(on() ? -1 : 1);
    v->end();
    refresh();
}
void Switch::paint(juce::Graphics& g)
{
    painted(*this);
    const auto r = getLocalBounds().toFloat();
    const bool b = on();
    const auto q = juce::Rectangle<float>(3.0f, std::round(r.getCentreY()) - 4.0f, 8.0f, 8.0f);
    lineOf(g, r, false, over, down);
    g.setColour(col(b ? colour : over ? Role::mid : Role::dim));
    if (b) g.fillRoundedRectangle(q, 2.0f); else g.drawRoundedRectangle(q.reduced(0.5f), 2.0f, 1.0f);
    const auto t = r.withTrimmedLeft(16.0f);
    text(g, called(t.getWidth(), size, Bold), t, size, Bold, b ? colour : Role::mid);
    if (ringed()) ring(g, r);
}

// ---- a level ----
Level::Level(Ctx& cc, ValueRef q, Role r, bool up) : Control(cc, std::move(q), r), upright(up)
{
    setName("level");
    peak.setName("level heard");
    peak.setOpaque(true);
    peak.draw = [this](juce::Graphics& g, juce::Rectangle<float> z) {
        const float w = z.getWidth(), h = z.getHeight(), at = juce::jlimit(0.0f, 1.0f, now.at);
        const bool lane = onFill != Role::N;
        const auto full = lane ? shade(col(onFill), 0.38f) : wash(colour, 0.4f), none = lane ? shade(col(onFill), 0.16f) : col(Role::card);
        g.fillAll(none);
        g.setColour(full);
        if (upright) g.fillRect(0.0f, std::round(h * (1.0f - at)), w, h); else g.fillRect(0.0f, 0.0f, juce::jmax(0.0f, std::round((w + 4.0f) * at) - 2.0f), h);
        g.setColour(lane ? win::over(col(onFill)) : mix(col(colour), col(Role::value), 0.35f));
        if (upright) g.fillRect(0.0f, std::round(h * (1.0f - hv)), w, h); else g.fillRect(0.0f, 0.0f, std::round(w * hv), h);
    };
    peak.setVisible(false);              // (until something is heard of it)
    addChildComponent(peak);
}
juce::Rectangle<int> Level::track() const
{
    if (upright) return getLocalBounds().withTrimmedBottom(valueWidth > 0 ? 18 : 0);
    return getLocalBounds().withTrimmedRight(valueWidth > 0 ? valueWidth + 3 : 0);
}
juce::Rectangle<int> Level::written() const
{
    if (valueWidth <= 0) return {};
    return upright ? getLocalBounds().withTop(getHeight() - 17) : getLocalBounds().withLeft(track().getRight() + 1);
}
float Level::reach(int) const { return (float) (upright ? track().getHeight() : track().getWidth()); }
void Level::resized()
{
    const auto t = track();
    peak.setBounds(upright ? t.withWidth(3).translated(1, 0).reduced(0, 2) : t.withHeight(2).translated(0, 1).reduced(2, 0));
    Control::resized();
}
void Level::heard(float p)
{
    p = juce::jlimit(0.0f, 1.0f, p);
    const int len = upright ? peak.getHeight() : peak.getWidth(), a = juce::roundToInt(hv * (float) len), b = juce::roundToInt(p * (float) len);
    hv = p;
    if (a == b) return;
    if (! peak.isVisible()) { peak.setVisible(true); return; }
    if (upright) peak.repaint(0, len - juce::jmax(a, b), peak.getWidth(), std::abs(a - b)); else peak.repaint(juce::jmin(a, b), 0, std::abs(a - b), peak.getHeight());
}
void Level::paint(juce::Graphics& g)
{
    painted(*this);
    const bool lane = onFill != Role::N, dim = off();
    const auto t = track().toFloat();
    const Role c0 = dim ? Role::faint : colour;
    if (upright) {
        const float at = juce::jlimit(0.0f, 1.0f, now.at), h = std::round(t.getHeight() * at), y = t.getBottom() - h;
        g.setColour(col(Role::card));
        g.fillRoundedRectangle(t, 2.0f);
        g.setColour(wash(c0, 0.4f));
        g.fillRoundedRectangle(t.withTop(y), 2.0f);
        g.setColour(col(c0));
        g.fillRect(t.getX(), juce::jmin(y, t.getBottom() - 3.0f), t.getWidth(), 3.0f);
    } else level(g, t, juce::jmax(0.0f, now.at), c0, names.isEmpty() ? juce::String() : called(t.getWidth() - 7.0f, 13.0f, Semi), lane ? col(onFill) : juce::Colour());
    if (over || down) { g.setColour(lane ? win::over(col(onFill)).withAlpha(0.6f) : col(down ? Role::value : Role::heldLine)); g.drawRoundedRectangle(t.reduced(0.5f), 2.0f, 1.0f); }
    if (valueWidth > 0 && ! isTyping()) {
        const auto z = written().toFloat();
        const float s = getHeight() < 19 ? 14.0f : 15.0f;
        const auto ink = lane ? win::over(col(onFill)) : col(dim ? Role::dim : Role::value);
        text(g, shortValue(now.text, z.getWidth(), s), z, s, Bold, ink, upright ? juce::Justification::centred : juce::Justification::centredRight);
    }
    if (ringed()) ring(g, getLocalBounds().toFloat());
}

// ---- a handle on a picture ----
Handle::Handle(Ctx& cc, ValueRef x, ValueRef y, Role r, Shape s) : Control(cc, x != nullptr ? x : y, r), up(x != nullptr ? y : nullptr), shape(s), side(x != nullptr)
{
    setName("handle");
}
// (29 Dec 2026: the window shut on a hand that pulls: its second setting is let go too, else UNDO waits for the hand for ever and all that follows is one step)
Handle::~Handle() { if (pulled && up != nullptr) up->end(); }
Control::Shown Handle::read()
{
    auto s = Control::read();
    if (up != nullptr) { s.text += "  " + up->text(); s.at = s.at * 0.5f + up->at() * 0.25f; }
    return s;
}
juce::Point<float> Handle::middle() const { return (pulled && ! where ? hand : where ? where() : juce::Point<float>()) - getPosition().toFloat(); }
void Handle::place()
{
    if (! where || getParentComponent() == nullptr) return;
    const auto p = where();
    auto r = juce::Rectangle<float>(p.x, p.y, 0.0f, 0.0f).expanded(shape == Bar ? 11.0f : 12.0f, shape == Bar ? 22.0f : 12.0f);
    if (spot.em > 0.0f) {                // (the clear window's)
        r = juce::Rectangle<float>(p.x, p.y, 0.0f, 0.0f).expanded(16.0f).getUnion(spot.at.translated(p.x, p.y));
        if (pulled) r = r.getUnion(said_().translated(p.x, p.y));
        setBounds(r.getSmallestIntegerContainer());
        repaint();
        return;
    }
    if (stem >= 0) r = r.withTop(juce::jmin(r.getY(), (float) stem));
    if (foot >= 0) r = r.withBottom(juce::jmax(r.getBottom(), (float) foot));
    if (pulled) {                        // (its box of words beside it, inside the picture)
        const float w = width(words.isNotEmpty() ? words : v->text(), 14.0f, Bold) + 26.0f, all = (float) getParentWidth();
        r = (p.x + w + 4.0f < all && ! before) || p.x - w < 0.0f ? r.withRight(juce::jmax(r.getRight(), p.x + w)) : r.withLeft(juce::jmin(r.getX(), p.x - w));
    }
    setBounds(r.getSmallestIntegerContainer());
    repaint();
}
// (the words of the value under a hand, where the name was; on its other side when the picture ends there)
juce::Rectangle<float> Handle::said_() const
{
    const auto w = words.isNotEmpty() ? words : v->text();
    const float ww = width(w, spot.em, Bold) + spot.em * 0.9f, h = spot.em * 1.35f;
    const bool left = spot.at.getX() < 0.0f;
    const float x = where ? where().x : 0.0f, all = (float) getParentWidth();
    const bool l = left ? x - 20.0f - ww >= 0.0f : x + 20.0f + ww > all;
    return { l ? -20.0f - ww : 20.0f, spot.at.isEmpty() ? -h * 0.5f : spot.at.getCentreY() - h * 0.5f, ww, h };
}
bool Handle::hitTest(int x, int y)
{
    const auto m = middle();
    if (spot.em > 0.0f) return juce::Point<float>((float) x, (float) y).getDistanceFrom(m) <= 15.0f || spot.at.translated(m.x, m.y).contains((float) x, (float) y);
    const float dx = std::abs((float) x - m.x), dy = std::abs((float) y - m.y);
    return shape == Bar ? dx <= 9.0f && (dy <= 21.0f || (float) y >= m.y - (stem >= 0 ? 4000.0f : 21.0f)) && dx <= (dy <= 21.0f ? 9.0f : 5.0f) : dx * dx + dy * dy <= 121.0f;
}
void Handle::paint(juce::Graphics& g)
{
    painted(*this);
    const auto m = middle();
    const auto c0 = col(colour == Role::ink ? Role::value : colour), k = juce::Colour(0xff0b0b0a);
    if (spot.em > 0.0f) {
        auto disc = [&](float r) { g.fillEllipse(m.x - r, m.y - r, 2.0f * r, 2.0f * r); };
        const float more = over || down ? 1.5f : 0.0f;
        g.setColour(c0); disc(14.0f + more);
        g.setColour(k); disc(12.0f + more);
        g.setColour(c0); disc(8.0f + more);
        const auto b = (pulled ? said_() : spot.at).translated(m.x, m.y);
        if (! b.isEmpty()) {
            g.setColour(k); g.fillRoundedRectangle(b, 4.0f);
            text(g, pulled ? words.isNotEmpty() ? words : v->text() : spot.tag, b, spot.em, Bold, juce::Colour(0xfff4efe4), juce::Justification::centred);
        }
        if (ringed()) ring(g, juce::Rectangle<float>(m.x, m.y, 0.0f, 0.0f).expanded(15.0f));
        return;
    }
    auto rod = [&](float y0, float y1) {
        const float w = shape == Bar ? 2.0f : 1.0f, x = shape == Bar ? std::round(m.x) - 1.0f : std::round(m.x);
        if (y1 - y0 < 1.0f) return;
        g.setColour(k.withAlpha(0.7f)); g.fillRect(x - 1.0f, y0, w + 2.0f, y1 - y0);
        g.setColour(c0); g.fillRect(x, y0, w, y1 - y0);
    };
    if (stem >= 0) rod((float) (stem - getY()), m.y);
    if (foot >= 0) rod(m.y, (float) (foot - getY()));
    if (shape == Bar) bar(g, std::round(m.x), m.y, c0);
    else if (shape == Ring) hook(g, m, c0, over || down);
    else {
        juce::Path p;
        const float r = over || down ? 8.5f : 7.0f;
        p.addQuadrilateral(m.x, m.y - r - 2.5f, m.x + r + 2.5f, m.y, m.x, m.y + r + 2.5f, m.x - r - 2.5f, m.y);
        g.setColour(k); g.fillPath(p);
        p.clear();
        p.addQuadrilateral(m.x, m.y - r, m.x + r, m.y, m.x, m.y + r, m.x - r, m.y);
        g.setColour(c0); g.fillPath(p);
    }
    if (pulled) {
        const auto w = words.isNotEmpty() ? words : v->text();
        const float tw = width(w, 14.0f, Bold) + 10.0f;
        const float x = (float) getWidth() - m.x > m.x ? m.x + 14.0f : m.x - 14.0f - tw;
        const juce::Rectangle<float> b(x, m.y - 10.0f, tw, 20.0f);
        box(g, b, Role::well, Role::line);
        text(g, w, b, 14.0f, Bold, Role::value, juce::Justification::centred);
    }
    if (ringed()) ring(g, juce::Rectangle<float>(m.x, m.y, 0.0f, 0.0f).expanded(12.0f, shape == Bar ? 22.0f : 12.0f));
}
Help Handle::helpNow()
{
    auto h = Control::helpNow();
    if (up != nullptr) { h.value = v->text() + "   " + up->text(); if (names.isEmpty()) h.name = (part.isEmpty() ? juce::String() : part + ", ") + v->name() + ", " + up->name(); }
    if (h.key.size() >= 2 && h.key[0] != "DOUBLE CLICK") h.key.removeRange(0, 2);
    h.key.insert(0, "PULL");
    h.key.insert(1, side && up != nullptr ? "BOTH WAYS" : side ? "SIDEWAYS" : "UP AND DOWN");
    return h;
}
void Handle::pull(const juce::MouseEvent& e)
{
    auto* pic = getParentComponent();
    if (pic == nullptr) return;
    const auto at = e.getEventRelativeTo(pic).position;
    if (! pulled) {
        if (now.state >= 2) { Control::pull(e); return; }
        lastAt = e.getEventRelativeTo(pic).mouseDownPosition;
        hand = where ? where() : lastAt;
        grab();
        if (up != nullptr) up->begin();
        pulled = true;
        above = pic->getChildComponent(pic->getIndexOfChildComponent(this) + 1);
        toFront(false);
    }
    const auto d = (at - lastAt) * (e.mods.isShiftDown() ? 0.1f : 1.0f);
    lastAt = at;
    const auto was = hand;
    hand = pic->getLocalBounds().toFloat().getConstrainedPoint(hand + d);
    auto turn = [&](Value& q, const std::function<float(juce::Point<float>)>& f, float by) {
        const float g0 = q.at(), g1 = juce::jlimit(0.0f, 1.0f, f ? f(hand) : juce::jmax(0.0f, g0) + by / 200.0f);
        if (std::abs(g1 - g0) > 0.0001f) q.put(g1);
    };
    if (side) { if (std::abs(hand.x - was.x) > 0.0f || toX) turn(*v, toX, hand.x - was.x); if (up != nullptr) turn(*up, toY, was.y - hand.y); }
    else turn(*v, toY, was.y - hand.y);
    if (onPull) onPull(hand);
    refresh();
    place();
    tell();
}
void Handle::letGo(const juce::MouseEvent&)
{
    if (! std::exchange(pulled, false)) return;
    if (above != nullptr && above->getParentComponent() == getParentComponent()) toBehind(above.getComponent());
    above = nullptr;
    drop();
    if (up != nullptr) up->end();
    if (onPull) onPull(hand);
    refresh();
    place();
}
void Handle::twice(const juce::MouseEvent& e)
{
    if (up != nullptr) { up->begin(); up->toStart(); up->end(); }
    Control::twice(e);
    place();
}
void Handle::right(const juce::MouseEvent& e)
{
    if (up == nullptr) { Control::right(e); return; }
    MenuAsk a;
    a.title = said();
    for (auto q : { v, up }) a.items.push_back({ .text = q->name(), .right = apart(q->text()), .later = [this, q] { return values(*this, q).items; } });
    v->list(), up->list();
    a.items.push_back({ .text = "AS IT CAME", .act = [this, e] { twice(e); }, .rule = true });
    const auto m = middle().toInt();
    Menu::open(*this, { m.x - 8, m.y - 8, 16, 16 }, std::move(a), &c.help);
}
bool Handle::keyPressed(const juce::KeyPress& k)
{
    if (keyboard && up != nullptr && (k.isKeyCode(juce::KeyPress::upKey) || k.isKeyCode(juce::KeyPress::downKey))) {
        up->begin(); up->step(k.isKeyCode(juce::KeyPress::upKey) ? 1 : -1); up->end();
        refresh();
        return true;
    }
    return Control::keyPressed(k);
}

// ---- things that act ----
Button::Button(Ctx& cc, const juce::String& w, std::function<void()> f) : Touch(cc), words(w) { setName("button"); onClick = std::move(f); help.name = w; }
Button::Button(Ctx& cc, Icon i, const juce::String& w, std::function<void()> f) : Touch(cc), words(w), signed_(true), sign(i) { setName("button"); onClick = std::move(f); help.name = w; }
void Button::nothing(const juce::String& s) { if (none == s) return; none = s; face.dim = s.isNotEmpty(); repaint(); tell(); }
Help Button::helpNow() { auto h = help; if (none.isNotEmpty()) h.why = none; return h; }
juce::String Button::said() { return help.name.isNotEmpty() ? help.name : words[0]; }
void Button::click(const juce::MouseEvent&) { if (none.isNotEmpty()) c.go.say(none); else if (onClick) { const auto f = onClick; f(); } }
void Button::mouseDown(const juce::MouseEvent& e) { Touch::mouseDown(e); if (down && onHold && none.isEmpty()) onHold(true); }
void Button::letGo(const juce::MouseEvent&) { if (onHold && none.isEmpty()) onHold(false); }
int Button::wantedWidth() const
{
    const int w = words[0].isEmpty() ? 0 : juce::roundToInt(std::ceil(width(words[0], size, Bold)));
    const int s = signed_ ? juce::roundToInt(iconIn(sign, {}).getWidth()) + (w > 0 ? 6 : 0) : 0;
    return w + s + 16;
}
void Button::paint(juce::Graphics& g)
{
    painted(*this);
    const auto r = getLocalBounds().toFloat();
    auto f = face;
    f.over = over, f.down = down, f.focus = ringed();
    const auto ink = win::face(g, r, f);
    const auto s0 = iconIn(sign, r);
    const float sw = signed_ ? s0.getWidth() : 0.0f, room = r.getWidth() - 8.0f - (signed_ ? sw + 6.0f : 0.0f);
    const auto w = fit(words, room, size, Bold);
    if (! signed_) { text(g, w, r, size, Bold, ink, juce::Justification::centred); return; }
    const float tw = w.isEmpty() ? 0.0f : width(w, size, Bold), x = std::round((r.getWidth() - sw - (tw > 0.0f ? 6.0f + tw : 0.0f)) * 0.5f);
    icon(g, sign, s0.withX(x), f.dim || signColour == Role::N ? ink : col(signColour));
    if (tw > 0.0f) text(g, w, r.withLeft(x + sw + 6.0f), size, Bold, ink);
}

Tabs::Tabs(Ctx& cc, const juce::StringArray& n, std::function<void(int)> f) : Touch(cc), names(n), pick(std::move(f)) { setName("tabs"); }
juce::Rectangle<int> Tabs::cell(int i) const
{
    float sum = 0.0f, x = 0.0f;
    for (auto& s : names) sum += width(s, size, Bold);
    const float each = ((float) getWidth() - sum) / (float) juce::jmax(1, names.size());
    for (int k = 0; k < i; ++k) x += width(names[k], size, Bold) + each;
    const int a = juce::roundToInt(x);
    return { a, 0, juce::roundToInt(x + width(names[i], size, Bold) + each) - a, getHeight() };
}
void Tabs::paint(juce::Graphics& g)
{
    painted(*this);
    for (int i = 0; i < names.size(); ++i) {
        const auto r = cell(i).toFloat();
        text(g, names[i], r.withTrimmedBottom(2.0f), size, Bold, i == at ? Role::value : i == under ? Role::ink : Role::dim, juce::Justification::centred);
        if (i == at || i == under) { g.setColour(col(i == at ? Role::ink : Role::line)); g.fillRect(r.getX() + 2.0f, r.getBottom() - 3.0f, r.getWidth() - 4.0f, 2.0f); }
    }
    if (ringed()) ring(g, getLocalBounds().toFloat());
}
void Tabs::mouseMove(const juce::MouseEvent& e) { int h = -1; for (int i = 0; i < names.size(); ++i) if (cell(i).contains(e.getPosition())) h = i; if (h != under) { under = h; repaint(); } }
void Tabs::mouseExit(const juce::MouseEvent& e) { under = -1; Touch::mouseExit(e); }
void Tabs::click(const juce::MouseEvent& e) { for (int i = 0; i < names.size(); ++i) if (cell(i).contains(e.getPosition())) { if (i != at) { show(i); if (pick) pick(i); } return; } }
bool Tabs::keyPressed(const juce::KeyPress& k)
{
    const int by = k.isKeyCode(juce::KeyPress::rightKey) ? 1 : k.isKeyCode(juce::KeyPress::leftKey) ? -1 : 0;
    if (! keyboard || by == 0 || names.isEmpty()) return Touch::keyPressed(k);
    show((at + by + names.size()) % names.size());
    if (pick) pick(at);
    return true;
}

struct Stepper::Again : juce::Timer      // (only while it is held)
{
    std::function<void()> f;
    void timerCallback() override { startTimer(70); f(); }
};
Stepper::Stepper(Ctx& cc, const juce::String& n, std::function<void(int)> f, Signs s) : Touch(cc), name(n), by(std::move(f)), signs(s), again(std::make_unique<Again>())
{
    setName("stepper");
    help.name = n;
}
Stepper::~Stepper() = default;
int Stepper::wantedWidth() const { return juce::roundToInt(std::ceil(width(name, before ? 13.0f : 15.0f, before ? Semi : Bold))) + (before ? 4 + 44 : 58); }
juce::Rectangle<int> Stepper::side(bool plus) const
{
    const auto b = getLocalBounds();
    if (before) return { b.getRight() - (plus ? 21 : 44), 0, 21, b.getHeight() };
    return plus ? b.withLeft(b.getRight() - 22) : b.withWidth(22);
}
void Stepper::paint(juce::Graphics& g)
{
    painted(*this);
    for (const bool plus : { false, true }) {
        const auto r = side(plus).toFloat();
        const bool u = under == (plus ? 1 : -1);
        const auto ink = win::face(g, r, { .over = u, .down = u && down });
        const Icon i = signs == Arrows ? plus ? Icon::right : Icon::left : plus ? Icon::plus : Icon::minus;
        icon(g, i, iconIn(i, r), ink);
    }
    const auto b = getLocalBounds().toFloat();
    if (before) text(g, name, b, 13.0f, Semi, Role::mid); else text(g, name, b.reduced(24.0f, 0.0f), 15.0f, Bold, Role::value, juce::Justification::centred);
    if (ringed()) ring(g, b);
}
void Stepper::mouseMove(const juce::MouseEvent& e) { const int u = side(true).contains(e.getPosition()) ? 1 : side(false).contains(e.getPosition()) ? -1 : 0; if (u != under) { under = u; repaint(); } }
void Stepper::mouseExit(const juce::MouseEvent& e) { under = 0; Touch::mouseExit(e); }
void Stepper::mouseDown(const juce::MouseEvent& e)
{
    Touch::mouseDown(e);
    mouseMove(e);
    if (! down || under == 0) return;
    again->f = [this, n = under] { by(n); };
    again->startTimer(380);
    by(under);                           // (at the press: a step is immediate)
}
void Stepper::letGo(const juce::MouseEvent&) { again->stopTimer(); }
bool Stepper::keyPressed(const juce::KeyPress& k)
{
    const int n = k.isKeyCode(juce::KeyPress::rightKey) || k.isKeyCode(juce::KeyPress::upKey) ? 1 : k.isKeyCode(juce::KeyPress::leftKey) || k.isKeyCode(juce::KeyPress::downKey) ? -1 : 0;
    if (! keyboard || n == 0) return Touch::keyPressed(k);
    by(n);
    return true;
}

// ---- words written ----
void dress(juce::TextEditor& t, float size, int weight)
{
    const auto f = font(size, weight);
    t.setColour(juce::TextEditor::backgroundColourId, col(Role::well));
    t.setColour(juce::TextEditor::textColourId, col(Role::value));
    t.setColour(juce::TextEditor::highlightColourId, col(Role::held));
    t.setColour(juce::TextEditor::highlightedTextColourId, col(Role::value));
    t.setColour(juce::TextEditor::outlineColourId, col(Role::heldLine));
    t.setColour(juce::TextEditor::focusedOutlineColourId, col(Role::value));
    t.setColour(juce::CaretComponent::caretColourId, col(Role::value));
    t.setFont(f);
    t.applyFontToAllText(f);
    t.applyColourToAllText(col(Role::value));
    t.setIndents(4, 0);
    t.setJustification(juce::Justification::centredLeft);
    t.setPopupMenuEnabled(false);
    t.setSelectAllWhenFocused(true);
    t.setScrollbarsShown(false);
}
Name::Name(Ctx& cc, float s, int w, Role r) : Touch(cc), size(s), weight(w), colour(r) { setName("name"); }
void Name::set(const juce::String& s) { if (t != s) { t = s; repaint(); } }
void Name::rename()
{
    if (! onRename || field != nullptr) return;
    struct Field : juce::TextEditor { std::unique_ptr<Elsewhere> away; };
    auto made = std::make_unique<Field>();
    auto& f = *made;
    auto& away = made->away;
    field = std::move(made);
    dress(f, size, weight);
    f.setInputRestrictions(most);
    addAndMakeVisible(f);
    resized();
    f.setText(t, false);
    auto done = [this](bool keep) {
        if (field == nullptr) return;
        const auto s = field->getText().trim();
        auto* gone = field.release();
        gone->onFocusLost = nullptr;
        gone->setVisible(false);
        gone->giveAwayKeyboardFocus();
        juce::MessageManager::callAsync([k = std::shared_ptr<juce::TextEditor>(gone)] {});
        repaint();
        if (keep && s.isNotEmpty() && s != t && onRename) { t = s; const auto g = onRename; g(s); }
    };
    away = std::make_unique<Elsewhere>(f, [done] { done(true); });
    f.onReturnKey = [done] { done(true); };
    f.onEscapeKey = [done] { done(false); };
    f.onFocusLost = [done] { done(true); };
    f.selectAll();
    f.grabKeyboardFocus();
    c.help.over(*this, { help.name.isNotEmpty() ? help.name : t, "Write its name.", {}, { "ENTER", "KEEPS IT", "ESC", "LEAVES IT" }, {} });
}
void Name::resized() { if (field != nullptr) field->setBounds(getLocalBounds().reduced(0, juce::jmax(0, (getHeight() - juce::roundToInt(size * 1.2f) - 6) / 2))); }
void Name::paint(juce::Graphics& g)
{
    painted(*this);
    if (field != nullptr) return;
    const auto r = getLocalBounds().toFloat();
    win::text(g, t, r, size, weight, colour);
    if (over && onRename) if (const float x = width(t, size, weight) + 6.0f; x + 11.0f < r.getWidth()) icon(g, Icon::pencil, { x, std::round(r.getCentreY()) - 5.0f, 11.0f, 11.0f }, col(Role::dim));
    if (ringed()) ring(g, r);
}

struct Search::Field : juce::TextEditor
{
    Search& s;
    explicit Field(Search& q) : s(q) { setName("search field"); }
    bool keyPressed(const juce::KeyPress& k) override
    {
        if (k == juce::KeyPress::escapeKey) { if (isEmpty()) giveAwayKeyboardFocus(); else s.clear(); return true; }
        if (k == juce::KeyPress::returnKey) { if (s.onEnter) s.onEnter(); return true; }
        if (k == juce::KeyPress::downKey) { if (s.onDown) s.onDown(); return true; }
        return juce::TextEditor::keyPressed(k);
    }
    void focusGained(FocusChangeType t) override { juce::TextEditor::focusGained(t); s.repaint(); }
    void focusLost(FocusChangeType t) override { juce::TextEditor::focusLost(t); s.repaint(); }
};
Search::Search(Ctx& cc, const juce::String& h, std::function<void(juce::String)> f) : c(cc), hint(h), changed(std::move(f)), field(std::make_unique<Field>(*this))
{
    setName("search");
    lookAndFeelChanged();
    field->setInputRestrictions(40);
    field->onTextChange = [this] { repaint(); if (changed) changed(field->getText().trim()); };
    addAndMakeVisible(*field);
}
Search::~Search() = default;
void Search::lookAndFeelChanged()
{
    dress(*field, em > 0.0f ? em : 15.0f, Semi);
    for (auto id : { juce::TextEditor::backgroundColourId, juce::TextEditor::outlineColourId, juce::TextEditor::focusedOutlineColourId }) field->setColour(id, juce::Colours::transparentBlack);
    field->setSelectAllWhenFocused(false);
}
void Search::letters(float e) { if (em == e) return; em = e; lookAndFeelChanged(); resized(); repaint(); }
juce::String Search::text() const { return field->getText().trim(); }
void Search::clear() { field->setText({}, true); field->grabKeyboardFocus(); }
void Search::take() { field->grabKeyboardFocus(); field->selectAll(); }
void Search::resized() { const int q = em > 0.0f ? juce::roundToInt(em * 2.2f) : 24; field->setBounds(getLocalBounds().withTrimmedLeft(q).withTrimmedRight(24).reduced(0, em > 0.0f ? juce::jmax(1, (getHeight() - juce::roundToInt(em * 1.5f)) / 2) : 1)); }
void Search::mouseUp(const juce::MouseEvent& e) { if (e.x > getWidth() - 24 && ! field->isEmpty()) clear(); else field->grabKeyboardFocus(); }
void Search::paint(juce::Graphics& g)
{
    painted(*this);
    const auto r = getLocalBounds().toFloat();
    const bool in = field->hasKeyboardFocus(true);
    box(g, r, Role::well, in ? Role::value : Role::line);
    icon(g, Icon::search, iconIn(Icon::search, r.withWidth(em > 0.0f ? em * 2.2f : 26.0f)), col(in ? Role::ink : Role::dim));
    if (field->isEmpty()) win::text(g, hint, r.withTrimmedLeft(em > 0.0f ? em * 2.2f + 2.0f : 29.0f), em > 0.0f ? em : 14.0f, em > 0.0f ? Semi : Medium, Role::dim);
    else icon(g, Icon::close, iconIn(Icon::close, r.withLeft(r.getRight() - 24.0f)), col(Role::mid));
}

// ---- the controls of a part ----
Board::Board(Ctx& cc, juce::Component& o, uint32_t p)
    : juce::ComponentMovementWatcher(&o), view(cc.x, [this](const XModel::Moved& m) {
          for (size_t i = 0; i < controls.size(); ++i) {
              auto* k = controls[i];
              if (m.settings && (m.all || k->v->concerns(m) || (dynamic_cast<Handle*>(k) != nullptr && static_cast<Handle*>(k)->up != nullptr && static_cast<Handle*>(k)->up->concerns(m)))) { k->refresh(); k->tell(); }
          }
          if (told) told(m);
      }), c(cc), owner(o), pieces(p) {}
Board::~Board() = default;
void Board::clear() { controls.clear(); all.clear(); fresh(); }
void Board::watch(XModel::Ad a) { extra.push_back(a); fresh(); }
void Board::fresh()
{
    if (std::exchange(asked, true)) return;
    juce::MessageManager::callAsync([this, a = std::weak_ptr<bool>(alive)] { if (! a.expired()) { asked = false; show(); } });
}
void Board::show()
{
    if (! owner.isShowing()) { if (std::exchange(showing, false)) view.hide(); return; }
    showing = true;
    std::vector<XModel::Ad> ads = extra;
    std::set<uint32_t> in;
    for (auto& a : ads) in.insert(XModel::adKey(a));
    auto add = [&](Value* q) { if (q != nullptr) if (const auto* a = q->address(); a != nullptr && in.insert(XModel::adKey(*a)).second) ads.push_back(*a); };
    for (auto* k : controls) {
        if (! k->isVisible()) continue;
        add(k->v.get());
        if (auto* h = dynamic_cast<Handle*>(k)) add(h->up.get());
        k->refresh();
    }
    view.show(ads, pieces);
}
} // namespace win
