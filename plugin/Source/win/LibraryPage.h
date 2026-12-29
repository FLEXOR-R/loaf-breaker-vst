// The library's page (28 Dec 2026, FLEXOR's ONE VIEW: S/w47/d/e/12_find.png), at the right of the list (Shelf, its tab LIBRARY): the sound shown there, large, over
// 700 ms and the beat; its styles and its order; what can be done to its file; and the twenty places it can be let go on, each keeping its own name and wave until then.
// And a sound file dropped in the window, before it is a break: DropPage.
#pragma once
#include "Shelf.h"
#include "Waves.h"
#include "../OwnBreaks.h"

namespace win
{
class LibraryPage : public juce::Component
{
public:
    LibraryPage(Ctx&, Shelf&);           // (it takes Shelf::onEntry)
    ~LibraryPage() override;
    static constexpr int leastWidth = 640, leastHeight = 236;
    static int wantedHeight(int windowHeight) { return windowHeight >= 900 ? 470 : 344; }

    void show(std::shared_ptr<const LibEntry>);      // null: the first of the list
    std::shared_ptr<const LibEntry> entry() const { return e; }
    juce::Component* place(int k) const;             // one of the twenty (tests, the drop's light)
    juce::Component* part(const juce::String& name) const;   // tests: "play", "file", "tag 0", "by name", "star", "name", "out"
    void paint(juce::Graphics&) override;
    void resized() override;
    void visibilityChanged() override;
private:
    class Place;
    void told(const XModel::Moved&);
    void ask();
    std::shared_ptr<const LibEntry> mine() const;    // the kick in hand, if the list has it
    void refresh();                      // the buttons, from what is shown
    juce::String saying() const;
    Ctx& c;
    Shelf& s;
    XModel::View view;
    std::shared_ptr<const LibEntry> e;
    std::vector<std::unique_ptr<Place>> places;
    std::unique_ptr<Button> play, folder, all, starB, nameB, fileB, outB;
    std::vector<std::unique_ptr<Button>> tagB, orderB;
    std::vector<std::unique_ptr<juce::Component>> no;
    Still still;
    juce::Rectangle<int> headR, picR, styleR, orderR, doR, twentyR;
    float beat = 0.0f;
    uint32_t looks = 0, seen = 0;
    bool drawnSeen = false;
    int from = 0;                                    // the kick in hand when it was last open
    bool sure = false;                               // what it shows was found or clicked: else it is the list's first, until the kick in hand is in the list
    juce::String state;
};

// a sound file dropped in: its tempo, its bars, its first beat put right by hand and by ear, then ADD (OwnBreaks' draft). Shelf::onDraft gives the id
class DropPage : public juce::Component
{
public:
    explicit DropPage(Ctx&, std::function<void(int number)> done);   // done: added (the break's number, played already), or left (-1)
    ~DropPage() override;
    static constexpr int leastWidth = 560, leastHeight = 150;
    static int wantedHeight(int windowHeight) { return windowHeight >= 900 ? 300 : 230; }
    void show(int draft);
    int draft() const { return id; }
    bool keyPressed(const juce::KeyPress&) override;
    juce::Component* part(const juce::String& name) const;   // tests: "name", "bpm", "half", "twice", "bars", "hear", "add", "leave", "view"
    void paint(juce::Graphics&) override;
    void resized() override;
private:
    void read();
    void leave();
    void hear(bool);
    Ctx& c;
    std::function<void(int)> done;
    std::unique_ptr<DraftView> v;
    std::unique_ptr<Button> name, bpm, half, twice, bars, hearB, add, leaveB;
    OwnBreaks::Draft d;
    uint32_t serial = 0;
    int id = 0;
    bool heard = false;
};
} // namespace win
