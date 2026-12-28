// LOAF BREAKER VST, the one window (28 Dec 2026, FLEXOR: "avoir des visuels sur les courbes des trucs que je modifie", "chaque effet puisse avoir un visuel qui est attaché
// quand c'est pertinent"): what a setting does, drawn. Each takes any size; a hand pulls a value where it is seen (Handle), and nothing where nothing can be pulled. Every
// curve is the engine's own maths (firmware/app/dsp) on the values XModel says, so a hand's turn is seen at once.
#pragma once
#include "Controls.h"
#include "Waves.h"

namespace win
{
// ---- what they share: told by XModel, painted again only when a number it draws from is another ----
enum class Form : uint8_t { Tile, Full };        // a small picture in a column (34 x 34 to 160 x 56): nothing to pull, no words; whole: its grid, its words, its handles
class Curve : public Touch
{
public:
    Curve(Ctx&, const char* name, Form, uint32_t pieces = 0);
    ~Curve() override;
    const Form form;
    const std::vector<float>& data() const { return now; }   // what it draws from, in its own order (each class says it)
    void again();                                // read again at once (its setting is another)
    void paint(juce::Graphics&) override;
    void resized() override { place(); }
protected:
    virtual void read(std::vector<float>&) = 0;
    virtual void draw(juce::Graphics&, juce::Rectangle<float>) = 0;   // (its hole is there already)
    virtual void place();                        // its handles
    virtual void told(const XModel::Moved&) {}
    bool full() const { return form == Form::Full; }
    bool pulls() const override { return false; }
    Handle& handle(ValueRef sideways, ValueRef up, Role, const char* part, const juce::StringArray& names, Handle::Shape = Handle::Ring);
    void watch(XModel::Ad);                      // a setting it reads
    double num(XModel::Ad, int k, double none = 0.0);   // its value's number
    float at(XModel::Ad, int k, float none = 0.0f);     // its gauge, 0..1
    std::unique_ptr<Board> board;
    std::vector<Handle*> hooks;
    std::vector<float> now;
    juce::Rectangle<float> area() const;         // what a tile or a whole one draws in
private:
    juce::String heardNow;
};
float gaugeAt(XModel&, XModel::Ad, int k, double value);   // the place of the gauge whose value is the nearest to this one
namespace curve                                  // the maths (Test/WinCurves.cpp holds each against the engine)
{
double bandDb(double f, double hz, double db, double q, int kind);   // an EQ's band at f: 0 a bell, 1 a low shelf, 2 a high one
}

// ---- the EQs ----
// data(): the curve in dB, 240 places even in octaves from 20 Hz to 20 kHz (`Eq::hz`), then for each band its gain, its frequency, its Q
class Eq : public Curve
{
public:
    enum What : uint8_t { Pre, Mid, Kick, Effect };   // the kick's three; an effect that is an EQ, by its slot
    Eq(Ctx&, What, Form = Form::Full, XModel::Ad slot = {});
    static constexpr int N = 240;
    static double hz(int i) { return 20.0 * std::pow(1000.0, (double) i / (N - 1)); }
    const What what;
    int bands() const { return (int) b.size(); }
    int inHand() const { return sel; }
    void take(int band);                         // in hand: bigger, its Q's two marks
    std::function<void(int)> onTake;
    struct Band { XModel::Ad db, hz, q; int kDb = 0, kHz = 0, kQ = 0; int kind = 0; bool hasQ = true, hasHz = true; Handle* ring = nullptr; Handle* wide[2] {}; };
    const Band& band(int i) const { return b[(size_t) i]; }
    float xOf(double f) const;
    float yOf(double db) const;
    static constexpr int leastWidth = 180, leastHeight = 90;
protected:
    void read(std::vector<float>&) override;
    void draw(juce::Graphics&, juce::Rectangle<float>) override;
    void place() override;
    void told(const XModel::Moved&) override;
private:
    double octaves(int band);                    // how wide it is, half of it on each side
    void sound();                                // the kick's own spectrum, from its picture: worked out when the kick is another
    std::vector<Band> b;
    int sel = 0;
    double range = 18.0;
    std::vector<float> spec;                     // 0..1, N places
    std::shared_ptr<const LoafBreakerProcessor::Pic> body, front;
};
// the kick's three EQs, one at a time: its tabs, the picture, a card a band (LEVEL FREQ Q, the MID's TYPE)
class EqCard : public Touch
{
public:
    EqCard(Ctx&, int which = 0);                 // 0 PRE, 1 MID, 2 KICK
    ~EqCard() override;
    void show(int which);
    int shown() const { return which; }
    Eq& eq() { return *plot; }
    static constexpr int leastWidth = 260, leastHeight = 260;
    void resized() override;
    void paint(juce::Graphics&) override;
private:
    struct Card;
    int which = -1;
    std::unique_ptr<Tabs> tabs;
    std::unique_ptr<Eq> plot;
    std::vector<std::unique_ptr<Card>> cards;
};
} // namespace win
