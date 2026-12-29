// The FM-1's page (Fm1Parts.h): the three steps of a sending, the machine drawn, how it ended; the copies kept.
#include "Fm1Parts.h"

namespace win
{
using At = Fm1State::At;
using Act = Fm1State::Act;

juce::String sentences(juce::String s, float w, float size, int weight, int most)
{
    while (s.trimEnd().dropLastCharacters(1).contains(". ") && win::lines(s, w, size, weight, 99).size() > most) s = s.trimEnd().dropLastCharacters(1).upToLastOccurrenceOf(". ", true, false).trimEnd();
    return s;
}
// the machine, as the site draws it (fm1-base's panel: its places, 1000 x 640); its own colours in every skin
void fm1Drawn(juce::Graphics& g, juce::Point<float> o, float k, int sel, bool asks)
{
    auto rr = [&](float a, float b, float w, float h, float r, juce::uint32 c) { g.setColour(juce::Colour(0xff000000u | c)); g.fillRoundedRectangle(o.x + a * k, o.y + b * k, w * k, h * k, r * k); };
    auto ci = [&](float a, float b, float r, juce::uint32 c) { g.setColour(juce::Colour(0xff000000u | c)); g.fillEllipse(o.x + (a - r) * k, o.y + (b - r) * k, 2.0f * r * k, 2.0f * r * k); };
    rr(4, 4, 992, 632, 44, 0x3c3e44), rr(10, 10, 980, 620, 40, 0x2a2c30), rr(568, 160, 400, 140, 18, 0x1b1c1f), rr(36, 340, 928, 270, 18, 0x1b1c1f), rr(300, 44, 236, 236, 26, 0x0b0b0b);
    static const float K[8][2] = { { 105, 100 }, { 215, 100 }, { 105, 205 }, { 215, 205 }, { 610, 100 }, { 714, 100 }, { 818, 100 }, { 922, 100 } };
    for (auto& q : K) ci(q[0], q[1], 27, 0x17181a), ci(q[0], q[1], 22, 0x5a5d64), rr(q[0] - 3, q[1] - 21, 6, 15, 0, 0xc9c4b8);
    rr(72, 268, 82, 38, 9, 0x4a4d53), rr(170, 268, 82, 38, 9, 0x4a4d53);
    for (int r = 0; r < 2; ++r) for (int i = 0; i < 6; ++i) rr(582.0f + 63.0f * (float) i, 174.0f + 62.0f * (float) r, 54, 48, 10, 0x4a4d53);
    if (sel > 0) {
        rr(629, 158, 86, 80, 20, 0x0b0b0a);
        g.setColour(juce::Colours::white);
        g.drawRoundedRectangle(o.x + 633 * k, o.y + 162 * k, 78 * k, 72 * k, 16 * k, juce::jmax(1.0f, 9 * k));
        rr(645, 174, 54, 48, 10, 0xffffff);
    }
    for (int i = 0; i < 16; ++i) rr(54.0f + 56.5f * (float) i, 456, 44, 140, 14, 0xb9b4a8);
    for (const int a : { 0, 1, 2, 4, 5, 7, 8, 9, 11, 12, 14 }) rr(48.0f + 56.5f * (float) (a + 1) - 22.0f, 356, 44, 89, 14, 0x3b3d42);
    if (asks) {                                              // (its question: RESTORE FROM USB, SEL yes, HOME no)
        rr(318, 62, 200, 200, 8, 0x17181a);
        rr(318, 62, 200, 46, 8, 0xffffff);
        rr(334, 134, 168, 44, 6, sel == 2 ? 0xffffffu : 0x96dc78u), rr(334, 196, 168, 44, 6, 0x5a5d64);
        return;
    }
    static const juce::uint32 C4[4] = { 0xff5848, 0xffb438, 0x50ccec, 0x96dc78 };   // (its music page: a line of names, four gauges)
    rr(326, 70, 92, 14, 0, 0xb9b4a8), rr(326, 92, 184, 10, 0, 0x4a4d53);
    for (int i = 0; i < 12; ++i) rr(326.0f + 15.6f * (float) i, 142.0f - 26.0f * std::exp(-(float) (i % 4) * 0.7f), 10, 2.0f + 52.0f * std::exp(-(float) (i % 4) * 0.7f), 0, C4[i / 4]);
    for (int i = 0; i < 4; ++i) rr(326.0f + 47.0f * (float) i, 186, 42, 34, 4, 0x2a2c30), rr(332.0f + 47.0f * (float) i, 226, 30, 6, 0, C4[i]);
}

namespace
{
// what doesn't go as it is: two lines, and how many more; a click: all of it
struct Notice : Button
{
    using Button::Button;
    void paint(juce::Graphics& g) override
    {
        painted(*this);
        const auto r = getLocalBounds().toFloat();
        box(g, r, over ? Role::raised : Role::card);
        // (its two halves on its two lines; else as it goes; else its first half alone: never a word cut)
        const float w = r.getWidth() - 12.0f;
        const auto a = words[0].upToFirstOccurrenceOf(", ", false, false), b = words[0].fromFirstOccurrenceOf(", ", false, false);
        auto l = win::lines(words[0], w, 13.0f, Bold, 99);
        if (b.isNotEmpty() && width(a, 13.0f, Bold) <= w && width(b, 13.0f, Semi) <= w) l = { a + ",", b };
        else if (l.size() > 2) l = win::lines(a, w, 13.0f, Bold, 2);
        const float h = juce::jmin(17.0f, (r.getHeight() - 2.0f) / (float) juce::jmax(1, l.size()));
        for (int i = 0; i < l.size(); ++i) text(g, l[i], { 6.0f, 1.0f + (float) i * h, r.getWidth() - 10.0f, h }, 13.0f, i == 0 ? Bold : Semi, i == 0 ? Role::ink : Role::mid);
        if (ringed()) ring(g, r);
    }
};
juce::String told(int n, const char* one, const char* many) { return n == 0 ? juce::String() : juce::String(n) + (n == 1 ? one : many); }
juce::String together(const juce::StringArray& a) { return a.size() < 2 ? a.joinIntoString("") : a.joinIntoString(", ", 0, a.size() - 1) + " AND " + a[a.size() - 1]; }
}

Fm1Panel::Stage::Stage(Ctx& cc, Fm1Panel& pp) : c(cc), p(pp), board(cc, *this)
{
    setName("fm1 steps");
    box = &board.add<Notice>("", [this] { p.its->show(2); });
    box->setName("NOT AS IT IS");
    does = &board.add<Button>("", [this] { p.act(); });
    no = &board.add<Button>("NOT THIS", [this] { if (c.proc.desk.busy()) c.proc.desk.cancel(); else p.letGo(); });
    all = &board.add<Button>("SEND ALL", [this] { p.prepare({ Desk::Way::SendAll }); });
    allIn = &board.add<Button>("GET ALL", [this] { p.prepare({ Desk::Way::GetAll }); });
    all->help = { "SEND ALL", "All this project has, to the FM-1. What will go is shown first.", {}, {}, {} };
    allIn->help = { "GET ALL", "All the FM-1 has, into this project: UNDO brings it back. What will come is shown first.", {}, {}, {} };
}
Fm1Panel::Stage::Shown Fm1Panel::Stage::make()
{
    Shown q;
    const auto& n = c.proc.fm1State->now();
    const auto& l = p.lists();
    const auto steps = [&q] {
        q.t[1] = "PRESS SEL ON IT", q.say[1] = { "ITS SCREEN ASKS.", "SEL: YES", "HOME: NO" };
        q.t[2] = "IT RESTARTS", q.say[2] = { "THEN IT IS READ AGAIN", "AND COMPARED WITH THIS." };
    };
    const auto plain = [&](const juce::String& t, const juce::String& s) { q.plain = true, q.t[0] = t, q.say[0] = { s }, q.sel = 0; };
    if (n.at != At::Sending) since = 0.0;
    const bool of = p.bak != nullptr && ! c.proc.desk.busy();   // (a backup is beside: the FM-1's own state is the sign's to say)
    if (! of) switch (n.at) {
        case At::Sending: {
            steps();
            q.on = 0, q.percent = juce::jmax(0, n.percent), q.t[0] = "SENDING " + juce::String(q.percent) + "%";
            const double t = juce::Time::getMillisecondCounterHiRes();
            if (since <= 0.0) since = t;
            const double left = q.percent >= 8 ? (t - since) * 0.001 * (100 - q.percent) / q.percent : -1.0;
            q.say[0] = { "WHAT IT PLAYS DOESN'T", "CHANGE BEFORE SEL.", left >= 0.0 ? "ABOUT " + juce::String(juce::jmax(1, juce::roundToInt(left))) + " S LEFT" : juce::String("DON'T UNPLUG IT.") };
            return q;
        }
        case At::Press:
            steps();
            q.on = 1, q.done = 1, q.sel = 2, q.asks = true, q.t[0] = "IT HAS ALL OF IT", q.say[0] = { "NOTHING HAS CHANGED ON IT", "YET: IT WAITS FOR YOU." };
            q.t[1] = n.seconds == 0 ? "NO ANSWER YET" : "PRESS SEL ON IT, NOW", q.big = n.seconds > 0 ? juce::String(n.seconds) + " S" : juce::String();
            return q;
        case At::Restart:
            steps();
            q.on = 2, q.done = 2, q.sel = 0, q.t[0] = "IT HAS ALL OF IT", q.say[1] = {}, q.say[0] = {};   // (gone after its question: SEL, or its cable; which one, its reading says)
            if (n.word == "CHECKING") q.t[2] = "IT IS READ AGAIN", q.say[2] = { "AND COMPARED WITH", "WHAT WAS SENT." };
            else q.say[2] = { "ABOUT TEN SECONDS.", "DON'T UNPLUG IT." };
            return q;
        case At::Reading: plain("READING " + juce::String(juce::jmax(0, n.percent)) + "%", n.line), q.percent = juce::jmax(0, n.percent); return q;
        case At::Failed: plain(n.word, n.line + (n.word.contains("HOME") || n.word.contains("NOBODY") ? " To send it: " + n.label + ", then SEL on the FM-1, the key lit here." : juce::String())), q.tone = n.tone == Fm1State::Tone::Wrong ? Tone::Bad : Tone::Said, q.sel = n.word.contains("SEL") || n.word.contains("HOME") ? 1 : 0; return q;
        case At::None: case At::Held: case At::Other: case At::Old: case At::Controller: case At::Live: plain(n.word, n.line); return q;
        default: break;
    }
    if (of && ! l.ok) { plain("GET WHAT YOU WANT OF IT", "Say GET on a line, or drag one onto a number of yours. Nothing of the backup is written over, nor of the FM-1."); return q; }
    if (n.sent && ! l.ok) {                                  // (over; what was left on both sides is still in the rows)
        steps();
        q.done = 3, q.sel = 0, q.tone = Tone::Good, q.t[0] = "SENT", q.say[0] = { "WHAT IT HAD BEFORE", "IS KEPT, WITH ITS DATE." }, q.t[1] = "SEL WAS PRESSED", q.say[1] = {};
        const bool all_ = n.at == At::Done;
        q.t[2] = all_ ? "THE SAME ON BOTH" : "IT HAS WHAT WAS SENT", q.say[2] = { "IT WAS READ AGAIN", all_ ? "AND COMPARED." : "AND COMPARED: THE SAME." };
        return q;
    }
    if (l.ok) {
        const auto u = p.useful();
        const juce::String press = u.main && ! u.words.isEmpty() ? u.words[0] : l.button + " NOW";
        juce::StringArray to, from;
        int nk[2] {}, np[2] {}, nr[2] {};
        for (auto& k : p.picks()) {
            const int d = k.dst == Desk::FM1 ? 0 : 1;
            (d ? from : to).add(longName(k.kind, k.from) + (k.from != k.to ? " (TO " + longName(k.kind, k.to) + ")" : juce::String()));
            ++(k.kind == 0 ? nk : k.kind == 1 ? np : nr)[d];
        }
        auto names = [&](juce::StringArray& a, int d) {
            if (a.size() <= 4) return together(a);
            juce::StringArray z { told(nk[d], " KICK", " KICKS"), told(np[d], " PATTERN", " PATTERNS"), told(nr[d], " SET OF SETTINGS", " SETS OF SETTINGS") };
            z.removeEmptyStrings();
            return together(z);
        };
        juce::String s;
        const bool whole = p.whole != nullptr, sends = l.out != nullptr;
        if (whole) s = (p.wholeSays.isEmpty() ? l.what : p.wholeSays).toUpperCase() + ".";
        else {
            if (! to.isEmpty()) s = names(to, 0) + (to.size() > 1 ? " GO." : " GOES.");
            if (! from.isEmpty()) s << (s.isEmpty() ? "" : " ") << names(from, 1) << (from.size() > 1 ? " COME HERE." : " COMES HERE.");
        }
        q.t[0] = "PRESS " + press;
        if (sends) {
            steps();
            q.say[0] = { s + (l.playing ? " IT IS PLAYING: ITS MUSIC IS STOPPED FIRST." : " WHAT IT HAS NOW IS KEPT FIRST, WITH ITS DATE.") };
        } else {
            q.say[0] = { s }, q.sel = 0;
            q.t[1] = "NOTHING TO PRESS ON IT", q.say[1] = { "IT GOES ON AS IT IS." };
            q.t[2] = "IT IS IN THIS PROJECT", q.say[2] = { "UNDO BRINGS BACK", "WHAT WAS HERE." };
        }
        return q;
    }
    if (n.at == At::There || (n.at == At::Same && n.act == Act::Compare)) { plain(n.at == At::There ? "READ IT ONCE" : "THE SAME, AS FAR AS IS KNOWN", n.line); return q; }
    bool any = false, ever = p.both.last != nullptr;
    for (auto& r : p.both.rows) any = any || r.apart;
    if (any) plain("CHOOSE WHAT GOES", ever ? "Nothing goes by itself: say SEND or GET on a line, or all of it one way."
                                            : "This project and this FM-1 never exchanged anything: which side is the newer isn't known. Say SEND or GET on each line, or all of it one way.");
    else plain(n.word, n.line);
    if (! any && n.tone == Fm1State::Tone::Fine) q.tone = Tone::Good;
    return q;
}
void Fm1Panel::Stage::tell()
{
    const auto q = make();
    const auto& n = c.proc.fm1State->now();
    const auto& l = p.lists();
    const bool idle = q.on < 0 && n.at != At::Reading, ready = idle && l.ok && ! q.plain;
    juce::StringArray not_ = l.changed;
    not_.addArray(l.stays);
    const bool whole = p.whole != nullptr;
    box->setVisible(ready && ! not_.isEmpty() && (! whole || ! l.changed.isEmpty()));
    if (box->isVisible()) {
        auto t = not_[0].fromFirstOccurrenceOf(": its break ", false, true);
        t = (t.isEmpty() ? not_[0] : t).toUpperCase();
        if (not_.size() > 1) t = t.upToFirstOccurrenceOf(",", false, false) + ", AND " + juce::String(not_.size() - 1) + " MORE: LOOK";
        box->set(t);
        box->help = { "WHAT ISN'T THE SAME THERE", not_[0] + ".", {}, { "CLICK", "ALL OF IT" }, {} };
        box->tell();
    }
    // (READ IT, SEND AGAIN, TRY AGAIN ..: also the sign's; here with its whole name)
    const bool go = p.bak == nullptr && n.act != Act::Nothing && n.act != Act::SendThese && n.act != Act::Get && n.act != Act::How && n.act != Act::Cancel && ! ready
                 && ! (n.act == Act::Compare && n.at == At::Both && p.both.asOf.isEmpty() && p.both.there != nullptr);
    does->setVisible(go);
    if (go) does->set(n.act == Act::Compare ? "READ IT" : n.label), does->help = { n.label, n.line, {}, {}, {} };
    const bool cancel = n.act == Act::Cancel;
    no->setVisible(cancel || (ready && whole));
    no->set(cancel ? "CANCEL" : "NOT THIS");
    no->help = cancel ? Help { "CANCEL", "Given up: nothing changes on the FM-1.", {}, {}, {} } : Help { "NOT THIS", "Back to what differs, line by line.", {}, {}, {} };
    const bool choose = idle && q.plain && q.t[0] == "CHOOSE WHAT GOES";
    all->setVisible(choose), allIn->setVisible(choose);
    if (! (q == s)) { s = q; repaint(); }
    resized();
}
int Fm1Panel::Stage::xOf(int i) const
{
    const bool sm = getWidth() < 640;
    static const float A[2][4] = { { 0.0f, 0.287f, 0.734f, 1.0f }, { 0.0f, 0.3f, 0.73f, 1.0f } };
    return juce::roundToInt(A[sm ? 1 : 0][i] * (float) getWidth());
}
juce::Rectangle<int> Fm1Panel::Stage::machineAt(float& k) const
{
    const float h = (float) getHeight();
    k = juce::jmin((h - 12.0f) / 640.0f, getWidth() < 640 ? 0.12f : getWidth() > 930 ? 0.26f : 0.18f);
    const int w = juce::roundToInt(1000.0f * k), m = juce::roundToInt(640.0f * k);
    return { xOf(2) - 10 - w, juce::jmax(h < 200.0f ? 0 : 28, juce::roundToInt((h - (float) m) * 0.5f) + (h < 200.0f ? 8 : 0)), w, m };   // (under its title: PRESS SEL ON IT, NOW ran into it, 29 Dec 2026)
}
void Fm1Panel::Stage::resized()
{
    const int H = getHeight(), w0 = xOf(1);
    box->setBounds(8, H - 44, w0 - 16, 36);
    int x = 12;
    for (auto* b : { does, all, allIn }) if (b->isVisible()) { const int w = b->wantedWidth() + 8; b->setBounds(x, H - 34, w, 24); x += w + 6; }
    const int w = no->wantedWidth() + 8;
    if (box->isVisible()) no->setBounds(xOf(2) + 12, H - 34, w, 24); else no->setBounds(x, H - 34, w, 24);
}
void Fm1Panel::Stage::paint(juce::Graphics& g)
{
    painted(*this);
    const float H = (float) getHeight();
    float k = 0.0f;
    const auto m = machineAt(k);
    const Role title = s.tone == Tone::Bad ? Role::bad : Role::ink;
    const bool sm = getWidth() < 640;
    if (s.plain) {
        const float w = (float) m.getX() - 26.0f;
        text(g, s.t[0], { 12.0f, 7.0f, w, 22.0f }, 17.0f, Bold, title);
        int r = 0;
        const int most = juce::jmax(1, ((int) H - 36 - 40) / 18);
        for (auto& q : win::lines(s.say[0][0], juce::jmin(w, 460.0f), 14.0f, Medium, most)) text(g, q, { 12.0f, 34.0f + (float) r++ * 18.0f, w, 18.0f }, 14.0f, Medium, Role::mid);
    } else {
        for (int i = 0; i < 3; ++i) {
            const float x = (float) xOf(i), end = i == 1 ? (float) m.getX() - 8.0f : (float) xOf(i + 1) - 6.0f;
            const bool over_ = i < s.done, here = s.on < 0 ? s.done == 0 : i == s.on;
            const Role ink = here || (over_ && s.done == 3) ? Role::ink : over_ ? Role::mid : Role::dim;
            if (i > 0) rule(g, x, 8.0f, 1.0f, H - 16.0f);
            const juce::Rectangle<float> no_(x + 10.0f, 7.0f, 22.0f, 22.0f);
            g.setColour(col(over_ && s.done == 3 ? Role::good : ink));
            if (here || over_) g.fillEllipse(no_); else g.drawEllipse(no_.reduced(0.75f), 1.5f);
            if (over_) icon(g, Icon::tick, iconIn(Icon::tick, no_), col(Role::panel));
            else text(g, juce::String(i + 1), no_, 15.0f, Bold, here ? col(Role::panel) : col(ink), juce::Justification::centred);
            const float room = (float) xOf(i + 1) - x - 42.0f;
            text(g, fit({ s.t[i], s.t[i].replace(" ON IT", ""), s.t[i].replace("PRESS ", "") }, room, sm ? 14.0f : 15.0f, Bold), { x + 39.0f, 7.0f, room, 22.0f }, sm ? 14.0f : 15.0f, Bold, ink);
            int r = 0;
            const int most = juce::jmax(1, ((int) H - 36 - (i == 0 && (box->isVisible() || no->isVisible() || s.percent >= 0) ? 44 : 4)) / 19);
            for (auto q : s.say[i]) {
                if (q.isEmpty()) continue;
                // (no room for all of it: its last sentence goes first, never a line cut)
                q = sentences(q, end - x - 12.0f, 14.0f, Semi, most - r);
                const bool key = i == 1 && q.contains(":") && s.sel > 0;
                for (auto& z : win::lines(q, end - x - 12.0f, 14.0f, key ? Bold : Semi, most - r)) if (r < most) text(g, z, { x + 12.0f, 36.0f + (float) r++ * 19.0f, end - x - 12.0f, 18.0f }, 14.0f, key ? Bold : Semi, q.startsWith("SEL") && (here || s.on < 0) ? Role::ink : here ? Role::mid : Role::dim);
            }
            if (i == 1 && s.big.isNotEmpty()) text(g, s.big, { x + 12.0f, 40.0f + (float) r * 19.0f, end - x - 12.0f, 28.0f }, 26.0f, Bold, Role::ink);
        }
    }
    if (s.percent >= 0) {
        const float w = s.plain ? juce::jmin(300.0f, (float) m.getX() - 26.0f) : (float) xOf(1) - 24.0f, y = H - 46.0f;
        g.setColour(col(Role::field)), g.fillRect(12.0f, y, w, 4.0f);
        g.setColour(col(Role::value)), g.fillRect(12.0f, y, std::round(w * (float) juce::jlimit(0, 100, s.percent) / 100.0f), 4.0f);
    }
    still.draw(g, m, (uint64_t) (s.sel | (s.asks ? 8 : 0)), [&](juce::Graphics& q) { fm1Drawn(q, {}, k, s.sel, s.asks); });
}

// ================ the copies kept ================
Fm1Panel::Copies::Copies(Ctx& cc, Fm1Panel& pp) : c(cc), p(pp) { setName("fm1 copies"); }
MenuAsk Fm1Panel::Copies::menu(int i)
{
    MenuAsk a;
    if (i >= files.size()) return a;
    const auto f = files[i];
    a.title = Desk::when(f).toUpperCase();
    a.items = { { .text = "PUT IT BACK ON THE FM-1", .act = [q = &p, f] { q->prepare({ Desk::Way::SendFile, 0, -1, f }); } },
                { .text = "LOOK INSIDE, TO GET ONE OR TWO", .act = [q = &p, f] { q->inside(f); } },
                { .text = "ALL OF IT INTO THIS PROJECT", .act = [q = &p, f] { q->c.go.ask(*q, Desk::when(f).toUpperCase(), "All this copy has comes into this project, over what is here: UNDO brings it back.", { "OPEN IT", "CANCEL" }, [q = juce::Component::SafePointer<Fm1Panel>(q), f](int n) { if (n == 0 && q != nullptr) q->c.proc.desk.getFile(f); }); } },
                { .text = "SHOW THE FILE", .act = [f] { f.revealToUser(); }, .rule = true } };
    return a;
}
void Fm1Panel::Copies::tell()
{
    const auto v = Desk::copies();
    if (v == files && ! back.empty() == ! files.isEmpty() && nowOf == p.both.there.get()) return;
    files = v, nowOf = p.both.there.get();
    juce::MemoryBlock b;
    now = p.both.there != nullptr && ! files.isEmpty() && files[0].loadFileAsData(b) && b == *p.both.there;
    first = juce::jlimit(0, juce::jmax(0, files.size() - rowsSeen()), first);
    resized();
    repaint();
}
void Fm1Panel::Copies::resized()
{
    const int n = juce::jmin(rowsSeen(), files.size());
    while ((int) back.size() < n) {
        const int i = (int) back.size();
        back.push_back(std::make_unique<Button>(c, "PUT BACK", [this, i] { if (first + i < files.size()) p.prepare({ Desk::Way::SendFile, 0, -1, files[first + i] }); }));
        auto& b = *back.back();
        b.size = 13.0f, b.words = { "PUT BACK", "BACK" };
        b.help = { "PUT BACK", "The FM-1 as it was that day, whole. What will go is shown first; what it has now is kept too.", {}, { "RIGHT CLICK", "OPEN IT HERE, SHOW THE FILE" }, {} };
        b.acts = [this, i] { return menu(first + i); };
        addAndMakeVisible(b);
    }
    for (int i = 0; i < (int) back.size(); ++i) {
        back[(size_t) i]->setVisible(i < n && ! (now && first + i == 0));
        back[(size_t) i]->setBounds(getWidth() - 12 - (getWidth() < 200 ? 50 : 74), 34 + i * 27, getWidth() < 200 ? 50 : 74, 23);
    }
}
void Fm1Panel::Copies::mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& d)
{
    const int was = first;
    first = juce::jlimit(0, juce::jmax(0, files.size() - rowsSeen()), first - (d.deltaY > 0.0f ? 1 : d.deltaY < 0.0f ? -1 : 0));
    if (first != was) resized(), repaint();
}
void Fm1Panel::Copies::paint(juce::Graphics& g)
{
    painted(*this);
    const float W = (float) getWidth(), H = (float) getHeight();
    rule(g, 0.0f, 8.0f, 1.0f, H - 16.0f);
    text(g, "COPIES KEPT", { 12.0f, 7.0f, W - 60.0f, 22.0f }, 15.0f, Bold, Role::ink);
    if (files.size() > rowsSeen()) text(g, juce::String(files.size()), { W - 60.0f, 7.0f, 48.0f, 22.0f }, 14.0f, Semi, Role::dim, juce::Justification::centredRight);
    if (files.isEmpty()) {
        int r = 0;
        for (auto& q : win::lines("None yet. Each time the FM-1 is read, all it has is kept here, with its date.", W - 24.0f, 14.0f, Medium, 5)) text(g, q, { 12.0f, 34.0f + (float) r++ * 18.0f, W - 20.0f, 18.0f }, 14.0f, Medium, Role::dim);
        return;
    }
    const auto year = " " + juce::Time::getCurrentTime().formatted("%Y") + " ";
    for (int i = 0; i < rowsSeen() && first + i < files.size(); ++i) {
        const auto t = Desk::when(files[first + i]).replace(year, " ").toUpperCase().replace("   ", " ").replace("  ", " ");
        text(g, fit({ t, t.upToLastOccurrenceOf(" ", false, false) }, W - 40.0f - (W < 200.0f ? 50.0f : 74.0f), 14.0f, Bold), { 12.0f, 34.0f + (float) i * 27.0f, W - 90.0f, 24.0f }, 14.0f, Bold, first + i == 0 ? Role::ink : Role::mid);
        if (now && first + i == 0) text(g, W < 200.0f ? "NOW" : "ON IT NOW", { W - 100.0f, 34.0f, 88.0f, 24.0f }, 13.0f, Semi, Role::dim, juce::Justification::centredRight);
    }
    Bar::draw(g, { 0, 32, getWidth() - 3, rowsSeen() * 27 }, (float) (first * 27), files.size() * 27);
}
} // namespace win
