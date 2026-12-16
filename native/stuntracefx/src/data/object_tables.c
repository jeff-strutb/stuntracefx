/*
 * object_tables.c: the objects' tables (data/formats/objects.h) and their
 * reads, and the words records keep for models, looks and scripts.
 */
#include <stddef.h>

#include "data/object_tables.h"
#include "data/tables.h"

static const SrfxObjectTables *objects_data;

void object_tables_load(void)
{
    objects_data = data_file(SRFX_OBJECTS_FILE, SRFX_OBJECTS_MAGIC, SRFX_OBJECTS_VERSION, sizeof *objects_data);
}

const SrfxObjectEntry *object_entry(uint16_t id)
{
    static const SrfxObjectEntry none;
    unsigned n = id / SRFX_ENTRY_ID;

    return n < SRFX_OBJECT_ENTRIES ? &objects_data->entries[n] : &none;
}

const SrfxCameraList *camera_list(uint16_t list)
{
    return &objects_data->cameras[list < SRFX_CAMERA_LISTS ? list : 0];
}

const SrfxCameraPoint *camera_point(const SrfxCameraList *list, uint8_t point)
{
    static const SrfxCameraPoint none;

    return point < SRFX_CAMERA_POINTS ? &list->point[point] : &none;
}

/* CAR_NONE's are the first car's */
static unsigned car_of(uint16_t car) { return car < SRFX_CARS ? car : 1; }

uint16_t car_camera_list(uint16_t car, int view) { return DATA_AT(objects_data->car_cameras[car_of(car)], view); }

const SrfxAttachments *car_attachment_list(uint16_t car) { return &objects_data->attachments[car_of(car)]; }

uint8_t facing_frame_32(uint8_t step) { return DATA_AT(objects_data->facing_frames_32, step); }
uint8_t facing_frame_64(uint8_t step) { return DATA_AT(objects_data->facing_frames_64, step); }
uint8_t jump_rise(uint16_t timer) { return DATA_AT(objects_data->jump_rise, timer); }
uint16_t eye_blink_look(EyeBlink blink, uint8_t step) { return DATA_AT(objects_data->eye_blinks[blink], step); }

const SrfxPathCommand *camera_path_command(uint16_t at)
{
    static const SrfxPathCommand end;       /* SRFX_PATH_END */

    return at < SRFX_PATH_COMMANDS ? &objects_data->paths[at] : &end;
}

uint16_t camera_path_start(CameraPath path) { return DATA_AT(objects_data->path_start, path); }

TriggerAreaRef trigger_area_for_height(uint16_t at) { return DATA_AT(objects_data->trigger_by_height, at / 2); }

TriggerAreaRef trigger_area_fixed(TriggerFixed which)
{
    return which == TRIGGER_FIXED_SPLIT ? objects_data->trigger_split : objects_data->trigger_single;
}

TriggerArea trigger_area(TriggerAreaRef area)
{
    const SrfxTriggerArea *t = &objects_data->trigger_areas[area % SRFX_TRIGGER_AREAS];
    TriggerArea a = {t->cols, t->rows, t->left, t->top, objects_data->trigger_cells + t->first};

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

/* the object scripts' records (bank $00) */
static const uint16_t OBJECT_SCRIPT_WORDS[] = {
    [OBJECT_SCRIPT_SIGNAL] = 0xC6DC,
    [OBJECT_SCRIPT_BLINKER] = 0xD354,
    [OBJECT_SCRIPT_MARKER] = 0xECD0,
};
uint16_t object_script_word(ObjectScript script) { return OBJECT_SCRIPT_WORDS[script]; }
