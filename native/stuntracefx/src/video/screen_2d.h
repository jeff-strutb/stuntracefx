/*
 * screen_2d.h: the 2D kit the non-race screens draw themselves with (Jeff,
 * 2026-12-16: the 2D rewrite, "true native end to end"). A screen draws
 * from its own state, back to front, in the screen's pixels: colour
 * rectangles, its art's maps made into pictures, the pieces of its objects,
 * images (the 3D's). Order is draw order. Fades and darkening are colour
 * (shaders/screen_2d.shade). One draw list a picture.
 */
#ifndef STUNTRACEFX_SCREEN_2D_H
#define STUNTRACEFX_SCREEN_2D_H

#include <stdint.h>

#include "nshvc/nshvc.h"
#include "video/video.h"

/* a rectangle of the screen's pixels: x0, y0 in, x1, y1 out */
typedef struct { int x0, y0, x1, y1; } Box;

/* light: what is done to the colours drawn */
enum {
    LIGHT_NONE = 0,
    LIGHT_ADD = 1,                      /* `tint` added */
    LIGHT_TAKE = 3,                     /* `tint` taken away */
    LIGHT_HALF = 4,                     /* with ADD or TAKE: then halved */
    LIGHT_BLACK = 8                     /* black */
};
typedef struct { uint8_t how; uint16_t tint; } Light;

/* a piece of an object: w x h characters of the art from `art` (16 to a row
   of the art), in colours set `colours` (8 sets of 16 from colour 128),
   drawn at x, y of the original's picture; depth 0-3 says which of a
   screen's pictures it goes in front of; key names it for the pictures
   between updates */
typedef struct {
    int16_t x, y;
    uint8_t w, h;
    uint16_t art;
    uint8_t colours, depth, hflip, vflip;
    uint16_t key;
} Piece;

enum { PIECES_MAX = 128 };
typedef struct {
    Piece p[PIECES_MAX];
    uint32_t count;
    nshvc_tiles art;
} Pieces;

/* how a map's cells take their colours: 16 to a set, 4 to a set, 8-bit numbers */
enum { COLOURS_16, COLOURS_4, COLOURS_256 };

typedef struct MapPicture MapPicture;

/* a picture begins: the screen's shape, its fade (0 dark - 15), its colours */
void s2d_begin(const ScreenShape *sh, int fade, const uint16_t *colours);
nshvc_draw_list s2d_end(void);

/* the whole screen; the original's 256 x 224 picture on it; boxes cut */
Box s2d_whole(void);
Box s2d_original(void);
Box s2d_cut(Box a, Box b);
/* the original's rows v0 to v1 - 1 across the screen: row 0 reaches the
   screen's top, row 224 its bottom */
Box s2d_rows(int v0, int v1);
/* the original's columns c0 to c1 (both in): column 0 reaches the screen's
   left edge, 255 its right */
Box s2d_columns(Box rows, int c0, int c1);

void s2d_fill(Box b, uint16_t colour, Light l);

/* a map of art made into a picture (again where it changed); granite: the
   course menu's page, its rows from 28 on the granite's 4 x 4 */
MapPicture *s2d_map(nshvc_tiles art, nshvc_map map, int colours, int granite);
/* its cells behind (front 0) or in front (1) over b, the map's pixel (x, y)
   at the original's top left, wrapping round */
void s2d_map_draw(MapPicture *m, int front, Box b, int x, int y, Light l);
/* the same lit by another map (each pixel's colour with the other's added
   or taken away, halved or not; the tint where the other has none) */
void s2d_map_lit_draw(MapPicture *m, MapPicture *by, int front, Box b, int x, int y, int bx, int by_y, Light l);
/* the course menu's page: the page on the original's picture, the
   granite's strip (its last 32 rows) round it; lit by `by` when given */
void s2d_granite_draw(MapPicture *m, MapPicture *by, int front, Box b, int x, int y, int bx, int by_y, Light l);

/* a draw list as an image the size of the screen (slot 0-2), drawn 1:1 */
nshvc_image s2d_list_image(int slot, nshvc_draw_list d);
void s2d_image_draw(nshvc_image image, Box b, Light l);

/* the pieces of depth `depth` (-1 all) over b, last first; colours sets 4-7 take `l` */
void s2d_pieces(const Pieces *p, int depth, Box b, Light l);

/* a shape of row runs: rows y0..y1 of the screen, columns x0..x1 each */
enum { SHAPE_RUNS = 32 };
typedef struct {
    int n;
    Box run[SHAPE_RUNS];
} Shape;
void shape_add(Shape *s, Box b);
/* b's parts inside the shape and outside it, each called once */
void s2d_parts(Box b, const Shape *s, void (*draw)(Box part, int inside, void *ctx), void *ctx);

/* the course screen's wipe out (state $0A) as the screen's rectangles, stretched to its edges from the box it
   grew from (course_wipe.c); forget: the wipe is over */
int course_wipe_boxes(const int32_t left[224], const int32_t right[224], Box *out, int max);
void course_wipe_forget(void);
/* the course screen's and the results' page's pieces, from what their routines drew (screen_pieces.c) */
void course_pieces(Pieces *out);
void results_pieces(Pieces *out);
/* the race's bands (window 1's rows over the view) stretched over the screen */
int bands_boxes(const int32_t left[224], const int32_t right[224], Box *out, int max);

#endif
