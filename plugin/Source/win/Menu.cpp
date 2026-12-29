// Menu.h says what this is
#include "Menu.h"
#include "Help.h"

namespace win
{
static std::unique_ptr<Menu> open_;

struct Menu::Box : juce::Component
{
    static constexpr int ROW = 23, PAD = 5, HEAD = 26, TITLE = 22;
    Menu& m;
    std::vector<Item> items, head;
    juce::String title;
    juce::Rectangle<int> from;           // what it hangs under, or beside (a branch), in the root
    int cols = 1, rows = 1, colW = 100, seen = 0, least = 0, asked = 0;   // rows: of a column; seen: those in sight
    int lit = NONE, scroll = 0, depth = 0, branchOf = -1;
    bool pressed = false, plain = true;  // (plain: lines all alike, they can stand in columns)
    std::vector<int> ys;                 // (one column: where each begins, the last its end)
    static constexpr int NONE = 100000;

    explicit Box(Menu& mm) : m(mm) { setName("menu"); setOpaque(true); setMouseClickGrabsKeyboardFocus(false); }
    int topH() const { return PAD + (title.isEmpty() ? 0 : TITLE) + (head.empty() ? 0 : HEAD + 4); }
    int wide(const Item& i) const
    {
        const float r = i.right.isEmpty() ? 0.0f : width(i.right, 13.0f, Medium) + 16.0f;
        return juce::roundToInt(std::ceil(width(i.text, 14.0f, i.on ? Bold : Semi) + r)) + 20 + (branch(i) ? 14 : 0);
    }
    static bool branch(const Item& i) { return ! i.sub.empty() || i.later != nullptr; }
    void lay()
    {
        auto all = m.getLocalBounds().reduced(4);
        if (m.help != nullptr && m.help->isShowing())   // (the foot stays in sight: it says what the line under the hand is)
            if (const int y = m.getLocalPoint(m.help, juce::Point<int>()).y; y > all.getHeight() / 2) all.setBottom(juce::jmin(all.getBottom(), y - 2));
        colW = 30;
        plain = true;
        for (auto& i : items) { colW = juce::jmax(colW, wide(i)); plain = plain && ! i.rule && ! i.title && ! branch(i); }
        const int n = (int) items.size(), room = juce::jmax(3, (all.getHeight() - topH() - PAD - 2) / ROW);
        cols = 1, rows = n;
        if (plain && (asked > 1 || n > 18 || n > room)) {
            if (asked > 1) cols = asked, rows = (n + cols - 1) / cols;
            else {
                for (rows = juce::jmin(16, room);; rows += 2) {
                    rows = juce::jmin(rows, room);
                    cols = (n + rows - 1) / rows;
                    if (cols * colW + 2 * PAD <= all.getWidth() || rows == room) break;
                }
                if (cols * colW + 2 * PAD > all.getWidth()) cols = juce::jmax(1, (all.getWidth() - 2 * PAD - 4) / colW), rows = (n + cols - 1) / cols;
            }
        }
        ys.clear();
        int y = 0;
        if (cols == 1) { for (auto& i : items) { if (i.rule) y += 7; ys.push_back(y); y += ROW; } ys.push_back(y); } else y = rows * ROW;
        int headW = 0;
        for (auto& h : head) headW += juce::roundToInt(width(h.text, 13.0f, Bold)) + 22;
        const int w0 = juce::jmax(least, headW + 2 * PAD, title.isEmpty() ? 0 : juce::roundToInt(width(title, 13.0f, Semi)) + 24);
        const int h = juce::jmin(y + topH() + PAD, all.getHeight());
        seen = h - topH() - PAD;         // (pixels of lines in sight)
        const bool bar = y > seen;
        int w = cols * colW + 2 * PAD + (bar ? 6 : 0);
        if (w < w0) { colW += (w0 - w) / cols; w = w0; }
        w = juce::jmin(w, all.getWidth());
        // under what it is of; above when there is more room there; a branch beside its line
        int x = depth > 0 ? from.getRight() - 2 : from.getX(), top = depth > 0 ? from.getY() - PAD : from.getBottom() + 2;
        if (depth > 0 && x + w > all.getRight()) x = from.getX() - w + 2;
        if (depth == 0 && top + h > all.getBottom() && from.getY() - 2 - h >= all.getY()) top = from.getY() - 2 - h;
        setBounds(juce::jlimit(all.getX(), juce::jmax(all.getX(), all.getRight() - w), x), juce::jlimit(all.getY(), juce::jmax(all.getY(), all.getBottom() - h), top), w, h);
        full = y;
        scroll = juce::jlimit(0, juce::jmax(0, full - seen), scroll);
    }
    int full = 0;
    juce::Rectangle<int> cell(int i) const   // (in the box, as scrolled)
    {
        if (i < 0) {
            int x = PAD;
            const int k = -1 - i, y = PAD + (title.isEmpty() ? 0 : TITLE), n = (int) head.size(), all = getWidth() - 2 * PAD;
            int sum = 0;
            for (auto& h : head) sum += juce::roundToInt(width(h.text, 13.0f, Bold)) + 20;
            const int more = juce::jmax(0, (all - 2 * (n - 1) - sum) / juce::jmax(1, n));
            for (int j = 0; j < n; ++j) {
                const int w = j + 1 == n ? getWidth() - PAD - x : juce::roundToInt(width(head[(size_t) j].text, 13.0f, Bold)) + 20 + more;
                if (j == k) return { x, y, w, HEAD };
                x += w + 2;
            }
            return {};
        }
        if (cols == 1) return { PAD, topH() + ys[(size_t) i] - scroll, getWidth() - 2 * PAD - (full > seen ? 6 : 0), ROW };
        return { PAD + i / rows * colW, topH() + i % rows * ROW - scroll, colW, ROW };
    }
    int hit(juce::Point<int> p) const
    {
        for (int k = 0; k < (int) head.size(); ++k) if (cell(-1 - k).contains(p)) return -1 - k;
        if (p.y >= topH() && p.y < topH() + seen)
            for (int i = 0; i < (int) items.size(); ++i) if (cell(i).contains(p)) return i;
        return NONE;
    }
    const Item* item(int i) const { return i == NONE ? nullptr : i < 0 ? &head[(size_t) (-1 - i)] : &items[(size_t) i]; }
    void light(int i, bool see = false)
    {
        if (i == lit) return;
        const int was = lit;
        lit = i;
        if (see && i >= 0 && i != NONE) {
            const int y = cell(i).getY() + scroll - topH(), s0 = scroll;
            if (y < scroll) scroll = y; else if (y + ROW > scroll + seen) scroll = y + ROW - seen;
            if (scroll != s0) { repaint(); }
        }
        if (was != NONE) repaint(cell(was));
        if (i != NONE) repaint(cell(i));
        if (m.help != nullptr)
            if (auto* q = item(i)) m.help->over(m, { q->text, q->dim ? q->why : juce::String(), {}, { "ENTER", "PICK IT", "ESC", "SHUT" }, {} });
    }
    void paint(juce::Graphics& g) override
    {
        painted(*this);
        g.fillAll(col(Role::card));
        if (title.isNotEmpty()) text(g, title, { (float) PAD + 5.0f, (float) PAD - 1.0f, (float) getWidth(), (float) TITLE }, 13.0f, Semi, Role::dim);
        for (int k = 0; k < (int) head.size(); ++k) {
            const auto r = cell(-1 - k).toFloat();
            const auto ink = face(g, r, { .on = head[(size_t) k].on, .over = lit == -1 - k, .dim = head[(size_t) k].dim });
            text(g, head[(size_t) k].text, r, 13.0f, Bold, ink, juce::Justification::centred);
        }
        {
            const juce::Graphics::ScopedSaveState keep(g);
            g.reduceClipRegion(0, topH(), getWidth(), seen);
            const auto clip = g.getClipBounds();
            for (int i = 0; i < (int) items.size(); ++i) {
                const auto& q = items[(size_t) i];
                const auto r = cell(i);
                if (q.rule) win::rule(g, (float) r.getX(), (float) r.getY() - 4.0f, (float) r.getWidth(), 1.0f);
                if (! r.intersects(clip)) continue;
                auto f = r.toFloat();
                if (q.title) { text(g, q.text, f.reduced(5.0f, 0.0f), 13.0f, Semi, Role::dim); continue; }
                if (q.on) box(g, f.withTrimmedBottom(1.0f), Role::held, Role::heldLine);
                else if (i == lit && ! q.dim) box(g, f.withTrimmedBottom(1.0f), Role::raised);
                if (q.on && i == lit) box(g, f.withTrimmedBottom(1.0f), Role::N, Role::value);
                f = f.withTrimmedBottom(1.0f).reduced(9.0f, 0.0f);
                text(g, q.text, f, 14.0f, q.on ? Bold : Semi, q.dim ? Role::faint : q.on ? Role::value : q.c);
                if (branch(q)) { icon(g, Icon::more, iconIn(Icon::more, f.withLeft(f.getRight() - 8.0f)), col(Role::dim)); f.removeFromRight(14.0f); }
                if (q.right.isNotEmpty()) text(g, q.right, f, 13.0f, Medium, q.on ? onto(col(Role::mid), col(Role::held)) : col(i == lit ? Role::mid : Role::dim), juce::Justification::centredRight);
            }
        }
        if (full > seen) {
            const float h = juce::jmax(16.0f, (float) seen * (float) seen / (float) full), y = (float) topH() + ((float) seen - h) * (float) scroll / (float) (full - seen);
            g.setColour(col(Role::faint));
            g.fillRect((float) getWidth() - 6.0f, y, 3.0f, h);
        }
        g.setColour(col(Role::heldLine));
        g.drawRect(getLocalBounds(), 1);
    }
    void mouseMove(const juce::MouseEvent& e) override { point(e, false); }
    void mouseDrag(const juce::MouseEvent& e) override { point(e, true); }
    void point(const juce::MouseEvent& e, bool drag, bool again = false)
    {
        // (29 Dec 2026: a list that comes under the pointer at rest opened the branch it was on by itself, and letters typed went into it: once the pointer has gone from
        // where the click was)
        // (.. and ESC shut a branch that came back at once: what is told again of a pointer that hasn't moved, when what is under it changed, isn't a move)
        const auto z = e.getScreenPosition();
        if (! again && ! drag && (m.moved ? z == m.movedTo : z.toFloat().getDistanceFrom(e.source.getLastMouseDownPosition()) < 5.0f)) return;
        m.moved = true, m.movedTo = z;
        const int i = hit(e.getPosition());
        const auto* q = item(i);
        if (q != nullptr && q->title) { light(NONE); return; }
        const bool towards = e.x > lastX && branchOf >= 0 && i != branchOf && e.x - lastX >= std::abs(e.y - lastY);   // (on its way to the open branch, over another line)
        lastX = e.x, lastY = e.y;
        if (towards && ! drag) return;
        if (i != NONE) light(i);         // (beside the lines, the last one stays lit: ENTER takes it)
        if (q != nullptr && i >= 0 && branch(*q) && ! q->dim) { if (branchOf != i) m.branch(*this, i); }
        else if (q != nullptr && i >= 0 && branchOf >= 0) m.branch(*this, -1);
    }
    int lastX = 0, lastY = 0;
    void mouseDown(const juce::MouseEvent&) override { pressed = true; }
    void mouseUp(const juce::MouseEvent& e) override
    {
        const int i = hit(e.getPosition());
        if (! std::exchange(pressed, false) || i == NONE) return;
        m.pick(*this, i);                // (it may be gone after this)
    }
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        const int to = juce::jlimit(0, juce::jmax(0, full - seen), scroll - juce::roundToInt((w.isReversed ? -w.deltaY : w.deltaY) * 240.0f));
        if (to == scroll) return;
        scroll = to;
        repaint();
        point(e, false, true);
    }
    int next(int i, int by) const        // the next line that can be lit
    {
        const int n = (int) items.size();
        for (int k = 0; k < n; ++k) {
            i = (i + by + 2 * n) % n;
            if (! items[(size_t) i].title) return i;
        }
        return NONE;
    }
};

Menu::Menu(juce::Component& in, juce::Rectangle<int> area, MenuAsk a, HelpLine* h) : ask(std::move(a)), from(&in), focus(juce::Component::getCurrentlyFocusedComponent()), help(h)
{
    setName("menu's ground");
    setWantsKeyboardFocus(true);
    auto& fl = floor(in);
    setBounds(fl.getLocalBounds());
    auto b = std::make_unique<Box>(*this);
    b->items = std::move(ask.items);
    b->head = std::move(ask.head);
    b->title = ask.title;
    b->from = fl.getLocalArea(&in, area);
    b->least = juce::jmax(ask.least, area.getWidth() > 20 ? juce::jmin(260, b->from.getWidth()) : 0);   // (260 at most: BASE's list was as wide as its row, 750 and thirteen words, 29 Dec 2026)
    b->asked = ask.columns;
    addAndMakeVisible(*b);
    b->lay();
    for (int i = 0; i < (int) b->items.size(); ++i) if (b->items[(size_t) i].on) { b->light(i, true); break; }
    if (b->lit != Box::NONE && b->full > b->seen) { b->scroll = juce::jlimit(0, b->full - b->seen, b->cell(b->lit).getY() + b->scroll - b->topH() - b->seen / 2); }
    boxes.push_back(std::move(b));
    fl.addAndMakeVisible(*this);
    toFront(false);
    grabKeyboardFocus();
    atEnd([] { open_.reset(); });
}
Menu::~Menu()
{
    if (help != nullptr) help->gone(*this);
    if (hasKeyboardFocus(true) && focus != nullptr && focus->isShowing()) focus->grabKeyboardFocus();
}
Menu* Menu::open(juce::Component& in, juce::Rectangle<int> area, MenuAsk a, HelpLine* h)
{
    shut();
    if (a.items.empty() && a.head.empty()) return nullptr;
    open_.reset(new Menu(in, area, std::move(a), h));
    return open_.get();
}
Menu* Menu::open(juce::Component& u, MenuAsk a, HelpLine* h) { return open(u, u.getLocalBounds(), std::move(a), h); }
Menu* Menu::now() { return open_.get(); }
void Menu::shut() { if (open_ != nullptr) open_->close(); }
void Menu::close()
{
    auto me = std::move(open_);          // (its last line may open another)
    auto f = std::move(ask.gone);
    me.reset();
    if (f) f();
}
void Menu::parentSizeChanged()                     // (the window's size changed under it: it has nothing to hang on any more)
{
    if (! boxes.empty()) juce::MessageManager::callAsync([s = juce::Component::SafePointer<Menu>(this)] { if (s != nullptr && s == open_.get()) shut(); });
}
void Menu::parentHierarchyChanged()
{
    if (getParentComponent() == nullptr) juce::MessageManager::callAsync([s = juce::Component::SafePointer<Menu>(this)] { if (s != nullptr && s == open_.get()) open_.reset(); });
}
void Menu::mouseDown(const juce::MouseEvent&) { shut(); }

void Menu::branch(Box& b, int i)
{
    while ((int) boxes.size() > b.depth + 1) boxes.pop_back();
    b.branchOf = i;
    if (i < 0) return;
    if (from == nullptr) {               // (29 Dec 2026: whoever opened it is gone, and what makes the branch with it: the list goes too)
        b.branchOf = -1;
        juce::MessageManager::callAsync([s = juce::Component::SafePointer<Menu>(this)] { if (s != nullptr && s == open_.get()) shut(); });
        return;
    }
    auto& q = b.items[(size_t) i];
    if (q.sub.empty() && q.later) q.sub = q.later();
    if (q.sub.empty()) { b.branchOf = -1; return; }
    auto k = std::make_unique<Box>(*this);
    k->items = q.sub;
    k->depth = b.depth + 1;
    k->from = b.cell(i).translated(b.getX(), b.getY());
    addAndMakeVisible(*k);
    k->lay();
    boxes.push_back(std::move(k));
}
void Menu::pick(Box& b, int i)
{
    const auto* q = b.item(i);
    if (q == nullptr || q->title) return;
    if (q->dim) { if (help != nullptr) help->say(q->why.isNotEmpty() ? q->why : q->text + ": NOT NOW"); return; }
    if (i >= 0 && Box::branch(*q)) { if (b.branchOf != i) branch(b, i); return; }
    auto act = q->act;
    const auto who = from;
    shut();
    if (act && who != nullptr) act();    // (whoever asked is gone: its acts with it)
}
bool Menu::keyPressed(const juce::KeyPress& k)
{
    Box& b = *boxes.back();
    const int c = k.getKeyCode();
    auto to = [&](int i) { if (i != Box::NONE) { b.light(i, true); if (auto* q = b.item(i)) juce::AccessibilityHandler::postAnnouncement(q->text, juce::AccessibilityHandler::AnnouncementPriority::medium); } };
    const int n = (int) b.items.size(), i = b.lit;
    const bool onHead = i < 0 && ! b.head.empty(), line = i >= 0 && i != Box::NONE;
    if (c == juce::KeyPress::escapeKey) { if (b.depth > 0) branch(*boxes[(size_t) b.depth - 1], -1); else shut(); return true; }
    if (c == juce::KeyPress::returnKey) { if (i != Box::NONE) pick(b, i); return true; }
    if (c == juce::KeyPress::downKey) { if (n > 0) to(line ? b.next(i, 1) : b.next(-1, 1)); return true; }
    if (c == juce::KeyPress::upKey) { if (line && i == b.next(-1, 1) && ! b.head.empty()) to(-1); else if (n > 0) to(line ? b.next(i, -1) : b.next(0, -1)); return true; }
    if (c == juce::KeyPress::homeKey && n > 0) { to(b.next(-1, 1)); return true; }
    if (c == juce::KeyPress::endKey && n > 0) { to(b.next(0, -1)); return true; }
    if (c == juce::KeyPress::pageDownKey || c == juce::KeyPress::pageUpKey) { if (line) to(juce::jlimit(0, n - 1, i + (c == juce::KeyPress::pageDownKey ? 10 : -10))); return true; }
    if (c == juce::KeyPress::rightKey || c == juce::KeyPress::leftKey) {
        const int by = c == juce::KeyPress::rightKey ? 1 : -1;
        if (onHead) to(juce::jlimit(-(int) b.head.size(), -1, i - by));
        else if (line && by > 0 && Box::branch(b.items[(size_t) i]) && ! b.items[(size_t) i].dim) { branch(b, i); if (boxes.back().get() != &b) boxes.back()->light(boxes.back()->next(-1, 1), true); }
        else if (by < 0 && b.depth > 0) branch(*boxes[(size_t) b.depth - 1], -1);
        else if (line && b.cols > 1 && i + by * b.rows >= 0 && i + by * b.rows < n) to(i + by * b.rows);
        return true;
    }
    if (const auto ch = k.getTextCharacter(); ch >= 32 && ch != 127 && ! k.getModifiers().isCommandDown()) {
        const double t = juce::Time::getMillisecondCounterHiRes();
        if (t - lettersAt > 1200.0) letters = {};
        lettersAt = t;
        letters += juce::String::charToString(ch).toUpperCase();
        int at = -1;
        for (int j = 0; j < n && at < 0; ++j) if (! b.items[(size_t) j].title && b.items[(size_t) j].text.startsWithIgnoreCase(letters)) at = j;
        if (b.depth == 0 && ask.typed && (at < 0 || juce::String("0123456789+-.,").containsChar(letters[0]))) if (const int q = ask.typed(letters); q >= 0 && q < n) at = q;
        if (at >= 0) to(at); else if (help != nullptr) help->say("NOTHING HERE BEGINS WITH " + letters, Tone::Said, 1500);
        return true;
    }
    return k != juce::KeyPress::tabKey;  // (the keys are the list's while it is open: none plays a note)
}
juce::Rectangle<int> Menu::line(int i) const { const auto& b = *boxes.back(); return b.item(i) == nullptr ? juce::Rectangle<int>() : b.cell(i).translated(b.getX(), b.getY()); }
int Menu::lit() const { return boxes.back()->lit; }
int Menu::size() const { return (int) boxes.back()->items.size(); }
juce::String Menu::textOf(int i) const { const auto& b = *boxes.back(); return i >= 0 && i < (int) b.items.size() ? b.items[(size_t) i].text : juce::String(); }
std::unique_ptr<juce::AccessibilityHandler> Menu::createAccessibilityHandler() { return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::popupMenu); }
} // namespace win
