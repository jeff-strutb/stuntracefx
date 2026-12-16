/*
 * race_light.c: the one-player race's lighting, opening and closing in the
 * whole window, drawn by the game (Jeff, 2026-12-16: the 2D rewrite, "no
 * 'emulation-esque' code").
 *
 * The original lit the view with the console's colour maths in a window:
 * the fixed colour added to or taken off the 3D (BG1) and the sky and hills
 * (BG2) inside window 1, by colour or by line (the gates' flashes and
 * sweeps, the dark and bright gates' bands, the bobs), and it shut the view
 * by keeping the layers out of a window (the closing at the race's end, the
 * opening and closing bands). In the whole window there is no frame round
 * the view: a window the bands open on any line covers the whole screen,
 * and one they open nowhere covers none of it. So the lighting is one of:
 *
 * - none: the 3D and the sky as they are drawn;
 * - lit: the fixed colour added to or taken off every channel of the 3D,
 *   and of the sky and hills too where the setup lit both, by screen row
 *   (the level table's bands, or one colour). Each list is drawn into an
 *   image (nshvc_draw_list_to_image) and laid back a pixel to a texel
 *   through light.shade, one rectangle a run of rows of one colour. Only
 *   while it is lit: unlit, the lists go to the screen as they are;
 * - shut: no 3D and no sky, the colour behind them (colour 0, less the
 *   fixed colour where the setup takes it off that too) in their place.
 *
 * Which, by the window setup the picture's frame chose (windows.setup_shown, as
 * WindowsSetupSelect took windows.setup before the picture):
 *
 *   setup  window 1 open                     window 2 open
 *   0      lit, added, 3D and sky            shut, colour 0
 *   2      lit, taken off, 3D and sky
 *   4      lit, added, 3D and sky
 *   6      lit, taken off, the 3D only
 *   8      shut, colour 0 less the colour
 *
 * The opening and closing bands (WindowBandsAnimate, while it runs) are not
 * a window here: their rows are black rectangles in the HUD's list, after
 * its pieces, the view's rectangle (columns 24-232, lines 32-160) stretched
 * over the window, so closed they cover all of it, the HUD too, as the
 * original's window kept every layer out. The HUD takes no lighting.
 */
#include <math.h>
#include <string.h>

#include "system/state.h"
#include "video/picture.h"
#include "video/race_light.h"
#include "video/video.h"

/* ---- the game's window bands and fixed-colour bands ---- */

void race_window_lines(int32_t l1[224], int32_t r1[224], int32_t l2[224], int32_t r2[224])
{
    int band, line = 0;

    memset(l1, 0, 224 * sizeof *l1);
    memset(r1, 0, 224 * sizeof *r1);
    memset(l2, 0, 224 * sizeof *l2);
    memset(r2, 0, 224 * sizeof *r2);
    for (band = 0; band < WINDOW_BANDS_MAX && windows.band[band].lines && line < 224; band++) {
        uint8_t c = windows.band[band].lines;
        int repeat = c >= 0x81, n = repeat ? c - 0x80 : c, i;
        const WindowEdges *e = windows.band[band].edges;

        for (i = 0; i < n && line < 224; i++, line++) {
            l1[line] = e->left1;
            r1[line] = e->right1;
            l2[line] = e->left2;
            r2[line] = e->right2;
            if (repeat)
                e = window_edges_next(windows.band[band].edges, i + 1);
        }
    }
    for (; line < 224; line++) {
        l1[line] = line ? l1[line - 1] : 0;
        r1[line] = line ? r1[line - 1] : 0;
        l2[line] = line ? l2[line - 1] : 0;
        r2[line] = line ? r2[line - 1] : 0;
    }
}

int race_window_open(int which)
{
    int32_t l[2][224], r[2][224], line;

    race_window_lines(l[0], r[0], l[1], r[1]);
    for (line = 0; line < 224; line++)
        if (l[which & 1][line] <= r[which & 1][line])
            return 1;
    return 0;
}

void race_fixed_lines(uint16_t start, int32_t *v)
{
    int i = 0, line = 0;
    int r = start & 31, gc = (start >> 5) & 31, b = (start >> 10) & 31;

    memset(v, 0, 224 * sizeof *v);
    while (i + 1 < windows.level_table_bytes && windows.level_table[i] && line < 224) {
        int n = windows.level_table[i];
        uint8_t d = windows.level_table[i + 1];

        if (d & 0x80)
            b = d & 31;
        if (d & 0x40)
            gc = d & 31;
        if (d & 0x20)
            r = d & 31;
        while (n-- && line < 224)
            v[line++] = r | gc << 5 | b << 10;
        i += 2;
    }
    for (; line < 224; line++)
        v[line] = line ? v[line - 1] : (r | gc << 5 | b << 10);
}

/* ---- what the lighting is ---- */

enum { RUNS_MAX = 224 };
typedef struct { int row0, row1; uint16_t colour; } Run;   /* screen rows row0 to row1 - 1 */

typedef struct {
    int shut;                           /* no 3D and no sky: `cover` in their place */
    int way;                            /* 1 add, -1 take off, 0 none */
    int sky;                            /* the sky and hills lit too */
    uint16_t cover;                     /* colour 0, what shows behind the view */
    int cover_way;                      /* and the fixed colour's way on it */
    Run run[RUNS_MAX];                  /* the fixed colour by screen row, runs of one colour */
    int runs;
} Light;

static void light_take(Light *l, const ScreenShape *sh)
{
    int open1 = race_window_open(0), open2 = race_window_open(1), r;
    int32_t lines[224];

    memset(l, 0, sizeof *l);
    l->cover = pic.palette[0];
    if (windows.bands_state && !windows.bands_kind)
        open1 = 0;                      /* the bands' rows instead (race_bands_draw) */
    switch (windows.setup_shown) {
    case 0:
        l->shut = open2;
        l->way = open1;
        l->sky = 1;
        break;
    case 2:
    case 4:
        l->way = open1 ? (windows.setup_shown == 2 ? -1 : 1) : 0;
        l->sky = 1;
        break;
    case 6:
        l->way = open1 ? -1 : 0;
        break;
    default:
        l->shut = open1;
        l->cover_way = -1;
        break;
    }
    if (!l->shut)
        l->cover_way = 0;
    if (!(l->way || l->cover_way))
        return;
    /* the fixed colour, row by row from the level table's bands, else the frame's one colour; rows above and below
       the original's 224 lines take its first and last */
    if (g.line_effects.fixed_bands)
        race_fixed_lines(pic.blend.fixed_bgr15, lines);
    for (r = 0; r < sh->height; r++) {
        int line = r - sh->origin_y;
        uint16_t c = g.line_effects.fixed_bands ? (uint16_t)lines[line < 0 ? 0 : line > 223 ? 223 : line] : pic.blend.fixed_bgr15;

        if (l->runs && l->run[l->runs - 1].colour == c) {
            l->run[l->runs - 1].row1 = r + 1;
            continue;
        }
        if (l->runs == RUNS_MAX)
            break;
        l->run[l->runs].row0 = r;
        l->run[l->runs].row1 = r + 1;
        l->run[l->runs++].colour = c;
    }
    if (l->runs)
        l->run[l->runs - 1].row1 = sh->height;
    for (r = 0; r < l->runs && !l->run[r].colour; r++)
        ;
    if (r == l->runs)
        l->way = 0;                     /* nothing added or taken off anywhere: the lists as they are */
}

/* ---- drawing it ---- */

static void quad(nshvc_draw_list list, float x0, float y0, float x1, float y1, uint32_t colour, const nshvc_material *m)
{
    nshvc_vertex v[6];
    int i;

    memset(v, 0, sizeof v);
    v[0].x = x0; v[0].y = y0;
    v[1].x = x1; v[1].y = y0;
    v[2].x = x1; v[2].y = y1;
    v[5].x = x0; v[5].y = y1;
    for (i = 0; i < 6; i++)
        if (i != 3 && i != 4) {
            v[i].u = v[i].x;
            v[i].v = v[i].y;
            v[i].colour = colour;
        }
    v[3] = v[0];
    v[4] = v[2];
    nshvc_draw_tris(list, v, 6, m);
}

static uint32_t argb_of(uint16_t c)
{
    uint32_t r = c & 31, gc = (c >> 5) & 31, b = (c >> 10) & 31;

    return 0xFF000000u | (r << 3 | r >> 2) << 16 | (gc << 3 | gc >> 2) << 8 | (b << 3 | b >> 2);
}

/* a colour with the fixed colour f added (way 1) or taken off (-1), each channel held to 0-31 */
static uint16_t lit_colour(uint16_t c, uint16_t f, int way)
{
    int k, out = 0;

    for (k = 0; k < 15; k += 5) {
        int a = (c >> k) & 31, b = (f >> k) & 31, v = way > 0 ? a + b : a - b;

        out |= (v < 0 ? 0 : v > 31 ? 31 : v) << k;
    }
    return (uint16_t)out;
}

/*
 * List `src` lit: drawn into an image of w x h, the picture's pixels (any list's size is stretched over it, as over
 * the screen), then laid back a texel to a pixel in a list of that size through light.shade, a rectangle a run of
 * rows (`sy` pixels a screen row). Slot k keeps the image and the list (0 the 3D, 1 the sky).
 */
static nshvc_draw_list lit_list(int k, nshvc_draw_list src, uint32_t w, uint32_t h, float sy, const Light *l)
{
    static nshvc_image image[2];
    static uint32_t image_w[2], image_h[2];
    static nshvc_draw_list out[2];
    static nshvc_shader shader;
    nshvc_material m;
    int i;

    if (!shader.id)
        shader = nshvc_shader_load("light");
    if (!out[k].id)
        out[k] = nshvc_draw_list_create();
    if (!image[k].id || image_w[k] != w || image_h[k] != h) {
        image[k] = nshvc_image_create(w, h, NSHVC_IMAGE_RGBA);
        image_w[k] = w;
        image_h[k] = h;
    }
    nshvc_draw_list_to_image(src, image[k]);
    nshvc_draw_list_clear(out[k], w, h);
    memset(&m, 0, sizeof m);
    m.image = image[k];
    m.shader = shader;
    m.inputs[0] = (float)l->way;
    for (i = 0; i < l->runs; i++) {
        uint16_t c = l->run[i].colour;
        float y0 = i ? roundf((float)l->run[i].row0 * sy) : 0.0f;
        float y1 = i == l->runs - 1 ? (float)h : roundf((float)l->run[i].row1 * sy);

        m.inputs[1] = (float)(c & 31);
        m.inputs[2] = (float)((c >> 5) & 31);
        m.inputs[3] = (float)((c >> 10) & 31);
        quad(out[k], 0.0f, y0, (float)w, y1, 1, &m);
    }
    return out[k];
}

/* the view shut: colour 0 (lit by row where the setup lights it) over the screen */
static nshvc_draw_list cover_list(const Light *l, const ScreenShape *sh)
{
    static nshvc_draw_list list;
    int i;

    if (!list.id)
        list = nshvc_draw_list_create();
    nshvc_draw_list_clear(list, (uint32_t)sh->width, (uint32_t)sh->height);
    if (!l->cover_way || !l->runs) {
        quad(list, 0.0f, 0.0f, (float)sh->width, (float)sh->height, argb_of(l->cover), NULL);
        return list;
    }
    for (i = 0; i < l->runs; i++)
        quad(list, 0.0f, (float)l->run[i].row0, (float)sh->width, (float)l->run[i].row1,
             argb_of(lit_colour(l->cover, l->run[i].colour, l->cover_way)), NULL);
    return list;
}

/* The opening and closing bands' rows (WindowBandsAnimate) in the HUD's list, after its pieces: black where window 1
   holds, the view's rectangle stretched over the screen; one rectangle a run of lines with the same edges. */
enum { VIEW_LEFT = 24, VIEW_RIGHT = 232, VIEW_TOP = 32, VIEW_BOTTOM = 160 };

static float view_to(float c, float lo, float hi, float size)
{
    float t = (c - lo) / (hi - lo);

    return roundf((t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t) * size);
}

static void bands_draw(nshvc_draw_list hud, const ScreenShape *sh)
{
    int32_t l1[224], r1[224], l2[224], r2[224];
    int line = 0;

    if (!windows.bands_state || windows.bands_kind)
        return;
    race_window_lines(l1, r1, l2, r2);
    while (line < 224) {
        int end = line + 1;

        if (l1[line] > r1[line]) {
            line++;
            continue;
        }
        while (end < 224 && l1[end] == l1[line] && r1[end] == r1[line])
            end++;
        quad(hud, view_to((float)l1[line], VIEW_LEFT, VIEW_RIGHT, (float)sh->width), view_to((float)line, VIEW_TOP, VIEW_BOTTOM, (float)sh->height),
             view_to((float)r1[line] + 1.0f, VIEW_LEFT, VIEW_RIGHT, (float)sh->width), view_to((float)end, VIEW_TOP, VIEW_BOTTOM, (float)sh->height),
             0xFF000000u, NULL);
        line = end;
    }
}

void race_light_lists(nshvc_draw_list hud, nshvc_draw_list *scene, nshvc_draw_list *back)
{
    const ScreenShape *sh = screen_shape();
    Light l;
    nshvc_display d;
    uint32_t w, h;

    bands_draw(hud, sh);
    light_take(&l, sh);
    if (l.shut) {
        scene->id = 0;
        *back = cover_list(&l, sh);
        return;
    }
    if (!l.way || !l.runs)
        return;
    /* the images at the picture's own pixels (the window's; headless, the screen's), whatever size of
       list draws into them, so each texel is laid on its pixel */
    d = nshvc_display_info();
    if (d.width > 0 && d.height > 0) {
        w = (uint32_t)d.width;
        h = (uint32_t)d.height;
    } else {
        w = (uint32_t)sh->width;
        h = (uint32_t)sh->height;
    }
    *scene = lit_list(0, *scene, w, h, (float)h / (float)sh->height, &l);
    if (l.sky)
        *back = lit_list(1, *back, w, h, (float)h / (float)sh->height, &l);
}
