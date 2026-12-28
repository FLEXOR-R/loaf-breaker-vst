#pragma once
// what the worker has read last (Silent.cpp, serveWindow and servePictures): its own, handed to the window a piece at a time
#include "PluginProcessor.h"

struct LoafBreakerProcessor::Served
{
    lb_model_t m {};
    lb_keyknobs_t kk {};
    lb_seq_t q {};
    lb_bseq_t bq {};
    lb_view_t vw {}, roles {};
    uint8_t pats[64 * 40] {};
    int patsAge = 99, lastPat = -1, partsAge = 99, fxAge = 99, nParts = 0, nFx = 0, fxCur = 0, tracksAge = 99, evalAge = 0;
    uint32_t patsCmds = 0, partsCmds = 0, tracksCmds = 0;
    lb_part_t parts[MAX_PARTS] {};
    char fx[32][16] {};
    lb_opts_t o {};
    lb_xaddr_t ads[XMAX] {};
    lb_xknob_t vals[XMAX * 4] {};
    lb_xpart_t xp[64] {};
    lb_track_t tr[8] {};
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
};
