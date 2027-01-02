// The plugin's editor (29 Dec 2026): the frame a DAW gives, with the one window in it (Main), or, asked for in MENU, the windows of before, whole, a click from here.
// Two things apart: the window's size, given back to the DAW and kept for the next one, and the zoom (zoom::). Laid out again at every size, never a picture stretched.
#pragma once
#include "Main.h"
#include "Clear.h"

class LoafBreakerEditor;
namespace win
{
class Editor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit Editor(LoafBreakerProcessor&);
    ~Editor() override;
    Main* main() { return one.get(); }
    LoafBreakerEditor* old() { return was.get(); }   // (null: the one window is there)
    clear::Window* clear() { return fresh.get(); }   // (2 Jan 2027) the clear window
    enum Which : uint8_t { InClear, InOne, InBefore };
    void window(Which);                              // one of the three, kept for every instance
    void visit(const juce::String& what, std::function<void(Main&)>);   // from the clear window, what isn't in it yet: the window of one view, a line over it to come back; not kept
    void before(bool);                               // the windows of before, or back
    void screen(bool whole);
    bool whole() const { return full; }
    void resized() override;
    void paint(juce::Graphics&) override;
    void parentHierarchyChanged() override;
private:
    struct Strip;
    void timerCallback() override;
    LoafBreakerProcessor& proc;
    Root root;
    void put(Which);
    std::unique_ptr<clear::Window> fresh;
    std::unique_ptr<Main> one;
    std::unique_ptr<LoafBreakerEditor> was;
    std::unique_ptr<Strip> strip;                    // over the windows of before, over a visit: BACK TO ..
    Hand came {};                                     // where a visit came from
    bool open = false;                               // the plugin knows a window is open
    juce::Rectangle<int> small;                      // its place before the whole screen
    bool full = false, made = false;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Editor)
};
} // namespace win
