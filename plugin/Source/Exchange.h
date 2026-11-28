// LOAF BREAKER VST: managing the FM-1 and the VST (FLEXOR, 24 Nov 2026: "exporter ou importer des choses, patterns ou
// tracks ou kicks"; "écouter sur le PC les kicks de la machine que je vais remplacer ... importer des kicks de la
// machine, les nommer et les ranger ... une gestion totale de ma machine et de ma VST"). Redone 28 Nov 2026 (FLEXOR: "cette
// page est horrible a utiliser, je veux une refonte plus facile"; his pick B on
// https://claude.ai/artifact/Bu8yTj3qVDZzkBb9ot8o8Q, store refonte/choix): two decks as a file manager, the source on
// the left and the destination on the right, each the VST, the FM-1 (its backup read over USB, or a .bak) or the
// library (kicks on the PC, each a .lbkick file in Documents/LOAF BREAKER/Kicks and its folders); KICKS, PATTERNS,
// TRACKS; an item dragged onto a place on the right (or the ones selected, COPIER: at their own numbers) is a change,
// shown in red with what it replaces; nothing is written until APPLIQUER, which does all of it at once (the FM-1 written
// over USB, or the .bak saved). The rest of each side as it was (core/fm1sync.c).
#pragma once
#include <juce_gui_extra/juce_gui_extra.h>
#include "PluginProcessor.h"

class ExchangeView : public juce::Component
{
public:
    explicit ExchangeView(LoafBreakerProcessor& p);
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    enum { D_VST, D_FM1, D_LIB };
    LoafBreakerProcessor& proc;
    lb_list_t vst {}, fm1 {};
    bool haveFm1 = false, fm1FromFile = false;
    juce::MemoryBlock fm1Img;
    juce::String status = "Glisse un element de gauche sur une case de droite, ou selectionne-en puis COPIER. Rien n'est ecrit avant APPLIQUER.";
    int kind = 0;                        // 0 kicks, 1 patterns, 2 tracks
    int src = D_VST, dst = D_FM1;
    std::set<int> sel;                   // the source's items selected (the library: an index into lib)
    struct Change { int kind, src, from, dst, to; juce::File file; juce::String name, was; };
    std::vector<Change> cart;
    int dragFrom = -1;                   // the source item under the press
    bool dragging = false;
    juce::Point<float> mouse, pressAt;
    // the library
    struct Entry { juce::File file; bool folder; int depth; };
    std::vector<Entry> lib;
    juce::File libSel;                   // (the folder new kicks go into)
    int libTop[2] = { 0, 0 };            // (each deck's scroll)
    static juce::File libRoot();
    void scanLib();
    std::unique_ptr<juce::FileChooser> chooser;
    void refreshVst();
    void readFm1();
    void openBak();
    void writeFm1(std::function<void(bool)> done);
    void libMenu(const Entry& e);
    void newFolder();
    void apply();
    // the model
    int count(int deck) const;           // the items a deck shows for the kind
    juce::String itemName(int deck, int i) const;
    juce::String itemLabel(int i) const; // K3, P12, TRACK 2
    bool deckReady(int deck) const { return deck != D_FM1 || haveFm1; }
    bool libKinds() const { return kind == 0; }
    const Change* changeAt(int to) const;   // the change the right deck has at that place (or 0)
    void place(const std::vector<int>& from, int to);   // source items from, the first at to (the rest after it)
    void hear(int deck, int i);
    // the layout
    juce::Rectangle<float> deckRect(int side) const { return { side ? 770.0f : 10.0f, 64.0f, 640.0f, 556.0f }; }
    juce::Rectangle<float> deckTab(int side, int d) const;
    juce::Rectangle<float> itemRect(int side, int i) const;   // (the library: its row on screen, i the entry)
    juce::Rectangle<float> hearBtn(juce::Rectangle<float> r) const { return r.withWidth(26.0f).reduced(2.0f); }
    int itemAt(int side, juce::Point<float> p) const;   // -1 none
    int libRows() const { return 19; }
    juce::Rectangle<float> kindChip(int k) const { return { 180.0f + k * 104.0f, 14.0f, 98.0f, 30.0f }; }
    juce::Rectangle<float> topBtn(int i) const { return { i ? 1210.0f : 990.0f, 14.0f, i ? 200.0f : 210.0f, 30.0f }; }
    juce::Rectangle<float> copyBtn() const { return { 660.0f, 270.0f, 100.0f, 56.0f }; }
    juce::Rectangle<float> swapBtn() const { return { 660.0f, 340.0f, 100.0f, 40.0f }; }
    juce::Rectangle<float> libBtn(int side, int i) const;   // the library deck's NOUVEAU DOSSIER, OUVRIR LE DOSSIER
    juce::Rectangle<float> fm1Btn(int side, int i) const;   // an unread FM-1 deck's LIRE, .BAK
    juce::Rectangle<float> undoBtn() const { return { 1030.0f, 640.0f, 150.0f, 48.0f }; }
    juce::Rectangle<float> applyBtn() const { return { 1190.0f, 640.0f, 220.0f, 48.0f }; }
    void say(const juce::String& s) { status = s; repaint(); }
};
