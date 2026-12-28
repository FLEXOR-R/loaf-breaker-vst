// LOAF BREAKER VST, the one window (28 Dec 2026, ONE VIEW): the sounds as pictures. The kick in hand with its handles; the break in hand and its slices; the snare, the hat,
// the clap; a lane's wave along the pattern; any sound small; what goes out. A wave is the sound itself (the silent core plays it), never a drawing of its settings.
#pragma once
#include "Controls.h"
#include "Wave.h"

namespace win
{
using Pics = LoafBreakerProcessor;

// ---- the kick in hand, as heard, from 0 to a little past the next one. Its handles turn the settings its dials turn (28 Dec 2026) ----
class KickView : public Touch
{
public:
    explicit KickView(Ctx&);
    ~KickView() override;
    static constexpr int leastWidth = 420, leastHeight = 84;
    static int wantedHeight(int width) { return juce::jlimit(110, 260, juce::roundToInt((float) width * 0.118f)); }

    void before(std::shared_ptr<const juce::MemoryBlock> kept);   // the kick as it was KEPT (lb_kick_read's bytes): a dotted outline round the wave; null: none
    void showBefore(bool held);          // BEFORE held: that one drawn in place of the one in hand
    void parts(bool);                    // PARTS: the wave cut in HIT, PUNCH, SUB, TAIL, GRIT, each in its colour; else WAVE (its look: wave::Sounds). Kept for the user
    bool parts() const { return cut; }
    void next(bool);                     // the next kick drawn, or this one alone to its last ms
    void zoom(float times);              // 1: as it opens; more: closer
    float zoom() const { return z; }
    void inMs(bool);                     // the ruler in ms, or in steps and beats
    void stretch(bool on) { rulerOn = on; resized(); }

    double nextMs() const { return gap; }            // from a kick to the one that cuts it
    float xAt(double ms) const { return x0 + (float) (ms - from) * px; }
    double msAt(float x) const { return from + (double) (x - x0) / px; }
    int drawn() const { return still.made(); }       // (tests: how many times the wave was painted)
    std::shared_ptr<const Pics::Pic> picture() const { return pic; }
    Handle *hit = nullptr, *punch = nullptr, *drop = nullptr, *time = nullptr, *sub = nullptr, *grit = nullptr, *tail = nullptr, *end = nullptr, *cross = nullptr, *split = nullptr;
    Button *bPlus = nullptr, *bMinus = nullptr, *bParts = nullptr, *bNext = nullptr;

    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseDown(const juce::MouseEvent&) override;
protected:
    void click(const juce::MouseEvent&) override;
    void pull(const juce::MouseEvent&) override;
    bool pulls() const override { return onRuler; }
    juce::String said() override { return "THE KICK, AS HEARD"; }
private:
    void told(const XModel::Moved&);
    void ask();                          // its pictures, for what is seen
    void lay();                          // the scale, then the handles
    void waves(juce::Graphics&);
    void lines(juce::Graphics&);
    void labels(juce::Graphics&);
    float level(int a, int k = 0);
    double ms(int a, int k, double none);
    double semis(double t);
    float yPitch(double semi) const;
    double whole() const;                // its last ms
    static constexpr float x0 = 14.0f, TOP = 20.0f, FOOT = 18.0f, SHAPE = 1.6f;   // (SHAPE: a layer's fall as it is drawn, flatter than the layer's own: the drive holds it up)
    float cy() const { return TOP + ((float) getHeight() - TOP - FOOT) * 0.5f; }
    float amp() const { return juce::jmax(4.0f, ((float) getHeight() - TOP - FOOT) * 0.5f - 2.0f); }
    float ground() const { return (float) getHeight() - FOOT; }

    std::unique_ptr<Board> board;
    Still still;
    std::shared_ptr<const Pics::Pic> pic, kept, alone[4];
    std::shared_ptr<const juce::MemoryBlock> keptIs;
    std::vector<Pics::PicAsk> asks;
    uint64_t rev = 1;
    double gap = 353.0, step = 88.0, from = 0.0, handMs = 0.0, tailT = -1.0;
    float px = 2.0f, z = 1.0f;
    bool cut = false, showNext = true, isMs = false, holdBefore = false, onRuler = false, rulerOn = true;
    int slot = -1;
    uint32_t looks = 0;
};
}
