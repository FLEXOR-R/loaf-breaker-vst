// LOAF BREAKER VST: the window, its own interface (FLEXOR, 24 Nov 2026: "une refonte complète ... changer complètement
// de style et de façon d'être contrôlée ... des contrôles contextuels qui affichent ce qu'ils modifient ... cliquer sur des
// catégories qui contiennent elles-mêmes des onglets ... afficher en permanence la waveform, avoir des visuels").
// Drawn at 1440 x 900 and scaled to the window. The firmware does the work: the page's model (lbcore.c lb_model) says
// what is where, the clicks and keys become its buttons, knobs and keys.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include <map>
#include "PluginProcessor.h"
#include "KeyMap.h"

class LoafBreakerEditor : public juce::AudioProcessorEditor, private juce::Timer, private juce::ChangeListener
{
public:
    explicit LoafBreakerEditor(LoafBreakerProcessor&);
    ~LoafBreakerEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress&) override;
    bool keyStateChanged(bool isKeyDown) override;

    // what every part reads and does
    LoafBreakerProcessor& proc;
    lb_model_t m {};
    // (4 Dec 2026, FLEXOR: the FM-1 as the controller "visuellement dénoté"): where a move landed glows a moment (0 the
    // domain's button, 1 the tab, 2 the part's card); where the FM-1's knobs are, always framed (the lane, the card, the row)
    double navAt[4] {};
    float navGlow(int i) const;
    LoafBreakerProcessor::WaveView wave;
    LoafBreakerProcessor::PicView pic;           // the kick's or a drum's picture (lb_pic)
    int picZoom = 0;                             // its view in ms (0: the tab's own)
    int keySel = -1;                             // the key whose settings are shown (black * 32 + i; -1 none)
    lb_keyknobs_t kk {};
    uint32_t kkSerial = 0;
    void selectKey(int black, int i);            // (again on the same key: closed)
    int waveStyleB = 0, waveStyleS = 0;          // the break's and the sounds' waveform looks (ui::WAVE_*; settings)
    int waveStyle(bool sound) const { const int st = sound ? waveStyleS : waveStyleB; return st == 5 ? 1 + juce::jlimit(0, 3, m.wstyle) : st; }   // (5: ui::WAVE_FM1, the FM-1 own)
    void setWaveStyle(bool sound, int st);
    bool padsOpen = false;                       // the pads open (big) or folded to a strip
    void togglePads();
    int heroKind() const;                        // what is drawn big: -1 nothing, 0 the kick, 1..3 a drum, 9 the break
    void tap(int button);                       // a button pressed and let go
    void hold(int button, bool down);
    std::set<int> putDown;                      // what it holds, a button (0 ..) or a key (1000 ..): let go with it, whenever it is shut (29 Dec 2026)
    void turn(int encoder, int detents);
    void key(bool black, int i, bool down);
    void goDomain(int d);
    void goSource(const juce::String& label);   // SOUNDS: KICK, DRUMS, BREAK
    void toast(const juce::String& t, double seconds = 6.0);   // (said under the name; too long for there: on the bar across the foot, MsgBar.h)
    juce::String toastText;
    double toastUntil = 0.0;
    int headerSaid = -1;
    bool showMachine = true;
    void menu();
    juce::Array<juce::File> presetList;   // (the presets the MENU listed, by its ids)
    juce::Array<juce::File> copyList;     // (the dated copies of the FM-1 it listed)
    void toggleMachine();
    void relayout();                             // (the page laid out again: a view shown or hidden)
    void machineSeparate(bool separate);         // the FM-1's screen in a window of its own
    void machineShow();
    bool machineSep = false;
    bool xMachine = false;                       // (mode X: the FM-1's screen asked for, F9)
    void skinned();                              // the skin changed: all drawn in it
    std::unique_ptr<struct MachineWindow> machineWin;
    // the Master's waveform (FLEXOR: "une waveform intégrée dans la partie supérieure droite ... la waveform du Master ...
    // l'agrandir ou la faire flotter pour la mettre sur n'importe quel écran et la superposer"): in the header always,
    // big over the page (masterBig), or in a window of its own, above every other (masterWin; settings masterFloat)
    bool masterBig = false, masterOnce = false;
    int waveStyleM = 0;
    std::unique_ptr<struct MasterWindow> masterWin;
    void masterFloat(bool on);
    void persoEditor();
    void openManager();
    void fm1Action(int r);                       // 201-204: the FM-1's backup sent, fetched, exported, imported
    void importWizard();                         // IMPORTER MA FM-1
    void breakMenu();                            // the breaks by category, the playlist
    void playlistEditor();
    void nav(int command);                       // KeyAction::Nav*
    void keysEditor();
    void screenMode(int mode);                   // 0 the window, 1 full screen, 2 borderless full screen
    int screen = 0;
    juce::Rectangle<int> windowBounds;
    int titleH = 0;
    bool nativeBar = false;                          // VST, library, FM-1 (Exchange.h)

    // the page as menus: its parts (lbcore lb_scan), each setting's values once looked at (lb_options), kept by
    // domain | source | tab | part | knob
    LoafBreakerProcessor::PartsView parts;
    struct Opts { juce::StringArray v; bool wrap = false, more = false; };
    std::map<juce::String, Opts> opts;
    std::map<int, juce::String> asked;           // an answer awaited: its key
    juce::String pageKey() const;                // domain | source | tab
    juce::String optKey(const lb_part_t& p, int knob) const;
    void wantOptions(int part, int knob);
    // the sequencer's
    lb_seq_t seq {};
    uint8_t pats[64 * 40] {};
    bool seqView() const;                        // PATTERN, its grid (not GROOVE)
    bool songView() const;                       // SONG › TRACKS: the arranger

    struct Root;
    std::unique_ptr<Root> root;
    // mode X (8 Dec 2026, FLEXOR: VST-X's design over the firmware's core, XMode.cpp): the window instead of root
    std::unique_ptr<juce::Component> xview;
    std::unique_ptr<struct MsgBar> msg;          // (over both)
    void setXMode(bool on);

    void pickDrum(int d) { pendingDrum = d; drumTries = 0; drumNext = 0.0; }   // 1..3 SN HH CP: their tabs
private:
    int pendingDrum = 0, drumTries = 0;
    double drumNext = 0.0;
    void timerCallback() override;
    void changeListenerCallback(juce::ChangeBroadcaster*) override;   // (the exchange with the FM-1 says where it is)
    uint32_t deskSeen = 0;
    juce::Component::SafePointer<juce::DialogWindow> manager;         // (one; it goes with this window: its plan stays the desk's)
    uint32_t modelSerial = 0, waveSerial = 0, picSerial = 0, partsSerial = 0, seqSerial = 0, patsSerial = 0, tracksSerial = 0;
    juce::String lastDom, layoutKey;
    int ctlShown = 0;                    // (the controller's state as last said)
    uint64_t ctlHeld = 0;
    std::unique_ptr<lb_opts_t> optBuf { new lb_opts_t() };
    std::set<int> heldKeys;
    juce::String pendingSource;
    int sourceTries = 0;
    double sourceNext = 0.0;            // (the next SEL + EDIT, ms)
    std::unique_ptr<juce::FileChooser> chooser;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LoafBreakerEditor)
};
