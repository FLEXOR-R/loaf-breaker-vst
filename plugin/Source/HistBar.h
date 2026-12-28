// UNDO  REDO  A B  A > B: the history's buttons, the same in both windows (28 Dec 2026). A cell greyed: nothing to undo or do again there
#pragma once
#include "PluginProcessor.h"
#include "Ui.h"

struct HistBar : juce::Component
{
    using P = LoafBreakerProcessor;
    HistBar(P& p, bool roundCells, std::function<void(const juce::String&)> toast) : proc(p), rounded(roundCells), say(std::move(toast)) {}
    P& proc;
    bool rounded;
    std::function<void(const juce::String&)> say;
    P::HistView v;
    uint32_t serial = 0;
    bool first = true;
    int hover = -1;
    enum { Undo, Redo, A, B, Copy, N };
    juce::Rectangle<float> cell(int i) const
    {
        static const float X[N + 1] = { 0.0f, 0.26f, 0.52f, 0.64f, 0.76f, 1.0f };
        const float w = (float) getWidth();
        return { X[i] * w, 0.0f, (X[i + 1] - X[i]) * w - (i == A ? 1.0f : 4.0f), (float) getHeight() };
    }
    bool can(int i) const { return i == Undo ? v.undo : i == Redo ? v.redo : true; }
    juce::String text(int i) const { return i == Undo ? "UNDO" : i == Redo ? "REDO" : i == A ? "A" : i == B ? "B" : v.ab ? "B > A" : "A > B"; }
    void tick()                          // (the window's timer)
    {
        if (! proc.histIfNew(serial, v)) return;
        if (! first && v.said.isNotEmpty() && say) say(v.said);
        first = false;
        repaint();
    }
    void paint(juce::Graphics& g) override
    {
        const auto& sk = ui::cur();
        for (int i = 0; i < N; ++i) {
            const auto r = cell(i);
            const bool on = (i == A && v.ab == 0) || (i == B && v.ab == 1), over = hover == i && can(i);
            if (! can(i)) g.beginTransparencyLayer(0.4f);
            if (rounded) {
                g.setColour(on ? sk.hot : sk.panel2);
                g.fillRoundedRectangle(r, 5.0f);
                g.setColour(over ? sk.hot : sk.line);
                g.drawRoundedRectangle(r.reduced(0.5f), 5.0f, 1.0f);
                g.setColour(on ? sk.bg : sk.ink);
                ui::fitText(g, text(i), r.reduced(3.0f, 1.0f), ui::labelBold(13.0f));
            } else
                ui::button(g, r, text(i), on, over, 12.5f);
            if (! can(i)) g.endTransparencyLayer();
        }
    }
    int hit(juce::Point<float> p) const { for (int i = 0; i < N; ++i) if (cell(i).contains(p)) return i; return -1; }
    void mouseMove(const juce::MouseEvent& e) override { const int h = hit(e.position); if (h != hover) { hover = h; repaint(); } }
    void mouseExit(const juce::MouseEvent&) override { hover = -1; repaint(); }
    void mouseDown(const juce::MouseEvent& e) override
    {
        const int i = hit(e.position);
        if (i == Undo) proc.history(P::HistUndo);
        else if (i == Redo) proc.history(P::HistRedo);
        else if (i == Copy) proc.history(P::HistCopy);
        else if ((i == A && v.ab) || (i == B && ! v.ab)) proc.history(P::HistAB);
    }
};
