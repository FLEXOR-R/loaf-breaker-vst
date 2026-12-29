// lbwin about: what ABOUT says agrees with what the plugin tells a DAW, in words that can be shown
#include "../Source/About.h"
#include "Win.h"

static int go(const juce::StringArray&)
{
    using namespace wins;
    // one number everywhere (JucePlugin_VersionString: the bundles', a DAW's list), and a TEST told as one
    check(about::version().startsWith(JucePlugin_VersionString), "ABOUT's number is the plugin's: " + about::version() + " / " JucePlugin_VersionString);
    check(juce::String(JucePlugin_VersionString) != "0.1.0", "the number is a real one");
    same(about::name(), JucePlugin_Name, "ABOUT's name is the plugin's");
    check(about::version() == about::version().trim() && ! about::version().contains("  "), "the version is a line: " + about::version());
    check(about::whole().startsWith(about::name() + " " + about::version()) && about::report(juce::AudioProcessor::wrapperType_Standalone).startsWith(about::whole()), "a report begins with it");
    for (const auto& all : { about::links(), about::credits() })
        for (const auto& l : all) {
            check(l.text.trim().isNotEmpty(), "no empty line");
            check(l.link.isEmpty() || (l.link.startsWith("https://") && juce::URL(l.link).isWellFormed()), "a page: " + l.link);
            check(l.text.containsOnly(" ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789.,:-'"), "plain letters: " + l.text);
        }
    const auto f = about::licences();        // (in the packages; here only when the build put it beside)
    if (f != juce::File()) check(f.loadFileAsString().contains("Mozilla Public License Version 2.0"), "the licences are whole");
    return 0;
}
static wins::Test t { "about", go };
