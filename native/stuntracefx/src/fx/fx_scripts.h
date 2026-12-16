/*
 * fx_scripts.h: the cartridge's formats the Super FX logic reads, as structs, and their readers. The data stays in
 * the cartridge's image; a reader takes a script's place in the bank the chip has chosen (ROMBR) and reads it through
 * the cursor, as the chip did, so the cursor ends on the last byte read and what reads it next is as it was.
 */
#ifndef STUNTRACEFX_FX_SCRIPTS_H
#define STUNTRACEFX_FX_SCRIPTS_H

#include <stdint.h>

#include "fx/fx.h"
#include "fx/fx_rt.h"

/* A car's script in bank $09 (FxCarNew): the car's own words, its camera's points, then its parts' script
   (FxCarFromScript) at FX_CAR_SCRIPT_PARTS. */
typedef struct {
    uint16_t amount;                    /* +$00: $2390 on the course menu */
    uint16_t amount_racing;             /* +$02: $2390 in a race (the low byte of $108C not 0) */
    uint8_t frame;                      /* +$04: $2394, the car's frame */
                                        /* +$05: a word nothing reads */
    uint16_t push_offset_y;             /* +$07: the record's +$5A */
    uint16_t push_offset_z;             /* +$09: +$5C */
    uint16_t flags16;                   /* +$0B: +$16 */
    uint16_t flags40;                   /* +$0D: +$40 */
    uint16_t mode;                      /* +$0F: +$1A */
    uint16_t touch_x, touch_y, touch_z; /* +$11-+$15: +$0C-+$10, how near a touch is */
                                        /* +$17: the camera's points, ten bytes ($2396 is their place less $8090) */
    uint16_t mass;                      /* +$21: +$2A */
    uint16_t script;                    /* +$23: +$14 */
} FxCarScript;

#define FX_CAR_SCRIPT_CAMERA 0x17
#define FX_CAR_SCRIPT_PARTS 0x25

static inline FxCarScript fx_car_script(uint16_t at)
{
    FxCarScript s;

    s.amount = fx_rom_word(at);
    s.amount_racing = fx_rom_word((uint16_t)(at + 0x02));
    s.frame = fx_rom_byte((uint16_t)(at + 0x04));
    s.push_offset_y = fx_rom_word((uint16_t)(at + 0x07));
    s.push_offset_z = fx_rom_word((uint16_t)(at + 0x09));
    s.flags16 = fx_rom_word((uint16_t)(at + 0x0B));
    s.flags40 = fx_rom_word((uint16_t)(at + 0x0D));
    s.mode = fx_rom_word((uint16_t)(at + 0x0F));
    s.touch_x = fx_rom_word((uint16_t)(at + 0x11));
    s.touch_y = fx_rom_word((uint16_t)(at + 0x13));
    s.touch_z = fx_rom_word((uint16_t)(at + 0x15));
    s.mass = fx_rom_word((uint16_t)(at + 0x21));
    s.script = fx_rom_word((uint16_t)(at + 0x23));
    return s;
}

/* A car's parts' script (FxCarFromScript): a count byte, the parts' mode word ($0068), the parts, then a count byte
   and that many 5-byte entries, the car's +$6E the end of them. */
typedef struct {
    uint16_t model;                     /* +$00: the part's +$12, its model */
    uint16_t offset_x;                  /* +$02: its +$3C negated: where it sits on the car, in the car's axes */
    uint16_t offset_y;                  /* +$04: +$3E */
    uint16_t offset_z;                  /* +$06: +$40 */
    uint16_t flags44;                   /* +$08: +$44 */
    uint16_t part50;                    /* +$0A: +$50 */
    uint16_t part_flags;                /* +$0C: +$46 */
} FxPartScript;

#define FX_PART_SCRIPT_BYTES 14

static inline FxPartScript fx_part_script(uint16_t at)
{
    FxPartScript p;

    p.model = fx_rom_word(at);
    p.offset_x = fx_rom_word((uint16_t)(at + 0x02));
    p.offset_y = fx_rom_word((uint16_t)(at + 0x04));
    p.offset_z = fx_rom_word((uint16_t)(at + 0x06));
    p.flags44 = fx_rom_word((uint16_t)(at + 0x08));
    p.part50 = fx_rom_word((uint16_t)(at + 0x0A));
    p.part_flags = fx_rom_word((uint16_t)(at + 0x0C));
    return p;
}

/* A course's segment table (fx_work.track_table_bank's bank, at fx_work.track_table): a count word, then 8-byte entries,
   one for each segment. */
typedef struct {
    uint16_t x, y, z;                   /* +$00-+$04: the segment's point */
    uint16_t word4;                     /* +$06: the fourth word, which the catching up and the speeds read */
} FxCourseEntry;

#define FX_COURSE_ENTRY_BYTES 8

static inline FxCourseEntry fx_course_entry(uint16_t at)
{
    FxCourseEntry e;

    e.x = fx_rom_word(at);
    e.y = fx_rom_word((uint16_t)(at + 2));
    e.z = fx_rom_word((uint16_t)(at + 4));
    e.word4 = fx_rom_word((uint16_t)(at + 6));
    return e;
}

/* The driving tables in bank $04 (ROMBR = 4 chosen before). $04:C4D1: for each drive level, the place of its
   catch-up pairs, one pair for each rank between a car and player 1: how many steps before a car behind is put
   ahead (restart_limit), and the scale of its place (position_scale). */
typedef struct {
    uint16_t restart_limit, position_scale;
    uint16_t after;                     /* the pair's end, where the chip left R14 */
} FxCatchUp;

static inline FxCatchUp fx_catch_up(uint8_t level, uint16_t rank_gap)
{
    uint16_t pair = (uint16_t)(fx_rom_word((uint16_t)(0xC4D1 + 2 * level)) + 4 * rank_gap);
    FxCatchUp c;

    c.restart_limit = fx_rom_word(pair);
    c.position_scale = fx_rom_word((uint16_t)(pair + 2));
    c.after = (uint16_t)(pair + 4);
    return c;
}

/* $04:C781: for each drive level, the factor a car's speed on a segment is scaled by */
static inline uint16_t fx_drive_factor(uint8_t level) { return fx_rom_word((uint16_t)(0xC781 + 2 * level)); }

/* The car tables in bank $09 (ROMBR = 9 chosen before). A car class's physics parameters (the car's +$6E): 25 words,
   copied to FxWork's param_hit to param_jump as the car is stepped. */
#define FX_CAR_PARAMS_BYTES 50

static inline void fx_car_params(uint16_t at)
{
    fx_work.param_hit = fx_rom_word((uint16_t)(at + 0x00));
    fx_work.param_push = fx_rom_word((uint16_t)(at + 0x02));
    fx_work.param_bounce = fx_rom_word((uint16_t)(at + 0x04));
    fx_work.param_thrust_boost = fx_rom_word((uint16_t)(at + 0x06));
    fx_work.param_thrust = fx_rom_word((uint16_t)(at + 0x08));
    fx_work.param_reverse = fx_rom_word((uint16_t)(at + 0x0A));
    fx_work.param_wheel_drag = fx_rom_word((uint16_t)(at + 0x0C));
    fx_work.param_turn_grip = fx_rom_word((uint16_t)(at + 0x0E));
    fx_work.steer_rate = fx_rom_word((uint16_t)(at + 0x10));
    fx_work.steer_rate2 = fx_rom_word((uint16_t)(at + 0x12));
    fx_work.steer_max = fx_rom_word((uint16_t)(at + 0x14));
    fx_work.steer_max2 = fx_rom_word((uint16_t)(at + 0x16));
    fx_work.steer_back = fx_rom_word((uint16_t)(at + 0x18));
    fx_work.param_grip_free = fx_rom_word((uint16_t)(at + 0x1A));
    fx_work.param_grip_slide = fx_rom_word((uint16_t)(at + 0x1C));
    fx_work.param_spin_damp = fx_rom_word((uint16_t)(at + 0x1E));
    fx_work.param_lift = fx_rom_word((uint16_t)(at + 0x20));
    fx_work.param_grip_side = fx_rom_word((uint16_t)(at + 0x22));
    fx_work.param_grip_ahead = fx_rom_word((uint16_t)(at + 0x24));
    fx_work.hit_scale = fx_rom_word((uint16_t)(at + 0x26));
    fx_work.param_curve_a = fx_rom_word((uint16_t)(at + 0x28));
    fx_work.param_curve_b = fx_rom_word((uint16_t)(at + 0x2A));
    fx_work.param_speed_cap = fx_rom_word((uint16_t)(at + 0x2C));
    fx_work.param_slide_limit = fx_rom_word((uint16_t)(at + 0x2E));
    fx_work.param_jump = fx_rom_word((uint16_t)(at + 0x30));
}

/* $04:9BC6: the push variants, by fx_work.param_push (a byte offset) */
static inline uint16_t fx_push_variant(uint16_t param_push) { return fx_rom_word((uint16_t)(0x9BC6 + param_push)); }

/* A model's header in bank $00 (a draw record's +$08), its geometry in its own bank */
typedef struct {
    uint16_t geometry;                  /* +$00: the model's commands */
    uint8_t bank;                       /* +$02: their bank */
    uint16_t points;                    /* +$03: its points; for a model things collide with, its shape */
    uint8_t detail;                     /* +$07: its detail level; for a collision shape, its scale's shift */
    uint16_t collides;                  /* +$0C: not 0 for a model things collide with */
    uint16_t sprite_size;               /* +$10: a sprite's size */
    uint16_t material_table;            /* +$12: its default materials ($8F91 a mark for $108A's) */
    uint16_t lod[3];                    /* +$16, +$18, +$1A: the simpler models from 1,000, 2,000 and 3,000 away */
} FxModelHeader;

static inline FxModelHeader fx_model_header(uint16_t at)
{
    FxModelHeader h;

    h.geometry = fx_rom_word_in(0, at);
    h.bank = fx_rom_read(0, (uint16_t)(at + 2));
    h.points = fx_rom_word_in(0, (uint16_t)(at + 3));
    h.detail = fx_rom_read(0, (uint16_t)(at + 7));
    h.collides = fx_rom_word_in(0, (uint16_t)(at + 0x0C));
    h.sprite_size = fx_rom_word_in(0, (uint16_t)(at + 0x10));
    h.material_table = fx_rom_word_in(0, (uint16_t)(at + 0x12));
    h.lod[0] = fx_rom_word_in(0, (uint16_t)(at + 0x16));
    h.lod[1] = fx_rom_word_in(0, (uint16_t)(at + 0x18));
    h.lod[2] = fx_rom_word_in(0, (uint16_t)(at + 0x1A));
    return h;
}

/* $14:D0DC: a burst's particles' spreads, a signed x byte and y byte for each */
static inline int8_t fx_spray_x(uint16_t n) { return (int8_t)fx_rom_read(0x14, (uint16_t)(0xD0DC + 2 * n)); }
static inline int8_t fx_spray_y(uint16_t n) { return (int8_t)fx_rom_read(0x14, (uint16_t)(0xD0DD + 2 * n)); }

/* $14:896C: the perspective scale for each depth step */
static inline uint16_t fx_depth_scale(uint16_t i) { return fx_rom_word_in(0x14, (uint16_t)(0x896C + 2 * i)); }

/* Bank $03, the materials a model's faces name: each material's colour row at $9FB1, its texture (a base word and a
   bank byte, three bytes each) at $9D59, and the texture sets' mask records (their mask word, then the u/v list) by
   pointer at $A079 */
static inline uint8_t fx_material_colour(uint8_t material) { return fx_rom_read(3, (uint16_t)(0x9FB1 + material)); }
typedef struct { uint16_t base; uint8_t bank; } FxTexture;
static inline FxTexture fx_texture(uint8_t material)
{
    uint16_t at = (uint16_t)(0x9D59 + 3 * material);
    return (FxTexture){fx_rom_word_in(3, at), fx_rom_read(3, (uint16_t)(at + 2))};
}
static inline uint16_t fx_texture_set(uint16_t set) { return fx_rom_word_in(3, (uint16_t)(0xA079 + 2 * set)); }

/* $03:AE45: the course models' detail limits, four bytes each (by model number less one) */
#define FX_COURSE_MODEL_LIMITS 0xAE45

/* $08:F92E: the haze pattern for each step of time, its column list and its row list */
typedef struct { uint16_t cols, rows; } FxHazePattern;
static inline FxHazePattern fx_haze_pattern(uint16_t time)
{
    uint16_t at = (uint16_t)(0xF92E + 4 * time);
    return (FxHazePattern){fx_rom_word_in(8, at), fx_rom_word_in(8, (uint16_t)(at + 2))};
}

/* $14:D0BC: a dying particle's frame by the life it has left (below 32) */
static inline uint8_t fx_particle_frame(uint16_t life) { return fx_rom_read(0x14, (uint16_t)(0xD0BC + life)); }

#endif
