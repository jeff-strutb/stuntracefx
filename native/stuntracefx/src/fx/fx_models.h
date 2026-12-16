/*
 * fx_models.h: the game's 3D models, their collision shapes, materials and textures, from the game's named data
 * (data/objects/models, data/models), decoded once at load (fx_models.c).
 */
#ifndef STUNTRACEFX_FX_MODELS_H
#define STUNTRACEFX_FX_MODELS_H

#include <stdint.h>

/* A model as the game's data names it: its record's place in the model table, $A040 + 28 * its number. */
typedef uint16_t FxModelId;

#define FX_MODEL_TABLE 0xA040
#define FX_MODEL_BYTES 28
#define FX_MODELS 862

typedef struct { int16_t x, y, z; } FxModelPoint;

/* A face: its points, and what colours it. The same records draw a model and collide with it. */
typedef struct {
    uint8_t count;                  /* its points; negative (as a byte) ends a run of faces */
    uint8_t flags;                  /* for collision: bits 0-4 its contact slot, bit 6 its normal from its corners,
                                       bit 7 only marks the slot; 0 no collision */
    uint8_t mark;                   /* the index of its facing flag */
    uint8_t material;
    int8_t normal[3];
    const uint8_t *point;           /* its points' numbers, `count` of them (three readable for any face) */
} FxFace;

typedef enum {
    FXM_DRAW,                       /* the faces queued so far drawn, then return */
    FXM_RETURN,
    FXM_POINTS,                     /* `count` points turned into the view */
    FXM_PROJECT,                    /* the points projected, then on in the model's faces list */
    FXM_SORT,                       /* sub-lists `targets` back to front by the depths of the points `indices` */
    FXM_BY_FRAME,                   /* one of `targets` by the model part's frame */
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

typedef struct FxModelCmd FxModelCmd;
struct FxModelCmd {
    uint8_t op;                     /* FxModelOp */
    uint8_t code;                   /* the data's command byte */
    uint8_t flag;                   /* the model flag asked */
    uint8_t bytes, mirrored;        /* FXM_POINTS: signed bytes scaled by the model's scale; each and its mirror */
    uint16_t place;                 /* its place in its bank (decoding) */
    uint16_t count;
    const FxModelCmd *next;         /* what follows; NULL returns from the list */
    const FxModelCmd *next_set;     /* FXM_IF with the flag set: what follows its `sub` */
    const FxModelCmd *sub;
    const FxModelCmd *other;        /* FXM_IF with the flag clear: a list run first */
    const FxModelCmd *queued;
    const FxModelCmd *const *targets;
    const FxModelPoint *points;
    const FxFace *faces;
    const uint8_t *indices;
    uint8_t sprite_point, sprite_material;
    int8_t sprite_normal[3];
};

typedef struct {
    uint16_t count;
    const FxFace *faces;
} FxCollideShape;

typedef struct FxModel {
    uint8_t bank;                   /* the data bank its lists came from; 0 for no model */
    uint8_t detail;                 /* its detail level; for a collision model, its scale's shift */
    uint16_t depth_bias;            /* what the depth sort adds */
    uint16_t collides;              /* not 0 for a model things collide with */
    uint16_t sprite_size;           /* a sprite's size, and the radius it is culled by */
    uint16_t material_table;        /* its default materials */
    const struct FxModel *lod[3];   /* the simpler models from 1,000, 2,000 and 3,000 away */
    const FxModelCmd *commands;     /* its points and what is done with them */
    const FxModelCmd *faces;        /* the list run once its points are projected, NULL for none */
    FxCollideShape shape;                  /* a collision model's faces, from its faces list */
} FxModel;

/* the data loaded and every model decoded (data_load) */
void fx_models_load(void);
const FxModel *fx_model(FxModelId id);

/* The materials' data, by the places the models and the game name in it: material tables (a word a material), the
   shade rows, the course models' detail limits. */
uint8_t fx_material_byte(uint16_t at);
uint16_t fx_material_word(uint16_t at);

/* each material's colour row, its texture (a base and a sheet), and the texture sets (a mask word, then the u, v list) */
static inline uint8_t fx_material_colour(uint8_t material) { return fx_material_byte((uint16_t)(0x9FB1 + material)); }
typedef struct { uint16_t base; uint8_t bank; } FxTexture;
static inline FxTexture fx_texture(uint8_t material)
{
    uint16_t at = (uint16_t)(0x9D59 + 3 * material);
    return (FxTexture){fx_material_word(at), fx_material_byte((uint16_t)(at + 2))};
}
static inline uint16_t fx_texture_set(uint16_t set) { return fx_material_word((uint16_t)(0xA079 + 2 * set)); }

/* the course models' detail limits, four bytes each (by model number less one) */
#define FX_COURSE_MODEL_LIMITS 0xAE45

/* A texture sheet (a texture's bank), 32 KB of 256-texel rows: the texel at (u, v) of a texture is the byte at
   (base + 256 v + u) & (FX_SHEET_BYTES - 1). */
#define FX_SHEET_BYTES 0x8000
const uint8_t *fx_texture_sheet(uint8_t bank);

/* the perspective scale for each depth step */
uint16_t fx_depth_scale(uint16_t i);

/* a car's speed steps and thrust rows, by the places its parameters name */
uint8_t fx_car_curve_byte(uint16_t at);
uint16_t fx_car_curve_word(uint16_t at);

#endif
