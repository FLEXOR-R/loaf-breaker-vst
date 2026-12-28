// lbparts (Parts.h)
#include "Parts.h"

namespace parts
{
int oks = 0, fails = 0;
void check(bool ok, const juce::String& what) { if (ok) ++oks; else { ++fails; std::printf("FAIL: %s\n", what.toRawUTF8()); } }
double nowMs() { return juce::Time::getMillisecondCounterHiRes(); }
void wait(int ms) { juce::Thread::sleep(ms); }
void msg(const std::function<void()>& f)
{
    juce::WaitableEvent e;
    juce::MessageManager::callAsync([&] { f(); e.signal(); });
    e.wait();
}
juce::MemoryBlock project(P& p) { juce::MemoryBlock b; p.getStateInformation(b); return b; }

static std::unique_ptr<P> made()
{
    std::unique_ptr<P> q;
    msg([&] { q = std::make_unique<P>(); });
    return q;
}
Rig::Rig(double r, int b, const juce::MemoryBlock* pr) : pp(made()), p(*pp), rate(r), block(b)
{
    if (pr != nullptr) p.setStateInformation(pr->getData(), (int) pr->getSize());
    p.setPlayHead(this);
    p.setRateAndBufferSizeDetails(r, b);
    p.prepareToPlay(r, b);
    buf.setSize(juce::jmax(2, p.getTotalNumOutputChannels()), b);
}
Rig::~Rig() { p.setPlayHead(nullptr); msg([this] { pp.reset(); }); }
juce::Optional<juce::AudioPlayHead::PositionInfo> Rig::getPosition() const
{
    if (! says) return {};
    PositionInfo i;
    i.setIsPlaying(playing);
    i.setBpm(bpm);
    i.setPpqPosition(ppq);
    i.setTimeSignature(TimeSignature { num, den });
    if (tellsBar) i.setPpqPositionOfLastBarStart(barStart);
    i.setIsLooping(looping);
    if (looping) i.setLoopPoints(LoopPoints { loopA, loopB });
    return i;
}
void Rig::run(int blocks, const std::function<void(const juce::AudioBuffer<float>&, const juce::MidiBuffer&)>& each)
{
    for (int k = 0; k < blocks; ++k) {
        buf.clear();
        p.processBlock(buf, midi);
        if (each) each(buf, midi);
        midi.clear();
        if (! playing) continue;
        ppq += block / rate * bpm / 60.0;
        if (looping && ppq >= loopB) ppq = loopA + std::fmod(ppq - loopA, loopB - loopA);   // (a DAW that loops at a block's end)
    }
}
void Rig::press(int b) { p.send(P::CmdButton, b, 1); run(8); p.send(P::CmdButton, b, 0); run(8); }
}

int main(int argc, char** argv)
{
    using namespace parts;
    struct Part { const char* name; int (*fn)(const juce::StringArray&); };
    static const Part ALL[] = { { "serve", partServe }, { "host", partHost }, { "library", partLibrary }, { "export", partExport }, { "breaks", partBreaks } };
    juce::ScopedJuceInitialiser_GUI gui;
    juce::ScopedLowPowerModeDisabler awake;   // (a Mac puts a program without a window to sleep: a wait of 20 ms then lasts seconds)
    std::setvbuf(stdout, nullptr, _IOLBF, 1024);
    juce::StringArray args;
    for (int i = 2; i < argc; ++i) args.add(argv[i]);
    const juce::String which = argc > 1 ? argv[1] : "all";
    int out = 0;
    std::thread t([&] {
        for (auto& q : ALL)
            if (which == "all" || which == q.name) {
                const int o0 = oks, f0 = fails;
                const double t0 = nowMs();
                const int r = q.fn(args);
                std::printf("%s: %d ok, %d FAIL, %.1f s\n", q.name, oks - o0, fails - f0, (nowMs() - t0) / 1000.0);
                out |= r != 0 || fails > f0 ? 1 : 0;
            }
        juce::MessageManager::getInstance()->stopDispatchLoop();
    });
    juce::MessageManager::getInstance()->runDispatchLoop();
    t.join();
    std::printf("lbparts: %d ok, %d FAIL\n", oks, fails);
    return out;
}
