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
    return l.trk[i] ? juce::String(l.trk[i]) + " ITEMS" : "EMPTY";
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

void Fm1Desk::keep(const juce::MemoryBlock& image)
{
    const auto dir = backups();
    if (image.getSize() == 0 || ! dir.createDirectory()) return;
    const auto had = copies();
    juce::MemoryBlock b;
    if (! had.isEmpty() && had[0].loadFileAsData(b) && b == image) return;
    dir.getNonexistentChildFile("FM-1 " + juce::Time::getCurrentTime().formatted("%Y-%m-%d %H-%M-%S"), ".bak", false).replaceWithData(image.getData(), image.getSize());
}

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
    if (working || proc.link.busy()) { tell("One transfer at a time: the last one is not over.", -1, true); return false; }
    working = true;
    withFm1 = fm1;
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
    for (auto& c : v) if (c.kind < 2) t.push_back({ c.kind, c.dst == FM1 ? c.to : c.from, {} });
    if (whole || ! t.empty()) proc.fm1State->exchanged(t, whole);
}

void Fm1Desk::fetch(std::function<void()> then, bool toSend)
{
    auto a = alive;
    const Fm1Link::Need need { toSend, toSend && stopFirst };
    stopFirst = false;
    proc.link.fetch([this, a](int pct, const juce::String& t) { if (*a) tell(t, pct); },
                    [this, a, then](bool ok, const juce::String& t, const juce::MemoryBlock& i) {
                        if (! *a) return;
                        if (! ok) { ended(t, true); return; }
                        took(i, false);
                        if (! have()) { ended("The FM-1 sent something that is not a LOAF BREAKER backup.", true); return; }
                        proc.fm1State->read(img);
                        tell(t);
                        then();
                    }, need);
}

// sent, answered on the FM-1, restarted and read back: only then `then`
void Fm1Desk::put(const juce::MemoryBlock& i, const juce::String& after, std::function<void(const juce::String&)> then)
{
    auto a = alive;
    had = img;                                               // (just read, and kept in a file too)
    proc.link.send(i, [this, a](int pct, const juce::String& t) { if (*a) tell(t, pct); },
                   [this, a, after, then](bool ok, const juce::String& t, const juce::MemoryBlock& back) {
                       if (! *a) return;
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

juce::String Fm1Desk::differs(const juce::MemoryBlock& x, const juce::MemoryBlock& y)
{
    const auto d = diff(x, y);
    juce::StringArray s;
    for (int i = 0; i < 20; ++i) if (d.kick >> i & 1u) s.add(label(0, i));
    for (int i = 0; i < 64; ++i) if (d.pat[i >> 5] >> (i & 31) & 1u) s.add(label(1, i));
    const int n = s.size();
    if (n > 8) { s.removeRange(7, n - 7); s.add(juce::String(n - 7) + " more"); }
    if (d.rest) s.add("its settings");
    return s.joinIntoString(", ");
}

void Fm1Desk::read()
{
    if (! begin()) return;
    order = [this] { read(); };
    fetch([this] { ended("FM-1 read, a dated copy kept. Listen to its kicks (>), drag what you want from one side to the other.", false); });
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
bool Fm1Desk::build(const juce::MemoryBlock& on, juce::MemoryBlock& out, juce::String& said)
{
    std::vector<lb_pick_t> v;
    std::vector<juce::MemoryBlock> blobs;
    std::vector<uint8_t> to;
    for (auto& c : plan) {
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
        if (! build(*img, out, said)) { ended(said, true); return; }
        if (! bak.replaceWithData(out.getData(), out.getSize())) { ended("Could not write " + bak.getFileName() + ". Your plan is still there.", true); return; }
        took(out, true);
        carry("Backup saved: " + bak.getFileName() + ".");
        return;
    }
    const Image seen = img;                                  // (the FM-1 as the plan was made)
    fetch([this, seen] {
        juce::MemoryBlock out;
        juce::String said;
        if (! build(*img, out, said)) { ended(said, true); return; }
        const auto will = diff(*img, out), moved = diff(*seen, *img);
        const auto sent = [this] {
            std::vector<Change> v;
            for (auto& c : plan) if (c.dst == FM1) v.push_back(c);
            same(v, false);
        };
        if (none(will)) { sent(); carry("The FM-1 has it already."); return; }
        juce::StringArray w;
        for (auto& c : plan)                                 // (a place it is about to write, that somebody wrote since)
            if (c.dst == FM1 && c.kind != 2 && has(moved, c) && has(will, c)) w.addIfNotAlreadyThere(label(c.kind, c.to) + " is now " + c.was);
        if (! w.isEmpty()) { ended("The FM-1 has changed since it was read: " + w.joinIntoString(", ") + ". Look, then APPLY again.", true); return; }
        put(out, " Your plan is still there.", [this, sent](const juce::String& t) { sent(); carry(t); });
    }, true);
}

// the library's part, then the VST's: the FM-1's part, if any, is done
void Fm1Desk::carry(const juce::String& first)
{
    juce::StringArray said, bad;
    std::vector<Change> left;
    int kept = 0, in = 0;
    if (libTo == juce::File() || ! libTo.isDirectory()) { libTo = kicks(); libTo.createDirectory(); }
    for (auto& c : plan) {                                   // (each a file, named after it; the VST's before they are written over)
        if (c.dst != LIB) continue;
        const auto b = proc.kickRead(c.src == FM1 ? c.img.get() : nullptr, c.from);
        const auto f = libTo.getNonexistentChildFile(juce::File::createLegalFileName(c.name), ".lbkick", true);
        if (b.getSize() && f.replaceWithData(b.getData(), b.getSize())) ++kept;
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
        if (proc.takeFm1(*from, v, rep)) { in += (int) v.size(); if (from == img && ! file) same(of, false); }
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
    fetch([this] {                                           // (read first: which firmware it is on, its own breaks' keys kept)
        juce::MemoryBlock out;
        juce::String rep;
        if (! proc.exportFm1(out, rep, img.get())) { ended(rep.isEmpty() ? juce::String("The VST could not make the FM-1's save: nothing was sent.") : rep, true); return; }
        if (none(diff(*img, out))) { same({}, true); ended("The FM-1 has all of it already. " + rep, false); return; }
        put(out, {}, [this, rep](const juce::String& t) { same({}, true); ended(t + " " + rep, false); });
    }, true);
}

void Fm1Desk::getAll()
{
    if (! begin()) return;
    order = [this] { getAll(); };
    fetch([this] {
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

void Fm1Desk::putBack()
{
    if (had == nullptr) { tell("Nothing was sent since this window's project was opened: its dated copies are all there.", -1, true); return; }
    sendImage(*had);
}

void Fm1Desk::sendImage(const juce::MemoryBlock& b)
{
    if (! begin()) return;
    order = [this, b] { sendImage(b); };
    fetch([this, b] {                                        // (what it has now, kept first)
        if (none(diff(*img, b))) { ended("The FM-1 has all of it already.", false); return; }
        put(b, {}, [this](const juce::String& t) { same({}, true); ended(t, false); });
    }, true);
}
