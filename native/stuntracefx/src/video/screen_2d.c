/*
 * screen_2d.c: the 2D kit the non-race screens draw themselves with
 * (screen_2d.h; Jeff, 2026-12-16: the 2D rewrite, "true native end to end").
 *
 * Pictures. A map and the art it names are made into a picture once, and
 * again only where a cell's word or its character changes (art.c keeps
 * both, each character with a version): each pixel's colour number, and
 * whether its cell is one of the map's cells in front. From those, two RGBA
 * pictures, the cells behind and the cells in front, made again when the
 * colours change. A map wraps round, so a picture is drawn repeated where
 * its place runs past its edge.
 *
 * Pieces. The art the pieces are drawn from is made into a picture for each
 * set of 16 colours, each character in a cell of its own with its edge texels
 * repeated round it (as race_hud.c's), and each piece's characters drawn as
 * rectangles.
 *
 * Light. Darkening, black and fades are done on each picture's colours by
 * screen_2d.shade; a picture lit by another (the title's art over its glow)
 * is made so once, on the CPU, while the two keep their places.
 */
#include <stdlib.h>
#include <string.h>

#include "nshvc/nshvc.h"
#include "video/art.h"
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

/* ---- pictures of maps ---- */

enum { PAL_16, PAL_4, PAL_DIRECT };
enum { PICS = 10, OPAQUE = 0x200, FRONT = 0x100 };

struct MapPicture {
    int used;
    uint32_t last;                      /* the draw it was last wanted in */
    uint32_t tiles_id, map_id;
    int pal_mode, granite;
    int cols, rows, w, h;
    uint16_t *px;                       /* colour number | FRONT | OPAQUE, 0 none */
    uint16_t *cell_word;
    uint32_t *cell_ver;
    int decoded;
    uint16_t colours[256];
    int coloured;
    int has[2];                         /* any pixel behind, in front */
    nshvc_image img[2];
    uint32_t *rgba;
    uint32_t serial;                    /* changes when the pictures are made again */
};
typedef struct MapPicture Pic;

static Pic pics[PICS];
static uint32_t draws;

static void pic_free(Pic *p)
{
    free(p->px);
    free(p->cell_word);
    free(p->cell_ver);
    free(p->rgba);
    /* the engine's images are kept for the next picture of the same size */
    p->px = NULL;
    p->cell_word = NULL;
    p->cell_ver = NULL;
    p->rgba = NULL;
    p->used = 0;
}

/* a character's row of colour numbers, planar */
static void char_row(const uint8_t *c, int bpp, int y, uint8_t out[8])
{
    int x, k;

    for (x = 0; x < 8; x++) {
        int bit = 7 - x, n = 0;

        for (k = 0; k < bpp / 2; k++)
            n |= ((c[16 * k + 2 * y] >> bit) & 1) << (2 * k) | ((c[16 * k + 2 * y + 1] >> bit) & 1) << (2 * k + 1);
        out[x] = (uint8_t)n;
    }
}

/* the granite's cells: tiles $100-$10F in a 4 x 4 repeat (menu_window.c) */
static uint16_t granite_cell(int col, int row)
{
    return (uint16_t)(0x0100 + ((row & 3) << 2) + (col & 3));
}

/* the picture made again where its cells changed; its colours where they did */
static Pic *pic_fit(nshvc_tiles tiles, nshvc_map map, int pal_mode, int granite, const uint16_t *colours)
{
    ArtTiles t;
    ArtMap m;
    Pic *p = NULL;
    int i, r, c, again = 0;

    if (!art_tiles_get(tiles, &t) || !art_map_get(map, &m))
        return NULL;
    for (i = 0; i < PICS; i++)
        if (pics[i].used && pics[i].tiles_id == tiles.id && pics[i].map_id == map.id && pics[i].pal_mode == pal_mode &&
            pics[i].granite == granite) {
            p = &pics[i];
            break;
        }
    if (!p) {
        Pic *old = NULL;

        for (i = 0; i < PICS && !p; i++)
            if (!pics[i].used)
                p = &pics[i];
        for (i = 0; i < PICS && !p; i++)
            if (!old || pics[i].last < old->last)
                old = &pics[i];
        if (!p) {
            p = old;
            pic_free(p);
        }
        p->used = 1;
        p->tiles_id = tiles.id;
        p->map_id = map.id;
        p->pal_mode = pal_mode;
        p->granite = granite;
        p->decoded = p->coloured = 0;
        if (p->cols != (int)m.width || p->rows != (int)m.height) {
            p->img[0].id = p->img[1].id = 0;    /* a new size: new images */
            p->cols = (int)m.width;
            p->rows = (int)m.height;
        }
        p->w = p->cols * 8;
        p->h = p->rows * 8;
        p->px = (uint16_t *)calloc((size_t)p->w * (size_t)p->h, sizeof *p->px);
        p->cell_word = (uint16_t *)calloc((size_t)p->cols * (size_t)p->rows, sizeof *p->cell_word);
        p->cell_ver = (uint32_t *)calloc((size_t)p->cols * (size_t)p->rows, sizeof *p->cell_ver);
        p->rgba = (uint32_t *)malloc((size_t)p->w * (size_t)p->h * sizeof *p->rgba);
        if (!p->px || !p->cell_word || !p->cell_ver || !p->rgba)
            abort();
    }
    p->last = draws;
    for (r = 0; r < p->rows; r++)
        for (c = 0; c < p->cols; c++) {
            size_t at = (size_t)r * (size_t)p->cols + (size_t)c;
            /* the granite page's rows from 28 on were never filled: the granite (menu_window.c) */
            uint16_t word = granite && (r & 31) >= 28 ? granite_cell(c, r) : m.words[at];
            uint32_t n = (word & 0x3FFu) % t.count, ver = t.version[n];
            int pal = (word >> 10) & 7, front = (word >> 13) & 1, hf = (word >> 14) & 1, vf = (word >> 15) & 1, y, x;
            const uint8_t *ch = t.data + (size_t)n * t.bpp * 8u;

            if (p->decoded && p->cell_word[at] == word && p->cell_ver[at] == ver)
                continue;
            p->cell_word[at] = word;
            p->cell_ver[at] = ver;
            again = 1;
            for (y = 0; y < 8; y++) {
                uint8_t row[8];
                uint16_t *out = p->px + (size_t)(r * 8 + y) * (size_t)p->w + (size_t)c * 8;

                char_row(ch, t.bpp, vf ? 7 - y : y, row);
                for (x = 0; x < 8; x++) {
                    int k = row[hf ? 7 - x : x];
                    int entry = pal_mode == PAL_DIRECT ? k : pal_mode == PAL_4 ? 4 * pal + k : 16 * pal + k;

                    out[x] = (uint16_t)(k ? (entry & 0xFF) | OPAQUE | (front ? FRONT : 0) : 0);
                }
            }
        }
    p->decoded = 1;
    if (again || !p->coloured || memcmp(p->colours, colours, sizeof p->colours)) {
        uint32_t lut[256];
        size_t n = (size_t)p->w * (size_t)p->h, k;
        int h;

        memcpy(p->colours, colours, sizeof p->colours);
        for (k = 0; k < 256; k++)
            lut[k] = argb_of(colours[k]);
        for (h = 0; h < 2; h++) {
            int any = 0;

            for (k = 0; k < n; k++) {
                uint16_t v = p->px[k];
                int in = (v & OPAQUE) && ((v & FRONT) != 0) == h;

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
        p->coloured = 1;
        p->serial++;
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

                if (!(v & OPAQUE) || ((v & FRONT) != 0) != h) {
                    lit.rgba[(size_t)y * (size_t)main->w + (size_t)x] = 0;
                    continue;
                }
                c = main->colours[v & 0xFF];
                s = sub->px[(size_t)mod(y + dy, sub->h) * (size_t)sub->w + (size_t)mod(x + dx, sub->w)];
                if (s & OPAQUE) {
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

/* ---- the pieces' art ---- */

enum { CELL = 10, ATLAS_COLS = 16, ATLASES = 4 };

typedef struct {
    uint32_t tiles_id;
    int chars, w, h;
    nshvc_image img[8];
    uint32_t *ver[8];                   /* each character's version as made, per colours */
    uint16_t colours[8][16];
    uint8_t made[8];
    uint32_t last;
    uint32_t checked[8];                /* the draw a colours' picture was last checked in */
    uint32_t *texels;
} Atlas;

static Atlas atlases[ATLASES];

static Atlas *atlas_for(nshvc_tiles set)
{
    ArtTiles t;
    Atlas *a = NULL, *old = NULL;
    int i, p;

    if (!art_tiles_get(set, &t))
        return NULL;
    for (i = 0; i < ATLASES; i++)
        if (atlases[i].tiles_id == set.id) {
            a = &atlases[i];
            break;
        }
    if (!a) {
        for (i = 0; i < ATLASES; i++)
            if (!old || atlases[i].last < old->last)
                old = &atlases[i];
        a = old;
        for (p = 0; p < 8; p++) {
            free(a->ver[p]);
            a->ver[p] = NULL;
            a->made[p] = 0;
        }
        free(a->texels);
        a->tiles_id = set.id;
        a->chars = (int)t.count;
        a->w = ATLAS_COLS * CELL;
        a->h = (a->chars + ATLAS_COLS - 1) / ATLAS_COLS * CELL;
        for (p = 0; p < 8; p++) {
            a->img[p].id = 0;
            a->checked[p] = 0;
        }
        a->texels = (uint32_t *)calloc((size_t)a->w * (size_t)a->h, sizeof *a->texels);
        if (!a->texels)
            abort();
    }
    a->last = draws;
    return a;
}

/* the art in colours p (entries 128 + 16 p on, colour 0 see-through), made again where a character or the
   colours changed */
static nshvc_image atlas_image(Atlas *a, nshvc_tiles set, int p, const uint16_t *palette)
{
    ArtTiles t;
    uint32_t lut[16];
    int n, k, all, changed = 0;

    if (a->checked[p] == draws && a->img[p].id)
        return a->img[p];
    a->checked[p] = draws;
    if (!art_tiles_get(set, &t))
        return (nshvc_image){ 0 };
    if (!a->ver[p]) {
        a->ver[p] = (uint32_t *)calloc((size_t)a->chars, sizeof *a->ver[p]);
        if (!a->ver[p])
            abort();
    }
    all = !a->made[p] || memcmp(a->colours[p], &palette[128 + 16 * p], sizeof a->colours[p]);
    if (all)
        memcpy(a->colours[p], &palette[128 + 16 * p], sizeof a->colours[p]);
    for (k = 0; k < 16; k++)
        lut[k] = k ? argb_of(a->colours[p][k]) : 0;
    /* the one texel buffer is shared by the colours: a picture is made whole when any of it changed */
    for (n = 0; n < a->chars; n++)
        if (all || a->ver[p][n] != t.version[n])
            changed = 1;
    if (!changed && a->img[p].id)
        return a->img[p];
    for (n = 0; n < a->chars; n++) {
        const uint8_t *c = t.data + (size_t)n * t.bpp * 8u;
        uint32_t *cell = &a->texels[(size_t)(n / ATLAS_COLS) * CELL * (size_t)a->w + (size_t)(n % ATLAS_COLS) * CELL];
        int y, x;

        a->ver[p][n] = t.version[n];
        for (y = 0; y < CELL; y++) {
            uint8_t row[8];

            char_row(c, t.bpp, y < 1 ? 0 : y > 8 ? 7 : y - 1, row);
            for (x = 0; x < CELL; x++)
                cell[(size_t)y * (size_t)a->w + (size_t)x] = lut[row[x < 1 ? 0 : x > 8 ? 7 : x - 1] & 15];
        }
    }
    if (!a->img[p].id)
        a->img[p] = nshvc_image_create((uint32_t)a->w, (uint32_t)a->h, NSHVC_IMAGE_RGBA);
    nshvc_image_write(a->img[p], a->texels);
    a->made[p] = 1;
    return a->img[p];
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

MapPicture *s2d_map(nshvc_tiles art, nshvc_map map, int colours, int granite)
{
    return pic_fit(art, map, colours, granite, now.colours);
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

static nshvc_image list_images[3];
static int list_w[3], list_h[3];

nshvc_image s2d_list_image(int k, nshvc_draw_list d)
{
    if (k < 0 || k > 2 || !d.id)
        return (nshvc_image){ 0 };
    if (!list_images[k].id || list_w[k] != now.sh->width || list_h[k] != now.sh->height) {
        list_images[k] = nshvc_image_create((uint32_t)now.sh->width, (uint32_t)now.sh->height, NSHVC_IMAGE_RGBA);
        list_w[k] = now.sh->width;
        list_h[k] = now.sh->height;
    }
    nshvc_draw_list_to_image(d, list_images[k]);
    return list_images[k];
}

void s2d_image_draw(nshvc_image image, Box b, Light l)
{
    if (!image.id || empty(b))
        return;
    quad(image, l.how, l.tint, now.fade, (float)b.x0, (float)b.y0, (float)b.x1, (float)b.y1, (float)b.x0, (float)b.y0,
         (float)b.x1, (float)b.y1, 1);
}

void s2d_pieces(const Pieces *ps, int depth, Box b, Light l)
{
    Atlas *atlas;
    int sp, ox = now.sh->origin_x, oy = now.sh->origin_y;

    if (!ps || !ps->count || empty(b) || !(atlas = atlas_for(ps->art)))
        return;
    for (sp = (int)(ps->count > PIECES_MAX ? PIECES_MAX : ps->count) - 1; sp >= 0; sp--) {
        const Piece *pc = &ps->p[sp];
        int cw = pc->w, chh = pc->h, cx, cy, pw = cw * 8, what;
        nshvc_image img;

        if ((depth >= 0 && pc->depth != depth) || pc->colours > 7)
            continue;
        if (pc->x + ox >= b.x1 || pc->x + ox + pw <= b.x0 || pc->y + oy >= b.y1 || pc->y + oy + chh * 8 <= b.y0)
            continue;
        what = (l.how & LIGHT_BLACK) | (pc->colours >= 4 ? (l.how & 7) : 0);
        img = atlas_image(atlas, ps->art, (int)pc->colours, now.colours);
        if (!img.id)
            continue;
        for (cy = 0; cy < chh; cy++)
            for (cx = 0; cx < cw; cx++) {
                int rx = pc->hflip ? cw - 1 - cx : cx, ry = pc->vflip ? chh - 1 - cy : cy;
                unsigned c = ((unsigned)pc->art & ~0xFFu & 0x7FFu) | (((pc->art & 0xF0u) + (unsigned)ry * 16u) & 0xF0u) |
                             ((pc->art + (unsigned)rx) & 15u);
                int sx0 = pc->x + ox + cx * 8, sy0 = pc->y + oy + cy * 8;
                int qx0 = sx0 > b.x0 ? sx0 : b.x0, qx1 = sx0 + 8 < b.x1 ? sx0 + 8 : b.x1;
                int qy0 = sy0 > b.y0 ? sy0 : b.y0, qy1 = sy0 + 8 < b.y1 ? sy0 + 8 : b.y1;
                float cu, cv, u0, u1, v0, v1;

                if (qx0 >= qx1 || qy0 >= qy1 || (int)c >= atlas->chars)
                    continue;
                cu = (float)((int)(c % ATLAS_COLS) * CELL + 1);
                cv = (float)((int)(c / ATLAS_COLS) * CELL + 1);
                u0 = pc->hflip ? cu + (float)(sx0 + 8 - qx0) : cu + (float)(qx0 - sx0);
                u1 = pc->hflip ? cu + (float)(sx0 + 8 - qx1) : cu + (float)(qx1 - sx0);
                v0 = pc->vflip ? cv + (float)(sy0 + 8 - qy0) : cv + (float)(qy0 - sy0);
                v1 = pc->vflip ? cv + (float)(sy0 + 8 - qy1) : cv + (float)(qy1 - sy0);
                quad(img, what, l.tint, now.fade, (float)qx0, (float)qy0, (float)qx1, (float)qy1, u0, v0, u1, v1, 1);
            }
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
