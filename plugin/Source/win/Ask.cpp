// Ask.h says what this is
#include "Ask.h"
#include "Controls.h"

namespace win
{
static std::unique_ptr<Ask> open_;

struct Ask::Card : juce::Component
{
    Ask& a;
    juce::String title;
    juce::StringArray say, answers;
    std::vector<juce::Rectangle<int>> cells;
    int lit = -1, focusAt = 0;
    bool pressed = false;
    std::unique_ptr<juce::TextEditor> field;
    explicit Card(Ask& x) : a(x) { setName("question"); setOpaque(true); setMouseClickGrabsKeyboardFocus(false); }
    int lay()                            // its size; the height it asks
    {
        int bw = 0;
        for (auto& s : answers) bw += juce::jmax(64, juce::roundToInt(width(s, 14.0f, Bold)) + 28) + 4;
        float w = juce::jmax((float) bw, width(title, 17.0f, Bold), field != nullptr ? 240.0f : 0.0f);
        for (auto& s : say) w = juce::jmax(w, width(s, 14.0f, Medium));
        const int W = juce::roundToInt(w) + 32;
        int y = 14 + 22 + (say.isEmpty() ? 0 : 4 + say.size() * 19) + 12;
        if (field != nullptr) { field->setBounds(16, y - 4, W - 32, 30); y += 38; }
        cells.clear();
        int x = W - 16;
        for (int i = 0; i < answers.size(); ++i) x -= juce::jmax(64, juce::roundToInt(width(answers[i], 14.0f, Bold)) + 28) + (i ? 4 : 0);
        for (auto& s : answers) { const int q = juce::jmax(64, juce::roundToInt(width(s, 14.0f, Bold)) + 28); cells.push_back({ x, y, q, 30 }); x += q + 4; }
        setSize(W, y + 30 + 16);
        return getHeight();
    }
    void paint(juce::Graphics& g) override
    {
        painted(*this);
        g.fillAll(col(Role::card));
        g.setColour(col(Role::value));
        g.drawRect(getLocalBounds(), 1);
        text(g, title, { 16.0f, 12.0f, (float) getWidth(), 24.0f }, 17.0f, Bold, Role::value);
        for (int i = 0; i < say.size(); ++i) text(g, say[i], { 16.0f, 38.0f + 19.0f * (float) i, (float) getWidth(), 19.0f }, 14.0f, Medium, Role::mid);
        for (int i = 0; i < answers.size(); ++i) {
            const auto r = cells[(size_t) i].toFloat();
            const auto ink = face(g, r, { .main = i == 0, .over = lit == i, .down = pressed && lit == i, .focus = focusAt == i && field == nullptr });
            text(g, answers[i], r, 14.0f, Bold, ink, juce::Justification::centred);
        }
    }
    int hit(juce::Point<int> p) const { for (int i = 0; i < (int) cells.size(); ++i) if (cells[(size_t) i].contains(p)) return i; return -1; }
    void mouseMove(const juce::MouseEvent& e) override { if (const int h = hit(e.getPosition()); h != lit) { lit = h; repaint(); } }
    void mouseExit(const juce::MouseEvent&) override { if (lit >= 0) { lit = -1; repaint(); } }
    void mouseDown(const juce::MouseEvent& e) override { lit = hit(e.getPosition()); pressed = true; repaint(); }
    void mouseUp(const juce::MouseEvent& e) override
    {
        const int h = hit(e.getPosition());
        const bool was = std::exchange(pressed, false);
        repaint();
        if (was && h >= 0) a.done(h);    // (it is gone after this)
    }
};

Ask::Ask(juce::Component& ov, const juce::String& title, const juce::String& say, const juce::StringArray& answers) : about(&ov), focus(juce::Component::getCurrentlyFocusedComponent())
{
    setName("question's ground");
    setTitle(title), setDescription(say);   // (read aloud)
    setWantsKeyboardFocus(true);
    auto& fl = floor(ov);
    setBounds(fl.getLocalBounds());
    card = std::make_unique<Card>(*this);
    card->title = title;
    card->answers = answers;
    card->focusAt = answers.size() - 1;
    card->say = lines(say, (float) juce::jlimit(240, 420, getWidth() - 80), 14.0f, Medium, 5);
    addAndMakeVisible(*card);
    fl.addAndMakeVisible(*this);
    toFront(false);
    grabKeyboardFocus();
    atEnd([] { open_.reset(); });
}
Ask::~Ask() { if (hasKeyboardFocus(true) && focus != nullptr && focus->isShowing()) focus->grabKeyboardFocus(); }
void Ask::resized()                      // over the middle of what it speaks of, whole in the window
{
    if (card == nullptr) return;
    card->lay();
    const auto all = getLocalBounds().reduced(8);
    const auto of = about != nullptr ? getLocalArea(about, about->getLocalBounds()) : all;
    card->setTopLeftPosition(juce::jlimit(all.getX(), juce::jmax(all.getX(), all.getRight() - card->getWidth()), of.getCentreX() - card->getWidth() / 2),
                             juce::jlimit(all.getY(), juce::jmax(all.getY(), all.getBottom() - card->getHeight()), of.getCentreY() - card->getHeight() / 2));
}
void Ask::paint(juce::Graphics& g) { g.fillAll(col(Role::bg).withAlpha(0.45f)); }   // (what is behind waits)
Ask* Ask::open(juce::Component& ov, const juce::String& title, const juce::String& say, const juce::StringArray& answers, std::function<void(int)> then)
{
    Menu::shut();
    if (open_ != nullptr) open_->done((int) open_->card->answers.size() - 1);
    open_.reset(new Ask(ov, title, say, answers));
    open_->then = std::move(then);
    open_->resized();
    return open_.get();
}
Ask* Ask::name(juce::Component& ov, const juce::String& title, const juce::String& now, int most, std::function<void(juce::String)> then)
{
    Menu::shut();
    if (open_ != nullptr) open_->done((int) open_->card->answers.size() - 1);
    open_.reset(new Ask(ov, title, {}, { "OK", "CANCEL" }));
    auto* a = open_.get();
    a->named = std::move(then);
    a->card->field = std::make_unique<juce::TextEditor>();
    auto& f = *a->card->field;
    f.setInputRestrictions(most);
    dress(f, 16.0f);
    f.setText(now, false);
    f.onReturnKey = [a] { a->done(0); };
    f.onEscapeKey = [a] { a->done(1); };
    a->card->addAndMakeVisible(f);
    a->resized();
    f.selectAll();
    f.grabKeyboardFocus();
    return a;
}
Ask* Ask::now() { return open_.get(); }
void Ask::shut() { auto me = std::move(open_); }
void Ask::done(int i)
{
    auto me = std::move(open_);
    auto f = std::move(then);
    auto n = std::move(named);
    const auto s = card->field != nullptr ? card->field->getText().trim() : juce::String();
    const bool there = about != nullptr;
    me.reset();
    if (! there) return;                 // (what it was about is gone, and what it would have done with it)
    if (f) f(i);
    if (n && i == 0 && s.isNotEmpty()) n(s);
}
void Ask::parentHierarchyChanged()
{
    if (getParentComponent() == nullptr) juce::MessageManager::callAsync([s = juce::Component::SafePointer<Ask>(this)] { if (s != nullptr && s == open_.get()) open_.reset(); });
}
void Ask::mouseDown(const juce::MouseEvent&) { done(card->answers.size() - 1); }
bool Ask::keyPressed(const juce::KeyPress& k)
{
    const int n = card->answers.size(), c = k.getKeyCode();
    if (c == juce::KeyPress::escapeKey) { done(n - 1); return true; }
    if (c == juce::KeyPress::returnKey || c == juce::KeyPress::spaceKey) { done(card->focusAt); return true; }
    if (c == juce::KeyPress::rightKey || c == juce::KeyPress::tabKey || c == juce::KeyPress::leftKey) {
        const bool back = c == juce::KeyPress::leftKey || (c == juce::KeyPress::tabKey && k.getModifiers().isShiftDown());
        card->focusAt = (card->focusAt + (back ? n - 1 : 1)) % n;
        card->repaint();
        return true;
    }
    return true;                         // (no key plays a note under a question)
}
juce::Rectangle<int> Ask::answer(int i) const { return card->cells[(size_t) i].translated(card->getX(), card->getY()); }
std::unique_ptr<juce::AccessibilityHandler> Ask::createAccessibilityHandler() { return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::dialogWindow); }
} // namespace win
