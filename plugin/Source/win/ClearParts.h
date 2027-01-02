// LOAF BREAKER VST, the clear window (2 Jan 2027, FLEXOR: "je la veux beaucoup plus claire": a screen a task, one big thing on each, seven large dials at the most, the
// rest a click away in a panel one opens and shuts oneself): its sizes, its colours, and what its screens are made of. The gestures are the other window's own
// (Controls.h); only the faces are others: large words, large dials, room between, one strong colour at a time.
#pragma once
#include "Controls.h"

namespace win::clear
{
// its measures, the drawings' own (1600 x 1000 and 1000 x 650), in between for a window in between
struct Measure
{
    int W = 1000, H = 650;
    float t = 0.0f;                      // 0 the small drawing, 1 the large one
    int m = 24, top = 52, strip = 86, b = 34, g = 13, dial = 76, pd = 92, tg = 20, half = 299, full = 439, r = 5;
    float f1 = 29.0f, f2 = 19.0f, f3 = 16.0f, f4 = 15.0f;
    int row() const { return juce::roundToInt((float) b * 0.86f); }     // a row of words
    int gap() const { return juce::roundToInt((float) g * 0.55f); }     // between two buttons
    int help() const { return juce::roundToInt(f4 * 2.0f); }
    static Measure of(int W, int H);
};

// its grounds, said by the skin's own colours
juce::Colour bar();                      // the top line, the strip
juce::Colour button(bool onPanel);
juce::Colour sheet();                    // a panel
juce::Colour faint();                    // a dial's rail
juce::Colour soft();                     // the words that come second
juce::Colour hue(Role);                  // a sound's or a part's colour here: col()'s, but for the break, which has one of its own in this window (the drawings' green; the skin's ink in the others)
juce::Colour edge();                     // the line round what isn't there yet (+ TOK)

class Big : public Button                // words in a box as high as all the others
{
public:
    enum Kind : uint8_t { Plain, Main, Hot, Plus, Own, Bare };   // grey; PLAY, CLOSE; the one thing to do; something that can be put in; filled with a sound's colour; words alone
    Big(Ctx&, const Measure&, const juce::String& words, std::function<void()> act = {}, Kind = Plain);
    Big(Ctx&, const Measure&, Icon, const juce::String& words, std::function<void()> act = {}, Kind = Plain);
    const Measure& z;
    Kind kind;
    juce::String before, after;          // said softly before its words, after them
    Role colour = Role::kick;            // Own, its dot, its line
    bool dot = false, arrow = false, opens = false, line = false;   // a small mark before its words; a list opens under it; a page opens; the line round the one in hand
    bool onPanel = false;
    int join = 0;                        // glued to the one at its right (1), at its left (2), both (3)
    float em = 0.0f;                     // its letters (0: f3)
    juce::Justification at = juce::Justification::centred;
    std::function<void(juce::Graphics&, juce::Rectangle<float>)> picture;   // a small picture under its words
    int wanted() const;
    void say(const juce::String& before, const juce::String& words, const juce::String& after = {});
    void paint(juce::Graphics&) override;
private:
    float size_() const { return em > 0.0f ? em : z.f3; }
};

class Round : public Control             // the large dial: its name over it, its value inside, a small word under it
{
public:
    Round(Ctx&, const Measure&, ValueRef, Role = Role::kick, bool inPanel = false);
    const Measure& z;
    bool panel;
    std::function<void()> onName;        // a click on its name: its own settings
    std::function<juce::String()> note;  // the small word
    std::function<void()> onNote;        // .. a click on it
    int wantedHeight() const;
    void paint(juce::Graphics&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override;
    bool look();                         // its small word read again
    juce::Rectangle<int> ring() const;
protected:
    juce::Rectangle<int> written() const override;
    void click(const juce::MouseEvent&) override;
private:
    int place(juce::Point<int>) const;   // 1 its name, 2 its small word
    juce::Rectangle<int> name_() const, note_() const;
    juce::String under;
    int on = 0;
};

class Small : public Control             // a value in a button: dragged to turn, clicked for its page (or its list)
{
public:
    Small(Ctx&, const Measure&, ValueRef, const juce::String& name = {});
    const Measure& z;
    juce::String called_;                // its name, said softly (none: the setting's)
    bool dot = false, arrow = false, opens = false, onPanel = false, line = false;
    bool rail = false, middle = false;   // where it is, a thin line under its value; from its middle
    Role dotColour = Role::kick;         // (its dot's, its line's, its gauge's)
    std::function<void()> onOpen;
    std::function<juce::String(const juce::String&)> as;   // its value, said otherwise
    int wanted() const;
    int nameWide() const;                // its name's part of it: what it can do without where there is no room
    void paint(juce::Graphics&) override;
protected:
    void click(const juce::MouseEvent&) override;
private:
    juce::String value() const;
};

class Words : public Control             // one line: a name, all the answers, the one it has filled with the ink
{
public:
    Words(Ctx&, const Measure&, ValueRef, const juce::String& label = {});
    const Measure& z;
    juce::String label;
    float labelEm = 3.4f;                // the name's width, in letters
    bool spread = true;                  // over the whole width (else each as wide as its word)
    juce::StringArray say;               // other words for its values, in their order; "" leaves one out
    std::function<void(juce::Graphics&, juce::Rectangle<float>, int, juce::Colour)> picture;   // a small picture before each word
    std::function<void(int)> chosen;     // (after)
    int wanted();                        // its width when not spread
    juce::Rectangle<int> cell(int value) const;
    void resized() override;
    void paint(juce::Graphics&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override;
protected:
    Shown read() override;
    void click(const juce::MouseEvent&) override;
    void twice(const juce::MouseEvent&) override {}
    void pull(const juce::MouseEvent&) override {}
    bool pulls() const override { return false; }
    juce::AccessibilityRole role() const override { return juce::AccessibilityRole::comboBox; }
private:
    void lay();
    int hit(juce::Point<int>) const;
    juce::StringArray all;
    struct Cell { int of; juce::Rectangle<int> r; };   // (-1: ALL, when there is no room for each)
    std::vector<Cell> cells;
    int under = -1;
};

class Heads : public Touch               // large names side by side, a strong line under the one shown
{
public:
    Heads(Ctx&, const Measure&, const juce::StringArray&, std::function<void(int)>);
    const Measure& z;
    juce::StringArray names;
    std::vector<bool> marks;             // a dot beside it: something of it was changed
    juce::String badge;                  // on the last one
    Role colour = Role::kick;
    bool inPanel = false;
    int at = 0;
    void show(int i) { if (at != i) { at = i; repaint(); } }
    int wanted() const;
    juce::Rectangle<int> cell(int i) const;
    void paint(juce::Graphics&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override;
    bool keyPressed(const juce::KeyPress&) override;
protected:
    void click(const juce::MouseEvent&) override;
    juce::AccessibilityRole role() const override { return juce::AccessibilityRole::group; }
    juce::String said() override { return help.name.isNotEmpty() ? help.name : names.joinIntoString(", "); }
private:
    float em(int width) const;
    std::function<void(int)> pick;
    int under = -1;
};

class Title : public Name                // what is in hand, written large: its number in the strong colour, its name; a click opens its list
{
public:
    Title(Ctx&, const Measure&);
    const Measure& z;
    juce::String number;
    Role strong = Role::kick;
    int wanted() const;
    void paint(juce::Graphics&) override;
protected:
    void twice(const juce::MouseEvent&) override {}
};

// a panel: opened by a hand, shut by it. A line of the strong colour on top, CLOSE always at the same place; its lines stand at the same height in every panel
class Sheet : public juce::Component
{
public:
    Sheet(Ctx&, const Measure&, std::function<void()> shut, uint32_t pieces = 0);
    Ctx& c;
    const Measure& z;
    Role colour = Role::kick;
    Big* close;
    void paint(juce::Graphics&) override;
    juce::Rectangle<int> inside() const;             // within its margins
    juce::Rectangle<int> line(int i) const;          // 0 its name's, 1 under it, 2 the foot
    juce::Rectangle<int> middle(bool second = true, bool foot = true) const;
    static void across(juce::Rectangle<int>, int gap, std::initializer_list<juce::Component*>);   // as wide as each wants, from the left
    virtual bool up() { return false; }              // ESC: one page back, in it
protected:
    virtual void face(juce::Graphics&) {}
    Board board;
};
int wantedOf(juce::Component&);          // what a button, a value, a row asks as its width

void sign(juce::Graphics&, Icon, juce::Point<float> middle, float letters, juce::Colour);   // a small mark, as large as the letters beside it
void says(juce::Graphics&, const juce::String&, juce::Rectangle<float>, const Measure&, juce::Justification = juce::Justification::centredLeft);   // a soft sentence, never cut
} // namespace win::clear
