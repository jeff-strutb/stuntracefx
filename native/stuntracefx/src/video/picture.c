/*
 * picture.c: the screen as the game has described it, handed to the engine
 * once per picture.
 */
#include <math.h>
#include <string.h>

#include "fx/fx_draw.h"
#include "race/race.h"
#include "system/state.h"
#include "video/art.h"
#include "video/between.h"
#include "video/backdrop.h"
#include "video/picture.h"
#include "video/race_hud.h"
#include "video/screen_2d.h"
#include "menu/menu.h"
#include "menu/menu_look.h"
#include "menu/menu_window.h"
#include "video/video.h"


Picture pic;
MenuVideo menu_video;

void video_init(void)
{
    /* the menus' sets and maps are the game's alone (art.c): their screens draw them as pictures (screen_2d.c) */
    menu_video.tiles_a = art_tiles_create(4, 1024, 0);
    menu_video.tiles_b = art_tiles_create(4, 1024, 0);
    menu_video.tiles_text = art_tiles_create(2, 512, 0);
    menu_video.sprites = art_tiles_create(4, 512, 0);
    menu_video.page_0 = art_map_create(32, 32, 0);
    menu_video.pages_0_1 = art_map_create(64, 32, 0);
    menu_video.pages_1_2 = art_map_create(64, 32, 0);
    menu_video.pages_2_3 = art_map_create(64, 32, 0);
    menu_video.text = art_map_create(32, 32, 0);
    race_video_init();
    pic.blank = 1;
}

/* a menu map write: with the update's other writes once the menus draw
   whole frames of the update before (video_between_menu_was_set) */
static void menu_map_write(nshvc_map m, uint32_t x, const uint16_t *w)
{
    if (video_between_menus_whole())
        video_map_write(m, x, 0, 32, 32, w);
    else
        art_map_write(m, x, 0, 32, 32, w);
}

void menu_page_write(int page, const void *words)
{
    const uint16_t *w = (const uint16_t *)words;

    if (page == 0) {
        menu_map_write(menu_video.page_0, 0, w);
        menu_map_write(menu_video.pages_0_1, 0, w);
    } else if (page == 1) {
        menu_map_write(menu_video.pages_0_1, 32, w);
        menu_map_write(menu_video.pages_1_2, 0, w);
    } else if (page == 2) {
        menu_map_write(menu_video.pages_1_2, 32, w);
        menu_map_write(menu_video.pages_2_3, 0, w);
    } else {
        menu_map_write(menu_video.pages_2_3, 32, w);
    }
}

static void layer_send(int n, const Background *b)
{
    nshvc_layer l;

    memset(&l, 0, sizeof l);
    l.enabled_main = (pic.main_screen >> n) & 1;
    l.enabled_sub = (pic.sub_screen >> n) & 1;
    l.tiles = b->tiles;
    l.map = b->map;
    l.draw_list = b->draw_list;
    l.tile_size = 8;
    l.scroll_x = b->scroll_x;
    l.scroll_y = b->scroll_y;
    l.mosaic = 1;
    l.wrap = 1;
    nshvc_layer_set((uint8_t)n, &l);
}

static void set_background(int n)
{
    layer_send(n, &pic.bg[n]);
}

/* ---- the race screen's lines ---- */

/* The rows the screen is lit on, by screen: one player one band, two players two. */
static void blank_lines_send(void)
{
    int32_t v[224];
    int r;

    for (r = 0; r < 224; r++) {
        if (pic.race.split)
            v[r] = !((r >= 15 && r <= 110) || (r >= 119 && r <= 214));
        else
            v[r] = !(r >= 17 && r <= 207);
    }
    nshvc_lines(0, 224, NSHVC_LINE_BLANK, v);
}

/* The gradient: colour 1 by row. One player: row 0's value held to row 31,
   then the second list row by row to row 158, its last held. Two players:
   the first band's start held, each half's list row by row, the last held. */
static uint16_t band_line_colour(int r)
{
    uint32_t a = pic.race.gradient_start[0], b = pic.race.gradient_start[1];

    r = r < 0 ? 0 : r > 223 ? 223 : r;
    if (pic.race.split) {
        if (r < 23 || (r >= 103 && r < 127))
            return gradient_colour(0);
        if (r < 103)
            return gradient_colour(a + (uint32_t)(r - 23));
        return gradient_colour(b + (uint32_t)((r < 207 ? r : 206) - 127));
    }
    if (r < 32)
        return gradient_colour(0);
    return gradient_colour(a + (uint32_t)((r < 159 ? r : 158) - 32));
}

static void gradient_lines_send(void)
{
    int32_t v[224];
    int r;

    for (r = 0; r < 224; r++)
        v[r] = band_line_colour(r);
    nshvc_lines(0, 224, (nshvc_line_field)(NSHVC_LINE_PALETTE + 1), v);
}

/* a window edge moving further between updates: set anew */
enum { LINE_EDGE_FAR = 64 };

/* The window bands' edges, a row's for each line of the table. */
static void window_band_values(int32_t l1[224], int32_t r1[224], int32_t l2[224], int32_t r2[224])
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

/* The course screen's BG2 scroll by line: in bands, by its table when the
   table is on. */
static void course_scroll_values(int32_t v[224])
{
    int r, at = 0, line = 0;
    int32_t scroll = g.course_scroll_top;

    for (r = 0; r < 55; r++)
        v[r] = scroll;
    scroll = (g.course_scroll_low & 0xFF) | (g.course_scroll_top & 0xFF00);
    for (; r < 224; r++)
        v[r] = scroll;
    if (g.line_effects.course_scroll) {
        const uint8_t *t = g.course_scroll_table;

        while (t[at] && line < 224) {
            int32_t value = t[at + 1] | t[at + 2] << 8;
            int n = t[at];

            for (r = line; r < line + n && r < 224; r++)
                v[r] = value;
            line += n;
            at += 3;
        }
        for (r = line; line && r < 224; r++)
            v[r] = v[line - 1];
    }
}

/* The course screen's wipe: window 1's edges by line from its table, in
   the original's 256 x 224 columns and lines. */
static void course_wipe_values(int32_t l1[224], int32_t r1[224])
{
    const uint8_t *t = windows.wipe_table;
    int r, at = 0, line = 0;

    while (at + 2 < (int)sizeof windows.wipe_table && t[at] && line < 224) {
        int n = t[at];

        for (r = line; r < line + n && r < 224; r++) {
            l1[r] = t[at + 1];
            r1[r] = t[at + 2];
        }
        line += n;
        at += 3;
    }
    for (r = line; r < 224; r++) {
        l1[r] = line ? l1[line - 1] : 1;
        r1[r] = line ? r1[line - 1] : 0;
    }
}

/* A picture between two updates draws the update before's world; its
   moving per-line tables are eased towards the newest world's, worked out
   here at the picture's start, before that world goes out
   (video_between_begin). Each is eased only when the newest world has it
   too. */
static struct {
    int ready, bands, course, wipe;
    int32_t band[4][224], scroll[224], wipe_edges[2][224];
} newest_lines;

void video_newest_lines_take(void)
{
    const Picture *now = video_between_newest();

    newest_lines.ready = 0;
    if (!video_between_eased())
        return;
    screen_update();
    newest_lines.bands = now->race.on && (now->race.split || g.line_effects.window_bands);
    if (newest_lines.bands)
        window_band_values(newest_lines.band[0], newest_lines.band[1], newest_lines.band[2], newest_lines.band[3]);
    newest_lines.course = now->race.on && now->race.course_screen;
    newest_lines.wipe = newest_lines.course && g.line_effects.course_wipe;
    if (newest_lines.course)
        course_scroll_values(newest_lines.scroll);
    if (newest_lines.wipe)
        course_wipe_values(newest_lines.wipe_edges[0], newest_lines.wipe_edges[1]);
    newest_lines.ready = 1;
}

/* The window bands: a row's edges for each line of the table. */
static void window_lines_send(void)
{
    int32_t l1[224], r1[224], l2[224], r2[224];

    window_band_values(l1, r1, l2, r2);
    if (newest_lines.ready && newest_lines.bands) {     /* the bands' edges as they move, between updates */
        tween_lines(l1, newest_lines.band[0], 224, LINE_EDGE_FAR, 0);
        tween_lines(r1, newest_lines.band[1], 224, LINE_EDGE_FAR, 0);
        tween_lines(l2, newest_lines.band[2], 224, LINE_EDGE_FAR, 0);
        tween_lines(r2, newest_lines.band[3], 224, LINE_EDGE_FAR, 0);
    }
    nshvc_lines(0, 224, NSHVC_LINE_WIN1_LEFT, l1);
    nshvc_lines(0, 224, NSHVC_LINE_WIN1_RIGHT, r1);
    nshvc_lines(0, 224, NSHVC_LINE_WIN2_LEFT, l2);
    nshvc_lines(0, 224, NSHVC_LINE_WIN2_RIGHT, r2);
}

/* The fixed colour by line from its table: each entry a line count and a
   byte naming colour channels, added on top of what the rows above left. */
static void fixed_line_values(uint16_t start, int32_t *v)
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

static void fixed_lines_send(uint16_t start)
{
    int32_t v[224];

    fixed_line_values(start, v);
    nshvc_lines(0, 224, NSHVC_LINE_FIXED, v);
}

/* The lower half of a two-player screen: from row 112 its colours and fixed
   colour (its backdrop is in the draw list); the sprites from row 15's column 239. */
static void split_half_send(void)
{
    int r;

    nshvc_line(0, NSHVC_LINE_SPRITES_MAIN, 0);
    nshvc_line_from(15, 239, NSHVC_LINE_SPRITES_MAIN, 1);
    for (r = 0; r < 3; r++)
        nshvc_line(112, (nshvc_line_field)(NSHVC_LINE_PALETTE + 0xE1 + r), pic.race.colours_kept[1][r]);
    nshvc_line(112, (nshvc_line_field)(NSHVC_LINE_PALETTE + 0), pic.race.colour_0[1]);
    nshvc_line(112, NSHVC_LINE_FIXED, pic.race.fixed[1]);
}

static void list_only(nshvc_draw_list d);

/* The course screen's and the results' pieces: the race's table as each update's upload left it (OamDmaAll,
   race_pieces_uploaded), the last two kept. A picture between updates shows the update before's, each piece
   that kept its look eased toward its place at the newest. */
static struct {
    uint32_t update;
    nshvc_sprite s[128];
} pieces_kept[2];
static uint32_t pieces_updates;

void race_screen_pieces_keep(void)
{
    pieces_kept[0] = pieces_kept[1];
    pieces_kept[1].update = ++pieces_updates;
    memcpy(pieces_kept[1].s, race_pieces_uploaded(), sizeof pieces_kept[1].s);
}

static const nshvc_sprite *race_screen_pieces(void)
{
    static nshvc_sprite out[128];
    float t = video_between();
    int i;

    if (!video_between_eased() || pieces_kept[1].update != pieces_updates || pieces_kept[0].update + 1 != pieces_updates)
        return race_pieces_uploaded();
    for (i = 0; i < 128; i++) {
        const nshvc_sprite *a = &pieces_kept[0].s[i], *b = &pieces_kept[1].s[i];

        out[i] = *a;
        if (a->tiles.id == b->tiles.id && a->tile == b->tile && a->width == b->width && a->height == b->height &&
            a->palette == b->palette && a->priority == b->priority && a->hflip == b->hflip && a->vflip == b->vflip) {
            out[i].x = (int16_t)tween_position(a->x, b->x, t, 32);
            out[i].y = (int16_t)tween_position(a->y, b->y, t, 32);
        }
    }
    return out;
}

/* the race's table's pieces as a screen's pieces; placed: their places already on the screen */
static void pieces_from_slots(Pieces *out, const nshvc_sprite *in, uint32_t n, int placed)
{
    const ScreenShape *sh = screen_shape();
    uint32_t i;

    out->count = 0;
    out->art = n ? in[0].tiles : (nshvc_tiles){ 0 };
    for (i = 0; i < n && i < PIECES_MAX; i++) {
        Piece *p = &out->p[out->count++];

        p->x = (int16_t)(in[i].x - (placed ? sh->origin_x : 0));
        p->y = (int16_t)(in[i].y - (placed ? sh->origin_y : 0));
        p->w = (uint8_t)in[i].width;
        p->h = (uint8_t)in[i].height;
        p->art = (uint16_t)in[i].tile;
        p->colours = (uint8_t)in[i].palette;
        p->depth = (uint8_t)in[i].priority;
        p->hflip = (uint8_t)in[i].hflip;
        p->vflip = (uint8_t)in[i].vflip;
        p->key = (uint16_t)i;
    }
}

/* the light a screen's maths gives inside its window: the grey `level` added or taken away, halved or not */
static Light maths_light(int on, int subtract, int half, uint16_t tint)
{
    Light l = { LIGHT_NONE, tint };

    if (on)
        l.how = (uint8_t)((subtract ? LIGHT_TAKE : LIGHT_ADD) | (half ? LIGHT_HALF : 0));
    return l;
}

/* what a screen draws over a part of it, and in which light inside its shape */
typedef struct {
    int kind;                           /* 0 colour, 1 map, 2 image, 3 pieces */
    MapPicture *map;
    int front, x, y;
    nshvc_image image;
    const Pieces *pieces;
    int depth;
    uint16_t colour;
    Light in, out;
} Part2D;

static void part_draw(Box b, int inside, void *ctx)
{
    const Part2D *d = (const Part2D *)ctx;
    Light l = inside ? d->in : d->out;

    switch (d->kind) {
    case 0: s2d_fill(b, d->colour, l); break;
    case 1: s2d_map_draw(d->map, d->front, b, d->x, d->y, l); break;
    case 2: s2d_image_draw(d->image, b, l); break;
    default: s2d_pieces(d->pieces, d->depth, b, l); break;
    }
}

/* The course screen over the whole window, drawn from its own state: the
   static over the whole screen (the 3D's picture of it), the cards and
   records' rows kept to the original's picture, at their places by band
   (course_scroll_values), the screen's pieces from row 55. Inside the wipe
   (its rows' edges, course_wipe_values; the zoom to the records' box, the
   box, the previews' bands) the grey level is added or taken from what the
   wipe's maths names; the wipe out of the screen (state $0A) stretched over
   the whole screen and taken from everything (course_wipe.c). */
static void course_screen_draw(const ScreenShape *sh)
{
    static Pieces pieces;
    int32_t v[224], l1[224], r1[224];
    uint8_t level = windows.fixed_level & 31, layers = windows.maths.layers;
    uint16_t grey = (uint16_t)(level | level << 5 | level << 10);
    Light dark = maths_light(layers != 0, windows.maths.subtract, windows.maths.half, grey), none = { 0, 0 };
    int out = g.line_effects.course_wipe && g.course_screen_state == 0x0A, r, r0, k;
    MapPicture *cards = NULL;
    nshvc_image fuzz = s2d_list_image(0, fx_draw_picture(0));
    Box keep, pieces_box;
    Shape wipe;
    Part2D d;

    s2d_begin(sh, pic.brightness, pic.palette);
    cards = s2d_map(race_video.course_tiles, race_video.course_map, COLOURS_16, 0);
    pieces_from_slots(&pieces, race_screen_pieces(), 128, 0);
    keep = s2d_original();
    pieces_box = s2d_cut(keep, s2d_rows(55, 224));
    course_scroll_values(v);
    if (newest_lines.ready && newest_lines.course)     /* the bands' places as they move, between updates */
        tween_lines(v, newest_lines.scroll, 224, 0, TWEEN_SCROLL);
    memset(&wipe, 0, sizeof wipe);
    if (g.line_effects.course_wipe) {
        course_wipe_values(l1, r1);
        if (newest_lines.ready && newest_lines.wipe) {  /* the wipe as it moves, between updates */
            tween_lines(l1, newest_lines.wipe_edges[0], 224, LINE_EDGE_FAR, 0);
            tween_lines(r1, newest_lines.wipe_edges[1], 224, LINE_EDGE_FAR, 0);
        }
        if (out) {
            Box boxes[SHAPE_RUNS];
            int n = course_wipe_boxes(l1, r1, boxes, SHAPE_RUNS);

            for (k = 0; k < n; k++)
                shape_add(&wipe, boxes[k]);
            dark = maths_light(level != 0, 1, 0, grey);     /* the wipe out: taken from everything */
        } else {
            course_wipe_forget();
            for (r0 = 0; r0 < 224; r0 = r) {
                for (r = r0 + 1; r < 224 && l1[r] == l1[r0] && r1[r] == r1[r0]; r++)
                    ;
                if (l1[r0] <= r1[r0])
                    shape_add(&wipe, (Box){ sh->origin_x + l1[r0], sh->origin_y + r0, sh->origin_x + r1[r0] + 1,
                                            sh->origin_y + r });
            }
        }
    } else {
        course_wipe_forget();
    }
    /* back to front: the colour behind, the cards' cells behind, the deepest pieces, the static, the pieces of
       depth 1, the cards' cells in front, the pieces in front */
    memset(&d, 0, sizeof d);
    d.colour = pic.palette[0];
    d.in = (out || (layers & 0x20)) ? dark : none;
    s2d_parts(s2d_whole(), &wipe, part_draw, &d);
    for (k = 0; k < 2; k++) {
        memset(&d, 0, sizeof d);
        d.kind = 1;
        d.map = cards;
        d.front = k;
        d.in = (out || (layers & 2)) ? dark : none;
        for (r0 = 0; r0 < 224; r0 = r) {
            for (r = r0 + 1; r < 224 && v[r] == v[r0]; r++)
                ;
            d.x = 0;
            d.y = v[r0] + 1;
            s2d_parts(s2d_cut(keep, s2d_rows(r0, r)), &wipe, part_draw, &d);
        }
        memset(&d, 0, sizeof d);
        d.kind = 3;
        d.pieces = &pieces;
        d.depth = 2 * k;
        d.in = (out || (layers & 0x10)) ? dark : none;
        s2d_parts(pieces_box, &wipe, part_draw, &d);
        if (k == 0 && fuzz.id) {
            memset(&d, 0, sizeof d);
            d.kind = 2;
            d.image = fuzz;
            d.in = (out || (layers & 1)) ? dark : none;
            s2d_parts(s2d_whole(), &wipe, part_draw, &d);
        }
        memset(&d, 0, sizeof d);
        d.kind = 3;
        d.pieces = &pieces;
        d.depth = 2 * k + 1;
        d.in = (out || (layers & 0x10)) ? dark : none;
        s2d_parts(pieces_box, &wipe, part_draw, &d);
    }
    bands_overlay_off();
    list_only(s2d_end());
}

/* One player, the per-line tables the original turned on in $0D45: BG1 off
   in the middle rows (channel 1, the table RaceHudSetup builds: $20 lines
   $13, $80 lines $12, then $13), the gradient (channels 2 and 3), the window
   bands (4), the fixed colour's bands (5). Two players have them all on. */
static void race_lines_send(void)
{
    int one = !pic.race.split;

    blank_lines_send();
    if (!one || g.line_effects.sky)
        gradient_lines_send();
    if (!one || g.line_effects.window_bands)
        window_lines_send();
    if (g.line_effects.fixed_bands)
        fixed_lines_send(pic.blend.fixed_bgr15);
    if (one && g.line_effects.results_bg1_off) {
        nshvc_line(0, NSHVC_LINE_MAIN + 0, 1);
        nshvc_line(32, NSHVC_LINE_MAIN + 0, 0);
        nshvc_line(160, NSHVC_LINE_MAIN + 0, 1);
    }
    if (one && g.results_page_shown) {
        /* BG2's map is the 32 x 32 page at $5C00: the backdrop map's second
           page, wrapping at 256 lines and columns */
        int32_t y[224];
        int r, sy = pic.race.backdrop_y[0];

        for (r = 0; r < 224; r++)
            y[r] = 256 + ((sy + r + 1) & 255) - (r + 1);
        nshvc_lines(0, 224, (nshvc_line_field)(NSHVC_LINE_SCROLL_Y + 1), y);
        nshvc_line(0, (nshvc_line_field)(NSHVC_LINE_SCROLL_X + 1), pic.race.backdrop_x[0] & 255);
    }
    if (!one)
        split_half_send();
}

/* ---- the one-player race in the whole window ---- */

/* The engine's origin stays at the screen's top left: the original's 256 x
   224 is placed here, in the layers' scrolls and the lines' numbers, so
   that every row of the screen can take its own sky. */

/*
 * Colour 1 as the race screen shows it on screen row `row` (the screen's
 * pixels, as screen_shape gives them) in player `panel`'s view, for the
 * picture being drawn: what the 3D's ground lays its marks over. The full
 * windows read the day and night lists by the row's height from the 3D's
 * horizon (race_full_sky_colour, race_two_sky_colour), the one player's
 * showing colour 1 itself while the sky's lines are off; the original's
 * screens read their bands by line. Rows past a band's end give its last.
 */
uint16_t race_ground_colour(int panel, float row)
{
    const Game *w = video_between_g();  /* the picture's game state, asked during the 3D's compose too */
    int r = (int)floorf(row), line = r - screen_shape()->origin_y;

    if (race_two_full_window())
        return race_two_sky_colour(panel, r);
    if (pic.race.split)
        return band_line_colour(line);
    if (!w->line_effects.sky)
        return pic.palette[1];
    if (pic.race.on && !pic.race.course_screen && !w->results_page_shown)    /* race_full_window's, with the picture's state */
        return race_full_sky_colour(r);
    return band_line_colour(line);
}

/* Whether each window of the band table covers any of the screen: the
   original's windows were the view's opening (or nothing), and with no
   bezel the view is the whole screen, so a window of the view covers
   everything and one of nothing covers nothing. */
static void full_windows(nshvc_windows *w, int width)
{
    int band, line = 0, cover[2] = { 0, 0 }, i;

    for (band = 0; band < WINDOW_BANDS_MAX && windows.band[band].lines && line < 224; band++) {
        uint8_t c = windows.band[band].lines;
        int repeat = c >= 0x81, n = repeat ? c - 0x80 : c, k;
        const WindowEdges *e = windows.band[band].edges;

        for (k = 0; k < n && line < 224; k++, line++) {
            cover[0] |= e->left1 <= e->right1;
            cover[1] |= e->left2 <= e->right2;
            if (repeat)
                e = window_edges_next(windows.band[band].edges, k + 1);
        }
    }
    for (i = 0; i < 2; i++) {
        w->w[i].left = cover[i] ? 0 : 1;
        w->w[i].right = cover[i] ? width - 1 : 0;
    }
}

static int bands_full(nshvc_windows *w);

/* A draw list as layer n, on the main screen. */
static void list_layer(int n, nshvc_draw_list d)
{
    nshvc_layer l;

    memset(&l, 0, sizeof l);
    l.enabled_main = d.id != 0;
    l.draw_list = d;
    l.tile_size = 8;
    l.mosaic = 1;
    l.wrap = 1;
    nshvc_layer_set((uint8_t)n, &l);
}

/* A screen that is the game's own 2D alone (screen_2d.c): its one list,
   and nothing else of the engine's picture: no tile layers, sprites, windows
   or colour maths. The palette goes on for the 3D's indexed images. */
static void list_only(nshvc_draw_list d)
{
    nshvc_windows w;
    nshvc_blend b;
    int k;

    nshvc_mode_set(1, 0, 0);
    list_layer(0, d);
    for (k = 1; k < 4; k++)
        list_layer(k, (nshvc_draw_list){ 0 });
    memset(&w, 0, sizeof w);
    memset(&b, 0, sizeof b);
    nshvc_windows_set(&w);
    nshvc_blend_set(&b);
    nshvc_palette_write(0, 256, pic.palette);
    nshvc_sprites_show(0, 0);
    nshvc_sprites_set(pic.sprites, 0, 0);
}

/* One player in the whole window: the game's own 2D and the 3D, three
   draw lists in order (mode 1 puts BG1's list over BG2's over BG3's): the
   HUD (race_hud.c: the panel boxes and the readouts, from the race's state), the 3D, the sky and hills
   (backdrop.c). The windows and colour maths the game set for BG1 and BG2
   go to the layers that now hold them. The HUD takes none: it sits over
   the picture whatever the race's lighting does to the 3D (Jeff,
   2026-12-16: "the HUD should always sit as the last layer on the screen,
   not effected by 3d scene rendering"). */
static void full_window_draw(const ScreenShape *sh)
{
    static int32_t rows[1024];
    nshvc_windows w = pic.windows, lw;
    nshvc_blend b = pic.blend;
    int r, k;
    static const int from[5] = { -1, 0, 1, -1, -1 };    /* each layer's settings: the HUD none, the 3D BG1's, the backdrop BG2's */

    nshvc_mode_set(1, 0, 0);            /* the order above, whatever the race's own mode and BG3 setting */
    list_layer(0, race_hud_draw());
    list_layer(1, pic.bg[0].draw_list);
    list_layer(2, backdrop_draw());
    list_layer(3, (nshvc_draw_list){ 0 });
    if (!bands_full(&w) && g.line_effects.window_bands)
        full_windows(&w, sh->width);
    lw = w;
    for (k = 0; k < 5; k++) {
        lw.layer_use[k] = from[k] < 0 ? 0 : w.layer_use[from[k]];
        lw.mask_main[k] = from[k] < 0 ? 0 : w.mask_main[from[k]];
        lw.mask_sub[k] = from[k] < 0 ? 0 : w.mask_sub[from[k]];
    }
    nshvc_windows_set(&lw);
    b.layers = (uint8_t)((pic.blend.layers & 1) << 1 | (pic.blend.layers >> 1 & 1) << 2 | (pic.blend.layers & 0x20));
    nshvc_blend_set(&b);
    nshvc_palette_write(0, 256, pic.palette);
    nshvc_sprites_show(0, 0);
    nshvc_sprites_set(pic.sprites, 0, 0);    /* no sprites: the HUD is the game's own list */
    if (g.line_effects.fixed_bands) {
        int32_t lines[224];

        fixed_line_values(pic.blend.fixed_bgr15, lines);
        for (r = 0; r < sh->height; r++) {
            int line = r - sh->origin_y;

            rows[r] = lines[line < 0 ? 0 : line > 223 ? 223 : line];
        }
        nshvc_lines(0, (uint32_t)sh->height, NSHVC_LINE_FIXED, rows);
    }
}

/* Two players in the whole window: each player's sky, hills and 3D in the
   list on BG2; the boxes and the pieces in them in a list of their own on
   BG1, over the 3D and under the sprites (race_two_boxes_list), with the
   sprites' windows and colour maths, not BG1's: the race's lighting on the
   3D never reaches them, the openings and closings that take the sprites
   take them too (Jeff, 2026-12-16: "the HUD should always sit as the last
   layer on the screen, not effected by 3d scene rendering"); the sprites
   placed by player. Above and below, the second player's colours $E1-$E3,
   colour 0 and fixed colour from its rectangle's first row, as the
   original changed them at line 112. */
static void full_two_draw(const ScreenShape *sh)
{
    static nshvc_sprite placed[128];
    nshvc_windows w = pic.windows;
    nshvc_blend b = pic.blend;
    Background none;
    int r;

    memset(&none, 0, sizeof none);
    race_two_player_list();
    list_layer(0, race_two_boxes_list());
    layer_send(1, &pic.bg[1]);
    layer_send(2, &none);
    full_windows(&w, sh->width);
    w.layer_use[0] = w.layer_use[4];
    w.mask_main[0] = w.mask_main[4];
    w.mask_sub[0] = w.mask_sub[4];
    nshvc_windows_set(&w);
    b.layers = (uint8_t)((pic.blend.layers & ~1) | (pic.blend.layers >> 4 & 1));
    nshvc_blend_set(&b);
    nshvc_palette_write(0, 256, pic.palette);
    nshvc_sprites_show(1, 0);
    sprites_place_two(placed, pic.sprites, pic.sprite_count);
    nshvc_sprites_set(placed, pic.sprite_count, 0);
    if (!screen_two_side()) {
        int x, y, wd, ht;

        screen_two_rect(1, &x, &y, &wd, &ht);
        for (r = 0; r < 3; r++)
            nshvc_line((uint32_t)y, (nshvc_line_field)(NSHVC_LINE_PALETTE + 0xE1 + r), pic.race.colours_kept[1][r]);
        nshvc_line((uint32_t)y, (nshvc_line_field)(NSHVC_LINE_PALETTE + 0), pic.race.colour_0[1]);
        nshvc_line((uint32_t)y, NSHVC_LINE_FIXED, pic.race.fixed[1]);
    }
}

static void draw_picture(void);

/* The one-player race's opening and closing bands (WindowBandsAnimate) in
   the whole window: laid as overlays (course_wipe.c bands_overlay), window
   1 then keeps nothing out, the overlays covering what it did. 1 while they
   run. */
static int bands_full(nshvc_windows *w)
{
    int32_t l1[224], r1[224], l2[224], r2[224];

    if (windows.bands_kind || !windows.bands_state || pic.race.split) {
        bands_overlay_off();
        return 0;
    }
    window_band_values(l1, r1, l2, r2);
    bands_overlay(l1, r1);
    w->w[0].left = 1;
    w->w[0].right = 0;
    return 1;
}

/* The one-player results' page in the whole window (Jeff, 2026-11-17,
   GitHub issue 8: "make the results screen properly resolution agnostic
   just like the rest of the game/menus", the blue texture full screen, the
   frame's grey and dark grey gone), drawn from its own state: the blue
   texture over the screen with the box's entries at the original's place
   (race_results_map), the panel row's boxes (race_results_list), the
   pieces (sprites_place_results puts them on the screen), back to front as
   the original stacked them (the page's car over the page and under the
   panel's boxes). The fixed colour's bands by row (its fades) on what the
   maths names; the page's opening and closing bands black over everything,
   stretched over the screen (course_wipe.c bands_boxes). */
/* the fixed colour the race's colour bytes name (each byte: its channel bits 5-7, its level) */
static uint16_t fixed_of_colours(const uint8_t *c)
{
    int i, r = 0, gc = 0, b = 0;

    for (i = 0; i < 3; i++) {
        if (c[i] & 0x80)
            b = c[i] & 31;
        if (c[i] & 0x40)
            gc = c[i] & 31;
        if (c[i] & 0x20)
            r = c[i] & 31;
    }
    return (uint16_t)(r | gc << 5 | b << 10);
}

static void results_page_draw(const ScreenShape *sh)
{
    static nshvc_sprite placed[128];
    static Pieces pieces;
    int32_t l1[224], r1[224], l2[224], r2[224], fixed[224];
    uint32_t n = 128;
    int at = race_results_map_box_at(), page_x = at + pic.race.backdrop_x[0], page_y = at + pic.race.backdrop_y[0] + 1;
    int fades = g.line_effects.fixed_bands && windows.setup_maths.layers, r, r0, k;
    MapPicture *page;
    nshvc_image boxes_image;

    s2d_begin(sh, pic.brightness, pic.palette);
    page = s2d_map(race_video.tiles, race_results_map(), COLOURS_16, 0);
    boxes_image = s2d_list_image(0, race_results_list());
    sprites_place_results(placed, race_screen_pieces(), n);
    pieces_from_slots(&pieces, placed, n, 1);
    if (fades)
        fixed_line_values(fixed_of_colours(windows.colours), fixed);
    /* row runs in the same light: back to front, the colour behind, the page's cells behind, the deepest
       pieces, the panel's boxes, the pieces of depth 1, the page's cells in front, the pieces in front */
    for (r0 = 0; r0 < 224; r0 = r) {
        Box rows;
        Light l = { LIGHT_NONE, 0 }, pl;

        for (r = r0 + 1; r < 224 && (!fades || fixed[r] == fixed[r0]); r++)
            ;
        rows = s2d_rows(r0, r);
        if (fades)
            l = maths_light(1, windows.setup_maths.subtract, windows.setup_maths.half, (uint16_t)fixed[r0]);
        pl.how = (uint8_t)(windows.setup_maths.layers & 0x10 ? l.how : 0);
        pl.tint = l.tint;
        s2d_fill(rows, pic.palette[0], windows.setup_maths.layers & 0x20 ? l : (Light){ 0, 0 });
        for (k = 0; k < 2; k++) {
            s2d_map_draw(page, k, rows, page_x, page_y, windows.setup_maths.layers & 2 ? l : (Light){ 0, 0 });
            s2d_pieces(&pieces, 2 * k, rows, pl);
            if (k == 0)
                s2d_image_draw(boxes_image, rows, windows.setup_maths.layers & 1 ? l : (Light){ 0, 0 });
            s2d_pieces(&pieces, 2 * k + 1, rows, pl);
        }
    }
    /* the page's opening and closing bands */
    if (!windows.bands_kind && windows.bands_state && !pic.race.split) {
        Box bands[SHAPE_RUNS];
        int nb;

        window_band_values(l1, r1, l2, r2);
        nb = bands_boxes(l1, r1, bands, SHAPE_RUNS);
        for (k = 0; k < nb; k++)
            s2d_fill(bands[k], 0, (Light){ LIGHT_BLACK, 0 });
    }
    bands_overlay_off();
    list_only(s2d_end());
}

/* A menu screen over the whole window (logo, title, loader, the course
   menu, the championship's close), drawn from its own state (menu_draw.c). */
static void menu_full_draw(const ScreenShape *sh)
{
    bands_overlay_off();
    list_only(menu_draw(sh));
}

/* The picture: between two updates the update before's game state drawn
   (video_between_world_in), its moving per-line tables eased towards the
   newest world's (video_newest_lines_take). */
void video_draw(void)
{
    video_between_world_in();
    draw_picture();
    video_between_world_out();
}

static void draw_picture(void)
{
    nshvc_screen s;
    const ScreenShape *sh;
    int i, full, menu_full, course_full, results;

    screen_update();
    sh = screen_shape();
    full = race_full_window() || race_two_full_window();
    menu_full = pic.fills_window && !pic.race.on;
    course_full = pic.race.on && pic.race.course_screen;   /* drawn from its own state (course_screen_draw) */
    memset(&s, 0, sizeof s);
    results = race_results_page();
    s.width = full || menu_full || course_full || results ? sh->width : 256;
    s.height = full || menu_full || course_full || results ? sh->height : 224;
    s.origin_x = menu_full || course_full || results ? sh->origin_x : 0;   /* the race places its own (full_window_draw) */
    s.origin_y = menu_full || course_full || results ? sh->origin_y : 0;
    s.brightness = menu_full || course_full || results ? 15 : pic.brightness;     /* their fades are their own (screen_2d.c) */
    s.blank = pic.blank;
    nshvc_screen_set(&s);
    if (!(course_full && g.line_effects.course_wipe))
        course_wipe_forget();           /* the wipe's start box only while it runs, blank or not */
    if (pic.blank)
        return;
    /* The race keeps mode 1 for its draw list (race_screen_layers); the
       results' page has no list and BG2's page at priority 0, so it takes the
       original's mode 3: the page's sprites (the car, priority 1) over the
       page and under the frame, as they showed. */
    nshvc_mode_set(results ? 3 : pic.mode, pic.bg3_priority, 0);
    {
        nshvc_limits l;

        memset(&l, 0, sizeof l);
        nshvc_limits_set(&l);
    }
    if (results) {
        results_page_draw(sh);
        return;
    }
    if (menu_full) {
        menu_full_draw(sh);
        return;
    }
    if (course_full) {
        course_screen_draw(sh);
        return;
    }
    if (!(full && !pic.race.split))
        bands_overlay_off();            /* the bands' overlays only on the one-player race's screens */
    if (full) {
        if (pic.race.split)
            full_two_draw(sh);
        else
            full_window_draw(sh);
        return;
    }
    if (pic.race.on && pic.race.split && !pic.race.course_screen)
        race_two_player_list();
    for (i = 0; i < 3; i++)
        set_background(i);
    nshvc_windows_set(&pic.windows);
    nshvc_blend_set(&pic.blend);
    nshvc_palette_write(0, 256, pic.palette);
    nshvc_sprites_show((pic.main_screen >> 4) & 1, (pic.sub_screen >> 4) & 1);
    nshvc_sprites_set(pic.sprites, pic.sprite_count, 0);
    if (pic.race.on)
        race_lines_send();
}
