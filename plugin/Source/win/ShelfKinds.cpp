// The Shelf (Shelf.h): what each tab holds, and what a hand does to one thing of it
#include "ShelfParts.h"
#include "../OwnBreaks.h"
#include "../Fm1State.h"

namespace win
{
using P = LoafBreakerProcessor;
static const char* const DRUM[3] = { "SNARE", "HAT", "CLAP" };
static const char* const DRUMS[3] = { "SNARES", "HATS", "CLAPS" };
static double nowMs() { return juce::Time::getMillisecondCounterHiRes(); }
static juce::String bare(const char* t) { return juce::String(juce::CharPointer_UTF8(t)).trim(); }
static XModel::Ad fxSlot(int i) { return XModel::ad(3, 2, i); }

// ---- the core's hand ----
void kitTo(Ctx& c, int kit, int lane)
{
    // (from what the core has now, not from what the window saw last: a double click took it twice as far. The three in one step of UNDO)
    static const char* const L[4] = { "KIT", "SNARE", "HAT", "CLAP" };
    c.proc.hand(juce::String(L[lane]) + " " + juce::String(kit + 1), [kit, lane](Core& q) {
        lb_seq_t s;
        q.seq(&s);
        bool any = false;                // (there already: no step of UNDO that does nothing)
        for (int j = 1; j < 4; ++j)
            if (const int now = juce::String(s.snd[j]).getTrailingIntValue(); (lane == 0 || lane == j) && now > 0 && now != kit + 1) q.xTurn(XModel::ad(2, 11, j), 6, kit + 1 - now, nullptr), any = true;
        return any;
    });
}
void kickTo(Ctx& c, int k)
{
    static struct { const void* p = nullptr; int k = -1; double at = 0.0; } want;   // (what was just asked, until the model says it)
    if (k < 0 || k > 19) return;
    const double t = nowMs();
    const int now = want.p == &c.proc && t - want.at < 250.0 ? want.k : c.x.m.kslot - 1;
    if (now == k || now < 0) return;
    c.x.turn(XModel::ad(1, 64), 6, k - now);
    c.proc.editName("KICK " + juce::String(k + 1));
    want.p = &c.proc, want.k = k, want.at = t;
}

// ---- COPY, PASTE ----
static LibSound& clip() { static LibSound s; return s; }
const LibSound& copiedSound() { return clip(); }
void copySound(const LibSound& s) { clip() = s; }
static LibSound soundOf(Ctx& c, int sub, int memory)
{
    LibSound s;
    s.kind = sub < 0 ? LibSound::Kick : LibSound::Drum, s.sub = juce::jmax(0, sub);
    const int k = sub < 0 && memory < 0 ? juce::jmax(0, c.x.m.kslot - 1) : memory;
    char t[64] {};
    bool ok = false;
    c.proc.silent(false, [&](Core& q) {
        s.block.setSize(sub < 0 ? q.kickSize() : q.drumSize());
        auto* b = static_cast<uint8_t*>(s.block.getData());
        ok = sub < 0 ? q.kickRead(nullptr, 0, k, b) != 0 : q.drumRead(sub, k, b) != 0;
        if (ok) { if (sub < 0) q.kickName(b, t, sizeof t); else q.drumName(b, t, sizeof t); }
    });
    if (! ok) s.block.reset();
    s.name = bare(t);
    if (sub < 0) if (const auto n = c.proc.library->nameOf(LibSound::Kick, k); n.isNotEmpty()) s.name = n;
    return s;
}
void copySound(Ctx& c, int sub, int memory) { if (auto s = soundOf(c, sub, memory); s.there()) clip() = std::move(s); }
static bool putSound(Ctx& c, const LibSound& s, int memory)   // (a drum into a memory: the library's take() knows the one in hand alone)
{
    if (! s.there()) return false;
    if (s.kind != LibSound::Drum || memory < 0) return c.proc.library->take(s, memory);
    const auto* b = static_cast<const uint8_t*>(s.block.getData());
    return c.proc.hand(juce::String(DRUM[s.sub]) + " " + juce::String(memory + 1) + ": " + s.name, [&](Core& q) { return s.block.getSize() == q.drumSize() && q.drumPut(s.sub, memory, b) != 0; });
}
bool pasteSound(Ctx& c, int sub, int memory)
{
    const auto& s = clip();
    return s.there() && (sub < 0 ? s.kind == LibSound::Kick : s.kind == LibSound::Drum && s.sub == sub) && putSound(c, s, memory);
}
Cargo carried(Ctx& c, const LibEntry& e)
{
    Cargo k;
    k.kind = e.kind == LibSound::Kick ? Cargo::Kick : e.kind == LibSound::Drum ? Cargo::Drum : e.kind == LibSound::Pattern ? Cargo::Pattern : e.kind == LibSound::Break ? Cargo::Break : Cargo::Nothing;
    k.from = Cargo::Shelf, k.index = e.kind == LibSound::Break ? e.sub : -1, k.sub = e.sub;
    k.name = e.name, k.id = e.key, k.block = e.block;
    k.role = e.kind == LibSound::Drum ? (e.sub == 0 ? Role::snare : e.sub == 1 ? Role::hat : Role::clap) : Role::ink;
    if (e.file.existsAsFile()) k.files = [f = e.file.getFullPathName()] { return juce::StringArray { f }; };
    juce::ignoreUnused(c);
    return k;
}

// ================ what it is told ================
void Shelf::watch()
{
    std::vector<XModel::Ad> ads;
    std::vector<P::PicAsk> pics;
    uint32_t w = P::PcModel | P::PcHist;
    if (at == Kicks) w |= P::PcTwenty;
    if (at == Kicks) for (int i = 0; i < 20; ++i) pics.push_back({ .of = P::PicAsk::Memory, .i = i, .ms = 500, .n = 240 });
    if (at == Kits || at == OfBreak) { w |= P::PcSeq; for (int d = 1; d < 4; ++d) ads.push_back(XModel::ad(2, 11, d)); }
    if (at == Breaks || at == Mine || at == Playlist) w |= P::PcWave;
    if (at == Seqs) w |= P::PcBseq;
    if (at == Pats) w |= P::PcSeq | P::PcPats | P::PcOwns;
    if (at == Effects) for (int i = 0; i < 4; ++i) ads.push_back(fxSlot(i));
    view.show(ads, w);
    view.pictures(pics);
    if (c.proc.library->list()->serial == 0) c.proc.library->look();
}
void Shelf::told(const XModel::Moved& m)
{
    if (looks != wave::stamp()) looks = wave::stamp(), list->repaintAll();
    if (m.pics) list->pictures();
    // what was done to the project's sounds: read again as a step is made, not for a playhead
    juce::String s;
    s << juce::String(c.x.m.brk) << "," << c.x.heardBrk;
    for (auto& d : c.x.m.dpre) s << "," << juce::String(d);
    if (at == Kits) for (auto& d : c.x.seq.snd) s << "," << juce::String(d);
    if (at == Seqs) s << "," << c.x.bseq.at << "," << c.x.bseq.next << "," << c.x.bseq.off;
    if (at == Seqs) for (int l = 0; l < 5; ++l) s << "," << c.x.bseq.hits[l];   // (a step put in an empty BP: it isn't one any more)
    if (at == Pats) s << "," << c.x.seq.pat << "," << c.x.seq.next;
    const bool moved = s != state;
    state = s;
    said20 = said20 || m.has(P::PcTwenty);               // (a hand that turns the kick changes it at each look: read again once it is off)
    if (m.has(P::PcHist)) c.proc.library->again();       // (its names, what is kept: then its message)
    if (m.has(P::PcHist) && (at == Kits || at == DrumLib)) readDrums();
    const bool again = m.has(P::PcHist) || (at == Kicks && said20 && c.proc.handsOn.load() == 0) || (at == Pats && m.has(P::PcPats | P::PcOwns)) || (at == Effects && m.settings);
    if ((again && (at == Kicks || at == Kits || at == Pats || at == Effects || at == Seqs)) || (moved && (at == OfBreak || at == Seqs))) fill(true); else list->again();
    if (at == OfBreak && m.has(P::PcHist)) ++hitSeen, readHits();       // (its DIRT, its DECAY: heard on these too)
}
void Shelf::changeListenerCallback(juce::ChangeBroadcaster* from)
{
    if (from == c.proc.fm1State.get()) { compared(); if (at == Kicks || at == Pats) fill(true); return; }
    auto& l = *c.proc.library;
    const auto serial = l.list()->serial;
    if (serial != libSeen) { libSeen = serial; if (at == Kits || at == DrumLib) readDrums(); head(); fill(true); }   // (one just taken: before its step of UNDO is made)
    if (l.picsMade() != picsSeen) { picsSeen = l.picsMade(); if (at != Breaks && at != Seqs && at != Effects) list->pictures(); }
}

// ================ what each tab holds ================
void Shelf::fill(bool keep)
{
    if (list == nullptr || list->getHeight() <= 0) return;
    std::vector<Section> v;
    const auto was = said;
    said.clear(), empty.clear();
    switch (at) {
    case Kicks: kicks(v); break;
    case Kits: case OfBreak: kits(v); break;
    case Breaks: case Mine: case Playlist: breaks(v); break;
    case Seqs: seqs(v); break;
    case KickLib: case DrumLib: case PatLib: case Presets: library(v); break;
    default: rest(v); break;
    }
    list->set(std::move(v), keep);
    if (said != was) count.repaint();
}
juce::String Shelf::kickName(int k) const { return kickNames[k].isNotEmpty() ? kickNames[k] : "KICK " + juce::String(k + 1); }
// against the FM-1 (Fm1State): 0 the same or not known, 1 changed here since the last exchange, 2 changed there
uint8_t Shelf::markOf(int kind, int i) const
{
    if (fm1) return (uint8_t) juce::jmax(0, fm1(kind, i));
    for (auto& q : against.here) if (q.kind == kind && q.i == i) return 1;
    for (auto& q : against.there) if (q.kind == kind && q.i == i) return 2;
    return 0;
}
// what is known of both sides stays said while it is sent, asked, read again (29 Dec 2026: while the FM-1 waited for SEL its state had no list, and the whole wall
// went grey: the twenty the same, the two that were going too). Never compared, or not there: nothing is said the same
void Shelf::compared()
{
    using A = Fm1State::At;
    const auto& n = c.proc.fm1State->now();
    if (n.at == A::Same || n.at == A::Here || n.at == A::Moved || n.at == A::Both || n.at == A::Done) against = { true, n.here, n.there };
    else if (n.at != A::Sending && n.at != A::Press && n.at != A::Restart && n.at != A::Reading && n.at != A::Live && n.at != A::Failed) against = {};
}
void Shelf::readDrums()
{
    c.proc.silent(false, [&](Core& q) {
        std::vector<uint8_t> b(q.drumSize());
        for (int d = 0; d < 3; ++d) drumCrc[d] = q.drumRead(d, -1, b.data()) != 0 ? q.pieceCrc(b.data()) : 0;
    });
}
// the four hits the break in hand gives the drum in hand, as they are heard: one worked out at a time, the next one a moment later; kept by the break's name
std::shared_ptr<const P::Pic> Shelf::hitPic(int i) const { const auto it = hits.find(juce::String(c.x.m.brk) + "," + juce::String(drum()) + "," + juce::String(i)); return it != hits.end() ? it->second.first : nullptr; }
void Shelf::readHits()
{
    if (reading) return;
    reading = true;
    juce::Timer::callAfterDelay(20, [me = juce::Component::SafePointer<Shelf>(this)] {
        if (me == nullptr) return;
        me->reading = false;
        if (me->at != OfBreak || ! me->isShowing()) return;
        const juce::String brk = me->c.x.m.brk;
        const int d = me->drum();
        for (int i = 1; i <= 4; ++i) {
            const auto key = brk + "," + juce::String(d) + "," + juce::String(i);
            if (const auto it = me->hits.find(key); it != me->hits.end() && it->second.second == me->hitSeen) continue;   // (the old one stays until then)
            std::shared_ptr<P::Pic> p;
            me->c.proc.silent(false, [&](Core& q) {
                static constexpr int MS = 250, F = MS * 441 / 10;
                std::vector<uint8_t> b(q.drumSize());
                std::vector<float> lr((size_t) F * 2, 0.0f);
                lb_xknob_t o;
                if (q.xPick(XModel::ad(2, 11, d), 0, ("BREAK " + juce::String(i)).toRawUTF8(), &o) && q.drumRead(d - 1, -1, b.data()) && q.drumRender(d - 1, b.data(), lr.data(), (uint32_t) F) > 0)
                    p = soundPicture(lr.data(), F, MS, 300);
            });
            if (me->hits.size() > 200) me->hits.clear();
            me->hits[key] = { p, me->hitSeen };
            me->list->pictures();
            me->readHits();
            return;
        }
    });
}
void Shelf::readKicks(bool told)
{
    auto& l = *c.proc.library;
    juce::StringArray n;
    if (const auto& w = c.x.twenty; told && w.there)
        for (int k = 0; k < 20; ++k) kickCrc[k] = w.crc[k], n.add(bare(w.name[k]));
    else c.proc.silent(false, [&](Core& q) {
        std::vector<uint8_t> b(q.kickSize());
        char t[64];
        for (int k = 0; k < 20; ++k) {
            t[0] = 0;
            const bool ok = q.kickRead(nullptr, 0, k, b.data()) != 0;
            if (ok) q.kickName(b.data(), t, sizeof t);
            kickCrc[k] = ok ? q.pieceCrc(b.data()) : 0;
            n.add(ok ? bare(t) : juce::String());
        }
    });
    // changed since it was kept: the library knows it as this project's alone, neither a file nor one the plugin comes with (a list not made again yet says nothing of it)
    std::map<uint32_t, bool> alone;
    const auto all = l.list();
    if (all->whole) for (auto& e : all->all) if (e->kind == LibSound::Kick) alone[e->crc] = (e->where & (LibEntry::InFile | LibEntry::Factory)) == 0;
    for (int k = 0; k < 20; ++k) {
        if (const auto s = l.nameOf(LibSound::Kick, k); s.isNotEmpty()) n.set(k, s);
        const auto it = alone.find(kickCrc[k]);
        kickChanged[k] = it != alone.end() && it->second && all->born.count(kickCrc[k]) == 0;
        kickFm1[k] = markOf(0, k);
    }
    kickNames = n;
}
void Shelf::kicks(std::vector<Section>& v)
{
    readKicks(true);
    said20 = false;
    Section a;
    a.style = Tile, a.cols = 2, a.down = true;
    a.rowH = juce::jmax(27, list->getHeight() / 10);
    for (int k = 0; k < 20; ++k) {
        Thing t;
        t.kind = Thing::Kick, t.n = k, t.name = kickName(k), t.changed = kickChanged[k], t.fm1 = kickFm1[k];
        t.crc[0] = kickCrc[k];
        a.v.push_back(std::move(t));
    }
    v.push_back(std::move(a));
}
uint32_t Shelf::kitUse(int n) const { uint32_t u = 0; for (int j = 0; j < 3; ++j) if (juce::String(c.x.seq.snd[j + 1]).getTrailingIntValue() == n + 1) u |= 1u << j; return u; }
void Shelf::kits(std::vector<Section>& v)
{
    const int d = drum() - 1;
    static const Role R[3] = { Role::snare, Role::hat, Role::clap };
    if (at == OfBreak) {
        Section a;
        a.style = Row, a.rowH = 38, a.role = R[d], a.titleH = 24;
        a.title = juce::String(DRUMS[d]) + " OF " + juce::String(c.x.m.brk);
        for (int i = 1; i <= 4; ++i) { Thing t; t.kind = Thing::Piece, t.n = i, t.name = "BREAK " + juce::String(i); a.v.push_back(t); }
        Section b;
        b.title = "THE BREAK IN HAND GIVES THEM", b.titleH = 26;
        v.push_back(std::move(a)), v.push_back(std::move(b));
        readHits();
        return;
    }
    Section a;
    a.style = KitRow, a.rowH = tall() ? 34 : small() ? 19 : 21;
    c.proc.silent(false, [&](Core& q) {
        char s[64];
        for (int i = 0; i < 10; ++i) {
            Thing t;
            t.kind = Thing::Kit, t.n = i;
            juce::StringArray n;
            for (int j = 0; j < 3; ++j) {
                auto b = std::make_shared<juce::MemoryBlock>(q.drumSize());
                s[0] = 0;
                if (! q.drumRead(j, i, static_cast<uint8_t*>(b->getData()))) continue;
                q.drumName(static_cast<const uint8_t*>(b->getData()), s, sizeof s);
                n.add(bare(s));
                t.crc[j] = q.pieceCrc(static_cast<const uint8_t*>(b->getData())), t.block[j] = b;
            }
            // one word when the three have it ("DNB FAT", "DNB HAT", "DNB CLAP"), else its snare's
            const auto w0 = n[0].upToFirstOccurrenceOf(" ", false, false);
            const bool one = n.size() == 3 && w0.isNotEmpty() && n[1].upToFirstOccurrenceOf(" ", false, false) == w0 && n[2].upToFirstOccurrenceOf(" ", false, false) == w0;
            t.name = n.size() == 3 && n[0] == n[1] && n[0] == n[2] ? n[0] : one ? w0 : n[0];
            t.right = n.joinIntoString(", ");
            a.v.push_back(std::move(t));
        }
    });
    v.push_back(std::move(a));
    // the ready ones of the drum in hand, in the FM-1's order
    Section b;
    b.style = Small, b.cols = 2, b.rowH = tall() ? 25 : 19, b.titleH = 22, b.role = R[d];
    const auto all = c.proc.library->list();
    const auto* order = c.x.list(XModel::ad(2, 11, d + 1), 0);
    for (auto& e : all->all) if (e->kind == LibSound::Drum && e->sub == d && (e->where & LibEntry::Factory) != 0) {
        Thing t;
        t.kind = Thing::Kept, t.e = e, t.name = e->name, t.n = order != nullptr ? order->v.indexOf(e->name) : 0;
        b.v.push_back(std::move(t));
    }
    std::stable_sort(b.v.begin(), b.v.end(), [](const Thing& x, const Thing& y) { return x.n < y.n; });
    b.title = "READY " + juce::String(DRUMS[d]), b.note = b.v.empty() ? juce::String("BEING READ") : juce::String((int) b.v.size()) + ", TO DRAG";
    if (order == nullptr) c.x.whenListed(XModel::ad(2, 11, d + 1), 0, [me = juce::Component::SafePointer<Shelf>(this)] { if (me != nullptr && me->at == Kits) me->fill(true); });
    v.push_back(std::move(b));
}
void Shelf::breaks(std::vector<Section>& v)
{
    Section a;
    a.style = BreakRow, a.rowH = tall() ? 27 : 24;
    const auto all = c.proc.breaks();
    std::map<juce::String, std::shared_ptr<const LibEntry>> of;
    const auto l = c.proc.library->list();
    for (auto& e : l->all) if (e->kind == LibSound::Break) of[e->name] = e;
    auto thing = [&](int i) {
        Thing t;
        t.kind = Thing::Break, t.n = i, t.name = all[(size_t) i].name;
        if (const auto it = of.find(t.name); it != of.end()) t.e = it->second, t.stars = at != Playlist, t.star = it->second->star;
        return t;
    };
    const auto words = juce::StringArray::fromTokens(search->text().toUpperCase(), true);
    auto found = [&](const juce::String& hay) { for (auto& w : words) if (w.isNotEmpty() && ! hay.contains(w)) return false; return true; };
    if (at == Playlist) {
        const auto pl = c.proc.playlist();
        for (auto& n : pl) for (int i = 0; i < (int) all.size(); ++i) if (all[(size_t) i].name == n) { a.v.push_back(thing(i)); break; }
        empty = { "THE PLAYLIST IS EMPTY", "The breaks you put here come one after the other, in your order, when you press the keys NEXT and PREVIOUS BREAK.", "Right click a break in the list, TO THE PLAYLIST. Pull them up and down here." };
        v.push_back(std::move(a));
        return;
    }
    if (at == Mine) {
        std::set<juce::String> here;
        for (auto& o : c.proc.ownBreaks->list()) { here.insert(o.file), here.insert(o.name); if (o.number < (int) all.size() && found(o.name + " " + o.file.toUpperCase())) { auto t = thing(o.number); t.stars = false; a.v.push_back(t); } }
        const size_t n0 = a.v.size();
        for (auto& k : c.proc.ownBreaks->kept()) if (here.count(k.file.getFileName()) == 0 && here.count(k.name) == 0 && found(k.name + " " + k.file.getFileName().toUpperCase())) {
            Thing t;
            t.kind = Thing::File, t.name = k.name, t.file = k.file, t.right = juce::String(juce::roundToInt(k.bpm));
            a.v.push_back(t);
        }
        said = a.v.empty() ? juce::String() : juce::String((int) a.v.size()) + (a.v.size() == 1 ? " BREAK" : " BREAKS");
        if (words.isEmpty()) empty = { "NO BREAK OF YOURS YET", "Drop a sound file here, two bars or more. Its tempo and its first bar are found, it is cut in sixteen, and it is in the project." };
        else empty = { "NONE OF YOURS IS CALLED \"" + search->text().toUpperCase() + "\"", "Empty the search, or drop the file here." };
        juce::ignoreUnused(n0);
        v.push_back(std::move(a));
        return;
    }
    juce::StringArray cats { "ALL CATEGORIES" };
    int whole = 0;
    std::vector<std::pair<int, int>> got;            // (its tempo, its number)
    for (int i = 0; i < (int) all.size(); ++i) {
        const auto& b = all[(size_t) i];
        if (b.name.isEmpty()) continue;
        ++whole;
        cats.addIfNotAlreadyThere(b.cat.isEmpty() ? juce::String("OTHERS") : b.cat);
        if (category.isNotEmpty() && b.cat != category && ! (b.cat.isEmpty() && category == "OTHERS")) continue;
        if (starred) if (const auto it = of.find(b.name); it == of.end() || ! it->second->star) continue;
        if (! found((b.name + " " + b.cat + " " + b.title).toUpperCase())) continue;
        got.push_back({ b.name.getTrailingIntValue(), i });
    }
    if (category.isNotEmpty() && ! cats.contains(category)) category.clear();
    if (folderV->values != cats) folderV->values = cats;
    folderP->refresh();
    if (order() == ByTempo) std::stable_sort(got.begin(), got.end(), [](auto& x, auto& y) { return x.first < y.first; });
    if (order() == ByName) std::stable_sort(got.begin(), got.end(), [&](auto& x, auto& y) { return all[(size_t) x.second].name.compareNatural(all[(size_t) y.second].name) < 0; });
    for (auto& g : got) a.v.push_back(thing(g.second));
    said = (int) got.size() == whole ? juce::String(whole) + " BREAKS" : juce::String((int) got.size()) + " OF " + juce::String(whole);
    if (starred && words.isEmpty()) empty = { "NO BREAK HAS A STAR YET", "The star at the end of a line gives it one." };
    else empty = { "NO BREAK ANSWERS " + (search->text().isEmpty() ? juce::String("THAT") : "\"" + search->text().toUpperCase() + "\""), "A part of its name, its tempo, or who it is by. " + juce::String(category.isNotEmpty() ? "It looks in " + category + " alone: ALL CATEGORIES is wider." : juce::String()) };
    v.push_back(std::move(a));
}
void Shelf::seqs(std::vector<Section>& v)
{
    enum { READY = 1, SCHEMES = 27, BP = 41, CHAINS = 57 };   // (seqPlaces' order; WinSheets holds the core to it)
    juce::StringArray n;
    const int all = seqPlaces(c, n);
    if (all == 0) { empty = { "NOT READY YET" }; return; }
    // those of yours with nothing in them are dim: asked to the silent core, stopped, one after the other (nothing to EMPTY: it is empty; a chain that isn't taken: too)
    bool bare0[24] {};
    c.proc.silent(false, [&](Core& q) {
        if (q.heardPlay != nullptr) q.heardPlay(0);
        for (int i = 0; i < 24; ++i) {
            if (i < 16) { q.bseqEdit(7, BP + i, 0); bare0[i] = q.bseqEdit(10, 0, 0) == 0; continue; }
            q.bseqEdit(7, 0, 0), q.bseqEdit(7, BP + i, 0);
            lb_bseq_t o {};
            q.bseq(&o);
            bare0[i] = o.at != BP + i;
        }
    });
    // (its eighteen lines go in whole from 370 high, as in the drawing)
    const int h = list->getHeight(), th = tall() ? 18 : 16;
    const int rh = juce::jlimit(17, 25, (h - 4 * th) / 18);
    auto put = [&](const juce::String& title, int from, int to, int cols) {
        Section a;
        a.style = Word, a.cols = cols, a.rowH = rh, a.title = title, a.titleH = title.isEmpty() ? 0 : th;
        for (int i = from; i < juce::jmin(to, all); ++i) { Thing t; t.kind = Thing::Seq, t.n = i, t.name = from == BP ? n[i].substring(2) : n[i], t.empty = i >= BP && i < BP + 24 && bare0[i - BP]; a.v.push_back(t); }
        v.push_back(std::move(a));
    };
    put({}, 0, 1, 1);
    put("YOURS: BP1 TO BP16", BP, CHAINS, 8);
    put("THEIR CHAINS: B1 TO B8", CHAINS, all, 8);
    put(juce::String(SCHEMES - READY) + " READY", READY, SCHEMES, 3);
    put(juce::String(BP - SCHEMES) + " SCHEMES OF FOUR BARS", SCHEMES, BP, 3);
}
juce::StringArray Shelf::tagsThere() const
{
    std::map<juce::String, int> n;
    const auto l = c.proc.library->list();
    for (auto& e : l->all) if (e->kind == kindHere() && (e->where & (LibEntry::InFile | LibEntry::Factory)) != 0 && (e->kind != LibSound::Drum || e->sub == drum() - 1)) { for (auto& t : e->tags) n[t.toUpperCase()] += 1000; for (auto& t : e->autoTags) ++n[t]; }
    std::vector<std::pair<int, juce::String>> v;
    for (auto& q : n) v.push_back({ -q.second, q.first });
    std::sort(v.begin(), v.end());
    juce::StringArray a;
    for (auto& q : v) a.add(q.second);
    return a;
}
static int lengthOf(const LibEntry& e) { return e.facts.fromFirstOccurrenceOf("DECAY ", false, false).getIntValue(); }
void Shelf::library(std::vector<Section>& v)
{
    Section a;
    a.style = Row;
    const auto l = c.proc.library->list();
    LibAsk q;
    q.words = search->text(), q.kinds = 1 << kindHere(), q.sub = at == DrumLib ? drum() - 1 : -1, q.starred = starred, q.tags = tags;
    const auto o = order();
    q.order = o == ByDate ? LibAsk::Date : o == ByUse ? LibAsk::Used : LibAsk::Name;
    int whole = 0;
    // (what this project alone has is in its own tabs; the ready drums are under the kits)
    auto ours = [&](const LibEntry& e) { return e.kind == kindHere() && ((e.where & LibEntry::InFile) != 0 || (at == KickLib && (e.where & LibEntry::Factory) != 0)) && (at != DrumLib || e.sub == drum() - 1); };
    for (auto& e : l->all) whole += ours(*e);
    auto got = Library::find(*l, q);
    if (o == ByLength) std::stable_sort(got.begin(), got.end(), [&](int x, int y) { return lengthOf(*l->all[(size_t) x]) < lengthOf(*l->all[(size_t) y]); });
    for (int i : got) {
        const auto& e = l->all[(size_t) i];
        if (! ours(*e)) continue;                    // (the project's patterns and drums have their own tabs)
        Thing t;
        t.kind = Thing::Kept, t.e = e, t.name = e->name, t.stars = true, t.star = e->star, t.crc[0] = e->crc;
        if (e->mems != 0) for (int k = 0; k < 64; ++k) if (e->mems >> k & 1u) { t.right = "IN " + juce::String(k + 1); break; }
        if (t.right.isEmpty()) t.right = o == ByLength && lengthOf(*e) > 0 ? juce::String(lengthOf(*e)) + " MS" : e->folder;
        a.v.push_back(std::move(t));
    }
    const int n = (int) a.v.size(), h = list->getHeight();
    a.rowH = juce::jmax(36, h / juce::jmax(1, juce::roundToInt((float) h / 36.0f)));   // (as many whole ones as go in)
    said = l->serial == 0 ? juce::String("BEING READ") : n == whole ? juce::String(whole) : juce::String(n) + " OF " + juce::String(whole);
    const auto what = at == KickLib ? "KICK" : at == DrumLib ? DRUM[drum() - 1] : at == PatLib ? "PATTERN" : "PRESET";
    if (whole == 0) empty = { "NO " + juce::String(what) + " KEPT YET", juce::String(at == Presets ? "A preset is the whole project. MENU, SAVE AS A PRESET makes one." : "KEEP, over the picture, puts the one in hand here, for every project.") , "Files and folders can be dropped here too." };
    else if (starred && q.words.isEmpty() && tags.isEmpty()) empty = { "NONE HAS A STAR YET", "The star at the end of a line gives it one." };
    else empty = { "NOTHING ANSWERS " + (q.words.isEmpty() ? tags.joinIntoString(" + ") : "\"" + q.words.toUpperCase() + "\""), tags.isEmpty() && ! starred ? "A part of its name, a tag of yours, a word like LONG or RUMBLE." : "Fewer tags lit, or fewer letters, find more." };
    v.push_back(std::move(a));
}
void Shelf::rest(std::vector<Section>& v)
{
    Section a;
    if (at == Effects) {
        const auto* e = c.x.effects(fxSlot(0));
        if (e == nullptr) { c.x.whenListed(fxSlot(0), 4, [me = juce::Component::SafePointer<Shelf>(this)] { if (me != nullptr && me->at == Effects) me->fill(true); }); empty = { "BEING READ" }; return; }
        a.style = FxRow, a.rowH = juce::jlimit(26, 44, (list->getHeight() - 26) / juce::jmax(1, e->v.size() - 1));
        for (int i = 0; i < e->v.size(); ++i) {
            if (e->v[i] == "EMPTY") continue;
            Thing t;
            t.kind = Thing::Effect, t.n = i, t.name = e->v[i];
            juce::StringArray in;
            for (int k = 0; k < 4; ++k) if (c.x.effect(fxSlot(k)) == i) in.add(juce::String(k + 1));
            t.right = ! in.isEmpty() ? "IN FX " + in.joinIntoString(", ") : juce::String();
            // (in none: what it works on)
            static const char* const ON[][2] = { { "FILTER", "CUTOFF" }, { "CRUNCH", "BITS" }, { "DRIVE", "GAIN" }, { "PUNCH", "THE HITS" }, { "FLANGER", "RATE" }, { "RING MOD", "FREQ" },
                                                 { "TREMOLO", "ON THE TEMPO" }, { "REVERB", "SIZE" }, { "DELAY", "ON THE TEMPO" }, { "EQ", "THREE BANDS" }, { "TAPE", "WARMTH" }, { "COMP", "THREE BANDS" },
                                                 { "CLIP", "KNEE" } };
            t.empty = in.isEmpty();
            if (t.empty) for (auto& o : ON) if (t.name == o[0]) t.right = o[1];
            a.v.push_back(t);
        }
        Section b;
        b.title = "DRAG ONE ONTO FX 1 TO FX 4", b.titleH = 24;
        v.push_back(std::move(a)), v.push_back(std::move(b));
        return;
    }
    a.style = PatRow, a.cols = 2, a.rowH = tall() ? 44 : 40;
    juce::StringArray seq;
    seqPlaces(c, seq);
    if (kickNames.isEmpty()) readKicks();
    const auto brk = c.proc.breaks();
    for (int p = 0; p < 64; ++p) {
        Thing t;
        t.kind = Thing::Pattern, t.n = p, t.name = "P" + juce::String(p + 1);
        const auto* b = c.x.pats[p];
        t.empty = ! XModel::written(b);
        const auto* o = c.x.owns[p];
        juce::StringArray w;
        if (o[0]) w.add("KICK " + juce::String((int) o[0]));
        if (o[1] && o[1] <= brk.size()) w.add(brk[(size_t) o[1] - 1].name);
        if (o[2]) w.add(o[2] == 255 ? "THE BREAK" : "BRK SEQ");
        t.right = w.joinIntoString(", ");
        t.fm1 = markOf(1, p);
        uint32_t sum = 17;
        for (int i = 0; i < 40; ++i) sum = sum * 31u + b[i];
        t.crc[0] = sum;
        a.v.push_back(std::move(t));
    }
    v.push_back(std::move(a));
}

// ================ in hand, on its way ================
bool Shelf::inHand(const Thing& t) const
{
    const auto& m = c.x.m;
    switch (t.kind) {
    case Thing::Kick: return t.n == m.kslot - 1;
    case Thing::Kit: return kitUse(t.n) == 7u;
    case Thing::Piece: return t.name == c.x.val(XModel::ad(2, 11, drum()), 0);
    case Thing::Break: return t.name == c.x.heardBrk;
    case Thing::Seq: return t.n == (c.x.bseq.off ? 0 : c.x.bseq.at);
    case Thing::Pattern: return t.n == c.x.seq.pat;
    case Thing::Kept:
        if (t.e == nullptr) return false;
        if (t.e->kind == LibSound::Kick) return m.kslot > 0 && (t.e->mems >> (m.kslot - 1) & 1u) != 0;
        if (t.e->kind == LibSound::Pattern) return (t.e->mems >> (c.x.seq.pat & 63) & 1u) != 0;
        return t.e->kind == LibSound::Drum && t.e->crc != 0 && t.e->crc == drumCrc[t.e->sub];
    default: return false;
    }
}
bool Shelf::waits(const Thing& t) const { return t.kind == Thing::Break ? t.name == coming() : t.kind == Thing::Seq ? c.x.bseq.next == t.n && c.x.bseq.at != t.n : t.kind == Thing::Pattern && c.x.seq.next == t.n; }

// ================ taken ================
std::function<void(bool, const juce::String&)> Shelf::answer()
{
    return [me = juce::Component::SafePointer<Shelf>(this)](bool ok, const juce::String& s) { if (me != nullptr) { if (s.isNotEmpty()) me->c.go.say(s, ok ? Tone::Good : Tone::Bad); me->head(); } };
}
void Shelf::put(const LibSound& s, int memory)
{
    // what goes in, where, in the place of what
    juce::String was, where;
    if (s.kind == LibSound::Kick) { const int k = memory < 0 ? juce::jmax(0, c.x.m.kslot - 1) : memory; readKicks(); was = kickName(k), where = "KICK " + juce::String(k + 1); }
    else if (s.kind == LibSound::Pattern) { const int p = memory < 0 ? c.x.seq.pat & 63 : memory; where = "P" + juce::String(p + 1), was = "WHAT IT HAD"; }
    else where = DRUM[s.sub], was = memory < 0 ? c.x.val(XModel::ad(2, 11, s.sub + 1), 0) : juce::String();
    if (! putSound(c, s, memory)) { c.go.say(s.name + " CAN'T GO THERE", Tone::Bad); return; }
    c.go.say(s.name + " IS IN " + where + (was.isNotEmpty() && was != s.name ? " IN PLACE OF " + was + ". UNDO BRINGS IT BACK" : juce::String()), Tone::Good);
}
// what is taken will be heard by itself: it plays, and the pattern has a step of it (with none, a click would be silent)
bool Shelf::plays(int lane) const
{
    if (! c.x.beat.playing) return false;
    for (int b = 0; b < juce::jlimit(1, 4, c.x.seq.bars[lane]); ++b) if (c.x.seq.mask[lane][b] != 0) return true;
    return false;
}
void Shelf::take(const Thing& t, juce::Component& over)
{
    heard = false;
    switch (t.kind) {
    case Thing::Kick:
        hand.kind = againstFm1 ? hand.kind : Hand::Kick, hand.n = t.n, hand.sub = 0;
        c.go.take({ Hand::Kick, t.n, 0, hand.kind == Hand::Kick ? hand.group : juce::String() });
        if (! plays(0)) c.proc.hear(0);
        break;
    case Thing::Kit:
        kitTo(c, t.n);
        if (! plays(drum())) c.proc.hear(drum());
        break;
    case Thing::Piece:
        c.x.setText(XModel::ad(2, 11, drum()), 0, t.name);
        if (! plays(drum())) c.proc.hear(drum());
        break;
    case Thing::Kept: {
        last = t.e;
        if (onEntry) onEntry(t.e);
        if (t.e->kind == LibSound::Preset) {
            c.go.ask(over, "OPEN " + t.name + "?", "The whole project becomes this preset: its kicks, its patterns, its mix. UNDO brings back what is there now.", { "OPEN IT", "LEAVE IT" },
                     [me = juce::Component::SafePointer<Shelf>(this), e = t.e](int i) { if (me != nullptr && i == 0) me->c.proc.library->openPreset(*e, me->answer()); });
            break;
        }
        put(c.proc.library->sound(*t.e), -1);
        if (const int l = t.e->kind == LibSound::Kick ? 0 : t.e->sub + 1; t.e->kind != LibSound::Pattern && ! plays(l)) c.proc.hear(l);
        break;
    }
    case Thing::Break:
        if (t.name != juce::String(c.x.m.brk)) c.proc.breakGo(t.n);
        if (hand.kind != Hand::Break && hand.kind != Hand::BrkSeq) hand.kind = Hand::Break;
        if (hand.kind == Hand::Break) c.go.take(hand);
        break;
    case Thing::File: ownFile(t.file); break;
    case Thing::Seq: {
        enum { BP = 41, CHAINS = 57 };
        seqTo(c, t.n);
        hand.kind = Hand::BrkSeq, hand.n = t.n >= BP && t.n < CHAINS ? t.n - BP : -1, hand.sub = 0;
        c.go.take(hand);
        break;
    }
    case Thing::Effect: {
        int free = -1, there = -1;
        for (int k = 3; k >= 0; --k) { const int e = c.x.effect(fxSlot(k)); if (e == t.n) there = k; if (e == 0) free = k; }
        if (there >= 0) { c.go.group("FX " + juce::String(there + 1)); c.go.say(t.name + " IS IN FX " + juce::String(there + 1)); }
        else if (free < 0) c.go.say("THE FOUR ARE TAKEN: DRAG " + t.name + " ONTO THE ONE IT REPLACES", Tone::Bad);
        else { c.x.setEffect(fxSlot(free), t.n); c.go.say(t.name + " IS IN FX " + juce::String(free + 1), Tone::Good); }
        break;
    }
    case Thing::Pattern:
        c.go.take({ Hand::Pattern, t.n, 0, {} });
        if (t.n != c.x.seq.pat) c.proc.step(5, t.n, 0, 0, 0);
        break;
    }
    list->again();
}

// ================ heard, not taken ================
bool Shelf::listens(const Thing& t) const
{
    return t.kind == Thing::Kick || t.kind == Thing::Kit || t.kind == Thing::Break || (t.kind == Thing::Kept && t.e != nullptr && t.e->kind != LibSound::Preset);
}
bool Shelf::listen(const Thing& t)
{
    LibSound s;
    if (t.kind == Thing::Kick) s = soundOf(c, -1, t.n);
    else if (t.kind == Thing::Kit) { const int d = drum() - 1; s.kind = LibSound::Drum, s.sub = d, s.name = t.name; if (t.block[d] != nullptr) s.block = *t.block[d]; }
    else if (t.kind == Thing::Break) s.kind = LibSound::Break, s.sub = t.n, s.name = t.name;
    else if (t.kind == Thing::Kept && t.e != nullptr) { s = c.proc.library->sound(*t.e); last = t.e; if (onEntry) onEntry(t.e); }
    else return false;
    return heard = c.proc.library->listen(s);
}
void Shelf::leave() { if (std::exchange(heard, false)) c.proc.library->leave(); }

// ================ its acts ================
void Shelf::star(const Thing& t) { if (t.e != nullptr) c.proc.library->star(*t.e, ! t.e->star); }
void Shelf::rename(const Thing& t, juce::Component& over)
{
    auto me = juce::Component::SafePointer<Shelf>(this);
    if (t.kind == Thing::Kick) c.go.rename(over, kickName(t.n), [me, k = t.n](juce::String s) { if (me != nullptr) { me->c.proc.library->setName(LibSound::Kick, k, s); me->fill(true); } });
    else if (t.kind == Thing::Kept && t.e != nullptr) c.go.rename(over, t.name, [me, e = t.e](juce::String s) { if (me != nullptr) me->c.proc.library->rename(*e, s); });
}
void Shelf::keep(int kind, int sub, int memory, const juce::String& name, juce::Component& over)
{
    c.go.rename(over, name, [me = juce::Component::SafePointer<Shelf>(this), kind, sub, memory](juce::String s) { if (me != nullptr) me->c.proc.library->keepFrom(kind, sub, memory, s, me->answer()); });
}
MenuAsk Shelf::acts(const Thing& t, juce::Component& over)
{
    MenuAsk a;
    auto* o = &over;                                 // (a cell: it lives as long as the list)
    auto& lib = *c.proc.library;
    a.title = t.kind == Thing::Kick ? "KICK " + juce::String(t.n + 1) + ": " + t.name : t.kind == Thing::Kit ? "KIT " + juce::String(t.n + 1) : t.name;
    auto places = [&](std::function<void(int)> f) {
        std::vector<Item> v;
        if (kickNames.isEmpty()) readKicks();
        for (int k = 0; k < 20; ++k) v.push_back({ .text = juce::String(k + 1) + "  " + kickName(k), .act = [f, k] { f(k); }, .on = k == c.x.m.kslot - 1 });
        return v;
    };
    if (t.kind == Thing::Kick) {
        const bool can = clip().there() && clip().kind == LibSound::Kick;
        a.head = { { .text = "COPY", .act = [this, k = t.n] { copySound(c, -1, k); c.go.say(kickName(k) + " COPIED"); } },
                   { .text = "PASTE", .act = [this, k = t.n] { put(clip(), k); }, .dim = ! can, .why = "NO KICK IS COPIED YET" } };
        a.items.push_back({ .text = "KEEP IT IN THE LIBRARY", .act = [this, k = t.n, o] { keep(LibSound::Kick, 0, k, kickName(k), *o); } });
        a.items.push_back({ .text = "RENAME", .right = "DOUBLE CLICK", .act = [this, t, o] { rename(t, *o); } });
        a.items.push_back({ .text = "COPY AS TEXT", .act = [this, k = t.n] { juce::SystemClipboard::copyTextToClipboard(Library::toText(soundOf(c, -1, k))); c.go.say("A LINE OF TEXT TO SEND, TO PASTE IN A CHAT OR A MAIL", Tone::Good); } });
    } else if (t.kind == Thing::Kit) {
        for (int j = 0; j < 3; ++j) {
            const bool can = clip().there() && clip().kind == LibSound::Drum && clip().sub == j;
            Item i { .text = DRUM[j], .right = juce::StringArray::fromTokens(t.right, ",", "")[j].trim(), .c = j == 0 ? Role::snare : j == 1 ? Role::hat : Role::clap };
            i.sub.push_back({ .text = "TAKE IT ALONE", .act = [this, j, n = t.n] { kitTo(c, n, j + 1); } });
            i.sub.push_back({ .text = "COPY", .act = [this, j, n = t.n] { copySound(c, j, n); c.go.say(clip().name + " COPIED"); } });
            i.sub.push_back({ .text = "PASTE", .act = [this, n = t.n] { put(clip(), n); }, .dim = ! can, .why = "NO " + juce::String(DRUM[j]) + " IS COPIED YET" });
            i.sub.push_back({ .text = "KEEP IT IN THE LIBRARY", .act = [this, j, n = t.n, w = i.right, o] { keep(LibSound::Drum, j, n, w, *o); } });
            a.items.push_back(std::move(i));
        }
    } else if (t.kind == Thing::Break) {
        const auto pl = c.proc.playlist();
        if (at == Playlist) {
            a.items.push_back({ .text = "TAKE IT OUT OF THE PLAYLIST", .act = [this, n = t.name] { auto q = c.proc.playlist(); q.removeString(n); c.proc.setPlaylist(q); fill(true); } });
            a.items.push_back({ .text = "EMPTY THE PLAYLIST", .act = [this, pl] { c.proc.setPlaylist({}); fill(true); }, .rule = true });
        } else if (pl.contains(t.name)) a.items.push_back({ .text = "OUT OF THE PLAYLIST", .act = [this, n = t.name] { auto q = c.proc.playlist(); q.removeString(n); c.proc.setPlaylist(q); c.go.say(n + " IS OUT OF THE PLAYLIST"); } });
        else a.items.push_back({ .text = "TO THE PLAYLIST", .act = [this, n = t.name] { auto q = c.proc.playlist(); q.add(n); c.proc.setPlaylist(q); c.go.say(n + " IS NUMBER " + juce::String(q.size()) + " OF THE PLAYLIST", Tone::Good); } });
        a.items.push_back({ .text = "THIS PATTERN'S OWN", .right = "P" + juce::String(c.x.seq.pat + 1), .act = [this, b = t.n] { LibSound s; s.kind = LibSound::Break, s.sub = b, s.name = c.proc.breaks()[(size_t) b].name; if (c.proc.library->take(s, c.x.seq.pat & 63)) c.go.say("P" + juce::String(c.x.seq.pat + 1) + " BRINGS " + s.name, Tone::Good); } });
        if (t.stars) a.items.push_back({ .text = t.star ? "NO STAR" : "A STAR", .act = [this, t] { star(t); } });
        if (at == Mine) a.items.push_back({ .text = "TAKE IT OUT OF THE PROJECT", .act = [this, b = t.n] { c.proc.ownBreaks->takeOut(b, [f = answer(), me = juce::Component::SafePointer<Shelf>(this)](bool ok, int, const juce::String& s) { f(ok, s); if (me != nullptr) me->fill(true); }); }, .rule = true });
    } else if (t.kind == Thing::File) {
        a.items.push_back({ .text = "PUT IT IN THE PROJECT", .act = [this, f = t.file] { ownFile(f); } });
        a.items.push_back({ .text = "SHOW THE FILE", .act = [f = t.file] { f.revealToUser(); } });
    } else if (t.kind == Thing::Kept && t.e != nullptr) {
        const auto e = t.e;
        if (e->kind == LibSound::Kick || e->kind == LibSound::Drum) a.head.push_back({ .text = "COPY", .act = [this, e] { copySound(c.proc.library->sound(*e)); c.go.say(e->name + " COPIED"); } });
        if (e->kind == LibSound::Kick) a.items.push_back({ .text = "INTO A PLACE OF THE TWENTY", .sub = places([this, e](int k) { put(c.proc.library->sound(*e), k); }) });
        a.items.push_back({ .text = e->star ? "NO STAR" : "A STAR", .act = [this, t] { star(t); } });
        a.items.push_back({ .text = "RENAME", .right = "DOUBLE CLICK", .act = [this, t, o] { rename(t, *o); } });
        // its tags: those there are, to put and to take; one more, written
        Item g { .text = "TAGS", .right = e->tags.joinIntoString(", ") };
        juce::StringArray known = Library::tags(*lib.list());
        for (auto& w : known) g.sub.push_back({ .text = w, .act = [this, e, w] { auto q = e->tags; if (q.contains(w, true)) q.removeString(w, true); else q.add(w); c.proc.library->tag(*e, q); }, .on = e->tags.contains(w, true) });
        g.sub.push_back({ .text = "ANOTHER ONE", .act = [this, e, o] { c.go.rename(*o, "HARD", [this, e](juce::String s) { auto q = e->tags; q.addTokens(s, ",", ""); c.proc.library->tag(*e, q); }); }, .rule = ! known.isEmpty() });
        a.items.push_back(std::move(g));
        if (e->block != nullptr && e->kind != LibSound::Preset) a.items.push_back({ .text = "COPY AS TEXT", .act = [this, e] { juce::SystemClipboard::copyTextToClipboard(Library::toText(c.proc.library->sound(*e))); c.go.say("A LINE OF TEXT TO SEND, TO PASTE IN A CHAT OR A MAIL", Tone::Good); } });
        const bool file = (e->where & LibEntry::InFile) != 0;
        const auto why = (e->where & LibEntry::Factory) != 0 ? "THE PLUGIN COMES WITH IT: IT IS NOT A FILE" : "IT IS IN THIS PROJECT ALONE: KEEP IT FIRST";
        a.items.push_back({ .text = "SHOW THE FILE", .act = [e] { e->file.revealToUser(); }, .dim = ! file, .why = why, .rule = true });
        a.items.push_back({ .text = "TAKE IT OUT OF THE LIBRARY", .act = [this, e] { c.proc.library->takeOut(*e, answer()); }, .dim = ! file, .why = why });
    } else if (t.kind == Thing::Effect) {
        for (int k = 0; k < 4; ++k) a.items.push_back({ .text = "INTO FX " + juce::String(k + 1), .right = c.x.val(fxSlot(k), 0), .act = [this, k, n = t.n] { c.x.setEffect(fxSlot(k), n); }, .on = c.x.effect(fxSlot(k)) == t.n });
    } else if (t.kind == Thing::Seq) {
        a.items.push_back({ .text = "THIS PATTERN'S OWN", .right = "P" + juce::String(c.x.seq.pat + 1), .act = [this, t] { Cell q(*this); const auto k = cargo(t, q); if (k.index >= 0) { c.proc.hand("P" + juce::String(c.x.seq.pat + 1) + " BRINGS " + t.name, [p = c.x.seq.pat, v = k.index + 1](Core& x) { return x.patOwn(p, 2, v) != 0; }); c.go.say("P" + juce::String(c.x.seq.pat + 1) + " BRINGS " + k.name, Tone::Good); } } });
    } else if (t.kind == Thing::Pattern) {
        a.items.push_back({ .text = "KEEP IT IN THE LIBRARY", .act = [this, p = t.n, o] { keep(LibSound::Pattern, 0, p, c.proc.library->proposed(LibSound::Pattern, p), *o); }, .dim = t.empty, .why = "THIS PATTERN IS EMPTY" });
    }
    if (searches() && t.kind != Thing::Break) a.items.push_back({ .text = "IMPORT FILES, A FOLDER", .act = [this] { import(); }, .rule = true });
    return a;
}
void Shelf::menuHere(juce::Point<int> p)
{
    if (! searches()) return;
    MenuAsk a;
    a.items.push_back({ .text = "IMPORT FILES, A FOLDER", .act = [this] { import(); } });
    a.items.push_back({ .text = "SHOW THE LIBRARY'S FOLDER", .act = [this] { folder(); } });
    const auto back0 = c.proc.library->takenOut();
    if (tagsHere() && back0.isNotEmpty()) a.items.push_back({ .text = "PUT BACK " + back0, .act = [this] { c.proc.library->putBack(answer()); }, .rule = true });
    Menu::open(*list, juce::Rectangle<int>(p.x, p.y, 1, 1), std::move(a), &c.help);
}
Help Shelf::help(const Thing& t) const
{
    Help h;
    h.name = t.name;
    const bool plays = c.x.beat.playing != 0;
    const juce::String hold = "HOLD THE RIGHT BUTTON";
    switch (t.kind) {
    case Thing::Kick:
        h.name = "KICK " + juce::String(t.n + 1) + ": " + t.name;
        h.sentence = this->plays(0) ? "A click: it plays from the next hit." : "A click: it is in hand, and heard.";
        if (t.fm1 != 0) h.value = t.fm1 == 2 ? "CHANGED ON THE FM-1" : "NOT WHAT THE FM-1 HAS"; else if (t.changed) h.value = "CHANGED, NOT KEPT";
        h.key = { "CARRY", "ONTO A PLACE, A PATTERN", hold, "HEARD, NOT TAKEN" };
        break;
    case Thing::Kit: h.name = "KIT " + juce::String(t.n + 1), h.value = t.right, h.sentence = "Its snare, its hat and its clap, together."; h.key = { "RIGHT CLICK", "ONE OF THEM ALONE" }; break;
    case Thing::Piece: h.sentence = "The " + juce::String(DRUM[drum() - 1]).toLowerCase() + " is cut out of the break in hand, and follows it."; break;
    case Thing::Kept:
        h.value = t.e != nullptr ? t.e->facts : juce::String();
        if (t.e != nullptr && t.e->kind == LibSound::Preset) { h.value.clear(); h.sentence = "The whole project as it was saved: it asks before it opens."; break; }
        h.sentence = "A click: in place of the one in hand, and UNDO brings that back.";
        h.key = { "CARRY", "ONTO A PLACE", hold, "HEARD, NOT TAKEN" };
        break;
    case Thing::Break: {
        const auto all = c.proc.breaks();
        if (t.n >= 0 && t.n < (int) all.size()) h.value = all[(size_t) t.n].title.isNotEmpty() ? all[(size_t) t.n].title : all[(size_t) t.n].cat;
        h.sentence = waits(t) ? "It comes in at the loop's end." : plays ? "A click: it comes in at the loop's end." : "A click: it is in hand.";
        h.key = { "CARRY", "ONTO A PATTERN: ITS OWN", hold, "HEARD, NOT TAKEN" };
        break;
    }
    case Thing::File: h.sentence = "Kept from another project. A click puts it in this one."; h.value = t.file.getFileName(); break;
    case Thing::Seq: h.name = "BRK SEQ: " + t.name, h.sentence = t.n == 0 ? "The break plays as it was recorded." : plays ? "A click: it cuts the break from the bar's end." : "A click: it cuts the break."; h.key = { "CARRY", "ONTO A PATTERN: ITS OWN" }; break;
    case Thing::Effect: h.sentence = "A click puts it in the first free place."; h.value = t.empty ? juce::String() : t.right; h.key = { "CARRY", "ONTO FX 1 TO FX 4" }; break;
    case Thing::Pattern: h.name = "PATTERN " + juce::String(t.n + 1), h.value = t.empty ? juce::String("EMPTY") : t.right, h.sentence = plays ? "A click: it plays from the loop's end." : "A click: it is in hand."; h.key = { "RIGHT CLICK", "KEEP IT" }; break;
    }
    return h;
}

// ================ carried, let go ================
Cargo Shelf::cargo(const Thing& t, Cell& cell)
{
    Cargo k;
    switch (t.kind) {
    case Thing::Kick: k.kind = Cargo::Kick, k.index = t.n, k.name = kickName(t.n); break;
    case Thing::Kept: if (t.e != nullptr) { k = carried(c, *t.e); last = t.e; if (onEntry) onEntry(t.e); } break;
    case Thing::Break: k.kind = Cargo::Break, k.from = Cargo::Here, k.index = t.n, k.name = t.name; break;
    case Thing::Effect: k.kind = Cargo::Effect, k.from = Cargo::Shelf, k.index = t.n, k.name = t.name; break;
    case Thing::Pattern: k.kind = Cargo::Pattern, k.index = t.n, k.name = t.name; break;
    case Thing::Seq: {
        // (a pattern's own BRK SEQ goes by another number than its place among them: asked to the core once, by name)
        static juce::StringArray own[2];
        auto& l = own[c.proc.ownEdition() ? 1 : 0];
        if (l.isEmpty()) c.proc.silent(false, [&](Core& q) {
            std::vector<uint8_t> b(q.patSize());
            lb_patinfo_t o;
            for (int v = 1; v < 255 && q.patOwn(63, 2, v); ++v) l.add(q.patRead(nullptr, 0, 63, b.data()) && q.patInfo(b.data(), &o) ? bare(o.bseqname) : juce::String(v));
            q.patOwn(63, 2, 0);
        });
        juce::StringArray n;
        seqPlaces(c, n);
        k.index = t.n == 0 ? 254 : l.indexOf(n[t.n]);
        if (k.index >= 0) k.kind = Cargo::BrkSeq, k.name = n[t.n];
        break;
    }
    default: break;                                  // (a kit is three sounds: each is carried from the ready ones)
    }
    if (k.kind != Cargo::Nothing) k.scale = 2.0f, k.picture = cell.ghost(2.0f);
    return k;
}
bool Shelf::takes(const Thing& t, const Cargo& k) const
{
    if (t.kind == Thing::Kick) return k.kind == Cargo::Kick && (k.from == Cargo::Here ? k.index >= 0 && k.index != t.n : k.block != nullptr);
    if (t.kind == Thing::Kit) return k.kind == Cargo::Drum && k.block != nullptr;
    if (t.kind == Thing::Break && at == Playlist) return k.kind == Cargo::Break && k.name != t.name;
    if (t.kind == Thing::Pattern) return (k.from == Cargo::Here && (k.kind == Cargo::Kick || k.kind == Cargo::Break || k.kind == Cargo::BrkSeq) && k.index >= 0) || (k.kind == Cargo::Pattern && (k.from == Cargo::Here ? k.index != t.n : k.block != nullptr));
    return false;
}
juce::String Shelf::would(const Thing& t, const Cargo& k) const
{
    if (t.kind == Thing::Kick) return "Let go: " + k.name + " is KICK " + juce::String(t.n + 1) + ", in place of " + t.name + ".";
    if (t.kind == Thing::Kit) return "Let go: " + k.name + " is the " + juce::String(DRUM[k.sub]).toLowerCase() + " of KIT " + juce::String(t.n + 1) + ", in place of " + juce::StringArray::fromTokens(t.right, ",", "")[k.sub].trim() + ".";
    if (t.kind == Thing::Break) return "Let go: " + k.name + " comes before " + t.name + ".";
    if (k.kind == Cargo::Pattern) return "Let go: " + k.name + " is copied to " + t.name + (t.empty ? "." : ", in place of what is there.");
    return "Let go: " + t.name + " brings " + k.name + " with it.";
}
void Shelf::given(const Thing& t, const Cargo& k)
{
    if (t.kind == Thing::Kick) {
        LibSound s;
        if (k.from == Cargo::Here) s = soundOf(c, -1, k.index); else { s.kind = LibSound::Kick, s.name = k.name; s.block = *k.block; }
        put(s, t.n);
    } else if (t.kind == Thing::Kit) { LibSound s; s.kind = LibSound::Drum, s.sub = k.sub, s.name = k.name, s.block = *k.block; put(s, t.n); }
    else if (t.kind == Thing::Break) {
        auto q = c.proc.playlist();
        q.removeString(k.name);
        q.insert(juce::jmax(0, q.indexOf(t.name)), k.name);
        c.proc.setPlaylist(q);
        fill(true);
    } else if (t.kind == Thing::Pattern) {
        const int p = t.n;
        if (k.kind == Cargo::Pattern) {
            juce::MemoryBlock b;
            if (k.from != Cargo::Here) b = *k.block;
            else c.proc.silent(false, [&](Core& x) { b.setSize(x.patSize()); if (! x.patRead(nullptr, 0, k.index, static_cast<uint8_t*>(b.getData()))) b.reset(); });
            if (! b.isEmpty() && c.proc.hand(k.name + " TO " + t.name, [&](Core& x) { return x.patPut(p, static_cast<const uint8_t*>(b.getData())) != 0; })) c.go.say(k.name + " IS COPIED TO " + t.name, Tone::Good);
        } else {
            const int what = k.kind == Cargo::Kick ? 0 : k.kind == Cargo::Break ? 1 : 2;
            if (c.proc.hand(t.name + " BRINGS " + k.name, [p, what, v = k.index + 1](Core& x) { return x.patOwn(p, what, v) != 0; })) c.go.say(t.name + " BRINGS " + k.name, Tone::Good);
        }
    }
}
bool Shelf::takesHere(const Cargo& k) const
{
    if (at == Playlist) return k.kind == Cargo::Break;
    if (at == KickLib) return k.kind == Cargo::Kick && (k.from == Cargo::Here ? k.index >= 0 : k.from == Cargo::OnFm1 && k.block != nullptr);
    if (at == PatLib) return k.kind == Cargo::Pattern && (k.from == Cargo::Here ? k.index >= 0 : k.from == Cargo::OnFm1 && k.block != nullptr);
    if (at == DrumLib) return k.kind == Cargo::Drum && k.from == Cargo::Here;
    return false;
}
juce::String Shelf::wouldHere(const Cargo& k) const { return at == Playlist ? "Let go: " + k.name + " is the last of the playlist." : "Let go: " + k.name + " is kept in the library."; }
void Shelf::givenHere(const Cargo& k)
{
    if (at == Playlist) { auto q = c.proc.playlist(); q.removeString(k.name); q.add(k.name); c.proc.setPlaylist(q); fill(true); return; }
    if (k.block != nullptr) { LibSound s; s.kind = kindHere(), s.sub = k.sub, s.name = k.name, s.block = *k.block; c.proc.library->keep(s, {}, answer()); }
    else c.proc.library->keepFrom(kindHere(), k.sub, at == DrumLib ? -1 : k.index, {}, answer());
}

// ================ files ================
bool Shelf::isInterestedInFileDrag(const juce::StringArray& f) { for (auto& p : f) if (Library::brings(juce::File(p)) || OwnBreaks::reads(p)) return true; return false; }
void Shelf::filesDropped(const juce::StringArray& f, int, int)
{
    dropping = false;
    repaint();
    juce::StringArray ours;
    for (auto& p : f) {
        const juce::File q(p);
        if (Library::brings(q)) ours.add(p);
        else if (OwnBreaks::reads(p)) ownFile(q);
        else c.go.say(q.getFileName() + " IS NOT A SOUND THIS PLUGIN READS", Tone::Bad);
    }
    if (! ours.isEmpty()) c.proc.library->bring(ours, answer());
}
void Shelf::import()
{
    chooser = std::make_unique<juce::FileChooser>("Sounds to bring into the library", juce::File::getSpecialLocation(juce::File::userDocumentsDirectory));
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::canSelectDirectories | juce::FileBrowserComponent::canSelectMultipleItems,
                         [me = juce::Component::SafePointer<Shelf>(this)](const juce::FileChooser& fc) { juce::StringArray f; for (auto& q : fc.getResults()) f.add(q.getFullPathName()); if (me != nullptr && ! f.isEmpty()) me->filesDropped(f, 0, 0); });
}
void Shelf::folder()
{
    const auto d = at == Breaks || at == Mine ? OwnBreaks::folder() : at == DrumLib ? Fm1Desk::home().getChildFile("Drums") : at == PatLib ? Fm1Desk::home().getChildFile("Patterns") : at == Presets ? Fm1Desk::home().getChildFile("Presets") : Fm1Desk::kicks();
    if (d.createDirectory().wasOk()) d.revealToUser();
}
// a sound file: read, cut, in the project, in hand; or shown first by whoever wants to (onDraft)
void Shelf::ownFile(const juce::File& f)
{
    const int id = c.proc.ownBreaks->drop(f);
    c.go.say(f.getFileName() + " IS BEING READ");
    if (onDraft) onDraft(id); else poll(id);
}
void Shelf::poll(int id)
{
    juce::Timer::callAfterDelay(60, [me = juce::Component::SafePointer<Shelf>(this), id] {
        if (me == nullptr) return;
        auto& own = *me->c.proc.ownBreaks;
        uint32_t s = 0;
        OwnBreaks::Draft d;
        if (! own.draftIfNew(id, s, d)) return;
        if (d.state == OwnBreaks::Draft::Reading) { me->poll(id); return; }
        if (d.state == OwnBreaks::Draft::Refused) { me->c.go.say(d.file + ": " + d.say, Tone::Bad); own.close(id); return; }
        own.add(id, [me, id](bool ok, int number, const juce::String& say) {
            if (me == nullptr) return;
            me->c.proc.ownBreaks->close(id);
            me->c.go.say(say, ok ? Tone::Good : Tone::Bad);
            if (! ok) return;
            me->c.proc.breakGo(number);
            me->fill(true);
        });
    });
}

// ================ the order, the tags ================
Shelf::Order Shelf::order() const { return (Order) ui::settings().getUserSettings()->getIntValue(at == Breaks ? "oneBreaksBy" : "oneSoundsBy", at == Breaks ? AsTheyCome : ByName); }
void Shelf::order(Order o) { ui::settings().getUserSettings()->setValue(at == Breaks ? "oneBreaksBy" : "oneSoundsBy", (int) o); fill(false); if (onFilter) onFilter(); }
void Shelf::tagged(const juce::StringArray& t) { tags = t; head(); fill(false); if (onFilter) onFilter(); }
} // namespace win
