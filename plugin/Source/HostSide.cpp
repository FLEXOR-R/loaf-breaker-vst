// HostSide.h says what this is
#include "PluginProcessor.h"
#include "HostSide.h"

// ---- a project's piece: a version, then how the DAW is followed ----
juce::MemoryBlock HostSide::save()
{
    if (asBefore()) return {};           // (a project of before says nothing, and opens again as it did)
    const uint8_t b[2] = { 1, (uint8_t) (dawPlays() ? 1 : 0) };
    return juce::MemoryBlock(b, sizeof b);
}
void HostSide::load(const juce::MemoryBlock& b)
{
    how = b.getSize() < 2 ? AsBefore : b[1] != 0 ? DawPlays : OwnPlay;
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
        core.hostTempo(0.0f);            // (its own tempo)
        if (sync && ran && daw && (ticking || waiting)) out.addEvent(juce::MidiMessage::midiStop(), 0);   // (a DAW gone while it played)
        ticking = waiting = false;
        unheard = ! sync;
        state = Own;
        return;
    }
    // (the core plays from 40 to 300 BPM: a DAW past that is followed at half its tempo, one under it at twice, two of the DAW's bars or half of one a bar)
    const double k = bpm > 300.0 ? 0.5 : bpm < 40.0 ? 2.0 : 1.0, tk = 24.0 * k;
    core.hostTempo(tempoTold ? (float) (bpm * k) : 0.0f);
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
