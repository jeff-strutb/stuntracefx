/*
 * object_tables.c: the objects' tables, each a file of the game's data
 * (data/tables.h) named here once, and their reads. Every read is the
 * original's: the address sum kept to 16 bits, a word little-endian.
 */
#include <stdio.h>

#include "data/cart.h"
#include "data/object_tables.h"
#include "data/tables.h"

enum {
    MODEL_DEPTH_BIAS = 0x05,            /* a model record's depth bias, a word */
    MODEL_TOUCH = 0x0A,                 /* its touch box x, y, z */
    MODEL_RADIUS = 0x10                 /* its radius */
};

static DataTable
    OBJECT_DATA = DATA_TABLE("objects/data"), OBJECT_LISTS = DATA_TABLE("objects/lists"),
    FACING_FRAMES_32 = DATA_TABLE("objects/facing_frames_32"), FACING_FRAMES_64 = DATA_TABLE("objects/facing_frames_64"),
    JUMP_RISE = DATA_TABLE("objects/jump_rise"),
    EYE_BLINKS[] = {DATA_TABLE("objects/eye_blink_0"), DATA_TABLE("objects/eye_blink_1"),
                    DATA_TABLE("objects/eye_blink_2"), DATA_TABLE("objects/eye_blink_3")},   /* by EyeBlink */
    PATHS = DATA_TABLE("objects/paths"),
    MODELS = DATA_TABLE("objects/models");      /* bank $00's data from $8000: the model records, 28 bytes each */

/* The course scripts' three banks, each a file: a script, and a course's
   track table, is named by the data as its bank and its address there.
   That and a model's word are addresses in a bank's half from $8000, which
   the bank's lower half repeats, as the original's reads had it. */
static struct { uint8_t bank; DataTable scripts; } k_script_banks[] = {
    {0x05, DATA_TABLE("course/scripts_05")},    /* courses 0-7, 20-22 and 27's, and the course menu's */
    {0x0D, DATA_TABLE("course/scripts_0D")},    /* courses 8-13 and 15's */
    {0x15, DATA_TABLE("course/scripts_15")},    /* courses 14, 16-19 and 23-26's */
};
/* where a bank's file starts in it, the first entry of its scripts: where a restart goes */
enum { SCRIPT_BANK_START = 0x8000 };

void object_tables_load(void)
{
    static DataTable *const tables[] = {
        &OBJECT_DATA, &OBJECT_LISTS, &FACING_FRAMES_32, &FACING_FRAMES_64, &JUMP_RISE, &EYE_BLINKS[0], &EYE_BLINKS[1],
        &EYE_BLINKS[2], &EYE_BLINKS[3], &PATHS, &MODELS,
        &k_script_banks[0].scripts, &k_script_banks[1].scripts, &k_script_banks[2].scripts,
    };

    DATA_TABLES_LOAD(tables);
}

static unsigned in_bank(uint16_t address, unsigned offset) { return (uint16_t)(address + offset) & 0x7FFFu; }

/* the byte a script reference names, with `offset` added as the original's 16-bit sum */
static uint8_t script_byte(CartRef r, unsigned offset)
{
    static int reported;
    unsigned i;

    for (i = 0; i < sizeof k_script_banks / sizeof k_script_banks[0]; i++)
        if (k_script_banks[i].bank == r.bank)
            return data_byte(&k_script_banks[i].scripts, in_bank(r.addr, offset));
    if (!reported) {
        reported = 1;
        fprintf(stderr, "Stunt Race FX: a script named in bank $%02X, not one of the scripts' banks\n", r.bank);
    }
    return 0;
}

static uint16_t script_word(CartRef r, unsigned offset)
{
    return (uint16_t)(script_byte(r, offset) | script_byte(r, offset + 1) << 8);
}

CartRef course_script_next(CartRef entry, unsigned bytes)
{
    entry.addr = (uint16_t)(entry.addr + bytes);
    return entry;
}

CartRef course_script_restart(CartRef entry)
{
    entry.addr = SCRIPT_BANK_START;
    return entry;
}

uint8_t course_script_byte(CartRef entry, unsigned field) { return script_byte(entry, field); }
uint16_t course_script_word(CartRef entry, unsigned field) { return script_word(entry, field); }

static uint16_t model_field(uint16_t record, unsigned field)
{
    return (uint16_t)(data_byte(&MODELS, in_bank(record, field)) | data_byte(&MODELS, in_bank(record, field + 1)) << 8);
}

uint16_t model_record_touch(uint16_t record, int axis) { return model_field(record, (unsigned)(MODEL_TOUCH + 2 * axis)); }
uint16_t model_record_radius(uint16_t record) { return model_field(record, MODEL_RADIUS); }
uint16_t model_record_depth_bias(uint16_t record) { return model_field(record, MODEL_DEPTH_BIAS); }

/* the Super FX's: a model's point script anywhere its collision record names, from the cartridge image */
uint8_t model_points_byte(CartRef script, uint16_t at) { return cart8(script.bank, (uint16_t)(script.addr + at)); }
uint16_t model_points_word(CartRef script, uint16_t at) { return cart16(script.bank, (uint16_t)(script.addr + at)); }

uint16_t object_entry_word(uint16_t entry, unsigned field) { return data_word(&OBJECT_DATA, (uint16_t)(entry + field)); }
uint8_t object_list_byte(uint16_t at) { return data_byte(&OBJECT_LISTS, at); }
uint16_t object_list_word(uint16_t at) { return data_word(&OBJECT_LISTS, at); }

uint8_t facing_frame_32(uint8_t step) { return data_byte(&FACING_FRAMES_32, step); }
uint8_t facing_frame_64(uint8_t step) { return data_byte(&FACING_FRAMES_64, step); }
uint8_t jump_rise(uint16_t timer) { return data_byte(&JUMP_RISE, timer); }
uint16_t eye_blink_look(EyeBlink blink, uint8_t step) { return data_word(&EYE_BLINKS[blink], (uint8_t)(step << 1)); }

uint8_t path_byte(uint16_t at) { return data_byte(&PATHS, at); }
uint16_t path_word(uint16_t at) { return data_word(&PATHS, at); }

uint16_t track_table_last(CartRef table) { return script_word(table, 0); }

void track_table_place(CartRef table, uint16_t entry, uint16_t out[3])
{
    unsigned at = (uint16_t)((uint16_t)(entry - 1) << 3) + 2u;

    for (int i = 0; i < 3; i++)
        out[i] = script_word(table, at + 2u * (unsigned)i);
}

/* the trigger areas' tables in the block of code and data the original runs from work RAM */
enum {
    TRIGGER_AREAS_BY_HEIGHT = 0xC61D,   /* a word for each step of the view's height: its area */
    TRIGGER_AREA_SPLIT = 0xC661,
    TRIGGER_AREA_SINGLE = 0xC696
};

TriggerAreaRef trigger_area_for_height(uint16_t at) { return ram_table_word((uint16_t)(TRIGGER_AREAS_BY_HEIGHT + at)); }

TriggerAreaRef trigger_area_fixed(TriggerFixed which)
{
    return which == TRIGGER_FIXED_SPLIT ? TRIGGER_AREA_SPLIT : TRIGGER_AREA_SINGLE;
}

TriggerArea trigger_area(TriggerAreaRef area)
{
    static const uint8_t no_cells[255 * 255];
    TriggerArea a = {ram_table_byte(area), ram_table_byte((uint16_t)(area + 1)), ram_table_byte((uint16_t)(area + 2)),
                     ram_table_byte((uint16_t)(area + 3)), NULL};

    a.cells = ram_table_bytes((uint16_t)(area + 4), (uint32_t)a.cols * a.rows);
    if (!a.cells)
        a.cells = no_cells;
    return a;
}

/* the model table ($A040 in bank $00) and each model's number in it */
enum { MODEL_TABLE = 0xA040, MODEL_SIZE = 28 };
static const uint8_t MODEL_NUMBERS[] = {
    [MODEL_NONE] = 0,
    [MODEL_FIREWORK_SPARK] = 5,
    [MODEL_LAMP_POST_LIGHT] = 6,
    [MODEL_LAMP_TOWER] = 7,
    [MODEL_LAMP_TOWER_LIGHT] = 8,
    [MODEL_COMMON] = 10,
    [MODEL_BREAK_OFF_PIECE] = 13,
    [MODEL_TRUCK_WHEEL] = 15,
    [MODEL_BURST_PIECE] = 52,
    [MODEL_PLAYER_AT_GO] = 65,
    [MODEL_SIGNAL_LIGHT_COUNTING] = 67,
    [MODEL_SIGNAL_LIGHT] = 68,
    [MODEL_BLINKER] = 81,
    [MODEL_BALL] = 91,
    [MODEL_BREAKABLE_PIECE] = 107,
    [MODEL_BREAKABLE_PIECE_2] = 108,
    [MODEL_FAN_LIT] = 135,
    [MODEL_WHEEL_LIT] = 136,
    [MODEL_SHARDS] = 149,
    [MODEL_SHARDS_2] = 155,
    [MODEL_RAIL_RISING] = 170,
    [MODEL_RAIL_DROPPING] = 171,
    [MODEL_FLOATER] = 178,
    [MODEL_FINALE_BREAKABLE] = 188,
    [MODEL_BONUS_5] = 199,
    [MODEL_BONUS_2] = 203,
    [MODEL_FIREWORK_SHELL] = 207,
    [MODEL_SCORE_COUNTER_ON] = 211,
    [MODEL_CROWD] = 212,
    [MODEL_RAISE_BALL] = 214,
    [MODEL_LOWER_BALL] = 215,
    [MODEL_POP_MARKER] = 217,
};
/* CarCrashParts' sets (08:A5E4, 08:A88B, 08:A33D, 08:A096) and the ring's parts */
static const uint8_t CRASH_PARTS[4][6] = {{31, 26, 27, 28, 29, 30}, {43, 38, 39, 40, 41, 42},
                                          {37, 36, 32, 33, 34, 35}, {78, 73, 74, 75, 76, 77}};
static const uint8_t RING_PARTS[4] = {56, 60, 57, 51};

static uint16_t model_number_word(unsigned n) { return (uint16_t)(MODEL_TABLE + n * MODEL_SIZE); }
uint16_t model_word(ObjectModel model) { return model_number_word(MODEL_NUMBERS[model]); }
uint16_t model_word_after(ObjectModel first, int k) { return (uint16_t)(model_word(first) + k * MODEL_SIZE); }
uint16_t crash_part_model_word(int set, int part) { return model_number_word(CRASH_PARTS[set][part]); }
uint16_t ring_part_model_word(int part) { return model_number_word(RING_PARTS[part]); }
int model_word_in_cartridge(uint16_t word) { return word >= 0x8000; }   /* the ROM's half of a bank */

/* the looks' lists (bank $08) */
static const uint16_t LOOK_WORDS[] = {
    [LOOK_CAR_F_TYPE] = 0x8F91,
    [LOOK_CAR_COUPE] = 0x9163,
    [LOOK_CAR_4WD] = 0x9335,
    [LOOK_CAR_2WD] = 0x9507,
    [LOOK_FIREWORK_SPARK] = 0x996B,
    [LOOK_LANTERN] = 0x996D,
    [LOOK_LAMP_LIGHT] = 0x9971,
    [LOOK_LAMP_LIGHT_RAISED] = 0x9973,
    [LOOK_STAR_SPARKLE] = 0x997C,
    [LOOK_BREAK_OFF_A] = 0x998D,
    [LOOK_SPARKLE] = 0x9998,
    [LOOK_EYE_PLAIN] = 0x9AAF,
    [LOOK_EYE_STARTLED] = 0x9AB1,
    [LOOK_BREAK_OFF_H] = 0x9B40,
    [LOOK_BREAK_OFF_G] = 0x9B56,
    [LOOK_BREAK_OFF_E_FLAT] = 0x9B63,
    [LOOK_BREAK_OFF_E] = 0x9B79,
    [LOOK_BREAK_OFF_D] = 0x9B8F,
    [LOOK_BREAK_OFF_B] = 0x9B96,
    [LOOK_PUFF] = 0x9BB4,
    [LOOK_WHEEL] = 0x9BBF,
};
uint16_t look_word(ObjectLook look) { return LOOK_WORDS[look]; }
uint16_t look_word_split(uint16_t look) { return (uint16_t)(look + 2); }
uint16_t look_word_tilted(uint16_t look, int8_t tilt) { return (uint16_t)(tilt + 8 + look); }

/* the object scripts' records (bank $00) and the car scripts (bank $09) */
static const uint16_t OBJECT_SCRIPT_WORDS[] = {
    [OBJECT_SCRIPT_SIGNAL] = 0xC6DC,
    [OBJECT_SCRIPT_BLINKER] = 0xD354,
    [OBJECT_SCRIPT_MARKER] = 0xECD0,
};
static const uint16_t CAR_SCRIPT_WORDS[] = {
    [CAR_F_TYPE] = 0x81B9,
    [CAR_COUPE] = 0x853D,
    [CAR_4WD] = 0x8411,
    [CAR_2WD] = 0x82E5,
    [CAR_RIVAL_F_TYPE] = 0x876E,
    [CAR_RIVAL_COUPE] = 0x8AA8,
    [CAR_RIVAL_4WD] = 0x8990,
    [CAR_RIVAL_2WD] = 0x8886,
    [CAR_BONUS_TRUCK] = 0x8669,
};
uint16_t object_script_word(ObjectScript script) { return OBJECT_SCRIPT_WORDS[script]; }
uint16_t car_script_word(CarScript script) { return CAR_SCRIPT_WORDS[script]; }
