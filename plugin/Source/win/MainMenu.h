// MENU (29 Dec 2026): all that isn't touched while one makes music: projects, presets, the look, the zoom, the computer's keys, the DAW, the window of before; and the
// pages of text and of lists it opens at the sound's place (Main::page), each shut by its own CLOSE, by ESC, or by taking anything in hand.
#pragma once
#include "Main.h"
#include "Menu.h"

namespace win
{
struct MainMenu
{
    static void open(Main&);
    static MenuAsk items(Main&);
    static void about(Main&);
    static void news(Main&);
    static void keys(Main&);             // the computer's keys, each set by a click then a key
    static void daw(Main&);              // the macros, what a DAW automates, the outputs, clock and notes
    static void oldSaves(Main&);         // what an older save has and no new sound uses: SWING, KICK SWITCH, the generator
    static bool hasOld(XModel&);
    static std::vector<XModel::Ad> watched();   // (read all the time: whether a save has them)
    static juce::String report(Main&);   // what to send when something is wrong
};
} // namespace win
