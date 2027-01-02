// LOAF BREAKER VST: the processor. The firmware core runs on the audio thread, at 44.1 kHz (resampled to the host's
// rate), its simulated clock a millisecond per 44.1 samples; the host's transport reaches it as a MIDI clock (start
// at the next bar, 24 ticks a beat, stop), the host's notes as MIDI (48..63 the slices, 36 / 38 / 39 / 42 the drums).
#pragma once
#include "Dsp.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include "Core.h"
#include "Fm1Link.h"
#include "Fm1Ctl.h"
#include "Fm1Desk.h"
#include "History.h"
#include "ChainMarks.h"
#include "Parts.h"
#include <array>
#include <map>
#include <cstring>
#include <type_traits>
#include "Ahead.h"

class HostSide;
class Library;
class Exporter;
class Fm1State;
class Fm1Ear;
class Fm1Live;
class OwnBreaks;

class LoafBreakerProcessor : public juce::AudioProcessor
{
public:
    LoafBreakerProcessor();
    ~LoafBreakerProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>& b, juce::MidiBuffer& m) override { block(b, m, false); }
    void processBlockBypassed(juce::AudioBuffer<float>& b, juce::MidiBuffer& m) override { block(b, m, true); }   // (silent, and still in time: it plays on unheard)

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "LOAF BREAKER"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "LOAF BREAKER"; }   // (never empty: Steinberg's validator, 28 Dec 2026)
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    // the editor's side: commands queued for the audio thread, the screen and LEDs read back
    enum Cmd : uint8_t { CmdButton, CmdKey, CmdTurn, CmdTempo, CmdStep, CmdSet, CmdBreak, CmdTrack, CmdKeyKnob, CmdBseq, CmdView };
    void send(Cmd c, int a, int b);
    void step(int op, int a, int b, int c, int d);   // a sequencer edit (lb_step)
    // the page as menus (lb_scan, lb_options, lb_set): every part of the tab shown, each setting's values
    static constexpr int MAX_PARTS = 32;
    struct PartsView { std::vector<lb_part_t> parts; juce::StringArray fx; int fxCur = -1; uint32_t serial = 0; };   // (fx: an effect's page, the effects PRESETS picks)
    bool partsIfNew(uint32_t& serial, PartsView& out);
    void setValue(int part, int knob, int steps);    // part p's knob k, `steps` values on (lb_set)
    int askOptions(int part, int knob, const char* partName, const char* knobName);   // an id, the answer later
    bool takeOptions(int id, lb_opts_t& out);        // the answer (false: not yet, or the page had changed)
    bool screenIfNew(uint32_t& serial, uint16_t* dst);   // the 240 x 240 screen (RGB565), when it changed
    void ledsCopy(uint8_t* dst, size_t n);
    juce::String status() const;
    bool dawTempo() const { return hostBpm.load() > 0.0f; }   // (the tempo is the DAW's)
    juce::String coreError() const { return error; }   // why the engine isn't there; "": it is (29 Dec 2026)
    // the new interface's data, copied on the audio thread (never waiting for it)
    static constexpr int WAVE_COLS = 1408;
    struct WaveView { std::vector<float> cols; std::vector<float> slices; std::vector<float> mm; uint32_t serial = 0; };
    // the sound's picture (FLEXOR: "dans le menu kick un vrai visuel sur le kick, une vraie waveform"): the kick (0) or a
    // drum (1..3) as the FM-1 draws it (lb_pic), n columns over ms, worked out on its own thread when the sound changes
    struct PicView { std::vector<float> cols; int what = -1, ms = 0, n = 0; uint32_t serial = 0;
                     // the kick's DISTO wavetable as the FM-1 draws it (lb_wt): the curve, the curve at the hit (SCAN), its table and place
                     std::vector<float> wy, wya; juce::String wtable, wplace; bool won = false; };
    void picWant(int what, int ms, int n) { picWhat = what; picMs = ms; picN = n; }   // (what -1: none wanted)
    bool picIfNew(uint32_t& serial, PicView& out);
    void hear(int d) { send(CmdKey, -1 - d, 0); }   // a sound heard alone: 0 the kick, 1..3 SN HH CP
    bool modelIfNew(uint32_t& serial, lb_model_t& out, bool still = false);
    bool waveIfNew(uint32_t& serial, WaveView& out);
    bool seqIfNew(uint32_t& serial, lb_seq_t& out, bool still = false);   // the pattern in RAM (lb_seq)
    bool bseqIfNew(uint32_t& serial, lb_bseq_t& out, bool still = false);   // (4 Dec 2026) HOME › BRK SEQ (lb_bseq), while shown
    void bseqEdit(int op, int a, int b);         // an edit through BRK SEQ's own code (lb_bseq_edit)
    std::atomic<bool> bseqWanted { false };
    // the window: open or not (the editor's own count); nothing is worked out for it while it is shut
    // the one window (29 Dec 2026): what it had in hand when it was shut, for when it is opened again. The message thread's; no part of the sound nor of a project
    struct Seen { int kind = -1, n = 0, sub = 0; juce::String group; } seen;
    void windowOpen(bool on) { windows += on ? 1 : -1; if (worker) worker->notify(); }
    int windowsOpen() const { return windows.load(); }
    // UNDO, REDO, A | B (28 Dec 2026, FLEXOR: "undo / redo global, A/B"): everything a SAVE keeps, a hand's gesture a step, done while the
    // music goes on (Silent.cpp). Asked here, done a moment later by the worker; histIfNew says where it stands
    enum Hist { HistUndo = 1, HistRedo, HistAB, HistCopy };
    void history(Hist h);
    struct HistView { bool undo = false, redo = false; juce::String undoWhat, redoWhat; int ab = 0; bool abSame = true; juce::String said; uint32_t serial = 0; };
    bool histIfNew(uint32_t& serial, HistView& out);
    juce::StringArray histNames(bool undo, int most);   // (the message thread) the steps there are to take back, or to do again, the next one first
    std::atomic<int> handsOn { 0 };              // hands of the window that hold something (XModel's begin, end): their step isn't over before they let go
    void editName(const juce::String& s);        // what the hand is on, for the step's name (the window, as it turns something)
    void editStep(const juce::String& s);        // .. several settings in one hand (a mix pasted): the whole step is called so (28 Dec 2026)
    // a project opened from the window (a preset, a .lbpreset): put in place while it plays when it can be, a step for UNDO
    bool openProject(const juce::MemoryBlock& b, const juce::String& name);
    bool viewIfNew(uint32_t& serial, lb_view_t& out);   // (ABI 23) the page's own view (lb_view), 30 a second while shown
    void viewEdit(int kind, int op, int a, int b, int c);
    bool ownEdition() const { return own; }   // (FLEXOR's own core: the CUSTOM BLACK's EFFECTS 2, fourth row)
    std::atomic<int> viewWanted { 0 };   // the view's kind shown, 0 none
    bool patternsIfNew(uint32_t& serial, uint8_t* out /* 64 x 40 */);   // the 64 patterns' pictures
    void meters(float& l, float& r);     // the output's peaks since the last call
    void stemMeters(float* kdb);         // (28 Dec 2026) KICK, DRUMS, BREAK: each one's peak since the last call, as it goes into the effects
    void scope(float* out, int n);       // the last n output samples (mono)
    // the Master's waveform (FLEXOR: "une waveform intégrée dans la partie supérieure droite ... la waveform du Master ...
    // l'agrandir ou la faire flotter"): a column every ~2.7 ms of the output (its min, max and three bands' energy),
    // the newest last; n columns at most MW_N
    struct MwCol { float mn = 0, mx = 0, lo = 0, mi = 0, hi = 0; float who[3] = {}; };   // (who, 28 Dec 2026: KICK, DRUMS, BREAK, each one's peak then, as it goes into the effects)
    static constexpr int MW_N = 8192;
    int masterCols(MwCol* out, int n) const;
    int masterAt() const { return mwAt.load(); }   // how many there have been
    double masterColsPerSec() const { return hostRate / (double) mwLen; }
    int keyIndex(bool black, int i) const { return black ? blackKey[i % 11] : whiteKey[i % 16]; }
    void idlePump();                     // the editor's timer: the core run silently while no audio runs

    // ---- what the one window is told (28 Dec 2026): pieces, each with a number that moves only when what it says has changed (Silent.cpp; XModel.h
    // hands them to the panels). `want`: which are shown, the others not worked out. What moves by itself as it plays is in one small piece, the
    // beat; in the others (`still`, where a call has it) those places are blank, so they stand still while the music goes on. The windows of
    // before call without `still`: the places with them, and all told again after each edit, for they draw over what they were told
    enum Piece : uint32_t { PcModel = 1u, PcBeat = 1u << 1, PcSeq = 1u << 2, PcPats = 1u << 3, PcOwns = 1u << 4, PcChains = 1u << 5, PcDrop = 1u << 6,
                            PcKKeys = 1u << 7, PcLook = 1u << 8, PcFns = 1u << 9, PcEq = 1u << 10,      // (and << 1, << 2: PRE EQ, MID EQ, KICK EQ)
                            PcBseq = 1u << 13, PcView = 1u << 14,                                       // (<< kind - 1: lb_view's 1..7; << 7 EFFECTS 2's)
                            PcWave = 1u << 22, PcKey = 1u << 23, PcLevels = 1u << 24, PcHist = 1u << 25,
                            PcParts = 1u << 26,                                                         // (<< what: the kick's parts, SN HH CP)
                            PcShaper = 1u << 30, PcTwenty = 1u << 31 };
    std::atomic<uint32_t> want { 0 };
    // where the music is: -1 not playing, or not asked (a lane's place comes with its piece)
    struct Beat {
        int playing = 0, step = -1, bar16 = -1, slice = -1;   // the break's 16th, the bar's, the slice heard
        float pos = 0.0f, len = 0.0f;                         // the playhead and the break's length, in its samples
        int bar64 = -1, bstep = -1;                           // SEQ: the drums' step 0..63, the break's 0..31
        int bseq[5] = { -1, -1, -1, -1, -1 };                 // BRK SEQ's lanes
        int chainAt = -1, chain = -1, chainPos = -1, chainRound = 0;   // the chain's band, then the chain (0..7), its place, its rounds
        int motion = -1, chaos = -1, stepPage = -1, look = -1;
        float drop = 0.0f;                                    // the build of a drop, 0..1
        double at = 0.0;                                      // when it was so (Time::getMillisecondCounterHiRes)
    };
    bool beatIfNew(uint32_t& serial, Beat& out);
    bool chainsIfNew(uint32_t& serial, lb_chains_t& out);     // (its place: Beat)
    bool dropIfNew(uint32_t& serial, lb_drop_t& out);         // (its build: Beat)
    bool kkeysIfNew(uint32_t& serial, lb_kkeys_t& out);       // HOME > KICKS
    bool lookIfNew(uint32_t& serial, lb_look_t& out);         // the break as it will be heard
    bool ownsIfNew(uint32_t& serial, uint8_t* out /* 64 x 3 */);
    static constexpr int EQ_N = 240;
    struct EqCurve { float db[EQ_N] {}; int on = 0; };        // even in octaves, 20 Hz to 20 kHz
    bool eqIfNew(int what, uint32_t& serial, EqCurve& out);   // 0 PRE EQ, 1 MID EQ, 2 KICK EQ
    struct Fns { int n = 0; uint8_t on[96] {}; };
    bool fnsIfNew(uint32_t& serial, Fns& out);                // the black keys' functions heard now, by BKF_* number
    bool pageIfNew(int kind, uint32_t& serial, lb_view_t& out);   // several lb_view kinds at once: 1..7, 8 EFFECTS 2's (their places: Beat)
    struct Shaper { float y[81] {}, hit[81] {}, each[9][41] {}; char table[32] {}, place[32] {}; int on = 0; };   // DISTO's curve, its curve at the hit (SCAN), its table's nine
    // (29 Dec 2026) the twenty kicks' names and what each is (its number, 0 none). They were asked to the silent core by the window itself, twice after each
    // step of a hand: it stood still 15 to 35 ms, more with a DAW's large blocks
    struct Twenty { int there = 0; uint32_t crc[20] {}; char name[20][64] {}; };
    bool twentyIfNew(uint32_t& serial, Twenty& out);
    bool shaperIfNew(uint32_t& serial, Shaper& out);

    // pictures, as many as asked for (28 Dec 2026): the first ones first, one drawn at a time by the worker, drawn again when the sound is another
    struct PicAsk {
        enum Of : uint8_t { InHand, Drum, Memory, Block } of = InHand;   // the kick in hand as it is heard; i 1..3 SN HH CP; a kick's memory i 0..19; `block`
        int i = 0, ms = 400, n = 200;    // how long, in how many columns
        std::shared_ptr<const juce::MemoryBlock> block;   // (Block: a kick as lb_kick_read gives it: the browser's)
        uint8_t part = 0;                // (InHand) 0 the whole kick; one of its layers as it is heard alone, through the same drive: 1 HIT (its TOK with it), 2 PUNCH, 3 SUB, 4 GRIT;
                                         // (2 Jan 2027) from WORDED on: the kick as it would be with BASE (WORDED + i) or DIRT (WORDED + 32 + i) at the i-th of its list
        static constexpr int WORDED = 16;
        uint64_t key() const;
    };
    struct Pic {
        std::vector<float> c;            // five a column: the lowest, the highest sample, then the lows', mids' and highs' largest (under 200 Hz, over 2.5 kHz)
        int ms = 0, n = 0;
        float peak = 0.0f;               // the whole's largest sample
        int len = 0;                     // when it has died away (-46 dB under its peak), ms: `ms` if it hasn't
    };
    void picsWant(const std::vector<PicAsk>& a);
    bool picsIfNew(uint32_t& serial, std::map<uint64_t, std::shared_ptr<const Pic>>& out);   // those asked for that are drawn, by PicAsk::key

    // a new FM-1's values, whatever is in hand: read once from a core started for that alone, some seconds after a window opens, kept for all
    struct Starts {
        std::map<uint64_t, std::array<lb_xknob_t, 4>> v;   // (its kick 0..19, or 255) << 32 | the address, its four bytes
        static uint64_t key(int kick, lb_xaddr_t a) { return (uint64_t) ((a.kind & 0x7f) == 1 ? kick & 255 : 255) << 32 | (uint32_t) a.kind << 24 | (uint32_t) a.a << 16 | (uint32_t) a.b << 8 | a.c; }
    };
    std::shared_ptr<const Starts> starts();   // (null: not read yet)

    // the settings by address (8 Dec 2026, FLEXOR: "un mode où je peux cliquer et avoir le design de la VSTX, mais toujours avec toutes
    // les fonctions de la machine"): any setting whatever page the FM-1 shows, which is left as it is (lbcore lb_x_*). The window says which
    // addresses it shows (xWant); read in the silent core, turned in the core that plays, orders for one knob made one: relative ones add up, a
    // place asked for takes the place of what waited
    std::atomic<bool> xOn { false };
    static constexpr int XMAX = 400;
    void xWant(const std::vector<lb_xaddr_t>& ads, bool says = false);   // (says: why each isn't heard too, xSaysIfNew)
    bool xIfNew(uint32_t& serial, std::vector<lb_xknob_t>& out);   // 4 an address, in xWant's order
    bool xSaysIfNew(uint32_t& serial, std::vector<lb_xsay_t>& out);   // one an address, in xWant's order
    void xStep(lb_xaddr_t a, int knob, int steps, const juce::String& val = {});   // `steps` values on (lb_x_step); val: and it must say that there
    void xTurn(lb_xaddr_t a, int knob, int detents);   // detents (4: the effect, 5: on / off, 6: the sound's memory)
    void xPut(lb_xaddr_t a, int knob, float to, const juce::String& val = {});    // to that place of its gauge, 0..1 (lb_x_put); val: and it must say that there (a value of its list)
    void xPick(lb_xaddr_t a, int knob, const juce::String& val, int steps = 0);   // to that value of its list (lb_x_pick); not found there: so many values on
    int xAskList(lb_xaddr_t a, int knob);           // its values, later (xTakeList); -1: too many asked at once, again in a moment
    bool xTakeList(int id, lb_xlist_t& out);        // (n 0: no such setting)
    int xAskSay(lb_xaddr_t a, int knob);            // the sentence of the value it has, later (xTakeSay); -1 as above
    bool xTakeSay(int id, juce::String& out);
    int xAskEffects(lb_xaddr_t a);                  // those its slot goes through, as knob 4 turns them (xTakeList: the texts; at[0] the one in use)
    bool xParts(int what, std::vector<lb_xpart_t>& out);   // what 0 the kick's parts, 1..3 a drum's: false until read

    juce::AudioProcessorValueTreeState params;

    // ---- the parts beside the processor (28 Dec 2026, Parts.h) ----
    // f(core) in the silent core, just made the same as the one that plays (image: its saved objects too); any thread but the audio's; false: no core
    bool silent(bool image, const std::function<void(Core&)>& f);
    // a hand's edit in the core that plays, between two blocks, a step of UNDO called `step`; what f answered; any thread but the audio's. f runs on
    // the audio thread: short, nothing allocated, no lock
    bool hand(const juce::String& step, const std::function<bool(Core&)>& f);
    bool hearing() { const juce::SpinLock::ScopedLockType pl(previewLock); return previewN > 0 && previewAt < (double) previewN; }   // (one is being heard)
    void hearOver(std::vector<float>&& lr);      // a sound (44.1 kHz stereo) heard over the output, in place of the one heard before (none: silence)
    // the loop with a sound of the library in it, worked out ahead and heard in place of the loop that plays (Ahead.h, Hear.cpp); a job in the core that
    // plays for what it starts from
    AheadBox ahead;
    bool aheadSeed(AheadSeed& s);
    uint64_t madeOf() const { return (uint64_t) coreGen.load() << 32 | ahead.epoch.load(); }   // (moves with whatever a hand, the DAW or a project changed)
    bool corePlays() const { return playingNow.load() != 0; }
    std::unique_ptr<HostSide> hostSide;          // the DAW: its named settings, its transport
    std::unique_ptr<OwnBreaks> ownBreaks;        // breaks made from sound files
    std::unique_ptr<Library> library;            // kicks, patterns, drums, presets, breaks: kept, found, heard, loaded
    std::unique_ptr<Exporter> exporter;          // sound and notes dragged out
    ChainMarks chainMarks;                       // which places of the pattern chains a hand wrote
    std::unique_ptr<Fm1State> fm1State;          // where the FM-1 is, what differs from it
    std::unique_ptr<Fm1Ear> fm1Ear;              // AS ON THE FM-1: what would be sent, heard before it is
    std::unique_ptr<Fm1Live> fm1Live;            // LIVE: a knob of the kick turned here turns there
    // what the kick's knobs are really turned by, whoever turns them, while wanted: the audio thread notes it, the message thread reads it (gone: more than it holds)
    std::atomic<bool> turnsWanted { false };
    int turnsRead(lb_xrun_t* out, int max, bool& gone);
    void turnsClear() { lb_xrun_t r[64]; bool g; while (turnsRead(r, 64, g) > 0) {} }
    float tempoNow();                            // the one it plays at: the DAW's to the last digit, or its own

    // the FM-1 (FLEXOR: "envoyer ce que j'ai fait sur le VST sur la machine"): the state as an FM-1 backup image
    // (the breaks translated, core/fm1sync.c) and back; the USB link
    bool exportFm1(juce::MemoryBlock& image, juce::String& report, const juce::MemoryBlock* fm1 = nullptr);   // (fm1: the machine it goes to, just read)
    bool importFm1(const juce::MemoryBlock& image, juce::String& report, bool only = false);   // (only: what it would say, nothing taken)
    // the pick (FLEXOR: "exporter ou importer des choses, patterns ou tracks ou kicks"): some kicks, patterns, tracks
    bool listFm1(const juce::MemoryBlock* image, lb_list_t& out);   // nullptr: the VST's own
    bool fm1Diff(const juce::MemoryBlock& a, const juce::MemoryBlock& b, lb_diff_t& d);   // what is not the same in two backups (false: not told, d as it was)
    bool putFm1(const juce::MemoryBlock& fm1, const std::vector<lb_pick_t>& picks, juce::MemoryBlock& out, juce::String& report);
    bool takeFm1(const juce::MemoryBlock& fm1, const std::vector<lb_pick_t>& picks, juce::String& report);
    // the breaks (FLEXOR: "une playlist de break rangeable dans n'importe quel ordre ... next break et previous break ...
    // une liste déroulante digeste avec des sous-menus"): each its name (the core's order), its category and title
    // (breaks.index), the one playing; the project's playlist (names, in its order: saved with the project)
    struct BreakInfo { juce::String name, cat, title; };
    std::vector<BreakInfo> breaks();             // (a break's number is its place; one taken out: no name, no category, not to be shown)
    // (28 Dec 2026, OwnBreaks.cpp's) the breaks of `next` in both cores with the music going on, then f, before anything else can change them: those
    // there are, the same at the same numbers, and more after them. false: it can't be, nothing changed
    bool swapBreaks(const Core::Bank& next, const std::function<void()>& f);
    juce::CriticalSection& breaksLock() { return twinLock; }
    Core::Bank breaksBank() const { return bankNow; }   // (breaksLock held)
    void breaksChanged();                        // the library's list made again, the project to be saved
    int breakNow();
    void breakGo(int i);
    void breakComes(int i, bool own = false);   // (29 Dec 2026) a hand has asked for it, it lands at the loop's end: UNDO's (own: as the pattern in hand's own, the same step)
    void breakStep(int dir);                     // the playlist's next / previous (none: every break, in order)
    juce::StringArray playlist();
    void setPlaylist(const juce::StringArray& names);
    // the song (the arranger): the 8 tracks, read on the audio thread while wanted; one written whole; played
    std::atomic<bool> tracksWanted { false };
    bool tracksIfNew(uint32_t& serial, std::vector<lb_track_t>& out);
    void trackWrite(const lb_track_t& t);
    void trackPlay(int op, int t) { send(CmdTrack, op, t); }
    // the kicks as blobs (the library: FLEXOR, "importer des kicks de la machine, les nommer et les ranger")
    juce::MemoryBlock kickRead(const juce::MemoryBlock* fm1, int k);     // empty: none (fm1 nullptr: the VST's)
    void kickHear(const juce::MemoryBlock& blob);                        // rendered alone, played over the output
    juce::MemoryBlock patRead(const juce::MemoryBlock* fm1, int p);      // (the same for a pattern, lb_pat_read)
    bool mixFm1(juce::MemoryBlock& fm1, const juce::MemoryBlock& from, uint32_t pieces);   // (a bit each, LB_PIECE_*: as another save of the same FM-1 has them)
    bool putPatsFm1(juce::MemoryBlock& fm1, const std::vector<juce::MemoryBlock>& blobs, const std::vector<uint8_t>& to);
    bool putKicksFm1(juce::MemoryBlock& fm1, const std::vector<juce::MemoryBlock>& blobs, const std::vector<uint8_t>& to);
    bool putKicksVst(const std::vector<juce::MemoryBlock>& blobs, const std::vector<uint8_t>& to);
    Fm1Link link;
    Fm1Desk desk { *this };              // the exchange: the FM-1 as last read, the plan, everything sent and fetched (the menu's and the manager's)
    // the FM-1 as the controller (Fm1Ctl.h): on / off (kept in the user's settings), its state (0 off, 1 waiting for
    // the FM-1, 2 playing it), the keys (bit k: key k, 0..26) and buttons (bit B_*) it holds now, for the pads
    // a key's own settings (FLEXOR: "gérer les paramètres des touches du clavier en faisant un clic gauche dessus"): the key
    // looked at (black 0 a white key 0..15, 1 a black key 0..10, 11 the REC key; -1 none), its knobs read 30 a second
    void keyKnobsWant(int black, int i) { kkWant = black < 0 ? -1 : black * 32 + i; }
    bool keyKnobsIfNew(uint32_t& serial, lb_keyknobs_t& out);
    void keyKnobTurn(int black, int i, int k, int d);
    void setController(bool on);
    bool controller() const { return ctlWant.load(); }
    int dawState() const { return dawShown.load(); }   // (DAW mode: 0 off, 1 silent, 2 heard)
    // (3 Dec 2026) the automatable macros: each a firmware knob function (-1 none), saved with the project
    static constexpr int NMACRO = 8;
    std::atomic<int> macroFn[NMACRO];
    std::atomic<int> macroSt[NMACRO];    // 0 as it is, 1 its function's value to read, 2 read (macroRead) for the editor
    std::atomic<float> macroRead[NMACRO];
    float macroApplied[NMACRO] {};
    std::atomic<float>* macroParam[NMACRO] {};   // (the host's values, read without a string in the audio thread)
    juce::StringArray skNames;           // the functions' names (read once the core is up)
    void setMacro(int i, int fn);        // message thread: a function given, the macro set to its value
    void macroPoll();                    // message thread: a read value handed to the host
    int controllerState() const { return ctlState.load(); }
    uint32_t fm1Keys() const { return ctlKeys.load(); }
    uint32_t fm1Buttons() const { return ctlBtns.load(); }
    double bufferMs() const { return blockSize.load() * 1000.0 / juce::jmax(8000.0, hostRate.load()); }   // (the host's buffer, ms)
    int bufferSize() const { return blockSize.load(); }

private:
    friend class HostSide;               // (the settings the DAW automates: the hand's gesture, the silent core)
    bool boot();                         // the core loaded and booted (with the saved image, if any)
    void coreMs();                       // one core millisecond
    void produceCore(int n);             // n more 44.1 kHz frames into the core FIFO
    void sendMidi(uint32_t pkt);
    static constexpr int ROOM = 224;     // (of the core's 256, the clock's own kept)
    std::array<uint32_t, 8192> late;     // what waits for its next millisecond
    int lateN = 0, lateAt = 0, given = 0;
    void block(juce::AudioBuffer<float>&, juce::MidiBuffer&, bool bypassed);
    void hostClock(int numSamples, juce::MidiBuffer& out);   // the host's transport as MIDI clock messages (a project of 0.9.138 or before; else HostSide's)
    void startHere();                    // the core's next block of sound begun at this very sample, what was left of the last one fading out over it
    void drainCommands();

    Core core;
    juce::CriticalSection lock;
    bool own = false;
    std::vector<BreakInfo> brkList;      // the breaks there are (read once a core is up)
    void readBreaks(Core& c);
    Core::Bank bankNow, bankWas;         // what both cores read (twinLock); the one of before, while the silent core may still
    juce::CriticalSection brkLock;
    std::atomic<int> brkNow { -1 };
    juce::MidiBuffer events;             // (the block's, its room kept: nothing allocated in it)
    // ---- the silent core (28 Dec 2026, Silent.cpp) ----
    // The core that plays does nothing but play: a second copy of it, never heard, is made the same as it is (lbcore lb_twin_*: a plain copy
    // of its variables, tens of microseconds, taken by the audio thread between two of the core's milliseconds into a buffer made ready), and
    // every list, picture, kick to listen to, saved project and undone step is worked out there, by one worker thread or by who asks.
    struct Clone { std::vector<uint8_t> b; uint32_t gen = 0, cmds = 0, ext = 0, no = 0; uint64_t sound = 0; uint8_t tag = 0, hands = 0; double at = 0.0; };
    enum : uint8_t { TagBefore = 1, TagAfter = 2, TagHand = 4 };   // (TagHand: for the window alone, between two of its 30 a second)
    static constexpr int NCLONE = 5;
    Clone clones[NCLONE], askClone;      // (askClone: the one taken at once for who asks, freshTwin)
    juce::AbstractFifo freeQ { NCLONE + 1 }, readyQ { NCLONE + 1 };
    int freeI[NCLONE + 1] {}, readyI[NCLONE + 1] {};
    std::vector<uint8_t> soundBuf;       // the break's sound on its way: one at a time
    uint64_t soundBufId = 0, soundGiven = 0;   // (which core's, which sound: coreGen << 32 | lb_twin_serial)
    std::atomic<bool> soundFull { false }, soundAsk { false };   // (soundAsk: the silent core started again, it has none)
    std::atomic<uint32_t> coreGen { 0 }; // a core started again: what was taken from the one before is nothing any more
    std::atomic<int> twinState { 0 };    // 0 not tried yet, 1 there, 2 can't be, for now (all is done in the core that plays, as until 0.9.138)
    double twinAgain = 0.0;              // when it is tried again
    bool pushClone(uint8_t tag);         // under `lock`; false: none free
    // the hand's gesture (under `lock`): open at its first command, shut a moment after its last
    bool gestOpen = false;
    double gestLast = 0.0;
    uint32_t cmdsDone = 0, extDone = 0, heldOct = 0;
    uint32_t cmdsTold = 0;               // the last hand's word the window's copies hold, and when that copy was taken (coreMsDone)
    uint64_t toldMs = 0;
    uint32_t cloneNo = 0, cutNo = 0;     // (29 Dec 2026) which was taken first; the last one before UNDO put its state
    void gestCut();
    uint8_t gestHands = 0;               // 1 keys and PLAY, 2 anything else
    void gesture(uint8_t hands);
    void gestureTick();
    // a job done in the core that plays, between two blocks (or at once, under `lock`, when no audio runs): any thread but the audio's
    struct CoreJob { void (*fn)(Core&, void*); void* arg; std::atomic<bool> done { false }; };
    std::atomic<CoreJob*> jobAsk { nullptr };
    juce::CriticalSection jobLock;
    bool onCoreRaw(void (*fn)(Core&, void*), void* arg);
    template <class F> bool onCore(F& f) { return onCoreRaw([](Core& c, void* a) { (*static_cast<F*>(a))(c); }, &f); }
    void runJob();                       // under `lock`
    Core twin;
    juce::CriticalSection twinLock;      // whoever uses `twin` (never the audio thread)
    std::atomic<int> twinAsked { 0 };    // (somebody waits for it: the worker, drawing one picture after the other, lets go)
    uint64_t twinSound = 0, twinImage = 0;
    std::vector<uint8_t> imageBuf;
    bool twinReady();                    // twinLock held: the second core there (made the first time)
    bool twinPut(const Clone& c);
    bool freshTwin(bool image, bool* cut = nullptr);   // twinLock held: the silent core as the playing one is this instant (cut: the hand's gesture ended there; was there one)
    template <class F> bool onSilent(bool image, F f);   // f(core), in the silent one if it can be
    juce::MemoryBlock silentImage(Core& c);
    bool placeImage(const juce::MemoryBlock& image, int roles, bool keep, const juce::String& what, const juce::String& parFrom, const juce::String& parTo);
    void parseMacros();
    void startWorker();
    std::vector<ProjectPart*> projectParts();    // those with something of their own in a project
    struct Strange { uint32_t tag; juce::MemoryBlock b; };
    std::vector<Strange> strange;                // a project's pieces this version doesn't know, written again as they were
    juce::AbstractFifo turnFifo { 1024 };
    std::array<lb_xrun_t, 1024> turnBuf {};
    std::atomic<bool> turnsGone { false };
    bool turnsOn = false;                // (the audio thread's)
    void turnsOut();
    juce::CriticalSection strangeLock;
    void partsOut(juce::OutputStream& out);
    void partsIn(const std::vector<Strange>& pieces);
    // the worker: what the window shows, and the history
    struct Worker : juce::Thread {
        explicit Worker(LoafBreakerProcessor& p) : juce::Thread("LOAF BREAKER"), proc(p) {}
        LoafBreakerProcessor& proc;
        void run() override { proc.work(*this); }
    };
    std::unique_ptr<Worker> worker;
    std::atomic<int> windows { 0 };
    void work(Worker& t);
    bool popClone(int& i);               // (twinLock held)
    void freeClone(int i);
    void serveWindow(Core& c, uint32_t cmds, bool soundThere, double at);
    void serveNew(Core& c, uint32_t w, bool pats, double at);    // (its parts)
    void serveX(Core& c, uint32_t cmds);   // everything the window reads, from the core given (its own data's locks: moments)
    void servePictures(Core& c);
    struct Served;                       // (what it works in, made once)
    std::unique_ptr<Served> sv;
    juce::SpinLock dataLock;             // the window's data: worker to window
    History hist;
    juce::CriticalSection histLock;      // hist and what follows: the worker, the message thread (after twinLock when both)
    std::vector<uint8_t> stRaw, stPlain, stOut, stA, stB, stC, stD;
    bool histOpen = false, histLate = false, histMade = false;
    std::atomic<int> askedBreak { -1 };                       // (29 Dec 2026) a break taken by hand: it comes at the loop's end, after its gesture, and is a step of its own
    std::atomic<double> askedAt { 0.0 };
    std::atomic<bool> askedOwn { false };
    bool breakCame(uint32_t d) const;
    uint32_t histExt = 0;
    double histAt = 0.0;
    StateFull histBefore;
    juce::String histName;
    std::atomic<int> histAsk[4] {};      // UNDO, REDO, A | B, COPY: how many asked
    std::atomic<int> histWhole { 0 };    // (one that starts the core again: the message thread's)
    StateBlob abSide[2];
    int abNow = 0;
    juce::String parWant;                // (a project's parameters to put back: the message thread, macroPoll)
    HistView histView;
    void histClone(const Clone& c);      // (the silent core just made this one)
    void histClose(uint32_t ext, uint8_t hands);
    double histFrom = 0.0;               // (when the gesture began)
    void histEval(uint32_t ext);
    void histNow();                      // the silent core's state, in stRaw and stPlain
    void histKeep(StateFull& s, const StateFull* like);
    void histDo(int what);
    bool histDrain(const Clone* until = nullptr);   // the gestures' clones still waiting (until: those taken before that one); false: none
    void histDrop();                     // those taken before UNDO put its state: nothing any more
    void histSay(const juce::String& s);
    void histReset();
    juce::String histKinds(uint32_t d) const;
    juce::SpinLock nameLock;
    struct Named { char t[40]; double at; } names[8] {};   // (what the hand turned last, when)
    int nNames = 0;
    Named whole {};
    juce::String histCall(double from, uint32_t d);
    struct DirtyMark : juce::AsyncUpdater {
        explicit DirtyMark(LoafBreakerProcessor& p) : proc(p) {}
        LoafBreakerProcessor& proc;
        std::atomic<bool> changed { false };
        void mark() { changed = true; triggerAsyncUpdate(); }
        void handleAsyncUpdate() override
        {
            if (const int w = proc.histWhole.exchange(0)) proc.histDo(w);
            if (changed.exchange(false)) proc.updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));
        }
    } dirtyMark { *this };
    int rolesWant = 1;                   // the slices told as on the FM-1 (1, a new project) or as this plugin did until 0.9.138 (0, a project of then)
    juce::SpinLock picLock;
    std::vector<PicAsk> picAsks;
    std::map<uint64_t, std::shared_ptr<const Pic>> picGot;   // (by PicAsk::key; under picLock)
    uint32_t picsSerial = 0;
    bool drawPictures(Core& c, uint32_t cmds);   // true: another waits
    PicView picBuf;
    std::atomic<int> picWhat { -1 }, picMs { 400 }, picN { 1000 };
    std::atomic<bool> ready { false };
    juce::String error;
    juce::MemoryBlock pendingFlash;

    // the core's clock
    uint64_t coreFrames = 0, coreMsDone = 0;
    std::vector<float> tail = std::vector<float>(2 * 256, 0.0f), stail = std::vector<float>(3 * 256, 0.0f);   // (startHere)
    int tailN = 0, tailAt = 0;
    // (9 Dec 2026, FLEXOR: "quand je rec dans Ableton ... rien n'est dessiné dedans") what the player plays, out to the
    // DAW as notes (lbcore lb_perf_out): perfOut drains it into the block's MIDI; the host's own notes, fed to the core,
    // are not sent back (echo: their count a note, and when, in host samples)
    juce::MidiBuffer perfMidi;
    uint16_t echoN[128] {};
    int64_t echoT[128] {};
    bool echoDrop[128] {}, perfOn[128] {};   // (perfOn: the notes 48 and up on in the DAW, by the player)
    int64_t hostSamples = 0;
    void perfDrain(int from, int until, double ratio);
    void echoNote(int st, int note, int vel);
    // resampling: the core's output FIFO (interleaved) and one interpolator a channel
    std::vector<float> fifo;
    int fifoN = 0;
    juce::LagrangeInterpolator interp[2];   // (unused since 3 Dec 2026: the sinc below)
    SincResampler rs;                    // (3 Dec 2026) the core's 44.1 kHz to the host's rate, windowed sinc
    // (3 Dec 2026, FLEXOR: "met tout") the KICK, DRUMS and BREAK outputs (buses 1-3, the DAW's to turn on): the core's
    // stems (lbcore lb_audio_ex, 3 a frame, indexed as fifo), resampled as the main one (KICK + DRUMS, BREAK twice)
    std::vector<float> sfifo, schunk, stmp[3];
    SincResampler rsS[2];
    float volNow = -1.0f;                // the volume heard: another one is reached in 10 ms at most
    Loudness loud;                       // the master's LUFS and true peak, shown only
public:
    std::atomic<float> lufsM { -100.0f }, lufsS { -100.0f }, lufsI { -100.0f }, tpDb { -100.0f };
    std::atomic<bool> loudResetWanted { false };
private:
    std::atomic<float> hostBpm { 0.0f };         // the DAW's tempo as the core has it (0: its own)
    std::atomic<double> hostRate { 44100.0 };   // (read by the message thread too)
    std::vector<float> tmpL, tmpR, chunk;

    // the host's transport
    bool hostWasPlaying = false, clockRunning = false;
    double startAtPpq = -1.0;
    int64_t nextTick = 0;

    // editor <-> audio
    juce::AbstractFifo cmdFifo { 512 };
    struct CmdItem { uint8_t cmd; int8_t a; int16_t b; int8_t c = 0, d = 0, e = 0; };
    CmdItem cmdBuf[512];
    juce::SpinLock screenLock;
    uint16_t screenBuf[240 * 240] {};
    std::atomic<double> screenAsked { -1.0e9 };   // (when the window last asked for it)
    uint32_t screenSerial = 0, coreScreenWrites = 0xFFFFFFFFu;
    uint8_t ledBuf[64] {};
    std::atomic<int> playingNow { 0 };
    std::atomic<int> nBreaks { 0 };
    // a piece as it was last told, its number moved only when a byte of it changed (or `again`: after an edit); under dataLock
    template <class T> struct Told {
        T v {};
        uint32_t n = 0;
        bool put(const T& x, bool again = false)
        {
            static_assert(std::is_trivially_copyable_v<T>);
            if (n != 0 && ! again && std::memcmp(&v, &x, sizeof v) == 0) return false;
            std::memcpy(static_cast<void*>(&v), &x, sizeof v);
            if (++n == 0) n = 1;         // (0: never told)
            return true;
        }
        bool get(uint32_t& serial, T& out) const
        {
            if (serial == n) return false;
            std::memcpy(static_cast<void*>(&out), &v, sizeof v);
            serial = n;
            return true;
        }
    };
    struct Bytes { uint8_t b[64 * 40]; };
    struct Owns { uint8_t b[64 * 3]; };
    struct Tracks { lb_track_t t[8]; };
    template <class T> bool toldGet(const Told<T>& t, uint32_t& serial, T& out)
    {
        const juce::SpinLock::ScopedLockType sl(dataLock);
        return t.get(serial, out);
    }
    Told<lb_model_t> tModel, tModelStill;
    Told<lb_seq_t> tSeq, tSeqStill;
    Told<lb_bseq_t> tBseq, tBseqStill;
    Told<lb_view_t> tView, tPage[8];
    Told<lb_keyknobs_t> tKey;
    Told<Bytes> tPats;
    Told<Tracks> tTracks;
    Told<Beat> tBeat;
    Told<lb_chains_t> tChains;
    Told<lb_drop_t> tDrop;
    Told<lb_kkeys_t> tKKeys;
    Told<lb_look_t> tLook;
    Told<Owns> tOwns;
    Told<EqCurve> tEq[3];
    Told<Fns> tFns;
    Told<Shaper> tShaper;
    Told<Twenty> tTwenty;
    WaveView waveBuf;
    juce::SpinLock trackLock;
    lb_track_t trackOut[8] {};
    uint8_t trackPending = 0;            // (one bit a track: several written in a row, each kept)
    // the menus' service (on the audio thread, never waiting: try-locks)
    lb_part_t partsBuf[MAX_PARTS] {};
    int nParts = 0;
    char fxNames[32][16] {};
    int nFx = 0, fxCur = 0;
    uint32_t partsSerial = 0;
    juce::SpinLock menuLock;
    struct OptAsk { int id = -1, part = 0, knob = 0; char pname[24] {}, kname[16] {}; };
    struct OptAnswer { int id = -1; bool ok = false; lb_opts_t o {}; };
    OptAsk asks[16];
    int nAsks = 0, nextAsk = 1;
    std::unique_ptr<OptAnswer[]> answers { new OptAnswer[16] };
    // the settings by address
    // an order for one knob: a place of its gauge or a value of its list first, then values, then detents
    struct XOp { lb_xaddr_t a; int8_t knob; uint8_t abs; float to; char val[20]; int32_t steps, dets; uint8_t turns = 0; char end[20] {}; };   // (abs 0 none, 1 `to`, 2 `val`; turns: the goes at `to`; end: what the steps come to)
    struct XOrders {
        std::array<XOp, XMAX> o {};
        int n = 0;
        bool add(const XOp& x);          // merged with the one waiting for the same knob, else after the last; false: no room (400 knobs wait)
        void drop(int k);                // the first k done
    };
    void xOrder(const XOp& x);
    void drainX();                       // (in the core that plays: a few microseconds of them a block)
    juce::SpinLock xLock;
    XOrders xWait, xRun;                 // xWait: from the window, under xLock; xRun: the audio thread's (under `lock`)
    lb_xaddr_t xAds[XMAX] {};
    int xN = 0;
    bool xSayOn = false, xNew = true, xSayNew = true;   // (other addresses asked: their values not read yet)
    lb_xknob_t xVals[XMAX * 4] {};
    lb_xsay_t xSays[XMAX] {};
    uint32_t xSerial = 0, xSaySerial = 0;
    static constexpr int XASKS = 16;
    enum : uint8_t { AskList, AskSay, AskEffects };
    struct XAsk { int id; lb_xaddr_t a; int knob; uint8_t what; };
    struct XAnswer { int id = -1; bool ok = false; lb_xlist_t l {}; char say[96] {}; };
    XAsk xAsks[XASKS] {};
    int xNasks = 0, xNextAsk = 1;
    int xAsk(lb_xaddr_t a, int knob, uint8_t what);
    std::unique_ptr<XAnswer[]> xAnswers { new XAnswer[XASKS] };
    lb_xpart_t xPartBuf[4][64] {};
    int xPartN[4] { -1, -1, -1, -1 };
    std::atomic<int> xPartsAsk { 0 };
    void readStarts();
    // a kick heard (kickHear): its 44.1 kHz frames, played over the output
    juce::SpinLock previewLock;
    std::vector<float> preview;
    size_t previewN = 0;                 // (its frames, 0 none)
    double previewAt = 0.0;
    std::atomic<float> peakL { 0.0f }, peakR { 0.0f }, peakStem[3] {};
    float previewWas[2] {}, previewEase[2] {};   // (its last value; one cut short dies away in a few ms: no click)
    void heardOver(float* l, float* r, int n, float gain);
    uint32_t aheadRt = 0, tickN = 0;     // (the transport's starts and stops, an UNDO; its clock's ticks)
    float aheadBpm = 0.0f;
    uint32_t aheadEpoch() const { return cmdsDone + extDone + aheadRt; }
    void aheadWatch();                   // each block, its commands in: what was worked out ahead may not be so any more
    std::vector<float> scopeRing = std::vector<float>(4096, 0.0f);
    std::atomic<int> scopeAt { 0 };
    std::vector<MwCol> mw = std::vector<MwCol>(MW_N);
    std::atomic<int> mwAt { 0 };
    int mwLen = 128, mwN = 0;
    MwCol mwAcc;
    float mwLp1 = 0.0f, mwLp2 = 0.0f;
    void mwFeed(float x);
    std::array<std::array<float, 3>, 256> mwWho {};   // (the audio thread's: each stem's peak, a millisecond each, by the core's frames)
    double mwPos = 0.0, mwFrom = 0.0, mwStep = 1.0;   // (the core's frame the sample in hand came from, the column's first)
    int whiteKey[16] {}, blackKey[11] {};
    std::atomic<double> lastAudioMs { 0.0 };
    double idleFrom = 0.0;
    // the controller (the audio thread's, but the atomics)
    Fm1Ctl ctl;
    std::atomic<bool> ctlWant { false };
    // DAW mode (the "daw" parameter): the gate, open while a clip sends notes (dawOpen shown in the header)
    bool dawGate = false;
    int dawLines = 0;                    // (the bar lines since its last note)
    float bypGain = 1.0f;                // (bypassed: out and in over 5 ms)
    double dawLastPpq = 0.0;
    int64_t dawSince = 0;
    float dawGain = 1.0f;
    std::atomic<int> dawShown { 0 };     // 0 off, 1 on and silent, 2 on and heard
    std::atomic<int> kkWant { -1 };
    std::atomic<int> blockSize { 512 };
    std::atomic<int> ctlState { 0 };
    std::atomic<uint32_t> ctlKeys { 0 }, ctlBtns { 0 };
public:
    // (4 Dec 2026, FLEXOR: "le mode contrôleur ... me déplacer dans le VST avec le FM1 soit visuellement dénoté"): the
    // FM-1's last gesture, for the editor to show it: 1 a button (B_*), 2 a key (0..26), 3 an encoder (LB_SELECT..LB_K4)
    std::atomic<uint32_t> fm1EvN { 0 };
    std::atomic<int> fm1EvKind { 0 }, fm1EvIdx { 0 }, fm1EvD { 0 };
private:
    double ctlAnswer = 0.0, ctlKeepT = 0.0, ctlLedT = 0.0, ctlFullT = 0.0;
    uint8_t ctlSent[43] {};
    int ctlMlo = 0;
    bool ctlWas = false;
    void ctlServe();                     // the keepalive and the LEDs to the FM-1, its messages from its own port
    void ctlApply(uint32_t msg);         // one from the FM-1: status | d1 << 8 | d2 << 16 (channel 16)

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LoafBreakerProcessor)
};
