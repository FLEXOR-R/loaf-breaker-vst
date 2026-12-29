// Carry.h says what this is
#include "Carry.h"
#include "Help.h"

namespace win
{
namespace
{
struct Ghost : juce::Component           // what is carried, under the hand; it has the keyboard, for ESC
{
    const Cargo& c;
    explicit Ghost(const Cargo& q) : c(q)
    {
        setName("ghost");
        setInterceptsMouseClicks(false, false);
        setWantsKeyboardFocus(true);
        const int w = c.picture.isValid() ? juce::roundToInt((float) c.picture.getWidth() / c.scale) : 0, h = c.picture.isValid() ? juce::roundToInt((float) c.picture.getHeight() / c.scale) : 0;
        setSize(juce::jmax(w + 8, juce::roundToInt(width(c.name, 14.0f, Bold)) + 18), 24 + (h > 0 ? h + 4 : 0));
    }
    void paint(juce::Graphics& g) override
    {
        painted(*this);
        const auto r = getLocalBounds().toFloat();
        box(g, r, Role::raised, Role::value, 3.0f, 1.0f);
        text(g, c.name, r.withHeight(24.0f).withTrimmedLeft(8.0f), 14.0f, Bold, c.role == Role::ink ? Role::value : c.role);
        if (c.picture.isValid()) g.drawImage(c.picture, r.withTrimmedTop(24.0f).withTrimmedBottom(4.0f).withSizeKeepingCentre((float) c.picture.getWidth() / c.scale, r.getHeight() - 28.0f));
    }
    bool keyPressed(const juce::KeyPress& k) override
    {
        if (k != juce::KeyPress::escapeKey) return false;
        juce::MessageManager::callAsync([] { Carry::letGo(); });
        return true;
    }
};
struct Held
{
    Held(Ctx& cc, juce::Component& s, Cargo q) : c(cc), source(&s), focus(juce::Component::getCurrentlyFocusedComponent()), cargo(std::move(q)), ghost(cargo) {}
    ~Held()
    {
        aim(nullptr, {});
        c.help.gone(ghost);
        if (ghost.hasKeyboardFocus(false) && focus != nullptr && focus->isShowing()) focus->grabKeyboardFocus();
    }
    Ctx& c;
    juce::Component::SafePointer<juce::Component> source, over, focus;
    Cargo cargo;
    Ghost ghost;
    Target* target = nullptr;            // (what `over` is, while it is there)
    juce::Point<int> at;
    void aim(juce::Component* k, juce::Point<int> p)
    {
        if (over != k && over != nullptr && target != nullptr) target->aimed(nullptr, {});
        over = k;
        target = dynamic_cast<Target*>(k);
        at = p;
        if (target != nullptr) target->aimed(&cargo, p);
        c.help.over(ghost, { cargo.name, target != nullptr ? target->would(cargo, p) : juce::String(), {}, { "ESC", "LET IT GO" }, {} });
    }
};
std::unique_ptr<Held> held;
bool refused = false;                    // (ESC: the button is still down, it doesn't begin again)
}
std::function<bool(const juce::StringArray&, juce::Component&)> Carry::out = [](const juce::StringArray& f, juce::Component& s) {
    return juce::DragAndDropContainer::performExternalDragDropOfFiles(f, false, &s);
};

const Cargo* Carry::now() { return held != nullptr ? &held->cargo : nullptr; }
void Carry::begun() { refused = false; }   // (29 Dec 2026: a file pulled out into the DAW keeps the button's release for itself; the next click was eaten)
void Carry::letGo() { if (held != nullptr) { held.reset(); refused = true; } }
// the source goes with the thing in the hand: when it is over that very source, whose Target half is gone already, nothing is said to it any more
void Carry::gone(juce::Component& s)
{
    if (held == nullptr || held->source != &s) return;
    if (held->over == &s) held->over = nullptr, held->target = nullptr;
    held.reset();                        // (not letGo: no button will come up on it, the next click is a click)
}
bool Carry::drag(Ctx& c, juce::Component& s, const juce::MouseEvent& e, const std::function<Cargo()>& what)
{
    if (held != nullptr && held->source != &s) held.reset();
    if (e.getDistanceFromDragStart() < FROM && held == nullptr) { refused = false; return false; }
    if (refused) return true;
    auto& fl = floor(s);
    if (held == nullptr) {
        auto q = what();
        if (q.kind == Cargo::Nothing) return false;
        held = std::make_unique<Held>(c, s, std::move(q));
        fl.addAndMakeVisible(held->ghost);
        held->ghost.grabKeyboardFocus();
    }
    const auto p = fl.getLocalPoint(&s, e.getPosition());
    auto& h = *held;
    // out of the window with something the DAW, or a folder, can take
    if (! fl.getLocalBounds().contains(p) && h.cargo.files) {
        const auto make = h.cargo.files;
        const auto src = h.source;
        auto* go = &h.c.go;
        held.reset();
        refused = true;
        const auto f = make();
        if (f.isEmpty()) go->say("THERE IS NOTHING TO TAKE OUT", Tone::Bad);
        else juce::MessageManager::callAsync([f, src] { if (src != nullptr) out(f, *src); });
        return true;
    }
    const auto all = fl.getLocalBounds();
    h.ghost.setTopLeftPosition(juce::jmin(p.x + 12, all.getRight() - h.ghost.getWidth()), juce::jmin(p.y + 12, all.getBottom() - h.ghost.getHeight()));
    h.ghost.toFront(false);
    juce::Component* k = fl.getComponentAt(p);
    for (; k != nullptr; k = k->getParentComponent())
        if (auto* t = dynamic_cast<Target*>(k); t != nullptr && t->takes(h.cargo, k->getLocalPoint(&fl, p))) break;
    const auto at = k != nullptr ? k->getLocalPoint(&fl, p) : juce::Point<int>();
    if (k != h.over || at != h.at) h.aim(k, at);
    return true;
}
bool Carry::drop(const juce::MouseEvent&)
{
    if (held == nullptr) return std::exchange(refused, false);
    auto h = std::move(held);
    auto* t = h->over != nullptr ? h->target : nullptr;
    const auto cargo = h->cargo;
    const auto at = h->at;
    h.reset();                           // (the light out before what it does)
    if (t != nullptr) t->given(cargo, at);
    return true;
}
} // namespace win
