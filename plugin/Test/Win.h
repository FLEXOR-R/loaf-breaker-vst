// lbwin: the one window's parts, each opened, driven by a real mouse and keyboard, counted and pictured (28 Dec 2026). Each in its own file, WinNAME.cpp, which puts
// itself in the list:
//     static int go(const juce::StringArray& args) { .. return 0; }
//     static wins::Test t { "NAME", go };
// lbwin [all | NAME [DIR]]: DIR takes the PNGs (none: none written). The test runs on a thread of its own, the messages on the main one, as in a DAW: whatever touches a
// component goes through msg(); the hands (move, down, drag, up ..) do that by themselves.
#pragma once
#include "../Source/win/Controls.h"
#include <cstdio>
#include <functional>

namespace wins
{
using P = LoafBreakerProcessor;
struct Test
{
    Test(const char* n, int (*f)(const juce::StringArray&));
    const char* name;
    int (*fn)(const juce::StringArray&);
    Test* next;
};
extern int oks, fails;
void check(bool ok, const juce::String& what);       // (a line only when it fails)
void same(const juce::String& got, const juce::String& want, const juce::String& what);
double nowMs();
void msg(const std::function<void()>& f);            // done on the message thread
double slowness();                                   // LBWIN_SLOW: how much longer this machine may take (1: it is not said to be slow)
// a part the check made goes on the message thread, where the mouse over it is heard, wherever the check lets go of it (29 Dec 2026: deleted on the
// check's own thread, one Mac run in six fell)
struct Gone
{
    Gone() = default;
    template <class T> Gone(const std::default_delete<T>&) {}
    template <class T> void operator()(T* p) const { if (juce::MessageManager::existsAndIsCurrentThread()) delete p; else msg([p] { delete p; }); }
};
template <class T> using Kept = std::unique_ptr<T, Gone>;

// a look at the model, made and gone on the message thread as a part's (29 Dec 2026: the model walked its list while a check added itself to it)
struct Look
{
    explicit Look(XModel& x) { msg([&] { v = std::make_unique<XModel::View>(x, [](const XModel::Moved&) {}); }); }
    ~Look() { msg([this] { v.reset(); }); }
    XModel::View* operator->() const { return v.get(); }
    std::unique_ptr<XModel::View> v;
};

// ---- the eyes (WinEyes.cpp, 29 Dec 2026): a window looked at as a hand would: every word whole, in its place, over nothing, light enough on what is behind it ----
// Each fault is told once, with the first place it was seen at; `where` names the picture. LBWIN_EYES=1: every picture any test takes is looked at too (said, no FAIL).
void look(juce::Component& window, const juce::String& where);   // (the message thread)
struct Fault { juce::String what, where; int n = 0; };
std::map<juce::String, Fault>& faults();

// what the window would have been told (Actions)
struct Said : win::Actions
{
    juce::StringArray said, asked;
    win::Hand h;
    juce::String opened;
    win::HelpLine* line = nullptr;
    win::Hand hand() const override { return h; }
    void take(const win::Hand& x) override { h = x; }
    void group(const juce::String& s) override { opened = s; }
    void say(const juce::String& s, win::Tone t) override { said.add(s); if (line != nullptr) line->say(s, t); }
    void ask(juce::Component& o, const juce::String& t, const juce::String& s, const juce::StringArray& a, std::function<void(int)> f) override { asked.add(t); win::Ask::open(o, t, s, a, std::move(f)); }
    void rename(juce::Component& o, const juce::String& n, std::function<void(juce::String)> f) override { asked.add("NAME"); win::Ask::name(o, "NAME", n, 24, std::move(f)); }
};

// A window of the checks: the computer's own mouse says nothing to it (a Mac tells a window that opens under its arrow, and the button a check holds is let go)
#if JUCE_MAC
constexpr int ALONE = juce::ComponentPeer::windowIgnoresMouseClicks;
#else
constexpr int ALONE = 0;
#endif
// a plugin without a DAW, its sound card (a block every 5.8 ms), and a window on the screen with one part in it
struct Rig
{
    explicit Rig(const juce::File& pictures = {}, const juce::MemoryBlock* project = nullptr);
    ~Rig();
    std::unique_ptr<P> pp;
    P& p;
    std::unique_ptr<XModel> xp;
    XModel& x;
    std::unique_ptr<win::HelpLine> helpLine;
    win::HelpLine& help;
    Said go;
    win::Ctx c;
    std::unique_ptr<win::Root> root;     // the parts go in it: rig.show(part, w, h)

    void run(double ms, const std::function<void()>& each = {});   // time goes by, sound and messages
    bool until(double ms, const std::function<bool()>& f);         // (f on the message thread)
    void block();                        // one block, at once
    std::function<void(juce::AudioBuffer<float>&, juce::MidiBuffer&, bool after)> ear;   // each block: before (what the DAW gives it), after (what comes out)
    std::atomic<bool> aside { false };   // the sound card is another thread's (it calls block()): run() only lets time go by
    void show(juce::Component& part, int w, int h, float zoom = 1.0f);   // alone in the window, the help line under it; its size in its own units
    void drive(juce::Component* other);  // the hands, the keys and the pictures are another window's from now: the plugin's own editor (null: this one again)
    void skin(int i);                    // 0 LOAF LORD, 1 BLOOD, 2 TOXIC, 3 ICE, 5 PAPER (the user's own setting put back at the end)

    // the hands: places in the component's own coordinates; `mods` SHIFT and the like
    void move(juce::Component&, juce::Point<float>);
    void down(juce::Component&, juce::Point<float>, int mods = 0, bool right = false);
    void drag(juce::Component&, juce::Point<float> to, int steps = 8, int mods = -1);   // from where it is, the button held
    void up();
    void click(juce::Component&, juce::Point<float>, int mods = 0);
    void click(juce::Component&);        // in its middle
    void right(juce::Component&, juce::Point<float>);
    void twice(juce::Component&, juce::Point<float>);
    void wheel(juce::Component&, juce::Point<float>, float by);
    void key(const juce::KeyPress&);
    void type(const juce::String&);
    void pull(juce::Component&, juce::Point<float> from, juce::Point<float> by, int mods = 0, int steps = 8);   // down, drag, up
    void undo();                         // and waits until it is done

    void count();                        // the paints counted from now
    int paints(const juce::String& name = {}) const;   // of a component's name; "": all of them
    juce::String painted() const;        // "dial 3, help 1"
    double cpu() const;                  // the message thread's own time, ms (-1: not told here)
    juce::File png(const juce::String& name, float scale = 1.0f);   // NAME.png in the pictures' folder
private:
    struct Window;
    std::unique_ptr<Window> w;
    juce::Component* other = nullptr;
    juce::Component& front();
    void mouse(juce::Point<float> inWindow, int buttons, int mods);
    juce::Point<float> place(juce::Component&, juce::Point<float>);
    juce::File dir;
    std::map<juce::String, int> counted;
    juce::AudioBuffer<float> buf;
    struct Stranger : juce::MouseListener   // (a word of the mouse that the check didn't give)
    {
        Rig& r;
        int n = 0, pressed = 0;
        explicit Stranger(Rig& x) : r(x) {}
        void any(const char* what, const juce::MouseEvent& e)
        {
            if (r.ours) return;
            ++n;
            if (r.held == 0) return;
            ++pressed;
            const auto q = e.getEventRelativeTo(&r.front()).position;
            const auto z = r.front().getScreenPosition();
            std::printf("  strange, a button held: %s on %s at %.0f %.0f (the check at %.0f %.0f), buttons %d, the window at %d %d\n", what, e.eventComponent->getName().toRawUTF8(), q.x, q.y, r.at.x, r.at.y, e.mods.getRawFlags(), z.x, z.y);
            for (auto& l : juce::StringArray::fromLines(juce::SystemStats::getStackBacktrace())) if (l.trim().isNotEmpty()) std::printf("  strange by %s\n", l.trim().substring(0, 170).toRawUTF8());
        }
        void mouseMove(const juce::MouseEvent& e) override { any("move", e); }
        void mouseDrag(const juce::MouseEvent& e) override { any("drag", e); }
        void mouseUp(const juce::MouseEvent& e) override { any("up", e); }
        void mouseEnter(const juce::MouseEvent& e) override { any("enter", e); }
        void mouseExit(const juce::MouseEvent& e) override { any("exit", e); }
    } stranger { *this };
    bool ours = false;                   // (an event of the mouse being given by the check itself)
    juce::Point<float> at;
    int held = 0, shift = 0, skin0 = 0;
    juce::int64 clock;
    bool gone = false;
    void* thread = nullptr;
};
}
