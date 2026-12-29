/* LOAF BREAKER VST (28 Dec 2026): two copies of the core, one plays, the other never heard: twintest LIBRARY BANK [seed] [rounds].
 * Random gestures on the first; its state handed over (lbtwin.c); every list, picture and saved project of the second must be the first's
 * to the byte. Then a step undone and done again in the first while it plays (lbstate.c): nothing of what a SAVE keeps may differ from before.
 * Linux, Windows (MinGW), Mac: the CI runs it on the three. */
#define ALL(X) X(lb_bank) X(lb_init) X(lb_ms) X(lb_audio_ex) X(lb_key) X(lb_button) X(lb_turn) X(lb_step) X(lb_set) X(lb_tempo) X(lb_x_step) \
    X(lb_x_parts) X(lb_x_read) X(lb_x_options) X(lb_break_go) X(lb_breaks) X(lb_bseq_edit) X(lb_sk_n) X(lb_sk_set) X(lb_scan) X(lb_options) \
    X(lb_fx_list) X(lb_pic) X(lb_wave) X(lb_model) X(lb_seq) X(lb_patterns) X(lb_save) X(lb_flash_get) X(lb_fm1_export) \
    X(lb_view) X(lb_twin_size) X(lb_twin_serial) X(lb_twin_take) X(lb_twin_put) X(lb_twin_scratch) X(lb_state_size) X(lb_state_get) X(lb_state_at) X(lb_state_diff) \
    X(lb_state_step) X(lb_state_whole) X(lb_state_put) X(lb_roles) X(lb_roles_now) X(lb_edition)
#include "testcore.h"
static lb_xpart_t xp[4][128];
static int xn[4];
static const char *hand(core_t *c)         /* one thing a hand does */
{
    static char s[80];
    static int held = -1, heldb = -1;
    int a, b, d;
    if (held >= 0 && R(2)) {
        c->lb_key_(held, 0, 0);
        held = -1;
        return "a key let go";
    }
    if (heldb >= 0 && R(2)) {
        c->lb_button_(heldb, 0);
        heldb = -1;
        return "a button let go";
    }
    switch (R(18)) {
    case 0: case 1: case 2:
        a = R(14);
        if (a == LB_REC || a == LB_SEL || (!R(8) && a < LB_OCTDN)) {   /* (OCT held repeats: it goes on by itself) */
            if (heldb < 0)
                c->lb_button_(heldb = a, 1);
        } else {
            c->lb_button_(a, 1);
            c->lb_button_(a, 0);
        }
        sprintf(s, "button %d", a);
        return s;
    case 3: case 4:
        if (held < 0)
            c->lb_key_(held = R(27), 1, 100);
        sprintf(s, "key %d", held);
        return s;
    case 5: case 6:
        a = R(7), b = R(9) - 4;
        c->lb_turn_(a, b);
        sprintf(s, "knob %d %d", a, b);
        return s;
    case 7:
        a = R(12), b = R(64), d = R(5);
        c->lb_step_(a, d, b, R(16), 0);
        return "a step";
    case 8: case 9:
        a = R(6), b = R(4), d = R(21) - 10;
        c->lb_set_(a, b, d);
        return "a setting";
    case 10: case 11: case 12:
        d = R(4), a = R(xn[d]), b = R(4);
        c->lb_x_step_(xp[d][a].ad, b, R(31) - 15, 0);
        sprintf(s, "%s, %s, K%d", xp[d][a].sect, xp[d][a].part, b + 1);
        return s;
    case 13: c->lb_break_go_(R(c->lb_breaks_())); return "a break";
    case 14: a = R(6), b = R(4); c->lb_bseq_edit_(a, b, R(16)); return "BRK SEQ";
    case 15: c->lb_button_(LB_PLAY, 1); c->lb_button_(LB_PLAY, 0); return "PLAY";
    case 16: a = R(c->lb_sk_n_()); c->lb_sk_set_(a, (float)R(1000) * 0.001f); return "a knob's function";
    default: c->lb_tempo_(R(9) - 4); return "the tempo";
    }
}
static uint8_t *put_b, *put_s;
static uint32_t sound = ~0u;
static void hand_over(core_t *l, core_t *s)
{
    uint32_t n = l->lb_twin_serial_(LB_TWIN_SOUND);
    l->lb_twin_take_(LB_TWIN_STATE, put_b);
    if (n != sound) {
        sound = n;
        l->lb_twin_take_(LB_TWIN_SOUND, put_s);
        s->lb_twin_put_(LB_TWIN_SOUND, put_s);
    }
    {
        const void *const was = s->lb_twin_scratch_();
        ok(s->lb_twin_put_(LB_TWIN_STATE, put_b), "the hand-over", "");
        ok(s->lb_twin_scratch_() == was, "the silent core's scratch still its own", "a hand-over");   /* (lost, it was made again each time: 4 MB) */
    }
    s->ms = l->ms, s->fr = l->fr;
}
/* (29 Dec 2026) four settings that read as an address of the first library (KICK 17 to 20's knobs' functions, on a Mac): the second one has them as
 * they are. Written in the copy itself, after KICK 11..20's mark, wherever it is kept */
static void looks_like(core_t *l, core_t *s)
{
    const uint32_t mark = 0x324D4B4Bu, h = 24u, n = l->lb_twin_size_(LB_TWIN_STATE);
    uint8_t *was = malloc(n);
    uint64_t lo, v;
    uint32_t at, seen = 0, wrong = 0;
    l->lb_twin_take_(LB_TWIN_STATE, put_b);
    memcpy(&lo, put_b + 8, 8u);
    for (at = h; at + 256u < n; at += 4u)
        if (!memcmp(put_b + at, &mark, 4u)) {
            uint32_t w = h + ((at - h + 23u) & ~7u);
            for (v = lo + 0x1234u; w < at + 200u; w += 8u, v += 24u)
                memcpy(put_b + w, &v, 8u);
            seen++;
        }
    ok(seen > 0u, "KICK 11 to 20 found in what is handed over", "looks like an address");
    ok(s->lb_twin_put_(LB_TWIN_STATE, put_b), "the hand-over", "looks like an address");
    s->lb_twin_take_(LB_TWIN_STATE, was);
    for (at = h; at + 256u < n; at += 4u)
        if (!memcmp(put_b + at, &mark, 4u))
            wrong += memcmp(put_b + at, was + at, 200u) != 0;
    ok(!wrong, "settings that look like an address handed over as they are", "looks like an address");
    free(was);
}
static int building(core_t *c)             /* (a build running or just come: what was picked for its drop lands with it, whatever is undone meanwhile) */
{
    static lb_view_t v;
    c->lb_view_(6, &v);
    return v.dr_state;
}
#define IMG (1u << 20)
int main(int ac, char **av)
{
    static core_t L, S;
    static uint8_t bank[48 << 20], f1[IMG], f2[IMG], e1[200000], e2[200000];
    static char r1[1024], r2[1024];
    uint8_t *im, *raw[4], *plain[4], *out;
    const char *o = "";
    int i, k, drop = 0, rounds = ac > 4 ? atoi(av[4]) : 40, undone = 0, refused = 0;
    size_t bn;
    double t, worst = 0;
    FILE *f = ac > 2 ? fopen(av[2], "rb") : 0;
    if (!f || !load(&L, av[1]) || !load(&S, av[1])) {
        puts("twintest LIBRARY BANK [seed] [rounds]");
        return 2;
    }
    bn = fread(bank, 1, sizeof bank, f);
    fclose(f);
    rs = ac > 3 ? (uint32_t)atoi(av[3]) : 1u;
    L.lb_bank_(bank, (uint32_t)bn), S.lb_bank_(bank, (uint32_t)bn);
    L.lb_roles_(0);
    L.lb_init_(5000), S.lb_init_(100);
    ok(L.lb_roles_now_() == (L.lb_edition_() != 0), "the slices as the public plugin sorted them (own edition: as the FM-1)", "lb_roles");
    ok(L.lb_twin_size_(LB_TWIN_STATE) > 0u, "this library can be handed over (core/lb_lo.c, lb_hi.c)", "the start");
    if (bad)
        return 1;
    put_b = malloc(L.lb_twin_size_(LB_TWIN_STATE)), put_s = malloc(L.lb_twin_size_(LB_TWIN_SOUND)), im = malloc(L.lb_twin_size_(LB_TWIN_IMAGE));
    for (i = 0; i < 4; i++)
        raw[i] = malloc(L.lb_state_size_()), plain[i] = malloc(L.lb_state_size_()), xn[i] = L.lb_x_parts_(i, xp[i], 128);
    out = malloc(L.lb_state_size_());
    L.lb_twin_take_(LB_TWIN_IMAGE, im);
    S.lb_twin_put_(LB_TWIN_IMAGE, im);
    looks_like(&L, &S);
    for (i = 0; i < rounds; i++) {
        for (k = R(6); k >= 0; k--) {
            o = hand(&L);
            run(&L, 200 + R(3000));
        }
        hand_over(&L, &S);
#define SAME(what, a, b, n) ok(!memcmp(a, b, n), what, o)
        {   /* the menus, the pictures */
            static lb_part_t p1[64], p2[64];
            static lb_opts_t q1, q2;
            static lb_xaddr_t ad[128];
            static lb_xknob_t x1[512], x2[512];
            static char n1[64][16], n2[64][16];
            static float c1[5 * 700], c2[5 * 700], w1[4 * 512], w2[4 * 512], s1[64], s2[64];
            static lb_model_t m1, m2;
            static lb_seq_t g1, g2;
            static uint8_t a1[2560], a2[2560];
            int a = L.lb_scan_(p1, 64), b = S.lb_scan_(p2, 64), w = R(4), j = R(xn[w]), c, d;
            ok(a == b, "the page's parts: how many", o);
            SAME("the page's parts", p1, p2, sizeof *p1 * (size_t)(a < b ? a : b));
            if (a > 0) {
                c = R(a), d = R(4);
                memset(&q1, 0, sizeof q1), memset(&q2, 0, sizeof q2);
                L.lb_options_(c, d, &q1), S.lb_options_(c, d, &q2);
                SAME("a knob's list", &q1, &q2, sizeof q1);
            }
            c = R(4);
            memset(&q1, 0, sizeof q1), memset(&q2, 0, sizeof q2);
            L.lb_x_options_(xp[w][j].ad, c, &q1), S.lb_x_options_(xp[w][j].ad, c, &q2);
            SAME("a setting's list", &q1, &q2, sizeof q1);
            for (c = 0; c < 128; c++)
                a = R(4), ad[c] = xp[a][R(xn[a])].ad;
            L.lb_x_read_(ad, 128, x1), S.lb_x_read_(ad, 128, x2);
            SAME("128 settings read", x1, x2, sizeof x1);
            memset(n1, 0, sizeof n1), memset(n2, 0, sizeof n2);
            a = b = 0;
            ok(L.lb_fx_list_(n1, 64, &a) == S.lb_fx_list_(n2, 64, &b) && a == b, "the effects' list: how many", o);
            SAME("the effects' list", n1, n2, sizeof n1);
            memset(c1, 0, sizeof c1), memset(c2, 0, sizeof c2);
            L.lb_pic_(w, 600, 400, c1), S.lb_pic_(w, 600, 400, c2);
            SAME("a sound's picture", c1, c2, sizeof c1);
            memset(s1, 0, sizeof s1), memset(s2, 0, sizeof s2);
            L.lb_wave_(w1, 512, s1, &a), S.lb_wave_(w2, 512, s2, &b);
            SAME("the break's picture", w1, w2, sizeof w1);
            memset(&m1, 0, sizeof m1), memset(&m2, 0, sizeof m2), memset(&g1, 0, sizeof g1), memset(&g2, 0, sizeof g2);
            L.lb_model_(&m1), S.lb_model_(&m2), L.lb_seq_(&g1), S.lb_seq_(&g2), L.lb_patterns_(a1), S.lb_patterns_(a2);
            SAME("the window's state", &m1, &m2, sizeof m1);
            SAME("the pattern", &g1, &g2, sizeof g1);
            SAME("the patterns", a1, a2, sizeof a1);
        }
        if (i % 4 == 0) {                  /* the project, the FM-1's file */
            uint32_t a, b;
            L.lb_save_(), S.lb_save_(), L.lb_flash_get_(f1, IMG), S.lb_flash_get_(f2, IMG);
            SAME("the project saved", f1, f2, IMG);
            memset(e1, 0, sizeof e1), memset(e2, 0, sizeof e2);
            a = L.lb_fm1_export_(e1, sizeof e1, r1, sizeof r1), b = S.lb_fm1_export_(e2, sizeof e2, r2, sizeof r2);
            ok(a == b, "the FM-1's file: its length", o);
            SAME("the FM-1's file", e1, e2, sizeof e1);
        }
        /* a step, undone, done again */
        hand_over(&L, &S);
        S.lb_state_get_(raw[0], plain[0]);
        for (k = R(3); k >= 0; k--) {
            o = hand(&L);
            run(&L, 200 + R(3000));
        }
        hand_over(&L, &S);
        S.lb_state_get_(raw[1], plain[1]);
        undone += S.lb_state_diff_(plain[0], plain[1]) != 0u;
        drop = building(&L) ? 3 : drop > 0 ? drop - 1 : 0;
        for (k = 0; k < 2; k++) {
            uint8_t *const *r = raw, *const *p = plain;
            S.lb_state_step_(out, r[1 + k], p[1 + k], r[1 - k], p[1 - k], r[k], p[k]);
            t = (double)clock();
            if (!L.lb_state_put_(out, 1)) {
                refused++;
                L.lb_state_put_(out, 2);
            }
            t = ((double)clock() - t) * 1e6 / CLOCKS_PER_SEC;
            worst = t > worst ? t : worst;
            run(&L, 100 + R(4000));
            hand_over(&L, &S);
            S.lb_state_get_(raw[2 + k], plain[2 + k]);
            drop = building(&L) ? 3 : drop;
            ok(!(S.lb_state_diff_(plain[k], plain[2 + k]) & ~(1u << LB_ST_KICKSEL | 1u << LB_ST_BRKSEL | (drop ? 1u << LB_ST_BRKSEQ | 1u << LB_ST_KEYS : 0u))), k ? "a step done again" : "a step undone", o);
        }
        if (i % 5 == 0) {                  /* A | B: the state of before, whole; and back */
            S.lb_state_whole_(out, raw[3], raw[0], 1);
            ok(L.lb_state_put_(out, 2), "a whole state put", o);
            run(&L, 3000);
            hand_over(&L, &S);
            S.lb_state_get_(raw[2], plain[2]);
            ok(!(S.lb_state_diff_(plain[0], plain[2]) & ~(drop ? 1u << LB_ST_BRKSEQ | 1u << LB_ST_KEYS : 0u)), "A | B: the other state", o);
        }
    }
    printf("twintest %s: %d checks, %d rounds, %d steps with a change, %d made again, a state put in %.0f us at most: %s\n", L.lb_edition_() ? "own" : "public",
           checks, rounds, undone, refused, worst, bad ? "FAIL" : "ok");
    return bad != 0;
}
