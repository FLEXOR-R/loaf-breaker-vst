// The window's own lists (28 Dec 2026): a value's values, a thing's few acts, a tree. In the skin, inside the window, under what was clicked (above when there is no
// room), in columns when long; the present one lit; letters typed go to the value; arrows, ENTER, ESC; a branch opens beside it. Nothing waits for it: each line
// has its act. Why not juce::PopupMenu: no letters to type, no buttons on top (COPY, PASTE, AS IT CAME), columns that don't line up, and a modal state that
// swallows the first click of the hosts that keep the keyboard for themselves.
#pragma once
#include "Look.h"

namespace win
{
struct Item
{
    juce::String text {}, right {};      // (right: its figure or its key, small)
    std::function<void()> act {};        // done when picked, the list already gone
    bool on = false, dim = false;        // the present one; one that can't be picked now
    juce::String why {};                 // dim: why, said at the foot
    bool rule = false, title = false;    // a thin line before it; a title, not picked
    Role c = Role::ink;
    std::vector<Item> sub {};            // a branch; or made when it opens
    std::function<std::vector<Item>()> later {};
};
struct MenuAsk
{
    std::vector<Item> items;
    std::vector<Item> head;              // buttons on top of the list, side by side
    juce::String title;
    std::function<int(const juce::String&)> typed;   // the line that letters go to (-1: none); left out: the first that begins so
    std::function<void()> gone;          // shut, picked or not
    int columns = 0;                     // 0: as many as its length asks
    int least = 0;                       // its least width (0: what it is under)
};
class Menu : public juce::Component
{
public:
    static Menu* open(juce::Component& under, MenuAsk, HelpLine* = nullptr);
    static Menu* open(juce::Component& in, juce::Rectangle<int> area, MenuAsk, HelpLine* = nullptr);   // under a piece of a component (its own coordinates; a point: 1 x 1)
    static Menu* now();                  // the one open, or null
    static void shut();
    ~Menu() override;
    juce::Rectangle<int> line(int i) const;   // where a line is, in its root (tests; -1 - i: a button on top)
    int lit() const;
    int size() const;
    juce::String textOf(int i) const;         // (tests)
    void paint(juce::Graphics&) override {}
    void parentSizeChanged() override;
    void parentHierarchyChanged() override;   // (its window shut under it: gone too)
    void mouseDown(const juce::MouseEvent&) override;
    bool keyPressed(const juce::KeyPress&) override;
    void inputAttemptWhenModal() override {}
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;
private:
    struct Box;
    Menu(juce::Component& in, juce::Rectangle<int> area, MenuAsk, HelpLine*);
    void branch(Box&, int i);
    void pick(Box&, int i);
    void close();
    std::vector<std::unique_ptr<Box>> boxes;   // the list, its open branch, that one's ..
    MenuAsk ask;
    juce::Component::SafePointer<juce::Component> from, focus;
    HelpLine* help = nullptr;
    juce::String letters;
    double lettersAt = 0.0;
    bool moved = false;                  // the pointer, since it opened; where to, last
    juce::Point<int> movedTo;
    JUCE_DECLARE_NON_COPYABLE(Menu)
};
} // namespace win
