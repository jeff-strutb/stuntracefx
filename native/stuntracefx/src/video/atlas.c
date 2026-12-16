/*
 * atlas.c: the pieces' atlas (atlas.h). A place is made when a rectangle is
 * first wanted in a set of colours, and drawn again when its art or those
 * colours have changed.
 */
#include <string.h>

#include "video/atlas.h"

enum { SIZE = 512, CELL = 18, ACROSS = SIZE / CELL, PLACES = ACROSS * ACROSS, NEARLY = PLACES - 180, SLOTS = 2048 };

typedef struct {
    const ArtImage *art;
    int16_t sx, sy;
    uint8_t size, set;
    uint32_t serial;                    /* the art's as drawn */
    uint16_t colours[16];
} Place;

static Place places[PLACES];
static int used;
static int16_t slots[SLOTS];            /* a place + 1, 0 none */
static uint32_t texels[SIZE * SIZE];
static nshvc_image texture;
static int dirty;

static uint32_t argb_of(uint16_t bgr15)
{
    uint32_t r = bgr15 & 31, g = (bgr15 >> 5) & 31, b = (bgr15 >> 10) & 31;

    return 0xFF000000u | (r << 3 | r >> 2) << 16 | (g << 3 | g >> 2) << 8 | (b << 3 | b >> 2);
}

static void empty(void)
{
    used = 0;
    memset(slots, 0, sizeof slots);
}

static void place_draw(int k)
{
    Place *p = &places[k];
    uint32_t lut[16], *to = &texels[(size_t)(k / ACROSS) * CELL * SIZE + (size_t)(k % ACROSS) * CELL];
    int x, y, n;

    for (n = 0; n < 16; n++)
        lut[n] = n ? argb_of(p->colours[n]) : 0;
    for (y = 0; y < p->size + 2; y++, to += SIZE) {
        int ay = p->sy + (y < 1 ? 0 : y > p->size ? p->size - 1 : y - 1);
        const uint8_t *line = p->art->px + (size_t)ay * ART_WIDTH + p->sx;

        for (x = 0; x < p->size + 2; x++)
            to[x] = lut[line[x < 1 ? 0 : x > p->size ? p->size - 1 : x - 1] & 15];
    }
    p->serial = p->art->serial;
    dirty = 1;
}

void atlas_place(const ArtImage *art, int sx, int sy, int size, int set, const uint16_t colours[16], int *u, int *v)
{
    unsigned h = (unsigned)((uintptr_t)art >> 4) * 31u + (unsigned)(sy * ART_WIDTH + sx) * 131u + (unsigned)(set * 7 + size);
    Place *p = NULL;
    int k = 0;

    if (!texture.id)
        texture = nshvc_image_create(SIZE, SIZE, NSHVC_IMAGE_RGBA);
    /* a piece past the art's edge shows what is inside it */
    if (sx > ART_WIDTH - size)
        sx = ART_WIDTH - size;
    if (sy > art->h - size)
        sy = art->h - size;
    for (;; h++) {
        k = slots[h % SLOTS] - 1;
        if (k < 0)
            break;
        p = &places[k];
        if (p->art == art && p->sx == sx && p->sy == sy && p->size == size && p->set == set)
            break;
        p = NULL;
    }
    if (!p) {
        if (used == PLACES) {
            empty();
            h = 0;
        }
        k = used++;
        slots[h % SLOTS] = (int16_t)(k + 1);
        p = &places[k];
        p->art = art;
        p->sx = (int16_t)sx;
        p->sy = (int16_t)sy;
        p->size = (uint8_t)size;
        p->set = (uint8_t)set;
        memcpy(p->colours, colours, sizeof p->colours);
        place_draw(k);
    } else if (p->serial != art->serial || memcmp(p->colours, colours, sizeof p->colours)) {
        memcpy(p->colours, colours, sizeof p->colours);
        place_draw(k);
    }
    *u = k % ACROSS * CELL + 1;
    *v = k / ACROSS * CELL + 1;
}

nshvc_image atlas_texture(void)
{
    return texture;
}

void atlas_flush(void)
{
    if (dirty)
        nshvc_image_write(texture, texels);
    dirty = 0;
}

void atlas_frame(void)
{
    if (used >= NEARLY)
        empty();
}
