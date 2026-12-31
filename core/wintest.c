/* LOAF BREAKER VST (28 Dec 2026): the one window's settings (lbwin.c): wintest LIBRARY BANK [seed].
 * Everything asked here (lbcore.h, ABI 37) against what the core itself says or plays; whatever only reads leaves it as it was. */
#define ALL(X) X(lb_bank) X(lb_init) X(lb_ms) X(lb_audio_ex) X(lb_abi) X(lb_key) X(lb_button) X(lb_turn) X(lb_step) X(lb_set) X(lb_tempo) X(lb_break_go) \
    X(lb_breaks) X(lb_bseq_edit) X(lb_sk_n) X(lb_sk_set) X(lb_x_parts) X(lb_x_read) X(lb_x_turn) X(lb_x_step) X(lb_x_options) X(lb_x_say) X(lb_x_vsay) \
    X(lb_x_list) X(lb_x_put) X(lb_x_pick) X(lb_x_fx_list) X(lb_x_curve) X(lb_pic) X(lb_pic_sig) X(lb_twin_size) X(lb_twin_take) X(lb_twin_put) X(lb_twin_serial) \
    X(lb_state_size) X(lb_state_get) X(lb_state_at) X(lb_state_diff) X(lb_look) X(lb_look_keep) X(lb_drop) X(lb_drop_list) X(lb_drop_do) X(lb_get) X(lb_model) X(lb_view) X(lb_view_edit) X(lb_fn) X(lb_fn_on) X(lb_key_index) X(lb_flash_get) X(lb_flash_size) X(lb_drum_hit) X(lb_drum_size) X(lb_drum_read) X(lb_drum_render) X(lb_seq) X(lb_state_step) X(lb_state_put) X(lb_roles)
#include "testcore.h"
#include <stddef.h>
static core_t C, S;                      /* the one that plays; the silent one, which says what a SAVE keeps */
static uint8_t *A, *B, *D, *NEW, *raw[4], *plain[4];   /* the whole state, before, after, kept; what a SAVE keeps, as it is and to compare */
static uint32_t nst;
static double ms_now(void)
{
#ifdef _WIN32
    LARGE_INTEGER t, f;
    QueryPerformanceCounter(&t), QueryPerformanceFrequency(&f);
    return 1e3 * (double)t.QuadPart / (double)f.QuadPart;
#else
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return 1e3 * (double)t.tv_sec + 1e-6 * (double)t.tv_nsec;
#endif
}

/* ---- every address the header names ---- */
typedef struct { lb_xaddr_t a; char name[40]; } ad_t;
static ad_t AD[256];
static int nad;
static void add(int kind, int a, int b, int c, const char *sect, const char *part)
{
    ad_t *d = &AD[nad++];
    d->a = (lb_xaddr_t){(uint8_t)kind, (uint8_t)a, (uint8_t)b, (uint8_t)c};
    snprintf(d->name, sizeof d->name, "%s, %s%s%.0d", sect, part, c ? " band " : "", c);
}
static int bands(lb_xaddr_t a)           /* (an EQ's page: how many bands c counts) */
{
    lb_xknob_t k[4];
    int n = 0;
    if (a.kind != 1 || a.a < 64 || a.a >= 96)
        return 0;
    while (n < 8 && (a.c = (uint8_t)(n + 1), C.lb_x_read_(&a, 1, k)))
        n++;
    return n < 8 ? n : 0;                /* (any other page answers whatever c) */
}
static void addresses(void)
{
    static lb_xpart_t p[128];
    int w, i, n, b, a;
    for (w = 0; w < 4; w++) {
        n = C.lb_x_parts_(w, p, 128);
        for (i = 0; i < n; i++) {
            add(p[i].ad.kind, p[i].ad.a, p[i].ad.b, p[i].ad.c, p[i].sect, p[i].part);
            for (b = bands(p[i].ad); b > 0; b--)
                add(p[i].ad.kind, p[i].ad.a, p[i].ad.b, b, p[i].sect, p[i].part);
        }
    }
    for (a = 0; a < 40; a++)             /* (kind 3: every page the core answers for) */
        for (b = 0; b < 13; b++) {
            lb_xaddr_t q = {3, (uint8_t)a, (uint8_t)b, 0};
            lb_xknob_t k[4];
            char t[16];
            snprintf(t, sizeof t, "%d.%d", a, b);
            if (C.lb_x_read_(&q, 1, k))
                add(3, a, b, 0, "PAGE", t);
        }
    add(4, 0, 0, 0, "REST", "0"), add(4, 1, 0, 0, "REST", "1");
}

/* ---- a hand (as twintest's) ---- */
static int held = -1, heldb = -1;
static void hand(core_t *c)
{
    int a, b;
    if (held >= 0 && R(2)) {
        c->lb_key_(held, 0, 0), held = -1;
        return;
    }
    if (heldb >= 0 && R(2)) {
        c->lb_button_(heldb, 0), heldb = -1;
        return;
    }
    switch (R(16)) {
    case 0: case 1:
        a = R(14);
        if (a == LB_REC || a == LB_SEL || a >= LB_OCTDN) {
            if (heldb < 0 && a < LB_OCTDN)
                c->lb_button_(heldb = a, 1);
        } else
            c->lb_button_(a, 1), c->lb_button_(a, 0);
        return;
    case 2: if (held < 0) c->lb_key_(held = R(27), 1, 100); return;
    case 3: a = R(7), b = R(9) - 4; c->lb_turn_(a, b); return;
    case 4: a = R(12), b = R(64); c->lb_step_(a, R(5), b, R(16), 0); return;
    case 5: a = R(6), b = R(4); c->lb_set_(a, b, R(21) - 10); return;
    case 6: c->lb_break_go_(R(c->lb_breaks_())); return;
    case 7: a = R(6), b = R(4); c->lb_bseq_edit_(a, b, R(16)); return;
    case 8: a = R(c->lb_sk_n_()); c->lb_sk_set_(a, (float)R(1000) * 0.001f); return;
    case 9: c->lb_tempo_(R(9) - 4); return;
    default: a = R(nad), b = R(4); c->lb_x_step_(AD[a].a, b, R(31) - 15, 0); return;
    }
}
static void let_go(core_t *c)
{
    if (held >= 0) c->lb_key_(held, 0, 0);
    if (heldb >= 0) c->lb_button_(heldb, 0);
    held = heldb = -1;
}
static void take(uint8_t *b) { C.lb_twin_take_(LB_TWIN_STATE, b); }
static void back(void) { C.lb_twin_put_(LB_TWIN_STATE, A); }
static void same(const char *what, const char *where)   /* nothing of the state moved since take(A) */
{
    uint32_t i;
    take(B);
    checks++;
    if (!memcmp(A, B, nst))
        return;
    for (i = 0; A[i] == B[i]; i++)
        ;
    if (bad++ < 20)
        printf("FAIL %s changed the core (%s), byte %u\n", what, where, i);
    back();
}

static void kept(int i);
/* ---- READ: nothing moves ---- */
static lb_xlist_t L, M;
static double t_list, t_worst;
static long n_list;
static const char *w_worst = "";
static double t_look;
static long n_look;
static void reads(void)
{
    static lb_xsay_t say[256];
    static lb_xaddr_t ad[256];
    static char fx[40][16];
    char v[64];
    int i, k, cur;
    take(A), back(), take(A);
    for (i = 0; i < nad; i++)
        ad[i] = AD[i].a;
    C.lb_x_say_(ad, nad, say);
    same("lb_x_say", "all of them");
    for (i = 0; i < nad; i++) {
        lb_xknob_t kn[4];
        lb_xaddr_t f = ad[i];
        C.lb_x_read_(&ad[i], 1, kn);
        back();
        for (k = 0; k < 4; k++) {
            ok((say[i].st[k] == 3) == !kn[k].name[0], "no knob there, and lb_x_say knows it", AD[i].name);
            ok((say[i].st[k] == 1 || say[i].st[k] == 2) == !!say[i].why[k][0], "a reason where one is due", AD[i].name);
            if (k == 0 || say[i].st[k] != 3) {
                double t = ms_now();
                C.lb_x_list_(ad[i], k, &L);
                t = ms_now() - t;
                t_list += t, n_list++;
                if (t > t_worst)
                    t_worst = t, w_worst = AD[i].name;
                same("lb_x_list", AD[i].name);
                C.lb_x_vsay_(ad[i], k, v, sizeof v);
                same("lb_x_vsay", AD[i].name);
            }
        }
        f.kind |= 0x80;
        if (C.lb_x_fx_list_(ad[i], fx, 40, &cur) > 0) {
            ok(cur >= 0, "the effect in use is in its list", AD[i].name);
            same("lb_x_fx_list", AD[i].name);
            C.lb_x_vsay_(ad[i], 4, v, sizeof v);
            ok(v[0] != 0, "an effect says what it does", AD[i].name);
            same("lb_x_vsay of an effect", AD[i].name);
            C.lb_x_say_(&f, 1, say + 255);
            ok(say[255].part[0] && say[255].st[0] == 0 && say[255].st[2] == 3, "a slot says itself", AD[i].name);
            same("lb_x_say of a slot", AD[i].name);
        }
    }
    for (k = 0; k < 4; k++)
        C.lb_pic_sig_(k);
    same("lb_pic_sig", "the four");
    {
        static lb_look_t lk;
        lb_drop_t dr;
        double t = ms_now();
        for (k = 0; k < 10; k++)
            C.lb_look_(&lk);
        t_look += ms_now() - t, n_look += 10;
        same("lb_look", "it");
        kept(0);
        C.lb_drop_(&dr);                 /* (the last break's name written is kept by the firmware's own words: from the second time on, nothing) */
        kept(1);
        ok(!C.lb_state_diff_(plain[0], plain[1]), "lb_drop changes nothing", "the first time");
        take(A);
        C.lb_drop_(&dr);
        same("lb_drop", "it");
        {
            uint8_t on[128];
            ok(C.lb_fn_on_(on, 128) > 40, "the functions there are", "lb_fn_on");
            same("lb_fn_on", "it");
        }
        ok(dr.to >= 0 && dr.to < 64 && dr.sel >= 0 && dr.sel < 8, "a drop lands on a pattern", "lb_drop");
    }
}

/* ---- the values: listed whole, reached by their place and by their text, from anywhere ---- */
static int at_of(const lb_xlist_t *l, const char *v)
{
    int i;
    for (i = 0; i < l->o.n; i++)
        if (!strcmp(l->o.v[i], v))
            return i;
    return -1;
}
static int twice(const lb_xlist_t *l, int i)   /* (the same text further on) */
{
    int j;
    for (j = 0; j < l->o.n; j++)
        if (j != i && !strcmp(l->o.v[j], l->o.v[i]))
            return 1;
    return 0;
}
static int near_(const lb_xlist_t *l, float g)   /* the nearest gauge there is to g */
{
    int i, b = -1;
    for (i = 0; i < l->o.n; i++)
        if (l->at[i] >= 0.0f && (b < 0 || fabsf(l->at[i] - g) < fabsf(l->at[b] - g)))
            b = i;
    return b;
}
static long detents;
static double t_put;
static int put(lb_xaddr_t a, int k, float to, lb_xknob_t *o)   /* (as a window does: a few detents a time) */
{
    int r, i;
    double t = ms_now();
    for (i = 0; i < 200 && !(r = C.lb_x_put_(a, k, to, 16, o)); i++)
        detents += 16;
    detents++;
    t_put += ms_now() - t;
    return r;
}
static float place(const lb_xknob_t *k) { return k->norm < 0.0f ? 0.0f : k->norm; }
static long nput, near_n, nturn;                /* (gauges asked; those that fall between two detents from where it stood) */
static int verb;
static void values(int i, int k)
{
    const lb_xaddr_t a = AD[i].a;
    const int fast = 7;                  /* (a list longer than that: some of its values, the ends always) */
    char w[80];
    lb_xknob_t kn[4], o, was;
    int j, step, n, x, up;
    take(A), back(), take(A);            /* (once more: a core put back says so, one byte) */
    if (!C.lb_x_read_(&a, 1, kn) || !kn[k].name[0])
        return;
    back();
    n = C.lb_x_list_(a, k, &L);
    snprintf(w, sizeof w, "%s, K%d %s", AD[i].name, k + 1, kn[k].name);
    if (!strcmp(kn[k].name, "TRIM"))     /* (an old save's: the FM-1 takes the knob away once it is at 0) */
        return;
    ok(n > 0 && n == L.o.n && L.o.cur >= 0 && L.o.cur < n && !strcmp(L.o.v[L.o.cur], kn[k].val), "the value in place is in its list", w);
    if (n < 2 || L.o.more)
        return;
    step = n > 2 * fast ? n / fast : 1;
    for (j = 0; j < n; j += j == n - 1 || j + step < n ? step : n - 1 - j) {
        int r;
        /* by its text */
        back();
        r = C.lb_x_pick_(a, k, L.o.v[j], &o);
        ok(r == 1 && !strcmp(o.val, L.o.v[j]), "lb_x_pick reaches it", w);
        if (r != 1)
            printf("   %s: %s of %d (%d), in place %s, got %s\n", w, L.o.v[j], n, j, L.o.v[L.o.cur], o.val);
        C.lb_x_list_(a, k, &M);          /* (the same list from there: but the value it began at, if it stood between two detents) */
        x = M.o.n - n;
        ok((x == 0 && !memcmp(M.o.v, L.o.v, sizeof L.o.v) && !memcmp(M.at, L.at, sizeof L.at)) || (x == -1 && at_of(&M, L.o.v[L.o.cur]) < 0), "the same list from another value", w);
        if (x)
            continue;
        ok(twice(&L, j) || M.o.cur == j, "and its place in it", w);
        /* by its place, from both ends */
        if (L.at[j] >= 0.0f)
            for (r = 0; r < 2; r++) {
                int q;
                back();
                C.lb_x_pick_(a, k, L.o.v[r ? n - 1 : 0], &o);
                q = put(a, k, L.at[j], &o);
                nput++;
                if (q != 1 || fabsf(place(&o) - L.at[j]) > 2e-4f) {   /* (not that very one: then no detent either way is nearer: its detents fall between) */
                    lb_xknob_t u, d;
                    take(B);
                    C.lb_x_turn_(a, k, 1, &u), C.lb_twin_put_(LB_TWIN_STATE, B);
                    C.lb_x_turn_(a, k, -1, &d), C.lb_twin_put_(LB_TWIN_STATE, B);
                    near_n++;
                    i = q == 1 && fabsf(place(&o) - L.at[j]) <= fabsf(place(&u) - L.at[j]) + 2e-4f && fabsf(place(&o) - L.at[j]) <= fabsf(place(&d) - L.at[j]) + 2e-4f;
                    ok(i, "lb_x_put goes as near as it can", w);
                    if (!i || (verb && fabsf(place(&o) - L.at[j]) > 0.02f))
                        printf("   %s from %s: wanted %s %.4f, got %s %.4f (%d; a detent more %.4f, less %.4f)\n", w, L.o.v[r ? n - 1 : 0], L.o.v[j], L.at[j], o.val, o.norm, q, u.norm, d.norm);
                }
                was = o;
                ok(C.lb_x_put_(a, k, L.at[j], 16, &o) == 1 && o.norm == was.norm && !strcmp(o.val, was.val), "asked again it stays", w);
            }
    }
    /* by the next text (lb_x_step), however long one stays: from one end to the other */
    if (!L.o.wrap && L.at[0] != L.at[n - 1])   /* (a knob that does a thing, MAKE, has no two ends) */
        for (x = 0; x < 2; x++) {
            back();
            C.lb_x_pick_(a, k, L.o.v[x ? n - 1 : 0], 0);
            C.lb_x_pick_(a, k, L.o.v[x ? 0 : n - 1], 0);
            C.lb_x_read_(&a, 1, kn);
            if (strcmp(kn[k].val, L.o.v[x ? 0 : n - 1]))   /* (a kick's END of 92 %, made elsewhere: a knob that has left it stops at 100) */
                continue;
            C.lb_x_pick_(a, k, L.o.v[x ? n - 1 : 0], 0);
            C.lb_x_step_(a, k, x ? -400 : 400, &o);
            ok(!strcmp(o.val, L.o.v[x ? 0 : n - 1]) || n > 400, "lb_x_step goes on past a text that stays", w);
        }
    /* lb_x_put's way is lb_x_turn's, detent for detent: the same settings after (but where a gauge goes up on both sides of an OFF) */
    for (up = 1, x = 1; x < n; x++)
        up &= L.at[x] > L.at[x - 1];
    j = R(n), x = R(n);
    back();
    C.lb_x_pick_(a, k, L.o.v[j], &was);
    if (up && !L.o.wrap && x != j) {
        if (L.at[x] >= 0.0f && L.at[j] >= 0.0f && L.at[x] != L.at[j]) {
            const int d = L.at[x] > L.at[j] ? 1 : -1;
            lb_xknob_t q = was;
            int i2;
            back();
            C.lb_x_pick_(a, k, L.o.v[j], 0);
            take(D);
            for (i2 = 0; i2 < 400 && fabsf(place(&q) - L.at[x]) > 2e-4f; i2++)
                C.lb_x_turn_(a, k, d, &q);
            if (i2 < 400 && i2) {
                take(B), S.lb_twin_put_(LB_TWIN_STATE, B), S.lb_state_get_(raw[0], plain[0]);
                C.lb_twin_put_(LB_TWIN_STATE, D);
                C.lb_x_put_(a, k, L.at[x], i2, &o);
                take(B), S.lb_twin_put_(LB_TWIN_STATE, B), S.lb_state_get_(raw[1], plain[1]);
                nturn++;
                ok(!strcmp(o.val, q.val) && !memcmp(raw[0], raw[1], C.lb_state_size_()), "lb_x_put is so many detents of lb_x_turn", w);
            }
        }
    }
    back();
    if (near_(&L, 0.0f) < 0)
        ok(C.lb_x_put_(a, k, 0.5f, 16, &o) == -1, "no gauge: said", w);
    back();
}

/* ---- a band asked by its number: that one alone, the player's in hand where it was ---- */
static void band_test(void)
{
    static lb_xknob_t k0[8][4], k1[8][4], h0[4], h1[4];
    int i, b, c, k, n, done = 0;
    for (i = 0; i < nad; i++) {
        lb_xaddr_t a = AD[i].a;
        if (a.c || !(n = bands(a)))
            continue;
        done++;
        for (b = 1; b <= n; b++)
            for (k = 0; k < 4; k++) {
                char w[80];
                lb_xknob_t o;
                take(A), back(), take(A);
                a.c = 0;
                if (n > 1 && !(R(3)))
                    C.lb_x_turn_(a, 3, R(2) ? 1 : -1, &o);   /* (another in hand: BAND 4's TYPE on MID TYPE) */
                C.lb_x_read_(&a, 1, h0);
                for (c = 1; c <= n; c++)
                    a.c = (uint8_t)c, C.lb_x_read_(&a, 1, k0[c - 1]);
                a.c = (uint8_t)b;
                snprintf(w, sizeof w, "%s band %d, K%d", AD[i].name, b, k + 1);
                if (!k0[b - 1][k].name[0])
                    continue;
                C.lb_x_put_(a, k, k0[b - 1][k].norm > 0.5f ? 0.1f : 0.9f, 400, &o);
                for (c = 1; c <= n; c++)
                    a.c = (uint8_t)c, C.lb_x_read_(&a, 1, k1[c - 1]);
                a.c = 0, C.lb_x_read_(&a, 1, h1);
                for (c = 0; c < n; c++)
                    if (c != b - 1)
                        ok(!memcmp(k0[c], k1[c], sizeof k0[c]), "another band stays as it was", w);
                ok((k0[b - 1][k].norm != k1[b - 1][k].norm) == !strcmp(k0[b - 1][k].name, "BAND") ? 0 : 1, "this one moves, but for its BAND", w);
                if (strcmp(h0[3].name, "BAND 4"))
                    ok(!strcmp(h0[3].val, h1[3].val), "the band in hand is the player's", w);
                back();
            }
    }
    ok(done == 4, "the four EQ pages have bands", "band_test");
}
/* ---- a hand's change is one of what a SAVE keeps, of its own kind, and a step takes it back ---- */
/* (29 Dec 2026) a gauge that is no number, as a made file could bring it (LEVEL, ALL KICKS): its list, a step, a put, each has an end. (Without: it stays here for ever) */
static void no_number(void)
{
    const lb_xaddr_t a = {1, 66, 0, 0};
    const float nan_ = 0.0f / (float)(checks < 0);   /* (0 / 0, as the machine has it) */
    lb_xknob_t k[4], q;
    uint32_t i, n = C.lb_twin_size_(LB_TWIN_STATE), done = 0;
    float was, now;
    C.lb_x_read_(&a, 1, k);
    ok(!strcmp(k[0].name, "ALL KICKS") && k[0].norm > 0.0f, "LEVEL, ALL KICKS is where it was", k[0].name);
    take(A), was = k[0].norm;
    C.lb_x_turn_(a, 0, was > 0.5f ? -7 : 7, &q), take(B), now = q.norm;
    printf("  a gauge that is no number: "), fflush(stdout);
    for (i = 0; i + 4u <= n; i += 4u) {  /* (its places in the state: those that went as it did) */
        float x, y;
        memcpy(&x, A + i, 4), memcpy(&y, B + i, 4);
        if (x == y || !(fabsf(x - y) < 100.0f) || fabsf((x - y) - (was - now) * (x / was)) > 1e-3f * fabsf(x))
            continue;
        memcpy(D, A, n), memcpy(D + i, &nan_, 4), C.lb_twin_put_(LB_TWIN_STATE, D);
        C.lb_x_read_(&a, 1, k);
        if (k[0].norm == k[0].norm)
            continue;
        done++;
        C.lb_x_list_(a, 0, &L), C.lb_x_step_(a, 0, 1, &q), C.lb_x_put_(a, 0, 0.5f, 200, &q);
    }
    back();
    ok(done > 0, "a level that is no number was put in its place", k[0].val);
    printf("%u place, over\n", done);
}
static void kept(int i)
{
    static uint8_t *t;
    t = t ? t : malloc(nst);
    take(t), S.lb_twin_put_(LB_TWIN_STATE, t), S.lb_state_get_(raw[i], plain[i]);
}
static long nhand;
static void hands(void)
{
    static uint8_t *out;
    int i, k, tries;
    out = out ? out : malloc(C.lb_state_size_());
    for (i = 0; i < nad; i++) {
        const lb_xaddr_t a = AD[i].a;
        char w[80];
        uint32_t d, want;
        lb_xsay_t y;
        C.lb_x_say_(&a, 1, &y);
        for (k = R(4), tries = 0; tries < 4 && (y.st[k] > 1 || C.lb_x_list_(a, k, &L) < 2); tries++)
            k = (k + 1) & 3;
        if (tries == 4)
            continue;
        snprintf(w, sizeof w, "%s, K%d", AD[i].name, k + 1);
        {
            static lb_drop_t dr;
            C.lb_drop_(&dr);
            if (dr.state) {              /* (a hand before this one left a drop building: it would land, with its own pattern and BRK SEQ, in the middle of the count) */
                back();
                C.lb_x_list_(a, k, &L);
            }
        }
        kept(0);
        if (!C.lb_x_pick_(a, k, L.o.v[(L.o.cur + 1 + R(L.o.n - 1)) % L.o.n], 0))
            continue;
        run(&C, 1500);
        kept(1);
        d = C.lb_state_diff_(plain[0], plain[1]);
        want = a.kind == 1 ? 1u << LB_ST_KICK | (strstr(AD[i].name, " FX") || strstr(AD[i].name, "DRIVE") || strstr(AD[i].name, "PUNCH") ? 1u << LB_ST_FX : 0u) |
               (strstr(AD[i].name, "METER") ? 1u << LB_ST_SETUP : 0u) :   /* (an effect left, a layer's own turned into its DRIVE too, is remembered with the effects; 2ND CORE is SETUP's) */
               a.kind == 2 ? 1u << LB_ST_DRUMS : ~0u;
        if (a.kind < 3)
            ok(!(d & ~want), "a change of its own kind", w);
        if (verb && a.kind < 3 && (d & ~want))
            printf("   %s: %x\n", w, d);
        if (!d)
            continue;
        nhand++;
        S.lb_state_step_(out, raw[1], plain[1], raw[1], plain[1], raw[0], plain[0]);
        if (!C.lb_state_put_(out, 1))
            C.lb_state_put_(out, 2);
        run(&C, 1500);
        kept(2);
        ok(!(C.lb_state_diff_(plain[0], plain[2]) & ~(1u << LB_ST_KICKSEL | 1u << LB_ST_BRKSEL)), "undone by a step", w);
    }
}
/* ---- a picture that would be another has another lb_pic_sig ---- */
static long npic, nmoved;
static void pictures(void)
{
    static float p0[5 * 240], p1[5 * 240];
    int i, k;
    for (i = 0; i < nad; i++)
        for (k = 0; k < 4; k++) {
            const lb_xaddr_t a = AD[i].a;
            const int what = a.kind == 2 ? a.b : 0;
            char w[80];
            uint32_t s;
            if (a.kind > 2 || C.lb_x_list_(a, k, &L) < 2)
                continue;
            take(A), back(), take(A);
            run(&C, 700);
            s = C.lb_pic_sig_(what);
            C.lb_pic_(what, 240, 500, p0);
            back();
            C.lb_x_pick_(a, k, L.o.v[(L.o.cur + 1 + R(L.o.n - 1)) % L.o.n], 0);
            run(&C, 700);
            C.lb_pic_(what, 240, 500, p1);
            snprintf(w, sizeof w, "%s, K%d", AD[i].name, k + 1);
            npic++, nmoved += memcmp(p0, p1, sizeof p0) != 0;
            ok(!memcmp(p0, p1, sizeof p0) || C.lb_pic_sig_(what) != s, "another picture, another lb_pic_sig", w);
            back();
        }
}

/* ---- the break as it will be heard: played, step by step ---- */
static long nstep, nlate, nwho[6], nkept, ncant;
static lb_model_t md;
static void pick(lb_xaddr_t a, int k, int i)   /* (value i of its list) */
{
    if (C.lb_x_list_(a, k, &M) > 0)
        C.lb_x_pick_(a, k, M.o.v[i % M.o.n], 0);
}
static const lb_xaddr_t GEN = {3, 1, 0, 0}, SPL = {3, 12, 1, 0}, CH1 = {3, 13, 1, 0}, CH2 = {3, 13, 2, 0}, FIL = {3, 13, 3, 0}, BRKT = {3, 3, 1, 0};
static void seq_on(int on)
{
    C.lb_model_(&md);
    if ((md.bp_state != 0) != on)
        C.lb_bseq_edit_(5, 0, 0);
}
#define STEP_N (offsetof(lb_look_t, s[0].who) - offsetof(lb_look_t, s[0]))   /* (a step but who decided it) */
static int hard(const lb_look_t *l, int i) { return l->s[i].slice == -1 || l->s[i].cut || l->s[i].stop; }
static void looks(int rounds)
{
    static lb_look_t l, m;
    static lb_view_t v;
    static lb_seq_t sq;
    int r, i, k, fill, stp;
    for (r = 0; r < rounds; r++) {
        char w[96], what[160];
        lb_xknob_t kn[8];
        const int seq = R(3) > 0, ch = R(3) > 0, sp = R(3) == 0, pat = R(2);
        let_go(&C), C.lb_twin_put_(LB_TWIN_STATE, NEW);   /* (a new FM-1: no black key latched, RND or a roll, that no look ahead can know) */
        C.lb_break_go_(R(C.lb_breaks_())), run(&C, 44100);
        C.lb_x_put_(GEN, 3, 0.0f, 400, 0);   /* (the GENERATOR's FILL: a loop in four thrown in the air as it plays, nobody can say it ahead) */
        C.lb_step_(12, 0, 0, 0, 0);
        for (i = 0; pat && i < 12; i++)
            C.lb_step_(4, 0, R(32), R(4), R(9) - 4);
        pick(SPL, 0, sp), run(&C, 22050);
        if (sp)
            pick(SPL, 2, R(15));
        for (k = 0; k < 4; k++)
            pick(CH1, k, ch ? R(100) : 0);
        pick(CH2, 0, 0), pick(CH2, 1, ch ? R(4) : 0), pick(CH2, 2, ch ? R(3) : 0);
        fill = R(4) == 0;
        pick(FIL, 0, fill ? 2 + R(8) : 0), pick(FIL, 1, 2 + R(2)), pick(FIL, 2, R(4)), pick(FIL, 3, R(2));
        pick(BRKT, 3, R(5) ? 0 : R(4));
        C.lb_x_read_(&FIL, 1, kn), C.lb_x_read_(&BRKT, 1, kn + 4);
        snprintf(what, sizeof what, "FILL %s, EVERY %s, %s, %s, BREAK TIME %s", kn[0].val, kn[1].val, kn[2].val, kn[3].val, kn[7].val);
        for (k = 0; k < 9; k++) {        /* (a ready one with something in it) */
            if (seq)
                C.lb_bseq_edit_(2, 1 + R(20), 0);
            run(&C, 2000);
            seq_on(seq);
            run(&C, 2000);
            if ((C.lb_model_(&md), md.bp_state != 0) == seq)
                break;
        }
        snprintf(w, sizeof w, "round %d:%s%s%s%s%s", r, pat ? " PATTERN" : "", seq ? " BRK SEQ" : "", sp ? " SPLIT" : "", ch ? " CHAOS" : "", fill ? " FILL" : "");
        ok((C.lb_look_(&l), l.head) == -1, "no place while it is stopped", w);
        C.lb_button_(LB_PLAY, 1), C.lb_button_(LB_PLAY, 0);
        for (i = 0; i < 600; i++) {
            run(&C, 32);
            C.lb_model_(&md);
            if (md.step > 1)
                break;
        }
        C.lb_look_(&l);
        stp = md.step;
        for (k = 0, i = 0; i < 24000 && k < 70; i++) {   /* (what it said of the step to come, then that step) */
            run(&C, 32);
            C.lb_model_(&md);
            if (md.step == stp) {
                if (i % 8 == 0)
                    C.lb_look_(&l);
                continue;
            }
            stp = md.step, k++;
            run(&C, 160);
            C.lb_model_(&md);
            {
                const int n = l.n ? l.n : 32, j = stp % n;
                C.lb_look_(&m);
                if (fill && m.s[j].who == 5 && l.s[j].who != 5)
                    l = m, nlate++;      /* (a FILL that takes its bar from the first 16th: told as it begins) */
                if (fill && !j && l.s[j].who == 5 && m.s[j].who != 5)
                    l = m, nlate++;      /* (a loop of one bar: behind the head, the FILL that has just played) */
                nstep++, nwho[l.s[j].who]++;
                ok(m.head == j, "the step playing is its head", w);
                if (l.s[j].slice >= 0 && !(l.s[j].roll > 7)) {
                    ok(md.slice == l.s[j].slice, "the slice it said is the one heard", w);
                    if (verb && md.slice != l.s[j].slice)
                        printf("   %s\n", what), printf("   step %d: said %d (who %d reps %d roll %d stop %d), heard %d\n", j, l.s[j].slice, l.s[j].who, l.s[j].reps, l.s[j].roll, l.s[j].stop, md.slice);
                }
            }
            C.lb_look_(&l);
        }
        ok(k == 70, "it plays", w);
        /* against the window's other views: the pattern's steps, CHAOS's */
        C.lb_seq_(&sq);
        C.lb_view_(4, &v);
        C.lb_look_(&l);
        for (i = 0; i < l.n; i++) {
            if (l.s[i].who == 1 && sq.brk[i][0] >= 2)
                ok(l.s[i].slice == sq.brk[i][0] - 2 && l.s[i].pitch == (int8_t)sq.brk[i][1] && l.s[i].rev == (sq.brk[i][2] & 1), "a pattern's step is the one SEQ shows", w);
            if (l.s[i].who == 1 && !sq.brk[i][0])
                ok(l.s[i].slice == -2, "a step put out in the pattern rings on", w);
            if (!seq && !fill && !sp && v.ch_heard[i] >= 0)
                ok(l.s[i].slice == v.ch_heard[i] && l.s[i].rev == v.ch_rev[i] && l.s[i].reps == (v.ch_rat[i] > 1 ? v.ch_rat[i] : 1), "CHAOS's step is the one CHAOS shows", w);
        }
        /* written in the pattern, then BRK SEQ and CHAOS out: the same, but what it counted */
        if (fill)
            continue;
        {
            int cant, was, diff = 0, hd = 0, any = 0;
            C.lb_button_(LB_PLAY, 1), C.lb_button_(LB_PLAY, 0), run(&C, 9000);
            C.lb_look_(&l);
            kept(0);
            for (i = 0; i < l.n; i++)
                any |= l.s[i].who == 2 || l.s[i].who == 4, hd += hard(&l, i);
            cant = C.lb_look_keep_();
            kept(1);
            ok((cant < 0) == !any || cant >= 0, "something to write, or nothing done", w);
            if (cant < 0) {
                ok(!memcmp(raw[0], raw[1], C.lb_state_size_()), "nothing done, nothing changed", w);
                continue;
            }
            nkept++, ncant += cant;
            ok(cant >= hd && cant <= l.n, "a silence, a cut, a tape stop counted", w);
            ok(C.lb_state_diff_(plain[0], plain[1]) == 1u << LB_ST_PATTERN, "the pattern alone is changed", w);
            if (seq)
                seq_on(0);
            pick(CH1, 0, 0), pick(CH1, 2, 0);
            run(&C, 3000);
            C.lb_look_(&m);
            for (i = 0; i < l.n; i++) {
                was = memcmp(&l.s[i], &m.s[i], STEP_N) != 0;
                diff += was;
                if (was && verb && !hard(&l, i) && l.s[i].roll < 8)
                    printf("   %s step %d: %d %d %d %d roll %d who %d, then %d %d %d %d roll %d who %d\n", w, i, l.s[i].slice, l.s[i].pitch, l.s[i].rev, l.s[i].reps, l.s[i].roll, l.s[i].who,
                           m.s[i].slice, m.s[i].pitch, m.s[i].rev, m.s[i].reps, m.s[i].roll, m.s[i].who);
            }
            ok(diff <= cant, "the pattern alone plays the same steps, but those it counted", w);
            if (sp) {                    /* (SPLIT out as well: all but its other break's) */
                pick(SPL, 0, 0), run(&C, 44100);
                C.lb_look_(&m);
                for (i = 0, diff = 0; i < l.n && i < m.n; i++)
                    if (!l.s[i].b && memcmp(&l.s[i], &m.s[i], STEP_N) && ++diff && verb)
                        printf("   %s step %d: %d %d %d %d roll %d who %d, SPLIT out %d %d %d %d roll %d who %d\n", w, i, l.s[i].slice, l.s[i].pitch, l.s[i].rev, l.s[i].reps, l.s[i].roll, l.s[i].who,
                               m.s[i].slice, m.s[i].pitch, m.s[i].rev, m.s[i].reps, m.s[i].roll, m.s[i].who);
                ok(diff <= cant, "and with SPLIT out, all but its other break's", w);
            }
        }
    }
    let_go(&C), back();
}

/* ---- a drop comes where lb_drop says, its build as long as it says ---- */
static void drops(void)
{
    static const lb_xaddr_t BLD = {3, 8, 4, 0}, AFT = {3, 8, 2, 0};
    int r, i;
    for (r = 0; r < 4; r++) {
        lb_drop_t a, b;
        char w[48];
        float p = 0.0f;
        int up = 1, seen = 0;
        C.lb_twin_put_(LB_TWIN_STATE, NEW);
        pick(AFT, 0, r ? R(67) : 0), pick(BLD, 0, r & 1 ? 0 : 1 + r / 2);
        C.lb_button_(LB_PLAY, 1), C.lb_button_(LB_PLAY, 0), run(&C, 20000);
        C.lb_drop_(&a);
        snprintf(w, sizeof w, "a drop on P%d after %d bars", a.to + 1, a.bars);
        ok(!a.state && a.prog == 0.0f && a.bars == (r & 1 ? 0 : 1 + r / 2), "nothing asked yet", w);
        C.lb_view_edit_(6, 2, 0, 0, 0);
        for (i = 0; i < 3000; i++) {
            run(&C, 441);
            C.lb_drop_(&b);
            if (!b.state && i > 20)
                break;
            ok(b.to == a.to && b.bars == a.bars, "it goes on saying where and how long", w);
            up &= b.state < 2 || b.prog >= p, p = b.state == 2 ? b.prog : p, seen |= b.state == 2;
        }
        run(&C, 4410);
        C.lb_model_(&md);
        ok(up && (seen || !a.bars), "the build goes from 0 to 1", w);
        ok(md.pattern == a.to + 1, "it lands where it said", w);
        if (verb && md.pattern != a.to + 1)
            printf("   P%d, state %d after %d\n", md.pattern, b.state, i);
    }
    C.lb_twin_put_(LB_TWIN_STATE, NEW);
    {                                    /* (31 Dec 2026, VERSION 45) what may come: each list's boxes in and out, the page's own words the same, then drops asked */
        static const lb_xaddr_t FXP = {3, 8, 10, 0};
        static const struct { lb_xaddr_t a; int k; } ON[9] = {{{3, 8, 4, 0}, 1}, {{3, 8, 4, 0}, 2}, {{3, 8, 4, 0}, 3}, {{3, 8, 2, 0}, 0}, {{3, 8, 2, 0}, 1}, {{3, 8, 2, 0}, 2},
                                                              {{3, 8, 10, 0}, 0}, {{3, 8, 10, 0}, 2}, {{3, 8, 10, 0}, 3}};
        lb_xknob_t k[4];
        lb_drop_t a;
        lb_dlist_t l;
        uint32_t want;
        char w[48];
        int q, n;
        C.lb_drop_(&a);
        ok(!a.chance && !a.sel, "DROP 1: nothing by chance", "DROP 1");
        for (q = 0; q < LB_DR_DROPS; q++) {
            C.lb_drop_list_(q, &l);
            snprintf(w, sizeof w, "DROP 1, %s", l.name);
            ok(l.n > 1 && l.n <= 32 && !l.chance && l.lit && !(l.lit & (l.lit - 1u)), "one lit", w);
            C.lb_x_read_(&ON[q].a, 1, k);
            for (i = 0; !(l.lit >> i & 1u); i++)
                ;
            ok(!strcmp(k[ON[q].k].name, l.name) && !strcmp(k[ON[q].k].val, l.box[i]), "the card's name and word", w);
            for (n = 0; n < 200; n++) {
                const int b = R(l.n), op = R(8) ? R(2) : LB_DR_ONLY;
                const uint32_t bit = 1u << b, none = l.none && l.place[0] == 0 ? 1u : 0u;
                const int there = (l.there >> b & 1u) != 0;
                int r = C.lb_drop_do_(q, op, l.place[b]);
                want = op == LB_DR_ONLY ? bit : op == LB_DR_IN ? (l.lit == none || !(l.lit & l.there) ? bit : (l.lit & l.there) | bit) : l.lit & ~bit ? l.lit & ~bit : none ? none : l.lit;
                if (!there && op == LB_DR_IN)
                    ok(!r, "an empty pattern refused", w), want = l.lit;
                C.lb_drop_list_(q, &l);
                if (there || op == LB_DR_IN)
                    ok(l.lit == want && l.chance == ((l.lit & (l.lit - 1u)) != 0u), "in, out, alone", w);
                C.lb_x_read_(&ON[q].a, 1, k);
                if (l.chance) {
                    char t[24];
                    snprintf(t, sizeof t, "RANDOM %d", __builtin_popcount(l.lit));
                    ok(!strcmp(k[ON[q].k].val, t), "how many, on its card", w);
                }
            }
            ok(C.lb_drop_do_(q, LB_DR_ANY, 0) == 1, "whatever it may be", w);
            C.lb_drop_list_(q, &l);
            ok(l.chance || (q == LB_DR_PATTERN && l.lit == 1u), "by chance then", w);
            ok(C.lb_drop_do_(q, LB_DR_ORDER, 1) == 1 && (C.lb_drop_list_(q, &l), l.order == 1), "IN TURN", w);
            C.lb_drop_do_(q, LB_DR_ORDER, 0);
        }
        C.lb_twin_put_(LB_TWIN_STATE, NEW);
        for (i = 0, n = 0; i < 40; i++)  /* (breaks of the whole library: as many as there is room for) */
            n += C.lb_drop_do_(LB_DR_BREAK, LB_DR_IN, 2 + 40 + 2 * i);
        C.lb_drop_list_(LB_DR_BREAK, &l);
        ok(n >= 20 && n <= 29 && __builtin_popcount(l.lit) == n && l.chance, "breaks of the library", "DROP 1, BREAK");
        for (i = 0; i < l.n; i++)
            if (l.lit >> i & 1u)
                ok(l.place[i] >= 42 && l.place[i] <= 120 && !(l.place[i] & 1), "those put in", "DROP 1, BREAK");
        ok(!C.lb_drop_do_(LB_DR_BREAK, LB_DR_IN, 131), "no room for another", "DROP 1, BREAK");
        ok(C.lb_drop_do_(LB_DR_BREAK, LB_DR_ONLY, 0) && C.lb_drop_do_(LB_DR_BREAK, LB_DR_IN, 131), "room again once they are out", "DROP 1, BREAK");
        ok(C.lb_x_pick_(AFT, 2, "SAME", k) != 0, "SAME", "DROP 1, BREAK");
        C.lb_twin_put_(LB_TWIN_STATE, NEW);
        C.lb_drop_do_(LB_DR_KICK, LB_DR_ONLY, 7), C.lb_drop_do_(LB_DR_KICK, LB_DR_IN, 14);
        C.lb_drop_do_(LB_DR_BREAK, LB_DR_ONLY, 2 + 60), C.lb_drop_do_(LB_DR_BREAK, LB_DR_IN, 2 + 90);
        ok(C.lb_drop_do_(LB_DR_PATTERN, LB_DR_ANY, 0) == 1, "PATTERN: any", "DROP 1");
        ok(C.lb_x_pick_(FXP, 0, "REVERSE", k) != 0 && !strcmp(k[0].name, "EFFECT") && !strcmp(k[0].val, "REVERSE"), "EFFECT on REVERSE", "DROP 1");
        pick(BLD, 0, 1);
        C.lb_drop_(&a);
        ok(a.know[LB_DR_KICK] == 1 && a.know[LB_DR_EFFECT] == 0 && !a.empty && a.on[LB_DR_KICK] == 2 && !strcmp(a.word[LB_DR_EFFECT], "REVERSE"), "said before it is asked", "DROP 1");
        for (r = 0; r < 6; r++) {
            int kick = 0, brk = 0;
            C.lb_button_(LB_PLAY, 1), C.lb_button_(LB_PLAY, 0), run(&C, 20000);
            C.lb_view_edit_(6, 2, 0, 0, 0);
            for (i = 0; i < 600; i++) {
                run(&C, 441);
                C.lb_drop_(&a);
                if (a.state == 2 && a.know[LB_DR_KICK] == 2)
                    kick = a.place[LB_DR_KICK], brk = a.place[LB_DR_BREAK];
                if (!a.state && i > 20)
                    break;
            }
            C.lb_model_(&md);
            ok((kick == 7 || kick == 14) && md.kslot == kick, "the drop's kick: one of the two, the one said", "DROP 1");
            ok((brk == 62 || brk == 92) && C.lb_get_(0) == brk - 2, "its break too", "DROP 1");
            C.lb_button_(LB_PLAY, 1), C.lb_button_(LB_PLAY, 0), run(&C, 20000);
        }
        C.lb_twin_put_(LB_TWIN_STATE, NEW);
    }
}

/* ---- lb_fn: a function by itself is its key pressed, whatever key it is on ---- */
#define FN_BUF 16384
static float *fn_out[2];                 /* (32 times 512 frames) */
static uint8_t *fn_fl[2], fn_heard[2][128];
static uint32_t fn_nfl;
static core_t fn_c;                      /* (the clock at D, the core's functions with it) */
static void rec(int frames, float *o)    /* (testcore.h's run, its sound kept) */
{
    while (frames > 0) {
        const uint64_t nx = (uint64_t)(C.ms + 1u) * 441u / 10u;
        int m = C.fr >= nx ? 0 : (int)(nx - C.fr);
        m = m > frames ? frames : m;
        run(&C, m ? m : 1);              /* (never across a millisecond: what lr has is all of it) */
        m = m ? m : 1;
        memcpy(o, lr, 2 * (size_t)m * sizeof(float));
        o += 2 * m, frames -= m;
    }
}
static int fn_go(int how, int f, int w)  /* from D: 0 nobody, 1 black key 3, 2 lb_fn; held 0.2 s, let go; with a SAVE and OCT + in it */
{
    const int k = C.lb_key_index_(1, 3);
    int r = 1, i, n = 0;
    C.lb_twin_put_(LB_TWIN_STATE, D), C = fn_c;
    for (i = 0; i < 32; i++) {
        if (i == 2) {
            if (how == 1) C.lb_key_(k, 1, 100);
            if (how == 2) r = C.lb_fn_(f, 1);
        }
        if (i == 6 || i == 7) C.lb_button_(LB_OCTUP, i == 6);
        if (i == 9 || i == 10) C.lb_button_(LB_OCTDN, i == 9);
        if (i == 12) memset(fn_heard[w], 0, 128), C.lb_fn_on_(fn_heard[w], 128);
        if (i == 13 || i == 14) C.lb_button_(LB_SAVE, i == 13);
        if (i == 20) {
            if (how == 1) C.lb_key_(k, 0, 0);
            if (how == 2 && r) ok(C.lb_fn_(f, 0), "let go", "lb_fn");
        }
        rec(512, fn_out[w] + n), n += 1024;
    }
    C.lb_flash_get_(fn_fl[w], fn_nfl);
    return r;
}
static void functions(void)
{
    static lb_view_t v;
    int f, k, n, r, no = 0, none = 0, heard = 0, nf;
    char w[64];
    fn_nfl = C.lb_flash_size_();
    for (k = 0; k < 2; k++)
        fn_out[k] = malloc(2 * FN_BUF * sizeof(float)), fn_fl[k] = malloc(fn_nfl);
    C.lb_view_(1, &v), nf = v.nf;
    for (f = 0; f < nf; f++) {
        const int other = f ? 0 : 1;
        C.lb_twin_put_(LB_TWIN_STATE, NEW);
        for (k = 0; k < 11; k++)
            C.lb_view_edit_(1, 2, k, 0, other);
        for (k = 0; k < 11; k++)
            C.lb_view_edit_(1, 2, k, 1, -1), C.lb_view_edit_(1, 2, k, 2, -1);
        C.lb_view_edit_(1, 2, 11, 1, other), C.lb_view_edit_(1, 2, 12, 1, other);   /* (the player's own under SEL + OCT) */
        C.lb_view_edit_(1, 2, 3, 0, f);
        C.lb_button_(LB_PLAY, 1), C.lb_button_(LB_PLAY, 0), run(&C, 22050);
        C.lb_view_(1, &v);
        snprintf(w, sizeof w, "%.16s", f < 96 ? v.flong[f] : "");
        take(D), fn_c = C;
        if (v.bk_fn[0][3] != f) {        /* (not one of this edition's: no key takes it) */
            ok(!C.lb_fn_(f, 1), "no such function here, nothing done", w);
            none++;
            continue;
        }
        fn_go(1, f, 0), kept(0);
        r = fn_go(2, f, 1), kept(1);
        if (!r) {                        /* (a key that does nothing in this edition) */
            fn_go(0, f, 1);
            ok(!memcmp(fn_out[0], fn_out[1], 32 * 1024 * sizeof(float)), "0, and its key does nothing either", w);
            none++;
            continue;
        }
        ok(!memcmp(fn_out[0], fn_out[1], 32 * 1024 * sizeof(float)), "the sound of its key, to the bit", w);
        ok(!memcmp(raw[0], raw[1], C.lb_state_size_()), "what a SAVE keeps, as by its key", w);
        ok(!memcmp(fn_fl[0], fn_fl[1], fn_nfl), "what was saved while it was down, as by its key", w);
        ok(fn_heard[0][f] == fn_heard[1][f], "heard now, as by its key", w);
        if (verb && memcmp(fn_out[0], fn_out[1], 32 * 1024 * sizeof(float)))
            for (n = 0; n < 32 * 1024; n++)
                if (fn_out[0][n] != fn_out[1][n]) { printf("   from %d (%d)\n", n / 1024, n); break; }
        fn_go(0, f, 0);
        heard += memcmp(fn_out[0], fn_out[1], 32 * 1024 * sizeof(float)) != 0;
        /* on no key at all: the same, or 0 and nothing done */
        C.lb_twin_put_(LB_TWIN_STATE, D), C = fn_c;
        C.lb_view_edit_(1, 2, 3, 0, other), C.lb_view_edit_(1, 2, 3, 0, f), take(A);
        memcpy(B, D, nst), memcpy(D, A, nst), fn_go(1, f, 0), memcpy(D, B, nst);   /* (the layout touched in both, or neither) */
        C.lb_twin_put_(LB_TWIN_STATE, D), C = fn_c;
        C.lb_view_edit_(1, 2, 3, 0, other), take(D), fn_c = C;
        take(A);
        if (!C.lb_fn_(f, 1)) {
            same("0 changes nothing", w);
            if (no < 40)
                printf(no++ % 10 ? ", %.12s" : no == 1 ? "  only where a key has it: %.12s" : ",\n    %.12s", w);
        } else {
            fn_go(2, f, 1);
            ok(!memcmp(fn_out[0], fn_out[1], 32 * 1024 * sizeof(float)), "the same with no key for it", w);
            C.lb_twin_put_(LB_TWIN_STATE, NEW);
        }
    }
    printf("\n  functions: %d checks, %d bad; %d of them, %d not in this edition, %d heard here, %d asleep without a key\n", checks, bad, nf, none, heard, no);
    /* two at once, a third refused, each let go by itself */
    C.lb_twin_put_(LB_TWIN_STATE, NEW), run(&C, 4410);
    ok(C.lb_fn_(3, 1) && C.lb_fn_(4, 1) && !C.lb_fn_(6, 1), "two at once, no more", "lb_fn");
    run(&C, 2000), C.lb_fn_on_(fn_heard[0], 128);
    ok(fn_heard[0][3] && fn_heard[0][4], "both heard", "lb_fn");
    ok(C.lb_fn_(3, 0) && !C.lb_fn_(3, 0), "let go once", "lb_fn"), run(&C, 2000), C.lb_fn_on_(fn_heard[0], 128);
    ok(!fn_heard[0][3] && fn_heard[0][4] && C.lb_fn_(6, 1), "the other still down, room for one", "lb_fn");
    C.lb_fn_(4, 0), C.lb_fn_(6, 0), run(&C, 2000), C.lb_fn_on_(fn_heard[0], 128);
    ok(!fn_heard[0][4] && !fn_heard[0][6], "all let go", "lb_fn");
    for (f = 0; f < nf && strcmp(v.flong[f], "SUB DRIVE"); f++)
        ;
    ok(C.lb_fn_(f, 1) && C.lb_fn_(f, 0), "a tap between two milliseconds", "lb_fn"), run(&C, 2000), C.lb_fn_on_(fn_heard[0], 128);
    ok(fn_heard[0][f], "is a press, the switch on", "lb_fn");
    C.lb_fn_(f, 1), C.lb_fn_(f, 0), run(&C, 2000), C.lb_fn_on_(fn_heard[0], 128);
    ok(!fn_heard[0][f], "and again, out", "lb_fn");
    C.lb_twin_put_(LB_TWIN_STATE, NEW);
}

/* ---- lb_x_curve against the sound: a kick too low to clip anywhere, hit from the same state with the EQ and without, how much louder at each frequency
 * ---- */
#define CV_N 60
#define CV_S 44100
static void cv_hit(float *o)             /* (the KICK by itself, a second) */
{
    int i, m;
    C.lb_key_(C.lb_key_index_(1, 0), 1, 100);
    for (i = 0; i < CV_S; i += m) {
        const uint64_t nx = (uint64_t)(C.ms + 1u) * 441u / 10u;
        int k;
        m = C.fr >= nx ? 1 : (int)(nx - C.fr), m = m > CV_S - i ? CV_S - i : m;
        run(&C, m);
        for (k = 0; k < m; k++)
            o[i + k] = st[3 * k];
    }
    C.lb_key_(C.lb_key_index_(1, 0), 0, 0);
}
static double cv_at(const float *x, double hz)   /* (its size at hz) */
{
    const double c = 2.0 * cos(2.0 * 3.14159265358979 * hz / 44100.0);
    double a = 0.0, b = 0.0, t;
    int i;
    for (i = 0; i < CV_S; i++)
        t = (double)x[i] + c * a - b, b = a, a = t;
    return sqrt(a * a + b * b - c * a * b);
}
static void curves(void)
{
    static const lb_xaddr_t LV[6] = {{1, 71, 0, 0}, {1, 69, 0, 0}, {1, 75, 0, 0}, {1, 68, 0, 0}, {1, 80, 0, 0}, {1, 80, 0, 0}};
    static const float LVV[6] = {0.0f, 0.0f, 0.0f, 0.01f, 0.0f, 0.0f};   /* (the click alone, at 1 %: broad, short, far under the drive) */
    static const uint8_t EQ[3] = {89, 90, 92}, NB[3] = {3, 4, 4};
    static const char *const NM[3] = {"PRE EQ", "MID EQ", "KICK EQ"};
    static float off[CV_S], on[CV_S], db[CV_N], top;
    static lb_view_t v;
    double worst[3] = {0}, tm = 0.0, all = 0.0;
    int e, r, i, j, f, nc = 0;
    C.lb_twin_put_(LB_TWIN_STATE, NEW);
    C.lb_view_(1, &v);
    for (f = 0; f < v.nf && strcmp(v.flong[f], "KICK"); f++)
        ;
    C.lb_view_edit_(1, 2, 0, 0, f);
    for (i = 0; i < 6; i++)
        C.lb_x_put_(LV[i], i == 5 ? 3 : 0, LVV[i], 4000, 0);
    run(&C, 4410), take(D), fn_c = C;
    cv_hit(off);
    for (e = 0; e < 3; e++) {
        ok(!C.lb_x_curve_(e, db, CV_N), "flat, a new kick's", NM[e]);
        for (i = 0; i < CV_N; i++)
            all += fabsf(db[i]);
    }
    ok(all == 0.0, "0 dB everywhere", "flat");
    for (r = 0; r < 24; r++) {
        char w[160], *t = w;
        double e1 = 0.0;
        e = r % 3;
        C.lb_twin_put_(LB_TWIN_STATE, D), C = fn_c;
        t += sprintf(t, "%s", NM[e]);
        for (j = 0; j < NB[e]; j++) {
            const lb_xaddr_t a = {1, EQ[e], 0, (uint8_t)(j + 1)};
            lb_xknob_t kn[4];
            if (r >= 3 && j != r % 3 && !R(3))         /* (that one flat, now and then) */
                continue;
            C.lb_x_put_(a, 0, 0.5f + (R(2) ? 1.0f : -1.0f) * (e == 2 ? 0.05f + 0.4f * (float)R(100) * 0.01f : 0.05f + 0.2f * (float)R(100) * 0.01f), 400, 0);
            if (e < 2 || j < 3)
                C.lb_x_put_(a, 1, (float)R(100) * 0.01f, 400, 0), C.lb_x_put_(a, 2, r % 2 && e < 2 ? 0.28f + (float)R(8) * 0.01f : 0.4f + (float)R(35) * 0.01f, 400, 0);
                                         /* (a SHELF, or a bell: none so sharp it still rings when the kick is over) */
            if (e == 1)                  /* (a PHASE: as its bell; a CLIP is one no more once it clips) */
                C.lb_x_put_((lb_xaddr_t){1, 91, 0, (uint8_t)(j + 1)}, 0, (float)R(2), 9, 0);
            C.lb_x_read_(&a, 1, kn);
            t += sprintf(t, ", %s %s %s", kn[0].val, kn[1].val, kn[2].val);
        }
        take(A);
        tm -= ms_now();
        i = C.lb_x_curve_(e, db, CV_N);
        tm += ms_now(), nc++;
        same("lb_x_curve", w);
        ok(i == 1, "it does something", w);
        C.lb_twin_put_(LB_TWIN_STATE, A);
        run(&C, 4410);
        cv_hit(on);
        for (i = 0; i < CV_N; i++) {
            const double hz = 20.0 * pow(1000.0, (double)i / (CV_N - 1)), a = cv_at(off, hz), h = 20.0 * log10(cv_at(on, hz) / a) - db[i];
            if (fabs(h) > e1)
                e1 = fabs(h);
            if (verb && fabs(h) > 0.3)
                printf("   %.0f Hz: said %.2f, heard %.2f\n", hz, db[i], db[i] + h);
        }
        for (top = 0.0f, i = 0; i < CV_N; i++)
            top = db[i] > top ? db[i] : top;
        if (e == 0 && top > 24.0f)       /* (two bands of the PRE EQ full up at one place: the drive after it is no straight line any more, 29 dB was 4 dB off) */
            continue;
        worst[e] = e1 > worst[e] ? e1 : worst[e];
        ok(e1 < (e ? 0.05 : top > 16.0f ? 1.5 : 0.5), "what the sound has of it", w);   /* (the PRE EQ feeds the drive, never quite straight: 18 dB up was 1.1 dB off) */
    }
    for (e = 0; e < 2; e++) {            /* (a band set, then the EQ's key, PRE EQ's or MID EQ's: flat, and the sound the one of no EQ) */
        const lb_xaddr_t a = {1, EQ[e], 0, 1};
        C.lb_twin_put_(LB_TWIN_STATE, D), C = fn_c;
        for (f = 0; f < v.nf && strcmp(v.flong[f], NM[e]); f++)
            ;
        C.lb_view_edit_(1, 2, 3, 0, f), C.lb_x_put_(a, 0, 0.75f, 400, 0);
        ok(C.lb_x_curve_(e, db, CV_N) == 1 && db[CV_N / 5] > 3.0f, "on", NM[e]);
        ok(C.lb_fn_(f, 1), "its key", NM[e]), run(&C, 500), C.lb_fn_(f, 0), run(&C, 3910);
        i = C.lb_x_curve_(e, db, CV_N);
        for (all = 0.0, j = 0; j < CV_N; j++)
            all += fabsf(db[j]);
        ok(!i && all == 0.0, "off by its key: flat", NM[e]);
        cv_hit(on);
        ok(fabs(20.0 * log10(cv_at(on, 80.0) / cv_at(off, 80.0))) < 0.01, "off by its key: not heard", NM[e]);
    }
    printf("  curves: %d checks, %d bad; at most %.3f dB off the sound (PRE EQ), %.3f (MID EQ), %.3f (KICK EQ); %d points %.3f ms\n", checks, bad, worst[0], worst[1], worst[2], CV_N, tm / nc);
    C.lb_twin_put_(LB_TWIN_STATE, NEW);
}

/* (29 Dec 2026) a drum's LAB: a knob said to be heard changes the drum, one said not to be, nothing of it (each value in turn, the
 * drum heard alone; under -75 dB nothing) */
static void lab_says(void)
{
    enum { NF = 13230 };
    static float o[2][2 * NF];
    static uint8_t blob[1 << 14];
    static lb_xpart_t p[128];
    int t, v, i, j, k, m, n, x, nk = 0, off = 0, mute = 0;
    if (C.lb_drum_size_() > sizeof blob)
        return;
    for (t = 0; t < 24; t++) {
        lb_xaddr_t s = {2, 11, 0, 0};
        v = t % 3, s.b = (uint8_t)(v + 1);
        C.lb_twin_put_(LB_TWIN_STATE, NEW);
        if (t > 2)
            pick(s, 0, 5 + R(20));       /* (past the break's own hits: no LAB) */
        n = C.lb_x_parts_(v + 1, p, 128);
        for (i = 0; t > 5 && i < 6; i++) {
            const lb_xpart_t *q = &p[R(n)];
            if (q->ad.a >= 4 && q->ad.a < (v ? 9 : 10))
                pick(q->ad, R(4), R(50));
        }
        s.a = v ? 6 : 4, pick(s, 2, 3 + R(9));   /* (its CR TIME: the LAB's own voice from here on, whose sums round otherwise than a drum's with none) */
        run(&C, 1500), take(D);
        C.lb_drum_read_(v, -1, blob), C.lb_drum_render_(v, blob, o[0], NF);
        for (i = 0; i < n; i++) {
            lb_xsay_t y;
            lb_xknob_t kn[4];
            if (p[i].ad.a < 4 || p[i].ad.a > (v ? 8 : 9))
                continue;
            for (k = 0; k < 4; k++) {
                char w[128];
                double most = 0.0, all = 1e-12;
                C.lb_twin_put_(LB_TWIN_STATE, D);
                C.lb_x_read_(&p[i].ad, 1, kn), C.lb_x_say_(&p[i].ad, 1, &y);
                if (y.st[k] > 1 || (!strcmp(kn[k].name, "FADE") && !y.st[k]) ||   /* (a GATE may close past the end of the drum) */
                    (m = C.lb_x_list_(p[i].ad, k, &L)) < 2)
                    continue;
                for (j = 0; j < 8; j++) {
                    double d = 0.0;
                    if (!strcmp(kn[k].name, "CR TIME") && !((L.o.cur + 1 + j * (m > 8 ? m / 8 : 1)) % m))
                        continue;        /* (back at its 0, the only thing set in a LAB: the drum leaves the LAB's voice, and a hat's own differs a little, -22 dB at most seen) */
                    C.lb_twin_put_(LB_TWIN_STATE, D);
                    C.lb_x_pick_(p[i].ad, k, L.o.v[(L.o.cur + 1 + j * (m > 8 ? m / 8 : 1)) % m], 0);
                    C.lb_drum_read_(v, -1, blob), C.lb_drum_render_(v, blob, o[1], NF);
                    for (x = 0, all = 1e-12; x < 2 * NF; x++)
                        d += (double)(o[0][x] - o[1][x]) * (o[0][x] - o[1][x]), all += (double)o[0][x] * o[0][x];
                    most = d > most ? d : most;
                }
                snprintf(w, sizeof w, "%.20s %.20s, %.20s = %.20s (%.31s)", p[i].sect, p[i].part, kn[k].name, kn[k].val, y.why[k]);
                ok(!y.st[k] || most <= 3e-8 * all, "said not to be heard, it is", w);
                mute += !y.st[k] && most <= 3e-8 * all;
                nk++, off += y.st[k];
            }
        }
    }
    C.lb_twin_put_(LB_TWIN_STATE, NEW);
    ok(mute * 40 <= nk, "a LAB's knobs that change nothing say why", "");   /* (one in forty may: another part covers it in that very sound) */
    printf("  labs: %d checks, %d bad; %d knobs of the drums' LABs, %d of them a part that is off, %d that change nothing without a word\n", checks, bad, nk, off, mute);
}
/* (29 Dec 2026) no reason names a knob by the name others have too, nor a button, a page of the FM-1's */
static void plain_says(void)
{
    static const char *const NOT[] = {"LEVEL IS OFF", "TYPE IS OFF", "MODE IS OFF", "ATTACK IS OFF", "X FREQ IS OFF", "DB IS AT 0", "AMOUNT IS OFF", "WHEN IS OFF", "HOME", "TURN ", "MORE", "EDIT", "LAB",
                                      "PLAYS WITH 4 OR 8", "K1", "K2", "K3", "K4", "ALGORITHM", "PRESETS", "SELECT"};
    int kind, i, j, k, w, n = 0;
    for (C.lb_twin_put_(LB_TWIN_STATE, NEW), kind = 1; kind < 9; kind++, kind == 5 ? C.lb_twin_put_(LB_TWIN_STATE, D) : (void)0)   /* (as it comes, then after more_says's hands) */
        for (i = 0; i < 116; i++)
            for (j = 0; j < 14; j++) {
                lb_xaddr_t a = {(uint8_t)((kind - 1) % 4 + 1), (uint8_t)i, (uint8_t)j, 0};
                lb_xknob_t kn[4];
                lb_xsay_t y;
                C.lb_x_read_(&a, 1, kn);
                C.lb_x_say_(&a, 1, &y);
                for (k = 0; k < 4; k++)
                    for (w = 0; kn[k].name[0] && y.why[k][0] && w < (int)(sizeof NOT / sizeof NOT[0]); w++, n++)
                        ok(!strstr(y.why[k], NOT[w]), "a reason that names what isn't in the window", y.why[k]);
            }
    C.lb_twin_put_(LB_TWIN_STATE, NEW);
    printf("  reasons: %d checks, %d bad; %d words looked for\n", checks, bad, n);
}
/* the KICK's MORE, the same way: a kick of each SUB, PUNCH and HIT, its SCREAM as it comes; what each says of its layers' effects, SCREAM's and SUB's old knobs */
static void more_says(void)
{
    enum { NF = 13056 };
    static const uint8_t AT[] = {101, 102, 103, 104, 111, 112};
    static const lb_xaddr_t SND = {1, 64, 0, 0}, SCR = {1, 82, 0, 0};
    static float o[2][2 * NF];
    int t, i, j, k, m, x, f, nk = 0, off = 0, mute = 0;
    for (t = 0; t < 14; t++) {
        uint32_t ms;
        uint64_t fr;
        C.lb_twin_put_(LB_TWIN_STATE, NEW);
        for (k = 1; t && k < 4; k++)
            pick(SND, k, t + R(3));
        if (t & 1)
            pick(SCR, 1 + R(3), 10 + R(30));
        for (i = 0; i < 4; i++) {        /* (its effects on, one in two) */
            const lb_xaddr_t e = {1, AT[i], 0, 0};
            if (R(2))
                pick(e, 1, 1 + R(4));
        }
        run(&C, 1500), take(D), ms = C.ms, fr = C.fr;
        for (i = 0; i < (int)sizeof AT; i++)
            for (k = 1; k < 4; k++) {
                const lb_xaddr_t a = {1, AT[i], 0, 0};
                char w[128];
                double most = 0.0, all = 1e-12;
                lb_xsay_t y;
                lb_xknob_t kn[4];
                C.lb_twin_put_(LB_TWIN_STATE, D);
                C.lb_x_read_(&a, 1, kn), C.lb_x_say_(&a, 1, &y);
                if (y.st[k] > 1 || (!strcmp(kn[k].name, "WET") && !y.st[k]) ||   /* (a FILTER wide open: as if it had none) */
                    (m = C.lb_x_list_(a, k, &L)) < 2)
                    continue;
                for (j = 0; j < 6; j++) {
                    double d = 0.0;
                    C.lb_twin_put_(LB_TWIN_STATE, D), C.ms = ms, C.fr = fr;
                    if (j)
                        C.lb_x_pick_(a, k, L.o.v[(L.o.cur + 1 + (j - 1) * (m > 5 ? m / 5 : 1)) % m], 0);
                    run(&C, 8192), C.lb_drum_hit_(0);
                    for (f = 0; f < NF; f += 256)
                        run(&C, 256), memcpy(o[j != 0] + 2 * f, lr, 256 * 2 * sizeof(float));
                    for (x = 0, all = 1e-12; j && x < 2 * NF; x++)
                        d += (double)(o[0][x] - o[1][x]) * (o[0][x] - o[1][x]), all += (double)o[0][x] * o[0][x];
                    most = d > most ? d : most;
                }
                snprintf(w, sizeof w, "%d MORE %.20s = %.20s (%.31s)", AT[i], kn[k].name, kn[k].val, y.why[k]);
                ok(!y.st[k] || most <= 3e-8 * all, "said not to be heard, it is", w);
                mute += !y.st[k] && most <= 3e-8 * all;
                nk++, off += y.st[k];
            }
        C.ms = ms, C.fr = fr;
    }
    C.lb_twin_put_(LB_TWIN_STATE, NEW);
    ok(mute * 40 <= nk, "the kick's MORE that changes nothing says why", "");
    printf("  MORE: %d checks, %d bad; %d knobs, %d of them not heard, %d that change nothing without a word\n", checks, bad, nk, off, mute);
}
int main(int argc, char **argv)
{
    static uint8_t *bank;
    long n = 0;
    int i, k, r;
    double t0 = ms_now();
    verb = getenv("WV") != 0;
    FILE *f = argc > 2 ? fopen(argv[2], "rb") : 0;
    if (!f || !load(&C, argv[1]) || !load(&S, argv[1]))
        return puts("wintest LIBRARY BANK [seed]"), 2;
    fseek(f, 0, SEEK_END), n = ftell(f), rewind(f);
    bank = malloc((size_t)n);
    n = (long)fread(bank, 1, (size_t)n, f);
    fclose(f);
    rs = argc > 3 ? (uint32_t)atoi(argv[3]) * 2654435761u | 1u : 1u;
    C.lb_bank_(bank, (uint32_t)n);
    C.lb_init_(100);
    C.ms = 100;
    C.fr = 4410;
    run(&C, 4410);
    S.lb_bank_(bank, (uint32_t)n), S.lb_init_(100);
    ok(C.lb_abi_() == LB_ABI, "the version", "the start");
    nst = C.lb_twin_size_(LB_TWIN_STATE);
    A = malloc(nst), B = malloc(nst);
    D = malloc(nst);
    for (i = 0; i < 4; i++)
        raw[i] = malloc(C.lb_state_size_()), plain[i] = malloc(C.lb_state_size_());
    NEW = malloc(nst);
    run(&C, 44100), take(NEW);
    addresses();
    printf("%d addresses\n", nad);
    for (r = 0; r < 4; r++) {
        reads();
        if (r == 1)
            C.lb_button_(LB_PLAY, 1), C.lb_button_(LB_PLAY, 0);
        for (i = 0; i < 40; i++)
            hand(&C), run(&C, 200 + R(900));
        let_go(&C);
        run(&C, 4410);
    }
    printf("  read: %d checks, %d bad, %.1f s\n", checks, bad, (ms_now() - t0) * 1e-3);
    for (r = 0; r < 2; r++) {
        for (i = 0; i < nad; i++)
            for (k = 0; k < 4; k++)
                values(i, k);
        band_test();
        no_number();
        for (i = 0; i < 60; i++)         /* (once more on another sound) */
            hand(&C), run(&C, 200);
        let_go(&C), run(&C, 4410);
    }
    printf("  values: %d checks, %d bad, %.1f s\n", checks, bad, (ms_now() - t0) * 1e-3);
    hands(), hands();
    printf("  hands: %d checks, %d bad, %.1f s; %ld changes undone, %ld ways compared with lb_x_turn\n", checks, bad, (ms_now() - t0) * 1e-3, nhand, nturn);
    looks(20);
    printf("  looks: %d checks, %d bad, %.1f s; %ld steps heard as said (the break %ld, the pattern %ld, BRK SEQ %ld, SPLIT %ld, CHAOS %ld, FILL %ld, %ld of them as it began); %ld patterns written, "
           "%ld steps they can't say\n", checks, bad, (ms_now() - t0) * 1e-3, nstep, nwho[0], nwho[1], nwho[2], nwho[3], nwho[4], nwho[5], nlate, nkept, ncant);
    drops();
    lab_says();
    more_says();
    plain_says();
    functions();
    curves();
    pictures();
    printf("  pictures: %d checks, %d bad, %.1f s; %ld of %ld moved\n", checks, bad, (ms_now() - t0) * 1e-3, nmoved, npic);
    printf("lb_x_list %.3f ms, worst %.2f (%s); lb_x_put %.2f us a detent\n", t_list / (double)n_list, t_worst, w_worst, 1e3 * t_put / (double)detents);
    {
        static lb_xsay_t say[256];
        static lb_xaddr_t ad[256];
        double t;
        for (i = 0; i < 160; i++)
            ad[i] = AD[i % nad].a;
        t = ms_now();
        for (i = 0; i < 100; i++)
            C.lb_x_say_(ad, 160, say);
        printf("%ld gauges asked, %ld between two detents\n", nput, near_n);
        printf("lb_look %.3f ms; ", t_look / (double)n_look);
    printf("lb_x_say for 160 %.3f ms", (ms_now() - t) * 0.01);
        t = ms_now();
        for (i = 0; i < 1000; i++)
            C.lb_pic_sig_(i & 3);
        printf("; lb_pic_sig %.2f us\n", ms_now() - t);
    }
    printf("wintest: %d checks, %d bad\n", checks, bad);
    return bad != 0;
}
