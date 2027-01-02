// Editor.h says what this is
#include "Editor.h"
#include "../PluginEditor.h"

namespace win
{
static juce::PropertiesFile& kept() { return *ui::settings().getUserSettings(); }

struct Editor::Strip : juce::Component
{
    struct Back : juce::Button
    {
        explicit Back(const juce::String& n) : juce::Button(n) {}
        void paintButton(juce::Graphics& g, bool over, bool down) override
        {
            const auto r = getLocalBounds().toFloat().reduced(0.5f);
            g.setColour(col(down ? Role::ink : over ? Role::mid : Role::ink)), g.fillRoundedRectangle(r, 3.0f);
            win::text(g, getButtonText(), r, 14.0f, Bold, Role::bg, juce::Justification::centred);
        }
    } go;
    juce::String says;
    Strip(const juce::String& s, const juce::String& back, std::function<void()> f) : go(back), says(s) { go.onClick = std::move(f); addAndMakeVisible(go); setOpaque(true); }
    void paint(juce::Graphics& g) override
    {
        g.fillAll(col(Role::panel));
        text(g, says, getLocalBounds().toFloat().withTrimmedLeft(12.0f), 15.0f, Bold, Role::ink);
    }
    void resized() override { go.setBounds(getWidth() - 208, 3, 200, getHeight() - 6); }
};

Editor::Editor(LoafBreakerProcessor& p) : AudioProcessorEditor(&p), proc(p)
{
    setOpaque(true);
    addAndMakeVisible(root);
    put(kept().getBoolValue("oneBefore", false) ? InBefore : kept().getBoolValue("oneClear", true) ? InClear : InOne);
    setResizable(true, true);
    setResizeLimits(800, 520, 7680, 4320);
    int w = kept().getIntValue("oneW", 1200), h = kept().getIntValue("oneH", 750);
    if (const auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()) {   // (what the screen allows, the DAW's own bars left)
        const auto a = d->userArea;
        w = juce::jmin(w, a.getWidth() - 20), h = juce::jmin(h, a.getHeight() - 60);
    }
    made = true;
    w = juce::jmax(800, w), h = juce::jmax(520, h);
    const bool already = getWidth() == w && getHeight() == h;
    setSize(w, h);
    if (already) resized();              // (2 Jan 2027: the limits above had given it its smallest size already, so that nothing was laid out: kept at 800 x 520, it opened empty)
    startTimerHz(30);
}
Editor::~Editor()
{
    stopTimer();
    if (full && juce::Desktop::getInstance().getKioskModeComponent() != nullptr) juce::Desktop::getInstance().setKioskModeComponent(nullptr, false);
    if (open) proc.windowOpen(false);
    fresh.reset();
    one.reset();
    was.reset();
}

void Editor::before(bool b) { window(b ? InBefore : kept().getBoolValue("oneClear", true) ? InClear : InOne); }
void Editor::window(Which w)
{
    if (strip == nullptr && ((w == InClear && fresh != nullptr) || (w == InOne && one != nullptr))) return;
    if (w == InBefore && was != nullptr) return;
    kept().setValue("oneBefore", w == InBefore);
    if (w != InBefore) kept().setValue("oneClear", w == InClear);
    put(w);
}
void Editor::put(Which w)
{
    const auto me = juce::Component::SafePointer<Editor>(this);
    auto later = [me](Which to) { return [me, to] { juce::MessageManager::callAsync([me, to] { if (me != nullptr) me->window(to); }); }; };   // (the window that asks goes: once it has done)
    fresh.reset(), one.reset(), was.reset(), strip.reset();
    if (open != (w != InBefore)) proc.windowOpen(open = w != InBefore);
    if (w == InBefore) {
        kept().setValue("importAsked", true);        // (its question at the first opening is the new window's to ask: a line, never a box)
        was = std::make_unique<LoafBreakerEditor>(proc);
        was->setResizable(false, false);
        strip = std::make_unique<Strip>("THE WINDOW OF BEFORE", "BACK TO THE NEW WINDOW", [me] { juce::MessageManager::callAsync([me] { if (me != nullptr) me->before(false); }); });
        addAndMakeVisible(*strip), addAndMakeVisible(*was);
    } else {
        root.setVisible(true);           // (first: the window looks whether it is seen when it is put in, not after. Back from the one of before, it stayed dead: 29 Dec 2026)
        auto lent = [me, later](auto& o) {
            o.zoomed = [me] { if (me != nullptr) me->resized(); };
            o.before = later(InBefore);
            o.screen = [me](bool on) { if (me != nullptr) me->screen(on); };
            o.whole = [me] { return me != nullptr && me->full; };
        };
        if (w == InClear) {
            fresh = std::make_unique<clear::Window>(proc);
            lent(fresh->outside);
            fresh->outside.one = later(InOne);
            fresh->outside.today = [me](const juce::String& what, std::function<void(Main&)> f) { juce::MessageManager::callAsync([me, what, f] { if (me != nullptr) me->visit(what, f); }); };
            root.addAndMakeVisible(*fresh);
        } else {
            one = std::make_unique<Main>(proc);
            lent(one->outside);
            one->outside.clear = later(InClear);
            root.addAndMakeVisible(*one);
        }
    }
    root.setVisible(w != InBefore);
    if (made) resized();
}
void Editor::visit(const juce::String& what, std::function<void(Main&)> f)
{
    if (fresh == nullptr) return;
    const auto me = juce::Component::SafePointer<Editor>(this);
    came = proc.seen.kind >= 0 ? Hand { (Hand::Kind) proc.seen.kind, proc.seen.n, proc.seen.sub, proc.seen.group } : Hand { Hand::Kick };
    put(InOne);
    strip = std::make_unique<Strip>(what + ": NOT IN THE CLEAR WINDOW YET, SO HERE IT IS", came.kind == Hand::Pattern ? "BACK TO PATTERN" : "BACK TO KICK", [me] { juce::MessageManager::callAsync([me] {
        if (me == nullptr) return;
        me->proc.seen = { me->came.kind, me->came.n, me->came.sub, me->came.group };
        me->put(InClear); }); });
    addAndMakeVisible(*strip);
    if (made) resized();
    if (f) f(*one);
    if (isShowing()) one->grabKeyboardFocus();
}

void Editor::resized()
{
    if (! made) return;
    if (was != nullptr) {
        strip->setBounds(0, 0, getWidth(), 28);
        was->setBounds(0, 28, getWidth(), getHeight() - 28);
    } else {
        auto r = getLocalBounds();
        if (strip != nullptr) strip->setBounds(r.removeFromTop(28));   // (a visit)
        zoom::lay(root, r);
        (fresh != nullptr ? (juce::Component*) fresh.get() : one.get())->setBounds(root.getLocalBounds());
    }
    if (! full && getWidth() >= 800 && getHeight() >= 520) { kept().setValue("oneW", getWidth()); kept().setValue("oneH", getHeight()); }
}
void Editor::paint(juce::Graphics& g) { g.fillAll(col(Role::bg)); }
void Editor::parentHierarchyChanged() { AudioProcessorEditor::parentHierarchyChanged(); if (! isShowing()) return; if (fresh != nullptr) fresh->grabKeyboardFocus(); else if (one != nullptr) one->grabKeyboardFocus(); }

void Editor::timerCallback()
{
    if (one == nullptr && fresh == nullptr) return;  // (the windows of before have their own clock)
    proc.macroPoll();                                // (a macro just given a function takes its value)
    proc.idlePump();                                 // (no audio running: the engine runs on all the same)
    if (fresh != nullptr) fresh->tick(); else one->tick();
}

// the whole screen: opened alone, a true one (no bar, the taskbar under it); in a DAW, whose window it is, as large as the screen's free part
void Editor::screen(bool on)
{
    if (on == full) return;
    auto* dw = findParentComponentOfClass<juce::DocumentWindow>();
    auto& desk = juce::Desktop::getInstance();
    if (proc.wrapperType == juce::AudioProcessor::wrapperType_Standalone && dw != nullptr) {
        full = on;
        if (on) { small = dw->getBounds(); desk.setKioskModeComponent(dw, false); } else { desk.setKioskModeComponent(nullptr, false); if (! small.isEmpty()) dw->setBounds(small); }
        return;
    }
    if (on) {
        const auto* d = desk.getDisplays().getDisplayForRect(getScreenBounds());
        if (d == nullptr) return;
        small = getBounds(), full = true;
        const auto a = d->userArea.reduced(10, 40);
        setSize(a.getWidth(), a.getHeight());
    } else { full = false; if (! small.isEmpty()) setSize(small.getWidth(), small.getHeight()); }
}
} // namespace win
