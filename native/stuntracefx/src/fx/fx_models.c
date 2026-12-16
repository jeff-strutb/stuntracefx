/*
 * fx_models.c: the models and materials, used as their files have them (data/formats/fx.h).
 */
#include "data/fx_data.h"
#include "data/object_tables.h"
#include "data/tables.h"
#include "fx/fx_models.h"

const FxModel *fx_model_records;
const FxModelCmd *fx_model_cmds;
const uint32_t *fx_model_targets;
const FxFace *fx_model_faces;
const FxModelPoint *fx_model_point_pool;
const uint8_t *fx_model_bytes;
const SrfxMaterialsFile *fx_materials;

static DataTable MODELS = DATA_TABLE("fx/models"), MATERIALS = DATA_TABLE("fx/materials");

void fx_models_load(void)
{
    const SrfxModelsFile *f = fx_file_load(&MODELS, "FXMD", sizeof *f);

    fx_model_records = (const FxModel *)(f + 1);
    fx_model_cmds = (const FxModelCmd *)(fx_model_records + FX_MODELS + 1);
    fx_model_targets = (const uint32_t *)(fx_model_cmds + f->cmds);
    fx_model_faces = (const FxFace *)(fx_model_targets + f->targets);
    fx_model_point_pool = (const FxModelPoint *)(fx_model_faces + f->faces);
    fx_model_bytes = (const uint8_t *)(fx_model_point_pool + f->points);
    fx_materials = fx_file_load(&MATERIALS, "FXMT", sizeof *fx_materials);
}

const FxModel *fx_model(FxModelId id)
{
    unsigned from = (unsigned)id - FX_MODEL_TABLE;

    if (id < FX_MODEL_TABLE || from % FX_MODEL_BYTES || from / FX_MODEL_BYTES >= FX_MODELS)
        return &fx_model_records[0];    /* no model: the table's first record */
    return &fx_model_records[from / FX_MODEL_BYTES];
}

/* ---- the model records' words the objects and the sort read (data/object_tables.h) ---- */

static const FxModel *record_model(uint16_t record)
{
    return record ? fx_model(record) : &fx_model_records[FX_MODEL_NO_RECORD];
}

uint16_t model_record_touch(uint16_t record, int axis) { return record_model(record)->touch[axis]; }
uint16_t model_record_radius(uint16_t record) { return record_model(record)->sprite_size; }
uint16_t model_record_depth_bias(uint16_t record) { return record_model(record)->depth_bias; }
