/*
 * fx.h: the Super FX's converted data, as the builder writes it (builder/src/core/convert/convert_fx.c) and the game
 * uses it, in memory as it is in the files: fixed layouts, little-endian, every link an index.
 */
#ifndef SRFX_FORMAT_FX_H
#define SRFX_FORMAT_FX_H

#include <stdint.h>

#include "file.h"

#define SRFX_FX_VERSION 1

/* ---- data/fx/models: the 3D models ----
   SrfxModelsFile, then FxModel[FX_MODELS + 1], FxModelCmd[cmds], uint32_t targets[targets] (command indices),
   FxFace[faces], FxModelPoint[points], uint8_t bytes[bytes]. */

/* A model as the game's data names it: its record's place in the model table, $A040 + 28 * its number. */
typedef uint16_t FxModelId;

#define FX_MODEL_TABLE 0xA040
#define FX_MODEL_BYTES 28
#define FX_MODELS 862
#define FX_MODEL_NO_RECORD FX_MODELS    /* what a record word of 0 reads: only its sorting and touch words */

typedef struct { int16_t x, y, z; } FxModelPoint;

/* A face: its points, and what colours it. The same records draw a model and collide with it. */
typedef struct {
    uint8_t count;                  /* its points; negative (as a byte) ends a run of faces */
    uint8_t flags;                  /* for collision: bits 0-4 its contact slot, bit 6 its normal from its corners,
                                       bit 7 only marks the slot; 0 no collision */
    uint8_t mark;                   /* the index of its facing flag */
    uint8_t material;
    int8_t normal[3];
    uint8_t pad;
    uint32_t point;                 /* its points' numbers in `bytes`, `count` of them (three readable for any face) */
} FxFace;

typedef enum {
    FXM_DRAW,                       /* the faces queued so far drawn, then return */
    FXM_RETURN,
    FXM_POINTS,                     /* `count` points turned into the view */
    FXM_PROJECT,                    /* the points projected, then on in the model's faces list */
    FXM_SORT,                       /* sub-lists, targets, back to front by the depths of the points `indices` */
    FXM_BY_FRAME,                   /* one of the targets by the model part's frame */
    FXM_JUMP,                       /* on at `next` */
    FXM_IF,                         /* by model flag `flag` */
    FXM_LIST_DRAW,                  /* `sub` and what it queues, then the faces drawn */
    FXM_QUEUE_RETURN,               /* `queued` queued */
    FXM_ORDER,                      /* two lists, `sub` and `other`, in the order model flag `flag` picks */
    FXM_QUEUE_JUMP,                 /* `queued` queued, on at `next` */
    FXM_SPRITE,
    FXM_SPRITE_IF,                  /* the sprite when model flag `flag` is set */
    FXM_FACES,
    FXM_FACING,                     /* `count` triangles `indices`, their facing flags */
    FXM_BAD                         /* not a command (`code`) */
} FxModelOp;

/* A command of a model's list. Command 0 is none: a link of 0 returns from the list. */
typedef struct {
    uint8_t op;                     /* FxModelOp */
    uint8_t code;                   /* the data's command byte */
    uint8_t flag;                   /* the model flag asked */
    uint8_t bytes, mirrored;        /* FXM_POINTS: signed bytes scaled by the model's scale; each and its mirror */
    uint8_t sprite_point, sprite_material;
    int8_t sprite_normal[3];
    uint16_t count;
    uint32_t next;                  /* what follows */
    uint32_t next_set;              /* FXM_IF with the flag set: what follows its `sub` */
    uint32_t sub;                   /* FXM_SORT, FXM_BY_FRAME: where their targets start */
    uint32_t other;                 /* FXM_IF with the flag clear: a list run first */
    uint32_t queued;
    uint32_t first;                 /* where its points, faces or indices (in `bytes`) start */
} FxModelCmd;

typedef struct {
    uint8_t bank;                   /* the data bank its lists came from; 0 for no model */
    uint8_t detail;                 /* its detail level; for a collision model, its scale's shift */
    uint16_t depth_bias;            /* what the depth sort adds */
    uint16_t collides;              /* not 0 for a model things collide with */
    uint16_t sprite_size;           /* a sprite's size, and the radius it is culled by */
    uint16_t material_table;        /* its default materials */
    uint16_t touch[3];              /* its touch box, half its size along x, y, z */
    uint16_t lod[3];                /* the simpler models (their numbers) from 1,000, 2,000 and 3,000 away */
    uint16_t shape_count;           /* a collision model's faces, from its faces list */
    uint32_t shape_first;
    uint32_t commands;              /* its points and what is done with them */
    uint32_t faces;                 /* the list run once its points are projected, 0 for none */
} FxModel;

typedef struct {
    SrfxFileHeader header;          /* "FXMD", count = FX_MODELS */
    uint32_t cmds, targets, faces, points, bytes;
} SrfxModelsFile;

/* ---- data/fx/materials: material tables, shade rows, texture records and sets, detail limits, by their places ---- */
#define FX_MATERIAL_PLACES 0x8000

typedef struct {
    SrfxFileHeader header;          /* "FXMT" */
    uint16_t word[FX_MATERIAL_PLACES];  /* the word at each place */
    uint8_t byte[FX_MATERIAL_PLACES];
} SrfxMaterialsFile;

/* ---- data/fx/cars: the cars' scripts ---- */

/* the cars' scripts (an object's +$27 for its car record, FxCarNew): the first four in the menu's order */
typedef enum {
    CAR_NONE,
    CAR_F_TYPE, CAR_COUPE, CAR_4WD, CAR_2WD,
    CAR_RIVAL_F_TYPE, CAR_RIVAL_COUPE, CAR_RIVAL_4WD, CAR_RIVAL_2WD,
    CAR_BONUS_TRUCK,
    CAR_SCRIPTS
} CarScript;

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

typedef struct {
    SrfxFileHeader header;              /* "FXCR", count = CAR_SCRIPTS */
    FxCarScript car[CAR_SCRIPTS];       /* by CarScript; CAR_NONE's all 0 */
} SrfxCarsFile;

/* ---- data/fx/courses: each course's script and track table ----
   SrfxCoursesFile, then CourseEntry[entries], TrackPoint[points]. */
#define SRFX_COURSES 28
#define SRFX_COURSE_SCRIPTS (SRFX_COURSES + 1)  /* the last is the course menu's */

/* the course script's commands: an entry's first byte */
enum {
    SCRIPT_SPAWN = 0x02,                /* an object, from a $16-byte entry */
    SCRIPT_END = 0x04,
    SCRIPT_CLEAR = 0x06,                /* empty the buckets and pools, the course state cleared */
    SCRIPT_MIRROR = 0x08,               /* the heading the following objects spawn with */
    SCRIPT_SPAWN_COUNTED = 0x0A,        /* an object with its count, step and counter (+$48-$4A) */
    SCRIPT_SPAWN_FLAGGED = 0x0C,        /* an object with bit 0 of +$09 */
    SCRIPT_SPAWN_CAR = 0x0E,            /* a car: a player's, its heading, kept for placing */
    SCRIPT_SPAWN_NUMBERED = 0x10,       /* an object with its link and a number from the spawn counter */
    SCRIPT_PLACE = 0x12,                /* a start place's x, y, z and heading */
    SCRIPT_COURSE_FLAGS = 0x14,         /* course flags added */
    SCRIPT_DIRECTOR_1 = 0x16,           /* the first camera's director */
    SCRIPT_DIRECTOR_2 = 0x18,           /* the second camera's director */
    SCRIPT_OPTIONS = 0x1A               /* the course options */
};

/* One entry, with the fields its command has */
typedef struct {
    uint8_t command;
    uint8_t handler_bank;               /* a spawn's and a director's handler */
    uint16_t handler;
    uint16_t x, y, z;                   /* a spawn's and a start place's */
    uint16_t model, script;             /* a spawn's model and script words */
    uint16_t touch_x, touch_y, touch_z; /* added to its model's touch box */
    uint16_t flags;                     /* a spawn's */
    uint16_t link;                      /* a numbered object's +$27; a car's: its CarScript */
    uint16_t value;                     /* course flags, course options */
    uint8_t count, step, counter;       /* a counted object's +$48-+$4A */
    uint8_t player;                     /* a car's: bit 0 player 1's, bit 1 player 2's, bits 2-4 not in a demo */
    uint8_t heading;                    /* a car's, a start place's and the mirror heading */
    uint8_t number;                     /* a start place's, from 1 */
} CourseEntry;

/* a course's track table: its segments' points, a fourth word each (the catching up and the speeds read it) */
typedef struct { uint16_t x, y, z, word4; } TrackPoint;

typedef struct { uint32_t entry_first, entry_count, point_first, point_count; } SrfxCourse;

typedef struct {
    SrfxFileHeader header;              /* "FXCO", count = SRFX_COURSE_SCRIPTS */
    uint32_t entries, points;
    SrfxCourse course[SRFX_COURSE_SCRIPTS];
} SrfxCoursesFile;

/* ---- data/fx/data: the text, the picture and texture sheets, the shading, math and effects tables ---- */
#define FX_SHEET_SIZE 0x8000
#define FX_GLYPHS 46
#define FX_NOTICES 4
#define FX_SHADE_LENGTH 0x88
#define FX_DEPTH_SCALES 0x23A8
#define FX_HAZE_STEPS 8
#define FX_TURN_TABLES 13
#define FX_TURN_SINES 320
#define FX_NOTICE_BYTES 0x20
#define FX_CREDIT_BYTES 0x2D9
#define FX_SHADE_BYTES 0xCA0
#define FX_HAZE_BYTES 0x530

/* the places the data itself names its text and shading by */
enum { FX_CREDITS_ORIGIN = 0x8364, FX_SHADES_ORIGIN = 0xA1C5 };

enum { FX_STORED_PLACES, FX_STORED_HUD, FX_STORED_06, FX_STORED_12, FX_STORED_13, FX_STORED_SHEETS };

typedef struct {
    SrfxFileHeader header;              /* "FXDT" */
    uint16_t glyph_at[2][FX_GLYPHS];    /* [small][c - '0']: the glyph's bitmap in the HUD sheet */
    uint16_t sine_words[257], arctangents[256], reciprocals[256], step_palette[256];
    uint16_t depth_scales[FX_DEPTH_SCALES];
    uint16_t notice_at[FX_NOTICES];     /* each car's message, its start in `notices` */
    uint16_t haze_cols[FX_HAZE_STEPS], haze_rows[FX_HAZE_STEPS];    /* each step's, their starts in `haze` */
    int8_t spray[256][2];
    uint8_t particle_frames[32];
    uint8_t shade_one[FX_SHADE_LENGTH], shade_two[FX_SHADE_LENGTH];
    uint8_t shades[FX_SHADE_BYTES];     /* from FX_SHADES_ORIGIN */
    uint8_t notices[FX_NOTICE_BYTES];
    uint8_t credits[FX_CREDIT_BYTES];   /* from FX_CREDITS_ORIGIN */
    uint8_t haze[FX_HAZE_BYTES];
    uint8_t turn_sines[FX_TURN_TABLES][FX_TURN_SINES];
    uint8_t sheet[FX_STORED_SHEETS][FX_SHEET_SIZE];
} SrfxFxDataFile;

#endif
