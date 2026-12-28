/* The one window's sounds, patterns, chains, rhythms and breaks (28 Dec 2026): see lbcore.h, ABI 37. Compiled with the firmware (lbcore.c includes it last). */
/* TO BUILD (branch vw/core2): each answers "not there" until then */
LB_API uint32_t lb_pat_size(void) { return 0u; }
LB_API int lb_pat_read(const uint8_t *img, uint32_t n, int p, uint8_t *blob) { (void)img; (void)n; (void)p; (void)blob; return 0; }
LB_API int lb_pat_info(const uint8_t *blob, lb_patinfo_t *o) { (void)blob; memset(o, 0, sizeof *o); return 0; }
LB_API int lb_pat_put(int p, const uint8_t *blob) { (void)p; (void)blob; return 0; }
LB_API uint32_t lb_fm1_put_pats(const uint8_t *fm1, uint32_t n, const uint8_t *blobs, const uint8_t *to, int np, uint8_t *out, uint32_t cap)
{ (void)fm1; (void)n; (void)blobs; (void)to; (void)np; (void)out; (void)cap; return 0u; }
LB_API uint32_t lb_pat_render(const uint8_t *blob, float *lr, uint32_t frames) { (void)blob; (void)lr; (void)frames; return 0u; }
LB_API void lb_pat_owns(uint8_t *out) { memset(out, 0, 64u * 3u); }
LB_API int lb_pat_own(int p, int what, int v) { (void)p; (void)what; (void)v; return 0; }
LB_API void lb_chains(lb_chains_t *o) { memset(o, 0, sizeof *o); o->run = o->ask = -1; }
LB_API int lb_chain_do(int op, int a, int b, int c) { (void)op; (void)a; (void)b; (void)c; return 0; }
LB_API void lb_kkeys(lb_kkeys_t *o) { memset(o, 0, sizeof *o); o->held = o->latched = -1; }
LB_API int lb_kkeys_do(int op, int a, int b) { (void)op; (void)a; (void)b; return 0; }
LB_API uint32_t lb_drum_size(void) { return 0u; }
LB_API int lb_drum_read(int v, int k, uint8_t *blob) { (void)v; (void)k; (void)blob; return 0; }
LB_API int lb_drum_put(int v, int k, const uint8_t *blob) { (void)v; (void)k; (void)blob; return 0; }
LB_API uint32_t lb_drum_render(int v, const uint8_t *blob, float *lr, uint32_t frames) { (void)v; (void)blob; (void)lr; (void)frames; return 0u; }
LB_API int lb_kick_pic_of(const uint8_t *blob, int n, int ms, float *out) { (void)blob; (void)ms; memset(out, 0, sizeof *out * 5u * (uint32_t)(n > 0 ? n : 0)); return 0; }
LB_API int lb_kick_name(const uint8_t *blob, char *out, int cap) { (void)blob; if (cap > 0) out[0] = 0; return 0; }
LB_API int lb_kick_put(int k, const uint8_t *blob) { (void)k; (void)blob; return 0; }
LB_API int lb_kick_mix(const uint8_t *from, const uint8_t *keep, uint32_t parts, uint8_t *out) { (void)from; (void)keep; (void)parts; (void)out; return 0; }
LB_API int lb_bank_swap(const uint8_t *p, uint32_t n) { (void)p; (void)n; return 0; }
