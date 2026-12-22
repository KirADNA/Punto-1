/* SPDX-License-Identifier: GPL-3.0-only
 * PUNTO-1: the free-length loop's state (punto.c), needed early by seq.c. */
#ifndef PUNTO_H
#define PUNTO_H
enum { PT_EMPTY, PT_ARMED, PT_REC, PT_CLOSING, PT_PLAY, PT_DUB };
enum { PTQ_NONE, PTQ_REC, PTQ_PLAY, PTQ_CLEAR };
#define PT_DIV 1u                        /* a step of the loop is an eighth */
static struct {
    volatile uint8_t state, req;         /* req: PTQ_*, from the UI; the audio ISR takes it */
    uint32_t last;                       /* the take's place at the last block (clock units) */
    uint32_t click;                      /* samples to the next click while armed */
} punto;
/* the tempo is heard while waiting for the first take and during it, whatever Melodee's click preference */
static int punto_click(void) { return punto.state >= PT_ARMED && punto.state <= PT_CLOSING; }
#endif
