// The window's top line (28 Dec 2026): LOAF LORD and the letters, PLAY, REC, the tempo and where it comes from, UNDO REDO, A B, how loud it is, the FM-1's sign, MENU.
// The same at every size: what a narrow window has no room for is in a right click or in MENU.
#pragma once
#include "Fm1Panel.h"

namespace win
{
class TopBar : public juce::Component
{
public:
    TopBar(Ctx&, Fm1Panel&);
    ~TopBar() override;
    std::function<void()> menu, about;               // MENU pressed; the letters clicked
    static int wantedHeight(int w, int h) { return h >= 900 ? 50 : w < 1160 ? 40 : 44; }
    void lay(int listEnd, int windowW, int windowH); // (its bounds are the window's whole width; listEnd: where the list stops, PLAY begins 8 after)
    void play();                                     // as a press on PLAY (SPACE)
    void tap();                                      // the tempo beaten by hand, once more
    juce::Component* named(const juce::String&) const;   // "PLAY" "REC" "TEMPO" "FROM" "UNDO" "REDO" "A" "B" "A TO B" "MENU" "NAME" (tests, a tour)
    Fm1Sign& sign() { return *fm1; }
    void paint(juce::Graphics&) override;
private:
    class Tempo;
    class Meter;
    class Face;
    void told(const XModel::Moved&);
    void ab(int side);
    MenuAsk steps(bool undo);
    Ctx& c;
    Board board;
    std::unique_ptr<Face> face;
    std::unique_ptr<Tempo> tempo;
    std::unique_ptr<Meter> meter;
    std::unique_ptr<Fm1Sign> fm1;
    Button *playB, *recB, *undoB, *redoB, *aB, *bB, *toB, *menuB;
    Pick* from;
    uint32_t histSaid = 0;
    bool first = true;
    JUCE_DECLARE_NON_COPYABLE(TopBar)
};
// where its tempo comes from (the same three for the bar and for MENU)
std::shared_ptr<Own> tempoFrom(Ctx&);
ValueRef tempoValue(Ctx&);                           // the tempo itself, 40 to 300 (its index: from 40)
void press(LoafBreakerProcessor&, int button);       // one of the FM-1's buttons, pressed and let go (LB_PLAY ..)
} // namespace win
