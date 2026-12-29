// What a black key, or one of ARP's effects, does to a bar of the break while it is held (Curves.h).
#include "Curves.h"
#include "Keys.h"

namespace win
{
using P = LoafBreakerProcessor;
namespace
{
using L = Struck;
constexpr float LOUD[8] = { 1.0f, 0.45f, 0.9f, 0.4f, 0.7f, 0.85f, 0.55f, 0.75f };   // the bar drawn: eight slices, one not as loud as the next
juce::Colour faint(float t) { return mix(col(Role::well), col(Role::ink), t); }
std::vector<Struck> bar(L::Lane lane = L::Brk) { std::vector<Struck> v; for (int i = 0; i < 8; ++i) { Struck s; s.at = (float) i * 2.0f, s.len = 2.0f, s.slice = i, s.lane = lane, v.push_back(s); } return v; }
std::vector<Struck> every(float step, float len, int slice = 0, L::Lane lane = L::Brk) { std::vector<Struck> v; for (float t = 0.0f; t < 15.99f; t += step) { Struck s; s.at = t, s.len = len, s.slice = slice, s.lane = lane, v.push_back(s); } return v; }
void also(std::vector<Struck>& v, const std::vector<Struck>& w) { v.insert(v.end(), w.begin(), w.end()); }
std::vector<float> over(const std::function<float(float)>& f) { std::vector<float> v; for (int i = 0; i <= 64; ++i) v.push_back(f((float) i / 4.0f)); return v; }
}

Doing keyDoes(const juce::String& n)
{
    Doing d;
    d.known = true;
    auto say = [&](const char* s) { d.says = s; };
    auto kick = [&](float step) { d.hits = every(step, juce::jmin(4.0f, step), 0, L::Kick); };
    if (n.startsWith("ROLL 1/")) { const float st = 16.0f / (float) juce::jmax(1, n.fromFirstOccurrenceOf("/", false, false).getIntValue()); d.hits = every(st, st); say("The slice you press on, again and again."); }
    else if (n == "REVERSE") { d.hits = bar(); for (auto& s : d.hits) s.back = true; say("Each slice backwards."); }
    else if (n == "FREEZE") { d.hits = every(2.0f, 2.0f); for (auto& s : d.hits) s.slice = 2; say("The slice playing goes round until you let go."); }
    else if (n == "HALF SPEED") { for (int i = 0; i < 4; ++i) { Struck s; s.at = (float) i * 4.0f, s.len = 4.0f, s.slice = i, s.speed = 0.5f, d.hits.push_back(s); } say("Half as fast, an octave lower."); }
    else if (n == "VINYL BREAK") {
        // (a record stopped by hand, over a beat and a half here: each slice slower than the one before)
        float t = 0.0f;
        for (int i = 0; i < 8 && t < 8.0f; ++i) { Struck s; s.at = t, s.slice = i, s.speed = juce::jmax(0.2f, 1.0f - t / 8.0f), s.len = 2.0f / s.speed; if (t + s.len > 9.0f) s.len = 9.0f - t; t += s.len; d.hits.push_back(s); }
        d.over = Doing::Level, d.line = over([](float u) { return juce::jmax(0.0f, 1.0f - u / 9.0f); });
        say("The record stops; let go, it spins up.");
    }
    else if (n == "GATE") { d.hits = bar(); d.over = Doing::Level, d.line = over([](float u) { return std::fmod(u, 1.0f) < 0.5f ? 1.0f : 0.0f; }); say("Chopped in time."); }
    else if (n == "RANDOM") { static const int S[8] = { 5, 1, 7, 2, 6, 0, 3, 4 }; d.hits = bar(); for (int i = 0; i < 8; ++i) d.hits[(size_t) i].slice = S[i]; say("Slices at random."); }
    else if (n == "FILTER") { d.hits = bar(); d.over = Doing::Cut, d.line = over([](float u) { return juce::jmax(0.25f, 1.0f - u / 5.0f); }); say("It sweeps to where it is set, then back."); }
    else if (n == "DUB") {
        d.hits = { Struck {} };
        d.hits[0].len = 2.0f;
        for (int i = 1; i < 6; ++i) { Struck s; s.at = (float) i * 3.0f, s.len = 2.0f, s.level = std::pow(0.6f, (float) i), s.side = i % 2 ? -1 : 1; if (s.at < 16.0f) d.hits.push_back(s); }
        say("Into an echo that rings on, side to side.");
    }
    else if (n == "KICKS OFF") { d.hits = bar(); say("The kicks out: the break plays on."); }
    else if (n == "KICKS X2") kick(2.0f), say("A kick every 8th.");
    else if (n == "KICKS X4") kick(1.0f), say("A kick every 16th.");
    else if (n == "TRIPLETS") kick(4.0f / 3.0f), say("The kicks in triplets.");
    else if (n == "KILL BREAK") kick(4.0f), say("The break out: the kick and the drums play on.");
    else if (n == "CHAOS") { static const int S[8] = { 0, 1, 5, 3, 4, 2, 6, 6 }; d.hits = bar(); for (int i = 0; i < 8; ++i) d.hits[(size_t) i].slice = S[i]; d.hits[5].back = true; d.hits.pop_back(); for (int i = 0; i < 4; ++i) { Struck s; s.at = 14.0f + (float) i * 0.5f, s.len = 0.5f, s.slice = 6, d.hits.push_back(s); } say("CHAOS off, or on again."); }
    else if (n == "CHAOS FILL") { d.hits = bar(); d.hits.resize(6); for (int i = 0; i < 8; ++i) { Struck s; s.at = 12.0f + (float) i * 0.5f, s.len = 0.5f, s.slice = 2, s.level = 0.5f + (float) i * 0.07f, d.hits.push_back(s); } say("The fill, at the end of this bar."); }
    else if (n == "SPLIT") { d.hits = bar(); for (int i = 4; i < 8; ++i) d.hits[(size_t) i].lane = L::BrkB; say("Half of another break, or this one whole."); }
    else if (n == "BREAK TIME") { for (int i = 0; i < 4; ++i) { Struck s; s.at = (float) i * 4.0f, s.len = 3.0f, s.slice = i, d.hits.push_back(s); } say("At its normal time, or back at the other."); }
    else if (n == "BRK SEQ") { for (auto [t, l] : { std::pair { 0.0f, L::Kick }, { 4.0f, L::Snare }, { 6.0f, L::Hat }, { 8.0f, L::Kick }, { 10.0f, L::Kick }, { 12.0f, L::Snare }, { 14.0f, L::Hat } }) { Struck s; s.at = t, s.len = 2.0f, s.lane = l, d.hits.push_back(s); } say("BRK SEQ's pattern, or the break as it is."); }
    else if (n == "BRK MIX") { d.hits = bar(); for (int i : { 1, 3, 6 }) d.hits[(size_t) i].level = 0.35f, d.hits[(size_t) i].lane = L::Hat; for (int i : { 2, 5 }) d.hits[(size_t) i].lane = L::Snare; for (int i : { 0, 4, 7 }) d.hits[(size_t) i].lane = L::Kick; say("Its kicks, snares, hats at their levels."); }
    else if (n == "MOTION") { d.hits = bar(); d.over = Doing::Level, d.line = over([](float u) { return 0.55f + 0.4f * std::sin(u * 0.8f); }); say("The turns you recorded, off or on again."); }
    else if (n == "NOTE") { d.hits = bar(); for (auto& s : d.hits) s.speed = 1.5f; say("Another note while it is held."); }
    else if (n == "ARP") { d.hits = bar(); say("One of ARP's effects, its own."); }
    else if (n == "KICK" || n == "SNARE" || n == "HAT" || n == "CLAP") { Struck s; s.len = 4.0f, s.lane = n == "KICK" ? L::Kick : n == "SNARE" ? L::Snare : n == "HAT" ? L::Hat : L::Clap; d.hits = { s }; say("Plays it."); }
    else if (n.startsWith("KILL ")) {
        const auto w = n.fromFirstOccurrenceOf(" ", false, false);
        d.hits = every(4.0f, 2.0f, 0, L::Kick);
        auto put = [&](const char* who, L::Lane l, float from, float step) { if (w == "DRUMS" || w == who) return; for (float t = from; t < 16.0f; t += step) { Struck s; s.at = t, s.len = 1.5f, s.lane = l, d.hits.push_back(s); } };
        put("SNARE", L::Snare, 4.0f, 8.0f), put("HAT", L::Hat, 2.0f, 4.0f), put("CLAP", L::Clap, 12.0f, 8.0f);
        d.says = w == "DRUMS" ? "The snare, the hat and the clap out, or back." : "The " + w.toLowerCase() + " out, or back.";
    }
    else {
        // a switch on the kick's own sound: the kick, and what goes or comes back
        kick(8.0f);
        d.over = Doing::Shape;
        d.sign = n.contains("EQ") ? fx::Equal : n == "XSUB" ? fx::Filter : n == "KICK AIR" ? fx::Punch : n.contains("LAYER") || n == "KICK MODES" ? fx::Punch : n == "ROLL SUB" ? fx::Tremolo : n == "HARM" || n == "SCREAM" || n == "SCREECH" ? fx::Ring : n == "DRIVE ENV" ? fx::Comp : fx::Drive;
        d.known = n == "DISTO" || n == "SUB FX" || n == "DRIVE" || n == "SUB DRIVE" || n == "XSUB" || n.contains("EQ") || n == "HARM" || n == "SCREAM" || n == "SCREECH" || n == "DISTO +" || n == "WRECK" || n == "MB DRIVE" || n == "DRIVE ENV" || n.contains("LAYER")
                  || n == "KICK MODES" || n == "KICK AIR" || n == "KICK CRACK" || n == "ROLL SUB";
        if (n == "KICK AIR") say("Every tail over before the next kick.");
        else if (n == "KICK CRACK") say("A kick on a snare takes it into its dirt.");
        else if (n == "ROLL SUB") say("The low end of a rolled kick heard, or not.");
        else if (n == "KICK MODES") say("The SUB, the PUNCH, the HIT plain, or back.");
        else if (n == "SUB FX") say("The effect on this kick's SUB, off or back.");
        else if (d.known) d.says = n + " off on this kick, or back.";
        else d.hits.clear(), d.over = Doing::Nothing;
    }
    return d;
}

// EFFECTS 2, in FLEXOR's own edition (dsp/ovl2.h: each with the time it starts with)
static bool second(Doing& d, const juce::String& n)
{
    auto say = [&](const char* s) { d.says = s; };
    auto put = [&](float at, float len, int slice, float speed = 1.0f, L::Lane lane = L::Brk) -> Struck& { Struck s; s.at = at, s.len = len, s.slice = slice, s.speed = speed, s.lane = lane; d.hits.push_back(s); return d.hits.back(); };
    auto line = [&](Doing::Over o, const std::function<float(float)>& f) { d.over = o, d.line = over(f); };
    const auto was = d.hits;
    d.hits.clear();
    if (n == "REPEAT") { d.hits = every(2.0f, 2.0f); say("The piece just played goes round."); }
    else if (n == "RUSH") { for (float t = 0.0f; t < 16.0f;) { const float st = t < 8.0f ? 2.0f : t < 12.0f ? 1.0f : 0.5f; put(t, st, 0); t += st; } say("Again, faster and faster up to the bar's end."); }
    else if (n == "ROLL UP") { for (int i = 0; i < 16; ++i) put((float) i, 1.0f, 0, std::exp2((float) i / 12.0f)); line(Doing::Climb, [](float u) { return 0.1f + 0.8f * std::floor(u) / 15.0f; }); say("A roll, each hit a step higher."); }
    else if (n == "DOUBLE") { for (int i = 0; i < 16; ++i) put((float) i, 1.0f, i / 4 * 2 + i % 2); say("Twice as many hits, their pitch kept."); }
    else if (n == "HALF ALL") { for (int i = 0; i < 2; ++i) { put((float) i * 8.0f, 4.0f, i * 4, 0.5f); put((float) i * 8.0f + 4.0f, 4.0f, i * 4 + 1, 0.5f); } say("Half as fast, the kick and the break."); }
    else if (n == "STRETCH") { for (int i = 0; i < 32; ++i) { auto& s = put((float) i * 0.5f, 0.5f, i / 8 * 2 + (i / 4) % 2); s.level = 1.0f - 0.2f * (float) (i % 4); } say("Its pieces stretched, grain by grain."); }
    else if (n == "SCRATCH") { for (int i = 0; i < 8; ++i) put((float) i * 2.0f, 2.0f, 0, 1.6f).back = i % 2 != 0; line(Doing::Climb, [](float u) { const float p = std::fmod(u, 4.0f) / 4.0f; return 0.15f + 0.7f * (p < 0.5f ? p * 2.0f : 2.0f - p * 2.0f); }); say("The record back and forth under the hand."); }
    else if (n == "BACKSPIN") { for (int i = 0; i < 8; ++i) put((float) i, 1.0f, 7 - i, 1.8f).back = true; line(Doing::Level, [](float u) { return juce::jmax(0.0f, 1.0f - u / 9.0f); }); say("The record thrown backwards, once."); }
    else if (n == "ECHO OUT") { put(0.0f, 2.0f, 0); for (int i = 1; i < 4; ++i) put((float) i * 4.0f, 3.0f, 0).level = std::pow(0.62f, (float) i); say("It stops: its echo goes on alone."); }
    else if (n == "FOLLOW") { for (int i : { 0, 3, 5, 7 }) put((float) i * 2.0f, 2.0f, 0, 1.0f, L::Kick); for (int i : { 1, 2, 4, 6 }) put((float) i * 2.0f, 2.0f, i); say("The kick on the break's own kicks."); }
    else if (n == "SWAP") { for (int i = 0; i < 4; ++i) if (i % 2) put((float) i * 4.0f, 2.0f, i * 2), put((float) i * 4.0f + 2.0f, 2.0f, i * 2 + 1); else put((float) i * 4.0f, 4.0f, 0, 1.0f, L::Kick); say("The kick and the break take turns."); }
    else if (n == "DUB ALL") { put(0.0f, 1.0f, 0); for (int i = 1; i < 8; ++i) put((float) i * 2.0f, 1.0f, 0).level = std::pow(0.78f, (float) i); say("One hit thrown into the echo, again and again."); }
    else if (n == "REV TAIL") { for (int i = 0; i < 4; ++i) { put((float) i * 4.0f, 2.0f, 0, 1.0f, L::Kick); put((float) i * 4.0f + 2.0f, 2.0f, 0, 1.0f, L::Kick).back = true; } say("The kick's tail pulled back into the next one."); }
    else if (n == "TAIL CUT") { for (int i = 0; i < 4; ++i) put((float) i * 4.0f, 0.9f, 0, 1.0f, L::Kick); say("Short, dry kicks."); }
    else if (n == "CLIMB") { for (int i = 0; i < 4; ++i) put((float) i * 4.0f, 4.0f, 0, std::exp2((float) i / 6.0f), L::Kick); line(Doing::Climb, [](float u) { return 0.2f + 0.2f * std::floor(juce::jmin(15.9f, u) / 4.0f); }); say("Each kick a step higher than the last."); }
    else if (n == "SUB DROP") { for (int i = 0; i < 4; ++i) put((float) i * 4.0f, 4.0f, 0, 1.0f - 0.12f * (float) i, L::Kick); line(Doing::Climb, [](float u) { return 0.9f - 0.75f * u * u / 256.0f; }); say("The sub falls an octave, home on the 1."); }
    else { d.hits = was; return false; }
    return true;
}

Doing arpDoes(const juce::String& n, float a)
{
    // (dsp/ovl.c, its RATE 1/16, its SWEEP a bar)
    Doing d;
    d.known = true;
    d.hits = bar();
    auto say = [&](const char* s) { d.says = s; };
    auto level = [&](const std::function<float(float)>& f) { d.over = Doing::Level, d.line = over(f); };
    auto shape = [&](fx::Kind k) { d.over = Doing::Shape, d.sign = k; };
    auto oct = [](double hz) { return (float) juce::jlimit(0.0, 1.0, std::log(hz / 20.0) / std::log(1000.0)); };   // 20 Hz to 20 kHz
    if (n == "DIVE") d.over = Doing::Cut, d.line = over([&](float u) { return oct(18000.0 * std::exp2(-u / 16.0 * (2.0 + 5.5 * a))); }), say("Its highs go, down and down.");
    else if (n == "RISE") d.over = Doing::Cut, d.line2 = over([&](float u) { return oct(20.0 * std::exp2(u / 16.0 * (3.0 + 5.5 * a))); }), say("Its lows go, up and up.");
    else if (n == "LOW CUT") d.over = Doing::Cut, d.line2 = over([&](float) { return oct(60.0 * std::exp2(2.66 * a)); }), say("No lows until you let go.");
    else if (n == "RADIO") d.over = Doing::Band, d.line = over([&](float) { return oct(1300.0 * (1.0 + 1.0 / (1.2 + 3.0 * a))); }), d.line2 = over([&](float) { return oct(1300.0 / (1.0 + 1.0 / (1.2 + 3.0 * a))); }), say("Small, as from a radio.");
    else if (n == "CHOP") level([a](float u) { return std::fmod(u, 1.0f) < 0.5f ? 1.0f : 1.0f - a; }), say("Cut in time, as fast as its RATE.");
    else if (n == "GATE") level([a](float u) { return std::fmod(u * 2.0f, 1.0f) < 0.5f ? 1.0f : 1.0f - a; }), say("Cut twice as fast as CHOP.");
    else if (n == "DUCK") level([a](float u) { const float p = 1.0f - std::fmod(u / 4.0f, 1.0f); return 1.0f - a * p * p * p; }), say("Down on each beat, back up over it.");
    else if (n == "PAN") level([a](float u) { return 0.5f * (1.0f - a * std::sin(u / 4.0f * 6.2832f)); }), d.line2 = over([a](float u) { return 0.5f * (1.0f + a * std::sin(u / 4.0f * 6.2832f)); }), say("Left and right, in time.");
    else if (n == "OCTAVE") { for (auto& s : d.hits) s.speed = 0.5f; say("An octave lower, in time."); }
    else if (n == "CRUSH" || n == "LO-FI") shape(fx::Crunch), say(n == "CRUSH" ? "Fewer bits: rough, broken." : "Each sample held: dull and grainy.");
    else if (n == "DIST") shape(fx::Drive), say("Driven hard.");
    else if (n == "RING") shape(fx::Ring), say("Rung by a tone: metal.");
    else if (n == "BOOM") shape(fx::Tape), say("Its low end up.");
    else if (n == "JET") shape(fx::Flanger), say("A flanger sweeps through it.");
    else if (n == "SMASH") shape(fx::Comp), say("Squashed: all as loud.");
    else if (! second(d, n)) d.known = false;
    return d;
}

Held::Held(Ctx& cc, Form f) : Curve(cc, "held", f, P::PcModel) {}
void Held::key(const juce::String& n) { name = n, e = -1; again(); }
void Held::arp(int i)
{
    e = i;
    again();
}
void Held::read(std::vector<float>& o)
{
    if (e >= 0) {
        const auto& v = c.x.page[e < 16 ? 1 : 7];
        name = v.ar_name[e & 15];
        d = arpDoes(name, (float) v.ar_amt[e & 15] * 0.01f);
    }
    else d = keyDoes(name);
    const auto whole = e < 0 ? fnSentence(name) : juce::String();       // (a key's own sentence, the same wherever the key is shown)
    help = { name, whole.isNotEmpty() ? whole : d.says, {}, {}, {} };
    for (const auto& s : d.hits) o.push_back(s.at), o.push_back(s.len), o.push_back((float) s.slice + (s.back ? 0.5f : 0.0f)), o.push_back(s.level), o.push_back(s.speed);
    o.insert(o.end(), d.line.begin(), d.line.end());
    o.insert(o.end(), d.line2.begin(), d.line2.end());
    o.push_back((float) name.hashCode() * 1.0e-6f);
}
void Held::hit(juce::Graphics& g, juce::Rectangle<float> b, const Struck& s, juce::Colour k, float loud)
{
    const float px = b.getWidth() / 16.0f, x0 = b.getX() + s.at * px, w = juce::jmin(s.len, 16.0f - s.at) * px, m = b.getCentreY(), h = b.getHeight() * 0.5f * (s.lane == L::Brk || s.lane == L::BrkB ? LOUD[s.slice & 7] : 1.0f) * s.level * loud;
    g.setColour(k);
    const float step = full() ? 3.0f : 2.0f, thin = full() ? 2.0f : 1.0f;
    for (float x = 0.0f; x < juce::jmax(1.0f, w - 1.0f); x += step) {
        const float u = x / px * s.speed / 2.0f, v = s.back ? 1.0f - x / juce::jmax(1.0f, w) : u;
        const float wob = 0.75f + 0.25f * std::sin((v * 9.0f + (float) s.slice) * 6.2832f), a = juce::jmax(0.5f, h * std::exp(-v * 2.3f) * wob);
        if (s.side < 0) g.fillRect(x0 + x, m - a, thin, a);
        else if (s.side > 0) g.fillRect(x0 + x, m, thin, a);
        else g.fillRect(x0 + x, m - a, thin, a * 2.0f);
    }
}
void Held::draw(juce::Graphics& g, juce::Rectangle<float> r)
{
    static const Role LC[6] = { Role::brk, Role::differ, Role::kick, Role::snare, Role::hat, Role::clap };
    const float w = r.getWidth(), h = r.getHeight();
    if (! d.known) { text(g, name, r, 13.0f, Semi, Role::mid, juce::Justification::centred); return; }
    juce::Rectangle<float> b = full() ? juce::Rectangle<float>(6.0f, 28.0f, w - 12.0f, h - 50.0f) : r.reduced(3.0f, 3.0f);
    if (full()) {                        // the bar as it is, small, above; its beats
        for (const auto& s : bar()) hit(g, { 6.0f, 4.0f, w - 12.0f, 20.0f }, s, faint(0.3f), 1.0f);
        g.setColour(faint(0.12f));
        for (int i = 0; i <= 4; ++i) g.fillRect(std::round(b.getX() + (float) i * b.getWidth() / 4.0f), b.getY(), 1.0f, b.getHeight());
    }
    if (d.over == Doing::Shape) {        // what it does to the wave: its sign, big, over the bar
        for (const auto& s : d.hits) hit(g, b, s, mix(col(Role::well), col(LC[s.lane]), full() ? 0.55f : 0.4f), 1.0f);
        const auto q = b.withSizeKeepingCentre(juce::jmin(b.getWidth(), b.getHeight() * 2.4f), b.getHeight() * (full() ? 0.86f : 1.0f));
        if (full()) { g.setColour(col(Role::well).withAlpha(0.88f)); g.fillRect(q.expanded(10.0f, 2.0f)); }
        fx::icon(g, q, (fx::Kind) d.sign, col(Role::ink));
    }
    else {
        for (auto s : d.hits) {
            if (d.over != Doing::Level) { hit(g, b, s, col(LC[s.lane]), 1.0f); continue; }
            hit(g, b, s, faint(0.14f), 1.0f);
        }
        if (d.over == Doing::Level) {    // (the bar as loud as the line lets it)
            juce::Graphics::ScopedSaveState keep(g);
            juce::Path p;
            const auto& up = d.line; const auto& dn = d.line2.empty() ? d.line : d.line2;
            auto at2 = [&](int i, float v, float sg) { return juce::Point<float>(b.getX() + (float) i / 64.0f * b.getWidth(), b.getCentreY() - sg * v * b.getHeight() * 0.5f); };
            p.startNewSubPath(at2(0, up[0], 1.0f));
            for (int i = 1; i <= 64; ++i) { if (std::abs(up[(size_t) i] - up[(size_t) i - 1]) > 0.3f) p.lineTo(at2(i, up[(size_t) i - 1], 1.0f)); p.lineTo(at2(i, up[(size_t) i], 1.0f)); }
            for (int i = 64; i >= 0; --i) { p.lineTo(at2(i, dn[(size_t) i], -1.0f)); if (i > 0 && std::abs(dn[(size_t) i] - dn[(size_t) i - 1]) > 0.3f) p.lineTo(at2(i, dn[(size_t) i - 1], -1.0f)); }
            p.closeSubPath();
            g.reduceClipRegion(p);
            for (const auto& s : d.hits) hit(g, b, s, col(LC[s.lane]), 1.0f);
        }
        if (d.over == Doing::Level && full()) {
            for (int sd = 0; sd < (d.line2.empty() ? 1 : 2); ++sd) {
                const auto& v = sd ? d.line2 : d.line;
                juce::Path p;
                for (int i = 0; i <= 64; ++i) { const juce::Point<float> q(b.getX() + (float) i / 64.0f * b.getWidth(), b.getCentreY() - (sd ? -1.0f : 1.0f) * v[(size_t) i] * b.getHeight() * 0.5f); if (i == 0) p.startNewSubPath(q); else { if (std::abs(v[(size_t) i] - v[(size_t) i - 1]) > 0.3f) p.lineTo(q.x, p.getCurrentPosition().y); p.lineTo(q); } }
                g.setColour(col(Role::ink));
                g.strokePath(p, juce::PathStrokeType(1.5f));
            }
        }
        if (d.over == Doing::Climb)      // (a pitch, a hand: its way over the bar, in steps where it steps)
        {
            juce::Path p;
            for (int i = 0; i <= 64; ++i) { const juce::Point<float> q(b.getX() + (float) i / 64.0f * b.getWidth(), b.getBottom() - d.line[(size_t) i] * b.getHeight()); if (i == 0) p.startNewSubPath(q); else p.lineTo(q); }
            g.setColour(col(Role::well).withAlpha(0.7f)); g.strokePath(p, juce::PathStrokeType(full() ? 4.5f : 3.5f));
            g.setColour(col(Role::fx)); g.strokePath(p, juce::PathStrokeType(full() ? 2.0f : 1.5f));
        }
        if (d.over == Doing::Cut || d.over == Doing::Band) {   // what is taken away: shut over it, from above its highs, from below its lows
            for (int sd = 0; sd < 2; ++sd) {
                const auto& v = sd ? d.line2 : d.line;
                if (v.empty()) continue;
                juce::Path p;
                const float edge = sd ? b.getBottom() : b.getY();
                p.startNewSubPath(b.getX(), edge);
                for (int i = 0; i <= 64; ++i) p.lineTo(b.getX() + (float) i / 64.0f * b.getWidth(), b.getBottom() - v[(size_t) i] * b.getHeight());
                p.lineTo(b.getRight(), edge);
                p.closeSubPath();
                g.setColour(col(Role::well).withAlpha(0.8f));
                g.fillPath(p);
                curve::path(g, v.data(), 65, [&](int i, float y) { return juce::Point<float>(b.getX() + (float) i / 64.0f * b.getWidth(), b.getBottom() - y * b.getHeight()); }, col(Role::ink), full() ? 2.0f : 1.5f);
            }
        }
    }
    if (full()) text(g, fit({ d.says, name }, w - 12.0f, 13.0f, Medium), { 6.0f, h - 19.0f, w - 12.0f, 16.0f }, 13.0f, Medium, Role::mid, juce::Justification::centredLeft);
}
} // namespace win
