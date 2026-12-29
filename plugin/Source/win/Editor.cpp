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
        Back() : juce::Button("BACK TO THE NEW WINDOW") {}
        void paintButton(juce::Graphics& g, bool over, bool down) override
        {
            const auto r = getLocalBounds().toFloat().reduced(0.5f);
            g.setColour(col(down ? Role::ink : over ? Role::mid : Role::ink)), g.fillRoundedRectangle(r, 3.0f);
            win::text(g, getButtonText(), r, 14.0f, Bold, Role::bg, juce::Justification::centred);
        }
    } go;
    explicit Strip(std::function<void()> f) { go.onClick = std::move(f); addAndMakeVisible(go); setOpaque(true); }
    void paint(juce::Graphics& g) override
    {
        g.fillAll(col(Role::panel));
        text(g, "THE WINDOW OF BEFORE", getLocalBounds().toFloat().withTrimmedLeft(12.0f), 15.0f, Bold, Role::ink);
    }
    void resized() override { go.setBounds(getWidth() - 208, 3, 200, getHeight() - 6); }
};

Editor::Editor(LoafBreakerProcessor& p) : AudioProcessorEditor(&p), proc(p)
{
    setOpaque(true);
    addAndMakeVisible(root);
    before(kept().getBoolValue("oneBefore", false));
    setResizable(true, true);
    setResizeLimits(800, 520, 7680, 4320);
    int w = kept().getIntValue("oneW", 1200), h = kept().getIntValue("oneH", 750);
    if (const auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()) {   // (what the screen allows, the DAW's own bars left)
        const auto a = d->userArea;
        w = juce::jmin(w, a.getWidth() - 20), h = juce::jmin(h, a.getHeight() - 60);
    }
    made = true;
    setSize(juce::jmax(800, w), juce::jmax(520, h));
    startTimerHz(30);
}
Editor::~Editor()
{
    stopTimer();
    if (full && juce::Desktop::getInstance().getKioskModeComponent() != nullptr) juce::Desktop::getInstance().setKioskModeComponent(nullptr, false);
    if (one != nullptr) proc.windowOpen(false);
    one.reset();
    was.reset();
}

void Editor::before(bool b)
{
    if (b == (was != nullptr) && (one != nullptr || was != nullptr)) return;
    kept().setValue("oneBefore", b);
    if (b) {
        if (one != nullptr) proc.windowOpen(false);
        one.reset();
        kept().setValue("importAsked", true);        // (its question at the first opening is the new window's to ask: a line, never a box)
        was = std::make_unique<LoafBreakerEditor>(proc);
        was->setResizable(false, false);
        strip = std::make_unique<Strip>([me = juce::Component::SafePointer<Editor>(this)] { juce::MessageManager::callAsync([me] { if (me != nullptr) me->before(false); }); });
        addAndMakeVisible(*strip), addAndMakeVisible(*was);
    } else {
        was.reset(), strip.reset();
        proc.windowOpen(true);
        one = std::make_unique<Main>(proc);
        const auto me = juce::Component::SafePointer<Editor>(this);
        one->outside.zoomed = [me] { if (me != nullptr) me->resized(); };
        one->outside.before = [me] { juce::MessageManager::callAsync([me] { if (me != nullptr) me->before(true); }); };
        one->outside.screen = [me](bool on) { if (me != nullptr) me->screen(on); };
        one->outside.whole = [me] { return me != nullptr && me->full; };
        root.setVisible(true);           // (first: the window looks whether it is seen when it is put in, not after. Back from the one of before, it stayed dead: 29 Dec 2026)
        root.addAndMakeVisible(*one);
    }
    root.setVisible(! b);
    if (made) resized();
}

void Editor::resized()
{
    if (! made) return;
    if (was != nullptr) {
        strip->setBounds(0, 0, getWidth(), 28);
        was->setBounds(0, 28, getWidth(), getHeight() - 28);
    } else {
        zoom::lay(root, getLocalBounds());
        one->setBounds(root.getLocalBounds());
    }
    if (! full && getWidth() >= 800 && getHeight() >= 520) { kept().setValue("oneW", getWidth()); kept().setValue("oneH", getHeight()); }
}
void Editor::paint(juce::Graphics& g) { g.fillAll(col(Role::bg)); }
void Editor::parentHierarchyChanged() { AudioProcessorEditor::parentHierarchyChanged(); if (one != nullptr && isShowing()) one->grabKeyboardFocus(); }

void Editor::timerCallback()
{
    if (one == nullptr) return;                      // (the windows of before have their own clock)
    proc.macroPoll();                                // (a macro just given a function takes its value)
    proc.idlePump();                                 // (no audio running: the engine runs on all the same)
    one->tick();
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
