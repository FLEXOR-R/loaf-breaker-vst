#include "Fm1Desk.h"
#include "PluginProcessor.h"
#include "Fm1State.h"

juce::File Fm1Desk::homeAt;
juce::File Fm1Desk::home()
{
    return homeAt != juce::File() ? homeAt : juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("LOAF BREAKER");
}

juce::String Fm1Desk::name(const lb_list_t& l, int kind, int i)
{
    if (kind == 0) return juce::String(l.kick[i]);
    if (kind == 1) return l.pat[i] == 2 ? "NOTES" : "EMPTY";
    if (kind == 3) return {};
    return l.trk[i] ? juce::String(l.trk[i]) + " ITEMS" : "EMPTY";
}

juce::String Fm1Desk::piece(int i)
{
    static const char* const N[LB_PIECES] = { "TEMPO AND SETTINGS", "MIX AND EFFECTS", "DRUMS", "BREAK, ITS KEYS AND SPLITS", "BRK SEQ", "CHAINS", "DROPS", "BLACK KEYS AND KICK KEYS" };
    return i >= 0 && i < LB_PIECES ? N[i] : "";
}

juce::Array<juce::File> Fm1Desk::copies()
{
    auto v = backups().findChildFiles(juce::File::findFiles, false, "FM-1 *.bak");
    std::sort(v.begin(), v.end(), [](const juce::File& a, const juce::File& b) { return a.getFileName().compare(b.getFileName()) > 0; });   // (their names sort as their dates)
    return v;
}

juce::String Fm1Desk::when(const juce::File& copy)
{
    const auto n = copy.getFileNameWithoutExtension().fromFirstOccurrenceOf("FM-1 ", false, false);   // 2026-12-28 18-42-10
    static const char* const MON[12] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
    const int m = n.substring(5, 7).getIntValue();
    if (n.length() < 19 || m < 1 || m > 12) return n;
    return juce::String(n.substring(8, 10).getIntValue()) + " " + MON[m - 1] + " " + n.substring(0, 4) + "   " + n.substring(11, 13) + ":" + n.substring(14, 16);
}

bool Fm1Desk::keep(const juce::MemoryBlock& image)
{
    const auto dir = backups();
    if (image.getSize() == 0 || ! dir.createDirectory()) return false;
    const auto had = copies();
    juce::MemoryBlock b;
    if (! had.isEmpty() && had[0].loadFileAsData(b) && b == image) return true;
    return written(dir.getNonexistentChildFile("FM-1 " + juce::Time::getCurrentTime().formatted("%Y-%m-%d %H-%M-%S"), ".bak", false), image);
}

juce::String Fm1Desk::notKept() { return "No copy of what the FM-1 has could be written in " + backups().getFullPathName() + " (a full disk, a folder locked?). "; }

// ------------------------------------------------------------------------------------------------ what is said ---
void Fm1Desk::tell(const juce::String& t, int pct, bool bad)
{
    text = t;
    percent = pct;
    failed = bad;
    ++serial;
    sendChangeMessage();
}

bool Fm1Desk::begin(bool fm1)
{
    if (working || proc.link.taken()) { tell("One transfer at a time: the last one is not over.", -1, true); return false; }
    working = true;
    withFm1 = fm1;
    opened = proc.fm1State->project();
    return true;
}

// (29 Dec 2026) a DAW opens another project in the same plugin as the FM-1 is read or written: what was asked was of the one before. Nothing of the new one goes
// for it, nothing comes into the new one, and no exchange is remembered that it never had
bool Fm1Desk::elsewhere(bool said)
{
    if (proc.fm1State->project() == opened) return false;
    if (said) ended("Another project was opened here meanwhile: nothing was sent or taken. Look again.", true);
    return true;
}

void Fm1Desk::cancel()
{
    if (working && ! proc.link.cancel()) tell("The question is on the FM-1's screen: HOME there says no.");
}

// ------------------------------------------------------------------------------------------------- the FM-1 --------
void Fm1Desk::took(const juce::MemoryBlock& i, bool isFile)
{
    lb_list_t l {};
    if (! proc.listFm1(&i, l)) { img = nullptr; have1 = {}; return; }
    if (img != nullptr && file != isFile)                    // (another FM-1 altogether: what was planned to go into the first is not for it)
        plan.erase(std::remove_if(plan.begin(), plan.end(), [](const Change& c) { return c.dst == FM1; }), plan.end());
    img = std::make_shared<const juce::MemoryBlock>(i);
    have1 = l;
    file = isFile;
    for (auto& c : plan) if (c.dst == FM1) c.was = name(have1, c.kind, c.to);
}

void Fm1Desk::again(bool stopIt)
{
    if (working || ! order) return;
    stopFirst = stopIt;
    const auto o = order;
    o();
}

void Fm1Desk::same(const std::vector<Change>& v, bool whole)
{
    std::vector<Fm1State::Item> t;
    for (auto& c : v) if (c.kind != 2) t.push_back({ c.kind, c.dst == FM1 ? c.to : c.from, {} });
    if ((whole || ! t.empty()) && ! elsewhere()) proc.fm1State->exchanged(t, whole);
}

void Fm1Desk::fetch(std::function<void()> then, bool toSend)
{
    auto a = alive;
    const Fm1Link::Need need { toSend, toSend && stopFirst };
    stopFirst = false;
    proc.link.fetch([this, a](int pct, const juce::String& t) { if (*a) tell(t, pct); },
                    [this, a, then, toSend](bool ok, const juce::String& t, const juce::MemoryBlock& i) {
                        if (! *a) return;
                        if (! ok) { ended(t, true); return; }
                        took(i, false);
                        if (! have()) { ended("The FM-1 sent something that is not a LOAF BREAKER backup.", true); return; }
                        proc.fm1State->read(img);
                        if (toSend && ! copied) { ended(notKept() + "Nothing was sent.", true); return; }
                        tell(t);
                        then();
                    }, need);
}

// sent, answered on the FM-1, restarted and read back: only then `then`
void Fm1Desk::put(const juce::MemoryBlock& i, const juce::String& after, std::function<void(const juce::String&)> then)
{
    auto a = alive;
    const auto was = img;                                    // (just read, and kept in a file too)
    proc.link.send(i, [this, a](int pct, const juce::String& t) { if (*a) tell(t, pct); },
                   [this, a, after, then, was](bool ok, const juce::String& t, const juce::MemoryBlock& back) {
                       if (! *a) return;
                       using W = Fm1Link::Why;               // (what it had before the last send TAKEN: 29 Dec 2026, one refused, HOME, put what it has now in its place)
                       if (const auto w = proc.link.why(); ok || w == W::NotBack || w == W::NotAsSent) had = was;
                       if (back.getSize()) { took(back, false); if (have()) proc.fm1State->read(img, true); }
                       if (! ok) { ended(t + after, true); return; }
                       then(t);
                   });
}

lb_diff_t Fm1Desk::diff(const juce::MemoryBlock& x, const juce::MemoryBlock& y)
{
    lb_diff_t d { 0xFFFFFu, { 0xFFFFFFFFu, 0xFFFFFFFFu }, 1u };   // (not told: all of it)
    proc.fm1Diff(x, y, d);
    return d;
}

// (29 Dec 2026) an FM-1 on an older firmware (0.9.137, the players' before 1.0) keeps each part of a save up to its own length: what is after it, a kick's
// MOTEUR 2 or its MID EQ, can't be read back from it. `sent` as it can keep it, each part as long as `back`'s: compared whole, one kick sent to such a one was
// "not what was sent: K5. Send it again.", for ever
juce::MemoryBlock Fm1Desk::asItKeeps(const juce::MemoryBlock& sent, const juce::MemoryBlock& back)
{
    const auto *a = static_cast<const uint8_t*>(sent.getData()), *b = static_cast<const uint8_t*>(back.getData());
    const size_t an = sent.getSize(), bn = back.getSize();
    if (an < 20 || bn < 20 || std::memcmp(a + 4, b + 4, 4) != 0) return sent;
    auto two = [](const uint8_t* p) { return (size_t) p[0] | (size_t) p[1] << 8; };
    auto sum = [](const uint8_t* p, size_t n) { uint32_t c = ~0u; while (n--) { c ^= *p++; for (int k = 0; k < 8; ++k) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u))); } return ~c; };
    juce::MemoryBlock o(a, 16);
    size_t i = 16, j = 16;
    bool cut = false;
    for (size_t k = two(a + 6); k > 0; --k) {
        if (i + 8 > an || j + 8 > bn || two(a + i) != two(b + j)) return sent;
        const size_t n = two(a + i + 2), m = two(b + j + 2), w = m > 0 ? juce::jmin(n, m) : n;
        if (i + 8 + n > an) return sent;
        cut = cut || w < n;
        o.append(a + i, 2);
        const uint32_t c = sum(a + i + 8, w);
        const uint8_t h[6] = { (uint8_t) w, (uint8_t) (w >> 8), (uint8_t) c, (uint8_t) (c >> 8), (uint8_t) (c >> 16), (uint8_t) (c >> 24) };
        o.append(h, 6), o.append(a + i + 8, w);
        i += 8 + n, j += 8 + m;
    }
    const uint32_t c = sum(static_cast<const uint8_t*>(o.getData()), o.getSize());
    const uint8_t h[4] = { (uint8_t) c, (uint8_t) (c >> 8), (uint8_t) (c >> 16), (uint8_t) (c >> 24) };
    o.append(h, 4);
    return cut ? o : sent;
}

juce::String Fm1Desk::differs(const juce::MemoryBlock& x, const juce::MemoryBlock& y, uint32_t but)
{
    const auto d = diff(x, y);
    juce::StringArray s;
    for (int i = 0; i < 20; ++i) if (d.kick >> i & 1u) s.add(label(0, i));
    for (int i = 0; i < 64; ++i) if (d.pat[i >> 5] >> (i & 31) & 1u) s.add(label(1, i));
    for (int i = 0; i < LB_PIECES; ++i) if ((d.rest & ~but) >> i & 1u) s.add(label(3, i));
    const int n = s.size();
    if (n > 8) { s.removeRange(7, n - 7); s.add(juce::String(n - 7) + " more"); }
    return s.joinIntoString(", ");
}

void Fm1Desk::read(std::function<void(bool)> then)
{
    if (! begin()) { if (then) then(false); return; }
    readThen = std::move(then);
    order = [this] { read(); };
    fetch([this] { ended((copied ? juce::String("FM-1 read, a dated copy kept.") : "FM-1 read. " + notKept().trimEnd()) + " Listen to its kicks (>), drag what you want from one side to the other.", false); });
}

bool Fm1Desk::open(const juce::File& bak)
{
    juce::MemoryBlock b;
    lb_list_t l {};
    if (working) { begin(); return false; }
    if (! bak.loadFileAsData(b)) { tell("Could not read " + bak.getFileName() + ".", -1, true); return false; }
    if (! proc.listFm1(&b, l)) { tell(bak.getFileName() + " is not a LOAF BREAKER backup.", -1, true); return false; }
    took(b, true);
    tell("Backup open: " + bak.getFileName() + ". The FM-1 side is this file.");
    return true;
}

// ------------------------------------------------------------------------------------------------ the plan ---------
bool Fm1Desk::add(const Change& c)
{
    if (working) { tell(text, percent, failed); return false; }
    if (c.dst != LIB)
        plan.erase(std::remove_if(plan.begin(), plan.end(), [&](const Change& x) { return x.kind == c.kind && x.dst == c.dst && x.to == c.to; }), plan.end());
    plan.push_back(c);
    if (c.src == FM1 && c.img == nullptr) plan.back().img = img;
    return true;
}
bool Fm1Desk::drop(int kind, int dst, int to)
{
    if (working) return false;
    plan.erase(std::remove_if(plan.begin(), plan.end(), [&](const Change& x) { return x.kind == kind && x.dst == dst && x.to == to; }), plan.end());
    return true;
}
bool Fm1Desk::clear()
{
    if (working) return false;
    plan.clear();
    return true;
}

bool Fm1Desk::toBak() const
{
    for (auto& c : plan) if (c.dst == FM1 && have() && file) return true;
    return false;
}

// `on`, an FM-1's backup, with the plan's part for the FM-1 in it; false: why, nothing made
bool Fm1Desk::build(const std::vector<Change>& changes, const juce::MemoryBlock& on, juce::MemoryBlock& out, juce::String& said)
{
    std::vector<lb_pick_t> v;
    std::vector<juce::MemoryBlock> blobs;
    std::vector<uint8_t> to;
    for (auto& c : changes) {
        if (c.dst != FM1) continue;
        if (c.src == VST) v.push_back({ (uint8_t) c.kind, (uint8_t) c.from, (uint8_t) c.to, 0 });
        else if (c.src == LIB) {
            juce::MemoryBlock b;
            if (! c.file.loadFileAsData(b)) { said = c.name + " is not in the library any more: nothing was sent."; return false; }
            blobs.push_back(b);
            to.push_back((uint8_t) c.to);
        }
    }
    out = on;
    if (! v.empty()) {
        juce::MemoryBlock o;
        if (! proc.putFm1(on, v, o, said)) { if (said.isEmpty()) said = "It could not be put together: nothing was sent."; return false; }
        out = o;
    }
    if (! blobs.empty() && ! proc.putKicksFm1(out, blobs, to)) { said = "The library's kicks could not be put in: nothing was sent."; return false; }
    return true;
}

void Fm1Desk::apply(const juce::File& bak)
{
    bool toFm1 = false;
    for (auto& c : plan) toFm1 = toFm1 || c.dst == FM1;
    if (plan.empty()) { tell("Nothing to apply: first drag an item from the left onto a box on the right."); return; }
    if (toFm1 && ! have()) { tell("Read the FM-1 first (or open a .bak backup).", -1, true); return; }
    if (! begin(toFm1 && ! file)) return;
    order = [this, bak] { apply(bak); };
    if (! toFm1) { carry({}); return; }
    if (file) {
        juce::MemoryBlock out;
        juce::String said;
        if (bak == juce::File()) { ended("Not saved. Your plan is still there.", true); return; }
        if (! build(plan, *img, out, said)) { ended(said, true); return; }
        if (! written(bak, out)) { ended("Could not write " + bak.getFileName() + ". Your plan is still there.", true); return; }
        took(out, true);
        carry("Backup saved: " + bak.getFileName() + ".");
        return;
    }
    applyOn(img);                                            // (the FM-1 as the plan was made)
}

void Fm1Desk::applyOn(Image seen)
{
    fetch([this, seen] {
        if (elsewhere(true)) return;
        juce::MemoryBlock out;
        juce::String said;
        if (! build(plan, *img, out, said)) { ended(said, true); return; }
        const auto will = diff(*img, out), moved = diff(*seen, *img);
        const auto sent = [this] {
            std::vector<Change> v;
            for (auto& c : plan) if (c.dst == FM1) v.push_back(c);
            same(v, false);
        };
        if (none(will)) { sent(); carry("The FM-1 has it already."); return; }
        juce::StringArray w;
        for (auto& c : plan)                                 // (a place it is about to write, that somebody wrote since)
            if (c.dst == FM1 && c.kind != 2 && has(moved, c) && has(will, c)) w.addIfNotAlreadyThere(label(c.kind, c.to) + (c.was.isEmpty() ? juce::String() : " is now " + c.was));
        if (! w.isEmpty()) { ended("The FM-1 has changed since " + juce::String(asided ? "you looked: " : "it was read: ") + w.joinIntoString(", ") + (asided ? ". Nothing was sent: look again." : ". Look, then APPLY again."), true); return; }
        put(out, asided ? "" : " Your plan is still there.", [this, sent](const juce::String& t) { sent(); carry(t); });
    }, true);
}

// the library's part, then the VST's: the FM-1's part, if any, is done
void Fm1Desk::carry(const juce::String& first)
{
    juce::StringArray said, bad;
    std::vector<Change> left;
    int kept = 0, in = 0;
    if (elsewhere()) {                                       // (its part for the FM-1 is done, as it was shown; the rest was for the project that isn't here any more)
        plan.erase(std::remove_if(plan.begin(), plan.end(), [](const Change& c) { return c.dst == FM1; }), plan.end());
        ended((first.isEmpty() ? juce::String() : first + " ") + (plan.empty() ? "" : "Another project was opened here meanwhile: nothing was taken into it."), ! plan.empty());
        return;
    }
    if (libTo == juce::File() || ! libTo.isDirectory()) { libTo = kicks(); libTo.createDirectory(); }
    for (auto& c : plan) {                                   // (each a file, named after it; the VST's before they are written over)
        if (c.dst != LIB) continue;
        const auto b = proc.kickRead(c.src == FM1 ? c.img.get() : nullptr, c.from);
        const auto f = libTo.getNonexistentChildFile(juce::File::createLegalFileName(c.name), ".lbkick", true);
        if (b.getSize() && written(f, b)) ++kept;
        else { left.push_back(c); bad.addIfNotAlreadyThere("the library's file could not be written"); }
    }
    std::vector<juce::MemoryBlock> blobs;
    std::vector<uint8_t> to;
    std::vector<Change> lib;
    while (true) {                                           // (the FM-1's: what was picked from one same reading, together)
        std::vector<lb_pick_t> v;
        std::vector<Change> of;
        Image from;
        for (auto& c : plan)
            if (c.dst == VST && c.src == FM1 && c.img != nullptr && (from == nullptr || c.img == from)) {
                from = c.img;
                v.push_back({ (uint8_t) c.kind, (uint8_t) c.from, (uint8_t) c.to, 0 });
                of.push_back(c);
            }
        if (from == nullptr) break;
        juce::String rep;
        if (proc.takeFm1(*from, v, rep)) {
            in += (int) v.size();
            if (have() && ! file) {                          // (what the FM-1 still has as it was picked: the same on both sides now)
                const auto d = diff(*from, *img);
                std::vector<Change> now;
                for (auto& c : of) { auto x = c; x.to = c.from; if (! has(d, x)) now.push_back(c); }
                same(now, false);
            }
        }
        else { left.insert(left.end(), of.begin(), of.end()); bad.addIfNotAlreadyThere(rep.isEmpty() ? juce::String("the VST did not take them") : rep); }
        plan.erase(std::remove_if(plan.begin(), plan.end(), [&](const Change& c) { return c.dst == VST && c.src == FM1 && c.img == from; }), plan.end());
    }
    for (auto& c : plan) {
        juce::MemoryBlock b;
        if (c.dst != VST || c.src != LIB) continue;
        if (c.file.loadFileAsData(b)) { blobs.push_back(b); to.push_back((uint8_t) c.to); lib.push_back(c); }
        else { left.push_back(c); bad.addIfNotAlreadyThere(c.name + " is not in the library any more"); }
    }
    if (! blobs.empty()) {
        if (proc.putKicksVst(blobs, to)) in += (int) blobs.size();
        else { left.insert(left.end(), lib.begin(), lib.end()); bad.addIfNotAlreadyThere("the VST did not take the library's kicks"); }
    }
    plan = left;
    if (first.isNotEmpty()) said.add(first);
    if (in) said.add(juce::String(in) + " into the VST (UNDO takes it back).");
    if (kept) said.add(juce::String(kept) + " into the library.");
    if (! bad.isEmpty()) said.add("Not done: " + bad.joinIntoString(", ") + ".");
    ended(said.joinIntoString(" "), ! bad.isEmpty());
}

// ------------------------------------------------------------------------------------------- everything at once ---
void Fm1Desk::sendAll()
{
    if (! begin()) return;
    order = [this] { sendAll(); };
    sendWhole({});
}

void Fm1Desk::sendWhole(Image seen, Image shown)
{
    fetch([this, seen, shown] {                                           // (read first: which firmware it is on, its own breaks' keys kept)
        if (moved(seen) || (shown == nullptr && elsewhere(true))) return;
        juce::MemoryBlock out;
        juce::String rep;
        if (shown != nullptr) out = *shown;
        else if (! proc.exportFm1(out, rep, img.get())) { ended(rep.isEmpty() ? juce::String("The VST could not make the FM-1's save: nothing was sent.") : rep, true); return; }
        if (none(diff(*img, out))) { same({}, true); ended("The FM-1 has all of it already. " + rep, false); return; }
        put(out, {}, [this, rep](const juce::String& t) { same({}, true); ended(t + " " + rep, false); });
    }, true);
}

void Fm1Desk::getAll()
{
    if (! begin()) return;
    order = [this] { getAll(); };
    getWhole({});
}

void Fm1Desk::getWhole(Image seen)
{
    fetch([this, seen] {
        if (moved(seen) || elsewhere(true)) return;
        juce::String rep;
        const bool ok = proc.importFm1(*img, rep);
        if (ok) same({}, true);
        ended(ok ? "All your FM-1 holds is in the VST (UNDO takes it back). " + rep : rep, ! ok);
    });
}

bool Fm1Desk::getFile(const juce::File& bak)
{
    juce::MemoryBlock b;
    juce::String rep;
    if (working) { begin(); return false; }
    const bool ok = bak.loadFileAsData(b) && proc.importFm1(b, rep);
    tell(ok ? bak.getFileName() + " is in the VST (UNDO takes it back). " + rep : rep.isEmpty() ? "Could not read " + bak.getFileName() + "." : rep, -1, ! ok);
    return ok;
}

void Fm1Desk::sendFile(const juce::File& bak)
{
    juce::MemoryBlock b;
    lb_list_t l {};
    if (working) { begin(); return; }
    if (! bak.loadFileAsData(b)) { tell("Could not read " + bak.getFileName() + ".", -1, true); return; }
    if (! proc.listFm1(&b, l)) { tell(bak.getFileName() + " is not a LOAF BREAKER backup.", -1, true); return; }
    sendImage(b);
}

void Fm1Desk::putBack(const Image& i) { if (i != nullptr) sendImage(*i); }
void Fm1Desk::putBack()
{
    if (had == nullptr) { tell("Nothing was sent since this window's project was opened: its dated copies are all there.", -1, true); return; }
    sendImage(*had);
}

void Fm1Desk::sendImage(const juce::MemoryBlock& b, Image seen)
{
    if (! begin()) return;
    order = [this, b] { sendImage(b); };
    fetch([this, b, seen] {                                  // (what it has now, kept first)
        if (moved(seen)) return;
        if (none(diff(*img, b))) { ended("The FM-1 has all of it already.", false); return; }
        put(b, {}, [this](const juce::String& t) { same({}, true); ended(t, false); });
    }, true);
}

// -------------------------------------------------------------------------------------------- the shortest ways ---
// An FM-1 that has moved since its lists were shown: nothing goes over what nobody has seen
bool Fm1Desk::moved(const Image& seen)
{
    if (seen == nullptr || none(diff(*seen, *img))) return false;
    ended("The FM-1 has changed since you looked: " + differs(*seen, *img) + ". Nothing was sent or taken: look again.", true);
    return true;
}

static juce::String cased(const juce::String& t) { return t.trim(); }
static juce::String patName(const juce::MemoryBlock& b, LoafBreakerProcessor& p, lb_patinfo_t& o)
{
    o = {};
    if (! b.isEmpty()) p.silent(false, [&](Core& c) { c.patInfo(static_cast<const uint8_t*>(b.getData()), &o); });
    return cased(juce::String(o.brkname));
}

static bool keepsBreaks(const juce::MemoryBlock& on, LoafBreakerProcessor& p)   // (that save has a place for a pattern's own BREAK)
{
    int k = 1;
    p.silent(false, [&](Core& c) { k = c.fm1Owns(static_cast<const uint8_t*>(on.getData()), (uint32_t) on.getSize()); });
    return (k & 1) != 0;
}

// `out` written over what l.on has: place by place
void Fm1Desk::said(Lists& l, const juce::MemoryBlock& out)
{
    lb_list_t was {}, will {};
    const auto d = diff(*l.on, out);
    proc.listFm1(l.on.get(), was);
    proc.listFm1(&out, will);
    auto from = [&](int kind, int to) { for (auto& c : l.picks) if (c.dst == FM1 && c.kind == kind && c.to == to) return (const Change*) &c; return (const Change*) nullptr; };
    const bool whole = l.picks.empty(), here = l.way != Way::PutBack && l.way != Way::SendFile, keeps = keepsBreaks(*l.on, proc);
    lb_patinfo_t a, b;
    for (int i = 0; i < 20; ++i)
        if (d.kick >> i & 1u) {
            l.goes.add(label(0, i) + " " + name(will, 0, i));
            l.replaces.add(label(0, i) + " " + name(was, 0, i));
        }
    for (int i = 0; i < 64; ++i) {
        if (! (d.pat[i >> 5] >> (i & 31) & 1u)) continue;
        const auto* c = from(1, i);
        const auto there = proc.patRead(&out, i);
        const auto y = patName(there, proc, b);
        const auto x = here ? patName(proc.patRead(nullptr, c ? c->from : i), proc, a) : y;
        if (x != y && x.isNotEmpty() && keeps) l.changed.add(label(1, i) + ": its break " + x + " isn't on the FM-1, " + (y.isEmpty() ? juce::String("the one playing") : y) + " plays there");
        else l.goes.add(label(1, i));
        if (was.pat[i] == 2) l.replaces.add(label(1, i));
        if (! whole && b.kick > 0 && here) {                 // (its own kick, by its number: whose sound is it there?)
            const auto kh = proc.kickRead(nullptr, b.kick - 1), kt = proc.kickRead(&out, b.kick - 1);
            bool same_ = false;
            proc.silent(false, [&](Core& k) { same_ = ! kh.isEmpty() && ! kt.isEmpty() && k.pieceCrc(static_cast<const uint8_t*>(kh.getData())) == k.pieceCrc(static_cast<const uint8_t*>(kt.getData())); });
            if (! same_) l.stays.add(label(1, i) + "'s kick, " + label(0, b.kick - 1) + ": the FM-1's own " + label(0, b.kick - 1) + " " + name(will, 0, b.kick - 1) + " plays it. Send that kick too to hear yours");
        }
    }
    for (int i = 0; i < LB_PIECES; ++i) if (d.rest >> i & 1u) l.goes.add(label(3, i)), l.replaces.add(label(3, i));
    const auto& w = proc.link.who();
    if (w.number > 0 && w.number < 1000000 && here && (d.kick || whole))
        l.changed.add("The FM-1 is on " + w.version + ": what a kick has of LOAF BREAKER 1.0 (its MOTEUR 2) isn't heard before it is updated");
    if (whole && here) {
        lb_list_t mine {};
        proc.listFm1(nullptr, mine);
        int items = 0;
        for (auto t : mine.trk) items += t;
        if (items) l.stays.add("The song's tracks: the FM-1 of today doesn't play them");
        l.stays.add("The keys and splits of breaks the FM-1 doesn't have, the DAW's own settings");
    }
}

// (29 Dec 2026) an FM-1 on an older firmware keeps less of a kick than this plugin has (MOTEUR 2, MID EQ): it goes, plays another way there, and nothing said so
void Fm1Desk::itsAge(Lists& l)
{
    if (l.out == nullptr || l.on == nullptr) return;
    const auto kept = asItKeeps(*l.out, *l.on);
    const bool keeps = keepsBreaks(*l.on, proc), young = proc.link.who().number >= 1000000;   // (1.0.0 and later: a save as short as an older one's is from before its update)
    // (30 Dec 2026: from 1.0.2 on it knows a drop's EFFECT, VARY and what may come, even with a save from before its update)
    if (const auto less = differs(*l.out, kept, proc.link.who().number > 1000001 ? 1u << LB_PIECE_DROPS : 0u); less.isNotEmpty() && (keeps || ! young))
        l.changed.add("This FM-1's LOAF BREAKER is older and doesn't keep all of " + less + ": what it lacks isn't heard there. Updated from the site, it keeps it all");
    juce::StringArray own;                                   // (a pattern's own KICK, BREAK, BRK SEQ, newer than its firmware: left out as the save was put together, so in no difference)
    const auto look = [&](int from, int to) {
        lb_patinfo_t a, b;
        patName(proc.patRead(nullptr, from), proc, a), patName(proc.patRead(&kept, to), proc, b);
        juce::StringArray s;
        if (a.kick && ! b.kick) s.add("KICK");
        if (a.brkname[0] && ! b.brkname[0] && ! keeps) s.add("BREAK");   // (kept, and none there: a break that FM-1 hasn't, said by itself)
        if (a.bseq && ! b.bseq) s.add("BRK SEQ");
        if (s.size()) own.add(label(1, from) + "'s " + s.joinIntoString(", "));
    };
    if (l.picks.empty()) for (int i = 0; i < 64; ++i) look(i, i);
    else for (auto& c : l.picks) if (c.kind == 1 && c.src == VST) look(c.from, c.to);
    if (own.size() > 4) { const int n = own.size() - 3; own.removeRange(3, n); own.add(juce::String(n) + " more patterns'"); }
    if (own.size() && young) l.changed.add("Nothing was saved on this FM-1 since its LOAF BREAKER was updated, so it has no place yet for " + own.joinIntoString("; ") + ": those in hand play there. Press SAVE on it, then READ AGAIN here, and they go too");
    else if (own.size()) l.changed.add("This FM-1's LOAF BREAKER is older and keeps nothing of a pattern's own: " + own.joinIntoString("; ") + ". Those in hand play there. Updated from the site, it keeps them");
}

// (29 Dec 2026) a CUSTOM has breaks of its own, which everybody's plugin doesn't know: the same number is another break there, and nothing said so
void Fm1Desk::itsBreaks(Lists& l)
{
    if (proc.ownEdition() || proc.link.who().edition != 2) return;
    bool some = l.picks.empty();
    for (auto& c : l.picks) some = some || c.kind == 1 || (c.kind == 3 && (c.from == LB_PIECE_BREAK || c.from == LB_PIECE_BRKSEQ || c.from == LB_PIECE_DROPS || c.from == LB_PIECE_CHAINS));
    if (some) l.changed.add("This FM-1 is a CUSTOM, with breaks of its own: where a pattern names a break, another one plays on the other side");
}

// what is in `from` written over what is here
void Fm1Desk::taken(Lists& l, const juce::MemoryBlock& from)
{
    juce::MemoryBlock mine;
    juce::String rep;
    lb_list_t here {}, there {};
    proc.listFm1(nullptr, here);
    proc.listFm1(&from, there);
    if (! l.picks.empty()) {
        for (auto& c : l.picks) {
            if (c.dst != VST) continue;
            l.goes.add(label(c.kind, c.from) + (c.kind == 0 ? " " + name(there, 0, c.from) : juce::String()));
            if (c.kind == 3 || c.kind == 0 || here.pat[c.to] == 2) l.replaces.add(label(c.kind, c.to) + (c.kind == 0 ? " " + name(here, 0, c.to) : juce::String()) + " here");
        }
        return;
    }
    if (! proc.exportFm1(mine, rep, &from)) return;
    const auto d = diff(mine, from);
    for (int i = 0; i < 20; ++i) if (d.kick >> i & 1u) { l.goes.add(label(0, i) + " " + name(there, 0, i)); l.replaces.add(label(0, i) + " " + name(here, 0, i) + " here"); }
    for (int i = 0; i < 64; ++i) if (d.pat[i >> 5] >> (i & 31) & 1u) { l.goes.add(label(1, i)); if (here.pat[i] == 2) l.replaces.add(label(1, i) + " here"); }
    for (int i = 0; i < LB_PIECES; ++i) if (d.rest >> i & 1u) l.goes.add(label(3, i)), l.replaces.add(label(3, i) + " here");
    if (proc.importFm1(from, rep, true) && rep.contains("NOT IN THE VST"))
        for (auto& t : juce::StringArray::fromTokens(rep.fromFirstOccurrenceOf("): ", false, false), ",", "")) l.changed.add(t.trim() + ", a break of the player's own on the FM-1: this project's first break plays here");
    l.stays.add("Breaks of the player's own on the FM-1: no message gives them");
}

// the core's words of a save made: the breaks that aren't on the FM-1, wherever they are set (the one playing, a DROP's, a split's, a pattern's)
juce::StringArray Fm1Desk::notThere(const juce::String& rep)
{
    juce::StringArray v;
    if (rep.contains("->"))
        for (auto& p : juce::StringArray::fromTokens(rep.fromFirstOccurrenceOf("BREAKS NOT ON THE FM-1: ", false, false), ",", ""))
            v.add("The break " + p.upToFirstOccurrenceOf("->", false, false).trim() + " isn't on the FM-1: " + p.fromFirstOccurrenceOf("->", false, false).trim() + " there");
    return v;
}

static const char* const PRESS = "SEL is pressed on the FM-1, it restarts and is read back. What it has now is kept, dated.";
static const char* const BACK = "The FM-1 isn't changed. UNDO brings back what is here now.";

Fm1Desk::Lists Fm1Desk::lists(const std::vector<Change>& picks, const Image& on, Way way)
{
    Lists l;
    l.way = way, l.on = on, l.picks = picks, l.project = proc.fm1State->project();
    bool to = false, from = false;
    for (auto& c : picks) to = to || c.dst == FM1, from = from || c.dst == VST;
    if (on == nullptr || picks.empty()) { l.what = "Nothing to send or to get."; return l; }
    juce::MemoryBlock out;
    juce::String why;
    if (to) {
        if (! build(picks, *on, out, why)) { l.what = why; return l; }
        l.out = std::make_shared<const juce::MemoryBlock>(out);
        said(l, out);
        l.changed.addArray(notThere(why));
        to = ! none(diff(*on, out));
    }
    if (from) taken(l, *on);
    if (! to && ! from) {
        itsAge(l);
        l.what = l.changed.isEmpty() ? juce::String("The FM-1 has it already.") : "Nothing more of it can go. " + l.changed.joinIntoString(" ");
        return l;
    }
    const int n = (int) picks.size();
    l.what = to && from ? juce::String(n) + " changes, both ways" : to ? juce::String(n) + " to the FM-1" : juce::String(n) + " from the FM-1";
    if (n == 1) {
        const auto& c = picks[0];
        lb_list_t s {};
        proc.listFm1(c.src == FM1 ? on.get() : nullptr, s);
        const auto what = label(c.kind, c.from) + (c.kind == 0 && c.src != LIB ? " " + name(s, 0, c.from) : juce::String());
        l.what = c.dst == FM1 ? what + " to the FM-1's " + label(c.kind, c.to) : "The FM-1's " + what + " into " + label(c.kind, c.to) + " here";
    }
    l.button = to && from ? "DO IT" : to ? "SEND" : "GET";
    l.then = to ? PRESS : BACK;
    l.playing = to && proc.link.who().playing == 1;
    itsBreaks(l);
    itsAge(l);
    l.ok = true;
    return l;
}

Fm1Desk::Lists Fm1Desk::make(const Ask& a, const Image& on, const juce::String& asOf)
{
    Lists l;
    const int to = a.to < 0 ? a.from : a.to;
    std::vector<Change> v;
    const auto& now = proc.fm1State->now();
    bool both = false;
    for (auto& i : now.here) for (auto& j : now.there) both = both || (i.kind == j.kind && i.i == j.i);
    auto pick = [&](bool send, int kind, int f, int t) { v.push_back({ kind, send ? VST : FM1, f, send ? FM1 : VST, t, {}, label(kind, f), {}, send ? Image() : on }); };
    switch (a.way) {
        case Way::SendKick: pick(true, 0, a.from, to); break;
        case Way::SendPattern: pick(true, 1, a.from, to); break;
        case Way::GetKick: pick(false, 0, a.from, to); break;
        case Way::GetPattern: pick(false, 1, a.from, to); break;
        case Way::SendChanged: for (auto& i : now.here) pick(true, i.kind, i.i, i.i); break;
        case Way::GetChanged: for (auto& i : now.there) pick(false, i.kind, i.i, i.i); break;
        default: break;
    }
    const bool some = a.way == Way::SendChanged || a.way == Way::GetChanged;
    if (some && both) l.what = "The same thing has changed on both sides: choose piece by piece.", l.on = on;
    else if (! v.empty()) l = lists(v, on, a.way);
    else if (some) l.what = a.way == Way::SendChanged ? "Nothing has changed here since the last exchange." : "Nothing known has changed on the FM-1 since the last exchange.", l.on = on;
    else if (a.way == Way::GetAll) {
        l.way = Way::GetAll, l.on = on;
        taken(l, *on);
        l.ok = ! l.goes.isEmpty();
        l.what = l.ok ? "All the FM-1 has, into this project" : "This project has all of it already.";
        l.button = "GET ALL", l.then = BACK;
    } else {                                                 // (whole: all of here, or a backup as it is)
        juce::MemoryBlock out;
        juce::String rep;
        lb_list_t t {};
        l.way = a.way, l.on = on;
        if (a.way == Way::PutBack) { if (had) out = *had; else l.what = "Nothing has been sent since this project was opened: the dated copies are all there."; }
        else if (a.way == Way::SendFile) { if (! a.file.loadFileAsData(out) || ! proc.listFm1(&out, t)) { l.what = a.file.getFileName() + " is not a LOAF BREAKER backup."; out.reset(); } }
        else if (! proc.exportFm1(out, rep, on.get())) { l.what = "This project could not be made into an FM-1's save."; out.reset(); }
        if (out.isEmpty()) return l;
        l.out = std::make_shared<const juce::MemoryBlock>(out);
        said(l, out);
        l.changed.addArray(notThere(rep));
        l.ok = ! none(diff(*on, out));
        l.what = ! l.ok ? juce::String("The FM-1 has all of it already.") : a.way == Way::PutBack ? juce::String("What the FM-1 had before the last send, back on it")
               : a.way == Way::SendFile ? a.file.getFileNameWithoutExtension() + ", to the FM-1 as it is" : juce::String("All this project has, to the FM-1");
        l.button = a.way == Way::PutBack ? "PUT IT BACK" : "SEND", l.then = PRESS;
        l.playing = proc.link.who().playing == 1;
    }
    if (a.way == Way::SendAll || a.way == Way::GetAll) itsBreaks(l);
    if (a.way == Way::SendAll) itsAge(l);
    l.asOf = asOf, l.project = proc.fm1State->project();
    return l;
}

void Fm1Desk::prepare(const Ask& a, std::function<void(const Lists&)> then)
{
    if (working) { begin(); Lists l; l.what = text; then(l); return; }
    const bool get = a.way == Way::GetAll || a.way == Way::GetChanged || a.way == Way::GetKick || a.way == Way::GetPattern;
    juce::String asOf;
    if (const auto i = proc.fm1State->known(asOf); i != nullptr && ! (get && asOf.isNotEmpty())) {
        auto me = alive;
        if (a.way == Way::SendChanged || a.way == Way::GetChanged)   // (what has changed this very instant)
            proc.fm1State->whenStill([this, a, i, asOf, then, me] { if (*me) then(make(a, i, asOf)); }, true);
        else then(make(a, i, asOf));
        return;
    }
    begin();                                                 // (nothing known of it, or of what is to be got: read first)
    order = [this, a, then] { prepare(a, then); };
    auto me = alive;
    fetch([this, a, then, me] {
        ended("Read. Nothing is changed yet.", false);
        proc.fm1State->whenStill([this, a, then, me] { if (*me) then(make(a, img, {})); });
    });
}

void Fm1Desk::go(const Lists& l, bool stopIt)
{
    if (working) { begin(); return; }
    if (! l.ok || l.on == nullptr) { tell(l.what, -1, true); return; }
    if (l.project != proc.fm1State->project() && l.way != Way::PutBack && l.way != Way::SendFile) { tell("Another project was opened here since this was shown: look again.", -1, true); return; }
    const auto again_ = [this, l] { const bool s = stopFirst; go(l, s); };
    if (l.way == Way::PutBack || l.way == Way::SendFile) { stopFirst = stopIt; sendImage(*l.out, l.on); order = again_; return; }
    if (! begin()) return;
    stopFirst = stopIt;
    if (l.picks.empty()) { if (l.way == Way::GetAll) getWhole(l.on); else sendWhole(l.on, l.out); order = again_; return; }
    aside = plan, asided = true;
    plan = l.picks;
    bool to = false;
    for (auto& c : plan) to = to || c.dst == FM1;
    withFm1 = to;
    order = again_;
    if (to) applyOn(l.on); else carry({});
}

// ------------------------------------------------------------------------------------------------ side by side ---
Fm1Desk::Sides Fm1Desk::table(const Image& there, const juce::String& asOf)
{
    Sides s;
    juce::MemoryBlock mine;
    juce::String rep;
    lb_list_t lh {}, ll {}, lt {};
    if (there == nullptr || ! proc.exportFm1(mine, rep, there.get()) || ! proc.listFm1(&mine, lh) || ! proc.listFm1(there.get(), lt)) { s.why = "The two sides could not be compared."; return s; }
    s.here = std::make_shared<const juce::MemoryBlock>(std::move(mine));   // (as the FM-1 would have it: its breaks, its numbers)
    s.there = there;
    s.asOf = asOf;
    s.last = proc.fm1State->lastExchange(s.when);
    if (s.last != nullptr && ! proc.listFm1(s.last.get(), ll)) s.last = nullptr;
    const lb_diff_t no {}, apart = diff(*s.here, *there), h = s.last ? diff(*s.here, *s.last) : no, t = s.last ? diff(*there, *s.last) : no;
    auto pat = [&](const juce::MemoryBlock* i, const lb_list_t& l, int n) -> juce::String {   // (0: here, its breaks by their own names)
        lb_patinfo_t o;
        if (l.pat[n] != 2) return "EMPTY";
        const auto b = patName(proc.patRead(i, n), proc, o);
        int hits = 0;
        for (auto k : o.hits) hits += k;
        return (b.isEmpty() ? juce::String("THE BREAK PLAYING") : b) + (o.kick ? ", " + label(0, o.kick - 1) : juce::String()) + ", " + juce::String(hits) + (hits == 1 ? " HIT" : " HITS");
    };
    auto row = [&](int kind, int i) {
        const Change c { kind, VST, i, FM1, i, {}, {}, {}, {} };
        Row r { kind, i, label(kind, i), {}, {}, {} };
        r.apart = has(apart, c), r.hereMoved = has(h, c), r.thereMoved = has(t, c);
        if (kind == 1 && r.apart) r.here = pat(nullptr, lh, i), r.last = s.last ? pat(s.last.get(), ll, i) : juce::String(), r.there = pat(there.get(), lt, i);   // (said in full where it matters)
        else r.here = name(lh, kind, i), r.last = s.last ? name(ll, kind, i) : juce::String(), r.there = name(lt, kind, i);
        r.side = ! r.apart || r.hereMoved == r.thereMoved ? Leave : r.hereMoved ? ToFm1 : ToHere;
        s.rows.push_back(r);
    };
    for (int i = 0; i < 20; ++i) row(0, i);
    for (int i = 0; i < 64; ++i) row(1, i);
    for (int i = 0; i < LB_PIECES; ++i) row(3, i);
    return s;
}

void Fm1Desk::sides(bool readIt, std::function<void(const Sides&)> then)
{
    if (working) { begin(); Sides s; s.why = text; then(s); return; }
    juce::String asOf;
    if (const auto i = proc.fm1State->known(asOf); i != nullptr && ! readIt) { then(table(i, asOf)); return; }
    if (! begin()) { Sides s; s.why = text; then(s); return; }
    order = [this, then] { sides(true, then); };
    auto me = alive;
    fetch([this, then, me] {
        ended("Read. Nothing is changed yet.", false);
        proc.fm1State->whenStill([this, then, me] { if (*me) then(table(img, {})); });
    });
}

Fm1Desk::Lists Fm1Desk::chosen(const Sides& s)
{
    std::vector<Change> v;
    for (auto& r : s.rows)
        if (r.apart && r.side != Leave) v.push_back({ r.kind, r.side == ToFm1 ? VST : FM1, r.i, r.side == ToFm1 ? FM1 : VST, r.i, {}, r.name, r.there, r.side == ToFm1 ? Image() : s.there });
    auto l = lists(v, s.there);
    l.asOf = s.asOf;
    return l;
}

void Fm1Desk::hear(const Sides& s, const Row& r, Of of)
{
    const auto* i = of == Of::Here ? nullptr : of == Of::Last ? s.last.get() : s.there.get();
    if ((i == nullptr && of != Of::Here) || r.kind > 1) return;
    proc.fm1State->hear(r.kind == 0 ? proc.kickRead(i, r.i) : proc.patRead(i, r.i));
}
