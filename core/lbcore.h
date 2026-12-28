/* LOAF BREAKER VST: the firmware's core as a library (lbcore.c), a C API the plugin loads (lbcore.dll / liblbcore.so).
 * Everything is called from one thread: the plugin's audio thread. */
#pragma once
#include <stdint.h>
#ifdef _WIN32
#define LB_API __declspec(dllexport)
#else
#define LB_API __attribute__((visibility("default")))
#endif
#ifdef __cplusplus
extern "C" {
#endif
/* the page as the FM-1's screen shows it, for the VST's own interface (lb_model): its domain, its tabs (the one lit),
 * the part ALGORITHM turns, the four knobs (their names and values, SEL's when SEL is held or locked), the black keys'
 * functions, the transport */
#define LB_TABS 16
typedef struct {
    char dom[16], label[16];             /* LIVE, SOUNDS...; KICK, DRUMS, BREAK or the domain */
    int ntabs, tab_on;
    char tabs[LB_TABS][16];
    char part[24];                       /* the part ALGORITHM turns ("" none) */
    char kname[4][16], kval[4][20];
    float knorm[4];                      /* 0..1, or -1: no gauge */
    int sel;                             /* SEL held or locked: the knobs are SEL + K1-K4's */
    char pad[12][8], padlong[12][20];    /* the black keys' functions (11), then the REC key's */
    int padon[12];
    int playing, step, bar16, slice, key, page, novice;
    float bpm, pos;                      /* the tempo; the playhead in the break's samples */
    char brk[16];
    int pattern;                         /* 1..64 */
    char say[2][24];                     /* the header's message (app_say), "" none */
    uint32_t say_n;                      /* moves with each new message */
    int skin;                            /* the FM-1's skin (SETUP K1), 0..23 */
    int kslot;                           /* the kick playing, 1..20, and the built-in it came from */
    char kpre[20];
    float klev[5];                       /* its layers' levels 0..1: SUB PUNCH GRIT CLICK, then TOK */
    char dpre[3][16];                    /* SN HH CP: their presets, their levels */
    float dlev[3];
    int wstyle;                          /* the FM-1's WAVE TYPE (SYSTEM › DISPLAY): 0 RGB, 1 SERATO, 2 3 BAND, 3 BLUE */
    int drum;                            /* (ABI 18) SOUNDS › DRUMS: the drum edited, 1..3 SN HH CP (its tabs are its
                                          * sections since the firmware's 0.9.102); 0 otherwise */
    int kctx[4];                         /* (ABI 22, 4 Dec 2026, FLEXOR: "la même logique de menu contextuel ... sur les 4
                                          * effets de knobs") each knob's context as the FM-1's foot frames it: 0 the
                                          * page's, 1 a key held, 2 SEL, 3 REC (kname / kval / knorm then those it draws) */
    int kbip[4];                         /* its gauge from the middle (the DJ filters) */
    int locks;                           /* bit 0 SEL locked, 1 REC held, 2 REC locked, 3 REC MODE BLACK KEYS */
    char bp[16];                         /* (ABI 27, the firmware's 0.9.128 header) BRK SEQ's pattern: BPn or a preset's
                                          * name, ">" behind it while one is asked */
    int bp_state;                        /* 0 off or empty, 1 heard, 2 asked (the next) */
    char pat[12];                        /* (ABI 31, the firmware's 8 Dec 2026 header) the pattern as the FM-1 names it:
                                          * "P3", "P3>" another asked, "C1 P3" a chain playing, "C2>" one picked */
    int pat_state;                       /* 0 as it plays, 2 one asked (the FM-1's amber) */
    int ch_n, ch_at, ch_drop;            /* (ABI 31, the firmware's 15 Dec 2026 HOME bands) the chain playing's places with
                                          * something (0 none, a track playing), the one playing, the one a drop goes to
                                          * (-1 none): the pattern chain's, else BRK CHAIN's */
    uint32_t ch_land;                    /* a bit a place: a drop lands there (every four: 1 and 5 of eight) */
} lb_model_t;
enum { LB_FX, LB_SEL, LB_ENV, LB_LFO, LB_EDIT, LB_GLO, LB_HOME, LB_SAVE, LB_ARP, LB_SEQ, LB_PLAY, LB_REC, LB_OCTDN, LB_OCTUP };
enum { LB_SELECT, LB_ALGO, LB_PRESET, LB_K1, LB_K2, LB_K3, LB_K4 };
#define LB_ABI 36
LB_API int lb_abi(void);
/* boot (with the saved flash image given before, or a new FM-1's), then run up to `ms` simulated milliseconds silently
 * (the start screen; the mode question answered EXPERT) */
LB_API void lb_init(uint32_t ms);
/* one simulated millisecond: input, the app's loop, then its frame (UI) every few ms */
LB_API void lb_ms(int frame);
/* `frames` stereo frames at 44.1 kHz, interleaved, -1..1 */
LB_API void lb_audio(float *lr, uint32_t frames);
/* (ABI 21, 3 Dec 2026) the same, and `st` (3 floats a frame, or 0) the KICK, DRUMS and BREAK each as it goes into the
 * chain (mono, at the main's scale; the FX, the limiter and MASTER are the main output's alone): the VST's own outputs */
LB_API void lb_audio_ex(float *lr, float *st, uint32_t frames);
LB_API int lb_midi_in(uint32_t pkt);      /* a USB-MIDI packet (cable 0) */
LB_API int lb_midi_out(uint32_t *pkt);
/* (ABI 29) what the player played since, as short MIDI messages (status | note << 8 | velocity << 16): slices 48..63
 * channel 1 held as the keys, the black keys 64..74 (lb_midi_in presses them again), drums 36 38 42 46 39 channel 10; `ago` the core frames since it came. The sequencer's
 * own hits are not in it. 0: none left */
LB_API int lb_perf_out(uint32_t *msg, uint32_t *ago);
LB_API void lb_button(int b, int down);   /* LB_FX .. LB_OCTUP */
LB_API void lb_key(int k, int down, int vel);   /* 0..26: the FM-1's keys, F3 .. G5 */
LB_API void lb_turn(int role, int detents);     /* LB_SELECT .. LB_K4 */
/* the FM-1's own encoder (the VST played from it, its CONTROLLER): its detents at once, as the FM-1 reads them, and
 * SELECT the tempo there as on the FM-1 (the firmware's lb_hw_sel) */
LB_API void lb_turn_hw(int role, int detents);
/* the FM-1 playing the VST (its CONTROLLER): its white keys the slices on SEQ too, as on HOME (1), or the page's (0) */
LB_API void lb_ctl_keys(int on);
LB_API void lb_tempo(int detents);              /* the tempo, 1 BPM a detent (SELECT never in the VST) */
/* (ABI 19, 3 Dec 2026) the host's tempo as it is, every block, playing or stopped (0: none): with SYNC on the core
 * plays at it, no longer fitted from the clock's ticks (the firmware's LB_BIG lb_hbpm) */
LB_API void lb_host_tempo(float bpm);
/* (ABI 20, 3 Dec 2026) the firmware's knob functions (SEL + K1-K4's, the motions'): how many, a name, the value 0..1 read
 * and set (turned there as a motion does; DRUM FLT and BRK FLT straight): the VST's automatable macros */
LB_API int lb_sk_n(void);
LB_API int lb_sk_name(int f, char *out, int cap);
LB_API float lb_sk_get(int f);
LB_API void lb_sk_set(int f, float v);
LB_API void lb_master(int v);                   /* 0..1023 */
LB_API uint32_t lb_screen(uint16_t *rgb565);    /* the 240 x 240 screen copied; its change count */
LB_API uint32_t lb_leds(uint8_t *out, uint32_t n);   /* the LEDs (columns x lines), n bytes at most */
/* the lights as the firmware gave them (plat_lights, plat_lights_mid): o[0] the buttons lit (bit 14: PLAY's green),
 * o[1] the buttons glowing, o[2] the keys lit, o[3] mid, o[4] glowing (bit k: key k, 0..26), o[5] the glow 0..2 (the
 * FM-1 as the VST's controller lights itself from them) */
LB_API void lb_lights(uint32_t *o);
LB_API int lb_playing(void);
LB_API uint32_t lb_flash_size(void);
LB_API uint32_t lb_flash_store(void);     /* (ABI 34) its first bytes, the saved objects; past them the player's own breaks, which a state (below) hasn't */
LB_API uint32_t lb_flash_get(uint8_t *out, uint32_t n);   /* the saved objects as the FM-1 keeps them */
LB_API int lb_flash_set(const uint8_t *in, uint32_t n);   /* before lb_init */
LB_API void lb_bank(const uint8_t *p, uint32_t n);   /* the break bank (breaks.bank), before lb_init; kept alive by the caller */
LB_API int lb_breaks(void);
LB_API int lb_break_name(int i, char *out, int cap);   /* break i's name (1), 0 none */
LB_API void lb_break_go(int i);
/* the song: a track (0..7) read whole, written whole (each item checked), played / stopped / picked. it[]: 0 the end,
 * 1..64 that pattern, 0xFE a drop, 0xFD a gap; rep its loops (1..16); tb a pattern item's break (0 the one playing,
 * else break + 1; a drop's: bit 0 stutter, 1-2 gap keeps, 3-6 its DROP n); tk its kick (0 the one playing, else KICK n) */
typedef struct {
    int track, cur, on, pos, end, from;  /* this one; the track picked; playing; the item playing; at its end 0 LOOP
                                          * 1 STOP 2 HOLD; the item it starts from */
    uint8_t it[32], rep[32], tb[32], tk[32];
    int patbars, dropbars;               /* a pattern's loop in bars; a drop's build */
} lb_track_t;
LB_API void lb_track(int t, lb_track_t *o);
LB_API void lb_track_write(const lb_track_t *t);
LB_API void lb_track_play(int op, int t);                       /* break i, as ALGORITHM asks for one */
LB_API int lb_get(int what);                     /* 0 break, 1 breaks, 2 per-break bytes saved, 3 length, 4 rate */                      /* how many breaks there are */
LB_API void lb_model(lb_model_t *m);
/* the break playing: its waveform in n columns (peak 0..1, then low / mid / high energy 0..1, 4 floats a column), its
 * slices' starts in 0..1 (up to 32), their count; its serial (moves when another break comes in) */
LB_API uint32_t lb_wave(float *cols, int n, float *slices, int *nslices);
/* the sound's picture (FLEXOR: "un vrai visuel sur le kick, une vraie waveform"): what 0 the kick as heard, 1..3 SN HH CP;
 * n columns (up to 2048) over ms (20..3000): 5 floats a column, the wave (-1..1, the kick's), lows, mids, highs, peak
 * (0..1, the FM-1's RGB view); lb_pic_sig moves when the sound changes. The break: lb_wave_mm, its min / max a column */
LB_API uint32_t lb_pic_sig(int what);
/* (ABI 30) DISTO's wavetable, the kick playing's: n points of its curve at DISTO's drive (y), the attack's with SCAN (ya),
 * its table and place (each cap bytes); 1 DISTO on */
LB_API int lb_wt(float *y, float *ya, int n, char *table, char *place, int cap);
LB_API int lb_pic(int what, int n, int ms, float *out);
LB_API void lb_eyes(int on);             /* (ABI 35) 0: the FM-1's screen isn't shown (its KICK and DRUMS pages' pictures not worked out); 1 as at start */
LB_API int lb_wave_mm(float *mm, int n);
LB_API void lb_drum_hit(int d);
LB_API int lb_key_index(int black, int i);
/* a key's own settings, as when it is held (FLEXOR: "gérer les paramètres des touches du clavier en faisant un clic
 * gauche dessus"): a white key (black 0, i 0..15) its LENGTH PITCH MODE DECAY, a black key (black 1, i 0..10, 11 the
 * REC key) its function's knobs; name[k] "" where a knob does nothing. 0: no such key */
typedef struct { char fn[24]; char name[4][16]; char val[4][20]; int n; } lb_keyknobs_t;
LB_API int lb_key_knobs(int black, int i, lb_keyknobs_t *o);
LB_API void lb_key_knob_turn(int black, int i, int k, int d);       /* the FM-1 key (0..26) of white key i (0..15) or black key i (0..10) */
LB_API void lb_save(void);
/* the sequencer (the VST's PATTERN page; FLEXOR, 24 Nov 2026: "il me faut un vrai séquenceur"): the pattern in RAM whole,
 * as the firmware's SEQ has it (the Studio's ED_SEQ, read straight) */
typedef struct {
    int pat, next, playing, bar64, bstep;  /* 0..63, the next (-1 none), PLAY, the drums' step 0..63 and the break's 0..31
                                          * (-1 none) */
    int slices, blen;                      /* the break's slices, its steps (32) */
    int bars[4];                           /* KICK SN HH CP: their bars (1, 2, 4) */
    int novice, changed, clip;             /* BEGINNER; the group in RAM changed (another group: SAVE first); the
                                          * pattern copied (-1 none) */
    uint16_t mask[4][4];                   /* each drum's bars, a bit a step */
    uint8_t sb[4][64];                     /* each step's HITS - 1 (bits 0-1), COND (2-4), NUDGE (5-7); the drums' 32 */
    int8_t note[64];                       /* the kick's notes, semitones */
    uint8_t brk[32][3];                    /* the break's steps: slice (0 OFF, 1 LOOP, 2.. slice 1..), pitch (int8), flags
                                          * (bit 0 reverse, 1-2 repeat - 1) */
    char snd[4][20];                       /* what each lane plays ("KICK 4", "SNARE 2" ...) */
    char brkname[16];
    uint8_t hopen[32];                     /* (ABI 17, the firmware's 0.9.97) each hat step open (OH, 1) or closed (HH, 0): a
                                          * drum step's knob 0 on the hat (lb_step 2, c 0) turns it, right open */
    int lane;                             /* (ABI 25) the lane ALGORITHM is on: 0 / 1 the break's bars, then 2 + drum * 4 + bar */
} lb_seq_t;
LB_API void lb_seq(lb_seq_t *q);
/* a sequencer edit, through SEQ's own code (the same clamps and undo): op 1 a drum step on / off (a the drum 0..3, b its
 * step 0..63), 2 a drum step's knob (c 0 NOTE, 1 HITS, 2 COND, 3 NUDGE; d the turn), 3 a lane's (b its bar; c 0 FILL,
 * 1 SOUND, 2 CLEAR / 4X4, 3 LENGTH), 4 a break step's (b 0..31; c 0 SLICE, 1 PITCH, 2 REPEAT, 3 REVERSE), 5 the pattern
 * a (0..63), 6 undo; 7 copy the pattern, 8 paste it here, 9 a lane a step later / earlier (a 0..3 the drums, 4 the
 * break; d), 10 a lane's bar copied (a; b the bar, c the bar it goes to), 11 the drums cleared, 12 the break's steps
 * cleared, 13 the whole pattern cleared; 1 done, 0 refused */
LB_API int lb_step(int op, int a, int b, int c, int d);
/* the 64 patterns' pictures (four groups of 16, the one in RAM as it is, the others as saved): each 40 bytes, the drums'
 * bars (4), their masks (4 x 4 u16), the break's steps on (u32) */
LB_API void lb_patterns(uint8_t *out /* 64 x 40 */);
/* the pages as menus (FLEXOR, 24 Nov 2026: "des vrais menus, pas juste quelque chose pour contrôler le petit aperçu"):
 * every part of the tab shown (ALGORITHM's round, from the one shown), each with its four knobs, looked at ahead and the
 * core put back as it was; their count (1: the tab has no parts) */
typedef struct {
    char part[24];
    char kname[4][16], kval[4][20];
    float knorm[4];
    char say[48];                        /* (ABI 32) its sentence, the FM-1's header as it comes ("THE WHOLE KICK PUSHED HARD") */
} lb_part_t;
LB_API int lb_scan(lb_part_t *out, int max);
/* every value knob k (0..3) of part p (lb_scan's order) can take, in order, the one it has now at cur; wrap: a list
 * that goes round; more: longer than this holds. Looked at ahead, the core put back */
#define LB_OPT_MAX 256
#define LB_OPT_LEN 20
typedef struct {
    int n, cur, wrap, more;
    char v[LB_OPT_MAX][LB_OPT_LEN];
} lb_opts_t;
LB_API int lb_options(int part, int knob, lb_opts_t *o);
/* an effect's page (a kick's FX1 / FX2, a slot of the chain): the effects PRESETS goes through, in order, and the one
 * in use (cur); 0 elsewhere. Picked: PRESETS turned by the difference */
LB_API int lb_fx_list(char (*names)[16], int max, int *cur);
/* part p's knob k (lb_scan's order) moved `steps` values (each a change, whatever detents it takes), the part shown
 * then back; the values it moved */
LB_API int lb_set(int part, int knob, int steps);
/* the VST <-> FM-1 translation (fm1sync.c): the state as an FM-1 backup image (LBRK; room: 80 KB), its length or 0;
 * an FM-1 backup into the store (0 done, 1 not one, 2 damaged), then the core booted again from lb_flash_get */
LB_API uint32_t lb_fm1_export(uint8_t *out, uint32_t cap, char *report, uint32_t rcap);
LB_API uint32_t lb_fm1_export_for(const uint8_t *fm1, uint32_t fn, uint8_t *out, uint32_t cap, char *report, uint32_t rcap);   /* .. for the FM-1 this
                                          * backup was just read from: its firmware's break numbers, its own breaks kept (28 Dec 2026) */
LB_API int lb_fm1_edition(const uint8_t *img, uint32_t n);   /* 1 everybody's firmware, 2 the CUSTOM BLACK, 0 not a backup */
LB_API int lb_edition(void);             /* this core: 0 everybody's, 1 FLEXOR's own */
LB_API int lb_fm1_import(const uint8_t *img, uint32_t n, char *report, uint32_t rcap);                      /* SAVE: everything into the flash image */
LB_API void lb_sync(int on);
/* the pick (FLEXOR: "exporter ou importer des choses, patterns ou tracks ou kicks"): some kicks (0..19), patterns
 * (0..63), tracks (0..7) between the VST and an FM-1 backup, the rest of the other side as it was */
enum { LB_PICK_KICK, LB_PICK_PATTERN, LB_PICK_TRACK };
typedef struct { uint8_t kind, from, to, rsv; } lb_pick_t;
typedef struct {
    char kick[20][20];                   /* each kick memory's PRESET name */
    int kick_live;                       /* the kick playing (0..19) */
    uint8_t pat[64];                     /* 0 never saved, 1 empty, 2 notes on it */
    uint8_t trk[8];                      /* each track's items */
} lb_list_t;
LB_API int lb_fm1_list(const uint8_t *img, uint32_t n, lb_list_t *o);   /* img 0: the VST's; 0 done */
LB_API uint32_t lb_fm1_put(const uint8_t *fm1, uint32_t n, const lb_pick_t *p, int np, uint8_t *out, uint32_t cap,
                           char *report, uint32_t rcap);   /* VST -> the FM-1's backup: the new image's length */
LB_API int lb_fm1_take(const uint8_t *fm1, uint32_t n, const lb_pick_t *p, int np, char *report, uint32_t rcap);
                                         /* the FM-1's backup -> the VST's store (then a fresh core): the picks taken */
/* (ABI 36, 28 Dec 2026) two backups of an FM-1 piece by piece: what is not the same (lbitem.c): a bit a kick, a bit a pattern, a bit an object of
 * the save its kicks and patterns aside (the settings, the mix, the keys ..); 0 done, 1 not a backup, 2 damaged */
typedef struct { uint32_t kick, pat[2], rest; } lb_diff_t;
LB_API int lb_fm1_diff(const uint8_t *a, uint32_t na, const uint8_t *b, uint32_t nb, lb_diff_t *o);
/* one kick whole as a blob (the plugin's library: each a file, named, in folders): its size; read from kick memory k of
 * an FM-1 backup (img) or the VST's (img 0); heard alone (stereo 44.1 kHz frames, the core as it was after); put into
 * an FM-1 backup's memories (the new image) or the VST's (its store, then a fresh core) */
LB_API uint32_t lb_kick_size(void);
LB_API int lb_kick_read(const uint8_t *img, uint32_t n, int k, uint8_t *blob);
LB_API uint32_t lb_kick_render(const uint8_t *blob, float *lr, uint32_t frames);
LB_API uint32_t lb_fm1_put_kicks(const uint8_t *fm1, uint32_t n, const uint8_t *blobs, const uint8_t *to, int nk,
                                 uint8_t *out, uint32_t cap);
LB_API int lb_vst_put_kicks(const uint8_t *blobs, const uint8_t *to, int nk);                    /* follow the MIDI clock in (tempo, start, stop) */
/* (ABI 22, 4 Dec 2026, FLEXOR: "un séquenceur de break bien visuel qui fonctionne de la même façon") HOME › BRK SEQ as
 * the VST draws it: the pattern playing (BP1-BP16 or a built-in), each lane's steps (K S H L: on; FX: its byte, brk.h
 * brk_poly_fx's), its length, the step playing */
typedef struct {
    int off, cur;                        /* switched off (the BSQ key); the pattern, set2.pl_cur's code */
    char name[16];                       /* BP1 .. or the preset's name */
    int n[5];                            /* each lane's steps (1..64): K S H L FX */
    int head[5];                         /* the step playing in each, -1 stopped */
    uint8_t st[5][64];
    char mark[64][2];                    /* the FX row's letters, as the FM-1 draws them */
    int fxsel;                           /* the effect the FX row's steps put (0..fxn-1) */
    int fxn;
    char fxname[24][12];
    char mix[4][2][16];                  /* MIX: VARY GAPS PICK and the next pattern, name and value */
    int row;                             /* (ABI 24) the row ALGORITHM is on: lane * 4 + bar, 20 MIX */
} lb_bseq_t;
LB_API void lb_bseq(lb_bseq_t *o);
/* an edit through BRK SEQ's own code: op 1 lane a's step b on / off (FX: the effect picked put or taken), 2 the pattern
 * a detents on (as its PRESETS), 3 the FX row's effect a, 4 lane a's LENGTH b detents, 5 BRK SEQ on / off (the BSQ key's
 * switch); 1 done */
LB_API int lb_bseq_edit(int op, int a, int b);
/* (ABI 23, 4 Dec 2026, FLEXOR: "les vues de chaos, shred, etc.") the pages' own views, read from the firmware's state:
 * kind 1 the black keys (ARP › KEYS), 2 ARP's sixteen effects, 3 MOTION (the pattern's motion),
 * 4 CHAOS (the break's slices and their roles, this loop's chaos step by step) */
typedef struct {
    int kind;
    /* 1: black keys */
    int bk_rows;                         /* (ABI 33) the layers there are: 3, or 4 (FLEXOR's own: SEL + REC, the CUSTOM BLACK's) */
    int bk_layer;                        /* the layer shown: 0 the key, 1 SEL +, 2 REC +, 3 SEL + REC */
    int bk_sel, bk_preset, bk_recmode;   /* the key edited (0..10, 11 / 12 OCT- OCT+), the layout, REC MODE BLACK KEYS */
    char bk_presetname[16];
    int bk_fn[4][13];                    /* each layer's function per key: BLACK BKF_* (-1 none), SEL / REC -1 its own */
    int bk_lit[11];                      /* each key's function heard now */
    int nf;                              /* the functions: their short and long names */
    char fname[96][4];
    char flong[96][16];
    int grid[50];                        /* the firmware's grid (5 rows of 10): BKF_* , -2 ITS OWN, -1 empty */
    char fam[5][8];
    uint32_t famcol[5];                  /* 0xRRGGBB */
    /* 2: ARP: the sixteen effects of the tab shown (EFFECTS, or FLEXOR's own EFFECTS 2: ar_page 1); ar_pages how many tabs there are */
    int ar_page, ar_pages;
    int ar_on, ar_lat, ar_last, ar_latchmode;   /* bit per effect: sounding, latched; the effect touched last; LATCH */
    int ar_amt[16], ar_route[16];        /* amount 0..100; 0 ALL, 1 BREAK, 2 KICK, 3 BRK+DRUMS */
    char ar_name[16][12];
    /* 3: MOTION */
    int mo_kind, mo_cur, mo_rec, mo_pos, mo_len, mo_off;   /* the pattern's kind (name below), the motion playing
                                          * (1..8), REC armed, the place (-1 stopped), the chain's steps, the MOT switch */
    char mo_kindname[12];
    char mo_fn[4][16];                   /* each lane's function, "" none */
    uint8_t mo_v[4][64];                 /* the motion playing's values, 255 nothing */
    /* 4: CHAOS */
    int ch_page;                         /* (ABI 32) the part: 0 GENERATOR, 1 HOW MUCH, 2 WHERE, 3 FILL */
    int ch_on;                           /* heard */
    int nsl;                             /* the break's slices and each one's roles (1 << K S H P) */
    uint8_t role[64];
    int ch_step;                         /* the break's step playing, -1 stopped */
    int8_t ch_plain[32], ch_heard[32];   /* each step's slice as written, as the chaos plays it (-1 none) */
    uint8_t ch_rev[32], ch_rat[32];      /* reversed, ratchet */
    char ch_k[4][2][16];                 /* the page's four knobs, name and value */
    /* 5: SPLIT (the break playing's; the slices and roles above are the break's) */
    int sp_ok, sp_on, sp_bara, sp_barb;  /* split possible on this break; on; the bar of A, of B (0 bar 1, 1 bar 2) */
    char sp_a[16], sp_b[16];
    int sp_disp, sp_own, sp_lvl, sp_chg; /* (ABI 28, 9 Dec 2026: the firmware's split redone) DISPO 0 HALF .. 10 GRID, B at
                                          * its own pitch, B LEVEL 0..100 %, CHANGE BY SPLIT (every break's) */
    unsigned int sp_mask;                /* a bit a 16th of the loop, 1 B */
    char sp_dname[16];                   /* the DISPO's name */
    /* 6: ENV › DROP: its three parts' knobs, BUILD, AFTER, SOUND, name and value */
    char dr_k[3][4][2][16];
    char dr_crash[16], dr_bkick[16];
    int dr_state;                        /* 0 nothing, 1 asked (from the next bar), 2 building */
    float dr_prog;                       /* the build's progress 0..1 */
    int dr_playing;
    /* 7: SEQ › STEP: the pattern's break steps (0 REST, 1 the loop, 2 + slice), each one's roll, the step written next */
    int stp_n, stp_cur, stp_playing, stp_head;
    uint8_t stp_v[64], stp_roll[64];
    char stp_rollname[10][6];
    int mo_lane;                         /* (ABI 25) MOTION's K3 LANE: 0..3, 4 ALL */
} lb_view_t;
LB_API void lb_view(int kind, lb_view_t *o);   /* (kind | 0x100: 2's, EFFECTS 2's whatever is shown; | 0x200: EFFECTS') */
/* an edit through the page's own code: kind 1: op 1 key a picked (layer b), op 2 key a's function on layer b set to f
 * (c: BKF_*, -1 none / its own), op 3 the PRESET a detents; kind 2: op 1 effect a pressed (b 1) or let go (b 0), on the tab shown; op 2 the same, a 0..31
 * (16.. EFFECTS 2's), whatever is shown; kind 3:
 * op 1 REC on / off, op 2 the pattern's kind a detents; kind 5: op 1 knob a (0 ON, 1 B, 2 BAR OF A, 3 BAR OF B) b detents;
 * kind 6: op 1 part a (0 BUILD, 1 AFTER, 2 SOUND) knob b c detents, op 2 the drop (SEL + ENV); kind 7: op 1 step a
 * the next written, op 2 the step written: a slice a (0..), -1 a REST, -2 the loop, op 3 its ROLL a detents; kind 8
 * (no view): op 1 copy, op 2 paste (onto another place only) the sound a: 0 the kick, 1..3 SN HH CP, 4 SONG's drop
 * (the firmware's SEL + ARP as two buttons); 1 done */
LB_API int lb_view_edit(int kind, int op, int a, int b, int c);
/* (ABI 26, 8 Dec 2026, FLEXOR: "un mode où je peux cliquer et avoir le design de la VSTX, mais toujours avec toutes les
 * fonctions de la machine ... éditer mes kicks comme sur la VSTX, mais sans avoir les menus de la FM1") mode X: any
 * setting by its address, read and turned through the firmware's own code, the page shown left exactly as it was.
 * (ABI 32, 25 Dec 2026, the firmware's new menus: the numbers are its Studio's, ui/studio.c, the old ones still read)
 * kind 1 the KICK: part a, 0..51 as ever (kick.c kp_by_number), 64 + KD_* its pages of today (64 SOUND .. 93 FX2), 96 + MR_* a
 * setting of MORE; c the page of FX1 / FX2's effect. 2 drum b (1..3 SN HH CP): 11 SOUND, 12 SHAPE, 13 BREAK (SN, HH), 2 ROOM, 4.. its LAB, 0, 1, 3 those
 * of before. 3 page a (PG_*) with b its number, whatever tab it is under now (EDX_DOOR: MIX 0 LEVELS 2 MASTER 3 DUCK 5 BRK MIX 6
 * CROSS; TRACK 2 AFTER 4 BUILD 6 SOUND, 8 CHAIN; GLOBAL 0 SYNC 1 BREAK 2 SETUP 3 SCREEN; CHAOS 1 HOW MUCH 2 WHERE 3 FILL; GEN 0
 * GENERATOR; FX 0..3 the slots, 6 SPACE; OVL 0 EFFECTS 1 KEYS) and c (ARP's key, an FX slot's page). 4: seven settings no FM-1 page
 * turns, a 0 RATIO ATTACK RELEASE DUCK ATT, a 1 DRUMS SWING KICK SWITCH */
typedef struct { uint8_t kind, a, b, c; } lb_xaddr_t;
typedef struct { char name[16]; char val[20]; float norm; } lb_xknob_t;   /* norm 0..1, or -1: no gauge */
/* n addresses' four knobs each (out: 4 x n); the addresses not reachable read ""; kind | 0x80 an effect's slot (the FX
 * chain's, a kick's FX1 / FX2): knob 0 EFFECT its name, 1 ON / OFF */
LB_API int lb_x_read(const lb_xaddr_t *ad, int n, lb_xknob_t *out);
/* knob k (0..3; on an effect's page 4 the effect, 5 on / off; 6 the sound's memory: KICK 1-20, a drum's) turned `detents`, a detent at a time; the value's text
 * after */
LB_API int lb_x_turn(lb_xaddr_t ad, int knob, int detents, lb_xknob_t *after);
/* knob k moved `steps` values (each a change of its text, whatever detents it takes: as lb_set); the values moved */
LB_API int lb_x_step(lb_xaddr_t ad, int knob, int steps, lb_xknob_t *after);
/* every value knob k can take, as lb_options (the core put back) */
LB_API int lb_x_options(lb_xaddr_t ad, int knob, lb_opts_t *o);
/* the parts there are: what 0 the kick (its seven tabs' pages, then MORE's settings with no page of their own), 1..3 SN HH CP (SOUND,
 * SHAPE, ROOM, their LAB); their section, name, address and knobs' names */
typedef struct { char sect[12]; char part[16]; lb_xaddr_t ad; char kname[4][16]; } lb_xpart_t;
LB_API int lb_x_parts(int what, lb_xpart_t *out, int max);
/* (ABI 34, 28 Dec 2026) a second core, never heard, made the same as the one that plays (core/lbtwin.c): lb_twin_take copies this
 * core's state into b (lb_twin_size bytes; 0: this library can't), lb_twin_put makes another copy of the same library that state.
 * LB_TWIN_STATE every variable; LB_TWIN_SOUND the break playing, LB_TWIN_IMAGE the flash image, each when its lb_twin_serial moves */
enum { LB_TWIN_STATE, LB_TWIN_SOUND, LB_TWIN_IMAGE };
LB_API uint32_t lb_twin_size(int what);
LB_API uint32_t lb_twin_serial(int what);
LB_API void lb_twin_take(int what, uint8_t *b);
LB_API int lb_twin_put(int what, const uint8_t *b);
LB_API const void *lb_twin_scratch(void);      /* (a test: the silent core's own scratch, the same after each lb_twin_put) */
/* (ABI 34) everything a SAVE keeps as one block of lb_state_size bytes (core/lbstate.c). In the silent core, just made the same as the
 * one that plays: lb_state_get its state, as it is (raw) and with KICK 1, the first break, pattern 1 in hand (plain, what states are compared
 * by; either 0); lb_state_diff the kinds of settings two plain ones differ by; lb_state_step the state there is now with a step (from .. to)
 * done to it, the rest left; lb_state_whole another state in its place, the pattern kept (keep 1). Their result, `out`, goes into the
 * core that plays by lb_state_put(out, 1): 1 done, the music going on; 0 it stands elsewhere since: made again; 2 whatever. (0: the
 * silent core.) */
enum { LB_ST_0, LB_ST_KICK, LB_ST_BREAK, LB_ST_DRUMS, LB_ST_FX, LB_ST_PATTERN, LB_ST_BRKSEQ, LB_ST_KEYS, LB_ST_MIX, LB_ST_DROP, LB_ST_TEMPO,
       LB_ST_SETUP, LB_ST_KICKSEL, LB_ST_BRKSEL, LB_ST_N };
LB_API uint32_t lb_state_size(void);
LB_API void lb_state_get(uint8_t *raw, uint8_t *plain);
LB_API void lb_state_at(const uint8_t *b, int32_t *kick, int32_t *brk, int32_t *pat);
LB_API uint32_t lb_state_diff(const uint8_t *a, const uint8_t *b);
LB_API void lb_state_step(uint8_t *out, const uint8_t *now_raw, const uint8_t *now_plain, const uint8_t *from_raw, const uint8_t *from_plain,
                          const uint8_t *to_raw, const uint8_t *to_plain);
LB_API void lb_state_whole(uint8_t *out, const uint8_t *now_raw, const uint8_t *to_raw, int keep);
LB_API int lb_state_put(const uint8_t *b, int how);
/* (ABI 34) how a break's slices are told kick, snare or hat (CHAOS, BRK MIX, BRK SEQ's PICK, SPLIT): 1 as the FM-1 does, 0 as the public plugin did
 * until 0.9.138 (a project of then sounds as it did). Before lb_init; an own edition is always 1 */
LB_API void lb_roles(int as_fm1);
LB_API int lb_roles_now(void);
#ifdef __cplusplus
}
#endif
