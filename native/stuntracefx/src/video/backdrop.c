/*
 * backdrop.c: the one-player race's sky and hills, drawn as the game's own
 * 2D (Jeff, 2026-12-16: the 2D rewrite, no console-shaped picture).
 *
 * The course's panorama (32 rows of 8 x 8 characters, its round 128
 * across: 1024 x 256 pixels) is made into a picture of its own once, from
 * the race art, the panorama's map and the palette, and remade only when one
 * of them changes. Each picture draws, in a draw list of its own behind the
 * 3D, the sky's colour on each screen row (runs of rows of one colour as one
 * rectangle), then the panorama where the view's heading and pitch put it,
 * repeated across the screen's width.
 *
 * The panorama's pixels of colour 1, the sky's, are left see-through, so the
 * sky drawn behind shows there in its row's colour, as the colour set row by
 * row showed it; pixels of colour 0 too, showing what is behind the hills.
 */
#include <string.h>

#include "nshvc/nshvc.h"
#include "system/game.h"
#include "video/backdrop.h"
#include "video/picture.h"
#include "video/video.h"

enum { PANO_COLUMNS = 128, PANO_ROWS = 32, PANO_W = PANO_COLUMNS * 8, PANO_H = PANO_ROWS * 8, MAP_STRIDE = 160 };

static nshvc_draw_list list;
static nshvc_image image;
static uint8_t entries[PANO_W * PANO_H];   /* each pixel's palette entry, 0 for one of colour 0 */
static uint32_t texels[PANO_W * PANO_H];  /* 0xAARRGGBB */
static uint8_t art_in[0x8000];            /* what the picture was made from */
static uint16_t map_in[PANO_ROWS * PANO_COLUMNS], palette_in[256];
static int made;                          /* 0 none yet, 1 the pixels' entries made, 2 the picture too */

static uint32_t argb_of(uint16_t bgr15)
{
    uint32_t r = bgr15 & 31, g = (bgr15 >> 5) & 31, b = (bgr15 >> 10) & 31;

    return 0xFF000000u | (r << 3 | r >> 2) << 16 | (g << 3 | g >> 2) << 8 | (b << 3 | b >> 2);
}

/* each pixel's palette entry, from the art and the map: a 4bpp character's
   colour n in palette row p is entry 16 p + n, colour 0 none */
static void entries_make(const uint8_t *art, const uint16_t *map)
{
    int row, col, y, x;

    for (row = 0; row < PANO_ROWS; row++)
        for (col = 0; col < PANO_COLUMNS; col++) {
            uint16_t w = map[row * PANO_COLUMNS + col];
            /* the panorama's characters are the race art's from $200 (race_backdrop_rows_upload) */
            const uint8_t *c = art + (size_t)(((w & 0x3FF) + 0x200) & 0x3FF) * 32u;
            int pal = (w >> 10) & 7, hflip = (w >> 14) & 1, vflip = (w >> 15) & 1;

            for (y = 0; y < 8; y++) {
                int sy = vflip ? 7 - y : y;
                uint8_t p0 = c[sy * 2], p1 = c[sy * 2 + 1], p2 = c[16 + sy * 2], p3 = c[17 + sy * 2];
                uint8_t *out = &entries[(size_t)(row * 8 + y) * PANO_W + (size_t)col * 8];

                for (x = 0; x < 8; x++) {
                    int bit = 7 - (hflip ? 7 - x : x);
                    int n = ((p0 >> bit) & 1) | ((p1 >> bit) & 1) << 1 | ((p2 >> bit) & 1) << 2 | ((p3 >> bit) & 1) << 3;

                    out[x] = (uint8_t)(n ? pal * 16 + n : 0);
                }
            }
        }
}

/* the picture from the entries and the palette: colour 0 and entry 1 (the sky) see-through */
static void texels_make(const uint16_t *palette)
{
    uint32_t lut[256];
    size_t i;

    for (i = 0; i < 256; i++)
        lut[i] = argb_of(palette[i]);
    lut[0] = lut[1] = 0;
    for (i = 0; i < (size_t)PANO_W * PANO_H; i++)
        texels[i] = lut[entries[i]];
    nshvc_image_write(image, texels);
}

/* the picture made again where its art, map or palette changed since */
static void picture_fit(int which)
{
    const uint8_t *art = race_art();
    const uint16_t *pano = race_panorama(which);
    static uint16_t map[PANO_ROWS * PANO_COLUMNS];
    int r, again;

    for (r = 0; r < PANO_ROWS; r++)
        memcpy(map + r * PANO_COLUMNS, pano + r * MAP_STRIDE, PANO_COLUMNS * sizeof map[0]);
    if (!image.id)
        image = nshvc_image_create(PANO_W, PANO_H, NSHVC_IMAGE_RGBA);
    again = !made || memcmp(art, art_in, sizeof art_in) || memcmp(map, map_in, sizeof map_in);
    if (again) {
        memcpy(art_in, art, sizeof art_in);
        memcpy(map_in, map, sizeof map_in);
        entries_make(art_in, map_in);
        made = 1;
    }
    if (again || made < 2 || memcmp(pic.palette, palette_in, sizeof palette_in)) {
        memcpy(palette_in, pic.palette, sizeof palette_in);
        texels_make(palette_in);
        made = 2;
    }
}

static void rect(float x0, float y0, float x1, float y1, uint32_t colour, int u0, int v0, int u1, int v1, const nshvc_material *m)
{
    nshvc_vertex v[6];

    memset(v, 0, sizeof v);
    v[0].x = x0; v[0].y = y0; v[0].u = (float)u0; v[0].v = (float)v0;
    v[1].x = x1; v[1].y = y0; v[1].u = (float)u1; v[1].v = (float)v0;
    v[2].x = x1; v[2].y = y1; v[2].u = (float)u1; v[2].v = (float)v1;
    v[3] = v[0];
    v[4] = v[2];
    v[5].x = x0; v[5].y = y1; v[5].u = (float)u0; v[5].v = (float)v1;
    for (int i = 0; i < 6; i++)
        v[i].colour = colour;
    nshvc_draw_tris(list, v, 6, m);
}

void backdrop_forget(void)
{
    made = 0;
}

nshvc_draw_list backdrop_draw(void)
{
    const ScreenShape *sh = screen_shape();
    nshvc_material none, pano;
    int r, from, x0, y0, x;
    uint32_t c, run;

    if (!list.id)
        list = nshvc_draw_list_create();
    nshvc_draw_list_clear(list, (uint32_t)sh->width, (uint32_t)sh->height);
    race_hills_full();                  /* the panorama's place for this picture: pic.race.wide_x, wide_y */
    picture_fit(race_panorama_shown());

    /* the sky: each row's colour, runs of one colour as one rectangle */
    memset(&none, 0, sizeof none);
    from = 0;
    run = argb_of(g.line_effects.sky ? race_full_sky_colour(0) : pic.palette[1]);
    for (r = 1; r <= sh->height; r++) {
        c = r < sh->height ? argb_of(g.line_effects.sky ? race_full_sky_colour(r) : pic.palette[1]) : 0;
        if (r < sh->height && c == run)
            continue;
        rect(0.0f, (float)from, (float)sh->width, (float)r, run, 0, 0, 0, 0, &none);
        from = r;
        run = c;
    }

    /* the panorama, its round repeated across */
    memset(&pano, 0, sizeof pano);
    pano.image = image;
    x0 = -((pic.race.wide_x - sh->origin_x) & (PANO_W - 1));
    /* a row higher than the scroll alone: the hills stay where the console's layer showed them, its first line
       showing the layer's row below the scroll */
    y0 = race_panorama_top() - (pic.race.wide_y - sh->origin_y) - 1;
    if (y0 < sh->height && y0 + PANO_H > 0)
        for (x = x0; x < sh->width; x += PANO_W)
            rect((float)x, (float)y0, (float)(x + PANO_W), (float)(y0 + PANO_H), 1, 0, 0, PANO_W, PANO_H, &pano);
    return list;
}
