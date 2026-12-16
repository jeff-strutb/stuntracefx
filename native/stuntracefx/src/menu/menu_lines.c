/*
 * menu_lines.c: the per-line tables of the title, the course menu and the
 * championship screen. Each table is a list of entries: a line count, then
 * the value the entry writes on its first line (or, with bit 7 of the count
 * set, a value for every line of the entry). What an entry wrote stays for
 * the lines after it. They are the screens' own: the title's rows that show
 * its art and its glow, and its erase box; the course menu's panels' places,
 * the car box's darkening and covering, the edge its panels slide in from;
 * the championship's panels' places, its rows and its objects' edge. Read
 * here into the rows the screen is drawn with (menu_look.h MenuRows).
 */
#include <stddef.h>
#include <string.h>

#include "menu/menu.h"
#include "menu/menu_tables.h"
#include "menu/menu_window.h"
#include "video/between.h"
#include "menu/menu_look.h"
#include "video/picture.h"

enum { LINES = 225 };

static int set_now;
static uint8_t channels_now;

/* What the per-line tables are worked out from: the tables' bytes in the
   data block, the words the indirect ones name, the set and its channels.
   Kept at each menus' update's end (menu_lines_keep), so a picture between
   update N-1 and N works out N-1's tables and eases their moving lines
   toward N's (the whole-frame rule of video/between.h). */
typedef struct {
    uint32_t update;
    int set;
    uint8_t channels;
    uint8_t tables[MENU_LINE_TABLES_BYTES];
    int32_t words[MENU_WORDS];
} LinesState;

static LinesState kept[2];              /* [0] update N-1's, [1] update N's */
static const LinesState *from;          /* the state being worked out */

static void take(LinesState *k)
{
    k->update = menu_window_updates();
    k->set = set_now;
    k->channels = channels_now;
    memcpy(k->tables, &actors.groups[menu_line_tables_place()], sizeof k->tables);
    k->words[MENU_WORD_SLIDE_TOP] = menu.slide_top;
    k->words[MENU_WORD_SLIDE_LOW] = menu.slide_low;
    k->words[MENU_WORD_PANEL_CLASS] = menu.panel_class_scroll;
    k->words[MENU_WORD_PANEL_TOP] = menu.panel_top_scroll;
    k->words[MENU_WORD_PANEL_LOW] = menu.panel_low_scroll;
    k->words[MENU_WORD_PANEL_STILL] = menu.panel_still_scroll;
}

void menu_lines_keep(void)
{
    kept[0] = kept[1];
    take(&kept[1]);
}

/* a byte of the tables as `from` has them, by its place in the block; 0 (a
   table's end) outside them */
static uint8_t tb(uint32_t place)
{
    uint32_t i = place - menu_line_tables_place();

    return i < MENU_LINE_TABLES_BYTES ? from->tables[i] : 0;
}

void menu_lines_set(int set, uint8_t channels)
{
    set_now = set;
    channels_now = channels;
}

/* A table of byte-wide values, into values[0..224], leaving lines before
   its first entry at `before`. */
static void table_bytes(MenuTable table, int32_t *values, int32_t before, int width)
{
    uint32_t t = menu_table_place(table);
    int v = 0;
    int32_t last = before;

    while (tb(t) && v < LINES) {
        int n = tb(t) & 0x7F, repeat = tb(t) & 0x80, i;

        t++;
        for (i = 0; i < n && v < LINES; i++, v++) {
            if (i == 0 || repeat) {
                uint32_t e = t + (uint32_t)(i * width);

                last = width == 2 ? (tb(e) | tb(e + 1) << 8) : tb(e);
            }
            values[v] = last;
        }
        t += (uint32_t)(repeat ? n * width : width);
    }
    for (; v < LINES; v++)
        values[v] = last;
}

/* A table naming words: a line count and the word's name (data/menu_tables.h
   resolves it). */
static void table_indirect(MenuTable table, int32_t *values, int32_t before)
{
    uint32_t t = menu_table_place(table);
    int v = 0;
    int32_t last = before;

    while (tb(t) && v < LINES) {
        int n = tb(t) & 0x7F, i;
        MenuWord w = menu_line_word((uint16_t)(tb(t + 1) | tb(t + 2) << 8));
        int32_t value = w == MENU_WORD_NONE ? last : from->words[w];

        for (i = 0; i < n && v < LINES; i++, v++)
            values[v] = value;
        last = value;
        t += 3;
    }
    for (; v < LINES; v++)
        values[v] = last;
}

/* A table's first entry is written during line 0 and shows from line 1;
   each later entry shows from the line after the one it is written in. So
   values[v], the table's v-th line, is the original's line v + 1 and the
   picture's row v (rows 0-223 are the original's lines 1-224). */

static MenuRows out;

static void title_rows(const LinesState *k)
{
    int32_t tm[LINES], wh[LINES];
    int v;

    if (k->channels & (LINES_TM_C | LINES_TM_B | LINES_TM_A)) {
        for (v = 0; v < LINES; v++)
            tm[v] = menu_look.shows;
        if (k->channels & LINES_TM_C)       /* the art above row 127 */
            table_bytes(MENU_TABLE_TITLE_MAIN_C, tm, menu_look.shows, 1);
        if (k->channels & LINES_TM_B)       /* the art from row 60 */
            table_bytes(MENU_TABLE_TITLE_MAIN_B, tm, menu_look.shows, 1);
        if (k->channels & LINES_TM_A)       /* the glow above row 127 */
            table_bytes(MENU_TABLE_TITLE_MAIN_A, tm, menu_look.shows, 1);
        for (v = 0; v < 224; v++)
            out.layers[v] = (uint8_t)tm[v];
        out.layers_on = 1;
    }
    if (k->channels & LINES_WINDOW) {       /* the erase question's box */
        table_bytes(MENU_TABLE_TITLE_WINDOW, wh, 0, 2);
        for (v = 0; v < 224; v++) {
            out.left[v] = (int16_t)(wh[v] & 0xFF);
            out.right[v] = (int16_t)(wh[v] >> 8);
        }
        out.edges_on = 1;
    }
}

static void course_rows(const LinesState *k)
{
    int32_t a[LINES];
    int v;

    if (k->channels & 0x80) {               /* the panels' places: the upper panel's rows, the lower's */
        table_indirect(MENU_TABLE_PREVIEW_SCROLL_X, a, 0);
        for (v = 0; v < 224; v++)
            out.second_x[v] = a[v];
        out.second_x_on = 1;
    }
    if (k->channels & 0x40) {               /* the rows the car's box is darkened on */
        table_bytes(MENU_TABLE_PREVIEW_COLOUR, a, 0, 1);
        for (v = 0; v < 224; v++)
            out.darken[v] = ((a[v] >> 4) & 3) == 2;
        out.darken_on = 1;
    }
    if (k->channels & 0x20) {               /* the box's shutter: rows the granite, the car, the panels leave */
        table_bytes(MENU_TABLE_PREVIEW_MASK, a, 0, 1);
        for (v = 0; v < 224; v++)
            out.covered[v] = (uint8_t)(a[v] & 3);
        out.covered_on = 1;
    }
    if (k->channels & 0x10) {               /* the edge the panels slide in from */
        table_bytes(MENU_TABLE_PREVIEW_WINDOW, a, 0, 1);
        for (v = 0; v < 224; v++)
            out.reveal[v] = (int16_t)a[v];
        out.reveal_on = 1;
    }
}

static void champion_rows(const LinesState *k)
{
    int32_t a[LINES];
    int v;

    if (k->channels & 0x80) {               /* the panels' places across */
        table_bytes(MENU_TABLE_CHAMPION_SCROLL_X, a, 0, 2);
        for (v = 0; v < 224; v++)
            out.second_x[v] = a[v];
        out.second_x_on = 1;
    }
    if (k->channels & 0x40) {               /* and down: the class's title, the rising panels */
        table_indirect(MENU_TABLE_CHAMPION_SCROLL_Y, a, 0);
        for (v = 0; v < 224; v++)
            out.second_y[v] = a[v];
        out.second_y_on = 1;
    }
    if (k->channels & 0x20) {               /* what each row shows */
        table_bytes(MENU_TABLE_CHAMPION_MAIN, a, menu_look.shows, 1);
        for (v = 0; v < 224; v++)
            out.layers[v] = (uint8_t)a[v];
        out.layers_on = 1;
    }
    if (k->channels & 0x18) {               /* the objects' right edge: the panels' rows, or the results' */
        table_bytes((k->channels & 0x08) ? MENU_TABLE_CHAMPION_WINDOW_B : MENU_TABLE_CHAMPION_WINDOW, a, 0, 1);
        for (v = 0; v < 224; v++)
            out.pieces_right[v] = (int16_t)a[v];
        out.pieces_right_on = 1;
    }
}

static void rows_from(const LinesState *k)
{
    from = k;
    memset(&out, 0, offsetof(MenuRows, layers));
    switch (k->set) {
    case MENU_LINES_TITLE: title_rows(k); break;
    case MENU_LINES_PREVIEW: course_rows(k); break;
    default: champion_rows(k); break;
    }
}

/* a row value eased toward the newest's: places, not the switches */
static void ease(int16_t *was, const int16_t *now, int scroll)
{
    int32_t a[224], b[224];
    int v;

    for (v = 0; v < 224; v++) {
        a[v] = was[v];
        b[v] = now[v];
    }
    tween_lines(a, b, 224, 64, scroll ? TWEEN_SCROLL : 0);
    for (v = 0; v < 224; v++)
        was[v] = (int16_t)a[v];
}

const MenuRows *menu_rows(void)
{
    static LinesState live;
    static MenuRows newest;

    if (video_between_eased() && kept[1].update == menu_window_updates() && kept[0].update + 1 == kept[1].update) {
        rows_from(&kept[1]);
        newest = out;
        rows_from(&kept[0]);
        if (out.second_x_on && newest.second_x_on)
            tween_lines(out.second_x, newest.second_x, 224, 64, TWEEN_SCROLL);
        if (out.second_y_on && newest.second_y_on)
            tween_lines(out.second_y, newest.second_y, 224, 64, TWEEN_SCROLL);
        if (out.edges_on && newest.edges_on) {
            ease(out.left, newest.left, 0);
            ease(out.right, newest.right, 0);
        }
        if (out.reveal_on && newest.reveal_on)
            ease(out.reveal, newest.reveal, 0);
        if (out.pieces_right_on && newest.pieces_right_on)
            ease(out.pieces_right, newest.pieces_right, 0);
        return &out;
    }
    take(&live);                            /* the newest as it stands */
    rows_from(&live);
    return &out;
}
