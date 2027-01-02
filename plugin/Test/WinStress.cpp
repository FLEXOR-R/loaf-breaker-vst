// Rough hands (29 Dec 2026): the whole window under somebody who does anything, a seed at a time, always the same for the same seed.
//   rough [DIR|- SEED N PACE WHAT]   N gestures, PACE ms at most between two; WHAT: "fm1" one plugged in and out, "daw" a DAW that starts, stops, jumps and sends notes, "before" the
//                                    windows of before too, "clear" the clear window, and the one of one view when it is gone to (2 Jan 2027), "aside" the sound card on a thread of its own. After it: nothing fell, what the window shows is the core's, no note is
//                                    left hanging, no sample is wrong, UNDO all the way is the project of the start.
// LB_SAY=1 each gesture as it is done.
#include "Win.h"
#include "Fm1Machine.h"
#include "../Source/HostSide.h"
#include "../Source/KeyMap.h"
#include "../Source/Library.h"
#include "../Source/OwnBreaks.h"
#include "../Source/PluginEditor.h"
#include "../Source/win/Editor.h"
#include "../Source/win/Grid.h"
#include "../Source/win/Keys.h"
#include "../Source/win/MainMenu.h"
#include "../Source/win/Patterns.h"
#include "../Source/win/Sheets.h"
#include "../Source/win/Shelf.h"
#include "../Source/win/TopBar.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <map>
#if JUCE_LINUX
#include <csignal>
#include <dirent.h>
#include <malloc.h>
#include <sys/resource.h>
#include <unistd.h>
#endif

using namespace win;
using namespace wins;
namespace
{
juce::PropertiesFile& kept() { return *ui::settings().getUserSettings(); }
const int CTRL = juce::ModifierKeys::commandModifier, SHIFT = juce::ModifierKeys::shiftModifier;

struct Daw : juce::AudioPlayHead         // a DAW's transport
{
    std::atomic<bool> plays { false };
    std::atomic<double> bpm { 170.0 }, ppq { 0.0 };
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo i;
        i.setIsPlaying(plays), i.setBpm(bpm.load()), i.setPpqPosition(ppq.load()), i.setTimeSignature(TimeSignature { 4, 4 }), i.setPpqPositionOfLastBarStart(std::floor(ppq / 4.0) * 4.0);
        return i;
    }
};
struct Out                               // what comes out of the plugin, all of it
{
    std::atomic<int> bad { 0 }, blocks { 0 }, late { 0 };
    std::atomic<float> most { 0.0f }, now { 0.0f };
    std::map<int, int> down;             // the notes it plays into the DAW, by channel and number
    juce::CriticalSection lock;
    juce::MidiBuffer in;                 // the DAW's own, for the next block
    double t0 = 0.0;
    void operator()(juce::AudioBuffer<float>& b, juce::MidiBuffer& m, bool after)
    {
        if (! after) { const juce::ScopedLock sl(lock); m.swapWith(in); t0 = wins::nowMs(); return; }
        if (wins::nowMs() - t0 > 5.8) ++late;
        float top = 0.0f;
        for (int c = 0; c < b.getNumChannels(); ++c)
            for (int i = 0; i < b.getNumSamples(); ++i) { const float x = b.getSample(c, i); if (! std::isfinite(x)) ++bad; else top = juce::jmax(top, std::abs(x)); }
        now = top, most = juce::jmax(most.load(), top), ++blocks;
        const juce::ScopedLock sl(lock);
        for (const auto q : m) { const auto z = q.getMessage(); if (z.isNoteOnOrOff()) down[z.getChannel() * 256 + z.getNoteNumber()] = z.isNoteOn(); }
    }
    juce::String hanging() { const juce::ScopedLock sl(lock); juce::String s; for (auto& [k, n] : down) if (n != 0) s << k / 256 << "/" << k % 256 << " "; return s; }
};
struct Bits { juce::String par; juce::MemoryBlock image; std::map<uint32_t, juce::MemoryBlock> pieces; };
Bits bits(const juce::MemoryBlock& b)     // a project taken to pieces (PluginProcessor's own order)
{
    Bits r;
    juce::MemoryInputStream in(b, false);
    in.readInt(), in.readInt();
    r.par = in.readString();
    juce::MemoryBlock z;
    in.readIntoMemoryBlock(z, (int) in.readInt64());
    { juce::MemoryInputStream i(z, false); juce::GZIPDecompressorInputStream g(i); g.readIntoMemoryBlock(r.image); }
    while (in.getNumBytesRemaining() >= 8) { const auto t = (uint32_t) in.readInt(); const int n = in.readInt(); in.readIntoMemoryBlock(r.pieces[t], n); }
    return r;
}

struct Hands
{
    juce::PropertySet user;              // (the settings the other checks had: put back)
    int skin = 0, zoomed = 0;
    juce::File was = Fm1Desk::homeAt, home = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("lbwin-rough-" + juce::Uuid().toString());
    Rig r;
    Daw daw;
    Out out;
    wins::Kept<win::Editor> e;
    juce::Random rnd;
    juce::String what;
    juce::StringArray files;             // to let go over the window
    std::vector<juce::String> names;
    std::atomic<bool> over { false };
    std::thread card;
    int taken = 0;
    bool say = std::getenv("LB_SAY") != nullptr;
    bool has(const char* w) const { return what.contains(w); }
    Hands(const juce::StringArray& a, int seed, const juce::String& w) : r(a.isEmpty() || a[0] == "-" ? juce::File() : juce::File(a[0])), rnd(seed), what(w)
    {
        r.ear = [this](juce::AudioBuffer<float>& b, juce::MidiBuffer& m, bool after) { out(b, m, after); if (after && daw.plays) daw.ppq = daw.ppq + 256.0 / 44100.0 * daw.bpm / 60.0; };
        msg([&] {
            user = kept(), skin = ui::curIndex(), zoomed = zoom::get();
            home.createDirectory(), Fm1Desk::homeAt = home;
            kept().setValue("oneBefore", false), kept().setValue("oneClear", has("clear")), kept().setValue("helloSeen", true), kept().setValue("importAsked", true), kept().setValue("oneW", 1200), kept().setValue("oneH", 750);
            zoom::set(0);
            Carry::out = [this](const juce::StringArray& f, juce::Component&) { taken += f.size(); return true; };
            if (has("daw")) r.p.setPlayHead(&daw);
        });
        if (has("aside")) {
            r.aside = true;
            card = std::thread([this] { for (double next = wins::nowMs(); ! over; next += 5.8) { r.block(); if (const double d = next + 5.8 - wins::nowMs(); d > 1.0) juce::Thread::sleep((int) d); else if (d < -50.0) next = wins::nowMs(); } });
        }
        make();
        open();
        r.until(20000.0, [&] { return r.p.library->list()->whole && ! r.p.library->busy(); });
        r.run(500.0);
    }
    ~Hands()
    {
        shut();
        over = true;
        if (card.joinable()) card.join();
        r.aside = false;
        msg([&] {
            r.p.setPlayHead(nullptr);
            ui::setSkin(skin), zoom::set(zoomed);
            for (auto& k : juce::StringArray(kept().getAllProperties().getAllKeys())) if (! user.containsKey(k)) kept().removeValue(k);
            kept().addAllPropertiesFrom(user), kept().saveIfNeeded();
        });
        r.ear = {};
        home.deleteRecursively();
        Fm1Desk::homeAt = was;
    }
    void open() { msg([&] { e.reset(dynamic_cast<win::Editor*>(r.p.createEditor())); e->addToDesktop(0); e->setTopLeftPosition(0, 0); e->setVisible(true); }); r.drive(e.get()); }
    void shut() { r.drive(nullptr); msg([&] { e.reset(); }); }
    Main* m() { return e != nullptr ? e->main() : nullptr; }
    void make()                          // sounds and rubbish
    {
        const auto d = home.getChildFile("in");
        d.createDirectory();
        const auto put = [&](const char* n, const juce::MemoryBlock& b) { const auto f = d.getChildFile(n); f.replaceWithData(b.getData(), b.getSize()); files.add(f.getFullPathName()); };
        juce::MemoryBlock junk(5000);
        for (size_t i = 0; i < junk.getSize(); ++i) junk[i] = (char) rnd.nextInt(256);
        put("NOTHING.wav", {}), put("JUNK.wav", junk), put("JUNK.bak", junk), put("JUNK.lbkick", junk), put("JUNK.lbpreset", junk), put("JUNK.lbdrum", junk), put("NOTHING.bak", {}), put("NOTHING.lbkick", {}), put("NOTES.txt", junk), put("JUNK.mp3", junk);
        juce::MemoryBlock bak, pro, w;
        juce::String s;
        msg([&] { r.p.exportFm1(bak, s), r.p.getStateInformation(pro); });
        auto half = bak;
        half.setSize(bak.getSize() / 2);
        put("GOOD.bak", bak), put("HALF.bak", half), put("GOOD.lbpreset", pro);
        half = pro, half.setSize(pro.getSize() / 2), put("HALF.lbpreset", half);
        juce::MemoryBlock kick;
        msg([&] { kick = r.p.kickRead(nullptr, 3); });
        put("BARE.lbkick", kick);
        for (int k = 0; k < 2; ++k) {
            juce::WavAudioFormat f;
            const int n = 44100 * 60 * 8 / 170;
            juce::AudioBuffer<float> b(1 + k, n);
            for (int c = 0; c <= k; ++c) for (int i = 0; i < n; ++i) { const int per = 44100 * 60 / 170 / 2, q = i % per; b.setSample(c, i, 0.7f * std::exp(-(float) q / 2500.0f) * std::sin((float) q * ((i / per) % 2 ? 0.21f : 0.013f))); }
            const auto to = d.getChildFile(k ? "LOOP 170.wav" : "HIT.wav");
            if (std::unique_ptr<juce::AudioFormatWriter> o(f.createWriterFor(new juce::FileOutputStream(to), 44100.0, (unsigned) (1 + k), 16, {}, 0)); o != nullptr) o->writeFromAudioSampleBuffer(b, 0, k ? n : 9000);
            files.add(to.getFullPathName());
        }
        to(juce::File(files.getReference(files.size() - 1)));
    }
    void to(const juce::File& wav)       // cut short in the middle of its sound
    {
        juce::MemoryBlock b;
        wav.loadFileAsData(b), b.setSize(b.getSize() / 3);
        const auto f = wav.getSiblingFile("CUT 170.wav");
        f.replaceWithData(b.getData(), b.getSize()), files.add(f.getFullPathName());
    }
    static void deep(juce::Component& c, std::vector<juce::Component*>& v) { for (auto* k : c.getChildren()) if (k->isVisible()) { v.push_back(k); deep(*k, v); } }
    // a place of the window: anywhere, or in one of its parts taken at random (the small ones as often as the large)
    juce::Point<float> anywhere(juce::String& on)
    {
        juce::Point<float> p;
        const float a = rnd.nextFloat(), b = rnd.nextFloat(), c = rnd.nextFloat();
        msg([&] {
            p = { a * (float) e->getWidth(), b * (float) e->getHeight() };
            if (c < 0.7f) {
                std::vector<juce::Component*> v;
                deep(*e, v);
                if (! v.empty()) { auto* k = v[(size_t) (c / 0.7f * (float) v.size()) % v.size()]; if (const auto q = e->getLocalPoint(k, juce::Point<float>(a * (float) k->getWidth(), b * (float) k->getHeight())); e->getLocalBounds().toFloat().contains(q)) p = q; }
            }
            auto* k = e->getComponentAt(p.toInt());
            for (int i = 0; k != nullptr && k != e.get() && i < 4; ++i, k = k->getParentComponent()) { on << (i ? " < " : "") << k->getName(); if (auto* t = dynamic_cast<Touch*>(k); t != nullptr && t->help.name.isNotEmpty()) on << " [" << t->help.name << "]"; }
        });
        return p;
    }
    // what opens something of the computer's (a browser, a folder, its own file window) isn't pressed here
    static bool leaves(const juce::String& s) { for (auto* q : { "MANUAL", "FOLDER", "SITE", "DOWNLOAD", "LICENCE", "SEND FLEXOR", "WHERE IT IS", "ISSUE", "A FILE", "FILE", "OPEN A", "SAVE AS", "HTTP", "GITHUB", "JUCE", "SOURCE", "CHANGELOG", "WHOLE SCREEN" }) if (s.toUpperCase().contains(q)) return true; return false; }
    void list()                          // the list or the question that is open: a line of it, ESC, elsewhere, or left there
    {
        const int g = rnd.nextInt(10), pick = rnd.nextInt(4096), more = rnd.nextInt(4096);
        for (int turn = 0; turn < 2; ++turn) {
            juce::Component* in = nullptr;
            juce::Rectangle<int> z;
            juce::String t;
            msg([&] {
                if (auto* q = Menu::now(); q != nullptr && q->size() > 0) { const int i = (turn ? more : pick) % q->size(); t = q->textOf(i); z = q->line(i), in = q; if (! q->getLocalBounds().contains(z.getCentre())) in = nullptr; }
                else if (auto* k = Ask::now()) { in = k; t = "question"; z = k->answer(0); if (! k->getLocalBounds().contains(z.getCentre())) in = nullptr; }
            });
            if (in == nullptr || g >= 9) return;
            if (g < 7 && ! leaves(t)) {
                if (say) std::printf("      \"%s\"\n", t.toRawUTF8());
                r.click(*in, z.toFloat().getCentre());
            } else r.key(juce::KeyPress(juce::KeyPress::escapeKey));
            r.run(30.0);
        }
    }
    void key(const juce::KeyPress& k) { r.key(k); msg([&] { if (e != nullptr) if (auto* q = e->getPeer()) q->handleKeyUpOrDown(false); }); }
    void rubbishKey()
    {
        using K = juce::KeyPress;
        static const int S[] = { K::escapeKey, K::returnKey, K::spaceKey, K::tabKey, K::deleteKey, K::backspaceKey, K::upKey, K::downKey, K::leftKey, K::rightKey, K::pageUpKey, K::pageDownKey, K::homeKey, K::endKey, K::F1Key, K::F5Key };
        const int g = rnd.nextInt(10);
        if (g < 4) { const int c = S[rnd.nextInt(16)]; key(K(c, juce::ModifierKeys(rnd.nextInt(4) == 0 ? SHIFT : 0), c == K::spaceKey ? (juce::juce_wchar) ' ' : 0)); }
        else if (g < 7) { static const char L[] = "zyacvxfZbdq"; const char c = L[rnd.nextInt(11)]; key(K(juce::CharacterFunctions::toLowerCase((juce::juce_wchar) c), juce::ModifierKeys(CTRL | (c == 'Z' ? SHIFT : 0)), 0)); }
        else { const int n = 1 + rnd.nextInt(6); for (int i = 0; i < n; ++i) { const auto c = (juce::juce_wchar) (g == 9 ? '0' + rnd.nextInt(10) : 33 + rnd.nextInt(90)); key(K((int) c, {}, c)); } }
    }
    void one(int i)
    {
        juce::String on;
        auto p = anywhere(on);
        const int g = rnd.nextInt(100);
        if (say) std::printf("   %d: %d at %.0f %.0f %s\n", i, g, (double) p.x, (double) p.y, on.toRawUTF8());
        const bool out_ = leaves(on);
        bool open_ = false;
        msg([&] { open_ = Menu::now() != nullptr || Ask::now() != nullptr; });
        if (open_ && g < 60) { list(); return; }
        auto elsewhere = [&] { return juce::Point<float>(rnd.nextFloat() * 1400.0f - 100.0f, rnd.nextFloat() * 950.0f - 100.0f); };
        if (g < 26) { if (! out_) r.click(*e, p, g < 3 ? SHIFT : g < 5 ? CTRL : 0); }
        else if (g < 48) {
            if (out_) return;
            r.down(*e, p, g < 29 ? SHIFT : g < 31 ? CTRL : 0);
            const auto t = rnd.nextBool() ? p + juce::Point<float>(rnd.nextFloat() * 200.0f - 100.0f, rnd.nextFloat() * 200.0f - 100.0f) : elsewhere();
            r.drag(*e, t, 2 + rnd.nextInt(14));
            if (g == 47) key(juce::KeyPress(juce::KeyPress::escapeKey)), r.drag(*e, p, 4);
            if (g == 46) { shut(), r.run(20.0), open(); }
            if (g == 45) { msg([&] { r.p.history(P::HistUndo); }), r.run(40.0), r.drag(*e, elsewhere(), 4); }
            r.up();
        }
        else if (g < 58) { r.right(*e, p), r.run(10.0), list(); }
        else if (g < 62) { if (! out_) r.twice(*e, p); }
        else if (g < 66) r.wheel(*e, p, rnd.nextFloat() * 2.0f - 1.0f);
        else if (g < 80) rubbishKey();
        else if (g < 84) { static const P::Hist H[] = { P::HistUndo, P::HistUndo, P::HistRedo, P::HistAB, P::HistCopy }; const int n = 1 + rnd.nextInt(3); for (int k = 0; k < n; ++k) { const auto h = H[rnd.nextInt(5)]; msg([&] { r.p.history(h); }); } }
        else if (g < 87) { const int w = 800 + rnd.nextInt(1120), h = 520 + rnd.nextInt(560); msg([&] { e->setSize(w, h); }); }
        else if (g == 87) { const int s = rnd.nextInt(ui::fm1First()); msg([&] { ui::setSkin(s), skinChanged(*e); }); }
        else if (g == 88) { const int z = rnd.nextInt(4); msg([&] { zoom::set(z == 0 ? 0 : 50 + 50 * z); if (m() != nullptr) m()->outside.zoomed(); else if (e->clear() != nullptr) e->clear()->outside.zoomed(); }); }
        else if (g < 91) { shut(), r.run(rnd.nextInt(60)), open(); }
        else if (g < 95) {
            juce::StringArray f;
            for (int k = rnd.nextInt(4) == 0 ? 3 : 1; --k >= 0;) f.add(files[rnd.nextInt(files.size())]);
            if (say) std::printf("      %s\n", juce::File(f[0]).getFileName().toRawUTF8());
            msg([&] { juce::FileDragAndDropTarget* t = m(); if (t == nullptr) t = e->clear(); if (t != nullptr && t->isInterestedInFileDrag(f)) { t->fileDragEnter(f, 400, 300); if (rnd.nextInt(6) == 0) t->fileDragExit(f); else t->filesDropped(f, 400, 300); } });
            r.run(40.0), list();
        }
        else if (g == 95) { juce::MemoryBlock b; msg([&] { r.p.getStateInformation(b); }); check(b.getSize() > 1000, "the DAW saves the project meanwhile"); }
        else if (g < 98 && has("daw")) {
            if (rnd.nextBool()) daw.plays = ! daw.plays; else if (rnd.nextBool()) daw.ppq = (double) rnd.nextInt(64); else daw.bpm = 120.0 + rnd.nextInt(100);
            const juce::ScopedLock sl(out.lock);
            for (int k = 0; k < 4; ++k) { const int n = 36 + rnd.nextInt(28); out.in.addEvent(juce::MidiMessage::noteOn(1, n, (juce::uint8) (1 + rnd.nextInt(127))), k * 20), out.in.addEvent(juce::MidiMessage::noteOff(1, n), 100 + k * 20); }
        }
        else if (g == 98 && has("before")) {
            msg([&] { e->before(true); }), r.run(200.0);
            for (int k = 0; k < 6; ++k) { juce::String s; const auto q = anywhere(s); if (! leaves(s) && ! s.contains("SAVE") && ! s.contains("LOAD")) r.click(*e, q); r.run(40.0); }
            msg([&] { juce::ModalComponentManager::getInstance()->cancelAllModalComponents(); juce::PopupMenu::dismissAllActiveMenus(); });
            r.run(60.0), msg([&] { e->before(false); });
        }
        else if (g == 99 && has("fm1")) M.plugged = ! M.plugged;
        else key(juce::KeyPress(juce::KeyPress::spaceKey, {}, ' '));
        if (! has("clear")) { if (m() == nullptr) msg([&] { if (e != nullptr) e->before(false); }); }
        else if (e != nullptr && e->clear() == nullptr && rnd.nextInt(5) == 0) msg([&] { e->window(Editor::InClear); });   // (a while in the window of one view, then back)
    }
    // what each setting in sight says beside what the core says of it
    int truth(juce::StringArray& wrong)
    {
        int n = 0;
        msg([&] {
            std::vector<juce::Component*> v;
            deep(*e, v);
            r.p.silent(false, [&](Core& q) {
                for (auto* k : v) if (auto* c = dynamic_cast<Control*>(k); c != nullptr && c->isShowing() && c->v != nullptr && c->v->address() != nullptr) {
                    lb_xknob_t z[4] {};
                    q.xRead(c->v->address(), 1, z);
                    for (auto& s : z) if (juce::String::fromUTF8(s.name).trim() == c->v->name().trim() && s.name[0] != 0) {
                        ++n;
                        const auto is = juce::String::fromUTF8(s.val).trim(), says = c->v->text().trim();
                        if (is != says) wrong.add(c->v->name() + " (" + juce::String((int) c->v->address()->kind) + "/" + juce::String((int) c->v->address()->a) + "/" + juce::String((int) c->v->address()->b) + "): shows \"" + says + "\", is \"" + is + "\"");
                        break;
                    }
                }
            });
        });
        return n;
    }
    juce::StringArray texts()            // every setting of the core's in sight, by what it is
    {
        juce::StringArray a;
        msg([&] { std::vector<juce::Component*> v; deep(*e, v); for (auto* k : v) if (auto* c = dynamic_cast<Control*>(k); c != nullptr && c->isShowing() && c->v != nullptr && c->v->address() != nullptr) a.add(c->getName() + " " + c->part + " " + c->v->name() + "=" + c->v->text()); });
        a.sort(false);
        return a;
    }
    std::vector<uint8_t> state() { std::vector<uint8_t> o; msg([&] { r.p.silent(false, [&](Core& k) { std::vector<uint8_t> raw(k.stateSize()); o.resize(raw.size()); k.stateGet(raw.data(), o.data()); }); }); return o; }
    juce::MemoryBlock project() { juce::MemoryBlock b; msg([&] { r.p.getStateInformation(b); }); return b; }
    bool playing() { bool on = false; msg([&] { r.p.silent(false, [&](Core& k) { on = k.playing() != 0; }); }); return on; }
    void still()                         // hands off, everything stopped
    {
        r.up();
        for (int i = 0; i < 6; ++i) key(juce::KeyPress(juce::KeyPress::escapeKey));
        msg([&] { Menu::shut(); if (Ask::now() != nullptr) Ask::shut(); });
        daw.plays = false;
        r.run(200.0);
        for (int i = 0; i < 4 && playing(); ++i) { msg([&] { r.p.send(P::CmdButton, LB_PLAY, 1); }); r.run(60.0); msg([&] { r.p.send(P::CmdButton, LB_PLAY, 0); }); r.run(400.0); }
        r.until(20000.0, [&] { return ! r.p.library->busy(); });
        r.run(1200.0);
    }
};

int rough(const juce::StringArray& a)
{
    const int seed = a.size() > 1 ? a[1].getIntValue() : 11, n = a.size() > 2 ? a[2].getIntValue() : 60, pace = a.size() > 3 ? a[3].getIntValue() : 160;
    const juce::String what = a.size() > 4 ? a[4] : juce::String("daw");
    const int f0 = fails;
    Hands h(a, seed, what);
    auto& r = h.r;
    auto& p = r.p;
   #if LB_FM1_PRETEND
    if (h.has("fm1")) {
        juce::MemoryBlock plain;
        juce::String rep;
        msg([&] { p.setController(false); p.link.use(std::make_unique<Wire>()); p.exportFm1(plain, rep); });
        fp_new(), fp_save(static_cast<const uint8_t*>(plain.getData()), (uint32_t) plain.getSize());
        M.over = false, M.press = 1, M.t = std::thread(machine), M.plugged = true;
    }
   #endif
    // (played once, so that what the first PLAY settles is settled)
    h.key(juce::KeyPress(juce::KeyPress::spaceKey, {}, ' ')), r.run(700.0), h.still();
    int steps0 = 0;
    msg([&] { steps0 = p.histNames(true, 1000).size(); });
    auto* sync = p.params.getParameter("sync");   // (where TEMPO comes from is the DAW's to undo, and the core's CLOCK IN follows it: put back by hand below)
    const float sync0 = sync->getValue();
    const auto s0 = h.state();
    const auto p0 = h.project();
    auto was = s0;
    const auto at = [&](const char* w) { if (! h.say) return; const auto z = h.state(); msg([&] { p.silent(false, [&](Core& k) { std::printf("      %s: 0x%x since the last look\n", w, (unsigned) k.stateDiff(was.data(), z.data())); }); }); was = z; };
    for (int i = 0; i < n; ++i) {
        h.one(i), r.run(h.rnd.nextInt(juce::jmax(1, pace)));
        if (! h.say) continue;
        if (const int o = p.handsOn.load(); o != 0) std::printf("      %d hands on\n", o);
        const auto is = h.state();       // (what it changed, what it is called)
        msg([&] { p.silent(false, [&](Core& k) { if (const auto d = k.stateDiff(was.data(), is.data())) std::printf("      0x%x, %d steps: %s\n", (unsigned) d, p.histNames(true, 1000).size(), p.histNames(true, 1)[0].toRawUTF8()); }); });
        was = is;
    }
   #if LB_FM1_PRETEND
    if (h.has("fm1")) { M.plugged = true; r.until(60000.0, [&] { return ! p.desk.busy() && ! p.link.busy(); }); }
   #endif
    at("before stopping"), h.still(), at("stopped");
    const int hands = p.handsOn.load();
    const juce::String of = "seed " + juce::String(seed) + " (" + what + ", " + juce::String(n) + " gestures, " + juce::String(pace) + " ms)";
    r.png("rough_" + juce::String(seed));
    // ---- the window against the core, and against a window opened now
    juce::StringArray wrong;
    int seen = 0;
    if (! r.until(3000.0, [&] { wrong.clear(); seen = h.truth(wrong); return wrong.isEmpty(); })) check(false, of + ": " + wrong.joinIntoString("; "));
    msg([&] { zoom::set(0); });
    const auto t1 = h.texts();
    h.shut(), r.run(60.0), h.open(), r.run(1500.0);
    auto t2 = h.texts();
    at("another window");
    { juce::StringArray l; for (auto& s : t1) if (! t2.contains(s) && ! s.contains(" CHAIN="))   // (which chain is looked at: the window's own)
        { const auto k = s.upToFirstOccurrenceOf("=", true, false); for (auto& q : t2) if (q.startsWith(k)) { l.add(s + " / " + q); break; } }
      check(l.isEmpty(), of + ": a window opened now says otherwise: " + l.joinIntoString("; ")); }
    // ---- what comes out
    check(hands == 0, of + ": " + juce::String(hands) + " hands still said to hold something: every step from there on is one");
    check(h.out.bad == 0, of + ": " + juce::String(h.out.bad.load()) + " samples that are no number");
    check(h.out.most < 4.0f, of + ": the loudest sample " + juce::String(h.out.most.load()));
    check(h.out.hanging().isEmpty(), of + ": notes left on for the DAW: " + h.out.hanging());
    // ---- UNDO all the way
    const auto daws = [&] { r.run(300.0); msg([&] { if (sync->getValue() != sync0) sync->setValueNotifyingHost(sync0); if (h.say) std::printf("      sync %g\n", sync->getValue()); }); r.run(700.0); };
    daws(), at("the DAW's own put back");
    int left = 0, back = 0;
    for (; back < 2000; ++back) {
        msg([&] { left = p.histNames(true, 1000).size(); });
        if (left <= steps0) break;
        const int l0 = left;
        juce::String name;
        msg([&] { name = p.histNames(true, 1)[0]; p.history(P::HistUndo); });
        if (h.say) { const auto z = h.state(); msg([&] { p.silent(false, [&](Core& k) { std::printf("      before UNDO of %s: 0x%x from the start\n", name.toRawUTF8(), (unsigned) k.stateDiff(s0.data(), z.data())); }); }); }
        if (! r.until(3000.0, [&] { return p.histNames(true, 1000).size() < l0; })) { P::HistView v; uint32_t z = 0; msg([&] { p.histIfNew(z, v); }); check(false, of + ": UNDO stays at " + name + ": " + v.said); break; }
    }
    daws();                              // (a project brought in had its own)
    auto s1 = h.state();
    uint32_t d = 1, held = 0;
    bool elsewhere = false;
    msg([&] { p.silent(false, [&](Core& k) {
        int32_t b0 = 0, b1 = 0;
        std::memcpy(&b0, s0.data() + 32, 4), std::memcpy(&b1, s1.data() + 32, 4);
        elsewhere = b0 != b1;
        held = k.stateDiff(s0.data(), s1.data());
        std::memcpy(s1.data() + 8, s0.data() + 8, 28);   // (lbstate.c st_head_t: which kick, break, pattern and BRK SEQ are in hand is the song's as well as a hand's: no step of anybody)
        d = k.stateDiff(s0.data(), s1.data());
    }); });
    if (elsewhere) d &= ~(1u << LB_ST_BRKSEQ);           // (its switch says THE BREAK or not, as the one in hand is)
    check(d == 0 || left < steps0 || back >= 299, of + ": UNDO to the start isn't the start: 0x" + juce::String::toHexString((int) d));
    const auto b0 = bits(p0), b1 = bits(h.project());
    juce::String other;
    if (h.say) for (size_t i = 48; i < s0.size(); ++i) if (s0[i] != s1[i]) std::printf("      at the end, byte %d: %d > %d\n", (int) i, s0[i], s1[i]);
    if (b0.par != b1.par) other << " parameters";
    if (b0.image != b1.image) { int k = 0; size_t at = 0; for (size_t i = 0; i < juce::jmin(b0.image.getSize(), b1.image.getSize()); ++i) if (b0.image[i] != b1.image[i]) { if (! k++) at = i; } other << " image (" << k << " bytes from " << juce::String::toHexString((int) at) << ")"; }
    for (auto& [t, b] : b1.pieces) if (auto it = b0.pieces.find(t); it == b0.pieces.end() || it->second != b) { char c[5] {}; std::memcpy(c, &t, 4); other << " " << c << (it == b0.pieces.end() ? "+" : ""); }
    for (auto& [t, b] : b0.pieces) if (b1.pieces.count(t) == 0) { char c[5] {}; std::memcpy(c, &t, 4); other << " " << c << "-"; }
    std::printf("   %s: %d settings the core's, %d steps back, 0x%x (0x%x with what is in hand); loudest %.2f, %d of %d blocks late, %d files out; not as at the start:%s%s\n", of.toRawUTF8(), seen, back, (unsigned) d, (unsigned) held, (double) h.out.most.load(), h.out.late.load(),
                h.out.blocks.load(), h.taken, other.isEmpty() ? " nothing" : other.toRawUTF8(), fails > f0 ? "  FAILS" : "");
   #if LB_FM1_PRETEND
    if (h.has("fm1")) { M.over = true; if (M.t.joinable()) M.t.join(); }
   #endif
    return 0;
}
static wins::Test tRough { "rough", rough };

// ---- what the first hands left (29 Dec 2026), each made to happen on purpose
struct Taps : juce::Component            // a list's opener that goes away under it
{
    int* n;
    explicit Taps(int* q) : n(q) {}
};
int leftovers(const juce::StringArray&)
{
    Hands h({}, 1, "");
    auto& r = h.r;
    auto& p = r.p;
    auto root = [&] { return h.m(); };
    {   // a branch made when it opens, its opener gone: nothing of it is called
        int made = 0;
        wins::Kept<Taps> t;
        Menu* q = nullptr;
        msg([&] {
            t = std::make_unique<Taps>(&made), t->setBounds(300, 200, 80, 24), root()->addAndMakeVisible(*t);
            MenuAsk a;
            a.items.push_back({ .text = "MORE", .later = [n = t->n] { ++*n; return std::vector<Item> { { .text = "ONE" } }; } });
            q = Menu::open(*t, std::move(a));
            t.reset();
            q->keyPressed(juce::KeyPress(juce::KeyPress::downKey)), q->keyPressed(juce::KeyPress(juce::KeyPress::rightKey));
        });
        r.run(50.0);
        msg([&] { check(made == 0 && Menu::now() == nullptr, "a branch is made for somebody who is gone"); Menu::shut(); });
    }
    {   // a kick pulled out of the window into the DAW, which keeps the button's release: the next click is a click
        r.until(4000.0, [&] { return h.m()->shelf().isShowing(); });
        std::vector<juce::Component*> v;
        Touch* k = nullptr;
        msg([&] { Hands::deep(*h.m(), v); for (auto* q : v) if (auto* t = dynamic_cast<Touch*>(q); t != nullptr && t->cargo && t->isShowing()) { const auto z = t->cargo(); if (z.files) { k = t; break; } } });
        check(k != nullptr, "something can be pulled out of the window");
        if (k != nullptr) {
            const auto c = k->getLocalBounds().toFloat().getCentre();
            int n0 = 0, n1 = 0;
            const auto ev = [&](juce::Point<float> at, bool far) { const auto t = juce::Time::getCurrentTime(); return juce::MouseEvent(juce::Desktop::getInstance().getMainMouseSource(), at, juce::ModifierKeys::leftButtonModifier, 0, 0, 0, 0, 0, k, k, t, c, t, 1, far); };
            msg([&] { k->mouseDown(ev(c, false)); k->mouseDrag(ev(c.translated(0.0f, 8.0f), true)); k->mouseDrag(ev({ c.x, -2000.0f }, true)); });
            r.run(60.0);                  // (no release: the DAW has it)
            msg([&] {
                check(h.taken > 0, "it went out");
                juce::Component::SafePointer<Touch> s(k);
                k->mouseDown(ev(c, false));
                n0 = Carry::now() != nullptr;
                n1 = Carry::drop(ev(c, false));
                if (s != nullptr) k->mouseUp(ev({ -50.0f, -50.0f }, false));
            });
            check(n0 == 0 && n1 == 0, "the click after a file pulled out into the DAW is eaten");
        }
    }
    {   // PLAY on a chain, and the window shut at once: PLAY isn't left down (left down, it eats the next one)
        msg([&] { auto& q = h.m()->patterns(); q.link(0, 0), q.link(1, 1); });
        r.run(200.0);
        for (int before = 0; before < 2; ++before) {
            if (! before) msg([&] { h.m()->patterns().playChain(); });
            else { msg([&] { h.e->before(true); }); r.run(300.0); msg([&] { if (auto* o = h.e->old()) o->tap(LB_PLAY); else check(false, "the window of before"); }); }
            r.block();
            h.shut();
            r.run(500.0);
            const bool on = h.playing();
            check(on, "it plays, its window shut");
            msg([&] { p.send(P::CmdButton, LB_PLAY, 1), p.send(P::CmdButton, LB_PLAY, 0); });
            r.run(500.0);
            check(! h.playing(), juce::String(before ? "the window of before" : "a chain") + ": PLAY stayed down when the window was shut");
            h.still();
            kept().setValue("oneBefore", false), kept().setValue("oneClear", false);
            h.open(), r.run(400.0);
        }
    }
    {   // the window of before, and back: it isn't a dead one
        msg([&] { h.e->before(true); }), r.run(200.0), msg([&] { h.e->before(false); });
        juce::StringArray wrong;
        int n = 0;
        r.until(3000.0, [&] { wrong.clear(); n = h.truth(wrong); return n >= 10 && wrong.isEmpty(); });
        check(n >= 10 && wrong.isEmpty(), "back from the window of before, the window says nothing (" + juce::String(n) + " settings) " + wrong.joinIntoString("; "));
    }
    {   // the window shut on every handle in turn, pulled: no hand is left on a setting (else UNDO waits for it for ever: all that follows is one step)
        int n = 0;
        juce::StringArray bad;
        for (int alt = 0; alt < 2; ++alt) for (const auto* page : { "", "EQ/PRE EQ" }) for (int i = 0, all = 1; i < all; ++i) {
            msg([&] { h.e->setSize(1600, 1000); h.m()->take({ Hand::Kick, 0, 0, page }); });
            r.run(150.0);
            std::vector<juce::Component*> v;
            std::vector<Handle*> k;
            msg([&] { Hands::deep(*h.m(), v); for (auto* q : v) if (auto* t = dynamic_cast<Handle*>(q); t != nullptr && t->isShowing() && (page[0] == 0 || t->getParentComponent()->getName() == "eq")) k.push_back(t); });
            all = juce::jmin(3, (int) k.size());
            if (i >= all) break;
            const auto name = k[(size_t) i]->part + " " + k[(size_t) i]->v->name();
            juce::Point<float> at;
            msg([&] { auto* q = k[(size_t) i]; at = q->where ? q->where() - q->getPosition().toFloat() : q->getLocalBounds().toFloat().getCentre(); });
            r.down(*k[(size_t) i], at, alt ? juce::ModifierKeys::altModifier : 0), r.drag(*k[(size_t) i], at + juce::Point<float>(20.0f, -20.0f), 4);
            n += p.handsOn != 0;
            if (h.say) std::printf("   %s%s: %d\n", name.toRawUTF8(), alt ? ", ALT" : "", p.handsOn.load());
            h.shut(), r.up(), r.run(20.0);
            if (p.handsOn != 0) { bad.add(name); p.handsOn = 0; }
            h.open(), r.run(250.0);
        }
        check(n > 4, "handles are pulled (" + juce::String(n) + ")");
        check(bad.isEmpty(), "a hand is left on a setting, its window shut: " + bad.joinIntoString(", "));
    }
    {   // the window of before: a knob taken before it has its name, let go after; a knob taken and the window shut. No hand is left, and none goes missing
        juce::StringArray bad;
        int n = 0;
        for (int i = 0; i < 8; ++i) {
            msg([&] { h.e->before(true); if (auto* o = h.e->old()) o->setXMode(true); });
            if (i & 1) r.run(900.0);
            std::vector<juce::Component*> v, k;
            msg([&] { if (auto* o = h.e->old()) Hands::deep(*o, v); for (auto* q : v) if (juce::String(typeid(*q).name()).contains("Knob") && q->isShowing()) k.push_back(q); });
            if (k.empty()) { bad.add("no knob"); break; }
            auto* q = k[(size_t) (i / 2) % k.size()];
            r.down(*q, q->getLocalBounds().toFloat().getCentre()), r.drag(*q, q->getLocalBounds().toFloat().getCentre().translated(0.0f, -10.0f), 2);
            if ((i & 3) == 3) h.shut(), ++n;
            else r.run(900.0);
            r.up(), r.run(50.0);
            if (p.handsOn != 0) bad.add(juce::String(i) + ": " + juce::String(p.handsOn.load())), p.handsOn = 0;
            if (h.e == nullptr) { kept().setValue("oneBefore", false), kept().setValue("oneClear", false); h.open(), r.run(300.0); } else msg([&] { h.e->before(false); }), r.run(100.0);
        }
        check(bad.isEmpty(), "the window of before: hands left, or missing: " + bad.joinIntoString(", "));
    }
    {   // a sound file shown before it is a break, and the window shut: its sound isn't kept (nobody can come back to it)
        msg([&] { h.m()->filesDropped({ h.files[h.files.size() - 2] }, 600, 300); });
        r.run(800.0);
        const auto held = [&] { int n = 0; for (int id = 1; id < 40; ++id) { uint32_t s = 0; OwnBreaks::Draft d; n += p.ownBreaks->draftIfNew(id, s, d); } return n; };
        const int a = held();
        h.shut(), r.run(100.0);
        check(a == 1 && held() == 0, "a file dropped in is kept by a window that is shut: " + juce::String(a) + ", " + juce::String(held()));
        h.open(), r.run(400.0);
    }
    {   // the box that asks where a file goes, open from the FM-1's page, and the window shut under it: nothing falls (the mouse came back in a window half gone)
        for (int i = 0; i < 2; ++i) {
            msg([&] { h.m()->take({ Hand::Fm1 }); h.m()->fm1().show(Fm1Panel::Machine); });
            r.run(600.0);
            auto* k = h.m()->fm1().named("SAVE A BACKUP ..");
            check(k != nullptr, "the FM-1's page saves a backup");
            if (k == nullptr) break;
            r.click(*k), r.run(500.0);
            check(juce::ModalComponentManager::getInstance()->getNumModalComponents() > 0, "it asks where");
            r.move(h.m()->fm1(), { 5.0f, 5.0f });
            if (i) h.shut(), r.run(60.0), h.open(); else msg([&] { h.e->before(true); }), r.run(200.0), msg([&] { h.e->before(false); });
            r.run(400.0);
        }
    }
    // eight patterns in sight, their last page: P64 the last one read (heard where the reads are watched)
    msg([&] {
        h.e->setSize(800, 640);
        auto* pg = dynamic_cast<Control*>(h.m()->patterns().named("PATTERNS IN SIGHT"));
        check(pg != nullptr, "the patterns' pages");
        if (pg == nullptr) return;
        pg->v->set(7);
        check(h.m()->patterns().inSight() == 8 && pg->v->text() == "57-64", "eight in sight: " + pg->v->text());
        pg->v->set(0), h.e->setSize(1200, 750);
    });
    // the FM-1 as the controller, none there: its ports are looked for, by the thread JUCE's list of them belongs to (heard where JUCE's assertions are on)
    msg([&] { r.p.setController(true); }), r.run(1500.0), msg([&] { r.p.setController(false); });
    {   // the white keys asked for KICK KEYS while the machine is taken elsewhere each time: it gives up, and says so
        juce::String said;
        msg([&] { WhiteJob::of(h.m()->ctx().x)->go(WhiteJob::KickKeys); });
        r.until(20000.0, [&] { p.send(P::CmdButton, LB_LFO, 1), p.send(P::CmdButton, LB_LFO, 0); said = h.m()->help().message(); return said.contains("KICK KEYS: TRY AGAIN"); });
        check(said.contains("KICK KEYS: TRY AGAIN"), "the white keys give up without a word");
    }
    {   // a kick taken from the library: its name with it at once, and for good
        const auto l = p.library->list();
        std::vector<const LibEntry*> v;
        for (auto& e : l->all) if (e->kind == LibSound::Kick && e->block != nullptr && e->name.isNotEmpty()) v.push_back(e.get());
        check(v.size() > 1, "the library has kicks");
        int wrong = 0;
        juce::String as;
        for (int i = 0; i < 40 && v.size() > 1; ++i) {
            const auto* e = v[(size_t) i % v.size()];
            msg([&] { p.library->look(); });
            r.run(1.0 + 7.0 * (i % 9));
            msg([&] { p.library->take(p.library->sound(*e), 5); });
            const double t = wins::nowMs();
            while (wins::nowMs() - t < 150.0) { r.run(6.0); if (const auto n = p.library->nameOf(LibSound::Kick, 5); n != e->name) { ++wrong, as = e->name + " is called \"" + n + "\""; break; } }
        }
        check(wrong == 0, juce::String(wrong) + " kicks of 40 taken without their name for a moment: " + as);
    }
    return 0;
}
static wins::Test tLeft { "leftovers", leftovers };

// a hand that begins in the moment UNDO, A | B work: what it does is in a step all the same (29 Dec 2026)
int between(const juce::StringArray& a)
{
    const int n = a.size() > 1 ? a[1].getIntValue() : 14;
    Hands h({}, 9, "aside");
    auto& r = h.r;
    auto& p = r.p;
    h.shut();
    juce::Random rnd(4);
    const auto steps = [&] { int k = 0; msg([&] { k = p.histNames(true, 1000).size(); }); return k; };
    int lost = 0, was = steps();
    for (int i = 0; i < n; ++i) {
        msg([&] { p.history(P::HistCopy); });   // (it says nothing in the list, and cuts the hand's gesture as UNDO does)
        const double t = wins::nowMs() + rnd.nextFloat() * 9.0;
        while (wins::nowMs() < t) {}
        p.xPut({ 1, 76, 0, 0 }, 0, i & 1 ? 0.2f : 0.7f, {});
        if (! r.until(1500.0, [&] { return steps() > was; })) ++lost;
        was = steps();
    }
    check(lost == 0, juce::String(lost) + " turns of " + juce::String(n) + ", made while A | B worked, are in no step");
    // the same with UNDO itself: the hand's step, if it has one, begins where UNDO had put things, never where they were before
    const auto undo = [&] { msg([&] { p.history(P::HistUndo); }); };
    const auto s0 = [&] { r.run(700.0); was = steps(); return h.state(); }();
    int wrong = 0;
    for (int i = 0; i < n; ++i) {
        p.xPut({ 1, 76, 0, 0 }, 0, i & 1 ? 0.5f : 0.9f, {});
        r.until(1500.0, [&] { return steps() > was; });
        undo();
        const double t = wins::nowMs() + rnd.nextFloat() * 9.0;
        while (wins::nowMs() < t) {}
        p.xPut({ 1, 76, 0, 0 }, 1, i & 1 ? 0.3f : 0.8f, {});
        r.run(900.0);
        for (int k = steps(); k > was; --k) undo(), r.run(120.0);
        const auto s1 = h.state();
        uint32_t d = 0;
        msg([&] { p.silent(false, [&](Core& k) { d = k.stateDiff(s0.data(), s1.data()); }); });
        if (d != 0 || steps() != was) { ++wrong; msg([&] { p.silent(false, [&](Core&) {}); }); if (h.say) std::printf("   %d: 0x%x, %d steps for %d\n", i, (int) d, steps(), was); break; }
    }
    check(wrong == 0, "a hand that begins while UNDO works: its step isn't what it did");
    return 0;
}
static wins::Test tBetween { "between", between };

// a break taken and another pattern gone to in one go, so that it is in no step: when UNDO brings that break back later it is no step of its own, and REDO keeps its list (29 Dec 2026)
int asked(const juce::StringArray&)
{
    Hands h({}, 9, "");
    auto& r = h.r;
    auto& p = r.p;
    const auto names = [&](bool undo) { juce::StringArray s; msg([&] { s = p.histNames(undo, 100); }); return s; };
    const auto brk = [&](int b) { msg([&] { p.breakGo(b); }); };
    const auto pat = [&](int k) { msg([&] { h.m()->patterns().go(k); }); };
    const auto hist = [&](P::Hist k) { msg([&] { p.history(k); }), r.run(700.0); };
    const auto knob = [&](float v) { p.xPut({ 1, 76, 0, 0 }, 0, v, {}), r.run(700.0); };
    brk(2), r.run(700.0), brk(0), r.run(700.0), knob(0.7f);
    check(names(true).size() == 3, "two breaks and a knob are three steps: " + names(true).joinIntoString(", "));
    brk(2), pat(1), r.run(700.0), pat(0), r.run(700.0);
    hist(P::HistUndo), hist(P::HistUndo), hist(P::HistRedo), knob(0.4f), hist(P::HistUndo), hist(P::HistUndo), r.run(1000.0);
    check(names(true).size() == 1 && names(false).size() == 2, "a break that UNDO brings back is a step of its own: UNDO " + names(true).joinIntoString(", ") + "; REDO " + names(false).joinIntoString(", "));
    return 0;
}
static wins::Test tAsked { "asked", asked };

// a kick, a break, a BRK SEQ made a pattern's own, UNDO: all is as it was, stopped or playing (29 Dec 2026)
int ownUndo(const juce::StringArray&)
{
    Hands h({}, 9, "");
    auto& r = h.r;
    auto& p = r.p;
    h.key(juce::KeyPress(juce::KeyPress::spaceKey, {}, ' ')), r.run(700.0), h.still();
    juce::StringArray bad;
    const std::vector<int> kicks { 8 }, breaks { 2 }, seqs { 4, 45 };
    for (int on = 0; on < 2; ++on) for (int pat = 0; pat < 2; ++pat) for (int what = 0; what < 3; ++what) for (int m : what == 0 ? kicks : what == 1 ? breaks : seqs) {
        if (on && (pat || what != 1)) continue;   // (a break alone comes later, at the loop's end)
        const auto s0 = h.state();
        int n0 = 0, n = 0;
        msg([&] { n0 = p.histNames(true, 1000).size(); });
        if (on) h.key(juce::KeyPress(juce::KeyPress::spaceKey, {}, ' ')), r.run(300.0);
        msg([&] { h.m()->patterns().own(pat, what, 1 + m); });
        r.run(700.0 + 1500.0 * on);
        const auto t = h.state();
        msg([&] { n = p.histNames(true, 1000).size(); });
        for (int k = n0; k < n; ++k) msg([&] { p.history(P::HistUndo); }), r.run(300.0 + 2900.0 * on);
        const auto s1 = h.state();
        if (on) h.still();
        uint32_t d = 0, e = 0;
        msg([&] { p.silent(false, [&](Core& k) { e = k.stateDiff(s0.data(), t.data()), d = k.stateDiff(s0.data(), s1.data()); }); });
        if (d) bad.add(juce::String(on ? "playing, P" : "stopped, P") + juce::String(pat + 1) + " " + juce::String(what) + "/" + juce::String(m) + ": 0x" + juce::String::toHexString((int) d) + " (it was 0x" + juce::String::toHexString((int) e) + ", " + juce::String(n - n0) + " steps)");
    }
    check(bad.isEmpty(), "UNDO of a pattern's own kick, break or BRK SEQ isn't what was: " + bad.joinIntoString("; "));
    return 0;
}
static wins::Test tOwnUndo { "ownundo", ownUndo };

// ---- what a program holds: its memory (kB), its files, its threads (Linux only: -1 elsewhere)
struct Has { double kb = -1.0; int files = -1, threads = -1; };
int inside(const char* d) { int n = 0; for (const auto& i : juce::RangedDirectoryIterator(juce::File(d), false, "*", juce::File::findFilesAndDirectories)) { juce::ignoreUnused(i); ++n; } return n; }
Has has()
{
    Has h;
   #if JUCE_LINUX
    malloc_trim(0);
    const auto t = juce::StringArray::fromTokens(juce::File("/proc/self/statm").loadFileAsString(), " ", "");
    h.kb = t[1].getDoubleValue() * 4.0, h.files = inside("/proc/self/fd"), h.threads = inside("/proc/self/task");
   #endif
    return h;
}
// the window opened and shut N times, in the middle of something each time
int rounds(const juce::StringArray& a)
{
    const int n = a.size() > 1 ? a[1].getIntValue() : 30;
    Hands h({}, 5, "");
    auto& r = h.r;
   #if LB_FM1_PRETEND
    juce::MemoryBlock plain;
    juce::String rep;
    msg([&] { r.p.setController(false); r.p.link.use(std::make_unique<Wire>()); r.p.exportFm1(plain, rep); });
    fp_new(), fp_save(static_cast<const uint8_t*>(plain.getData()), (uint32_t) plain.getSize());
    M.over = false, M.press = 1, M.t = std::thread(machine), M.plugged = true;
   #endif
    Has h0, h1;
    double slow = 0.0;
    for (int i = 0; i < n; ++i) {
        if (i == n / 2) h0 = has();
        juce::String on;
        switch (i % 7) {
            case 0: r.down(*h.e, h.anywhere(on)), r.drag(*h.e, { 700.0f, 300.0f }, 8); break;
            case 1: msg([&] { h.m()->menu(); }); r.run(30.0); break;
            case 2: msg([&] { r.p.desk.read(); }); r.run(100.0 + 37.0 * (i % 5)); break;
            case 3: msg([&] { h.m()->filesDropped(juce::StringArray(h.files[h.files.size() - 2]), 300, 300); }); r.run(5.0 * (i % 9)); break;
            case 4: { Touch* k = nullptr; msg([&] { std::vector<juce::Component*> v; Hands::deep(h.m()->shelf(), v); for (auto* q : v) if (auto* t = dynamic_cast<Touch*>(q); t != nullptr && t->cargo && t->isShowing()) { k = t; break; } });
                      if (k != nullptr) r.down(*k, { 4.0f, 4.0f }), r.drag(*k, { 90.0f, 120.0f }, 8); break; }
            case 5: r.key(juce::KeyPress(juce::KeyPress::spaceKey, {}, ' ')); msg([&] { h.m()->ask(h.m()->patterns(), "SURE?", "Something.", { "YES", "NO" }, [](int) {}); }); break;
            default: for (auto k : { Hand::Library, Hand::Fm1, Hand::Keys }) { msg([&] { h.m()->take({ k, 1 }); }); r.run(20.0); } break;
        }
        const double t = wins::nowMs();
        h.shut();
        slow = juce::jmax(slow, wins::nowMs() - t);
        r.up();
        r.run(40.0);
        msg([&] { check(Menu::now() == nullptr && Ask::now() == nullptr && Carry::now() == nullptr && r.p.handsOn == 0, "round " + juce::String(i) + ": something of the window is left after it"); });
        h.open(), r.run(150.0);
    }
    r.until(60000.0, [&] { return ! r.p.desk.busy(); });
    h1 = has();
    std::printf("   %d times, the slowest shut %.0f ms; from the middle on: %+.0f kB, %+d files, %+d threads\n", n, slow, h1.kb - h0.kb, h1.files - h0.files, h1.threads - h0.threads);
    check(h1.files <= h0.files + 2 && h1.threads <= h0.threads + 2, "files or threads kept by a window that is shut");
    if (n >= 100) check(h1.kb - h0.kb < 200.0 * n, "memory kept by the windows shut");
    h.still();
   #if LB_FM1_PRETEND
    M.over = true;
    if (M.t.joinable()) M.t.join();
   #endif
    return 0;
}
// the plugin made, given a project, and gone at every moment of its loading, its window with it or not
int births(const juce::StringArray& a)
{
    const int n = a.size() > 1 ? a[1].getIntValue() : 12;
    Hands h({}, 5, "");
    juce::MemoryBlock pro;
    msg([&] { h.r.p.getStateInformation(pro); });
    Has h0, h1;
    double slow = 0.0;
    int at = 0;
    juce::AudioBuffer<float> b;
    juce::MidiBuffer m;
    for (int i = 0; i < n; ++i) {
        if (i == n / 2) h0 = has();
        std::unique_ptr<P> p;
        std::unique_ptr<juce::AudioProcessorEditor> e;
        const int wait = i * i * 7 % 4001 / (i % 3 + 1);
        msg([&] {
            p = std::make_unique<P>();
            if (i % 3) p->setStateInformation(pro.getData(), (int) pro.getSize());
            p->setRateAndBufferSizeDetails(48000.0, 512), p->prepareToPlay(48000.0, 512);
            b.setSize(juce::jmax(2, p->getTotalNumOutputChannels()), 512);
            if (i % 2) { e.reset(p->createEditor()); e->addToDesktop(0), e->setVisible(true); }
        });
        for (const double t = wins::nowMs(); wins::nowMs() - t < wait;) { b.clear(); p->processBlock(b, m); juce::Thread::sleep(4); }
        if (i % 5 == 4) msg([&] { p->setStateInformation(pro.getData(), (int) pro.getSize()); });
        if (i % 4 == 3) msg([&] { if (! h.files.isEmpty()) p->ownBreaks->drop(juce::File(h.files[h.files.size() - 2])); });
        const double t = wins::nowMs();
        msg([&] { e.reset(); p->releaseResources(); p.reset(); });
        if (const double d = wins::nowMs() - t; d > slow) slow = d, at = wait;
        h.r.run(10.0);
    }
    h1 = has();
    std::printf("   %d plugins, the slowest to go %.0f ms (after %d ms of life); from the middle on: %+.0f kB, %+d files, %+d threads\n", n, slow, at, h1.kb - h0.kb, h1.files - h0.files, h1.threads - h0.threads);
    check(slow < 3500.0, "a plugin takes " + juce::String(slow, 0) + " ms to go");
    check(h1.files <= h0.files + 2 && h1.threads <= h0.threads, "files or threads kept by a plugin that is gone");
    check(h1.kb - h0.kb < 1500.0 * (n - n / 2), "memory kept by the plugins that are gone: " + juce::String(h1.kb - h0.kb, 0) + " kB for " + juce::String(n - n / 2));
    return 0;
}
// six plugins with their windows, one shut and gone while the others play
int six(const juce::StringArray&)
{
    Hands h({}, 5, "");
    struct One { std::unique_ptr<P> p; wins::Kept<win::Editor> e; float top = 0.0f; };
    std::vector<One> v(5);
    msg([&] { for (auto& o : v) { o.p = std::make_unique<P>(); o.p->setRateAndBufferSizeDetails(44100.0, 256); o.p->prepareToPlay(44100.0, 256); o.e.reset(dynamic_cast<win::Editor*>(o.p->createEditor())); o.e->addToDesktop(0), o.e->setVisible(true); } });
    juce::AudioBuffer<float> b(juce::jmax(2, v[0].p->getTotalNumOutputChannels()), 256);
    juce::MidiBuffer m;
    const auto beside = [&] { for (auto& o : v) if (o.p != nullptr) { b.clear(); o.p->processBlock(b, m); o.top = juce::jmax(o.top, b.getMagnitude(0, 256)); } };
    h.r.ear = [&](juce::AudioBuffer<float>& q, juce::MidiBuffer& z, bool after) { h.out(q, z, after); if (after) beside(); };
    h.r.run(1500.0);
    for (auto& o : v) msg([&] { press(*o.p, LB_PLAY); });
    msg([&] { press(h.r.p, LB_PLAY); });
    h.r.run(1500.0);
    for (auto& o : v) check(o.top > 0.05f, "each of the six plays");
    msg([&] { v[2].e->main()->menu(); });
    h.r.run(60.0);
    msg([&] { v[2].e.reset(), v[2].p.reset(); });
    msg([&] { v[4].e.reset(); v[0].e->setSize(900, 600); });
    for (auto& o : v) o.top = 0.0f;
    h.out.bad = 0;
    // (a turn in one is nobody else's)
    juce::MemoryBlock t0, t1, t2;
    msg([&] { t0 = v[1].p->kickRead(nullptr, 0), t2 = v[0].p->kickRead(nullptr, 7); v[0].p->hand("KICK 1", [&](Core& k) { return k.kickPut(0, static_cast<const uint8_t*>(t2.getData())) != 0; }); });
    h.r.run(1500.0);
    msg([&] { t1 = v[1].p->kickRead(nullptr, 0), t2 = v[0].p->kickRead(nullptr, 0); });
    for (int i : { 0, 1, 3, 4 }) check(v[(size_t) i].top > 0.05f, "the others go on when one is gone");
    check(h.out.bad == 0 && t1 == t0 && t2 != t0, "a kick put in one plugin is nobody else's");
    msg([&] { for (auto& o : v) o.e.reset(), o.p.reset(); });
    h.r.ear = {};
    return 0;
}
// VOLUME moved while it plays: no step in the sound (it went from one block to the next at once, a click at each move)
int volume(const juce::StringArray&)
{
    Rig r;
    std::vector<float> heard;
    r.ear = [&](juce::AudioBuffer<float>& b, juce::MidiBuffer&, bool after) { if (after) heard.insert(heard.end(), b.getReadPointer(0), b.getReadPointer(0) + b.getNumSamples()); };
    auto to = [&](float v) { msg([&] { r.p.params.getParameter("volume")->setValueNotifyingHost(v); }); };
    to(1.0f), r.run(100.0);
    msg([&] { press(r.p, LB_PLAY); });
    r.run(600.0);
    int cut = 0, loud = 0;
    for (int i = 0; i < 40; ++i) {
        to(1.0f), r.run(30.0);
        heard.clear();
        r.block(), to(0.0f), r.block(), r.block(), r.block();
        float last = 0.0f, next = 0.0f, after = 0.0f;
        for (int k = 0; k < 40; ++k) last = juce::jmax(last, std::abs(heard[(size_t) (255 - k)])), next = juce::jmax(next, std::abs(heard[(size_t) (256 + k)]));
        for (size_t k = 768; k < 1024; ++k) after = juce::jmax(after, std::abs(heard[k]));
        if (last < 0.05f) continue;
        ++loud, cut += next < last * 0.1f;
        check(after <= 0.0f, "VOLUME at 0: nothing is heard a moment later");
    }
    check(loud > 10 && cut * 5 < loud, "VOLUME moved cuts the sound in one step: " + juce::String(cut) + " times of " + juce::String(loud));
    r.ear = {};
    return 0;
}
// a disk that takes no more, a folder that can't be: said, and nothing good written over
int nodisk(const juce::StringArray&)
{
    Hands h({}, 5, "");
    auto& r = h.r;
    auto& p = r.p;
    juce::MemoryBlock bak, kick;
    juce::String rep;
    msg([&] { p.exportFm1(bak, rep); kick = p.kickRead(nullptr, 3); });
    LibSound s;
    s.kind = LibSound::Kick, s.name = "ROUGH", s.block = kick;
    auto kept = [&](const juce::String& name) { std::atomic<int> said { -1 }; auto q = s; q.name = name; msg([&] { p.library->keep(q, {}, [&](bool ok, const juce::String&) { said = ok; }); }); r.until(8000.0, [&] { return said >= 0; }); return said.load(); };
    auto broke = [&] { std::atomic<int> said { -1 }; int id = 0; uint32_t n = 0; OwnBreaks::Draft d; msg([&] { id = p.ownBreaks->drop(juce::File(h.files[h.files.size() - 2])); });
                       r.until(20000.0, [&] { p.ownBreaks->draftIfNew(id, n, d); return d.state != OwnBreaks::Draft::Reading; });
                       juce::String w; msg([&] { p.ownBreaks->add(id, [&](bool, int, const juce::String& t) { w = t; said = 1; }); }); r.until(20000.0, [&] { return said >= 0; }); return w; };
    {   // the settings' folder can't be: a file is in its place
        const auto file = h.home.getChildFile("a file");
        file.replaceWithText("x");
        const auto keep = Fm1Desk::homeAt;
        msg([&] { Fm1Desk::homeAt = file.getChildFile("LOAF BREAKER"); });
        check(! Fm1Desk::keep(bak), "no copy of the FM-1's could be written, and it is known");
        check(kept("NOWHERE") == 0, "a kick kept nowhere is said");
        const auto w = broke();
        check(w.contains("could not"), "a break whose file has no place: said (" + w + ")");
        h.shut(), h.open(), r.run(500.0);
        msg([&] { h.m()->take({ Hand::Library }); }), r.run(400.0);
        msg([&] { Fm1Desk::homeAt = keep; });
    }
    {   // the system refuses a copy of the engine, then takes the next
        juce::String no, never;
        bool in = false, out = true;
        msg([&] { Core k; Core::refuse = 3; in = k.load(no) && k.loaded() && k.abi() == LB_ABI; });
        msg([&] { Core k; Core::refuse = 4; out = k.load(never); });
        check(in && no.isEmpty() && Core::refuse == 0, "a copy refused three times: the fourth is good (" + no + ")");
        check(! out && never.contains("cannot load"), "refused four times: it is said (" + never + ")");
    }
   #if JUCE_LINUX
    {   // the disk is full: no file of this program goes past 3000 bytes for a moment
        const auto old = h.home.getChildFile("MINE.lbpreset");
        juce::MemoryBlock pro, was;
        msg([&] { p.getStateInformation(pro); });
        check(written(old, pro) && old.getSize() == (juce::int64) pro.getSize(), "a project is saved");
        rlimit l {}, q {};
        getrlimit(RLIMIT_FSIZE, &l);
        q = l, q.rlim_cur = 3000;
        const auto sig = std::signal(SIGXFSZ, SIG_IGN);
        std::fflush(stdout);
        setrlimit(RLIMIT_FSIZE, &q);
        const bool a = written(old, pro), b = Fm1Desk::keep(bak), c = copied(old, old.getSiblingFile("COPY.lbpreset"));
        const auto w = broke();
        std::unique_ptr<P> two;
        juce::String no;
        msg([&] { two = std::make_unique<P>(); two->prepareToPlay(44100.0, 256); });
        r.run(400.0);
        msg([&] { no = two->coreError(); two.reset(); });
        setrlimit(RLIMIT_FSIZE, &l);
        std::signal(SIGXFSZ, sig);
        old.loadFileAsData(was);
        check(! a && was == pro, "a full disk: the project saved before is gone, " + juce::String((int) was.getSize()) + " bytes of " + juce::String((int) pro.getSize()));
        check(! b && Fm1Desk::copies().isEmpty(), "a full disk: a copy of the FM-1 cut short is called good");
        check(! c && ! old.getSiblingFile("COPY.lbpreset").exists(), "a full disk: a file copied short is called good");
        check(w.contains("could not"), "a full disk: a break's file not kept is said (" + w + ")");
        check(no.isNotEmpty(), "a full disk: the engine that couldn't be put in place is said");
        check(kept("AFTER") == 1 && Fm1Desk::keep(bak), "room again: it is written");
        // a window opened while there is no room for the silent core: UNDO comes when there is
        std::unique_ptr<juce::AudioProcessorEditor> win;
        juce::AudioBuffer<float> buf(2, 256);
        juce::MidiBuffer none;
        const auto plays = [&](double ms) { for (const double t = wins::nowMs(); wins::nowMs() - t < ms;) { buf.clear(), two->processBlock(buf, none), r.run(6.0); } };
        int n = 0;
        msg([&] { two = std::make_unique<P>(); two->prepareToPlay(44100.0, 256); });
        plays(300.0);
        std::signal(SIGXFSZ, SIG_IGN), setrlimit(RLIMIT_FSIZE, &q);
        msg([&] { win.reset(two->createEditor()); });
        plays(1500.0);
        setrlimit(RLIMIT_FSIZE, &l), std::signal(SIGXFSZ, sig);
        for (int i = 0; i < 10 && n == 0; ++i) { two->xPut({ 1, 76, 0, 0 }, 0, i & 1 ? 0.2f : 0.7f, {}); plays(1500.0); msg([&] { n = two->histNames(true, 1000).size(); }); }
        check(n > 0, "a disk full for a moment when the window opens: no UNDO for good");
        msg([&] { win.reset(), two.reset(); });
    }
   #endif
    return 0;
}
static wins::Test tRounds { "rounds", rounds };
static wins::Test tBirths { "births", births };
static wins::Test tSix { "six", six };
static wins::Test tVolume { "volume", volume };
static wins::Test tNoDisk { "nodisk", nodisk };
}
