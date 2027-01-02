// Help.h says what this is
#include "Help.h"

namespace win
{
struct HelpLine::Tick : juce::Timer      // (runs only while a message is there)
{
    HelpLine& h;
    explicit Tick(HelpLine& x) : h(x) {}
    void timerCallback() override { h.hush(); }
};
HelpLine::HelpLine() : tick(std::make_unique<Tick>(*this)) { setName("help"); setInterceptsMouseClicks(false, false); }
HelpLine::~HelpLine() = default;
static int kept = -1;
bool HelpLine::isOn() { if (kept < 0) kept = ui::settings().getUserSettings()->getBoolValue("oneHelp", true) ? 1 : 0; return kept == 1; }
void HelpLine::on(bool b)
{
    kept = b ? 1 : 0;
    ui::settings().getUserSettings()->setValue("oneHelp", b);
    repaint();
}
juce::String keyWords(const juce::String& s)
{
   #if JUCE_MAC
    return s.replace("CTRL", "CMD");
   #else
    return s;
   #endif
}
void HelpLine::over(juce::Component& who, const Help& given)
{
    Help x = given;
    x.sentence = keyWords(x.sentence);
    for (auto& k : x.key) k = keyWords(k);
    const bool other = at != &who;
    if (! other && x.name == h.name && x.sentence == h.sentence && x.value == h.value && x.why == h.why && x.key == h.key) return;
    at = &who;
    h = x;
    if (other && msg.isNotEmpty() && juce::Time::getMillisecondCounterHiRes() - msgAt > 1000.0) { msg = {}; tick->stopTimer(); }
    if (msg.isEmpty()) repaint();
}
void HelpLine::gone(juce::Component& who)
{
    if (at != &who) return;
    at = nullptr;
    h = {};
    if (msg.isEmpty()) repaint();
}
void HelpLine::value(juce::Component& who, const juce::String& v)
{
    if (at != &who || h.value == v) return;
    h.value = v;
    if (msg.isEmpty()) repaint();
}
void HelpLine::say(const juce::String& s, Tone t, int ms)
{
    if (s.isEmpty()) { hush(); return; }
    msg = s, tone = t, msgAt = juce::Time::getMillisecondCounterHiRes();
    tick->startTimer(ms);
    repaint();
    juce::AccessibilityHandler::postAnnouncement(s, t == Tone::Bad ? juce::AccessibilityHandler::AnnouncementPriority::high : juce::AccessibilityHandler::AnnouncementPriority::medium);
}
void HelpLine::hush() { tick->stopTimer(); if (msg.isNotEmpty()) { msg = {}; repaint(); } }

void HelpLine::paint(juce::Graphics& g)
{
    painted(*this);
    const auto r = getLocalBounds().toFloat();
    const float x = (float) nw, w = r.getWidth(), N = big > 0.0f ? big : 15.0f, S = big > 0.0f ? big : 14.0f;   // (the letters of a name, of a sentence)
    if (msg.isNotEmpty()) {
        const Role c = tone == Tone::Bad ? Role::bad : tone == Tone::Good ? Role::good : Role::value;
        g.setColour(col(c));
        g.fillRect(2.0f, r.getCentreY() - 5.0f, 3.0f, 10.0f);
        text(g, msg, r.withTrimmedLeft(12.0f), N, Bold, c);
        return;
    }
    if (h.name.isEmpty() || (! isOn() && h.why.isEmpty())) return;   // (switched off, why a setting isn't heard is still said: it is said nowhere else)
    // the name under the list; narrower when it is long: the sentence begins after it
    const float nameW = width(h.name, N, Bold), from = juce::jmax(x, 2.0f + nameW + 14.0f);
    text(g, h.name, r.withTrimmedLeft(2.0f), N, Bold, Role::ink);
    // the gestures from the right: as many as leave the sentence whole
    const auto say = h.why.isNotEmpty() ? h.why : h.sentence;
    const float sw = width(say, S, Medium), vw = h.value.isEmpty() ? 0.0f : width(h.value, N, Bold) + 12.0f;
    float right = w - 2.0f;
    for (int i = h.key.size() / 2; --i >= 0;) {
        const auto &a = h.key[2 * i], &b = h.key[2 * i + 1];
        const float aw = width(a, S, Bold), bw = width(b, S, Medium), at0 = right - aw - (b.isEmpty() ? 0.0f : 5.0f + bw);
        if (at0 < from + sw + vw + 12.0f) break;
        text(g, a, r.withLeft(at0), S, Bold, Role::mid);
        text(g, b, r.withLeft(at0 + aw + 5.0f), S, Medium, Role::dim);
        right = at0 - 16.0f;
    }
    text(g, say, r.withLeft(from), S, Medium, h.why.isNotEmpty() ? Role::ink : Role::mid);
    if (h.value.isNotEmpty()) text(g, h.value, r.withLeft(from + sw + (sw > 0.0f ? 12.0f : 0.0f)), N, Bold, Role::value);
}
} // namespace win
