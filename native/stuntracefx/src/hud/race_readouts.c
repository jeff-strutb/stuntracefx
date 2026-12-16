/*
 * race_readouts.c: the one-player race's readouts drawn from the race's
 * state (Jeff, 2026-12-16: the 2D rewrite): the speed and its MPH, the
 * rank and the tries left (REST), the damage gauge, the boost row and the
 * race time. Each is laid out on the original's 256 x 224 screen, as the
 * original laid it, and placed for the window as the panels are: a piece
 * in the panel band with the box under it and down to the window's
 * bottom; the time on the outermost right box's edge, the boost row on the
 * outermost left one's (screen_hud_edge_x).
 *
 * What it reads:
 * - the speed: status_level[0], three digits;
 * - the rank as the HUD last took it (hud_rank: player_rank[0] at the
 *   set-up and each frame after, 1 on a course with the time set), which
 *   the race resets to 0 until its first count; the tries left as the HUD
 *   was set up (hud_rest);
 * - the damage: gauge_one[0] (0-63) on a bar of four 16 x 16 cells at
 *   gauge_place[0], [2], the marker on it;
 * - the boost: kept_enable[0] on a bar of six 8 x 8 cells at gauge_place[4],
 *   [6], with its caps and the word BOOST; the row slides in from the
 *   left as gauge_place[4] rises to $1F at the start;
 * - the time: clock_minutes, clock_seconds and the hundredths (the high
 *   byte of clock_fraction), all BCD, at hud_marker_x, which slides in from
 *   the right to $AC at the start.
 * The gauges show the values HudGaugesPanelB last took (hud_damage_held,
 * hud_boost_held): it follows them while panel B is in (end_panel_in) and
 * the last stay after, as the original's sprites kept them; before it
 * first runs the bars show empty. Out of sight: the time while
 * the HUD holds (hud_hold, the lap's own display) and the time and boost
 * row where the original moved their sprites off the screen
 * (hud_time_hidden, hud_boost_hidden); the panel band's in the ending.
 *
 * The glyphs are the race art's characters: a digit d is 2d over 2d + 1.
 * Not yet here, still drawn from the sprite table: the start lamp, the
 * map and its markers, Stunt Trax's score and the best times.
 */
#include "data/video_tables.h"
#include "hud/race_readouts.h"
#include "race/race.h"
#include "system/state.h"
#include "video/video.h"

enum {
    PANEL_TOP = 161,                    /* the panel band: a piece reaching below this goes with the boxes */
    VIEW_X = 24, VIEW_W = 208, VIEW_Y = 32, VIEW_H = 128,   /* the original's view: a readout on its rows shows only inside it */
    SPEED_X = 16, DIGIT_Y = 184,        /* the speed's digits, each 8 x 16 */
    MPH_X = 40, MPH_Y = 191, MPH_NAME = 22,
    RANK_X = 170, REST_X = 230,
    DAMAGE_EMPTY = 34,                  /* a 16 x 16 cell of the damage bar, empty */
    BOOST_Y = 0x93, BOOST_EMPTY = 31,   /* an 8 x 8 cell of the boost bar, empty */
    BOOST_CAP = 29, BOOST_WORD = 26,    /* the row's end caps (the right flipped), the word's three characters */
    TIME_Y = 140, TIME_TICK = 20, TIME_TICKS = 21,
    TIME_LAST_X = 0xAC + 0x2E,          /* the hundredths' last digit's left column once the time is in */
    MAP_END_X = 0x1F - 8,               /* the boost row's left cap once in */
    MAP_FRAME_X = 0x2A - 0x0D,          /* the course map's frame once in (it stays in the sprite table) */
    MAP_FRAME_TOP = 72, MAP_FRAME_BOTTOM = 76
};

static HudGlyph *out_at;
static int out_n, out_max;

/* the columns of character `name` holding a pixel, bit 7 the leftmost */
static unsigned columns_of(unsigned name)
{
    return race_art_columns(0x200u + name);
}

/* the first and last columns holding a pixel of a size x size block from `name` (unflipped): 0 if none */
static int inked(unsigned name, int size, int *first, int *last)
{
    int c, r, x;

    *first = size * 8;
    *last = -1;
    for (c = 0; c < size; c++) {
        unsigned mask = 0;

        for (r = 0; r < size; r++)
            mask |= columns_of((name & 0x100u) | (((name & 0xF0u) + (unsigned)r * 16u) & 0xF0u) | ((name + (unsigned)c) & 0x0Fu));
        for (x = 0; x < 8; x++)
            if (mask & (0x80u >> x)) {
                *first = c * 8 + x < *first ? c * 8 + x : *first;
                *last = c * 8 + x > *last ? c * 8 + x : *last;
            }
    }
    return *last >= 0;
}

static void put(unsigned name, int size, int palette, int hflip, int vflip, int x, int y)
{
    HudGlyph *o;

    if (out_n >= out_max)
        return;
    o = &out_at[out_n++];
    o->name = (uint16_t)(name & 0x1FF);
    o->size = (uint8_t)size;
    o->palette = (uint8_t)palette;
    o->hflip = (uint8_t)hflip;
    o->vflip = (uint8_t)vflip;
    o->x = x;
    o->y = y;
}

/* a tile and attribute word, as the HUD's tables hold them */
static void put_word(uint16_t word, int size, int x, int y)
{
    uint8_t a = (uint8_t)(word >> 8);

    put((unsigned)(a & 1) << 8 | (word & 0xFFu), size, (a >> 1) & 7, (a >> 6) & 1, (a >> 7) & 1, x, y);
}

/* a place word (X low, Y high) to the screen's lines: Y $F0 on lies above the top, as the original's did */
static int x_of(uint16_t w) { return w & 0xFF; }
static int y_of(uint16_t w) { int y = w >> 8; return y >= 240 ? y - 256 : y; }

/* on the original's screen at all, and for a piece on the view's rows, inside the view */
static int on_screen(int x, int y, int size, int view_rows)
{
    int s = size * 8;

    if (y < 16 || y >= 208 || y + s <= 16 || x + s <= 0 || x >= 256)
        return 0;
    if (view_rows && y >= VIEW_Y && y + s <= VIEW_Y + VIEW_H && (x + s <= VIEW_X || x >= VIEW_X + VIEW_W))
        return 0;
    return 1;
}

/* ---- placing ---- */

/* The glyphs from `first` on, a readout in the panel band: each by the box under its middle (screen_anchor_x),
   else by the readout's own columns; down to the window's bottom. In the ending (no panels) none shows. */
static void place_panel(int first)
{
    const PanelBoxes *boxes = race_panel_boxes();
    int i, b, x0 = 0x7FFF, x1 = -0x7FFF, k = first, dy = screen_bottom_shift();

    for (i = first; i < out_n; i++) {
        int s = out_at[i].size * 8;

        x0 = out_at[i].x < x0 ? out_at[i].x : x0;
        x1 = out_at[i].x + s - 1 > x1 ? out_at[i].x + s - 1 : x1;
    }
    for (i = first; i < out_n; i++) {
        HudGlyph o = out_at[i];
        int centre = o.x + o.size * 4, dx = screen_anchor_x(x0, x1);

        if (race_ending_running() || !on_screen(o.x, o.y, o.size, 0))
            continue;
        for (b = 0; b < boxes->count; b++)
            if (centre >= boxes->x0[b] && centre <= boxes->x1[b])
                dx = screen_anchor_x(boxes->x0[b], boxes->x1[b]);
        o.x += dx;
        o.y += dy;
        out_at[k++] = o;
    }
    out_n = k;
}

/* The glyphs from `first` on, a readout on the view's rows against one side's outermost box: its outermost
   column `column` (side < 0 its leftmost, else its rightmost) on that box's edge; up or down by its middle. */
static void place_edge(int first, int side, int column)
{
    int i, k = first, y0 = 0x7FFF, y1 = -0x7FFF, dx = screen_hud_edge_x(side, column), dy;

    for (i = first; i < out_n; i++)
        if (on_screen(out_at[i].x, out_at[i].y, out_at[i].size, 1)) {
            y0 = out_at[i].y < y0 ? out_at[i].y : y0;
            y1 = out_at[i].y + out_at[i].size * 8 - 1 > y1 ? out_at[i].y + out_at[i].size * 8 - 1 : y1;
        }
    if (y1 < y0) {
        out_n = first;
        return;
    }
    dy = screen_anchor_y(y0, y1);
    for (i = first; i < out_n; i++) {
        HudGlyph o = out_at[i];

        if (!on_screen(o.x, o.y, o.size, 1))
            continue;
        o.x += dx;
        o.y += dy;
        out_at[k++] = o;
    }
    out_n = k;
}

/* ---- the readouts ---- */

/* a digit, 8 x 16: its top at y, its bottom at y + 8 */
static void digit(unsigned d, int x, int y)
{
    put(d * 2, 1, 3, 0, 0, x, y);
    put(d * 2 + 1, 1, 3, 0, 0, x, y + 8);
}

static void speed(void)
{
    int first = out_n, n = g.status_level[0], k;

    digit((unsigned)(n / 100), SPEED_X, DIGIT_Y);
    digit((unsigned)(n / 10 % 10), SPEED_X + 8, DIGIT_Y);
    digit((unsigned)(n % 10), SPEED_X + 16, DIGIT_Y);
    for (k = 0; k < 3; k++)
        put(MPH_NAME + (unsigned)k, 1, 3, 0, 0, MPH_X + 8 * k, MPH_Y);
    place_panel(first);
}

static void rank_and_rest(void)
{
    int first;

    if (g.hud_mode != 0 || g.race_skipped)
        return;
    first = out_n;
    digit(g.hud_rank, RANK_X, DIGIT_Y);
    place_panel(first);
    first = out_n;
    digit(g.hud_rest, REST_X, DIGIT_Y);
    place_panel(first);
}

static void damage(void)
{
    uint16_t pos = (uint16_t)(g.gauge_place[2] << 8 | g.gauge_place[0]), v;
    int first = out_n, i;

    if (!g.hud_gauges_held) {
        /* empty: its cells as the HUD's list set them, before the bar was first drawn */
        put(DAMAGE_EMPTY, 2, 3, 0, 0, 80, 184);
        put(DAMAGE_EMPTY, 2, 3, 0, 0, 96, 184);
        put(DAMAGE_EMPTY, 2, 3, 0, 0, 104, 184);
        place_panel(first);
        return;
    }
    v = g.hud_damage_held < 0x3F ? g.hud_damage_held : 0x3F;
    for (i = 0; i < 4; i++) {
        uint16_t w = (uint16_t)(pos + 0x10 * i);

        put_word(strip4_tile(v, i), 2, x_of(w), y_of(w));
    }
    if (v >= 0x10)
        put_word(0x3C20, 2, x_of((uint16_t)(v + pos - 0x10)), y_of((uint16_t)(v + pos - 0x10)));
    else
        put_word(0x3622, 2, x_of((uint16_t)(v + pos)), y_of((uint16_t)(v + pos)));
    place_panel(first);
}

/* the leftmost column the course map's side reaches once in: the boost row's left cap's, or the map frame's */
static int map_left(void)
{
    int f, l, left = 0x7FFF;

    if (inked(BOOST_CAP, 1, &f, &l))
        left = MAP_END_X + f;
    if (inked(MAP_FRAME_TOP, 2, &f, &l) && MAP_FRAME_X + f < left)
        left = MAP_FRAME_X + f;
    if (inked(MAP_FRAME_BOTTOM, 2, &f, &l) && MAP_FRAME_X + f < left)
        left = MAP_FRAME_X + f;
    return left == 0x7FFF ? MAP_END_X : left;
}

static void boost(void)
{
    int v = (int8_t)g.gauge_place[4], first = out_n, i, k;
    uint16_t pos = (uint16_t)(g.gauge_place[6] << 8 | g.gauge_place[4]);

    if (g.hud_gauges_held) {
        uint16_t b = g.hud_boost_held, w;

        for (i = 0; i < 6; i++) {
            w = (uint16_t)(pos + 8 * i);
            put_word(strip6_tile(b, i), 1, x_of(w), y_of(w));
        }
        w = (uint16_t)(b >= 8 ? b + pos - 8 : b + pos);
        put_word(b >= 8 ? 0x3C1F : 0x3C1E, 1, x_of(w), y_of(w));
    } else {
        for (i = 0; i < 6; i++)
            put(BOOST_EMPTY, 1, 6, 0, 0, v + 8 * i, y_of(pos));
    }
    if (!g.hud_boost_hidden) {
        put(BOOST_CAP, 1, 6, 0, 0, v - 8, BOOST_Y);
        put(BOOST_CAP, 1, 6, 1, 0, v + 48, BOOST_Y);
        for (k = 0; k < 3; k++)
            put(BOOST_WORD + (unsigned)k, 1, 6, 0, 0, v + 52 + 8 * k, BOOST_Y);
    }
    place_edge(first, -1, map_left());
}

/* the rightmost column the time reaches once in: the hundredths' last digit's, by the widest digit */
static int time_right(void)
{
    int f, l, last = -1;
    unsigned k;

    for (k = 0; k < 20; k++)
        if (inked(k, 1, &f, &l) && l > last)
            last = l;
    return last >= 0 ? TIME_LAST_X + last : TIME_LAST_X + 7;
}

static void race_time(void)
{
    int x = g.hud_marker_x, first = out_n;
    unsigned hund = (unsigned)(g.clock_fraction >> 8) & 0xFF, sec = g.clock_seconds & 0xFF;

    if (g.hud_mode == 1 || g.race_skipped || g.hud_time_hidden || g.hud_hold)
        return;
    digit(g.clock_minutes & 0x0F, x, TIME_Y);
    put(TIME_TICK, 1, 3, 0, 0, x + 8, TIME_Y);
    digit(sec >> 4, x + 14, TIME_Y);
    digit(sec & 0x0F, x + 22, TIME_Y);
    put(TIME_TICKS, 1, 3, 0, 0, x + 30, TIME_Y);
    digit(hund >> 4, x + 38, TIME_Y);
    digit(hund & 0x0F, x + 46, TIME_Y);
    place_edge(first, 1, time_right());
}

int race_readouts(HudGlyph *out, int max)
{
    out_at = out;
    out_n = 0;
    out_max = max;
    speed();
    rank_and_rest();
    damage();
    boost();
    race_time();
    return out_n;
}

int race_readouts_slot(int slot)
{
    if ((slot >= 57 && slot <= 59) || (slot >= 64 && slot <= 86))
        return 1;
    if (slot >= 60 && slot <= 63)
        return g.hud_mode == 0 && !g.race_skipped;
    if (slot >= 116 && slot <= 127)
        return g.hud_mode != 1 && !g.race_skipped;
    return 0;
}
