/*
 * race_two_readouts.c: the two-player race's readouts drawn from the
 * race's state (Jeff, 2026-12-16: the 2D rewrite), each player's as the
 * original laid them on its 256 x 224 screen: the first player's in the
 * top half, the second's in the bottom. Placing them for the window is
 * race_video.c's (two_full_hud): the pieces in a half's boxes go with the
 * boxes, scaled; the others to the player's view.
 *
 * Each player's, from the state the race's routines keep (state.h):
 * - the time as HudDrawTime last drew it in that half (hud_two_time: it
 *   holds while the HUD does, after a lap);
 * - the speed as HudDrawValueB (the first player) and C last drew it
 *   (hud_two_speed): three digits;
 * - the gauges as HudGaugesPanelB and A last drew them, each half every
 *   other frame (hud_two_damage, hud_two_boost, their places): the damage
 *   (gauge_one) on a bar of four 16 x 16 cells, the marker on it; the
 *   boost (kept_enable) on a bar of six 8 x 8 cells, its caps and the word
 *   BOOST; empty as the set-up left them until first drawn; the boost row
 *   put away by Top/BottomGaugeSpritesOff (hud_two_gauges_off);
 * - the course map's frame, and over it the dots as MapMarkersPanelB (the
 *   first player) and A (the second) last plotted them (hud_two_dots);
 * - the start lamp, the 3D's (behind): its housing at hud_slide + $F8 (the
 *   first player's) or + $4A, the lights lit so far (hud_lamp_lights),
 *   turned to go (hud_lamp_go), from when the slide first placed it
 *   (hud_lamp_slid); the housing from its second piece on put away by
 *   Top/BottomHudSpritesOff (hud_two_panel_off).
 * The places are the split screen's set-up's (the course screen's sprite
 * list and RaceHudSetupTwoPlayers), which nothing moves after.
 *
 * In drawing order: the second player's, then the first's; each from the
 * last of the original's sprites to the first, as the first was on top.
 */
#include "data/video_tables.h"
#include "hud/race_readouts.h"
#include "system/state.h"
#include "video/video.h"

static HudGlyph *out_at;
static int out_n, out_max, player;
static uint16_t next_id;

static void put(unsigned name, int size, int palette, int hflip, int behind, int x, int y)
{
    HudGlyph *o;

    if (out_n >= out_max)
        return;
    o = &out_at[out_n++];
    o->id = next_id++;
    o->name = (uint16_t)(name & 0x1FF);
    o->size = (uint8_t)size;
    o->palette = (uint8_t)palette;
    o->hflip = (uint8_t)hflip;
    o->vflip = 0;
    o->player = (uint8_t)player;
    o->behind = (uint8_t)behind;
    o->x = x;
    o->y = y;
}

/* a place word (X low, Y high), Y $F0 on above the top */
static int x_of(uint16_t w) { return w & 0xFF; }
static int y_of(uint16_t w) { int y = w >> 8; return y >= 240 ? y - 256 : y; }

/* a tile and attribute word, as the HUD's tables hold them */
static void put_word(uint16_t word, int size, uint16_t place)
{
    uint8_t a = (uint8_t)(word >> 8);

    if (out_n >= out_max)
        return;
    put((unsigned)(a & 1) << 8 | (word & 0xFFu), size, (a >> 1) & 7, (a >> 6) & 1, 0, x_of(place), y_of(place));
    out_at[out_n - 1].vflip = (uint8_t)((a >> 7) & 1);
}

/* a digit, 8 x 16 */
static void digit(unsigned d, int x, int y)
{
    put(d * 2, 1, 3, 0, 0, x, y);
    put(d * 2 + 1, 1, 3, 0, 0, x, y + 8);
}

/* ---- each player's, the original's top half (0) or bottom half (1) ---- */

static void lamp(int p)
{
    static const unsigned housing[8] = { 0xA4, 0xA5, 0xA5, 0xA6, 0xA8, 0xA9, 0xA9, 0xAA };
    static const struct { uint8_t add, fresh; } light[3] = { { 0x0A, 0 }, { 0x18, 0 }, { 0x26, 1 } };
    static const int housing_y[2] = { 24, 128 }, light_y[2] = { 0x20, 0x88 };
    uint8_t v0 = (uint8_t)(g.hud_slide + (p ? 0x4A : 0xF8)), v = v0, x[4], lx[3];
    int i;

    if (!g.hud_lamp_slid)
        return;                         /* beside the view until the slide first places it */
    for (i = 0; i < 4; i++) {
        if (i)
            v = (uint8_t)(v + 0x10);
        x[i] = SpriteYOnScreen(v);
    }
    for (i = 7; i >= 0; i--)
        if (!i || !g.hud_two_panel_off[p])
            put(housing[i], 2, 3, 0, 1, x[i & 3], housing_y[p] + (i >> 2) * 16);
    for (i = 0; i < 3; i++) {        /* after the housing's last place; a pixel further for the first two after a
                                       place at $B0 on (the original's add took that carry) */
        v = (uint8_t)(v0 + light[i].add + (!light[i].fresh && v >= 0xB0));
        lx[i] = SpriteYOnScreen(v);
    }
    for (i = 2; i >= 0; i--)
        if (i < g.hud_lamp_lights)
            put(g.hud_lamp_go ? 0xA2 : 0xA0, 2, 3, 0, 1, lx[i], light_y[p]);
}

static void ticks(int p)
{
    put(0x15, 1, 3, 0, 0, p ? 53 : 213, p ? 195 : 91);
    put(0x14, 1, 3, 0, 0, p ? 29 : 189, p ? 195 : 91);
}

static void boost(int p)
{
    static const int word_x[2] = { 77, 157 }, cap_x[2][2] = { { 16, 72 }, { 96, 152 } }, row_y[2] = { 90, 194 };
    static const int empty_x[2] = { 24, 104 }, empty_y[2] = { 90, 196 };
    uint16_t pos = g.hud_two_boost_at[p], b = g.hud_two_boost[p];
    int i;

    if (g.hud_two_gauges_off[p])
        return;
    for (i = 2; i >= 0; i--)
        put(0x1A + (unsigned)i, 1, 6, 0, 0, word_x[p] + 8 * i, row_y[p]);
    put(0x1D, 1, 6, 1, 0, cap_x[p][1], row_y[p]);
    put(0x1D, 1, 6, 0, 0, cap_x[p][0], row_y[p]);
    if (!g.hud_two_gauges_held[p]) {
        /* empty, as the set-up left it: the marker's sprite an empty cell under the first */
        for (i = 5; i >= 0; i--)
            put(0x1E, 1, 6, 0, 0, empty_x[p] + 8 * i, empty_y[p]);
        put(0x1E, 1, 6, 0, 0, empty_x[p], empty_y[p]);
        return;
    }
    for (i = 5; i >= 0; i--)
        put_word(strip6_tile(b, i), 1, (uint16_t)(pos + 8 * i));
    put_word(b >= 8 ? 0x3C1F : 0x3C1E, 1, (uint16_t)(b >= 8 ? b + pos - 8 : b + pos));
}

static void map(int p)
{
    static const int frame_x[2] = { 169, 55 }, frame_y[2] = { 47, 151 };
    int i;

    for (i = 3; i >= 0; i--)
        put(0x48 + 2 * (unsigned)i, 2, 3, 0, 0, frame_x[p] + (i & 1) * 16, frame_y[p] + (i >> 1) * 16);
    for (i = 0; i < g.hud_two_dots[p]; i++) {  /* the first's from sprite $15 on, the second's from $56 down */
        int k = p ? i : g.hud_two_dots[p] - 1 - i;

        put_word(g.hud_two_dot_look[p][k], 1, (uint16_t)(g.hud_two_dot_y[p][k] << 8 | g.hud_two_dot_x[p][k]));
    }
}

static void damage(int p)
{
    /* before it is first drawn, as the set-up left it: five empty cells, the marker's sprite one of them */
    static const int empty_x[2][5] = { { 176, 192, 192, 208, 224 }, { 16, 16, 32, 48, 64 } }, empty_y[2] = { 28, 136 };
    uint16_t pos = g.hud_two_damage_at[p], v = g.hud_two_damage[p] < 0x3F ? g.hud_two_damage[p] : 0x3F;
    int i;

    if (!g.hud_two_gauges_held[p]) {
        for (i = 4; i >= 0; i--)
            put(0x62, 2, 3, p && i == 4, 0, empty_x[p][i], empty_y[p]);
        return;
    }
    for (i = 3; i >= 0; i--)
        put_word(strip4_tile(v, i), 2, (uint16_t)(pos + 0x10 * i));
    put_word(v >= 0x10 ? 0x3C20 : 0x3622, 2, (uint16_t)(v >= 0x10 ? v + pos - 0x10 : v + pos));
}

static void speed(int p)
{
    static const int x[2] = { 213, 19 }, y[2] = { 50, 154 };
    int n = g.hud_two_speed[p];

    digit((unsigned)(n % 10), x[p] + 16, y[p]);
    digit((unsigned)(n / 10 % 10), x[p] + 8, y[p]);
    digit((unsigned)(n / 100), x[p], y[p]);
}

static void race_time(int p)
{
    static const int x[2] = { 181, 21 }, y[2] = { 90, 194 };
    const uint8_t *t = g.hud_two_time[p];

    digit(t[0], x[p], y[p]);
    digit(t[1] & 0x0Fu, x[p] + 24, y[p]);
    digit(t[1] >> 4, x[p] + 16, y[p]);
    digit(t[2] & 0x0Fu, x[p] + 48, y[p]);
    digit(t[2] >> 4, x[p] + 40, y[p]);
}

int race_two_readouts(HudGlyph *out, int max)
{
    static void (*const readout[])(int) = { lamp, ticks, boost, map, damage, speed, race_time };
    unsigned k;

    out_at = out;
    out_n = 0;
    out_max = max;
    for (player = 1; player >= 0; player--)
        for (k = 0; k < sizeof readout / sizeof readout[0]; k++) {
            next_id = (uint16_t)(player << 12 | k << 8);
            readout[k](player);
        }
    return out_n;
}
