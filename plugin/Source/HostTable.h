// LOAF BREAKER VST (28 Dec 2026): the settings a DAW automates, beside volume, sync, daw and the eight macros (PluginProcessor.cpp layout()).
//
// FIXED FOR EVER. A DAW's projects keep an automation by its id alone, and some by its place in the list: once this has been released, a line is never
// changed (its id, what it moves), never moved, never taken out. New ones go at the end, before the last bracket (lbparts host fails on anything else).
// A name may be mended, the FM-1's own word for it kept.
#pragma once
#include "../../core/lbcore.h"

namespace host
{
// how each is moved, all by the FM-1's own ways
enum Way : uint8_t
{
    Kick,        // the KICK in hand, 1 to 20 (the memory's detents)
    Pattern,     // the pattern, 1 to 64: in at the loop's end, as the FM-1's
    Break,       // the break, by its place in ALGORITHM's list: 256 places whatever the bank holds, so that none ever moves
    Drop,        // SEL + ENV: the drop asked; back to OFF by itself once it has landed
    Fill,        // CHAOS FILL's key, tapped: its move at the bar's end (CHAOS > FILL says which); back to OFF by itself
    Roll,        // the three ROLL keys, held: OFF, 1/8, 1/16, 1/32
    Held,        // a black key's function, held or latched as the player has it (f: its bit in lb_get 10)
    Split,       // HOME > SPLIT's K1
    BrkSeq,      // BRK SEQ's key
    Fn,          // a knob function of the firmware (f: SK_*, lb_sk_set)
    Put          // any other knob, by its address (lb_x_put)
};
struct Def
{
    const char* id;
    const char* name;
    Way how;
    int f;
    lb_xaddr_t a;        // where its value is read, as the FM-1 writes it
    int knob;
    float def;           // a new FM-1's
    float top = 1.0f;    // where the knob's own end is on its gauge: SCREAM and SCREECH stop at 60 %
};
static constexpr Def TABLE[] = {
    // the big moves
    { "kick", "KICK", Kick, 0, { 1, 68, 0, 0 }, 6, 3.0f / 19.0f },
    { "pattern", "PATTERN", Pattern, 0, {}, -1, 0.0f },
    { "break", "BREAK", Break, 0, {}, -1, 0.0f },
    { "drop", "DROP", Drop, 0, {}, -1, 0.0f },
    { "fill", "CHAOS FILL", Fill, 34, {}, -1, 0.0f },
    { "roll", "ROLL", Roll, 0, {}, -1, 0.0f },
    { "kicks_off", "KICKS OFF", Held, 12, {}, -1, 0.0f },
    { "kill_break", "KILL BREAK", Held, 20, {}, -1, 0.0f },
    // the mix
    { "mix_kick", "KICK LEVEL", Put, 0, { 3, 5, 0, 0 }, 1, 1.0f },
    { "mix_break", "BREAK LEVEL", Put, 0, { 3, 5, 0, 0 }, 0, 0.8f },
    { "mix_drums", "DRUMS LEVEL", Put, 0, { 3, 5, 0, 0 }, 2, 1.0f },
    { "mix_fx", "FX LEVEL", Put, 0, { 3, 5, 0, 0 }, 3, 1.0f },
    { "max_out", "MAX OUT", Put, 0, { 3, 5, 2, 0 }, 1, 0.75f },
    { "comp", "COMP", Fn, 2, { 3, 5, 2, 0 }, 0, 0.0f },
    { "duck", "DUCK", Fn, 0, { 3, 5, 3, 0 }, 0, 0.0f },
    { "duck_release", "DUCK RELEASE", Put, 0, { 3, 5, 3, 0 }, 1, 0.36f },
    { "filter_break", "BREAK FILTER", Fn, 28, { 3, 0, 0, 0 }, 1, 0.5f },
    { "filter_drums", "DRUMS FILTER", Fn, 18, { 3, 0, 0, 0 }, 2, 0.5f },
    { "cross", "CROSS", Put, 0, { 3, 5, 6, 0 }, 0, 0.0f },
    // the kick
    { "hit", "KICK HIT", Put, 0, { 1, 68, 0, 0 }, 0, 0.35f },
    { "punch", "KICK PUNCH", Put, 0, { 1, 69, 0, 0 }, 0, 0.7f },
    { "sub", "KICK SUB", Put, 0, { 1, 71, 0, 0 }, 0, 0.9f },
    { "grit", "KICK GRIT", Put, 0, { 1, 75, 0, 0 }, 0, 0.55f },
    { "sub_pitch", "KICK SUB PITCH", Put, 0, { 1, 71, 0, 0 }, 1, 0.4286f },
    { "sub_decay", "KICK SUB DECAY", Fn, 10, { 1, 71, 0, 0 }, 2, 0.6f },
    { "tune", "KICK TUNE", Fn, 9, { 1, 72, 0, 0 }, 3, 0.5f },
    { "pitch_drop", "KICK PITCH DROP", Fn, 15, { 1, 72, 0, 0 }, 0, 0.5f },
    { "hold", "KICK HOLD", Fn, 19, { 1, 73, 0, 0 }, 1, 0.5f },
    { "glide", "KICK GLIDE", Fn, 12, { 1, 106, 0, 0 }, 2, 0.0f },
    { "tail_drive", "KICK TAIL DRIVE", Put, 0, { 1, 76, 0, 0 }, 2, 0.0f },
    { "tail_filter", "KICK TAIL FILTER", Put, 0, { 1, 77, 0, 0 }, 1, 0.0f },
    { "drive", "KICK DRIVE", Fn, 5, { 1, 80, 0, 0 }, 0, 0.85f },
    { "drive_type", "KICK DRIVE TYPE", Fn, 6, { 1, 80, 0, 0 }, 1, 0.0f },
    { "disto", "KICK DISTO", Fn, 3, { 1, 80, 0, 0 }, 3, 0.0f },
    { "gain", "KICK GAIN", Fn, 4, { 1, 81, 0, 0 }, 0, 0.5f },
    { "screech", "KICK SCREECH", Fn, 7, { 1, 81, 0, 0 }, 3, 0.0f, 0.6f },
    { "scream", "KICK SCREAM", Fn, 1, { 1, 82, 0, 0 }, 0, 0.0f, 0.6f },
    { "tone", "KICK DARK / RAW", Fn, 34, { 1, 65, 0, 0 }, 2, 0.5f },
    { "rumble", "KICK RUMBLE", Fn, 16, { 1, 74, 0, 0 }, 0, 0.0f },
    { "rev_bass", "KICK REV BASS", Fn, 11, { 1, 74, 0, 0 }, 2, 0.0f },
    { "clean_sub", "KICK CLEAN SUB", Fn, 13, { 1, 109, 0, 0 }, 1, 0.0f },
    { "morph", "KICK MORPH", Fn, 14, { 1, 109, 0, 0 }, 2, 0.0f },
    { "pre_low", "KICK PRE EQ LOW", Fn, 22, { 1, 89, 0, 1 }, 0, 0.5f },
    { "pre_mid", "KICK PRE EQ MID", Fn, 23, { 1, 89, 0, 2 }, 0, 0.5f },
    { "pre_high", "KICK PRE EQ HIGH", Fn, 24, { 1, 89, 0, 3 }, 0, 0.5f },
    // the break
    { "break_pitch", "BREAK PITCH", Put, 0, { 4, 1, 0, 0 }, 3, 0.5f },
    { "gate", "BREAK GATE", Fn, 30, { 3, 0, 0, 0 }, 0, 1.0f },
    { "stretch", "BREAK STRETCH", Put, 0, { 3, 3, 1, 0 }, 0, 0.3333f },
    { "chaos", "CHAOS", Put, 0, { 3, 13, 1, 0 }, 0, 0.0f },
    { "split", "SPLIT", Split, 0, { 3, 12, 1, 0 }, 0, 0.0f },
    { "brk_seq", "BRK SEQ", BrkSeq, 0, {}, -1, 0.0f },
    { "break_kicks", "BREAK MIX KICK", Put, 0, { 3, 5, 5, 0 }, 0, 0.5f },
    { "break_snares", "BREAK MIX SNARE", Put, 0, { 3, 5, 5, 0 }, 1, 0.5f },
    { "break_hats", "BREAK MIX HAT", Put, 0, { 3, 5, 5, 0 }, 2, 0.5f },
    // the effects
    { "fx1", "FX 1 AMOUNT", Put, 0, { 3, 2, 0, 0 }, 3, 0.0f },
    { "fx2", "FX 2 AMOUNT", Put, 0, { 3, 2, 1, 0 }, 3, 0.0f },
    { "fx3", "FX 3 AMOUNT", Put, 0, { 3, 2, 2, 0 }, 3, 0.0f },
    { "fx4", "FX 4 AMOUNT", Put, 0, { 3, 2, 3, 0 }, 3, 0.0f },
    { "echo", "ECHO", Put, 0, { 3, 2, 6, 0 }, 0, 0.0f },
    { "reverb", "REVERB", Put, 0, { 3, 2, 6, 0 }, 2, 0.0f },
};
static constexpr int N = (int) (sizeof TABLE / sizeof TABLE[0]);
static_assert(N == 60, "a line more at the end is a new version's; never a line less (above)");
}
