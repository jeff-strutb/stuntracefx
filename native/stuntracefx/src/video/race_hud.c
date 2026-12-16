/*
 * race_hud.c: the one-player race's HUD drawn as the game's own 2D: a
 * draw list over the 3D, the panel row's boxes and then the readouts
 * (hud/race_readouts.c: the start lamp, the course map and its dots, the
 * speed, the right box, the damage and boost gauges, the time), each glyph
 * a rectangle of the race art in its colours (Jeff, 2026-12-16: the 2D
 * rewrite). No sprite table: the readouts come from the race's state.
 *
 * A glyph is the size x size rectangle of the race art at its number's place
 * from $200 on, drawn from the pieces' atlas in its set of 16 colours
 * (atlas.h); neighbours go in one call.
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
#include "video/art.h"
#include "video/atlas.h"
#include "video/between.h"
#include "video/picture.h"
#include "video/race_hud.h"
#include "video/video.h"

/* PALETTES: the race's eight sets of 16 colours, and a ninth: set 6 with the second player's colours 1-3 (two players:
   the colours the original kept for the lower half, pic.race.colours_kept[1]). ART_FIRST: the readouts' art starts at
   the race art's place $200. */
enum { PALETTES = 9, SECOND_6 = 8, ART_FIRST = 0x200 };

static nshvc_draw_list list, target;                /* the one player's list; the list being drawn into */
/* quads waiting to be drawn: neighbours go in one call, in their order */
static nshvc_vertex pending[128 * 8 * 6];
static uint32_t pending_count;

static void flush(void)
{
    nshvc_material m;

    atlas_flush();
    if (!pending_count)
        return;
    memset(&m, 0, sizeof m);
    m.image = atlas_texture();
    nshvc_draw_tris(target, pending, pending_count, &m);
    pending_count = 0;
}

/* the atlas's block (u, v) to (u + n, v + n) over x, y to x + w, y + w, flipped as asked */
static void quad(float x, float y, float w, int u, int v, int n, int hflip, int vflip)
{
    nshvc_vertex *q;
    float ul = (float)u, ur = (float)(u + n), vt = (float)v, vb = (float)(v + n), k;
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
    if (pending_count + 6 > sizeof pending / sizeof pending[0])
        flush();
    q = &pending[pending_count];
    pending_count += 6;
    memset(q, 0, 6 * sizeof *q);
    q[0].x = x;     q[0].y = y;     q[0].u = ul; q[0].v = vt;
    q[1].x = x + w; q[1].y = y;     q[1].u = ur; q[1].v = vt;
    q[2].x = x + w; q[2].y = y + w; q[2].u = ur; q[2].v = vb;
    q[3] = q[0];
    q[4] = q[2];
    q[5].x = x;     q[5].y = y + w; q[5].u = ul; q[5].v = vb;
    for (i = 0; i < 6; i++)
        q[i].colour = 1;
}

/* ---- between updates ---- */

enum {
    GLYPHS = 256,
    EASE_FAR = 32,                      /* a glyph moved further in an update: placed anew */
    STEP_FAR = 64                       /* the same in a step */
};

/* the readouts at the last two steps' ends (race_hud_step_end), from `kept_from` (the one player's or the two's) */
static HudGlyph step_glyphs[2][GLYPHS];
static int step_count[2], steps_kept;
static int (*kept_from)(HudGlyph *, int);

static int same_look(const HudGlyph *a, const HudGlyph *b)
{
    return a->id == b->id && a->name == b->name && a->size == b->size && a->palette == b->palette && a->hflip == b->hflip &&
           a->vflip == b->vflip;
}

static const HudGlyph *find(const HudGlyph *among, int n, const HudGlyph *like)
{
    int i;

    for (i = 0; i < n; i++)
        if (same_look(&among[i], like))
            return &among[i];
    return NULL;
}

void race_hud_step_end(void)
{
    int (*from)(HudGlyph *, int) = race_full_window() ? race_readouts : race_two_full_window() ? race_two_readouts : NULL;

    if (!from || from != kept_from) {
        steps_kept = 0;
        kept_from = from;
        if (!from)
            return;
    }
    memcpy(step_glyphs[0], step_glyphs[1], sizeof step_glyphs[0]);
    step_count[0] = step_count[1];
    step_count[1] = from(step_glyphs[1], GLYPHS);
    if (steps_kept < 2)
        steps_kept++;
}

/* A picture between two updates shows the update before's readouts (its game state is in while the picture draws),
   each glyph eased towards its place at the newest update by the update's progress; one a step moved (the map's
   dots, the gauges' markers: the race's HUD changes a step at a time) from the step before's place by the step's
   progress, as the 3D is. A glyph not in both, or that changed its look, is not eased. `from` makes the readouts. */
static void ease(HudGlyph *glyphs, int n, int (*from)(HudGlyph *, int))
{
    static HudGlyph newest[GLYPHS];
    float t = video_between(), st;
    int m, i;

    if (!video_between_eased())
        return;
    video_between_world_out();
    m = from(newest, GLYPHS);
    video_between_world_in();
    for (i = 0; i < n; i++) {
        const HudGlyph *b = find(newest, m, &glyphs[i]);

        if (b) {
            glyphs[i].x = tween_position(glyphs[i].x, b->x, t, EASE_FAR);
            glyphs[i].y = tween_position(glyphs[i].y, b->y, t, EASE_FAR);
        }
    }
    if (steps_kept < 2 || kept_from != from)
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

int race_hud_two_readouts(HudGlyph *out, int max)
{
    int n = race_two_readouts(out, max);

    ease(out, n, race_two_readouts);
    return n;
}

void race_hud_glyph_draw(nshvc_draw_list into, const HudGlyph *o, float x, float y, float s)
{
    int palette = o->player && o->palette == 6 ? SECOND_6 : o->palette, size = o->size * 8, u, v;
    unsigned n = ART_FIRST + o->name;
    uint16_t colours[16];

    if (target.id != into.id)
        flush();
    target = into;
    if (palette < 0 || palette >= PALETTES)
        return;
    memcpy(colours, &pic.palette[128 + 16 * (palette == SECOND_6 ? 6 : palette)], sizeof colours);
    if (palette == SECOND_6)
        memcpy(&colours[1], pic.race.colours_kept[1], 3 * sizeof colours[0]);
    atlas_place(race_art(), ART_X(n), ART_Y(n), size, palette, colours, &u, &v);
    quad(x, y, (float)size * s, u, v, size, o->hflip, o->vflip);
}

void race_hud_glyphs_draw(nshvc_draw_list into, const HudGlyph *glyphs, int n)
{
    int i;

    for (i = 0; i < n; i++)
        race_hud_glyph_draw(into, &glyphs[i], (float)glyphs[i].x, (float)glyphs[i].y, 1.0f);
    race_hud_glyphs_end();
}

void race_hud_glyphs_end(void)
{
    flush();
}

nshvc_draw_list race_hud_draw(void)
{
    const ScreenShape *sh = screen_shape();
    static HudGlyph glyphs[GLYPHS];
    int n;

    if (!list.id)
        list = nshvc_draw_list_create();
    nshvc_draw_list_clear(list, (uint32_t)sh->width, (uint32_t)sh->height);
    race_panel_boxes_draw(list);        /* the panel row's boxes, under the readouts that sit on them */
    n = race_readouts(glyphs, GLYPHS);
    ease(glyphs, n, race_readouts);
    race_hud_glyphs_draw(list, glyphs, n);
    return list;
}

nshvc_draw_list race_hud_readouts_draw(void)
{
    static nshvc_draw_list readouts;
    const ScreenShape *sh = screen_shape();
    static HudGlyph glyphs[GLYPHS];
    int n;

    if (!readouts.id)
        readouts = nshvc_draw_list_create();
    nshvc_draw_list_clear(readouts, (uint32_t)sh->width, (uint32_t)sh->height);
    n = race_readouts(glyphs, GLYPHS);
    ease(glyphs, n, race_readouts);
    race_hud_glyphs_draw(readouts, glyphs, n);
    return readouts;
}
