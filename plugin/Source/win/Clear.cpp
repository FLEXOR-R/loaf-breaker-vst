// Clear.h says what this is
#include "Clear.h"
#include "Ask.h"
#include "Fm1Panel.h"
#include "MainMenu.h"
#include "Patterns.h"
#include "Shelf.h"
#include "TopBar.h"
#include "Waves.h"
#include "../HostSide.h"
#include "../KeyMap.h"
#include "../OwnBreaks.h"

namespace win::clear
{
using P = LoafBreakerProcessor;
static double nowMs() { return juce::Time::getMillisecondCounterHiRes(); }
static juce::PropertiesFile& kept() { return *ui::settings().getUserSettings(); }
static const juce::StringArray& taskNames() { static const juce::StringArray n { "KICK", "DRUMS", "BREAK", "PATTERN", "FM-1" }; return n; }

Screen::Screen(Window& ww) : w(ww), c(ww.ctx()), z(ww.measure()) { setName("screen"); }

// ---- the letters ----
class Window::Letters : public Touch
{
public:
    explicit Letters(Window& ww) : Touch(ww.c)
    {
        setName("name");
        help.name = "LOAF BREAKER", help.sentence = "Which version this is, the manual, who made it.";
        onClick = [&ww] { ww.today("ABOUT", [](Main& m) { MainMenu::about(m); }); };
    }
    void paint(juce::Graphics& g) override
    {
        painted(*this);
        still.draw(g, getLocalBounds(), 1, [this](juce::Graphics& q) { ui::name(q, getLocalBounds().toFloat(), col(Role::ink)); });
        if (ringed()) ring(g, getLocalBounds().toFloat());
    }
private:
    Still still;
};

// ---- the tempo: dragged, typed, beaten on its BPM; a right click: all about it ----
class Window::Beat : public Control
{
public:
    explicit Beat(Window& ww) : Control(ww.c, tempoValue(ww.c)), z(ww.z), from(tempoFrom(ww.c)) { setName("tempo"); }
    const Measure& z;
    std::shared_ptr<Own> from;
    std::vector<double> beats;
    bool onBpm = false;
    bool daws() const { return now.state >= 2; }
    juce::String word() const { return daws() ? "DAW" : "BPM"; }
    juce::String value() const { const auto s = now.text; return s.endsWith(".0") ? s.dropLastCharacters(2) : s; }
    float all() const { return width(value(), z.f3, Bold) + z.f3 * 0.45f + width(word(), z.f3, Semi); }
    int wanted() const { return juce::roundToInt(width("170", z.f3, Bold) + z.f3 * 0.45f + width("BPM", z.f3, Semi) + (float) z.b * 0.84f); }
    int split() const { return juce::roundToInt(((float) getWidth() - all()) * 0.5f + width(value(), z.f3, Bold) + z.f3 * 0.22f); }
    void tap()
    {
        const double t = nowMs();
        if (! beats.empty() && t - beats.back() > 2000.0) beats.clear();
        beats.push_back(t);
        if (beats.size() > 8) beats.erase(beats.begin());
        if (beats.size() < 3) { c.go.say(beats.size() == 1 ? "BEAT THE TEMPO: A FEW MORE" : "ONE MORE"); return; }
        const double each = (beats.back() - beats.front()) / (double) (beats.size() - 1);
        v->begin(), v->set(juce::roundToInt(60000.0 / each) - 40), v->end();
        refresh();
        c.go.say("TEMPO " + value());
    }
    void mouseMove(const juce::MouseEvent& e) override { if (const bool b = e.x >= split() && ! isTyping(); b != onBpm) { onBpm = b; repaint(); } }
    void mouseExit(const juce::MouseEvent& e) override { onBpm = false; Control::mouseExit(e); }
    void click(const juce::MouseEvent& e) override { if (daws()) ask(); else if (e.x >= split()) tap(); else Control::click(e); }
    void twice(const juce::MouseEvent& e) override { if (e.x < split() && ! daws()) Control::twice(e); }   // (a beat is a quick click)
    void right(const juce::MouseEvent&) override { ask(); }
    void ask()
    {
        MenuAsk a;
        a.title = "TEMPO";
        a.least = 220;
        auto to = [this](const char* n, int b) { return Item { .text = n, .right = juce::String(b), .act = [this, b] { v->begin(); v->set(b - 40); v->end(); refresh(); }, .dim = daws() || b < 40 || b > 300, .why = "IT FOLLOWS THE DAW" }; };
        const int b = v->index() + 40;
        a.items = { to("AS IT CAME", 170), to("HALF", b / 2), to("TWICE", b * 2) };
        a.items.push_back({ .text = "TYPE IT", .act = [this] { typing(); }, .dim = daws(), .why = "IT FOLLOWS THE DAW" });
        if (const auto* l = from->list()) for (int i = 0; i < l->size(); ++i) a.items.push_back({ .text = (*l)[i], .act = [this, i] { from->set(i); refresh(); }, .on = from->index() == i, .rule = i == 0 });
        for (int q : { 95, 140, 160, 170, 180, 190, 200, 220 }) { auto i = to("", q); i.text = juce::String(q), i.right = {}, i.on = q == b, i.rule = q == 95; a.items.push_back(i); }
        Menu::open(*this, std::move(a), &c.help);
    }
    Help helpNow() override { auto h = Control::helpNow(); h.key = { "DRAG", "TURN", "CLICK", "TYPE", "ON BPM", "BEAT IT", "RIGHT CLICK", "MORE" }; return h; }
    void paint(juce::Graphics& g) override
    {
        painted(*this);
        const auto r = getLocalBounds().toFloat();
        g.setColour(mix(button(false), col(Role::ink), over || down ? 0.08f : 0.0f));
        g.fillRoundedRectangle(r, (float) z.r);
        if (ringed()) ring(g, r);
        if (isTyping()) return;
        float x = std::round(r.getCentreX() - all() * 0.5f);
        text(g, value(), r.withLeft(x), z.f3, Bold, Role::ink);
        x += width(value(), z.f3, Bold) + z.f3 * 0.45f;
        text(g, word(), r.withLeft(x), z.f3, Semi, onBpm && ! daws() ? col(Role::ink) : soft());
    }
};

// ---- the pattern, small: what plays. A click opens PATTERN ----
class Window::Loop : public Touch, public Target
{
public:
    explicit Loop(Window& ww) : Touch(ww.c), w(ww), brk(ww.c, LaneWave::Break)
    {
        setName("loop");
        help.name = "WHAT PLAYS", help.sentence = "The pattern in hand, small: kick, snare, hat, clap, and the break under them. A click opens it large. A kick or a break let go on it: this pattern brings it.";
        onClick = [this] { w.go(Pattern); };
        addAndMakeVisible(brk);
        addChildComponent(head);
        head.draw = [](juce::Graphics& g, juce::Rectangle<float> r) { g.setColour(col(Role::ink)); g.fillRect(r); };
    }
    // what is let go on it goes into the pattern in hand, as on its place in PATTERN's row
    bool takes(const Cargo& k, juce::Point<int>) override { return k.kind != Cargo::Link && w.patterns().takes(w.patterns().inHand(), k); }
    juce::String would(const Cargo& k, juce::Point<int>) override { return w.patterns().would(w.patterns().inHand(), k); }
    void aimed(const Cargo* k, juce::Point<int>) override { if (aim != (k != nullptr)) { aim = k != nullptr; repaint(); } }
    void given(const Cargo& k, juce::Point<int>) override { aim = false; w.patterns().given(w.patterns().inHand(), k); repaint(); }
    int n() const { return juce::jmax(1, w.hands.longest()); }
    float x(double s) const { return (float) s * ((float) getWidth() + 3.0f) / (float) n(); }
    void look()                          // the lane in hand, the break's colour
    {
        const auto r = w.screen(w.at).role();
        const auto b = mix(bar(), hue(Role::brk), r == Role::brk ? 1.0f : 0.5f);
        if (b != was || n() != shown) { was = b, shown = n(); brk.bars(shown / 16); brk.plain(b, [this](double s, bool end) { return x(s) - (end ? 3.0f : 0.0f); }); }
        repaint();
    }
    void resized() override { brk.setBounds(getLocalBounds().withTop(getHeight() - juce::roundToInt((float) getHeight() * 0.3f))); shown = 0; look(); }
    void beat()                          // where it is: a step at a time
    {
        const auto& b = c.x.beat;
        if (! b.playing || b.bar64 < 0) { head.setVisible(false); return; }
        head.put({ juce::roundToInt(x(b.bar64 % n())), 0, 2, getHeight() });
    }
    void paint(juce::Graphics& g) override
    {
        painted(*this);
        const int N = n();
        const float H = (float) getHeight(), rh = (H - std::round(H * 0.3f) - 16.0f) * 0.25f, cw = x(1) - 3.0f;
        const auto role = w.screen(w.at).role();
        for (int l = 0; l < 4; ++l)
            for (int s = 0; s < N; ++s) {
                const bool on = w.hands.on(l, s);
                const float h = l == Steps::Kick && on ? 1.0f : 1.0f;
                g.setColour(on ? mix(bar(), hue(Steps::role(l)), role == Steps::role(l) ? 1.0f : 0.5f) : mix(bar(), col(Role::ink), s / 4 % 2 ? 0.035f : over ? 0.11f : 0.08f));
                g.fillRoundedRectangle(x(s), (float) l * (rh + 4.0f), cw, rh * h, juce::jmin(3.0f, cw * 0.3f));
            }
        if (ringed()) ring(g, getLocalBounds().toFloat());
        if (aim) { g.setColour(col(Role::ink)); g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(1.5f), 4.0f, 3.0f); }
    }
private:
    Window& w;
    bool aim = false;
    LaneWave brk;
    Overlay head;
    juce::Colour was;
    int shown = 0;
};

// ---- the first opening ----
class Window::Start : public juce::Component
{
public:
    explicit Start(Window& ww) : w(ww), z(ww.z), wave(ww.c, LaneWave::Break), board(ww.c, *this)
    {
        setName("start");
        setOpaque(true);
        auto add = [this](const juce::String& t, const char* s, Big::Kind k, std::function<void()> f) -> Big* { auto& b = board.add<Big>(z, t, std::move(f), k); b.help.name = t, b.help.sentence = s; return &b; };
        big = add("START", "The kick first: seven dials, and what each does is said here.", Big::Hot, [this] { leave(Kick); });
        fm1 = add("FROM MY FM-1", "Its kicks, its patterns, its settings come in here. The FM-1 plugged in by USB; it keeps all it has.", Big::Plain, [this] {
            kept().setValue("helloSeen", true);
            w.today("FROM MY FM-1", [](Main& m) { m.take({ Hand::Fm1 }); m.fm1().prepare({ Fm1Desk::Way::GetAll }); });
        });
        bak = add("FROM A COPY OF AN FM-1", "A .bak file, from the site's BACKUP page or from this window.", Big::Plain, [this] { w.choose("AN FM-1'S COPY", "*.bak", false, [q = juce::Component::SafePointer<Window>(&w)](juce::File f) { if (q != nullptr) q->backupIn(f); }); });
        static const char* const N[4] = { "KICK", "DRUMS", "BREAK", "PATTERN" };
        static const char* const S[4] = { "MAKE YOURS", "SNARE, HAT, CLAP", "A CHOPPED LOOP", "WHAT PLAYS, AND WHEN" };
        for (int i = 0; i < 4; ++i) {
            four[i] = add(N[i], i == 0 ? "The kick's own screen." : i == 1 ? "The snare, the hat, the clap." : i == 2 ? "The break: which one, its slices, its speed." : "Which sound plays at which step.", Big::Plain, [this, i] { leave((Task) i); });
            four[i]->after = S[i], four[i]->at = juce::Justification::topLeft;
            four[i]->picture = [](juce::Graphics&, juce::Rectangle<float>) {};
            if (i < 3) { pics[i] = std::make_unique<Thumb>(w.c); pics[i]->setInterceptsMouseClicks(false, false); addAndMakeVisible(*pics[i]); }
        }
        pics[0]->kick(-1), pics[1]->drum(1), pics[2]->brk(juce::String(w.x.m.brk));
        addAndMakeVisible(wave);
        wave.plain(mix(col(Role::bg), hue(Role::brk), 0.6f));
    }
    void leave(Task t) { kept().setValue("helloSeen", true); juce::MessageManager::callAsync([q = juce::Component::SafePointer<Window>(&w), t] { if (q != nullptr) { q->first.reset(); q->go(t); } }); }
    void told() { const juce::String b(w.x.m.brk); if (b.isNotEmpty() && b != shown) pics[2]->brk(shown = b); }
    void resized() override
    {
        const bool l = z.t > 0.5f;
        auto r = getLocalBounds().reduced(z.m, z.g);
        auto foot = r.removeFromBottom(juce::roundToInt(112.0f + 68.0f * z.t));
        for (int i = 0; i < 4; ++i) {
            const int a = foot.getX() + i * (foot.getWidth() + z.g) / 4, b = foot.getX() + (i + 1) * (foot.getWidth() + z.g) / 4 - z.g;
            four[i]->setBounds(a, foot.getY(), b - a, foot.getHeight());
            const auto in = four[i]->getBounds().reduced(juce::roundToInt((float) z.g * 0.8f), juce::roundToInt((float) z.g * 0.6f)).withTrimmedTop(juce::roundToInt(z.f2 * 1.5f));
            if (i < 3) pics[i]->setBounds(in); else cells = in;
        }
        r.removeFromBottom(z.g);
        const int w0 = juce::roundToInt(490.0f + 310.0f * z.t), th = juce::roundToInt(z.f1 * 1.35f * 1.2f), sh = juce::roundToInt(z.f2 * 1.3f), gap = juce::roundToInt((float) z.g * 0.95f);
        const int wh = l ? 96 : 56, bh = juce::roundToInt(z.f1 * 2.2f * 1.6f), all = th + sh + gap + wh + gap + bh + gap + z.b + z.g / 2 + juce::roundToInt(z.f4 * 1.4f);
        auto q = r.withSizeKeepingCentre(r.getWidth(), juce::jmin(r.getHeight(), all)).withWidth(w0);
        title = q.removeFromTop(th), sub = q.removeFromTop(sh);
        q.removeFromTop(gap);
        wave.setBounds(q.removeFromTop(wh));
        q.removeFromTop(gap);
        big->setBounds(q.removeFromTop(juce::jmin(bh, q.getHeight() - gap - z.b)));
        big->em = z.f1 * 2.2f;
        q.removeFromTop(gap);
        auto two = q.removeFromTop(z.b);
        for (auto* b : { fm1, bak }) { b->setBounds(two.removeFromLeft(b->wanted())); two.removeFromLeft(z.gap()); }
        q.removeFromTop(z.g / 2);
        no = q.withHeight(juce::roundToInt(z.f4 * 1.4f));
        const int f = juce::jmin(juce::roundToInt(290.0f + 170.0f * z.t), r.getHeight());
        face = { r.getRight() - f + 10, r.getCentreY() - f / 2, f, f };
    }
    void paint(juce::Graphics& g) override
    {
        painted(*this);
        g.fillAll(col(Role::bg));
        if (const auto f = lit(); f.isValid()) { g.setOpacity(0.85f); g.drawImage(f, face.translated(col(Role::bg).getPerceivedBrightness() > 0.5f ? -10 : 0, 0).toFloat(), juce::RectanglePlacement::centred); g.setOpacity(1.0f); }   // (on paper its square stops at the margin)
        text(g, "READY TO PLAY", title.toFloat(), z.f1 * 1.35f, Bold, Role::ink);
        text(g, "START: MAKE A KICK. PLAY: A BREAK LOOPS", sub.toFloat(), z.f2, Bold, soft());
        says(g, "NO FM-1? PRESS START", no.toFloat(), z);
    }
    void paintOverChildren(juce::Graphics& g) override   // (the fourth tile's picture: an empty pattern)
    {
        const auto r = cells.toFloat();
        const float cw = (r.getWidth() + 2.0f) / 32.0f, h = (r.getHeight() - 12.0f) / 4.0f;
        for (int l = 0; l < 4; ++l) for (int s = 0; s < 32; ++s) { g.setColour(mix(sheet(), col(Role::ink), s / 4 % 2 ? 0.06f : 0.13f)); g.fillRoundedRectangle(r.getX() + (float) s * cw, r.getY() + (float) l * (h + 4.0f), cw - 2.0f, h, 2.0f); }
    }
private:
    // the face: on a dark skin its light alone, in the ink, no square around it; on paper the picture as it is
    juce::Image lit()
    {
        const auto ink = col(Role::ink);
        if (col(Role::bg).getPerceivedBrightness() > 0.5f) return ui::face();
        if (mine.isValid() && mineIn == ink) return mine;
        const auto f = ui::face();
        if (! f.isValid()) return {};
        mine = f.convertedToFormat(juce::Image::ARGB), mineIn = ink;
        juce::Image::BitmapData d(mine, juce::Image::BitmapData::readWrite);
        for (int y = 0; y < d.height; ++y) for (int x = 0; x < d.width; ++x) { const auto p = d.getPixelColour(x, y); d.setPixelColour(x, y, ink.withAlpha(juce::jlimit(0.0f, 1.0f, (p.getBrightness() - 0.02f) * p.getFloatAlpha()))); }
        return mine;
    }
    juce::Image mine;
    juce::Colour mineIn;
    Window& w;
    const Measure& z;
    Big *big, *fm1, *bak, *four[4];
    std::unique_ptr<Thumb> pics[3];
    LaneWave wave;
    Board board;
    juce::Rectangle<int> title, sub, no, face, cells;
    juce::String shown;
};

// ---- the engine isn't there ----
class Window::Broken : public juce::Component
{
public:
    explicit Broken(Window& ww) : w(ww), z(ww.z), board(ww.c, *this)
    {
        setName("no engine");
        setOpaque(true);
        site = &board.add<Big>(z, juce::String("DOWNLOAD IT AGAIN"), [] { juce::URL("https://flexor-r.github.io/loaf-breaker/").launchInDefaultBrowser(); }, Big::Main);
        report = &board.add<Big>(z, juce::String("COPY WHAT TO SEND FLEXOR"), [this] { juce::SystemClipboard::copyTextToClipboard(MainMenu::report(w.proc)); w.say("COPIED: PASTE IT IN A MESSAGE", Tone::Good); });
        report->help.sentence = "Which version, which DAW, which computer, and what went wrong.";
    }
    void paint(juce::Graphics& g) override
    {
        g.fillAll(col(Role::bg));
        auto r = getLocalBounds().reduced(z.m, 0).toFloat();
        r.removeFromTop(r.getHeight() * 0.28f);
        text(g, "ITS ENGINE DIDN'T START: NO SOUND", r.removeFromTop(z.f1 * 1.8f), z.f1 * 1.2f, Bold, Role::bad);
        for (auto* l : { "A FILE THAT GOES WITH THE PLUGIN ISN'T THERE, OR IS ANOTHER VERSION'S.", "INSTALL IT AGAIN OVER THIS ONE. YOUR PROJECTS ARE SAFE." }) text(g, l, r.removeFromTop(z.f2 * 1.35f), z.f2, Semi, soft());
        r.removeFromTop((float) z.g * 2.0f + (float) z.b);
        for (auto& l : lines(w.proc.coreError(), r.getWidth(), z.f4, Medium, 3)) text(g, l, r.removeFromTop(z.f4 * 1.4f), z.f4, Medium, soft());
    }
    void resized() override
    {
        int x = z.m;
        const int y = juce::roundToInt((float) getHeight() * 0.28f + z.f1 * 1.8f + z.f2 * 2.7f) + z.g;
        for (auto* b : { site, report }) { b->setBounds(x, y, b->wanted(), z.b); x = b->getRight() + z.gap(); }
    }
private:
    Window& w;
    const Measure& z;
    Big *site, *report;
    Board board;
};

// ---- the window ----
Window::Window(P& p) : proc(p), x(p), line(std::make_unique<HelpLine>()), c { p, x, *line, *this }, hands(c), board(c, *this, P::PcModel | P::PcBeat | P::PcHist | P::PcSeq)
{
    setName("window");
    setOpaque(true);
    setWantsKeyboardFocus(true);
    setFocusContainerType(FocusContainerType::keyboardFocusContainer);
    z = Measure::of(1000, 650);
    line->nameWidth(0);
    letters = std::make_unique<Letters>(*this);
    beat = std::make_unique<Beat>(*this);
    loop = std::make_unique<Loop>(*this);
    pats = std::make_unique<Patterns>(c);            // (never seen here: its acts are)
    for (auto* k : { (juce::Component*) letters.get(), (juce::Component*) beat.get(), (juce::Component*) loop.get(), (juce::Component*) line.get() }) addAndMakeVisible(k);
    auto add = [this](const juce::String& n, const juce::String& t, const char* s, std::function<void()> f, Big::Kind k = Big::Plain) -> Big* { auto& b = board.add<Big>(z, t, std::move(f), k); b.help.name = n, b.help.sentence = s; return &b; };
    playB = add("PLAY", "PLAY", "The break loops at the tempo, with the pattern in hand.", [this] { play(); }, Big::Main);
    playB->signed_ = true, playB->sign = Icon::play, playB->help.key = { "SPACE", "PLAY, STOP" };
    tabs = &board.add<Heads>(z, taskNames(), [this](int i) { go((Task) i); });
    tabs->help = { "THE FIVE SCREENS", "One for each sound, one for what plays when, one for your FM-1.", {}, { "CLICK", "OPEN IT" }, {} };
    undoB = add("UNDO", "UNDO", "", [this] { proc.history(P::HistUndo); });
    redoB = add("REDO", "REDO", "", [this] { proc.history(P::HistRedo); });
    undoB->acts = [this] { return steps_(true); }, redoB->acts = [this] { return steps_(false); };
    undoB->help.key = { "CTRL Z", "", "RIGHT CLICK", "THE LIST" }, redoB->help.key = { "CTRL Y", "", "RIGHT CLICK", "THE LIST" };
    menuB = add("MENU", "MENU", "Projects, presets, the look, the zoom, the computer's keys, the DAW.", [this] { menu(); });
    for (int by : { -1, 1 }) {
        auto*& b = by < 0 ? left : right;
        b = add(by < 0 ? "THE PATTERN BEFORE" : "THE NEXT PATTERN", "", "It comes in at the loop's end while it plays, at once when it is stopped.", [this, by] { const int q = pats->inHand() + by; if (q >= 0 && q < 64) take({ Hand::Pattern, q }); }, Big::Bare);
        b->signed_ = true, b->sign = by < 0 ? Icon::left : Icon::right;
    }
    hot = add("+ 4X4 KICK", "+ 4X4 KICK", "A kick on every beat, in this pattern.", [this] { hands.take(Steps::Kick); hands.none(); hands.rhythm(0x1111, "4X4"); }, Big::Hot);
    keysB = add("KEYS", "KEYS", "The keys: what each plays, its slice, its effect.", [this] { today("KEYS", [](Main& m) { m.take({ Hand::Keys }); }); });
    fxB = add("FX", "FX", "The effects on everything: four places, the room.", [this] { today("FX", [](Main& m) { m.take({ Hand::Out }); m.shelf().open(Shelf::Effects); }); });
    mixB = add("MIX", "MIX", "How loud each sound is, the comp, the duck, the limiter.", [this] { today("MIX", [](Main& m) { m.take({ Hand::Out }); }); });
    kick = kickScreen(*this), pattern = patternScreen(*this);
    addChildComponent(*kick), addChildComponent(*pattern);
    hands.changed = [this] { strip(); if (at == Pattern) pattern->shown(); };
    board.told = [this](const XModel::Moved& m) { told(m); };
    x.onGesture = [&p](XModel::Ad a, int k, bool begin) { p.hostSide->hand(p.hostSide->named(a, k), begin); };
    if (proc.seen.kind == Hand::Kick) h = { Hand::Kick, proc.seen.n };
    at = proc.seen.kind == Hand::Pattern ? Pattern : Kick;
    if (! kept().getBoolValue("helloSeen", false) && ! kept().getBoolValue("importAsked", false)) { first = std::make_unique<Start>(*this); addAndMakeVisible(*first); }
    if (proc.coreError().isNotEmpty()) { broken = std::make_unique<Broken>(*this); addAndMakeVisible(*broken); }
    view = std::make_unique<XModel::View>(x, [](const XModel::Moved&) {});
    view->show(MainMenu::watched(), P::PcModel);     // (MENU: whether this project has anything of an older save)
    deskSeen = proc.desk.serial;
    controller = proc.controllerState();
    proc.desk.addChangeListener(this);
    addMouseListener(this, true);
    go(at);
}
Window::~Window()
{
    removeMouseListener(this);
    if (auto* k = Menu::now(); k != nullptr && win::floor(*this).isParentOf(k)) Menu::shut();
    if (auto* k = Ask::now(); k != nullptr && win::floor(*this).isParentOf(k)) Ask::shut();
    letGo();
    proc.desk.removeChangeListener(this);
    x.clock(false);
    hands.changed = {};
    board.told = {};
}
void Window::seen()
{
    const bool on = isShowing();
    if (on == clock) return;
    clock = on;
    x.clock(on);
    if (! on) letGo();
}
juce::Component* Window::hello() { return first.get(); }
juce::Component* Window::named(const juce::String& n)
{
    const std::pair<const char*, juce::Component*> all[] = { { "PLAY", playB }, { "TEMPO", beat.get() }, { "TABS", tabs }, { "UNDO", undoB }, { "REDO", redoB }, { "MENU", menuB }, { "NAME", letters.get() }, { "<", left }, { ">", right },
                                                             { "LOOP", loop.get() }, { "HOT", hot }, { "KEYS", keysB }, { "FX", fxB }, { "MIX", mixB } };
    for (auto& [k, q] : all) if (n == k) return q;
    return screen(at).named(n);
}

void Window::told(const XModel::Moved& m)
{
    if (m.has(P::PcSeq)) hands.told(m);
    if (m.has(P::PcBeat | P::PcModel)) {
        const bool on = x.beat.playing != 0;
        if (playB->sign != (on ? Icon::stop : Icon::play) || m.all) { playB->sign = on ? Icon::stop : Icon::play; playB->set(on ? "STOP" : "PLAY"); playB->help.name = on ? "STOP" : "PLAY"; }
        beat->refresh(), loop->beat();
    }
    if (m.has(P::PcModel)) {
        if (h.kind == Hand::Kick && x.m.kslot > 0 && x.m.kslot - 1 != h.n) { h.n = x.m.kslot - 1; proc.seen.n = h.n; kick->shown(); }   // (it went elsewhere by itself: a pattern's own, the FM-1's hand)
        if (ui::fm1SkinIs(x.m.skin)) if (auto* t = rootOf(*this)) skinChanged(*t);
        if (first != nullptr) first->told();
    }
    if (m.has(P::PcHist)) {
        const auto& q = x.hist;
        undoB->nothing(q.undo ? "" : "NOTHING TO UNDO"), redoB->nothing(q.redo ? "" : "NOTHING TO DO AGAIN");
        undoB->help.sentence = q.undo ? "It takes back: " + q.undoWhat + "." : juce::String(), redoB->help.sentence = q.redo ? "It does again: " + q.redoWhat + "." : juce::String();
        undoB->tell(), redoB->tell();
        if (redoB->isVisible() != (q.redo != 0)) resized();
        if (! histFirst && q.serial != histSaid && q.said.isNotEmpty()) say(q.said);
        histSaid = q.serial, histFirst = false;
    }
}
MenuAsk Window::steps_(bool undo)
{
    MenuAsk a;
    a.title = undo ? "UNDO, BACK TO BEFORE" : "REDO, UP TO";
    const auto l = proc.histNames(undo, 40);
    for (int i = 0; i < l.size(); ++i)
        a.items.push_back({ .text = l[i].isEmpty() ? juce::String("A CHANGE") : l[i], .right = i == 0 ? "" : juce::String(i + 1), .act = [this, undo, n = i + 1] { for (int k = 0; k < n; ++k) proc.history(undo ? P::HistUndo : P::HistRedo); } });
    if (l.isEmpty()) a.items.push_back({ .text = undo ? "NOTHING TO UNDO" : "NOTHING TO DO AGAIN", .dim = true });
    // (the whole project in two versions: one click further, as drawn)
    a.items.push_back({ .text = x.hist.ab ? "A / B: THIS IS B, HEAR A" : "A / B: THIS IS A, HEAR B", .act = [this] { proc.history(P::HistAB); }, .rule = true });
    a.items.push_back({ .text = x.hist.ab ? "A BECOMES THE SAME AS B" : "B BECOMES THE SAME AS A", .act = [this] { proc.history(P::HistCopy); }, .dim = x.hist.abSame, .why = "A AND B ARE THE SAME" });
    a.least = 260;
    return a;
}

// ---- what is in hand ----
void Window::go(Task t)
{
    if (t == Drums) { today("DRUMS", [](Main& m) { m.take({ Hand::Drum, 1 }); }); return; }
    if (t == Break) { today("BREAK", [](Main& m) { m.take({ Hand::Break }); }); return; }
    if (t == Fm1) { today("FM-1", [](Main& m) { m.take({ Hand::Fm1 }); }); return; }
    if (first != nullptr && isShowing() && ! first->isMouseButtonDown(true)) { kept().setValue("helloSeen", true); first.reset(); }
    at = t;
    tabs->show(first != nullptr ? -1 : t);
    if (t == Kick && x.m.kslot > 0) h.n = x.m.kslot - 1;
    proc.seen = { t == Kick ? Hand::Kick : Hand::Pattern, t == Kick ? h.n : 0, 0, {} };
    kick->setVisible(t == Kick), pattern->setVisible(t == Pattern);
    for (auto* s : { kick.get(), pattern.get() }) if (auto* f = s->foot()) { if (f->getParentComponent() != this) addChildComponent(*f); f->setVisible(s == &screen(t)); }
    screen(t).shown();
    strip();
    if (getWidth() > 0) resized();
    loop->look();
}
void Window::take(const Hand& to)
{
    if (to.kind == Hand::Kick) { h = { Hand::Kick, juce::jlimit(0, 19, to.n) }; kickTo(c, h.n); go(Kick); return; }
    if (to.kind == Hand::Pattern) { if (to.n >= 0 && to.n != pats->inHand()) pats->go(to.n); strip(); return; }
    if (to.kind == Hand::None) return;
    today(to.kind == Hand::Drum ? "DRUMS" : to.kind == Hand::Out ? "MIX" : to.kind == Hand::Fm1 ? "FM-1" : to.kind == Hand::Library ? "THE SOUNDS KEPT" : to.kind == Hand::Keys || to.kind == Hand::Drops ? "KEYS" : "BREAK", [to](Main& m) { m.take(to); });
}
// the strip: which pattern, how long, what it has no hit of
void Window::strip()
{
    bool none = true;
    for (int s = 0; s < hands.len(Steps::Kick); ++s) if (hands.on(Steps::Kick, s)) { none = false; break; }
    const bool ask = none && at == Kick && first == nullptr;
    const auto p = "P" + juce::String(pats->inHand() + 1);
    const auto t = ask ? "THIS KICK ISN'T IN " + p + " YET" : juce::String();
    if (hot->isVisible() != ask || tells != t) { hot->setVisible(ask); tells = t; if (getWidth() > 0) resized(); }
    if (const auto r = screen(at).role(); tabs->colour != r) tabs->colour = r, tabs->repaint();   // (one strong colour at a time: the lane's in hand)
    loop->look();
    repaint(0, getHeight() - z.strip - z.help(), getWidth(), z.strip + z.help());
}

// ---- its places ----
void Window::resized()
{
    const int W = getWidth(), H = getHeight();
    if (W < 10 || H < 10) return;
    z = Measure::of(W, H);
    const bool help_ = HelpLine::isOn();
    line->letters(z.f4);
    const int bottom = H - (help_ ? z.help() : 0), sy = bottom - z.strip;
    line->setBounds(z.m, H - z.help(), W - 2 * z.m, z.help());
    middle = { 0, z.top, W, sy - z.top };
    const int y = (z.top - z.b) / 2, gap = juce::roundToInt((float) z.g * 0.8f), lh = juce::roundToInt((float) z.top * 0.62f), lw = juce::roundToInt((float) z.top * 2.34f * 0.9f);
    letters->setBounds(z.m, (z.top - lh) / 2, lw, lh);
    int x0 = z.m + lw + juce::roundToInt((float) z.g * 1.5f), x1 = W - z.m;
    auto put = [&](juce::Component* k, int w) { k->setBounds(x0, y, w, z.b); x0 += w + gap; };
    put(playB, juce::jmax(juce::roundToInt((float) z.b * 2.28f), playB->wanted()));
    put(beat.get(), beat->wanted());
    auto from = [&](Big* k) { const int w = k->wanted(); x1 -= w; k->setBounds(x1, y, w, z.b); x1 -= gap; };
    from(menuB);
    redoB->setVisible(x.hist.redo != 0);
    if (redoB->isVisible()) from(redoB);
    from(undoB);
    const int tw = juce::jmin(tabs->wanted(), x1 - x0 - 2 * gap);
    tabs->setBounds(x0 + (x1 - x0 - tw) / 2, 0, tw, z.top);
    // the strip: which pattern at the left, KEYS FX MIX at the right, what plays between
    const int cy = sy + z.strip / 2, ah = juce::roundToInt(z.f2 * 1.3f), aw = juce::roundToInt(20.0f + 2.0f * z.t), nw = juce::roundToInt(74.0f + 44.0f * z.t);
    left->em = right->em = z.f3;
    left->setBounds(z.m, cy - ah, aw, ah), right->setBounds(z.m + aw, cy - ah, aw, ah);
    int r = W - z.m;
    for (auto* b : { mixB, fxB, keysB }) { const int w = b->wanted(); r -= w; b->setBounds(r, cy - z.b / 2, w, z.b); r -= z.g; }
    const int l0 = z.m + nw + z.g, lh2 = juce::roundToInt((float) z.strip * 0.7f);
    if (hot->isVisible()) { const int w = hot->wanted(); r -= w; hot->setBounds(r, cy - z.b / 2, w, z.b); r = W - z.m - 3 * z.g - keysB->getWidth() - fxB->getWidth() - mixB->getWidth() - juce::roundToInt(318.0f + 152.0f * z.t) - z.g; }
    const juce::Rectangle<int> mid(l0, cy - lh2 / 2, juce::jmax(20, r - l0), lh2);
    auto* f = screen(at).foot();
    loop->setVisible(f == nullptr || ! f->isVisible());
    loop->setBounds(mid);
    if (f != nullptr) f->setBounds(mid.withTop(sy).withBottom(bottom));
    for (auto* k : { (juce::Component*) kick.get(), (juce::Component*) pattern.get(), (juce::Component*) first.get(), (juce::Component*) broken.get() }) if (k != nullptr) { if (k->getBounds() == middle) k->resized(); else k->setBounds(middle); }
    if (first != nullptr) first->toFront(false);
    if (broken != nullptr) broken->toFront(false);
    line->toFront(false);
    repaint();
}
void Window::paint(juce::Graphics& g)
{
    painted(*this);
    g.fillAll(col(Role::bg));
    const int W = getWidth(), bottom = getHeight() - (HelpLine::isOn() ? z.help() : 0), sy = bottom - z.strip, cy = sy + z.strip / 2;
    g.setColour(bar());
    g.fillRect(0, 0, W, z.top);
    g.fillRect(0, sy, W, z.strip);
    const float ah = z.f2 * 1.3f;
    text(g, "P" + juce::String(pats->inHand() + 1), { (float) right->getRight() + z.f2 * 0.3f, (float) cy - ah, z.f2 * 3.0f, ah }, z.f2, Bold, Role::ink);
    const int n = hands.longest() / 16;
    text(g, juce::String(n) + (n == 1 ? " BAR" : " BARS"), { (float) z.m, (float) cy + 2.0f, z.f4 * 6.0f, z.f4 * 1.3f }, z.f4, Semi, soft());
    if (hot->isVisible()) says(g, tells, { (float) loop->getRight(), (float) cy - z.f4, (float) (hot->getX() - loop->getRight()) - z.f4 * 0.9f, z.f4 * 2.0f }, z, juce::Justification::centredRight);
}

// ---- Actions ----
void Window::say(const juce::String& s, Tone t) { line->say(s, t, t == Tone::Bad ? 9000 : 5000); }
void Window::ask(juce::Component& over, const juce::String& t, const juce::String& s, const juce::StringArray& a, std::function<void(int)> f) { Ask::open(over, t, s, a, std::move(f)); }
void Window::rename(juce::Component& over, const juce::String& now, std::function<void(juce::String)> f) { Ask::name(over, "ITS NAME", now, 24, std::move(f)); }
void Window::menu() { MainMenu::open(*this, *menuB); }
void Window::play() { press(proc, LB_PLAY); }
juce::Component& Window::sign() { return *menuB; }

void Window::changeListenerCallback(juce::ChangeBroadcaster*)
{
    const auto& d = proc.desk;
    if (deskSeen == d.serial) return;
    deskSeen = d.serial;
    if (d.text.isNotEmpty()) line->say(d.text + (d.busy() && d.percent > 0 && d.percent < 100 ? " " + juce::String(d.percent) + "%" : juce::String()), d.failed ? Tone::Bad : d.busy() ? Tone::Said : Tone::Good, d.failed ? 30000 : d.busy() ? 4000 : 9000);
}
void Window::tick()
{
    if (! held.empty() && ! hasKeyboardFocus(true)) letGo();
    if (const int s = proc.controllerState(); s != controller) {
        if (s == 2) say(proc.bufferMs() > 6.0 ? "THE FM-1 PLAYS THIS. THE DAW'S BUFFER IS " + juce::String(proc.bufferMs(), 1) + " MS: LOWER, IT ANSWERS FASTER" : juce::String("THE FM-1 PLAYS THIS"), Tone::Good);
        else if (s == 1) say(controller == 2 ? "THE FM-1 IS GONE: UNPLUGGED?" : "WAITING FOR THE FM-1", controller == 2 ? Tone::Bad : Tone::Said);
        controller = s;
    }
    // (the help switched off: its line comes over the strip's foot only when it has something to say)
    const bool on = HelpLine::isOn() || line->message().isNotEmpty() || line->now().why.isNotEmpty();
    if (line->isVisible() != on) line->setVisible(on);
}

// ---- the mouse, the keyboard ----
void Window::mouseDown(const juce::MouseEvent& e)
{
    auto* k = e.eventComponent;
    if (Menu::now() == nullptr && (! hasKeyboardFocus(true) || ! k->hasKeyboardFocus(true))) if (! dynamic_cast<juce::TextEditor*>(k)) grabKeyboardFocus();
}
void Window::letGo()
{
    const auto all = held;
    held.clear();
    for (auto& [code, a] : all) playKey(a, false);
}
bool Window::playKey(int a, bool down)
{
    const auto& k = KeyMap::get().actions()[(size_t) a];
    if (k.kind == KeyAction::White || k.kind == KeyAction::Black) { proc.send(P::CmdKey, proc.keyIndex(k.kind == KeyAction::Black, k.index), down ? 100 : 0); return true; }
    if (k.kind == KeyAction::Button && (k.index == LB_SEL || k.index == LB_REC)) { proc.send(P::CmdButton, k.index, down ? 1 : 0); return true; }
    return false;
}
bool Window::keyStateChanged(bool)
{
    bool used = false;
    for (auto i = held.begin(); i != held.end();)
        if (! juce::KeyPress::isKeyCurrentlyDown(i->first)) { const int a = i->second; i = held.erase(i); playKey(a, false); used = true; } else ++i;
    return used;
}
void Window::act(int i)
{
    const auto& k = KeyMap::get().actions()[(size_t) i];
    if (k.kind == KeyAction::Turn) { if (k.index == KeyAction::Tempo) proc.send(P::CmdTempo, 0, k.dir); else proc.breakStep(k.dir); return; }
    if (k.kind == KeyAction::Button) { if (k.index == LB_PLAY) play(); else press(proc, k.index); return; }
    switch (k.index) {
    case KeyAction::NavUndo: proc.history(P::HistUndo); break;
    case KeyAction::NavRedo: proc.history(P::HistRedo); break;
    case KeyAction::NavAB: proc.history(P::HistAB); break;
    case KeyAction::NavCopy: screen(at).copy(false); break;
    case KeyAction::NavPaste: screen(at).copy(true); break;
    case KeyAction::NavBreaks: today("ALL BREAKS", [](Main& m) { m.take({ Hand::Break }); m.shelf().open(Shelf::Breaks); m.shelf().find(); }); break;
    case KeyAction::NavPlaylist: today("YOUR PLAYLIST", [](Main& m) { m.take({ Hand::Break }); m.shelf().open(Shelf::Playlist); }); break;
    case KeyAction::NavManager: go(Fm1); break;
    case KeyAction::NavKeys: today("THE COMPUTER'S KEYS", [](Main& m) { MainMenu::keys(m); }); break;
    case KeyAction::NavFull: case KeyAction::NavBorderless: if (outside.screen) outside.screen(! outside.whole()); break;
    default: break;
    }
}
bool Window::keyPressed(const juce::KeyPress& k)
{
    using K = juce::KeyPress;
    const auto mods = k.getModifiers();
    const int code = juce::CharacterFunctions::toUpperCase((juce::juce_wchar) k.getKeyCode());
    if (k == K(K::F1Key)) { line->on(! HelpLine::isOn()); resized(); say(HelpLine::isOn() ? "THE HELP IS BACK" : "THE HELP IS OFF. F1: IT COMES BACK"); return true; }
    if (k.isKeyCode(K::tabKey)) return false;
    auto& s = screen(at);
    if (mods.isCommandDown()) {
        if (code == 'Z') { proc.history(mods.isShiftDown() ? P::HistRedo : P::HistUndo); return true; }
        if (code == 'C') return s.copy(false);
        if (code == 'V') return s.copy(true);
    }
    if (k.isKeyCode(K::escapeKey)) {
        if (s.escape()) return true;
        if (outside.whole && outside.whole()) { outside.screen(false); return true; }
        return false;
    }
    if (s.key(k)) return true;
    const int a = KeyMap::get().actionOf(k, 0);
    if (a < 0) return false;
    const auto& act_ = KeyMap::get().actions()[(size_t) a];
    if (act_.kind == KeyAction::White || act_.kind == KeyAction::Black || (act_.kind == KeyAction::Button && (act_.index == LB_SEL || act_.index == LB_REC))) {
        if (held.count(k.getKeyCode()) == 0) { held[k.getKeyCode()] = a; ++played; playKey(a, true); }
        return true;
    }
    const bool mine = (act_.kind == KeyAction::Turn && act_.index >= KeyAction::Tempo) || (act_.kind == KeyAction::Button && (act_.index == LB_PLAY || act_.index == LB_SAVE || act_.index == LB_OCTDN || act_.index == LB_OCTUP))
                      || (act_.kind == KeyAction::Nav && act_.index > KeyAction::NavSave && act_.index != KeyAction::NavScreen);
    if (! mine) return false;
    act(a);
    return true;
}

// ---- files let go over the window ----
static bool isBak(const juce::String& f) { return f.endsWithIgnoreCase(".bak"); }
bool Window::isInterestedInFileDrag(const juce::StringArray& f)
{
    for (auto& s : f) if (isBak(s) || OwnBreaks::reads(s) || Library::brings(juce::File(s))) return true;
    return false;
}
void Window::fileDragEnter(const juce::StringArray& f, int, int)
{
    const auto& s = f[0];
    line->say(isBak(s) ? "LET GO: AN FM-1'S COPY. YOU ARE ASKED WHERE IT GOES" : OwnBreaks::reads(s) ? "LET GO: A SOUND, CUT IN SLICES FOR A BREAK OF YOURS"
              : f.size() > 1 || ! juce::File(s).hasFileExtension("lbkick;lbdrum") ? "LET GO: KEPT IN YOUR LIBRARY" : "LET GO: A SOUND. YOU ARE ASKED WHERE IT GOES", Tone::Said, 1200);
}
void Window::fileDragExit(const juce::StringArray&) { line->hush(); }
void Window::filesDropped(const juce::StringArray& f, int, int) { files(f); }
void Window::files(const juce::StringArray& all)
{
    juce::StringArray sounds, ours;
    for (auto& s : all) {
        if (isBak(s)) { backupIn(juce::File(s)); return; }
        if (OwnBreaks::reads(s)) sounds.add(s); else if (Library::brings(juce::File(s))) ours.add(s);
    }
    if (! sounds.isEmpty()) { today("A BREAK OF YOURS", [sounds](Main& m) { m.files(sounds); }); return; }
    if (ours.size() == 1 && juce::File(ours[0]).hasFileExtension("lbkick;lbpreset")) { soundIn(juce::File(ours[0])); return; }
    if (ours.size() == 1 && juce::File(ours[0]).hasFileExtension("lbdrum")) { today("DRUMS", [ours](Main& m) { m.files(ours); }); return; }
    if (! ours.isEmpty()) proc.library->bring(ours, [me = juce::Component::SafePointer<Window>(this)](bool ok, const juce::String& s) { if (me != nullptr) me->say(s, ok ? Tone::Good : Tone::Bad); });
    else say("THIS ISN'T A FILE IT KNOWS: A SOUND, A KICK, A PRESET, AN FM-1'S .BAK", Tone::Bad);
}
void Window::backupIn(const juce::File& f)
{
    if (! f.existsAsFile()) return;
    Ask::open(*menuB, f.getFileName(), "All that an FM-1 had, the day it was kept. Into this project: UNDO takes it back. Onto the FM-1: what it has now is kept first.", { "INTO THIS PROJECT", "ONTO MY FM-1", "NOT NOW" },
              [me = juce::Component::SafePointer<Window>(this), f](int i) {
                  if (me == nullptr) return;
                  if (i == 0) { me->proc.desk.getFile(f); if (me->first != nullptr) me->first->leave(Kick); }
                  else if (i == 1) me->today("FM-1", [f](Main& m) { m.take({ Hand::Fm1 }); m.fm1().prepare({ Fm1Desk::Way::SendFile, 0, -1, f }); });
              });
}
void Window::soundIn(const juce::File& f)
{
    const auto me = juce::Component::SafePointer<Window>(this);
    const auto n = f.getFileNameWithoutExtension();
    auto keep = [me, f] { me->proc.library->bring(juce::StringArray(f.getFullPathName()), [me](bool ok, const juce::String& s) { if (me != nullptr) me->say(s, ok ? Tone::Good : Tone::Bad); }); };
    if (f.hasFileExtension("lbpreset")) {
        Ask::open(*tabs, n, "A whole project: its kicks, its patterns, its settings, in place of what is here. UNDO takes it back.", { "OPEN IT", "ONLY KEEP IT", "NOT NOW" }, [me, f, n, keep](int i) {
            juce::MemoryBlock b;
            if (me == nullptr) return;
            if (i == 1) keep();
            if (i == 0) { const bool ok = f.loadFileAsData(b) && me->proc.openProject(b, n); me->say(ok ? n + " IS OPEN" : n + " COULDN'T BE READ", ok ? Tone::Good : Tone::Bad); }
        });
        return;
    }
    LibSound s;
    juce::String why;
    if (! proc.library->fromFile(f, s, why)) { say(why.isNotEmpty() ? why : n + " COULDN'T BE READ", Tone::Bad); return; }
    go(Kick);
    const auto to = "KICK " + juce::String(h.n + 1);
    Ask::open(*tabs, s.name.isNotEmpty() ? s.name : n, "In the place of " + to + ", or only kept in your library. UNDO takes it back.", { "IN " + to + "'S PLACE", "ONLY KEEP IT", "NOT NOW" }, [me, s, keep](int i) {
        if (me == nullptr) return;
        if (i == 0) me->proc.library->take(s); else if (i == 1) keep();
    });
}
void Window::choose(const juce::String& title, const juce::String& what, bool save, std::function<void(juce::File)> then)
{
    chooser = std::make_unique<juce::FileChooser>(title, juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("LOAF BREAKER"), what);
    chooser->launchAsync(save ? juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting
                              : juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                         [then = std::move(then)](const juce::FileChooser& q) { if (const auto f = q.getResult(); f != juce::File()) then(f); });
}
} // namespace win::clear
