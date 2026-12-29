// BreakSteps.h says what this is
#include "BreakSteps.h"
#include "Carry.h"

namespace win
{
using P = LoafBreakerProcessor;

// the slice in hand: a click hears it, a drag carries it onto the lane
class BreakSteps::Big : public Touch
{
public:
    explicit Big(BreakSteps& o) : Touch(o.c), b(o), wave(o.c)
    {
        setName("slice in hand");
        wave.setInterceptsMouseClicks(false, false);
        addAndMakeVisible(wave);
        help.name = "SLICE IN HAND", help.sentence = "Pull it onto the BREAK lane: it is written on that step. A click plays it.";
        help.key = { "CLICK", "HEAR IT" };
        onClick = [this] { play(); };
        cargo = [this] {
            Cargo k;
            k.kind = Cargo::Slice, k.index = b.at, k.sub = 1 + b.s.brkPen.flags;
            k.name = "SLICE " + juce::String(b.at + 1), k.id = juce::String(c.x.m.brk);
            k.role = sound();
            k.picture = wave.picture(2.0f), k.scale = 2.0f;
            return k;
        };
    }
    BreakSteps& b;
    Thumb wave;
    Role sound() const { return roleOf(b.at < c.x.page[3].nsl ? c.x.page[3].role[b.at] : 8); }
    void play()
    {
        up();
        c.proc.send(P::CmdKey, key = c.proc.keyIndex(false, b.at & 15), 100);
        juce::Timer::callAfterDelay(260, [me = juce::Component::SafePointer<Big>(this), n = ++times] { if (me != nullptr && me->times == n) me->up(); });
    }
    ~Big() override { up(); }            // (29 Dec 2026: the window shut on it, the key doesn't stay down in the core)
    void up() { if (key >= 0) c.proc.send(P::CmdKey, std::exchange(key, -1), 0); }
    int key = -1, times = 0;
    void resized() override { wave.setBounds(getLocalBounds().reduced(2).withTrimmedTop(16)); }
    void paint(juce::Graphics& g) override
    {
        painted(*this);
        const auto r = getLocalBounds().toFloat();
        box(g, r, over || down ? Role::held : Role::raised, Role::accent, 2.0f, 1.5f);
        const auto t = r.withHeight(18.0f).withTrimmedLeft(7.0f);
        const auto n = "SLICE " + juce::String(b.at + 1);
        text(g, n, t, 14.0f, Bold, Role::ink);
        const float a = width(n, 14.0f, Bold) + 9.0f;
        if (const juce::String q = roleName(sound()); a + width(q, 13.0f, Bold) < t.getWidth() - 4.0f) text(g, q, t.withTrimmedLeft(a), 13.0f, Bold, onto(col(sound()), col(Role::raised)));
        if (ringed()) ring(g, r);
    }
};

BreakSteps::BreakSteps(Ctx& cc, Steps& ss, BreakView& vv, Wrote& w) : c(cc), s(ss), v(vv), wrote(w), board(cc, *this, P::PcSeq | P::PcModel | P::PcView << 3)
{
    setName("break steps");
    big = std::make_unique<Big>(*this);
    addAndMakeVisible(*big);
    for (int i = 0; i < 4; ++i) {
        x[i] = &board.add<Button>("X" + juce::String(i + 1), [this, i] { turn("SLICE X" + juce::String(i + 1), [i](BrkVal& q) { q.flags = (uint8_t) ((q.flags & 1) | i << 1); }); });
        x[i]->help = { "X" + juce::String(i + 1), i == 0 ? "The slice once." : "The slice " + juce::String(i + 1) + " times in its step.", {}, {}, {} };
    }
    back = &board.add<Button>(Icon::left, "BACKWARDS", [this] { const bool on = ! back->face.on; turn(on ? "SLICE BACKWARDS" : "SLICE FORWARDS", [on](BrkVal& q) { q.flags = (uint8_t) ((q.flags & 6) | (on ? 1 : 0)); }); });
    back->words = { "BACKWARDS", "BACK" };
    back->help.sentence = "The slice played from its end.";
    rest = &board.add<Button>("REST", [this] {
        if (s.sel[Steps::Break] != 0) { s.setBreak("BREAK STEP REST", [](BrkVal& q) { q = { 0, 0, 0 }; }); return; }
        v.choose({});
        s.brkPen = {};                   // (a click in the lane silences a step, or gives it back)
        if (s.changed) s.changed();
        look();
        c.go.say("NOW A CLICK IN THE BREAK LANE SILENCES A STEP");
    });
    rest->help.sentence = "A click in the BREAK lane silences the step.";
    asIs = &board.add<Button>("AS RECORDED", [this] {
        if (! yours()) return;
        std::array<BrkVal, 32> a;
        Plan q;
        for (int i = 0; i < 32; ++i) a[(size_t) i] = s.brk(i), q.put(i, BrkVal {});
        wrote[c.x.seq.pat] = a;
        s.write("THE BREAK AS RECORDED", q);
    });
    asIs->help.sentence = "The break as it was recorded; the steps you wrote are kept for YOURS.";
    own = &board.add<Button>("YOURS", [this] {
        if (yours()) return;
        const auto i = wrote.find(c.x.seq.pat);
        if (i == wrote.end()) { c.go.say("NOTHING IS WRITTEN YET: PULL A SLICE ONTO THE BREAK LANE"); return; }
        Plan q;
        for (int k = 0; k < 32; ++k) q.put(k, i->second[(size_t) k]);
        s.write("YOUR BREAK STEPS", q);
    });
    own->help.sentence = "The break steps you wrote in this pattern.";
    for (auto* b : { asIs, own, back, rest }) b->size = 13.0f;
    wasPick = v.onChoose;
    v.onChoose = [this](const std::set<int>& p) {
        if (wasPick) wasPick(p);
        if (p.empty()) s.brkPen.slice = 1; else { at = *p.begin(); s.brkPen.slice = (uint8_t) (at + 2); }
        if (s.changed) s.changed();
        look();
    };
    if (! v.chosen().empty()) at = *v.chosen().begin(); else if (s.brkPen.slice >= 2) at = s.brkPen.slice - 2;
    board.told = [this](const XModel::Moved&) { look(); };
    look();
}
BreakSteps::~BreakSteps() { v.onChoose = wasPick; }

bool BreakSteps::yours() const { for (int i = 0; i < 32; ++i) if (! (s.brk(i) == BrkVal {})) return true; return false; }
void BreakSteps::turn(const juce::String& n, const std::function<void(BrkVal&)>& f)
{
    if (s.sel[Steps::Break] != 0) s.setBreak(n, f); else { f(s.brkPen); if (s.brkPen.slice < 2) s.brkPen.slice = (uint8_t) (at + 2), v.choose({ at }); if (s.changed) s.changed(); }
    look();
}
void BreakSteps::look()
{
    if (s.sel[Steps::Break] == 0 && s.brkPen.slice >= 2) at = s.brkPen.slice - 2;
    at = juce::jlimit(0, juce::jmax(0, v.slices() - 1), at);
    const auto q = s.sel[Steps::Break] != 0 && ! s.places(Steps::Break).empty() ? s.brk(s.places(Steps::Break)[0]) : s.brkPen;
    big->wave.slice(at);
    for (int i = 0; i < 4; ++i) x[i]->on((q.flags >> 1 & 3) == i);
    back->on((q.flags & 1) != 0), rest->on(s.sel[Steps::Break] != 0 ? q.slice == 0 : s.brkPen.slice < 2);
    const bool y = yours();
    asIs->on(! y), own->on(y);
    if (y) wrote.erase(c.x.seq.pat);
    big->repaint();
}
juce::Component* BreakSteps::part(const juce::String& n) const
{
    if (n == "slice") return big.get();
    for (auto* b : { x[0], x[1], x[2], x[3], back, rest, asIs, own }) if (b->help.name == n || b->words[0] == n) return b;
    return nullptr;
}
bool BreakSteps::hitTest(int px, int py) { return py >= (int) getProperties().getWithDefault("band", 0) || px >= asIs->getX(); }

void BreakSteps::resized()
{
    const int band = getProperties().getWithDefault("band", 0), W = getWidth(), H = getHeight() - band;
    const int b0 = juce::jmax(16, band - 4), wO = own->wantedWidth() - 6, wA = asIs->wantedWidth() - 8;
    own->setBounds(W - wO, 2, wO, b0), asIs->setBounds(W - wO - 2 - wA, 2, wA, b0);
    const int pw = juce::jmin(juce::roundToInt((float) W * 0.36f), H * 2), bh = juce::jlimit(18, 26, (H - 6) / (H < 80 ? 3 : 5));
    big->setBounds(0, band + 1, pw, H - 2);
    const int px = pw + 8, w = W - px;
    int y = band + 1;
    for (int i = 0; i < 4; ++i) x[i]->setBounds(px + i * (w + 2) / 4, y, (w + 2) / 4 - 2, bh);
    y += bh + 3;
    const int w1 = juce::roundToInt((float) w * 0.6f);
    back->setBounds(px, y, w1 - 2, bh), rest->setBounds(px + w1, y, w - w1, bh);
    words = { px, y + bh + 6, w, band + H - y - bh - 6 };
}
void BreakSteps::paint(juce::Graphics& g)
{
    painted(*this);
    if (words.getHeight() < 18) return;
    auto r = words.toFloat();
    const auto a = lines("PULL IT ONTO THE BREAK LANE:", r.getWidth(), 14.0f, Semi, 1);
    text(g, a[0], r.removeFromTop(18.0f), 14.0f, Semi, Role::mid);
    for (auto& l : lines("IT TAKES ITS STEPS, THEN THE BREAK GOES ON", r.getWidth(), 14.0f, Medium, juce::roundToInt(r.getHeight()) / 18)) text(g, l, r.removeFromTop(18.0f), 14.0f, Medium, Role::dim);
}
} // namespace win
