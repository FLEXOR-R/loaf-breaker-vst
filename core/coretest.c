/* LOAF BREAKER VST: the core's menus and sequencer checked, as the plugin calls them (CI, Linux and Windows: the state
 * kept and put back by lbsnap.c is the platform's own code). Exit 0: all good. */
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "lbcore.h"
static int bad;
#define KTAIL 40u                        /* (a kick file's end since MOTEUR 2: MID EQ and GLUE 16, its sources 24; put 16 on a
                                          * firmware without LB_KM2) */
static void run(int ms) { for (int i = 0; i < ms; i++) lb_ms(i % 15 == 0); }
static void tap(int b) { lb_button(b, 1); run(2); lb_button(b, 0); run(80); }
static void check(int ok, const char *what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what); bad += !ok; }
static lb_opts_t o;
/* HOME's PERFORM (HOME again is its next tab) */
static void home(void)
{
    lb_model_t m;
    int i;
    for (i = 0; i < 8; i++) {
        lb_model(&m);
        if (!strcmp(m.dom, "LIVE") && m.tab_on == 0)
            return;
        if (strcmp(m.dom, "LIVE"))
            tap(LB_HOME);
        else
            lb_turn(LB_SELECT, -1);
        run(100);
    }
}
/* (25 Dec 2026) mode X's addresses, all of them: each reached or refused as it should be, each knob one detent on and back, the page
 * shown left as it was */
static void addresses(void)
{
    static const uint8_t PAGE[][2] = {{0, 0}, {11, 0}, {1, 0}, {2, 0}, {2, 1}, {2, 2}, {2, 3}, {2, 4}, {2, 5}, {2, 6}, {3, 0}, {3, 1},
                                      {3, 2}, {3, 3}, {5, 0}, {5, 1}, {5, 2}, {5, 3}, {5, 4}, {5, 5}, {5, 6}, {8, 2}, {8, 4}, {8, 6},
                                      {8, 8}, {8, 10}, {8, 11}, {9, 0}, {9, 1}, {9, 2}, {12, 1}, {12, 2}, {13, 1}, {13, 2}, {13, 3}};
    static const uint8_t NOT[] = {21, 22, 23, 24, 25, 27, 31, 43, 47};   /* (a KICK's parts gone since: their knobs elsewhere) */
    lb_model_t a, b;
    int kind, i, k, n = 0, lost = 0, extra = 0, moved = 0;
    lb_model(&a);
    for (kind = 1; kind <= 4; kind++)
        for (i = 0; i < 112; i++) {
            lb_xaddr_t x = {(uint8_t)kind, (uint8_t)i, 0, 0};
            lb_xknob_t q[4], r;
            int want = 1, got;
            if (kind == 1) {
                if (i >= 52 && i < 64)
                    continue;
                for (k = 0; k < (int)sizeof NOT; k++)
                    want &= NOT[k] != i || (i == 47 && lb_edition());   /* (47, the CPU page, HQ: FLEXOR's own core has it) */
                want &= i != 95;
            } else if (kind == 2) {
                if (i >= 13)
                    break;
                x.b = 1;
            } else if (kind == 3) {
                if (i >= (int)(sizeof PAGE / sizeof PAGE[0]))
                    break;
                x.a = PAGE[i][0], x.b = PAGE[i][1];
            } else if (i >= 2)
                break;
            got = lb_x_read(&x, 1, q) == 1;
            n += got;
            if (got != want) {
                printf("     address %d %d %d: %s\n", x.kind, x.a, x.b, got ? "there" : "not there");
                got ? extra++ : lost++;
            }
            for (k = 0; got && k < 4; k++)
                if (q[k].name[0]) {
                    lb_x_turn(x, k, 1, &r);
                    moved += strcmp(r.val, q[k].val) != 0;
                    lb_x_turn(x, k, -1, &r);
                }
        }
    lb_model(&b);
    printf("     %d addresses, %d knobs moved by a detent\n", n, moved);
    check(!lost && !extra && n > 110 && moved > 380, "every address of mode X reached, its knobs turning");
    check(!strcmp(a.dom, b.dom) && a.tab_on == b.tab_on && !strcmp(a.part, b.part) && !memcmp(a.kname, b.kname, sizeof a.kname),
          "the page shown as it was after them all");
    {
        static const char *const W[2][4] = {{"RATIO", "ATTACK", "RELEASE", "DUCK ATT"}, {"DRUMS", "SWING", "KICK SWITCH", "PITCH"}};
        int ok = 1;
        for (i = 0; i < 2; i++) {
            lb_xaddr_t x = {4, (uint8_t)i, 0, 0};
            lb_xknob_t q[4];
            lb_x_read(&x, 1, q);
            for (k = 0; k < 4; k++)
                ok &= !strcmp(q[k].name, W[i][k]);
        }
        check(ok, "the eight settings no FM-1 page turns, at their address");
        {
            lb_xaddr_t x = {3, 2, 6, 0};     /* (PG_FX's sixth: SPACE, not the first slot's effect) */
            lb_xknob_t q[4], r;
            lb_x_read(&x, 1, q);
            lb_x_turn(x, 0, 3, &r);
            check(!strcmp(q[0].name, "ECHO") && strcmp(r.val, q[0].val), "SPACE at its address, its ECHO turning");
            lb_x_turn(x, 0, -3, &r);
        }
    }
}
/* (28 Dec 2026) the rest of a save by its pieces: each across alone, all of them everything; here and there, whichever way */
static uint32_t rest_of(const uint8_t *a, uint32_t n, const uint8_t *b, uint32_t m)
{
    lb_diff_t d;
    return lb_fm1_diff(a, n, b, m, &d) || d.kick || d.pat[0] || d.pat[1] ? 0xDEADu : d.rest;
}
static void boot_from(uint8_t *flash)     /* (0: as it is; as the plugin: a core booted again) */
{
    static uint8_t *own;
    int i;
    if (!own)
        own = malloc(lb_flash_size());
    if (!flash)
        lb_flash_get(own, lb_flash_size());
    lb_flash_set(flash ? flash : own, lb_flash_size());
    lb_init(0);
    for (i = 0; i < 1500; i++)
        lb_ms(i % 15u == 0u);
}
static void across(const uint8_t *fm1, uint32_t n)   /* an FM-1's save (its own numbers), against what is here */
{
    static uint8_t here[90000], out[90000], was[90000], back[90000];
    uint8_t *flash = malloc(lb_flash_size());
    static const char *const NAME[LB_PIECES] = {"settings", "mix", "drums", "break", "BRK SEQ", "chains", "drops", "keys"};
    char rep[600], t[96];
    lb_diff_t d;
    lb_pick_t p[84];
    uint32_t m, k, all, got = 0;
    int i, np = 0;
    m = lb_fm1_export_for(fm1, n, here, sizeof here, rep, sizeof rep);
    check(m && !lb_fm1_diff(fm1, n, here, m, &d), "pieces: the two sides");
    all = d.rest;
    printf("     apart: %02X\n", all);
    for (i = 0; i < LB_PIECES; i++) {
        lb_pick_t q = {LB_PICK_PIECE, (uint8_t)i, (uint8_t)i, 0};
        k = lb_fm1_put(fm1, n, &q, 1, out, sizeof out, rep, sizeof rep);
        got = k ? rest_of(fm1, n, out, k) : 0xBADu;
        snprintf(t, sizeof t, "pieces: %s across alone (%X)", NAME[i], got);
        check(got == (all & 1u << i), t);
        p[np++] = q;
    }
    k = lb_fm1_put(fm1, n, p, np, out, sizeof out, rep, sizeof rep);
    check(k && rest_of(fm1, n, out, k) == all && !lb_fm1_diff(out, k, here, m, &d) && !d.rest, "pieces: all of them, its kicks and patterns its own");
    k = lb_fm1_mix(fm1, n, here, m, all, out, sizeof out);
    check(k && !lb_fm1_diff(out, k, here, m, &d) && !d.rest, "pieces: between two saves");
    /* the other way: into the VST's store, read back as the FM-1 would have it */
    boot_from(0);
    k = lb_fm1_export_for(fm1, n, was, sizeof was, rep, sizeof rep);
    lb_flash_get(flash, lb_flash_size());
    for (i = 0; i <= LB_PIECES; i++) {
        lb_pick_t q = {LB_PICK_PIECE, (uint8_t)i, (uint8_t)i, 0};
        uint32_t b;
        check(lb_fm1_take(fm1, n, i < LB_PIECES ? &q : p, i < LB_PIECES ? 1 : 8, rep, sizeof rep) == (i < LB_PIECES ? 1 : 8), "pieces: taken");
        boot_from(0);
        b = lb_fm1_export_for(fm1, n, back, sizeof back, rep, sizeof rep);
        got = b ? rest_of(was, k, back, b) : 0xBADu;
        snprintf(t, sizeof t, "pieces: %s taken from the FM-1 (%X)", i < LB_PIECES ? NAME[i] : "all of them", got);
        check(got == (i < LB_PIECES ? all & 1u << i : all), t);
        boot_from(flash);
    }
    free(flash);
}
static uint32_t crc(const uint8_t *q, uint32_t n)
{
    uint32_t c = 0xFFFFFFFFu, k;
    while (n--)
        for (c ^= *q++, k = 0; k < 8u; k++)
            c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
    return ~c;
}
static void w32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8), p[2] = (uint8_t)(v >> 16), p[3] = (uint8_t)(v >> 24); }
static const uint8_t *klab(const uint8_t *b)   /* its last object (OBJ_KLAB: set2 in it) */
{
    uint32_t at = 16, i;
    for (i = 0; i < 19u; i++)
        at += 8u + (b[at + 2] | (uint32_t)b[at + 3] << 8);
    return b + at + 8;
}
/* (30 Dec 2026) a backup as a firmware newer than this core makes one: dx 72 bytes longer than this core's, the drop now and DROP 1 bringing in a break RANDOM (0xFE) */
static uint32_t longer(const uint8_t *b, uint8_t *o)
{
    uint32_t at = 16, w = 16, i, j;
    memcpy(o, b, 16);
    for (i = 0; i < 20u; i++) {
        uint32_t n = b[at + 2] | (uint32_t)b[at + 3] << 8, m = i == 17u ? 1848u + 72u : n;
        memcpy(o + w, b + at, 2), memcpy(o + w + 8, b + at + 8, n);
        for (j = n; j < m; j++)
            o[w + 8 + j] = j < 1848u ? 0u : (uint8_t)(j * 7u + 1u);   /* (1272 to 1848: the drops' EFFECT, VARY, what may come: none) */
        if (i == 0u)
            o[w + 8 + 2411] = 0xFEu;
        if (i == 2u)
            o[w + 8 + 3726] = 0xFEu;
        o[w + 2] = (uint8_t)m, o[w + 3] = (uint8_t)(m >> 8);
        w32(o + w + 4, crc(o + w + 8, m));
        at += 8u + n, w += 8u + m;
    }
    w32(o + w, crc(o, w));
    return w + 4u;
}
/* the drops' EFFECT, VARY (1344), then what may come in each (1848), at the end of dx, which an FM-1 on 1.0.1 has shorter (1272); `in` its save (its own numbers) */
static uint32_t dx_len(const uint8_t *b)
{
    uint32_t at = 16, i;
    for (i = 0; i < 17u; i++)
        at += 8u + (b[at + 2] | (uint32_t)b[at + 3] << 8);
    return b[at + 2] | (uint32_t)b[at + 3] << 8;
}
static const uint8_t *dx_at(const uint8_t *b)
{
    uint32_t at = 16, i;
    for (i = 0; i < 17u; i++)
        at += 8u + (b[at + 2] | (uint32_t)b[at + 3] << 8);
    return b + at + 8;
}
static uint32_t rt_m(const uint8_t *b, uint32_t drop, uint32_t list) { uint32_t m; memcpy(&m, dx_at(b) + 1344u + 56u * drop + 4u * list, 4); return m; }
static void drops2(const uint8_t *in, uint32_t n)
{
    static uint8_t plain[90000], set[90000], out[90000];
    static const lb_xaddr_t FXP = {3, 8, 10, 0}, AFT = {3, 8, 2, 0}, SND = {3, 8, 6, 0};
    static const lb_pick_t p = {LB_PICK_PIECE, LB_PIECE_DROPS, LB_PIECE_DROPS, 0};
    uint8_t *flash = malloc(lb_flash_size());
    char rep[600];
    lb_xknob_t k;
    lb_diff_t d;
    lb_dlist_t l, was;
    uint32_t m, w, o, i, j;
    int b[2];
    boot_from(0);
    lb_flash_get(flash, lb_flash_size());
    lb_fm1_import(in, n, rep, sizeof rep);   /* (a new one's DROP 3, 7 and 8 have some of it) */
    boot_from(0);
    m = lb_fm1_export_for(in, n, plain, sizeof plain, rep, sizeof rep);
    check(dx_len(in) == 1272u && dx_len(plain) == 1272u, "DROP 2: none set, a save as long as 1.0.1's");
    check(lb_x_pick(FXP, 0, "REVERSE", &k) && lb_x_turn(SND, 2, 5, &k), "DROP 2: an EFFECT, VARY's PITCH");
    w = lb_fm1_export_for(in, n, set, sizeof set, rep, sizeof rep);
    check(w == m + 72u && dx_len(set) == 1344u, "DROP 2: set, they are in it");
    check(rest_of(plain, m, set, w) == 1u << LB_PIECE_DROPS && rest_of(set, w, plain, m) == 1u << LB_PIECE_DROPS, "DROP 2: a difference of the drops', whichever is shorter");
    /* what may come: two kicks, two breaks */
    check(lb_drop_do(LB_DR_KICK, LB_DR_ONLY, 7) && lb_drop_do(LB_DR_KICK, LB_DR_IN, 14), "DROP 2: KICK 7 and 14 may come");
    lb_drop_list(LB_DR_BREAK, &was);
    check(was.n >= 7 && !was.chance && was.lit == 1u, "DROP 2: BREAK's list: SAME, NEXT, the FM-1's");
    b[0] = was.place[2], b[1] = was.place[was.n - 1];
    check(lb_drop_do(LB_DR_BREAK, LB_DR_IN, b[0]) && lb_drop_do(LB_DR_BREAK, LB_DR_IN, b[1]), "DROP 2: two of its breaks may come");
    lb_drop_list(LB_DR_BREAK, &l);
    check(l.chance && l.lit == (4u | 1u << (was.n - 1)), "DROP 2: .. these two");
    w = lb_fm1_export_for(in, n, set, sizeof set, rep, sizeof rep);
    check(w == m + 576u && dx_len(set) == 1848u, "DROP 2: they are in it, as long as VERSION 45's");
    check(rt_m(set, 0, 4) == (1u << 7 | 1u << 14), "DROP 2: the kicks' boxes");
    for (i = j = 0; i < 32u; i++)
        j += rt_m(set, 0, 5) >> i & 1u;
    check(j == 2u && !(rt_m(set, 0, 5) & 3u), "DROP 2: the breaks' boxes, two");
    o = lb_fm1_put(in, n, &p, 1, out, sizeof out, rep, sizeof rep);
    check(o && dx_len(out) == 1848u && !(rest_of(out, o, set, w) >> LB_PIECE_DROPS & 1u), "DROP 2: the drops alone, across");
    o = lb_fm1_export_for(set, w, out, sizeof out, rep, sizeof rep);
    check(o == w && !memcmp(out, set, w), "DROP 2: for an FM-1 that has them: the same twice");
    check(lb_fm1_take(plain, m, &p, 1, rep, sizeof rep) == 1, "DROP 2: 1.0.1's drops taken");
    boot_from(0);
    o = lb_fm1_export_for(in, n, out, sizeof out, rep, sizeof rep);
    check(!rest_of(out, o, plain, m), "DROP 2: .. and nothing of ours on them");
    check(lb_fm1_take(set, w, &p, 1, rep, sizeof rep) == 1, "DROP 2: a newer FM-1's drops taken");
    boot_from(0);
    {
        lb_xknob_t q[4];
        lb_x_read(&FXP, 1, q);
        lb_drop_list(LB_DR_KICK, &l);
        check(!strcmp(q[0].val, "REVERSE") && l.chance && l.lit == (1u << 7 | 1u << 14), "DROP 2: .. EFFECT and the kicks as they were there");
        lb_drop_list(LB_DR_BREAK, &l);
        for (i = 0; i < (uint32_t)l.n; i++)
            if (l.lit >> i & 1u)
                check(l.place[i] == b[0] || l.place[i] == b[1], "DROP 2: .. the same breaks, by their names");
        lb_x_read(&AFT, 1, q);
        check(!strncmp(q[1].val, "RANDOM 2", 8) && !strncmp(q[2].val, "RANDOM 2", 8), "DROP 2: .. the cards say how many");
    }
    /* what came last, the DROP in hand: not a change */
    memcpy(out, set, w);
    for (i = 0; i < 9u; i++)
        memset((uint8_t *)dx_at(out) + 1344u + 56u * i + 40u, 3, 14);
    {
        uint32_t at = (uint32_t)(dx_at(out) - out);
        w32(out + at - 4u, crc(out + at, 1848u));
        w32(out + w - 4u, crc(out, w - 4u));
    }
    check(!lb_fm1_diff(out, w, set, w, &d) && !d.rest, "DROP 2: what came last isn't a difference");
    boot_from(flash);
    free(flash);
}
static uint32_t shorter(const uint8_t *b, uint8_t *o)   /* a backup as LOAF BREAKER 0.9.137 makes one: kfxm, dx, set2 end sooner */
{
    uint32_t at = 16, w = 16, i;
    memcpy(o, b, 16);
    for (i = 0; i < 20u; i++) {
        uint32_t n = b[at + 2] | (uint32_t)b[at + 3] << 8, m = i == 16u ? 3256u : i == 17u ? 772u : i == 19u ? 3800u : n;
        m = m < n ? m : n;
        memcpy(o + w, b + at, 2), memcpy(o + w + 8, b + at + 8, m);
        o[w + 2] = (uint8_t)m, o[w + 3] = (uint8_t)(m >> 8);
        w32(o + w + 4, crc(o + w + 8, m));
        at += 8u + n, w += 8u + m;
    }
    w32(o + w, crc(o, w));
    return w + 4u;
}
/* an FM-1's backup (made in the firmware's simulator: every kind of setting used, five patterns with a KICK and a BREAK of their own,
 * KICK KEYS' banks, SPACE, WAVE, MID EQ and GLUE, MOTEUR 2's kicks; FM1_OWN the same on an FM-1 with two breaks of its own, the
 * sixth's number after them) into the VST and out again: byte for byte fm1_full.bak's, whose FM-1 has none of its own. fm1_full is a
 * 1.0.0's (26 Dec 2026); fm1_own one of before, its ARP still KICK X2, X4, TRI: it comes out as the 1.0.0 makes it, OCTAVE, SMASH, LOW
 * CUT in their place (ovl_order_fix: the two backups' only difference, their sums aside) */
static int trip(const char *file)
{
    static uint8_t in[80000], want[80000], out[80000];
    static char rep[1024];
    static float lr[2 * 441];
    FILE *f = fopen(file, "rb"), *g = fopen("core/fm1_full.bak", "rb");
    uint32_t n = f ? (uint32_t)fread(in, 1, sizeof in, f) : 0u, w = g ? (uint32_t)fread(want, 1, sizeof want, g) : 0u, m, i, d = 0;
    uint8_t *flash = malloc(lb_flash_size());
    int r;
    if (f) fclose(f);
    if (g) fclose(g);
    lb_init(0);
    if (n)
        across(in, n), drops2(in, n);
    r = n ? lb_fm1_import(in, n, rep, sizeof rep) : -1;
    check(r == 0, "an FM-1's backup in");
    printf("     %s\n", rep);
    lb_flash_set(flash, lb_flash_get(flash, lb_flash_size()));   /* (as the plugin: a core booted again with it) */
    lb_init(0);
    for (i = 0; i < 3000; i++) {
        lb_ms(i % 15u == 0u);
        if (i % 10u == 0u)
            lb_audio(lr, 441);
    }
    {
        lb_model_t mo;                   /* (this one has SEL's K1-K4 set) */
        lb_button(LB_SEL, 1);
        for (i = 0; i < 600; i++) lb_ms(i % 15u == 0u);
        lb_model(&mo);
        check(mo.kctx[0] == 2 && mo.kctx[3] == 2 && mo.kname[0][0], "SEL held: K1-K4 SEL's, framed as on the FM-1");
        lb_button(LB_SEL, 0);
        for (i = 0; i < 300; i++) lb_ms(i % 15u == 0u);
    }
    m = lb_fm1_export_for(want, w, out, sizeof out, rep, sizeof rep);   /* (for an FM-1 with no break of its own) */
    for (i = 0; i < m && i < w; i++)
        if (out[i] != want[i] && !(lb_edition() && ((i >= 26998u && i < 27032u) || (i >= 25948u && i < 25952u) || i + 4u >= w)) && d++ < 8)   /* (FLEXOR's own: EFFECTS 2's row, the CUSTOM BLACK's, cleaned, and the sums) */
            printf("     byte %u: %u, %u before\n", i, out[i], want[i]);
    check(m == w && !d, "and out: nothing lost, nothing moved");
    printf("     %s\n", rep);
    {                                    /* (28 Dec 2026) out for the very FM-1 it came from, in and out again: the same, its own breaks' keys kept */
        static uint8_t two[80000];
        uint32_t m2;
        m = lb_fm1_export_for(in, n, out, sizeof out, rep, sizeof rep);
        printf("     %s\n", rep);
        r = lb_fm1_import(out, m, rep, sizeof rep);
        lb_flash_set(flash, lb_flash_get(flash, lb_flash_size()));
        lb_init(0);
        for (i = 0; i < 1500; i++)
            lb_ms(i % 15u == 0u);
        m2 = lb_fm1_export_for(in, n, two, sizeof two, rep, sizeof rep);
        check(m && !r && m2 == m && !memcmp(two, out, m) && lb_fm1_edition(out, m) == lb_fm1_edition(in, n), "for the FM-1 it came from: the same twice, its firmware's numbers");
        /* (29 Dec 2026) the same FM-1 on 0.9.137, its save shorter (its own lengths): its breaks' names are still read, still there */
        lb_diff_t d;
        {                                /* (30 Dec 2026) the same FM-1 on a newer firmware: all of its save back, what isn't known here with it */
            static uint8_t nw[80000], bk[80000];
            const uint32_t l = longer(out, nw);
            r = lb_fm1_import(nw, l, rep, sizeof rep);
            lb_flash_set(flash, lb_flash_get(flash, lb_flash_size()));
            lb_init(0);
            for (i = 0; i < 1500; i++)
                lb_ms(i % 15u == 0u);
            m2 = lb_fm1_export_for(nw, l, bk, sizeof bk, rep, sizeof rep);
            check(!r && m2 == l && !memcmp(bk, nw, l), "for an FM-1 on a newer firmware: nothing of it lost, a drop's RANDOM break still RANDOM");
        }
        m = n, n = shorter(in, two);
        check(lb_fm1_diff(in, m, two, n, &d) == 0 && !d.pat[0] && !d.pat[1] && !d.rest, "for an FM-1 on 0.9.137: the same backup, its patterns and settings the same");
        m = lb_fm1_export_for(two, n, out, sizeof out, rep, sizeof rep);
        check(m && !memcmp(klab(two) + 3619, klab(out) + 3619, 99) && klab(two)[3619] == 0xD5u, "for an FM-1 on 0.9.137: its own breaks known, kept");
    }
    return bad != 0;
}
/* (25 Dec 2026) a new FM-1's twenty kicks in words, and a white key's four settings: those of HOME's tab shown, as with it held on the FM-1 */
static void words(void)
{
    static const char *const W[20] = {"909", "909 DRIVE", "TECHNO", "ROTTERDAM", "EARLY HC", "INDUSTRIAL", "TERROR", "SPINE", "GABBER",
                                      "MILLENNIUM", "DOOMCORE", "LOW + HARD", "808 + FILTH", "TERROR + SOLID", "GRIT + HARD", "REESE + HARD",
                                      "MOTOR + HAVEN", "GROWL + HARD", "GRAVEL + SOLID", "DEEP + HARD"};
    static lb_list_t l;
    lb_keyknobs_t a, b;
    lb_model_t m;
    int i, ok = 1, n = 0;
    lb_fm1_list(0, 0, &l);
    for (i = 0; i < 20; i++)
        n += !strcmp(l.kick[i], W[i]);
    lb_model(&m);
    if (n != 20 || strcmp(m.kpre, W[3]))
        printf("     %d of 20 named, the one playing %s\n", n, m.kpre);
    check(n == 20 && !strcmp(m.kpre, W[3]), "a new FM-1's kicks in words: the built-in ones, then MAKE's BASE + DIRT");
    home();
    lb_key_knobs(0, 1, &a);
    ok &= !strcmp(a.fn, "KEY 2") && !strcmp(a.name[0], "LENGTH") && a.n == 4;
    lb_turn(LB_SELECT, 1);
    run(150);
    lb_key_knobs(0, 1, &a);
    lb_key_knobs(0, 15, &b);
    ok &= !strcmp(a.fn, "RHYTHM 2") && !a.n && !strcmp(b.fn, "KEY 16") && b.n > 1;
    if (!ok)
        printf("     KICKS: %s %d, %s %s\n", a.fn, a.n, b.fn, b.name[0]);
    check(ok, "a white key's settings: its slice on PERFORM, TIMING and REPEAT on KICKS' sixteenth");
    home();
}
/* (ABI 36) two backups of an FM-1 piece by piece: what is not the same is told, and nothing else */
static __attribute__((noinline)) void dirty(int v) { volatile uint8_t d[60000]; int i; for (i = 0; i < (int)sizeof d; i++) d[i] = (uint8_t)v; }
static void pieces(void)
{
    static uint8_t a[90000], b[90000], blob[4096];
    char rep[600];
    lb_diff_t d;
    lb_pick_t p = {LB_PICK_PATTERN, 0, 39, 0};
    uint8_t to = 4;
    uint32_t n = lb_fm1_export(a, sizeof a, rep, sizeof rep), m;
    check(n && lb_fm1_diff(a, n, a, n, &d) == 0 && !d.kick && !d.pat[0] && !d.pat[1] && !d.rest, "pieces: a backup is itself");
    {   /* (the block's holes used to keep what the stack held: the same kick was not the same file twice) */
        static uint8_t again[4096];
        int k, img, same = 1;
        for (img = 0; img < 2; img++)
            for (k = 0; k < 20; k++) {
                dirty(0x55), lb_kick_read(img ? a : 0, img ? n : 0, k, blob);
                dirty(0xAA), lb_kick_read(img ? a : 0, img ? n : 0, k, again);
                same = same && !memcmp(blob, again, lb_kick_size());
            }
        check(same, "pieces: a kick read twice is the same block, byte for byte");
    }
    lb_kick_read(a, n, 2, blob);
    m = lb_fm1_put_kicks(a, n, blob, &to, 1, b, sizeof b);
    check(m && lb_fm1_diff(a, n, b, m, &d) == 0 && d.kick == 1u << 4 && !d.pat[0] && !d.pat[1] && !d.rest, "pieces: another kick on K5, K5 alone");
    m = lb_fm1_put(a, n, &p, 1, b, sizeof b, rep, sizeof rep);
    check(m && lb_fm1_diff(a, n, b, m, &d) == 0 && !d.kick && !d.pat[0] && d.pat[1] == 1u << 7 && !d.rest, "pieces: P1 on P40, P40 alone");
    {                                    /* (29 Dec 2026) an FM-1 whose P40 has a KICK of its own, a VST without any: it was said the same, and a SEND ALL took it away unsaid */
        static uint8_t c[90000];
        uint32_t k;
        lb_pat_own(39, 0, 5);
        m = lb_fm1_export(b, sizeof b, rep, sizeof rep);
        lb_pat_own(39, 0, 0);
        k = lb_fm1_export_for(b, m, c, sizeof c, rep, sizeof rep);
        check(k && lb_fm1_diff(b, m, c, k, &d) == 0 && !d.kick && !d.pat[0] && d.pat[1] == 1u << 7 && !d.rest, "pieces: P40's own KICK, the FM-1's alone, P40 told");
    }
    lb_tempo(3);
    run(100);
    m = lb_fm1_export(b, sizeof b, rep, sizeof rep);
    check(m && lb_fm1_diff(a, n, b, m, &d) == 0 && !d.kick && !d.pat[0] && !d.pat[1] && d.rest == 1u, "pieces: the tempo, the settings alone");
    lb_tempo(-3);
    run(100);
    {                                    /* (29 Dec 2026) another pattern in hand (past the group's 16 too), another kick: nothing of it has changed */
        const int was = lb_get(7), kick = lb_get(6);
        const lb_xaddr_t kad = {1, 64, 0, 0};
        static float lr[2 * 441];
        lb_model_t mo;
        static uint8_t c[90000];
        uint32_t k;
        int at[2], w;
        for (w = 0; w < 1000; w++)       /* (what the tests before asked for has come in) */
            run(10), lb_audio(lr, 441);
        k = lb_fm1_export(c, sizeof c, rep, sizeof rep);
        lb_step(5, 33, 0, 0, 0);
        for (w = 0, lb_model(&mo); w < 2000 && (w < 20 || mo.pat_state); w++)   /* (playing, it is only asked until the loop's end) */
            run(10), lb_audio(lr, 441), lb_model(&mo);
        at[0] = lb_get(7);
        m = lb_fm1_export(b, sizeof b, rep, sizeof rep);
        check(at[0] == 33 && mo.pat_state == 0 && was != 33 && m && lb_fm1_diff(c, k, b, m, &d) == 0 && !d.kick && !d.pat[0] && !d.pat[1] && !d.rest, "pieces: P34 in hand, nothing has changed");
        lb_x_turn(kad, 6, kick < 10 ? 7 : -7, 0), run(200), at[1] = lb_get(6);
        m = lb_fm1_export(b, sizeof b, rep, sizeof rep);
        check(at[1] == kick + (kick < 10 ? 7 : -7) && m && lb_fm1_diff(c, k, b, m, &d) == 0 && !d.kick && !d.pat[0] && !d.pat[1] && !d.rest, "pieces: another kick in hand, nothing has changed");
        lb_x_turn(kad, 6, kick < 10 ? -7 : 7, 0), lb_step(5, was, 0, 0, 0), run(200);
        for (w = 0, lb_model(&mo); w < 2000 && (w < 20 || mo.pat_state); w++)
            run(10), lb_audio(lr, 441), lb_model(&mo);
    }
    b[1000] ^= 1u;
    check(lb_fm1_diff(a, n, b, m, &d) == 2 && lb_fm1_diff(blob, 200, a, n, &d) == 1, "pieces: a damaged one, not one");
}
int main(int argc, char **argv)          /* coretest: the core; coretest core/fm1_full.bak: that backup in and out */
{
    lb_part_t p[32], q[32];
    lb_model_t a, b;
    lb_seq_t s;
    int n, i;
    if (argc > 1)
        return trip(argv[1]);
    lb_init(5000);
    run(200);
    words();
    tap(LB_PLAY);
    run(300);
    {
        int was = lb_playing();
        printf("playing at the start: %d\n", was);
    }
    tap(LB_EDIT);
    run(200);
    lb_turn(LB_SELECT, 1);               /* (EDIT opens on the KICK's PRESET; ATTACK next: HIT, PUNCH) */
    run(200);
    lb_model(&a);
    n = lb_scan(p, 32);
    check(n >= 2, "the KICK's ATTACK: its parts scanned");
    lb_model(&b);
    check(!strcmp(a.part, b.part) && !memcmp(a.kval, b.kval, sizeof a.kval), "the page as it was after the scan");
    for (i = 0; i < n; i++)
        if (!strcmp(p[i].part, "PUNCH"))
            break;
    check(i < n, "PUNCH found");
    check(lb_options(i, 0, &o) > 10 && !o.wrap, "PUNCH LEVEL: its values");
    lb_model(&b);
    check(!memcmp(a.kval, b.kval, sizeof a.kval), "the page as it was after the values");
    check(lb_set(i, 0, 999) > 0, "PUNCH LEVEL to its end");
    lb_scan(q, 32);
    check(!strcmp(q[i].kval[0], "100%"), "PUNCH LEVEL 100%");
    check(lb_set(i, 0, 1) == 0, "nothing past the end");
    tap(LB_SEQ);
    run(200);
    check(lb_step(1, 0, 0, 0, 0) == 1, "a kick step on");
    run(30);
    lb_seq(&s);
    check(s.mask[0][0] & 1, "the kick's step 1 on");
    lb_step(1, 2, 2, 0, 0);              /* (ABI 17) a hat step on, then open: OH */
    lb_step(2, 2, 2, 0, 1);
    lb_seq(&s);
    check(s.mask[2][0] >> 2 & 1 && s.hopen[2] && !s.hopen[3], "a hat step open (OH), the next closed");
    lb_step(2, 2, 2, 0, -1);
    lb_seq(&s);
    check(!s.hopen[2], "the hat step closed again (HH)");
    run(500);
    lb_model(&b);
    check(!strcmp(b.dom, "PATTERN"), "still on PATTERN, still answering");
    {                                    /* the pick and the library: an FM-1 backup (the VST's own, exported), a kick into
                                          * it, heard, the rest as it was */
        static uint8_t img[200000], out[200000], blob[8192];
        static float lr[2 * 22050];
        char rep[512];
        lb_list_t l0, l1;
        lb_pick_t pk = { LB_PICK_KICK, 6, 2, 0 };
        uint32_t m = lb_fm1_export(img, sizeof img, rep, sizeof rep), m2;
        check(m > 0 && lb_fm1_list(img, m, &l0) == 0, "a backup listed");
        m2 = lb_fm1_put(img, m, &pk, 1, out, sizeof out, rep, sizeof rep);
        check(m2 > 0 && lb_fm1_list(out, m2, &l1) == 0 && !strcmp(l1.kick[2], l0.kick[6]) && !strcmp(l1.kick[3], l0.kick[3]),
              "K7 into its K3, K4 as it was");
        check(lb_kick_size() <= sizeof blob && lb_kick_read(out, m2, 2, blob), "a kick as a blob");
        lb_model(&a);
        check(lb_kick_render(blob, lr, 22050) == 22050, "a kick heard");
        {
            double e = 0;
            for (i = 0; i < 2 * 22050; i++) e += (double)lr[i] * lr[i];
            check(e > 1.0, "it sounds");
        }
        lb_model(&b);
        check(!strcmp(a.dom, b.dom) && !memcmp(a.kval, b.kval, sizeof a.kval), "the VST as it was after hearing it");
        {                                /* (0.9.82: a kick's PRE EQ and SUB SPLIT, the blob's last 16 bytes, carried into
                                          * an FM-1 image and read back; an older blob, without them: off) */
            static uint8_t b2[8192], img2[200000];
            const uint32_t ks = lb_kick_size(), px = ks - 54u - KTAIL;   /* (then WRECK 4, the POST settings 23, the codes'
                                          * bits 4, the wavetable 4, to a 4 bytes' end) */
            uint8_t to = 4;
            uint32_t m3;
            memcpy(b2, blob, ks);
            b2[px + 7] = 17;             /* (X FREQ: 120 Hz) */
            b2[px + 0] = 6;              /* (PRE EQ LOW +6 dB) */
            m3 = lb_fm1_put_kicks(out, m2, b2, &to, 1, img2, sizeof img2);
            check(m3 > 0 && lb_kick_read(img2, m3, 4, blob) && blob[px + 7] == 17 && blob[px] == 6,
                  "a kick's PRE EQ and SUB SPLIT into an FM-1 image and back");
            b2[4] = (uint8_t)(px - 6u), b2[5] = (uint8_t)((px - 6u) >> 8), b2[6] = b2[7] = 0;   /* (as an older blob: shorter) */
            m3 = lb_fm1_put_kicks(out, m2, b2, &to, 1, img2, sizeof img2);
            check(m3 > 0 && lb_kick_read(img2, m3, 4, blob) && blob[px + 7] == 0 && blob[px] == 0,
                  "an older kick file read, its PRE EQ and SUB SPLIT off");
            memcpy(b2, blob, ks);        /* (5 Dec 2026: set2's WRECK, HARMONICS, MB DRIVE, DRIVE ENV with the kick) */
            b2[px + 16] = 3, b2[px + 17] = 60;   /* (WRECK SUB, AMOUNT 60) */
            b2[px + 20 + 13] = 40;       /* (HARMONICS 2ND +40) */
            b2[px + 20 + 9] = 70;        /* (MB DRIVE LOW 70) */
            m3 = lb_fm1_put_kicks(out, m2, b2, &to, 1, img2, sizeof img2);
            check(m3 > 0 && lb_kick_read(img2, m3, 4, blob) && blob[px + 16] == 3 && blob[px + 17] == 60 &&
                  blob[px + 33] == 40 && blob[px + 29] == 70, "a kick's WRECK, HARMONICS, MB DRIVE into an FM-1 image and back");
            b2[4] = (uint8_t)(px + 8u), b2[5] = (uint8_t)((px + 8u) >> 8), b2[6] = b2[7] = 0;   /* (a blob before them) */
            m3 = lb_fm1_put_kicks(out, m2, b2, &to, 1, img2, sizeof img2);
            check(m3 > 0 && lb_kick_read(img2, m3, 4, blob) && blob[px + 16] == 0 && blob[px + 33] == 0,
                  "an older kick file read, its WRECK and the rest off");
            memcpy(b2, blob, ks);        /* (9 Dec 2026, 0.9.129: DISTO's wavetable with the kick) */
            b2[px + 47] = 35, b2[px + 48] = 0xD2, b2[px + 49] = (uint8_t)(int8_t)-20;   /* (its pos, tag, scan after the codes'
                                          * bits: FOLD 3.5, SCAN -20) */
            b2[px + 16] = 3;             /* (WRECK SUB) */
            m3 = lb_fm1_put_kicks(out, m2, b2, &to, 1, img2, sizeof img2);
            check(m3 > 0 && lb_kick_read(img2, m3, 4, blob) && blob[px + 47] == 35 && blob[px + 48] == 0xD2 &&
                  (int8_t)blob[px + 49] == -20, "a kick's wavetable into an FM-1 image and back");
            b2[4] = (uint8_t)(ks - KTAIL - 12u), b2[5] = (uint8_t)((ks - KTAIL - 12u) >> 8), b2[6] = b2[7] = 0;   /* (a blob before it) */
            m3 = lb_fm1_put_kicks(out, m2, b2, &to, 1, img2, sizeof img2);
            check(m3 > 0 && lb_kick_read(img2, m3, 4, blob) && blob[px + 48] == 0 && blob[px + 16] == 3,
                  "an older kick file read, its wavetable untagged, the rest kept");
            memcpy(b2, blob, ks);        /* (23 Dec 2026: the MID EQ, GLUE, MOTEUR 2's settings with the kick) */
            b2[4] = (uint8_t)(ks - 8u), b2[5] = (uint8_t)((ks - 8u) >> 8);
            for (i = 0; i < (int)KTAIL; i++) b2[px + 51 + i] = (uint8_t)(1 + i);
            m3 = lb_fm1_put_kicks(out, m2, b2, &to, 1, img2, sizeof img2);
            check(m3 > 0 && lb_kick_read(img2, m3, 4, blob) && !memcmp(blob + px + 51, b2 + px + 51, KTAIL),
                  "a kick's MID EQ, GLUE and MOTEUR 2 settings into an FM-1 image and back");
            check(m3 > 0 && lb_kick_read(img2, m3, 5, blob) && !blob[px + 51] && !blob[px + 90], "the next kick without them");
            b2[4] = (uint8_t)(ks - 8u - KTAIL), b2[5] = (uint8_t)((ks - 8u - KTAIL) >> 8);   /* (a blob before them) */
            m3 = lb_fm1_put_kicks(out, m2, b2, &to, 1, img2, sizeof img2);
            check(m3 > 0 && lb_kick_read(img2, m3, 4, blob) && !blob[px + 51] && !blob[px + 67] && blob[px + 48] == b2[px + 48],
                  "an older kick file read, without them, its wavetable kept");
            {                            /* (the VST's own kick 20 on a wavetable, exported as an FM-1 image: there) */
                static uint8_t img3[200000];
                char rp[256];
                uint8_t t19 = 19;
                uint32_t m4;
                memcpy(b2, blob, ks);
                b2[px + 47] = 52, b2[px + 48] = 0xD1, b2[px + 49] = 10;   /* (FAT 5.2, SCAN 10) */
                check(lb_vst_put_kicks(b2, &t19, 1) == 1, "a kick on a wavetable into the VST");
                m4 = lb_fm1_export(img3, sizeof img3, rp, sizeof rp);
                check(m4 > 0 && lb_kick_read(img3, m4, 19, blob) && blob[px + 47] == 52 && blob[px + 48] == 0xD1 &&
                      blob[px + 49] == 10, "the VST's wavetable in its FM-1 backup");
            }
        }
    }
    {                                    /* the song: a track read, an item added, read back */
        lb_track_t t0, t1;
        int n = 0;
        lb_track(1, &t0);
        t0.it[0] = 5, t0.rep[0] = 3, t0.it[1] = 0;
        lb_track_write(&t0);
        lb_track(1, &t1);
        while (n < 32 && t1.it[n]) n++;
        check(n == 1 && t1.it[0] == 5 && t1.rep[0] == 3, "a track written and read back");
    }
    {                                    /* the pictures: the kick drawn, its wave crossing zero; a drum; the break */
        static float o[1000 * 5], mm[400 * 2];
        int i, cross = 0;
        float pk = 0.0f;
        const uint32_t s0 = lb_pic_sig(0);
        check(lb_pic(0, 1000, 400, o) == 1000, "the kick's picture: 1000 columns");
        for (i = 1; i < 1000; i++) {
            cross += (o[5 * i] > 0.0f) != (o[5 * (i - 1)] > 0.0f);
            pk = o[5 * i + 4] > pk ? o[5 * i + 4] : pk;
        }
        check(cross > 10 && pk > 0.3f, "the kick's picture: its cycles, its level");
        check(lb_pic_sig(0) == s0, "the kick's signature still while nothing changes");
        pk = 0.0f;
        lb_pic(1, 500, 400, o);
        for (i = 0; i < 500; i++) pk = o[5 * i + 4] > pk ? o[5 * i + 4] : pk;
        check(pk > 0.1f, "the snare's picture");
        check(lb_wave_mm(mm, 400) == 400 && mm[1] >= mm[0], "the break's min / max");
    }
    {                                    /* the lights, for the FM-1 as the controller: as the firmware gave them (the
                                          * page's buttons lit, the keys glowing at rest) */
        uint32_t l[6];
        lb_lights(l);
        check(l[0] != 0u && (l[2] | l[3] | l[4]) != 0u && l[5] <= 2u, "the lights");
    }
    {                                    /* a key's own settings (lb_key_knobs): a white key's PITCH turned, KIL's LATCH */
        lb_keyknobs_t kk;
        int ok = lb_key_knobs(0, 0, &kk) && kk.n == 4 && !strcmp(kk.name[1], "PITCH"), kil = -1;
        char was[20];
        strcpy(was, kk.val[1]);
        lb_key_knob_turn(0, 0, 1, 2);
        lb_key_knobs(0, 0, &kk);
        printf("     white key 1: PITCH %s -> %s\n", was, kk.val[1]);
        ok = ok && strcmp(was, kk.val[1]) != 0;
        lb_key_knob_turn(0, 0, 1, -2);
        for (i = 0; i < 12; i++)
            if (lb_key_knobs(1, i, &kk) && !strcmp(kk.fn, "KICKS OFF")) kil = i;
        if (kil >= 0) {
            lb_key_knobs(1, kil, &kk);
            strcpy(was, kk.val[0]);
            lb_key_knob_turn(1, kil, 0, strcmp(was, "ON") ? 1 : -1);
            lb_key_knobs(1, kil, &kk);
            printf("     KIL (black %d): %s %s -> %s\n", kil + 1, kk.name[0], was, kk.val[0]);
            ok = ok && !strcmp(kk.name[0], "LATCH") && strcmp(was, kk.val[0]) != 0;
            lb_key_knob_turn(1, kil, 0, strcmp(was, "ON") ? -1 : 1);
        } else
            printf("     (no KIL key in this layout)\n");
        check(ok, "a key's settings read and turned (white key, KIL's LATCH)");
    }
    {                                    /* the FM-1 playing the VST: SEQ's white keys the slices (lb_ctl_keys), heard */
        static float lr[2 * 64];
        lb_model_t m;
        int k0 = lb_key_index(0, 2), t;
        float pk[2] = {0.0f, 0.0f};
        for (t = 0; t < 3; t++) {        /* (SEQ until PATTERN shows: SEQ again on its page goes HOME) */
            lb_model(&m);
            if (!strcmp(m.dom, "PATTERN")) break;
            lb_button(LB_SEQ, 1); for (i = 0; i < 40; i++) lb_ms(i % 15 == 0);
            lb_button(LB_SEQ, 0); for (i = 0; i < 200; i++) { lb_ms(i % 15 == 0); lb_audio(lr, 44); }
        }
        lb_model(&m);
        for (t = 0; t < 2; t++) {
            int r;
            lb_ctl_keys(t);
            for (r = 0; r < (t ? 1 : 2); r++) {   /* (the page's: twice, its step back as it was) */
                lb_key(k0, 1, 100);
                for (i = 0; i < 100; i++) {
                    lb_ms(i % 15 == 0);
                    lb_audio(lr, 44);
                    for (int j = 0; j < 88; j++) { float a = lr[j] < 0 ? -lr[j] : lr[j]; if (a > pk[t]) pk[t] = a; }
                }
                lb_key(k0, 0, 0);
                for (i = 0; i < 300; i++) { lb_ms(i % 15 == 0); lb_audio(lr, 44); }
            }
        }
        lb_ctl_keys(0);
        lb_button(LB_HOME, 1); for (i = 0; i < 40; i++) lb_ms(i % 15 == 0);
        lb_button(LB_HOME, 0); for (i = 0; i < 100; i++) lb_ms(i % 15 == 0);
        printf("     %s (%s, playing %d): key 3 held, the page's peak %.3f, the FM-1's %.3f\n", m.dom, m.part, m.playing, pk[0], pk[1]);
        check(!strcmp(m.dom, "PATTERN") && pk[1] > 0.05f, "the FM-1's white keys the slices on SEQ (on a drum lane the page's are silent: steps)");
    }
    {                                    /* the FM-1's SELECT (lb_turn_hw) the tempo on HOME, the VST's (lb_turn) never */
        lb_model_t m;
        float b0, b1, b2;
        for (i = 0; i < 3; i++) {
            lb_model(&m);
            if (!strcmp(m.dom, "LIVE")) break;
            lb_button(LB_HOME, 1); lb_ms(1); lb_button(LB_HOME, 0);
            for (int j = 0; j < 40; j++) lb_ms(j % 15 == 0);
        }
        lb_model(&m); b0 = m.bpm;
        lb_turn_hw(LB_SELECT, 2);
        for (i = 0; i < 40; i++) lb_ms(i % 15 == 0);
        lb_model(&m); b1 = m.bpm;
        lb_turn(LB_SELECT, 1);
        for (i = 0; i < 40; i++) lb_ms(i % 15 == 0);
        lb_model(&m); b2 = m.bpm;
        lb_turn(LB_SELECT, -1);
        for (i = 0; i < 40; i++) lb_ms(i % 15 == 0);
        lb_tempo(-2);
        printf("     tempo %.1f, FM-1 SELECT +2: %.1f, VST SELECT +1: %.1f (%s)\n", (double) b0, (double) b1, (double) b2, m.dom);
        check(b1 > b0 + 1.5f && b1 < b0 + 2.5f && b2 == b1, "the FM-1's SELECT the tempo, the VST's not");
    }
    {                                    /* (ABI 19) the host's tempo, stopped, with SYNC on: the core's at once; SYNC off:
                                          * its own again kept */
        lb_model_t m;
        float h1, h2;
        lb_sync(1);
        lb_host_tempo(141.5f);
        for (i = 0; i < 20; i++) lb_ms(i % 15 == 0);
        lb_model(&m); h1 = m.bpm;
        lb_host_tempo(97.25f);
        for (i = 0; i < 20; i++) lb_ms(i % 15 == 0);
        lb_model(&m); h2 = m.bpm;
        lb_host_tempo(0.0f);
        printf("     host 141.5: %.2f, host 97.25: %.2f\n", (double) h1, (double) h2);
        check(h1 > 141.4f && h1 < 141.6f && h2 > 97.19f && h2 < 97.31f, "the host's tempo followed, stopped, exactly");
    }
    {                                    /* (ABI 20) the macros' knob functions: DRIVE and BRK FLT set and read back */
        char nm[32];
        int fd = -1, fb = -1;
        for (i = 0; i < lb_sk_n(); i++) {
            lb_sk_name(i, nm, sizeof nm);
            if (!strcmp(nm, "DRIVE")) fd = i;
            if (!strcmp(nm, "BRK FLT")) fb = i;
        }
        lb_sk_set(fd, 0.7f);
        lb_sk_set(fb, 0.25f);
        for (i = 0; i < 20; i++) lb_ms(i % 15 == 0);
        printf("     %d functions; DRIVE 0.7: %.3f, BRK FLT 0.25: %.3f\n", lb_sk_n(), (double) lb_sk_get(fd), (double) lb_sk_get(fb));
        check(fd >= 0 && fb >= 0 && lb_sk_get(fd) > 0.67f && lb_sk_get(fd) < 0.73f && lb_sk_get(fb) > 0.23f && lb_sk_get(fb) < 0.27f,
              "the macros' functions set and read back");
        lb_sk_set(fb, 0.5f);
    }
    {                                    /* (ABI 21) KICK, DRUMS, BREAK as outputs: each heard while the pattern plays */
        static float lr[2 * 256], st[3 * 256];
        double e[4] = { 0, 0, 0, 0 };
        int k;
        if (!lb_playing()) tap(LB_PLAY);
        for (i = 0; i < 400; i++) {      /* (~2.3 s) */
            lb_ms(i % 15 == 0);
            lb_audio_ex(lr, st, 256);
            for (k = 0; k < 256; k++) {
                e[0] += (double) (st[3 * k] * st[3 * k]);
                e[1] += (double) (st[3 * k + 1] * st[3 * k + 1]);
                e[2] += (double) (st[3 * k + 2] * st[3 * k + 2]);
                e[3] += (double) (lr[2 * k] * lr[2 * k]);
            }
            if (i == 100) lb_drum_hit(1);
            if (i == 200) lb_drum_hit(0);
        }
        printf("     energy: kick %.2f drums %.2f break %.2f main %.2f\n", e[0], e[1], e[2], e[3]);
        check(e[0] > 1.0 && e[1] > 0.01 && e[2] > 1.0 && e[3] > 1.0, "the KICK, DRUMS and BREAK outputs each heard");
    }
    {                                    /* (ABI 22) the K1-K4 bar's contexts: SEL held, its functions framed (2) */
        lb_model_t m;
        lb_button(LB_SEL, 1);
        for (i = 0; i < 600; i++) lb_ms(i % 15 == 0);
        lb_model(&m);
        check(m.kctx[0] == 0 && m.kctx[3] == 0 && m.kname[0][0], "SEL held on a new machine: SEL's K1-K4 empty, the page's own there");   /* (firmware 1.0.0; ones set: trip) */
        lb_button(LB_SEL, 0);
        for (i = 0; i < 100; i++) lb_ms(i % 15 == 0);
    }
    {                                    /* (ABI 22) HOME > BRK SEQ: a step put through its own code, read back */
        static lb_bseq_t q;
        lb_bseq(&q);
        int was = q.st[1][4];
        check(q.n[0] >= 1 && q.n[4] >= 1 && q.fxn > 10, "BRK SEQ read: its lanes and the FX row's effects");
        check(lb_bseq_edit(1, 1, 4) == 1, "BRK SEQ: a snare step toggled");
        lb_bseq(&q);
        check(q.st[1][4] == !was, "BRK SEQ: the step as toggled");
        lb_bseq_edit(1, 1, 4);
        {                                /* (26 Dec 2026, the firmware's VERSION 12: the ready ones first, the empty ones and empty chains passed) */
            lb_model_t m;
            char bp0[16];
            int left = 0;
            lb_bseq_edit(2, 1, 0);
            run(60);
            lb_model(&m);
            memcpy(bp0, m.bp, sizeof bp0);
            for (i = 0; i < 80; i++) {
                lb_bseq_edit(2, 1, 0);
                run(60);
                lb_model(&m);
                left += !strncmp(m.bp, "B8", 2);
                if (!strcmp(m.bp, bp0))
                    break;
            }
            check(i > 30 && i < 60 && !left, "BRK SEQ's wheel: round in one go, the empty chains passed");
            for (i = 0; i < 80 && strncmp(m.bp, "AMEN", 4); i++) {
                lb_bseq_edit(2, 1, 0);
                run(60);
                lb_model(&m);
            }
            lb_bseq_edit(2, -1, 0);
            run(60);
            lb_model(&m);
            check(!strncmp(m.bp, "BP2", 3), "off its page: THE BREAK passed too, AMEN the first, the first empty BP the last");
        }
    }
    {                                    /* (ABI 23) the pages' views: the black keys, ARP, MOTION, CHAOS */
        static lb_view_t v;
        int f0;
        lb_view(1, &v);
        check(v.nf >= 48 && v.grid[0] == 0 && v.grid[47] == -2 && !strcmp(v.fname[38], "HRM") && !strcmp(v.fam[0], "BREAK"),
              "VIEW: black keys' functions and grid");
        f0 = v.bk_fn[0][0];
        check(lb_view_edit(1, 2, 0, 0, 38) == 1, "VIEW: key 1 given HRM");
        lb_view(1, &v);
        check(v.bk_fn[0][0] == 38 && v.bk_preset == 2, "VIEW: key 1 HRM, the layout CUSTOM");
        lb_view_edit(1, 2, 0, 1, 12);
        lb_view(1, &v);
        check(v.bk_fn[1][0] == 12, "VIEW: key 1 with SEL KIL");
        lb_view_edit(1, 2, 0, 1, -1);
        {                                /* (the firmware's NTE, 8 Dec 2026: two keys, each its own NOTE) */
            int nte = -1, j;
            for (j = 0; j < v.nf; j++) if (!strcmp(v.fname[j], "NTE")) nte = j;
            check(nte >= 0 && lb_view_edit(1, 2, 0, 0, nte) == 1 && lb_view_edit(1, 2, 1, 0, nte) == 1, "VIEW: keys 1 and 2 given NTE");
            {
                lb_keyknobs_t a, b;
                lb_key_knob_turn(1, 1, 0, 5);
                lb_key_knobs(1, 0, &a);
                lb_key_knobs(1, 1, &b);
                check(!strcmp(a.name[0], "NOTE") && strcmp(a.val[0], b.val[0]), "NTE: each key its own NOTE in the key panel");
                lb_key_knob_turn(1, 1, 0, -5);
            }
            lb_view_edit(1, 2, 1, 0, v.bk_fn[0][1]);
        }
        lb_view_edit(1, 2, 0, 0, f0);
        lb_view(2, &v);
        check(v.ar_name[0][0] && v.ar_amt[0] >= 0, "VIEW: ARP's effects");
        lb_view(3, &v);
        check(v.mo_kindname[0] != 0, "VIEW: MOTION");
        lb_view(4, &v);
        check(v.nsl > 0, "VIEW: CHAOS, the break's slices");
        lb_view(5, &v);
        check(v.sp_a[0] != 0, "VIEW: SPLIT, the break A");
        {                                /* (ABI 28: DISPO, the grid, B's level) */
            int d0 = v.sp_disp;
            unsigned m0;
            lb_view_edit(5, 1, 4, 1, 0);
            lb_view(5, &v);
            check(v.sp_disp == (d0 + 1) % 11 && v.sp_dname[0], "VIEW: SPLIT, DISPO turned");
            m0 = v.sp_mask;
            lb_view_edit(5, 2, 3, 0, 0);
            lb_view(5, &v);
            check(v.sp_disp == 10 && (v.sp_mask ^ m0) == 8u, "VIEW: SPLIT, a 16th of the grid");
            lb_view_edit(5, 1, 6, -5, 0);
            lb_view(5, &v);
            check(v.sp_lvl == 90, "VIEW: SPLIT, B LEVEL");
            lb_view_edit(5, 1, 6, 5, 0);
            lb_view_edit(5, 1, 4, -1, 0);   /* (back to where it was but the grid: DISPO GRID's neighbour) */
        }
        lb_view(6, &v);
        check(v.dr_k[0][0][0][0] != 0 && v.dr_k[1][0][0][0] != 0, "VIEW: DROP / BUILD, their knobs");
        lb_view(7, &v);
        check(v.stp_n >= 16 && v.nsl > 0, "VIEW: STEP, the steps");
        {
            if (lb_playing())                /* (playing: STEP writes nothing, as on the FM-1) */
                check(lb_view_edit(7, 2, 2, 0, 0) == 0, "VIEW: STEP, nothing written while playing");
            else {
                check(lb_view_edit(7, 1, 0, 0, 0) == 1 && lb_view_edit(7, 2, 2, 0, 0) == 1, "VIEW: STEP, slice 3 written on step 1");
                lb_view(7, &v);
                check(v.stp_v[0] == 4 && v.stp_cur == 1, "VIEW: STEP, step 1 slice 3, the next step framed");
            }
        }
    }
    {                                    /* (ABI 26) mode X: settings by address, the page shown untouched */
        static lb_xpart_t xp[64];
        static lb_opts_t xo;
        lb_xknob_t k[4], a;
        lb_model_t m0, m1;
        lb_xaddr_t sub = {1, 1, 0, 0}, dp = {1, 16, 0, 0}, bm = {3, 5, 5, 0};
        int i;
        char was[20];
        lb_model(&m0);
        check(lb_x_parts(0, xp, 64) > 30, "X: the kick's parts");
        check(lb_x_parts(1, xp, 64) >= 10, "X: the snare's pages");
        check(lb_x_read(&sub, 1, k) == 1 && !strcmp(k[1].name, "PITCH"), "X: SUB's PITCH read");
        snprintf(was, sizeof was, "%s", k[1].val);
        check(lb_x_step(sub, 1, 2, &a) == 2 && strcmp(a.val, was), "X: SUB's PITCH two values on");
        lb_x_step(sub, 1, -2, &a);
        check(!strcmp(a.val, was), "X: and back");
        check(lb_x_options(dp, 1, &xo) >= 5 && !strcmp(xo.v[0], "FOLD"), "X: D+ TYPE's values");
        check(lb_x_read(&bm, 1, k) == 1 && !strcmp(k[1].name, "SNARE"), "X: MIX › BRK MIX");
        {   /* (0.9.129) DISTO's wavetable: the part WT read by its address, its curve through lb_wt */
            lb_xaddr_t wv = {1, 46, 0, 0};
            float y[33], ya[33];
            char tb[24], pl[24];
            check(lb_x_read(&wv, 1, k) == 1 && !strcmp(k[0].name, "POSITION") && !strcmp(k[3].name, "TABLE"), "X: the WAVETABLE part");
            float big = 0.0f;
            int j;
            lb_wt(y, ya, 33, tb, pl, (int)sizeof tb);
            for (j = 0; j < 33; j++)
                big = y[j] > big ? y[j] : -y[j] > big ? -y[j] : big;
            check(!strcmp(tb, "CLASSIC") && !strcmp(pl, k[0].val) && big > 0.5f, "lb_wt: the curve, its table and place");
        }
        {
            lb_xaddr_t fx0 = {0x83u, 2u, 0u, 0u};   /* (the FX chain's first slot: its effect) */
            check(lb_x_read(&fx0, 1, k) == 1 && !strcmp(k[0].name, "EFFECT") && k[0].val[0], "X: an FX slot's effect");
        }
        check(lb_view_edit(8, 1, 0, 0, 0) == 1 && lb_view_edit(8, 2, 0, 0, 0) == 0, "clips: the kick copied, not pasted on itself");
        check(lb_view_edit(8, 1, 2, 0, 0) == 1 && lb_view_edit(8, 2, 2, 0, 0) == 0, "clips: the hat copied, not pasted on itself");
        for (i = 0; i < 100; i++)
            lb_ms(i % 15 == 0);
        lb_model(&m1);
        check(!strcmp(m0.dom, m1.dom) && m0.tab_on == m1.tab_on, "X: the page shown left as it was");
    }
    {                                    /* (ABI 29, 9 Dec 2026) what the player plays out as notes for the DAW; the
                                          * sequencer's own hits not */
        uint32_t msg, ago, got[16], ng = 0, seqn = 0;
        while (lb_perf_out(&msg, &ago)) {}
        home();
        run(300);
        while (lb_perf_out(&msg, &ago)) seqn++;   /* (playing, the pattern's kick step on: none of its hits) */
        check(seqn == 0, "perf: the sequencer's hits not sent as notes");
        lb_key(lb_key_index(0, 2), 1, 90);
        run(60);
        lb_key(lb_key_index(0, 2), 0, 0);
        run(60);
        lb_midi_in(0x09u | 0x99u << 8 | 38u << 16 | 100u << 24);   /* (the DAW's snare: reported too, the plugin drops it) */
        run(60);
        while (ng < 16 && lb_perf_out(&msg, &ago)) got[ng++] = msg;
        check(ng >= 2 && got[0] == (0x90u | 50u << 8 | 90u << 16) && got[1] == (0x80u | 50u << 8), "perf: white key 3, note 50 on (velocity 90) then off");
        check(ng == 4 && (got[2] & 0xFFFFu) == (0x99u | 38u << 8) && (got[3] & 0xFFFFu) == (0x89u | 38u << 8), "perf: a snare, note 38 on channel 10");
        lb_key(lb_key_index(1, 4), 1, 100);   /* (the black keys: 64..74 out, held as the key) */
        run(40);
        lb_key(lb_key_index(1, 4), 1, 100);   /* (held still: no second note) */
        run(40);
        lb_key(lb_key_index(1, 4), 0, 0);
        run(40);
        ng = 0;
        while (ng < 16 && lb_perf_out(&msg, &ago)) got[ng++] = msg;
        check(ng == 2 && got[0] == (0x90u | 68u << 8 | 100u << 16) && got[1] == (0x80u | 68u << 8), "perf: black key 5, note 68 on then off");
        {   /* (a clip's black key 3: taken by the core, pressed, not reported back) */
            int a = lb_midi_in(0x09u | 0x90u << 8 | 66u << 16 | 100u << 24);
            run(5);
            int b = lb_midi_in(0x08u | 0x80u << 8 | 66u << 16);
            run(40);
            check(a == 1 && b == 1 && !lb_perf_out(&msg, &ago), "MIDI in 66 on / off: black key 3, nothing reported");
        }
    }
    {                                    /* (ABI 31) the pattern as the FM-1's header names it: P, then a chain picked */
        lb_model_t m;
        char want[16];
        tap(LB_SEQ);
        run(200);
        lb_model(&m);
        if (strcmp(m.dom, "PATTERN")) {
            tap(LB_SEQ);
            run(200);
            lb_model(&m);
        }
        snprintf(want, sizeof want, "P%d", m.pattern);
        check(!strcmp(m.dom, "PATTERN") && !strcmp(m.pat, want) && m.pat_state == 0, "the header's pattern: P n");
        lb_turn(LB_PRESET, -1);          /* (left of P1: the chains, C8 last; empty, kept as the wheel's place) */
        run(150);
        lb_model(&m);
        check(!strcmp(m.pat, "C8>") && m.pat_state == 2, "C8 picked: the header says C8>, asked");
        lb_turn(LB_PRESET, 1);
        run(150);
        lb_model(&m);
        snprintf(want, sizeof want, "P%d%s", m.pattern, lb_playing() ? ">" : "");   /* (playing: P1 asked, "P1>" as the FM-1) */
        check(m.pattern == 1 && !strcmp(m.pat, want) && m.pat_state == (lb_playing() ? 2 : 0), "P1 again, no chain");
        {                                /* (ABI 31) a chain of four (SONG › CHAIN through lb_x: P1-P4), picked: HOME's
                                          * bands as the FM-1's, four places, the first playing, a drop landing there */
            lb_xaddr_t ad = { 3, 8 /* PG_TRACK */, 8 /* CHAIN */, 0 };
            int s;
            for (s = 0; s < 4; s++) {
                lb_x_turn(ad, 2, s + 1, 0);   /* (K3 PATTERN: P s + 1 on this step, then K2 the next step) */
                lb_x_turn(ad, 1, 1, 0);
            }
            for (s = 0; s < 8; s++) {    /* (P1, then left: C8 .. C1) */
                lb_turn(LB_PRESET, -1);
                run(150);
            }
            lb_model(&m);
            check(!strncmp(m.pat, "C1 P", 4) && m.ch_n == 4 && m.ch_at == 0 && m.ch_land == 1u && m.ch_drop == -1,
                  "a chain of four playing: the header C1 P n, four bands, the first lit, a drop lands on it");
        }
    }
    addresses();
    pieces();
    {                                    /* (30 Dec 2026) KICK KEYS in an FM-1's save: never banks said to be there and cut off, the mode chosen kept */
        static uint8_t o[2][200000], w2[200000];
        static const char *const S[2] = { "new", "the banks made, all as BASE" };
        char rep[1024], say[160];
        uint32_t n[2], at[2], len[2], k, i2;
        lb_diff_t d;
        lb_init(500);
        for (k = 0; k < 3u; k++) {
            uint8_t *q = k < 2u ? o[k] : w2;
            uint32_t a2 = 16, m2, l2;
            if (k)
                lb_kkeys_do(k == 1u ? 3 : 4, k == 1u ? 0 : lb_edition() ? 4 : 5, 0);   /* (then CHAIN, the last mode of each edition) */
            m2 = lb_fm1_export(q, 200000, rep, sizeof rep);
            for (i2 = 0; i2 < 18u; i2++)
                a2 += 8u + (q[a2 + 2] | (uint32_t)q[a2 + 3] << 8);
            l2 = q[a2 + 2] | (uint32_t)q[a2 + 3] << 8;
            if (k < 2u) {
                n[k] = m2, at[k] = a2, len[k] = l2;
                snprintf(say, sizeof say, "KICK KEYS, %s: a save cut before the banks doesn't say they are there", S[k]);
                check(q[a2] == 0x14 && l2 == 2172u && !q[a2 + 8 + 2170] && !q[a2 + 8 + 2171], say);
                continue;
            }
            check(l2 == 2312u && q[a2 + 8 + 2172] == 0xC4u, "KICK KEYS: the mode chosen goes to the FM-1");
            q += a2 + 8u;                /* (its last 142 bytes: the banks as BASE, as the FM-1 makes them as it starts) */
            q[2172] = 0;
            for (i2 = 0; i2 < 2u; i2++) {
                static uint8_t b2[200000];
                const uint32_t e = at[i2] + 8u + len[i2], z = n[i2] + 140u;
                memcpy(b2, o[i2], at[i2] + 8u + 2170u);
                memcpy(b2 + at[i2] + 8u + 2170u, q + 2170, 142);
                memcpy(b2 + e + 140u, o[i2] + e, n[i2] - e);
                b2[at[i2] + 2] = 2312 & 255, b2[at[i2] + 3] = 2312 >> 8;
                w32(b2 + at[i2] + 4, crc(b2 + at[i2] + 8, 2312u));
                w32(b2 + z - 4u, crc(b2, z - 4u));
                snprintf(say, sizeof say, "KICK KEYS, %s: the banks the FM-1 makes by itself aren't a difference", S[i2]);
                check(lb_fm1_diff(o[i2], n[i2], b2, z, &d) == 0 && !d.kick && !d.rest, say);
            }
        }
    }
    printf("%s\n", bad ? "FAILED" : "OK");
    return bad != 0;
}
