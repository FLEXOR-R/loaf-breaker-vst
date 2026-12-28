/* LOAF BREAKER VST (28 Dec 2026): the one window's settings (lbwin.c): wintest LIBRARY BANK [seed].
 * Everything asked here (lbcore.h, ABI 37) against what the core itself says or plays; whatever only reads leaves it as it was. */
#define ALL(X) X(lb_bank) X(lb_init) X(lb_ms) X(lb_audio_ex) X(lb_abi) X(lb_key) X(lb_button) X(lb_turn) X(lb_step) X(lb_set) X(lb_tempo) X(lb_break_go) \
    X(lb_breaks) X(lb_bseq_edit) X(lb_sk_n) X(lb_sk_set) X(lb_x_parts) X(lb_x_read) X(lb_x_turn) X(lb_x_step) X(lb_x_options) X(lb_x_say) X(lb_x_vsay) \
    X(lb_x_list) X(lb_x_put) X(lb_x_pick) X(lb_x_fx_list) X(lb_pic) X(lb_pic_sig) X(lb_twin_size) X(lb_twin_take) X(lb_twin_put) X(lb_twin_serial) \
    X(lb_state_size) X(lb_state_get) X(lb_state_at) X(lb_state_diff) X(lb_state_step) X(lb_state_put) X(lb_roles)
#include "testcore.h"
static core_t C, S;                      /* the one that plays; the silent one, which says what a SAVE keeps */
static uint8_t *A, *B, *D, *raw[4], *plain[4];   /* the whole state, before, after, kept; what a SAVE keeps, as it is and to compare */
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
        for (b = 0; b < 12; b++) {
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

/* ---- READ: nothing moves ---- */
static lb_xlist_t L, M;
static double t_list, t_worst;
static long n_list;
static const char *w_worst = "";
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
            C.lb_x_pick_(a, k, L.o.v[x ? 0 : n - 1], 0);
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
        kept(0);
        if (!C.lb_x_pick_(a, k, L.o.v[(L.o.cur + 1 + R(L.o.n - 1)) % L.o.n], 0))
            continue;
        run(&C, 1500);
        kept(1);
        d = C.lb_state_diff_(plain[0], plain[1]);
        want = a.kind == 1 ? 1u << LB_ST_KICK | (strstr(AD[i].name, " FX") ? 1u << LB_ST_FX : 0u) |
               (strstr(AD[i].name, "METER") ? 1u << LB_ST_SETUP : 0u) :   /* (an effect left is remembered with the effects; 2ND CORE is SETUP's) */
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
        for (i = 0; i < 60; i++)         /* (once more on another sound) */
            hand(&C), run(&C, 200);
        let_go(&C), run(&C, 4410);
    }
    printf("  values: %d checks, %d bad, %.1f s\n", checks, bad, (ms_now() - t0) * 1e-3);
    hands(), hands();
    printf("  hands: %d checks, %d bad, %.1f s; %ld changes undone, %ld ways compared with lb_x_turn\n", checks, bad, (ms_now() - t0) * 1e-3, nhand, nturn);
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
        printf("lb_x_say for 160 %.3f ms", (ms_now() - t) * 0.01);
        t = ms_now();
        for (i = 0; i < 1000; i++)
            C.lb_pic_sig_(i & 3);
        printf("; lb_pic_sig %.2f us\n", ms_now() - t);
    }
    printf("wintest: %d checks, %d bad\n", checks, bad);
    return bad != 0;
}
