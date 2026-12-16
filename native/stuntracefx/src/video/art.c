/*
 * art.c: the game's art as images and the pictures composed from them
 * (art.h).
 */
#include <stdlib.h>
#include <string.h>

#include "video/art.h"

static uint32_t writes;                 /* the last write's stamp */

void art_image_make(ArtImage *a, int places)
{
    a->places = places;
    a->h = (places + 15) / 16 * 8;
    a->px = (uint8_t *)calloc((size_t)ART_WIDTH * (size_t)a->h, 1);
    a->stamp = (uint32_t *)calloc((size_t)places, sizeof *a->stamp);
    if (!a->px || !a->stamp)
        abort();
}

/* one place's 64 pixels written, stamped if any changed */
static void place_write(ArtImage *a, unsigned n, const uint8_t px[64])
{
    uint8_t *to = a->px + (size_t)ART_Y(n) * ART_WIDTH + ART_X(n);
    int y, changed = 0;

    for (y = 0; y < 8; y++, to += ART_WIDTH)
        if (memcmp(to, px + 8 * y, 8)) {
            memcpy(to, px + 8 * y, 8);
            changed = 1;
        }
    if (changed)
        a->stamp[n] = a->serial = ++writes;
}

/* the data holds 8 x 8 pieces, two bit planes by rows at a time */
void art_decode(ArtImage *a, unsigned first, const uint8_t *data, uint32_t bytes, int bpp)
{
    uint32_t size = (uint32_t)bpp * 8u, i, count = bytes / size;

    for (i = 0; i < count && first + i < (unsigned)a->places; i++) {
        const uint8_t *from = data + (size_t)i * size;
        uint8_t px[64];
        int x, y, k;

        for (y = 0; y < 8; y++)
            for (x = 0; x < 8; x++) {
                int bit = 7 - x, v = 0;

                for (k = 0; k < bpp / 2; k++)
                    v |= ((from[16 * k + 2 * y] >> bit) & 1) << (2 * k) | ((from[16 * k + 2 * y + 1] >> bit) & 1) << (2 * k + 1);
                px[8 * y + x] = (uint8_t)v;
            }
        place_write(a, first + i, px);
    }
}

void art_copy(ArtImage *to, unsigned first, const ArtImage *from, unsigned from_first, unsigned count)
{
    unsigned i;

    for (i = 0; i < count && first + i < (unsigned)to->places && from_first + i < (unsigned)from->places; i++) {
        unsigned n = from_first + i;
        uint8_t px[64];
        int y;

        for (y = 0; y < 8; y++)
            memcpy(px + 8 * y, from->px + (size_t)(ART_Y(n) + y) * ART_WIDTH + ART_X(n), 8);
        place_write(to, first + i, px);
    }
}

void art_picture_make(ArtPicture *p, int cols, int rows)
{
    memset(p, 0, sizeof *p);
    p->cols = cols;
    p->rows = rows;
    p->w = cols * 8;
    p->h = rows * 8;
    p->px = (uint16_t *)calloc((size_t)p->w * (size_t)p->h, sizeof *p->px);
    p->cells = (uint16_t *)calloc((size_t)cols * (size_t)rows, sizeof *p->cells);
    p->drawn = (uint32_t *)calloc((size_t)cols * (size_t)rows, sizeof *p->drawn);
    if (!p->px || !p->cells || !p->drawn)
        abort();
}

/* cell (col, row) drawn from the art as its layout word says */
static void cell_draw(ArtPicture *p, int col, int row)
{
    size_t at = (size_t)row * (size_t)p->cols + (size_t)col;
    uint16_t word = p->cells[at];
    unsigned n = (word & 0x3FFu) % (unsigned)p->art->places;
    int set = (word >> 10) & 7, x, y;
    uint16_t front = (word & 0x2000) ? PICTURE_FRONT : 0;
    const uint8_t *from = p->art->px + (size_t)ART_Y(n) * ART_WIDTH + ART_X(n);
    uint16_t *to = p->px + (size_t)(row * 8) * (size_t)p->w + (size_t)col * 8;

    for (y = 0; y < 8; y++, to += p->w) {
        const uint8_t *line = from + (size_t)((word & 0x8000) ? 7 - y : y) * ART_WIDTH;

        for (x = 0; x < 8; x++) {
            int v = line[(word & 0x4000) ? 7 - x : x];
            int entry = p->colours == ART_256 ? v : p->colours * set + v;

            to[x] = (uint16_t)(v ? (entry & 0xFF) | PICTURE_OPAQUE | front : 0);
        }
    }
    p->drawn[at] = p->art->stamp[n] + 1;
}

void art_compose(ArtPicture *p, const ArtImage *art, int colours, int x, int y, int w, int h, const uint16_t *words)
{
    int r, c, all = p->art != art || p->colours != colours, changed = 0;

    p->art = art;
    p->colours = colours;
    for (r = 0; r < h && y + r < p->rows; r++)
        for (c = 0; c < w && x + c < p->cols; c++) {
            size_t at = (size_t)(y + r) * (size_t)p->cols + (size_t)(x + c);
            uint16_t word = words[(size_t)r * (size_t)w + (size_t)c];

            if (!all && p->drawn[at] && p->cells[at] == word &&
                p->drawn[at] == art->stamp[(word & 0x3FFu) % (unsigned)art->places] + 1)
                continue;
            p->cells[at] = word;
            cell_draw(p, x + c, y + r);
            changed = 1;
        }
    if (changed)
        p->serial = ++writes;
}

void art_picture_refresh(ArtPicture *p)
{
    int r, c, changed = 0;

    if (!p->art || p->art_serial == p->art->serial)
        return;
    p->art_serial = p->art->serial;
    for (r = 0; r < p->rows; r++)
        for (c = 0; c < p->cols; c++) {
            size_t at = (size_t)r * (size_t)p->cols + (size_t)c;

            if (!p->drawn[at] || p->drawn[at] == p->art->stamp[(p->cells[at] & 0x3FFu) % (unsigned)p->art->places] + 1)
                continue;
            cell_draw(p, c, r);
            changed = 1;
        }
    if (changed)
        p->serial = ++writes;
}
