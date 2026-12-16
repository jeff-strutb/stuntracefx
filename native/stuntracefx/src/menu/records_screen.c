/*
 * records_screen.c: the course screens' records pages: the best times, names
 * and cars kept in the save, the Speed Trax pages of each course's times,
 * and the menu under them. The course screens' state machine ($0D40, race)
 * runs these; each is one frame's work: the page shown is kept
 * (g.records_page), and the picture makes its pieces from it, the records
 * and the menu's cursor (records_pieces).
 */
#include <stdint.h>
#include <string.h>

#include "audio/sound.h"
#include "data/menu_tables.h"
#include "data/race_tables.h"
#include "data/video_tables.h"
#include "hud/hud.h"
#include "menu/menu.h"
#include "race/race.h"
#include "save/save.h"
#include "system/game.h"
#include "system/state.h"
#include "video/screen_pieces.h"
#include "video/video.h"

/* the pages, by g.records_page: 0 none */
enum { PAGE_NONE, PAGE_SPEED, PAGE_SPEED_TIMED, PAGE_STUNT, PAGE_STUNT_TIMED, PAGE_BATTLE, PAGE_ALL, PAGE_ALL_TIMED };

static uint16_t pad(void) { return frame_state.pressed[0]; }

/*
 * @routine 02:F90B RecordsMenuBack
 * WHAT IT DOES: Leaves a records page for the course select: sound $2F, the
 * course screens' state 8, the page put away.
 */
static void records_menu_back(void)
{
    sound_play(SND_ZOOM_OUT);
    CourseScreenState8();
    course_pieces_hide();
}

/*
 * @routine 02:F8F5 RecordsMenuGo
 * WHAT IT DOES: Takes a records page's first choice: sound $46, state $0A,
 * colour maths $A7 and the page put away.
 */
static void records_menu_go(void)
{
    sound_play(SND_SELECT);
    g.course_screen_state = 0x0A;
    ColourFadeBg123Start();
    course_pieces_hide();
}

static void records_view(void)
{
    g.course_screen_state = 0x0C;
    g.records_wait = 0;
    sound_play(SND_ZOOM);
}

static void cursor_to(uint8_t cursor)
{
    sound_play(SND_CURSOR);
    g.records_cursor = cursor;
}

/* While the countdown runs, one step of it and nothing else (returns 0). */
static int menu_wait(void)
{
    if (!g.records_wait)
        return 1;
    g.records_wait--;
    return 0;
}

/*
 * @routine 02:F51F RecordsMenuAllTop .. 02:F7BB RecordsMenuTwoBottom
 * WHAT IT DOES: The menu under a records page: the cursor's handlers. B or
 * Start takes the choice, Up and Down move the cursor (sound $45).
 */
/* Three choices, the cursor 0, 4 or 2 down them; the middle one opens the view where it may. */
static void menu_three(int view_open)
{
    uint16_t p = pad();

    if (!menu_wait())
        return;
    if (p & PAD_Y) {
        records_menu_back();
        return;
    }
    switch (g.records_cursor) {
    case 0:
        if (p & (PAD_B | PAD_START))
            records_menu_go();
        else if (p & PAD_DOWN)
            cursor_to(4);
        break;
    case 2:
        if (p & (PAD_B | PAD_START))
            records_menu_back();
        else if (p & PAD_UP)
            cursor_to(4);
        break;
    default:
        if (view_open && (p & (PAD_B | PAD_START)))
            records_view();
        else if (p & PAD_UP)
            cursor_to(0);
        else if (p & PAD_DOWN)
            cursor_to(2);
        else
            g.records_cursor = 4;
        break;
    }
}

static void menu_two(void)
{
    uint16_t p = pad();

    if (!menu_wait())
        return;
    if (p & PAD_Y) {
        records_menu_back();
        return;
    }
    if (g.records_cursor == 0) {
        if (p & (PAD_B | PAD_START))
            records_menu_go();
        else if (p & PAD_DOWN)
            cursor_to(2);
    } else {
        if (p & (PAD_B | PAD_START))
            records_menu_back();
        else if (p & PAD_UP)
            cursor_to(0);
        else
            g.records_cursor = 2;
    }
}

static void speed_alt_leave(void)
{
    g.time_override = 0;
    sound_play(SND_ZOOM_OUT);
    g.course_screen_state = 0x0E;
    g.champ_stage++;
    course_pieces_hide();
}

static void menu_speed_alt(void)
{
    uint16_t p = pad();

    if (!menu_wait())
        return;
    if (g.records_cursor == 0) {
        if (p & PAD_Y)
            speed_alt_leave();
        else if (p & (PAD_B | PAD_START))
            records_menu_go();
        else if (p & PAD_DOWN)
            cursor_to(2);
    } else {
        if (p & (PAD_Y | PAD_B | PAD_START))
            speed_alt_leave();
        else if (p & PAD_UP)
            cursor_to(0);
        else
            g.records_cursor = 2;
    }
}

/* ---- the pages' routines ---------------------------------------------- */

/* Right and Left step the Speed Trax page 0-4 (sound $45). */
static void speed_page_turn(void)
{
    uint16_t p = pad();

    if (p & PAD_RIGHT) {
        if (g.times_step < 4) {
            sound_play(SND_CURSOR);
            g.times_step++;
        }
    } else if (p & PAD_LEFT) {
        if (g.times_step) {
            sound_play(SND_CURSOR);
            g.times_step--;
        }
    }
    if (g.times_step >= 5)
        g.times_step = 0;
}

/*
 * @routine 02:EDD2 SpeedRecordsScreen
 * WHAT IT DOES: The Speed Trax course select's records page.
 */
void SpeedRecordsScreen(void)
{
    if (g.time_override) {
        g.records_page = PAGE_SPEED_TIMED;
        menu_speed_alt();
        return;
    }
    g.records_page = PAGE_SPEED;
    speed_page_turn();
    if (!g.champ_stage) {
        menu_two();
        return;
    }
    if (pad() & (PAD_B | PAD_START)) {
        sound_play(SND_SELECT);
        g.course_screen_state = 0x0A;
        ColourFadeBg123Start();
    }
}

/*
 * @routine 02:F148 StuntRecordsScreen
 * WHAT IT DOES: The Stunt Trax course select's records page.
 */
void StuntRecordsScreen(void)
{
    if (g.hud_blank) {
        uint16_t p = pad();

        if (p & PAD_RIGHT) {
            sound_play(SND_CURSOR);
            g.course = g.course >= 0x1A ? 0x17 : (uint8_t)(g.course + 1);
        } else if (p & PAD_LEFT) {
            sound_play(SND_CURSOR);
            g.course = g.course <= 0x17 ? 0x1A : (uint8_t)(g.course - 1);
        }
        g.records_page = PAGE_STUNT_TIMED;
        menu_two();
        return;
    }
    g.records_page = PAGE_STUNT;
    menu_three(1);
}

/*
 * @routine 02:F30A BattleRecordsScreen
 * WHAT IT DOES: The Battle Trax course select's records page.
 */
void BattleRecordsScreen(void)
{
    g.records_page = PAGE_BATTLE;
    menu_two();
}

/*
 * @routine 02:F37A AllRecordsScreen
 * WHAT IT DOES: The all-courses select's records page.
 */
void AllRecordsScreen(void)
{
    if (g.time_override) {
        g.records_page = PAGE_ALL_TIMED;
        menu_two();
        return;
    }
    g.records_page = PAGE_ALL;
    menu_three(g.every_course_open != 3);
}

/* ---- the page's pieces ------------------------------------------------ */

/* The page's layout: the cartridge's groups of pieces placed one after
   another, then filled with the times, names and cars; a place with y $F0
   shows nothing. */
enum { PLACES = 128, TITLE_AT = 0x70, SMALL_FROM = 100 };
static SpritePiece page[PLACES];

/* group `id` from place `at`, at x, y; its pieces large or small as it says */
static void group_put(int id, int at, uint8_t x, uint8_t y)
{
    uint16_t from = sprite_group_first(id);
    int k, n = (uint8_t)sprite_group_count(id);

    for (k = 0; k < n; k++, from = (uint16_t)(from + 5)) {
        SpritePiece p = sprite_group_piece(from);

        p.x = (uint8_t)(p.x + x);
        p.y = (uint8_t)(p.y + y);
        page[(at + k) % PLACES] = p;
    }
}

/* the place after a group of group `id`'s size from `at` */
static int group_after(int id, int at) { return at + sprite_group_count(id); }

static SpritePiece *place(int at) { return &page[at % PLACES]; }

static void tile_at(int at, uint8_t tile) { place(at)->tile = tile; }

static void hide_at(int at) { place(at)->y = 0xF0; }

/* `count` places from `at` in colour set bits `bits` */
static void colours_at(int at, int count, uint8_t bits)
{
    int i;

    for (i = 0; i < count; i++)
        place(at + i)->attr = (uint8_t)((place(at + i)->attr & 0xF1) | bits);
}

/* a car: its piece set's three pieces at x, y, turning (piece_selector) */
static void car_put(int at, uint16_t set, uint8_t x, uint8_t y)
{
    uint16_t from = piece_set_first((uint16_t)(piece_set_of(g.piece_selector) + set));
    int k;

    for (k = 0; k < 3; k++, from = (uint16_t)(from + 5)) {
        SpritePiece p = piece_set_piece(from), *o = place(at + k);

        o->x = (uint8_t)(x + p.x);
        o->y = (uint8_t)(y + p.y);
        o->tile = p.tile;
        o->attr = p.attr;
    }
}

/*
 * @routine 02:FDA8 RecordTimeDigitsLarge
 * @routine 02:FE04 RecordTimeDigitsSmall
 * @routine 02:FE38 RecordScoreDigits
 * WHAT IT DOES: A packed time or a Stunt Trax score as digits.
 */
/* a large digit: its two characters at places n and n + 1 */
static void large_digit(int n, uint8_t d)
{
    tile_at(n, (uint8_t)(d + 0x50));
    tile_at(n + 1, (uint8_t)(d + 0x60));
}

static void time_digits_large(uint16_t time, int at)
{
    uint16_t min, sec, hund;

    TimeUnpackBcd(time, &min, &sec, &hund);
    large_digit(at + 4, min & 0x0F);
    large_digit(at + 8, (uint8_t)(sec >> 4));
    large_digit(at + 10, sec & 0x0F);
    large_digit(at + 14, (uint8_t)(hund >> 4));
    large_digit(at + 16, hund & 0x0F);
}

static void time_digits_small(uint16_t time, int at)
{
    uint16_t min, sec, hund;

    TimeUnpackBcd(time, &min, &sec, &hund);
    tile_at(at + 3, min & 0x0F);
    tile_at(at + 5, (uint8_t)(sec >> 4));
    tile_at(at + 6, sec & 0x0F);
    tile_at(at + 8, (uint8_t)(hund >> 4));
    tile_at(at + 9, hund & 0x0F);
}

/* a score of $4000 on is the word PERFECT */
static void score_digits(uint16_t score, int at)
{
    static const uint16_t perfect[7] = {0x3619, 0x360E, 0x361B, 0x360F, 0x360E, 0x360C, 0x361D};
    int i;

    tile_at(at + 11, score & 0x0F);
    tile_at(at + 10, (uint8_t)((score >> 4) & 0x0F));
    if (score >= 0x4000) {
        for (i = 0; i < 7; i++) {
            tile_at(at + 3 + i, (uint8_t)perfect[i]);
            place(at + 3 + i)->attr = (uint8_t)(perfect[i] >> 8);
        }
        return;
    }
    tile_at(at + 5, (uint8_t)((score >> 8) & 0x0F));
    tile_at(at + 4, (uint8_t)(score >> 12));
    hide_at(at + 3);
    hide_at(at + 9);
}

/*
 * @routine 02:FF01 RecordNameLetters
 * @routine 02:FF37 RecordNameLettersSmall
 * @routine 02:FEBF RecordNameLettersLarge
 * @routine 02:FEA7 RecordLetterTile
 * WHAT IT DOES: The three 5-bit letters of a name: small characters, or
 * large letters of two characters each.
 */
static void name_letters(uint16_t name, int at)
{
    int i;

    for (i = 0; i < 3; i++)
        tile_at(at + i, (uint8_t)(((name >> (i * 5)) & 0x1F) + 0x0A));
}

static void name_letters_large(uint16_t name, int at)
{
    static const int letter_at[3] = {18, 20, 22};
    int i;

    for (i = 0; i < 3; i++) {
        uint16_t v = (uint16_t)(((name >> (i * 5)) & 0x1F) + 0x0A);
        uint8_t t = (uint8_t)(((v & 0x0F) | ((v & 0x30) << 1)) + 0x50);

        tile_at(at + letter_at[i], t);
        tile_at(at + letter_at[i] + 1, (uint8_t)(t + 0x10));
    }
}

/* One of the three special records rows, its car at x, y; with no record its first pieces put away. */
static void special_row(int at, int k, int stunt, uint8_t x, uint8_t y)
{
    uint16_t v = g.record_times[k];
    uint8_t tag = (uint8_t)g.record_tags[k];

    if (stunt ? v != 0 : v != 0xFFFF) {
        if (stunt)
            score_digits(v, at);
        else
            time_digits_small(v, at);
        name_letters(g.record_names[k], at + (stunt ? 15 : 10));
        car_put(at, tag >= 0x24 ? 9 : tag >= 0x18 ? 6 : tag >= 0x0C ? 3 : 0, x, y);
        return;
    }
    hide_at(at);
    hide_at(at + 1);
    hide_at(at + 2);
    if (stunt) {
        hide_at(at + 3);
        hide_at(at + 9);
    }
}

/* The course's best time, name and car from the save's records; with no time no car. */
static void best_time(const SaveBest *table, int first, int time_at, int car_at)
{
    const SaveBest *r = &table[g.course - first];

    if (r->time != 0xFFFF) {
        time_digits_large(r->time, time_at);
        name_letters_large(r->name, time_at);
        car_put(car_at, (uint16_t)((r->car * 3) & 0x0F), 0x81 - 0x30, 0x89 - 0x02);
        return;
    }
    hide_at(car_at);
    hide_at(car_at + 1);
    hide_at(car_at + 2);
}

/*
 * @routine 02:F077 RecordRowDraw
 * @routine 02:EFEC RecordRowsFirstTimes
 * @routine 02:EFE2 RecordRowsGroupFirsts
 * WHAT IT DOES: One Speed Trax row: the time at the page's offset, the car,
 * the three letters of the name; a time with no seconds hides the row's
 * first three pieces. Page 0 shows times 0, 1 and 2, the others the first
 * time of each group.
 */
static void record_row(int at, int n, uint8_t time)
{
    const uint8_t *t = &g.times_bcd[0][time], *name = &g.names_bytes[n * 3];

    if (t[1] == 0xFF) {
        hide_at(at);
        hide_at(at + 1);
        hide_at(at + 2);
        return;
    }
    tile_at(at + 9, (uint8_t)(t[0] >> 4));
    tile_at(at + 10, t[0] & 0x0F);
    tile_at(at + 6, (uint8_t)(t[1] >> 4));
    tile_at(at + 7, t[1] & 0x0F);
    tile_at(at + 3, (uint8_t)(t[2] >> 4));
    tile_at(at + 4, t[2] & 0x0F);
    car_put(at, (uint16_t)((name[2] * 3) & 0x0F), 0x57, (uint8_t)(0x7C + n * 0x11));
    name_letters((uint16_t)(name[0] | name[1] << 8), at + 11);
}

static void title(int course, uint8_t x, uint8_t y)
{
    course_name_pieces(course, 0, x, y, 0x36, &page[TITLE_AT], PLACES - TITLE_AT);
}

/* The menu's highlight: the chosen line's characters in set 3, the others' in set 4, the cursor on its line. */
typedef enum { MENU_THREE, MENU_TWO, MENU_ALT } MenuKind;

static void highlight(MenuKind kind)
{
    static const uint8_t at[3] = {1, 5, 0x0C};
    static const uint8_t count[3][3] = {{4, 7, 6}, {4, 6, 0}, {4, 4, 0}};
    int lit = g.records_cursor == 0 ? 0 : kind != MENU_THREE ? 1 : g.records_cursor == 2 ? 2 : 1;
    int i, k;

    if (g.records_wait)
        return;
    for (i = 0; i < 3; i++)
        for (k = 0; k < count[kind][i]; k++)
            place(at[i] + k)->attr = i == lit ? 0x36 : 0x38;
    page[0].y = (uint8_t)(page[0].y + lit * 0x0F);
}

/* the class's name, six characters after the first place at `at` */
static void class_name(int at)
{
    uint16_t x = g.course_class == 1 ? 0x0006 : 0x0000;
    int i;

    if (!g.course_class)
        return;
    for (i = 0; i < 6; i++)     /* six characters a class, the second class's six on */
        tile_at(at + 1 + i, class_name_tile((uint16_t)(x + i)));
}

static void speed_page(void)
{
    int at[7], n, step = g.times_step;

    group_put(g.champ_stage ? 0x1B : 0x05, 0, 0x89, 0x89);
    at[1] = group_after(0x05, 0);
    group_put(0x01, at[1], 0x89, 0x89);
    at[2] = group_after(0x01, at[1]);
    group_put(0x02, at[2], 0x89, 0x89);
    at[3] = group_after(0x02, at[2]);
    group_put(0x03, at[3], 0x89, 0x89);
    at[4] = group_after(0x03, at[3]);
    group_put(0x04, at[4], 0x89, 0x89);
    at[5] = group_after(0x04, at[4]);
    group_put(0x00, at[5], 0x89, 0x89);
    class_name(at[5]);
    if (step) {                 /* the page mark turned, its odd places hidden on the last page */
        for (n = 0; n < 3; n++) {
            tile_at(at[1] + 2 * n, 0xF0);
            place(at[1] + 2 * n)->attr |= 0x40;
            if (step == 4)
                hide_at(at[1] + 1 + 2 * n);
        }
    }
    for (n = 0; n < 3; n++) {
        uint8_t time = step == 0 ? (uint8_t)(0x24 + n * 3)
                     : step == 4 ? (uint8_t)(0x09 + n * 0x0C) : (uint8_t)((step - 1) * 3 + n * 0x0C);

        record_row(at[2 + n], n, time);
    }
    title(step ? (uint8_t)(g.course_class * 4 + step - 1) : 0x1C, 0x89, 0x5E);
    colours_at(at[5] + 0x0D, 0x16, step ? records_palette_speed((uint8_t)(step - 1)) : 0x0A);
    if (!g.champ_stage)
        highlight(MENU_TWO);
}

static void speed_timed_page(void)
{
    int at1 = group_after(0x1A, 0), at2 = group_after(0x19, at1);

    group_put(0x1A, 0, 0x89, 0x89);
    group_put(0x19, at1, 0x89, 0x89);
    group_put(0x00, at2, 0x89, 0x89);
    class_name(at2);
    title(g.course, 0x89, 0x5E);
    colours_at(at2 + 13, 0x16, 0x0A);
    highlight(MENU_ALT);
}

static void stunt_page(void)
{
    int at[5];

    group_put(0x12, 0, 0x81, 0x89);
    at[1] = group_after(0x0A, 0);
    group_put(0x07, at[1], 0x81, 0x89);
    at[2] = group_after(0x07, at[1]);
    group_put(0x08, at[2], 0x81, 0x89);
    at[3] = group_after(0x08, at[2]);
    group_put(0x09, at[3], 0x81, 0x89);
    at[4] = group_after(0x09, at[3]);
    group_put(0x06, at[4], 0x81, 0x89);
    title(g.course, 0x81, 0x52);
    special_row(at[3], 2, 1, 0x81 - 0x3B, 0x89 + 0x0A);
    special_row(at[2], 1, 1, 0x81 - 0x3B, 0x89 - 0x07);
    special_row(at[1], 0, 1, 0x81 - 0x3B, 0x89 - 0x18);
    colours_at(at[4], 0x16, records_palette_stunt(g.champ_stage));
    highlight(MENU_THREE);
}

static void stunt_timed_page(void)
{
    int at1 = group_after(0x15, 0), at2 = group_after(0x13, at1);

    group_put(0x15, 0, 0x81, 0x89);
    group_put(0x13, at1, 0x81, 0x89);
    group_put(0x14, at2, 0x81, 0x89);
    best_time(save.stunt, 0x17, at2, at2 + 1);
    title(g.course, 0x81, 0x52);
    highlight(MENU_TWO);
}

static void battle_page(void)
{
    int at1 = group_after(0x0D, 0), at2 = group_after(0x0C, at1);

    group_put(0x0D, 0, 0x81, 0x89);
    group_put(0x0C, at1, 0x81, 0x89);
    group_put(0x0B, at2, 0x81, 0x89);
    car_put(at1, (uint16_t)((g.car[0] * 3) & 0xFF), 0x81 - 0x24, 0x89 - 0x0B);
    car_put(at1 + 3, (uint16_t)((g.car[1] * 3) & 0xFF), 0x81 + 0x24, 0x89 - 0x0B);
    title(g.course, 0x81, 0x52);
    colours_at(at2, 0x12, records_palette_battle(g.champ_stage));
    colours_at(at2 + 0x16, 0x06, records_palette_car(g.car[0]));
    colours_at(at2 + 0x1C, 0x06, records_palette_car(g.car[1]));
    highlight(MENU_TWO);
}

static void all_page(void)
{
    int at[5];

    group_put(0x12, 0, 0x89, 0x89);
    at[1] = group_after(0x0E, 0);
    group_put(0x0F, at[1], 0x89, 0x89);
    at[2] = group_after(0x0F, at[1]);
    group_put(0x10, at[2], 0x89, 0x89);
    at[3] = group_after(0x10, at[2]);
    group_put(0x11, at[3], 0x89, 0x89);
    at[4] = group_after(0x11, at[3]);
    group_put(0x0E, at[4], 0x89, 0x89);
    title(g.course, 0x89, 0x52);
    colours_at(at[4], 0x12, records_palette_speed(g.champ_stage));
    special_row(at[3], 2, 0, 0x89 - 0x27, 0x89 + 0x0C);
    special_row(at[2], 1, 0, 0x89 - 0x27, 0x89 - 0x06);
    special_row(at[1], 0, 0, 0x89 - 0x27, 0x89 - 0x18);
    highlight(MENU_THREE);
}

static void all_timed_page(void)
{
    int at1 = group_after(0x18, 0), at2 = group_after(0x16, at1);

    group_put(0x18, 0, 0x89, 0x89);
    group_put(0x16, at1, 0x89, 0x89);
    group_put(0x17, at2, 0x89, 0x89);
    best_time(save.special, 0x14, at2 - 1, at2);
    title(g.course, 0x89, 0x52);
    highlight(MENU_TWO);
}

/* The records page shown, its first piece over the later ones. */
void records_pieces(Pieces *out)
{
    static void (*const pages[])(void) = {
        NULL, speed_page, speed_timed_page, stunt_page, stunt_timed_page, battle_page, all_page, all_timed_page
    };
    int i;

    if (g.records_page == PAGE_NONE || g.records_page > PAGE_ALL_TIMED)
        return;
    for (i = 0; i < PLACES; i++)    /* a place no group fills is large, and out of sight until something is put there */
        page[i] = (SpritePiece){ 0, 0xF0, 0, 0, 1 };
    pages[g.records_page]();
    for (i = 0; i < PLACES; i++)
        if (page[i].y != 0xF0)      /* the title's line and the places after it are small */
            piece_add(out, page[i].x, page[i].y, page[i].tile, page[i].attr, i < SMALL_FROM && (page[i].size & 1));
}
