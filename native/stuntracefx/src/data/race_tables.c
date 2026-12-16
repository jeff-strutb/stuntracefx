/*
 * race_tables.c: the race's and the HUD's tables (data/formats/race.h) and
 * their reads; and the pictures the HUD's glyphs name.
 */
#include <string.h>

#include "data/race_tables.h"
#include "data/tables.h"

static const SrfxRaceTables *race;
static const SrfxDemos *demos;

void race_tables_load(void)
{
    race = data_file(SRFX_RACE_FILE, SRFX_RACE_MAGIC, SRFX_RACE_VERSION, sizeof *race);
    demos = data_file(SRFX_DEMOS_FILE, SRFX_DEMOS_MAGIC, SRFX_DEMOS_VERSION, sizeof *demos);
}

CatchUp race_catch_up(uint8_t level, uint16_t rank_gap)
{
    unsigned at = (unsigned)(race->catch_up_first[level % SRFX_CATCH_UP_LEVELS] + (int16_t)rank_gap);

    if (at >= SRFX_CATCH_UPS)
        return (CatchUp){0, 0};
    return (CatchUp){race->catch_up[at].restart_limit, race->catch_up[at].position_scale};
}

uint16_t race_drive_factor(uint8_t level) { return DATA_AT(race->drive_factors, level); }

uint8_t trig_sine(uint8_t angle) { return race->sine[angle]; }
uint8_t trig_cosine(uint8_t angle) { return race->sine[64u + angle]; }

const SrfxDemo *race_demo(int which) { return &demos->demos[(unsigned)which % SRFX_DEMOS]; }

const SrfxDemoCommand *race_demo_command(uint16_t at)
{
    static const SrfxDemoCommand end;       /* SRFX_DEMO_END */

    return at < demos->header.count ? &demos->commands[at] : &end;
}

uint8_t course_in_list(CourseList list, uint16_t slot)
{
    return list == COURSE_LIST_STUNT ? DATA_AT(race->stunt_courses, slot) : DATA_AT(race->battle_courses, slot);
}
uint16_t course_zoom_box_word(uint16_t box, int i) { return DATA_AT(race->zoom_boxes, box / 2 + i); }
uint16_t course_zoom_target_word(uint16_t target, int i) { return DATA_AT(race->zoom_targets, target / 2 + i); }
uint16_t course_flash_sprite_place(uint16_t stage) { return DATA_AT(race->flash_sprite_places, stage); }
uint16_t course_palette_colour(int i) { return DATA_AT(race->course_palette, i); }

uint8_t course_lap_time(uint8_t entry, int lap) { return DATA_AT(race->course_times, lap + entry); }
uint8_t class_time(uint8_t course_class) { return DATA_AT(race->class_times, course_class); }
uint8_t stunt_time(uint8_t entry) { return DATA_AT(race->stunt_times, entry); }

uint16_t start_time_size(uint16_t step) { return DATA_AT(race->start_time_sizes, step / 2); }
uint8_t banner_size(uint16_t step) { return DATA_AT(race->banner_sizes, step); }
uint16_t tally_glyph(uint16_t i) { return DATA_AT(race->tally_glyphs, i); }
uint16_t tally_x_end(uint16_t i) { return DATA_AT(race->tally_x_ends, i); }
uint8_t stunt_count_step(uint16_t step) { return DATA_AT(race->stunt_count_steps, step); }

uint16_t results_car_picture(uint16_t car) { return DATA_AT(race->car_pictures, car); }
uint8_t results_car_choice(uint16_t i) { return DATA_AT(race->car_choices, i); }
uint16_t champion_palette_colour(int i) { return DATA_AT(race->champion_palette, i); }
uint8_t results_totals_word_letter(int i) { return DATA_AT(race->totals_word_letters, i); }

uint8_t class_name_tile(uint16_t at) { return DATA_AT(race->class_name_tiles, at); }
uint16_t hud_big_digit_glyph(uint16_t at) { return DATA_AT(race->big_digit_glyphs, at / 2); }
uint16_t hud_small_digit_glyph(uint16_t at) { return DATA_AT(race->small_digit_glyphs, at / 2); }
uint16_t hud_digit_grow_size(uint16_t step) { return DATA_AT(race->digit_grow_sizes, step / 2); }
uint16_t hud_frame_x_offset(uint16_t step) { return DATA_AT(race->frame_x_offsets, step / 2); }
uint16_t hud_frame_tail_a_width(uint16_t step) { return DATA_AT(race->frame_tail_a_widths, step / 2); }
uint16_t hud_frame_tail_a_step(uint16_t step) { return DATA_AT(race->frame_tail_a_steps, step / 2); }
uint16_t hud_frame_tail_b_width(uint16_t step) { return DATA_AT(race->frame_tail_b_widths, step / 2); }
uint16_t hud_frame_tail_b_step(uint16_t step) { return DATA_AT(race->frame_tail_b_steps, step / 2); }
uint16_t hud_frame_middle_width(uint16_t at) { return DATA_AT(race->frame_middle_widths, at / 2); }
uint16_t hud_frame_middle_step(uint16_t at) { return DATA_AT(race->frame_middle_steps, at / 2); }
uint8_t hud_laps_to_go_height(uint16_t step) { return DATA_AT(race->laps_to_go_heights, step); }

/* The glyphs' pictures in bank $15, each set a sheet of rows 32 bytes apart,
   2 bits a pixel: the 16 x 32 set from $8000 (eight to a row of $400), the
   8 x 16 set from $9400 (sixteen to a row of $200), the big sprites' 24 x 40
   letters from $A000 (five to a row, the rows at $A000, $A500, $AA00 and
   $B000), the HUD's pieces from $9A00
   (the original names that one $1A00, the same bytes), the rank badges and
   Stunt Trax's marks. A glyph's number in the first two sets: the digits,
   then the letters, then the marks. */
enum { SHEET_16X32 = 0x8000, SHEET_8X16 = 0x9400, SHEET_24X40 = 0xA000, SHEET_PIECES = 0x1A00 };
static const uint16_t k_pictures[] = {
    [HUD_RANK_FIRST] = 0x080E, [HUD_RANK_OTHER] = 0x0A0E,
    [HUD_STUNT_MARK] = 0x0C08, [HUD_STUNT_MARK_USED] = 0x0E08,
};
static const char k_big_letters[] = "ACEFGHIKLMNOPRSTUV";

/* the number of c among the digits, the letters and `marks` after them; -1 for ' ' */
static int glyph_number(char c, const char *marks)
{
    int i;

    if (c == ' ')
        return -1;
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'A' && c <= 'Z')
        return 10 + (c - 'A');
    for (i = 0; marks[i]; i++)
        if (marks[i] == c)
            return 36 + i;
    return -1;
}

uint16_t hud_glyph_16x32(char c)
{
    int n = glyph_number(c, ".'\"!");

    return n < 0 ? 0 : (uint16_t)(SHEET_16X32 + (n / 8) * 0x400 + (n % 8) * 4);
}
uint16_t hud_glyph_8x16_number(uint8_t n) { return (uint16_t)(SHEET_8X16 + (n / 16) * 0x200 + (n % 16) * 2); }
uint16_t hud_glyph_8x16(char c)
{
    int n = glyph_number(c, ".'\"");

    return n < 0 ? 0 : hud_glyph_8x16_number((uint8_t)n);
}
uint16_t hud_glyph_24x40(char c)
{
    int n;

    for (n = 0; k_big_letters[n] && k_big_letters[n] != c; n++)
        ;
    static const uint16_t rows[4] = {SHEET_24X40, 0xA500, 0xAA00, 0xB000};   /* the fourth row is not $500 on */

    return c == ' ' || !k_big_letters[n] ? 0 : (uint16_t)(rows[n / 5] + (n % 5) * 6);
}
/* the places' sheet in bank $04, 24 x 32 glyphs six bytes apart: "123td" in
   its first row, "snr" in the row $400 below */
uint16_t hud_place_glyph(char c)
{
    static const char rows[2][6] = {"123td", "snr"};
    int r, i;

    for (r = 0; r < 2; r++)
        for (i = 0; rows[r][i]; i++)
            if (rows[r][i] == c)
                return (uint16_t)(0x8000 + r * 0x400 + i * 6);
    return 0;
}
enum { GLYPHS_BANK = 0x15, PLACES_BANK = 0x04, BANNER_PICTURE = 0x3D00 };
uint8_t hud_glyphs_bank(void) { return GLYPHS_BANK; }
uint8_t hud_places_bank(void) { return PLACES_BANK; }
uint16_t hud_banner_picture(uint16_t column) { return (uint16_t)(BANNER_PICTURE + column / 4); }
uint16_t hud_pieces_at(uint16_t x, uint16_t line) { return (uint16_t)(SHEET_PIECES + line * 32 + x / 4); }
uint16_t hud_picture(HudPicture p) { return k_pictures[p]; }

HudShape hud_countdown_shape(uint16_t n)
{
    HudShape s = {0, 0, 0, 0};

    if (n < sizeof race->countdown_shapes / sizeof race->countdown_shapes[0])
        memcpy(&s, &race->countdown_shapes[n], sizeof s);
    return s;
}

uint16_t glyph_sprite_start_x(uint16_t i) { return DATA_AT(race->glyph_sprite_xs, i); }
uint16_t glyph_sprite_start_glyph(uint16_t i) { return DATA_AT(race->glyph_sprite_glyphs, i); }
uint16_t glyph_grow_size(uint16_t at) { return DATA_AT(race->glyph_grow_sizes, at / 2); }
uint16_t glyph_grow_scale(uint16_t at) { return DATA_AT(race->glyph_grow_scales, at / 2); }
uint16_t glyph_grow_x_offset(uint16_t at) { return DATA_AT(race->glyph_grow_x_offsets, at / 2); }
uint16_t glyph_grow_y_offset(uint16_t at) { return DATA_AT(race->glyph_grow_y_offsets, at / 2); }

uint16_t hud_message_letters(uint16_t index)
{
    return index / 2 < SRFX_MESSAGES ? race->messages[index / 2].letters : 0;
}
uint16_t hud_message_glyph(uint16_t index, uint16_t k)
{
    return index / 2 < SRFX_MESSAGES ? DATA_AT(race->message_glyphs, race->messages[index / 2].first + k) : 0;
}

uint16_t map_marker_look(int kind) { return DATA_AT(race->map_marker_looks, kind); }

uint8_t sound_race_start_command(uint8_t car) { return DATA_AT(race->sound_race_start, car); }
uint8_t sound_course_screen_command(uint8_t car) { return DATA_AT(race->sound_course_screen, car); }
uint8_t sound_flag_command(uint8_t car) { return DATA_AT(race->sound_flag, car); }
