/* The one window's settings (28 Dec 2026): see lbcore.h, ABI 37. Compiled with the firmware (lbcore.c includes it last): its functions called, none of its files changed. */
/* TO BUILD (branch vw/core1): each answers "not there" until then */
LB_API int lb_x_say(const lb_xaddr_t *ad, int n, lb_xsay_t *out) { (void)ad; memset(out, 0, sizeof *out * (uint32_t)(n > 0 ? n : 0)); return 0; }
LB_API int lb_x_vsay(lb_xaddr_t ad, int knob, char *out, int cap) { (void)ad; (void)knob; if (cap > 0) out[0] = 0; return 0; }
LB_API int lb_x_list(lb_xaddr_t ad, int knob, lb_xlist_t *l)
{
    int i, n = lb_x_options(ad, knob, &l->o);
    for (i = 0; i < LB_OPT_MAX; i++)
        l->at[i] = -1.0f;
    return n;
}
LB_API int lb_x_put(lb_xaddr_t ad, int knob, float to, int most, lb_xknob_t *after) { (void)ad; (void)knob; (void)to; (void)most; (void)after; return -1; }
LB_API int lb_x_pick(lb_xaddr_t ad, int knob, const char *val, lb_xknob_t *after) { (void)ad; (void)knob; (void)val; (void)after; return 0; }
LB_API int lb_x_fx_list(lb_xaddr_t ad, char (*names)[16], int max, int *cur) { (void)ad; (void)names; (void)max; *cur = -1; return 0; }
LB_API int lb_x_curve(int what, float *db, int n) { (void)what; memset(db, 0, sizeof *db * (uint32_t)(n > 0 ? n : 0)); return 0; }
LB_API int lb_look(lb_look_t *o) { memset(o, 0, sizeof *o); o->head = -1; return 0; }
LB_API int lb_look_keep(void) { return -1; }
LB_API void lb_drop(lb_drop_t *o) { memset(o, 0, sizeof *o); }
LB_API int lb_fn(int f, int down) { (void)f; (void)down; return 0; }
LB_API int lb_fn_on(uint8_t *on, int max) { memset(on, 0, (uint32_t)(max > 0 ? max : 0)); return 0; }
