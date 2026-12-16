/*
 * art.h: the game's art as its own images. The data files' art is decoded
 * into images of colour numbers as it is loaded; a piece of an object is a
 * rectangle of one, and a screen's picture is composed from one by the
 * data's layout. The draws use these images and nothing else: no art goes
 * to the engine as tiles.
 *
 * An image is 128 pixels wide, and the data's piece numbers are places in
 * it, sixteen to a row, 8 pixels each (ART_X, ART_Y): a 16 x 16 piece is
 * the rectangle at its number's place.
 */
#ifndef STUNTRACEFX_ART_H
#define STUNTRACEFX_ART_H

#include <stdint.h>

enum { ART_WIDTH = 128 };
#define ART_X(number) ((int)(((number) & 15u) * 8u))
#define ART_Y(number) ((int)(((number) >> 4) * 8u))
#define ART_NUMBER(x, y) ((unsigned)((y) / 8 * 16 + (x) / 8))

typedef struct {
    int places, h;                      /* 8 x 8 places; pixels high */
    uint8_t *px;                        /* ART_WIDTH x h colour numbers, 0 see-through */
    uint32_t *stamp;                    /* each place's: when it last changed */
    uint32_t serial;                    /* changes with each write that changed it */
} ArtImage;

/* an image with room for `places` pieces of 8 x 8, all see-through */
void art_image_make(ArtImage *a, int places);
/* the data's art (bpp 2, 4 or 8, as its files hold it) into the image from place `first` on */
void art_decode(ArtImage *a, unsigned first, const uint8_t *data, uint32_t bytes, int bpp);
/* `count` places of `from`, from `from_first` on, over `to`'s from `first` on */
void art_copy(ArtImage *to, unsigned first, const ArtImage *from, unsigned from_first, unsigned count);

/* ---- pictures composed by a layout ---- */

/* how many colours a layout's colour set holds */
enum { ART_4 = 4, ART_16 = 16, ART_256 = 256 };
/* a picture's pixel: its palette entry, with these; 0 see-through */
enum { PICTURE_FRONT = 0x100, PICTURE_OPAQUE = 0x200 };

typedef struct {
    int cols, rows, w, h;               /* in 8 x 8 cells, in pixels */
    uint16_t *px;                       /* w x h: its palette, entry by entry */
    uint32_t serial;                    /* changes when its pixels do */
    const ArtImage *art;                /* what it is composed from */
    int colours;
    uint16_t *cells;                    /* the layout */
    uint32_t *drawn;                    /* each cell's art stamp + 1 as drawn; 0 never */
    uint32_t art_serial;
} ArtPicture;

void art_picture_make(ArtPicture *p, int cols, int rows);
/* the w x h cells at (x, y) composed from `art` by the data's layout words (bits 0-9 the art's place, 10-12 the colour
   set, 13 in front of the pieces, 14 and 15 flipped across and down) */
void art_compose(ArtPicture *p, const ArtImage *art, int colours, int x, int y, int w, int h, const uint16_t *words);
/* the picture composed again where its art has changed since */
void art_picture_refresh(ArtPicture *p);

#endif
