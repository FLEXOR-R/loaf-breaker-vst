// LOAF BREAKER VST, the clear window (2 Jan 2027). FLEXOR, 1 Jan: "la fenêtre de la VST est trop chargée, je la veux beaucoup plus claire": one screen a task (KICK, DRUMS,
// BREAK, PATTERN, FM-1), one thing large on each, seven large dials at the most; PLAY, the tempo, UNDO, MENU and the small pattern always at the same place; all the
// rest a click away, in a panel one opens and shuts oneself. KICK and PATTERN are built; what isn't yet opens in the window of one view, a line over it to come back.
#pragma once
#include "ClearParts.h"
#include "Help.h"
#include "Steps.h"

namespace win { class Main; class Patterns; class SheetHead; class KickView; struct MainMenu; }
namespace win::clear
{
class Window;
// one task's screen: all between the top line and the strip
class Screen : public juce::Component
{
public:
    explicit Screen(Window&);
    Window& w;
    Ctx& c;
    const Measure& z;
    virtual void shown() {}                          // it comes in front, or what is in hand is another
    virtual bool escape() { return false; }          // what is open shuts
    virtual bool key(const juce::KeyPress&) { return false; }
    virtual bool copy(bool /*paste*/) { return false; }
    virtual juce::Component* foot() { return nullptr; }   // its part of the strip, in place of the small loop
    virtual Role role() const { return Role::kick; }
    virtual juce::Component* named(const juce::String&) { return nullptr; }   // (tests)
};

class Window : public juce::Component, public juce::FileDragAndDropTarget, public Actions, private juce::ChangeListener
{
public:
    enum Task : uint8_t { Kick, Drums, Break, Pattern, Fm1, TASKS };
    explicit Window(LoafBreakerProcessor&);
    ~Window() override;
    struct Outside
    {
        std::function<void()> zoomed;                // the zoom is another
        std::function<void()> before, one;           // THE WINDOW OF BEFORE; the one of ONE VIEW, to stay in it
        std::function<void(const juce::String& what, std::function<void(Main&)>)> today;   // what isn't here yet, in the window of one view: what it is called, what to do there
        std::function<void(bool)> screen;
        std::function<bool()> whole;
    } outside;
    void tick();

    // ---- what is in hand ----
    Hand hand() const override { return h; }
    void take(const Hand&) override;                 // a kick, a pattern: here; the rest: where it is for now
    void group(const juce::String&) override {}
    void say(const juce::String&, Tone = Tone::Said) override;
    void ask(juce::Component&, const juce::String&, const juce::String&, const juce::StringArray&, std::function<void(int)>) override;
    void rename(juce::Component&, const juce::String&, std::function<void(juce::String)>) override;
    void files(const juce::StringArray&) override;
    void go(Task);
    Task task() const { return at; }
    void today(const juce::String& what, std::function<void(Main&)> f) { if (outside.today) outside.today(what, std::move(f)); }
    void choose(const juce::String& title, const juce::String& what, bool save, std::function<void(juce::File)>);
    void backupIn(const juce::File&);
    void menu();
    void play();
    juce::Component& sign();

    Ctx& ctx() { return c; }
    const Measure& measure() const { return z; }
    HelpLine& help() { return *line; }
    Patterns& patterns() { return *pats; }           // (its acts alone: it isn't seen)
    Steps& steps() { return hands; }
    Screen& screen(Task t) { return t == Pattern ? *pattern : *kick; }
    juce::Component* named(const juce::String&);     // "PLAY" "TEMPO" "UNDO" "REDO" "MENU" "TABS" "NAME" "KEYS" "FX" "MIX" "<" ">" "LOOP" "HOT" (tests)
    juce::Component* hello();
    juce::Rectangle<int> room() const { return middle; }
    int played = 0;
    LoafBreakerProcessor& proc;
    XModel x;

    void resized() override;
    void paint(juce::Graphics&) override;
    void lookAndFeelChanged() override { repaint(); }
    void mouseDown(const juce::MouseEvent&) override;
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
    class Letters; class Beat; class Loop; class Start; class Broken;
    void seen();
    void told(const XModel::Moved&);
    void strip();                                    // what the strip says
    bool playKey(int action, bool down);
    void act(int action);
    void letGo();
    void soundIn(const juce::File&);
    MenuAsk steps_(bool undo);
    void changeListenerCallback(juce::ChangeBroadcaster*) override;
    std::unique_ptr<HelpLine> line;
    Ctx c;
    Measure z;
    Hand h { Hand::Kick, 0, 0, {} };
    Task at = Kick;
    Steps hands;
    juce::Rectangle<int> middle;
    std::unique_ptr<Patterns> pats;
    std::unique_ptr<Letters> letters;
    std::unique_ptr<Beat> beat;
    std::unique_ptr<Loop> loop;
    Heads* tabs;
    Big *playB, *undoB, *redoB, *menuB, *left, *right, *hot, *keysB, *fxB, *mixB;
    Board board;
    std::unique_ptr<Screen> kick, pattern;
    std::unique_ptr<Start> first;
    std::unique_ptr<Broken> broken;
    std::unique_ptr<XModel::View> view;
    std::unique_ptr<juce::FileChooser> chooser;
    std::map<int, int> held;
    juce::String tells;                              // the strip's sentence
    bool clock = false, histFirst = true;
    int controller = 0;
    uint32_t deskSeen = 0, histSaid = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Window)
    friend struct win::MainMenu;
    friend class Start;
};
std::unique_ptr<Screen> kickScreen(Window&);         // ClearKick.cpp
std::unique_ptr<Screen> patternScreen(Window&);      // ClearPattern.cpp
} // namespace win::clear
