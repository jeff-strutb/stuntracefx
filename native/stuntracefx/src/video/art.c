/*
 * art.c: the character sets and maps the non-race screens load, kept in the
 * game (art.h). A set or map that is the game's alone has an id of its own,
 * above any the engine gives, and never reaches the engine.
 */
#include <stdlib.h>
#include <string.h>

#include "video/art.h"

enum { OWN_FIRST = 0x40000000u, KEPT = 32 };

typedef struct {
    uint32_t id;
    int engine;
    uint8_t bpp;
    uint32_t count;
    uint8_t *data;
    uint32_t *version;
} KeptTiles;

typedef struct {
    uint32_t id;
    int engine;
    uint32_t width, height;
    uint16_t *words;
    uint32_t version;
} KeptMap;

static KeptTiles tiles[KEPT];
static KeptMap maps[KEPT];
static int tiles_n, maps_n;
static uint32_t next_id = OWN_FIRST, writes;

static KeptTiles *tiles_of(uint32_t id)
{
    int i;

    for (i = 0; i < tiles_n; i++)
        if (tiles[i].id == id)
            return &tiles[i];
    return NULL;
}

static KeptMap *map_of(uint32_t id)
{
    int i;

    for (i = 0; i < maps_n; i++)
        if (maps[i].id == id)
            return &maps[i];
    return NULL;
}

nshvc_tiles art_tiles_create(uint8_t bpp, uint32_t count, int engine)
{
    nshvc_tiles t;
    KeptTiles *k;

    if (engine)
        t = nshvc_tiles_create(bpp, count, 1);
    else
        t.id = next_id++;
    if (tiles_n == KEPT)
        abort();                        /* the screens make a handful */
    k = &tiles[tiles_n++];
    k->id = t.id;
    k->engine = engine;
    k->bpp = bpp;
    k->count = count;
    k->data = (uint8_t *)calloc(count, (size_t)bpp * 8u);
    k->version = (uint32_t *)calloc(count, sizeof *k->version);
    if (!k->data || !k->version)
        abort();
    return t;
}

nshvc_map art_map_create(uint32_t width, uint32_t height, int engine)
{
    nshvc_map m;
    KeptMap *k;

    if (engine)
        m = nshvc_map_create(width, height);
    else
        m.id = next_id++;
    if (maps_n == KEPT)
        abort();
    k = &maps[maps_n++];
    k->id = m.id;
    k->engine = engine;
    k->width = width;
    k->height = height;
    k->words = (uint16_t *)calloc((size_t)width * height, sizeof *k->words);
    if (!k->words)
        abort();
    return m;
}

void art_tiles_write(nshvc_tiles set, uint32_t first, const void *data, uint32_t count, nshvc_tile_format format)
{
    KeptTiles *k = tiles_of(set.id);
    uint32_t i, size;

    if (!k || k->engine)
        nshvc_tiles_write(set, first, data, count, format);
    if (!k || format != NSHVC_TILES_PLANAR || first >= k->count)
        return;
    if (count > k->count - first)
        count = k->count - first;
    size = (uint32_t)k->bpp * 8u;
    writes++;
    for (i = 0; i < count; i++) {
        uint8_t *to = k->data + (size_t)(first + i) * size;
        const uint8_t *from = (const uint8_t *)data + (size_t)i * size;

        if (memcmp(to, from, size)) {
            memcpy(to, from, size);
            k->version[first + i] = writes;
        }
    }
}

void art_map_write(nshvc_map map, uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *words)
{
    KeptMap *k = map_of(map.id);
    uint32_t r;

    if (!k || k->engine)
        nshvc_map_write_snes(map, x, y, w, h, words);
    if (!k || x >= k->width || y >= k->height)
        return;
    for (r = 0; r < h && y + r < k->height; r++) {
        uint32_t n = w < k->width - x ? w : k->width - x;
        uint16_t *to = k->words + (size_t)(y + r) * k->width + x;

        if (memcmp(to, words + (size_t)r * w, n * sizeof *to)) {
            memcpy(to, words + (size_t)r * w, n * sizeof *to);
            k->version = ++writes;
        }
    }
}

int art_tiles_get(nshvc_tiles set, ArtTiles *out)
{
    KeptTiles *k = tiles_of(set.id);

    if (!k || !set.id)
        return 0;
    out->bpp = k->bpp;
    out->count = k->count;
    out->data = k->data;
    out->version = k->version;
    return 1;
}

int art_map_get(nshvc_map map, ArtMap *out)
{
    KeptMap *k = map_of(map.id);

    if (!k || !map.id)
        return 0;
    out->width = k->width;
    out->height = k->height;
    out->words = k->words;
    out->version = k->version;
    return 1;
}
