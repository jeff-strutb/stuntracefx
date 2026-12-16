/*
 * menu_tables.c: the menus' tables, each a file of the game's data
 * (data/tables.h) named here once, read as what they hold.
 */
#include <string.h>

#include "audio/sound.h"
#include "data/menu_tables.h"
#include "data/race_tables.h"
#include "data/tables.h"
#include "data/unpack.h"
#include "data/video_tables.h"

static DataTable
    SELECTION_ROWS = DATA_TABLE("menu/selection_rows"),         /* bytes, by choice */
    SELECTION_MODELS = DATA_TABLE("menu/selection_models"),     /* bytes, 4 a choice, by setting row */
    CAR_SETTINGS = DATA_TABLE("menu/car_settings"),             /* words, by choice: where its rows start among CAR_SETTING_ROWS */
    CAR_SETTING_ROWS = DATA_TABLE("menu/car_setting_rows"),     /* bytes, 3 a combination */
    SAVED_CHOICES = DATA_TABLE("menu/saved_choices"),           /* words, by saved value */
    SETTING_OBJECTS = DATA_TABLE("menu/setting_objects"),       /* words, by setting */
    SETTING_ANIMATIONS = DATA_TABLE("menu/setting_animations"), /* words, 4 a setting, by row */
    INITIAL_TILES = DATA_TABLE("menu/initial_tiles"),           /* words, by letter */
    CHOICE_REPEAT = DATA_TABLE("menu/choice_repeat"),           /* words, by choice */
    CHOICE_LEFT = DATA_TABLE("menu/choice_left"), CHOICE_RIGHT = DATA_TABLE("menu/choice_right"),
    PAIR_ANIMATIONS = DATA_TABLE("menu/pair_animations"),       /* two words a pair */
    BUTTON_SEQUENCE = DATA_TABLE("menu/button_sequence"),       /* words, by step */
    /* the results', the two-player race screen's and the records' tables */
    PLACE_CAR_ANIMATIONS = DATA_TABLE("results/place_car_animations"),   /* words, by car */
    LEADER_CAR_ANIMATIONS = DATA_TABLE("results/leader_car_animations"), /* words, by car */
    LEADER_PALETTES = DATA_TABLE("results/leader_palettes"),             /* words, by step */
    LETTER_TILES = DATA_TABLE("results/letter_tiles"),                   /* words, by letter */
    COURSE_SPRITE_LISTS = DATA_TABLE("menu/course_sprite_lists"),        /* words */
    GAUGE_NEEDLES = DATA_TABLE("menu/gauge_needles"),                    /* bytes, by car and band */
    COURSE_PICTURE_PLACES = DATA_TABLE("menu/course_picture_places"),    /* words, by course */
    RECORD_TAGS = DATA_TABLE("records/tags"),                            /* words, by entry */
    PANEL_ROWS_STUNT = DATA_TABLE("records/panel_rows_stunt"),           /* words, by row */
    PANEL_COLUMNS_STUNT = DATA_TABLE("records/panel_columns_stunt"),     /* bytes, by character */
    PANEL_ROWS = DATA_TABLE("records/panel_rows"), PANEL_COLUMNS = DATA_TABLE("records/panel_columns"),
    /* tiles and palettes */
    LOGO_SPRITES = DATA_TABLE("menu/logo_sprites"), TITLE_TEXT_TILES = DATA_TABLE("menu/title_text_tiles"),
    LOADER_TILES = DATA_TABLE("menu/loader_tiles"),
    PALETTE_TITLE = DATA_TABLE("menu/palette_title"), PALETTE_MENU = DATA_TABLE("menu/palette_menu"),
    PALETTE_CHAMPION = DATA_TABLE("menu/palette_champion"),
    CONTROL_BY_CHOICE = DATA_TABLE("menu/control_by_choice"),   /* words, by choice */
    CONTROL_BY_SETTING = DATA_TABLE("menu/control_by_setting"), /* words, by setting */
    CHOICE_SAVED = DATA_TABLE("menu/choice_saved"),             /* words, by choice */
    PAIR_MODELS = DATA_TABLE("menu/pair_models"),               /* words, by choice */
    PAIR_ROWS = DATA_TABLE("menu/pair_rows"),                   /* words, 4 a choice, by model */
    CURSOR_COLUMNS = DATA_TABLE("menu/cursor_columns"),         /* bytes, by stage */
    CHAMPION_FRAME_STEPS = DATA_TABLE("menu/champion_frame_steps"),       /* words, by step */
    CHAMPION_FRAME_CHOICES = DATA_TABLE("menu/champion_frame_choices"),   /* words, by choice */
    CHAMPION_CLASS_CELLS = DATA_TABLE("menu/champion_class_cells"),       /* 16 bytes a class: first tile and attributes, by entry */
    CHAMPION_ENTRY_PLACES = DATA_TABLE("menu/champion_entry_places"),     /* words: the four entries' cells, then their map places */
    CHAMPION_CHOICE_ATTRS = DATA_TABLE("menu/champion_choice_attributes"), /* words, by choice */
    /* the objects' tables */
    ACTOR_TEMPLATE = DATA_TABLE("menu/actor_template"),         /* 44 words */
    SPAWN_LISTS = DATA_TABLE("menu/spawn_lists"),               /* words: entries */
    SPAWN_ENTRIES = DATA_TABLE("menu/spawn_entries"),           /* a field offset and a value */
    ANIMATIONS = DATA_TABLE("menu/animations"),                 /* a duration and a group a step */
    FRAME_ART_SLOTS = DATA_TABLE("menu/frame_art_slots"),       /* words: video words, $4000 the sprite set's tile 0 */
    FRAME_ART_BASES = DATA_TABLE("menu/frame_art_bases"),       /* words */
    FRAME_OFFSETS = DATA_TABLE("menu/frame_offsets"),           /* words */
    CROSS_FADE_LEVELS = DATA_TABLE("menu/cross_fade_levels");   /* words, by step (even) */

/* the sprite lists' places among COURSE_SPRITE_LISTS */
static const uint16_t course_sprite_lists[] = {
    [MENU_COURSE_SPRITES_0] = 0x0000, [MENU_COURSE_SPRITES_0_SIZES] = 0x0154,
    [MENU_COURSE_SPRITES_64] = 0x00A8, [MENU_COURSE_SPRITES_64_SIZES] = 0x0162
};

/* the screens' packed pictures */
static DataTable pictures[MENU_PICS] = {
    [MENU_PIC_TITLE_SPRITES] = DATA_TABLE("menu/title_sprites"),
    [MENU_PIC_TITLE_BG2_PAGE2] = DATA_TABLE("menu/title_bg2_page2"),
    [MENU_PIC_TITLE_BG1_TILES] = DATA_TABLE("menu/title_bg1_tiles"),
    [MENU_PIC_TITLE_BG1_MAP] = DATA_TABLE("menu/title_bg1_map"),
    [MENU_PIC_TITLE_BG2_TILES] = DATA_TABLE("menu/title_bg2_tiles"),
    [MENU_PIC_TITLE_BG2_PAGE1] = DATA_TABLE("menu/title_bg2_page1"),
    [MENU_PIC_TITLE_CHECKS_MAP] = DATA_TABLE("menu/title_checks_map"),
    [MENU_PIC_GRANITE_MAP] = DATA_TABLE("menu/granite_map"),
    [MENU_PIC_MENU_BG2_TILES] = DATA_TABLE("menu/menu_bg2_tiles"),
    [MENU_PIC_MENU_BG2_MAP] = DATA_TABLE("menu/menu_bg2_map"),
    [MENU_PIC_MENU_SPRITES] = DATA_TABLE("menu/menu_sprites"),
    [MENU_PIC_GRANITE_FRAMES] = DATA_TABLE("menu/granite_frames"),
    [MENU_PIC_SPRITE_FRAMES] = DATA_TABLE("menu/sprite_frames"),
    [MENU_PIC_CHAMPION_FRAMES] = DATA_TABLE("menu/champion_frames"),
    [MENU_PIC_CHAMPION_SPRITES] = DATA_TABLE("menu/champion_sprites"),
    [MENU_PIC_CHAMPION_8BPP] = DATA_TABLE("menu/champion_8bpp"),
    [MENU_PIC_CHAMPION_BG2_TILES] = DATA_TABLE("menu/champion_bg2_tiles"),
    [MENU_PIC_CHAMPION_MAP] = DATA_TABLE("menu/champion_map"),
    [MENU_PIC_COURSE_PICTURES] = DATA_TABLE("menu/course_pictures"),
};
enum {
    SPRITE_FRAMES_ART = 0x3FD7,         /* the frame art's names for the two sets of frames: */
    GRANITE_FRAMES_ART = 0xA7D7,        /* where the original unpacked them in its RAM */
};
/* the sound driver's uploads, which take the cartridge's bank and address (audio/sound.c) */
enum {
    SOUND_TITLE_SET = 0x0F73B5,           /* packed */
    SOUND_CHAMPION_SET = 0x0EF884,        /* packed */
    SOUND_LOGO_SET = 0x0CC27C, SOUND_SAMPLES_A = 0x0D85F8, SOUND_SAMPLES_B = 0x0C9A98,
};

void menu_tables_load(void)
{
    static DataTable *const tables[] = {
        &SELECTION_ROWS, &SELECTION_MODELS, &CAR_SETTINGS, &CAR_SETTING_ROWS, &SAVED_CHOICES, &SETTING_OBJECTS,
        &SETTING_ANIMATIONS, &INITIAL_TILES, &CHOICE_REPEAT, &CHOICE_LEFT, &CHOICE_RIGHT, &PAIR_ANIMATIONS,
        &BUTTON_SEQUENCE, &PLACE_CAR_ANIMATIONS, &LEADER_CAR_ANIMATIONS, &LEADER_PALETTES, &LETTER_TILES,
        &COURSE_SPRITE_LISTS, &GAUGE_NEEDLES, &COURSE_PICTURE_PLACES, &RECORD_TAGS, &PANEL_ROWS_STUNT,
        &PANEL_COLUMNS_STUNT, &PANEL_ROWS, &PANEL_COLUMNS, &LOGO_SPRITES, &TITLE_TEXT_TILES, &LOADER_TILES,
        &PALETTE_TITLE, &PALETTE_MENU, &PALETTE_CHAMPION, &CONTROL_BY_CHOICE, &CONTROL_BY_SETTING, &CHOICE_SAVED,
        &PAIR_MODELS, &PAIR_ROWS, &CURSOR_COLUMNS, &CHAMPION_FRAME_STEPS, &CHAMPION_FRAME_CHOICES,
        &CHAMPION_CLASS_CELLS, &CHAMPION_ENTRY_PLACES, &CHAMPION_CHOICE_ATTRS, &ACTOR_TEMPLATE, &SPAWN_LISTS,
        &SPAWN_ENTRIES, &ANIMATIONS, &FRAME_ART_SLOTS, &FRAME_ART_BASES, &FRAME_OFFSETS, &CROSS_FADE_LEVELS,
    };
    DataTable *each[MENU_PICS];
    int i;

    DATA_TABLES_LOAD(tables);
    for (i = 0; i < MENU_PICS; i++)
        each[i] = &pictures[i];
    data_tables_load(each, MENU_PICS);
}

/* the objects' block (data/tables.h's menu/object_block), and the places its data names */
enum {
    BLOCK_LOADED = 0x2C00,              /* the block's first $2C00 bytes */
    BLOCK_ORIGIN = 0x0800,              /* the address the data's places in the block count from */
    GROUP_ORIGIN = 0x1356,              /* and the one groups count from */
    GROUPS_FREE = 0x2881,               /* the groups the objects copy go from here */
    GROUPS_END = 0x2C81,
    SPRITE_SET_SLOT = 0x4000
};

/* the handlers as the template and the spawn data name them: by the
   original's routines */
enum { RECORD_WORDS = 22, RECORD_HANDLER = 4 };     /* an object's words; its handler's */
static const struct { uint16_t word; MenuHandler handler; } handler_words[] = {
    {0xC47B, HANDLER_ROW_SET},
    {0xCE89, HANDLER_DONE},
    {0xDF7B, HANDLER_NO_STEP},
    {0xE0DF, HANDLER_NO_STEP_B},
    {0xCD6C, HANDLER_ANIMATE_THEN_EXIT},
    {0xCD7C, HANDLER_DROP_START},
    {0xCE19, HANDLER_DROP_BOUNCE},
    {0xCE8A, HANDLER_RISE_AWAY},
    {0xCF9C, HANDLER_COUNTDOWN},
    {0xCFAB, HANDLER_CROSS_FADE_IN},
    {0xCF27, HANDLER_DROP_AWAY},
    {0xD068, HANDLER_AWAY_CHECK},
    {0xD14A, HANDLER_CROSS_FADE_OUT},
    {0xD1F7, HANDLER_LOAD_FIRST},
    {0xD476, HANDLER_LOAD_LAST},
    {0xD4A5, HANDLER_SET_EXIT},
    {0xD4AE, HANDLER_SELECT_START},
    {0xD5EC, HANDLER_WAIT_THEN_ANIMATE},
    {0xD5F6, HANDLER_ANIMATE_ONLY},
    {0xD5FA, HANDLER_WAIT_THEN_SEQUENCE},
    {0xD606, HANDLER_BUTTON_SEQUENCE},
    {0xD71B, HANDLER_ERASE_CONFIRM},
    {0xD7C2, HANDLER_ERASE_CONFIRM2},
    {0xD872, HANDLER_ERASE_DONE},
    {0xD8A8, HANDLER_IDLE},
    {0xB814, HANDLER_SELECT_ARRIVE},
    {0xB952, HANDLER_MODE_SELECT},
    {0xBA4E, HANDLER_SETTINGS_FRAME},
    {0xBC9A, HANDLER_PREVIEW_IDLE},
    {0xBCD2, HANDLER_WAIT_PICTURE},
    {0xBCF1, HANDLER_PREVIEW_START},
    {0xBD55, HANDLER_PREVIEW_COUNTDOWN},
    {0xBE29, HANDLER_PREVIEW_BACK_OUT},
    {0xBE65, HANDLER_PREVIEW_BACK_WAIT},
    {0xBE84, HANDLER_PREVIEW_BACK_END},
    {0xBEEF, HANDLER_SETTINGS_SELECT},
    {0xBFB8, HANDLER_SETTINGS_SELECT2},
    {0xC225, HANDLER_INITIALS_FRAME},
    {0xC46D, HANDLER_ROW_START},
    {0xC5EF, HANDLER_SLIDE_TO_PREVIEW},
    {0xC872, HANDLER_SLIDE_IN},
    {0xC896, HANDLER_FADE_IN},
    {0xC8BF, HANDLER_SLIDE_IN_DONE},
    {0xC95F, HANDLER_FADE_UP},
    {0xC985, HANDLER_FOLLOW_SLIDE_FAR},
    {0xC993, HANDLER_FOLLOW_SLIDE_NEAR},
    {0xC9C4, HANDLER_FADE_OUT},
    {0xCAE6, HANDLER_CHOICE_00_START},
    {0xCAEE, HANDLER_CHOICE_00},
    {0xCAF8, HANDLER_CHOICE_12_COPY},
    {0xCB01, HANDLER_CHOICE_12_START},
    {0xCB06, HANDLER_CHOICE_12},
    {0xCB13, HANDLER_CHOICE_24_START},
    {0xCB1B, HANDLER_CHOICE_24},
    {0xCB28, HANDLER_CHOICE_48_START},
    {0xCB3D, HANDLER_CHOICE_38_START},
    {0xCB42, HANDLER_CHOICE_38},
    {0xCB74, HANDLER_CHOICE_48},
    {0xD8A9, HANDLER_RESULTS_WAIT_THEN_RISE},
    {0xD8B5, HANDLER_RESULTS_RISE},
    {0xD8FA, HANDLER_RESULTS_OPEN_TOP},
    {0xD91B, HANDLER_RESULTS_OPEN_BOTTOM},
    {0xD985, HANDLER_RESULTS_PLACE_WAIT},
    {0xD9AF, HANDLER_RESULTS_PLACE_CAR},
    {0xDA1F, HANDLER_RESULTS_LEADER_RESUME},
    {0xDA33, HANDLER_RESULTS_LEADER_BLINK},
    {0xDA8A, HANDLER_RESULTS_WAIT_BUTTON},
    {0xDAD1, HANDLER_RESULTS_LOWER},
    {0xDC6D, HANDLER_RESULTS_RISE_AGAIN},
    {0xDC9F, HANDLER_RESULTS_WAIT_END},
    {0xDCBF, HANDLER_RESULTS_TIME_DIGITS},
    {0xDD01, HANDLER_RESULTS_OVER_OR_HIDE},
    {0xDD1E, HANDLER_RESULTS_INITIALS},
    {0xDE0B, HANDLER_RESULTS_LAP_TIMES},
    {0xDFDB, HANDLER_RESULTS_PLACE_0},
    {0xE018, HANDLER_RESULTS_PLACE_0_ANIM},
    {0xE01C, HANDLER_RESULTS_PLACE_1},
    {0xE059, HANDLER_RESULTS_PLACE_1_ANIM},
    {0xE05D, HANDLER_RESULTS_PLACE_2},
    {0xE09A, HANDLER_RESULTS_PLACE_2_ANIM},
    {0xE09E, HANDLER_RESULTS_PLACE_3},
    {0xE0DB, HANDLER_RESULTS_PLACE_3_ANIM},
    {0xDF7C, HANDLER_SELECTION_FRAMES_CYCLE},
};

static uint16_t handler_of(uint16_t word)
{
    unsigned i;

    for (i = 0; i < sizeof handler_words / sizeof handler_words[0]; i++)
        if (handler_words[i].word == word)
            return (uint16_t)handler_words[i].handler;
    return HANDLER_UNKNOWN;
}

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
uint16_t menu_button_sequence(int step) { return data_word(&BUTTON_SEQUENCE, (uint32_t)(uint16_t)(step << 1)); }

void menu_pair_animations(int pair, uint16_t *first, uint16_t *second)
{
    *first = data_word(&PAIR_ANIMATIONS, (uint32_t)(pair << 2));
    *second = data_word(&PAIR_ANIMATIONS, (uint32_t)(pair << 2) + 2);
}

uint16_t menu_choice_repeat_model(int choice) { return data_word(&CHOICE_REPEAT, (uint32_t)choice * 2); }
uint16_t menu_choice_step(int right, int choice) { return data_word(right ? &CHOICE_RIGHT : &CHOICE_LEFT, (uint32_t)choice * 2); }
uint16_t menu_saved_choice(int saved) { return data_word(&SAVED_CHOICES, (uint32_t)(saved & 3) * 2); }
uint16_t menu_initial_tile(int letter) { return data_word(&INITIAL_TILES, (uint32_t)letter * 2); }

uint8_t menu_car_setting_row(int choice, int combination, int k)
{
    uint16_t first = data_word(&CAR_SETTINGS, (uint32_t)choice * 2);

    return data_byte(&CAR_SETTING_ROWS, (uint16_t)(first + combination * 3 + k));
}

uint8_t menu_selection_row(int choice) { return data_byte(&SELECTION_ROWS, (uint32_t)choice); }
uint8_t menu_selection_model(int choice, int row) { return data_byte(&SELECTION_MODELS, (uint32_t)(choice * 4 + row)); }
uint16_t menu_setting_animation(int setting, int row) { return data_word(&SETTING_ANIMATIONS, (uint32_t)(setting * 8 + row * 2)); }
uint16_t menu_setting_object(int i) { return data_word(&SETTING_OBJECTS, (uint32_t)i * 2); }

uint16_t menu_place_car_animation(int leader, int car)
{
    return data_word(leader ? &LEADER_CAR_ANIMATIONS : &PLACE_CAR_ANIMATIONS, (uint32_t)(car & 3) * 2);
}

uint16_t menu_leader_palette(int step) { return data_word(&LEADER_PALETTES, (uint32_t)step * 2); }
uint16_t menu_letter_tile(int letter) { return data_word(&LETTER_TILES, (uint32_t)letter * 2); }

uint16_t menu_course_sprite_word(MenuSpriteList list, int k)
{
    return data_word(&COURSE_SPRITE_LISTS, course_sprite_lists[list] + (uint32_t)k * 2);
}

uint8_t menu_gauge_needle(uint16_t car_script, int band)
{
    /* the cars' course scripts, as the car record names them, and each one's needles */
    static const uint16_t scripts[5] = {0x81B9, 0x853D, 0x8411, 0x82E5, 0x8669};
    static const uint16_t needles[5] = {0x0000, 0x0098, 0x0130, 0x01C8, 0x0260};
    uint16_t at = (uint16_t)band;
    int i;

    for (i = 0; i < 5; i++)
        if (car_script == scripts[i]) {
            at = (uint16_t)(band + needles[i]);
            break;
        }
    return data_byte(&GAUGE_NEEDLES, at);
}

uint16_t menu_course_picture_place(int course) { return data_word(&COURSE_PICTURE_PLACES, (uint32_t)course * 2); }

uint16_t records_first_tag(int entry) { return data_word(&RECORD_TAGS, (uint32_t)entry * 2); }
uint16_t records_sprite_group_count(int group) { return sprite_group_count(group); }

uint16_t records_panel_row_start(int stunt, int row)
{
    return data_word(stunt ? &PANEL_ROWS_STUNT : &PANEL_ROWS, (uint32_t)row * 2);
}

uint8_t records_panel_column(int stunt, int character)
{
    return data_byte(stunt ? &PANEL_COLUMNS_STUNT : &PANEL_COLUMNS, (uint32_t)character);
}

/* the sound driver's uploads take a bank and address */
static uint32_t bank_address(uint32_t image) { return (image >> 15) << 16 | 0x8000 | (image & 0x7FFF); }

uint32_t menu_picture_unpack(MenuPicture p, uint8_t *to, uint32_t room)
{
    return unpack_table(&pictures[p], to, room);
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

const uint8_t *menu_tiles(MenuTiles t)
{
    static DataTable *const tiles[] = { [MENU_TILES_LOGO_SPRITES] = &LOGO_SPRITES, [MENU_TILES_TITLE_TEXT] = &TITLE_TEXT_TILES,
                                        [MENU_TILES_LOADER] = &LOADER_TILES };

    return tiles[t]->bytes;
}

uint16_t menu_palette_colour(MenuPalette p, int i)
{
    static DataTable *const palettes[] = { [MENU_PALETTE_TITLE] = &PALETTE_TITLE, [MENU_PALETTE_MENU] = &PALETTE_MENU,
                                           [MENU_PALETTE_CHAMPION] = &PALETTE_CHAMPION };

    return data_word(palettes[p], (uint32_t)i * 2);
}

static void sound_cart(uint32_t image)
{
    uint32_t r = bank_address(image);

    sound_upload_cart((uint8_t)(r >> 16), (uint16_t)r);
}

static void sound_packed(uint32_t image)
{
    uint32_t r = bank_address(image);

    sound_upload_packed((uint16_t)r, (uint8_t)(r >> 16));
}

void menu_sounds_upload(MenuSounds s)
{
    switch (s) {
    case MENU_SOUNDS_LOGO:
        sound_cart(SOUND_LOGO_SET);
        break;
    case MENU_SOUNDS_TITLE:
    case MENU_SOUNDS_CHAMPION:
        sound_packed(s == MENU_SOUNDS_TITLE ? SOUND_TITLE_SET : SOUND_CHAMPION_SET);
        sound_cart(SOUND_SAMPLES_A);
        sound_cart(SOUND_SAMPLES_B);
        break;
    }
}

uint16_t selection_control_by_choice(int choice) { return data_word(&CONTROL_BY_CHOICE, (uint32_t)choice * 2); }
uint16_t selection_control_by_setting(int setting) { return data_word(&CONTROL_BY_SETTING, (uint32_t)setting * 2); }
uint16_t selection_choice_saved(int choice) { return data_word(&CHOICE_SAVED, (uint32_t)(choice & 3) * 2); }
uint16_t selection_pair_model(int choice) { return data_word(&PAIR_MODELS, (uint32_t)choice * 2); }
uint16_t selection_pair_row(int choice, int model) { return data_word(&PAIR_ROWS, (uint32_t)((choice << 2) + model) * 2); }
uint8_t menu_cursor_column(int stage) { return data_byte(&CURSOR_COLUMNS, (uint32_t)stage); }

uint16_t menu_champion_frame(int step, int choice)
{
    return (uint16_t)(data_word(&CHAMPION_FRAME_STEPS, (uint32_t)step * 2) + data_word(&CHAMPION_FRAME_CHOICES, (uint32_t)(choice & 3) * 2));
}

void menu_champion_panel_cells(int class_, int entry, uint16_t *first_tile, uint16_t *attributes)
{
    uint32_t at = (uint32_t)(class_ * 16 + entry * 4);

    *first_tile = data_word(&CHAMPION_CLASS_CELLS, at);
    *attributes = data_word(&CHAMPION_CLASS_CELLS, at + 2);
}

void menu_champion_entry_places(int entry, uint16_t *cells, uint16_t *map_at)
{
    *cells = data_word(&CHAMPION_ENTRY_PLACES, (uint32_t)entry * 2);
    *map_at = data_word(&CHAMPION_ENTRY_PLACES, 8 + (uint32_t)entry * 2);
}

uint16_t menu_champion_choice_attributes(int choice) { return data_word(&CHAMPION_CHOICE_ATTRS, (uint32_t)(choice & 3) * 2); }

void menu_block_load(uint8_t *block)
{
    memcpy(block, data_bytes(&data_object_block, 0, BLOCK_LOADED), BLOCK_LOADED);
}

uint32_t menu_group_place(uint16_t group) { return (uint32_t)(GROUP_ORIGIN - BLOCK_ORIGIN) + group; }
uint16_t menu_groups_free_from(void) { return GROUPS_FREE; }
uint16_t menu_groups_end(void) { return GROUPS_END; }

uint16_t menu_actor_template(int i)
{
    uint16_t w = data_word(&ACTOR_TEMPLATE, (uint32_t)i * 2);

    return i % RECORD_WORDS == RECORD_HANDLER ? handler_of(w) : w;
}

uint16_t menu_spawn_list_entry(uint16_t list) { return data_word(&SPAWN_LISTS, list); }
uint16_t menu_spawn_field(uint16_t entry) { return data_word(&SPAWN_ENTRIES, entry); }
uint16_t menu_spawn_value(uint16_t entry)
{
    uint16_t w = data_word(&SPAWN_ENTRIES, (uint32_t)entry + 2);

    return menu_spawn_field(entry) == RECORD_HANDLER * 2 ? handler_of(w) : w;
}

uint16_t menu_animation_steps(uint16_t at) { return data_word(&ANIMATIONS, at); }
uint16_t menu_animation_group(uint16_t at) { return data_word(&ANIMATIONS, (uint32_t)at + 2); }
uint16_t menu_frame_art_tile(int i) { return (uint16_t)((data_word(&FRAME_ART_SLOTS, (uint32_t)i) - SPRITE_SET_SLOT) / 16); }
uint16_t menu_frame_art_base(int i) { return data_word(&FRAME_ART_BASES, (uint32_t)i); }
uint16_t menu_frame_offset(int f) { return data_word(&FRAME_OFFSETS, (uint32_t)f); }
uint16_t menu_cross_fade_level(int n) { return data_word(&CROSS_FADE_LEVELS, (uint32_t)(n & 0xFFFE)); }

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
