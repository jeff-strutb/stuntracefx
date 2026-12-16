/*
 * video_tables.c: the video's tables, each a file of the game's data
 * (data/tables.h) named here once, and their reads. The tables in the code
 * the original copied to work RAM are read by the address they ran at
 * (data/tables.h's ram_table_* and object_block_*), as their own data names
 * them.
 */
#include <stdio.h>

#include "data/race_tables.h"
#include "data/tables.h"
#include "data/unpack.h"
#include "data/video_tables.h"

/* ---- packed art and maps ---- */

/* by its picture, and its transfer record's number among video/transfers (-1: none, its unpacked size) */
static struct { DataTable pack; int transfer; } k_video_blocks[] = {
    [VIDEO_BLOCK_SPRITE_ART] = {DATA_TABLE("video/sprite_art"), 0},
    [VIDEO_BLOCK_SHARED_ART] = {DATA_TABLE("video/shared_art"), 1},
    [VIDEO_BLOCK_HUD_FRAME_SPEED] = {DATA_TABLE("video/hud_frame_speed"), 4},
    [VIDEO_BLOCK_HUD_FRAME_STUNT] = {DATA_TABLE("video/hud_frame_stunt"), 5},
    [VIDEO_BLOCK_SPLIT_PANEL_MAP] = {DATA_TABLE("video/split_panel_map"), 9},
    [VIDEO_BLOCK_HUD_CARS] = {DATA_TABLE("video/hud_cars"), -1},
    [VIDEO_BLOCK_HUD_PIECES] = {DATA_TABLE("video/hud_pieces"), -1},
    [VIDEO_BLOCK_AFTER_SPEED] = {DATA_TABLE("video/after_speed"), -1},
    [VIDEO_BLOCK_AFTER_STUNT] = {DATA_TABLE("video/after_stunt"), -1},
    [VIDEO_BLOCK_AFTER_ALL] = {DATA_TABLE("video/after_all"), -1},
    [VIDEO_BLOCK_SPLIT_FRAME_ART] = {DATA_TABLE("video/split_frame_art"), -1},
    [VIDEO_BLOCK_SPLIT_FRAME_MAP] = {DATA_TABLE("video/split_frame_map"), -1},
    [VIDEO_BLOCK_SPLIT_SPRITE_ART] = {DATA_TABLE("video/split_sprite_art"), -1},
    [VIDEO_BLOCK_COURSE_PICTURES] = {DATA_TABLE("video/course_pictures"), -1},
    [VIDEO_BLOCK_HUD_PICTURE] = {DATA_TABLE("video/hud_picture"), -1},
    [VIDEO_BLOCK_RESULTS_CARS] = {DATA_TABLE("video/results_cars"), -1},
};
enum { VIDEO_BLOCKS = sizeof k_video_blocks / sizeof k_video_blocks[0] };

uint32_t video_block_unpack(VideoBlock block, uint8_t *out, uint32_t room)
{
    uint32_t size = unpack_table(&k_video_blocks[block].pack, out, room);

    return k_video_blocks[block].transfer < 0 ? size : block_transfer_length(k_video_blocks[block].transfer);
}

/* each course's own files, course/NN/<name>: its backdrop's art and map (a
   second of each on some courses), its colours 16-255 by day and by night
   and 0-15 by day and by night (the low blocks running on into its sky's
   colours, $20 on) */
enum { COURSES = 28 };
typedef enum { COURSE_DAY_COLOURS = 4, COURSE_NIGHT_COLOURS, COURSE_DAY_LOW_COLOURS, COURSE_NIGHT_LOW_COLOURS, COURSE_FILES } CourseFile;
static const char *const k_course_files[COURSE_FILES] = {
    [COURSE_BACKDROP_ART] = "backdrop_art", [COURSE_BACKDROP_ART_2] = "backdrop_art_2",
    [COURSE_BACKDROP_MAP] = "backdrop_map", [COURSE_BACKDROP_MAP_2] = "backdrop_map_2",
    [COURSE_DAY_COLOURS] = "day_colours", [COURSE_NIGHT_COLOURS] = "night_colours",
    [COURSE_DAY_LOW_COLOURS] = "day_low_colours", [COURSE_NIGHT_LOW_COLOURS] = "night_low_colours",
};
static DataTable k_course[COURSES][COURSE_FILES];
static char k_course_names[COURSES][COURSE_FILES][40];

/* the art's transfer records among video/transfers, the first part's and the second's */
enum { COURSE_ART_TRANSFER = 10, COURSE_ART_2_TRANSFER = 11 };

static DataTable *course_file(int course, int file) { return &k_course[(unsigned)course % COURSES][file]; }

int course_block_present(int course, CourseBlock block) { return data_table_present(course_file(course, block)); }

uint32_t course_block_unpack(int course, CourseBlock block, uint8_t *out, uint32_t room)
{
    uint32_t size = unpack_table(course_file(course, block), out, room);

    switch (block) {
    case COURSE_BACKDROP_ART:
        return block_transfer_length(COURSE_ART_TRANSFER);
    case COURSE_BACKDROP_ART_2:
        return block_transfer_length(COURSE_ART_2_TRANSFER);
    default:
        return size;
    }
}

/* the turning pictures: three bytes each, the packed data's end and bank;
   an end below $8000 is another picture's number */
enum { TURN_PICTURES = 8 };
static DataTable TURN_PICTURE_LIST = DATA_TABLE("video/turn_pictures");
static DataTable k_turn_pictures[TURN_PICTURES] = {
    DATA_TABLE("video/turn_picture_0"), DATA_TABLE("video/turn_picture_1"), DATA_TABLE("video/turn_picture_2"),
    DATA_TABLE("video/turn_picture_3"), DATA_TABLE("video/turn_picture_4"), DATA_TABLE("video/turn_picture_5"),
    DATA_TABLE("video/turn_picture_6"), DATA_TABLE("video/turn_picture_7"),
};

uint16_t turn_picture_resolve(uint16_t number)
{
    for (;;) {
        uint16_t end = data_word(&TURN_PICTURE_LIST, (unsigned)(number * 3));

        if (end >= 0x8000)
            return number;
        number = end;
    }
}

uint32_t turn_picture_unpack(uint16_t number, uint8_t *out, uint32_t room)
{
    return number < TURN_PICTURES ? unpack_table(&k_turn_pictures[number], out, room) : 0;
}

static DataTable
    COURSE_MODELS = DATA_TABLE("course/models"),
    BLEND_BITS = DATA_TABLE("course/blend_bits"),
    CYCLE_LOW_DAY = DATA_TABLE("course/cycle_low_day"), CYCLE_LOW_LATE = DATA_TABLE("course/cycle_low_late"),
    SKY_RUNS = DATA_TABLE("course/sky_runs"),
    ROW_CYCLE = DATA_TABLE("results/row_cycle"), ROW_CYCLE_BATTLE = DATA_TABLE("results/row_cycle_battle"),
    FIXED_LEVELS = DATA_TABLE("video/fixed_levels"),
    LEVEL_COLUMN_PLACES = DATA_TABLE("video/level_column_places"), LEVEL_COLUMN_TILES = DATA_TABLE("video/level_column_tiles"),
    SPRITE_GROUPS = DATA_TABLE("sprites/groups"), SPRITE_PIECES = DATA_TABLE("sprites/pieces"),
    FLASH_GROUPS = DATA_TABLE("sprites/flash_groups"), FLASH_PIECES = DATA_TABLE("sprites/flash_pieces"),
    PIECE_SETS_BY_SELECTOR = DATA_TABLE("sprites/piece_sets_by_selector"), PIECE_SETS = DATA_TABLE("sprites/piece_sets"),
    PIECE_SET_PIECES = DATA_TABLE("sprites/piece_set_pieces"),
    CAR_PICTURE_WORDS = DATA_TABLE("results/car_picture_words"), OVERLAY_PIECES = DATA_TABLE("results/overlay_pieces"),
    COURSE_NAMES = DATA_TABLE("video/course_names"),
    RECORDS_STUNT_PALETTES = DATA_TABLE("records/stunt_palettes"), RECORDS_SPEED_PALETTES = DATA_TABLE("records/speed_palettes"),
    RECORDS_BATTLE_PALETTES = DATA_TABLE("records/battle_palettes"), RECORDS_CAR_PALETTES = DATA_TABLE("records/car_palettes"),
    PRESET_EDGES = DATA_TABLE("window/preset_edges"),
    RECORD_PAIRS_TWO = DATA_TABLE("window/record_pairs_two"), RECORD_PAIRS_ONE = DATA_TABLE("window/record_pairs_one"),
    RECORD_BLOCKS = DATA_TABLE("window/record_blocks"), RECORD_LAST = DATA_TABLE("window/record_last"),
    START_BANDS = DATA_TABLE("window/start_bands"),
    EDGE_LIST_ROWS = DATA_TABLE("window/edge_list_rows"),
    EDGE_LISTS = DATA_TABLE("window/edge_lists"),       /* a word a list (its place), then the lists */
    LEVEL_TABLE = DATA_TABLE("window/level_table"),
    TIME_GATE_BONUSES = DATA_TABLE("race/time_gate_bonuses"),     /* a word a class (its list's place), then the lists */
    TOP_BAND_STARTS = DATA_TABLE("window/top_band_starts");
/* courses 3 and 7's cycling colours 12-15, four lists of words, the last two the same */
static DataTable k_cycles[6] = {
    DATA_TABLE("course/cycle_0"), DATA_TABLE("course/cycle_1"), DATA_TABLE("course/cycle_2"),
    DATA_TABLE("course/cycle_3"), DATA_TABLE("course/cycle_4"), DATA_TABLE("course/cycle_5"),
};
static const uint8_t k_cycle_3[4] = {0, 1, 2, 3}, k_cycle_7[4] = {4, 5, 2, 3};

/* the places their own words count from: the first word's, the address in
   their banks the lists' words give for the files' first bytes */
enum { COURSE_NAMES_ORIGIN = 0x8000, EDGE_LISTS_ORIGIN = 0xF98B, TIME_GATE_BONUSES_ORIGIN = 0xF115 };

void video_tables_load(void)
{
    static DataTable *const tables[] = {
        &TURN_PICTURE_LIST, &COURSE_MODELS, &BLEND_BITS, &CYCLE_LOW_DAY, &CYCLE_LOW_LATE, &SKY_RUNS, &ROW_CYCLE,
        &ROW_CYCLE_BATTLE, &FIXED_LEVELS, &LEVEL_COLUMN_PLACES, &LEVEL_COLUMN_TILES, &SPRITE_GROUPS, &SPRITE_PIECES,
        &FLASH_GROUPS, &FLASH_PIECES, &PIECE_SETS_BY_SELECTOR, &PIECE_SETS, &PIECE_SET_PIECES, &CAR_PICTURE_WORDS,
        &OVERLAY_PIECES, &COURSE_NAMES, &RECORDS_STUNT_PALETTES, &RECORDS_SPEED_PALETTES, &RECORDS_BATTLE_PALETTES,
        &RECORDS_CAR_PALETTES, &PRESET_EDGES, &RECORD_PAIRS_TWO, &RECORD_PAIRS_ONE, &RECORD_BLOCKS, &RECORD_LAST,
        &START_BANDS, &EDGE_LIST_ROWS, &EDGE_LISTS, &LEVEL_TABLE, &TIME_GATE_BONUSES, &TOP_BAND_STARTS,
    };
    DataTable *each[VIDEO_BLOCKS + TURN_PICTURES + 6 + COURSES * COURSE_FILES];
    int n = 0, i, c, f;

    DATA_TABLES_LOAD(tables);
    for (i = 0; i < VIDEO_BLOCKS; i++)
        each[n++] = &k_video_blocks[i].pack;
    for (i = 0; i < TURN_PICTURES; i++)
        each[n++] = &k_turn_pictures[i];
    for (i = 0; i < 6; i++)
        each[n++] = &k_cycles[i];
    for (c = 0; c < COURSES; c++)
        for (f = 0; f < COURSE_FILES; f++) {
            DataTable *t = &k_course[c][f];

            snprintf(k_course_names[c][f], sizeof k_course_names[c][f], "course/%02d/%s", c, k_course_files[f]);
            t->name = k_course_names[c][f];
            /* a second backdrop and a night sky only where the course has them */
            t->optional = f == COURSE_BACKDROP_ART_2 || f == COURSE_BACKDROP_MAP_2 || f == COURSE_NIGHT_LOW_COLOURS;
            each[n++] = t;
        }
    data_tables_load(each, n);
}

uint16_t course_models_word(int course) { return data_word(&COURSE_MODELS, (unsigned)(course * 2)); }

/* ---- colours ---- */

enum {
    FADE_IN_STEPS = 0xAC9D,
    CYCLE_10 = 0xB71B, CYCLE_11 = 0xB6FB, CYCLE_12 = 0xB70B,
    KEPT_E3 = 0xB4E9, KEPT_E1 = 0xB505, KEPT_E2 = 0xB521,
    STATUS_KEPT = 0xB5B9, STATUS_HIGH = 0xB5B1,
    GRADIENT_BAND_STARTS = 0xE69C,
};
static uint8_t ram7e_byte(uint16_t at, unsigned offset) { return ram_table_byte((uint16_t)(at + offset)); }
static uint16_t ram7e_word(uint16_t at, unsigned offset) { return ram_table_word((uint16_t)(at + offset)); }

uint16_t fade_in_step(uint8_t level) { return ram7e_word(FADE_IN_STEPS, (uint8_t)(level << 1)); }

uint16_t colour_cycle_colour(ColourCycle cycle, int i)
{
    uint16_t table = cycle == COLOUR_CYCLE_10 ? CYCLE_10 : cycle == COLOUR_CYCLE_11 ? CYCLE_11 : CYCLE_12;

    return ram7e_word(table, (unsigned)(i * 2));
}

uint16_t course_day_colour(int course, int colour)
{
    return data_word(course_file(course, colour < 16 ? COURSE_DAY_LOW_COLOURS : COURSE_DAY_COLOURS), (unsigned)(2 * colour));
}

uint16_t course_night_colour(int course, int colour)
{
    return data_word(course_file(course, colour < 16 ? COURSE_NIGHT_LOW_COLOURS : COURSE_NIGHT_COLOURS), (unsigned)(2 * colour));
}

uint16_t course_sky_colour(int course, int list, unsigned run)
{
    return data_word(course_file(course, list ? COURSE_NIGHT_LOW_COLOURS : COURSE_DAY_LOW_COLOURS), 2 * run + 0x20);
}

int course_has_night_sky(int course) { return data_table_present(course_file(course, COURSE_NIGHT_LOW_COLOURS)); }

int colour_blends_to_night(int colour)
{
    uint16_t bits = data_word(&BLEND_BITS, (unsigned)((colour >> 3) & 0x1E));

    return (bits >> (colour & 15)) & 1;
}

uint16_t kept_colour(KeptColour which, uint8_t step)
{
    uint16_t table = which == KEPT_COLOUR_E1 ? KEPT_E1 : which == KEPT_COLOUR_E2 ? KEPT_E2 : KEPT_E3;

    return ram7e_word(table, (unsigned)(step * 2));
}

uint16_t status_colour(StatusColours set, int i)
{
    return ram7e_word(set == STATUS_COLOURS_KEPT ? STATUS_KEPT : STATUS_HIGH, (unsigned)(i * 2));
}

uint16_t course_cycle_colour(int course, int i, uint8_t at)
{
    return data_word(&k_cycles[course == 3 ? k_cycle_3[i] : k_cycle_7[i]], at);
}

uint8_t course_cycle_low_byte(int late, uint8_t at) { return data_byte(late ? &CYCLE_LOW_LATE : &CYCLE_LOW_DAY, at); }

uint16_t gradient_band_start(int band) { return ram7e_word(GRADIENT_BAND_STARTS, (unsigned)(band * 2)); }

uint8_t sky_run_length(unsigned at) { return data_byte(&SKY_RUNS, at); }

uint8_t results_row_cycle_bits(int battle, uint8_t phase) { return data_byte(battle ? &ROW_CYCLE_BATTLE : &ROW_CYCLE, phase); }

uint8_t fixed_colour_level(uint8_t step) { return data_byte(&FIXED_LEVELS, step); }

/* ---- the backdrop ---- */

enum { BACKDROP_ONE_SCROLLS = 0xE811, BACKDROP_TWO_SCROLLS = 0xE920 };

uint16_t backdrop_one_scroll_base(int buffer) { return ram7e_word(BACKDROP_ONE_SCROLLS, (unsigned)(buffer * 2)); }
uint16_t backdrop_two_scroll_base(int half) { return ram7e_word(BACKDROP_TWO_SCROLLS, (unsigned)(half * 2)); }

uint16_t level_column_place(int column) { return data_word(&LEVEL_COLUMN_PLACES, (unsigned)(2 * column)); }
uint16_t level_column_tile(uint16_t at) { return data_word(&LEVEL_COLUMN_TILES, at); }

/* ---- sprites ---- */

static SpritePiece piece_at(DataTable *pieces, uint16_t at)
{
    SpritePiece s;

    s.x = data_byte(pieces, at);
    s.y = data_byte(pieces, (unsigned)at + 1);
    s.tile = data_byte(pieces, (unsigned)at + 2);
    s.attr = data_byte(pieces, (unsigned)at + 3);
    s.size = data_byte(pieces, (unsigned)at + 4);
    return s;
}

/* four bytes a group: its first piece's byte offset, its count word; five bytes a piece */
uint16_t sprite_group_first(int group) { return data_word(&SPRITE_GROUPS, (unsigned)(group * 4)); }
uint16_t sprite_group_count(int group) { return data_word(&SPRITE_GROUPS, (unsigned)(group * 4 + 2)); }
SpritePiece sprite_group_piece(uint16_t at) { return piece_at(&SPRITE_PIECES, at); }
uint16_t flash_group_first(int set) { return data_word(&FLASH_GROUPS, (unsigned)(set * 4)); }
uint16_t flash_group_count(int set) { return data_word(&FLASH_GROUPS, (unsigned)(set * 4 + 2)); }
SpritePiece flash_group_piece(uint16_t at) { return piece_at(&FLASH_PIECES, at); }
uint8_t piece_set_of(uint8_t selector) { return data_byte(&PIECE_SETS_BY_SELECTOR, selector); }
uint16_t piece_set_first(uint16_t set) { return data_word(&PIECE_SETS, (unsigned)((uint16_t)(set << 2) & 0xFF)); }
SpritePiece piece_set_piece(uint16_t at) { return piece_at(&PIECE_SET_PIECES, at); }

/* the three car pictures the overlay's palettes go by (the operands of its
   comparisons), and its pieces: three bytes each, x, y, tile */
uint8_t car_picture_palette(uint16_t picture)
{
    if (picture == data_word(&CAR_PICTURE_WORDS, 0))
        return 0;
    if (picture == data_word(&CAR_PICTURE_WORDS, 2))
        return 2;
    if (picture == data_word(&CAR_PICTURE_WORDS, 4))
        return 4;
    return 8;
}

SpritePiece overlay_piece(unsigned at)
{
    SpritePiece s = {0, 0, 0, 0, 0};

    s.x = data_byte(&OVERLAY_PIECES, at);
    s.y = data_byte(&OVERLAY_PIECES, at + 1);
    s.tile = data_byte(&OVERLAY_PIECES, at + 2);
    return s;
}

/* the courses' names: a word each (by the course's byte, doubled) naming its text */
uint8_t course_name_byte(int course, unsigned i)
{
    uint16_t text = data_word(&COURSE_NAMES, (uint8_t)(course * 2));

    return data_byte(&COURSE_NAMES, (uint16_t)(text + i) - (unsigned)COURSE_NAMES_ORIGIN);
}

uint8_t records_palette_stunt(uint8_t stage) { return data_byte(&RECORDS_STUNT_PALETTES, stage); }
uint8_t records_palette_speed(uint8_t i) { return data_byte(&RECORDS_SPEED_PALETTES, i); }
uint8_t records_palette_battle(uint8_t stage) { return data_byte(&RECORDS_BATTLE_PALETTES, stage); }
uint8_t records_palette_car(uint8_t car) { return data_byte(&RECORDS_CAR_PALETTES, car); }

/* the strips' tile words, eight bytes a strip of four, sixteen of six (the objects' block) */
enum { STRIP4_TILES = 0x09CD, STRIP6_TILES = 0x0A66 };

uint16_t strip4_tile(uint16_t selector, int i)
{
    return object_block_word((uint16_t)(STRIP4_TILES + ((selector >> 1) & 0x00F8) + 2 * i));
}

uint16_t strip6_tile(uint16_t selector, int i)
{
    return object_block_word((uint16_t)(STRIP6_TILES + ((selector & 0x0038) << 1) + 2 * i));
}

/* ---- the windows ---- */

/*
 * Where the original kept window edges, which the band lists name: the
 * normal edges at $7F:F857, the view's and each half's and the split's at
 * $FFD1-$FFDD in that order, the edge rows from $F883 (four bytes a row),
 * the edge records from $43D7. Anything else is the normal edges, as the
 * original's tables never name it.
 */
enum { EDGES_AT_NORMAL = 0xF857, EDGES_AT_NAMED = 0xFFD1, EDGES_AT_ROWS = 0xF883, EDGES_AT_RECORDS = 0x43D7 };

static EdgesRef edges_by_word(uint16_t w)
{
    EdgesRef r = {EDGES_NORMAL, 0};

    if (w >= EDGES_AT_NAMED && w < EDGES_AT_NAMED + 16 && !((w - EDGES_AT_NAMED) & 3)) {
        r.kind = (uint8_t)(EDGES_VIEW + (w - EDGES_AT_NAMED) / 4);
    } else if (w >= EDGES_AT_ROWS && w < EDGES_AT_ROWS + WINDOW_EDGE_ROWS * 4) {
        r.kind = EDGES_ROW;
        r.at = (uint16_t)((w - EDGES_AT_ROWS) / 4);
    } else if (w >= EDGES_AT_RECORDS && w + 4u <= EDGES_AT_RECORDS + WINDOW_EDGE_RECORDS_SIZE) {
        r.kind = EDGES_RECORD;
        r.at = (uint16_t)(w - EDGES_AT_RECORDS);
    }
    return r;
}

static uint16_t edges_word(EdgesRef r)
{
    switch (r.kind) {
    case EDGES_VIEW: case EDGES_TOP_VIEW: case EDGES_BOTTOM_VIEW: case EDGES_SPLIT:
        return (uint16_t)(EDGES_AT_NAMED + 4 * (r.kind - EDGES_VIEW));
    case EDGES_ROW:
        return (uint16_t)(EDGES_AT_ROWS + 4 * r.at);
    case EDGES_RECORD:
        return (uint16_t)(EDGES_AT_RECORDS + r.at);
    default:
        return EDGES_AT_NORMAL;
    }
}

/* as the original stepped a repeating band's address four bytes a line */
EdgesRef edges_ref_on(EdgesRef edges, int lines) { return edges_by_word((uint16_t)(edges_word(edges) + 4 * lines)); }

static WindowBandEntry band_entry(uint8_t lines, uint16_t edges)
{
    WindowBandEntry e;

    e.lines = lines;
    e.edges = edges_by_word(edges);
    return e;
}

/* the work RAM block's: the layouts' counts and edges by the layout's place, the layouts'
   ends, the band lists' and presets' places, the oscillator's rates, the
   fixed colour bands' limits and the level steps' thresholds */
enum {
    LAYOUT_ONE_TOP_LINES = 0xE0B4, LAYOUT_ONE_MIDDLE_LINES = 0xE0B5,
    LAYOUT_TWO_TOP_LINES = 0xE0C2, LAYOUT_TWO_MIDDLE_LINES = 0xE0C3,
    LAYOUT_PAUSED_TOP_LINES = 0xE0CA, LAYOUT_PAUSED_MIDDLE_LINES = 0xE0CB,
    LAYOUT_EDGES = 0xE0D2, LAYOUT_PAUSED_EDGES = 0xE0E0, LAYOUT_LIMITS = 0xDBC5,
    BAND_LISTS = 0xD8DE, BAND_PRESETS = 0xD9C5, BAND_PRESETS_PAUSED = 0xDA1D,
    OSCILLATOR_RATES = 0xD30D, TOP_BAND_LIMITS = 0xD5AA, LOW_BAND_LIMITS = 0xD56E, LEVEL_THRESHOLDS = 0xD5B3,
};

uint8_t window_layout_lines(LayoutLines which, uint16_t at)
{
    static const uint16_t tables[6] = {
        LAYOUT_ONE_TOP_LINES, LAYOUT_ONE_MIDDLE_LINES, LAYOUT_TWO_TOP_LINES,
        LAYOUT_TWO_MIDDLE_LINES, LAYOUT_PAUSED_TOP_LINES, LAYOUT_PAUSED_MIDDLE_LINES,
    };

    return ram7e_byte(tables[which], at);
}

EdgesRef window_layout_edges(int paused, uint16_t at)
{
    return edges_by_word(ram7e_word(paused ? LAYOUT_PAUSED_EDGES : LAYOUT_EDGES, at));
}

uint16_t window_layout_limit(int split) { return ram7e_word(LAYOUT_LIMITS, split ? 2u : 0u); }

/* a list's entries: a count, then its edges' word; a count of 0 ends it */
int window_band_list(uint8_t select, WindowBandEntry *out, int max)
{
    uint16_t p = ram7e_word(BAND_LISTS, select);
    int n = 0;

    while (ram_table_byte(p) && n < max) {
        out[n++] = band_entry(ram_table_byte(p), ram_table_word((uint16_t)(p + 1)));
        p = (uint16_t)(p + 3);
    }
    return n;
}

void window_band_preset(int paused, uint8_t index, WindowBandEntry out[3])
{
    uint16_t p = ram7e_word(paused ? BAND_PRESETS_PAUSED : BAND_PRESETS, index);
    int i;

    for (i = 0; i < 3; i++, p = (uint16_t)(p + 3))
        out[i] = band_entry(ram_table_byte(p), ram_table_word((uint16_t)(p + 1)));
}

uint8_t window_oscillator_rate(uint8_t level) { return ram_table_byte((uint16_t)(OSCILLATOR_RATES + level - 1)); }

static BandLimits limits_at(uint16_t at)
{
    BandLimits l;

    l.stop = ram_table_byte(at);
    l.floor = ram_table_byte((uint16_t)(at + 1));
    return l;
}

BandLimits window_top_band_limits(uint8_t at) { return limits_at((uint16_t)(TOP_BAND_LIMITS + at)); }
BandLimits window_low_band_limits(int raised) { return limits_at((uint16_t)(LOW_BAND_LIMITS + (raised ? 2 : 0))); }
uint8_t window_level_threshold(int at) { return ram7e_byte(LEVEL_THRESHOLDS, (unsigned)at); }

/* the five fixed edges (four bytes each), the records' pairs (two
   players', one player's), one player's eight blocks (32 bytes apart) and
   last block, the four starting bands (count and edges' word, four bytes
   each), the edge lists' first rows (as row * 4) and places, the fixed
   colour's table, the time gates' bonuses by class and the top band's start
   by car: the tables above */
void window_preset_edges(EdgesKind which, uint8_t out[4])
{
    unsigned at = (unsigned)(which == EDGES_NORMAL ? 0 : 4 * (1 + which - EDGES_VIEW));
    int i;

    for (i = 0; i < 4; i++)
        out[i] = data_byte(&PRESET_EDGES, at + (unsigned)i);
}

uint8_t window_record_pair_byte(int two_players, unsigned at) { return data_byte(two_players ? &RECORD_PAIRS_TWO : &RECORD_PAIRS_ONE, at); }
uint8_t window_record_block_byte(int block, unsigned at) { return data_byte(&RECORD_BLOCKS, (unsigned)(0x20 * block) + at); }
uint8_t window_record_last_byte(unsigned at) { return data_byte(&RECORD_LAST, at); }

WindowBandEntry window_start_band(int i)
{
    unsigned at = (unsigned)(4 * i);

    return band_entry(data_byte(&START_BANDS, at), data_word(&START_BANDS, at + 1));
}

int window_edge_list(uint16_t select, int *first_row, uint8_t pairs[][2], int max)
{
    unsigned list = (uint16_t)(data_word(&EDGE_LISTS, select) - EDGE_LISTS_ORIGIN), at = 0;
    int n = 0;

    *first_row = data_word(&EDGE_LIST_ROWS, select) / 4;
    for (;;) {
        if (n < max) {
            pairs[n][0] = data_byte(&EDGE_LISTS, list + at);
            pairs[n][1] = data_byte(&EDGE_LISTS, list + at + 1);
        }
        at += 2;
        n++;
        if (data_byte(&EDGE_LISTS, list + at) == 0xFF)
            break;
    }
    return n < max ? n : max;
}

uint16_t window_level_word(int at) { return data_word(&LEVEL_TABLE, (unsigned)at); }

uint8_t time_gate_bonus(uint8_t course_class, uint8_t stage)
{
    unsigned bonuses = (uint16_t)(data_word(&TIME_GATE_BONUSES, 2u * course_class) - TIME_GATE_BONUSES_ORIGIN);

    return data_byte(&TIME_GATE_BONUSES, bonuses + stage);
}

uint8_t window_top_band_start(uint8_t at) { return data_byte(&TOP_BAND_STARTS, at); }
