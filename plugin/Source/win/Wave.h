// LOAF BREAKER VST, the one window (28 Dec 2026): how a sound's wave is painted. The six looks FLEXOR chose from (Ui.cpp's waveColumn, the FM-1's own with them), RGB to start:
// here at the screen's real pixels, straight into a picture's memory, so that a wave as wide as the window costs under a millisecond.
#pragma once
#include "Look.h"

namespace win::wave
{
// ---- the look: one for the sounds, one for the breaks, one for what goes out; kept for the user, for every instance ----
enum Of : uint8_t { Sounds, Breaks, Out };
int style(Of, int fm1 = 0);              // ui::WAVE_*, the FM-1's own turned into the one it shows (fm1: lb_model_t's wstyle)
int picked(Of);                          // as it was chosen (WAVE_FM1 stays that)
void pick(Of, int);
juce::StringArray names();               // "VST", "RGB" ..
uint32_t stamp();                        // moves when one was picked

// ---- a wave as columns ----
struct Cols
{
    std::vector<float> c;                // five a column: the lowest and the highest sample, the lows', mids' and highs' share
    int n() const { return (int) (c.size() / 5); }
    float peak() const;
};
double onset(const LoafBreakerProcessor::Pic&);         // the ms before it begins (the core's own delay, some 5 ms: a hit is drawn at 0)
Cols of(const LoafBreakerProcessor::WaveView&);         // the break in hand, as the core gives it
Cols ofSamples(const int16_t* s, int frames, int n, float rate);   // from its samples, mono

// ---- painting ----
struct Ink                               // how one stretch is laid
{
    float alpha = 1.0f, body = 0.0f;     // body: the level's shape under it, both sides, at that strength (0: none)
    float gain = 1.0f;                   // 1: a full wave fills the height
    float bodyMs = 0.0f, msPerPx = 0.0f; // (how far a crest reaches for the body: the slowest wave's half turn)
    bool solid = true;                   // filled from the middle line (a kick), or only from its lowest to its highest (a break)
    juce::Colour flat;                   // one colour in place of the look's
    std::function<void(int /*pixel column*/, float* /*share*/, juce::Colour* /*colour*/, int& /*n*/)> parts;   // a column cut from the middle out, each its share and colour (PARTS)
};
// A picture's memory laid over a part: waves put in it, then it is laid down once
class Canvas
{
public:
    Canvas(juce::Graphics&, juce::Rectangle<float> where);
    ~Canvas();                           // laid down
    // columns from .. to (of `n`, any order: from > to is played backwards) over r
    void wave(juce::Rectangle<float> r, const float* c, int n, double from, double to, int style, const Ink& = {});
    float scale() const { return px; }
private:
    juce::Graphics& g;
    juce::Rectangle<int> at;
    float px;
    juce::Image img;
    std::unique_ptr<juce::Image::BitmapData> d;
    void line(int x, float y0, float y1, juce::Colour, float a);
    std::vector<float> t;                // (a row's columns, one a pixel)
};
}
