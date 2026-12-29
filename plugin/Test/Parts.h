// lbparts: the plugin's parts checked one by one (28 Dec 2026), each in its own file: PartXxx.cpp has `int partXxx(const juce::StringArray& args)`.
// lbparts [all | NAME ARGS ..], the core and the bank beside it. The test runs on a thread of its own, the messages on the main one, as in a DAW.
#pragma once
#include "../Source/PluginProcessor.h"
#include <cstdio>
#include <functional>
#include <thread>

namespace parts
{
using P = LoafBreakerProcessor;
extern int oks, fails;
void check(bool ok, const juce::String& what);       // (a line only when it fails)
double nowMs();
void wait(int ms);
void msg(const std::function<void()>& f);            // done on the message thread, as the window does
juce::MemoryBlock project(P& p);                     // what the DAW saves

// the plugin and the DAW it is in, a block at a time as fast as it goes: the transport is the test's
struct Rig : juce::AudioPlayHead
{
    std::unique_ptr<P> pp;
    P& p;
    double rate;
    int block;
    bool playing = false, looping = false, says = true;  // (says: a DAW that tells its position at all)
    double bpm = 170.0, ppq = 0.0, loopA = 0.0, loopB = 0.0;
    int num = 4, den = 4;
    double barStart = 0.0;                           // the last bar's start as the DAW tells it (quarter notes)
    bool tellsBar = false;
    juce::AudioBuffer<float> buf;
    juce::MidiBuffer midi;
    explicit Rig(double r = 44100.0, int b = 256, const juce::MemoryBlock* pr = nullptr);
    ~Rig() override;
    juce::Optional<PositionInfo> getPosition() const override;
    void run(int blocks, const std::function<void(const juce::AudioBuffer<float>&, const juce::MidiBuffer&)>& each = {});   // (midi: what goes in, then what came out)
    void press(int button);
};
int partServe(const juce::StringArray&);
int partHost(const juce::StringArray&);
int partDaw(const juce::StringArray&);
int partLibrary(const juce::StringArray&);
int partExport(const juce::StringArray&);
int partBreaks(const juce::StringArray&);
}
