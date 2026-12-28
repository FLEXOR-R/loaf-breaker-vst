// LOAF BREAKER VST: what the link to the FM-1 speaks through: the FM-1's own USB-MIDI ports, or, in the tests, an FM-1 that is not there
// (Test/LinkTest.cpp: fm1-base's own code at the other end)
#pragma once
#include <juce_audio_devices/juce_audio_devices.h>
#include <atomic>
#include <functional>
#include <memory>
#include <vector>

struct Fm1Cable
{
    enum Opened { Open, Absent, Taken };
    using Heard = std::function<void(const uint8_t*, size_t)>;   // one SysEx's bytes, F0 and F7 off; on the driver's thread
    virtual ~Fm1Cable() = default;
    virtual bool there() = 0;                                    // an FM-1 is plugged in (the message thread)
    virtual Opened open(Heard h) = 0;                            // (the message thread)
    virtual void close() = 0;                                    // (the message thread)
    virtual void send(const std::vector<uint8_t>& d) = 0;        // one SysEx, F0 and F7 put on here (the link's thread)
};

std::unique_ptr<Fm1Cable> fm1UsbCable();                         // (Fm1Link.cpp)

// whose the FM-1's ports are, of all the plugins in this program (28 Dec 2026): one at a time, an exchange (Fm1Link) or a controller (Fm1Ctl); the
// others say so instead of blaming a DAW, and never take them in the middle of it
struct Fm1Port
{
    static bool take(const void* me) { const void* no = nullptr; return at().compare_exchange_strong(no, me) || no == me; }
    static void leave(const void* me) { at().compare_exchange_strong(me, nullptr); }
    static bool another(const void* me) { const auto* w = at().load(); return w != nullptr && w != me; }

private:
    static std::atomic<const void*>& at() { static std::atomic<const void*> a { nullptr }; return a; }
};
