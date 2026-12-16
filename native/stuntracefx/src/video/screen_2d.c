/*
 * screen_2d.c: the 2D kit the non-race screens draw themselves with
 * (screen_2d.h; Jeff, 2026-12-16: the 2D rewrite, "true native end to end").
 *
 * Pictures. A screen's picture (art.h: each pixel its palette entry, in front
 * of the pieces or behind) is made into two RGBA textures, the pixels behind
 * and the pixels in front, made again when the picture or its colours change.
 * A picture wraps round, so it is drawn repeated where its place runs past
 * its edge.
 *
 * Pieces. Each piece is one rectangle of its art, drawn from its place in the
 * pieces' atlas (atlas.h) in its set of 16 colours.
 *
 * Light. Darkening, black and fades are done on each picture's colours by
 * screen_2d.shade; a picture lit by another (the title's art over its glow)
 * is made so once, on the CPU, while the two keep their places.
 */
#include <stdlib.h>
#include <string.h>

#include "nshvc/nshvc.h"
#include "video/art.h"
#include "video/atlas.h"
#include "video/screen_2d.h"


/* ---- colours ---- */

static uint32_t argb5(uint32_t r, uint32_t g, uint32_t b)
{
    return 0xFF000000u | (r << 3 | r >> 2) << 16 | (g << 3 | g >> 2) << 8 | (b << 3 | b >> 2);
}

static uint32_t argb_of(uint16_t bgr15)
{
    return argb5(bgr15 & 31u, (bgr15 >> 5) & 31u, (bgr15 >> 10) & 31u);
}

/* ---- the screens' pictures as textures ---- */

enum { PICS = 32 };

struct MapPicture {
    const ArtPicture *from;
    uint32_t from_serial;
    uint32_t last;                      /* the draw it was last wanted in */
    int w, h;
    const uint16_t *px;                 /* the picture's */
    uint16_t colours[256];
    int has[2];                         /* any pixel behind, in front */
    nshvc_image img[2];
    uint32_t *rgba;
    uint32_t serial;                    /* changes when the textures are made again */
};
typedef struct MapPicture Pic;

static Pic pics[PICS];
static uint32_t draws, made;

/* the picture's textures, made again where it or its colours changed */
static Pic *pic_fit(ArtPicture *from, const uint16_t *colours)
{
    Pic *p = NULL, *old = &pics[0];
    int i;

    art_picture_refresh(from);
    for (i = 0; i < PICS; i++) {
        if (pics[i].from == from) {
            p = &pics[i];
            break;
        }
        if (pics[i].last < old->last)
            old = &pics[i];
    }
    if (!p) {
        p = old;
        if (p->w != from->w || p->h != from->h) {
            free(p->rgba);
            p->rgba = (uint32_t *)malloc((size_t)from->w * (size_t)from->h * sizeof *p->rgba);
            if (!p->rgba)
                abort();
            p->img[0].id = p->img[1].id = 0;    /* a new size: new images */
            p->w = from->w;
            p->h = from->h;
        }
        p->from = from;
        p->serial = 0;
    }
    p->last = draws;
    p->px = from->px;
    if (!p->serial || p->from_serial != from->serial || memcmp(p->colours, colours, sizeof p->colours)) {
        uint32_t lut[256];
        size_t n = (size_t)p->w * (size_t)p->h, k;
        int h;

        p->from_serial = from->serial;
        memcpy(p->colours, colours, sizeof p->colours);
        for (k = 0; k < 256; k++)
            lut[k] = argb_of(colours[k]);
        for (h = 0; h < 2; h++) {
            int any = 0;

            for (k = 0; k < n; k++) {
                uint16_t v = p->px[k];
                int in = (v & PICTURE_OPAQUE) && ((v & PICTURE_FRONT) != 0) == h;

                p->rgba[k] = in ? lut[v & 0xFF] : 0;
                any |= in;
            }
            p->has[h] = any;
            if (any) {
                if (!p->img[h].id)
                    p->img[h] = nshvc_image_create((uint32_t)p->w, (uint32_t)p->h, NSHVC_IMAGE_RGBA);
                nshvc_image_write(p->img[h], p->rgba);
            }
        }
        p->serial = ++made;
    }
    return p;
}

/* ---- a picture lit by the one under it (the colour maths with another layer) ---- */

typedef struct { int subtract, half; uint16_t fixed_bgr15; } LitHow;

typedef struct {
    int made;
    const Pic *main, *sub;
    uint32_t main_serial, sub_serial;
    int dx, dy, subtract, half;
    uint16_t fixed;
    nshvc_image img[2];
    int w, h;
    uint32_t *rgba;
} Lit;

static Lit lit;

static int mod(int a, int m)
{
    int r = a % m;

    return r < 0 ? r + m : r;
}

/* main's pixels with the sub's (at main's place + dx, dy) added or taken away; where the sub has none, the
   fixed colour, not halved */
static const Lit *lit_fit(const Pic *main, const Pic *sub, int dx, int dy, const LitHow *b)
{
    int h, x, y;

    if (lit.made && lit.main == main && lit.sub == sub && lit.main_serial == main->serial && lit.sub_serial == sub->serial &&
        lit.dx == dx && lit.dy == dy && lit.subtract == b->subtract && lit.half == b->half && lit.fixed == b->fixed_bgr15)
        return &lit;
    if (lit.w != main->w || lit.h != main->h) {
        free(lit.rgba);
        lit.rgba = (uint32_t *)malloc((size_t)main->w * (size_t)main->h * sizeof *lit.rgba);
        if (!lit.rgba)
            abort();
        lit.img[0].id = lit.img[1].id = 0;
        lit.w = main->w;
        lit.h = main->h;
    }
    for (h = 0; h < 2; h++) {
        if (!main->has[h])
            continue;
        for (y = 0; y < main->h; y++)
            for (x = 0; x < main->w; x++) {
                uint16_t v = main->px[(size_t)y * (size_t)main->w + (size_t)x], s;
                uint16_t c, o;
                int r, g, bl, orr, og, ob, halve = b->half;

                if (!(v & PICTURE_OPAQUE) || ((v & PICTURE_FRONT) != 0) != h) {
                    lit.rgba[(size_t)y * (size_t)main->w + (size_t)x] = 0;
                    continue;
                }
                c = main->colours[v & 0xFF];
                s = sub->px[(size_t)mod(y + dy, sub->h) * (size_t)sub->w + (size_t)mod(x + dx, sub->w)];
                if (s & PICTURE_OPAQUE) {
                    o = sub->colours[s & 0xFF];
                } else {
                    o = b->fixed_bgr15;
                    halve = 0;
                }
                r = c & 31;
                g = (c >> 5) & 31;
                bl = (c >> 10) & 31;
                orr = o & 31;
                og = (o >> 5) & 31;
                ob = (o >> 10) & 31;
                if (b->subtract) {
                    r = r > orr ? r - orr : 0;
                    g = g > og ? g - og : 0;
                    bl = bl > ob ? bl - ob : 0;
                } else {
                    r += orr;
                    g += og;
                    bl += ob;
                }
                if (halve) {
                    r >>= 1;
                    g >>= 1;
                    bl >>= 1;
                }
                lit.rgba[(size_t)y * (size_t)main->w + (size_t)x] =
                    argb5((uint32_t)(r > 31 ? 31 : r), (uint32_t)(g > 31 ? 31 : g), (uint32_t)(bl > 31 ? 31 : bl));
            }
        if (!lit.img[h].id)
            lit.img[h] = nshvc_image_create((uint32_t)lit.w, (uint32_t)lit.h, NSHVC_IMAGE_RGBA);
        nshvc_image_write(lit.img[h], lit.rgba);
    }
    lit.made = 1;
    lit.main = main;
    lit.sub = sub;
    lit.main_serial = main->serial;
    lit.sub_serial = sub->serial;
    lit.dx = dx;
    lit.dy = dy;
    lit.subtract = b->subtract;
    lit.half = b->half;
    lit.fixed = b->fixed_bgr15;
    return &lit;
}

/* ---- the list, its quads gathered by picture and light ---- */

static nshvc_draw_list list;
static nshvc_shader shader;
static nshvc_vertex pending[6 * 2048];
static uint32_t pending_count;
static nshvc_material pending_m;

static void flush(void)
{
    if (pending_count)
        nshvc_draw_tris(list, pending, pending_count, &pending_m);
    pending_count = 0;
}

/* what: screen_2d.shade's bits; 0 at full brightness: the image as it is */
static void quad(nshvc_image image, int what, uint16_t fixed, int bright, float x0, float y0, float x1, float y1,
                 float u0, float v0, float u1, float v1, uint32_t colour)
{
    nshvc_material m;
    nshvc_vertex *q;

    memset(&m, 0, sizeof m);
    m.image = image;
    if (image.id && (what || bright < 15)) {
        m.shader = shader;
        m.inputs[0] = (float)what;
        m.inputs[1] = (float)fixed;
        m.inputs[2] = (float)bright;
    }
    if (pending_count && (memcmp(&m, &pending_m, sizeof m) || pending_count + 6 > sizeof pending / sizeof pending[0]))
        flush();
    pending_m = m;
    q = &pending[pending_count];
    pending_count += 6;
    memset(q, 0, 6 * sizeof *q);
    q[0].x = x0; q[0].y = y0; q[0].u = u0; q[0].v = v0;
    q[1].x = x1; q[1].y = y0; q[1].u = u1; q[1].v = v0;
    q[2].x = x1; q[2].y = y1; q[2].u = u1; q[2].v = v1;
    q[3] = q[0];
    q[4] = q[2];
    q[5].x = x0; q[5].y = y1; q[5].u = u0; q[5].v = v1;
    for (int i = 0; i < 6; i++)
        q[i].colour = colour;
}

/* a picture w x h, wrapping, over the screen's x0..x1, y0..y1: screen (x, y) shows its pixel (x + ox, y + oy),
   rows folded into ylo .. ylo + period */
static void wrapped(nshvc_image image, int what, uint16_t fixed, int bright, int w, int ylo, int period, int x0, int y0, int x1,
                    int y1, int ox, int oy)
{
    int y, x;

    for (y = y0; y < y1;) {
        int my = mod(y + oy, period), hy = period - my < y1 - y ? period - my : y1 - y;

        for (x = x0; x < x1;) {
            int mx = mod(x + ox, w), wx = w - mx < x1 - x ? w - mx : x1 - x;

            quad(image, what, fixed, bright, (float)x, (float)y, (float)(x + wx), (float)(y + hy), (float)mx, (float)(ylo + my),
                 (float)(mx + wx), (float)(ylo + my + hy), 1);
            x += wx;
        }
        y += hy;
    }
}

/* ---- the picture being drawn ---- */

static struct {
    const ScreenShape *sh;
    int fade;
    const uint16_t *colours;
} now;

void s2d_begin(const ScreenShape *sh, int fade, const uint16_t *colours)
{
    draws++;
    if (!list.id) {
        list = nshvc_draw_list_create();
        shader = nshvc_shader_load("screen_2d");
    }
    now.sh = sh;
    now.fade = fade < 0 ? 0 : fade > 15 ? 15 : fade;
    now.colours = colours;
    nshvc_draw_list_clear(list, (uint32_t)sh->width, (uint32_t)sh->height);
}

nshvc_draw_list s2d_end(void)
{
    flush();
    atlas_flush();
    return list;
}

Box s2d_whole(void)
{
    Box b = { 0, 0, now.sh->width, now.sh->height };

    return b;
}

Box s2d_original(void)
{
    Box b = { now.sh->origin_x, now.sh->origin_y, now.sh->origin_x + 256, now.sh->origin_y + 224 };

    return b;
}

Box s2d_cut(Box a, Box b)
{
    Box c;

    c.x0 = a.x0 > b.x0 ? a.x0 : b.x0;
    c.y0 = a.y0 > b.y0 ? a.y0 : b.y0;
    c.x1 = a.x1 < b.x1 ? a.x1 : b.x1;
    c.y1 = a.y1 < b.y1 ? a.y1 : b.y1;
    if (c.x1 < c.x0)
        c.x1 = c.x0;
    if (c.y1 < c.y0)
        c.y1 = c.y0;
    return c;
}

static int empty(Box b) { return b.x0 >= b.x1 || b.y0 >= b.y1; }

Box s2d_rows(int v0, int v1)
{
    Box b;

    b.x0 = 0;
    b.x1 = now.sh->width;
    b.y0 = v0 <= 0 ? 0 : now.sh->origin_y + v0;
    b.y1 = v1 >= 224 ? now.sh->height : now.sh->origin_y + v1;
    return b;
}

Box s2d_columns(Box rows, int c0, int c1)
{
    rows.x0 = c0 <= 0 ? 0 : now.sh->origin_x + c0;
    rows.x1 = c1 >= 255 ? now.sh->width : now.sh->origin_x + c1 + 1;
    if (rows.x1 < rows.x0)
        rows.x1 = rows.x0;
    return rows;
}

/* a colour in the light and the fade, as the shader makes it */
static uint32_t lit_colour(uint16_t c, Light l)
{
    int r = c & 31, g = (c >> 5) & 31, b = (c >> 10) & 31;

    if (l.how & LIGHT_BLACK)
        r = g = b = 0;
    if (l.how & 1) {
        int tr = l.tint & 31, tg = (l.tint >> 5) & 31, tb = (l.tint >> 10) & 31;

        if (l.how & 2) {
            r = r > tr ? r - tr : 0;
            g = g > tg ? g - tg : 0;
            b = b > tb ? b - tb : 0;
        } else {
            r += tr;
            g += tg;
            b += tb;
        }
        if ((l.how & LIGHT_HALF) && !(l.how & LIGHT_BLACK)) {
            r >>= 1;
            g >>= 1;
            b >>= 1;
        }
        r = r > 31 ? 31 : r;
        g = g > 31 ? 31 : g;
        b = b > 31 ? 31 : b;
    }
    if (now.fade < 15) {
        r = ((r * now.fade + 7) * 4370) >> 16;
        g = ((g * now.fade + 7) * 4370) >> 16;
        b = ((b * now.fade + 7) * 4370) >> 16;
    }
    return argb5((uint32_t)r, (uint32_t)g, (uint32_t)b);
}

void s2d_fill(Box b, uint16_t colour, Light l)
{
    if (empty(b))
        return;
    quad((nshvc_image){ 0 }, 0, 0, 15, (float)b.x0, (float)b.y0, (float)b.x1, (float)b.y1, 0, 0, 0, 0, lit_colour(colour, l));
}

MapPicture *s2d_map(ArtPicture *picture)
{
    return pic_fit(picture, now.colours);
}

void s2d_map_draw(MapPicture *mp, int front, Box b, int x, int y, Light l)
{
    Pic *p = mp;

    if (!p || empty(b) || !p->has[front] || !p->img[front].id)
        return;
    wrapped(p->img[front], l.how, l.tint, now.fade, p->w, 0, p->h, b.x0, b.y0, b.x1, b.y1, x - now.sh->origin_x,
            y - now.sh->origin_y);
}

void s2d_map_lit_draw(MapPicture *mp, MapPicture *byp, int front, Box b, int x, int y, int bx, int by_y, Light l)
{
    Pic *p = mp, *s = byp;
    LitHow how;
    const Lit *lt;

    if (!p || !s) {
        s2d_map_draw(mp, front, b, x, y, (Light){ 0, 0 });
        return;
    }
    if (empty(b) || !p->has[front])
        return;
    how.subtract = (l.how & 2) != 0;
    how.half = (l.how & LIGHT_HALF) != 0;
    how.fixed_bgr15 = l.tint;
    lt = lit_fit(p, s, bx - x, by_y - y, &how);
    if (!lt->img[front].id)
        return;
    wrapped(lt->img[front], 0, 0, now.fade, p->w, 0, p->h, b.x0, b.y0, b.x1, b.y1, x - now.sh->origin_x,
            y - now.sh->origin_y);
}

void s2d_granite_draw(MapPicture *mp, MapPicture *byp, int front, Box b, int x, int y, int bx, int by_y, Light l)
{
    Pic *p = mp, *s = byp;
    Box o = s2d_cut(b, s2d_original());
    int mx = x - now.sh->origin_x, my = y - now.sh->origin_y, how = l.how;
    nshvc_image img;

    if (!p || empty(b) || !p->has[front] || !p->img[front].id)
        return;
    img = p->img[front];
    if (s) {
        LitHow lh;
        const Lit *lt;

        lh.subtract = (l.how & 2) != 0;
        lh.half = (l.how & LIGHT_HALF) != 0;
        lh.fixed_bgr15 = l.tint;
        lt = lit_fit(p, s, bx - x, by_y - y, &lh);
        if (!lt->img[front].id)
            return;
        img = lt->img[front];
        how = 0;
    }
    if (empty(o)) {
        wrapped(img, how, l.tint, now.fade, p->w, p->h - 32, 32, b.x0, b.y0, b.x1, b.y1, mx, my);
        return;
    }
    wrapped(img, how, l.tint, now.fade, p->w, 0, p->h, o.x0, o.y0, o.x1, o.y1, mx, my);
    if (b.y0 < o.y0)
        wrapped(img, how, l.tint, now.fade, p->w, p->h - 32, 32, b.x0, b.y0, b.x1, o.y0, mx, my);
    if (o.y1 < b.y1)
        wrapped(img, how, l.tint, now.fade, p->w, p->h - 32, 32, b.x0, o.y1, b.x1, b.y1, mx, my);
    if (b.x0 < o.x0)
        wrapped(img, how, l.tint, now.fade, p->w, p->h - 32, 32, b.x0, o.y0, o.x0, o.y1, mx, my);
    if (o.x1 < b.x1)
        wrapped(img, how, l.tint, now.fade, p->w, p->h - 32, 32, o.x1, o.y0, b.x1, o.y1, mx, my);
}

/* A list drawn into an image is drawn at the window's own pixels, not the screen's (a 256-line screen stretched over
   the window): the image is the screen's size times the window's pixels to a screen pixel, rounded up (at most 8). */
static nshvc_image list_images[3];
static int list_w[3], list_h[3], list_k[3];

static int window_texels(void)
{
    nshvc_display d = nshvc_display_info();
    int kw = now.sh->width > 0 ? (d.width + now.sh->width - 1) / now.sh->width : 1;
    int kh = now.sh->height > 0 ? (d.height + now.sh->height - 1) / now.sh->height : 1;
    int k = kw > kh ? kw : kh;

    return k < 1 ? 1 : k > 8 ? 8 : k;
}

nshvc_image s2d_list_image(int k, nshvc_draw_list d)
{
    int t;

    if (k < 0 || k > 2 || !d.id)
        return (nshvc_image){ 0 };
    t = window_texels();
    if (!list_images[k].id || list_w[k] != now.sh->width || list_h[k] != now.sh->height || list_k[k] != t) {
        list_images[k] = nshvc_image_create((uint32_t)(now.sh->width * t), (uint32_t)(now.sh->height * t), NSHVC_IMAGE_RGBA);
        list_w[k] = now.sh->width;
        list_h[k] = now.sh->height;
        list_k[k] = t;
    }
    atlas_flush();
    nshvc_draw_list_to_image(d, list_images[k]);
    return list_images[k];
}

/* texels to a screen pixel: a list's image's own, else 1 */
static float image_texels(nshvc_image image)
{
    for (int k = 0; k < 3; k++)
        if (list_images[k].id && list_images[k].id == image.id)
            return (float)list_k[k];
    return 1;
}

void s2d_image_draw(nshvc_image image, Box b, Light l)
{
    float t;

    if (!image.id || empty(b))
        return;
    t = image_texels(image);
    quad(image, l.how, l.tint, now.fade, (float)b.x0, (float)b.y0, (float)b.x1, (float)b.y1, t * (float)b.x0, t * (float)b.y0,
         t * (float)b.x1, t * (float)b.y1, 1);
}

void s2d_pieces(const Pieces *ps, int depth, Box b, Light l)
{
    int sp, ox = now.sh->origin_x, oy = now.sh->origin_y;

    if (!ps || !ps->count || empty(b))
        return;
    for (sp = (int)(ps->count > PIECES_MAX ? PIECES_MAX : ps->count) - 1; sp >= 0; sp--) {
        const Piece *pc = &ps->p[sp];
        int size = pc->size, sx0 = pc->x + ox, sy0 = pc->y + oy, what, u, v;
        int qx0 = sx0 > b.x0 ? sx0 : b.x0, qx1 = sx0 + size < b.x1 ? sx0 + size : b.x1;
        int qy0 = sy0 > b.y0 ? sy0 : b.y0, qy1 = sy0 + size < b.y1 ? sy0 + size : b.y1;
        float u0, u1, v0, v1;

        if ((depth >= 0 && pc->depth != depth) || pc->colours > 7 || !pc->art || qx0 >= qx1 || qy0 >= qy1)
            continue;
        what = (l.how & LIGHT_BLACK) | (pc->colours >= 4 ? (l.how & 7) : 0);
        atlas_place(pc->art, pc->sx, pc->sy, size, (int)pc->colours, &now.colours[128 + 16 * pc->colours], &u, &v);
        u0 = (float)(u + (pc->hflip ? sx0 + size - qx0 : qx0 - sx0));
        u1 = (float)(u + (pc->hflip ? sx0 + size - qx1 : qx1 - sx0));
        v0 = (float)(v + (pc->vflip ? sy0 + size - qy0 : qy0 - sy0));
        v1 = (float)(v + (pc->vflip ? sy0 + size - qy1 : qy1 - sy0));
        quad(atlas_texture(), what, l.tint, now.fade, (float)qx0, (float)qy0, (float)qx1, (float)qy1, u0, v0, u1, v1, 1);
    }
}

void shape_add(Shape *s, Box b)
{
    if (s->n < SHAPE_RUNS && !empty(b))
        s->run[s->n++] = b;
}

/* b cut by the shape's runs: each run's rows, inside its columns and either
   side; the rows no run takes, whole. The runs do not share rows. */
void s2d_parts(Box b, const Shape *s, void (*draw)(Box part, int inside, void *ctx), void *ctx)
{
    int ys[2 * SHAPE_RUNS + 2], ny = 0, i, j, k;

    if (empty(b))
        return;
    if (!s || !s->n) {
        draw(b, 0, ctx);
        return;
    }
    ys[ny++] = b.y0;
    ys[ny++] = b.y1;
    for (k = 0; k < s->n; k++) {
        if (s->run[k].y0 > b.y0 && s->run[k].y0 < b.y1)
            ys[ny++] = s->run[k].y0;
        if (s->run[k].y1 > b.y0 && s->run[k].y1 < b.y1)
            ys[ny++] = s->run[k].y1;
    }
    for (i = 1; i < ny; i++)
        for (j = i; j > 0 && ys[j] < ys[j - 1]; j--) {
            int t = ys[j];

            ys[j] = ys[j - 1];
            ys[j - 1] = t;
        }
    for (i = 0; i + 1 < ny; i++) {
        Box band = { b.x0, ys[i], b.x1, ys[i + 1] }, in;
        const Box *run = NULL;

        if (band.y0 >= band.y1)
            continue;
        for (k = 0; k < s->n && !run; k++)
            if (s->run[k].y0 <= band.y0 && band.y1 <= s->run[k].y1)
                run = &s->run[k];
        if (!run) {
            draw(band, 0, ctx);
            continue;
        }
        in = s2d_cut(band, *run);
        if (empty(in)) {
            draw(band, 0, ctx);
            continue;
        }
        if (band.x0 < in.x0)
            draw((Box){ band.x0, band.y0, in.x0, band.y1 }, 0, ctx);
        draw(in, 1, ctx);
        if (in.x1 < band.x1)
            draw((Box){ in.x1, band.y0, band.x1, band.y1 }, 0, ctx);
    }
}
