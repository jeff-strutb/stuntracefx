/*
 * video.h: data/tables/video, the video's tables, as the builder writes them
 * (builder/src/core/convert/convert_tables.c) and the game reads them
 * (data/video_tables.c).
 */
#ifndef SRFX_FORMAT_VIDEO_H
#define SRFX_FORMAT_VIDEO_H

#include <stdint.h>

#include "file.h"

#define SRFX_VIDEO_FILE "tables/video"
#define SRFX_VIDEO_MAGIC "SRVD"
#define SRFX_VIDEO_VERSION 2

/* ---- the windows' edges, as the band lists name them: the normal edges, the
   view's, each half's view, the split's, a row of the edge rows, or a byte of
   the edge records ---- */
typedef enum { EDGES_NORMAL, EDGES_VIEW, EDGES_TOP_VIEW, EDGES_BOTTOM_VIEW, EDGES_SPLIT, EDGES_ROW, EDGES_RECORD } EdgesKind;
typedef struct { uint8_t kind, pad; uint16_t at; } EdgesRef;    /* at: the row, or the records' byte */
enum { WINDOW_EDGE_ROWS = 448, WINDOW_EDGE_RECORDS_SIZE = 0x0E00 };
typedef struct { uint8_t lines, pad; EdgesRef edges; } WindowBandEntry;

/*
 * Where the original kept window edges, which the band lists name: the normal
 * edges at $7F:F857, the view's and each half's and the split's at $FFD1-$FFDD
 * in that order, the edge rows from $F883 (four bytes a row), the edge records
 * from $43D7. Anything else is the normal edges, as the original's tables
 * never name it.
 */
enum { EDGES_AT_NORMAL = 0xF857, EDGES_AT_NAMED = 0xFFD1, EDGES_AT_ROWS = 0xF883, EDGES_AT_RECORDS = 0x43D7 };

static inline EdgesRef edges_by_word(uint16_t w)
{
    EdgesRef r = {EDGES_NORMAL, 0, 0};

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

enum {
    SRFX_VIDEO_COURSES = 28,
    SRFX_COURSE_NAMES = SRFX_VIDEO_COURSES + 1,     /* the last is the records page's "BEST TOTAL" */
    SRFX_SPRITE_PIECES = 517, SRFX_FLASH_PIECES = 318, SRFX_SET_PIECES = 36, SRFX_OVERLAY_PIECES = 24,
    SRFX_BAND_LISTS = 13, SRFX_BAND_LIST_ENTRIES = 8, SRFX_PRESETS = 8,
    SRFX_EDGE_LISTS = 7, SRFX_EDGE_PAIRS = 512, SRFX_BONUS_CLASSES = 3, SRFX_NAME_BYTES = 24
};

typedef struct { uint8_t x, y, tile, attr, size; } SpritePiece;
typedef struct { uint16_t first, count; } SrfxSpriteGroup;      /* its first piece, its count word */
typedef struct { uint8_t stop, floor; } BandLimits;             /* the value that stops a step, and the floor */

typedef struct {
    uint16_t day[256], night[256];      /* its colours */
    uint16_t day_sky[55], night_sky[55];    /* its sky's colours by run */
} SrfxCourseColours;

typedef struct {
    SrfxFileHeader header;

    SrfxCourseColours colours[SRFX_VIDEO_COURSES];
    uint8_t night_sky[SRFX_VIDEO_COURSES];    /* whether the course has one */
    uint16_t course_models[SRFX_VIDEO_COURSES];
    uint16_t blend_bits[16];
    uint16_t cycles[6][22];             /* courses 3 and 7: colours 12-15 by the cycle's step */
    uint16_t fade_in_steps[128];
    uint16_t colour_cycles[3][8];
    uint16_t kept_colours[3][16];
    uint16_t status_colours[2][4];
    uint16_t gradient_band_starts[3];
    uint16_t backdrop_one_scrolls[4], backdrop_two_scrolls[4];
    uint16_t level_column_places[14], level_column_tiles[16];
    uint16_t level_words[31];
    uint8_t turn_resolve[9];            /* each turning picture's number, following those that name another */
    uint8_t cycle_low_day[44], cycle_low_late[44];
    uint8_t sky_runs[120];
    uint8_t row_cycle[6], row_cycle_battle[7];
    uint8_t fixed_levels[18];

    /* sprites */
    SrfxSpriteGroup groups[32], flash_groups[32];
    SpritePiece pieces[SRFX_SPRITE_PIECES], flash_pieces[SRFX_FLASH_PIECES], set_pieces[SRFX_SET_PIECES];
    SpritePiece overlay_pieces[SRFX_OVERLAY_PIECES];    /* x, y and tile */
    uint16_t piece_sets[32];            /* each set's first piece */
    uint16_t car_picture_words[3];
    uint16_t strip4_tiles[128], strip6_tiles[64];
    uint8_t piece_sets_by_selector[5];
    uint8_t course_names[SRFX_COURSE_NAMES][SRFX_NAME_BYTES];    /* its length, then a glyph a byte */
    uint8_t records_palette_stunt[4], records_palette_speed[4], records_palette_battle[4], records_palette_car[6];

    /* windows */
    EdgesRef layout_edges[8], paused_layout_edges[8];
    uint16_t layout_limits[2];
    uint8_t layout_lines[6][8];         /* by LayoutLines */
    uint8_t band_list_count[SRFX_BAND_LISTS];
    WindowBandEntry band_lists[SRFX_BAND_LISTS][SRFX_BAND_LIST_ENTRIES];
    WindowBandEntry presets[2][SRFX_PRESETS][3];    /* running, paused */
    WindowBandEntry start_bands[4];
    uint8_t oscillator_rates[8];        /* by level, from 1 */
    BandLimits top_band_limits[16], low_band_limits[2];
    uint8_t level_thresholds[64];
    uint8_t preset_edges[5][4];
    uint8_t record_pairs_two[533], record_pairs_one[1753], record_blocks[256], record_last[66];
    uint16_t edge_list_rows[SRFX_EDGE_LISTS], edge_list_count[SRFX_EDGE_LISTS], edge_list_first[SRFX_EDGE_LISTS];
    uint8_t edge_pairs[SRFX_EDGE_PAIRS][2];
    uint8_t bonus_first[SRFX_BONUS_CLASSES];
    uint8_t time_gate_bonuses[32];
    uint8_t top_band_starts[8];
} SrfxVideoTables;

#endif
