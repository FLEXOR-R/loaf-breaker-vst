// LOAF BREAKER VST (28 Dec 2026): what ABOUT says, as data: the window lays it out. Texts made once and small: any thread but the audio's. A line whose link is
// empty has none; a text that is empty isn't shown at all. The numbers are the build's own (AboutBuild.h, made by CMakeLists.txt from -DLB_VERSION).
#pragma once
#include "AboutBuild.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include <vector>

namespace about
{
struct Line { juce::String text, link; };        // (link: a web page, juce::URL(link).launchInDefaultBrowser() on a click)

inline juce::String name()     { return LB_NAME; }                                                                          // LOAF BREAKER
inline juce::String version()  { return juce::String(LB_NUMBER " " LB_TEST).trim(); }                                       // 0.9.139 ; 0.9.139 TEST 175 ; 0.9.139 DEV: built by hand
inline juce::String build()    { return LB_BUILD; }                                                                         // the commit it was built from (1a2b3c4); empty: by hand
inline juce::String firmware() { return juce::String(LB_FIRMWARE).isEmpty() ? juce::String() : "The FM-1's firmware " LB_FIRMWARE " inside"; }

// the one line under the name, and the start of any message to FLEXOR
inline juce::String whole()
{
    auto s = name() + " " + version();
    if (build().isNotEmpty()) s << " (" << build() << ")";
    if (juce::String(LB_FIRMWARE).isNotEmpty()) s << ", firmware " LB_FIRMWARE;
    return s;
}

// what to paste in a bug report: which plugin, in which DAW, on which computer (copied to the clipboard by a click)
inline juce::String report(juce::AudioProcessor::WrapperType as)
{
    auto s = whole();
    s << ", " << juce::AudioProcessor::getWrapperTypeDescription(as);
    if (as != juce::AudioProcessor::wrapperType_Standalone) s << " in " << juce::PluginHostType().getHostDescription();
    s << ", " << juce::SystemStats::getOperatingSystemName() << ", " << juce::SystemStats::getCpuModel();
    return s;
}

inline std::vector<Line> links()
{
    // SUPPORT: free, with a page to support FLEXOR later ("Gratuit, avec un soutien libre"): its address isn't known yet. Empty, the line isn't there
    static const char* const support = "";
    std::vector<Line> l { { "MANUAL", "https://flexor-r.github.io/loaf-breaker/manual/" }, { "SITE", "https://flexor-r.github.io/loaf-breaker/" },
                          { "NEW VERSIONS", LB_SOURCE "/releases/latest" }, { "SOMETHING IS WRONG", LB_SOURCE "/issues" }, { "SOURCE CODE", LB_SOURCE } };
    if (*support != 0) l.push_back({ "SUPPORT FLEXOR", support });
    return l;
}

inline std::vector<Line> credits()
{
    return { { "LOAF BREAKER by FLEXOR. Free.", "https://flexor-r.github.io/loaf-breaker/" },
             { "After CHOPPAH, by Laurens Profittlich.", "https://github.com/profikid/fm1-break-choppah" },          // (the one place that names it, as the README's credits)
             { "On fm1-base, by Charles Vestal, and felucca-bsp, by Leo Kuroshita.", "https://github.com/charlesvestal/fm1-base" },
             { "The FM-1's firmware inside is under the Mozilla Public License 2.0. Its source is open.", "https://github.com/FLEXOR-R/loaf-breaker" },
             { "Made with JUCE.", "https://juce.com" },
             { "VST is a registered trademark of Steinberg Media Technologies GmbH.", {} },
             { "Letters: Barlow Condensed, by The Barlow Project Authors, SIL Open Font License 1.1.", "https://github.com/jpt/barlow" } };
}

// every licence in full (dist/THIRD-PARTY.txt), beside the breaks in each package: "ALL THE LICENCES", opened by File::startAsProcess(). No file (built by hand): not offered
inline juce::File licences()
{
    const auto here = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
    for (const auto& d : { here.getSiblingFile("Resources"), here })
        if (const auto f = d.getChildFile("THIRD-PARTY.txt"); f.existsAsFile()) return f;
    return {};
}
}
