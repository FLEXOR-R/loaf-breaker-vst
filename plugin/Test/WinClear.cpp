// The clear window (2 Jan 2027), as a DAW opens it: a real mouse, a real keyboard in it.
//   clear       its screens and its panels, a PNG each at two sizes; no text cut, nothing over another
//   clearkick   KICK: every button, every panel, every setting turned is what the core has
#include "Win.h"
#include "Fm1Machine.h"
#include "../Source/win/Ask.h"
#include "../Source/win/Clear.h"
#include "../Source/win/ClearKick.h"
#include "../Source/win/Editor.h"
#include "../Source/win/Help.h"
#include "../Source/win/MainMenu.h"
#include "../Source/win/Patterns.h"

using namespace win;
using namespace wins;
namespace
{
juce::PropertiesFile& kept() { return *ui::settings().getUserSettings(); }
struct Home
{
    juce::File was = Fm1Desk::homeAt, dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("lbwin-clear-" + juce::Uuid().toString());
    Home() { dir.createDirectory(); Fm1Desk::homeAt = dir; }
    ~Home() { dir.deleteRecursively(); Fm1Desk::homeAt = was; }
};
struct Plain
{
    Home home;
    Rig r;
    wins::Kept<win::Editor> e;
    juce::File to;
    explicit Plain(const juce::StringArray& a, int w = 1000, int h = 650, const juce::MemoryBlock* project = nullptr) : r(a.isEmpty() ? juce::File() : juce::File(a[0]), project)
    {
        msg([&] {
            auto& s = kept();
            s.setValue("oneBefore", false), s.setValue("oneClear", true), s.setValue("helloSeen", true), s.setValue("importAsked", true), s.setValue("oneW", w), s.setValue("oneH", h);
            for (auto* n : { "clearNext", "clearRuler", "clearShows", "clearOrder" }) s.removeValue(n);
            zoom::set(0);
        });
        open();
        size(w, h);
    }
    ~Plain() { shut(); msg([] { kept().setValue("oneClear", false); }); }
    void open()
    {
        msg([&] { e.reset(dynamic_cast<win::Editor*>(r.p.createEditor())); e->addToDesktop(ALONE); e->setTopLeftPosition(0, 0); e->setVisible(true); });
        r.drive(e.get());
        r.run(500.0);
    }
    void shut() { r.drive(nullptr); msg([&] { e.reset(); }); }
    void size(int w, int h) { msg([&] { e->setSize(w, h); }); r.run(250.0); }
    clear::Window& w() { return *e->clear(); }
    clear::KickScreen& k() { return static_cast<clear::KickScreen&>(w().screen(clear::Window::Kick)); }
    juce::Component* at(const juce::String& n) { juce::Component* q = nullptr; msg([&] { q = w().named(n); if (q == nullptr) q = w().screen(w().task()).named(n); }); check(q != nullptr, "no " + n); return q; }
    void click(const juce::String& n) { if (auto* q = at(n)) click(q); }
    void click(juce::Component* q) { check(q != nullptr && q->isShowing(), "something to click that isn't there"); if (q == nullptr) return; r.click(*q); r.run(150.0); }
    void wait(double ms = 400.0) { r.run(ms); }
    void picture(const juce::String& n) { wait(500.0); r.png(n); }
};
int pictures(const juce::StringArray& a)
{
    for (int s = 0; s < 2; ++s) {
        Plain q(a, s == 0 ? 1000 : 1600, s == 0 ? 650 : 1000);
        const juce::String n = s == 0 ? "-1000" : "-1600";
        msg([&] { q.w().take({ Hand::Kick, 3, 0, {} }); });
        q.wait(1500.0);
        q.picture("kick" + n);
        msg([&] { q.k().open(clear::KickScreen::Made); });
        q.wait(2500.0);
        q.picture("made" + n);
        msg([&] { q.k().open(clear::KickScreen::Seen); });
        q.picture("seen" + n);
        msg([&] { q.k().open(clear::KickScreen::Twenty); });
        q.wait(1500.0);
        q.picture("twenty" + n);
    }
    return 0;
}
// ALL ITS SETTINGS: each tab, then each piece put in, its page, taken out
int settings(const juce::StringArray& a)
{
    const bool big = juce::SystemStats::getEnvironmentVariable("BIG", "1") != "0";
    Plain q(a, big ? 1600 : 1000, big ? 1000 : 650);
    msg([&] { q.w().take({ Hand::Kick, 3, 0, {} }); });
    q.wait(1200.0);
    static const char* const T[] = { "HIT", "PUNCH", "PITCH DROP", "SUB", "TAIL", "DRIVE", "DISTO", "EQ", "FX", "VOLUME", "MORE" };
    const bool tabs = juce::SystemStats::getEnvironmentVariable("ONLY", "") != "pieces", pieces = juce::SystemStats::getEnvironmentVariable("ONLY", "") != "tabs";
    for (int i = 0; tabs && i < 11; ++i) {
        msg([&] { q.k().open(clear::KickScreen::Settings, i); });
        q.wait(300.0);
        q.picture("set-" + juce::String(T[i]).replace(" ", ""));
    }
    const std::pair<int, const char*> P[] = { { 0, "TOK" }, { 1, "GRIT" }, { 3, "RUMBLE" }, { 4, "GATE" }, { 4, "REVERSE BASS" }, { 4, "MOVE" }, { 4, "END" }, { 5, "SCREAM" }, { 5, "LAST CLIP" }, { 5, "HARMONICS" }, { 5, "WRECK" }, { 5, "CLIP" }, { 5, "DIRT OVER TIME" }, { 6, "SHAPE OVER TIME" }, { 10, "ATTACK FROM" }, { 10, "MORPH" } };
    for (auto& [t, n] : P) {
        if (! pieces) break;
        msg([&] { q.k().open(clear::KickScreen::Settings, t); });
        q.wait(200.0);
        juce::Component* b = nullptr;
        msg([&] { b = q.k().panel()->findChildWithID("foot:" + juce::String(n)); });
        if (b != nullptr) q.click(b);
        q.wait(700.0);
        msg([&] { q.k().open(clear::KickScreen::Settings, t, n); });
        q.wait(300.0);
        q.picture("piece-" + juce::String(n).replace(" ", ""));
        msg([&] { b = q.k().panel()->findChildWithID("end:TAKE IT OUT"); });
        if (b != nullptr) q.click(b);
        q.wait(200.0);
    }
    return 0;
}
wins::Test a1("clear", pictures);
wins::Test a2("clearset", settings);
} // namespace
