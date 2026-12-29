// lbparts library: the sounds and patterns kept: found, named, written, read again; a folder of its own under the temporary one, never the player's
#include "Parts.h"
#include "../Source/Library.h"
#include "../Source/Hear.h"

namespace
{
using namespace parts;
constexpr int KICK = 1 << LibSound::Kick, PATTERN = 1 << LibSound::Pattern, DRUM = 1 << LibSound::Drum, BREAK = 1 << LibSound::Break, PRESET = 1 << LibSound::Preset;

struct Home                                       // (the player's Documents, for the time of the test)
{
    juce::File was = Fm1Desk::homeAt, dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("lbparts-library-" + juce::Uuid().toString());
    Home() { dir.createDirectory(); Fm1Desk::homeAt = dir; }
    ~Home() { dir.deleteRecursively(); Fm1Desk::homeAt = was; }
};
bool done(P& p, int ms = 30000)                   // its thread has nothing left to do
{
    const double t0 = nowMs();
    while (p.library->busy() && nowMs() - t0 < ms) wait(1);
    return ! p.library->busy();
}
std::shared_ptr<const LibList> looked(P& p) { p.library->look(); check(done(p), "the library reads its folders"); return p.library->list(); }
const LibEntry* one(const LibList& l, int kinds, const juce::String& name, int where = 0)
{
    for (auto& e : l.all) if ((kinds & 1 << e->kind) != 0 && e->name == name && (where == 0 || (e->where & where) != 0)) return e.get();
    static const LibEntry none;
    check(false, name + " is in the list");
    return &none;
}
int count(const LibList& l, int kinds, int where = 0) { LibAsk a; a.kinds = kinds; a.where = where; return (int) Library::find(l, a).size(); }
bool kept(P& p, const std::function<void(Library::Then)>& f, juce::String& said)
{
    std::atomic<int> r { -1 };
    msg([&] { f([&](bool ok, const juce::String& s) { said = s; r = ok ? 1 : 0; }); });
    const double t0 = nowMs();
    while (r.load() < 0 && nowMs() - t0 < 20000) wait(1);
    done(p);
    return r.load() == 1;
}
juce::MemoryBlock pattern(P& p, int at)           // pattern `at` of the project
{
    juce::MemoryBlock b;
    p.silent(true, [&](Core& c) { b.setSize(c.patSize()); if (! c.patRead(nullptr, 0, at, static_cast<uint8_t*>(b.getData()))) b.reset(); });
    return b;
}
juce::MemoryBlock drum(P& p, int v)
{
    juce::MemoryBlock b;
    p.silent(true, [&](Core& c) { b.setSize(c.drumSize()); if (! c.drumRead(v, -1, static_cast<uint8_t*>(b.getData()))) b.reset(); });
    return b;
}
void steps(P& p, int seed)                        // a few hits in the pattern in hand
{
    p.hand("STEPS", [&](Core& c) { for (int i = 0; i < 4; ++i) c.step(1, i % 4, (i * 4 + seed) % 16, 0, 0); return true; });
}

void listed(Rig& r)                               // what the plugin comes with, what the project has
{
    auto l = looked(r.p);
    check(count(*l, KICK, LibEntry::Factory) == 20 && count(*l, DRUM, LibEntry::Factory) >= 30, "the built-in kicks and drums are listed ("
          + juce::String(count(*l, KICK, LibEntry::Factory)) + ", " + juce::String(count(*l, DRUM, LibEntry::Factory)) + ")");
    check(count(*l, BREAK) == (int) r.p.breaks().size() && count(*l, BREAK) > 100, "every break is listed");
    check(count(*l, PATTERN, LibEntry::Factory) == 0, "no pattern is written ready");
    check(l->whole && l->bad == 0 && r.p.library->said().isEmpty(), "an empty library has nothing wrong");
    std::set<juce::String> once;
    for (auto& e : l->all) once.insert(e->key);
    check(once.size() == l->all.size(), "a sound is one line");
    if (! r.p.ownEdition() && count(*l, KICK) != 20)   // (which, and where it parts from the built-in one)
        for (auto& e : l->all) if (e->kind == LibSound::Kick && (e->where & LibEntry::Factory) == 0 && e->block != nullptr) {
            std::printf("  not a built-in one: %s, memories %llx, %08x\n", e->name.toRawUTF8(), (unsigned long long) e->mems, (unsigned) e->crc);
            for (auto& f : l->all) if (f->kind == LibSound::Kick && (f->where & LibEntry::Factory) != 0 && f->block != nullptr && f->block->getSize() == e->block->getSize()) {
                juce::String d; int n = 0;
                for (size_t i = 0; i < f->block->getSize(); ++i) if (const auto x = ((const juce::uint8*) f->block->getData())[i], y = ((const juce::uint8*) e->block->getData())[i]; x != y && ++n <= 12) d << " " << (int) i << ":" << (int) x << ">" << (int) y;
                if (n <= 12) std::printf("    from %s by %d bytes:%s\n", f->name.toRawUTF8(), n, d.toRawUTF8());
            }
        }
    if (! r.p.ownEdition()) check(count(*l, KICK) == 20, "a new project's kicks are the built-in ones, listed once (" + juce::String(count(*l, KICK)) + ")");
    auto* t = one(*l, KICK, "MILLENNIUM");
    check(t != nullptr && t->autoTags.contains("TUNED TO F#") && t->facts.contains("TUNED TO F#1"), "MILLENNIUM says its note" + (t != nullptr ? ": " + t->facts : juce::String()));
    auto* b = one(*l, BREAK, "AMEN20 164");
    check(b != nullptr && b->autoTags.contains("164 BPM"), "a break says its tempo");
    std::vector<float> pic;
    const double t0 = nowMs();
    for (auto& e : l->all) if (e->kind == LibSound::Kick) r.p.library->picture(*e, pic);
    done(r.p);
    int seen = 0;
    for (auto& e : l->all) if (e->kind == LibSound::Kick && r.p.library->picture(*e, pic) && pic.size() == 5 * Library::PIC && *std::max_element(pic.begin(), pic.end()) > 0.0f) ++seen;
    check(seen == count(*l, KICK), "every kick has its picture (" + juce::String(seen) + ")");
    std::printf("  %d kicks' pictures in %.0f ms\n", seen, nowMs() - t0);
    if (b != nullptr) check(r.p.breaks()[(size_t) b->sub].name == b->name, "a break's number is the core's");
}

void outAndIn(Rig& r, Home& h)                    // every kind kept, seen, taken again
{
    auto& p = r.p;
    const auto odd = juce::String(juce::CharPointer_UTF8("Deep #1: \xc3\xa9t\xc3\xa9"));
    juce::String said;
    steps(p, 1);
    r.run(20);
    const auto pat = pattern(p, 0), sn = drum(p, 0), kick = p.kickRead(nullptr, 6);
    check(pat.getSize() > 0 && sn.getSize() > 0 && kick.getSize() > 0, "the blocks are read");
    check(kept(p, [&](auto t) { p.library->keepFrom(LibSound::Kick, 0, 6, odd, t); }, said), "a kick is kept: " + said);
    check(kept(p, [&](auto t) { p.library->keepFrom(LibSound::Pattern, 0, 0, "ROLLER ONE", t); }, said), "a pattern is kept: " + said);
    check(kept(p, [&](auto t) { p.library->keepFrom(LibSound::Drum, 0, -1, "MY SNARE", t); }, said), "a drum is kept: " + said);
    check(kept(p, [&](auto t) { p.library->keepPreset("SET ONE", t); }, said), "a preset is kept: " + said);
    check(! kept(p, [&](auto t) { p.library->keepFrom(LibSound::Pattern, 0, 40, "NOTHING", t); }, said) && said.contains("EMPTY"), "an empty pattern isn't kept: " + said);
    check(kept(p, [&](auto t) { p.library->keepFrom(LibSound::Kick, 0, 6, "AGAIN", t); }, said) && said.startsWith("ALREADY KEPT AS"), "the same kick isn't written twice: " + said);
    check(h.dir.getChildFile("Kicks").findChildFiles(juce::File::findFiles, true).size() == 1, "one kick's file");
    auto l = p.library->list();
    auto* k = one(*l, KICK, odd, LibEntry::InFile);
    check(k != nullptr && k->file.existsAsFile() && k->file.getSize() == (juce::int64) kick.getSize(), "a name no file can have is kept whole");
    juce::MemoryBlock back;
    if (k != nullptr) { k->file.loadFileAsData(back); check(back == kick, "a .lbkick is the kick's own block, as before"); }
    check(p.library->nameOf(LibSound::Kick, 6) == odd, "the memory goes by the name it was kept under");
    for (auto* n : { "ROLLER ONE", "MY SNARE", "SET ONE" }) check(one(*l, PATTERN | DRUM | PRESET, n, LibEntry::InFile) != nullptr, juce::String(n) + " is listed");
    // taken again elsewhere, a step of UNDO each
    auto take = [&](const char* n, int kinds, int place) { bool ok = false; auto* e = one(*l, kinds, n); if (e != nullptr) msg([&] { ok = p.library->take(p.library->sound(*e), place); }); return ok; };
    check(take("ROLLER ONE", PATTERN, 9) && pattern(p, 9) == pattern(p, 0), "a pattern taken is there");
    check(p.library->nameOf(LibSound::Pattern, 9) == "ROLLER ONE", "a pattern taken has its name");
    bool ok = false;
    if (k != nullptr) msg([&] { ok = p.library->take(p.library->sound(*k), 2); });
    check(ok && p.kickRead(nullptr, 2) == kick && p.library->nameOf(LibSound::Kick, 2) == odd, "a kick taken is there, with its name");
    msg([&] { ok = p.library->take(p.library->sound(*one(*l, DRUM, "PISTON")), -1); });
    check(ok && drum(p, 0) != sn, "a drum taken is there");
    check(take("MY SNARE", DRUM, -1) && drum(p, 0) == sn, "and the one kept comes back");
    check(take("SPORT 121", BREAK, 9), "a break taken as a pattern's own");
    uint8_t own[64 * 3] {};
    p.silent(true, [&](Core& c) { c.patOwns(own); });
    check(own[9 * 3 + 1] == one(*l, BREAK, "SPORT 121")->sub + 1, "that pattern's own break");
    r.run(400);
    // a file of 0.9.82 or before, shorter; files that are not ours
    const auto dir = h.dir.getChildFile("Kicks").getChildFile("OLD ONES");
    dir.createDirectory();
    dir.getChildFile("JUNK.lbkick").replaceWithText("not a kick, but long enough to be read as one");
    dir.getChildFile("EMPTY.lbkick").create();
    dir.getChildFile("NOTES.txt").replaceWithText("a player's own notes");
    h.dir.getChildFile("Drums").getChildFile("CUT.lbdrum").replaceWithData(sn.getData(), sn.getSize() / 2);
    const auto first = k != nullptr ? k->file : juce::File();        // (`k` goes with its list)
    k = nullptr;
    l = looked(p);
    check(l->bad == 3, "three files that can't be read are said (" + juce::String(l->bad) + "): " + l->badNames.joinIntoString(", "));
    if (first != juce::File()) first.copyFileTo(dir.getChildFile("SAME SOUND.lbkick"));
    l = looked(p);
    auto* again = one(*l, KICK, odd);
    check(again != nullptr && again->also.contains("SAME SOUND"), "the same sound in two files is one line");
    LibAsk a;
    a.words = "sound same";
    check(Library::find(*l, a).size() == 1, "found by its other name too");
    for (auto& f : dir.findChildFiles(juce::File::findFiles, false)) f.deleteFile();
    h.dir.getChildFile("Drums").getChildFile("CUT.lbdrum").deleteFile();
    const auto both = again->also.size();                            // (`again` goes with its list)
    l = looked(p);
    check(l->bad == 0 && both > one(*l, KICK, odd)->also.size(), "files gone are gone at the next look");
    check(kept(p, [&](auto t) { p.library->openPreset(*one(*l, PRESET, "SET ONE"), t); }, said) && said == "SET ONE", "a preset opens: " + said);
    check(p.library->nameOf(LibSound::Pattern, 9).isEmpty() && p.library->nameOf(LibSound::Kick, 6) == odd, "with the names it was kept with");
}

void named(Rig& r)                                // names follow the sounds inside the project
{
    auto& p = r.p;
    auto& L = *p.library;
    msg([&] { L.setName(LibSound::Kick, 4, "FIRST"); });
    done(p);
    p.hand("COPY", [](Core& c) { static thread_local uint8_t b[4096]; return c.kickSize() <= sizeof b && c.kickRead(nullptr, 0, 4, b) && c.kickPut(12, b); });
    looked(p);
    check(L.nameOf(LibSound::Kick, 12) == "FIRST", "a copy inside the project keeps the name (" + L.nameOf(LibSound::Kick, 12) + ")");
    p.hand("EDIT", [](Core& c) { lb_xknob_t x[8]; uint8_t b[4096]; return c.kickRead(nullptr, 0, 12, b) && c.kickPut(-1, b) && c.xStep({ 1, 71, 0, 0 }, 1, 3, x) != 0; });
    int hand = -1;
    p.silent(true, [&](Core& c) { auto m = std::make_unique<lb_model_t>(); c.model(m.get()); hand = m->kslot - 1; });
    msg([&] { L.setName(LibSound::Kick, hand, "TURNED"); });
    p.hand("EDIT", [](Core& c) { lb_xknob_t x[8]; return c.xStep({ 1, 71, 0, 0 }, 1, 2, x) != 0; });
    looked(p);
    check(L.nameOf(LibSound::Kick, hand) == "TURNED", "a knob turned: still the same kick");
    p.hand("OTHER", [&](Core& c) { uint8_t b[4096]; return c.kickRead(nullptr, 0, 12, b) && c.kickPut(hand, b); });
    looked(p);
    check(L.nameOf(LibSound::Kick, hand) == "FIRST", "another kick there: its own name");
    p.hand("OTHER", [](Core& c) { uint8_t b[4096]; return c.kickRead(nullptr, 0, 15, b) && c.kickPut(4, b); });
    looked(p);
    check(L.nameOf(LibSound::Kick, 4).isEmpty(), "an unnamed one there: no name (" + L.nameOf(LibSound::Kick, 4) + ")");
    msg([&] { L.setName(LibSound::Pattern, 0, "PATTERN'S NAME"); });
    const auto pr = project(p);
    Rig q(44100.0, 256, &pr);
    q.run(30);
    looked(q.p);
    check(q.p.library->nameOf(LibSound::Pattern, 0) == "PATTERN'S NAME" && q.p.library->nameOf(LibSound::Kick, 12) == "FIRST", "the names are in the project");
    check(project(q.p) == pr, "a project read and written is the same, names and all");
    juce::MemoryBlock rnd(400);                   // (any bytes at all as the names' piece)
    juce::Random g(5);
    for (int i = 0; i < 300; ++i) { g.fillBitsRandomly(rnd.getData(), rnd.getSize()); if (i & 1) static_cast<char*>(rnd.getData())[0] = 1; q.p.library->load(rnd); }
    check(true, "damaged names are harmless");
}

void index(Rig& r, Home& h)                       // stars, tags, names in the file beside, two plugins at once
{
    auto& p = r.p;
    auto l = looked(p);
    msg([&] { p.library->star(*one(*l, KICK, "INDUSTRIAL"), true); p.library->tag(*one(*l, KICK, "INDUSTRIAL"), { "opener", " Live, set ", "OPENER" }); });
    check(one(*p.library->list(), KICK, "INDUSTRIAL")->star, "a star is seen at once");
    done(p);
    {
        Rig q;
        q.run(8);
        l = looked(q.p);
        auto* e = one(*l, KICK, "INDUSTRIAL");
        check(e != nullptr && e->star && e->tags.joinIntoString("|") == "opener|Live  set", "a star and tags after a restart: " + (e != nullptr ? e->tags.joinIntoString("|") : juce::String()));
        // two at once, sixty changes each, on the same sounds and others
        std::vector<LibEntry> a;
        for (auto& x : l->all) if (x->kind == LibSound::Break) a.push_back(*x);
        auto side = [&](P& z, int m) { for (int i = 0; i < 60; ++i) { if (m == 0) z.library->star(a[(size_t) i], true); else z.library->tag(a[(size_t) i], { "SIDE" + juce::String(i) }); if (i % 7 == 0) wait(1); } };
        std::thread t1([&] { side(p, 0); }), t2([&] { side(q.p, 1); });
        t1.join();
        t2.join();
        done(p);
        done(q.p);
        l = looked(p);
        int both = 0;
        for (int i = 0; i < 60; ++i) for (auto& x : l->all) if (x->key == a[(size_t) i].key) both += x->star && x->tags.contains("SIDE" + juce::String(i));
        check(both == 60, "two plugins writing at once keep both sides (" + juce::String(both) + " of 60)");
    }
    const auto f = h.dir.getChildFile("library.txt");
    auto t = f.loadFileAsString();
    check(t.startsWith("LOAF BREAKER library 1\n") && h.dir.findChildFiles(juce::File::findFiles, false).size() == 1, "one index file, nothing left beside it");
    f.replaceWithText(t.trimEnd() + "\tmore of a later version\nWHAT 1\t*\t0\t\t\tkept\n");
    p.library->look();
    done(p);
    msg([&] { p.library->star(*one(*l, KICK, "INDUSTRIAL"), false); });
    done(p);
    t = f.loadFileAsString();
    check(t.contains("\tmore of a later version") && t.contains("WHAT 1\t*\t0\t\t\tkept"), "what a later version wrote is kept");
    f.replaceWithText("someone else's file");
    msg([&] { p.library->star(*one(*l, KICK, "SPINE"), true); });
    done(p);
    check(f.loadFileAsString() == "someone else's file" && p.library->said().isNotEmpty(), "a file that isn't ours is never written over, and it is said");
    f.deleteFile();
    const double t0 = nowMs();
    while (! f.existsAsFile() && nowMs() - t0 < 20000) wait(20);
    check(f.existsAsFile() && f.loadFileAsString().contains("*"), "and tried again later");
    done(p);
}

void lines(Rig& r)                                // lines of text
{
    auto& p = r.p;
    auto l = looked(p);
    std::vector<LibSound> v;
    for (auto& e : l->all) if (e->kind <= LibSound::Drum && v.size() < 40) v.push_back(p.library->sound(*e));
    v.push_back({ LibSound::Pattern, 0, juce::String(juce::CharPointer_UTF8("\xe2\x98\x85 F\xc3\xa9roce #2")), pattern(p, 0) });
    juce::String said;
    int most = 0;
    for (auto& s : v) {
        const auto t = Library::toText(s);
        most = juce::jmax(most, t.length());
        LibSound o;
        const bool ok = p.library->fromText("listen: " + t.substring(0, 60) + "\r\n  " + t.substring(60) + " (new)", o, said);
        check(t.containsOnly("0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz:") && ok && o.kind == s.kind && o.block == s.block && o.name == s.name,
              "a line of " + s.name + " comes back: " + said);
    }
    juce::Random g(11);
    LibSound o;
    int cut = 0, changed = 0, why = 0, any = 0, saidAll = 0;
    const int N = 10000;
    for (int i = 0; i < N; ++i) {
        const auto& s = v[(size_t) g.nextInt((int) v.size())];
        auto t = Library::toText(s);
        const int from = t.indexOfChar(':') + 1;
        if (i % 3 == 0) {
            t = t.substring(0, from + g.nextInt(t.length() - from));
            const bool ok = Library::readText(t, o, said);
            cut += ! ok && (said.contains("cut") || said.contains("begin"));
        } else if (i % 3 == 1) {
            const int at = from + g.nextInt(t.length() - from);
            const juce::juce_wchar was = t[at], c = "0123456789ABCXYZabcxyz"[g.nextInt(22)];
            t = t.substring(0, at) + juce::String::charToString(c == was ? (was == 'q' ? 'r' : 'q') : c) + t.substring(at + 1);
            const bool ok = Library::readText(t, o, said);
            changed += ! ok;
            why += said.contains("changed");
        } else {
            juce::MemoryBlock b((size_t) g.nextInt(700) + 1);
            g.fillBitsRandomly(b.getData(), b.getSize());
            for (size_t k = 0; k < b.getSize(); ++k) if (g.nextInt(3)) b[k] = (char) ("0123456789ABCXYZabcxyz:. "[(uint8_t) b[k] % 25]);
            juce::String x = juce::String::fromUTF8(static_cast<const char*>(b.getData()), (int) b.getSize());
            if (i % 2) x = juce::String(i % 4 == 1 ? "LBKICK1:" : "LBDRUM1:") + x;
            any += ! Library::readText(x, o, said);
        }
        saidAll += said.endsWithChar('.');
    }
    check(cut == (N + 2) / 3, "a cut line is refused and says so (" + juce::String(cut) + ")");
    check(changed == (N + 1) / 3 && why > changed - 20, "a changed line is refused and says so (" + juce::String(changed) + ", " + juce::String(why) + ")");   // (one letter
                                                  // in the head, once in 256: it says cut)
    check(any == N / 3 && saidAll == N, "anything else is refused, in a sentence (" + juce::String(any) + ", " + juce::String(saidAll) + ")");
    std::printf("  the longest line: %d letters\n", most);
}

void many(Rig& r, Home& h)                        // 5,000 of them
{
    auto& p = r.p;
    static const char* const W[8] = { "DEEP", "HARD", "RUSTY", "BIG", "COLD", "LAST", "NIGHT", "BUNKER" };
    const auto dir = h.dir.getChildFile("Kicks").getChildFile("MANY");
    dir.createDirectory();
    const auto k0 = p.kickRead(nullptr, 0);
    juce::MemoryBlock all;
    p.silent(false, [&](Core& c) {                // (five thousand different kicks: SUB's PITCH and DECAY, PUNCH's LEVEL)
        for (int i = 0; i < 5000; ++i) {
            juce::MemoryBlock b(k0);
            float f;
            std::memcpy(&f, static_cast<char*>(b.getData()) + 8, 4);
            f = 0.0001f * (float) (i + 1);
            std::memcpy(static_cast<char*>(b.getData()) + 8, &f, 4);
            all.append(b.getData(), c.kickSize());
        }
    });
    const size_t n = all.getSize() / 5000;
    for (int i = 0; i < 5000; ++i)
        dir.getChildFile(juce::String(W[i % 8]) + " " + W[i / 8 % 8] + " " + juce::String(i) + ".lbkick").replaceWithData(static_cast<char*>(all.getData()) + (size_t) i * n, n);
    double t0 = nowMs();
    auto l = looked(p);
    const double first = nowMs() - t0;
    t0 = nowMs();
    l = looked(p);
    const double next = nowMs() - t0;
    check(count(*l, KICK, LibEntry::InFile) >= 5000, "5,000 kicks are read (" + juce::String(count(*l, KICK, LibEntry::InFile)) + ")");
    double worst = 0.0;
    size_t hits = 0;
    for (auto* w : { "d", "de", "deep", "deep h", "deep ha", "hard deep 12", "kick rusty night", "nothing at all" })
        for (auto o : { LibAsk::Name, LibAsk::Date }) {
            LibAsk a;
            a.words = w;
            a.order = o;
            double best = 1.0e9;
            for (int k = 0; k < 3; ++k) { t0 = nowMs(); hits += Library::find(*l, a).size(); best = juce::jmin(best, nowMs() - t0); }
            worst = juce::jmax(worst, best);
        }
    check(hits > 0 && worst < 100.0, "found as fast as typing (" + juce::String(worst, 2) + " ms)");
    LibAsk a;
    a.words = "HARD deep";
    a.kinds = KICK;
    const auto v = Library::find(*l, a);
    bool right = ! v.empty();
    for (int i : v) right = right && l->all[(size_t) i]->name.contains("DEEP") && l->all[(size_t) i]->name.contains("HARD");
    for (size_t i = 1; i < v.size(); ++i) right = right && l->all[(size_t) v[i - 1]]->name.compareNatural(l->all[(size_t) v[i]]->name) <= 0;
    check(right, "words in any order, the names in order");
    t0 = nowMs();
    msg([&] { p.library->star(*l->all[100], true); });
    const double star = nowMs() - t0;
    done(p);
    a = {};
    a.starred = true;
    check(Library::find(*p.library->list(), a).size() >= 1 && star < 200.0, "a star among them");
    std::printf("  5,000 files: read the first time in %.0f ms, looked at again in %.0f ms; the slowest search %.2f ms; a star %.1f ms\n", first, next, worst, star);
    dir.deleteRecursively();
    looked(p);
}

// ---- heard in the beat ----
struct Play                                       // one run of the plugin in a DAW, its output kept
{
    Rig r;
    P& p { r.p };
    std::vector<float> out;
    double longest = 0.0;
    Play(const juce::MemoryBlock* pr, double bpm, double rate = 44100.0) : r(rate, 256, pr) { r.bpm = bpm; }
    void run(int blocks)
    {
        for (int k = 0; k < blocks; ++k) {
            const double t0 = nowMs();
            r.run(1);
            longest = juce::jmax(longest, nowMs() - t0);
            for (int i = 0; i < 256; ++i) { out.push_back(r.buf.getSample(0, i)); out.push_back(r.buf.getSample(1, i)); }
            // (faster than the music goes: its thread waited for, as it never has to be)
            const double t = nowMs();
            while (p.library->ear().state() == Hear::InTheBeat && p.library->ear().aheadMs() < 400.0 && p.ahead.heard() && nowMs() - t < 3000.0) wait(1);
        }
    }
    void to(int block) { run(block - at()); }
    int at() const { return (int) out.size() / 512; }   // (blocks)
    // the core's count less the frames given out (at 44.1 kHz: some of the core's may never be, where the DAW starts)
    int64_t shift() const { return p.ahead.now() - (int64_t) out.size() / 2; }
    void starts() { run(40); r.playing = true; }
    bool listens(const LibSound& s) { bool ok = false; msg([&] { ok = p.library->listen(s); }); return ok; }
};
bool waits(P& p, Hear::State s) { const double t0 = nowMs(); while (p.library->ear().state() != s && nowMs() - t0 < 20000) wait(1); return p.library->ear().state() == s; }
double apart(const std::vector<float>& a, const std::vector<float>& b, int64_t from, int64_t to)   // (frames; the furthest two samples)
{
    double m = 0.0;
    for (auto i = (size_t) (2 * from); i < (size_t) (2 * to) && i < a.size() && i < b.size(); ++i) m = juce::jmax(m, std::abs((double) a[i] - b[i]));
    return m;
}
double unlike(const std::vector<float>& a, const std::vector<float>& b, int64_t from, int64_t to)   // (their lows, 5 ms at a time: 0 the same, 1 nothing alike)
{
    double d = 0.0, e = 0.0, x = 0.0, y = 0.0;
    for (auto i = from; i < to && 2 * i < (int64_t) juce::jmin(a.size(), b.size()); ++i) {
        x += 0.02 * (a[(size_t) (2 * i)] - x);
        y += 0.02 * (b[(size_t) (2 * i)] - y);
        d += (x - y) * (x - y);
        e += x * x + y * y;
    }
    return e > 0.0 ? d / e : 0.0;
}
double steepest(const std::vector<float>& a, int64_t from, int64_t to)
{
    double m = 0.0;
    for (auto i = juce::jmax((int64_t) 1, from); i < to && 2 * i < (int64_t) a.size(); ++i) m = juce::jmax(m, std::abs((double) a[(size_t) (2 * i)] - a[(size_t) (2 * i - 2)]));
    return m;
}
// how far `a` is from going evenly out of x into y in AheadBox::FADE frames from `from` on
double fade(const std::vector<float>& a, const std::vector<float>& x, const std::vector<float>& y, int64_t from)
{
    double m = 0.0;
    for (int i = 0; i < AheadBox::FADE; ++i)
        for (int c = 0; c < 2; ++c) {
            const auto k = (size_t) (2 * (from + i) + c);
            const double w = (i + 1.0) / AheadBox::FADE;
            m = juce::jmax(m, std::abs(a[k] - (x[k] + (y[k] - x[k]) * w)));
        }
    return m;
}
// one sound heard in the beat and let go: `in` puts it in the core for real, in another run of the same music (exact: to the sample; else as an ear has it)
void beat(const juce::String& what, const LibSound& s, const std::function<bool(Core&)>& in, const juce::MemoryBlock& pr, bool exact, double bpm = 150.0)
{
    const int ASK = 300, L = exact ? 900 : 1500, E = L + 600;
    Play a(&pr, bpm), c(&pr, bpm), b(&pr, bpm);
    a.starts();
    a.to(ASK);
    const auto was = project(a.p);
    check(a.listens(s) && waits(a.p, Hear::InTheBeat), what + ": it is heard in the beat");
    const auto& ear = a.p.library->ear();
    const int64_t f0 = ear.seededAt() - a.shift(), f1 = ear.from() - a.shift();   // (frames given out)
    const double ready = ear.readyMs();
    a.to(L);
    check(ear.loops() == 1, what + ": worked out once (" + juce::String(ear.loops()) + ")");
    const double most = a.longest;
    msg([&] { a.p.library->leave(); });
    a.to(E);
    check(waits(a.p, Hear::Nothing) && ! a.p.ahead.heard(), what + ": let go, the loop that plays is there again");
    const auto now = project(a.p);
    c.starts();
    c.to(E);
    b.starts();
    b.to((int) (f0 / 256));
    check(f0 % 256 == 0 && b.p.hand("IN", in), what + ": put in the other run");
    // (a break lands at the loop's end in the other run, and its first round isn't quite its second: heard here, the second)
    const int64_t round = s.kind == LibSound::Break ? 141120 : 0;
    b.to(L + (int) (round / 256) + 210);
    b.out.erase(b.out.begin(), b.out.begin() + (std::ptrdiff_t) (2 * round));
    const double before = apart(a.out, c.out, 0, f1 - AheadBox::FADE), after = apart(a.out, c.out, (L + 200) * 256, E * 256),
                 with = exact ? apart(a.out, b.out, f1, L * 256) : unlike(a.out, b.out, f1, L * 256), other = unlike(a.out, c.out, f1, L * 256);
    check(before <= 0.0, what + ": nothing changes before its beat (" + juce::String(before, 6) + ")");
    check(exact ? with <= 0.0 : with < 0.05, what + ": what is heard is the loop with it in (" + juce::String(with, 6) + ")");
    check(other > (exact ? 0.001 : 2.0 * with), what + ": and not the loop as it was (" + juce::String(other, 4) + ")");
    check(after <= 0.0, what + ": back, sample for sample (" + juce::String(after, 6) + ")");
    if (exact) {
        const double in5 = fade(a.out, c.out, b.out, f1 - AheadBox::FADE);
        double out5 = 9.0;                        // (it goes back from a beat or from where it was: found, the first frame that isn't the sound's)
        int64_t f2 = L * 256;
        while (f2 < (L + 200) * 256 && std::abs(a.out[(size_t) (2 * f2)] - b.out[(size_t) (2 * f2)]) <= 0.0f && std::abs(a.out[(size_t) (2 * f2 + 1)] - b.out[(size_t) (2 * f2 + 1)]) <= 0.0f) ++f2;
        for (int k = 0; k < 64; ++k) out5 = juce::jmin(out5, fade(a.out, b.out, c.out, f2 - k));
        check(in5 < 1.0e-4 && out5 < 1.0e-4, what + ": in and out in 5 ms, evenly (" + juce::String(in5, 6) + ", " + juce::String(out5, 6) + ")");
    }
    check(steepest(a.out, f1 - AheadBox::FADE, f1 + 8) <= 1.2 * juce::jmax(steepest(b.out, 0, L * 256), steepest(c.out, 0, E * 256)), what + ": no click");
    check(was == now, what + ": the project isn't touched");
    std::printf("  %s: ready in %.0f ms, heard %.0f ms after; the longest block %.2f ms (without: %.2f); unlike %.4f, without it %.4f\n", what.toRawUTF8(), ready,
                (double) (f1 - f0) / 44.1, most, c.longest, with, other);
}
bool finite(const std::vector<float>& a) { for (float x : a) if (! (std::abs(x) < 8.0f)) return false; return true; }
double loud(const std::vector<float>& a, int64_t from, int64_t to) { double m = 0.0; for (auto i = (size_t) (2 * from); i < (size_t) (2 * to) && i < a.size(); ++i) m = juce::jmax(m, std::abs((double) a[i])); return m; }

// a hand going down the list, taking one, the DAW stopped and started, other rates
void browsing(const std::vector<LibSound>& v, const juce::MemoryBlock& pr)
{
    {
        Play a(&pr, 172.3);
        a.starts();
        a.to(300);
        double most = 0.0;
        for (auto& s : v) {                       // (one every 200 ms: what is asked last is what is heard)
            a.listens(s);
            a.run(35);
            if (s.name != v.back().name) continue;
            check(waits(a.p, Hear::InTheBeat), "the last one asked is heard");
        }
        a.run(300);
        const auto& ear = a.p.library->ear();
        most = ear.readyMs();
        check(a.p.ahead.heard() && ear.state() == Hear::InTheBeat && ear.aheadMs() > 300.0, "it goes on, worked out ahead (" + juce::String(ear.aheadMs(), 0) + " ms)");
        // a hand on the machine meanwhile: heard with it
        const int was = ear.loops();
        a.p.hand("TURNED", [](Core& k) { lb_xknob_t x[8]; return k.xStep({ 1, 71, 0, 0 }, 0, -4, x) != 0; });
        const double t0 = nowMs();
        while (ear.loops() == was && nowMs() - t0 < 5000) { a.run(1); wait(2); }
        check(ear.loops() == was + 1, "a setting turned meanwhile: worked out again with it");
        a.run(200);
        msg([&] { a.p.library->leave(); });
        a.run(300);
        check(waits(a.p, Hear::Nothing), "let go");
        check(finite(a.out), "no wild number");
        std::printf("  %d sounds gone through: the last ready in %.0f ms\n", (int) v.size(), most);
    }
    {                                             // taken while it is heard
        Play a(&pr, 150.0), b(&pr, 150.0);
        a.p.windowOpen(true);                     // (the history is kept while somebody looks)
        a.run(1);
        wait(100);
        b.run(1);
        a.starts();
        b.starts();
        a.to(300);
        a.listens(v[0]);
        waits(a.p, Hear::InTheBeat);
        a.to(500);
        bool ok = false;
        msg([&] { ok = a.p.library->take(v[0]); });
        b.to(500);
        msg([&] { ok = b.p.library->take(v[0]) && ok; });
        a.to(1200);
        b.to(1200);
        check(ok && a.p.library->ear().loops() == 1 && waits(a.p, Hear::Nothing), "taken: it isn't worked out again");
        check(apart(a.out, b.out, 800 * 256, 1200 * 256) <= 0.0, "taken: the loop that plays has it, to the sample");
        LoafBreakerProcessor::HistView h;
        uint32_t serial = 0;
        for (int i = 0; i < 200 && ! h.undo; ++i) { a.run(4); wait(5); a.p.histIfNew(serial, h); }
        check(h.undo && h.undoWhat.contains(v[0].name), "one step of UNDO, by its name: " + h.undoWhat);
        a.listens(v[1]);                          // UNDO while another is heard: it is heard in the loop as it is now
        check(waits(a.p, Hear::InTheBeat), "another heard after it");
        a.run(100);
        const int was = a.p.library->ear().loops();
        a.p.history(LoafBreakerProcessor::HistUndo);
        const double t0 = nowMs();
        while (a.p.library->ear().loops() == was && nowMs() - t0 < 5000) { a.run(1); wait(2); }
        check(a.p.library->ear().loops() > was, "UNDO meanwhile: worked out again");
        a.p.windowOpen(false);
    }
    {                                             // the DAW stopped while it is heard, then on again; then let go of while stopped
        Play a(&pr, 150.0);
        a.starts();
        a.to(300);
        a.listens(v[0]);
        waits(a.p, Hear::InTheBeat);
        a.to(500);
        a.r.playing = false;
        a.run(700);
        check(! a.p.ahead.heard() && loud(a.out, 1150 * 256, 1200 * 256) < 0.001, "the DAW stops: silence (" + juce::String(loud(a.out, 1150 * 256, 1200 * 256), 5) + ")");
        a.r.playing = true;
        a.run(40);
        const double t0 = nowMs();
        while (! a.p.ahead.heard() && nowMs() - t0 < 10000) { a.run(1); wait(1); }
        check(a.p.ahead.heard(), "the DAW starts again: heard in the beat again");
        a.r.playing = false;
        a.run(200);
        msg([&] { a.p.library->leave(); });
        a.run(20);
        check(waits(a.p, Hear::Nothing) && finite(a.out), "let go while it is stopped");
        Hear::keepMs = 50;
        const double t1 = nowMs();
        while (a.p.library->ear().loaded() && nowMs() - t1 < 10000) { a.run(1); wait(5); }
        check(! a.p.library->ear().loaded(), "its core let go of when nobody listens any more");
        Hear::keepMs = 60000;
        a.r.playing = true;
        a.run(400);                               // (it starts on a bar)
        check(a.listens(v[1]) && waits(a.p, Hear::InTheBeat), "and made again");
    }
    for (const double rate : { 48000.0, 96000.0 }) {
        Play a(&pr, 170.0, rate), c(&pr, 170.0, rate);
        a.starts();
        a.to(400);
        a.listens(v[0]);
        waits(a.p, Hear::InTheBeat);
        a.run(1200);
        const int L = a.at();
        check(a.p.library->ear().loops() == 1, juce::String(rate, 0) + ": worked out once (" + juce::String(a.p.library->ear().loops()) + ")");
        msg([&] { a.p.library->leave(); });
        a.run(900);
        c.starts();
        c.to(a.at());
        check(apart(a.out, c.out, 0, 400 * 256) <= 0.0 && apart(a.out, c.out, (L + 450) * 256, a.at() * 256) <= 0.0 && unlike(a.out, c.out, 600 * 256, L * 256) > 0.05,
              juce::String(rate, 0) + ": in and back, sample for sample");
    }
}

void alone(const std::vector<LibSound>& v, const juce::MemoryBlock& pr)   // stopped: once
{
    Play a(&pr, 150.0);
    a.run(200);
    const auto was = project(a.p);
    for (auto& s : v) {
        const int from = a.at();
        check(a.listens(s) && waits(a.p, Hear::Alone), "stopped, " + s.name + " is heard alone");
        a.run(60);
        const double l = loud(a.out, from * 256, a.at() * 256);
        check(l > 0.01, "stopped, " + s.name + ": something is heard (" + juce::String(l, 3) + ")");
        std::printf("  alone: %s in %.0f ms\n", s.name.toRawUTF8(), a.p.library->ear().readyMs());
    }
    const int at = a.at();
    msg([&] { a.p.library->leave(); });
    a.run(60);
    check(loud(a.out, (at + 20) * 256, (at + 60) * 256) < 0.001, "let go: silence");
    check(project(a.p) == was && finite(a.out), "the project isn't touched");
    check(steepest(a.out, at * 256, (at + 60) * 256) <= 1.05 * steepest(a.out, 0, at * 256), "cut without a click");
}

void inTheBeat(Rig& r)
{
    auto l = looked(r.p);
    const auto pr = [] { Play x(nullptr, 150.0); x.run(10); steps(x.p, 0); x.run(200); return project(x.p); }();
    const auto roller = [] { Play x(nullptr, 150.0); x.run(10); x.p.hand("S", [](Core& c) { for (int i = 0; i < 8; ++i) c.step(1, i % 2, (i * 2) % 16, 0, 0); return true; }); x.run(20); return pattern(x.p, 0); }();
    auto get = [&](int kinds, const char* n) { return r.p.library->sound(*one(*l, kinds, n)); };
    auto raw = [](const LibSound& s) { return static_cast<const uint8_t*>(s.block.getData()); };
    const auto kick = get(KICK, "DOOMCORE"), snare = get(DRUM, "PISTON"), brk = get(BREAK, "SPORT 121");
    const LibSound pat { LibSound::Pattern, 0, "ROLLER", roller };
    beat("a kick", kick, [&](Core& c) { return c.kickPut(-1, raw(kick)) != 0; }, pr, true);
    beat("a snare", snare, [&](Core& c) { return c.drumPut(0, -1, raw(snare)) != 0; }, pr, true);
    beat("a pattern", pat, [&](Core& c) { return c.patPut(0, raw(pat)) != 0; }, pr, true);
    beat("a break", brk, [&](Core& c) { c.breakGo(brk.sub); return true; }, pr, true);
    beat("a kick at 170", kick, [&](Core& c) { return c.kickPut(-1, raw(kick)) != 0; }, pr, false, 170.0);
    browsing({ kick, snare, pat, brk, get(KICK, "SPINE"), get(BREAK, "AMEN20 164"), get(KICK, "MILLENNIUM") }, pr);
    alone({ kick, snare, pat, brk }, pr);
}
}

int parts::partLibrary(const juce::StringArray& args)
{
    Home h;
    Rig r;
    r.run(64);
    if (args.contains("beat")) { inTheBeat(r); return 0; }
    listed(r);
    outAndIn(r, h);
    named(r);
    index(r, h);
    lines(r);
    many(r, h);
    inTheBeat(r);
    return 0;
}
