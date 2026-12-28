// LOAF BREAKER VST: the CLAP beside the VST3 (28 Dec 2026; built with -DLB_CLAP=ON alone): lbclap PATH.vst3 PATH.clap
// The same settings in both, their ids one by one (what a DAW's automation holds on to), and a project saved by one opened by the other, both ways.
// Each id is JUCE's hash of the setting's own name in both; a VST3's has its top bit off (Steinberg keeps those for hosts), a CLAP's has it. The VST3 has one more, JUCE's own
// Bypass, and writes it after the project (60 bytes the CLAP passes over): neither is the plugin's.
#include <juce_audio_processors/juce_audio_processors.h>
#include <clap/clap.h>
#include <map>

static int fails = 0, oks = 0;
static void ok(const juce::String& what, bool good) { if (good) ++oks; else { ++fails; std::cout << "FAIL: " << what << "\n"; } }

struct Written { juce::MemoryBlock b; clap_ostream s { this, [](const clap_ostream* o, const void* d, uint64_t n) -> int64_t { static_cast<Written*>(o->ctx)->b.append(d, (size_t) n); return (int64_t) n; } }; };
struct Read
{
    const juce::MemoryBlock& b; size_t at = 0;
    clap_istream s { this, [](const clap_istream* i, void* d, uint64_t n) -> int64_t
        { auto& r = *static_cast<Read*>(i->ctx); n = std::min<uint64_t>(n, r.b.getSize() - r.at); memcpy(d, static_cast<const char*>(r.b.getData()) + r.at, (size_t) n); r.at += (size_t) n; return (int64_t) n; } };
    explicit Read(const juce::MemoryBlock& m) : b(m) {}
};

// what the VST3 itself wrote, in the envelope JUCE's host puts around it
static juce::MemoryBlock inside(juce::AudioPluginInstance& p)
{
    juce::MemoryBlock whole, own;
    p.getStateInformation(whole);
    if (auto x = juce::AudioProcessor::getXmlFromBinary(whole.getData(), (int) whole.getSize()))
        if (auto* c = x->getChildByName("IComponent"))
            own.fromBase64Encoding(c->getAllSubText());
    return own;
}
static void giveInside(juce::AudioPluginInstance& p, const juce::MemoryBlock& own)
{
    juce::XmlElement x("VST3PluginState");
    x.createNewChildElement("IComponent")->addTextElement(own.toBase64Encoding());
    juce::MemoryBlock whole;
    juce::AudioProcessor::copyXmlToBinary(x, whole);
    p.setStateInformation(whole.getData(), (int) whole.getSize());
}

int main(int argc, char** argv)
{
    if (argc < 3) { std::cout << "lbclap PATH.vst3 PATH.clap\n"; return 2; }
    juce::ScopedJuceInitialiser_GUI gui;
    juce::VST3PluginFormat f;
    juce::OwnedArray<juce::PluginDescription> d;
    f.findAllTypesForFile(d, juce::File(argv[1]).getFullPathName());
    juce::String err;
    auto p = d.isEmpty() ? nullptr : f.createInstanceFromDescription(*d[0], 48000.0, 512, err);
    if (p == nullptr) { std::cout << "the VST3 doesn't open: " << err << "\n"; return 1; }
    p->prepareToPlay(48000.0, 512);
    juce::AudioBuffer<float> a(std::max(2, p->getTotalNumOutputChannels()), 512);
    juce::MidiBuffer m;
    auto run = [&](int n) { for (int i = 0; i < n; ++i) { a.clear(); p->processBlock(a, m); juce::MessageManager::getInstance()->runDispatchLoopUntil(5); } };
    run(20);

    juce::File path(argv[2]), bin = path;
   #if JUCE_MAC
    bin = path.getChildFile("Contents/MacOS").getChildFile(path.getFileNameWithoutExtension());
   #endif
    juce::DynamicLibrary lib;
    if (! lib.open(bin.getFullPathName())) { std::cout << "the CLAP doesn't open\n"; return 1; }
    auto* entry = static_cast<const clap_plugin_entry*>(static_cast<void*>(lib.getFunction("clap_entry")));
    if (entry == nullptr || ! entry->init(path.getFullPathName().toRawUTF8())) { std::cout << "no CLAP in it\n"; return 1; }
    auto* fac = static_cast<const clap_plugin_factory*>(entry->get_factory(CLAP_PLUGIN_FACTORY_ID));
    auto* desc = fac->get_plugin_descriptor(fac, 0);
    clap_host host { CLAP_VERSION, nullptr, "lbclap", "FLEXOR", "", "1", [](const clap_host*, const char*) -> const void* { return nullptr; }, [](const clap_host*) {}, [](const clap_host*) {}, [](const clap_host*) {} };
    auto* c = fac->create_plugin(fac, &host, desc->id);
    ok("one plugin, that opens", fac->get_plugin_count(fac) == 1 && c != nullptr && c->init(c));
    if (fails) return 1;
    ok("the same name and number", d[0]->name == desc->name && d[0]->version == desc->version);

    auto* params = static_cast<const clap_plugin_params*>(c->get_extension(c, CLAP_EXT_PARAMS));
    auto* state = static_cast<const clap_plugin_state*>(c->get_extension(c, CLAP_EXT_STATE));
    std::map<juce::uint32, juce::String> theirs;
    for (uint32_t i = 0; i < params->count(c); ++i) { clap_param_info n; if (params->get_info(c, i, &n)) { const auto id = (juce::uint32) n.id & 0x7fffffffu; ok(juce::String("two settings under one id: ") + n.name, theirs.count(id) == 0); theirs[id] = n.name; } }
    int same = 0, mine = 0;
    for (auto* q : p->getParameters())
        if (auto* h = dynamic_cast<juce::HostedAudioProcessorParameter*>(q))
            if (! h->getName(64).startsWith("MIDI CC ") && h->getName(64).isNotEmpty() && h->getParameterID() != "1652125811")   // ('byps', its Bypass; and the MIDI controllers JUCE's VST3 adds as settings: a CLAP is sent them as MIDI)
            {
                ++mine;
                auto t = theirs.find((juce::uint32) h->getParameterID().getLargeIntValue());
                if (t != theirs.end() && t->second == h->getName(128)) ++same;
                else ok("the setting \"" + h->getName(64) + "\", " + h->getParameterID(), false);
            }
    std::cout << "settings: the VST3's " << mine << ", the CLAP's " << theirs.size() << ", the same id and name: " << same << "\n";
    ok("none more, none less", same == mine && mine == (int) theirs.size() && mine > 11);

    // a project changed in the VST3, opened by the CLAP, saved again by it
    const auto first = inside(*p);
    for (auto* q : p->getParameters()) if (q->getName(64) == "Volume" || q->getName(64) == "MACRO 3") q->setValueNotifyingHost(0.31f);
    run(20);
    const auto a1 = inside(*p);
    ok("the VST3's project is another once changed", a1.getSize() > 0 && a1 != first);
    Read in(a1);
    ok("the CLAP opens it", state->load(c, &in.s));
    juce::MessageManager::getInstance()->runDispatchLoopUntil(200);
    Written out;
    ok("the CLAP saves", state->save(c, &out.s));
    std::cout << "a project: " << a1.getSize() << " bytes from the VST3, " << out.b.getSize() << " from the CLAP\n";
    auto begins = [](const juce::MemoryBlock& vst3, const juce::MemoryBlock& own) { return own.getSize() > 1000 && vst3.getSize() >= own.getSize() && vst3.getSize() < own.getSize() + 200
        && memcmp(vst3.getData(), own.getData(), own.getSize()) == 0; };
    size_t differ = 0;
    for (size_t i = 0; i < std::min(a1.getSize(), out.b.getSize()); ++i) differ += a1[i] != out.b[i];
    ok("what the CLAP saves is the VST3's, byte for byte (" + juce::String((int) differ) + " differ)", begins(a1, out.b));
    // and back: a new VST3's project is the first one until it is given the CLAP's
    giveInside(*p, first); run(20);
    ok("the VST3 is back at its first", ! begins(inside(*p), out.b));
    giveInside(*p, out.b); run(20);
    ok("the VST3 opens the CLAP's", begins(inside(*p), out.b));

    c->destroy(c);
    entry->deinit();
    p = nullptr;
    std::cout << "lbclap: " << oks << " ok, " << fails << " FAIL\n";
    return fails ? 1 : 0;
}
