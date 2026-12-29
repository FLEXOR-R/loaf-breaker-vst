// LOAF BREAKER VST: mode X, VST-X's window over the firmware's core (XMode.h). The drawing is VST-X's (its PluginEditor
// and Panels: the look, the knobs, the selectors, the chips, the pads, the floating windows, the curves); what each
// control shows and turns is a setting of the firmware by its address (XModel.h, shared with the one window since 28 Dec 2026:
// lbcore lb_x_*), the sequencer's lanes SEQ's and BRK SEQ's (lb_seq / lb_step, lb_bseq / lb_bseq_edit),
// the pictures the firmware's own (lb_pic, lb_wave, CHAOS's view). The colours follow the VST's skin (LOAF LORD: the
// same black and bone as VST-X), the drums VST-X's (the FM-1's SEQ colours).
#include "XMode.h"
#include "PluginEditor.h"
#include "HistBar.h"
#include "Ui.h"
#include "XModel.h"
#include <cmath>
#include <cstring>
#include <map>

using namespace juce;

namespace xm {

// ---- the look: VST-X's, its neutrals the skin's ----
static Colour bg() { return ui::cur().bg; }
static Colour panel() { return ui::cur().panel; }
static Colour panel2() { return ui::cur().panel2; }
static Colour line() { return ui::cur().line; }
static Colour ink() { return ui::cur().ink; }
static Colour dim() { return ui::cur().dim; }
static Colour accent() { return ui::cur().accent; }
static const Colour KICK(255, 88, 72), SNARE(255, 180, 56), HAT(80, 204, 236), CLAP(184, 124, 255), FXC(150, 220, 120),
    LOOPC(120, 200, 120);
static Font font(float h, int w) { return w >= 2 ? ui::labelBold(h) : w == 1 ? ui::label(h) : ui::value(h); }
static String hz(double f) { return f >= 1000 ? String(f / 1000.0, f >= 10000 ? 0 : 1) + "k" : String((int) std::lround(f)); }

// ---- a setting's address ----
using Ad = lb_xaddr_t;
static Ad AD(int kind, int a, int b = 0, int c = 0) { Ad x; x.kind = (uint8_t) kind; x.a = (uint8_t) a; x.b = (uint8_t) b; x.c = (uint8_t) c; return x; }
static uint32 keyOf(Ad x) { uint32 k; std::memcpy(&k, &x, 4); return k; }
// the firmware's pages (common.c PG_*) and the kick's parts (kick.c KSECT's numbers: lb_x_parts says them)
enum { PG_HOME, PG_GEN, PG_FX, PG_GLOBAL, PG_KICK, PG_MIX, PG_SEQ, PG_PERC, PG_TRACK, PG_OVL, PG_KEQ, PG_HSET, PG_SPLIT, PG_CHAOS };
enum { KP_MIX = 0, KP_SUB = 1, KP_SUBFX = 2, KP_PUNCH = 3, KP_CLICK = 7, KP_MACRO = 9, KP_OUT = 10, KP_FX1 = 13, KP_FX2 = 14,
       KP_DISTO = 15, KP_DPLUS = 16, KP_SCREAM = 17, KP_SYNTH = 18, KP_TAIL = 28, KP_PRESET = 32, KP_PRELOW = 35, KP_PREMID = 36,
       KP_XSUB = 37, KP_PREHIGH = 38, KP_WRECK = 39, KP_EQLOW = 40, KP_EQMID = 41, KP_EQHIGH = 42, KP_MBD = 43, KP_HARM = 44,
       KP_DENV = 45, KP_WAVE = 46 };
// (25 Dec 2026, the firmware's new menus) the kick's pages of today, 64 + ui/kickpage.c's KD_*; SUB FX a setting of MORE, 96 + MR_*
enum { KD_SUB = 71, KD_DRIVE = 80, KD_DISTO, KD_SCREAM, KD_HARM, KD_WRECK, KD_XSUB, KD_LAST, KD_WAVE, KD_DENV, MR_SUBFX = 101 };
static Ad kick(int part) { return AD(1, part); }
static Ad drum(int d, int pg) { return AD(2, pg, d); }   // (d 1..3 SN HH CP; pg 0 SOUND 1 SHAPE 2 SPACE 3 PRESET ...)
static Ad page(int pg, int b = 0, int c = 0) { return AD(3, pg, b, c); }
static Ad rest(int a) { return AD(4, a); }               // (seven settings no FM-1 page turns: 0 RATIO ATTACK RELEASE DUCK ATT, 1 DRUMS SWING KICK SWITCH)

// a value as the firmware writes it ("80HZ", "3.0KHZ", "+6 DB", "0.80", "-50", "OFF") as a number; NaN: none
static double num(const String& t0)
{
    String t = t0.trim().toUpperCase();
    if (t.isEmpty() || t == "OFF" || t == "-" || t == "CLEAN") return t == "OFF" || t == "CLEAN" ? 0.0 : std::nan("");
    if (t.startsWith("M ")) t = t.substring(2);
    if (t.startsWith("X")) t = t.substring(1);
    double sign = 1.0;
    int i = 0;
    if (t[0] == '+') i = 1;
    else if (t[0] == '-') { sign = -1.0; i = 1; }
    String digits;
    for (; i < t.length(); ++i) {
        auto c = t[i];
        if ((c >= '0' && c <= '9') || c == '.') digits << String::charToString(c);
        else break;
    }
    if (digits.isEmpty()) return std::nan("");
    double v = digits.getDoubleValue() * sign;
    String rest = t.substring(i).trim();
    if (rest.startsWith("K")) v *= 1000.0;
    return v;
}

// ---- the model (28 Dec 2026: XModel, the one window's; what is mode X's own here: every address a control ever named stays read) ----
struct Model : XModel
{
    LoafBreakerEditor& ed;
    explicit Model(LoafBreakerEditor& e) : XModel(e.proc), ed(e), all(*this, [this](const Moved& t) { told(t); }) {}
    std::vector<Ad> ads;
    std::set<uint32_t> in;
    bool more = true;
    uint32_t extra = 0;                  // the pieces the open panels show besides
    View all;
    // what moved since the window last drew
    uint32_t pieces = 0, waveSerial = 0, shaperSerial = 0;
    std::set<uint64_t> turned;
    bool first = true;
    void told(const Moved& t)
    {
        first = first || t.all;
        pieces |= t.pieces;
        if (t.knobs != nullptr) turned.insert(t.knobs->begin(), t.knobs->end());
        if (t.has(P::PcWave)) ++waveSerial;
        if (t.has(P::PcShaper)) ++shaperSerial;
    }
    void drawn() { first = false; pieces = 0; turned.clear(); }
    bool moved(uint32_t p) const { return first || (pieces & p) != 0; }
    bool anyKnob() const { return first || ! turned.empty(); }

    void at(Ad a) { if (in.insert(adKey(a)).second) { ads.push_back(a); more = true; } }
    String name(Ad a, int k) { at(a); return XModel::name(a, k); }
    String val(Ad a, int k) { at(a); return XModel::val(a, k); }
    float norm(Ad a, int k) { at(a); return XModel::norm(a, k); }
    double numv(Ad a, int k) { return num(val(a, k)); }
    struct Opts { bool have; const StringArray& v; };
    Opts options(Ad a, int k)
    {
        static const StringArray none;
        at(a);
        const auto* l = list(a, k);
        return { l != nullptr, l != nullptr ? l->v : none };
    }
    int curIndex(Ad a, int k) { return index(a, k); }
    void setIndex(Ad a, int k, int target, int) { set(a, k, target); }
    void show(uint32_t p) { if (p != extra) { extra = p; more = true; } }
    double again = 0.0;                  // (an edit drawn before the core said it: read again a moment after, had it been refused)
    void poll()
    {
        if (more) { more = false; all.show(ads, P::PcModel | P::PcBeat | P::PcSeq | P::PcBseq | P::PcWave | P::PcLevels | P::PcView << 3 | P::PcParts * 15u | extra); }
        if (again != 0.0 && Time::getMillisecondCounterHiRes() > again) { again = 0.0; reread(P::PcSeq | P::PcBseq); }
        XModel::poll();
        // (the places, where the panels look for them)
        seq.bstep = beat.bstep, seq.bar64 = beat.bar64;
        for (int l = 0; l < 5; ++l) bseq.head[l] = (decltype(bseq.head[l] + 0)) beat.bseq[l];
        page[3].ch_step = beat.chaos;
    }
    const lb_view_t& roles = page[3];
    void key(bool black, int i, bool down) { ed.key(black, i, down); }
};

// ---- the controls ----

// a knob: its name under it, its value; dragged up / down a value at a time (its values' count sets the spacing), a
// double or right click: every value in a list. An empty name: nothing there (the firmware's knob does nothing)
struct Knob : Component
{
    Model& m;
    Ad a;
    int k;
    String label;
    Colour col;
    bool bip;
    std::function<void()> onTurn;
    Knob(Model& mm, Ad ad, int kk, String nm = {}, Colour c = KICK, bool bipolar = false)
        : m(mm), a(ad), k(kk), label(std::move(nm)), col(c), bip(bipolar) { m.at(a); setRepaintsOnMouseActivity(true); }
    ~Knob() override { letGo(); }
    bool held = false;                   // (29 Dec 2026: let go only if it was taken, and always then: its name can come, or go, between the two, the window can shut)
    void letGo() { if (std::exchange(held, false)) m.end(a, k); }
    int startIdx = -1, sent = 0;
    float y0 = 0;
    bool active() { return m.name(a, k).isNotEmpty(); }
    String shownName() { return label.isNotEmpty() ? label : m.name(a, k); }
    void paint(Graphics& g) override
    {
        const bool on = active();
        auto r = getLocalBounds();
        auto txt = r.removeFromBottom(28);
        auto kr = r.toFloat().reduced(4);
        const float sz = jmin(kr.getWidth(), kr.getHeight()), rad = sz / 2;
        auto c = kr.getCentre();
        const float a0 = -2.35f, a1 = 2.35f;
        g.setColour(panel2());
        g.fillEllipse(c.x - rad, c.y - rad, sz, sz);
        const float ar = rad - 3;
        Path track;
        track.addCentredArc(c.x, c.y, ar, ar, 0, a0, a1, true);
        g.setColour(line());
        g.strokePath(track, PathStrokeType(3.0f, PathStrokeType::curved, PathStrokeType::rounded));
        float pos = on ? m.norm(a, k) : -1.0f;
        if (pos >= 0.0f) {
            const float ang = a0 + pos * (a1 - a0), from = bip ? 0.0f : a0;
            Path v;
            v.addCentredArc(c.x, c.y, ar, ar, 0, jmin(from, ang), jmax(from, ang), true);
            g.setColour(col);
            g.strokePath(v, PathStrokeType(3.0f, PathStrokeType::curved, PathStrokeType::rounded));
            Point<float> tip(c.x + (ar - 6) * std::sin(ang), c.y - (ar - 6) * std::cos(ang));
            g.setColour(ink());
            g.drawLine(Line<float>(c.getPointOnCircumference(rad * 0.15f, ang), tip), 2.0f);
        }
        g.setColour(on ? ink() : dim().withAlpha(0.5f));
        g.setFont(font(13, 1));
        g.drawText(shownName(), txt.removeFromTop(14), Justification::centred, false);
        g.setColour(isMouseOverOrDragging() ? accent() : dim());
        g.setFont(font(12, 0));
        g.drawText(on ? m.val(a, k) : String("-"), txt, Justification::centred, false);
    }
    void mouseDown(const MouseEvent& e) override
    {
        if (! active()) return;
        const auto o = m.options(a, k);
        if (e.mods.isPopupMenu()) { listMenu(); return; }
        letGo();
        held = true;
        m.begin(a, k);
        startIdx = o.have ? m.curIndex(a, k) : -1;
        sent = 0;
        y0 = e.position.y;
    }
    void mouseDrag(const MouseEvent& e) override
    {
        if (! held || ! active()) return;
        const auto o = m.options(a, k);
        const float dy = y0 - e.position.y + (e.position.x - (float) e.getMouseDownX()) * 0.5f;
        const float px = o.have && o.v.size() > 1 ? jlimit(3.0f, 22.0f, 240.0f / (float) o.v.size()) : 8.0f;
        const bool act = o.have && o.v.size() < 2;   // (MAKE, MUTATE, RESET: each 24 points of the drag does it once; as a list of one value it stayed dead)
        const int want = (int) std::floor(dy / (act ? 24.0f : px) + 0.5f);
        if (o.have && startIdx < 0 && sent == 0 && ! act) startIdx = m.curIndex(a, k);   // (its list came since the click)
        if (act) {
            if (want != sent) { m.turn(a, k, want > sent ? 1 : -1); sent = want; if (onTurn) onTurn(); }
        } else if (o.have && startIdx >= 0) {
            const int target = jlimit(0, o.v.size() - 1, startIdx + want), from = jlimit(0, o.v.size() - 1, startIdx + sent);
            if (target != from) { m.setIndex(a, k, target, from); sent = target - startIdx; if (onTurn) onTurn(); repaint(); }
        } else if (want != sent) {
            m.step(a, k, want - sent);
            sent = want;
            if (onTurn) onTurn();
        }
    }
    void mouseUp(const MouseEvent&) override { letGo(); }
    void mouseDoubleClick(const MouseEvent&) override { if (active()) listMenu(); }
    void listMenu()
    {
        const auto o = m.options(a, k);
        if (! o.have) {                  // (28 Dec 2026: the first click showed nothing: shown when it comes)
            m.whenListed(a, k, [sp = SafePointer<Knob>(this)] { if (sp && sp->isShowing()) sp->listMenu(); });
            return;
        }
        PopupMenu pm;
        if (o.v.size() < 2) {
            pm.addItem(1, shownName() + ": ONCE");
            pm.showMenuAsync(PopupMenu::Options().withTargetComponent(this), [this, sp = SafePointer<Knob>(this)](int r) { if (sp && r) { m.turn(a, k, 1); if (onTurn) onTurn(); } });
            return;
        }
        const int cur = m.curIndex(a, k);
        for (int i = 0; i < o.v.size(); ++i) pm.addItem(i + 1, o.v[i], true, i == cur);
        pm.showMenuAsync(PopupMenu::Options().withTargetComponent(this).withMaximumNumColumns(4), [this, cur, sp = SafePointer<Knob>(this)](int r) {
            if (sp && r > 0) { m.setIndex(a, k, r - 1, cur); if (onTurn) onTurn(); }
        });
    }
};

// ◀ name ▶
struct Selector : Component
{
    std::function<String()> text;
    std::function<void(int)> step;
    std::function<void()> click;         // (the middle clicked: a list)
    String label;
    int labelW = 48;
    void paint(Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour(panel2());
        g.fillRoundedRectangle(r, 4);
        g.setColour(line());
        g.drawRoundedRectangle(r.reduced(0.5f), 4, 1);
        auto in = getLocalBounds().reduced(8, 0);
        g.setColour(dim());
        g.setFont(font(13, 1));
        g.drawText(CharPointer_UTF8("\xe2\x97\x80"), in.removeFromLeft(20), Justification::centred, false);
        g.drawText(CharPointer_UTF8("\xe2\x96\xb6"), in.removeFromRight(20), Justification::centred, false);
        if (label.isNotEmpty()) {
            g.setFont(font(12, 1));
            g.drawText(label, in.removeFromLeft(labelW), Justification::centredLeft, false);
        }
        g.setColour(ink());
        g.setFont(font(17, 2));
        g.drawText(text ? text() : String(), in, Justification::centred, true);
    }
    void mouseDown(const MouseEvent& e) override
    {
        const bool mid = click && e.x > 26 + labelW && e.x < getWidth() - 26;
        if (mid) click();
        else if (step) step(e.x < getWidth() / 2 ? -1 : 1);
        repaint();
    }
};
static void bindSel(Selector& s, Model& m, Ad a, int k, const String& label, bool detents = false)
{
    m.at(a);
    s.label = label;
    s.text = [&m, a, k] { return m.val(a, k); };
    s.step = [&m, a, k, detents](int d) { if (detents) m.turn(a, k, d); else m.step(a, k, d); };
}

struct Pad : Component
{
    String name;
    Colour col = Colours::white;
    bool toggle = false;
    std::function<void(bool)> changed;
    std::function<bool()> lit;
    std::function<void()> menu;
    int small = 16;
    bool down = false;
    void paint(Graphics& g) override
    {
        const bool on = down || (lit && lit());
        auto r = getLocalBounds().toFloat().reduced(1);
        g.setColour(on ? col : panel2());
        g.fillRoundedRectangle(r, 5);
        g.setColour(on ? col : line());
        g.drawRoundedRectangle(r, 5, 1.5f);
        g.setColour(on ? bg() : ink());
        g.setFont(font((float) small, 2));
        g.drawText(name, getLocalBounds(), Justification::centred, false);
    }
    void mouseDown(const MouseEvent& e) override
    {
        if (e.mods.isPopupMenu()) { if (menu) menu(); return; }
        if (toggle) { if (changed) changed(! (lit && lit())); }
        else { down = true; if (changed) changed(true); }
        repaint();
    }
    void mouseUp(const MouseEvent&) override
    {
        if (! toggle && down) { down = false; if (changed) changed(false); }
        repaint();
    }
};

// a small button that opens a window (PRE EQ, CROSS ...): lit while it is open
struct Chip : Component
{
    String text;
    Colour col = Colours::white;
    std::function<void()> onClick;
    std::function<bool()> lit;
    void paint(Graphics& g) override
    {
        const bool on = lit && lit(), over = isMouseOver();
        auto r = getLocalBounds().toFloat().reduced(0.5f);
        g.setColour(on ? col : panel2());
        g.fillRoundedRectangle(r, r.getHeight() * 0.5f);
        g.setColour(on ? col : over ? ink() : line());
        g.drawRoundedRectangle(r, r.getHeight() * 0.5f, 1.3f);
        g.setColour(on ? bg() : ink());
        ui::fitText(g, text, getLocalBounds().toFloat().reduced(6.0f, 0.0f), font(14, 2));
    }
    void mouseUp(const MouseEvent& e) override { if (getLocalBounds().contains(e.getPosition()) && onClick) onClick(); }
    void mouseEnter(const MouseEvent&) override { repaint(); }
    void mouseExit(const MouseEvent&) override { repaint(); }
};

// a titled group (the KICK editor's cards)
struct Card : Component
{
    String title;
    Colour col;
    Card(String t, Colour c) : title(std::move(t)), col(c) {}
    void paint(Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour(panel2().withAlpha(0.6f));
        g.fillRoundedRectangle(r, 6);
        g.setColour(col);
        g.fillRect(r.getX() + 8, r.getY() + 8, 3.0f, 14.0f);
        g.setColour(ink());
        g.setFont(font(15, 2));
        g.drawText(title, (int) r.getX() + 17, (int) r.getY() + 4, getWidth() - 24, 22, Justification::centredLeft, false);
    }
};

// a window over the plugin's: a title bar to drag it by, a cross to close it
struct FloatPanel : Component
{
    static constexpr int headH = 34;
    String title;
    Colour col;
    std::unique_ptr<Component> content;
    ComponentDragger dragger;
    ComponentBoundsConstrainer keepIn;
    bool dragging = false;
    std::function<void()> onClose;
    FloatPanel(String t, Colour c, std::unique_ptr<Component> b) : title(std::move(t)), col(c), content(std::move(b))
    {
        addAndMakeVisible(*content);
        setSize(content->getWidth() + 16, content->getHeight() + headH + 10);
        keepIn.setMinimumOnscreenAmounts(60, 120, 60, 120);
    }
    Rectangle<int> closeBox() const { return { getWidth() - 38, 3, 32, 28 }; }
    void paint(Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        for (int i = 6; i > 0; --i) {
            g.setColour(Colours::black.withAlpha(0.06f * (float) i));
            g.drawRoundedRectangle(r.reduced((float) (6 - i) * 0.5f), 10, (float) i);
        }
        g.setColour(panel());
        g.fillRoundedRectangle(r.reduced(1), 9);
        g.setColour(line());
        g.drawRoundedRectangle(r.reduced(1), 9, 1.5f);
        auto head = Rectangle<float>(1, 1, r.getWidth() - 2, (float) headH);
        g.setColour(panel2());
        g.fillRoundedRectangle(head, 9);
        g.fillRect(head.withTrimmedTop(12));
        g.setColour(col);
        g.fillRect(12.0f, 9.0f, 4.0f, 17.0f);
        g.setColour(ink());
        g.setFont(font(19, 2));
        g.drawText(title, 24, 1, getWidth() - 80, headH, Justification::centredLeft, false);
        auto cb = closeBox().toFloat();
        g.setColour(dim());
        g.drawLine(cb.getCentreX() - 6, cb.getCentreY() - 6, cb.getCentreX() + 6, cb.getCentreY() + 6, 2.0f);
        g.drawLine(cb.getCentreX() + 6, cb.getCentreY() - 6, cb.getCentreX() - 6, cb.getCentreY() + 6, 2.0f);
    }
    void resized() override { content->setTopLeftPosition(8, headH + 2); }
    void mouseDown(const MouseEvent& e) override
    {
        toFront(true);
        dragging = e.y < headH && ! closeBox().contains(e.getPosition());
        if (dragging) dragger.startDraggingComponent(this, e);
    }
    void mouseDrag(const MouseEvent& e) override { if (dragging) dragger.dragComponent(this, e, &keepIn); }
    void mouseUp(const MouseEvent& e) override
    {
        if (! dragging && closeBox().contains(e.getPosition()) && onClose) onClose();
        dragging = false;
    }
};

// a box of knobs and pictures laid out by its own resized
struct Box : Component
{
    OwnedArray<Component> owned;
    std::function<void(Box&)> layout;
    ~Box() override { layout = nullptr; }
    template <class T> T* add(T* c) { owned.add(c); addAndMakeVisible(c); return c; }
    void resized() override { if (layout) layout(*this); }
};

// a part's four knobs in a row (those with a name), its title over them
struct PartRow : Component
{
    Model& m;
    Ad a;
    String title;
    Colour col;
    OwnedArray<Knob> ks;
    PartRow(Model& mm, Ad ad, String t, Colour c, const std::vector<int>& which = { 0, 1, 2, 3 })
        : m(mm), a(ad), title(std::move(t)), col(c)
    {
        for (int k : which) addAndMakeVisible(ks.add(new Knob(m, a, k, {}, col)));
    }
    void resized() override
    {
        auto r = getLocalBounds().withTrimmedTop(title.isNotEmpty() ? 18 : 0);
        const int w = ks.isEmpty() ? 0 : r.getWidth() / ks.size();
        for (int i = 0; i < ks.size(); ++i) ks[i]->setBounds(r.getX() + i * w, r.getY(), w - 2, r.getHeight());
    }
    void paint(Graphics& g) override
    {
        if (title.isEmpty()) return;
        g.setColour(col);
        g.fillRect(0.0f, 3.0f, 3.0f, 12.0f);
        g.setColour(dim());
        g.setFont(font(12, 2));
        g.drawText(title, 8, 0, getWidth() - 8, 18, Justification::centredLeft, false);
    }
};

// ---- the curves (VST-X's pictures, their values the firmware's) ----

// a picture that redraws 24 times a second when what it shows changed (a signature of the texts it reads)
struct Curve : Component, private Timer
{
    Model& m;
    explicit Curve(Model& mm) : m(mm) { startTimerHz(24); }
    virtual int64 signature() = 0;
    int64 last = 0;
    void timerCallback() override { const auto s = signature(); if (s != last) { last = s; repaint(); } }
    int64 sig(std::initializer_list<std::pair<Ad, int>> ks)
    {
        uint64 h = 1469598103934665603ULL;   // (unsigned: it goes round)
        for (auto& [a, k] : ks) h = (h ^ (uint64) m.val(a, k).hashCode64()) * 1099511628211ULL;
        return (int64) h;
    }
    static float fx(Rectangle<float> r, double f) { return r.getX() + r.getWidth() * (float) (std::log(f / 20.0) / std::log(1000.0)); }
    static double xf(Rectangle<float> r, float x) { return 20.0 * std::pow(1000.0, (double) ((x - r.getX()) / r.getWidth())); }
    static void freqGrid(Graphics& g, Rectangle<float> r, float dbRange)
    {
        g.setColour(bg());
        g.fillRoundedRectangle(r.expanded(4, 4), 5);
        g.setFont(font(11, 1));
        const bool narrow = r.getWidth() < 320;
        int k = 0;
        for (double f : { 20.0, 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0, 20000.0 }) {
            const float x = fx(r, f);
            g.setColour(line());
            g.fillRect(x, r.getY(), 1.0f, r.getHeight());
            const bool decade = k++ % 3 == 0;
            if (narrow && ! decade) continue;
            g.setColour(dim());
            g.drawText(hz(f), (int) x - 20, (int) r.getBottom() + 1, 40, 12, Justification::centred, false);
        }
        if (dbRange > 0)
            for (float db = -dbRange; db <= dbRange + 0.1f; db += dbRange / 2) {
                const float y = r.getCentreY() - db / dbRange * r.getHeight() * 0.5f;
                g.setColour(std::abs(db) < 0.01f ? dim().withAlpha(0.6f) : line());
                g.fillRect(r.getX(), y, r.getWidth(), 1.0f);
                g.setColour(dim());
                g.drawText((db > 0 ? "+" : "") + String((int) db), (int) r.getX() - 24, (int) y - 6, 20, 12, Justification::centredRight, false);
            }
    }
};

// an EQ: the PRE EQ's three bells or the KICK EQ's shelf, bell, shelf (the firmware's sums, as the VST's cards draw
// them), each band's point dragged (sideways its frequency, up and down its gain: the nearest of their values)
struct EqView : Curve
{
    struct Band { Ad a; int kind; Colour col; const char* name; };   // (kind 0 bell, 1 low shelf, 2 high shelf; knobs 0 DB
                                                                     // 1 FREQ 2 Q, the KICK EQ's 3 LEVEL)
    std::vector<Band> bands;
    bool post;                           // the KICK EQ (shelves, LEVEL)
    float range;
    std::function<void(Graphics&, Rectangle<float>)> overlay;
    int held = -1;
    EqView(Model& mm, bool kickEq) : Curve(mm), post(kickEq), range(kickEq ? 12.0f : 18.0f)
    {
        if (post) bands = { { kick(KP_EQLOW), 1, HAT, "LOW" }, { kick(KP_EQMID), 0, SNARE, "MID" }, { kick(KP_EQHIGH), 2, CLAP, "HIGH" } };
        else bands = { { kick(KP_PRELOW), 0, HAT, "LOW" }, { kick(KP_PREMID), 0, SNARE, "MID" }, { kick(KP_PREHIGH), 0, CLAP, "HIGH" } };
        for (auto& b : bands) { m.at(b.a); m.options(b.a, 0); m.options(b.a, 1); m.options(b.a, 2); }
    }
    int64 signature() override
    {
        uint64 h = (uint64) (held + 7);
        for (auto& b : bands) h = h * 31 + (uint64) sig({ { b.a, 0 }, { b.a, 1 }, { b.a, 2 }, { b.a, 3 } });
        return (int64) h;
    }
    Rectangle<float> area() const { return getLocalBounds().toFloat().reduced(10, 8).withTrimmedBottom(14).withTrimmedLeft(22); }
    float db(const Band& b) { const double v = m.numv(b.a, 0); return std::isnan(v) ? 0.0f : (float) v; }
    float fr(const Band& b) { const double v = m.numv(b.a, 1); return std::isnan(v) || v < 10 ? 1000.0f : (float) v; }
    float qq(const Band& b) { const double v = m.numv(b.a, 2); return std::isnan(v) || v < 0.1 ? 0.8f : (float) v; }
    float bandDb(const Band& b, float f)
    {
        const float d = db(b), h = fr(b), q = qq(b);
        if (std::abs(d) < 0.01f) return 0.0f;
        if (b.kind == 0) {
            if (! post) return d / (1.0f + std::pow(q * (f / h - h / f), 2.0f));   // (kick.c's PRE EQ bells, as the VST draws them)
            const float a = std::pow(10.0f, d / 40.0f), w = f / h, w2 = w * w, bb = (1.0f - w2) * (1.0f - w2);
            const float nu = bb + (w * a / q) * (w * a / q), de = bb + (w / (a * q)) * (w / (a * q));
            return 10.0f * std::log10(nu / jmax(1e-9f, de));
        }
        const float a = std::pow(10.0f, d / 40.0f), w = f / h, w2 = w * w, aq = a * w2 / (q * q);
        const float lo = (a - w2) * (a - w2) + aq, hi = (1.0f - a * w2) * (1.0f - a * w2) + aq;
        const float nu = a * a * (b.kind == 1 ? lo : hi), de = b.kind == 1 ? hi : lo;
        return 10.0f * std::log10(nu / jmax(1e-9f, de));
    }
    float level() { if (! post) return 0.0f; const String t = m.val(bands[0].a, 3); const double v = num(t); return t.containsIgnoreCase("DB") && ! std::isnan(v) ? (float) v : 0.0f; }
    float dbY(float d) const { auto r = area(); return r.getCentreY() - d / range * r.getHeight() * 0.5f; }
    Point<float> handle(const Band& b) { return { fx(area(), fr(b)), dbY(jlimit(-range, range, db(b))) }; }
    void paint(Graphics& g) override
    {
        auto r = area();
        freqGrid(g, r, range);
        if (overlay) overlay(g, r);
        const int N = (int) r.getWidth();
        const float lv = level();
        for (auto& b : bands) {
            Path p;
            for (int i = 0; i <= N; i += 2) {
                const float f = (float) xf(r, r.getX() + (float) i), y = dbY(jlimit(-range * 1.2f, range * 1.2f, bandDb(b, f)));
                if (i == 0) p.startNewSubPath(r.getX(), y); else p.lineTo(r.getX() + (float) i, y);
            }
            g.setColour(b.col.withAlpha(0.45f));
            g.strokePath(p, PathStrokeType(1.3f));
        }
        Path sum;
        for (int i = 0; i <= N; ++i) {
            const float f = (float) xf(r, r.getX() + (float) i);
            float d = lv;
            for (auto& b : bands) d += bandDb(b, f);
            const float y = dbY(jlimit(-range * 1.2f, range * 1.2f, d));
            if (i == 0) sum.startNewSubPath(r.getX(), y); else sum.lineTo(r.getX() + (float) i, y);
        }
        Path fill = sum;
        fill.lineTo(r.getRight(), dbY(0)); fill.lineTo(r.getX(), dbY(0)); fill.closeSubPath();
        g.setColour(accent().withAlpha(0.08f));
        g.fillPath(fill);
        g.setColour(accent());
        g.strokePath(sum, PathStrokeType(2.2f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setFont(font(12, 2));
        for (size_t bi = 0; bi < bands.size(); ++bi) {
            auto& b = bands[bi];
            auto h = handle(b);
            const bool on = (int) bi == held;
            g.setColour(b.col);
            g.fillEllipse(h.x - (on ? 9.0f : 7.0f), h.y - (on ? 9.0f : 7.0f), on ? 18.0f : 14.0f, on ? 18.0f : 14.0f);
            g.setColour(bg());
            g.drawEllipse(h.x - 7, h.y - 7, 14, 14, 1.5f);
            String t = String(b.name) + "  " + m.val(b.a, 0) + "  " + m.val(b.a, 1) + "  Q " + m.val(b.a, 2);
            g.setColour(on ? ink() : b.col);
            const float ty = h.y < r.getCentreY() ? h.y + 10 : h.y - 24;
            g.drawText(t, (int) jlimit(r.getX(), r.getRight() - 190, h.x - 95), (int) ty, 190, 14, Justification::centred, false);
        }
        g.setColour(dim());
        g.setFont(font(11, 1));
        g.drawText("DRAG A POINT  -  DOUBLE CLICK: 0 DB", r.withTrimmedLeft(4).withHeight(14), Justification::topLeft, false);
    }
    // the nearest value of a knob's list to a number (its list read once)
    int nearest(Ad a, int k, double want)
    {
        const auto o = m.options(a, k);
        if (! o.have) return -1;
        int best = -1;
        double bd = 1e30;
        for (int i = 0; i < o.v.size(); ++i) {
            const double v = num(o.v[i]);
            if (std::isnan(v)) continue;
            const double d = k == 1 ? std::abs(std::log(jmax(1.0, v) / jmax(1.0, want))) : std::abs(v - want);
            if (d < bd) { bd = d; best = i; }
        }
        return best;
    }
    void mouseDown(const MouseEvent& e) override
    {
        held = -1;
        float best = 22;
        for (size_t i = 0; i < bands.size(); ++i) {
            const float d = handle(bands[i]).getDistanceFrom(e.position);
            if (d < best) { best = d; held = (int) i; }
        }
        repaint();
    }
    void mouseDrag(const MouseEvent& e) override
    {
        if (held < 0) return;
        auto& b = bands[(size_t) held];
        auto r = area();
        const double f = xf(r, jlimit(r.getX(), r.getRight(), e.position.x));
        const double d = (r.getCentreY() - e.position.y) / (r.getHeight() * 0.5f) * range;
        const int fi = nearest(b.a, 1, f), di = nearest(b.a, 0, d), fc = m.curIndex(b.a, 1), dc = m.curIndex(b.a, 0);
        if (fi >= 0 && fc >= 0 && fi != fc) m.setIndex(b.a, 1, fi, fc);
        if (di >= 0 && dc >= 0 && di != dc) m.setIndex(b.a, 0, di, dc);
        repaint();
    }
    void mouseUp(const MouseEvent&) override { held = -1; repaint(); }
    void mouseDoubleClick(const MouseEvent& e) override
    {
        mouseDown(e);
        if (held >= 0) {
            auto& b = bands[(size_t) held];
            const int di = nearest(b.a, 0, 0.0), dc = m.curIndex(b.a, 0);
            if (di >= 0 && dc >= 0) m.setIndex(b.a, 0, di, dc);
        }
        held = -1;
    }
};

// the kick drawn: its sound itself, played unheard and looked at (28 Dec 2026: XModel's pictures; as long as it lasts, it was cut at 400 ms), a
// click hears it; a drum alike
struct SoundPic : Component
{
    Model& m;
    int what;                            // 0 the kick, 1..3 SN HH CP
    bool small;
    int ms = 400;
    std::shared_ptr<const Model::P::Pic> pic;
    XModel::View view;
    SoundPic(Model& mm, int w, bool compact) : m(mm), what(w), small(compact), view(mm, [this](const XModel::Moved& t) { if (t.pics) got(); }) { ask(); }
    Model::P::PicAsk want() const
    {
        Model::P::PicAsk a;
        a.of = what == 0 ? a.InHand : a.Drum;
        a.i = what, a.ms = ms, a.n = small ? 280 : 600;
        return a;
    }
    void ask() { view.pictures({ want() }); }
    void got()
    {
        const auto p = m.pic(want());
        if (p == nullptr) return;
        if (p != pic) { pic = p; repaint(); }
        const int fit = jlimit(200, 3200, (p->len * 23 / 20 + 49) / 50 * 50);   // (its tail and a little more)
        const int to = p->len >= p->ms ? jmin(3200, p->ms * 2) : p->len < p->ms * 3 / 4 ? fit : ms;
        if (to != ms) { ms = to; ask(); }
    }
    void paint(Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour(bg());
        g.fillRoundedRectangle(r, 5);
        const Colour col = what == 0 ? KICK : what == 1 ? SNARE : what == 2 ? HAT : CLAP;
        auto pr = r.reduced(small ? 4.0f : 8.0f, small ? 4.0f : 6.0f).withTrimmedBottom(small ? 0.0f : 14.0f);
        const float cy = pr.getCentreY(), amp = pr.getHeight() * 0.48f;
        const int len = pic != nullptr ? pic->ms : ms;
        g.setFont(font(11, 1));
        const double secs = len / 1000.0, stepMs = secs > 2.4 ? 500 : secs > 1.2 ? 250 : secs > 0.5 ? 100 : 50;
        for (double t = 0; t <= len; t += stepMs) {
            const float x = pr.getX() + pr.getWidth() * (float) (t / jmax(1.0, (double) len));
            g.setColour(line());
            g.fillRect(x, pr.getY(), 1.0f, pr.getHeight());
            if (! small) { g.setColour(dim()); g.drawText(String((int) t) + " ms", jlimit(0, getWidth() - 50, (int) x - 25), (int) pr.getBottom() + 1, 50, 12, Justification::centred, false); }
        }
        g.setColour(line());
        g.fillRect(pr.getX(), cy, pr.getWidth(), 1.0f);
        if (pic != nullptr) {
            const int n = pic->n;
            const float w = jmax(1.0f, pr.getWidth() / (float) n), full = 0.96f / jmax(0.05f, pic->peak);   // (as high as there is room: its shape, not its level)
            g.setColour(col.withAlpha(0.9f));
            for (int i = 0; i < n; ++i) {
                const float* c = pic->c.data() + i * 5;
                const float x = pr.getX() + pr.getWidth() * (float) i / (float) n, hi = jlimit(-1.0f, 1.0f, c[1] * full) * amp, lo = jlimit(-1.0f, 1.0f, c[0] * full) * amp;
                g.fillRect(x, cy - hi, w, jmax(1.0f, hi - lo));
            }
        }
        if (! small) {
            g.setColour(dim());
            g.setFont(font(11, 1));
            g.drawText("ITS SOUND  -  CLICK: HEAR IT", pr.reduced(6, 4), Justification::bottomRight, false);
        }
    }
    void mouseDown(const MouseEvent&) override { m.proc.hear(what); }
};

// the distortion's curve: DISTO's wavetable as the FM-1's WT page draws it (lb_wt, at DISTO's drive, the firmware's 0.9.129;
// D+ TYPE is a place in it), a sine through it; SCAN set: the curve at the hit dimmed behind
static float wtAt(const std::vector<float>& v, float x)
{
    if (v.size() < 2) return x;
    const float f = jlimit(0.0f, 1.0f, (x + 1.0f) * 0.5f) * (float) (v.size() - 1);
    const int i = jmin((int) f, (int) v.size() - 2);
    return v[(size_t) i] + (v[(size_t) i + 1] - v[(size_t) i]) * (f - (float) i);
}
struct ShaperCurve : Curve
{
    using Curve::Curve;
    int64 signature() override { return sig({ { kick(KP_WAVE), 0 }, { kick(KP_WAVE), 1 }, { kick(KP_WAVE), 2 }, { kick(KP_WAVE), 3 }, { kick(KP_DISTO), 0 } }) ^ (int64) m.shaperSerial; }
    void paint(Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour(bg());
        g.fillRoundedRectangle(r, 5);
        const std::vector<float> wy(std::begin(m.shaper.y), std::end(m.shaper.y));
        const std::vector<float> wa(std::begin(m.shaper.hit), std::end(m.shaper.hit));
        const bool scan = wa.size() == wy.size() && wa != wy;
        const Colour col = m.shaper.on ? KICK : dim();
        auto a = r.reduced(10);
        const float half = jmin(a.getWidth() * 0.24f, a.getHeight() * 0.5f) - 2;
        auto c = Rectangle<float>(a.getX(), a.getY(), half * 2, half * 2).withCentre({ a.getX() + half + 2, a.getCentreY() });
        g.setColour(line());
        g.fillRect(c.getCentreX(), c.getY(), 1.0f, c.getHeight());
        g.fillRect(c.getX(), c.getCentreY(), c.getWidth(), 1.0f);
        auto curve = [&](const std::vector<float>& v) {
            Path p;
            for (int i = 0; i <= 200; ++i) {
                const float x = -1.0f + 2.0f * (float) i / 200.0f, y = jlimit(-1.1f, 1.1f, wtAt(v, x));
                const float px = c.getX() + c.getWidth() * (float) i / 200.0f, py = c.getCentreY() - y * c.getHeight() * 0.5f;
                if (i == 0) p.startNewSubPath(px, py); else p.lineTo(px, py);
            }
            return p;
        };
        if (scan) { g.setColour(dim().withAlpha(0.6f)); g.strokePath(curve(wa), PathStrokeType(1.2f)); }
        g.setColour(col);
        g.strokePath(curve(wy), PathStrokeType(2.2f));
        g.setColour(dim());
        g.setFont(font(11, 1));
        g.drawText(m.shaper.on ? "IN" : "DISTO OFF", c.withTrimmedTop(c.getHeight() - 14), Justification::bottomRight, false);
        g.drawText(String(m.shaper.table) + "  " + String(m.shaper.place), c.withHeight(14), Justification::topLeft, false);
        auto w = Rectangle<float>(c.getRight() + 14, a.getY(), a.getRight() - c.getRight() - 14, a.getHeight());
        if (w.getWidth() < 30) return;
        g.setColour(line());
        g.fillRect(w.getX(), w.getCentreY(), w.getWidth(), 1.0f);
        Path in, out;
        for (int i = 0; i <= 160; ++i) {
            const float ph = (float) i / 160.0f, x = 0.9f * std::sin(2.0f * MathConstants<float>::pi * ph);
            const float px = w.getX() + w.getWidth() * ph;
            const float yi = w.getCentreY() - x * w.getHeight() * 0.45f, yo = w.getCentreY() - jlimit(-1.1f, 1.1f, wtAt(wy, x)) * w.getHeight() * 0.45f;
            if (i == 0) { in.startNewSubPath(px, yi); out.startNewSubPath(px, yo); } else { in.lineTo(px, yi); out.lineTo(px, yo); }
        }
        g.setColour(dim());
        g.strokePath(in, PathStrokeType(1.2f));
        g.setColour(col);
        g.strokePath(out, PathStrokeType(2.0f));
        g.setColour(dim());
        g.drawText("A SINE THROUGH IT", w.withHeight(14), Justification::topLeft, false);
    }
};

// the SUB SPLIT: the lows round the distortion, the rest through it; X FREQ dragged
struct SubCurve : Curve
{
    using Curve::Curve;
    int64 signature() override { return sig({ { kick(KP_XSUB), 0 } }); }
    Rectangle<float> area() const { return getLocalBounds().toFloat().reduced(10, 8).withTrimmedBottom(14).withTrimmedLeft(22); }
    void paint(Graphics& g) override
    {
        auto r = area();
        freqGrid(g, r, 24);
        const double x0v = m.numv(kick(KP_XSUB), 0);
        const bool off = std::isnan(x0v) || x0v < 30;
        const double x0 = off ? 30.0 : x0v;
        Path lo, hi;
        for (int i = 0; i <= (int) r.getWidth(); ++i) {
            const double f = xf(r, r.getX() + (float) i), w = f / x0;
            const double dl = -10.0 * std::log10(1.0 + std::pow(w, 8.0));   // (LR4: two Butterworths)
            const double lin = std::pow(10.0, dl / 20.0), dh = 20 * std::log10(jmax(1e-6, std::abs(1.0 - lin)));
            const float yl = r.getCentreY() - (float) jlimit(-24.0, 24.0, dl) / 24.0f * r.getHeight() * 0.5f;
            const float yh = r.getCentreY() - (float) jlimit(-24.0, 24.0, dh) / 24.0f * r.getHeight() * 0.5f;
            if (i == 0) { lo.startNewSubPath(r.getX(), yl); hi.startNewSubPath(r.getX(), yh); } else { lo.lineTo(r.getX() + (float) i, yl); hi.lineTo(r.getX() + (float) i, yh); }
        }
        if (! off) {
            g.setColour(HAT);
            g.strokePath(lo, PathStrokeType(2.0f));
            g.setColour(KICK);
            g.strokePath(hi, PathStrokeType(2.0f));
            g.setColour(ink());
            g.fillRect(fx(r, x0) - 1, r.getY(), 2.0f, r.getHeight());
        }
        g.setFont(font(12, 2));
        g.setColour(off ? dim() : ink());
        g.drawText(off ? String("OFF: ALL OF THE KICK THROUGH THE DISTORTION") : "SPLIT AT " + m.val(kick(KP_XSUB), 0), r.reduced(6, 4), Justification::topLeft, false);
        if (! off) {
            g.setColour(HAT); g.drawText("LOWS: ROUND IT, CLEAN", r.reduced(6, 4), Justification::bottomLeft, false);
            g.setColour(KICK); g.drawText("THE REST: THROUGH IT", r.reduced(6, 4), Justification::bottomRight, false);
        }
    }
    void mouseDown(const MouseEvent& e) override { mouseDrag(e); }
    void mouseDrag(const MouseEvent& e) override
    {
        const Ad a = kick(KP_XSUB);
        const auto o = m.options(a, 0);
        if (! o.have) return;
        const double f = xf(area(), e.position.x);
        int best = 0;
        double bd = 1e30;
        for (int i = 0; i < o.v.size(); ++i) {
            const double v = num(o.v[i]);
            const double d = std::isnan(v) || v < 30 ? (f < 34 ? 0.0 : 1e20) : std::abs(std::log(v / f));
            if (d < bd) { bd = d; best = i; }
        }
        const int cur = m.curIndex(a, 0);
        if (cur >= 0 && best != cur) m.setIndex(a, 0, best, cur);
        repaint();
    }
};

// the body's harmonics: the 2nd to 5th as bars, dragged up or down
struct HarmBars : Curve
{
    using Curve::Curve;
    int64 signature() override { return sig({ { kick(KP_HARM), 0 }, { kick(KP_HARM), 1 }, { kick(KP_HARM), 2 }, { kick(KP_HARM), 3 } }); }
    float v(int k) { const double x = m.numv(kick(KP_HARM), k); return std::isnan(x) ? 0.0f : (float) x / 100.0f; }
    void paint(Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour(bg());
        g.fillRoundedRectangle(r, 5);
        auto a = r.reduced(8, 10);
        const float bw = a.getWidth() / 5.0f, cy = a.getCentreY();
        g.setColour(line());
        g.fillRect(a.getX(), cy, a.getWidth(), 1.0f);
        g.setColour(KICK.withAlpha(0.5f));
        g.fillRect(a.getX() + 4, a.getY(), bw - 8, cy - a.getY());   // (the fundamental, as it is)
        static const char* N[5] = { "1", "2", "3", "4", "5" };
        for (int i = 0; i < 5; ++i) {
            const float x = a.getX() + (float) i * bw;
            if (i > 0) {
                const float h = v(i - 1) * (a.getHeight() * 0.5f);
                g.setColour(h >= 0 ? KICK : HAT);
                g.fillRect(x + 4, jmin(cy, cy - h), bw - 8, std::abs(h));
            }
            g.setColour(dim());
            g.setFont(font(10, 1));
            g.drawText(N[i], (int) x, (int) a.getBottom() - 10, (int) bw, 12, Justification::centred, false);
        }
    }
    void mouseDown(const MouseEvent& e) override { mouseDrag(e); }
    void mouseDrag(const MouseEvent& e) override
    {
        auto a = getLocalBounds().toFloat().reduced(8, 10);
        const int i = jlimit(0, 4, (int) ((e.position.x - a.getX()) / (a.getWidth() / 5.0f)));
        if (i == 0) return;
        const Ad ad = kick(KP_HARM);
        const auto o = m.options(ad, i - 1);
        if (! o.have) return;
        const double want = jlimit(-100.0, 100.0, (a.getCentreY() - e.position.y) / (a.getHeight() * 0.5f) * 100.0);
        int best = 0;
        double bd = 1e30;
        for (int j = 0; j < o.v.size(); ++j) {
            const double x = num(o.v[j]);
            const double d = std::abs((std::isnan(x) ? 0.0 : x) - want);
            if (d < bd) { bd = d; best = j; }
        }
        const int cur = m.curIndex(ad, i - 1);
        if (cur >= 0 && cur != best) m.setIndex(ad, i - 1, best, cur);
        repaint();
    }
};

// ---- the break: its waveform (the firmware's own, lb_wave), its slices and their roles K S H (the Slice Map's) ----
static Colour roleCol(int j) { return j == 0 ? KICK : j == 1 ? SNARE : HAT; }
struct BreakView : Component
{
    Model& m;
    explicit BreakView(Model& mm) : m(mm) {}
    static constexpr int roleH = 39;
    int held = -1;
    int nslices() const { return jmax(1, (int) m.wave.slices.size()); }
    int sliceAt(float x) const { return jlimit(0, nslices() - 1, (int) (x / (float) getWidth() * (float) nslices())); }
    void paint(Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour(panel());
        g.fillRoundedRectangle(r, 6);
        const int ns = nslices(), cols = (int) m.wave.mm.size() / 2;
        const float w = r.getWidth(), wh = r.getHeight() - roleH, cy = wh * 0.5f + 8, amp = (wh - 26) * 0.5f, sw = w / (float) ns;
        const int bstep = m.seq.bstep;
        const int snd = bstep >= 0 ? jlimit(0, ns - 1, bstep * ns / 32) : -1;
        if (snd >= 0) { g.setColour(accent().withAlpha(0.08f)); g.fillRect((float) snd * sw, 0.0f, sw, wh); }
        if (held >= 0) { g.setColour(accent().withAlpha(0.2f)); g.fillRect((float) held * sw, 0.0f, sw, wh); }
        if (cols > 0) {
            float scale = 0.05f;
            for (int i = 0; i < cols; ++i) scale = jmax(scale, std::abs(m.wave.mm[(size_t) i * 2]), std::abs(m.wave.mm[(size_t) i * 2 + 1]));
            for (int x = 0; x < (int) w; ++x) {
                const int c = jlimit(0, cols - 1, x * cols / jmax(1, (int) w));
                const float lo = m.wave.mm[(size_t) c * 2] / scale, hi = m.wave.mm[(size_t) c * 2 + 1] / scale;
                g.setColour(ink().withAlpha(0.85f));
                g.fillRect((float) x, cy - hi * amp, 1.0f, jmax(1.0f, (hi - lo) * amp));
            }
        }
        g.setFont(font(11, 1));
        const int every = ns > 64 ? 4 : ns > 32 ? 2 : 1;
        for (int k = 0; k < ns; ++k) {
            const float x = (float) k * sw;
            g.setColour(k % 4 == 0 ? dim() : line());
            g.fillRect(x, 16.0f, 1.0f, wh - 16);
            if (k % every == 0) {
                g.setColour(k == snd ? accent() : k % 4 == 0 ? ink() : dim());
                g.drawText(String(k + 1), Rectangle<float>(x + 2, 1, sw * (float) every, 14), Justification::centredLeft, false);
            }
        }
        if (bstep >= 0) { g.setColour(Colours::white); g.fillRect((float) bstep / 32.0f * w - 1, 16.0f, 2.0f, wh - 16); }
        static const char* RN[3] = { "K", "S", "H" };
        for (int j = 0; j < 3; ++j) {
            const float y = wh + (float) j * 13.0f;
            for (int k = 0; k < ns; ++k) {
                auto c = Rectangle<float>((float) k * sw + 1, y + 1, sw - 2, 11);
                const bool on = k < m.roles.nsl && (m.roles.role[k] >> j & 1);
                g.setColour(on ? roleCol(j) : panel2());
                g.fillRoundedRectangle(c, 2);
                if (on && sw > 10) { g.setColour(bg()); g.setFont(font(10, 2)); g.drawText(RN[j], c, Justification::centred, false); }
            }
        }
    }
    void mouseDown(const MouseEvent& e) override
    {
        if (e.position.y >= (float) getHeight() - roleH) return;   // (the roles: the firmware hears them, read only)
        held = sliceAt(e.position.x);
        m.key(false, held % 16, true);
        repaint();
    }
    void mouseDrag(const MouseEvent& e) override
    {
        if (held < 0) return;
        const int s = sliceAt(e.position.x);
        if (s != held) { m.key(false, held % 16, false); held = s; m.key(false, held % 16, true); repaint(); }
    }
    void mouseUp(const MouseEvent&) override { if (held >= 0) m.key(false, held % 16, false); held = -1; repaint(); }
};

// BREAK MIX: the break in its roles' colours at the levels MIX › BRK MIX gives them
struct BreakMixView : Curve
{
    using Curve::Curve;
    int64 signature() override { return sig({ { page(PG_MIX, 5), 0 }, { page(PG_MIX, 5), 1 }, { page(PG_MIX, 5), 2 }, { page(PG_MIX, 5), 3 } }) + (int64) m.waveSerial; }
    void paint(Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour(bg());
        g.fillRoundedRectangle(r, 5);
        const int cols = (int) m.wave.mm.size() / 2, ns = jmax(1, (int) m.wave.slices.size());
        if (cols <= 0) return;
        auto a = r.reduced(6);
        const float cy = a.getCentreY(), amp = a.getHeight() * 0.46f;
        float gain[3];
        for (int j = 0; j < 3; ++j) { const double d = m.numv(page(PG_MIX, 5), j); gain[j] = std::isnan(d) ? 1.0f : (float) std::pow(10.0, d / 20.0); }
        if (m.val(page(PG_MIX, 5), 0).trim() == "OFF") gain[0] = 0.0f;
        if (m.val(page(PG_MIX, 5), 1).trim() == "OFF") gain[1] = 0.0f;
        if (m.val(page(PG_MIX, 5), 2).trim() == "OFF") gain[2] = 0.0f;
        const bool act = m.val(page(PG_MIX, 5), 3).trim() != "OFF";
        float scale = 0.05f;
        for (int i = 0; i < cols; ++i) scale = jmax(scale, std::abs(m.wave.mm[(size_t) i * 2 + 1]));
        for (int x = 0; x < (int) a.getWidth(); ++x) {
            const int c = jlimit(0, cols - 1, x * cols / jmax(1, (int) a.getWidth())), s = jlimit(0, ns - 1, x * ns / jmax(1, (int) a.getWidth()));
            const uint8_t rl = s < m.roles.nsl ? m.roles.role[s] : 0;
            int j = rl & 2 ? 1 : rl & 1 ? 0 : rl & 4 ? 2 : -1;   // (a snare's first, then a kick's, then a hat's: as the firmware)
            const float gg = act && j >= 0 ? gain[j] : 1.0f;
            const float hi = m.wave.mm[(size_t) c * 2 + 1] / scale * gg, lo = m.wave.mm[(size_t) c * 2] / scale * gg;
            g.setColour(j >= 0 ? roleCol(j) : dim());
            g.fillRect(a.getX() + (float) x, cy - jmin(1.4f, hi) * amp, 1.0f, jmax(1.0f, (jmin(1.4f, hi) - jmax(-1.4f, lo)) * amp));
        }
        g.setColour(dim());
        g.setFont(font(11, 1));
        g.drawText(act ? "EACH SLICE AT ITS ROLE'S LEVEL" : "WHEN OFF: THE BREAK AS IT IS", a.reduced(4), Justification::topLeft, false);
    }
};

// CHAOS: the loop's 32 steps as written and as CHAOS plays them this loop (the firmware's own peek)
struct ChaosView : Curve
{
    using Curve::Curve;
    int64 signature() override
    {
        uint64 h = (uint64) (m.roles.ch_step + 1);
        for (int k = 0; k < 32; ++k) h = h * 131 + (uint64) (m.roles.ch_heard[k] * 7 + m.roles.ch_rev[k] * 3 + m.roles.ch_rat[k] + m.roles.ch_plain[k] * 11);
        return (int64) h;
    }
    void paint(Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour(bg());
        g.fillRoundedRectangle(r, 5);
        auto a = r.reduced(8, 22);
        const float cw = a.getWidth() / 32.0f;
        g.setFont(font(11, 2));
        g.setColour(dim());
        g.drawText(m.roles.ch_on ? "CHAOS: THIS LOOP, STEP BY STEP (THE OLD SLICE ABOVE)" : "CHAOS OFF: THE STEPS AS WRITTEN", r.reduced(8, 3).withHeight(16), Justification::topLeft, false);
        for (int k = 0; k < 32; ++k) {
            auto c = Rectangle<float>(a.getX() + (float) k * cw + 1, a.getY(), cw - 2, a.getHeight());
            const int s = m.roles.ch_heard[k], p = m.roles.ch_plain[k];
            const uint8_t rl = s >= 0 && s < m.roles.nsl ? m.roles.role[s] : 0;
            const int j = rl & 2 ? 1 : rl & 1 ? 0 : rl & 4 ? 2 : -1;
            const bool changed = s != p;
            g.setColour(s < 0 ? panel2() : (j >= 0 ? roleCol(j) : ink()).withAlpha(changed ? 1.0f : 0.45f));
            g.fillRoundedRectangle(c.withTrimmedTop(16), 3);
            if (k == m.roles.ch_step) { g.setColour(Colours::white); g.drawRoundedRectangle(c.withTrimmedTop(16), 3, 2); }
            g.setColour(bg());
            if (s >= 0) g.drawText(String(s + 1), c.withTrimmedTop(16), Justification::centred, false);
            if (m.roles.ch_rev[k]) g.drawText(CharPointer_UTF8("\xe2\x97\x80"), c.withTrimmedTop(16), Justification::topLeft, false);
            if (m.roles.ch_rat[k] > 1) {
                g.setColour(bg());
                for (int d = 0; d < m.roles.ch_rat[k]; ++d) g.fillEllipse(c.getX() + 3 + (float) d * 5, c.getBottom() - 7, 3, 3);
            }
            if (changed && p >= 0) { g.setColour(dim()); g.drawText(String(p + 1), c.withHeight(14), Justification::centred, false); }
        }
    }
};

// CROSS, DUCK: a gain over time after a kick; FILTER: the break's DJ filter and the drums'
struct GainCurve : Curve
{
    enum What { CROSS, DUCK, FILTER };
    What what;
    GainCurve(Model& mm, What w) : Curve(mm), what(w) {}
    int64 signature() override
    {
        if (what == CROSS) return sig({ { page(PG_MIX, 6), 0 }, { page(PG_MIX, 6), 1 }, { page(PG_MIX, 6), 2 } });
        if (what == DUCK) return sig({ { page(PG_MIX, 3), 0 }, { page(PG_MIX, 3), 1 } });
        return sig({ { page(PG_HOME), 1 }, { page(PG_HOME), 2 }, { page(PG_MIX, 2), 3 } });
    }
    // the DJ filters' text as the firmware writes it: "OFF", "LP 340HZ", "HP 1.2K"
    static bool djOf(const String& t, bool& low, double& f)
    {
        const String u = t.toUpperCase();
        low = u.contains("LP") || u.contains("LOW");
        f = num(u.fromFirstOccurrenceOf(" ", false, false));
        return (u.contains("LP") || u.contains("HP") || u.contains("LOW") || u.contains("HIGH")) && ! std::isnan(f) && f > 0;
    }
    static double depth(const String& a) { const double v = num(a); return std::isnan(v) ? 0.0 : jlimit(0.0, 1.0, v / 100.0); }   // ("OFF"; "": not read yet)
    static double filt(double f, double fc, bool low, double q)
    {
        const double w = f / fc, w2 = w * w;
        const double den = std::sqrt((1 - w2) * (1 - w2) + (w / q) * (w / q));
        return 20 * std::log10((low ? 1.0 : w2) / jmax(1e-9, den));
    }
    void paint(Graphics& g) override
    {
        auto full = getLocalBounds().toFloat();
        if (what == FILTER) {
            auto r = full.reduced(10, 8).withTrimmedBottom(14).withTrimmedLeft(22);
            freqGrid(g, r, 24);
            const double reso = jlimit(0.0, 100.0, std::isnan(m.numv(page(PG_MIX, 2), 3)) ? 0.0 : m.numv(page(PG_MIX, 2), 3));
            auto draw = [&](const String& t, Colour c, double q, const char* nm, int row) {
                bool low; double fc;
                Path p;
                const bool on = djOf(t, low, fc);
                for (int i = 0; i <= (int) r.getWidth(); ++i) {
                    const double fr = xf(r, r.getX() + (float) i), d = on ? filt(fr, fc, low, q) : 0.0;
                    const float y = r.getCentreY() - (float) jlimit(-24.0, 24.0, d) / 24.0f * r.getHeight() * 0.5f;
                    if (i == 0) p.startNewSubPath(r.getX(), y); else p.lineTo(r.getX() + (float) i, y);
                }
                g.setColour(c);
                g.strokePath(p, PathStrokeType(2.0f));
                g.setFont(font(12, 2));
                g.drawText(String(nm) + "  " + t, r.reduced(6, 4).translated(0, (float) row * 15), Justification::topLeft, false);
            };
            draw(m.val(page(PG_HOME), 1), accent(), 0.7 + reso / 25.0, "BREAK", 0);
            draw(m.val(page(PG_HOME), 2), HAT, 0.8, "DRUMS", 1);
            return;
        }
        auto r = full.reduced(10, 8).withTrimmedBottom(14);
        g.setColour(bg());
        g.fillRoundedRectangle(full, 5);
        const double span = 300.0;   // ms shown after the kick
        double amt = 0, len = 30, ret = 20;
        if (what == CROSS) {
            const String a = m.val(page(PG_MIX, 6), 0);
            amt = depth(a);
            len = std::isnan(m.numv(page(PG_MIX, 6), 1)) ? 30.0 : m.numv(page(PG_MIX, 6), 1);
            ret = std::isnan(m.numv(page(PG_MIX, 6), 2)) ? 20.0 : m.numv(page(PG_MIX, 6), 2);
        } else {
            const String a = m.val(page(PG_MIX, 3), 0);
            amt = depth(a);
            len = 0.0;
            ret = std::isnan(m.numv(page(PG_MIX, 3), 1)) ? 75.0 : m.numv(page(PG_MIX, 3), 1);
        }
        g.setColour(line());
        for (double t = 0; t <= span; t += 50) {
            const float x = r.getX() + r.getWidth() * (float) (t / span);
            g.fillRect(x, r.getY(), 1.0f, r.getHeight());
            g.setColour(dim());
            g.setFont(font(11, 1));
            g.drawText(String((int) t) + " ms", jlimit(0, getWidth() - 50, (int) x - 25), (int) r.getBottom() + 1, 50, 12, Justification::centred, false);
            g.setColour(line());
        }
        Path p;
        for (int i = 0; i <= (int) r.getWidth(); ++i) {
            const double t = span * i / r.getWidth();
            double gn = 1.0;
            if (t < len) gn = 1.0 - amt;
            else if (t < len + ret) { const double u = (t - len) / jmax(1.0, ret); gn = 1.0 - amt * (1.0 - u * u * (3 - 2 * u)); }
            const float y = r.getBottom() - (float) gn * r.getHeight();
            if (i == 0) p.startNewSubPath(r.getX(), y); else p.lineTo(r.getX() + (float) i, y);
        }
        g.setColour(what == CROSS ? KICK : accent());
        g.strokePath(p, PathStrokeType(2.2f));
        g.setColour(dim());
        g.setFont(font(12, 2));
        g.drawText(what == CROSS ? "THE KICK UNDER THE SNARE: ITS ATTACK, THEN BACK" : "THE BREAK UNDER THE KICK, THEN BACK", r.reduced(6, 4), Justification::topLeft, false);
    }
};

// the master: the loudness as measured on the output (shown only), the peaks
struct MasterView : Component, private Timer
{
    Model& m;
    explicit MasterView(Model& mm) : m(mm) { startTimerHz(10); }
    std::vector<float> s;
    void timerCallback() override { s.push_back(m.proc.lufsS.load()); if (s.size() > 300) s.erase(s.begin()); repaint(); }
    void paint(Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour(bg());
        g.fillRoundedRectangle(r, 5);
        auto a = r.reduced(10, 22);
        for (int db = -30; db <= 0; db += 6) {
            const float y = a.getY() + a.getHeight() * (float) (-db) / 30.0f;
            g.setColour(line());
            g.fillRect(a.getX(), y, a.getWidth(), 1.0f);
            g.setColour(dim());
            g.setFont(font(10, 1));
            g.drawText(String(db), (int) a.getRight() - 24, (int) y - 12, 24, 12, Justification::centredRight, false);
        }
        Path p;
        for (size_t i = 0; i < s.size(); ++i) {
            const float x = a.getX() + a.getWidth() * (float) i / 300.0f, y = a.getY() + a.getHeight() * jlimit(0.0f, 1.0f, -s[i] / 30.0f);
            if (i == 0) p.startNewSubPath(x, y); else p.lineTo(x, y);
        }
        g.setColour(accent());
        g.strokePath(p, PathStrokeType(2.0f));
        auto fmt = [](float x) { return x > -98 ? String(x, 1) : String("-"); };
        g.setColour(ink());
        g.setFont(font(13, 2));
        g.drawText("LUFS S " + fmt(m.proc.lufsS.load()) + "   M " + fmt(m.proc.lufsM.load()) + "   INT " + fmt(m.proc.lufsI.load()) +
                       "   TRUE PEAK " + fmt(m.proc.tpDb.load()), r.reduced(10, 3).withHeight(18), Justification::topLeft, false);
    }
    void mouseDown(const MouseEvent&) override { m.proc.loudResetWanted.store(true); }
};

// ---- the pattern: the break's lane (SEQ's), BRK SEQ's five lanes and the four drums together, as VST-X's grid ----
static const char* const ROW_NAME[10] = { "BREAK", "B.KICK", "B.SNARE", "B.HAT", "B.LOOP", "B.FX", "KICK", "SNARE", "HAT", "CLAP" };
static Colour rowCol(int r)
{
    static const Colour C[10] = { Colour(230, 226, 214), KICK, SNARE, HAT, LOOPC, FXC, KICK, SNARE, HAT, CLAP };
    return C[jlimit(0, 9, r)];
}
struct SeqGrid : Component, private Timer
{
    Model& m;
    explicit SeqGrid(Model& mm) : m(mm) { startTimerHz(30); }
    static constexpr int NR = 10, labelW = 150;
    int page = 0;                        // steps 1-32, 33-64
    int selRow = 6, selCol = 0;          // the step the inspector shows
    int paintRow = -1;
    bool paintOn = false;
    std::vector<int> painted;
    int brkStep = -1, brkSent = 0;
    bool brkMoved = false;
    float y0 = 0;
    std::function<void()> selChanged;
    int64 last = 0;
    void timerCallback() override        // (28 Dec 2026: drawn when what it shows changed, not 30 times a second)
    {
        auto h = [](const auto& x, int64 v) { auto* b = reinterpret_cast<const uint8*>(&x); for (size_t i = 0; i < sizeof x; ++i) v = (int64) (((uint64) v ^ b[i]) * 1099511628211ULL); return v; };
        const int own[5] = { page, selRow, selCol, paintRow, brkStep };
        const int64 now = h(own, h(m.seq, h(m.bseq, 7)));
        if (now != last) { last = now; repaint(); }
    }
    float rowH() const { return (float) getHeight() / (float) NR; }
    float colW() const { return (float) (getWidth() - labelW) / 32.0f; }
    Rectangle<float> cell(int r, int c) const
    {
        const float cw = colW(), x = (float) labelW + (float) c * cw + (float) (c / 4) * 0.0f;
        return { x + 1.0f, (float) r * rowH() + 2.0f, cw - 2.0f, rowH() - 4.0f };
    }
    int lane(int r) const { return r >= 6 ? r - 6 : r >= 1 ? r - 1 : -1; }   // (a drum 0..3, or a BRK SEQ lane 0..4)
    int laneLen(int r) const
    {
        if (r == 0) return 32;
        if (r <= 5) return jlimit(1, 64, m.bseq.n[r - 1]);
        return jlimit(1, 4, m.seq.bars[r - 6]) * 16;
    }
    bool on(int r, int s) const
    {
        if (r == 0) return m.seq.brk[s & 31][0] != 0;
        if (r <= 5) return s < 64 && m.bseq.st[r - 1][s] != 0;
        return (m.seq.mask[r - 6][(s >> 4) & 3] >> (s & 15) & 1) != 0;
    }
    int headOf(int r) const
    {
        if (r == 0) return m.seq.playing ? m.seq.bstep : -1;
        if (r <= 5) return m.bseq.head[r - 1];
        if (! m.seq.playing) return -1;
        const int len = laneLen(r);
        return len > 0 ? m.seq.bar64 % len : -1;
    }
    void paint(Graphics& g) override
    {
        g.setColour(panel());
        g.fillRoundedRectangle(getLocalBounds().toFloat(), 6);
        const float rh = rowH();
        for (int r = 0; r < NR; ++r) {
            const float y = (float) r * rh;
            const Colour col = rowCol(r);
            if (r == 6) { g.setColour(line()); g.fillRect(6.0f, y - 1, (float) getWidth() - 12, 2.0f); }
            // the label: its name, what it plays, its length < >
            auto lab = Rectangle<float>(4, y + 2, (float) labelW - 8, rh - 4);
            const bool alive = r == 0 || r >= 6 || ! m.bseq.off;
            g.setColour(r == selRow ? panel2().brighter(0.15f) : panel2());
            g.fillRoundedRectangle(lab, 3);
            g.setColour(col);
            g.fillRect(lab.getX(), lab.getY(), 3.0f, lab.getHeight());
            g.setColour(alive ? ink() : dim());
            g.setFont(font(13, 2));
            g.drawText(ROW_NAME[r], lab.withTrimmedLeft(8), Justification::centredLeft, false);
            g.setColour(dim());
            g.setFont(font(11, 1));
            String info = r == 0 ? String(m.seq.brkname) : r >= 6 ? String(m.seq.snd[r - 6]) : String();
            g.drawText(info, lab.withTrimmedLeft(56).withTrimmedRight(46), Justification::centredLeft, true);
            if (r > 0) {
                auto ln = lab.withLeft(lab.getRight() - 46);
                g.setColour(ink());
                g.drawText(CharPointer_UTF8("\xe2\x97\x80"), ln.removeFromLeft(12), Justification::centred, false);
                g.drawText(CharPointer_UTF8("\xe2\x96\xb6"), ln.removeFromRight(12), Justification::centred, false);
                g.drawText(String(laneLen(r)), ln, Justification::centred, false);
            }
            const int len = laneLen(r), head = headOf(r);
            for (int c = 0; c < 32; ++c) {
                const int s = page * 32 + c;
                auto rc = cell(r, c);
                const bool inLen = r == 0 ? true : s < len;
                const bool isOn = inLen && on(r, r == 0 ? (s & 31) : s);
                Colour base = (c / 4) % 2 ? panel2() : panel2().brighter(0.06f);
                if (! inLen) base = base.withAlpha(0.35f);
                g.setColour(isOn ? (alive ? col : col.withAlpha(0.4f)) : base);
                g.fillRoundedRectangle(rc, 2.5f);
                const bool kept = inLen && ! isOn && r >= 6 && (m.seq.sb[r - 6][s] != 0 || (r == 6 && m.seq.note[s]) || (r == 8 && m.seq.hopen[s & 31]));
                if (kept) g.beginTransparencyLayer(0.4f);   // (a step off keeps its settings: dimmed, as the FM-1's SEQ)
                if ((isOn || kept) && r >= 6) {
                    const uint8_t sb = m.seq.sb[r - 6][s];
                    const int hits = (sb & 3) + 1;
                    g.setColour(bg().withAlpha(0.7f));
                    for (int h = 1; h < hits; ++h) g.fillRect(rc.getX() + rc.getWidth() * (float) h / (float) hits, rc.getY() + 2, 1.5f, rc.getHeight() - 4);
                    if (((sb >> 2) & 7) != 0) g.fillRect(rc.withTrimmedTop(rc.getHeight() * 0.6f));
                    if ((sb >> 5) != 0) { g.setColour(Colours::white); g.fillRect(rc.getX() + 2, rc.getY() + 1, 3.0f, 3.0f); }
                    if (r == 8 && s < 64 && m.seq.hopen[s & 31]) { g.setColour(bg()); g.setFont(font(10, 2)); g.drawText("OH", rc, Justification::centred, false); }
                    if (r == 6 && m.seq.note[s]) { g.setColour(Colours::white); g.fillRect(rc.getX() + 2, rc.getCentreY() - (float) m.seq.note[s] * 0.5f, rc.getWidth() - 4, 1.5f); }
                }
                if (kept) g.endTransparencyLayer();
                if (isOn && r == 0) {
                    const int v = m.seq.brk[s & 31][0];
                    g.setColour(bg());
                    g.setFont(font(11, 2));
                    g.drawText(v == 1 ? String("L") : String(v - 1), rc, Justification::centred, false);
                }
                if (isOn && r == 5 && s < 64) {
                    g.setColour(bg());
                    g.setFont(font(10, 2));
                    g.drawText(String(m.bseq.mark[s], 2), rc, Justification::centred, false);
                }
                if (head >= 0 && (r == 0 ? head == (s & 31) : head == s)) {
                    g.setColour(isOn ? Colours::black.withAlpha(0.3f) : Colours::white.withAlpha(0.12f));
                    g.fillRoundedRectangle(rc, 2.5f);
                    g.setColour(Colours::white);
                    g.drawRoundedRectangle(rc, 2.5f, 1.6f);
                }
                if (r == selRow && s == selCol) { g.setColour(accent()); g.drawRoundedRectangle(rc.expanded(1), 3, 1.2f); }
            }
            // where the FM-1's ALGORITHM is (SEQ's lane, BRK SEQ's row): framed as on the classic window
            const bool fm1 = (r == 0 && m.seq.lane <= 1) || (r >= 6 && m.seq.lane >= 2 && (m.seq.lane - 2) / 4 == r - 6)
                             || (r >= 1 && r <= 5 && m.bseq.row < 20 && m.bseq.row / 4 == r - 1);
            if (fm1) { g.setColour(accent().withAlpha(0.5f)); g.drawRoundedRectangle(lab.expanded(1), 3, 1.0f); }
        }
        for (int c = 0; c <= 32; c += 4) {
            g.setColour(c % 16 == 0 ? dim() : line());
            g.fillRect((float) labelW + (float) c * colW() - 0.5f, 0.0f, 1.0f, (float) getHeight());
        }
    }
    void select(int r, int s) { selRow = r; selCol = s; if (selChanged) selChanged(); }
    void mouseDown(const MouseEvent& e) override
    {
        const int r = jlimit(0, NR - 1, (int) (e.position.y / rowH()));
        if (e.position.x < (float) labelW) {
            if (r > 0 && e.position.x > (float) labelW - 50) {
                const int d = e.position.x < (float) labelW - 27 ? -1 : 1;
                if (r <= 5) m.proc.bseqEdit(4, r - 1, d);
                else m.proc.step(3, r - 6, 0, 3, d);
            } else if (r >= 6) m.proc.hear(r - 6);
            else if (r >= 1 && r <= 5 && e.position.x < 50) m.proc.bseqEdit(5, 0, 0);
            selRow = r;
            return;
        }
        const int c = jlimit(0, 31, (int) ((e.position.x - (float) labelW) / colW())), s = page * 32 + c;
        select(r, r == 0 ? (s & 31) : s);
        if (e.mods.isPopupMenu()) return;
        if (r == 0) {
            brkStep = s & 31;
            brkSent = 0;
            brkMoved = false;
            y0 = e.position.y;
            if (! on(0, brkStep)) { m.proc.step(4, 0, brkStep, 0, 1); brkMoved = true; }
            return;
        }
        if (s >= laneLen(r)) return;
        paintRow = r;
        paintOn = ! on(r, s);
        painted = { s };
        flip(r, s);
    }
    void flip(int r, int s)
    {
        if (r <= 5) m.proc.bseqEdit(1, r - 1, s);
        else { m.proc.step(1, r - 6, s, 0, 0); m.seq.mask[r - 6][(s >> 4) & 3] ^= (uint16_t) (1u << (s & 15)); }
        if (r <= 5) m.bseq.st[r - 1][s] = m.bseq.st[r - 1][s] ? 0 : 1;
        m.again = Time::getMillisecondCounterHiRes() + 400.0;
    }
    void mouseDrag(const MouseEvent& e) override
    {
        if (brkStep >= 0) {
            const int want = (int) std::floor((y0 - e.position.y) / 9.0f + 0.5f);
            if (want != brkSent) { m.proc.step(4, 0, brkStep, 0, want - brkSent); brkSent = want; brkMoved = true; }
            return;
        }
        if (paintRow < 0 || e.position.x < (float) labelW) return;
        const int c = jlimit(0, 31, (int) ((e.position.x - (float) labelW) / colW())), s = page * 32 + c;
        if (s >= laneLen(paintRow) || std::find(painted.begin(), painted.end(), s) != painted.end()) return;
        painted.push_back(s);
        if (on(paintRow, s) != paintOn) flip(paintRow, s);
    }
    void mouseUp(const MouseEvent&) override
    {
        if (brkStep >= 0 && ! brkMoved && on(0, brkStep)) m.proc.step(4, 0, brkStep, 0, -(int) m.seq.brk[brkStep][0]);   // (a click on a step on: OFF)
        brkStep = -1;
        paintRow = -1;
    }
};

// the step picked: its settings (SEQ's own knobs on a held step), < > each
struct StepInspector : Component
{
    Model& m;
    SeqGrid& grid;
    StepInspector(Model& mm, SeqGrid& gr) : m(mm), grid(gr) {}
    struct Field { String name; std::function<String()> val; std::function<void(int)> turn; };
    std::vector<Field> fields() const
    {
        std::vector<Field> f;
        const int r = grid.selRow, s = grid.selCol;
        auto& q = m.seq;
        if (r == 0) {
            const uint8_t* b = q.brk[s & 31];
            f.push_back({ "SLICE", [b] { return b[0] == 0 ? String("OFF") : b[0] == 1 ? String("LOOP") : String(b[0] - 1); }, [this, s](int d) { m.proc.step(4, 0, s & 31, 0, d); } });
            f.push_back({ "PITCH", [b] { return String((int) (int8_t) b[1]); }, [this, s](int d) { m.proc.step(4, 0, s & 31, 1, d); } });
            f.push_back({ "REPEAT", [b] { return String(((b[2] >> 1) & 3) + 1); }, [this, s](int d) { m.proc.step(4, 0, s & 31, 2, d); } });
            f.push_back({ "REVERSE", [b] { return String(b[2] & 1 ? "ON" : "OFF"); }, [this, s](int d) { m.proc.step(4, 0, s & 31, 3, d); } });
        } else if (r >= 6) {
            const int d = r - 6;
            const uint8_t* sb = &q.sb[d][s & 63];
            if (d == 0) f.push_back({ "NOTE", [this, s] { return String((int) m.seq.note[s & 63]); }, [this, s](int x) { m.proc.step(2, 0, s, 0, x); } });
            if (d == 2) f.push_back({ "HH / OH", [this, s] { return String(m.seq.hopen[s & 31] ? "OH" : "HH"); }, [this, s](int x) { m.proc.step(2, 2, s, 0, x); } });
            f.push_back({ "HITS", [sb] { return String((*sb & 3) + 1); }, [this, d, s](int x) { m.proc.step(2, d, s, 1, x); } });
            f.push_back({ "COND", [sb] { const int c = (*sb >> 2) & 7; return c ? String(c) : String("-"); }, [this, d, s](int x) { m.proc.step(2, d, s, 2, x); } });
            f.push_back({ "NUDGE", [sb] { const int c = *sb >> 5; return c ? String(c) : String("-"); }, [this, d, s](int x) { m.proc.step(2, d, s, 3, x); } });
        } else if (r == 5) {
            f.push_back({ "FX PUT", [this] { return m.bseq.fxn > 0 ? String(m.bseq.fxname[jlimit(0, m.bseq.fxn - 1, m.bseq.fxsel)]) : String("-"); },
                          [this](int d) { if (m.bseq.fxn > 0) m.proc.bseqEdit(3, (m.bseq.fxsel + d + m.bseq.fxn) % m.bseq.fxn, 0); } });
        }
        return f;
    }
    void paint(Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour(panel());
        g.fillRoundedRectangle(r, 5);
        auto in = getLocalBounds().reduced(8, 4);
        g.setColour(rowCol(grid.selRow));
        g.setFont(font(13, 2));
        const int len = grid.selRow == 0 ? 32 : 64;
        g.drawText(String(ROW_NAME[jlimit(0, 9, grid.selRow)]) + " " + String(grid.selCol % len + 1), in.removeFromLeft(92), Justification::centredLeft, false);
        auto f = fields();
        if (f.empty()) { g.setColour(dim()); g.setFont(font(12, 1)); g.drawText("CLICK A STEP", in, Justification::centredLeft, false); return; }
        const int w = in.getWidth() / jmax(1, (int) f.size());
        for (size_t i = 0; i < f.size(); ++i) {
            auto c = Rectangle<int>(in.getX() + (int) i * w, in.getY(), w - 4, in.getHeight());
            g.setColour(panel2());
            g.fillRoundedRectangle(c.toFloat(), 4);
            g.setColour(dim());
            g.setFont(font(11, 1));
            g.drawText(f[i].name, c.withHeight(13).translated(0, 1), Justification::centred, false);
            g.setColour(ink());
            g.setFont(font(14, 2));
            auto v = c.withTrimmedTop(13);
            g.drawText(CharPointer_UTF8("\xe2\x97\x80"), v.removeFromLeft(14), Justification::centred, false);
            g.drawText(CharPointer_UTF8("\xe2\x96\xb6"), v.removeFromRight(14), Justification::centred, false);
            g.drawText(f[i].val(), v, Justification::centred, false);
        }
    }
    void mouseDown(const MouseEvent& e) override
    {
        auto f = fields();
        auto in = getLocalBounds().reduced(8, 4);
        in.removeFromLeft(92);
        if (f.empty() || ! in.contains(e.getPosition())) return;
        const int w = in.getWidth() / (int) f.size(), i = jlimit(0, (int) f.size() - 1, (e.x - in.getX()) / jmax(1, w));
        const int cx = in.getX() + i * w + w / 2;
        f[(size_t) i].turn(e.x < cx ? -1 : 1);
    }
};

// the patterns: P1-P16 of a group (the next one lit), the group < >, BRK SEQ's pattern < > and its switch, the bars shown
struct PatternBar : Component
{
    Model& m;
    SeqGrid& grid;
    int group = -1;
    PatternBar(Model& mm, SeqGrid& gr) : m(mm), grid(gr) {}
    int grp() const { return group >= 0 ? group : m.seq.pat / 16; }
    Rectangle<float> patBox(int i) const { return { 70.0f + (float) i * 31.0f, 3.0f, 29.0f, (float) getHeight() - 6 }; }
    Rectangle<float> grpL() const { return { 4, 3, 30, (float) getHeight() - 6 }; }
    Rectangle<float> grpR() const { return { 36, 3, 30, (float) getHeight() - 6 }; }
    Rectangle<float> bpBox() const { return { 572, 3, 240, (float) getHeight() - 6 }; }
    Rectangle<float> bpOn() const { return { 816, 3, 52, (float) getHeight() - 6 }; }
    Rectangle<float> pages() const { return { 880, 3, 120, (float) getHeight() - 6 }; }
    Rectangle<float> tools() const { return { 1010, 3, (float) getWidth() - 1014, (float) getHeight() - 6 }; }
    void paint(Graphics& g0) override
    {
        auto& g = g0;
        auto box = [&](Rectangle<float> r, const String& t, bool lit, Colour c = Colours::white) {
            g.setColour(lit ? c : panel2());
            g.fillRoundedRectangle(r, 4);
            g.setColour(lit ? bg() : ink());
            g.setFont(font(13, 2));
            g.drawText(t, r, Justification::centred, false);
        };
        box(grpL(), CharPointer_UTF8("\xe2\x97\x80"), false);
        box(grpR(), CharPointer_UTF8("\xe2\x96\xb6"), false);
        for (int i = 0; i < 16; ++i) {
            const int n = grp() * 16 + i;
            auto r = patBox(i);
            box(r, String(n + 1), n == m.seq.pat, accent());
            if (n == m.seq.next) { g.setColour(accent()); g.drawRoundedRectangle(r.reduced(1), 4, 2.0f); }
        }
        auto bp = bpBox();
        g.setColour(panel2());
        g.fillRoundedRectangle(bp, 4);
        g.setColour(dim());
        g.setFont(font(12, 1));
        g.drawText("BRK SEQ", bp.withTrimmedLeft(24).withWidth(60), Justification::centredLeft, false);
        g.setColour(ink());
        g.setFont(font(15, 2));
        g.drawText(CharPointer_UTF8("\xe2\x97\x80"), bp.withWidth(22), Justification::centred, false);
        g.drawText(CharPointer_UTF8("\xe2\x96\xb6"), bp.withLeft(bp.getRight() - 22), Justification::centred, false);
        g.drawText(String(m.bseq.name), bp.withTrimmedLeft(84).withTrimmedRight(24), Justification::centred, true);
        box(bpOn(), m.bseq.off ? "OFF" : "ON", ! m.bseq.off, FXC);
        auto pg = pages();
        box(pg.withWidth(58), "1-2", grid.page == 0, Colours::white);
        box(pg.withLeft(pg.getX() + 62), "3-4", grid.page == 1, Colours::white);
        auto t = tools();
        const int w = (int) t.getWidth() / 3;
        static const char* TN[3] = { "COPY", "PASTE", "CLEAR" };   // (UNDO: the top bar's, for everything)
        for (int i = 0; i < 3; ++i) box(Rectangle<float>(t.getX() + (float) (i * w), t.getY(), (float) w - 4, t.getHeight()), TN[i], false);
    }
    void mouseDown(const MouseEvent& e) override
    {
        const auto p = e.position;
        if (grpL().contains(p)) group = (grp() + 3) % 4;
        else if (grpR().contains(p)) group = (grp() + 1) % 4;
        for (int i = 0; i < 16; ++i) if (patBox(i).contains(p)) m.proc.step(5, grp() * 16 + i, 0, 0, 0);
        if (bpBox().contains(p)) m.proc.bseqEdit(2, p.x < bpBox().getCentreX() ? -1 : 1, 0);
        if (bpOn().contains(p)) m.proc.bseqEdit(5, 0, 0);
        if (pages().contains(p)) grid.page = p.x < pages().getX() + 60 ? 0 : 1;
        if (tools().contains(p)) {
            const int i = jlimit(0, 2, (int) ((p.x - tools().getX()) / (tools().getWidth() / 3)));
            if (i == 0) m.proc.step(7, 0, 0, 0, 0);
            else if (i == 1) m.proc.step(8, 0, 0, 0, 0);
            else {
                PopupMenu pm;
                pm.addItem(1, "CLEAR THE DRUMS");
                pm.addItem(2, "CLEAR THE BREAK'S STEPS");
                pm.addItem(3, "CLEAR THE WHOLE PATTERN");
                SafePointer<PatternBar> self(this);
                pm.showMenuAsync(PopupMenu::Options().withTargetComponent(this), [self](int r) { if (self && r) self->m.proc.step(r == 1 ? 11 : r == 2 ? 12 : 13, 0, 0, 0, 0); });
            }
        }
        repaint();
    }
};

// ---- an effect's slot (the FX chain's, a kick's FX1 / FX2): the effect < >, ON, its pages, its knobs ----
static Ad fxRead(Ad a) { a.kind = (uint8_t) (a.kind | 0x80); return a; }
struct FxSlot : Component
{
    Model& m;
    Ad base;
    String title;
    Colour col;
    int pg = 0;
    Selector eff;
    Pad onPad;
    std::unique_ptr<PartRow> row;
    String lastEff;
    FxSlot(Model& mm, Ad a, String t, Colour c) : m(mm), base(a), title(std::move(t)), col(c)
    {
        m.at(fxRead(base));
        eff.label = title;
        eff.labelW = 44;
        eff.text = [this] { return m.val(fxRead(base), 0); };
        eff.step = [this](int d) { m.turn(base, 4, d); };
        addAndMakeVisible(eff);
        onPad.name = "ON";
        onPad.toggle = true;
        onPad.col = col;
        onPad.small = 13;
        onPad.lit = [this] { return m.val(fxRead(base), 1) == "ON"; };
        onPad.changed = [this](bool want) { m.turn(base, 5, want ? 1 : -1); };
        addAndMakeVisible(onPad);
        build();
    }
    Ad at() const { Ad a = base; a.c = (uint8_t) pg; return a; }
    void build()
    {
        row = std::make_unique<PartRow>(m, at(), String(), col);
        addAndMakeVisible(*row);
        resized();
    }
    Rectangle<int> pgBox(int i) const { return { getWidth() - 3 * 52 + i * 52, 0, 50, 26 }; }
    void paint(Graphics& g) override
    {
        static const char* PN[3] = { "MAIN", "MORE", "MOD" };
        for (int i = 0; i < 3; ++i) {
            auto r = pgBox(i).toFloat();
            g.setColour(i == pg ? col : panel2());
            g.fillRoundedRectangle(r, 4);
            g.setColour(i == pg ? bg() : dim());
            g.setFont(font(12, 2));
            g.drawText(PN[i], r, Justification::centred, false);
        }
    }
    void mouseDown(const MouseEvent& e) override
    {
        for (int i = 0; i < 3; ++i) if (pgBox(i).contains(e.getPosition()) && i != pg) { pg = i; build(); repaint(); }
    }
    void resized() override
    {
        eff.setBounds(0, 0, getWidth() - 3 * 52 - 64, 26);
        onPad.setBounds(getWidth() - 3 * 52 - 58, 0, 52, 26);
        if (row) row->setBounds(0, 30, getWidth(), getHeight() - 30);
    }
};

// ---- the editor of a sound: its sections as tabs, every part's knobs (lb_x_parts: the KICK menu's or a drum's) ----
struct PartsEditor : Component, private Timer
{
    Model& m;
    int what;
    Colour col;
    StringArray sects;
    int cur = 0;
    OwnedArray<Component> rows;
    std::unique_ptr<SoundPic> pic;
    int picH = 150, tabsY = 156;         // (28 Dec 2026: the picture gives its room to a tab of four rows of groups, or five: MORE)
    static constexpr int tabsH = 28;
    PartsEditor(Model& mm, int w) : m(mm), what(w)
    {
        col = w == 0 ? KICK : w == 1 ? SNARE : w == 2 ? HAT : CLAP;
        pic = std::make_unique<SoundPic>(m, what, false);
        addAndMakeVisible(*pic);
        setSize(900, 600);
        startTimerHz(4);
        timerCallback();
    }
    void timerCallback() override
    {
        if (! sects.isEmpty() || m.parts[what].empty()) return;
        for (auto& p : m.parts[what]) sects.addIfNotAlreadyThere(String(p.sect));
        // the kick opens on DIST (P is the built-in list: OUT's K4 too)
        if (what == 0) cur = jmax(0, sects.indexOf("DIST"));
        rebuild();
    }
    static std::vector<int> turns(const lb_xpart_t& p)   // (SETTING: MORE's own list on the FM-1, nothing to turn here)
    {
        std::vector<int> k;
        for (int i = 0; i < 4; ++i) if (String(p.kname[i]).trim() != "SETTING") k.push_back(i);
        return k;
    }
    void rebuild()
    {
        rows.clear();
        if (! sects.isEmpty())
            for (auto& p : m.parts[what]) {
                if (sects[cur] != p.sect || String(p.part) == "METER") continue;   // (METER: the FM-1's own load)
                const bool fx = what == 0 && (p.ad.a == KP_FX1 || p.ad.a == KP_FX2);
                Component* c = fx ? (Component*) new FxSlot(m, p.ad, String(p.part), col) : (Component*) new PartRow(m, p.ad, String(p.part), col, turns(p));
                rows.add(c);
                addAndMakeVisible(c);
            }
        resized();
        repaint();
    }
    Rectangle<int> tab(int i) const
    {
        const int w = getWidth() / jmax(1, sects.size());
        return { i * w, tabsY, w - 3, tabsH };
    }
    void paint(Graphics& g) override
    {
        for (int i = 0; i < sects.size(); ++i) {
            auto r = tab(i).toFloat();
            g.setColour(i == cur ? col : panel2());
            g.fillRoundedRectangle(r, 4);
            g.setColour(i == cur ? bg() : ink());
            g.setFont(font(14, 2));
            g.drawText(sects[i], r, Justification::centred, false);
        }
        if (sects.isEmpty()) { g.setColour(dim()); g.setFont(font(14, 1)); g.drawText("...", tab(0), Justification::centredLeft, false); }
    }
    void mouseDown(const MouseEvent& e) override
    {
        for (int i = 0; i < sects.size(); ++i) if (tab(i).contains(e.getPosition()) && i != cur) { cur = i; rebuild(); return; }
    }
    void resized() override
    {
        const int cols = 3, h = 92, nr = (rows.size() + cols - 1) / cols;
        picH = jlimit(60, 150, getHeight() - tabsH - 14 - nr * (h + 4));
        tabsY = picH + 6;
        pic->setBounds(0, 0, getWidth(), picH);
        const int top = tabsY + tabsH + 8, w = getWidth() / cols;
        for (int i = 0; i < rows.size(); ++i) rows[i]->setBounds((i % cols) * w, top + (i / cols) * (h + 4), w - 10, h);
    }
};

// ---- a window of a picture and the parts it draws ----
struct RowOf { Ad a; String t; std::vector<int> k; RowOf(Ad ad, const char* n, std::vector<int> ks = { 0, 1, 2, 3 }) : a(ad), t(n), k(std::move(ks)) {} };
static std::unique_ptr<Component> curvePanel(Model& m, Component* top, int w, int topH, std::vector<RowOf> rows, int cols, Colour col)
{
    auto* b = new Box();
    if (top) b->add(top);
    std::vector<PartRow*> rs;
    for (auto& r : rows) rs.push_back(b->add(new PartRow(m, r.a, r.t, col, r.k)));
    const int rowH = 92, nr = ((int) rows.size() + cols - 1) / cols;
    b->setSize(w, topH + (top ? 8 : 0) + nr * (rowH + 4));
    b->layout = [top, rs, cols, topH, rowH](Box& bx) {
        int y = 0;
        if (top) { top->setBounds(0, 0, bx.getWidth(), topH); y = topH + 8; }
        const int cw = bx.getWidth() / cols;
        for (size_t i = 0; i < rs.size(); ++i) rs[i]->setBounds((int) (i % (size_t) cols) * cw, y + (int) (i / (size_t) cols) * (rowH + 4), cw - 10, rowH);
    };
    return std::unique_ptr<Component>(b);
}

// ARP: its sixteen effects as pads (held while pressed: the ARP page's own keys), the effect's knobs
struct ArpPads : Component
{
    Model& m;
    explicit ArpPads(Model& mm, int p = 0) : m(mm), pg(p) {}
    int held = -1;
    const int pg;                        // (0 EFFECTS, 1 EFFECTS 2: FLEXOR's own)
    const lb_view_t& v() const { return m.page[pg ? 7 : 1]; }
    Rectangle<float> pad(int i) const { const float w = (float) getWidth() / 8.0f, h = (float) getHeight() / 2.0f; return { (float) (i % 8) * w + 2, (float) (i / 8) * h + 2, w - 4, h - 4 }; }
    void paint(Graphics& g) override
    {
        for (int i = 0; i < 16; ++i) {
            const bool on = (v().ar_on >> i & 1) || i == held, lat = v().ar_lat >> i & 1;
            auto r = pad(i);
            g.setColour(on ? FXC : panel2());
            g.fillRoundedRectangle(r, 5);
            g.setColour(i == v().ar_last ? Colours::white : lat ? FXC : line());
            g.drawRoundedRectangle(r, 5, i == v().ar_last ? 2.0f : 1.0f);
            g.setColour(on ? bg() : ink());
            g.setFont(font(14, 2));
            g.drawText(v().kind == 2 ? String(v().ar_name[i]) : String(i + 1), r, Justification::centred, false);
        }
    }
    void mouseDown(const MouseEvent& e) override
    {
        for (int i = 0; i < 16; ++i) if (pad(i).contains(e.position)) { held = i; m.proc.viewEdit(2, 2, i + 16 * pg, 1, 0); }
        repaint();
    }
    void mouseUp(const MouseEvent&) override { if (held >= 0) m.proc.viewEdit(2, 2, held + 16 * pg, 0, 0); held = -1; repaint(); }
};

// ---- the three panels at the foot: KICK, DRUMS, MIX (VST-X's), each small button a floating window ----
struct Main;
static void openPanel(Main& mn, const String& name);
static bool panelOpen(Main& mn, const String& name);
struct ChipRow : Component
{
    OwnedArray<Chip> chips;
    int cols = 3;
    void add(Main& mn, const String& t, Colour c, const String& panel = {})
    {
        auto* ch = chips.add(new Chip());
        ch->text = t;
        ch->col = c;
        const String p = panel.isEmpty() ? t : panel;
        Main* mp = &mn;
        ch->onClick = [mp, p] { openPanel(*mp, p); };
        ch->lit = [mp, p] { return panelOpen(*mp, p); };
        addAndMakeVisible(ch);
    }
    void act(const String& t, Colour c, std::function<void()> fn)
    {
        auto* ch = chips.add(new Chip());
        ch->text = t;
        ch->col = c;
        ch->onClick = std::move(fn);
        addAndMakeVisible(ch);
    }
    void resized() override
    {
        const int rowsN = (chips.size() + cols - 1) / cols, w = getWidth() / cols, h = rowsN ? getHeight() / rowsN : 0;
        for (int i = 0; i < chips.size(); ++i) chips[i]->setBounds((i % cols) * w + 2, (i / cols) * h + 2, w - 4, h - 4);
    }
};

// the header's tempo: dragged up / down a BPM at a time (the firmware's own tempo, as the classic window's)
struct TempoBox : Component
{
    Model& m;
    explicit TempoBox(Model& mm) : m(mm) {}
    float y0 = 0;
    int sent = 0;
    void paint(Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour(panel2());
        g.fillRoundedRectangle(r, 5);
        g.setColour(dim());
        g.setFont(font(11, 1));
        g.drawText("TEMPO", r.reduced(8, 3), Justification::topLeft, false);
        g.setColour(ink());
        g.setFont(font(24, 2));
        g.drawText(String(m.m.bpm, 1), r.withTrimmedTop(10), Justification::centred, false);
    }
    void mouseDown(const MouseEvent& e) override { y0 = e.position.y; sent = 0; }
    void mouseDrag(const MouseEvent& e) override
    {
        const int want = (int) std::floor((y0 - e.position.y) / 6.0f + 0.5f);
        if (want != sent) { m.proc.send(LoafBreakerProcessor::CmdTempo, 0, want - sent); sent = want; }
    }
};

struct Main : Component
{
    Model m;
    std::function<void()> onClassic;
    // the header
    Pad play, save, classic, menuB;
    TempoBox tempo { m };
    Selector brk, kmem;
    float lvl[2] {};
    // the break
    BreakView bview { m };
    Selector btime, bflt, dflt, gate;
    ChipRow brkChips;
    // the pattern
    SeqGrid grid { m };
    PatternBar pbar { m, grid };
    StepInspector insp { m, grid };
    OwnedArray<Pad> bpads;
    // the foot
    Card kickCard { "KICK", KICK }, drumCard { "DRUMS", SNARE }, mixCard { "MIX", accent() };
    SoundPic kpic { m, 0, true };
    ChipRow kickChips, mixChips;
    std::unique_ptr<PartRow> klev, kdist, mlev, mhome;
    std::unique_ptr<HistBar> hist;       // (28 Dec 2026: UNDO, REDO, A | B)
    struct DrumRow { std::unique_ptr<SoundPic> pic; Selector pre; std::unique_ptr<Knob> lev, dec; Chip edit, copy, paste; };
    DrumRow drums[3];
    std::map<String, std::unique_ptr<FloatPanel>> floats;
    bool toldNow = false;

    Main(LoafBreakerEditor& ed, std::function<void()> back) : m(ed), onClassic(std::move(back))
    {
        play.name = "PLAY"; play.toggle = true; play.col = FXC; play.lit = [this] { return m.m.playing != 0; };
        play.changed = [this](bool) { m.ed.tap(LB_PLAY); };
        save.name = "SAVE"; save.changed = [this](bool d) { if (d) m.ed.tap(LB_SAVE); };
        classic.name = "MODE FM-1"; classic.small = 13; classic.changed = [this](bool d) { if (d && onClassic) MessageManager::callAsync(onClassic); };
        menuB.name = "MENU"; menuB.small = 13; menuB.changed = [this](bool d) { if (d) m.ed.menu(); };
        for (auto* c : { (Component*) &play, (Component*) &save, (Component*) &classic, (Component*) &menuB, (Component*) &tempo }) addAndMakeVisible(c);
        brk.label = "BREAK"; brk.labelW = 54;
        brk.text = [this] { return String(m.m.brk); };
        brk.step = [this](int d) { m.proc.breakStep(d); };
        brk.click = [this] { m.ed.breakMenu(); };
        addAndMakeVisible(brk);
        kmem.label = "KICK"; kmem.labelW = 40;
        kmem.text = [this] { return String(m.m.kslot) + "  " + String(m.m.kpre); };
        kmem.step = [this](int d) { m.turn(kick(KP_PRESET), 6, d); };
        addAndMakeVisible(kmem);
        bindSel(btime, m, page(PG_GLOBAL, 1), 3, "TIME");
        bindSel(gate, m, page(PG_HOME), 0, "GATE", true);
        bindSel(bflt, m, page(PG_HOME), 1, "FLT", true);
        bindSel(dflt, m, page(PG_HOME), 2, "DRUMS", true);
        for (auto* s : { &btime, &gate, &bflt, &dflt }) addAndMakeVisible(s);
        brkChips.cols = 6;
        brkChips.add(*this, "SPLIT", accent());
        brkChips.add(*this, "CHAOS", HAT);
        brkChips.add(*this, "BRK MIX", SNARE);
        brkChips.add(*this, "BUILD", KICK);
        brkChips.add(*this, "ARP", FXC);
        brkChips.add(*this, "BREAK", accent(), "BREAK SET");
        addAndMakeVisible(brkChips);
        addAndMakeVisible(bview);
        addAndMakeVisible(grid);
        addAndMakeVisible(pbar);
        addAndMakeVisible(insp);
        grid.selChanged = [this] { insp.repaint(); };
        for (int i = 0; i < 11; ++i) {
            auto* p = bpads.add(new Pad());
            p->small = 13;
            p->col = accent();
            p->name = String(i + 1);
            p->lit = [this, i] { return m.m.padon[i] != 0; };
            p->changed = [this, i](bool d) { m.key(true, i, d); };
            addAndMakeVisible(p);
        }
        for (auto* c : { &kickCard, &drumCard, &mixCard }) addAndMakeVisible(c);
        kickCard.addAndMakeVisible(kpic);
        kickChips.cols = 3;
        kickChips.add(*this, "EDIT", KICK, "KICK");
        kickChips.add(*this, "PRE EQ", KICK);
        kickChips.add(*this, "KICK EQ", KICK);
        kickChips.add(*this, "DISTO", KICK);
        kickChips.add(*this, "SUB", KICK);
        kickChips.add(*this, "SCULPT", KICK);
        // (8 Dec 2026, FLEXOR: copy and paste two buttons) the firmware's SEL + ARP, as two: lbcore lb_view_edit 8
        kickChips.act("COPY", KICK, [this] { m.proc.viewEdit(8, 1, 0, 0, 0); });
        kickChips.act("PASTE", KICK, [this] { m.proc.viewEdit(8, 2, 0, 0, 0); });
        kickChips.act("LISTEN", KICK, [this] { m.proc.hear(0); });
        kickCard.addAndMakeVisible(kickChips);
        klev = std::make_unique<PartRow>(m, kick(KP_MIX), "LAYERS", KICK);
        kdist = std::make_unique<PartRow>(m, kick(KD_DRIVE), "DRIVE", KICK);
        kickCard.addAndMakeVisible(*klev);
        kickCard.addAndMakeVisible(*kdist);
        static const char* DN[3] = { "SNARE", "HAT", "CLAP" };
        for (int d = 0; d < 3; ++d) {
            auto& r = drums[d];
            r.pic = std::make_unique<SoundPic>(m, d + 1, true);
            drumCard.addAndMakeVisible(*r.pic);
            bindSel(r.pre, m, drum(d + 1, 3), 0, DN[d]);
            r.pre.labelW = 40;
            drumCard.addAndMakeVisible(r.pre);
            r.lev = std::make_unique<Knob>(m, drum(d + 1, 3), 2, "LVL", d == 0 ? SNARE : d == 1 ? HAT : CLAP);
            r.dec = std::make_unique<Knob>(m, drum(d + 1, 3), 3, "DEC", d == 0 ? SNARE : d == 1 ? HAT : CLAP);
            drumCard.addAndMakeVisible(*r.lev);
            drumCard.addAndMakeVisible(*r.dec);
            r.edit.text = "EDIT";
            r.edit.col = d == 0 ? SNARE : d == 1 ? HAT : CLAP;
            const String nm = DN[d];
            r.edit.onClick = [this, nm] { openPanel(*this, nm); };
            r.edit.lit = [this, nm] { return panelOpen(*this, nm); };
            drumCard.addAndMakeVisible(r.edit);
            r.copy.text = "COPY";
            r.paste.text = "PASTE";
            r.copy.col = r.paste.col = r.edit.col;
            r.copy.onClick = [this, d] { m.proc.viewEdit(8, 1, d + 1, 0, 0); };
            r.paste.onClick = [this, d] { m.proc.viewEdit(8, 2, d + 1, 0, 0); };
            drumCard.addAndMakeVisible(r.copy);
            drumCard.addAndMakeVisible(r.paste);
        }
        mixChips.cols = 3;
        mixChips.add(*this, "FX", FXC);
        mixChips.add(*this, "DUCK", accent());
        mixChips.add(*this, "CROSS", KICK);
        mixChips.add(*this, "FILTER", HAT);
        mixChips.add(*this, "MASTER", accent());
        mixChips.add(*this, "BRK MIX", SNARE);
        mixCard.addAndMakeVisible(mixChips);
        hist = std::make_unique<HistBar>(m.proc, true, [this](const String& t) { m.ed.toast(t); });
        addAndMakeVisible(*hist);
        mlev = std::make_unique<PartRow>(m, page(PG_MIX, 0), "LEVELS", accent());
        mixCard.addAndMakeVisible(*mlev);
        setSize(XW, XH);
        // (tests: LOAF_TEST_XPANEL=KICK,DISTO opens those windows)
        for (auto& n : StringArray::fromTokens(SystemStats::getEnvironmentVariable("LOAF_TEST_XPANEL", {}), ",", {}))
            Timer::callAfterDelay(3000, [sp = SafePointer<Main>(this), n] { if (sp) sp->toggle(n); });
    }
    ~Main() override
    {
        floats.clear();
    }

    void resized() override
    {
        play.setBounds(300, 12, 80, 40);
        save.setBounds(386, 12, 64, 40);
        tempo.setBounds(458, 8, 110, 48);
        brk.setBounds(576, 14, 244, 36);
        kmem.setBounds(828, 14, 246, 36);    /* (26 Dec 2026: a made kick's name whole, "14  TERROR + SOLID") */
        classic.setBounds(1084, 14, 104, 36);
        menuB.setBounds(1194, 14, 78, 36);
        // the break's row
        btime.setBounds(8, 68, 190, 30);
        gate.setBounds(204, 68, 150, 30);
        bflt.setBounds(360, 68, 170, 30);
        dflt.setBounds(536, 68, 180, 30);
        brkChips.setBounds(722, 66, 330, 34);
        hist->setBounds(1062, 68, 214, 30);
        bview.setBounds(8, 104, 1264, 140);
        pbar.setBounds(8, 250, 1264, 34);
        grid.setBounds(8, 288, 1264, 230);
        const int pw = 68;
        for (int i = 0; i < bpads.size(); ++i) bpads[i]->setBounds(8 + i * (pw + 4), 524, pw, 36);
        insp.setBounds(8 + 11 * (pw + 4) + 4, 522, 1264 - 11 * (pw + 4) - 4, 40);
        // the foot
        kickCard.setBounds(8, 568, 632, 254);
        drumCard.setBounds(646, 568, 316, 254);
        mixCard.setBounds(968, 568, 304, 254);
        kpic.setBounds(12, 32, 290, 122);
        kickChips.setBounds(12, 158, 290, 90);
        klev->setBounds(312, 30, 312, 106);
        kdist->setBounds(312, 140, 312, 106);
        for (int d = 0; d < 3; ++d) {
            auto& r = drums[d];
            const int y = 32 + d * 74;
            r.pic->setBounds(10, y, 70, 66);
            r.pre.setBounds(86, y, 150, 28);
            r.edit.setBounds(86, y + 34, 46, 26);
            r.copy.setBounds(134, y + 34, 50, 26);
            r.paste.setBounds(186, y + 34, 52, 26);
            r.lev->setBounds(240, y - 4, 36, 74);
            r.dec->setBounds(276, y - 4, 36, 74);
        }
        mixChips.setBounds(8, 30, 288, 104);
        mlev->setBounds(8, 140, 288, 106);
    }
    void paint(Graphics& g) override
    {
        g.fillAll(bg());
        g.setColour(panel());
        g.fillRect(0, 0, getWidth(), 62);
        ui::name(g, { 16.0f, 2.0f, 210.0f, 41.0f }, ink());
        g.setColour(accent());
        g.setFont(font(13, 2));
        const bool told = Time::getMillisecondCounterHiRes() < m.ed.toastUntil;   // (what was just done: the window's one line for it)
        g.drawText(told ? m.ed.toastText : String("MODE X  -  BY FLEXOR"), 18, 44, told ? 272 : 180, 17, Justification::centredLeft, true);
        // the FM-1's message, the meters (right of the title)
        g.setColour(dim());
        g.setFont(font(12, 1));
        const String say = String(m.m.say[0]) + (m.m.say[1][0] ? "  " + String(m.m.say[1]) : String());
        if (! told) g.drawText(say, 200, 44, 100, 17, Justification::centredLeft, true);
        for (int c = 0; c < 2; ++c) {
            const float v = jlimit(0.0f, 1.0f, lvl[c]);
            auto r = Rectangle<float>(236.0f + (float) c * 8, 10, 5, told ? 26.0f : 44.0f);
            g.setColour(panel2());
            g.fillRect(r);
            g.setColour(v > 0.97f ? KICK : accent());
            g.fillRect(r.withTop(r.getBottom() - r.getHeight() * v));
        }
        g.setColour(line());
        g.fillRect(0, 62, getWidth(), 1);
    }
    // the values, then what shows one that changed drawn again (28 Dec 2026: the whole window was, 30 times a second)
    void tick()
    {
        using P = Model::P;
        const bool own = m.proc.ownEdition();
        m.show((panelOpen(*this, "ARP") ? (P::PcView << 1) | (own ? P::PcView << 7 : 0u) : 0u) | (panelOpen(*this, "DISTO") ? (uint32_t) P::PcShaper : 0u));
        const auto was = m.beat;
        m.poll();
        hist->tick();
        lvl[0] = m.level[0], lvl[1] = m.level[1];
        const bool now = Time::getMillisecondCounterHiRes() < m.ed.toastUntil;
        if (m.moved(P::PcModel) || now != toldNow || now) repaint(0, 0, getWidth(), 62);
        else if (m.moved(P::PcLevels)) repaint(234, 8, 18, 50);
        toldNow = now;
        if (m.moved(P::PcModel)) {
            if (ui::fm1SkinIs(m.m.skin)) MessageManager::callAsync([sp = SafePointer<LoafBreakerEditor>(&m.ed)] { if (sp) sp->skinned(); });
            for (int i = 0; i < bpads.size(); ++i) {
                const String n = String(m.m.pad[i]);
                if (n.isNotEmpty() && bpads[i]->name != n) bpads[i]->name = n;
                bpads[i]->repaint();
            }
            play.repaint();
            tempo.repaint();
            brk.repaint();
            kmem.repaint();
        }
        if (m.moved(P::PcWave | P::PcView << 3) || was.bstep != m.beat.bstep) bview.repaint();
        if (m.moved(P::PcModel | P::PcSeq | P::PcBseq)) pbar.repaint();
        if (m.moved(P::PcModel | P::PcSeq | P::PcBseq) || m.anyKnob()) insp.repaint();
        for (auto& [k, f] : floats) if (k == "ARP" && m.moved(P::PcView << 1 | P::PcView << 7)) f->repaint();
        if (m.anyKnob() || m.moved(P::PcModel | P::PcParts * 15u)) repaintKnobs(this);
        m.drawn();
    }
    void repaintKnobs(Component* c)
    {
        for (auto* ch : c->getChildren()) {
            if (auto* q = dynamic_cast<Knob*>(ch)) { if (m.first || m.turned.count(Model::knobKey(q->a, q->k))) q->repaint(); }
            else if (dynamic_cast<Selector*>(ch) || dynamic_cast<Pad*>(ch) || dynamic_cast<Chip*>(ch)) ch->repaint();
            else if (ch->isShowing()) repaintKnobs(ch);
        }
    }
    std::unique_ptr<Component> makePanel(const String& n)
    {
        auto curve = [](Component* c, int w, int h) { c->setSize(w, h); return c; };
        if (n == "KICK") return std::make_unique<PartsEditor>(m, 0);
        if (n == "SNARE") return std::make_unique<PartsEditor>(m, 1);
        if (n == "HAT") return std::make_unique<PartsEditor>(m, 2);
        if (n == "CLAP") return std::make_unique<PartsEditor>(m, 3);
        if (n == "PRE EQ") return curvePanel(m, new EqView(m, false), 720, 240, { { kick(KP_PRELOW), "PRE LOW", { 0, 1, 2 } }, { kick(KP_PREMID), "PRE MID", { 0, 1, 2 } }, { kick(KP_PREHIGH), "PRE HIGH", { 0, 1, 2 } } }, 3, KICK);
        if (n == "KICK EQ") return curvePanel(m, new EqView(m, true), 870, 240, { { kick(KP_EQLOW), "LOW", { 0, 1, 2 } }, { kick(KP_EQMID), "MID", { 0, 1, 2 } }, { kick(KP_EQHIGH), "HIGH", { 0, 1, 2, 3 } } }, 3, KICK);
        if (n == "DISTO") return curvePanel(m, new ShaperCurve(m), 760, 210, { { kick(KD_DRIVE), "DRIVE" }, { kick(KD_DISTO), "DISTO" }, { kick(KD_SCREAM), "SCREAM" }, { kick(KD_WRECK), "WRECK" }, { kick(KD_WAVE), "WAVE" }, { kick(KD_LAST), "LAST" } }, 2, KICK);
        if (n == "SUB") return curvePanel(m, new SubCurve(m), 720, 200, { { kick(KD_XSUB), "XSUB" }, { kick(KD_SUB), "SUB" }, { kick(KP_SUBFX), "SUB FX" } }, 3, KICK);
        if (n == "SCULPT") return curvePanel(m, new HarmBars(m), 640, 200, { { kick(KD_HARM), "HARMONICS" }, { kick(KD_DENV), "DRIVE ENV" } }, 2, KICK);
        if (n == "BRK MIX") return curvePanel(m, new BreakMixView(m), 700, 190, { { page(PG_MIX, 5), "THE BREAK'S OWN KICKS, SNARES, HATS" } }, 1, SNARE);
        if (n == "CHAOS") return curvePanel(m, new ChaosView(m), 900, 170, { { page(PG_CHAOS, 1), "HOW MUCH" }, { page(PG_CHAOS, 2), "WHERE", { 0, 1, 2 } }, { page(PG_CHAOS, 3), "FILL" }, { page(PG_GEN), "GENERATOR" } }, 2, HAT);
        if (n == "SPLIT") return curvePanel(m, nullptr, 420, 0, { { page(PG_SPLIT, 1), "THIS BREAK, THEN ANOTHER" } }, 1, accent());
        if (n == "BREAK SET") return curvePanel(m, nullptr, 640, 0, { { page(PG_GLOBAL, 1), "BREAK" }, { page(PG_HOME), "PERFORM" }, { page(PG_GEN), "GENERATOR" }, { rest(1), "GROOVE", { 1 } } }, 2, accent());
        if (n == "BUILD") {
            auto* top = new Box();
            static const char* PN[3] = { "DROP", "COPY DROP", "PASTE DROP" };
            std::vector<Pad*> ps;
            for (int i = 0; i < 3; ++i) {
                auto* p = top->add(new Pad());
                p->name = PN[i];
                p->col = KICK;
                p->small = 14;
                p->changed = [this, i](bool d) { if (! d) return; if (i == 0) m.proc.viewEdit(6, 2, 0, 0, 0); else m.proc.viewEdit(8, i, 4, 0, 0); };
                ps.push_back(p);
            }
            top->layout = [ps](Box& bx) { const int w = bx.getWidth() / 3; for (int i = 0; i < 3; ++i) ps[(size_t) i]->setBounds(i * w, 0, w - 6, bx.getHeight()); };
            return curvePanel(m, curve(top, 600, 44), 900, 44, { { page(PG_TRACK, 4), "BUILD" }, { page(PG_TRACK, 2), "AFTER" }, { page(PG_TRACK, 6), "SOUND" } }, 3, KICK);
        }
        if (n == "ARP" && m.proc.ownEdition()) {   // (FLEXOR's own: the CUSTOM BLACK's thirty-two)
            struct Two : Component {
                ArpPads a, b;
                explicit Two(Model& mm) : a(mm, 0), b(mm, 1) { addAndMakeVisible(a); addAndMakeVisible(b); }
                void resized() override { auto r = getLocalBounds(); a.setBounds(r.removeFromTop(r.getHeight() / 2 - 4)); r.removeFromTop(8); b.setBounds(r); }
            };
            return curvePanel(m, curve(new Two(m), 680, 228), 680, 228, { { page(PG_OVL, 0), "EFFECTS" }, { page(PG_OVL, 9), "EFFECTS 2" } }, 2, FXC);
        }
        if (n == "ARP") return curvePanel(m, curve(new ArpPads(m), 640, 110), 680, 110, { { page(PG_OVL, 0), "EFFECTS" } }, 1, FXC);
        if (n == "DUCK") return curvePanel(m, new GainCurve(m, GainCurve::DUCK), 640, 180, { { page(PG_MIX, 3), "DUCK", { 0, 1, 2 } }, { rest(0), "ITS ATTACK", { 3 } } }, 2, accent());
        if (n == "CROSS") return curvePanel(m, new GainCurve(m, GainCurve::CROSS), 600, 180, { { page(PG_MIX, 6), "CROSS" } }, 1, KICK);
        if (n == "FILTER") return curvePanel(m, new GainCurve(m, GainCurve::FILTER), 680, 200, { { page(PG_HOME), "PERFORM", { 1, 2 } }, { page(PG_MIX, 2), "THE FILTERS", { 2, 3 } }, { rest(1), "THE KICK'S KEY", { 2 } } }, 3, HAT);
        if (n == "MASTER") return curvePanel(m, new MasterView(m), 680, 170, { { page(PG_MIX, 0), "LEVELS" }, { page(PG_MIX, 2), "MASTER" }, { rest(0), "COMP", { 0, 1, 2 } }, { rest(1), "THE DRUMS", { 0 } } }, 2, accent());
        if (n == "FX") {
            auto* b = new Box();
            std::vector<FxSlot*> sl;
            for (int i = 0; i < 4; ++i) sl.push_back(b->add(new FxSlot(m, page(PG_FX, i), "FX" + String(i + 1), FXC)));
            auto* space = b->add(new PartRow(m, page(PG_FX, 6), "SPACE: ONE ECHO, ONE ROOM FOR ALL", FXC));
            b->setSize(760, 4 * 132 + 96);
            b->layout = [sl, space](Box& bx) {
                for (size_t i = 0; i < sl.size(); ++i) sl[i]->setBounds(0, (int) i * 132, bx.getWidth(), 124);
                space->setBounds(0, 4 * 132, bx.getWidth(), 92);
            };
            return std::unique_ptr<Component>(b);
        }
        return nullptr;
    }
    void toggle(const String& n)
    {
        if (auto it = floats.find(n); it != floats.end()) { floats.erase(it); return; }
        auto content = makePanel(n);
        if (! content) return;
        content->resized();
        const Colour col = n == "SNARE" || n == "BRK MIX" ? SNARE : n == "HAT" || n == "CHAOS" || n == "FILTER" ? HAT : n == "CLAP" ? CLAP
                           : n == "FX" || n == "ARP" ? FXC : n == "KICK" || n.contains("EQ") || n == "DISTO" || n == "SUB" || n == "SCULPT" || n == "CROSS" || n == "BUILD" ? KICK : accent();
        auto fp = std::make_unique<FloatPanel>(n == "KICK" ? String("KICK EDITOR") : n, col, std::move(content));
        const int k = (int) floats.size();
        fp->setTopLeftPosition(jlimit(0, jmax(0, getWidth() - fp->getWidth()), (getWidth() - fp->getWidth()) / 2 + k * 24),
                               jlimit(64, jmax(64, getHeight() - fp->getHeight()), 90 + k * 24));
        const String key = n;
        fp->onClose = [this, key] { MessageManager::callAsync([sp = SafePointer<Main>(this), key] { if (sp) sp->floats.erase(key); }); };
        addAndMakeVisible(*fp);
        fp->toFront(true);
        floats[n] = std::move(fp);
    }
};
static void openPanel(Main& mn, const String& name) { mn.toggle(name); }
static bool panelOpen(Main& mn, const String& name) { return mn.floats.count(name) != 0; }

} // namespace xm

std::unique_ptr<juce::Component> makeXMain(LoafBreakerEditor& ed, std::function<void()> onClassic)
{
    return std::make_unique<xm::Main>(ed, std::move(onClassic));
}
void xTick(juce::Component& x)
{
    if (auto* mn = dynamic_cast<xm::Main*>(&x)) mn->tick();
}
juce::StringArray xPanels(juce::Component& x, const juce::StringArray& open)
{
    juce::StringArray r;
    if (auto* mn = dynamic_cast<xm::Main*>(&x)) {
        for (auto& n : open) if (mn->floats.count(n) == 0) mn->toggle(n);
        for (auto& [n, f] : mn->floats) r.add(n);
    }
    return r;
}
