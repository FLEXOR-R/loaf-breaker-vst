// OwnBreaks.h says what this is
#include "PluginProcessor.h"
#include "OwnBreaks.h"
#include "BreakCut.h"
#include <juce_audio_formats/juce_audio_formats.h>

// ---- a break's sound as a project keeps it: FLAC, 16 bits, the samples it had to the last bit ----

static juce::MemoryBlock toFlac(const std::vector<int16_t>& x)
{
    juce::MemoryBlock b;
    std::unique_ptr<juce::OutputStream> o = std::make_unique<juce::MemoryOutputStream>(b, false);
    juce::FlacAudioFormat f;
    if (auto w = f.createWriterFor(o, juce::AudioFormatWriterOptions().withSampleRate((double) breakcut::RATE).withNumChannels(1).withBitsPerSample(16).withQualityOptionIndex(8))) {
        std::vector<int> v(x.size());
        for (size_t i = 0; i < x.size(); ++i) v[i] = (int) ((unsigned) (int) x[i] << 16);
        const int* ch[2] = { v.data(), nullptr };
        const bool ok = w->write(ch, (int) v.size());
        w.reset();
        if (ok) return b;
    }
    return {};
}

static std::vector<int16_t> fromFlac(const juce::MemoryBlock& b, int len)
{
    juce::FlacAudioFormat f;
    std::unique_ptr<juce::AudioFormatReader> r(f.createReaderFor(new juce::MemoryInputStream(b, false), true));
    if (r == nullptr || r->numChannels != 1 || r->bitsPerSample != 16 || r->lengthInSamples != len) return {};
    std::vector<int> v((size_t) len);
    int* ch[1] = { v.data() };
    if (! r->read(ch, 1, 0, len, false)) return {};
    std::vector<int16_t> x((size_t) len);
    for (size_t i = 0; i < x.size(); ++i) x[i] = (int16_t) (v[i] >> 16);
    return x;
}

// ---- the bank: the plugin's, then these (firmware/app/dsp/brk_bank.h) ----

static constexpr size_t HEAD = 16, SLOT = 168;
static constexpr const char* NOBODY = "TAKEN OUT";   // (what the FM-1's own pages would show at that number)

static int pluginBreaks() { static const int n = Core::slots(Core::plugins()); return n; }
static juce::String pluginName(int i)
{
    const auto& b = Core::bankFile();
    if (i < 0 || i >= pluginBreaks() || HEAD + SLOT * (size_t) (i + 1) > b.getSize()) return {};
    const char* n = static_cast<const char*>(b.getData()) + HEAD + SLOT * (size_t) i;
    size_t k = 0;
    while (k < 12 && n[k] != 0) ++k;
    return juce::String(n, k).trim();
}

Core::Bank OwnBreaks::bankOf(const OwnSet& s)
{
    if (s.v.empty()) return Core::plugins();
    const auto& b = Core::bankFile();
    const auto pn = (size_t) pluginBreaks(), n = (size_t) s.base + s.v.size(), pat = HEAD + SLOT * pn, at = HEAD + SLOT * n;
    if (pn == 0 || b.getSize() < pat) return Core::plugins();
    size_t size = at + ((b.getSize() - pat + 3) & ~(size_t) 3);
    for (auto& a : s.v) if (a.b->kind == OwnBreak::Own) size += (2 * a.b->pcm.size() + 3) & ~(size_t) 3;
    auto out = std::make_shared<juce::MemoryBlock>(size, false);
    auto* o = static_cast<uint8_t*>(out->getData());
    const auto* p = static_cast<const uint8_t*>(b.getData());
    auto w32 = [](uint8_t* d, size_t v) { const auto x = juce::ByteOrder::swapIfBigEndian((juce::uint32) v); std::memcpy(d, &x, 4); };
    auto r32 = [](const uint8_t* d) { return (size_t) juce::ByteOrder::littleEndianInt(d); };
    std::memcpy(o, p, 6);
    o[6] = (uint8_t) n, o[7] = (uint8_t) (n >> 8);
    w32(o + 8, size - HEAD);
    w32(o + 12, 0);                      // (its sum: nobody works it out in the plugin's own bank either)
    std::memcpy(o + at, p + pat, b.getSize() - pat);
    size_t to = at + ((b.getSize() - pat + 3) & ~(size_t) 3);
    auto theirs = [&](size_t i, size_t from) {
        auto* d = o + HEAD + SLOT * i;
        std::memcpy(d, p + HEAD + SLOT * from, SLOT);
        w32(d + 24, r32(d + 24) + at - pat);
    };
    for (size_t i = 0; i < (size_t) s.base; ++i) theirs(i, i);
    for (size_t i = (size_t) s.base; i < n; ++i) {
        const auto& q = *s.v[i - (size_t) s.base].b;
        auto* d = o + HEAD + SLOT * i;
        if (q.kind == OwnBreak::Plugins) {
            size_t k = 0;
            while (k < pn && pluginName((int) k) != q.name) ++k;
            theirs(i, k < pn ? k : 0);
            continue;
        }
        std::memcpy(d, d - SLOT, SLOT);  // (a number that is nobody's: the sound of the one before, for whoever turns past it)
        const auto name = q.kind == OwnBreak::Own ? q.name : juce::String(NOBODY);
        std::memset(d, 0, 12);
        std::memcpy(d, name.toRawUTF8(), (size_t) juce::jmin(12, name.length()));
        if (q.pcm.empty()) continue;
        const size_t len = q.pcm.size();
        w32(d + 12, (size_t) juce::roundToInt(q.bpm * 100.0));
        w32(d + 16, (size_t) breakcut::RATE);
        w32(d + 20, len);
        w32(d + 24, to);
        w32(d + 28, 2 * len);
        d[32] = (uint8_t) q.bars, d[33] = (uint8_t) breakcut::SLICES, d[34] = 1, d[35] = 0;   // (16-bit; the slices' roles, kick, snare, hat, are heard by the core as it loads it)
        for (size_t k = 0; k < 33; ++k) w32(d + 36 + 4 * k, len * juce::jmin(k, (size_t) breakcut::SLICES) / (size_t) breakcut::SLICES);
        for (size_t k = 0; k < len; ++k) o[to + 2 * k] = (uint8_t) q.pcm[k], o[to + 2 * k + 1] = (uint8_t) ((unsigned) q.pcm[k] >> 8);
        if (len & 1) o[to + 2 * len] = o[to + 2 * len + 1] = 0;
        to += (2 * len + 3) & ~(size_t) 3;
    }
    return out;
}

// ---- the sets ----

static std::shared_ptr<const OwnSet> none()
{
    auto s = std::make_shared<OwnSet>();
    s->base = pluginBreaks();
    return s;
}

std::shared_ptr<const OwnSet> OwnBreaks::now() const { const juce::ScopedLock sl(dataLock); return set; }
std::shared_ptr<const OwnSet> OwnBreaks::wanted() const { const juce::ScopedLock sl(dataLock); return next; }
void OwnBreaks::want(std::shared_ptr<const OwnSet> s) { const juce::ScopedLock sl(dataLock); next = std::move(s); }

// the breaks of `next` with those the core has beside them, each at its number; nullptr: two breaks for one number
std::shared_ptr<const OwnSet> OwnBreaks::joined(const OwnSet& here, const OwnSet& next)
{
    auto out = std::make_shared<OwnSet>();
    out->base = here.base;
    const int nh = here.base + (int) here.v.size(), nn = next.base + (int) next.v.size();
    auto name = [](const OwnSet& s, int i) { return i < s.base ? pluginName(i) : s.v[(size_t) (i - s.base)].b->name; };
    auto one = [](const OwnSet& s, int i) -> const OwnBreak* {   // (nullptr: the plugin's)
        if (i < s.base) return nullptr;
        const auto* b = s.v[(size_t) (i - s.base)].b.get();
        return b->kind == OwnBreak::Plugins ? nullptr : b;
    };
    for (int i = juce::jmin(here.base, next.base); i < juce::jmax(nh, nn); ++i) {
        OwnSet::At a;
        if (i < nh && i < nn) {
            const auto *h = one(here, i), *n = one(next, i);
            const bool same = h == n || (h != nullptr && n != nullptr && h->same(*n));
            const bool empty = n != nullptr && n->kind == OwnBreak::Gone;   // (nobody's there: what the core has may stay)
            if (! empty && (! same || name(here, i) != name(next, i))) return nullptr;
            if (i < here.base) continue;
            a = here.v[(size_t) (i - here.base)];
            a.s = empty ? OwnSet::Out : i < next.base ? OwnSet::Here : next.v[(size_t) (i - next.base)].s;
        } else if (i < nh) {
            if (i < here.base) continue;
            a = here.v[(size_t) (i - here.base)];
            if (a.b->kind != OwnBreak::Plugins) a.s = OwnSet::Others;
        } else {
            if (i < next.base) return nullptr;
            a = next.v[(size_t) (i - next.base)];
        }
        out->v.push_back(std::move(a));
    }
    return out->base + (int) out->v.size() <= MOST ? out : nullptr;
}

Core::Bank OwnBreaks::bankAtStart()
{
    std::shared_ptr<const OwnSet> s;
    {
        const juce::ScopedLock sl(dataLock);
        if (next == nullptr && proc.breaksBank() != nullptr) return proc.breaksBank();
        if (next != nullptr) set.swap(next);
        next.reset();
        s = set;
    }
    return bankOf(*s);
}

bool OwnBreaks::takeWanted()
{
    const auto w = wanted(), h = now();
    if (w == nullptr) return true;
    const auto j = joined(*h, *w);
    if (j == nullptr) return false;
    const auto bank = j->v.size() == h->v.size() ? proc.breaksBank() : bankOf(*j);
    return proc.swapBreaks(bank, [&] { const juce::ScopedLock sl(dataLock); set = j; next.reset(); });
}

void OwnBreaks::back(const OwnSet& s)
{
    if (const auto j = joined(*now(), s); j != nullptr && j->v.size() == now()->v.size()) { const juce::ScopedLock sl(dataLock); set = j; }
}

bool OwnBreaks::become(const std::shared_ptr<const OwnSet>& from, const std::shared_ptr<const OwnSet>& to)
{
    const auto bank = to->v.size() == from->v.size() ? nullptr : bankOf(*to);   // (35 MB copied: before anybody waits)
    const juce::ScopedLock bl(proc.breaksLock());
    if (now() != from || wanted() != nullptr) return false;
    return proc.swapBreaks(bank != nullptr ? bank : proc.breaksBank(), [&] { const juce::ScopedLock sl(dataLock); set = to; });
}

void OwnBreaks::tell(int number, juce::String& name, juce::String& cat, juce::String& title) const
{
    const juce::ScopedLock sl(dataLock);
    const int i = number - set->base;
    if (i < 0 || i >= (int) set->v.size()) return;
    const auto& a = set->v[(size_t) i];
    if (a.b->kind == OwnBreak::Plugins) return;
    if (a.b->kind == OwnBreak::Own && a.s == OwnSet::Here) cat = "MY BREAKS", title = a.b->file;
    else name.clear(), cat.clear(), title.clear();
}

// ---- in a project: 1; the first number that isn't the plugin's; how many; then each ----

juce::MemoryBlock OwnBreaks::save()
{
    std::shared_ptr<const OwnSet> s;
    {
        const juce::ScopedLock sl(dataLock);
        s = next != nullptr ? next : set;
        if (! strange.isEmpty()) return strange;
    }
    std::vector<bool> keep(s->v.size());
    bool ask = false, any = false;
    for (size_t i = 0; i < keep.size(); ++i) {
        const auto& a = s->v[i];
        keep[i] = a.s == OwnSet::Here;
        any = any || keep[i] || a.s == OwnSet::Out;
        ask = ask || (! keep[i] && a.b->kind == OwnBreak::Own);
    }
    if (ask)                             // (taken out, or of a project open before, and used all the same since: an UNDO, a pattern pasted)
        for (size_t i = 0; i < keep.size(); ++i)
            if (! keep[i] && s->v[i].b->kind == OwnBreak::Own) any = (keep[i] = ! usedBy(s->base + (int) i).isEmpty()) || any;
    if (! any) return {};
    size_t n = keep.size();
    while (n > 0 && ! keep[n - 1] && s->v[n - 1].s == OwnSet::Others) --n;
    juce::MemoryBlock b;
    juce::MemoryOutputStream o(b, false);
    o.writeInt(1);
    o.writeInt(s->base);
    o.writeInt((int) n);
    for (size_t i = 0; i < n; ++i) {
        const auto& q = *s->v[i].b;
        const int kind = keep[i] ? (int) q.kind : (int) OwnBreak::Gone;
        o.writeByte((char) kind);
        if (kind == OwnBreak::Gone) continue;
        o.writeString(q.name);
        if (kind == OwnBreak::Plugins) continue;
        o.writeString(q.file);
        o.writeInt64((juce::int64) q.hash);
        o.writeDouble(q.bpm), o.writeDouble(q.start);
        o.writeByte((char) q.bars);
        o.writeInt((int) q.pcm.size());
        o.writeInt((int) q.flac.getSize());
        o.write(q.flac.getData(), q.flac.getSize());
    }
    o.flush();
    return b;
}

void OwnBreaks::load(const juce::MemoryBlock& b)
{
    auto s = std::make_shared<OwnSet>();
    const int pn = pluginBreaks();
    s->base = pn;
    juce::MemoryInputStream in(b, false);
    const int ver = b.isEmpty() ? 1 : in.readInt();
    if (! b.isEmpty() && ver == 1) {
        s->base = juce::jlimit(1, MOST, in.readInt());   // (29 Dec 2026: none is before the plugin's first; a damaged project said 0, and bankOf copied the one before it)
        const int n = juce::jlimit(0, MOST - s->base, in.readInt());
        auto gone = std::make_shared<OwnBreak>();
        gone->kind = OwnBreak::Gone, gone->name = NOBODY;
        for (int i = 0; i < n && ! in.isExhausted(); ++i) {
            const int kind = in.readByte();
            if (kind < 0 || kind > 2) break;
            if (kind == OwnBreak::Gone) { s->v.push_back({ gone, OwnSet::Out }); continue; }
            auto q = std::make_shared<OwnBreak>();
            q->kind = (OwnBreak::Kind) kind;
            q->name = in.readString().substring(0, 12);
            if (kind == OwnBreak::Plugins) {
                bool there = false;
                for (int k = 0; k < pn && ! there; ++k) there = pluginName(k) == q->name;
                s->v.push_back(there ? OwnSet::At { q, OwnSet::Here } : OwnSet::At { gone, OwnSet::Out });
                continue;
            }
            q->file = in.readString();
            q->hash = (juce::uint64) in.readInt64();
            q->bpm = in.readDouble(), q->start = in.readDouble();
            q->bars = juce::jlimit(1, 2, (int) in.readByte());
            const int len = in.readInt(), z = in.readInt();
            if (z < 0 || z > in.getNumBytesRemaining()) break;
            in.readIntoMemoryBlock(q->flac, z);
            q->name = juce::String(breakcut::cleaned(q->name.toStdString()));
            const bool sane = q->name.isNotEmpty() && q->bpm >= breakcut::BPM_LOW && q->bpm <= breakcut::BPM_HIGH && len > breakcut::SLICES && len <= breakcut::MAX_LEN;
            if (sane) q->pcm = fromFlac(q->flac, len);
            if (q->pcm.empty()) { s->v.push_back({ gone, OwnSet::Out }); continue; }   // (a project damaged there: the others are what they were)
            s->v.push_back({ q, OwnSet::Here });
        }
        if (s->v.empty()) s->base = pn;
        // (a plugin that has fewer breaks than the one that saved it: the numbers between are nobody's; one that has more: they come after the project's)
        if (s->base > pn) { s->v.insert(s->v.begin(), (size_t) (s->base - pn), { gone, OwnSet::Out }); s->base = pn; }
        for (int k = s->base; k < pn; ++k) {
            const auto name = pluginName(k);
            bool there = false;
            for (auto& a : s->v) there = there || (a.b->kind == OwnBreak::Plugins && a.b->name == name);
            if (there || s->base + (int) s->v.size() >= MOST) continue;
            auto q = std::make_shared<OwnBreak>();
            q->kind = OwnBreak::Plugins, q->name = name;
            s->v.push_back({ q, OwnSet::Here });
        }
    }
    const juce::ScopedLock sl(dataLock);
    strange = ver != 1 ? b : juce::MemoryBlock();
    next = s;
}

std::vector<OwnBreaks::One> OwnBreaks::list() const
{
    const auto s = now();
    std::vector<One> v;
    for (size_t i = 0; i < s->v.size(); ++i) {
        const auto& q = *s->v[i].b;
        if (q.kind == OwnBreak::Own && s->v[i].s == OwnSet::Here) v.push_back({ s->base + (int) i, q.name, q.file, q.bpm, q.start, q.bars, q.flac.getSize() });
    }
    return v;
}

juce::StringArray OwnBreaks::usedBy(int number)
{
    juce::StringArray by;
    if (number < 0 || number >= MOST) return by;
    juce::String name;
    { const auto s = now(); if (const int i = number - s->base; i >= 0 && i < (int) s->v.size()) name = s->v[(size_t) i].b->name; }
    juce::HeapBlock<char> rep(16384, true);
    std::vector<uint8_t> img(200000);
    lb_track_t t {};
    proc.silent(true, [&](Core& c) {
        uint8_t o[64 * 3] {};
        c.patOwns(o);
        for (int p = 0; p < 64; ++p) if (o[p * 3 + 1] == number + 1) by.add("PATTERN " + juce::String(p + 1));
        for (int k = 0; k < 8; ++k) {
            c.track(k, &t);
            for (int i = 0; i < 32 && t.it[i] != 0; ++i)
                if (t.it[i] <= 64 && t.tb[i] == number + 1) { by.add("TRACK " + juce::String(k + 1)); break; }
        }
        if (c.get(0) == number) by.add("THE BREAK IN HAND");
        // (the rest, a drop's break, a split's, the hit a drum takes from a break: the exchange with the FM-1 names every break that is used)
        if (by.isEmpty() && name.isNotEmpty() && c.fm1Export(img.data(), (uint32_t) img.size(), rep.get(), 16384) != 0
            && (juce::String(rep.get()).contains(": " + name + " -> ") || juce::String(rep.get()).contains(", " + name + " -> ")))
            by.add("A DROP, A SPLIT OR A DRUM'S HIT");
    });
    return by;
}

// ---- its thread ----

struct OwnBreaks::Work
{
    Draft d;
    uint32_t serial = 1;
    juce::File f;
    std::vector<float> x;                         // the file, mono (never changed once the draft is Ready)
    double rate = 44100.0;
    juce::uint64 hash = 0;
    breakcut::Guess g;
    double hint = 0.0;
    int wantBars = 2;
    bool named = false, byHand = false, known = false;   // (its name typed; its numbers changed; its numbers those it was given before)
    std::atomic<bool> stop { false };
};

OwnBreaks::OwnBreaks(LoafBreakerProcessor& p) : juce::Thread("LOAF BREAKER breaks"), proc(p), set(none()) {}
OwnBreaks::~OwnBreaks() { stop(); }

void OwnBreaks::stop()
{
    alive->store(false);
    {
        const juce::ScopedLock sl(dataLock);
        ended = true;
        jobs.clear();
        for (auto& w : works) w->stop = true;
    }
    signalThreadShouldExit();
    notify();
    stopThread(10000);
}

void OwnBreaks::post(std::function<void()> f)
{
    const juce::ScopedLock sl(dataLock);
    if (ended) return;
    jobs.push_back(std::move(f));
    if (! isThreadRunning()) startThread(juce::Thread::Priority::low);
    notify();
}

void OwnBreaks::run()
{
    while (! threadShouldExit()) {
        std::function<void()> f;
        {
            const juce::ScopedLock sl(dataLock);
            if (! jobs.empty()) { f = std::move(jobs.front()); jobs.pop_front(); }
        }
        if (f) f(); else wait(-1);
    }
}

void OwnBreaks::answer(const Then& then, bool ok, int number, const juce::String& say)
{
    if (then) juce::MessageManager::callAsync([then, ok, number, say, a = alive] { if (a->load()) then(ok, number, say); });
}

std::shared_ptr<OwnBreaks::Work> OwnBreaks::find(int id) const
{
    const juce::ScopedLock sl(dataLock);
    for (auto& w : works) if (w->d.id == id) return w;
    return nullptr;
}

// ---- a file dropped ----

static const char* const KINDS = "wav;aif;aiff;flac;ogg;oga;mp3;opus;m4a;aac;wma;caf;bwf";
bool OwnBreaks::reads(const juce::String& path) { return juce::File::createFileWithoutCheckingPath(path).hasFileExtension(KINDS); }

int OwnBreaks::drop(const juce::File& f)
{
    auto w = std::make_shared<Work>();
    w->f = f;
    w->d.file = f.getFileName();
    w->d.say = "Listening to it...";
    {
        const juce::ScopedLock sl(dataLock);
        w->d.id = ++lastId;
        works.push_back(w);
    }
    post([this, w] { read(*w); });
    return w->d.id;
}

bool OwnBreaks::draftIfNew(int id, uint32_t& serial, Draft& out)
{
    const juce::ScopedLock sl(dataLock);
    const auto w = find(id);
    if (w == nullptr || w->serial == serial) return false;
    out = w->d;
    serial = w->serial;
    return true;
}

static juce::uint64 hashOf(juce::InputStream& in)   // (FNV-1a, eight bytes at a time)
{
    juce::uint64 h = 0xCBF29CE484222325ull;
    std::vector<uint8_t> b(1 << 16);
    for (;;) {
        const int n = in.read(b.data(), (int) b.size());
        if (n <= 0) return h;
        for (int i = 0; i < n; i += 8) {
            juce::uint64 x = 0;
            for (int k = 0; k < 8 && i + k < n; ++k) x |= (juce::uint64) b[(size_t) (i + k)] << (8 * k);
            h = (h ^ x ^ (juce::uint64) juce::jmin(8, n - i)) * 0x100000001B3ull;
            h ^= h >> 32;
        }
    }
}

// a file's sound, mono: the mean of its two sides (one of them when they are each other's opposite), what isn't a number put to silence
static juce::String readFile(const juce::File& f, std::vector<float>& x, double& rate, const std::function<bool()>& stop)
{
    if (! f.existsAsFile()) return "The file isn't there any more.";
    juce::AudioFormatManager m;
    m.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> r(m.createReaderFor(f));
    if (r == nullptr || r->numChannels < 1 || r->sampleRate < 4000.0 || r->sampleRate > 768000.0 || r->lengthInSamples < 0)
        return "This file can't be read. WAV, AIFF, FLAC, OGG and MP3 files work.";
    rate = r->sampleRate;
    constexpr juce::int64 MOST = 32 << 20;        // (10 minutes at 48 kHz)
    if (r->lengthInSamples > MOST || (double) r->lengthInSamples > 660.0 * rate)
        return "This file lasts " + juce::String(juce::jmax(1, juce::roundToInt((double) r->lengthInSamples / rate / 60.0))) + " minutes. Cut out the part you want first: 10 minutes at most.";
    const auto n = (size_t) r->lengthInSamples;
    const int chans = juce::jmin(2, (int) r->numChannels);
    x.assign(n, 0.0f);
    juce::AudioBuffer<float> b(chans, 1 << 16);
    double both = 0.0, left = 0.0;
    for (int pass = 0; pass < 2; ++pass) {
        for (size_t at = 0; at < n; at += 1 << 16) {
            if (stop()) return {};
            const int k = (int) juce::jmin(n - at, (size_t) 1 << 16);
            b.clear();
            if (! r->read(&b, 0, k, (juce::int64) at, true, chans > 1)) return "This file is damaged: it can't be read to its end.";
            const float *l = b.getReadPointer(0), *q = b.getReadPointer(chans - 1);
            for (int i = 0; i < k; ++i) {
                const float a = std::isfinite(l[i]) ? juce::jlimit(-8.0f, 8.0f, l[i]) : 0.0f, c = std::isfinite(q[i]) ? juce::jlimit(-8.0f, 8.0f, q[i]) : 0.0f;
                const float y = pass == 0 ? 0.5f * (a + c) : a;
                x[at + (size_t) i] = y;
                both += (double) y * y, left += (double) a * a;
            }
        }
        if (chans < 2 || both > 0.05 * left) break;
    }
    return {};
}

static juce::String told(double bpm)
{
    auto s = juce::String(bpm, 2);
    while (s.endsWithChar('0')) s = s.dropLastCharacters(1);
    return (s.endsWithChar('.') ? s.dropLastCharacters(1) : s) + " BPM";
}
static double round2(double bpm) { return std::round(juce::jlimit(breakcut::BPM_LOW, breakcut::BPM_HIGH, bpm) * 100.0) / 100.0; }   // (what a bank keeps of it)

void OwnBreaks::read(Work& w)
{
    auto stop = [&] { return threadShouldExit() || w.stop.load(); };
    juce::String wrong = readFile(w.f, w.x, w.rate, stop);
    if (stop()) return;
    std::vector<float> pic;
    if (wrong.isEmpty()) {
        if (auto in = w.f.createInputStream()) w.hash = hashOf(*in);
        w.hint = breakcut::bpmOfName(w.f.getFileNameWithoutExtension().toStdString());
        w.g = breakcut::guess(w.x.data(), w.x.size(), w.rate, w.hint, &w.stop);
        using G = breakcut::Guess;
        if (w.g.what == G::Silent) wrong = "There is no sound in this file.";
        else if (w.g.what == G::OneHit) wrong = "This is one hit, not a loop. A break needs one bar at least.";
        else if (w.g.what == G::TooShort) wrong = "This is shorter than one bar. A break needs one bar at least.";
        if (w.x.size() >= (size_t) COLS) {
            pic.resize(2 * (size_t) COLS);
            for (size_t c = 0; c < (size_t) COLS; ++c) {
                const auto a = w.x.size() * c / (size_t) COLS, e = juce::jmax(a + 1, w.x.size() * (c + 1) / (size_t) COLS);
                const auto r = juce::FloatVectorOperations::findMinAndMax(w.x.data() + a, (int) (e - a));
                pic[2 * c] = r.getStart(), pic[2 * c + 1] = r.getEnd();
            }
        }
    }
    if (stop()) return;
    // the numbers it was given before, in this project or another
    double bpm = round2(w.g.bpm), start = w.g.start;
    int bars = w.g.bars;
    juce::String name;
    if (wrong.isEmpty()) {
        auto have = [&](juce::uint64 h, double b, double s, int n, const juce::String& called) {
            if (w.known || h != w.hash || b < breakcut::BPM_LOW) return;
            w.known = true, bpm = round2(b), start = s, bars = n, name = called;
        };
        for (auto& a : now()->v) if (a.b->kind == OwnBreak::Own && a.s == OwnSet::Here) have(a.b->hash, a.b->bpm, a.b->start, a.b->bars, a.b->name);
        for (auto& k : kept()) have(k.hash, k.bpm, k.start, k.bars, k.name);
    }
    const juce::ScopedLock sl(dataLock);
    w.d.seconds = (double) w.x.size() / w.rate;
    w.d.pic = std::move(pic);
    w.serial++;
    if (wrong.isNotEmpty()) {
        w.d.state = Draft::Refused;
        w.d.say = wrong;
        std::vector<float>().swap(w.x);
        return;
    }
    w.d.state = Draft::Ready;
    w.d.bpm = bpm, w.d.start = juce::jlimit(0.0, w.d.seconds, start), w.wantBars = juce::jlimit(1, 2, bars);
    w.d.sure = w.known ? 1.0f : w.g.sure;
    if (name.isNotEmpty()) w.d.name = name, w.named = true;
    says(w, false);
}

void OwnBreaks::says(Work& w, bool byHand)        // (dataLock held) its numbers in a sentence
{
    auto& d = w.d;
    w.byHand = w.byHand || byHand;
    d.barsThere = breakcut::barsFrom(w.x.size(), w.rate, d.bpm, d.start);
    d.bars = juce::jlimit(1, 2, juce::jmin(w.wantBars, d.barsThere));
    if (! w.named) d.name = juce::String(breakcut::nameOf(w.f.getFileNameWithoutExtension().toStdString(), d.bpm));
    d.number = -1;
    for (size_t i = 0; i < set->v.size(); ++i) {
        const auto& q = *set->v[i].b;
        if (q.kind == OwnBreak::Own && set->v[i].s == OwnSet::Here && q.hash == w.hash && q.bars == d.bars && std::abs(q.bpm - d.bpm) < 0.005 && std::abs(q.start - d.start) < 0.0005)
            d.number = set->base + (int) i, d.name = q.name;
    }
    const auto at = told(d.bpm), n = juce::String(d.barsThere) + (d.barsThere == 1 ? " bar" : " bars");
    using G = breakcut::Guess;
    juce::String s;
    if (d.number >= 0) s = "Already in this project: " + d.name + ".";
    else if (d.barsThere < 1) s = "Less than one bar is left from there at " + at + ". Move BAR 1 back, or make it faster.";
    else if (w.byHand) s = n + " from there at " + at + (d.barsThere > d.bars ? ", the first " + juce::String(d.bars == 1 ? "one" : "two") + " taken." : ".");
    else if (w.known) s = "The numbers you gave it last time: " + at + ".";
    else if (w.g.what == G::Unsure) s = "The tempo isn't sure: " + at + " is the best guess. Hear it, then set it by hand.";
    else if (w.g.what == G::Moves) s = "Played by hand: its tempo moves. " + at + " fits best around BAR 1.";
    else if (w.g.what == G::Long) s = "A long file at " + at + ". Its two busiest bars are taken, at " + juce::String((int) d.start / 60) + ":" + juce::String((int) d.start % 60).paddedLeft('0', 2) + ": move BAR 1 for others.";
    else s = (w.g.trimmed ? "A loop of " + n + " at " + at : at + ", " + n) + (d.barsThere > d.bars ? ", the first " + juce::String(d.bars == 1 ? "one" : "two") + " taken." : ".");
    if (d.number < 0 && ! w.byHand && ! w.known && w.hint > 0.0 && std::abs(2.0 * w.hint - d.bpm) < 1.0) s << " Its " << told(w.hint) << " is counted twice as fast, as hardcore is.";
    if (d.number < 0 && d.barsThere >= 1 && d.bars == 1) s << " One bar plays twice.";
    d.say = s;
}

void OwnBreaks::change(int id, const std::function<void(Work&)>& f)
{
    const juce::ScopedLock sl(dataLock);
    const auto w = find(id);
    if (w == nullptr || (w->d.state != Draft::Ready && w->d.state != Draft::Added)) return;
    f(*w);
    w->d.state = Draft::Ready;
    w->serial++;
}

void OwnBreaks::setBpm(int id, double bpm) { change(id, [&](Work& w) { w.d.bpm = round2(bpm); w.d.sure = 1.0f; says(w, true); }); }
void OwnBreaks::twice(int id) { change(id, [&](Work& w) { if (w.d.bpm * 2.0 <= breakcut::BPM_HIGH) w.d.bpm = round2(w.d.bpm * 2.0); says(w, true); }); }
void OwnBreaks::half(int id) { change(id, [&](Work& w) { if (w.d.bpm / 2.0 >= breakcut::BPM_LOW) w.d.bpm = round2(w.d.bpm / 2.0); says(w, true); }); }
void OwnBreaks::setBars(int id, int bars) { change(id, [&](Work& w) { w.wantBars = juce::jlimit(1, 2, bars); says(w, true); }); }
void OwnBreaks::setStart(int id, double s, bool snap)
{
    change(id, [&](Work& w) {
        w.d.start = juce::jlimit(0.0, w.d.seconds, s);
        if (snap) w.d.start = breakcut::attackNear(w.x.data(), w.x.size(), w.rate, w.d.start, 1.0 / 30.0);
        says(w, true);
    });
}
void OwnBreaks::setName(int id, const juce::String& typed)
{
    change(id, [&](Work& w) {
        const auto n = juce::String(breakcut::cleaned(typed.toStdString()));
        if ((w.named = n.isNotEmpty())) w.d.name = n;
        says(w, true);
    });
}

void OwnBreaks::hear(int id)
{
    const auto w = find(id);
    if (w == nullptr) return;
    post([this, w] {
        Draft d;
        { const juce::ScopedLock sl(dataLock); d = w->d; }
        if (d.state == Draft::Reading || d.state == Draft::Refused || w->stop.load()) return;
        const auto c = breakcut::cut(w->x.data(), w->x.size(), w->rate, d.bpm, d.start, d.bars, &w->stop);
        if (c.empty()) return;
        const size_t times = d.bars == 1 ? 4 : 2;
        std::vector<float> lr(2 * times * c.size());
        for (size_t i = 0; i < times * c.size(); ++i) lr[2 * i] = lr[2 * i + 1] = (float) c[i % c.size()] / 32768.0f;
        for (size_t i = 0; i < juce::jmin((size_t) 200, c.size()); ++i) lr[lr.size() - 1 - 2 * i] *= (float) i / 200.0f, lr[lr.size() - 2 - 2 * i] *= (float) i / 200.0f;
        if (! w->stop.load()) proc.hearOver(std::move(lr));
    });
}

void OwnBreaks::quiet() { proc.hearOver({}); }

void OwnBreaks::close(int id)
{
    const juce::ScopedLock sl(dataLock);
    for (auto it = works.begin(); it != works.end(); ++it)
        if ((*it)->d.id == id) {
            if ((*it)->d.state != Draft::Adding) (*it)->stop = true;
            works.erase(it);
            return;
        }
}

// ---- into the project ----

juce::String OwnBreaks::freeName(const juce::String& name) const   // no two breaks have one name: a pattern copied finds its break by it, the FM-1 too
{
    juce::StringArray taken;
    for (int i = 0; i < pluginBreaks(); ++i) taken.add(pluginName(i));
    for (auto& a : now()->v) taken.add(a.b->name);
    if (! taken.contains(name, true)) return name;
    const auto tail = name.fromLastOccurrenceOf(" ", true, false);
    const bool num = tail.length() > 1 && tail.length() < 6 && tail.substring(1).containsOnly("0123456789");
    const auto stem = num ? name.dropLastCharacters(tail.length()) : name;
    for (int k = 2;; ++k) {
        const auto d = juce::String(k) + (num ? tail : juce::String());
        const auto n = stem.substring(0, 12 - d.length()).trimEnd() + d;
        if (! taken.contains(n, true)) return n;
    }
}

void OwnBreaks::add(int id, Then then)
{
    std::shared_ptr<Work> w;
    {
        const juce::ScopedLock sl(dataLock);
        w = find(id);
        if (w == nullptr || w->d.state != Draft::Ready) return answer(then, false, w != nullptr ? w->d.number : -1, w != nullptr ? w->d.say : juce::String("It is gone."));
        w->d.state = Draft::Adding;
        w->serial++;
    }
    post([this, w, then] {
        int number = -1;
        const auto wrong = addNow(*w, number);
        juce::String say;
        {
            const juce::ScopedLock sl(dataLock);
            w->d.state = number >= 0 ? Draft::Added : Draft::Ready;
            if (number >= 0) w->d.number = number, w->d.name = set->v[(size_t) (number - set->base)].b->name, w->d.say = w->d.name + " is in the project." + (wrong.isEmpty() ? "" : " " + wrong);
            else w->d.say = wrong;
            say = w->d.say;
            w->serial++;
        }
        answer(then, number >= 0, number, say);
    });
}

juce::String OwnBreaks::addNow(Work& w, int& number)   // what went wrong, in a sentence
{
    Draft d;
    { const juce::ScopedLock sl(dataLock); d = w.d; if (! strange.isEmpty()) return "This project has breaks made with a newer version of the plugin. Update the plugin to add more."; }
    if (pluginBreaks() == 0) return "The plugin's own breaks aren't where it was installed. Install it again.";
    if (d.barsThere < 1) return d.say;
    auto q = std::make_shared<OwnBreak>();
    q->file = w.f.getFileNameWithoutExtension(), q->hash = w.hash, q->bpm = d.bpm, q->start = d.start, q->bars = d.bars;
    q->pcm = breakcut::cut(w.x.data(), w.x.size(), w.rate, d.bpm, d.start, d.bars);
    if (q->pcm.empty()) return "Nothing can be cut there. Move BAR 1.";
    q->flac = toFlac(q->pcm);
    if (q->flac.isEmpty()) return "It could not be made. Try again.";
    for (int tries = 0; tries < 12 && ! threadShouldExit(); ++tries) {
        const auto from = now();
        auto to = std::make_shared<OwnSet>(*from);
        int at = -1;
        for (size_t i = 0; i < to->v.size(); ++i)   // (the same sound is one break; one taken out comes back at its number)
            if (at < 0 && to->v[i].b->kind == OwnBreak::Own && to->v[i].b->pcm == q->pcm && std::abs(to->v[i].b->bpm - q->bpm) < 0.005) at = (int) i, to->v[i].s = OwnSet::Here;
        if (at < 0) {
            if (to->base + (int) to->v.size() >= MOST) return "This project holds " + juce::String(MOST) + " breaks, the plugin's and yours: it can't take more.";
            if ((int) proc.breaks().size() != to->base + (int) to->v.size()) return "This project has breaks from an FM-1's own memory in it: no other can be added.";
            q->name = freeName(d.name);
            at = (int) to->v.size();
            to->v.push_back({ q, OwnSet::Here });
        }
        if (become(from, to)) {
            number = to->base + at;
            proc.breaksChanged();
            return keep(w.f, *to->v[(size_t) at].b);
        }
        wait(30);
    }
    return "The plugin was busy. Try again.";
}

void OwnBreaks::takeOut(int number, Then then)
{
    post([this, number, then] {
        for (int tries = 0; tries < 12 && ! threadShouldExit(); ++tries) {
            const auto from = now();
            const int i = number - from->base;
            if (i < 0 || i >= (int) from->v.size() || from->v[(size_t) i].b->kind != OwnBreak::Own || from->v[(size_t) i].s != OwnSet::Here)
                return answer(then, false, number, "It isn't one of your breaks.");
            const auto name = from->v[(size_t) i].b->name;
            if (const auto by = usedBy(number); ! by.isEmpty())
                return answer(then, false, number, name + " is used by " + by.joinIntoString(", ") + ". Give " + (by.size() > 1 ? "them" : "it") + " another break first.");
            auto to = std::make_shared<OwnSet>(*from);
            to->v[(size_t) i].s = OwnSet::Out;
            if (become(from, to)) {
                proc.breaksChanged();
                return answer(then, true, number, name + " is out of the project. Its file stays in the folder.");
            }
            wait(30);
        }
        answer(then, false, number, "The plugin was busy. Try again.");
    });
}

// ---- the folder: the files as they were given, their numbers beside ----

juce::File OwnBreaks::folder() { return Fm1Desk::home().getChildFile("Breaks"); }
static juce::File numbersOf(const juce::File& f) { return f.getSiblingFile(f.getFileName() + ".json"); }

std::vector<OwnBreaks::Kept> OwnBreaks::kept()
{
    std::vector<Kept> v;
    for (auto& f : folder().findChildFiles(juce::File::findFiles, false)) {
        if (! reads(f.getFullPathName())) continue;
        Kept k { f, {}, 0.0, 0.0, 2, 0 };
        const auto j = juce::JSON::parse(numbersOf(f));
        if (j.isObject()) {
            k.name = juce::String(breakcut::cleaned(j["name"].toString().toStdString()));
            k.bpm = (double) j["bpm"], k.start = (double) j["start"], k.bars = juce::jlimit(1, 2, (int) j["bars"]);
            k.hash = (juce::uint64) j["hash"].toString().getHexValue64();
            if (! (k.bpm >= breakcut::BPM_LOW && k.bpm <= breakcut::BPM_HIGH && k.start >= 0.0)) k.bpm = k.start = 0.0;
        }
        v.push_back(k);
    }
    std::sort(v.begin(), v.end(), [](const Kept& a, const Kept& b) { return a.file.getFileName().compareNatural(b.file.getFileName()) < 0; });
    return v;
}

juce::String OwnBreaks::keep(const juce::File& f, const OwnBreak& b)
{
    const auto dir = folder();
    juce::File to;
    if (f.getParentDirectory() == dir) to = f;
    for (auto& k : kept()) if (to == juce::File() && k.hash == b.hash && k.file.getSize() == f.getSize()) to = k.file;
    if (to == juce::File()) {
        to = dir.getChildFile(f.getFileName()).getNonexistentSibling();
        if (dir.createDirectory().failed() || ! copied(f, to)) return "Its file could not be copied to " + dir.getFullPathName() + ".";
    }
    auto* o = new juce::DynamicObject();
    const juce::var j(o);
    o->setProperty("name", b.name);
    o->setProperty("bpm", b.bpm), o->setProperty("start", b.start), o->setProperty("bars", b.bars);
    o->setProperty("hash", juce::String::toHexString((juce::int64) b.hash));
    const auto s = juce::JSON::toString(j).toStdString();
    return written(numbersOf(to), s.data(), s.size()) ? juce::String() : "Its numbers could not be written to " + dir.getFullPathName() + ".";
}
