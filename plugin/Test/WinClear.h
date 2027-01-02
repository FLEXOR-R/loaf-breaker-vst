// What the clear window's checks share (2 Jan 2027): a plugin, its editor as a DAW opens it, a real mouse and keyboard in it, a home of its own for the files.
#pragma once
#include "Win.h"
#include "Fm1Machine.h"
#include "../Source/win/Ask.h"
#include "../Source/win/Clear.h"
#include "../Source/win/ClearKick.h"
#include "../Source/win/ClearPattern.h"
#include "../Source/win/Editor.h"
#include "../Source/win/Help.h"
#include "../Source/win/MainMenu.h"
#include "../Source/win/Patterns.h"


namespace wins::cl
{
using namespace win;
inline juce::PropertiesFile& kept() { return *ui::settings().getUserSettings(); }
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
using PS = clear::PatternScreen;
using KS = clear::KickScreen;
inline PS& pat(Plain& q) { return static_cast<PS&>(q.w().screen(clear::Window::Pattern)); }
void drawn(Plain& q);                    // (WinClear.cpp) P1 as the drawings have it, P2 and P3 after it, a chain of them
}
