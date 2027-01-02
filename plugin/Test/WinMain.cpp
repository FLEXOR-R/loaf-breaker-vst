// Win.h says what this is
#if defined(__APPLE__)
#include <objc/message.h>
#include <objc/runtime.h>
#endif
#include "Loop.h"
#include "Win.h"
#if JUCE_LINUX
 #include <pthread.h>
 #include <time.h>
#endif

namespace wins
{
static Test* list = nullptr;
Test::Test(const char* n, int (*f)(const juce::StringArray&)) : name(n), fn(f), next(list) { list = this; }
int oks = 0, fails = 0;
void check(bool ok, const juce::String& what) { if (ok) ++oks; else { ++fails; std::printf("FAIL: %s\n", what.toRawUTF8()); } }
void same(const juce::String& got, const juce::String& want, const juce::String& what) { check(got == want, what + ": \"" + got + "\" in place of \"" + want + "\""); }
double nowMs() { return juce::Time::getMillisecondCounterHiRes(); }
void msg(const std::function<void()>& f)
{
    if (juce::MessageManager::existsAndIsCurrentThread()) { f(); return; }
    juce::WaitableEvent e;
    juce::MessageManager::callAsync([&] { f(); e.signal(); });
    e.wait();
}

struct Rig::Window : juce::Component
{
    win::Root& root;
    float zoom = 1.0f;
    explicit Window(win::Root& r) : root(r) { setOpaque(true); setName("window"); addAndMakeVisible(r); setWantsKeyboardFocus(true); }
    void paint(juce::Graphics& g) override { g.fillAll(win::col(win::Role::bg)); }
    void lay(int w, int h, float z)
    {
        zoom = z;
        root.setTransform(juce::AffineTransform::scale(z));
        root.setBounds(0, 0, w, h);
        setSize(juce::roundToInt((float) w * z), juce::roundToInt((float) h * z));
    }
};
template <class T, class F> static std::unique_ptr<T> made(F f) { std::unique_ptr<T> q; msg([&] { q = f(); }); return q; }

Rig::Rig(const juce::File& pictures, const juce::MemoryBlock* project)
    : pp(made<P>([] { return std::make_unique<P>(); })), p(*pp), xp(made<XModel>([this] { return std::make_unique<XModel>(p); })), x(*xp),
      helpLine(made<win::HelpLine>([] { return std::make_unique<win::HelpLine>(); })), help(*helpLine), c { p, x, help, go }, dir(pictures), clock(juce::Time::currentTimeMillis())
{
    go.line = &help;
    if (project != nullptr) p.setStateInformation(project->getData(), (int) project->getSize());
    p.setRateAndBufferSizeDetails(44100.0, 256);
    p.prepareToPlay(44100.0, 256);
    buf.setSize(juce::jmax(2, p.getTotalNumOutputChannels()), 256);
    if (dir != juce::File()) dir.createDirectory();
    msg([this] {
        p.windowOpen(true);
        x.clock(true);
        win::Control::hidesMouse = false;
        root = std::make_unique<win::Root>();
        juce::Desktop::getInstance().addGlobalMouseListener(&stranger);
        w = std::make_unique<Window>(*root);
        root->addAndMakeVisible(help);
        w->lay(640, 400, 1.0f);
        w->addToDesktop(ALONE);
        w->setTopLeftPosition(0, 0);
        w->setVisible(true);
        win::paintCount = &counted;
        skin0 = ui::curIndex();
       #if JUCE_LINUX
        thread = (void*) pthread_self();
       #endif
    });
    run(300.0);
}
Rig::~Rig()
{
    msg([this] {
        juce::Desktop::getInstance().removeGlobalMouseListener(&stranger);
        if (stranger.n > 0) std::printf("  (the computer's own mouse spoke %d times, %d while a button was held)\n", stranger.n, stranger.pressed);
        win::Menu::shut();
        ui::setSkin(skin0);
        win::paintCount = nullptr;
        x.clock(false);
        p.windowOpen(false);
        w.reset();
        root.reset();
        helpLine.reset();
        xp.reset();
        pp.reset();
    });
}
void Rig::block()
{
    juce::MidiBuffer m;
    buf.clear();
    if (ear) ear(buf, m, false);
    p.processBlock(buf, m);
    if (ear) ear(buf, m, true);
}
// a machine lent, with no screen of its own (GitHub's): how much longer it may take, LBWIN_SLOW
double slowness()
{
    static const double slow = juce::jmax(1.0, juce::SystemStats::getEnvironmentVariable("LBWIN_SLOW", "1").getDoubleValue());
    return slow;
}
void Rig::run(double ms, const std::function<void()>& each)
{
    if (ms >= 40.0 && slowness() > 1.0) ms *= 2.5;   // (a wait for what was asked to be read back)
    for (double end = nowMs() + ms, next = nowMs(); nowMs() < end; next += 5.8) {
        if (each) each();
        if (! aside) block();
        if (const double d = next + 5.8 - nowMs(); d > 1.0) juce::Thread::sleep((int) d); else if (d < -50.0) next = nowMs();
    }
}
bool Rig::until(double ms, const std::function<bool()>& f)
{
    bool ok = false;
    for (const double end = nowMs() + ms * slowness();; run(12.0)) {
        msg([&] { ok = f(); });
        if (ok || nowMs() > end) return ok;
    }
}
void Rig::show(juce::Component& part, int pw, int ph, float z)
{
    msg([&] {
        for (int i = root->getNumChildComponents(); --i >= 0;) if (auto* k = root->getChildComponent(i); k != &help && k != &part) root->removeChildComponent(k);
        w->lay(pw, ph + 28, z);
        root->addAndMakeVisible(part);
        part.setBounds(0, 0, pw, ph);
        help.setBounds(8, ph + 2, pw - 16, 24);
        help.nameWidth(juce::jmin(252, pw / 4));
        help.toFront(false);
    });
    run(60.0);
}
// (29 Dec 2026: a Mac's window has a point only where no other window covers it, the Dock and the menu's line too, and on the screen alone: GitHub's is smaller
// than ours. The checks' own window is always the one there)
#if JUCE_MAC
static long frontNumber = 0;
struct At2 { double x, y; };          // (a CGPoint)
static long itsNumber(id, SEL, At2, long) { return frontNumber; }
static At2 handAt { -1.0, -1.0 };       // where the check's mouse is: what JUCE asks now and then by itself, and gives to what is held (the Mac's own arrow stands in a corner)
static At2 (*realAt)(id, SEL) = nullptr;
static At2 mouseAt(id c, SEL s) { return handAt.x < 0.0 || win::Control::hidesMouse ? realAt(c, s) : handAt; }
static void inFront(juce::Component& k, juce::Point<float> q)
{
    if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()) {
        const auto z = k.localPointToGlobal(q);
        handAt = { (double) z.x, (double) ((float) d->totalArea.getBottom() - z.y) };      // (counted from below)
    }
    static const bool once = [] {
        method_setImplementation(class_getClassMethod(objc_getClass("NSWindow"), sel_registerName("windowNumberAtPoint:belowWindowWithWindowNumber:")), (IMP) itsNumber);
        realAt = (At2 (*)(id, SEL)) method_setImplementation(class_getClassMethod(objc_getClass("NSEvent"), sel_registerName("mouseLocation")), (IMP) mouseAt);
        return true;
    }();
    juce::ignoreUnused(once);
    if (auto* peer = k.getPeer()) {
        // its own mouse is deaf to it: one that moves by itself has no button down, and lets go of what the check holds
        static Class deaf = nullptr;
        if (Class k2 = object_getClass((id) peer->getNativeHandle()); k2 != deaf) {
            deaf = k2;
            for (auto* n : { "mouseMoved:", "mouseEntered:", "mouseExited:", "mouseDragged:", "mouseDown:", "mouseUp:", "flagsChanged:" })
                class_replaceMethod(k2, sel_registerName(n), (IMP) +[](id, SEL, id) {}, "v@:@");
        }
        const id window = ((id (*)(id, SEL)) objc_msgSend)((id) peer->getNativeHandle(), sel_registerName("window"));
        frontNumber = ((long (*)(id, SEL)) objc_msgSend)(window, sel_registerName("windowNumber"));
    }
}
#else
// LBWIN_POINTER=1: the X server's own arrow goes where the check's mouse is, so what JUCE asks by itself when a part comes, goes or moves (its fake move) lands there too
static void inFront(juce::Component& k, juce::Point<float> q)
{
    static const bool wanted = std::getenv("LBWIN_POINTER") != nullptr;
    if (wanted) juce::Desktop::setMousePosition(k.localPointToGlobal(q).roundToInt());
}
#endif
juce::Component& Rig::front() { return other != nullptr ? *other : *w; }
void Rig::drive(juce::Component* o) { msg([&] { other = o; w->setVisible(o == nullptr); if (o != nullptr) x.clock(false); else x.clock(true); }); at = {}; held = 0; }
void Rig::skin(int i) { msg([&] { ui::setSkin(i); win::skinChanged(front()); }); }

juce::Point<float> Rig::place(juce::Component& k, juce::Point<float> q) { juce::Point<float> r; msg([&] { r = front().getLocalPoint(&k, q); }); return r; }
void Rig::mouse(juce::Point<float> q, int buttons, int mods)
{
    msg([&] {
        clock += 12;
        at = q;
        juce::ModifierKeys::currentModifiers = juce::ModifierKeys(mods | buttons);
        ours = true;
        inFront(front(), q);
        if (auto* peer = front().getPeer()) peer->handleMouseEvent(juce::MouseInputSource::InputSourceType::mouse, q, juce::ModifierKeys(mods | buttons), 0.0f, 0.0f, clock);
        ours = false;
    });
}
void Rig::move(juce::Component& k, juce::Point<float> q) { mouse(place(k, q), held, shift); }
void Rig::down(juce::Component& k, juce::Point<float> q, int mods, bool right)
{
    shift = mods;
    const auto z = place(k, q);
    mouse(z, 0, mods);
    held = right ? juce::ModifierKeys::rightButtonModifier : juce::ModifierKeys::leftButtonModifier;
    mouse(z, held, mods);
}
void Rig::drag(juce::Component& k, juce::Point<float> to, int steps, int mods)
{
    if (mods >= 0) shift = mods;
    const auto a = at, b = place(k, to);
    for (int i = 1; i <= steps; ++i) { mouse(a + (b - a) * ((float) i / (float) steps), held, shift); if (i % 4 == 0) run(6.0); }
}
void Rig::up() { held = 0; mouse(at, 0, shift); shift = 0; msg([] { juce::ModifierKeys::currentModifiers = {}; }); }
void Rig::click(juce::Component& k, juce::Point<float> q, int mods) { clock += 1000; down(k, q, mods); up(); }
void Rig::click(juce::Component& k) { click(k, k.getLocalBounds().toFloat().getCentre()); }
void Rig::right(juce::Component& k, juce::Point<float> q) { clock += 1000; down(k, q, 0, true); up(); }
void Rig::twice(juce::Component& k, juce::Point<float> q)
{
    clock += 1000;
    down(k, q);
    const auto z = at;                   // (the second one at the same place of the window, whatever came there)
    up();
    held = juce::ModifierKeys::leftButtonModifier;
    mouse(z, held, 0);
    up();
}
void Rig::wheel(juce::Component& k, juce::Point<float> q, float by)
{
    const auto z = place(k, q);
    mouse(z, 0, 0);
    msg([&] {
        inFront(front(), q);
        juce::MouseWheelDetails d { 0.0f, by, false, false, false };
        if (auto* peer = front().getPeer()) peer->handleMouseWheel(juce::MouseInputSource::InputSourceType::mouse, z, ++clock, d);
    });
}
void Rig::key(const juce::KeyPress& kp)
{
    msg([&] {
        if (juce::Component::getCurrentlyFocusedComponent() == nullptr) front().grabKeyboardFocus();   // (no window manager gives it here)
        juce::ModifierKeys::currentModifiers = kp.getModifiers();
        if (auto* peer = front().getPeer()) peer->handleKeyPress(kp);
        juce::ModifierKeys::currentModifiers = {};
    });
}
void Rig::type(const juce::String& s) { for (auto t = s.getCharPointer(); ! t.isEmpty(); ++t) key(juce::KeyPress((int) *t, {}, *t)); }
void Rig::pull(juce::Component& k, juce::Point<float> from, juce::Point<float> by, int mods, int steps) { clock += 1000; down(k, from, mods); drag(k, from + by, steps); up(); }
void Rig::undo() { run(520.0); msg([this] { p.history(P::HistUndo); }); run(260.0); }

void Rig::count() { msg([this] { counted.clear(); }); }
int Rig::paints(const juce::String& n) const
{
    int s = 0;
    msg([&] { for (auto& [k, q] : counted) if (n.isEmpty() || k == n) s += q; });
    return s;
}
juce::String Rig::painted() const
{
    juce::StringArray a;
    msg([&] { for (auto& [k, q] : counted) a.add(k + " " + juce::String(q)); });
    return a.joinIntoString(", ");
}
double Rig::cpu() const
{
   #if JUCE_LINUX
    clockid_t id;
    timespec t {};
    if (pthread_getcpuclockid((pthread_t) thread, &id) == 0 && clock_gettime(id, &t) == 0) return (double) t.tv_sec * 1000.0 + (double) t.tv_nsec / 1.0e6;
   #endif
    return -1.0;
}
static bool looksAtAll() { static const bool on = juce::SystemStats::getEnvironmentVariable("LBWIN_EYES", {}).isNotEmpty(); return on; }
juce::File Rig::png(const juce::String& name, float scale)
{
    if (const char* e = std::getenv("LBWIN_SCALE")) scale *= juce::jlimit(1.0f, 4.0f, (float) std::atof(e));   // (pictures a person looks at: 2)
    if (dir == juce::File()) return {};
    const auto f = dir.getChildFile(name + ".png");
    msg([&] {
        auto* keep = win::paintCount;    // (a picture isn't a paint of the window)
        win::paintCount = nullptr;
        const auto i = front().createComponentSnapshot(front().getLocalBounds(), true, scale);
        win::paintCount = keep;
        if (looksAtAll()) look(front(), name);
        f.deleteFile();
        if (juce::FileOutputStream o(f); o.openedOk()) juce::PNGImageFormat().writeImageToStream(i, o);
    });
    return f;
}
}

// (29 Dec 2026) built with JUCE's own assertions (-DCMAKE_BUILD_TYPE=Debug, JUCE_LOG_ASSERTIONS=1), each one is a failure, and where it came from
struct Asserts : juce::Logger
{
    Asserts() { setCurrentLogger(this); }
    ~Asserts() override { setCurrentLogger(nullptr); }
    void logMessage(const juce::String& m) override
    {
        if (! m.contains("Assertion") && ! m.contains("Leaked")) { std::printf("  (%s)\n", m.toRawUTF8()); return; }
        if (m.contains("juce_Midi_linux") || m.contains("juce_MP3AudioFormat")) return;   // (a computer without a MIDI driver; a file of rubbish that looks like an MP3)
        wins::check(false, m + "\n" + juce::SystemStats::getStackBacktrace());
    }
};
int main(int argc, char** argv)
{
    using namespace wins;
    std::setvbuf(stdout, nullptr, _IOLBF, 4096);   // (one that falls: what it had said is there)
    Asserts asserts;
    juce::StringArray args;
    for (int i = 2; i < argc; ++i) args.add(argv[i]);
    const juce::String which = argc > 1 ? argv[1] : "all";
    return besideTheLoop([&] {
        int out = 0;
        std::vector<Test*> all;
        for (auto* t = list; t != nullptr; t = t->next) all.push_back(t);
        std::sort(all.begin(), all.end(), [](auto* a, auto* b) { return std::strcmp(a->name, b->name) < 0; });
        for (auto* t : all)
            if (which == "all" || juce::StringArray::fromTokens(which, ",", "").contains(t->name)) {   // (one, or several: a,b)
                if (! looksAtAll()) faults().clear();   // (each its own: what one saw and let pass isn't the next one's. 2 Jan 2027: it was)
                const int o0 = oks, f0 = fails;
                const double t0 = nowMs();
                const int r = t->fn(args);
                std::printf("%s: %d ok, %d FAIL, %.1f s\n", t->name, oks - o0, fails - f0, (nowMs() - t0) / 1000.0);
                out |= r != 0 || fails > f0 ? 1 : 0;
            }
        if (looksAtAll()) for (auto& [k, q] : faults()) std::printf("EYES: %s, at %s, %d times\n", q.what.toRawUTF8(), q.where.toRawUTF8(), q.n);
        std::printf("lbwin: %d ok, %d FAIL\n", oks, fails);
        return out;
    });
}
