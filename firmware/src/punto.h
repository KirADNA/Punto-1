/* SPDX-License-Identifier: GPL-3.0-only
 * PUNTO-1: the loops' state (punto.c), needed early by seq.c. */
#ifndef PUNTO_H
#define PUNTO_THEMES 6u
#define PUNTO_TOYS 4u
#define PUNTO_H
#define NLOOP 3u                         /* loop k is track k */
#define KLEK NLOOP                       /* the drummer's track (punto_klek.c) */
enum { PT_EMPTY, PT_COUNT, PT_WAIT, PT_REC, PT_PLAY, PT_DUB };   /* COUNT: from stopped; WAIT: for a place among the others */
enum { PTQ_NONE, PTQ_REC, PTQ_PLAY, PTQ_CLEAR, PTQ_CLEAR_ALL, PTQ_STOP };    /* STOP: no longer recording, if it was */
enum { PQ_OFF, PQ_16, PQ_8, PQ_16T, PQ_8T, PQ_N };                              /* QUANT: the grid the loops are heard on */
enum { PL_OFF, PL_ACTIVE, PL_ON };                                             /* the lights */
#define PT_COUNT_BEATS 4u
#define PT_TICK (MIDI_BEAT_UNITS / 4u)   /* a sixteenth, clock units: every loop's length is a whole number of them */
typedef struct {
    volatile uint8_t state;
    volatile uint8_t len, div;           /* the bar asked for: len beats of 1/4, 1/8 or 1/16 (div 0..2, DIV_DEN) */
    volatile uint8_t bars;               /* 1, 2, 4 or 8 of them; the player's for the leading loop, else punto_fit's */
    volatile uint8_t beats;              /* len as it is in force */
} ploop_t;
static struct {
    ploop_t loop[NLOOP];
    volatile uint8_t req;                /* PTQ_*, for the selected loop, from the UI; the audio ISR takes it */
    volatile uint8_t lead;               /* the loop recorded first, of those there are: its bars were chosen (punto_lead) */
    uint8_t starting, met;               /* the next advance is the zero of all; the waiting loop's zero came since the last block */
    volatile uint32_t wait;              /* sixteenths to it */
    uint32_t last;                       /* the take's place at the last block (clock units) */
    volatile uint32_t at, lcm;           /* sixteenths since the loops last started together, and from Punto to Punto */
    volatile uint8_t cut, klek;          /* bit a track: silent (Taglio, or not back from it yet); Klek plays */
    volatile uint8_t hand;               /* bit a track: silent because its player plays it by hand */
    uint32_t keys[NLOOP + 1u][4];        /* the keys down at the last block */
    volatile uint8_t storto, turn;       /* STORTO asked for, and in force from the bar's start: how far his groups have moved, 0: as they are */
    volatile uint8_t mantra, drift;      /* MANTRA is on; bit a loop: it is not as recorded now (punto_mantra.c) */
    uint8_t rounds;                      /* .. Punti since the loops were last as recorded */
    volatile uint8_t swing;              /* 0..100: every other sixteenth later, 100 by two fifths of one (punto_swing) */
    volatile uint8_t quant;              /* PQ_*: only what is heard, the recorded notes stay where they were played (punto_quant_on) */
    volatile uint8_t lights;             /* PL_* */
    uint8_t theme, toy;                  /* the screen's colours, SEQ's toy (punto_draw.c) */
    uint32_t swung;                      /* what punto_swing has left over */
    volatile uint8_t klekiness;          /* 0..100 */
    uint8_t struck;                      /* a drum was struck by hand (drums are never held) */
    volatile uint32_t arp_mask;          /* the Taglio's button in fm1_in.buttons, from the UI (0: none yet) */
    volatile uint32_t sel_mask;          /* .. and SEL: what the selected loop plays is a quarter tone higher */
    uint32_t frac;                       /* .. and clock units into this one */
} punto = {.klekiness = 50, .lights = PL_ACTIVE, .loop = {{0, 8, 1, 1, 8}, {0, 8, 1, 1, 8}, {0, 8, 1, 1, 8}}};
/* the song's blocks (punto_song.c) */
#define NBLOCK 8u
#define PB_NONE 0xFFu
#define PB_BLANK 14u                     /* a pattern of the loops' tracks no block ever uses */
typedef struct {
    ploop_t loop[NLOOP];
    uint8_t scale[NLOOP], lead, storto;
    volatile uint8_t klek;               /* the Klekiness it begins with; ALGORITHM moves only what is heard */
    volatile uint8_t punti, off;         /* how many Punti it lasts in SONG; SONG passes over it */
} pblock_t;
static struct {
    pblock_t b[NBLOCK];
    volatile uint8_t n, cur;             /* blocks there are; the one in punto now */
    volatile uint8_t next, on;           /* launched by hand, for the next Punto (PB_NONE); SONG: from block to block */
    volatile uint8_t round;              /* whole rounds, from Punto to Punto, this one has had */
} psong = {.n = 1, .next = PB_NONE, .b = {[0] = {.klek = 50, .punti = 1}}};
/* the loop being recorded, or about to be (NLOOP: none). One at a time, and it stays the selected one */
static uint32_t punto_busy(void)
{
    uint32_t k;
    for (k = 0; k < NLOOP; k++)
        if (punto.loop[k].state != PT_EMPTY && punto.loop[k].state != PT_PLAY) break;
    return k;
}
static int punto_sel(uint32_t k) { return k < NLOOP && song.sel == k && (fm1_in.buttons & punto.sel_mask) != 0; }
/* the tempo is heard up to the end of a loop's first take, whatever Melodee's click preference; Klek does it better */
static int punto_click(void)
{
    uint32_t k = punto_busy();
    return k < NLOOP && !punto.klek && punto.loop[k].state != PT_DUB;
}
#endif
