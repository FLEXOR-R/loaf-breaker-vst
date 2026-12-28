// lbparts library: the sounds and patterns kept: found, named, written, read again; a folder of its own under the temporary one, never the player's
#include "Parts.h"
#include "../Source/Library.h"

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
    if (! r.p.ownEdition()) check(count(*l, KICK) == 20, "a new project's kicks are the built-in ones, listed once (" + juce::String(count(*l, KICK)) + ")");
    auto* t = one(*l, KICK, "MILLENNIUM");
    check(t != nullptr && t->autoTags.contains("TUNED TO F#") && t->facts.contains("TUNED TO F#1"), "MILLENNIUM says its note" + (t != nullptr ? ": " + t->facts : juce::String()));
    auto* b = one(*l, BREAK, "AMEN20 164");
    check(b != nullptr && b->autoTags.contains("164 BPM"), "a break says its tempo");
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
    l = looked(p);
    check(l->bad == 3, "three files that can't be read are said (" + juce::String(l->bad) + "): " + l->badNames.joinIntoString(", "));
    if (k != nullptr) k->file.copyFileTo(dir.getChildFile("SAME SOUND.lbkick"));
    l = looked(p);
    auto* again = one(*l, KICK, odd);
    check(again != nullptr && again->also.contains("SAME SOUND"), "the same sound in two files is one line");
    LibAsk a;
    a.words = "sound same";
    check(Library::find(*l, a).size() == 1, "found by its other name too");
    for (auto& f : dir.findChildFiles(juce::File::findFiles, false)) f.deleteFile();
    h.dir.getChildFile("Drums").getChildFile("CUT.lbdrum").deleteFile();
    l = looked(p);
    check(l->bad == 0 && again->also.size() > one(*l, KICK, odd)->also.size(), "files gone are gone at the next look");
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
}

int parts::partLibrary(const juce::StringArray&)
{
    Home h;
    Rig r;
    r.run(64);
    listed(r);
    outAndIn(r, h);
    named(r);
    index(r, h);
    lines(r);
    many(r, h);
    return 0;
}
