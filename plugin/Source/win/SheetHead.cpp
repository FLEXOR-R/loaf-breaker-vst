// The line over the picture (Sheets.h): what is in hand, what was changed last, BEFORE and AFTER, COPY, PASTE, KEEP
#include "Sheets.h"
#include "Shelf.h"
#include "../Library.h"

namespace win
{
static double msNow() { return juce::Time::getMillisecondCounterHiRes(); }
static const char* const DRUM[4] = { "KICK", "SNARE", "HAT", "CLAP" };

SheetHead::SheetHead(Ctx& cc) : c(cc), board(cc, *this, XModel::P::PcModel | XModel::P::PcBseq)
{
    setName("head");
    board.told = [this](const XModel::Moved& m) { if (m.has(XModel::P::PcModel) || m.has(XModel::P::PcBseq)) look(); };
    view = std::make_unique<XModel::View>(c.x, [this](const XModel::Moved& m) { if (m.settings) changes(m); });
}
SheetHead::~SheetHead()
{
    if (heardBefore) c.proc.library->leave();
    pool.removeAllJobs(true, 10000);
}
int SheetHead::memory() const { return c.x.m.kslot >= 1 && c.x.m.kslot <= 20 ? c.x.m.kslot - 1 : juce::jlimit(0, 19, h.n); }

Button& SheetHead::add(const juce::String& n, const juce::String& words, const juce::String& sentence, std::function<void()> f)
{
    auto& b = board.add<Button>(words, std::move(f));
    b.help.sentence = sentence;
    b.size = 13.0f;
    parts[n] = &b;
    return b;
}

void SheetHead::show(const Hand& to)
{
    const bool other = h.kind != to.kind || (h.kind == Hand::Drum && h.n != to.n);
    if (! other) { h = to; look(); return; }
    if (heardBefore) before(false);
    h = to;
    make();
    newSound();
    look();
}

void SheetHead::make()
{
    parts.clear();
    board.clear();
    name = std::make_unique<Name>(c, 20.0f, Semi);
    addAndMakeVisible(*name);
    parts["name"] = name.get();
    items.clear();
    const bool kick = h.kind == Hand::Kick, drum = h.kind == Hand::Drum;
    if (kick) {
        name->help.sentence = "Its name: in this project, and in the file KEEP makes.";
        name->onRename = [this](juce::String n) { c.proc.library->setName(LibSound::Kick, memory(), n); look(); };
        auto& f = board.add<Pick>(knob(c, XModel::ad(1, 79), 0), Pick::Boxed);
        f.names = { "ATTACK FROM" };
        parts["from"] = &f;
    }
    if (drum) {
        auto v = own("DRUM", { "SNARE", "HAT", "CLAP" }, [this] { return h.n - 1; }, [this](int i) {
            // (29 Dec 2026: a moment later. Another drum makes the head again, this choice with it, while it is still at work)
            juce::MessageManager::callAsync([me = juce::Component::SafePointer<SheetHead>(this), i] { if (me != nullptr) { Hand q; q.kind = Hand::Drum, q.n = i + 1; me->c.go.take(q); } });
        });
        v->says = "Which of the three is in hand.";
        auto& s = board.add<Choice>(v);
        s.labelWidth = 0;
        s.names = juce::StringArray(juce::String());
        parts["which"] = &s;
    }
    if (kick || drum) {
        const int d = kick ? 0 : h.n;
        const juce::String w(DRUM[d]);
        auto& p = board.add<Button>(Icon::play, "PLAY IT", [this, d] { c.proc.hear(d); });
        p.help.sentence = "Heard alone, once.";
        p.size = 13.0f;
        parts["play"] = &p;
        add("before", "BEFORE", "As it was when you took it in hand: only heard, nothing moves.", [this] { before(true); });
        add("after", "AFTER", "As it is now.", [this] { before(false); }).on(true);
        add("copy", "COPY " + w, "The whole " + w.toLowerCase() + ", to PASTE on another.", [this, d, w] { copySound(c, d - 1, -1); c.go.say(w + " COPIED"); });
        add("paste", "PASTE", "The one copied takes this one's place.", [this, d, w] { if (! pasteSound(c, d - 1, -1)) c.go.say("NO " + w + " IS COPIED YET", Tone::Bad); });   // (the lists' own: one clipboard for all)
        add("keep", "KEEP", "A file of it in your library, for every project.", [this, d] {
            const juce::Component::SafePointer<SheetHead> me(this);
            c.proc.library->keepFrom(d == 0 ? LibSound::Kick : LibSound::Drum, juce::jmax(0, d - 1), -1, {}, [me](bool ok, const juce::String& s) {
                if (me == nullptr) return;
                me->c.go.say(s.isNotEmpty() ? s : juce::String(ok ? "KEPT IN YOUR LIBRARY" : "IT WASN'T KEPT"), ok ? Tone::Good : Tone::Bad);
                if (ok) me->remember();
            });
        });
    } else if (h.kind == Hand::Break) {
        auto& f = board.add<Pick>(knob(c, XModel::ad(3, 3, 1), 1), Pick::Boxed);
        f.names = { "CHANGE" };
        parts["from"] = &f;
        auto& p = board.add<Button>(Icon::play, "PLAY IT", [this] { LibSound s; s.kind = LibSound::Break, s.sub = c.proc.breakNow(); if (s.sub >= 0) c.proc.library->listen(s); });
        p.help.sentence = "This break: in the loop while it plays, alone when it is stopped.";
        p.size = 13.0f;
        parts["play"] = &p;
        add("list", "TO PLAYLIST", "It joins this project's own list of breaks, at the end.", [this] {
            const auto all = c.proc.breaks();
            const int i = c.proc.breakNow();
            if (i < 0 || i >= (int) all.size()) return;
            auto l = c.proc.playlist();
            const auto& n = all[(size_t) i].name;
            if (l.contains(n)) { c.go.say(n + " IS IN THE PLAYLIST ALREADY"); return; }
            l.add(n);
            c.proc.setPlaylist(l);
            c.go.say(n + " IS IN THE PLAYLIST", Tone::Good);
        });
    } else if (h.kind == Hand::BrkSeq) {
        add("heard", "HEARD", "BRK SEQ cuts the break, or your BREAK STEPS do. One click changes over.", [this] { c.proc.editName(c.x.bseq.off ? "BRK SEQ ON" : "BRK SEQ OFF"); c.proc.bseqEdit(5, 0, 0); });
        add("copy", "COPY", "The whole BP, to PASTE on another. A ready one goes into the first empty BP at once.", [this] {
            const auto n = juce::String(c.x.bseq.name).trimCharactersAtEnd(" >");
            c.proc.bseqEdit(8, 0, 0);
            c.go.say(c.x.bseq.cur < 16 ? n + " COPIED" : n + " GOES INTO THE FIRST EMPTY BP");
        });
        add("paste", "PASTE", "The BP copied takes this one's place.", [this] {
            if (c.x.bseq.cur >= 16) { c.go.say("PICK ONE OF YOUR BP FIRST"); return; }
            c.proc.editName("PASTE " + juce::String(c.x.bseq.name));
            c.proc.bseqEdit(9, 0, 0);
        });
        add("empty", "EMPTY IT", "No step left. UNDO brings them back.", [this] { c.proc.editName("EMPTY " + juce::String(c.x.bseq.name)); c.proc.bseqEdit(10, 0, 0); });
    } else if (h.kind == Hand::Out) {
        static Written mix;              // (one for all the windows, as the clipboard is)
        std::vector<Set> all;
        auto in = [&all](const Set& s) { if (s.kind != Set::None && s.kind != Set::Door && s.a.kind != 0) all.push_back(s); };
        for (auto& q : *table(Hand::Out, 0)) {
            if (q.slot.kind == 0) { in(q.head); for (auto& s : q.lines) in(s); continue; }
            in({ Set::Pick, q.slot, 4, nullptr }), in({ Set::Pick, q.slot, 5, nullptr });
            for (int p = 0; p < 4; ++p) for (int k = 0; k < 4; ++k) { auto a = q.slot; a.c = (uint8_t) p; in({ Set::Line, a, k, nullptr }); }
        }
        for (auto& s : rowSets(Hand::Out, 0)) in(s);
        in({ Set::Pick, XModel::ad(3, 2, 6), 4, nullptr });
        std::set<uint32_t> seen;
        for (auto& s : all) for (auto a : { s.a, XModel::ad(s.a.kind | 0x80, s.a.a, s.a.b) }) if ((s.k >= 4 || a.kind < 0x80) && seen.insert(XModel::adKey(a)).second) board.watch(a);
        add("copy", "COPY THE MIX", "The effects, the room, CROSS, the comp, the duck and the levels out, to PASTE in another project.", [this, all] {
            mix = write(c.x, all);
            c.go.say("THE MIX COPIED");
        });
        add("paste", "PASTE", "The mix copied takes this one's place, in one step.", [this] {
            if (mix.all.empty()) c.go.say("COPY A MIX FIRST"); else win::put(c, mix, "PASTE THE MIX");
        });
    }
    // what may be changed: every setting of its sheet, its groups, its two rows
    std::set<uint64_t> seen;
    std::map<juce::String, int> times;
    std::vector<std::pair<juce::String, size_t>> of;
    auto put = [&](const Set& s, const juce::String& col, bool row) {
        if (s.kind == Set::None || s.kind == Set::Door || s.kind == Set::Button || s.k > 3 || ! seen.insert(XModel::knobKey(s.a, s.k)).second) return;
        juce::String n = s.n != nullptr ? juce::String(s.n).upToFirstOccurrenceOf("|", false, false) : juce::String();
        if (n.isEmpty() || (n == "LEVEL" && ! row)) n = {};
        of.push_back({ col, items.size() });
        items.push_back({ s, n, row });
    };
    const auto kind = h.kind;
    const char* const rows[3] = { kick ? "BASE" : "SOUND", "DIRT", "DARK TO RAW" };
    int i = 0;
    for (auto& s : rowSets(kind, h.n)) { put({ s.kind, s.a, s.k, (kick || drum) && i < (kick ? 3 : 2) ? rows[i] : nullptr }, {}, true); ++i; }
    auto from = [&](const Table& t) { for (auto& q : t) { put(q.head, q.title, false); for (auto& s : q.lines) put(s, q.title, false); } };
    for (auto& g : groups(kind, h.n)) if (! g.startsWith("FX ") && g != "EQ/FX1" && g != "EQ/FX2") from(*table(kind, h.n, g));
    if (const auto* t = table(kind, h.n)) from(*t);
    std::vector<XModel::Ad> ads;
    std::set<uint32_t> once;
    for (auto& [col, n] : of) { items[n].name = col + "|" + items[n].name; if (once.insert(XModel::adKey(items[n].s.a)).second) ads.push_back(items[n].s.a); }
    view->show(ads);
    resized();
}

void SheetHead::newSound()
{
    // (as it is now, all of it: the first detent of a knob is said too. What the new sound changes comes while it is quiet)
    known.clear();
    for (auto& i : items) known[XModel::knobKey(i.s.a, i.s.k)] = c.x.val(i.s.a, i.s.k);
    said = saidOf = was = {};
    quiet = msNow() + 700.0;             // (its values come over a few of the core's words)
    sound = h.kind == Hand::Kick ? "K" + juce::String(memory()) : h.kind == Hand::Drum ? "D" + juce::String(h.n) : juce::String((int) h.kind);
    if (h.kind == Hand::Kick || h.kind == Hand::Drum) remember(); else kept = nullptr;
    if (onBefore) onBefore();
}

// (off the window's thread: the silent core made as the one that plays is, the sound read there)
void SheetHead::remember()
{
    auto w = std::make_shared<Was>();
    w->kind = h.kind == Hand::Kick ? LibSound::Kick : LibSound::Drum, w->sub = juce::jmax(0, h.n - 1);
    kept = nullptr;
    const juce::Component::SafePointer<SheetHead> me(this);
    const auto of = sound;
    pool.addJob([w, me, of, &proc = c.proc, k = memory()] {
        const bool kick = w->kind == LibSound::Kick;
        bool ok = false;
        proc.silent(kick, [&](Core& q) {
            if (kick) { w->b.setSize(q.kickSize()); ok = q.kickRead(nullptr, 0, k, static_cast<uint8_t*>(w->b.getData())) != 0; }
            else { w->b.setSize(q.drumSize()); ok = q.drumRead(w->sub, -1, static_cast<uint8_t*>(w->b.getData())) != 0; }
        });
        if (ok) juce::MessageManager::callAsync([w, me, of] { if (me != nullptr && me->sound == of) { me->kept = w; if (me->onBefore) me->onBefore(); } });
    });
}

void SheetHead::before(bool b)
{
    if (b == heardBefore) return;
    auto* bb = dynamic_cast<Button*>(part("before"));
    auto* ab = dynamic_cast<Button*>(part("after"));
    if (b && kept == nullptr) { c.go.say("ONE MOMENT: IT IS BEING READ"); return; }
    heardBefore = b;
    if (onBefore) onBefore();
    if (bb != nullptr) bb->on(b), ab->on(! b);
    if (! b) { c.proc.library->leave(); if (! c.proc.corePlays() && kept != nullptr) c.proc.hear(h.kind == Hand::Kick ? 0 : h.n); return; }
    LibSound s;
    s.kind = kept->kind, s.sub = kept->sub, s.name = title, s.block = kept->b;
    c.proc.library->listen(s);
    // both measured: what is louder is said, not hidden
    const juce::Component::SafePointer<SheetHead> me(this);
    pool.addJob([w = kept, me, &proc = c.proc, k = memory()] {
        float db[2] {};
        bool same = false;
        const bool kick = w->kind == LibSound::Kick;
        proc.silent(kick, [&](Core& q) {
            juce::MemoryBlock now;
            if (kick) { now.setSize(q.kickSize()); q.kickRead(nullptr, 0, k, static_cast<uint8_t*>(now.getData())); }
            else { now.setSize(q.drumSize()); q.drumRead(w->sub, -1, static_cast<uint8_t*>(now.getData())); }
            same = now == w->b;
            std::vector<float> lr(2 * 22050);
            for (int i = 0; i < 2 && ! same; ++i) {
                const auto* p = static_cast<const uint8_t*>(i == 0 ? w->b.getData() : now.getData());
                std::fill(lr.begin(), lr.end(), 0.0f);
                const uint32_t n = kick ? q.kickRender(p, lr.data(), 22050) : q.drumRender(w->sub, p, lr.data(), 22050);
                double e = 1.0e-9;
                for (uint32_t f = 0; f < 2 * n; ++f) e += (double) lr[f] * lr[f];
                db[i] = (float) (10.0 * std::log10(e));
            }
        });
        juce::MessageManager::callAsync([me, same, d = db[1] - db[0]] {
            if (me == nullptr || ! me->heardBefore) return;
            if (same) me->c.go.say("NOTHING WAS CHANGED SINCE YOU TOOK IT");
            else if (std::abs(d) >= 1.0f) me->c.go.say(juce::String("AFTER IS ") + juce::String(std::abs(d), 1) + (d > 0.0f ? " DB LOUDER" : " DB SOFTER"));
        });
    });
}

void SheetHead::changes(const XModel::Moved& m)
{
    const double t = msNow();
    struct Ch { const Item* i; juce::String from, to; };
    std::vector<Ch> ch;
    int n = 0;
    for (auto& i : items) {
        if (! m.knob(i.s.a, i.s.k)) continue;
        const auto v = c.x.val(i.s.a, i.s.k);
        auto& k = known[XModel::knobKey(i.s.a, i.s.k)];
        if (v == k) continue;
        if (k.isNotEmpty() && v.isNotEmpty() && c.x.state(i.s.a, i.s.k) < 3) { ch.push_back({ &i, k, v }); if (! i.row) ++n; }
        k = v;
    }
    if (ch.empty() || (t < quiet && c.proc.handsOn.load() == 0)) return;   // (a hand already on a knob: said)
    if (heardBefore && c.proc.handsOn.load() > 0) before(false);   // (a hand on it: what it does is heard)
    const Ch* one = nullptr;
    for (auto& q : ch) if (q.i->row && (one == nullptr || ! one->i->row)) one = &q;
    if (one == nullptr) { if (n > 2) { if (! byRow || t - at > 600.0) said = saidOf = {}, repaint(); return; } one = &ch.front(); }   // (many at once: another sound came, or an UNDO of many)
    // what it is called: its own name, its column's before it when several have that one
    auto nm = [this](const Item& i) { const auto own2 = i.name.fromFirstOccurrenceOf("|", false, false); return own2.isNotEmpty() ? own2 : c.x.name(i.s.a, i.s.k); };
    auto called = nm(*one->i);
    const auto col = one->i->name.upToFirstOccurrenceOf("|", false, false);
    int same = 0;
    for (auto& i : items) if (nm(i) == called) ++same;
    if (called == "LEVEL" && col.isNotEmpty() && col != "LEVEL") called = col;
    else if (same > 1 && col.isNotEmpty() && ! called.contains(col)) called = col + " " + called;
    byRow = one->i->row;                 // (BASE or DIRT: what it changes comes just after, and doesn't take its line away)
    if (called != saidOf || t - at > 1500.0) was = one->from;
    saidOf = called;
    at = t;
    said = was == one->to ? called + " IS " + one->to + " AGAIN" : called + " WAS " + was + ", NOW " + one->to;
    repaint();
}

void SheetHead::look()
{
    juce::String t;
    const auto& m = c.x.m;
    if (h.kind == Hand::Kick) {
        if (sound != "K" + juce::String(memory())) { if (heardBefore) before(false); newSound(); }
        t = c.proc.library->nameOf(LibSound::Kick, memory());
        if (t.isEmpty()) t = juce::String(m.kpre);   // (the one it came from)
        if (t.isEmpty()) t = c.proc.library->proposed(LibSound::Kick, memory());
    } else if (h.kind == Hand::Drum) t = juce::String(m.dpre[juce::jlimit(0, 2, h.n - 1)]);
    else if (h.kind == Hand::Break) t = c.x.heardBrk, repaint();   // (the one whose slices are drawn; the one that waits: beside it)
    else if (h.kind == Hand::BrkSeq) {
        t = juce::String(c.x.bseq.name);
        if (auto* b = dynamic_cast<Button*>(part("heard"))) b->on(! c.x.bseq.off);
        if (auto* b = dynamic_cast<Button*>(part("copy"))) b->set(c.x.bseq.cur < 16 ? "COPY " + t : juce::String("INTO AN EMPTY BP"));
        if (auto* b = dynamic_cast<Button*>(part("empty"))) { b->set(c.x.bseq.cur < 16 ? "EMPTY IT" : "AS IT CAME"); b->nothing(c.x.bseq.at == 0 ? "THE BREAK AS IT WAS RECORDED" : ""); }
        repaint();
    } else if (h.kind == Hand::Out) t = "WHAT LEAVES";
    if (t == title) return;
    if (h.kind == Hand::Break) quiet = msNow() + 700.0, said = saidOf = {};   // (another break: SPLIT's second one goes with it, no hand turned that)
    title = t;
    if (name != nullptr) name->set(title);
    resized();
    repaint();
}

void SheetHead::resized()
{
    const int W = getWidth(), H = getHeight();
    if (W <= 0 || name == nullptr) return;
    small = W < 800;
    int x = W - 6;
    const int y = 3, b = H - 6;
    auto right = [&](const char* n, int w, int gap = 3) { if (auto* k = part(n)) { if (w > 0) { k->setBounds(x - w, y, w, b); x -= w + gap; } k->setVisible(w > 0); } };
    auto wide = [&](const char* n) { auto* k = dynamic_cast<Button*>(part(n)); return k == nullptr ? 0 : juce::roundToInt(width(k->words[0], k->size, Bold)) + 18 + (k->signed_ ? 14 : 0); };
    if (h.kind == Hand::BrkSeq) { right("empty", wide("empty")); right("paste", wide("paste")); right("copy", wide("copy"), 9); right("heard", wide("heard"), 9); }
    else if (h.kind == Hand::Out) { right("paste", wide("paste")); right("copy", wide("copy"), 9); }
    else if (h.kind == Hand::Break) { right("list", wide("list"), 9); right("play", wide("play"), 9); right("from", 150, 9); }
    else {
        right("keep", 46, 7);
        right("paste", 48);
        right("copy", wide("copy"), 9);
        right("after", 50, 2);
        right("before", 58, 9);
        if (auto* p = dynamic_cast<Button*>(part("play"))) p->words = small ? juce::String() : juce::String("PLAY IT");
        right("play", small ? 30 : 74, 9);
        right("from", small ? 0 : W >= 1100 ? 206 : 158, 9);
        right("which", small ? 150 : 166, 9);
        if (auto* w = dynamic_cast<Choice*>(part("which"))) w->row = b, w->resized();
    }
    const float n0 = 10.0f + (h.kind == Hand::Kick ? width("KICK 20", H >= 34 ? 24.0f : 20.0f, Bold) : h.kind == Hand::Drum ? width(DRUM[h.n], 20.0f, Bold)
                            : h.kind == Hand::Break ? width("BREAK", 20.0f, Bold) : h.kind == Hand::BrkSeq ? width("BRK SEQ", 20.0f, Bold) : width("OUT", 20.0f, Bold)) + 8.0f;
    const int nx = juce::roundToInt(n0);
    name->size = 20.0f;
    name->setBounds(nx, 0, juce::jlimit(20, juce::jmax(20, x - nx), juce::roundToInt(width(title, 20.0f, Semi)) + 10), H);
    title = name->text();
    board.fresh();
}

void SheetHead::paint(juce::Graphics& g)
{
    painted(*this);
    panel(g, getLocalBounds().toFloat());
    if (name == nullptr) return;
    const auto r = getLocalBounds().toFloat();
    const bool kick = h.kind == Hand::Kick, drum = h.kind == Hand::Drum;
    const juce::String n = kick ? "KICK " + juce::String(memory() + 1) : drum ? juce::String(DRUM[h.n]) : h.kind == Hand::Break ? "BREAK" : h.kind == Hand::BrkSeq ? "BRK SEQ" : "OUT";
    const Role role = kick ? Role::kick : drum ? (h.n == 1 ? Role::snare : h.n == 2 ? Role::hat : Role::clap) : Role::ink;
    text(g, n, r.withTrimmedLeft(10.0f), r.getHeight() >= 34.0f && kick ? 24.0f : 20.0f, Bold, role);
    // what was changed last, where the buttons leave it room: whole, or its end alone
    float x1 = r.getRight();
    for (auto& [k, p] : parts) if (p != name.get() && p->isVisible()) x1 = juce::jmin(x1, (float) p->getX());
    auto z = juce::Rectangle<float>((float) name->getRight() + 10.0f, 0.0f, x1 - (float) name->getRight() - 20.0f, r.getHeight());
    juce::String s = said;
    if (h.kind == Hand::BrkSeq) s = c.x.bseq.at == 0 ? "NOTHING CUTS THE BREAK" : c.x.bseq.off ? "NOT HEARD: YOUR BREAK STEPS ARE" : "IT IS HEARD; YOUR BREAK STEPS WAIT";
    if (h.kind == Hand::Break && c.x.nextBrk().isNotEmpty()) s = "NEXT: " + c.x.nextBrk();
    if (h.kind == Hand::Break && s.isEmpty() && c.x.page[3].nsl > 0) s = "CUT IN " + juce::String((int) c.x.page[3].nsl) + " SLICES";
    if (s.isEmpty()) return;
    const auto brief = saidOf + ": " + was + ", NOW " + s.fromLastOccurrenceOf("NOW ", false, false);
    const auto t = fit({ s, s.contains(", NOW ") ? brief : s, s.contains(", NOW ") ? "NOW " + s.fromLastOccurrenceOf("NOW ", false, false) : s }, z.getWidth(), 14.0f, Medium);
    if (width(t, 14.0f, Medium) <= z.getWidth()) text(g, t, z, 14.0f, Medium, Role::mid);
}
juce::Component* SheetHead::part(const juce::String& n) const { const auto it = parts.find(n); return it != parts.end() ? it->second : nullptr; }
} // namespace win
