/*
 * menu_tables.c: the menus' tables (data/formats/menu.h), read as what they
 * hold.
 */
#include <string.h>

#include "audio/sound.h"
#include "data/menu_tables.h"
#include "data/object_tables.h"
#include "data/race_tables.h"
#include "data/tables.h"

static const SrfxMenuTables *menu;

void menu_tables_load(void)
{
    menu = data_file(SRFX_MENU_FILE, SRFX_MENU_MAGIC, SRFX_MENU_VERSION, sizeof *menu);
}

enum {
    SPRITE_FRAMES_ART = 0x3FD7,         /* the frame art's names for the two sets of frames: */
    GRANITE_FRAMES_ART = 0xA7D7,        /* where the original unpacked them in its RAM */
};

/* the objects' block and the places its data names */
enum {
    BLOCK_ORIGIN = 0x0800,              /* the address the data's places in the block count from */
    GROUP_ORIGIN = 0x1356,              /* and the one groups count from */
    GROUPS_FREE = 0x2881,               /* the groups the objects copy go from here */
    GROUPS_END = 0x2C81
};

/* the per-line tables' places in the block, by the data's own addresses */
static const uint16_t table_places[MENU_TABLES] = {
    [MENU_TABLE_BLINK_COLOURS] = 0x0DA8,
    [MENU_TABLE_CHAMPION_SCROLL_X] = 0x12D5, [MENU_TABLE_CHAMPION_SCROLL_Y] = 0x12E2,
    [MENU_TABLE_CHAMPION_MAIN] = 0x12F2, [MENU_TABLE_CHAMPION_WINDOW] = 0x12FD, [MENU_TABLE_CHAMPION_WINDOW_B] = 0x1308,
    [MENU_TABLE_TITLE_MAIN_A] = 0x1315, [MENU_TABLE_TITLE_MAIN_B] = 0x131A, [MENU_TABLE_TITLE_MAIN_C] = 0x131F,
    [MENU_TABLE_TITLE_WINDOW] = 0x1324,
    [MENU_TABLE_PREVIEW_SCROLL_X] = 0x133A, [MENU_TABLE_PREVIEW_COLOUR] = 0x1341,
    [MENU_TABLE_PREVIEW_MASK] = 0x1348, [MENU_TABLE_PREVIEW_WINDOW] = 0x1353
};

/* the words the runs name, by the data's own addresses for them */
static const struct { uint16_t name; MenuWord word; } line_words[] = {
    {0x18BB, MENU_WORD_SLIDE_TOP}, {0x18BD, MENU_WORD_SLIDE_LOW},
    {0x1919, MENU_WORD_PANEL_CLASS}, {0x191B, MENU_WORD_PANEL_TOP}, {0x191D, MENU_WORD_PANEL_LOW}, {0x191F, MENU_WORD_PANEL_STILL}
};

int8_t menu_sine(uint8_t angle) { return (int8_t)trig_sine(angle); }
uint16_t menu_button_sequence(int step) { return DATA_AT(menu->button_sequence, step); }

void menu_pair_animations(int pair, uint16_t *first, uint16_t *second)
{
    *first = DATA_AT(menu->pair_animations, pair * 2);
    *second = DATA_AT(menu->pair_animations, pair * 2 + 1);
}

uint16_t menu_choice_repeat_model(int choice) { return DATA_AT(menu->choice_repeat, choice); }
uint16_t menu_choice_step(int right, int choice)
{
    return right ? DATA_AT(menu->choice_right, choice) : DATA_AT(menu->choice_left, choice);
}
uint16_t menu_saved_choice(int saved) { return menu->saved_choices[saved & 3]; }
uint16_t menu_initial_tile(int letter) { return DATA_AT(menu->initial_tiles, letter); }

uint8_t menu_car_setting_row(int choice, int combination, int k)
{
    return DATA_AT(menu->car_setting_rows, (uint16_t)(DATA_AT(menu->car_settings, choice) + combination * 3 + k));
}

uint8_t menu_selection_row(int choice) { return DATA_AT(menu->selection_rows, choice); }
uint8_t menu_selection_model(int choice, int row) { return DATA_AT(menu->selection_models, choice * 4 + row); }
uint16_t menu_setting_animation(int setting, int row) { return DATA_AT(menu->setting_animations, setting * 4 + row); }
uint16_t menu_setting_object(int i) { return DATA_AT(menu->setting_objects, i); }

uint16_t menu_place_car_animation(int leader, int car)
{
    return leader ? menu->leader_car_animations[car & 3] : menu->place_car_animations[car & 3];
}

uint16_t menu_leader_palette(int step) { return DATA_AT(menu->leader_palettes, step); }
uint16_t menu_letter_tile(int letter) { return DATA_AT(menu->letter_tiles, letter); }

uint8_t menu_gauge_needle(uint16_t car_script, int band)
{
    /* each car's needles; the rivals have the first's */
    static const uint16_t needles[CAR_SCRIPTS] = {
        [CAR_F_TYPE] = 0x0000, [CAR_COUPE] = 0x0098, [CAR_4WD] = 0x0130, [CAR_2WD] = 0x01C8,
        [CAR_BONUS_TRUCK] = 0x0260,
    };

    return DATA_AT(menu->gauge_needles, (uint16_t)(band + (car_script < CAR_SCRIPTS ? needles[car_script] : 0)));
}

uint16_t menu_course_picture_place(int course) { return DATA_AT(menu->course_picture_places, course); }

uint16_t records_first_tag(int entry) { return DATA_AT(menu->record_tags, entry); }

uint16_t records_panel_row_start(int stunt, int row)
{
    return stunt ? DATA_AT(menu->panel_rows_stunt, row) : DATA_AT(menu->panel_rows, row);
}

uint8_t records_panel_column(int stunt, int character)
{
    return stunt ? DATA_AT(menu->panel_columns_stunt, character) : DATA_AT(menu->panel_columns, character);
}

MenuFrames menu_frames_place(uint16_t art, uint32_t *at)
{
    if (art >= GRANITE_FRAMES_ART) {
        *at = (uint32_t)(art - GRANITE_FRAMES_ART);
        return MENU_FRAMES_GRANITE;
    }
    *at = (uint32_t)(art - SPRITE_FRAMES_ART);
    return MENU_FRAMES_SPRITES;
}

uint16_t menu_palette_colour(MenuPalette p, int i) { return menu->palettes[p][i & 0xFF]; }

void menu_sounds_upload(MenuSounds s)
{
    switch (s) {
    case MENU_SOUNDS_LOGO:
        sound_load_logo();
        break;
    case MENU_SOUNDS_TITLE:
        sound_load_title();
        break;
    case MENU_SOUNDS_CHAMPION:
        sound_load_champion();
        break;
    }
}

uint16_t selection_control_by_choice(int choice) { return DATA_AT(menu->control_by_choice, choice); }
uint16_t selection_control_by_setting(int setting) { return DATA_AT(menu->control_by_setting, setting); }
uint16_t selection_choice_saved(int choice) { return menu->choice_saved[choice & 3]; }
uint16_t selection_pair_model(int choice) { return DATA_AT(menu->pair_models, choice); }
uint16_t selection_pair_row(int choice, int model) { return DATA_AT(menu->pair_rows, (choice << 2) + model); }
uint8_t menu_cursor_column(int stage) { return DATA_AT(menu->cursor_columns, stage); }

uint16_t menu_champion_frame(int step, int choice)
{
    return (uint16_t)(DATA_AT(menu->champion_frame_steps, step) + menu->champion_frame_choices[choice & 3]);
}

void menu_champion_panel_cells(int class_, int entry, uint16_t *first_tile, uint16_t *attributes)
{
    int at = class_ * 8 + entry * 2;

    *first_tile = DATA_AT(menu->champion_class_cells, at);
    *attributes = DATA_AT(menu->champion_class_cells, at + 1);
}

void menu_champion_entry_places(int entry, uint16_t *cells, uint16_t *map_at)
{
    *cells = DATA_AT(menu->champion_entry_places, entry);
    *map_at = DATA_AT(menu->champion_entry_places, 4 + entry);
}

uint16_t menu_champion_choice_attributes(int choice) { return menu->champion_choice_attributes[choice & 3]; }

void menu_block_load(uint8_t *block) { memcpy(block, menu->object_block, sizeof menu->object_block); }

uint32_t menu_group_place(uint16_t group) { return (uint32_t)(GROUP_ORIGIN - BLOCK_ORIGIN) + group; }
uint16_t menu_groups_free_from(void) { return GROUPS_FREE; }
uint16_t menu_groups_end(void) { return GROUPS_END; }

/* The data names a place in the spawn lists, the spawn entries, the animations
   and the frame tables by its byte offset, as the objects keep it: each is
   half that among the words. */
uint16_t menu_actor_template(int i) { return DATA_AT(menu->actor_template, i); }
uint16_t menu_spawn_list_entry(uint16_t list) { return DATA_AT(menu->spawn_lists, list / 2); }
uint16_t menu_spawn_field(uint16_t entry) { return DATA_AT(menu->spawn_entries, entry / 2); }
uint16_t menu_spawn_value(uint16_t entry) { return DATA_AT(menu->spawn_entries, entry / 2 + 1); }
uint16_t menu_animation_steps(uint16_t at) { return DATA_AT(menu->animations, at / 2); }
uint16_t menu_animation_group(uint16_t at) { return DATA_AT(menu->animations, at / 2 + 1); }
uint16_t menu_frame_art_tile(int i) { return DATA_AT(menu->frame_art_tiles, i / 2); }
uint16_t menu_frame_art_base(int i) { return DATA_AT(menu->frame_art_bases, i / 2); }
uint16_t menu_frame_offset(int f) { return DATA_AT(menu->frame_offsets, f / 2); }
uint16_t menu_cross_fade_level(int n) { return DATA_AT(menu->cross_fade_levels, (n & 0xFFFE) / 2); }

uint32_t menu_table_place(MenuTable t) { return (uint32_t)(table_places[t] - BLOCK_ORIGIN); }

/* the championship's horizontal scroll to the course menu's window: all of
   the screens' tables, the window's three bytes the last */
_Static_assert(MENU_LINE_TABLES_BYTES == 0x1353 + 3 - 0x12D5, "the per-line tables' bytes");
uint32_t menu_line_tables_place(void) { return (uint32_t)(table_places[MENU_TABLE_CHAMPION_SCROLL_X] - BLOCK_ORIGIN); }

MenuWord menu_line_word(uint16_t name)
{
    unsigned i;

    for (i = 0; i < sizeof line_words / sizeof line_words[0]; i++)
        if (line_words[i].name == name)
            return line_words[i].word;
    return MENU_WORD_NONE;
}
