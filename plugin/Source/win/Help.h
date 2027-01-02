// The line at the window's foot (28 Dec 2026): what is under the mouse, or has the keyboard: its name, what it does in one sentence, its value as it moves, what each
// button and key does. Never a bubble. Switched off, it still says what happened (the FM-1, an error, "UNDO: END").
#pragma once
#include "Look.h"

namespace win
{
juce::String keyWords(const juce::String& s);   // the keys' names as this computer's keyboard has them: CMD for CTRL on a Mac
struct Help
{
    juce::String name;                   // "TAIL, END"
    juce::String sentence;               // one line, whole
    juce::String value;                  // "620 HZ"
    juce::StringArray key;               // two by two: "SHIFT", "FINER"; "DOUBLE CLICK", "AS IT CAME"
    juce::String why;                    // it isn't heard now: "WRECK IS OFF" (said before the sentence, in full ink)
};
class HelpLine : public juce::Component
{
public:
    HelpLine();
    ~HelpLine() override;
    void over(juce::Component& who, const Help&);        // the mouse came on it, or the keyboard: until gone(), or another
    void gone(juce::Component& who);
    void value(juce::Component& who, const juce::String& v);   // its value moved (nothing if another is shown)
    bool shows(const juce::Component& who) const { return at == &who; }
    void say(const juce::String&, Tone = Tone::Said, int ms = 5000);   // in place of the sentence, that long; a new hand on something else shows its help again after a second
    void hush();                                         // the message, gone
    void on(bool);                                       // the help switched off: messages only (kept for the user)
    static bool isOn();
    void nameWidth(int w) { if (nw != w) { nw = w; repaint(); } }   // the names stand under the list, the sentences under the picture
    static int wantedHeight(bool tall) { return tall ? 26 : 24; }
    void letters(float em) { if (big != em) { big = em; repaint(); } }   // (2 Jan 2027, the clear window: larger ones; 0: as ever)
    const Help& now() const { return h; }                // (for tests)
    juce::String message() const { return msg; }
    void paint(juce::Graphics&) override;
private:
    struct Tick;
    Help h;
    juce::Component::SafePointer<juce::Component> at;
    juce::String msg;
    Tone tone = Tone::Said;
    double msgAt = 0.0;
    int nw = 252;
    float big = 0.0f;
    std::unique_ptr<Tick> tick;
};
} // namespace win
