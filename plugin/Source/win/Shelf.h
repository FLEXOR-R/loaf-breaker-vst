// LOAF BREAKER VST, the one window (28 Dec 2026, ONE VIEW): the list at the left, what things are chosen from. The twenty kicks, the library, the kits and the ready
// drums, the breaks (all, yours, the playlist), BRK SEQ's, the effects, the presets, the patterns: one list for all, as tiles or as rows, the ones in sight alone
// are made. One hand for all: a click takes (a kick at the next hit, a break at the loop's end: NEXT until then); the right button held, it is heard over the beat
// and nothing moves; a short right click, its acts; pulled, it goes onto a place, a pattern, the FM-1; the arrows go through them.
#pragma once
#include "Controls.h"
#include "Wave.h"
#include "../Fm1State.h"
#include "../Library.h"

namespace win
{
// the kick memory k (0..19) in hand, at the next hit: said twice, it is done once (what Main's take() does for a Hand::Kick)
void kickTo(Ctx&, int k);
void kitTo(Ctx&, int kit, int lane = 0);                      // a kit, 0..9: its three drums, or one (1 snare, 2 hat, 3 clap)
// COPY and PASTE of a kick (sub -1) or a drum (sub 0 SNARE, 1 HAT, 2 CLAP), from a memory (-1: in hand) or a sound of the library; one for every window
void copySound(Ctx&, int sub, int memory);
void copySound(const LibSound&);
const LibSound& copiedSound();                       // (there(): one is)
bool pasteSound(Ctx&, int sub, int memory);          // a step of UNDO; false: nothing copied of that kind
// from a sound to what the hand carries, its picture with it
Cargo carried(Ctx&, const LibEntry&);
// the small picture of a sound of the library (null: asked for, Library's change message says when)
std::shared_ptr<const LoafBreakerProcessor::Pic> smallPic(Ctx&, const LibEntry&);
void paintSmall(juce::Graphics&, juce::Rectangle<float>, const LoafBreakerProcessor::Pic&, Ctx&, float alpha, bool drum = false, bool grey = false);

class Shelf : public juce::Component, public juce::FileDragAndDropTarget, private juce::ChangeListener
{
public:
    enum Tab : uint8_t { Kicks, KickLib, Kits, DrumLib, OfBreak, Breaks, Mine, Playlist, Seqs, Effects, Presets, Pats, PatLib, TABS };
    struct Thing                                     // a line, or a tile
    {
        enum Kind : uint8_t { Kick, Kept, Kit, Piece, Break, File, Seq, Effect, Pattern } kind = Kick;
        juce::String name, right;                    // its name; its figures
        int n = -1;                                  // which memory, break, place of BRK SEQ, effect, pattern
        std::shared_ptr<const LibEntry> e;           // of the library
        std::shared_ptr<const juce::MemoryBlock> block[3];   // a kit's
        uint32_t crc[3] {};
        juce::File file;
        bool stars = false, star = false, empty = false, changed = false;   // (changed: since it was kept)
        uint8_t fm1 = 0;                             // 0 the same as the FM-1's, or not known; 1 changed here, 2 changed there
        bool same(const Thing& o) const { return kind == o.kind && name == o.name && right == o.right && n == o.n && e == o.e && stars == o.stars && star == o.star && empty == o.empty
                                                 && changed == o.changed && fm1 == o.fm1 && crc[0] == o.crc[0] && crc[1] == o.crc[1] && crc[2] == o.crc[2] && file == o.file; }
    };
    explicit Shelf(Ctx&);
    ~Shelf() override;
    static constexpr int leastWidth = 200, leastHeight = 260;
    static int wantedWidth(int windowWidth) { return windowWidth >= 1500 ? 300 : windowWidth < 1160 ? 216 : 244; }

    void show(const Hand&);                          // what is in hand: its list (the tab last used for that sound, for as long as the window is open)
    void open(Tab);                                  // a tab, as a click on its name
    Tab tab() const { return at; }
    void find();                                     // CTRL F: the keyboard in the search
    bool step(int dx, int dy);                       // the arrows: the next one, taken (one of the library: heard, ENTER takes it)
    bool enter();
    bool escape();                                   // what is heard let go of, then the search emptied; false: there was nothing
    void import();                                   // files or a folder chosen on the disk
    void folder();                                   // the library's own shown by the system
    enum Order : uint8_t { AsTheyCome, ByName, ByTempo, ByLength, ByDate, ByUse };
    void order(Order);                               // of the list in sight; kept for the user
    Order order() const;
    void tagged(const juce::StringArray&);           // the tags wanted, all of them
    const juce::StringArray& tagged() const { return tags; }
    juce::StringArray tagsThere() const;             // those the sounds of this tab have, the most frequent first
    std::shared_ptr<const LibEntry> entry() const { return last; }   // the library's one taken or heard last

    // what the window gives it
    std::function<void(std::shared_ptr<const LibEntry>)> onEntry;    // (the library's page shows it)
    std::function<void()> onFilter;                  // the tags, the order: others now (its strips)
    juce::String coming() const { return heardBrk != juce::String(c.x.m.brk) ? juce::String(c.x.m.brk) : juce::String(); }   // the break that comes in at the loop's end
    std::function<void(int draft)> onDraft;          // a sound file let go here: OwnBreaks' draft, being read (left out: added by itself with what was found)
    std::function<int(int kind /*0 a kick, 1 a pattern*/, int i)> fm1;   // 0 the same as the FM-1's, 1 changed here, 2 changed there, -1 not known (left out: Fm1State's)
    bool againstFm1 = false;                         // the FM-1's page is open: what is the same is quiet

    // (tests)
    bool comparing() const { return against.known || fm1 != nullptr; }   // (both sides known: what is quiet is the same)
    int things() const;
    const Thing* thing(int i) const;                 // in the list's order, whatever is in sight
    juce::Rectangle<int> place(int i) const;         // in the Shelf, where it is now (it may be out of sight)
    bool held(int i) const { const auto* t = thing(i); return t != nullptr && inHand(*t); }   // framed: it is in hand
    juce::Component* cell(int i);                    // brought into sight
    bool pictured(int i) const;                      // its picture is there
    int cells() const;                               // made
    float scrolled() const;
    juce::Component* part(const juce::String& name) const;   // "tabs", "search", "star", "tag 0" .., "folder", "more", "back"
    juce::String counted() const { return said; }    // "13 OF 32"
    const juce::StringArray& nothing() const { return empty; }

    void paint(juce::Graphics&) override;
    void resized() override;
    void lookAndFeelChanged() override { resized(); }
    bool isInterestedInFileDrag(const juce::StringArray&) override;
    void fileDragEnter(const juce::StringArray&, int, int) override { dropping = true; repaint(); }
    void fileDragExit(const juce::StringArray&) override { dropping = false; repaint(); }
    void filesDropped(const juce::StringArray&, int, int) override;
private:
    friend class LibraryPage;            // (its twenty places take what the list's tiles take)
    class Cell;
    class List;
    enum Style : uint8_t { Tile, Row, BreakRow, KitRow, Small, Word, FxRow, PatRow };
    struct Section
    {
        juce::String title, note;
        Role role = Role::dim;
        Style style = Row;
        int cols = 1, rowH = 24, titleH = 0;
        bool down = false;                           // read down its columns
        std::vector<Thing> v;
        int top = 0;                                 // (List's)
        int rows() const { return cols > 0 ? ((int) v.size() + cols - 1) / cols : 0; }
    };
    static int family(Hand::Kind);
    static std::vector<Tab> tabsOf(int family);
    void changeListenerCallback(juce::ChangeBroadcaster*) override;
    void told(const XModel::Moved&);
    void fill(bool keepPlace);                       // the tab's sections made again
    void kicks(std::vector<Section>&), kits(std::vector<Section>&), breaks(std::vector<Section>&), seqs(std::vector<Section>&), library(std::vector<Section>&), rest(std::vector<Section>&);
    void head();                                     // its search, its buttons
    void watch();                                    // what the model tells it
    bool searches() const { return at == KickLib || at == DrumLib || at == Presets || at == PatLib || at == Breaks || at == Mine; }
    bool tagsHere() const { return at == KickLib || at == DrumLib || at == PatLib; }
    int kindHere() const { return at == KickLib ? LibSound::Kick : at == DrumLib ? LibSound::Drum : at == PatLib ? LibSound::Pattern : LibSound::Preset; }
    int foot() const { return at == Breaks || at == Mine ? 24 : 0; }
    // a thing's hands
    void take(const Thing&, juce::Component& over);
    bool plays(int lane) const;                      // the pattern that plays has a step of that lane
    bool inHand(const Thing&) const;
    bool waits(const Thing&) const;                  // NEXT
    bool listens(const Thing&) const;                // it can be heard so
    bool listen(const Thing&);
    void leave();
    void star(const Thing&);
    void rename(const Thing&, juce::Component& over);
    MenuAsk acts(const Thing&, juce::Component& over);
    Cargo cargo(const Thing&, Cell&);
    Help help(const Thing&) const;
    bool takes(const Thing&, const Cargo&) const;
    juce::String would(const Thing&, const Cargo&) const;
    void given(const Thing&, const Cargo&);
    bool takesHere(const Cargo&) const;              // .. anywhere in the list: kept, put in the playlist
    juce::String wouldHere(const Cargo&) const;
    void givenHere(const Cargo&);
    void menuHere(juce::Point<int>);                 // the right button where there is nothing: IMPORT ..
    uint32_t kitUse(int n) const;                    // which of its three are in hand, a bit each
    void keep(int kind, int sub, int memory, const juce::String& name, juce::Component& over);
    void put(const LibSound&, int memory);           // into a memory, what was there said
    void ownFile(const juce::File&);
    void poll(int draft);
    std::function<void(bool, const juce::String&)> answer();
    juce::String kickName(int k) const;
    int drum() const { return hand.kind == Hand::Drum ? juce::jlimit(1, 3, hand.n) : 1; }
    uint8_t markOf(int kind, int i) const;
    void compared();
    struct { bool known = false; std::vector<Fm1State::Item> here, there; } against;   // the FM-1 beside this project, as last known
    void readKicks();
    void readDrums();
    std::shared_ptr<const LoafBreakerProcessor::Pic> hitPic(int i) const;   // FROM A BREAK's, 1..4 (null: not there yet)
    void readHits();
    std::map<juce::String, std::pair<std::shared_ptr<const LoafBreakerProcessor::Pic>, uint32_t>> hits;   // (.. the drum's settings it was made with: hitSeen)
    uint32_t hitSeen = 1;
    bool reading = false;
    bool small() const { return getWidth() < 230; }
    bool tall() const { return getHeight() >= 560; }

    Ctx& c;
    Hand hand;
    Tab at = Kicks, lastOf[8] {};
    juce::StringArray tags, empty;                   // (empty: what is said when nothing is found)
    juce::String said, category, lastBreak;
    bool starred = false, dropping = false, shown = false, heard = false;
    std::unique_ptr<Tabs> tabs;
    std::unique_ptr<Search> search;
    std::unique_ptr<Button> starB, more, back;
    std::vector<std::unique_ptr<Button>> tagB;
    std::unique_ptr<Pick> folderP;
    std::shared_ptr<win::Own> folderV;
    Overlay count;
    std::unique_ptr<List> list;
    std::shared_ptr<const LibEntry> last;
    juce::StringArray kickNames;                     // the twenty's, and their sounds'
    uint32_t kickCrc[20] {}, drumCrc[3] {};         // (the drums in hand)
    bool kickChanged[20] {};
    uint8_t kickFm1[20] {};
    uint32_t waveSeen = 0;                           // (the wave of the break that plays: another as it comes in)
    juce::String heardBrk;                           // the break that is heard
    uint32_t libSeen = 0, picsSeen = 0, looks = 0;
    juce::String state;                              // (what the cells show of the model)
    std::unique_ptr<juce::FileChooser> chooser;
    XModel::View view;
    JUCE_DECLARE_NON_COPYABLE(Shelf)
};
} // namespace win
