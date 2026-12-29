// What the hand carries (28 Dec 2026): a kick onto a place, a slice onto a step, a pattern into the chain, a loop out of the window as a file. It begins after 5
// pixels, a ghost of it under the hand; the place that would take it is lit and says so; ESC lets go; let go where nothing takes it, nothing happens.
#pragma once
#include "Look.h"

namespace win
{
struct Cargo
{
    enum Kind : uint8_t { Nothing, Kick, Drum, Kit, Break, Slice, Pattern, Link, Effect, Function, Drop, BrkSeq, Files } kind = Nothing;
    enum From : uint8_t { Here, Shelf, OnFm1 } from = Here;   // a place of this project; the library; the FM-1's own
    int index = -1, sub = 0;             // which place, which drum
    juce::String name, id;               // as it is called; the library's own key
    juce::Image picture;                 // for the ghost (null: its name alone); its size in real pixels, drawn `scale` times smaller
    float scale = 1.0f;
    Role role = Role::ink;
    std::shared_ptr<const juce::MemoryBlock> block;   // its bytes, when whoever gives it has them
    std::function<juce::StringArray()> files;         // made when the hand leaves the window with it (null: it stays inside)
};
struct Target                            // a component where something can be let go, beside being one
{
    virtual ~Target() = default;
    virtual bool takes(const Cargo&, juce::Point<int> at) = 0;   // here, now?
    virtual juce::String would(const Cargo&, juce::Point<int>) { return {}; }   // "REPLACES 3 TECHNO", at the foot
    virtual void aimed(const Cargo*, juce::Point<int>) = 0;      // over it (null: gone): the place lit
    virtual void given(const Cargo&, juce::Point<int>) = 0;
};
class Carry
{
public:
    static constexpr int FROM = 5;
    // from a component's mouseDrag and mouseUp. drag: true once something is carried (what: asked once, as it begins)
    static bool drag(Ctx&, juce::Component& source, const juce::MouseEvent&, const std::function<Cargo()>& what);
    static bool drop(const juce::MouseEvent&);   // true: something was carried, it isn't a click
    static void begun();                 // the button goes down again: whatever became of the last pull, this one is a new one
    static void letGo();                 // ESC
    static void gone(juce::Component& source);   // (from its destructor: 29 Dec 2026)
    static const Cargo* now();           // what is carried, or null (the targets that show where it could go)
    static std::function<bool(const juce::StringArray&, juce::Component&)> out;   // how files leave the window (JUCE's own; a test's)
};
} // namespace win
