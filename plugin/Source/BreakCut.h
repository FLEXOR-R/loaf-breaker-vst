// LOAF BREAKER VST (28 Dec 2026): a sound looked at as a break: how fast it goes, where its bars begin, and the bars cut out of it as the plugin's own
// breaks are (firmware/tools/prep_breaks.py): 44.1 kHz, mono, as loud as the others, sixteen slices on an even grid. Nothing of JUCE nor of the
// plugin: numbers in, numbers out, the same on every machine, on whatever thread asks.
#pragma once
#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

namespace breakcut
{
constexpr int RATE = 44100, SLICES = 16;
constexpr double BPM_LOW = 40.0, BPM_HIGH = 300.0;     // what a hand may ask for
constexpr double HEARD_LOW = 120.0, HEARD_HIGH = 260.0;   // what is heard: a loop at 90 is 180, as a hardcore producer counts
constexpr int MAX_LEN = 1 << 20;                          // samples a break may have in the core (firmware/app/app.h CH_PCM_MAX, LB_BIG)

struct Guess
{
    // what was made of it: the numbers are there to be used but for Silent, OneHit and TooShort (then: what is wrong)
    enum What { Found, Unsure, Moves, Long, Silent, OneHit, TooShort } what = Silent;
    double bpm = 170.0;
    double start = 0.0;          // where bar 1 begins, in seconds
    int bars = 2;                // taken: 1 or 2 (the FM-1's breaks are 32 steps long: never more)
    int barsThere = 0;           // whole bars from bar 1 to the end
    float sure = 0.0f;           // 0..1
    bool trimmed = false;        // the file is a loop of whole bars: its length tells its tempo
};
// a mono sound: its tempo, its first bar. hint: a tempo the file's name says (0 none). stop: given up as soon as it is true
Guess guess(const float* x, size_t n, double rate, double hint = 0.0, const std::atomic<bool>* stop = nullptr);
// how many bars there are from `start` on (the last one may lack its last 16th: it is filled with silence)
int barsFrom(size_t n, double rate, double bpm, double start);
// the attack nearest to `at` (seconds), at most `reach` away: where a hand that moves bar 1 wants it; `at` itself when nothing starts there
double attackNear(const float* x, size_t n, double rate, double at, double reach);

// the bars cut: 16-bit mono at 44.1 kHz, exactly bars * 240 / bpm seconds, at -12 LUFS as the plugin's own (peaks held under full scale). Empty: longer than a
// break may be, nothing there
std::vector<int16_t> cut(const float* x, size_t n, double rate, double bpm, double start, int bars, const std::atomic<bool>* stop = nullptr);
double loudness(const float* x, size_t n, double rate);   // LUFS, as heard (BS.1770, gated), of one channel

// the tempo a file's name says ("AMEN_175bpm", "loop 90 BPM"), 0 none; and a break's name from it: capitals and digits, at most 12 with its tempo at its end
// ("MYLOOP 175"), as the plugin's own
double bpmOfName(const std::string& stem);
std::string nameOf(const std::string& stem, double bpm);
std::string cleaned(const std::string& typed);            // (what a hand typed, as it can be: 12 at most)
}
