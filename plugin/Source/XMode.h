// LOAF BREAKER VST: mode X (8 Dec 2026, FLEXOR: "dans la VST de base, tu vas rajouter un mode où je peux cliquer et
// avoir le design de la VSTX, mais toujours avec toutes les fonctions de la machine ... éditer mes kicks comme sur la
// VSTX, mais sans avoir les menus de la FM1"): VST-X's window (FLEXOR-R/LOAF-BREAKER-X: one page, the break and its
// slices' roles, the pattern with the break's lanes and the drums together, the black keys, KICK DRUMS MIX, the small
// buttons opening floating windows with their curves, the KICK editor), drawn over the firmware's core: every knob a
// setting of the firmware reached by its address (lbcore lb_x_*), the page the FM-1 shows never moved. Drawn at
// 1280 x 830 and scaled to the window.
#pragma once
#include <juce_gui_extra/juce_gui_extra.h>
#include <functional>

class LoafBreakerProcessor;
class LoafBreakerEditor;

// the whole window of mode X; onClassic: back to the FM-1's pages (the VST's own mode)
std::unique_ptr<juce::Component> makeXMain(LoafBreakerEditor& ed, std::function<void()> onClassic);
// its timer's work, from the editor's (30 a second): the values, the pictures
void xTick(juce::Component& x);
juce::StringArray xPanels(juce::Component& x, const juce::StringArray& open = {});   // its floating panels, those of `open` opened first
constexpr int XW = 1280, XH = 830;
