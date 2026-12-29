#pragma once
// what the worker has read last (Silent.cpp, serveWindow and servePictures): its own, handed to the window a piece at a time
#include "PluginProcessor.h"

struct LoafBreakerProcessor::Served
{
    lb_model_t m {};
    lb_keyknobs_t kk {};
    lb_seq_t q {};
    lb_bseq_t bq {};
    lb_view_t vw {};
    Bytes pats {};
    int patsAge = 99, lastPat = -1, partsAge = 99, fxAge = 99, nParts = 0, nFx = 0, fxCur = 0, tracksAge = 99, evalAge = 0;
    uint32_t partsCmds = 0, tracksCmds = 0;
    lb_part_t parts[MAX_PARTS] {};
    char fx[32][16] {};
    lb_opts_t o {};
    lb_xaddr_t ads[XMAX] {};
    lb_xknob_t vals[XMAX * 4] {}, lastVals[XMAX * 4] {};
    lb_xsay_t says[XMAX] {}, lastSays[XMAX] {};
    int saysAge = 0;
    uint32_t saysCmds = 0;
    lb_xlist_t l {};
    lb_xpart_t xp[64] {};
    Tracks tr {};
    // the one window's pieces
    uint32_t cmds = 0;                   // (the edits done when it last looked)
    Beat beat;
    lb_view_t page[8] {};
    lb_chains_t chains {};
    lb_drop_t drop {};
    lb_kkeys_t kkeys {};
    lb_look_t look {};
    Owns owns {};
    EqCurve eq {};
    Fns fns {};
    Shaper shaper {};
    Twenty twenty {};
    uint64_t wave = 0;
    WaveView w;
    // the pictures
    uint32_t sig = 0;
    int what = -2, ms = 0, n = 0;
    double picAt = 0.0, drawnAt = 0.0;   // (looked at; drawn)
    std::vector<float> shown;            // (the picture the window has)
    std::vector<float> tmp, wy, wya, lastWy, lastWya;
    juce::String lastTb, lastPl;
    bool lastOn = false;
    // the pictures by PicAsk
    std::vector<PicAsk> asks;
    std::map<uint64_t, std::shared_ptr<const Pic>> drawn;   // by what they are of (its bytes), how long, how many columns
    std::vector<uint8_t> blob;
    std::vector<float> lr;
    uint64_t kickIs[20] {}, handIs = 0, drumIs[3] {};       // what each is now
    uint32_t picCmds = 0;
    int picAge = 99;
    double openAt = 0.0;                 // (a window open since)
};
