// The Shelf's two inner classes (Shelf.cpp, ShelfKinds.cpp alone)
#pragma once
#include "Shelf.h"
#include "Waves.h"
#include "Sheets.h"

namespace win
{
class Shelf::Cell : public Touch, public Target
{
public:
    explicit Cell(Shelf&);
    static constexpr int HOLD = 170;                 // ms: the right button held so long is not a click
    Shelf& s;
    Thing t;
    Style style = Row;
    int index = -1;
    Role role = Role::dim;
    bool aim = false, held = false;                  // (held: heard now, the right button down)
    void is(const Thing&, Style, int index, Role);
    void again();                                    // in hand, NEXT, the ring: painted if that moved
    void fresh();                                    // its picture is another: painted again
    bool quiet() const;
    bool seen() const { return drawn[0] != nullptr; }
    bool starAt(juce::Point<int>) const;
    juce::Image ghost(float scale);
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    Help helpNow() override;
    bool takes(const Cargo&, juce::Point<int>) override;
    juce::String would(const Cargo&, juce::Point<int>) override;
    void aimed(const Cargo*, juce::Point<int>) override;
    void given(const Cargo&, juce::Point<int>) override;
protected:
    void click(const juce::MouseEvent&) override;
    void twice(const juce::MouseEvent&) override;
    juce::String said() override { return t.name; }
private:
    uint32_t looks() const;
    bool sound(juce::Graphics&, juce::Rectangle<float>, int j, float alpha);
    const uint8_t* steps() const;
    std::shared_ptr<const LoafBreakerProcessor::Pic> picture(int j) const;
    const void* drawn[3] {};
    Still still[3];
    std::shared_ptr<const wave::Cols> cols;
    uint32_t face = 0;
    int press = 0;
    bool read = false;
};
class Shelf::List : public juce::Component, public Target
{
public:
    explicit List(Shelf&);
    Shelf& s;
    std::vector<Section> sections;
    std::vector<std::unique_ptr<Cell>> cells;
    int cursor = -1, tall = 0;
    float y = 0.0f;
    void set(std::vector<Section>&&, bool keepPlace);
    int count() const;
    const Thing* thing(int) const;
    juce::Rectangle<int> place(int) const;
    int beside(int i, int dx, int dy) const;
    void sight(int i);
    void to(float);
    void again() { for (auto& q : cells) if (q->isVisible()) q->again(); }
    void pictures() { for (auto& q : cells) if (q->isVisible()) q->fresh(); }
    void repaintAll() { for (auto& q : cells) if (q->isVisible()) q->repaint(); }
    void paint(juce::Graphics&) override;
    void resized() override { measure(); lay(); }
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent& e) override { pull = false; if (e.mods.isPopupMenu()) s.menuHere(e.getPosition()); }
    bool keyPressed(const juce::KeyPress&) override;
    void focusGained(FocusChangeType) override;
    void focusLost(FocusChangeType) override;
    bool takes(const Cargo& k, juce::Point<int>) override { return s.takesHere(k); }
    juce::String would(const Cargo& k, juce::Point<int>) override { return s.wouldHere(k); }
    void aimed(const Cargo* k, juce::Point<int>) override { if (aim != (k != nullptr)) { aim = k != nullptr; repaint(); } }
    void given(const Cargo& k, juce::Point<int>) override { aimed(nullptr, {}); s.givenHere(k); }
    void paintOverChildren(juce::Graphics& g) override { if (aim) box(g, getLocalBounds().toFloat(), Role::N, Role::value, 3.0f, 1.0f, true); }
private:
    void measure();
    void lay();
    juce::Rectangle<int> placeOf(const Section&, int) const;
    Overlay bar;
    bool pull = false, aim = false;
    float from = 0.0f;
    int fromY = 0;
};
} // namespace win
