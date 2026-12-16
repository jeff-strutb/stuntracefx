/*
 * object_tables.c: the objects' tables, each a file of the game's data
 * (data/tables.h) named here once, and their reads. Every read is the
 * original's: the address sum kept to 16 bits, a word little-endian.
 */
#include <stdio.h>
#include <stdlib.h>

#include "data/cart.h"
#include "data/object_tables.h"
#include "data/tables.h"
#include "fx/fx_scripts.h"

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

/* The cars' scripts (the original's bank $09 from $8134: their records and
   what stands between them), and each script's place there, by which the data's words name
   the car. */
static DataTable CAR_SCRIPT_DATA = DATA_TABLE("cars/scripts");
enum {
    CAR_DATA_ORIGIN = 0x8134,
    OBJECT_LISTS_ORIGIN = 0x8090,       /* where the object lists file starts */
    CAR_CAMERA = 0x17,                  /* a script's camera points */
    CAR_PARTS = 0x25,                   /* and its parts */
    CAR_PART_BYTES = 14
};
static const uint16_t CAR_SCRIPT_WORDS[CAR_SCRIPTS] = {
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
static FxCarScript cars[CAR_SCRIPTS];

CarScript car_script_of(uint16_t word)
{
    int i;

    for (i = CAR_NONE + 1; i < CAR_SCRIPTS; i++)
        if (CAR_SCRIPT_WORDS[i] == word)
            return (CarScript)i;
    return CAR_NONE;
}

const FxCarScript *fx_car_script(uint16_t car)
{
    return &cars[car > CAR_NONE && car < CAR_SCRIPTS ? car : CAR_F_TYPE];
}

static uint8_t car_byte(unsigned at) { return data_byte(&CAR_SCRIPT_DATA, at - CAR_DATA_ORIGIN); }
static uint16_t car_word(unsigned at) { return data_word(&CAR_SCRIPT_DATA, at - CAR_DATA_ORIGIN); }

/* a car's parameters at `at`: 25 words, two of them where its gears' top speeds and their thrust rows are */
static void car_tuning_load(FxCarTuning *t, uint16_t *tops, uint16_t *rows, unsigned at)
{
    uint16_t *const words[] = {
        &t->hit, &t->push, &t->bounce, &t->thrust_boost, &t->thrust, &t->reverse, &t->wheel_drag, &t->turn_grip,
        &t->steer_rate, &t->steer_rate2, &t->steer_max, &t->steer_max2, &t->steer_back, &t->grip_free,
        &t->grip_slide, &t->spin_damp, &t->lift, &t->grip_side, &t->grip_ahead, &t->hit_scale, tops,
        rows, &t->speed_cap, &t->slide_limit, &t->jump,
    };

    for (unsigned i = 0; i < sizeof words / sizeof words[0]; i++)
        *words[i] = car_word(at + 2 * i);
}

/* a car's gears: the top speeds' words to a 0 at `tops`, and a row of 17 bytes
   each, the first gear's at `rows` and the standing row before it */
static void car_gears_load(FxCarGears *g, unsigned tops, unsigned rows)
{
    unsigned i, j;

    for (g->count = 0; g->count < FX_CAR_GEARS && car_word(tops + 2 * g->count); g->count++)
        g->top_speed[g->count] = car_word(tops + 2 * g->count);
    for (i = 0; i <= g->count; i++) {
        unsigned row = rows + (1 + FX_GEAR_STEPS) * i - (1 + FX_GEAR_STEPS);

        g->gear[i].scale = car_byte(row);
        for (j = 0; j < FX_GEAR_STEPS; j++)
            g->gear[i].thrust[j] = car_byte(row + 1 + j);
    }
}

static void car_scripts_load(void)
{
    int car;

    for (car = CAR_NONE + 1; car < CAR_SCRIPTS; car++) {
        FxCarScript *s = &cars[car];
        unsigned at = CAR_SCRIPT_WORDS[car], entries, i;

        s->amount = car_word(at);
        s->amount_racing = car_word(at + 0x02);
        s->frame = car_byte(at + 0x04);
        s->push_offset_y = car_word(at + 0x07);
        s->push_offset_z = car_word(at + 0x09);
        s->flags16 = car_word(at + 0x0B);
        s->flags40 = car_word(at + 0x0D);
        s->mode = car_word(at + 0x0F);
        s->touch_x = car_word(at + 0x11);
        s->touch_y = car_word(at + 0x13);
        s->touch_z = car_word(at + 0x15);
        s->mass = car_word(at + 0x21);
        s->script = car_word(at + 0x23);
        s->camera_points = (uint16_t)(at + CAR_CAMERA - OBJECT_LISTS_ORIGIN);
        s->part_count = car_byte(at + CAR_PARTS);
        if (s->part_count > FX_CAR_PARTS)
            s->part_count = FX_CAR_PARTS;
        s->part_mode = car_word(at + CAR_PARTS + 1);
        for (i = 0; i < s->part_count; i++) {
            unsigned p = at + CAR_PARTS + 3 + CAR_PART_BYTES * i;

            s->parts[i] = (FxPartScript){car_word(p), car_word(p + 2), car_word(p + 4), car_word(p + 6),
                                         car_word(p + 8), car_word(p + 10), car_word(p + 12)};
        }
        /* the attachment list after the parts, a count and five bytes each; the physics' parameters after it */
        entries = at + CAR_PARTS + 3 + CAR_PART_BYTES * car_byte(at + CAR_PARTS);
        s->attachments = (uint16_t)(entries - OBJECT_LISTS_ORIGIN);
        {
            uint16_t tops, rows;

            car_tuning_load(&s->tuning, &tops, &rows, entries + 1 + 5 * car_byte(entries));
            car_gears_load(&s->gears, tops, rows);
        }
    }
}

/* The courses: each a file of its script, then its track table (a count word
   and 8 bytes a segment). A course's track table's id is its number and 1. */
enum { COURSES = 28, COURSE_SCRIPTS = COURSES + 1, MENU_SCRIPT = COURSES };
static CourseScript courses[COURSE_SCRIPTS];

const CourseScript *course_script(uint8_t course) { return &courses[course < COURSES ? course : 0]; }
const CourseScript *course_menu_script(void) { return &courses[MENU_SCRIPT]; }

const TrackTable *track_table(uint16_t id)
{
    static const TrackTable none;

    return id && id <= COURSE_SCRIPTS ? &courses[id - 1].track : &none;
}

TrackPoint track_point(uint16_t id, uint16_t number)
{
    const TrackTable *t = track_table(id);

    return number && number <= t->count ? t->point[number - 1] : (TrackPoint){0, 0, 0, 0};
}

/* an entry's bytes by command, 0 for none of the script's */
static unsigned entry_bytes(uint8_t command)
{
    switch (command) {
    case SCRIPT_SPAWN:
    case SCRIPT_SPAWN_FLAGGED: return 0x16;
    case SCRIPT_SPAWN_NUMBERED: return 0x18;
    case SCRIPT_SPAWN_COUNTED: return 0x19;
    case SCRIPT_SPAWN_CAR: return 0x1A;
    case SCRIPT_PLACE: return 9;
    case SCRIPT_DIRECTOR_1:
    case SCRIPT_DIRECTOR_2: return 4;
    case SCRIPT_COURSE_FLAGS:
    case SCRIPT_OPTIONS: return 3;
    case SCRIPT_MIRROR: return 2;
    case SCRIPT_CLEAR:
    case SCRIPT_END: return 1;
    default: return 0;
    }
}

static CourseEntry course_entry(DataTable *t, unsigned at)
{
    CourseEntry e = {0};

    e.command = data_byte(t, at);
    switch (e.command) {
    case SCRIPT_SPAWN:
    case SCRIPT_SPAWN_FLAGGED:
    case SCRIPT_SPAWN_NUMBERED:
    case SCRIPT_SPAWN_COUNTED:
    case SCRIPT_SPAWN_CAR:
        e.x = data_word(t, at + 0x01);
        e.y = data_word(t, at + 0x03);
        e.z = data_word(t, at + 0x05);
        e.model = data_word(t, at + 0x07);
        e.script = data_word(t, at + 0x09);
        e.handler = data_word(t, at + 0x0B);
        e.handler_bank = data_byte(t, at + 0x0D);
        e.touch_x = data_word(t, at + 0x0E);
        e.touch_y = data_word(t, at + 0x10);
        e.touch_z = data_word(t, at + 0x12);
        e.flags = data_word(t, at + 0x14);
        break;
    case SCRIPT_MIRROR:
        e.heading = data_byte(t, at + 1);
        break;
    case SCRIPT_PLACE:
        e.number = data_byte(t, at + 1);
        e.x = data_word(t, at + 2);
        e.y = data_word(t, at + 4);
        e.z = data_word(t, at + 6);
        e.heading = data_byte(t, at + 8);
        break;
    case SCRIPT_COURSE_FLAGS:
    case SCRIPT_OPTIONS:
        e.value = data_word(t, at + 1);
        break;
    case SCRIPT_DIRECTOR_1:
    case SCRIPT_DIRECTOR_2:
        e.handler = data_word(t, at + 1);
        e.handler_bank = data_byte(t, at + 3);
        break;
    }
    if (e.command == SCRIPT_SPAWN_NUMBERED)
        e.link = data_word(t, at + 0x16);
    if (e.command == SCRIPT_SPAWN_COUNTED) {
        e.count = data_byte(t, at + 0x16);
        e.step = data_byte(t, at + 0x17);
        e.counter = data_byte(t, at + 0x18);
    }
    if (e.command == SCRIPT_SPAWN_CAR) {
        e.link = car_script_of(data_word(t, at + 0x16));
        e.player = data_byte(t, at + 0x18);
        e.heading = data_byte(t, at + 0x19);
    }
    return e;
}

static void *course_room(size_t n, size_t size)
{
    void *p = calloc(n ? n : 1, size);

    if (!p) {
        fprintf(stderr, "Stunt Race FX: out of memory loading the courses\n");
        exit(1);
    }
    return p;
}

static void course_load(CourseScript *c, const char *name, uint16_t id)
{
    DataTable file = DATA_TABLE(name);
    DataTable *const files[] = {&file};
    unsigned at = 0, n = 0, i, bytes;
    CourseEntry *entries;
    TrackPoint *points;

    DATA_TABLES_LOAD(files);
    for (;;) {
        uint8_t command = data_byte(&file, at);

        if (!(bytes = entry_bytes(command))) {
            fprintf(stderr, "Stunt Race FX: command $%02X at %u of data/%s is not a script's\n", command, at, name);
            exit(1);
        }
        at += bytes;
        n++;
        if (command == SCRIPT_END)
            break;
    }
    entries = course_room(n, sizeof *entries);
    for (i = 0, at = 0; i < n; i++, at += entry_bytes(entries[i - 1].command))
        entries[i] = course_entry(&file, at);
    c->entry = entries;
    c->track_id = id;
    c->track.count = data_word(&file, at);
    points = course_room(c->track.count, sizeof *points);
    for (i = 0; i < c->track.count; i++) {
        unsigned p = at + 2 + 8 * i;

        points[i] = (TrackPoint){data_word(&file, p), data_word(&file, p + 2), data_word(&file, p + 4),
                                 data_word(&file, p + 6)};
    }
    c->track.point = points;
    free((void *)file.bytes);
}

static void courses_load(void)
{
    static char names[COURSES][24];
    int i;

    for (i = 0; i < COURSES; i++) {
        snprintf(names[i], sizeof names[i], "course/%02d/script", i);
        course_load(&courses[i], names[i], (uint16_t)(i + 1));
    }
    course_load(&courses[MENU_SCRIPT], "course/menu/script", MENU_SCRIPT + 1);
}

void object_tables_load(void)
{
    static DataTable *const tables[] = {
        &OBJECT_DATA, &OBJECT_LISTS, &FACING_FRAMES_32, &FACING_FRAMES_64, &JUMP_RISE, &EYE_BLINKS[0], &EYE_BLINKS[1],
        &EYE_BLINKS[2], &EYE_BLINKS[3], &PATHS, &MODELS, &CAR_SCRIPT_DATA,
    };

    DATA_TABLES_LOAD(tables);
    car_scripts_load();
    courses_load();
}

static unsigned in_bank(uint16_t address, unsigned offset) { return (uint16_t)(address + offset) & 0x7FFFu; }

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

/* the object scripts' records (bank $00) */
static const uint16_t OBJECT_SCRIPT_WORDS[] = {
    [OBJECT_SCRIPT_SIGNAL] = 0xC6DC,
    [OBJECT_SCRIPT_BLINKER] = 0xD354,
    [OBJECT_SCRIPT_MARKER] = 0xECD0,
};
uint16_t object_script_word(ObjectScript script) { return OBJECT_SCRIPT_WORDS[script]; }
