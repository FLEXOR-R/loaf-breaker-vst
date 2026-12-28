/* An FM-1 for the tests (28 Dec 2026): the machine's own code of a transfer, fm1-base's device/backup.c on its storage.c and ota.c, with LOAF
 * BREAKER's objects and places (firmware/app/app.h); its flash an array, its cable, its two buttons and its clock given by the test. One at a time. */
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct {
    int (*send)(const uint8_t *p, uint32_t n);   /* a SysEx to the computer, F0 .. F7; -1: its USB is gone */
    int (*get)(uint8_t *dst, uint32_t max);      /* the next one from it, its length; 0 none */
    int (*usb)(void);                            /* plugged in */
    uint32_t (*ms)(void);
    void (*idle)(void);                          /* a turn of a wait */
    int (*hand)(void);                           /* 0 nothing, 1 SEL, 2 HOME */
    int (*playing)(void);
    int (*stop)(void);                           /* the test is over */
} fp_world_t;
void fp_new(void);                               /* a new machine: its flash empty */
int fp_save(const uint8_t *img, uint32_t n);     /* a backup's objects saved in it, as its SAVE does (0 done) */
uint32_t fp_image(uint8_t *out, uint32_t cap);   /* what it has saved, as the backup it would send (its length) */
int fp_taking(void);                             /* a restore under way: its main loop, so its Studio, stands still */
int fp_run(const fp_world_t *w);                 /* powered on, its main loop: 1 it restarts (its USB leaves with it), 0 the test is over */
void fp_lose(int on);                            /* 1: the power goes as it is about to write the restore down: the flash as it was */
#ifdef __cplusplus
}
#endif
