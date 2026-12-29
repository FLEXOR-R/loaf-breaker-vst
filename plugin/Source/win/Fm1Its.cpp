// The FM-1's page (Fm1Parts.h): all it has: its twenty kicks, those that are the same as here grey, its patterns; and what goes, said whole.
#include "Fm1Parts.h"

namespace win
{
Fm1Panel::Tile::Tile(Ctx& cc, Fm1Panel& pp, int kd, int n) : Touch(cc), kind(kd), i(n), p(pp)
{
    setName(kind == 0 ? "fm1 kick" : "fm1 pattern");
    if (kind == 0) { wave = std::make_unique<Thumb>(c); addAndMakeVisible(*wave); }
    onClick = [this] { if (p.both.there != nullptr) c.proc.fm1State->hear(kind == 0 ? c.proc.kickRead(p.both.there.get(), i) : c.proc.patRead(p.both.there.get(), i)); };
    cargo = [this] {
        Cargo k;
        if (p.both.there == nullptr || (kind == 1 && ! written)) return k;
        k.kind = kind == 0 ? Cargo::Kick : Cargo::Pattern, k.from = Cargo::OnFm1, k.index = i, k.name = kind == 0 ? name : longName(1, i), k.role = kind == 0 ? Role::kick : Role::ink;
        k.block = std::make_shared<const juce::MemoryBlock>(kind == 0 ? c.proc.kickRead(p.both.there.get(), i) : c.proc.patRead(p.both.there.get(), i));
        if (wave != nullptr) k.picture = wave->picture(2.0f), k.scale = 2.0f;
        return k;
    };
    acts = [this] {
        MenuAsk a;
        if (p.both.there == nullptr) return a;
        a.title = (p.bak != nullptr ? "THE BACKUP'S " : "ITS ") + longName(kind, i);
        const juce::String same = "IT IS THE SAME HERE";
        const bool eq = (state & 7) == 0;
        auto it = [&](const juce::String& t, Desk::Side s, bool on) { a.items.push_back({ .text = t, .act = [this, s] { p.side(kind, i, s); }, .on = on, .dim = eq, .why = same }); };
        it("GET IT INTO " + longName(kind, i) + " HERE", Desk::ToHere, (state & 16) != 0), p.bak == nullptr ? it("SEND THE ONE HERE IN ITS PLACE", Desk::ToFm1, (state & 8) != 0) : void(), it("LEAVE IT", Desk::Leave, ! eq && (state & 24) == 0);
        Item to { .text = "GET IT INTO ..", .rule = true };
        for (int k = 0; k < (kind == 0 ? 20 : 64); ++k) to.sub.push_back({ .text = longName(kind, k), .act = [this, k] { p.move(kind, false, i, k); } });
        a.items.push_back(std::move(to));
        a.items.push_back({ .text = "KEEP IT IN THE LIBRARY", .act = [this] { p.shelve(kind, i, kind == 0 ? name : longName(1, i)); }, .dim = kind == 1 && ! written, .why = "IT IS EMPTY" });
        return a;
    };
}
void Fm1Panel::Tile::looks()
{
    const auto& q = p.both;
    int s = 0;
    juce::String n;
    for (auto& r : q.rows) if (r.kind == kind && r.i == i) {
        n = r.there;
        if (r.apart) s = (r.hereMoved ? 1 : 0) | (r.thereMoved ? 2 : 0), s = s == 0 ? 4 : s, s |= r.side == Desk::ToFm1 ? 8 : r.side == Desk::ToHere ? 16 : 0;
    }
    for (auto& m : p.moves) if (m.kind == kind && m.dst == Desk::FM1 && m.to == i) s |= 8;
    const bool moved = seen != p.serial;
    if (s == state && n == name && ! moved) return;
    state = s, name = n;
    if (moved && kind == 0) wave->kick(q.there == nullptr ? std::shared_ptr<const juce::MemoryBlock>() : std::make_shared<const juce::MemoryBlock>(c.proc.kickRead(q.there.get(), i)));
    seen = p.serial;
    if (kind == 0) wave->grey((state & 7) == 0);
    resized();
    repaint();
    tell();
}
void Fm1Panel::Tile::resized() { if (wave != nullptr) wave->setBounds(6, 16, juce::jmax(0, getWidth() - 12 - (state ? 11 : 0)), juce::jmax(0, getHeight() - 18)); }
void Fm1Panel::Tile::paint(juce::Graphics& g)
{
    painted(*this);
    const auto r = getLocalBounds().toFloat();
    const bool df = state != 0;          // (also one the same on both, about to be written over)
    if (kind == 0) {
        box(g, r, df || over || aim ? Role::field : Role::card, aim ? Role::value : df ? Role::heldLine : Role::N, 3.0f, 1.0f, aim);
        text(g, juce::String(i + 1), { 3.0f, 0.0f, 16.0f, 16.0f }, 13.0f, Semi, df ? Role::ink : Role::dim, juce::Justification::centredRight);
        text(g, cut(fit({ name, name.replace(" + ", "+"), name.upToFirstOccurrenceOf(" ", false, false) }, r.getWidth() - 25.0f, 13.0f, Bold), r.getWidth() - 25.0f, 13.0f, Bold), { 23.0f, 0.0f, r.getWidth() - 24.0f, 16.0f }, 13.0f, Bold, df ? Role::ink : Role::mid);
        if (df) diff(g, { r.getWidth() - 8.0f, r.getHeight() - 7.0f }, (state & 3) == 2);
    } else {
        box(g, r, df || over || aim ? Role::field : written ? Role::card : Role::well, aim ? Role::value : df ? Role::heldLine : Role::N, 3.0f, 1.0f, aim);
        const bool pictured = written && r.getHeight() >= 24.0f;
        text(g, "P" + juce::String(i + 1), pictured ? r.withHeight(16.0f) : r, 13.0f, Bold, df ? Role::ink : written ? Role::mid : Role::faint, juce::Justification::centred);
        if (pictured) patDrawn(g, juce::Rectangle<float>(std::round((r.getWidth() - 32.0f) * 0.5f), 16.0f, 32.0f, juce::jmin(9.0f, r.getHeight() - 18.0f)), pic, true);
        if (df) diff(g, { r.getWidth() - 7.0f, 7.0f }, (state & 3) == 2);
    }
    if (ringed()) ring(g, r);
}
Help Fm1Panel::Tile::helpNow()
{
    Help h;
    h.name = "ITS " + longName(kind, i);
    h.value = kind == 0 ? name : written ? juce::String() : juce::String("EMPTY");
    const juce::String goes = (state & 8) ? " It will be written over when you send." : (state & 16) ? " It will come here when you press GET." : "";
    h.sentence = (state & 7) == 0 ? juce::String(kind == 1 && ! written ? "Empty, here too." : "The same here.") + goes : (state & 7) == 1 ? "Changed here since the last exchange." + goes : (state & 7) == 2 ? "Changed on the FM-1 since the last exchange." + goes
                 : (state & 7) == 3 ? "Changed on both sides since the last exchange." + goes : "Not the same as here." + goes;
    h.key = { "CLICK", "HEAR IT", "DRAG", "ONTO ONE OF YOURS" };
    return h;
}
bool Fm1Panel::Tile::takes(const Cargo& k, juce::Point<int>) { return p.both.there != nullptr && p.bak == nullptr && k.from == Cargo::Here && k.index >= 0 && k.kind == (kind == 0 ? Cargo::Kick : Cargo::Pattern); }
juce::String Fm1Panel::Tile::would(const Cargo&, juce::Point<int>) { return "Let go: it goes to the FM-1's " + longName(kind, i) + (kind == 0 ? ", over " + name : juce::String()) + ", when you press SEND."; }
void Fm1Panel::Tile::given(const Cargo& k, juce::Point<int>) { p.move(kind, true, k.index, i); }

Fm1Panel::Its::Its(Ctx& cc, Fm1Panel& pp) : c(cc), p(pp), board(cc, *this)
{
    setName("fm1 its");
    tabs = &board.add<Tabs>(juce::StringArray { "ITS KICKS", "ITS PATTERNS", "WHAT GOES" }, [this](int i) { show(i); });
    tabs->help = { "ALL THE FM-1 HAS", "Its twenty kicks, its 64 patterns: grey, the same as here. WHAT GOES: all of what will be done, before it is.", {}, {}, {} };
    for (int i = 0; i < 20; ++i) { kicks.push_back(std::make_unique<Tile>(c, p, 0, i)); clip.addChildComponent(*kicks.back()); }
    clip.setInterceptsMouseClicks(false, true);
    addAndMakeVisible(clip);
}
void Fm1Panel::Its::show(int t)
{
    tabs->show(t);
    y = 0;
    if (t == 1 && pats.empty()) for (int i = 0; i < 64; ++i) { pats.push_back(std::make_unique<Tile>(c, p, 1, i)); clip.addChildComponent(*pats.back()); }
    tell();
    resized();
    repaint();
}
void Fm1Panel::Its::tell()
{
    const int t = tab();
    const bool has = p.both.there != nullptr;
    if (t == 0) for (auto& k : kicks) k->looks();
    if (t == 1) {
        if (patsOf != p.serial && has) {                     // (their pictures: once a reading, once in sight)
            c.proc.silent(false, [this](Core& q) {
                const auto& i = *p.both.there;
                juce::HeapBlock<uint8_t> b(q.patSize());
                for (auto& k : pats) {
                    lb_patinfo_t o {};
                    k->written = q.patRead(static_cast<const uint8_t*>(i.getData()), (uint32_t) i.getSize(), k->i, b) != 0 && q.patInfo(b, &o) != 0;
                    int hits = 0;
                    for (int z = 4; z < 36; ++z) hits += o.pic[z];
                    k->written = k->written && (hits != 0 || o.kick || o.brk || o.bseq || o.hits[4]);
                    std::memcpy(k->pic, o.pic, sizeof k->pic);
                    k->repaint();
                }
            });
            patsOf = p.serial;
        }
        for (auto& k : pats) k->looks();
    }
    for (auto& k : kicks) k->setVisible(t == 0 && has);
    for (auto& k : pats) k->setVisible(t == 1 && has);
    clip.setVisible(t < 2 && has);
    goes = list(getWidth() - 26);
    resized();
    repaint();
}
std::vector<Fm1Panel::Its::Say> Fm1Panel::Its::list(int w) const
{
    std::vector<Say> v;
    const auto& l = p.lists();
    auto put = [&](const char* title, const juce::StringArray& a, Role c_) {
        if (a.isEmpty()) return;
        v.push_back({ title, Role::ink, true });
        for (auto& s : a) for (auto& q : win::lines(s, (float) w, 13.0f, Medium, 6)) v.push_back({ q, c_, false });
    };
    if (l.ok) {
        const bool to = l.out != nullptr, from = p.toGet() > 0 || l.way == Desk::Way::GetAll;
        put(to && from ? "GOES AND COMES" : from ? "COMES HERE" : "GOES AS IT IS", l.goes, Role::mid);
        put(from && ! to ? "COMES CHANGED" : "GOES, NOT QUITE THE SAME", l.changed, Role::ink);
        put("STAYS WHERE IT IS", l.stays, Role::mid);
        put("IS WRITTEN OVER", l.replaces, Role::mid);
        if (l.then.isNotEmpty()) put("THEN", { l.then }, Role::mid);
        if (l.playing) put("IT IS PLAYING", { "Its music is stopped first: nothing is sent to an FM-1 that plays." }, Role::ink);
    } else if (l.what.isNotEmpty()) v.push_back({ l.what, Role::mid, false });
    return v;
}
void Fm1Panel::Its::mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& d)
{
    const int was = y;
    y -= juce::roundToInt(d.deltaY * 180.0f);
    resized();
    if (y != was) repaint();
}
void Fm1Panel::Its::resized()
{
    const int W = getWidth(), H = getHeight(), hh = 21;
    int tw = 0;
    for (auto& s : tabs->names) tw += juce::roundToInt(width(s, tabs->size, Bold)) + 14;
    tabs->setBounds(2, 0, juce::jmin(tw, W - 4), 20);
    clip.setBounds(0, hh, W, juce::jmax(0, H - hh - 2));
    auto lay = [&](std::vector<std::unique_ptr<Tile>>& v, int nc, float least) {
        const int nr = ((int) v.size() + nc - 1) / nc;
        const float h = juce::jmax(least, (float) (H - hh - 2) / (float) nr);   // (no room for all: scrolled)
        tall = juce::roundToInt(h * (float) nr), y = juce::jlimit(0, juce::jmax(0, tall - (H - hh - 2)), y);
        const float w = (float) (W - 6 - (tall > H - hh ? 5 : 0)) / (float) nc;
        for (int i = 0; i < (int) v.size(); ++i) {
            const int a = juce::roundToInt(4.0f + (float) (i % nc) * w), b = juce::roundToInt((float) (i / nc) * h);
            v[(size_t) i]->setBounds(a, b - y, juce::roundToInt(4.0f + (float) (i % nc + 1) * w) - a - 2, juce::roundToInt((float) (i / nc + 1) * h) - b - 2);
        }
    };
    if (tab() == 0) lay(kicks, W >= 500 ? 5 : W >= 340 ? 4 : 2, 27.0f);
    else if (tab() == 1) lay(pats, 8, 15.0f);
    else goes = list(W - 26), tall = (int) goes.size() * 18, y = juce::jlimit(0, juce::jmax(0, tall - (H - 24)), y);
}
void Fm1Panel::Its::paint(juce::Graphics& g)
{
    painted(*this);
    const float W = (float) getWidth();
    const float end = (float) tabs->getRight() + 10.0f;
    if (tab() < 2) {
        const juce::StringArray s = p.both.there == nullptr ? juce::StringArray { "" } : juce::StringArray { "GREY: EQUAL. DRAG ONE LEFT", "GREY: EQUAL", "" };
        text(g, fit(s, W - 8.0f - end, 13.0f, Medium), { end, 0.0f, W - 8.0f - end, 20.0f }, 13.0f, Medium, Role::dim, juce::Justification::centredRight);
        if (clip.isVisible()) Bar::draw(g, clip.getBounds().withTrimmedRight(1), (float) y, tall);
        if (p.both.there == nullptr) text(g, "KNOWN ONCE IT IS READ", { 10.0f, 28.0f, W - 20.0f, 18.0f }, 14.0f, Semi, Role::dim);
        return;
    }
    if (goes.empty()) { text(g, "NOTHING IS TO BE SENT NOR GOT", { 10.0f, 28.0f, W - 20.0f, 18.0f }, 14.0f, Semi, Role::dim); return; }
    const juce::Rectangle<int> r(0, 22, getWidth(), getHeight() - 24);
    g.saveState();
    g.reduceClipRegion(r);
    for (size_t i = 0; i < goes.size(); ++i) {
        const float at = (float) (r.getY() + (int) i * 18 - y);
        if (at > -18.0f && at < (float) r.getBottom()) text(g, goes[i].s, { goes[i].title ? 10.0f : 16.0f, at, W - 20.0f, 18.0f }, goes[i].title ? 14.0f : 13.0f, goes[i].title ? Bold : Medium, goes[i].c);
    }
    g.restoreState();
    Bar::draw(g, r, (float) y, (int) goes.size() * 18);
}
} // namespace win
