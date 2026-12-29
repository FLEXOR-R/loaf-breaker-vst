// The two rows of choices over the sheet, and BRK SEQ's own sheet (Sheets.h)
#include "Sheets.h"

namespace win
{
// ---- BRK SEQ's places ----
namespace { enum { READY = 1, SCHEMES = 27, BP = 41, CHAINS = 57 }; }   // (lb_bseq_names' order; WinSheets holds the core to it)
int seqPlaces(Ctx& c, juce::StringArray& names)
{
    static juce::StringArray of[2];
    auto& l = of[c.proc.ownEdition() ? 1 : 0];
    if (l.isEmpty()) {
        char t[96][16] {};
        int n = 0;
        c.proc.silent(false, [&](Core& q) { if (q.bseqNames != nullptr) n = juce::jmin(96, q.bseqNames(&t[0][0], 96)); });
        for (int i = 0; i < n; ++i) l.add(juce::String::fromUTF8(t[i]));
    }
    names = l;
    return l.size();
}
void seqTo(Ctx& c, int place)
{
    juce::StringArray n;
    if (place < 0 || place >= seqPlaces(c, n)) return;
    c.proc.editName("BRK SEQ TO " + n[place]);
    c.proc.bseqEdit(7, place, 0);
}
MenuAsk seqMenu(Ctx& c)
{
    juce::StringArray n;
    const int all = seqPlaces(c, n), at = c.x.bseq.at;
    MenuAsk a;
    a.columns = 4;
    auto put = [&](const char* title, int from, int to) {
        if (from < all) a.items.push_back({ .text = title, .title = true });
        for (int i = from; i < juce::jmin(to, all); ++i) a.items.push_back({ .text = n[i], .act = [&c, i] { seqTo(c, i); }, .on = i == at });
    };
    a.head.push_back({ .text = "THE BREAK, AS IT WAS RECORDED", .act = [&c] { seqTo(c, 0); }, .on = at == 0 });
    put("YOURS", BP, CHAINS), put("READY", READY, SCHEMES), put("READY, OF FOUR BARS", SCHEMES, BP), put("THEIR CHAINS", CHAINS, all);
    return a;
}

namespace
{
struct AllButton : Button                // ALL and the arrow of a list
{
    using Button::Button;
    void paint(juce::Graphics& g) override
    {
        painted(*this);
        const auto r = getLocalBounds().toFloat();
        auto f = face;
        f.over = over, f.down = down, f.focus = ringed();
        const auto ink = win::face(g, r, f);
        text(g, "ALL", r.withTrimmedRight(12.0f), size, Bold, ink, juce::Justification::centred);
        icon(g, Icon::down, { r.getCentreX() + 7.0f, std::round(r.getCentreY()) - 2.0f, 7.0f, 5.0f }, ink);
    }
};
}
// ---- the row's title: a click, and its steps are in hand (as a column's title opens its group; 29 Dec 2026: nothing led to them) ----
namespace
{
struct SeqTitle : Touch
{
    bool open = false;
    SeqTitle(Ctx& cc, bool b) : Touch(cc), open(b)
    {
        setName("brk seq's title");
        help = { "BRK SEQ", b ? "Back to the break." : "Its steps by hand: a row each for the kick, the snare, the hat, the loop, the effects.", {}, { "CLICK", b ? "SHUTS IT" : "OPENS IT" }, {} };
        // (after the click: another sound in hand makes this row anew)
        onClick = [this] { juce::MessageManager::callAsync([me = juce::Component::SafePointer<SeqTitle>(this)] {
            if (me == nullptr) return;
            const int cur = me->c.x.bseq.cur;
            auto& go = me->c.go;
            go.take(me->open ? Hand { Hand::Break } : Hand { Hand::BrkSeq, cur < 16 ? cur : -1 });
        }); };
    }
    void paint(juce::Graphics& g) override
    {
        painted(*this);
        auto r = getLocalBounds().toFloat();
        icon(g, open ? Icon::up : Icon::right, iconIn(open ? Icon::up : Icon::right, r.removeFromRight(10.0f)), col(over || open ? Role::ink : Role::mid));
        text(g, "BRK SEQ", r.withTrimmedLeft(6.0f), 14.0f, Bold, Role::ink);
        if (ringed()) ring(g, getLocalBounds().toFloat());
    }
};
}
// ---- DARK to RAW: which way what is made goes ----
struct ChoiceRows::Tilt : Control
{
    Tilt(Ctx& cc, ValueRef q) : Control(cc, std::move(q)) { setName("tilt"); names = { "DARK TO RAW" }; }
    float reach(int) const override { return (float) getWidth() - 72.0f; }
    void paint(juce::Graphics& g) override
    {
        painted(*this);
        auto r = getLocalBounds().toFloat();
        text(g, "DARK", r.removeFromLeft(34.0f).withTrimmedLeft(2.0f), 13.0f, Semi, over ? Role::ink : Role::mid);
        text(g, "RAW", r.removeFromRight(30.0f), 13.0f, Semi, over ? Role::ink : Role::mid, juce::Justification::centredRight);
        r = r.reduced(6.0f, 0.0f);
        const float y = std::round(r.getCentreY()), x = std::round(r.getX() + r.getWidth() * juce::jlimit(0.0f, 1.0f, now.at < 0.0f ? 0.5f : now.at));
        rule(g, r.getX(), y, r.getWidth(), 1.0f);
        g.setColour(col(Role::mid));
        g.fillRect(std::round(r.getCentreX()), y - 2.0f, 1.0f, 5.0f);
        g.setColour(col(Role::ink));
        g.fillRect(x - 1.0f, y - 6.0f, 3.0f, 13.0f);
        if (ringed()) ring(g, getLocalBounds().toFloat());
    }
};

ChoiceRows::ChoiceRows(Ctx& cc) : c(cc), board(cc, *this, XModel::P::PcBseq)
{
    setName("choices");
    board.told = [this](const XModel::Moved& m) {
        if (seq != nullptr && m.has(XModel::P::PcBseq)) strip();
        if (back != nullptr && m.settings) back->nothing(c.x.val(XModel::ad(1, 65), 3) == "OWN" ? "THE DICE WASN'T THROWN YET" : "");
    };
    // (the words of every row asked for at once: none is waited for when another sound is taken in hand)
    for (auto [k, n] : { std::pair<Hand::Kind, int> { Hand::Kick, 0 }, { Hand::Drum, 1 }, { Hand::Drum, 2 }, { Hand::Drum, 3 }, { Hand::Break, 0 }, { Hand::Out, 0 } })
        for (auto& s : rowSets(k, n)) if (s.kind == Set::Pick) valueOf(c, s)->whenListed([] {});
}
Control& ChoiceRows::put(const Set& s, const juce::String& label, int lw)
{
    auto& k = board.add<Choice>(valueOf(c, s), label);
    k.labelWidth = lw;
    k.most = 1;
    k.part = label;
    k.names = juce::StringArray(juce::String());
    sets.push_back({ s, &k });
    return k;
}
void ChoiceRows::show(const Hand& to)
{
    const bool same = h.kind == to.kind && h.n == to.n;
    h = to;
    if (! same) make();
}
void ChoiceRows::make()
{
    board.clear();
    sets.clear();
    seq = nullptr, seqValue = nullptr, back = dice = all = nullptr, tilt = nullptr, title = nullptr;
    const auto v = rowSets(h.kind == Hand::BrkSeq ? Hand::Break : h.kind, h.n);
    if (h.kind == Hand::Kick) {
        put(v[0], "BASE", 44);
        put(v[1], "DIRT", 44);
        tilt = &board.add<Tilt>(valueOf(c, v[2]));
        sets.push_back({ v[2], tilt });
        const auto a = v[3].a;
        auto throwIt = [this, a](int by) { c.x.begin(a, 3); c.x.step(a, 3, by); c.x.end(a, 3); };
        back = &board.add<Button>(Icon::left, juce::String(), [throwIt] { throwIt(-1); });
        back->help = { "ONE BACK", "What the dice gave before.", {}, {}, {} };
        dice = &board.add<Button>(Icon::dice, "DICE", [throwIt] { throwIt(1); });
        dice->help = { "DICE", "A kick by chance: another BASE, another DIRT, between DARK and RAW as you put them.", {}, {}, {} };
        dice->acts = [this] { return Control::values(*tilt, tilt->v); };
        board.watch(a);
    } else if (h.kind == Hand::Drum) {
        put(v[0], "SOUND", 52);
        put(v[1], "DIRT", 52);
        for (size_t i = 2; i < v.size(); ++i) {
            auto& p = board.add<Pick>(valueOf(c, v[i]), Pick::Boxed);
            p.part = "A HIT OF THE BREAK";
            p.names = i == 2 ? juce::StringArray { "TAKEN FROM", "FROM" } : juce::StringArray { "WHICH HIT", "HIT" };
            sets.push_back({ v[i], &p });
        }
    } else if (h.kind == Hand::Break || h.kind == Hand::BrkSeq) {
        seqValue = own("BRK SEQ", {}, [this] { for (size_t i = 0; i < places.size(); ++i) if (places[i] == c.x.bseq.at) return (int) i; return -1; },
                       [this](int i) { if (i >= 0 && i < (int) places.size()) seqTo(c, places[(size_t) i]); });
        seqValue->says = "What cuts the break again: its own order, a ready one, or one of yours. While it plays it comes in at the bar's end.";
        seq = &board.add<Choice>(seqValue, "");
        seq->labelWidth = 72;
        title = &board.add<SeqTitle>(h.kind == Hand::BrkSeq);
        seq->most = 1;
        all = &board.add<AllButton>("ALL", nullptr);
        all->onClick = [this] { Menu::open(*all, seqMenu(c), &c.help); };
        all->help = { "BRK SEQ, ALL", "Your 16, their chains, the 40 ready ones.", {}, {}, {} };
        put(v[0], "BREAK TIME", 84);
        put(v[1], "SPACE", 52).help.sentence = "The echo and the reverb behind the break, after its effects.";
    } else if (h.kind == Hand::Out) {
        put(v[0], "DRUMS", 62);
        put(v[1], "FILTERS", 66);
        put(v[2], "DUCK TAKES", 88);
    }
    if (back != nullptr) back->nothing(c.x.val(XModel::ad(1, 65), 3) == "OWN" ? "THE DICE WASN'T THROWN YET" : "");
    resized();
    repaint();
}
void ChoiceRows::strip()
{
    juce::StringArray n;
    if (seq == nullptr || seqPlaces(c, n) <= CHAINS) return;
    const int at = c.x.bseq.at;
    float room = (float) seq->getWidth() - 74.0f;
    auto w = [&](int i) { return width(n[i], seq->size, Bold) + 13.0f; };
    std::vector<int> bps, ready;
    for (int i = 0; i < 4; ++i) bps.push_back(BP + i);
    if (at > BP + 3 && at < CHAINS) bps[3] = at;
    if (at >= CHAINS) bps.push_back(at);
    room -= w(0);
    for (const int i : bps) room -= w(i);
    const bool other = at >= READY && at < BP;
    if (other) room -= w(at);
    bool in = false;
    for (int i = READY; i < SCHEMES; ++i) {
        if (i == at) { ready.push_back(i); in = true; continue; }
        if (room - w(i) < 0.0f) break;
        room -= w(i);
        ready.push_back(i);
    }
    if (other && ! in) ready.push_back(at);
    std::vector<int> p { 0 };
    p.insert(p.end(), ready.begin(), ready.end());
    p.insert(p.end(), bps.begin(), bps.end());
    if (p != places || seqValue->values.isEmpty()) {
        places = p;
        juce::StringArray v;
        for (const int i : p) v.add(n[i]);
        seqValue->values = v;
    }
    seq->refresh();
    all->on(false);
}
void ChoiceRows::resized()
{
    const int W = getWidth();
    if (W <= 0 || sets.empty()) return;
    const bool small = W < 800, big = getHeight() >= 48;
    row = (getHeight() - 2) / 2;
    auto cell = [&](int r, int x, int w) { return juce::Rectangle<int>(x, r * (row + 2), w, row); };
    auto place = [&](Control* k, juce::Rectangle<int> b) { if (auto* q = dynamic_cast<Choice*>(k)) q->row = row, q->size = big ? 14.0f : 13.0f; k->setBounds(b); };
    if (h.kind == Hand::Kick) {
        const int e = small ? 0 : big ? 128 : 124;
        place(sets[0].second, cell(0, 0, W - e));
        place(sets[1].second, cell(1, 0, W - (small ? 42 : e)));
        tilt->setVisible(! small);
        back->setVisible(! small);
        dice->words = small ? juce::String() : juce::String("DICE");
        if (small) dice->setBounds(cell(1, W - 40, 38));
        else {
            tilt->setBounds(cell(0, W - e + 4, e - 10));
            back->setBounds(cell(1, W - e + 2, 26));
            dice->setBounds(cell(1, W - e + 31, e - 33));
        }
    } else if (h.kind == Hand::Drum) {
        place(sets[0].second, cell(0, 0, W));
        const int d = sets.size() > 2 ? juce::roundToInt((float) W * 0.46f) : juce::roundToInt((float) W * 0.6f);
        place(sets[1].second, cell(1, 0, d));
        for (size_t i = 2; i < sets.size(); ++i) place(sets[i].second, cell(1, d + 10 + (int) (i - 2) * ((W - d - 8) / 2), (W - d - 8) / 2 - 2));
    } else if (h.kind == Hand::Break || h.kind == Hand::BrkSeq) {
        seq->row = row, seq->size = big ? 14.0f : 13.0f;
        seq->setBounds(cell(0, 0, W - 58));
        title->setBounds(cell(0, 0, 68)), title->toFront(false);
        all->setBounds(cell(0, W - 56, 56));
        const int t = small ? 330 : juce::roundToInt((float) W * 0.37f);
        place(sets[0].second, cell(1, 0, t));
        place(sets[1].second, cell(1, t + 8, W - t - 8));
        strip();
    } else {
        const int d = juce::roundToInt((float) W * 0.46f);
        place(sets[0].second, cell(0, 0, d));
        place(sets[1].second, cell(0, d + 8, W - d - 8));
        place(sets[2].second, cell(1, 0, W));
    }
    board.fresh();
}
void ChoiceRows::paint(juce::Graphics& g)
{
    painted(*this);
    panel(g, getLocalBounds().toFloat());
}
Control* ChoiceRows::find(XModel::Ad a, int k) const
{
    for (auto& [s, w] : sets) if (XModel::adKey(s.a) == XModel::adKey(a) && s.k == k && w->isVisible()) return w;
    return nullptr;
}
juce::Component* ChoiceRows::part(const juce::String& n) const
{
    return n == "dice" ? (juce::Component*) dice : n == "back" ? back : n == "all" ? all : n == "brk seq" ? (juce::Component*) seq : n == "tilt" ? tilt : n == "brk seq title" ? title : nullptr;
}

// ---- BRK SEQ's five rows ----
namespace
{
const char* const LANE[5] = { "KICK", "SNARE", "HAT", "LOOP", "FX" };
Role laneRole(int l) { return l == 0 ? Role::kick : l == 1 ? Role::snare : l == 2 ? Role::hat : Role::brk; }
// a setting BRK SEQ's page turns by detents: where the hand put it, at once; the core's own word a moment after its last turn
struct SeqKnob : Own
{
    Ctx& c;
    std::function<int()> real;           // its place now, by the core
    std::function<int()> which;          // row * 4 + knob
    int mine = -1, of = -1;
    double until = 0.0;
    SeqKnob(Ctx& cc) : c(cc)
    {
        get = [this] { if (mine >= 0 && of == which() && juce::Time::getMillisecondCounterHiRes() < until) return mine; mine = -1; return juce::jmax(0, real()); };
        to = [this](int i) {
            const int d = i - get();
            if (d == 0) return;
            c.proc.editName("BRK SEQ " + called);
            c.proc.bseqEdit(6, which(), d);
            mine = i, of = which(), until = juce::Time::getMillisecondCounterHiRes() + 250.0;
        };
        hand = [this](bool b) { c.proc.handsOn += b ? 1 : -1; };
        whyNot = [] { return juce::String(); };
    }
    bool concerns(const XModel::Moved& m) override { return m.has(XModel::P::PcBseq); }
};
}

struct SeqSheet::Rows : Touch
{
    SeqSheet& s;
    int hr = -1, hs = -1, paintOn = -1, lastS = -1;
    std::unique_ptr<Overlay> head[5];
    Rows(Ctx& cc, SeqSheet& q) : Touch(cc), s(q)
    {
        setName("steps");
        for (auto& o : head) { o = std::make_unique<Overlay>([](juce::Graphics& g, juce::Rectangle<float> r) { g.setColour(col(Role::ink)); g.fillRect(r); }); addChildComponent(*o); }
    }
    const lb_bseq_t& b() const { return s.c.x.bseq; }
    int cells() const { int n = 16; for (const int k : b().n) n = juce::jmax(n, k); return n <= 16 ? 16 : n <= 32 ? 32 : 64; }
    static constexpr int LEFT = 58;
    int lh() const { return juce::jmax(9, getHeight() / 5); }
    juce::Rectangle<int> cell(int r, int i) const
    {
        const int n = cells(), w = getWidth() - LEFT - 6;
        const int x0 = LEFT + i * w / n, x1 = LEFT + (i + 1) * w / n;
        return { x0, r * lh(), x1 - x0 - 1, lh() - 1 };
    }
    bool at(juce::Point<int> p, int& r, int& i) const
    {
        r = p.y / lh();
        if (r < 0 || r > 4) { r = -1; return false; }
        const int n = cells(), w = getWidth() - LEFT - 6;
        i = p.x < LEFT ? -1 : (p.x - LEFT) * n / juce::jmax(1, w);
        return i >= 0 && i < b().n[r];
    }
    void heads()
    {
        const auto& t = s.c.x.beat;
        for (int r = 0; r < 5; ++r) {
            const int i = t.playing && ! b().off ? t.bseq[r] : -1;
            if (i < 0 || i >= b().n[r]) head[r]->setVisible(false);
            else head[r]->put(cell(r, i).removeFromTop(2));
        }
    }
    Help helpNow() override
    {
        Help q;
        if (hr < 0) return { "BRK SEQ", "Five rows of steps: which piece of the break is heard at each.", {}, {}, {} };
        q.name = juce::String(LANE[hr]) + (hs >= 0 ? " ROW, STEP " + juce::String(hs + 1) : juce::String(" ROW"));
        if (hs < 0) q.sentence = "A click takes this row in hand: the dials are its.";
        else if (hs >= b().n[hr]) q.sentence = "Beyond its length: LENGTH makes room.";
        else q.sentence = hr == 4 ? "A click puts " + juce::String(b().fxname[juce::jlimit(0, 23, b().fxsel)]) + " there, or takes it off." : hr == 3 ? "The break goes on from there as it was recorded." : "A click puts one or takes it off. The snare goes before the kick, the kick before the hat.";
        if (hr == 4 && hs >= 0 && hs < b().n[4] && b().st[4][hs] != 0) q.value = effectAt(hs);
        q.key = { "DRAG ALONG A ROW", "PUTS SEVERAL" };
        return q;
    }
    // (the FX row's bytes, brk.h's brk_poly_fx: REVERSE 0x80, 1 to 15 in bits 3-6, REST 6, STOP 7)
    static uint8_t byteOf(int e) { return (uint8_t) (e == 0 ? 0x80 : e == 16 ? 6 : e == 17 ? 7 : e << 3); }
    juce::String effectAt(int i) const
    {
        const int v = b().st[4][i], e = v & 0x80 ? 0 : v == 6 ? 16 : v == 7 ? 17 : v >> 3;
        return v != 0 && e < b().fxn && e < 24 ? juce::String(b().fxname[e]) : juce::String();
    }
    void mouseMove(const juce::MouseEvent& e) override { over_(e.getPosition()); }
    void over_(juce::Point<int> p)
    {
        int r, i;
        at(p, r, i);
        if (r == hr && i == hs) return;
        const auto a = hr >= 0 && hs >= 0 ? cell(hr, hs) : juce::Rectangle<int>();
        hr = r, hs = i;
        if (! a.isEmpty()) repaint(a.expanded(1));
        if (hr >= 0 && hs >= 0) repaint(cell(hr, hs).expanded(1));
        tell();
    }
    void mouseExit(const juce::MouseEvent& e) override { over_({ -1, -1 }); Touch::mouseExit(e); }
    bool pulls() const override { return true; }
    void put(int r, int i)
    {
        const auto& q = b();
        if (q.cur >= 16) s.was = q.name, s.wasAt = juce::Time::getMillisecondCounterHiRes();
        s.c.proc.editName(juce::String("BRK SEQ ") + LANE[r] + " STEP " + juce::String(i + 1));
        s.c.proc.bseqEdit(1, r, i);
        auto& w = s.c.x.bseq;            // (seen at once: the core says the same a moment later)
        w.st[r][i] = w.st[r][i] != 0 ? (uint8_t) 0 : (r == 4 ? byteOf(w.fxsel) : (uint8_t) 1);
        repaint(cell(r, i).expanded(1));
        if (r == 4) repaint(0, r * lh(), getWidth(), lh());
    }
    void mouseDown(const juce::MouseEvent& e) override
    {
        Touch::mouseDown(e);
        paintOn = -1;
        int r, i;
        if (e.mods.isRightButtonDown()) return;
        const bool in = at(e.getPosition(), r, i);
        if (r < 0) return;
        s.take(r);
        if (! in) return;
        ++s.c.proc.handsOn;
        paintOn = b().st[r][i] != 0 ? 0 : 1, lastS = i, hr = r;
        put(r, i);
    }
    void pull(const juce::MouseEvent& e) override
    {
        if (paintOn < 0) return;
        const int n = cells(), i = juce::jlimit(0, b().n[hr] - 1, (e.x - LEFT) * n / juce::jmax(1, getWidth() - LEFT - 6));
        for (int k = lastS; k != i;) { k += i > k ? 1 : -1; if ((b().st[hr][k] != 0 ? 1 : 0) != paintOn) put(hr, k); }
        lastS = i;
    }
    void letGo(const juce::MouseEvent&) override { if (paintOn >= 0) { paintOn = -1; --s.c.proc.handsOn; } }
    void click(const juce::MouseEvent&) override {}
    ~Rows() override { if (paintOn >= 0) --s.c.proc.handsOn; }
    void paint(juce::Graphics& g) override
    {
        painted(*this);
        const auto& q = b();
        const int n = cells();
        const auto clip = g.getClipBounds();
        for (int r = 0; r < 5; ++r) {
            const juce::Rectangle<int> band(0, r * lh(), getWidth(), lh() - 1);
            if (! band.intersects(clip)) continue;
            if (r == s.row) box(g, band.toFloat(), Role::field, Role::N, 2.0f);
            const auto role = laneRole(r);
            text(g, LANE[r], band.toFloat().withX(6.0f), lh() >= 16 ? 14.0f : 13.0f, Bold, r < 3 ? onto(col(role), col(Role::raised)) : col(r == s.row ? Role::ink : Role::mid));
            for (int i = 0; i < n; ++i) {
                const auto z = cell(r, i);
                if (! z.intersects(clip)) continue;
                const bool there = i < q.n[r], on = there && q.st[r][i] != 0;
                const auto quarter = (i / 4) % 2 == 0;
                if (on) g.setColour(over && hr == r && hs == i ? mix(col(role), col(Role::ink), 0.35f) : r == 4 ? col(Role::ink) : col(role));
                else if (there) g.setColour(col(over && hr == r && hs == i ? Role::raised : quarter ? Role::card : Role::well));
                else continue;
                g.fillRect(z);
                if (r == 4 && on) {
                    const auto t = effectAt(i);
                    int free = 0;        // its name beside it, where there is room before it
                    while (i - free - 1 >= 0 && q.st[4][i - free - 1] == 0) ++free;
                    const float w = width(t, 13.0f, Bold) + 5.0f;
                    if ((float) (free * z.getWidth()) >= w) text(g, t, { (float) z.getX() - w, (float) z.getY(), w, (float) z.getHeight() }, 13.0f, Bold, Role::ink);
                    else if (width(juce::String::fromUTF8(q.mark[i], 2).trim(), 13.0f, Bold) <= (float) z.getWidth())
                        text(g, juce::String::fromUTF8(q.mark[i], 2).trim(), z.toFloat(), 13.0f, Bold, Role::onAccent, juce::Justification::centred);
                }
            }
        }
        if (ringed()) ring(g, getLocalBounds().toFloat());
    }
};

SeqSheet::SeqSheet(Ctx& cc) : c(cc), rows(std::make_unique<Rows>(cc, *this)), board(cc, *this, XModel::P::PcBseq | XModel::P::PcBeat)
{
    setName("seq sheet");
    addAndMakeVisible(*rows);
    auto& x = c.x;
    auto knob = [&](int i, const char* n, juce::StringArray v, std::function<int()> real, std::function<int()> which, const char* says, bool dialled) {
        auto k = std::make_shared<SeqKnob>(c);
        k->called = n, k->values = std::move(v), k->real = std::move(real), k->which = std::move(which), k->says = says;
        k->st = [&x, i, this]() -> int { return i == 7 ? 0 : i == 1 && row == 4 ? 0 : x.bseq.at == 0 || (i == 3 && row == 4) ? 2 : i >= 4 && x.bseq.off ? 1 : 0; };
        k->whyNot = [&x, this]() -> juce::String { return x.bseq.at == 0 ? "THE BREAK AS IT WAS RECORDED: PICK A BP" : row == 4 ? "THE FX ROW GOES IN SIXTEENTHS" : "BRK SEQ IS OFF"; };
        if (dialled) knobs[i] = &board.add<Dial>(k, laneRole(row), Dial::Beside, true); else knobs[i] = &board.add<Pick>(k);
        knobs[i]->part = i < 4 ? "THE ROW" : "BRK SEQ";
    };
    auto r = [this](int k) { return [this, k] { return row * 4 + k; }; };
    auto m = [](int k) { return [k] { return 20 + k; }; };
    juce::StringArray len = numbers(1, 16, 1);
    len.addArray({ "32", "64" });
    knob(0, "LENGTH", len, [&x, this] { const int n = x.bseq.n[row]; return n <= 16 ? n - 1 : n <= 32 ? 16 : 17; }, r(0), "How many steps before it starts again. Rows of other lengths turn against each other.", true);
    knob(1, "HITS", numbers(0, 64, 1), [&x, this] { return row == 4 ? x.bseq.fxsel : x.bseq.hits[row]; }, r(1), "So many steps, spread as evenly as can be.", true);
    knob(3, "RATE", {}, [&x, this] { return row == 4 ? 0 : x.bseq.rate[row]; }, r(3), "How long a step of this row is.", true);
    juce::StringArray pct;
    for (int i = 0; i <= 20; ++i) pct.add(juce::String(i * 5) + "%");
    auto word = [&x](int k) { return juce::String(x.bseq.mix[k][1]); };
    knob(4, "VARY", pct, [pct, word] { return pct.indexOf(word(0)); }, m(0), "How often it goes its own way for a step.", false);
    knob(5, "GAPS", { "HOLD", "BREAK" }, [word] { return word(1) == "BREAK" ? 1 : 0; }, m(1), "Between two steps: what was played goes on, or the break as it was recorded.", false);
    const juce::StringArray pk { "FIRST", "FOLLOW", "CYCLE", "RANDOM" };
    knob(6, "PICK", pk, [pk, word] { return pk.indexOf(word(2)); }, m(2), "Which of the break's kicks, snares and hats a step plays.", false);
    knob(7, "LINK", { "PATTERN", "FREE" }, [&x] { return x.bseq.link ? 0 : 1; }, m(3), "PATTERN: each pattern has its own BP. FREE: this one stays, whatever pattern plays.", false);
    turn = &board.add<Stepper>("ROTATE", [this](int d) {
        if (c.x.bseq.at == 0) { c.go.say("THE BREAK AS IT WAS RECORDED: PICK A BP"); return; }
        if (c.x.bseq.hits[row] == 0) { c.go.say("NO STEP IN THIS ROW"); return; }
        c.proc.editName(juce::String("BRK SEQ ") + LANE[row] + " ROTATE");
        c.proc.bseqEdit(6, row * 4 + 2, d);
    }, Stepper::Arrows);
    turn->help = { "ROTATE", "The whole row a step later or earlier.", {}, {}, {} };
    board.told = [this](const XModel::Moved& mv) {
        if (mv.has(XModel::P::PcBseq)) {
            const auto& q = c.x.bseq;
            if (knobs[3]->v->list()->isEmpty() && q.nrate > 0) {
                juce::StringArray v;
                for (int i = 0; i < juce::jmin(8, q.nrate); ++i) v.add(juce::String(q.ratename[i]));
                static_cast<Own&>(*knobs[3]->v).values = v;
                knobs[3]->refresh();
            }
            if (was.isNotEmpty()) {      // (a step on a ready one: it goes on as the first empty BP)
                if (q.cur < 16) { c.go.say(was + " IS NOW YOURS, IN " + juce::String(q.name)); was = {}; }
                else if (juce::Time::getMillisecondCounterHiRes() - wasAt > 400.0) { c.go.say("NO BP IS EMPTY: EMPTY ONE FIRST", Tone::Bad); was = {}; }
            }
            rows->repaint();
            repaint(0, 0, 90, top);
        }
        rows->heads();
    };
    take(0);
}
SeqSheet::~SeqSheet() = default;
void SeqSheet::take(int r)
{
    if (row == r && knobs[1]->names.size() > 0) return;
    row = r;
    for (int i : { 0, 1, 3 }) knobs[i]->colour = laneRole(r);
    auto& k = static_cast<Own&>(*knobs[1]->v);
    juce::StringArray v;
    if (r == 4) for (int i = 0; i < juce::jmin(24, c.x.bseq.fxn); ++i) v.add(juce::String(c.x.bseq.fxname[i]));
    k.called = r == 4 ? "EFFECT" : "HITS";
    k.says = r == 4 ? "What the next step of this row does." : "So many steps, spread as evenly as can be.";
    k.values = r == 4 ? v : numbers(0, 64, 1);
    knobs[1]->names = juce::StringArray(k.called);
    for (auto* q : knobs) if (q != nullptr) { q->refresh(); q->repaint(); }
    rows->repaint();
    repaint(0, 0, 90, top);
}
juce::Rectangle<int> SeqSheet::step(int r, int i) const { return rows->cell(r, i) + rows->getPosition(); }
void SeqSheet::resized()
{
    const int W = getWidth(), H = getHeight();
    if (W <= 0) return;
    top = H < 130 ? 38 : H < 190 ? 46 : 60;
    rows->setBounds(4, top, W - 8, H - top - 4);
    const int right = W < 800 ? 226 : 246, x0 = 88, cw = (W - right - x0 - 8) / 4, d = top - 6;
    knobs[0]->setBounds(x0, 3, cw, d);
    knobs[1]->setBounds(x0 + cw, 3, cw, d);
    turn->setBounds(x0 + 2 * cw, 3 + (d - 24) / 2, juce::jmin(cw - 8, turn->wantedWidth()), 24);
    knobs[3]->setBounds(x0 + 3 * cw, 3, cw, d);
    const int rw = right / 2, rh = (top - 4) / 2;
    knobs[4]->setBounds(W - right, 2, rw - 4, rh), knobs[5]->setBounds(W - rw, 2, rw - 4, rh);
    knobs[6]->setBounds(W - right, 2 + rh, rw - 4, rh), knobs[7]->setBounds(W - rw, 2 + rh, rw - 4, rh);
    rows->heads();
}
void SeqSheet::paint(juce::Graphics& g)
{
    painted(*this);
    panel(g, getLocalBounds().toFloat());
    const float y = (float) top * 0.5f;
    text(g, juce::String(LANE[row]) + " ROW", { 10.0f, y - 18.0f, 80.0f, 18.0f }, 14.0f, Bold, row < 3 ? laneRole(row) : Role::ink);
    text(g, "IN HAND", { 10.0f, y, 80.0f, 16.0f }, 13.0f, Semi, Role::mid);
    rule(g, (float) getWidth() - (getWidth() < 800 ? 226.0f : 246.0f) - 5.0f, 6.0f, 1.0f, (float) top - 12.0f);
}
} // namespace win
