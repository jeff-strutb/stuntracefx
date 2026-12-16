/*
 * menu.h: data/tables/menu, the menus' tables, as the builder writes them
 * (builder/src/core/convert/convert_tables.c) and the game reads them
 * (data/menu_tables.c).
 */
#ifndef SRFX_FORMAT_MENU_H
#define SRFX_FORMAT_MENU_H

#include <stdint.h>

#include "file.h"

#define SRFX_MENU_FILE "tables/menu"
#define SRFX_MENU_MAGIC "SRMN"
#define SRFX_MENU_VERSION 1

/* The menu objects' handlers. The spawn data and the objects' template name
   them by the original's routines; data/ resolves those to these. */
typedef enum {
    HANDLER_UNKNOWN,                    /* a word the data gives that names no handler here */
    HANDLER_ROW_SET,                    /* a settings row once set up: nothing */
    HANDLER_DONE,                       /* an object done moving, which others wait for: nothing */
    HANDLER_NO_STEP,                    /* an object with no step of its own */
    HANDLER_NO_STEP_B,                  /* the same, a second copy */
    HANDLER_ANIMATE_THEN_EXIT,
    HANDLER_DROP_START,
    HANDLER_DROP_BOUNCE,
    HANDLER_RISE_AWAY,
    HANDLER_COUNTDOWN,
    HANDLER_CROSS_FADE_IN,
    HANDLER_DROP_AWAY,
    HANDLER_AWAY_CHECK,
    HANDLER_CROSS_FADE_OUT,
    HANDLER_LOAD_FIRST,
    HANDLER_LOAD_LAST,
    HANDLER_SET_EXIT,
    HANDLER_SELECT_START,
    HANDLER_WAIT_THEN_ANIMATE,
    HANDLER_ANIMATE_ONLY,
    HANDLER_WAIT_THEN_SEQUENCE,
    HANDLER_BUTTON_SEQUENCE,
    HANDLER_ERASE_CONFIRM,
    HANDLER_ERASE_CONFIRM2,
    HANDLER_ERASE_DONE,
    HANDLER_IDLE,

    HANDLER_SELECT_ARRIVE,
    HANDLER_MODE_SELECT,
    HANDLER_SETTINGS_FRAME,
    HANDLER_PREVIEW_IDLE,
    HANDLER_WAIT_PICTURE,
    HANDLER_PREVIEW_START,
    HANDLER_PREVIEW_COUNTDOWN,
    HANDLER_PREVIEW_BACK_OUT,
    HANDLER_PREVIEW_BACK_WAIT,
    HANDLER_PREVIEW_BACK_END,
    HANDLER_SETTINGS_SELECT,
    HANDLER_SETTINGS_SELECT2,
    HANDLER_INITIALS_FRAME,
    HANDLER_ROW_START,
    HANDLER_SLIDE_TO_PREVIEW,
    HANDLER_SLIDE_IN,
    HANDLER_FADE_IN,
    HANDLER_SLIDE_IN_DONE,
    HANDLER_FADE_UP,
    HANDLER_FOLLOW_SLIDE_FAR,           /* with the sliding sprites, at $1CF less the slide */
    HANDLER_FOLLOW_SLIDE_NEAR,          /* at $194 less the slide */
    HANDLER_FADE_OUT,
    HANDLER_CHOICE_00_START,
    HANDLER_CHOICE_00,
    HANDLER_CHOICE_12_COPY,
    HANDLER_CHOICE_12_START,
    HANDLER_CHOICE_12,
    HANDLER_CHOICE_24_START,
    HANDLER_CHOICE_24,
    HANDLER_CHOICE_48_START,
    HANDLER_CHOICE_38_START,
    HANDLER_CHOICE_38,
    HANDLER_CHOICE_48,

    HANDLER_RESULTS_WAIT_THEN_RISE,
    HANDLER_RESULTS_RISE,
    HANDLER_RESULTS_OPEN_TOP,
    HANDLER_RESULTS_OPEN_BOTTOM,
    HANDLER_RESULTS_PLACE_WAIT,
    HANDLER_RESULTS_PLACE_CAR,
    HANDLER_RESULTS_LEADER_RESUME,
    HANDLER_RESULTS_LEADER_BLINK,
    HANDLER_RESULTS_WAIT_BUTTON,
    HANDLER_RESULTS_LOWER,
    HANDLER_RESULTS_RISE_AGAIN,
    HANDLER_RESULTS_WAIT_END,
    HANDLER_RESULTS_TIME_DIGITS,
    HANDLER_RESULTS_OVER_OR_HIDE,
    HANDLER_RESULTS_INITIALS,
    HANDLER_RESULTS_LAP_TIMES,
    HANDLER_RESULTS_PLACE_0,
    HANDLER_RESULTS_PLACE_0_ANIM,
    HANDLER_RESULTS_PLACE_1,
    HANDLER_RESULTS_PLACE_1_ANIM,
    HANDLER_RESULTS_PLACE_2,
    HANDLER_RESULTS_PLACE_2_ANIM,
    HANDLER_RESULTS_PLACE_3,
    HANDLER_RESULTS_PLACE_3_ANIM,
    HANDLER_SELECTION_FRAMES_CYCLE,
} MenuHandler;

enum { SRFX_MENU_BLOCK_LOADED = 0x2C00, SRFX_ACTOR_WORDS = 44 };

typedef struct {
    SrfxFileHeader header;

    uint16_t car_settings[4];           /* by choice: where its rows start among car_setting_rows */
    uint16_t saved_choices[4], setting_objects[3], setting_animations[12], initial_tiles[39];
    uint16_t choice_repeat[4], choice_left[4], choice_right[4], pair_animations[8], button_sequence[8];
    uint16_t place_car_animations[4], leader_car_animations[4], leader_palettes[2], letter_tiles[28];
    uint16_t course_picture_places[28], record_tags[12], panel_rows_stunt[4], panel_rows[4];
    uint16_t palettes[3][256];          /* by MenuPalette */
    uint16_t control_by_choice[4], control_by_setting[3];   /* CarScript */
    uint16_t choice_saved[4], pair_models[4], pair_rows[16];
    uint16_t champion_frame_steps[4], champion_frame_choices[4], champion_class_cells[24];
    uint16_t champion_entry_places[8], champion_choice_attributes[4];
    uint16_t actor_template[SRFX_ACTOR_WORDS];      /* handlers as MenuHandler */
    uint16_t spawn_lists[48];           /* entries: each a place in spawn_entries (bytes) */
    uint16_t spawn_entries[612];        /* a field offset and a value, handlers as MenuHandler */
    uint16_t animations[314];           /* a duration and a group a step */
    uint16_t frame_art_tiles[44], frame_art_bases[44], frame_offsets[32];
    uint16_t cross_fade_levels[32];

    uint8_t selection_rows[4], selection_models[16], car_setting_rows[324];
    uint8_t gauge_needles[760];
    uint8_t panel_columns_stunt[7], panel_columns[9], cursor_columns[4];
    uint8_t object_block[SRFX_MENU_BLOCK_LOADED];   /* the objects' sprite groups and per-line tables, as they start */
} SrfxMenuTables;

#endif
