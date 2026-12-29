// lbwin sheets [DIR]: the sheet of each thing in hand at the four sizes of the drawings, folded and opened; every knob the core has found on one of them, or on the
// list of those left out with a reason, and reached by clicks; every setting turned once by the mouse and read back, then UNDO of all of it; the rows, the line over
// the picture, BRK SEQ's steps; what is painted when nothing moves.
#include "Win.h"
#include "../Source/win/Sheets.h"
#include "../Source/win/TopBar.h"
#include "../Source/Fm1Desk.h"
#include "../Source/Library.h"

namespace
{
using namespace win;
using wins::Rig;
using wins::check;
using wins::same;
using wins::msg;
using Pt = juce::Point<float>;
using Ad = XModel::Ad;
Ad ad(int k, int a, int b = 0, int c = 0) { return XModel::ad(k, a, b, c); }
juce::String at(Ad a, int k) { return juce::String(a.kind) + "/" + juce::String(a.a) + "/" + juce::String(a.b) + "/" + juce::String(a.c) + "." + juce::String(k); }
Hand hand(Hand::Kind k, int n = 0, const juce::String& g = {}) { return { k, n, 0, g }; }
struct Size { const char* name; int w, windowH; bool small, side; };
const Size SIZES[] = { { "1000", 760, 650, true, false }, { "1200", 932, 750, false, false }, { "1600", 1276, 1000, false, true }, { "1920", 1596, 1080, false, true } };
struct What { const char* name; Hand h; };
const What ALL[] = { { "kick", { Hand::Kick } }, { "snare", { Hand::Drum, 1 } }, { "hat", { Hand::Drum, 2 } }, { "clap", { Hand::Drum, 3 } }, { "break", { Hand::Break } }, { "out", { Hand::Out } } };

// the three of a sound over each other, as the window stacks them; the picture's place empty
struct Stack : juce::Component
{
    SheetHead head;
    ChoiceRows rows;
    SheetView sheet;
    SeqSheet seq;
    bool steps = false;
    int side = 0;
    Stack(Ctx& c) : head(c), rows(c), sheet(c), seq(c) { for (auto* p : { (juce::Component*) &head, (juce::Component*) &rows, (juce::Component*) &sheet, (juce::Component*) &seq }) addAndMakeVisible(p); }
    int put(const Hand& h, const Size& z)
    {
        steps = h.kind == Hand::BrkSeq;
        head.show(h), rows.show(h);
        side = h.kind == Hand::Kick && z.side ? juce::roundToInt((float) z.w * 0.27f / 4.0f) * 4 : 0;
        sheet.eqBeside = side > 0;
        if (! steps) sheet.show(h);
        seq.setVisible(steps), sheet.setVisible(! steps);
        const bool open = h.group.isNotEmpty() && z.small;    // (a small window: a group has the rows' height too)
        rows.setVisible(! open);
        const int a = SheetHead::wantedHeight(z.windowH), b = open ? -2 : ChoiceRows::wantedHeight(z.windowH, z.small);
        const int s = steps ? SeqSheet::wantedHeight(z.windowH, z.small) : SheetView::wantedHeight(z.windowH, z.small, z.side && h.kind == Hand::Kick) + (open ? 44 : 0);
        head.setBounds(0, 0, z.w, a);
        rows.setBounds(0, a + 40, z.w, juce::jmax(0, b));
        (steps ? (juce::Component&) seq : sheet).setBounds(0, a + 42 + b, z.w - (side > 0 ? side + 8 : 0), s);
        return a + 42 + b + s;
    }
};

void show(Rig& r, Stack& s, const Hand& h, const Size& z, float zoom = 1.0f)
{
    int H = 0;
    msg([&] { r.go.h = h; H = s.put(h, z); });
    r.show(s, z.w, H, zoom);
}

void pictures(Rig& r, Stack& s)
{
    for (auto& z : SIZES) {
        for (auto [name, h] : { std::pair<const char*, Hand> { "kick", { Hand::Kick } }, { "kick_drive", hand(Hand::Kick, 0, "DRIVE") }, { "kick_eq", hand(Hand::Kick, 0, "EQ") }, { "snare", { Hand::Drum, 1 } },
                                { "hat", { Hand::Drum, 2 } }, { "clap", { Hand::Drum, 3 } }, { "break", { Hand::Break } }, { "out", { Hand::Out } }, { "brkseq", { Hand::BrkSeq, 0 } } }) {
            show(r, s, h, z);
            r.run(z.name == SIZES[0].name ? 120.0 : 50.0);
            r.png(juce::String(name) + "_" + z.name);
        }
    }
    for (const int k : { 2, 5 }) { r.skin(k); show(r, s, hand(Hand::Kick), SIZES[1], 1.5f); r.run(120.0); r.png("kick_1200_x15_skin" + juce::String(k)); }
    r.skin(0);
}

// ---- nothing is lost ----
std::set<uint64_t> placed()
{
    std::set<uint64_t> in;
    auto put = [&](const Set& s) { if (s.kind != Set::None && s.kind != Set::Door && s.k < 4) in.insert(XModel::knobKey(s.a, s.k)); };
    for (auto& w : ALL) {
        auto gs = groups(w.h.kind, w.h.n);
        gs.push_back({});
        for (auto& g : gs) {
            const auto* t = table(w.h.kind, w.h.n, g);
            check(t != nullptr && ! t->empty(), juce::String(w.name) + "'s table " + g);
            if (t != nullptr) for (auto& q : *t) { put(q.head); for (auto& s : q.lines) put(s); }
        }
        for (auto& s : rowSets(w.h.kind, w.h.n)) put(s);
    }
    return in;
}
void nothingLost(Rig& r)
{
    const auto in = placed();
    std::map<uint64_t, juce::String> out;
    for (auto& l : leftOut()) {
        check(juce::String(l.why).length() > 5, at(l.a, l.k) + " left out without a reason");
        for (int k = 0; k < 4; ++k) if (l.k < 0 || l.k == k) out[XModel::knobKey(l.a, k)] = l.why;
    }
    std::vector<Ad> all;
    for (int p = 0; p < 128; ++p) all.push_back(ad(1, p));
    for (const int p : { 89, 90, 92 }) for (int b = 1; b < 6; ++b) all.push_back(ad(1, p, 0, b));
    for (const int p : { 13, 14 }) for (int b = 1; b < 4; ++b) all.push_back(ad(1, p, 0, b));
    for (int v = 1; v < 4; ++v) for (int p = 0; p < 24; ++p) all.push_back(ad(2, p, v));
    for (int a = 0; a < 16; ++a) for (int b = 0; b < 10; ++b) for (int cc = 0; cc < (a == 2 && b < 4 ? 4 : 1); ++cc) all.push_back(ad(3, a, b, cc));   // (an effect has four pages at the most)
    for (int a = 0; a < 8; ++a) all.push_back(ad(4, a));
    int seen = 0;
    juce::StringArray lost;
    std::set<uint64_t> met;
    r.p.silent(false, [&](Core& q) {
        std::vector<lb_xknob_t> v(all.size() * 4);
        auto look = [&](const juce::String& when) {
            q.xRead(all.data(), (int) all.size(), v.data());
            for (size_t i = 0; i < all.size(); ++i)
                for (int k = 0; k < 4; ++k) {
                    const auto key = XModel::knobKey(all[i], k);
                    if (v[i * 4 + (size_t) k].name[0] == 0 || ! met.insert(key).second) continue;
                    ++seen;
                    if (in.count(key) == 0 && out.count(key) == 0) lost.add(at(all[i], k) + " " + juce::String(v[i * 4 + (size_t) k].name) + when);
                }
        };
        look({});
        // what comes and goes: TAIL's by its MODE, an effect's in its slot
        lb_xknob_t k {};
        for (int m = 0; m < 12; ++m) { q.xTurn(ad(1, 76), 0, m == 0 ? -20 : 1, &k); look(juce::String(" (TAIL ") + juce::String(k.val) + ")"); }
        for (auto s : { ad(3, 2, 0), ad(1, 13) }) for (int e = 0; e < 16; ++e) { q.xTurn(s, 4, 1, &k); look(" (effect " + juce::String(e) + ")"); }
    });
    check(lost.isEmpty(), juce::String(lost.size()) + " knobs of the core are nowhere: " + lost.joinIntoString(", "));
    check(seen > 380, "the core was asked for its knobs: " + juce::String(seen));
    // the names behind the numbers the tables are written with
    r.p.silent(false, [&](Core& q) {
        lb_view_t v {};
        q.view(1, &v);
        for (auto [i, n] : { std::pair<int, const char*> { 13, "DST" }, { 15, "DRV" }, { 27, "XSB" }, { 38, "HRM" }, { 39, "SCR" }, { 42, "WRK" } }) same(v.fname[i], n, "the black keys' function " + juce::String(i));
    });
    // the parts the core lists: each knob it names is on a sheet, or MORE has it
    std::vector<Set> more[4];
    XModel::View v(r.x, nullptr);
    msg([&] { v.show({}, XModel::P::PcParts * 15u); });
    check(r.until(6000.0, [&] { for (auto& p : r.x.parts) if (p.empty()) return false; return true; }), "the core's parts came");
    msg([&] { more[0] = extras(r.x, Hand::Kick, 0); for (int d = 1; d < 4; ++d) more[d] = extras(r.x, Hand::Drum, d); });
    for (auto& m : more) for (auto& s : m) check(r.p.ownEdition(), at(s.a, s.k) + " is only in MORE");
    msg([&] { v.hide(); });
}

// .. and each a click or two away, whatever the height: from its sheet, by the names that open
void reached(Rig& r, SheetView& v)
{
    std::map<juce::String, std::set<uint64_t>> open;   // (what a group shows)
    int clicks = 0;
    for (const int height : { 84, 150 })
        for (auto& w : ALL) {
            open.clear();
            msg([&] { v.setSize(740, height); });
            std::function<void(const juce::String&, int)> walk = [&](const juce::String& g, int deep) {
                if (deep > 3 || open.count(g) != 0) return;
                auto& here = open[g];
                std::vector<juce::String> next;
                msg([&] {
                    r.go.h = w.h, r.go.h.group = g;
                    v.show(r.go.h);
                    const auto* t = table(w.h.kind, w.h.n, g);
                    Table one;
                    if (t == nullptr) {
                        const auto up = g.contains("/") ? g.upToLastOccurrenceOf("/", false, false) : juce::String(), n = g.fromLastOccurrenceOf("/", false, false);
                        if (const auto* q = table(w.h.kind, w.h.n, up)) for (auto& k : *q) if (n == k.title) one = { k };
                        t = &one;
                    }
                    for (auto& q : *t) {
                        bool all = true;
                        auto look = [&](const Set& s) { if (s.kind == Set::None || s.kind == Set::Door) return; if (s.kind == Set::Button || v.find(s.a, s.k) != nullptr || r.x.state(s.a, s.k) == 3) here.insert(XModel::knobKey(s.a, s.k)); else all = false; };
                        look(q.head);
                        for (auto& s : q.lines) look(s);
                        r.go.opened = {};
                        if (auto* n = dynamic_cast<Touch*>(v.title(q.title))) n->pressed(), ++clicks;
                        if (r.go.opened.isNotEmpty()) next.push_back(r.go.opened);
                        else check(all, juce::String(w.name) + " " + g + ": " + q.title + " hides settings and doesn't open at " + juce::String(height));
                    }
                });
                for (auto& n : next) walk(n, deep + 1);
            };
            walk({}, 0);
            std::set<uint64_t> got;
            for (auto& [g, s] : open) got.insert(s.begin(), s.end());
            auto gs = groups(w.h.kind, w.h.n);
            gs.push_back({});
            for (auto& g : gs) for (auto& q : *table(w.h.kind, w.h.n, g)) for (auto& s : q.lines) if (s.kind != Set::Door) check(got.count(XModel::knobKey(s.a, s.k)) != 0, juce::String(w.name) + ": " + at(s.a, s.k) + " is reached by no click at " + juce::String(height));
        }
    check(clicks > 100, "the names were clicked");
    // ESC: a step back each
    msg([&] { v.show(hand(Hand::Kick, 0, "EQ/PRE EQ")); r.go.opened = "-"; v.keyPressed(juce::KeyPress(juce::KeyPress::escapeKey)); });
    same(r.go.opened, "EQ", "ESC in PRE EQ");
    msg([&] { v.show(hand(Hand::Kick, 0, "EQ")); v.keyPressed(juce::KeyPress(juce::KeyPress::escapeKey)); });
    same(r.go.opened, "", "ESC in EQ");
}

// ---- everything turned ----
juce::StringArray values(Rig& r)
{
    std::vector<Ad> all;
    for (int p = 64; p < 113; ++p) if (p != 67 && p != 89 && p != 90 && p != 92) all.push_back(ad(1, p));
    for (const int p : { 89, 90, 92 }) for (int b = 1; b < 5; ++b) all.push_back(ad(1, p, 0, b));
    for (int v = 1; v < 4; ++v) for (int p = 2; p < 14; ++p) all.push_back(ad(2, p, v));
    for (int a = 0; a < 14; ++a) if (a != 9) for (int b = 0; b < 8; ++b) for (int cc = 0; cc < (a == 2 && b < 4 ? 4 : 1); ++cc) all.push_back(ad(3, a, b, cc));
    for (auto s : { ad(3, 2, 0), ad(3, 2, 1), ad(3, 2, 2), ad(3, 2, 3), ad(3, 2, 6), ad(1, 13), ad(1, 14) }) { s.kind |= 0x80; all.push_back(s); }
    all.push_back(ad(4, 0)), all.push_back(ad(4, 1));
    juce::StringArray t;
    r.p.silent(false, [&](Core& q) {
        std::vector<lb_xknob_t> v(all.size() * 4);
        q.xRead(all.data(), (int) all.size(), v.data());
        // (SOLO is what is listened to now, no setting: the firmware neither keeps nor undoes it)
        for (size_t i = 0; i < all.size(); ++i) for (int k = 0; k < 4; ++k) if (all[i].a != 79 || k != 3) t.add(at(all[i], k) + " " + juce::String(v[i * 4 + (size_t) k].name) + " = " + juce::String(v[i * 4 + (size_t) k].val));
    });
    return t;
}
void back(Rig& r, const juce::StringArray& was, const juce::String& what)
{
    r.run(700.0);                        // (the last hand's step over)
    for (int i = 0; i < 400; ++i) {
        bool more = false;
        uint32_t n = 0;
        msg([&] { more = r.x.hist.undo; n = r.x.hist.serial; if (more) r.p.history(LoafBreakerProcessor::HistUndo); });
        if (! more) break;
        r.until(1000.0, [&] { return r.x.hist.serial != n; });
    }
    r.run(100.0);
    const auto now = values(r);
    juce::StringArray d;
    for (int i = 0; i < was.size(); ++i) if (was[i] != now[i]) d.add(was[i] + " -> " + now[i].fromLastOccurrenceOf("= ", false, false));
    check(d.isEmpty(), what + ": UNDO of all of it leaves " + juce::String(d.size()) + " changed: " + d.joinIntoString("; ").substring(0, 600));
}
void turned(Rig& r, SheetView& v)
{
    XModel::View hist(r.x, nullptr);
    msg([&] { hist.show({}, XModel::P::PcHist); });
    std::set<uint64_t> done;
    int n = 0, deaf = 0;
    const auto was = values(r);
    for (auto& w : ALL) {
        auto gs = groups(w.h.kind, w.h.n);
        gs.insert(gs.begin(), juce::String());
        for (auto& g : gs) {
            auto h = w.h;
            h.group = g;
            msg([&] { r.go.h = h; v.show(h); });
            r.show(v, 1140, 260);
            r.run(40.0);
            std::vector<Set> todo;
            for (auto& q : *table(h.kind, h.n, g)) { todo.push_back(q.head); todo.insert(todo.end(), q.lines.begin(), q.lines.end()); }
            for (auto& s : todo) {
                if (s.kind == Set::None || s.kind == Set::Door || s.kind == Set::Button || s.k > 3 || done.count(XModel::knobKey(s.a, s.k)) != 0) continue;
                Control* k = nullptr;
                int st = 0;
                juce::String a, b;
                msg([&] { k = v.find(s.a, s.k); st = r.x.state(s.a, s.k); a = r.x.val(s.a, s.k); });
                if (k == nullptr || st >= 2) { if (st >= 2) ++deaf; continue; }
                done.insert(XModel::knobKey(s.a, s.k));
                const Pt p((float) k->getWidth() * 0.5f, (float) k->getHeight() * 0.5f);
                bool moved = false;
                for (const float by : { 34.0f, -60.0f, 160.0f }) {
                    r.pull(*k, p, { by, 0.0f }, 0, 2);
                    if ((moved = r.until(140.0, [&] { b = r.x.val(s.a, s.k); return a != b; }))) break;
                }
                check(moved, juce::String(w.name) + " " + g + ": " + at(s.a, s.k) + " didn't turn from " + a);
                ++n;
            }
        }
        if (w.h.kind != Hand::Drum || w.h.n == 3) back(r, was, w.name);   // (the three drums in one go)
    }
    check(n > 170, "settings turned by the mouse: " + juce::String(n) + " (" + juce::String(deaf) + " can't now)");
    msg([&] { hist.hide(); });
}

// ---- an effect: put in from the list, carried to another place with its settings ----
void effects(Rig& r, SheetView& v)
{
    const auto s1 = ad(3, 2, 0), s3 = ad(3, 2, 2), k1 = ad(0x83, 2, 0), k3 = ad(0x83, 2, 2);
    msg([&] { r.go.h = hand(Hand::Out); v.show(r.go.h); });
    r.show(v, 1140, 260);
    r.run(80.0);
    auto tile = [&](int i) { juce::Component* t = nullptr; int n = 0; msg([&] { for (auto* c : v.getChildren()) if (c->getName() == "tile" && n++ == i) t = c; }); return t; };
    r.click(*tile(0));
    check(r.until(1500.0, [&] { return Menu::now() != nullptr && Menu::now()->size() >= 14; }), "an empty place's list");
    r.type("COM");
    r.key(juce::KeyPress(juce::KeyPress::returnKey));
    check(r.until(1500.0, [&] { return r.x.val(k1, 0) == "COMP" && r.x.name(s1, 0).isNotEmpty(); }), "COMP picked in the first place: " + r.x.val(k1, 0));
    r.run(60.0);
    Control* q = nullptr;
    msg([&] { q = v.find(s1, 0); });
    check(q != nullptr, "its first setting is there");
    if (q == nullptr) return;
    r.pull(*q, { 20.0f, 8.0f }, { 40.0f, 0.0f });
    r.run(100.0);
    juce::String was;
    msg([&] { was = r.x.val(s1, 0); });
    r.png("out_comp");
    auto* t = v.title("1");
    msg([&] { r.go.said.clear(); });
    r.down(*t, { 30.0f, 8.0f });
    r.drag(*tile(2), { 30.0f, 20.0f }, 12);
    r.up();
    check(r.until(4000.0, [&] { return r.x.val(k3, 0) == "COMP" && r.x.val(k1, 0) == "EMPTY" && r.x.val(s3, 0) == was; }), "COMP carried to the third: " + r.x.val(k1, 0) + ", " + r.x.val(k3, 0) + " " + r.x.val(s3, 0) + " for " + was);
}

// ---- what is said of each setting: a sentence of its own, not its page's; a column's name stays its name (29 Dec 2026) ----
void said(Rig& r, SheetView& v)
{
    const auto in = placed();
    std::set<juce::String> none;
    int n = 0;
    auto all = [&](bool slots) {
        for (const auto key : in) {
            const Ad a { (uint8_t) (key >> 32), (uint8_t) (key >> 24), (uint8_t) (key >> 16), (uint8_t) (key >> 8) };
            const int k = (int) (key & 0xFF);
            if (k > 3) continue;
            const bool slot = (a.kind == 1 && (a.a == 13 || a.a == 14)) || (a.kind == 3 && a.a == 2 && a.b < 4);
            if (slot != slots) continue;
            juce::String nm, s, e;
            int st = 0;
            msg([&] { st = r.x.state(a, k); nm = r.x.name(a, k); if (slot) { auto q = a; q.kind |= 0x80, q.c = 0; e = r.x.val(q, 0); } s = settingSays(a, k, nm, e); });
            if (nm.isEmpty() || (slot && (st == 3 || (a.c == 3 && e != "COMP")))) continue;       // (that effect has none there: the sheet hides it)
            ++n;
            if (s.length() < 10 || s == r.x.sentence(a) || width(s, 14.0f, Medium) > 820.0f) none.insert(at(a, k) + " " + e + " " + nm);
        }
    };
    std::vector<Ad> ads;
    for (const auto key : in) ads.push_back({ (uint8_t) (key >> 32), (uint8_t) (key >> 24), (uint8_t) (key >> 16), (uint8_t) (key >> 8) });
    XModel::View w(r.x, nullptr);
    const auto o1 = ad(3, 2, 0), k1 = ad(0x83, 2, 0);
    ads.push_back(k1);
    msg([&] { w.show(ads, 0); });
    r.run(200.0);
    check(r.until(6000.0, [&] { return r.x.effects(o1) != nullptr; }), "the effects are listed");
    all(false);
    const int before = n;
    std::set<juce::String> met;
    for (int e = 1; e < 16; ++e) {
        msg([&] { r.x.setEffect(o1, e); });
        r.run(120.0);
        juce::String nm;
        msg([&] { nm = r.x.val(k1, 0); });
        if (nm == "EMPTY" || ! met.insert(nm).second) continue;
        all(true);
        // its columns by what is in them: COMP's are its bands', another's MORE and MOVES, and no setting stands there twice
        msg([&] { r.go.h = hand(Hand::Out, 0, "FX 1"); v.show(r.go.h); });
        r.show(v, 1140, 260);
        r.run(120.0);
        juce::StringArray t, twice;
        msg([&] {
            for (auto* c : v.getChildren()) if (c->getName() == "title" && c->isVisible() && c->getY() > 0) t.add(dynamic_cast<Touch*>(c)->help.name);
            for (int k = 0; k < 4; ++k) if (auto* q = v.find(ad(3, 2, 0, 3), k); q != nullptr && q->isVisible() && nm != "COMP") twice.add(r.x.name(ad(3, 2, 0, 3), k));
        });
        const bool comp = nm == "COMP";
        check(t.contains("LOW BAND") == comp && t.contains("MID BAND") == comp && t.contains("HIGH BAND") == comp && t.contains("MOVES") != comp && twice.isEmpty(), nm + "'s columns: " + t.joinIntoString(", ") + "; there twice: " + twice.joinIntoString(", "));
        if (nm != "COMP") { if (nm == "DRIVE") r.png("out_drive_open"); continue; }
        r.png("out_comp_bands");
    }
    msg([&] { r.x.setEffect(o1, 0); });
    check(before > 170 && met.size() >= 13, "settings read: " + juce::String(before) + ", then those of " + juce::String((int) met.size()) + " effects, " + juce::String(n - before));
    juce::StringArray lost;
    for (auto& s : none) lost.add(s);
    check(lost.isEmpty(), juce::String(lost.size()) + " settings without a sentence of their own: " + lost.joinIntoString("; "));

    // two settings of one name and one value: both there (the TAIL's DRIVE and the PUNCH's, OFF on a new kick)
    msg([&] { r.go.h = hand(Hand::Kick, 0, "DRIVE"); v.show(r.go.h); });
    r.show(v, 1140, 260);
    r.run(150.0);
    msg([&] {
        const auto a = ad(1, 76), b = ad(1, 69);
        r.x.setText(a, 2, "OFF"), r.x.setText(b, 3, "OFF");
    });
    r.run(150.0);
    msg([&] {
        auto *p = v.find(ad(1, 76), 2), *q = v.find(ad(1, 69), 3);
        check(r.x.val(ad(1, 76), 2) == r.x.val(ad(1, 69), 3) && p != nullptr && p->isVisible() && q != nullptr && q->isVisible(), "DRIVE, TO THE TAIL and TO THE PUNCH, both " + r.x.val(ad(1, 76), 2) + ": both in sight");
    });

    // a setting that isn't heard, pointed at: the help line says why, its column keeps its name
    msg([&] { w.hide(); r.go.h = hand(Hand::Kick, 0, "TAIL"); v.show(r.go.h); });
    r.show(v, 1140, 260);
    r.run(150.0);
    int deaf = 0;
    for (const auto key : in) {
        const Ad a { (uint8_t) (key >> 32), (uint8_t) (key >> 24), (uint8_t) (key >> 16), (uint8_t) (key >> 8) };
        Control* k = nullptr;
        msg([&] { k = v.find(a, (int) (key & 0xFF)); if (k != nullptr && (! k->isShowing() || k->v->state() != 1)) k = nullptr; });
        if (k == nullptr) continue;
        auto titles = [&] { juce::String s; msg([&] { for (auto* c : v.getChildren()) if (c->getName() == "title" && c->isVisible()) { const auto im = c->createComponentSnapshot(c->getLocalBounds()); juce::int64 q = 0;
                                for (int y = 0; y < im.getHeight(); ++y) for (int x = 0; x < im.getWidth(); ++x) q = q * 31 + im.getPixelAt(x, y).getARGB(); s << q << " "; } }); return s; };
        r.move(v, { 1.0f, 255.0f });
        r.run(30.0);
        const auto was = titles();
        r.move(*k, { (float) k->getWidth() * 0.5f, (float) k->getHeight() * 0.5f });
        r.run(40.0);
        check(titles() == was, at(a, (int) (key & 0xFF)) + " pointed at changes a column's name");
        juce::String why, line;
        msg([&] { why = k->v->why(); line = k->helpNow().why; });
        check(why.isNotEmpty() && line == why, at(a, (int) (key & 0xFF)) + " isn't heard, and the help line says \"" + line + "\"");
        if (deaf == 0) {                 // .. and says it with the help switched off
            bool helped = false;
            msg([&] { helped = HelpLine::isOn(); r.help.on(false); });
            r.run(60.0);
            int inks = 0;
            msg([&] { const auto im = r.help.createComponentSnapshot(r.help.getLocalBounds()); std::set<juce::uint32> cs; for (int y = 0; y < im.getHeight(); ++y) for (int x = 0; x < im.getWidth(); ++x) cs.insert(im.getPixelAt(x, y).getARGB()); inks = (int) cs.size(); r.help.on(helped); });
            check(inks > 4, "the help off: why it isn't heard is still said (" + juce::String(inks) + " colours in its line)");
        }
        if (++deaf >= 6) break;
    }
    check(deaf > 0, "settings not heard were pointed at");
}

// ---- what stands in the window is what the core has, whatever moved it (29 Dec 2026): value, gauge, heard or not and why, and each control's own picture up to date ----
void asTheCore(Rig& r, SheetView& v)
{
    const auto in = placed();
    std::vector<Ad> ads;
    for (const auto key : in) { const Ad a { (uint8_t) (key >> 32), (uint8_t) (key >> 24), (uint8_t) (key >> 16), (uint8_t) (key >> 8) }; if (ads.empty() || XModel::adKey(ads.back()) != XModel::adKey(a)) ads.push_back(a); }
    XModel::View w(r.x, nullptr), hist(r.x, nullptr);
    msg([&] { w.show(ads, 0); hist.show({}, XModel::P::PcHist); });
    r.run(400.0);
    int n = 0;
    auto look = [&](const juce::String& when) {
        std::vector<lb_xknob_t> k(ads.size() * 4);
        std::vector<lb_xsay_t> y(ads.size());
        juce::StringArray d;
        r.p.silent(false, [&](Core& q) { q.xRead(ads.data(), (int) ads.size(), k.data()); q.xSay(ads.data(), (int) ads.size(), y.data()); });
        msg([&] {
            for (size_t i = 0; i < ads.size(); ++i)
                for (int j = 0; j < 4; ++j) {
                    const auto& c = k[i * 4 + (size_t) j];
                    if (in.count(XModel::knobKey(ads[i], j)) == 0 || c.name[0] == 0) continue;
                    ++n;
                    const auto t = r.x.val(ads[i], j), wy = r.x.why(ads[i], j);
                    const auto core = juce::String::fromUTF8(c.val);
                    if (t != core) d.add(at(ads[i], j) + " " + c.name + " says " + t + ", the core " + core);
                    else if (c.norm >= 0.0f && std::abs(r.x.norm(ads[i], j) - c.norm) > 0.002f) d.add(at(ads[i], j) + " " + c.name + " stands at " + juce::String(r.x.norm(ads[i], j)) + ", the core " + juce::String(c.norm));
                    else if (r.x.state(ads[i], j) != y[i].st[j] || (y[i].st[j] && wy != juce::String::fromUTF8(y[i].why[j]))) d.add(at(ads[i], j) + " " + c.name + " is " + juce::String(r.x.state(ads[i], j)) + " \"" + wy + "\", the core " + juce::String(y[i].st[j]) + " \"" + juce::String::fromUTF8(y[i].why[j]) + "\"");
                    if (auto* q = v.find(ads[i], j); q != nullptr && q->isShowing() && q->refresh()) d.add(at(ads[i], j) + " " + c.name + " wasn't painted again");
                }
        });
        check(d.isEmpty(), when + ": " + juce::String(d.size()) + " not as the core has it: " + d.joinIntoString("; ").substring(0, 700));
    };
    auto sheet = [&](Hand h) { msg([&] { r.go.h = h; v.show(h); }); r.show(v, 1140, 260); r.run(250.0); };
    const auto DRV = ad(1, 80), TL = ad(1, 77), SUB = ad(1, 71), DUCK = ad(3, 5, 3);
    sheet(hand(Hand::Kick));
    look("as it opens");
    auto hands = [&](Ad a, int k, const char* typed) {
        Control* q = nullptr;
        msg([&] { q = v.find(a, k); });
        check(q != nullptr, at(a, k) + " is on the sheet");
        if (q == nullptr) return;
        const Pt p((float) q->getWidth() * 0.5f, (float) q->getHeight() * 0.5f);
        r.pull(*q, p, { 40.0f, 0.0f }, 0, 6);
        r.run(250.0), look(at(a, k) + " turned");
        msg([&] { r.x.begin(a, k); r.x.setText(a, k, typed); r.x.end(a, k); });
        r.run(250.0), look(at(a, k) + ", " + typed + " typed");
        r.twice(*q, { (float) q->getWidth() * 0.5f, 6.0f });
        msg([&] { if (q->isTyping()) q->keyPressed(juce::KeyPress(juce::KeyPress::escapeKey)); });
        r.run(250.0), look(at(a, k) + " clicked twice");
    };
    hands(DRV, 0, "40"), hands(SUB, 2, "300 MS");
    r.undo(), r.run(250.0), look("UNDO");
    // the DAW's hand, its curve, while it plays; then another kick, another pattern
    msg([&] { press(r.p, LB_PLAY); });
    auto* daw = [&] { juce::AudioProcessorParameter* f = nullptr; for (auto* q : r.p.getParameters()) if (q->getName(40) == "KICK LEVEL") f = q; return f; }();
    check(daw != nullptr, "the DAW's KICK LEVEL");
    sheet(hand(Hand::Out));
    for (int i = 0; daw != nullptr && i < 12; ++i) { msg([&] { daw->beginChangeGesture(); daw->setValueNotifyingHost(0.9f - 0.06f * (float) i); daw->endChangeGesture(); }); r.run(30.0); }
    r.run(300.0), look("the DAW moved KICK LEVEL");
    msg([&] { r.x.begin(DUCK, 0); r.x.step(DUCK, 0, 6); r.x.end(DUCK, 0); });
    r.run(300.0), look("DUCK on");
    sheet(hand(Hand::Kick));
    juce::MemoryBlock project;
    msg([&] { r.p.getStateInformation(project); r.p.step(5, 1, 0, 0, 0); });
    r.run(4500.0), look("another pattern, while it plays");
    msg([&] { r.x.step(ad(1, 64), 0, 5); r.x.step(TL, 0, 3); });
    r.run(400.0), look("a whole kick picked");
    msg([&] { r.p.setStateInformation(project.getData(), (int) project.getSize()); });
    r.run(1500.0), look("the project opened again");
    msg([&] { press(r.p, LB_PLAY); });
    r.run(300.0);
    sheet(hand(Hand::Drum, 1)), look("the snare's sheet");
    msg([&] { r.x.set(ad(2, 11, 1), 0, 8); });
    r.run(400.0), look("a snare picked");
    r.undo(), r.run(300.0), look("UNDO of the snare");
    check(n > 3000, "settings compared: " + juce::String(n));
    msg([&] { w.hide(); hist.hide(); });
}

// ---- a mix copied, everything of it moved, pasted: as it was, in one step ----
void mixCopied(Rig& r)
{
    std::unique_ptr<SheetHead> p;
    msg([&] { p = std::make_unique<SheetHead>(r.c); r.go.h = hand(Hand::Out); p->show(r.go.h); });
    r.show(*p, 932, 28);
    r.run(400.0);
    msg([&] { r.x.step(ad(3, 2, 2), 1, 1); r.x.step(ad(3, 2, 2), 2, 1); });   // (off the start values, which stand between two texts)
    r.run(600.0);
    const auto was = values(r);
    r.click(*p->part("copy"));
    msg([&] { r.x.setEffect(ad(3, 2, 2), 0); r.x.step(ad(3, 5, 2), 0, 5); r.x.step(ad(3, 5, 6), 0, 3); });
    check(r.until(1000.0, [&] { return r.x.val(ad(0x83, 2, 2), 0) == "EMPTY"; }), "the third place emptied");
    r.run(600.0);
    check(values(r) != was, "the mix moved");
    r.click(*p->part("paste"));
    bool ok = false;
    for (int i = 0; i < 12 && ! ok; ++i) { r.run(120.0); ok = values(r) == was; }
    const auto now = values(r);
    juce::StringArray d;
    for (int i = 0; i < was.size(); ++i) if (was[i] != now[i]) d.add(was[i] + " -> " + now[i].fromLastOccurrenceOf("= ", false, false));
    check(ok, "the mix pasted is the one copied: " + d.joinIntoString("; ").substring(0, 400));
    r.run(700.0);
    XModel::View hist(r.x, nullptr);
    msg([&] { hist.show({}, XModel::P::PcHist); });
    r.run(80.0);
    same(r.x.hist.undoWhat, "PASTE THE MIX", "the step's name");
    msg([&] { r.p.history(LoafBreakerProcessor::HistUndo); });
    check(r.until(1000.0, [&] { return r.x.val(ad(0x83, 2, 2), 0) == "EMPTY"; }), "one UNDO: as before PASTE");
    msg([&] { hist.hide(); p.reset(); });
}

// ---- the rows ----
void rowsAll(Rig& r)
{
    std::unique_ptr<ChoiceRows> p;
    msg([&] { p = std::make_unique<ChoiceRows>(r.c); p->show(hand(Hand::Kick)); });
    r.show(*p, 932, 46);
    r.run(120.0);
    auto val = [&](Ad a, int k) { juce::String s; msg([&] { s = r.x.val(a, k); }); return s; };
    const auto M = ad(1, 65);
    for (const int k : { 0, 1 }) {
        auto* q = dynamic_cast<Choice*>(p->find(M, k));
        check(q != nullptr, "BASE and DIRT are there");
        if (q == nullptr) return;
        juce::String want;
        juce::Rectangle<int> z;
        msg([&] { want = (*q->v->list())[3]; z = q->cell(3); });
        r.click(*q, z.getCentre().toFloat());
        check(r.until(600.0, [&] { return r.x.val(M, k) == want; }), "a click on " + want + ": " + val(M, k));
    }
    const auto d0 = val(M, 3);
    r.click(*p->part("dice"));
    check(r.until(600.0, [&] { return r.x.val(M, 3) != d0; }), "DICE throws: " + val(M, 3));
    r.click(*p->part("back"));
    check(r.until(600.0, [&] { return r.x.val(M, 3) == d0; }), "one back: " + val(M, 3));
    r.pull(*p->part("tilt"), { 60.0f, 10.0f }, { 20.0f, 0.0f });
    check(r.until(600.0, [&] { return r.x.val(M, 2).contains("RAW"); }), "pulled to RAW: " + val(M, 2));
    // the break's: BRK SEQ from the row, from ALL
    msg([&] { p->show(hand(Hand::Break)); });
    r.run(150.0);
    auto* q = dynamic_cast<Choice*>(p->part("brk seq"));
    juce::StringArray n;
    msg([&] { seqPlaces(r.c, n); });
    check(n.size() >= 57 && n[0] == "THE BREAK" && n[1] == "AMEN" && n[27] == "AMEN CUT" && n[41] == "BP1" && n[56] == "BP16" && n[57] == "B1", "BRK SEQ's names: " + n.joinIntoString(","));
    juce::Rectangle<int> z;
    msg([&] { z = q->cell(1); });
    r.click(*q, z.getCentre().toFloat());
    check(r.until(600.0, [&] { return r.x.bseq.at == 1; }), "AMEN, from the row: " + juce::String(r.x.bseq.at));
    r.click(*p->part("all"));
    check(r.until(600.0, [&] { return Menu::now() != nullptr && Menu::now()->size() >= n.size(); }), "ALL has them all");
    msg([&] { Menu::shut(); });
    msg([&] { seqTo(r.c, 0); });
    check(r.until(600.0, [&] { return r.x.bseq.at == 0; }), "THE BREAK again");
    msg([&] { p.reset(); });
}

// ---- BRK SEQ's steps ----
void steps(Rig& r)
{
    std::unique_ptr<SeqSheet> p;
    msg([&] { p = std::make_unique<SeqSheet>(r.c); seqTo(r.c, 3); });
    r.show(*p, 932, 150);
    check(r.until(600.0, [&] { return r.x.bseq.at == 3; }), "JUNGLE in hand");
    juce::Rectangle<int> z;
    int had = 0;
    msg([&] { z = p->step(1, 1); had = r.x.bseq.st[1][1]; r.go.said.clear(); });
    r.click(*p, z.getCentre().toFloat());
    check(r.until(900.0, [&] { return r.x.bseq.cur == 0 && (r.x.bseq.st[1][1] != 0) != (had != 0) && r.go.said.size() > 0; }), "a step on a ready one makes it BP1: " + juce::String(r.x.bseq.name) + " " + r.go.said.joinIntoString("/"));
    check(r.go.said.joinIntoString("/").contains("BP1"), "and says so: " + r.go.said.joinIntoString("/"));
    check(p->inHand() == 1, "the snare's row in hand");
    for (auto [k, f] : { std::pair<int, std::function<int()>> { 0, [&] { return r.x.bseq.n[1]; } }, { 1, [&] { return r.x.bseq.hits[1]; } }, { 3, [&] { return r.x.bseq.rate[1]; } },
                         { 4, [&] { return juce::String(r.x.bseq.mix[0][1]).getIntValue(); } }, { 5, [&] { return juce::String(r.x.bseq.mix[1][1]) == "BREAK" ? 1 : 0; } }, { 7, [&] { return r.x.bseq.link; } } }) {
        int a = 0;
        msg([&] { a = f(); });
        bool ok = false;
        for (const float by : { 50.0f, -90.0f }) { r.pull(*p->knobOf(k), { 60.0f, 10.0f }, { by, 0.0f }, 0, 3); if ((ok = r.until(300.0, [&] { return f() != a; }))) break; }
        check(ok, "BRK SEQ's knob " + juce::String(k) + " turns");
    }
    juce::String before, after;
    auto rowOf = [&] { juce::String s; for (int i = 0; i < r.x.bseq.n[1]; ++i) s << (r.x.bseq.st[1][i] != 0 ? "x" : "."); return s; };
    r.run(300.0);
    msg([&] { before = rowOf(); });
    msg([&] { z = dynamic_cast<Stepper*>(p->rotate())->side(true); });
    r.click(*p->rotate(), z.getCentre().toFloat());
    r.run(200.0);
    msg([&] { after = rowOf(); });
    if (before.containsChar('x') && before.containsChar('.')) same(after, before.substring(before.length() - 1) + before.dropLastCharacters(1), "ROTATE, a step later");
    r.png("brkseq_bp1");
    msg([&] { p.reset(); });
}

// ---- the line over the picture ----
void headLine(Rig& r)
{
    std::unique_ptr<SheetHead> p;
    msg([&] { p = std::make_unique<SheetHead>(r.c); r.go.h = hand(Hand::Kick); p->show(r.go.h); });
    r.show(*p, 1276, 34);
    r.run(900.0);
    const auto END = ad(1, 77);
    juce::String was, now;
    msg([&] { was = r.x.val(END, 0); r.x.whenListed(END, 0, [&] { r.x.begin(END, 0); r.x.step(END, 0, 4); r.x.end(END, 0); }); });
    check(r.until(1500.0, [&] { now = r.x.val(END, 0); return now != was && p->last().isNotEmpty(); }), "what was changed last is said");
    r.run(80.0);
    msg([&] { now = r.x.val(END, 0); });
    same(p->last(), "END WAS " + was + ", NOW " + now, "what was changed last");
    r.png("head_1600");
    // BEFORE: heard as it was, the project as it is
    const auto v = values(r);
    r.click(*p->part("before"));
    check(p->isBefore(), "BEFORE");
    r.run(300.0);
    check(values(r) == v, "BEFORE moves nothing");
    r.click(*p->part("after"));
    check(! p->isBefore(), "AFTER");
    // its name
    r.twice(*p->part("name"), { 12.0f, 16.0f });
    r.type("MY KICK");
    r.key(juce::KeyPress(juce::KeyPress::returnKey));
    check(r.until(600.0, [&] { return r.p.library->nameOf(LibSound::Kick, r.x.m.kslot - 1) == "MY KICK"; }), "a name of its own: " + r.p.library->nameOf(LibSound::Kick, r.x.m.kslot - 1));
    msg([&] { r.go.said.clear(); });
    r.click(*p->part("keep"));
    check(r.until(3000.0, [&] { return r.go.said.size() > 0; }), "KEEP says it: " + r.go.said.joinIntoString("/"));
    check(! Fm1Desk::homeAt.findChildFiles(juce::File::findFiles, true, "*MY KICK*").isEmpty(), "KEEP made its file");
    msg([&] { p.reset(); });
}

// ---- at rest ----
void rest(Rig& r, Stack& s)
{
    show(r, s, hand(Hand::Kick), SIZES[1]);
    r.run(900.0);
    r.count();
    r.run(700.0);
    check(r.paints() == 0, "at rest nothing is painted: " + r.painted());
    msg([&] { r.x.step(ad(2, 11, 1), 1, 3); });   // (another sound's)
    r.count();
    r.run(300.0);
    check(r.paints() == 0, "the snare's DRIVE paints nothing of the kick's sheet: " + r.painted());
    r.count();
    msg([&] { r.x.begin(ad(1, 71), 0); r.x.step(ad(1, 71), 0, -4); r.x.end(ad(1, 71), 0); });
    r.run(300.0);
    check(r.paints("dial") >= 1 && r.paints("dial") <= 6 && r.paints("line") == 0, "SUB's LEVEL paints its own dial: " + r.painted());
}

int go(const juce::StringArray& args)
{
    const juce::File homeWas = Fm1Desk::homeAt, home = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("lbwin-sheets-" + juce::String::toHexString(juce::Random::getSystemRandom().nextInt()));
    Fm1Desk::homeAt = home;
    const auto only = args.size() > 1 ? args[1] : juce::String();
    auto part = [&](const char* n, const std::function<void()>& f) { if (only.isEmpty() || only == n) { const double t = wins::nowMs(); f(); if (only.isNotEmpty() || args.size() > 2) std::printf("%s %.1f s\n", n, (wins::nowMs() - t) * 0.001); } };
    {
        Rig r(args.isEmpty() ? juce::File() : juce::File::getCurrentWorkingDirectory().getChildFile(args[0]));
        std::unique_ptr<Stack> s;
        std::unique_ptr<SheetView> v;
        msg([&] { s = std::make_unique<Stack>(r.c); v = std::make_unique<SheetView>(r.c); });
        if (only.isNotEmpty()) show(r, *s, hand(Hand::Kick), SIZES[1]);
        part("pictures", [&] { pictures(r, *s); });
        part("lost", [&] { nothingLost(r); });
        part("reached", [&] { reached(r, *v); });
        part("turned", [&] { turned(r, *v); });
        part("rest", [&] { rest(r, *s); });
        part("effects", [&] { effects(r, *v); });
        part("mix", [&] { mixCopied(r); });
        part("head", [&] { headLine(r); });
        part("rows", [&] { rowsAll(r); });
        part("steps", [&] { steps(r); });
        part("said", [&] { said(r, *v); });
        part("core", [&] { asTheCore(r, *v); });
        msg([&] { s.reset(); v.reset(); });
    }
    Fm1Desk::homeAt = homeWas;
    home.deleteRecursively();
    return 0;
}
wins::Test t { "sheets", go };
}
