/*
 * between.c: the 2D drawn between updates (between.h).
 *
 * At the start of each update the world the update before left is kept:
 * pic, and the rest video reads while it draws (g, windows, palettes,
 * gradient); the art and maps that update wrote are written then, not
 * while it ran. A picture during the update shows that kept world, with
 * its moving parts eased towards the newest by `between`.
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "nshvc/nshvc.h"
#include "race/race.h"
#include "system/state.h"
#include "video/between.h"
#include "video/race_hud.h"
#include "video/video.h"

enum {
    SCROLL_FAR = 64,                    /* a layer scrolled further: set anew */
};

/* ---- places between two updates ---- */

int32_t tween_position(int32_t was, int32_t now, float between, int32_t far)
{
    int32_t d = now - was;

    if (d > far || d < -far)
        return between < 1.0f ? was : now;
    return was + (int32_t)lrintf((float)d * between);
}

int32_t tween_wrapped(int32_t was, int32_t now, float between, int32_t far, int32_t period)
{
    int64_t d = ((int64_t)now - was) % period;

    if (d < 0)
        d += period;
    if (d >= period / 2)
        d -= period;
    if (d > far || d < -far)
        return between < 1.0f ? was : now;
    return tween_position(now - (int32_t)d, now, between, far);
}

/* A scroll's ease: the shorter way round 1024 (the scroll registers'
   reach), or round 256 for a value kept in a byte; a jump past both is set
   anew at the newest update. */
static int32_t scroll_tween(int32_t was, int32_t now, float between)
{
    static const int32_t period[2] = { 1024, 256 };
    int k;

    for (k = 0; k < 2; k++) {
        int64_t d = ((int64_t)now - was) % period[k];

        if (d < 0)
            d += period[k];
        if (d >= period[k] / 2)
            d -= period[k];
        if (d <= SCROLL_FAR && d >= -SCROLL_FAR)
            return tween_position(now - (int32_t)d, now, between, SCROLL_FAR);
    }
    return between < 1.0f ? was : now;
}

static int32_t value_tween(int32_t was, int32_t now, float t, int32_t far, int32_t period)
{
    if (period == TWEEN_SCROLL)
        return scroll_tween(was, now, t);
    return period > 0 ? tween_wrapped(was, now, t, far, period) : tween_position(was, now, t, far);
}

void tween_lines(int32_t *values, const int32_t *now, int n, int32_t far, int32_t period)
{
    float t = video_between();
    int i;

    if (t >= 1.0f) {
        memcpy(values, now, (size_t)n * sizeof values[0]);
        return;
    }
    for (i = 0; i < n; i++)
        values[i] = value_tween(values[i], now[i], t, far, period);
}

/* ---- the resource writes of an update, run at the next update's start ---- */

enum { WRITE_ART, WRITE_PICTURE, WRITE_COPY, WRITE_FILL };

typedef struct {
    int kind;
    uint32_t bytes;                     /* the data's (a fill's: the bytes it fills) */
    uint32_t carried;                   /* the data that follows */
    union {
        struct { ArtImage *to; const ArtImage *from; uint32_t first, from_first, count; } art;
        struct { ArtPicture *to; const ArtImage *art; int colours, x, y, w, h; } picture;
        struct { void *to; uint8_t byte; } copy;
    } u;
} Write;

static uint8_t *queue;
static size_t queue_used, queue_size;
static int deferring;

static size_t write_room(uint32_t carried)
{
    return (sizeof(Write) + carried + 15u) & ~(size_t)15u;
}

static void queue_add(const Write *w, const void *data)
{
    size_t room = write_room(w->carried);

    if (queue_used + room > queue_size) {
        size_t size = queue_size ? queue_size : (size_t)1 << 16;
        uint8_t *bigger;

        while (queue_used + room > size)
            size *= 2;
        bigger = (uint8_t *)realloc(queue, size);
        if (!bigger)
            abort();                    /* no memory left for the game's own writes */
        queue = bigger;
        queue_size = size;
    }
    memcpy(queue + queue_used, w, sizeof *w);
    if (w->carried)
        memcpy(queue + queue_used + sizeof *w, data, w->carried);
    queue_used += room;
}

static void queue_run(void)
{
    size_t at = 0;

    while (at < queue_used) {
        Write w;
        const uint8_t *data = queue + at + sizeof w;

        memcpy(&w, queue + at, sizeof w);
        switch (w.kind) {
        case WRITE_ART:
            art_copy(w.u.art.to, w.u.art.first, w.u.art.from, w.u.art.from_first, w.u.art.count);
            break;
        case WRITE_PICTURE:
            art_compose(w.u.picture.to, w.u.picture.art, w.u.picture.colours, w.u.picture.x, w.u.picture.y, w.u.picture.w,
                        w.u.picture.h, (const uint16_t *)(const void *)data);
            break;
        case WRITE_COPY:
            memcpy(w.u.copy.to, data, w.bytes);
            break;
        default:
            memset(w.u.copy.to, w.u.copy.byte, w.bytes);
            break;
        }
        at += write_room(w.carried);
    }
    queue_used = 0;
}

int video_deferring(void)
{
    return deferring;
}

void video_art_copy(ArtImage *to, unsigned first, const ArtImage *from, unsigned from_first, unsigned count)
{
    Write w;

    if (!deferring) {
        art_copy(to, first, from, from_first, count);
        return;
    }
    memset(&w, 0, sizeof w);
    w.kind = WRITE_ART;
    w.u.art.to = to;
    w.u.art.from = from;
    w.u.art.first = first;
    w.u.art.from_first = from_first;
    w.u.art.count = count;
    queue_add(&w, NULL);
}

void video_picture_write(ArtPicture *to, const ArtImage *art, int colours, int x, int y, int w, int h, const uint16_t *words)
{
    Write q;

    if (!deferring) {
        art_compose(to, art, colours, x, y, w, h, words);
        return;
    }
    memset(&q, 0, sizeof q);
    q.kind = WRITE_PICTURE;
    q.bytes = q.carried = (uint32_t)(w * h) * 2u;
    q.u.picture.to = to;
    q.u.picture.art = art;
    q.u.picture.colours = colours;
    q.u.picture.x = x;
    q.u.picture.y = y;
    q.u.picture.w = w;
    q.u.picture.h = h;
    queue_add(&q, words);
}

void video_copy(void *to, const void *from, uint32_t bytes)
{
    Write w;

    if (!deferring) {
        memmove(to, from, bytes);
        return;
    }
    memset(&w, 0, sizeof w);
    w.kind = WRITE_COPY;
    w.bytes = w.carried = bytes;
    w.u.copy.to = to;
    queue_add(&w, from);
}

void video_fill(void *to, uint8_t byte, uint32_t bytes)
{
    Write w;

    if (!deferring) {
        memset(to, byte, bytes);
        return;
    }
    memset(&w, 0, sizeof w);
    w.kind = WRITE_FILL;
    w.bytes = bytes;
    w.carried = 0;
    w.u.copy.to = to;
    w.u.copy.byte = byte;
    queue_add(&w, NULL);
}

/* ---- the world an update left ---- */

static struct {
    Picture pic;
    Game g;
    Windows windows;
    Palettes palettes;
    Gradient gradient;
} was, game;                            /* the update before's; the game's own while a picture draws */
static int have_was, drawing, eased, colours_in, world_in;
static float between_now = 1.0f;
static void (*menu_ease)(Picture *, float), (*menu_ease_was)(Picture *, float);

void video_update_begin(void)
{
    queue_run();                        /* the update before's writes: this update's pictures show them */
    was.pic = pic;
    was.g = g;
    was.windows = windows;
    was.palettes = palettes;
    was.gradient = gradient;
    have_was = 1;
    deferring = 1;
}

void video_update_end(void)
{
    deferring = 0;
    if (!pic.race.on)
        race_hud_step_end();            /* forgets its steps off the race */
    else if (race_step_updated())
        race_hud_step_end();
}

float video_between(void)
{
    return drawing ? between_now : 1.0f;
}

int video_between_drawing(void)
{
    return drawing;
}

int video_between_eased(void)
{
    return drawing && eased;
}

const Picture *video_between_newest(void)
{
    return drawing ? &game.pic : &pic;
}

void video_between_menu_set(void (*ease)(Picture *shown, float between))
{
    menu_ease = ease;
}

void video_between_menu_was_set(void (*ease)(Picture *shown, float between))
{
    menu_ease_was = ease;
}

int video_between_menus_whole(void)
{
    return menu_ease_was != NULL;
}

/* the same screen: the race's kind, split and course screen unchanged */
static int same_screen(const Picture *a, const Picture *b)
{
    return a->race.on == b->race.on && a->race.split == b->race.split && a->race.course_screen == b->race.course_screen;
}

/* The race's screens: the update before's picture `p`, its two halves'
   scrolls towards the newest `now` (a finished player's sliding panel; the
   hills between steps take the 3D's angles instead, race_two_player_list). */
static void race_ease(Picture *p, const Picture *now, float t)
{
    int i;

    for (i = 0; i < 2; i++)
        if (p->race.panel[i] == now->race.panel[i]) {
            p->race.backdrop_x[i] = scroll_tween(p->race.backdrop_x[i], now->race.backdrop_x[i], t);
            p->race.backdrop_y[i] = scroll_tween(p->race.backdrop_y[i], now->race.backdrop_y[i], t);
        }
}

void video_between_begin(float between)
{
    between_now = between < 0.0f ? 0.0f : between > 1.0f ? 1.0f : between;
    game.pic = pic;
    drawing = 1;
    /* a whole frame of the update before: the race's screens, and the
       menus' once they draw them so */
    eased = have_was && between_now < 1.0f && (was.pic.race.on || menu_ease_was);
    video_newest_lines_take();          /* the newest world's moving per-line tables, while it is in */
    if (!eased) {
        queue_run();                    /* the newest picture: its update's writes with it */
        if (!pic.race.on && menu_ease)
            menu_ease(&pic, between_now);
        return;
    }
    /* the update before's colours, gradient and windows for the whole
       picture, the 3D's compose (the ground's colour) too */
    game.windows = windows;
    game.palettes = palettes;
    game.gradient = gradient;
    windows = was.windows;
    palettes = was.palettes;
    gradient = was.gradient;
    colours_in = 1;
    pic = was.pic;
    if (!pic.race.on) {
        menu_ease_was(&pic, between_now);
        return;
    }
    if (same_screen(&pic, &game.pic))
        race_ease(&pic, &game.pic, between_now);
}

/* video_draw: the update before's game state (g) while it draws. Not
   during the 3D's compose: the 3D runs on its own clock from the game's. */
void video_between_world_in(void)
{
    if (!video_between_eased() || world_in)
        return;
    game.g = g;
    g = was.g;
    world_in = 1;
}

void video_between_world_out(void)
{
    if (!world_in)
        return;
    g = game.g;
    world_in = 0;
}

int video_between_world_is_in(void)
{
    return world_in;
}

const Game *video_between_g(void)
{
    return video_between_eased() && !world_in ? &was.g : &g;
}

void video_between_end(void)
{
    if (!drawing)
        return;
    video_between_world_out();
    if (colours_in) {
        windows = game.windows;
        palettes = game.palettes;
        gradient = game.gradient;
        colours_in = 0;
    }
    pic = game.pic;
    drawing = 0;
    eased = 0;
}
