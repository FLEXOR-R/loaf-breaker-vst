// The keys (28 Dec 2026): the window's lowest row. What the white keys play, the DROP, then the FM-1's 27 keys at their places, sixteen white and eleven black, each
// with what it does and the computer's key that plays it. Left click: that key in hand, its settings in the sheet; the right button held plays it, from key to key
// without letting go; the computer's keys, a MIDI keyboard and the FM-1 light them too. The whole width of the window: Keys.setBounds(8, y, W - 16, height).
#pragma once
#include "Controls.h"

namespace win
{
// ---- the keys as everybody here counts them: 0..26 from the left, black (0..10) or white (0..15) ----
struct KeyAt { bool black = false; int i = 0; };
KeyAt keyAt(int n);
int keyNo(bool black, int i);
juce::String keySays(int n);                     // the computer's key that plays it ("Q"; "" none)

// ---- what the white keys play. The machine decides it by the page it shows (HOME PERFORM: the slices; HOME KICKS: the KICK KEYS; ARP EFFECTS; HOME MY KEYS), so a
// hand here presses its buttons, HOME, ARP, SELECT, until that page is there. One truth: whoever shows it reads it from the machine. ----
class WhiteJob : private juce::Timer
{
public:
    enum Job : int8_t { Other = -1, Slices, KickKeys, Effects, MyKeys };
    explicit WhiteJob(XModel& m) : x(m) {}
    static std::shared_ptr<WhiteJob> of(XModel&);   // the same for every part of a window
    std::function<void(Job)> lost;       // it wouldn't go there (the keys' row says so)
    Job now() const;                     // (Other: a page of the FM-1 where they do something else)
    Job shown() const { return want == Other ? now() : want; }   // where it is going, at once
    bool hasMine() const { return mine; }   // (MY KEYS: a page there is when the machine has it on)
    void seen();                         // the model moved (each part's told() says so)
    void go(Job);
private:
    void timerCallback() override;
    void give();
    int tab(const char*) const;
    XModel& x;
    Job want = Other;
    int tries = 0, wait = 0, stays = 0;
    juce::String last;                   // the page it was asked from
    bool mine = false, replace = false;
};

// ---- a black key's functions by name ----
enum Layer : int { Alone, WithSel, WithRec, WithBoth, Layers };
const char* layerName(int);
int fnOf(const XModel&, int black, int layer);   // BKF_*; -1 none, or its own (a layer with nothing given)
juce::String fnName(const XModel&, int fn);      // "FREEZE"
juce::String fnSentence(const juce::String& name);  // what it does, in one line
bool rollFn(int fn);
void giveFn(Ctx&, juce::Component& over, int black, int layer, int fn);   // that function on that key (-1: its own again); a ready layout stays as it is: YOURS takes it, asked first when it has keys

// ---- playing a key by hand: what is down, let go for sure ----
class Playing
{
public:
    explicit Playing(Ctx& cc) : c(cc) {}
    ~Playing() { up(); }
    void down(int key, int layer = 0);   // (the one before let go)
    void up();
    int key() const { return k; }
private:
    Ctx& c;
    int k = -1, buttons = 0;
};

class Keys : public juce::Component
{
public:
    explicit Keys(Ctx&);
    ~Keys() override;
    int left = 244;                      // the list's width, over the two boxes; then 8, then the keys
    static int wantedHeight(bool small, bool tall) { return tall ? 84 : small ? 60 : 64; }
    void handMoved();                    // the window's: another thing in hand
    void drop();                         // the DROP's button, as a click on it
    juce::Component& key(int n) const;   // 0..26 (tests, a tour)
    juce::Component& named(const juce::String& name) const;   // "WHITE KEYS", "DROP", "SLICES" ..
    void resized() override;
    void paint(juce::Graphics&) override;
private:
    class Which;
    class Drop;
    class Key;
    void told(const XModel::Moved&);
    void look();                         // each key as it is now: those that changed are painted
    int layer() const;                   // the layer in hand
    Ctx& c;
    std::shared_ptr<WhiteJob> job;
    Playing play;
    std::unique_ptr<Which> which;
    std::unique_ptr<Drop> dropB;
    std::vector<std::unique_ptr<Key>> keys;   // black over white: 0..26
    Board board;
    JUCE_DECLARE_NON_COPYABLE(Keys)
};

// a slice of the break playing, drawn small: its wave in colour (or in one: `flat`)
void slicePicture(juce::Graphics&, juce::Rectangle<float>, const XModel&, int slice, const juce::Colour* flat = nullptr);
Role sliceRoleOf(const XModel&, int slice);
juce::String sliceRoleName(const XModel&, int slice);
// a rhythm of KICK KEYS: sixteen places, or twelve
void rhythmPicture(juce::Graphics&, juce::Rectangle<float>, uint32_t mask, bool triplets, juce::Colour hit, juce::Colour rest, float bar = 2.0f, float low = 3.0f);
} // namespace win
