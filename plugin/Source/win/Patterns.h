// The patterns (28 Dec 2026): sixteen in sight, each with its picture; under them what the one in hand brings with it (its kick, its break, its BRK SEQ, its MOTION) and
// the chain. A click: it plays next (at once when stopped); one carried onto another is copied there; carried into the chain, it is played after the others.
#pragma once
#include "Carry.h"
#include "Controls.h"
#include "Menu.h"

namespace win
{
juce::StringArray kicksNamed(LoafBreakerProcessor&);         // the twenty kicks' names, as they are now
class Patterns : public juce::Component, private juce::ChangeListener
{
public:
    explicit Patterns(Ctx&);
    ~Patterns() override;
    static int wantedHeight(bool tall) { return tall ? 36 + 2 + 28 : 28 + 2 + 24; }
    std::function<juce::StringArray(int pattern, bool midi)> files;   // AUDIO and MIDI pulled out of the window: their files (none: not made yet)
    int page() const { return first; }   // the first one in sight
    int inSight() const { return count; }
    int chain() const { return ch; }     // the chain in hand, 0..7
    juce::Rectangle<int> tile(int p) const;    // where a pattern's is ({}: on another page)
    juce::Rectangle<int> place(int i) const;   // where a place of the chain is
    juce::Component* named(const juce::String&) const;   // a button or a field by its name (tests)
    // ---- acts, for a menu or a key of the window too ----
    int inHand() const;                  // the pattern that plays, or is played next
    void go(int p);
    void copy(int p);
    void paste(int p);
    void clear(int p);
    void onto(int from, int to);         // a copy of it, whatever plays
    void own(int p, int what, int v);    // 0 its kick (1 + the memory), 1 its break (1 + its number), 2 its BRK SEQ (1 + its number, 255 THE BREAK); 0 none: what plays goes on
    int asked() const;                   // the one that waits for the loop's end (-1: none)
    void playChain();
    void link(int at, int p);            // the pattern put at that place of the chain (at its end: after the others)
    void unlink(int at);
    void placed(int at, const Cargo&);   // a pattern, or one of its own places, let go there
    void emptyChain();
    void takeChain(int);                 // the chain in hand
    std::vector<uint8_t> byHand(bool now = false) const;   // its places a hand put (0..63), without those that fill it up to four or eight
    // ---- what a pattern says and takes, wherever it is drawn (2 Jan 2027: the clear window's row too) ----
    bool written(int p) const;
    static juce::String copied();        // the pattern COPY took, "" none
    juce::String brings(int p);          // "KICK 3, AMEN 170"
    Help help(int p);
    MenuAsk menu(int p);
    bool takes(int p, const Cargo&) const;
    juce::String would(int p, const Cargo&) const;
    void given(int p, const Cargo&);
    enum Field : uint8_t { ItsKick, ItsBreak, ItsSeq, ItsSteps, ItsMotion, Then };
    ValueRef value(Field);               // of the one in hand, its list read again
    juce::String kickName(int v), breakName(int v), seqName(int v);   // (1..)
    void resized() override;
    void paint(juce::Graphics&) override;
private:
    class Tile;
    class Place;
    class Motion;
    void told(const XModel::Moved&);
    void changeListenerCallback(juce::ChangeBroadcaster*) override { kicksMoved(); show(); }   // (the library: a kick was given a name)
    void kicksMoved();
    void lay();
    void show();
    juce::StringArray kicks(), breaks(), seqs();
    void write(const juce::String& name, const std::vector<uint8_t>& byHand);
    void thenNames(Own&);
    Ctx& c;
    Board board;
    std::vector<std::unique_ptr<Tile>> tiles;
    std::vector<std::unique_ptr<Place>> places;
    Pick *pages, *kick, *brk, *seq, *steps, *motion, *chainP, *then;
    Button *copyB, *pasteB, *audio, *midi, *playB;
    int first = 0, count = 16, ch = 0, shown = -1, want = -1, chOn = -1, chPos = -1;
    double wantAt = 0.0;
    int nameX = 0, ownY = 0, dropW = 0, dropX = 0;
    bool blink = false, goes = false;
    bool named20 = false;                // the twenty kicks said again since they were read
    juce::StringArray kickNames, brkNames, seqNames;
    juce::String kickOf;
    friend class Tile;
    friend class Place;
    JUCE_DECLARE_NON_COPYABLE(Patterns)
};
} // namespace win
