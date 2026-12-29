// A question inside the window, over what it speaks of (28 Dec 2026): two or three answers; ESC, or a click beside it, is the harmless one, the last. Nothing waits
// for it: the answer comes to a function. And a name asked the same way.
#pragma once
#include "Look.h"

namespace win
{
class Ask : public juce::Component
{
public:
    static Ask* open(juce::Component& over, const juce::String& title, const juce::String& sentence, const juce::StringArray& answers, std::function<void(int)> then);
    static Ask* name(juce::Component& over, const juce::String& title, const juce::String& now, int most, std::function<void(juce::String)> then);   // ("" never comes: ESC says nothing)
    static Ask* now();
    static void shut();                  // gone, nothing answered
    ~Ask() override;
    juce::Rectangle<int> answer(int i) const;   // where a button is, in the root (tests)
    void paint(juce::Graphics&) override;
    void parentSizeChanged() override { setBounds(getParentComponent()->getLocalBounds()); }
    void resized() override;
    void parentHierarchyChanged() override;   // (its window shut under it: gone too)
    void mouseDown(const juce::MouseEvent&) override;
    bool keyPressed(const juce::KeyPress&) override;
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;
private:
    struct Card;
    Ask(juce::Component& over, const juce::String&, const juce::String&, const juce::StringArray&);
    void done(int i);
    std::unique_ptr<Card> card;
    juce::Component::SafePointer<juce::Component> about, focus;
    std::function<void(int)> then;
    std::function<void(juce::String)> named;
    JUCE_DECLARE_NON_COPYABLE(Ask)
};
} // namespace win
