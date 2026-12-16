/*
 * race_tables.c: where the race's and the HUD's tables are in the cartridge
 * (bank and address, the original's), each written once here, and their
 * reads. Every read is the original's: the address sum kept to 16 bits, a
 * word little-endian.
 */
#include "data/cart.h"
#include "data/race_tables.h"
#include "data/tables.h"
#include "data/unpack.h"

static DataTable
    SINE = DATA_TABLE("race/sine"),             /* 320 bytes: the sine by angle, the cosine 64 on */
    DEMO_SCRIPTS = DATA_TABLE("race/demo_scripts"),
    COURSE_SCRIPTS = DATA_TABLE("race/course_scripts"),   /* three bytes a course: its script's address, then its bank */
    STUNT_COURSES = DATA_TABLE("race/stunt_courses"), BATTLE_COURSES = DATA_TABLE("race/battle_courses"),
    ZOOM_BOXES = DATA_TABLE("race/zoom_boxes"), ZOOM_TARGETS = DATA_TABLE("race/zoom_targets"),
    FLASH_SPRITE_PLACES = DATA_TABLE("race/flash_sprite_places"),
    COURSE_PALETTE = DATA_TABLE("race/course_palette"),
    COURSE_TIMES = DATA_TABLE("race/course_times"), CLASS_TIMES = DATA_TABLE("race/class_times"),
    STUNT_TIMES = DATA_TABLE("race/stunt_times"),
    START_TIME_SIZES = DATA_TABLE("hud/start_time_sizes"), BANNER_SIZES = DATA_TABLE("hud/banner_sizes"),
    TALLY_GLYPHS = DATA_TABLE("hud/tally_glyphs"), TALLY_X_ENDS = DATA_TABLE("hud/tally_x_ends"),
    STUNT_COUNT_STEPS = DATA_TABLE("hud/stunt_count_steps"),
    CAR_PICTURES = DATA_TABLE("results/car_pictures"), CAR_CHOICES = DATA_TABLE("results/car_choices"),
    CHAMPION_PALETTE = DATA_TABLE("results/champion_palette"),
    TOTALS_WORD_LETTERS = DATA_TABLE("results/totals_word_letters"),
    SPRITE_LISTS = DATA_TABLE("hud/sprite_lists"),
    SPLIT_PANEL_SPRITES = DATA_TABLE("hud/split_panel_sprites"), SPLIT_MAP_SPRITES = DATA_TABLE("hud/split_map_sprites"),
    SPLIT_SPRITE_SIZES = DATA_TABLE("hud/split_sprite_sizes"),
    CLASS_NAME_TILES = DATA_TABLE("hud/class_name_tiles"),
    BIG_DIGIT_GLYPHS = DATA_TABLE("hud/big_digit_glyphs"), SMALL_DIGIT_GLYPHS = DATA_TABLE("hud/small_digit_glyphs"),
    DIGIT_GROW_SIZES = DATA_TABLE("hud/digit_grow_sizes"), FRAME_X_OFFSETS = DATA_TABLE("hud/frame_x_offsets"),
    FRAME_TAIL_A_WIDTHS = DATA_TABLE("hud/frame_tail_a_widths"), FRAME_TAIL_A_STEPS = DATA_TABLE("hud/frame_tail_a_steps"),
    FRAME_TAIL_B_WIDTHS = DATA_TABLE("hud/frame_tail_b_widths"), FRAME_TAIL_B_STEPS = DATA_TABLE("hud/frame_tail_b_steps"),
    FRAME_MIDDLE_WIDTHS = DATA_TABLE("hud/frame_middle_widths"), FRAME_MIDDLE_STEPS = DATA_TABLE("hud/frame_middle_steps"),
    LAPS_TO_GO_HEIGHTS = DATA_TABLE("hud/laps_to_go_heights"),
    COUNTDOWN_SHAPES = DATA_TABLE("hud/countdown_shapes"),      /* 8 bytes each: size, scale, x, y */
    GLYPH_SPRITE_XS = DATA_TABLE("hud/glyph_sprite_xs"), GLYPH_SPRITE_GLYPHS = DATA_TABLE("hud/glyph_sprite_glyphs"),
    GROW_SIZES = DATA_TABLE("hud/glyph_grow_sizes"), GROW_SCALES = DATA_TABLE("hud/glyph_grow_scales"),
    GROW_X_OFFSETS = DATA_TABLE("hud/glyph_grow_x_offsets"), GROW_Y_OFFSETS = DATA_TABLE("hud/glyph_grow_y_offsets"),
    MESSAGES = DATA_TABLE("hud/messages"),      /* a word a message, then the messages: a length byte, then a glyph word a letter */
    SOUND_RACE_START = DATA_TABLE("sound/race_start_by_car"),
    SOUND_COURSE_SCREEN = DATA_TABLE("sound/course_screen_by_car"),
    SOUND_FLAG = DATA_TABLE("sound/flag_by_car"),
    TRANSFERS = DATA_TABLE("video/transfers");  /* seven bytes a block's transfer: its length at +5 */

/* the place the messages' words name their first: the list's own, in bank $04 */
enum { MESSAGES_ORIGIN = 0xDF6D };

/* ---- the race load's and the results' packed pictures ---- */
static DataTable k_blocks[] = {
    [RACE_BLOCK_COURSE_ART] = DATA_TABLE("race/course_art"),
    [RACE_BLOCK_SHARED_ART] = DATA_TABLE("race/shared_art"),
    [RACE_BLOCK_SPLIT_ART] = DATA_TABLE("race/split_art"),
    [RACE_BLOCK_VIEWS_SPEED] = DATA_TABLE("race/views_speed"),
    [RACE_BLOCK_VIEWS_TEST_RUN] = DATA_TABLE("race/views_test_run"),
    [RACE_BLOCK_VIEWS_BATTLE] = DATA_TABLE("race/views_battle"),
    [RACE_BLOCK_VIEWS_STUNT] = DATA_TABLE("race/views_stunt"),
    [RACE_BLOCK_MODE_ART_SPEED] = DATA_TABLE("race/mode_art_speed"),
    [RACE_BLOCK_MODE_ART_BATTLE] = DATA_TABLE("race/mode_art_battle"),
    [RACE_BLOCK_MODE_ART_STUNT] = DATA_TABLE("race/mode_art_stunt"),
};
/* each block's transfer record among video/transfers */
static const uint8_t k_block_transfers[] = {
    [RACE_BLOCK_COURSE_ART] = 6, [RACE_BLOCK_SHARED_ART] = 3, [RACE_BLOCK_SPLIT_ART] = 8,
    [RACE_BLOCK_VIEWS_SPEED] = 13, [RACE_BLOCK_VIEWS_TEST_RUN] = 13, [RACE_BLOCK_VIEWS_BATTLE] = 13,
    [RACE_BLOCK_VIEWS_STUNT] = 13, [RACE_BLOCK_MODE_ART_SPEED] = 7, [RACE_BLOCK_MODE_ART_BATTLE] = 7,
    [RACE_BLOCK_MODE_ART_STUNT] = 7,
};
static DataTable k_results_pictures[] = {
    [RESULTS_PANEL_RACE] = DATA_TABLE("results/panel_race"), [RESULTS_PANEL_STUNT] = DATA_TABLE("results/panel_stunt"),
    [RESULTS_PANEL_TIMED] = DATA_TABLE("results/panel_timed"), [RESULTS_RECORDS_STUNT] = DATA_TABLE("results/records_stunt"),
    [RESULTS_RECORDS_TIMED] = DATA_TABLE("results/records_timed"), [RESULTS_PANEL_MENU] = DATA_TABLE("results/panel_menu"),
    [RESULTS_OVERLAY] = DATA_TABLE("results/overlay"),
};

void race_tables_load(void)
{
    static DataTable *const tables[] = {
        &SINE, &DEMO_SCRIPTS, &COURSE_SCRIPTS, &STUNT_COURSES, &BATTLE_COURSES, &ZOOM_BOXES, &ZOOM_TARGETS,
        &FLASH_SPRITE_PLACES, &COURSE_PALETTE, &COURSE_TIMES, &CLASS_TIMES, &STUNT_TIMES, &START_TIME_SIZES,
        &BANNER_SIZES, &TALLY_GLYPHS, &TALLY_X_ENDS, &STUNT_COUNT_STEPS, &CAR_PICTURES, &CAR_CHOICES,
        &CHAMPION_PALETTE, &TOTALS_WORD_LETTERS, &SPRITE_LISTS, &SPLIT_PANEL_SPRITES, &SPLIT_MAP_SPRITES,
        &SPLIT_SPRITE_SIZES, &CLASS_NAME_TILES, &BIG_DIGIT_GLYPHS, &SMALL_DIGIT_GLYPHS, &DIGIT_GROW_SIZES,
        &FRAME_X_OFFSETS, &FRAME_TAIL_A_WIDTHS, &FRAME_TAIL_A_STEPS, &FRAME_TAIL_B_WIDTHS, &FRAME_TAIL_B_STEPS,
        &FRAME_MIDDLE_WIDTHS, &FRAME_MIDDLE_STEPS, &LAPS_TO_GO_HEIGHTS, &COUNTDOWN_SHAPES, &GLYPH_SPRITE_XS,
        &GLYPH_SPRITE_GLYPHS, &GROW_SIZES, &GROW_SCALES, &GROW_X_OFFSETS, &GROW_Y_OFFSETS, &MESSAGES,
        &SOUND_RACE_START, &SOUND_COURSE_SCREEN, &SOUND_FLAG, &TRANSFERS,
        &k_blocks[0], &k_blocks[1], &k_blocks[2], &k_blocks[3], &k_blocks[4], &k_blocks[5], &k_blocks[6],
        &k_blocks[7], &k_blocks[8], &k_blocks[9],
        &k_results_pictures[0], &k_results_pictures[1], &k_results_pictures[2], &k_results_pictures[3],
        &k_results_pictures[4], &k_results_pictures[5], &k_results_pictures[6],
    };
    _Static_assert(sizeof k_blocks / sizeof k_blocks[0] == 10 && sizeof k_results_pictures / sizeof k_results_pictures[0] == 7,
                   "every picture loaded");

    DATA_TABLES_LOAD(tables);
}

uint8_t trig_sine(uint8_t angle) { return data_byte(&SINE, angle); }
uint8_t trig_cosine(uint8_t angle) { return data_byte(&SINE, 64u + angle); }
/* the Super FX's: the tables' address in any bank, from the cartridge image */
enum { SINE_ADDRESS = 0x96FE, COSINE_ADDRESS = 0x973E };
uint8_t trig_sine_in_bank(uint8_t bank, uint8_t angle) { return cart8(bank, (uint16_t)(SINE_ADDRESS + angle)); }
uint8_t trig_cosine_in_bank(uint8_t bank, uint8_t angle) { return cart8(bank, (uint16_t)(COSINE_ADDRESS + angle)); }

uint8_t demo_script_byte(uint16_t at) { return data_byte(&DEMO_SCRIPTS, at); }
uint16_t demo_script_word(uint16_t at) { return data_word(&DEMO_SCRIPTS, at); }

CartRef course_script(uint8_t course)
{
    unsigned i = (uint8_t)(course * 3);
    CartRef r = {data_byte(&COURSE_SCRIPTS, i + 2), data_word(&COURSE_SCRIPTS, i)};

    return r;
}

/* the course menu's race: the first script of the first scripts' bank ($05) */
CartRef course_menu_script(void) { return cart_ref(0x05, 0x8000); }

uint8_t course_in_list(CourseList list, uint16_t slot)
{
    return data_byte(list == COURSE_LIST_STUNT ? &STUNT_COURSES : &BATTLE_COURSES, slot);
}
uint16_t course_zoom_box_word(uint16_t box, int i) { return data_word(&ZOOM_BOXES, (unsigned)(box + 2 * i)); }
uint16_t course_zoom_target_word(uint16_t target, int i) { return data_word(&ZOOM_TARGETS, (unsigned)(target + 2 * i)); }
uint16_t course_flash_sprite_place(uint16_t stage) { return data_word(&FLASH_SPRITE_PLACES, (unsigned)(stage * 2)); }
uint16_t course_palette_colour(int i) { return data_word(&COURSE_PALETTE, (unsigned)(2 * i)); }

uint16_t block_transfer_length(int record) { return data_word(&TRANSFERS, (unsigned)(record * 7 + 5)); }

uint32_t race_block_unpack(RaceBlock block, uint8_t *out, uint32_t room)
{
    unpack_table(&k_blocks[block], out, room);
    return block_transfer_length(k_block_transfers[block]);
}

uint32_t results_picture_unpack(ResultsPicture which, uint8_t *out, uint32_t room)
{
    return unpack_table(&k_results_pictures[which], out, room);
}

uint8_t course_lap_time(uint8_t entry, int lap) { return data_byte(&COURSE_TIMES, (unsigned)(lap + entry)); }
uint8_t class_time(uint8_t course_class) { return data_byte(&CLASS_TIMES, course_class); }
uint8_t stunt_time(uint8_t entry) { return data_byte(&STUNT_TIMES, entry); }

uint16_t start_time_size(uint16_t step) { return data_word(&START_TIME_SIZES, step); }
uint8_t banner_size(uint16_t step) { return data_byte(&BANNER_SIZES, step); }
uint16_t tally_glyph(uint16_t i) { return data_word(&TALLY_GLYPHS, (unsigned)(2 * i)); }
uint16_t tally_x_end(uint16_t i) { return data_word(&TALLY_X_ENDS, (unsigned)(2 * i)); }
uint8_t stunt_count_step(uint16_t step) { return data_byte(&STUNT_COUNT_STEPS, step); }

uint16_t results_car_picture(uint16_t car) { return data_word(&CAR_PICTURES, (unsigned)(car * 2)); }
uint8_t results_car_choice(uint16_t i) { return data_byte(&CAR_CHOICES, i); }
uint16_t champion_palette_colour(int i) { return data_word(&CHAMPION_PALETTE, (unsigned)(2 * i)); }
uint8_t results_totals_word_letter(int i) { return data_byte(&TOTALS_WORD_LETTERS, (unsigned)i); }

uint8_t hud_sprite_list_byte(uint16_t at) { return data_byte(&SPRITE_LISTS, at); }
uint16_t split_panel_sprite_word(uint16_t at) { return data_word(&SPLIT_PANEL_SPRITES, at); }
uint16_t split_map_sprite_word(uint16_t at) { return data_word(&SPLIT_MAP_SPRITES, at); }
uint8_t split_sprite_size(uint16_t i) { return data_byte(&SPLIT_SPRITE_SIZES, i); }
uint8_t class_name_tile(uint16_t at) { return data_byte(&CLASS_NAME_TILES, at); }
uint16_t hud_big_digit_glyph(uint16_t at) { return data_word(&BIG_DIGIT_GLYPHS, at); }
uint16_t hud_small_digit_glyph(uint16_t at) { return data_word(&SMALL_DIGIT_GLYPHS, at); }
uint16_t hud_digit_grow_size(uint16_t step) { return data_word(&DIGIT_GROW_SIZES, step); }
uint16_t hud_frame_x_offset(uint16_t step) { return data_word(&FRAME_X_OFFSETS, step); }
uint16_t hud_frame_tail_a_width(uint16_t step) { return data_word(&FRAME_TAIL_A_WIDTHS, step); }
uint16_t hud_frame_tail_a_step(uint16_t step) { return data_word(&FRAME_TAIL_A_STEPS, step); }
uint16_t hud_frame_tail_b_width(uint16_t step) { return data_word(&FRAME_TAIL_B_WIDTHS, step); }
uint16_t hud_frame_tail_b_step(uint16_t step) { return data_word(&FRAME_TAIL_B_STEPS, step); }
uint16_t hud_frame_middle_width(uint16_t at) { return data_word(&FRAME_MIDDLE_WIDTHS, at); }
uint16_t hud_frame_middle_step(uint16_t at) { return data_word(&FRAME_MIDDLE_STEPS, at); }
uint8_t hud_laps_to_go_height(uint16_t step) { return data_byte(&LAPS_TO_GO_HEIGHTS, step); }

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
    uint16_t at = (uint16_t)(n * 8);
    HudShape s;

    s.size = data_word(&COUNTDOWN_SHAPES, at);
    s.scale = data_word(&COUNTDOWN_SHAPES, (unsigned)(at + 2));
    s.x = data_word(&COUNTDOWN_SHAPES, (unsigned)(at + 4));
    s.y = data_word(&COUNTDOWN_SHAPES, (unsigned)(at + 6));
    return s;
}

uint16_t glyph_sprite_start_x(uint16_t i) { return data_word(&GLYPH_SPRITE_XS, (unsigned)(2 * i)); }
uint16_t glyph_sprite_start_glyph(uint16_t i) { return data_word(&GLYPH_SPRITE_GLYPHS, (unsigned)(2 * i)); }
uint16_t glyph_grow_size(uint16_t at) { return data_word(&GROW_SIZES, at); }
uint16_t glyph_grow_scale(uint16_t at) { return data_word(&GROW_SCALES, at); }
uint16_t glyph_grow_x_offset(uint16_t at) { return data_word(&GROW_X_OFFSETS, at); }
uint16_t glyph_grow_y_offset(uint16_t at) { return data_word(&GROW_Y_OFFSETS, at); }

/* a message's own place among the messages, from the list */
static unsigned message(uint16_t index) { return (uint16_t)(data_word(&MESSAGES, index) - MESSAGES_ORIGIN); }
uint16_t hud_message_letters(uint16_t index) { return (uint16_t)(data_word(&MESSAGES, message(index)) & 0x00FF); }
uint16_t hud_message_glyph(uint16_t index, uint16_t k) { return data_word(&MESSAGES, message(index) + 1u + 2u * k); }

/* the map markers' looks, in the objects' block */
enum { MAP_MARKER_LOOKS = 0x0B46 };
uint16_t map_marker_look(int kind) { return object_block_word((uint16_t)(MAP_MARKER_LOOKS + 2 * kind)); }

uint8_t sound_race_start_command(uint8_t car) { return data_byte(&SOUND_RACE_START, car); }
uint8_t sound_course_screen_command(uint8_t car) { return data_byte(&SOUND_COURSE_SCREEN, car); }
uint8_t sound_flag_command(uint8_t car) { return data_byte(&SOUND_FLAG, car); }
