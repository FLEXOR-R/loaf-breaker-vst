// LOAF BREAKER VST: what the window has to say when it is long, or lasts (28 Dec 2026): whole, readable, on one bar across its foot, over both
// windows; 272 points under the name cut it. The exchange with the FM-1 always says itself here: how far it is, CANCEL while it can be, and how it
// ended, until it is read (a click) or long enough. Nothing there otherwise.
#pragma once
#include "Ui.h"
#include <functional>

struct MsgBar : juce::Component
{
    std::function<void()> onCancel;
    MsgBar()
    {
        setVisible(false);
        setAlwaysOnTop(true);
        setWantsKeyboardFocus(false);
        setMouseClickGrabsKeyboardFocus(false);
        setTitle("Message");
    }
    // pct: how far (-1: nothing to say of it); busy: it stays until the next word, with CANCEL
    void say(const juce::String& t, int pct, bool isBad, bool isBusy, double seconds)
    {
        text = t, percent = pct, bad = isBad, busy = isBusy;
        until = now() + seconds * 1000.0;
        setDescription(t);
        setVisible(t.isNotEmpty());
        repaint();
    }
    void tick() { if (isVisible() && ! busy && now() > until) setVisible(false); }
    // its place in a window w x h: a bar across the foot, its own size whatever the window's
    void place(int w, int h)
    {
        z = juce::jlimit(1.0f, 2.4f, juce::jmin((float) w / 1200.0f, (float) h / 750.0f));
        const int bh = juce::roundToInt(44.0f * z);
        setBounds(0, h - bh, w, bh);
    }
    void paint(juce::Graphics& g) override
    {
        const auto& k = ui::cur();
        auto r = getLocalBounds().toFloat();
        g.setColour(k.panel);
        g.fillRect(r);
        const auto c = bad ? k.hot : k.accent;
        if (percent >= 0) {
            g.setColour(c.withAlpha(0.22f));
            g.fillRect(r.withWidth(r.getWidth() * (float) juce::jlimit(0, 100, percent) / 100.0f));
        }
        g.setColour(c);
        g.fillRect(r.removeFromTop(juce::jmax(1.0f, 2.0f * z)));
        ui::button(g, door().toFloat(), busy ? "CANCEL" : "OK", false, over, 13.0f * z);
        auto a = getLocalBounds().withTrimmedLeft(juce::roundToInt(16.0f * z)).withRight(door().getX() - juce::roundToInt(12.0f * z)).withTrimmedTop(juce::roundToInt(2.0f * z));
        g.setColour(k.ink);
        g.setFont(ui::labelBold(16.0f * z));
        g.drawFittedText(percent >= 0 ? text + "   " + juce::String(percent) + "%" : text, a, juce::Justification::centredLeft, 2, 0.8f);
    }
    void mouseMove(const juce::MouseEvent& e) override { const bool o = door().contains(e.getPosition()); if (o != over) { over = o; repaint(); } }
    void mouseExit(const juce::MouseEvent&) override { if (over) { over = false; repaint(); } }
    void mouseUp(const juce::MouseEvent& e) override
    {
        if (! door().contains(e.getPosition())) return;
        if (! busy) setVisible(false);
        else if (onCancel) onCancel();
    }

private:
    static double now() { return juce::Time::getMillisecondCounterHiRes(); }
    juce::Rectangle<int> door() const
    {
        const int dw = juce::roundToInt(86.0f * z), dh = juce::roundToInt(28.0f * z);
        return { getWidth() - dw - juce::roundToInt(30.0f * z), (getHeight() - dh) / 2 + juce::roundToInt(z), dw, dh };   // (clear of the window's corner)
    }
    juce::String text;
    int percent = -1;
    bool bad = false, busy = false, over = false;
    double until = 0.0;
    float z = 1.0f;
};
