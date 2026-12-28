/*
 * race_light.c: the race's lighting, opening and closing in the whole
 * window, one player's and two players' (at the end), drawn by the game
 * (Jeff, 2026-12-16: the 2D rewrite, "no 'emulation-esque' code").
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

/* the lighting by the window setup the picture's frame chose, with window 1 or 2 open (see the table above) */
static void light_setup(Light *l, int open1, int open2)
{
    if (windows.bands_state && !windows.bands_kind)
        open1 = 0;                      /* the bands' rows instead (bands_draw, two_bands_draw) */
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
}

static void light_take(Light *l, const ScreenShape *sh)
{
    int r;
    int32_t lines[224];

    memset(l, 0, sizeof *l);
    l->cover = pic.palette[0];
    light_setup(l, race_window_open(0), race_window_open(1));
    if (!(l->way || l->cover_way))
        return;
    /* the fixed colour, row by row from the level table's bands, else the frame's one colour; rows above and below
       the original's 224 lines take its first and last */
    if (g.line_effects.fixed_bands)
        race_fixed_lines(pic.fixed_bgr15, lines);
    for (r = 0; r < sh->height; r++) {
        int line = r - sh->origin_y;
        uint16_t c = g.line_effects.fixed_bands ? (uint16_t)lines[line < 0 ? 0 : line > 223 ? 223 : line] : pic.fixed_bgr15;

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

/* a rectangle of the picture's pixels lit one way by one colour (way 0 as it is) */
typedef struct { float x0, y0, x1, y1; int way; uint16_t colour; } Patch;

/*
 * List `src` lit: drawn into an image of w x h, the picture's pixels (any list's size is stretched over it, as over
 * the screen), then laid back a texel to a pixel in a list of that size through light.shade, a rectangle a patch
 * (the later over the earlier). Slot k keeps the image and the list (0 the 3D, 1 the sky, 2 what the 3D's list has over
 * the windscreen's drops).
 */
static nshvc_draw_list lit_list(int k, nshvc_draw_list src, uint32_t w, uint32_t h, const Patch *patch, int patches)
{
    static nshvc_image image[3];
    static uint32_t image_w[3], image_h[3];
    static nshvc_draw_list out[3];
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
    for (i = 0; i < patches; i++) {
        uint16_t c = patch[i].way ? patch[i].colour : 0;

        m.inputs[0] = (float)patch[i].way;
        m.inputs[1] = (float)(c & 31);
        m.inputs[2] = (float)((c >> 5) & 31);
        m.inputs[3] = (float)((c >> 10) & 31);
        quad(out[k], patch[i].x0, patch[i].y0, patch[i].x1, patch[i].y1, 1, &m);
    }
    return out[k];
}

/* the picture's own pixels (the window's; headless, the screen's), whatever size of list draws into them, so each
   texel is laid on its pixel */
void race_picture_size(const ScreenShape *sh, uint32_t *w, uint32_t *h)
{
    nshvc_display d = nshvc_display_info();

    if (d.width > 0 && d.height > 0) {
        *w = (uint32_t)d.width;
        *h = (uint32_t)d.height;
    } else {
        *w = (uint32_t)sh->width;
        *h = (uint32_t)sh->height;
    }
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

/* The opening and closing bands (WindowBandsAnimate) in the HUD's list, after its pieces: black wherever window 1 or
   window 2 holds (every layer kept out of both, the setup the animation selects), so the view shows only between
   them: window 1 from the view's left edge to the gap, window 2 from the gap to its right edge, a gap that opens out
   from the player's car, or closes onto it. The view's rectangle (columns 24-232, lines 32-160) is stretched over the
   screen. The gap is drawn at the screen's own resolution: its edges, a pair of columns on each of the original's
   lines, are joined from one line's middle to the next by sloping edges, not stepped a line at a time; a line it is
   shut on is black across, and the gap's first and last lines end flat at their outer edges. A line whose windows
   leave more than one gap (no table of the game's does) is drawn as it is, a black rectangle a window. */
enum { VIEW_LEFT = 24, VIEW_RIGHT = 232, VIEW_TOP = 32, VIEW_BOTTOM = 160 };

/* the view's place in a list: columns c0-c1 and lines t0-t1 of the original over the rectangle x, y, w, h */
typedef struct { float c0, c1, t0, t1, x, y, w, h; } BandsView;

static float bands_x(const BandsView *v, float c)
{
    float x = v->x + (c - v->c0) / (v->c1 - v->c0) * v->w;

    return x < v->x ? v->x : x > v->x + v->w ? v->x + v->w : x;
}

static float bands_y(const BandsView *v, float line) { return v->y + (line - v->t0) / (v->t1 - v->t0) * v->h; }

/* a black four-sided shape: (xa0, ya)-(xa1, ya) along the top, (xb0, yb)-(xb1, yb) along the bottom */
static void bands_shape(nshvc_draw_list list, float ya, float xa0, float xa1, float yb, float xb0, float xb1)
{
    nshvc_vertex v[6];
    int i;

    if (yb <= ya || (xa1 <= xa0 && xb1 <= xb0))
        return;
    memset(v, 0, sizeof v);
    v[0].x = xa0; v[0].y = ya;
    v[1].x = xa1; v[1].y = ya;
    v[2].x = xb1; v[2].y = yb;
    v[3] = v[0];
    v[4] = v[2];
    v[5].x = xb0; v[5].y = yb;
    for (i = 0; i < 6; i++)
        v[i].colour = 0xFF000000u;
    nshvc_draw_tris(list, v, 6, NULL);
}

/* line's gap between the windows, in columns [*gl, *gr): 1 one gap, 0 none (shut), -1 more than one. Black is
   inside window 1 or window 2; an open run of fewer than EDGE_RUN columns at the view's left or right edge is black
   too: the original's tables round the view's corners so, leaving its edge columns open on some lines, which its
   frame covered, and the whole window has no frame. */
enum { EDGE_RUN = 8 };

static int bands_gap(const BandsView *v, int32_t l1, int32_t r1, int32_t l2, int32_t r2, float *gl, float *gr)
{
    uint8_t black[256];
    int c0 = (int)v->c0, c1 = (int)v->c1, c, run, gaps = 0;

    for (c = c0; c < c1; c++)
        black[c] = (uint8_t)((l1 <= r1 && c >= l1 && c <= r1) || (l2 <= r2 && c >= l2 && c <= r2));
    for (run = 0; c0 + run < c1 && !black[c0 + run]; run++)
        ;
    if (run < EDGE_RUN && c0 + run < c1)
        memset(&black[c0], 1, (size_t)run);
    for (run = 0; c1 - 1 - run >= c0 && !black[c1 - 1 - run]; run++)
        ;
    if (run < EDGE_RUN && c1 - 1 - run >= c0)
        memset(&black[c1 - run], 1, (size_t)run);
    for (c = c0; c < c1; c++) {
        if (black[c])
            continue;
        if (gaps++)
            return -1;
        *gl = (float)c;
        while (c + 1 < c1 && !black[c + 1])
            c++;
        *gr = (float)(c + 1);
    }
    return gaps ? 1 : 0;
}

static void bands_view_draw(nshvc_draw_list list, const BandsView *v)
{
    enum { SMOOTH = 2 };                /* an edge averaged over this many lines each side, within its gap */
    int32_t l1[224], r1[224], l2[224], r2[224];
    int kind[224], line, t0 = (int)v->t0, t1 = (int)v->t1, i;
    float gl[224], gr[224], sl[224], sr[224];
    float x0 = v->x, x1 = v->x + v->w;

    if (t0 < 0)
        t0 = 0;
    if (t1 > 224)
        t1 = 224;
    race_window_lines(l1, r1, l2, r2);
    for (line = t0; line < t1; line++)
        kind[line] = bands_gap(v, l1[line], r1[line], l2[line], r2[line], &gl[line], &gr[line]);
    /* the edges smoothed: the original's whole columns, a step every few lines, made the straight lines they stand
       for; a gap's first and last lines keep their own */
    for (line = t0; line < t1; line++) {
        float al = 0, ar = 0;
        int n = 0;

        if (kind[line] != 1)
            continue;
        for (i = line - SMOOTH; i <= line + SMOOTH; i++) {
            int j, run = 1;

            if (i < t0 || i >= t1)
                continue;
            for (j = i < line ? i : line; j <= (i < line ? line : i); j++)
                run &= kind[j] == 1;
            if (!run)
                continue;
            al += gl[i];
            ar += gr[i];
            n++;
        }
        sl[line] = al / (float)n;
        sr[line] = ar / (float)n;
    }
    for (line = t0; line < t1; line++) {
        float top = bands_y(v, (float)line), mid = bands_y(v, line + 0.5f), bot = bands_y(v, (float)(line + 1));

        if (kind[line] == 1) {
            float xl = bands_x(v, sl[line]), xr = bands_x(v, sr[line]);
            int first = line == t0 || kind[line - 1] != 1, last = line + 1 == t1 || kind[line + 1] != 1;

            if (first) {                /* the gap's first line: flat at its top */
                bands_shape(list, top, x0, xl, mid, x0, xl);
                bands_shape(list, top, xr, x1, mid, xr, x1);
            }
            if (last) {                 /* its last line: flat at its bottom */
                bands_shape(list, mid, x0, xl, bot, x0, xl);
                bands_shape(list, mid, xr, x1, bot, xr, x1);
            } else {                    /* to the next line's middle */
                float nl = bands_x(v, sl[line + 1]), nr = bands_x(v, sr[line + 1]), nmid = bands_y(v, line + 1.5f);

                bands_shape(list, mid, x0, xl, nmid, x0, nl);
                bands_shape(list, mid, xr, x1, nmid, nr, x1);
            }
            continue;
        }
        if (kind[line] == 0) {
            bands_shape(list, top, x0, x1, bot, x0, x1);
            continue;
        }
        if (l1[line] <= r1[line])
            bands_shape(list, top, bands_x(v, (float)l1[line]), bands_x(v, (float)r1[line] + 1.0f), bot,
                        bands_x(v, (float)l1[line]), bands_x(v, (float)r1[line] + 1.0f));
        if (l2[line] <= r2[line])
            bands_shape(list, top, bands_x(v, (float)l2[line]), bands_x(v, (float)r2[line] + 1.0f), bot,
                        bands_x(v, (float)l2[line]), bands_x(v, (float)r2[line] + 1.0f));
    }
}

static void bands_draw(nshvc_draw_list hud, const ScreenShape *sh)
{
    BandsView v = { VIEW_LEFT, VIEW_RIGHT, VIEW_TOP, VIEW_BOTTOM, 0, 0, (float)sh->width, (float)sh->height };

    if (!windows.bands_state || windows.bands_kind)
        return;
    bands_view_draw(hud, &v);
}

void race_light_lists(nshvc_draw_list hud, nshvc_draw_list *scene, nshvc_draw_list *over, nshvc_draw_list *back)
{
    const ScreenShape *sh = screen_shape();
    static Patch patch[RUNS_MAX];
    Light l;
    uint32_t w, h;
    float sy;
    int i;

    bands_draw(hud, sh);
    light_take(&l, sh);
    if (l.shut) {
        scene->id = over->id = 0;
        *back = cover_list(&l, sh);
        return;
    }
    if (!l.way || !l.runs)
        return;
    race_picture_size(sh, &w, &h);
    sy = (float)h / (float)sh->height;
    for (i = 0; i < l.runs; i++) {
        patch[i].x0 = 0.0f;
        patch[i].x1 = (float)w;
        patch[i].y0 = i ? roundf((float)l.run[i].row0 * sy) : 0.0f;
        patch[i].y1 = i == l.runs - 1 ? (float)h : roundf((float)l.run[i].row1 * sy);
        patch[i].way = l.way;
        patch[i].colour = l.run[i].colour;
    }
    *scene = lit_list(0, *scene, w, h, patch, l.runs);
    if (over->id)
        *over = lit_list(2, *over, w, h, patch, l.runs);
    if (l.sky)
        *back = lit_list(1, *back, w, h, patch, l.runs);
}

/* ---- two players ---- */

/*
 * Each player's lighting in the whole window, from the same window setup,
 * by the window bands on its half of the original's lines (the first's 0 to
 * 111, the second's 112 to 223: the bobs' and the gates' windows open on
 * one view, WindowBandsTopView, BottomView) and in its own colours: the
 * first the frame's fixed colour and colour 0, the second those the
 * original took at the split (RaceVideoSplit2P: pic.race.fixed[1],
 * colour_0[1]). Lit, the player's rectangle of the 3D (its sky and hills
 * are in the same list) through light.shade; shut, the rectangle covered
 * with its colour 0 (less its fixed colour where the setup takes it off).
 * The opening's and closing's bands (WindowBandsAnimate) are black rows
 * over the player's rectangle, its original view (144 x 80) stretched over
 * it. The covers and bands go over the 3D and under the HUD, which takes
 * none of it (race_two_boxes_list).
 */
static void two_take(int p, Light *l)
{
    int32_t l1[224], r1[224], l2[224], r2[224];
    int line, open1 = 0, open2 = 0;
    uint16_t c = p ? pic.race.fixed[1] : pic.fixed_bgr15;

    race_window_lines(l1, r1, l2, r2);
    for (line = p ? 112 : 0; line < (p ? 224 : 112); line++) {
        open1 |= l1[line] <= r1[line];
        open2 |= l2[line] <= r2[line];
    }
    memset(l, 0, sizeof *l);
    l->cover = p ? pic.race.colour_0[1] : pic.palette[0];
    light_setup(l, open1, open2);
    l->runs = 1;
    l->run[0].colour = c;
    if (!c)
        l->way = l->cover_way = 0;      /* nothing added or taken off */
}

/* the opening's and closing's bands on player p's view: its original view (144 x 80) over its rectangle */
static void two_bands_draw(nshvc_draw_list list, int p)
{
    static const int view_x[2] = { 16, 96 }, view_y[2] = { 23, 127 };
    int x, y, w, h;
    BandsView v;

    if (!windows.bands_state || windows.bands_kind)
        return;
    screen_two_rect(p, &x, &y, &w, &h);
    v = (BandsView){ (float)view_x[p], (float)(view_x[p] + 144), (float)view_y[p], (float)(view_y[p] + 80),
                     (float)x, (float)y, (float)w, (float)h };
    bands_view_draw(list, &v);
}

void race_light_two_cover(nshvc_draw_list list)
{
    int p;

    for (p = 0; p < 2; p++) {
        Light l;
        int x, y, w, h;

        two_take(p, &l);
        screen_two_rect(p, &x, &y, &w, &h);
        if (l.shut)
            quad(list, (float)x, (float)y, (float)(x + w), (float)(y + h),
                 argb_of(l.cover_way ? lit_colour(l.cover, l.run[0].colour, l.cover_way) : l.cover), NULL);
        else
            two_bands_draw(list, p);
    }
}

void race_light_two_scene(nshvc_draw_list *scene, nshvc_draw_list *over)
{
    const ScreenShape *sh = screen_shape();
    Patch patch[3];
    uint32_t w, h;
    int p, n = 1;
    float sx, sy;

    race_picture_size(sh, &w, &h);
    sx = (float)w / (float)sh->width;
    sy = (float)h / (float)sh->height;
    memset(patch, 0, sizeof patch);
    patch[0].x1 = (float)w;             /* the whole picture as it is, then each lit player's rectangle */
    patch[0].y1 = (float)h;
    for (p = 0; p < 2; p++) {
        Light l;
        int x, y, rw, rh;

        two_take(p, &l);
        if (l.shut || !l.way)
            continue;
        screen_two_rect(p, &x, &y, &rw, &rh);
        patch[n].x0 = roundf((float)x * sx);
        patch[n].y0 = roundf((float)y * sy);
        patch[n].x1 = roundf((float)(x + rw) * sx);
        patch[n].y1 = roundf((float)(y + rh) * sy);
        patch[n].way = l.way;
        patch[n++].colour = l.run[0].colour;
    }
    if (n > 1) {
        *scene = lit_list(0, *scene, w, h, patch, n);
        if (over->id)
            *over = lit_list(2, *over, w, h, patch, n);
    }
}
