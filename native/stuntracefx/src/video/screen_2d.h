/*
 * screen_2d.h: the non-race screens drawn as the game's own 2D (Jeff,
 * 2026-12-16: the 2D rewrite). Each picture is one draw list: the screen's
 * pictures (its art and maps made into RGBA pictures when they change), its
 * pieces, its 3D picture, laid back to front in rectangles, a run of rows
 * that show alike one rectangle, cut where the screen's windows cut it;
 * fades and the fixed colour's light as colour (shaders/screen_2d.shade).
 * No tile layers, sprites, windows, colour maths or per-line tables reach
 * the engine.
 */
#ifndef STUNTRACEFX_SCREEN_2D_H
#define STUNTRACEFX_SCREEN_2D_H

#include <stdint.h>

#include "nshvc/nshvc.h"
#include "video/picture.h"
#include "video/video.h"

/* what changes down a screen, by the original's line (rows 0-223 of its picture): the field numbers are
   nshvc_line_field's below 128, by which the screens' tables have always named them */
enum { LINE_FIELDS = 128, LINE_ROWS = 224 };
typedef struct {
    uint8_t sent[LINE_FIELDS];
    int32_t v[LINE_FIELDS][LINE_ROWS];
} LineValues;

typedef struct {
    const ScreenShape *sh;
    const Picture *p;                   /* the screen's layers, pieces, colours, windows (in screen columns) */
    const LineValues *lines;            /* what changes down it, or NULL */
    nshvc_windows top_windows;          /* the windows and colour maths of the rows above the picture */
    nshvc_blend top_blend;
    uint8_t keep[5];                    /* BG1-3, -, pieces: kept to the original's 256 x 224 */
    int granite;                        /* BG1 is the course menu's granite page: the granite goes on past it */
    int brightness;                     /* 0-15 */
} Screen2D;

nshvc_draw_list screen_2d_draw(const Screen2D *s);

#endif
