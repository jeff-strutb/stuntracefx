/*
 * race.h: data/tables/race, the race's and the HUD's tables, as the builder
 * writes them (builder/src/core/convert/convert_tables.c) and the game reads
 * them (data/race_tables.c).
 */
#ifndef SRFX_FORMAT_RACE_H
#define SRFX_FORMAT_RACE_H

#include <stdint.h>

#include "file.h"

#define SRFX_RACE_FILE "tables/race"
#define SRFX_RACE_MAGIC "SRRC"
#define SRFX_RACE_VERSION 1

enum { SRFX_CATCH_UP_LEVELS = 48, SRFX_CATCH_UPS = 49, SRFX_MESSAGES = 24, SRFX_MESSAGE_GLYPHS = 256 };

typedef struct { uint16_t restart_limit, position_scale; } SrfxCatchUp;
typedef struct { uint16_t size, scale, x, y; } SrfxHudShape;
typedef struct { uint16_t letters, first; } SrfxMessage;    /* its length word, and its letters' place in `glyphs` */

typedef struct {
    SrfxFileHeader header;

    /* the rubber band: each course's first pair, and the pairs a rank gap on from it */
    SrfxCatchUp catch_up[SRFX_CATCH_UPS];
    uint16_t drive_factors[32];
    uint16_t zoom_boxes[92];
    uint16_t zoom_targets[20];
    uint16_t flash_sprite_places[4];
    uint16_t course_palette[512];
    uint16_t champion_palette[256];
    uint16_t car_pictures[4];
    uint16_t transfer_lengths[14];              /* each block's transfer record's length */
    uint16_t start_time_sizes[5];
    uint16_t tally_glyphs[25], tally_x_ends[25];
    uint16_t big_digit_glyphs[10], small_digit_glyphs[31];
    uint16_t digit_grow_sizes[7], frame_x_offsets[7];
    uint16_t frame_tail_a_widths[6], frame_tail_a_steps[6], frame_tail_b_widths[6], frame_tail_b_steps[6];
    uint16_t frame_middle_widths[6], frame_middle_steps[6];
    uint16_t glyph_sprite_xs[10], glyph_sprite_glyphs[10];
    uint16_t glyph_grow_sizes[8], glyph_grow_scales[8], glyph_grow_x_offsets[8], glyph_grow_y_offsets[8];
    uint16_t map_marker_looks[8];
    SrfxHudShape countdown_shapes[10];
    SrfxMessage messages[SRFX_MESSAGES];
    uint16_t message_glyphs[SRFX_MESSAGE_GLYPHS];

    uint8_t catch_up_first[SRFX_CATCH_UP_LEVELS];
    uint8_t sine[320];                          /* the sine by angle, the cosine 64 on */
    uint8_t stunt_courses[4], battle_courses[4];
    uint8_t class_times[3], course_times[240], stunt_times[16];
    uint8_t banner_sizes[24], stunt_count_steps[16];
    uint8_t car_choices[4], totals_word_letters[5], class_name_tiles[12], laps_to_go_heights[22];
    uint8_t sound_race_start[5], sound_course_screen[5], sound_flag[5];
} SrfxRaceTables;

/* ---- data/tables/demos: the attract demos' scripts ---- */

#define SRFX_DEMOS_FILE "tables/demos"
#define SRFX_DEMOS_MAGIC "SRDM"
#define SRFX_DEMOS_VERSION 1

/* a command's code, as the script has it; any other ends the demo */
enum {
    SRFX_DEMO_END = 0,
    SRFX_DEMO_HANDLER = 1,      /* a: the player's linked handler */
    SRFX_DEMO_TEXT = 2,         /* a: the text's name among the credits (fx_credit_string), 0 none; b: its bank */
    SRFX_DEMO_AT_FRAME = 3,     /* a: the frame waited for */
    SRFX_DEMO_FADE_OUT = 5,
    SRFX_DEMO_WAIT_FADE = 6,
    SRFX_DEMO_BANDS = 7,
    SRFX_DEMO_WAIT_BANDS = 8,
    SRFX_DEMO_CAMERA_AT = 9,    /* a, b: the camera's x and z */
    SRFX_DEMO_CAMERA_RISE = 10, /* a: added to its height */
    SRFX_DEMO_HOLD = 11,
    SRFX_DEMO_FLAGS_SET = 12,   /* a: the flags added */
    SRFX_DEMO_FLAGS_KEEP = 13   /* a: the flags kept */
};

typedef struct { uint16_t a, b; uint8_t code, pad; } SrfxDemoCommand;
typedef struct { uint16_t first; uint8_t car, course; } SrfxDemo;   /* first command; CarScript; course */

enum { SRFX_DEMOS = 6, SRFX_DEMO_COMMANDS = 640 };

typedef struct {
    SrfxFileHeader header;          /* count: the commands */
    SrfxDemo demos[SRFX_DEMOS];     /* the three attract demos, then the ending's three */
    SrfxDemoCommand commands[SRFX_DEMO_COMMANDS];
} SrfxDemos;

#endif
