// LOAF BREAKER VST: the FM-1 over USB-MIDI, fm1-base's backup protocol (device/backup.c; tools/fm1_backup.py):
// backup (cmd 0x42 with the app's magic: the image streamed back, 0x43 its end) and restore (cmd 0x41 with the image's
// length and CRC-32: the FM-1 then pulls it with read requests and asks on its screen, SEL yes / HOME no). In the
// update's framing (felucca-bsp ota.c): F0 pack7(00 59 cmd len24 body ~sum) F7. On its own thread.
// (28 Dec 2026) After SEL the FM-1 writes and RESTARTS before it can say it is done: its USB goes with it (backup.c rs_reload comes before the last
// rs_note; the link waited 75 s, then told a failure for what was written). So the port is watched: gone after the question, the FM-1 restarts;
// back, it is read again and compared with what it was sent (`missing`): done is said of what was seen, nothing else
// (28 Dec 2026, the one window) It is the one that opens the FM-1's ports, the controller's aside (Fm1Port): it opens, asks, closes. `look`: which
// FM-1 this is, on which version, playing or not, something not saved on it: four short questions that change nothing on it (0x11 01 of ota.c; the
// Studio's INFO and STATUS, app/ui/studio.c), asked too before each reading, so that what can't be done is said before anything is waited for
#pragma once
#include "Fm1Cable.h"
#include <atomic>
#include <deque>

class Fm1Link : private juce::Thread, private juce::Timer
{
public:
    // progress 0..100 (-1: a message only), the message; done: ok, the message, the image (a backup's; after a restore, what the FM-1 now holds)
    using Progress = std::function<void(int, const juce::String&)>;
    using Done = std::function<void(bool, const juce::String&, const juce::MemoryBlock&)>;
    enum Phase { Idle, Reading, Sending, Asking, Restarting, Checking, Looking, Live };
    // why the last one ended as it did (`text` says it to the player)
    enum class Why { Done, NotThere, Taken, OtherWindow, Deaf, NotOurs, TooOld, Occupied, WentAway, Lost, Damaged, Playing, SaidNo, Nobody, GivenUp, Refused,
                     NotTaken, NotBack, NotAsSent, OneAtATime };
    struct Who                           // the FM-1 as it said it is, the last time it was asked
    {
        juce::String id;                 // "FM-1_2623022001"; empty: it said nothing
        juce::String version;            // "1.0.1"
        int number = 0;                  // 1.0.1: 1000001; 0.9.137: 9137
        bool ours = false, old = false;  // LOAF BREAKER; too old to give its save (before 0.9.76)
        bool talks = false;              // it answers the Studio's questions (a CUSTOM may have been built without): what follows is known
        int edition = 0;                 // 1 everybody's, 2 a CUSTOM, 0 not known
        int playing = -1, unsaved = -1;  // unsaved: bit 0 settings, bit 1 patterns
        int kick = -1, pattern = -1;     // in hand there (0..)
        double at = 0.0;                 // when (Time::getMillisecondCounterHiRes)
        struct Part { int number; juce::String name; };
        std::vector<Part> parts;         // its kick's pages: the numbers a knob is turned by (LIVE)
    };
    static std::vector<Who::Part> partsOf(const uint8_t* info, size_t n, size_t* end = nullptr);   // (INFO's data: its pages)
    static std::vector<uint8_t> dataOf(const uint8_t* sysex, size_t n);   // (an answer of the Studio's, F0 to F7: its data)
    struct Need { bool stopped, stopIt; };   // of a reading before a send: it must be stopped; stop it (the player asked)
    explicit Fm1Link(std::unique_ptr<Fm1Cable> c = {}) : juce::Thread("FM-1 link"), cable(c ? std::move(c) : fm1UsbCable()) {}
    ~Fm1Link() override { *alive = false; stopTimer(); stopped = true; signalThreadShouldExit(); got.signal(); stopThread(4000); shut(); }   // (never killed as it waits)
    // (4 Dec 2026, FLEXOR: "importer depuis la FM1 par USB ... ça a crash directement"): the ports opened and closed on
    // the message thread only, never while the controller's thread has the FM-1's (beforeOpen stops it, afterClose
    // starts it again): Windows' MIDI in JUCE does not take the same device opened and closed from two threads at once
    std::function<void()> beforeOpen, afterClose;
    std::function<void(const juce::MemoryBlock&)> onRead;    // (the message thread) each FM-1 read whole, before anything is done with it: kept
    std::function<juce::String(const juce::MemoryBlock&, const juce::MemoryBlock&)> missing;   // (the message thread) sent, read back: what it has not
                                                             // ("K4, P12"), empty when it has all of it
    bool busy() const { return phase.load() != Idle; }
    bool taken() const { const auto ph = phase.load(); return ph != Idle && (ph != Looking || next != nullptr); }   // (a question the plugin asks by itself keeps nobody waiting: what is asked meanwhile comes right after it)
    Phase where() const { return phase.load(); }
    Why why() const { return whyLast; }                      // (the message thread, as all of this)
    const Who& who() const { return known; }
    bool lookedOnly() const { return lastly == Looking; }    // the last one over: a question, or a send taken, checked
    bool sentLast() const { return lastly == Checking; }
    int left() const { return phase.load() != Asking ? -1 : juce::jlimit(0, 60, 60 - (int) ((nowMs() - askedAt.load()) / (1000.0 * patience))); }   // (s to press SEL)
    void forget() { known = {}; }                            // (unplugged: nothing is known of the next one)
    std::function<void()> onEnd;                             // anything over: before what asked for it hears of it
    void look(Done d);                                       // who it is, playing or not, saved or not: nothing on it changes
    void fetch(Progress p, Done d) { fetch(std::move(p), std::move(d), { false, false }); }
    void fetch(Progress p, Done d, Need n);                  // the FM-1's backup (a stopped FM-1 saves itself first)
    void send(const juce::MemoryBlock& image, Progress p, Done d);   // a restore
    // LIVE (Fm1Live): the port held, one of the Studio's questions at a time and its answer; nobody else has the FM-1 until `cancel`, or until it is gone
    void live(Done d) { if (! behind([this, d] { live(d); })) begin(Live, {}, std::move(d)); }
    std::atomic<bool> mute { false };                        // LIVE: asked twice, it said nothing
    bool question(uint8_t cmd, const std::vector<uint8_t>& data, double ms = 700.0);   // false: the one before isn't answered yet
    std::function<void(bool, const std::vector<uint8_t>&)> onAnswer;   // (the message thread) false: none came
    bool liveLast() const { return lastly == Live; }
    bool cancel();                                           // given up, nothing changed; false: too late, the question is on the FM-1 (HOME there)
    bool there() { return cable->there(); }
    void use(std::unique_ptr<Fm1Cable> c) { if (! busy() && c) { shut(); cable = std::move(c); } }   // (the tests': another cable)
    static double patience;                                  // (the tests': 1 = real waits)

private:
    void run() override;
    void timerCallback() override;
    void begin(Phase ph, Progress p, Done d);
    bool behind(std::function<void()> f);                    // the plugin's own question is going on: `f` once it is over
    void ended();                                            // (the message thread: the thread has done its part)
    void away();
    Fm1Cable::Opened plug();
    void shut() { cable->close(); Fm1Port::leave(this); }
    void finish(Why w, const juce::String& t, const juce::MemoryBlock& img = {});
    bool nextSysex(std::vector<uint8_t>& out, double ms, bool on = false);   // the next SysEx's bytes, F0..F7 off (on: given up too)
    struct Pull { uint32_t addr, len; uint8_t fl; bool note; };   // what the FM-1 asks for as it restores: a piece of the file, or a word (note)
    static bool pull(const std::vector<uint8_t>& u, Pull& q);
    void letGo(const Pull& q);                               // nothing good given: it sees its piece is not right and stops at once, nothing changed
    void sendFrame(uint8_t cmd, const std::vector<uint8_t>& body);
    void sendResponse(uint32_t addr, const uint8_t* data, size_t n, uint8_t fl);
    // the Studio's messages (F0 7D 43 48): one asked, its answer (its own packing off): false: none in `ms`
    bool inTurn(uint8_t cmd, const std::vector<uint8_t>& data, std::vector<uint8_t>& answer, double ms);   // LIVE's: which question an answer is of
    int owed = 0;                                            // INFOs asked after a late one, not come yet (the thread's)
    bool studio(uint8_t cmd, const std::vector<uint8_t>& data, std::vector<uint8_t>& answer, double ms = 700.0, bool letThem = true);
    bool hello(uint8_t full, juce::String& id);              // 0x11
    bool info(Who& w);
    bool status(Who& w);
    void askWho(Who& w, bool ending);                        // (ending: a transfer cut in the middle, still waited for there, is ended)
    void doLook();
    void doFetch();
    void doSend();
    void doLive();
    void progress(int pct, const juce::String& t);
    static double nowMs() { return juce::Time::getMillisecondCounterHiRes(); }

    std::unique_ptr<Fm1Cable> cable;
    std::atomic<Phase> phase { Idle };
    std::atomic<bool> gone { false }, stopped { false };     // its port left the list; the player gave up
    juce::CriticalSection qLock;
    std::deque<std::vector<uint8_t>> queue;
    juce::WaitableEvent got;
    juce::MemoryBlock image, before;                         // what is sent; the FM-1 as last read
    size_t usual = 31804;                                    // (a backup's length, the last one's: its progress)
    struct { bool ok = false, restarts = false, asked = false; juce::String text; juce::MemoryBlock img; Who who; Why why = Why::Done; } out;   // (the thread's:
                                                             // read once it has ended)
    Who known;
    Why whyLast = Why::Done;
    struct { bool is = false; uint32_t n = 0; uint8_t cmd = 0; std::vector<uint8_t> data; double ms = 0.0; } ask;   // (under qLock)
    Need need { false, false };
    Phase lastly = Idle;
    std::atomic<double> askedAt { 0.0 };
    int awayN = 0, looks = 0;
    double since = 0.0, backAt = 0.0, triedAt = 0.0;
    bool cameBack = false;                                   // seen again since the question
    Progress onProgress;
    Done onDone;
    std::function<void()> next;                              // asked for during the plugin's own question
    bool nextStops = false;                                  // and given up before it began
    std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>>(true);
};
