// XModel.h says what this is
#include "XModel.h"
#include <cmath>

static double nowMs() { return juce::Time::getMillisecondCounterHiRes(); }
static XModel::Ad adOf(uint32_t k) { return { (uint8_t) (k >> 24), (uint8_t) (k >> 16), (uint8_t) (k >> 8), (uint8_t) k }; }
static juce::String text(const char* t) { return juce::String::fromUTF8(t).trim(); }
static bool same(const lb_xknob_t& a, const lb_xknob_t& b) { return std::memcmp(&a, &b, sizeof a) == 0; }

XModel::XModel(P& pp) : proc(pp) {}
XModel::~XModel()
{
    stopTimer();
    proc.want = 0;
    proc.xOn = false;
    proc.xWant({});
    proc.picsWant({});
}

// ---- the panels ----
XModel::View::View(XModel& mm, std::function<void(const Moved&)> onMoved) : m(mm), told(std::move(onMoved)) { m.views.push_back(this); }
XModel::View::~View()
{
    for (auto& v : m.views) if (v == this) v = nullptr;   // (taken out at the next poll: it may be the one being told)
    m.viewsNew = true;
}
void XModel::View::show(const std::vector<Ad>& settings, uint32_t p)
{
    ads = settings;
    keys.clear();
    for (auto& a : ads) keys.insert(adKey(a));
    pieces = p;
    fresh = m.viewsNew = true;
    m.awake();
}
void XModel::View::pictures(const std::vector<P::PicAsk>& p)
{
    pics = p;
    m.viewsNew = true;
    m.awake();
}

bool XModel::slotOf(Ad a, Ad& slot)      // (FX's four, SPACE; the kick's FX1, FX2, under their old and new numbers)
{
    if (a.kind == 3 && a.a == 2 && (a.b < 4 || a.b == 6)) { slot = ad(3 | 0x80, 2, a.b); return true; }
    if (a.kind == 1 && (a.a == 13 || a.a == 14 || a.a == 93 || a.a == 94)) { slot = ad(1 | 0x80, a.a); return true; }
    return false;
}

void XModel::shown()
{
    viewsNew = false;
    if (! telling) views.erase(std::remove(views.begin(), views.end(), nullptr), views.end());
    std::vector<Ad> all;
    std::set<uint32_t> in;
    std::vector<P::PicAsk> pa;
    std::set<uint64_t> pin;
    wanted = 0;
    auto add = [&](Ad a) { if ((int) all.size() < P::XMAX && in.insert(adKey(a)).second) all.push_back(a); };
    for (auto* v : views) {
        if (v == nullptr) continue;
        wanted |= v->pieces;
        for (auto& a : v->ads) { add(a); if (Ad s; slotOf(a, s)) add(s); }
        for (auto& p : v->pics) if (pin.insert(p.key()).second) pa.push_back(p);
    }
    proc.want = wanted | P::PcBeat | P::PcModel;   // (the clock hangs on them)
    proc.xOn = ! all.empty();
    if (all.size() != sent.size() || (! all.empty() && std::memcmp(all.data(), sent.data(), sizeof(Ad) * all.size()) != 0)) {
        sent = std::move(all);
        proc.xWant(sent, true);
    }
    for (auto it = pics.begin(); it != pics.end();) it = pin.count(it->first) == 0 ? pics.erase(it) : std::next(it);
    proc.picsWant(pa);
}

// ---- the clock ----
void XModel::clock(bool on)
{
    mineClock = on;
    rate = 0;
    if (on) awake(); else stopTimer();
}
void XModel::awake()
{
    handAt = lastMove = nowMs();
    if (mineClock && rate != HAND) startTimerHz(rate = HAND);
}

void XModel::reread(uint32_t p) { for (int i = 0; i < 32; ++i) if (p >> i & 1u) s[i] = 0; awake(); }

void XModel::poll()
{
    if (viewsNew) shown();
    const uint32_t w = wanted;
    auto on = [&](uint32_t p, bool got) { if (got) movedPieces |= p; };
    int bit = 0;
    auto S = [&](uint32_t p) -> uint32_t& { bit = 0; while (! (p >> bit & 1u)) ++bit; return s[bit]; };
    on(P::PcModel, proc.modelIfNew(S(P::PcModel), m, true));   // (always: which kick is in hand)
    on(P::PcBeat, proc.beatIfNew(S(P::PcBeat), beat));
    if (w & P::PcSeq) on(P::PcSeq, proc.seqIfNew(S(P::PcSeq), seq, true));
    if (w & P::PcBseq) on(P::PcBseq, proc.bseqIfNew(S(P::PcBseq), bseq, true));
    if (w & P::PcPats) on(P::PcPats, proc.patternsIfNew(S(P::PcPats), pats[0]));
    if (w & P::PcOwns) on(P::PcOwns, proc.ownsIfNew(S(P::PcOwns), owns[0]));
    if (w & P::PcChains) on(P::PcChains, proc.chainsIfNew(S(P::PcChains), chains));
    if (w & P::PcDrop) on(P::PcDrop, proc.dropIfNew(S(P::PcDrop), drop));
    if (w & P::PcKKeys) on(P::PcKKeys, proc.kkeysIfNew(S(P::PcKKeys), kkeys));
    if (w & P::PcLook) on(P::PcLook, proc.lookIfNew(S(P::PcLook), look));
    if (w & P::PcFns) on(P::PcFns, proc.fnsIfNew(S(P::PcFns), fns));
    if (w & P::PcShaper) on(P::PcShaper, proc.shaperIfNew(S(P::PcShaper), shaper));
    if (w & P::PcTwenty) on(P::PcTwenty, proc.twentyIfNew(S(P::PcTwenty), twenty));
    if (w & P::PcWave) on(P::PcWave, proc.waveIfNew(S(P::PcWave), wave));
    if (heardBrk.isEmpty() || ! (w & P::PcWave) || heardWave != wave.serial || ! beat.playing) {
        heardWave = wave.serial;
        const juce::String now(m.brk);
        on(P::PcModel | P::PcSeq, now != heardBrk);
        heardBrk = now;
    }
    if (w & P::PcKey) on(P::PcKey, proc.keyKnobsIfNew(S(P::PcKey), key));
    if (w & P::PcHist) on(P::PcHist, proc.histIfNew(S(P::PcHist), hist));
    for (int i = 0; i < 3; ++i) if (const uint32_t p = P::PcEq << i; w & p) on(p, proc.eqIfNew(i, S(p), eq[i]));
    for (int i = 0; i < 8; ++i) if (const uint32_t p = P::PcView << i; w & p) on(p, proc.pageIfNew(i + 1, S(p), page[i]));
    for (int i = 0; i < 4; ++i) if (const uint32_t p = P::PcParts << i; (w & p) && parts[i].empty()) on(p, proc.xParts(i, parts[i]) && ! parts[i].empty());
    if ((w & P::PcLevels) && (rate != HAND || (odd = ! odd))) {   // (30 a second always: they fall by the look)
        float l[5];
        proc.meters(l[0], l[1]);
        proc.stemMeters(l + 2);
        for (int i = 0; i < 5; ++i) {
            const float was = level[i];
            level[i] = juce::jmax(l[i], was * 0.85f);
            if (level[i] < 0.0005f) level[i] = 0.0f;
            on(P::PcLevels, level[i] != was);
        }
    }
    settings();
    if (std::map<uint64_t, std::shared_ptr<const P::Pic>> got; proc.picsIfNew(sPics, got))
        for (auto& [k, p] : got) if (auto& mine = pics[k]; mine != p) { mine = p; movedPics.insert(k); }

    const bool any = movedPieces != 0 || ! moved.empty() || ! movedPics.empty();
    if (any) lastMove = nowMs();
    std::set<uint64_t> mk;
    std::set<uint64_t> mp;
    mk.swap(moved), mp.swap(movedPics);
    const uint32_t mb = movedPieces;
    movedPieces = 0;
    std::set<uint32_t> ma;
    for (auto k : mk) ma.insert((uint32_t) (k >> 8));
    telling = true;
    for (size_t i = 0; i < views.size(); ++i) {   // (a panel told may close itself, or open another)
        auto* v = views[i];
        if (v == nullptr || ! v->told) continue;
        Moved t;
        t.all = v->fresh;
        t.pieces = t.all ? v->pieces : mb & v->pieces;
        t.knobs = &mk;
        t.settings = t.all;
        for (auto a : ma) if (t.settings) break; else t.settings = v->keys.count(a) != 0;
        for (auto& p : v->pics) if (mp.count(p.key())) t.pics = true;
        v->fresh = false;
        if (t.all || t.pieces || t.settings || t.pics) { auto f = v->told; f(t); }
    }
    telling = false;
    if (mineClock) {
        const int r = beat.playing || ! hands.empty() || ! asks.empty() || nowMs() - lastMove < 1000.0 ? nowMs() - handAt < 500.0 ? HAND : 30 : 5;
        if (r != rate) startTimerHz(rate = r);
    }
}

// ---- the settings ----
void XModel::settings()
{
    if (std::vector<lb_xknob_t> v; proc.xIfNew(sX, v))
        for (size_t i = 0; i < sent.size() && i * 4 + 3 < v.size(); ++i)
            for (int k = 0; k < 4; ++k) {
                const auto& nw = v[i * 4 + (size_t) k];
                Knob& q = kn(sent[i], k);
                if (same(q.v, nw)) continue;
                const bool effect = (sent[i].kind & 0x80) && k == 0 && std::strcmp(q.v.val, nw.val) != 0 && q.v.name[0] != 0;
                q.v = nw;
                moved.insert(knobKey(sent[i], k));
                if (effect) forget(sent[i]);
                if (q.have || q.ask >= 0) {   // (another setting there now, or a value its list hasn't: the list asked again)
                    const juce::String val(text(nw.val));
                    if (q.lName != nw.name) {
                        // (29 Dec 2026: END is AIR on one side, ms on the other: its list went away under the hand that pulled it across, and the pull stopped there)
                        const bool mine = q.held || nowMs() - q.hAt < 1500.0;
                        if (! mine) q.have = false, q.l = {};
                        q.old = true;
                        q.lName = nw.name;
                    }
                    else if (q.have && q.l.v.size() > 0 && ! q.l.v.contains(val) && q.lBad != val) { q.lBad = val; q.old = true; }
                }
                if (q.old && q.wanted) ask(knobKey(sent[i], k), false);
            }
    if (std::vector<lb_xsay_t> v; proc.xSaysIfNew(sSay, v))
        for (size_t i = 0; i < sent.size() && i < v.size(); ++i) {
            if (auto t = text(v[i].part); says[adKey(sent[i])] != t) { says[adKey(sent[i])] = t; moved.insert(knobKey(sent[i], 0)); }
            for (int k = 0; k < 4; ++k) {
                Knob& q = kn(sent[i], k);
                const juce::String t(text(v[i].why[k]));
                if (q.st != v[i].st[k] || q.why != t) { q.st = v[i].st[k]; q.why = t; moved.insert(knobKey(sent[i], k)); }
            }
        }
    // a hand's value, until the core's own is the same or 0.4 s went by
    const double now = nowMs();
    for (auto it = hands.begin(); it != hands.end();) {
        Knob& q = knobs[*it];
        const bool there = now - q.hAt > 80.0 && (q.hText.isEmpty() ? std::abs(q.v.norm - q.hNorm) < 0.004f : text(q.v.val) == q.hText);
        if (! there && now - q.hAt < 400.0) { ++it; continue; }
        q.held = false;
        moved.insert(*it);
        it = hands.erase(it);
    }
    // the lists and sentences: those come, then those asked (16 at most wait in the worker)
    for (auto it = asks.begin(); it != asks.end();) {
        Knob& q = knobs[it->first];
        int& id = it->second ? q.sayAsk : q.ask;
        const Ad a = adOf((uint32_t) (it->first >> 8));
        const int k = (int) (it->first & 255);
        if (id == -2) {
            id = it->second ? proc.xAskSay(a, k) : k == 4 ? proc.xAskEffects(a) : proc.xAskList(a, k);
            if (id < 0) { id = -2; break; }
            if (it->second) q.sayOf = text(q.v.val); else q.old = false;
            ++it;
            continue;
        }
        if (it->second) {
            if (! proc.xTakeSay(id, q.say)) { ++it; continue; }
        } else {
            static lb_xlist_t l;         // (6 KB, and one message thread)
            if (! proc.xTakeList(id, l)) { ++it; continue; }
            q.l = {};
            for (int i = 0; i < l.o.n; ++i) { q.l.v.add(text(l.o.v[i])); q.l.at.push_back(l.at[i]); }
            q.l.wrap = l.o.wrap != 0, q.l.more = l.o.more != 0;
            q.have = true;
            q.lName = q.v.name;
            auto f = std::move(q.then);
            q.then.clear();
            for (auto& g : f) juce::MessageManager::callAsync(g);
        }
        id = -1;
        moved.insert(it->first);
        const auto again = *it;
        it = asks.erase(it);
        if (! again.second && q.old) { q.ask = -2; asks.push_back(again); break; }
    }
}

void XModel::ask(uint64_t key, bool say)
{
    Knob& q = knobs[key];
    int& id = say ? q.sayAsk : q.ask;
    if (id != -1) { if (! say && id >= 0) q.old = true; return; }   // (on its way: then once more)
    id = -2;
    asks.push_back({ key, say });
    awake();
}

void XModel::forget(Ad slot)
{
    for (auto& [key, q] : knobs) {
        Ad s;
        if (! slotOf(adOf((uint32_t) (key >> 8)), s) || adKey(s) != adKey(slot)) continue;
        q.have = false, q.l = {};
        q.held = false;
        hands.erase(key);
        if (q.wanted) ask(key, false);
    }
}

juce::String XModel::name(Ad a, int k) { return juce::String::fromUTF8(kn(a, k).v.name); }
juce::String XModel::val(Ad a, int k)
{
    const Knob& q = kn(a, k);
    return q.held && q.hText.isNotEmpty() ? q.hText : text(q.v.val);
}
float XModel::norm(Ad a, int k)
{
    const Knob& q = kn(a, k);
    if (q.held && q.hNorm >= 0.0f) return q.hNorm;
    if (q.v.norm >= 0.0f) return q.v.norm;
    const int n = q.have ? q.l.v.size() : 0, i = n > 1 ? index(a, k) : -1;
    return i < 0 ? -1.0f : (float) i / (float) (n - 1);
}
double XModel::number(Ad a, int k) { const auto r = read(val(a, k)); return r.ok ? r.v : std::nan(""); }
int XModel::state(Ad a, int k) { const Knob& q = kn(a, k); return q.v.name[0] == 0 ? 3 : label(a, k) ? 2 : q.st; }
bool XModel::label(Ad a, int k)
{
    const auto& n = kn(a, k).v.name;
    return a.kind == 1 && (std::strcmp(n, "SETTING") == 0 || (a.c > 0 && std::strcmp(n, "BAND") == 0));
}
juce::String XModel::why(Ad a, int k) { return kn(a, k).why; }
juce::String XModel::sentence(Ad a) { auto it = says.find(adKey(a)); return it != says.end() ? it->second : juce::String(); }
juce::String XModel::valueSentence(Ad a, int k)
{
    Knob& q = kn(a, k);
    if (q.sayOf == text(q.v.val) && q.sayAsk == -1) return q.say;
    if (q.v.name[0] != 0) ask(knobKey(a, k), true);
    return {};
}
const XModel::List* XModel::list(Ad a, int k)
{
    Knob& q = kn(a, k);
    q.wanted = true;
    if (! q.have || q.old) ask(knobKey(a, k), false);
    return q.have ? &q.l : nullptr;
}
void XModel::whenListed(Ad a, int k, std::function<void()> f)
{
    if (list(a, k) != nullptr) f(); else kn(a, k).then.push_back(std::move(f));
}
int XModel::index(Ad a, int k)
{
    const Knob& q = kn(a, k);
    if (! q.have) return -1;
    if (q.held && q.hIndex >= 0) return juce::jmin(q.hIndex, q.l.v.size() - 1);
    return q.l.v.indexOf(text(q.v.val));
}
const XModel::List* XModel::effects(Ad a) { Ad s; return slotOf(a, s) ? list(s, 4) : nullptr; }
int XModel::effect(Ad a)
{
    Ad s;
    const auto* l = effects(a);
    return l != nullptr && slotOf(a, s) ? l->v.indexOf(val(s, 0)) : -1;
}
void XModel::setEffect(Ad a, int i)
{
    const auto* l = effects(a);
    const int at = effect(a);
    if (l == nullptr || at < 0 || i < 0 || i >= l->v.size() || i == at) return;
    a.c = 0;
    proc.editName((a.kind == 1 ? "KICK FX " : "FX ") + l->v[i]);
    proc.xTurn(a, 4, i - at);
    awake();
}
bool XModel::action(Ad a, int k)
{
    const auto* l = list(a, k);
    return l != nullptr && l->v.size() < 2 && state(a, k) < 2;
}
const lb_xpart_t* XModel::part(int what, const juce::String& nm) const
{
    for (auto& p : parts[juce::jlimit(0, 3, what)]) if (nm == p.part) return &p;
    return nullptr;
}
std::shared_ptr<const XModel::P::Pic> XModel::pic(const P::PicAsk& a) const
{
    auto it = pics.find(a.key());
    return it != pics.end() ? it->second : nullptr;
}
juce::String XModel::startVal(Ad a, int k)
{
    if (starts == nullptr && (starts = proc.starts()) == nullptr) return {};
    auto at = [&](Ad x) -> const lb_xknob_t* {
        auto it = starts->v.find(P::Starts::key(m.kslot - 1, x));
        return it != starts->v.end() ? &it->second[(size_t) (k & 3)] : nullptr;
    };
    const auto* v = at(a);
    if (v == nullptr || name(a, k) != juce::String::fromUTF8(v->name) || v->name[0] == 0) return {};
    if (Ad s; slotOf(a, s)) {            // (another effect there than on a new FM-1: its settings have no start)
        auto it = starts->v.find(P::Starts::key(m.kslot - 1, s));
        if (it == starts->v.end() || text(it->second[0].val) != val(s, 0)) return {};
    }
    return text(v->val);
}

// ---- a hand ----
void XModel::named(Ad a, int k)
{
    static const char* D[4] = { "", "SNARE ", "HAT ", "CLAP " };
    const auto n = name(a, k);
    if (n.isNotEmpty()) proc.editName((a.kind == 1 ? juce::String("KICK ") : a.kind == 2 ? juce::String(D[a.b & 3]) : juce::String()) + n);
}
void XModel::begin(Ad a, int k)
{
    Knob& q = kn(a, k);
    if (q.have) { q.wanted = true; ask(knobKey(a, k), false); }   // (its list may hang on another setting: looked at again, the one there used meanwhile)
    else list(a, k);
    ++proc.handsOn;                      // (one step of UNDO, however long the hand stays still on it)
    if (onGesture) onGesture(a, k, true);
}
void XModel::end(Ad a, int k)
{
    --proc.handsOn;
    if (onGesture) onGesture(a, k, false);
}

void XModel::hold(Ad a, int k, const juce::String& t, float nm, int i)
{
    Knob& q = kn(a, k);
    q.held = true;
    q.hText = t, q.hNorm = nm, q.hIndex = i;
    q.hAt = nowMs();
    hands.insert(knobKey(a, k));
    moved.insert(knobKey(a, k));
    awake();
    if (telling) return;
    // (the panels that show it, at once)
    const std::set<uint64_t> mk { knobKey(a, k) };
    telling = true;
    for (size_t j = 0; j < views.size(); ++j) {
        auto* v = views[j];
        if (v == nullptr || ! v->told || v->fresh || v->keys.count(adKey(a)) == 0) continue;
        Moved mv;
        mv.settings = true;
        mv.knobs = &mk;
        auto f = v->told;
        f(mv);
    }
    telling = false;
}
void XModel::turn(Ad a, int k, int n)
{
    if (n == 0 || label(a, k)) return;
    named(a, k);
    proc.xTurn(a, k, n);
    awake();
}
void XModel::step(Ad a, int k, int n)
{
    if (n == 0 || label(a, k)) return;
    const auto* l = list(a, k);
    if (l != nullptr && l->v.size() < 2) { turn(a, k, n); return; }
    if (const int i = l != nullptr ? index(a, k) : -1; i >= 0) {
        const int c = l->v.size();
        set(a, k, l->wrap ? ((i + n) % c + c) % c : i + n);
        return;
    }
    named(a, k);
    proc.xStep(a, k, n);
    awake();
}
void XModel::set(Ad a, int k, int i)
{
    const auto* l = list(a, k);
    if (l == nullptr || l->v.isEmpty() || label(a, k)) return;
    i = juce::jlimit(0, l->v.size() - 1, i);
    const int from = index(a, k);
    if (i == from) { if (kn(a, k).held) kn(a, k).hAt = nowMs(); return; }
    named(a, k);
    auto at = [&](int j) { return j >= 0 && j < (int) l->at.size() ? l->at[(size_t) j] : -1.0f; };
    const float g = at(i);
    // (28 Dec 2026: a kick's END has AIR on one side, ms on the other, OFF between: its gauge goes down, then up; 10 % and 200 MS are at one place of it)
    bool down = false, up = false;
    for (int j = 1; j < (int) l->at.size(); ++j) down = down || at(j) < at(j - 1), up = up || at(j) > at(j - 1);
    if (down && up && from >= 0) proc.xStep(a, k, i - from, l->v[i]);
    else if (g >= 0.0f && ! (down && up) && g != at(i - 1) && g != at(i + 1)) proc.xPut(a, k, g, l->v[i]);   // (its gauge is that value's alone: a bounded turn)
    else proc.xPick(a, k, l->v[i], from >= 0 ? i - from : 0);
    hold(a, k, l->v[i], g >= 0.0f ? g : l->v.size() > 1 ? (float) i / (float) (l->v.size() - 1) : -1.0f, i);
}
void XModel::put(Ad a, int k, float to)
{
    if (label(a, k)) return;
    to = juce::jlimit(0.0f, 1.0f, to);
    const auto* l = list(a, k);
    int i = -1;
    if (l != nullptr) {
        float best = 9.0f;
        for (int j = 0; j < (int) l->at.size(); ++j)
            if (l->at[(size_t) j] >= 0.0f && std::abs(l->at[(size_t) j] - to) < best) { best = std::abs(l->at[(size_t) j] - to); i = j; }
        if (i < 0) { set(a, k, juce::roundToInt(to * (float) (l->v.size() - 1))); return; }   // (no gauge: its place in the list)
    }
    named(a, k);
    proc.xPut(a, k, to);
    hold(a, k, i >= 0 ? l->v[i] : juce::String(), to, i);
}
void XModel::setText(Ad a, int k, const juce::String& v)
{
    if (const auto* l = list(a, k); l != nullptr && l->v.contains(v.trim())) { set(a, k, l->v.indexOf(v.trim())); return; }
    if (label(a, k)) return;
    named(a, k);
    proc.xPick(a, k, v.trim());
    awake();
}
bool XModel::toStart(Ad a, int k)
{
    const auto v = startVal(a, k);
    if (v.isEmpty()) return false;
    setText(a, k, v);
    return true;
}

// ---- a value's text ----
XModel::Num XModel::read(const juce::String& t0)
{
    Num r;
    auto t = t0.toUpperCase().replaceCharacter(',', '.').removeCharacters(" ");
    if (t.startsWithChar('X') && t.length() > 1) { t = t.substring(1); r.unit = Num::Times; }
    int i = t.startsWithChar('-') || t.startsWithChar('+') ? 1 : 0;
    const int from = i;
    while (i < t.length() && (juce::CharacterFunctions::isDigit(t[i]) || t[i] == '.')) ++i;
    if (i == from) return {};
    r.v = t.substring(0, i).getDoubleValue();
    const auto u = t.substring(i);
    if (u == "HZ") r.unit = Num::Hz;
    else if (u == "K" || u == "KHZ") r.unit = Num::Hz, r.v *= 1000.0;
    else if (u == "MS") r.unit = Num::Ms;
    else if (u == "S" || u == "SEC") r.unit = Num::Ms, r.v *= 1000.0;
    else if (u == "DB") r.unit = Num::Db;
    else if (u == "ST" || u == "SEMI") r.unit = Num::Semi;
    else if (u == "%") r.unit = Num::Percent;
    else if (u == "X") r.unit = Num::Times;
    else if (u.startsWithChar('/')) {    // (1/8, 1/8T a triplet's, 1/8D or 1/8. dotted)
        const double d = u.substring(1).getDoubleValue();
        if (d <= 0.0) return {};
        r.unit = Num::Note;
        r.v = r.v / d * (u.endsWithChar('T') ? 2.0 / 3.0 : u.endsWithChar('D') || u.endsWithChar('.') ? 1.5 : 1.0);
    } else if (u.isNotEmpty()) return {};
    r.ok = true;
    return r;
}
int XModel::nearest(Ad a, int k, const juce::String& typed) { const auto* l = list(a, k); return l != nullptr ? nearest(l->v, typed) : -1; }
int XModel::nearest(const juce::StringArray& v, const juce::String& typed)
{
    if (typed.trim().isEmpty()) return -1;
    auto flat = [](const juce::String& s) { return s.toUpperCase().removeCharacters(" "); };
    const auto t = flat(typed);
    int starts1 = -1, nStarts = 0;
    for (int i = 0; i < v.size(); ++i) {
        const auto e = flat(v[i]);
        if (e == t) return i;
        if (e.startsWith(t)) { starts1 = i; ++nStarts; }
    }
    const auto r = read(typed);
    if (! r.ok) return nStarts == 1 ? starts1 : -1;
    int best = -1;
    double far = 0.0;
    for (int i = 0; i < v.size(); ++i) {
        const auto e = read(v[i]);
        if (! e.ok || (r.unit != Num::None && e.unit != Num::None && e.unit != r.unit) || (r.unit == Num::Note) != (e.unit == Num::Note)) continue;
        const double d = std::abs(e.v - r.v);
        if (best < 0 || d < far) { best = i; far = d; }
    }
    if (r.v == 0.0 && far > 0.0)         // (0 where nothing is 0: OFF)
        if (const int off = v.indexOf("OFF"); off >= 0) return off;
    return best;
}
