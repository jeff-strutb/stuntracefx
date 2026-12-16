/*
 * race_hud.c: the one-player race's HUD drawn as the game's own 2D: a
 * draw list over the 3D, the panel row's boxes and then the readouts
 * (hud/race_readouts.c: the start lamp, the course map and its dots, the
 * speed, the right box, the damage and boost gauges, the time), each glyph
 * a rectangle of the race art in its colours (Jeff, 2026-12-16: the 2D
 * rewrite). No sprite table: the readouts come from the race's state.
 *
 * The art is made into a picture for each set of 16 colours the readouts
 * use, made again when the art or those colours change: character n in a
 * cell of its own at column n & 15, row n >> 4, its edge texels repeated
 * once round it, so that a pixel at a character's edge mixes only its own
 * texels (the samples the edge covers do the rest). A 16 x 16 glyph shows
 * the four characters n, n + 1, n + 16, n + 17, across within a row of 16
 * and down within a page of 256; each is drawn as a rectangle of its own,
 * and neighbours from the same picture in one call.
 *
 * The whole list is the picture's top layer and takes none of the race's
 * windows or colour maths (picture.c full_window_draw): the 3D's lighting
 * never reaches the HUD (Jeff, 2026-12-16: "the HUD should always sit as
 * the last layer on the screen, not effected by 3d scene rendering").
 * Between updates the readouts move smoothly (ease).
 */
#include <string.h>

#include "nshvc/nshvc.h"
#include "hud/race_readouts.h"
#include "race/race.h"
#include "video/between.h"
#include "hud/race_readouts.h"
#include "video/picture.h"
#include "video/race_hud.h"
#include "video/video.h"

enum { CELL = 10, ATLAS_W = 16 * CELL, ATLAS_H = 32 * CELL, PALETTES = 8, ART_FIRST = 0x200 * 32, ART_BYTES = 0x200 * 32 };

static nshvc_draw_list list;
static nshvc_image atlas[PALETTES];
static uint8_t atlas_ok[PALETTES];
static uint8_t art_in[ART_BYTES];                   /* the sprite art (characters $200-$3FF) the pictures were made from */
static uint16_t colours_in[PALETTES][16];
static uint32_t texels[ATLAS_W * ATLAS_H];
/* quads waiting to be drawn, all from one picture: neighbours from the same one go in one call, in their order */
static nshvc_vertex pending[128 * 8 * 6];
static uint32_t pending_count;
static nshvc_image pending_image;

static uint32_t argb_of(uint16_t bgr15)
{
    uint32_t r = bgr15 & 31, g = (bgr15 >> 5) & 31, b = (bgr15 >> 10) & 31;

    return 0xFF000000u | (r << 3 | r >> 2) << 16 | (g << 3 | g >> 2) << 8 | (b << 3 | b >> 2);
}

/* the art in colours p: entries 128 + 16 p on, colour 0 see-through */
static nshvc_image atlas_of(int p)
{
    uint32_t lut[16];
    int n, y, x, k;

    if (atlas_ok[p])
        return atlas[p];
    for (k = 0; k < 16; k++)
        lut[k] = k ? argb_of(colours_in[p][k]) : 0;
    for (n = 0; n < 512; n++) {
        const uint8_t *c = art_in + (size_t)n * 32u;
        uint32_t *cell = &texels[(size_t)(n >> 4) * CELL * ATLAS_W + (size_t)(n & 15) * CELL];

        for (y = 0; y < CELL; y++) {
            int sy = y < 1 ? 0 : y > 8 ? 7 : y - 1;
            uint8_t p0 = c[sy * 2], p1 = c[sy * 2 + 1], p2 = c[16 + sy * 2], p3 = c[17 + sy * 2];

            for (x = 0; x < CELL; x++) {
                int bit = 7 - (x < 1 ? 0 : x > 8 ? 7 : x - 1);

                cell[(size_t)y * ATLAS_W + (size_t)x] =
                    lut[((p0 >> bit) & 1) | ((p1 >> bit) & 1) << 1 | ((p2 >> bit) & 1) << 2 | ((p3 >> bit) & 1) << 3];
            }
        }
    }
    if (!atlas[p].id)
        atlas[p] = nshvc_image_create(ATLAS_W, ATLAS_H, NSHVC_IMAGE_RGBA);
    nshvc_image_write(atlas[p], texels);
    atlas_ok[p] = 1;
    return atlas[p];
}

/* every picture made again if the art changed, a palette's if its colours did */
static void atlases_check(void)
{
    const uint8_t *art = race_art() + ART_FIRST;
    int p;

    if (memcmp(art, art_in, sizeof art_in)) {
        memcpy(art_in, art, sizeof art_in);
        memset(atlas_ok, 0, sizeof atlas_ok);
    }
    for (p = 0; p < PALETTES; p++)
        if (memcmp(colours_in[p], &pic.palette[128 + 16 * p], sizeof colours_in[p])) {
            memcpy(colours_in[p], &pic.palette[128 + 16 * p], sizeof colours_in[p]);
            atlas_ok[p] = 0;
        }
}

static void flush(void)
{
    nshvc_material m;

    if (!pending_count)
        return;
    memset(&m, 0, sizeof m);
    m.image = pending_image;
    nshvc_draw_tris(list, pending, pending_count, &m);
    pending_count = 0;
}

/* the art's 8 x 8 block (u, v) to (u + w, v + h) at x, y, flipped as asked */
static void quad(nshvc_image image, float x, float y, float w, float h, int u, int v, int uw, int vh, int hflip, int vflip)
{
    nshvc_vertex *q;
    float ul = (float)u, ur = (float)(u + uw), vt = (float)v, vb = (float)(v + vh), k;
    int i;

    if (hflip) {
        k = ul;
        ul = ur;
        ur = k;
    }
    if (vflip) {
        k = vt;
        vt = vb;
        vb = k;
    }
    if (pending_count && (pending_image.id != image.id || pending_count + 6 > sizeof pending / sizeof pending[0]))
        flush();
    pending_image = image;
    q = &pending[pending_count];
    pending_count += 6;
    memset(q, 0, 6 * sizeof *q);
    q[0].x = x;     q[0].y = y;     q[0].u = ul; q[0].v = vt;
    q[1].x = x + w; q[1].y = y;     q[1].u = ur; q[1].v = vt;
    q[2].x = x + w; q[2].y = y + h; q[2].u = ur; q[2].v = vb;
    q[3] = q[0];
    q[4] = q[2];
    q[5].x = x;     q[5].y = y + h; q[5].u = ul; q[5].v = vb;
    for (i = 0; i < 6; i++)
        q[i].colour = 1;
}

/* w x h characters from `name` at x, y in colours `palette`, flipped as asked: character by character. Flipped
   across, the columns go right to left; flipped down, each square of a tall piece flips in place and the squares
   keep their places. */
static void glyph_draw(unsigned name, int w, int h, int palette, int hflip, int vflip, float x, float y)
{
    int cx, cy, sq = w < h ? w : h;
    nshvc_image image;

    if (palette < 0 || palette >= PALETTES)
        return;                         /* the race's pieces use the first eight */
    image = atlas_of(palette);
    for (cy = 0; cy < h; cy++)
        for (cx = 0; cx < w; cx++) {
            int half = cy / sq, in = cy % sq;
            int ry = vflip ? half * sq + (sq - 1 - in) : cy, rx = hflip ? w - 1 - cx : cx;
            unsigned c = (name & 0x100) | (((name & 0xF0) + (unsigned)ry * 16) & 0xF0) | ((name + (unsigned)rx) & 15);

            quad(image, x + (float)(cx * 8), y + (float)(cy * 8), 8.0f, 8.0f, (int)(c & 15) * CELL + 1, (int)(c >> 4) * CELL + 1,
                 8, 8, hflip, vflip);
        }
}

/* ---- between updates ---- */

enum {
    GLYPHS = 256,
    EASE_FAR = 32,                      /* a glyph moved further in an update: placed anew */
    STEP_FAR = 64                       /* the same in a step */
};

/* the readouts at the last two steps' ends (race_hud_step_end) */
static HudGlyph step_glyphs[2][GLYPHS];
static int step_count[2], steps_kept;

static int same_look(const HudGlyph *a, const HudGlyph *b)
{
    return a->id == b->id && a->name == b->name && a->size == b->size && a->palette == b->palette && a->hflip == b->hflip &&
           a->vflip == b->vflip;
}

static const HudGlyph *find(const HudGlyph *list, int n, const HudGlyph *like)
{
    int i;

    for (i = 0; i < n; i++)
        if (same_look(&list[i], like))
            return &list[i];
    return NULL;
}

void race_hud_step_end(void)
{
    if (!race_full_window()) {
        steps_kept = 0;
        return;
    }
    memcpy(step_glyphs[0], step_glyphs[1], sizeof step_glyphs[0]);
    step_count[0] = step_count[1];
    step_count[1] = race_readouts(step_glyphs[1], GLYPHS);
    if (steps_kept < 2)
        steps_kept++;
}

/* A picture between two updates shows the update before's readouts (its game state is in while the picture draws),
   each glyph eased towards its place at the newest update by the update's progress; one a step moved (the map's
   dots, the gauges' markers: the race's HUD changes a step at a time) from the step before's place by the step's
   progress, as the 3D is. A glyph not in both, or that changed its look, is not eased. */
static void ease(HudGlyph *glyphs, int n)
{
    static HudGlyph newest[GLYPHS];
    float t = video_between(), st;
    int m, i;

    if (!video_between_eased())
        return;
    video_between_world_out();
    m = race_readouts(newest, GLYPHS);
    video_between_world_in();
    for (i = 0; i < n; i++) {
        const HudGlyph *b = find(newest, m, &glyphs[i]);

        if (b) {
            glyphs[i].x = tween_position(glyphs[i].x, b->x, t, EASE_FAR);
            glyphs[i].y = tween_position(glyphs[i].y, b->y, t, EASE_FAR);
        }
    }
    if (steps_kept < 2)
        return;
    st = race_step_progress(t);
    for (i = 0; i < n; i++) {
        const HudGlyph *a = find(step_glyphs[0], step_count[0], &glyphs[i]), *b = find(step_glyphs[1], step_count[1], &glyphs[i]);

        if (a && b && (a->x != b->x || a->y != b->y)) {
            glyphs[i].x = tween_position(a->x, b->x, st, STEP_FAR);
            glyphs[i].y = tween_position(a->y, b->y, st, STEP_FAR);
        }
    }
}

nshvc_draw_list race_hud_draw(void)
{
    const ScreenShape *sh = screen_shape();
    static HudGlyph glyphs[GLYPHS];
    int i, n;

    if (!list.id)
        list = nshvc_draw_list_create();
    nshvc_draw_list_clear(list, (uint32_t)sh->width, (uint32_t)sh->height);
    race_panel_boxes_draw(list);        /* the panel row's boxes, under the readouts that sit on them */
    atlases_check();
    n = race_readouts(glyphs, GLYPHS);
    ease(glyphs, n);
    for (i = 0; i < n; i++)
        glyph_draw(glyphs[i].name, glyphs[i].size, glyphs[i].size, glyphs[i].palette, glyphs[i].hflip, glyphs[i].vflip,
                   (float)glyphs[i].x, (float)glyphs[i].y);
    flush();
    return list;
}
