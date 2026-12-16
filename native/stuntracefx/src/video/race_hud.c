/*
 * race_hud.c: the one-player race's HUD pieces (the time, the speed's and
 * rank's digits, the lamps, the gauges, the map and its dots, the words
 * and big numbers) drawn as the game's own 2D: a draw list over the 3D,
 * each piece a rectangle of the race art in its colours (Jeff, 2026-12-16:
 * the 2D rewrite).
 *
 * The readouts (the speed, rank, tries left, damage and boost gauges and
 * the time) come from the race's state (hud/race_readouts.c) and are drawn
 * over the rest. The rest (the start lamp, the map and its markers, Stunt
 * Trax's score, the best times, the words) the HUD's routines still say as
 * the original's did, by the pieces in pic.sprites, placed for the window
 * by sprites_place_full; this draws them, leaving out the table's copies
 * of the readouts (race_readouts_slot). The art is made into a picture for each set of 16
 * colours the pieces use, made again when the art or those colours change:
 * character n in a cell of its own at column n & 15, row n >> 4, its edge
 * texels repeated once round it, so that a pixel at a character's edge
 * mixes only its own texels (the samples the edge covers do the rest, as
 * they did on the console's sprites). A piece of 16 x 16 shows the four
 * characters n, n + 1, n + 16, n + 17, across within a row of 16 and down
 * within a page of 256; each is drawn as a rectangle of its own.
 *
 * The panel row's boxes (SPEED, DAMAGE, RANK, REST) go first, under the
 * pieces. The whole list is the picture's top layer and takes none of the
 * race's windows or colour maths (picture.c full_window_draw): the 3D's
 * lighting never reaches the HUD (Jeff, 2026-12-16: "the HUD should always
 * sit as the last layer on the screen, not effected by 3d scene
 * rendering").
 *
 * Order: a piece listed earlier shows over one listed later, so they are
 * drawn last first. A piece of priority 0 or 1 went behind the 3D and the
 * backdrop, which cover the whole window, so none is drawn.
 */
#include <string.h>

#include <stdio.h>
#include <stdlib.h>
#include "system/state.h"
#include "nshvc/nshvc.h"
static long tl_cnt[128]; static int tl_first[128], tl_last[128]; static unsigned tl_seen[128][16]; static int tl_ns[128];
static void tmp_left_tab(int i, long c, int f, int l, const unsigned *seen, int n) { tl_cnt[i] = c; tl_first[i] = f; tl_last[i] = l; memcpy(tl_seen[i], seen, sizeof tl_seen[i]); tl_ns[i] = n; }
void tmp_left_dump(void) { int i, k; for (i = 0; i < 128; i++) if (tl_cnt[i]) { fprintf(stderr, "LEFT %3d n=%ld frames %d-%d:", i, tl_cnt[i], tl_first[i], tl_last[i]);
  for (k = 0; k < tl_ns[i]; k++) fprintf(stderr, " n%u p%u s%u%s%s", tl_seen[i][k] & 0x1FF, tl_seen[i][k] >> 9 & 7, tl_seen[i][k] >> 12 & 3, tl_seen[i][k] >> 14 & 1 ? "h" : "", tl_seen[i][k] >> 15 & 1 ? "v" : ""); fprintf(stderr, "\n"); } }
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

static void piece_draw(const nshvc_sprite *s)
{
    glyph_draw(sprite_name_of(s), s->width, s->height, (int)s->palette, s->hflip, s->vflip,
               (float)s->x + (float)s->x_sub / 256.0f, (float)s->y + (float)s->y_sub / 256.0f);
}

nshvc_draw_list race_hud_draw(const nshvc_sprite *pieces, uint32_t count)
{
    const ScreenShape *sh = screen_shape();
    static HudGlyph glyphs[128];
    int i, n;

    if (!list.id)
        list = nshvc_draw_list_create();
    nshvc_draw_list_clear(list, (uint32_t)sh->width, (uint32_t)sh->height);
    race_panel_boxes_draw(list);        /* the panel row's boxes, under the pieces that sit on them */
    atlases_check();
    for (i = (int)count - 1; i >= 0; i--) {
        const nshvc_sprite *s = &pieces[i];

        if (s->priority < 2 || !s->width || !s->height)
            continue;
        if (s->x >= sh->width || s->y >= sh->height || s->x + s->width * 8 <= 0 || s->y + s->height * 8 <= 0)
            continue;
        if (race_readouts_slot(i))
            continue;                   /* drawn below from the race's state */
        { static int reg; static unsigned seen[128][16]; static int ns[128]; static long cnt[128]; static int first[128], last[128]; static int pic; int k2; unsigned key = sprite_name_of(s) | s->palette << 9 | s->width << 12 | s->hflip << 14 | s->vflip << 15;   /* TEMPORARY */
          static void (*dump)(void);
          if (getenv("TMP_LEFT")) { extern void tmp_left_dump(void); if (!reg) { reg = 1; atexit(tmp_left_dump); }
            if (i == (int)count - 1 || 1) { }
            cnt[i]++; if (!first[i]) first[i] = g.frame_count; last[i] = g.frame_count;
            for (k2 = 0; k2 < ns[i]; k2++) if (seen[i][k2] == key) break; if (k2 == ns[i] && ns[i] < 16) seen[i][ns[i]++] = key;
            tmp_left_tab(i, cnt[i], first[i], last[i], seen[i], ns[i]); } (void)dump; (void)pic; }
        piece_draw(s);
    }
    n = race_readouts(glyphs, (int)(sizeof glyphs / sizeof glyphs[0]));
    /* the readouts, from the race's state (hud/race_readouts.c), over the pieces */
    for (i = 0; i < n; i++)
        glyph_draw(glyphs[i].name, glyphs[i].size, glyphs[i].size, glyphs[i].palette, glyphs[i].hflip, glyphs[i].vflip,
                   (float)glyphs[i].x, (float)glyphs[i].y);
    flush();
    return list;
}
