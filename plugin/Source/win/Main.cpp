// Main.h says what this is
#include "Main.h"
#include "Ask.h"
#include "BreakSteps.h"
#include "Curves.h"
#include "Grid.h"
#include "Help.h"
#include "LibraryPage.h"
#include "Live.h"
#include "MainMenu.h"
#include "Patterns.h"
#include "Sheets.h"
#include "Shelf.h"
#include "TopBar.h"
#include "Waves.h"
#include "../Exporter.h"
#include "../HostSide.h"
#include "../KeyMap.h"
#include "../Library.h"
#include "../OwnBreaks.h"

namespace win
{
using P = LoafBreakerProcessor;
static juce::PropertiesFile& kept() { return *ui::settings().getUserSettings(); }

// ---- where everything is ----
Zones Zones::of(int W, int H, const Hand& hand)
{
    Zones z;
    z.W = W, z.H = H, z.big = W >= 1500, z.small = W < 1160, z.tall = H >= 900;
    const int M = 8;
    z.lw = Shelf::wantedWidth(W), z.x = M + z.lw + 8, z.bw = W - M - z.x;
    z.top = { 0, 0, W, TopBar::wantedHeight(W, H) };
    const int hh = HelpLine::wantedHeight(z.tall);
    z.help = { 0, H - hh - 2, W, hh };
    const int kh = Keys::wantedHeight(z.small, z.tall);
    z.keys = { M, z.help.getY() - 4 - kh, W - 2 * M, kh };
    const int gh = z.small ? Grid::leastHeight() : Grid::wantedHeight(z.tall);
    z.grid = { M, z.keys.getY() - 4 - gh, W - 2 * M, gh };
    const int ph = Patterns::wantedHeight(z.tall);
    z.pats = { z.x, z.grid.getY() - 4 - ph, z.bw, ph };
    const int sy = z.top.getBottom() + 2;
    z.list = { M, sy, z.lw, z.pats.getBottom() - sy };
    z.sound = { z.x, sy, z.bw, z.pats.getY() - 4 - sy };

    const bool steps = hand.kind == Hand::BrkSeq, eq = z.big && hand.kind == Hand::Kick;
    const int side = eq ? juce::roundToInt((float) z.bw * (W >= 1800 ? 0.28f : 0.27f) / 4.0f) * 4 : 0, sw = z.bw - (side > 0 ? side + 8 : 0);
    const int top = SheetHead::wantedHeight(H), bottom = z.sound.getBottom();
    z.head = { z.x, sy, z.bw, top };
    if (side > 0) z.side = { z.x + sw + 8, sy + top + 2, side, bottom - sy - top - 2 };
    const int rh = ChoiceRows::wantedHeight(H, z.small);
    int sh = steps ? SeqSheet::wantedHeight(H, z.small) : SheetView::wantedHeight(H, z.small, eq);
    // (a window lower than the drawings': the picture keeps 60, the sheet gives)
    sh = juce::jlimit(84, juce::jmax(84, sh), z.sound.getHeight() - top - 62 - rh - 4);
    if (z.small && hand.group.isNotEmpty()) {        // (a group open where there is little room has the two rows' height too)
        z.sheet = { z.x, bottom - sh - rh - 2, sw, sh + rh + 2 };
        z.pic = { z.x, sy + top, sw, z.sheet.getY() - 2 - sy - top };
    } else {
        z.sheet = { z.x, bottom - sh, sw, sh };
        z.rows = { z.x, z.sheet.getY() - 2 - rh, sw, rh };
        z.pic = { z.x, sy + top, sw, z.rows.getY() - 2 - sy - top };
    }
    return z;
}

// ---- the first time: one line, in the sound's head; it goes for good when anything is touched ----
class Hello : public juce::Component
{
public:
    explicit Hello(Main& mm) : m(mm), board(mm.c, *this)
    {
        setName("hello");
        setOpaque(true);
        auto add = [this](const char* w, const char* s, bool main, std::function<void()> f) {
            auto& b = board.add<Button>(w, std::move(f));
            b.help.name = w, b.help.sentence = s, b.face.main = main;
            bs.push_back(&b);
        };
        add("FROM MY FM-1", "Its kicks, its patterns, its settings come in here. The FM-1 plugged in by USB; it keeps all it has.", false, [this] { auto* q = &m; q->take({ Hand::Fm1 }); q->fm1().prepare({ Fm1Desk::Way::GetAll }); });
        add("FROM A FILE", "A copy of an FM-1, a .bak file from the site's BACKUP page.", false, [this] { m.choose("AN FM-1'S COPY", "*.bak", false, [q = juce::Component::SafePointer<Main>(&m)](juce::File f) { if (q != nullptr) q->backupIn(f); }); });
        add("START", "The break plays. The rest is one click away.", true, [this] { if (m.x.beat.playing == 0) m.top->play(); });
    }
    void paint(juce::Graphics& g) override
    {
        g.fillAll(col(Role::bg));
        panel(g, getLocalBounds().toFloat());
        const auto r = getLocalBounds().toFloat().withTrimmedLeft(10.0f);
        const float a = run(g, r, { { "READY TO PLAY", 20.0f, Bold, Role::ink } });
        const float room = (float) bs.front()->getX() - 10.0f - a - 14.0f;
        text(g, fit({ "Have an FM-1? Its kicks and patterns can come in here, now or later.", "Have an FM-1? Its sounds can come in here.", "" }, room, 14.0f, Medium), { a + 14.0f, 0.0f, room, (float) getHeight() }, 14.0f, Medium, Role::mid);
    }
    void resized() override
    {
        int right = getWidth() - 6;
        for (size_t i = bs.size(); i-- > 0;) { const int w = bs[i]->wantedWidth(); bs[i]->setBounds(right - w, 3, w, getHeight() - 6); right -= w + 4; }
    }
private:
    Main& m;
    std::vector<Button*> bs;
    Board board;
};

// ---- the engine isn't there: said, and the window lives ----
class NoCore : public juce::Component
{
public:
    explicit NoCore(Main& mm) : m(mm), board(mm.c, *this)
    {
        setName("no engine");
        setOpaque(true);
        report = &board.add<Button>("COPY WHAT TO SEND FLEXOR", [this] { juce::SystemClipboard::copyTextToClipboard(MainMenu::report(m.proc)); m.say("COPIED: PASTE IT IN A MESSAGE", Tone::Good); });
        report->help.sentence = "Which version, which DAW, which computer, and what went wrong.";
        site = &board.add<Button>("DOWNLOAD IT AGAIN", [] { juce::URL("https://flexor-r.github.io/loaf-breaker/").launchInDefaultBrowser(); });
        site->face.main = true;
    }
    void paint(juce::Graphics& g) override
    {
        g.fillAll(col(Role::bg));
        panel(g, getLocalBounds().toFloat());
        auto r = getLocalBounds().toFloat().reduced(24.0f, 18.0f);
        text(g, "ITS ENGINE DIDN'T START: NO SOUND", r.removeFromTop(32.0f), 24.0f, Bold, Role::bad);
        for (auto& l : lines("The plugin's folder has to stay whole: a file that goes with it isn't there, or is another version's. Install it again over this one. Your projects are safe: "
                             "what this one holds is kept as it is.", r.getWidth(), 16.0f, Medium, 4)) text(g, l, r.removeFromTop(22.0f), 16.0f, Medium, Role::ink);
        r.removeFromTop(8.0f);
        for (auto& l : lines(m.proc.coreError(), r.getWidth(), 14.0f, Medium, 3)) text(g, l, r.removeFromTop(20.0f), 14.0f, Medium, Role::mid);
    }
    void resized() override
    {
        int px = 24;
        for (auto* b : { site, report }) { const int w = b->wantedWidth() + 8; b->setBounds(px, getHeight() - 48, w, 30); px += w + 8; }
    }
private:
    Main& m;
    Button *report, *site;
    Board board;
};

// ---- the window ----
Main::Main(P& p) : proc(p), x(p), line(std::make_unique<HelpLine>()), c { p, x, *line, *this }
{
    setName("main");
    setOpaque(true);
    setWantsKeyboardFocus(true);
    setFocusContainerType(FocusContainerType::keyboardFocusContainer);
    machine = std::make_unique<Fm1Panel>(c);
    top = std::make_unique<TopBar>(c, *machine);
    list = std::make_unique<Shelf>(c);
    soundHead = std::make_unique<SheetHead>(c);
    kickV = std::make_unique<KickView>(c);
    breakV = std::make_unique<BreakView>(c);
    drumV = std::make_unique<DrumView>(c);
    outV = picture(c, "OUT", {}, Form::Full);
    choice = std::make_unique<ChoiceRows>(c);
    columns = std::make_unique<SheetView>(c);
    seqs = std::make_unique<SeqSheet>(c);
    eqs = std::make_unique<EqCard>(c);
    strip = std::make_unique<OutStrip>(c);
    lanes = std::make_unique<Grid>(c);
    pats = std::make_unique<Patterns>(c);
    foot = std::make_unique<Keys>(c);
    strip->figures(false);                            // (the top bar says them)
    lanes->outStrip(strip.get());
    for (auto* k : { (juce::Component*) list.get(), (juce::Component*) soundHead.get(), (juce::Component*) pats.get(), (juce::Component*) lanes.get(), (juce::Component*) foot.get(), (juce::Component*) line.get(), (juce::Component*) top.get() }) addAndMakeVisible(k);
    for (auto* k : { (juce::Component*) kickV.get(), (juce::Component*) breakV.get(), (juce::Component*) drumV.get(), outV.get(), (juce::Component*) choice.get(), (juce::Component*) columns.get(), (juce::Component*) seqs.get(), (juce::Component*) eqs.get(), (juce::Component*) machine.get() }) addChildComponent(k);

    columns->pictures = [this](const juce::String& key, XModel::Ad a) { return pictureOf(key, a); };
    soundHead->onBefore = [this] { kickV->before(h.kind == Hand::Kick ? soundHead->keptSound() : nullptr); kickV->showBefore(soundHead->isBefore()); };
    breakV->name = [this] { return juce::String(x.m.brk); };
    top->menu = [this] { menu(); };
    top->about = [this] { MainMenu::about(*this); };
    list->onDraft = [this](int id) {
        page(nullptr);
        if (drop == nullptr) { drop = std::make_unique<DropPage>(c, [this](int) { dropping = false; show(); }); addChildComponent(*drop); }
        dropping = true;
        drop->show(id);
        show();
    };
    pats->files = [this](int pat, bool midi) {
        Exporter::What w;
        w.kind = midi ? Exporter::Notes : Exporter::Loop, w.at = pat;
        auto f = proc.exporter->take(w, 900);
        if (f.isEmpty()) say("ITS FILE IS BEING MADE: PULL IT AGAIN IN A SECOND");
        return f;
    };
    // (a knob's gesture is the DAW's too, when it automates that one)
    x.onGesture = [&p](XModel::Ad a, int k, bool begin) {
        p.hostSide->hand(p.hostSide->named(a, k), begin);
    };
    // what was in hand when it was shut
    if (proc.seen.kind >= 0) h = { (Hand::Kind) proc.seen.kind, proc.seen.n, proc.seen.sub, proc.seen.group }; else h = { Hand::Break };
    was = h.kind == Hand::Kick || h.kind == Hand::Drum || h.kind == Hand::Break || h.kind == Hand::BrkSeq || h.kind == Hand::Out ? h : Hand { Hand::Break };
    if (! kept().getBoolValue("helloSeen", false) && ! kept().getBoolValue("importAsked", false)) { first = std::make_unique<Hello>(*this); addAndMakeVisible(*first); }
    if (proc.coreError().isNotEmpty()) { noCore = std::make_unique<NoCore>(*this); addAndMakeVisible(*noCore); }
    view = std::make_unique<XModel::View>(x, [this](const XModel::Moved& m) { told(m); });
    view->show(MainMenu::watched(), P::PcModel);
    deskSeen = proc.desk.serial;
    controller = proc.controllerState();
    proc.desk.addChangeListener(this);
    addMouseListener(this, true);
    show();
}
Main::~Main()
{
    removeMouseListener(this);           // (29 Dec 2026: a box that asks for a file goes with the page that opened it, and gives the mouse back to a window half gone: it fell)
    // (29 Dec 2026) a list, a question that hangs in this window goes first: its help line dies with the window. The DAW's ear on the hands stays: a knob held lets go below
    if (auto* k = Menu::now(); k != nullptr && win::floor(*this).isParentOf(k)) Menu::shut();
    if (auto* k = Ask::now(); k != nullptr && win::floor(*this).isParentOf(k)) Ask::shut();
    letGo();
    proc.desk.removeChangeListener(this);
    x.clock(false);
    soundHead->onBefore = {};
    columns->pictures = {};
    lanes->outStrip(nullptr);
}

void Main::seen()
{
    const bool on = isShowing();
    if (on == clock) return;
    clock = on;
    x.clock(on);
    if (! on) letGo();
}

void Main::told(const XModel::Moved& m)
{
    if (! m.has(P::PcModel)) return;
    // the kick went elsewhere by itself (a pattern's own, the FM-1's hand): the place follows
    if (h.kind == Hand::Kick && x.m.kslot > 0 && x.m.kslot - 1 != h.n) { h.n = x.m.kslot - 1; show(); }
    if (ui::fm1SkinIs(x.m.skin)) if (auto* t = rootOf(*this)) skinChanged(*t);
}

// ---- what is in hand ----
void Main::take(const Hand& to)
{
    if (to.kind == Hand::None || to.kind == Hand::Pattern) return;      // (a pattern plays; the sound in hand stays)
    auto next = to;
    if (next.kind == Hand::Kick) kickTo(c, next.n = juce::jlimit(0, 19, next.n));
    if (next.kind == Hand::Drum) next.n = juce::jlimit(1, 3, next.n);
    if (next.kind == h.kind && next.group.isEmpty() && (next.kind == Hand::Kick || next.kind == Hand::Drum)) next.group = h.group;   // (another kick, its same group: two kicks compared)
    const bool sound = next.kind <= Hand::Out;
    dropping = false;
    text.reset();
    h = next;
    if (sound) was = h; else place = InSound;        // (ESC shuts what has just opened first)
    show();
}
void Main::group(const juce::String& g)
{
    if (h.group == g) return;
    h.group = g;
    if (h.kind == was.kind) was.group = g;
    show();
}
void Main::back()
{
    if (dropping || text != nullptr) { dropping = false; text.reset(); show(); return; }
    take(was);
}
void Main::page(std::unique_ptr<juce::Component> t)
{
    text = std::move(t);
    dropping = false;
    if (text != nullptr) addAndMakeVisible(*text);
    show();
}

void Main::show()
{
    const bool over = text != nullptr || dropping;                       // (a page at the sound's place)
    const bool keysIn = h.kind == Hand::Keys || h.kind == Hand::Drops;
    const bool sound = ! over && h.kind <= Hand::Out;
    if (keysIn && live == nullptr) {
        live = std::make_unique<KeysPage>(c), dropsV = std::make_unique<Drops>(c);
        addChildComponent(*live), addChildComponent(*dropsV);
    }
    if (h.kind == Hand::Library && lib == nullptr) { lib = std::make_unique<LibraryPage>(c, *list); addChildComponent(*lib); }
    proc.seen = { h.kind, h.n, h.sub, h.group };

    list->againstFm1 = h.kind == Hand::Fm1;
    if (! keysIn) list->show(h);
    const auto& s = sound ? h : was;
    if (sound) {
        soundHead->show(h), choice->show(h);
        columns->eqBeside = z.big && h.kind == Hand::Kick;
        if (h.kind != Hand::BrkSeq) columns->show(h);
        if (h.kind == Hand::Drum) drumV->show(h.n);
        if (h.kind == Hand::Break) breakV->byRole(h.group == "BRK MIX");
        if (h.kind == Hand::Kick && h.group.startsWith("EQ/")) eqs->show(h.group.contains("MID") ? 1 : h.group.contains("KICK") ? 2 : 0);
    }
    lanes->inHand(sound ? s : over ? was : h);   // (29 Dec 2026: with a key in hand no lane is filled, as drawn: OUT stayed lit beside THE WHITE KEYS PLAY)
    lay();
    list->setVisible(! keysIn);
    if (dropsV != nullptr) dropsV->setVisible(keysIn);
    if (live != nullptr) live->setVisible(keysIn && ! over);
    soundHead->setVisible(sound);
    kickV->setVisible(sound && h.kind == Hand::Kick);
    drumV->setVisible(sound && h.kind == Hand::Drum);
    breakV->setVisible(sound && (h.kind == Hand::Break || h.kind == Hand::BrkSeq));
    outV->setVisible(sound && h.kind == Hand::Out);
    choice->setVisible(sound && ! z.rows.isEmpty());
    columns->setVisible(sound && h.kind != Hand::BrkSeq);
    seqs->setVisible(sound && h.kind == Hand::BrkSeq);
    eqs->setVisible(sound && ! z.side.isEmpty());
    machine->setVisible(! over && h.kind == Hand::Fm1);
    if (lib != nullptr) lib->setVisible(! over && h.kind == Hand::Library);
    if (drop != nullptr) drop->setVisible(dropping);
    if (text != nullptr) text->toFront(false);
    if (first != nullptr) first->toFront(false);
    if (noCore != nullptr) noCore->toFront(false);
    foot->handMoved();
    if (live != nullptr) live->handMoved(), dropsV->handMoved();
    repaint(z.sound);
}

// ---- laid out again at every size; never a picture stretched ----
void Main::resized()
{
    const auto was_ = z;
    z = Zones::of(getWidth(), getHeight(), h);
    if (was_.big != z.big || was_.rows.isEmpty() != z.rows.isEmpty()) show(); else lay();   // (the EQs come beside the wave, or go; a group's room too)
}
void Main::lay()
{
    if (getWidth() < 10) return;
    const auto old = z;
    z = Zones::of(getWidth(), getHeight(), h);
    top->setBounds(z.top);
    top->lay(z.list.getRight(), z.W, z.H);
    list->setBounds(z.list);
    if (dropsV != nullptr) dropsV->setBounds(z.list);
    foot->left = lanes->left = z.lw;
    lanes->setBounds(z.grid);
    foot->setBounds(z.keys);
    pats->setBounds(z.pats);
    line->nameWidth(z.x - 10);
    line->setBounds(z.help.withTrimmedLeft(10).withTrimmedRight(10));
    soundHead->setBounds(z.head);
    for (auto* k : { (juce::Component*) kickV.get(), (juce::Component*) breakV.get(), (juce::Component*) drumV.get(), outV.get() }) k->setBounds(z.pic);
    if (! z.rows.isEmpty()) choice->setBounds(z.rows);
    (h.kind == Hand::BrkSeq ? (juce::Component*) seqs.get() : columns.get())->setBounds(z.sheet);
    if (! z.side.isEmpty()) eqs->setBounds(z.side);
    machine->setBounds(z.sound);
    if (live != nullptr) live->setBounds(z.sound);
    if (lib != nullptr) lib->setBounds(z.sound);
    if (drop != nullptr) drop->setBounds(z.sound);
    if (text != nullptr) text->setBounds(z.sound);
    if (noCore != nullptr) noCore->setBounds(z.sound);
    if (first != nullptr) first->setBounds(z.head);
    if (old.sound != z.sound || old.sheet != z.sheet || old.W != z.W || old.H != z.H) repaint();
}

void Main::paint(juce::Graphics& g)
{
    painted(*this);
    g.fillAll(col(Role::bg));
    if (soundHead->isVisible()) panel(g, juce::Rectangle<int>(z.pic.getX(), z.head.getY(), z.pic.getWidth(), z.pic.getBottom() - z.head.getY()).toFloat());
    if (dropping || text != nullptr) panel(g, z.sound.toFloat());
}

std::unique_ptr<juce::Component> Main::pictureOf(const juce::String& key, XModel::Ad a)
{
    if (key == "BREAK STEPS") return std::make_unique<BreakSteps>(c, lanes->steps, *breakV, wrote);
    return picture(c, key, a, Form::Tile);
}

// ---- Actions: what the parts ask of the window ----
void Main::say(const juce::String& s, Tone t) { line->say(s, t, t == Tone::Bad ? 9000 : 5000); }
void Main::ask(juce::Component& over, const juce::String& t, const juce::String& s, const juce::StringArray& a, std::function<void(int)> f) { Ask::open(over, t, s, a, std::move(f)); }
void Main::rename(juce::Component& over, const juce::String& now, std::function<void(juce::String)> f) { Ask::name(over, "ITS NAME", now, 24, std::move(f)); }
juce::Component* Main::hello() { return first.get(); }
void Main::menu() { MainMenu::open(*this); }
juce::Component& Main::sign() { return *top; }

void Main::changeListenerCallback(juce::ChangeBroadcaster*)
{
    const auto& d = proc.desk;
    if (deskSeen == d.serial) return;
    deskSeen = d.serial;
    if (d.text.isNotEmpty()) line->say(d.text + (d.busy() && d.percent > 0 && d.percent < 100 ? " " + juce::String(d.percent) + "%" : juce::String()), d.failed ? Tone::Bad : d.busy() ? Tone::Said : Tone::Good, d.failed ? 30000 : d.busy() ? 4000 : 9000);
}

void Main::tick()
{
    if (! held.empty() && ! hasKeyboardFocus(true)) letGo();            // (another window has the keyboard: their release never comes)
    if (const int s = proc.controllerState(); s != controller) {
        if (s == 2) say(proc.bufferMs() > 6.0 ? "THE FM-1 PLAYS THIS. THE DAW'S BUFFER IS " + juce::String(proc.bufferMs(), 1) + " MS: LOWER, IT ANSWERS FASTER" : juce::String("THE FM-1 PLAYS THIS"), Tone::Good);
        else if (s == 1) say(controller == 2 ? "THE FM-1 IS GONE: UNPLUGGED?" : "WAITING FOR THE FM-1", controller == 2 ? Tone::Bad : Tone::Said);
        controller = s;
    }
}

// ---- the mouse, wherever it is ----
void Main::mouseDown(const juce::MouseEvent& e)
{
    auto* k = e.eventComponent;
    auto in = [k](juce::Component* p) { return p != nullptr && (p == k || p->isParentOf(k)); };
    place = in(lanes.get()) ? InLanes : in(pats.get()) ? InPatterns : in(list.get()) ? InList : k == this || in(top.get()) || in(foot.get()) ? place : InSound;
    // (a list the press has just opened keeps the keyboard: ESC is its own)
    if (Menu::now() == nullptr && (! hasKeyboardFocus(true) || ! k->hasKeyboardFocus(true))) if (! dynamic_cast<juce::TextEditor*>(k)) grabKeyboardFocus();
    if (first != nullptr) {
        kept().setValue("helloSeen", true);
        // (its own buttons act at the mouse's release: it is seen no more, and goes after)
        if (! in(first.get())) first.reset(); else juce::Timer::callAfterDelay(1200, [me = juce::Component::SafePointer<Main>(this)] { if (me != nullptr) me->first.reset(); });
    }
}
void Main::mouseEnter(const juce::MouseEvent& e)
{
    if (e.eventComponent == this) return;
    for (const bool midi : { false, true }) if (e.eventComponent == pats->named(midi ? "MIDI" : "AUDIO")) {
        Exporter::What w;
        w.kind = midi ? Exporter::Notes : Exporter::Loop, w.at = pats->inHand();
        proc.exporter->ready(w);
    }
}

// ---- the computer's keyboard ----
void Main::letGo()
{
    const auto all = held;
    held.clear();
    for (auto& [code, a] : all) playKey(a, false);
}
bool Main::playKey(int a, bool down)
{
    const auto& k = KeyMap::get().actions()[(size_t) a];
    if (k.kind == KeyAction::White || k.kind == KeyAction::Black) { proc.send(P::CmdKey, proc.keyIndex(k.kind == KeyAction::Black, k.index), down ? 100 : 0); return true; }
    if (k.kind == KeyAction::Button && (k.index == LB_SEL || k.index == LB_REC)) { proc.send(P::CmdButton, k.index, down ? 1 : 0); return true; }
    return false;
}
bool Main::keyStateChanged(bool)
{
    bool used = false;
    for (auto i = held.begin(); i != held.end();)
        if (! juce::KeyPress::isKeyCurrentlyDown(i->first)) { const int a = i->second; i = held.erase(i); playKey(a, false); used = true; } else ++i;
    return used;
}
bool Main::copy(bool paste)
{
    if (place == InLanes) { if (paste) lanes->steps.paste(lanes->steps.cursor); else lanes->steps.copy(); return true; }
    if (place == InPatterns) { const int p = pats->inHand(); if (paste) pats->paste(p); else pats->copy(p); return true; }
    if (soundHead->isVisible()) if (auto* b = dynamic_cast<Button*>(soundHead->part(paste ? "paste" : "copy"))) { b->pressed(); return true; }
    return false;
}
void Main::act(int i)
{
    const auto& k = KeyMap::get().actions()[(size_t) i];
    if (k.kind == KeyAction::Turn) { if (k.index == KeyAction::Tempo) proc.send(P::CmdTempo, 0, k.dir); else proc.breakStep(k.dir); return; }
    if (k.kind == KeyAction::Button) { if (k.index == LB_PLAY) top->play(); else press(proc, k.index); return; }
    switch (k.index) {
    case KeyAction::NavUndo: proc.history(P::HistUndo); break;
    case KeyAction::NavRedo: proc.history(P::HistRedo); break;
    case KeyAction::NavAB: proc.history(P::HistAB); break;
    case KeyAction::NavCopy: copy(false); break;
    case KeyAction::NavPaste: copy(true); break;
    case KeyAction::NavBreaks: take({ Hand::Break }); list->open(Shelf::Breaks); list->find(); break;
    case KeyAction::NavPlaylist: take({ Hand::Break }); list->open(Shelf::Playlist); break;
    case KeyAction::NavManager: if (h.kind == Hand::Fm1) back(); else take({ Hand::Fm1 }); break;
    case KeyAction::NavKeys: MainMenu::keys(*this); break;
    case KeyAction::NavFull: case KeyAction::NavBorderless: if (outside.screen) outside.screen(! outside.whole()); break;
    default: break;
    }
}
bool Main::keyPressed(const juce::KeyPress& k)
{
    using K = juce::KeyPress;
    const auto mods = k.getModifiers();
    const int code = juce::CharacterFunctions::toUpperCase((juce::juce_wchar) k.getKeyCode());
    if (first != nullptr && ! k.isKeyCode(K::tabKey)) { kept().setValue("helloSeen", true); first.reset(); }
    if (k == K(K::F1Key)) { line->on(! HelpLine::isOn()); say(HelpLine::isOn() ? "THE HELP IS BACK" : "THE HELP IS OFF. F1: IT COMES BACK"); return true; }
    if (k.isKeyCode(K::tabKey)) return false;                          // (from one thing to the next: JUCE's)

    if (mods.isCommandDown()) {
        if (code == 'Z') { proc.history(mods.isShiftDown() ? P::HistRedo : P::HistUndo); return true; }
        if (code == 'F') { if (! list->isVisible()) back(); list->find(); place = InList; return true; }
        if (code == 'A' || code == 'X') { if (code == 'A') place = InLanes; return lanes->keyPressed(k); }
        if (code == 'C') return copy(false);
        if (code == 'V') return copy(true);
        if (place == InLanes && lanes->keyPressed(k)) return true;
    }
    if (k.isKeyCode(K::escapeKey)) {
        if (place == InLanes && lanes->keyPressed(k)) return true;
        if (dropping && drop != nullptr && drop->keyPressed(k)) return true;
        if (text != nullptr || dropping) { back(); return true; }
        if (h.kind > Hand::Out) { if (h.kind == Hand::Library && list->escape()) return true; back(); return true; }
        if (h.group.isNotEmpty()) { if (h.kind == Hand::BrkSeq || ! columns->shut()) group({}); return true; }
        if (list->escape() || lanes->keyPressed(k)) return true;
        if (outside.whole && outside.whole()) { outside.screen(false); return true; }
        return false;
    }
    const bool arrow = k.isKeyCode(K::leftKey) || k.isKeyCode(K::rightKey) || k.isKeyCode(K::upKey) || k.isKeyCode(K::downKey);
    if (place == InLanes && lanes->keyPressed(k)) return true;
    if (arrow && ! mods.isAnyModifierKeyDown() && list->isVisible())
        return list->step(k.isKeyCode(K::leftKey) ? -1 : k.isKeyCode(K::rightKey) ? 1 : 0, k.isKeyCode(K::upKey) ? -1 : k.isKeyCode(K::downKey) ? 1 : 0);
    if (k.isKeyCode(K::returnKey) && list->isVisible()) return list->enter();

    const int a = KeyMap::get().actionOf(k, 0);
    if (a < 0) return false;
    const auto& act_ = KeyMap::get().actions()[(size_t) a];
    if (act_.kind == KeyAction::White || act_.kind == KeyAction::Black || (act_.kind == KeyAction::Button && (act_.index == LB_SEL || act_.index == LB_REC))) {
        if (held.count(k.getKeyCode()) == 0) { held[k.getKeyCode()] = a; ++played; playKey(a, true); }
        return true;
    }
    // (what turns a page of the FM-1's screen has nothing to turn here)
    const bool mine = (act_.kind == KeyAction::Turn && act_.index >= KeyAction::Tempo) || (act_.kind == KeyAction::Button && (act_.index == LB_PLAY || act_.index == LB_SAVE || act_.index == LB_OCTDN || act_.index == LB_OCTUP))
                      || (act_.kind == KeyAction::Nav && act_.index > KeyAction::NavSave && act_.index != KeyAction::NavScreen);
    if (! mine) return false;
    act(a);
    return true;
}

// ---- files let go over the window ----
static bool isBak(const juce::String& f) { return f.endsWithIgnoreCase(".bak"); }
bool Main::isInterestedInFileDrag(const juce::StringArray& f)
{
    for (auto& s : f) if (isBak(s) || OwnBreaks::reads(s) || Library::brings(juce::File(s))) return true;
    return false;
}
void Main::fileDragEnter(const juce::StringArray& f, int, int)
{
    const auto& s = f[0];
    line->say(isBak(s) ? "LET GO: AN FM-1'S COPY. YOU ARE ASKED WHERE IT GOES" : OwnBreaks::reads(s) ? "LET GO: A SOUND, CUT IN SLICES FOR A BREAK OF YOURS"
              : f.size() > 1 || ! juce::File(s).hasFileExtension("lbkick;lbdrum") ? "LET GO: KEPT IN YOUR LIBRARY" : "LET GO: A SOUND. YOU ARE ASKED WHERE IT GOES", Tone::Said, 1200);
}
void Main::fileDragExit(const juce::StringArray&) { line->hush(); }
void Main::filesDropped(const juce::StringArray& f, int, int) { files(f); }
void Main::files(const juce::StringArray& all)
{
    juce::StringArray sounds, ours;
    for (auto& s : all) {
        if (isBak(s)) { backupIn(juce::File(s)); return; }
        if (OwnBreaks::reads(s)) sounds.add(s); else if (Library::brings(juce::File(s))) ours.add(s);
    }
    if (! sounds.isEmpty()) {
        if (! list->isVisible() || h.kind != Hand::Break) take({ Hand::Break });
        list->filesDropped(sounds, 0, 0);
        return;
    }
    if (ours.size() == 1 && juce::File(ours[0]).hasFileExtension("lbkick;lbdrum;lbpreset")) { soundIn(juce::File(ours[0])); return; }
    if (! ours.isEmpty()) proc.library->bring(ours, [me = juce::Component::SafePointer<Main>(this)](bool ok, const juce::String& s) { if (me != nullptr) me->say(s, ok ? Tone::Good : Tone::Bad); });
    else say("THIS ISN'T A FILE IT KNOWS: A SOUND, A KICK, A PRESET, AN FM-1'S .BAK", Tone::Bad);
}
void Main::backupIn(const juce::File& f)
{
    if (! f.existsAsFile()) return;
    Ask::open(top->sign(), f.getFileName(), "All that an FM-1 had, the day it was kept. Into this project: UNDO takes it back. Onto the FM-1: what it has now is kept first.", { "INTO THIS PROJECT", "ONTO MY FM-1", "NOT NOW" },
              [me = juce::Component::SafePointer<Main>(this), f](int i) {
                  if (me == nullptr) return;
                  if (i == 0) me->proc.desk.getFile(f);
                  else if (i == 1) { me->take({ Hand::Fm1 }); me->machine->prepare({ Fm1Desk::Way::SendFile, 0, -1, f }); }
              });
}
void Main::soundIn(const juce::File& f)
{
    const bool kick = f.hasFileExtension("lbkick"), preset = f.hasFileExtension("lbpreset");
    const auto me = juce::Component::SafePointer<Main>(this);
    const auto n = f.getFileNameWithoutExtension();
    auto keep = [me, f] { me->proc.library->bring(juce::StringArray(f.getFullPathName()), [me](bool ok, const juce::String& s) { if (me != nullptr) me->say(s, ok ? Tone::Good : Tone::Bad); }); };
    if (preset) {
        Ask::open(*soundHead, n, "A whole project: its kicks, its patterns, its settings, in place of what is here. UNDO takes it back.", { "OPEN IT", "ONLY KEEP IT", "NOT NOW" }, [me, f, n, keep](int i) {
            juce::MemoryBlock b;
            if (me == nullptr) return;
            if (i == 1) keep();
            if (i == 0) { const bool ok = f.loadFileAsData(b) && me->proc.openProject(b, n); me->say(ok ? n + " IS OPEN" : n + " COULDN'T BE READ", ok ? Tone::Good : Tone::Bad); }
        });
        return;
    }
    if (h.kind != (kick ? Hand::Kick : Hand::Drum)) take(kick ? Hand { Hand::Kick, juce::jmax(0, x.m.kslot - 1) } : Hand { Hand::Drum, 1 });
    LibSound s;
    juce::String why;
    if (! proc.library->fromFile(f, s, why)) { say(why.isNotEmpty() ? why : n + " COULDN'T BE READ", Tone::Bad); return; }
    const auto to = kick ? "KICK " + juce::String(h.n + 1) : juce::String(Library::kindName(LibSound::Drum, s.sub));
    if (! kick && h.n != s.sub + 1) take({ Hand::Drum, s.sub + 1 });
    Ask::open(*soundHead, s.name.isNotEmpty() ? s.name : n, "In the place of " + to + ", or only kept in your library. UNDO takes it back.", { "IN " + to + "'S PLACE", "ONLY KEEP IT", "NOT NOW" }, [me, s, keep](int i) {
        if (me == nullptr) return;
        if (i == 0) me->proc.library->take(s); else if (i == 1) keep();
    });
}
void Main::choose(const juce::String& title, const juce::String& what, bool save, std::function<void(juce::File)> then)
{
    chooser = std::make_unique<juce::FileChooser>(title, juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("LOAF BREAKER"), what);
    chooser->launchAsync(save ? juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting
                              : juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                         [then = std::move(then)](const juce::FileChooser& q) { if (const auto f = q.getResult(); f != juce::File()) then(f); });
}
} // namespace win
