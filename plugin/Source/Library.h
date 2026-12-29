// LOAF BREAKER VST (28 Dec 2026): the sounds and patterns kept: kicks, patterns, drums, presets, breaks, each with its name, tags and star; found, heard
// in the beat, loaded. One list of what the folders of Documents/LOAF BREAKER hold, what the project has in hand and what the plugin comes with; two equal
// sounds are one line of it. Its files and its reading are a thread's of its own: whoever asks never waits for a disk.
#pragma once
#include "PluginProcessor.h"
#include <deque>
#include <functional>
#include <map>
#include <set>

// one sound or pattern out of its place: its block as the core gives it (lbcore.h: a kick's, a pattern's, a drum's); a break is its number in the core; a
// preset a project's bytes
struct LibSound
{
    enum Kind { Kick, Pattern, Drum, Break, Preset, KINDS };
    int kind = Kick;
    int sub = 0;                                  // a drum: 0 SNARE, 1 HAT, 2 CLAP; a break: its number
    juce::String name;
    juce::MemoryBlock block;
    bool there() const { return kind == Break ? sub >= 0 : block.getSize() > 0; }
};

struct LibEntry
{
    int kind = LibSound::Kick, sub = 0;
    juce::String name, key;                       // (key: which sound it is, for good: its line in the index)
    juce::StringArray tags, autoTags;             // the player's own words; those worked out from the sound (LONG, TUNED TO F#1, 170 BPM ..)
    juce::String facts;                           // a line of plain words
    bool star = false;
    juce::int64 date = 0, used = 0;               // its file's; when it was last taken (ms, 0 never)
    enum { InProject = 1, InFile = 2, Factory = 4 };
    int where = 0;
    juce::uint64 mems = 0;                        // the project's memories (or patterns) that hold it, a bit each
    juce::File file;
    juce::String folder;                          // (under its kind's own: "HARD/OLD", "" there)
    uint32_t crc = 0;                             // its block's (0: a preset, a break)
    juce::uint64 pic = 0;                         // its picture's key: the same sound, the same picture
    uint8_t look[40] {};                          // a pattern's picture, as lb_patterns'
    std::shared_ptr<const juce::MemoryBlock> block;   // (none: a preset, a break)
    juce::StringArray also;                       // the other names it has (a second file ..)
    std::string hay;                              // what the words are looked for in
};
struct LibList { std::vector<std::shared_ptr<const LibEntry>> all; int bad = 0; juce::StringArray badNames; uint32_t serial = 0; bool whole = false;
                 std::set<uint32_t> born; };         // (all: by name; whole: every file read; born: the twenty kicks of a new project, whatever the edition: not changed, only not listed)

struct LibAsk
{
    juce::String words;                           // in any order, each somewhere
    int kinds = 0;                                // a bit a LibSound::Kind, 0 all
    int sub = -1;                                 // a drum's: 0 SNARE, 1 HAT, 2 CLAP, -1 any
    bool starred = false;
    int where = 0;                                // LibEntry's bits, 0 anywhere
    juce::StringArray tags;                       // every one of them
    enum Order { Name, Date, Used } order = Name; // (Date and Used: the latest first)
};

// a sound's columns, the FM-1's own bands (Silent.cpp): `frames` of it, stereo at 44.1 kHz, `ms` long, in n columns
std::shared_ptr<LoafBreakerProcessor::Pic> soundPicture(const float* lr, int frames, int ms, int n);

class Hear;
// (a change message, on the message thread, when the list or one of the small pictures asked for is new: nobody has to look by itself)
class Library : public ProjectPart, public juce::ChangeBroadcaster
{
public:
    explicit Library(LoafBreakerProcessor& p);
    ~Library() override;

    // ---- the list (any thread but the audio's; none of them waits) ----
    void look();                                  // the folders and the project read again, by its thread; list() moves when something has
    void again();                                 // the project alone read again (its sounds, their names), not the folders: after an UNDO, a knob turned
    std::shared_ptr<const LibList> list() const;
    static std::vector<int> find(const LibList& l, const LibAsk& a);   // the places in l.all, in order
    static juce::StringArray tags(const LibList& l);                   // the player's words, once each
    // a kick's picture, PIC columns over a second (lbcore.h lb_pic: five numbers a column: the wave, lows, mids, highs, peak): false: not yet, asked for now. (A pattern's: LibEntry::look)
    static constexpr int PIC = 64;
    bool picture(const LibEntry& e, std::vector<float>& cols);
    // a kick's or a drum's, as the window's other small ones are (the FM-1's own bands): null: not yet, asked for now, the last one asked first; picsMade() moves as one is
    // there. Drawn in this part's own core: the one that plays and the window's data know nothing of it
    std::shared_ptr<const LoafBreakerProcessor::Pic> small(int kind, int sub, uint32_t crc, const std::shared_ptr<const juce::MemoryBlock>& block);
    uint32_t picsMade() const { return nPics.load(); }
    juce::String said() const;                    // what went wrong with the disk last, "" nothing
    bool busy() const { return todo.load() > 0; } // (its thread has something to do still)

    // ---- a sound's own name, star, tags: in the index beside the files; a name goes to the project's memories that hold it too ----
    void star(const LibEntry& e, bool on);
    void rename(const LibEntry& e, const juce::String& name);
    void tag(const LibEntry& e, const juce::StringArray& words);

    // ---- heard before it is taken (Hear.h): the music plays: in the loop, from the next beat, until another is, take() or leave(); stopped: alone, once.
    // Nothing of the project moves ----
    bool listen(const LibSound& s);               // false: not a kind that can be heard so (a preset)
    bool listen(const LibEntry& e) { return listen(sound(e)); }
    void leave();                                 // the loop that plays again, on a beat
    const Hear& ear() const { return *hear; }     // (what is heard, how fast it came)

    // ---- taken and kept (the message thread) ----
    LibSound sound(const LibEntry& e) const;      // (a preset: no block, openPreset reads it)
    // in the core's hand, a step of UNDO: a kick into memory `place` (0..19), a pattern into pattern `place` (0..63), a break as pattern `place`'s own; -1:
    // the kick, the drum or the pattern in hand, everybody's break
    bool take(const LibSound& s, int place = -1);
    using Then = std::function<void(bool ok, const juce::String& said)>;   // (on the message thread, later)
    void openPreset(const LibEntry& e, Then then);
    // a file made: of a sound; of a memory of the project (-1: in hand); of the project whole. `name` "": the one proposed
    void keep(const LibSound& s, const juce::String& folder, Then then);
    void keepFrom(int kind, int sub, int place, const juce::String& name, Then then);
    void keepPreset(const juce::String& name, Then then);
    // files, and folders whole, from anywhere on the disk: copied into the library's own folders (a folder keeps its name there). Nothing is written over: another
    // sound of the same name has a number after it, the same sound isn't there twice
    static bool brings(const juce::File& f);      // (its name says one of ours, or it is a folder)
    void bring(const juce::StringArray& paths, Then then);
    // a file out of the library: it goes to Documents/LOAF BREAKER/Taken out, never deleted; putBack: where it was
    void takeOut(const LibEntry& e, Then then);
    void putBack(Then then);                      // (the last one taken out, then the one before)
    juce::String takenOut() const;                // its name, "" none

    // ---- the project's things by name: its 20 kicks and 64 patterns ----
    juce::String nameOf(int kind, int i) const;   // LibSound::Kick or Pattern; "" the player gave none
    void setName(int kind, int i, const juce::String& name);
    juce::String proposed(int kind, int i) const; // nameOf, or what it is called without one

    // ---- a line of text (a chat, a mail) ----
    static juce::String toText(const LibSound& s);   // a kick, a drum, a pattern; "" not one
    // any text at all: the sound in it, or what is wrong, in a sentence
    static bool readText(const juce::String& text, LibSound& out, juce::String& said);   // (its letters alone)
    bool fromText(const juce::String& text, LibSound& out, juce::String& said);          // (and the core knows it)

    // one of its files (.lbkick, .lbdrum, .lbpattern), wherever it is, nothing kept: what is dropped on the window, before it is asked where it goes (29 Dec 2026)
    bool fromFile(const juce::File& f, LibSound& out, juce::String& said);

    uint32_t tag() const override { return fourLetters('L', 'B', 'N', '1'); }
    juce::MemoryBlock save() override;
    void load(const juce::MemoryBlock& b) override;

    static const char* kindName(int kind, int sub = 0);

private:
    LoafBreakerProcessor& proc;
    std::unique_ptr<Hear> hear;
    // its thread: one thing after the other
    struct Files : juce::Thread {
        explicit Files(Library& l) : juce::Thread("LOAF BREAKER library"), lib(l) {}
        Library& lib;
        void run() override { lib.run(); }
    } files { *this };
    void run();
    void post(std::function<void()> f, bool must = false);   // (must: done even as the plugin is shut)
    struct Job { std::function<void()> f; bool must; };
    juce::CriticalSection postLock;
    std::deque<Job> jobs;
    std::atomic<int> todo { 0 };
    std::atomic<bool> looks { false }, agains { false };
    std::shared_ptr<std::atomic<bool>> alive { std::make_shared<std::atomic<bool>>(true) };
    void later(Then then, bool ok, const juce::String& s);   // to the message thread

    // what a file or a block says of itself, worked out once
    struct Raw { LibSound s; uint32_t crc = 0; juce::String facts, folder; juce::StringArray autoTags; juce::int64 date = 0, size = 0; uint8_t look[40] {};
                 std::shared_ptr<const juce::MemoryBlock> block; bool good = false; };
    static bool describe(Core& c, Raw& r);
    struct Factory { std::vector<Raw> all; std::map<uint32_t, uint32_t> same; std::set<uint32_t> born; };   // (same: a new project's kicks, which are those of the list set by another way)
    static const Factory& factory(Core& c);
    Core bench;                                   // (its thread's: a core that only reads, let go of after a minute)
    bool benchUp();
    double benchAt = 0.0;
    std::map<juce::String, Raw> onDisk;           // (its thread's)
    int unread = 0;
    bool scanned = false;
    void scan();
    void publish();
    bool write(const LibSound& s, const juce::String& folder, juce::String& what);
    static juce::File home(int kind);
    std::vector<std::pair<juce::File, juce::File>> gone;   // (dataLock) where each was, where it is
    std::atomic<bool> stale { false };            // (a name or a tag changed: the list made again)

    mutable juce::SpinLock listLock;
    std::shared_ptr<const LibList> shown { std::make_shared<LibList>() };
    std::atomic<uint32_t> serials { 0 };
    juce::uint64 shownSum = 0;                    // (its thread's: what publish last said)
    juce::CriticalSection patchLock;              // (one maker of a list at a time)
    static void hayOf(LibEntry& e);

    juce::CriticalSection picLock;
    std::map<juce::uint64, std::vector<float>> pics;
    std::vector<std::pair<juce::uint64, std::shared_ptr<const juce::MemoryBlock>>> picAsk;
    struct SmallAsk { juce::uint64 key; int kind, sub; std::shared_ptr<const juce::MemoryBlock> block; };
    std::map<juce::uint64, std::shared_ptr<const LoafBreakerProcessor::Pic>> smalls;   // (null: it can't be drawn)
    std::vector<SmallAsk> smallAsk;
    std::atomic<uint32_t> nPics { 0 };

    // the index (dataLock)
    struct Line { bool star = false; juce::int64 used = 0; juce::String name, tags, rest; };
    struct Op { juce::String key; int what; juce::String value; };   // 0 star, 1 used, 2 name, 3 tags
    using Index = std::map<juce::String, Line>;
    static void apply(Index& x, const std::vector<Op>& v);
    static juce::File indexFile();
    static bool readIndex(Index& x, juce::String& head);
    bool writeIndex();
    void change(const Op& op);
    mutable juce::CriticalSection dataLock;
    Index index;
    std::vector<Op> ops;                          // (not written yet)
    juce::int64 indexDate = 0, indexSize = -1;
    double retryAt = 0.0;
    juce::String trouble;

    // the project (dataLock)
    static constexpr int NK = 20, NP = 64;
    struct Named { juce::String name, call; uint32_t crc = 0; bool fresh = false; juce::MemoryBlock last; uint32_t since = 0; };   // (call: the core's own name for it;
                                                  // fresh: just read from a project whose sounds are not in place yet)
    Named names[NK + NP];
    double loadedAt = 0.0;
    std::map<uint32_t, juce::String> known;       // every sound seen: the name it had
    struct Held { LibSound s; uint32_t crc = 0; int at = -1; juce::String call; uint32_t since = 0; };   // (at: its memory, -1 a drum in hand; since: how many were taken when it was read)
    std::atomic<uint32_t> taken { 0 };
    std::vector<Held> inProject;
    std::map<uint32_t, Raw> told;                 // (its thread's: what the project's sounds say, by sound)
    bool readProject(std::vector<Held>& v);       // from the silent core; no lock held
    void settle(const std::vector<Held>& now);
    static int slot(int kind, int i) { return kind == LibSound::Kick && i >= 0 && i < NK ? i : kind == LibSound::Pattern && i >= 0 && i < NP ? NK + i : -1; }
};
