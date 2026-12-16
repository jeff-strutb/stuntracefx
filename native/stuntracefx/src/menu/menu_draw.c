/*
 * menu_draw.c: the menu screens drawn from their own state (menu_look.h;
 * Jeff, 2026-12-16: the 2D rewrite, "true native end to end"): the logo,
 * the title, the loader, the course menu and the championship's close,
 * each back to front with the 2D kit (video/screen_2d.h), one draw list.
 *
 * The original's 256 x 224 picture sits at the screen's origin. What fills
 * a screen goes on past it (the title's checks, the loader's pattern, the
 * granite); the rest is kept to it (the art, the panels, the car, the
 * objects). A screen whose rows differ (its row tables, menu_lines.c) is
 * drawn in runs of rows that show alike, each cut across where its boxes
 * begin and end.
 *
 * Between updates the screen is the update before's, its places (the
 * art's fall, the granite's slide, the objects, the rows' places) eased
 * toward the newest's.
 */
#include <string.h>

#include "fx/fx_draw.h"
#include "menu/menu.h"
#include "menu/menu_look.h"
#include "menu/menu_window.h"
#include "video/between.h"
#include "video/picture.h"
#include "video/screen_2d.h"

MenuLook menu_look;

/* ---- what each update left ---- */

static struct {
    uint32_t update;
    MenuLook look;
    Pieces pieces;
} kept[2];                              /* [0] update N-1's, [1] update N's */

void menu_look_keep(void)
{
    kept[0] = kept[1];
    kept[1].update = menu_window_updates();
    kept[1].look = menu_look;
    kept[1].pieces = menu_pieces;
}

enum { FAR_PLACE = 64, FAR_PIECE = 32, PLACE_PERIOD = 1024 };

/* the newest's piece drawn by `key`, or NULL */
static const Piece *newest_piece(uint16_t key, uint32_t hint)
{
    const Pieces *n = &kept[1].pieces;
    uint32_t j;

    if (hint < n->count && n->p[hint].key == key)
        return &n->p[hint];
    for (j = 0; j < n->count; j++)
        if (n->p[j].key == key)
            return &n->p[j];
    return NULL;
}

/* the look and pieces this picture shows */
static void shown(MenuLook *look, Pieces *pieces)
{
    float t = video_between();
    uint32_t i;

    if (!(video_between_eased() && kept[1].update == menu_window_updates() && kept[0].update + 1 == kept[1].update)) {
        *look = menu_look;
        *pieces = menu_pieces;
        return;
    }
    *look = kept[0].look;
    *pieces = kept[0].pieces;
    look->granite_x = (int16_t)tween_wrapped(kept[0].look.granite_x, kept[1].look.granite_x, t, FAR_PLACE, PLACE_PERIOD);
    look->art_y = (int16_t)tween_wrapped(kept[0].look.art_y, kept[1].look.art_y, t, FAR_PLACE, PLACE_PERIOD);
    for (i = 0; i < pieces->count; i++) {
        const Piece *n = newest_piece(pieces->p[i].key, i);

        if (!n)
            continue;                   /* gone at N: where N-1 left it */
        pieces->p[i].x = (int16_t)tween_position(pieces->p[i].x, n->x, t, FAR_PIECE);
        pieces->p[i].y = (int16_t)tween_position(pieces->p[i].y, n->y, t, FAR_PIECE);
    }
}

/* video's hook: the menus draw whole pictures of the update before */
void menu_between(Picture *p, float between)
{
    (void)p;
    (void)between;
}

/* ---- drawing a part ---- */

static Light none_light(void) { return (Light){ LIGHT_NONE, 0 }; }

/* the screen's columns from the original's column c: 0 at the screen's left
   edge, 256 its right */
static int column_x(const ScreenShape *sh, int c)
{
    if (c <= 0)
        return 0;
    if (c >= 256)
        return sh->width;
    return sh->origin_x + c;
}

/* the original's column a screen column x lies in: < 0 left of the picture, > 255 right of it */
static int column_of(const ScreenShape *sh, int x) { return x - sh->origin_x; }

static void sort(int *v, int n)
{
    int i, j;

    for (i = 1; i < n; i++)
        for (j = i; j > 0 && v[j] < v[j - 1]; j--) {
            int t = v[j];

            v[j] = v[j - 1];
            v[j - 1] = t;
        }
}

/* ---- the logo ---- */

static void logo_draw(const MenuLook *L, const Pieces *P)
{
    int d;

    s2d_fill(s2d_whole(), pic.palette[0], none_light());
    if (L->shows & SHOWS_PIECES)
        for (d = 0; d < 4; d++)
            s2d_pieces(P, d, s2d_original(), none_light());
}

/* ---- the title ---- */

typedef struct {
    uint8_t layers;
    int16_t left, right;                /* the erase box: left > right none */
} TitleRow;

typedef struct {
    MapPicture *map, *by;
    int front, x, y, granite, fill;
    Light l;
    uint16_t colour;
    nshvc_image image;
    const Pieces *pieces;
    int depth;
} Item;

/* an item over a part; inside the erase box, black */
static void item_draw(Box b, int inside, void *ctx)
{
    const Item *it = (const Item *)ctx;
    Light l = inside ? (Light){ LIGHT_BLACK, 0 } : it->l;

    if (it->fill)
        s2d_fill(b, it->colour, l);
    else if (it->image.id)
        s2d_image_draw(it->image, b, l);
    else if (it->pieces)
        s2d_pieces(it->pieces, it->depth, b, l);
    else if (it->by && !inside)
        s2d_map_lit_draw(it->map, it->by, it->front, b, it->x, it->y, it->x, it->y, l);
    else if (it->granite)
        s2d_granite_draw(it->map, it->by, it->front, b, it->x, it->y, it->x, it->y, l);
    else
        s2d_map_draw(it->map, it->front, b, it->x, it->y, l);
}

static void title_draw(const MenuLook *L, const Pieces *P, const MenuRows *R)
{
    MapPicture *checks = s2d_map(menu_video.tiles_text, menu_video.text, COLOURS_4, 0);
    MapPicture *art, *glow;
    int v0 = 0, v;

    if (L->title_drop) {
        art = s2d_map(menu_video.sprites, menu_video.pages_2_3, COLOURS_16, 0);
        glow = s2d_map(menu_video.tiles_a, menu_video.pages_0_1, COLOURS_16, 0);
    } else {
        art = s2d_map(menu_video.tiles_a, menu_video.pages_0_1, COLOURS_16, 0);
        glow = s2d_map(menu_video.tiles_b, menu_video.pages_1_2, COLOURS_16, 0);
    }
    while (v0 < 224) {
        TitleRow r, n;
        Box rows, keep;
        Shape box;
        Item it;
        int k;

        r.layers = R->layers_on ? R->layers[v0] : L->shows;
        r.left = L->title_erase && R->edges_on ? R->left[v0] : 1;
        r.right = L->title_erase && R->edges_on ? R->right[v0] : 0;
        for (v = v0 + 1; v < 224; v++) {
            n.layers = R->layers_on ? R->layers[v] : L->shows;
            n.left = L->title_erase && R->edges_on ? R->left[v] : 1;
            n.right = L->title_erase && R->edges_on ? R->right[v] : 0;
            if (memcmp(&n, &r, sizeof r))
                break;
        }
        rows = s2d_rows(v0, v);
        keep = s2d_cut(rows, s2d_original());
        memset(&box, 0, sizeof box);
        if (r.left <= r.right)
            shape_add(&box, s2d_columns(rows, r.left, r.right));
        /* back to front: the colour behind, the objects deepest, the checks' cells behind, the objects of
           depth 1, the glow's and the art's cells behind, the objects of depth 2, their cells in front, the
           objects in front, the checks' cells in front */
        memset(&it, 0, sizeof it);
        it.fill = 1;
        it.colour = pic.palette[0];
        s2d_parts(rows, &box, item_draw, &it);
        for (k = 0; k < 11; k++) {
            static const int8_t order[11][2] = { { 3, 0 }, { 2, 0 }, { 3, 1 }, { 1, 0 }, { 0, 0 }, { 3, 2 },
                                                  { 1, 1 }, { 0, 1 }, { 3, 3 }, { 2, 1 }, { -1, 0 } };
            int what = order[k][0], half = order[k][1];

            if (what < 0)
                break;
            memset(&it, 0, sizeof it);
            it.front = half;
            it.y = 1;
            if (what == 3) {
                if (r.layers & SHOWS_PIECES)
                    s2d_pieces(P, half, keep, none_light());    /* the box blacks the pictures, not the objects */
                continue;
            }
            if (what == 2) {
                if (!(r.layers & SHOWS_BACK))
                    continue;
                it.map = checks;
                s2d_parts(rows, &box, item_draw, &it);
                continue;
            }
            if (!(r.layers & (what == 0 ? SHOWS_ART : SHOWS_SECOND)))
                continue;
            if (what == 0) {
                it.map = art;
                it.y = L->art_y + 1;
                if (L->title_lit && !L->title_drop) {
                    it.by = glow;
                    it.l.how = LIGHT_ADD;
                }
            } else {
                it.map = glow;
            }
            s2d_parts(keep, &box, item_draw, &it);
        }
        v0 = v;
    }
}

/* ---- the loader ---- */

static void loader_draw(const MenuLook *L)
{
    nshvc_tiles eight, panels, load;
    MapPicture *m;

    menu_sets(&eight, &panels, &load);
    m = s2d_map(load, menu_video.text, COLOURS_16, 0);
    s2d_fill(s2d_whole(), pic.palette[0], none_light());
    if (L->shows & SHOWS_SECOND) {
        s2d_map_draw(m, 0, s2d_whole(), 0, 1, none_light());
        s2d_map_draw(m, 1, s2d_whole(), 0, 1, none_light());
    }
}

/* ---- the course menu ---- */

/* the car's box (the granite's window) and the panels' cut beside the car, original columns */
enum { BOX_LEFT = 0x20, BOX_RIGHT = 0x88, CUT_RIGHT = 0x87, CUT_TOP = 96, CUT_BOTTOM = 183 };

typedef struct {
    int32_t panels_x;
    int16_t reveal;
    uint8_t covered, darken, cut;
} CourseRow;

static void course_row(const MenuLook *L, const MenuRows *R, int v, CourseRow *r)
{
    memset(r, 0, sizeof *r);
    r->panels_x = R->second_x_on ? R->second_x[v] : (int16_t)0xFF00;
    if (L->course_stage == COURSE_SLIDE)
        r->reveal = R->reveal_on ? R->reveal[v] : 0;
    if (L->course_stage == COURSE_SELECT) {
        r->covered = R->covered_on ? R->covered[v] : 0;
        r->darken = R->darken_on && R->darken[v];
        r->cut = L->car && v >= CUT_TOP && v <= CUT_BOTTOM;
    }
}

static void course_draw(const ScreenShape *sh, const MenuLook *L, const Pieces *P, const MenuRows *R)
{
    nshvc_tiles eight, panel_set, load;
    MapPicture *granite, *panels, *loader;
    nshvc_image car = { 0 };
    Light dark = { LIGHT_TAKE, (uint16_t)(L->darken | L->darken << 5 | L->darken << 10) };
    int v0 = 0, v;

    menu_sets(&eight, &panel_set, &load);
    granite = s2d_map(eight, menu_video.pages_0_1, COLOURS_256, 1);
    panels = s2d_map(panel_set, menu_video.pages_2_3, COLOURS_16, 0);
    loader = s2d_map(load, menu_video.text, COLOURS_16, 0);
    if (L->car)
        car = s2d_list_image(0, fx_draw_picture(0));
    while (v0 < 224) {
        CourseRow r, n;
        Box rows;
        int cuts[8], nc = 0, i;

        course_row(L, R, v0, &r);
        for (v = v0 + 1; v < 224; v++) {
            course_row(L, R, v, &n);
            if (memcmp(&n, &r, sizeof r))
                break;
        }
        rows = s2d_rows(v0, v);
        cuts[nc++] = 0;
        cuts[nc++] = sh->width;
        if (L->course_stage == COURSE_SLIDE)
            cuts[nc++] = column_x(sh, r.reveal);
        if (L->course_stage == COURSE_SELECT) {
            cuts[nc++] = column_x(sh, BOX_LEFT);
            cuts[nc++] = column_x(sh, BOX_RIGHT + 1);
            cuts[nc++] = column_x(sh, CUT_RIGHT + 1);
        }
        sort(cuts, nc);
        for (i = 0; i + 1 < nc; i++) {
            Box part = rows, keep;
            int c, in_box, in_cut, revealed, granite_on, panels_on, pieces_on, k;
            Light gl = none_light();

            part.x0 = cuts[i];
            part.x1 = cuts[i + 1];
            if (part.x0 >= part.x1)
                continue;
            keep = s2d_cut(part, s2d_original());
            c = column_of(sh, part.x0);
            in_box = c >= BOX_LEFT && c <= BOX_RIGHT;
            in_cut = c >= BOX_LEFT && c <= CUT_RIGHT;
            revealed = r.reveal == 0 || c >= r.reveal;
            granite_on = !(in_box && (r.covered & 1));
            if (L->course_stage == COURSE_FADE)
                panels_on = 0;
            else if (L->course_stage == COURSE_SLIDE)
                panels_on = revealed;
            else
                panels_on = !((in_box && (r.covered & 2)) || (in_cut && r.cut));
            pieces_on = (L->shows & SHOWS_PIECES) && (L->course_stage != COURSE_SLIDE || revealed);
            if (r.darken && in_box)
                gl = dark;
            /* back to front: the colour behind, the panels' cells behind (the loader's, fading), the objects
               deepest, the granite's cells behind, the objects of depth 1, the panels' cells in front, the
               objects of depth 2, the granite's in front, the car, the objects in front */
            s2d_fill(part, pic.palette[0], none_light());
            for (k = 0; k < 2; k++) {
                int front = k;

                if (L->course_stage == COURSE_FADE && (L->shows & SHOWS_SECOND))
                    s2d_map_draw(loader, front, part, 0, 1, none_light());
                if (panels_on && (L->shows & SHOWS_SECOND))
                    s2d_map_draw(panels, front, keep, r.panels_x, 1, none_light());
                if (pieces_on)
                    s2d_pieces(P, 2 * k, keep, none_light());
                if (granite_on && (L->shows & SHOWS_ART)) {
                    if (L->course_stage == COURSE_FADE && (L->shows & SHOWS_SECOND))
                        s2d_granite_draw(granite, loader, front, part, L->granite_x, 1, 0, 1, (Light){ LIGHT_ADD, 0 });
                    else
                        s2d_granite_draw(granite, NULL, front, part, L->granite_x, 1, 0, 0, gl);
                }
                if (k == 1 && car.id && granite_on && (L->shows & SHOWS_ART))
                    s2d_image_draw(car, keep, gl);
                if (pieces_on)
                    s2d_pieces(P, 2 * k + 1, keep, none_light());
            }
        }
        v0 = v;
    }
}

/* ---- the championship's close ---- */

typedef struct {
    uint8_t layers;
    int32_t x, y;
    int16_t right;
} ChampionRow;

static void champion_row(const MenuLook *L, const MenuRows *R, int v, ChampionRow *r)
{
    memset(r, 0, sizeof *r);
    r->layers = R->layers_on ? R->layers[v] : L->shows;
    r->x = R->second_x_on ? R->second_x[v] : 0;
    r->y = R->second_y_on ? R->second_y[v] : 0;
    r->right = L->pieces_everywhere ? 0xFF : R->pieces_right_on ? R->pieces_right[v] : -1;
}

static void champion_draw(const ScreenShape *sh, const MenuLook *L, const Pieces *P, const MenuRows *R)
{
    nshvc_tiles eight, panel_set, load;
    MapPicture *granite, *panels;
    int v0 = 0, v;

    menu_sets(&eight, &panel_set, &load);
    granite = s2d_map(eight, menu_video.page_0, COLOURS_256, 0);
    panels = s2d_map(menu_video.tiles_a, menu_video.pages_1_2, COLOURS_16, 0);
    while (v0 < 224) {
        ChampionRow r, n;
        Box rows, keep, pieces_box;
        int k;

        champion_row(L, R, v0, &r);
        for (v = v0 + 1; v < 224; v++) {
            champion_row(L, R, v, &n);
            if (memcmp(&n, &r, sizeof r))
                break;
        }
        rows = s2d_rows(v0, v);
        keep = s2d_cut(rows, s2d_original());
        pieces_box = r.right < 0 ? (Box){ 0, 0, 0, 0 } : s2d_cut(keep, s2d_columns(rows, 0, r.right));
        s2d_fill(rows, pic.palette[0], none_light());
        for (k = 0; k < 2; k++) {
            if (r.layers & SHOWS_SECOND)
                s2d_map_draw(panels, k, keep, r.x, r.y + 1, none_light());
            if (r.layers & SHOWS_PIECES)
                s2d_pieces(P, 2 * k, pieces_box, none_light());
            if (r.layers & SHOWS_ART)
                s2d_map_draw(granite, k, rows, 0, 1, none_light());
            if (r.layers & SHOWS_PIECES)
                s2d_pieces(P, 2 * k + 1, pieces_box, none_light());
        }
        v0 = v;
    }
    (void)sh;
}

/* ---- the screen ---- */

nshvc_draw_list menu_draw(const ScreenShape *sh)
{
    static MenuLook look;
    static Pieces pieces;
    const MenuRows *rows;

    shown(&look, &pieces);
    rows = menu_rows();
    s2d_begin(sh, pic.brightness, pic.palette);
    switch (look.screen) {
    case LOOK_LOGO: logo_draw(&look, &pieces); break;
    case LOOK_TITLE: title_draw(&look, &pieces, rows); break;
    case LOOK_LOADER: loader_draw(&look); break;
    case LOOK_COURSE_MENU: course_draw(sh, &look, &pieces, rows); break;
    case LOOK_CHAMPION: champion_draw(sh, &look, &pieces, rows); break;
    default: s2d_fill(s2d_whole(), 0, none_light()); break;
    }
    return s2d_end();
}
