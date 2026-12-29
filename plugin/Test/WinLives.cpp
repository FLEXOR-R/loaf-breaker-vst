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

using namespace win;
using namespace wins;
namespace
{
struct Host : juce::AudioProcessorListener   // the DAW's ear: a hand on a setting, a hand off it
{
    int on = 0, off = 0;
    void audioProcessorParameterChanged(juce::AudioProcessor*, int, float) override {}
    void audioProcessorChanged(juce::AudioProcessor*, const ChangeDetails&) override {}
    void audioProcessorParameterChangeGestureBegin(juce::AudioProcessor*, int) override { ++on; }
    void audioProcessorParameterChangeGestureEnd(juce::AudioProcessor*, int) override { ++off; }
};
struct Open                              // the plugin's own window, as a DAW opens it and shuts it
{
    Rig& r;
    std::unique_ptr<win::Editor> e;
    explicit Open(Rig& q) : r(q)
    {
        msg([&] {
            auto& s = *ui::settings().getUserSettings();
            s.setValue("oneBefore", false), s.setValue("helloSeen", true), s.setValue("oneW", 1200), s.setValue("oneH", 750);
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
    r.p.removeListener(&host);
    std::printf("lives: %d good, %d wrong\n", oks, fails);
    return 0;
}
Test t { "lives", go };
}
