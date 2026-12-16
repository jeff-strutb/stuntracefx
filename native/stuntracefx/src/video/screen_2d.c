/*
 * screen_2d.c: the non-race screens drawn as the game's own 2D (screen_2d.h;
 * Jeff, 2026-12-16: the 2D rewrite, "true native end to end").
 *
 * Pictures. A screen's map and the art it names are made into a picture once,
 * and again only where a cell's word or its character changes (art.c keeps
 * both, each character with a version): each pixel's colour number, and
 * whether its cell is drawn in front of the pieces of the middle depth or
 * behind them. From those, two RGBA pictures, the cells behind and the cells
 * in front, made again when the colours change. A map wraps round, so a
 * picture is drawn repeated where its place runs past its edge.
 *
 * Pieces. The art the pieces are drawn from is made into a picture for each
 * set of 16 colours, each character in a cell of its own with its edge texels
 * repeated round it (as race_hud.c's), and each piece's characters drawn as
 * rectangles.
 *
 * The screen. Its rows are taken in runs: rows that show alike (the same
 * pictures on, at the same places, cut by the same windows, in the same light)
 * are one run, and each run is cut across where its windows begin and end.
 * Each part of each run then draws, back to front: the backdrop's colour,
 * the pictures behind, the pieces, the pictures in front, in the order the
 * screen's mode stacks them. A layer that is a draw list (a menu's 3D car,
 * the course screen's static) is drawn into an image of the screen's size
 * first and laid in as a picture. The fixed
 * colour's light (added or taken away, halved), the clip to black and the fade
 * are done on each picture's colours by screen_2d.shade; a picture lit by
 * another (the title's art over its glow) is made so once, on the CPU, while
 * the two keep their places.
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

typedef struct {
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
} Pic;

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
static const Lit *lit_fit(const Pic *main, const Pic *sub, int dx, int dy, const nshvc_blend *b)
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

/* ---- the screen's rows and their parts ---- */

typedef struct {
    uint8_t main[5];                    /* BG1-3, -, pieces on the screen */
    int32_t sx[3], sy[3];
    int32_t wl[2], wr[2];
    uint8_t use[6], mask[5];
    uint8_t clip, prevent;
    uint16_t fixed;                     /* the fixed colour */
} Row;

static void row_of(const Screen2D *s, int v, Row *r)
{
    const Picture *p = s->p;
    const nshvc_windows *w = v < 0 ? &s->top_windows : &p->windows;
    const nshvc_blend *b = v < 0 ? &s->top_blend : &p->blend;
    const LineValues *L = v < 0 ? NULL : s->lines;
    int k;

    memset(r, 0, sizeof *r);
    for (k = 0; k < 3; k++) {
        r->main[k] = (p->main_screen >> k) & 1;
        r->sx[k] = p->bg[k].scroll_x;
        r->sy[k] = p->bg[k].scroll_y;
    }
    r->main[4] = (p->main_screen >> 4) & 1;
    for (k = 0; k < 2; k++) {
        r->wl[k] = w->w[k].left;
        r->wr[k] = w->w[k].right;
    }
    memcpy(r->use, w->layer_use, sizeof r->use);
    memcpy(r->mask, w->mask_main, sizeof r->mask);
    r->clip = b->clip;
    r->prevent = b->prevent;
    r->fixed = b->fixed_bgr15;
    if (!L)
        return;
    if (v > LINE_ROWS - 1)
        v = LINE_ROWS - 1;
#define LV(f, dst) do { if (L->sent[f]) dst = L->v[f][v]; } while (0)
    for (k = 0; k < 4; k++)
        if (k < 3)
            LV(NSHVC_LINE_MAIN + k, r->main[k]);
    LV(NSHVC_LINE_SPRITES_MAIN, r->main[4]);
    for (k = 0; k < 3; k++) {
        LV(NSHVC_LINE_SCROLL_X + k, r->sx[k]);
        LV(NSHVC_LINE_SCROLL_Y + k, r->sy[k]);
    }
    LV(NSHVC_LINE_WIN1_LEFT, r->wl[0]);
    LV(NSHVC_LINE_WIN1_RIGHT, r->wr[0]);
    LV(NSHVC_LINE_WIN2_LEFT, r->wl[1]);
    LV(NSHVC_LINE_WIN2_RIGHT, r->wr[1]);
    for (k = 0; k < 6; k++)
        LV(NSHVC_LINE_WIN_USE + k, r->use[k]);
    for (k = 0; k < 5; k++)
        LV(NSHVC_LINE_MASK_MAIN + k, r->mask[k]);
    LV(NSHVC_LINE_CLIP, r->clip);
    LV(NSHVC_LINE_PREVENT, r->prevent);
    LV(NSHVC_LINE_FIXED, r->fixed);
#undef LV
}

/* whether a window setting `use` takes column x as inside */
static int inside(uint8_t use, const Row *r, int x)
{
    int on1 = use & 1, on2 = (use >> 2) & 1;
    int a = (r->wl[0] <= x && x <= r->wr[0]) ^ ((use >> 1) & 1);
    int b = (r->wl[1] <= x && x <= r->wr[1]) ^ ((use >> 3) & 1);

    if (on1 && on2) {
        switch ((use >> 4) & 3) {
        case 0: return a | b;
        case 1: return a & b;
        case 2: return a ^ b;
        default: return !(a ^ b);
        }
    }
    return on1 ? a : on2 ? b : 0;
}

static int region(int mode, int in) { return mode == 3 || (mode == 1 && !in) || (mode == 2 && in); }

/* ---- the draw ---- */

enum { E_BACKDROP, E_BG, E_PIECES };
typedef struct { uint8_t kind, layer, half; } Element;

/* back to front, as the mode stacks them (half 0 the cells behind, 1 in front; pieces by their depth) */
static int order_of(const Picture *p, Element *e)
{
    int n = 0;
#define E(k, l, h) (e[n].kind = (k), e[n].layer = (l), e[n].half = (h), n++)
    E(E_BACKDROP, 0, 0);
    if (p->mode == 1) {
        if (p->bg3_priority) {
            E(E_PIECES, 4, 0); E(E_BG, 2, 0); E(E_PIECES, 4, 1); E(E_BG, 1, 0); E(E_BG, 0, 0);
            E(E_PIECES, 4, 2); E(E_BG, 1, 1); E(E_BG, 0, 1); E(E_PIECES, 4, 3); E(E_BG, 2, 1);
        } else {
            E(E_BG, 2, 0); E(E_PIECES, 4, 0); E(E_BG, 2, 1); E(E_PIECES, 4, 1); E(E_BG, 1, 0); E(E_BG, 0, 0);
            E(E_PIECES, 4, 2); E(E_BG, 1, 1); E(E_BG, 0, 1); E(E_PIECES, 4, 3);
        }
    } else {
        E(E_BG, 1, 0); E(E_PIECES, 4, 0); E(E_BG, 0, 0); E(E_PIECES, 4, 1); E(E_BG, 1, 1); E(E_PIECES, 4, 2);
        E(E_BG, 0, 1); E(E_BG, 2, 1); E(E_PIECES, 4, 3);
    }
#undef E
    return n;
}

static nshvc_image list_images[3];
static int list_w[3], list_h[3];

/* the colours a layer's cells take: mode 1's BG3 four to a set, mode 3's BG1 its own numbers */
static int pal_mode_of(int mode, int layer)
{
    if (mode == 1 && layer == 2)
        return PAL_4;
    if (mode == 3 && layer == 0)
        return PAL_DIRECT;
    return PAL_16;
}

typedef struct {
    int x0, x1;
    int show[6];                        /* each element's layer shows here: BG1-3, -, pieces, the backdrop */
    int clip, prevent;
} Part;

nshvc_draw_list screen_2d_draw(const Screen2D *s)
{
    const ScreenShape *sh = s->sh;
    const Picture *p = s->p;
    static Row rows[1024 + 2];
    static int band_y0[1024 + 2], band_y1[1024 + 2];
    Element order[16];
    Pic *layer_pic[3] = { NULL, NULL, NULL };
    const Lit *lit_pic[3] = { NULL, NULL, NULL };
    nshvc_image list_image[3];
    Atlas *atlas = NULL;
    int n_order, nb = 0, y, e, b, k, bright = s->brightness, ox = sh->origin_x, oy = sh->origin_y;
    int maths_sub = !p->blend.use_fixed && (p->sub_screen & 7);
    int height = sh->height > 1024 ? 1024 : sh->height;

    draws++;
    if (!list.id) {
        list = nshvc_draw_list_create();
        shader = nshvc_shader_load("screen_2d");
    }
    nshvc_draw_list_clear(list, (uint32_t)sh->width, (uint32_t)sh->height);
    n_order = order_of(p, order);

    /* the pictures this screen shows */
    for (k = 0; k < 3; k++) {
        if (p->bg[k].draw_list.id || (p->mode == 3 && k == 2))
            continue;
        layer_pic[k] = pic_fit(p->bg[k].tiles, p->bg[k].map, pal_mode_of(p->mode, k), k == 0 && s->granite, p->palette);
    }
    if (maths_sub) {
        int sub = (p->sub_screen & 1) ? 0 : (p->sub_screen & 2) ? 1 : 2;

        for (k = 0; k < 3; k++)
            if (((p->blend.layers >> k) & 1) && k != sub && layer_pic[k] && layer_pic[sub])
                lit_pic[k] = lit_fit(layer_pic[k], layer_pic[sub], p->bg[sub].scroll_x - p->bg[k].scroll_x,
                                     p->bg[sub].scroll_y - p->bg[k].scroll_y, &p->blend);
    }
    if (p->sprite_count)
        atlas = atlas_for(p->sprites[0].tiles);
    for (k = 0; k < 3; k++) {
        list_image[k].id = 0;
        if (!p->bg[k].draw_list.id)
            continue;
        if (!list_images[k].id || list_w[k] != sh->width || list_h[k] != sh->height) {
            list_images[k] = nshvc_image_create((uint32_t)sh->width, (uint32_t)sh->height, NSHVC_IMAGE_RGBA);
            list_w[k] = sh->width;
            list_h[k] = sh->height;
        }
        nshvc_draw_list_to_image(p->bg[k].draw_list, list_images[k]);
        list_image[k] = list_images[k];
    }

    /* the rows in runs that show alike */
    for (y = 0; y < height; y++) {
        Row r;

        row_of(s, y - oy < 0 ? -1 : y - oy, &r);
        if (nb && !memcmp(&r, &rows[nb - 1], sizeof r)) {
            band_y1[nb - 1] = y + 1;
            continue;
        }
        rows[nb] = r;
        band_y0[nb] = y;
        band_y1[nb] = y + 1;
        nb++;
    }

    for (b = 0; b < nb; b++) {
        const Row *r = &rows[b];
        int cuts[8], nc = 0, i, j;
        Part parts[8];
        int np = 0;

        /* the run cut where its windows begin and end */
        cuts[nc++] = 0;
        cuts[nc++] = sh->width;
        for (k = 0; k < 2; k++) {
            if (r->wl[k] > 0 && r->wl[k] < sh->width)
                cuts[nc++] = r->wl[k];
            if (r->wr[k] + 1 > 0 && r->wr[k] + 1 < sh->width)
                cuts[nc++] = r->wr[k] + 1;
        }
        for (i = 1; i < nc; i++)
            for (j = i; j > 0 && cuts[j] < cuts[j - 1]; j--) {
                int t = cuts[j];

                cuts[j] = cuts[j - 1];
                cuts[j - 1] = t;
            }
        for (i = 0; i + 1 < nc; i++) {
            Part *pt;
            int x = cuts[i], in;

            if (cuts[i + 1] <= x)
                continue;
            pt = &parts[np++];
            pt->x0 = x;
            pt->x1 = cuts[i + 1];
            for (k = 0; k < 5; k++)
                pt->show[k] = k != 3 && r->main[k] && !(r->mask[k] && inside(r->use[k], r, x));
            pt->show[5] = 1;
            in = inside(r->use[5], r, x);
            pt->clip = region(r->clip, in);
            pt->prevent = region(r->prevent, in);
        }

        for (e = 0; e < n_order; e++) {
            const Element *el = &order[e];
            int layer = el->kind == E_BACKDROP ? 5 : el->layer;

            for (i = 0; i < np; i++) {
                const Part *pt = &parts[i];
                int x0 = pt->x0, x1 = pt->x1, y0 = band_y0[b], y1 = band_y1[b];
                int blend_bit = el->kind == E_BACKDROP ? 5 : el->kind == E_PIECES ? 4 : el->layer;
                int maths = ((p->blend.layers >> blend_bit) & 1) && !pt->prevent;
                int what = (pt->clip ? 8 : 0);

                if (!pt->show[layer])
                    continue;
                if (layer < 5 && s->keep[layer]) {
                    x0 = x0 > ox ? x0 : ox;
                    x1 = x1 < ox + 256 ? x1 : ox + 256;
                    y0 = y0 > oy ? y0 : oy;
                    y1 = y1 < oy + 224 ? y1 : oy + 224;
                    if (x0 >= x1 || y0 >= y1)
                        continue;
                }
                if (maths && !(maths_sub && el->kind != E_PIECES && el->kind != E_BACKDROP))
                    what |= 1 | (p->blend.subtract ? 2 : 0) | (p->blend.half ? 4 : 0);

                if (el->kind == E_BACKDROP) {
                    uint16_t c = p->palette[0];
                    int rr = c & 31, gg = (c >> 5) & 31, bb = (c >> 10) & 31, f = r->fixed;

                    if (what & 8)
                        rr = gg = bb = 0;
                    if (what & 1) {
                        int fr = f & 31, fg = (f >> 5) & 31, fb = (f >> 10) & 31;

                        if (what & 2) {
                            rr = rr > fr ? rr - fr : 0;
                            gg = gg > fg ? gg - fg : 0;
                            bb = bb > fb ? bb - fb : 0;
                        } else {
                            rr += fr;
                            gg += fg;
                            bb += fb;
                        }
                        if ((what & 4) && !(what & 8) && p->blend.use_fixed) {
                            rr >>= 1;
                            gg >>= 1;
                            bb >>= 1;
                        }
                        rr = rr > 31 ? 31 : rr;
                        gg = gg > 31 ? 31 : gg;
                        bb = bb > 31 ? 31 : bb;
                    }
                    if (bright < 15) {
                        rr = ((rr * bright + 7) * 4370) >> 16;
                        gg = ((gg * bright + 7) * 4370) >> 16;
                        bb = ((bb * bright + 7) * 4370) >> 16;
                    }
                    quad((nshvc_image){ 0 }, 0, 0, 15, (float)x0, (float)y0, (float)x1, (float)y1, 0, 0, 0, 0,
                         argb5((uint32_t)rr, (uint32_t)gg, (uint32_t)bb));
                } else if (el->kind == E_BG && p->bg[el->layer].draw_list.id) {
                    /* a layer that is a draw list: its image, with the layer's cells behind (the engine's place for
                       it); the 3D car in mode 3's third layer, over BG1 */
                    nshvc_image li = list_image[el->layer];

                    if (li.id && el->half == (p->mode == 3 && el->layer == 2))
                        quad(li, what, r->fixed, bright, (float)x0, (float)y0, (float)x1, (float)y1, (float)x0,
                             (float)y0, (float)x1, (float)y1, 1);
                } else if (el->kind == E_BG) {
                    Pic *pc = layer_pic[el->layer];
                    nshvc_image img;
                    int mx = r->sx[el->layer] - ox, my = r->sy[el->layer] + 1 - oy;

                    if (!pc || !pc->has[el->half])
                        continue;
                    img = maths && lit_pic[el->layer] ? lit_pic[el->layer]->img[el->half] : pc->img[el->half];
                    if (!img.id)
                        continue;
                    if (el->layer == 0 && s->granite) {
                        /* the page on the original's picture, the granite (the page's last four rows) past it */
                        int ix0 = x0 > ox ? x0 : ox, ix1 = x1 < ox + 256 ? x1 : ox + 256;
                        int iy0 = y0 > oy ? y0 : oy, iy1 = y1 < oy + 224 ? y1 : oy + 224;

                        if (ix0 < ix1 && iy0 < iy1) {
                            wrapped(img, what, r->fixed, bright, pc->w, 0, pc->h, ix0, iy0, ix1, iy1, mx, my);
                            if (y0 < iy0)
                                wrapped(img, what, r->fixed, bright, pc->w, pc->h - 32, 32, x0, y0, x1, iy0, mx, my);
                            if (iy1 < y1)
                                wrapped(img, what, r->fixed, bright, pc->w, pc->h - 32, 32, x0, iy1, x1, y1, mx, my);
                            if (x0 < ix0)
                                wrapped(img, what, r->fixed, bright, pc->w, pc->h - 32, 32, x0, iy0, ix0, iy1, mx, my);
                            if (ix1 < x1)
                                wrapped(img, what, r->fixed, bright, pc->w, pc->h - 32, 32, ix1, iy0, x1, iy1, mx, my);
                        } else {
                            wrapped(img, what, r->fixed, bright, pc->w, pc->h - 32, 32, x0, y0, x1, y1, mx, my);
                        }
                    } else {
                        wrapped(img, what, r->fixed, bright, pc->w, 0, pc->h, x0, y0, x1, y1, mx, my);
                    }
                } else if (atlas) {
                    int sp;

                    for (sp = (int)(p->sprite_count > 128 ? 128 : p->sprite_count) - 1; sp >= 0; sp--) {
                        const nshvc_sprite *pc = &p->sprites[sp];
                        int cw = pc->width, chh = pc->height, cx, cy, pw;
                        nshvc_image img;
                        int pwhat;

                        if (pc->priority != el->half || pc->palette > 7)
                            continue;
                        pw = cw * 8;
                        if (pc->x + ox >= x1 || pc->x + ox + pw <= x0 || pc->y + oy >= y1 || pc->y + oy + chh * 8 <= y0)
                            continue;
                        pwhat = (what & 8) | (maths && pc->palette >= 4 ? (what & 7) | 1 | (p->blend.subtract ? 2 : 0) |
                                                                              (p->blend.half ? 4 : 0)
                                                                        : 0);
                        img = atlas_image(atlas, pc->tiles, (int)pc->palette, p->palette);
                        if (!img.id)
                            continue;
                        for (cy = 0; cy < chh; cy++)
                            for (cx = 0; cx < cw; cx++) {
                                int rx = pc->hflip ? cw - 1 - cx : cx, ry = pc->vflip ? chh - 1 - cy : cy;
                                unsigned c = ((unsigned)pc->tile & ~0xFFu & 0x7FFu) |
                                             (((pc->tile & 0xF0u) + (unsigned)ry * 16u) & 0xF0u) | ((pc->tile + (unsigned)rx) & 15u);
                                int sx0 = pc->x + ox + cx * 8, sy0 = pc->y + oy + cy * 8;
                                int qx0 = sx0 > x0 ? sx0 : x0, qx1 = sx0 + 8 < x1 ? sx0 + 8 : x1;
                                int qy0 = sy0 > y0 ? sy0 : y0, qy1 = sy0 + 8 < y1 ? sy0 + 8 : y1;
                                float cu, cv, u0, u1, v0, v1;

                                if (qx0 >= qx1 || qy0 >= qy1 || (int)c >= atlas->chars)
                                    continue;
                                cu = (float)((int)(c % ATLAS_COLS) * CELL + 1);
                                cv = (float)((int)(c / ATLAS_COLS) * CELL + 1);
                                u0 = pc->hflip ? cu + (float)(sx0 + 8 - qx0) : cu + (float)(qx0 - sx0);
                                u1 = pc->hflip ? cu + (float)(sx0 + 8 - qx1) : cu + (float)(qx1 - sx0);
                                v0 = pc->vflip ? cv + (float)(sy0 + 8 - qy0) : cv + (float)(qy0 - sy0);
                                v1 = pc->vflip ? cv + (float)(sy0 + 8 - qy1) : cv + (float)(qy1 - sy0);
                                quad(img, pwhat, r->fixed, bright, (float)qx0, (float)qy0, (float)qx1, (float)qy1, u0,
                                     v0, u1, v1, 1);
                            }
                    }
                }
            }
        }
    }
    flush();
    return list;
}
