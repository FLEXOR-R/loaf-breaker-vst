/* LOAF BREAKER VST: the firmware's core (fm1-base's host/rfm1.c: the host simulator as a library, compiled natively
 * here, with the whole app: plat_host.c, app.c and its pages) and the C API of lbcore.h over its panel. */
#define _GNU_SOURCE 1
#include <stdint.h>
const uint8_t *lb_bank_ptr;              /* (LB_BIG: the break bank the plugin loads, breaks.bank; app.c reads it) */
uint32_t lb_bank_len;
/* (9 Dec 2026, FLEXOR: "quand je rec dans Ableton, le pattern MIDI s'ajoute, mais rien n'est dessiné dedans") what the
 * player plays, as notes for the DAW (ABI 29, lb_perf_out): the firmware's own calls that sound a slice or a drum by
 * hand (a white key, MIDI in, KCK SNR HAT CLP, REC's drum lane, a drum heard on its page) pass through these taps; the
 * sequencer's hits do not (the render's own) */
#define brk_key lb_tap_brk_key
#define kick_hit lb_tap_kick_hit
#define perc_hit lb_tap_perc_hit
void lb_tap_brk_key(int slice, int down);
void lb_tap_kick_hit(void);
void lb_tap_perc_hit(uint32_t voice);
/* (28 Dec 2026) the pictures of the FM-1's own KICK and DRUMS pages: a hit worked out whole in one frame here (plat_ms stands still in
 * a frame: nothing cuts it into slices), 3 ms and more on the audio thread at each knob's detent. Nobody looks at them unless the FM-1's
 * screen is shown (lb_eyes): the window's pictures are lb_pic's. Said done at once, so all that waits for them (LEVEL's
 * measure) goes on at the very frame it did */
#define kick_pic_step lb_tap_kick_pic_step
#define perc_pic_step lb_tap_perc_pic_step
int lb_tap_kick_pic_step(uint32_t ticks);
int lb_tap_perc_pic_step(uint32_t ticks);
#define kick_render lb_tap_kick_render   /* (28 Dec 2026: all that is played, for the MIDI clip dragged out: lbheard.c) */
#define kick_pitches lb_tap_kick_pitches
#define perc_render lb_tap_perc_render
#define brk_render lb_tap_brk_render
#ifdef _WIN32                            /* (26 Dec 2026: the simulator's scan of every setting, ui/studio.c `edxscan`, a scenario's and never the
                                          * plugin's, tries each in a copy of the process: Windows has no fork, and the library didn't link) */
#define fork lb_no_fork
#define waitpid lb_no_waitpid
#define WORD lb_fw_word                  /* (31 Dec 2026: the firmware's table of a drop's words, ui/drop2.c; windows.h, lbsnap.c, has a type of that name) */
#endif
#include "rfm1.c"
#ifdef _WIN32
#undef fork
#undef waitpid
#undef WORD
int lb_no_fork(void) { return -1; }
int lb_no_waitpid(int p, int *st, int o) { (void)p; (void)o; *st = 0; return -1; }
#endif
#undef brk_key
#undef kick_hit
#undef perc_hit
#undef kick_pic_step
#undef perc_pic_step
int kick_pic_step(uint32_t ticks);
int perc_pic_step(uint32_t ticks);
#undef kick_render
#undef kick_pitches
#undef perc_render
#undef brk_render
void kick_render(float *out, uint32_t n, const uint16_t *at, uint32_t nat);
void kick_pitches(const float *pm);
void perc_render(float *out, uint32_t n, const uint16_t *at, const uint8_t *who, uint32_t nat);
void brk_render(float *out, uint32_t n);
static uint8_t lb_blind;                 /* (the FM-1's screen not shown: lb_eyes) */
/* (28 Dec 2026) a page's picture of its sound, 3 to 4 ms of the kick or of a drum heard: the FM-1 works out a slice a frame, by the
 * clock, which stands still during a frame here: the whole of it in one, on the audio thread. Its page's own slices (256 ticks; the
 * Studio's are 4096) say "done" at once now, the picture as it was, and it is worked out between the frames, a few slices a
 * millisecond (lb_pic_go), then shown; the screen not shown, not at all */
static uint8_t lb_pj;                    /* under way: 1 the kick's, 2 a drum's */
static int lb_pic_later(uint8_t which)
{
    lb_pj = lb_blind ? 0u : which;
    memcpy(kv_rgb_n, kv_rgb, sizeof kv_rgb);   /* (what the page takes now: what it shows; each column written whole, later) */
    if (which == 1u)
        memcpy(kv_hz_n, kv_hz, sizeof kv_hz);
    return 1;
}
int lb_tap_kick_pic_step(uint32_t ticks)
{
    if (ticks == 256u)
        return lb_pic_later(1u);
    if (lb_pj)                           /* (the Studio's, in the same room: the page's again after it) */
        lb_pj = 0u, kv_sig = pw_sig = 0u;
    return kick_pic_step(ticks);
}
int lb_tap_perc_pic_step(uint32_t ticks) { return ticks == 256u ? lb_pic_later(2u) : perc_pic_step(ticks); }
static void lb_pic_go(int frame)
{
    int k = 4;
    if (!lb_pj)
        return;
    if (lb_blind || ui.page != (lb_pj == 1u ? PG_KICK : PG_PERC)) {   /* (left: again when it is back) */
        lb_pj = 0u;
        kv_sig = pw_sig = 0u;
        return;
    }
    if (frame) {                         /* (one at a time: a knob turning, the next begun as this one is whole) */
        if (lb_pj == 1u)
            kv_sig = kv_sig_now();
        return;
    }
    while (!(lb_pj == 1u ? kick_pic_step(256u) : perc_pic_step(256u)))
        if (!--k)
            return;
    memcpy(kv_rgb, kv_rgb_n, sizeof kv_rgb);
    if (lb_pj == 1u) {
        memcpy(kv_hz, kv_hz_n, sizeof kv_hz);
        kv_sig = kv_job_sig;
    }
    lb_pj = 0u;
    ui.redraw |= RG_BLOCKS;
}
void brk_key(int slice, int down);
void kick_hit(void);
void perc_hit(uint32_t voice);
#if !(defined FM1B_CPU2 && FM1B_CPU2)     /* (the FM-1's second core: none here, SETUP's line asks all the same) */
int plat_cpu2_on(void) { return 0; }
int plat_cpu2_set(int on) { (void)on; return -1; }
#endif
#include "lbcore.h"
#include "fm1sync.c"
#include "lbitem.c"
#include "lbsnap.c"
static uint8_t tw_stale;                 /* (the flash image is older than the store: written out again when it is asked for, lb_flash_get) */
extern uint8_t brk_roles_half;           /* (dsp/brk.c) */
void lb_eyes(int on)
{
    if (lb_blind == !on)
        return;
    lb_blind = !on;
    if (on) {                            /* (looked at again: the picture of the page in hand worked out) */
        kv_job = pw_job = lb_pj = 0u;
        kv_sig = pw_sig = 0u;
        ui.redraw |= RG_BLOCKS;
    }
}
void lb_bank(const uint8_t *p, uint32_t n) { lb_bank_ptr = n >= 16u ? p : 0; lb_bank_len = n; }
int lb_abi(void) { return LB_ABI; }
static uint32_t lb_now;
static int lb_snap_ready(void);
static void lb_fn_in(void), lb_fn_out(void);   /* (lbwin.c lb_fn: a function pressed by itself) */
static int32_t lb_nav[3];                /* SELECT, ALGORITHM, PRESET: detents still to hand over, one at a time (the
                                          * pages move a tab a reading, whatever its count) */
void lb_ms(int frame)
{
    if (set.tut == TUT_ASK || hint_on()) /* (a new FM-1's question, TUTORIAL or JUST PLAY, and the TUTORIAL: ui/screen.c; the FM-1's screen says
                                          * them, nobody sees them here: JUST PLAY) */
        hint_put(0);
    alien_due = 0u;                      /* (ANOTHER VERSION'S SAVE: a save's own breaks from another number; here they begin after
                                          * the library, whose length moves with the version: nothing to say) */
    for (int r = 0; r < 3; r++)          /* (the last one read by the app: the next) */
        if (lb_nav[r] && !enc_acc[r] && !rf_panel.enc[rf_panel.enc_id[r]]) {
            int32_t s = lb_nav[r] > 0 ? 1 : -1;
            lb_nav[r] -= s;
            rf_panel.enc[rf_panel.enc_id[r]] += s * rf_panel.enc_dir[r];
        }
    rf_tick(++lb_now);
    lb_fn_in();
    if (rf_store_seen != store_writes)   /* (a SAVE: the flash image, its repacking and its checksum, 0.4 ms, waits until it is asked for,
                                          * lb_flash_get: never on the audio thread) */
        tw_stale = 1u, rf_store_seen = store_writes;
    lb_pic_go(frame);
    if (frame)
        rf_frame();
    else {
        rf_idle();
        if (post_st >= 2u) {             /* (28 Dec 2026: another break's pictures, 3 ms worked out in the one frame that waits for them: a share
                                          * each millisecond before it, 496 steps in 14; that frame finds them done, at the same moment) */
            int k = 36;
            while (k-- > 0 && !wave_step())
                ;
        }
    }
    lb_fn_out();
}
void lb_init(uint32_t ms)
{
    static float sink[2 * 64];
    uint32_t i, due = 0, done = 0;
    rf_init(0);
    for (i = 0; i < ms; i++) {           /* the start screen, silently, the audio drawn as it falls due */
        lb_ms(i % 15u == 0u);
        due = (uint32_t)((uint64_t)(i + 1u) * 44100u / 1000u);
        while (done < due) {
            uint32_t n = due - done > 64u ? 64u : due - done;
            lb_audio(sink, n);
            done += n;
        }
    }
    if (rf_booted && set2.ltok[0] < 0x10u) {   /* (ABI 34: LOAF BREAKER's mark, store_all's, made here once: a project saved
                                          * twice, or by the silent core, is the same to the byte) */
        uint32_t r = (plat_ticks24() ^ plat_ms() * 2654435761u) >> 7;
        set2.ltok[0] = (uint8_t)(0x10u + r % 0xF0u);
        set2.ltok[1] = (uint8_t)(r >> 8);
    }
    sy_boxes_there();
    (void)lb_snap_ready();               /* (28 Dec 2026: the room lb_x_pick looks ahead with, on the audio thread: never asked for there) */
}
void lb_roles(int as_fm1) { brk_roles_half = (uint8_t)(LB_BIGX || as_fm1); }
int lb_roles_now(void) { return brk_roles_half != 0u; }
/* the render's own 24-bit blocks (sim_render, APP_BLOCK frames), to float: no 16-bit step (rf_audio's) on the PC */
static int32_t lb_blk[2 * APP_BLOCK];
static float lb_sb[3][APP_BLOCK];        /* (ABI 21) the block's KICK, DRUMS, BREAK (the firmware's LB_BIG lb_stem) */
static uint32_t lb_blk_at = APP_BLOCK;
void lb_audio_ex(float *lr, float *st, uint32_t frames)
{
    while (frames) {
        uint32_t n, k;
        if (lb_blk_at >= APP_BLOCK) {
            if (rf_booted && !rf_halted) {
                sim_render(lb_blk);
                memcpy(lb_sb, lb_stem, sizeof lb_sb);
            } else {
                memset(lb_blk, 0, sizeof lb_blk);
                memset(lb_sb, 0, sizeof lb_sb);
            }
            lb_blk_at = 0;
        }
        n = APP_BLOCK - lb_blk_at < frames ? APP_BLOCK - lb_blk_at : frames;
        for (k = 0; k < 2u * n; k++)
            lr[k] = (float)lb_blk[2u * lb_blk_at + k] * (1.0f / 8388608.0f);
        if (st) {
            for (k = 0; k < n; k++) {
                st[3u * k] = lb_sb[0][lb_blk_at + k];
                st[3u * k + 1u] = lb_sb[1][lb_blk_at + k];
                st[3u * k + 2u] = lb_sb[2][lb_blk_at + k];
            }
            st += 3u * n;
        }
        lb_blk_at += n;
        lb_frames += n;                  /* (the firmware's LB_BIG: the core's own clock, in frames) */
        lr += 2u * n;
        frames -= n;
    }
}
void lb_audio(float *lr, uint32_t frames) { lb_audio_ex(lr, 0, frames); }
static void lb_key_raw(int k, int down, int vel);
int lb_midi_in(uint32_t pkt)
{
    uint32_t st = pkt >> 8 & 0xFFu, note = pkt >> 16 & 0x7Fu;
    if ((st & 0xE0u) == 0x80u && (st & 0x0Fu) != 0x0Fu && note >= 64u && note < 75u) {
        /* (9 Dec 2026) notes 64..74 the black keys, as lb_perf_out gives them: pressed as long as the note (a clip
         * recorded from the VST's MIDI out plays its black keys again); not the firmware's, nor reported back */
        lb_key_raw((int)BK[note - 64u], (st & 0xF0u) == 0x90u && (pkt >> 24 & 0x7Fu), (int)(pkt >> 24 & 0x7Fu));
        return 1;
    }
    if ((pkt >> 8 & 0xFFu) == 0xF8u && (pkt & 0x0Fu) == 0x0Fu)   /* (a clock tick: the frame it comes in at, ABI 19) */
        lb_tk_ring[lb_tk_w++ % 64u] = lb_frames;
    return rf_midi_in(pkt);
}
void lb_host_tempo(float bpm) { lb_hbpm = bpm; }
int lb_sk_n(void) { return (int)SK_N; }
int lb_sk_name(int f, char *out, int cap)
{
    int i = 0;
    if (f < 0 || f >= (int)SK_N || cap < 1)
        return 0;
    for (; SK_NAME[f][i] && i < cap - 1; i++)
        out[i] = SK_NAME[f][i];
    out[i] = 0;
    return 1;
}
float lb_sk_get(int f) { return f >= 0 && f < (int)SK_N ? sk_norm((uint32_t)f, 0) : 0.0f; }
void lb_sk_set(int f, float v)
{
    if (f >= 0 && f < (int)SK_N)
        mo_put((uint32_t)f, v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v);
}
int lb_midi_out(uint32_t *pkt) { return rf_midi_out_take(pkt); }
/* the taps' notes: slices 48..63 on channel 1 (held as long as the key), drums 36 38 42 46 39 on channel 10 (the
 * MIDI in's own notes, so a clip recorded from them plays the VST the same way); each with the frame it came at */
static struct { uint64_t f; uint32_t m; } lb_pf[256];
static uint32_t lb_pf_w, lb_pf_r, lb_sl_on;
static void hd_hand(uint32_t what);      /* (lbheard.c) */
static void lb_pf_put(uint32_t st, uint32_t note, uint32_t vel)
{
    if (lb_pf_w - lb_pf_r >= 256u)       /* (nobody reading: the oldest dropped) */
        lb_pf_r++;
    lb_pf[lb_pf_w % 256u].f = lb_frames;
    lb_pf[lb_pf_w % 256u].m = st | note << 8 | vel << 16;
    lb_pf_w++;
}
void lb_tap_brk_key(int slice, int down)
{
    if (slice >= 0 && slice < 16) {
        uint32_t b = 1u << slice, v = rf_panel.key_vel[WK[slice]];
        if (down) {
            if (lb_sl_on & b)            /* (pressed again while on: the last one let go first) */
                lb_pf_put(0x80u, 48u + (uint32_t)slice, 0u);
            lb_pf_put(0x90u, 48u + (uint32_t)slice, v ? (v > 127u ? 127u : v) : 100u);
            lb_sl_on |= b;
        } else if (lb_sl_on & b) {       /* (the let-go of every key, on a stop or a page: only those on) */
            lb_pf_put(0x80u, 48u + (uint32_t)slice, 0u);
            lb_sl_on &= ~b;
        }
    }
    brk_key(slice, down);
}
void lb_tap_kick_hit(void)
{
    lb_pf_put(0x99u, 36u, 110u);
    lb_pf_put(0x89u, 36u, 0u);
    hd_hand(LB_HIT_KICK);
    kick_hit();
}
void lb_tap_perc_hit(uint32_t voice)
{
    static const uint8_t N[4] = { 38u, 42u, 39u, 46u };   /* PV_SNARE PV_HAT PV_CLAP, PV_STAB the hat open */
    lb_pf_put(0x99u, N[voice & 3u], 110u);
    lb_pf_put(0x89u, N[voice & 3u], 0u);
    hd_hand(LB_HIT_SNARE + (voice & 3u));
    perc_hit(voice);
}
int lb_perf_out(uint32_t *msg, uint32_t *ago)
{
    if (lb_pf_r == lb_pf_w)
        return 0;
    *msg = lb_pf[lb_pf_r % 256u].m;
    *ago = (uint32_t)(lb_frames - lb_pf[lb_pf_r % 256u].f);
    lb_pf_r++;
    return 1;
}
void lb_button(int b, int down)
{
    uint32_t bit;
    if (b < 0 || b >= RF_NB)
        return;
    bit = 1u << rf_panel.btn_id[b];
    if (down) {
        rf_panel.buttons |= bit;
        rf_panel.buttons_tap |= bit;     /* (a press shorter than a millisecond still counts) */
    } else
        rf_panel.buttons &= ~bit;
}
static uint32_t lb_bk_on;               /* (the black keys' notes on: one note a press, its off once) */
static void lb_pf_put(uint32_t st, uint32_t note, uint32_t vel);
void lb_key(int k, int down, int vel)
{
    for (int j = 0; j < 11; j++)         /* (9 Dec 2026, FLEXOR: "rajoute aussi les touches noires dans le MIDI") a black
                                          * key pressed by the player: notes 64..74 out, held as the key */
        if (k == (int)BK[j]) {
            uint32_t b = 1u << j;
            if (down && !(lb_bk_on & b)) {
                lb_pf_put(0x90u, 64u + (uint32_t)j, vel > 127 ? 127u : vel < 1 ? 100u : (uint32_t)vel);
                lb_bk_on |= b;
            } else if (!down && lb_bk_on & b) {
                lb_pf_put(0x80u, 64u + (uint32_t)j, 0u);
                lb_bk_on &= ~b;
            }
        }
    lb_key_raw(k, down, vel);
}
static void lb_key_raw(int k, int down, int vel)
{
    uint32_t bit;
    if (k < 0 || k >= RF_NKEY)
        return;
    bit = 1u << k;
    rf_panel.key_vel[k] = (uint8_t)(vel > 127 ? 127 : vel < 1 ? 100 : vel);
    if (down) {
        rf_panel.keys |= bit;
        rf_panel.keys_tap |= bit;
    } else
        rf_panel.keys &= ~bit;
}
void lb_turn(int role, int detents)
{
    if (role < 0 || role >= RF_NE - 1)
        return;
    if (role < 3)
        lb_nav[role] += detents;
    else
        rf_panel.enc[rf_panel.enc_id[role]] += detents * rf_panel.enc_dir[role];
}
void lb_turn_hw(int role, int detents)
{
    if (role < 0 || role >= RF_NE - 1 || !detents)
        return;
    rf_panel.enc[rf_panel.enc_id[role]] += detents * rf_panel.enc_dir[role];
    if (role == 0)
        lb_hw_sel = 1u;
}
void lb_ctl_keys(int on)
{
    if (lb_ctl_slices == (uint8_t)(on != 0))
        return;
    lb_ctl_slices = (uint8_t)(on != 0);
    for (int i = 0; i < 16; i++)          /* (what the keys held did on the page before: let go) */
        brk_key(i, 0);
}
void lb_tempo(int detents)
{
    char t[16];
    if (!detents)
        return;
    if (ext_active()) {                  /* (the host's clock has the tempo) */
        app_say("TEMPO", "EXT CLOCK");
        return;
    }
    set.tempo_x10 = (uint16_t)clamp((int32_t)set.tempo_x10 + detents * 10, 400, 3000);
    changed();
    tenths_text(set.tempo_x10, t);
    app_say("BPM", t);
}
void lb_master(int v) { rf_panel.master = v < 0 ? 0 : v > 1023 ? 1023 : v; }
uint32_t lb_screen(uint16_t *px)
{
    uint32_t i;
    if (px)
        for (i = 0; i < RF_LCD_W * RF_LCD_H; i++) {
            uint16_t v = rf_panel.lcd[i];
            px[i] = (uint16_t)(v >> 8 | v << 8);   /* (the panel's high byte first: native order here) */
        }
    return rf_panel.lcd_writes;
}
uint32_t lb_leds(uint8_t *out, uint32_t n)
{
    uint32_t m = sizeof rf_panel.led < n ? (uint32_t)sizeof rf_panel.led : n;
    memcpy(out, rf_panel.led, m);
    return m;
}
void lb_lights(uint32_t *o)
{
    o[0] = lights_b;
    o[1] = lights_glow > 0 ? lights_db : 0u;
    o[2] = lit_keys;
    o[3] = mid_keys;
    o[4] = dim_keys;
    o[5] = (uint32_t)lights_glow;
}
int lb_playing(void) { return playing_now(); }
uint32_t lb_flash_size(void) { return RF_FLASH_SIZE; }
uint32_t lb_flash_store(void) { return PLAT_XDATA0_LO; }
uint32_t lb_flash_get(uint8_t *out, uint32_t n)
{
    if (tw_stale)
        rf_store_seen = store_writes - 1u, tw_stale = 0u;
    rf_flash_sync();
    if (n > RF_FLASH_SIZE)
        n = RF_FLASH_SIZE;
    memcpy(out, rf_flash(), n);
    return n;
}
int lb_flash_set(const uint8_t *in, uint32_t n) { return rf_flash_stage(in, n); }
int lb_breaks(void) { return (int)n_breaks; }
/* (the VST's break browser and playlist: FLEXOR, "une liste déroulante digeste avec des sous-menus ... une playlist de
 * breaks"): each break's name, and one asked for (at the next bar while playing, as ALGORITHM) */
int lb_break_name(int i, char *out, int cap)
{
    const char *n;
    int k = 0;
    if (i < 0 || i >= (int)n_breaks || cap < 1)
        return 0;
    n = break_name((uint32_t)i);
    while (n[k] && k < cap - 1) { out[k] = n[k]; k++; }
    out[k] = 0;
    return 1;
}
void lb_break_go(int i) { if (i >= 0 && i < (int)n_breaks) break_ask((uint32_t)i); }   /* breaks in all (the bank's, the player's) */
void lb_save(void) { store_all(); }   /* the FM-1's SAVE, without its screen: into the flash image */
void lb_sync(int on) { set.clk_in = (uint8_t)(on != 0); }   /* follow the MIDI clock in (the host's) */
LB_API uint32_t lb_debug(void) { return (uint32_t)set.tut | (uint32_t)set.novice << 8 | (uint32_t)ui.page << 16 | (uint32_t)(ui.lobo_t != 0) << 24; }
/* a few of the firmware's values, for the tests and the window: 0 the break playing, 1 the breaks, 2 the per-break data
 * saved (bytes), 3 the break's length (samples), 4 its rate, 5 CHAOS; 6 the kick in hand (0..19), 7 the pattern playing, or the next one
 * (0..63), 8 the drop: 0 none, 1 asked, 2 building, 9 BRK SEQ: 1 heard, 0 off, 2 nothing written in it, 10 a bit each: KICKS OFF, KILL BREAK, ROLL 1/8 1/16 1/32, CHAOS FILL */
LB_API int lb_get(int what)
{
    const brk_break_t *b = brk_get_break();
    switch (what) {
    case 0: return set.brk;
    case 1: return (int)n_breaks;
    case 2: return kx2_size();
    case 3: return b ? (int)b->len : 0;
    case 4: return b ? (int)b->rate : 0;
    case 5: return kx2.chaos[0];
    case 6: return (int)ks_now();        /* (28 Dec 2026: what the DAW's automation follows, read many times a second) */
    case 7: return pat_next >= 0 ? pat_next : (int)pat_cur();
    case 8: return build_p >= 0.0f ? 2 : build_wait ? 1 : 0;
    case 9: return poly_heard() ? 1 : !pl_bare && pl_empty(poly_now, polyx_now) ? 2 : 0;
    case 10: {
        brk_status_t st;
        int i, m = (kick_hold != 0u) | (kbrk_hold != 0u) << 1 | (brk_bcore_moving() != 0u) << 5;
        brk_status(&st);
        for (i = 0; i < 3; i++)
            m |= bkf_lit(PAD_ROLL8 + (uint32_t)i, &st) << (2 + i);
        return m;
    }
    }
    return -1;
}

/* ------------------------------------------------- the VST's own interface: the page's model (lb_model) --- */
static lb_model_t *lb_cap;               /* (the model being filled while draw_tabs runs; 0 otherwise) */
static void lb_copy(char *d, const char *s, uint32_t n)
{
    uint32_t i;
    for (i = 0; s && s[i] && i + 1u < n; i++)
        d[i] = s[i];
    d[i] = 0;
}
static void lb_cap_tab(const char *s, int on)
{
    if (!lb_cap || lb_cap->ntabs >= LB_TABS)
        return;
    lb_copy(lb_cap->tabs[lb_cap->ntabs], s, sizeof lb_cap->tabs[0]);
    if (on)
        lb_cap->tab_on = lb_cap->ntabs;
    lb_cap->ntabs++;
}
static lb_model_t *lb_capc;              /* (4 Dec 2026: the model whose knob cards draw_foot fills, its contexts) */
static void lb_cap_card(uint32_t i, const char *name, const char *v, float norm, int bip, int ctx)
{
    if (!lb_capc || i > 3u)
        return;
    lb_copy(lb_capc->kname[i], name, sizeof lb_capc->kname[i]);
    lb_copy(lb_capc->kval[i], v, sizeof lb_capc->kval[i]);
    lb_capc->knorm[i] = norm;
    lb_capc->kbip[i] = bip != 0;
    lb_capc->kctx[i] = ctx;
}
static void lb_cap_part(const char *label, const char *part)
{
    if (!lb_cap)
        return;
    lb_copy(lb_cap->label, label, sizeof lb_cap->label);
    lb_copy(lb_cap->part, part, sizeof lb_cap->part);
}
/* the plugin's word for each button of the FM-1 (its window's rows since November; the FM-1's own pages are named by their button) */
static const char *lb_dom(uint32_t r)
{
    static const struct { uint8_t b; const char *w; } W[8] = {{B_HOME, "LIVE"}, {B_EDIT, "SOUNDS"}, {B_SEQ, "PATTERN"}, {B_ENV, "SONG"},
                                                              {B_LFO, "MIX"}, {B_FX, "EFFECTS"}, {B_ARP, "ARP"}, {B_GLO, "SYSTEM"}};
    uint32_t i;
    for (i = 0; i < 8u && r < ROWS; i++)
        if (W[i].b == ROW[r].btn)
            return W[i].w;
    return "SOUNDS";                     /* (an old part of the kick's, by its number) */
}
static uint32_t lb_fx_pages(void)        /* the effect in hand's pages; 0: no effect's page */
{
    return ui.page == PG_FX && pg_row() != R_SP ? fx_npages(fx_sl(fx_foc())->type) : 0u;
}
static void lb_part_next(void)           /* the next of the plugin's cards: an effect's MORE and MOD after its MAIN, else the row's next part */
{
    const uint32_t r = pg_row();
    if ((uint32_t)ui.fx_page + 1u < lb_fx_pages()) {
        ui.fx_page++;
        return;
    }
    if (r < ROWS)
        pg_go(r, pg_next(r, pg_part(), 1));
    if (ui.page == PG_FX)
        ui.fx_page = 0u;
}
void lb_model(lb_model_t *m)
{
    brk_status_t st;
    uint32_t i;
    char t[24];
    memset(m, 0, sizeof *m);
    m->tab_on = -1;
    lb_copy(m->dom, lb_dom(pg_row()), sizeof m->dom);
    lb_cap = m;
    draw_tabs();                         /* (the tab strip again: its tabs and part noted; the same pixels) */
    lb_cap = 0;
    {                                    /* (EDIT's three, KICK DRUMS BREAK; else the page's button) */
        static const char *const G[3] = {"KICK", "DRUMS", "BREAK"};
        const uint32_t r = pg_row();
        lb_copy(m->label, !strcmp(m->dom, "SOUNDS") ? G[r < ROWS ? ROW[r].grp % 3u : 0u] : m->dom, sizeof m->label);
        if (lb_fx_pages() > 1u) {        /* (an effect: MAIN, MORE, MOD, or COMP's bands: the plugin's parts) */
            char p[24];
            lb_copy(p, m->part, sizeof p);
            if (p[0] && ui.fx_page)
                text_cat(p, " ");
            text_cat(p, ui.fx_page ? fx_part_name() : p[0] ? "" : "MAIN");
            lb_copy(m->part, p, sizeof m->part);
        }
    }
    brk_status(&st);
    m->sel = ui.sel_foot != 0;
    for (i = 0; i < 4u; i++) {
        t[0] = 0;
        if (m->sel) {
            lb_copy(m->kname[i], SK_NAME[selk_fn(i)], sizeof m->kname[i]);
            selk_value(selk_fn(i), 0, t);
            m->knorm[i] = -1.0f;
        } else {
            lb_copy(m->kname[i], knob_name((int)i), sizeof m->kname[i]);
            knob_value((int)i, t);
            m->knorm[i] = foot_norm((int)i);
        }
        lb_copy(m->kval[i], t, sizeof m->kval[i]);
        m->kctx[i] = m->sel ? 2 : 0;
    }
    lb_capc = m;                         /* (4 Dec 2026, FLEXOR: "la même logique de menu contextuel qui s'affiche et qui
                                          * se surligne sur les 4 effets de knobs": the FM-1's foot as it draws it, its
                                          * contexts: a key held, SEL, REC; the KICK and drums' own cards left as above) */
    draw_foot(&st);
    lb_capc = 0;
    m->locks = (ui.sel_lock ? 1 : 0) | (rm_hold ? 2 : 0) | (rm_lock ? 4 : 0) | (rec_bk() ? 8 : 0);
    {                                     /* BRK SEQ's pattern, as the FM-1's header (screen.c draw_head) */
        char nm[24];
        nm[0] = 0;
        if (bch_run >= 0 || bch_pend >= 0) {   /* (the firmware's 8 Dec 2026: a BRK CHAIN playing or picked, "B1 BP3") */
            chain_name(nm, 1, (uint32_t)(bch_pend >= 0 ? bch_pend : bch_run));
            text_cat(nm, " ");
        }
        pl_name(pl_next != PL_SAME ? pl_next : pl_in(), nm + text_n(nm));   /* (BPn, a ready one, or THE BREAK as it was recorded) */
        if (pl_next != PL_SAME)
            text_cat(nm, ">");
        for (i = 0; i < sizeof m->bp - 1u && nm[i]; i++)
            m->bp[i] = nm[i];
        m->bp[i] = 0;
        m->bp_state = pl_next != PL_SAME ? 2 : poly_heard() ? 1 : 0;
    }
    {                                     /* (ABI 31) the pattern, as the FM-1's header: the chain, then P (screen.c) */
        char t[16];
        t[0] = 0;
        if (ch_run >= 0 || ch_pend >= 0) {
            chain_name(t, 0, (uint32_t)(ch_pend >= 0 ? ch_pend : ch_run));
            text_cat(t, ch_pend >= 0 ? ">" : " ");
        }
        if (ch_pend < 0) {
            uint32_t n = text_n(t);
            t[n] = 'P';
            int_text((int32_t)pat_cur() + 1, t + n + 1);
            if (pat_next >= 0)
                text_cat(t, ">");
        }
        lb_copy(m->pat, t, sizeof m->pat);
        m->pat_state = pat_next >= 0 || ch_pend >= 0 ? 2 : 0;
    }
    {                                     /* (ABI 31) HOME's chain bands, as screen.c draw_wave's */
        uint8_t rows[8];
        int32_t at = -1;
        uint32_t n = ui.trk_on ? 0u : chain_rows(rows, &at);
        m->ch_n = (int)n;
        m->ch_at = (int)at;
        m->ch_drop = -1;
        m->ch_land = 0u;
        for (i = 0; i < n; i++) {
            if (chain_landing(i, n))
                m->ch_land |= 1u << i;
            if (ch_drow == (int8_t)(rows[i] + (chain_brk() ? 8u : 0u)) && (int32_t)i != at)
                m->ch_drop = (int)i;
        }
    }
    for (i = 0; i < 12u; i++) {
        uint32_t f = bk_fn_shown(i);
        if (i == 11u) {                 /* (REC: never a black key since firmware 0.9.93; rec_key_on gone in 0.9.103) */
            lb_copy(m->pad[i], "REC", sizeof m->pad[i]);
            lb_copy(m->padlong[i], rec_bk() ? "SECOND SEL" : "RECORD", sizeof m->padlong[i]);   /* (firmware 0.9.93:
                                          * REC MODE BLACK KEYS, REC as SEL; REC no longer a black key) */
            m->padon[i] = rec_bk() ? rec_mod() != 0 : ui.rec != 0;
            continue;
        }
        lb_copy(m->pad[i], BKF_NAME[f % BKF_N], sizeof m->pad[i]);
        lb_copy(m->padlong[i], BKF_LONG[f % BKF_N], sizeof m->padlong[i]);
        m->padon[i] = f == BKF_ARP && i < 11u ? arpk_on(i) : bkf_lit(f, &st);
    }
    m->playing = playing_now();
    m->step = st.step;
    m->bar16 = st.bar16;
    m->slice = st.slice;
    m->key = st.key;
    m->pos = st.pos;
    m->page = ui.page;
    m->novice = set.novice;
    m->bpm = (float)set.tempo_x10 * 0.1f;
    m->pattern = (int)pat_cur() + 1;
    lb_copy(m->brk, break_name(set.brk), sizeof m->brk);
    {                                    /* the kick and the drums, for the VST's pictures' cards */
        uint32_t p = kpre_mem(set.kslot);
        m->kslot = (int)(set.kslot % KICK_MEMS) + 1;
        const uint8_t *ks[MS_N];         /* (25 Dec 2026: TERROR + SOLID, one MAKE made: fm1sync.c sy_kick_words) */
        for (i = 0; i < MS_N; i++)
            ks[i] = mk_live(i);
        sy_kick_words(ks, p < KICK_PRESETS ? KICK_PRESET_NAME[p] : "COPY", m->kpre, sizeof m->kpre);
        for (i = 0; i < KICK_LAYERS; i++)
            m->klev[i] = set.kick.l[i].level;
        m->klev[4] = (float)kx2_at(set.kslot)->tok * 0.01f;
        for (i = 0; i < 3u; i++) {
            lb_copy(m->dpre[i], pp_now(i), sizeof m->dpre[i]);   /* (29 Dec 2026: a 909 was called BREAK 1, the four hits of the break counted twice) */
            m->dlev[i] = perc_voice(i)->level;
        }
    }
    m->wstyle = (int)ws_style();
    m->drum = ui.page == PG_PERC && ui.einst >= 1u && ui.einst <= 3u ? (int)ui.einst : 0;
    if (plat_ms() < ui.msg_until) {
        lb_copy(m->say[0], ui.msg[0], sizeof m->say[0]);
        lb_copy(m->say[1], ui.msg[1], sizeof m->say[1]);
    }
    m->say_n = ui.msg_until;
    m->skin = (int)skin_idx();
}

/* the break playing's waveform: n columns, each its peak and its low / mid / high energy (one-pole splits, as the
 * strip's wave_build does), normalised; its slices' starts in 0..1 */
uint32_t lb_wave(float *cols, int n, float *slices, int *nslices)
{
    static uint32_t serial;
    static const int16_t *was_pcm;
    static uint32_t was_len;
    const brk_break_t *b = brk_get_break();
    uint32_t i, c;
    float lp1 = 0.0f, lp2 = 0.0f, mx[4] = {1e-9f, 1e-9f, 1e-9f, 1e-9f};
    if (!b || !b->len)
        return serial;
    {                                    /* (the split rewrites the break where it was, as long: a checksum too) */
        static uint32_t was_sum;
        uint32_t sum = (uint32_t)b->nslices * 2654435761u;
        for (i = 0; i < 64u; i++)
            sum = sum * 31u + (uint16_t)b->pcm[(uint32_t)((uint64_t)b->len * i / 64u)];
        for (i = 0; i < (uint32_t)b->nslices && i < 32u; i++)
            sum = sum * 31u + b->slice[i];
        if (b->pcm != was_pcm || b->len != was_len || sum != was_sum) {
            was_pcm = b->pcm, was_len = b->len, was_sum = sum;
            serial++;
        }
    }
    if (!cols || n <= 0)                 /* (the serial alone: has the break changed) */
        return serial;
    for (c = 0; c < (uint32_t)n; c++) {
        uint32_t a = (uint32_t)((uint64_t)b->len * c / (uint32_t)n), z = (uint32_t)((uint64_t)b->len * (c + 1u) / (uint32_t)n);
        float pk = 0.0f, lo = 0.0f, mi = 0.0f, hi = 0.0f;
        for (i = a; i < z; i++) {
            float x = (float)b->pcm[i] * (1.0f / 32768.0f), ax = x < 0.0f ? -x : x;
            lp1 += (x - lp1) * 0.03f;    /* (~200 Hz) */
            lp2 += (x - lp2) * 0.25f;    /* (~2 kHz) */
            if (ax > pk) pk = ax;
            lo += lp1 * lp1;
            mi += (lp2 - lp1) * (lp2 - lp1);
            hi += (x - lp2) * (x - lp2);
        }
        if (z > a) {
            lo = sqrtf(lo / (float)(z - a)), mi = sqrtf(mi / (float)(z - a)), hi = sqrtf(hi / (float)(z - a));
        }
        cols[4 * c] = pk, cols[4 * c + 1] = lo, cols[4 * c + 2] = mi, cols[4 * c + 3] = hi;
        for (i = 0; i < 4u; i++)
            if (cols[4 * c + i] > mx[i]) mx[i] = cols[4 * c + i];
    }
    for (c = 0; c < (uint32_t)n; c++)
        for (i = 0; i < 4u; i++)
            cols[4 * c + i] /= mx[i];
    *nslices = (int)(b->nslices < 32u ? b->nslices : 32u);
    for (i = 0; i < (uint32_t)*nslices; i++)
        slices[i] = (float)b->slice[i] / (float)b->len;
    return serial;
}

/* ---- the pictures (FLEXOR, 25 Nov 2026: "dans le menu kick un vrai visuel sur le kick, une vraie waveform"): the
 * sound as the FM-1 draws it (its own kick_rgb / kick_wave, perc_rgb), as many columns as the window wants; called from
 * the plugin's picture thread (they read the sound's settings, write nothing of the core's) */
#define LB_PIC_MAX 2048
/* (ABI 30, 9 Dec 2026) DISTO's wavetable, the kick playing's, as the FM-1 draws it (ui/kick.c wv_picture): n points of
 * its curve at DISTO's drive, x from -1 to 1 (y), the attack's with SCAN (ya, when not 0; else ya as y), the table and
 * the place ("FAT", "WARM 40"); 1 DISTO on, 0 off */
int lb_wt(float *y, float *ya, int n, char *table, char *place, int cap)
{
    const kick_wv_t *w = kwv_at(set.kslot);
    const kick_t *k = &set.kick;
    uint32_t tb = dt_table(), p = dt_pos();
    float t = (float)(KICK_TERROR(k) > 100u ? 100u : KICK_TERROR(k)) * 0.01f;
    float g = brk_clampf((2.0f + 60.0f * t * t) * brk_exp2f_c((float)(int8_t)KICK_T_DRIVE(k) * 0.04f), 1.0f, 40.0f);
    float pos = (float)p * 0.1f, pa = pos;
    int i, sc = KICK_WV_ON(w) ? w->scan : 0;
    char tx[24];
    if (sc)
        pa = brk_clampf(pos + (float)sc * 0.1f, 0.0f, 8.0f);
    for (i = 0; i < n; i++) {
        float u = ((float)i * 2.0f / (float)(n > 1 ? n - 1 : 1) - 1.0f) * g;
        y[i] = brk_clampf(kick_wt_at(tb, pos, u), -1.0f, 1.0f);
        ya[i] = brk_clampf(kick_wt_at(tb, pa, u), -1.0f, 1.0f);
    }
    if (cap > 0) {
        snprintf(table, (size_t)cap, "%s", WT_TNAME[tb % KICK_WT_TABLES]);
        tx[0] = 0;
        wv_pos_text(tb, (int32_t)p, tx);
        snprintf(place, (size_t)cap, "%s", tx);
    }
    return KICK_TERROR(k) != 0u;
}
/* moves whenever lb_pic's picture would (28 Dec 2026: the whole of what the voice reads, as the FM-1's own, ui/kick.c kv_sig_now; it knew the layers,
 * the LAB and SCREAM alone: a DIRT, an EQ, a TAIL, a SUB of MOTEUR 2 turned and the picture stayed). Nothing written, 25 times a second */
uint32_t lb_pic_sig(int what)
{
    if (what <= 0) {
        const uint32_t m = ks_now();
        kick_ps_t ps = set2.kps[m];
        kick_t k;
        int8_t sy[KS_N];
        uint32_t h = (uint32_t)set.csub ^ (uint32_t)set.tempo_x10 / 10u << 8;   /* (a SUB, a GATE in the tempo; a clock's wobble is none) */
#if LB_AG
        memset(&ps.old[3], 0, 3u);       /* (AUTO GAIN's reading, measured by itself) */
#endif
#define SIG(p) (h = h * 33u ^ sig_of((p), sizeof *(p)))
        kick_now(&k, sy);
        SIG(&k), SIG(&set.kick), SIG(&sy), SIG(&klab.cur), SIG(kx2_at(m)), SIG(kpx_at(m)), SIG(&set2.kwr[m]), SIG(&ps), SIG(kwv_at(m)), SIG(kme_at(m));
#if LB_KM2
        SIG(k2_at(m));
        if (k2_mode(2u) >= KHM_BKICK)     /* (its HIT the break's own) */
            h = h * 33u ^ ((uint32_t)set.brk + 1u);
#endif
        if (klab.cur.src)                /* (STACK: the other kick's attack) */
            SIG(kmem_at(klab.cur.src - 1u)), SIG(ksmem_at(klab.cur.src - 1u));
        return h;
    }
    {
        const uint32_t v = (uint32_t)(what - 1) % 3u;
        static const drum_t D0;
        drum_t d = D0;                   /* (its own padding too) */
        uint32_t h = v | kit_has << 2 | (uint32_t)set.brk << 8;
        drum_get(v, &d);
        SIG(&d), SIG(perc_voice(v));
#undef SIG
        return h;
    }
}
int lb_pic(int what, int n, int ms, float *out)
{
    static uint8_t col[LB_PIC_MAX][4];
    static int8_t px[LB_PIC_MAX];
    int i;
    if (!out || n <= 0)
        return 0;
    n = n > LB_PIC_MAX ? LB_PIC_MAX : n;
    ms = ms < 20 ? 20 : ms > 3000 ? 3000 : ms;
    if (what <= 0) {
        kick_t kk = set.kick;            /* (the whole kick, as heard; nothing of the core's written: another thread) */
        kick_rgb(&kk, col, (uint32_t)n, (uint32_t)ms);
        kick_wave(&kk, px, (uint32_t)n, (uint32_t)ms, 127u);
    } else {
        perc_rgb((uint32_t)(what - 1) % 3u, perc_voice((uint32_t)(what - 1) % 3u), col, (uint32_t)n, (uint32_t)ms);
        memset(px, 0, sizeof px);
    }
    for (i = 0; i < n; i++) {
        out[5 * i] = (float)px[i] * (1.0f / 127.0f);
        out[5 * i + 1] = (float)col[i][0] * (1.0f / 255.0f);
        out[5 * i + 2] = (float)col[i][1] * (1.0f / 255.0f);
        out[5 * i + 3] = (float)col[i][2] * (1.0f / 255.0f);
        out[5 * i + 4] = (float)col[i][3] * (1.0f / 255.0f);
    }
    return n;
}
/* the break playing's min and max, column by column (the detailed waveform: 2 floats a column, -1..1) */
int lb_wave_mm(float *mm, int n)
{
    const brk_break_t *b = brk_get_break();
    int c;
    uint32_t i;
    if (!b || !b->len || !mm || n <= 0)
        return 0;
    for (c = 0; c < n; c++) {
        uint32_t a = (uint32_t)((uint64_t)b->len * (uint32_t)c / (uint32_t)n), z = (uint32_t)((uint64_t)b->len * (uint32_t)(c + 1) / (uint32_t)n);
        int16_t lo = 0, hi = 0;
        for (i = a; i < z; i++) {
            if (b->pcm[i] < lo) lo = b->pcm[i];
            if (b->pcm[i] > hi) hi = b->pcm[i];
        }
        mm[2 * c] = (float)lo * (1.0f / 32768.0f), mm[2 * c + 1] = (float)hi * (1.0f / 32768.0f);
    }
    return n;
}
/* a sound heard alone: 0 the kick, 1..3 SN HH CP */
void lb_drum_hit(int d) { if (d <= 0) kick_hit(); else perc_hit((uint32_t)(d - 1) % 3u); }

static void lb_cp(char *d, const char *s, int n) { int k = 0; if (s) while (k < n - 1 && s[k]) { d[k] = s[k]; k++; } d[k] = 0; }
/* (25 Dec 2026) white key i held on the page shown, as the FM-1 has it (held.c): TIMING and REPEAT on KICKS' sixteenth,
 * nothing on the other fifteen (each a rhythm: KICK KEYS' page), its slice everywhere else */
static int lb_white_f(int i)
{
    const int r = (int)pg_row();
    return r != R_KK ? HK_SLICE + i : i == 15 ? HK_16 : -1;
}
int lb_key_knobs(int black, int i, lb_keyknobs_t *o)
{
    char t[24];
    int k;
    uint32_t f;
    memset(o, 0, sizeof *o);
    if (!black) {
        int w;
        if (i < 0 || i > 15)
            return 0;
        w = lb_white_f(i);
        snprintf(o->fn, sizeof o->fn, w < 0 ? "RHYTHM %d" : "KEY %d", i + 1);
        if (w != HK_SLICE + i) {
            for (k = 0; w >= 0 && k < 4; k++) {
                const char *nm = held_at(w)->name(w, k);
                if (!nm)
                    continue;
                lb_cp(o->name[k], nm, 16);
                t[0] = 0;
                held_at(w)->value(w, k, t);
                lb_cp(o->val[k], t, 20);
                o->n++;
            }
            return 1;
        }
        for (k = 0; k < 4; k++) {
            lb_cp(o->name[k], KEY_KNOB[k], 16);
            key_knob_value(i, k, t);
            lb_cp(o->val[k], t, 20);
        }
        o->n = 4;
        return 1;
    }
    if (i < 0 || i > 11)
        return 0;
    if (i == 11) {                        /* (REC: it records, or the second SEL) */
        lb_cp(o->fn, "REC", 24);
        return 1;
    }
    f = bk_fn((uint32_t)i);
    if (f >= BKF_N)
        return 0;
    if (f == BKF_ARP && i < 11)
        arp_foc = (uint8_t)i;             /* (the ARP key's knobs are the one touched last's: this one) */
    if (f == BKF_NTE && i < 11)
        nte_foc = (uint8_t)i;             /* (8 Dec 2026, the firmware's NTE: each key its own NOTE, TARGET, LATCH) */
    lb_cp(o->fn, BKF_LONG[f], 24);
    for (k = 0; k < 4; k++) {
        const char *nm = pad_knob_name((int)f, k);
        if (!nm)
            continue;
        lb_cp(o->name[k], nm, 16);
        pad_knob_value((int)f, k, t);
        lb_cp(o->val[k], t, 20);
        o->n++;
    }
    return 1;
}
void lb_key_knob_turn(int black, int i, int k, int d)
{
    if (!d || k < 0 || k > 3)
        return;
    if (!black) {
        uint8_t kl = ui.key_layer_;
        int w;
        if (i < 0 || i > 15)
            return;
        if ((w = lb_white_f(i)) != HK_SLICE + i) {
            if (w >= 0 && held_at(w)->name(w, k))
                held_at(w)->turn(w, k, d);
            return;
        }
        ui.key_layer_ = 0u;
        key_knob_turn(i, k, d);
        ui.key_layer_ = kl;
        return;
    }
    if (i < 0 || i > 11 || i == 11)
        return;
    {
        uint32_t f = bk_fn((uint32_t)i);
        if (f >= BKF_N)
            return;
        if (f == BKF_ARP && i < 11)
            arp_foc = (uint8_t)i;
        if (f == BKF_NTE && i < 11)
            nte_foc = (uint8_t)i;
        pad_knob_turn((int)f, k, d);
    }
}
int lb_key_index(int black, int i) { return black ? (i >= 0 && i < 11 ? BK[i] : -1) : (i >= 0 && i < 16 ? WK[i] : -1); }

/* ---- the sequencer (lbcore.h lb_seq, lb_step, lb_patterns) ---- */
static void lb_lane_sound(uint32_t d, char *t)   /* ("KICK 3", "SNARE 1": what the lane plays; no page of the FM-1 says it since the eight pages) */
{
    t[0] = 0;
    text_cat(t, DRUM_NAME[d]);
    text_cat(t, " ");
    int_text((int32_t)(d == DR_KICK ? set.kslot % KICK_MEMS : *perc_slot(d - 1u)) + 1, t + text_n(t));
}
static int lb_bar_copy(uint32_t to)      /* the row in hand onto the same one's bar `to` (0..3): the firmware's own copy and paste, SEL + ARP's, what
                                          * the hand has copied kept */
{
    const __typeof__(clip_bar) was = clip_bar;
    const int8_t bank = clip_bank;
    const uint32_t sl = ui.seq_lane, d = sl_drum(sl), at = sl < SL_KICK ? to : SL_KICK + d * 4u + to;
    if (sl < SL_KICK ? to >= 2u : to >= drum_bars(pat_now(), d)) {
        app_say("COPY", "THE LANE HAS NO SUCH BAR");
        return 0;
    }
    if (at == sl)
        return 0;
    clip_bar.on = 0u;
    bar_copy_paste();
    ui.seq_lane = (uint8_t)at;
    bar_copy_paste();
    clip_bar = was;
    clip_bank = bank;
    return 1;
}
static void lb_clear(uint32_t what)      /* 1 the break's 32 steps, 2 the drums, 4 with their notes and settings; one step back (SEL + SAVE) */
{
    pat_t *p = pat_now();
    uint32_t k;
    undo_mark(UNDO_CLEAR);
    if (what & 1u)
        for (k = 0; k < PAT_STEPS; k++) {
            p->st[k][0] = 1u;
            p->st[k][1] = 0u;
            p->st[k][2] &= what & 4u ? 0u : 0xF8u;
            sroll_set(set.pattern, k, 0u);
        }
    if (what & 2u)
        for (k = SL_KICK; k < NSEQL; k++)
            sl_set(p, k, 0u);
    if (what & 4u) {
        for (k = 0; k < 64u; k++)
            kick_note_set(p, k, 0);
        for (k = 0; k < STEPB_N; k++)
            steps.b[set.pattern % NPAT][k] = 0u;
    }
    pat_apply();
    set_dirty = 1u;
    app_say("CLEARED", what == 1u ? "BREAK 1-32" : what == 2u ? "THE DRUMS" : "PATTERN");
    ui.redraw |= RG_BLOCKS | RG_FOOT;
}
void lb_seq(lb_seq_t *q)
{
    const pat_t *p = pat_now();
    brk_status_t st;
    uint32_t d, b, i;
    uint8_t lane = ui.seq_lane;
    brk_status(&st);
    memset(q, 0, sizeof *q);
    q->pat = (int)pat_cur();
    q->lane = (int)lane;
    q->next = pat_next >= 0 ? pat_next : -1;
    q->playing = playing_now();
    q->bar64 = st.playing && st.bar64 >= 0 ? st.bar64 : -1;
    q->bstep = st.playing && st.step >= 0 ? (int)(st.step % (int32_t)PAT_STEPS) : -1;
    q->slices = (int)n_slices();
    q->blen = (int)pat_len();
    for (d = 0; d < NDRUMS; d++) {
        q->bars[d] = (int)drum_bars(p, d);
        for (b = 0; b < 4u; b++)
            q->mask[d][b] = (uint16_t)drum_bar(p, d, b);
        for (i = 0; i < (d == DR_KICK ? 64u : 32u); i++)
            q->sb[d][i] = *stepb(set.pattern, d, i);
        ui.seq_lane = (uint8_t)(SL_KICK + d * 4u);
        lb_lane_sound(d, q->snd[d]);
    }
    ui.seq_lane = lane;
    q->novice = set.novice;
    q->changed = grp_changed();
    q->clip = clip_from;
    for (i = 0; i < 64u; i++)
        q->note[i] = (int8_t)kick_note(p, i);
    for (i = 0; i < 32u; i++)            /* (ABI 17: the hat's steps open, OH) */
        q->hopen[i] = (uint8_t)hat_open(set.pattern, i);
    for (i = 0; i < PAT_STEPS && i < 32u; i++) {
        q->brk[i][0] = p->st[i][0];
        q->brk[i][1] = p->st[i][1];
        q->brk[i][2] = p->st[i][2];
    }
    {
        const char *n = break_name(set.brk);
        for (i = 0; i < 15u && n[i]; i++)
            q->brkname[i] = n[i];
    }
}
int lb_step(int op, int a, int b, int c, int d)
{
    uint8_t lane = ui.seq_lane, nov = set.novice;
    int ok = 1;
    if (op >= 1 && op <= 6) {
        uint8_t u[5] = { (uint8_t)op, (uint8_t)a, (uint8_t)b, (uint8_t)c, (uint8_t)(int8_t)d };
        return ed_step(u);
    }
    set.novice = 0u;
    if (op == 7) {                       /* copy: this pattern into the clipboard (pat_copy_paste's first half) */
        clip_from = -1;
        pat_copy_paste();
    } else if (op == 8) {                /* paste: the clipboard here (another pattern) */
        if (clip_from < 0 || (uint32_t)clip_from == pat_cur())
            ok = 0;
        else
            pat_copy_paste();
    } else if (op == 9 && d) {
        ui.seq_lane = (uint8_t)(a >= 4 ? 0u : SL_KICK + (uint32_t)a * 4u);
        seq_rotate(d);
    } else if (op == 10) {
        ui.seq_lane = (uint8_t)(a >= 4 ? (uint32_t)b % 2u : SL_KICK + (uint32_t)a * 4u + (uint32_t)b % 4u);
        ok = lb_bar_copy((uint32_t)c & 3u);
    } else if (op == 11)
        lb_clear(2u);
    else if (op == 12)
        lb_clear(1u);                    /* (both halves of the break, the drums kept) */
    else if (op == 13)
        lb_clear(7u);                    /* (the whole pattern) */
    else
        ok = 0;
    ui.seq_lane = lane;
    set.novice = nov;
    seq_lane_fix();
    ui.redraw |= RG_ALL;
    return ok;
}
void lb_patterns(uint8_t *out)
{
    static uint8_t o[2u + 16u * 40u];
    static pat_t ps[NPAT];               /* (4 Dec 2026, FLEXOR: "importer depuis la FM1 ... ça a crash directement":
                                          * another group's patterns are read into ed_ps, the Studio's SysEx buffer,
                                          * never set here: NULL, a crash once an FM-1's groups were imported) */
    uint32_t g;
    _Static_assert(sizeof ps >= sizeof pats.p, "a group's patterns");
    for (g = 0; g < NGRP; g++) {
        edx_bank(g, o);
        memcpy(out + g * 16u * 40u, o + 2, 16u * 40u);
    }
}

/* ---- the pages as menus (lbcore.h lb_scan, lb_options): looked at ahead through the firmware's own code, the core
 * then put back exactly as it was (lbsnap.c) ---- */
static uint8_t *lb_snapbuf;
static void __attribute__((destructor)) lb_gone(void)   /* (29 Dec 2026: this library closed, its 4 MB go with it: each plugin taken out, each project opened left them) */
{
    free(lb_snapbuf);
    lb_snapbuf = 0;
}
#include "lbtwin.c"
#include "lbstate.c"
#include "lbpiece.c"
static void lb_tick1(void)               /* one millisecond, its input read, no frame */
{
    rf_tick(++lb_now);
    rf_idle();
}
static void lb_enc(int role, int d)      /* a detent of an encoder, as the panel turns it, read at once */
{
    rf_panel.enc[rf_panel.enc_id[role]] += d * rf_panel.enc_dir[role];
    lb_tick1();
}
static void lb_part_of(lb_part_t *p)
{
    lb_model_t m;
    uint32_t r, w;
    int i;
    lb_model(&m);
    memset(p, 0, sizeof *p);
    lb_copy(p->part, m.part, sizeof p->part);
    r = pg_at(&w);
    lb_copy(p->say, r < ROWS && (ui.page != PG_FX || !ui.fx_page) ? pg_sent(r, w) : "", sizeof p->say);
    for (i = 0; i < 4; i++) {
        lb_copy(p->kname[i], m.kname[i], sizeof p->kname[i]);
        lb_copy(p->kval[i], m.kval[i], sizeof p->kval[i]);
        p->knorm[i] = m.knorm[i];
    }
}
static int lb_same_part(const lb_part_t *a, const lb_part_t *b)
{
    int i;
    if (strcmp(a->part, b->part))
        return 0;
    for (i = 0; i < 4; i++)
        if (strcmp(a->kname[i], b->kname[i]))
            return 0;
    return 1;
}
static int lb_snap_ready(void)
{
    if (!lb_snapbuf)
        lb_snapbuf = snap_new();
    return lb_snapbuf != 0;
}
static int lb_scan_in(lb_part_t *out, int max)
{
    lb_model_t m;
    int n = 1;
    if (max < 1)
        return 0;
    lb_part_of(&out[0]);
    lb_model(&m);
    if (!m.part[0] || m.sel || !lb_snap_ready())   /* (no parts; SEL held: SEL's knobs) */
        return 1;
    snap_take(lb_snapbuf);
    while (n < max) {
        lb_part_next();
        lb_part_of(&out[n]);
        if (lb_same_part(&out[n], &out[0]))
            break;
        n++;
    }
    snap_put(lb_snapbuf);
    return n;
}
/* the effects PRESETS goes through on an effect's page (a kick's FX1 / FX2, a slot of the chain; on SPACE its ready ones): their
 * names in order, the one in use; looked at ahead, the core put back. 0: not an effect's page */
static const char *fx_shown(void) { return pg_row() == R_SP ? SP_NAME[spc_room()] : fx_name(fx_foc()); }
int lb_fx_list(char (*names)[16], int max, int *cur)
{
    char was[16];
    int n = 0, still = 0, i;
    if (ui.page != PG_FX || !lb_snap_ready() || max < 1)
        return 0;
    lb_copy(was, fx_shown(), sizeof was);
    snap_take(lb_snapbuf);
    for (i = 0; i < 40; i++)             /* (to the first: PRESETS stops at the ends) */
        lb_enc(LB_PRESET, -1);
    lb_copy(names[n++], fx_shown(), 16);
    while (n < max && still < 3) {
        lb_enc(LB_PRESET, 1);
        if (!strcmp(fx_shown(), names[n - 1])) { still++; continue; }
        if (!strcmp(fx_shown(), names[0])) break;   /* (round) */
        still = 0;
        lb_copy(names[n++], fx_shown(), 16);
    }
    snap_put(lb_snapbuf);
    *cur = 0;
    for (i = 0; i < n; i++)
        if (!strcmp(names[i], was)) *cur = i;
    return n;
}
static int lb_opt_walk(int knob, int d, char (*v)[LB_OPT_LEN], int max, int *wrap, const char *start)
{
    char now[24], last[24];
    int n = 0, still = 0;
    lb_copy(last, start, sizeof last);
    while (n < max) {
        lb_model_t m;
        lb_enc(LB_K1 + knob, d);
        lb_model(&m);
        lb_copy(now, m.kval[knob], sizeof now);
        if (!strcmp(now, last)) {        /* (unchanged: the end, or a knob that wants more than a detent) */
            if (++still >= 3)
                break;
            continue;
        }
        still = 0;
        if (!strcmp(now, start)) {       /* (back where it began: a list that goes round) */
            *wrap = 1;
            break;
        }
        lb_copy(v[n++], now, LB_OPT_LEN);
        lb_copy(last, now, sizeof last);
    }
    return n;
}
static int lb_options_in(int part, int knob, lb_opts_t *o)
{
    static char up[LB_OPT_MAX][LB_OPT_LEN], dn[LB_OPT_MAX][LB_OPT_LEN];   /* (overwritten by the putting back: copied
                                          * out first) */
    char start[24];
    int i, nu, nd = 0, wrap = 0, half = LB_OPT_MAX / 2 - 1;
    lb_model_t m;
    memset(o, 0, sizeof *o);
    if (knob < 0 || knob > 3 || !lb_snap_ready())
        return 0;
    snap_take(lb_snapbuf);
    for (i = 0; i < part; i++)
        lb_part_next();
    lb_model(&m);
    lb_copy(start, m.kval[knob], sizeof start);
    nu = lb_opt_walk(knob, 1, up, half, &wrap, start);
    {
        char keep[LB_OPT_MAX / 2][LB_OPT_LEN];   /* (on the stack: outside what is put back) */
        int ku = nu;
        memcpy(keep, up, (size_t)nu * LB_OPT_LEN);
        snap_put(lb_snapbuf);
        if (!wrap) {
            for (i = 0; i < part; i++)
                lb_part_next();
            nd = lb_opt_walk(knob, -1, dn, half, &wrap, start);
            {
                char keepd[LB_OPT_MAX / 2][LB_OPT_LEN];
                memcpy(keepd, dn, (size_t)nd * LB_OPT_LEN);
                snap_put(lb_snapbuf);
                for (i = 0; i < nd; i++)
                    memcpy(o->v[i], keepd[nd - 1 - i], LB_OPT_LEN);
            }
        }
        o->cur = nd;
        memcpy(o->v[nd], start, LB_OPT_LEN - 1);
        for (i = 0; i < ku; i++)
            memcpy(o->v[nd + 1 + i], keep[i], LB_OPT_LEN);
        o->n = nd + 1 + ku;
    }
    o->wrap = wrap;
    o->more = nu >= half || nd >= half;
    return o->n;
}
/* a value set as the menus ask: part p's knob k moved `steps` values (each a change of its value, whatever detents
 * that takes), then back to the part that was shown; the firmware's own code all along (its clamps, its saves) */
static int lb_set_in(int part, int knob, int steps)
{
    lb_model_t m;
    char last[24];
    int i, done = 0, d = steps > 0 ? 1 : -1;
    const uint32_t r0 = pg_row(), p0 = pg_part();
    const uint8_t f0 = ui.fx_page;
    if (knob < 0 || knob > 3)
        return 0;
    for (i = 0; i < part; i++)
        lb_part_next();
    lb_model(&m);
    lb_copy(last, m.kval[knob], sizeof last);
    while (done < (steps < 0 ? -steps : steps)) {
        int tries = 0, moved = 0;
        while (tries++ < 4) {
            lb_enc(LB_K1 + knob, d);
            lb_model(&m);
            if (strcmp(m.kval[knob], last)) {
                lb_copy(last, m.kval[knob], sizeof last);
                moved = 1;
                break;
            }
        }
        if (!moved)
            break;                       /* (the end: nothing further) */
        done++;
    }
    if (part) {                          /* (the card that was shown again) */
        if (r0 < ROWS)
            pg_go(r0, p0);
        ui.fx_page = f0;
        lb_tick1();
    }
    return done;
}
/* a kick heard alone (FLEXOR: "écouter sur le PC les kicks de la machine que je vais remplacer"): the blob put in as
 * the kick playing, the transport stopped, one hit rendered through the firmware's own engine and output (its EQ, FX,
 * the limiter), `frames` stereo frames at 44.1 kHz; then the core exactly as it was. The frames rendered, 0 failed */
uint32_t lb_kick_render(const uint8_t *blob, float *lr, uint32_t frames)
{
    sy_kobjs_t o;
    sy_kick_t c;
    uint32_t i;
    if (!sy_kblob_ok(blob) || !lb_snap_ready())
        return 0;
    sy_kblob_get(blob, &c);
    snap_take(lb_snapbuf);
    brk_play(0);
    o.S = &set, o.ST = &steps, o.K2 = &km2, o.KL = &klab, o.KF = &kfxm, o.X = kx2.m, o.P = kx2.px, o.S2 = &set2, o.W = kfxm.kwv, o.fm1 = 0;
    o.ME = kfxm.kme;
#if LB_KM2
    o.SR = dx.k;
#endif
    sy_kick_put(&o, set.kslot % KICK_MEMS, &c);
    changed_kick();
    changed_fx();
    for (i = 0; i < 40u; i++)            /* (its settings to the engine, the stop's tails out) */
        lb_tick1();
    {
        static float sink[2 * 256];
        for (i = 0; i < 8u; i++)
            lb_audio(sink, 256);         /* (what still rang: out) */
    }
    kick_hit();
    lb_tick1();
    lb_audio(lr, frames);
    snap_put(lb_snapbuf);
    return frames;
}

/* ---- the song (the VST's arranger: FLEXOR, "penser la VST comme un mini DAW"): a track read whole, written whole
 * (each item checked, as the Studio's), played, stopped, picked: the firmware's edx_track, edx_track_write, track_play */
void lb_track(int t, lb_track_t *o)
{
    static uint8_t b[256];
    uint32_t n = edx_track((uint32_t)t % NTRACKS, b), k = 7;
    memset(o, 0, sizeof *o);
    if (n < 7u + 4u * TRK_ITEMS + 2u)
        return;
    o->track = b[1], o->cur = b[2], o->on = b[3], o->pos = b[4], o->end = b[5], o->from = b[6];
    memcpy(o->it, b + k, TRK_ITEMS); k += TRK_ITEMS;
    memcpy(o->rep, b + k, TRK_ITEMS); k += TRK_ITEMS;
    memcpy(o->tb, b + k, TRK_ITEMS); k += TRK_ITEMS;
    memcpy(o->tk, b + k, TRK_ITEMS); k += TRK_ITEMS;
    o->patbars = b[k], o->dropbars = b[k + 1];
}
void lb_track_write(const lb_track_t *t)
{
    static uint8_t u[4 + 4 * TRK_ITEMS];
    u[0] = 4u, u[1] = (uint8_t)(t->track % NTRACKS), u[2] = (uint8_t)t->end, u[3] = (uint8_t)t->from;
    memcpy(u + 4, t->it, TRK_ITEMS);
    memcpy(u + 4 + TRK_ITEMS, t->rep, TRK_ITEMS);
    memcpy(u + 4 + 2 * TRK_ITEMS, t->tb, TRK_ITEMS);
    memcpy(u + 4 + 3 * TRK_ITEMS, t->tk, TRK_ITEMS);
    edx_track_write(u, sizeof u);
}
void lb_track_play(int op, int t)        /* 1 play track t, 2 stop, 3 pick it */
{
    if (op == 1) {
        set.trk = (uint8_t)((uint32_t)t % NTRACKS);
        track_play(0);
    } else if (op == 2 && ui.trk_on)
        track_stop("STOPPED");
    else if (op == 3) {
        set.trk = (uint8_t)((uint32_t)t % NTRACKS);
        ui.trk_cur = 0u;
        changed();
    }
}

int lb_scan(lb_part_t *out, int max)   /* (4 Dec 2026: the firmware's back-from-OFF left out: these turns are exact) */
{
    int r;
    off_hold = 1u;
    r = lb_scan_in(out, max);
    off_hold = 0u;
    return r;
}

int lb_options(int part, int knob, lb_opts_t *o)   /* (4 Dec 2026: the firmware's back-from-OFF left out: these turns are exact) */
{
    int r;
    off_hold = 1u;
    r = lb_options_in(part, knob, o);
    off_hold = 0u;
    return r;
}

int lb_set(int part, int knob, int steps)   /* (4 Dec 2026: the firmware's back-from-OFF left out: these turns are exact) */
{
    int r;
    off_hold = 1u;
    r = lb_set_in(part, knob, steps);
    off_hold = 0u;
    return r;
}

/* ---- (4 Dec 2026, FLEXOR: "un séquenceur de break bien visuel qui fonctionne de la même façon que le séquenceur")
 * HOME › BRK SEQ for the VST's grid, read and edited through the firmware's own code (global.c pl_* / poly_*) */
#define LB_BQ_CH (!MS_NOCHAIN && !MS_NOBCH)
void lb_bseq(lb_bseq_t *o)
{
    brk_status_t st;
    uint32_t l, k, pl = ui.plane, g[4], own;
    char t[24];
    memset(o, 0, sizeof *o);
    brk_status(&st);
    o->off = poly_off || pl_in() == PL_THEBREAK;   /* (as the Studio's grid: ui/studio.c, kind 8) */
    o->cur = (int)pl_in();
    o->row = (int)pl_row();
    pl_name(pl_in(), t);
    lb_copy(o->name, t, sizeof o->name);
    own = pl_own(g);                     /* (THE BREAK, an empty BP: the break's own hits, as the FM-1's page draws them) */
    for (l = 0; l < 5u; l++) {
        o->n[l] = (int)pl_n(l);
        o->head[l] = pl_step_now(&st, l);
        for (k = 0; k < 64u && k < (uint32_t)o->n[l]; k++)
            o->st[l][k] = l == PL_FXL ? polyx_now->fx[k] : (uint8_t)(own ? k < 32u && g[l] >> k & 1u : (uint32_t)pl_get(l, k));
    }
    for (k = 0; k < 64u; k++)
        if (polyx_now->fx[k])
            lb_copy(o->mark[k], pl_fx_mark(polyx_now->fx[k]), sizeof o->mark[k]);
    o->fxsel = pl_fxsel % PL_FXN;
    o->fxn = (int)PL_FXN;
    for (k = 0; k < PL_FXN && k < 24u; k++)
        lb_copy(o->fxname[k], PL_FX_NAME[k], sizeof o->fxname[k]);
    ui.plane = PL_MIX;                   /* (MIX's knobs as its row shows them) */
    for (k = 0; k < 3u; k++) {
        lb_copy(o->mix[k][0], pl_kname((int)k), sizeof o->mix[k][0]);
        poly_value((int)k, t);
        lb_copy(o->mix[k][1], t, sizeof o->mix[k][1]);
    }
    ui.plane = (uint8_t)pl;
    lb_copy(o->mix[3][0], "NEXT", sizeof o->mix[3][0]);
    if (pl_next != PL_SAME) {
        pl_name(pl_next, t);
        lb_copy(o->mix[3][1], t, sizeof o->mix[3][1]);
    }
    o->nplace = 1 + (int)PL_WHEEL + (LB_BQ_CH ? 8 : 0);
    o->at = LB_BQ_CH && bch_run >= 0 ? 1 + (int)PL_WHEEL + bch_run : (int)pl_place(pl_in());
    o->next = LB_BQ_CH && bch_pend >= 0 ? 1 + (int)PL_WHEEL + bch_pend : pl_next != PL_SAME ? (int)pl_place(pl_next) : -1;
    for (l = 0; l < 5u; l++)
        for (k = 0; k < (uint32_t)o->n[l]; k++)
            o->hits[l] += o->st[l][k] != 0u;
    for (l = 0; l < 4u; l++)
        o->rate[l] = *pl_ratep(l) % BRK_PL_RATES;
    o->nrate = BRK_PL_RATES;
    for (k = 0; k < BRK_PL_RATES && k < 8u; k++)
        lb_copy(o->ratename[k], PL_RATE_NAME[k], sizeof o->ratename[k]);
    o->link = !pl_free;
}
int lb_bseq_names(char *out, int max)
{
    int i, n = 1 + (int)PL_WHEEL + (LB_BQ_CH ? 8 : 0);
    char t[24];
    for (i = 0; i < n && i < max; i++) {
        t[0] = 0;
        if (i <= (int)PL_WHEEL)
            pl_name(pl_at((uint32_t)i), t);
        else
            t[0] = 'B', t[1] = (char)('0' + i - (int)PL_WHEEL), t[2] = 0;
        lb_copy(out + i * 16, t, 16u);
    }
    return n;
}
int lb_bseq_edit(int op, int a, int b)
{
    uint32_t pl = ui.plane;
    if (op == 1 && a >= 0 && a < 5 && b >= 0 && (uint32_t)b < pl_n((uint32_t)a)) {
        pl_toggle((uint32_t)a, (uint32_t)b);   /* (on THE BREAK or a ready one: it goes on as the first empty BP, as on the FM-1) */
        return 1;
    }
    if (op == 2) {
        poly_preset_turn(a);
        return 1;
    }
    if (op == 3 && a >= 0 && (uint32_t)a < PL_FXN) {
        pl_fxsel = (uint8_t)a;
        return 1;
    }
    if (op == 4 && a >= 0 && a < 5) {
        ui.plane = (uint8_t)(a * 4);
        poly_turn(0, b);
        ui.plane = (uint8_t)pl;
        return 1;
    }
    if (op == 5) {
        pl_key();
        return 1;
    }
    if (op == 6 && a >= 0 && a < 24 && b) {   /* (what can't turn doesn't, as on its page: nothing on THE BREAK but the FX row's effect and LINK, no ROTATE of a
                                          * row without a step) */
        const int r = a / 4, k = a % 4;
        if ((r == 4 && k == 3) || (pl_in() == PL_THEBREAK && !(r == 4 && k == 1) && !(r == 5 && k == 3)) || (r < 5 && k == 2 && !pl_hits((uint32_t)r)))
            return 0;
        ui.plane = (uint8_t)(r < 5 ? r * 4 : (int)PL_MIX);
        for (op = b > 0 ? b : -b; op > 0; op--)
            poly_turn(k, b > 0 ? 1 : -1);
        ui.plane = (uint8_t)pl;
        return 1;
    }
    if (op == 7 && a >= 0 && a <= (int)PL_WHEEL + (LB_BQ_CH ? 8 : 0)) {   /* (poly_preset_turn's own, at that place) */
        uint32_t n;
        if (a > (int)PL_WHEEL) {
            bchain_pick((uint32_t)a - 1u - PL_WHEEL);
            return 1;
        }
        n = pl_at((uint32_t)a);
        bch_run = bch_pend = -1;
        if (playing_now() && n != pl_in())
            pl_next = (uint8_t)n;
        else {
            pl_next = PL_SAME;
            pl_take(n);
        }
        return 1;
    }
    if (op == 8 || op == 9) {            /* COPY, PASTE (two buttons): the firmware's one key, SEL + ARP, without its turns */
        const uint32_t c = pl_in();
        const int8_t had = clip_bp;
        if (op == 9 && (had < 0 || (uint32_t)had == c || c >= PL_PATS)) {
            app_say("PASTE", had < 0 ? "COPY A BP FIRST" : "PICK ANOTHER BP");
            return 0;
        }
        if (op == 8)
            clip_bp = -1;                /* (a ready one, or THE BREAK's own hits: into the first empty BP) */
        pl_copy();
        if (op == 9)
            clip_bp = had;               /* (again on the next) */
        return 1;
    }
    if (op == 10) {                      /* a BP empty; a ready one as it comes */
        const uint32_t c = pl_in();
        if (!pl_is_pre && (c >= PL_PATS || pl_empty(&set2.pl[c], &set2.plx[c])))
            return 0;
        ui.plane = (uint8_t)PL_MIX;
        pl_clear();
        ui.plane = (uint8_t)pl;
        return 1;
    }
    return 0;
}

/* ---- (ABI 23, 4 Dec 2026, FLEXOR: "les vues de chaos, shred, etc.") the pages' own views */
static uint32_t lb_rgb(uint32_t c) { return c; }
void lb_view(int kind, lb_view_t *o)
{
    uint32_t j, k, c;
    brk_status_t st;
    char t[24];
    const int ask = kind >> 8;
    memset(o, 0, sizeof *o);
    kind &= 255;
    o->kind = kind;
    brk_status(&st);
    if (kind == 1) {                     /* the black keys: every layer, every function, the firmware's grid */
        static const uint32_t FC[5] = {0xFFB438u, 0xFFB438u, 0xFF5848u, 0xFF5848u, 0x50CCECu};   /* (DR_COL: ky_col's) */
        o->bk_layer = ui.opage == 2u ? 1 : ui.opage == 7u ? 2 : ui.opage == 10u ? 3 : 0;
        o->bk_rows = 3 + LB_BK4;
        o->bk_sel = ui.bk_sel;
        o->bk_preset = (int)bk_preset();
        o->bk_recmode = rec_bk() != 0;
        lb_copy(o->bk_presetname, ky_loaf() ? KY_LOAF : BKP_NAME[bk_preset()], sizeof o->bk_presetname);   /* (as K1 LAYOUT says it) */
        for (j = 0; j < 13u; j++) {
            uint32_t sf = selb_fn(j), rf = recb_fn(j);
            o->bk_fn[0][j] = j < 11u ? (int)bk_fn(j) : -1;
            o->bk_fn[1][j] = sf ? (int)sf - 1 : -1;
            o->bk_fn[2][j] = rf ? (int)rf - 1 : -1;
#if LB_BK4
            o->bk_fn[3][j] = (int)b4_fn(j) - 1;
#endif
            if (j < 11u)
                o->bk_lit[j] = bk_fn(j) == BKF_ARP ? arpk_on(j) : bkf_lit(bk_fn(j), &st);
        }
        o->nf = (int)BKF_N;
        for (k = 0; k < BKF_N && k < 96u; k++) {
            lb_copy(o->fname[k], BKF_NAME[k], sizeof o->fname[k]);
            lb_copy(o->flong[k], BKF_LONG[k], sizeof o->flong[k]);
        }
        for (c = 0; c < 50u; c++)
            o->grid[c] = -1;
        for (j = 0; j < KY_N; j++)       /* (KEYS' own: BREAK two rows, KICK two, DRUMS one; ITS OWN's cell, three wide, has the first) */
            o->grid[ky_cell(j)] = j ? (int)KY_FN[j] - 1 : -2;
        for (k = 0; k < 5u; k++) {
            lb_copy(o->fam[k], KY_FAM[k], sizeof o->fam[k]);
            o->famcol[k] = lb_rgb(FC[k]);
        }
    } else if (kind == 2) {              /* ARP: the sixteen effects */
        const uint32_t p2 = LB_FX2 && (ask ? ask == 1 : ui.page == PG_OVL && ui.opage == 9u), e0 = 16u * p2;
        o->ar_page = (int)p2, o->ar_pages = 1 + LB_FX2;
        o->ar_on = (int)((ovl_sounding() | ovl_held | ovl_latched | ovl_pad_bits()) >> e0 & 0xFFFFu);
        o->ar_lat = (int)(ovl_latched >> e0 & 0xFFFFu);
        o->ar_last = (int)ovl_last - (int)e0;
        o->ar_latchmode = set.ovl_latch != 0;
#if LB_FX2
        o->ar_latchmode = p2 ? o2_latch() != 0u : o->ar_latchmode;
#endif
        for (k = 0; k < 16u; k++) {
            if (!OVL_NAME[e0 + k])
                continue;                /* (an empty place) */
            o->ar_amt[k] = (int)ov_amt(e0 + k);
            o->ar_route[k] = (int)arp_route(e0 + k);
            lb_copy(o->ar_name[k], OVL_NAME[e0 + k], sizeof o->ar_name[k]);
        }
    } else if (kind == 3) {              /* MOTION: the pattern's, the motion playing's lanes */
        uint32_t m = mo_cur(), kd = mo_of();
        int32_t p = mo_pos(&st);
        o->mo_kind = (int)kd;
        lb_copy(o->mo_kindname, MO_KIND_NAME[kd % MO_KINDS], sizeof o->mo_kindname);
        o->mo_cur = (int)m;
        o->mo_rec = mo_arm != 0;
        o->mo_pos = p < 0 ? -1 : p;
        o->mo_len = kd ? (int)mo_len(kd) : 0;
        o->mo_off = mo_off();
        o->mo_lane = mo_lane;
        if (!m && kd)
            m = mo_base(kd) + 1u;
        for (k = 0; k < MO_LANES; k++) {
            uint32_t f = m ? mo.fn[m - 1u][k] : 0u;
            if (f && f <= SK_N)
                lb_copy(o->mo_fn[k], SK_NAME[f - 1u], sizeof o->mo_fn[k]);
            for (j = 0; j < MO_STEPS; j++)
                o->mo_v[k][j] = f ? mo.v[m - 1u][k][j] : MO_NONE;
        }
    } else if (kind == 5) {              /* SPLIT */
        o->sp_ok = set.brk < WK_NB;
        o->sp_on = (int)split_on();
        o->sp_bara = (int)(split_bars_of(set.brk) & 1u);
        o->sp_barb = (int)(split_bars_of(set.brk) >> 1 & 1u);
        lb_copy(o->sp_a, break_name(set.brk), sizeof o->sp_a);
        lb_copy(o->sp_b, break_name(split_b_of(set.brk)), sizeof o->sp_b);
        {                                /* (ABI 28: DISPO, B's pitch and level, CHANGE, the loop's 32 16ths) */
            uint32_t a = set.brk < WK_NB ? set.brk : 0u;
            o->sp_disp = (int)spd_of(a);
            o->sp_own = kfxm.spd[a] >> 4 & 1u;
            o->sp_lvl = kfxm.spl[a] ? kfxm.spl[a] - 1 : 100;
            o->sp_chg = kfxm.spc;
            o->sp_mask = sp_mask(a);
            lb_copy(o->sp_dname, SPD_NAME[o->sp_disp % SPD_N], sizeof o->sp_dname);
        }
    } else if (kind == 6) {              /* DROP / BUILD: SONG's pages' knobs, read through the page's own code */
        uint8_t pg = ui.page, tp = ui.tpage, dp = ui.dp_part;
        uint32_t p;
        for (p = 0; p < 3u; p++) {       /* (ENV's DROP: BUILD, AFTER, SOUND) */
            ui.page = PG_TRACK;
            ui.tpage = 2u;
            ui.dp_part = (uint8_t)p;
            for (k = 0; k < 4u; k++) {
                lb_copy(o->dr_k[p][k][0], knob_name((int)k), sizeof o->dr_k[p][k][0]);
                knob_value((int)k, t);
                lb_copy(o->dr_k[p][k][1], t, sizeof o->dr_k[p][k][1]);
            }
        }
        ui.page = pg;
        ui.tpage = tp;
        ui.dp_part = dp;
        t[0] = 0;
        if (set.drop_crash) {
            int_text(set.drop_crash, t);
            text_cat(t, "%");
        } else
            text_cat(t, "OFF");
        lb_copy(o->dr_crash, t, sizeof o->dr_crash);
        t[0] = 0;
        drop_kick_text(t);
        lb_copy(o->dr_bkick, t, sizeof o->dr_bkick);
        o->dr_state = build_p >= 0.0f ? 2 : build_wait ? 1 : 0;
        o->dr_prog = build_p >= 0.0f ? build_p : 0.0f;
        o->dr_playing = st.playing != 0;
    } else if (kind == 7) {              /* SEQ › STEP */
        const brk_break_t *b = brk_get_break();
        uint32_t n = pat_len();
        o->stp_n = (int)(n < 64u ? n : 64u);
        o->stp_cur = (int)(rec_step % n);
        o->stp_playing = st.playing != 0;
        o->stp_head = st.playing ? (int)(st.step % n) : -1;
        for (k = 0; k < (uint32_t)o->stp_n; k++) {
            o->stp_v[k] = pat_now()->st[k][0];
            o->stp_roll[k] = (uint8_t)sroll_of(set.pattern, k);
        }
        for (k = 0; k < BRK_SROLL_N && k < 10u; k++)
            lb_copy(o->stp_rollname[k], SROLL_NAME[k], sizeof o->stp_rollname[k]);
        o->nsl = b ? (int)(b->nslices < 64u ? b->nslices : 64u) : 0;
        for (k = 0; b && k < (uint32_t)o->nsl; k++)
            o->role[k] = b->roles[k];
    } else if (kind == 4) {              /* CHAOS: the slices' roles, this loop's chaos step by step */
        const brk_break_t *b = brk_get_break();
        o->ch_page = ui.page == PG_CHAOS ? ui.chpg : 0;
        o->ch_on = !chaos_off && kx2.ch_tag == CH_TAG && (kx2.chaos[0] || kx2.chaos[1] || kx2.chaos[2]);
        o->nsl = b ? (int)(b->nslices < 64u ? b->nslices : 64u) : 0;
        for (k = 0; b && k < (uint32_t)o->nsl; k++)
            o->role[k] = b->roles[k];
        o->ch_step = st.playing ? (int)(st.step % 32u) : -1;
        for (k = 0; k < 32u; k++) {
            brk_step_t s;
            brk_step_get(k, &s);
            o->ch_plain[k] = -1;
            if (s.on && s.slice >= 0)
                o->ch_plain[k] = s.slice;
            else if (s.on && b && b->len) {  /* (the loop's own: the slice starting within this step, as heard) */
                uint32_t a = (uint32_t)((uint64_t)b->len * k / 32u), z = (uint32_t)((uint64_t)b->len * (k + 1u) / 32u), i;
                for (i = 0; i < b->nslices && i < 64u; i++)
                    if (b->slice[i] >= a && b->slice[i] < z) {
                        o->ch_plain[k] = (int8_t)i;
                        break;
                    }
            }
            brk_chaos_peek(k, &s);
            o->ch_heard[k] = s.on ? s.slice : -1;
            o->ch_rev[k] = (s.flags & STEP_REVERSE) != 0;
            o->ch_rat[k] = s.ratchet;
        }
        o->ch_page = o->ch_page < 3 ? o->ch_page : 0;
        for (k = 0; k < 4u; k++) {       /* (a knob's number: its part x 4 + itself) */
            const uint32_t n = (uint32_t)o->ch_page * 4u + k;
            t[0] = 0;
            if (CH_NAME[n]) {
                lb_copy(o->ch_k[k][0], CH_NAME[n], sizeof o->ch_k[k][0]);
                chaos_value((int)n, t);
            }
            lb_copy(o->ch_k[k][1], t, sizeof o->ch_k[k][1]);
        }
    }
}
/* (8 Dec 2026, FLEXOR: "quand il y a un bouton copier coller il faut un bouton copier et un bouton coller") the
 * firmware's SEL + ARP copy / paste (main.c kick_clip, perc_clip, drop_clip: one button doing both) as two: copy always
 * copies, paste pastes only what was copied onto another place. what 0 the kick, 1..3 SN HH CP, 4 SONG's drop */
static int lb_clip(int op, int what)
{
    if (what == 0) {
        const int cur = (int)(set.kslot % KICK_MEMS);
        if (op == 1) { clip_kick = -1; kick_clip(); return 1; }
        if (op == 2 && clip_kick >= 0 && clip_kick != cur) { kick_clip(); return 1; }
        if (op == 2) app_say("PASTE", clip_kick < 0 ? "COPY A KICK FIRST" : "PICK ANOTHER KICK");
        return 0;
    }
    if (what >= 1 && what <= 3) {
        const uint8_t was = ui.pvoice;
        const uint32_t v = (uint32_t)(what - 1), s = *perc_slot(v) % PERC_MEMS;
        int r = 0;
        ui.pvoice = (uint8_t)v;
        if (op == 1) { clip_pv = -1; perc_clip(); r = 1; }
        else if (op == 2 && clip_pv == (int8_t)v && (uint32_t)clip_ps != s) { perc_clip(); r = 1; }
        else if (op == 2) app_say("PASTE", clip_pv != (int8_t)v ? "COPY THIS DRUM FIRST" : "PICK ANOTHER MEMORY");
        ui.pvoice = was;
        return r;
    }
    if (what == 4) {
        const int cur = (int)drop_sel();
        if (op == 1) { clip_drop = -1; drop_clip(); return 1; }
        if (op == 2 && clip_drop >= 0 && clip_drop != cur) { drop_clip(); return 1; }
        if (op == 2) app_say("PASTE", clip_drop < 0 ? "COPY A DROP FIRST" : "PICK ANOTHER DROP");
    }
    return 0;
}
int lb_view_edit(int kind, int op, int a, int b, int c)
{
    if (kind == 8)
        return lb_clip(op, a);
    if (kind == 1) {
        if (op == 1 && a >= 0 && a < 13) {
            ui.bk_sel = (uint8_t)a;
            return 1;
        }
        if (op == 2 && a >= 0 && a < 13 && b >= 0 && b < 3 + LB_BK4 && c >= -2 && c < (int)BKF_N) {   /* (as the Studio's: studio.c edx_vedit) */
            if (b == 0 && (a >= 11 || c < 0))
                return 0;
            if (ky_keep((uint32_t)b, (uint32_t)a)) {   /* (a ready layout, YOURS taken: never written over, as K3 there) */
                app_say("KEYS", KY_FIRST);
                return 0;
            }
            ky_put((uint32_t)b, (uint32_t)a, c < 0 ? 0u : (uint32_t)c + 1u);
            ui.bk_sel = (uint8_t)a;
            changed_kick();              /* (a switch's key gone or come: the kick as heard) */
            ui.redraw |= RG_BLOCKS | RG_FOOT;
            return 1;
        }
        if (op == 3 && a) {
            ky_turn(0u, 0u, a > 0 ? 1 : -1);
            return 1;
        }
        return 0;
    }
    if (kind == 5 && op == 1 && a >= 0 && a < 8 && b) {   /* (the firmware's split_turn by number: 0 ON, 1 B, 2 BAR OF A,
                                          * 3 BAR OF B, 4 DISPO, 5 B PITCH, 6 B LEVEL, 7 CHANGE) */
        uint8_t g = ui.spgrid;
        ui.spgrid = 0u;
        split_turn(a, b);
        ui.spgrid = g;
        return 1;
    }
    if (kind == 5 && op == 2 && a >= 0 && a < 32 && set.brk < WK_NB) {   /* (a 16th of the loop A or B: the GRID) */
        uint8_t bar = ui.spbar;
        if (spd_of(set.brk) != SPD_GRID)   /* (the grid from the DISPO shown, as SPLIT's PRESETS starts it) */
            kfxm.spg[set.brk] = sp_mask(set.brk);
        ui.spbar = (uint8_t)(a / 16);
        split_key((uint32_t)a % 16u);
        ui.spbar = bar;
        return 1;
    }
    if (kind == 6) {
        if (op == 1 && a >= 0 && a < 3 && b >= 0 && b < 4 && c) {
            uint8_t pg = ui.page, tp = ui.tpage, dp = ui.dp_part;
            ui.page = PG_TRACK;
            ui.tpage = 2u;
            ui.dp_part = (uint8_t)a;
            knob_turn(EN_K1 + b, c);
            ui.page = pg;
            ui.tpage = tp;
            ui.dp_part = dp;
            return 1;
        }
        if (op == 2) {
            build_click();
            return 1;
        }
        return 0;
    }
    if (kind == 7) {
        uint32_t n = pat_len();
        if (op == 1 && a >= 0 && (uint32_t)a < n) {
            rec_step = (uint8_t)a;
            return 1;
        }
        if (op == 2) {
            if (playing_now()) {
                app_say("STEP", "STOP TO WRITE");
                return 0;
            }
            if (a >= 0 && (uint32_t)a < n_slices())
                step_write((uint32_t)a + 2u, -1);
            else
                step_write(a == -2 ? 1u : 0u, -1);
            return 1;
        }
        if (op == 3 && a) {
            step_turn(2, a);
            return 1;
        }
        return 0;
    }
    if (kind == 2 && op == 1 && a >= 0 && a < 16) {
        lb_key((int)WK[a], b, 100);
        return 1;
    }
    if (kind == 2 && op == 2 && a >= 0 && a < 16 + 16 * LB_FX2) {   /* (the page's own press, its tab as if shown) */
        const uint8_t pg = ui.page, pt = ui.opage;
        ui.page = PG_OVL;
        ui.opage = a > 15 ? 9u : 0u;
        ov_white((uint32_t)a & 15u, (uint32_t)b);
        ui.page = pg;
        ui.opage = pt;
        return 1;
    }
    if (kind == 3) {
        if (op == 1) {
            mo_turn(1, a > 0 ? 1 : -1);
            return 1;
        }
        if (op == 2) {
            mo_turn(0, a);
            return 1;
        }
    }
    return 0;
}

/* ---- (ABI 26, 8 Dec 2026) mode X: any setting by its address (lbcore.h lb_xaddr_t), the page shown left as it was:
 * the whole `ui` kept and put back around the visit (the settings the turn wrote stay: they live in set, set2, kx2 ..);
 * the firmware's own knob code (knob_name / knob_value / knob_turn, as the FM-1's foot), its back-from-OFF left out
 * (off_hold) as the menus' look-ahead does ---- */
static __typeof__(ui) lb_xui;
static uint8_t x_kind_now, x_door, x_mr, x_rest;   /* (x_door: its door reads and turns it, ui/page.h; 0: a kick's part by its number of before) */
static uint8_t lb_xnov;
/* kind 4: what no page of the FM-1 turns any more, the engine still plays and a save still holds (ui/studio.c edx_rest: the Studio's
 * own cards); their names, units and steps as the Studio's (editor_now.js MIXREST) */
static const struct { const char *name; uint8_t *v; uint8_t lo, hi, st; } XREST[2][4] = {
    {{"RATIO", &set.comp_ratio, 0u, 7u, 1u}, {"ATTACK", &set.comp_att, 0u, 100u, 2u}, {"RELEASE", &set.comp_rel, 0u, 100u, 2u},
     {"DUCK ATT", &set.duck_att, 0u, 100u, 2u}},
    {{"DRUMS", &set.drums_chain, 0u, 1u, 1u}, {"SWING", &set.swing, 50u, 75u, 1u}, {"KICK SWITCH", &set.rsv, 0u, KSW_N - 1u, 1u},
     {"PITCH", (uint8_t *)&set.pitch, 0u, 48u, 1u}}};   /* (28 Dec 2026: the breaks', OCT- and OCT+ on the FM-1: -24 .. +24, kept here from 0) */
static uint32_t x_rest_v(int k)          /* (KICK SWITCH's byte holds its tag too: app.c ksw_mode; SWING under 50: none) */
{
    uint32_t v = XREST[x_rest][k].v == &set.rsv ? ksw_mode() : XREST[x_rest][k].v == (uint8_t *)&set.pitch ? (uint32_t)(set.pitch + 24) : *XREST[x_rest][k].v;
    return v < XREST[x_rest][k].lo ? XREST[x_rest][k].lo : v > XREST[x_rest][k].hi ? XREST[x_rest][k].hi : v;
}
static void x_rest_text(int k, char *t, size_t n)
{
    static const char *const R[8] = {"1.5:1", "2:1", "3:1", "4:1", "6:1", "8:1", "12:1", "20:1"}, *const KS[3] = {"SMART", "FLT OFF", "FLT KEEP"};
    const uint32_t v = x_rest_v(k);
    const float ms = x_rest || !k ? 0.0f : k == 2 ? 20.0f * exp2f(0.0532f * (float)v) : 0.1f * exp2f(0.0825f * (float)v);
    if (!x_rest && k)
        snprintf(t, n, ms < 9.95f ? "%.1fMS" : "%.0fMS", (double)ms);
    else if (x_rest && k == 3)
        snprintf(t, n, v == 24u ? "0 ST" : "%+d ST", (int)v - 24);
    else if (x_rest && k == 1 && v > 50u)
        snprintf(t, n, "%u%%", (unsigned)v);
    else
        snprintf(t, n, "%s", !x_rest ? R[v & 7u] : !k ? v ? "THRU THE FX" : "AROUND THEM" : k == 1 ? "STRAIGHT" : KS[v % 3u]);
}
static void x_rest_turn(int k, int d)
{
    const uint32_t lo = XREST[x_rest][k].lo, hi = XREST[x_rest][k].hi, st = XREST[x_rest][k].st;
    uint32_t v, was;
    if (!XREST[x_rest][k].v)             /* (no fourth one there) */
        return;
    v = was = x_rest_v(k);
    v = d > 0 ? v + st > hi ? hi : v + st : v < lo + st ? lo : v - st;
    if (v == was)
        return;
    *XREST[x_rest][k].v = (uint8_t)(XREST[x_rest][k].v == &set.rsv ? 0x50u | v : x_rest && k == 3 ? v - 24u : v);
    changed();
}
/* (28 Dec 2026) c on the KICK's PRE EQ, MID EQ, MID TYPE and KICK EQ: 1 + the band asked, whichever the player has in hand (kq_b, me_band:
 * the screen's, put back). 0: the one in hand, as before */
static uint8_t x_band, x_bk[3];
static uint8_t x_fix;                    /* (the knobs, a bit each, that only say which one the address is: BAND, MORE's SETTING, KEYS' KEY: they stay) */
static uint32_t x_bands(lb_xaddr_t x)    /* (how many that page has; 0: no such page) */
{
    return x.kind != 1u ? 0u : x.a == ED_PG + KD_PRE ? 3u : x.a == ED_PG + KD_MID || x.a == ED_PG + KD_EQ
#if LB_KEQ_TY
        || x.a == ED_PG + KD_MTY
#endif
        ? 4u : 0u;
}
static int x_mty(void)                   /* (MID TYPE's band asked: its four cards are four bands, this one's is the only one) */
{
#if LB_KEQ_TY
    return x_band && pg_part() == KD_MTY;
#else
    return 0;
#endif
}
static lb_xaddr_t x_ad_now;              /* (the address entered: lb_x_runs) */
static int lb_x_enter(lb_xaddr_t x)
{
    pos_t pos;
    uint32_t e;
    x_ad_now = x;
    x_band = 0u;
    x_fix = x.kind == 1u ? (x.a >= ED_MR ? 1u : x.c && x_bands(x) ? 8u : 0u) : 0u;
    memcpy(&lb_xui, &ui, sizeof ui);
    x_mr = mr_at;
    lb_xnov = set.novice;
    set.novice = 0u;
    off_hold = 1u;
    x_kind_now = x.kind;
    x_door = 1u;
    if (x.kind == 1u) {                  /* the KICK's part a: its number of before, or today's page (ED_PG, ED_MR: ui/studio.c); FX1, FX2: c the
                                          * effect's page */
        x_door = x.a >= ED_PG;
        ed_fxpage = x.c;
        if (x.c && x_bands(x)) {
            if (x.c > x_bands(x))
                return 0;
            x_band = x.c;
            x_bk[0] = kq_b[0], x_bk[1] = kq_b[1], x_bk[2] = me_band;
            if (x.a == ED_PG + KD_PRE || x.a == ED_PG + KD_EQ)
                kq_b[x.a != ED_PG + KD_PRE] = x_band - 1u;
            else
                me_band = x_band - 1u;
        }
        return ed_enter(&pos, 0u, x.a);
    }
    if (x.kind == 2u && x.a == DR_NUM + 2u && (x.b == 1u || x.b == 2u)) {   /* (28 Dec 2026) the snare's, the hat's BREAK: 13, the VST's own number */
        pos_get(&pos);
        pg_put(R_SN + x.b - 1u, (x.b - 1u) * DR_PN + 1u);
        return 1;
    }
    if (x.kind == 2u)                    /* drum b, its page a: 11 SOUND, 12 SHAPE, 2 ROOM, 4.. its LAB; 0..3 those of before */
        return x.b >= 1u && x.b <= 3u && ed_enter(&pos, x.b, x.a);
    if (x.kind == 4u) {
        x_rest = x.a & 1u;
        return x.a < 2u;
    }
    if (x.kind == 3u && x.a == PG_TRACK && x.b == 8u) {   /* ENV's CHAIN (the Studio has its own way to the chains) */
        pg_put(R_CN, 0u);
        return 1;
    }
    if (x.kind == 3u && x.a == PG_TRACK && x.b >= 10u && x.b <= 11u) {   /* (30 Dec 2026) a drop's EFFECT, ROTATION: the VST's own numbers */
        pg_put(R_DP, x.b - 7u);
        return 1;
    }
    if (x.kind != 3u || !(e = edx_at(x.a, x.b)))   /* a page by the Studio's numbers (EDX_DOOR; never RESET) */
        return 0;
    pg_put(EDX_DOOR[e - 1u].row, EDX_DOOR[e - 1u].part);
    if (ui.page == PG_FX && x.b < BRK_FX_ALL)
        ui.fx_page = (uint8_t)(x.c < fx_npages(fx_sl(fx_foc())->type) ? x.c : 0u);
    else if (ui.page == PG_OVL)
        ui.bk_sel = (uint8_t)(x.c % 13u), x_fix = EDX_DOOR[e - 1u].row == R_KY ? 2u : 0u;
    return 1;
}
static void lb_x_leave(void)
{
    uint32_t rd = ui.redraw;
    const uint8_t cc = ui.chn_c, cr = ui.chn_r;
#if LAY_CPU
    const uint8_t mtr = ui.meter_on;     /* (MORE's METER: the machine's own, on every page) */
    memcpy(&ui, &lb_xui, sizeof ui);
    ui.meter_on = mtr;
#else
    memcpy(&ui, &lb_xui, sizeof ui);
#endif
    if (x_band)
        kq_b[0] = x_bk[0], kq_b[1] = x_bk[1], me_band = x_bk[2];
    x_band = 0u;
    ui.chn_c = cc;                       /* (CHAIN's place in hand, its own knobs move it) */
    ui.chn_r = cr;
    ui.redraw |= rd;
    mr_at = x_mr;
    dr_old = 0u;
    set.novice = lb_xnov;
    off_hold = 0u;
}
static int x_fx(void)                    /* an effect's slot in hand (SPACE, on the same FX page, has a door as any other) */
{
    uint32_t p;
    return ui.page == PG_FX && pg_at(&p) != R_SP;
}
/* (28 Dec 2026) the gauges the FM-1's cards have wrong, so that each value has its place, in order: STACK's ATTACK (a tenth a kick, there are
 * twenty: past the end from KICK 11), and a drum LAB's count at the drum's own (a 0 kept, read as that drum's 4 or 6: its bar at nothing) */
static float x_true(int i, float f, const char *t)
{
    uint32_t p, r = pg_at(&p), v = 0u;
    const char *c;
    if (x_kind_now == 1u)
        return (x_door ? kp_addr(p, (uint32_t)i & 3u) : ui.page == PG_KICK ? kick_part() * 4u + ((uint32_t)i & 3u) : 0u) == 30u * 4u ?
               (float)klab.cur.src * (1.0f / (float)KICK_MEMS) : f;
    if (x_kind_now != 2u || f != 0.0f || !DR_ISLAB(p) || r < R_SN || r > R_CP)
        return f;
    for (c = t; *c >= '0' && *c <= '9'; c++)
        v = v * 10u + (uint32_t)(*c - '0');
    if (c == t || *c || !v)
        return f;
    r = DR_Q(p) - 3u;                    /* (its LAB's page: ui/perclab.c lab_norm) */
    p /= DR_PN;
    r = p == PV_SNARE ? (uint32_t)SNL_HI[SNL_AT[r % (SNL_PAGES - 1u)][i & 3]] : (uint32_t)XL_HI[xl_of(p)][(r % XL_MAKE) * 4u + ((uint32_t)i & 3u)];
    return v <= r ? (float)v / (float)r : f;
}
static void lb_x_knob(int i, lb_xknob_t *o)   /* (inside a visit; as the Studio's ed_knob, ui/studio.c) */
{
    char t[24];
    const char *nm;
    float f;
    t[0] = 0;
    if (x_mty()) {                       /* (a band of MID TYPE: K1 alone, its TYPE) */
        nm = i ? "" : "TYPE", f = i ? -1.0f : foot_norm(x_band - 1);
        if (!i)
            knob_value(x_band - 1, t);
    } else if (x_kind_now == 4u) {
        nm = XREST[x_rest][i & 3].name;
        f = -1.0f;
        if (nm) {
            x_rest_text(i & 3, t, sizeof t);
            f = (float)(x_rest_v(i & 3) - XREST[x_rest][i & 3].lo) / (float)(XREST[x_rest][i & 3].hi - XREST[x_rest][i & 3].lo);
        }
    } else if (x_fx()) {                 /* (an effect: MAIN, or its MORE, its MOD, COMP's bands) */
        const uint32_t sl = fx_foc();
        nm = fx_param_name(sl, i);
        fx_value(sl, i, t);
        f = mb_detail(sl) ? ui.fx_page == MBP_GAIN && i == 3 ? (float)mbc_at(sl)->solo / (float)MB_BANDS : *mb_knob_val(mbc_at(sl), i)
            : x_detail(sl) ? fxx_of(sl)->x[(uint32_t)i + (ui.fx_page == XP_MOD ? 4u : 0u)] : fxd_norm(sl, (uint32_t)i);
    } else if (x_door) {                 /* (its door: ui/page.h) */
        nm = knob_name(i);
        knob_value(i, t);
        f = x_true(i, foot_norm(i), t);
    } else if (ui.page == PG_KEQ) {
        nm = KEQ_NAME[ui.keq_part & 1u][i & 3];
        keq_value(i, t);
        f = set.keq[(ui.keq_part & 1u) * 4u + (uint32_t)(i & 3)];
    } else {
        nm = kick_knob_name(i);
        kick_value(i, t);
        f = x_true(i, kick_knob_f(i), t);
    }
    lb_copy(o->name, nm ? nm : "", sizeof o->name);
    lb_copy(o->val, t, sizeof o->val);
    o->norm = f;
}
int lb_x_read(const lb_xaddr_t *ad, int n, lb_xknob_t *out)
{
    int i, k, ok = 0;
    for (i = 0; i < n; i++) {
        lb_xaddr_t a = ad[i];
        int fx = (a.kind & 0x80u) != 0u;   /* (kind | 0x80: an effect's slot, knob 0 the effect, 1 on / off) */
        a.kind &= 0x7Fu, fx &= a.kind != 4u;
        memset(&out[i * 4], 0, 4 * sizeof *out);
        if (lb_x_enter(a)) {
            if (fx && x_fx()) {
                const brk_fxslot_t *sl = fx_sl(fx_foc());
                lb_copy(out[i * 4].name, "EFFECT", sizeof out->name);
                lb_copy(out[i * 4].val, sl->type == FXT_EMPTY ? "EMPTY" : fx_name(fx_foc()), sizeof out->val);
                out[i * 4].norm = -1.0f;
                lb_copy(out[i * 4 + 1].name, "ON", sizeof out->name);
                lb_copy(out[i * 4 + 1].val, sl->type == FXT_EMPTY ? "-" : sl->on ? "ON" : "OFF", sizeof out->val);
                out[i * 4 + 1].norm = sl->on ? 1.0f : 0.0f;
            } else if (fx && ui.page == PG_FX) {   /* (28 Dec 2026: SPACE's, the same way) */
                lb_copy(out[i * 4].name, "EFFECT", sizeof out->name);
                lb_copy(out[i * 4].val, SP_NAME[spc_room()], sizeof out->val);
                out[i * 4].norm = -1.0f;
                lb_copy(out[i * 4 + 1].name, "ON", sizeof out->name);
                lb_copy(out[i * 4 + 1].val, spc_room() ? "ON" : "OFF", sizeof out->val);
                out[i * 4 + 1].norm = spc_room() ? 1.0f : 0.0f;
            } else if (!fx)
                for (k = 0; k < 4; k++)
                    lb_x_knob(k, &out[i * 4 + k]);
            ok++;
        }
        lb_x_leave();
    }
    return ok;
}
static void x_ran(int knob, int d);      /* (lbfm1.c: written down for a real FM-1 that follows) */
static void lb_x_turn1(int knob, int d)
{
    const int fx = x_kind_now != 4u && x_fx();
    x_ran(knob, d);
    if (x_mty() && knob >= 0 && knob < 4) {
        if (!knob)
            page_turn(x_band - 1u, d);
    } else if (knob >= 0 && knob < 4 && x_fix >> knob & 1)
        return;
    else if (x_kind_now == 4u) {
        if (knob >= 0 && knob < 4)
            x_rest_turn(knob, d);
    } else if (!fx && knob == 4 && ui.page == PG_FX) {   /* (28 Dec 2026: SPACE's wheel, OFF ROOM HALL .., as an effect's) */
        (void)spd_presets(d);
    } else if (!fx && knob == 5 && ui.page == PG_FX) {
        if ((spc_room() != 0u) != (d > 0))
            (void)spd_onoff();
    } else if (fx && knob == 4) {
        fx_type_turn(d);
        ui.fx_page = 0u;
    } else if (fx && knob == 5) {
        if (fx_on(fx_foc()) != (d > 0))
            fx_switch(d > 0);
    } else if (knob == 6 && x_kind_now == 1u)   /* (6: the sound's memory, PRESETS: KICK 1-20, a drum's 1-10) */
        kick_mem_turn(d);
    else if (knob == 6 && x_kind_now == 2u)
        perc_mem_turn(ui.pvoice, d);
    else if (knob < 0 || knob > 3)
        return;
    else if (fx)
        fx_knob_turn(fx_foc(), knob, d);
    else if (x_door)
        page_turn((uint32_t)knob, d);
    else if (ui.page == PG_KEQ)
        keq_turn(knob, d);
    else
        kick_knob_turn(knob, d);
}
int lb_x_turn(lb_xaddr_t ad, int knob, int detents, lb_xknob_t *after)
{
    int r = 0, i, d = detents > 0 ? 1 : -1, n = detents < 0 ? -detents : detents;
    if (lb_x_enter(ad)) {
        for (i = 0; i < n && i < 400; i++)
            lb_x_turn1(knob, d);
        if (after && knob >= 0 && knob < 4)
            lb_x_knob(knob, after);
        r = 1;
    }
    lb_x_leave();
    return r;
}
/* (28 Dec 2026) the pauses the FM-1 waits for before a knob goes past its last value (X FREQ at 40 HZ, a band's Q at its widest bell, THIS KICK at
 * 0: 0.3 s, against a turn too quick): a value asked for by name or by its place gets there without them */
static void x_rested(void)
{
    lock_brk.dir = lock_drum.dir = 0;    /* (the filters at OFF and BRK MIX at 0 dB: half a second before their other side) */
    BMX_LK = 0u;
    xo_last = plat_ms() - XO_GUARD_MS;
#if LB_AG
    ag.zt = plat_ms() - OFF_GUARD_MS;
#endif
#if LB_KEQ
    now_ms -= 300u;                      /* (its time is kq_step's own: a step that goes nowhere, 0.3 s ago) */
    (void)kq_step(0, 1, 1);
    now_ms += 300u;
#endif
}
/* a detent of that knob, and what it reads then; 1: its text or its gauge moved (a gauge that is no number, out of a made file, stays where it is: it was never equal
   to itself, and a walk to the knob's end had none, 29 Dec 2026) */
#define X_STILL 30                       /* (so many without either: its end. HIT DECAY has nine at 1 MS, MID EQ's FREQ eight at 20 HZ) */
static int x_det(int knob, int d, lb_xknob_t *k)
{
    lb_xknob_t was = *k;
    x_rested();
    lb_x_turn1(knob, d);
    lb_x_knob(knob, k);
    return (k->norm != was.norm && (k->norm == k->norm || was.norm == was.norm)) || strcmp(k->val, was.val);
}
int lb_x_options(lb_xaddr_t ad, int knob, lb_opts_t *o)   /* (lb_x_list's, without the gauges) */
{
    lb_xlist_t l;
    int n = lb_x_list(ad, knob, &l);
    memcpy(o, &l.o, sizeof *o);
    return n;
}
static void lb_x_part(lb_xpart_t *o, const char *sect, const char *part, lb_xaddr_t a)
{
    lb_xknob_t kn[4];
    int k;
    memset(o, 0, sizeof *o);
    lb_copy(o->sect, sect, sizeof o->sect);
    lb_copy(o->part, part, sizeof o->part);
    o->ad = a;
    lb_x_read(&a, 1, kn);
    for (k = 0; k < 4; k++)
        lb_copy(o->kname[k], kn[k].name, sizeof o->kname[k]);
}
int lb_x_parts(int what, lb_xpart_t *out, int max)
{
    int n = 0;
    uint32_t s, j;
    if (what == 0) {                     /* the seven tabs and their pages, then MORE's settings: as the Studio lists them (ED_INFO), but those another
                                          * page shows as well */
        for (s = 0; s < 8u; s++) {
            const row_t *r = &ROW[R_KP + (s < 7u ? s : 0u)];
            const uint32_t from = s < 7u ? r->first : 0u, to = s < 7u ? from + r->n : (uint32_t)MR_N;
            for (j = from; j < to && n < max; j++) {
                lb_xaddr_t a = {1u, 0u, 0u, 0u};
                if (s < 7u ? j == KD_MORE : MR_K[j][3] != 0u)
                    continue;
                a.a = (uint8_t)(s == 7u ? ED_MR + j : j >= KD_FX1 ? KP_BASE + 2u + j - KD_FX1 : ED_PG + j);
                lb_x_part(&out[n++], s < 7u ? r->tab : KP_PART[KD_MORE], s < 7u ? KP_PART[j] : MR_NAME[j], a);
            }
        }
        return n;
    }
    if (what >= 1 && what <= 3) {        /* a drum's: SOUND, (the snare's, the hat's) BREAK, SHAPE, its ROOM (DROP, TIME, LIFT beside it), then its LAB's pages */
        const uint32_t v = (uint32_t)(what - 1);
        const uint32_t hb = v < 2u;      /* (LB_BHIT: BREAK the second) */
        for (j = 0; j < 3u + hb + lab_np(v) && n < max; j++) {
            const uint32_t q = hb && j ? j - 1u : j;
            lb_xaddr_t a = {2u, (uint8_t)(hb && j == 1u ? DR_NUM + 2u : q < 2u ? DR_NUM + q : q == 2u ? 2u : 1u + q), (uint8_t)what, 0u};
            lb_x_part(&out[n++], q < 3u ? DRUM_NAME[what] : "LAB", LP_PART[v * DR_PN + j], a);
        }
        return n;
    }
    return 0;
}
int lb_x_step(lb_xaddr_t ad, int knob, int steps, lb_xknob_t *after)
{
    int done = 0, d = steps > 0 ? 1 : -1, n = steps < 0 ? -steps : steps;
    lb_xknob_t k;
    if (knob < 0 || knob > 3 || !lb_x_enter(ad)) {
        lb_x_leave();
        return 0;
    }
    lb_x_knob(knob, &k);
    while (done < n && done < 400) {
        char last[20];
        int still = 0, moved = 0;
        lb_copy(last, k.val, sizeof last);
        while (still < X_STILL && !moved) {   /* (28 Dec 2026: to the next text, however long this one stays: it gave up after four) */
            still = x_det(knob, d, &k) ? 0 : still + 1;
            moved = strcmp(k.val, last) != 0;
        }
        if (!moved)
            break;
        done++;
    }
    if (after)
        *after = k;
    lb_x_leave();
    return done;
}
#include "lbwin.c"
#include "lbheard.c"
#include "lbfm1.c"
