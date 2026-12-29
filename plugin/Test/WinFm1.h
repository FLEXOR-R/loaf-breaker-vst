// What the tests of the FM-1's page share (WinFm1.cpp, WinLink.cpp): the page and its sign in a window, the hands on them, the pretended FM-1 at the other end (Fm1Machine.h)
#pragma once
#include "Win.h"
#include "Fm1Machine.h"
#include "../Source/win/Fm1Panel.h"

namespace
{
using namespace win;
using wins::Rig;
using P = LoafBreakerProcessor;
using wins::check;
using wins::same;
using wins::msg;
using Desk = Fm1Desk;
using At = Fm1State::At;

struct Both : juce::Component            // the sign over the page
{
    juce::Component *sign = nullptr, *page = nullptr;
    int signWidth = 218;
    void resized() override { sign->setBounds(getWidth() - signWidth - 90, 3, signWidth, 36); page->setBounds(0, 44, getWidth(), getHeight() - 44); }
};
struct Fm1Test
{
    Rig r;
    std::unique_ptr<Fm1Panel> page;
    std::unique_ptr<Fm1Sign> sign;
    wins::Own<Both> bothOwn { new Both };
    Both& both = *bothOwn.p;
    explicit Fm1Test(const juce::File& dir) : r(dir) {}
    ~Fm1Test() { msg([this] { both.removeAllChildren(); sign.reset(); page.reset(); }); }

    juce::Component& named(const juce::String& n) { juce::Component* q = nullptr; msg([&] { q = page->named(n); }); check(q != nullptr, "there is " + n); return q ? *q : (juce::Component&) *page; }
    juce::String words() { juce::String s; msg([&] { s = sign->words(); }); return s; }
    juce::String button() { juce::String s; msg([&] { auto& b = sign->button(); s = b.isVisible() ? fit(b.words, (float) b.getWidth() - 12.0f, b.size, Bold) : juce::String(); }); return s; }
    At at() { At a {}; msg([&] { a = r.p.fm1State->now().at; }); return a; }
    bool is(At a, double ms = 20000.0) { const bool ok = r.until(ms, [&] { return r.p.fm1State->now().at == a; }); return ok; }
    bool rest(double ms = 30000.0)       // nothing under way, all of it compared
    {
        r.run(60.0);
        const bool ok = r.until(ms, [&] { return ! r.p.desk.busy() && ! r.p.link.busy() && r.p.fm1State->still() && page->settled(); });
        r.run(80.0);
        return ok;
    }
    int toSend() { int n = 0; msg([&] { n = page->toSend(); }); return n; }
    int rows() { int n = 0; msg([&] { for (auto& q : page->sides().rows) n += q.apart; }); return n; }
    Desk::Side side(int kind, int i) { Desk::Side s = Desk::Leave; msg([&] { for (auto& q : page->sides().rows) if (q.kind == kind && q.i == i) s = q.side; }); return s; }
    void press(juce::Component& row, const char* what)
    {
        juce::Component* b = nullptr;
        msg([&] { for (auto* k : row.getChildren()) if (auto* q = dynamic_cast<Button*>(k); q != nullptr && q->words.contains(what)) b = q; });
        check(b != nullptr, juce::String("the row has ") + what);
        if (b != nullptr) r.click(*b);
        r.run(30.0);
    }
    juce::MemoryBlock kick(const juce::MemoryBlock* img, int k) { juce::MemoryBlock b; msg([&] { b = r.p.kickRead(img, k); }); return b; }
    juce::MemoryBlock its()              // what the FM-1 has saved, looked at in its own flash
    {
        juce::MemoryBlock i(200000);
        uint32_t n = 0;
        itself([&] { n = fp_image(static_cast<uint8_t*>(i.getData()), (uint32_t) i.getSize()); });
        i.setSize(n);
        return i;
    }
    void becomes(const juce::MemoryBlock& i) { itself([&] { fp_new(); fp_save(static_cast<const uint8_t*>(i.getData()), (uint32_t) i.getSize()); B.start(); }); }
    void show(int w, int h, float zoom = 1.0f, int signWidth = 218) { both.signWidth = signWidth; r.show(both, w, h + 44, zoom); r.run(250.0); }
};
} // namespace
