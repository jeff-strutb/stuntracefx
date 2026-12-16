/*
 * picture.c: the screen, handed to the engine once per picture as the game's
 * own draw lists, each drawn over the one before (nshvc_picture_lists). The
 * palette goes with them for the 3D's indexed images.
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
#include "video/screen_pieces.h"
#include "menu/menu.h"
#include "menu/menu_look.h"
#include "menu/menu_window.h"
#include "video/race_light.h"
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

/* a wipe's edge moving further between updates: set anew */
enum { LINE_EDGE_FAR = 64 };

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
    int ready, course, wipe;
    int32_t scroll[224], wipe_edges[2][224];
} newest_lines;

void video_newest_lines_take(void)
{
    const Picture *now = video_between_newest();

    newest_lines.ready = 0;
    if (!video_between_eased())
        return;
    screen_update();
    newest_lines.course = now->race.on && now->race.course_screen;
    newest_lines.wipe = newest_lines.course && g.line_effects.course_wipe;
    if (newest_lines.course)
        course_scroll_values(newest_lines.scroll);
    if (newest_lines.wipe)
        course_wipe_values(newest_lines.wipe_edges[0], newest_lines.wipe_edges[1]);
    newest_lines.ready = 1;
}

/* Colour 0 over the whole screen: what shows where no list of the picture covers. */
static nshvc_draw_list behind_list(void)
{
    static nshvc_draw_list list;
    const ScreenShape *sh = screen_shape();
    uint32_t r = pic.palette[0] & 31u, gn = (pic.palette[0] >> 5) & 31u, b = (pic.palette[0] >> 10) & 31u;
    nshvc_vertex q[6];
    int i;

    if (!list.id)
        list = nshvc_draw_list_create();
    nshvc_draw_list_clear(list, (uint32_t)sh->width, (uint32_t)sh->height);
    memset(q, 0, sizeof q);
    q[1].x = q[2].x = q[4].x = (float)sh->width;
    q[2].y = q[4].y = q[5].y = (float)sh->height;
    for (i = 0; i < 6; i++)
        q[i].colour = 0xFF000000u | (r << 3 | r >> 2) << 16 | (gn << 3 | gn >> 2) << 8 | (b << 3 | b >> 2);
    nshvc_draw_tris(list, q, 6, NULL);
    return list;
}

/* The picture: colour 0, then these lists (up to 3), each over the one before (one with no id left out), and `over`
   (0xAARRGGBB) blended over them all. */
static void picture_lists(const nshvc_draw_list *d, int n, uint32_t over)
{
    nshvc_draw_list lists[4];
    uint32_t count = 0;
    int k;

    lists[count++] = behind_list();
    for (k = 0; k < n; k++)
        if (d[k].id)
            lists[count++] = d[k];
    nshvc_palette_write(0, 256, pic.palette);   /* the 3D's own colours, through its indexed images */
    nshvc_picture_lists(lists, count, over);
}

/* A screen that is one list of the game's own 2D (screen_2d.c), its light and fade in its colours. */
static void list_only(nshvc_draw_list d)
{
    picture_lists(&d, 1, 0);
}

/* The screen's fade (pic.brightness, 0 dark - 15) as black laid over the race's lists, the HUD with them. */
static uint32_t fade_over(void)
{
    return (uint32_t)((15 - (pic.brightness & 15)) * 17) << 24;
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
    course_pieces(&pieces);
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
    list_only(s2d_end());
}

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

/* One player in the whole window: the game's own 2D and the 3D, three draw
   lists, back to front: the sky and hills (backdrop.c), the 3D, the HUD
   (race_hud.c: the panel boxes and the readouts, from the race's state). The
   race's lighting, opening and closing are the game's own drawing too
   (race_light.c): the lists lit through a shader, or the view shut and a
   colour in its place, the bands' rows in the HUD's list. The HUD sits over
   the picture whatever the lighting does to the 3D (Jeff, 2026-12-16: "the
   HUD should always sit as the last layer on the screen, not effected by 3d
   scene rendering"). */
static void full_window_draw(void)
{
    nshvc_draw_list hud = race_hud_draw(), scene = pic.bg[0].draw_list, back = backdrop_draw(), lists[3];

    race_light_lists(hud, &scene, &back);
    lists[0] = back;
    lists[1] = scene;
    lists[2] = hud;
    picture_lists(lists, 3, fade_over());
}

/* Two players in the whole window: the game's own 2D and the 3D, two draw
   lists, back to front: each player's sky, hills and 3D, lit by player
   (race_light.c), then the HUD (race_two_boxes_list: each player's boxes and
   readouts from the race's state, over a view the lighting shuts or the
   opening's and closing's bands). The HUD never takes the 3D's lighting
   (Jeff, 2026-12-16: "the HUD should always sit as the last layer on the
   screen, not effected by 3d scene rendering"), and each player's colours
   are its own. */
static void full_two_draw(void)
{
    nshvc_draw_list hud, scene, lists[2];

    race_two_player_list();
    hud = race_two_boxes_list();
    scene = pic.bg[1].draw_list;
    race_light_two_scene(&scene);
    lists[0] = scene;
    lists[1] = hud;
    picture_lists(lists, 2, fade_over());
}

static void draw_picture(void);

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

/* The one-player results' page in the whole window (Jeff, 2026-11-17,
   GitHub issue 8: "make the results screen properly resolution agnostic
   just like the rest of the game/menus", the blue texture full screen, the
   frame's grey and dark grey gone), drawn from its own state, back to front
   as the original stacked it: the colour behind, the page's cells behind
   (the blue texture over the screen with the box's entries at the
   original's place, race_results_map), the deepest pieces, the panel row's
   boxes (race_results_list), the pieces of depth 1, the page's cells in
   front, the pieces in front (the page's car, the records' cars, the
   arrows, the words: screen_pieces.c), then the panel row's readouts
   (race_readouts, from the race's state).

   Window 1 as the window setup the picture's frame chose (windows.setup_shown)
   used it, the view's window covering the whole screen when the bands open
   it on any line (race_light.c reads it the same way): setup 0 keeps the
   boxes and the page out inside window 2, setup 8 keeps everything out
   inside window 1, and every setup does its maths (windows.setup_maths) on
   its layers inside window 1, with the fixed colour by row (the level
   table's bands) or the frame's one colour. While the opening and closing
   bands run they are black rectangles over everything instead, the view's
   rows stretched over the screen (course_wipe.c bands_boxes). */
static void results_page_draw(const ScreenShape *sh)
{
    static Pieces pieces;
    int32_t l1[224], r1[224], l2[224], r2[224], fixed[224];
    int at = race_results_map_box_at(), page_x = at + (int16_t)g.backdrop_x[0], page_y = at + (int16_t)g.backdrop_y[0] + 1;   /* results_bg2's */
    int running = !windows.bands_kind && windows.bands_state;
    int open1 = !running && race_window_open(0), open2 = !running && race_window_open(1);
    int setup = windows.setup_shown, lit_setup = setup == 0 || setup == 2 || setup == 4 || setup == 6;
    int shut = setup == 0 ? open2 : !lit_setup && open1;        /* the boxes and the page kept out */
    int pieces_out = !lit_setup && open1;                       /* setup 8: the pieces too */
    uint8_t layers = open1 ? windows.setup_maths.layers : 0;
    int by_row = g.line_effects.fixed_bands, r, r0, k;
    uint16_t one = fixed_of_colours(windows.colours);
    MapPicture *page;
    nshvc_image boxes_image, readouts_image;

    s2d_begin(sh, pic.brightness, pic.palette);
    page = s2d_map(race_video.tiles, race_results_map(), COLOURS_16, 0);
    boxes_image = s2d_list_image(0, race_results_list());
    readouts_image = s2d_list_image(1, race_hud_readouts_draw());
    results_pieces(&pieces);
    if (layers && by_row)
        race_fixed_lines(one, fixed);
    for (r0 = 0; r0 < 224; r0 = r) {
        Box rows;
        Light l = { LIGHT_NONE, 0 }, none = { LIGHT_NONE, 0 }, pl;

        for (r = r0 + 1; r < 224 && (!layers || !by_row || fixed[r] == fixed[r0]); r++)
            ;
        rows = s2d_rows(r0, r);
        if (layers)
            l = maths_light(1, windows.setup_maths.subtract, windows.setup_maths.half,
                            by_row ? (uint16_t)fixed[r0] : one);
        pl = layers & 0x10 ? l : none;
        s2d_fill(rows, pic.palette[0], layers & 0x20 ? l : none);
        for (k = 0; k < 2; k++) {
            if (!shut)
                s2d_map_draw(page, k, rows, page_x, page_y, layers & 2 ? l : none);
            if (!pieces_out)
                s2d_pieces(&pieces, 2 * k, rows, pl);
            if (k == 0 && !shut)
                s2d_image_draw(boxes_image, rows, layers & 1 ? l : none);
            if (!pieces_out)
                s2d_pieces(&pieces, 2 * k + 1, rows, pl);
        }
        if (!pieces_out)
            s2d_image_draw(readouts_image, rows, pl);
    }
    if (running) {
        Box bands[SHAPE_RUNS];
        int nb;

        race_window_lines(l1, r1, l2, r2);
        nb = bands_boxes(l1, r1, bands, SHAPE_RUNS);
        for (k = 0; k < nb; k++)
            s2d_fill(bands[k], 0, (Light){ LIGHT_BLACK, 0 });
    }
    list_only(s2d_end());
}

/* A menu screen over the whole window (logo, title, loader, the course
   menu, the championship's close), drawn from its own state (menu_draw.c). */
static void menu_full_draw(const ScreenShape *sh)
{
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
    int menu_full, course_full;

    screen_update();
    sh = screen_shape();
    menu_full = pic.fills_window && !pic.race.on;
    course_full = pic.race.on && pic.race.course_screen;   /* drawn from its own state (course_screen_draw) */
    memset(&s, 0, sizeof s);
    s.width = sh->width;
    s.height = sh->height;
    nshvc_screen_set(&s);
    if (!(course_full && g.line_effects.course_wipe))
        course_wipe_forget();           /* the wipe's start box only while it runs, blank or not */
    if (pic.blank) {
        nshvc_picture_lists(NULL, 0, 0);
        return;
    }
    if (race_results_page())
        results_page_draw(sh);
    else if (menu_full)
        menu_full_draw(sh);
    else if (course_full)
        course_screen_draw(sh);
    else if (race_two_full_window())
        full_two_draw();
    else if (race_full_window())
        full_window_draw();
    else
        picture_lists(NULL, 0, fade_over());    /* no screen of its own: colour 0 alone, as the stop screen (system/crash.c) */
}
