// What the window leaves behind (29 Dec 2026): shut with a list open, a question asked, a thing in the hand, a knob held; a click that makes its own part again. Nothing
// is used after its end, and the DAW is told that the hand has left. (Read with -fsanitize=address it says the exact line; without, what is left open or not said.)
#include "Win.h"
#include "../Source/PluginEditor.h"
#include "../Source/win/Ask.h"
#include "../Source/win/Carry.h"
#include "../Source/win/Editor.h"
#include "../Source/win/Grid.h"
#include "../Source/win/Patterns.h"
#include "../Source/win/Sheets.h"
#include <map>

using namespace win;
using namespace wins;
namespace
{
struct Host : juce::AudioProcessorListener   // the DAW's ear: a hand on a setting, a hand off it
{
    int on = 0, off = 0, twice = 0;      // (twice: a hand on one that has a hand already, or off one that has none)
    std::map<int, int> hands;
    void audioProcessorParameterChanged(juce::AudioProcessor*, int, float) override {}
    void audioProcessorChanged(juce::AudioProcessor*, const ChangeDetails&) override {}
    void audioProcessorParameterChangeGestureBegin(juce::AudioProcessor*, int i) override { ++on; twice += hands[i]++ != 0; }
    void audioProcessorParameterChangeGestureEnd(juce::AudioProcessor*, int i) override { ++off; twice += hands[i]-- != 1; }
    int held() const { int n = 0; for (auto& h : hands) n += h.second; return n; }
};
struct Open                              // the plugin's own window, as a DAW opens it and shuts it
{
    Rig& r;
    wins::Kept<win::Editor> e;
    explicit Open(Rig& q) : r(q)
    {
        msg([&] {
            auto& s = *ui::settings().getUserSettings();
            s.setValue("oneBefore", false), s.setValue("oneClear", false), s.setValue("helloSeen", true), s.setValue("oneW", 1200), s.setValue("oneH", 750);
            e.reset(dynamic_cast<win::Editor*>(r.p.createEditor()));
            e->addToDesktop(0), e->setTopLeftPosition(0, 0), e->setVisible(true);
        });
        r.drive(e.get());
        r.run(400.0);
    }
    ~Open() { shut(); }
    void shut() { r.drive(nullptr); msg([&] { e.reset(); }); r.run(60.0); }
    Main& m() { return *e->main(); }
};

juce::Component* named(juce::Component& in, const juce::String& n)
{
    if (in.getName() == n) return &in;
    for (auto* k : in.getChildren()) if (auto* q = named(*k, n)) return q;
    return nullptr;
}
int go(const juce::StringArray&)
{
    Rig r;
    Host host;
    r.p.addListener(&host);
    {   // a list open: gone with the window it hangs in, not a moment later
        Open w(r);
        bool there = false;
        msg([&] { w.m().menu(); there = Menu::now() != nullptr; });
        check(there, "the window's menu opens");
        r.run(60.0);
        r.drive(nullptr);
        msg([&] { w.e.reset(); check(Menu::now() == nullptr, "a list is still open once its window is gone"); });
        r.run(80.0);
    }
    {   // .. a question
        Open w(r);
        bool there = false;
        msg([&] { w.m().ask(w.m().patterns(), "SURE?", "Something.", { "YES", "NO" }, [](int) {}); there = Ask::now() != nullptr; });
        check(there, "a question is asked");
        r.run(60.0);
        r.drive(nullptr);
        msg([&] { w.e.reset(); check(Ask::now() == nullptr, "a question is still asked once its window is gone"); });
        r.run(80.0);
    }
    {   // SNARE, HAT, CLAP: the choice that is clicked is made again under the hand
        Open w(r);
        msg([&] { Hand h; h.kind = Hand::Drum, h.n = 1; w.m().take(h); });
        r.run(200.0);
        for (int d : { 1, 2, 0 }) {
            juce::Component* k = nullptr;
            juce::Rectangle<int> at;
            msg([&] { k = w.m().head().part("which"); if (auto* ch = dynamic_cast<Choice*>(k)) at = ch->cell(d); });
            check(k != nullptr && ! at.isEmpty(), "the head has its three drums");
            if (k == nullptr) break;
            r.click(*k, at.toFloat().getCentre());
            r.run(120.0);
            msg([&] { check(w.m().hand().kind == Hand::Drum && w.m().hand().n == d + 1, "a click on a drum's name takes it in hand"); });
        }
        // .. and with the arrows
        msg([&] {
            auto* ch = dynamic_cast<Choice*>(w.m().head().part("which"));
            check(ch != nullptr, "the choice of the drum");
            if (ch == nullptr) return;
            const juce::Component::SafePointer<Choice> still(ch);
            ch->focusGained(juce::Component::focusChangedByTabKey);
            ch->keyPressed(juce::KeyPress(juce::KeyPress::rightKey));
            check(still != nullptr, "the choice is gone while it is still at work");
        });
        r.run(120.0);
        msg([&] { check(w.m().hand().n == 2, "an arrow takes the next drum"); });
    }
    {   // a pattern of the chain in the hand, over the place it comes from, and the window shut
        Open w(r);
        msg([&] { auto& q = w.m().patterns(); q.link(8, 0), q.link(8, 1); });
        juce::Rectangle<int> at;
        r.until(2000.0, [&] { at = w.m().patterns().place(1); return at.getWidth() > 14; });
        check(at.getWidth() > 14, "the chain has its second place");
        const auto from = at.toFloat().getCentre().translated(-4.0f, 0.0f);
        r.down(w.m().patterns(), from), r.drag(w.m().patterns(), from.translated(8.0f, 0.0f), 4);
        msg([&] { check(Carry::now() != nullptr, "the hand has it"); });
        r.drive(nullptr);
        msg([&] { w.e.reset(); check(Carry::now() == nullptr, "nothing is carried once the window is gone"); });
        r.up();
        r.run(60.0);
    }
    for (int shut = 0; shut < 2; ++shut) {   // a knob turned, then held still: one hand for the DAW, until it leaves; .. the DAW shuts the window under it
        Open w(r);
        Control* k = nullptr;
        msg([&] { Hand h; h.kind = Hand::Kick, h.n = 0; w.m().take(h); });
        r.run(900.0);
        r.until(4000.0, [&] { return host.held() == 0; });   // (the kick taken is a hand of its own, for a moment)
        host.on = host.off = host.twice = 0, host.hands.clear();
        msg([&] { k = w.m().sheet().find({ 1, 80, 0, 0 }, 0); });
        check(k != nullptr, "the kick's DRIVE is there");
        if (k == nullptr) break;
        r.until(4000.0, [&] { return k->v->text().isNotEmpty(); });          // (a value that isn't there yet isn't turned)
        const auto p = k->getLocalBounds().toFloat().getCentre();
        r.down(*k, p), r.drag(*k, p.translated(0.0f, -30.0f), 6), r.run(80.0);
        check(host.held() == 1 && host.twice == 0, "the DAW is told of a hand on DRIVE, once: " + juce::String(host.on) + ", " + juce::String(host.twice) + " wrong");
        r.run(900.0);
        check(host.held() == 1 && host.off == 0, "held still, the DAW is told that the hand has left");
        if (shut) { r.drive(nullptr); msg([&] { w.e.reset(); }); }
        r.up();
        r.run(700.0), r.until(4000.0, [&] { return host.held() == 0; });
        check(host.held() == 0 && host.twice == 0, (shut ? "the window gone" : "let go") + juce::String(": a hand still on it for the DAW, ") + juce::String(host.on) + " on, " + juce::String(host.off) + " off");
    }
    {   // the slice in hand heard by a click, and the window shut while it sounds: its key is let go
        Open w(r);
        msg([&] { Hand h; h.kind = Hand::Break; w.m().take(h); });
        r.run(300.0);
        juce::Component* k = nullptr;
        msg([&] { k = named(w.m(), "slice in hand"); });
        check(k != nullptr, "the slice in hand is there");
        if (k != nullptr) {
            msg([&] { r.x.clock(true); });
            r.click(*k);
            check(r.until(2000.0, [&] { return r.x.m.key >= 0; }), "a click plays it");
            check(r.until(2000.0, [&] { return r.x.m.key < 0; }), "its key comes up by itself");
            r.click(*k);
            check(r.until(2000.0, [&] { return r.x.m.key >= 0; }), "a click plays it again");
            r.drive(nullptr);
            msg([&] { w.e.reset(); });
            r.run(100.0);
            wins::Look v(r.x);           // (what the core says, asked for once the window is gone)
            msg([&] { r.x.clock(true), v->show({}, XModel::P::PcModel); });
            r.until(1500.0, [&] { return r.x.m.key < 0; });
            const int off = r.x.m.key;
            check(off < 0, "its key is still down once the window is gone: " + juce::String(off));
        }
    }
    {   // steps drawn, the button still down, and the window shut: that hand is over, the next one is a step of UNDO of its own
        Open w(r);
        juce::Rectangle<int> a, b;
        msg([&] { a = w.m().grid().cell(1, 1), b = w.m().grid().cell(1, 3); });
        r.down(w.m().grid(), a.toFloat().getCentre()), r.drag(w.m().grid(), b.toFloat().getCentre(), 4);
        const int on = r.p.handsOn.load();
        r.drive(nullptr);
        msg([&] { w.e.reset(); });
        r.up();
        r.run(60.0);
        check(on == 1, "a hand draws steps: " + juce::String(on));
        check(r.p.handsOn.load() == 0, "a hand still draws, its window gone: " + juce::String(r.p.handsOn.load()));
    }
    r.p.removeListener(&host);
    std::printf("lives: %d good, %d wrong\n", oks, fails);
    return 0;
}
Test t { "lives", go };
}
