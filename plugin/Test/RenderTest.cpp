// lbrender: a project's sound through a built plugin, written as raw floats, so that two builds can be compared to the sample
// (28 Dec 2026: "même projet, même rendu audio avant et après"). The host plays, stops and plays again; notes, the pitch wheel's
// absence, the volume and the macros come from the seed. lbrender PATH.vst3 PROJECT|- OUT.f32 [seconds rate block seed how]
// how: "offline" (a DAW's export), "changing" (blocks of any length up to `block`), both in one word;
// "novolume": VOLUME stays where it is (since 29 Dec 2026 it gets there in 10 ms at most instead of a click: that much differs from 0.9.138)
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
    if (argc < 4) { std::puts("lbrender PATH.vst3 PROJECT|- OUT.f32 [seconds rate block seed how]"); return 2; }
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
        // (29 Dec 2026: a VST3 host keeps a plugin's state inside an XML of its own, a project given bare was dropped without a word and every
        // render was a new plugin's. It is put where the host keeps it, and asked back: another project's has to come out.)
        juce::MemoryBlock was, now;
        p->getStateInformation(was);
        auto x = juce::AudioProcessor::getXmlFromBinary(was.getData(), (int) was.getSize());
        auto* c = x != nullptr ? x->getChildByName("IComponent") : nullptr;
        if (c == nullptr) { std::puts("FAIL: no place for a project in the host's state"); return 1; }
        c->deleteAllTextElements();
        c->addTextElement(b.toBase64Encoding());
        juce::MemoryBlock s;
        juce::AudioProcessor::copyXmlToBinary(*x, s);
        p->setStateInformation(s.getData(), (int) s.getSize());
        p->getStateInformation(now);
        std::printf("project: %d bytes, %s\n", (int) b.getSize(), now == was ? "THE SAME AS A NEW PLUGIN'S" : "taken");
        if (now == was) { std::puts("FAIL: the project isn't in"); return 1; }
    }
    Head h;
    h.rate = rate;
    p->setPlayHead(&h);
    p->enableAllBuses();
    const juce::String how(argc > 8 ? argv[8] : "");
    p->setNonRealtime(how.contains("offline"));
    const bool changing = how.contains("changing");
    p->prepareToPlay(rate, block);
    const int nch = juce::jmax(2, p->getTotalNumOutputChannels());
    juce::AudioBuffer<float> all(nch, block);
    juce::MidiBuffer midi;
    juce::FileOutputStream out(juce::File::getCurrentWorkingDirectory().getChildFile(argv[3]));
    out.setPosition(0);
    out.truncate();
    const int64_t frames = (int64_t) (int) (secs * rate / block) * block;
    int held = -1;
    double level = 0.0, worst = 0.0, sum = 0.0;
    // (29 Dec 2026: what every version has, by name: drawn from the whole list, two thousand MIDI controllers of the VST3's own took nearly every turn)
    std::vector<juce::AudioProcessorParameter*> params;
    for (auto* q : p->getParameters()) {
        const auto nm = q->getName(64);
        if (nm.startsWithIgnoreCase("macro") || nm.equalsIgnoreCase("volume") || nm.containsIgnoreCase("sync")) params.push_back(q);
    }
    int moved = 0;
    int blocks = 0;
    for (int64_t done = 0; done < frames; ++blocks) {
        const double t = (double) done / (double) frames;
        const int len = changing ? (int) juce::jmin(frames - done, (int64_t) (1u + rnd() % (uint32_t) block)) : block;
        juce::AudioBuffer<float> buf(all.getArrayOfWritePointers(), nch, len);
        done += len;
        h.on = ! (t > 0.45 && t < 0.52);          // (a stop, then on)
        midi.clear();
        if (rnd() % 40u == 0u) {
            if (held >= 0) { midi.addEvent(juce::MidiMessage::noteOff(1, held), (int) (rnd() % (uint32_t) len)); held = -1; }
            else { held = 36 + (int) (rnd() % 40u); midi.addEvent(juce::MidiMessage::noteOn(1, held, (juce::uint8) 100), (int) (rnd() % (uint32_t) len)); }
        }
        if (t > 0.6 && rnd() % 60u == 0u && ! params.empty()) {   // (the second half: the DAW's automation)
            auto* q = params[rnd() % (uint32_t) params.size()];
            const float to = (float) (rnd() % 1000u) / 999.0f;
            if (! (how.contains("novolume") && q->getName(64).equalsIgnoreCase("volume"))) { q->setValueNotifyingHost(to); ++moved; }
        }
        buf.clear();
        const double a = juce::Time::getMillisecondCounterHiRes();
        p->processBlock(buf, midi);
        const double d = juce::Time::getMillisecondCounterHiRes() - a;
        worst = juce::jmax(worst, d);
        sum += d;
        h.at += len;
        for (int c = 0; c < nch; ++c) out.write(buf.getReadPointer(c), sizeof(float) * (size_t) len);
        level = juce::jmax(level, (double) buf.getMagnitude(0, 0, len));
    }
    out.flush();
    p->releaseResources();
    std::printf("%d settings to automate, moved %d times\n", (int) params.size(), moved);
    std::printf("%d blocks of %d at %.0f, %d channels, peak %.3f, mean %.3f ms, worst %.2f ms (a block %.2f)\n", blocks, block, rate, nch, level, sum / blocks, worst, block * 1000.0 / rate);
    return level > 0.01 ? 0 : 1;
}
