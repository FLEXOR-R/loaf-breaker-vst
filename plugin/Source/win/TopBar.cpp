// TopBar.h says what this is
#include "TopBar.h"
#include "../HostSide.h"

namespace win
{
using P = LoafBreakerProcessor;
static double nowMs() { return juce::Time::getMillisecondCounterHiRes(); }

void press(P& p, int b) { p.send(P::CmdButton, b, 1), p.send(P::CmdButton, b, 0); }

std::shared_ptr<Own> tempoFrom(Ctx& c)
{
    auto& p = c.proc;
    auto sync = [&p] { return p.params.getRawParameterValue("sync")->load() > 0.5f; };
    const bool alone = p.wrapperType == juce::AudioProcessor::wrapperType_Standalone;
    auto v = own("THE TEMPO COMES FROM", { "OWN TEMPO", "DAW TEMPO", "DAW AND PLAY" }, [&p, sync, alone] { return alone || ! sync() ? 0 : p.hostSide->dawPlays() ? 2 : 1; },
                 [&p, sync](int i) {
                     if (sync() != (i > 0)) { auto* q = p.params.getParameter("sync"); q->beginChangeGesture(); q->setValueNotifyingHost(i > 0 ? 1.0f : 0.0f); q->endChangeGesture(); }
                     if (i > 0) p.hostSide->setDawPlays(i == 2);
                 });
    v->says = alone ? "No DAW here: it plays at its own tempo, the one beside."
                    : "Its own, the DAW's, or the DAW's with its PLAY starting this one on the bar.";
    return v;
}

// ---- LOAF LORD and the letters ----
class TopBar::Face : public Touch
{
public:
    explicit Face(TopBar& t) : Touch(t.c), bar(t)
    {
        setName("name");
        help.name = "LOAF BREAKER", help.sentence = "Which version this is, the manual, who made it.";
        onClick = [this] { if (bar.about) bar.about(); };
    }
    TopBar& bar;
    void paint(juce::Graphics& g) override
    {
        painted(*this);
        const int h = getHeight();
        const uint64_t of = (uint64_t) h;
        still.draw(g, getLocalBounds(), of, [h](juce::Graphics& q) {
            if (const auto f = ui::face(); f.isValid()) q.drawImage(f, juce::Rectangle<float>(0.0f, 0.0f, (float) h, (float) h), juce::RectanglePlacement::centred);
            ui::name(q, { (float) h + 8.0f, 1.0f, (float) (h - 2) * 450.0f / 130.0f, (float) (h - 2) }, col(Role::ink));
        });
        if (ringed()) ring(g, getLocalBounds().toFloat());
    }
private:
    Still still;
};

// ---- the tempo: dragged, typed, beaten on its BPM ----
struct TempoValue : Value
{
    Ctx& c;
    juce::StringArray all = numbers(40, 300, 1);
    int want = -1;
    double at_ = 0.0;
    explicit TempoValue(Ctx& cc) : c(cc) {}
    bool daws() const { return c.proc.dawTempo(); }
    float bpm() const { return daws() ? c.proc.tempoNow() : want >= 0 && nowMs() - at_ < 500.0 ? (float) (want + 40) : c.x.m.bpm; }
    juce::String name() override { return "TEMPO"; }
    juce::String text() override { return juce::String(bpm(), 1); }
    float at() override { return juce::jlimit(0.0f, 1.0f, (bpm() - 40.0f) / 260.0f); }
    const juce::StringArray* list() override { return &all; }
    int index() override { return juce::jlimit(0, all.size() - 1, juce::roundToInt(bpm()) - 40); }
    int state() override { return daws() ? 2 : 0; }
    juce::String why() override { return daws() ? "IT FOLLOWS THE DAW" : ""; }
    juce::String sentence() override { return daws() ? "The DAW says it. OWN TEMPO, beside, takes it back." : "Beats a minute. A click on it: typed. A few clicks on BPM: beaten by hand."; }
    juce::String start() override { return "170"; }
    bool toStart() override { set(130); return true; }
    void begin() override { ++c.proc.handsOn; }
    void end() override { --c.proc.handsOn; }
    void set(int i) override
    {
        i = juce::jlimit(0, all.size() - 1, i);
        const int now = index();
        if (i == now || daws()) return;
        c.proc.editName("TEMPO");
        c.proc.send(P::CmdTempo, 0, i - now);
        want = i, at_ = nowMs();
    }
    void put(float f) override { set(juce::roundToInt(f * (float) (all.size() - 1))); }
    void step(int n) override { set(index() + n); }
    int nearest(const juce::String& t) override { const double b = t.retainCharacters("0123456789.,").replaceCharacter(',', '.').getDoubleValue(); return b >= 20.0 && b <= 999.0 ? juce::jlimit(0, 260, juce::roundToInt(b) - 40) : -1; }
};
ValueRef tempoValue(Ctx& c) { return std::make_shared<TempoValue>(c); }
class TopBar::Tempo : public Control
{
public:
    explicit Tempo(TopBar& t) : Control(t.c, std::make_shared<TempoValue>(t.c)), bar(t) { setName("tempo"); }
    TopBar& bar;
    std::vector<double> beats;
    bool onBpm = false;
    int split() const { return 58; }
    void tap()
    {
        const double t = nowMs();
        if (! beats.empty() && t - beats.back() > 2000.0) beats.clear();
        beats.push_back(t);
        if (beats.size() > 8) beats.erase(beats.begin());
        if (beats.size() < 3) { c.go.say(beats.size() == 1 ? "BEAT THE TEMPO: A FEW MORE" : "ONE MORE"); return; }
        const double each = (beats.back() - beats.front()) / (double) (beats.size() - 1);
        v->begin();
        v->set(juce::roundToInt(60000.0 / each) - 40);
        v->end();
        refresh();
        c.go.say("TEMPO " + v->text());
    }
    void mouseMove(const juce::MouseEvent& e) override { if (const bool b = e.x >= split() && ! isTyping(); b != onBpm) { onBpm = b; repaint(); } }
    void mouseExit(const juce::MouseEvent& e) override { onBpm = false; Control::mouseExit(e); }
    void click(const juce::MouseEvent& e) override { if (e.x >= split()) { if (now.state < 2) tap(); } else Control::click(e); }
    void twice(const juce::MouseEvent& e) override { if (e.x < split()) Control::twice(e); }   // (a beat is a quick click)
    void right(const juce::MouseEvent&) override
    {
        MenuAsk a;
        a.title = "TEMPO";
        auto to = [this](const char* n, int b) { return Item { .text = n, .right = juce::String(b), .act = [this, b] { v->begin(); v->set(b - 40); v->end(); refresh(); }, .dim = now.state >= 2 || b < 40 || b > 300, .why = "IT FOLLOWS THE DAW" }; };
        const int b = juce::roundToInt(static_cast<TempoValue&>(*v).bpm());
        a.items = { to("AS IT CAME", 170), to("HALF", b / 2), to("TWICE", b * 2) };
        a.items.push_back({ .text = "TYPE IT", .act = [this] { typing(); }, .dim = now.state >= 2, .why = "IT FOLLOWS THE DAW", .rule = true });
        for (int q : { 95, 140, 160, 170, 180, 190, 200, 220 }) { auto i = to("", q); i.text = juce::String(q), i.right = {}, i.on = q == b, i.rule = q == 95; a.items.push_back(i); }
        Menu::open(*this, std::move(a), &c.help);
    }
    Help helpNow() override { auto h = Control::helpNow(); h.key = { "CLICK", "TYPE", "ON BPM", "BEAT IT" }; return h; }
    void paint(juce::Graphics& g) override
    {
        painted(*this);
        const auto r = getLocalBounds().toFloat();
        box(g, r, Role::well, over || down ? Role::heldLine : Role::line);
        text(g, now.text, r.withTrimmedLeft(8.0f), 21.0f, Bold, now.state >= 2 ? Role::mid : Role::value);
        text(g, onBpm && now.state < 2 ? "BEAT" : "BPM", r.withTrimmedRight(6.0f), 13.0f, Semi, onBpm && now.state < 2 ? Role::ink : Role::dim, juce::Justification::centredRight);
        if (ringed()) ring(g, r);
    }
protected:
    juce::Rectangle<int> written() const override { return getLocalBounds().withTrimmedRight(34); }
};

// ---- how loud: the short term's LUFS (3 s), and the two peaks ----
class TopBar::Meter : public Touch
{
public:
    explicit Meter(TopBar& t) : Touch(t.c)
    {
        setName("meter");
        help.name = "LOUDNESS", help.sentence = "What leaves, over the last three seconds, in LUFS; under it the peaks, left and right.";
    }
    juce::String said = "-";
    int w[2] {}, bars = 0;
    bool hot = false;
    double at = 0.0;
    void look(float l, float r, bool playing)
    {
        const double t = nowMs();
        if (t - at > 250.0) {            // (a figure one can read)
            at = t;
            const float db = c.proc.lufsS.load();
            const auto s = db < -60.0f ? juce::String("-") : juce::String(db, 1);
            const bool h = c.proc.tpDb.load() > 0.0f && playing;
            if (s != said || h != hot) { said = s, hot = h; repaint(0, 0, getWidth(), getHeight() - 9); }
        }
        const float v[2] = { l, r };
        for (int i = 0; i < 2; ++i) {
            const float db = juce::Decibels::gainToDecibels(v[i], -60.0f);
            const int k = juce::roundToInt((float) getWidth() * juce::jlimit(0.0f, 1.0f, (db + 48.0f) / 48.0f));
            if (k != w[i]) { const int a = juce::jmin(k, w[i]), b = juce::jmax(k, w[i]); w[i] = k; repaint(a, getHeight() - 9 + i * 4, b - a, 2); }
        }
    }
    void paint(juce::Graphics& g) override
    {
        painted(*this);
        const float h = (float) getHeight();
        const float lt = width("-10.8", 16.0f, Bold) + 2.0f;
        if (g.getClipBounds().getY() < getHeight() - 9) {
            text(g, said, { 0.0f, 0.0f, lt + 8.0f, h - 9.0f }, 16.0f, Bold, said == "-" ? Role::dim : Role::ink);
            text(g, hot ? "PEAK" : "LUFS", { lt + 3.0f, 0.0f, 40.0f, h - 9.0f }, 13.0f, Semi, hot ? Role::bad : Role::dim);
        }
        for (int i = 0; i < 2; ++i) {
            const float y = h - 9.0f + (float) i * 4.0f;
            g.setColour(col(Role::rail)); g.fillRect(0.0f, y, (float) getWidth(), 2.0f);
            g.setColour(col(hot ? Role::bad : Role::heldLine)); g.fillRect(0.0f, y, (float) w[i], 2.0f);
        }
    }
};

TopBar::TopBar(Ctx& cc, Fm1Panel& page) : c(cc), board(cc, *this, P::PcModel | P::PcBeat | P::PcHist | P::PcLevels)
{
    setName("top bar");
    setInterceptsMouseClicks(false, true);
    face = std::make_unique<Face>(*this);
    tempo = std::make_unique<Tempo>(*this);
    meter = std::make_unique<Meter>(*this);
    fm1 = std::make_unique<Fm1Sign>(c, page);
    for (auto* k : { (juce::Component*) face.get(), (juce::Component*) tempo.get(), (juce::Component*) meter.get(), (juce::Component*) fm1.get() }) addAndMakeVisible(k);
    auto button = [this](Button& b, const char* n, const char* s, float size) -> Button* { b.help.name = n, b.help.sentence = s, b.size = size; return &b; };
    playB = button(board.add<Button>(Icon::play, "PLAY", [this] { play(); }), "PLAY", "The break loops at the tempo, with the pattern in hand.", 18.0f);
    playB->face.main = true;
    playB->help.key = { "SPACE", "PLAY, STOP" };
    recB = button(board.add<Button>(Icon::record, "REC", [this] { press(c.proc, LB_REC); }), "REC", "What the keys play is written in the pattern. Again: it stops.", 14.0f);
    recB->signColour = Role::kick;
    from = &board.add<Pick>(tempoFrom(c), Pick::Boxed);
    from->names = juce::StringArray(juce::String());
    from->size = 14.0f;
    undoB = button(board.add<Button>(Icon::undo, "", [this] { c.proc.history(P::HistUndo); }), "UNDO", "", 14.0f);
    redoB = button(board.add<Button>(Icon::redo, "", [this] { c.proc.history(P::HistRedo); }), "REDO", "", 14.0f);
    undoB->acts = [this] { return steps(true); }, redoB->acts = [this] { return steps(false); };
    aB = button(board.add<Button>("A", [this] { ab(0); }), "A", "Two versions of the whole project: this one is A.", 16.0f);
    bB = button(board.add<Button>("B", [this] { ab(1); }), "B", "Two versions of the whole project: this one is B.", 16.0f);
    toB = button(board.add<Button>("A TO B", [this] { c.proc.history(P::HistCopy); }), "A TO B", "The other version becomes the same as the one in hand.", 13.0f);
    for (auto* b : { aB, bB }) b->acts = [this] {
        MenuAsk a;
        a.items.push_back({ .text = c.x.hist.ab ? "B TO A" : "A TO B", .right = "THE SAME ON BOTH", .act = [this] { c.proc.history(P::HistCopy); } });
        return a;
    };
    menuB = button(board.add<Button>(Icon::menu, "MENU", [this] { if (menu) menu(); }), "MENU", "Projects, presets, the look, the zoom, the computer's keys, the DAW.", 14.0f);
    board.told = [this](const XModel::Moved& m) { told(m); };
}
TopBar::~TopBar() = default;
void TopBar::play() { press(c.proc, LB_PLAY); }
void TopBar::tap() { tempo->tap(); }
void TopBar::ab(int side) { if (c.x.hist.ab != side) c.proc.history(P::HistAB); }
void TopBar::paint(juce::Graphics&) {}
juce::Component* TopBar::named(const juce::String& n) const
{
    static const char* const N[] = { "PLAY", "REC", "UNDO", "REDO", "A", "B", "A TO B", "MENU" };
    Button* const B[] = { playB, recB, undoB, redoB, aB, bB, toB, menuB };
    for (int i = 0; i < 8; ++i) if (n == N[i]) return B[i];
    return n == "TEMPO" ? tempo.get() : n == "FROM" ? from : n == "NAME" ? (juce::Component*) face.get() : n == "FM-1" ? (juce::Component*) fm1.get() : n == "LOUDNESS" ? meter.get() : nullptr;
}

// the steps there are to take back (or again), the latest first: one of them picked, it and all those after it
MenuAsk TopBar::steps(bool undo)
{
    MenuAsk a;
    a.title = undo ? "UNDO, BACK TO BEFORE" : "REDO, UP TO";
    const auto l = c.proc.histNames(undo, 40);
    for (int i = 0; i < l.size(); ++i)
        a.items.push_back({ .text = l[i].isEmpty() ? juce::String("A CHANGE") : l[i], .right = i == 0 ? "" : juce::String(i + 1), .act = [this, undo, n = i + 1] { for (int k = 0; k < n; ++k) c.proc.history(undo ? P::HistUndo : P::HistRedo); } });
    if (l.isEmpty()) a.items.push_back({ .text = undo ? "NOTHING TO UNDO" : "NOTHING TO DO AGAIN", .dim = true });
    a.least = 220;
    return a;
}

void TopBar::told(const XModel::Moved& m)
{
    if (m.has(P::PcBeat | P::PcModel)) {
        const bool on = c.x.beat.playing != 0;
        if (playB->sign != (on ? Icon::stop : Icon::play) || m.all) { playB->sign = on ? Icon::stop : Icon::play; playB->set(on ? "STOP" : "PLAY"); playB->help.name = on ? "STOP" : "PLAY"; playB->repaint(); playB->tell(); }
        recB->on(c.x.m.padon[11] != 0);
        tempo->refresh(), from->refresh();
    }
    if (m.has(P::PcLevels)) meter->look(c.x.level[0], c.x.level[1], c.x.beat.playing != 0);
    if (m.has(P::PcHist)) {
        const auto& h = c.x.hist;
        undoB->nothing(h.undo ? "" : "NOTHING TO UNDO"), redoB->nothing(h.redo ? "" : "NOTHING TO DO AGAIN");
        undoB->help.sentence = h.undo ? "It takes back: " + h.undoWhat + "." : juce::String(), redoB->help.sentence = h.redo ? "It does again: " + h.redoWhat + "." : juce::String();
        undoB->help.key = { "CTRL Z", "", "RIGHT CLICK", "THE LIST" }, redoB->help.key = { "CTRL Y", "", "RIGHT CLICK", "THE LIST" };
        undoB->tell(), redoB->tell();
        aB->on(h.ab == 0), bB->on(h.ab == 1);
        toB->set(h.ab ? "B TO A" : "A TO B");
        toB->help.name = h.ab ? "B TO A" : "A TO B";
        toB->nothing(h.abSame ? "A AND B ARE THE SAME" : "");
        if (! first && h.serial != histSaid && h.said.isNotEmpty()) c.go.say(h.said);
        histSaid = h.serial, first = false;
    }
}

void TopBar::lay(int listEnd, int W, int H)
{
    const bool tall = H >= 900, small = W < 1160;
    const int bh = tall ? 36 : small ? 28 : 32, y = juce::roundToInt((float) (getHeight() - bh) * 0.5f);
    face->setBounds(8, y - 1, juce::jmin(listEnd - 8, bh + 2 + 8 + juce::roundToInt((float) bh * 450.0f / 130.0f)), bh + 2);
    int x = listEnd + 8;
    auto put = [&](juce::Component* k, int w, int gap) { k->setVisible(true); k->setBounds(x, y, w, bh); x += w + gap; };
    playB->size = tall ? 20.0f : 18.0f;
    put(playB, tall ? 112 : small ? 80 : 92, 2);
    put(recB, 56, 8);
    put(tempo.get(), 92, 2);
    from->setVisible(! small);
    if (! small) put(from, 102, 0);
    x += 8;
    put(undoB, 32, 2), put(redoB, 32, 8);
    put(aB, 28, 2), put(bB, 28, 2);
    toB->setVisible(! small);
    if (! small) put(toB, 52, 2);
    x += 10;
    const int mw = small ? 34 : 66;
    menuB->words = small ? juce::String() : juce::String("MENU");
    menuB->setBounds(W - 8 - mw, y, mw, bh);
    const int fw = Fm1Sign::wantedWidth(W), fx = W - 8 - mw - 6 - fw;
    fm1->setBounds(fx, y, fw, bh);
    const int room = juce::jmin(tall ? 250 : 76, fx - 8 - x);
    meter->setVisible(! small && room >= 70);
    meter->setBounds(x, y, juce::jmax(1, room), bh);
}
} // namespace win
