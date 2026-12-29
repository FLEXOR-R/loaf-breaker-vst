// HostSide.h says what this is
#include "PluginProcessor.h"
#include "HostSide.h"
#include "HostTable.h"

// ---- a project's piece: a version, how the DAW is followed (1 its PLAY starts it, 0 not, 2 as before 28 Dec 2026), then what the DAW holds down: ROLL (0..3),
// KICKS OFF, KILL BREAK (a hand's are let go when a project is opened, as the FM-1's) ----
juce::MemoryBlock HostSide::save()
{
    uint8_t b[5] = { 1, (uint8_t) (asBefore() ? 2 : dawPlays() ? 1 : 0) };
    heldNow(b + 2);
    if (asBefore() && ! (b[2] | b[3] | b[4])) return {};   // (a project of before says nothing, and opens again as it did)
    return juce::MemoryBlock(b, sizeof b);
}
void HostSide::load(const juce::MemoryBlock& b)
{
    how = b.getSize() < 2 || b[1] == 2 ? AsBefore : b[1] != 0 ? DawPlays : OwnPlay;
    for (size_t i = 0; i < 3; ++i) heldIn[i] = b.getSize() >= 5 ? (uint8_t) b[2 + i] : (uint8_t) 0;
}

// ---- the transport (28 Dec 2026). The DAW hands its place once a block: in quarter notes since the song began, its last bar line, its time signature, its
// loop. Until 0.9.138 a tick went out each time the place passed the next one due: a loop going back left the next one ahead, and none went out until the
// DAW had caught up; every bar was four beats. ----
static constexpr double JUMP = 0.06;     // a quarter note's part (a 64th): nearer than that the DAW hasn't jumped, the core's own correction takes it in
static constexpr double TOL = 0.002;     // .. and a place told a hair to one side of a line is on it

double HostSide::nextLine(double from) const
{
    auto line = [&](double q) { return bar0 + std::ceil((q - bar0) / bar - 1e-7) * bar; };
    const double b = line(from);         // (the DAW's loop inside one bar, no bar line in it to wait for: it begins one)
    return loops() && from <= loopA && line(loopA - TOL) >= loopB - TOL ? juce::jmin(b, loopA) : b;
}

bool HostSide::look(int n, double rate, const juce::AudioPlayHead* ph)
{
    juce::Optional<juce::AudioPlayHead::PositionInfo> pos;
    if (ph != nullptr) pos = ph->getPosition();
    here = pos.hasValue();
    lines = nPc = 0;
    ran = runs && ! unheard;             // (SYNC on again while the DAW plays: as its PLAY)
    unheard = false;
    runs = here && pos->getIsPlaying();
    fresh = runs && ! ran;
    skipped = 0.0;
    const double was = endBpm;
    tempoTold = false;
    if (here)
        if (const auto t = pos->getBpm())
            if (*t > 1.0 && *t < 10000.0) bpm = *t, tempoTold = true;
    const bool told = here && pos->getPpqPosition().hasValue();
    if (! runs) { tells = told; return false; }
    double p0 = told ? *pos->getPpqPosition() : 0.0;
    if (told && ! tempoTold && ! fresh && tells && p0 > endPpq && endLen > 0.0) {   // (a place and no tempo: from one block to the next)
        const double t = (p0 - endPpq) * 60.0 / endLen;
        if (t > 20.0 && t < 999.0) bpm = t, tempoTold = true;
    }
    perQ = rate * 60.0 / bpm;
    if (! told)                          // (a DAW that doesn't say where it is: counted here, from its PLAY)
        p0 = fresh || tells ? 0.0 : endPpq + endLen * bpm / 60.0;
    if (told != tells) fresh = true;
    tells = told;
    bar = 4.0, bar0 = 0.0;
    if (const auto s = here ? pos->getTimeSignature() : juce::Optional<juce::AudioPlayHead::TimeSignature>())
        if (s->numerator > 0 && s->numerator <= 128 && s->denominator > 0 && s->denominator <= 128) bar = 4.0 * s->numerator / s->denominator;
    if (told)
        if (const auto b = pos->getPpqPositionOfLastBarStart()) bar0 = *b;
    bool jumped = false;
    if (! fresh && told) {               // is it where the last block left it, whatever the tempo did meanwhile
        const double a = endPpq + endLen * juce::jmin(was, bpm) / 60.0, b = endPpq + endLen * juce::jmax(was, bpm) / 60.0, slack = JUMP + 0.25 * (b - a);
        const double back = wrapped ? before : 0.0;   // (a DAW that loops between two blocks, not inside one: behind by what this one played past the loop's end)
        auto there = [&](double p) { return p >= a - slack - back && p <= b + slack; };
        if (! there(p0)) {
            if (wrapped && there(p0 - loopLen)) tick0 += loopLen;   // (its loop's end passed, and it went on)
            else jumped = true, skipped = p0 - b;
        }
    }
    wrapped = false;
    int at = 0;
    loopA = loopB = 0.0;
    if (told && pos->getIsLooping())
        if (const auto l = pos->getLoopPoints()) loopA = l->ppqStart, loopB = l->ppqEnd;
    if (loopB - loopA > 0.0) loopLen = loopB - loopA;
    while (at < n && nPc < 4) {
        int m = n - at;
        const bool turn = nPc < 3 && loops() && p0 >= loopA - TOL && p0 < loopB - 1e-9 && p0 + m / perQ > loopB + 1e-9;
        if (turn) m = juce::jlimit(1, m, (int) std::ceil((loopB - p0) * perQ - 1e-6));
        const double p1 = p0 + m / perQ;
        pc[nPc++] = { at, m, p0, turn ? loopB : p1, jumped };
        for (double b = nextLine(p0 - TOL); b < pc[nPc - 1].end - TOL && lines < 16; b += bar) ++lines;
        at += m;
        endPpq = p0;
        if (at < n) { jumped = wrapped = true; p0 = loopA + (p1 - loopB); }
        else endLen = m / rate;
    }
    endBpm = bpm;
    return fresh;
}

void HostSide::clock(Core& core, bool sync, juce::MidiBuffer& out)
{
    const bool daw = how.load() == DawPlays;
    if (! sync || ! here) {
        core.hostTempo(0.0f), proc.hostBpm = 0.0f;   // (its own tempo)
        if (sync && ran && daw && (ticking || waiting)) out.addEvent(juce::MidiMessage::midiStop(), 0);   // (a DAW gone while it played)
        ticking = waiting = false;
        unheard = ! sync;
        state = Own;
        return;
    }
    // (the core plays from 40 to 300 BPM: a DAW past that is followed at half its tempo, one under it at twice, two of the DAW's bars or half of one a bar)
    const double k = bpm > 300.0 ? 0.5 : bpm < 40.0 ? 2.0 : 1.0, tk = 24.0 * k;
    core.hostTempo(tempoTold ? (float) (bpm * k) : 0.0f), proc.hostBpm = tempoTold ? (float) (bpm * k) : 0.0f;
    bool playing = core.playing() != 0;
    if (! runs) {
        if (ran && daw) { out.addEvent(juce::MidiMessage::midiStop(), 0); playing = false; }
        ticking = waiting = false;
        state = Own;
        before = 0.0;
        return;
    }
    double late = TOL;                   // how far past a line it may still start on it
    if (fresh) { ticking = false; waiting = daw; late = 0.01; }
    for (int i = 0; i < nPc; ++i) {
        const auto& p = pc[i];
        auto at = [&](double q) { return juce::jlimit(p.at, p.at + p.n - 1, p.at + (int) std::ceil((q - p.ppq) * perQ - 1e-3)); };
        bool cut = false, gone = false;
        double upTo = p.end;
        if (p.jumped) {
            // (a DAW that loops without saying so is past the line already when it says where it is: by one block at the most)
            late = i == 0 ? 0.01 + before : TOL;
            const double far = i == 0 ? skipped : -loopLen;
            const bool beats = std::abs(far - std::round(far)) < 0.01;
            if (! waiting && ticking) {
                if (playing && (daw || ! beats)) waiting = cut = true;   // (by its own PLAY, a jump of whole beats leaves it on them: nothing to do)
                else if (beats) tick0 += std::round(far);
                else ticking = false;
            }
        }
        if (waiting) {
            const double b = nextLine(p.ppq - late);
            if (b < p.end - 1e-9) {
                out.addEvent(juce::MidiMessage::midiStart(), at(b));
                tick0 = b;
                ticks = 0;
                ticking = playing = true;
                waiting = false;
            } else if (cut) {
                out.addEvent(juce::MidiMessage::midiStop(), p.at);
                ticking = playing = false;
            }
            late = TOL;
        }
        if (daw && ticking && loops() && p.ppq < loopB && nextLine(loopA - 0.01) > loopA + 0.01) {
            // (its loop begins between two bar lines, nothing to start there: the core stops one of its blocks before the end, it would play the
            // step after it otherwise)
            const double stop = loopB - (256.0 / 44100.0 + 0.001) * bpm / 60.0;
            if (stop < p.end) {
                upTo = juce::jmax(stop, p.ppq);
                gone = true;
            }
        }
        if (! daw && ! playing) ticking = false;
        if (! ticking && ! waiting && playing) {   // (playing already, by hand: held to the DAW's beats from where it is)
            tick0 = std::ceil(p.ppq * tk - 1e-6) / tk;
            ticks = 0;
            ticking = true;
        }
        if (ticking)
            for (double q; (q = tick0 + (double) ticks / tk) < upTo - 1e-9; ++ticks)
                out.addEvent(juce::MidiMessage::midiClock(), at(q));
        if (gone) {
            out.addEvent(juce::MidiMessage::midiStop(), at(upTo));
            ticking = playing = false;
            waiting = true;
        }
    }
    before = pc[nPc - 1].n / perQ;
    state = waiting ? Waiting : ticking && playing ? Following : Own;
}

void HostSide::sayDoing(bool sync, bool running, bool started)
{
    state = ! sync || ! running ? Own : started ? Following : Waiting;
}

bool HostSide::playPressed(Core& core, bool sync)
{
    if (! sync || ! runs || how.load() != OwnPlay) return false;
    if (waiting) { waiting = false; return true; }   // (pressed again before the line: no)
    uint32_t o[6] {};
    core.lights(o);
    if (core.playing() || o[0] & (1u << LB_SEL | 1u << LB_REC)) return false;   // (SEL + PLAY, REC + PLAY: the FM-1's own)
    waiting = true;
    return true;
}

void HostSide::note(const uint8_t* d, int len, int at, juce::MidiBuffer& out)
{
    if (len < 3) return;
    const int st = d[0] & 0xF0, k = d[1] & 127;
    if (st == 0x90 && d[2]) held[k >> 5] |= 1u << (k & 31);
    else if (st == 0x80 || st == 0x90) held[k >> 5] &= ~(1u << (k & 31));
    else if (st == 0xB0 && (k == 120 || k >= 123))
        for (int i = 48; i < 75; ++i)    // (the slices and the black keys: a drum's note has no end)
            if (held[i >> 5] >> (i & 31) & 1u) {
                held[i >> 5] &= ~(1u << (i & 31));
                out.addEvent(juce::MidiMessage::noteOff(1, i), at);
            }
}

// ---- the settings the DAW automates (28 Dec 2026). Each has its value in the DAW's hands (`v`), the core has the truth. What the DAW sets is marked
// `asked` and goes to the core at the next block, by the firmware's own ways; what the core has is read a few settings a block, all of them about thirty
// times a second, and told to the DAW (on the message thread) when it has changed. ----
using namespace host;
static constexpr int KICKS = 20, PATTERNS = 64, BREAKS = 256;
static double msNow() { return juce::Time::getMillisecondCounterHiRes(); }

// what a knob writes at each place of its gauge, read from the FM-1 once, again when another kick or effect made it something else
struct Texts
{
    std::vector<float> at;
    juce::StringArray t;
    bool operator==(const Texts& o) const { return at == o.at && t == o.t; }
};

struct HostSide::Named : public juce::AudioProcessorParameterWithID
{
    Named(int n, HostSide& h)
        : AudioProcessorParameterWithID(juce::ParameterID { TABLE[n].id, 2 }, TABLE[n].name), i(n), d(TABLE[n]), side(h), v(d.def) { for (auto& s : said) s = -1.0f; }
    const int i;
    const Def& d;
    HostSide& side;
    std::atomic<float> v;
    std::atomic<bool> asked { false };
    std::atomic<double> dawAt { -1e9 };          // when the DAW set it last
    std::atomic<Texts*> texts { nullptr };
    std::vector<std::unique_ptr<Texts>> all;     // (every one there has been, few: a reader may still be in one; the message thread's)
    juce::SpinLock nowLock;                      // its value now as the FM-1 writes it (never waited for by the audio thread)
    char now[20] {};
    float nowAt = -1.0f;
    // the message thread's
    double gestEnd = 0.0;                        // a hand is on it, for the DAW, until then (0: none)
    int hands = 0;                               // the window's own hands on it: it doesn't end before they leave
    std::atomic<double> handAt { -1e9 };
    std::atomic<float> said[8];                  // the last values told while a hand turns it: a DAW that says them back changes nothing
    int nSaid = 0;
    char tried[20] {};

    bool readFrom() const { return d.how == Fn || d.how == Put; }
    int places() const { return d.how == Kick ? KICKS : d.how == Pattern ? PATTERNS : d.how == Break ? BREAKS : d.how == Roll ? 4 : readFrom() ? 0 : 2; }
    float getValue() const override { return v.load(); }
    float getDefaultValue() const override { return d.def; }
    int getNumSteps() const override { return readFrom() ? AudioProcessorParameterWithID::getNumSteps() : places(); }
    bool isDiscrete() const override { return ! readFrom(); }
    bool isBoolean() const override { return places() == 2; }
    void setValue(float x) override;
    juce::String getText(float x, int most) const override;
    float getValueForText(const juce::String& s) const override;
};

struct HostSide::Settings : private juce::Timer
{
    explicit Settings(HostSide& h) : side(h), proc(h.proc)
    {
        for (int i = 0; i < N; ++i) {
            p.push_back(new Named(i, h));
            proc.addParameter(p.back());         // (the processor's from now on)
            const auto& d = TABLE[i];
            if (! (p[(size_t) i]->readFrom() || d.how == Split)) continue;
            int k = 0;
            while (k < nAds && std::memcmp(&ads[k], &d.a, sizeof d.a) != 0) ++k;
            ads[k] = d.a;
            nAds = juce::jmax(nAds, k + 1);
            slot[i] = 4 * k + d.knob;
        }
        startTimerHz(30);
    }
    ~Settings() override { stopTimer(); }

    HostSide& side;
    LoafBreakerProcessor& proc;
    std::vector<Named*> p;
    // ---- the audio thread's ----
    lb_xaddr_t ads[N] {};
    int nAds = 0, slot[N] {};
    lb_xknob_t val[4 * N] {};
    int at = 0, turn = 0;                        // the address read next; the setting served next
    int start = -1;                              // the kick and the pattern in hand when this round of reading began
    bool going[N] {}, waiting[N] {};             // on its way (a knob far from there); its value there, not read again yet
    float to[N] {}, last[N] {};
    double at0[N] {}, ms = 0.0, from = 0.0, owed = 0.0;   // (when it was put; the core's time; when this round of reading began, the addresses it may read)
    std::atomic<bool> tell[N] {}, byHand[N] {};
    enum { KIL, KBR, RL, NH };                   // the keys held for the DAW
    struct Key { int want = 0, down = 0; bool busy = false, stays = false; double at = 0.0; } key[NH];   // (stays: latched, it stays on without its key)
    std::atomic<bool> holds[NH] {}, moving { false };   // (the DAW has it on; something is on its way)
    bool first = true;
    int fillS = 0;                               // CHAOS FILL: 0 no, 1 pressed, 2 waits for its bar's end, 3 plays
    double fillAt = 0.0, dropAt = -1e9;

    static int keyOf(Way h, int id) { return h == Roll ? RL : id == 12 ? KIL : KBR; }
    static int fnOf(int k, int want) { return k == RL ? want - 1 : k == KIL ? 12 : 20; }
    static int bitOf(int k, int want) { return k == RL ? 1 << (1 + want) : k == KIL ? 1 : 2; }

    void reset()
    {
        for (int i = 0; i < N; ++i) going[i] = waiting[i] = false;
        for (auto& k : key) k = {};
        for (auto& h : holds) h = false;
        moving = false;
        key[KIL].stays = true;                   // (a new FM-1's KIL is latched, KILL BREAK's key held; found out below when it isn't so)
        at = 0, start = -1, fillS = 0;
        dropAt = -1e9;
    }

    // one setting to its place. false: not there yet, the next block goes on
    bool put(Core& c, int i, int& cost)
    {
        const auto& d = TABLE[i];
        const float x = to[i];
        const auto pick = [x](int n) { return juce::jlimit(0, n - 1, (int) std::lround(x * (float) (n - 1))); };
        switch (d.how) {
        case Kick:
            if (const int by = pick(KICKS) - c.get(6)) c.xTurn(d.a, d.knob, by, nullptr);
            cost += 8;
            break;
        case Pattern:
            if (pick(PATTERNS) != c.get(7)) c.step(5, pick(PATTERNS), 0, 0, 0);
            cost += 4;
            break;
        case Break: {
            const int b = juce::jmin(pick(BREAKS), c.get(1) - 1);
            if (b >= 0 && b != c.get(0)) c.breakGo(b);
            cost += 4;
            break;
        }
        case Drop:
            if (x >= 0.5f && c.get(8) == 0) { c.viewEdit(6, 2, 0, 0, 0); dropAt = ms; }
            break;
        case Fill:
            if (x >= 0.5f && fillS == 0 && c.playing()) { fillS = c.fn(d.f, 1) ? 1 : 0; fillAt = ms; }
            break;
        case Roll:
        case Held: {
            auto& k = key[keyOf(d.how, d.f)];
            k.want = d.how == Roll ? pick(4) : pick(2);
            k.busy = true;
            holds[keyOf(d.how, d.f)] = k.want != 0;
            break;
        }
        case Split: {
            lb_xknob_t k[4];
            c.xRead(&d.a, 1, k);
            if ((std::strcmp(k[d.knob].val, "OFF") != 0) != (x >= 0.5f)) c.xTurn(d.a, d.knob, x >= 0.5f ? 1 : -1, nullptr);
            break;
        }
        case BrkSeq:                             // (2: nothing written in it, nothing to switch)
            if (const int b = c.get(9); b != 2 && (b != 0) != (x >= 0.5f)) c.bseqEdit(5, 0, 0);
            break;
        case Fn:
            c.skSet(d.f, x * d.top);
            break;
        case Put:
            cost += 7;
            return c.xPut(d.a, d.knob, x * d.top, 64, nullptr) != 0;
        }
        return true;
    }

    void apply(Core& c)
    {
        int cost = 0;                            // (a block's part of the work: the rest at the next one)
        const auto serve = [&](int i) {
            auto& q = *p[(size_t) i];
            if (q.asked.exchange(false)) { to[i] = q.v.load(); going[i] = true; }
            while (going[i] && cost < 32) {
                ++cost;
                if (! put(c, i, cost)) continue;
                going[i] = false;
                waiting[i] = true;
                at0[i] = ms;
                proc.extDone++;                  // (no step for UNDO, as the macros)
            }
            return ! going[i];
        };
        for (int i : { 1, 2, 0 }) serve(i);      // (the pattern, the break, the kick first: the settings after them are theirs)
        for (int k = 0; k < N && cost < 32; ++k) {
            if (! serve(turn)) break;            // (one at a time: the firmware goes on where it left that one)
            turn = (turn + 1) % N;
        }
        keys(c);
        bool some = false;
        for (bool g : going) some = some || g;
        moving = some;
    }

    // the FM-1's keys pressed for the DAW: down until it is on, let go when it stays on without. Two at once are all there is: the others wait
    void keys(Core& c)
    {
        const int on = c.get(10);
        for (int n = 0; n < NH; ++n) {
            auto& k = key[n];
            if (! k.busy || ms - k.at < 4.0) continue;   // (heard at its next millisecond)
            const auto press = [&](int w) { if (c.fn(fnOf(n, w), 1)) { k.down = w; k.at = ms; } };
            const auto let = [&] { c.fn(fnOf(n, k.down), 0); k.down = 0; k.at = ms; };
            const int is = n == RL ? (on & 4 ? 1 : on & 8 ? 2 : on & 16 ? 3 : 0) : (on & bitOf(n, 1)) != 0;
            if (k.want != 0) {
                if (k.down == k.want) {
                    if (k.stays && is == k.want) let();
                    else k.busy = k.stays;
                } else if (k.down != 0) let();
                else if (is == k.want) k.busy = false;
                else { if (k.stays && k.at > 0.0 && ms - k.at < 60.0) k.stays = false; press(k.want); }
            } else if (k.down != 0) let();
            else if (is != 0) {
                if (ms - k.at < 60.0) continue;          // (its release seen first)
                k.stays = true;
                press(is);                               // (latched: once more is off)
            } else k.busy = false;
        }
        if (fillS == 1) { c.fn(34, 0); fillS = 2; }
        else if (fillS == 2) { if (on & 32) fillS = 3; else if (ms - fillAt > 6000.0 || ! c.playing()) fillS = 0; }
        else if (fillS == 3 && ! (on & 32)) fillS = 0;
    }

    float now(Core& c, int i, int on) const
    {
        const auto& d = TABLE[i];
        switch (d.how) {
        case Kick: return (float) c.get(6) / (float) (KICKS - 1);
        case Pattern: return (float) c.get(7) / (float) (PATTERNS - 1);
        case Break: return (float) c.get(0) / (float) (BREAKS - 1);
        case Drop: return c.get(8) != 0 || ms - dropAt < 40.0 ? 1.0f : 0.0f;
        case Fill: return fillS != 0 ? 1.0f : 0.0f;
        case Roll: return (float) (key[RL].busy || key[RL].down ? key[RL].want : on & 4 ? 1 : on & 8 ? 2 : on & 16 ? 3 : 0) / 3.0f;
        case Held: {
            const auto& k = key[keyOf(Held, d.f)];
            return (float) (k.busy || k.down ? k.want : (on & bitOf(keyOf(Held, d.f), 1)) != 0);
        }
        case Split: return std::strcmp(val[slot[i]].val, "OFF") == 0 || ! val[slot[i]].name[0] ? 0.0f : 1.0f;
        case BrkSeq: return c.get(9) == 1 ? 1.0f : 0.0f;
        case Fn:
        case Put: break;
        }
        const auto& k = val[slot[i]];            // (no gauge, no name: an empty effect slot)
        return k.name[0] == 0 || k.norm < -0.5f ? 0.0f : juce::jlimit(0.0f, 1.0f, k.norm / d.top);
    }

    static int inHand(Core& c) { return c.get(6) | c.get(7) << 8 | c.get(0) << 16; }

    void read(Core& c, bool all, bool quiet)
    {
        if (all) at = 0, start = -1;
        owed = juce::jmin(owed, 64.0);            // (all of them about every 25 ms, whatever the block)
        if (at == 0) start = inHand(c), from = ms;
        for (; at < nAds && (all || owed >= 1.0); owed -= 1.0, ++at) c.xRead(ads + at, 1, val + 4 * at);
        if (at < nAds) return;
        at = 0;
        if (start != inHand(c)) return;          // (another kick meanwhile: half of one and half of the other)
        const int on = c.get(10);
        const bool hand = (proc.gestHands & 2) != 0 && msNow() - proc.gestLast < 450.0;
        for (int i = 0; i < N; ++i) {
            auto& q = *p[(size_t) i];
            const float x = now(c, i, on);
            if (q.readFrom()) {
                const juce::SpinLock::ScopedTryLockType tl(q.nowLock);
                if (tl.isLocked()) {
                    std::memcpy(q.now, val[slot[i]].name[0] ? val[slot[i]].val : "EMPTY", val[slot[i]].name[0] ? sizeof q.now : 6);
                    q.now[sizeof q.now - 1] = 0;
                    q.nowAt = x;
                }
            }
            float was = q.v.load();
            if (going[i] || q.asked.load()) continue;
            const bool put = waiting[i];         // (what the DAW set, taken: as near as the knob goes; refused, the DAW is told so)
            if (put && at0[i] > from) continue;  // (read before it was there)
            waiting[i] = false;
            if (! put && x == last[i] && ! all) continue;
            last[i] = x;
            if (x == was || ! q.v.compare_exchange_strong(was, x) || quiet || std::abs(x - was) <= (put ? 0.0151f : 1e-5f)) continue;
            byHand[i] = hand;
            tell[i] = true;
        }
    }

    // ---- the message thread's ----
    static constexpr double HOLD = 350.0;        // (ms a hand stays on after its last turn)
    static bool move(int i) { return i < 3; }    // (KICK, PATTERN, BREAK: one hand's turn that changes many others)
    void timerCallback() override
    {
        const double t = msNow();
        proc.macroPoll();
        names();
        int n = 0;
        for (int i = 0; i < N; ++i) n += tell[i].load() && byHand[i].load() && ! move(i);
        for (int i = 0; i < N; ++i) {
            auto& q = *p[(size_t) i];
            if (tell[i].exchange(false) && ! q.asked.load()) {
                if (byHand[i].load() && (n <= 3 || move(i))) {
                    if (q.gestEnd == 0.0) q.beginChangeGesture();
                    q.gestEnd = t + HOLD;
                }
                say(q, t);
            }
            if (q.gestEnd != 0.0 && t > q.gestEnd && q.hands == 0) { q.gestEnd = 0.0; q.endChangeGesture(); }
        }
        stale(t);
    }

    static Named*& telling() { static thread_local Named* q = nullptr; return q; }
    void say(Named& q, double t)
    {
        const float x = q.v.load();
        q.said[(size_t) (q.nSaid++ & 7)] = x;
        if (q.gestEnd != 0.0) q.handAt = t;
        telling() = &q;
        q.setValueNotifyingHost(x);
        telling() = nullptr;
    }

    void names()
    {
        bool other = false;
        for (int i = 0; i < LoafBreakerProcessor::NMACRO; ++i)
            if (auto* m = dynamic_cast<MacroParam*>(proc.params.getParameter("macro" + juce::String(i + 1)))) {
                const int f = proc.macroFn[i].load();
                other = m->moves(f >= 0 ? proc.skNames[f] : juce::String()) || other;
            }
        if (other) proc.updateHostDisplay(juce::AudioProcessorListener::ChangeDetails().withParameterInfoChanged(true));
    }

    bool writes(Core& c, int i, lb_xlist_t& l) { const auto& q = *p[(size_t) i]; return q.readFrom() && c.xList(q.d.a, q.d.knob, &l) > 0; }   // what it writes at each place, read
    void keep(int i, const lb_xlist_t& l)        // .. and kept: never by whoever makes the sound (it asks for memory)
    {
        auto& q = *p[(size_t) i];
        auto t = std::make_unique<Texts>();
        for (int k = 0; k < l.o.n; ++k)
            if (l.at[k] > -0.5f) { t->at.push_back(juce::jmin(1.0f, l.at[k] / q.d.top)); t->t.add(juce::String::fromUTF8(l.o.v[k])); }
        if (t->at.empty()) return;
        for (auto& o : q.all) if (*o == *t) { q.texts = o.get(); return; }
        if (q.all.size() >= 64) q.all.erase(q.all.begin() + (q.all.front().get() == q.texts.load() ? 1 : 0));   // (gone since a long time)
        q.all.push_back(std::move(t));
        q.texts = q.all.back().get();
    }

    double staleAt = 0.0;
    void stale(double t)                         // a value that the texts kept don't have: another kick's, another effect's
    {
        if (t < staleAt) return;
        int which[N], n = 0;
        for (int i = 0; i < N; ++i) {
            auto& q = *p[(size_t) i];
            if (! q.readFrom()) continue;
            char now[20];
            { const juce::SpinLock::ScopedLockType sl(q.nowLock); std::memcpy(now, q.now, sizeof now); }
            if (now[0] == 0 || std::strcmp(now, "EMPTY") == 0 || std::strcmp(now, q.tried) == 0) continue;
            const auto* k = q.texts.load();
            if (k != nullptr && k->t.contains(juce::String::fromUTF8(now))) continue;
            std::memcpy(q.tried, now, sizeof now);
            which[n++] = i;
        }
        if (n == 0) return;
        staleAt = t + 500.0;
        const auto l = std::make_unique<lb_xlist_t>();
        const bool silent = proc.twinState.load() == 1;   // (in the silent core, when there is one; else in the one that plays, a few microseconds each)
        for (int k = 0; k < n; ++k) {
            bool ok = false;
            auto f = [&](Core& c) { ok = writes(c, which[k], *l); };
            if ((silent ? proc.silent(false, f) : proc.onCore(f)) && ok) keep(which[k], *l);
        }
    }
};

void HostSide::Named::setValue(float x)          // (any thread, the audio thread too)
{
    if (Settings::telling() == this) return;     // (it is what the core has: nothing to do)
    x = juce::jlimit(0.0f, 1.0f, x);
    const double t = msNow();
    if (t - handAt.load() < 1000.0)
        for (auto& s : said) if (std::abs(s.load() - x) < 1e-5f) return;
    if (d.how == Break) x = juce::jmin(x, (float) juce::jmax(0, side.proc.nBreaks.load() - 1) / (float) (BREAKS - 1));   // (no break there: the last one)
    if (const int n = places()) x = (float) std::lround(x * (float) (n - 1)) / (float) (n - 1);
    dawAt = t;
    v = x;
    asked = true;
}

juce::String HostSide::Named::getText(float x, int most) const
{
    const auto cut = [most](const juce::String& s) { return most > 0 ? s.substring(0, most) : s; };
    x = juce::jlimit(0.0f, 1.0f, x);
    if (const int n = places()) {
        const int k = (int) std::lround(x * (float) (n - 1));
        static const char* const ROLL[4] = { "OFF", "1/8", "1/16", "1/32" };
        if (d.how == Kick) return cut("KICK " + juce::String(k + 1));
        if (d.how == Pattern) return cut("P" + juce::String(k + 1));
        if (d.how == Roll) return ROLL[k];
        if (d.how != Break) return k ? "ON" : "OFF";
        const juce::ScopedLock sl(side.proc.brkLock);
        const auto& b = side.proc.brkList;
        return cut(b.empty() ? "BREAK " + juce::String(k + 1) : b[(size_t) juce::jmin(k, (int) b.size() - 1)].name);
    }
    {
        const juce::SpinLock::ScopedLockType sl(nowLock);
        if (now[0] && std::abs(nowAt - x) < 1e-4f) return cut(juce::String::fromUTF8(now));
    }
    const auto* t = texts.load();
    if (t == nullptr) return cut(juce::String(juce::roundToInt(x * 100.0f)) + "%");
    size_t k = 0;
    while (k + 1 < t->at.size() && t->at[k + 1] <= x + 1e-4f) ++k;
    // (nearer to the next: that one; two far apart are one value along the way, HOLD's SHORTER)
    if (k + 1 < t->at.size() && t->at[k + 1] - t->at[k] < 0.1f && t->at[k + 1] - x < x - t->at[k]) ++k;
    return cut(t->t[(int) k]);
}

float HostSide::Named::getValueForText(const juce::String& s0) const
{
    const auto plain = [](const juce::String& s) { return s.toUpperCase().removeCharacters(" "); };
    const auto s = plain(s0);
    const auto digits = [](const juce::String& q) { return q.retainCharacters("0123456789.-"); };
    const bool number = digits(s).containsAnyOf("0123456789");
    if (const int n = places()) {
        for (int k = 0; k < n; ++k)
            if (plain(getText((float) k / (float) (n - 1), 0)) == s) return (float) k / (float) (n - 1);
        if (d.how == Roll) return 0.0f;
        if (n == 2) return s == "1" || s == "YES" || s == "TRUE" ? 1.0f : 0.0f;
        return number ? juce::jlimit(0.0f, 1.0f, (float) (digits(s).getIntValue() - 1) / (float) (n - 1)) : v.load();
    }
    const auto* t = texts.load();
    if (t == nullptr) return number ? juce::jlimit(0.0f, 1.0f, digits(s).getFloatValue() / 100.0f) : v.load();
    for (size_t k = 0; k < t->at.size(); ++k) if (plain(t->t[(int) k]) == s) return t->at[k];
    if (! number) return v.load();
    // the nearest number written in the same words ("600 MS", "600": the letters asked for, if any, those it has)
    const auto words = s.removeCharacters("0123456789.+-");
    const float want = digits(s).getFloatValue();
    float best = 1e30f, r = v.load();
    for (size_t k = 0; k < t->at.size(); ++k) {
        const auto q = plain(t->t[(int) k]);
        if (! digits(q).containsAnyOf("0123456789") || (words.isNotEmpty() && ! q.removeCharacters("0123456789.+-").contains(words))) continue;
        const float off = std::abs(digits(q).getFloatValue() - want);
        if (off < best) best = off, r = t->at[k];
    }
    return r;
}

juce::String MacroParam::getName(int most) const
{
    const juce::SpinLock::ScopedLockType sl(l);
    return (fn.isEmpty() ? name : name + ": " + fn).substring(0, most);
}
bool MacroParam::moves(const juce::String& what)
{
    const juce::SpinLock::ScopedLockType sl(l);
    if (fn == what) return false;
    fn = what;
    return true;
}

HostSide::HostSide(LoafBreakerProcessor& p) : proc(p) { set = std::make_unique<Settings>(*this); }
HostSide::~HostSide() = default;
int HostSide::count() { return N; }
juce::AudioProcessorParameter* HostSide::setting(int i) const { return i >= 0 && i < N ? set->p[(size_t) i] : nullptr; }
// (29 Dec 2026: the window's hand and the value's own were two, one in the other: two begins, and an end while the knob was still held, where a DAW in TOUCH lets go)
void HostSide::hand(int i, bool on)
{
    if (i < 0 || i >= N) return;
    auto& q = *set->p[(size_t) i];
    if (on) { if (q.hands++ == 0 && q.gestEnd == 0.0) q.beginChangeGesture(); }
    else if (q.hands > 0) --q.hands;
    q.gestEnd = msNow() + Settings::HOLD;
}
bool HostSide::movedByHost(int i) const { return i >= 0 && i < N && msNow() - set->p[(size_t) i]->dawAt.load() < 250.0; }

int HostSide::named(lb_xaddr_t a, int knob)
{
    a.kind &= 0x7F;
    for (int i = 0; i < N; ++i) {
        const auto& d = TABLE[i];
        if (d.how == Kick ? a.kind == 1 && knob == 6 : d.a.kind != 0 && d.knob == knob && std::memcmp(&d.a, &a, sizeof a) == 0) return i;
    }
    return -1;
}

void HostSide::settings(Core& c, double ms)
{
    if (c.xPut == nullptr || c.fn == nullptr) return;
    set->ms += ms;
    set->owed += 1.4 * ms;
    set->apply(c);
    set->read(c, false, false);
}

void HostSide::opened(Core& c)
{
    unheard = true;                              // (29 Dec 2026: a project put in while the DAW plays, its UNDO, its presets: silent until the DAW's next PLAY. From its next bar)
    if (c.xPut == nullptr || c.fn == nullptr) return;
    set->reset();
    for (int i = 0; i < N; ++i) set->p[(size_t) i]->asked = false;
    set->read(c, true, set->first);              // (just made: nothing to tell)
    set->first = false;
    const auto l = std::make_unique<lb_xlist_t>();
    for (int i = 0; i < N; ++i) if (set->writes(c, i, *l)) set->keep(i, *l);
}

void HostSide::heldNow(uint8_t* b) const
{
    for (int i = 0, n = 0; i < N; ++i) {
        const auto h = TABLE[i].how;
        if (h != Roll && h != Held) continue;
        b[n++] = (uint8_t) (set->holds[Settings::keyOf(h, TABLE[i].f)].load() ? std::lround(set->p[(size_t) i]->v.load() * (h == Roll ? 3.0f : 1.0f)) : 0);
    }
}

void HostSide::heldBack()
{
    for (int i = 0, n = 0; i < N; ++i) {
        const auto h = TABLE[i].how;
        if (h != Roll && h != Held) continue;
        if (const int w = heldIn[n++]) { set->p[(size_t) i]->setValue((float) w / (h == Roll ? 3.0f : 1.0f)); set->p[(size_t) i]->dawAt = -1e9; }
    }
}

void HostSide::settle()
{
    for (int k = 0; k < 60; ++k) {
        bool some = false;
        for (int i = 0; i < N; ++i) some = some || set->p[(size_t) i]->asked.load() || set->moving.load();
        if (! some) return;
        auto f = [this](Core& c) { set->apply(c); };
        if (! proc.onCore(f)) return;
    }
}
