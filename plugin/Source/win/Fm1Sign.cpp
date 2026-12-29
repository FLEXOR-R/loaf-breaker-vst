// Fm1Panel.h says what this is: the FM-1's one line in the top bar
#include "Fm1Panel.h"

namespace win
{
using At = Fm1State::At;

Fm1Sign::Fm1Sign(Ctx& cc, Fm1Panel& p) : Touch(cc), page(p)
{
    setName("fm1 sign");
    b = std::make_unique<Button>(c, "");
    b->setName("fm1 act");
    addChildComponent(*b);
    onClick = [this] { c.go.take({ Hand::Fm1 }); c.proc.fm1State->ask(); };   // (its page; and it is asked who it is: nothing on it changes)
    c.proc.fm1State->addChangeListener(this);
    c.proc.fm1Live->addChangeListener(this);
    page.onMoved = [this] { look(); };
    look();
}
Fm1Sign::~Fm1Sign() { page.onMoved = {}; c.proc.fm1State->removeChangeListener(this); c.proc.fm1Live->removeChangeListener(this); }
void Fm1Sign::look()
{
    const auto& n = c.proc.fm1State->now();
    const auto num = [](size_t k) { return juce::String((int) k); };
    says.clear(), dot = 0, ink = Role::ink;
    switch (n.at) {
        case At::None: says = { "NOT PLUGGED IN" }, ink = Role::dim; break;
        case At::Held: says = { "TAKEN" }, ink = Role::mid; break;
        case At::Other: says = n.word.contains("ANSWER") ? juce::StringArray { "NO ANSWER" } : juce::StringArray { "NOT LOAF BREAKER", "OTHER FIRMWARE", "UNKNOWN" }, ink = Role::mid; break;
        case At::Old: says = { "TOO OLD" }, ink = Role::mid; break;
        case At::There: says = { n.version.isEmpty() ? juce::String("PLUGGED IN") : n.version + (n.playing == 1 ? ", PLAYING" : ", PLUGGED IN"), n.version.isEmpty() ? juce::String("THERE") : n.version }; break;
        case At::Reading: says = { "READING " + juce::String(juce::jmax(0, n.percent)) + "%", juce::String(juce::jmax(0, n.percent)) + "%" }; break;
        case At::Same: says = { "SAME AS HERE", "SAME" }, dot = 4, ink = Role::mid; break;
        case At::Here: says = { num(n.here.size()) + " CHANGED", num(n.here.size()) }, dot = 1; break;
        case At::Moved: says = n.there.empty() ? juce::StringArray { "MOVED THERE", "MOVED" } : juce::StringArray { num(n.there.size()) + " CHANGED THERE", num(n.there.size()) + " THERE", num(n.there.size()) }, dot = 2; break;
        case At::Both: says = { n.word, num(n.here.size()) + (n.there.empty() ? juce::String(" DIFFER") : ", " + num(n.there.size())), num(n.here.size() + n.there.size()) }, dot = 1; break;
        case At::Sending: says = { "SENDING " + juce::String(juce::jmax(0, n.percent)) + "%", juce::String(juce::jmax(0, n.percent)) + "%" }; break;
        case At::Press: { const juce::String s = n.seconds > 0 ? " " + juce::String(n.seconds) + " S" : juce::String(); says = { "PRESS SEL ON IT" + s, "PRESS SEL" + s, "SEL" + s }; break; }
        case At::Restart: says = { n.word, n.word == "CHECKING" ? "CHECKING" : "RESTARTS" }; break;
        case At::Done: says = { "SENT AND CHECKED", "CHECKED", "SENT" }, dot = 4; break;
        case At::Failed: says = { n.word, n.word.contains("PLAY") ? "PLAYING" : n.word.contains("HOME") ? "REFUSED" : n.word.contains("NOBODY") ? "NO SEL" : n.word.contains("AWAY") ? "GONE" : "FAILED" }, ink = n.tone == Fm1State::Tone::Wrong ? Role::bad : Role::ink; break;
        case At::Controller: says = { "PLAYS THIS", "PLAYS" }; break;
        case At::Live: says = { n.word, n.word.contains("SAME") ? "LIVE, " + n.word.upToFirstOccurrenceOf(" ON ", false, false) : n.word.contains("LIVE") ? "LIVE" : "LIVE" }, dot = n.tone == Fm1State::Tone::Fine ? 4 : 0; break;
    }
    there = n.at != At::None, open = page.isShowing();
    if (n.sent && open && (n.at == At::Here || n.at == At::Moved || n.at == At::Both) && ! page.lists().ok) says = { "SENT AND CHECKED", "CHECKED", "SENT" }, dot = 4;   // (its page has the rest)
    const auto u = page.useful();
    b->setVisible(! u.words.isEmpty());
    if (b->words != u.words && ! u.words.isEmpty()) b->words = u.words, b->repaint();
    if (b->face.main != u.main) b->face.main = u.main, b->repaint();
    b->onClick = u.act;
    b->help = { u.name, u.sentence, {}, {}, {} };
    lay();
    const auto now = said + "|" + juce::String((int) ink) + "|" + juce::String(dot) + (there ? "t" : "") + (open ? "o" : "") + juce::String(getWidth());
    if (now != before) { before = now; repaint(); tell(); b->tell(); if (auto* a = getAccessibilityHandler()) a->notifyAccessibilityEvent(juce::AccessibilityEvent::titleChanged); }
}
// the longest that goes in, of the words and of the button's; the button's go shorter first
void Fm1Sign::lay()
{
    const int W = getWidth(), H = getHeight();
    if (W <= 0) return;
    const float x = 78.0f + (dot ? 12.0f : 0.0f);
    int bw = 0;
    said = {};
    if (b->isVisible()) {
        for (int i = 0; i < b->words.size() && said.isEmpty(); ++i) {
            bw = juce::roundToInt(std::ceil(width(b->words[i], b->size, Bold))) + 16;
            for (auto& s : says) if (width(s, 15.0f, Bold) <= (float) (W - bw - 9) - x) { said = s; break; }
        }
        if (said.isEmpty()) said = says[says.size() - 1];
        b->setBounds(W - 3 - bw, 3, bw, H - 6);
    } else said = fit(says, (float) W - x - 8.0f, 15.0f, Bold);
}
void Fm1Sign::paint(juce::Graphics& g)
{
    painted(*this);
    const auto r = getLocalBounds().toFloat();
    box(g, r, isOver() ? Role::field : Role::card, open ? Role::heldLine : Role::line);
    const float h = r.getHeight();
    icon(g, Icon::fm1, iconIn(Icon::fm1, { 8.0f, 0.0f, 28.0f, h }), col(there ? Role::ink : Role::faint));
    text(g, "FM-1", { 42.0f, 0.0f, 34.0f, h }, 14.0f, Bold, there ? Role::ink : Role::dim);
    float x = 78.0f;
    if (dot == 4) icon(g, Icon::tick, iconIn(Icon::tick, { x - 3.0f, 0.0f, 12.0f, h }), col(Role::good)), x += 12.0f;
    else if (dot) diff(g, { x + 4.0f, h * 0.5f }, dot == 2), x += 12.0f;
    text(g, said, { x, 0.0f, r.getWidth() - x, h }, 15.0f, Bold, ink);
    if (ringed()) ring(g, r);
}
Help Fm1Sign::helpNow()
{
    const auto& n = c.proc.fm1State->now();
    Help h;
    h.name = n.at == At::None ? "FM-1" : n.version.isEmpty() ? juce::String("FM-1") : "FM-1 " + n.version;
    h.sentence = n.line.isEmpty() ? n.word : n.line;
    h.key = { "CLICK", "ITS PAGE" };
    return h;
}
} // namespace win
