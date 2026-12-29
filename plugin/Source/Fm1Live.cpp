#include "Fm1Live.h"
#include "PluginProcessor.h"
#include "Fm1State.h"

static double nowMs() { return juce::Time::getMillisecondCounterHiRes(); }
static juce::String kickName(int k) { return "K" + juce::String(k + 1); }
static juce::String text(const char* p, size_t n) { size_t k = 0; while (k < n && p[k]) ++k; return juce::String(p, k); }   // (the FM-1's twelve or sixteen letters)
static bool sameText(const juce::String& a, const char* b, size_t most) { return a == text(b, most); }

void Fm1Live::stop()
{
    stopTimer();
    *alive = false;
    proc.turnsWanted = false;
    if (linked) proc.link.onAnswer = {}, proc.link.cancel();
    running = linked = reading = false;
}

// ------------------------------------------------------------------------------------------------------- the start ---
bool Fm1Live::refuse(const juce::String& t, bool send)
{
    Now n;
    n.at = At::Refused, n.word = "LIVE CAN'T START", n.text = t, n.sendFirst = send, n.kick = send ? kick : -1;
    shown = n;
    stopTimer();
    sendChangeMessage();
    return false;
}

void Fm1Live::on()
{
    if (isOn()) return;
    if (proc.controller()) { refuse("CONTROLLER is on: the FM-1 plays this window and is silent itself. Turn CONTROLLER off, then LIVE."); return; }
    if (proc.desk.busy() || proc.link.taken()) { refuse("The FM-1 is busy with an exchange: LIVE once it is over."); return; }
    shown = {};
    shown.at = At::Starting, shown.word = "LIVE STARTS", shown.text = "Reading the FM-1, a dated copy kept...";
    reading = true;
    auto a = alive;
    proc.desk.read([this, a](bool ok) {
        if (! *a || ! reading) return;
        reading = false;
        if (! ok) refuse(proc.desk.text);
        else if (! proc.desk.kept()) refuse(Fm1Desk::notKept() + "LIVE doesn't start without it.");
        else started();
    });
    sendChangeMessage();
}

void Fm1Live::started()
{
    const auto& w = proc.link.who();
    const juce::String its = w.version.isEmpty() ? juce::String("This FM-1's LOAF BREAKER") : "The FM-1's LOAF BREAKER " + w.version;
    if (! w.talks) { refuse(its + " doesn't take a knob from the plugin: update it from the site, then LIVE."); return; }
    if (w.playing == 1 && (w.unsaved & 1)) { refuse("The FM-1 plays and has something it hasn't saved: SAVE on it (or stop it), then LIVE."); return; }
    was = proc.desk.image();
    // its knobs, those of here: the pages of the kick, by their numbers and their names; each one's four knobs are compared as they are looked at
    pages.clear();
    bool ours = false;
    lb_model_t m {};
    proc.silent(false, [&](Core& c) {
        std::vector<lb_xpart_t> p(128);
        c.model(&m);
        p.resize((size_t) c.xParts(0, p.data(), (int) p.size()));
        static const uint8_t INFO[] = { 0x7D, 0x43, 0x48, 7 };
        std::vector<uint8_t> o(8192);
        const uint32_t got = c.fm1Says(INFO, 4, o.data(), (uint32_t) o.size());   // (what an FM-1 of this very version would list)
        const auto d = Fm1Link::dataOf(o.data(), got);
        const auto mine = Fm1Link::partsOf(d.data(), d.size());
        ours = ! mine.empty() && mine.size() == w.parts.size()
               && std::equal(mine.begin(), mine.end(), w.parts.begin(), [](auto& a, auto& b) { return a.number == b.number && a.name == b.name; });
        for (auto& x : p) {
            Page g { x.ad, x.part, { x.kname[0], x.kname[1], x.kname[2], x.kname[3] } };
            if ((g.band = g.knob[3] == "BAND"))
                for (lb_xknob_t k[4]; g.bands < 8; ++g.bands) {
                    lb_xaddr_t b = x.ad;
                    b.c = (uint8_t) (g.bands + 1);
                    c.xRead(&b, 1, k);
                    if (k[0].name[0] == 0) break;
                }
            pages.push_back(g);
        }
    });
    if (! ours || pages.empty()) { refuse(its + " doesn't have the same knobs as this plugin: update the one that is behind, then LIVE."); return; }
    kick = juce::jlimit(0, 19, m.kslot - 1);
    juce::MemoryBlock mine;
    juce::String rep;
    lb_diff_t d {};
    if (was == nullptr || ! proc.exportFm1(mine, rep, was.get()) || ! proc.fm1Diff(mine, *was, d)) {
        refuse("What the FM-1 has could not be compared with what is here.");
        return;
    }
    same = ~d.kick;
    if (! (same >> kick & 1u)) { refuse(kickName(kick) + " isn't the same on the FM-1. Send it first (it asks for SEL, once), then LIVE.", true); return; }

    todo.clear(), looks.clear(), bandAt.clear(), apart.clear();
    mend = {};
    asked = Q::None;
    misses = goes = 0, touched = turned = 0, there = -1;
    save = notKnobs = away = undo = false, sure = true, stuck.clear(), fresh = true;
    said = {};
    LoafBreakerProcessor::HistView h;
    proc.histIfNew(histSeen, h);
    histAt = 0.0, quiet = askAt = nowMs();
    proc.turnsClear();
    proc.turnsWanted = true;
    running = linked = true;
    auto a = alive;
    proc.link.onAnswer = [this, a](bool ok, const std::vector<uint8_t>& v) { if (*a) answered(ok, v); };
    proc.link.live([this, a](bool ok, const juce::String& t, const juce::MemoryBlock&) { if (*a) ended(ok, t); });
    walk(true);                                              // (what isn't in a save, STACK's SOLO: put as it is here)
    if (! running) return;
    startTimer(10);
    tell();
}

// ----------------------------------------------------------------------------------------------------------- the end ---
void Fm1Live::off() { if (reading) { reading = false; proc.desk.cancel(); shown = {}; sendChangeMessage(); } else if (linked) proc.link.cancel(); }

void Fm1Live::ended(bool ok, const juce::String& t)
{
    proc.turnsWanted = false;
    proc.link.onAnswer = {};
    running = linked = false;
    stopTimer();
    if (others) { others = false; refuse("The FM-1's LOAF BREAKER doesn't have the same knobs as this plugin: update the one that is behind, then LIVE."); return; }
    if (silent) ok = false;
    Now n;
    n.word = ok ? "LIVE IS OFF" : "LIVE STOPPED";
    n.text = (silent ? juce::String("The FM-1 doesn't answer any more. ") : t.isEmpty() ? juce::String() : t + " ")
             + (touched && ok ? "The FM-1 plays what was turned and hasn't saved it: SAVE on it keeps it."
             : touched ? "What was turned and not kept is lost if it was switched off." : turned ? "What was turned is saved on the FM-1." : "");
    silent = false;
    n.canPutBack = turned != 0 && was != nullptr;
    shown = n;
    sendChangeMessage();
}

void Fm1Live::putBack()
{
    if (was == nullptr) return;
    if (! linked) { proc.desk.putBack(was); return; }
    auto a = alive;
    proc.link.cancel();
    // (the port let go first: the link says it is over, then the FM-1 is sent what it had)
    struct Wait : juce::Timer { std::function<bool()> f; void timerCallback() override { if (f()) { stopTimer(); delete this; } } };
    auto* w = new Wait;
    w->f = [this, a] { if (! *a) return true; if (linked) return false; proc.desk.putBack(was); return true; };
    w->startTimer(10);
}

void Fm1Live::keep()
{
    if (! running || save) return;
    save = true;
    tell();
}

void Fm1Live::follow()
{
    if (! running) return;
    walk(true);
    tell();
}

void Fm1Live::look(const lb_xaddr_t& ad)
{
    if (std::none_of(looks.begin(), looks.end(), [&](auto& l) { return l.a == ad.a && l.c == ad.c; })) looks.push_back(ad);
}

void Fm1Live::other(int k)
{
    if (k == kick || k < 0 || k > 19) return;
    kick = k;
    away = ! (same >> k & 1u);
    todo.clear(), apart.clear(), looks.clear();
    mend = {};
    goes = 0;
    if (! away) walk(false);
}

void Fm1Live::walk(bool m)
{
    looks.clear(), stuck.clear();
    mending = m;
    for (auto& p : pages) {
        if (p.part == "MAKE") continue;                      // (it draws: what it made is in the others)
        lb_xaddr_t a = p.ad;
        if (p.band) for (int b = 1; b <= p.bands; ++b) { a.c = (uint8_t) b; looks.push_back(a); }
        else looks.push_back(a);
    }
}

// ------------------------------------------------------------------------------------------------------------- turning ---
void Fm1Live::turns()
{
    lb_xrun_t r[64];
    bool gone = false;
    for (int n; (n = proc.turnsRead(r, 64, gone)) > 0;)
        for (int i = 0; i < n; ++i) {
            if (r[i].ad.kind != 1) continue;                 // (the kick's alone)
            quiet = nowMs();
            histAt = 0.0;                                    // (a step of UNDO that is this turn's)
            other(r[i].kick - 1);
            if (away || r[i].knob > 5) continue;
            const auto* p = page(r[i].ad.a);
            if (p != nullptr && (p->part == "MAKE" || (r[i].knob < 4 && p->knob[r[i].knob] == "PRESET"))) { notKnobs = true; walk(false); continue; }
            mending = true, fresh = false;
            stuck.erase(key(r[i].ad, r[i].knob));
            if (! todo.empty() && std::memcmp(&todo.back().ad, &r[i].ad, sizeof r[i].ad) == 0 && todo.back().knob == r[i].knob && (todo.back().n > 0) == (r[i].n > 0)
                && std::abs(todo.back().n + r[i].n) < 9999)
                todo.back().n = (int16_t) (todo.back().n + r[i].n);
            else
                todo.push_back(r[i]);
        }
    if (gone && ! away) walk(true);                          // (more than can be noted: every knob there put where it is here)
}

void Fm1Live::knob(const lb_xaddr_t& ad, int k, int n, Q what)
{
    if (proc.link.question(8, { 0, ad.a, (uint8_t) k, (uint8_t) (int8_t) n, ad.c })) asked = what, askedAd = ad;
}

bool Fm1Live::towards(const lb_xaddr_t& ad)
{
    const auto* p = page(ad.a);
    if (p == nullptr || ! p->band || ad.c == 0) return true;
    const auto it = bandAt.find(ad.a);
    if (it == bandAt.end()) { knob(ad, 0, 0, Q::Band); return false; }   // (which one it is on)
    if (it->second == ad.c) return true;
    knob(ad, 3, it->second < ad.c ? 1 : -1, Q::Band);
    return false;
}

void Fm1Live::next()
{
    if (asked != Q::None || ! running) return;
    const double t = nowMs(), k = Fm1Link::patience;
    if (away) return;
    if (there != kick && ! away && (there < 0 || ! todo.empty() || t - quiet < 500.0)) {
        if (goes >= 3) { todo.clear(); return; }              // (it doesn't stay on it: said)
        if (proc.link.question(9, { 1, (uint8_t) kick })) asked = Q::Go, ++goes, bandAt.clear();
        return;
    }
    if (! todo.empty()) {
        if (mend.is) look(mend.ad);                          // (29 Dec 2026: that knob's page again, or it stayed where it was)
        mend = {};                                           // (the hand goes on: looked at once it rests)
        auto& r = todo.front();
        if (! towards(r.ad)) return;
        const auto* p = page(r.ad.a);
        // (an effect's wheel, its switch, a list of bands: a message a detent, as the FM-1 counts them)
        const bool one = r.knob > 3 || (p != nullptr && p->knob[r.knob].startsWith("BAND"));
        const int n = one ? (r.n > 0 ? 1 : -1) : juce::jlimit(-100, 100, (int) r.n);
        const auto ad = r.ad;
        touched |= 1u << kick, turned |= 1u << kick;
        said = {};
        knob(ad, r.knob, n, Q::Turn);
        if ((r.n = (int16_t) (r.n - n)) == 0) todo.pop_front();
        if (p != nullptr && p->knob[0] == "BAND 1") bandAt.clear();   // (MID TYPE's knobs take MID EQ's band in hand with them)
        return;
    }
    if (t - quiet < 60.0) return;                            // (the hand is still at it: nothing compared, its next turn at once)
    if (mend.is) {
        if (t < mend.at || ! towards(mend.ad)) return;
        // where it is in the list of its values, and where it is to go
        int d = 0;
        lb_xknob_t q[4] {};
        const auto now = apart[key(mend.ad, mend.k)];
        proc.silent(false, [&](Core& c) {
            c.xRead(&mend.ad, 1, q);
            auto l = std::make_unique<lb_xlist_t>();
            if (mend.k < 4 && c.xList(mend.ad, mend.k, l.get()) > 0) {
                int a = -1, b = -1;
                for (int i = 0; i < l->o.n; ++i) {
                    if (a < 0 && sameText(now, l->o.v[i], 16)) a = i;
                    if (b < 0 && std::strncmp(q[mend.k].val, l->o.v[i], 16) == 0) b = i;
                }
                if (a >= 0 && b >= 0) d = b - a;
            } else if (mend.k == 4) {
                char nm[64][16];
                int cur = 0, a = -1;
                const int n = c.xFxList(mend.ad, nm, 64, &cur);
                for (int i = 0; i < n; ++i) if (sameText(now, nm[i], 12)) a = i;
                if (a >= 0) d = cur - a;
            } else if (mend.k == 5) d = now == "ON" ? -1 : 1;
        });
        if (d == 0) d = mend.tries & 1 ? -1 : 1;
        if (! fresh) touched |= 1u << kick, turned |= 1u << kick;
        const auto* p = page(mend.ad.a);
        const bool one = mend.k > 3 || (p != nullptr && p->knob[mend.k].startsWith("BAND"));
        ++mend.tries;
        knob(mend.ad, mend.k, one ? (d > 0 ? 1 : -1) : juce::jlimit(-100, 100, d), Q::Look);
        if (p != nullptr && p->knob[0] == "BAND 1") bandAt.clear();   // (as a turn of it)
        return;
    }
    if (! looks.empty()) {
        if (! towards(looks.front())) return;
        knob(looks.front(), 0, 0, Q::Look);
        if (asked == Q::Look) looks.pop_front();
        return;
    }
    fresh = false;                                           // (all of it looked at)
    if (save) { if (proc.link.question(9, { 3, 0 }, 6000.0)) asked = Q::Save; return; }
    if (t - askAt > 1000.0 * k) { if (proc.link.question(13, { 1, 0 })) asked = Q::Ask, askAt = t; }
}

void Fm1Live::answered(bool ok, const std::vector<uint8_t>& a)
{
    const auto q = asked;
    asked = Q::None;
    if (! ok) {
        if (proc.link.mute || ++misses >= 4) { silent = true; proc.link.cancel(); return; }
        // (heard or not? its page looked at again: what isn't as here is turned there)
        if (q == Q::Turn || q == Q::Band || q == Q::Look) { bandAt.erase(askedAd.a); if (q != Q::Band) look(askedAd), mending = true; }
        next();
        return;
    }
    misses = 0;
    switch (q) {
        case Q::Go: there = a.size() > 1 ? a[1] : kick; if (there == kick) goes = 0; break;
        case Q::Save:
            save = false;
            if (apart.empty() && sure) {                     // what the FM-1 has now, as far as this kick goes: remembered as exchanged
                juce::MemoryBlock i = *was;
                std::vector<juce::MemoryBlock> b;
                std::vector<uint8_t> to;
                std::vector<Fm1State::Item> items;
                for (int k = 0; k < 20; ++k) if (turned >> k & 1u) b.push_back(proc.kickRead(nullptr, k)), to.push_back((uint8_t) k), items.push_back({ 0, k, {} });
                if (! b.empty() && proc.putKicksFm1(i, b, to)) {
                    proc.fm1State->read(std::make_shared<const juce::MemoryBlock>(i), true);
                    proc.fm1State->exchanged(items, false);
                }
            }
            touched = 0;
            said = "Kept: the FM-1 has saved it.";
            break;
        case Q::Ask: if (a.size() > 20) { if (there != a[20]) bandAt.clear(); there = a[20]; if (there == kick) goes = 0; } break;
        case Q::Band: case Q::Look: case Q::Turn: {
            if (a.size() < 2 + 4 * 29) break;
            const auto* t = reinterpret_cast<const char*>(a.data());
            if (const auto* p = page(askedAd.a); p != nullptr && p->band) {   // the band it is on, by its name
                lb_xaddr_t ad = askedAd;
                int on = 0;
                proc.silent(false, [&](Core& c) {
                    lb_xknob_t k[4];
                    for (int b = 1; b <= p->bands; ++b) {
                        ad.c = (uint8_t) b;
                        c.xRead(&ad, 1, k);
                        if (sameText(text(t + 2 + 3 * 29 + 12, 16), k[3].val, 16) && (on == 0 || b == askedAd.c)) on = b;
                    }
                });
                if (on != 0) bandAt[ad.a] = on;
                if (on != 0 && q != Q::Band && askedAd.c != 0 && on != askedAd.c) {   // (29 Dec 2026: it was on another band, which took the turn: both looked at)
                    ad.c = (uint8_t) on;
                    look(ad), look(askedAd);
                    mend = {};
                    mending = true;
                    break;
                }
            }
            if (q == Q::Band) break;
            turns();
            if (todo.empty() && ! away && nowMs() - quiet >= 60.0) compare(askedAd, a);
            else if (! away) look(askedAd);
            break;
        }
        case Q::None: break;
    }
    next();
    tell();
}

// what the FM-1 says of that page beside what it says here
void Fm1Live::compare(const lb_xaddr_t& ad, const std::vector<uint8_t>& a)
{
    const auto* t = reinterpret_cast<const char*>(a.data());
    lb_xknob_t q[4] {}, f[4] {};
    const bool fx = a.size() >= 2 + 4 * 29 + 15;             // (an effect's page: its name, on or not, which of how many)
    proc.silent(false, [&](Core& c) {
        c.xRead(&ad, 1, q);
        lb_xaddr_t e = ad;
        e.kind |= 0x80;
        if (fx) c.xRead(&e, 1, f);
    });
    turns();
    if (! todo.empty() || away) { look(ad); return; }        // (turned as it was read)
    if (fresh && ! notKnobs)
        for (int k = 0; k < 4; ++k)
            if (! sameText(text(t + 2 + 29 * k, 12), q[k].name, 12)) { others = true; proc.link.cancel(); return; }
    int first = -1;
    auto one = [&](int k, const juce::String& now, bool is) {
        if (is) { apart.erase(key(ad, k)); return; }
        apart[key(ad, k)] = now;
        if (first < 0 && stuck.count(key(ad, k)) == 0) first = k;
    };
    if (fx) {
        one(4, text(t + 118, 12), sameText(text(t + 118, 12), f[0].val, 12));
        one(5, a[130] ? "ON" : "OFF", f[1].val[0] == '-' || juce::String(f[1].val) == (a[130] ? "ON" : "OFF"));
        for (int c = 1; first < 0 && mending && ad.c == 0 && c < a[132]; ++c) {   // (its other pages)
            lb_xaddr_t o = ad;
            o.c = (uint8_t) c;
            look(o);
        }
    }
    if (! fx || (apart.count(key(ad, 4)) == 0 && apart.count(key(ad, 5)) == 0))   // (another effect: its knobs are others)
        for (int k = 0; k < 4; ++k) {
            const auto now = text(t + 2 + 29 * k + 12, 16);
            if (std::strcmp(q[k].name, "PRESET") == 0) continue;   // (COPY K20: said of its other kicks too)
            one(k, now, sameText(text(t + 2 + 29 * k, 12), q[k].name, 12) && sameText(now, q[k].val, 16));
        }
    if (first < 0 || ! mending) { mend = {}; return; }
    if (! (mend.is && mend.ad.a == ad.a && mend.ad.c == ad.c && mend.k == first)) {
        mend = { true, ad, first, 0, 0.0 };
        if (nowMs() - quiet > 700.0) { if (! fresh) sure = false; return; }   // (not turned there for a while: at once)
    } else if (mend.tries >= 10) {                           // (it doesn't get there: said; the page's others)
        stuck.insert(key(ad, first));
        mend = {};
        look(ad);
        return;
    }
    mend.at = nowMs() + 330.0 * Fm1Link::patience;           // (0.3 s: what the FM-1 waits for at OFF, at 40 HZ)
}

void Fm1Live::timerCallback()
{
    if (! running) return;
    turns();
    const double t = nowMs();
    LoafBreakerProcessor::HistView h;
    if (proc.histIfNew(histSeen, h)) histAt = t;
    if (histAt > 0.0 && t - histAt > 200.0 && todo.empty() && t - quiet > 1000.0 && looks.empty() && ! mend.is && (asked == Q::None || asked == Q::Ask)) {   // (nor a look still to be answered: what it finds is a knob's)
        // (something changed that no knob turned: is the kick another?)
        histAt = 0.0;
        lb_model_t m {};
        proc.silent(false, [&](Core& c) { c.model(&m); });
        if (m.kslot - 1 != kick) other(m.kslot - 1);
        else if (! away) walk(undo || (mending && ! notKnobs && ! apart.empty()));   // (a knob still on its way there goes on)
        undo = false;
    }
    next();
    tell();
}

void Fm1Live::tell()
{
    if (! running) return;
    Now n;
    n.kick = kick;
    n.canKeep = touched != 0 && ! save, n.kept = touched == 0 && said.isNotEmpty();
    n.canPutBack = turned != 0;
    const juce::String k = kickName(kick);
    if (apart.empty()) stuck.clear(), notKnobs = notKnobs && ! looks.empty();
    for (auto& [id, now] : apart) {
        lb_xaddr_t ad { 1, (uint8_t) (id >> 16), 0, (uint8_t) (id >> 8) };
        const auto* p = page(ad.a);
        const int i = (int) (id & 0xFF);
        if (p != nullptr && n.apart.size() < 6)
            n.apart.add(p->part + (i == 4 ? ": another effect" : i == 5 ? ": ON or OFF" : p->knob[i].isEmpty() ? juce::String() : " " + p->knob[i])
                       + ", " + (now.isEmpty() ? juce::String("nothing") : now) + " there");
    }
    const bool busy = ! todo.empty() || ! looks.empty() || mend.is || save || (asked != Q::None && asked != Q::Ask) || there < 0;
    if (away) n.at = At::Parted, n.word = "NOT ON THE FM-1", n.text = k + " isn't the same on the FM-1: send it first, or go back to a kick that is.", n.sendFirst = true;
    else if (there >= 0 && there != kick) n.at = At::Parted, n.word = "ANOTHER KICK THERE",
        n.text = "The FM-1 has gone to " + kickName(there) + " (its pattern's own kick, or a hand on it). Your next turn brings it back to " + k + ".";
    else if (! apart.empty() && ! mend.is) {
        n.at = At::Parted, n.canFollow = stuck.empty(), n.sendFirst = ! stuck.empty();
        n.word = "PARTED AT " + n.apart[0].upToFirstOccurrenceOf(",", false, false);
        n.text = (notKnobs || ! mending ? juce::String("MAKE, DICE and presets aren't live: only a knob is. ") : juce::String()) + "Not the same: " + n.apart.joinIntoString("; ")
                 + (apart.size() > (size_t) n.apart.size() ? " and more." : ".")
                 + (! stuck.empty() ? " A knob there goes by steps that don't stop there: send " + k + " to have it (LIVE off first)." : juce::String(" The FM-1 can be made to follow."));
    } else if (busy) n.at = At::Moving, n.word = "LIVE", n.text = save ? juce::String("The FM-1 saves...") : k + " follows on the FM-1.";
    else n.at = At::Same, n.word = k + " SAME ON THE FM-1",
        n.text = said.isNotEmpty() ? said : "Turn a knob of " + k + ": the FM-1's turns with it. MAKE, DICE and presets aren't live.";
    if (n == shown) return;
    shown = n;
    sendChangeMessage();
}
