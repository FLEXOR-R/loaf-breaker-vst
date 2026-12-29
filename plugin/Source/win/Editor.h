// The plugin's editor (29 Dec 2026): the frame a DAW gives, with the one window in it (Main), or, asked for in MENU, the windows of before, whole, a click from here.
// Two things apart: the window's size, given back to the DAW and kept for the next one, and the zoom (zoom::). Laid out again at every size, never a picture stretched.
#pragma once
#include "Main.h"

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
    void before(bool);                               // the windows of before, or back; kept for every instance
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
    std::unique_ptr<Main> one;
    std::unique_ptr<LoafBreakerEditor> was;
    std::unique_ptr<Strip> strip;                    // over the windows of before: BACK TO THE NEW ONE
    juce::Rectangle<int> small;                      // its place before the whole screen
    bool full = false, made = false;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Editor)
};
} // namespace win
