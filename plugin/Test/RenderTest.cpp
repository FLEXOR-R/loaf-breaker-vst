// lbrender: a project's sound through a built plugin, written as raw floats, so that two builds can be compared to the sample
// (28 Dec 2026: "même projet, même rendu audio avant et après"). The host plays, stops and plays again; notes, the pitch wheel's
// absence, the volume and the macros come from the seed. lbrender PATH.vst3 PROJECT|- OUT.f32 [seconds rate block seed]
// PROJECT: a .lbpreset, or the Standalone's .settings
#include <juce_audio_processors/juce_audio_processors.h>
#include <random>

struct Head : juce::AudioPlayHead
{
    double rate = 48000.0, bpm = 174.0;
    int64_t at = 0;
    bool on = true;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p;
        p.setIsPlaying(on);
        p.setBpm(bpm);
        p.setTimeInSamples(at);
        p.setPpqPosition((double) at / rate * bpm / 60.0);
        p.setTimeSignature(TimeSignature { 4, 4 });
        return p;
    }
};

int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    if (argc < 4) { std::puts("lbrender PATH.vst3 PROJECT|- OUT.f32 [seconds rate block seed]"); return 2; }
    const double secs = argc > 4 ? std::atof(argv[4]) : 20.0, rate = argc > 5 ? std::atof(argv[5]) : 48000.0;
    const int block = argc > 6 ? std::atoi(argv[6]) : 512;
    std::mt19937 rnd(argc > 7 ? (uint32_t) std::atoi(argv[7]) : 1u);
    juce::AudioPluginFormatManager fm;
    juce::addDefaultFormatsToManager(fm);
    juce::OwnedArray<juce::PluginDescription> found;
    juce::VST3PluginFormat vst3;
    vst3.findAllTypesForFile(found, argv[1]);
    if (found.isEmpty()) { std::puts("FAIL: no plugin in the file"); return 1; }
    juce::String err;
    auto p = fm.createPluginInstance(*found[0], rate, block, err);
    if (! p) { std::printf("FAIL: %s\n", err.toRawUTF8()); return 1; }
    const juce::String proj(argv[2]);
    if (proj != "-") {
        juce::MemoryBlock b;
        const juce::File f(juce::File::getCurrentWorkingDirectory().getChildFile(proj));
        if (proj.endsWith(".settings")) {
            juce::PropertiesFile::Options o;
            juce::PropertiesFile pf(f, o);
            b.fromBase64Encoding(pf.getValue("filterState"));
        } else
            f.loadFileAsData(b);
        if (b.isEmpty()) { std::puts("FAIL: no project there"); return 1; }
        p->setStateInformation(b.getData(), (int) b.getSize());
        std::printf("project: %d bytes\n", (int) b.getSize());
    }
    Head h;
    h.rate = rate;
    p->setPlayHead(&h);
    p->enableAllBuses();
    p->prepareToPlay(rate, block);
    const int nch = juce::jmax(2, p->getTotalNumOutputChannels());
    juce::AudioBuffer<float> buf(nch, block);
    juce::MidiBuffer midi;
    juce::FileOutputStream out(juce::File::getCurrentWorkingDirectory().getChildFile(argv[3]));
    out.setPosition(0);
    out.truncate();
    const int blocks = (int) (secs * rate / block);
    int held = -1;
    double level = 0.0, worst = 0.0, sum = 0.0;
    auto params = p->getParameters();
    for (int n = 0; n < blocks; ++n) {
        const double t = (double) n / blocks;
        h.on = ! (t > 0.45 && t < 0.52);          // (a stop, then on)
        midi.clear();
        if (rnd() % 40u == 0u) {
            if (held >= 0) { midi.addEvent(juce::MidiMessage::noteOff(1, held), (int) (rnd() % (uint32_t) block)); held = -1; }
            else { held = 36 + (int) (rnd() % 40u); midi.addEvent(juce::MidiMessage::noteOn(1, held, (juce::uint8) 100), (int) (rnd() % (uint32_t) block)); }
        }
        if (t > 0.6 && rnd() % 60u == 0u && ! params.isEmpty()) {   // (the second half: the DAW's automation)
            auto* q = params[(int) (rnd() % (uint32_t) params.size())];
            const float v = (float) (rnd() % 1000u) / 999.0f;
            if (! q->getName(64).containsIgnoreCase("DAW") && ! q->getName(64).containsIgnoreCase("Bypass")) q->setValueNotifyingHost(v);
        }
        buf.clear();
        const double a = juce::Time::getMillisecondCounterHiRes();
        p->processBlock(buf, midi);
        const double d = juce::Time::getMillisecondCounterHiRes() - a;
        worst = juce::jmax(worst, d);
        sum += d;
        h.at += block;
        for (int c = 0; c < nch; ++c) out.write(buf.getReadPointer(c), sizeof(float) * (size_t) block);
        level = juce::jmax(level, (double) buf.getMagnitude(0, 0, block));
    }
    out.flush();
    p->releaseResources();
    std::printf("%d blocks of %d at %.0f, %d channels, peak %.3f, mean %.3f ms, worst %.2f ms (a block %.2f)\n", blocks, block, rate, nch, level, sum / blocks, worst, block * 1000.0 / rate);
    return level > 0.01 ? 0 : 1;
}
