// Fm1State.h says what this is
#include "PluginProcessor.h"
#include "Fm1State.h"
#include "Fm1Live.h"

using Why = Fm1Link::Why;
using PhaseOf = Fm1Link::Phase;
const char* const Fm1State::SITE = "https://flexor-r.github.io/loaf-breaker/";
static double nowMs() { return juce::Time::getMillisecondCounterHiRes(); }

static juce::MemoryBlock packed(const juce::MemoryBlock& b)
{
    juce::MemoryBlock z;
    juce::MemoryOutputStream m(z, false);
    { juce::GZIPCompressorOutputStream g(m, 9); g.write(b.getData(), b.getSize()); }
    m.flush();
    return z;
}
static juce::MemoryBlock unpacked(const juce::MemoryBlock& z)
{
    juce::MemoryBlock b;
    juce::MemoryInputStream m(z, false);
    juce::GZIPDecompressorInputStream g(m);
    for (char t[4096];;) {                                   // (no backup is near 200 KB: a project damaged stops there)
        const int n = g.read(t, (int) sizeof t);
        if (n <= 0 || b.getSize() > 200000) return b;
        b.append(t, (size_t) n);
    }
}
static bool any(const lb_diff_t& d) { return (d.kick | d.pat[0] | d.pat[1] | d.rest) != 0u; }
static int count(const lb_diff_t& d) { return juce::countNumberOfBits(d.kick) + juce::countNumberOfBits(d.pat[0]) + juce::countNumberOfBits(d.pat[1]) + juce::countNumberOfBits(d.rest); }
static std::vector<Fm1State::Item> items(const lb_diff_t& d, const lb_list_t& l)
{
    std::vector<Fm1State::Item> v;
    for (int i = 0; i < 20; ++i) if (d.kick >> i & 1u) v.push_back({ 0, i, Fm1Desk::name(l, 0, i) });
    for (int i = 0; i < 64; ++i) if (d.pat[i >> 5] >> (i & 31) & 1u) v.push_back({ 1, i, {} });
    for (int i = 0; i < LB_PIECES; ++i) if (d.rest >> i & 1u) v.push_back({ 3, i, Fm1Desk::label(3, i) });
    return v;
}
static juce::String called(const std::vector<Fm1State::Item>& v)
{
    juce::StringArray s;
    for (auto& i : v) {
        if (s.size() == 6 && v.size() > 7) { s.add(juce::String((int) v.size() - 6) + " more"); break; }
        s.add(i.kind == 3 ? i.name : Fm1Desk::label(i.kind, i.i) + (i.name.isEmpty() ? "" : " " + i.name));
    }
    return s.joinIntoString(", ");
}
static juce::String date(juce::int64 ms) { return juce::Time(ms).formatted("%d %b, %H:%M").trimCharactersAtStart("0"); }

bool Fm1State::Now::operator==(const Now& o) const
{
    auto same = [](const std::vector<Item>& a, const std::vector<Item>& b) {
        return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](const Item& x, const Item& y) { return x.kind == y.kind && x.i == y.i && x.name == y.name; });
    };
    return at == o.at && tone == o.tone && word == o.word && line == o.line && act == o.act && label == o.label && percent == o.percent && seconds == o.seconds
           && version == o.version && edition == o.edition && playing == o.playing && asking == o.asking && sent == o.sent && same(here, o.here) && same(there, o.there);
}

Fm1State::Fm1State(LoafBreakerProcessor& p) : juce::Thread("FM-1 state"), proc(p) {}
void Fm1State::start()
{
    if (on) return;
    on = true;
    proc.desk.addChangeListener(this);
    proc.link.onEnd = [this] { transferOver(); };
    shown = make();
    startTimer(1000);
}
void Fm1State::stop()
{
    *alive = false;
    if (! on) return;
    on = false;
    stopTimer();
    proc.link.onEnd = {};
    proc.desk.removeChangeListener(this);
    signalThreadShouldExit();
    more.signal();
    stopThread(8000);
}

// ------------------------------------------------------------------------------------------------------- the cable ---
void Fm1State::timerCallback()
{
    const bool busy = proc.link.busy() || proc.desk.busy(), seen = proc.windowsOpen() > 0;
    const double k = Fm1Link::patience, t = nowMs();
    const int ms = juce::jmax(5, juce::roundToInt((busy ? 100.0 : 250.0) * k));
    if (getTimerInterval() != (seen ? ms : 1000)) startTimer(seen ? ms : 1000);
    if (! seen) {                                            // (nobody looks at it: only is it still the one that was read? Unplugged, changed and plugged in again
        bool was;                                            // behind a shut window, it was said the same as here: 29 Dec 2026)
        { const juce::ScopedLock sl(c); was = last != nullptr; }
        if (was) cable();
        return;
    }
    if (t - listed >= 1000.0 * k) { listed = t; cable(); }
    if (nextLook > 0.0 && t >= nextLook && ! busy && isThere && ! proc.controller()) { nextLook = 0.0; look(); }
    LoafBreakerProcessor::HistView h;
    if (proc.histIfNew(histSeen, h)) { moved = t; }
    if (moved > 0.0 && t - moved > 500.0 * k && ! busy) {    // (half a second without a change)
        moved = 0.0;
        const juce::ScopedLock sl(c);
        if (cur >= 0 || last != nullptr) push({ Job::Compare });
    }
    tell();
}

void Fm1State::cable()
{
    if (proc.link.busy()) return;                            // (its own to say: it goes away in the middle of a transfer, and comes back)
    const bool is = proc.link.there();
    if (is && ! isThere) {
        appeared = nowMs();
        nextLook = appeared + 300.0 * Fm1Link::patience;
        tries = 0;
        looked = bad = deskBad = false;
    } else if (! is && isThere)
        left();
    isThere = is;
}

void Fm1State::left()
{
    proc.link.forget();
    nextLook = 0.0;
    looked = done = false;
    const juce::ScopedLock sl(c);
    last = nullptr;                                          // (what is done on it from now on is not seen)
    found.read = false;
    push({ Job::Compare });
}

void Fm1State::look()
{
    ++tries;
    auto a = alive;
    proc.link.look([this, a](bool, const juce::String&, const juce::MemoryBlock&) { if (*a) tell(); });
    tell();
}

void Fm1State::ask()
{
    if (proc.link.busy() || proc.desk.busy() || proc.controller()) return;
    cable();
    bad = deskBad = done = false;
    nextLook = 0.0;
    if (isThere) look();
    tell();
}

// the desk speaks: how it ended is kept, whatever it says next (a kick kept, a file read)
void Fm1State::changeListenerCallback(juce::ChangeBroadcaster*)
{
    const auto& d = proc.desk;
    if (bad && badText.isEmpty() && d.failed && ! d.busy()) badText = d.text;
    if (heard != d.serial && ! d.busy()) {
        heard = d.serial;
        deskBad = d.failed && d.aboutFm1() && proc.link.why() == Why::Done;
        if (deskBad) badText = d.text;
    }
    tell();
}

// the link has ended something: why
void Fm1State::transferOver()
{
    const auto w = proc.link.why();
    const double k = Fm1Link::patience, t = nowMs();
    lookWhy = w;
    if (w == Why::OneAtATime) return;
    if (proc.link.lookedOnly()) {
        looked = true;
        // (held, or still starting: asked again twice, soon; then on a click. Another of our windows has it: seen for nothing, so asked again when it is free)
        if (w == Why::OtherWindow) nextLook = t + 2000.0 * k;
        else if ((w == Why::Taken || w == Why::Deaf) && tries < 3) nextLook = t + (tries == 1 ? 1500.0 : 3000.0) * k;
        if (w == Why::Done) {
            const juce::ScopedLock sl(c);
            const int e = proc.link.who().edition;
            if (e && last == nullptr && (cur < 0 || (mem[(size_t) cur].edition && mem[(size_t) cur].edition != e))) {   // (another FM-1 than the last one: its own memory, if there is one)
                cur = -1;
                for (int i = 0; i < (int) mem.size(); ++i)
                    if (mem[(size_t) i].edition == e && (cur < 0 || mem[(size_t) i].when > mem[(size_t) cur].when)) cur = i;
            }
            if (cur >= 0) push({ Job::Compare }); else found = {};
        }
        return;
    }
    if (w == Why::Done && proc.link.liveLast()) nextLook = t + 200.0 * k;   // (LIVE over: is something not saved there?)
    looked = looked || w == Why::Done;
    const bool is = w == Why::Done || (w != Why::NotThere && proc.link.there());
    if (isThere && ! is) left();
    isThere = is;
    bad = ! (proc.link.liveLast() || w == Why::Done || w == Why::GivenUp || w == Why::Taken || w == Why::OtherWindow || w == Why::NotThere || w == Why::NotOurs || w == Why::TooOld);
    badWhy = w;
    badText = {};
    deskBad = false;
    done = w == Why::Done && proc.link.sentLast();
    if (w == Why::NotBack) { looked = false; const juce::ScopedLock sl(c); last = nullptr; }
}

// ------------------------------------------------------------------------------------------------- the words of it ---
void Fm1State::tell()
{
    auto n = make();
    if (n == shown) return;
    shown = std::move(n);
    sendChangeMessage();
}

Fm1State::Now Fm1State::make()
{
    Now n;
    const auto ph = proc.link.where();
    const auto& w = proc.link.who();
    const auto& desk = proc.desk;
    n.version = w.version, n.edition = w.edition, n.playing = w.playing;
    auto is = [&](At a, Tone t, const juce::String& word, const juce::String& line, Act act = Act::Nothing, const char* label = "") {
        n.at = a, n.tone = t, n.word = word, n.line = line, n.act = act, n.label = label;
        return n;
    };
    switch (ph) {
        case PhaseOf::Sending:
            n.percent = desk.percent;
            return is(At::Sending, Tone::Busy, "SENDING " + juce::String(juce::jmax(0, desk.percent)) + "%",
                      "Don't unplug it. What it plays doesn't change before SEL is pressed on it.", Act::Cancel, "CANCEL");
        case PhaseOf::Asking:
            n.seconds = proc.link.left();
            return is(At::Press, Tone::Look, "PRESS SEL ON THE FM-1",
                      "It asks RESTORE FROM USB: SEL takes it, HOME says no and nothing changes." + (n.seconds > 0 ? " " + juce::String(n.seconds) + " s left." : n.seconds == 0 ? juce::String(" No answer came: it is waited for a little longer.") : juce::String()), Act::How, "HOW");
        case PhaseOf::Restarting: case PhaseOf::Checking:
            return is(At::Restart, Tone::Busy, ph == PhaseOf::Checking ? "CHECKING" : "IT RESTARTS",
                      "Gone after the question, as SEL makes it. It is read back, to be sure of what it has: about ten seconds.");
        case PhaseOf::Reading:
            n.percent = desk.percent;
            return is(At::Reading, Tone::Busy, "READING " + juce::String(juce::jmax(0, desk.percent)) + "%", "Nothing changes on the FM-1.", Act::Cancel, "CANCEL");
        case PhaseOf::Live: {
            const auto& v = proc.fm1Live->now();
            using L = Fm1Live::At;
            return is(At::Live, v.at == L::Same ? Tone::Fine : v.at == L::Parted ? Tone::Look : Tone::Busy, v.word.isEmpty() ? juce::String("LIVE") : v.word, v.text, Act::LiveOff, "LIVE OFF");
        }
        case PhaseOf::Idle: case PhaseOf::Looking: break;
    }
    n.asking = ph == PhaseOf::Looking, n.sent = done && isThere;
    const juce::String why = badText.isNotEmpty() ? badText : desk.text;
    if (bad || deskBad) {
        switch (bad ? badWhy : Why::Done) {
            case Why::Playing: return is(At::Failed, Tone::Wrong, "IT IS PLAYING", why, Act::StopAndSend, "STOP IT AND SEND");
            case Why::SaidNo: return is(At::Failed, Tone::Look, "HOME WAS PRESSED", why, Act::Again, "SEND AGAIN");
            case Why::Nobody: return is(At::Failed, Tone::Look, "NOBODY PRESSED SEL", why, Act::Again, "SEND AGAIN");
            case Why::NotTaken: case Why::NotAsSent: return is(At::Failed, Tone::Wrong, "NOT AS SENT", why, Act::Again, "SEND AGAIN");
            case Why::NotBack: return is(At::Failed, Tone::Wrong, "NOT CHECKED", why, Act::Compare, "READ IT");
            case Why::WentAway: return is(At::Failed, Tone::Wrong, "IT WENT AWAY", why, isThere ? Act::Again : Act::Nothing, isThere ? "TRY AGAIN" : "");
            case Why::Done: if (! desk.kept()) return is(At::Failed, Tone::Wrong, "NO COPY KEPT", why, Act::Again, "TRY AGAIN");
                return is(At::Failed, Tone::Look, "LOOK FIRST", why, Act::Compare, "COMPARE");
            default: return is(At::Failed, Tone::Wrong, "IT DIDN'T WORK", why, Act::Again, "TRY AGAIN");
        }
    }
    if (proc.controller() && proc.controllerState() == 2)
        return is(At::Controller, Tone::Fine, "IT PLAYS THIS WINDOW", "CONTROLLER: the FM-1's keys and knobs are this window's. Its own music is stopped.", Act::GiveBack, "BACK TO ITS OWN MUSIC");
    if (! isThere && ! n.asking)
        return is(At::None, Tone::Nothing, "FM-1 NOT PLUGGED IN", "Plug it in over USB, with LOAF BREAKER on it. A backup file of one can be opened without it.", Act::OpenBackup, "OPEN A BACKUP");
    if (lookWhy == Why::Taken)
        return is(At::Held, Tone::Look, "USED BY ANOTHER PROGRAM", "The FM-1 is plugged in and another program has it, your DAW perhaps: switch its input and its output off in the DAW's MIDI settings.",
                  Act::TryAgain, "TRY AGAIN");
    if (lookWhy == Why::OtherWindow)
        return is(At::Held, Tone::Look, "USED BY ANOTHER LOAF BREAKER", "Another LOAF BREAKER of this project has the FM-1: an exchange, LIVE or CONTROLLER.", Act::TryAgain, "TRY AGAIN");
    if (lookWhy == Why::NotOurs) return is(At::Other, Tone::Wrong, "NO LOAF BREAKER ON IT", "This FM-1 has another firmware: LOAF BREAKER is installed from its site.", Act::Install, "HOW TO INSTALL");
    if (lookWhy == Why::Deaf && looked)
        return is(At::Other, Tone::Wrong, "IT DOESN'T ANSWER", "The FM-1 is plugged in and says nothing. Is LOAF BREAKER on it, and its music on its screen?", Act::TryAgain, "TRY AGAIN");
    if (lookWhy == Why::TooOld)
        return is(At::Old, Tone::Wrong, w.version.isEmpty() ? juce::String("ITS LOAF BREAKER IS TOO OLD") : "LOAF BREAKER " + w.version + ": TOO OLD",
                  "This plugin can't read it. Its kicks and patterns stay when it is updated from the site.", Act::Update, "UPDATE IT");
    if (proc.controller())
        return is(At::There, Tone::Busy, "CONTROLLER", "Waiting for the FM-1 to answer.", Act::GiveBack, "CONTROLLER OFF");
    content(n);
    return n;
}

// the FM-1 is there and answers (or did): what it holds beside what is here
void Fm1State::content(Now& n)
{
    const auto& w = proc.link.who();
    const juce::ScopedLock sl(c);
    const auto& f = found;
    auto is = [&](At a, Tone t, const juce::String& word, const juce::String& line, Act act, const char* label) { n.at = a, n.tone = t, n.word = word, n.line = line, n.act = act, n.label = label; };
    const juce::String name = "FM-1" + (w.version.isEmpty() ? juce::String() : " " + w.version) + (w.edition == 2 ? " CUSTOM" : "");
    const juce::String plays = w.playing == 1 ? " It was playing when last asked." : "";
    if (! f.told) {
        is(At::There, n.asking && ! looked ? Tone::Busy : Tone::Look, name, n.asking && ! looked ? juce::String("Asking which FM-1 it is...")
           : "Plugged in" + juce::String(w.playing == 1 ? ", playing" : w.playing == 0 ? ", stopped" : "") + ". This project hasn't been compared with it.", Act::Compare, "COMPARE");
        return;
    }
    lb_diff_t here = f.here, there = f.read ? f.there : lb_diff_t {};
    if (f.read) {                                            // (the same thing done on both sides is no difference)
        here.kick &= f.apart.kick, here.pat[0] &= f.apart.pat[0], here.pat[1] &= f.apart.pat[1], here.rest &= f.apart.rest;
        there.kick &= f.apart.kick, there.pat[0] &= f.apart.pat[0], there.pat[1] &= f.apart.pat[1], there.rest &= f.apart.rest;
    }
    if (! f.memory) {                                        // (read, never exchanged with: whose change it is, nobody knows)
        n.here = items(f.apart, f.names);
        is(At::Both, Tone::Look, juce::String(count(f.apart)) + " NOT THE SAME", "Not the same here and on the FM-1: " + called(n.here) + "." + plays, Act::Compare, "COMPARE");
        return;
    }
    n.here = items(here, f.names), n.there = items(there, f.names2);
    const bool hint = w.unsaved > 0;                         // (something not saved on it: turned since it was read, nobody knows what)
    const juce::String since = " since " + date(f.when);
    const int nh = (int) n.here.size(), nt = (int) n.there.size();
    if (nh && (nt || hint))
        is(At::Both, Tone::Look, nt ? juce::String(nh) + " HERE, " + juce::String(nt) + " THERE" : juce::String(nh) + " HERE, IT MOVED TOO",
           "Changed here" + since + ": " + called(n.here) + ". On the FM-1: " + (nt ? called(n.there) + "." : juce::String("something it hasn't saved, not known before it is read.")) + plays, Act::Compare, "COMPARE");
    else if (nh)
        is(At::Here, Tone::Look, juce::String(nh) + " CHANGED HERE", "Changed here" + since + ": " + called(n.here) + "." + plays, Act::SendThese, nh == 1 ? "SEND IT" : "SEND THESE");
    else if (nt)
        is(At::Moved, Tone::Look, juce::String(nt) + " CHANGED ON THE FM-1", "Changed on the FM-1" + since + ": " + called(n.there) + "." + plays, Act::Get, nt == 1 ? "GET IT" : "GET THESE");
    else if (hint)
        is(At::Moved, Tone::Look, "CHANGED ON THE FM-1", "Something was changed on it and not saved: what, is known once it is read." + plays, Act::Compare, "COMPARE");
    else if (done)
        is(At::Done, Tone::Fine, "SENT AND CHECKED", "The FM-1 has restarted with it and was read back. What it had before is kept.", Act::PutBack, "PUT BACK WHAT IT HAD");
    else
        is(At::Same, Tone::Fine, "SAME AS HERE", f.read ? "The FM-1 has all this project has." + plays
           : "The FM-1 had all this project has on " + date(f.when) + ". What was done on it since is known once it is read." + plays, f.read ? Act::Nothing : Act::Compare, f.read ? "" : "READ IT");
}

Fm1State::Act Fm1State::act()
{
    const juce::ScopeGuard after { [this] { tell(); } };
    const auto a = shown.act;
    const auto was = shown.at;
    auto& desk = proc.desk;
    if (was == At::Failed) bad = deskBad = false;
    done = false;
    switch (a) {
        case Act::TryAgain: ask(); return Act::Nothing;
        case Act::Cancel: desk.cancel(); return Act::Nothing;
        case Act::GiveBack: proc.setController(false); break;
        case Act::LiveOff: proc.fm1Live->off(); return Act::Nothing;
        case Act::Again: desk.again(false); return Act::Nothing;
        case Act::StopAndSend: desk.again(true); return Act::Nothing;
        case Act::Compare: {
            bool has;
            { const juce::ScopedLock sl(c); has = last != nullptr; }
            if (has && was != At::Failed) return a;          // (read already: the two sides are the window's to show)
            desk.read();
            return Act::Nothing;
        }
        default: return a;
    }
    return Act::Nothing;
}

// ------------------------------------------------------------------------------------- what the last exchange left ---
void Fm1State::read(const Image& i, bool sameOne)
{
    const auto& w = proc.link.who();
    const juce::ScopedLock sl(c);
    last = i;
    push({ Job::See, i, w.edition, w.version, {}, sameOne });
}
void Fm1State::exchanged(const std::vector<Item>& v, bool whole)
{
    const auto& w = proc.link.who();
    const juce::ScopedLock sl(c);
    if (last != nullptr) push({ Job::Exchanged, last, w.edition, w.version, v, whole });
}
void Fm1State::push(Job j)
{
    if (j.kind == Job::Compare && ! jobs.empty() && jobs.back().kind == Job::Compare) return;
    working++;
    jobs.push_back(std::move(j));
    if (! isThreadRunning()) startThread(juce::Thread::Priority::low);
    more.signal();
}

void Fm1State::run()
{
    while (! threadShouldExit()) {
        Job j;
        bool is = false;
        {
            const juce::ScopedLock sl(c);
            if (! jobs.empty()) { j = std::move(jobs.front()); jobs.erase(jobs.begin()); is = true; }
        }
        if (! is) { more.wait(-1); continue; }
        if (j.kind == Job::See) see(j);
        if (j.kind == Job::Exchanged) change(j);
        if (j.kind == Job::Hear) {
            const bool kick = juce::String::fromUTF8(static_cast<const char*>(j.img->getData()), 4) == "LBK1";
            std::vector<float> lr(kick ? 0 : 2 * 44100 * 12);    // (a pattern once through: 12 s at the most)
            uint32_t n = 0;
            if (kick) proc.kickHear(*j.img);
            else proc.silent(false, [&](Core& s) { if (j.img->getSize() == s.patSize()) n = s.patRender(static_cast<const uint8_t*>(j.img->getData()), lr.data(), (uint32_t) lr.size() / 2); });
            lr.resize(2 * n);
            if (n) proc.hearOver(std::move(lr));
        }
        bool over;
        { const juce::ScopedLock sl(c); over = jobs.empty(); }
        if (over && ! threadShouldExit()) compare();         // (always once what waited is done)
        working--;
        auto a = alive;
        juce::MessageManager::callAsync([a, this] { if (*a) { tell(); whenStill({}); } });
    }
}

bool Fm1State::caughtUp() const
{
    LoafBreakerProcessor::HistView h;
    auto s = histSeen;
    return still() && (proc.windowsOpen() <= 0 || ! isThere || (moved <= 0.0 && ! proc.histIfNew(s, h)));   // (no window, no FM-1: nobody looks, nothing to catch up)
}

void Fm1State::whenStill(std::function<void()> f, bool again)
{
    if (again) { const juce::ScopedLock sl(c); push({ Job::Compare }); moved = 0.0; }
    if (f) waiting.push_back(std::move(f));
    if (! still() || waiting.empty()) return;
    const auto w = std::move(waiting);
    waiting.clear();
    tell();
    for (auto& g : w) g();
}

Fm1State::Image Fm1State::lastExchange(juce::String& when) const
{
    int k;
    {
        const juce::ScopedLock sl(c);
        if ((k = cur) < 0) return {};
        when = date(mem[(size_t) k].when);
    }
    auto b = base(k);
    return b.isEmpty() ? Image() : std::make_shared<const juce::MemoryBlock>(std::move(b));
}

void Fm1State::hear(const juce::MemoryBlock& block)
{
    if (block.getSize() < 8) return;
    const juce::ScopedLock sl(c);
    push({ Job::Hear, std::make_shared<const juce::MemoryBlock>(block) });
}

Fm1State::Image Fm1State::known(juce::String& asOf) const
{
    int k = -1;
    {
        const juce::ScopedLock sl(c);
        asOf = {};
        if (last != nullptr) return last;
        if (cur < 0) return {};
        k = cur;                         // (29 Dec 2026: the ear asks from its own thread)
        asOf = date(mem[(size_t) k].when);
    }
    auto b = base(k);
    return b.isEmpty() ? Image() : std::make_shared<const juce::MemoryBlock>(std::move(b));
}

juce::MemoryBlock Fm1State::base(int k) const
{
    juce::MemoryBlock z;
    { const juce::ScopedLock sl(c); if (k >= 0 && k < (int) mem.size()) z = mem[(size_t) k].z; }
    return z.isEmpty() ? z : unpacked(z);
}

// two FM-1s, one name on the cable: the edition, then what is in it. Kicks are what a player makes one by one: more than half of the twenty others than the
// ones left there, it is another machine
int Fm1State::nearest(const juce::MemoryBlock& img, int edition)
{
    std::vector<Memory> v;
    { const juce::ScopedLock sl(c); v = mem; }
    int k = -1, least = 0;
    for (int i = 0; i < (int) v.size(); ++i) {
        lb_diff_t d {};
        const auto& m = v[(size_t) i];
        if ((edition && m.edition && m.edition != edition) || ! proc.fm1Diff(unpacked(m.z), img, d)) continue;
        if (juce::countNumberOfBits(d.kick) > 10) continue;
        if (k < 0 || count(d) < least) k = i, least = count(d);
    }
    return k;
}

void Fm1State::see(const Job& j)
{
    uint32_t l;
    { const juce::ScopedLock sl(c); l = loads; }
    int k;
    { const juce::ScopedLock sl(c); k = j.whole ? cur : -1; }
    if (! j.whole) k = nearest(*j.img, j.edition);           // (sent to a moment ago: it has another's things in it now, and is still itself)
    juce::MemoryBlock mine, z;
    juce::String rep;
    lb_diff_t d {};
    if (k < 0 && proc.exportFm1(mine, rep, j.img.get()) && proc.fm1Diff(mine, *j.img, d) && ! any(d)) z = packed(*j.img);   // (never met, and the same: that is an exchange)
    const juce::ScopedLock sl(c);
    if (l != loads) return;                                  // (another project meanwhile)
    cur = k;
    if (k >= 0) { if (j.version.isNotEmpty()) mem[(size_t) k].version = j.version; if (j.edition) mem[(size_t) k].edition = j.edition; }
    else if (! z.isEmpty()) { mem.push_back({ j.edition, j.version, juce::Time::currentTimeMillis(), z }); cur = (int) mem.size() - 1; }
}

// the items just made the same on both sides, into the memory of that FM-1; what else moved there since is still to be said
void Fm1State::change(const Job& j)
{
    uint32_t l;
    int k;
    { const juce::ScopedLock sl(c); l = loads, k = cur; }
    juce::MemoryBlock to = *j.img;
    if (k >= 0 && ! j.whole) {
        std::vector<juce::MemoryBlock> kicks, pats;
        std::vector<uint8_t> ki, pi;
        for (auto& i : j.items) {
            if (i.kind == 0) kicks.push_back(proc.kickRead(j.img.get(), i.i)), ki.push_back((uint8_t) i.i);
            if (i.kind == 1) pats.push_back(proc.patRead(j.img.get(), i.i)), pi.push_back((uint8_t) i.i);
        }
        juce::MemoryBlock b = base(k);
        uint32_t rest = 0;
        for (auto& i : j.items) if (i.kind == 3) rest |= 1u << i.i;
        if ((! rest || proc.mixFm1(b, *j.img, rest)) && (kicks.empty() || proc.putKicksFm1(b, kicks, ki)) && (pats.empty() || proc.putPatsFm1(b, pats, pi))) to = b;
    }
    const auto z = packed(to);
    const juce::ScopedLock sl(c);
    if (l != loads) return;
    const Memory m { j.edition, j.version, juce::Time::currentTimeMillis(), z };
    if (cur >= 0) mem.erase(mem.begin() + cur);
    if ((int) mem.size() >= MACHINES) mem.erase(mem.begin());
    mem.push_back(m);                                        // (the last one met last)
    cur = (int) mem.size() - 1;
}

void Fm1State::compare()
{
    uint32_t l;
    int k;
    Image img;
    Found f;
    { const juce::ScopedLock sl(c); l = loads, k = cur, img = last; if (k >= 0) f.when = mem[(size_t) k].when; }
    const auto b = base(k);
    juce::MemoryBlock mine;
    juce::String rep;
    f.memory = b.getSize() > 0, f.read = img != nullptr;
    if (f.memory || f.read) {
        const auto& on_ = f.read ? *img : b;
        f.told = proc.exportFm1(mine, rep, &on_) && proc.listFm1(&mine, f.names);   // (each a few ms on the silent core, the window's own work in between)
        if (f.told && f.memory) f.told = proc.fm1Diff(mine, b, f.here);
        if (f.told && f.read) f.told = proc.listFm1(img.get(), f.names2) && proc.fm1Diff(mine, *img, f.apart) && (! f.memory || proc.fm1Diff(*img, b, f.there));
    }
    const juce::ScopedLock sl(c);
    if (l == loads && k == cur && img == last) found = f;
}

// ------------------------------------------------------------------------------------------------- in the project ---
juce::MemoryBlock Fm1State::save()
{
    const juce::ScopedLock sl(c);
    juce::MemoryBlock b;
    if (mem.empty()) return b;
    juce::MemoryOutputStream o(b, false);
    o.writeInt(1);
    o.writeInt((int) mem.size());
    for (auto& m : mem) {
        o.writeInt(m.edition);
        o.writeString(m.version);
        o.writeInt64(m.when);
        o.writeInt((int) m.z.getSize());
        o.write(m.z.getData(), m.z.getSize());
    }
    o.flush();
    return b;
}
void Fm1State::load(const juce::MemoryBlock& b)
{
    std::vector<Memory> v;
    juce::MemoryInputStream in(b, false);
    if (in.readInt() >= 1)
        for (int n = juce::jlimit(0, MACHINES, in.readInt()); n > 0 && ! in.isExhausted(); --n) {
            Memory m;
            m.edition = in.readInt();
            m.version = in.readString();
            m.when = in.readInt64();
            const int z = in.readInt();
            if (z <= 0 || z > in.getNumBytesRemaining()) break;
            in.readIntoMemoryBlock(m.z, z);
            v.push_back(std::move(m));
        }
    const juce::ScopedLock sl(c);
    ++loads;
    mem = std::move(v);
    cur = (int) mem.size() - 1;                              // (the last one met, until the one plugged in says which it is)
    found = {};
    if (last != nullptr) push({ Job::See, last });
    histSeen = 0;                                            // (compared once the project is in place: the timer)
}
