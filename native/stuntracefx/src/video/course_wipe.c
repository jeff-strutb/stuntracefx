/*
 * course_wipe.c: the course screen's wipe and the race's bands over the
 * whole window, as rectangles of the screen.
 *
 * In the original the course screen's wipe is window 1, a rectangle of rows
 * with a left and right edge each, the colour maths laid inside it: the
 * fixed colour, rising or falling by level, taken from the picture, so a
 * black rectangle grows and fills the 256 x 224. On a larger screen it
 * would stop at a 4:3 area. The wipe out of the screen (state $0A) is drawn
 * here as the rows' rectangles (one for each run of rows with the same
 * edges: the rounded corners are rows a few columns apart): inside the box
 * it grew from at the original's place; beyond it, stretched so the
 * original's last columns and rows reach the screen's edges, so it grows on
 * from the box without a jump and at the full size covers the whole screen,
 * at any size and aspect. The screen takes the level from everything inside
 * it (picture.c course_screen_draw).
 *
 * The race's bands (WindowBandsAnimate's openings and closings, setup 8)
 * are window 1 shaped over the 3D's view, every layer kept out inside it.
 * In the whole window the view is the whole window, so the bands' rows are
 * the view's rectangle (columns 24 to 232, lines 32 to 160) stretched over
 * the screen: closed, they cover all of it. The results' page draws them as
 * black rectangles over everything; the one-player race's window still lays
 * them as the engine's overlays (bands_overlay).
 */
#include <math.h>

#include "video/screen_2d.h"
#include "video/video.h"

typedef struct { int line0, line1; int32_t left, right; } Run;     /* rows line0 to line1 - 1 */

/* the runs of rows with the same edges, rows covering nothing left out; more than `max`, their bounds */
static int runs_of(const int32_t left[224], const int32_t right[224], Run *runs, int max)
{
    int n = 0, line, k;

    for (line = 0; line < 224; line++) {
        if (left[line] > right[line])
            continue;
        if (n && runs[n - 1].line1 == line && runs[n - 1].left == left[line] && runs[n - 1].right == right[line]) {
            runs[n - 1].line1 = line + 1;
            continue;
        }
        runs[n].line0 = line;
        runs[n].line1 = line + 1;
        runs[n].left = left[line];
        runs[n].right = right[line];
        n++;
    }
    if (n > max) {
        Run box = runs[0];

        for (k = 1; k < n; k++) {
            if (runs[k].left < box.left)
                box.left = runs[k].left;
            if (runs[k].right > box.right)
                box.right = runs[k].right;
            box.line1 = runs[k].line1;
        }
        runs[0] = box;
        n = 1;
    }
    return n;
}

/* ---- the course screen's wipe ---- */

static struct { int taken; float left, right, top, bottom; } start;  /* the box the wipe grew from */

/* One edge, an original column or row c, to the screen's: between the
   start box's lo and hi at the original's place (origin + c); from the
   original's least (cmin) to lo, and from hi to its most (cmax), stretched
   over what lies between the box and the screen's edge (0 and size). */
static float stretch(float c, float lo, float hi, float cmin, float cmax, float origin, float size)
{
    if (c <= cmin)
        return 0.0f;
    if (c >= cmax)
        return size;
    if (c < lo)
        return (origin + lo) * (c - cmin) / (lo - cmin);
    if (c > hi)
        return origin + hi + (size - origin - hi) * (c - hi) / (cmax - hi);
    return origin + c;
}

void course_wipe_forget(void)
{
    start.taken = 0;
}

int course_wipe_boxes(const int32_t left[224], const int32_t right[224], Box *out, int max)
{
    const ScreenShape *sh = screen_shape();
    Run runs[224];
    int n = runs_of(left, right, runs, max), k;

    /* the rectangle's bounds when the wipe began (the records' box it grows
       from), kept until the wipe is over */
    if (n && !start.taken) {
        start.left = (float)runs[0].left;
        start.right = (float)runs[0].right + 1.0f;
        for (k = 1; k < n; k++) {
            if ((float)runs[k].left < start.left)
                start.left = (float)runs[k].left;
            if ((float)runs[k].right + 1.0f > start.right)
                start.right = (float)runs[k].right + 1.0f;
        }
        start.top = (float)runs[0].line0;
        start.bottom = (float)runs[n - 1].line1;
        start.taken = 1;
    }
    for (k = 0; k < n; k++) {
        out[k].x0 = (int)roundf(stretch((float)runs[k].left, start.left, start.right, 1.0f, 255.0f, (float)sh->origin_x,
                                        (float)sh->width));
        out[k].x1 = (int)roundf(stretch((float)runs[k].right + 1.0f, start.left, start.right, 1.0f, 255.0f,
                                        (float)sh->origin_x, (float)sh->width));
        out[k].y0 = (int)roundf(stretch((float)runs[k].line0, start.top, start.bottom, 0.0f, 224.0f, (float)sh->origin_y,
                                        (float)sh->height));
        out[k].y1 = (int)roundf(stretch((float)runs[k].line1, start.top, start.bottom, 0.0f, 224.0f, (float)sh->origin_y,
                                        (float)sh->height));
    }
    return n;
}

/* ---- the race's bands over the whole window ----

   Jeff, 2026-11-17, on the results screen made full-window: "the black
   'load in' transition on it should be properly covering the full window,
   just like we updated the other black 'transition' animation on other menu
   screens to do so. Rebuild it from scratch if necessary". */
enum { VIEW_LEFT = 24, VIEW_RIGHT = 232, VIEW_TOP = 32, VIEW_BOTTOM = 160 };

static float view_to(float c, float lo, float hi, float size)
{
    float t = (c - lo) / (hi - lo);

    return roundf((t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t) * size);
}

/* the bands' rectangles over a size_w x size_h screen */
static int bands_in(const int32_t left[224], const int32_t right[224], Box *out, int max, float size_w, float size_h)
{
    Run runs[224];
    int n = runs_of(left, right, runs, max), k;

    for (k = 0; k < n; k++) {
        out[k].x0 = (int)view_to((float)runs[k].left, VIEW_LEFT, VIEW_RIGHT, size_w);
        out[k].x1 = (int)view_to((float)runs[k].right + 1.0f, VIEW_LEFT, VIEW_RIGHT, size_w);
        out[k].y0 = (int)view_to((float)runs[k].line0, VIEW_TOP, VIEW_BOTTOM, size_h);
        out[k].y1 = (int)view_to((float)runs[k].line1, VIEW_TOP, VIEW_BOTTOM, size_h);
    }
    return n;
}

int bands_boxes(const int32_t left[224], const int32_t right[224], Box *out, int max)
{
    const ScreenShape *sh = screen_shape();

    return bands_in(left, right, out, max, (float)sh->width, (float)sh->height);
}

/* the one-player race's window: the bands as the engine's overlays */
enum { BANDS_FIRST = 9, BANDS_IDS = 3 };     /* the overlays after the touch controls' (0-3) and the FPS counter's (4-8) */

static nshvc_image black;
static int bands_shown;

void bands_overlay_off(void)
{
    nshvc_image none = { 0 };
    uint32_t id;

    if (!bands_shown)
        return;
    for (id = BANDS_FIRST; id < BANDS_FIRST + BANDS_IDS; id++)
        nshvc_overlay_set(id, none, NULL, 0);
    bands_shown = 0;
}

void bands_overlay(const int32_t left[224], const int32_t right[224])
{
    float window_w, window_h;
    Box boxes[BANDS_IDS];
    int n, k;

    screen_window(&window_w, &window_h);
    if (window_w <= 0.0f || window_h <= 0.0f) {
        bands_overlay_off();
        return;
    }
    if (!black.id) {
        uint32_t texels[4] = { 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u };

        black = nshvc_image_create(2, 2, NSHVC_IMAGE_RGBA);
        if (black.id)
            nshvc_image_write(black, texels);
    }
    n = bands_in(left, right, boxes, BANDS_IDS, window_w, window_h);
    for (k = 0; k < BANDS_IDS; k++) {
        nshvc_image none = { 0 };
        float c[6];

        if (k >= n) {
            nshvc_overlay_set((uint32_t)(BANDS_FIRST + k), none, NULL, 0);
            continue;
        }
        c[0] = (float)boxes[k].x0, c[1] = (float)boxes[k].y0, c[2] = (float)boxes[k].x1, c[3] = (float)boxes[k].y0;
        c[4] = (float)boxes[k].x0, c[5] = (float)boxes[k].y1;
        nshvc_overlay_set((uint32_t)(BANDS_FIRST + k), black, c, 1.0f);
    }
    bands_shown = 1;
}
