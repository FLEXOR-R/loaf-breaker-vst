// The eight drops and ARP's effects, at the list's place (Live.h)
#include "Live.h"
#include "Curves.h"
#include "Menu.h"

namespace win
{
using P = LoafBreakerProcessor;
using R = juce::Rectangle<float>;
static R bx(float x, float y, float w, float h) { return { x, y, w, h }; }
static const auto RIGHT = juce::Justification::centredRight;
static const XModel::Ad ARPFX = XModel::ad(3, 9, 0), ARPFX2 = XModel::ad(3, 9, 9), BUILD = XModel::ad(3, 8, 4), LANDS = XModel::ad(3, 8, 2), SOUND = XModel::ad(3, 8, 6), ENDS = XModel::ad(3, 8, 10), CHANCE = XModel::ad(3, 8, 11);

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
bool byChance(const juce::String& s) { return s.startsWith("RANDOM") || s.startsWith("IN TURN") || s == "AGAIN"; }
Rolls rollsOf(const juce::String& s)
{
    Rolls r;
    r.chance = byChance(s), r.stutter = s == "STUTTER", r.climb = s == "KICK CLIMB";
    r.snare = s.startsWith("SNARE") || s == "KICK+SNARE" || s == "ALL ROLL";
    r.kick = s.startsWith("KICK") || s == "ALL ROLL";
    r.brk = s == "SNARE+BRK" || s == "KICK+BRK" || s == "ALL ROLL" || s == "BRK ROLLS";
    return r;
}
static DropBank::Look lookOf(const lb_view_t& v)
{
    const auto w = [&](int k) { return juce::String::fromUTF8(v.dr_k[0][k][1]).trim(); };
    return { w(0), w(1), w(2), w(3) };
}
void DropBank::read()
{
    Look q[8];
    bool ok = false;
    x.proc.silent(false, [&](Core& k) {
        static lb_view_t v;
        ok = true;
        for (int n = 0; n < 8 && ok; ++n) if ((ok = k.dropDo(LB_DR_DROPS, LB_DR_TAKE, n) != 0)) k.view(6, &v), q[n] = lookOf(v);
    });
    if (! ok) return;
    have = true;
    for (int i = 0; i < 8; ++i) d[i] = q[i];
    if (moved) moved();
}
void DropBank::seen()
{
    if (want >= 0 && x.drop.sel == want) stopTimer(), want = -1;
    if (want >= 0 || x.page[5].kind != 6 || x.drop.sel < 0 || x.drop.sel > 7) return;
    if (const auto q = lookOf(x.page[5]); have && ! (q == d[x.drop.sel])) { d[x.drop.sel] = q; if (moved) moved(); }
}
void DropBank::take(int n, std::function<void()> then)
{
    if (n < 0 || n > 7) return;
    if (n != shown()) {
        if (! x.proc.hand("DROP " + juce::String(n + 1), [n](Core& k) { return k.dropDo(LB_DR_DROPS, LB_DR_TAKE, n) != 0; })) return;
        want = n, startTimer(500);
        if (moved) moved();
    }
    if (then) then();
}
static float gapOf(const juce::String& s, int bars)   // of the build
{
    const float beats = s == "1/16" ? 0.25f : s == "1/8" ? 0.5f : s == "1 BEAT" || byChance(s) ? 1.0f : s == "1/2 BAR" ? 2.0f : s == "1 BAR" ? 4.0f : 0.0f;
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
        const auto q = rollsOf(d.roll);
        if (d.sweep != "NONE") {         // (the filter that opens or closes, behind what rolls)
            const bool up = d.sweep != "LOW-PASS";
            juce::Path p;
            p.startNewSubPath(x0, y0 + h), p.lineTo(x0, up ? y0 + h : y0 + 2.0f), p.lineTo(x0 + end, up ? y0 + 2.0f : y0 + h), p.lineTo(x0 + end, y0 + h), p.closeSubPath();
            g.setColour(col(Role::rail)), g.fillPath(p);
            if (! q.snare && ! q.kick && ! q.brk && ! q.stutter && ! q.chance) g.setColour(col(Role::ink)), g.drawLine(x0, up ? y0 + h - 1.5f : y0 + 2.0f, x0 + end, up ? y0 + 2.0f : y0 + h - 1.5f, 1.75f);
        }
        if (q.stutter) {
            float x = 0.0f, k = w / 7.0f;
            g.setColour(col(Role::mid));
            while (x < end - 1.0f) { g.fillRect(x0 + x, y0 + 3.0f, juce::jmax(1.5f, juce::jmin(k, end - x) - 1.5f), h - 4.0f); x += k; k = juce::jmax(3.0f, k * 0.78f); }
        } else if (q.chance) {
            static const float T[10] = { 0.02f, 0.13f, 0.2f, 0.38f, 0.45f, 0.5f, 0.66f, 0.72f, 0.88f, 0.94f };
            for (int i = 0; i < 10; ++i) tick(T[i], i % 3 ? Role::snare : Role::kick, 0.5f + (float) (i * 37 % 50) / 100.0f);
        } else if (q.snare || q.kick || q.brk) {
            float t = 0.0f, u = 0.125f;
            for (int i = 0; t < 0.985f; ++i) {
                const bool other = i % 2 == 1;
                tick(t, q.kick && q.snare && q.brk ? (i % 3 == 0 ? Role::kick : i % 3 == 1 ? Role::snare : Role::brk) : q.brk && other ? Role::brk : q.kick && ! (q.snare && other) ? Role::kick : q.snare ? Role::snare : Role::brk,
                     q.climb ? 0.2f + 0.8f * t : 0.4f + 0.6f * t);
                t += u, u = t < 0.5f ? 0.0833f : t < 0.75f ? 0.0625f : 0.036f;
            }
        }
    }
    g.setColour(col(Role::accent));
    g.fillRect(x0 + w - 3.0f, y0, 3.0f, h);
}
static juce::String rollName(const DropBank::Look& l)
{
    const auto& r = l.roll;
    return r == "NO ROLL" ? (l.sweep == "NONE" ? juce::String("NO ROLL") : juce::String("SWEEP")) : r == "SNARE ROLL" ? juce::String("SNARE") : r == "KICK ROLL" ? juce::String("KICK") : r == "BRK ROLLS" ? juce::String("BREAK") : r == "ALL ROLL" ? juce::String("ALL") : byChance(r) ? juce::String("RANDOM") : r.replace("+", " + ");
}
static juce::String rollSays(const DropBank::Look& l)   // "2 bars, ...": what is heard in it
{
    const auto q = rollsOf(l.roll);
    juce::StringArray w;
    if (q.snare) w.add("the snare");
    if (q.kick) w.add("the kick");
    if (q.brk) w.add("the break");
    juce::String t = q.chance ? juce::String(" of a roll drawn by chance") : q.stutter ? juce::String(", the break stutters faster and faster") : w.isEmpty() ? juce::String()
                     : ", " + (w.size() > 2 ? "the snare, the kick and the break" : w.joinIntoString(" and ")) + (w.size() > 1 ? " roll" : " rolls") + " faster and faster" + (q.climb ? ", higher and higher" : "");
    if (l.sweep != "NONE") t << (t.isEmpty() ? " of filter sweep" : byChance(l.sweep) ? "" : ", under a filter");
    return t;
}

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
    struct See { DropBank::Look l; juce::String name; int amt = 0, route = 0; bool hand = false, on = false, turn = false; bool operator==(const See&) const = default; } s;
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
            t = juce::String(b) + (b == 1 ? " bar" : " bars") + rollSays(s.l);
            if (byChance(s.l.gap)) t += ", a silence drawn by chance";
            else if (s.l.gap != "NONE") t += ", " + s.l.gap.toLowerCase() + " of silence";
            t += ", then the drop.";
        }
        if (s.turn) t += " It is one of those that come by chance.";
        return { "DROP " + juce::String(n + 1), t, {}, { "CLICK", "IT IS THE ONE DROP PLAYS", "RIGHT CLICK", "COPY, PASTE" }, {} };
    }
    juce::String said() override { return fx ? s.name : "DROP " + juce::String(n + 1) + " " + rollName(s.l) + (s.turn ? ", BY CHANCE" : ""); }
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
        const auto t = fx ? s.name : rollName(s.l);
        const bool low = ! fx && h < 30.0f;   // (a window wide and low: one line, its bars beside its name, not over it; 29 Dec 2026)
        const float up = low ? std::round((h - 16.0f) * 0.5f) : h < 38.0f ? 0.0f : 2.0f;
        const auto num = juce::String(number() + 1);
        const float nw = width(num, 13.0f) + 4.0f;
        text(g, num, bx(6.0f, up, w - 11.0f, 16.0f), 13.0f, s.turn ? Bold : Semi, s.turn ? onto(col(Role::accent), col(Role::raised)) : col(Role::dim), RIGHT);   // (one of those that come by chance)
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

// ================ what may come: the boxes of the list in hand (31 Dec 2026, the firmware's VERSION 45)
class Drops::Boxes : public Touch, public Target
{
public:
    explicit Boxes(Ctx& cc) : Touch(cc)
    {
        setName("boxes");
        setWantsKeyboardFocus(true);
        acts = [this] {
            MenuAsk a;
            const auto& l = c.x.drop.of;
            if (at >= 0 && at < l.n) a.items.push_back({ "ONLY " + word(at), "ALWAYS IT", [this, p = (int) l.place[at], w = word(at)] { order(LB_DR_ONLY, p, "ONLY " + w); } });
            if (l.n > 2) a.items.push_back({ "ANY OF THEM", "BY CHANCE", [this] { order(LB_DR_ANY, 0, name() + ": ANY"); } });
            return a;
        };
    }
    juce::String name() const { return juce::String::fromUTF8(c.x.drop.of.name).trim(); }
    juce::String word(int i) const { return juce::String::fromUTF8(c.x.drop.of.box[i]).trim(); }
    bool breaks() const { return c.x.drop.list == LB_DR_BREAK; }
    int count() const { return c.x.drop.of.n + (breaks() ? 1 : 0); }    // (BREAK's last: another of the library)
    bool lit(int i) const { return i < c.x.drop.of.n && (c.x.drop.of.lit >> i & 1u) != 0; }
    juce::Rectangle<int> spot(int i) const { return cell(i).toNearestInt(); }
    int size() const { return count(); }
    void look()
    {
        const auto& o = c.x.drop;
        juce::String s;
        s << o.list << ' ' << (int) o.of.lit << ' ' << (int) o.of.there << ' ' << (int) o.know[o.list] << ' ' << (int) o.place[o.list] << ' ' << o.of.chance;
        for (int i = 0; i < o.of.n; ++i) s << ' ' << word(i);
        if (s == was) return;
        const bool other = s.upToFirstOccurrenceOf(" ", false, false) != was.upToFirstOccurrenceOf(" ", false, false);
        was = s;
        if (other) top = 0, at = -1;
        shape();
        repaint(), tell();
    }
    void resized() override { shape(); }
    void put(int i)
    {
        const auto& l = c.x.drop.of;
        if (i < 0 || i >= count()) return;
        if (i >= l.n) { more(); return; }
        const auto w = word(i);
        if (! lit(i) && ! (l.there >> i & 1u)) { c.go.say("NOTHING IS WRITTEN IN " + w); return; }
        if (lit(i) && ! (l.lit & (l.lit - 1u)) && (! l.none || i == 0)) { c.go.say(l.none ? "PUT ANOTHER IN: IT TAKES ITS PLACE" : "ONE STAYS IN"); return; }
        order(lit(i) ? LB_DR_OUT : LB_DR_IN, l.place[i], w + (lit(i) ? " OUT" : " MAY COME"));
    }
    void more()                          // (BREAK) the library's, those already lit ticked
    {
        if (! c.x.list(LANDS, 2)) return;
        MenuAsk a;
        a.title = "A BREAK THAT MAY COME";
        const auto all = c.x.list(LANDS, 2)->v;
        for (int i = 2; i < all.size(); ++i) {
            const auto n = all[i];
            if (byChance(n)) continue;
            bool in = false;
            for (int k = 0; k < c.x.drop.of.n; ++k) in = in || (c.x.drop.of.place[k] == i && lit(k));
            a.items.push_back({ n, {}, [this, i, n, in] { order(in ? LB_DR_OUT : LB_DR_IN, i, n + (in ? " OUT" : " MAY COME")); }, in });
        }
        Menu::open(*this, spot(juce::jmax(0, count() - 1)), std::move(a), &c.help);
    }
    Help helpNow() override
    {
        const auto& l = c.x.drop.of;
        if (at < 0) return { name(), l.chance ? "Those lit may come: one of them at each drop." : "One lit: always it. Light several: one of them each time.", {}, { "CLICK", "IN OR OUT", "RIGHT CLICK", "ONLY IT, ANY" }, {} };
        if (at >= l.n) return { "ANOTHER BREAK", "Any break of the library may come too.", {}, { "CLICK", "ITS LIST" }, {} };
        const bool in = lit(at);
        return { word(at), ! in && ! (l.there >> at & 1u) ? "Nothing is written there." : ! in ? "It never comes." : l.chance ? "It may come." : "Always it.", in ? "IN" : "OUT", { "CLICK", in ? "OUT" : "IN", "RIGHT CLICK", "ONLY IT, ANY" }, {} };
    }
    void mouseMove(const juce::MouseEvent& e) override { aim(find(e.getPosition())); }
    void mouseExit(const juce::MouseEvent& e) override { aim(-1); Touch::mouseExit(e); }
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        const int t = juce::jlimit(0, juce::jmax(0, rows - seen), top - (w.deltaY > 0 ? 1 : w.deltaY < 0 ? -1 : 0));
        if (rows <= seen) { Touch::mouseWheelMove(e, w); return; }
        if (t != top) { top = t; repaint(); }
    }
    bool keyPressed(const juce::KeyPress& k) override
    {
        const int by = k.isKeyCode(juce::KeyPress::rightKey) ? 1 : k.isKeyCode(juce::KeyPress::leftKey) ? -1 : k.isKeyCode(juce::KeyPress::downKey) ? cols : k.isKeyCode(juce::KeyPress::upKey) ? -cols : 0;
        if (! keyboard) return Touch::keyPressed(k);
        if (by != 0) {
            aim(juce::jlimit(0, count() - 1, at < 0 ? 0 : at + by));
            const int row = at / cols;
            top = juce::jlimit(juce::jmax(0, row - seen + 1), row, top);
            repaint();
            return true;
        }
        if (k.isKeyCode(juce::KeyPress::returnKey)) { put(at); return true; }
        return Touch::keyPressed(k);
    }
    bool takes(const Cargo& q, juce::Point<int>) override { return breaks() && q.kind == Cargo::Break && q.from == Cargo::Here && q.index >= 0; }
    juce::String would(const Cargo& q, juce::Point<int>) override { return "LET GO: " + q.name + " MAY COME"; }
    void aimed(const Cargo* q, juce::Point<int>) override { if (into != (q != nullptr)) { into = q != nullptr; repaint(); } }
    void given(const Cargo& q, juce::Point<int>) override { order(LB_DR_IN, q.index + 2, q.name + " MAY COME"); }
    void paint(juce::Graphics& g) override
    {
        painted(*this);
        const auto& o = c.x.drop;
        const auto role = o.list == LB_DR_KICK ? Role::kick : o.list == LB_DR_BREAK ? Role::brk : o.list == LB_DR_EFFECT ? Role::fx : Role::value;
        for (int i = top * cols; i < juce::jmin(count(), (top + seen) * cols); ++i) {
            const auto r = cell(i);
            const bool more = i >= o.of.n, in = lit(i), came = ! more && o.know[o.list] == 2 && o.place[o.list] == o.of.place[i];
            box(g, r, in ? role : more ? Role::N : Role::raised, came ? Role::accent : i == at ? Role::ink : more ? Role::line : Role::N, 3.0f, came ? 2.0f : 1.0f);
            const auto w = more ? juce::String("+ BREAK") : short_(i);
            text(g, fit({ w, w.replace("+", "") }, r.getWidth() - 4.0f, 13.0f, in ? Bold : Semi), r, 13.0f, in ? Bold : Semi, in ? onto(col(Role::well), col(role)) : col(! more && ! (o.of.there >> i & 1u) ? Role::faint : Role::ink), juce::Justification::centred);
        }
        if (rows > seen) {
            const float h = (float) getHeight(), k = h * (float) seen / (float) rows;
            g.setColour(col(Role::rail)), g.fillRect((float) getWidth() - 3.0f, 0.0f, 3.0f, h);
            g.setColour(col(Role::mid)), g.fillRect((float) getWidth() - 3.0f, (h - k) * (float) top / (float) juce::jmax(1, rows - seen), 3.0f, k);
        }
        if (into || ringed()) ring(g, getLocalBounds().toFloat());
    }
protected:
    void click(const juce::MouseEvent& e) override { put(find(e.getPosition())); }
    void right(const juce::MouseEvent& e) override { aim(find(e.getPosition())); Touch::right(e); }
    juce::String said() override
    {
        const auto& o = c.x.drop;
        juce::StringArray s;
        for (int i = 0; i < o.of.n; ++i) if (lit(i)) s.add(word(i));
        return name() + (o.of.chance ? ", MAY COME: " : ", ALWAYS: ") + s.joinIntoString(", ");
    }
private:
    juce::String short_(int i) const { const auto w = word(i); return w.startsWith("KICK ") && w.substring(5).containsOnly("0123456789") ? w.substring(5) : w.startsWith("DROP ") ? w.substring(5) : w; }
    void order(int op, int place, const juce::String& step)
    {
        const int l = c.x.drop.list;
        if (! c.proc.hand(step, [l, op, place](Core& k) { return k.dropDo(l, op, place) != 0; }))
            c.go.say(l == LB_DR_BREAK ? "29 BREAKS MAY COME AT MOST: TAKE ONE OUT" : "NOTHING IS WRITTEN THERE");
    }
    void shape()
    {
        const int n = juce::jmax(1, count());
        float w = 20.0f;
        for (int i = 0; i < c.x.drop.of.n; ++i) w = juce::jmax(w, width(short_(i), 13.0f, Bold) + 8.0f);
        if (breaks()) w = juce::jmax(w, width("+ BREAK", 13.0f, Semi) + 8.0f);
        cols = juce::jlimit(1, n, (int) ((float) (getWidth() - 4) / w));
        if (n > 9 && cols >= 10 && n < 24) cols = 10;    // (the kicks: tens under tens)
        else if (n > 9 && cols >= 5 && cols < 10 && n < 24) cols = 5;
        rows = (n + cols - 1) / cols;
        seen = juce::jlimit(1, rows, getHeight() / 17);
        top = juce::jlimit(0, juce::jmax(0, rows - seen), top);
    }
    R cell(int i) const
    {
        const float w = ((float) getWidth() + 2.0f - (rows > seen ? 5.0f : 0.0f)) / (float) cols, h = juce::jmin(26.0f, ((float) getHeight() + 2.0f) / (float) seen);
        const int r = i / cols - top;
        const float x = std::round((float) (i % cols) * w), y = std::round((float) r * h);
        return bx(x, y, std::round((float) (i % cols + 1) * w) - x - 2.0f, std::round((float) (r + 1) * h) - y - 2.0f);
    }
    int find(juce::Point<int> p) const { for (int i = top * cols; i < juce::jmin(count(), (top + seen) * cols); ++i) if (cell(i).expanded(1.0f).contains(p.toFloat())) return i; return -1; }
    void aim(int i) { if (at != i) { at = i; repaint(); tell(); } }
    int cols = 5, rows = 4, seen = 4, top = 0, at = -1;
    bool into = false;
    juce::String was;
};

// ================ the list
Drops::Drops(Ctx& cc) : c(cc), bank(DropBank::of(cc.x)), board(cc, *this, P::PcHist | P::PcDrop | P::PcView << 5 | P::PcView << 1 | P::PcView << 7)
{
    setName("drops");
    tabs = &board.add<Tabs>(juce::StringArray { "DROPS", "ARP EFFECTS" }, [this](int i) { tab(i); });
    parts = &board.add<Tabs>(juce::StringArray { "BUILD", "EFFECT", "LANDS", "CHANCE" }, [this](int i) { part(i); });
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
    line(builds, BUILD, 0, "BARS", true), line(builds, BUILD, 1, "ROLL", true), line(builds, BUILD, 2, "SWEEP", true), line(builds, BUILD, 3, "GAP", true);
    line(builds, SOUND, 0, "RISER", false), line(builds, SOUND, 1, "BUILD KICK", true);
    line(ends, ENDS, 0, "EFFECT", true), line(ends, ENDS, 1, "EFFECT LENGTH", true), line(ends, ENDS, 2, "IN GAP", true);
    line(lands, LANDS, 0, "PATTERN", true), line(lands, LANDS, 1, "THEN KICK", true), line(lands, LANDS, 2, "THEN BREAK", true), line(lands, ENDS, 3, "ENTRY", true), line(lands, LANDS, 3, "CRASH", false);
    line(may, CHANCE, 0, "WHAT MAY COME", true);
    boxes = &board.add<Boxes>();
    line(may, CHANCE, 3, "ORDER", true), line(may, SOUND, 2, "VARY PITCH", false), line(may, SOUND, 3, "VARY SOUND", false);
    names.emplace_back("BOXES", boxes);
    for (int k = 0; k < 4; ++k) { Control& q = k ? static_cast<Control&>(board.add<Pick>(knob(c, ARPFX, k))) : static_cast<Control&>(board.add<Line>(knob(c, ARPFX, k))); arp.push_back(&q); names.emplace_back("ARP " + juce::String(k), &q); }
    names.emplace_back("TABS", tabs), names.emplace_back("PARTS", parts), names.emplace_back("PAGES", pages);
    board.told = [this](const XModel::Moved& m) { told(m); };
    const juce::Component::SafePointer<Drops> me(this);
    bank->moved = [me] { if (me != nullptr) me->look(); };
    tab(0);
}
Drops::~Drops() = default;
juce::Rectangle<int> Drops::boxAt(int i) const { return boxes->spot(i); }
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
    for (auto& t : tiles[0]) { auto s = t->s; s.l = bank->d[t->n]; s.hand = t->n == bank->shown(), s.turn = (x.drop.turns >> t->n & 1u) != 0; t->show(s); }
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
    const auto l = d.chance ? "ANY " + juce::String((int) d.on[LB_DR_PATTERN]) : "P" + juce::String(d.to + 1) + (d.empty ? ", EMPTY" : "");
    boxes->look();
    if (const auto k = w + q + l; k != words) { words = k; repaint(0, titleY - 2, getWidth(), getHeight() - titleY + 2); }
}
void Drops::resized()
{
    const int w = getWidth(), h = getHeight();
    if (w < 40 || h < 100) return;
    const bool tall = h >= 480, small = w < 230;
    const int th = tall ? 30 : 26, lh = tall ? 26 : small ? 19 : 21, bw = (w - 10) / 2;
    tabs->setBounds(4, 0, w - 8, th);
    const auto& show = at == 1 ? arp : side == 0 ? builds : side == 1 ? ends : side == 2 ? lands : may;
    for (auto* v : { &builds, &lands, &ends, &may, &arp }) if (v != &show) for (auto* q : *v) q->setVisible(false);
    // (the four parts begin at the same line: the eight don't move under the hand from one to another)
    const bool boxIn = at == 0 && side == 3;
    const int need = 4 * lh + 6 * 19, room = h - 6 - 20 - (th + 4) - 4 * (small ? 30 : 34), foot = at == 1 ? 4 * lh : juce::jmax(6 * lh, juce::jmin(tall ? need + 60 : need, room));
    const int sy = h - 6 - foot;
    titleY = sy - 20;
    boxes->setVisible(boxIn);
    const int first = foot - 4 * lh;     // (what the boxes take, under their list's name)
    if (boxIn) boxes->setBounds(8, sy + lh + 2, w - 16, first - 5);
    underY = sy + (int) show.size() * lh;
    for (size_t i = 0; i < show.size(); ++i) { show[i]->setBounds(8, sy + (boxIn && i > 0 ? first : 0) + (int) i * lh, w - 16, lh); show[i]->setVisible(true); }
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
            const auto L = lines("It lands on one of " + juce::String((int) d.on[LB_DR_PATTERN]) + " patterns, drawn at each drop: CHANCE says which.", w - 16.0f, 13.0f, Medium, 3);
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
