// The eight drops and ARP's effects, at the list's place (Live.h)
#include "Live.h"
#include "Curves.h"

namespace win
{
using P = LoafBreakerProcessor;
using R = juce::Rectangle<float>;
static R bx(float x, float y, float w, float h) { return { x, y, w, h }; }
static const auto RIGHT = juce::Justification::centredRight;
static const XModel::Ad ARPFX = XModel::ad(3, 9, 0), ARPFX2 = XModel::ad(3, 9, 9), BUILD = XModel::ad(3, 8, 4), LANDS = XModel::ad(3, 8, 2), SOUND = XModel::ad(3, 8, 6), ENDS = XModel::ad(3, 8, 10), BANK = XModel::ad(3, 8, 11), VARY = XModel::ad(3, 8, 12);

// ================ the eight
std::shared_ptr<DropBank> DropBank::of(XModel& m)
{
    static std::map<XModel*, std::weak_ptr<DropBank>> all;
    for (auto i = all.begin(); i != all.end();) i = i->second.expired() ? all.erase(i) : std::next(i);
    if (auto p = all[&m].lock()) return p;
    auto p = std::make_shared<DropBank>(m);
    all[&m] = p;
    return p;
}
static DropBank::Look lookOf(const lb_view_t& v) { return { juce::String::fromUTF8(v.dr_k[0][0][1]).trim(), juce::String::fromUTF8(v.dr_k[0][1][1]).trim(), juce::String::fromUTF8(v.dr_k[0][3][1]).trim() }; }
void DropBank::read()
{
    // in the silent core, whose page is nobody's: ENV, then PRESETS seven times
    Look q[8];
    bool ok = false;
    x.proc.silent(false, [&](Core& k) {
        const auto pass = [&](int n) { for (int i = 0; i < n; ++i) k.ms(i % 15 == 0 ? 1 : 0); };
        const auto sel = [&] { lb_drop_t o; k.drop(&o); return juce::jlimit(0, 7, o.sel); };
        lb_model_t m;
        for (int t = 0; t < 4; ++t) {
            k.model(&m);
            if (std::strcmp(m.dom, "SONG") == 0) break;
            k.button(LB_ENV, 1), pass(20), k.button(LB_ENV, 0), pass(40);
        }
        k.model(&m);
        if (std::strcmp(m.dom, "SONG") != 0) return;
        if (m.tab_on != 0) k.turn(LB_SELECT, -m.tab_on), pass(30);
        static lb_view_t v;
        int seen = 0;
        for (int n = 0; n < 12 && seen != 255; ++n) {
            k.view(6, &v);
            q[sel()] = lookOf(v), seen |= 1 << sel();
            k.turn(LB_PRESET, 1), pass(20);
        }
        ok = seen == 255;
    });
    if (! ok) return;
    have = true;
    for (int i = 0; i < 8; ++i) d[i] = q[i];
    if (moved) moved();
}
void DropBank::seen()
{
    if (x.page[5].kind != 6 || x.drop.sel < 0 || x.drop.sel > 7) return;
    if (const auto q = lookOf(x.page[5]); have && ! (q == d[x.drop.sel])) { d[x.drop.sel] = q; if (moved) moved(); }
}
void DropBank::take(int n, std::function<void()> t)
{
    if (n < 0 || n > 7) return;
    if (n == x.drop.sel && want < 0) { if (t) t(); return; }
    if (want < 0) back = WhiteJob::of(x)->now();
    want = n, tries = 0, wait = 0, then = std::move(t);
    timerCallback();
    if (want >= 0) startTimer(20);
}
void DropBank::timerCallback()
{
    auto& p = x.proc;
    if (--wait > 0) return;
    const auto leave = [this] { stopTimer(); want = -1; WhiteJob::of(x)->go(back == WhiteJob::Other ? WhiteJob::Slices : back); if (moved) moved(); };
    if (x.drop.sel == want) { leave(); if (auto t = std::exchange(then, {})) t(); return; }
    if (++tries > 14) { then = {}; leave(); return; }
    if (std::strcmp(x.m.dom, "SONG") != 0) { p.send(P::CmdButton, LB_ENV, 1), p.send(P::CmdButton, LB_ENV, 0); wait = 5; return; }
    if (x.m.tab_on != 0) { p.send(P::CmdTurn, LB_SELECT, -x.m.tab_on); wait = 5; return; }
    int by = (want - x.drop.sel + 8) % 8;
    p.editName("DROP " + juce::String(want + 1));
    p.send(P::CmdTurn, LB_PRESET, by > 4 ? by - 8 : by);
    wait = 5;
}
static float gapOf(const juce::String& s, int bars)   // of the build
{
    const float beats = s == "1/16" ? 0.25f : s == "1/8" ? 0.5f : s == "1 BEAT" || s == "RANDOM" ? 1.0f : s == "1/2 BAR" ? 2.0f : s == "1 BAR" ? 4.0f : 0.0f;
    return bars > 0 ? juce::jmin(0.9f, beats / (4.0f * (float) bars)) : 0.0f;
}
void buildPicture(juce::Graphics& g, R r, const DropBank::Look& d)
{
    const float x0 = r.getX(), y0 = r.getY(), w = r.getWidth(), h = r.getHeight();
    const int bars = d.bars.getIntValue();
    const float end = juce::jmax(4.0f, (w - 6.0f) * (1.0f - gapOf(d.gap, bars)));
    const auto tick = [&](float t, Role c, float a) { g.setColour(col(c)); g.fillRect(x0 + std::round(t * end), y0 + h - h * a, 2.0f, h * a); };
    g.setColour(col(Role::rail));
    g.fillRect(x0, y0 + h - 1.0f, w, 1.0f);
    if (bars > 0) {
        if (d.roll.startsWith("SWEEP")) {
            juce::Path p;
            p.startNewSubPath(x0, y0 + h), p.lineTo(x0 + end, y0 + 2.0f), p.lineTo(x0 + end, y0 + h), p.closeSubPath();
            g.setColour(col(Role::rail)), g.fillPath(p);
            g.setColour(col(Role::ink)), g.drawLine(x0, y0 + h - 1.5f, x0 + end, y0 + 2.0f, 1.75f);
        } else if (d.roll == "STUTTER") {
            float x = 0.0f, q = w / 7.0f;
            g.setColour(col(Role::mid));
            while (x < end - 1.0f) { g.fillRect(x0 + x, y0 + 3.0f, juce::jmax(1.5f, juce::jmin(q, end - x) - 1.5f), h - 4.0f); x += q; q = juce::jmax(3.0f, q * 0.78f); }
        } else if (d.roll == "RANDOM") {
            static const float T[10] = { 0.02f, 0.13f, 0.2f, 0.38f, 0.45f, 0.5f, 0.66f, 0.72f, 0.88f, 0.94f };
            for (int i = 0; i < 10; ++i) tick(T[i], i % 3 ? Role::snare : Role::kick, 0.5f + (float) (i * 37 % 50) / 100.0f);
        } else {
            float t = 0.0f, s = 0.125f;
            for (int i = 0; t < 0.985f; ++i) { tick(t, d.roll.startsWith("KICK R") || (d.roll.startsWith("KICK+") && i % 2 == 0) ? Role::kick : Role::snare, 0.4f + 0.6f * t); t += s; s = t < 0.5f ? 0.0833f : t < 0.75f ? 0.0625f : 0.036f; }
        }
    }
    g.setColour(col(Role::accent));
    g.fillRect(x0 + w - 3.0f, y0, 3.0f, h);
}
static juce::String rollName(const juce::String& r) { return r.startsWith("SNARE") ? "SNARE" : r.startsWith("KICK R") ? "KICK" : r.startsWith("KICK+") ? "KICK + SNARE" : r.startsWith("SWEEP") ? "SWEEP" : r; }

juce::String arpSays(const juce::String& n)      // (one sentence an effect, its picture's: KeyCurves.cpp)
{
    const auto d = arpDoes(n, 1.0f);
    return d.known && d.says.isNotEmpty() ? d.says : juce::String("An effect over everything, as long as it is held.");
}

// ================ a tile: a drop, an effect
class Drops::Tile : public Touch, public Target
{
public:
    Tile(Drops& dd, bool effect, int nn) : Touch(dd.c), d(dd), fx(effect), n(nn)
    {
        setName(fx ? "effect" : "drop");
        head.draw = [](juce::Graphics& g, R r) { g.setColour(col(Role::accent)); g.fillRect(r); };
        head.setName("drop's place");
        addChildComponent(head);
        if (! fx) {
            cargo = [this] { Cargo q; q.kind = Cargo::Drop, q.index = n, q.name = "DROP " + juce::String(n + 1); return q; };
            acts = [this] {
                MenuAsk a;
                const auto name = "DROP " + juce::String(n + 1);
                a.items.push_back({ "COPY", name, [this] { d.bank->take(n, [this] { c.proc.hand({}, [](Core& k) { return k.viewEdit(8, 1, 4, 0, 0) != 0; }); c.go.say("DROP " + juce::String(n + 1) + " COPIED"); }); } });
                a.items.push_back({ "PASTE", "INTO " + name, [this, name] { d.bank->take(n, [this, name] { if (! c.proc.hand("PASTE INTO " + name, [](Core& k) { return k.viewEdit(8, 2, 4, 0, 0) != 0; })) c.go.say("COPY ANOTHER DROP FIRST"); }); } });
                return a;
            };
        }
    }
    Drops& d;
    const bool fx;
    const int n;
    Overlay head;
    bool aim = false, playing = false;
    struct See { DropBank::Look l; juce::String name; int amt = 0, route = 0; bool hand = false, on = false; bool operator==(const See&) const = default; } s;
    void show(const See& q) { if (! (q == s)) { s = q; repaint(); tell(); } }
    int number() const { return n + (fx ? 16 * d.page : 0); }
    void click(const juce::MouseEvent&) override
    {
        if (! fx) { d.take(n); return; }
        // (the machine's own way to take an effect in hand is to press it: pressed and let go between two blocks, nobody hears it)
        const int e = number();
        c.proc.hand({}, [e](Core& k) {
            lb_view_t v;
            k.view(e > 15 ? 0x102 : 0x202, &v);
            const int bit = 1 << (e & 15), lat = v.ar_lat & bit;
            for (int t = 0; t < 2; ++t) {
                k.viewEdit(2, 2, e, 1, 0), k.viewEdit(2, 2, e, 0, 0);
                k.view(e > 15 ? 0x102 : 0x202, &v);
                if ((v.ar_lat & bit) == lat) break;   // (LATCH: the press had switched it)
            }
            return true;
        });
    }
    void right(const juce::MouseEvent& e) override
    {
        if (! fx) { Touch::right(e); return; }
        playing = true;
        c.proc.viewEdit(2, 2, number(), 1, 0);
    }
    void quiet() { if (std::exchange(playing, false)) c.proc.viewEdit(2, 2, number(), 0, 0); }
    ~Tile() override { quiet(); }
    void mouseUp(const juce::MouseEvent& e) override { quiet(); Touch::mouseUp(e); }
    bool takes(const Cargo& q, juce::Point<int>) override { return ! fx && q.kind == Cargo::Drop && q.index != n; }
    juce::String would(const Cargo& q, juce::Point<int>) override { return "DROP " + juce::String(n + 1) + " BECOMES A COPY OF " + q.name; }
    void aimed(const Cargo* q, juce::Point<int>) override { if (aim != (q != nullptr)) { aim = q != nullptr; repaint(); } }
    void given(const Cargo& q, juce::Point<int>) override
    {
        auto* dd = &d;
        const int from = q.index, to = n;
        const juce::Component::SafePointer<Drops> me(dd);
        d.bank->take(from, [dd, me, to] {
            if (me == nullptr) return;
            dd->c.proc.hand({}, [](Core& k) { return k.viewEdit(8, 1, 4, 0, 0) != 0; });
            dd->bank->take(to, [dd, me] { if (me != nullptr) dd->c.proc.hand("DROP COPIED", [](Core& k) { return k.viewEdit(8, 2, 4, 0, 0) != 0; }); });
        });
    }
    Help helpNow() override
    {
        if (fx) return { s.name, arpSays(s.name), juce::String(s.amt) + "%", { "CLICK", "ITS SETTINGS", "RIGHT CLICK, HELD", "HEAR IT" }, {} };
        const int b = s.l.bars.getIntValue();
        juce::String t;
        if (b == 0) t = "No build: the next bar drops.";
        else {
            t = juce::String(b) + (b == 1 ? " bar" : " bars") + (s.l.roll.startsWith("SWEEP") ? " of filter sweep" : s.l.roll == "STUTTER" ? ", the break stutters" : s.l.roll == "RANDOM" ? " of hits at random" : ", the " + rollName(s.l.roll).toLowerCase().replace(" + ", " and the ") + (s.l.roll.startsWith("KICK+") ? " roll" : " rolls")) + " faster and faster";
            if (s.l.roll.startsWith("SWEEP") || s.l.roll == "RANDOM") t = t.upToLastOccurrenceOf(" faster and faster", false, false);
            if (s.l.gap == "RANDOM") t += ", a silence of any length";
            else if (s.l.gap != "NONE") t += ", " + s.l.gap.toLowerCase() + " of silence";
            t += ", then the drop.";
        }
        return { "DROP " + juce::String(n + 1), t, {}, { "CLICK", "IT IS THE ONE DROP PLAYS", "RIGHT CLICK", "COPY, PASTE" }, {} };
    }
    juce::String said() override { return fx ? s.name : "DROP " + juce::String(n + 1) + " " + rollName(s.l.roll); }
    R pic() const { const float w = (float) getWidth(), h = (float) getHeight(); return bx(49.0f, 20.0f, w - 55.0f, h - 24.0f); }
    void place(float p)
    {
        if (fx || p <= 0.0f || pic().getHeight() < 6.0f) { head.setVisible(false); return; }
        const auto r = pic();
        head.put({ (int) r.getX() + juce::roundToInt(r.getWidth() * p), (int) r.getY() - 2, 2, (int) r.getHeight() + 3 });
    }
    void paint(juce::Graphics& g) override
    {
        painted(*this);
        const auto r = getLocalBounds().toFloat();
        card(g, r, s.hand, over, aim);
        const float w = r.getWidth(), h = r.getHeight();
        const auto t = fx ? s.name : rollName(s.l.roll);
        const bool low = ! fx && h < 30.0f;   // (a window wide and low: one line, its bars beside its name, not over it; 29 Dec 2026)
        const float up = low ? std::round((h - 16.0f) * 0.5f) : h < 38.0f ? 0.0f : 2.0f;
        const auto num = juce::String(number() + 1);
        const float nw = width(num, 13.0f) + 4.0f;
        text(g, num, bx(6.0f, up, w - 11.0f, 16.0f), 13.0f, Semi, Role::dim, RIGHT);
        text(g, fit({ t, t.replace(" + ", "+"), t.replace("KICK + SNARE", "KICK+SN") }, w - 12.0f - nw, 14.0f, Bold), bx(6.0f, up, w - 8.0f, 16.0f), 14.0f, Bold, s.hand ? onto(col(Role::accent), col(Role::raised)) : col(Role::ink));
        if (fx) {
            if (h > 28.0f) level(g, bx(6.0f, h - 9.0f, w - 12.0f, 4.0f), (float) s.amt / 100.0f, s.on ? Role::accent : Role::fx);
            if (s.on) box(g, r, Role::N, Role::accent, 3.0f, 2.0f);
        } else {
            const int b = s.l.bars.getIntValue();
            const auto bars = b == 0 ? juce::String("NOW") : juce::String(b) + (b == 1 ? " BAR" : " BARS");
            const float bw = width(bars, 13.0f, Semi) + 1.0f, bx0 = w - 11.0f - nw - bw;
            if (! low || width(t, 14.0f, Bold) + 12.0f <= bx0) text(g, bars, low ? bx(bx0, up, bw, 16.0f) : bx(6.0f, h - (h < 38.0f ? 17.0f : 20.0f), 44.0f, 16.0f), 13.0f, Semi, s.hand ? onto(col(Role::accent), col(Role::raised)) : col(Role::mid));
            if (pic().getHeight() >= 6.0f) buildPicture(g, pic(), s.l);
        }
        if (ringed()) ring(g, r);
    }
};

// ================ its bank: the twenty kicks, those the drop may bring (30 Dec 2026)
class Drops::Kicks : public Touch
{
public:
    explicit Kicks(Ctx& cc) : Touch(cc)
    {
        setName("bank");
        acts = [this] {
            MenuAsk a;
            if (c.x.drop.bank != 0) a.items.push_back({ "TAKE THEM ALL OUT", "ALL TWENTY COME", [this] { c.proc.hand("BANK EMPTIED", [](Core& k) { k.dropBank(-1, 0); return true; }); } });
            return a;
        };
    }
    int cols = 5;
    R cell(int i) const
    {
        const int rows = 20 / cols;
        const float w = ((float) getWidth() + 2.0f) / (float) cols, h = ((float) getHeight() + 2.0f) / (float) rows;
        const float x = std::round((float) (i % cols) * w), y = std::round((float) (i / cols) * h);
        return bx(x, y, std::round((float) (i % cols + 1) * w) - x - 2.0f, std::round((float) (i / cols + 1) * h) - y - 2.0f);
    }
    void look() { if (const auto s = said(); s != was) { was = s; repaint(); tell(); } }
    void put(int i)
    {
        if (i < 0 || i > 19) return;
        const bool in = ! (c.x.drop.bank >> i & 1u);
        const auto n = "KICK " + juce::String(i + 1);
        c.proc.hand(n + (in ? " IN THE BANK" : " OUT OF THE BANK"), [i, in](Core& k) { k.dropBank(i, in ? 1 : 0); return true; });
        if (in && ! c.x.drop.banked) c.go.say(n + " IS IN. IT COMES ONCE THEN KICK IS ON BANK");
    }
    juce::Rectangle<int> spot(int i) const { return cell(i).toNearestInt(); }
    Help helpNow() override
    {
        const auto& d = c.x.drop;
        const auto n = "KICK " + juce::String(at + 1);
        const bool in = (d.bank >> at & 1u) != 0;
        auto s = d.bank == 0 ? juce::String("None is in: the drop draws from all twenty.") : in ? juce::String("The drop may bring it.") : juce::String("The drop never brings it.");
        if (! d.banked) s = in || d.bank == 0 ? "Not heard: THEN KICK isn't on BANK." : s;
        return { at < 0 ? juce::String("BANK") : n, at < 0 ? juce::String("The kicks this drop draws from.") : s, at < 0 ? juce::String() : juce::String(in ? "IN" : "OUT"), { "CLICK", in ? "OUT" : "IN", "RIGHT CLICK", "ALL OUT" }, {} };
    }
    void mouseMove(const juce::MouseEvent& e) override { aim(find(e.getPosition())); }
    void mouseExit(const juce::MouseEvent& e) override { aim(-1); Touch::mouseExit(e); }
    bool keyPressed(const juce::KeyPress& k) override
    {
        const int by = k.isKeyCode(juce::KeyPress::rightKey) ? 1 : k.isKeyCode(juce::KeyPress::leftKey) ? -1 : k.isKeyCode(juce::KeyPress::downKey) ? cols : k.isKeyCode(juce::KeyPress::upKey) ? -cols : 0;
        if (! keyboard) return Touch::keyPressed(k);
        if (by != 0) { aim((juce::jmax(0, at) + (at < 0 ? 0 : by) + 20) % 20); return true; }
        if (k.isKeyCode(juce::KeyPress::returnKey)) { put(at); return true; }
        return Touch::keyPressed(k);
    }
    void paint(juce::Graphics& g) override
    {
        painted(*this);
        const auto& d = c.x.drop;
        for (int i = 0; i < 20; ++i) {
            const auto r = cell(i);
            const bool in = (d.bank >> i & 1u) != 0, came = d.banked && d.kick == i + 1;
            box(g, r, in ? Role::kick : Role::raised, came ? Role::accent : i == at ? Role::ink : Role::N, 3.0f, came ? 2.0f : 1.0f);
            text(g, juce::String(i + 1), r, 13.0f, in ? Bold : Semi, in ? onto(col(Role::well), col(Role::kick)) : col(d.bank == 0 ? Role::ink : Role::mid), juce::Justification::centred);
        }
        if (ringed()) ring(g, getLocalBounds().toFloat());
    }
protected:
    void click(const juce::MouseEvent& e) override { put(find(e.getPosition())); }
    juce::String said() override
    {
        const auto& d = c.x.drop;
        juce::StringArray s;
        for (int i = 0; i < 20; ++i) if (d.bank >> i & 1u) s.add(juce::String(i + 1));
        return "BANK: " + (s.isEmpty() ? juce::String("ALL TWENTY") : s.joinIntoString(", ")) + (d.banked && d.kick > 0 ? ", LAST KICK " + juce::String(d.kick) : juce::String()) + (d.banked ? "" : ", THEN KICK NOT ON BANK");
    }
private:
    int find(juce::Point<int> p) const { for (int i = 0; i < 20; ++i) if (cell(i).expanded(1.0f).contains(p.toFloat())) return i; return -1; }
    void aim(int i) { if (at != i) { at = i; repaint(); tell(); } }
    int at = -1;
    juce::String was;
};

// ================ the list
Drops::Drops(Ctx& cc) : c(cc), bank(DropBank::of(cc.x)), board(cc, *this, P::PcHist | P::PcDrop | P::PcView << 5 | P::PcView << 1 | P::PcView << 7)
{
    setName("drops");
    tabs = &board.add<Tabs>(juce::StringArray { "DROPS", "ARP EFFECTS" }, [this](int i) { tab(i); });
    parts = &board.add<Tabs>(juce::StringArray { "BUILD", "EFFECT", "LANDS", "KICKS" }, [this](int i) { part(i); });
    pages = &board.add<Tabs>(juce::StringArray { "EFFECTS 1", "EFFECTS 2" }, [this](int i) { page = i; pages->show(i); fx = -1; look(); resized(); });
    parts->size = pages->size = 13.0f;
    for (int i = 0; i < 8; ++i) tiles[0].push_back(std::make_unique<Tile>(*this, false, i));
    for (int i = 0; i < 16; ++i) tiles[1].push_back(std::make_unique<Tile>(*this, true, i));
    for (auto& t : tiles) for (auto& q : t) addChildComponent(*q);
    const auto line = [this](std::vector<Control*>& v, XModel::Ad a, int k, const char* n, bool list) {
        Control& q = list ? static_cast<Control&>(board.add<Pick>(knob(c, a, k))) : static_cast<Control&>(board.add<Line>(knob(c, a, k)));
        q.names = { n };
        v.push_back(&q);
        names.emplace_back(n, &q);
    };
    line(builds, BUILD, 0, "BARS", true), line(builds, BUILD, 1, "BUILD", true), line(builds, BUILD, 2, "BREAK", true), line(builds, BUILD, 3, "GAP", true);
    line(builds, SOUND, 0, "SWEEP", true), line(builds, SOUND, 1, "RISER", false), line(builds, LANDS, 3, "CRASH", false), line(builds, SOUND, 2, "GAP KEEPS", true), line(builds, SOUND, 3, "BUILD KICK", true);
    line(ends, ENDS, 0, "EFFECT", true), line(ends, ENDS, 1, "EFFECT LENGTH", true), line(ends, ENDS, 2, "FAKE DROP", true);
    line(lands, LANDS, 0, "PATTERN", true), line(lands, LANDS, 1, "THEN KICK", true), line(lands, LANDS, 2, "THEN BREAK", true), line(lands, ENDS, 3, "FIRST BARS", true);
    kicks = &board.add<Kicks>();
    line(vary, BANK, 2, "BANK ORDER", true);
    line(vary, VARY, 0, "VARY PITCH", false), line(vary, VARY, 1, "VARY LENGTH", false), line(vary, VARY, 2, "VARY DRIVE", false), line(vary, VARY, 3, "VARY TONE", false);
    names.emplace_back("BANK", kicks);
    for (int k = 0; k < 4; ++k) { Control& q = k ? static_cast<Control&>(board.add<Pick>(knob(c, ARPFX, k))) : static_cast<Control&>(board.add<Line>(knob(c, ARPFX, k))); arp.push_back(&q); names.emplace_back("ARP " + juce::String(k), &q); }
    names.emplace_back("TABS", tabs), names.emplace_back("PARTS", parts), names.emplace_back("PAGES", pages);
    board.told = [this](const XModel::Moved& m) { told(m); };
    const juce::Component::SafePointer<Drops> me(this);
    bank->moved = [me] { if (me != nullptr) me->look(); };
    tab(0);
}
Drops::~Drops() = default;
juce::Component& Drops::tile(int i) const { return *tiles[at][(size_t) juce::jlimit(0, (int) tiles[at].size() - 1, i)]; }
juce::Component* Drops::named(const juce::String& n) const { for (auto& q : names) if (q.first == n) return q.second; return nullptr; }
void Drops::tab(int i) { at = juce::jlimit(0, 1, i); tabs->show(at); resized(); look(); board.fresh(); repaint(); }
void Drops::part(int i) { side = juce::jlimit(0, 3, i); parts->show(side); resized(); board.fresh(); repaint(); }
void Drops::take(int n) { bank->take(n); c.go.take({ Hand::Drops, n, 0, {} }); look(); }
void Drops::handMoved()
{
    const auto h = c.go.hand();
    if (h.kind == Hand::Drops) { if (at != 0) tab(0); if (h.n != bank->shown()) bank->take(h.n); }
    look();
}
void Drops::told(const XModel::Moved& m)
{
    // (read once; again after an UNDO, an A | B, another project: any of the eight may have moved)
    const bool back = m.has(P::PcHist) && c.x.hist.said.isNotEmpty() && std::exchange(histAt, c.x.hist.serial) != c.x.hist.serial;
    if (c.x.page[5].kind == 6 && isShowing() && (! bank->have || back || m.all)) bank->read();
    bank->seen();
    if (m.has(P::PcBeat | P::PcDrop)) for (auto& t : tiles[0]) t->place(t->n == c.x.drop.sel && c.x.drop.state == 2 ? c.x.beat.drop : 0.0f);
    if (m.pieces != P::PcBeat || m.settings || m.all) look();
}
void Drops::look()
{
    const auto& x = c.x;
    for (auto& t : tiles[0]) { auto s = t->s; s.l = bank->d[t->n]; s.hand = t->n == bank->shown(); t->show(s); }
    const auto& v = x.page[page ? 7 : 1];
    for (auto& t : tiles[1]) {
        auto s = t->s;
        s.name = juce::String::fromUTF8(v.ar_name[t->n]).trim(), s.amt = v.ar_amt[t->n], s.route = v.ar_route[t->n], s.hand = v.ar_last == t->n, s.on = ((v.ar_on | v.ar_lat) >> t->n & 1) != 0;
        t->show(s);
    }
    if (pages->isVisible() != (at == 1 && x.page[1].ar_pages > 1)) resized();
    const auto& a = page ? ARPFX2 : ARPFX;
    if (const auto* q = arp[0]->v->address(); q != nullptr && q->b != a.b) { for (int k = 0; k < 4; ++k) arp[(size_t) k]->turns(knob(c, a, k)); board.fresh(); }
    const auto w = "DROP " + juce::String(bank->shown() + 1);
    const auto q = juce::String::fromUTF8(v.ar_name[juce::jlimit(0, 15, v.ar_last)]).trim();
    const auto& d = x.drop;
    const auto l = d.chance ? juce::String("RANDOM") : "P" + juce::String(d.to + 1) + (d.empty ? ", EMPTY" : "");
    kicks->look();
    if (const auto k = w + q + l; k != words) { words = k; repaint(0, titleY - 2, getWidth(), getHeight() - titleY + 2); }
}
void Drops::resized()
{
    const int w = getWidth(), h = getHeight();
    if (w < 40 || h < 100) return;
    const bool tall = h >= 480, small = w < 230;
    const int th = tall ? 30 : 26, lh = tall ? 26 : small ? 19 : 21, bw = (w - 10) / 2;
    tabs->setBounds(4, 0, w - 8, th);
    const int nb = small && ! tall ? 6 : 9;
    std::vector<Control*> show;
    if (at == 1) show = arp;
    else if (side == 0) for (int i = 0; i < nb; ++i) show.push_back(builds[(size_t) i]);
    else if (side == 1) { show = ends; for (int i = juce::jmax(7, nb); i < 9; ++i) show.push_back(builds[(size_t) i]); }   // (small: GAP KEEPS, BUILD KICK here, CRASH where it lands)
    else if (side == 2) { show = lands; if (nb < 7) show.push_back(builds[6]); }
    else { show = vary; if (nb < 9) show.erase(show.begin()); }
    for (auto* v : { &builds, &lands, &ends, &vary, &arp }) for (auto* q : *v) if (std::find(show.begin(), show.end(), q) == show.end()) q->setVisible(false);
    const int rows = at == 1 ? 4 : nb, sy = h - 6 - rows * lh;
    titleY = sy - 20;
    const bool bankIn = at == 0 && side == 3;
    const int first = ! bankIn ? 0 : nb < 9 ? 2 : 4;     // (rows the twenty kicks take)
    kicks->setVisible(bankIn);
    if (bankIn) { kicks->cols = nb < 9 ? 10 : 5; kicks->setBounds(8, sy + 1, w - 16, first * lh - 3); }
    underY = sy + (first + (int) show.size()) * lh;
    for (size_t i = 0; i < show.size(); ++i) { show[i]->setBounds(8, sy + (first + (int) i) * lh, w - 16, lh); show[i]->setVisible(true); }
    parts->setVisible(at == 0);
    parts->setBounds(small ? 48 : 60, titleY - 1, w - (small ? 52 : 64), 20);
    const bool two = at == 1 && c.x.page[1].ar_pages > 1;
    pages->setVisible(two);
    pages->setBounds(4, th + 1, w - 8, 20);
    if (show != shown) { shown = show; board.fresh(); }
    int y = th + 2 + (two ? 22 : 0);
    for (int t = 0; t < 2; ++t) for (auto& q : tiles[t]) q->setVisible(t == at);
    const int n = (int) tiles[at].size(), hh = (titleY - 2 - y) / (n / 2);
    for (int i = 0; i < n; ++i) tiles[at][(size_t) i]->setBounds(4 + (at == 0 ? i % 2 : i / 8) * (bw + 2), y + (at == 0 ? i / 2 : i % 8) * hh, bw, hh - 2);
}
void Drops::paint(juce::Graphics& g)
{
    painted(*this);
    const auto r = getLocalBounds().toFloat();
    panel(g, r);
    const float w = r.getWidth(), y = (float) titleY;
    if (at == 1) {
        const auto& v = c.x.page[page ? 7 : 1];
        text(g, juce::String::fromUTF8(v.ar_name[juce::jlimit(0, 15, v.ar_last)]).trim() + ", ITS SETTINGS", R(8.0f, y, w - 16.0f, 18.0f), 14.0f, Bold, Role::ink);
        return;
    }
    text(g, "DROP " + juce::String(bank->shown() + 1), R(8.0f, y, 60.0f, 18.0f), 14.0f, Bold, Role::ink);
    if (side == 2) {
        const auto& d = c.x.drop;
        const float y1 = (float) underY + 6.0f;
        if (y1 + 40.0f > r.getHeight()) return;
        if (d.chance) {
            const auto L = lines("It lands on another written pattern each time, by chance.", w - 16.0f, 13.0f, Medium, 3);
            for (int i = 0; i < L.size(); ++i) text(g, L[i], R(8.0f, y1 + 16.0f * (float) i, w - 16.0f, 16.0f), 13.0f, Medium, Role::mid);
            return;
        }
        const float e = run(g, R(8.0f, y1, w - 16.0f, 18.0f), { { "IT LANDS ON", 13.0f, Semi, Role::mid, 5.0f }, { "P" + juce::String(d.to + 1), 14.0f, Bold, Role::ink, 0.0f } });
        if (d.empty) {
            text(g, "EMPTY", R(e + 6.0f, y1, 60.0f, 18.0f), 14.0f, Bold, Role::bad);
            const auto L = lines("Nothing is written there: the drop would be silent but for the break.", w - 16.0f, 13.0f, Medium, 3);
            for (int i = 0; i < L.size(); ++i) text(g, L[i], R(8.0f, y1 + 20.0f + 16.0f * (float) i, w - 16.0f, 16.0f), 13.0f, Medium, Role::mid);
        }
    }
}
} // namespace win
