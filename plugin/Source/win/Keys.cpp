// Keys.h says what this is
#include "Keys.h"
#include "../KeyMap.h"

namespace win
{
using P = LoafBreakerProcessor;
using R = juce::Rectangle<float>;
static R at(float x, float y, float w, float h) { return { x, y, w, h }; }
static const int BLACK[11] = { 1, 3, 5, 8, 10, 13, 15, 17, 20, 22, 25 }, WHITE[16] = { 0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26 };

KeyAt keyAt(int n)
{
    for (int i = 0; i < 11; ++i) if (BLACK[i] == n) return { true, i };
    for (int i = 0; i < 16; ++i) if (WHITE[i] == n) return { false, i };
    return {};
}
int keyNo(bool black, int i) { return black ? BLACK[juce::jlimit(0, 10, i)] : WHITE[juce::jlimit(0, 15, i)]; }
juce::String keySays(int n) { const auto k = keyAt(n); return KeyMap::get().labelOf(k.black ? KeyAction::Black : KeyAction::White, k.i); }

// ================ what the white keys play
std::shared_ptr<WhiteJob> WhiteJob::of(XModel& m)
{
    static std::map<XModel*, std::weak_ptr<WhiteJob>> all;
    for (auto i = all.begin(); i != all.end();) i = i->second.expired() ? all.erase(i) : std::next(i);
    if (auto p = all[&m].lock()) return p;
    auto p = std::make_shared<WhiteJob>(m);
    all[&m] = p;
    return p;
}
int WhiteJob::tab(const char* n) const
{
    for (int i = 0; i < juce::jmin(x.m.ntabs, LB_TABS); ++i) if (std::strcmp(x.m.tabs[i], n) == 0) return i;
    return -1;
}
WhiteJob::Job WhiteJob::now() const
{
    const int t = x.m.tab_on;
    if (t < 0) return Other;
    if (std::strcmp(x.m.dom, "LIVE") == 0) {
        if (t == tab("KICKS")) return x.kkeys.mode != 0 ? KickKeys : Slices;
        return t == tab("PERFORM") ? Slices : t == tab("MY KEYS") ? MyKeys : Other;
    }
    return std::strcmp(x.m.dom, "ARP") == 0 && t == tab("EFFECTS") ? Effects : Other;
}
void WhiteJob::seen()
{
    if (std::strcmp(x.m.dom, "LIVE") == 0) mine = tab("MY KEYS") >= 0;
}
void WhiteJob::go(Job j)
{
    if (j == Other || (j == now() && want == Other)) return;
    want = j, tries = 0, wait = 0, stays = 0, replace = j == KickKeys;
    timerCallback();
    if (want != Other) startTimer(30);
}
void WhiteJob::give()                    // (it won't: what is lit is what is, and it is said: 29 Dec 2026)
{
    stopTimer();
    if (const auto j = std::exchange(want, Other); lost) lost(j);
}
void WhiteJob::timerCallback()
{
    auto& p = x.proc;
    // (kept for a quarter of a second more: a turn asked twice, the first answer late, went one page too far)
    if (now() == want) { if (++stays > 8) want = Other, stopTimer(); return; }
    stays = 0;
    // (asked again only when it moved, or when nothing came for half a second)
    if (const juce::String is = juce::String(x.m.dom) + juce::String(x.m.tab_on); is != last) last = is, wait = 0;
    if (--wait > 0) return;
    if (++tries > 12) { give(); return; }
    const bool live = std::strcmp(x.m.dom, "LIVE") == 0, arp = std::strcmp(x.m.dom, "ARP") == 0;
    if (want == Effects ? ! arp : ! live) {
        const int b = want == Effects ? LB_ARP : LB_HOME;
        p.send(P::CmdButton, b, 1), p.send(P::CmdButton, b, 0);
        wait = 18;
        return;
    }
    const int to = tab(want == Effects ? "EFFECTS" : want == KickKeys ? "KICKS" : want == MyKeys ? "MY KEYS" : "PERFORM");
    if (to < 0) { give(); return; }
    if (to != x.m.tab_on) { p.send(P::CmdTurn, LB_SELECT, to - x.m.tab_on); wait = 18; return; }
    // (HOME, KICKS, its MODE on OFF: the slices still)
    if (std::exchange(replace, false)) p.hand("KICK KEYS: REPLACE", [](Core& k) { return k.kkeysDo(4, 1, 0) != 0; });
    wait = 4;
}

// ================ functions
const char* layerName(int l) { static const char* const N[4] = { "PRESSED ALONE", "WITH SEL", "WITH REC", "WITH BOTH" }; return N[juce::jlimit(0, 3, l)]; }
int fnOf(const XModel& x, int b, int layer)
{
    const auto& v = x.page[0];
    return b >= 0 && b < 13 && layer >= 0 && layer < juce::jmax(3, v.bk_rows) && layer < 4 ? v.bk_fn[layer][b] : -1;
}
juce::String fnName(const XModel& x, int f) { const auto& v = x.page[0]; return f >= 0 && f < v.nf && f < 96 ? juce::String::fromUTF8(v.flong[f]) : juce::String(); }
juce::String fnSentence(const juce::String& n)
{
    static const std::map<juce::String, const char*> S {
        { "ROLL 1/8", "Rolls the break in eighths, as long as the key is down. A tap is one roll." },
        { "ROLL 1/16", "Rolls the break in sixteenths, as long as the key is down. A tap is one roll." },
        { "ROLL 1/32", "Rolls the break in thirty-seconds, as long as the key is down. A tap is one roll." },
        { "REVERSE", "The break plays backwards." },
        { "FREEZE", "Holds the slice that plays, as long as the key is down." },
        { "HALF SPEED", "The break at half its speed. Let go: it is back on the beat." },
        { "VINYL BREAK", "The record is stopped by hand. Let go: it spins back up." },
        { "GATE", "Chops the break in time." },
        { "RANDOM", "Slices at random." },
        { "FILTER", "Sweeps the filter over the break. Let go: it opens again." },
        { "DUB", "Throws the break into an echo that rings on." },
        { "ARP", "One of ARP's effects, over what it takes. Each ARP key has its own." },
        { "KICKS OFF", "The pattern's kicks out. One more press: they are back." },
        { "DISTO", "The kick's DISTO, off and on." },
        { "SUB FX", "The effect on the kick's SUB, off and on." },
        { "DRIVE", "The kick's DRIVE, off and on." },
        { "KICKS X2", "A kick on every other step of a bar that has kicks." },
        { "KICKS X4", "A kick on every step of a bar that has kicks." },
        { "TRIPLETS", "The kicks in eighth triplets, from the next beat." },
        { "SUB DRIVE", "The kick's SUB DRIVE, off and on." },
        { "KILL BREAK", "The break goes out, the kick and the drums go on." },
        { "CHAOS", "CHAOS off and on: the break varied, the same way at each loop." },
        { "SPLIT", "SPLIT off and on: this break and another one, in the same bars." },
        { "KICK", "Plays the kick. While recording, it is written." },
        { "SNARE", "Plays the snare. While recording, it is written." },
        { "HAT", "Plays the hat. While recording, it is written." },
        { "CLAP", "Plays the clap. While recording, it is written." },
        { "XSUB", "XSUB off and on: the kick's lows kept out of its dirt." },
        { "MOTION", "The pattern's recorded knob moves, off and on." },
        { "PRE EQ", "The PRE EQ flat, and back." },
        { "KILL DRUMS", "The snare, the hat and the clap out, and back." },
        { "KILL SNARE", "The snare out, and back." },
        { "KILL HAT", "The hat out, and back." },
        { "KILL CLAP", "The clap out, and back." },
        { "CHAOS FILL", "A fill at the end of the bar." },
        { "BRK SEQ", "The break as written by BRK SEQ, off and on." },
        { "BREAK TIME", "The break at its normal time, or back to the last other one." },
        { "HARM", "The kick's harmonics, off and on." },
        { "SCREAM", "The kick's SCREAM, off and on." },
        { "SCREECH", "The kick's SCREECH, off and on." },
        { "DISTO +", "The kick's second DISTO, off and on." },
        { "WRECK", "The kick's WRECK, off and on." },
        { "MB DRIVE", "The kick's drive in three bands, off and on." },
        { "DRIVE ENV", "The kick's drive that moves with its tail, off and on." },
        { "PUNCH LAYER", "The kick's PUNCH, off and on." },
        { "GRIT LAYER", "The kick's GRIT, off and on." },
        { "HIT LAYER", "The kick's HIT, off and on." },
        { "BRK MIX", "The levels of the break's own kicks, snares and hats, off and on." },
        { "NOTE", "Another note, as long as the key is down." },
        { "MID EQ", "The MID EQ flat, and back." },
        { "KICK MODES", "The kick's SUB, PUNCH and HIT plain, and back." },
        { "KICK AIR", "Every tail over before the next kick." },
        { "KICK CRACK", "A kick that falls with a snare of the break takes it into its dirt." },
        { "ROLL SUB", "When the kicks roll, each one's low end is heard, or not." },
        { "MY KEYS", "The white keys do what they were given on MY KEYS." },
    };
    const auto i = S.find(n);
    return i == S.end() ? juce::String() : juce::String(i->second);
}
bool rollFn(int f) { return f >= 0 && f < 3; }
void giveFn(Ctx& c, juce::Component& over, int b, int layer, int fn)
{
    if (b < 0 || (layer == 0 && (fn < 0 || b > 10)) || fnOf(c.x, b, layer) == fn) return;
    auto* cc = &c;
    const auto name = b < 11 ? "KEY " + juce::String(b + 1) : juce::String(b == 11 ? "OCT-" : "OCT+");
    const auto what = fn < 0 ? juce::String("ITS OWN") : fnName(c.x, fn);
    const auto give = [cc, b, layer, fn, name, what] {
        return cc->proc.hand(name + ": " + what, [&](Core& k) { return k.viewEdit(1, 2, b, layer, fn) != 0; });
    };
    const auto told = [cc, name, what, layer] { cc->go.say(name + (layer ? " " + juce::String(layerName(layer)) : juce::String()) + ": " + what, Tone::Good); };
    if (give()) { told(); return; }
    // a ready layout stays as it is, and YOURS has keys already: which one takes it?
    c.go.ask(over, "YOUR OWN LAYOUT HAS KEYS ALREADY",
             "This layout is a ready one: it stays as it is. " + name + " can take " + what + " in YOURS, which the keys will then play.", { "IN YOURS", "NO" }, [cc, give, told](int a) {
        if (a != 0) return;
        const auto yours = [](Core& k) { lb_view_t v; k.view(1, &v); return juce::String(v.bk_presetname) == "YOURS"; };
        cc->proc.hand("LAYOUT: YOURS", [&](Core& k) { for (int i = 0; i < 8 && ! yours(k); ++i) k.viewEdit(1, 3, 1, 0, 0); return yours(k); });
        if (give()) told();
    });
}

// ================ a key played by hand
void Playing::down(int key, int layer)
{
    if (k == key) return;
    up();
    if (key < 0) return;
    k = key;
    auto& p = c.proc;
    if (keyAt(key).black && layer > 0) buttons = layer;
    if (buttons & 1) p.send(P::CmdButton, LB_SEL, 1);
    if (buttons & 2) p.send(P::CmdButton, LB_REC, 1);
    p.send(P::CmdKey, key, 100);
}
void Playing::up()
{
    if (k < 0) return;
    auto& p = c.proc;
    p.send(P::CmdKey, k, 0);
    if (buttons & 2) p.send(P::CmdButton, LB_REC, 0);
    if (buttons & 1) p.send(P::CmdButton, LB_SEL, 0);
    k = -1, buttons = 0;
}

// ================ pictures
Role sliceRoleOf(const XModel& x, int s)
{
    const int b = s >= 0 && s < 64 ? x.page[6].role[s] : 0;   // (a snare's first, as the break's picture, the lanes and the firmware have it)
    return b & 2 ? Role::snare : b & 1 ? Role::kick : b & 4 ? Role::hat : Role::perc;
}
juce::String sliceRoleName(const XModel& x, int s)
{
    const auto r = sliceRoleOf(x, s);
    return r == Role::snare ? "SNARE" : r == Role::kick ? "KICK" : r == Role::hat ? "HAT" : "PERC";
}
void slicePicture(juce::Graphics& g, R r, const XModel& x, int s, const juce::Colour* flat)
{
    const auto& W = x.wave;
    const int cols = (int) W.cols.size() / 4, w = (int) r.getWidth();
    if (cols == 0 || w < 2) return;
    float peak = 0.001f;
    for (int i = 0; i < cols; ++i) peak = juce::jmax(peak, W.cols[(size_t) (4 * i)]);
    const float p0 = s < (int) W.slices.size() ? W.slices[(size_t) s] : (float) s / 16.0f, p1 = s + 1 < (int) W.slices.size() ? W.slices[(size_t) s + 1] : 1.0f;
    const float my = r.getCentreY(), hh = r.getHeight() * 0.5f;
    for (int i = 0; i < w; ++i) {
        const int a = juce::jlimit(0, cols - 1, (int) ((p0 + (p1 - p0) * (float) i / (float) w) * (float) cols));
        const int b = juce::jlimit(a + 1, cols, (int) ((p0 + (p1 - p0) * (float) (i + 1) / (float) w) * (float) cols));
        float m = 0.0f, lo = 0.0f, mi = 0.0f, hi = 0.0f;
        for (int k = a; k < b; ++k) { const auto* v = &W.cols[(size_t) (4 * k)]; m = juce::jmax(m, v[0]), lo = juce::jmax(lo, v[1]), mi = juce::jmax(mi, v[2]), hi = juce::jmax(hi, v[3]); }
        const float y = juce::jmax(0.5f, m / peak * hh);
        g.setColour(flat != nullptr ? *flat : ui::rgb(lo, mi, hi));
        g.fillRect(r.getX() + (float) i, my - y, 1.0f, 2.0f * y);
    }
}
void rhythmPicture(juce::Graphics& g, R r, uint32_t mask, bool tri, juce::Colour hit, juce::Colour rest, float bar, float low)
{
    const int n = tri ? 12 : 16;
    for (int k = 0; k < n; ++k) {
        const bool on = tri || (mask >> k & 1u) != 0;
        const float h = on ? r.getHeight() : low;
        g.setColour(on ? hit : rest);
        g.fillRect(std::round(r.getX() + (float) k * r.getWidth() / (float) n), r.getBottom() - h, bar, h);
    }
}

// ================ what the white keys play, chosen
class Keys::Which : public juce::Component
{
public:
    explicit Which(Keys& kk) : k(kk)
    {
        setName("white keys");
        static const char* const N[4] = { "SLICES", "KICK KEYS", "EFFECTS", "MY KEYS" };
        static const char* const S[4] = { "The white keys play the break's sixteen slices, from their first hit.",
                                          "Each white key brings a rhythm of kicks: the one held takes the pattern's place.",
                                          "Each white key puts an effect over everything, while it is held.",
                                          "Each white key does what it was given on MY KEYS." };
        for (int i = 0; i < 4; ++i) {
            b[i] = std::make_unique<Button>(k.c, N[i], [this, i] { k.job->go((WhiteJob::Job) i); show(); });
            b[i]->help = { N[i], S[i], {}, { "RIGHT CLICK, ON A KEY", "PLAY IT" }, {} };
            b[i]->setName(N[i]);
            addAndMakeVisible(*b[i]);
        }
        show();
    }
    Keys& k;
    std::unique_ptr<Button> b[4];
    int seen = -9;
    void show()
    {
        const auto j = k.job->shown();
        const bool m = k.job->hasMine(), h = k.c.go.hand().kind == Hand::Keys;
        for (int i = 0; i < 4; ++i) {
            b[i]->on(i == j);
            if (const auto e = i == j ? Role::accent : Role::line; b[i]->face.edge != e) { b[i]->face.edge = e; b[i]->repaint(); }
        }
        if (const int s = (m ? 1 : 0) | (h ? 2 : 0); s != seen) { seen = s; resized(); repaint(); }
    }
    void resized() override
    {
        const int h = getHeight(), tq = h >= 80 ? 24 : 18, bh = (h - tq - 8) / 2;
        const bool m = k.job->hasMine(), tight = m && getWidth() < 116;   // (KICK KEYS and MY KEYS side by side in a small window: 29 Dec 2026)
        const int x0 = tight ? 5 : 8, w = getWidth() - x0 - (tight ? 2 : 4), a = juce::roundToInt((float) w * 0.46f);
        for (auto& q : b) q->size = h >= 80 && ! tight ? 14.0f : 13.0f;
        b[0]->setBounds(x0, tq + 2, a - 2, bh), b[2]->setBounds(x0 + a, tq + 2, w - a, bh);
        const int c2 = juce::roundToInt((float) w * 0.55f);
        b[1]->setBounds(x0, tq + 4 + bh, m ? c2 - 2 : w, bh), b[3]->setBounds(x0 + c2, tq + 4 + bh, w - c2, bh);
        b[3]->setVisible(m);
    }
    void paint(juce::Graphics& g) override
    {
        painted(*this);
        const bool on = k.c.go.hand().kind == Hand::Keys;
        const auto r = getLocalBounds().toFloat();
        const int tq = getHeight() >= 80 ? 24 : 18;
        box(g, r, on ? Role::accent : Role::panel, Role::N, 4.0f);
        if (! on) { g.setColour(col(Role::rail)); g.fillRect(0.0f, 0.0f, 3.0f, r.getHeight()); }
        const float w = r.getWidth() - 12.0f, s = getHeight() < 80 ? 13.0f : width("WHITE KEYS PLAY", 15.0f, Bold) <= w ? 15.0f : 14.0f;
        text(g, fit({ "THE WHITE KEYS PLAY", "WHITE KEYS PLAY" }, w, s, Bold), at(9.0f, 1.0f, w, (float) tq), s, Bold, on ? Role::onAccent : Role::ink);
    }
};

// ================ the drop
class Keys::Drop : public Touch
{
public:
    explicit Drop(Keys& kk) : Touch(kk.c), k(kk)
    {
        setName("DROP");
        bar.draw = [](juce::Graphics& g, R r) { g.setColour(col(Role::accent)); g.fillRect(r); };
        bar.setName("drop bar");
        addChildComponent(bar);
        acts = [this] {
            MenuAsk a;
            a.title = "THE DROP TO PLAY";
            for (int i = 0; i < 8; ++i)
                a.items.push_back({ "DROP " + juce::String(i + 1), i == c.x.drop.sel ? "IN HAND" : "", [this, i] { c.go.take({ Hand::Drops, i, 0, {} }); }, i == c.x.drop.sel });
            return a;
        };
    }
    Keys& k;
    Overlay bar;
    juce::String l1, l2;
    bool on = false, empty = false;
    void click(const juce::MouseEvent&) override { k.drop(); }
    void show()
    {
        const auto& d = c.x.drop;
        const auto& m = c.x.m;
        const auto pat = "P" + juce::String(d.to + 1);
        juce::String a = "INTO " + pat, b;
        if (d.state == 0 && m.playing && m.ch_n > 0 && m.ch_drop >= 0 && juce::String(m.pat).startsWithChar('C'))
            a = "INTO " + juce::String(m.pat).upToFirstOccurrenceOf(" ", false, false) + ",", b = "STEP " + juce::String(m.ch_drop + 1) + ": " + pat;
        if (d.state == 1) a = "AT THE NEXT BAR";
        const bool e = d.empty != 0 && d.state == 0;
        if (d.chance) a = "INTO ANY", b = "PATTERN";   // (AFTER, PATTERN on RANDOM: drawn as it is asked)
        if (e) b = b.isEmpty() ? juce::String("EMPTY") : pat + " IS EMPTY", a = a.trimCharactersAtEnd(",") + ",";
        if (a != l1 || b != l2 || e != empty || on != (d.state != 0)) { l1 = a, l2 = b, empty = e, on = d.state != 0; repaint(); tell(); }
        fill();
    }
    void fill()
    {
        const float p = c.x.drop.state == 2 ? juce::jlimit(0.0f, 1.0f, c.x.beat.drop) : 0.0f;
        if (p <= 0.0f) bar.setVisible(false);
        else bar.put({ 6, getHeight() - 6, juce::roundToInt((float) (getWidth() - 12) * p), 3 });
    }
    Help helpNow() override
    {
        const auto& d = c.x.drop;
        Help h { "DROP " + juce::String(d.sel + 1), {}, {}, { "RIGHT CLICK", "THE EIGHT DROPS" }, {} };
        const auto n = d.bars == 0 ? juce::String("The next bar drops") : "The music builds for " + juce::String(d.bars) + (d.bars == 1 ? " bar, then drops" : " bars, then drops");
        const bool chained = c.x.m.ch_n > 0 && c.x.m.ch_drop >= 0 && juce::String(c.x.m.pat).startsWithChar('C');   // (a chain's drop waits for its place: one more press changes nothing)
        h.sentence = d.state == 2 && ! chained ? "One more press: sooner, at the loop's end. STOP: no drop." : d.state != 0 ? "It is coming. STOP: no drop." : n + (d.chance ? juce::String(" into any pattern.") : " into P" + juce::String(d.to + 1) + ".");
        if (d.empty && d.state == 0) h.why = "P" + juce::String(d.to + 1) + " IS EMPTY";
        return h;
    }
    juce::String said() override { return "DROP " + l1 + " " + l2; }
    void resized() override { fill(); }
    void paint(juce::Graphics& g) override
    {
        painted(*this);
        const auto r = getLocalBounds().toFloat();
        const bool tl = getHeight() >= 80, sm = getHeight() < 64, two = l2.isNotEmpty();
        Face f;
        f.on = on, f.over = over, f.down = down, f.focus = ringed();
        f.fill = on ? Role::raised : Role::field, f.edge = on ? Role::accent : Role::line;
        face(g, r, f);
        if (on) box(g, r, Role::N, Role::accent, 4.0f, 2.0f);
        const float s = tl ? 28.0f : 21.0f, y = tl ? (two ? 5.0f : 9.0f) : two ? 1.0f : sm ? 5.0f : 6.0f, w = r.getWidth();
        const auto mid = juce::Justification::centred;
        text(g, "DROP", at(0.0f, y, w, s + 4.0f), s, Bold, Role::ink, mid);
        const float b = r.getHeight() - (tl ? 26.0f : 22.0f) + (two ? 3.0f : 0.0f), lh = tl ? 18.0f : 15.0f;
        text(g, two ? l1 : l1, at(2.0f, two ? b - lh : b, w - 4.0f, 17.0f), 14.0f, Bold, Role::mid, mid);
        if (two) text(g, l2, at(2.0f, b, w - 4.0f, 17.0f), 14.0f, Bold, empty ? onto(col(Role::bad), col(f.fill)) : col(Role::mid), mid);
        if (on && c.x.drop.state == 2) { g.setColour(col(Role::rail)); g.fillRect(6.0f, r.getHeight() - 6.0f, w - 12.0f, 3.0f); }
    }
};

// ================ a key
class Keys::Key : public Touch, public Target
{
public:
    Key(Keys& kk, int nn) : Touch(kk.c), k(kk), n(nn), a(keyAt(nn)) { setName(a.black ? "black key" : "white key"); }
    Keys& k;
    const int n;
    const KeyAt a;
    struct See { juce::String name, says; bool lit = false, pick = false, here = false, aim = false, kicks = false, own = false; WhiteJob::Job job = WhiteJob::Slices; uint32_t mask = 0, tri = 0, wave = 0; Role role = Role::perc;
                 bool operator==(const See&) const = default; } s;
    void show(const See& q)
    {
        if (q == s) return;
        const bool words = q.name != s.name;
        s = q;
        repaint();
        if (words) tell();
    }
    // ---- the hand ----
    void click(const juce::MouseEvent&) override { c.go.take({ Hand::Keys, n, a.black ? k.layer() : 0, {} }); }
    void right(const juce::MouseEvent&) override { k.play.down(n, k.layer()); k.look(); }
    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (! rightDown) { Touch::mouseDrag(e); return; }
        if (auto* q = dynamic_cast<Key*>(k.getComponentAt(e.getEventRelativeTo(&k).getPosition())); q != nullptr && q->n != k.play.key()) { k.play.down(q->n, k.layer()); k.look(); }
    }
    void mouseUp(const juce::MouseEvent& e) override
    {
        if (rightDown) { k.play.up(); k.look(); }
        Touch::mouseUp(e);
    }
    Help helpNow() override
    {
        Help h;
        const auto kb = keySays(n);
        h.key = { kb.isEmpty() ? juce::String("RIGHT CLICK") : "RIGHT CLICK, OR " + kb + " ON THE COMPUTER", "PLAY IT" };
        if (a.black) {
            const int l = k.layer(), f = fnOf(c.x, a.i, l), g = f < 0 ? fnOf(c.x, a.i, 0) : f;
            h.name = fnName(c.x, g).isEmpty() ? "KEY " + juce::String(a.i + 1) : fnName(c.x, g);
            h.sentence = fnSentence(h.name);
            return h;
        }
        const auto no = juce::String(a.i + 1);
        if (s.job == WhiteJob::KickKeys) h.name = "WHITE KEY " + no, h.sentence = a.i == 15 ? "The kick once, or as its TIMING, REPEAT and PITCH say." : "Its rhythm of kicks: " + s.name + ".";
        else if (s.job == WhiteJob::Effects) h.name = s.name, h.sentence = "This effect over everything, as long as the key is down.";
        else if (s.job == WhiteJob::MyKeys) h.name = "WHITE KEY " + no, h.sentence = "What it was given on MY KEYS.";
        else h.name = "SLICE " + no, h.sentence = "Plays from this slice, again and again as long as the key is down.";
        return h;
    }
    juce::String said() override { return (a.black ? "BLACK KEY " : "WHITE KEY ") + juce::String(a.i + 1) + " " + s.name; }
    // ---- a function let go on it ----
    bool takes(const Cargo& q, juce::Point<int>) override { return a.black && q.kind == Cargo::Function && (q.index >= 0 || k.layer() > 0); }
    juce::String would(const Cargo& q, juce::Point<int>) override { return "KEY " + juce::String(a.i + 1) + (k.layer() ? " " + juce::String(layerName(k.layer())) : juce::String()) + ": " + q.name + " IN PLACE OF " + s.name; }
    void aimed(const Cargo* q, juce::Point<int>) override { auto t = s; t.aim = q != nullptr; show(t); }
    void given(const Cargo& q, juce::Point<int>) override { giveFn(c, *this, a.i, k.layer(), q.index); }
    // ---- painted ----
    void paint(juce::Graphics& g) override
    {
        painted(*this);
        a.black ? black(g) : white(g);
        if (ringed()) ring(g, getLocalBounds().toFloat());
    }
    void black(juce::Graphics& g)
    {
        const auto r = getLocalBounds().toFloat();
        const float w = r.getWidth(), h = r.getHeight();
        const bool sm = h < 30.0f, tl = h > 32.0f;
        const auto ground = over && ! s.lit ? Role::raised : s.lit ? Role::accent : s.pick || s.aim ? Role::held : Role::card;
        box(g, r, ground, s.pick || s.aim || s.lit ? Role::accent : Role::line, 3.0f, s.pick || s.aim ? 2.0f : 1.0f, s.aim);
        const auto ink = s.lit ? Role::onAccent : s.own && ground != Role::held ? Role::dim : s.own ? Role::mid : Role::ink, low = s.lit ? Role::onAccent : ground == Role::held ? Role::mid : Role::dim;
        float z = sm ? 13.0f : tl ? 15.0f : 14.0f;
        const float ck = s.says.isEmpty() ? 0.0f : 12.0f;
        const int cut = s.name.indexOfChar(' ');
        const bool two = cut > 0 && width(s.name, 14.0f, Bold) + 24.0f > w;
        const auto l1 = two ? s.name.substring(0, cut) : s.name, l2 = two ? s.name.substring(cut + 1) : juce::String();
        // (a small key's words keep off its frame, two pixels thick in hand: 29 Dec 2026)
        const float half = h * 0.5f, pd = ! sm ? 6.0f : width(l1, 13.0f, Bold) <= w - 5.0f && width(l2, 13.0f, Bold) + ck <= w - 5.0f ? 3.0f : 2.0f;
        const auto top = at(pd, tl ? 3.0f : 1.0f, w - pd - 1.0f, half - 1.0f), bot = at(pd, std::round(half) + 1.0f - (tl ? 2.0f : sm ? 1.0f : 0.0f), w - pd - 1.0f, half - 1.0f);
        if (juce::jmax(width(l1, z, Bold), l2.isEmpty() ? 0.0f : width(l2, z, Bold) + ck) > w - pd - 1.0f) z = 13.0f;
        if (width(l1, z, Bold) > w - pd - 1.0f) z = 12.5f;       // (REVERSE on the narrowest key)
        const auto n1 = fit({ l1, l1.replace("TRIPLETS", "TRIPL.") }, top.getWidth(), z, Bold);
        text(g, n1, top, z, Bold, ink);
        if (two) text(g, l2, bot, z, Bold, ink);
        text(g, s.says, at(w - (sm ? 12.0f : 14.0f), std::round(half) - 1.0f, sm ? 9.0f : 10.0f, half - 1.0f), 13.0f, Medium, low, juce::Justification::centredRight);
    }
    void white(juce::Graphics& g)
    {
        const auto r = getLocalBounds().toFloat();
        const float w = r.getWidth(), h = r.getHeight();
        const auto ground = s.lit ? col(Role::accent) : mix(col(Role::panel), col(Role::ink), over ? 0.24f : 0.145f);
        g.setColour(ground);
        g.fillRoundedRectangle(r, 3.0f);
        if (s.pick) box(g, r, Role::N, Role::accent, 3.0f, 2.0f);
        const auto ink = s.lit ? Role::onAccent : Role::ink;
        const bool kicks = s.job == WhiteJob::KickKeys, slices = s.job == WhiteJob::Slices, low = h >= 28.0f && ! kicks;
        const float th = kicks ? h - 10.0f : low ? h - 14.0f : h;
        text(g, juce::String(a.i + 1), at(5.0f, 0.0f, 18.0f, th), 14.0f, Bold, ink);
        text(g, s.says, at(w - 14.0f, 0.0f, 10.0f, th), 13.0f, Medium, s.lit ? Role::onAccent : Role::mid, juce::Justification::centredRight);
        const auto dark = col(Role::onAccent);
        if (kicks) rhythmPicture(g, at(5.0f, h - 11.0f, w - 10.0f, 7.0f), a.i == 15 ? 1u : s.mask, s.tri != 0, s.lit ? dark : col(Role::kick), s.lit ? mix(dark, col(Role::accent), 0.55f) : mix(ground, col(Role::ink), 0.24f));
        else if (slices) slicePicture(g, at(23.0f, 2.0f, w - 38.0f, (low ? h - 15.0f : h) - 4.0f), c.x, a.i, s.lit ? &dark : nullptr);
        if (low && s.name.isNotEmpty()) {
            const auto t = s.name;
            text(g, t, at(2.0f, h - 16.0f, w - 4.0f, 15.0f), 13.0f, Bold, s.lit ? col(Role::onAccent) : slices ? onto(col(s.role), ground) : col(Role::ink), juce::Justification::centred);
        }
        if (s.here) { g.setColour(col(s.lit ? Role::onAccent : Role::accent)); g.fillRect(3.0f, h - 2.0f, w - 6.0f, 2.0f); }
    }
};

// ================ the row
Keys::Keys(Ctx& cc) : c(cc), job(WhiteJob::of(cc.x)), play(cc), board(cc, *this, P::PcModel | P::PcBeat | P::PcDrop | P::PcKKeys | P::PcWave | P::PcView | P::PcView << 1 | P::PcView << 6)
{
    setName("keys");
    job->seen();
    which = std::make_unique<Which>(*this);
    dropB = std::make_unique<Drop>(*this);
    addAndMakeVisible(*which);
    addAndMakeVisible(*dropB);
    for (int i = 0; i < 27; ++i) keys.push_back(std::make_unique<Key>(*this, i)), addAndMakeVisible(*keys.back());
    board.told = [this](const XModel::Moved& m) { told(m); };
    job->lost = [this](WhiteJob::Job j) {
        static const char* const N[4] = { "SLICES", "KICK KEYS", "EFFECTS", "MY KEYS" };
        if (j >= 0) c.go.say(juce::String("THE WHITE KEYS COULDN'T GO TO ") + N[j] + ": TRY AGAIN", Tone::Bad);
        which->show(), look();
    };
    look();
}
Keys::~Keys() { job->lost = {}; }
juce::Component& Keys::key(int n) const { return *keys[(size_t) juce::jlimit(0, 26, n)]; }
juce::Component& Keys::named(const juce::String& n) const
{
    if (n == "DROP") return *dropB;
    for (auto& b : which->b) if (b->getName() == n) return *b;
    return *which;
}
int Keys::layer() const { const auto h = c.go.hand(); return h.kind == Hand::Keys && keyAt(h.n).black ? juce::jlimit(0, 3, h.sub) : 0; }
void Keys::handMoved() { which->show(); look(); }
void Keys::drop() { c.proc.viewEdit(6, 2, 0, 0, 0); }
void Keys::told(const XModel::Moved& m)
{
    job->seen();
    if (m.has(P::PcModel | P::PcKKeys)) which->show();
    if (m.has(P::PcDrop | P::PcModel)) dropB->show();
    else if (m.has(P::PcBeat)) dropB->fill();
    look();
}
void Keys::look()
{
    const auto& x = c.x;
    const auto hand = c.go.hand();
    const auto j = job->shown() == WhiteJob::Other ? WhiteJob::Slices : job->shown();
    const uint32_t fm1 = c.proc.fm1Keys();
    const int l = layer();
    for (auto& q : keys) {
        auto s = q->s;
        const int i = q->a.i;
        s.says = keySays(q->n);
        s.pick = hand.kind == Hand::Keys && hand.n == q->n;
        const bool finger = play.key() == q->n || (fm1 >> q->n & 1u) != 0;
        if (q->a.black) {
            int f = fnOf(x, i, l);
            s.own = l > 0 && f < 0;
            if (f < 0) f = fnOf(x, i, 0);
            s.name = fnName(x, f);
            s.lit = finger || x.m.padon[i] != 0;
        } else {
            s.job = j;
            s.lit = finger || x.m.key == i;
            s.here = false;
            if (j == WhiteJob::KickKeys) {
                const auto& k = x.kkeys;
                s.name = juce::String::fromUTF8(k.name[i]).trim(), s.mask = i < 15 ? k.m[i] : 1u, s.tri = i < 15 ? k.tri >> i & 1u : 0u;
                s.lit = s.lit || k.held == i || k.latched == i;
                if (k.mode >= 0 && k.mode < 6 && std::strcmp(k.modename[k.mode], "CHAIN") == 0) for (int n = 0; n < juce::jmin(4, k.chn); ++n) s.lit = s.lit || k.chain[n] == i;
            } else if (j == WhiteJob::Effects) {
                const auto& v = x.page[1];
                s.name = juce::String::fromUTF8(v.ar_name[i]), s.mask = s.tri = 0;
                s.lit = s.lit || ((v.ar_on | v.ar_lat) >> i & 1) != 0;
            } else {
                s.name = j == WhiteJob::Slices ? sliceRoleName(x, i) : juce::String(), s.role = sliceRoleOf(x, i), s.mask = s.tri = 0;
                s.here = j == WhiteJob::Slices && x.beat.playing && x.beat.slice == i;
            }
            s.wave = x.wave.serial;
        }
        q->show(s);
    }
}
void Keys::resized()
{
    const int h = getHeight(), hw = juce::roundToInt((float) left * 0.5f), x0 = left + 8, bh = h >= 80 ? 36 : h < 64 ? 28 : 30, wy = bh + 2;
    which->setBounds(0, 0, hw, h);
    dropB->setBounds(hw + 4, 0, left - hw - 4, h);
    static const float BP[11] = { 1, 2, 3, 5, 6, 8, 9, 10, 12, 13, 15 };
    const float s = (float) (getWidth() - x0) / 16.0f;
    for (auto& q : keys) {
        const int i = q->a.i;
        if (q->a.black) { const int w = juce::roundToInt(s - 3.0f); q->setBounds(juce::roundToInt((float) x0 + BP[i] * s - (float) w * 0.5f), 0, w, bh); }
        else { const int a = juce::roundToInt((float) x0 + (float) i * s), b = juce::roundToInt((float) x0 + (float) (i + 1) * s); q->setBounds(a, wy, b - a - 2, h - wy); }
    }
}
void Keys::paint(juce::Graphics&) { painted(*this); }

} // namespace win
