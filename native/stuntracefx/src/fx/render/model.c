/*
 * model.c: the Super FX code of asm/stuntracefx/render/model.asm: the 3D
 * models drawn, their command lists run (fx_models.c) and their materials.
 */

#include <string.h>

#include "data/fx_data.h"
#include "fx/fx.h"
#include "fx/fx_face.h"
#include "fx/fx_far.h"
#include "fx/fx_view.h"


static void model_run(const FxModelCmd *cmd);
static void model_points(const FxModelCmd *cmd);
static int model_project(void);
static void model_sprite(const FxModelCmd *cmd);
static void model_faces(const FxModelCmd *cmd);
static void model_facing(const FxModelCmd *cmd);
static void model_draw(uint16_t model_flags);

static const FxModel *drawing;          /* the model being drawn (fx_models.h) */

/*
 * @routine 01:8561 FxModelDraw
 * Draws a 3D model: the object's turn, light and point scale set up, then the model's commands run until they
 * return, then its faces drawn. A zero $01B4 draws it with the model flags $8000
 * (01:8584); otherwise the flags keep their bit 12 and get bit 13 (01:8576).
 */
void FxModelDraw(const FxModel *model)
{
    drawing = model;
    if ((fx_work.draw_mode & 0xFF) == 0)
        model_draw(0x8000);
    else
        model_draw((uint16_t)((fx_work.model_flags & 0x1000) | 0x2000));
}

/* a model flag ($07C6 + its number): its bit 7 */
static int model_flag(uint8_t n) { return (fx_work.face_marks[n] & 0x80) != 0; }

/* The sub-lists a model's commands queue to run after its main list, in turn; a queue past its twenty entries keeps
   no more */
#define QUEUE_LIMIT 20
static const FxModelCmd *queue[QUEUE_LIMIT];
static unsigned queued;

static void model_queue(const FxModelCmd *list)
{
    if (queued < QUEUE_LIMIT)
        queue[queued] = list;
    queued++;
}

/* Commands $58 and $3C: the list that follows runs; then each sub-list it queued (commands $60, $44, $28), in turn,
   until the queue's end; then the faces are drawn and the list returns (01:8D4D, 01:8E7D, 01:9243) */
static void model_list_with_queue(const FxModelCmd *list)
{
    const FxModelCmd *next;

    queued = 0;
    model_run(list);
    model_queue(NULL);
    queued = 0;
    for (;;) {
        next = queued < QUEUE_LIMIT ? queue[queued] : NULL;
        queued++;
        if (!next)
            break;
        model_run(next);
    }
}

/* Command $10: n sub-lists run back to front. The depths of the n points it names go to the depth slots; then n times
   the deepest left is marked done ($8000) and its list runs (01:8EA7). The count and the lists stay the program's, as
   a list run here may sort again. */
static void model_depth_sort(const FxModelCmd *cmd)
{
    static const FxModelCmd *sorting;
    uint16_t i, deepest, pick = 0;

    if (!cmd->count)
        return;
    sorting = cmd;
    fx_work.depth_left = cmd->count;
    fx_work.depth_count = cmd->count;
    for (i = 0; i < cmd->count; i++)
        fx_work.depth_slots[i] = fx_model_vertex(fx_cmd_index(cmd, i))->z;
    do {
        deepest = 0x8000;
        for (i = 0; i < fx_work.depth_count && i < 11; i++) {
            if ((int16_t)fx_work.depth_slots[i] >= (int16_t)deepest) {
                deepest = fx_work.depth_slots[i];
                pick = i;
            }
        }
        fx_work.depth_slots[pick] = 0x8000;
        model_run(fx_cmd_target(sorting, pick));
        fx_work.depth_left = (uint16_t)(fx_work.depth_left - 1);
    } while (fx_work.depth_left != 0);
}

/* A list of commands run until one returns from it (the commands: data/formats/fx.h) */
static void model_run(const FxModelCmd *cmd)
{
    uint16_t phase;

    while (cmd) {
        switch ((FxModelOp)cmd->op) {
        case FXM_DRAW:
            fx_face_model_done();               /* its faces seen from behind, before its queue is drawn (fx_face.c) */
            FxDrawList(0, 0, 0);
            return;
        case FXM_RETURN:
            return;
        case FXM_POINTS:
            model_points(cmd);
            break;
        case FXM_PROJECT:
            cmd = model_project() ? fx_cmd(drawing->faces) : NULL;
            continue;
        case FXM_FACES:
            model_faces(cmd);
            break;
        case FXM_FACING:
            model_facing(cmd);
            break;
        case FXM_SPRITE:
            model_sprite(cmd);
            break;
        case FXM_SPRITE_IF:
            if (model_flag(cmd->flag))
                model_sprite(cmd);
            break;
        case FXM_SORT:
            model_depth_sort(cmd);
            fx_face_model_done();
            FxDrawList(0, 0, 0);
            return;
        case FXM_BY_FRAME:                      /* one of n lists, by the frame */
            if (!cmd->count)
                return;
            phase = fx_work.part_word & 0x3F;
            while (phase >= cmd->count)
                phase = (uint16_t)(phase - cmd->count);
            cmd = fx_cmd_target(cmd, phase);
            continue;
        case FXM_JUMP:
            break;
        case FXM_IF:
            if (model_flag(cmd->flag)) {
                model_run(fx_cmd(cmd->sub));
                model_queue(fx_cmd(cmd->queued));
                cmd = fx_cmd(cmd->next_set);
                continue;
            }
            model_run(fx_cmd(cmd->other));
            break;
        case FXM_LIST_DRAW:
            model_list_with_queue(fx_cmd(cmd->sub));
            fx_face_model_done();
            FxDrawList(0, 0, 0);
            return;
        case FXM_QUEUE_RETURN:
            model_queue(fx_cmd(cmd->queued));
            return;
        case FXM_ORDER:
            if (model_flag(cmd->flag)) {
                model_run(fx_cmd(cmd->other));
                model_run(fx_cmd(cmd->sub));
            } else {
                model_run(fx_cmd(cmd->sub));
                model_run(fx_cmd(cmd->other));
            }
            break;
        case FXM_QUEUE_JUMP:
            model_queue(fx_cmd(cmd->queued));
            break;
        case FXM_BAD:
            fx_bad_dispatch(cmd->code);
            return;
        }
        cmd = fx_cmd(cmd->next);
    }
}

/*
 * @routine 01:858F FxModelDrawWithFlags
 * WHAT IT DOES: The draw both set-ups lead to: the model flags $0054 = R0,
 * then the model drawn as FxModelDraw draws it. Called directly only by
 * the uncalled program FxModelRecordProgram (01:8515).
 * HOW: SMS $0054, R0, then on in the model interpreter.
 * Entry: R0 = the model flags; otherwise as FxModelDrawFlagged. Exit: as
 * FxModelDrawFlagged.
 */
static void model_draw(uint16_t model_flags)
{
    uint16_t count;
    uint16_t flags;
    uint16_t rom_at;
    uint16_t count_2;
    uint16_t flags_2;
    uint16_t flags_3;
    uint16_t light_x;
    uint16_t light_y;
    uint16_t light_z;
    uint16_t lod_bias;
    uint16_t draw_look;
    uint16_t scale_bit;
    uint16_t shade_base;
    uint16_t angle_xz_or;
    uint16_t model_index;
    uint16_t shade_table;
    uint16_t detail_level;
    uint16_t lod_bias_far;
    uint16_t packed_low_0;
    uint16_t packed_low_1;
    uint16_t packed_low_2;
    uint16_t packed_low_3;
    uint16_t packed_src_1;
    uint16_t packed_src_2;
    uint16_t packed_src_3;
    uint16_t packed_src_4;
    uint16_t packed_src_5;
    uint16_t packed_src_6;
    uint16_t packed_src_7;
    uint16_t shade_offset;
    uint32_t light_x_by_m0;
    uint32_t light_x_by_m3;
    uint32_t light_x_by_m6;
    uint32_t light_y_by_m1;
    uint32_t light_y_by_m4;
    uint32_t light_y_by_m7;
    uint32_t light_z_by_m2;
    uint32_t light_z_by_m5;
    uint32_t light_z_by_m8;
    uint16_t lod_far_limit;
    uint16_t lod_mid_limit;
    uint16_t packed_high_0;
    uint16_t packed_high_1;
    uint16_t packed_high_2;
    uint16_t packed_high_3;
    uint16_t shade_table_2;
    uint16_t view_matrix_0;
    uint16_t view_matrix_1;
    uint16_t view_matrix_2;
    uint16_t view_matrix_3;
    uint16_t view_matrix_4;
    uint16_t view_matrix_5;
    uint16_t view_matrix_6;
    uint16_t view_matrix_7;
    uint16_t view_matrix_8;
    uint16_t lod_mode_flags;
    uint16_t lod_near_limit;
    uint16_t object_angle_x;
    uint16_t object_angle_y;
    uint16_t object_angle_z;
    uint16_t shade_base_far;
    uint16_t matrix_packed_4;
    uint16_t object_matrix_0;
    uint16_t object_matrix_1;
    uint16_t object_matrix_2;
    uint16_t object_matrix_3;
    uint16_t object_matrix_4;
    uint16_t object_matrix_5;
    uint16_t object_matrix_6;
    uint16_t object_matrix_7;
    uint16_t object_matrix_8;
    uint16_t view_matrix_0_2;
    uint16_t shade_offset_far;
    uint16_t lod_far_limit_far;
    uint16_t lod_mid_limit_far;
    uint16_t object_matrix_1_2;
    uint16_t object_matrix_2_2;
    uint16_t object_matrix_3_2;
    uint16_t object_matrix_4_2;
    uint16_t object_matrix_5_2;
    uint16_t object_matrix_6_2;
    uint16_t object_matrix_7_2;
    uint16_t object_matrix_8_2;
    uint16_t lod_near_limit_far;
    uint16_t angle_y_minus_quarter;
    uint16_t model_index_minus_one;

    fx_work.model_flags = model_flags;
    fx_face_model(model_flags);         /* its turn made exactly from its angles (fx_face.c) */
    fx_work.list_end = 0x08AA;
    rom_at = fx_work.course_models;
    draw_look = fx_work.draw_look;
    model_index = (uint16_t)(draw_look & 0xFF);
    if (model_index == 0) {
    } else {
        model_index_minus_one = (uint16_t)(model_index - 1);
        rom_at = (uint16_t)(FX_COURSE_MODEL_LIMITS + 4 * model_index_minus_one);
    }
    lod_mode_flags = fx_work.not_menu;
    if ((uint16_t)(lod_mode_flags & 0xFF) == 0) {
        lod_bias = fx_far_depth(fx_work.turned[2]);     /* a far object's tier by its true depth (fx_far.c) */
        lod_near_limit = (uint16_t)(fx_material_byte((uint16_t)(rom_at + 0)) << 8);
        if (!((uint16_t)(lod_near_limit + lod_bias) & 0x8000)) {
            lod_mid_limit = (uint16_t)(fx_material_byte((uint16_t)(rom_at + 1)) << 8);
            if (!((uint16_t)(lod_mid_limit + lod_bias) & 0x8000)) {
                lod_far_limit = (uint16_t)(fx_material_byte((uint16_t)(rom_at + 2)) << 8);
                if (!((uint16_t)(lod_far_limit + lod_bias) & 0x8000)) {
                    shade_table = 0xA249;
                    shade_offset = 0x0198;
                } else {
                    shade_table = 0xA21D;
                    shade_offset = 0x0110;
                }
            } else {
                shade_table = 0xA1F1;
                shade_offset = 0x0088;
            }
        } else {
            shade_table = 0xA1C5;
            shade_offset = 0;
        }
        fx_work.shade_table = shade_table;
        shade_base = fx_work.shade_base;
        fx_work.shade_at = (uint16_t)(shade_base + shade_offset);
    } else {
        lod_bias_far = fx_far_depth(fx_work.turned[2]);
        lod_near_limit_far = (uint16_t)(fx_material_byte((uint16_t)(rom_at + 0)) << 8);
        if (!((uint16_t)(lod_near_limit_far + lod_bias_far) & 0x8000)) {
            lod_mid_limit_far = (uint16_t)(fx_material_byte((uint16_t)(rom_at + 1)) << 8);
            if (!((uint16_t)(lod_mid_limit_far + lod_bias_far) & 0x8000)) {
                lod_far_limit_far = (uint16_t)(fx_material_byte((uint16_t)(rom_at + 2)) << 8);
                if (!((uint16_t)(lod_far_limit_far + lod_bias_far) & 0x8000)) {
                    shade_table_2 = 0xA2F9;
                    shade_offset_far = 0x0198;
                } else {
                    shade_table_2 = 0xA2CD;
                    shade_offset_far = 0x0110;
                }
            } else {
                shade_table_2 = 0xA2A1;
                shade_offset_far = 0x0088;
            }
        } else {
            shade_table_2 = 0xA275;
            shade_offset_far = 0;
        }
        fx_work.shade_table = shade_table_2;
        shade_base_far = fx_work.shade_base;
        fx_work.shade_at = (uint16_t)(shade_base_far + shade_offset_far);
    }
    scale_bit = 1;
    count = fx_work.detail_level;
    count_2 = count;
    if (count == 0) {
    } else {
        for (;;) {
            count_2 = (uint16_t)(count_2 - 1);
            scale_bit = (uint16_t)(scale_bit + scale_bit);
            if (count_2 != 0) {
                continue;
            } else {
                break;
            }
        }
    }
    fx_work.model_scale = scale_bit;
    /* each angle byte made a word, negated; in a picture between steps the
       byte's 256ths come with it (fx_tween.c) */
    object_angle_x = fx_work.angles[0];
    fx_work.angles[0] = (uint16_t)((uint16_t)~(uint16_t)((uint16_t)(object_angle_x & 0xFF) << 8 | fx_angle_fraction(0)) + 1);
    object_angle_y = fx_work.angles[1];
    fx_work.angles[1] = (uint16_t)((uint16_t)~(uint16_t)((uint16_t)(object_angle_y & 0xFF) << 8 | fx_angle_fraction(1)) + 1);
    object_angle_z = fx_work.angles[2];
    fx_work.angles[2] = (uint16_t)((uint16_t)~(uint16_t)((uint16_t)(object_angle_z & 0xFF) << 8 | fx_angle_fraction(2)) + 1);
    angle_xz_or = (object_angle_x | object_angle_z);
    if (angle_xz_or == 0 && !fx_angle_fraction(0) && !fx_angle_fraction(1) && !fx_angle_fraction(2)) {
        if ((angle_xz_or | object_angle_y) != 0) {
            angle_y_minus_quarter = (uint16_t)(object_angle_y - 0x0040);
            if (angle_y_minus_quarter != 0) {
                if (angle_y_minus_quarter != 0x0040) {
                    FxMatrixFromAngles01(fx_work.vectors);
                    FxMatrixTranspose(fx_work.vectors);
                    flags = fx_work.model_flags;
                    if ((flags & 0x2000) == 0) {
                        FxMatrixApplyVectors(fx_work.view_matrix);
                    } else {
                        fx_work.vectors[1] = 0;
                        fx_work.vectors[4] = 0;
                        fx_work.vectors[7] = 0;
                        FxMatrixApplyVectors(fx_work.view_matrix);
                    }
                } else {
                    object_matrix_0 = fx_work.object_matrix[0];
                    fx_work.view_matrix[0] = (uint16_t)((uint16_t)~object_matrix_0 + 1);
                    object_matrix_1 = fx_work.object_matrix[1];
                    fx_work.view_matrix[1] = (uint16_t)((uint16_t)~object_matrix_1 + 1);
                    object_matrix_2 = fx_work.object_matrix[2];
                    fx_work.view_matrix[2] = (uint16_t)((uint16_t)~object_matrix_2 + 1);
                    object_matrix_3 = fx_work.object_matrix[3];
                    fx_work.view_matrix[3] = object_matrix_3;
                    object_matrix_4 = fx_work.object_matrix[4];
                    fx_work.view_matrix[4] = object_matrix_4;
                    object_matrix_5 = fx_work.object_matrix[5];
                    fx_work.view_matrix[5] = object_matrix_5;
                    object_matrix_6 = fx_work.object_matrix[6];
                    fx_work.view_matrix[6] = (uint16_t)((uint16_t)~object_matrix_6 + 1);
                    object_matrix_7 = fx_work.object_matrix[7];
                    fx_work.view_matrix[7] = (uint16_t)((uint16_t)~object_matrix_7 + 1);
                    object_matrix_8 = fx_work.object_matrix[8];
                    fx_work.view_matrix[8] = (uint16_t)((uint16_t)~object_matrix_8 + 1);
                    flags_2 = fx_work.model_flags;
                    if ((flags_2 & 0x2000) == 0) {
                    } else {
                        fx_work.view_matrix[3] = 0;
                        fx_work.view_matrix[4] = 0;
                        fx_work.view_matrix[5] = 0;
                    }
                }
            } else {
                FxMatrixFromAngles01(fx_work.vectors);
                FxMatrixTranspose(fx_work.vectors);
                flags = fx_work.model_flags;
                if ((flags & 0x2000) == 0) {
                    FxMatrixApplyVectors(fx_work.view_matrix);
                } else {
                    fx_work.vectors[1] = 0;
                    fx_work.vectors[4] = 0;
                    fx_work.vectors[7] = 0;
                    FxMatrixApplyVectors(fx_work.view_matrix);
                }
            }
        } else {
            view_matrix_0 = fx_work.object_matrix[0];
            fx_work.view_matrix[0] = view_matrix_0;
            object_matrix_1_2 = fx_work.object_matrix[1];
            fx_work.view_matrix[1] = object_matrix_1_2;
            object_matrix_2_2 = fx_work.object_matrix[2];
            fx_work.view_matrix[2] = object_matrix_2_2;
            object_matrix_3_2 = fx_work.object_matrix[3];
            fx_work.view_matrix[3] = object_matrix_3_2;
            object_matrix_4_2 = fx_work.object_matrix[4];
            fx_work.view_matrix[4] = object_matrix_4_2;
            object_matrix_5_2 = fx_work.object_matrix[5];
            fx_work.view_matrix[5] = object_matrix_5_2;
            object_matrix_6_2 = fx_work.object_matrix[6];
            fx_work.view_matrix[6] = object_matrix_6_2;
            object_matrix_7_2 = fx_work.object_matrix[7];
            fx_work.view_matrix[7] = object_matrix_7_2;
            object_matrix_8_2 = fx_work.object_matrix[8];
            fx_work.view_matrix[8] = object_matrix_8_2;
            flags_3 = fx_work.model_flags;
            if ((flags_3 & 0x2000) == 0) {
            } else {
                fx_work.view_matrix[3] = 0;
                fx_work.view_matrix[4] = 0;
                fx_work.view_matrix[5] = 0;
            }
        }
    } else {
        FxMatrixFromAngles01(fx_work.vectors);
        FxMatrixTranspose(fx_work.vectors);
        flags = fx_work.model_flags;
        if ((flags & 0x2000) == 0) {
            FxMatrixApplyVectors(fx_work.view_matrix);
        } else {
            fx_work.vectors[1] = 0;
            fx_work.vectors[4] = 0;
            fx_work.vectors[7] = 0;
            FxMatrixApplyVectors(fx_work.view_matrix);
        }
    }
    /* the light in view space: the game's (0, $393E, $727C), or a view's
       other than the game's turned to it (fx_view.h) */
    fx_work.light[0] = fx_view_light(0);
    fx_work.light[1] = fx_view_light(1);
    fx_work.light[2] = fx_view_light(2);
    light_x = fx_work.light[0];
    light_y = fx_work.light[1];
    light_z = fx_work.light[2];
    view_matrix_0_2 = fx_work.view_matrix[0];
    light_x_by_m0 = (uint32_t)((int32_t)(int16_t)light_x * (int16_t)view_matrix_0_2);
    view_matrix_1 = fx_work.view_matrix[1];
    light_y_by_m1 = (uint32_t)((int32_t)(int16_t)light_y * (int16_t)view_matrix_1);
    view_matrix_2 = fx_work.view_matrix[2];
    light_z_by_m2 = (uint32_t)((int32_t)(int16_t)light_z * (int16_t)view_matrix_2);
    fx_work.light_local[0] = (uint16_t)(int16_t)(int8_t)(uint16_t)((uint16_t)((uint16_t)((uint16_t)((uint16_t)(light_z_by_m2 >> 16) << 1 | (int)(light_z_by_m2 >> 15 & 1)) + (uint16_t)((uint16_t)(light_x_by_m0 >> 16) << 1 | (int)(light_x_by_m0 >> 15 & 1))) + (uint16_t)((uint16_t)(light_y_by_m1 >> 16) << 1 | (int)(light_y_by_m1 >> 15 & 1))) >> 8);
    view_matrix_3 = fx_work.view_matrix[3];
    light_x_by_m3 = (uint32_t)((int32_t)(int16_t)light_x * (int16_t)view_matrix_3);
    view_matrix_4 = fx_work.view_matrix[4];
    light_y_by_m4 = (uint32_t)((int32_t)(int16_t)light_y * (int16_t)view_matrix_4);
    view_matrix_5 = fx_work.view_matrix[5];
    light_z_by_m5 = (uint32_t)((int32_t)(int16_t)light_z * (int16_t)view_matrix_5);
    fx_work.light_local[1] = (uint16_t)(int16_t)(int8_t)(uint16_t)((uint16_t)((uint16_t)((uint16_t)((uint16_t)(light_z_by_m5 >> 16) << 1 | (int)(light_z_by_m5 >> 15 & 1)) + (uint16_t)((uint16_t)(light_x_by_m3 >> 16) << 1 | (int)(light_x_by_m3 >> 15 & 1))) + (uint16_t)((uint16_t)(light_y_by_m4 >> 16) << 1 | (int)(light_y_by_m4 >> 15 & 1))) >> 8);
    view_matrix_6 = fx_work.view_matrix[6];
    light_x_by_m6 = (uint32_t)((int32_t)(int16_t)light_x * (int16_t)view_matrix_6);
    view_matrix_7 = fx_work.view_matrix[7];
    light_y_by_m7 = (uint32_t)((int32_t)(int16_t)light_y * (int16_t)view_matrix_7);
    view_matrix_8 = fx_work.view_matrix[8];
    light_z_by_m8 = (uint32_t)((int32_t)(int16_t)light_z * (int16_t)view_matrix_8);
    fx_work.light_local[2] = (uint16_t)(int16_t)(int8_t)(uint16_t)((uint16_t)((uint16_t)((uint16_t)((uint16_t)(light_z_by_m8 >> 16) << 1 | (int)(light_z_by_m8 >> 15 & 1)) + (uint16_t)((uint16_t)(light_x_by_m6 >> 16) << 1 | (int)(light_x_by_m6 >> 15 & 1))) + (uint16_t)((uint16_t)(light_y_by_m7 >> 16) << 1 | (int)(light_y_by_m7 >> 15 & 1))) >> 8);
    if (fx_far_shift()) {               /* a far object drawn halved with its place (fx_far.c), its light as it is */
        for (int i = 0; i < 9; i++)
            fx_work.view_matrix[i] = (uint16_t)((int16_t)fx_work.view_matrix[i] >> fx_far_shift());
    }
    detail_level = fx_work.detail_level;
    if (!((uint16_t)(detail_level - 3) & 0x8000)) {
    } else {
        /* the high bytes of the view matrix, two to a word */
        for (int i = 0; i < 4; i++)
            fx_work.matrix_packed[i] = (uint16_t)((fx_work.view_matrix[2 * i + 1] & 0xFF00) | fx_work.view_matrix[2 * i] >> 8);
        fx_work.matrix_packed[4] = fx_work.view_matrix[8] >> 8;
    }
    fx_work.points_total = 0;
    fx_work.points_out = 0;
    model_run(fx_cmd(drawing->commands));
    /* where the model's last return comes back to (01:9243): its faces drawn */
    fx_face_model_done();
    FxDrawList(0, 0, 0);
}


/*
 * The model's point lists (commands $04, $08, $34, $38 and $4C): points of three signed words or (commands $04 and
 * $38) three signed bytes scaled by $0030. Each is turned into the view and written as x, y, z words at $001E on; the
 * mirrored lists ($34, $38) write each point and then its mirror in x. $0144 counts the points written.
 */
static void model_point_out(uint16_t out, const uint16_t v[3])
{
    FxVertex *p = fx_model_vertex(out);

    p->x = v[0];
    p->y = v[1];
    p->z = v[2];
}

/* the point turned by the view matrix (FMULT: the product's bits 15-30); x_part, the x column's share */
static void model_point_view(FxModelPoint p, uint16_t v[3], uint16_t x_part[3])
{
    const uint16_t *m = fx_work.view_matrix;
    int c;

    for (c = 0; c < 3; c++) {
        x_part[c] = (uint16_t)((uint32_t)((int32_t)p.x * (int16_t)m[c]) >> 15);
        v[c] = (uint16_t)(x_part[c] + (uint16_t)((uint32_t)((int32_t)p.y * (int16_t)m[3 + c]) >> 15)
                          + (uint16_t)((uint32_t)((int32_t)p.z * (int16_t)m[6 + c]) >> 15));
    }
}

/* the byte point turned by the packed matrix ($0128-$0130, nine signed bytes, the last from the high byte of
   $0130's low byte over $0030) and scaled by $0030's low byte: MULT of bytes, the sum doubled, its high byte times
   the scale; mirror, the same with the x column's share taken away */
static void model_point_packed(FxModelPoint p, uint16_t v[3], uint16_t mirror[3])
{
    uint16_t scale = (uint16_t)((fx_work.matrix_packed[4] & 0xFF) << 8 | fx_work.model_scale);
    int8_t m[9];
    int c;

    for (c = 0; c < 8; c++)
        m[c] = (int8_t)(fx_work.matrix_packed[c >> 1] >> (8 * (c & 1)));
    m[8] = (int8_t)(scale >> 8);
    for (c = 0; c < 3; c++) {
        uint16_t x_part = (uint16_t)(m[c] * (int8_t)p.x);
        uint16_t yz = (uint16_t)((uint16_t)(m[6 + c] * (int8_t)p.z) + (uint16_t)(m[3 + c] * (int8_t)p.y));
        uint16_t plus = (uint16_t)(yz + x_part), minus = (uint16_t)(yz - x_part);

        v[c] = (uint16_t)((int8_t)((uint16_t)(plus + plus) >> 8) * (int8_t)scale);
        mirror[c] = (uint16_t)((int8_t)((uint16_t)(minus + minus) >> 8) * (int8_t)scale);
    }
}

/* one list: of words or bytes, mirrored or not */
static void model_points(const FxModelCmd *cmd)
{
    unsigned n = cmd->count, i;
    uint16_t out = fx_work.points_out, v[3], other[3];
    int bytes = cmd->bytes, mirrored = cmd->mirrored;
    int packed = bytes && ((uint16_t)(fx_work.detail_level - 3) & 0x8000);
    int8_t scale = (int8_t)fx_work.model_scale;
    int c;

    fx_work.points_total = (uint16_t)(fx_work.points_total + (mirrored ? 2 * n : n));
    for (i = 0; i < n; i++) {
        FxModelPoint p = fx_cmd_point(cmd, i);

        if (packed) {
            fx_face_source(out, p.x * scale, p.y * scale, p.z * scale);   /* the points exactly (fx_face.c) */
            if (mirrored)
                fx_face_source((uint16_t)(out + 1), -p.x * scale, p.y * scale, p.z * scale);
            model_point_packed(p, v, other);
        } else {
            if (bytes)
                p = (FxModelPoint){(int16_t)(p.x * scale), (int16_t)(p.y * scale), (int16_t)(p.z * scale)};
            fx_face_source(out, p.x, p.y, p.z);
            if (mirrored)
                fx_face_source((uint16_t)(out + 1), -p.x, p.y, p.z);
            model_point_view(p, v, other);
            for (c = 0; c < 3; c++)
                other[c] = (uint16_t)(v[c] - other[c] - other[c]);
        }
        model_point_out(out, v);
        out = (uint16_t)(out + 1);
        if (mirrored) {
            model_point_out(out, other);
            out = (uint16_t)(out + 1);
        }
    }
    fx_work.points_out = out;
}


/* the projection's end: whether the faces are drawn; a model wholly on the screen is marked in its flags */
static int model_projected(void)
{
    if ((fx_work.outcodes & 0x1F00) != 0x1F00)
        return 0;
    if (!(fx_work.outcodes & 0x001F))
        fx_work.model_flags |= 0x4000;
    return 1;
}

/*
 * @routine 01:8BAA FxModelProject
 * Command $0C: projects the points written so far (FxProjectVertex, or FxProjectPoint for near ones) for the faces
 * that follow. 1 when the model's faces list runs next, 0 when the points are all off one side of the screen.
 */
static int model_project(void)
{
    int point;
    uint16_t view_y;
    uint16_t stack_2;
    uint16_t center_x;
    uint16_t center_y;
    uint16_t outcodes;
    uint16_t outcode;
    uint16_t screen_x;
    uint16_t screen_y;
    uint16_t vertex_x;
    uint16_t vertex_y;
    uint16_t vertex_z;
    uint16_t outcodes_2;
    uint16_t screen_x_2;
    uint16_t screen_y_2;
    uint16_t view_depth;
    uint16_t points_left;
    uint16_t recip_scale;
    uint16_t cam_offset_x;
    uint16_t cam_offset_y;
    uint16_t cam_offset_z;
    uint16_t outcode_word;
    uint16_t points_total;
    uint16_t screen_max_x;
    uint16_t screen_max_y;
    uint16_t vertex_x_raw;
    uint16_t vertex_y_raw;
    uint16_t vertex_z_raw;
    uint16_t clamped_depth;
    uint16_t view_offset_x;
    uint16_t view_offset_y;
    uint16_t view_offset_z;
    uint16_t outcode_word_2;
    uint16_t depth_minus_far;
    uint16_t depth_minus_near;
    uint16_t outcode_plus_one;
    uint16_t points_left_next;

    screen_max_x = fx_work.view_right;
    screen_max_y = fx_work.view_bottom;
    center_x = fx_work.view_centre_x;
    center_y = fx_work.view_centre_y;
    cam_offset_x = fx_work.turned[0];
    cam_offset_y = fx_work.turned[1];
    cam_offset_z = fx_work.turned[2];
    points_total = fx_work.points_total;
    stack_2 = 0;
    point = 0;
    for (;;) {
        vertex_z_raw = fx_model_vertex(point)->z;
        depth_minus_near = (uint16_t)((uint16_t)(vertex_z_raw + cam_offset_z) - 0x0100);
        view_depth = (uint16_t)(depth_minus_near + 0x0100);
        if (!(depth_minus_near & 0x8000)) {
            depth_minus_far = (uint16_t)(view_depth - 0x43FE);
            clamped_depth = (uint16_t)(depth_minus_far + 0x43FE);
            if (depth_minus_far & 0x8000) {
            } else {
                clamped_depth = 0x43FE;
            }
            vertex_y_raw = fx_model_vertex(point)->y;
            view_y = (uint16_t)(vertex_y_raw + cam_offset_y);
            vertex_x_raw = fx_model_vertex(point)->x;
            recip_scale = fx_depth_scale((uint16_t)(clamped_depth >> 1));
            screen_x = (uint16_t)((uint16_t)((uint32_t)((int32_t)(int16_t)(uint16_t)(vertex_x_raw + cam_offset_x) * (int16_t)recip_scale) >> 16) + center_x);
            fx_face_point(point, (uint16_t)(vertex_x_raw + cam_offset_x), view_y, view_depth);
            fx_model_vertex(FX_VIEW_POINTS + point)->x = screen_x;
            outcode = 0;
            if (screen_x & 0x8000) {
                outcode_plus_one = (uint16_t)(outcode + 1);
                outcode = (uint16_t)((int8_t)outcode_plus_one * (int8_t)4);
            } else {
                if ((uint16_t)(screen_x - screen_max_x) & 0x8000) {
                } else {
                    outcode = (uint16_t)(outcode + 1);
                    outcode_plus_one = (uint16_t)(outcode + 1);
                    outcode = (uint16_t)((int8_t)outcode_plus_one * (int8_t)4);
                }
            }
            screen_y = (uint16_t)((uint16_t)((uint32_t)((int32_t)(int16_t)view_y * (int16_t)recip_scale) >> 16) + center_y);
            fx_model_vertex(FX_VIEW_POINTS + point)->y = screen_y;
            if (screen_y & 0x8000) {
                outcode = (uint16_t)(outcode + 1);
            } else {
                if ((uint16_t)(screen_y - screen_max_y) & 0x8000) {
                } else {
                    outcode = (uint16_t)(outcode + 1);
                    outcode = (uint16_t)(outcode + 1);
                }
            }
            outcode_word = ((uint16_t)((0x001F ^ outcode) << 8 | (0x001F ^ outcode) >> 8) | outcode);
            fx_model_vertex(FX_VIEW_POINTS + point)->z = outcode_word;
            stack_2 = (outcode_word | stack_2);
            points_left_next = (uint16_t)(points_total - 1);
            points_total = points_left_next;
            point++;
            if (points_left_next != 0) {
                continue;
            } else {
                break;
            }
        } else {
            outcodes = stack_2;
            fx_work.outcodes = outcodes;
            view_offset_z = fx_work.turned[2];
            view_offset_x = fx_work.turned[0];
            view_offset_y = fx_work.turned[1];
            for (;;) {
                vertex_x = fx_model_vertex(point)->x;
                vertex_y = fx_model_vertex(point)->y;
                vertex_z = fx_model_vertex(point)->z;
                fx_face_point(point, (uint16_t)(vertex_x + view_offset_x), (uint16_t)(vertex_y + view_offset_y), (uint16_t)(vertex_z + view_offset_z));
                { FxProjectVertexResult r_ = FxProjectVertex((uint16_t)(vertex_x + view_offset_x), (uint16_t)(vertex_y + view_offset_y), view_offset_x, (uint16_t)(vertex_z + view_offset_z), view_offset_z, view_offset_y); outcode_word_2 = r_.outcode_word; screen_x_2 = r_.screen_x; screen_y_2 = r_.screen_y; view_offset_x = r_.exit_aux_a; view_offset_z = r_.exit_aux_c; view_offset_y = r_.exit_aux_b; };
                fx_model_vertex(FX_VIEW_POINTS + point)->x = screen_x_2;
                fx_model_vertex(FX_VIEW_POINTS + point)->y = screen_y_2;
                fx_model_vertex(FX_VIEW_POINTS + point)->z = outcode_word_2;
                point++;
                outcodes_2 = fx_work.outcodes;
                points_left = (uint16_t)(points_total - 1);
                points_total = points_left;
                fx_work.outcodes = (outcode_word_2 | outcodes_2);
                if (points_left != 0) {
                    continue;
                } else {
                    break;
                }
            }
            return model_projected();
        }
    }
    fx_work.outcodes = stack_2;
    return model_projected();
}


/* a face's light: its normal against the light in the model's frame, the sum's quarter's high byte kept to 6-15 */
static uint16_t face_light(const int8_t normal[3], uint16_t *sum)
{
    int level;

    *sum = (uint16_t)((uint16_t)(normal[2] * (int8_t)fx_work.light_local[2])
                      + (uint16_t)(normal[1] * (int8_t)fx_work.light_local[1])
                      + (uint16_t)(normal[0] * (int8_t)fx_work.light_local[0]));
    level = (int8_t)((uint16_t)((int16_t)*sum >> 2) >> 8);
    return (uint16_t)(level < 6 ? 6 : level > 15 ? 15 : level);
}

/*
 * The material table's word for material `index`. An animated material's word (bit 15 set, bit 14 clear) names a
 * count and that many words, one picked by the draw record's material mask. Left: a shaded material (bit 15 clear,
 * its low byte, bits 8-13 its shading), a textured one (bit 14 set) or a colour entry (bits 15 and 14 set).
 */
static uint16_t material_word(uint16_t index)
{
    uint16_t word = fx_material_word((uint16_t)(fx_work.material_table + 2 * index));

    for (int step = 0; step < 16 && (word & 0xC000) == 0x8000; step++) {
        uint16_t list = word & 0x1FFF;
        uint16_t pick = (uint16_t)(fx_work.material_mask & (uint16_t)(fx_material_byte(list) - 1));

        word = fx_material_word((uint16_t)(list + 2 * pick + 1));
    }
    return word;
}

/* a textured material: its colour's page, its texture, and its texture set's mask and u, v list */
static void material_texture(uint16_t word, uint8_t colour_row)
{
    FxTexture texture = fx_texture((uint8_t)word);
    uint16_t set = fx_texture_set((word >> 8) & 0x001F);

    if (word & 0x2000)
        fx_work.colour = (uint16_t)(colour_row + 0x0C00);
    fx_work.tex_base = texture.base;
    fx_work.tex_bank = texture.bank;
    fx_work.tex_mask = fx_material_word(set);
    fx_work.uv_at = (uint16_t)(set + 2);
}

/* a colour entry: its nibble as the colour and plot options word */
static void material_entry_colour(uint16_t word)
{
    fx_work.face_word = 0xFFFE;
    fx_work.colour = (uint16_t)(0x0800 | ((word >> 8) & 0x000F) << 4);
}

/*
 * @routine 01:8F7D FxModelMaterial
 * Sets the face colour (and for textured faces the texture's sheet, place and mask) from the face's material: a
 * shade from the light for shaded materials. The colour byte of a flat face, else a word with bit 15 set.
 */
uint16_t FxModelMaterial(const FxFace *face)
{
    uint16_t word, colour, shade, index, sum, level;
    uint8_t row;

    if (fx_work.model_flags & 0x2000) {
        fx_work.face_word = 0;
        fx_pen_options(2);
        return 9;
    }
    word = material_word(face->material);
    if (word & 0x8000) {
        material_entry_colour(word);
        return 0xFFFE;
    }
    row = fx_material_colour((uint8_t)word);
    fx_work.colour = (uint16_t)(row + 0x0800);
    if (word & 0x4000) {
        fx_work.face_word = 0xFFFF;
        material_texture(word, row);
        return 0xFFFF;
    }
    fx_work.face_word = 0;
    shade = (uint16_t)((uint16_t)(word >> 8) + 1) & 0x003F;
    if (shade == 0) {
        colour = word & 0xFF;
        fx_face_material(0, colour, 0, 0);
    } else if (((shade + 1) & 0x003F) == 0) {
        fx_face_material(2, word & 0xFF, 0, 0);
        colour = fx_shade_byte((uint16_t)((word & 0xFF) + fx_work.shade_at));
    } else {
        index = (uint16_t)((shade - 1) & 0x003F);
        level = face_light(face->normal, &sum);
        fx_face_material(1, index, fx_work.shade_table, sum);
        colour = fx_shade_byte((uint16_t)(fx_material_word((uint16_t)(fx_work.shade_table + 2 * index)) + level - 6));
    }
    fx_pen_colour((uint8_t)colour);
    return colour;
}


/*
 * @routine 01:9276 FxSpriteMaterial
 * Sets the colour of a sprite from its material: as FxModelMaterial, its lit shades from `normal`.
 */
void FxSpriteMaterial(uint16_t material_index, const int8_t normal[3])
{
    uint16_t word = material_word(material_index), shade, index, sum, level;
    uint8_t row;

    if (word & 0x8000) {
        material_entry_colour(word);
        return;
    }
    row = fx_material_colour((uint8_t)word);
    fx_work.colour = (uint16_t)(row + 0x0800);
    if (word & 0x4000) {
        fx_work.face_word = 0xFFFF;
        material_texture(word, row);
        return;
    }
    fx_work.face_word = 0;
    shade = (uint16_t)((uint16_t)(word >> 8) + 1) & 0x003F;
    if (shade == 0) {
        fx_pen_colour((uint8_t)word);
    } else if (((shade + 1) & 0x003F) == 0) {
        fx_pen_colour(fx_shade_byte((uint16_t)((word & 0xFF) + fx_work.shade_at)));
    } else {
        index = (uint16_t)((shade - 1) & 0x003F);
        if (!(fx_work.model_flags & 0x8000)) {
            fx_pen_colour((uint8_t)index);
            return;
        }
        level = face_light(normal, &sum);
        fx_pen_colour(fx_shade_byte((uint16_t)(fx_material_word((uint16_t)(fx_work.shade_table + 2 * index)) + level - 6)));
    }
}


/* The sprite's colour: its material's, or with the model flags' bit 13 alone the flat 9 */
static void model_sprite_colour(const FxModelCmd *cmd)
{
    uint16_t flags = fx_work.model_flags;

    if (!(flags & 0x2000) || (flags & 0x1000)) {
        FxSpriteMaterial(cmd->sprite_material, cmd->sprite_normal);
        return;
    }
    fx_pen_options(0);
    fx_pen_colour(9);
    fx_work.colour = 0;
    fx_work.face_word = 0;
}


/*
 * @routine 01:8F18 FxModelSprite
 * Command $50: a shape at a projected point, whose depth sets its size. Its place, depth, colour and texture size are
 * set up; nothing is drawn.
 */
static void model_sprite(const FxModelCmd *cmd)
{
    uint16_t depth, size, step = 0x0100;

    fx_work.sprite_screen_x = fx_model_vertex(FX_VIEW_POINTS + cmd->sprite_point)->x;
    fx_work.sprite_screen_y = fx_model_vertex(FX_VIEW_POINTS + cmd->sprite_point)->y;
    depth = (uint16_t)(fx_model_vertex(cmd->sprite_point)->z + fx_work.turned[2]);
    fx_work.sprite_depth = depth;
    if ((uint16_t)(depth - 0x0020) & 0x8000)
        return;
    model_sprite_colour(cmd);
    size = (uint16_t)((fx_work.tex_mask & 0xFF) + 1);
    fx_work.sprite_texture_size = size;
    if (size & 0x0040)                  /* a large texture, drawn at half the step */
        step >>= 1;
    fx_work.sprite_scale = step;
    fx_work.sprite_spare = 0;
}


/*
 * @routine 01:90CD FxModelFaces
 * Command $14: its faces. A face whose facing flag's bit 7 is clear faces away and is held for its model's closing
 * (a line, c = 2, is always drawn). A face is its points and texels handed to fx_face with its material, which
 * clips and projects it in floats and keeps its shape in order for FxDrawList; the chip's queue, its screen
 * corners and its fixed-point clips are not used. When fx_face has no room for another face, what it holds is drawn
 * first, as the chip drew its queue when it was nearly full. A textured face's texels are its texture set's u, v list.
 */
static void model_faces(const FxModelCmd *cmd)
{
    for (unsigned f = 0; f < cmd->count; f++) {
        const FxFace *face = fx_cmd_face(cmd, f);
        FxMaterial material;
        uint16_t material_result, uv_at;
        uint8_t point;
        unsigned i;

        fx_work.point_count = face->count;
        if (fx_face_full())
            FxDrawList(0, 0, 0);
        material_result = FxModelMaterial(face);
        memset(&material, 0, sizeof material);
        material.textured = (material_result & 0x8000) != 0;
        if (material.textured) {
            material.bank = (uint8_t)fx_work.tex_bank;
            material.word = fx_work.colour;
            material.base = fx_work.tex_base;
            material.mask = fx_work.tex_mask;
        } else {
            material.colour = (uint8_t)material_result;
        }
        if (face->count != 2 && !model_flag(face->mark))
            fx_face_begin_back(material.textured);   /* held for its model's closing (fx_face.c) */
        else
            fx_face_begin(material.textured);
        for (i = 0; i < face->count; i++) {
            point = fx_face_index(face, i);
            if (!material.textured) {
                fx_face_vertex(point, 0, 0);
                continue;
            }
            uv_at = fx_work.uv_at;
            fx_face_vertex(point, fx_material_byte(uv_at), fx_material_byte((uint16_t)(uv_at + 1)));
            fx_work.uv_at = (uint16_t)(uv_at + 2);
        }
        fx_face_end(&material);
    }
}


/*
 * @routine 01:93A7 FxModelFacing
 * Command $30: triangles of three point indices. Each triangle's facing flag goes to
 * $07C6 on: the sign of its turn on the screen, from its projected points at $04E4 (x, y words and a clip byte, six
 * bytes a point), XORed with the three clip bytes times 8. With bit 14 of $0054 set the indices are unsigned and the
 * points' low bytes alone are used, without the clip bytes. fx_face_facing gives the flag from the points as fx_face
 * projected them, the chip's for a point it did not keep.
 */
static void model_facing(const FxModelCmd *cmd)
{
    unsigned n = cmd->count, i, k;
    int bytes = (fx_work.model_flags & 0x4000) != 0;

    for (i = 0; i < n; i++) {
        int point[3];
        uint16_t x[3], y[3], clip = 0, turn;
        const FxVertex *at;
        uint8_t index;
        uint32_t across, down;

        for (k = 0; k < 3; k++) {
            index = fx_cmd_index(cmd, 3 * i + k);
            point[k] = bytes ? index : (int8_t)index;
            at = fx_model_vertex(FX_VIEW_POINTS + point[k]);
            x[k] = bytes ? (at->x & 0xFF) : at->x;
            y[k] = bytes ? (at->y & 0xFF) : at->y;
            if (!bytes)
                clip ^= at->z & 0xFF;
        }
        across = (uint32_t)((int32_t)(int16_t)(uint16_t)(y[1] - y[0]) * (int16_t)(uint16_t)(x[2] - x[0]));
        down = (uint32_t)((int32_t)(int16_t)(uint16_t)(y[2] - y[0]) * (int16_t)(uint16_t)(x[1] - x[0]));
        turn = (uint16_t)((down - across) >> 16);
        fx_work.face_marks[i] = fx_face_facing(point[0], point[1], point[2], (uint8_t)(((clip * 8) & 0xFF) ^ (turn >> 8)));
    }
}


