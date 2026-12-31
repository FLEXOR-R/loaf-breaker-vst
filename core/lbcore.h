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
#define LB_ABI 40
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
LB_API int lb_get(int what);                     /* 0 break, 1 breaks, 2 per-break bytes saved, 3 length, 4 rate, 5 .. 10: lbcore.c */                      /* how many breaks there are */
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
enum { LB_PICK_KICK, LB_PICK_PATTERN, LB_PICK_TRACK, LB_PICK_PIECE };
/* (28 Dec 2026) the rest of a save in pieces, LB_PICK_PIECE's `from` (and a bit each in lb_diff_t's rest): SETTINGS the tempo, which kick and pattern play,
 * the lights, MIDI and what is no other's; BREAK which one plays, its keys, splits, CHAOS and SHRED; KEYS the black keys, their settings, KICK KEYS, MY KEYS */
enum { LB_PIECE_SETTINGS, LB_PIECE_MIX, LB_PIECE_DRUMS, LB_PIECE_BREAK, LB_PIECE_BRKSEQ, LB_PIECE_CHAINS, LB_PIECE_DROPS, LB_PIECE_KEYS, LB_PIECES };
typedef struct { uint8_t kind, from, to, rsv; } lb_pick_t;
typedef struct {
    char kick[20][20];                   /* each kick memory's PRESET name */
    int kick_live;                       /* the kick playing (0..19) */
    uint8_t pat[64];                     /* 0 never saved, 1 empty, 2 notes on it */
    uint8_t trk[8];                      /* each track's items */
} lb_list_t;
LB_API int lb_fm1_list(const uint8_t *img, uint32_t n, lb_list_t *o);   /* img 0: the VST's; 0 done */
/* READ (29 Dec 2026): what the firmware that made this backup keeps of a pattern's own: 1 its KICK and its BREAK, 2 its BRK SEQ */
LB_API int lb_fm1_owns(const uint8_t *img, uint32_t n);
LB_API uint32_t lb_fm1_put(const uint8_t *fm1, uint32_t n, const lb_pick_t *p, int np, uint8_t *out, uint32_t cap,
                           char *report, uint32_t rcap);   /* VST -> the FM-1's backup: the new image's length */
LB_API int lb_fm1_take(const uint8_t *fm1, uint32_t n, const lb_pick_t *p, int np, char *report, uint32_t rcap);
                                         /* the FM-1's backup -> the VST's store (then a fresh core): the picks taken */
/* (ABI 36, 28 Dec 2026) two backups of an FM-1 piece by piece: what is not the same (lbitem.c): a bit a kick, a bit a pattern, a bit a piece of
 * the rest (LB_PIECE_*); 0 done, 1 not a backup, 2 damaged */
typedef struct { uint32_t kick, pat[2], rest; } lb_diff_t;
LB_API int lb_fm1_diff(const uint8_t *a, uint32_t na, const uint8_t *b, uint32_t nb, lb_diff_t *o);
/* (28 Dec 2026) the FM-1's backup a with the pieces of `mask` as its backup b has them: the new image's length, 0 failed */
LB_API uint32_t lb_fm1_mix(const uint8_t *a, uint32_t na, const uint8_t *b, uint32_t nb, uint32_t mask, uint8_t *out, uint32_t cap);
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
    int at, next, nplace;                /* (ABI 38) its place among those lb_bseq_names says (chains: the one playing); the one that comes in at the bar's
                                          * end, -1 none; how many there are */
    int hits[5], rate[4], nrate, link;   /* (ABI 38) each row's steps that are on; K S H L's RATE (ratename); LINK: 1 PATTERN, 0 FREE */
    char ratename[8][10];
} lb_bseq_t;
LB_API void lb_bseq(lb_bseq_t *o);
/* (ABI 38) READ: what BRK SEQ goes through, 16 bytes each, in PRESETS' order: THE BREAK, the ready ones, those of four bars, BP1-BP16, the chains B1-B8; how many */
LB_API int lb_bseq_names(char *out, int max);
/* an edit through BRK SEQ's own code: op 1 lane a's step b on / off (FX: the effect picked put or taken), 2 the pattern
 * a detents on (as its PRESETS), 3 the FX row's effect a, 4 lane a's LENGTH b detents, 5 BRK SEQ on / off (the BSQ key's
 * switch); (ABI 38) 6 row a / 4's (5: MIX) knob a % 4, b detents, as its page turns it, 7 to the place a (lb_bseq_names), 8 COPY
 * the BP in hand (a ready one: into the first empty BP), 9 PASTE, 10 empty (a ready one as it comes); 1 done */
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
 * turns, a 0 RATIO ATTACK RELEASE DUCK ATT, a 1 DRUMS SWING KICK SWITCH, and the breaks' PITCH (28 Dec 2026: OCT- and OCT+) */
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

/* ------------------------------------------------------------------------------------------------------------------------------------
 * (ABI 37, 28 Dec 2026, FLEXOR: "une VST pro et pensée intelligemment ... juste la VST principale") what the one window asks and neither
 * window of before did. READ: nothing heard nor saved changes, the page in hand left as it is (the silent core's). HAND: through the firmware's
 * own turn, key or list, in the core that plays, while the music goes on; nothing is written by a second way. An address, a memory or a pattern
 * that isn't there: 0 (or as said), nothing touched. core/lbwin.c: a setting; core/lbpiece.c: a sound, a pattern, a chain, the breaks. */

/* ---- a setting (lbwin.c) ---- */
/* An address's EQ band: on the KICK's PRE EQ, MID EQ, MID TYPE and KICK EQ (kind 1, a their page) c is 0 the BAND in hand, or 1 + a band: its DB,
 * FREQ, Q read, listed, turned there, the BAND in hand left as it was; a band of MID TYPE is one knob, 0, its TYPE. In every lb_x_* call. A
 * knob that only says which one the address is (such a band's BAND, SETTING of MORE's by their number, KEY of a black key's page) reads, and
 * stays. More than c's bands: the address isn't there. */
/* READ: what the FM-1 says of n addresses: the page's sentence, and why a knob isn't heard now or can't turn ("" it is heard) */
typedef struct {
    char part[48];
    char why[4][48];
    uint8_t st[4];                       /* 0 it turns and is heard, 1 it turns and isn't heard now, 2 it can't turn, 3 no such knob */
} lb_xsay_t;
LB_API int lb_x_say(const lb_xaddr_t *ad, int n, lb_xsay_t *out);
/* READ: the sentence of the VALUE knob k has in place (a SUB's, a TAIL's MODE ...), 4: of the effect in the address's slot; its length; 0 none */
LB_API int lb_x_vsay(lb_xaddr_t ad, int knob, char *out, int cap);
/* READ: every value knob k can take, in order, and where its gauge is on each (-1: it has none); as lb_x_options, whole from any place
 * (o.more: longer than LB_OPT_MAX, from the value in place on, the BPM). Two values in a row may have one gauge place, an OFF be in the middle */
typedef struct { lb_opts_t o; float at[LB_OPT_MAX]; } lb_xlist_t;
LB_API int lb_x_list(lb_xaddr_t ad, int knob, lb_xlist_t *l);
/* HAND: knob k turned until its gauge is as near `to` (0..1) as it goes, `most` detents at the most; the value after. 1 it is there, 0 not yet
 * (asked again it goes on), -1 it has no gauge. The same settings as so many detents of lb_x_turn, one now and then (the FM-1's own rests, X FREQ's
 * on its 40 HZ, a band's Q on SHELF, are for a hand on a knob: put, pick, step and the lists go on without them, lb_x_turn keeps them) */
LB_API int lb_x_put(lb_xaddr_t ad, int knob, float to, int most, lb_xknob_t *after);
/* HAND: knob k turned until its text is `val` (one of its list's), by the shorter way; 1 it is there, 0 no such value (left where it was) */
LB_API int lb_x_pick(lb_xaddr_t ad, int knob, const char *val, lb_xknob_t *after);
/* READ: the effects an address's slot goes through (an FX slot, a kick's FX1 / FX2, SPACE), in the order knob 4 turns them, the one in use at cur;
 * knob 4 of lb_x_turn / step / pick is the effect, 5 its ON, SPACE's as well since 28 Dec 2026 */
LB_API int lb_x_fx_list(lb_xaddr_t ad, char (*names)[16], int max, int *cur);
/* READ: an EQ of the kick playing as the sound goes through it: what 0 PRE EQ, 1 MID EQ, 2 KICK EQ; n points even in octaves from 20 Hz to
 * 20 kHz, in dB, from the engine's own filters (KICK EQ: its LEVEL with it; a CLIP and a PHASE of the MID EQ as loud as their bell); 1 it does
 * something, 0 flat or off */
LB_API int lb_x_curve(int what, float *db, int n);
/* READ: the nine curves of DISTO's table in hand, one after the other, n points each, x from -1 to 1 at DISTO's drive as lb_wt's; how many */
LB_API int lb_wt_shapes(float *y, int n);
/* READ: the break as it will be heard, a 16th a step, and who decided each: 0 the break as it is, 1 the pattern's steps, 2 BRK SEQ, 3 SPLIT (its
 * other break), 4 CHAOS, 5 a FILL (the last of them that had its say). What a hand holds (a white key, a roll, RANDOM), the GENERATOR's dice
 * (one loop in four while its FILL is up) and, until it has begun, a FILL that takes its bar from the first 16th aren't in it. The steps behind
 * the one playing are as they have just been. 1; 0 no break in */
typedef struct {
    int n, head;                         /* its steps (32); the one playing, -1 stopped */
    struct { int8_t slice, pitch; uint8_t rev, reps, roll, cut, stop, who, b; } s[32];   /* slice -1: silence, -2: no hit there, what plays rings
                                          * on; pitch in semitones; reps 1..; roll lb_view 7's; stop: a tape stop from there; b: SPLIT's other break */
} lb_look_t;
LB_API int lb_look(lb_look_t *o);
/* HAND: what lb_look says written into the steps of the pattern playing (BRK SEQ, CHAOS and SPLIT as they were: the window puts out BRK SEQ and CHAOS, and
 * says so. SPLIT is the break's, not the pattern's: left on, its steps come back too; put out, those with b play the pattern's break). How many steps
 * a pattern can't say as they are (a silence, a cut, a tape stop, a roll that climbs or falls), -1 nothing done: the pattern says it all already */
LB_API int lb_look_keep(void);
/* READ: the drop as it will be if it is asked now */
/* (ABI 40) A drop's ten lists: the roll, the sweep, the gap, the pattern, the kick, the break, the effect, what is heard in the gap, how it lands; then which of the
 * eight drops comes. One lit: always that one; several: one of them each time */
enum { LB_DR_ROLL, LB_DR_SWEEP, LB_DR_GAP, LB_DR_PATTERN, LB_DR_KICK, LB_DR_BREAK, LB_DR_EFFECT, LB_DR_IN_GAP, LB_DR_ENTRY, LB_DR_DROPS, LB_DR_N };
typedef struct {
    char name[12];
    int n, none, chance, order;          /* its boxes; 1: the first means nothing (SAME, NONE, ALL, NOTHING) and comes back as the last one goes; 1: by chance */
    int only;                            /* BREAK: the place it is on, when that break is in none of the boxes (0 not so) */
    uint32_t lit, there;                 /* a bit a box: it may come; it is there (a pattern somebody wrote) */
    uint8_t place[32];                   /* its place on its card: PATTERN 2 + 0..63, BREAK 2 + its number, KICK 1..20, DROPS 0..7 */
    char box[32][16];
} lb_dlist_t;
typedef struct {
    int sel, to, empty;                  /* the drop in hand (0..7), the pattern it lands on (0..63), 1: nobody wrote anything there */
    int bars, state; float prog;         /* its build in bars; 0 nothing, 1 asked, 2 building; how far (0..1) */
    int chance;                          /* (ABI 39) 1: its pattern is drawn as the drop is asked for (several may come): to says nothing until then */
    /* (ABI 40, the firmware's VERSION 45) what may come, list by list (LB_DR_*): how many are lit; 0 always that one, 1 by chance and not known yet, 2 by chance
     * and drawn (the build going on, or AGAIN); which (its place on its card) and its words, unless it isn't known; 0 RANDOM, 1 IN TURN, 2 AGAIN */
    uint8_t on[10], know[10], place[10], order[10];
    char word[10][16];
    uint32_t turns;                      /* the drops that come by chance, a bit each (0: always the one in hand) */
    int list;                            /* the list in hand (ROTATION's K1, the machine's own), and it */
    lb_dlist_t of;
} lb_drop_t;
LB_API void lb_drop(lb_drop_t *o);
LB_API int lb_drop_list(int l, lb_dlist_t *o);   /* READ: of the drop in hand; 1 done */
/* HAND: the place v of a list put in, taken out, alone; ANY: whatever it may be, as RANDOM on a new FM-1; ORDER v 0..2 (the drops' own, the nine others' together).
 * TAKE: the drop v in hand, whatever comes by chance staying so (DROPS alone; ONLY v: in hand and always that one).
 * 1 done; 0 refused: an empty pattern, the last one of a list that can't be empty, a 30th break (29 at most, the eight drops together) */
enum { LB_DR_OUT, LB_DR_IN, LB_DR_ONLY, LB_DR_ANY, LB_DR_ORDER, LB_DR_TAKE };
LB_API int lb_drop_do(int l, int op, int v);
/* A black key's function f (BKF_*, lb_view 1's fname order) by itself, whatever key it is on, or none. HAND: pressed (down 1) and let go (0), as its key
 * would (held or latched, its own settings), at the next millisecond; two down at once, ARP and NTE beside them; 1 done. 0: it isn't in this
 * edition; the FM-1 hears it only where a key has it, and none does (DST, DRV, SUB, HRM to CLK, MEQ, MOD, RSB, the drums' switches latched, ARP
 * and NTE, which are a key's own: the one touched last). READ: the functions heard now, a byte each; how many bytes */
LB_API int lb_fn(int f, int down);
LB_API int lb_fn_on(uint8_t *on, int max);

/* ---- a sound, a pattern, a chain, the breaks (lbpiece.c) ---- */
/* A pattern whole as a block (its steps, notes, step settings, bars, its own KICK, BREAK and BRK SEQ, the names of its break and its BRK SEQ): a
 * file, a tile dragged, a version to compare. READ: pattern p (0..63) of an FM-1's backup, or of this core as it is in hand (img 0); 1 done */
LB_API uint32_t lb_pat_size(void);
LB_API int lb_pat_read(const uint8_t *img, uint32_t n, int p, uint8_t *blob);
typedef struct {
    int bars;                            /* 1, 2 or 4 */
    int hits[5];                         /* KICK SN HH CP: their notes; the break's steps that are written (0: it plays as it is) */
    int kick, brk, bseq;                 /* its own: 0 none; 1 + the kick 0..19; 1 + the break (this core's number for its name, 0 too when
                                          * it isn't here: brkname says it still); 1 + BRK SEQ's, 255 THE BREAK */
    char brkname[16], bseqname[16];
    uint8_t pic[40];                     /* its picture, as lb_patterns' */
} lb_patinfo_t;
LB_API int lb_pat_info(const uint8_t *blob, lb_patinfo_t *o);          /* READ; 0 not one */
/* HAND: the block in pattern p's place, whatever plays (p playing: heard from its next step, as a PASTE); blob 0: the pattern cleared */
LB_API int lb_pat_put(int p, const uint8_t *blob);
LB_API uint32_t lb_fm1_put_pats(const uint8_t *fm1, uint32_t n, const uint8_t *blobs, const uint8_t *to, int np, uint8_t *out, uint32_t cap);
/* READ: the same sound or pattern, wherever it was read: one number for a pattern's, a kick's or a drum's block, whatever a break is numbered and however loud
 * its kick was heard; 0 not a block. (Two blocks of one core are the same to the byte when what they hold is) */
LB_API uint32_t lb_piece_crc(const uint8_t *blob);
/* READ: the block played once from its first step with this core's sounds and mix, stereo 44.1 kHz; the frames written (its length, or `frames`) */
LB_API uint32_t lb_pat_render(const uint8_t *blob, float *lr, uint32_t frames);
/* READ: the 64 patterns' own KICK, BREAK, BRK SEQ as in lb_patinfo_t (64 x 3); HAND: pattern p's own what (0, 1, 2) put to v */
LB_API void lb_pat_owns(uint8_t *out);
LB_API int lb_pat_own(int p, int what, int v);
/* READ: the eight chains of patterns and the one playing */
typedef struct {
    uint8_t it[8][8];                    /* each place: 0 nothing, 1 + the pattern */
    uint8_t then[8];                     /* after its last place (thenname) */
    char thenname[12][12]; int nthen;
    int run, pos, round, ask;            /* the one playing (-1 none), its place (-1: the one playing was taken out, its first is next), the times it has
                                          * gone round; the one asked (-1 none) */
} lb_chains_t;
LB_API void lb_chains(lb_chains_t *o);
/* HAND: op 0 place b of chain a: pattern c (0..63), or taken out (-1: those after it move up), 1 pattern c put in before place b, 2 chain a's THEN
 * is c, 3 chain a played (from the loop's end; stopped: at PLAY; a song playing leaves for it), 4 no chain any more (the pattern playing goes on), 5 chain a
 * cleared; 1 done, 0 refused: no such place, 1 with eight in it, 3 with neither 4 nor 8 in it (the FM-1's rule) */
LB_API int lb_chain_do(int op, int a, int b, int c);
/* READ: HOME › KICKS: the white keys as kick rhythms */
typedef struct {
    int mode, nmode; char modename[6][12];   /* OFF, REPLACE ..: in the FM-1's order */
    int bank;                            /* 0 the FM-1's own rhythms, 1..4 the player's */
    uint16_t m[15], tri;                 /* keys 1-15: a bit a 16th of the bar; a bit a key: its 8th triplets instead */
    char name[16][20];
    int held, latched, lat;              /* the key heard (-1 none), the one kept (-1), LATCH on */
    int chn, chain[4];                   /* CHAIN: how many keys, which */
    char k16[3][2][16];                  /* the 16th's TIMING, REPEAT, PITCH: name and value */
} lb_kkeys_t;
LB_API void lb_kkeys(lb_kkeys_t *o);
/* HAND: op 0 key a's step b on / off, 1 key a's rhythm whole (b its bits), 2 key a's triplets b, 3 the bank is a, 4 the mode is a, 5 key a as the
 * FM-1's own, 6 LATCH a, 7 the 16th's setting a turned b; 1 done, 0 refused (bank 0's rhythms are fixed; a key on triplets has no steps: op 2 with 0 first) */
LB_API int lb_kkeys_do(int op, int a, int b);
/* a drum's sound whole as a block (v 0 SN, 1 HH, 2 CP). READ: its memory k (0..), -1 the one playing; heard alone (as an instrument's LEVEL and
 * the mix have it); the name the FM-1 gives it. HAND: put there (a SN's in a SN's place alone) */
LB_API uint32_t lb_drum_size(void);
LB_API int lb_drum_read(int v, int k, uint8_t *blob);
LB_API int lb_drum_put(int v, int k, const uint8_t *blob);
LB_API int lb_drum_name(const uint8_t *blob, char *out, int cap);
LB_API uint32_t lb_drum_render(int v, const uint8_t *blob, float *lr, uint32_t frames);
/* a kick's block (lb_kick_read's). READ: its picture, as lb_pic's 0 of the kick in hand; the name the FM-1 gives it. HAND: put in memory k at once
 * (-1: the kick in hand), the music going on */
LB_API int lb_kick_pic_of(const uint8_t *blob, int n, int ms, float *out);
LB_API int lb_kick_name(const uint8_t *blob, char *out, int cap);
LB_API int lb_kick_put(int k, const uint8_t *blob);
/* READ: a kick made of two: everything `from`'s but the parts kept, `keep`'s (LB_KP_*, or-ed) */
enum { LB_KP_HIT = 1, LB_KP_PUNCH = 2, LB_KP_SUB = 4, LB_KP_TAIL = 8, LB_KP_DIRT = 16, LB_KP_EQ = 32, LB_KP_LEVEL = 64 };
LB_API int lb_kick_mix(const uint8_t *from, const uint8_t *keep, uint32_t parts, uint8_t *out);
/* HAND: another bank of breaks (the one there is and the project's own after its last: the numbers of before keep theirs) with the music going
 * on; p stays alive until another is given or the core is gone. Whole, 4-byte aligned, the breaks of before first and under their names; its sum isn't worked out
 * (34 MB): what isn't one is refused, 0, the old one stays. The core that plays first, then the silent one; the old one can go once both have the new and a
 * hand-over (lb_twin_put) taken after it */
LB_API int lb_bank_swap(const uint8_t *p, uint32_t n);

/* ---- what is played, hit by hit (lbheard.c): the MIDI clip dragged out. A core of the asker's own, never the one that plays ---- */
/* everything the voices are given from now on, the sequencer's and the hand's, each with its frame since then (0 ends it). A slice that nothing follows runs on
 * into the next ones: each as it begins (LB_HIT_RUN); the break silent from there: LB_HIT_REST */
enum { LB_HIT_STEP, LB_HIT_KICK, LB_HIT_SNARE, LB_HIT_HAT, LB_HIT_CLAP, LB_HIT_OPEN, LB_HIT_SLICE, LB_HIT_RUN, LB_HIT_REST };
typedef struct {
    uint32_t at;
    uint8_t what;
    int8_t n;                            /* a 16th begun (STEP): its place in four bars, 0..63; a slice: which, 0.. */
    int8_t semi;                         /* the kick's NOTE as it fell, semitones */
    uint8_t rev;                         /* the slice backwards */
} lb_hit_t;
LB_API void lb_heard(int on);
LB_API int lb_heard_out(lb_hit_t *o, int max);   /* the next ones, in the order of the blocks (128 kept); how many */
/* READ: the pattern in hand once round, its longest lane's or the break's loop, in 16ths of the tempo; the tempo itself, as the engine has it */
LB_API int lb_loop16(float *bpm);
LB_API void lb_heard_play(int on);       /* PLAY from the first step, or stop: no clock followed, whatever page it is on */

/* ---- a real FM-1 beside it (lbfm1.c) ---- */
/* HAND: the detents lb_x_turn, step, put and pick have really turned since it was last asked, in their order, as runs of one knob one way: what an FM-1
 * whose kick is the same has to be turned by to stay the same. Up to `max` runs, 0 none; more: *lost 1, some were not written down (256 wait at most) */
typedef struct { lb_xaddr_t ad; int8_t knob; uint8_t kick; int16_t n; } lb_xrun_t;   /* kick: 1 + the one in hand; an EQ's c: 1 + its band */
LB_API int lb_x_runs(lb_xrun_t *out, int max, int *lost);
/* READ, on the audio thread between two lb_audio_ex: a 16th begun in the engine's last block: its number since PLAY, and how many frames ago it was (< 0: still
 * to come, in the frames handed out next); 0 none in that block (at most one a block, a block 256 frames) */
LB_API int lb_step_at(uint32_t *step, int *ago);
/* a test: this core as the FM-1 at the other end of the cable: a SysEx to it (F0 and F7 off), what it sends back, whole messages one after another; their length */
LB_API uint32_t lb_fm1_says(const uint8_t *in, uint32_t n, uint8_t *out, uint32_t cap);
/* HAND: the FM-1's RESET (GLO's last tab), here: 0 THIS KICK, 1 ALL KICKS, 2 THE DRUMS, 3 FX AND MIX, 4 KEYS AND KNOBS, 6 EVERYTHING; 1 done. 5, WIPE MEMORY, is
 * for another firmware's install: 0, as whatever this library hasn't */
LB_API int lb_reset(int what);
#ifdef __cplusplus
}
#endif
