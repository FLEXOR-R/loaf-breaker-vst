// LOAF BREAKER VST: a host's check, run by the CI: the VST3 loaded as a DAW does, 48 kHz, 512-frame blocks, the host's
// transport playing at 170 BPM (or argv[3]) from bar 1: LOAF BREAKER must follow (playing, sound), its state must reload, then the
// host stops and it must stop. Writes the sound to a WAV beside it. lbtest PATH.vst3 OUT.wav
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "../Source/HostTable.h"
#include <cstring>

struct PlayHead : juce::AudioPlayHead
{
    double rate = 48000.0, bpm = 170.0;
    int64_t sample = 0;
    bool playing = true;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p;
        p.setIsPlaying(playing);
        p.setBpm(bpm);
        p.setTimeInSamples(sample);
        p.setPpqPosition((double) sample / rate * bpm / 60.0);
        p.setTimeSignature(TimeSignature { 4, 4 });
        return p;
    }
};

static double rms(const juce::AudioBuffer<float>& b)
{
    double s = 0;
    const int nc = std::min(2, b.getNumChannels());   // (the main output: the others are KICK, DRUMS, BREAK)
    for (int c = 0; c < nc; ++c)
        for (int i = 0; i < b.getNumSamples(); ++i)
            s += (double) b.getSample(c, i) * b.getSample(c, i);
    return std::sqrt(s / (nc * b.getNumSamples()));
}

// (28 Dec 2026) what can be automated, read as the DAW does, through the VST3: the eleven of before then HostTable.h's, in that order, their ids,
// names, values, texts; one of them moved, heard by the FM-1, and read again
static bool settings(juce::AudioPluginInstance& p, const std::function<void(int)>& run)
{
    static const char* const FIRST[11] = { "Volume", "Host sync", "DAW mode", "MACRO 1", "MACRO 2", "MACRO 3", "MACRO 4", "MACRO 5", "MACRO 6", "MACRO 7", "MACRO 8" };
    const auto& all = p.getParameters();
    int bad = 0;
    auto check = [&](bool ok, const juce::String& what) { if (! ok) { ++bad; std::printf("FAIL: %s\n", what.toRawUTF8()); } };
    check(all.size() >= 11 + host::N, "settings: " + juce::String(all.size()));
    if (bad) return false;
    // (after ours, JUCE's own: its bypass, its MIDI CC of sixteen channels. A setting added without its line in the table is seen here)
    for (int i = 11 + host::N; i < all.size(); ++i)
        check(all[i]->getName(100).startsWith("MIDI CC") || all[i]->getName(100) == "Bypass", "one too many: " + all[i]->getName(100));
    juce::StringArray ids;
    for (int i = 0; i < 11 + host::N; ++i) {
        const auto* d = i < 11 ? nullptr : &host::TABLE[i - 11];
        const juce::String name(d ? d->name : FIRST[i]);
        auto* q = all[i];
        check(q->getName(100) == name, "setting " + juce::String(i) + ": " + q->getName(100) + ", not " + name);
        if (auto* h = dynamic_cast<juce::HostedAudioProcessorParameter*>(q)) {
            // (the DAW's id is the hash of ours: the same as long as ours is)
            if (d) check(h->getParameterID() == juce::String(juce::String(d->id).hashCode() & 0x7FFFFFFF), name + ": its id, " + h->getParameterID());
            check(ids.addIfNotAlreadyThere(h->getParameterID()), name + ": an id of its own");
        }
        if (d == nullptr) continue;
        check(std::abs(q->getValue() - d->def) < 0.006f, name + ": " + juce::String(q->getValue(), 3) + " on a new one, not " + juce::String(d->def, 3));
        check(q->getCurrentValueAsText().isNotEmpty() && q->getCurrentValueAsText().length() < 40, name + ": its text");
    }
    auto text = [&](const char* id) { for (int i = 0; i < host::N; ++i) if (std::strcmp(host::TABLE[i].id, id) == 0) return all[11 + i]; return all[0]; };
    check(text("sub_decay")->getCurrentValueAsText() == "578 MS" && text("disto")->getCurrentValueAsText() == "OFF", "as the FM-1 writes them: " + text("sub_decay")->getCurrentValueAsText());
    text("disto")->setValue(0.5f);
    run(40);
    check(text("disto")->getCurrentValueAsText() == "50%" && std::abs(text("disto")->getValue() - 0.5f) < 0.011f, "KICK DISTO at 0.5: " + text("disto")->getCurrentValueAsText());
    text("disto")->setValue(0.0f);
    run(40);
    std::printf("settings: %d, %d wrong\n", all.size(), bad);
    return bad == 0;
}

int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    if (argc < 3) { std::puts("lbtest PATH.vst3 OUT.wav"); return 2; }
    juce::AudioPluginFormatManager fm;
    juce::addDefaultFormatsToManager(fm);
    juce::OwnedArray<juce::PluginDescription> found;
    juce::VST3PluginFormat vst3;
    vst3.findAllTypesForFile(found, argv[1]);
    if (found.isEmpty()) { std::puts("FAIL: no plugin in the file"); return 1; }
    juce::String err;
    const double rate = 48000.0;
    const int block = 512;
    // (the controller on for this run: the plugin reads it from the user's settings, as the VST's MENU leaves it)
    std::unique_ptr<juce::PropertiesFile> ctlP;
    {
        juce::PropertiesFile::Options o;
        o.applicationName = "LOAF BREAKER VST";
        o.filenameSuffix = ".settings";
        o.folderName = "LOAF BREAKER";
        o.osxLibrarySubFolder = "Application Support";
        ctlP = std::make_unique<juce::PropertiesFile>(o);
        ctlP->setValue("fm1ctl", true);
        ctlP->saveIfNeeded();
    }
    auto t0 = juce::Time::getMillisecondCounterHiRes();
    auto p = fm.createPluginInstance(*found[0], rate, block, err);
    if (! p) { std::printf("FAIL: %s\n", err.toRawUTF8()); return 1; }
    std::printf("loaded in %.0f ms\n", juce::Time::getMillisecondCounterHiRes() - t0);
    PlayHead ph;
    ph.rate = rate;
    if (argc > 3) ph.bpm = std::atof(argv[3]);
    p->setPlayHead(&ph);
    p->enableAllBuses();                 // (the KICK, DRUMS and BREAK outputs too: a buffer as wide as they all are)
    p->prepareToPlay(rate, block);
    const int nch = std::max(2, p->getTotalNumOutputChannels());
    const int seconds = 12;
    juce::AudioBuffer<float> all(2, (int) rate * seconds), buf(nch, block);
    juce::MidiBuffer midi;
    const bool named = settings(*p, [&](int blocks) {
        ph.playing = false;
        for (int i = 0; i < blocks; ++i) { buf.clear(); p->processBlock(buf, midi); }
        ph.playing = true; });
    double cpu = 0;
    for (int at = 0; at + block <= all.getNumSamples(); at += block) {
        buf.clear();
        auto c0 = juce::Time::getMillisecondCounterHiRes();
        p->processBlock(buf, midi);
        cpu += juce::Time::getMillisecondCounterHiRes() - c0;
        ph.sample += block;
        for (int c = 0; c < 2; ++c)
            all.copyFrom(c, at, buf, c, 0, block);
    }
    std::printf("render: %.1f %% of real time\n", 100.0 * cpu / (seconds * 1000.0));
    juce::AudioBuffer<float> tail(2, (int) rate * 4);
    tail.copyFrom(0, 0, all, 0, (int) rate * 8, (int) rate * 4);
    tail.copyFrom(1, 0, all, 1, (int) rate * 8, (int) rate * 4);
    const double level = rms(tail);
    std::printf("playing: rms %.4f\n", level);
    // (26 Nov 2026, FLEXOR: "compatible avec Ableton et FL Studio") the host prepared again with a longer maximum (a
    // buffer setting changed), then blocks of every size up to it, odd ones, a single sample, as FL Studio hands them
    double bigLevel = 0;
    {
        const int maxB = block * 8 + 37;
        p->prepareToPlay(rate, maxB);
        static const int SIZES[] = { maxB, 1, 37, 2048, 511, 3, maxB, 1024, 96, maxB };
        for (int rep = 0; rep < 3; ++rep)
            for (int sz : SIZES) {
                juce::AudioBuffer<float> b(nch, sz);
                b.clear();
                p->processBlock(b, midi);
                ph.sample += sz;
                if (rep > 0 && sz >= 1024) bigLevel = std::max(bigLevel, rms(b));
            }
        std::printf("blocks of 1 .. %d after a new prepareToPlay: rms %.4f\n", maxB, bigLevel);
        p->prepareToPlay(rate, block);
    }
    // the state: saved, and loaded into a second instance
    juce::MemoryBlock st;
    p->getStateInformation(st);
    std::printf("state: %d KB\n", (int) (st.getSize() / 1024));
    auto q = fm.createPluginInstance(*found[0], rate, block, err);
    if (! q) { std::printf("FAIL: second instance: %s\n", err.toRawUTF8()); return 1; }
    q->setStateInformation(st.getData(), (int) st.getSize());
    // stopped: silence after a moment
    ph.playing = false;
    juce::AudioBuffer<float> stop(nch, block);
    double after = 0;
    for (int i = 0; i < (int) (rate * 3 / block); ++i) {
        stop.clear();
        p->processBlock(stop, midi);
        if (i > (int) (rate * 2 / block))
            after = std::max(after, rms(stop));
    }
    std::printf("stopped: rms %.5f\n", after);
    // the FM-1 as the controller, through the DAW (its port the DAW's): channel 16, the FM-1's first white key held a
    // second, stopped: heard (the same note on another channel is not a slice: silence)
    // (9 Dec 2026) and what the player plays comes out as notes for the DAW to record: the key, slice 1, note 48 on and off
    int perfOn = 0, perfOff = 0, perfOther = 0;
    auto ctlRun = [&](int status) {
        double lv = 0;
        juce::MidiBuffer km;
        for (int i = 0; i < (int) (rate * 1.5 / block); ++i) {
            km.clear();
            if (i == 0) km.addEvent(juce::MidiMessage((int) status, 16, 127), 0);
            if (i == (int) (rate * 1.0 / block)) km.addEvent(juce::MidiMessage((int) (status - 0x10), 16, 0), 0);
            stop.clear();
            p->processBlock(stop, km);
            for (const auto m : km) {
                const auto& e = m.getMessage();
                if (e.isNoteOn() && e.getNoteNumber() == 48 && e.getChannel() == 1) perfOn++;
                else if (e.isNoteOff() && e.getNoteNumber() == 48 && e.getChannel() == 1) perfOff++;
                else if (e.isNoteOnOrOff()) perfOther++;
            }
            if (i > 4 && i < (int) (rate * 1.0 / block)) lv = std::max(lv, rms(stop));
        }
        return lv;
    };
    double ctlOn = 1, ctlOff = 1;
    if (ctlP != nullptr) {
        ctlOff = ctlRun(0x90);
        ctlOn = ctlRun(0x9F);
        std::printf("controller: channel 16 rms %.4f, channel 1 rms %.5f\n", ctlOn, ctlOff);
        std::printf("played out to the DAW: note 48 on %d, off %d, others %d\n", perfOn, perfOff, perfOther);
    }
    // (3 Dec 2026) DAW mode: the host playing, the VST silent until a clip sends a note, then heard, then silent again
    // a bar after the last note
    double dawQuiet = 1, dawOpen = 0, dawShut = 1;
    int dawEcho = 0;
    {
        juce::AudioProcessorParameter* dp = nullptr;
        for (auto* prm : p->getParameters())
            if (prm->getName(64) == "DAW mode") dp = prm;
        if (dp != nullptr) {
            dp->setValueNotifyingHost(1.0f);
            ph.playing = true;
            juce::MidiBuffer nm;
            const int per = (int) (rate * 0.5 / block);   // (blocks of a half second)
            auto run = [&](int blocks, int noteAt) {
                double lv = 0;
                for (int i = 0; i < blocks; ++i) {
                    nm.clear();
                    if (i == noteAt) nm.addEvent(juce::MidiMessage::noteOn(1, 48, (juce::uint8) 110), 0);
                    if (i == noteAt + 4) nm.addEvent(juce::MidiMessage::noteOff(1, 48), 0);
                    stop.clear();
                    p->processBlock(stop, nm);
                    for (const auto m : nm)          // (the DAW's own notes never sent back to it)
                        if (m.getMessage().isNoteOnOrOff()) dawEcho++;
                    ph.sample += block;
                    if (i > blocks / 2) lv = std::max(lv, rms(stop));
                }
                return lv;
            };
            dawQuiet = run(per * 4, -100);              // two seconds playing, no note: silent
            dawOpen = run(per * 2, 0);                  // a note: heard (its slice and the pattern)
            dawShut = run(per * 10, -100);              // five seconds without one (over two bars): silent again
            dp->setValueNotifyingHost(0.0f);
            std::printf("DAW mode: no note rms %.5f, a note rms %.4f, then none rms %.5f\n", dawQuiet, dawOpen, dawShut);
        } else
            std::printf("DAW mode: no parameter (skipped)\n"), dawOpen = 1, dawQuiet = dawShut = 0;
    }
    // (3 Dec 2026) KICK, DRUMS, BREAK: the three outputs turned on as a DAW does, the host playing: the break heard on
    // its own, the main output as before
    double stBrk = 1, stMain = 1, stKick = 1;
    {
        auto lay = p->getBusesLayout();
        for (int b = 1; b < lay.outputBuses.size(); ++b) lay.outputBuses.getReference(b) = juce::AudioChannelSet::stereo();
        if (lay.outputBuses.size() == 4 && p->setBusesLayout(lay)) {
            p->prepareToPlay(rate, block);
            ph.playing = true;
            juce::AudioBuffer<float> mb(8, block);
            juce::MidiBuffer none;
            stBrk = stMain = stKick = 0;
            for (int i = 0; i < (int) (rate * 3 / block); ++i) {
                mb.clear();
                p->processBlock(mb, none);
                ph.sample += block;
                if (i > (int) (rate / block)) {
                    stMain = std::max(stMain, (double) mb.getRMSLevel(0, 0, block));
                    stKick = std::max(stKick, (double) mb.getRMSLevel(2, 0, block));
                    stBrk = std::max(stBrk, (double) mb.getRMSLevel(6, 0, block));
                }
            }
            std::printf("outputs: main rms %.4f, KICK %.4f, BREAK %.4f\n", stMain, stKick, stBrk);
        } else
            std::printf("outputs: the four not accepted\n"), stBrk = stMain = 0;
    }
    p->releaseResources();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::FileOutputStream> os(juce::File(juce::File::getCurrentWorkingDirectory().getChildFile(argv[2])).createOutputStream());
    if (os) {
        os->setPosition(0);
        os->truncate();
        std::unique_ptr<juce::AudioFormatWriter> w(wav.createWriterFor(os.get(), rate, 2, 16, {}, 0));
        if (w) { os.release(); w->writeFromAudioSampleBuffer(all, 0, all.getNumSamples()); }
    }
    if (ctlP != nullptr) { ctlP->setValue("fm1ctl", false); ctlP->saveIfNeeded(); }
    std::printf("the DAW's notes sent back: %d\n", dawEcho);
    const bool perfOk = ctlP == nullptr || (perfOn == 1 && perfOff == 1 && perfOther == 0);
    const bool ok = named && level > 0.01 && bigLevel > 0.01 && after < 0.01 && ctlOn > 0.005 && ctlOff < 0.005 && perfOk && dawEcho == 0 &&
                    dawQuiet < 0.001 && dawOpen > 0.01 && dawShut < 0.001 && stMain > 0.01 && stBrk > 0.005;
    std::puts(ok ? "OK" : "FAIL: a setting, no sound while the host plays, sound after it stopped, or the controller's key not heard");
    return ok ? 0 : 1;
}
