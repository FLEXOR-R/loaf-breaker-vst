#include "Waves.h"

namespace win
{
namespace
{
XModel::Ad kick(int a) { return XModel::ad(1, a); }
// the gauge's place of the value nearest to v (its list gives both); no list yet: where it is
float gaugeOf(XModel& x, XModel::Ad a, int k, double v)
{
    const auto* l = x.list(a, k);
    float g = juce::jmax(0.0f, x.norm(a, k));
    if (l == nullptr) return g;
    double best = 1.0e9;
    for (int i = 0; i < l->v.size() && i < (int) l->at.size(); ++i)
        if (const auto q = XModel::read(l->v[i]); q.ok && std::abs(q.v - v) < best) best = std::abs(q.v - v), g = l->at[(size_t) i];
    return g;
}
// END: its gauge folds (AIR on one side, ms on the other, OFF between): pulled by its list
struct EndValue : Value
{
    explicit EndValue(ValueRef v) : k(std::move(v)) {}
    ValueRef k;
    int n() { auto* l = k->list(); return l != nullptr ? l->size() : 0; }
    juce::String name() override { return "END"; }
    juce::String text() override { return k->text(); }
    float at() override { const int q = n(); return q > 1 ? (float) juce::jmax(0, k->index()) / (float) (q - 1) : 0.0f; }
    const juce::StringArray* list() override { return k->list(); }
    int index() override { return k->index(); }
    void whenListed(std::function<void()> f) override { k->whenListed(std::move(f)); }
    int state() override { return k->state(); }
    juce::String why() override { return k->why(); }
    juce::String sentence() override { return "Pull it where the kick must stop. Just before the next kick it catches: AIR, right at any tempo."; }
    juce::String start() override { return k->start(); }
    void begin() override { k->begin(); }
    void end() override { k->end(); }
    void set(int i) override { k->set(i); }
    void put(float g) override { if (const int q = n(); q > 1) if (const int i = juce::jlimit(0, q - 1, juce::roundToInt(g * (float) (q - 1))); i != k->index()) k->set(i); }
    void step(int s) override { k->step(s); }
    int nearest(const juce::String& t) override { return k->nearest(t); }
    bool toStart() override { return k->toStart(); }
    bool concerns(const XModel::Moved& m) override { return k->concerns(m); }
    const XModel::Ad* address() const override { return k->address(); }
};
const Role PART[4] = { Role::hit, Role::punch, Role::sub, Role::grit };
void dots(juce::Graphics& g, float x, float y0, float y1) { for (float y = y0; y < y1; y += 7.0f) g.fillRect(x, y, 1.0f, juce::jmin(4.0f, y1 - y)); }
}

KickView::KickView(Ctx& cc) : Touch(cc)
{
    setName("kick");
    setOpaque(true);
    cut = ui::settings().getUserSettings()->getBoolValue("oneKickParts", false);
    help = { "THE KICK", "As it is heard, up to the next one. A click plays it.", {}, { "CLICK", "PLAY IT", "PULL THE RULER", "ZOOM" }, {} };
    board = std::make_unique<Board>(c, *this, Pics::PcModel | Pics::PcSeq);
    auto k = [&](int a, int n) { return knob(c, kick(a), n); };
    auto hook = [&](Handle*& h, ValueRef x, ValueRef y, Role r, const char* part, const juce::StringArray& names, Handle::Shape s = Handle::Ring) {
        h = &board->add<Handle>(std::move(x), std::move(y), r, s);
        h->part = part, h->names = names;
        h->stem = (int) TOP - 4;
    };
    auto up = [this](float env) { return [this, env](juce::Point<float> p) { return juce::jlimit(0.0f, 1.0f, (cy() - p.y) / ((amp() - 2.0f) * env)); }; };
    auto yOf = [this](float v) { return cy() - v * (amp() - 2.0f); };
    // a layer: its level up, its decay sideways, at a known part of its decay: so that the ring stands on its line
    auto layer = [&](Handle*& h, int a, int kd, Role r, const char* part, float share, float env, double none) {
        hook(h, k(a, kd), k(a, 0), r, part, { part });
        h->toX = [this, a, kd, share](juce::Point<float> p) { return gaugeOf(c.x, kick(a), kd, juce::jmax(0.0, msAt(p.x)) / share); };
        h->toY = up(env);
        h->where = [this, a, kd, share, env, none, yOf] { return juce::Point<float>(xAt(ms(a, kd, none) * share), yOf(level(a) * env)); };
    };
    layer(grit, 75, 2, Role::grit, "GRIT", 0.4f, std::exp(-SHAPE * 0.4f), 256.0);
    layer(punch, 69, 2, Role::punch, "PUNCH", 0.4f, std::exp(-SHAPE * 0.4f), 97.0);
    layer(hit, 68, 2, Role::hit, "HIT", 1.0f, 0.9f, 3.0);
    hook(sub, nullptr, k(71, 0), Role::sub, "SUB", { "SUB" });
    auto tSub = [this] { return juce::jmin(gap * 0.47, ms(71, 2, 578.0) * 0.35); };
    sub->toY = [this, tSub](juce::Point<float> p) { return juce::jlimit(0.0f, 1.0f, (cy() - p.y) / ((amp() - 2.0f) * std::exp(-SHAPE * (float) (tSub() / ms(71, 2, 578.0))))); };
    sub->where = [this, tSub, yOf] { const double t = tSub(); return juce::Point<float>(xAt(t), yOf(level(71) * std::exp(-SHAPE * (float) (t / ms(71, 2, 578.0))))); };
    // TAIL: pulled anywhere, the line goes through the hand: one setting, its slope and its length
    hook(tail, k(76, 3), nullptr, Role::tail, "TAIL", { "TAIL" }, Handle::Diamond);
    auto tTail = [this] { return tailT > 0.0 ? tailT : juce::jmax(10.0, juce::jmin(gap, msAt(end->where().x)) - 21.0 * gap / 353.0); };
    tail->toX = [this](juce::Point<float> p) {
        const float v = juce::jlimit(0.02f, 0.98f, (cy() - p.y) / juce::jmax(1.0f, (amp() - 2.0f) * juce::jmax(0.05f, level(71))));
        return gaugeOf(c.x, kick(76), 3, -SHAPE * juce::jmax(1.0, msAt(p.x)) / std::log(v));
    };
    tail->where = [this, tTail, yOf] { const double t = tTail(); return juce::Point<float>(xAt(t), yOf(level(71) * std::exp(-SHAPE * (float) (t / ms(71, 2, 578.0))))); };
    tail->onPull = [this](juce::Point<float> p) { tailT = juce::jlimit(5.0, juce::jmax(6.0, juce::jmin(gap, msAt((float) getWidth() - 12.0f))), msAt(p.x)); };
    // the fall of the pitch: how high it begins, how long it takes
    hook(drop, nullptr, k(72, 0), Role::ink, "PITCH", { "DROP" });
    auto tDrop = [this] { return juce::jmin(16.5, ms(72, 1, 120.0) * 0.15); };
    auto fall = [this](double t) { const auto w = c.x.val(kick(106), 1); const double T = ms(72, 1, 120.0), q = juce::jlimit(0.0, 1.0, t / (T * 0.5)); return w == "LINEAR" ? 1.0 - q : w == "SNAP" ? 1.0 - q * q * q : std::exp(-4.605 * t / T); };
    drop->toY = [this, tDrop, fall](juce::Point<float> p) {
        const double s = juce::jlimit(0.0, 1.0, (double) (cy() + amp() - 2.0f - p.y) / (double) (2.0f * amp() - 8.0f)) * 38.04, r = (std::pow(2.0, s / 12.0) - 1.0) / juce::jmax(0.02, fall(tDrop()));
        return gaugeOf(c.x, kick(72), 0, r <= 0.0 ? -50.0 : juce::jlimit(-50.0, 50.0, std::log2(r * 0.5) / 0.04));
    };
    drop->where = [this, tDrop] { const double t = tDrop(); return juce::Point<float>(xAt(t), yPitch(pitch().semis(t))); };
    hook(time, k(72, 1), nullptr, Role::ink, "PITCH", { "TIME" });
    time->toX = [this](juce::Point<float> p) { return gaugeOf(c.x, kick(72), 1, msAt(p.x) * 2.0); };
    time->where = [this] { const double t = ms(72, 1, 120.0) * 0.5; return juce::Point<float>(xAt(t), yPitch(pitch().semis(t))); };
    // where the tail's mode begins: SPLIT AT, DIRT RISE, CHOP AT
    hook(split, k(76, 1), nullptr, Role::tail, "TAIL", {}, Handle::Diamond);
    split->toX = [this](juce::Point<float> p) { return gaugeOf(c.x, kick(76), 1, msAt(p.x)); };
    split->where = [this] { return juce::Point<float>(xAt(ms(76, 1, 200.0)), cy()); };
    // another kick's attack: where one gives way to the other
    hook(cross, k(79, 1), nullptr, Role::ink, "ATTACK FROM", { "CROSS" }, Handle::Bar);
    cross->toX = [this](juce::Point<float> p) { return gaugeOf(c.x, kick(79), 1, msAt(p.x)); };
    cross->where = [this] { return juce::Point<float>(xAt(ms(79, 1, 10.0)), cy()); };
    hook(end, std::make_shared<EndValue>(k(77, 0)), nullptr, Role::ink, "TAIL", { "END" }, Handle::Bar);
    end->toX = [this](juce::Point<float> p) {
        const auto* l = c.x.list(kick(77), 0);
        if (l == nullptr || l->v.size() < 2) return end->v->at();
        const double t = msAt(p.x), edge = 12.0 / px;
        const bool off = t >= gap - 0.5 * edge && t <= gap + edge, air = t > gap * 0.85 && t < gap;
        int at = juce::jmax(0, c.x.index(kick(77), 0));
        double best = 1.0e9;
        for (int i = 0; i < l->v.size(); ++i) {
            const auto q = XModel::read(l->v[i]);
            if (off ? ! q.ok : q.ok && (q.unit == XModel::Num::Percent) == air) {
                const double d = off ? 0.0 : std::abs((air ? gap * (1.0 - q.v / 200.0) : q.v) - t);
                if (d < best) best = d, at = i;
            }
        }
        return (float) at / (float) (l->v.size() - 1);
    };
    end->where = [this] {
        const auto q = XModel::read(c.x.val(kick(77), 0));
        return juce::Point<float>(xAt(! q.ok ? gap : q.unit == XModel::Num::Percent ? gap * (1.0 - q.v / 200.0) : q.v), cy());
    };
    for (auto* h : { grit, punch, hit, sub, tail, drop, time, split, cross, end }) {
        auto was = h->onPull;
        h->onPull = [this, h, was](juce::Point<float> p) {
            if (was) was(p);
            if (h == end) {
                const auto t = c.x.val(kick(77), 0);
                const auto q = XModel::read(t);
                h->words = ! q.ok ? juce::String("NO END") : q.unit == XModel::Num::Percent
                    ? "AIR " + juce::String(juce::roundToInt(q.v)) + "%, OVER " + juce::String(juce::roundToInt(gap * q.v / 200.0)) + " MS BEFORE THE NEXT KICK" : "END " + t;
            } else if (h == tail) h->words = "TAIL " + c.x.val(kick(76), 3);
            else if (h->up != nullptr) h->words = h->part + " " + h->up->text() + ", " + h->v->text();
            else h->words = (h->names.isEmpty() ? h->v->name() : h == drop ? juce::String("PITCH DROP") : h->names[0]) + " " + h->v->text();
            for (auto* o : { grit, punch, hit, sub, tail, drop, time, split, cross, end }) if (o != h) o->place();
            repaint();
        };
    }
    board->watch(kick(106));
    board->watch(kick(79));
    // its few buttons, in the ruler's line
    auto small = [&](const juce::String& w, const char* say, std::function<void()> f) {
        auto* b = &board->add<Button>(w, std::move(f));
        b->size = 13.0f;
        b->help.sentence = say;
        return b;
    };
    bNext = small("NEXT KICK", "The next kick drawn after it, or this one alone, to its last ms.", [this] { next(! showNext); });
    bParts = small("PARTS", "The wave cut in its parts, each in its colour: HIT, PUNCH, SUB, TAIL, GRIT.", [this] { parts(! cut); });
    bMinus = small("-", "Further: more of its tail seen.", [this] { zoom(z / 1.5f); });
    bPlus = small("+", "Closer.", [this] { zoom(z * 1.5f); });
    bMinus->help.name = "ZOOM OUT", bPlus->help.name = "ZOOM IN";
    bNext->on(showNext), bParts->on(cut);
    acts = [this] {
        MenuAsk a;
        a.title = "THE KICK";
        a.items.push_back({ .text = "PLAY IT", .act = [this] { c.proc.hear(0); } });
        a.items.push_back({ .text = "THE RULER IN MS", .act = [this] { inMs(! isMs); }, .on = isMs, .rule = true });
        a.items.push_back({ .text = "THE WHOLE KICK", .act = [this] { next(false); zoom(1.0f); } });
        Item l { .text = "HOW WAVES ARE DRAWN", .right = wave::names()[wave::picked(wave::Sounds)], .rule = true };
        for (int i = 0; i < ui::WAVE_N; ++i) l.sub.push_back({ .text = wave::names()[i], .act = [this, i] { wave::pick(wave::Sounds, i); if (cut) parts(false); ++rev; repaint(); }, .on = ! cut && wave::picked(wave::Sounds) == i });
        a.items.push_back(std::move(l));
        return a;
    };
    board->told = [this](const XModel::Moved& m) { told(m); };
}
KickView::~KickView() = default;

float KickView::level(int a, int k) { return juce::jlimit(0.0f, 1.0f, c.x.norm(kick(a), k)); }
double KickView::ms(int a, int k, double none) { const auto q = XModel::read(c.x.val(kick(a), k)); return q.ok && q.v > 0.0 ? q.v : none; }
KickView::Fall KickView::pitch()         // (dsp/kick.c: DROP 0 falls from three times the note, TIME to a hundredth of it)
{
    const auto w = c.x.val(kick(106), 1);
    return { w == "LINEAR" ? 1 : w == "SNAP" ? 2 : 0, ms(72, 1, 120.0), 2.0 * std::pow(2.0, XModel::read(c.x.val(kick(72), 0)).v * 0.04) };
}
double KickView::Fall::semis(double t) const
{
    const double q = juce::jlimit(0.0, 1.0, t / (T * 0.5)), f = way == 1 ? 1.0 - q : way == 2 ? 1.0 - q * q * q : std::exp(-4.605 * t / T);
    return 12.0 * std::log2(1.0 + from * f);
}
float KickView::yPitch(double s) const { return cy() + amp() - 2.0f - (float) (s / 38.04) * (2.0f * amp() - 8.0f); }
double KickView::whole() const { return pic != nullptr ? juce::jmax(60.0, (double) (pic->len > 0 ? pic->len : pic->ms)) : 400.0; }

// from a kick to the next: the tempo, and the pattern's kicks (the wait the most of them have); none in it: a beat
static double gapOf(const lb_seq_t& q, double bpm)
{
    const double st = 15000.0 / juce::jlimit(20.0, 400.0, bpm > 0.0 ? bpm : 170.0);
    const int n = 16 * juce::jlimit(1, 4, q.bars[0]);
    std::vector<double> at;
    for (int i = 0; i < n; ++i)
        if (q.mask[0][i >> 4] >> (i & 15) & 1) { const int h = 1 + (q.sb[0][i] & 3); for (int j = 0; j < h; ++j) at.push_back(i + (double) j / h); }
    if (at.empty()) return st * 4.0;
    std::map<int, int> waits;
    for (size_t i = 0; i < at.size(); ++i) ++waits[juce::roundToInt(((i + 1 < at.size() ? at[i + 1] : at[0] + n) - at[i]) * 12.0)];
    int best = 48, many = 0;
    for (auto& [w, k] : waits) if (k > many) many = k, best = w;
    return juce::jlimit(30.0, 3900.0, st * best / 12.0);
}

void KickView::told(const XModel::Moved& m)
{
    bool again = false;
    if (m.all) for (auto [a, k] : { std::pair { 68, 2 }, { 69, 2 }, { 71, 2 }, { 75, 2 }, { 76, 3 }, { 72, 0 }, { 72, 1 }, { 77, 0 } }) c.x.list(kick(a), k);   // (there before a hand needs them)
    if (m.has(Pics::PcModel | Pics::PcSeq)) {
        const double g = gapOf(c.x.seq, c.x.m.bpm), s = 15000.0 / juce::jlimit(20.0, 400.0, c.x.m.bpm > 0.0f ? (double) c.x.m.bpm : 170.0);
        if (std::abs(g - gap) > 0.05 || std::abs(s - step) > 0.05) gap = g, step = s, again = true;
        if (slot != c.x.m.kslot) slot = c.x.m.kslot, tailT = -1.0, from = 0.0, again = true;
    }
    if (m.pics || m.all) {
        auto take = [&](std::shared_ptr<const Pics::Pic>& p, std::shared_ptr<const Pics::Pic> q) { if (q != nullptr && q != p) { p = std::move(q); return true; } return false; };
        bool n = false;
        for (size_t i = 0; i < asks.size(); ++i) {
            const auto& a = asks[i];
            n |= take(a.of == Pics::PicAsk::Block ? kept : a.part > 0 ? alone[a.part - 1] : pic, c.x.pic(a));
        }
        if (n) { ++rev; again = again || ! showNext; repaint(); }
    }
    const bool st = c.x.val(kick(79), 0) != "OFF" && c.x.val(kick(79), 0).isNotEmpty(), sp = c.x.state(kick(76), 1) < 3 && XModel::read(c.x.val(kick(76), 1)).ok;
    if (other != st) other = st, again = true;
    if (const bool v = st && wants(Cross); cross->isVisible() != v) cross->setVisible(v), again = true;
    if (const bool v = ! st && wants(Hit); hit->isVisible() != v) hit->setVisible(v), again = true;
    if (const bool v = sp && wants(Split); split->isVisible() != v) split->setVisible(v), again = true;
    if (again) lay();
    else if (m.settings || m.all) { for (auto* h : { grit, punch, hit, sub, tail, drop, time, split, cross, end }) h->place(); tags(); }
    repaint();
}
void KickView::ask()
{
    // (rungs: a hand that stretches the ruler doesn't ask a new picture at each pixel)
    const double w = msAt((float) getWidth()), need = (showNext ? juce::jmin(w, gap) : w) + 8.0;
    int l = 4000;
    for (int q : { 3200, 2300, 1600, 1150, 800, 550, 380, 260, 180, 120 }) if ((double) q >= need) l = q;
    std::vector<Pics::PicAsk> a { { .of = Pics::PicAsk::InHand, .ms = l, .n = 2000 } };
    if (keptIs != nullptr) a.push_back({ .of = Pics::PicAsk::Block, .ms = l, .n = 2000, .block = keptIs });
    if (cut) for (uint8_t i = 1; i <= 4; ++i) a.push_back({ .of = Pics::PicAsk::InHand, .ms = l, .n = 1000, .part = i });
    if (a.size() == asks.size() && std::equal(a.begin(), a.end(), asks.begin(), [](auto& p, auto& q) { return p.key() == q.key(); })) return;
    asks = std::move(a);
    board->view.pictures(asks);
}
void KickView::lay()
{
    if (getWidth() < 40 || getHeight() < 20) return;
    const float w = (float) getWidth();
    const double span = showNext ? gap : juce::jmax(whole(), gap) * 1.02;
    px = (float) ((still_.on ? (showNext ? 0.86 : 1.0) * (double) (w - 2.0f * x0) : showNext ? 0.76 * (double) w : (double) w - x0 - 8.0) / span) * z;
    // (never past the longest picture there is: 4 s)
    from = juce::jlimit(0.0, juce::jmax(0.0, 4000.0 - (double) (w - x0) / px), from);
    ask();
    for (auto* h : { grit, punch, hit, sub, tail, drop, time, split, cross, end }) {
        if (still_.on) h->stem = h->foot = -1; else if (h->foot >= 0 || h == end || h == cross) h->stem = 2, h->foot = getHeight() - 2;
        h->place();
    }
    tags();
    ++rev;
    repaint();
}
void KickView::resized()
{
    const bool room = getWidth() >= 560 && rulerOn;
    int x = getWidth() - 4;
    if (still_.on) for (auto* b : { bPlus, bMinus, bParts, bNext }) b->setVisible(false); else
    for (auto* b : { bPlus, bMinus, bParts, bNext }) {
        const int w = b == bPlus || b == bMinus ? 20 : b->wantedWidth() - 4;
        b->setBounds(x - w, getHeight() - 18, w, 17);
        b->setVisible(rulerOn && (room || b == bPlus || b == bMinus));
        x -= w + 3;
    }
    lay();
}
void KickView::before(std::shared_ptr<const juce::MemoryBlock> k) { if (keptIs == k) return; keptIs = std::move(k); if (keptIs == nullptr) kept = nullptr; ++rev; ask(); repaint(); }
void KickView::showBefore(bool h) { if (holdBefore == h) return; holdBefore = h; ++rev; repaint(); }
void KickView::parts(bool b) { if (cut == b) return; cut = b; bParts->on(b); ui::settings().getUserSettings()->setValue("oneKickParts", b); ++rev; ask(); repaint(); }
void KickView::next(bool b) { if (showNext == b) return; showNext = b; bNext->on(b); z = 1.0f, from = 0.0; lay(); }
void KickView::zoom(float t)
{
    const double mid = juce::jmin(gap * 0.5, msAt((float) getWidth() * 0.4f));
    const float at = xAt(mid);
    z = juce::jlimit((float) juce::jmin(1.0, gap * 1.3 / 4000.0), 24.0f, std::abs(t - 1.0f) < 0.02f ? 1.0f : t);
    lay();
    from = from > 0.0 || z > 2.0f ? juce::jmax(0.0, mid - (double) (at - x0) / px) : 0.0;
    lay();
}
void KickView::calm(const Calm& q)
{
    if (still_ == q) return;
    still_ = q;
    x0 = q.on ? q.inset : 14.0f, TOP = q.on ? q.inset * 0.7f : 20.0f, FOOT = ! q.on ? 18.0f : rulerOn ? juce::jmax(18.0f, q.inset) : q.inset * 0.7f;
    const auto sp = XModel::read(c.x.val(kick(76), 1)).ok && c.x.state(kick(76), 1) < 3;
    const std::pair<Handle*, std::pair<uint32_t, const char*>> all[] = { { hit, { Hit, "HIT" } }, { punch, { Punch, "PUNCH" } }, { drop, { Drop, "PITCH DROP" } }, { time, { Time, "TIME" } }, { sub, { Sub, "SUB" } },
        { tail, { Tail, "TAIL" } }, { split, { Split, "" } }, { end, { End, "END" } }, { grit, { Grit, "GRIT" } }, { cross, { Cross, "CROSS" } } };
    for (auto& [h, w] : all) {
        h->colour = q.on ? Role::kick : h == hit ? Role::hit : h == punch ? Role::punch : h == sub ? Role::sub : h == tail || h == split ? Role::tail : h == grit ? Role::grit : Role::ink;
        h->spot.em = q.on ? q.em : 0.0f, h->spot.tag = w.second;
        h->setVisible(wants(w.first) && (h != split || sp) && (h != cross || other) && (h != hit || ! other));
    }
    resized();
    ++rev;
    repaint();
}
// each name beside its dot, at the right, at the left, over or under it: the first place where it covers neither a dot nor another name
void KickView::tags()
{
    if (! still_.on) return;
    std::vector<juce::Rectangle<float>> taken;
    const auto in = getLocalBounds().toFloat().reduced(3.0f);
    Handle* const all[] = { hit, drop, punch, cross, grit, sub, time, split, tail, end };
    for (auto* h : all) if (h->isVisible() && h->where) taken.push_back(juce::Rectangle<float>(24.0f, 24.0f).withCentre(h->where()));
    for (auto* h : all) {
        if (! h->isVisible() || ! h->where) continue;
        if (h == split) h->spot.tag = c.x.name(kick(76), 1);
        const auto p = h->where();
        const float em = still_.em, w = width(h->spot.tag, em, Bold) + em * 0.9f, t = em * 1.35f;
        const juce::Rectangle<float> at[] = { { 20.0f, -t * 0.5f, w, t }, { -20.0f - w, -t * 0.5f, w, t }, { -w * 0.5f, 18.0f, w, t }, { -w * 0.5f, -18.0f - t, w, t }, { 16.0f, 14.0f, w, t }, { 16.0f, -14.0f - t, w, t },
                                              { -16.0f - w, 14.0f, w, t }, { -16.0f - w, -14.0f - t, w, t } };
        juce::Rectangle<float> best;
        float least = 1.0e9f;
        for (int k = h == tail || h == end ? 1 : 0, i = 0; i < 8; ++i) {   // (the last ones at their left first: the next kick is at their right)
            const auto& q = at[i < 2 ? (i ^ k) : i];
            const auto r = q.translated(p.x, p.y);
            float bad = (float) i * 0.01f;
            if (! in.contains(r)) bad += 1000.0f;
            for (auto& o : taken) if (const auto x = o.getIntersection(r); ! x.isEmpty() && ! (o.getCentre().getDistanceFrom(p) < 0.5f)) bad += 1.0f + x.getWidth() * x.getHeight();
            if (bad < least) least = bad, best = q;
        }
        taken.push_back(best.translated(p.x, p.y));
        if (h->spot.at != best) h->spot.at = best;
        h->place();
    }
}
void KickView::inMs(bool b) { if (isMs == b) return; isMs = b; ++rev; repaint(); }

// ---- a hand on it ----
void KickView::mouseMove(const juce::MouseEvent& e) { setMouseCursor(e.position.y >= ground() && rulerOn ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor); }
void KickView::mouseDown(const juce::MouseEvent& e)
{
    onRuler = rulerOn && e.position.y >= ground();
    handMs = juce::jmax(from + 2.0, msAt(e.position.x));
    Touch::mouseDown(e);
}
void KickView::click(const juce::MouseEvent&) { if (onRuler) inMs(! isMs); else c.proc.hear(0); }
void KickView::pull(const juce::MouseEvent& e)
{
    if (slides()) {                      // (handMs: the time that was taken, under the hand still)
        const double seen = (double) (edge() - x0) / px, all = showNext ? gap * 1.32 : juce::jmax(whole(), gap) * 1.02;
        from = juce::jlimit(0.0, juce::jmax(0.0, all - seen), handMs - (double) (e.position.x - x0) / px);
        lay();
        return;
    }
    if (! onRuler) return;
    // (the time that was taken stays under the hand)
    const float one = px / z, want = juce::jmax(4.0f, e.position.x - x0) / (float) (handMs - from);
    z = juce::jlimit((float) juce::jmin(1.0, gap * 1.3 / 4000.0), 24.0f, want / one);
    lay();
}
void KickView::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    // it only slides along the time, when there is more than what is seen
    const double seen = (double) ((float) getWidth() - x0) / px, all = showNext ? gap * 1.32 : juce::jmax(whole(), gap) * 1.02;
    if (all <= seen * 1.01 && from <= 0.0) { Touch::mouseWheelMove(e, w); return; }
    const double f = juce::jlimit(0.0, juce::jmax(0.0, all - seen), from - (double) (std::abs(w.deltaX) > std::abs(w.deltaY) ? -w.deltaX : w.deltaY) * seen * 0.5);
    if (std::abs(f - from) < 0.01) return;
    from = f;
    lay();
}

// ---- what is seen ----
void KickView::paint(juce::Graphics& g)
{
    painted(*this);
    if (looks != wave::stamp()) looks = wave::stamp(), ++rev;
    still.draw(g, getLocalBounds(), rev, [this](juce::Graphics& q) { waves(q); }, true);
    if (still_.on) return;
    lines(g);
    labels(g);
}
void KickView::waves(juce::Graphics& g)
{
    const float w = (float) getWidth(), h = (float) getHeight(), top = TOP, bot = ground();
    g.fillAll(col(Role::well));
    // the grid: a step each
    const double stepPx = step * px, every = stepPx * 4.0 < 70.0 ? step * 4.0 : stepPx > 460.0 ? step * 0.5 : step;
    g.setColour(mix(col(Role::well), col(Role::ink), 0.09f));
    if (! still_.on) {
        for (double t = std::ceil(from / every) * every; xAt(t) < w; t += every) g.fillRect(std::round(xAt(t)), top - 4.0f, 1.0f, h - top + 4.0f);
        g.setColour(mix(col(Role::well), col(Role::ink), 0.15f));
        g.fillRect(0.0f, std::round(cy()), w, 1.0f);
    }
    const auto p = holdBefore && kept != nullptr ? kept : pic;
    const float xn = xAt(gap);
    if (p != nullptr) {
        const juce::Rectangle<float> r(0.0f, cy() - amp(), w, amp() * 2.0f);
        const double per = (double) p->n / p->ms, late = wave::onset(*p);   // its columns a ms; the core's own delay
        const int st = wave::style(wave::Sounds, c.x.m.wstyle);
        wave::Ink ink;
        ink.gain = 0.97f / juce::jmax(0.05f, p->peak);
        ink.body = 0.28f, ink.bodyMs = 22.0f, ink.msPerPx = 1.0f / px;
        const bool pt = cut && ! holdBefore && alone[0] != nullptr && alone[1] != nullptr && alone[2] != nullptr && alone[3] != nullptr;
        double t0 = 0.0;                 // (the time of its first pixel column)
        double msCol = 1.0;
        const double T = ms(72, 1, 120.0);
        if (pt) ink.parts = [&](int i, float* sh, juce::Colour* cc, int& m) {
            // from the middle out: SUB, its TAIL (what of it rings once the pitch has come down), GRIT, PUNCH, HIT
            const double t = t0 + msCol * i;
            float v[4];
            for (int j = 0; j < 4; ++j) {
                const auto& a = *alone[j];
                const int q = juce::jlimit(0, a.n - 1, (int) ((t + late) * a.n / a.ms)), s = juce::jmax(1, 8 * a.n / a.ms);
                v[j] = 0.0f;
                for (int u = juce::jmax(0, q - s); u <= juce::jmin(a.n - 1, q + s); u += juce::jmax(1, s / 4)) v[j] = juce::jmax(v[j], -a.c[(size_t) u * 5], a.c[(size_t) u * 5 + 1]);
                v[j] *= v[j];            // (the louder ones told apart)
            }
            const float ring = juce::jlimit(0.0f, 1.0f, (float) ((t - T * 0.5) / T));
            sh[0] = v[2] * (1.0f - ring), cc[0] = col(Role::sub);
            sh[1] = v[2] * ring, cc[1] = mix(col(Role::tail), juce::Colours::white, 0.3f);
            sh[2] = v[3], cc[2] = col(Role::grit);
            sh[3] = v[1], cc[3] = col(Role::punch);
            sh[4] = v[0], cc[4] = col(Role::hit);
            m = 5;
        };
        const float scale = juce::jlimit(0.25f, 8.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
        msCol = 1.0 / (px * scale);
        wave::Canvas cv(g, r);
        const double last = showNext ? gap : 1.0e9;
        auto part = [&](float a, float b, double at, const wave::Ink& k) {   // (the sound's 0 at `at`)
            a = juce::jmax(still_.on ? x0 : 0.0f, a), b = juce::jmin(edge(), b);
            if (b <= a) return;
            t0 = msAt(a) - at;
            cv.wave(r.withX(a).withRight(b), p->c.data(), p->n, (msAt(a) - at + late) * per, (msAt(b) - at + late) * per, st, k);
        };
        const bool seam = other && ! holdBefore && ! pt;
        if (seam) {
            auto k = ink;
            k.flat = col(Role::hit), k.body = 0.4f;
            part(x0 - (float) from * px, xAt(ms(79, 1, 10.0)), 0.0, k);
        }
        part(seam ? xAt(ms(79, 1, 10.0)) : xAt(0.0), (float) juce::jmin((double) w, (double) xAt(last)), 0.0, ink);
        if (showNext) {
            auto k = ink;
            k.alpha = still_.on ? 0.35f : 0.5f;
            for (int i = 1; i < 12 && xAt(gap * i) < w; ++i) part(xAt(gap * i), xAt(gap * (i + 1)), gap * i, k);
        }
    } else text(g, "THE KICK IS BEING DRAWN", { x0, cy() - 20.0f, 220.0f, 18.0f }, 13.0f, Medium, Role::dim);
    // as it was kept: a dotted line, both sides
    if (kept != nullptr && ! holdBefore) {
        g.setColour(col(Role::dim).withAlpha(0.95f));
        const double per = (double) kept->n / kept->ms, late = wave::onset(*kept);
        float y0 = -1.0f;
        for (float x = juce::jmax(x0, xAt(0.0)); x < juce::jmin(w, showNext ? xn - 3.0f : w); x += 3.0f) {
            const int q = (int) ((msAt(x) + late) * per), s = juce::jmax(2, (int) (11.0 * per));
            if (q >= kept->n) break;
            float v = 0.0f;
            for (int u = juce::jmax(0, q - s); u <= juce::jmin(kept->n - 1, q + s); u += juce::jmax(1, s / 6)) v = juce::jmax(v, -kept->c[(size_t) u * 5], kept->c[(size_t) u * 5 + 1]);
            const float y = juce::jmin(1.0f, v / juce::jmax(0.05f, kept->peak) * 0.97f) * amp();
            y0 = y0 < 0.0f ? y : y0 + (y - y0) * 0.6f;
            g.fillRect(x, cy() - y0 - 0.75f, 1.5f, 1.5f);
            g.fillRect(x, cy() + y0 - 0.75f, 1.5f, 1.5f);
        }
    }
    // the ruler
    const float yr = bot, right = bNext->isVisible() ? (float) bNext->getX() - 6.0f : bMinus->isVisible() ? (float) bMinus->getX() - 6.0f : w - 4.0f;
    auto word = [&](double t, const juce::String& s, int weight, Role r) {
        const float x = std::round(xAt(t)) + 5.0f, ww = width(s, 13.0f, weight) + 2.0f;
        if (x < 0.0f || x + ww > right) return;
        text(g, s, { x, yr + 1.0f, ww, 16.0f }, 13.0f, weight, r);
    };
    if (rulerOn) {
        const juce::String nx = juce::String(juce::roundToInt(gap)) + " MS";
        const float keep0 = xn - 4.0f, keep1 = xn + 14.0f + width(nx, 13.0f, Semi);
        auto free = [&](double t, float ww) { const float x = xAt(t) + 5.0f; return ! showNext || x + ww < keep0 || x > keep1; };
        if (isMs) {
            double by = 5.0;
            for (double q : { 5.0, 10.0, 20.0, 50.0, 100.0, 200.0, 500.0, 1000.0 }) { by = q; if (q * px >= 74.0) break; }
            for (double t = std::ceil(from / by) * by; xAt(t) < w; t += by) if (const auto s = juce::String(juce::roundToInt(t)) + " MS"; free(t, width(s, 13.0f, Medium))) word(t, s, Medium, Role::dim);
        } else {
            double by = 0.25;            // (of a beat)
            for (double q : { 0.125, 0.25, 0.5, 1.0, 2.0, 4.0 }) { by = q; if (q * step * 4.0 * px >= 118.0) break; }
            for (double b = std::ceil(from / (step * 4.0) / by) * by; xAt(b * step * 4.0) < w; b += by) {
                const double t = b * step * 4.0;
                const int wh = (int) (b + 1.0e-6), e = juce::roundToInt((b - wh) * 8.0);
                static const char* const F[8] = { "", "1/8", "1/4", "3/8", "1/2", "5/8", "3/4", "7/8" };
                const auto s = t < 0.01 ? juce::String("0 MS") : (wh > 0 ? juce::String(wh) + (e > 0 ? " " : "") : juce::String()) + F[e] + (b > 1.01 ? " BEATS  " : " BEAT  ") + juce::String(juce::roundToInt(t)) + " MS";
                if (free(t, width(s, 13.0f, Medium))) word(t, s, Medium, Role::dim);
            }
        }
        if (showNext) word(gap, nx, Semi, Role::mid);
    }
    // where the next one cuts it
    if (xn > 0.0f && xn < w) { g.setColour(col(Role::ink)); if (! still_.on) dots(g, std::round(xn) - 1.0f, 2.0f, h); else for (float y = x0; y < h - x0; y += 10.0f) g.fillRect(std::round(xn) - 1.0f, y, 2.0f, 5.0f); }
    if (still_.on && still_.dim) { g.setColour(col(Role::well).withAlpha(0.5f)); g.fillRect(0.0f, 0.0f, w, h); }
}
void KickView::lines(juce::Graphics& g)
{
    if (holdBefore) return;
    const juce::Graphics::ScopedSaveState keep(g);
    g.reduceClipRegion(0, (int) TOP - 4, getWidth(), (int) (ground() - TOP) + 5);
    const auto dark = col(Role::well).withAlpha(0.8f);
    const float w = (float) getWidth();
    const double stop = juce::jmin((double) msAt(w), showNext ? gap : 4000.0, msAt(end->where().x)), first = cross->isVisible() ? ms(79, 1, 10.0) : 0.0;
    auto stroke = [&](const juce::Path& p, juce::Colour cc, float t) { g.setColour(dark); g.strokePath(p, juce::PathStrokeType(t + 2.5f)); g.setColour(cc); g.strokePath(p, juce::PathStrokeType(t)); };
    auto env = [&](int a, double dec, Role r) {
        const float l = level(a);
        if (l < 0.02f) return;
        for (float s : { 1.0f, -1.0f }) {
            juce::Path p;
            bool on = false;
            for (float x = juce::jmax(0.0f, xAt(first)); x <= juce::jmin(w, xAt(stop)); x += 3.0f) {
                const float v = l * std::exp(-SHAPE * (float) (msAt(x) / dec));
                if (v < 0.03f) break;
                const float y = cy() - s * v * (amp() - 2.0f);
                if (on) p.lineTo(x, y); else p.startNewSubPath(x, y), on = true;
            }
            if (on) stroke(p, col(r), 1.5f);
        }
    };
    if (grit->isOver() || grit->isHeld()) env(75, ms(75, 2, 256.0), Role::grit);
    env(71, ms(71, 2, 578.0), Role::sub);
    env(69, ms(69, 2, 97.0), Role::punch);
    juce::Path p;
    bool on = false;
    const auto falls = pitch();          // (29 Dec 2026: its three settings read out of their words once, not at each point: a fifth of the picture's time)
    for (float x = juce::jmax(0.0f, xAt(0.0)); x <= juce::jmin(w, xAt(stop)); x += 2.0f) {
        const float y = yPitch(falls.semis(msAt(x)));
        if (on) p.lineTo(x, y); else p.startNewSubPath(x, y), on = true;
    }
    if (on) stroke(p, col(Role::ink), 1.75f);
}
void KickView::labels(juce::Graphics& g)
{
    struct N { juce::String s; float x; juce::Colour c; };
    std::vector<N> v;
    const float w = (float) getWidth(), xe = end->where().x, xn = xAt(gap);
    if (! holdBefore)
        for (auto* h : { hit, drop, punch, grit, time, sub, split, tail }) {
            const float x = h->isVisible() ? h->where().x : -1.0f;
            if (x < 0.0f || x > w) continue;
            v.push_back({ h == drop ? juce::String("PITCH DROP") : h == split ? c.x.name(kick(76), 1) : h->names[0], x, col(h->colour) });
        }
    std::stable_sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.x < b.x; });
    // each over its handle, pushed aside by the one before; what doesn't go in before END is left out, the least said first
    const bool ends = xe > 0.0f && xe < w;
    const bool endLeft = ends && showNext && std::abs(xe - xn) < 3.0f;   // (END is written at the left of its line: the others stop before it)
    const float lim = endLeft ? xe - width("END", 13.0f, Bold) - 10.0f : ends ? xe - 4.0f : showNext && xn < w ? xn - 6.0f : w - 2.0f;
    auto lay1 = [&] { std::vector<float> at; float q = 2.0f; for (auto& n : v) { const float ww = width(n.s, 13.0f, Bold) + 2.0f; q = juce::jmax(q, n.x - ww * 0.5f); at.push_back(q); q += ww + 5.0f; } return std::pair { at, q - 5.0f }; };
    auto l = lay1();
    for (int i = (int) v.size() - 1; i >= 0 && l.second > lim; --i) {   // (from the right, moved back to the left first)
        float r = lim;
        std::vector<float> at(v.size());
        bool good = true;
        for (int j = (int) v.size() - 1; j >= 0; --j) { const float ww = width(v[(size_t) j].s, 13.0f, Bold) + 2.0f; at[(size_t) j] = juce::jmin(l.first[(size_t) j], r - ww); r = at[(size_t) j] - 5.0f; good = good && at[(size_t) j] >= 0.0f; }
        if (good) { l = { at, lim }; break; }
        static const char* const LESS[] = { "TIME", "GRIT", "PITCH DROP", "PUNCH", "HIT" };
        bool gone = false;
        for (auto* s : LESS) { for (size_t j = 0; j < v.size() && ! gone; ++j) if (v[j].s == s) v.erase(v.begin() + (long) j), gone = true; if (gone) break; }
        if (! gone) break;
        i = (int) v.size();
        l = lay1();
    }
    for (size_t i = 0; i < v.size(); ++i) text(g, v[i].s, { l.first[i], 1.0f, width(v[i].s, 13.0f, Bold) + 2.0f, 15.0f }, 13.0f, Bold, v[i].c);
    float x = 0.0f;
    if (ends && ! holdBefore) { const float ww = width("END", 13.0f, Bold) + 2.0f; text(g, "END", { endLeft ? xe - ww - 3.0f : xe + 4.0f, 1.0f, ww, 15.0f }, 13.0f, Bold, Role::ink); x = endLeft ? xe : xe + ww + 8.0f; }
    if (showNext && xn > 0.0f && xn < w) {
        const float a = juce::jmax(xn + 6.0f, x);
        if (const auto s = fit({ "THE NEXT KICK", "NEXT KICK", "NEXT" }, w - a - 2.0f, 13.0f, Bold); width(s, 13.0f, Bold) <= w - a) text(g, s, { a, 1.0f, w - a, 15.0f }, 13.0f, Bold, Role::ink);
    }
    if (holdBefore) text(g, "AS IT WAS", { x0, 1.0f, 200.0f, 15.0f }, 13.0f, Bold, Role::mid);
    if (cross->isVisible() && ! holdBefore) {
        const auto s = "ATTACK OF " + c.x.val(kick(79), 0).fromLastOccurrenceOf(" ", false, false);
        const juce::Rectangle<float> r(x0 + 1.0f, (float) getHeight() - 17.0f, width(s, 13.0f, Bold) + 14.0f, 16.0f);
        g.setColour(mix(col(Role::well), col(Role::hit), 0.28f));
        g.fillRoundedRectangle(r, 2.0f);
        text(g, s, r, 13.0f, Bold, col(Role::hit), juce::Justification::centred);
    }
}
}
