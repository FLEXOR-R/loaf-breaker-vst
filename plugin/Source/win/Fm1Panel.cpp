// Fm1Panel.h says what this is
#include "Fm1Parts.h"
#include "Ask.h"
#include "../Library.h"

namespace win
{
using At = Fm1State::At;
using Act = Fm1State::Act;
static constexpr int KEY(int kind, int i) { return kind * 100 + i; }

juce::String longName(int kind, int i) { return kind == 0 ? "KICK " + juce::String(i + 1) : kind == 1 ? "P" + juce::String(i + 1) : Desk::piece(i); }
juce::String shortName(int kind, int i)
{
    static const char* const N[LB_PIECES] = { "SETTINGS", "MIX", "DRUMS", "BREAK", "BRK SEQ", "CHAINS", "DROPS", "KEYS" };
    return kind == 3 ? juce::String(i >= 0 && i < LB_PIECES ? N[i] : "") : longName(kind, i);
}
void patDrawn(juce::Graphics& g, juce::Rectangle<float> r, const uint8_t* q, bool lit)
{
    // (four bars, two pixels a step and three between bars when there is room; else its first bar, or two)
    const int bars = r.getWidth() >= 137.0f ? 4 : r.getWidth() >= 67.0f ? 2 : 1;
    const float h = std::floor((r.getHeight() - 1.0f) * 0.5f);
    for (int k = 0; k < bars * 16; ++k) {
        const float x = r.getX() + (float) (k * 2 + k / 16 * 3);
        const auto none = mix(col(Role::card), col(Role::ink), k % 4 ? 0.06f : 0.17f);
        for (int v = 0; v < 2; ++v) {
            const bool on = (q[4 + v * 8 + k / 8] >> (k & 7) & 1) != 0;
            g.setColour(on ? mix(col(Role::card), col(v == 0 ? Role::kick : Role::snare), lit ? 1.0f : 0.55f) : none);
            g.fillRect(x, r.getY() + (float) v * (h + 1.0f), 2.0f, h);
        }
    }
}
void Bar::draw(juce::Graphics& g, juce::Rectangle<int> r, float y, int tall)
{
    if (tall <= r.getHeight()) return;
    const float h = juce::jmax(12.0f, (float) (r.getHeight() * r.getHeight()) / (float) tall);
    g.setColour(col(Role::faint));
    g.fillRect((float) r.getRight() - 3.0f, (float) r.getY() + y / (float) (tall - r.getHeight()) * ((float) r.getHeight() - h), 2.0f, h);
}

// two kicks, knob by knob, in the silent core: the names and the values of what isn't the same
juce::String Fm1Panel::differs(LoafBreakerProcessor& proc, const juce::MemoryBlock& a, const juce::MemoryBlock& b, int most)
{
    if (a.isEmpty() || b.isEmpty()) return {};
    juce::StringArray v;
    int more = 0;
    proc.silent(false, [&](Core& k) {
        auto m = std::make_unique<lb_model_t>();
        k.model(m.get());
        const int in = juce::jlimit(0, 19, m->kslot - 1);
        const auto size = (size_t) k.kickSize();
        if (a.getSize() != size || b.getSize() != size) return;
        std::vector<lb_xpart_t> parts(160);
        parts.resize((size_t) juce::jmax(0, k.xParts(0, parts.data(), (int) parts.size())));
        std::vector<lb_xaddr_t> ad;
        std::vector<juce::String> of;
        for (auto& q : parts) {
            const juce::String part(q.part);
            if (part == "MAKE") continue;                    // (it draws: what it made is in the others)
            if (q.ad.a >= 89 && q.ad.a <= 92 && q.ad.a != 91) for (int n = 1; n <= 4; ++n) { auto z = q.ad; z.c = (uint8_t) n; ad.push_back(z), of.push_back(part); }   // (an EQ: each band its address)
            else ad.push_back(q.ad), of.push_back(part);
        }
        juce::HeapBlock<uint8_t> was(size);
        k.kickRead(nullptr, 0, in, was);
        std::vector<lb_xknob_t> x(ad.size() * 4), y(ad.size() * 4);
        k.kickPut(in, static_cast<const uint8_t*>(a.getData()));
        k.xRead(ad.data(), (int) ad.size(), x.data());
        k.kickPut(in, static_cast<const uint8_t*>(b.getData()));
        k.xRead(ad.data(), (int) ad.size(), y.data());
        k.kickPut(in, was);                                  // (as it was: the next one asked finds the kick in hand)
        juce::StringArray had;
        for (size_t i = 0; i < x.size(); ++i) {
            const juce::String n(x[i].name), p(x[i].val), q(y[i].val);
            if (n.isEmpty() || p == q || n != juce::String(y[i].name)) continue;
            const auto who = of[i / 4] == n ? n : of[i / 4] + ": " + n;
            if (had.contains(who)) continue;                 // (one setting, two pages)
            had.add(who);
            if (v.size() < most) v.add(who + " " + (p.trim().isEmpty() ? juce::String("OFF") : p) + " HERE, " + (q.trim().isEmpty() ? juce::String("OFF") : q) + " ON THE FM-1"); else ++more;
        }
    });
    return v.joinIntoString("; ") + (more > 0 ? "; AND " + juce::String(more) + " MORE" : juce::String());
}

// ================ the page ================
Fm1Panel::Fm1Panel(Ctx& cc) : c(cc), board(cc, *this, LoafBreakerProcessor::PcHist)
{
    setName("fm1 page");
    pages = &board.add<Tabs>(juce::StringArray { "EXCHANGE", "THE MACHINE" }, [this](int i) { show((Page) i); });
    pages->help = { "THE FM-1'S TWO PAGES", "EXCHANGE: what differs, sent or got. THE MACHINE: playing with it, its screen, its settings, all of it both ways.", {}, {}, {} };
    bHear = &board.add<Button>(Icon::play, "HEAR IT AS THE FM-1 WILL", [this] {
        auto& e = *c.proc.fm1Ear;
        if (e.isOn()) { e.off(); return; }
        const auto& l = lists();
        if (l.ok && l.out != nullptr) e.on(l.out, l.changed); else e.on();
    });
    bHear->words = juce::StringArray { "HEAR IT AS THE FM-1 WILL", "HEAR IT AS IT WILL BE", "AS ON THE FM-1" };
    bRead = &board.add<Button>("READ AGAIN", [this] { if (bak != nullptr) { closeBackup(); return; } sure = false; c.proc.desk.read(); });
    bRead->setName("READ AGAIN");                             // (its words change: READ IT before the first reading)
    table = std::make_unique<Table>(c, *this);
    its = std::make_unique<Its>(c, *this);
    stage = std::make_unique<Stage>(c, *this);
    copies = std::make_unique<Copies>(c, *this);
    mine = std::make_unique<Mine>(c, *this);
    for (juce::Component* k : std::initializer_list<juce::Component*> { table.get(), its.get(), stage.get(), copies.get() }) addAndMakeVisible(*k);
    addChildComponent(*mine);
    board.told = [this](const XModel::Moved& m) { if (m.has(LoafBreakerProcessor::PcHist)) fresh(); };
    auto& pr = c.proc;
    for (juce::ChangeBroadcaster* b : std::initializer_list<juce::ChangeBroadcaster*> { pr.fm1State.get(), &pr.desk, pr.fm1Live.get(), pr.fm1Ear.get() }) b->addChangeListener(this);
    tell();
}
Fm1Panel::~Fm1Panel()
{
    auto& pr = c.proc;
    for (juce::ChangeBroadcaster* b : std::initializer_list<juce::ChangeBroadcaster*> { pr.fm1State.get(), &pr.desk, pr.fm1Live.get(), pr.fm1Ear.get() }) b->removeChangeListener(this);
}
void Fm1Panel::show(Page q)
{
    if (at == q) return;
    at = q;
    pages->show((int) q);
    resized();
    repaint();
    if (inSight) fresh();
    tell();
}
void Fm1Panel::looked()
{
    const bool s = isShowing();
    if (s == inSight) return;
    inSight = s;
    if (s) { dirty = true; copies->tell(); fresh(); }
    if (onMoved) onMoved();
}
void Fm1Panel::changeListenerCallback(juce::ChangeBroadcaster* b)
{
    auto& pr = c.proc;
    if (b == &pr.desk && going && ! pr.desk.busy()) {
        going = false;
        if (! pr.desk.failed) {                              // (done: nothing of it is left to do; what was left is left)
            said.clear(), moves.clear(), whole = nullptr;
            if (its->tab() == 2) its->show(0);
            for (auto& r : both.rows) if (r.apart && r.side == Desk::Leave) said[KEY(r.kind, r.i)] = Desk::Leave;
        }
        copies->tell();
    }
    if (b == pr.fm1State.get() || b == &pr.desk) { dirty = true; if (! pr.desk.busy()) fresh(); }
    tell();
}
// what is here moved, or what is known of the FM-1: compared again once the hand rests; one at a time, none out of sight
void Fm1Panel::fresh()
{
    dirty = true;
    if (! inSight || waiting || c.proc.desk.busy()) return;
    waiting = true, dirty = false;
    c.proc.fm1State->whenStill([me = juce::Component::SafePointer<Fm1Panel>(this)] {
        if (me == nullptr) return;
        me->waiting = false;
        if (me->c.proc.desk.busy()) { me->dirty = true; return; }
        if (me->bak != nullptr) { me->compared(me->c.proc.desk.beside(me->bak)); if (me != nullptr && std::exchange(me->dirty, false)) me->fresh(); return; }
        juce::String asOf;
        if (me->c.proc.fm1State->known(asOf) == nullptr) me->compared({});   // (nothing known of it: never read by itself)
        else me->c.proc.desk.sides(false, [me](const Desk::Sides& s) { if (me != nullptr) me->compared(s); });
        if (me != nullptr && std::exchange(me->dirty, false)) me->fresh();
    }, true);
}
void Fm1Panel::compared(const Desk::Sides& s)
{
    const bool other = s.there != both.there;
    if (const auto n = c.proc.fm1State->project(); n != project) project = n, said.clear(), moves.clear(), whole = nullptr;   // (another project opened in this plugin: 29 Dec 2026)
    both = s;
    if (bak != nullptr) for (auto& r : both.rows) r.hereMoved = r.thereMoved = false, r.side = Desk::Leave;   // (which is the newer means nothing here)
    ++serial;
    if (other) {
        copies->tell();                                      // (another reading: it is kept; what was to be taken from the one before is taken from this one)
        for (auto& m : moves) if (m.src == Desk::FM1) m.img = both.there;
        if (both.rows.empty()) moves.clear(), whole = nullptr;
    }
    bool some = false;                                       // (something to send: what is newer there isn't touched unless the player says; else it is offered)
    for (auto& r : both.rows) some = some || (r.apart && r.side == Desk::ToFm1);
    for (auto& r : both.rows) {
        const int k = KEY(r.kind, r.i);
        if (! r.apart) said.erase(k);
        else if (const auto i = said.find(k); i != said.end()) r.side = i->second;
        else if (some && r.side == Desk::ToHere) r.side = Desk::Leave;
    }
    if (both.there != nullptr) {
        auto when = both.asOf;
        if (when.isEmpty()) { if (other || readAt.isEmpty()) readAt = "READ AT " + juce::Time::getCurrentTime().formatted("%H:%M"); }
        else readAt = "AS OF " + when.toUpperCase();
    } else readAt = {};
    again();
}
std::vector<Desk::Change> Fm1Panel::picks() const
{
    std::vector<Desk::Change> v;
    for (auto& r : both.rows)
        if (r.apart && r.side != Desk::Leave) {
            const bool to = r.side == Desk::ToFm1;
            v.push_back({ r.kind, to ? Desk::VST : Desk::FM1, r.i, to ? Desk::FM1 : Desk::VST, r.i, {}, r.name, r.there, to ? Desk::Image() : both.there });
        }
    for (auto& m : moves) v.push_back(m);
    return v;
}
void Fm1Panel::again()
{
    shown.clear();
    for (size_t i = 0; i < both.rows.size(); ++i) if (both.rows[i].apart) shown.push_back({ false, (int) i });
    // the changed here first, then there, then the others; each in its order
    auto rank = [this](const Line& l) { const auto& r = both.rows[(size_t) l.at]; return r.hereMoved && ! r.thereMoved ? 0 : r.thereMoved && ! r.hereMoved ? 1 : 2; };
    std::stable_sort(shown.begin(), shown.end(), [&](const Line& a, const Line& b) { return rank(a) < rank(b); });
    for (size_t i = 0; i < moves.size(); ++i) shown.insert(shown.begin() + (long) i, { true, (int) i });
    const auto v = picks();
    now = {};
    if (! v.empty() && both.there != nullptr) now = c.proc.desk.lists(v, both.there), now.asOf = both.asOf;
    if (auto& e = *c.proc.fm1Ear; e.isOn() && e.now().stale && lists().ok && lists().out != nullptr) e.on(lists().out, lists().changed);
    table->tell();
    its->tell();
    tell();
}
void Fm1Panel::tell()
{
    const auto& n = c.proc.fm1State->now();
    const auto& e = *c.proc.fm1Ear;
    bHear->on(e.isOn());
    bHear->sign = e.isOn() ? Icon::stop : Icon::play;
    const bool can = (both.there != nullptr && bak == nullptr) || e.isOn();
    bHear->nothing(can ? juce::String() : juce::String(bak != nullptr ? "A BACKUP IS OPEN: CLOSE IT FIRST" : "THE FM-1 HAS TO BE READ ONCE FIRST"));
    juce::StringArray other = e.now().replaced;
    bHear->help = { "HEAR IT AS THE FM-1 WILL", e.isOn() ? e.now().text + (other.isEmpty() ? juce::String() : " " + other[0] + ".")
                    : juce::String("What would be on it, played here, from the loop's end: with its own breaks alone. A click again: this window's own sound."), {}, {}, {} };
    bHear->tell();
    const bool busy = c.proc.desk.busy();
    const bool absent = n.at == At::None || n.at == At::Held || n.at == At::Other || n.at == At::Old;
    const bool of = bak != nullptr;
    bRead->words = of ? juce::StringArray { "CLOSE THE BACKUP", "CLOSE IT" } : n.at == At::There ? juce::StringArray { "READ IT" } : juce::StringArray { "READ AGAIN" };
    bRead->help = of ? Help { "CLOSE THE BACKUP", "The FM-1 itself again, beside this project.", {}, {}, {} } : Help { "READ AGAIN", "What the FM-1 has now, over USB: ten seconds, and nothing changes on it. A copy of it is kept, dated.", {}, {}, {} };
    bRead->nothing(busy ? "WAIT FOR THE END OF IT" : of ? juce::String() : absent ? n.word : n.at == At::Live ? "LIVE IS ON: OFF FIRST" : n.at == At::Controller ? "IT PLAYS THIS WINDOW: STOP THAT FIRST" : juce::String());
    stage->tell();
    mine->tell();
    repaint(head);
    if (onMoved) onMoved();
}
int Fm1Panel::toSend() const
{
    int n = 0;
    for (auto& r : both.rows) n += r.apart && r.side == Desk::ToFm1;
    for (auto& m : moves) n += m.dst == Desk::FM1;
    return n;
}
int Fm1Panel::toGet() const
{
    int n = 0;
    for (auto& r : both.rows) n += r.apart && r.side == Desk::ToHere;
    for (auto& m : moves) n += m.dst == Desk::VST;
    return n;
}
void Fm1Panel::side(int kind, int i, Desk::Side s)
{
    for (auto& r : both.rows)
        if (r.kind == kind && r.i == i && r.apart) {
            r.side = s, said[KEY(kind, i)] = s;
            if (s != Desk::Leave) moves.erase(std::remove_if(moves.begin(), moves.end(), [&](auto& m) { return m.kind == kind && m.to == i && (m.dst == Desk::FM1) == (s == Desk::ToFm1); }), moves.end());
        }
    whole = nullptr;
    again();
}
void Fm1Panel::move(int kind, bool send, int from, int to)
{
    if (both.there == nullptr || (bak != nullptr && send)) return;
    if (from == to) { side(kind, from, send ? Desk::ToFm1 : Desk::ToHere); return; }
    lb_list_t a {}, b {};
    c.proc.listFm1(send ? nullptr : both.there.get(), a);
    c.proc.listFm1(send ? both.there.get() : nullptr, b);
    Desk::Change m { kind, send ? Desk::VST : Desk::FM1, from, send ? Desk::FM1 : Desk::VST, to, {}, Desk::name(a, kind, from), Desk::name(b, kind, to), send ? Desk::Image() : both.there };
    moves.erase(std::remove_if(moves.begin(), moves.end(), [&](auto& q) { return q.kind == kind && q.dst == m.dst && q.to == to; }), moves.end());
    moves.push_back(m);
    for (auto& r : both.rows)                                // (two things don't go to one place)
        if (r.kind == kind && r.i == to && r.apart && r.side == (send ? Desk::ToFm1 : Desk::ToHere)) r.side = Desk::Leave, said[KEY(kind, to)] = Desk::Leave;
    whole = nullptr;
    again();
}
void Fm1Panel::prepare(const Desk::Ask& a)
{
    show(Exchange);
    const auto name = a.way == Desk::Way::SendFile && a.file.isAChildOf(Desk::backups()) ? "What it had on the " + Desk::when(a.file).replace("   ", ", ") + " goes back on it" : juce::String();
    c.proc.desk.prepare(a, [me = juce::Component::SafePointer<Fm1Panel>(this), name](const Desk::Lists& l) {
        if (me == nullptr) return;
        if (! l.ok) { me->c.go.say(l.what, Tone::Said); me->fresh(); return; }
        me->whole = std::make_shared<Desk::Lists>(l);
        me->wholeSays = name;
        me->its->show(2);
        me->fresh();
        me->tell();
    });
}
bool Fm1Panel::inside(const juce::File& f)
{
    auto b = std::make_shared<juce::MemoryBlock>();
    lb_list_t l {};
    if (! f.loadFileAsData(*b) || ! c.proc.listFm1(b.get(), l)) { c.go.say(f.getFileName() + " isn't an FM-1's backup.", Tone::Bad); return false; }
    bak = b, bakName = f.isAChildOf(Desk::backups()) ? Desk::when(f).replace("   ", ", ") : f.getFileNameWithoutExtension();
    said.clear(), moves.clear(), whole = nullptr;
    show(Exchange);
    its->show(0);
    fresh();
    tell();
    repaint();
    return true;
}
void Fm1Panel::shelve(int kind, int i, const juce::String& name)
{
    if (both.there == nullptr) return;
    LibSound s;
    s.kind = kind == 0 ? LibSound::Kick : LibSound::Pattern, s.name = name;
    s.block = kind == 0 ? c.proc.kickRead(both.there.get(), i) : c.proc.patRead(both.there.get(), i);
    c.proc.library->keep(s, {}, [me = juce::Component::SafePointer<Fm1Panel>(this)](bool ok, juce::String t) { if (me != nullptr) me->c.go.say(t, ok ? Tone::Good : Tone::Bad); });
}
void Fm1Panel::closeBackup()
{
    bak = nullptr, bakName = {};
    said.clear(), moves.clear(), whole = nullptr;
    both = {};                                               // (not what the FM-1 has: nothing is known until it is compared again)
    again();
    fresh();
    repaint();
}
void Fm1Panel::letGo() { whole = nullptr; if (its->tab() == 2) its->show(0); again(); }
void Fm1Panel::go()
{
    auto& desk = c.proc.desk;
    if (desk.busy() || ! lists().ok) return;
    if (whole != nullptr) { going = true; const auto l = *whole; desk.go(l, l.playing); tell(); return; }
    // (what was turned this very instant goes too: compared once more, then sent if it is still what is written here)
    const auto was = now.goes;
    const auto n = picks().size();
    waiting = true;
    c.proc.fm1State->whenStill([me = juce::Component::SafePointer<Fm1Panel>(this), was, n] {
        if (me == nullptr) return;
        me->waiting = false;
        const auto then = [me, was, n](const Desk::Sides& s) {
            if (me == nullptr) return;
            me->compared(s);
            if (me->picks().size() != n || me->now.goes != was || ! me->now.ok) { me->c.go.say("Something has just changed: look at what goes, then press again.", Tone::Said); return; }
            me->going = true;
            const auto l = me->now;
            me->c.proc.desk.go(l, l.playing);
            me->tell();
        };
        if (me->bak != nullptr) then(me->c.proc.desk.beside(me->bak)); else me->c.proc.desk.sides(false, then);
    }, true);
}
void Fm1Panel::act()
{
    auto& st = *c.proc.fm1State;
    const auto site = [] { juce::URL(Fm1State::SITE).launchInDefaultBrowser(); };
    const auto was = st.now().act;
    if (was == Act::Again || was == Act::StopAndSend) going = true;
    switch (st.act()) {
        case Act::OpenBackup: openBackup(); break;
        case Act::Install: case Act::Update: site(); break;
        case Act::How: show(Exchange); c.go.say("SEL is the first of its twelve buttons, HOME the first under it: lit on the drawing.", Tone::Said); break;
        case Act::PutBack: prepare({ Desk::Way::PutBack }); break;
        case Act::Compare: case Act::SendThese: case Act::Get: show(Exchange); fresh(); break;
        default: break;
    }
    tell();
}
Fm1Panel::Useful Fm1Panel::useful()
{
    const auto& n = c.proc.fm1State->now();
    const auto& l = lists();
    const bool here = inSight && at == Exchange;
    auto open = [this] { c.go.take({ Hand::Fm1 }); show(Exchange); };
    Useful u;
    auto is = [&](juce::StringArray w, const char* name, const juce::String& say, std::function<void()> f, bool main = false) { u.words = std::move(w), u.name = name, u.sentence = say, u.act = std::move(f), u.main = main; };
    auto state = [this] { act(); };
    const bool sure_ = n.at == At::There || n.at == At::Same || n.at == At::Here || n.at == At::Moved || n.at == At::Both || n.at == At::Done || (bak != nullptr && ! c.proc.desk.busy());
    if (here && sure_ && l.ok) {
        const juce::String s(toSend()), g(toGet()), stop = l.playing ? "STOP IT, " : "";
        const auto then = l.then + (l.playing ? " It is playing: it is stopped first." : "");
        if (whole != nullptr) is({ stop + l.button + " NOW", l.button + " NOW", l.button }, "THE FM-1", l.what + ". " + then, [this] { go(); }, true);
        else if (toSend() > 0 && toGet() > 0) is({ stop + "SEND " + s + ", GET " + g, "SEND " + s + ", GET " + g, "DO IT" }, "SEND AND GET", l.what + ". " + then, [this] { go(); }, true);
        else if (toSend() > 0) is({ stop + "SEND " + s + " NOW", l.playing ? stop + "SEND" : "SEND " + s + " NOW", "SEND " + s }, "SEND", l.what + ". " + then, [this] { go(); }, true);
        else is({ "GET " + g + " NOW", "GET " + g }, "GET", l.what + ". " + then, [this] { go(); }, true);
        return u;
    }
    const auto count = [](size_t k) { return juce::String((int) k); };
    switch (n.act) {
        case Act::SendThese: if (! here) is({ "SEND " + count(n.here.size()), "SEND" }, "SEND", "What goes is shown first, then one press sends it.", open); break;
        case Act::Get: if (! here) is({ "GET " + count(n.there.size()), "GET" }, "GET", "What comes is shown first, then one press takes it.", open); break;
        case Act::Compare:
            if (n.at == At::Failed || n.at == At::There || n.at == At::Same || n.at == At::Moved || both.asOf.isNotEmpty() || (! here && n.at != At::Both))
                is({ n.at == At::There ? "READ IT" : "READ", "READ" }, "READ", "What the FM-1 has, over USB: ten seconds, and nothing changes on it.", [this, open] { open(); act(); });
            else if (! here) is({ "COMPARE", "LOOK" }, "COMPARE", "What differs, side by side.", open);
            break;
        case Act::Cancel: is({ "CANCEL" }, "CANCEL", "Given up: nothing changes on the FM-1.", state); break;
        case Act::How: if (! here) is({ "HOW" }, "HOW", "Where SEL and HOME are on it.", [open, state] { open(); state(); }); break;
        case Act::Again: is({ n.label, "AGAIN" }, "ONCE MORE", "The same thing, once more.", [this, open] { open(); act(); }); break;
        case Act::StopAndSend: is({ "STOP IT, SEND", "STOP IT" }, "STOP IT AND SEND", "The FM-1 plays: it is stopped, then sent to.", [this, open] { open(); act(); }); break;
        case Act::TryAgain: is({ "TRY AGAIN", "AGAIN" }, "TRY AGAIN", n.line, state); break;
        case Act::Install: is({ "HOW" }, "HOW TO INSTALL", "The site of LOAF BREAKER, in your browser.", state); break;
        case Act::Update: is({ "UPDATE" }, "UPDATE IT", "The site of LOAF BREAKER, in your browser.", state); break;
        case Act::GiveBack: is({ "STOP" }, "BACK TO ITS OWN MUSIC", "CONTROLLER off: the FM-1 plays its own again.", state); break;
        case Act::LiveOff: is({ "LIVE OFF", "OFF" }, "LIVE OFF", "The FM-1 is left as it plays: what was turned isn't saved on it unless kept.", state); break;
        default: break;                                      // (none; a backup to open: on its page alone, nothing asked of who has no FM-1)
    }
    return u;
}
juce::String Fm1Panel::ago() const
{
    const auto& n = c.proc.fm1State->now();
    juce::StringArray a;
    if (n.version.isNotEmpty()) a.add(n.version + (n.edition == 2 ? " CUSTOM" : ""));
    if (readAt.isNotEmpty()) a.add(readAt);
    return a.isEmpty() ? (n.at == At::None ? juce::String("NOT PLUGGED IN") : juce::String("NOT READ YET")) : a.joinIntoString(", ");
}
void Fm1Panel::openBackup()
{
    const auto dir = Desk::backups();
    chooser = std::make_unique<juce::FileChooser>("An FM-1 backup", dir.isDirectory() ? dir : juce::File::getSpecialLocation(juce::File::userDocumentsDirectory), "*.bak");
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [me = juce::Component::SafePointer<Fm1Panel>(this)](const juce::FileChooser& fc) {
        const auto f = fc.getResult();
        if (me == nullptr || f == juce::File()) return;
        const auto on = me->c.proc.fm1State->now().at != At::None;
        me->c.go.ask(*me, f.getFileNameWithoutExtension(), on ? "LOOK INSIDE: beside this project, to get one kick or ten. Or all of it, into this project (UNDO brings it back) or onto the FM-1." : "LOOK INSIDE: beside this project, to get one kick or ten. Or all of it into this project: UNDO brings it back.",
                     on ? juce::StringArray { "LOOK INSIDE", "ALL INTO THIS PROJECT", "ALL ONTO THE FM-1", "CANCEL" } : juce::StringArray { "LOOK INSIDE", "ALL INTO THIS PROJECT", "CANCEL" }, [me, f, on](int i) {
            if (me == nullptr) return;
            if (i == 0) me->inside(f);
            else if (i == 1) { me->c.proc.desk.getFile(f); me->c.go.say(me->c.proc.desk.text, me->c.proc.desk.failed ? Tone::Bad : Tone::Good); }
            else if (on && i == 2) me->prepare({ Desk::Way::SendFile, 0, -1, f });
        });
    });
}
void Fm1Panel::saveBackup()
{
    auto img = std::make_shared<juce::MemoryBlock>();
    juce::String rep;
    if (! c.proc.exportFm1(*img, rep, both.there.get())) { c.go.say("This project could not be made into an FM-1's backup.", Tone::Bad); return; }
    const auto gone = Desk::notThere(rep);
    chooser = std::make_unique<juce::FileChooser>("Save an FM-1 backup", juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("LOAF BREAKER.bak"), "*.bak");
    chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
        [me = juce::Component::SafePointer<Fm1Panel>(this), img, gone](const juce::FileChooser& fc) {
            const auto f = ui::savedAs(fc.getResult(), "bak");
            if (me == nullptr || f == juce::File()) return;
            const bool ok = f.replaceWithData(img->getData(), img->getSize());
            me->c.go.say(ok ? "Saved: " + f.getFileName() + (gone.isEmpty() ? juce::String() : ". " + gone[0] + ".") : "It could not be written there.", ok ? Tone::Good : Tone::Bad);
        });
}
int Fm1Panel::screens() const { return mine->shownScreens(); }
juce::Component* Fm1Panel::named(const juce::String& n) const
{
    auto has = [&](juce::Component& in) -> juce::Component* {
        for (auto* k : in.getChildren()) {
            if (auto* b = dynamic_cast<Button*>(k); b != nullptr && (b->getName() == n || (b->isVisible() && b->words.contains(n)))) return b;
            if (auto* t = dynamic_cast<Tabs*>(k); t != nullptr && t->names.contains(n)) return t;
        }
        return nullptr;
    };
    for (juce::Component* k : std::initializer_list<juce::Component*> { const_cast<Fm1Panel*>(this), stage.get(), copies.get(), its.get(), table.get() }) if (auto* q = has(*k)) return q;
    const bool row = n.startsWith("ROW ");
    const auto id = row ? n.substring(4) : n;
    const int kind = id.startsWithChar('K') && id.substring(1).containsOnly("0123456789") ? 0 : id.startsWithChar('P') && id.substring(1).containsOnly("0123456789") ? 1 : 3;
    int i = id.substring(1).getIntValue() - 1;
    if (kind == 3) { for (i = 0; i < LB_PIECES && shortName(3, i) != id; ++i) {} if (i == LB_PIECES) return mine->named(n); }
    if (row) return table->rowOf(kind, i);
    return kind == 3 ? nullptr : its->tile(kind, i);
}
void Fm1Panel::resized()
{
    const int W = getWidth(), H = getHeight(), hh = H >= 430 ? 34 : 28;
    const bool sm = W < 900, big = W >= 1240;
    head = { 0, 0, W, hh };
    int x = W - 6;
    auto put = [&](Button* b, int w) { x -= w; b->setBounds(x, 3, w, hh - 6); x -= 6; };
    put(bRead, 84), put(bHear, sm ? 150 : 180);
    int tw = 0;
    for (auto& s : pages->names) tw += juce::roundToInt(width(s, pages->size, Bold)) + 14;
    pages->setBounds(x - tw, 2, tw, hh - 4);
    const bool ex = at == Exchange;
    const int y = hh, st = juce::jlimit(130, 240, juce::roundToInt((float) H * 0.435f)), top = H - y - st - 4;
    for (juce::Component* k : std::initializer_list<juce::Component*> { table.get(), its.get(), stage.get(), copies.get() }) k->setVisible(ex);
    mine->setVisible(! ex);
    mine->setBounds(0, y, W, H - y);
    const int L = big ? juce::roundToInt((float) W * 0.57f) : sm ? juce::roundToInt((float) W * 0.66f) : juce::roundToInt((float) W * 0.55f);
    table->setBounds(0, y, L, top);
    its->setBounds(L + 4, y, W - L - 4, top);
    const int cw = juce::roundToInt((float) W * (sm ? 0.24f : 0.25f));
    stage->setBounds(0, H - st, W - cw, st);
    copies->setBounds(W - cw, H - st, cw, st);
}
void Fm1Panel::paint(juce::Graphics& g)
{
    painted(*this);
    panel(g, getLocalBounds().toFloat().withHeight((float) stage->getY() - 4.0f));
    if (at == Exchange) {
        panel(g, getLocalBounds().toFloat().withTop((float) stage->getY()));
        rule(g, (float) its->getX() - 3.0f, (float) its->getY() + 2.0f, 2.0f, (float) its->getHeight() - 4.0f);
    } else panel(g, getLocalBounds().toFloat());
    const auto& n = c.proc.fm1State->now();
    const float h = (float) head.getHeight(), room = (float) pages->getX() - 16.0f;
    const auto r = juce::Rectangle<float>(10.0f, 0.0f, room, h);
    const juce::String who = bak != nullptr ? "A BACKUP" : "FM-1";
    text(g, who, r, 20.0f, Bold, bak == nullptr && n.at == At::None ? Role::dim : Role::ink);
    float x = 10.0f + width(who, 20.0f, Bold) + 14.0f;
    const auto t = bak != nullptr ? bakName.toUpperCase() : ago();
    const auto when = fit({ t, t.fromFirstOccurrenceOf(", ", false, false), n.version }, room - x, 17.0f, Bold);
    text(g, when, { x, 0.0f, room - x, h }, 17.0f, Bold, Role::ink);
    x += width(when, 17.0f, Bold) + 14.0f;
    int a = 0, b = 0, o = 0;
    for (auto& q : both.rows) if (q.apart) (q.hereMoved && ! q.thereMoved ? a : q.thereMoved && ! q.hereMoved ? b : o)++;
    juce::StringArray say;
    if (a + b + o > 0) {
        juce::StringArray l, m;
        if (a) l.add(juce::String(a) + " CHANGED HERE"), m.add(juce::String(a) + " HERE");
        if (b) l.add(juce::String(b) + (a ? " ON THE FM-1" : " CHANGED ON THE FM-1")), m.add(juce::String(b) + " THERE");
        if (o) l.add(juce::String(o) + (a + b ? " BOTH" : " NOT THE SAME")), m.add(juce::String(o) + (a + b ? " BOTH" : " DIFFER"));
        say = { l.joinIntoString(", "), m.joinIntoString(", "), "" };
    } else if (both.there != nullptr) say = { "NOTHING DIFFERS", "" };
    if (! say.isEmpty()) text(g, fit(say, room - x, 14.0f), { x, 0.0f, room - x, h }, 14.0f, Semi, Role::mid);
}

// ================ what differs ================
Fm1Panel::Row::Row(Ctx& cc, Fm1Panel& pp) : Touch(cc), p(pp)
{
    setName("fm1 row");
    board = std::make_unique<Board>(c, *this);
    send = &board->add<Button>("SEND", [this] { if (auto* r = row()) p.side(r->kind, r->i, Desk::ToFm1); });
    get = &board->add<Button>("GET", [this] { if (auto* r = row()) p.side(r->kind, r->i, Desk::ToHere); });
    leave = &board->add<Button>("LEAVE", [this] {
        if (auto* r = row()) { p.side(r->kind, r->i, Desk::Leave); return; }
        if (line.moved && line.at < (int) p.moves.size()) { p.moves.erase(p.moves.begin() + line.at); p.again(); }
    });
    for (auto* b : { send, get, leave }) b->size = 13.0f;
    send->help = { "SEND", "This one, from here to the FM-1, when the button above is pressed.", {}, {}, {} };
    get->help = { "GET", "This one, from the FM-1 into this project, when the button above is pressed. UNDO brings back what is here.", {}, {}, {} };
    leave->help = { "LEAVE", "Not touched, on either side.", {}, {}, {} };
    here = std::make_unique<Thumb>(c), there = std::make_unique<Thumb>(c);
    addChildComponent(*here), addChildComponent(*there);
    cargo = [this] { return carried(); };
    acts = [this] { return menu(); };
}
const Desk::Row* Fm1Panel::Row::row() const { return is && ! line.moved && line.at < (int) p.both.rows.size() ? &p.both.rows[(size_t) line.at] : nullptr; }
const Desk::Change* Fm1Panel::Row::change() const { return is && line.moved && line.at < (int) p.moves.size() ? &p.moves[(size_t) line.at] : nullptr; }
int Fm1Panel::Row::kind() const { return row() ? row()->kind : change() ? change()->kind : -1; }
void Fm1Panel::Row::put(const Line* l)
{
    is = l != nullptr;
    if (is) line = *l;
    setVisible(is);
    if (! is) return;
    const auto* r = row();
    const auto* m = change();
    const uint64_t of_ = (uint64_t) p.serial << 32 | (uint64_t) (line.moved ? 0x10000 + m->from * 256 + m->to + (m->src == Desk::VST ? 0x20000 : 0) : line.at);
    const bool other = of_ != shownOf;
    shownOf = of_;
    if (other && kind() == 1) {
        auto pic = [this](const juce::MemoryBlock* i, int k, uint8_t* to) {
            std::memset(to, 0, 40);
            const auto z = c.proc.patRead(i, k);
            if (z.isEmpty()) return;
            lb_patinfo_t o {};
            c.proc.silent(false, [&](Core& q) { q.patInfo(static_cast<const uint8_t*>(z.getData()), &o); });
            std::memcpy(to, o.pic, 40);
        };
        const int a = r ? r->i : m->src == Desk::VST ? m->from : m->to, b = r ? r->i : m->src == Desk::VST ? m->to : m->from;
        pic(nullptr, a, pics[0]), pic(p.both.there.get(), b, pics[1]);
    }
    if (other && kind() == 0 && p.both.there != nullptr) {
        const auto of = [this](int k) { return std::make_shared<const juce::MemoryBlock>(c.proc.kickRead(p.both.there.get(), k)); };
        if (r != nullptr) here->kick(r->i), there->kick(of(r->i));
        else if (m->src == Desk::VST) here->kick(m->from), there->kick(of(m->to));
        else here->kick(m->to), there->kick(of(m->from));
    }
    looks();
    resized();
    repaint();
}
void Fm1Panel::Row::looks()
{
    const auto* r = row();
    const auto* m = change();
    const auto s = r ? r->side : m && m->dst == Desk::FM1 ? Desk::ToFm1 : Desk::ToHere;
    send->on(s == Desk::ToFm1), get->on(s == Desk::ToHere), leave->on(s == Desk::Leave);
    send->nothing(p.bak != nullptr ? "A BACKUP IS ONLY GOT FROM" : m && s != Desk::ToFm1 ? "IT GOES THE OTHER WAY" : juce::String());
    get->nothing(m && s != Desk::ToHere ? "IT GOES THE OTHER WAY" : juce::String());
    here->dim(r && r->thereMoved && ! r->hereMoved), there->dim(r && r->hereMoved && ! r->thereMoved);
}
void Fm1Panel::Row::resized()
{
    const int W = getWidth(), H = getHeight(), bh = juce::jmin(26, H - 6), y = (H - bh) / 2;
    const int w[3] = { 44, 38, 48 };
    int x = W - 6 - w[0] - w[1] - w[2] - 4;
    Button* b[3] = { send, get, leave };
    c0 = W < 500 ? 62 : 74;
    half = (x - 10 - c0) / 2, c1 = c0 + half;
    for (int i = 0; i < 3; ++i) b[i]->setBounds(x, y, w[i], bh), x += w[i] + 2;
    const bool k = kind() == 0;
    here->setVisible(k), there->setVisible(k);
    const int tw = juce::jmin(half - 24, 170);
    here->setBounds(c0 + 14, 18, tw, juce::jmax(6, H - 21)), there->setBounds(c1 + 14, 18, tw, juce::jmax(6, H - 21));
}
void Fm1Panel::Row::paint(juce::Graphics& g)
{
    painted(*this);
    if (! is) return;
    const auto* r = row();
    const auto* m = change();
    const auto b = getLocalBounds().toFloat();
    const bool older = r != nullptr && r->thereMoved && ! r->hereMoved;
    box(g, b, over ? Role::field : older ? Role::well : Role::card);
    if (aim) box(g, sideAt(aim == 2).toFloat().reduced(1.0f), Role::raised, Role::value, 3.0f, 1.0f, true);
    const float h = b.getHeight();
    const juce::String id = r ? longName(r->kind, r->i) : juce::String(m->kind == 0 ? "K" : "P") + juce::String(m->from + 1) + " TO " + juce::String(m->to + 1);
    const auto w = fit({ id, r ? shortName(r->kind, r->i) : id }, (float) c0 - 6.0f, 16.0f, Bold);
    text(g, w, { 8.0f, 0.0f, (float) c0, h }, width(w, 16.0f, Bold) > (float) c0 - 6.0f ? 14.0f : 16.0f, Bold, kind() == 0 ? Role::kick : Role::ink);
    const bool pat = kind() == 1;
    auto side = [&](int x, bool there_, const juce::StringArray& name, bool dot, bool quiet) {
        if (dot) diff(g, { (float) x + 5.0f, 9.0f }, there_);
        const float pw = (float) half - 22.0f;
        const bool one = kind() == 3 && h < 40.0f;
        text(g, fit(name, pw, 14.0f, Bold), { (float) x + 14.0f, one ? 0.0f : 1.0f, pw, one ? h : 17.0f }, 14.0f, Bold, quiet ? Role::mid : Role::ink);
        if (! pat) return;
        const auto* pic = pics[there_ ? 1 : 0];
        patDrawn(g, { (float) x + 14.0f, 18.0f, juce::jmin(138.0f, pw), juce::jmin(11.0f, h - 20.0f) }, pic, ! quiet);
    };
    auto cut = [](const juce::String& s) { return juce::StringArray { s, s.upToLastOccurrenceOf(", ", false, false), s.upToFirstOccurrenceOf(",", false, false) }; };
    if (r != nullptr) {
        juce::StringArray a = cut(r->here), z = cut(r->there);
        if (r->kind == 3) {
            const bool known = p.both.last != nullptr;
            a = r->hereMoved ? juce::StringArray { "CHANGED HERE" } : juce::StringArray { known ? "AS LAST TIME" : "NOT THE SAME" };
            z = r->thereMoved ? juce::StringArray { "CHANGED ON IT", "CHANGED" } : juce::StringArray { known ? "AS LAST TIME" : "NOT THE SAME" };
        }
        side(c0, false, a, r->hereMoved, older);
        side(c1, true, z, r->thereMoved, r->hereMoved && ! r->thereMoved);
    } else if (m != nullptr) {
        const bool out = m->src == Desk::VST;
        const juce::String f = longName(m->kind, m->from), t = longName(m->kind, m->to);
        auto full = [](const juce::String& n, const juce::String& name) { return juce::StringArray { n + "  " + name, name.isEmpty() ? n : name, n }; };
        side(c0, false, out ? full(f, m->name) : full(t, m->was), false, ! out);
        side(c1, true, out ? full(t, m->was) : full(f, m->name), false, out);
    }
    if (ringed()) ring(g, b);
}
void Fm1Panel::Row::mouseDown(const juce::MouseEvent& e) { right = e.x >= c1; Touch::mouseDown(e); }
void Fm1Panel::Row::click(const juce::MouseEvent& e)
{
    const bool t = e.x >= c1;
    if (kind() > 1 || kind() < 0) return;
    if (const auto* r = row()) { c.proc.desk.hear(p.both, *r, t ? Desk::Of::There : Desk::Of::Here); return; }
    if (const auto* m = change()) {
        const bool out = m->src == Desk::VST;
        const int i = t == ! out ? m->from : m->to;
        c.proc.fm1State->hear(m->kind == 0 ? c.proc.kickRead(t ? p.both.there.get() : nullptr, i) : c.proc.patRead(t ? p.both.there.get() : nullptr, i));
    }
}
juce::String Fm1Panel::Row::said()
{
    const auto* r = row();
    if (r == nullptr) return change() ? longName(kind(), change()->from) + " at another number" : juce::String();
    return longName(r->kind, r->i) + ": " + r->here + " here, " + r->there + " on the FM-1; " + (r->side == Desk::ToFm1 ? "sent" : r->side == Desk::ToHere ? "got" : "left");
}
Cargo Fm1Panel::Row::carried()
{
    Cargo k;
    const auto* r = row();
    if (r == nullptr || r->kind > 1 || p.both.there == nullptr) return k;
    k.kind = r->kind == 0 ? Cargo::Kick : Cargo::Pattern, k.index = r->i, k.role = r->kind == 0 ? Role::kick : Role::ink;
    k.name = right ? (r->kind == 0 ? r->there : longName(1, r->i)) : (r->kind == 0 ? r->here : longName(1, r->i));
    if (right) k.from = Cargo::OnFm1, k.block = std::make_shared<const juce::MemoryBlock>(r->kind == 0 ? c.proc.kickRead(p.both.there.get(), r->i) : c.proc.patRead(p.both.there.get(), r->i));
    if (r->kind == 0) k.picture = (right ? there : here)->picture(2.0f), k.scale = 2.0f;
    return k;
}
MenuAsk Fm1Panel::Row::menu()
{
    MenuAsk a;
    const auto* r = row();
    if (r == nullptr) return a;
    a.title = longName(r->kind, r->i);
    const int kd = r->kind, i = r->i;
    auto it = [&](const char* t, Desk::Side s) { a.items.push_back({ .text = t, .act = [q = &p, kd, i, s] { q->side(kd, i, s); }, .on = r->side == s }); };
    if (p.bak == nullptr) it("SEND IT TO THE FM-1", Desk::ToFm1);
    it("GET IT INTO THIS PROJECT", Desk::ToHere), it("LEAVE IT", Desk::Leave);
    if (kd <= 1) {
        const auto s = p.both;
        const auto w = *r;
        a.items.push_back({ .text = p.bak != nullptr ? "KEEP THE BACKUP'S IN THE LIBRARY" : "KEEP THE FM-1'S IN THE LIBRARY", .act = [q = &p, kd, i, n = kd == 0 ? r->there : longName(1, i)] { q->shelve(kd, i, n); }, .rule = true });
        a.items.push_back({ .text = "HEAR IT AS IT IS HERE", .act = [this, s, w] { c.proc.desk.hear(s, w, Desk::Of::Here); }, .rule = true });
        a.items.push_back({ .text = "HEAR IT AS THE FM-1 HAS IT", .act = [this, s, w] { c.proc.desk.hear(s, w, Desk::Of::There); } });
        if (s.last != nullptr) a.items.push_back({ .text = "HEAR IT AS LAST SENT OR GOT", .act = [this, s, w] { c.proc.desk.hear(s, w, Desk::Of::Last); } });
    }
    return a;
}
Help Fm1Panel::Row::helpNow()
{
    Help h;
    const auto* r = row();
    const auto* m = change();
    if (r == nullptr && m == nullptr) return h;
    if (m != nullptr) {
        h.name = longName(m->kind, m->from) + (m->src == Desk::VST ? " TO ITS " : " INTO ") + longName(m->kind, m->to);
        h.sentence = m->src == Desk::VST ? "It is written over " + m->was + " on the FM-1." : "It comes over " + m->was + " here: UNDO brings it back.";
        h.key = { "CLICK", "HEAR THAT SIDE" };
        return h;
    }
    h.name = longName(r->kind, r->i);
    if (r->kind == 0) {
        if (wordsOf != p.serial || words.isEmpty()) words = differs(c.proc, c.proc.kickRead(nullptr, r->i), c.proc.kickRead(p.both.there.get(), r->i), getWidth() > 600 ? 3 : 2), wordsOf = p.serial;
        h.sentence = words.isNotEmpty() ? words + "." : r->here != r->there ? r->here + " here, " + r->there + " on the FM-1." : juce::String("The same settings: only how loud it was measured differs.");
    } else if (r->kind == 1) h.sentence = r->here + " here; " + r->there + " on the FM-1.";
    else h.sentence = r->hereMoved ? (r->thereMoved ? "Changed on both sides since the last exchange: look before one goes over the other." : "Changed here since the last exchange.")
                    : r->thereMoved ? "Changed on the FM-1 since the last exchange." : "Not the same, and never exchanged: which one is the newer isn't known.";
    if (r->kind <= 1) h.key = { "CLICK", "HEAR THAT SIDE", "DRAG", "ACROSS, OR ON ANOTHER" };
    return h;
}
bool Fm1Panel::Row::takes(const Cargo& k, juce::Point<int> q)
{
    const auto* r = row();
    if (r == nullptr || p.both.there == nullptr || (k.kind != Cargo::Kick && k.kind != Cargo::Pattern) || (k.kind == Cargo::Kick ? 0 : 1) != r->kind || k.index < 0 || (p.bak != nullptr && k.from == Cargo::Here)) return false;
    return k.from == Cargo::Here ? q.x >= c1 && q.x < send->getX() : k.from == Cargo::OnFm1 && q.x < c1;
}
juce::String Fm1Panel::Row::would(const Cargo& k, juce::Point<int>)
{
    const auto* r = row();
    return r == nullptr ? juce::String() : k.from == Cargo::Here ? "Let go: it goes to the FM-1's " + longName(r->kind, r->i) + " when you press SEND." : "Let go: it comes into " + longName(r->kind, r->i) + " here when you press GET.";
}
void Fm1Panel::Row::aimed(const Cargo* k, juce::Point<int> q) { const int a = k == nullptr ? 0 : q.x >= c1 ? 2 : 1; if (a != aim) { aim = a; repaint(); } }
void Fm1Panel::Row::given(const Cargo& k, juce::Point<int>) { if (const auto* r = row()) p.move(r->kind, k.from == Cargo::Here, k.index, r->i); }

Fm1Panel::Table::Table(Ctx& cc, Fm1Panel& pp) : c(cc), p(pp), board(cc, *this)
{
    setName("fm1 table");
    all = &board.add<Button>("WHAT TO DO");
    all->signed_ = true, all->sign = Icon::down, all->face.fill = all->face.edge = Role::N, all->size = 14.0f;
    all->help = { "WHAT TO DO", "The same answer for every line.", {}, {}, {} };
    all->onClick = [this] {
        MenuAsk a;
        a.least = 200;
        auto set = [this](std::function<Desk::Side(const Desk::Row&)> f) { p.whole = nullptr; for (auto& r : p.both.rows) if (r.apart) r.side = f(r), p.said[KEY(r.kind, r.i)] = r.side; p.moves.clear(); p.again(); };
        const bool none = p.shown.empty();
        const juce::String why = "NOTHING DIFFERS";
        a.items = { { .text = "SEND WHAT CHANGED HERE, GET WHAT CHANGED THERE", .act = [set] { set([](const Desk::Row& r) { return r.hereMoved == r.thereMoved ? Desk::Leave : r.hereMoved ? Desk::ToFm1 : Desk::ToHere; }); }, .dim = none, .why = why },
                    { .text = "SEND EVERY ONE", .act = [set] { set([](const Desk::Row&) { return Desk::ToFm1; }); }, .dim = none || p.bak != nullptr, .why = none ? why : juce::String("A BACKUP IS ONLY GOT FROM") },
                    { .text = "GET EVERY ONE", .act = [set] { set([](const Desk::Row&) { return Desk::ToHere; }); }, .dim = none, .why = why },
                    { .text = "LEAVE EVERY ONE", .act = [set] { set([](const Desk::Row&) { return Desk::Leave; }); }, .dim = none, .why = why } };
        Menu::open(*all, std::move(a), &c.help);
    };
    addAndMakeVisible(clip);
    clip.setInterceptsMouseClicks(false, true);
}
void Fm1Panel::Table::tell() { all->setVisible(total() > 0); lay(); repaint(); }
void Fm1Panel::Table::resized()
{
    clip.setBounds(4, 20, getWidth() - 8, juce::jmax(0, getHeight() - 41));
    lay();
}
void Fm1Panel::Table::lay()
{
    const int n = total(), h = clip.getHeight(), w = clip.getWidth();
    if (h <= 0) return;
    rh = juce::jlimit(29, 46, n > 0 ? h / juce::jmin(n, juce::jmax(1, h / 29)) : 29);
    y = juce::jlimit(0, juce::jmax(0, n * rh - h), y);
    all->setBounds(4 + w - (n * rh > h ? 5 : 0) - 146, 0, 112, 20);
    const int seen = juce::jmin(n, h / rh + 2);
    while ((int) rows.size() < seen) { rows.push_back(std::make_unique<Row>(c, p)); clip.addChildComponent(*rows.back()); }
    const int first = y / rh, bar = n * rh > h ? 5 : 0;
    for (int i = 0; i < (int) rows.size(); ++i) {
        const int k = first + i;
        auto& r = *rows[(size_t) i];
        r.setBounds(0, k * rh - y, w - bar, rh - 3);
        r.put(k < n && i < seen ? &p.shown[(size_t) k] : nullptr);
    }
}
void Fm1Panel::Table::to(int n) { const int h = clip.getHeight(); if (n * rh < y) y = n * rh; else if ((n + 1) * rh > y + h) y = (n + 1) * rh - h; lay(); repaint(); }
void Fm1Panel::Table::mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& d)
{
    const int was = y;
    y = juce::jlimit(0, juce::jmax(0, total() * rh - clip.getHeight()), y - juce::roundToInt(d.deltaY * 180.0f));
    if (y != was) lay(), repaint();
}
Fm1Panel::Row* Fm1Panel::Table::rowOf(int kind, int i) const
{
    for (size_t n = 0; n < p.shown.size(); ++n)
        if (! p.shown[n].moved && p.both.rows[(size_t) p.shown[n].at].kind == kind && p.both.rows[(size_t) p.shown[n].at].i == i) const_cast<Table*>(this)->to((int) n);
    for (auto& r : rows) if (r->isVisible() && r->row() != nullptr && r->row()->kind == kind && r->row()->i == i) return r.get();
    return nullptr;
}
juce::String Fm1Panel::Table::foot() const
{
    juce::String newer, bothSides;
    int nn = 0, nb = 0;
    for (auto& r : p.both.rows) {
        if (! r.apart) continue;
        if (r.thereMoved && ! r.hereMoved) { if (r.side == Desk::Leave) { newer = longName(r.kind, r.i); ++nn; } }
        else if (r.hereMoved && r.thereMoved && r.side == Desk::Leave) { bothSides = longName(r.kind, r.i); ++nb; }
    }
    if (p.bak != nullptr) return "A CLICK ON A SIDE: IT IS HEARD. GET TAKES IT, OR DRAG IT ONTO A NUMBER OF YOURS.";
    if (nb) return (nb == 1 ? bothSides + " HAS" : juce::String(nb) + " HAVE") + " CHANGED ON BOTH SIDES: NOT TOUCHED UNLESS YOU SAY.";
    if (nn) return (nn == 1 ? newer + " IS" : juce::String(nn) + " ARE") + " NEWER THERE: NOT TOUCHED. GET, OR DRAG IT, TAKES " + (nn == 1 ? "IT." : "THEM.");
    int open = 0;
    for (auto& r : p.both.rows) open += r.apart && r.side == Desk::Leave;
    if (open) return juce::String(open) + (open == 1 ? " IS" : " ARE") + " LEFT AS " + (open == 1 ? "IT IS" : "THEY ARE") + ", ON BOTH SIDES.";
    return "A CLICK ON A SIDE: IT IS HEARD. DRAG IT ACROSS, OR ONTO ANOTHER.";
}
void Fm1Panel::Table::paint(juce::Graphics& g)
{
    painted(*this);
    const int W = getWidth(), H = getHeight(), n = total();
    if (n == 0) {
        const auto& s = c.proc.fm1State->now();
        const bool known = p.both.there != nullptr;
        const juce::String t = known ? "NOTHING DIFFERS" : s.at == At::Reading ? "READING IT" : "NOT COMPARED YET";
        const juce::String l = p.bak != nullptr ? juce::String("This backup has nothing that this project hasn't.") : known ? (p.both.asOf.isEmpty() ? juce::String("The FM-1 has all this project has.") : "As the last exchange left it: " + p.both.asOf + ". What was done on it since is known once it is read.")
                             : juce::String("Once the FM-1 is read, every kick, every pattern, the drums, the breaks and the settings that aren't the same are here, side by side.");
        text(g, t, { 10.0f, 4.0f, (float) W - 20.0f, 24.0f }, 15.0f, Bold, Role::ink);
        int y0 = 30;
        for (auto& q : win::lines(l, (float) W - 24.0f, 14.0f, Medium, 4)) { text(g, q, { 10.0f, (float) y0, (float) W - 20.0f, 18.0f }, 14.0f, Medium, Role::mid); y0 += 18; }
        return;
    }
    const int rw = clip.getWidth() - (n * rh > clip.getHeight() ? 5 : 0), bx = rw - 6 - 134, c0 = rw < 500 ? 62 : 74, half = (bx - 10 - c0) / 2;
    text(g, "DIFFERS", { 12.0f, 1.0f, 60.0f, 19.0f }, 14.0f, Bold, Role::mid);
    text(g, "HERE", { (float) (4 + c0 + 14), 1.0f, 100.0f, 19.0f }, 14.0f, Bold, Role::ink);
    text(g, p.bak != nullptr ? "IN THE BACKUP" : "ON THE FM-1", { (float) (4 + c0 + half + 14), 1.0f, 120.0f, 19.0f }, 14.0f, Bold, Role::ink);
    text(g, fit({ foot(), foot().upToFirstOccurrenceOf(". GET", true, false), foot().upToFirstOccurrenceOf(":", false, false) }, (float) W - 22.0f, 14.0f), { 12.0f, (float) H - 21.0f, (float) W - 20.0f, 19.0f }, 14.0f, Semi, Role::mid);
    Bar::draw(g, clip.getBounds(), (float) y, n * rh);
}
} // namespace win
