/* LOAF BREAKER VST (28 Dec 2026): the FM-1's own effects (firmware/app/dsp/brk_fx.c, the file itself), a sound put through one of them: Test/WinCurves.cpp holds
 * each picture of an effect against what comes out here. Built into lbwin only, by gcc and clang. */
#include "brk_math.c"
#include "brk_fx.c"
#include <string.h>
#include <math.h>

static int16_t ce_line[2u * 65536u];
/* in: n samples, both sides the same; type: win::fx::Kind; p: its three settings and MIX; x: MORE's four; mb: COMP's bands, their THRESH, RATIO, GAIN (0..1), or 0 */
void ce_fx(int type, const float *p, const float *x, const float *mb, float bpm, const float *in, float *l, float *r, int n)
{
    static const uint8_t T[14] = {FXT_EMPTY, FXT_DRIVE, FXT_CRUNCH, FXT_EQ, FXT_MBCOMP, FXT_FILTER, FXT_PUNCH, FXT_FLANGER, FXT_RING, FXT_TREMOLO, FXT_REVERB, FXT_DELAY, FXT_TAPE, FXT_CLIP};
    static float zero[256], a[256], sl[256], sr[256];
    brk_fx_t f;
    brk_fxx_t q;
    int i, k;
    memset(st, 0, sizeof st);            /* (each time from nothing: the sweeps begin at their start) */
    brk_fx_init();
    brk_fx_defaults(&f);
    memset(ce_line, 0, sizeof ce_line);
    brk_fx_delay_buffer(ce_line, 65536u);
    brk_fx_late_limit(1);
    brk_fx_tempo(bpm);
    for (i = 0; i < (int)BRK_FX_SLOTS; i++) {
        memset(&f.slot[i], 0, sizeof f.slot[i]);
        brk_fxx_defaults(&q, FXT_EMPTY);
        q.type = FXT_EMPTY;
        brk_fx_set_fxx((uint32_t)i, &q);
    }
    f.wet = 1.0f;
    f.dj = 0.0f;
    f.slot[0].type = T[type];
    f.slot[0].on = 1;
    for (i = 0; i < 3; i++)
        f.slot[0].p[i] = p[i];
    f.slot[0].mix = p[3];
    brk_fxx_defaults(&q, T[type]);
    q.type = T[type];
    for (i = 0; i < 4; i++)
        q.x[i] = x[i];
    brk_fx_set_fxx(0, &q);
    if (mb) {
        brk_mbc_t m;
        brk_mbc_defaults(&m);
        for (i = 0; i < 3; i++)
            m.thr[i] = mb[i], m.ratio[i] = mb[3 + i], m.gain[i] = mb[6 + i];
        brk_fx_set_mbc(0, &m);
    }
    brk_fx_set(&f);
    for (i = 0; i < n; i += 256) {
        int m = n - i < 256 ? n - i : 256;
        memset(a, 0, sizeof a);
        for (k = 0; k < m; k++)
            a[k] = in[i + k];
        brk_fx_process(a, 0, zero, zero, 0, sl, sr, 256u, 0u);
        memcpy(l + i, sl, (size_t)m * sizeof(float));
        memcpy(r + i, sr, (size_t)m * sizeof(float));
    }
}
/* COMP's law: one band's level (dB) after it, by the engine's own knee, its settings as they come 0..1 */
double ce_comp(float in, float thr, float ratio, float gain, float amount, float mix)
{
    brk_mbc_t m;
    brk_mbc_defaults(&m);
    {
        const float w = brk_mb_knee_db(m.knee), th = brk_mb_thr_db(thr) * amount, r = 1.0f + (brk_mb_ratio(ratio) - 1.0f) * amount, slope = 1.0f - 1.0f / r;
        const float wet = in - brk_mb_reduce(in - th, slope, w) + 0.5f * brk_mb_reduce(-th, slope, w) + brk_mb_db24(gain) + brk_mb_db24(m.out);
        return 20.0 * log10(pow(10.0, in / 20.0) * (1.0 - mix) + pow(10.0, wet / 20.0) * mix);
    }
}
