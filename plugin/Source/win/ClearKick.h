// LOAF BREAKER VST, the clear window (2 Jan 2027): KICK. Its name, its wave large, twelve words for what it is made from, seven dials; everything else in a panel under the
// wave: all its settings part by part, BASE and DIRT seen, what the picture shows, the twenty kicks and the library.
#pragma once
#include "Carry.h"
#include "Clear.h"
#include "Sheets.h"
#include "Waves.h"
#include "../Library.h"

namespace win::clear
{
inline XModel::Ad K(int page, int band = 0) { return XModel::ad(1, page, 0, band); }

// a tile: a name, its picture; the one in hand framed. Heard alone by its small arrow
class Tile : public Touch, public Target
{
public:
    Tile(Ctx&, const Measure&, Role = Role::kick);
    const Measure& z;
    Role colour;
    juce::String number, name, under;    // (under: a soft sentence)
    bool in = false;                     // the one in hand
    float em = 0.0f;                     // (0: f3)
    std::function<void()> ear;           // (left out: no arrow)
    std::function<void(juce::Graphics&, juce::Rectangle<float>, bool in)> draw;   // its picture, drawn
    std::function<bool(const Cargo&)> wants;       // what can be let go on it
    std::function<juce::String(const Cargo&)> says;
    std::function<void(const Cargo&)> got;
    Thumb& wave();                       // .. or a sound's
    void show(bool inHand);
    void paint(juce::Graphics&) override;
    void resized() override;
    bool takes(const Cargo& k, juce::Point<int>) override { return wants && wants(k); }
    juce::String would(const Cargo& k, juce::Point<int>) override { return says ? says(k) : juce::String(); }
    void aimed(const Cargo* k, juce::Point<int>) override { if (const bool b = k != nullptr; b != lit) { lit = b; repaint(); } }
    void given(const Cargo& k, juce::Point<int>) override { lit = false; repaint(); if (got) got(k); }
protected:
    void click(const juce::MouseEvent&) override;
private:
    float size_() const { return em > 0.0f ? em : z.f3; }
    juce::Rectangle<int> body() const;
    std::unique_ptr<Thumb> pic;
    bool lit = false;
};

class KickScreen : public Screen
{
public:
    enum Open : uint8_t { Nothing, Made, Seen, Twenty, Settings };
    enum Part : uint8_t { HIT, PUNCH, DROP, SUB, TAIL, DRIVE, DISTO, EQ, FX, VOLUME, MORE, PARTS };
    explicit KickScreen(Window&);
    ~KickScreen() override;

    void open(Open, int part = -1, const juce::String& page = {});   // a panel; Nothing: shut
    Open opened() const { return now; }
    int part = SUB;                                  // the settings' part, as it was left
    KickView& picture() { return pic; }
    SheetHead& was() { return *head; }               // BEFORE, AFTER, what was changed last
    Sheet* panel() { return sheet.get(); }
    void spots();                                    // the picture's dots, those of what is open
    int shows = 0;                                   // the picture: 0 the sound, 1 its parts, 2 as it was, behind

    // ---- what its panels share ----
    int kick() const;                                // 0..19
    juce::String called(int k) const;                // its name
    LibSound sound(int k) const;                     // it, whole
    void listen(const LibSound&);                    // heard alone, once: nothing is taken
    void put(const LibSound&, int k);                // in that place of the twenty, said
    void dice(int by);
    MenuAsk acts(int k, juce::Component& over);      // the right click of a kick
    bool plays() const;                              // the loop runs and has a kick in it

    void shown() override;
    bool escape() override;
    bool key(const juce::KeyPress&) override;
    bool copy(bool paste) override;
    juce::Component* named(const juce::String&) override;
    void resized() override;
    void paint(juce::Graphics&) override {}
private:
    void told(const XModel::Moved&);
    void befores();
    std::unique_ptr<SheetHead> head;
    Board board;
    Big *prev, *next, *hear, *all, *cop, *pas, *die, *back, *before, *after, *more;
    Title* title;
    Words* base;
    Small *dirt, *raw;
    Round* dial[7];
    KickView pic;
    std::unique_ptr<Sheet> sheet;
    std::vector<std::unique_ptr<Sheet>> dead;    // (gone a moment later: the click that shuts it is its own)
    Open now = Nothing;
    juce::String titleIs;
    uint32_t ear = 0;
};
std::unique_ptr<Sheet> kickSettings(KickScreen&, const juce::String& page);   // ClearKickSet.cpp
} // namespace win::clear
