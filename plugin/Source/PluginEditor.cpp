#include "PluginEditor.h"
#include "HistBar.h"
#include "MsgBar.h"
#include "Ui.h"
#include "Exchange.h"
#include "XMode.h"
#include <set>
#include <optional>
#include <tuple>
#include <array>

using LBE = LoafBreakerEditor;
static constexpr int W = 1440, H = 900;

// the domains, as the FM-1's buttons reach them
struct Domain { const char* name; int button; };
static const Domain DOMS[] = { { "LIVE", LB_HOME }, { "SOUNDS", LB_EDIT }, { "PATTERN", LB_SEQ }, { "SONG", LB_ENV },
                               { "MIX", LB_LFO }, { "EFFECTS", LB_FX }, { "ARP", LB_ARP }, { "SYSTEM", LB_GLO } };
static constexpr int NDOMS = 8;

// ----------------------------------------------------------------------------------------------------- parts ---
struct Part : juce::Component
{
    explicit Part(LBE& e) : ed(e) {}
    LBE& ed;
    const ui::Skin& s() const { return ui::cur(); }
};

// a clickable area drawn as a pixel button
struct PixButton : Part
{
    PixButton(LBE& e, juce::String t, std::function<void(bool)> f) : Part(e), text(std::move(t)), act(std::move(f)) {}
    juce::String text;
    std::function<void(bool)> act;      // down / up
    bool on = false, down = false;
    float th = 13.0f;
    int icon = 0;                        // (1: the window's maximise / restore square)
    void paint(juce::Graphics& g) override
    {
        ui::button(g, getLocalBounds().toFloat(), text, on || down, isMouseOver(), th);
        if (icon == 1) {
            const auto& sk = s();
            auto r = getLocalBounds().toFloat().withSizeKeepingCentre(16.0f, 14.0f);
            g.setColour(down ? sk.bg : isMouseOver() ? sk.hot : sk.ink);
            if (ed.screen == 3) {        // (maximised: two squares, the window to put back)
                g.drawRect(r.translated(3.0f, -3.0f).withSizeKeepingCentre(12.0f, 10.0f), 1.5f);
                g.fillRect(r.translated(-2.0f, 2.0f).withSizeKeepingCentre(12.0f, 10.0f).withHeight(3.0f));
                g.drawRect(r.translated(-2.0f, 2.0f).withSizeKeepingCentre(12.0f, 10.0f), 1.5f);
            } else {
                g.drawRect(r, 1.5f);
                g.fillRect(r.withHeight(3.5f));
            }
        }
    }
    void mouseDown(const juce::MouseEvent&) override { down = true; repaint(); if (act) act(true); }
    void mouseUp(const juce::MouseEvent&) override { down = false; repaint(); if (act) act(false); }
    void mouseEnter(const juce::MouseEvent&) override { repaint(); }
    void mouseExit(const juce::MouseEvent&) override { repaint(); }
};

// --------------------------------------------------------------------------------------------------- header ---
// ------------------------------------------------------------------------------------- the Master's waveform ---
// (FLEXOR: "une waveform intégrée dans la partie supérieure droite de la fenêtre ... la waveform du Master ... l'agrandir
// ou la faire flotter pour la mettre sur n'importe quel écran et la superposer"): the output scrolling right to left,
// the newest at the right edge, coloured by its bands in the look picked (ui::waveColumn); small in the header (the
// FM-1's message over it, its buttons BIG and FLOAT), big over the page, or in its own window above every other
struct MasterView : Part
{
    MasterView(LBE& e, int kind) : Part(e), mode(kind) {}
    int mode;                             // 0 the header's, 1 big over the page, 2 its own window
    std::vector<LoafBreakerProcessor::MwCol> cols;
    float secs() const { return mode == 0 ? 1.5f : 4.0f; }   // (the time shown)
    // (3 Dec 2026) the master's loudness (BS.1770) and true peak, as a mastering meter reads them: shown, never applied
    static juce::String lu(float v) { return v < -70.0f ? juce::String("-") : juce::String(v, 1); }
    juce::String loudText(bool full) const
    {
        const auto& p = ed.proc;
        if (! full) return "LUFS " + lu(p.lufsS.load()) + "   TP " + lu(p.tpDb.load());
        return "M " + lu(p.lufsM.load()) + "   S " + lu(p.lufsS.load()) + "   I " + lu(p.lufsI.load()) + " LUFS     TRUE PEAK "
               + lu(p.tpDb.load()) + " dB";
    }
    juce::Rectangle<float> bigBtn() const { return { (float) getWidth() - 46.0f, 3.0f, 20.0f, 16.0f }; }
    juce::Rectangle<float> floatBtn() const { return { (float) getWidth() - 23.0f, 3.0f, 20.0f, 16.0f }; }
    juce::Rectangle<float> closeBtn() const { return { (float) getWidth() - 40.0f, 6.0f, 32.0f, 22.0f }; }
    juce::Rectangle<float> popBtn() const { return { (float) getWidth() - 124.0f, 6.0f, 80.0f, 22.0f }; }
    juce::Rectangle<float> chip(float right, int i) const   // (narrower in a narrow window)
    {
        const float w = juce::jlimit(26.0f, 48.0f, ((float) getWidth() - (mode == 1 ? 140.0f : 16.0f)) / (float) ui::WAVE_N - 4.0f);
        return { right - (ui::WAVE_N - i) * (w + 4.0f), 6.0f, w, 17.0f };
    }
    int style() const { const int st = ed.waveStyleM; return st == ui::WAVE_FM1 ? 1 + juce::jlimit(0, 3, ed.m.wstyle) : st; }
    void paint(juce::Graphics& g) override
    {
        const auto& sk = s();
        auto r = getLocalBounds().toFloat();
        g.setColour(mode == 2 ? juce::Colours::black : sk.panel);
        g.fillRect(r);
        if (mode != 2) { g.setColour(sk.line); g.drawRect(r, 1.0f); }
        const float top = mode == 0 ? 2.0f : 30.0f;
        auto a = r.withTrimmedTop(top).reduced(mode == 0 ? 2.0f : 8.0f, 2.0f);
        const int w = (int) a.getWidth();
        const double cps = ed.proc.masterColsPerSec();
        const int want = juce::jlimit(16, LoafBreakerProcessor::MW_N - 2, (int) (cps * secs()));
        cols.resize((size_t) want);
        const int n = ed.proc.masterCols(cols.data(), want);
        const float mid = a.getCentreY(), half = a.getHeight() * 0.5f - 1.0f;
        g.setColour(sk.line.withAlpha(0.6f));
        g.fillRect(a.getX(), mid, a.getWidth(), 1.0f);
        const int st = style();
        for (int x = 0; x < w && n > 0; ++x) {   // (each pixel its columns merged: their extremes, their bands' mean)
            const int c0 = (int) ((int64_t) x * n / w), c1 = juce::jmax(c0 + 1, (int) ((int64_t) (x + 1) * n / w));
            float mn = 0.0f, mx = 0.0f, lo = 0.0f, mi = 0.0f, hi = 0.0f;
            for (int c = c0; c < c1 && c < n; ++c) {
                const auto& k = cols[(size_t) c];
                mn = juce::jmin(mn, k.mn), mx = juce::jmax(mx, k.mx);
                lo += k.lo, mi += k.mi, hi += k.hi;
            }
            const float y0 = mid - juce::jlimit(0.0f, 1.0f, mx) * half, y1 = mid - juce::jlimit(-1.0f, 0.0f, mn) * half;
            if (y1 - y0 < 1.0f) continue;
            ui::waveColumn(g, st, a.getX() + (float) x, mid, y0, y1, lo, mi, hi);
        }
        g.setColour(sk.white.withAlpha(0.7f));          // (now: the right edge)
        g.fillRect(a.getRight() - 1.0f, a.getY(), 1.0f, a.getHeight());
        if (mode == 0) {                                 // the FM-1's message over it, and its buttons
            const auto& m = ed.m;
            const juce::String ta = m.say[0], tb = m.say[1];
            if (ta.isNotEmpty() || tb.isNotEmpty()) {
                g.setColour(sk.bg.withAlpha(0.72f));
                g.fillRect(r.reduced(1.0f).withWidth(juce::jmin(r.getWidth() - 50.0f, 230.0f)));
                g.setColour(sk.accent);
                ui::fitText(g, ta, juce::Rectangle<float>(6.0f, 2.0f, juce::jmin(r.getWidth() - 56.0f, 224.0f), 24.0f), ui::label(11.0f), juce::Justification::centredLeft);
                g.setColour(sk.ink);
                ui::fitText(g, tb, juce::Rectangle<float>(6.0f, 26.0f, juce::jmin(r.getWidth() - 56.0f, 224.0f), r.getHeight() - 28.0f), ui::value(22.0f), juce::Justification::centredLeft);
            }
            if (ta.isEmpty() && tb.isEmpty()) {   // (the loudness, small, where the message goes)
                g.setColour(ed.proc.tpDb.load() > -1.0f ? sk.hot : sk.dim);
                g.setFont(ui::label(9.0f));
                g.drawText(loudText(false), juce::Rectangle<float>(6.0f, r.getHeight() - 15.0f, 200.0f, 13.0f), juce::Justification::centredLeft);
            }
            if (ed.proc.controller()) {
                const bool on = ed.proc.controllerState() == 2;
                g.setColour(on ? sk.hot : sk.dim);
                g.setFont(ui::labelBold(9.0f));
                g.drawText(on ? juce::String(juce::CharPointer_UTF8("FM-1 \xe2\x97\x8f")) : juce::String("FM-1 ..."), r.withHeight(14).withTrimmedBottom(0).reduced(52, 0).translated(0, r.getHeight() - 16), juce::Justification::bottomRight);
            }
            ui::button(g, bigBtn(), ed.masterBig ? "-" : "+", ed.masterBig, false, 10.0f);
            ui::button(g, floatBtn(), "^", ed.masterWin != nullptr, false, 10.0f);
            return;
        }
        g.setColour(sk.dim);
        g.setFont(ui::label(8.5f).withExtraKerningFactor(0.14f));
        if (getWidth() > 560) g.drawText("MASTER  /  " + juce::String(secs(), 0) + " S", juce::Rectangle<float>(12.0f, 6.0f, 160.0f, 17.0f), juce::Justification::centredLeft);
        if (getWidth() > 760) {
            g.setColour(ed.proc.tpDb.load() > -1.0f ? sk.hot : sk.ink);
            g.drawText(loudText(true), juce::Rectangle<float>(170.0f, 6.0f, 420.0f, 17.0f), juce::Justification::centredLeft);
        }
        const float right = mode == 1 ? popBtn().getX() - 8.0f : r.getRight() - 8.0f;
        for (int i = 0; i < ui::WAVE_N; ++i) {
            const auto c = chip(right, i);
            const bool on = ed.waveStyleM == i;
            g.setColour(on ? sk.accent : sk.line);
            if (on) g.fillRoundedRectangle(c, 2.0f); else g.drawRoundedRectangle(c, 2.0f, 1.0f);
            g.setColour(on ? sk.bg : sk.dim);
            ui::fitText(g, ui::waveStyleName(i), c.reduced(2.0f, 0.0f), ui::labelBold(8.0f));
        }
        if (mode == 1) {
            ui::button(g, popBtn(), "FLOAT", false, false, 10.0f);
            ui::button(g, closeBtn(), "X", false, false, 11.0f);
        }
    }
    void mouseDown(const juce::MouseEvent& e) override
    {
        const auto p = e.position;
        if (mode == 0) {
            if (bigBtn().contains(p)) { ed.masterBig = ! ed.masterBig; ed.relayout(); return; }
            if (floatBtn().contains(p)) { ed.masterFloat(ed.masterWin == nullptr); return; }
            return;
        }
        if (mode == 1 && closeBtn().contains(p)) { ed.masterBig = false; ed.relayout(); return; }
        if (mode == 1 && popBtn().contains(p)) { ed.masterBig = false; ed.relayout(); ed.masterFloat(true); return; }
        const float right = mode == 1 ? popBtn().getX() - 8.0f : (float) getWidth() - 8.0f;
        for (int i = 0; i < ui::WAVE_N; ++i)
            if (chip(right, i).contains(p)) {
                ed.waveStyleM = i;
                ui::settings().getUserSettings()->setValue("waveStyleM", i);
                repaint();
                return;
            }
    }
};

struct Header : Part
{
    explicit Header(LBE& e) : Part(e)
    {
        play = std::make_unique<PixButton>(e, "PLAY", [&e](bool d) { if (d) e.tap(LB_PLAY); });
        play->th = 16.0f;
        addAndMakeVisible(*play);
        menu = std::make_unique<PixButton>(e, "MENU", [&e](bool d) { if (d) e.menu(); });
        addAndMakeVisible(*menu);
        // (FLEXOR: "un bouton de fenêtre cliquable pour mettre en plein écran avec bordure"): the window maximised, or back
        maxi = std::make_unique<PixButton>(e, "", [&e](bool d) { if (d) e.screenMode(e.screen == 3 ? 0 : 3); });
        maxi->icon = 1;
        addAndMakeVisible(*maxi);
        sync = std::make_unique<PixButton>(e, "SYNC", [&e](bool d) {
            if (! d) return;
            auto* p = e.proc.params.getParameter("sync");
            p->setValueNotifyingHost(p->getValue() > 0.5f ? 0.0f : 1.0f);
        });
        addAndMakeVisible(*sync);
        // (3 Dec 2026, FLEXOR: "un mode DAW"): DAW mode on / off; lit while on, "DAW >" while a clip opens it
        daw = std::make_unique<PixButton>(e, "DAW", [&e](bool d) {
            if (! d) return;
            auto* p = e.proc.params.getParameter("daw");
            p->setValueNotifyingHost(p->getValue() > 0.5f ? 0.0f : 1.0f);
        });
        addAndMakeVisible(*daw);
        xmode = std::make_unique<PixButton>(e, "X", [&e](bool d) { if (d) juce::MessageManager::callAsync([&e] { e.setXMode(true); }); });
        addAndMakeVisible(*xmode);
        addAndMakeVisible(master);
    }
    MasterView master { ed, 0 };
    std::unique_ptr<PixButton> play, menu, sync, maxi, daw, xmode;
    float vl = 0, vr = 0, hl = 0, hr = 0, tdrag = 0.0f;
    bool tempoHover = false, tempoDrag = false;
    // the tempo: dragged up / down or the wheel, 1 BPM a step (SELECT never touches it in the VST)
    static juce::Rectangle<float> tempoArea() { return { 500, 8, 136, 64 }; }
    // the break (FLEXOR: "cliquer sur le nom du break ouvre une liste déroulante ... next break et previous break en
    // dessous du nom du break"): its name a menu by category, < PLAYLIST > under it
    static juce::Rectangle<float> breakName() { return { 724, 22, 216, 36 }; }
    static juce::Rectangle<float> breakPrev() { return { 724, 60, 26, 20 }; }
    static juce::Rectangle<float> breakList() { return { 754, 60, 156, 20 }; }
    static juce::Rectangle<float> breakNext() { return { 914, 60, 26, 20 }; }
    int brkHover = 0;
    void tempo(int n) { if (n) ed.proc.send(LoafBreakerProcessor::CmdTempo, 0, n); }
    void mouseMove(const juce::MouseEvent& e) override
    {
        const int bh = breakName().contains(e.position) ? 1 : breakPrev().contains(e.position) ? 2 : breakList().contains(e.position) ? 3 : breakNext().contains(e.position) ? 4 : 0;
        if (bh != brkHover) { brkHover = bh; setMouseCursor(bh ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor); repaint(); }
        const bool h = tempoArea().contains(e.position);
        if (h != tempoHover) { tempoHover = h; setMouseCursor(h ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::NormalCursor); repaint(); }
    }
    void mouseExit(const juce::MouseEvent&) override { if (tempoHover) { tempoHover = false; setMouseCursor(juce::MouseCursor::NormalCursor); repaint(); } }
    void mouseDown(const juce::MouseEvent& e) override
    {
        if (breakName().contains(e.position)) { ed.breakMenu(); return; }
        if (breakPrev().contains(e.position)) { ed.proc.breakStep(-1); return; }
        if (breakNext().contains(e.position)) { ed.proc.breakStep(1); return; }
        if (breakList().contains(e.position)) { ed.playlistEditor(); return; }
        tempoDrag = tempoArea().contains(e.position);
        tdrag = 0.0f;
    }
    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (! tempoDrag) return;
        const float y = (float) -e.getDistanceFromDragStartY();
        const int n = (int) ((y - tdrag) / 6.0f);
        if (n != 0) { tdrag += n * 6.0f; tempo(n); }
    }
    void mouseUp(const juce::MouseEvent&) override { tempoDrag = false; }
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        if (tempoArea().contains(e.position)) tempo(w.deltaY > 0 ? 1 : w.deltaY < 0 ? -1 : 0);
    }
    void resized() override
    {
        play->setBounds(380, 18, 110, 48);
        sync->setBounds(640, 46, 70, 20);
        daw->setBounds(640, 22, 70, 20);
        menu->setBounds(getWidth() - 96, 22, 80, 40);
        maxi->setBounds(getWidth() - 146, 22, 42, 40);
        xmode->setBounds(getWidth() - 196, 22, 46, 40);   // (mode X: VST-X's window)
        master.setBounds(1036, 10, 170 + juce::jmax(0, getWidth() - W), 64);   // (the Master's waveform: wider with the window)
    }
    void paint(juce::Graphics& g) override
    {
        const auto& sk = s();
        auto r = getLocalBounds().toFloat();
        g.setColour(sk.bg);
        g.fillRect(r);
        // LOAF LORD's face, in the skin's light
        auto f = ui::face();
        if (f.isValid()) {
            g.setOpacity(0.95f);
            g.drawImage(f, juce::Rectangle<float>(10, 4, 78, 78), juce::RectanglePlacement::centred);
            g.setOpacity(1.0f);
        }
        ui::name(g, { 98.0f, 4.0f, 270.0f, 58.0f }, sk.hot);
        const bool told = juce::Time::getMillisecondCounterHiRes() < ed.toastUntil;   // (what was just done, said under the name)
        g.setColour(told ? sk.hot : sk.dim);
        ui::fitText(g, told ? ed.toastText : juce::String(ed.proc.ownEdition() ? "BLACK  -  BY FLEXOR" : "BY FLEXOR"), { 100.0f, 63.0f, 270.0f, 18.0f },
                    told ? ui::labelBold(14.0f) : ui::label(10.0f), juce::Justification::centredLeft);
        // tempo
        const auto& m = ed.m;
        g.setColour(sk.dim);
        g.setFont(ui::label(11.0f));
        g.drawText(tempoHover ? "TEMPO  (DRAG)" : "TEMPO", 510, 14, 120, 12, juce::Justification::centredLeft);
        if (tempoHover) { g.setColour(sk.line); g.drawRect(tempoArea(), 1.0f); }
        g.setColour(sk.hot);
        g.setFont(ui::value(46.0f));
        g.drawText(juce::String(m.bpm, 1), 506, 24, 130, 44, juce::Justification::centredLeft);
        sync->on = ed.proc.params.getRawParameterValue("sync")->load() > 0.5f;
        {
            const int ds = ed.proc.dawState();
            daw->on = ds != 0;
            const juce::String t = ds == 2 ? "DAW >" : "DAW";
            if (daw->text != t) { daw->text = t; daw->repaint(); }
        }
        play->on = m.playing != 0;
        play->text = m.playing ? "STOP" : "PLAY";
        // the break and the pattern
        g.setColour(sk.dim);
        g.setFont(ui::label(11.0f));
        g.drawText("BREAK  (CLICK: THE LIST)", 730, 8, 200, 12, juce::Justification::centredLeft);
        if (m.pat[0] == 'C') {           // (ABI 31, the firmware's header: a chain playing "C1 P3", picked "C2>")
            const bool asked = m.pat[2] == '>';
            g.setColour(asked ? sk.hot : sk.ink);
            g.drawText(juce::String("CHAIN ") + juce::String(m.pat).substring(0, 2) + (asked ? " >" : ""), 950, 14, 80, 12, juce::Justification::centredLeft);
            g.setColour(sk.dim);
        } else
            g.drawText("PATTERN", 950, 14, 80, 12, juce::Justification::centredLeft);
        if (brkHover == 1) { g.setColour(sk.panel2); g.fillRect(breakName()); }
        g.setColour(brkHover == 1 ? sk.hot : sk.ink);
        ui::fitText(g, juce::String(m.brk) + juce::String(juce::CharPointer_UTF8(" \xe2\x96\xbe")), breakName().reduced(4.0f, 0.0f), ui::value(32.0f), juce::Justification::centredLeft);
        {
            const auto pl = ed.proc.playlist();
            const int at = pl.indexOf(juce::String(m.brk).trim());
            ui::button(g, breakPrev(), "<", false, brkHover == 2, 12.0f);
            ui::button(g, breakNext(), ">", false, brkHover == 4, 12.0f);
            ui::button(g, breakList(), pl.isEmpty() ? juce::String("PLAYLIST (EMPTY)") : "PLAYLIST " + (at >= 0 ? juce::String(at + 1) : juce::String("-")) + "/" + juce::String(pl.size()),
                       false, brkHover == 3, 10.5f);
        }
        g.setFont(ui::value(38.0f));
        if (m.pat_state == 2)            // (ABI 31: another pattern or a chain asked, the FM-1's amber)
            g.setColour(sk.hot);
        g.drawText("P" + juce::String(m.pattern).paddedLeft('0', 2), 948, 26, 80, 40, juce::Justification::centredLeft);
        if (! m.novice && m.bp[0]) {      // (the firmware's 0.9.128: BRK SEQ's pattern next to P1, asked: amber, off: dim)
            g.setColour(m.bp_state == 2 ? sk.hot : m.bp_state == 1 ? sk.ink : sk.dim);
            g.setFont(ui::labelBold(11.0f));
            g.drawText(juce::String(m.bp), 950, 64, 84, 14, juce::Justification::centredLeft, true);
        }
        const float dxr = (float) getWidth() - (float) W;   // (the right side follows the window's width; the message: MasterView's)
        // the meters
        for (int c = 0; c < 2; ++c) {
            const float v = c ? vr : vl, hld = c ? hr : hl;
            juce::Rectangle<float> bar(1213.0f + dxr + c * 15.0f, 12, 12, 60);   // (left of mode X's button: under it until 26 Dec 2026)
            const int segs = 15;
            for (int i = 0; i < segs; ++i) {
                const float t = (float) i / segs;
                auto seg = juce::Rectangle<float>(bar.getX(), bar.getBottom() - (i + 1) * 4.0f, 12, 3);
                const bool lit = v > t;
                g.setColour(lit ? (t > 0.85f ? sk.hot : sk.accent) : sk.line);
                if (std::abs(hld - t) < 1.0f / segs) g.setColour(sk.hot);
                g.fillRect(seg);
            }
        }
        g.setColour(sk.line);
        g.fillRect(0.0f, r.getBottom() - 1.0f, r.getWidth(), 1.0f);
    }
    void meters(float l, float r)
    {
        const float was = vl + vr + hl + hr;
        auto toV = [](float x) { return juce::jlimit(0.0f, 1.0f, (juce::Decibels::gainToDecibels(x, -48.0f) + 48.0f) / 48.0f); };
        vl = juce::jmax(toV(l), vl * 0.85f);
        vr = juce::jmax(toV(r), vr * 0.85f);
        hl = juce::jmax(vl, hl - 0.01f);
        hr = juce::jmax(vr, hr - 0.01f);
        if (vl + vr + hl + hr != was) repaint(1212 + getWidth() - W, 10, 30, 64);
    }
};

// ------------------------------------------------------------------------------------------ categories, tabs ---
static void navFrame(juce::Graphics& g, juce::Rectangle<float> r, float glow, float rad = 4.0f)   // (where a move landed)
{
    if (glow <= 0.0f) return;
    const auto& sk = ui::cur();
    g.setColour(sk.hot.withAlpha(0.18f * glow));
    g.fillRoundedRectangle(r.expanded(3.0f), rad + 2.0f);
    g.setColour(sk.hot.withAlpha(glow));
    g.drawRoundedRectangle(r.expanded(2.0f), rad + 1.0f, 3.0f);
}

struct Categories : Part
{
    explicit Categories(LBE& e) : Part(e), hist(e.proc, false, [&e](const juce::String& t) { e.toast(t); }) { addAndMakeVisible(hist); }
    HistBar hist;                        // (28 Dec 2026: UNDO, REDO, A | B, right)
    void resized() override { hist.setBounds(getWidth() - 266, 6, 260, 32); }
    int hover = -1;
    juce::Rectangle<float> cell(int i) const { return { 10.0f + i * 118.0f, 6.0f, 112.0f, 32.0f }; }
    void paint(juce::Graphics& g) override
    {
        const auto& sk = s();
        g.setColour(sk.bg);
        g.fillAll();
        for (int i = 0; i < NDOMS; ++i) {
            ui::button(g, cell(i), DOMS[i].name, juce::String(ed.m.dom) == DOMS[i].name, hover == i, 14.0f);
            if (juce::String(ed.m.dom) == DOMS[i].name) navFrame(g, cell(i), ed.navGlow(0));
        }
        // the page's path, right
        juce::String path = juce::String(ed.m.dom);
        if (juce::String(ed.m.label) != ed.m.dom && ed.m.label[0]) path << "  /  " << ed.m.label;
        if (ed.m.tab_on >= 0 && ed.m.tab_on < ed.m.ntabs) path << "  /  " << ed.m.tabs[ed.m.tab_on];
        if (ed.m.part[0]) path << "  /  " << ed.m.part;
        g.setColour(sk.dim);
        ui::fitText(g, path, { 960.0f, 6.0f, (float) getWidth() - 960.0f - 280.0f, 32.0f }, ui::label(10.0f), juce::Justification::centredRight);
    }
    void mouseMove(const juce::MouseEvent& e) override { int h = hit(e.position); if (h != hover) { hover = h; repaint(); } }
    void mouseExit(const juce::MouseEvent&) override { hover = -1; repaint(); }
    int hit(juce::Point<float> p) const { for (int i = 0; i < NDOMS; ++i) if (cell(i).contains(p)) return i; return -1; }
    void mouseDown(const juce::MouseEvent& e) override { int h = hit(e.position); if (h >= 0) ed.goDomain(h); }
};

struct Tabs : Part
{
    explicit Tabs(LBE& e) : Part(e) {}
    std::vector<std::pair<juce::Rectangle<float>, int>> cells;   // (a tab, or -1..-3 the sources, -10 / -11 the part)
    int hover = -9999;
    void paint(juce::Graphics& g) override
    {
        const auto& sk = s();
        g.setColour(sk.bg);
        g.fillAll();
        cells.clear();
        float x = 10.0f;
        if (juce::String(ed.m.dom) == "SOUNDS") {        // the sources: KICK, DRUMS, BREAK
            static const char* SRC[3] = { "KICK", "DRUMS", "BREAK" };
            for (int i = 0; i < 3; ++i) {
                juce::Rectangle<float> r(x, 4.0f, 82.0f, 26.0f);
                ui::button(g, r, SRC[i], juce::String(ed.m.label) == SRC[i], hover == -1 - i, 11.0f);
                cells.push_back({ r, -1 - i });
                x += 86.0f;
            }
            g.setColour(sk.line);
            g.fillRect(x + 4.0f, 6.0f, 2.0f, 22.0f);
            x += 14.0f;
        }
        for (int i = 0; i < ed.m.ntabs; ++i) {
            const juce::String t = ed.m.tabs[i];
            const float w = juce::jmax(74.0f, juce::GlyphArrangement::getStringWidth(ui::label(11.0f), t) + 26.0f);
            juce::Rectangle<float> r(x, 4.0f, w, 26.0f);
            if (r.getRight() > (float) getWidth() - 410.0f) break;
            ui::button(g, r, t, i == ed.m.tab_on, hover == i, 11.0f);
            if (i == ed.m.tab_on) navFrame(g, r, ed.navGlow(1));
            cells.push_back({ r, i });
            x += w + 4.0f;
        }
        // the tools, right: SHIFT (SEL held), PRESET < >, SAVE, OCT - +
        static const char* T[7] = { "SHIFT", "<", "PRESET", ">", "SAVE", "OCT -", "OCT +" };
        for (int i = 0; i < 7; ++i) {
            if (i == 2) {
                g.setColour(sk.dim);
                ui::fitText(g, "PRESET", tool(i), ui::label(11.0f));
                continue;
            }
            ui::button(g, tool(i), T[i], (i == 0 && ed.m.sel) || (i == 0 && shiftHeld), hover == -20 - i, 11.0f);
            cells.push_back({ tool(i), -20 - i });
        }
    }
    bool shiftHeld = false;
    juce::Rectangle<float> tool(int i) const
    {
        static const float X[7] = { 1040, 1110, 1140, 1194, 1230, 1300, 1366 }, Wd[7] = { 64, 28, 52, 28, 64, 60, 60 };
        return { X[i] + (float) getWidth() - (float) W, 4.0f, Wd[i], 26.0f };
    }
    int hit(juce::Point<float> p) const { for (auto& c : cells) if (c.first.contains(p)) return c.second; return -9999; }
    void mouseMove(const juce::MouseEvent& e) override { int h = hit(e.position); if (h != hover) { hover = h; repaint(); } }
    void mouseExit(const juce::MouseEvent&) override { hover = -9999; repaint(); }
    void mouseDown(const juce::MouseEvent& e) override
    {
        const int h = hit(e.position);
        if (h >= 0 && ed.m.tab_on >= 0)
            ed.turn(LB_SELECT, h - ed.m.tab_on);
        else if (h >= -3 && h <= -1) {
            static const char* SRC[3] = { "KICK", "DRUMS", "BREAK" };
            ed.goSource(SRC[-1 - h]);
        } else if (h == -20) { shiftHeld = true; ed.hold(LB_SEL, true); repaint(); }
        else if (h == -21 || h == -23) ed.turn(LB_PRESET, h == -21 ? -1 : 1);
        else if (h == -24) ed.tap(LB_SAVE);
        else if (h == -25 || h == -26) { octHeld = h == -25 ? LB_OCTDN : LB_OCTUP; ed.hold(octHeld, true); }
    }
    int octHeld = -1;
    void mouseUp(const juce::MouseEvent&) override
    {
        if (shiftHeld) { shiftHeld = false; ed.hold(LB_SEL, false); repaint(); }
        if (octHeld >= 0) { ed.hold(octHeld, false); octHeld = -1; }
    }
};

// --------------------------------------------------------------------------------------------------- the wave ---
// the break, big and detailed (FLEXOR, 25 Nov 2026: "pour les breaks j'aimerais une waveform plus détaillée"): each
// pixel column its min and max, coloured as the FM-1's RGB view (the lows red, the mids green, the highs blue), the
// slices numbered with their keys, the 32 steps, the playhead; a click plays the slice
static void styleChips(juce::Graphics& g, const ui::Skin& sk, float right, int cur)   // the waveform's looks, right to left
{
    for (int i = 0; i < ui::WAVE_N; ++i) {
        juce::Rectangle<float> c(right - (ui::WAVE_N - i) * 52.0f, 5.0f, 48.0f, 17.0f);
        const bool on = cur == i;
        g.setColour(on ? sk.accent : sk.line);
        if (on) g.fillRoundedRectangle(c, 2.0f); else g.drawRoundedRectangle(c, 2.0f, 1.0f);
        g.setColour(on ? sk.bg : sk.dim);
        g.setFont(ui::labelBold(8.0f));
        g.drawText(ui::waveStyleName(i), c, juce::Justification::centred);
    }
}
static int styleChipAt(juce::Point<float> p, float right)
{
    for (int i = 0; i < ui::WAVE_N; ++i)
        if (juce::Rectangle<float>(right - (ui::WAVE_N - i) * 52.0f, 5.0f, 48.0f, 17.0f).contains(p)) return i;
    return -1;
}

struct WavePanel : Part
{
    explicit WavePanel(LBE& e) : Part(e) {}
    int held = -1;
    juce::Rectangle<float> area() const { return { 8.0f, 26.0f, (float) getWidth() - 16.0f, (float) getHeight() - 62.0f }; }
    void paint(juce::Graphics& g) override
    {
        const auto& sk = s();
        auto r = getLocalBounds().toFloat();
        g.setColour(sk.bg.brighter(0.02f));
        g.fillRoundedRectangle(r, 6.0f);
        g.setColour(sk.line);
        g.drawRoundedRectangle(r.reduced(0.5f), 6.0f, 1.0f);
        const auto& w = ed.wave;
        const int ns = (int) w.slices.size();
        g.setColour(sk.dim);
        g.setFont(ui::label(8.5f).withExtraKerningFactor(0.14f));
        g.drawText("BREAK  /  " + juce::String(ed.m.brk) + "  /  " + juce::String(ns) + " SLICES", 14, 4, 600, 20, juce::Justification::centredLeft);
        auto a = area();
        const float mid = a.getCentreY(), half = a.getHeight() * 0.5f - 2.0f;
        const float play = ed.m.playing && ed.m.step >= 0 ? (float) (ed.m.step % 32) / 32.0f : -1.0f;
        if (juce::String(ed.m.dom) == "LIVE" && ed.m.ch_n > 0) {   // (ABI 31, the firmware's 15 Dec 2026 HOME bands: the
            const int cn = juce::jmin(8, ed.m.ch_n);              // chain's places, the one playing lit, where a drop lands
            const float cw = a.getWidth() / (float) cn;           // brighter, the one a drop goes to blinking)
            const bool blink = (juce::Time::getMillisecondCounter() >> 8 & 1u) != 0;
            for (int i = 0; i < cn; ++i) {
                const juce::Colour c = i == ed.m.ch_drop ? (blink ? sk.white : sk.dim) : i == ed.m.ch_at ? sk.hot
                                     : (ed.m.ch_land >> i & 1u) ? sk.ink.withAlpha(0.7f) : sk.line.brighter(0.2f);
                g.setColour(c);
                g.fillRect(a.getX() + (float) i * cw + 1.0f, a.getY() - 4.0f, cw - 4.0f, 3.0f);
            }
        }
        // the slices: the one playing (or held) lit, every fourth a darker line
        for (int i = 0; i < ns; ++i) {
            const float x0 = a.getX() + w.slices[(size_t) i] * a.getWidth();
            const float x1 = i + 1 < ns ? a.getX() + w.slices[(size_t) i + 1] * a.getWidth() : a.getRight();
            const bool now = i == ed.m.slice || i == held;
            if (now) { g.setColour(sk.accent.withAlpha(0.08f)); g.fillRect(x0, a.getY(), x1 - x0, a.getHeight()); }
            g.setColour(i % 4 == 0 ? sk.line.brighter(0.2f) : sk.line.withAlpha(0.6f));
            g.fillRect(x0, a.getY(), 1.0f, a.getHeight());
        }
        g.setColour(sk.line.withAlpha(0.7f));
        g.fillRect(a.getX(), mid, a.getWidth(), 1.0f);
        styleChips(g, sk, (float) getWidth() - 8.0f, ed.waveStyleB);
        const int st = ed.waveStyle(false);
        const int n = (int) w.mm.size() / 2, nb = (int) w.cols.size() / 4;
        if (n > 0 && nb > 0) {
            for (int x = 0; x < (int) a.getWidth(); ++x) {
                const int c = juce::jlimit(0, n - 1, (int) ((float) x / a.getWidth() * n));
                const int cb = juce::jlimit(0, nb - 1, (int) ((float) x / a.getWidth() * nb));
                const float lo = w.cols[(size_t) (4 * cb + 1)], mi = w.cols[(size_t) (4 * cb + 2)], hi = w.cols[(size_t) (4 * cb + 3)];
                const float mn = w.mm[(size_t) (2 * c)], mx = w.mm[(size_t) (2 * c + 1)];
                const bool past = play >= 0.0f && (float) x / a.getWidth() > play;
                const float y0 = mid - juce::jlimit(-1.0f, 1.0f, mx) * half, y1 = mid - juce::jlimit(-1.0f, 1.0f, mn) * half;
                ui::waveColumn(g, st, a.getX() + (float) x, mid, y0, juce::jmax(y0 + 1.0f, y1), lo, mi, hi, past ? 0.55f : 1.0f);
            }
        }
        for (int i = 0; i < ns; ++i) {           // (the slices' numbers, over the wave)
            const float x0 = a.getX() + w.slices[(size_t) i] * a.getWidth();
            const bool now = i == ed.m.slice || i == held;
            g.setColour(sk.bg.withAlpha(0.7f));
            g.fillRoundedRectangle((float) x0 + 3.0f, a.getY() + 2.0f, i >= 9 ? 18.0f : 12.0f, 14.0f, 2.0f);
            g.setColour(now ? sk.hot : sk.dim);
            g.setFont(ui::labelBold(9.0f));
            g.drawText(juce::String(i + 1), (int) x0 + 3, (int) a.getY() + 2, i >= 9 ? 18 : 12, 14, juce::Justification::centred);
        }
        if (play >= 0.0f) {
            g.setColour(sk.white.withAlpha(0.25f));
            g.fillRect(a.getX() + play * a.getWidth() - 3.0f, a.getY(), 8.0f, a.getHeight());
            g.setColour(sk.white);
            g.fillRect(a.getX() + play * a.getWidth(), a.getY(), 2.0f, a.getHeight());
        }
        // the 32 steps, then the slices' keys
        const float sw = a.getWidth() / 32.0f;
        for (int i = 0; i < 32; ++i) {
            juce::Rectangle<float> c(a.getX() + i * sw + 1.0f, a.getBottom() + 8.0f, sw - 3.0f, 9.0f);
            const bool now = ed.m.playing && ed.m.step >= 0 && ed.m.step % 32 == i;
            g.setColour(now ? sk.hot : i % 4 == 0 ? sk.line.brighter(0.3f) : sk.line);
            g.fillRoundedRectangle(c, 1.5f);
        }
        auto& km = KeyMap::get();
        const float kw = a.getWidth() / 16.0f;
        g.setFont(ui::labelBold(9.0f));
        for (int i = 0; i < 16; ++i) {
            g.setColour(i == ed.m.key ? sk.hot : sk.dim.withAlpha(0.7f));
            g.drawText(km.labelOf(KeyAction::White, i), juce::Rectangle<float>(a.getX() + i * kw, a.getBottom() + 20.0f, kw, 14.0f), juce::Justification::centred);
        }
    }
    int sliceAt(float x) const
    {
        const auto a = area();
        const float t = (x - a.getX()) / a.getWidth();
        int k = -1;
        for (size_t i = 0; i < ed.wave.slices.size(); ++i)
            if (t >= ed.wave.slices[i]) k = (int) i;
        return k;
    }
    void mouseDown(const juce::MouseEvent& e) override
    {
        if (const int c = styleChipAt(e.position, (float) getWidth() - 8.0f); c >= 0) { ed.setWaveStyle(false, c); repaint(); return; }
        held = sliceAt(e.position.x);
        if (held >= 0 && held < 16) ed.key(false, held, true);
        repaint();
    }
    void mouseUp(const juce::MouseEvent&) override
    {
        if (held >= 0 && held < 16) ed.key(false, held, false);
        held = -1;
        repaint();
    }
};

static std::optional<float> iconAt(const juce::String& v, float u);
// ------------------------------------------------------------------------------------ the sound, drawn big ---
// (FLEXOR, 25 Nov 2026: "dans le menu kick un vrai visuel sur le kick, une vraie waveform"): the kick (or the drum) as
// the FM-1's engine plays it (lb_pic: its kick_wave and kick_rgb), the view zoomed on the tab's part of it (ATTACK its
// first 60 ms, BODY 400 ms, TAIL the whole kick), its END marked; beside it the kick's card (its 20 memories, ECOUTER,
// COPIER, its layers) or the drums' (SN HH CP, their presets, their steps)
struct SoundHero : Part
{
    explicit SoundHero(LBE& e) : Part(e) {}
    int what = 0;                         // 0 the kick, 1..3 SN HH CP
    static constexpr float X0 = 16.0f, CY = 124.0f, A = 94.0f;
    float SW = 1032.0f, WW = 1000.0f;    // (the picture's width: the window's, the card's 384 px beside it)
    void resized() override { SW = (float) getWidth() - 392.0f; WW = SW - 32.0f; }
    static int autoMs(const juce::String& tab, int what)
    {
        if (what) return what == 2 ? 300 : 400;
        if (tab == "ATTACK") return 60;
        if (tab == "BODY" || tab == "DIST" || tab == "DIRT") return 400;   // (DIST: DIRT until 0.9.81)
        if (tab == "TAIL") return 1500;
        return 700;
    }
    int ms() const { return ed.picZoom > 0 ? ed.picZoom : autoMs(tabName(), what); }
    juce::String tabName() const { return ed.m.tab_on >= 0 && ed.m.tab_on < ed.m.ntabs ? juce::String(ed.m.tabs[ed.m.tab_on]) : juce::String(); }
    juce::Rectangle<float> zoomChip(int i) const { return { SW - 4.0f - (4 - i) * 54.0f, 5.0f, 50.0f, 17.0f }; }
    juce::Rectangle<float> mem(int i) const { const float w = 34.0f; return { SW + 8.0f + 16.0f + (i % 10) * (w + 1.5f), 70.0f + (i / 10) * 23.0f, w, 20.0f }; }
    juce::Rectangle<float> btn(int i) const { const float w = 82.75f; return { SW + 8.0f + 16.0f + i * (w + 5.0f), 124.0f, w, 32.0f }; }
    juce::Rectangle<float> drumRow(int i) const { return { SW + 8.0f + 12.0f, 12.0f + i * 80.0f, 360.0f, 74.0f }; }
    float endMs() const                   // TAIL's END, from the tab's parts (OFF: none)
    {
        for (auto& p : ed.parts.parts)
            for (int k = 0; k < 4; ++k)
                if (juce::String(p.kname[k]) == "END") {
                    const juce::String v(p.kval[k]);
                    if (v.containsOnly("0123456789MS ")) return v.getFloatValue();
                }
        return -1.0f;
    }
    void paint(juce::Graphics& g) override
    {
        const auto& sk = s();
        const auto& p = ed.pic;
        juce::Rectangle<float> sc(0, 0, SW, (float) getHeight());
        g.setColour(sk.bg.brighter(0.02f));
        g.fillRoundedRectangle(sc, 6.0f);
        g.setColour(sk.line);
        g.drawRoundedRectangle(sc.reduced(0.5f), 6.0f, 1.0f);
        const int m = ms();
        static const char* DN[3] = { "SNARE", "HAT", "CLAP" };
        juce::String t = what ? juce::String(DN[(what - 1) % 3]) + "  /  " + juce::String(ed.m.dpre[(what - 1) % 3])
                              : "KICK " + juce::String(ed.m.kslot) + "  /  " + juce::String(ed.m.kpre) + "  /  " + tabName();
        t << "  /  " << (m >= 1000 ? juce::String(m / 1000.0, 1) + " S" : juce::String(m) + " MS");
        g.setColour(sk.dim);
        g.setFont(ui::label(8.5f).withExtraKerningFactor(0.14f));
        g.drawText(t, 14, 4, 700, 20, juce::Justification::centredLeft);
        static const char* Z[4] = { "60 MS", "400 MS", "1.5 S", "AUTO" };
        static const int ZM[4] = { 60, 400, 1500, 0 };
        for (int i = 0; i < 4; ++i) {
            const bool on = ed.picZoom == ZM[i];
            auto c = zoomChip(i);
            g.setColour(on ? sk.ink : sk.line);
            if (on) g.fillRoundedRectangle(c, 2.0f); else g.drawRoundedRectangle(c, 2.0f, 1.0f);
            g.setColour(on ? sk.bg : sk.dim);
            g.setFont(ui::labelBold(8.0f));
            g.drawText(Z[i], c, juce::Justification::centred);
        }
        styleChips(g, sk, SW - 226.0f, ed.waveStyleS);
        const int st = ed.waveStyle(true);
        g.setColour(sk.line.withAlpha(0.8f));
        g.fillRect(X0, CY, WW, 1.0f);
        const bool fresh = p.what == what && p.ms == m && p.n > 0;
        if (fresh) {
            const int n = p.n;
            juce::Path outline;
            for (int x = 0; x < (int) WW; ++x) {
                const int c = juce::jlimit(0, n - 1, (int) ((float) x / WW * n));
                const float* v = &p.cols[(size_t) (5 * c)];
                const auto col = ui::rgb(v[1], v[2], v[3]);
                if (st != ui::WAVE_ACTUEL) {     // the FM-1's looks: the level both ways, coloured by its bands
                    const float h = juce::jmax(1.0f, v[4] * A);
                    ui::waveColumn(g, st, X0 + x, CY, CY - h, CY + h, v[1], v[2], v[3]);
                } else if (what == 0) {          // the kick: its wave, cycle by cycle, filled from the middle
                    const float y = CY - juce::jlimit(-1.0f, 1.0f, v[0]) * A;
                    g.setColour(col.withAlpha(0.35f));
                    g.fillRect(X0 + x, juce::jmin(y, CY - v[4] * A), 1.0f, std::abs(y - (CY - v[4] * A)) + 0.0f);
                    g.setColour(col);
                    g.fillRect(X0 + x, juce::jmin(y, CY), 1.0f, juce::jmax(1.0f, std::abs(y - CY)));
                    if (x == 0) outline.startNewSubPath(X0, CY - v[4] * A); else outline.lineTo(X0 + x, CY - v[4] * A);
                } else {                         // a drum: its level, both ways
                    const float h = juce::jmax(1.0f, v[4] * A);
                    g.setColour(col);
                    g.fillRect(X0 + x, CY - h, 1.0f, 2.0f * h);
                }
            }
            if (what == 0 && st == ui::WAVE_ACTUEL) {
                g.setColour(sk.white.withAlpha(0.35f));
                g.strokePath(outline, juce::PathStrokeType(1.0f));
            }
        } else {
            g.setColour(sk.dim.withAlpha(0.6f));
            g.setFont(ui::label(10.0f));
            g.drawText("...", juce::Rectangle<float>(X0, CY - 20, WW, 40), juce::Justification::centred);
        }
        if (what == 0 && (tabName() == "DIST" || tabName() == "DIRT") && p.wy.size() > 1) {
            // DISTO's wavetable (the firmware's 0.9.129): the curve the kick goes through at DISTO's drive, as the FM-1's WT
            // page draws it (lb_wt); SCAN set: the curve at the hit dimmed under it
            juce::Rectangle<float> b(SW - 182.0f, 30.0f, 168.0f, 168.0f);
            g.setColour(sk.bg.withAlpha(0.88f));
            g.fillRoundedRectangle(b, 4.0f);
            g.setColour(sk.line);
            g.drawRoundedRectangle(b, 4.0f, 1.0f);
            g.setColour(sk.line.withAlpha(0.6f));
            g.drawLine(b.getCentreX(), b.getY() + 6, b.getCentreX(), b.getBottom() - 6, 1.0f);
            g.drawLine(b.getX() + 6, b.getCentreY(), b.getRight() - 6, b.getCentreY(), 1.0f);
            auto curve = [&](const std::vector<float>& v) {
                juce::Path c;
                const int nn = (int) v.size();
                for (int i = 0; i < nn; ++i) {
                    const float px = b.getX() + 10.0f + (float) i / (float) (nn - 1) * (b.getWidth() - 20.0f);
                    const float py = b.getCentreY() - juce::jlimit(-1.0f, 1.0f, v[(size_t) i]) * (b.getHeight() * 0.5f - 16.0f);
                    if (i == 0) c.startNewSubPath(px, py); else c.lineTo(px, py);
                }
                return c;
            };
            if (p.wya != p.wy) {
                g.setColour(sk.dim.withAlpha(0.7f));
                g.strokePath(curve(p.wya), juce::PathStrokeType(1.2f));
            }
            g.setColour(p.won ? sk.hot : sk.dim);
            g.strokePath(curve(p.wy), juce::PathStrokeType(2.0f));
            g.setFont(ui::labelBold(9.0f));
            g.drawText(p.wtable + "  " + p.wplace, b.reduced(8.0f, 4.0f), juce::Justification::topLeft);
            g.setColour(sk.dim);
            g.setFont(ui::label(7.5f));
            g.drawText(p.won ? "WAVETABLE" : "DISTO OFF", b.reduced(8.0f, 4.0f), juce::Justification::bottomRight);
        }
        if (what == 0 && tabName() == "TAIL") {  // the END, where it cuts
            const float e = endMs();
            if (e > 0.0f && e < (float) m) {
                const float x = X0 + e / (float) m * WW;
                g.setColour(sk.hot);
                for (float y = 30.0f; y < 220.0f; y += 9.0f) g.fillRect(x, y, 1.5f, 5.0f);
                g.setFont(ui::labelBold(9.0f));
                g.drawText("END  " + juce::String((int) e) + " MS", (int) x + 6, 28, 140, 14, juce::Justification::centredLeft);
            }
        }
        // the time
        g.setColour(sk.line.withAlpha(0.8f));
        g.fillRect(0.0f, 226.0f, SW, 1.0f);
        const int stepMs = m <= 60 ? 10 : m <= 300 ? 50 : m <= 400 ? 50 : m <= 700 ? 100 : 250;
        g.setFont(ui::label(8.0f));
        for (int tt = 0; tt <= m; tt += stepMs) {
            const float x = X0 + (float) tt / (float) m * WW;
            g.setColour(sk.line.brighter(0.15f));
            g.fillRect(x, 228.0f, 1.0f, 6.0f);
            g.setColour(sk.dim.withAlpha(0.7f));
            g.drawText(tt >= 1000 ? juce::String(tt / 1000.0, tt % 1000 ? 2 : 0) + " S" : juce::String(tt) + " MS", (int) x + 3, 234, 60, 14, juce::Justification::centredLeft);
        }
        // the card beside it
        juce::Rectangle<float> cd(SW + 8.0f, 0.0f, (float) getWidth() - SW - 8.0f, (float) getHeight());
        ui::card(g, cd, {});
        if (what == 0) paintKickCard(g, cd); else paintDrumCard(g, cd);
    }
    int hover = -1;
    void paintKickCard(juce::Graphics& g, juce::Rectangle<float> cd)
    {
        const auto& sk = s();
        g.setColour(sk.hot);
        g.setFont(ui::labelBold(30.0f));
        const juce::String k = "KICK " + juce::String(ed.m.kslot);
        g.drawText(k, (int) cd.getX() + 16, 8, 160, 52, juce::Justification::centredLeft);
        g.setColour(sk.ink.withAlpha(0.8f));
        g.setFont(ui::labelBold(14.0f));
        g.drawText(ed.m.kpre, (int) cd.getX() + 150, 18, 220, 40, juce::Justification::centredLeft);
        g.setColour(sk.dim);                     // (FLEXOR: "ça descend pour remonter entre le 3, 5 et 4": the 20 memories
                                                 // are what PRESETS goes through; the PRESET list, the built-ins in
                                                 // their own order, loads one into the memory)
        g.setFont(ui::labelBold(8.0f).withExtraKerningFactor(0.1f));
        g.drawText("PRESETS (KNOB): KICK 1-20   /   PRESET LIST: A BUILT-IN KICK INTO THIS KICK", (int) cd.getX() + 16, 54, (int) cd.getWidth() - 24, 12, juce::Justification::centredLeft);
        for (int i = 0; i < 20; ++i) {
            const auto r = mem(i);
            const bool on = i + 1 == ed.m.kslot;
            g.setColour(on ? sk.ink : hover == i ? sk.panel2.brighter(0.15f) : sk.panel2);
            g.fillRoundedRectangle(r, 2.0f);
            g.setColour(on ? sk.bg : sk.dim);
            g.setFont(ui::labelBold(8.5f));
            g.drawText(juce::String(i + 1), r, juce::Justification::centred);
        }
        static const char* B[4] = { "LISTEN", "COPY", "PASTE", "SAVE" };   // (8 Dec 2026, FLEXOR: copy and paste two buttons)
        for (int i = 0; i < 4; ++i)
            ui::button(g, btn(i), B[i], i == 0, hover == 100 + i, 10.5f);
        static const char* L[5] = { "SUB", "PUNCH", "GRIT", "HIT", "TOK" };
        const float bw = (cd.getWidth() - 32.0f - 4 * 10.0f) / 5.0f;
        for (int i = 0; i < 5; ++i) {
            juce::Rectangle<float> b(cd.getX() + 16.0f + i * (bw + 10.0f), 168.0f, bw, 58.0f);
            g.setColour(sk.panel2);
            g.fillRoundedRectangle(b, 2.0f);
            const auto c = ui::layer(L[i]);
            g.setColour(c.withAlpha(0.85f));
            const float h = juce::jlimit(0.0f, 1.0f, ed.m.klev[i]) * b.getHeight();
            g.fillRect(b.withTop(b.getBottom() - h));
            g.setColour(c);
            g.setFont(ui::labelBold(8.5f));
            g.drawText(L[i], juce::Rectangle<float>(b.getX(), 230.0f, bw, 16.0f), juce::Justification::centred);
        }
    }
    void paintDrumCard(juce::Graphics& g, juce::Rectangle<float>)
    {
        const auto& sk = s();
        static const char* N[3] = { "SN", "HH", "CP" };
        for (int i = 0; i < 3; ++i) {
            auto r = drumRow(i);
            const bool on = i + 1 == what;
            g.setColour(on ? sk.panel2.brighter(0.06f) : sk.panel);
            g.fillRoundedRectangle(r, 3.0f);
            g.setColour(on ? sk.ink : sk.line);
            g.drawRoundedRectangle(r, 3.0f, 1.0f);
            g.setColour(on ? sk.hot : sk.dim);
            g.setFont(ui::labelBold(14.0f));
            g.drawText(N[i], (int) r.getX() + 10, (int) r.getY() + 6, 50, 30, juce::Justification::centredLeft);
            g.setColour(on ? sk.ink : sk.dim);
            g.setFont(ui::label(10.5f));
            g.drawText(juce::String(ed.m.dpre[i]) + "  /  " + juce::String((int) std::lround(ed.m.dlev[i] * 100.0f)) + "%",
                       (int) r.getX() + 60, (int) r.getY() + 6, 200, 30, juce::Justification::centredLeft);
            ui::button(g, hearBtn(i), "LISTEN", false, hover == 200 + i, 9.0f);
            ui::button(g, clipBtn(i, 0), "COPY", false, hover == 220 + i, 9.0f);    // (8 Dec 2026: copy and paste two
            ui::button(g, clipBtn(i, 1), "PASTE", false, hover == 230 + i, 9.0f);   // buttons, the firmware's SEL + ARP)
            // its steps in the pattern (its first bar)
            const float sw = (r.getWidth() - 20.0f) / 16.0f;
            for (int st = 0; st < 16; ++st) {
                const bool hit = (ed.seq.mask[(i + 1) % 4][0] >> st) & 1u;
                g.setColour(hit ? (on ? sk.ink : sk.dim) : sk.panel2.brighter(0.04f));
                g.fillRoundedRectangle(r.getX() + 10.0f + st * sw, r.getBottom() - 22.0f, sw - 2.0f, 12.0f, 1.5f);
            }
        }
    }
    juce::Rectangle<float> hearBtn(int i) const { auto r = drumRow(i); return { r.getRight() - 84.0f, r.getY() + 8.0f, 74.0f, 24.0f }; }
    juce::Rectangle<float> clipBtn(int i, int k) const { auto h = hearBtn(i); return { h.getX() - (2 - k) * 56.0f, h.getY(), 52.0f, 24.0f }; }
    int hit(juce::Point<float> p) const
    {
        for (int i = 0; i < 4; ++i) if (zoomChip(i).contains(p)) return 300 + i;
        if (const int c = styleChipAt(p, SW - 226.0f); c >= 0) return 500 + c;
        if (what == 0) {
            for (int i = 0; i < 20; ++i) if (mem(i).contains(p)) return i;
            for (int i = 0; i < 4; ++i) if (btn(i).contains(p)) return 100 + i;
        } else {
            for (int i = 0; i < 3; ++i) if (hearBtn(i).contains(p)) return 200 + i;
            for (int i = 0; i < 3; ++i) for (int k = 0; k < 2; ++k) if (clipBtn(i, k).contains(p)) return 220 + k * 10 + i;
            for (int i = 0; i < 3; ++i) if (drumRow(i).contains(p)) return 210 + i;
        }
        if (p.x < SW) return 400;               // (the picture: heard)
        return -1;
    }
    void mouseMove(const juce::MouseEvent& e) override { const int h = hit(e.position); if (h != hover) { hover = h; repaint(); } }
    void mouseExit(const juce::MouseEvent&) override { hover = -1; repaint(); }
    void mouseDown(const juce::MouseEvent& e) override
    {
        const int h = hit(e.position);
        static const int ZM[4] = { 60, 400, 1500, 0 };
        if (h >= 300 && h < 304) { ed.picZoom = ZM[h - 300]; repaint(); return; }
        if (h >= 500 && h < 500 + ui::WAVE_N) { ed.setWaveStyle(true, h - 500); repaint(); return; }
        if (h == 400) { ed.proc.hear(what); return; }
        if (what == 0) {
            if (h >= 0 && h < 20 && h + 1 != ed.m.kslot) ed.turn(LB_PRESET, h + 1 - ed.m.kslot);   // (PRESETS: the kick, here)
            else if (h == 100) ed.proc.hear(0);
            else if (h == 101 || h == 102) ed.proc.viewEdit(8, h - 100, 0, 0, 0);   // (COPY, PASTE: lbcore lb_view_edit 8)
            else if (h == 103) ed.tap(LB_SAVE);
        } else {
            if (h >= 200 && h < 203) ed.proc.hear(h - 199);
            else if (h >= 220 && h < 233 && h % 10 < 3) ed.proc.viewEdit(8, h < 230 ? 1 : 2, h % 10 + 1, 0, 0);
            else if (h >= 210 && h < 213 && h - 209 != what) ed.pickDrum(h - 209);   // (EDIT presses: KICK SN HH CP round)
        }
    }
};

// ------------------------------------------------------------------------------------------- the page as menus ---
// (FLEXOR, 24 Nov 2026: "des vrais menus, pas juste quelque chose pour contrôler le petit aperçu"; "des crans plus ou
// moins rapprochés selon s'il y a 4 options ou 99 ... pas de potard qui tourne dans le vide une fois le dernier cran
// atteint"): every part of the tab at once, a card each, each setting drawn after the values it can take (the firmware
// looked at ahead: lb_options): two, a switch; a few short ones, buttons side by side; names, a list; numbers, a slider
// with its ends, its steps as wide as their count allows
namespace menus {
enum Kind { Unknown, Fixed, Toggle, Segments, List, Slider };
static bool numeric(const juce::String& s)
{
    auto t = s.trimStart();
    if (t.startsWithChar('+') || t.startsWithChar('-') || t.startsWithChar('X')) t = t.substring(1);
    return t.isNotEmpty() && juce::CharacterFunctions::isDigit(t[0]);
}
static bool hasDigit(const juce::String& s) { return s.containsAnyOf("0123456789"); }
static bool nameAndNumber(const juce::String& s)   // "KICK 4", "DROP 2", "P12": a name, its number (a list of things)
{
    const auto w = s.upToLastOccurrenceOf(" ", false, false);
    const auto n = s.fromLastOccurrenceOf(" ", false, false);
    return (w.isNotEmpty() && ! hasDigit(w) && n.containsOnly("0123456789")) || (s.length() <= 3 && s[0] == 'P' && s.substring(1).containsOnly("0123456789"));
}
static Kind kindOf(const LBE::Opts& o)
{
    const int n = o.v.size();
    if (n <= 1) return Fixed;
    if (n == 2) return Toggle;
    int num = 0, dig = 0, named = 0, longest = 0;
    for (auto& s : o.v) {
        num += numeric(s) ? 1 : 0;
        dig += hasDigit(s) ? 1 : 0;
        named += nameAndNumber(s) ? 1 : 0;
        longest = juce::jmax(longest, s.length());
    }
    if (n <= 5 && longest <= 8) return Segments;
    if (named * 10 >= n * 5) return List;            // (things to pick: kicks, drops, patterns)
    if ((num * 10 >= n * 7 || dig * 10 >= n * 8) && n > 5) return Slider;   // (an amount: 0-100 %, Hz, ms, steps)
    return List;
}
} // namespace menus

// the icons of some settings' values (TAIL's MODE and CURVE, D+ TYPE, TOK's TYPE, the layers' effects, a drum's DIRT):
// each a little picture of what it does, over u 0..1 (nullopt: no icon)
static std::optional<float> iconAt(const juce::String& v, float u)
{
    const float pi = juce::MathConstants<float>::pi, x = u * 2.0f - 1.0f;   // (a transfer curve: x in, y out)
    auto env = [&](float k) { return std::exp(-u * k); };
    auto clampf = [](float a) { return juce::jlimit(-1.0f, 1.0f, a); };
    if (v == "CLASSIC") return env(2.2f) * std::tanh(1.8f * std::sin(u * 40.0f));
    if (v == "CLEAN") return env(2.2f) * std::sin(u * 40.0f);
    if (v == "SPLIT") return env(2.2f) * (u < 0.35f ? std::tanh(2.0f * std::sin(u * 40.0f)) : std::sin(u * 40.0f));
    if (v == "DIRTY") return env(2.2f) * clampf(std::sin(u * 40.0f) * (0.4f + u * 3.0f) * 3.0f);
    if (v == "CHOP") {                   // (0.9.80: as CLASSIC, then a short curved fall at CHOP AT)
        const float g = u < 0.45f ? 1.0f : juce::jmax(0.0f, 1.0f - (u - 0.45f) * 7.0f);
        return env(2.2f) * std::tanh(1.8f * std::sin(u * 40.0f)) * g * g;
    }
    if (v == "EXP") return env(4.0f) * 2.0f - 1.0f;
    if (v == "LINEAR") return 1.0f - 2.0f * u;
    if (v == "SNAP") return (u < 0.55f ? 1.0f - u * 0.25f : juce::jmax(0.0f, 0.86f - (u - 0.55f) * 6.0f)) * 2.0f - 1.0f;
    if (v == "SOFT") return std::cos(u * pi);
    if (v == "SHARP") return u < 0.5f ? 1.0f : -1.0f;
    if (v == "FOLD") return std::sin(x * 2.6f);
    if (v == "CLIP") return clampf(x * 1.8f);
    if (v == "CRUSH") return std::round(x * 3.0f) / 3.0f;
    if (v == "RECT") return std::abs(x) * 2.0f - 1.0f;
    if (v == "TUBE") return x > 0 ? std::tanh(x * 2.4f) : std::tanh(x * 1.1f) * 0.85f;
    if (v == "HALF") return juce::jmax(0.0f, x) * 2.0f - 0.3f;
    if (v == "SINE") return std::sin(x * pi * 0.5f);
    if (v == "WRAP") { float y = x * 1.8f; while (y > 1.0f) y -= 2.0f; while (y < -1.0f) y += 2.0f; return y; }
    if (v == "FUZZ") return (x < 0 ? -1.0f : 1.0f) * (1.0f - std::exp(-std::abs(x) * 5.0f));
    if (v == "SQUARE") return std::sin(u * 18.0f) > 0 ? 0.8f : -0.8f;
    if (v == "NOISE") return std::sin(u * 517.0f) * std::sin(u * 211.0f + 1.0f) * 0.9f;
    if (v == "DRIVE") return std::tanh(3.0f * std::sin(u * 2.0f * pi * 2.0f));
    if (v == "CRUNCH" || v == "BITS") return std::round(std::sin(u * 2.0f * pi * 2.0f) * 2.0f) / 2.0f;
    if (v == "FILTER") return u < 0.55f ? 0.6f : 0.6f - (u - 0.55f) * 3.5f;
    if (v == "RING MOD") return std::sin(u * 2.0f * pi * 7.0f) * std::sin(u * pi);
    if (v == "HARD") return clampf(std::sin(u * 2.0f * pi * 2.0f) * 3.0f);
    if (v == "OFF" || v == "EMPTY") return 0.0f;
    if (v == "PUNCH" || v == "MB COMP" || v == "MAGIC MBC") return (u < 0.15f ? u / 0.15f : 1.0f - (u - 0.15f) * 0.5f) * 1.6f - 0.8f;
    if (v == "FLANGER") return std::sin(u * 2.0f * pi * 3.0f + std::sin(u * 2.0f * pi) * 2.0f) * 0.8f;
    if (v == "TREMOLO") return std::sin(u * 2.0f * pi * 9.0f) * (0.5f + 0.4f * std::sin(u * 2.0f * pi * 2.0f));
    if (v == "REVERB") return std::sin(u * 70.0f) * std::exp(-u * 3.0f) * 0.9f;
    if (v == "DELAY") return std::fmod(u, 0.33f) < 0.05f ? 0.9f * (1.0f - u) : 0.0f;
    if (v == "EQ" || v == "MAGIC EQ") return std::sin(u * 2.0f * pi) * 0.6f;
    if (v == "TAPE") return std::tanh(2.0f * std::sin(u * 2.0f * pi * 2.0f + 0.3f * std::sin(u * 9.0f))) * 0.85f;
    return std::nullopt;
}
static bool hasIcons(const juce::StringArray& v)
{
    if (v.size() < 2 || v.size() > 12) return false;
    for (auto& s : v) if (! iconAt(s.trim(), 0.5f)) return false;
    return true;
}
static void drawIcon(juce::Graphics& g, const juce::String& v, juce::Rectangle<float> r, juce::Colour c)
{
    juce::Path p;
    for (int i = 0; i <= 40; ++i) {
        const float u = (float) i / 40.0f;
        const float y = r.getCentreY() - juce::jlimit(-1.0f, 1.0f, iconAt(v.trim(), u).value_or(0.0f)) * r.getHeight() * 0.45f;
        if (i == 0) p.startNewSubPath(r.getX() + u * r.getWidth(), y); else p.lineTo(r.getX() + u * r.getWidth(), y);
    }
    g.setColour(c);
    g.strokePath(p, juce::PathStrokeType(1.4f));
}

struct MenuContent : Part
{
    explicit MenuContent(LBE& e) : Part(e) {}
    struct Param {
        int part = 0, knob = 0;
        juce::String key, name, val;
        juce::Rectangle<float> row, ctl;
        menus::Kind kind = menus::Unknown;
        int cur = -1, n = 0;
        int off = -1;                    // (a long slider's OFF: a wider stretch of it, shaded)
        float offW = 1.0f;
        int centre = -1;                 // (a value both ways, -50 .. +50: filled from its 0)
        bool wrap = false;
        bool tiles = false;              // (its values as pictures: TAIL's MODE, D+ TYPE ...)
        bool listed = false;             // (a part of one list: its values listed whole, PRESET)
        bool fxPick = false;             // (an effect's page: the effect, picked by PRESETS)
    };
    struct Card { juce::String title, sub; juce::Colour chip; juce::Rectangle<float> r; bool live = false, faders = false, rings = false, eq = false, eqPre = false, eqKick = false; std::vector<Param> ps; };
    // an EQ's bands (the kick's EQ BANDS, an EQ in the chain): its curve, its three points dragged
    static bool eqFor(const Card& c)
    {
        int n = 0;
        for (auto& q : c.ps)
            if ((q.name == "LOW" || q.name == "MID" || q.name == "HIGH") && q.val.containsIgnoreCase("DB")) n++;
        return n == 3;
    }
    // (FLEXOR: "la section pré-EQ visuelle comme la section EQ des FX ou du kick ... les bouger de haut en bas, mais
    // aussi de gauche à droite"): the kick's PRE EQ (DIST › PRE L, PRE M, PRE H since the firmware's 0.9.87: each band
    // its DB, FREQ and Q; 0.9.82-0.9.86 PRE EQ / PRE EQ +): the curve on PRE LOW's card, each point its gain up / down
    // and its frequency sideways
    static bool eqPreFor(const Card& c)
    {
        if (c.title == "PRE LOW")
            for (auto& q : c.ps)
                if (q.name == "LOW DB") return true;
        if (c.title != "PRE EQ") return false;
        int n = 0;
        for (auto& q : c.ps)
            if ((q.name == "LOW" || q.name == "MID") && q.val.containsIgnoreCase("DB")) n++;
        return n == 2;
    }
    // (the firmware's 0.9.112, FLEXOR: "ajoute la courbe sur l'eq du kick"): KICK › EQ holds the PRE EQ (PRE LOW, PRE MID,
    // PRE HIGH) and then the KICK EQ, after the distortion (cards LOW, MID, HIGH, each DB FREQ Q LEVEL: the same names as
    // the PRE EQ's): its curve on LOW's card, each point its gain alone (FLEXOR's, as its EQ BANDS before)
    static bool eqKickFor(const Card& c)
    {
        if (c.title == "LOW")
            for (auto& q : c.ps)
                if (q.name == "LOW DB") return true;
        return false;
    }
    // an EQ's settings read and set among its own cards only: eqScope 1 the PRE EQ's (PRE LOW ..), 2 the KICK EQ's (LOW,
    // MID, HIGH), 0 any card (an EQ of the chain, the kick's EQ BANDS before 0.9.112)
    mutable int eqScope = 0;
    static int scopeOf(const Card& c) { return c.eqPre ? 1 : c.eqKick ? 2 : 0; }
    bool inScope(const Card& c) const
    {
        if (eqScope == 1) return c.title.startsWith("PRE ");
        if (eqScope == 2) return c.title == "LOW" || c.title == "MID" || c.title == "HIGH";
        return true;
    }
    bool preEq() const { return eqScope == 1; }
    float eqRange() const { return eqScope == 1 ? 18.0f : 12.0f; }   // (the PRE EQ's bands -18 .. +18 dB, the EQs' -12 .. +12)
    static float parseHz(const juce::String& v) { const auto t = v.toUpperCase(); return t.getFloatValue() * (t.contains("KHZ") ? 1000.0f : 1.0f); }
    const Param* findP(const juce::String& name) const { for (auto& c : cards) if (inScope(c)) for (auto& q : c.ps) if (q.name == name) return &q; return nullptr; }
    Param* findPm(const juce::String& name) { for (auto& c : cards) if (inScope(c)) for (auto& q : c.ps) if (q.name == name) return &q; return nullptr; }
    struct EqPt { float hz, db; juce::String gain, freq; };
    std::array<EqPt, 3> eqPoints() const
    {
        auto v = [&](const juce::String& n, float d) { auto* q = findP(n); return q ? q->val.getFloatValue() : d; };
        auto hz = [&](const juce::String& n, float d) {   // (FLEXOR: "j'utilise l'onglet d'après pour régler les
                                         // fréquences, ce à quoi le graphique répondra visuellement": seen there, kept)
            const juce::String k = juce::String(ed.m.label) + "|" + juce::String(ed.m.kslot) + "|" + juce::String(eqScope) + "|" + n;
            if (auto* q = findP(n)) { const float f = parseHz(q->val); if (f > 0.0f) hzSeen[k] = f; return f > 0.0f ? f : d; }
            const auto it = hzSeen.find(k);
            return it != hzSeen.end() ? it->second : d;
        };
        if (eqScope && (findP("LOW DB") || findP("MID DB") || findP("HIGH DB")))   // (0.9.87: PRE L / PRE M / PRE H; 0.9.112
                                             // the KICK EQ's LOW / MID / HIGH alike)
            return { EqPt { hz("LOW FREQ", 126.0f), v("LOW DB", 0), "LOW DB", "LOW FREQ" }, EqPt { hz("MID FREQ", 999.0f), v("MID DB", 0), "MID DB", "MID FREQ" },
                     EqPt { hz("HIGH FREQ", 5700.0f), v("HIGH DB", 0), "HIGH DB", "HIGH FREQ" } };
        return { EqPt { hz("LO FREQ", 126.0f), v("LOW", 0), "LOW", "LO FREQ" }, EqPt { hz("MID FREQ", 999.0f), v("MID", 0), "MID", "MID FREQ" },
                 EqPt { hz("HI FREQ", 5700.0f), v("HIGH", 0), "HIGH", "HI FREQ" } };
    }
    float eqGain(float hz) const
    {
        const auto p = eqPoints();
        if (eqScope == 2) {                  // (the KICK EQ as the firmware has it, brk_fx_kick_eq: a low shelf, a bell, a high
                                             // shelf, each its Q, then LEVEL; the FM-1's own curve's sums, ui/kick.c)
            auto qOf = [&](const char* n, float d) { auto* r = findP(n); return r ? juce::jmax(0.1f, r->val.getFloatValue()) : d; };
            const float Q[3] = { qOf("LOW Q", 0.707f), qOf("MID Q", 1.1f), qOf("HIGH Q", 0.707f) };
            float db = 0.0f;
            for (int j = 0; j < 3; ++j) {
                if (std::abs(p[(size_t) j].db) < 0.25f) continue;
                const float a = std::pow(10.0f, p[(size_t) j].db / 40.0f), w = hz / p[(size_t) j].hz, w2 = w * w;
                const float aq = a * w2 / (Q[j] * Q[j]);
                float nu, de;
                if (j != 1) {
                    const float lo = (a - w2) * (a - w2) + aq, hi = (1.0f - a * w2) * (1.0f - a * w2) + aq;
                    nu = a * a * (j == 0 ? lo : hi);
                    de = j == 0 ? hi : lo;
                } else {
                    const float b = (1.0f - w2) * (1.0f - w2);
                    nu = b + (w * a / Q[j]) * (w * a / Q[j]);
                    de = b + (w / (a * Q[j])) * (w / (a * Q[j]));
                }
                db += 10.0f * std::log10(nu / juce::jmax(1e-9f, de));
            }
            auto* lv = findP("LEVEL");
            return db + (lv && lv->val.containsIgnoreCase("DB") ? lv->val.getFloatValue() : 0.0f);
        }
        auto* qq = findP("MID Q");
        const float q = qq ? juce::jmax(0.2f, qq->val.getFloatValue()) : 1.1f;
        const float mid = p[1].db / (1.0f + std::pow(q * (hz / p[1].hz - p[1].hz / hz), 2.0f));
        if (preEq()) {                       // (the PRE EQ's three are bells: each its own Q since 0.9.87, LOW's and
                                             // HIGH's 0.8 before, as the firmware's kick.c)
            auto qOf = [&](const char* n, float d) { auto* r = findP(n); return r ? juce::jmax(0.2f, r->val.getFloatValue()) : d; };
            auto bell = [&](const EqPt& e, float bq) { return e.db / (1.0f + std::pow(bq * (hz / e.hz - e.hz / hz), 2.0f)); };
            return bell(p[0], qOf("LOW Q", 0.8f)) + mid + bell(p[2], qOf("HIGH Q", 0.8f));
        }
        const float lo = p[0].db / (1.0f + std::pow(hz / p[0].hz, 2.0f)), hi = p[2].db / (1.0f + std::pow(p[2].hz / hz, 2.0f));
        auto* lv = findP("LEVEL");
        return lo + mid + hi + (lv && lv->val.containsIgnoreCase("DB") ? lv->val.getFloatValue() : 0.0f);
    }
    juce::Rectangle<float> eqArea(const Card& c) const { return { c.r.getX() + 14.0f, c.r.getY() + HEAD_H, c.r.getWidth() - 28.0f, c.r.getHeight() - HEAD_H - 44.0f }; }
    static float eqX(juce::Rectangle<float> a, float hz) { return a.getX() + std::log(hz / 20.0f) / std::log(1000.0f) * a.getWidth(); }
    float eqY(juce::Rectangle<float> a, float db) const { return a.getCentreY() - db / (eqRange() + 3.0f) * (a.getHeight() * 0.5f - 6.0f); }
    float eqDb(juce::Rectangle<float> a, float y) const { return juce::jlimit(-eqRange(), eqRange(), (a.getCentreY() - y) / (a.getHeight() * 0.5f - 6.0f) * (eqRange() + 3.0f)); }
    static float eqHz(juce::Rectangle<float> a, float x) { return 20.0f * std::pow(1000.0f, juce::jlimit(0.0f, 1.0f, (x - a.getX()) / a.getWidth())); }
    int eqDrag = -1, eqCardI = -1;          // (by index: the cards may be laid out again while it is dragged)
    mutable std::map<juce::String, float> hzSeen;   // (the EQ's frequencies last seen, by kick and name)
    // the FM-1's four knobs (MORE › KNOBS): round, as on the machine
    static bool ringsFor(const Card& c)
    {
        if (c.title != "KNOBS" || c.ps.size() != 4) return false;
        for (auto& q : c.ps) if (q.kind != menus::Slider) return false;
        return true;
    }
    // levels side by side (MIX › LEVELS, the kick's MIX, MACRO): faders, as on a mixer
    static bool fadersFor(const Card& c)
    {
        if (c.ps.size() < 2 || c.ps.size() > 5) return false;
        if (c.title != "MIX" && c.title != "LEVELS" && c.title != "MACRO") return false;
        for (auto& q : c.ps) if (q.kind != menus::Slider) return false;
        return true;
    }
    std::vector<Card> cards;
    int hoverCard = -1, hoverParam = -1, hoverOpt = -1;
    int focus = -1;                      // (the setting the keyboard has: its place among them all, -1 none)
    Param* nth(int i) { for (auto& c : cards) for (auto& q : c.ps) if (i-- == 0) return &q; return nullptr; }
    int count() const { int n = 0; for (auto& c : cards) n += (int) c.ps.size(); return n; }
    void command(int c)
    {
        using A = KeyAction;
        const int n = count();
        if (! n) return;
        if (focus < 0 || focus >= n) focus = 0;
        else if (c == A::MenuUp) focus = (focus + n - 1) % n;
        else if (c == A::MenuDown) focus = (focus + 1) % n;
        if (auto* q = nth(focus)) {
            if (c == A::MenuLeft || c == A::MenuRight) nudge(*q, c == A::MenuRight ? 1 : -1);
            else if (c == A::MenuBigLeft || c == A::MenuBigRight) {
                const int step = juce::jmax(1, q->n / 10);
                if (q->kind == menus::Unknown) nudge(*q, c == A::MenuBigRight ? 1 : -1);
                else go(*q, q->cur + (c == A::MenuBigRight ? step : -step));
            } else if (c == A::MenuOpen) {
                if (q->kind == menus::Toggle) go(*q, 1 - q->cur);
                else if (q->n > 1) listMenu(*q);
            }
            if (auto* vp = findParentComponentOfClass<juce::Viewport>())   // (kept in sight)
                if (! vp->getViewArea().contains(q->row.toNearestInt()))
                    vp->setViewPosition(0, juce::jmax(0, (int) q->row.getY() - 60));
        }
        repaint();
    }
    // a drag on a slider: the value it started at, the pixels a step
    Param* dragP = nullptr;
    int dragFrom = 0, dragSent = 0;
    float dragU = 0.0f;
    float pxStep = 8.0f;
    bool dragV = false;
    juce::String dragKey;                // (FLEXOR: "des faders restent bloqués après avoir un peu bougé": the cards are
                                         // laid out again while one is dragged; it is found again by its name)
    const Card* cardOf(const Param* q) const { for (auto& c : cards) for (auto& p : c.ps) if (&p == q) return &c; return nullptr; }

    int availW = 1400, availH = 390;
    static constexpr float ROW_H = 34.0f, HEAD_H = 34.0f, GAP = 8.0f, TILE_H = 46.0f;

    // a setting's height: a row; its values as pictures, rows of tiles; a list, all of it
    float paramH(const Param& q) const
    {
        if (q.listed) return juce::jmax(ROW_H, (float) ((q.n + listCols(q) - 1) / listCols(q)) * 19.0f + 6.0f);
        if (q.tiles) return 18.0f + (float) ((q.n + 4) / 5) * (TILE_H + 4.0f);
        return ROW_H;
    }
    // the cards again from the scan (lb_scan's order: the part shown on the FM-1 first; kept in the page's first order),
    // laid out to fill the room: a few cards side by side, more in rows, a list (PRESET) a column of its own
    void rebuild()
    {
        cards.clear();
        const auto& ps = ed.parts.parts;
        const int n = (int) ps.size();
        if (n == 0) { setSize(availW, 10); repaint(); return; }
        int first = 0;
        const auto ord = order.find(ed.pageKey());
        if (ord != order.end()) {
            for (int i = 0; i < n; ++i) if (ident(ps[(size_t) i]) == ord->second) { first = i; break; }
        } else if (n > 1)
            order[ed.pageKey()] = ident(ps[0]);
        // the cards and their settings, unplaced
        for (int j = 0; j < n; ++j) {
            const int i = (first + j) % n;
            const auto& p = ps[(size_t) i];
            Card c;
            c.title = p.part[0] ? juce::String(p.part) : n == 1 ? tabName() : juce::String("MORE");
            c.sub = juce::String(p.say);
            c.chip = ui::layer(c.title);
            c.live = i == 0 && n > 1;
            for (int k = 0; k < 4; ++k) {
                if (! p.kname[k][0]) continue;
                if (juce::String(p.kname[k]) == "PRESET" && c.title.endsWith(" FX")) continue;   // (the FM-1's spare K3: the kick)
                Param q;
                q.part = i;
                q.knob = k;
                q.name = p.kname[k];
                q.val = p.kval[k];
                q.key = ed.optKey(p, k);
                refreshParam(q);
                c.ps.push_back(q);
            }
            c.faders = fadersFor(c);
            c.rings = ringsFor(c);
            c.faders |= c.rings;                 // (laid out and dragged as faders: columns, up / down)
            c.eqPre = eqPreFor(c);
            c.eqKick = eqKickFor(c);
            c.eq = eqFor(c) || c.eqPre || c.eqKick;
            int shown = 0;
            for (auto& q : c.ps) shown += q.name.isNotEmpty();
            if (shown == 1 && c.ps.size() == 1 && c.ps[0].kind == menus::List && c.ps[0].n > 1 && c.ps[0].n <= 40)
                c.ps[0].listed = true;   // (one list alone, PRESET: its values listed whole, a column)
            cards.push_back(std::move(c));
        }
        // an effect's page (a kick's FX1 / FX2, a slot of the chain): the effect itself first, every one listed (PRESETS)
        if (! ed.parts.fx.isEmpty()) {
            Card c;
            c.title = "EFFECT";
            c.sub = "PRESETS";
            Param q;
            q.part = -1;
            q.fxPick = q.listed = true;
            q.kind = menus::List;
            q.n = ed.parts.fx.size();
            q.cur = ed.parts.fxCur;
            q.name = "EFFECT";
            q.val = ed.parts.fx[juce::jmax(0, q.cur)];
            q.key = "fx|" + ed.pageKey();
            c.ps.push_back(q);
            cards.insert(cards.begin(), std::move(c));
        }
        // the columns: a listed card a narrow column of its own (left); the others in a grid
        const float avail = (float) availW - 4.0f;
        std::vector<int> listed, grid;
        for (int i = 0; i < (int) cards.size(); ++i) (cards[(size_t) i].ps.size() == 1 && cards[(size_t) i].ps[0].listed ? listed : grid).push_back(i);
        float x0 = 2.0f;
        float bottom = 0.0f;
        for (int li : listed) {
            auto& c = cards[(size_t) li];
            const float h = juce::jmax((float) availH - 6.0f, HEAD_H + paramH(c.ps[0]) + 10.0f);
            c.r = { x0, 2.0f, 290.0f, h };
            layoutCard(c);
            x0 += 290.0f + GAP;
            bottom = juce::jmax(bottom, c.r.getBottom());
        }
        const int ng = (int) grid.size();
        if (ng > 0) {
            const int cols = ng <= 3 ? ng : ng == 4 ? (avail - x0 > 1100.0f ? 4 : 2) : ng <= 6 ? 3 : 4;
            float cw = (avail - x0 - GAP * (cols - 1)) / cols;
            if (ng == 1) {                       // (one card alone: as wide as it needs, not the whole window)
                const auto& c0 = cards[(size_t) grid[0]];
                cw = juce::jmin(cw, c0.faders ? 130.0f * (float) c0.ps.size() + 40.0f : 760.0f);
            }
            const int rows = (ng + cols - 1) / cols;
            // each row as tall as its tallest card's settings; stretched to fill the room when they fit
            std::vector<float> need((size_t) rows, 0.0f);
            for (int j = 0; j < ng; ++j) {
                float h = HEAD_H + 10.0f;
                if (cards[(size_t) grid[(size_t) j]].faders) h += 140.0f;
                else if (cards[(size_t) grid[(size_t) j]].eq) h += 210.0f;
                else for (auto& q : cards[(size_t) grid[(size_t) j]].ps) h += paramH(q);
                need[(size_t) (j / cols)] = juce::jmax(need[(size_t) (j / cols)], h);
            }
            float total = GAP * (rows - 1);
            for (float h : need) total += h;
            const float stretch = total < (float) availH - 6.0f ? ((float) availH - 6.0f - GAP * (rows - 1)) / (total - GAP * (rows - 1)) : 1.0f;
            float y = 2.0f;
            for (int r = 0; r < rows; ++r) {
                const float rh = need[(size_t) r] * stretch;
                for (int col = 0; col < cols; ++col) {
                    const int j = r * cols + col;
                    if (j >= ng) break;
                    auto& c = cards[(size_t) grid[(size_t) j]];
                    c.r = { x0 + col * (cw + GAP), y, cw, rh };
                    layoutCard(c);
                }
                y += rh + GAP;
            }
            bottom = juce::jmax(bottom, y - GAP);
        }
        setSize(availW, (int) bottom + 6);
        dragP = nullptr;
        if (dragKey.isNotEmpty())
            for (auto& c : cards) for (auto& q : c.ps) if (q.key == dragKey) dragP = &q;
        repaint();
        followLive();
    }
    // (FLEXOR: "quand je descends sur les options avec le knob algorithm en mode controleur il faut que la barre sur le
    // côté s'aligne automatiquement"): the card ALGORITHM is on (live) scrolled into view when it changes; the hand's own
    // scrolling left alone otherwise
    juce::String lastLive;
    void followLive()
    {
        for (auto& c : cards) {
            if (! c.live) continue;
            const juce::String id = ed.pageKey() + "|" + c.title;
            if (id == lastLive) return;
            lastLive = id;
            if (auto* v = findParentComponentOfClass<juce::Viewport>()) {
                const int top = juce::jmax(0, (int) c.r.getY() - 8), bot = (int) c.r.getBottom() + 8;
                const int vy = v->getViewPositionY(), vh = v->getViewHeight();
                if (top < vy) v->setViewPosition(0, top);
                else if (bot > vy + vh) v->setViewPosition(0, juce::jmin(top, bot - vh));
            }
            return;
        }
    }
    void layoutCard(Card& c)
    {
        if (c.eq) {                              // the curve above; each setting a value under it, dragged sideways
            const float n = (float) c.ps.size(), w = (c.r.getWidth() - 28.0f) / n, y = c.r.getBottom() - 40.0f;
            for (size_t i = 0; i < c.ps.size(); ++i) {
                auto& q = c.ps[i];
                q.row = { c.r.getX() + 14.0f + (float) i * w, y, w - 6.0f, 32.0f };
                q.ctl = q.row;
            }
            return;
        }
        if (c.faders) {                          // each a column: its value above, its track, its name below
            const float n = (float) c.ps.size(), w = (c.r.getWidth() - 28.0f) / n;
            for (size_t i = 0; i < c.ps.size(); ++i) {
                auto& q = c.ps[i];
                q.row = { c.r.getX() + 14.0f + (float) i * w, c.r.getY() + HEAD_H, w, c.r.getHeight() - HEAD_H - 10.0f };
                const float tw = juce::jmin(46.0f, w - 16.0f);
                q.ctl = juce::Rectangle<float>(q.row.getCentreX() - tw * 0.5f, q.row.getY() + 24.0f, tw, q.row.getHeight() - 48.0f);
                if (c.rings) {
                    const float d = juce::jmin(w - 20.0f, q.row.getHeight() - 56.0f, 110.0f);
                    q.ctl = juce::Rectangle<float>(d, d).withCentre({ q.row.getCentreX(), q.row.getY() + 8.0f + d * 0.5f });
                }
            }
            return;
        }
        float need = 0.0f;
        for (auto& q : c.ps) need += paramH(q);
        const float room = c.r.getHeight() - HEAD_H - 8.0f;
        const float grow = need > 0.0f && room > need ? juce::jmin(1.35f, room / need) : 1.0f;   // (rows a bit taller when there is room)
        float ry = c.r.getY() + HEAD_H;
        for (auto& q : c.ps) {
            const float h = paramH(q) * (q.tiles || q.listed ? 1.0f : grow);
            q.row = { c.r.getX() + 14.0f, ry, c.r.getWidth() - 28.0f, h - 6.0f };
            if (q.tiles || q.listed) q.ctl = q.row.withTrimmedTop(q.tiles ? 18.0f : 0.0f);
            else q.ctl = q.row.withTrimmedLeft(juce::jmin(110.0f, q.row.getWidth() * 0.3f));
            ry += h;
        }
    }
    std::map<juce::String, juce::String> order;   // the page | its first part
    static juce::String ident(const lb_part_t& p)
    {
        juce::String s(p.part);
        for (int k = 0; k < 4; ++k) s << "|" << p.kname[k];
        return s;
    }
    juce::String tabName() const { return ed.m.tab_on >= 0 && ed.m.tab_on < ed.m.ntabs ? juce::String(ed.m.tabs[ed.m.tab_on]) : juce::String(ed.m.dom); }
    void refreshParam(Param& q)
    {
        auto it = ed.opts.find(q.key);
        if (it == ed.opts.end()) { q.kind = menus::Unknown; ed.wantOptions(q.part, q.knob); return; }
        const auto& o = it->second;
        q.n = o.v.size();
        q.wrap = o.wrap;
        q.cur = o.v.indexOf(q.val);
        if (q.cur < 0) { ed.opts.erase(it); q.kind = menus::Unknown; ed.wantOptions(q.part, q.knob); return; }   // (the list moved on)
        q.kind = menus::kindOf(o);
        q.tiles = hasIcons(o.v) && q.n > 2;
        q.off = -1;
        q.offW = 1.0f;
        q.centre = -1;
        if (q.kind == menus::Slider && q.n > 12)   // (FLEXOR: "les curseurs qui ont pas mal de travel, comme les filtres,
                                                   // doivent avoir une zone OFF plus grande et délimitée discrètement")
            for (int i = 0; i < q.n; ++i)
                if (o.v[i].trim() == "OFF") { q.off = i; q.offW = juce::jmax(2.5f, 0.14f * (float) (q.n - 1)); break; }
        if (q.kind == menus::Slider && q.off < 0 && o.v[0].trimStart().startsWithChar('-') && o.v[q.n - 1].trimStart().startsWithChar('+'))
            for (int i = 0; i < q.n; ++i)        // (both ways: its 0, the middle)
                if (o.v[i].trim().getFloatValue() == 0.0f && o.v[i].containsAnyOf("0")) { q.centre = i; break; }
    }
    // the values only (the same parts): no relayout
    bool sameShape() const
    {
        const auto& ps = ed.parts.parts;
        size_t total = 0, ncards = 0;
        for (auto& c : cards) { if (! c.ps.empty() && c.ps[0].fxPick) continue; ncards++; for (auto& q : c.ps) total++; }
        size_t want = 0;
        for (auto& p : ps) for (int k = 0; k < 4; ++k)
            if (p.kname[k][0] && ! (juce::String(p.kname[k]) == "PRESET" && juce::String(p.part).endsWith(" FX"))) want++;
        if (total != want || ncards != ps.size()) return false;
        const bool fxCard = ! cards.empty() && ! cards[0].ps.empty() && cards[0].ps[0].fxPick;
        if (fxCard != ! ed.parts.fx.isEmpty()) return false;
        if (fxCard && cards[0].ps[0].n != ed.parts.fx.size()) return false;
        for (auto& c : cards) for (auto& q : c.ps) {
            if (q.fxPick) continue;
            if (q.part >= (int) ps.size()) return false;
            if (q.name != ps[(size_t) q.part].kname[q.knob] || q.key != ed.optKey(ps[(size_t) q.part], q.knob)) return false;
        }
        return true;
    }
    void update()
    {
        if (! sameShape()) { rebuild(); return; }
        bool relayout = false;
        for (auto& c : cards) for (auto& q : c.ps) {
            if (q.fxPick) { q.cur = ed.parts.fxCur; q.val = ed.parts.fx[juce::jmax(0, q.cur)]; continue; }
            if (&q == dragP) continue;
            const auto was = std::make_tuple(q.kind, q.tiles, q.listed, q.n);
            q.val = ed.parts.parts[(size_t) q.part].kval[q.knob];
            const bool listed = q.listed;
            refreshParam(q);
            q.listed = listed && q.kind == menus::List;
            if (! listed && c.ps.size() == 1 && q.kind == menus::List && q.n > 1 && q.n <= 40) q.listed = true;
            relayout |= was != std::make_tuple(q.kind, q.tiles, q.listed, q.n);
        }
        for (auto& c : cards) relayout |= c.rings != ringsFor(c) || c.faders != (fadersFor(c) || ringsFor(c)) || c.eq != (eqFor(c) || eqPreFor(c) || eqKickFor(c)) || c.eqPre != eqPreFor(c) || c.eqKick != eqKickFor(c);
        if (relayout) { rebuild(); return; }
        repaint();
        followLive();
    }
    // ---- drawing
    void paint(juce::Graphics& g) override
    {
        const auto& sk = s();
        for (int ci = 0; ci < (int) cards.size(); ++ci) {
            auto& c = cards[(size_t) ci];
            ui::card(g, c.r, c.title, c.sub, c.chip, c.live);
            if (c.live && cards.size() > 1) {    // (the part ALGORITHM is on: always framed, a glow as it arrives)
                g.setColour(sk.hot);
                g.drawRoundedRectangle(c.r.expanded(1.5f), 6.0f, 2.5f);
                navFrame(g, c.r, ed.navGlow(2), 6.0f);
            }
            if (c.eq) drawEq(g, c);
            for (int pi = 0; pi < (int) c.ps.size(); ++pi) drawParam(g, c, c.ps[(size_t) pi], hoverCard == ci && hoverParam == pi);
        }
        if (auto* f = focus >= 0 ? nth(focus) : nullptr) {   // (the keyboard's setting: a frame)
            g.setColour(sk.hot);
            g.drawRoundedRectangle(f->row.expanded(4.0f, 2.0f), 3.0f, 1.5f);
        }
        if (cards.empty()) {
            g.setColour(sk.dim);
            g.setFont(ui::label(14.0f));
            g.drawText("NOTHING TO SET HERE", getLocalBounds(), juce::Justification::centred);
        }
    }
    void drawEq(juce::Graphics& g, const Card& c)
    {
        const auto& sk = s();
        eqScope = scopeOf(c);
        const auto a = eqArea(c);
        g.setColour(sk.bg.brighter(0.02f));
        g.fillRoundedRectangle(a, 3.0f);
        g.setFont(ui::label(7.5f));
        for (float hz : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f }) {
            const float x = eqX(a, hz);
            g.setColour(sk.line.withAlpha(0.5f));
            g.fillRect(x, a.getY(), 1.0f, a.getHeight());
            g.setColour(sk.dim.withAlpha(0.6f));
            g.drawText(hz >= 1000.0f ? juce::String((int) (hz / 1000.0f)) + "K" : juce::String((int) hz), (int) x + 2, (int) a.getBottom() - 12, 30, 11, juce::Justification::centredLeft);
        }
        for (float db : { -18.0f, -12.0f, -6.0f, 0.0f, 6.0f, 12.0f, 18.0f }) {
            if (std::abs(db) > eqRange()) continue;
            g.setColour(sk.line.withAlpha(db == 0.0f ? 0.9f : 0.4f));
            g.fillRect(a.getX(), eqY(a, db), a.getWidth(), 1.0f);
            if (db != 0.0f) {
                g.setColour(sk.dim.withAlpha(0.5f));
                g.drawText((db > 0 ? "+" : "") + juce::String((int) db), (int) a.getRight() - 26, (int) eqY(a, db) - 11, 24, 10, juce::Justification::centredRight);
            }
        }
        juce::Path p, f;
        for (int i = 0; i <= 200; ++i) {
            const float hz = 20.0f * std::pow(1000.0f, (float) i / 200.0f), x = eqX(a, hz), y = juce::jlimit(a.getY(), a.getBottom(), eqY(a, eqGain(hz)));
            if (i == 0) { p.startNewSubPath(x, y); f.startNewSubPath(x, eqY(a, 0.0f)); }
            p.lineTo(x, y);
            f.lineTo(x, y);
        }
        f.lineTo(a.getRight(), eqY(a, 0.0f));
        f.closeSubPath();
        g.setColour(sk.accent.withAlpha(0.12f));
        g.fillPath(f);
        g.setColour(sk.hot);
        g.strokePath(p, juce::PathStrokeType(2.0f));
        const auto pts = eqPoints();
        static const char* N[3] = { "LOW", "MID", "HIGH" };
        for (int i = 0; i < 3; ++i) {
            const float x = eqX(a, pts[(size_t) i].hz), y = juce::jlimit(a.getY() + 7.0f, a.getBottom() - 7.0f, eqY(a, pts[(size_t) i].db));
            g.setColour(sk.bg);
            g.fillEllipse(x - 7.0f, y - 7.0f, 14.0f, 14.0f);
            g.setColour(eqDrag == i && eqCardI >= 0 && eqCardI < (int) cards.size() && &cards[(size_t) eqCardI] == &c ? sk.white : sk.hot);
            g.drawEllipse(x - 7.0f, y - 7.0f, 14.0f, 14.0f, 2.0f);
            g.setColour(sk.ink);
            g.setFont(ui::labelBold(8.0f));
            g.drawText(N[i], (int) x - 20, (int) y - 22, 40, 12, juce::Justification::centred);
            if ((c.eqPre || c.eqKick) && eqDrag == i && eqCardI >= 0 && eqCardI < (int) cards.size() && &cards[(size_t) eqCardI] == &c) {
                auto* gq = findP(pts[(size_t) i].gain);   // (dragged: its gain and its frequency beside it)
                auto* fq = findP(pts[(size_t) i].freq);
                const juce::String t = (gq ? gq->val : juce::String()) + "  " + (fq ? fq->val : juce::String());
                const float tx = x > a.getCentreX() ? x - 132.0f : x + 12.0f;
                g.setColour(sk.bg.withAlpha(0.85f));
                g.fillRoundedRectangle(tx, y + 9.0f, 120.0f, 16.0f, 2.5f);
                g.setColour(sk.white);
                g.drawText(t, (int) tx, (int) y + 9, 120, 16, juce::Justification::centred);
            }
        }
    }
    juce::String optAt(const Param& q, int i) const
    {
        if (q.fxPick) return i >= 0 && i < ed.parts.fx.size() ? ed.parts.fx[i] : juce::String();
        auto it = ed.opts.find(q.key);
        return it != ed.opts.end() && i >= 0 && i < it->second.v.size() ? it->second.v[i] : juce::String();
    }
    juce::Rectangle<float> tileR(const Param& q, int i) const
    {
        const int cols = juce::jmin(5, q.n), row = i / cols, col = i % cols;
        const float w = (q.ctl.getWidth() - 4.0f * (cols - 1)) / cols;
        return { q.ctl.getX() + col * (w + 4.0f), q.ctl.getY() + row * (TILE_H + 4.0f), w, TILE_H };
    }
    static int listCols(const Param& q) { return q.n > 16 ? 2 : 1; }
    juce::Rectangle<float> listR(const Param& q, int i) const
    {
        const int cols = listCols(q), per = (q.n + cols - 1) / cols;
        const float rh = juce::jlimit(17.0f, 26.0f, q.ctl.getHeight() / (float) juce::jmax(1, per));
        const float w = (q.ctl.getWidth() - 4.0f * (cols - 1)) / cols;
        return { q.ctl.getX() + (i / per) * (w + 4.0f), q.ctl.getY() + (i % per) * rh, w, rh - 2.0f };
    }
    void drawParam(juce::Graphics& g, const Card& c, const Param& qq, bool hover)
    {
        const auto& sk = s();
        // (FLEXOR: "en mode controleur avoir une bonne indication de quel KNOB affecte quel paramètre"): the card the
        // FM-1's K1-K4 turn now, its settings named K1 .. K4 first
        Param shown = qq;
        if ((c.live || cards.size() == 1) && ! c.rings && qq.knob >= 0 && qq.part >= 0) shown.name = "K" + juce::String(qq.knob + 1) + "  " + qq.name;
        const Param& q = shown;
        const juce::Colour tint = c.chip.isTransparent() ? sk.accent : c.chip;
        if (c.rings) {                           // a knob: its arc, its value in it, its name under
            const float t = q.n > 1 ? frac(q, unitsAt(q, q.cur)) : 0.0f;
            const auto r = q.ctl.reduced(6.0f);
            const float a0 = juce::MathConstants<float>::pi * 1.25f, span = juce::MathConstants<float>::pi * 1.5f;
            juce::Path bg, val;
            bg.addCentredArc(r.getCentreX(), r.getCentreY(), r.getWidth() * 0.5f, r.getHeight() * 0.5f, 0.0f, -a0 + juce::MathConstants<float>::twoPi, -a0 + juce::MathConstants<float>::twoPi + span, true);
            g.setColour(sk.panel2.brighter(0.08f));
            g.strokePath(bg, juce::PathStrokeType(7.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            if (t > 0.001f && ! (q.off >= 0 && q.cur == q.off)) {
                val.addCentredArc(r.getCentreX(), r.getCentreY(), r.getWidth() * 0.5f, r.getHeight() * 0.5f, 0.0f, -a0 + juce::MathConstants<float>::twoPi, -a0 + juce::MathConstants<float>::twoPi + span * t, true);
                g.setColour(hover || dragP == &qq ? sk.hot : sk.ink);
                g.strokePath(val, juce::PathStrokeType(7.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }
            g.setColour(q.off >= 0 && q.cur == q.off ? sk.dim : sk.ink);
            ui::fitText(g, q.val, r.reduced(10.0f), ui::value(18.0f));
            g.setColour(sk.dim);
            g.setFont(ui::labelBold(8.5f));
            g.drawText("K" + juce::String(q.knob + 1), juce::Rectangle<float>(q.row.getX(), q.ctl.getBottom() + 2.0f, q.row.getWidth(), 14.0f), juce::Justification::centred);
            g.setColour(sk.ink);
            ui::fitText(g, q.name, juce::Rectangle<float>(q.row.getX(), q.ctl.getBottom() + 16.0f, q.row.getWidth(), 20.0f), ui::labelBold(11.0f));
            return;
        }
        if (c.eq) {                              // under the curve: a value, its name above it, dragged sideways
            const float t = q.n > 1 ? frac(q, unitsAt(q, q.cur)) : 0.0f;
            auto r = q.ctl;
            g.setColour(sk.panel2);
            g.fillRoundedRectangle(r, 2.5f);
            g.setColour(sk.accent.withAlpha(hover || dragP == &qq ? 0.4f : 0.22f));
            if (q.centre >= 0) {
                const float from = frac(q, unitsAt(q, q.centre));
                g.fillRect(juce::Rectangle<float>(r.getX() + r.getWidth() * juce::jmin(from, t), r.getBottom() - 4.0f, r.getWidth() * std::abs(t - from), 4.0f));
            } else
                g.fillRect(r.withTop(r.getBottom() - 4.0f).withWidth(r.getWidth() * t));
            g.setColour(sk.dim);
            ui::fitText(g, q.name, r.withHeight(13.0f).reduced(5.0f, 0.0f), ui::label(7.5f), juce::Justification::centredLeft);
            g.setColour(sk.ink);
            ui::fitText(g, q.val, r.withTrimmedTop(11.0f).withTrimmedBottom(4.0f).reduced(5.0f, 0.0f), ui::value(14.0f), juce::Justification::centredLeft);
            return;
        }
        if (c.faders) {                          // a fader: filled from below, the layer's colour (SUB red ...)
            const auto lc = ui::layer(q.name);
            const auto col = lc.isTransparent() ? sk.ink : lc;
            const float t = q.n > 1 ? frac(q, unitsAt(q, q.cur)) : 0.0f;
            auto tr = q.ctl;
            g.setColour(sk.panel2);
            g.fillRoundedRectangle(tr, 3.0f);
            g.setColour(col.withAlpha(hover || dragP == &qq ? 0.75f : 0.6f));
            g.fillRoundedRectangle(tr.withTop(tr.getBottom() - tr.getHeight() * t), 3.0f);
            for (int k = 1; k < 10; ++k) {       // (its scale)
                g.setColour(sk.bg.withAlpha(0.35f));
                g.fillRect(tr.getX(), tr.getBottom() - tr.getHeight() * k / 10.0f, tr.getWidth() * (k % 5 ? 0.25f : 0.5f), 1.0f);
            }
            g.setColour(sk.hot);
            g.fillRect(tr.getX() - 4.0f, tr.getBottom() - tr.getHeight() * t - 1.5f, tr.getWidth() + 8.0f, 3.0f);
            g.setColour(sk.ink);
            ui::fitText(g, q.val, q.row.withHeight(22.0f), ui::value(17.0f));
            g.setColour(lc.isTransparent() ? sk.dim : lc);
            ui::fitText(g, q.name, q.row.withTop(q.row.getBottom() - 20.0f), ui::labelBold(9.5f));
            return;
        }
        if (q.listed) {                          // a list, whole: each value a row, the one in use lit
            for (int i = 0; i < q.n; ++i) {
                auto r = listR(q, i);
                const bool on = i == q.cur, hv = hover && hoverOpt == i;
                g.setColour(on ? sk.ink : hv ? sk.panel2.brighter(0.06f) : sk.panel);
                g.fillRoundedRectangle(r, 3.0f);
                g.setColour(on ? sk.bg.withAlpha(0.6f) : sk.dim.withAlpha(0.7f));
                g.setFont(ui::label(8.5f));
                g.drawText(juce::String(i + 1), r.withWidth(26.0f), juce::Justification::centred);
                g.setColour(on ? sk.bg : sk.ink.withAlpha(0.9f));
                const auto v = optAt(q, i);
                const bool icon = q.fxPick && iconAt(v, 0.5f).has_value();
                ui::fitText(g, v, r.withTrimmedLeft(28.0f).withTrimmedRight(icon ? 50.0f : 8.0f), ui::labelBold(juce::jmin(10.5f, r.getHeight() * 0.45f)), juce::Justification::centredLeft);
                if (icon) drawIcon(g, v, r.withLeft(r.getRight() - 46.0f).reduced(4.0f, 3.0f), on ? sk.bg : sk.dim.withAlpha(0.7f));
            }
            return;
        }
        g.setColour(hover ? sk.ink : sk.dim);
        if (q.tiles) {
            ui::fitText(g, q.name, q.row.withHeight(16.0f), ui::label(9.0f), juce::Justification::centredLeft);
            for (int i = 0; i < q.n; ++i) {
                auto r = tileR(q, i);
                const bool on = i == q.cur, hv = hover && hoverOpt == i;
                g.setColour(on ? sk.panel2.brighter(0.08f) : hv ? sk.panel2.brighter(0.04f) : sk.panel2);
                g.fillRoundedRectangle(r, 3.0f);
                g.setColour(on ? sk.ink : sk.line);
                g.drawRoundedRectangle(r.reduced(0.5f), 3.0f, on ? 1.5f : 1.0f);
                drawIcon(g, optAt(q, i), r.withTrimmedBottom(16.0f).reduced(10.0f, 5.0f), on ? tint.brighter(0.2f) : sk.dim.withAlpha(0.7f));
                g.setColour(on ? sk.hot : sk.dim);
                ui::fitText(g, optAt(q, i), r.withTrimmedTop(r.getHeight() - 17.0f).reduced(3.0f, 0.0f), ui::labelBold(8.5f));
            }
            return;
        }
        ui::fitText(g, q.name, q.row.withWidth(q.ctl.getX() - q.row.getX() - 6.0f), ui::label(10.0f), juce::Justification::centredLeft);
        auto r = q.ctl;
        const float th = juce::jmin(26.0f, r.getHeight() - 6.0f);
        switch (q.kind) {
        case menus::Toggle:
        case menus::Segments: {
            auto b = r.withSizeKeepingCentre(r.getWidth(), th);
            const float w = b.getWidth() / q.n;
            for (int i = 0; i < q.n; ++i) {
                juce::Rectangle<float> cell(b.getX() + i * w + (i ? 1.5f : 0.0f), b.getY(), w - 3.0f, b.getHeight());
                const bool on = i == q.cur;
                g.setColour(on ? sk.ink : sk.panel2);
                g.fillRoundedRectangle(cell, 2.5f);
                if (! on) { g.setColour(sk.line); g.drawRoundedRectangle(cell.reduced(0.5f), 2.5f, 1.0f); }
                g.setColour(on ? sk.bg : sk.dim.brighter(0.2f));
                ui::fitText(g, optAt(q, i), cell.reduced(3.0f, 0.0f), ui::labelBold(9.0f));
            }
            break;
        }
        case menus::Slider: {
            auto tr = r.withSizeKeepingCentre(r.getWidth(), th);
            g.setColour(sk.panel2);
            g.fillRoundedRectangle(tr, 2.5f);
            const float t = q.n > 1 ? frac(q, unitsAt(q, q.cur)) : 0.0f;
            float from = 0.0f;
            if (q.off >= 0) {                    // the OFF stretch: hatched, its edge a soft shadow
                const float o = unitsAt(q, q.off);
                const float x0 = tr.getX() + tr.getWidth() * frac(q, o - q.offW * 0.5f), x1 = tr.getX() + tr.getWidth() * frac(q, o + q.offW * 0.5f);
                ui::hatch(g, { x0, tr.getY(), x1 - x0, tr.getHeight() });
                from = frac(q, o);
            }
            if (q.centre >= 0) {                 // both ways: its middle marked, filled from it
                from = frac(q, unitsAt(q, q.centre));
                g.setColour(sk.line.brighter(0.3f));
                g.fillRect(tr.getX() + tr.getWidth() * from - 0.5f, tr.getY(), 1.0f, tr.getHeight());
            }
            const bool isOff = q.off >= 0 && q.cur == q.off;
            if (! isOff) {
                g.setColour(tint.withAlpha(hover || dragP == &qq ? 0.5f : 0.34f));
                g.fillRect(juce::Rectangle<float>(tr.getX() + tr.getWidth() * juce::jmin(from, t), tr.getY() + 1.0f, tr.getWidth() * std::abs(t - from), tr.getHeight() - 2.0f));
            }
            if (q.n <= 33)                       // (few steps: each one marked)
                for (int i = 1; i < q.n - 1; ++i) {
                    g.setColour(sk.line.withAlpha(0.8f));
                    g.fillRect(tr.getX() + tr.getWidth() * frac(q, unitsAt(q, i)), tr.getBottom() - 4.0f, 1.0f, 4.0f);
                }
            g.setColour(sk.hot);
            g.fillRect(tr.getX() + tr.getWidth() * t - 1.0f, tr.getY(), 2.0f, tr.getHeight());
            g.setColour(isOff ? sk.dim : sk.ink);
            ui::fitText(g, q.val, tr.reduced(8.0f, 0.0f), ui::value(16.0f), juce::Justification::centredRight);
            break;
        }
        case menus::List: {
            auto b = r.withSizeKeepingCentre(r.getWidth(), th);
            g.setColour(hover ? sk.panel2.brighter(0.08f) : sk.panel2);
            g.fillRoundedRectangle(b, 2.5f);
            g.setColour(sk.line);
            g.drawRoundedRectangle(b.reduced(0.5f), 2.5f, 1.0f);
            g.setColour(sk.ink);
            ui::fitText(g, q.val, b.reduced(10.0f, 0.0f).withTrimmedRight(18.0f), ui::value(16.0f), juce::Justification::centredLeft);
            juce::Path tri;
            const float cx = b.getRight() - 14.0f, cy = b.getCentreY();
            tri.addTriangle(cx - 4.0f, cy - 2.5f, cx + 4.0f, cy - 2.5f, cx, cy + 3.5f);
            g.setColour(sk.dim);
            g.fillPath(tri);
            break;
        }
        default: {                                // (not looked at yet, or one value): its value, < > if it moves
            auto b = r.withSizeKeepingCentre(r.getWidth(), th);
            if (q.kind == menus::Unknown) {
                ui::button(g, b.withWidth(26.0f), "<", false, false, 11.0f);
                ui::button(g, b.withLeft(b.getRight() - 26.0f), ">", false, false, 11.0f);
                b = b.reduced(30.0f, 0.0f);
            }
            g.setColour(sk.ink);
            ui::fitText(g, q.val, b, ui::value(16.0f));
        }
        }
    }
    // ---- the mouse
    std::pair<int, int> hit(juce::Point<float> p) const
    {
        for (int ci = 0; ci < (int) cards.size(); ++ci)
            for (int pi = 0; pi < (int) cards[(size_t) ci].ps.size(); ++pi)
                if (cards[(size_t) ci].ps[(size_t) pi].row.contains(p)) return { ci, pi };
        return { -1, -1 };
    }
    Param* at(std::pair<int, int> h) { return h.first < 0 ? nullptr : &cards[(size_t) h.first].ps[(size_t) h.second]; }
    int optHit(const Param& q, juce::Point<float> p) const
    {
        if (q.tiles) { for (int i = 0; i < q.n; ++i) if (tileR(q, i).contains(p)) return i; }
        else if (q.listed) { for (int i = 0; i < q.n; ++i) if (listR(q, i).contains(p)) return i; }
        return -1;
    }
    void mouseMove(const juce::MouseEvent& e) override
    {
        auto h = hit(e.position);
        auto* q = at(h);
        const int o = q ? optHit(*q, e.position) : -1;
        if (h.first != hoverCard || h.second != hoverParam || o != hoverOpt) { hoverCard = h.first; hoverParam = h.second; hoverOpt = o; repaint(); }
        for (auto& c : cards)                    // (an EQ's curve: its points up / down)
            if (c.eq && eqArea(c).contains(e.position)) { setMouseCursor(c.eqPre ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::UpDownResizeCursor); return; }
        setMouseCursor(q && q->kind == menus::Slider && ! q->tiles && q->ctl.contains(e.position) ? (cardOf(q) && cardOf(q)->faders ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::LeftRightResizeCursor)
                       : q && (q->tiles || q->listed) && o >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    }
    void mouseExit(const juce::MouseEvent&) override { hoverCard = hoverParam = hoverOpt = -1; repaint(); }
    // to value i: the steps from where it is (a list that goes round: the short way)
    void named(const Param& q) { const juce::String s2 = ed.m.label[0] ? juce::String(ed.m.label) : juce::String(ed.m.dom); ed.proc.editName(s2 == q.name ? s2 : s2 + " " + q.name); }   // (the step's name, for UNDO)
    void go(Param& q, int i)
    {
        if (q.fxPick) {                          // (the effect: PRESETS turned by the difference)
            i = juce::jlimit(0, q.n - 1, i);
            if (i != q.cur) ed.turn(LB_PRESET, i - q.cur);
            q.cur = i;
            repaint();
            return;
        }
        if (q.kind == menus::Unknown) return;
        i = q.wrap ? (i % q.n + q.n) % q.n : juce::jlimit(0, q.n - 1, i);
        int d = i - q.cur;
        if (q.wrap && std::abs(d) > q.n / 2) d += d > 0 ? -q.n : q.n;
        if (d == 0) return;
        named(q);
        ed.proc.setValue(q.part, q.knob, d);
        q.cur = i;
        q.val = optAt(q, i);
        repaint();
    }
    // a slider's places: each value a unit wide, its OFF wider (offW); where value i sits (0..1), the value at u units
    static float wOf(const Param& q, int i) { return i == q.off ? q.offW : 1.0f; }
    static float unitsAt(const Param& q, int i) { float u = 0.0f; for (int j = 0; j < i; ++j) u += wOf(q, j); return u + wOf(q, i) * 0.5f; }
    static float unitsAll(const Param& q) { return q.n > 1 ? unitsAt(q, q.n - 1) - unitsAt(q, 0) : 1.0f; }
    static float frac(const Param& q, float u) { return juce::jlimit(0.0f, 1.0f, (u - unitsAt(q, 0)) / unitsAll(q)); }
    static int indexAtUnits(const Param& q, float u)
    {
        int best = 0;
        float bd = 1e9f;
        for (int i = 0; i < q.n; ++i) { const float d = std::abs(unitsAt(q, i) - u); if (d < bd) { bd = d; best = i; } }
        return best;
    }
    void nudge(Param& q, int d)                  // a step, as a detent: stops at the ends (a slider, buttons)
    {
        if (q.kind == menus::Unknown) { named(q); ed.proc.setValue(q.part, q.knob, d); return; }
        go(q, q.cur + d);
    }
    // the EQ's points: the value of the gain (up / down) and of the frequency (sideways) nearest where the point is put
    void eqTo(const juce::String& name, float want, bool hz)
    {
        auto* q = findPm(name);
        if (! q || q->kind == menus::Unknown || q->n < 2) return;
        int best = q->cur;
        float bd = 1e9f;
        for (int i = 0; i < q->n; ++i) {
            const auto v = optAt(*q, i);
            const float x = hz ? std::log(juce::jmax(1.0f, parseHz(v))) : v.getFloatValue();
            const float d = std::abs(x - (hz ? std::log(juce::jmax(1.0f, want)) : want));
            if (d < bd) { bd = d; best = i; }
        }
        go(*q, best);
    }
    void mouseDown(const juce::MouseEvent& e) override
    {
        for (int ci = 0; ci < (int) cards.size(); ++ci)
            if (auto& c = cards[(size_t) ci]; c.eq && eqArea(c).contains(e.position)) {
                const auto a = eqArea(c);
                eqScope = scopeOf(c);
                const auto pts = eqPoints();
                eqDrag = -1;
                float bd = 40.0f;                // (a point taken by its column: up / down its gain alone, FLEXOR: "il ne
                                                 // faut pas que sur le graphique du kick je puisse changer autre chose
                                                 // que le niveau de dB de low mid et high")
                for (int i = 0; i < 3; ++i) {
                    const float dx = e.position.x - eqX(a, pts[(size_t) i].hz);
                    const float dy = c.eqPre ? e.position.y - juce::jlimit(a.getY() + 7.0f, a.getBottom() - 7.0f, eqY(a, pts[(size_t) i].db)) : 0.0f;
                    const float d = c.eqPre ? std::sqrt(dx * dx + dy * dy * 0.25f) : std::abs(dx);   // (the PRE EQ: the nearest point)
                    if (d < bd) { bd = d; eqDrag = i; }
                }
                eqCardI = ci;
                repaint();
                return;
            }
        auto* q = at(hit(e.position));
        if (! q || ! q->ctl.contains(e.position)) return;
        if (e.mods.isPopupMenu() && q->n > 1) { listMenu(*q); return; }
        if (q->tiles || q->listed) { const int o = optHit(*q, e.position); if (o >= 0) go(*q, o); return; }
        switch (q->kind) {
        case menus::Toggle:
            if (q->n == 2) { go(*q, (int) ((e.position.x - q->ctl.getX()) / (q->ctl.getWidth() / 2))); }
            break;
        case menus::Segments: go(*q, (int) ((e.position.x - q->ctl.getX()) / (q->ctl.getWidth() / q->n))); break;
        case menus::List: listMenu(*q); break;
        case menus::Slider:
            dragP = q;
            dragKey = q->key;
            dragV = cardOf(q) != nullptr && cardOf(q)->faders;
            if (dragV) {                         // (a fader: clicked where it should be)
                const float t = juce::jlimit(0.0f, 1.0f, (q->ctl.getBottom() - e.position.y) / q->ctl.getHeight());
                go(*q, indexAtUnits(*q, unitsAt(*q, 0) + t * unitsAll(*q)));
            }
            dragFrom = dragSent = q->cur;
            dragU = unitsAt(*q, q->cur);
            // the steps' width: few steps wide, many narrow (the whole range over about the slider and a half)
            pxStep = juce::jlimit(2.5f, 28.0f, (dragV ? q->ctl.getHeight() : q->ctl.getWidth() * 1.4f) / unitsAll(*q));   // (a unit's pixels)
            break;
        case menus::Unknown:
            nudge(*q, e.position.x < q->ctl.getCentreX() ? -1 : 1);
            break;
        default: break;
        }
    }
    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (eqDrag >= 0 && eqCardI >= 0 && eqCardI < (int) cards.size()) {
            const auto a = eqArea(cards[(size_t) eqCardI]);
            eqScope = scopeOf(cards[(size_t) eqCardI]);
            const auto pts = eqPoints();
            const bool pre = cards[(size_t) eqCardI].eqPre;
            eqTo(pts[(size_t) eqDrag].gain, eqDb(a, e.position.y), false);   // (the kick's EQ: the gain alone, its frequencies
                                                                            // their own settings')
            if (pre) eqTo(pts[(size_t) eqDrag].freq, eqHz(a, e.position.x), true);   // (the PRE EQ: sideways its frequency)
            repaint();
            return;
        }
        if (! dragP) return;
        const float dx = dragV ? (float) -e.getDistanceFromDragStartY()
                               : (float) e.getDistanceFromDragStartX() - (float) e.getDistanceFromDragStartY() * 0.5f;
        const float slow = e.mods.isShiftDown() ? 4.0f : 1.0f;
        const int want = juce::jlimit(0, dragP->n - 1, indexAtUnits(*dragP, dragU + dx / (pxStep * slow)));
        if (want != dragSent) { go(*dragP, want); dragSent = want; }
    }
    void mouseUp(const juce::MouseEvent&) override { dragP = nullptr; dragKey.clear(); eqDrag = -1; eqCardI = -1; repaint(); }
    void mouseDoubleClick(const juce::MouseEvent& e) override
    {
        auto* q = at(hit(e.position));
        if (q && q->kind == menus::Slider && ! q->tiles && q->ctl.contains(e.position)) {
            if (q->off >= 0) go(*q, q->off);     // (a double click: back to OFF, or to the middle; every value: a right click)
            else if (q->centre >= 0) go(*q, q->centre);
            else listMenu(*q);
        }
    }
    // (FLEXOR: "pas de modification des sliders avec la molette": the wheel scrolls the cards, never a value)
    // every value in a menu (a list; a slider double-clicked or right-clicked): the one it has ticked
    void listMenu(Param& q)
    {
        auto it = ed.opts.find(q.key);
        if (it == ed.opts.end()) return;
        juce::PopupMenu pm;
        const auto& v = it->second.v;
        const int cols = v.size() > 40 ? (v.size() + 39) / 40 : 1;
        for (int i = 0; i < v.size(); ++i) {
            if (cols > 1 && i && i % ((v.size() + cols - 1) / cols) == 0) pm.addColumnBreak();
            pm.addItem(1 + i, v[i], true, i == q.cur);
        }
        const juce::String key = q.key;
        juce::Component::SafePointer<MenuContent> self(this);
        pm.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(localAreaToGlobal(q.ctl.toNearestInt()))
                             .withMinimumWidth((int) juce::jmin(300.0f, q.ctl.getWidth())).withStandardItemHeight(22),
                         [self, key](int r) {
                             if (! self || r <= 0) return;
                             for (auto& c : self->cards) for (auto& p : c.ps) if (p.key == key) { self->go(p, r - 1); return; }
                         });
    }
};

struct MenuPage : Part
{
    explicit MenuPage(LBE& e) : Part(e), content(e)
    {
        view.setViewedComponent(&content, false);
        view.setScrollBarsShown(true, false);
        view.setScrollBarThickness(8);
        addAndMakeVisible(view);
    }
    juce::Viewport view;
    MenuContent content;
    void resized() override
    {
        view.setBounds(getLocalBounds());
        content.availW = getWidth() - 12;
        content.availH = getHeight();
        content.rebuild();
    }
};

// ---------------------------------------------------------------------------------------------- the sequencer ---
// (FLEXOR, 24 Nov 2026: "il me faut un vrai séquenceur"): the pattern whole, as the firmware's SEQ has it (lb_seq):
// the 64 patterns above; the break's 32 steps (each its slice's own waveform), the kick's 64 and the drums' rows; a
// step clicked on or off, dragged to paint; its settings, its bar's, the lane's below. Every edit through SEQ's own
// code (lb_step), its undo too
// the playhead's colour over a step: the skin's white, else its second colour, else its others, whichever stands out
// from the step; none does: the step's own, much darker or lighter (FLEXOR, 26 Nov 2026)
static float colDist(juce::Colour a, juce::Colour b)
{
    const float dr = a.getFloatRed() - b.getFloatRed(), dg = a.getFloatGreen() - b.getFloatGreen(), db = a.getFloatBlue() - b.getFloatBlue();
    return std::sqrt((dr * dr + dg * dg + db * db) / 3.0f);
}
static juce::Colour headOver(const ui::Skin& sk, juce::Colour under)
{
    for (auto c : { sk.white, sk.hot, sk.accent, sk.ink })
        if (colDist(c, under) > 0.32f)
            return c;
    return under.getPerceivedBrightness() > 0.5f ? under.darker(1.2f) : under.brighter(1.0f);
}

// (3 Dec 2026, FLEXOR: "met tout") the pattern as a MIDI clip for the DAW: the drums on channel 10 (36 KICK, 38 SNARE, 42 /
// 46 HAT closed / open, 39 CLAP, each step's HITS as its ratchet), the break's steps as the slices' notes (48.., the white
// keys, as the VST plays them from MIDI), over the longest lane (2 or 4 bars), at the tempo shown
static juce::File patternMidi(const lb_seq_t& q, double bpm)
{
    const int ppq = 96, s16 = ppq / 4;
    int bars = 2;
    for (int d = 0; d < 4; ++d) bars = juce::jmax(bars, juce::jlimit(1, 4, q.bars[d]));
    const int steps = bars * 16;
    juce::MidiMessageSequence mt;
    mt.addEvent(juce::MidiMessage::tempoMetaEvent((int) std::lround(60000000.0 / juce::jlimit(40.0, 300.0, bpm))), 0.0);
    mt.addEvent(juce::MidiMessage::timeSignatureMetaEvent(4, 4), 0.0);
    static const int DRUM[4] = { 36, 38, 42, 39 };
    for (int d = 0; d < 4; ++d) {
        const int len = 16 * juce::jlimit(1, 4, q.bars[d]);
        for (int st = 0; st < steps; ++st) {
            const int i = st % len;
            if (! ((q.mask[d][(i >> 4) & 3] >> (i & 15)) & 1)) continue;
            const int hits = (q.sb[d][i & 63] & 3) + 1;
            const int note = d == 2 && q.hopen[i & 31] ? 46 : DRUM[d];
            for (int h = 0; h < hits; ++h) {
                const int t = st * s16 + h * s16 / hits;
                mt.addEvent(juce::MidiMessage::noteOn(10, note, (juce::uint8) 110), t);
                mt.addEvent(juce::MidiMessage::noteOff(10, note), t + s16 / hits - 1);
            }
        }
    }
    const int bl = juce::jmax(1, q.blen);
    for (int st = 0; st < steps; ++st) {
        const int i = st % bl, sl = q.brk[i][0];
        if (sl == 0) continue;
        const int slice = sl == 1 ? i * juce::jmax(1, q.slices) / bl : sl - 2;
        if (slice < 0 || slice > 15) continue;
        mt.addEvent(juce::MidiMessage::noteOn(1, 48 + slice, (juce::uint8) 100), st * s16);
        mt.addEvent(juce::MidiMessage::noteOff(1, 48 + slice), st * s16 + s16 - 1);
    }
    mt.updateMatchedPairs();
    juce::MidiFile mf;
    mf.setTicksPerQuarterNote(ppq);
    mf.addTrack(mt);
    auto f = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("LOAF BREAKER P" + juce::String(q.pat + 1) + ".mid");
    f.deleteFile();
    if (auto os = f.createOutputStream()) mf.writeTo(*os);
    return f;
}

struct SeqPanel : Part
{
    explicit SeqPanel(LBE& e) : Part(e) {}
    int selRow = 1, selCol = 0;          // 0 the break, 1..4 KICK SN HH CP
    int paintRow = -1, paintTo = 0, brkDragFrom = 0, brkSent = 0;
    std::set<int> painted;
    juce::Point<float> downAt;
    static constexpr float HEAD_W = 186.0f, BANK_H = 58.0f, RULER_H = 18.0f;
    static const char* laneName(int r) { static const char* N[5] = { "BREAK", "KICK", "SNARE", "HAT", "CLAP" }; return N[r]; }
    juce::Colour laneCol(int r) const { return r == selRow ? s().hot : s().accent; }   // (the skin's, as the FM-1's SEQ)
    juce::Rectangle<float> gridArea() const { return { HEAD_W + 8.0f, BANK_H + RULER_H + 8.0f, getWidth() - HEAD_W - 16.0f, rowsH() }; }
    // the lanes as tall as the room allows (FLEXOR: the sequencer on the whole height), the inspector 120 px under them
    float rowH(int r) const
    {
        const float base = r == 0 ? 84.0f : r == 1 ? 60.0f : 52.0f;
        const float avail = (float) getHeight() - (BANK_H + RULER_H + 8.0f) - 126.0f - 5 * 4.0f;
        return base * juce::jlimit(1.0f, 2.2f, avail / 300.0f);
    }
    float rowsH() const { float h = 0; for (int r = 0; r < 5; ++r) h += rowH(r) + 4.0f; return h; }
    float rowY(int r) const { float y = gridArea().getY(); for (int i = 0; i < r; ++i) y += rowH(i) + 4.0f; return y; }
    float colW() const { return gridArea().getWidth() / 64.0f; }
    juce::Rectangle<float> cell(int r, int i) const { return { gridArea().getX() + i * colW() + 1.0f, rowY(r), colW() - 2.0f, rowH(r) }; }
    int laneLen(int r) const { return r == 0 ? 32 : 16 * juce::jmax(1, ed.seq.bars[r - 1]); }
    bool on(int r, int i) const { return r > 0 && (ed.seq.mask[r - 1][(i >> 4) & 3] >> (i & 15) & 1); }
    uint8_t sb(int r, int i) const { return r == 1 ? ed.seq.sb[0][i & 63] : ed.seq.sb[r - 1][i & 31]; }
    // the bank: 64 buttons, two rows of 32; the tools beside them (28 Dec 2026: P59 to P64 were under COPY and PASTE)
    juce::Rectangle<float> patBtn(int n) const
    {
        const float x0 = 92.0f, w = (tool(0).getX() - 18.0f - x0 - 10.0f) / 32.0f;
        return { x0 + (n % 32) * w + (n % 32 / 16) * 10.0f, 6.0f + (n / 32) * 25.0f, w - 2.0f, 23.0f };
    }
    juce::Rectangle<float> tool(int i) const { return { (float) getWidth() - 8.0f - (2 - i % 2) * 100.0f, 6.0f + (i / 2) * 25.0f, i == 2 ? 196.0f : 96.0f, 23.0f }; }   // COPY PASTE, CLEAR under them
    juce::Rectangle<float> midiChip() const { return { 10.0f, BANK_H + 2.0f, HEAD_W - 6.0f, RULER_H + 4.0f }; }   // (dragged to the DAW)
    bool midiDrag = false;
    juce::Rectangle<float> insp() const { const float y = gridArea().getBottom() + 6.0f; return { 8.0f, y, getWidth() - 16.0f, getHeight() - y - 4.0f }; }

    void paint(juce::Graphics& g) override
    {
        const auto& sk = s();
        const auto& q = ed.seq;
        ui::panel(g, getLocalBounds().toFloat().reduced(1.0f));
        // bank
        g.setColour(sk.dim);
        g.setFont(ui::label(12.0f));
        g.drawText("PATTERNS", 12, 6, 76, 23, juce::Justification::centredLeft);
        for (int n = 0; n < 64; ++n) {
            auto r = patBtn(n);
            const uint8_t* p = ed.pats + n * 40;
            bool any = false;
            for (int k = 4; k < 36; ++k) any |= p[k] != 0;
            const bool cur = n == q.pat, nxt = n == q.next;
            g.setColour(cur ? sk.hot : any ? sk.panel2.brighter(0.18f) : sk.panel2);
            g.fillRect(r);
            g.setColour(nxt ? sk.accent : sk.line);
            g.drawRect(r, nxt ? 2.0f : 1.0f);
            g.setColour(cur ? sk.bg : any ? sk.ink : sk.dim);
            g.setFont(ui::value(14.0f));
            g.drawText(juce::String(n + 1), r, juce::Justification::centred);
        }
        static const char* TOOLS[3] = { "COPY", "PASTE", "CLEAR ..." };   // (UNDO: beside A | B, for everything)
        for (int i = 0; i < 3; ++i) ui::button(g, tool(i), i == 1 && q.clip >= 0 ? "PASTE P" + juce::String(q.clip + 1) : juce::String(TOOLS[i]), false, false, 11.5f);
        // ruler
        const auto ga = gridArea();
        for (int i = 0; i < 64; ++i) {
            if (i % 4) continue;
            g.setColour(i % 16 ? sk.dim : sk.ink);
            g.setFont(ui::label(i % 16 ? 10.0f : 11.0f));
            g.drawText(i % 16 ? juce::String(i + 1) : "BAR " + juce::String(i / 16 + 1), (int) (ga.getX() + i * colW()) + 2, (int) (BANK_H + 4), 80, (int) RULER_H, juce::Justification::centredLeft);
        }
        ui::button(g, midiChip(), "MIDI  >  DRAG INTO THE DAW", midiDrag, false, 10.0f);
        for (int r = 0; r < 5; ++r) drawLane(g, r);
        // the bar lines
        for (int b = 1; b < 4; ++b) {
            g.setColour(sk.ink.withAlpha(0.35f));
            g.fillRect(ga.getX() + b * 16 * colW() - 1.0f, ga.getY(), 2.0f, ga.getHeight());
        }
        {                                // (4 Dec 2026, FLEXOR: where ALGORITHM is, always seen: the lane and its bar framed, as
                                         // the FM-1's SEQ lights it; the break's two bars, or a drum's bar of 16)
            const int ln = q.lane, r = ln < 2 ? 0 : 1 + (ln - 2) / 4, b = ln < 2 ? ln : (ln - 2) % 4;
            if (r >= 0 && r < 5) {
                const auto c0 = cell(r, b * 16), c1 = cell(r, b * 16 + 15);
                const auto fr = c0.getUnion(c1).expanded(3.0f, 3.0f);
                g.setColour(juce::Colours::white.withAlpha(0.08f));
                g.fillRoundedRectangle(fr, 4.0f);
                g.setColour(juce::Colours::white);
                g.drawRoundedRectangle(fr, 4.0f, 2.5f);
                juce::Rectangle<float> hd(10.0f, rowY(r), HEAD_W - 6.0f, rowH(r));
                g.drawRoundedRectangle(hd.expanded(1.0f), 3.0f, 2.0f);
            }
        }
        drawInspector(g);
    }
    void drawLane(juce::Graphics& g, int r)
    {
        const auto& sk = s();
        const auto& q = ed.seq;
        const float y = rowY(r), h = rowH(r);
        // its head
        juce::Rectangle<float> hd(10.0f, y, HEAD_W - 6.0f, h);
        g.setColour(r == selRow ? sk.panel2.brighter(0.06f) : sk.panel2);
        g.fillRect(hd);
        g.setColour(laneCol(r));
        g.fillRect(hd.withWidth(4.0f));
        g.setFont(ui::labelBold(15.0f));
        g.drawText(laneName(r), hd.reduced(12.0f, 4.0f).withHeight(18.0f), juce::Justification::centredLeft);
        g.setColour(sk.dim);
        if (r == 0) {
            ui::fitText(g, juce::String(q.brkname) + "  -  " + juce::String(q.slices) + " SLICES", hd.reduced(12.0f, 0).withTrimmedTop(24.0f).withHeight(16.0f), ui::label(11.0f), juce::Justification::centredLeft);
        } else {
            // its sound < name >, its length 16 32 64
            auto snd = soundBox(r);
            ui::button(g, snd.withWidth(20.0f), "<", false, false, 12.0f);
            ui::button(g, snd.withLeft(snd.getRight() - 20.0f), ">", false, false, 12.0f);
            g.setColour(sk.ink);
            ui::fitText(g, q.snd[r - 1], snd.reduced(22.0f, 0.0f), ui::value(15.0f));
            for (int i = 0; i < 3; ++i) ui::button(g, lenBox(r, i), juce::String(16 << i), laneLen(r) == (16 << i), false, 11.0f);
        }
        // its steps
        for (int i = 0; i < 64; ++i) {
            auto c = cell(r, i);
            const int len = laneLen(r);
            const bool echo = i >= len;
            const int src = i % len;
            const bool sel = r == selRow && i == selCol;
            const bool now = q.playing && (r == 0 ? q.bstep == src && ! echo : q.bar64 >= 0 && q.bar64 % len == src && ! echo);
            if (r == 0) drawBreakStep(g, c, src, echo, sel, now);
            else drawDrumStep(g, r, c, src, echo, sel, now);
        }
    }
    juce::Rectangle<float> soundBox(int r) const { return { 22.0f, rowY(r) + 24.0f, HEAD_W - 30.0f, 20.0f }; }
    juce::Rectangle<float> lenBox(int r, int i) const { return { 104.0f + i * 26.0f, rowY(r) + 3.0f, 24.0f, 18.0f }; }
    // a drum's step, as the FM-1's SEQ draws it in its skin (seq.c seq_picture): empty, the skin's block (every fourth
    // its line); on, its secondary colour (the lane edited: its vivid one); the step playing, the skin's white; its HITS
    // split it, a CHANCE darkens its lower half, a NUDGE a white mark how late, a kick's note a white line on top
    void drawDrumStep(juce::Graphics& g, int r, juce::Rectangle<float> c, int i, bool echo, bool sel, bool now)
    {
        const auto& sk = s();
        const bool o = on(r, i);
        const uint8_t b = sb(r, i);
        const float fade = echo ? 0.35f : 1.0f;
        const juce::Colour stepCol = o ? (r == selRow ? sk.hot : sk.accent) : (i % 4 == 0 ? sk.line : sk.panel2);
        if (! now) {
            g.setColour(stepCol.withMultipliedAlpha(fade));
            g.fillRect(c);
        } else {                                  // (26 Nov 2026, FLEXOR: "quand elle est blanche et qu'elle va sur une case
                                                  // blanche ... on ne voit pas bien": a shadow under it, its frame in a
                                                  // colour of the skin that stands out from the step, the white first,
                                                  // then the skin's second colour; an active step darker inside)
            const auto head = headOver(sk, stepCol);
            g.setColour(juce::Colours::black.withAlpha(0.6f * fade));
            g.fillRect(c.expanded(2.0f).translated(1.0f, 1.5f));
            g.setColour(head.withMultipliedAlpha(fade));
            g.fillRect(c);
            g.setColour((o ? stepCol.darker(0.45f) : sk.panel2).withMultipliedAlpha(fade));
            g.fillRect(c.reduced(3.0f));
        }
        // (8 Dec 2026, the firmware's SEQ: a step off shows its settings dimmed, a setting turned on it puts it on)
        const bool kept = ! o && (b != 0 || (r == 1 && ed.seq.note[i]) || (r == 3 && ed.seq.hopen[i & 31]));
        if (kept && ! echo) g.beginTransparencyLayer(0.45f);
        if ((o || kept) && ! echo) {
            const int hits = (b & 3) + 1;
            for (int k = 1; k < hits; ++k) {      // HITS: the step split
                g.setColour(sk.bg);
                g.fillRect(c.getX() + c.getWidth() * k / hits, c.getY() + 2.0f, 1.5f, c.getHeight() - 4.0f);
            }
            if ((b >> 2 & 7) && (b >> 2 & 7) < 6) {   // CHANCE: its lower half the block's
                g.setColour(sk.panel2.withAlpha(0.85f));
                g.fillRect(c.withTrimmedTop(c.getHeight() * 0.5f).reduced(1.0f, 1.0f));
                g.setColour(sk.bg);
                g.setFont(ui::value(10.0f));
                static const char* CH[6] = { "", "75", "50", "25", "1:2", "2:2" };
                g.drawText(CH[b >> 2 & 7], c.withTrimmedTop(c.getHeight() * 0.5f), juce::Justification::centred);
            }
            if (b >> 5) {                         // NUDGE: a white mark, how late
                g.setColour(sk.white);
                g.fillRect(c.getX() + (c.getWidth() - 4.0f) * (b >> 5) / 8.0f, c.getBottom() - 4.0f, 4.0f, 3.0f);
            }
            if (r == 3 && ed.seq.hopen[i & 31]) { // the hat open (OH, the firmware's 0.9.97): its top hollow, "OH"
                auto top = c.withHeight(c.getHeight() * 0.5f).reduced(3.0f, 3.0f);
                g.setColour(sk.bg);
                g.fillRect(top);
                g.setColour(sk.white);
                g.setFont(ui::value(10.0f));
                g.drawText("OH", top, juce::Justification::centred);
            }
            if (r == 1 && ed.seq.note[i]) {       // the kick's note: a white line on top, its value
                g.setColour(sk.white);
                g.fillRect(c.getX() + 1.0f, c.getY(), c.getWidth() - 2.0f, 3.0f);
                g.setColour(sk.bg);
                g.setFont(ui::value(11.0f));
                g.drawText((ed.seq.note[i] > 0 ? "+" : "") + juce::String(ed.seq.note[i]), c.withTrimmedTop(4.0f).withHeight(14.0f), juce::Justification::centred);
            }
        }
        if (kept && ! echo) g.endTransparencyLayer();
        if (sel) { g.setColour(sk.hot); g.drawRect(c.expanded(2.0f), 2.0f); }
    }
    // a break's step: its slice's number in the skin's vivid colour (LOOP "." and OFF "-" its labels'), reversed or
    // repeated a mark in its secondary; the step playing in the vivid one, its number dark (seq.c)
    void drawBreakStep(juce::Graphics& g, juce::Rectangle<float> c, int i, bool echo, bool sel, bool now)
    {
        const auto& sk = s();
        const uint8_t* b = ed.seq.brk[i & 31];
        const float fade = echo ? 0.4f : 1.0f;
        g.setColour((now ? sk.hot : i % 4 == 0 ? sk.line : sk.panel2).withMultipliedAlpha(fade));
        g.fillRect(c);
        // its sound: the slice it plays (LOOP: the break where it is), as a waveform
        const auto& w = ed.wave;
        const int n = (int) w.cols.size() / 4;
        float a0 = -1.0f, a1 = -1.0f;
        if (b[0] == 1) { a0 = i / 32.0f; a1 = (i + 1) / 32.0f; }
        else if (b[0] >= 2 && ! w.slices.empty()) {
            const int sl = juce::jlimit(0, (int) w.slices.size() - 1, b[0] - 2);
            a0 = w.slices[(size_t) sl];
            a1 = sl + 1 < (int) w.slices.size() ? w.slices[(size_t) sl + 1] : 1.0f;
        }
        if (n > 0 && a0 >= 0.0f) {
            const float mid = c.getCentreY() + 6.0f, half = c.getHeight() * 0.33f;
            const bool rev = b[2] & 1;
            for (float x = 0; x < c.getWidth(); x += 2.0f) {
                float t = x / c.getWidth();
                if (rev) t = 1.0f - t;
                const int col = juce::jlimit(0, n - 1, (int) ((a0 + (a1 - a0) * t) * n));
                const float pk = w.cols[(size_t) (4 * col)];
                g.setColour((now ? sk.bg : b[0] == 1 ? ui::rgb(w.cols[(size_t) (4 * col + 1)], w.cols[(size_t) (4 * col + 2)], w.cols[(size_t) (4 * col + 3)], 0.4f) : ui::rgb(w.cols[(size_t) (4 * col + 1)], w.cols[(size_t) (4 * col + 2)], w.cols[(size_t) (4 * col + 3)])).withMultipliedAlpha(fade));
                g.fillRect(c.getX() + x, mid - pk * half, 1.5f, juce::jmax(1.0f, 2.0f * pk * half));
            }
        }
        g.setColour(now ? sk.bg : b[0] >= 2 ? sk.hot : sk.dim);
        g.setFont(ui::value(13.0f));
        g.drawText(b[0] == 0 ? "-" : b[0] == 1 ? "." : juce::String(b[0] - 1), c.withHeight(16.0f), juce::Justification::centred);
        if ((b[2] & 7) && ! echo) {              // reversed or repeated: a mark
            g.setColour(now ? sk.bg : sk.accent);
            g.fillRect(c.getX() + 2.0f, c.getBottom() - 3.0f, c.getWidth() - 4.0f, 2.0f);
        }
        juce::String tags;
        if ((int8_t) b[1]) tags << ((int8_t) b[1] > 0 ? "+" : "") << (int) (int8_t) b[1];
        if (b[2] >> 1 & 3) tags << " x" << ((b[2] >> 1 & 3) + 1);
        if (b[2] & 1) tags << " R";
        if (tags.isNotEmpty()) {
            g.setColour(now ? sk.bg : sk.ink);
            ui::fitText(g, tags.trim(), c.withTrimmedTop(c.getHeight() - 16.0f).withTrimmedBottom(3.0f), ui::label(9.5f));
        }
        if (sel) { g.setColour(sk.hot); g.drawRect(c.expanded(2.0f), 2.0f); }
    }
    // ---- the inspector: the step, its bar, the lane
    struct Ctl { juce::String name, val; int op, c; int n, cur; juce::StringArray seg; juce::Rectangle<float> r; };
    std::vector<Ctl> ctls;
    std::vector<std::pair<juce::Rectangle<float>, int>> btns;   // (the bar's and the lane's tools)
    void drawInspector(juce::Graphics& g)
    {
        const auto& sk = s();
        const auto& q = ed.seq;
        auto a = insp();
        ui::panel(g, a, selRow == 0 ? "STEP " + juce::String(selCol % 32 + 1) + "  -  BREAK" : "STEP " + juce::String(selCol + 1) + "  -  " + laneName(selRow));
        ctls.clear();
        btns.clear();
        auto r = a.reduced(14.0f, 0.0f).withTrimmedTop(16.0f).withTrimmedBottom(10.0f);
        auto add = [&](const juce::String& name, const juce::String& val, int op, int c, int n, int cur, juce::StringArray seg, float w) {
            Ctl k { name, val, op, c, n, cur, seg, r.removeFromLeft(w) };
            r.removeFromLeft(14.0f);
            ctls.push_back(k);
        };
        if (selRow == 0) {
            const uint8_t* b = q.brk[selCol & 31];
            juce::StringArray sl { "OFF", "LOOP" };
            for (int i = 1; i <= q.slices; ++i) sl.add(juce::String(i));
            add("SLICE", sl[juce::jmin((int) b[0], sl.size() - 1)], 4, 0, sl.size(), b[0], {}, 230.0f);
            add("PITCH", ((int8_t) b[1] > 0 ? "+" : "") + juce::String((int) (int8_t) b[1]) + " ST", 4, 1, 25, (int8_t) b[1] + 12, {}, 190.0f);
            add("REPEAT", {}, 4, 2, 4, b[2] >> 1 & 3, { "X1", "X2", "X3", "X4" }, 160.0f);
            add("DIRECTION", {}, 4, 3, 2, b[2] & 1, { "FORWARD", "REVERSE" }, 150.0f);
        } else {
            const uint8_t b = sb(selRow, selCol);
            if (selRow == 1) add("NOTE", (q.note[selCol] > 0 ? "+" : "") + juce::String(q.note[selCol]) + " ST", 2, 0, 16, q.note[selCol] + 8, {}, 150.0f);
            if (selRow == 3) add("HH / OH", {}, 2, 0, 2, q.hopen[selCol & 31] ? 1 : 0, { "HH", "OH" }, 150.0f);   // (the hat closed or open)
            add("HITS", {}, 2, 1, 4, b & 3, { "1", "2", "3", "4" }, 130.0f);
            add("CHANCE", {}, 2, 2, 6, juce::jmin(5, b >> 2 & 7), { "100%", "75%", "50%", "25%", "1:2", "2:2" }, 260.0f);
            add("NUDGE", (b >> 5) ? "+" + juce::String(b >> 5) + "/16" : "ON GRID", 2, 3, 8, b >> 5, {}, 140.0f);
        }
        for (auto& k : ctls) {
            g.setColour(sk.dim);
            g.setFont(ui::label(11.5f));
            g.drawText(k.name, k.r.withHeight(16.0f), juce::Justification::centredLeft);
            auto c = k.r.withTrimmedTop(18.0f).withHeight(30.0f);
            if (k.seg.size()) {
                const float w = c.getWidth() / k.seg.size();
                for (int i = 0; i < k.seg.size(); ++i) ui::button(g, { c.getX() + i * w, c.getY(), w - 2.0f, c.getHeight() }, k.seg[i], i == k.cur, false, 11.5f);
            } else {
                g.setColour(sk.panel2);
                g.fillRect(c);
                const float t = k.n > 1 ? (float) k.cur / (k.n - 1) : 0.0f;
                g.setColour(sk.accent.withAlpha(0.4f));
                g.fillRect(c.withWidth(juce::jmax(2.0f, c.getWidth() * t)));
                g.setColour(sk.hot);
                g.fillRect(c.getX() + c.getWidth() * t - 1.0f, c.getY(), 3.0f, c.getHeight());
                g.setColour(sk.line);
                g.drawRect(c, 1.0f);
                g.setColour(sk.ink);
                ui::fitText(g, k.val, c.reduced(8.0f, 0.0f), ui::value(18.0f), juce::Justification::centredRight);
            }
        }
        // the tools: the bar (FILL - +, CLEAR, 4X4, its copy onto bar n), the lane (a step earlier, later), the pattern
        auto t = r.withTrimmedTop(18.0f).withHeight(30.0f);
        auto bt = [&](const juce::String& s2, int id, float w) { auto b = t.removeFromLeft(w); t.removeFromLeft(6.0f); ui::button(g, b, s2, false, false, 11.0f); btns.push_back({ b, id }); };
        g.setColour(sk.dim);
        g.setFont(ui::label(11.5f));
        g.drawText(selRow ? "BAR " + juce::String(selCol / 16 + 1) + "  (COPY TO > M..)  /  LANE" : "LANE", r.withHeight(16.0f), juce::Justification::centredLeft);
        if (selRow) {
            bt("FILL -", 1, 50.0f); bt("FILL +", 2, 50.0f); bt("CLEAR", 3, 52.0f); bt("4X4", 4, 40.0f);
            for (int k = 0; k < laneLen(selRow) / 16; ++k) if (k != selCol / 16) bt("> M" + juce::String(k + 1), 10 + k, 46.0f);
        } else {
            bt((selCol & 31) < 16 ? "COPY > 17-32" : "COPY > 1-16", 11, 110.0f);
            bt("CLEAR BREAK", 6, 96.0f);
        }
        bt("<< 1 STEP", 7, 66.0f);
        bt("1 STEP >>", 8, 66.0f);
    }
    // ---- the mouse
    int rowAt(float y) const { for (int r = 0; r < 5; ++r) if (y >= rowY(r) && y < rowY(r) + rowH(r)) return r; return -1; }
    int colAt(float x) const { const auto ga = gridArea(); return x < ga.getX() || x >= ga.getRight() ? -1 : (int) ((x - ga.getX()) / colW()); }
    void stepOp(int op, int a, int b, int c, int delta)
    {
        // (the break's SLICE and PITCH take the turn whole; the others move one a call)
        if (op == 4 && c <= 1) { ed.proc.step(op, a, b, c, delta); return; }
        for (int i = 0; i < std::abs(delta); ++i) ed.proc.step(op, a, b, c, delta > 0 ? 1 : -1);
    }
    void mouseDown(const juce::MouseEvent& e) override
    {
        const auto p = e.position;
        downAt = p;
        midiDrag = midiChip().contains(p);   // (the MIDI clip: dragged out, below)
        if (midiDrag) { repaint(); return; }
        // bank, tools
        for (int n = 0; n < 64; ++n) if (patBtn(n).contains(p)) { ed.proc.step(5, n, 0, 0, 0); return; }
        for (int i = 0; i < 3; ++i)
            if (tool(i).contains(p)) {
                if (i == 0) ed.proc.step(7, 0, 0, 0, 0);
                else if (i == 1) ed.proc.step(8, 0, 0, 0, 0);
                else {
                    juce::PopupMenu m;
                    m.addItem(1, "Clear the drums (the break keeps its steps)");
                    m.addItem(2, "Clear the break's steps");
                    m.addItem(3, "Clear the whole pattern");
                    juce::Component::SafePointer<SeqPanel> self(this);
                    m.showMenuAsync(juce::PopupMenu::Options(), [self](int r) { if (self && r) self->ed.proc.step(r == 1 ? 11 : r == 2 ? 12 : 13, 0, 0, 0, 0); });
                }
                return;
            }
        // lane heads: the sound, the length
        for (int r = 1; r < 5; ++r) {
            auto snd = soundBox(r);
            if (snd.withWidth(20.0f).contains(p)) { ed.proc.step(3, r - 1, 0, 1, -1); return; }
            if (snd.withLeft(snd.getRight() - 20.0f).contains(p)) { ed.proc.step(3, r - 1, 0, 1, 1); return; }
            for (int i = 0; i < 3; ++i)
                if (lenBox(r, i).contains(p)) {
                    const int now = laneLen(r) == 16 ? 0 : laneLen(r) == 32 ? 1 : 2;
                    stepOp(3, r - 1, 0, 3, i - now);
                    return;
                }
        }
        // the inspector
        for (auto& k : ctls) {
            auto c = k.r.withTrimmedTop(18.0f).withHeight(30.0f);
            if (! c.contains(p)) continue;
            int want;
            if (k.seg.size()) want = (int) ((p.x - c.getX()) / (c.getWidth() / k.seg.size()));
            else { want = k.cur; sliderCtl = &k - ctls.data(); sliderFrom = k.cur; sliderSent = k.cur; return; }
            ctlTo(k, want);
            return;
        }
        for (auto& b : btns)
            if (b.first.contains(p)) { tool2(b.second); return; }
        // the grid
        const int r = rowAt(p.y), i = colAt(p.x);
        if (r < 0 || i < 0 || i >= laneLen(r)) return;
        selRow = r;
        selCol = i;
        if (r > 0 && ! e.mods.isPopupMenu()) {
            paintRow = r;
            paintTo = on(r, i) ? 0 : 1;
            painted = { i };
            ed.proc.step(1, r - 1, i, 0, 0);
            ed.seq.mask[r - 1][i >> 4] ^= (uint16_t) (1u << (i & 15));
        } else if (r == 0) { brkDragFrom = brkSent = ed.seq.brk[i & 31][0]; }
        repaint();
    }
    int sliderCtl = -1, sliderFrom = 0, sliderSent = 0;
    void ctlTo(const Ctl& k, int want)
    {
        want = juce::jlimit(0, k.n - 1, want);
        if (want == k.cur) return;
        if (selRow == 0) stepOp(4, 0, selCol & 31, k.c, want - k.cur);
        else stepOp(2, selRow - 1, selCol, k.c, want - k.cur);
    }
    void tool2(int id)
    {
        const int d = selRow - 1, bar = selCol / 16;
        if (id == 1 || id == 2) ed.proc.step(3, d, bar, 0, id == 1 ? -1 : 1);
        else if (id == 3 || id == 4) ed.proc.step(3, d, bar, 2, id == 3 ? -1 : 1);
        else if (id == 6) ed.proc.step(12, 0, 0, 0, 0);
        else if (id == 7 || id == 8) ed.proc.step(9, selRow == 0 ? 4 : d, 0, 0, id == 7 ? -1 : 1);
        else if (id >= 10 && selRow == 0) ed.proc.step(10, 4, (selCol & 31) / 16, 1 - (selCol & 31) / 16, 0);   // (the break: one half onto the other)
        else if (id >= 10) ed.proc.step(10, d, bar, id - 10, 0);
    }
    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (midiDrag) {                  // the pattern as a .mid, dropped where the DAW takes it
            if (e.getDistanceFromDragStart() < 6) return;
            midiDrag = false;
            repaint();
            const auto f = patternMidi(ed.seq, (double) ed.m.bpm);
            if (f.existsAsFile())
                juce::DragAndDropContainer::performExternalDragDropOfFiles({ f.getFullPathName() }, false, this);
            return;
        }
        if (sliderCtl >= 0 && sliderCtl < (int) ctls.size()) {
            auto& k = ctls[(size_t) sliderCtl];
            const float px = juce::jlimit(3.0f, 24.0f, k.r.getWidth() * 1.3f / juce::jmax(1, k.n - 1));
            const int want = juce::jlimit(0, k.n - 1, sliderFrom + (int) std::floor(e.getDistanceFromDragStartX() / px + 0.5f));
            if (want != sliderSent) {
                Ctl k2 = k;
                k2.cur = sliderSent;
                ctlTo(k2, want);
                sliderSent = want;
            }
            return;
        }
        if (paintRow > 0) {                      // painting: each step met set as the first became
            const int i = colAt(e.position.x);
            if (i >= 0 && i < laneLen(paintRow) && ! painted.count(i)) {
                painted.insert(i);
                if ((on(paintRow, i) ? 1 : 0) != paintTo) {
                    ed.proc.step(1, paintRow - 1, i, 0, 0);
                    ed.seq.mask[paintRow - 1][i >> 4] ^= (uint16_t) (1u << (i & 15));
                }
                repaint();
            }
            return;
        }
        if (selRow == 0 && rowAt(downAt.y) == 0) {   // a break step dragged up / down: its slice
            const int want = juce::jlimit(0, ed.seq.slices + 1, brkDragFrom + (int) (-e.getDistanceFromDragStartY() / 8));
            if (want != brkSent) { ed.proc.step(4, 0, selCol & 31, 0, want - brkSent); brkSent = want; }
        }
    }
    void mouseUp(const juce::MouseEvent&) override { paintRow = -1; sliderCtl = -1; painted.clear(); if (midiDrag) { midiDrag = false; repaint(); } }
    // the keyboard (FLEXOR: "se déplacer facilement de gauche à droite et de haut en bas dans le séquenceur et appuyer
    // sur entrée pour mettre une step"): the cursor (the step picked), the step on / off, its values, the lane moved
    void command(int c)
    {
        using A = KeyAction;
        const int len = laneLen(selRow);
        auto col = [&](int v) { selCol = juce::jlimit(0, laneLen(selRow) - 1, v); };
        const uint8_t* b = ed.seq.brk[selCol & 31];
        switch (c) {
        case A::SeqLeft: col(selCol - 1); break;
        case A::SeqRight: col(selCol + 1); break;
        case A::SeqBeatLeft: col(selCol % 4 ? selCol / 4 * 4 : selCol - 4); break;
        case A::SeqBeatRight: col((selCol / 4 + 1) * 4); break;
        case A::SeqBarLeft: col(selCol % 16 ? selCol / 16 * 16 : selCol - 16); break;
        case A::SeqBarRight: col((selCol / 16 + 1) * 16); break;
        case A::SeqHome: col(0); break;
        case A::SeqEnd: col(len - 1); break;
        case A::SeqUp: selRow = juce::jmax(0, selRow - 1); col(selCol); break;
        case A::SeqDown: selRow = juce::jmin(4, selRow + 1); col(selCol); break;
        case A::SeqToggle:
            if (selRow > 0) { ed.proc.step(1, selRow - 1, selCol, 0, 0); ed.seq.mask[selRow - 1][selCol >> 4] ^= (uint16_t) (1u << (selCol & 15)); }
            else ed.proc.step(4, 0, selCol & 31, 0, b[0] ? -(int) b[0] : 1);   // (the break: OFF, or LOOP)
            break;
        case A::SeqClear:
            if (selRow > 0 && on(selRow, selCol)) { ed.proc.step(1, selRow - 1, selCol, 0, 0); ed.seq.mask[selRow - 1][selCol >> 4] ^= (uint16_t) (1u << (selCol & 15)); }
            else if (selRow == 0 && b[0]) ed.proc.step(4, 0, selCol & 31, 0, -(int) b[0]);
            break;
        case A::SeqMainUp: case A::SeqMainDown: {
            const int d = c == A::SeqMainUp ? 1 : -1;
            if (selRow == 0) ed.proc.step(4, 0, selCol & 31, 0, d);           // (the break: its slice)
            else ed.proc.step(2, selRow - 1, selCol, 1, d);                     // (a drum: its HITS)
            break;
        }
        case A::SeqAltUp: case A::SeqAltDown: {
            const int d = c == A::SeqAltUp ? 1 : -1;
            if (selRow == 0) ed.proc.step(4, 0, selCol & 31, 1, d);           // (the break: its pitch)
            else ed.proc.step(2, selRow - 1, selCol, selRow == 1 ? 0 : 2, d);   // (the kick: its note; a drum: its chance)
            break;
        }
        case A::SeqChanceUp: case A::SeqChanceDown: {
            const int d = c == A::SeqChanceUp ? 1 : -1;
            if (selRow == 0) ed.proc.step(4, 0, selCol & 31, 2, d);           // (the break: its repeat)
            else ed.proc.step(2, selRow - 1, selCol, 2, d);
            break;
        }
        case A::SeqNudgeUp: case A::SeqNudgeDown: {
            const int d = c == A::SeqNudgeUp ? 1 : -1;
            if (selRow == 0) ed.proc.step(4, 0, selCol & 31, 3, d);           // (the break: reversed or not)
            else ed.proc.step(2, selRow - 1, selCol, 3, d);
            break;
        }
        case A::SeqRotLeft: ed.proc.step(9, selRow == 0 ? 4 : selRow - 1, 0, 0, -1); break;
        case A::SeqRotRight: ed.proc.step(9, selRow == 0 ? 4 : selRow - 1, 0, 0, 1); break;
        default: break;
        }
        repaint();
    }
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        const int r = rowAt(e.position.y), i = colAt(e.position.x);
        const int d = w.deltaY > 0 ? 1 : w.deltaY < 0 ? -1 : 0;
        if (! d || r < 0 || i < 0 || i >= laneLen(r)) return;
        selRow = r;
        selCol = i;
        if (r == 0) ed.proc.step(4, 0, i & 31, 0, d);      // the break: its slice
        else if (on(r, i)) ed.proc.step(2, r - 1, i, 1, d);   // a drum on: its HITS
        repaint();
    }
};


// ------------------------------------------------------------------------------------------------ the arranger ---
// (FLEXOR: "penser la VST comme un mini DAW"): SONG's 8 tracks on a timeline, each item a block as long as it plays
// (a pattern's loops, a drop's build), dragged to its place, + to add, its pattern, loops, break and kick below; the
// track played from here. Written whole through the firmware's own check (lbcore lb_track_write)
struct SongPanel : Part
{
    explicit SongPanel(LBE& e) : Part(e) {}
    std::vector<lb_track_t> tr;
    int selT = 0, selI = -1, dragI = -1, dragT = -1, hover = -1;
    float dragX = 0.0f, dragY = 0.0f, downX = 0.0f, downY = 0.0f;
    // (FLEXOR: "gérer les patterns ici comme dans un piano roll ... pouvoir les étendre, mettre entre d'autres"): a block's
    // right edge stretched (its loops), a block dragged between two others, onto another track (CTRL / ALT: a copy), the
    // palette's patterns dragged in where they go (a click: after the block picked), a right click to insert
    int resT = -1, resI = -1;            // (a block stretched: its track and place)
    float resPb = 1.0f;                  // (the bar's width when the stretch began)
    int palV = -1;                       // (a palette's pattern held: its item, 1..64 / 0xFE / 0xFD)
    juce::Point<float> palAt;
    int dropT = -1, dropAt = -1;         // (where a drag would land: the track and the place)
    int palGrp = 0;                      // (the palette's group of 16)
    bool busy() const { return dragI >= 0 || resI >= 0 || palV >= 0; }
    static constexpr float HEAD = 170.0f, TOP = 28.0f, PAL_H = 26.0f, LANES = TOP + PAL_H + 6.0f;
    float laneH() const { return juce::jlimit(26.0f, 70.0f, ((float) getHeight() - LANES - 52.0f) / 8.0f - 4.0f); }   // (the lanes as tall as the room)
    juce::Rectangle<float> lane(int t) const { return { 8.0f, LANES + t * (laneH() + 4.0f), (float) getWidth() - 16.0f, laneH() }; }
    juce::Rectangle<float> inspector() const { const float y = LANES + 8 * (laneH() + 4.0f) + 6.0f; return { 8.0f, y, (float) getWidth() - 16.0f, (float) getHeight() - y - 6.0f }; }
    // the palette: < P1-16 >, the group's 16 patterns, DROP, GAP (j: 0 <, 1 the group, 2 >, 3..18 its patterns, 19, 20)
    juce::Rectangle<float> palBtn(int j) const
    {
        const float y = TOP + 1.0f, h = PAL_H - 2.0f;
        float x = 14.0f;
        if (j == 0) return { x, y, 22.0f, h };
        x += 24.0f;
        if (j == 1) return { x, y, 70.0f, h };
        x += 72.0f;
        if (j == 2) return { x, y, 22.0f, h };
        x += 32.0f;
        const float w = juce::jlimit(24.0f, 52.0f, ((float) getWidth() - x - 140.0f) / 16.0f);
        if (j <= 18) return { x + (j - 3) * w, y, w - 3.0f, h };
        x += 16.0f * w + 10.0f;
        return j == 19 ? juce::Rectangle<float>(x, y, 58.0f, h) : juce::Rectangle<float>(x + 62.0f, y, 48.0f, h);
    }
    int palValue(int j) const { return j >= 3 && j <= 18 ? palGrp * 16 + j - 2 : j == 19 ? 0xFE : j == 20 ? 0xFD : -1; }
    struct Item { uint8_t it, rep, tb, tk; };
    static Item get(const lb_track_t& k, int i) { return { k.it[i], k.rep[i], k.tb[i], k.tk[i] }; }
    static void put(lb_track_t& k, int i, Item a) { k.it[i] = a.it; k.rep[i] = a.rep; k.tb[i] = a.tb; k.tk[i] = a.tk; }
    static void removeAt(lb_track_t& k, int i)
    {
        for (int q = i; q < 31; ++q) put(k, q, get(k, q + 1));
        k.it[31] = 0; k.rep[31] = k.tb[31] = k.tk[31] = 0;
    }
    static bool insertAt(lb_track_t& k, int i, Item a)
    {
        const int n = count(k);
        if (n >= 32) return false;
        i = juce::jlimit(0, n, i);
        for (int q = n; q > i; --q) put(k, q, get(k, q - 1));
        put(k, i, a);
        return true;
    }
    int laneAt(float y) const { for (int t = 0; t < 8; ++t) if (lane(t).expanded(0.0f, 2.0f).contains(lane(t).getX() + 1.0f, y)) return t; return -1; }
    int placeAt(int t, float x) const   // (the place a block dropped at x takes: before the first block whose middle is right of it)
    {
        const int n = count(tr[(size_t) t]);
        for (int i = 0; i < n; ++i) if (x < block(t, i).getCentreX()) return i;
        return n;
    }
    float placeX(int t, int i) const
    {
        const int n = count(tr[(size_t) t]);
        if (i < n) return block(t, i).getX() - 2.0f;
        return n ? block(t, n - 1).getRight() + 1.0f : lane(t).getX() + HEAD;
    }
    int edgeAt(juce::Point<float> p, int& t) const   // (a block's right edge under the hand: stretched)
    {
        for (t = 0; t < (int) tr.size(); ++t)
            for (int i = 0; i < count(tr[(size_t) t]); ++i) {
                const auto r = block(t, i);
                if (tr[(size_t) t].it[i] != 0xFE && p.y >= r.getY() && p.y <= r.getBottom() && p.x >= r.getRight() - 7.0f && p.x <= r.getRight() + 3.0f)
                    return i;
            }
        t = -1;
        return -1;
    }
    static int count(const lb_track_t& t) { int n = 0; while (n < 32 && t.it[n]) n++; return n; }
    static int bars(const lb_track_t& t, int i) { return t.it[i] == 0xFE ? juce::jmax(1, t.dropbars) : juce::jmax(1, (int) t.rep[i]) * juce::jmax(1, t.patbars); }
    float pxBar() const
    {
        int most = 32;
        for (auto& t : tr) { int b = 0; for (int i = 0; i < count(t); ++i) b += bars(t, i); most = juce::jmax(most, b + 4); }
        return ((float) getWidth() - 16.0f - HEAD - 40.0f) / (float) most;
    }
    juce::Rectangle<float> block(int t, int i) const
    {
        const auto l = lane(t);
        float x = l.getX() + HEAD;
        for (int k = 0; k < i; ++k) x += bars(tr[(size_t) t], k) * pxBar();
        return { x + 1.0f, l.getY() + 2.0f, bars(tr[(size_t) t], i) * pxBar() - 2.0f, l.getHeight() - 4.0f };
    }
    juce::Rectangle<float> plus(int t) const
    {
        const int n = count(tr[(size_t) t]);
        const float x = n ? block(t, n - 1).getRight() + 4.0f : lane(t).getX() + HEAD + 2.0f;
        return { x, lane(t).getY() + 5.0f, 26.0f, laneH() - 10.0f };
    }
    juce::Rectangle<float> playBtn(int t) const { return { lane(t).getX() + 96.0f, lane(t).getY() + 5.0f, 30.0f, laneH() - 10.0f }; }
    juce::Rectangle<float> endBtn(int t) const { return { lane(t).getX() + 130.0f, lane(t).getY() + 5.0f, 34.0f, laneH() - 10.0f }; }
    juce::String label(const lb_track_t& t, int i) const
    {
        const int v = t.it[i];
        if (v == 0xFE) return "DROP " + juce::String((t.tb[i] >> 3 & 15) ? juce::String((t.tb[i] >> 3) & 15) : juce::String());
        if (v == 0xFD) return "GAP";
        return "P" + juce::String(v) + (t.rep[i] > 1 ? "  x" + juce::String(t.rep[i]) : juce::String());
    }
    void paint(juce::Graphics& g) override
    {
        const auto& sk = s();
        g.setColour(sk.bg.brighter(0.02f));
        g.fillRoundedRectangle(getLocalBounds().toFloat(), 6.0f);
        g.setColour(sk.line);
        g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(0.5f), 6.0f, 1.0f);
        g.setColour(sk.dim);
        g.setFont(ui::label(8.5f).withExtraKerningFactor(0.14f));
        g.drawText("TRACKS  /  DRAG: MOVE (CTRL: COPY, ALSO TO ANOTHER TRACK)   RIGHT EDGE: STRETCH   PALETTE: DRAG IT WHERE YOU WANT (CLICK: AFTER THE BLOCK PICKED)   RIGHT CLICK: INSERT   >: PLAY",
                   14, 4, 1400, 20, juce::Justification::centredLeft);
        {                                // the palette
            static const char* GRP[4] = { "SUB", "PUNCH", "GRIT", "HIT" };
            ui::button(g, palBtn(0), "<", false, false, 12.0f);
            ui::button(g, palBtn(1), "P" + juce::String(palGrp * 16 + 1) + "-" + juce::String(palGrp * 16 + 16), false, false, 11.0f);
            ui::button(g, palBtn(2), ">", false, false, 12.0f);
            for (int j = 3; j <= 20; ++j) {
                auto r = palBtn(j);
                const int v = palValue(j);
                g.setColour(v == 0xFE ? sk.hot.withAlpha(0.85f) : sk.panel2.brighter(0.1f));
                g.fillRoundedRectangle(r, 3.0f);
                if (v == 0xFD) ui::hatch(g, r);
                if (v >= 1 && v <= 64) { g.setColour(ui::layer(GRP[(v - 1) / 16])); g.fillRoundedRectangle(r.withWidth(3.0f), 1.5f); }
                g.setColour(v == 0xFE ? sk.bg : sk.ink);
                ui::fitText(g, v == 0xFE ? juce::String("DROP") : v == 0xFD ? juce::String("GAP") : "P" + juce::String(v), r.reduced(4.0f, 0.0f), ui::labelBold(10.5f));
            }
        }
        if (tr.size() < 8) return;
        const float pb = pxBar();
        for (int t = 0; t < 8; ++t) {
            const auto& k = tr[(size_t) t];
            auto l = lane(t);
            const bool cur = k.cur == t;
            g.setColour(cur ? sk.panel2.brighter(0.04f) : sk.panel);
            g.fillRoundedRectangle(l, 4.0f);
            if (cur) { g.setColour(sk.ink); g.fillRoundedRectangle(l.withWidth(3.0f), 1.5f); }
            for (int b = 0; b * pb < l.getWidth() - HEAD; b += 4) {   // (the bars: every 4 a line)
                g.setColour(sk.line.withAlpha(b % 16 ? 0.35f : 0.8f));
                g.fillRect(l.getX() + HEAD + b * pb, l.getY(), 1.0f, l.getHeight());
            }
            g.setColour(cur ? sk.hot : sk.ink);
            g.setFont(ui::labelBold(14.0f));
            g.drawText("TRACK " + juce::String(t + 1), l.withWidth(92.0f).translated(8.0f, 0.0f), juce::Justification::centredLeft);
            ui::button(g, playBtn(t), k.on && cur ? "[]" : ">", k.on && cur, false, 12.0f);
            static const char* END[3] = { "LOOP", "STOP", "HOLD" };
            ui::button(g, endBtn(t), END[juce::jlimit(0, 2, k.end)], false, false, 9.5f);
            const int n = count(k);
            for (int i = 0; i < n; ++i) {
                if (t == dragT && i == dragI) continue;
                drawBlock(g, t, i, block(t, i));
            }
            if (n < 32) ui::button(g, plus(t), "+", false, false, 13.0f);
        }
        if (dropT >= 0 && dropT < 8 && ((dragI >= 0 && std::abs(dragX) + std::abs(dragY) > 6.0f) || palV >= 0)) {   // where it lands
            const auto l = lane(dropT);
            g.setColour(sk.hot);
            g.fillRoundedRectangle(placeX(dropT, dropAt) - 1.5f, l.getY() - 3.0f, 3.0f, l.getHeight() + 6.0f, 1.5f);
        }
        if (dragI >= 0 && dragT >= 0 && dragT < 8)   // the block held, under the hand
            drawBlock(g, dragT, dragI, block(dragT, dragI).translated(dragX, dragY));
        if (palV >= 0) {                 // a palette's pattern held
            const float w = palV == 0xFE ? 58.0f : 46.0f;
            auto r = juce::Rectangle<float>(palAt.x - w / 2, palAt.y - 13.0f, w, 26.0f);
            g.setColour(sk.hot.withAlpha(0.9f));
            g.fillRoundedRectangle(r, 3.0f);
            g.setColour(sk.bg);
            ui::fitText(g, palV == 0xFE ? juce::String("DROP") : palV == 0xFD ? juce::String("GAP") : "P" + juce::String(palV), r.reduced(4.0f, 0.0f), ui::labelBold(11.0f));
        }
        drawInspector(g);
    }
    void drawBlock(juce::Graphics& g, int t, int i, juce::Rectangle<float> r)
    {
        const auto& sk = s();
        const auto& k = tr[(size_t) t];
        const int v = k.it[i];
        const bool sel = t == selT && i == selI, now = k.on && k.cur == t && k.pos == i;
        // a pattern: its group's colour on its left (P1-16 red, 17-32 amber, 33-48 green, 49-64 blue), its kicks and
        // snares drawn small, bar after bar; a drop bright; a gap hatched
        static const char* GRP[4] = { "SUB", "PUNCH", "GRIT", "HIT" };
        const bool pat = v >= 1 && v <= 64;
        const auto gc = pat ? ui::layer(GRP[(v - 1) / 16]) : sk.hot;
        g.setColour(v == 0xFE ? sk.hot.withAlpha(0.85f) : v == 0xFD ? sk.panel2 : sk.panel2.brighter(0.1f));
        g.fillRoundedRectangle(r, 3.0f);
        if (v == 0xFD) ui::hatch(g, r);
        if (pat) {
            g.setColour(gc);
            g.fillRoundedRectangle(r.withWidth(4.0f), 1.5f);
            const uint8_t* pp = ed.pats + (size_t) (v - 1) * 40;
            const float pb = pxBar(), stepW = pb / 16.0f;
            const int nb = (int) (r.getWidth() / juce::jmax(1.0f, pb));
            for (int b = 0; b < nb && stepW > 0.8f; ++b)
                for (int d = 0; d < 3; ++d) {            // (KICK, SNARE, HAT: three rows of ticks)
                    const int bars = juce::jmax(1, (int) pp[d]);
                    const uint16_t m = (uint16_t) (pp[4 + d * 8 + (b % bars) * 2] | pp[4 + d * 8 + (b % bars) * 2 + 1] << 8);
                    for (int st = 0; st < 16; ++st)
                        if (m >> st & 1u) {
                            g.setColour((d == 0 ? gc : sk.ink).withAlpha(d == 0 ? 0.9f : 0.45f));
                            g.fillRect(r.getX() + 6.0f + b * pb + st * stepW, r.getBottom() - 5.0f - d * 4.0f, juce::jmax(1.0f, stepW - 0.5f), 2.5f);
                        }
                }
        }
        if (now) { g.setColour(sk.white); g.drawRoundedRectangle(r.expanded(1.0f), 3.0f, 2.0f); }
        if (sel) { g.setColour(sk.hot); g.drawRoundedRectangle(r.expanded(2.0f), 3.0f, 2.0f); }
        if (v != 0xFE) {                 // (its right edge: a grip, stretched)
            g.setColour((sel ? sk.hot : sk.ink).withAlpha(t == resT && i == resI ? 1.0f : 0.35f));
            g.fillRoundedRectangle(r.getRight() - 4.0f, r.getY() + r.getHeight() * 0.25f, 2.5f, r.getHeight() * 0.5f, 1.0f);
            if (t == resT && i == resI) { g.setColour(sk.hot); g.drawRoundedRectangle(r.expanded(1.0f), 3.0f, 1.5f); }
        }
        g.setColour(v == 0xFD ? sk.dim : v == 0xFE ? sk.bg : sk.ink);
        ui::fitText(g, label(k, i), r.reduced(8.0f, 0.0f).withTrimmedBottom(r.getHeight() * 0.42f), ui::labelBold(11.0f), juce::Justification::centredLeft);
        juce::String sub;
        if (v != 0xFE && v != 0xFD && k.tb[i]) sub << "B" << (int) k.tb[i] << " ";
        if (k.tk[i]) sub << "K" << (int) k.tk[i];
        if (sub.isNotEmpty()) { g.setColour(sk.dim); ui::fitText(g, sub, r.reduced(8.0f, 0.0f).withTrimmedRight(r.getWidth() * 0.4f).withTrimmedTop(r.getHeight() * 0.5f).withTrimmedBottom(8.0f), ui::label(8.0f), juce::Justification::centredLeft); }
    }
    // the item picked: its pattern, loops, break, kick; out, a copy, its kind
    std::vector<std::pair<juce::Rectangle<float>, int>> ib;
    void drawInspector(juce::Graphics& g)
    {
        const auto& sk = s();
        ib.clear();
        auto a = inspector();
        if (selI < 0 || selT >= (int) tr.size() || selI >= count(tr[(size_t) selT])) {
            g.setColour(sk.dim);
            g.setFont(ui::label(12.0f));
            g.drawText("Click an item of a track to set it here.", a, juce::Justification::centredLeft);
            return;
        }
        const auto& k = tr[(size_t) selT];
        g.setColour(sk.ink);
        g.setFont(ui::labelBold(14.0f));
        g.drawText("TRACK " + juce::String(selT + 1) + "  /  " + juce::String(selI + 1) + ":  " + label(k, selI), a.removeFromLeft(240.0f), juce::Justification::centredLeft);
        auto bt = [&](const juce::String& t, int id, float w) { auto r = a.removeFromLeft(w).reduced(2.0f, 4.0f); ui::button(g, r, t, false, false, 11.0f); ib.push_back({ r, id }); a.removeFromLeft(4.0f); };
        const bool pat = k.it[selI] != 0xFE && k.it[selI] != 0xFD;
        if (pat) { bt("< P", 1, 34); bt("PATTERN...", 2, 92); bt("P >", 3, 34); bt("- LOOP", 4, 62); bt("LOOP +", 5, 62); bt("BREAK...", 6, 84); }
        bt("KICK...", 7, 76);
        bt("<< ", 8, 40); bt(" >>", 9, 40);
        bt("DUPLICATE", 10, 92); bt("DELETE", 11, 92);
    }
    void write(const lb_track_t& t) { ed.proc.trackWrite(t); repaint(); }
    static void patternMenu(juce::PopupMenu& m, int base)   // (the patterns by group, DROP, GAP: base + item)
    {
        for (int gq = 0; gq < 4; ++gq) {
            juce::PopupMenu sub;
            for (int p = gq * 16 + 1; p <= gq * 16 + 16; ++p) sub.addItem(base + p, "P" + juce::String(p));
            m.addSubMenu("P" + juce::String(gq * 16 + 1) + " - P" + juce::String(gq * 16 + 16), sub);
        }
        m.addItem(base + 0xFE, "DROP");
        m.addItem(base + 0xFD, "GAP (a hole to fill)");
    }
    void blockMenu(int t, int i)        // (a right click: insert before / after it, its pattern, its loops, out)
    {
        juce::PopupMenu m, before, after, repl, loops;
        patternMenu(before, 1000);
        patternMenu(after, 2000);
        patternMenu(repl, 3000);
        const auto& k = tr[(size_t) t];
        const bool full = count(k) >= 32, drop = k.it[i] == 0xFE;
        for (int r = 1; r <= 16; ++r) loops.addItem(4000 + r, "x" + juce::String(r), true, k.rep[i] == r);
        m.addSubMenu("Insert before", before, ! full);
        m.addSubMenu("Insert after", after, ! full);
        m.addSubMenu("Replace with", repl);
        m.addSubMenu("Loops", loops, ! drop);
        m.addSeparator();
        m.addItem(5001, "Duplicate", ! full);
        m.addItem(5002, "Delete");
        juce::Component::SafePointer<SongPanel> self(this);
        m.showMenuAsync(juce::PopupMenu::Options(), [self, t, i](int r) {
            if (! self || r == 0 || t >= (int) self->tr.size()) return;
            auto k = self->tr[(size_t) t];
            int sel = i;
            if (r >= 1000 && r < 3000) {
                const int at = r < 2000 ? i : i + 1;
                if (! insertAt(k, at, { (uint8_t) (r % 1000), 1, 0, 0 })) return;
                sel = at;
            } else if (r >= 3000 && r < 4000) k.it[i] = (uint8_t) (r - 3000);
            else if (r > 4000 && r <= 4016) k.rep[i] = (uint8_t) (r - 4000);
            else if (r == 5001) { if (! insertAt(k, i + 1, get(k, i))) return; sel = i + 1; }
            else if (r == 5002) { removeAt(k, i); sel = juce::jmin(i, count(k) - 1); }
            self->selT = t; self->selI = sel;
            self->tr[(size_t) t] = k;
            self->write(k);
        });
    }
    void laneMenu(int t)                // (a right click on a track's empty end: added at its end)
    {
        if (count(tr[(size_t) t]) >= 32) return;
        juce::PopupMenu m, add;
        patternMenu(add, 1000);
        m.addSubMenu("Add at the end", add);
        juce::Component::SafePointer<SongPanel> self(this);
        m.showMenuAsync(juce::PopupMenu::Options(), [self, t](int r) {
            if (! self || r < 1000 || t >= (int) self->tr.size()) return;
            auto k = self->tr[(size_t) t];
            const int n = count(k);
            if (! insertAt(k, n, { (uint8_t) (r - 1000), 1, 0, 0 })) return;
            self->selT = t; self->selI = n;
            self->tr[(size_t) t] = k;
            self->write(k);
        });
    }
    void popPattern(int t, int i, bool insert)
    {
        juce::PopupMenu m;
        for (int gq = 0; gq < 4; ++gq) {
            juce::PopupMenu sub;
            for (int p = gq * 16 + 1; p <= gq * 16 + 16; ++p) sub.addItem(p, "P" + juce::String(p));
            m.addSubMenu("P" + juce::String(gq * 16 + 1) + " - P" + juce::String(gq * 16 + 16), sub);
        }
        m.addSeparator();
        m.addItem(0xFE + 1000, "DROP");
        m.addItem(0xFD + 1000, "GAP (a hole to fill)");
        juce::Component::SafePointer<SongPanel> self(this);
        m.showMenuAsync(juce::PopupMenu::Options(), [self, t, i, insert](int r) {
            if (! self || r == 0 || t >= (int) self->tr.size()) return;
            auto k = self->tr[(size_t) t];
            const int v = r >= 1000 ? r - 1000 : r, n = count(k);
            if (insert) {
                if (n >= 32) return;
                k.it[n] = (uint8_t) v; k.rep[n] = 1; k.tb[n] = 0; k.tk[n] = 0;
                self->selT = t; self->selI = n;
            } else
                k.it[i] = (uint8_t) v;
            self->tr[(size_t) t] = k;
            self->write(k);
        });
    }
    void listMenu(const juce::StringArray& items, int current, std::function<void(int)> done)
    {
        juce::PopupMenu m;
        for (int i = 0; i < items.size(); ++i) m.addItem(1 + i, items[i], true, i == current);
        m.showMenuAsync(juce::PopupMenu::Options(), [done](int r) { if (r > 0) done(r - 1); });
    }
    void inspectorClick(int id)
    {
        if (selT >= (int) tr.size()) return;
        auto k = tr[(size_t) selT];
        const int n = count(k);
        if (selI < 0 || selI >= n) return;
        juce::Component::SafePointer<SongPanel> self(this);
        const int t = selT, i = selI;
        auto apply = [self, t](const lb_track_t& kk) { if (self) { self->tr[(size_t) t] = kk; self->write(kk); } };
        switch (id) {
        case 1: case 3: k.it[i] = (uint8_t) juce::jlimit(1, 64, (int) k.it[i] + (id == 3 ? 1 : -1)); apply(k); break;
        case 2: popPattern(t, i, false); break;
        case 4: case 5: k.rep[i] = (uint8_t) juce::jlimit(1, 16, (int) k.rep[i] + (id == 5 ? 1 : -1)); apply(k); break;
        case 6: {
            const auto all = ed.proc.breaks();
            juce::StringArray names { "THE BREAK PLAYING" };
            for (auto& b : all) names.add(b.name.isEmpty() ? "-" : b.name);   // (its place is its number, a break taken out too)
            listMenu(names, k.tb[i], [self, t, i, k](int c) mutable { if (! self) return; k.tb[i] = (uint8_t) c; self->tr[(size_t) t] = k; self->write(k); });
            break;
        }
        case 7: {
            juce::StringArray names { "THE KICK PLAYING" };
            for (int q = 1; q <= 20; ++q) names.add("KICK " + juce::String(q));
            listMenu(names, k.tk[i], [self, t, i, k](int c) mutable { if (! self) return; k.tk[i] = (uint8_t) c; self->tr[(size_t) t] = k; self->write(k); });
            break;
        }
        case 8: case 9: {                         // (moved a place earlier / later)
            const int j = id == 8 ? i - 1 : i + 1;
            if (j < 0 || j >= n) return;
            std::swap(k.it[i], k.it[j]); std::swap(k.rep[i], k.rep[j]); std::swap(k.tb[i], k.tb[j]); std::swap(k.tk[i], k.tk[j]);
            selI = j;
            apply(k);
            break;
        }
        case 10: {                                // (a copy after it)
            if (n >= 32) return;
            for (int q = n; q > i + 1; --q) { k.it[q] = k.it[q - 1]; k.rep[q] = k.rep[q - 1]; k.tb[q] = k.tb[q - 1]; k.tk[q] = k.tk[q - 1]; }
            k.it[i + 1] = k.it[i]; k.rep[i + 1] = k.rep[i]; k.tb[i + 1] = k.tb[i]; k.tk[i + 1] = k.tk[i];
            selI = i + 1;
            apply(k);
            break;
        }
        case 11: {                                // (out, the rest closing up)
            for (int q = i; q < 31; ++q) { k.it[q] = k.it[q + 1]; k.rep[q] = k.rep[q + 1]; k.tb[q] = k.tb[q + 1]; k.tk[q] = k.tk[q + 1]; }
            k.it[31] = 0;
            selI = juce::jmin(i, count(k) - 1);
            apply(k);
            break;
        }
        default: break;
        }
    }
    std::pair<int, int> at(juce::Point<float> p) const
    {
        for (int t = 0; t < (int) tr.size(); ++t)
            for (int i = 0; i < count(tr[(size_t) t]); ++i)
                if (block(t, i).contains(p)) return { t, i };
        return { -1, -1 };
    }
    void mouseMove(const juce::MouseEvent& e) override
    {
        int t;
        setMouseCursor(edgeAt(e.position, t) >= 0 ? juce::MouseCursor::LeftRightResizeCursor
                       : at(e.position).first >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
    }
    void mouseDown(const juce::MouseEvent& e) override
    {
        const auto p = e.position;
        for (auto& b : ib) if (b.first.contains(p)) { inspectorClick(b.second); return; }
        if (palBtn(0).contains(p)) { palGrp = (palGrp + 3) % 4; repaint(); return; }
        if (palBtn(2).contains(p) || palBtn(1).contains(p)) { palGrp = (palGrp + 1) % 4; repaint(); return; }
        for (int j = 3; j <= 20; ++j)
            if (palBtn(j).contains(p)) { palV = palValue(j); palAt = p; downX = p.x; downY = p.y; dropT = -1; repaint(); return; }
        if (tr.size() < 8) return;
        for (int t = 0; t < 8; ++t) {
            if (playBtn(t).contains(p)) { const bool on = tr[(size_t) t].on && tr[(size_t) t].cur == t; ed.proc.trackPlay(on ? 2 : 1, t); return; }
            if (endBtn(t).contains(p)) { auto k = tr[(size_t) t]; k.end = (k.end + 1) % 3; tr[(size_t) t] = k; write(k); return; }
            if (count(tr[(size_t) t]) < 32 && plus(t).contains(p)) { popPattern(t, 0, true); return; }
            if (lane(t).withWidth(HEAD).contains(p)) { ed.proc.trackPlay(3, t); selT = t; selI = -1; repaint(); return; }
        }
        const auto h = at(p);
        if (e.mods.isPopupMenu()) {
            if (h.first >= 0) { selT = h.first; selI = h.second; repaint(); blockMenu(h.first, h.second); }
            else if (laneAt(p.y) >= 0) laneMenu(laneAt(p.y));
            return;
        }
        int et;
        const int ei = edgeAt(p, et);
        if (ei >= 0) { resT = et; resI = ei; resPb = pxBar(); selT = et; selI = ei; repaint(); return; }
        if (h.first >= 0) { selT = h.first; selI = h.second; dragT = h.first; dragI = h.second; dragX = dragY = 0.0f; downX = p.x; downY = p.y; dropT = -1; repaint(); }
    }
    void mouseDrag(const juce::MouseEvent& e) override
    {
        const auto p = e.position;
        if (resI >= 0 && resT < (int) tr.size()) {   // stretched: whole loops of the pattern, 1 .. 16
            auto& k = tr[(size_t) resT];
            const float one = juce::jmax(1, k.patbars) * resPb;
            const float x0 = block(resT, resI).getX();
            k.rep[resI] = (uint8_t) juce::jlimit(1, 16, (int) std::lround((p.x - x0) / one));
            repaint();
            return;
        }
        if (palV >= 0) {
            palAt = p;
            dropT = laneAt(p.y);
            if (dropT >= 0) dropAt = placeAt(dropT, p.x);
            repaint();
            return;
        }
        if (dragI < 0) return;
        dragX = p.x - downX;
        dragY = p.y - downY;
        dropT = laneAt(p.y);
        if (dropT >= 0) dropAt = placeAt(dropT, p.x);
        repaint();
    }
    void mouseUp(const juce::MouseEvent& e) override
    {
        if (resI >= 0) {                 // the stretch written
            if (resT < (int) tr.size()) write(tr[(size_t) resT]);
            resI = resT = -1;
            repaint();
            return;
        }
        if (palV >= 0) {                 // a palette's pattern: where it was dropped, or (a click) after the block picked
            const bool moved = std::abs(e.position.x - downX) + std::abs(e.position.y - downY) > 6.0f;
            int t = moved ? dropT : (selT >= 0 && selT < (int) tr.size() ? selT : 0), at = moved ? dropAt : -1;
            if (t >= 0 && t < (int) tr.size()) {
                auto k = tr[(size_t) t];
                if (! moved) at = selI >= 0 && selT == t && selI < count(k) ? selI + 1 : count(k);
                if (insertAt(k, at, { (uint8_t) palV, 1, 0, 0 })) { selT = t; selI = at; tr[(size_t) t] = k; write(k); }
            }
            palV = -1;
            dropT = -1;
            repaint();
            return;
        }
        if (dragI >= 0 && std::abs(dragX) + std::abs(dragY) > 6.0f && dragT < (int) tr.size() && dropT >= 0) {
            const bool copy = e.mods.isCtrlDown() || e.mods.isAltDown() || e.mods.isCommandDown();
            auto src = tr[(size_t) dragT];
            const Item a = get(src, dragI);
            if (dropT == dragT) {        // in its own track: moved (or copied) to its place
                int to = dropAt;
                if (! copy) { removeAt(src, dragI); if (to > dragI) to--; }
                if (insertAt(src, to, a)) { selT = dragT; selI = to; tr[(size_t) dragT] = src; write(src); }
            } else {                     // onto another track: there, and (not a copy) out of its own
                auto dst = tr[(size_t) dropT];
                if (insertAt(dst, dropAt, a)) {
                    tr[(size_t) dropT] = dst;
                    write(dst);
                    if (! copy) { removeAt(src, dragI); tr[(size_t) dragT] = src; write(src); }
                    selT = dropT; selI = dropAt;
                }
            }
        }
        dragI = dragT = dropT = -1;
        dragX = dragY = 0.0f;
        repaint();
    }
    void mouseDoubleClick(const juce::MouseEvent& e) override
    {
        const auto h = at(e.position);
        if (h.first >= 0) popPattern(h.first, h.second, false);
    }
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override   // (a block's loops)
    {
        const auto h = at(e.position);
        if (h.first < 0 || w.deltaY == 0.0f) return;
        auto k = tr[(size_t) h.first];
        if (k.it[h.second] == 0xFE || k.it[h.second] == 0xFD) return;
        k.rep[h.second] = (uint8_t) juce::jlimit(1, 16, (int) k.rep[h.second] + (w.deltaY > 0 ? 1 : -1));
        tr[(size_t) h.first] = k;
        selT = h.first; selI = h.second;
        write(k);
    }
};

// ------------------------------------------------------------------------- the FM-1's screen: a window aside ---
// (FLEXOR: "garder l'aperçu dans un coin et régler sa taille, mais qu'il ne soit pas quelque chose que je dois
// constamment regarder"): floating, moved by its bar, sized by its corner, kept where it was left
struct Machine : Part
{
    explicit Machine(LBE& e) : Part(e), corner(this, &limits)
    {
        limits.setSizeLimits(140, 162, 600, 622);
        limits.setFixedAspectRatio(240.0 / 262.0);
        addAndMakeVisible(corner);
    }
    juce::Image screen { juce::Image::RGB, 240, 240, true };
    uint32_t serial = 0;
    std::vector<uint16_t> px = std::vector<uint16_t>(240 * 240);
    juce::ComponentBoundsConstrainer limits;
    juce::ResizableCornerComponent corner;
    juce::ComponentDragger dragger;
    void update()
    {
        if (! ed.proc.screenIfNew(serial, px.data())) return;
        juce::Image::BitmapData bd(screen, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < 240; ++y)
            for (int x = 0; x < 240; ++x) {
                const uint16_t v = px[(size_t) (y * 240 + x)];
                bd.setPixelColour(x, y, juce::Colour((uint8_t) ((v >> 11) << 3), (uint8_t) (((v >> 5) & 63) << 2), (uint8_t) ((v & 31) << 3)));
            }
        repaint();
    }
    void resized() override { corner.setBounds(getWidth() - 14, getHeight() - 14, 14, 14); }
    void paint(juce::Graphics& g) override
    {
        const auto& sk = s();
        g.setColour(sk.bg);
        g.fillRect(getLocalBounds());
        g.setColour(sk.line);
        g.drawRect(getLocalBounds(), 1);
        g.setColour(sk.panel2);
        g.fillRect(1, 1, getWidth() - 2, 20);
        g.setColour(sk.dim);
        g.setFont(ui::label(11.0f));
        g.drawText("FM-1 PREVIEW", 6, 1, getWidth() - 30, 20, juce::Justification::centredLeft);
        g.drawText("x", getWidth() - 20, 1, 16, 20, juce::Justification::centred);
        g.drawRect(getWidth() - 39, 6, 11, 9, 1);   // (its own window)
        g.fillRect(getWidth() - 39, 6, 11, 3);
        auto r = getLocalBounds().toFloat().withTrimmedTop(22.0f).reduced(1.0f);
        g.setImageResamplingQuality(juce::Graphics::lowResamplingQuality);
        g.drawImage(screen, r, juce::RectanglePlacement::centred);
    }
    void mouseDown(const juce::MouseEvent& e) override
    {
        if (e.y < 22 && e.x > getWidth() - 22) { ed.toggleMachine(); return; }
        if (e.y < 22 && e.x > getWidth() - 44) { ed.machineSeparate(true); return; }
        dragger.startDraggingComponent(this, e);
    }
    void mouseDrag(const juce::MouseEvent& e) override
    {
        dragger.dragComponent(this, e, nullptr);
        if (auto* p = getParentComponent())
            setTopLeftPosition(juce::jlimit(0, p->getWidth() - getWidth(), getX()), juce::jlimit(0, p->getHeight() - getHeight(), getY()));
    }
    void mouseUp(const juce::MouseEvent&) override { keep(); }
    void keep() { ui::settings().getUserSettings()->setValue("machineBox", getBounds().toString()); }
    void moved() override {}
    void parentSizeChanged() override {}
};

// ---------------------------------------------------------------------------------------------------- pads ---
// the 11 black keys, REC (it records, or with REC MODE BLACK KEYS a second SEL: firmware 0.9.93) and the 16 slices: folded to a strip under the menus (the menus' room), or open, big
struct Pads : Part
{
    explicit Pads(LBE& e) : Part(e) {}
    int held = -1;
    bool compact() const { return ! ed.padsOpen; }
    // (the FM-1 as the controller: the keys its hands hold now, lit too; plat.h's PLAT_WHITE_KEYS / PLAT_BLACK_KEYS)
    bool fm1White(int i) const { static const int W[16] = { 0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26 }; return (ed.proc.fm1Keys() >> W[i] & 1u) != 0; }
    bool fm1Black(int i) const
    {
        static const int B[11] = { 1, 3, 5, 8, 10, 13, 15, 17, 20, 22, 25 };
        return i < 11 ? (ed.proc.fm1Keys() >> B[i] & 1u) != 0 : (ed.proc.fm1Buttons() >> LB_REC & 1u) != 0;
    }
    juce::Rectangle<float> fold() const { return compact() ? juce::Rectangle<float>(6, 8, 92, 32) : juce::Rectangle<float>((float) getWidth() - 110.0f, 4, 96, 18); }
    juce::Rectangle<float> white(int i) const
    {
        if (compact()) { const float x0 = 108.0f + 12 * 50.0f + 14.0f, w = ((float) getWidth() - x0 - 8.0f) / 16.0f; return { x0 + i * w, 9.0f, w - 4.0f, 30.0f }; }
        const float w = ((float) getWidth() - 40.0f) / 16.0f; return { 20.0f + i * w, 108.0f, w - 6.0f, 70.0f };
    }
    juce::Rectangle<float> black(int i) const
    {
        if (compact()) return { 108.0f + i * 50.0f, 9.0f, 46.0f, 30.0f };
        const float w = ((float) getWidth() - 40.0f) / 12.0f; return { 20.0f + i * w, 24.0f, w - 6.0f, 64.0f };
    }
    void paint(juce::Graphics& g) override
    {
        const auto& sk = s();
        auto& km = KeyMap::get();
        if (compact()) {
            g.setColour(sk.bg.brighter(0.025f));
            g.fillRoundedRectangle(getLocalBounds().toFloat(), 6.0f);
            g.setColour(sk.line.withAlpha(0.7f));
            g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(0.5f), 6.0f, 1.0f);
            g.setColour(sk.dim);
            g.setFont(ui::labelBold(9.0f).withExtraKerningFactor(0.14f));
            g.drawText(juce::CharPointer_UTF8("PADS  \xe2\x96\xb4"), fold(), juce::Justification::centred);
            for (int i = 0; i < 12; ++i) {
                auto r = black(i);
                const bool on = ed.m.padon[i] || held == 100 + i || fm1Black(i);
                g.setColour(on ? sk.accent : sk.panel2);
                g.fillRoundedRectangle(r, 2.0f);
                g.setColour(on ? sk.bg : sk.ink.withAlpha(0.8f));
                ui::fitText(g, ed.m.pad[i], r.reduced(3, 0), ui::labelBold(9.5f));
            }
            for (int i = 0; i < 16; ++i) {
                auto r = white(i);
                const bool on = ed.m.key == i || held == i || (ed.m.slice == i && ed.m.playing) || fm1White(i);
                g.setColour(on ? sk.hot : sk.panel2.brighter(0.03f));
                g.fillRoundedRectangle(r, 2.0f);
                g.setColour(on ? sk.bg : sk.dim);
                g.setFont(ui::labelBold(9.5f));
                g.drawText(juce::String(i + 1), r, juce::Justification::centred);
            }
            return;
        }
        ui::panel(g, getLocalBounds().toFloat().reduced(1.0f), "PADS  /  KEYS");
        g.setColour(sk.dim);
        g.setFont(ui::labelBold(8.5f));
        g.drawText(juce::CharPointer_UTF8("FOLD  \xe2\x96\xbe"), fold(), juce::Justification::centredRight);
        for (int i = 0; i < 12; ++i) {
            auto r = black(i);
            const bool on = ed.m.padon[i] || held == 100 + i || fm1Black(i);
            g.setColour(on ? sk.accent : sk.panel2);
            g.fillRect(r);
            g.setColour(on ? sk.hot : sk.line);
            g.drawRect(r, 1.0f);
            g.setColour(on ? sk.bg : sk.ink);
            ui::fitText(g, ed.m.pad[i], r.withHeight(34).reduced(4, 0), ui::labelBold(16.0f));
            g.setColour(on ? sk.bg.withAlpha(0.8f) : sk.dim);
            ui::fitText(g, ed.m.padlong[i], r.withTrimmedTop(32).withHeight(14).reduced(4, 0), ui::label(10.0f));
            const auto k = i < 11 ? km.labelOf(KeyAction::Black, i) : km.labelOf(KeyAction::Button, LB_REC);
            g.setFont(ui::value(18.0f));
            g.drawText(k, r.withTrimmedTop(46).reduced(5, 0), juce::Justification::centredRight);
        }
        for (int i = 0; i < 16; ++i) {
            auto r = white(i);
            const bool on = ed.m.key == i || held == i || (ed.m.slice == i && ed.m.playing) || fm1White(i);
            g.setColour(on ? sk.hot : sk.panel2.brighter(0.05f));
            g.fillRect(r);
            g.setColour(on ? sk.hot : sk.line.brighter(0.2f));
            g.drawRect(r, 1.0f);
            g.setColour(on ? sk.bg : sk.ink);
            g.setFont(ui::value(34.0f));
            g.drawText(juce::String(i + 1), r.reduced(6, 2), juce::Justification::topLeft);
            g.setColour(on ? sk.bg : sk.dim);
            g.setFont(ui::value(18.0f));
            g.drawText(km.labelOf(KeyAction::White, i), r.reduced(6, 4), juce::Justification::bottomRight);
        }
    }
    int hit(juce::Point<float> p) const
    {
        if (fold().contains(p)) return 999;
        for (int i = 0; i < 12; ++i) if (black(i).contains(p)) return 100 + i;
        for (int i = 0; i < 16; ++i) if (white(i).contains(p)) return i;
        return -1;
    }
    void press(int h, bool d)
    {
        if (h < 0 || h == 999) return;
        if (h >= 100) { if (h == 111) ed.hold(LB_REC, d); else ed.key(true, h - 100, d); }
        else ed.key(false, h, d);
    }
    // (FLEXOR: "gérer les paramètres des touches du clavier en faisant un clic gauche dessus"): a left click shows the
    // key's settings (KeyPanel), a right click plays it while held
    void mouseDown(const juce::MouseEvent& e) override
    {
        const int h = hit(e.position);
        if (h == 999) { ed.togglePads(); return; }
        if (h < 0) return;
        if (! e.mods.isPopupMenu()) { ed.selectKey(h >= 100 ? 1 : 0, h >= 100 ? h - 100 : h); repaint(); return; }
        held = h;
        press(held, true);
        repaint();
    }
    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (held < 0) return;
        const int h = hit(e.position);
        if (h != held && h != 999) { press(held, false); held = h; press(held, true); repaint(); }
    }
    void mouseUp(const juce::MouseEvent&) override { if (held >= 0) press(held, false); held = -1; repaint(); }
};

// --------------------------------------------------------------------------------- the FM-1's knobs, named ---
// (FLEXOR: "en mode controleur avoir une bonne indication de quel KNOB affecte quel paramètre"): while the FM-1 plays the
// VST, K1-K4 as its screen's foot names them (SEL's while SEL is held or locked; a key held: its own), each value and
// gauge, the one just turned lit
struct KnobBar : Part
{
    // (4 Dec 2026, FLEXOR: "la même logique de menu contextuel qui s'affiche et qui se surligne sur les 4 effets de knobs
    // ... si je n'ai pas l'aperçu de la FM1 sur la VST, je puisse faire des choses quand même"): always there, the four
    // knobs as the FM-1's foot draws them (lbcore's capture): the page's, or SEL's (amber), REC's (red), a key held's
    // (white), framed as on the FM-1; on the left the context, SEL / REC locked, and the screen's last message.
    // Dragged up / down: the knob turned (a detent every 8 px), as on the FM-1
    explicit KnobBar(LBE& e) : Part(e) {}
    juce::String last[4];
    double lit[4] {};
    uint32_t sayN = 0;
    double sayAt = 0.0;
    int drag = -1;
    float dragAcc = 0.0f;
    static juce::Colour ctxCol(int c, const ui::Skin& sk)
    {
        return c == 2 ? juce::Colour(0xfff0a63a) : c == 3 ? juce::Colour(0xffe0473c) : c == 1 ? sk.ink : sk.line;
    }
    void update()
    {
        const double now = juce::Time::getMillisecondCounterHiRes();
        bool any = false;
        for (int k = 0; k < 4; ++k) {
            const juce::String v = juce::String(ed.m.kname[k]) + "|" + juce::String(ed.m.kval[k]) + "|" + juce::String(ed.m.kctx[k]);
            if (v != last[k]) { if (last[k].isNotEmpty() && juce::String(ed.m.kname[k]) == last[k].upToFirstOccurrenceOf("|", false, false)) lit[k] = now; last[k] = v; any = true; }
            if (now - lit[k] < 900.0) any = true;
        }
        if (ed.m.say_n != sayN) { sayN = ed.m.say_n; sayAt = now; any = true; }
        if (now - sayAt < 4500.0) any = true;
        if (any) repaint();
    }
    juce::Rectangle<float> cardAt(int k) const
    {
        const float x0 = 236.0f, w = ((float) getWidth() - x0 - 8.0f) / 4.0f;
        return { x0 + k * w, 4.0f, w - 8.0f, (float) getHeight() - 8.0f };
    }
    void paint(juce::Graphics& g) override
    {
        const auto& sk = s();
        const double now = juce::Time::getMillisecondCounterHiRes();
        auto r = getLocalBounds().toFloat();
        g.setColour(sk.panel.withAlpha(0.97f));
        g.fillRoundedRectangle(r, 5.0f);
        g.setColour(sk.line);
        g.drawRoundedRectangle(r.reduced(0.5f), 5.0f, 1.0f);
        int ctx = 0;
        for (int k = 0; k < 4; ++k) ctx = juce::jmax(ctx, ed.m.kctx[k]);
        const juce::String cname = ctx == 2 ? "SEL +" : ctx == 3 ? "REC +" : ctx == 1 ? "KEY HELD" : "THE PAGE";
        g.setColour(ctx ? ctxCol(ctx, sk) : sk.dim);
        g.setFont(ui::labelBold(15.0f).withExtraKerningFactor(0.06f));
        g.drawText("K1-K4  " + cname, juce::Rectangle<float>(12.0f, 6.0f, 216.0f, 18.0f), juce::Justification::centredLeft);
        juce::String lk;                         // (SEL and REC locked, as their LEDs blink on the FM-1)
        if (ed.m.locks & 1) lk << "SEL LOCKED  ";
        if (ed.m.locks & 4) lk << "REC LOCKED";
        else if (ed.m.locks & 2) lk << "REC HELD";
        const float sayA = (float) juce::jlimit(0.0, 1.0, (4500.0 - (now - sayAt)) / 1500.0);
        const juce::String say = (juce::String(ed.m.say[0]) + "  " + juce::String(ed.m.say[1])).trim();
        if (say.isNotEmpty() && sayA > 0.0f) {
            g.setColour(sk.ink.withAlpha(sayA));
            ui::fitText(g, say, juce::Rectangle<float>(12.0f, 26.0f, 216.0f, r.getHeight() - 30.0f), ui::value(16.0f), juce::Justification::topLeft);
        } else if (lk.isNotEmpty()) {
            g.setColour(juce::Colour(0xfff0a63a));
            ui::fitText(g, lk, juce::Rectangle<float>(12.0f, 26.0f, 216.0f, r.getHeight() - 30.0f), ui::label(13.0f), juce::Justification::topLeft);
        }
        for (int k = 0; k < 4; ++k) {
            const auto c = cardAt(k);
            const int cx = ed.m.kctx[k];
            const juce::Colour cc = ctxCol(cx, sk);
            const float glow = (float) juce::jlimit(0.0, 1.0, 1.0 - (now - lit[k]) / 900.0);
            g.setColour(sk.bg.brighter(0.03f).interpolatedWith(sk.hot, glow * (ed.proc.controller() ? 0.38f : 0.2f)));
            g.fillRoundedRectangle(c, 3.0f);
            auto band = c.withHeight(17.0f);         // the name in a band on top, the context's colour (the FM-1's cards)
            g.setColour(cx ? cc : sk.panel2);
            g.fillRect(band);
            g.setColour(cx ? cc : (glow > 0.0f ? sk.hot : sk.line));
            g.drawRoundedRectangle(c, 3.0f, cx ? 2.0f : glow > 0.0f ? 1.0f + 2.0f * glow : 1.0f);
            const juce::String nm(ed.m.kname[k]);
            g.setColour(cx ? juce::Colours::black : sk.dim);
            ui::fitText(g, "K" + juce::String(k + 1) + "  " + (nm.isEmpty() ? juce::String("-") : nm), band.reduced(6.0f, 0.0f), ui::labelBold(12.0f), juce::Justification::centred);
            g.setColour(sk.ink);
            ui::fitText(g, juce::String(ed.m.kval[k]), c.withTrimmedTop(17.0f).withTrimmedBottom(8.0f).reduced(6.0f, 0.0f), ui::value(20.0f), juce::Justification::centred);
            const float nv = ed.m.knorm[k];
            if (nv >= 0.0f) {                        // its gauge (the DJ filters' from the middle)
                const float gx = c.getX() + 10.0f, gw = c.getWidth() - 20.0f, gy = c.getBottom() - 6.0f;
                g.setColour(sk.line);
                g.fillRect(gx, gy, gw, 2.0f);
                g.setColour(cx ? cc : (glow > 0.0f ? sk.hot : sk.accent));
                const float v = juce::jlimit(0.0f, 1.0f, nv);
                if (ed.m.kbip[k]) g.fillRect(gx + gw * juce::jmin(v, 0.5f), gy, gw * std::abs(v - 0.5f), 2.0f);
                else g.fillRect(gx, gy, gw * v, 2.0f);
            }
        }
    }
    int cardOf(juce::Point<float> p) const { for (int k = 0; k < 4; ++k) if (cardAt(k).contains(p)) return k; return -1; }
    void mouseDown(const juce::MouseEvent& e) override { drag = cardOf(e.position); dragAcc = 0.0f; }
    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (drag < 0) return;
        const float d = -(float) e.getDistanceFromDragStartY() - dragAcc;
        const int n = (int) (d / 8.0f);
        if (n != 0) { ed.turn(LB_K1 + drag, n); dragAcc += (float) n * 8.0f; }
    }
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        const int k = cardOf(e.position);
        if (k >= 0 && w.deltaY != 0.0f) ed.turn(LB_K1 + k, w.deltaY > 0.0f ? 1 : -1);
    }
    void mouseUp(const juce::MouseEvent&) override { drag = -1; }
};

// (4 Dec 2026, FLEXOR's choice on the overhaul page: a page with no view of its own shows the FM-1's screen of that
// page, big, beside its cards: whatever the firmware draws there is in the VST at once)
struct FirmScreen : Part
{
    explicit FirmScreen(LBE& e) : Part(e) {}
    juce::Image screen { juce::Image::RGB, 240, 240, true };
    uint32_t serial = 0;
    std::vector<uint16_t> px = std::vector<uint16_t>(240 * 240);
    void update()
    {
        if (! ed.proc.screenIfNew(serial, px.data())) return;
        juce::Image::BitmapData bd(screen, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < 240; ++y)
            for (int x = 0; x < 240; ++x) {
                const uint16_t v = px[(size_t) (y * 240 + x)];
                bd.setPixelColour(x, y, juce::Colour((uint8_t) ((v >> 11) << 3), (uint8_t) (((v >> 5) & 63) << 2), (uint8_t) ((v & 31) << 3)));
            }
        repaint();
    }
    void paint(juce::Graphics& g) override
    {
        const auto& sk = s();
        auto r = getLocalBounds().toFloat();
        g.setColour(sk.panel);
        g.fillRoundedRectangle(r, 5.0f);
        g.setColour(sk.line);
        g.drawRoundedRectangle(r.reduced(0.5f), 5.0f, 1.0f);
        g.setColour(sk.dim);
        g.setFont(ui::labelBold(11.0f).withExtraKerningFactor(0.12f));
        g.drawText("THE FM-1'S SCREEN ON THIS PAGE", r.withHeight(22.0f).reduced(10.0f, 0.0f), juce::Justification::centredLeft);
        auto img = r.withTrimmedTop(24.0f).reduced(8.0f);
        const float side = juce::jmin(img.getWidth(), img.getHeight());
        img = img.withSizeKeepingCentre(side, side);
        g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
        g.drawImage(screen, img, juce::RectanglePlacement::centred);
    }
};

// (4 Dec 2026, FLEXOR: "un séquenceur de break bien visuel qui fonctionne de la même façon que le séquenceur"): HOME ›
// BRK SEQ as a grid, every step of every lane at once (the FM-1 shows a bar at a time): K S H L in the FM-1's drum
// colours, the FX row's effects as its letters; a click a step on / off (the FX row: the effect picked), the wheel on a
// lane's name its LENGTH, < > the pattern (its PRESETS: BP1-BP16 then the presets and schemes), the FX row's effects
// below; MIX's settings are the cards under it
struct BseqPanel : Part
{
    explicit BseqPanel(LBE& e) : Part(e) {}
    lb_bseq_t q {};
    uint32_t serial = 0;
    static juce::Colour laneCol(int l)
    {
        static const juce::uint32 C[5] = { 0xffe0473c, 0xfff0a63a, 0xff5fc25a, 0xff3fbf9a, 0xffa36cf0 };
        return juce::Colour(C[juce::jlimit(0, 4, l)]);
    }
    juce::Rectangle<float> gridArea() const { return getLocalBounds().toFloat().withTrimmedTop(40.0f).withTrimmedBottom(44.0f).reduced(10.0f, 4.0f); }
    juce::Rectangle<float> cell(int l, int st) const
    {
        const auto g = gridArea().withTrimmedLeft(70.0f);
        const float rh = g.getHeight() / 5.0f, n = (float) juce::jmax(1, q.n[l]);
        const float w = g.getWidth() / n;
        return { g.getX() + st * w + 1.0f, g.getY() + l * rh + 2.0f, w - 2.0f, rh - 4.0f };
    }
    void paint(juce::Graphics& g) override
    {
        const auto& sk = s();
        auto r = getLocalBounds().toFloat();
        g.setColour(sk.panel);
        g.fillRoundedRectangle(r, 5.0f);
        g.setColour(sk.line);
        g.drawRoundedRectangle(r.reduced(0.5f), 5.0f, 1.0f);
        // the head: the pattern, < >, on / off, the next one
        g.setFont(ui::labelBold(22.0f));
        g.setColour(q.off ? sk.dim : sk.ink);
        g.drawText("BRK SEQ  " + juce::String(q.name), juce::Rectangle<float>(14.0f, 6.0f, 360.0f, 30.0f), juce::Justification::centredLeft);
        ui::button(g, prevR(), "<", false);
        ui::button(g, nextR(), ">", false);
        ui::button(g, onR(), q.off ? "OFF" : "ON", ! q.off);
        if (q.mix[3][1][0]) {
            g.setColour(juce::Colour(0xfff0a63a));
            g.setFont(ui::label(14.0f));
            g.drawText("NEXT " + juce::String(q.mix[3][1]), juce::Rectangle<float>(onR().getRight() + 12.0f, 6.0f, 220.0f, 30.0f), juce::Justification::centredLeft);
        }
        static const char* LN[5] = { "KICK", "SNARE", "HAT", "LOOP", "FX" };
        const auto ga = gridArea();
        for (int l = 0; l < 5; ++l) {
            const float rh = ga.getHeight() / 5.0f;
            juce::Rectangle<float> lab(ga.getX(), ga.getY() + l * rh + 2.0f, 64.0f, rh - 4.0f);
            if (q.row < 20 && q.row / 4 == l) {   // (4 Dec 2026, FLEXOR: the lane ALGORITHM is on, outlined, as on the FM-1)
                const juce::Rectangle<float> band(ga.getX() - 6.0f, lab.getY() - 2.0f, ga.getWidth() + 12.0f, lab.getHeight() + 4.0f);
                g.setColour(juce::Colours::white.withAlpha(0.07f));
                g.fillRoundedRectangle(band, 4.0f);
                g.setColour(juce::Colours::white);
                g.drawRoundedRectangle(band, 4.0f, 2.0f);
            }
            g.setColour(laneCol(l));
            g.fillRoundedRectangle(lab, 3.0f);
            g.setColour(juce::Colours::black);
            g.setFont(ui::labelBold(14.0f));
            g.drawText(LN[l], lab.withTrimmedBottom(lab.getHeight() * 0.45f), juce::Justification::centred);
            g.setFont(ui::value(13.0f));
            g.drawText(juce::String(q.n[l]), lab.withTrimmedTop(lab.getHeight() * 0.5f), juce::Justification::centred);
            for (int st = 0; st < q.n[l] && st < 64; ++st) {
                const auto c = cell(l, st);
                const bool on = q.st[l][st] != 0, head = q.head[l] == st;
                g.setColour(on ? laneCol(l).withAlpha(q.off ? 0.45f : 1.0f) : sk.line.withAlpha(st / 4 % 2 ? 0.45f : 0.8f));
                g.fillRect(c);
                if (l == 4 && on) {
                    g.setColour(juce::Colours::black);
                    g.setFont(ui::labelBold(juce::jmin(16.0f, c.getWidth())));
                    g.drawText(juce::String::fromUTF8(q.mark[st], 1), c, juce::Justification::centred);
                }
                if (st % 16 == 0 && st) { g.setColour(sk.ink.withAlpha(0.6f)); g.fillRect(c.getX() - 2.0f, c.getY(), 1.5f, c.getHeight()); }
                if (head) { g.setColour(juce::Colours::white); g.drawRect(c.expanded(1.0f), 2.0f); }
            }
        }
        // the FX row's effects (what a click on it puts)
        const auto fr = r.withTop(r.getBottom() - 40.0f).reduced(10.0f, 6.0f);
        const float w = fr.getWidth() / (float) juce::jmax(1, q.fxn);
        for (int i = 0; i < q.fxn && i < 24; ++i) {
            const juce::Rectangle<float> c(fr.getX() + i * w, fr.getY(), w - 3.0f, fr.getHeight());
            ui::button(g, c, juce::String(q.fxname[i]).replace("ROLL ", "R "), i == q.fxsel, false, 11.0f);
        }
    }
    juce::Rectangle<float> prevR() const { return { 380.0f, 8.0f, 30.0f, 26.0f }; }
    juce::Rectangle<float> nextR() const { return { 414.0f, 8.0f, 30.0f, 26.0f }; }
    juce::Rectangle<float> onR() const { return { 452.0f, 8.0f, 54.0f, 26.0f }; }
    void mouseDown(const juce::MouseEvent& e) override
    {
        const auto p = e.position;
        if (prevR().contains(p)) { ed.proc.bseqEdit(2, -1, 0); return; }
        if (nextR().contains(p)) { ed.proc.bseqEdit(2, 1, 0); return; }
        if (onR().contains(p)) { ed.proc.bseqEdit(5, 0, 0); return; }
        const auto r = getLocalBounds().toFloat();
        const auto fr = r.withTop(r.getBottom() - 40.0f).reduced(10.0f, 6.0f);
        if (fr.contains(p) && q.fxn > 0) { ed.proc.bseqEdit(3, (int) ((p.x - fr.getX()) / (fr.getWidth() / q.fxn)), 0); q.fxsel = (int) ((p.x - fr.getX()) / (fr.getWidth() / q.fxn)); repaint(); return; }
        for (int l = 0; l < 5; ++l)
            for (int st = 0; st < q.n[l] && st < 64; ++st)
                if (cell(l, st).expanded(1.0f).contains(p)) { ed.proc.bseqEdit(1, l, st); q.st[l][st] ^= 1; repaint(); return; }
    }
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        const auto ga = gridArea();
        if (e.position.x < ga.getX() + 66.0f && ga.contains(e.position) && w.deltaY != 0.0f) {
            const int l = juce::jlimit(0, 4, (int) ((e.position.y - ga.getY()) / (ga.getHeight() / 5.0f)));
            ed.proc.bseqEdit(4, l, w.deltaY > 0.0f ? 1 : -1);
        }
    }
};


// (4 Dec 2026, FLEXOR: "les vues de chaos, shred, etc."): the pages' own views (lb_view), each drawn for the PC and
// edited through the page's own code. 1 the black keys: the three layers' keys, the key picked, every function by
// family (the FM-1's grid) to click; 2 ARP: the sixteen effects as pads (held while pressed); 3 MOTION: the motion
// playing's four lanes, 64 steps each; 4 CHAOS / CHAOS+ / SHRED: the break's slices and their roles, the loop's steps
// as written and as the chaos plays them
struct ViewPanel : Part
{
    explicit ViewPanel(LBE& e) : Part(e) {}
    lb_view_t v {};
    uint32_t serial = 0;
    int kind = 0, layer = -1, arpDown = -1, hover = -1;
    // (4 Dec 2026, FLEXOR: "prendre ... les kicks, les snares ... dans les carrés de couleurs et les glisser directement
    // pour faire ma mesure"): STEP's drag and drop: a slice, REST or LOOP taken from below and let go on a step writes it
    // there; a step dragged onto another copies it there. A click without dragging as before
    int dragCode = -9, dragFrom = -1, dragOver = -1;
    bool dragging = false;
    juce::Point<float> dragAt;
    int cellAt(juce::Point<float> p) const { for (int k = 0; k < v.stp_n; ++k) if (stCell(k).expanded(1.5f).contains(p)) return k; return -1; }
    int codeOfStep(int k) const { const int x = v.stp_v[k]; return x >= 2 ? x - 2 : x == 1 ? -2 : -1; }
    juce::String codeName(int c) const { return c >= 0 ? juce::String(c + 1) : c == -1 ? juce::String("REST") : juce::String("LOOP"); }
    juce::Colour codeCol(int c) const { return c >= 0 && c < 64 ? roleCol(v.role[c]) : s().bg.brighter(0.15f); }
    static juce::Colour rgb(uint32_t c) { return juce::Colour(0xff000000u | c); }
    static juce::Colour roleCol(int roles)
    {
        static const juce::uint32 C[4] = { 0xffff5848, 0xffffb438, 0xff50ccec, 0xffb87cff };
        for (int i = 0; i < 4; ++i) if (roles >> i & 1) return juce::Colour(C[i]);
        return juce::Colour(0xff6a6a72);
    }
    int lay() const { return layer >= 0 ? layer : v.bk_layer; }
    // ---- black keys
    int rows() const { return juce::jlimit(3, 4, v.bk_rows); }   // (FLEXOR's own has the CUSTOM BLACK's fourth, SEL + REC)
    float rowH() const { return rows() > 3 ? 36.0f : 40.0f; }
    juce::Rectangle<float> keyR(int row, int j) const
    {
        const float x0 = 120.0f, w = ((float) getWidth() - x0 - 14.0f) / 13.0f;
        return { x0 + j * w + 1.0f, 46.0f + row * rowH(), w - 4.0f, rowH() - 6.0f };
    }
    juce::Rectangle<float> gridR(int c) const
    {
        const float top = 46.0f + rows() * rowH() + 46.0f, w = ((float) getWidth() - 124.0f) / 10.0f;
        const float h = juce::jmax(30.0f, ((float) getHeight() - top - 10.0f) / 5.0f);
        return { 110.0f + (c % 10) * w + 1.0f, top + (c / 10) * h + 1.0f, w - 4.0f, h - 5.0f };
    }
    int famOf(int c) const { return c / 10; }
    int cellOf(int f, bool own) const
    {
        for (int c = 0; c < 50; ++c) if (own ? v.grid[c] == -2 : v.grid[c] == f) return c;
        return -1;
    }
    juce::Rectangle<float> btn(int i) const { return { (float) getWidth() - 260.0f + i * 64.0f, 8.0f, 58.0f, 28.0f }; }
    void paintKeys(juce::Graphics& g)
    {
        const auto& sk = s();
        static const char* LN[4] = { "ALONE", "WITH SEL", "WITH REC", "SEL + REC" };
        const int L = lay(), sel = v.bk_sel;
        g.setFont(ui::labelBold(22.0f));
        g.setColour(sk.ink);
        g.drawText("BLACK KEYS", juce::Rectangle<float>(14.0f, 6.0f, 300.0f, 32.0f), juce::Justification::centredLeft);
        g.setColour(v.bk_preset == 2 ? sk.hot : sk.dim);
        g.setFont(ui::label(15.0f));
        g.drawText(juce::String(v.bk_presetname), juce::Rectangle<float>(300.0f, 6.0f, 240.0f, 32.0f), juce::Justification::centredLeft);
        ui::button(g, btn(0), "<", false);
        ui::button(g, btn(1), ">", false);
        for (int row = 0; row < rows(); ++row) {
            const bool rowOn = row == L;
            juce::Rectangle<float> lab(14.0f, keyR(row, 0).getY(), 100.0f, rowH() - 6.0f);
            g.setColour(rowOn ? sk.hot : sk.dim);
            g.setFont(ui::labelBold(14.0f));
            g.drawText(LN[row], lab, juce::Justification::centredLeft);
            if (row == 2 && ! v.bk_recmode) { g.setColour(sk.dim.withAlpha(0.5f)); g.setFont(ui::label(11.0f)); g.drawText("REC MODE: CLASSIC", lab.translated(0, 14.0f), juce::Justification::centredLeft); }
            for (int j = 0; j < 13; ++j) {
                if (row == 0 && j >= 11) continue;
                const int jj = row == 0 ? j : (j < 2 ? 11 + j : j - 2);   // (SEL / REC: OCT- OCT+ first, as the FM-1)
                const auto r = keyR(row, row == 0 ? j + 2 : j);
                const int f = v.bk_fn[row][jj];
                const bool pick = rowOn && jj == sel, lit = row == 0 && jj < 11 && v.bk_lit[jj];
                const int c = f >= 0 ? cellOf(f, false) : (row ? cellOf(0, true) : -1);
                g.setColour(pick ? sk.hot : lit ? sk.accent.withAlpha(0.55f) : sk.bg.brighter(0.04f));
                g.fillRoundedRectangle(r, 4.0f);
                if (c >= 0 && ! pick) { g.setColour(rgb(v.famcol[famOf(c)])); g.fillRect(r.withTop(r.getBottom() - 3.0f)); }
                g.setColour(rowOn ? sk.line.brighter(0.3f) : sk.line);
                g.drawRoundedRectangle(r, 4.0f, 1.0f);
                g.setColour(pick ? juce::Colours::black : sk.dim);
                g.setFont(ui::label(rows() > 3 ? 9.0f : 10.0f));
                g.drawText(jj >= 11 ? (jj == 11 ? "OCT-" : "OCT+") : juce::String(jj + 1), r.withHeight(rows() > 3 ? 11.0f : 14.0f), juce::Justification::centred);
                g.setColour(pick ? juce::Colours::black : f >= 0 ? sk.ink : sk.dim);
                g.setFont(ui::labelBold(rows() > 3 ? 14.0f : 15.0f));
                g.drawText(f >= 0 && f < v.nf ? juce::String(v.fname[f]) : juce::String("-"), r.withTrimmedTop(rows() > 3 ? 10.0f : 13.0f).withTrimmedBottom(rows() > 3 ? 3.0f : 0.0f), juce::Justification::centred);
            }
        }
        // the key picked's function in full, then the grid
        const int cur = sel >= 0 && sel < 13 ? v.bk_fn[L][sel] : -1;
        const float ty = 46.0f + rows() * rowH() + 6.0f;
        g.setColour(sk.dim);
        g.setFont(ui::label(13.0f));
        const juce::String who = (sel >= 11 ? juce::String(sel == 11 ? "OCT-" : "OCT+") : "KEY " + juce::String(sel + 1)) + (L == 1 ? " + SEL" : L == 2 ? " + REC" : L == 3 ? " + SEL + REC" : "");
        g.drawText(who, juce::Rectangle<float>(14.0f, ty, 200.0f, 30.0f), juce::Justification::centredLeft);
        g.setColour(sk.hot);
        g.setFont(ui::labelBold(26.0f));
        const int hf = hover >= 0 ? v.grid[hover] : -3;
        const juce::String nm = hf >= 0 ? juce::String(v.flong[hf]) : hf == -2 ? juce::String("ITS OWN FUNCTION")
                               : cur >= 0 && cur < v.nf ? juce::String(v.flong[cur]) : juce::String(L ? "ITS OWN FUNCTION" : "-");
        g.drawText(nm, juce::Rectangle<float>(200.0f, ty, 500.0f, 34.0f), juce::Justification::centredLeft);
        const int cc = cur >= 0 ? cellOf(cur, false) : (L ? cellOf(0, true) : -1);
        bool used[96] {};
        for (int j = 0; j < 13; ++j) if (j != sel && v.bk_fn[L][j] >= 0 && v.bk_fn[L][j] < 96) used[v.bk_fn[L][j]] = true;
        for (int c = 0; c < 50; ++c) {
            const int f = v.grid[c];
            if (f == -1 || (f == -2 && L == 0)) continue;
            const auto r = gridR(c);
            const bool on = c == cc, hv = c == hover, u = f >= 0 && used[f];
            const auto fc = rgb(v.famcol[famOf(c)]);
            g.setColour(on ? fc : hv ? sk.bg.brighter(0.12f) : sk.bg.brighter(0.04f));
            g.fillRoundedRectangle(r, 4.0f);
            g.setColour(fc);
            g.fillRect(r.withTop(r.getBottom() - 3.0f));
            g.setColour(on ? juce::Colours::black : u ? sk.ink : sk.dim);
            g.setFont(ui::labelBold(juce::jmin(20.0f, r.getHeight() * 0.55f)));
            g.drawText(f == -2 ? juce::String("OWN") : juce::String(v.fname[f]), r.withTrimmedBottom(3.0f), juce::Justification::centred);
            if (c % 10 == 0) {               // (the row's family, at its left; a family's second row unnamed)
                g.setColour(fc);
                g.setFont(ui::labelBold(14.0f));
                g.drawText(juce::String(v.fam[famOf(c)]), juce::Rectangle<float>(14.0f, r.getY(), 94.0f, r.getHeight()), juce::Justification::centredLeft);
            }
        }
    }
    // ---- ARP
    juce::Rectangle<float> padR(int i) const
    {
        const float w = ((float) getWidth() - 28.0f) / 8.0f, h = juce::jmax(60.0f, ((float) getHeight() - 56.0f) / 2.0f);
        return { 14.0f + (i % 8) * w + 2.0f, 46.0f + (i / 8) * h + 2.0f, w - 6.0f, h - 8.0f };
    }
    void paintArp(juce::Graphics& g)
    {
        const auto& sk = s();
        g.setFont(ui::labelBold(22.0f));
        g.setColour(sk.ink);
        g.drawText(juce::String(v.ar_page ? "EFFECTS 2" : v.ar_pages > 1 ? "EFFECTS" : "ARP") + (v.ar_latchmode ? "  LATCH" : ""), juce::Rectangle<float>(14.0f, 6.0f, 400.0f, 32.0f), juce::Justification::centredLeft);
        for (int i = 0; i < 16; ++i) {
            const auto r = padR(i);
            const bool on = v.ar_on >> i & 1, lat = v.ar_lat >> i & 1, last = v.ar_last == i;
            g.setColour(on ? sk.hot : sk.bg.brighter(0.04f));
            g.fillRoundedRectangle(r, 6.0f);
            g.setColour(last ? juce::Colours::white : lat ? sk.accent : sk.line);
            g.drawRoundedRectangle(last ? r.expanded(1.5f) : r, 6.0f, last ? 3.0f : lat ? 2.0f : 1.0f);
            g.setColour(on ? juce::Colours::black : last ? sk.hot : sk.ink);
            ui::fitText(g, juce::String(v.ar_name[i]), r.reduced(10.0f, 8.0f).withTrimmedBottom(r.getHeight() * 0.4f), ui::labelBold(24.0f));
            g.setColour(on ? juce::Colours::black : sk.dim);
            g.setFont(ui::label(12.0f));
            g.drawText(juce::String(i + 1), r.reduced(10.0f, 8.0f), juce::Justification::topRight);
            if (v.ar_route[i]) g.drawText(v.ar_route[i] == 1 ? "BREAK" : v.ar_route[i] == 3 ? "BRK+DR" : "KICK", r.reduced(10.0f, 0.0f).withBottom(r.getBottom() - 16.0f), juce::Justification::bottomRight);   // (what it takes, over its bar: clear of the name)
            auto bar = r.reduced(10.0f, 0.0f).withTop(r.getBottom() - 14.0f).withHeight(5.0f);
            g.setColour(on ? juce::Colours::black.withAlpha(0.3f) : sk.line);
            g.fillRect(bar);
            g.setColour(on ? juce::Colours::black : sk.accent);
            g.fillRect(bar.withWidth(bar.getWidth() * v.ar_amt[i] / 100.0f));
        }
    }
    // ---- MOTION
    void paintMotion(juce::Graphics& g)
    {
        const auto& sk = s();
        g.setFont(ui::labelBold(22.0f));
        g.setColour(v.mo_off ? sk.dim : sk.ink);
        g.drawText("MOTION  " + juce::String(v.mo_kindname) + (v.mo_cur ? "   M" + juce::String(v.mo_cur) : juce::String()) + (v.mo_off ? "   (MOT OFF)" : ""),
                   juce::Rectangle<float>(14.0f, 6.0f, 600.0f, 32.0f), juce::Justification::centredLeft);
        ui::button(g, btn(0), "<", false);
        ui::button(g, btn(1), ">", false);
        ui::button(g, btn(2), "REC", v.mo_rec != 0);
        const float top = 46.0f, lh = ((float) getHeight() - top - 10.0f) / 4.0f;
        static const juce::uint32 C[4] = { 0xffff5848, 0xffffb438, 0xff50ccec, 0xffb87cff };
        const int pos = v.mo_pos >= 0 ? v.mo_pos % 64 : -1;
        for (int k = 0; k < 4; ++k) {
            const juce::Rectangle<float> lane(14.0f, top + k * lh + 2.0f, (float) getWidth() - 28.0f, lh - 6.0f);
            g.setColour(sk.bg.brighter(0.03f));
            g.fillRoundedRectangle(lane, 4.0f);
            if (v.mo_lane == k || v.mo_lane >= 4) {   // (K3 LANE: the lane REC and CLEAR touch, framed; ALL: every one)
                g.setColour(juce::Colours::white);
                g.drawRoundedRectangle(lane.expanded(1.5f), 5.0f, v.mo_lane >= 4 ? 1.0f : 2.5f);
            }
            g.setColour(juce::Colour(C[k]));
            g.setFont(ui::labelBold(14.0f));
            g.drawText("K" + juce::String(k + 1) + "  " + (v.mo_fn[k][0] ? juce::String(v.mo_fn[k]) : juce::String("-")), lane.withWidth(150.0f).reduced(8.0f, 4.0f), juce::Justification::topLeft);
            const auto pl = lane.withTrimmedLeft(150.0f).reduced(4.0f, 6.0f);
            const float w = pl.getWidth() / 64.0f;
            for (int st = 0; st < 64; ++st) {
                const int val = v.mo_v[k][st];
                const juce::Rectangle<float> c(pl.getX() + st * w, pl.getY(), w - 1.0f, pl.getHeight());
                if (st % 16 == 0) { g.setColour(sk.line); g.fillRect(c.withWidth(1.0f)); }
                if (val != 255) {
                    const float hh = c.getHeight() * val / 254.0f;
                    g.setColour(juce::Colour(C[k]).withAlpha(v.mo_off ? 0.4f : 0.9f));
                    g.fillRect(c.withTop(c.getBottom() - juce::jmax(1.0f, hh)));
                }
                if (st == pos) { g.setColour(juce::Colours::white); g.fillRect(c.withWidth(2.0f)); }
            }
        }
    }
    // ---- CHAOS
    void paintChaos(juce::Graphics& g)
    {
        const auto& sk = s();
        g.setFont(ui::labelBold(22.0f));
        g.setColour(v.ch_on ? sk.ink : sk.dim);
        g.drawText(juce::String("CHAOS") + (ed.m.part[0] ? "   " + juce::String(ed.m.part) : juce::String()) + (v.ch_on ? "" : "   (OFF)"),
                   juce::Rectangle<float>(14.0f, 6.0f, 300.0f, 32.0f), juce::Justification::centredLeft);
        g.setFont(ui::label(14.0f));
        juce::String ks;
        for (int k = 0; k < 4; ++k) if (v.ch_k[k][0][0]) ks << v.ch_k[k][0] << " " << v.ch_k[k][1] << "     ";
        g.setColour(sk.dim);
        g.drawText(ks, juce::Rectangle<float>(300.0f, 6.0f, (float) getWidth() - 320.0f, 32.0f), juce::Justification::centredRight);
        // the slices and their roles
        const float sy = 46.0f, sw = ((float) getWidth() - 28.0f) / (float) juce::jmax(1, v.nsl);
        g.setColour(sk.dim);
        g.setFont(ui::label(11.0f));
        g.drawText("THE SLICES AND WHAT THEY HOLD", juce::Rectangle<float>(14.0f, sy, 400.0f, 14.0f), juce::Justification::centredLeft);
        for (int i = 0; i < v.nsl; ++i) {
            const juce::Rectangle<float> r(14.0f + i * sw + 1.0f, sy + 16.0f, sw - 3.0f, 40.0f);
            g.setColour(roleCol(v.role[i]).withAlpha(v.role[i] ? 0.85f : 0.25f));
            g.fillRoundedRectangle(r, 3.0f);
            juce::String rl;
            static const char* RN = "KSHP";
            for (int b = 0; b < 4; ++b) if (v.role[i] >> b & 1) rl += juce::String::charToString(RN[b]);
            g.setColour(juce::Colours::black);
            g.setFont(ui::labelBold(juce::jmin(16.0f, sw * 0.6f)));
            g.drawText(rl, r.withTrimmedTop(16.0f), juce::Justification::centred);
            g.setFont(ui::label(10.0f));
            g.drawText(juce::String(i + 1), r.withHeight(15.0f), juce::Justification::centred);
        }
        // the loop's 32 steps: as written, as the chaos plays them
        const float top = sy + 70.0f, rh = juce::jmax(40.0f, ((float) getHeight() - top - 16.0f) / 2.0f), w = ((float) getWidth() - 128.0f) / 32.0f;
        static const char* RL[2] = { "WRITTEN", "PLAYED" };
        for (int row = 0; row < 2; ++row) {
            g.setColour(row ? sk.hot : sk.dim);
            g.setFont(ui::labelBold(14.0f));
            g.drawText(RL[row], juce::Rectangle<float>(14.0f, top + row * rh, 100.0f, rh - 6.0f), juce::Justification::centredLeft);
            for (int st = 0; st < 32; ++st) {
                const int sl = row ? v.ch_heard[st] : v.ch_plain[st];
                const bool changed = row && (v.ch_heard[st] != v.ch_plain[st] || v.ch_rev[st] || v.ch_rat[st] > 1);
                const juce::Rectangle<float> c(114.0f + st * w + 1.0f, top + row * rh, w - 3.0f, rh - 6.0f);
                g.setColour(sl >= 0 && sl < 64 ? roleCol(v.role[sl]).withAlpha(row && ! changed ? 0.5f : 0.9f) : sk.bg.brighter(0.03f));
                g.fillRoundedRectangle(c, 3.0f);
                if (changed) { g.setColour(juce::Colours::white); g.drawRoundedRectangle(c, 3.0f, 1.5f); }
                if (st == v.ch_step) { g.setColour(juce::Colours::white); g.fillRect(c.withHeight(3.0f).translated(0.0f, -5.0f)); }
                if (st % 4 == 0) { g.setColour(sk.line.brighter(0.2f)); g.fillRect(c.getX() - 2.0f, c.getY(), 1.0f, c.getHeight()); }
                g.setColour(juce::Colours::black);
                g.setFont(ui::labelBold(juce::jmin(15.0f, w * 0.55f)));
                if (sl >= 0) g.drawText(juce::String(sl + 1), c.withTrimmedBottom(c.getHeight() * 0.4f), juce::Justification::centred);
                g.setFont(ui::label(juce::jmin(12.0f, w * 0.45f)));
                juce::String x;
                if (row && v.ch_rev[st]) x << "R";
                if (row && v.ch_rat[st] > 1) x << "x" << (int) v.ch_rat[st];
                g.drawText(x, c.withTrimmedTop(c.getHeight() * 0.55f), juce::Justification::centred);
            }
        }
    }
    // ---- SPLIT
    juce::Rectangle<float> spHalf(int h) const { const float w = ((float) getWidth() - 42.0f) / 2.0f; return { 14.0f + h * (w + 14.0f), 46.0f, w, (float) getHeight() - 250.0f }; }
    // (ABI 28) A / B (DISPO before), B PITCH, B LEVEL, CHANGE in a row; the loop's 32 16ths, each A or B, clicked: the GRID
    juce::Rectangle<float> spCtl(int i) const { const float w = ((float) getWidth() - 58.0f) / 4.0f; return { 14.0f + i * (w + 10.0f), (float) getHeight() - 194.0f, w, 52.0f }; }
    juce::Rectangle<float> spCtlArrow(int i, int d) const { auto r = spCtl(i); return { d > 0 ? r.getRight() - 40.0f : r.getX() + 4.0f, r.getY() + 16.0f, 36.0f, 32.0f }; }
    juce::Rectangle<float> spCell(int k) const
    {
        const float x0 = 14.0f, w = ((float) getWidth() - 28.0f - 12.0f) / 32.0f;
        return { x0 + k * w + (k >= 16 ? 12.0f : 0.0f), (float) getHeight() - 128.0f, w - 2.0f, 112.0f };
    }
    juce::Rectangle<float> spBar(int h, int b) const { auto r = spHalf(h); return { r.getX() + 14.0f + b * 110.0f, r.getBottom() - 46.0f, 100.0f, 34.0f }; }
    juce::Rectangle<float> spArrow(int d) const { auto r = spHalf(1); return { r.getRight() - (d > 0 ? 50.0f : 96.0f), r.getY() + 12.0f, 40.0f, 32.0f }; }
    void paintSplit(juce::Graphics& g)
    {
        const auto& sk = s();
        g.setFont(ui::labelBold(22.0f));
        g.setColour(v.sp_on ? sk.ink : sk.dim);
        g.drawText("SPLIT", juce::Rectangle<float>(14.0f, 6.0f, 200.0f, 32.0f), juce::Justification::centredLeft);
        ui::button(g, btn(2), v.sp_on ? "ON" : "OFF", v.sp_on != 0);
        if (! v.sp_ok) {
            g.setColour(sk.dim);
            g.setFont(ui::label(18.0f));
            g.drawText("NO SPLIT ON THIS BREAK", getLocalBounds().toFloat(), juce::Justification::centred);
            return;
        }
        static const juce::uint32 HC[2] = { 0xffff5848, 0xff50ccec };
        for (int h = 0; h < 2; ++h) {
            const auto r = spHalf(h);
            const juce::Colour c(HC[h]);
            g.setColour(sk.bg.brighter(0.04f));
            g.fillRoundedRectangle(r, 6.0f);
            g.setColour(v.sp_on ? c : c.withAlpha(0.35f));
            g.drawRoundedRectangle(r, 6.0f, 2.0f);
            g.setFont(ui::labelBold(42.0f));
            g.drawText(h ? "B" : "A", r.reduced(16.0f, 8.0f), juce::Justification::topLeft);
            g.setColour(sk.ink);
            ui::fitText(g, juce::String(h ? v.sp_b : v.sp_a), r.reduced(70.0f, 10.0f).withHeight(48.0f), ui::value(34.0f), juce::Justification::centredLeft);
            g.setColour(sk.dim);
            g.setFont(ui::label(13.0f));
            g.drawText(h ? "THE LOOP'S SECOND BAR: THIS BAR OF B, AT ITS TEMPO" : "THE LOOP'S FIRST BAR: THIS BAR OF THE BREAK PLAYING",
                       juce::Rectangle<float>(r.getX() + 70.0f, r.getY() + 56.0f, r.getWidth() - 84.0f, 18.0f), juce::Justification::centredLeft);
            const int bar = h ? v.sp_barb : v.sp_bara;
            for (int b = 0; b < 2; ++b) ui::button(g, spBar(h, b), "BAR " + juce::String(b + 1), bar == b);
            if (h) { ui::button(g, spArrow(-1), "<", false); ui::button(g, spArrow(1), ">", false); }
        }
        // (ABI 28) the four settings, then the loop's 32 16ths as they play, A or B
        {
            static const char* const NM[4] = { "A / B", "B PITCH", "B LEVEL", "CHANGE" };
            const juce::String val[4] = { juce::String(v.sp_dname), v.sp_own ? "ITS OWN" : "LOCKED",
                                          juce::String(v.sp_lvl) + "%", v.sp_chg ? "BY SPLIT" : "CUT" };
            for (int i = 0; i < 4; ++i) {
                const auto r = spCtl(i);
                g.setColour(sk.bg.brighter(0.04f));
                g.fillRoundedRectangle(r, 5.0f);
                g.setColour(sk.dim);
                g.setFont(ui::label(12.0f));
                g.drawText(NM[i], r.withHeight(16.0f).translated(0.0f, 2.0f), juce::Justification::centred);
                g.setColour(v.sp_on ? sk.ink : sk.dim);
                ui::fitText(g, val[i], r.reduced(44.0f, 0.0f).withTrimmedTop(16.0f), ui::value(20.0f), juce::Justification::centred);
                if (i == 0 || i == 2) { ui::button(g, spCtlArrow(i, -1), "<", false); ui::button(g, spCtlArrow(i, 1), ">", false); }
            }
        }
        for (int k = 0; k < 32; ++k) {
            const auto c = spCell(k);
            const int h = (int) (v.sp_mask >> k & 1u);
            g.setColour(juce::Colour(HC[h]).withAlpha(v.sp_on ? 0.85f : 0.25f));
            g.fillRoundedRectangle(c, 3.0f);
            g.setColour(juce::Colours::black);
            g.setFont(ui::labelBold(13.0f));
            g.drawText(h ? "B" : "A", c, juce::Justification::centred);
        }
    }
    // ---- DROP / BUILD
    juce::Rectangle<float> drCol(int p) const { const float w = ((float) getWidth() - 56.0f) / 3.0f; return { 14.0f + p * (w + 14.0f), 112.0f, w, (float) getHeight() - 124.0f }; }
    juce::Rectangle<float> drRow(int p, int k) const { auto c = drCol(p); const float h = (c.getHeight() - 40.0f) / 4.0f; return { c.getX() + 8.0f, c.getY() + 34.0f + k * h, c.getWidth() - 16.0f, h - 6.0f }; }
    juce::Rectangle<float> drArrow(int p, int k, int d) const { auto r = drRow(p, k); return { r.getRight() - (d > 0 ? 40.0f : 82.0f), r.getCentreY() - 15.0f, 36.0f, 30.0f }; }
    juce::Rectangle<float> dropBtn() const { return { (float) getWidth() - 174.0f, 52.0f, 160.0f, 48.0f }; }
    void paintDrop(juce::Graphics& g)
    {
        const auto& sk = s();
        g.setFont(ui::labelBold(22.0f));
        g.setColour(sk.ink);
        g.drawText("BUILD & DROP", juce::Rectangle<float>(14.0f, 6.0f, 300.0f, 32.0f), juce::Justification::centredLeft);
        // the timeline: the build filling, then the drop
        const juce::Rectangle<float> tl(14.0f, 52.0f, (float) getWidth() - 204.0f, 48.0f);
        g.setColour(sk.bg.brighter(0.04f));
        g.fillRoundedRectangle(tl, 5.0f);
        g.setColour(sk.accent.withAlpha(0.8f));
        g.fillRoundedRectangle(tl.withWidth(tl.getWidth() * juce::jlimit(0.0f, 1.0f, v.dr_prog)), 5.0f);
        g.setColour(sk.ink);
        g.setFont(ui::labelBold(16.0f));
        const juce::String st = v.dr_state == 2 ? "BUILD " + juce::String((int) (v.dr_prog * 100.0f)) + " %" : v.dr_state == 1 ? juce::String("THE BUILD STARTS AT THE NEXT BAR")
                              : v.dr_playing ? juce::String("READY: DROP STARTS THE BUILD") : juce::String("PLAY FIRST");
        g.drawText(st, tl.reduced(12.0f, 0.0f), juce::Justification::centredLeft);
        g.setColour(sk.dim);
        g.setFont(ui::label(13.0f));
        g.drawText("CRASH " + juce::String(v.dr_crash) + "   BUILD KICK " + juce::String(v.dr_bkick), tl.reduced(12.0f, 0.0f), juce::Justification::centredRight);
        ui::button(g, dropBtn(), "DROP", v.dr_state != 0);
        static const char* PN[3] = { "BUILD", "AFTER", "SOUND" };
        static const juce::uint32 PC[3] = { 0xffff5848, 0xffffb438, 0xff50ccec };
        for (int p = 0; p < 3; ++p) {
            const auto c = drCol(p);
            g.setColour(sk.bg.brighter(0.03f));
            g.fillRoundedRectangle(c, 5.0f);
            if (juce::String(ed.m.part) == PN[p]) {   // (the part the FM-1 is on, framed: its knobs are this column's)
                g.setColour(juce::Colours::white);
                g.drawRoundedRectangle(c.expanded(1.5f), 6.0f, 2.5f);
            }
            g.setColour(juce::Colour(PC[p]));
            g.fillRect(c.withHeight(3.0f));
            g.setFont(ui::labelBold(17.0f));
            g.drawText(PN[p], c.reduced(10.0f, 6.0f).withHeight(24.0f), juce::Justification::centredLeft);
            for (int k = 0; k < 4; ++k) {
                if (! v.dr_k[p][k][0][0]) continue;
                const auto r = drRow(p, k);
                g.setColour(sk.dim);
                g.setFont(ui::label(13.0f));
                g.drawText("K" + juce::String(k + 1) + "  " + juce::String(v.dr_k[p][k][0]), r.withWidth(r.getWidth() * 0.42f), juce::Justification::centredLeft);
                g.setColour(sk.ink);
                ui::fitText(g, juce::String(v.dr_k[p][k][1]), r.withTrimmedLeft(r.getWidth() * 0.42f).withTrimmedRight(90.0f), ui::value(22.0f), juce::Justification::centredLeft);
                ui::button(g, drArrow(p, k, -1), "<", false);
                ui::button(g, drArrow(p, k, 1), ">", false);
            }
        }
    }
    // ---- SEQ › STEP
    juce::Rectangle<float> stCell(int k) const
    {
        const int n = juce::jmax(1, v.stp_n), perRow = juce::jmin(32, n), rows = (n + perRow - 1) / perRow;
        const float w = ((float) getWidth() - 28.0f) / perRow, h = juce::jmin(78.0f, ((float) getHeight() * 0.52f - 46.0f) / rows);
        return { 14.0f + (k % perRow) * w + 1.0f, 46.0f + (k / perRow) * h, w - 3.0f, h - 6.0f };
    }
    float stPalTop() const { return (float) getHeight() * 0.52f + 10.0f; }
    juce::Rectangle<float> stSlice(int i) const
    {
        const int n = juce::jmax(1, v.nsl) + 2;
        const float w = ((float) getWidth() - 28.0f) / n;
        return { 14.0f + i * w + 1.0f, stPalTop() + 22.0f, w - 4.0f, juce::jmin(70.0f, (float) getHeight() - stPalTop() - 80.0f) };
    }
    juce::Rectangle<float> stRoll(int d) const { return { 14.0f + (d > 0 ? 230.0f : 100.0f), (float) getHeight() - 46.0f, 40.0f, 34.0f }; }
    void paintStep(juce::Graphics& g)
    {
        const auto& sk = s();
        g.setFont(ui::labelBold(22.0f));
        g.setColour(sk.ink);
        g.drawText("STEP  " + juce::String(v.stp_cur + 1) + " / " + juce::String(v.stp_n), juce::Rectangle<float>(14.0f, 6.0f, 300.0f, 32.0f), juce::Justification::centredLeft);
        g.setFont(ui::label(14.0f));
        g.setColour(v.stp_playing ? sk.hot : sk.dim);
        g.drawText(v.stp_playing ? "STOP TO WRITE" : "DRAG A SQUARE ONTO A STEP (OR A STEP ONTO ANOTHER); A CLICK: ONTO THE FRAMED STEP", juce::Rectangle<float>(300.0f, 6.0f, (float) getWidth() - 314.0f, 32.0f), juce::Justification::centredRight);
        for (int k = 0; k < v.stp_n; ++k) {
            const auto c = stCell(k);
            const int val = v.stp_v[k];
            const int sl = val >= 2 ? val - 2 : -1;
            g.setColour(sl >= 0 && sl < 64 ? roleCol(v.role[sl]) : val == 1 ? sk.line.brighter(0.15f) : sk.bg.brighter(0.02f));
            g.fillRoundedRectangle(c, 3.0f);
            if (k % 4 == 0) { g.setColour(sk.line.brighter(0.3f)); g.fillRect(c.getX() - 2.0f, c.getY(), 1.0f, c.getHeight()); }
            g.setColour(sl >= 0 ? juce::Colours::black : sk.dim);
            g.setFont(ui::labelBold(juce::jmin(18.0f, c.getWidth() * 0.6f)));
            g.drawText(sl >= 0 ? juce::String(sl + 1) : val == 1 ? juce::String("L") : juce::String("-"), c.withTrimmedBottom(c.getHeight() * 0.35f), juce::Justification::centred);
            if (v.stp_roll[k] && v.stp_roll[k] < 10) {
                g.setColour(sl >= 0 ? juce::Colours::black : sk.ink);
                g.setFont(ui::label(juce::jmin(12.0f, c.getWidth() * 0.42f)));
                g.drawText(juce::String(v.stp_rollname[v.stp_roll[k]]), c.withTrimmedTop(c.getHeight() * 0.6f), juce::Justification::centred);
            }
            if (k == v.stp_cur) { g.setColour(juce::Colours::white); g.drawRoundedRectangle(c.expanded(1.5f), 3.0f, 2.5f); }
            if (k == v.stp_head) { g.setColour(sk.hot); g.fillRect(c.withHeight(3.0f).translated(0.0f, -5.0f)); }
        }
        g.setColour(sk.dim);
        g.setFont(ui::label(12.0f));
        g.drawText("WRITE", juce::Rectangle<float>(14.0f, stPalTop(), 200.0f, 18.0f), juce::Justification::centredLeft);
        for (int i = 0; i < v.nsl + 2; ++i) {
            const auto r = stSlice(i);
            const bool sl = i < v.nsl;
            g.setColour(sl ? roleCol(v.role[i]) : sk.bg.brighter(0.08f));
            g.fillRoundedRectangle(r, 4.0f);
            g.setColour(sl ? juce::Colours::black : sk.ink);
            g.setFont(ui::labelBold(juce::jmin(18.0f, r.getWidth() * 0.4f)));
            g.drawText(sl ? juce::String(i + 1) : i == v.nsl ? juce::String("REST") : juce::String("LOOP"), r, juce::Justification::centred);
        }
        const int cr = v.stp_cur >= 0 && v.stp_cur < 64 ? v.stp_roll[v.stp_cur] : 0;
        g.setColour(sk.dim);
        g.setFont(ui::label(13.0f));
        g.drawText("STEP ROLL", juce::Rectangle<float>(14.0f, (float) getHeight() - 46.0f, 86.0f, 34.0f), juce::Justification::centredLeft);
        ui::button(g, stRoll(-1), "<", false);
        g.setColour(sk.ink);
        g.setFont(ui::value(20.0f));
        g.drawText(cr < 10 ? juce::String(v.stp_rollname[cr]) : juce::String(), juce::Rectangle<float>(144.0f, (float) getHeight() - 46.0f, 86.0f, 34.0f), juce::Justification::centred);
        ui::button(g, stRoll(1), ">", false);
    }
    void paint(juce::Graphics& g) override
    {
        const auto& sk = s();
        auto r = getLocalBounds().toFloat();
        g.setColour(sk.panel);
        g.fillRoundedRectangle(r, 5.0f);
        g.setColour(sk.line);
        g.drawRoundedRectangle(r.reduced(0.5f), 5.0f, 1.0f);
        if (v.kind != kind) return;
        if (kind == 5) paintSplit(g);
        else if (kind == 6) paintDrop(g);
        else if (kind == 7) paintStep(g);
        if (kind == 1) paintKeys(g);
        else if (kind == 2) paintArp(g);
        else if (kind == 3) paintMotion(g);
        else if (kind == 4) paintChaos(g);
    }
    void mouseMove(const juce::MouseEvent& e) override
    {
        int h = -1;
        if (kind == 1) for (int c = 0; c < 50; ++c) if (gridR(c).contains(e.position) && v.grid[c] != -1) h = c;
        if (h != hover) { hover = h; repaint(); }
    }
    void mouseExit(const juce::MouseEvent&) override { if (hover >= 0) { hover = -1; repaint(); } }
    void mouseDown(const juce::MouseEvent& e) override
    {
        const auto p = e.position;
        if (kind == 1) {
            if (btn(0).contains(p)) { ed.proc.viewEdit(1, 3, -1, 0, 0); return; }
            if (btn(1).contains(p)) { ed.proc.viewEdit(1, 3, 1, 0, 0); return; }
            for (int row = 0; row < rows(); ++row)
                for (int j = 0; j < 13; ++j) {
                    if (row == 0 && j >= 11) continue;
                    const int jj = row == 0 ? j : (j < 2 ? 11 + j : j - 2);
                    if (keyR(row, row == 0 ? j + 2 : j).contains(p)) {
                        layer = row;
                        v.bk_sel = jj;
                        ed.proc.viewEdit(1, 1, jj, row, 0);
                        repaint();
                        return;
                    }
                }
            for (int c = 0; c < 50; ++c)
                if (gridR(c).contains(p) && v.grid[c] != -1 && ! (v.grid[c] == -2 && lay() == 0)) {
                    const int f = v.grid[c] == -2 ? -1 : v.grid[c];
                    ed.proc.viewEdit(1, 2, v.bk_sel, lay(), f);
                    v.bk_fn[lay()][v.bk_sel] = f;
                    repaint();
                    return;
                }
        } else if (kind == 2) {
            for (int i = 0; i < 16; ++i)
                if (padR(i).contains(p)) { arpDown = i; ed.proc.viewEdit(2, 1, i, 1, 0); return; }
        } else if (kind == 5) {
            if (btn(2).contains(p)) { ed.proc.viewEdit(5, 1, 0, v.sp_on ? -1 : 1, 0); v.sp_on = ! v.sp_on; repaint(); return; }
            for (int h = 0; h < 2; ++h)
                for (int b = 0; b < 2; ++b)
                    if (spBar(h, b).contains(p)) { ed.proc.viewEdit(5, 1, 2 + h, b ? 1 : -1, 0); (h ? v.sp_barb : v.sp_bara) = b; repaint(); return; }
            if (spArrow(-1).contains(p)) ed.proc.viewEdit(5, 1, 1, -1, 0);
            else if (spArrow(1).contains(p)) ed.proc.viewEdit(5, 1, 1, 1, 0);
            for (int d = -1; d <= 1; d += 2) {
                if (spCtlArrow(0, d).contains(p)) { ed.proc.viewEdit(5, 1, 4, d, 0); return; }   // DISPO
                if (spCtlArrow(2, d).contains(p)) { ed.proc.viewEdit(5, 1, 6, 5 * d, 0); return; }   // B LEVEL, 10 % a click
            }
            if (spCtl(1).contains(p)) { ed.proc.viewEdit(5, 1, 5, v.sp_own ? -1 : 1, 0); v.sp_own = ! v.sp_own; repaint(); return; }
            if (spCtl(3).contains(p)) { ed.proc.viewEdit(5, 1, 7, v.sp_chg ? -1 : 1, 0); v.sp_chg = ! v.sp_chg; repaint(); return; }
            for (int k = 0; k < 32; ++k)
                if (spCell(k).contains(p)) { ed.proc.viewEdit(5, 2, k, 0, 0); v.sp_mask ^= 1u << k; repaint(); return; }
        } else if (kind == 6) {
            if (dropBtn().contains(p)) { ed.proc.viewEdit(6, 2, 0, 0, 0); return; }
            for (int pg = 0; pg < 3; ++pg)
                for (int k = 0; k < 4; ++k)
                    for (int d = -1; d <= 1; d += 2)
                        if (v.dr_k[pg][k][0][0] && drArrow(pg, k, d).contains(p)) { ed.proc.viewEdit(6, 1, pg, k, d); return; }
        } else if (kind == 7) {
            dragging = false;
            dragOver = -1;
            dragAt = p;
            for (int k = 0; k < v.stp_n; ++k)
                if (stCell(k).contains(p)) { ed.proc.viewEdit(7, 1, k, 0, 0); v.stp_cur = k; dragFrom = k; dragCode = codeOfStep(k); repaint(); return; }
            for (int i = 0; i < v.nsl + 2; ++i)
                if (stSlice(i).contains(p)) { dragFrom = -1; dragCode = i < v.nsl ? i : i == v.nsl ? -1 : -2; return; }   // (written on mouseUp)
            if (stRoll(-1).contains(p)) ed.proc.viewEdit(7, 3, -1, 0, 0);
            else if (stRoll(1).contains(p)) ed.proc.viewEdit(7, 3, 1, 0, 0);
        } else if (kind == 3) {
            if (btn(0).contains(p)) ed.proc.viewEdit(3, 2, -1, 0, 0);
            else if (btn(1).contains(p)) ed.proc.viewEdit(3, 2, 1, 0, 0);
            else if (btn(2).contains(p)) ed.proc.viewEdit(3, 1, v.mo_rec ? -1 : 1, 0, 0);
        }
    }
    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (kind != 7 || dragCode == -9) return;
        if (! dragging && e.getDistanceFromDragStart() > 6) dragging = true;
        if (! dragging) return;
        dragAt = e.position;
        dragOver = cellAt(e.position);
        repaint();
    }
    void mouseUp(const juce::MouseEvent& e) override
    {
        if (arpDown >= 0) { ed.proc.viewEdit(2, 1, arpDown, 0, 0); arpDown = -1; }
        if (kind == 7 && dragCode != -9) {
            const int to = dragging ? cellAt(e.position) : -1;
            if (to >= 0 && to != dragFrom) {            // (dropped on a step: written there, then the step after it framed)
                ed.proc.viewEdit(7, 1, to, 0, 0);
                ed.proc.viewEdit(7, 2, dragCode, 0, 0);
                if (! v.stp_playing) { v.stp_v[to] = (uint8_t) (dragCode >= 0 ? dragCode + 2 : dragCode == -1 ? 0 : 1); v.stp_cur = (to + 1) % juce::jmax(1, v.stp_n); }
            } else if (! dragging && dragFrom < 0)        // (a click on a slice: on the step framed, as before)
                ed.proc.viewEdit(7, 2, dragCode, 0, 0);
            dragCode = -9;
            dragFrom = dragOver = -1;
            dragging = false;
            repaint();
        }
    }
    void paintOverChildren(juce::Graphics& g) override
    {
        if (kind != 7 || ! dragging || dragCode == -9) return;
        if (dragOver >= 0) { g.setColour(juce::Colours::white); g.drawRoundedRectangle(stCell(dragOver).expanded(3.0f), 4.0f, 3.0f); }
        const juce::Rectangle<float> t(dragAt.x - 26.0f, dragAt.y - 22.0f, 52.0f, 44.0f);
        g.setColour(codeCol(dragCode).withAlpha(0.9f));
        g.fillRoundedRectangle(t, 5.0f);
        g.setColour(juce::Colours::white);
        g.drawRoundedRectangle(t, 5.0f, 1.5f);
        g.setColour(dragCode >= 0 ? juce::Colours::black : s().ink);
        g.setFont(ui::labelBold(18.0f));
        g.drawText(codeName(dragCode), t, juce::Justification::centred);
    }
};

// ---------------------------------------------------------------------------------------- a key's settings ---
// (FLEXOR: "gérer les paramètres des touches du clavier en faisant un clic gauche dessus, sinon difficile de configurer
// en mode controleur"): the key clicked's four knobs as the FM-1 has them while it is held (a white key: LENGTH PITCH
// MODE DECAY; a black key: its function's, LATCH among them), < > a step, dragged sideways; JOUER plays it while held
struct KeyPanel : Part
{
    explicit KeyPanel(LBE& e) : Part(e) {}
    int dragK = -1, playing = 0;
    float dragX = 0.0f;
    juce::Rectangle<float> col(int k) const { const float w = ((float) getWidth() - 360.0f) / 4.0f; return { 220.0f + k * w, 8.0f, w - 10.0f, (float) getHeight() - 16.0f }; }
    juce::Rectangle<float> less(int k) const { auto c = col(k); return { c.getX() + 4.0f, c.getBottom() - 36.0f, 32.0f, 30.0f }; }
    juce::Rectangle<float> more(int k) const { auto c = col(k); return { c.getRight() - 36.0f, c.getBottom() - 36.0f, 32.0f, 30.0f }; }
    juce::Rectangle<float> playBtn() const { return { (float) getWidth() - 132.0f, 14.0f, 80.0f, 32.0f }; }
    juce::Rectangle<float> closeBtn() const { return { (float) getWidth() - 44.0f, 14.0f, 32.0f, 32.0f }; }
    void paint(juce::Graphics& g) override
    {
        const auto& sk = s();
        auto r = getLocalBounds().toFloat().reduced(1.0f);
        g.setColour(sk.panel.withAlpha(0.97f));
        g.fillRoundedRectangle(r, 6.0f);
        g.setColour(sk.accent);
        g.drawRoundedRectangle(r, 6.0f, 1.5f);
        const int black = ed.keySel >> 5, i = ed.keySel & 31;
        g.setColour(sk.dim);
        g.setFont(ui::label(9.0f).withExtraKerningFactor(0.14f));
        g.drawText(black ? (i == 11 ? juce::String("REC KEY") : "BLACK KEY " + juce::String(i + 1)) : "WHITE KEY " + juce::String(i + 1),
                   juce::Rectangle<float>(16.0f, 12.0f, 200.0f, 16.0f), juce::Justification::centredLeft);
        g.setColour(sk.hot);
        ui::fitText(g, juce::String(ed.kk.fn), juce::Rectangle<float>(16.0f, 32.0f, 196.0f, 34.0f), ui::value(26.0f), juce::Justification::centredLeft);
        g.setColour(sk.dim);
        g.setFont(ui::label(8.5f));
        g.drawText(ed.proc.controller() ? "AN FM-1 KEY: ITS OWN" : "RIGHT CLICK ON A PAD: PLAY IT",
                   juce::Rectangle<float>(16.0f, (float) getHeight() - 28.0f, 200.0f, 16.0f), juce::Justification::centredLeft);
        for (int k = 0; k < 4; ++k) {
            auto c = col(k);
            const juce::String nm(ed.kk.name[k]), v(ed.kk.val[k]);
            g.setColour(sk.bg.brighter(0.03f));
            g.fillRoundedRectangle(c, 4.0f);
            g.setColour(k == dragK ? sk.hot : sk.line);
            g.drawRoundedRectangle(c, 4.0f, 1.0f);
            if (nm.isEmpty()) {
                ui::hatch(g, c.reduced(1.0f));
                g.setColour(sk.dim.withAlpha(0.5f));
                g.setFont(ui::label(9.0f));
                g.drawText("K" + juce::String(k + 1) + "  -", c.reduced(10.0f, 6.0f), juce::Justification::topLeft);
                continue;
            }
            g.setColour(sk.dim);
            g.setFont(ui::labelBold(9.5f).withExtraKerningFactor(0.1f));
            g.drawText("K" + juce::String(k + 1) + "  " + nm, c.reduced(10.0f, 6.0f), juce::Justification::topLeft);
            g.setColour(nm == "LATCH" ? (v == "ON" ? sk.hot : sk.dim) : sk.ink);
            ui::fitText(g, v, c.reduced(40.0f, 0.0f).withTrimmedTop(22.0f).withTrimmedBottom(38.0f), ui::value(24.0f));
            ui::button(g, less(k), "<", false, false, 13.0f);
            ui::button(g, more(k), ">", false, false, 13.0f);
        }
        ui::button(g, playBtn(), "PLAY", playing != 0, false, 11.0f);
        ui::button(g, closeBtn(), "X", false, false, 12.0f);
    }
    void turn(int k, int d)
    {
        if (ed.keySel < 0 || d == 0 || juce::String(ed.kk.name[k]).isEmpty()) return;
        ed.proc.keyKnobTurn(ed.keySel >> 5, ed.keySel & 31, k, d);
    }
    void press(bool d)
    {
        const int black = ed.keySel >> 5, i = ed.keySel & 31;
        if (black && i == 11) ed.hold(LB_REC, d); else ed.key(black != 0, i, d);
        playing = d;
        repaint();
    }
    void mouseDown(const juce::MouseEvent& e) override
    {
        const auto p = e.position;
        if (closeBtn().contains(p)) { ed.selectKey(-1, 0); return; }
        if (playBtn().contains(p)) { press(true); return; }
        for (int k = 0; k < 4; ++k) {
            const int step = e.mods.isShiftDown() ? 5 : 1;
            if (less(k).contains(p)) { turn(k, -step); return; }
            if (more(k).contains(p)) { turn(k, step); return; }
            if (col(k).contains(p)) { dragK = k; dragX = p.x; repaint(); return; }
        }
    }
    void mouseDrag(const juce::MouseEvent& e) override   // (sideways: a step each 14 px)
    {
        if (dragK < 0) return;
        const int d = (int) ((e.position.x - dragX) / 14.0f);
        if (d != 0) { turn(dragK, d); dragX += (float) d * 14.0f; }
    }
    void mouseUp(const juce::MouseEvent&) override { if (playing) press(false); dragK = -1; repaint(); }
};

// ------------------------------------------------------------------------- the FM-1's screen, its own window ---
// (a floating window's saved place kept on a screen there is now: a monitor unplugged, a resolution changed, never a
// window out of reach; its title bar always on the screen's usable area)
static juce::Rectangle<int> onScreen(juce::Rectangle<int> b)
{
    const auto& ds = juce::Desktop::getInstance().getDisplays();
    const auto* d = ds.getDisplayForRect(b);
    if (d == nullptr) d = ds.getPrimaryDisplay();
    if (d == nullptr) return b;
    const auto a = d->userArea.withTrimmedTop(32);   // (room above for its native bar)
    const float k = juce::jmin(1.0f, (float) a.getWidth() / (float) juce::jmax(1, b.getWidth()),
                               (float) a.getHeight() / (float) juce::jmax(1, b.getHeight()));   // (its shape kept: the preview square)
    b.setSize((int) (b.getWidth() * k), (int) (b.getHeight() * k));
    return b.constrainedWithin(a);
}

// (FLEXOR: "pouvoir aussi mettre l'aperçu fm 1 dans une fenêtre séparée"): a window of the desktop, moved and sized
// as any (on another screen too), its place kept (settings "machineWin"); the keys go on to the editor's
struct MachineWindow : juce::DocumentWindow
{
    struct View : Part
    {
        View(LBE& e, juce::Image& im) : Part(e), screen(im) { setWantsKeyboardFocus(true); }
        juce::Image& screen;
        void paint(juce::Graphics& g) override
        {
            g.fillAll(juce::Colours::black);
            g.setImageResamplingQuality(juce::Graphics::lowResamplingQuality);   // (the pixels sharp)
            g.drawImage(screen, getLocalBounds().toFloat(), juce::RectanglePlacement::centred);
        }
        bool keyPressed(const juce::KeyPress& k) override { return ed.keyPressed(k); }
        bool keyStateChanged(bool d) override { return ed.keyStateChanged(d); }
    };
    MachineWindow(LBE& e, juce::Image& im) : juce::DocumentWindow("LOAF BREAKER - FM-1", juce::Colours::black,
                                                                   juce::DocumentWindow::closeButton), ed(e), view(e, im)
    {
        auto b = juce::Rectangle<int>::fromString(ui::settings().getUserSettings()->getValue("machineWin"));   // (read first:
                                         // the window's own sizing below was taken for the player's and kept, 240 x 240)
        setUsingNativeTitleBar(true);
        setContentNonOwned(&view, false);
        setResizable(true, false);
        setResizeLimits(240, 240, 2400, 2400);
        if (auto* c = getConstrainer()) c->setFixedAspectRatio(1.0);
        const auto& ds = juce::Desktop::getInstance().getDisplays();
        if (b.getWidth() < 200 || ds.getDisplayForRect(b) == nullptr) {
            b = { 0, 0, 480, 480 };
            if (auto* d = ds.getPrimaryDisplay()) b = b.withPosition(d->userArea.getRight() - 520, d->userArea.getY() + 60);
        }
        setBounds(onScreen(b));
        setAlwaysOnTop(true);            // (FLEXOR: "qu'il reste toujours en premier plan par rapport a la vst"; the
                                         // editor's timer lets it go while another application is in front)
        setVisible(true);
        ready = true;
    }
    LBE& ed;
    View view;
    bool ready = false;
    void closeButtonPressed() override { juce::MessageManager::callAsync([s = juce::Component::SafePointer<LBE>(&ed)] { if (s) s->toggleMachine(); }); }
    void moved() override { DocumentWindow::moved(); keep(); }
    void resized() override { DocumentWindow::resized(); keep(); }
    void keep() { if (ready && isOnDesktop() && getWidth() > 100) ui::settings().getUserSettings()->setValue("machineWin", getBounds().toString()); }
};

// (the Master's waveform in a window of its own: on any screen, above every other window, its place kept)
struct MasterWindow : juce::DocumentWindow
{
    MasterWindow(LBE& e) : juce::DocumentWindow("LOAF BREAKER - MASTER", juce::Colours::black, juce::DocumentWindow::closeButton), ed(e), view(e, 2)
    {
        auto b = juce::Rectangle<int>::fromString(ui::settings().getUserSettings()->getValue("masterWin"));   // (read first:
                                         // the window's own sizing below must not be taken for the player's)
        setUsingNativeTitleBar(true);
        setContentNonOwned(&view, false);
        setResizable(true, false);
        setResizeLimits(200, 80, 7680, 2000);
        const auto& ds = juce::Desktop::getInstance().getDisplays();
        if (b.getWidth() < 150 || ds.getDisplayForRect(b) == nullptr) {
            b = { 0, 0, 900, 200 };
            if (auto* d = ds.getPrimaryDisplay()) b = b.withPosition(d->userArea.getX() + 60, d->userArea.getY() + 60);
        }
        setBounds(onScreen(b));
        setAlwaysOnTop(true);            // (FLEXOR: "la superposer": above every window, whatever is in front)
        setVisible(true);
        ready = true;
    }
    LBE& ed;
    MasterView view;
    bool ready = false;
    void closeButtonPressed() override { juce::MessageManager::callAsync([s = juce::Component::SafePointer<LBE>(&ed)] { if (s) s->masterFloat(false); }); }
    void moved() override { DocumentWindow::moved(); keep(); }
    void resized() override { DocumentWindow::resized(); keep(); }
    void keep() { if (ready && isOnDesktop() && getWidth() > 100) ui::settings().getUserSettings()->setValue("masterWin", getBounds().toString()); }
};

// ---------------------------------------------------------------------------------------------------- root ---
struct LoafBreakerEditor::Root : Part
{
    explicit Root(LBE& e) : Part(e), header(e), cats(e), tabs(e), wave(e), hero(e), menus(e), seqp(e), song(e), machine(e), pads(e), keys(e), knobs(e), masterBig(e, 1), fscreen(e), bseq(e), view(e)
    {
        for (juce::Component* c : std::initializer_list<juce::Component*> { &header, &cats, &tabs, &wave, &hero, &menus, &seqp, &song, &pads, &keys, &knobs, &masterBig, &fscreen, &bseq, &view, &machine })
            addAndMakeVisible(c);
        setSize(W, H);
        auto box = juce::Rectangle<int>::fromString(ui::settings().getUserSettings()->getValue("machineBox"));
        if (box.getWidth() < 150 || ! juce::Rectangle<int>(0, 0, W, H).contains(box)) box = { W - 196, 466, 180, 196 };
        machine.setBounds(box);
    }
    Header header;
    Categories cats;
    Tabs tabs;
    WavePanel wave;
    SoundHero hero;
    MenuPage menus;
    SeqPanel seqp;
    SongPanel song;
    Machine machine;
    Pads pads;
    KeyPanel keys;
    KnobBar knobs;
    MasterView masterBig;
    FirmScreen fscreen;
    BseqPanel bseq;
    ViewPanel view;
    int viewKind = 0;
    bool screenShown = false, bseqShown = false;
    bool seqShown = false, songShown = false;
    int heroShown = -1;                  // (LBE::heroKind: -1 none, 0 the kick, 1..3 a drum, 9 the break)
    bool padsShown = false;
    // (FLEXOR, 25 Nov 2026: the mockup's A, "c'est la bonne direction"): the header, the domains, the tabs; the sound
    // drawn big (the kick, a drum, or the break); the page's parts as cards; the pads folded to a strip under them
    void resized() override
    {
        // (FLEXOR: "le plein écran n'est pas adapté à un écran 16:9 ... adapté à tous les écrans"): the window's own shape,
        // 1440 x 900 at least, the room past it given to the pictures and cards (wider) and to the menus (taller)
        const int w = getWidth(), h = getHeight();
        header.setBounds(0, 0, w, 86);
        cats.setBounds(0, 86, w, 44);
        tabs.setBounds(0, 130, w, 36);
        seqShown = ed.seqView();
        songShown = ed.songView();
        heroShown = ed.heroKind();
        padsShown = ed.padsOpen;
        ed.proc.tracksWanted = songShown;
        // (4 Dec 2026, FLEXOR's choices on the overhaul page): the K1-K4 bar always (its contexts as the FM-1's); the
        // break's waveform big on LIVE, a strip elsewhere ("une waveform quand même assez visible ... longue"); BRK SEQ
        // its grid; a page with no view of its own the FM-1's screen of it, big, beside its cards
        const juce::String dom(ed.m.dom), tab = ed.m.tab_on >= 0 && ed.m.tab_on < ed.m.ntabs ? juce::String(ed.m.tabs[ed.m.tab_on]) : juce::String();
        const bool live = dom == "LIVE";
        bseqShown = live && tab == "BRK SEQ";
        ed.proc.bseqWanted = bseqShown;
        // the pages with a view of their own, by the firmware's tabs (25 Dec 2026, the new LOAF BREAKER: one row a button):
        // ARP's EFFECTS, KEYS and MOTION, HOME's SPLIT and CHAOS, ENV's DROP
        viewKind = dom == "ARP" ? (tab.startsWith("EFFECTS") ? 2 : tab == "KEYS" ? 1 : tab == "MOTION" ? 3 : 0)
                 : live ? (tab == "CHAOS" ? 4 : tab == "SPLIT" ? 5 : 0)
                 : dom == "SONG" && tab == "DROP" ? 6 : 0;
        if (view.kind != viewKind) { view.kind = viewKind; view.layer = -1; view.serial = 0; }
        ed.proc.viewWanted = viewKind;
        const bool waveBig = heroShown == 9 && live && ! bseqShown && viewKind == 0;   // (a page with its own view needs the room)
        const bool waveStrip = heroShown == 9 && ! waveBig;
        screenShown = heroShown == 9 && ! bseqShown && viewKind == 0 && ! (live && (tab == "PERFORM" || tab.isEmpty())) && dom != "EFFECTS";
        const int kbH = 64;
        const int bottom = (padsShown ? h - 214 : h - 64) - kbH - 6;     // (the menus' foot)
        pads.setBounds(8, padsShown ? h - 210 : h - 56, w - 16, padsShown ? 202 : 48);
        knobs.setBounds(8, pads.getY() - kbH - 6, w - 16, kbH);
        knobs.setVisible(true);
        keys.setBounds(8, knobs.getY() - 132, w - 16, 126);   // (a key's settings, over the menus' foot)
        keys.setVisible(ed.keySel >= 0);
        hero.what = heroShown >= 0 && heroShown <= 3 ? heroShown : 0;
        hero.setVisible(heroShown >= 0 && heroShown <= 3);
        wave.setVisible(heroShown == 9);
        hero.setBounds(8, 174, w - 16, 260);
        const int waveH = waveBig ? 260 : 132;
        wave.setBounds(8, 174, w - 16, waveH);
        const int top = heroShown == 9 ? 174 + waveH + 8 : 444;
        seqp.setVisible(seqShown);
        song.setVisible(songShown);
        menus.setVisible(! seqShown);
        seqp.setBounds(8, 174, w - 16, bottom - 174);
        const int songH = juce::jmax(380, (bottom - 174) * 55 / 100);
        song.setBounds(8, 174, w - 16, songH);
        bseq.setVisible(bseqShown);
        view.setVisible(viewKind != 0 && ! seqShown);
        fscreen.setVisible(screenShown);
        int mx = 8;
        if (bseqShown) {
            const int bh = juce::jmax(250, (bottom - top) * 62 / 100);
            bseq.setBounds(8, top, w - 16, bh);
            menus.setBounds(8, top + bh + 8, w - 16, juce::jmax(90, bottom - top - bh - 8));
        } else if (viewKind != 0 && ! seqShown) {
            const int vt = heroShown == 9 ? top : 174;
            const int bh = viewKind == 1 || viewKind == 5 || viewKind == 6 ? bottom - vt - 70 : juce::jmax(250, (bottom - vt) * 62 / 100);
            view.setBounds(8, vt, w - 16, juce::jmin(bh, bottom - vt - 60));
            menus.setBounds(8, view.getBottom() + 8, w - 16, juce::jmax(60, bottom - view.getBottom() - 8));
        } else if (songShown) menus.setBounds(8, 174 + songH + 8, w - 16, juce::jmax(100, bottom - 174 - songH - 8));
        else if (heroShown < 0) menus.setBounds(8, 174, w - 16, bottom - 174);
        else {
            if (screenShown) {
                const int side = juce::jlimit(220, 520, bottom - top);
                fscreen.setBounds(8, top, side - 24, side);
                mx = 8 + side - 24 + 8;
            }
            menus.setBounds(mx, top, w - 8 - mx, bottom - top);
        }
        (void) waveStrip;
        auto mb = machine.getBounds();           // (the FM-1's screen kept inside)
        if (! getLocalBounds().contains(mb)) machine.setTopLeftPosition(juce::jlimit(0, juce::jmax(0, w - mb.getWidth()), mb.getX()), juce::jlimit(0, juce::jmax(0, h - mb.getHeight()), mb.getY()));
        machine.setVisible(ed.showMachine && ! ed.machineSep);
        masterBig.setBounds(8, 174, w - 16, 260);  // (the Master big: over the page's picture)
        masterBig.setVisible(ed.masterBig);
        if (ed.masterBig) masterBig.toFront(false);
        keys.toFront(false);
        machine.toFront(false);
    }
    void paint(juce::Graphics& g) override { g.fillAll(s().bg); }
    void paintOverChildren(juce::Graphics& g) override
    {
        ui::grain(g, getLocalBounds(), 1.0f);
        ui::vignette(g, getLocalBounds().toFloat());
    }
};

// ------------------------------------------------------------------------------------------------ the editor ---
LoafBreakerEditor::LoafBreakerEditor(LoafBreakerProcessor& p) : AudioProcessorEditor(&p), proc(p)
{
    proc.windowOpen(true);
    showMachine = ui::settings().getUserSettings()->getBoolValue("machine", false);   // (28 Dec 2026: off until asked for, it hid the settings under it)
    machineSep = ui::settings().getUserSettings()->getBoolValue("machineSep", false);
    waveStyleB = juce::jlimit(0, ui::WAVE_N - 1, ui::settings().getUserSettings()->getIntValue("waveStyleB", 0));
    waveStyleM = juce::jlimit(0, ui::WAVE_N - 1, ui::settings().getUserSettings()->getIntValue("waveStyleM", 1));
    waveStyleS = juce::jlimit(0, ui::WAVE_N - 1, ui::settings().getUserSettings()->getIntValue("waveStyleS", 0));
    padsOpen = ui::settings().getUserSettings()->getBoolValue("padsOpen", false);
    root = std::make_unique<Root>(*this);
    addAndMakeVisible(*root);
    msg = std::make_unique<MsgBar>();
    msg->onCancel = [this] { proc.desk.cancel(); };
    addChildComponent(*msg);
    setWantsKeyboardFocus(true);
    setResizable(true, true);
    setResizeLimits(960, 600, 7680, 4320);
    setSize(1200, 750);
    startTimerHz(30);
    deskSeen = proc.desk.serial;
    if (proc.desk.busy()) { --deskSeen; changeListenerCallback(nullptr); }   // (opened again while it goes on)
    proc.desk.addChangeListener(this);
    if (! ui::settings().getUserSettings()->getBoolValue("importAsked", false)
        && juce::SystemStats::getEnvironmentVariable("LOAF_TEST_OPEN", {}).isEmpty())   // (the first opening: the FM-1 in?)
        juce::Timer::callAfterDelay(1800, [self = juce::Component::SafePointer<LoafBreakerEditor>(this)] { if (self) self->importWizard(); });
    if (juce::SystemStats::getEnvironmentVariable("LOAF_TEST_OPEN", {}) == "gestion")   // (tests: the manager at once)
        juce::Timer::callAfterDelay(1500, [this] { openManager(); });
    if (const auto bak = juce::SystemStats::getEnvironmentVariable("LOAF_TEST_IMPORT", {}); bak.isNotEmpty())   // (tests: a .bak imported
        juce::Timer::callAfterDelay(2500, [this, bak] {                                                          // as fm1Action(204) does)
            juce::MemoryBlock img;
            juce::String rep;
            if (juce::File(bak).loadFileAsData(img)) toast(proc.importFm1(img, rep) ? "IMPORTED" : rep);
        });
    if (ui::settings().getUserSettings()->getBoolValue("xMode", false) || juce::SystemStats::getEnvironmentVariable("LOAF_TEST_OPEN", {}) == "x")
        setXMode(true);
    if (juce::SystemStats::getEnvironmentVariable("LOAF_TEST_OPEN", {}) == "playlist")
        juce::Timer::callAfterDelay(1500, [this] { playlistEditor(); });
}

void LoafBreakerEditor::openManager()
{
    if (manager != nullptr) { manager->toFront(true); return; }
    juce::DialogWindow::LaunchOptions o;
    o.content.setOwned(new ExchangeView(proc));
    o.dialogTitle = "LOAF BREAKER - MANAGER (VST, LIBRARY, FM-1)";
    o.dialogBackgroundColour = ui::cur().bg;
    o.escapeKeyTriggersCloseButton = true;
    o.useNativeTitleBar = true;
    o.resizable = false;
    manager = o.launchAsync();
}

// the exchange with the FM-1 (Fm1Desk), whoever started it: said where the window says things, for as long as it lasts
void LoafBreakerEditor::changeListenerCallback(juce::ChangeBroadcaster*)
{
    const auto& d = proc.desk;
    if (deskSeen == d.serial) return;
    deskSeen = d.serial;
    msg->say(d.text, d.percent < 100 ? d.percent : -1, d.failed, d.busy(), d.failed ? 60.0 : 12.0);
}

LoafBreakerEditor::~LoafBreakerEditor()
{
    stopTimer();
    proc.desk.removeChangeListener(this);
    manager.deleteAndZero();
    proc.windowOpen(false);
    machineWin.reset();
    masterWin.reset();
}

void LoafBreakerEditor::relayout() { root->resized(); root->repaint(); }

void LoafBreakerEditor::setXMode(bool on)
{
    ui::settings().getUserSettings()->setValue("xMode", on);
    if (on == (xview != nullptr)) return;
    if (on) {
        xview = makeXMain(*this, [self = juce::Component::SafePointer<LoafBreakerEditor>(this)] { if (self) self->setXMode(false); });
        root->setVisible(false);
        addAndMakeVisible(*xview);
    } else {
        xview.reset();
        root->setVisible(true);
        proc.bseqWanted.store(false);
        modelSerial = 0;                 // (everything read again)
    }
    xMachine = false;
    machineShow();
    resized();
    grabKeyboardFocus();
}

void LoafBreakerEditor::skinned()
{
    root->repaint();
    if (masterWin != nullptr) masterWin->repaint();
    if (xview == nullptr) return;        // (28 Dec 2026: mode X keeps the colours it was made with: made again, its panels open as they were)
    const auto open = xPanels(*xview);
    xview = makeXMain(*this, [self = juce::Component::SafePointer<LoafBreakerEditor>(this)] { if (self) self->setXMode(false); });
    addAndMakeVisible(*xview);
    resized();
    xPanels(*xview, open);
}

void LoafBreakerEditor::masterFloat(bool on)
{
    if (on && masterWin == nullptr) masterWin = std::make_unique<MasterWindow>(*this);
    if (! on) masterWin.reset();
    ui::settings().getUserSettings()->setValue("masterFloat", on);
    root->header.repaint();
}

void LoafBreakerEditor::resized()
{
    if (xview != nullptr) {              // mode X: drawn at XW x XH, scaled to fit, centred
        const float sx = juce::jmin((float) getWidth() / XW, (float) getHeight() / XH);
        xview->setTransform(juce::AffineTransform::scale(sx).translated(((float) getWidth() - XW * sx) * 0.5f, ((float) getHeight() - XH * sx) * 0.5f));
        xview->setBounds(0, 0, XW, XH);
    }
    // the drawing scaled to the window (FLEXOR: "adapté à tous les écrans"): 1440 x 900 or more, its shape the window's
    // (wider: more room across; taller: more for the menus), never bands around it
    const float sc = juce::jmin((float) getWidth() / W, (float) getHeight() / H);
    const int lw = juce::jmax(W, (int) std::floor((float) getWidth() / sc)), lh = juce::jmax(H, (int) std::floor((float) getHeight() / sc));
    root->setTransform(juce::AffineTransform::scale(sc));
    root->setBounds(0, 0, lw, lh);
    root->resized();
    if (msg != nullptr) msg->place(getWidth(), getHeight());
}

void LoafBreakerEditor::paint(juce::Graphics& g) { g.fillAll(ui::cur().bg); }

float LoafBreakerEditor::navGlow(int i) const
{
    const double age = juce::Time::getMillisecondCounterHiRes() - navAt[juce::jlimit(0, 3, i)];
    return navAt[i] <= 0.0 || age > 1200.0 ? 0.0f : (float) juce::jlimit(0.0, 1.0, (1200.0 - age) / 900.0);
}

void LoafBreakerEditor::timerCallback()
{
    proc.macroPoll();                    // (3 Dec 2026: a macro just given a function takes its value)
    proc.idlePump();                     // (no audio running: the firmware runs on all the same)
    if (machineWin != nullptr) {         // the separate preview above the VST (and its DAW) while they are in front,
                                         // not above the other applications
        const bool fg = juce::Process::isForegroundProcess();
        if (fg != machineWin->isAlwaysOnTop())
            machineWin->setAlwaysOnTop(fg);
    }
    root->cats.hist.tick();
    msg->tick();
    {                                    // the FM-1 as the controller: its state said, its hands on the pads
        const int cs = proc.controllerState();
        if (cs != ctlShown) {
            if (cs == 2) toast(proc.bufferMs() > 6.0
                                   ? "FM-1 CONNECTED - AUDIO BUFFER " + juce::String(proc.bufferSize()) + " (" + juce::String(proc.bufferMs(), 1) + " MS): LOWER IT FOR LESS LATENCY"
                                   : juce::String(juce::CharPointer_UTF8("FM-1 CONTROLLER: CONNECTED")));
            else if (cs == 1 && ctlShown == 2) toast(juce::CharPointer_UTF8("FM-1 CONTROLLER: LOST (UNPLUGGED?)"));
            else if (cs == 1) toast(juce::CharPointer_UTF8("FM-1 CONTROLLER: WAITING FOR THE FM-1"));
            ctlShown = cs;
            root->header.repaint();
        }
        const uint64_t h = (uint64_t) proc.fm1Keys() | (uint64_t) proc.fm1Buttons() << 32;
        if (h != ctlHeld) {
            const uint64_t down = h & ~ctlHeld;
            ctlHeld = h;
            root->pads.repaint();
            if (keySel >= 0 && down) {           // (a key's settings shown: a key pressed on the FM-1 shows its own)
                static const int W[16] = { 0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26 }, B[11] = { 1, 3, 5, 8, 10, 13, 15, 17, 20, 22, 25 };
                for (int i = 0; i < 16; ++i) if (down >> W[i] & 1u) selectKey(0, i);
                for (int i = 0; i < 11; ++i) if (down >> B[i] & 1u) selectKey(1, i);
                if (down >> (32 + LB_REC) & 1u) selectKey(1, 11);
            }
        }
    }
    if (masterWin != nullptr) masterWin->view.repaint();
    if (xview != nullptr) {              // (mode X: its own window, nothing of root's but the FM-1's screen in a window of its own)
        if (machineWin) { root->machine.update(); machineWin->view.repaint(); }
        xTick(*xview);
        return;
    }
    if (keySel >= 0 && proc.keyKnobsIfNew(kkSerial, kk)) root->keys.repaint();
    root->header.master.repaint();               // (the Master's waveform: 30 a second, wherever it is)
    if (masterBig) root->masterBig.repaint();
    root->knobs.update();                        // (4 Dec 2026: always, the FM-1's foot as it is)
    {                                            // (the glows and the FM-1's banner fading)
        const double t = juce::Time::getMillisecondCounterHiRes();
        if (t - navAt[0] < 1300.0) root->cats.repaint();
        if (t - navAt[1] < 1300.0 || t - navAt[0] < 1300.0) root->tabs.repaint();
        if (t - navAt[2] < 1300.0) root->menus.repaint();
    }
    if (root->screenShown) root->fscreen.update();
    if (root->bseqShown && proc.bseqIfNew(root->bseq.serial, root->bseq.q)) root->bseq.repaint();
    if (root->viewKind != 0 && proc.viewIfNew(root->view.serial, root->view.v)) root->view.repaint();
    const double nowMs = juce::Time::getMillisecondCounterHiRes();
    const lb_model_t before = m;
    const bool firstModel = modelSerial == 0;
    if (proc.modelIfNew(modelSerial, m)) {
        {                                        // where a move landed: the domain, the tab, the part (any hand)
            if (juce::String(before.dom) != m.dom) navAt[0] = nowMs;
            if (before.tab_on != m.tab_on || juce::String(before.dom) != m.dom) navAt[1] = nowMs;
            if (juce::String(before.part) != m.part) navAt[2] = nowMs;
        }
        lb_model_t was = before;                 // (28 Dec 2026: the music's place alone moved: the break's wave and the pads, not the whole window)
        was.step = m.step, was.bar16 = m.bar16, was.slice = m.slice, was.pos = m.pos, was.ch_at = m.ch_at;
        if (before.step != m.step || before.slice != m.slice || before.ch_at != m.ch_at) root->wave.repaint();
        if (before.slice != m.slice) root->pads.repaint();
        if (firstModel || std::memcmp(&was, &m, sizeof m) != 0) {
            root->header.repaint();
            root->cats.repaint();
            root->tabs.repaint();
            root->pads.repaint();
            root->wave.repaint();
            root->hero.repaint();
            if (ui::fm1SkinIs(m.skin)) root->repaint();   // (the VST follows the FM-1's skin: it changed)
            if (juce::String(m.dom) != lastDom) { lastDom = m.dom; opts.clear(); asked.clear(); }   // (another domain: its lists looked at again)
        }
    }
    if (modelSerial != 0) {              // (looked at each time: a view may be another by a click here)
        const juce::String lk = juce::String(m.dom) + "|" + (m.tab_on >= 0 && m.tab_on < m.ntabs ? juce::String(m.tabs[m.tab_on]) : juce::String());
        if (seqView() != root->seqShown || songView() != root->songShown || heroKind() != root->heroShown || lk != layoutKey) { layoutKey = lk; root->resized(); }
    }
    // a source asked for (SOUNDS: KICK, DRUMS, BREAK): EDIT (again: KICK > DRUMS > BREAK > KICK) until it is the one, a
    // press every 250 ms (27 Nov 2026, FLEXOR: "sur drum je clique sur kick, ça va sur break": DRUMS to KICK takes two)
    // a drum asked for on the DRUMS card: the drums' pages first, then their tabs, SNARE HAT CLAP (25 Dec 2026)
    if (pendingDrum > 0) {
        const double now = juce::Time::getMillisecondCounterHiRes();
        if ((juce::String(m.label) == "DRUMS" && m.drum == pendingDrum) || drumTries >= 4) pendingDrum = 0;
        else if (now >= drumNext) {
            ++drumTries;
            drumNext = now + 250.0;
            if (juce::String(m.label) == "DRUMS") turn(LB_SELECT, pendingDrum - m.drum);
            else tap(LB_EDIT);
        }
    }
    if (pendingSource.isNotEmpty()) {
        const double now = juce::Time::getMillisecondCounterHiRes();
        if (juce::String(m.label) == pendingSource || sourceTries >= 4) pendingSource.clear();
        else if (now >= sourceNext) {
            ++sourceTries;
            sourceNext = now + 250.0;
            tap(LB_EDIT);
        }
    }
    if (proc.waveIfNew(waveSerial, wave)) {
        root->wave.repaint();
        root->seqp.repaint();
    }
    if (proc.partsIfNew(partsSerial, parts))
        root->menus.content.update();
    {                                    // the sound's picture: wanted while it is shown, its view's columns and time
        const int hk = heroKind();
        if (hk >= 0 && hk <= 3) {
            proc.picWant(hk, root->hero.ms(), juce::jmax(200, (int) root->hero.WW));
            if (proc.picIfNew(picSerial, pic)) root->hero.repaint();
        } else
            proc.picWant(-1, 0, 0);
    }
    // the answers awaited: each setting's values
    for (auto it = asked.begin(); it != asked.end();) {
        lb_opts_t* o = optBuf.get();
        if (! proc.takeOptions(it->first, *o)) { ++it; continue; }
        if (o->n > 0) {
            Opts v;
            for (int i = 0; i < o->n; ++i) v.v.add(juce::String(o->v[i]));
            v.wrap = o->wrap != 0;
            v.more = o->more != 0;
            if (v.wrap && v.v.size() > 2) {   // (a list that goes round starts where the FM-1 is: shown from its natural
                                              // first, 909, or number 1)
                int at = -1;
                for (int i = 0; i < v.v.size() && at < 0; ++i)
                    if (v.v[i].trim() == "909" || v.v[i].trim().endsWith(" 1") || v.v[i].trim() == "1") at = i;
                if (at > 0) {
                    juce::StringArray r;
                    for (int i = 0; i < v.v.size(); ++i) r.add(v.v[(at + i) % v.v.size()]);
                    v.v = r;
                }
            }
            opts[it->second] = v;
        }
        it = asked.erase(it);
        root->menus.content.update();
    }
    if (songView() && ! root->song.busy() && proc.tracksIfNew(tracksSerial, root->song.tr)) root->song.repaint();
    if (seqView()) {
        if (proc.seqIfNew(seqSerial, seq)) root->seqp.repaint();
        if (proc.patternsIfNew(patsSerial, pats)) root->seqp.repaint();
    } else if (songView() && proc.patternsIfNew(patsSerial, pats))
        root->song.repaint();                    // (the blocks' pictures)
    float l, r;
    proc.meters(l, r);
    root->header.meters(l, r);
    {                                    // (28 Dec 2026: what the header shows besides the settings, for they are told only when they change)
        const int say = proc.dawState() * 2 + (juce::Time::getMillisecondCounterHiRes() < toastUntil ? 1 : 0);
        if (say != headerSaid) { headerSaid = say; root->header.repaint(); }
        if (m.ch_n > 0 && m.ch_drop >= 0 && lastDom == "LIVE") root->wave.repaint();   // (where a drop goes, blinking)
    }
    if (showMachine) {
        root->machine.update();
        if (machineSep && ! machineWin) machineShow();
        if (machineWin) machineWin->view.repaint();
    }
    if (! masterOnce) {                          // (the Master's own window as it was left)
        masterOnce = true;
        if (ui::settings().getUserSettings()->getBoolValue("masterFloat", false)) masterFloat(true);
    }
}

juce::String LoafBreakerEditor::pageKey() const
{
    return juce::String(m.dom) + "|" + m.label + "|" + (m.tab_on >= 0 && m.tab_on < m.ntabs ? juce::String(m.tabs[m.tab_on]) : juce::String());
}
juce::String LoafBreakerEditor::optKey(const lb_part_t& p, int knob) const { return pageKey() + "|" + p.part + "|" + p.kname[knob & 3]; }
void LoafBreakerEditor::wantOptions(int part, int knob)
{
    if (part < 0 || part >= (int) parts.parts.size()) return;
    const auto& p = parts.parts[(size_t) part];
    const auto key = optKey(p, knob);
    for (auto& a : asked) if (a.second == key) return;
    if (asked.size() >= 12) return;
    const int id = proc.askOptions(part, knob, p.part, p.kname[knob & 3]);
    if (id > 0) asked[id] = key;
}
int LoafBreakerEditor::heroKind() const
{
    const juce::String d(m.dom), l(m.label);
    if (seqView()) return -1;
    if (songView()) return -1;
    if (d == "SOUNDS" && l == "KICK")    // (the firmware's 0.9.131 KICK › MORE › CPU draws its stages' table in the kick's
        return juce::String(m.part) == "CPU" ? 9 : 0;   // place: the FM-1's screen of it, as a page with no view of its own)
    if (d == "SOUNDS" && l == "DRUMS") return juce::jlimit(1, 3, m.drum);   // (the firmware's 0.9.102: its tabs its sections)
    return 9;
}
void LoafBreakerEditor::togglePads()
{
    padsOpen = ! padsOpen;
    ui::settings().getUserSettings()->setValue("padsOpen", padsOpen);
    root->resized();
    root->repaint();
}
bool LoafBreakerEditor::songView() const
{
    if (juce::String(m.dom) != "SONG") return false;
    return m.tab_on >= 0 && m.tab_on < m.ntabs && juce::String(m.tabs[m.tab_on]) == "CHAIN";   // (ENV › CHAIN: TRACKS before)
}
bool LoafBreakerEditor::seqView() const
{
    if (juce::String(m.dom) != "PATTERN") return false;
    return m.tab_on < 1 || m.tab_on >= m.ntabs || juce::String(m.tabs[m.tab_on]) == "PATTERN";   // (SEQ's other tab, KICK KEYS: its cards)
}
// PERSO: each of the skin's nine colours picked (the one in use to start from)
struct PersoEditor : juce::Component, juce::ChangeListener
{
    explicit PersoEditor(std::function<void()> changed) : onChange(std::move(changed))
    {
        k = ui::cur();
        sel.setCurrentColour(*field(0), juce::dontSendNotification);
        sel.addChangeListener(this);
        addAndMakeVisible(sel);
        setSize(560, 380);
    }
    std::function<void()> onChange;
    ui::Skin k;
    int pick = 0;
    juce::ColourSelector sel { juce::ColourSelector::showColourspace | juce::ColourSelector::showSliders | juce::ColourSelector::showColourAtTop };
    static constexpr int N = 9;
    juce::Colour* field(int i) { juce::Colour* f[N] = { &k.bg, &k.panel, &k.panel2, &k.line, &k.ink, &k.dim, &k.accent, &k.hot, &k.white }; return f[i]; }
    static const char* label(int i) { static const char* L[N] = { "BACKGROUND", "PANELS", "CELLS (EMPTY STEPS)", "LINES", "TEXT", "LABELS", "ACCENT (STEPS ON)", "BRIGHT (LANE PICKED)", "WHITE (PLAYHEAD)" }; return L[i]; }
    juce::Rectangle<int> row(int i) const { return { 10, 10 + i * 40, 220, 34 }; }
    void resized() override { sel.setBounds(240, 10, 310, 360); }
    void paint(juce::Graphics& g) override
    {
        g.fillAll(k.bg);
        for (int i = 0; i < N; ++i) {
            auto r = row(i);
            g.setColour(*field(i));
            g.fillRect(r.removeFromLeft(34));
            g.setColour(i == pick ? k.hot : k.line);
            g.drawRect(row(i), i == pick ? 2 : 1);
            g.setColour(k.ink);
            g.setFont(ui::label(13.0f));
            g.drawText(label(i), r.reduced(8, 0), juce::Justification::centredLeft);
        }
    }
    void mouseDown(const juce::MouseEvent& e) override
    {
        for (int i = 0; i < N; ++i)
            if (row(i).contains(e.getPosition())) { pick = i; sel.setCurrentColour(*field(i), juce::dontSendNotification); repaint(); }
    }
    void changeListenerCallback(juce::ChangeBroadcaster*) override
    {
        *field(pick) = sel.getCurrentColour();
        ui::setPerso(k);
        ui::setSkin(ui::persoIndex());
        repaint();
        if (onChange) onChange();
    }
};

void LoafBreakerEditor::persoEditor()
{
    juce::Component::SafePointer<LoafBreakerEditor> self(this);
    juce::DialogWindow::LaunchOptions o;
    o.content.setOwned(new PersoEditor([self, n = std::make_shared<int>(0)] {
        if (! self) return;
        self->root->repaint();
        if (self->xview != nullptr) juce::Timer::callAfterDelay(250, [self, n, k = ++*n] { if (self && k == *n) self->skinned(); });   // (made again once the colour stands still)
    }));
    o.dialogTitle = "LOAF BREAKER - CUSTOM SKIN";
    o.dialogBackgroundColour = ui::cur().bg;
    o.escapeKeyTriggersCloseButton = true;
    o.useNativeTitleBar = true;
    o.resizable = false;
    o.launchAsync();
}

// the breaks by category, as the site's BREAKS page has them (breaks.index): a click plays it (at the next bar); the
// playlist's own submenu; this break added to it; the playlist edited
void LoafBreakerEditor::breakMenu()
{
    const auto all = proc.breaks();
    const int now = proc.breakNow();
    static const char* ORDER[5] = { "FLEXOR", "CYBERWORM AMENS", "HUGE AMEN PACK", "CLASSICS", "MY BREAKS" };
    juce::PopupMenu m;
    auto pl = proc.playlist();
    juce::PopupMenu plm;
    for (int k = 0; k < pl.size(); ++k)
        for (int i = 0; i < (int) all.size(); ++i)
            if (all[(size_t) i].name == pl[k]) { plm.addItem(1 + i, juce::String(k + 1) + ".  " + pl[k], true, i == now); break; }
    m.addSectionHeader("BREAKS  (" + juce::String((int) all.size()) + ")");
    for (auto* cat : ORDER) {
        juce::PopupMenu sub;
        int n = 0;
        for (int i = 0; i < (int) all.size(); ++i)
            if (all[(size_t) i].cat == cat) {
                const auto& b = all[(size_t) i];
                sub.addItem(1 + i, b.name + (b.title.isNotEmpty() ? "   -   " + b.title : juce::String()) + (pl.contains(b.name) ? "   [P]" : ""), true, i == now);
                n++;
            }
        if (n) m.addSubMenu(juce::String(cat) + "  (" + juce::String(n) + ")", sub, true, juce::Image(), now >= 0 && now < (int) all.size() && all[(size_t) now].cat == cat);
    }
    m.addSeparator();
    m.addSubMenu("PLAYLIST (" + juce::String(pl.size()) + ")", plm, pl.size() > 0);
    if (now >= 0 && now < (int) all.size()) {
        const auto name = all[(size_t) now].name;
        if (! pl.contains(name)) m.addItem(9001, "Add " + name + " to the playlist");
        else m.addItem(9002, "Remove " + name + " from the playlist");
    }
    m.addItem(9003, "Manage the playlist (order, additions)...");
    juce::Component::SafePointer<LoafBreakerEditor> self(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&root->header).withMaximumNumColumns(1), [self, all, now](int r) {
        if (! self || r == 0) return;
        auto pl2 = self->proc.playlist();
        if (r == 9001 && now >= 0) { pl2.add(all[(size_t) now].name); self->proc.setPlaylist(pl2); }
        else if (r == 9002 && now >= 0) { pl2.removeString(all[(size_t) now].name); self->proc.setPlaylist(pl2); }
        else if (r == 9003) self->playlistEditor();
        else if (r >= 1 && r <= (int) all.size()) self->proc.breakGo(r - 1);
        self->root->header.repaint();
    });
}

// the playlist: its breaks in their order (drag a row to move it), x takes one out, + adds from the categories
struct PlaylistEditor : juce::Component
{
    explicit PlaylistEditor(LoafBreakerProcessor& p) : proc(p) { list = proc.playlist(); setSize(460, 560); }
    LoafBreakerProcessor& proc;
    juce::StringArray list;
    int drag = -1, hover = -1, top = 0;
    static constexpr int ROWS = 18;
    juce::Rectangle<int> row(int i) const { return { 12, 56 + i * 26, getWidth() - 24, 24 }; }
    juce::Rectangle<int> addBtn() const { return { 12, 12, 200, 32 }; }
    juce::Rectangle<int> clearBtn() const { return { 220, 12, 110, 32 }; }
    void save() { proc.setPlaylist(list); repaint(); }
    void paint(juce::Graphics& g) override
    {
        const auto& sk = ui::cur();
        g.fillAll(sk.bg);
        ui::button(g, addBtn().toFloat(), "+ ADD BREAKS", false, false, 12.0f);
        ui::button(g, clearBtn().toFloat(), "CLEAR ALL", false, false, 12.0f);
        g.setColour(sk.dim);
        g.setFont(ui::label(11.0f));
        g.drawText("Drag a row: move it.  x: remove it.  < > at the top: the break before, after.", 12, getHeight() - 26, getWidth() - 24, 18, juce::Justification::centredLeft);
        for (int i = 0; i < ROWS && top + i < list.size(); ++i) {
            const int k = top + i;
            auto r = row(i);
            g.setColour(k == drag ? sk.accent : k == hover ? sk.panel2.brighter(0.08f) : sk.panel2);
            g.fillRect(r);
            g.setColour(k == drag ? sk.bg : sk.ink);
            g.setFont(ui::value(15.0f));
            g.drawText(juce::String(k + 1) + ".", r.withWidth(36).translated(6, 0), juce::Justification::centredLeft);
            g.setFont(ui::label(13.0f));
            g.drawText(list[k], r.withTrimmedLeft(44), juce::Justification::centredLeft);
            g.setColour(sk.dim);
            g.drawText("x", r.withLeft(r.getRight() - 24), juce::Justification::centred);
        }
        if (list.isEmpty()) {
            g.setColour(sk.dim);
            g.setFont(ui::label(14.0f));
            g.drawText("Empty: < > go through every break.", getLocalBounds(), juce::Justification::centred);
        }
    }
    int at(juce::Point<int> p) const { for (int i = 0; i < ROWS; ++i) if (row(i).contains(p) && top + i < list.size()) return top + i; return -1; }
    void mouseMove(const juce::MouseEvent& e) override { hover = at(e.getPosition()); repaint(); }
    void mouseDown(const juce::MouseEvent& e) override
    {
        if (addBtn().contains(e.getPosition())) { addMenu(); return; }
        if (clearBtn().contains(e.getPosition())) { list.clear(); save(); return; }
        const int k = at(e.getPosition());
        if (k < 0) return;
        if (e.x > row(0).getRight() - 24) { list.remove(k); save(); return; }
        drag = k;
        repaint();
    }
    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (drag < 0) return;
        const int k = juce::jlimit(0, list.size() - 1, top + (e.y - 56) / 26);
        if (k != drag) { list.move(drag, k); drag = k; repaint(); }
    }
    void mouseUp(const juce::MouseEvent&) override { if (drag >= 0) { drag = -1; save(); } }
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& w) override
    {
        top = juce::jlimit(0, juce::jmax(0, list.size() - ROWS), top + (w.deltaY < 0 ? 2 : -2));
        repaint();
    }
    void addMenu()
    {
        const auto all = proc.breaks();
        static const char* ORDER[5] = { "FLEXOR", "CYBERWORM AMENS", "HUGE AMEN PACK", "CLASSICS", "MY BREAKS" };
        juce::PopupMenu m;
        for (int c = 0; c < 5; ++c) {
            juce::PopupMenu sub;
            int n = 0;
            sub.addItem(10000 + c, "ALL (" + juce::String(ORDER[c]) + ")");
            sub.addSeparator();
            for (int i = 0; i < (int) all.size(); ++i)
                if (all[(size_t) i].cat == ORDER[c]) { sub.addItem(1 + i, all[(size_t) i].name, ! list.contains(all[(size_t) i].name)); n++; }
            if (n) m.addSubMenu(ORDER[c], sub);
        }
        juce::Component::SafePointer<PlaylistEditor> self(this);
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this), [self, all](int r) {
            if (! self || r == 0) return;
            if (r >= 10000) {
                for (auto& b : all) if (b.cat == ORDER[r - 10000] && ! self->list.contains(b.name)) self->list.add(b.name);
            } else if (r <= (int) all.size())
                self->list.addIfNotAlreadyThere(all[(size_t) r - 1].name);
            self->save();
        });
    }
};

void LoafBreakerEditor::playlistEditor()
{
    juce::DialogWindow::LaunchOptions o;
    o.content.setOwned(new PlaylistEditor(proc));
    o.dialogTitle = "LOAF BREAKER - BREAK PLAYLIST";
    o.dialogBackgroundColour = ui::cur().bg;
    o.escapeKeyTriggersCloseButton = true;
    o.useNativeTitleBar = true;
    o.resizable = false;
    o.launchAsync();
}

// full screen (FLEXOR: "un mode fullscreen et borderless fullscreen"). The Standalone: 1 the true full screen (the
// whole monitor, the taskbar under it: kiosk mode), 2 borderless (a window without its bar, the monitor's size); ESC or
// the same key again: back to the window as it was. In a DAW the plugin's window is the host's: the plugin grows to
// the screen instead (its bar stays the host's)
void LoafBreakerEditor::screenMode(int mode)
{
    auto* top = getTopLevelComponent();
    auto* dw = findParentComponentOfClass<juce::DocumentWindow>();
    const bool standalone = proc.wrapperType == juce::AudioProcessor::wrapperType_Standalone && dw != nullptr;
    if (mode == screen) mode = 0;            // (the same again: back)
    auto& desk = juce::Desktop::getInstance();
    const auto* disp = desk.getDisplays().getDisplayForRect(top->getScreenBounds());
    if (! standalone) {                      // (a DAW's window: as big as the screen allows, or back)
        if (mode && disp) {
            windowBounds = getBounds();
            const auto area = disp->userArea.reduced(10, 40);
            setSize(area.getWidth(), area.getHeight());   // (the screen's shape: the drawing follows it)
        } else if (! windowBounds.isEmpty())
            setSize(windowBounds.getWidth(), windowBounds.getHeight());
        screen = mode;
        toast(mode ? "ENLARGED (ESC: BACK)" : "WINDOW");
        return;
    }
    if (screen == 0) {                       // (leaving the window: its place kept)
        windowBounds = dw->getBounds();
        titleH = dw->getTitleBarHeight();
        nativeBar = dw->isUsingNativeTitleBar();
    }
    if (desk.getKioskModeComponent() != nullptr) desk.setKioskModeComponent(nullptr, false);
    if (dw->isFullScreen()) dw->setFullScreen(false);   // (an older maximise, the OS's own)
    if (mode == 3 && disp) {                 // (FLEXOR: "plein écran avec bordure": the window over the screen's usable
                                             // area, its bar kept; 26 Nov 2026, FLEXOR: "pas a l'echelle et le bas va un
                                             // peu plus bas": the OS's maximise ran under the taskbar, so the window is
                                             // set to the area itself, its native frame inside it)
        dw->setUsingNativeTitleBar(nativeBar);
        dw->setTitleBarHeight(titleH > 0 ? titleH : 26);
        auto area = disp->userArea;
        if (auto* peer = dw->getPeer())
            if (const auto fr = peer->getFrameSizeIfPresent())
                area = fr->subtractedFrom(area);
        dw->setBounds(area);
    } else if (mode == 1) {
        dw->setUsingNativeTitleBar(false);
        dw->setTitleBarHeight(0);
        desk.setKioskModeComponent(dw, false);
    } else if (mode == 2 && disp) {
        dw->setUsingNativeTitleBar(false);
        dw->setTitleBarHeight(0);
        dw->setBounds(disp->totalArea);
    } else {
        dw->setUsingNativeTitleBar(nativeBar);
        dw->setTitleBarHeight(titleH > 0 ? titleH : 26);
        if (! windowBounds.isEmpty()) dw->setBounds(windowBounds);
    }
    screen = mode;
    toast(mode == 1 ? "FULL SCREEN (ESC: BACK)" : mode == 2 ? "BORDERLESS FULL SCREEN (ESC: BACK)" : mode == 3 ? "ENLARGED, WITH ITS BORDER" : "WINDOW");
    grabKeyboardFocus();
}

void LoafBreakerEditor::toggleMachine()
{
    if (xview != nullptr && ! (showMachine && machineSep)) {   // (28 Dec 2026: mode X has no place for it, the key did nothing: in a window of its own)
        xMachine = ! xMachine;
        machineShow();
        return;
    }
    showMachine = ! showMachine;
    ui::settings().getUserSettings()->setValue("machine", showMachine);
    machineShow();
}

// the FM-1's screen in the editor (a floating box) or in a window of its own
void LoafBreakerEditor::selectKey(int black, int i)
{
    const int k = black < 0 ? -1 : black * 32 + i;
    keySel = k == keySel && ! proc.controller() ? -1 : k;   // (the same key again: closed; but following the FM-1, kept)
    proc.keyKnobsWant(keySel < 0 ? -1 : keySel >> 5, keySel & 31);
    std::memset(&kk, 0, sizeof kk);
    root->resized();
    root->keys.repaint();
}

void LoafBreakerEditor::setWaveStyle(bool sound, int st)
{
    st = juce::jlimit(0, ui::WAVE_N - 1, st);
    (sound ? waveStyleS : waveStyleB) = st;
    ui::settings().getUserSettings()->setValue(sound ? "waveStyleS" : "waveStyleB", st);
    root->repaint();
}

void LoafBreakerEditor::machineSeparate(bool sep)
{
    machineSep = sep;
    showMachine = true;
    ui::settings().getUserSettings()->setValue("machine", true);
    ui::settings().getUserSettings()->setValue("machineSep", sep);
    machineShow();
}

void LoafBreakerEditor::machineShow()
{
    if ((showMachine && machineSep) || (xview != nullptr && xMachine)) {
        if (! machineWin) machineWin = std::make_unique<MachineWindow>(*this, root->machine.screen);
    } else
        machineWin.reset();
    root->resized();
    root->repaint();
}

void LoafBreakerEditor::tap(int b)
{
    proc.send(LoafBreakerProcessor::CmdButton, b, 1);
    juce::Component::SafePointer<LoafBreakerEditor> self(this);
    juce::Timer::callAfterDelay(60, [self, b] { if (self) self->proc.send(LoafBreakerProcessor::CmdButton, b, 0); });
}
void LoafBreakerEditor::hold(int b, bool d) { proc.send(LoafBreakerProcessor::CmdButton, b, d ? 1 : 0); }
void LoafBreakerEditor::turn(int e, int n) { if (n) proc.send(LoafBreakerProcessor::CmdTurn, e, n); }
void LoafBreakerEditor::key(bool black, int i, bool d)
{
    const int k = proc.keyIndex(black, i);
    if (k >= 0) proc.send(LoafBreakerProcessor::CmdKey, k, d ? 100 : 0);
}
void LoafBreakerEditor::goDomain(int d)
{
    if (juce::String(m.dom) != DOMS[d].name) tap(DOMS[d].button);
}
void LoafBreakerEditor::goSource(const juce::String& label)
{
    if (juce::String(m.dom) != "SOUNDS") tap(LB_EDIT);
    if (juce::String(m.label) == label) return;
    pendingSource = label;
    sourceTries = 0;
    sourceNext = juce::Time::getMillisecondCounterHiRes() + 150.0;   // (after the EDIT above, if any)
}
void LoafBreakerEditor::toast(const juce::String& t, double seconds)
{
    if (juce::GlyphArrangement::getStringWidth(ui::labelBold(14.0f), t) > 268.0f) { msg->say(t, -1, false, false, seconds + 2.0); return; }
    toastText = t;
    toastUntil = juce::Time::getMillisecondCounterHiRes() + seconds * 1000.0;
    root->header.repaint();
}

static juce::File presetDir()            // (3 Dec 2026) Documents/LOAF BREAKER/Presets, beside the kicks' library
{
    return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("LOAF BREAKER").getChildFile("Presets");
}

void LoafBreakerEditor::menu()
{
    juce::PopupMenu skins, fm1Skins;
    for (int i = 0; i < ui::fm1First(); ++i) skins.addItem(100 + i, ui::skin(i).name, true, i == ui::curIndex());
    skins.addSeparator();
    skins.addItem(99, "AS THE FM-1 (its SETUP)", true, ui::curIndex() == ui::FOLLOW_FM1);
    for (int i = ui::fm1First(); i < ui::persoIndex(); ++i) fm1Skins.addItem(100 + i, ui::skin(i).name, true, i == ui::curIndex());
    skins.addSubMenu("The FM-1's 24", fm1Skins);
    skins.addSeparator();
    skins.addItem(100 + ui::persoIndex(), "CUSTOM", true, ui::persoIndex() == ui::curIndex());
    skins.addItem(98, "Set CUSTOM (color by color)...");
    juce::PopupMenu fm1;
    fm1.addItem(206, juce::CharPointer_UTF8("Play the VST with the FM-1 (controller, USB)"), true, proc.controller());
    fm1.addItem(207, "   Audio buffer: " + juce::String(proc.bufferSize()) + " samples, " + juce::String(proc.bufferMs(), 1)
                         + " ms" + (proc.wrapperType == juce::AudioProcessor::wrapperType_Standalone ? "  (Options > Audio: Windows Audio Low Latency or Exclusive, 128)" : "  (the DAW's audio settings)"), false);
    fm1.addSeparator();
    fm1.addItem(205, "MANAGER: kicks, patterns, tracks, library...");
    fm1.addSeparator();
    fm1.addItem(201, "Send everything to the FM-1");
    fm1.addItem(202, "Get everything from the FM-1");
    fm1.addItem(203, "Export an FM-1 backup (.bak)...");
    fm1.addItem(204, "Import an FM-1 backup (.bak)...");
    fm1.addSeparator();
    {                                    // (28 Dec 2026) every FM-1 read is kept: what it had, sent back to it as it was
        juce::PopupMenu was;
        copyList = Fm1Desk::copies();
        for (int i = 0; i < copyList.size() && i < 20; ++i)
            was.addItem(2900 + i, Fm1Desk::when(copyList[i]), ! proc.desk.busy());
        if (copyList.isEmpty()) was.addItem(2999, "(none yet: one is kept each time the FM-1 is read)", false);
        was.addSeparator();
        was.addItem(208, "Open the folder of the copies");
        fm1.addSubMenu("Put back what the FM-1 had", was);
    }
    juce::PopupMenu mm;
    mm.addItem(210, "IMPORT MY FM-1 (USB or .bak)...");
    mm.addItem(3, "MANAGER: VST, kick library, FM-1...");
    mm.addItem(70, "MODE X (VST-X design)", true, xview != nullptr);
    mm.addSeparator();
    mm.addSubMenu("Skin", skins);
    mm.addItem(1, "Keyboard (keys)...");
    {
        juce::PopupMenu ap;
        ap.addItem(2, "Show", true, showMachine);
        ap.addSeparator();
        ap.addItem(53, "In the window (floating frame)", true, showMachine && ! machineSep);
        ap.addItem(54, "In a separate window", true, showMachine && machineSep);
        mm.addSubMenu("FM-1 preview", ap);
    }
    {
        const bool standalone = proc.wrapperType == juce::AudioProcessor::wrapperType_Standalone;
        juce::PopupMenu sm;
        if (standalone) {
            sm.addItem(53 + 100, "Enlarge, with border  (the button at the top)", true, screen == 3);
            sm.addItem(51, "Full screen  (F11)", true, screen == 1);
            sm.addItem(52, "Borderless full screen  (SHIFT+F11)", true, screen == 2);
        } else
            sm.addItem(51, "Enlarge to the whole screen  (F11)", true, screen != 0);
        sm.addItem(50, "Window  (ESC)", screen != 0, screen == 0);
        mm.addSubMenu("Display", sm);
    }
    juce::Array<juce::File> presetFiles;   // (3 Dec 2026) the presets: the whole VST (its kicks, patterns, tracks, the
    {                                      // macros...) a file each in Documents/LOAF BREAKER/Presets and its folders
        const auto dir = presetDir();
        presetFiles = dir.findChildFiles(juce::File::findFiles, true, "*.lbpreset");
        presetFiles.sort();
        juce::PopupMenu pr;
        pr.addItem(60, "Save the preset...");
        pr.addItem(61, "Open the presets folder");
        pr.addSeparator();
        std::map<juce::String, juce::PopupMenu> folders;
        for (int i = 0; i < presetFiles.size() && i < 800; ++i) {   // (2000-2799)
            const auto rel = presetFiles[i].getParentDirectory().getRelativePathFrom(dir);
            auto& m = rel == "." ? pr : folders[rel];
            m.addItem(2000 + i, presetFiles[i].getFileNameWithoutExtension());
        }
        for (auto& f : folders) pr.addSubMenu(f.first, f.second);
        if (presetFiles.isEmpty()) pr.addItem(62, "(no preset yet)", false);
        mm.addSubMenu("Presets", pr);
    }
    {                                    // (3 Dec 2026, FLEXOR: "met tout") the macros the DAW automates
        juce::PopupMenu mac;
        for (int i = 0; i < LoafBreakerProcessor::NMACRO; ++i) {
            const int fn = proc.macroFn[i].load();
            juce::PopupMenu one;
            one.addItem(1000 + i * 100, "None", true, fn < 0);
            one.addSeparator();
            for (int f = 0; f < proc.skNames.size(); ++f)
                one.addItem(1000 + i * 100 + 1 + f, proc.skNames[f], true, fn == f);
            mac.addSubMenu("MACRO " + juce::String(i + 1) + " :  " + (fn >= 0 && fn < proc.skNames.size() ? proc.skNames[fn] : juce::String("-")), one);
        }
        mac.addSeparator();
        mac.addItem(999, "The 8 macros are automated in the DAW (MACRO 1-8)", false);
        mm.addSubMenu("Macros (automation)", mac);
    }
    mm.addSeparator();
    mm.addSubMenu("FM-1 machine", fm1);
    presetList = presetFiles;
    juce::Component::SafePointer<LoafBreakerEditor> self(this);
    mm.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&root->header), [self](int r) {
        if (! self || r == 0) return;
        if (r >= 2900 && r - 2900 < self->copyList.size()) { self->proc.desk.sendFile(self->copyList[r - 2900]); return; }
        if (r == 208) { Fm1Desk::backups().createDirectory(); Fm1Desk::backups().startAsProcess(); return; }
        if (r >= 2000 && r < 2800 && r - 2000 < self->presetList.size()) {   // a preset: the VST as it was saved
            juce::MemoryBlock b;
            if (self->presetList[r - 2000].loadFileAsData(b)) {
                const auto nm = self->presetList[r - 2000].getFileNameWithoutExtension();
                self->toast(self->proc.openProject(b, "PRESET " + nm) ? "PRESET: " + nm : juce::String("THIS FILE IS NOT A PRESET"));
            }
            return;
        }
        if (r == 61) { presetDir().createDirectory(); presetDir().startAsProcess(); return; }
        if (r == 60) {
            presetDir().createDirectory();
            self->chooser = std::make_unique<juce::FileChooser>("Save the preset", presetDir().getChildFile("MY PRESET.lbpreset"), "*.lbpreset");
            self->chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                           | juce::FileBrowserComponent::warnAboutOverwriting,
                [self](const juce::FileChooser& fc) {
                    auto f = fc.getResult();
                    if (! self || f == juce::File()) return;
                    f = f.withFileExtension("lbpreset");
                    juce::MemoryBlock b;
                    self->proc.getStateInformation(b);
                    self->toast(f.replaceWithData(b.getData(), b.getSize()) ? "PRESET SAVED: " + f.getFileNameWithoutExtension() : "COULD NOT WRITE");
                });
            return;
        }
        if (r >= 1000 && r < 1000 + LoafBreakerProcessor::NMACRO * 100) {   // a macro's function
            const int i = (r - 1000) / 100, f = (r - 1000) % 100 - 1;
            self->proc.setMacro(i, f);
            self->toast("MACRO " + juce::String(i + 1) + " : " + (f >= 0 ? self->proc.skNames[f] : juce::String("NONE")));
            return;
        }
        if (r == 153) { self->screenMode(3); return; }   // (before the skins' numbers: it changed the skin until 28 Dec 2026)
        if (r >= 100 && r < 200) { ui::setSkin(r - 100); self->skinned(); return; }
        if (r == 99) { ui::setSkin(ui::FOLLOW_FM1); self->skinned(); return; }
        if (r == 98) { self->persoEditor(); return; }
        if (r == 1) { self->keysEditor(); return; }
        if (r == 2) { self->toggleMachine(); return; }
        if (r == 3) { self->openManager(); return; }
        if (r == 70) { self->setXMode(self->xview == nullptr); return; }
        if (r >= 50 && r <= 52) { self->screenMode(r - 50); return; }
        if (r == 53 || r == 54) { self->machineSeparate(r == 54); return; }
        if (r == 205) { self->openManager(); return; }
        if (r == 210) { self->importWizard(); return; }
        if (r == 206) {
            const bool on = ! self->proc.controller();
            self->proc.setController(on);
            if (! on) { self->ctlShown = 0; self->toast(juce::CharPointer_UTF8("FM-1 CONTROLLER: STOPPED")); }
            self->root->repaint();
            return;
        }
        if (r >= 201 && r <= 204) self->fm1Action(r);
    });
}

// the FM-1's backup both ways (MENU › Machine FM-1, and IMPORTER MA FM-1): 201 sent over USB, 202 fetched, 203 exported
// as a .bak, 204 a .bak imported
void LoafBreakerEditor::fm1Action(int r)
{
    juce::Component::SafePointer<LoafBreakerEditor> self(this);
    auto& p = self->proc;
    if (r == 201) {
        p.desk.sendAll();
    } else if (r == 203) {
        juce::MemoryBlock img;
        juce::String rep;
        if (! p.exportFm1(img, rep)) { self->toast("EXPORT FAILED"); return; }
        self->chooser = std::make_unique<juce::FileChooser>("Export for the FM-1",
            juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("LOAF BREAKER.bak"), "*.bak");
        self->chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
            [self, img, rep](const juce::FileChooser& fc) {
                auto f = fc.getResult();
                if (self && f != juce::File()) self->toast(f.replaceWithData(img.getData(), img.getSize()) ? "EXPORTED: " + f.getFileName() : "COULD NOT WRITE");
            });
    } else if (r == 202) {
        p.desk.getAll();
    } else if (r == 204) {
        const auto dir = Fm1Desk::backups();
        self->chooser = std::make_unique<juce::FileChooser>("Import an FM-1 backup",
            dir.isDirectory() ? dir : juce::File::getSpecialLocation(juce::File::userDocumentsDirectory), "*.bak");
        self->chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
            [self](const juce::FileChooser& fc) {
                const auto f = fc.getResult();
                if (self && f != juce::File()) self->proc.desk.getFile(f);
            });
    }
}

// (4 Dec 2026, FLEXOR: "avoir un paramètre pour transférer le fonctionnement de ma FM1 à mon VST relativement
// facilement"): one question, at the first opening and in MENU: the FM-1 over USB, or a .bak; the VST then is the FM-1
// (every kick, pattern, track, black key and setting; its own breaks found by name since the firmware's 0.9.121)
void LoafBreakerEditor::importWizard()
{
    juce::Component::SafePointer<LoafBreakerEditor> self(this);
    juce::AlertWindow::showAsync(juce::MessageBoxOptions()
        .withIconType(juce::MessageBoxIconType::QuestionIcon)
        .withTitle("IMPORT MY FM-1")
        .withMessage("Everything your FM-1 holds in memory goes into the VST: kicks, patterns, tracks, drops, BRK SEQ, "
                     "black keys and their SEL and REC layers, motions, effects, settings. What the VST had is replaced.\n\n"
                     "Over USB: the FM-1 plugged in. Or a .bak file from the Backup page of the site.")
        .withButton("OVER USB", 1)
        .withButton("FROM A .BAK", 2)
        .withButton("LATER", 0)
        .withAssociatedComponent(this),
        [self](int r) {
            ui::settings().getUserSettings()->setValue("importAsked", true);
            if (! self) return;
            if (r == 1) self->fm1Action(202);
            else if (r == 2) self->fm1Action(204);
        });
}

// the computer's keyboard: KeyMap's actions (turns and buttons on a press; slices, pads and SEL held)
bool LoafBreakerEditor::keyPressed(const juce::KeyPress& k)
{
    if (k.getKeyCode() == juce::KeyPress::escapeKey && screen != 0) { screenMode(0); return true; }
    if (k == juce::KeyPress('z', juce::ModifierKeys::commandModifier | juce::ModifierKeys::shiftModifier, 0)) { nav(KeyAction::NavRedo); return true; }
    const int ctx = seqView() ? 1 : 2;   // (the grid's keys there, the menus' elsewhere; then everywhere's)
    const int a = KeyMap::get().actionOf(k, ctx);
    if (a < 0) return false;
    const auto& act = KeyMap::get().actions()[(size_t) a];
    if (xview != nullptr) {              // (28 Dec 2026: mode X shows none of the FM-1's pages: a key never turns what isn't seen)
        const bool page = act.kind == KeyAction::Seq || act.kind == KeyAction::Menu
                          || (act.kind == KeyAction::Turn && act.index != KeyAction::Tempo && act.index != KeyAction::BreakStep)
                          || (act.kind == KeyAction::Button && act.index != LB_PLAY && act.index != LB_SAVE && act.index != LB_OCTDN && act.index != LB_OCTUP)
                          || (act.kind == KeyAction::Nav && (act.index < KeyAction::NavDomain0 + NDOMS || act.index == KeyAction::NavTabNext || act.index == KeyAction::NavTabPrev));
        if (page) return false;
    }
    switch (act.kind) {
    case KeyAction::Turn:
        if (act.index == KeyAction::Tempo) proc.send(LoafBreakerProcessor::CmdTempo, 0, act.dir);
        else if (act.index == KeyAction::BreakStep) proc.breakStep(act.dir);
        else turn(act.index, act.dir);
        break;
    case KeyAction::Button:
        if (act.index != LB_SEL && act.index != LB_REC) tap(act.index);
        break;
    case KeyAction::Seq: root->seqp.command(act.index); break;
    case KeyAction::Menu: root->menus.content.command(act.index); break;
    case KeyAction::Nav: nav(act.index); break;
    default: break;                      // (slices and pads: held, keyStateChanged)
    }
    return true;
}

void LoafBreakerEditor::nav(int i)
{
    if (i >= KeyAction::NavDomain0 && i < KeyAction::NavDomain0 + NDOMS) { goDomain(i - KeyAction::NavDomain0); return; }
    switch (i) {
    case KeyAction::NavTabNext: turn(LB_SELECT, 1); break;
    case KeyAction::NavTabPrev: turn(LB_SELECT, -1); break;
    case KeyAction::NavSave: tap(LB_SAVE); toast("SAVED"); break;
    case KeyAction::NavUndo: proc.history(LoafBreakerProcessor::HistUndo); break;   // (said when done: HistBar)
    case KeyAction::NavRedo: proc.history(LoafBreakerProcessor::HistRedo); break;
    case KeyAction::NavAB: proc.history(LoafBreakerProcessor::HistAB); break;
    case KeyAction::NavCopy: proc.step(7, 0, 0, 0, 0); toast("PATTERN COPIED"); break;
    case KeyAction::NavPaste: proc.step(8, 0, 0, 0, 0); toast("PATTERN PASTED"); break;
    case KeyAction::NavBreaks: breakMenu(); break;
    case KeyAction::NavPlaylist: playlistEditor(); break;
    case KeyAction::NavManager: openManager(); break;
    case KeyAction::NavScreen: toggleMachine(); break;
    case KeyAction::NavKeys: keysEditor(); break;
    case KeyAction::NavFull: screenMode(1); break;
    case KeyAction::NavBorderless: screenMode(proc.wrapperType == juce::AudioProcessor::wrapperType_Standalone ? 2 : 1); break;
    default: break;
    }
}

void LoafBreakerEditor::keysEditor()
{
    juce::DialogWindow::LaunchOptions o;
    o.content.setOwned(new KeyMapEditor());
    o.dialogTitle = "LOAF BREAKER - KEYBOARD";
    o.dialogBackgroundColour = ui::cur().bg;
    o.escapeKeyTriggersCloseButton = true;
    o.useNativeTitleBar = true;
    o.resizable = false;
    o.launchAsync();
}

bool LoafBreakerEditor::keyStateChanged(bool)
{
    bool used = false;
    auto& km = KeyMap::get();
    for (size_t a = 0; a < km.actions().size(); ++a) {
        const auto& act = km.actions()[a];
        const bool holdable = act.kind == KeyAction::White || act.kind == KeyAction::Black ||
                              (act.kind == KeyAction::Button && (act.index == LB_SEL || act.index == LB_REC));
        const auto& kp = km.keyOf((int) a);
        if (! holdable || ! kp.isValid()) continue;
        const bool down = juce::KeyPress::isKeyCurrentlyDown(kp.getKeyCode()) &&
                          ! juce::ModifierKeys::getCurrentModifiers().isCommandDown() && ! juce::ModifierKeys::getCurrentModifiers().isCtrlDown();
        const bool was = heldKeys.count((int) a) > 0;
        if (down == was) continue;
        if (down) heldKeys.insert((int) a); else heldKeys.erase((int) a);
        if (act.kind == KeyAction::Button) hold(act.index, down);
        else key(act.kind == KeyAction::Black, act.index, down);
        used = true;
    }
    if (used) root->pads.repaint();
    return used;
}
