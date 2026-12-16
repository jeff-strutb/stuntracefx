/*
 * fx_models.h: the game's 3D models, their collision shapes, materials and texture records, as the builder converted
 * them (data/formats/fx.h; data/fx/models, data/fx/materials).
 */
#ifndef STUNTRACEFX_FX_MODELS_H
#define STUNTRACEFX_FX_MODELS_H

#include <stddef.h>
#include <stdint.h>

#include "data/formats/fx.h"

/* the files loaded (data_load) */
void fx_models_load(void);
const FxModel *fx_model(FxModelId id);

/* the models' file, part by part (fx_models.c) */
extern const FxModel *fx_model_records;         /* by number */
extern const FxModelCmd *fx_model_cmds;
extern const uint32_t *fx_model_targets;
extern const FxFace *fx_model_faces;
extern const FxModelPoint *fx_model_point_pool;
extern const uint8_t *fx_model_bytes;

/* command `i`, NULL for 0 (a list's return) */
static inline const FxModelCmd *fx_cmd(uint32_t i) { return i ? &fx_model_cmds[i] : NULL; }
static inline const FxModelCmd *fx_cmd_target(const FxModelCmd *c, unsigned i) { return fx_cmd(fx_model_targets[c->sub + i]); }
static inline FxModelPoint fx_cmd_point(const FxModelCmd *c, unsigned i) { return fx_model_point_pool[c->first + i]; }
static inline const FxFace *fx_cmd_face(const FxModelCmd *c, unsigned i) { return &fx_model_faces[c->first + i]; }
static inline uint8_t fx_cmd_index(const FxModelCmd *c, unsigned i) { return fx_model_bytes[c->first + i]; }
static inline uint8_t fx_face_index(const FxFace *f, unsigned i) { return fx_model_bytes[f->point + i]; }
static inline const FxFace *fx_shape_face(const FxModel *m, unsigned i) { return &fx_model_faces[m->shape_first + i]; }
static inline const FxModel *fx_model_lod(const FxModel *m, int i) { return &fx_model_records[m->lod[i]]; }

/* The materials' data, by the places the models and the game name in it: material tables (a word a material), the
   shade rows, the course models' detail limits. */
extern const SrfxMaterialsFile *fx_materials;
static inline uint8_t fx_material_byte(uint16_t at) { return fx_materials->byte[at % FX_MATERIAL_PLACES]; }
static inline uint16_t fx_material_word(uint16_t at) { return fx_materials->word[at % FX_MATERIAL_PLACES]; }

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

#endif
