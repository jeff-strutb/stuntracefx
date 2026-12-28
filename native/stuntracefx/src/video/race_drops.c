/*
 * race_drops.c: the drops of water on the windscreen, seen from inside the car in standing water (Aqua Tunnel) and in
 * rain (GitHub issue 28).
 *
 * The original's haze effects (fx/render/effects.c): each drop is a 16 x 16 patch of its picture, some of whose pixels,
 * by the drop's shape for its time (fx_haze_shapes), are the picture's from elsewhere in the patch: nearer the middle
 * across, and from as far over it as they are under it, so a drop shows what is behind it a little larger and upside
 * down, as water does. Only the 3D was moved; the sky and hills were another layer, seen unmoved where the pixel fetched
 * was the 3D's empty one.
 *
 * Here the sky and the 3D are drawn into images the size of the window and laid back, and each drop over them: its
 * shape's pixels at the size the drop has on the screen, the sky as it is and the 3D over it from where the shape says.
 * The shape's moves are whole pixels of the original's; between the middles of neighbours they go evenly from one to the
 * other, so that the picture in the drop is whole at the window's pixels.
 */
#include <string.h>

#include "data/fx_data.h"
#include "fx/fx_draw.h"
#include "video/race_drops.h"
#include "video/race_light.h"
#include "video/video.h"

enum { SIDE = 16, SKY = 0, WORLD = 1 };

/* how much the place fetched moves for a pixel, at a run's ends, where there is no neighbour to go by */
#define END_ACROSS 0.8f
#define END_DOWN (-0.8f)

static nshvc_image image[2];
static uint32_t image_w, image_h;

/* list `src` drawn into the sky's or the world's image instead of the picture */
static void take(int which, nshvc_draw_list src)
{
    nshvc_draw_list_to_image(src, image[which]);
}

/* a rectangle of the picture showing the image's rectangle u0-u1, v0-v1 */
static void rect(nshvc_vertex *v, float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1)
{
    static const uint8_t right[6] = { 0, 1, 1, 0, 1, 0 }, low[6] = { 0, 0, 1, 0, 1, 1 };
    int i;

    memset(v, 0, 6 * sizeof *v);
    for (i = 0; i < 6; i++) {
        v[i].x = right[i] ? x1 : x0;
        v[i].y = low[i] ? y1 : y0;
        v[i].u = right[i] ? u1 : u0;
        v[i].v = low[i] ? v1 : v0;
        v[i].colour = 0xFFFFFFFFu;
    }
}

static void tris(nshvc_draw_list list, int which, const nshvc_vertex *v, int n)
{
    nshvc_material m;

    memset(&m, 0, sizeof m);
    m.image = image[which];
    nshvc_draw_tris(list, v, (uint32_t)n, &m);
}

/* the places fetched at the two edges of a pixel, its move `at` and its neighbours' (`has_`: whether the shape has
   them): halfway to each neighbour's middle, or going on by `end` a pixel */
static void edges(int at, int has_before, int before, int has_after, int after, float end, float *e0, float *e1)
{
    float middle = (float)at + 0.5f;

    *e0 = has_before ? ((float)before + 0.5f + middle) / 2 : middle - end / 2;
    *e1 = has_after ? ((float)after + 0.5f + middle) / 2 : middle + end / 2;
}

/* one drop: (x, y) its middle and kx, ky the pixels to one of the original's, in the picture's pixels */
static void drop_draw(nshvc_draw_list list, int time, float x, float y, float kx, float ky, int sky)
{
    static nshvc_vertex under[6 * SIDE * SIDE], over[6 * SIDE * SIDE];
    const FxHazeShape *shape = &fx_haze_shapes[time & (FX_HAZE_STEPS - 1)];
    int r, c, n = 0;

    for (r = 0; r < SIDE; r++) {
        const int8_t *cols = shape->cols + SIDE * r, *rows = shape->rows;
        float v0, v1, y0 = y + (float)(r - SIDE / 2) * ky, y1 = y0 + ky;

        /* the first and last rows have no move of their own (0) */
        edges(rows[r], r > 1, r ? rows[r - 1] : 0, r < SIDE - 2, r < SIDE - 1 ? rows[r + 1] : 0, END_DOWN, &v0, &v1);
        for (c = 0; c < SIDE; c++) {
            float u0, u1, x0 = x + (float)(c - SIDE / 2) * kx, x1 = x0 + kx;
            int before = c ? cols[c - 1] : 0, after = c < SIDE - 1 ? cols[c + 1] : 0;

            if (!cols[c])               /* not the drop's */
                continue;
            edges(cols[c], before != 0, before, after != 0, after, END_ACROSS, &u0, &u1);
            rect(&under[n], x0, y0, x1, y1, x0, y0, x1, y1);
            rect(&over[n], x0, y0, x1, y1, x + u0 * kx, y + v0 * ky, x + u1 * kx, y + v1 * ky);
            n += 6;
        }
    }
    if (!n)
        return;
    if (sky)
        tris(list, SKY, under, n);
    tris(list, WORLD, over, n);
}

void race_drops_draw(nshvc_draw_list *scene, nshvc_draw_list *back)
{
    static nshvc_draw_list list;
    const ScreenShape *sh = screen_shape();
    FxDrawDrop drop[FX_DROPS_SHOWN];
    nshvc_vertex whole[6];
    int n = fx_draw_drops(drop), sky = back && back->id, i;
    uint32_t w, h;
    float sx, sy;

    if (!n || !scene->id)
        return;
    race_picture_size(sh, &w, &h);
    sx = (float)w / (float)sh->width;
    sy = (float)h / (float)sh->height;
    if (!list.id)
        list = nshvc_draw_list_create();
    if (!image[SKY].id || image_w != w || image_h != h) {
        for (i = 0; i < 2; i++)
            image[i] = nshvc_image_create(w, h, NSHVC_IMAGE_RGBA);
        image_w = w;
        image_h = h;
    }
    if (sky)
        take(SKY, *back);
    take(WORLD, *scene);
    nshvc_draw_list_clear(list, w, h);
    rect(whole, 0, 0, (float)w, (float)h, 0, 0, (float)w, (float)h);
    if (sky)
        tris(list, SKY, whole, 6);
    tris(list, WORLD, whole, 6);
    for (i = 0; i < n; i++)
        drop_draw(list, drop[i].time, drop[i].x * sx, drop[i].y * sy, drop[i].scale * sx, drop[i].scale * sy, sky);
    *scene = list;
    if (sky)
        back->id = 0;
}
