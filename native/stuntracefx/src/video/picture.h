/*
 * picture.h: what the screen shows that is not a screen's own state, set by
 * the game's code and read by video_draw once per picture.
 */
#ifndef STUNTRACEFX_PICTURE_H
#define STUNTRACEFX_PICTURE_H

#include <stdint.h>

#include "nshvc/nshvc.h"

/* What the race screen shows beyond the layers: per half and per line. */
typedef struct {
    uint8_t on;                         /* a race screen is up */
    uint8_t split;                      /* two halves, one above the other */
    uint8_t course_screen;              /* the course screen before a race */
    uint16_t gradient_start[2];         /* colour numbers into the gradient block */
    int32_t backdrop_x[2], backdrop_y[2]; /* BG2's scroll for each half */
    int32_t wide_x, wide_y;             /* the full window's hills: their scroll on the wide map */
    uint8_t panel[2];                   /* the finished player's panel shows in the half */
    uint16_t colours_kept[2][3];        /* colours $E1-$E3 in each half */
    uint16_t colour_0[2];               /* colour 0 in each half */
    uint16_t fixed[2];                  /* the fixed colour in each half, in BGR */
} RacePicture;

typedef struct {
    uint8_t blank, brightness;
    nshvc_draw_list scene;              /* the race's 3D */
    uint16_t fixed_bgr15;               /* the fixed colour */
    uint16_t palette[256];
    uint16_t palette_saved[256];
    uint8_t fills_window;               /* a menu screen over the whole window, the original's picture at the origin */
    RacePicture race;
} Picture;

/* tables of per-line changes the menu screens turn on and off, by channel */
enum { LINES_TM_C = 0x10, LINES_TM_B = 0x20, LINES_WINDOW = 0x40, LINES_TM_A = 0x80 };

extern Picture pic;

void video_init(void);
void video_draw(void);

#endif
