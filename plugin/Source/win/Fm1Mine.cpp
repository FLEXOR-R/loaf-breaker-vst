// The FM-1's page (Fm1Parts.h), THE MACHINE: its keys play this window (CONTROLLER), a knob turned here turns there (LIVE), its screen, its settings, all of it
// both ways and in files.
#include "Fm1Parts.h"
#include "Ask.h"

namespace win
{
using At = Fm1State::At;
using LAt = Fm1Live::At;

// ---- its screen: 240 x 240, asked for only while it is in sight, thirty a second at most, painted when it is another ----
class Fm1Panel::Mine::Screen : public juce::Component, private juce::Timer
{
public:
    explicit Screen(Ctx& cc) : c(cc), px(240 * 240), img(juce::Image::RGB, 240, 240, true)
    {
        setName("fm1 screen");
        setOpaque(true);
        setInterceptsMouseClicks(false, false);
    }
    void paint(juce::Graphics& g) override
    {
        painted(*this);
        g.fillAll(juce::Colours::black);
        g.setImageResamplingQuality(getWidth() % 240 == 0 ? juce::Graphics::lowResamplingQuality : juce::Graphics::highResamplingQuality);
        g.drawImage(img, getLocalBounds().toFloat(), juce::RectanglePlacement::centred);
    }
    void visibilityChanged() override { looks(); }
    void parentHierarchyChanged() override { looks(); }
    int taken = 0;
private:
    void looks() { if (isShowing()) startTimerHz(30); else stopTimer(); }
    void timerCallback() override
    {
        if (! isShowing()) { stopTimer(); return; }
        if (! c.proc.screenIfNew(serial, px.data())) return;
        ++taken;
        juce::Image::BitmapData d(img, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < 240; ++y)
            for (int x = 0; x < 240; ++x) {
                const auto v = px[(size_t) (y * 240 + x)];
                const int r = v >> 11, q = v >> 5 & 63, b = v & 31;
                reinterpret_cast<juce::PixelRGB*>(d.getPixelPointer(x, y))->setARGB(255, (juce::uint8) (r << 3 | r >> 2), (juce::uint8) (q << 2 | q >> 4), (juce::uint8) (b << 3 | b >> 2));
            }
        repaint();
    }
    Ctx& c;
    std::vector<uint16_t> px;
    juce::Image img;
    uint32_t serial = 0xffffffffu;
};
// a window of the desktop, square, over the DAW's, where it was last time
class Fm1Panel::Mine::Apart : public juce::DocumentWindow
{
public:
    Apart(Mine& mm, Ctx& cc) : juce::DocumentWindow("LOAF BREAKER, THE FM-1'S SCREEN", juce::Colours::black, juce::DocumentWindow::closeButton), m(mm), view(cc)
    {
        auto r = juce::Rectangle<int>::fromString(ui::settings().getUserSettings()->getValue("fm1Screen"));
        setUsingNativeTitleBar(true);
        setContentNonOwned(&view, false);
        setResizable(true, false);
        setResizeLimits(240, 240, 1440, 1440);
        if (auto* k = getConstrainer()) k->setFixedAspectRatio(1.0);
        const auto& ds = juce::Desktop::getInstance().getDisplays();
        const auto* on = ds.getDisplayForRect(r);
        if (r.getWidth() < 200 || on == nullptr || ! on->userArea.intersects(r.reduced(20))) {
            r = { 0, 0, 480, 480 };
            if (auto* d = ds.getPrimaryDisplay()) r = r.withPosition(d->userArea.getRight() - 520, d->userArea.getY() + 60);
        }
        setBounds(r);
        setAlwaysOnTop(true);
        setVisible(true);
        ready = true;
    }
    void closeButtonPressed() override { juce::MessageManager::callAsync([k = juce::Component::SafePointer<Mine>(&m)] { if (k != nullptr) k->screen(0); }); }
    void moved() override { DocumentWindow::moved(); keep(); }
    void resized() override { DocumentWindow::resized(); keep(); }
    Mine& m;
    Screen view;
private:
    void keep() { if (ready && isOnDesktop() && getWidth() > 100) ui::settings().getUserSettings()->setValue("fm1Screen", getBounds().toString()); }
    bool ready = false;
};

struct Reset { int what; const char *name, *says; };
static const Reset RESETS[6] = {
    { 0, "THIS KICK", "The kick in hand as it came, with its FX and its SEL + K1 to K4. Its steps and the kick's level stay." },
    { 1, "ALL KICKS", "Kick 1 to 20 as they came. What you made of them goes." },
    { 2, "THE DRUMS", "Kit 1 to 10: every snare, hat and clap as it came." },
    { 3, "FX AND MIX", "The four effects, ROOM AND ECHO, the levels, BRK MIX, DUCK, CROSS and VOLUME as they came." },
    { 4, "KEYS AND KNOBS", "The black keys and their layers, the white keys, the knobs' functions, ARP's effects, the screen, the lights." },
    { 6, "EVERYTHING", "Settings, kicks, patterns and chains of a new FM-1. The music stops. Your own breaks stay." } };

Fm1Panel::Mine::Mine(Ctx& cc, Fm1Panel& pp) : c(cc), p(pp), board(cc, *this)
{
    setName("fm1 machine");
    auto& pr = c.proc;
    ctl = &board.add<Button>("PLAY THIS WINDOW WITH IT", [this, &pr] { if (! pr.controller() && pr.fm1Live->isOn()) pr.fm1Live->off(); pr.setController(! pr.controller()); p.tell(); });
    ctl->setName("CONTROLLER");
    live = &board.add<Button>("LIVE", [this, &pr] { if (pr.fm1Live->isOn()) pr.fm1Live->off(); else pr.fm1Live->on(); p.tell(); });
    live->setName("LIVE");
    keep = &board.add<Button>("KEEP", [&pr] { pr.fm1Live->keep(); });
    back = &board.add<Button>("PUT BACK", [this, &pr] { p.show(Exchange); pr.fm1Live->putBack(); });
    mend = &board.add<Button>("DO IT THERE TOO", [this, &pr] {
        const auto n = pr.fm1Live->now();
        if (! n.sendFirst) { pr.fm1Live->follow(); return; }
        if (pr.fm1Live->isOn()) pr.fm1Live->off();
        p.prepare({ Desk::Way::SendKick, juce::jlimit(0, 19, n.kick) });
    });
    mend->setName("MEND");
    keep->help = { "KEEP", "The FM-1 saves what was turned: its own SAVE.", {}, {}, {} };
    here = &board.add<Button>("SHOW IT HERE", [this] { screen(screenAt() == 1 ? 0 : 1); });
    here->setName("SCREEN HERE");
    apart = &board.add<Button>("A WINDOW OF ITS OWN", [this] { screen(screenAt() == 2 ? 0 : 2); });
    apart->setName("SCREEN APART"), apart->words = { "A WINDOW OF ITS OWN", "ITS OWN WINDOW", "WINDOW" };
    here->help = { "ITS SCREEN", "What the FM-1's own screen would show with this project, as it plays. It costs a little of the computer: off until you ask.", {}, {}, {} };
    apart->help = { "ITS SCREEN, APART", "The same in a window you put where you like, over the DAW too, kept for the next time.", {}, {}, {} };
    getAll = &board.add<Button>("GET ALL FROM THE FM-1", [this] { p.prepare({ Desk::Way::GetAll }); });
    getAll->setName("ALL HERE"), getAll->words = { "GET ALL FROM THE FM-1", "GET ALL" };
    sendAll = &board.add<Button>("SEND ALL TO THE FM-1", [this] { p.prepare({ Desk::Way::SendAll }); });
    sendAll->setName("ALL THERE"), sendAll->words = { "SEND ALL TO THE FM-1", "SEND ALL" };
    open = &board.add<Button>("OPEN A BACKUP ..", [this] { p.openBackup(); });
    save = &board.add<Button>("SAVE A BACKUP ..", [this] { p.saveBackup(); });
    folder = &board.add<Button>("THE COPIES' FOLDER", [] { const auto d = Desk::backups(); d.createDirectory(); d.revealToUser(); });
    getAll->help = { "GET ALL", "All the FM-1 has into this project: UNDO brings back what is here. What will come is shown first.", {}, {}, {} };
    sendAll->help = { "SEND ALL", "All this project has, to the FM-1. What will go is shown first; what it has is kept.", {}, {}, {} };
    open->help = { "OPEN A .BAK", "A saved FM-1, a file: into this project, or onto the FM-1.", {}, {}, {} };
    save->help = { "SAVE A .BAK", "This project as an FM-1's backup, a file: the site's Backup page takes it too.", {}, {}, {} };
    folder->help = { "THE COPIES' FOLDER", "Documents, LOAF BREAKER, Backups: one file each time the FM-1 was read, with its date.", {}, {}, {} };
    sets = &board.add<Tabs>(juce::StringArray { "SYNC", "SETUP", "SCREEN", "RESET" }, [this](int i) { settings(i); });
    sets->help = { "ITS SETTINGS", "The FM-1's GLO pages, as this project has them. They go to the machine with SETTINGS, in what is sent.", {}, {}, {} };
    lines = std::make_unique<Board>(c, *this);
    for (int i = 0; i < 6; ++i) {
        resets[i] = &board.add<Button>(RESETS[i].name, [this, i] { reset(i); });
        resets[i]->setName(juce::String("RESET ") + RESETS[i].name);
        resets[i]->help = { juce::String("RESET: ") + RESETS[i].name, RESETS[i].says, {}, {}, {} };
    }
    for (const int b : { 0, 2, 3 }) board.watch(XModel::ad(3, 3, b));   // (all three known before they are asked for)
    board.told = [this](const XModel::Moved&) { lay(); };
    settings(0);
}
Fm1Panel::Mine::~Mine() = default;
int Fm1Panel::Mine::shownScreens() const { return win != nullptr ? win->view.taken : scr != nullptr ? scr->taken : 0; }
void Fm1Panel::Mine::screen(int where)
{
    if (where == screenAt()) return;
    scr.reset(), win.reset();
    if (where == 1) { scr = std::make_unique<Screen>(c); addAndMakeVisible(*scr); }
    if (where == 2) win = std::make_unique<Apart>(*this, c);
    tell();
    resized();
    repaint();
}
void Fm1Panel::Mine::settings(int t)
{
    sets->show(t);
    lines->clear();
    set.clear();
    static const int PAGE[3] = { 0, 2, 3 };                  // (lbcore.h: GLOBAL's numbers)
    if (t < 3) for (int k = 0; k < 4; ++k) {
        auto& q = lines->add<Pick>(knob(c, XModel::ad(3, 3, PAGE[t]), k));
        q.part = sets->names[t];
        set.push_back(&q);
    }
    for (auto* b : resets) b->setVisible(t == 3);
    resized();
    repaint();
}
// asked first, always; then the FM-1's own code does it, one step of UNDO
void Fm1Panel::Mine::reset(int i)
{
    const juce::String n = RESETS[i].name;
    c.go.ask(*resets[i], i == 0 ? "KICK " + juce::String(juce::jmax(1, c.x.m.kslot)) + ", AS IT CAME?" : n + ", AS NEW?", juce::String(RESETS[i].says) + " UNDO brings it all back. The FM-1 itself isn't touched.",
             { "RESET", "CANCEL" }, [me = juce::Component::SafePointer<Mine>(this), i, n](int a) {
        if (a != 0 || me == nullptr) return;
        const int w = RESETS[i].what;
        const bool ok = me->c.proc.hand("RESET: " + n, [w](Core& k) { return k.reset != nullptr && k.reset(w) != 0; });
        me->c.go.say(ok ? "RESET: " + n + ". Done here, in this project: UNDO brings it back." : juce::String("That could not be done just now: once more."), ok ? Tone::Good : Tone::Bad);
    });
}
void Fm1Panel::Mine::tell()
{
    auto& pr = c.proc;
    const auto& n = pr.fm1State->now();
    const auto& l = pr.fm1Live->now();
    const bool on = pr.controller(), lon = pr.fm1Live->isOn(), busy = pr.desk.busy();
    const juce::String wait = busy ? "WAIT FOR THE END OF WHAT IS UNDER WAY" : "";
    const bool absent = n.at == At::None || n.at == At::Held || n.at == At::Other || n.at == At::Old;
    const auto was = ctlSays + liveSays + liveWord;
    // CONTROLLER
    ctl->words = on ? juce::StringArray { "STOP: BACK TO ITS OWN MUSIC", "BACK TO ITS OWN MUSIC", "STOP" } : juce::StringArray { "PLAY THIS WINDOW WITH IT", "PLAY WITH IT", "PLAY" };
    ctl->on(on), ctl->repaint();
    ctl->nothing(on ? juce::String() : wait);
    ctl->help = { "CONTROLLER", on ? "Off: the FM-1 plays its own music again." : "The FM-1's keys, buttons, knobs and lights are this window's, over USB. Its own music stops meanwhile.", {}, {}, {} };
    ctlSays = ! on ? "Its keys, its buttons and its knobs play this window. Its own music stops meanwhile."
            : pr.controllerState() == 2 ? "It plays this window: its keys, its buttons, its knobs, its lights." : "Waiting for it: plug it in over USB, LOAF BREAKER on.";
    // LIVE
    live->words = lon ? juce::StringArray { "LIVE OFF" } : juce::StringArray { "TURN BOTH AT ONCE", "LIVE" };
    live->on(lon), live->repaint();
    live->nothing(lon ? juce::String() : wait.isNotEmpty() ? wait : absent ? n.word : juce::String());
    live->help = { "LIVE", lon ? "Off: the FM-1 is left as it plays. What was turned isn't saved on it unless kept." : "A knob of the kick turned here turns on the FM-1 too, at once: nothing to press on it, the music goes on. It is read first.", {}, {}, {} };
    liveWord = l.at == LAt::Off || l.word.isEmpty() ? "LIVE" : "LIVE: " + l.word;
    liveSays = l.text.isNotEmpty() ? l.text : juce::String("A knob of the kick turned here turns on the FM-1 at the same time. Nothing to press on it, no restart.");
    if (l.at == LAt::Parted && ! l.apart.isEmpty()) liveSays = l.apart[0] + (l.apart.size() > 1 ? " AND " + juce::String(l.apart.size() - 1) + " MORE" : juce::String()) + ". " + l.text;
    keep->setVisible(lon || l.canKeep || l.kept), back->setVisible(lon || l.canPutBack);
    keep->on(l.kept);
    keep->nothing(l.canKeep ? juce::String() : l.kept ? "IT IS KEPT" : "NOTHING WAS TURNED YET");
    back->nothing(l.canPutBack ? juce::String() : "NOTHING WAS TURNED YET");
    back->help = { "PUT BACK", "LIVE off, and the FM-1 as it was when LIVE began: sent to it, SEL to press on it.", {}, {}, {} };
    mend->setVisible(l.sendFirst || (lon && l.canFollow));
    mend->words = l.sendFirst ? juce::StringArray { "SEND KICK " + juce::String(l.kick + 1) + " FIRST", "SEND IT FIRST" } : juce::StringArray { "DO IT THERE TOO", "FOLLOW" };
    mend->help = l.sendFirst ? Help { "SEND IT FIRST", "LIVE needs the same kick on both: this one is sent once, SEL to press on it. What goes is shown first.", {}, {}, {} }
                             : Help { "DO IT THERE TOO", "No knob made that change: every knob on the FM-1 is turned until it says what it says here.", {}, {}, {} };
    mend->repaint();
    // its screen
    here->set(screenAt() == 1 ? "HIDE IT" : "SHOW IT HERE"), here->on(screenAt() == 1), apart->on(screenAt() == 2);
    // all of it
    const juce::String no = wait.isNotEmpty() ? wait : absent ? n.word : lon ? "LIVE IS ON: OFF FIRST" : on ? "IT PLAYS THIS WINDOW: STOP THAT FIRST" : juce::String();
    getAll->nothing(no), sendAll->nothing(no);
    for (auto* b : { ctl, live, keep, back, mend, here, apart }) b->tell();
    resized();
    if (was != ctlSays + liveSays + liveWord) repaint();
}
juce::Component* Fm1Panel::Mine::named(const juce::String& n) const
{
    for (auto* k : getChildren()) {
        if (k->getName() == n) return k;
        if (auto* b = dynamic_cast<Button*>(k); b != nullptr && b->isVisible() && b->words.contains(n)) return b;
        if (auto* t = dynamic_cast<Tabs*>(k); t != nullptr && t->names.contains(n)) return t;
        if (auto* q = dynamic_cast<Control*>(k); q != nullptr && q->v != nullptr && q->v->name() == n) return q;
    }
    return nullptr;
}
void Fm1Panel::Mine::resized()
{
    const int W = getWidth(), H = getHeight();
    if (W <= 0 || H <= 0) return;
    static const float A[5] = { 0.0f, 0.34f, 0.575f, 0.795f, 1.0f }, S[5] = { 0.0f, 0.34f, 0.545f, 0.795f, 1.0f },
                       B[5] = { 0.0f, 0.32f, 0.63f, 0.815f, 1.0f };
    // (a big window: 29 Dec 2026, the lower third stood empty: the machine drawn larger with its words under it, its screen larger, the lines further apart)
    const bool small = W < 800, big = W >= 1200 && H >= 400;
    const float* const at = small ? S : big ? B : A;
    for (int i = 0; i < 4; ++i) { const int a = juce::roundToInt(at[i] * (float) W), b = juce::roundToInt(at[i + 1] * (float) W); col_[i] = { a + 12, 4, b - a - 24, H - 10 }; }
    const int bh = big ? 32 : 26;
    // its keys, LIVE
    {
        const auto r = col_[0];
        const int rows = mend->isVisible() ? 2 : 1;
        if (big) drawn = juce::jlimit(0.18f, juce::jmin(0.42f, (float) r.getWidth() / 1000.0f), (float) (r.getHeight() - 26 - 44 - 6 - bh - 10 - 28 - 4 * 18 - 6 - rows * (bh + 4)) / 640.0f);
        else drawn = r.getHeight() < 250 ? 0.0875f : juce::jlimit(0.1f, 0.2f, (float) r.getWidth() * 0.48f / 1000.0f);
        const int least = r.getHeight() < 250 ? 56 : 72, gap = r.getHeight() < 250 ? 5 : 10;   // (a small window: three lines beside it, then LIVE has room for two: they were under its button, 29 Dec 2026)
        const int mw = juce::roundToInt(1000.0f * drawn), mh = juce::roundToInt(640.0f * drawn);
        ctlText = big ? juce::Rectangle<int> { r.getX(), r.getY() + 26 + mh + 6, r.getWidth(), 38 } : juce::Rectangle<int> { r.getX() + mw + 12, r.getY() + 26, r.getWidth() - mw - 12, juce::jmax(mh, least) };
        int y = big ? ctlText.getBottom() + 6 : r.getY() + 26 + juce::jmax(mh, least) + 6;
        ctl->setBounds(r.getX(), y, juce::jmin(r.getWidth(), 260), bh);
        y += bh + gap, liveY = y;
        const int foot = juce::jmin(r.getBottom() - rows * (bh + 4) + 4, liveY + 28 + 4 * 18 + 6);   // (four lines of words, whatever they say: no button moves)
        liveText = { r.getX(), y + 28, r.getWidth(), juce::jmax(18, foot - y - 32) };
        int x = r.getX();
        for (auto* b : { live, keep, back }) if (b->isVisible()) { const int w = b == live ? juce::jmin(b->wantedWidth() + 10, r.getWidth() - (keep->isVisible() ? 128 : 0)) : b == keep ? 48 : 72; b->setBounds(x, foot, w, bh); x += w + 4; }
        mend->setBounds(r.getX(), foot + bh + 4, juce::jmin(r.getWidth(), mend->wantedWidth() + 10), bh);
    }
    // its screen
    {
        const auto r = col_[1];
        const int s = juce::jmin(r.getWidth(), r.getHeight() - 26 - bh * 2 - 12), side = s >= 480 ? 480 : s >= 240 && ! big ? 240 : s;
        if (scr != nullptr) scr->setBounds(r.getX(), r.getY() + 26, side, side);
        const int y = r.getY() + 26 + side + 8, w = big ? side : juce::jmin(r.getWidth(), juce::jlimit(200, 240, side));
        here->setBounds(r.getX(), y, w, bh), apart->setBounds(r.getX(), y + bh + 4, w, bh);
    }
    // its settings
    {
        const auto r = col_[2];
        sets->size = small ? 13.0f : 14.0f;
        int tw = 0;
        for (auto& s : sets->names) tw += juce::roundToInt(width(s, sets->size, Bold)) + 14;
        sets->setBounds(r.getX() - 6, r.getY() + 24, juce::jmin(tw, r.getWidth() + 14), 22);
        lay();
        int y = r.getY() + 54;
        const int step = juce::jlimit(28, getWidth() >= 1200 ? 46 : 34, (r.getBottom() - y) / 6);
        for (auto* b : resets) b->setBounds(r.getX(), y, juce::jmin(r.getWidth(), 200), juce::jmin(26, step - 3)), y += step;
    }
    {
        const auto r = col_[3];
        int y = r.getY() + 28;
        for (auto* b : { sendAll, getAll, open, save, folder }) { b->setBounds(r.getX(), y, juce::jmin(r.getWidth(), 220), bh); y += bh + (big ? 8 : 5) + (b == getAll ? big ? 18 : 9 : 0); }
    }
}
void Fm1Panel::Mine::lay()
{
    const auto r = col_[2];
    int y = r.getY() + 54;
    const int step = juce::jlimit(28, getWidth() >= 1200 ? 46 : 34, (r.getBottom() - y) / 6);
    for (auto* k : set) {                                    // (a place the FM-1's page has and the window hasn't, SPEAKER: no line)
        const bool is = k->v != nullptr && k->v->name().isNotEmpty();
        k->setVisible(is);
        k->setBounds(r.getX(), y, juce::jmin(r.getWidth(), 240), 26);
        k->refresh();                                        // (its page may have been known before it was watched)
        if (is) y += step;
    }
}
void Fm1Panel::Mine::words(juce::Graphics& g, const juce::String& s, juce::Rectangle<int> r, Role role)
{
    int y = r.getY();
    for (auto& q : win::lines(sentences(s, (float) r.getWidth(), 14.0f, Medium, juce::jmax(1, r.getHeight() / 18)), (float) r.getWidth(), 14.0f, Medium, 99)) { text(g, q, { (float) r.getX(), (float) y, (float) r.getWidth() + 4.0f, 18.0f }, 14.0f, Medium, role); y += 18; }
}
void Fm1Panel::Mine::paint(juce::Graphics& g)
{
    painted(*this);
    for (int i = 1; i < 4; ++i) rule(g, (float) col_[i].getX() - 12.0f, 10.0f, 1.0f, (float) getHeight() - 20.0f);
    auto title = [&](int i, const juce::StringArray& t) { text(g, fit(t, (float) col_[i].getWidth(), 15.0f, Bold), { (float) col_[i].getX(), (float) col_[i].getY(), (float) col_[i].getWidth() + 8.0f, 22.0f }, 15.0f, Bold, Role::ink); };
    const auto& st = c.proc.fm1State->now();
    title(0, { "ITS KEYS PLAY THIS WINDOW", "ITS KEYS PLAY THIS" }), title(1, { "ITS SCREEN" }), title(2, { "ITS SETTINGS, IN THIS PROJECT", "ITS SETTINGS" }), title(3, { "ALL OF IT" });
    const int mw = juce::roundToInt(1000.0f * drawn), mh = juce::roundToInt(640.0f * drawn);
    still.draw(g, { col_[0].getX(), col_[0].getY() + 26, mw, mh }, 1, [&](juce::Graphics& q) { fm1Drawn(q, {}, drawn, 0, false); });
    words(g, ctlSays, ctlText, st.at == At::Controller ? Role::ink : Role::mid);
    rule(g, (float) col_[0].getX(), (float) liveY - 5.0f, (float) col_[0].getWidth(), 1.0f);
    const auto& l = c.proc.fm1Live->now();
    if (l.at == LAt::Same) icon(g, Icon::tick, iconIn(Icon::tick, { (float) col_[0].getX() - 2.0f, (float) liveY + 2.0f, 14.0f, 22.0f }), col(Role::good));
    const float lx = (float) col_[0].getX() + (l.at == LAt::Same ? 14.0f : 0.0f);
    text(g, fit({ liveWord, "LIVE" }, (float) col_[0].getRight() - lx, 15.0f, Bold), { lx, (float) liveY + 2.0f, (float) col_[0].getWidth(), 22.0f }, 15.0f, Bold, l.at == LAt::Refused ? Role::bad : Role::ink);
    words(g, liveSays, liveText, l.at == LAt::Parted || l.at == LAt::Refused ? Role::ink : Role::mid);
    if (scr == nullptr) {
        const auto r = juce::Rectangle<int>(col_[1].getX(), col_[1].getY() + 26, here->getWidth(), here->getY() - 8 - col_[1].getY() - 26).toFloat();
        box(g, r, Role::well, Role::line, 3.0f);
        text(g, screenAt() == 2 ? "IN ITS OWN WINDOW" : "OFF", r, 14.0f, Semi, Role::dim, juce::Justification::centred);
    }
}
} // namespace win
