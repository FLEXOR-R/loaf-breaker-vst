// MainMenu.h says what this is
#include "MainMenu.h"
#include "Clear.h"
#include "Help.h"
#include "Sheets.h"
#include "Shelf.h"
#include "TopBar.h"
#include "Wave.h"
#include "../About.h"
#include "../HostTable.h"
#include "../KeyMap.h"
#include "../Library.h"

namespace win
{
using P = LoafBreakerProcessor;

// ---- a page at the sound's place: its name, a CLOSE, what it has ----
class Page : public juce::Component
{
public:
    Page(Main& mm, const juce::String& t) : m(mm), c(mm.ctx()), title(t), board(mm.ctx(), *this)
    {
        setName("page");
        shut = &board.add<Button>(Icon::close, "CLOSE", [q = juce::Component::SafePointer<Main>(&mm)] { if (q != nullptr) q->back(); });
        shut->help = { "CLOSE", "Back to the sound that was in hand.", {}, { "ESC", "THE SAME" }, {} };
    }
    void paint(juce::Graphics& g) override
    {
        painted(*this);
        const auto r = getLocalBounds().toFloat();
        const float e = run(g, r.withHeight((float) TOP).withTrimmedLeft(12.0f), { { title, 20.0f, Bold, Role::ink } });
        const float room = (float) left - e - 20.0f;
        text(g, fit(say, room, 14.0f, Medium), { e + 16.0f, 0.0f, room, (float) TOP }, 14.0f, Medium, Role::mid);
        rule(g, 8.0f, (float) TOP, r.getWidth() - 16.0f, 1.0f);
        body(g, getLocalBounds().withTrimmedTop(TOP + 6).reduced(12, 0));
    }
    void resized() override
    {
        int right = getWidth() - 6;
        auto put = [&](Button* b) { const int w = b->wantedWidth(); right -= w; b->setBounds(right, 5, w, TOP - 10); right -= 4; };
        put(shut);
        for (auto* b : tops) put(b);
        left = right;
        lay(getLocalBounds().withTrimmedTop(TOP + 6).reduced(12, 0));
    }
protected:
    virtual void body(juce::Graphics&, juce::Rectangle<int>) {}
    virtual void lay(juce::Rectangle<int>) {}
    static constexpr int TOP = 36;
    Main& m;
    Ctx& c;
    juce::String title;
    juce::StringArray say { "" };
    int left = 100;
    Button* shut;
    std::vector<Button*> tops;
    Board board;
};

// ---- ABOUT, WHAT'S NEW: lines, some of them links ----
class Words : public Page
{
public:
    struct Line { juce::String text, link; Role c = Role::ink; float size = 15.0f; int weight = Medium; float gap = 0.0f; };
    Words(Main& mm, const juce::String& t, std::vector<Line> l, int across = 1) : Page(mm, t), all(std::move(l)), columns(across)
    {
        setName("words");
        for (auto& q : all) {
            Button* b = nullptr;
            if (q.link.isNotEmpty()) {
                b = &board.add<Button>(q.text, [to = q.link] { juce::URL(to).launchInDefaultBrowser(); });
                b->help.name = q.text, b->help.sentence = "It opens in your browser.", b->help.value = q.link.fromFirstOccurrenceOf("//", false, false);
                b->size = 14.0f;
            }
            links.push_back(b);
        }
    }
    void top(const juce::String& w, const char* s, std::function<void()> f) { auto& b = board.add<Button>(w, std::move(f)); b.help.name = w, b.help.sentence = s; tops.push_back(&b); }
protected:
    std::vector<Line> all;
    std::vector<Button*> links;
    std::vector<std::pair<juce::Rectangle<float>, juce::String>> laid;
    std::vector<size_t> of;
    int columns, off = 0, tall = 0;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& w) override
    {
        const int h = getHeight() - TOP - 6, o = juce::jlimit(0, juce::jmax(0, tall - h), off - juce::roundToInt(w.deltaY * 160.0f));
        if (o != off) off = o, resized(), repaint();
    }
    // (29 Dec 2026: in a small window the last of it was under the edge, and nothing said so: its lines closer, then the wheel and a bar)
    void lay(juce::Rectangle<int> r) override
    {
        for (less = 0.0f; less < 2.5f; less += 1.0f) { put(r); if (tall <= r.getHeight()) break; }
        less = juce::jmin(less, 2.0f);
        if (tall <= r.getHeight()) { off = 0; return; }
        off = juce::jlimit(0, tall - r.getHeight(), off);
        for (auto& q : laid) q.first.translate(0.0f, (float) -off);
        for (auto* b : links) if (b != nullptr) { b->setTopLeftPosition(b->getX(), b->getY() - off); b->setVisible(b->getY() >= r.getY() - 2 && b->getBottom() <= r.getBottom() + 2); }
    }
    float less = 0.0f;
    float sizeOf(size_t i) const { return juce::jmax(13.0f, all[i].size - less); }
    void put(juce::Rectangle<int> r)
    {
        laid.clear(), of.clear(), tall = 0;
        const int n = columns;
        const float cw = (float) (r.getWidth() - 24 * (n - 1)) / (float) n, more = 5.0f - less;
        // (their heights first, so that the columns end about together)
        float whole = 0.0f;
        std::vector<juce::StringArray> cut;
        auto tallOf = [&](size_t i) { return links[i] != nullptr ? 28.0f : (float) cut[i].size() * (sizeOf(i) + more); };
        for (size_t i = 0; i < all.size(); ++i) { cut.push_back(lines(all[i].text, cw, sizeOf(i), all[i].weight, 5)); whole += all[i].gap + tallOf(i); }
        float x = (float) r.getX(), y = (float) r.getY();
        const float turn = (float) r.getY() + juce::jmax(whole / (float) n + 20.0f, juce::jmin((float) r.getHeight(), whole / (float) n + 60.0f));
        int at = 0;
        for (size_t i = 0; i < all.size(); ++i) {
            const float h = tallOf(i), after = all[i].weight == Bold && i > 0 && i + 1 < all.size() ? tallOf(i + 1) : 0.0f;   // (a title goes with what it is the title of)
            if (y + h + after > turn && at < n - 1 && y > (float) r.getY()) { ++at; x += cw + 24.0f; y = (float) r.getY(); }
            if (y > (float) r.getY()) y += all[i].gap;
            if (links[i] != nullptr) { links[i]->setBounds(juce::roundToInt(x), juce::roundToInt(y) + 1, juce::jmin((int) cw, links[i]->wantedWidth() + 6), 24); links[i]->setVisible(true); y += 28.0f; }
            else for (auto& s : cut[i]) { laid.push_back({ { x, y, cw, sizeOf(i) + more }, s }); of.push_back(i); y += sizeOf(i) + more; }
            tall = juce::jmax(tall, juce::roundToInt(std::ceil(y)) - r.getY());
        }
    }
    void body(juce::Graphics& g, juce::Rectangle<int> r) override
    {
        for (size_t i = 0; i < laid.size(); ++i) if (const auto& q = laid[i].first; q.getY() >= (float) r.getY() - 2.0f && q.getBottom() <= (float) r.getBottom() + 4.0f) text(g, laid[i].second, q, sizeOf(of[i]), all[of[i]].weight, all[of[i]].c);
        if (tall <= r.getHeight()) return;
        const float H = (float) r.getHeight(), h = juce::jmax(20.0f, H * H / (float) tall);
        g.setColour(col(Role::dim));
        g.fillRoundedRectangle((float) getWidth() - 8.0f, (float) r.getY() + (H - h) * (float) off / (float) (tall - r.getHeight()), 4.0f, h, 2.0f);
    }
};

juce::String MainMenu::report(LoafBreakerProcessor& p)
{
    auto s = about::report(p.wrapperType);
    if (p.coreError().isNotEmpty()) s << "\n" << p.coreError();
    return s;
}
void MainMenu::about(Main& m)
{
    std::vector<Words::Line> l { { about::whole(), {}, Role::ink, 17.0f, Bold, 0.0f } };
    if (about::firmware().isNotEmpty()) l.push_back({ about::firmware() + ".", {}, Role::mid });
    float gap = 8.0f;
    for (auto& q : about::credits()) { l.push_back({ q.text, {}, Role::ink, 15.0f, Medium, gap }); gap = 2.0f; }
    gap = 10.0f;
    for (auto& q : about::links()) { l.push_back({ q.text, q.link, Role::ink, 15.0f, Semi, gap }); gap = 0.0f; }
    auto w = std::make_unique<Words>(m, "ABOUT", std::move(l), m.getWidth() < 1160 ? 2 : 2);
    const auto q = juce::Component::SafePointer<Main>(&m);
    w->top("COPY WHAT I HAVE", "Which version, which DAW, which computer: to paste in a message when something is wrong.", [q] { if (q != nullptr) { juce::SystemClipboard::copyTextToClipboard(report(q->ctx().proc)); q->say("COPIED: PASTE IT IN YOUR MESSAGE", Tone::Good); } });
    if (const auto f = about::licences(); f != juce::File()) w->top("ALL THE LICENCES", "Of everything that is inside, in full.", [f] { f.startAsProcess(); });
    w->top("WHAT'S NEW", "What changed in this version.", [q] { if (q != nullptr) juce::MessageManager::callAsync([q] { if (q != nullptr) news(*q); }); });
    m.page(std::move(w));
}
void MainMenu::news(Main& m)
{
    auto t = [](const char* a, const char* b) { return std::pair<const char*, const char*>(a, b); };
    std::vector<Words::Line> l;
    for (auto& [a, b] : { t("ONE WINDOW", "The sound in hand on top, the pattern under it, the keys at the foot. Click a sound's name in the lanes: its list, its picture and its settings come."),
                          t("PULL IT ON THE PICTURE", "The kick's handles, the EQs, the duck, the slices: what you see is what you turn."),
                          t("THE PATTERN BY HAND", "Click, draw, frame steps; HITS and ROTATE; four bars; a pattern carried onto another is copied there, carried into the chain it is played after the others."),
                          t("YOUR LIBRARY", "Kicks, drums, patterns and breaks kept as files, found by word or by tag, heard in the beat before they are taken."),
                          t("YOUR OWN BREAKS", "Drop a sound on the list: its tempo and its bars are found, you put its first beat right."),
                          t("YOUR FM-1", "What changed on each side, piece by piece, both ways. It is read again after a send, and what it had is always kept."),
                          t("INTO YOUR DAW", "Pull AUDIO or MIDI out of the window. Its main settings are automated by name."),
                          t("UNDO", "Every act, by its name; the right button shows the list. A and B are two versions of the whole."),
                          t("THE WINDOW OF BEFORE", "It is still there: MENU, THE WINDOW OF BEFORE. Your projects open the same in both.") }) {
        l.push_back({ a, {}, Role::ink, 15.0f, Bold, 8.0f });
        l.push_back({ b, {}, Role::mid, 15.0f, Medium, 0.0f });
    }
    m.page(std::make_unique<Words>(m, "WHAT'S NEW", std::move(l), m.getWidth() < 1160 ? 3 : 3));
}

// ---- the computer's keys ----
class KeysOf : public Page
{
public:
    explicit KeysOf(Main& mm) : Page(mm, "THE COMPUTER'S KEYS")
    {
        setName("computer's keys");
        say = { "Click one, press its key. The right button: none.", "Click one, press its key." };
        setWantsKeyboardFocus(true);
        auto& d = board.add<Button>("AS THEY CAME", [this] { KeyMap::get().defaults(); fresh(); });
        d.help = { "AS THEY CAME", "All the keys as on the first day.", {}, {}, {} };
        tops.push_back(&d);
        const auto& a = KeyMap::get().actions();
        for (size_t i = 0; i < a.size(); ++i) {
            const auto& k = a[i];
            const bool in = k.kind == KeyAction::White || k.kind == KeyAction::Black || (k.kind == KeyAction::Turn && k.index >= KeyAction::Tempo)
                            || (k.kind == KeyAction::Button && (k.index == LB_PLAY || k.index == LB_SEL || k.index == LB_REC || k.index == LB_SAVE || k.index == LB_OCTDN || k.index == LB_OCTUP))
                            || (k.kind == KeyAction::Nav && (k.index == KeyAction::NavAB || k.index == KeyAction::NavBreaks || k.index == KeyAction::NavPlaylist || k.index == KeyAction::NavManager || k.index == KeyAction::NavKeys || k.index == KeyAction::NavFull));
            if (! in) continue;
            auto& b = board.add<Button>("-", [this, n = (int) i] { learning = learning == n ? -1 : n; fresh(); grabKeyboardFocus(); });
            b.acts = [this, n = (int) i] { MenuAsk q; q.items.push_back({ .text = "NO KEY", .act = [this, n] { KeyMap::get().clear(n); fresh(); } }); return q; };
            b.help = { label((int) i), keyWords("Click, then press the key you want, with SHIFT, CTRL or ALT if you like."), {}, {}, {} };
            which.push_back((int) i), keys.push_back(&b);
        }
        fresh();
    }
    static juce::String label(int i)
    {
        const auto& k = KeyMap::get().actions()[(size_t) i];
        if (k.kind == KeyAction::Black) return "BLACK KEY " + juce::String(k.index + 1);
        if (k.kind == KeyAction::White) return "WHITE KEY " + juce::String(k.index + 1);
        if (k.kind == KeyAction::Nav && k.index == KeyAction::NavManager) return "THE FM-1";
        if (k.kind == KeyAction::Nav && k.index == KeyAction::NavKeys) return "THIS PAGE";
        if (k.kind == KeyAction::Nav && k.index == KeyAction::NavBreaks) return "FIND A BREAK";
        if (k.kind == KeyAction::Turn && k.index == KeyAction::BreakStep) return k.dir > 0 ? "NEXT BREAK" : "PREVIOUS BREAK";
        if (k.kind == KeyAction::Button) return k.index == LB_PLAY ? "PLAY" : k.index == LB_SEL ? "SEL, HELD" : k.index == LB_REC ? "REC, HELD" : k.index == LB_SAVE ? "SAVE" : k.index == LB_OCTDN ? "OCT -" : "OCT +";
        return k.label;
    }
    void fresh()
    {
        for (size_t i = 0; i < keys.size(); ++i) { keys[i]->set(which[i] == learning ? "PRESS IT" : KeyMap::keyName(KeyMap::get().keyOf(which[i]))); keys[i]->on(which[i] == learning); }
        m.repaint();
        repaint();
    }
    bool keyPressed(const juce::KeyPress& k) override
    {
        if (learning < 0) return false;
        if (! k.isKeyCode(juce::KeyPress::escapeKey)) KeyMap::get().assign(learning, k);
        learning = -1;
        fresh();
        return true;
    }
protected:
    void lay(juce::Rectangle<int> r) override
    {
        const int n = r.getWidth() >= 1100 ? 5 : 4;
        const int per = ((int) keys.size() + n - 1) / n, h = juce::jlimit(18, 28, (r.getHeight() - 26) / juce::jmax(1, per));
        w = (r.getWidth() - (n - 1) * 18) / n;
        at.clear();
        for (int i = 0; i < (int) keys.size(); ++i) {
            const juce::Rectangle<int> q(r.getX() + i / per * (w + 18), r.getY() + i % per * h, w, h - 2);
            at.push_back(q);
            keys[(size_t) i]->setBounds(q.withTrimmedLeft(w - 82));
            keys[(size_t) i]->size = 14.0f;
        }
    }
    void body(juce::Graphics& g, juce::Rectangle<int> r) override
    {
        for (size_t i = 0; i < at.size(); ++i) text(g, label(which[i]), at[i].toFloat(), 14.0f, Medium, which[i] == learning ? Role::ink : Role::mid);
        text(g, fit({ keyWords("Always there: CTRL Z, Y, C, V, X, A, F; the arrows, ENTER, ESC; F1 the help. Some DAWs keep SPACE, or all of them, for themselves: this window can't take them back."),
                      "Some DAWs keep SPACE for themselves: this window can't take it back." }, (float) r.getWidth(), 14.0f, Medium), r.removeFromBottom(24).toFloat(), 14.0f, Medium, Role::dim);
    }
private:
    std::vector<int> which;
    std::vector<Button*> keys;
    std::vector<juce::Rectangle<int>> at;
    int learning = -1, w = 200;
};
void MainMenu::keys(Main& m) { m.page(std::make_unique<KeysOf>(m)); }

// ---- the DAW ----
class DawPage : public Page
{
public:
    explicit DawPage(Main& mm) : Page(mm, "THE DAW")
    {
        setName("the daw");
        auto& p = c.proc;
        const bool alone = p.wrapperType == juce::AudioProcessor::wrapperType_Standalone;
        say = { alone ? "Opened alone, none of this is needed. In a DAW it is." : "What it automates, what it hears apart, what goes in and out.", "" };
        juce::StringArray n { "NONE" };
        n.addArray(p.skNames);
        for (int i = 0; i < P::NMACRO; ++i) {
            auto v = own("MACRO " + juce::String(i + 1), n, [&p, i] { return juce::jlimit(0, p.skNames.size(), p.macroFn[i].load() + 1); }, [&p, i](int k) { p.setMacro(i, k - 1); }, 0);
            v->says = "The DAW's MACRO " + juce::String(i + 1) + " turns this.";
            macros[i] = &board.add<Pick>(v, Pick::Plain);
        }
        source = &board.add<Pick>(tempoFrom(c), Pick::Plain);
        for (int k = 0; k < 4; ++k) if (auto v = knob(c, XModel::ad(3, 3, 0), k)) midi[k] = &board.add<Pick>(v, Pick::Plain);
    }
protected:
    Pick *macros[P::NMACRO] {}, *source, *midi[4] {};
    juce::Rectangle<int> names, outs;
    int col = 200;
    void lay(juce::Rectangle<int> r) override
    {
        col = juce::jlimit(170, 260, r.getWidth() / 5);
        const int h = juce::jlimit(20, 26, (r.getHeight() - 24) / 9);
        for (int i = 0; i < P::NMACRO; ++i) macros[i]->setBounds(r.getX(), r.getY() + 24 + i * h, col, h - 1);
        const int x2 = r.getX() + col + 24;
        source->setBounds(x2, r.getY() + 24, col, h - 1);
        for (int i = 0; i < 4; ++i) if (midi[i] != nullptr) midi[i]->setBounds(x2, r.getY() + 24 + (i + 1) * h, col, h - 1);
        outs = { x2, r.getY() + 24 + 5 * h + 8, col, r.getHeight() - 32 - 5 * h };
        names = r.withTrimmedLeft(2 * (col + 24));
    }
    void body(juce::Graphics& g, juce::Rectangle<int> r) override
    {
        auto head = [&](const juce::String& s, int x, int y, int w) { text(g, s, { (float) x, (float) y, (float) w, 20.0f }, 14.0f, Bold, Role::ink); };
        head("THE EIGHT MACROS", r.getX(), r.getY(), col);
        head("TEMPO, CLOCK, NOTES", r.getX() + col + 24, r.getY(), col);
        head(fit({ "AUTOMATED BY NAME, WITHOUT A MACRO", "AUTOMATED BY NAME" }, (float) names.getWidth(), 14.0f, Bold), names.getX(), r.getY(), names.getWidth());
        auto o = outs;
        if (o.getHeight() >= 40) {
            head("ITS FOUR OUTPUTS", o.getX(), o.getY(), col);
            o.removeFromTop(22);
            for (auto& l : lines("1 all of it, 2 the kick, 3 the drums, 4 the break. The last three are switched on in the DAW.", (float) col, 14.0f, Medium, o.getHeight() / 18)) text(g, l, o.removeFromTop(18).toFloat(), 14.0f, Medium, Role::mid);
        }
        const int all = (int) std::size(host::TABLE), room = juce::jmax(1, (r.getHeight() - 24) / 15), n = juce::jlimit(1, juce::jmax(1, names.getWidth() / 112), juce::jmax(names.getWidth() / 160, (all + room - 1) / room)), per = (all + n - 1) / n, h = juce::jlimit(15, 20, (r.getHeight() - 24) / juce::jmax(1, per));
        if (per > room) {                    // (a small window: one after the other, so that all are read; 29 Dec 2026: half of them were under the edge)
            juce::StringArray a;
            for (auto& t : host::TABLE) a.add(shortened(t.name, 0.0f).replaceCharacter(' ', '_'));
            float y = (float) r.getY() + 23.0f;
            for (auto& l : lines(a.joinIntoString(", "), (float) names.getWidth(), 13.0f, Medium, 99)) text(g, l.replaceCharacter('_', ' '), { (float) names.getX(), y, (float) names.getWidth(), 15.0f }, 13.0f, Medium, Role::mid), y += 15.0f;
            return;
        }
        for (int i = 0; i < all; ++i)
            text(g, shortened(host::TABLE[i].name, (float) (names.getWidth() / n) - 8.0f), { (float) (names.getX() + i / per * names.getWidth() / n), (float) (r.getY() + 24 + i % per * h), (float) (names.getWidth() / n) - 8.0f, (float) h }, 13.0f, Medium, Role::mid);
    }
    static juce::String shortened(const juce::String& s, float w) { return fit({ s, s.replace("RELEASE", "REL").replace("FILTER", "FILT").replace("LEVEL", "LEV") }, w, 13.0f, Medium); }
};
void MainMenu::daw(Main& m) { m.page(std::make_unique<DawPage>(m)); }

// ---- what an older save has, and no new sound uses ----
std::vector<XModel::Ad> MainMenu::watched() { return { XModel::ad(4, 1), XModel::ad(3, 1) }; }
static const std::vector<std::pair<XModel::Ad, int>>& oldOnes()
{
    static const std::vector<std::pair<XModel::Ad, int>> v { { XModel::ad(4, 1), 1 }, { XModel::ad(4, 1), 2 }, { XModel::ad(3, 1), 0 }, { XModel::ad(3, 1), 1 }, { XModel::ad(3, 1), 2 }, { XModel::ad(3, 1), 3 } };
    return v;
}
bool MainMenu::hasOld(XModel& x)
{
    // (each apart: SWING, the KICK SWITCH; the generator when it is on)
    for (size_t i = 0; i < 3; ++i) {
        const auto& [a, k] = oldOnes()[i];
        const auto v = x.val(a, k).trim(), s = x.startVal(a, k).trim();
        if (x.state(a, k) != 3 && s.isNotEmpty() && v.isNotEmpty() && v != s) return true;
    }
    return false;
}
class OldPage : public Page
{
public:
    explicit OldPage(Main& mm) : Page(mm, "OLD SAVES")
    {
        setName("old saves");
        say = { "What this project keeps from an older version. A double click puts one back as it comes.", "" };
        for (auto& [a, k] : oldOnes()) if (c.x.state(a, k) != 3) {
            const bool turn = &k == &oldOnes()[1].second;        // (the KICK SWITCH: a longer name than a dial has beside it)
            ds.push_back(&board.add<Dial>(knob(c, a, k))), ds.back()->named = true;   // (29 Dec 2026: six dials and no word for them)
            if (turn) ds.back()->names = { "KICK SWITCH", "SWITCH" };
        }
    }
protected:
    std::vector<Dial*> ds;
    void lay(juce::Rectangle<int> r) override { const int w = juce::jmin(150, r.getWidth() / juce::jmax(1, (int) ds.size())); for (size_t i = 0; i < ds.size(); ++i) ds[i]->setBounds(r.getX() + (int) i * w, r.getY() + 8, w - 10, w < 150 ? 46 : 64); }
};
void MainMenu::oldSaves(Main& m) { m.page(std::make_unique<OldPage>(m)); }

// ---- the menu ----
// (what opens a page: in the window of one view itself; from the clear one, over there, until its own screens are built)
static void there(Main& w, const char*, std::function<void(Main&)> f) { f(w); }
static void there(clear::Window& w, const char* what, std::function<void(Main&)> f) { w.today(what, std::move(f)); }
template <class W> MenuAsk MainMenu::all(W& m)
{
    constexpr bool isClear = std::is_same_v<W, clear::Window>;
    const auto q = juce::Component::SafePointer<W>(&m);
    auto& p = m.proc;
    auto at = [q](std::function<void(W&)> f) { return [q, f] { if (q != nullptr) f(*q); }; };
    auto sub = [](const char* n, std::vector<Item> v, bool rule = false) { Item i; i.text = n, i.sub = std::move(v), i.rule = rule; return i; };
    const auto presets = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("LOAF BREAKER").getChildFile("Presets");
    MenuAsk a;
    a.least = 260;
    auto& v = a.items;
    v.push_back(sub("PROJECT", {
        { .text = "OPEN ..", .act = at([](W& w) { w.choose("OPEN A PROJECT", "*.lbpreset", false, [q = juce::Component::SafePointer<W>(&w)](juce::File f) {
              juce::MemoryBlock b;
              if (q == nullptr) return;
              const auto n = f.getFileNameWithoutExtension();
              const bool ok = f.loadFileAsData(b) && q->proc.openProject(b, n);
              q->say(ok ? n + " IS OPEN" : n + " ISN'T A PROJECT OF THIS PLUGIN", ok ? Tone::Good : Tone::Bad); }); }) },
        { .text = "SAVE AS ..", .act = at([](W& w) { w.choose("SAVE THE PROJECT", "*.lbpreset", true, [q = juce::Component::SafePointer<W>(&w)](juce::File f) {
              juce::MemoryBlock b;
              if (q == nullptr) return;
              f = ui::savedAs(f, "lbpreset");
              q->proc.getStateInformation(b);
              const bool ok = written(f, b);
              q->say(ok ? "SAVED: " + f.getFileNameWithoutExtension() : "THE DISK REFUSED IT: NOTHING IS SAVED", ok ? Tone::Good : Tone::Bad); }); }) },
        { .text = "SAVE AS AN FM-1'S .BAK ..", .act = at([](W& w) {
              juce::MemoryBlock b;
              juce::String said;
              if (! w.proc.exportFm1(b, said)) { w.say(said.isNotEmpty() ? said : "IT COULDN'T BE MADE", Tone::Bad); return; }
              w.choose("SAVE FOR THE FM-1", "*.bak", true, [q = juce::Component::SafePointer<W>(&w), b](juce::File f) {
                  f = ui::savedAs(f, "bak");
                  const bool ok = written(f, b);
                  if (q != nullptr) q->say(ok ? "SAVED: " + f.getFileName() : "THE DISK REFUSED IT: NOTHING IS SAVED", ok ? Tone::Good : Tone::Bad); }); }), .rule = true },
        { .text = "OPEN AN FM-1'S .BAK ..", .act = at([](W& w) { w.choose("AN FM-1'S COPY", "*.bak", false, [q = juce::Component::SafePointer<W>(&w)](juce::File f) { if (q != nullptr) q->backupIn(f); }); }) } }));
    v.push_back(sub("PRESETS", {
        { .text = "THE LIST", .act = at([](W& w) { there(w, "PRESETS", [](Main& o) { o.take({ Hand::Out }); o.shelf().open(Shelf::Presets); }); }) },
        { .text = "KEEP THIS AS A PRESET", .act = at([](W& w) { w.rename(w.sign(), "MY PRESET", [q = juce::Component::SafePointer<W>(&w)](juce::String n) {
              if (q != nullptr) q->proc.library->keepPreset(n, [q](bool ok, const juce::String& s) { if (q != nullptr) q->say(s, ok ? Tone::Good : Tone::Bad); }); }); }) },
        { .text = "THEIR FOLDER", .act = [presets] { presets.createDirectory(); presets.startAsProcess(); } } }));
    v.push_back({ .text = "THE SOUNDS KEPT", .act = at([](W& w) { there(w, "THE SOUNDS KEPT", [](Main& o) { o.take({ Hand::Library }); }); }) });
    v.push_back({ .text = "THE PATTERNS KEPT", .act = at([](W& w) { there(w, "THE PATTERNS KEPT", [](Main& o) { if (o.h.kind > Hand::Out) o.back(); o.shelf().show({ Hand::Pattern, o.x.seq.pat }); o.shelf().open(Shelf::PatLib); }); }) });
    v.push_back({ .text = "THE FM-1", .right = KeyMap::keyName(KeyMap::get().keyOf([] { const auto& l = KeyMap::get().actions(); for (size_t i = 0; i < l.size(); ++i) if (l[i].kind == KeyAction::Nav && l[i].index == KeyAction::NavManager) return (int) i; return 0; }())),
                  .act = at([](W& w) { there(w, "THE FM-1", [](Main& o) { o.take({ Hand::Fm1 }); }); }) });
    v.push_back({ .text = "PLAY THIS WITH THE FM-1", .right = p.controller() ? "ON" : "OFF", .act = at([](W& w) {
              const bool on = ! w.proc.controller();
              w.proc.setController(on);
              if (! on) w.say("THE FM-1 NO LONGER PLAYS THIS"); }), .on = p.controller() });

    std::vector<Item> skins, fm1s;
    auto skin = [q](int i, const juce::String& n) { return Item { .text = n, .act = [q, i] { ui::setSkin(i); if (q != nullptr) { if (auto* r = rootOf(*q)) skinChanged(*r); else skinChanged(*q); } }, .on = ui::curIndex() == i }; };
    for (int i = 0; i < ui::fm1First(); ++i) skins.push_back(skin(i, ui::skin(i).name));
    skins.push_back(skin(ui::FOLLOW_FM1, "AS MY FM-1 HAS IT")), skins.back().rule = true;
    for (int i = ui::fm1First(); i < ui::persoIndex(); ++i) fm1s.push_back(skin(i, ui::skin(i).name));
    skins.push_back(sub("THE FM-1'S 24", fm1s));
    v.push_back(sub("COLOURS", skins, true));
    std::vector<Item> waves;
    for (auto [of, n] : { std::pair<wave::Of, const char*> { wave::Sounds, "KICKS AND DRUMS" }, { wave::Breaks, "THE BREAKS" }, { wave::Out, "WHAT GOES OUT" } }) {
        std::vector<Item> l;
        const auto names = wave::names();
        for (int i = 0; i < names.size(); ++i) l.push_back({ .text = names[i], .act = [q, of = of, i] { wave::pick(of, i); if (q != nullptr) { q->x.reread(~0u); if (auto* r = rootOf(*q)) skinChanged(*r); } }, .on = wave::picked(of) == i });
        waves.push_back(sub(n, l));
    }
    v.push_back(sub("WAVES", waves));
    std::vector<Item> zooms;
    for (int s : zoom::steps()) zooms.push_back({ .text = s == 0 ? juce::String("AUTO") : juce::String(s) + "%", .right = s == 0 ? "WITH THE WINDOW" : "", .act = at([s](W& w) { zoom::set(s); if (w.outside.zoomed) w.outside.zoomed(); }), .on = zoom::get() == s });
    v.push_back(sub("ZOOM", zooms));
    if (m.outside.screen) v.push_back({ .text = m.outside.whole() ? "THE WINDOW AS IT WAS" : p.wrapperType == juce::AudioProcessor::wrapperType_Standalone ? "THE WHOLE SCREEN" : "AS LARGE AS THE SCREEN", .right = "F11", .act = at([](W& w) { w.outside.screen(! w.outside.whole()); }) });
    v.push_back({ .text = "THE HELP AT THE FOOT", .right = HelpLine::isOn() ? "F1  ON" : "F1  OFF", .act = at([](W& w) { w.help().on(! HelpLine::isOn()); w.resized(); }), .on = HelpLine::isOn() });
    v.push_back({ .text = "THE COMPUTER'S KEYS", .act = at([](W& w) { there(w, "THE COMPUTER'S KEYS", [](Main& o) { keys(o); }); }) });
    v.push_back({ .text = "THE DAW: MACROS, CLOCK, OUTPUTS", .act = at([](W& w) { there(w, "THE DAW", [](Main& o) { daw(o); }); }) });
    if (hasOld(m.x)) v.push_back({ .text = "OLD SAVES", .right = "THIS PROJECT HAS SOME", .act = at([](W& w) { there(w, "OLD SAVES", [](Main& o) { oldSaves(o); }); }) });
    v.push_back({ .text = "WHAT'S NEW", .act = at([](W& w) { there(w, "WHAT'S NEW", [](Main& o) { news(o); }); }), .rule = true });
    v.push_back({ .text = "THE MANUAL", .act = [] { juce::URL("https://flexor-r.github.io/loaf-breaker/manual/").launchInDefaultBrowser(); } });
    v.push_back({ .text = "ABOUT", .right = about::version(), .act = at([](W& w) { there(w, "ABOUT", [](Main& o) { about(o); }); }) });
    if constexpr (isClear) { if (m.outside.one) v.push_back({ .text = "THE WINDOW WITH EVERYTHING IN SIGHT", .act = at([](W& w) { w.outside.one(); }), .rule = true }); }
    else if (m.outside.clear) v.push_back({ .text = "THE CLEAR WINDOW", .right = "NEW", .act = at([](W& w) { w.outside.clear(); }), .rule = true });
    if (m.outside.before) v.push_back({ .text = "THE WINDOW OF BEFORE", .act = at([](W& w) { w.outside.before(); }), .rule = ! isClear });
    return a;
}
MenuAsk MainMenu::items(Main& m) { return all(m); }
MenuAsk MainMenu::items(clear::Window& m) { return all(m); }
void MainMenu::open(Main& m) { Menu::open(*m.top->named("MENU"), items(m), m.line.get()); }
void MainMenu::open(clear::Window& m, juce::Component& under) { Menu::open(under, items(m), m.line.get()); }
} // namespace win
