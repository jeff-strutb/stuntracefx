/*
 * video_tables.c: the video's tables (data/formats/video.h) and their reads.
 */
#include "data/tables.h"
#include "data/video_tables.h"

static const SrfxVideoTables *video;

void video_tables_load(void)
{
    video = data_file(SRFX_VIDEO_FILE, SRFX_VIDEO_MAGIC, SRFX_VIDEO_VERSION, sizeof *video);
}

/* a course's place in the courses' tables */
static unsigned course_of(int course) { return (unsigned)course % SRFX_VIDEO_COURSES; }

uint16_t turn_picture_resolve(uint16_t number)
{
    return number < sizeof video->turn_resolve ? video->turn_resolve[number] : number;
}

uint16_t course_models_word(int course) { return DATA_AT(video->course_models, course); }

/* ---- colours ---- */

uint16_t fade_in_step(uint8_t level) { return video->fade_in_steps[level & 0x7F]; }

uint16_t colour_cycle_colour(ColourCycle cycle, int i) { return DATA_AT(video->colour_cycles[cycle], i); }

uint16_t course_day_colour(int course, int colour) { return video->colours[course_of(course)].day[colour & 0xFF]; }
uint16_t course_night_colour(int course, int colour) { return video->colours[course_of(course)].night[colour & 0xFF]; }

uint16_t course_sky_colour(int course, int list, unsigned run)
{
    const SrfxCourseColours *c = &video->colours[course_of(course)];

    return list ? DATA_AT(c->night_sky, run) : DATA_AT(c->day_sky, run);
}

int course_has_night_sky(int course) { return video->night_sky[course_of(course)]; }

int colour_blends_to_night(int colour)
{
    return (video->blend_bits[(colour >> 4) & 15] >> (colour & 15)) & 1;
}

uint16_t kept_colour(KeptColour which, uint8_t step) { return DATA_AT(video->kept_colours[which], step); }

uint16_t status_colour(StatusColours set, int i) { return DATA_AT(video->status_colours[set], i); }

/* courses 3 and 7's cycling colours 12-15, four lists, the last two the same */
uint16_t course_cycle_colour(int course, int i, uint8_t at)
{
    static const uint8_t of_3[4] = {0, 1, 2, 3}, of_7[4] = {4, 5, 2, 3};

    return DATA_AT(video->cycles[course == 3 ? of_3[i] : of_7[i]], at / 2);
}

uint8_t course_cycle_low_byte(int late, uint8_t at)
{
    return late ? DATA_AT(video->cycle_low_late, at) : DATA_AT(video->cycle_low_day, at);
}

uint16_t gradient_band_start(int band) { return DATA_AT(video->gradient_band_starts, band); }

uint8_t sky_run_length(unsigned at) { return DATA_AT(video->sky_runs, at); }

uint8_t results_row_cycle_bits(int battle, uint8_t phase)
{
    return battle ? DATA_AT(video->row_cycle_battle, phase) : DATA_AT(video->row_cycle, phase);
}

uint8_t fixed_colour_level(uint8_t step) { return DATA_AT(video->fixed_levels, step); }

/* ---- the backdrop ---- */

uint16_t backdrop_one_scroll_base(int buffer) { return DATA_AT(video->backdrop_one_scrolls, buffer); }
uint16_t backdrop_two_scroll_base(int half) { return DATA_AT(video->backdrop_two_scrolls, half); }

uint16_t level_column_place(int column) { return DATA_AT(video->level_column_places, column); }
uint16_t level_column_tile(uint16_t at) { return DATA_AT(video->level_column_tiles, at / 2); }

/* ---- sprites ---- */

static SpritePiece piece_at(const SpritePiece *pieces, unsigned n, unsigned at)
{
    static const SpritePiece none;

    return at < n ? pieces[at] : none;
}
#define PIECE_AT(array, at) piece_at(array, sizeof array / sizeof array[0], at)

uint16_t sprite_group_first(int group) { return video->groups[group & 31].first; }
uint16_t sprite_group_count(int group) { return video->groups[group & 31].count; }
SpritePiece sprite_group_piece(uint16_t at) { return PIECE_AT(video->pieces, at); }
uint16_t flash_group_first(int set) { return video->flash_groups[set & 31].first; }
uint16_t flash_group_count(int set) { return video->flash_groups[set & 31].count; }
SpritePiece flash_group_piece(uint16_t at) { return PIECE_AT(video->flash_pieces, at); }
uint8_t piece_set_of(uint8_t selector) { return DATA_AT(video->piece_sets_by_selector, selector); }
uint16_t piece_set_first(uint16_t set) { return DATA_AT(video->piece_sets, set & 0x3F); }
SpritePiece piece_set_piece(uint16_t at) { return PIECE_AT(video->set_pieces, at); }

/* the three car pictures the overlay's palettes go by (the operands of its comparisons) */
uint8_t car_picture_palette(uint16_t picture)
{
    for (int i = 0; i < 3; i++)
        if (picture == video->car_picture_words[i])
            return (uint8_t)(2 * i);
    return 8;
}

SpritePiece overlay_piece(unsigned at) { return PIECE_AT(video->overlay_pieces, at); }

/* a course's name, or past the courses the records page's total's */
uint8_t course_name_byte(int course, unsigned i) { return DATA_AT(video->course_names[(unsigned)course % SRFX_COURSE_NAMES], i); }

uint8_t records_palette_stunt(uint8_t stage) { return DATA_AT(video->records_palette_stunt, stage); }
uint8_t records_palette_speed(uint8_t i) { return DATA_AT(video->records_palette_speed, i); }
uint8_t records_palette_battle(uint8_t stage) { return DATA_AT(video->records_palette_battle, stage); }
uint8_t records_palette_car(uint8_t car) { return DATA_AT(video->records_palette_car, car); }

/* the strips' tile words, eight bytes a strip of four, sixteen of six */
uint16_t strip4_tile(uint16_t selector, int i) { return DATA_AT(video->strip4_tiles, ((selector >> 1) & 0x00F8) / 2 + i); }
uint16_t strip6_tile(uint16_t selector, int i) { return DATA_AT(video->strip6_tiles, (selector & 0x0038) + i); }

/* ---- the windows ---- */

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

uint8_t window_layout_lines(LayoutLines which, uint16_t at) { return DATA_AT(video->layout_lines[which], at / 2); }

EdgesRef window_layout_edges(int paused, uint16_t at)
{
    static const EdgesRef normal;

    if (at / 2 >= 8)
        return normal;
    return paused ? video->paused_layout_edges[at / 2] : video->layout_edges[at / 2];
}

uint16_t window_layout_limit(int split) { return video->layout_limits[split != 0]; }

int window_band_list(uint8_t select, WindowBandEntry *out, int max)
{
    unsigned list = select / 2u;
    int n = 0;

    if (list >= SRFX_BAND_LISTS)
        return 0;
    for (; n < video->band_list_count[list] && n < max; n++)
        out[n] = video->band_lists[list][n];
    return n;
}

void window_band_preset(int paused, uint8_t index, WindowBandEntry out[3])
{
    int i;

    for (i = 0; i < 3; i++)
        out[i] = video->presets[paused != 0][(index / 2u) % SRFX_PRESETS][i];
}

uint8_t window_oscillator_rate(uint8_t level) { return DATA_AT(video->oscillator_rates, level - 1); }

BandLimits window_top_band_limits(uint8_t at) { return video->top_band_limits[(at / 2) & 15]; }
BandLimits window_low_band_limits(int raised) { return video->low_band_limits[raised != 0]; }
uint8_t window_level_threshold(int at) { return DATA_AT(video->level_thresholds, at); }

void window_preset_edges(EdgesKind which, uint8_t out[4])
{
    unsigned entry = which == EDGES_NORMAL ? 0u : (unsigned)(1 + which - EDGES_VIEW);
    int i;

    for (i = 0; i < 4; i++)
        out[i] = entry < 5 ? video->preset_edges[entry][i] : 0;
}

uint8_t window_record_pair_byte(int two_players, unsigned at)
{
    return two_players ? DATA_AT(video->record_pairs_two, at) : DATA_AT(video->record_pairs_one, at);
}
uint8_t window_record_block_byte(int block, unsigned at) { return DATA_AT(video->record_blocks, 0x20u * (unsigned)block + at); }
uint8_t window_record_last_byte(unsigned at) { return DATA_AT(video->record_last, at); }

WindowBandEntry window_start_band(int i) { return video->start_bands[i & 3]; }

int window_edge_list(uint16_t select, int *first_row, uint8_t pairs[][2], int max)
{
    unsigned list = select / 2u % SRFX_EDGE_LISTS, first = video->edge_list_first[list];
    int n = video->edge_list_count[list], i;

    *first_row = video->edge_list_rows[list];
    if (n > max)
        n = max;
    for (i = 0; i < n; i++) {
        pairs[i][0] = video->edge_pairs[first + i][0];
        pairs[i][1] = video->edge_pairs[first + i][1];
    }
    return n;
}

uint16_t window_level_word(int at) { return DATA_AT(video->level_words, at / 2); }

uint8_t time_gate_bonus(uint8_t course_class, uint8_t stage)
{
    return DATA_AT(video->time_gate_bonuses, video->bonus_first[course_class % SRFX_BONUS_CLASSES] + stage);
}

uint8_t window_top_band_start(uint8_t at) { return DATA_AT(video->top_band_starts, at); }
