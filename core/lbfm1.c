/* A real FM-1 beside the plugin (28 Dec 2026): see lbcore.h, its last chapter. Compiled with the firmware (lbcore.c includes it last). */
#define X_RUNS 256
static lb_xrun_t x_run[X_RUNS];
static uint16_t x_run_n;
static uint8_t x_run_lost;
static void x_ran(int knob, int d)       /* (one detent, or an effect's wheel: lb_x_turn1's) */
{
    lb_xrun_t *r = x_run_n ? &x_run[x_run_n - 1u] : 0;
    if (r && r->knob == knob && !memcmp(&r->ad, &x_ad_now, sizeof r->ad) && (r->n > 0) == (d > 0) && r->n > -9999 && r->n < 9999) {
        r->n = (int16_t)(r->n + d);
        return;
    }
    if (x_run_n >= X_RUNS) {
        x_run_lost = 1u;
        return;
    }
    r = &x_run[x_run_n++];
    r->ad = x_ad_now, r->knob = (int8_t)knob, r->n = (int16_t)d;
}
LB_API int lb_x_runs(lb_xrun_t *out, int max, int *lost)
{
    int n = x_run_n < max ? x_run_n : max;
    if (lost)
        *lost = x_run_lost || n < x_run_n;
    memcpy(out, x_run, sizeof *out * (size_t)n);
    x_run_n = 0u;
    x_run_lost = 0u;
    return n;
}
LB_API uint32_t lb_fm1_says(const uint8_t *in, uint32_t n, uint8_t *out, uint32_t cap)
{
    hsx_n = 0u;
    if (!app_sysex(in, n) || hsx_n > cap)
        return 0;
    memcpy(out, hsx_out, hsx_n);
    return hsx_n;
}
