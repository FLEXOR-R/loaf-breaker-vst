// The pattern written by hand (28 Dec 2026): a line of tools, a ruler, a lane a sound (KICK SNARE HAT CLAP BREAK, then OUT), at the left each sound's name and level.
// A click puts a step or takes it; a drag draws; with SHIFT, from the ruler or from between two lanes it frames steps, and what the tools line turns is theirs.
// The whole width of the window: Grid.setBounds(8, y, W - 16, wantedHeight(tall)), `left` the list's width over it.
#pragma once
#include "Controls.h"
#include "Steps.h"

namespace win
{
class Grid : public juce::Component, private juce::ChangeListener
{
public:
    explicit Grid(Ctx&);
    ~Grid() override;
    enum { Out = Steps::Lanes, Rows };   // the lanes there are: Steps' and OUT
    int left = 244;                      // the heads' width (the list's over them); then 8, then the steps
    static int wantedHeight(bool tall) { return tall ? 28 + 18 + 240 : 24 + 18 + 160; }   // what the drawings give it (tall: a window 900 high)
    static int leastHeight() { return 24 + 18 + 147; }
    void outStrip(juce::Component* s);   // what goes out, drawn by its own part: laid in the last lane (not owned)
    void inHand(const Hand&);            // the window's: whose lane is filled; the tools are its (a step put elsewhere takes the tools there, not the sound in hand)
    Steps steps;
    int sight = 0;                       // steps in sight: 16, 32, 64; 0 as long as the pattern
    int from = 0;                        // the first one seen
    int seen() const;
    void look(int steps, int first);     // sight and from
    bool bseqRows = false;               // the break's lane shows BRK SEQ's rows instead
    int tall = -1;                       // the lane given more height (-1: none)
    void raise(int lane);
    juce::Rectangle<int> row(int lane) const;   // in the Grid's own coordinates (its steps)
    juce::Rectangle<int> cell(int lane, int s) const;   // (s: the pattern's; tests, the keyboard)
    juce::Rectangle<int> ruler() const;
    void resized() override;
    void paint(juce::Graphics&) override;
    bool keyPressed(const juce::KeyPress&) override;
    void lookAndFeelChanged() override;
    juce::Component& lanes();            // where the mouse draws (tests)
    juce::Component* tool(const juce::String& name) const;   // a button of the tools line by its name (tests)
private:
    class Area;
    class Head;
    class Drums;
    struct Tools;
    void told(const XModel::Moved&);
    void changeListenerCallback(juce::ChangeBroadcaster*) override;   // (the library: the kick was given a name)
    void again();                        // the hand's side moved: what shows it is painted
    Ctx& c;
    std::unique_ptr<Board> board;
    std::unique_ptr<Area> area;
    std::unique_ptr<Tools> tools;
    std::unique_ptr<Drums> drums;
    std::vector<std::unique_ptr<Head>> heads;
    juce::Component* strip = nullptr;
    bool lit(int lane) const;
    int shown = -2;                      // the lane whose sound is in hand (-1: none of them; -2: nobody says, the tools' own)
    int ty = 0, th = 24, ry = 0, y[Rows] {}, h[Rows] {};
    JUCE_DECLARE_NON_COPYABLE(Grid)
};
} // namespace win
