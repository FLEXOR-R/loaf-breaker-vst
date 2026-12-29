// LOAF BREAKER VST (28 Dec 2026): breaks of the player's own, made from sound files dropped in: their tempo and their first bar found (BreakCut.h), cut,
// put after the plugin's own breaks and kept in the project, which opens with them on another computer. Every file taken is kept as it was, with
// the numbers it was given, in Documents/LOAF BREAKER/Breaks.
//   A file dropped is a Draft: what was found, said in a sentence, numbers the player changes (each change is there at once), heard, then added.
//   A break added has a number for good: the patterns play a break by its number. Taken out, its number is nobody's in that project.
#pragma once
#include "Core.h"
#include "Parts.h"
#include <deque>

// one break that isn't the plugin's first ones: never changed once made, shared by the project, its UNDO and the bank being made
struct OwnBreak
{
    enum Kind { Gone, Own, Plugins } kind = Own;  // (Gone: a number whose break was taken out; Plugins: one of the plugin's, that it had not when the project got breaks of its own)
    juce::String name, file;                      // (12 letters at most; the file it was made from)
    juce::uint64 hash = 0;                        // the file's
    double bpm = 170.0, start = 0.0;              // what it was cut with
    int bars = 2;
    std::vector<int16_t> pcm;
    juce::MemoryBlock flac;                       // the same, as a project keeps it
    bool same(const OwnBreak& o) const { return kind == o.kind && name == o.name && flac == o.flac; }
};
struct OwnSet                                     // the breaks from number `base` on, those before being the plugin's
{
    enum State { Here, Out, Others };             // the project's; taken out; those of a project that was open before (the core has them still: its UNDO may want them)
    struct At { std::shared_ptr<const OwnBreak> b; State s = Here; };
    int base = 0;
    std::vector<At> v;
};

class OwnBreaks : public ProjectPart, private juce::Thread
{
public:
    static constexpr int MOST = 192;              // breaks in all (firmware BANK_NSLOTS, LB_BIG)
    static constexpr int COLS = 600;              // columns of a draft's picture
    explicit OwnBreaks(LoafBreakerProcessor& p);
    ~OwnBreaks() override;
    void stop();                                  // (the plugin goes: its thread ends)

    // ---- a file dropped in ---- (any thread but the audio's; nothing here waits)
    struct Draft
    {
        int id = 0;
        enum State { Reading, Ready, Refused, Adding, Added } state = Reading;
        juce::String file, name, say;             // the file's name; the break's; what was found or what is wrong, one or two sentences
        double bpm = 0.0, start = 0.0, seconds = 0.0;   // start: where bar 1 begins; seconds: the file's length
        int bars = 2, barsThere = 0;              // taken, 1 or 2 (an FM-1's break is 32 steps long); whole bars from bar 1 to the end
        float sure = 0.0f;                        // 0..1: of the tempo and of bar 1 (under 0.4: to be checked by ear)
        int number = -1;                          // the break it is, when the project has it already or since it was added
        std::vector<float> pic;                   // COLS columns, their lowest and highest, the whole file
    };
    static bool reads(const juce::String& path);  // a file whose name says a sound (.wav .aif .aiff .flac .ogg .mp3 ..)
    int drop(const juce::File& f);                // its id at once; read by a thread
    bool draftIfNew(int id, uint32_t& serial, Draft& out);   // false: as it was at `serial`, or no such draft
    void setBpm(int id, double bpm);              // 40..300
    void twice(int id);
    void half(int id);
    void setBars(int id, int bars);
    void setStart(int id, double seconds, bool snap = true);   // (snap: to the hit beside it, a 30th of a second at most)
    void setName(int id, const juce::String& typed);           // (made legal; of two breaks that would have one name the later gets a digit)
    void hear(int id);                            // what would be cut, twice round, over the output
    void quiet();
    void close(int id);                           // forgotten (one that is being added is added all the same)
    using Then = std::function<void(bool ok, int number, const juce::String& say)>;   // (on the message thread)
    void add(int id, Then then = {});             // into the project, and its file into the folder; its number: proc.breakGo plays it

    // ---- the project's ----
    struct One { int number; juce::String name, file; double bpm, start; int bars; size_t bytes; };   // (bytes: what it adds to the project)
    std::vector<One> list() const;                // any thread
    juce::StringArray usedBy(int number);         // "PATTERN 3", "TRACK 2", "THE BREAK IN HAND", "A DROP, A SPLIT OR A DRUM'S HIT": none, it may go. Not the audio thread; takes the silent core
    void takeOut(int number, Then then = {});     // not one that is used: `say` then tells by what

    // ---- the folder ----
    struct Kept { juce::File file; juce::String name; double bpm, start; int bars; juce::uint64 hash; };
    static juce::File folder();
    std::vector<Kept> kept();                     // read at once from the disk: a window's list, asked for when it opens and after an add

    // ---- the processor's (its breaksLock held) ----
    uint32_t tag() const override { return fourLetters('L', 'B', 'W', '1'); }
    juce::MemoryBlock save() override;
    void load(const juce::MemoryBlock& b) override;   // (only read here: they are the project's once its core starts, or takeWanted)
    std::shared_ptr<const OwnSet> now() const;
    std::shared_ptr<const OwnSet> wanted() const;
    void want(std::shared_ptr<const OwnSet> s);
    Core::Bank bankAtStart();                     // for a core about to start: the wanted ones are the project's now
    bool takeWanted();                            // the wanted ones with the music going on; false: their numbers are other breaks' here, a core must start
    void back(const OwnSet& s);                   // UNDO: the project's own are those of s again (the core has them all)
    void tell(int number, juce::String& name, juce::String& cat, juce::String& title) const;   // how the lists show it
    static Core::Bank bankOf(const OwnSet& s);

private:
    struct Work;                                  // a draft and its sound
    std::shared_ptr<Work> find(int id) const;
    void run() override;
    void post(std::function<void()> f);
    void read(Work& w);
    void says(Work& w, bool byHand);
    void change(int id, const std::function<void(Work&)>& f);
    juce::String addNow(Work& w, int& number);
    juce::String keep(const juce::File& f, const OwnBreak& b);
    bool become(const std::shared_ptr<const OwnSet>& from, const std::shared_ptr<const OwnSet>& to);
    static std::shared_ptr<const OwnSet> joined(const OwnSet& here, const OwnSet& next);
    juce::String freeName(const juce::String& name) const;
    void answer(const Then& then, bool ok, int number, const juce::String& say);

    LoafBreakerProcessor& proc;
    juce::CriticalSection dataLock;               // what follows, for a moment (after any other)
    std::shared_ptr<const OwnSet> set, next;
    juce::MemoryBlock strange;                    // a later version's own breaks: written again as they came
    std::vector<std::shared_ptr<Work>> works;
    std::deque<std::function<void()>> jobs;
    int lastId = 0;
    bool ended = false;
    std::shared_ptr<std::atomic<bool>> alive { std::make_shared<std::atomic<bool>>(true) };
};
