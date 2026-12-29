#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <thread>
// The message thread of a check that has no window of its own: `run` is done on a thread beside it, its result is the program's.
#if JUCE_MAC
namespace juce { void initialiseNSApplication(); }
#endif
// fallen (28 Dec 2026: a check that fell as it ended said nothing of where): the thread's own calls, and out
static void fallen(void*)
{
    std::printf("FAIL: it fell, on the %s thread:\n%s\n", juce::MessageManager::existsAndIsCurrentThread() ? "message" : "check's or another", juce::SystemStats::getStackBacktrace().toRawUTF8());
    std::fflush(stdout);
    std::_Exit(4);
}
template <class F> static int besideTheLoop(F run)
{
    juce::SystemStats::setApplicationCrashHandler(fallen);
    juce::ScopedJuceInitialiser_GUI gui;
   #if JUCE_MAC
    juce::initialiseNSApplication();          // (28 Dec 2026: JUCE makes it for an application alone; without it the loop below ends at once, and whoever waits for it waits for ever)
    juce::Process::setDockIconVisible(true);   // (a program without a window of its own never has the keyboard: a list, a word to type shut at once)
    juce::Process::makeForegroundProcess();
   #endif
    juce::ScopedLowPowerModeDisabler awake;   // (a Mac puts a program without a window to sleep: a wait of 20 ms then lasts seconds)
    std::setvbuf(stdout, nullptr, _IOLBF, 1024);
    int out = 1;
    std::atomic<bool> over { false };
    std::thread t([&] { out = run(); over = true; juce::MessageManager::getInstance()->stopDispatchLoop(); });
    juce::MessageManager::getInstance()->runDispatchLoop();
    if (! over) { std::printf("FAIL: the message loop ended before the check did\n"); std::fflush(stdout); std::_Exit(3); }
    t.join();
    return out;
}
