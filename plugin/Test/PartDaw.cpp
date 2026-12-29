// lbparts daw: what a DAW does that no other check does (29 Dec 2026): blocks of nothing, events past a block's end, floods, a project cut short, damaged, from
// tomorrow, put in while it plays or from another thread; the settings read back; a file saved under a name with a dot
#include "Parts.h"
#include "../Source/HostSide.h"
#include "../Source/HostTable.h"
#include "../Source/Ui.h"
#include <cmath>
#include <thread>

namespace
{
using namespace parts;
bool loud = false;
template <class... A> void tell(const char* f, A... a) { if (loud) std::printf(f, a...); }
bool plays(P& p) { bool on = false; p.silent(false, [&](Core& c) { on = c.playing() != 0; }); return on; }
int get(P& p, int what) { int v = 0; p.silent(false, [&](Core& c) { v = c.get(what); }); return v; }
juce::AudioProcessorParameter* named(P& p, const char* id)
{
    for (int i = 0; i < host::N; ++i) if (std::strcmp(host::TABLE[i].id, id) == 0) return p.hostSide->setting(i);
    return nullptr;
}
float loudest(Rig& r, int blocks) { float m = 0.0f; r.run(blocks, [&](const juce::AudioBuffer<float>& b, const juce::MidiBuffer&) { m = juce::jmax(m, b.getMagnitude(0, 0, b.getNumSamples())); }); return m; }

// a project that isn't whole: refused, and what is here stays; one of tomorrow with more in it: opened, what isn't known kept
void broken()
{
    Rig r;
    r.p.xTurn({ 1, 80, 0, 0 }, 3, 10);
    r.p.step(1, 0, 3, 0, 0);
    r.run(100);
    const auto whole = project(r.p);
    Rig o;
    o.p.xTurn({ 1, 71, 0, 0 }, 0, -9);
    o.p.step(1, 1, 5, 0, 0);
    o.run(100);
    const auto mine = project(o.p);
    const auto n = (int) whole.getSize();
    int taken = 0, lost = 0;
    juce::String where;
    const auto image = [](const juce::MemoryBlock& m) { juce::MemoryInputStream in(m, false); in.readInt(), in.readInt(), in.readString(); const auto k = in.readInt64(); return (int) (in.getPosition() + k); };
    const int end = image(whole);
    for (int k = 0; k < 40; ++k) {
        const int cut = (int) ((int64_t) (end - 1) * k / 39);
        const bool in = o.p.openProject(juce::MemoryBlock(whole.getData(), (size_t) cut), "CUT");
        if (in) ++taken, where << cut << " ";
        o.p.setStateInformation(whole.getData(), cut);
        if (project(o.p) != mine) { ++lost; o.p.setStateInformation(mine.getData(), (int) mine.getSize()); }
    }
    tell("  %d bytes, %d up to its image's end\n", n, end);
    check(taken == 0 && lost == 0, "a project cut short: " + juce::String(taken) + " of 40 said open (" + where.trim() + "), " + juce::String(lost) + " took the place of what was there");
    juce::Random rnd(5);
    juce::MemoryBlock junk(4096);
    for (int k = 0; k < 30; ++k) {
        for (size_t i = 0; i < junk.getSize(); ++i) junk[i] = (char) rnd.nextInt(256);
        if (k % 3 == 1) std::memcpy(junk.getData(), whole.getData(), 8);
        o.p.setStateInformation(junk.getData(), 1 + rnd.nextInt(4096));
    }
    o.p.setStateInformation(nullptr, 0);
    check(project(o.p) == mine, "anything else than a project: what was there stays");
    int fell = 0;
    for (int k = 0; k < 60; ++k) {               // (a disk's fault: some bytes of it another's)
        auto bad = whole;
        for (int j = 1 + rnd.nextInt(6); j > 0; --j) bad[(size_t) rnd.nextInt(n)] = (char) rnd.nextInt(256);
        o.p.setStateInformation(bad.getData(), n);
        o.run(4);
        fell += std::isfinite(loudest(o, 4)) ? 0 : 1;
    }
    check(fell == 0, "a project with bytes damaged: it lives");
    o.p.setStateInformation(whole.getData(), n);
    check(project(o.p) == whole, "and a good one opens after them");
    auto next = whole;                           // (tomorrow's: a piece this one doesn't know)
    { juce::MemoryOutputStream x(next, true); x.writeInt(0x4C425839), x.writeInt(5), x.write("HELLO", 5); }
    o.p.setStateInformation(next.getData(), (int) next.getSize());
    check(project(o.p) == next, "a project from tomorrow: what isn't known here is kept in it");
}

// the DAW plays: a project put in (its own UNDO, a preset's arrow) goes on with the DAW, from its next bar at the latest
void putWhilePlaying()
{
    for (const int how : { 0, 1, 2 }) {
        const bool old = how == 1;
        Rig r;
        r.p.step(1, 0, 0, 0, 0);
        r.run(50);
        auto pr = project(r.p);
        if (old) { juce::MemoryInputStream in(pr, false); in.readInt(), in.readInt(), in.readString(); const auto k = in.readInt64(); pr.setSize((size_t) (in.getPosition() + k)); r.p.setStateInformation(pr.getData(), (int) pr.getSize()); }
        r.playing = true;
        r.run(400);
        check(plays(r.p), "it plays");
        if (how == 2) msg([&] { r.p.openProject(pr, "A FILE"); });
        else r.p.setStateInformation(pr.getData(), (int) pr.getSize());
        const auto was = r.ppq;
        r.run(400);                              // (2.3 s: a bar and a half)
        const juce::String who = old ? "an older project" : how == 2 ? "a file" : "a project";
        check(plays(r.p) && loudest(r, 40) > 0.01f, who + " put in while the DAW plays, from " + juce::String(was, 1) + ": it plays on");
        r.playing = false;
        r.run(200);
        check(! plays(r.p), who + ": the DAW's STOP");
    }
}

// blocks of no sample, events past the end, a block far longer than said: nothing written beside the block, no note lost
void edges()
{
    Rig r(48000.0, 512);
    const int nch = juce::jmax(2, r.p.getTotalNumOutputChannels());
    auto one = [&](int n, const juce::MidiBuffer& in) {
        juce::AudioBuffer<float> b(nch, n + 4096);
        for (int c = 0; c < nch; ++c) juce::FloatVectorOperations::fill(b.getWritePointer(c), 7.0f, n + 4096);
        float* w[32];
        for (int c = 0; c < nch; ++c) w[c] = b.getWritePointer(c);
        juce::AudioBuffer<float> v(w, nch, n);
        auto m = in;
        r.p.processBlock(v, m);
        bool ok = true;
        for (int c = 0; c < nch; ++c) for (int i = n; i < n + 4096; ++i) ok = ok && b.getSample(c, i) == 7.0f;
        for (const auto e : m) ok = ok && e.samplePosition >= 0 && e.samplePosition < juce::jmax(1, n);
        return ok;
    };
    juce::MidiBuffer none;
    one(512, none);
    auto quiet = [&] { float m = 0.0f; for (int k = 0; k < 30; ++k) { r.buf.clear(); juce::MidiBuffer e; r.p.processBlock(r.buf, e); if (k > 20) m = juce::jmax(m, r.buf.getMagnitude(0, 0, 512)); } return m; };
    check(quiet() < 1.0e-3f, "silent to begin with");
    for (const int at : { 0, 63, 64, 100, 2000 }) {
        juce::MidiBuffer on, off;
        on.addEvent(juce::MidiMessage::noteOn(1, 48, (juce::uint8) 100), at);
        off.addEvent(juce::MidiMessage::noteOff(1, 48), at);
        check(one(64, on), "a note at " + juce::String(at) + " of a block of 64: nothing written past its end");
        float m = 0.0f;
        for (int k = 0; k < 40; ++k) { r.buf.clear(); juce::MidiBuffer e; r.p.processBlock(r.buf, e); if (k > 30) m = juce::jmax(m, r.buf.getMagnitude(0, 0, 512)); }
        check(m > 0.01f, "a note at " + juce::String(at) + " of a block of 64: heard, " + juce::String(m, 4));
        check(one(64, off), "its end");
        check(quiet() < 1.0e-3f, "a note's end at " + juce::String(at) + " of a block of 64: heard");
    }
    {                                            // (a block of nothing: how some DAWs hand their settings and notes)
        juce::MidiBuffer on, off;
        on.addEvent(juce::MidiMessage::noteOn(1, 48, (juce::uint8) 100), 0);
        off.addEvent(juce::MidiMessage::noteOff(1, 48), 0);
        check(one(0, on), "a block of nothing");
        float m = 0.0f;
        for (int k = 0; k < 20; ++k) { r.buf.clear(); juce::MidiBuffer e; r.p.processBlock(r.buf, e); m = juce::jmax(m, r.buf.getMagnitude(0, 0, 512)); }
        check(m > 0.01f, "a note in a block of nothing: heard");
        one(0, off);
        check(quiet() < 1.0e-3f, "its end in a block of nothing: heard");
    }
    r.p.step(1, 0, 0, 0, 0);
    r.playing = true;                            // (PLAY pressed in a block of nothing, others in the middle)
    r.ppq = 0.0;
    for (int k = 0; k < 400; ++k) { if (k % 7 == 0) one(0, none); r.run(1); }
    check(r.p.hostSide->doing() == HostSide::Following && plays(r.p), "blocks of nothing between the others: the DAW is followed");
    for (int k = 0; k < 6; ++k) check(one(5000 + 777 * k, none), "a block far longer than said");
}

// the player's notes out to the DAW: each one ends there too, whatever the DAW plays or stops meanwhile
void out()
{
    Rig r;
    int on = 0, ons = 0;
    bool byp = false;
    auto run = [&](int n) {
        for (int k = 0; k < n; ++k) {
            r.buf.clear();
            if (byp) r.p.processBlockBypassed(r.buf, r.midi); else r.p.processBlock(r.buf, r.midi);
            for (const auto e : r.midi) { const auto m = e.getMessage(); if (m.isNoteOnOrOff() && m.getNoteNumber() == 48) on = m.isNoteOn(), ons += on; }
            r.midi.clear();
        }
    };
    auto hand = [&](int vel) { r.p.send(P::CmdKey, 0, (int16_t) vel); run(8); };
    run(100);
    hand(100), check(on == 1, "a white key held: its note out");
    hand(0), check(on == 0, "let go: its note ends");
    hand(100), ons = 0;
    r.midi.addEvent(juce::MidiMessage::noteOff(1, 48), 0), run(8), hand(0);
    check(on == 0 && ons == 0, "a white key held while the DAW stops (its notes let go): its note hangs in the DAW");
    r.midi.addEvent(juce::MidiMessage::noteOff(1, 48), 0), run(80), hand(100), ons = 0;
    r.midi.addEvent(juce::MidiMessage::noteOn(1, 48, (juce::uint8) 100), 0), run(8);
    r.midi.addEvent(juce::MidiMessage::noteOff(1, 48), 0), run(8), hand(0);
    check(on == 0 && ons == 0, "a white key held while the DAW plays the same note");
    run(100), hand(100), byp = true, hand(0), byp = false, run(8);
    check(on == 0, "a white key let go while the plugin is bypassed: its note hangs in the DAW");
    run(100), hand(100);
    r.p.send(P::CmdKey, 0, 0);
    for (int k = 0; k < 40; ++k) juce::Thread::sleep(20), r.p.idlePump();   // (no sound asked for more than a quarter of a second: the window's clock runs the core)
    run(8);
    check(on == 0, "a white key let go while the DAW asks for no sound: its note hangs in the DAW");
}

// more at once than the FM-1's cable takes: the end of a note is never lost
void flood()
{
    Rig r;
    r.run(20);
    r.midi.addEvent(juce::MidiMessage::noteOn(1, 52, (juce::uint8) 100), 0);
    r.run(80);
    check(loudest(r, 20) > 0.01f, "a slice held, still heard");
    for (int ch = 16; ch > 0; --ch) for (int k = 127; k >= 0; --k) if (k != 52) r.midi.addEvent(juce::MidiMessage::noteOff(ch, k), 0);   // (a DAW's panic)
    for (int c = 0; c < 2000; ++c) r.midi.addEvent(juce::MidiMessage::controllerEvent(1 + c % 16, 1 + c % 100, c & 127), 0);
    r.midi.addEvent(juce::MidiMessage::noteOff(1, 52), 0);
    r.run(40);
    const float m = loudest(r, 20);
    check(m < 1.0e-3f, "four thousand messages, then a note's end: heard; " + juce::String(m, 4));
    juce::Random rnd(3);
    for (int b = 0; b < 200; ++b) {              // (every key, everywhere, all at once)
        for (int k = 0; k < 64; ++k) {
            const int n = 30 + rnd.nextInt(50);
            r.midi.addEvent(rnd.nextBool() ? juce::MidiMessage::noteOn(1, n, (juce::uint8) (1 + rnd.nextInt(127))) : juce::MidiMessage::noteOff(1, n), rnd.nextInt(r.block));
        }
        r.run(1);
    }
    for (int n = 0; n < 128; ++n) r.midi.addEvent(juce::MidiMessage::noteOff(1, n), 0);
    r.run(600);
    float q = loudest(r, 20);
    std::printf("  thousands of notes let go: %.5f", q);
    for (int i = 0; i < 6; ++i) { r.run(100); q = loudest(r, 20); std::printf(", %.5f", q); }   // (what is left dies away: a Mac's took longer to get under it)
    std::puts("");
    check(q < 1.0e-3f, "thousands of notes, then all let go: silent; " + juce::String(q, 4));
}

// every setting set and read back, on a new one: what doesn't stay is named
void readBack()
{
    Rig r;
    r.run(50);
    juce::StringArray odd;
    juce::Random rnd(11);
    for (const bool on : { false, true }) {
        r.playing = on;
        r.run(200);
        for (int i = 0; i < host::N; ++i) {
            auto* q = r.p.hostSide->setting(i);
            const float was = q->getValue();
            for (const float x : { 1.0f, 0.37f, 0.0f, 0.81f }) {
                q->setValue(x);
                const float asked = q->getValue();
                r.run(30);
                if (std::abs(q->getValue() - asked) > 0.0151f || std::abs(asked - x) > (host::TABLE[i].how == host::Fn || host::TABLE[i].how == host::Put ? 0.001f : 0.51f))
                    odd.add(juce::String(on ? "playing " : "") + host::TABLE[i].id + " " + juce::String(x, 2) + ">" + juce::String(asked, 3) + ">" + juce::String(q->getValue(), 3));
            }
            q->setValue(was);
            r.run(30);
        }
    }
    for (auto& s : odd) tell("  %s\n", s.toRawUTF8());
}

// the DAW draws a setting while a hand turns the same knob, the kick and the pattern change under both: at the end the DAW reads what the FM-1 has, and the
// DAW's last word is in
void together()
{
    Rig r;
    r.p.setNonRealtime(true);                    // (every block waits for the core, as in a render)
    r.p.step(1, 0, 0, 0, 0);
    r.playing = true;
    r.run(60);
    juce::Random rnd(9);
    for (const char* id : { "sub_decay", "disto", "echo", "tune" }) {
        int i = 0;
        while (i < host::N && std::strcmp(host::TABLE[i].id, id) != 0) ++i;
        if (i == host::N) { check(false, id); continue; }
        const auto& d = host::TABLE[i];
        auto* q = r.p.hostSide->setting(i);
        const auto has = [&] { lb_xknob_t v[4] {}; r.p.silent(false, [&](Core& c) { c.xRead(&d.a, 1, v); }); return juce::jlimit(0.0f, 1.0f, v[d.knob & 3].norm / d.top); };
        for (int k = 0; k < 400; ++k) {
            if (k % 100 < 70) q->setValue(0.5f + 0.45f * std::sin((float) k * 0.07f));
            if (rnd.nextInt(3) == 0) r.p.xTurn(d.a, d.knob, rnd.nextInt(9) - 4);
            if (k % 37 == 0) named(r.p, "pattern")->setValue((float) rnd.nextInt(4) / 63.0f);
            if (k % 53 == 0) named(r.p, "kick")->setValue((float) rnd.nextInt(6) / 19.0f);
            r.run(1);
        }
        r.run(100);
        const float a = q->getValue(), b = has();
        check(std::abs(a - b) < 1e-4f, juce::String(id) + ": both on it, the DAW reads " + juce::String(a, 3) + ", the FM-1 has " + juce::String(b, 3));
        named(r.p, "pattern")->setValue(5.0f / 63.0f);
        named(r.p, "kick")->setValue(4.0f / 19.0f);
        q->setValue(0.7f);                       // (the three in one block)
        r.run(100);
        check(std::abs(has() - 0.7f) < 0.075f && std::abs(q->getValue() - has()) < 1e-4f && get(r.p, 6) == 4 && get(r.p, 7) == 5,
              juce::String(id) + " with a pattern and a kick in one block: all three in, " + juce::String(has(), 3));
    }
}

// SYNC off: the DAW's PLAY and tempo are nothing to it; on again while the DAW plays: from its next bar. The outputs: every layout a DAW may ask for
void apart()
{
    Rig r;
    r.p.step(1, 0, 0, 0, 0);
    auto* sync = r.p.params.getParameter("sync");
    sync->setValueNotifyingHost(0.0f);
    r.run(20);
    r.playing = true;
    r.run(200);
    check(! plays(r.p) && r.p.hostSide->doing() == HostSide::Own, "SYNC off: the DAW's PLAY doesn't start it");
    sync->setValueNotifyingHost(1.0f);
    r.run(300);
    check(plays(r.p) && r.p.hostSide->doing() == HostSide::Following, "SYNC on again while the DAW plays: followed");
    using Set = juce::AudioChannelSet;
    auto as = [&](const Set& m, const Set& k, const Set& d, const Set& b) { juce::AudioProcessor::BusesLayout l; for (auto& s : { m, k, d, b }) l.outputBuses.add(s); return l; };
    const auto st = Set::stereo(), no = Set::disabled();
    check(! r.p.checkBusesLayoutSupported(as(Set::mono(), no, no, no)) && ! r.p.checkBusesLayoutSupported(as(st, Set::mono(), no, no)) && ! r.p.checkBusesLayoutSupported(as(no, st, st, st)), "one channel, no main output: refused");
    double main[8] {};
    for (int m = 0; m < 8; ++m) {
        std::unique_ptr<P> made;                 // (made and thrown away where a DAW does: beside its timers, never under them)
        msg([&] { made = std::make_unique<P>(); });
        P& q = *made;
        const auto l = as(st, m & 1 ? st : no, m & 2 ? st : no, m & 4 ? st : no);
        check(q.setBusesLayout(l), "outputs on or off, " + juce::String(m));
        q.setRateAndBufferSizeDetails(48000.0, 256);
        q.prepareToPlay(48000.0, 256);
        q.setNonRealtime(true);
        q.step(1, 0, 0, 0, 0);
        const int nch = q.getTotalNumOutputChannels();
        juce::AudioBuffer<float> b(nch, 256);
        double rest = 0.0;
        for (int k = 0; k < 160; ++k) {
            juce::MidiBuffer in;
            if (k == 20) in.addEvent(juce::MidiMessage::noteOn(1, 48, (juce::uint8) 100), 5);
            b.clear();
            q.processBlock(b, in);
            main[m] += b.getRMSLevel(0, 0, 256);
            for (int c = 2; c < nch; ++c) rest += b.getMagnitude(c, 0, 256);
        }
        check(nch == 2 + 2 * ((m & 1) + (m >> 1 & 1) + (m >> 2)) && std::isfinite(rest) && (rest > 0.01) == ((m & 4) != 0), "outputs " + juce::String(m) + ": a slice on BREAK alone, " + juce::String(rest, 3));
        check(main[m] > 0.1 && std::abs(main[m] - main[0]) < 1e-9, "outputs " + juce::String(m) + ": the main one the same");
        msg([&] { made = nullptr; });
    }
}

// a state taken and put from two other threads while the sound goes on: no fall, and the last one put is in
void threads()
{
    Rig r;
    r.p.xTurn({ 1, 80, 0, 0 }, 3, 10);
    r.run(50);
    const auto a = project(r.p);
    r.p.xTurn({ 1, 71, 0, 0 }, 0, -9);
    r.run(50);
    const auto b = project(r.p);
    std::atomic<bool> stop { false };
    std::thread get([&] { while (! stop) { const auto m = project(r.p); juce::Thread::sleep(3); } });
    std::thread put([&] { for (int k = 0; k < 40; ++k) { const auto& m = k & 1 ? a : b; r.p.setStateInformation(m.getData(), (int) m.getSize()); juce::Thread::sleep(11); } stop = true; });
    juce::Random rnd(2);
    while (! stop) {
        r.playing = rnd.nextInt(50) != 0;
        r.p.hostSide->setting(3 + rnd.nextInt(host::N - 3))->setValue(rnd.nextFloat());
        r.run(1);
        juce::Thread::sleep(1);
    }
    get.join(), put.join();
    r.playing = false;
    r.run(200);
    r.p.setStateInformation(a.getData(), (int) a.getSize());
    check(project(r.p) == a, "a project taken and put by other threads: the last is in, whole");
}

// "save as" a name with a dot, a name that is there; a file renamed over another
void names()
{
    const auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("lbdaw-" + juce::String::toHexString(juce::Random::getSystemRandom().nextInt()));
    dir.createDirectory();
    auto as = [&](const char* typed, const char* e) { return ui::savedAs(dir.getChildFile(typed), e).getFileName(); };
    check(as("LOAF 1.0", "lbpreset") == "LOAF 1.0.lbpreset" && as("LOAF 1.0.lbpreset", "lbpreset") == "LOAF 1.0.lbpreset" && as("LOAF.BAK", "bak") == "LOAF.BAK"
              && as("LOAF", "bak") == "LOAF.bak" && as("V1.2 HARD. ", "bak") == "V1.2 HARD.bak", "a name with a dot keeps its end: " + as("LOAF 1.0", "bak"));
    dir.getChildFile("LOAF 1.0.bak").replaceWithText("before");
    const auto beside = as("LOAF 1.0", "bak");
    check(beside.startsWith("LOAF 1.0") && beside.endsWith(".bak") && ! dir.getChildFile(beside).exists() && as("LOAF 1.0.bak", "bak") == "LOAF 1.0.bak", "one is there, which nobody was asked about: beside it, " + as("LOAF 1.0", "bak"));
    check(ui::savedAs({}, "bak") == juce::File(), "CANCEL stays one");
    dir.getChildFile("A.lbkick").replaceWithText("a"), dir.getChildFile("B.lbkick").replaceWithText("b");
    check(ui::movedTo(dir.getChildFile("A.lbkick"), dir.getChildFile("B.lbkick")).isNotEmpty() && dir.getChildFile("B.lbkick").loadFileAsString() == "b" && dir.getChildFile("A.lbkick").existsAsFile(),
          "a kick renamed as another one: neither is lost");
    check(ui::movedTo(dir.getChildFile("A.lbkick"), dir.getChildFile("C 1.0.lbkick")).isEmpty() && dir.getChildFile("C 1.0.lbkick").loadFileAsString() == "a", "renamed");
    dir.deleteRecursively();
}
}

int parts::partDaw(const juce::StringArray& args)
{
    loud = args.contains("v");
    const auto some = args.contains("only") ? args[args.indexOf("only") + 1] : juce::String();
    const auto go = [&](const char* n, void (*f)()) { if (some.isEmpty() || some == n) { const double t = nowMs(); f(); tell("  %s: %.1f s\n", n, (nowMs() - t) / 1000.0); } };
    go("names", names);
    go("broken", broken);
    go("put", putWhilePlaying);
    go("edges", edges);
    go("flood", flood);
    go("out", out);
    go("back", readBack);
    go("together", together);
    go("apart", apart);
    go("threads", threads);
    return 0;
}
