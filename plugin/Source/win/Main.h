// LOAF BREAKER VST, the one window (29 Dec 2026, ONE VIEW, chosen by FLEXOR on pictures): all its parts at their places. One thing is in hand at a time: the list at the
// left, the picture, the two rows and the sheet are its; below, always there, the patterns, the tools, the lanes, the keys. Nothing opens over anything, nothing moves.
#pragma once
#include "BreakSteps.h"

namespace win
{
class Grid; class Patterns; class Keys; class KeysPage; class Drops; class Shelf; class LibraryPage; class DropPage; class SheetHead; class ChoiceRows; class SheetView; class SeqSheet;
class KickView; class DrumView; class OutStrip; class EqCard; class Fm1Panel; class TopBar; class HelpLine; class Hello; class NoCore;

// where everything is, in the window's own units (S/w47/d/e/ui.js, U.zones: the drawings' numbers)
struct Zones
{
    int W = 0, H = 0;
    bool big = false, small = false, tall = false;
    int lw = 244, x = 260, bw = 932;                 // the list's width; where the right part begins, its width
    juce::Rectangle<int> top, list, sound, pats, grid, keys, help;
    juce::Rectangle<int> head, pic, rows, sheet, side;   // the sound's: its head, its picture, the two rows, its sheet; the three EQs beside (1500 wide and over)
    static Zones of(int W, int H, const Hand&);
};

class Main : public juce::Component, public juce::FileDragAndDropTarget, public Actions, private juce::ChangeListener
{
public:
    explicit Main(LoafBreakerProcessor&);
    ~Main() override;

    // what the window around it does for it
    struct Outside
    {
        std::function<void()> zoomed;                // the zoom is another
        std::function<void()> before;                // THE WINDOW OF BEFORE
        std::function<void()> clear;                 // (2 Jan 2027) THE CLEAR WINDOW
        std::function<void(bool)> screen;            // the whole screen, or as it was
        std::function<bool()> whole;
    } outside;
    void tick();                                     // the window's clock (its messages, keys let go elsewhere)

    // ---- what is in hand ----
    Hand hand() const override { return h; }
    void take(const Hand&) override;
    void group(const juce::String&) override;
    void say(const juce::String&, Tone = Tone::Said) override;
    void ask(juce::Component&, const juce::String&, const juce::String&, const juce::StringArray&, std::function<void(int)>) override;
    void rename(juce::Component&, const juce::String&, std::function<void(juce::String)>) override;
    void files(const juce::StringArray&) override;
    void back();                                     // the sound that was in hand before the FM-1, the keys, a page
    void page(std::unique_ptr<juce::Component>);     // a page of text (or of keys) at the sound's place, until another thing is taken
    void menu();

    // ---- its parts (tests, a tour) ----
    Ctx& ctx() { return c; }
    const Zones& zones() const { return z; }
    TopBar& bar() { return *top; }
    juce::Component& sign();                         // (where MENU's own questions hang)
    Shelf& shelf() { return *list; }
    Grid& grid() { return *lanes; }
    Patterns& patterns() { return *pats; }
    Keys& keys() { return *foot; }
    HelpLine& help() { return *line; }
    Fm1Panel& fm1() { return *machine; }
    SheetHead& head() { return *soundHead; }
    ChoiceRows& rows() { return *choice; }
    SheetView& sheet() { return *columns; }
    SeqSheet& seq() { return *seqs; }
    KickView& kick() { return *kickV; }
    BreakView& brk() { return *breakV; }
    DrumView& drum() { return *drumV; }
    KeysPage* keysPage() { return live.get(); }
    Drops* drops() { return dropsV.get(); }
    LibraryPage* library() { return lib.get(); }
    DropPage* dropped() { return drop.get(); }
    juce::Component* pageNow() { return text.get(); }
    int played = 0;                                  // keys the computer's keyboard played (tests)
    juce::Component* hello();                        // the first time's line (null: gone for good)

    void resized() override;
    void paint(juce::Graphics&) override;
    void lookAndFeelChanged() override { repaint(); }
    void mouseDown(const juce::MouseEvent&) override;   // (of any part: which one the keyboard's letters go to)
    void mouseEnter(const juce::MouseEvent&) override;  // (.. AUDIO, MIDI: their file begun before the hand pulls it)
    bool keyPressed(const juce::KeyPress&) override;
    bool keyStateChanged(bool) override;
    void visibilityChanged() override { seen(); }
    void parentHierarchyChanged() override { seen(); }
    bool isInterestedInFileDrag(const juce::StringArray&) override;
    void fileDragEnter(const juce::StringArray&, int, int) override;
    void fileDragMove(const juce::StringArray& f, int px, int py) override { fileDragEnter(f, px, py); }
    void fileDragExit(const juce::StringArray&) override;
    void filesDropped(const juce::StringArray&, int, int) override;
private:
    enum Place : uint8_t { InList, InLanes, InPatterns, InSound };
    void seen();
    void lay();
    void told(const XModel::Moved&);
    void act(int action);                            // KeyMap's, that isn't held
    bool playKey(int action, bool down);
    void show();                                     // every place shows what is in hand
    void backupIn(const juce::File&);                // a .bak: into this, or onto the FM-1
    void soundIn(const juce::File&);                 // a kick or a drum's: into the place in hand, or kept
    void choose(const juce::String& title, const juce::String& what, bool save, std::function<void(juce::File)>);
    void changeListenerCallback(juce::ChangeBroadcaster*) override;
    void letGo();                                    // the computer's keys held, all of them
    bool copy(bool paste);
    std::unique_ptr<juce::Component> pictureOf(const juce::String& key, XModel::Ad);
    LoafBreakerProcessor& proc;
    XModel x;
    std::unique_ptr<HelpLine> line;
    Ctx c;
    Hand h, was;                                     // in hand; the last sound that was
    Zones z;
    std::unique_ptr<Fm1Panel> machine;
    std::unique_ptr<TopBar> top;
    std::unique_ptr<Shelf> list;
    std::unique_ptr<SheetHead> soundHead;
    std::unique_ptr<KickView> kickV;
    std::unique_ptr<BreakView> breakV;
    std::unique_ptr<DrumView> drumV;
    std::unique_ptr<juce::Component> outV;
    std::unique_ptr<ChoiceRows> choice;
    std::unique_ptr<SheetView> columns;
    std::unique_ptr<SeqSheet> seqs;
    std::unique_ptr<EqCard> eqs;
    std::unique_ptr<OutStrip> strip;
    std::unique_ptr<Grid> lanes;
    std::unique_ptr<Patterns> pats;
    std::unique_ptr<Keys> foot;
    // made when they are first wanted
    std::unique_ptr<KeysPage> live;
    std::unique_ptr<Drops> dropsV;
    std::unique_ptr<LibraryPage> lib;
    std::unique_ptr<DropPage> drop;
    std::unique_ptr<juce::Component> text;
    std::unique_ptr<Hello> first;
    std::unique_ptr<NoCore> noCore;                  // (the engine's file isn't there, or isn't the right one)
    std::unique_ptr<XModel::View> view;
    std::unique_ptr<juce::FileChooser> chooser;
    std::map<int, int> held;                         // the computer's keys down: the key's code, its action
    BreakSteps::Wrote wrote;                         // the break steps AS RECORDED put out, for YOURS
    Place place = InList;
    bool dropping = false, clock = false;
    int controller = 0;
    uint32_t deskSeen = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Main)
    friend struct MainMenu;
    friend class Hello;
    friend class NoCore;
};
} // namespace win
