/* LOAF BREAKER: every setting's values as the VST's menus see them (lb_scan / lb_options / lb_fx_list over every page),
 * JSON lines for the firmware's Studio (its app/site/editor_opts.js). gcc -Icore core/optdump.c build/liblbcore.so */
#include <stdio.h>
#include <string.h>
#include "lbcore.h"
static void run(int ms) { for (int i = 0; i < ms; i++) lb_ms(i % 15 == 0); }
static void tap(int b) { lb_button(b, 1); run(2); lb_button(b, 0); run(120); }
static void seltap(int b) { lb_button(LB_SEL, 1); run(20); tap(b); lb_button(LB_SEL, 0); run(120); }
static lb_opts_t o;
static lb_part_t p[40];
static void js(const char *s) { putchar('"'); for (; *s; s++) { if (*s == '"' || *s == '\\') putchar('\\'); putchar(*s); } putchar('"'); }
static void dump_tab(const char *who)
{
    lb_model_t m;
    lb_model(&m);
    int n = lb_scan(p, 40);
    { static char fx[64][16]; int cur = 0, nf = lb_fx_list(fx, 64, &cur);
      if (nf > 0) { printf("{\"fxlist\":"); js(who); printf(",\"tab\":"); js(m.tab_on >= 0 ? m.tabs[m.tab_on] : ""); printf(",\"v\":[");
        for (int j = 0; j < nf; j++) { if (j) putchar(','); js(fx[j]); } printf("]}\n"); } }
    for (int i = 0; i < n; i++)
        for (int k = 0; k < 4; k++) {
            if (!p[i].kname[k][0]) continue;
            int c = lb_options(i, k, &o);
            if (c <= 0) continue;
            printf("{\"who\":"); js(who); printf(",\"dom\":"); js(m.dom);
            printf(",\"tab\":"); js(m.tab_on >= 0 && m.tab_on < m.ntabs ? m.tabs[m.tab_on] : "");
            printf(",\"part\":"); js(p[i].part); printf(",\"knob\":"); js(p[i].kname[k]);
            printf(",\"k\":%d,\"n\":%d,\"wrap\":%d,\"more\":%d,\"v\":[", k, o.n, o.wrap, o.more);
            for (int j = 0; j < o.n; j++) { if (j) putchar(','); js(o.v[j]); }
            printf("]}\n");
        }
}
static void tabs(const char *who)
{
    lb_model_t m;
    lb_model(&m);
    for (int t = m.tab_on; t > 0; t--) { lb_turn(LB_SELECT, -1); run(150); }
    lb_model(&m);
    int nt = m.ntabs;
    fprintf(stderr, "  %s tabs %d from %d\n", who, nt, m.tab_on);
    for (int t = 0; t < nt; t++) {
        dump_tab(who);
        if (t < nt - 1) { lb_turn(LB_SELECT, 1); run(150); }
    }
}
static void dump_fx(void)
{
    static char fx[64][16];
    for (int e = 0; e < 16; e++) {
        int cur = 0, nf = lb_fx_list(fx, 64, &cur);
        if (nf <= 0) return;
        int n = lb_scan(p, 40);
        for (int i = 0; i < n; i++)
            for (int k = 0; k < 4; k++) {
                if (!p[i].kname[k][0]) continue;
                if (lb_options(i, k, &o) <= 0) continue;
                printf("{\"who\":\"FX\",\"dom\":\"\",\"tab\":\"\",\"part\":"); js(fx[cur]); printf(",\"pi\":%d,\"pname\":", i); js(p[i].part);
                printf(",\"knob\":"); js(p[i].kname[k]);
                printf(",\"k\":%d,\"n\":%d,\"wrap\":%d,\"more\":%d,\"v\":[", k, o.n, o.wrap, o.more);
                for (int j = 0; j < o.n; j++) { if (j) putchar(','); js(o.v[j]); }
                printf("]}\n");
            }
        lb_turn(LB_PRESET, 1); run(150);
    }
}
int main(void)
{
    lb_model_t m;
    lb_init(5000); run(300);
    tap(LB_EDIT); run(200);
    lb_model(&m); fprintf(stderr, "now %s %s\n", m.dom, m.label);
    tabs("KICK");
    for (int g = 0; g < 4; g++) { lb_model(&m); fprintf(stderr, "src %s drum %d\n", m.label, m.drum); if (!strcmp(m.label, "DRUMS")) break; seltap(LB_EDIT); }
    for (int g = 0; g < 4 && m.drum != 1; g++) { tap(LB_EDIT); lb_model(&m); }
    for (int d = 0; d < 3; d++) {
        static const char *W[] = {"?", "SN", "HH", "CP"};
        lb_model(&m);
        fprintf(stderr, "%s drum %d\n", m.label, m.drum);
        tabs(W[m.drum & 3]);
        tap(LB_EDIT); run(150);
    }
    lb_model(&m);
    for (int g = 0; g < 4 && strcmp(m.label, "BREAK"); g++) { seltap(LB_EDIT); lb_model(&m); }
    fprintf(stderr, "now %s\n", m.label);
    tabs("BREAK");
    int B[] = {LB_HOME, LB_SEQ, LB_ENV, LB_LFO, LB_FX, LB_ARP, LB_GLO};
    for (int i = 0; i < 7; i++) {
        tap(B[i]); run(150); lb_model(&m);
        fprintf(stderr, "dom %s\n", m.dom);
        tabs(m.dom);
        if (B[i] == LB_FX) { for (int t = m.tab_on; t > 0; t--) { lb_turn(LB_SELECT, -1); run(150); } dump_fx(); }
    }
    return 0;
}
