/* SPDX-License-Identifier: GPL-3.0-only
 * PUNTO-1: the loop's state (punto.c), needed early by seq.c. */
#ifndef PUNTO_H
#define PUNTO_H
enum { PT_EMPTY, PT_COUNT, PT_REC, PT_PLAY, PT_DUB };
enum { PTQ_NONE, PTQ_REC, PTQ_PLAY, PTQ_CLEAR };
#define PT_COUNT_BEATS 4u
static struct {
    volatile uint8_t state, req;         /* req: PTQ_*, from the UI; the audio ISR takes it */
    volatile uint8_t len, div;           /* the length asked for: len beats of 1/4, 1/8 or 1/16 (div 0..2, DIV_DEN) */
    uint32_t last;                       /* the take's place at the last block (clock units) */
} punto = {.len = 8, .div = 1};
/* the tempo is heard during the first take, whatever Melodee's click preference (the count-in always clicks) */
static int punto_click(void) { return punto.state == PT_COUNT || punto.state == PT_REC; }
#endif
