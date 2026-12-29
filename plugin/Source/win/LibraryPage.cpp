// LibraryPage.h says what this is
#include "LibraryPage.h"
#include "ShelfParts.h"
#include "Ask.h"

namespace win
{
using P = LoafBreakerProcessor;
static constexpr int LONG = 700, COLS = 900;       // (ms seen; columns of the large picture)

// ---- one of the twenty: a sound let go on it takes its place ----
class LibraryPage::Place : public Touch, public Target
{
public:
    Place(LibraryPage& pp, int kk) : Touch(pp.c), p(pp), k(kk) { setName("place"); }
    LibraryPage& p;
    int k;
    Shelf::Thing thing() const { Shelf::Thing t; t.kind = Shelf::Thing::Kick, t.n = k, t.name = p.s.kickName(k); return t; }
    void aimed(const Cargo* q, juce::Point<int>) override { if (aim != (q != nullptr)) { aim = q != nullptr; repaint(); } }
    bool takes(const Cargo& q, juce::Point<int>) override { return p.s.takes(thing(), q); }
    juce::String would(const Cargo& q, juce::Point<int>) override { return p.s.would(thing(), q); }
    void given(const Cargo& q, juce::Point<int>) override { aimed(nullptr, {}); p.s.given(thing(), q); }
    Help helpNow() override { return { "KICK " + juce::String(k + 1) + ": " + p.s.kickName(k), "A click: a sound taken goes in this one. Or let one go on it.", {}, { "RIGHT CLICK", "COPY, KEEP" }, {} }; }
    void paint(juce::Graphics& g) override
    {
        painted(*this);
        const auto r = getLocalBounds().toFloat();
        const float w = r.getWidth(), h = r.getHeight();
        const bool in = p.c.x.m.kslot - 1 == k, low = w < 80.0f;
        box(g, r, aim ? Role::raised : over ? Role::field : Role::card, aim ? Role::value : in ? Role::accent : Role::N, 3.0f, aim ? 2.0f : 1.0f, aim);
        const auto n = p.s.kickName(k);
        const auto a = n.upToFirstOccurrenceOf(" + ", false, false), b = n.fromFirstOccurrenceOf(" + ", false, false);
        const float x = low ? 5.0f : 24.0f, y = low ? 17.0f : 2.0f;
        text(g, juce::String(k + 1), { 5.0f, y, 18.0f, 15.0f }, 13.0f, Semi, Role::dim);
        text(g, cut(fit({ a, a.replace(" ", "") }, w - x - 1.0f, 13.0f, Bold), w - x - 3.0f, 13.0f, Bold), { x, 2.0f, w - x - 1.0f, 15.0f }, 13.0f, Bold, aim ? Role::value : Role::ink);
        if (b.isNotEmpty() && h > 34.0f) text(g, cut(fit({ "+ " + b, b }, w - 25.0f, 13.0f, Semi), w - 27.0f, 13.0f, Semi), { 24.0f, 17.0f, w - 25.0f, 15.0f }, 13.0f, Semi, Role::mid);
        if (h > 44.0f) if (const auto q = p.c.x.pic({ .of = P::PicAsk::Memory, .i = k, .ms = 500, .n = 240 }))
            still.draw(g, { 6, 33, (int) w - 12, (int) h - 37 }, (uint64_t) (uintptr_t) q.get() ^ ((uint64_t) wave::stamp() << 48), [&](juce::Graphics& gg) { paintSmall(gg, { 0.0f, 0.0f, w - 12.0f, h - 37.0f }, *q, p.c, 0.9f); });
    }
protected:
    void click(const juce::MouseEvent&) override { kickTo(c, k); p.c.go.take({ Hand::Library, k, 0, {} }); }
    void right(const juce::MouseEvent& e) override { Menu::open(*this, juce::Rectangle<int>(e.x, e.y, 1, 1), p.s.acts(thing(), *this), &c.help); }
    juce::String said() override { return "KICK " + juce::String(k + 1) + ", " + p.s.kickName(k); }
private:
    Still still;
    bool aim = false;
};

LibraryPage::LibraryPage(Ctx& cc, Shelf& ss) : c(cc), s(ss), view(cc.x, [this](const XModel::Moved& m) { told(m); })
{
    setName("library page");
    auto made = [this](const juce::String& w, std::function<void()> f) { auto b = std::make_unique<Button>(c, w, std::move(f)); b->size = 13.0f; addAndMakeVisible(*b); return b; };
    play = std::make_unique<Button>(c, Icon::play, "PLAY IT", [this] { if (e == nullptr) return; Shelf::Thing t; t.kind = Shelf::Thing::Kept, t.e = e, t.name = e->name; if (s.heard) s.leave(); else s.listen(t); refresh(); });
    play->help = { "PLAY IT", "Heard in the place of the one in hand, without being taken. Again: the loop as it was.", {}, {}, {} };
    addAndMakeVisible(*play);
    folder = made("OPEN A FOLDER", [this] { s.import(); });
    folder->size = 14.0f;
    folder->help = { "OPEN A FOLDER", "Files, or folders whole, copied into the library. They can be dropped on the list too.", {}, {}, {} };
    all = made("ALL", [this] { s.tagged({}); refresh(); });
    all->help = { "EVERY STYLE", "No tag chosen.", {}, {}, {} };
    static const char* const BY[3] = { "NAME", "LENGTH", "LAST USED" };
    static const Shelf::Order OF[3] = { Shelf::ByName, Shelf::ByLength, Shelf::ByUse };
    for (int i = 0; i < 3; ++i) { orderB.push_back(made(BY[i], [this, i] { s.order(OF[i]); refresh(); })); orderB.back()->help = { "IN ORDER OF " + juce::String(BY[i]), "A click sorts the list so.", {}, {}, {} }; }
    for (int i = 0; i < 9; ++i) tagB.push_back(made({}, [this, i] { auto t = s.tags; const auto w = tagB[(size_t) i]->words[0]; if (t.contains(w)) t.removeString(w); else t.add(w); s.tagged(t); refresh(); }));
    auto thing = [this] { Shelf::Thing t; t.kind = Shelf::Thing::Kept, t.e = e, t.name = e != nullptr ? e->name : juce::String(); return t; };
    starB = made("STAR", [this, thing] { if (e != nullptr) s.star(thing()); });
    starB->help = { "A STAR", "Those with one are found by the star over the list.", {}, {}, {} };
    nameB = made("RENAME", [this, thing] { if (e != nullptr) s.rename(thing(), *nameB); });
    fileB = made("SHOW THE FILE", [this] { if (e != nullptr) e->file.revealToUser(); });
    outB = made("TAKE OUT", [this] { if (e != nullptr) c.proc.library->takeOut(*e, s.answer()); });
    outB->help = { "TAKE OUT OF THE LIBRARY", "The file goes to the folder Taken out, never deleted. PUT IT BACK, under the list, brings it back.", {}, {}, {} };
    for (int k = 0; k < 20; ++k) { places.push_back(std::make_unique<Place>(*this, k)); addAndMakeVisible(*places.back()); }
    s.onFilter = [this] { refresh(); };
    s.onEntry = [this](std::shared_ptr<const LibEntry> q) { show(std::move(q)); };
    ask();
}
LibraryPage::~LibraryPage() { s.onEntry = nullptr, s.onFilter = nullptr; }
juce::Component* LibraryPage::place(int k) const { return places[(size_t) k].get(); }
juce::Component* LibraryPage::part(const juce::String& n) const
{
    if (n == "play") return play.get();
    if (n == "star") return starB.get();
    if (n == "name") return nameB.get();
    if (n == "file") return fileB.get();
    if (n == "out") return outB.get();
    if (n == "all") return all.get();
    if (n.startsWith("tag ")) return tagB[(size_t) n.getTrailingIntValue()].get();
    for (auto& b : orderB) if (n == "by " + b->words[0].toLowerCase()) return b.get();
    return nullptr;
}
void LibraryPage::ask()
{
    std::vector<P::PicAsk> p;
    if (e != nullptr && e->kind == LibSound::Kick && e->block != nullptr) p.push_back({ .of = P::PicAsk::Block, .ms = LONG, .n = COLS, .block = e->block });
    for (int i = 0; i < 20; ++i) p.push_back({ .of = P::PicAsk::Memory, .i = i, .ms = 500, .n = 240 });
    view.show({}, P::PcModel | P::PcHist);
    view.pictures(p);
}
void LibraryPage::visibilityChanged()
{
    if (! isShowing()) return;
    s.readKicks();
    // (another kick taken since: it opens on that one, the one its list frames; it kept the one looked at before, 29 Dec 2026)
    if (e == nullptr || from != c.x.m.kslot) show(nullptr);
    from = c.x.m.kslot;
    refresh();
}
std::shared_ptr<const LibEntry> LibraryPage::mine() const
{
    const int k = juce::jmax(0, c.x.m.kslot - 1);
    const auto is = [k](const std::shared_ptr<const LibEntry>& q) { return q != nullptr && q->kind == LibSound::Kick && (q->mems >> k & 1u) != 0; };
    for (int i = 0; i < s.things(); ++i) if (const auto* t = s.thing(i)) if (is(t->e)) return t->e;
    const auto l = c.proc.library->list();        // (a kick of this project alone is not in the wall: it is the one in hand all the same)
    for (const auto& q : l->all) if (is(q)) return q;
    return nullptr;
}
void LibraryPage::show(std::shared_ptr<const LibEntry> q)
{
    if (q == nullptr) q = mine();
    sure = q != nullptr;
    if (q == nullptr) for (int i = 0; i < s.things() && q == nullptr; ++i) if (const auto* t = s.thing(i)) q = t->e;
    if (q == nullptr) return;
    const bool other = e == nullptr || e->crc != q->crc || e->kind != q->kind;
    e = std::move(q);
    if (other) { ask(); repaint(picR); }
    refresh();
    repaint(headR);
}
juce::String LibraryPage::saying() const
{
    const auto k = "KICK " + juce::String(c.x.m.kslot);
    if (e == nullptr) return {};
    if (s.heard) return c.x.beat.playing ? "HEARD IN " + k + "'S PLACE UNTIL YOU LET GO" : "HEARD ALONE";
    return e->kind == LibSound::Kick && c.x.m.kslot > 0 && (e->mems >> (c.x.m.kslot - 1) & 1u) != 0 ? "IT IS " + k : e->facts;
}
void LibraryPage::refresh()
{
    const bool file = e != nullptr && (e->where & LibEntry::InFile) != 0;
    const auto why = e != nullptr && (e->where & LibEntry::Factory) != 0 ? "THE PLUGIN COMES WITH IT: IT IS NOT A FILE" : "IT IS IN THIS PROJECT ALONE: KEEP IT FIRST";
    fileB->nothing(file ? "" : why), outB->nothing(file ? "" : why);
    starB->set(e != nullptr && e->star ? "NO STAR" : "STAR");
    play->on(s.heard);
    all->on(s.tags.isEmpty());
    static const Shelf::Order OF[3] = { Shelf::ByName, Shelf::ByLength, Shelf::ByUse };
    for (int i = 0; i < 3; ++i) orderB[(size_t) i]->on(s.order() == OF[i]);
    resized();
    repaint(headR);
}
void LibraryPage::told(const XModel::Moved& m)
{
    if (! isShowing()) return;
    if (e == nullptr) { s.readKicks(); show(nullptr); }
    const auto st = juce::String(c.x.m.kslot) + "," + juce::String(c.x.beat.playing) + "," + juce::String((int) s.heard);
    if (looks != wave::stamp()) { looks = wave::stamp(); repaint(); }
    // the same sound, its line made again (a star, a name)
    const auto l = c.proc.library->list();
    // (opened before its list was made: the first of it stood there for good, 29 Dec 2026)
    if (! sure) if (auto q = mine()) show(std::move(q));
    if (l->serial != seen) { seen = l->serial; if (e != nullptr) for (auto& q : l->all) if (q->kind == e->kind && q->sub == e->sub && q->crc == e->crc) { e = q; break; } refresh(); }
    if (m.has(P::PcHist)) s.readKicks();
    if (st != state || m.has(P::PcHist) || m.pics) { state = st; for (auto& p : places) p->repaint(); play->on(s.heard); repaint(headR); }
    if (m.pics && ! drawnSeen) repaint(picR);
}
void LibraryPage::resized()
{
    const int w = getWidth(), h = getHeight();
    if (w < 40) return;
    const bool tall = h >= 420, low = w < 860;
    const int hh = tall ? 34 : 28, st = tall ? 25 : 22, ph = tall ? 196 : juce::jlimit(100, 160, h * 43 / 100);
    headR = { 0, 0, w, hh };
    twentyR = { 0, h - ph, w, ph };
    orderR = { 0, twentyR.getY() - st - 4, w, st };
    styleR = orderR.translated(0, -st - 2);
    picR = { 0, hh, w, juce::jmax(0, styleR.getY() - hh - 3) };
    int x = w - 4;
    folder->setBounds(x -= 104, 3, 104, hh - 6);
    play->set(low ? "" : "PLAY IT");
    play->setBounds(x -= (low ? 34 : 74), 3, low ? 30 : 70, hh - 6);
    // STYLE: the tags there are, those that go in
    const auto there = s.tagsThere();
    auto row = [&](std::vector<Button*> b, juce::Rectangle<int> r) {
        int need = 0;
        for (auto* q : b) need += juce::roundToInt(std::ceil(win::width(q->words[0], 13.0f, Bold))) + 14;
        const float pad = b.empty() ? 0.0f : (float) (r.getWidth() + 2 - need) / (float) b.size();
        float at = (float) r.getX();
        for (auto* q : b) { const int a = juce::roundToInt(at); at += std::ceil(win::width(q->words[0], 13.0f, Bold)) + 14.0f + pad; q->setBounds(a, r.getY(), juce::roundToInt(at) - 2 - a, r.getHeight()); }
    };
    std::vector<Button*> v { all.get() };
    int need = juce::roundToInt(win::width("ALL", 13.0f, Bold)) + 14, n = 0;
    juce::StringArray want = s.tags;
    for (auto& t : there) want.addIfNotAlreadyThere(t);
    for (; n < (int) tagB.size() && n < want.size(); ++n) {
        const int a = juce::roundToInt(std::ceil(win::width(want[n], 13.0f, Bold))) + 14;
        if (need + a > w - 66) break;
        need += a;
        auto& b = *tagB[(size_t) n];
        b.set(want[n]), b.on(s.tags.contains(want[n])), b.help = { want[n], "Only those that are " + want[n] + ".", {}, {}, {} };
        v.push_back(&b);
    }
    for (int i = 0; i < (int) tagB.size(); ++i) tagB[(size_t) i]->setVisible(i < n);
    row(v, styleR.withTrimmedLeft(66));
    const int half = w * 44 / 100;
    row({ orderB[0].get(), orderB[1].get(), orderB[2].get() }, orderR.withWidth(half).withTrimmedLeft(66));
    doR = orderR.withTrimmedLeft(half + 8);
    row({ starB.get(), nameB.get(), fileB.get(), outB.get() }, doR.withTrimmedLeft(low ? 0 : 66));
    const int tt = low ? 4 : 28;
    const float cw = (float) (w - 14) / 10.0f, ch = (float) (ph - tt - 6) / 2.0f;
    for (int k = 0; k < 20; ++k) {
        const int a = juce::roundToInt(8.0f + (float) (k % 10) * cw), b = juce::roundToInt(8.0f + (float) (k % 10 + 1) * cw);
        places[(size_t) k]->setBounds(a, twentyR.getY() + juce::roundToInt((float) tt + (float) (k / 10) * ch), b - a - 2, juce::roundToInt(ch) - 3);
    }
}
void LibraryPage::paint(juce::Graphics& g)
{
    painted(*this);
    const float w = (float) getWidth();
    const bool tall = getHeight() >= 420, low = getWidth() < 860;
    const float z = tall ? 24.0f : 20.0f, hh = (float) headR.getHeight();
    panel(g, headR.toFloat());
    float x = 10.0f;
    text(g, "LIBRARY", { x, 0.0f, 200.0f, hh }, z, Bold, Role::ink);
    x += width("LIBRARY", z, Bold) + 14.0f;
    const auto n = e != nullptr ? e->name : juce::String();
    const float end = (float) play->getX() - 10.0f, nw = juce::jmin(width(n, z, Semi) + 2.0f, end - x);
    text(g, n, { x, 0.0f, nw, hh }, z, Semi, Role::ink);
    x += nw + 16.0f;
    const auto sa = saying();
    if (const auto q = fit({ sa, sa.replace(" UNTIL YOU LET GO", "") }, end - x, 14.0f, Semi); end - x > 40.0f && width(q, 14.0f, Semi) <= end - x) text(g, q, { x, 0.0f, end - x, hh }, 14.0f, Semi, Role::mid);
    // the sound, large
    const auto r = picR.toFloat();
    if (r.getHeight() > 30.0f && e != nullptr) {
        const bool kick = e->kind == LibSound::Kick;
        const float x0 = 14.0f, W = r.getWidth() - x0 - 20.0f;
        const double bpm = c.x.m.bpm > 20.0f ? c.x.m.bpm : 170.0, beatMs = 60000.0 / bpm;
        const auto p = kick ? c.x.pic({ .of = P::PicAsk::Block, .ms = LONG, .n = COLS, .block = e->block }) : smallPic(c, *e);
        drawnSeen = p != nullptr;
        const int msAll = kick || p == nullptr ? LONG : p->ms;
        g.setColour(col(Role::well));
        g.fillRect(r);
        for (int q = 0;; ++q) {
            const double t = q * beatMs / 4.0;
            if (t > msAll) break;
            const float a = std::round(r.getX() + x0 + (float) (t / msAll) * W);
            g.setColour(mix(col(Role::well), col(Role::ink), q % 4 ? 0.07f : 0.24f));
            g.fillRect(a, r.getY(), 1.0f, r.getHeight());
        }
        if (p != nullptr) {
            const juce::Rectangle<int> q((int) (r.getX() + x0), (int) r.getY() + 6, (int) W, (int) r.getHeight() - 26);
            still.draw(g, q, (uint64_t) (uintptr_t) p.get() ^ ((uint64_t) wave::stamp() << 48), [&](juce::Graphics& gg) { paintSmall(gg, { 0.0f, 0.0f, (float) q.getWidth(), (float) q.getHeight() }, *p, c, 1.0f, ! kick); });
        }
        static const char* const NAMES[4] = { "", "1/2 BEAT", "ONE BEAT", "" };
        for (int i = 0; i < 6; ++i) {
            const double t = i * beatMs * 0.5;
            if (t > msAll - 60.0) break;
            const auto ms = juce::String(juce::roundToInt(t)) + " MS";
            text(g, i < 3 && i > 0 ? juce::String(NAMES[i]) + " " + ms : ms, { r.getX() + x0 + (float) (t / msAll) * W + 5.0f, r.getBottom() - 18.0f, 130.0f, 16.0f }, 13.0f, i == 2 ? Bold : Medium, i == 2 ? Role::ink : Role::dim);
        }
    }
    text(g, "STYLE", { 6.0f, (float) styleR.getY(), 58.0f, (float) styleR.getHeight() }, 14.0f, Bold, Role::ink);
    text(g, "SORT BY", { 6.0f, (float) orderR.getY(), 58.0f, (float) orderR.getHeight() }, 14.0f, Bold, Role::ink);
    if (! low) text(g, "THIS ONE", { (float) doR.getX(), (float) doR.getY(), 62.0f, (float) doR.getHeight() }, 14.0f, Bold, Role::ink);
    panel(g, twentyR.toFloat());
    if (! low) {
        text(g, "YOUR TWENTY", { 10.0f, (float) twentyR.getY() + 3.0f, 100.0f, 22.0f }, 15.0f, Bold, Role::ink);
        const float a = 10.0f + width("YOUR TWENTY", 15.0f, Bold) + 14.0f;
        text(g, "DROP IT ON ONE OF THEM: WHAT WAS THERE COMES BACK WITH UNDO", { a, (float) twentyR.getY() + 3.0f, w - a - 8.0f, 22.0f }, 14.0f, Semi, Role::mid);
    }
}

// ================ a sound file, before it is a break ================
DropPage::DropPage(Ctx& cc, std::function<void(int)> f) : c(cc), done(std::move(f))
{
    setName("drop page");
    setWantsKeyboardFocus(true);
    v = std::make_unique<DraftView>(c);
    v->onChange = [this] { read(); };
    addAndMakeVisible(*v);
    auto made = [this](std::unique_ptr<Button>& b, const juce::String& w, const juce::String& help, std::function<void()> act) { b = std::make_unique<Button>(c, w, std::move(act)); b->help = { w, help, {}, {}, {} }; addAndMakeVisible(*b); };
    auto& own = *c.proc.ownBreaks;
    auto after = [this] { v->again(); read(); if (heard) hear(true); };
    made(name, "RENAME", "The break's name, as the lists will show it.", [this, after] { Ask::name(*name, "THE BREAK'S NAME", d.name, 16, [this, after](juce::String s) { c.proc.ownBreaks->setName(id, s); after(); }); });
    made(bpm, "BPM", "Its tempo, typed. It was found by ear, and can be wrong by half or double.", [this, after] { Ask::name(*bpm, "ITS TEMPO", juce::String(d.bpm, 1), 6, [this, after](juce::String s) { const double t = s.replaceCharacter(',', '.').getDoubleValue(); if (t >= 40.0 && t <= 300.0) { c.proc.ownBreaks->setBpm(id, t); after(); } else c.go.say("A TEMPO FROM 40 TO 300", Tone::Bad); }); });
    made(half, "HALF", "The tempo it has, halved.", [this, after, &own] { own.half(id); after(); });
    made(twice, "TWICE", "The tempo it has, doubled.", [this, after, &own] { own.twice(id); after(); });
    made(bars, "2 BARS", "Two bars of it, or one that plays twice.", [this, after, &own] { own.setBars(id, d.bars == 2 ? 1 : 2); after(); });
    made(hearB, "HEAR IT", "As it would be cut, twice round.", [this] { hear(! heard); });
    made(add, "ADD IT", "Cut in sixteen, in this project, and kept for the others.", [this] {
        const int q = id;
        hear(false);
        c.proc.ownBreaks->add(q, [me = juce::Component::SafePointer<DropPage>(this), q](bool ok, int number, const juce::String& say) {
            if (me == nullptr) return;
            me->c.go.say(say, ok ? Tone::Good : Tone::Bad);
            if (! ok) return;
            me->c.proc.ownBreaks->close(q), me->id = 0, me->v->show(0);
            me->c.proc.breakGo(number);
            if (me->done) me->done(number);
        });
    });
    add->face.main = true;
    made(leaveB, "LEAVE IT", "Nothing is added. The file stays where it is.", [this] { leave(); });
}
DropPage::~DropPage() { if (id == 0) return; if (heard) c.proc.ownBreaks->quiet(); c.proc.ownBreaks->close(id); }   // (29 Dec 2026: the window shut on it: its sound, the whole file, stayed)
juce::Component* DropPage::part(const juce::String& n) const
{
    return n == "name" ? (juce::Component*) name.get() : n == "bpm" ? bpm.get() : n == "half" ? half.get() : n == "twice" ? twice.get() : n == "bars" ? bars.get() : n == "hear" ? hearB.get() : n == "add" ? add.get() : n == "leave" ? leaveB.get() : n == "view" ? (juce::Component*) v.get() : nullptr;
}
void DropPage::show(int draft)
{
    if (id != 0 && id != draft) { hear(false); c.proc.ownBreaks->close(id); }
    id = draft, serial = 0, d = {};
    v->show(id);
    read();
}
void DropPage::hear(bool on) { heard = on; if (on) c.proc.ownBreaks->hear(id); else c.proc.ownBreaks->quiet(); hearB->on(on); }
void DropPage::leave() { hear(false); c.proc.ownBreaks->close(id); id = 0; v->show(0); if (done) done(-1); }
bool DropPage::keyPressed(const juce::KeyPress& k)
{
    if (k.isKeyCode(juce::KeyPress::escapeKey)) { leave(); return true; }
    if (k.isKeyCode(juce::KeyPress::returnKey) && d.state == OwnBreaks::Draft::Ready) { add->onHold = nullptr; juce::MessageManager::callAsync([b = juce::Component::SafePointer<Button>(add.get())] { if (b != nullptr) if (auto* h = b->getAccessibilityHandler()) h->getActions().invoke(juce::AccessibilityActionType::press); }); return true; }
    return false;
}
void DropPage::read()
{
    if (id != 0) c.proc.ownBreaks->draftIfNew(id, serial, d);
    const bool ok = d.state == OwnBreaks::Draft::Ready;
    const auto why = ok ? "" : d.state == OwnBreaks::Draft::Refused ? "THIS FILE CAN'T BE A BREAK" : "IT IS BEING READ";
    for (auto* b : { name.get(), bpm.get(), half.get(), twice.get(), bars.get(), hearB.get(), add.get() }) b->nothing(why);
    bpm->set(ok ? juce::String(d.bpm, std::abs(d.bpm - std::round(d.bpm)) < 0.05 ? 0 : 1) + " BPM" : juce::String("BPM"));
    bars->set(d.bars == 1 ? "1 BAR" : "2 BARS");
    resized();
    repaint();
}
void DropPage::resized()
{
    const int w = getWidth(), h = getHeight();
    if (w < 40) return;
    const int bh = 26, y = h - bh - 4;
    int x = w - 4;
    for (auto* b : { add.get(), leaveB.get(), hearB.get() }) { const int q = b->wantedWidth() + 8; b->setBounds(x - q, y, q, bh); x -= q + 4; }
    x = 4;
    for (auto* b : { name.get(), bpm.get(), half.get(), twice.get(), bars.get() }) { const int q = b->wantedWidth() + 4; b->setBounds(x, y, q, bh); x += q + 3; }
    v->setBounds(0, 48, w, juce::jmax(20, y - 52));
}
void DropPage::paint(juce::Graphics& g)
{
    painted(*this);
    const float w = (float) getWidth();
    panel(g, getLocalBounds().toFloat());
    text(g, "A BREAK OF YOURS", { 10.0f, 0.0f, 200.0f, 28.0f }, 20.0f, Bold, Role::brk);
    const float x = 10.0f + width("A BREAK OF YOURS", 20.0f, Bold) + 14.0f;
    text(g, d.name.isNotEmpty() ? d.name : d.file, { x, 0.0f, w - x - 8.0f, 28.0f }, 20.0f, Semi, Role::ink);
    text(g, d.state == OwnBreaks::Draft::Reading ? juce::String("BEING READ") : d.say, { 10.0f, 27.0f, w - 20.0f, 18.0f }, 14.0f, Medium, d.state == OwnBreaks::Draft::Refused ? Role::bad : Role::mid);
}
} // namespace win
