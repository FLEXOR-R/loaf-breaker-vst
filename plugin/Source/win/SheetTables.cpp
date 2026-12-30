// The sheets' tables (28 Dec 2026): which setting stands in which column, and in which order it folds. Nothing is drawn here. A setting of the core that is on
// none of them is in leftOut(), with the reason; WinSheets.cpp walks everything the core has and fails when one is on neither.
#include "Sheets.h"

namespace win
{
namespace
{
using R = Role;
using Ad = XModel::Ad;
constexpr Ad K(int page, int band = 0) { return { 1, (uint8_t) page, 0, (uint8_t) band }; }   // the kick's
constexpr Ad D(int v, int page) { return { 2, (uint8_t) page, (uint8_t) v, 0 }; }             // a drum's: 1 SNARE, 2 HAT, 3 CLAP
constexpr Ad G(int a, int b = 0, int c = 0) { return { 3, (uint8_t) a, (uint8_t) b, (uint8_t) c }; }   // the machine's pages
constexpr Ad O(int a) { return { 4, (uint8_t) a, 0, 0 }; }                                    // those that are on no page
Set dial(Ad a, int k, const char* n = nullptr) { return { Set::Dial, a, k, n }; }
Set line(Ad a, int k, const char* n = nullptr) { return { Set::Line, a, k, n }; }
Set pick(Ad a, int k, const char* n = nullptr) { return { Set::Pick, a, k, n }; }
Set act(Ad a, int k, const char* n) { return { Set::Button, a, k, n }; }
Set door(Ad a, const char* n) { return { Set::Door, a, 0, n }; }

// ---- an effect's slot, and its three pages (four: COMP's bands) ----
Column slotCol(Ad s, const char* title, const char* group, float w = 1.0f)
{
    return { .title = title, .w = w, .group = group, .lines = { line(s, 0), line(s, 1), line(s, 2), line(s, 3) }, .pic = "FX", .slot = s };
}
Table slotTable(Ad s, const char* title)
{
    auto at = [&](int c) { auto q = s; q.c = (uint8_t) c; return q; };
    auto page = [&](const char* n, int c) { return Column { .title = n, .lines = { line(at(c), 0), line(at(c), 1), line(at(c), 2), line(at(c), 3) } }; };
    return { slotCol(s, title, "", 1.3f), page("MORE", 1), page("MOVES", 2), page("HIGH BAND", 3) };
}

// ---- the kick ----
Table kickSheet()
{
    return {
        { .title = "HIT", .role = R::hit, .group = "HIT", .head = dial(K(68), 0, "LEVEL"),
          .lines = { pick(K(64), 3, "KIND"), line(K(68), 1), line(K(68), 2), line(K(70), 0, "TOK"), line(K(68), 3), pick(K(79), 0, "ATTACK FROM|FROM"), pick(K(103), 1, "HIT FX|FX") } },
        { .title = "PUNCH", .role = R::punch, .group = "PUNCH", .head = dial(K(69), 0, "LEVEL"),
          .lines = { pick(K(64), 2, "KIND"), line(K(69), 1), line(K(69), 2), line(K(108), 1), line(K(69), 3), line(K(75), 0, "GRIT"), pick(K(104), 1, "PUNCH FX|FX") } },
        { .title = "PITCH DROP", .role = R::pitch, .group = "PITCH DROP", .head = dial(K(72), 0, "HOW FAR"),
          .lines = { line(K(72), 3), line(K(72), 1), pick(K(106), 1, "CURVE"), pick(K(72), 2, "NOTE"), line(K(73), 0), line(K(73), 1), line(K(106), 2) } },
        { .title = "SUB", .role = R::sub, .group = "SUB", .head = dial(K(71), 0, "LEVEL"),
          .lines = { pick(K(64), 1, "KIND"), line(K(71), 1), line(K(71), 3), line(K(74), 0), line(K(109), 1, "CLEAN SUB|CLEAN"), line(K(74), 1, "RUMBLE'S LENGTH|LENGTH"), pick(K(101), 1, "SUB FX|FX") } },
        { .title = "TAIL", .role = R::tail, .group = "TAIL", .head = dial(K(71), 2, "LENGTH"),
          .lines = { line(K(77), 0), pick(K(76), 0, "MODE"), line(K(77), 1), line(K(74), 2, "REV BASS|REV"), pick(K(77), 3, "MOVE"), pick(K(78), 0, "GATE"), line(K(78), 3) } },
        { .title = "DRIVE", .group = "DRIVE", .head = dial(K(80), 0, "HOW MUCH"),
          .lines = { line(K(80), 2, "SUB DRIVE|SUB"), line(K(82), 0, "SCREAM"), door(K(83), "HARM"), line(K(86), 0), pick(K(84), 0, "WRECK"), line(K(85), 0, "XSUB"), pick(K(86), 3, "CLIP") } },
        { .title = "DISTO", .group = "DRIVE", .head = dial(K(80), 3, "HOW MUCH"),
          .lines = { pick(K(80), 1, "SHAPE"), line(K(81), 0), line(K(81), 2), line(K(81), 1), line(K(81), 3), line(K(105), 1), pick(K(88), 0, "ENV") } },
        { .title = "EQ, FX", .group = "EQ", .lines = { door(K(89), "PRE EQ"), door(K(90), "MID EQ"), door(K(92), "KICK EQ"), pick(K(13), 4, "FX1"), pick(K(14), 4, "FX2"), line(K(109), 2), pick(K(109), 3, "TO") }, .pic = "EQ" },
        { .title = "VOLUME", .w = 1.14f, .group = "VOLUME", .head = dial(K(66), 3, "THIS KICK"),
          .lines = { pick(K(66), 1, "AUTO GAIN|AUTO"), line(K(66), 0), line(K(66), 2) } },
    };
}
Table hitTable()
{
    return {
        { .title = "HIT", .role = R::hit, .head = dial(K(68), 0), .lines = { pick(K(64), 3, "KIND"), line(K(68), 1), line(K(68), 2), line(K(68), 3) } },
        { .title = "TOK", .role = R::tok, .head = dial(K(70), 0), .lines = { pick(K(70), 1), line(K(70), 2), line(K(70), 3) } },
        { .title = "ATTACK FROM", .w = 1.15f, .head = pick(K(79), 0), .lines = { line(K(79), 1), line(K(79), 2), pick(K(79), 3) } },
        { .title = "HIT FX", .head = pick(K(103), 1), .lines = { line(K(103), 2), line(K(103), 3) } },
    };
}
Table punchTable()
{
    return {
        { .title = "PUNCH", .role = R::punch, .head = dial(K(69), 0), .lines = { pick(K(64), 2, "KIND"), line(K(69), 1), line(K(69), 2), line(K(108), 1), line(K(69), 3) } },
        { .title = "PUNCH FX", .head = pick(K(104), 1), .lines = { line(K(104), 2), line(K(104), 3) } },
        { .title = "GRIT", .role = R::grit, .head = dial(K(75), 0), .lines = { line(K(75), 1), line(K(75), 2), line(K(75), 3) } },
        { .title = "GRIT FX", .head = pick(K(102), 1), .lines = { line(K(102), 2), line(K(102), 3) } },
    };
}
Table pitchTable()
{
    return {
        { .title = "PITCH DROP", .role = R::pitch, .w = 1.2f, .head = dial(K(72), 0), .lines = { line(K(72), 1), pick(K(106), 1), line(K(106), 2) } },
        { .title = "NOTE", .role = R::pitch, .head = pick(K(72), 2), .lines = { line(K(72), 3) } },
        { .title = "SHAPE", .role = R::pitch, .head = dial(K(73), 0), .lines = { line(K(73), 1), line(K(73), 2) } },
    };
}
Table subTable()
{
    return {
        { .title = "SUB", .role = R::sub, .head = dial(K(71), 0), .lines = { pick(K(64), 1, "KIND"), line(K(71), 1), line(K(71), 3), line(K(71), 2) } },
        { .title = "RUMBLE", .role = R::sub, .head = dial(K(74), 0), .lines = { line(K(74), 1) } },
        { .title = "CLEAN SUB", .role = R::sub, .head = dial(K(109), 1), .lines = { line(K(80), 2), line(K(78), 3) } },
        { .title = "SUB FX", .head = pick(K(101), 1), .lines = { line(K(101), 2), line(K(101), 3) } },
    };
}
Table tailTable()
{
    return {
        { .title = "TAIL", .role = R::tail, .head = dial(K(71), 2), .lines = { pick(K(76), 0), line(K(76), 2), line(K(76), 1) } },
        { .title = "END", .role = R::tail, .head = dial(K(77), 0), .lines = { line(K(77), 1), line(K(77), 2), pick(K(77), 3) } },
        { .title = "GATE", .role = R::tail, .head = pick(K(78), 0), .lines = { line(K(78), 1), line(K(78), 2), line(K(78), 3) } },
        { .title = "REV BASS", .role = R::sub, .head = dial(K(74), 2), .lines = { line(K(74), 3), pick(K(107), 1) } },
    };
}
// (BKF_*, the firmware's numbers for its black keys: the six that switch a stage. WinSheets reads their names back)
enum { DST = 13, DRV = 15, XSB = 27, HRM = 38, SCR = 39, WRK = 42 };
Table dirtTable()                        // the stages, in the order the sound goes through them
{
    return {
        { .title = "DRIVE", .w = 1.08f, .head = dial(K(80), 0), .lines = { line(K(80), 2), line(K(76), 2, "TO THE TAIL|TAIL"), line(K(69), 3, "TO THE PUNCH|PUNCH") }, .fn = DRV },
        { .title = "ENV", .w = 0.92f, .head = dial(K(88), 0), .lines = { line(K(88), 1), line(K(88), 2), pick(K(88), 3, "ON") } },
        { .title = "DISTO", .w = 1.06f, .head = dial(K(80), 3), .lines = { line(K(81), 0), line(K(81), 1, "KEEP SUB|SUB"), line(K(81), 2), line(K(81), 3), line(K(105), 1), line(K(105), 2) }, .fn = DST },
        { .title = "TABLE", .w = 1.18f, .head = pick(K(80), 1), .lines = { line(K(87), 0, "PLACE"), pick(K(87), 3), line(K(87), 2) }, .pic = "WAVE" },
        { .title = "SCREAM", .w = 1.12f, .head = dial(K(82), 0), .lines = { line(K(111), 2), line(K(82), 1, "TO THE HIT|HIT"), line(K(111), 1), line(K(82), 2), line(K(82), 3), line(K(111), 3) }, .fn = SCR },
        { .title = "HARM", .w = 0.96f, .lines = { line(K(83), 0), line(K(83), 1), line(K(83), 2), line(K(83), 3) }, .pic = "HARM", .fn = HRM },
        { .title = "WRECK", .w = 1.0f, .head = dial(K(84), 0), .lines = { line(K(84), 1), line(K(84), 2), line(K(84), 3) }, .fn = WRK },
        { .title = "XSUB", .w = 0.98f, .head = dial(K(85), 1), .lines = { line(K(85), 0, "UNDER"), line(K(85), 2), line(K(85), 3) }, .fn = XSB },
        { .title = "LAST", .w = 1.0f, .head = dial(K(86), 0), .lines = { pick(K(86), 1), line(K(86), 2), pick(K(86), 3), line(K(110), 2), line(K(110), 3), pick(K(113), 1, "HQ 2X") } },   // (HQ 2X: FLEXOR's edition alone; elsewhere no line)
    };
}
Table eqTable()
{
    return {
        { .title = "PRE EQ", .group = "EQ/PRE EQ", .lines = { line(K(89, 1), 0, "LOW"), line(K(89, 2), 0, "MID"), line(K(89, 3), 0, "HIGH") }, .pic = "EQ PRE" },
        { .title = "MID EQ", .group = "EQ/MID EQ", .lines = { line(K(90, 1), 0, "1"), line(K(90, 2), 0, "2"), line(K(90, 3), 0, "3"), line(K(90, 4), 0, "4") }, .pic = "EQ MID" },
        { .title = "KICK EQ", .group = "EQ/KICK EQ", .lines = { line(K(92, 1), 0, "LOW"), line(K(92, 2), 0, "MID"), line(K(92, 3), 0, "HIGH"), line(K(92, 4), 0, "ALL") }, .pic = "EQ KICK" },
        slotCol(K(13), "FX1", "EQ/FX1"), slotCol(K(14), "FX2", "EQ/FX2"),
        { .title = "MORPH", .head = dial(K(109), 2), .lines = { pick(K(109), 3, "TO") } },
    };
}
Column band(Ad a, const char* n) { return { .title = n, .head = dial(a, 0), .lines = { line(a, 1), line(a, 2) } }; }
Table preTable() { return { band(K(89, 1), "PRE LOW"), band(K(89, 2), "PRE MID"), band(K(89, 3), "PRE HIGH") }; }
Table midTable()
{
    Table t { band(K(90, 1), "MID 1"), band(K(90, 2), "MID 2"), band(K(90, 3), "MID 3"), band(K(90, 4), "MID 4") };
    for (int i = 0; i < 4; ++i) t[(size_t) i].lines.push_back(pick(K(91), i, "TYPE"));
    return t;
}
Table keqTable() { return { band(K(92, 1), "KICK LOW"), band(K(92, 2), "KICK MID"), band(K(92, 3), "KICK HIGH"), { .title = "ALL OF IT", .head = dial(K(92, 4), 0) } }; }
Table volumeTable()
{
    return {
        { .title = "VOLUME", .head = dial(K(66), 3), .lines = { line(K(66), 0) } },
        { .title = "AUTO GAIN", .head = pick(K(66), 1), .lines = { line(K(66), 2) } },
        { .title = "START FROM", .head = pick(K(64), 0) },
    };
}

// ---- the drums ----
Column gateCol(int v, int p, R r) { return { .title = "GATE", .role = r, .head = dial(D(v, p), 0), .lines = { line(D(v, p), 1), line(D(v, p), 2), pick(D(v, p), 3) } }; }
Table snareSheet()
{
    constexpr int v = 1;
    constexpr R r = R::snare;
    return {
        { .title = "LEVEL", .role = r, .head = dial(D(v, 11), 3), .lines = { line(D(v, 11), 1), line(D(v, 11), 2) } },
        { .title = "TUNE", .role = r, .head = dial(D(v, 12), 0), .lines = { line(D(v, 12), 1), line(D(v, 12), 2) } },
        { .title = "LIFT", .role = r, .w = 1.15f, .head = dial(D(v, 2), 2), .lines = { line(D(v, 2), 0, "PITCH DROP|DROP"), line(D(v, 2), 1), line(D(v, 2), 3) } },
        { .title = "CRACK", .role = r, .head = dial(D(v, 4), 0), .lines = { line(D(v, 4), 1, "TONE"), line(D(v, 4), 2, "TIME"), line(D(v, 4), 3) } },
        { .title = "BODY", .role = r, .head = dial(D(v, 5), 2), .lines = { pick(D(v, 5), 0), line(D(v, 5), 1), line(D(v, 5), 3) } },
        { .title = "NOISE", .role = r, .head = dial(D(v, 6), 0), .lines = { line(D(v, 6), 1), line(D(v, 6), 2), line(D(v, 6), 3, "DECAY") } },
        { .title = "CLAP", .role = r, .head = dial(D(v, 7), 0), .lines = { line(D(v, 7), 1, "TUNE"), line(D(v, 7), 2), line(D(v, 7), 3, "DECAY"), line(D(v, 8), 2), line(D(v, 8), 0), line(D(v, 8), 1, "TONE"), pick(D(v, 8), 3) } },
        gateCol(v, 9, r),
        { .title = "MAKE ONE", .w = 1.05f, .lines = { pick(D(v, 10), 0, "LIKE"), act(D(v, 10), 1, "MAKE"), act(D(v, 10), 2, "MUTATE"), act(D(v, 10), 3, "CLAP IN") } },
    };
}
Table hatSheet()
{
    constexpr int v = 2;
    constexpr R r = R::hat;
    return {
        { .title = "LEVEL", .role = r, .head = dial(D(v, 11), 3), .lines = { line(D(v, 11), 1), line(D(v, 11), 2) } },
        { .title = "TUNE", .role = r, .head = dial(D(v, 12), 0), .lines = { line(D(v, 12), 1), line(D(v, 12), 2) } },
        { .title = "OPEN HAT", .role = r, .w = 1.05f, .head = dial(D(v, 2), 1), .lines = { line(D(v, 2), 0, "DECAY"), line(D(v, 2), 2), line(D(v, 2), 3) } },
        { .title = "METAL", .role = r, .head = dial(D(v, 4), 1), .lines = { pick(D(v, 4), 0), line(D(v, 4), 2), line(D(v, 4), 3) } },
        { .title = "LOW PASS", .role = r, .head = dial(D(v, 5), 2), .lines = { line(D(v, 5), 0), line(D(v, 5), 1), line(D(v, 5), 3) } },
        { .title = "CRACK", .role = r, .head = dial(D(v, 6), 0), .lines = { line(D(v, 6), 1, "TONE"), line(D(v, 6), 2, "TIME"), line(D(v, 6), 3) } },
        { .title = "SHIMMER", .role = r, .head = dial(D(v, 7), 0), .lines = { line(D(v, 7), 1), line(D(v, 7), 2), line(D(v, 7), 3, "TIME") } },
        gateCol(v, 8, r),
        { .title = "MAKE ONE", .w = 1.05f, .lines = { pick(D(v, 9), 0, "LIKE"), act(D(v, 9), 1, "MAKE"), act(D(v, 9), 2, "MUTATE"), act(D(v, 9), 3, "RESET") } },
    };
}
Table clapSheet()
{
    constexpr int v = 3;
    constexpr R r = R::clap;
    return {
        { .title = "LEVEL", .role = r, .head = dial(D(v, 11), 3), .lines = { line(D(v, 11), 1), line(D(v, 11), 2) } },
        { .title = "TUNE", .role = r, .head = dial(D(v, 12), 0), .lines = { line(D(v, 12), 1), line(D(v, 12), 2) } },
        { .title = "LIFT", .role = r, .head = dial(D(v, 2), 2), .lines = { line(D(v, 2), 3) } },
        { .title = "BURSTS", .role = r, .head = dial(D(v, 4), 0), .lines = { pick(D(v, 4), 1), line(D(v, 4), 2, "DECAY"), line(D(v, 4), 3) } },
        { .title = "WIDTH", .role = r, .head = dial(D(v, 5), 0), .lines = { line(D(v, 5), 1), line(D(v, 5), 2), line(D(v, 5), 3, "ITS MIX|MIX") } },
        { .title = "CRACK", .role = r, .head = dial(D(v, 6), 0), .lines = { line(D(v, 6), 1, "TONE"), line(D(v, 6), 2, "TIME"), line(D(v, 6), 3) } },
        { .title = "THUMP", .role = r, .head = dial(D(v, 7), 0), .lines = { line(D(v, 7), 1, "TUNE"), line(D(v, 7), 2, "DECAY"), line(D(v, 7), 3) } },
        gateCol(v, 8, r),
        { .title = "MAKE ONE", .w = 1.05f, .lines = { pick(D(v, 9), 0, "LIKE"), act(D(v, 9), 1, "MAKE"), act(D(v, 9), 2, "MUTATE"), act(D(v, 9), 3, "RESET") } },
    };
}

// ---- the break, and what goes out ----
Table breakSheet()
{
    return {
        { .title = "LEVEL", .w = 1.36f, .head = dial(G(5, 0), 0), .lines = { line(O(1), 3), pick(G(3, 1), 0), line(G(0, 0), 0), line(G(0, 0), 1, "FILTER"), pick(G(3, 1), 2) } },
        { .title = "BREAK MIX", .w = 1.08f, .lines = { line(G(5, 5), 0), line(G(5, 5), 1), line(G(5, 5), 2), pick(G(5, 5), 3) }, .pic = "BRK MIX" },
        { .title = "SPLIT", .w = 1.2f, .lines = { pick(G(12, 1), 0), pick(G(12, 1), 1, "WITH"), pick(G(12, 1), 2), pick(G(12, 1), 3) }, .pic = "SPLIT" },
        { .title = "CHAOS", .w = 1.08f, .head = dial(G(13, 1), 0), .lines = { pick(G(13, 1), 1), line(G(13, 1), 2), line(G(13, 1), 3), pick(G(13, 2), 0), pick(G(13, 2), 1, "TAKES"), pick(G(13, 2), 2) } },
        { .title = "FILL", .w = 0.95f, .lines = { pick(G(13, 3), 0), pick(G(13, 3), 1), pick(G(13, 3), 2), pick(G(13, 3), 3, "LANDS|AT") }, .pic = "FILL" },
    };
}
Table outSheet()
{
    return {
        { .title = "CROSS", .head = dial(G(5, 6), 0), .lines = { line(G(5, 6), 1, "LENGTH|LEN"), line(G(5, 6), 2), pick(G(5, 6), 3) } },   // (a short name with its value whole, not LENGTH 30 of what, 29 Dec 2026)
        slotCol(G(2, 0), "1", "FX 1", 1.12f), slotCol(G(2, 1), "2", "FX 2", 1.12f), slotCol(G(2, 2), "3", "FX 3", 1.12f), slotCol(G(2, 3), "4", "FX 4", 1.12f),
        { .title = "ROOM, ECHO", .w = 1.1f, .lines = { line(G(2, 6), 0), pick(G(2, 6), 1), line(G(2, 6), 2), line(G(2, 6), 3) }, .pic = "ROOM" },
        { .title = "BUS COMP", .w = 1.04f, .head = dial(G(5, 2), 0), .lines = { line(O(0), 0), line(O(0), 1), line(O(0), 2) } },
        { .title = "DUCK", .role = R::kick, .head = dial(G(5, 3), 0), .lines = { line(G(5, 3), 1, "RELEASE|REL"), line(O(0), 3, "ATTACK") } },
        { .title = "VOLUME", .w = 1.04f, .head = dial({}, 7), .lines = { line(G(5, 2), 1, "MAX OUT|MAX"), line(G(0, 0), 2, "DRUM FILTER|DRUM FLT|DRUMS"), line(G(5, 2), 3) } },
    };
}
using All = std::map<juce::String, Table>;
int which(Hand::Kind h, int n) { return h == Hand::Kick ? 0 : h == Hand::Drum ? juce::jlimit(1, 3, n) : h == Hand::Break ? 4 : h == Hand::Out ? 5 : -1; }
const All* tables(Hand::Kind h, int n)
{
    static const All T[6] = {
        { { "", kickSheet() }, { "HIT", hitTable() }, { "PUNCH", punchTable() }, { "PITCH DROP", pitchTable() }, { "SUB", subTable() }, { "TAIL", tailTable() }, { "DRIVE", dirtTable() },
          { "EQ", eqTable() }, { "EQ/PRE EQ", preTable() }, { "EQ/MID EQ", midTable() }, { "EQ/KICK EQ", keqTable() }, { "EQ/FX1", slotTable(K(13), "FX1") }, { "EQ/FX2", slotTable(K(14), "FX2") },
          { "VOLUME", volumeTable() } },
        { { "", snareSheet() } }, { { "", hatSheet() } }, { { "", clapSheet() } },
        { { "", breakSheet() } },
        { { "", outSheet() }, { "FX 1", slotTable(G(2, 0), "1") }, { "FX 2", slotTable(G(2, 1), "2") }, { "FX 3", slotTable(G(2, 2), "3") }, { "FX 4", slotTable(G(2, 3), "4") } },
    };
    const int i = which(h, n);
    return i < 0 ? nullptr : &T[i];
}
}

const Table* table(Hand::Kind h, int n, const juce::String& group)
{
    const auto* t = tables(h, n);
    if (t == nullptr) return nullptr;
    const auto it = t->find(group);
    return it != t->end() ? &it->second : nullptr;
}
std::vector<juce::String> groups(Hand::Kind h, int n)
{
    std::vector<juce::String> v;
    if (const auto* t = tables(h, n)) for (auto& [g, q] : *t) if (g.isNotEmpty()) v.push_back(g);
    return v;
}
std::vector<Set> rowSets(Hand::Kind h, int n)
{
    if (h == Hand::Kick) return { pick(K(65), 0), pick(K(65), 1), line(K(65), 2), line(K(65), 3), pick(K(79), 0) };
    if (h == Hand::Drum) {
        std::vector<Set> v { pick(D(n, 11), 0), pick(D(n, 12), 3) };
        if (n < 3) v.push_back(pick(D(n, 13), 0)), v.push_back(pick(D(n, 13), 1));
        return v;
    }
    if (h == Hand::Break) return { pick(G(3, 1), 3), pick(G(2, 6), 4), pick(G(3, 1), 1) };
    if (h == Hand::Out) return { pick(O(1), 0), pick(G(5, 2), 2), pick(G(5, 3), 2) };
    return {};
}
const std::vector<Left>& leftOut()
{
    static const char* own = "it only says which setting the address is";
    static const std::vector<Left> v = [] {
        std::vector<Left> l;
        auto add = [&](Ad a, int k, const char* w) { l.push_back({ a, k, w }); };
        for (int p = 101; p <= 112; ++p) add(K(p), 0, own);
        add(K(67), -1, "MORE's own selector: each of its settings has an address (96 to 112)");
        for (int p = 96; p <= 100; ++p) add(K(p), -1, "a second address of GRIT, STACK, ENV, TOK, WAVE (75, 79, 88, 70, 87)");
        for (int p = 0; p <= 51; ++p) if (p != 13 && p != 14) add(K(p), -1, "the firmware's page numbers of before: the same settings as 64 to 112");
        for (const int p : { 89, 90, 92 }) { add(K(p), -1, "the band the FM-1 is on: each band has its address"); for (int b = 1; b <= 4; ++b) add(K(p, b), 3, "it says which band the address is"); }
        add(K(76), 3, "TAIL's DECAY is the SUB's (71, 2)");
        add(K(87), 1, "DISTO's GAIN (81, 0)");
        add(K(110), 1, "LAST's CLIP (86, 3)");
        add(K(93), -1, "FX1 again (13)"), add(K(94), -1, "FX2 again (14)");
        for (int c = 0; c < 4; ++c) add(G(2, 4, c), -1, "FX1 again (1, 13)"), add(G(2, 5, c), -1, "FX2 again (1, 14)");
        for (int d = 1; d <= 3; ++d) for (const int p : { 0, 1, 3 }) add(D(d, p), -1, "the drum pages' numbers of before: the same settings as 11 to 13 (2, 1 to 3)");
        add(K(112), 1, "the SUB's TONE (71, 3)");
        for (int d = 1; d <= 2; ++d) add(D(d, 13), 2, "the drum's DECAY (11, 2)"), add(D(d, 13), 3, "the drum's LEVEL (11, 3)");
        add(G(0), 3, "HOME's K4: the function the player gave it, each on its own address");
        add(G(1), -1, "the GENERATOR of before 0.9: MENU, OLD SAVES");
        add(G(3, 0), -1, "clocks: the window's MENU (SYNC)");
        for (const int b : { 2, 3, 7 }) add(G(3, b), -1, "the machine's own (LIGHTS, SKIN ..): the FM-1's page");
        add(G(11), -1, "the machine's own (LIGHTS, SKIN ..): the FM-1's page");
        add(G(5, 0), 1, "on its lane's head"), add(G(5, 0), 2, "on its lane's head"), add(G(5, 0), 3, "on its lane's head");
        add(G(5, 1), -1, "5, 0 again"), add(G(5, 4), -1, "5, 2 again"), add(G(12, 2), -1, "12, 1 again"), add(G(13, 0), -1, "13, 1 again");
        for (int b = 0; b <= 6; ++b) if (b != 1 && b != 3 && b != 5) add(G(8, b), -1, "DROP and the chains: the drops' page, the patterns' row");
        for (int b = 10; b <= 12; ++b) add(G(8, b), -1, "DROP and the chains: the drops' page, the patterns' row");
        add(G(8, 8), -1, "DROP and the chains: the drops' page, the patterns' row");
        for (int b = 0; b <= 3; ++b) add(G(9, b), -1, "the keys: the keys' page");
        add(G(9, 9), -1, "the keys: the keys' page");
        add(K(113), 0, own), add(K(113), 2, "a stage put out to hear the CPU it takes: the FM-1's CPU page"), add(K(113), 3, "a stage put out to hear the CPU it takes: the FM-1's CPU page");
        add(K(114), -1, "the machine's own (METER, 2ND CORE): the FM-1's CPU page");
        add(O(1), 1, "SWING, of older saves: MENU, OLD SAVES"), add(O(1), 2, "KICK SWITCH, of older saves: MENU, OLD SAVES");
        return l;
    }();
    return v;
}
std::vector<Set> extras(XModel& x, Hand::Kind h, int n)
{
    std::vector<Set> v;
    const int what = h == Hand::Kick ? 0 : h == Hand::Drum ? juce::jlimit(1, 3, n) : -1;
    const auto* t = tables(h, n);
    if (what < 0 || t == nullptr) return v;
    std::set<uint64_t> there;
    auto in = [&](const Set& s) { if (s.kind != Set::None && s.kind != Set::Door) there.insert(XModel::knobKey(s.a, s.k)); };
    for (auto& [g, q] : *t) for (auto& c : q) { in(c.head); for (auto& s : c.lines) in(s); }
    for (auto& s : rowSets(h, n)) in(s);
    for (auto& l : leftOut()) for (int k = 0; k < 4; ++k) if (l.k < 0 || l.k == k) there.insert(XModel::knobKey(l.a, k));
    for (auto& p : x.parts[what])
        for (int k = 0; k < 4; ++k)
            if (p.kname[k][0] != 0 && there.count(XModel::knobKey(p.ad, k)) == 0) v.push_back({ Set::Line, p.ad, k, nullptr });
    return v;
}
} // namespace win
