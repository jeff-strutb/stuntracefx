/*
 * art.h: the character sets and maps the non-race screens load, kept in
 * the game (Jeff, 2026-12-16: the 2D rewrite). A screen's pictures are made
 * from them (screen_2d.c), once each time they change; nothing of them goes
 * to the engine. A set or map made with `engine` set is also the engine's,
 * for a race screen that still draws it as tiles.
 *
 * Every write the game makes to a set or map goes through here: those the
 * video's writes wait for (video/between.c) when they run, the rest at once.
 */
#ifndef STUNTRACEFX_ART_H
#define STUNTRACEFX_ART_H

#include <stdint.h>

#include "nshvc/nshvc.h"

nshvc_tiles art_tiles_create(uint8_t bpp, uint32_t count, int engine);
nshvc_map art_map_create(uint32_t width, uint32_t height, int engine);

/* characters first.. of a set, in the original's planar format */
void art_tiles_write(nshvc_tiles set, uint32_t first, const void *data, uint32_t count, nshvc_tile_format format);
/* a w x h block of a map at x, y, in the original's words */
void art_map_write(nshvc_map map, uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *words);

typedef struct {
    uint8_t bpp;
    uint32_t count;
    const uint8_t *data;                /* count characters, bpp * 8 bytes each, planar */
    const uint32_t *version;            /* each character's: changes with each write */
} ArtTiles;

typedef struct {
    uint32_t width, height;
    const uint16_t *words;              /* rows of width words */
    uint32_t version;                   /* changes with each write */
} ArtMap;

/* what is kept, or 0 for a set or map not kept here */
int art_tiles_get(nshvc_tiles set, ArtTiles *out);
int art_map_get(nshvc_map map, ArtMap *out);

#endif
