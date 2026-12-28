// The hand on the pattern (28 Dec 2026): its steps as the window shows them, those chosen, what the next ones will be, and every way of writing them. One act is one
// step of UNDO by its own name. A step put or taken shows at once and goes to the core by its queue; whatever touches several is written in the core that plays
// between two blocks, towards what it must be (never "one more"), so that two hands can't make a third thing of it. The drawing follows the core as soon as it answers.
#pragma once
#include "Look.h"

namespace win
{
struct StepVal                           // a drum's step
{
    bool on = false, open = false;       // (open: the hat's)
    uint8_t hits = 0, cond = 0, nudge = 0;   // how many more in it (0..3); CHANCE 0..5; how late 0..7
    int8_t note = 0;                     // the kick's, semitones
    uint8_t sb() const { return (uint8_t) (hits | cond << 2 | nudge << 5); }
    void sb(uint8_t b) { hits = b & 3, cond = (uint8_t) juce::jmin(5, b >> 2 & 7), nudge = b >> 5; }
    bool operator==(const StepVal&) const = default;
};
struct BrkVal                            // a step of the break
{
    uint8_t slice = 1;                   // 0 REST, 1 as the loop, 2.. slice 1..
    int8_t pitch = 0;
    uint8_t flags = 0;                   // bit 0 backwards, bits 1-2 how many more times
    bool operator==(const BrkVal&) const = default;
};
struct Plan                              // what must be so when it is done
{
    uint64_t at[4] {};                   // the steps it says, a bit a step
    StepVal v[4][64];
    int bars[4] {};                      // a lane's length (0: as it is)
    uint32_t brkAt = 0;
    BrkVal brk[32];
    void put(int lane, int step, const StepVal& s);
    void put(int step, const BrkVal& s) { brkAt |= 1u << (step & 31); brk[step & 31] = s; }
    bool any() const { return (at[0] | at[1] | at[2] | at[3]) != 0 || brkAt != 0 || (bars[0] | bars[1] | bars[2] | bars[3]) != 0; }
    void onto(lb_seq_t&) const;          // the pattern as it will be
};
bool writePlan(Core&, const Plan&);      // (on the audio thread: hand())

class Steps
{
public:
    enum Lane { Kick, Snare, Hat, Clap, Break, Lanes };
    explicit Steps(Ctx&);
    Ctx& c;
    lb_seq_t q {};                       // the pattern as the hand has it
    std::function<void()> changed;       // the pattern, the steps chosen, the lane in hand or the next steps' settings moved
    bool told(const XModel::Moved&);     // from the part's View
    static const char* name(int lane);
    static Role role(int lane);

    // ---- reading: `s` a place in sight (0..63), a lane shorter than the pattern starts again ----
    int len(int lane) const { return lane == Break ? 32 : juce::jlimit(1, 4, q.bars[lane]) * 16; }
    int in(int lane, int s) const { return s % len(lane); }
    StepVal drum(int lane, int s) const;
    BrkVal brk(int s) const;
    static bool on(const lb_seq_t& q, int lane, int at) { return (q.mask[lane][at >> 4 & 3] >> (at & 15) & 1) != 0; }
    bool on(int lane, int s) const { return on(q, lane, in(lane, s)); }
    int longest() const;                 // 16, 32 or 64: the pattern, the break's two bars with it

    // ---- chosen ----
    int hand = Kick;                     // the lane in hand
    uint64_t sel[Lanes] {};
    int cursor = -1;                     // the keyboard's step (-1: none)
    bool any() const { return (sel[0] | sel[1] | sel[2] | sel[3] | sel[4]) != 0; }
    bool drums() const { return (sel[0] | sel[1] | sel[2] | sel[3]) != 0; }
    void take(int lane);
    void frame(int lane0, int lane1, int s0, int s1);   // from one to the other, both in
    void none();
    juce::String what() const;           // "KICK, STEPS 61 TO 64"; "KICK LANE"
    struct Box { int l0 = 0, l1 = 0, s0 = 0, s1 = 0; };
    Box box() const;                     // around what is chosen

    // ---- the next ones ----
    StepVal pen;                         // what a step put is given (its `on` unused)
    BrkVal brkPen;                       // slice 1: a click takes the break's step out and puts it back

    // ---- acts ----
    bool put(int lane, int s, bool on);  // one step, on or off, by the queue (a click, a drag); false: it was so
    void write(const juce::String& name, const Plan&);
    void setDrums(const juce::String& name, const std::function<void(StepVal&, int lane)>&);   // every drum step chosen; an empty one comes on
    void setBreak(const juce::String& name, const std::function<void(BrkVal&)>&);              // every step of the break chosen
    void length(int bars);               // of the lane in hand; bars that were empty go on with what was there
    void rhythm(uint16_t bits, const juce::String& name);   // over the lane, or what is chosen of it
    void hits(int by);                   // one more or one less, spread evenly
    void rotate(int by);
    void clear();                        // what is chosen, else the lane
    void clearBar(int bar);
    void barToAll(int bar);
    void copy();
    void paste(int s = -1);              // at the frame, else at `s`, else at the lane's start
    bool canPaste() const;
    static juce::String copied();        // what COPY took ("4 STEPS OF KICK"), "" nothing
    void carry(int by, int toLane, bool copyIt);   // the steps chosen, moved
    void begin() { ++c.proc.handsOn; }   // a drag: one step of UNDO until end()
    void end() { --c.proc.handsOn; }
    std::vector<int> places(int lane) const;   // what an act of the lane goes over: its chosen steps, else all of them (the lane's own numbers)
private:
    void settle();
    void moved() { if (changed) changed(); }
    Plan plan() const { return {}; }
    double until = 0.0;
    std::shared_ptr<bool> alive = std::make_shared<bool>(true);
};
juce::String chance(int cond);           // "100%", "75%", "50%", "25%", "1:2", "2:2"
} // namespace win
