// LOAF BREAKER VST: the FM-1 over USB-MIDI, fm1-base's backup protocol (device/backup.c; tools/fm1_backup.py):
// backup (cmd 0x42 with the app's magic: the image streamed back, 0x43 its end) and restore (cmd 0x41 with the image's
// length and CRC-32: the FM-1 then pulls it with read requests and asks on its screen, SEL yes / HOME no). In the
// update's framing (felucca-bsp ota.c): F0 pack7(00 59 cmd len24 body ~sum) F7. On its own thread.
// (28 Dec 2026) After SEL the FM-1 writes and RESTARTS before it can say it is done: its USB goes with it (backup.c rs_reload comes before the last
// rs_note; the link waited 75 s, then told a failure for what was written). So the port is watched: gone after the question, the FM-1 restarts;
// back, it is read again and compared with what it was sent (`missing`): done is said of what was seen, nothing else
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
    enum Phase { Idle, Reading, Sending, Asking, Restarting, Checking };
    explicit Fm1Link(std::unique_ptr<Fm1Cable> c = {}) : juce::Thread("FM-1 link"), cable(c ? std::move(c) : fm1UsbCable()) {}
    ~Fm1Link() override { *alive = false; stopTimer(); stopped = true; signalThreadShouldExit(); got.signal(); stopThread(4000); cable->close(); }   // (never killed as it waits)
    // (4 Dec 2026, FLEXOR: "importer depuis la FM1 par USB ... ça a crash directement"): the ports opened and closed on
    // the message thread only, never while the controller's thread has the FM-1's (beforeOpen stops it, afterClose
    // starts it again): Windows' MIDI in JUCE does not take the same device opened and closed from two threads at once
    std::function<void()> beforeOpen, afterClose;
    std::function<void(const juce::MemoryBlock&)> onRead;    // (the message thread) each FM-1 read whole, before anything is done with it: kept
    std::function<juce::String(const juce::MemoryBlock&, const juce::MemoryBlock&)> missing;   // (the message thread) sent, read back: what it has not
                                                             // ("K4, P12"), empty when it has all of it
    bool busy() const { return phase.load() != Idle; }
    Phase where() const { return phase.load(); }
    void fetch(Progress p, Done d);                          // the FM-1's backup
    void send(const juce::MemoryBlock& image, Progress p, Done d);   // a restore
    bool cancel();                                           // given up, nothing changed; false: too late, the question is on the FM-1 (HOME there)
    bool there() { return cable->there(); }
    void use(std::unique_ptr<Fm1Cable> c) { if (! busy() && c) { cable->close(); cable = std::move(c); } }   // (the tests': another cable)
    static double patience;                                  // (the tests': 1 = real waits)

private:
    void run() override;
    void timerCallback() override;
    void begin(Phase ph, Progress p, Done d);
    void ended();                                            // (the message thread: the thread has done its part)
    void away();
    Fm1Cable::Opened plug();
    void finish(bool ok, const juce::String& t, const juce::MemoryBlock& img = {});
    bool nextSysex(std::vector<uint8_t>& out, double ms, bool on = false);   // the next SysEx's bytes, F0..F7 off (on: given up too)
    struct Pull { uint32_t addr, len; uint8_t fl; bool note; };   // what the FM-1 asks for as it restores: a piece of the file, or a word (note)
    static bool pull(const std::vector<uint8_t>& u, Pull& q);
    void letGo(const Pull& q);                               // nothing good given: it sees its piece is not right and stops at once, nothing changed
    void sendFrame(uint8_t cmd, const std::vector<uint8_t>& body);
    void sendResponse(uint32_t addr, const uint8_t* data, size_t n, uint8_t fl);
    void doFetch();
    void doSend();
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
    struct { bool ok = false, restarts = false; juce::String text; juce::MemoryBlock img; } out;   // (the thread's: read once it has ended)
    int awayN = 0, looks = 0;
    double since = 0.0, backAt = 0.0, triedAt = 0.0;
    Progress onProgress;
    Done onDone;
    std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>>(true);
};
