// ClearKick.h says what this is
#include "ClearKick.h"
#include "Menu.h"
#include "Patterns.h"
#include "Shelf.h"

namespace win::clear
{
using P = LoafBreakerProcessor;
static juce::PropertiesFile& kept() { return *ui::settings().getUserSettings(); }

// ---- a tile ----
Tile::Tile(Ctx& cc, const Measure& m, Role r) : Touch(cc), z(m), colour(r) { setName("tile"); }
Thumb& Tile::wave()
{
    if (pic == nullptr) { pic = std::make_unique<Thumb>(c); addAndMakeVisible(*pic); pic->dim(! in); resized(); }
    return *pic;
}
void Tile::show(bool b) { if (in == b) return; in = b; if (pic != nullptr) pic->dim(! b); repaint(); }
juce::Rectangle<int> Tile::body() const
{
    const int p = juce::roundToInt(size_() * 0.55f), h = juce::roundToInt(size_() * (under.isNotEmpty() ? 2.5f : 1.25f));
    return getLocalBounds().reduced(p, juce::roundToInt(size_() * 0.3f)).withTrimmedTop(h);
}
void Tile::resized() { if (pic != nullptr) pic->setBounds(body().withTrimmedBottom(juce::roundToInt(size_() * 0.15f))); }
void Tile::click(const juce::MouseEvent& e)
{
    if (ear && e.x < juce::roundToInt(size_() * 1.9f) && e.y < body().getY()) { const auto f = ear; f(); return; }
    Touch::click(e);
}
void Tile::paint(juce::Graphics& g)
{
    painted(*this);
    const auto r = getLocalBounds().toFloat();
    const float s = size_(), pad = s * 0.55f;
    const auto fill = over || down || lit ? mix(button(true), col(Role::ink), down ? 0.12f : 0.06f) : mix(sheet(), button(true), 0.5f);
    g.setColour(fill);
    g.fillRoundedRectangle(r, (float) z.r);
    if (in || lit) { g.setColour(hue(lit ? Role::good : colour)); g.drawRoundedRectangle(r.reduced(1.5f), (float) z.r - 1.0f, 3.0f); }
    auto t = r.reduced(pad, s * 0.3f).withHeight(s * 1.25f);
    if (ear) { const auto q = t.removeFromLeft(s * 1.1f); juce::Path p; const float h = s * 0.42f; p.addTriangle(q.getX() + 1.0f, q.getCentreY() - h, q.getX() + 1.0f, q.getCentreY() + h, q.getX() + 1.0f + h * 1.7f, q.getCentreY()); g.setColour(in ? col(Role::ink) : soft()); g.fillPath(p); t.removeFromLeft(s * 0.25f); }
    if (number.isNotEmpty()) { text(g, number, t, s, Bold, in ? onto(hue(colour), fill) : soft()); t.removeFromLeft(width(number, s, Bold) + s * 0.5f); }
    text(g, fit({ name }, t.getWidth(), s, Bold), t, s, Bold, in || ! draw || over ? col(Role::ink) : mix(soft(), col(Role::ink), 0.5f));
    if (under.isNotEmpty()) clear::says(g, under, r.reduced(pad, s * 0.3f).withTrimmedTop(s * 1.25f).withHeight(s * 1.25f), z);
    if (draw) draw(g, body().toFloat().withTrimmedBottom(s * 0.15f), in);
    if (ringed()) ring(g, r);
}

// ---- BASE and DIRT, side by side: each tile the kick as it would be. A click takes it and it is heard; the panel stays ----
class MadeOf : public Sheet
{
public:
    explicit MadeOf(KickScreen& s) : Sheet(s.c, s.z, [&s] { s.open(KickScreen::Nothing); }, P::PcModel), k(s)
    {
        for (int j = 0; j < 2; ++j) {
            v[j] = knob(c, K(65), j);
            first[j] = v[j]->index();
            as[j] = &board.add<Big>(z, juce::String("AS IT WAS"), [this, j] { if (first[j] >= 0) take(j, first[j]); });
            as[j]->onPanel = true;
            as[j]->help.sentence = j == 0 ? "The BASE it had when this was opened." : "The DIRT it had when this was opened.";
        }
        for (auto& q : v) q->whenListed([me = juce::Component::SafePointer<MadeOf>(this)] { if (me != nullptr) me->fill(); });
        board.watch(K(65));
        board.told = [this](const XModel::Moved&) { look(); };
        fill();
    }
    void take(int j, int i)
    {
        if (v[j]->index() != i) { v[j]->begin(), v[j]->set(i), v[j]->end(); }
        if (! k.plays()) c.proc.hear(0);
        look();
    }
    void fill()
    {
        for (int j = 0; j < 2; ++j) {
            const auto* l = v[j]->list();
            if (l == nullptr || ! tiles[j].empty()) continue;
            if (first[j] < 0) first[j] = v[j]->index();
            for (int i = 0; i < l->size(); ++i) {
                if ((*l)[i] == "OWN") continue;
                auto& t = board.add<Tile>(z);
                t.name = (*l)[i], t.em = z.f4, t.setComponentID(juce::String(j) + ":" + (*l)[i]);
                t.wave().word(j, i);
                t.help = { juce::String(j == 0 ? "BASE " : "DIRT ") + (*l)[i], j == 0 ? "What the kick is made from: its hit, its body, its low end." : "What it goes through: its distortion.", {}, { "CLICK", "TAKE IT, HEAR IT" }, {} };
                t.onClick = [this, j, i] { take(j, i); };
                tiles[j].push_back({ i, &t });
            }
        }
        look(), resized();
    }
    void look() { for (int j = 0; j < 2; ++j) for (auto& [i, t] : tiles[j]) t->show(v[j]->index() == i); }
    void resized() override
    {
        if (getWidth() < 50) return;
        const auto h = line(0);
        close->setBounds(h.withTrimmedLeft(h.getWidth() - close->wanted()));
        const int G = juce::roundToInt((float) z.g * 1.5f), W = (inside().getWidth() - G) / 2;
        for (int j = 0; j < 2; ++j) {
            auto r = inside().withTop(h.getBottom() + juce::roundToInt((float) z.g * 0.75f)).withWidth(W).translated(j * (W + G), 0);
            side[j] = r.removeFromTop(z.row());
            as[j]->setBounds(side[j].withTrimmedLeft(W - as[j]->wanted()));
            r.removeFromTop(juce::roundToInt((float) z.g * 0.45f));
            const int g = juce::roundToInt((float) z.g * 0.35f), n = (int) tiles[j].size(), rows = juce::jmax(1, (n + 3) / 4);
            int q = 0;
            for (auto& [i, t] : tiles[j]) {
                const int x = q % 4, y = q / 4;
                const int a = x * (r.getWidth() + g) / 4, b = (x + 1) * (r.getWidth() + g) / 4 - g, e = y * (r.getHeight() + g) / rows, f = (y + 1) * (r.getHeight() + g) / rows - g;
                t->em = z.f4;
                t->setBounds(r.getX() + a, r.getY() + e, b - a, f - e);
                t->resized();
                ++q;
            }
        }
    }
    void face(juce::Graphics& g) override
    {
        auto h = line(0).toFloat();
        text(g, "BASE + DIRT", h, z.f2, Bold, Role::ink);
        says(g, "ONE OF EACH MAKES A KICK. CLICK: YOU HEAR IT", h.withTrimmedLeft(width("BASE + DIRT", z.f2, Bold) + z.f4).withTrimmedRight((float) close->getWidth() + z.f4), z);
        static const char* const N[2] = { "BASE", "DIRT" };
        for (int j = 0; j < 2; ++j) {
            text(g, N[j], side[j].toFloat(), z.f2, Bold, Role::ink);
            says(g, z.t > 0.5f ? (j == 0 ? "WHAT IT IS MADE FROM" : "WHAT IT GOES THROUGH") : j == 0 ? "ITS BODY" : "ITS DISTORTION", side[j].toFloat().withTrimmedLeft(width(N[j], z.f2, Bold) + z.f4 * 0.8f).withTrimmedRight((float) as[j]->getWidth() + 6.0f), z);
        }
    }
private:
    KickScreen& k;
    ValueRef v[2];
    int first[2] { -1, -1 };
    Big* as[2];
    std::vector<std::pair<int, Tile*>> tiles[2];
    juce::Rectangle<int> side[2];
};

// ---- what the picture shows ----
class SeenAs : public Sheet
{
public:
    explicit SeenAs(KickScreen& s) : Sheet(s.c, s.z, [&s] { s.open(KickScreen::Nothing); }, P::PcModel), k(s)
    {
        auto& p = k.picture();
        auto row = [this](const char* name, const juce::StringArray& values, const juce::String& say, std::function<int()> get, std::function<void(int)> to) {
            auto v = own(name, values, std::move(get), std::move(to), 0);
            v->says = say;
            auto& w = board.add<Words>(z, ValueRef(v), juce::String(name));
            w.spread = false, w.label = {};
            rows.push_back({ name, say.toUpperCase().upToLastOccurrenceOf(".", false, false), &w });
        };
        const auto away = juce::String(juce::roundToInt(p.nextMs())) + " ms";
        row("NEXT KICK", { "OFF", "ON" }, "Where the kick after cuts this one, " + away + " away.", [&p] { return p.nextShown() ? 1 : 0; }, [&p](int i) { p.next(i != 0); kept().setValue("clearNext", i); });
        row("RULER", { "OFF", "BEATS", "MS" }, "What the marks under it count.", [&p] { return ! p.ruled() ? 0 : p.isInMs() ? 2 : 1; }, [&p](int i) { p.stretch(i != 0); if (i > 0) p.inMs(i == 2); kept().setValue("clearRuler", i); });
        row("ZOOM", { "THE WHOLE KICK", "X2", "X4", "X8" }, "Drag the picture to move in it.", [&p] { const float q = p.zoom(); return q > 6.0f ? 3 : q > 3.0f ? 2 : q > 1.5f ? 1 : 0; }, [&p](int i) { p.zoom((float) (1 << i)); });
        row("SHOWS", { "THE SOUND", "ITS PARTS", "AS IT WAS, BEHIND" }, "Hit, punch, sub apart, or the kick before your changes.", [&s] { return s.shows; }, [&s](int i) { s.shows = i; kept().setValue("clearShows", i); s.picture().parts(i == 1); s.was().onBefore(); });
    }
    void resized() override
    {
        if (getWidth() < 50) return;
        const auto h = line(0);
        close->setBounds(h.withTrimmedLeft(h.getWidth() - close->wanted()));
        const int lw = juce::roundToInt(140.0f + 70.0f * z.t), rh = juce::roundToInt((float) z.b * 0.82f);
        auto r = middle(false, true);
        const int each = juce::jmin(rh + z.g, r.getHeight() / juce::jmax(1, (int) rows.size()));
        int i = 0;
        for (auto& q : rows) { q.w->setBounds(r.getX() + lw, r.getY() + i++ * each + (each - rh) / 2, juce::jmin(q.w->wanted(), r.getWidth() - lw), rh); }
    }
    void face(juce::Graphics& g) override
    {
        const auto h = line(0).toFloat();
        text(g, "THE PICTURE", h, z.f2, Bold, Role::ink);
        says(g, "ONLY WHAT YOU SEE: THE SOUND DOESN'T CHANGE", h.withTrimmedLeft(width("THE PICTURE", z.f2, Bold) + z.f4).withTrimmedRight((float) close->getWidth() + z.f4), z);
        for (auto& q : rows) {
            const auto b = q.w->getBounds().toFloat();
            text(g, q.name, b.withX((float) inside().getX()).withWidth(b.getX() - (float) inside().getX()), z.f2, Bold, Role::ink);
            const auto room = juce::Rectangle<float>(b.getRight() + z.f4 * 1.5f, b.getY(), (float) inside().getRight() - b.getRight() - z.f4 * 1.5f, b.getHeight());
            says(g, width(q.say, z.f4, Semi) <= room.getWidth() ? q.say : q.say.upToFirstOccurrenceOf(",", false, false), room, z);
        }
        says(g, "THE COLOURS OF THE WAVES ARE IN MENU, SKINS", line(2).toFloat(), z);
    }
private:
    KickScreen& k;
    struct R { juce::String name, say; Words* w; };
    std::vector<R> rows;
};

// ---- the twenty, and the library ----
class Twenties : public Sheet, private juce::ChangeListener
{
public:
    explicit Twenties(KickScreen& s) : Sheet(s.c, s.z, [&s] { s.open(KickScreen::Nothing); }, P::PcModel | P::PcTwenty), k(s), find(s.c, "FIND A NAME, A TAG", [this](juce::String) { top = 0; read(); })
    {
        static bool lib = false;         // (the page it was left on)
        heads = &board.add<Heads>(z, juce::StringArray { "YOUR 20 KICKS", "LIBRARY" }, [this](int i) { lib = i == 1; page(i); });
        heads->inPanel = true;
        auto add = [this](const juce::String& n, const juce::String& say, std::function<void()> f) -> Big* { auto& b = board.add<Big>(z, n, std::move(f)); b.onPanel = true, b.help.sentence = say; return &b; };
        keep = add("KEEP IT IN THE LIBRARY", "A file of the kick in hand, for every project.", [this] { ask(k.kick()); });
        more = add("MORE", "Its name, its text to send.", [this] { Menu::open(*more, k.acts(k.kick(), *more), &c.help); });
        more->arrow = true;
        bring = add("IMPORT FILES, A FOLDER", "Kicks from your disk, or all those of a folder.", [this] { import(); });
        where = add("SHOW THE LIBRARY'S FOLDER", "Where your sounds are kept, as files.", [] { Fm1Desk::kicks().revealToUser(); });
        stars = add("WITH A STAR", "Only those you gave a star.", [this] { starred = ! starred; stars->kind = starred ? Big::Main : Big::Plain; stars->repaint(); top = 0; read(); });
        stars->signed_ = true, stars->sign = Icon::starOff;
        static const char* const O[4] = { "NAME", "LENGTH", "DATE", "LAST USED" };
        auto o = own("IN ORDER OF", juce::StringArray(O, 4), [] { return juce::jlimit(0, 3, kept().getIntValue("clearOrder", 3)); }, [this](int i) { kept().setValue("clearOrder", i); top = 0; read(); });
        o->says = "The order of the list.";
        order = &board.add<Words>(z, ValueRef(o), juce::String("IN ORDER OF"));
        order->spread = false;
        addChildComponent(find);
        for (int i = 0; i < 20; ++i) {
            auto& t = board.add<Tile>(z);
            t.ear = [this, i] { if (i == k.kick() && ! c.x.beat.playing) c.proc.hear(0); else k.listen(k.sound(i)); };
            t.onClick = [this, i] { c.go.take({ Hand::Kick, i, 0, {} }); if (! k.plays()) c.proc.hear(0); };
            t.acts = [this, i, &t] { return k.acts(i, t); };
            t.cargo = [this, i, &t] { Cargo q; q.kind = Cargo::Kick, q.index = i, q.name = k.called(i), q.picture = t.wave().picture(), q.scale = 2.0f, q.role = Role::kick; return q; };
            t.wants = [i](const Cargo& q) { return q.kind == Cargo::Kick && (q.from != Cargo::Here ? q.block != nullptr : q.index != i); };
            t.says = [this, i](const Cargo& q) { return q.name + " IN THE PLACE OF " + juce::String(i + 1) + " " + k.called(i); };
            t.got = [this, i](const Cargo& q) { LibSound s; if (q.from == Cargo::Here) s = k.sound(q.index); else { s.kind = LibSound::Kick, s.name = q.name, s.block = *q.block; } k.put(s, i); };
            tiles[i] = &t;
        }
        board.told = [this](const XModel::Moved& m) { if (m.has(P::PcTwenty | P::PcModel)) look(); };
        c.proc.library->addChangeListener(this);
        c.proc.library->look();
        heads->show(lib ? 1 : 0);
        page(lib ? 1 : 0);
    }
    ~Twenties() override { c.proc.library->removeChangeListener(this); }
    juce::String find_() const { return find.text(); }
    void page(int i)
    {
        const bool l = i == 1;
        for (auto* t : tiles) t->setVisible(! l);
        keep->setVisible(! l);
        for (auto* q : { (juce::Component*) bring, (juce::Component*) where, (juce::Component*) stars, (juce::Component*) order, (juce::Component*) &find }) q->setVisible(l);
        if (! l) rows.clear(), got.clear();
        look(), resized();
        if (l) read();
        repaint();
    }
    void look()
    {
        for (int i = 0; i < 20; ++i) {
            auto& t = *tiles[i];
            const auto n = k.called(i);
            if (t.name != n || t.number.isEmpty()) { t.name = n, t.number = juce::String(i + 1); t.wave().kick(i); t.help = { "KICK " + juce::String(i + 1) + ": " + n, "A click takes it in hand.", {}, { "DRAG", "ONTO ANOTHER, ONTO THE PATTERN", "RIGHT CLICK", "ITS NAME, KEEP IT" }, {} }; t.repaint(); }
            t.show(i == k.kick());
        }
    }
    void changeListenerCallback(juce::ChangeBroadcaster*) override { if (heads->at == 1) read(); }
    static int lengthOf(const LibEntry& e) { return e.facts.fromFirstOccurrenceOf("DECAY ", false, false).getIntValue(); }

    // a line of the library: heard by its arrow, taken by a click, its star at the end
    struct Row : public Touch
    {
        Row(Ctx& cc, const Measure& m, Twenties& q) : Touch(cc), z(m), t(q), pic(cc) { setName("row"); addAndMakeVisible(pic); pic.dim(true); }
        const Measure& z;
        Twenties& t;
        Thumb pic;
        std::shared_ptr<const LibEntry> e;
        void show(std::shared_ptr<const LibEntry> q)
        {
            if (e == q) return;
            e = std::move(q);
            pic.kick(e->block);
            help = { e->name, "In place of the kick in hand. UNDO brings that back.", e->facts, { "CLICK", "TAKE IT", "RIGHT CLICK", "ITS NAME, ITS TAGS" }, {} };
            acts = [this] { return t.actsOf(e, *this); };
            cargo = [this] { auto k = carried(c, *e); k.picture = pic.picture(), k.scale = 2.0f, k.role = Role::kick; return k; };
            repaint();
        }
        int ear() const { return juce::roundToInt(z.f2 * 2.6f); }
        int star() const { return getWidth() - juce::roundToInt(z.f2 * 2.0f); }
        void resized() override { const int a = ear() + juce::roundToInt((float) getWidth() * 0.15f + 30.0f); pic.setBounds(getLocalBounds().withLeft(a).withRight(star() - juce::roundToInt(z.f4 * 5.5f)).reduced(0, juce::jmax(3, getHeight() / 8))); }
        void click(const juce::MouseEvent& m) override
        {
            if (m.x < ear()) t.k.listen(c.proc.library->sound(*e));
            else if (m.x >= star()) c.proc.library->star(*e, ! e->star);
            else t.take(e);
        }
        void paint(juce::Graphics& g) override
        {
            painted(*this);
            const auto r = getLocalBounds().toFloat();
            g.setColour(mix(mix(sheet(), button(true), 0.5f), col(Role::ink), over ? 0.06f : 0.0f));
            g.fillRoundedRectangle(r, (float) z.r);
            const float d = juce::jmin(z.f2 * 1.6f, r.getHeight() - 6.0f), h = d * 0.22f, cy = r.getCentreY(), cx = (float) ear() * 0.5f;
            g.setColour(button(true)), g.fillEllipse(cx - d * 0.5f, cy - d * 0.5f, d, d);
            juce::Path p;
            p.addTriangle(cx - h * 0.7f, cy - h, cx - h * 0.7f, cy + h, cx + h, cy);
            g.setColour(col(Role::ink)), g.fillPath(p);
            if (e == nullptr) return;
            text(g, fit({ e->name }, (float) (pic.getX() - ear()) - 8.0f, z.f3, Bold), r.withLeft((float) ear()).withRight((float) pic.getX() - 6.0f), z.f3, Bold, Role::ink);
            juce::String w = e->folder;
            for (int i = 0; i < 20; ++i) if (e->mems >> i & 1u) { w = "KICK " + juce::String(i + 1); break; }
            says(g, w, r.withLeft((float) pic.getRight() + 4.0f).withRight((float) star()), z, juce::Justification::centred);
            const auto s = juce::Rectangle<float>((float) star(), 0.0f, r.getRight() - (float) star(), r.getHeight());
            clear::sign(g, e->star ? Icon::star : Icon::starOff, s.getCentre(), z.f3, e->star ? col(Role::ink) : soft());
            if (ringed()) ring(g, r);
        }
    };
    void take(std::shared_ptr<const LibEntry> e) { k.put(c.proc.library->sound(*e), k.kick()); if (! k.plays()) c.proc.hear(0); }
    std::function<void(bool, const juce::String&)> answer() { return [me = juce::Component::SafePointer<Twenties>(this)](bool ok, const juce::String& s) { if (me != nullptr && s.isNotEmpty()) me->c.go.say(s, ok ? Tone::Good : Tone::Bad); }; }
    MenuAsk actsOf(std::shared_ptr<const LibEntry> e, juce::Component& over)
    {
        MenuAsk a;
        auto& lib = *c.proc.library;
        auto* o = &over;
        a.title = e->name;
        a.head = { { .text = "COPY", .act = [this, e] { copySound(c.proc.library->sound(*e)); c.go.say(e->name + " COPIED"); } } };
        Item in { .text = "INTO ANOTHER OF THE 20" };
        for (int i = 0; i < 20; ++i) in.sub.push_back({ .text = juce::String(i + 1) + "  " + k.called(i), .act = [this, e, i] { k.put(c.proc.library->sound(*e), i); }, .on = i == k.kick() });
        a.items.push_back(std::move(in));
        a.items.push_back({ .text = e->star ? "NO STAR" : "A STAR", .act = [this, e] { c.proc.library->star(*e, ! e->star); } });
        a.items.push_back({ .text = "RENAME", .act = [this, e, o] { c.go.rename(*o, e->name, [this, e](juce::String s) { c.proc.library->rename(*e, s); }); } });
        Item g { .text = "ITS TAGS", .right = e->tags.joinIntoString(", ") };
        for (auto& w : Library::tags(*lib.list())) g.sub.push_back({ .text = w, .act = [this, e, w] { auto q = e->tags; if (q.contains(w, true)) q.removeString(w, true); else q.add(w); c.proc.library->tag(*e, q); }, .on = e->tags.contains(w, true) });
        g.sub.push_back({ .text = "ANOTHER ONE", .act = [this, e, o] { c.go.rename(*o, "HARD", [this, e](juce::String s) { auto q = e->tags; q.addTokens(s, ",", ""); c.proc.library->tag(*e, q); }); }, .rule = ! g.sub.empty() });
        a.items.push_back(std::move(g));
        if (e->block != nullptr) a.items.push_back({ .text = "COPY AS TEXT", .act = [this, e] { juce::SystemClipboard::copyTextToClipboard(Library::toText(c.proc.library->sound(*e))); c.go.say("A LINE OF TEXT TO SEND, TO PASTE IN A CHAT OR A MAIL", Tone::Good); } });
        const bool file = (e->where & LibEntry::InFile) != 0;
        const auto why = (e->where & LibEntry::Factory) != 0 ? "THE PLUGIN COMES WITH IT: IT IS NOT A FILE" : "IT IS IN THIS PROJECT ALONE: KEEP IT FIRST";
        a.items.push_back({ .text = "SHOW THE FILE", .act = [e] { e->file.revealToUser(); }, .dim = ! file, .why = why, .rule = true });
        a.items.push_back({ .text = "TAKE IT OUT OF THE LIBRARY", .act = [this, e] { c.proc.library->takeOut(*e, answer()); }, .dim = ! file, .why = why });
        if (const auto b = lib.takenOut(); b.isNotEmpty()) a.items.push_back({ .text = "PUT BACK " + b, .act = [this] { c.proc.library->putBack(answer()); } });
        return a;
    }
    void ask(int i) { c.go.rename(*keep, k.called(i), [this, i](juce::String s) { c.proc.library->keepFrom(LibSound::Kick, 0, i, s, answer()); }); }
    void import()
    {
        chooser = std::make_unique<juce::FileChooser>("KICKS, OR A FOLDER", juce::File::getSpecialLocation(juce::File::userDocumentsDirectory), "*.lbkick;*.lbdrum;*.lbpattern;*.lbpreset");
        chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::canSelectDirectories | juce::FileBrowserComponent::canSelectMultipleItems, [this](const juce::FileChooser& q) {
            juce::StringArray f;
            for (auto& r : q.getResults()) f.add(r.getFullPathName());
            if (! f.isEmpty()) c.proc.library->bring(f, answer());
        });
    }
    void read()
    {
        const auto l = c.proc.library->list();
        LibAsk q;
        q.words = find.text(), q.kinds = 1 << LibSound::Kick, q.starred = starred;
        const int o = juce::jlimit(0, 3, kept().getIntValue("clearOrder", 3));
        q.order = o == 2 ? LibAsk::Date : o == 3 ? LibAsk::Used : LibAsk::Name;
        auto in = Library::find(*l, q);
        if (o == 1) std::stable_sort(in.begin(), in.end(), [&](int x, int y) { return lengthOf(*l->all[(size_t) x]) < lengthOf(*l->all[(size_t) y]); });
        got.clear(), whole = 0;
        auto ours = [](const LibEntry& e) { return e.kind == LibSound::Kick && (e.where & (LibEntry::InFile | LibEntry::Factory)) != 0; };
        for (auto& e : l->all) whole += ours(*e);
        for (int i : in) if (ours(*l->all[(size_t) i])) got.push_back(l->all[(size_t) i]);
        first = l->serial != 0;
        lay();
        repaint();
    }
    juce::Rectangle<int> list() const { auto r = middle(true, true); r.removeFromTop(z.row() + juce::roundToInt((float) z.g * 0.75f)); return r; }
    void lay()
    {
        const auto r = list();
        const int gap = juce::roundToInt((float) z.g * 0.5f), n = juce::jmax(1, juce::roundToInt((float) r.getHeight() / ((float) z.b * 1.75f))), each = (r.getHeight() + gap) / n;
        seen = n;
        top = juce::jlimit(0, juce::jmax(0, (int) got.size() - n), top);
        while ((int) rows.size() < juce::jmin(n, (int) got.size())) { rows.push_back(std::make_unique<Row>(c, z, *this)); addAndMakeVisible(*rows.back()); }
        for (int i = 0; i < (int) rows.size(); ++i) {
            const bool on = i < n && top + i < (int) got.size() && heads->at == 1;
            if (on) { rows[(size_t) i]->show(got[(size_t) (top + i)]); rows[(size_t) i]->setBounds(r.getX(), r.getY() + i * each, r.getWidth() - z.g, each - gap); }
            rows[(size_t) i]->setVisible(on);
        }
    }
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        if (heads->at != 1) { Sheet::mouseWheelMove(e, w); return; }
        slid += w.deltaY * 6.0f;
        if (const int s = (int) slid; s != 0) { slid -= (float) s; const int t = top; top -= s; lay(); if (top != t) repaint(); }
    }
    void resized() override
    {
        if (getWidth() < 50) return;
        auto h = line(0), f = line(2);
        close->setBounds(h.removeFromRight(close->wanted()));
        h.removeFromRight(2 * z.g);
        keep->setBounds(h.withTrimmedLeft(h.getWidth() - keep->wanted()));
        heads->setBounds(h.withWidth(heads->wanted()));
        const bool l = heads->at == 1;
        if (! l) {
            more->setBounds(f.removeFromRight(more->wanted()));
            const auto r = middle(false, true);
            const int g = juce::roundToInt((float) z.g * 0.5f);
            for (int i = 0; i < 20; ++i) {
                const int x = i % 5, y = i / 5, a = x * (r.getWidth() + g) / 5, b = (x + 1) * (r.getWidth() + g) / 5 - g, e = y * (r.getHeight() + g) / 4, q = (y + 1) * (r.getHeight() + g) / 4 - g;
                tiles[i]->setBounds(r.getX() + a, r.getY() + e, b - a, q - e);
                tiles[i]->resized();
            }
            return;
        }
        where->setBounds(f.removeFromRight(where->wanted())), f.removeFromRight(z.gap());
        bring->setBounds(f.removeFromRight(bring->wanted())), f.removeFromRight(z.gap());
        more->setBounds(f.removeFromRight(more->wanted()));
        find.letters(z.f3);
        find.setBounds(line(1));
        auto q = middle(true, true).withHeight(z.row());
        stars->setBounds(q.removeFromLeft(stars->wanted()));
        order->setBounds(q.withTrimmedLeft(juce::jmax(0, q.getWidth() - order->wanted())));
        lay();
    }
    void face(juce::Graphics& g) override
    {
        const bool l = heads->at == 1;
        auto f = line(2).toFloat().withRight((float) (more->getX()) - z.f4);
        const juce::String a = "CLICK: TAKE IT. ITS ARROW: ONLY HEAR IT. RIGHT CLICK: ITS NAME, KEEP IT.", b = l ? a : a + "   DRAG IT ONTO ANOTHER, OR ONTO THE PATTERN BELOW.";
        says(g, width(b, z.f4, Semi) <= f.getWidth() ? b : width(a, z.f4, Semi) <= f.getWidth() ? a : juce::String("CLICK: TAKE IT. ITS ARROW: ONLY HEAR IT."), f, z);
        if (! l) return;
        says(g, "WHAT YOU TAKE GOES IN KICK " + juce::String(k.kick() + 1), line(0).toFloat().withRight((float) close->getX() - 2.0f * (float) z.g), z, juce::Justification::centredRight);
        const auto r = list().toFloat();
        says(g, ! first ? juce::String("BEING READ") : (int) got.size() == whole ? juce::String(whole) + " KICKS" : juce::String((int) got.size()) + " OF " + juce::String(whole), stars->getBounds().toFloat().withX((float) stars->getRight() + z.f4).withWidth((float) (order->getX() - stars->getRight()) - z.f4 * 2.0f), z);
        if (got.empty() && first) {
            const auto t = starred && find.text().isEmpty() ? juce::String("NONE HAS A STAR YET") : find.text().isNotEmpty() ? "NOTHING ANSWERS \"" + find.text().toUpperCase() + "\"" : juce::String("NO KICK KEPT YET");
            text(g, t, r.withSizeKeepingCentre(r.getWidth(), z.f1 * 1.3f), z.f1, Bold, soft(), juce::Justification::centred);
        }
        if ((int) got.size() > seen) {
            const float h = r.getHeight() * (float) seen / (float) got.size(), y = r.getY() + (r.getHeight() - h) * (float) top / (float) ((int) got.size() - seen), w = 6.0f;
            g.setColour(button(true)), g.fillRoundedRectangle(r.getRight() - w, y, w, h, 3.0f);
        }
    }
    KickScreen& k;
private:
    Heads* heads;
    Big *keep, *more, *bring, *where, *stars;
    Words* order;
    Search find;
    Tile* tiles[20];
    std::vector<std::unique_ptr<Row>> rows;
    std::vector<std::shared_ptr<const LibEntry>> got;
    std::unique_ptr<juce::FileChooser> chooser;
    int top = 0, seen = 1, whole = 0;
    float slid = 0.0f;
    bool starred = false, first = false;
};

// ---- the screen ----
static const char* const DIALS[7] = { "HIT", "PUNCH", "PITCH DROP", "SUB", "TAIL", "DRIVE", "VOLUME" };
KickScreen::KickScreen(Window& ww) : Screen(ww), head(std::make_unique<SheetHead>(ww.ctx())), board(c, *this, P::PcModel | P::PcTwenty), pic(ww.ctx())
{
    setName("kick");
    head->setSize(900, 30);
    head->onBefore = [this] { befores(); };
    auto add = [this](const juce::String& n, const juce::String& t, const juce::String& say, std::function<void()> f, Big::Kind q = Big::Plain) -> Big* { auto& b = board.add<Big>(z, t, std::move(f), q); b.help.name = n, b.help.sentence = say; return &b; };
    for (int by : { -1, 1 }) {
        auto*& b = by < 0 ? prev : next;
        b = add(by < 0 ? "THE KICK BEFORE" : "THE NEXT KICK", "", "One of your twenty.", [this, by] { w.take({ Hand::Kick, (kick() + by + 20) % 20, 0, {} }); if (! plays()) c.proc.hear(0); }, Big::Bare);
        b->signed_ = true, b->sign = by < 0 ? Icon::left : Icon::right, b->signColour = Role::kick;
    }
    title = &board.add<Title>(z);
    title->help = { "THE KICK IN HAND", "A click: your twenty kicks, and the library.", {}, { "RIGHT CLICK", "ITS NAME, KEEP IT" }, {} };
    title->onClick = [this] { open(now == Twenty ? Nothing : Twenty); };
    title->onRename = [this](juce::String s) { c.proc.library->setName(LibSound::Kick, kick(), s); head->show({ Hand::Kick, kick(), 0, {} }); shown(); };
    title->acts = [this] { return acts(kick(), *title); };
    title->cargo = [this] { Cargo q; q.kind = Cargo::Kick, q.index = kick(), q.name = called(kick()), q.role = Role::kick; return q; };
    hear = add("HEAR IT", "HEAR IT", "Heard alone, once. A click on the picture does the same.", [this] { c.proc.hear(0); });
    hear->signed_ = true, hear->sign = Icon::play;
    all = add("ALL KICKS", "ALL KICKS", "Your twenty kicks, and the library.", [this] { open(now == Twenty ? Nothing : Twenty); });
    cop = add("COPY", "COPY", "The whole kick, to PASTE on another.", [this] { copy(false); });
    pas = add("PASTE", "PASTE", "The one copied takes this one's place.", [this] { copy(true); });
    addAndMakeVisible(pic);
    base = &board.add<Words>(z, knob(c, K(65), 0), juce::String("BASE"));
    base->say = { "" };
    base->part = "WHAT IT IS MADE FROM";
    const std::pair<XModel::Ad, int> of[7] = { { K(68), 0 }, { K(69), 0 }, { K(72), 0 }, { K(71), 0 }, { K(76), 3 }, { K(80), 0 }, { K(66), 3 } };
    static constexpr int to[7] = { HIT, PUNCH, DROP, SUB, TAIL, DRIVE, VOLUME };
    for (int i = 0; i < 7; ++i) {
        auto& d = *(dial[i] = &board.add<Round>(z, knob(c, of[i].first, of[i].second)));
        d.names = juce::StringArray(DIALS[i]);
        d.side = i == 2 ? Control::Two : Control::One;
        d.onName = [this, i] { open(Settings, to[i]); };
        d.onNote = d.onName;
    }
    auto val = [this](int page, int k) { return [this, page, k] { return c.x.val(K(page), k); }; };
    dial[0]->note = val(64, 3), dial[1]->note = val(64, 2), dial[2]->note = val(72, 1), dial[3]->note = val(71, 1), dial[4]->note = val(76, 0);
    dial[5]->note = [this] { const auto s = c.x.val(K(82), 0); return s.isNotEmpty() && s != "OFF" ? "SCREAM " + s : c.x.val(K(80), 1); };
    for (int p : { 64, 65, 66, 68, 69, 71, 72, 76, 80, 82 }) board.watch(K(p));
    dirt = &board.add<Small>(z, knob(c, K(65), 1), juce::String("DIRT"));
    dirt->arrow = true, dirt->onOpen = [this] { open(now == Made ? Nothing : Made); };
    raw = &board.add<Small>(z, knob(c, K(65), 2), juce::String("DARK TO RAW"));
    raw->onOpen = [this] { open(Settings, MORE); };
    die = add("DICE", "DICE", "A kick by chance: another BASE, another DIRT, between DARK and RAW as you put them.", [this] { dice(1); });
    back = add("ONE BACK", "ONE BACK", "What the dice gave before.", [this] { dice(-1); });
    before = add("BEFORE", "BEFORE", "As it was when you took it in hand: only heard, nothing moves.", [this] { head->before(true); });
    after = add("AFTER", "AFTER", "As it is now.", [this] { head->before(false); }, Big::Main);
    before->join = 1, after->join = 2;
    more = add("ALL ITS SETTINGS", "ALL ITS SETTINGS", "Part by part, under the picture: four dials at a time.", [this] { open(Settings); });
    more->opens = true;
    board.told = [this](const XModel::Moved& m) { told(m); };
    shows = juce::jlimit(0, 2, kept().getIntValue("clearShows", 0));
    pic.parts(shows == 1);
    pic.next(kept().getIntValue("clearNext", 1) != 0);
    const int r = juce::jlimit(0, 2, kept().getIntValue("clearRuler", 0));
    pic.stretch(r != 0);
    if (r > 0) pic.inMs(r == 2);
    pic.acts = [this] { MenuAsk a; a.items = { { .text = "WHAT THE PICTURE SHOWS", .act = [this] { open(Seen); } } }; return a; };
}
KickScreen::~KickScreen() { head->onBefore = {}; sheet.reset(), dead.clear(); }

int KickScreen::kick() const { return juce::jlimit(0, 19, c.x.m.kslot > 0 ? c.x.m.kslot - 1 : w.hand().n); }
juce::String KickScreen::called(int k) const
{
    auto& l = *c.proc.library;
    if (const auto s = l.nameOf(LibSound::Kick, k); s.isNotEmpty()) return s;
    if (c.x.twenty.there) if (const auto s = juce::String(juce::CharPointer_UTF8(c.x.twenty.name[k])).trim(); s.isNotEmpty()) return s;
    return l.proposed(LibSound::Kick, k);
}
LibSound KickScreen::sound(int k) const
{
    LibSound s;
    s.kind = LibSound::Kick, s.name = called(k);
    c.proc.silent(false, [&](Core& q) { s.block.setSize(q.kickSize()); if (q.kickRead(nullptr, 0, k, static_cast<uint8_t*>(s.block.getData())) == 0) s.block.reset(); });
    return s;
}
void KickScreen::listen(const LibSound& s)
{
    if (! s.there() || ! c.proc.library->listen(s)) return;
    juce::Timer::callAfterDelay(1100, [me = juce::Component::SafePointer<KickScreen>(this), n = ++ear] { if (me != nullptr && me->ear == n && ! me->head->isBefore()) me->c.proc.library->leave(); });
}
void KickScreen::put(const LibSound& s, int k)
{
    const auto was = called(k);
    if (! s.there() || ! c.proc.library->take(s, k)) { c.go.say(s.name + " CAN'T GO THERE", Tone::Bad); return; }
    c.go.say(s.name + " IS IN KICK " + juce::String(k + 1) + (was.isNotEmpty() && was != s.name ? " IN PLACE OF " + was + ". UNDO BRINGS IT BACK" : juce::String()), Tone::Good);
}
bool KickScreen::plays() const
{
    if (! c.x.beat.playing) return false;
    for (int b = 0; b < juce::jlimit(1, 4, (int) c.x.seq.bars[0]); ++b) if (c.x.seq.mask[0][b] != 0) return true;
    return false;
}
void KickScreen::dice(int by)
{
    if (by < 0 && c.x.val(K(65), 3) == "OWN") { c.go.say("THE DICE WASN'T THROWN YET"); return; }
    c.x.begin(K(65), 3), c.x.step(K(65), 3, by), c.x.end(K(65), 3);
    if (! plays()) c.proc.hear(0);
}
MenuAsk KickScreen::acts(int k, juce::Component& over)
{
    MenuAsk a;
    auto* o = &over;
    const auto n = called(k);
    const bool can = copiedSound().there() && copiedSound().kind == LibSound::Kick;
    a.title = "KICK " + juce::String(k + 1) + ": " + n;
    a.head = { { .text = "COPY", .act = [this, k, n] { copySound(c, -1, k); c.go.say(n + " COPIED"); } }, { .text = "PASTE", .act = [this, k] { put(copiedSound(), k); }, .dim = ! can, .why = "NO KICK IS COPIED YET" } };
    a.items.push_back({ .text = "RENAME", .act = [this, k, n, o] { c.go.rename(*o, n, [this, k](juce::String s) { c.proc.library->setName(LibSound::Kick, k, s); c.proc.library->again(); titleIs = {}; shown(); if (sheet != nullptr) sheet->resized(); if (auto* t = dynamic_cast<Twenties*>(sheet.get())) t->look(); }); } });
    a.items.push_back({ .text = "KEEP IT IN THE LIBRARY", .act = [this, k, n, o] { c.go.rename(*o, n, [this, k](juce::String s) { c.proc.library->keepFrom(LibSound::Kick, 0, k, s, [me = juce::Component::SafePointer<KickScreen>(this)](bool ok, const juce::String& q) { if (me != nullptr) me->c.go.say(q.isNotEmpty() ? q : juce::String(ok ? "KEPT IN YOUR LIBRARY" : "IT WASN'T KEPT"), ok ? Tone::Good : Tone::Bad); }); }); } });
    a.items.push_back({ .text = "COPY AS TEXT", .act = [this, k] { juce::SystemClipboard::copyTextToClipboard(Library::toText(sound(k))); c.go.say("A LINE OF TEXT TO SEND, TO PASTE IN A CHAT OR A MAIL", Tone::Good); } });
    LibSound s;
    juce::String said;
    const auto clip = juce::SystemClipboard::getTextFromClipboard().trim();
    a.items.push_back({ .text = "PASTE A TEXT HERE", .act = [this, k, clip] { LibSound q; juce::String why; if (c.proc.library->fromText(clip, q, why) && q.kind == LibSound::Kick) put(q, k); else c.go.say(why.isNotEmpty() ? why : juce::String("THE TEXT COPIED ISN'T A KICK"), Tone::Bad); }, .dim = ! Library::readText(clip, s, said) || s.kind != LibSound::Kick, .why = "THE TEXT COPIED ISN'T A KICK" });
    return a;
}

void KickScreen::shown()
{
    const int k = kick();
    head->show({ Hand::Kick, k, 0, {} });
    const auto n = called(k);
    if (title->number != juce::String(k + 1) || titleIs != n) { title->number = juce::String(k + 1); title->set(titleIs = n); title->repaint(); if (getWidth() > 0) resized(); }
}
void KickScreen::told(const XModel::Moved&)
{
    shown();
    for (auto* d : dial) d->look();
    const bool own_ = c.x.val(K(65), 3) == "OWN";
    back->nothing(own_ ? "THE DICE WASN'T THROWN YET" : "");
}
void KickScreen::befores()
{
    const bool b = head->isBefore();
    for (auto* q : { before, after }) { const auto f = (q == before) == b ? Big::Main : Big::Plain; if (q->kind != f) { q->kind = f; q->repaint(); } }
    pic.before(shows == 2 || b ? head->keptSound() : nullptr);
    pic.showBefore(b);
    if (sheet != nullptr) sheet->repaint();
}
void KickScreen::spots()
{
    static constexpr uint32_t OF[PARTS] = { KickView::Hit, KickView::Punch, KickView::Drop | KickView::Time, KickView::Sub | KickView::Tail, KickView::Tail | KickView::Split | KickView::End, 0, 0, 0, 0, 0, 0 };
    KickView::Calm q;
    q.on = true, q.em = z.f4, q.inset = (float) z.g * 0.5f;
    q.dim = now == Settings;
    q.spots = now == Nothing || now == Seen ? KickView::Hit | KickView::Punch | KickView::Drop | KickView::Sub | KickView::Tail : now == Settings ? OF[part] : 0;
    pic.calm(q);
}
void KickScreen::open(Open o, int to, const juce::String& page)
{
    if (to >= 0) part = to;
    const bool other = now != o || o == Settings;
    now = o;
    if (other) {
        if (sheet != nullptr) {
            sheet->setVisible(false);
            dead.push_back(std::move(sheet));
            juce::MessageManager::callAsync([me = juce::Component::SafePointer<KickScreen>(this)] { if (me != nullptr) me->dead.clear(); });
        }
        if (o == Made) sheet = std::make_unique<MadeOf>(*this);
        else if (o == Seen) sheet = std::make_unique<SeenAs>(*this);
        else if (o == Twenty) sheet = std::make_unique<Twenties>(*this);
        else if (o == Settings) sheet = kickSettings(*this, page);
        if (sheet != nullptr) addAndMakeVisible(*sheet);
    }
    all->kind = now == Twenty ? Big::Main : Big::Plain, all->repaint();
    resized();
}
bool KickScreen::escape()
{
    if (now == Nothing) return false;
    if (sheet != nullptr && sheet->up()) return true;   // (a page of it first)
    open(Nothing);
    return true;
}
bool KickScreen::key(const juce::KeyPress& k)
{
    if (k.getModifiers().isAnyModifierKeyDown()) return false;
    const int by = k.isKeyCode(juce::KeyPress::leftKey) ? -1 : k.isKeyCode(juce::KeyPress::rightKey) ? 1 : 0;
    if (by == 0) return false;
    (by < 0 ? prev : next)->onClick();
    return true;
}
bool KickScreen::copy(bool paste)
{
    if (! paste) { copySound(c, -1, kick()); c.go.say(called(kick()) + " COPIED"); return true; }
    if (! copiedSound().there() || copiedSound().kind != LibSound::Kick) c.go.say("NO KICK IS COPIED YET", Tone::Bad); else put(copiedSound(), kick());
    return true;
}
juce::Component* KickScreen::named(const juce::String& n)
{
    for (int i = 0; i < 7; ++i) if (n == DIALS[i]) return dial[i];
    const std::pair<const char*, juce::Component*> q[] = { { "TITLE", title }, { "K<", prev }, { "K>", next }, { "HEAR", hear }, { "ALL KICKS", all }, { "COPY", cop }, { "PASTE", pas }, { "PICTURE", &pic }, { "BASE", base }, { "DIRT", dirt }, { "RAW", raw },
                                                           { "DICE", die }, { "ONE BACK", back }, { "BEFORE", before }, { "AFTER", after }, { "SETTINGS", more }, { "PANEL", sheet.get() } };
    for (auto& [k, p] : q) if (n == k) return p;
    return nullptr;
}
void KickScreen::resized()
{
    if (getWidth() < 50 || getHeight() < 50) return;
    auto r = getLocalBounds().reduced(z.m, z.g);
    auto h = r.removeFromTop(z.b);
    const int a = juce::roundToInt(z.f1 * 1.15f);
    prev->em = next->em = z.f1;
    prev->setBounds(h.removeFromLeft(a)), next->setBounds(h.removeFromLeft(a));
    h.removeFromLeft(z.gap());
    for (auto* b : { pas, cop, all }) { b->setBounds(h.removeFromRight(b->wanted())); h.removeFromRight(z.gap()); }
    const int room = h.getWidth() - hear->wanted() - z.gap();
    title->setBounds(h.removeFromLeft(juce::jmin(title->wanted(), room)));
    h.removeFromLeft(z.gap());
    hear->setBounds(h.removeFromLeft(hear->wanted()));
    r.removeFromTop(z.g);
    const bool plain = now == Nothing;
    for (auto* q : { (juce::Component*) base, (juce::Component*) dirt, (juce::Component*) raw, (juce::Component*) die, (juce::Component*) back, (juce::Component*) before, (juce::Component*) after, (juce::Component*) more }) q->setVisible(plain);
    for (auto* d : dial) d->setVisible(plain);
    pic.setVisible(now != Twenty);
    spots();
    if (now == Twenty) { sheet->setBounds(r); return; }
    if (! plain) {
        // (the settings' measure, the picture over them never under 84)
        sheet->setBounds(r.removeFromBottom(juce::jlimit(200, juce::jmax(200, r.getHeight() - z.g - 84), z.half)));
        r.removeFromBottom(z.g);
        pic.setBounds(r);
        return;
    }
    auto f = r.removeFromBottom(z.b);
    r.removeFromBottom(z.g);
    more->setBounds(f.removeFromRight(more->wanted()));
    f.removeFromRight(z.g);
    for (auto* b : { (juce::Component*) dirt, (juce::Component*) raw, (juce::Component*) die, (juce::Component*) back }) { b->setBounds(f.removeFromLeft(wantedOf(*b))); f.removeFromLeft(z.gap()); }
    before->setBounds(f.removeFromLeft(before->wanted())), f.removeFromLeft(2);
    after->setBounds(f.removeFromLeft(after->wanted()));
    const int dh = dial[0]->wantedHeight();
    auto d = r.removeFromBottom(dh);
    for (int i = 0; i < 7; ++i) { const int x0 = i * d.getWidth() / 7, x1 = (i + 1) * d.getWidth() / 7; dial[i]->setBounds(d.getX() + x0, d.getY(), x1 - x0, dh); }
    r.removeFromBottom(z.g);
    base->setBounds(r.removeFromBottom(z.row()));
    r.removeFromBottom(z.g);
    pic.setBounds(r);
}
std::unique_ptr<Screen> kickScreen(Window& w) { return std::make_unique<KickScreen>(w); }
} // namespace win::clear
