// Library.h says what this is
#include "PluginProcessor.h"
#include "Library.h"
#include "Hear.h"
#include <mutex>

static double nowMs() { return juce::Time::getMillisecondCounterHiRes(); }
static const uint8_t* bytes(const juce::MemoryBlock& b) { return static_cast<const uint8_t*>(b.getData()); }
static juce::String txt(const char* t) { return juce::String(juce::CharPointer_UTF8(t)).trim(); }
struct KindOf { const char *dir, *ext, *key; };
static constexpr KindOf KINDS[LibSound::KINDS] = { { "Kicks", ".lbkick", "KICK" }, { "Patterns", ".lbpattern", "PATTERN" }, { "Drums", ".lbdrum", "DRUM" },
                                                   { "", "", "BREAK" }, { "Presets", ".lbpreset", "PRESET" } };

const char* Library::kindName(int kind, int sub)
{
    if (kind == LibSound::Drum) return sub == 0 ? "SNARE" : sub == 1 ? "HAT" : "CLAP";
    return kind >= 0 && kind < LibSound::KINDS ? KINDS[kind].key : "";
}
static juce::String keyOf(int kind, uint32_t crc) { return juce::String(KINDS[kind].key) + " " + juce::String::toHexString((int) crc).paddedLeft('0', 8).toUpperCase(); }
juce::File Library::home(int kind) { return kind == LibSound::Kick ? Fm1Desk::kicks() : Fm1Desk::home().getChildFile(KINDS[kind].dir); }

Library::Library(LoafBreakerProcessor& p) : proc(p), hear(std::make_unique<Hear>(p)) {}
Library::~Library()
{
    alive->store(false);
    hear.reset();
    files.signalThreadShouldExit();
    files.notify();
    files.stopThread(20000);
}

// ---- its thread ----

void Library::post(std::function<void()> f, bool must)
{
    {
        const juce::ScopedLock sl(postLock);
        jobs.push_back({ std::move(f), must });
        todo++;
        if (! files.isThreadRunning()) files.startThread(juce::Thread::Priority::low);
    }
    files.notify();
}

void Library::run()
{
    auto next = [this](Job& j) {
        const juce::ScopedLock sl(postLock);
        if (jobs.empty()) return false;
        j = std::move(jobs.front());
        jobs.pop_front();
        return true;
    };
    while (true) {
        const bool leaves = files.threadShouldExit();
        Job j;
        if (next(j)) {
            if (j.must || ! leaves) j.f();
            todo--;
        } else if (leaves) break;
        else {
            if (bench.loaded() && nowMs() - benchAt > 60000.0) bench.unload();
            bool again;
            { const juce::ScopedLock sl(dataLock); again = ! ops.empty() && nowMs() > retryAt; }
            if (again) writeIndex();
            files.wait(1000);
        }
    }
    bench.unload();
}

void Library::later(Then then, bool ok, const juce::String& s)
{
    if (then) juce::MessageManager::callAsync([then, ok, s, a = alive] { if (a->load()) then(ok, s); });
}

bool Library::benchUp()
{
    benchAt = nowMs();
    if (bench.loaded()) return true;
    juce::String e;
    if (! bench.load(e)) { const juce::ScopedLock sl(dataLock); trouble = e; return false; }
    bench.give(Core::plugins());
    bench.roles(1);
    bench.init(100);
    factory(bench);                               // (as it is when it starts, before anything is put in it)
    return true;
}

// ---- what a sound says of itself ----

bool Library::describe(Core& c, Raw& r)
{
    r.good = false;
    r.facts.clear();
    r.autoTags.clear();
    auto& b = r.s.block;
    if (r.s.kind == LibSound::Kick) {
        if (b.getSize() < 8 || b.getSize() > c.kickSize()) return false;
        b.setSize(c.kickSize(), true);            // (one of 0.9.82 or before is shorter: the core reads its length in it)
        if (! c.kickPut(-1, bytes(b))) return false;
        char t[64] {};
        c.kickName(bytes(b), t, sizeof t);
        if (r.s.name.isEmpty()) r.s.name = txt(t);
        const lb_xaddr_t ad[3] = { { 1, 72, 0, 0 }, { 1, 71, 0, 0 }, { 1, 74, 0, 0 } };   // (BODY's PITCH, SUB, BASS)
        lb_xknob_t x[12] {};
        c.xRead(ad, 3, x);
        auto knob = [&](int page, const char* name) {
            for (int k = 0; k < 4; ++k) if (juce::String(x[4 * page + k].name).trim() == name) return txt(x[4 * page + k].val);
            return juce::String();
        };
        const auto note = knob(0, "NOTE"), tune = knob(0, "TUNE"), decay = knob(1, "DECAY"), rumble = knob(2, "RUMBLE");
        juce::StringArray f;
        const bool on = note.isNotEmpty() && note != "FREE" && note != "OFF";
        if (on) f.add("TUNED TO " + note);
        if (tune.isNotEmpty() && tune.getIntValue() != 0) f.add("TUNE " + tune);
        else if (on) r.autoTags.add("TUNED TO " + note.trimCharactersAtEnd("-0123456789"));
        if (decay.isNotEmpty()) f.add("DECAY " + decay);
        if (decay.endsWith("MS")) {               // (its body's own DECAY: what is played over it can ring longer)
            const int ms = decay.getIntValue();
            if (ms >= 1000) r.autoTags.add("LONG");
            else if (ms > 0 && ms <= 450) r.autoTags.add("SHORT");
        }
        if (rumble.isNotEmpty() && rumble != "OFF") { f.add("RUMBLE " + rumble); r.autoTags.add("RUMBLE"); }
        r.facts = f.joinIntoString(", ");
    } else if (r.s.kind == LibSound::Drum) {
        if (b.getSize() != c.drumSize()) return false;
        int v = 0;
        while (v < 3 && ! c.drumPut(v, -1, bytes(b))) ++v;   // (whose it is: the core takes a snare in a snare's place alone)
        if (v == 3) return false;
        r.s.sub = v;
        char t[64] {};
        c.drumName(bytes(b), t, sizeof t);
        if (r.s.name.isEmpty()) r.s.name = txt(t);
        r.facts = kindName(LibSound::Drum, v);
    } else if (r.s.kind == LibSound::Pattern) {
        lb_patinfo_t o {};
        if (b.getSize() != c.patSize() || ! c.patInfo(bytes(b), &o)) return false;
        static const char* const WHO[5] = { "KICK ", "SNARE ", "HAT ", "CLAP ", "BREAK STEPS " };
        juce::StringArray f;
        const juce::String bars = juce::String(o.bars) + (o.bars == 1 ? " BAR" : " BARS");
        f.add(bars);
        r.autoTags.add(bars);
        for (int i = 0; i < 5; ++i) if (o.hits[i] > 0) f.add(WHO[i] + juce::String(o.hits[i]));
        const auto brk = txt(o.brkname), seq = txt(o.bseqname);
        if (brk.isNotEmpty()) f.add("ITS BREAK " + brk);
        if (o.kick > 0) f.add("ITS KICK " + juce::String(o.kick));
        if (seq.isNotEmpty() && o.bseq != 0) f.add("BRK SEQ " + seq);
        r.facts = f.joinIntoString(", ");
        std::memcpy(r.look, o.pic, sizeof r.look);
        r.s.sub = o.kick == 0 && o.brk == 0 && brk.isEmpty() && o.bseq == 0 && o.hits[0] + o.hits[1] + o.hits[2] + o.hits[3] + o.hits[4] == 0 ? 1 : 0;   // (1: nothing in it)
    } else
        return false;
    r.crc = c.pieceCrc(bytes(b));
    r.block = std::make_shared<const juce::MemoryBlock>(b);
    return r.good = r.crc != 0;
}

// what the plugin comes with: the built-in kicks and drums of the firmware everybody has, by its own PRESET and SOUND lists, which are the same in
// FLEXOR's edition (whose memories start with other kicks: never read here). A pattern: none is written ready
const Library::Factory& Library::factory(Core& c)
{
    static std::mutex m;
    static Factory f;
    const std::lock_guard<std::mutex> g(m);
    if (! f.all.empty()) return f;
    const lb_xaddr_t pre { 1, 64, 0, 0 };
    lb_xknob_t after[8] {};
    auto model = std::make_unique<lb_model_t>();
    auto list = std::make_unique<lb_opts_t>();
    c.model(model.get());
    const int hand = juce::jlimit(0, 19, model->kslot - 1);
    std::map<juce::String, uint32_t> fresh;
    juce::MemoryBlock b(c.kickSize());
    auto* q = static_cast<uint8_t*>(b.getData());
    for (int k = 0; k < 20; ++k) {
        char t[64] {};
        if (! c.kickRead(nullptr, 0, k, q)) continue;
        f.born.insert(c.pieceCrc(q));
        if (c.edition() == 0 && c.kickName(q, t, sizeof t)) fresh[txt(t)] = c.pieceCrc(q);
    }
    c.xOptions(pre, 0, list.get());
    std::vector<Raw> v;
    auto kick = [&] { Raw r; if (c.kickRead(nullptr, 0, hand, q)) { r.s.block = b; v.push_back(r); } };
    for (int i = 0; i < list->n; ++i) {
        const juce::String o = list->v[i];
        if (o == "OWN" || o.startsWith("COPY")) continue;
        if (c.xPick(pre, 0, list->v[i], after)) kick();
    }
    static const char* const MADE[9][2] = { { "LOW", "HARD" }, { "808", "FILTH" }, { "TERROR", "SOLID" }, { "GRIT", "HARD" }, { "REESE", "HARD" }, { "MOTOR", "HAVEN" },
                                            { "GROWL", "HARD" }, { "GRAVEL", "SOLID" }, { "DEEP", "HARD" } };   // (a new FM-1's KICK 12 to 20: BASE + DIRT of its MAKE)
    const lb_xaddr_t make { 1, 65, 0, 0 };
    for (auto& p : MADE)
        if (c.xPick(make, 0, p[0], after) && c.xPick(make, 1, p[1], after)) { kick(); v.back().s.name = juce::String(p[0]) + " + " + p[1]; }
    juce::MemoryBlock d(c.drumSize());
    for (int i = 0; i < 3; ++i) {
        const lb_xaddr_t snd { 2, 11, (uint8_t) (i + 1), 0 };
        list->n = 0;
        c.xOptions(snd, 0, list.get());
        for (int k = 0; k < list->n; ++k) {
            const juce::String o = list->v[k];
            if (o == "OWN" || o.startsWith("BREAK") || ! c.xPick(snd, 0, list->v[k], after)) continue;
            Raw r;
            r.s.kind = LibSound::Drum;
            if (c.drumRead(i, -1, static_cast<uint8_t*>(d.getData()))) { r.s.block = d; v.push_back(r); }
        }
    }
    for (auto& r : v)
        if (describe(c, r)) {
            auto it = fresh.find(r.s.name);
            if (r.s.kind == LibSound::Kick && it != fresh.end()) f.same[it->second] = r.crc;
            f.all.push_back(r);
        }
    return f;
}

// ---- the folders ----

void Library::scan()
{
    if (! benchUp()) return;
    std::set<juce::String> seen;
    std::vector<std::pair<juce::String, juce::File>> fresh;
    std::vector<int> kinds;
    for (int k = 0; k < LibSound::KINDS; ++k) {
        if (k == LibSound::Break) continue;
        const auto root = home(k);
        if (! root.isDirectory()) continue;
        for (const auto& it : juce::RangedDirectoryIterator(root, true, juce::String("*") + KINDS[k].ext, juce::File::findFiles, juce::File::FollowSymlinks::noCycles)) {
            if (files.threadShouldExit()) return;
            const auto f = it.getFile();
            if (! f.hasFileExtension(KINDS[k].ext) || it.isHidden()) continue;
            const auto path = f.getFullPathName();
            const auto date = it.getModificationTime().toMilliseconds();
            const auto size = it.getFileSize();
            seen.insert(path);
            auto o = onDisk.find(path);
            if (o != onDisk.end() && o->second.date == date && o->second.size == size) continue;
            Raw r;
            r.s.kind = k;
            r.date = date;
            r.size = size;
            r.folder = f.getParentDirectory() == root ? juce::String() : f.getParentDirectory().getRelativePathFrom(root).replaceCharacter('\\', '/');
            onDisk[path] = r;
            fresh.push_back({ path, f });
            kinds.push_back(k);
        }
    }
    for (auto it = onDisk.begin(); it != onDisk.end();) if (seen.count(it->first)) ++it; else it = onDisk.erase(it);
    double told0 = nowMs();
    for (size_t i = 0; i < fresh.size(); ++i) {
        if (files.threadShouldExit()) return;
        auto& r = onDisk[fresh[i].first];
        r.good = false;
        juce::FileInputStream in(fresh[i].second);
        if (in.openedOk()) {
            if (r.s.kind == LibSound::Preset) r.good = r.size > 16 && in.readInt() == 0x4C42524B && in.readInt() == 1;
            else if (r.size >= 8 && r.size <= 4096 && in.readIntoMemoryBlock(r.s.block, (juce::pointer_sized_int) r.size) == (size_t) r.size) describe(bench, r);
            r.s.name = fresh[i].second.getFileNameWithoutExtension();
        }
        benchAt = nowMs();
        if (nowMs() - told0 > 400.0) { publish(); told0 = nowMs(); }   // (a big library the first time: what is read so far)
    }
    scanned = true;
}

// the list made again from the files, the project, what the plugin comes with and the index
void Library::publish()
{
    if (! benchUp()) return;
    const auto& fac = factory(bench);
    {                                             // the index, when another plugin wrote it
        const auto f = indexFile();
        const auto d = f.getLastModificationTime().toMilliseconds();
        const auto n = f.getSize();
        bool other;
        { const juce::ScopedLock sl(dataLock); other = d != indexDate || n != indexSize; }
        if (other) {
            Index x;
            juce::String head;
            if (readIndex(x, head)) {
                const juce::ScopedLock sl(dataLock);
                apply(x, ops);
                index.swap(x);
                indexDate = d;
                indexSize = n;
            }
        }
    }
    std::vector<Held> held;
    if (readProject(held)) settle(held);
    auto out = std::make_shared<LibList>();
    std::map<juce::String, std::shared_ptr<LibEntry>> at;
    std::map<juce::String, int> rank;             // (whose name it goes by: a file's, the project's, the built-in's)
    auto add = [&](const juce::String& key, int kind, int sub, const juce::String& name, int level) -> LibEntry& {
        auto& e = at[key];
        if (e == nullptr) { e = std::make_shared<LibEntry>(); e->kind = kind; e->sub = sub; e->key = key; e->pic = (juce::uint64) (kind + 1) << 56 | (juce::uint64) key.hashCode64() >> 8; }
        auto& r = rank[key];
        if (level > r) { if (e->name.isNotEmpty() && e->name != name) e->also.addIfNotAlreadyThere(e->name); r = level; e->name = name; }
        else if (name.isNotEmpty() && name != e->name) e->also.addIfNotAlreadyThere(name);
        return *e;
    };
    auto facts = [](LibEntry& e, const Raw& r) {
        if (e.block != nullptr) return;
        e.crc = r.crc;
        e.block = r.block;
        e.facts = r.facts;
        e.autoTags = r.autoTags;
        std::memcpy(e.look, r.look, sizeof e.look);
    };
    for (auto& r : fac.all) {
        auto& e = add(keyOf(r.s.kind, r.crc), r.s.kind, r.s.sub, r.s.name, 1);
        e.where |= LibEntry::Factory;
        facts(e, r);
    }
    int nth = 0;
    for (auto& b : proc.breaks()) {
        if (b.name.isEmpty()) { nth++; continue; }   // (a break taken out: its number is nobody's)
        auto& e = add("BREAK " + b.name, LibSound::Break, 0, b.name, 1);
        e.sub = nth++;                            // (its number now)
        e.where |= b.cat == "MY BREAKS" ? LibEntry::InProject : LibEntry::Factory;
        const int bpm = b.name.fromLastOccurrenceOf(" ", false, false).getIntValue();
        juce::StringArray f;
        if (bpm >= 60 && bpm <= 300) { f.add(juce::String(bpm) + " BPM"); e.autoTags.add(f[0]); }
        if (b.cat.isNotEmpty()) f.add(b.cat);
        if (b.title.isNotEmpty()) f.add(b.title);
        e.facts = f.joinIntoString(", ");
    }
    {
        const juce::ScopedLock sl(dataLock);
        held = inProject;
        for (auto& h : held) if (const int s = slot(h.s.kind, h.at); s >= 0 && names[s].crc == h.crc) h.s.name = names[s].name;
    }
    std::map<uint32_t, Raw> now;
    for (auto& h : held) {
        auto t = told.find(h.crc);
        Raw r;
        if (t != told.end()) r = t->second;
        else { r.s = h.s; r.s.name.clear(); if (! describe(bench, r)) continue; }
        now[h.crc] = r;
        if (h.s.kind == LibSound::Pattern && r.s.sub == 1) continue;   // (nothing in it)
        auto same = fac.same.find(h.crc);
        const uint32_t crc = same != fac.same.end() ? same->second : h.crc;
        const auto call = h.s.name.isNotEmpty() ? h.s.name : h.s.kind == LibSound::Pattern ? "PATTERN " + juce::String(h.at + 1) : r.s.name.isNotEmpty() ? r.s.name : h.call;
        auto& e = add(keyOf(h.s.kind, crc), h.s.kind, h.s.sub, call.isNotEmpty() ? call : juce::String(kindName(h.s.kind, h.s.sub)), h.s.name.isNotEmpty() ? 2 : 1);
        e.where |= LibEntry::InProject;
        if (h.at >= 0) e.mems |= (juce::uint64) 1 << h.at;
        facts(e, r);
    }
    told.swap(now);
    for (auto& [path, r] : onDisk) {
        const juce::File f(path);
        if (! r.good) { if (r.size >= 0 && scanned) { out->bad++; if (out->badNames.size() < 20) out->badNames.add(f.getFileName()); } continue; }
        const auto key = r.s.kind == LibSound::Preset ? "PRESET " + (r.folder.isEmpty() ? r.s.name : r.folder + "/" + r.s.name) : keyOf(r.s.kind, r.crc);
        auto& e = add(key, r.s.kind, r.s.sub, r.s.name, 3);
        e.where |= LibEntry::InFile;
        if (e.file == juce::File() || r.date > e.date) { e.file = f; e.folder = r.folder; e.date = r.date; }
        facts(e, r);
    }
    {
        const juce::ScopedLock sl(dataLock);
        for (auto& [key, e] : at) {
            auto it = index.find(key);
            if (it != index.end()) {
                e->star = it->second.star;
                e->used = it->second.used;
                e->tags = juce::StringArray::fromTokens(it->second.tags, ",", "");
                e->tags.trim();
                e->tags.removeEmptyStrings();
                if (it->second.name.isNotEmpty() && it->second.name != e->name) { e->also.addIfNotAlreadyThere(e->name); e->name = it->second.name; }
            }
            if (e->crc != 0 && (e->where & LibEntry::InFile) != 0) if (auto& k = known[e->crc]; k.isEmpty()) k = e->name;   // (put in a memory it keeps it)
            e->also.removeString(e->name);
        }
    }
    juce::uint64 sum = (juce::uint64) out->bad * 31u + (scanned ? 1u : 0u);
    for (auto& [key, e] : at) {
        hayOf(*e);
        sum = sum * 1099511628211ull + (juce::uint64) std::hash<std::string>()(e->hay) + (juce::uint64) key.hashCode64() + (e->star ? 7u : 0u) + (juce::uint64) e->used * 3u
              + (juce::uint64) e->date * 5u + e->mems * 11u + (juce::uint64) e->where * 13u + (juce::uint64) (e->sub + 2) * 17u + (juce::uint64) e->file.hashCode64();
        out->all.push_back(e);
    }
    std::sort(out->all.begin(), out->all.end(), [](const auto& a, const auto& b) {
        const int c = a->name.compareNatural(b->name);
        return c != 0 ? c < 0 : a->key.compare(b->key) < 0; });
    out->whole = scanned, out->born = fac.born;
    if (sum == shownSum) return;
    shownSum = sum;
    out->serial = ++serials;
    std::shared_ptr<const LibList> l = out;
    { const juce::SpinLock::ScopedLockType sl(listLock); shown.swap(l); }
    sendChangeMessage();
}

void Library::hayOf(LibEntry& e)
{
    e.hay = (e.name + "\n" + e.also.joinIntoString("\n") + "\n" + e.tags.joinIntoString("\n") + "\n" + e.autoTags.joinIntoString("\n") + "\n" + e.facts + "\n" + e.folder + "\n"
             + KINDS[e.kind].key + "\n" + kindName(e.kind, e.sub)).toUpperCase().toStdString();
}

void Library::look()
{
    if (! looks.exchange(true)) post([this] { looks = false; scan(); publish(); });
}

void Library::again()
{
    if (! agains.exchange(true)) post([this] { agains = false; publish(); });
}

std::shared_ptr<const LibList> Library::list() const
{
    const juce::SpinLock::ScopedLockType sl(listLock);
    return shown;
}

juce::String Library::said() const { const juce::ScopedLock sl(dataLock); return trouble; }

std::vector<int> Library::find(const LibList& l, const LibAsk& a)
{
    std::vector<std::string> words;
    for (auto& w : juce::StringArray::fromTokens(a.words.toUpperCase(), true)) if (w.isNotEmpty()) words.push_back(w.toStdString());
    std::vector<int> v;
    for (size_t i = 0; i < l.all.size(); ++i) {
        const auto& e = *l.all[i];
        if ((a.kinds != 0 && (a.kinds & 1 << e.kind) == 0) || (a.sub >= 0 && (e.kind != LibSound::Drum || e.sub != a.sub)) || (a.starred && ! e.star)
            || (a.where != 0 && (e.where & a.where) == 0)) continue;
        bool in = true;
        for (auto& t : a.tags) in = in && (e.tags.contains(t, true) || e.autoTags.contains(t, true));
        for (auto& w : words) in = in && e.hay.find(w) != std::string::npos;
        if (in) v.push_back((int) i);
    }
    if (a.order != LibAsk::Name)
        std::stable_sort(v.begin(), v.end(), [&](int x, int y) {
            const auto &p = *l.all[(size_t) x], &q = *l.all[(size_t) y];
            return a.order == LibAsk::Date ? p.date > q.date : p.used > q.used; });
    return v;
}

juce::StringArray Library::tags(const LibList& l)
{
    juce::StringArray t;
    for (auto& e : l.all) if (! e->tags.isEmpty()) t.mergeArray(e->tags, true);
    t.sortNatural();
    return t;
}

// ---- a kick's picture: 35 ms of work each, on its thread, the one asked last first ----

bool Library::picture(const LibEntry& e, std::vector<float>& cols)
{
    if (e.kind != LibSound::Kick || e.block == nullptr) return false;
    const juce::ScopedLock sl(picLock);
    if (auto it = pics.find(e.pic); it != pics.end()) { cols = it->second; return ! cols.empty(); }
    for (auto& w : picAsk) if (w.first == e.pic) return false;
    picAsk.push_back({ e.pic, e.block });
    if (picAsk.size() > 64) picAsk.erase(picAsk.begin());   // (gone by: asked again when it is seen again)
    post([this] {
        std::pair<juce::uint64, std::shared_ptr<const juce::MemoryBlock>> w;
        { const juce::ScopedLock pl(picLock); if (picAsk.empty()) return; w = picAsk.back(); picAsk.pop_back(); }
        std::vector<float> c((size_t) PIC * 5);
        if (! benchUp() || bench.kickPicOf(bytes(*w.second), PIC, 1000, c.data()) <= 0) c.clear();
        const juce::ScopedLock pl(picLock);
        if (pics.size() > 4000) pics.clear();
        pics[w.first] = std::move(c);
    });
    return false;
}

std::shared_ptr<const LoafBreakerProcessor::Pic> Library::small(int kind, int sub, uint32_t crc, const std::shared_ptr<const juce::MemoryBlock>& block)
{
    if ((kind != LibSound::Kick && kind != LibSound::Drum) || block == nullptr || crc == 0) return nullptr;
    const auto key = (juce::uint64) (kind * 4 + sub + 1) << 32 | crc;
    const juce::ScopedLock sl(picLock);
    if (auto it = smalls.find(key); it != smalls.end()) return it->second;
    for (size_t i = 0; i < smallAsk.size(); ++i) if (smallAsk[i].key == key) { std::rotate(smallAsk.begin() + (long) i, smallAsk.begin() + (long) i + 1, smallAsk.end()); return nullptr; }
    smallAsk.push_back({ key, kind, sub, block });
    if (smallAsk.size() > 80) smallAsk.erase(smallAsk.begin());   // (gone by: asked again when it is seen again)
    post([this] {
        SmallAsk w;
        { const juce::ScopedLock pl(picLock); if (smallAsk.empty()) return; w = smallAsk.back(); smallAsk.pop_back(); }
        std::shared_ptr<const LoafBreakerProcessor::Pic> p;
        const bool k = w.kind == LibSound::Kick;
        const int ms = k ? 500 : 300, n = 240, f = ms * 441 / 10;   // (as Thumb asks)
        if (benchUp() && w.block->getSize() == (k ? bench.kickSize() : bench.drumSize())) {
            std::vector<float> lr((size_t) f * 2);
            if (k) bench.kickRender(bytes(*w.block), lr.data(), (uint32_t) f); else bench.drumRender(w.sub, bytes(*w.block), lr.data(), (uint32_t) f);
            p = soundPicture(lr.data(), f, ms, n);
        }
        const juce::ScopedLock pl(picLock);
        if (smalls.size() > 3000) smalls.clear();
        smalls[w.key] = std::move(p);
        ++nPics;
        sendChangeMessage();
    });
    return nullptr;
}

// ---- the index: a line a sound, its fields apart by tabs: key, star, last used, name, tags; what a later version adds behind is kept ----

static constexpr const char* HEAD = "LOAF BREAKER library";
juce::File Library::indexFile() { return Fm1Desk::home().getChildFile("library.txt"); }
static juce::String flat(const juce::String& s, int most) { return s.replaceCharacters("\t\r\n", "   ").removeCharacters(juce::String::charToString(0x2028) + juce::String::charToString(0x2029)).trim().substring(0, most); }

bool Library::readIndex(Index& x, juce::String& head)
{
    head = juce::String(HEAD) + " 1";
    const auto f = indexFile();
    if (! f.existsAsFile()) return true;
    juce::MemoryBlock b;
    if (! f.loadFileAsData(b)) return false;
    const auto all = juce::StringArray::fromLines(b.toString());
    if (all.isEmpty() || ! all[0].startsWith(HEAD)) return b.getSize() == 0;   // (not ours: never written over)
    head = all[0];
    for (int i = 1; i < all.size(); ++i) {
        const auto v = juce::StringArray::fromTokens(all[i], "\t", "");
        if (v.size() < 2 || v[0].isEmpty()) continue;
        Line n;
        n.star = v[1] == "*";
        n.used = juce::jmax((juce::int64) 0, v[2].getLargeIntValue());
        n.name = v[3];
        n.tags = v[4];
        n.rest = v.size() > 5 ? v.joinIntoString("\t", 5) : juce::String();
        x[v[0]] = n;
    }
    return true;
}

void Library::apply(Index& x, const std::vector<Op>& v)
{
    for (auto& o : v) {
        auto& n = x[o.key];
        if (o.what == 0) n.star = o.value == "1";
        else if (o.what == 1) n.used = juce::jmax(n.used, o.value.getLargeIntValue());
        else if (o.what == 2) n.name = o.value;
        else n.tags = o.value;
        if (! n.star && n.used == 0 && n.name.isEmpty() && n.tags.isEmpty() && n.rest.isEmpty()) x.erase(o.key);
    }
}

// two plugins, or two programs, may write it at once: each reads it again under one lock, puts its own changes in and moves the whole file into place
bool Library::writeIndex()
{
    std::vector<Op> mine;
    { const juce::ScopedLock sl(dataLock); mine = ops; }
    if (mine.empty()) return true;
    static std::mutex one;
    const std::lock_guard<std::mutex> g(one);
    juce::InterProcessLock between("LoafBreakerLibrary" + juce::String::toHexString(indexFile().getFullPathName().hashCode64()));
    bool ok = false;
    Index x;
    if (between.enter(3000)) {
        juce::String head;
        const auto f = indexFile();
        if (readIndex(x, head)) {
            apply(x, mine);
            juce::MemoryOutputStream o;
            o << head << "\n";
            for (auto& [k, n] : x) o << k << "\t" << (n.star ? "*" : "") << "\t" << juce::String(n.used) << "\t" << n.name << "\t" << n.tags << (n.rest.isEmpty() ? "" : "\t") << n.rest << "\n";
            f.getParentDirectory().createDirectory();
            juce::TemporaryFile t(f);
            { juce::FileOutputStream s(t.getFile()); ok = s.openedOk() && s.write(o.getData(), o.getDataSize()); s.flush(); ok = ok && s.getStatus().wasOk(); }
            ok = ok && t.getFile().getSize() == (juce::int64) o.getDataSize() && t.overwriteTargetFileWithTemporary();
        }
        between.exit();
    }
    const juce::ScopedLock sl(dataLock);
    if (! ok) {
        retryAt = nowMs() + 3000.0;
        trouble = "The names, the stars and the tags can't be written in " + indexFile().getFullPathName() + ". They are tried again.";
        return false;
    }
    trouble.clear();
    ops.erase(ops.begin(), ops.begin() + (std::ptrdiff_t) mine.size());
    apply(x, ops);
    index.swap(x);
    indexDate = indexFile().getLastModificationTime().toMilliseconds();
    indexSize = indexFile().getSize();
    return true;
}

void Library::change(const Op& o)
{
    {
        const juce::ScopedLock sl(dataLock);
        ops.push_back(o);
        apply(index, { o });
    }
    {                                             // (shown at once, the file after)
        const juce::ScopedLock pl(patchLock);
        auto l = std::make_shared<LibList>(*list());
        for (auto& e : l->all)
            if (e->key == o.key) {
                auto n = std::make_shared<LibEntry>(*e);
                if (o.what == 0) n->star = o.value == "1";
                else if (o.what == 1) n->used = o.value.getLargeIntValue();
                else if (o.what == 2) n->name = o.value.isNotEmpty() ? o.value : n->name;
                else { n->tags = juce::StringArray::fromTokens(o.value, ",", ""); }
                hayOf(*n);
                e = n;
                l->serial = ++serials;
                std::shared_ptr<const LibList> c = l;
                { const juce::SpinLock::ScopedLockType sl(listLock); shown.swap(c); }
                sendChangeMessage();
                break;
            }
    }
    if (! stale.exchange(true)) post([this] { stale = false; writeIndex(); publish(); }, true);
}

void Library::star(const LibEntry& e, bool on) { change({ e.key, 0, on ? "1" : "0" }); }

void Library::tag(const LibEntry& e, const juce::StringArray& words)
{
    juce::StringArray t;
    for (auto& w : words) if (const auto x = flat(w.replaceCharacter(',', ' '), 24); x.isNotEmpty()) t.addIfNotAlreadyThere(x, true);
    while (t.size() > 16) t.remove(16);
    change({ e.key, 3, t.joinIntoString(",") });
}

void Library::rename(const LibEntry& e, const juce::String& name0)
{
    const auto name = flat(name0, 60);
    if (name.isEmpty()) return;
    if (e.crc != 0) {
        const juce::ScopedLock sl(dataLock);
        known[e.crc] = name;
        for (int i = 0; i < NK + NP; ++i) if ((i < NK ? LibSound::Kick : LibSound::Pattern) == e.kind && e.mems >> (i < NK ? i : i - NK) & 1u) names[i].name = name;
    }
    if (e.mems != 0) juce::MessageManager::callAsync([this, a = alive] { if (a->load()) proc.updateHostDisplay(juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged(true)); });
    change({ e.key, 2, name });
}

// ---- the project's sounds and their names ----

bool Library::readProject(std::vector<Held>& v)
{
    v.clear();
    return proc.silent(true, [&](Core& c) {
        char t[64];
        for (int k = 0; k < NK + NP + 3; ++k) {
            Held h;
            h.s.kind = k < NK ? LibSound::Kick : k < NK + NP ? LibSound::Pattern : LibSound::Drum;
            h.s.block.setSize(k < NK ? c.kickSize() : k < NK + NP ? c.patSize() : c.drumSize());
            auto* b = static_cast<uint8_t*>(h.s.block.getData());
            t[0] = 0;
            if (k < NK) { h.at = k; if (! c.kickRead(nullptr, 0, k, b)) continue; c.kickName(b, t, sizeof t); }
            else if (k < NK + NP) { h.at = k - NK; if (! c.patRead(nullptr, 0, k - NK, b)) continue; }
            else { h.s.sub = k - NK - NP; if (! c.drumRead(h.s.sub, -1, b)) continue; c.drumName(b, t, sizeof t); }
            h.call = txt(t);
            h.crc = c.pieceCrc(b);
            v.push_back(std::move(h));
        }
    });
}

// a memory's name goes with its sound: copied, brought back by UNDO or taken from a file, it is known; turned by a hand, it is still the one it was;
// another in its place that nobody named has none
void Library::settle(const std::vector<Held>& now)
{
    const juce::ScopedLock sl(dataLock);
    for (auto& h : now) {
        const int i = slot(h.s.kind, h.at);
        if (i < 0) continue;
        auto& n = names[i];
        n.call = h.call;
        if (h.crc != n.crc) {
            if (n.fresh && nowMs() - loadedAt < 3000.0) continue;
            auto k = known.find(h.crc);
            if (k != known.end()) n.name = k->second;
            else if (n.name.isNotEmpty() && n.last.getSize() == h.s.block.getSize()) {
                int other = 0, all = 0;
                for (size_t j = 16; j < n.last.getSize(); ++j) { const auto a = bytes(n.last)[j], b = bytes(h.s.block)[j]; all += a != 0 || b != 0; other += a != b; }
                if (other * 10 > all * 3) n.name.clear();
            }
            n.crc = h.crc;
        } else if (n.name.isEmpty()) {
            auto k = known.find(h.crc);
            if (k != known.end()) n.name = k->second;
        }
        n.fresh = false;
        n.last = h.s.block;
        if (n.name.isNotEmpty() || known.find(h.crc) == known.end()) known[h.crc] = n.name;
    }
    inProject = now;
}

juce::String Library::nameOf(int kind, int i) const
{
    const juce::ScopedLock sl(dataLock);
    const int s = slot(kind, i);
    return s < 0 ? juce::String() : names[s].name;
}

juce::String Library::proposed(int kind, int i) const
{
    const juce::ScopedLock sl(dataLock);
    const int s = slot(kind, i);
    if (s < 0) return {};
    return names[s].name.isNotEmpty() ? names[s].name : names[s].call.isNotEmpty() ? names[s].call : juce::String(KINDS[kind].key) + " " + juce::String(i + 1);
}

void Library::setName(int kind, int i, const juce::String& name)
{
    const int s = slot(kind, i);
    if (s < 0) return;
    std::vector<Held> v;
    if (readProject(v)) settle(v);                // (whose name it is: the sound that is there now)
    {
        const juce::ScopedLock sl(dataLock);
        names[s].name = flat(name, 60);
        names[s].fresh = false;
        if (names[s].crc != 0) known[names[s].crc] = names[s].name;
    }
    juce::MessageManager::callAsync([this, a = alive] { if (a->load()) proc.updateHostDisplay(juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged(true)); });
    if (list()->serial != 0) look();
}

juce::MemoryBlock Library::save()
{
    bool any = false;
    { const juce::ScopedLock sl(dataLock); for (auto& n : names) any = any || n.name.isNotEmpty(); }
    if (! any) return {};
    std::vector<Held> v;
    if (readProject(v)) settle(v);
    const juce::ScopedLock sl(dataLock);
    juce::MemoryOutputStream o;
    int n = 0;
    for (auto& x : names) n += x.name.isNotEmpty();
    if (n == 0) return {};
    o.writeByte(1);
    o.writeByte((char) n);
    for (int i = 0; i < NK + NP; ++i)
        if (names[i].name.isNotEmpty()) { o.writeByte((char) i); o.writeInt((int) names[i].crc); o.writeString(names[i].name); }
    return o.getMemoryBlock();
}

void Library::load(const juce::MemoryBlock& b)
{
    if (hear->state() != Hear::Nothing) hear->leave(Hear::AtOnce);   // (another project: heard as it is)
    const juce::ScopedLock sl(dataLock);
    for (auto& n : names) n = {};
    loadedAt = nowMs();
    juce::MemoryInputStream in(b, false);
    if (b.getSize() < 2 || in.readByte() != 1) return;
    for (int n = (uint8_t) in.readByte(); n > 0 && in.getNumBytesRemaining() >= 6; --n) {
        const int i = (uint8_t) in.readByte();
        const auto crc = (uint32_t) in.readInt();
        const auto s = flat(in.readString(), 60);
        if (i >= NK + NP) continue;
        names[i].name = s;
        names[i].crc = crc;
        names[i].fresh = true;
        if (crc != 0) known[crc] = s;
    }
}

// ---- heard, taken ----

bool Library::listen(const LibSound& s)
{
    if (! s.there() || s.kind == LibSound::Preset) return false;
    hear->want(s);
    return true;
}
void Library::leave() { hear->leave(Hear::NextBeat); }

LibSound Library::sound(const LibEntry& e) const
{
    LibSound s;
    s.kind = e.kind;
    s.sub = e.sub;
    s.name = e.name;
    if (e.block != nullptr) s.block = *e.block;
    return s;
}

bool Library::take(const LibSound& s, int place)
{
    if (! s.there() || s.kind == LibSound::Preset) return false;
    int at = place;
    uint32_t crc = 0;
    auto model = std::make_unique<lb_model_t>();
    juce::String step;
    const bool ok = proc.hand({}, [&](Core& c) {
        const auto* b = bytes(s.block);
        if (s.kind == LibSound::Break) {
            if (s.sub >= c.breaks()) return false;
            if (place >= 0) return c.patOwn(place, 1, s.sub + 1) != 0;
            c.breakGo(s.sub);
            return true;
        }
        if (s.block.getSize() != (s.kind == LibSound::Kick ? c.kickSize() : s.kind == LibSound::Pattern ? c.patSize() : c.drumSize())) return false;
        crc = c.pieceCrc(b);
        if (s.kind == LibSound::Drum) return c.drumPut(s.sub, -1, b) != 0;
        c.model(model.get());
        if (at < 0) at = s.kind == LibSound::Kick ? model->kslot - 1 : model->pattern - 1;
        return s.kind == LibSound::Kick ? at < NK && c.kickPut(place < 0 ? -1 : at, b) != 0 : at < NP && c.patPut(at, b) != 0; });
    if (! ok) return false;
    hear->leave(s.kind == LibSound::Break ? Hear::OnceIn : Hear::NextBeat);   // (it is in the loop that plays now)
    const auto name = s.name.isNotEmpty() ? s.name : juce::String(kindName(s.kind, s.sub));
    proc.editName(s.kind == LibSound::Drum ? juce::String(kindName(s.kind, s.sub)) + ": " + name
                  : s.kind == LibSound::Break ? (place >= 0 ? "PATTERN " + juce::String(place + 1) + "'S BREAK: " : "BREAK: ") + name
                  : juce::String(KINDS[s.kind].key) + " " + juce::String(at + 1) + ": " + name);
    if (const int i = slot(s.kind, at); i >= 0) {
        const juce::ScopedLock sl(dataLock);
        names[i].name = flat(s.name, 60);
        names[i].crc = crc;
        names[i].last = s.block;
        names[i].fresh = false;
        known[crc] = names[i].name;
    }
    const auto key = s.kind == LibSound::Break ? "BREAK " + s.name : keyOf(s.kind, crc);
    bool there = false;                           // (a sound of the list: when it was last used)
    for (auto& e : list()->all) there = there || e->key == key;
    if (there) change({ key, 1, juce::String(juce::Time::currentTimeMillis()) });
    if (list()->serial != 0) look();
    return true;
}

void Library::openPreset(const LibEntry& e, Then then)
{
    if (e.kind != LibSound::Preset) return;
    post([this, f = e.file, name = e.name, key = e.key, then] {
        auto b = std::make_shared<juce::MemoryBlock>();
        const bool ok = f.loadFileAsData(*b);
        juce::MessageManager::callAsync([this, ok, b, name, key, then, a = alive] {
            if (! a->load()) return;
            const bool in = ok && proc.openProject(*b, name);
            if (in) change({ key, 1, juce::String(juce::Time::currentTimeMillis()) });
            if (then) then(in, in ? name : ok ? "THIS PRESET CAN'T BE READ" : "THE FILE CAN'T BE OPENED");
        });
    });
}

// ---- kept ----

static juce::String legal(const juce::String& name, const char* otherwise)   // (a file's name on the three systems)
{
    auto s = juce::File::createLegalFileName(name).removeCharacters("\r\n\t").substring(0, 60).trimCharactersAtEnd(" .").trimCharactersAtStart(" .");
    static const char* const NOT[] = { "CON", "PRN", "AUX", "NUL" };
    const auto stem = s.upToFirstOccurrenceOf(".", false, false).trim().toUpperCase();
    for (auto* n : NOT) if (stem == n) s = "_" + s;
    if (stem.length() == 4 && (stem.startsWith("COM") || stem.startsWith("LPT")) && juce::CharacterFunctions::isDigit(stem[3])) s = "_" + s;
    return s.isEmpty() ? juce::String(otherwise) : s;
}

bool Library::write(const LibSound& s, const juce::String& folder, juce::String& what)
{
    Raw r;
    r.s = s;
    if (s.kind == LibSound::Break) { what = "A BREAK IS NOT A FILE OF ITS OWN HERE"; return false; }
    if (! benchUp()) { what = "THE ENGINE COULDN'T BE STARTED"; return false; }
    if (s.kind == LibSound::Preset) r.good = s.block.getSize() > 16;
    else describe(bench, r);
    if (! r.good) { what = "THERE IS NOTHING TO KEEP THERE"; return false; }
    if (s.kind == LibSound::Pattern && r.s.sub == 1) { what = "THIS PATTERN IS EMPTY"; return false; }
    if (r.crc != 0)
        for (auto& [path, o] : onDisk)
            if (o.good && o.crc == r.crc && o.s.kind == s.kind && juce::File(path).existsAsFile()) { what = "ALREADY KEPT AS " + o.s.name; return true; }
    const auto name = flat(r.s.name, 60);
    auto dir = home(s.kind);
    for (auto& d : juce::StringArray::fromTokens(folder, "/\\", "")) if (d.isNotEmpty()) dir = dir.getChildFile(legal(d, "SOUNDS"));
    const auto stem = legal(name, kindName(s.kind, r.s.sub));
    static std::mutex one;                        // (two plugins that keep the same name at once: two files)
    const std::lock_guard<std::mutex> g(one);
    juce::InterProcessLock between("LoafBreakerKeep");
    const bool held = between.enter(2000);
    const auto f = dir.createDirectory().wasOk() ? dir.getNonexistentChildFile(stem, KINDS[s.kind].ext, true) : juce::File();
    const bool ok = f != juce::File() && f.replaceWithData(s.block.getData(), s.block.getSize()) && f.getSize() == (juce::int64) s.block.getSize();
    if (held) between.exit();
    if (! ok) { what = "IT CAN'T BE WRITTEN IN " + dir.getFullPathName(); return false; }
    r.date = f.getLastModificationTime().toMilliseconds();
    r.size = f.getSize();
    r.folder = dir == home(s.kind) ? juce::String() : dir.getRelativePathFrom(home(s.kind)).replaceCharacter('\\', '/');
    r.s.name = f.getFileNameWithoutExtension();
    onDisk[f.getFullPathName()] = r;
    if (r.crc != 0) {
        const juce::ScopedLock sl(dataLock);
        auto it = index.find(keyOf(s.kind, r.crc));
        if (name != stem || (it != index.end() && it->second.name.isNotEmpty() && it->second.name != name)) {   // (what a file can't be called; a name given to the sound before)
            ops.push_back({ keyOf(s.kind, r.crc), 2, name });
            apply(index, { ops.back() });
        }
    }
    writeIndex();
    publish();
    what = "KEPT AS " + (r.s.name == stem ? name : r.s.name);
    return true;
}

void Library::keep(const LibSound& s, const juce::String& folder, Then then)
{
    post([this, s, folder, then] { juce::String w; const bool ok = write(s, folder, w); later(then, ok, w); }, true);
}

void Library::keepFrom(int kind, int sub, int place, const juce::String& name, Then then)
{
    post([this, kind, sub, place, name, then] {
        LibSound s;
        s.kind = kind;
        s.sub = sub;
        int at = place;
        bool ok = false;
        proc.silent(true, [&](Core& c) {
            auto m = std::make_unique<lb_model_t>();
            c.model(m.get());
            if (at < 0 && kind != LibSound::Drum) at = kind == LibSound::Kick ? m->kslot - 1 : m->pattern - 1;
            s.block.setSize(kind == LibSound::Kick ? c.kickSize() : kind == LibSound::Pattern ? c.patSize() : c.drumSize());
            auto* b = static_cast<uint8_t*>(s.block.getData());
            ok = (kind == LibSound::Kick ? c.kickRead(nullptr, 0, at, b) : kind == LibSound::Pattern ? c.patRead(nullptr, 0, at, b) : kind == LibSound::Drum ? c.drumRead(sub, at, b) : 0) != 0;
            char t[64] {};
            if (ok && kind == LibSound::Kick) c.kickName(b, t, sizeof t);
            if (ok && kind == LibSound::Drum) c.drumName(b, t, sizeof t);
            s.name = txt(t); });
        if (const auto n = nameOf(kind, at); n.isNotEmpty()) s.name = n;
        else if (kind == LibSound::Pattern) s.name = "PATTERN " + juce::String(at + 1);
        if (name.trim().isNotEmpty()) s.name = name;
        juce::String w = "THERE IS NOTHING TO KEEP THERE";
        if (ok) ok = write(s, {}, w);
        if (ok && slot(kind, at) >= 0 && name.trim().isNotEmpty()) {   // (the memory goes by it too)
            const juce::ScopedLock sl(dataLock);
            auto& n = names[slot(kind, at)];
            if (n.name.isEmpty()) n.name = flat(name, 60);
        }
        later(then, ok, w);
    }, true);
}

void Library::keepPreset(const juce::String& name, Then then)
{
    LibSound s;
    s.kind = LibSound::Preset;
    s.name = name.trim().isNotEmpty() ? name : juce::String("MY PRESET");
    proc.getStateInformation(s.block);
    keep(s, {}, then);
}

// ---- brought in from anywhere, taken out ----
static int kindOfFile(const juce::File& f)
{
    for (int k = 0; k < LibSound::KINDS; ++k) if (k != LibSound::Break && f.hasFileExtension(KINDS[k].ext)) return k;
    return -1;
}
bool Library::brings(const juce::File& f) { return f.isDirectory() || kindOfFile(f) >= 0; }

void Library::bring(const juce::StringArray& paths, Then then)
{
    post([this, paths, then] {
        int in = 0, had = 0, no = 0;
        auto one = [&](const juce::File& f, const juce::String& folder) {
            const int k = kindOfFile(f);
            if (k < 0) return;
            if (f.isAChildOf(home(k))) { ++had; return; }
            juce::MemoryBlock b;
            if (f.getSize() > 64 * 1024 * 1024 || ! f.loadFileAsData(b)) { ++no; return; }
            Raw r;
            r.s.kind = k, r.s.block = b;
            if (k == LibSound::Preset) r.good = b.getSize() > 16 && juce::ByteOrder::littleEndianInt(b.getData()) == 0x4C42524Bu; else if (benchUp()) describe(bench, r);
            if (! r.good) { ++no; return; }
            for (auto& [path, o] : onDisk) if (r.crc != 0 && o.good && o.crc == r.crc && o.s.kind == k && juce::File(path).existsAsFile()) { ++had; return; }
            auto dir = home(k);
            if (folder.isNotEmpty()) dir = dir.getChildFile(legal(folder, "SOUNDS"));
            const auto to = dir.createDirectory().wasOk() ? dir.getNonexistentChildFile(f.getFileNameWithoutExtension(), KINDS[k].ext, true) : juce::File();
            if (to == juce::File() || ! f.copyFileTo(to)) { ++no; return; }
            onDisk[to.getFullPathName()] = r;     // (read again by scan(), with its date)
            ++in;
        };
        for (auto& p : paths) {
            const juce::File f(p);
            if (f.isDirectory())
                for (const auto& it : juce::RangedDirectoryIterator(f, true, "*", juce::File::findFiles, juce::File::FollowSymlinks::noCycles)) { if (files.threadShouldExit()) return; one(it.getFile(), f.getFileName()); }
            else one(f, {});
        }
        scan();
        publish();
        auto n = [](int k, const char* s) { return juce::String(k) + (k == 1 ? " SOUND " : " SOUNDS ") + s; };
        juce::StringArray a;
        if (in > 0) a.add(n(in, "BROUGHT IN"));
        if (had > 0) a.add(n(had, "ALREADY HERE"));
        if (no > 0) a.add(n(no, "CAN'T BE READ"));
        later(then, in + had > 0, a.isEmpty() ? juce::String("NO SOUND OF THIS PLUGIN IN THERE") : a.joinIntoString(", "));
    }, true);
}

void Library::takeOut(const LibEntry& e, Then then)
{
    post([this, f = e.file, name = e.name, kind = e.kind, then] {
        const auto dir = Fm1Desk::home().getChildFile("Taken out").getChildFile(KINDS[kind].dir);
        const auto to = f.existsAsFile() && dir.createDirectory().wasOk() ? dir.getNonexistentChildFile(f.getFileNameWithoutExtension(), f.getFileExtension(), true) : juce::File();
        const bool ok = to != juce::File() && f.moveFileTo(to);
        if (ok) { const juce::ScopedLock sl(dataLock); gone.push_back({ f, to }); }
        scan();
        publish();
        later(then, ok, ok ? name + " IS TAKEN OUT" : name + " CAN'T BE TAKEN OUT: ITS FILE DOESN'T LET ITSELF BE MOVED");
    }, true);
}
void Library::putBack(Then then)
{
    post([this, then] {
        std::pair<juce::File, juce::File> g;
        { const juce::ScopedLock sl(dataLock); if (gone.empty()) return; g = gone.back(); gone.pop_back(); }
        const auto to = g.first.existsAsFile() ? g.first.getNonexistentSibling(true) : g.first;
        const bool ok = to.getParentDirectory().createDirectory().wasOk() && g.second.moveFileTo(to);
        scan();
        publish();
        later(then, ok, ok ? g.first.getFileNameWithoutExtension() + " IS BACK" : "IT CAN'T BE PUT BACK: IT IS IN " + g.second.getParentDirectory().getFullPathName());
    }, true);
}
juce::String Library::takenOut() const { const juce::ScopedLock sl(dataLock); return gone.empty() ? juce::String() : gone.back().first.getFileNameWithoutExtension(); }

// ---- a line of text ----
// The mark, then letters and digits alone: the bytes in base 62, eight at a time in eleven letters. The first eight are the head: the length packed (12
// bits) and unpacked (12), a check of these (8), the CRC of the rest (32). Then the name's length, the name and the block, deflated

static constexpr const char* MARK[3] = { "LBKICK", "LBPATTERN", "LBDRUM" };
static constexpr const char* B62 = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
static constexpr int LETTERS[9] = { 0, 2, 3, 5, 6, 7, 9, 10, 11 };   // (for so many bytes)

static uint32_t crc32(const uint8_t* p, size_t n, uint32_t c)
{
    c = ~c;
    while (n-- > 0) { c ^= *p++; for (int k = 0; k < 8; ++k) c = c >> 1 ^ (c & 1u ? 0xEDB88320u : 0u); }
    return ~c;
}
static juce::String letters(const uint8_t* p, size_t n)
{
    juce::String s;
    for (size_t i = 0; i < n; i += 8) {
        const int m = (int) juce::jmin((size_t) 8, n - i);
        juce::uint64 v = 0;
        for (int k = 0; k < m; ++k) v |= (juce::uint64) p[i + (size_t) k] << 8 * k;
        char t[12] {};
        for (int k = LETTERS[m] - 1; k >= 0; --k) { t[k] = B62[v % 62u]; v /= 62u; }
        s += t;
    }
    return s;
}
static bool unletters(const std::string& s, size_t at, int n, uint8_t* out)   // (n bytes; false: no such number)
{
    for (int i = 0; i < n; i += 8) {
        const int m = juce::jmin(8, n - i);
        juce::uint64 v = 0;
        for (int k = 0; k < LETTERS[m]; ++k, ++at) {
            const char* p = at < s.size() && s[at] != 0 ? std::strchr(B62, s[at]) : nullptr;
            if (p == nullptr) return false;
            const auto d = (juce::uint64) (p - B62);
            if (v > (~(juce::uint64) 0 - d) / 62u) return false;
            v = v * 62u + d;
        }
        if (m < 8 && v >> 8 * m != 0) return false;
        for (int k = 0; k < m; ++k) out[i + k] = (uint8_t) (v >> 8 * k);
    }
    return true;
}
static int lettersFor(int n) { return n / 8 * 11 + LETTERS[n % 8]; }
static uint32_t headCheck(uint32_t x) { return (x * 2654435761u >> 24) & 255u; }

juce::String Library::toText(const LibSound& s)
{
    if (s.kind > LibSound::Drum || s.block.getSize() == 0 || s.block.getSize() > 3000) return {};
    const auto name = flat(s.name, 60).toStdString();
    juce::MemoryOutputStream raw, z;
    raw.writeByte((char) name.size());
    raw.write(name.data(), name.size());
    raw.write(s.block.getData(), s.block.getSize());
    { juce::GZIPCompressorOutputStream g(z, 9); g.write(raw.getData(), raw.getDataSize()); }
    if (name.size() > 255 || raw.getDataSize() > 4095 || z.getDataSize() > 4095) return {};
    const auto lens = (uint32_t) z.getDataSize() | (uint32_t) raw.getDataSize() << 12;
    const auto* p = static_cast<const uint8_t*>(z.getData());
    const uint32_t crc = crc32(p, z.getDataSize(), lens + (uint32_t) s.kind);
    const uint32_t head[2] = { lens | headCheck(lens) << 24, crc };
    uint8_t h[8];
    for (int i = 0; i < 8; ++i) h[i] = (uint8_t) (head[i / 4] >> 8 * (i % 4));
    return juce::String(MARK[s.kind]) + "1:" + letters(h, 8) + letters(p, z.getDataSize());
}

bool Library::readText(const juce::String& text, LibSound& out, juce::String& said)
{
    const auto all = text.substring(0, 60000).toStdString();
    size_t at = std::string::npos;
    int kind = -1;
    for (int k = 0; k < 3; ++k) if (const auto i = all.find(MARK[k]); i < at) { at = i; kind = k; }
    if (kind < 0) { said = "This is not a sound of LOAF BREAKER: its line begins with LBKICK1:, LBDRUM1: or LBPATTERN1:."; return false; }
    at += std::strlen(MARK[kind]);
    if (at + 1 < all.size() && all[at] >= '2' && all[at] <= '9') { said = "This line comes from a later LOAF BREAKER: this one can't read it."; return false; }
    if (all.compare(at, 2, "1:") != 0) { said = "The beginning of this line has changed: copy it again, whole."; return false; }
    std::string s;                                // its letters: a chat's or a mail's own line breaks and spaces are nothing
    int need = 11;
    bool more = false;
    uint32_t lens = 0, crc = 0;
    static const char* const BAD = "This line has changed on the way: copy it again, whole.";
    for (size_t i = at + 2; i < all.size(); ++i) {
        const char c = all[i];
        if (c == ' ' || c == '\n' || c == '\r' || c == '\t') { if ((int) s.size() == need && lens != 0) break; continue; }
        if (c == 0 || std::strchr(B62, c) == nullptr) { more = (int) s.size() < need; break; }
        if ((int) s.size() == need) { more = true; break; }
        s += c;
        if (s.size() == 11) {
            uint8_t h[8];
            if (! unletters(s, 0, 8, h)) { said = BAD; return false; }
            const uint32_t w = (uint32_t) h[0] | (uint32_t) h[1] << 8 | (uint32_t) h[2] << 16 | (uint32_t) h[3] << 24;
            lens = w & 0xFFFFFFu;
            crc = (uint32_t) h[4] | (uint32_t) h[5] << 8 | (uint32_t) h[6] << 16 | (uint32_t) h[7] << 24;
            if (headCheck(lens) != w >> 24 || (lens & 4095u) == 0 || lens >> 12 < 9u) { said = BAD; return false; }
            need = 11 + lettersFor((int) (lens & 4095u));
        }
    }
    if (more) { said = BAD; return false; }
    if ((int) s.size() < need || lens == 0) {
        said = lens == 0 ? juce::String("This line is cut: only its beginning is there. Copy it again, whole.")
                         : "This line is cut: " + juce::String(need - (int) s.size()) + " of its " + juce::String(need) + " letters are missing. Copy it again, whole.";
        return false;
    }
    std::vector<uint8_t> z(lens & 4095u), raw(lens >> 12);
    if (! unletters(s, 11, (int) z.size(), z.data()) || crc32(z.data(), z.size(), lens + (uint32_t) kind) != crc) { said = BAD; return false; }
    juce::MemoryInputStream in(z.data(), z.size(), false);
    juce::GZIPDecompressorInputStream g(in);
    int n = 0;
    while (n < (int) raw.size()) { const int k = g.read(raw.data() + n, (int) raw.size() - n); if (k <= 0) break; n += k; }
    const size_t nn = raw[0];
    if (n != (int) raw.size() || 1 + nn >= raw.size()) { said = BAD; return false; }
    out = {};
    out.kind = kind;
    const char* t = reinterpret_cast<const char*>(raw.data() + 1);
    if (juce::CharPointer_UTF8::isValidString(t, (int) nn)) out.name = flat(juce::String::fromUTF8(t, (int) nn), 60);
    out.block.append(raw.data() + 1 + nn, raw.size() - 1 - nn);
    said.clear();
    return true;
}

bool Library::fromFile(const juce::File& f, LibSound& out, juce::String& said)
{
    Raw r;
    r.s.kind = kindOfFile(f);
    if (r.s.kind != LibSound::Kick && r.s.kind != LibSound::Drum && r.s.kind != LibSound::Pattern) { said = "This isn't a kick, a drum nor a pattern."; return false; }
    if (f.getSize() > 65536 || ! f.loadFileAsData(r.s.block)) { said = "This file can't be read."; return false; }
    if (! proc.silent(false, [&](Core& c) { describe(c, r); })) { said = "The engine isn't ready: try again."; return false; }
    if (! r.good) { said = "This file holds something this LOAF BREAKER doesn't know."; return false; }
    if (r.s.name.isEmpty()) r.s.name = f.getFileNameWithoutExtension();
    out = r.s;
    return true;
}

bool Library::fromText(const juce::String& text, LibSound& out, juce::String& said)
{
    if (! readText(text, out, said)) return false;
    Raw r;
    r.s = out;
    if (! proc.silent(false, [&](Core& c) { describe(c, r); })) { said = "The engine isn't ready: try again."; return false; }
    if (! r.good) { said = "This line holds something this LOAF BREAKER doesn't know."; return false; }
    out = r.s;
    return true;
}
