#include "Core.h"
#include "Parts.h"
#include <mutex>
#if ! JUCE_WINDOWS
 #include <dlfcn.h>
#endif

static juce::String libName()
{
#if JUCE_WINDOWS
    return "lbcore.dll";
#elif JUCE_MAC
    return "liblbcore.dylib";
#else
    return "liblbcore.so";
#endif
}

// the library beside the plugin's binary (a VST3 bundle's Contents/<arch>/, the Standalone's folder), or one up
static juce::File findLibrary()
{
    auto here = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
    for (auto dir : { here, here.getParentDirectory(), here.getChildFile("Resources"),
                      here.getParentDirectory().getChildFile("Resources") })
        if (dir.getChildFile(libName()).existsAsFile())
            return dir.getChildFile(libName());
    return {};
}

Core::~Core() { unload(); }

const juce::MemoryBlock& Core::bankFile()
{
    static juce::MemoryBlock data;
    static std::once_flag once;
    std::call_once(once, [] {
        auto lib = findLibrary();
        for (auto dir : { lib.getParentDirectory(), lib.getParentDirectory().getParentDirectory().getChildFile("Resources") })
            if (dir.getChildFile("breaks.bank").existsAsFile()) {
                dir.getChildFile("breaks.bank").loadFileAsData(data);
                break;
            }
    });
    return data;
}

// the breaks' categories (core/build_bank.sh's breaks.index, beside the bank): NAME -> CATEGORY, TITLE
const std::map<juce::String, std::pair<juce::String, juce::String>>& Core::breakIndex()
{
    static std::map<juce::String, std::pair<juce::String, juce::String>> idx;
    static std::once_flag once;
    std::call_once(once, [] {
        auto lib = findLibrary();
        for (auto dir : { lib.getParentDirectory(), lib.getParentDirectory().getParentDirectory().getChildFile("Resources") })
            if (dir.getChildFile("breaks.index").existsAsFile()) {
                for (auto& l : juce::StringArray::fromLines(dir.getChildFile("breaks.index").loadFileAsString())) {
                    auto f = juce::StringArray::fromTokens(l, "\t", "");
                    if (f.size() >= 2) idx[f[0].trim()] = { f[1].trim(), f.size() > 2 ? f[2].trim() : juce::String() };
                }
                break;
            }
    });
    return idx;
}

void Core::give(Bank b)
{
    bank(static_cast<const uint8_t*>(b->getData()), (uint32_t) b->getSize());
    bankHeld = std::move(b);
}

bool Core::swapTo(Bank& b)
{
    if (! bankSwap(static_cast<const uint8_t*>(b->getData()), (uint32_t) b->getSize())) return false;
    std::swap(bankHeld, b);
    return true;
}

void Core::unload()
{
    lib.reset();
    bankHeld.reset();
    if (copy.existsAsFile())
        copy.deleteFile();
    copy = juce::File();
}

bool Core::load(juce::String& error)
{
    unload();
    auto src = findLibrary();
    if (! src.existsAsFile()) {
        error = "LOAF BREAKER: " + libName() + " not found beside the plugin";
        return false;
    }
    auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("LoafBreakerCores");
    dir.createDirectory();
    // (old copies a crash left: removed when nothing holds them)
    for (auto& f : dir.findChildFiles(juce::File::findFiles, false))
        if (f.getLastModificationTime() < juce::Time::getCurrentTime() - juce::RelativeTime::days(1))
            f.deleteFile();
    // (29 Dec 2026: on a machine with much to do, a copy just made was refused by the system three times in a thousand or so, why is not known: a window without
    // UNDO for ten seconds, or a plugin without its engine. Made again, a few times, before it is said)
    for (int go = 0; lib == nullptr; ++go) {
        copy = dir.getChildFile(juce::Uuid().toDashedString() + "-" + libName());   // (28 Dec 2026: a name of its own: the time and a count were the same in two
                                                                                 // programs started in one millisecond, one writing over the core the other had open)
        const bool made = copied(src, copy), refused = refuse.load() > 0 && refuse-- > 0;
        if (made && ! refused) {
            lib = std::make_unique<juce::DynamicLibrary>();
            if (lib->open(copy.getFullPathName())) break;
            lib.reset();
        }
        error = made ? "LOAF BREAKER: cannot load " + copy.getFullPathName() : "LOAF BREAKER: cannot copy " + src.getFullPathName();
       #if ! JUCE_WINDOWS
        if (const char* why = made && ! refused ? dlerror() : nullptr) error << ": " << why;
       #endif
        copy.deleteFile();
        copy = juce::File();
        if (go == 3) return false;
        juce::Thread::sleep(5 << go);
    }
    error = {};
#define LB_FN(field, name) field = reinterpret_cast<decltype(field)>(lib->getFunction(name)); \
    if (field == nullptr) { error = "LOAF BREAKER: " name " missing in the core"; unload(); return false; }
    LB_FN(abi, "lb_abi") LB_FN(init, "lb_init") LB_FN(ms, "lb_ms") LB_FN(audio, "lb_audio") LB_FN(audioEx, "lb_audio_ex")
    LB_FN(midiIn, "lb_midi_in") LB_FN(midiOut, "lb_midi_out") LB_FN(perfOut, "lb_perf_out") LB_FN(button, "lb_button") LB_FN(key, "lb_key")
    LB_FN(turn, "lb_turn") LB_FN(tempo, "lb_tempo") LB_FN(seq, "lb_seq") LB_FN(step, "lb_step") LB_FN(patterns, "lb_patterns") LB_FN(scan, "lb_scan") LB_FN(options, "lb_options") LB_FN(set, "lb_set") LB_FN(master, "lb_master") LB_FN(screen, "lb_screen") LB_FN(leds, "lb_leds") LB_FN(lights, "lb_lights") LB_FN(turnHw, "lb_turn_hw") LB_FN(ctlKeys, "lb_ctl_keys") LB_FN(keyKnobs, "lb_key_knobs") LB_FN(keyKnobTurn, "lb_key_knob_turn")
    LB_FN(playing, "lb_playing") LB_FN(flashSize, "lb_flash_size") LB_FN(flashGet, "lb_flash_get")
    LB_FN(flashSet, "lb_flash_set") LB_FN(save, "lb_save") LB_FN(sync, "lb_sync") LB_FN(hostTempo, "lb_host_tempo") LB_FN(skN, "lb_sk_n") LB_FN(skName, "lb_sk_name") LB_FN(skGet, "lb_sk_get") LB_FN(skSet, "lb_sk_set") LB_FN(bank, "lb_bank")
    LB_FN(breaks, "lb_breaks") LB_FN(fm1Export, "lb_fm1_export") LB_FN(fm1ExportFor, "lb_fm1_export_for") LB_FN(fm1Edition, "lb_fm1_edition") LB_FN(edition, "lb_edition")
    LB_FN(model, "lb_model") LB_FN(wave, "lb_wave") LB_FN(keyIndex, "lb_key_index") LB_FN(fm1Import, "lb_fm1_import") LB_FN(fm1List, "lb_fm1_list") LB_FN(fm1Owns, "lb_fm1_owns") LB_FN(fm1Diff, "lb_fm1_diff") LB_FN(fm1Put, "lb_fm1_put") LB_FN(fm1Take, "lb_fm1_take") LB_FN(breakName, "lb_break_name") LB_FN(get, "lb_get") LB_FN(breakGo, "lb_break_go") LB_FN(track, "lb_track") LB_FN(trackWrite, "lb_track_write") LB_FN(trackPlay, "lb_track_play") LB_FN(kickSize, "lb_kick_size") LB_FN(kickRead, "lb_kick_read") LB_FN(kickRender, "lb_kick_render") LB_FN(fm1PutKicks, "lb_fm1_put_kicks") LB_FN(vstPutKicks, "lb_vst_put_kicks")
    LB_FN(bseq, "lb_bseq") LB_FN(bseqEdit, "lb_bseq_edit") LB_FN(bseqNames, "lb_bseq_names") LB_FN(view, "lb_view") LB_FN(viewEdit, "lb_view_edit") LB_FN(picSig, "lb_pic_sig") LB_FN(pic, "lb_pic") LB_FN(eyes, "lb_eyes") LB_FN(wt, "lb_wt") LB_FN(waveMM, "lb_wave_mm") LB_FN(fxList, "lb_fx_list") LB_FN(drumHit, "lb_drum_hit")
    LB_FN(fm1Mix, "lb_fm1_mix")
    LB_FN(flashStore, "lb_flash_store") LB_FN(twinSize, "lb_twin_size") LB_FN(twinSerial, "lb_twin_serial") LB_FN(twinTake, "lb_twin_take") LB_FN(twinPut, "lb_twin_put")
    LB_FN(stateSize, "lb_state_size") LB_FN(stateGet, "lb_state_get") LB_FN(stateDiff, "lb_state_diff") LB_FN(stateAt, "lb_state_at") LB_FN(stateStep, "lb_state_step") LB_FN(stateWhole, "lb_state_whole")
    LB_FN(statePut, "lb_state_put") LB_FN(roles, "lb_roles") LB_FN(rolesNow, "lb_roles_now")
    LB_FN(xRead, "lb_x_read") LB_FN(xTurn, "lb_x_turn") LB_FN(xStep, "lb_x_step") LB_FN(xOptions, "lb_x_options") LB_FN(xParts, "lb_x_parts")
    LB_FN(xSay, "lb_x_say") LB_FN(xVsay, "lb_x_vsay") LB_FN(xList, "lb_x_list") LB_FN(xPut, "lb_x_put") LB_FN(xPick, "lb_x_pick") LB_FN(xFxList, "lb_x_fx_list") LB_FN(xCurve, "lb_x_curve") LB_FN(wtShapes, "lb_wt_shapes")
    LB_FN(look, "lb_look") LB_FN(lookKeep, "lb_look_keep") LB_FN(drop, "lb_drop") LB_FN(dropBank, "lb_drop_bank") LB_FN(fn, "lb_fn") LB_FN(fnOn, "lb_fn_on")
    LB_FN(patSize, "lb_pat_size") LB_FN(patRead, "lb_pat_read") LB_FN(patInfo, "lb_pat_info") LB_FN(patPut, "lb_pat_put") LB_FN(fm1PutPats, "lb_fm1_put_pats") LB_FN(patRender, "lb_pat_render")
    LB_FN(patOwns, "lb_pat_owns") LB_FN(patOwn, "lb_pat_own") LB_FN(chains, "lb_chains") LB_FN(chainDo, "lb_chain_do") LB_FN(kkeys, "lb_kkeys") LB_FN(kkeysDo, "lb_kkeys_do")
    LB_FN(drumSize, "lb_drum_size") LB_FN(drumRead, "lb_drum_read") LB_FN(drumPut, "lb_drum_put") LB_FN(drumRender, "lb_drum_render") LB_FN(drumName, "lb_drum_name") LB_FN(pieceCrc, "lb_piece_crc")
    LB_FN(kickPicOf, "lb_kick_pic_of") LB_FN(kickName, "lb_kick_name") LB_FN(kickPut, "lb_kick_put") LB_FN(kickMix, "lb_kick_mix") LB_FN(bankSwap, "lb_bank_swap")
    LB_FN(heard, "lb_heard") LB_FN(heardOut, "lb_heard_out") LB_FN(loop16, "lb_loop16") LB_FN(heardPlay, "lb_heard_play")
    LB_FN(xRuns, "lb_x_runs") LB_FN(stepAt, "lb_step_at") LB_FN(fm1Says, "lb_fm1_says") LB_FN(reset, "lb_reset")
#undef LB_FN
    if (abi() != LB_ABI) {
        error = "LOAF BREAKER: the core's version does not match the plugin's";
        unload();
        return false;
    }
    return true;
}
