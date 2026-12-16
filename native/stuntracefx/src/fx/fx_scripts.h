/*
 * fx_scripts.h: the formats the Super FX logic reads, as structs. The cars' scripts are loaded from the game's data
 * (data/cars/scripts, data/object_tables.c); the rest below are still read from the cartridge's image.
 */
#ifndef STUNTRACEFX_FX_SCRIPTS_H
#define STUNTRACEFX_FX_SCRIPTS_H

#include <stdint.h>

#include "fx/fx.h"
#include "fx/fx_rt.h"

/* A car's part, as its script gives it (FxCarFromScript) */
typedef struct {
    uint16_t model;                     /* the part's +$12: its child's entry in the object data */
    uint16_t offset_x;                  /* its +$3C negated: where it sits on the car, in the car's axes */
    uint16_t offset_y;                  /* +$3E */
    uint16_t offset_z;                  /* +$40 */
    uint16_t flags44;                   /* +$44 */
    uint16_t part50;                    /* +$50 */
    uint16_t part_flags;                /* +$46 */
} FxPartScript;

#define FX_CAR_PARTS 5                  /* the bonus truck's; a car has four or three */

/* A car's physics parameters */
typedef struct {
    uint16_t hit, push, bounce, thrust_boost, thrust, reverse, wheel_drag, turn_grip;
    uint16_t steer_rate, steer_rate2, steer_max, steer_max2, steer_back;
    uint16_t grip_free, grip_slide, spin_damp, lift, grip_side, grip_ahead, hit_scale;
    uint16_t speed_cap, slide_limit, jump;
} FxCarTuning;

#define FX_CAR_GEARS 6                  /* the most a car has */
#define FX_GEAR_STEPS 16

/* A gear's thrust, stepped by how far the speed is past the gear under it */
typedef struct {
    uint8_t scale;                      /* from that speed past to a step */
    uint8_t thrust[FX_GEAR_STEPS];      /* the thrust's share, out of 256 */
} FxGear;

typedef struct {
    uint8_t count;                      /* its gears */
    uint16_t top_speed[FX_CAR_GEARS];   /* each one's */
    FxGear gear[FX_CAR_GEARS + 1];      /* 0 standing or backing, then 1 to count */
} FxCarGears;

/* A car's script (FxCarNew): its record's words, its camera's points, its parts and its physics */
typedef struct {
    uint16_t amount;                    /* $2390 on the course menu */
    uint16_t amount_racing;             /* $2390 in a race (the low byte of $108C not 0) */
    uint8_t frame;                      /* $2394, the car's frame */
    uint16_t push_offset_y;             /* the record's +$5A */
    uint16_t push_offset_z;             /* +$5C */
    uint16_t flags16;                   /* +$16 */
    uint16_t flags40;                   /* +$40 */
    uint16_t mode;                      /* +$1A */
    uint16_t touch_x, touch_y, touch_z; /* +$0C-+$10, how near a touch is */
    uint16_t mass;                      /* +$2A */
    uint16_t script;                    /* +$14 */
    uint16_t camera_points;             /* its camera's points: a place in the object lists ($2396) */
    uint16_t attachments;               /* its attachment list: a place in the object lists ($2392) */
    uint16_t part_mode;                 /* the parts' +$1A ($0068) */
    uint8_t part_count;
    FxPartScript parts[FX_CAR_PARTS];
    FxCarTuning tuning;
    FxCarGears gears;
} FxCarScript;

/* the script of a car (CarScript, data/object_tables.h); the F-Type's for none */
const FxCarScript *fx_car_script(uint16_t car);

/* A car's physics parameters, copied to FxWork's param_hit to param_jump as the car is stepped */
static inline void fx_car_params(const FxCarTuning *t)
{
    fx_work.param_hit = t->hit;
    fx_work.param_push = t->push;
    fx_work.param_bounce = t->bounce;
    fx_work.param_thrust_boost = t->thrust_boost;
    fx_work.param_thrust = t->thrust;
    fx_work.param_reverse = t->reverse;
    fx_work.param_wheel_drag = t->wheel_drag;
    fx_work.param_turn_grip = t->turn_grip;
    fx_work.steer_rate = t->steer_rate;
    fx_work.steer_rate2 = t->steer_rate2;
    fx_work.steer_max = t->steer_max;
    fx_work.steer_max2 = t->steer_max2;
    fx_work.steer_back = t->steer_back;
    fx_work.param_grip_free = t->grip_free;
    fx_work.param_grip_slide = t->grip_slide;
    fx_work.param_spin_damp = t->spin_damp;
    fx_work.param_lift = t->lift;
    fx_work.param_grip_side = t->grip_side;
    fx_work.param_grip_ahead = t->grip_ahead;
    fx_work.hit_scale = t->hit_scale;
    fx_work.param_speed_cap = t->speed_cap;
    fx_work.param_slide_limit = t->slide_limit;
    fx_work.param_jump = t->jump;
}

/* how a part pushes where it is put (FxPushAtVariant): a car's param_push */
enum {
    FX_PUSH_AT_4 = 0, FX_PUSH_AT_2 = 2, FX_PUSH_AT_1 = 4, FX_PUSH_AT_HALF = 6,
    FX_PUSH_AT_QUARTER = 8, FX_PUSH_AT_4_TWIST = 10
};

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
