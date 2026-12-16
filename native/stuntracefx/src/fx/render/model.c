/*
 * model.c: the Super FX code of asm/stuntracefx/render/model.asm, written from it by
 * the generator.
 *
 * model.asm: the Super FX's 3D model interpreter (01:8561), its command
 * code (the IWT R15 table at 01:8000 picks it, through the bank's mirror
 * at 01:00xx), the material lookups and the textured screen clip it uses.
 * C: src/stuntracefx/render/model.c, which describes the commands.
 */

#include <string.h>

#include "fx/fx.h"
#include "fx/fx_scripts.h"
#include "fx/fx_face.h"
#include "fx/fx_far.h"
#include "fx/fx_view.h"









/* A command handler's answer when its command returned from the list it was in */
#define MODEL_RETURNED 0

static void model_run(uint16_t at);
static uint16_t model_points(uint16_t list, int bytes, int mirrored);
static uint16_t model_project(uint16_t rom_at);
static uint16_t model_project_rest(void);
static uint16_t model_sprite(uint16_t rom_at);
static uint16_t model_sprite_colour(uint16_t rom_at);
static uint16_t model_faces(uint16_t rom_at);
static uint16_t model_facing(uint16_t rom_at);
static void model_draw(uint16_t model_flags);

/*
 * @routine 01:8561 FxModelDraw
 * Draws a 3D model: the object's turn, light and point scale set up, then the model's commands run from ROM
 * ($0016, bank $001C) until they return, then its faces drawn. A zero $01B4 draws it with the model flags $8000
 * (01:8584); otherwise the flags keep their bit 12 and get bit 13 (01:8576).
 */
void FxModelDraw(void)
{
    if ((fx_work.model_1b4 & 0xFF) == 0)
        model_draw(0x8000);
    else
        model_draw((uint16_t)((fx_work.model_flags & 0x1000) | 0x2000));
}

/* the byte at a place in the model's bank */
static uint8_t model_byte(uint16_t at) { return fx_rom_read(fxs.rombr, at); }
static uint16_t model_word(uint16_t at) { return fx_rom_word_in(fxs.rombr, at); }

/* a model flag ($07C6 + its number): its bit 7 */
static int model_flag(uint8_t n) { return (fx_ldb((uint16_t)(0x07C6 + n)) & 0x80) != 0; }

/* The sub-lists a model's commands queue to run after its main list ($0788 on, $0056 the next free word) */
static void model_queue(uint16_t at)
{
    fx_stw(fx_work.model_return, at);
    fx_work.model_return = (uint16_t)(fx_work.model_return + 2);
}

/* Commands $58 and $3C: the list that follows runs; then each sub-list it queued (commands $60, $44, $28), in turn,
   until the queue's end; then the faces are drawn and the list returns (01:8D4D, 01:8E7D, 01:9243) */
static void model_list_with_queue(uint16_t at)
{
    uint16_t next;

    fx_work.model_return = 0x0788;
    model_run(at);
    fx_stw(fx_work.model_return, 0);
    fx_work.model_return = 0x0788;
    for (;;) {
        next = fx_ldw(fx_work.model_return);
        fx_work.model_return = (uint16_t)(fx_work.model_return + 2);
        if (next == 0)
            break;
        model_run(next);
    }
}

/* Command $10: n sub-lists run back to front. The depths of the n points the following bytes name ($0344 + 6 each)
   go to $07B0 on; then n times the deepest left is marked done ($8000) and its list (an address in the table after
   the bytes) runs (01:8EA7) */
static void model_depth_sort(uint16_t at)
{
    uint16_t n = model_byte(at), i, deepest, pick = 0, slot;

    fx_work.model_150 = (uint16_t)(at + 1 + n - 0x07B0);
    fx_work.model_14e = n;
    fx_work.model_148 = n;
    for (i = 0; i < n; i++)
        fx_stw((uint16_t)(0x07B0 + 2 * i), fx_ldw((uint16_t)(0x0344 + 6 * model_byte((uint16_t)(at + 1 + i)))));
    do {
        deepest = 0x8000;
        for (i = 0; i < fx_work.model_148; i++) {
            slot = (uint16_t)(0x07B0 + 2 * i);
            if ((int16_t)fx_ldw(slot) >= (int16_t)deepest) {
                deepest = fx_ldw(slot);
                pick = slot;
            }
        }
        fx_stw(pick, 0x8000);
        model_run(model_word((uint16_t)(fx_work.model_150 + pick)));
        fx_work.model_14e = (uint16_t)(fx_work.model_14e - 1);
    } while (fx_work.model_14e != 0);
}

/*
 * The model interpreter (01:8000's command table): runs the commands from at until one returns from the list. A
 * command is a byte (0, 4 ... $64) and its operands:
 *   $00  the faces queued so far drawn, then return
 *   $04 $08 $34 $38 $4C  points (model_points_*)        $0C  the points projected
 *   $10  sub-lists back to front by depth               $14  faces        $30  facing tests
 *   $18 $24 $2C $40 $48 $64  return
 *   $1C  one of n lists by the model frame ($0044)       $20  jump by the word that follows
 *   $28  a list run if a flag is set, else passed by its length; set, the place it names is queued
 *   $3C $58  a list and its queued sub-lists, then the faces drawn, then return
 *   $44  a place queued, then return                    $5C  two lists, in an order a flag picks
 *   $50  a sprite      $54  a sprite if a flag is set   $60  the place after it queued, and a jump
 */
static void model_run(uint16_t at)
{
    uint16_t p, phase, n;
    uint8_t command;

    for (;;) {
        command = model_byte(at);
        p = (uint16_t)(at + 1);                 /* the command's operands */
        switch (command) {
        case 0x00:
            fx_face_model_done();               /* its faces seen from behind, before its queue is drawn (fx_face.c) */
            FxDrawList(0, 0, 0);
            return;
        case 0x18: case 0x24: case 0x2C: case 0x40: case 0x48: case 0x64:
            return;
        case 0x04: at = model_points(p, 1, 0); break;
        case 0x08: case 0x4C: at = model_points(p, 0, 0); break;
        case 0x34: at = model_points(p, 0, 1); break;
        case 0x38: at = model_points(p, 1, 1); break;
        case 0x0C: at = model_project(p); break;
        case 0x14: at = model_faces(p); break;
        case 0x30: at = model_facing(p); break;
        case 0x50: at = model_sprite(p); break;
        case 0x54:
            at = model_flag(model_byte(p)) ? model_sprite((uint16_t)(p + 1)) : (uint16_t)(p + 4);
            break;
        case 0x10:
            model_depth_sort(p);
            fx_face_model_done();
            FxDrawList(0, 0, 0);
            return;
        case 0x1C:                              /* one of n lists, by the frame: their jumps follow the count */
            n = model_byte(p);
            phase = fx_work.part_word & 0x3F;
            while (phase >= n)
                phase = (uint16_t)(phase - n);
            p = (uint16_t)(p + 1 + 2 * phase);
            at = (uint16_t)(p + 1 + model_word(p));
            break;
        case 0x20:
            at = (uint16_t)(p + 1 + model_word(p));
            break;
        case 0x28:                              /* set: the flag, the queued place's offset, a length, the list;
                                                   clear: the flag, a byte, the length of what is passed */
            if (model_flag(model_byte(p))) {
                model_run((uint16_t)(p + 4));
                model_queue((uint16_t)(p + 2 + model_word((uint16_t)(p + 1))));
                n = model_byte((uint16_t)(p + 3));
                if (n == 0)
                    return;
                at = (uint16_t)(p + 3 + n);
            } else {
                n = model_byte((uint16_t)(p + 2));
                if (n != 0)
                    model_run((uint16_t)(p + 2 + n));
                at = (uint16_t)(p + 3);
            }
            break;
        case 0x3C: case 0x58:
            model_list_with_queue(p);
            fx_face_model_done();
            FxDrawList(0, 0, 0);
            return;
        case 0x44:
            model_queue((uint16_t)(p + 1 + model_word(p)));
            return;
        case 0x5C:                              /* the flag, then two lists by their offsets */
            if (model_flag(model_byte(p))) {
                model_run((uint16_t)(p + 4 + model_word((uint16_t)(p + 3))));
                model_run((uint16_t)(p + 2 + model_word((uint16_t)(p + 1))));
            } else {
                model_run((uint16_t)(p + 2 + model_word((uint16_t)(p + 1))));
                model_run((uint16_t)(p + 4 + model_word((uint16_t)(p + 3))));
            }
            at = (uint16_t)(p + 5);
            break;
        case 0x60:
            model_queue((uint16_t)(p + 2));
            at = (uint16_t)(p + 1 + model_word(p));
            break;
        default:
            fx_bad_dispatch(command);
        }
        if (at == MODEL_RETURNED)
            return;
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
    uint16_t at = 0;                 /* the place in the cartridge being read */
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
    uint16_t rom_at_2;
    uint16_t model_1b6;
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
    uint16_t lod_rom_ptr_1;
    uint16_t lod_rom_ptr_2;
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
    uint16_t model_rom_bank;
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
    uint16_t lod_rom_ptr_far_1;
    uint16_t lod_rom_ptr_far_2;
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
    fx_romb(3);
    fx_work.list_end = 0x08AA;
    fx_romb(3);
    rom_at = fx_work.course_models;
    at = rom_at;
    model_1b6 = fx_work.model_1b6;
    model_index = (uint16_t)(model_1b6 & 0xFF);
    if (model_index == 0) {
    } else {
        model_index_minus_one = (uint16_t)(model_index - 1);
        rom_at = (uint16_t)(FX_COURSE_MODEL_LIMITS + 4 * model_index_minus_one);
        at = rom_at;
    }
    lod_mode_flags = fx_work.not_menu;
    if ((uint16_t)(lod_mode_flags & 0xFF) == 0) {
        lod_bias = fx_far_depth(fx_work.turned[2]);     /* a far object's tier by its true depth (fx_far.c) */
        lod_near_limit = (uint16_t)((0 & 0xFF) | fx_rom_read(fxs.rombr, at) << 8);
        lod_rom_ptr_1 = (uint16_t)(rom_at + 1);
        at = lod_rom_ptr_1;
        if (!((uint16_t)(lod_near_limit + lod_bias) & 0x8000)) {
            lod_mid_limit = (uint16_t)((0 & 0xFF) | fx_rom_read(fxs.rombr, at) << 8);
            lod_rom_ptr_2 = (uint16_t)(lod_rom_ptr_1 + 1);
            at = lod_rom_ptr_2;
            if (!((uint16_t)(lod_mid_limit + lod_bias) & 0x8000)) {
                lod_far_limit = (uint16_t)((0 & 0xFF) | fx_rom_read(fxs.rombr, at) << 8);
                at = (uint16_t)(lod_rom_ptr_2 + 1);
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
        lod_near_limit_far = (uint16_t)((0 & 0xFF) | fx_rom_read(fxs.rombr, at) << 8);
        lod_rom_ptr_far_1 = (uint16_t)(rom_at + 1);
        at = lod_rom_ptr_far_1;
        if (!((uint16_t)(lod_near_limit_far + lod_bias_far) & 0x8000)) {
            lod_mid_limit_far = (uint16_t)((0 & 0xFF) | fx_rom_read(fxs.rombr, at) << 8);
            lod_rom_ptr_far_2 = (uint16_t)(lod_rom_ptr_far_1 + 1);
            at = lod_rom_ptr_far_2;
            if (!((uint16_t)(lod_mid_limit_far + lod_bias_far) & 0x8000)) {
                lod_far_limit_far = (uint16_t)((0 & 0xFF) | fx_rom_read(fxs.rombr, at) << 8);
                at = (uint16_t)(lod_rom_ptr_far_2 + 1);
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
        packed_low_0 = (uint8_t)(fx_work.view_matrix[0] >> 8);
        packed_src_1 = (uint16_t)(0 + 0x0135);
        packed_high_0 = fx_ldb(packed_src_1);
        fx_work.matrix_packed[0] = ((uint16_t)(packed_high_0 << 8 | packed_high_0 >> 8) | packed_low_0);
        packed_src_2 = (uint16_t)(packed_src_1 + 2);
        packed_low_1 = fx_ldb(packed_src_2);
        packed_src_3 = (uint16_t)(packed_src_2 + 2);
        packed_high_1 = fx_ldb(packed_src_3);
        fx_work.matrix_packed[1] = ((uint16_t)(packed_high_1 << 8 | packed_high_1 >> 8) | packed_low_1);
        packed_src_4 = (uint16_t)(packed_src_3 + 2);
        packed_low_2 = fx_ldb(packed_src_4);
        packed_src_5 = (uint16_t)(packed_src_4 + 2);
        packed_high_2 = fx_ldb(packed_src_5);
        fx_work.matrix_packed[2] = ((uint16_t)(packed_high_2 << 8 | packed_high_2 >> 8) | packed_low_2);
        packed_src_6 = (uint16_t)(packed_src_5 + 2);
        packed_low_3 = fx_ldb(packed_src_6);
        packed_src_7 = (uint16_t)(packed_src_6 + 2);
        packed_high_3 = fx_ldb(packed_src_7);
        fx_work.matrix_packed[3] = ((uint16_t)(packed_high_3 << 8 | packed_high_3 >> 8) | packed_low_3);
        matrix_packed_4 = fx_ldb((uint16_t)(packed_src_7 + 2));
        fx_work.matrix_packed[4] = matrix_packed_4;
    }
    fx_work.points_total = 0;
    fx_work.points_out = 0x0340;
    model_rom_bank = fx_work.model_bank;
    fx_romb(model_rom_bank);
    rom_at_2 = fx_work.geometry;
    at = rom_at_2;
    fx_work.model_at = rom_at_2;
    model_run(rom_at_2);
    /* where the model's last return comes back to (01:9243): its faces drawn */
    fx_face_model_done();
    FxDrawList(0, 0, 0);
}








/*
 * The model's point lists (commands $04, $08, $34, $38 and $4C): a count byte, then that many points, of three
 * signed words or (commands $04 and $38) three signed bytes scaled by $0030. Each is turned into the view and
 * written as x, y, z words at $001E on; the mirrored lists ($34, $38) write each point and then its mirror in x.
 * $0144 counts the points written.
 */
typedef struct { int16_t x, y, z; } FxModelPoint;

static unsigned model_point_count(uint16_t list) { return model_byte(list); }

static FxModelPoint model_point_words(uint16_t list, unsigned i)
{
    uint16_t at = (uint16_t)(list + 1 + 6 * i);

    return (FxModelPoint){(int16_t)model_word(at), (int16_t)model_word((uint16_t)(at + 2)),
                          (int16_t)model_word((uint16_t)(at + 4))};
}

static FxModelPoint model_point_bytes(uint16_t list, unsigned i)
{
    uint16_t at = (uint16_t)(list + 1 + 3 * i);

    return (FxModelPoint){(int8_t)model_byte(at), (int8_t)model_byte((uint16_t)(at + 1)),
                          (int8_t)model_byte((uint16_t)(at + 2))};
}

static void model_point_out(uint16_t out, const uint16_t v[3])
{
    fx_stw(out, v[0]);
    fx_stw((uint16_t)(out + 2), v[1]);
    fx_stw((uint16_t)(out + 4), v[2]);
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

/* one list: of words or bytes, mirrored or not; the next command's place back */
static uint16_t model_points(uint16_t list, int bytes, int mirrored)
{
    unsigned n = model_point_count(list), i;
    uint16_t out = fx_work.points_out, v[3], other[3];
    int packed = bytes && ((uint16_t)(fx_work.detail_level - 3) & 0x8000);
    int8_t scale = (int8_t)fx_work.model_scale;
    int c;

    fx_work.points_total = (uint16_t)(fx_work.points_total + (mirrored ? 2 * n : n));
    for (i = 0; i < n; i++) {
        FxModelPoint p = bytes ? model_point_bytes(list, i) : model_point_words(list, i);

        if (packed) {
            fx_face_source(out, p.x * scale, p.y * scale, p.z * scale);   /* the points exactly (fx_face.c) */
            if (mirrored)
                fx_face_source((uint16_t)(out + 6), -p.x * scale, p.y * scale, p.z * scale);
            model_point_packed(p, v, other);
        } else {
            if (bytes)
                p = (FxModelPoint){(int16_t)(p.x * scale), (int16_t)(p.y * scale), (int16_t)(p.z * scale)};
            fx_face_source(out, p.x, p.y, p.z);
            if (mirrored)
                fx_face_source((uint16_t)(out + 6), -p.x, p.y, p.z);
            model_point_view(p, v, other);
            for (c = 0; c < 3; c++)
                other[c] = (uint16_t)(v[c] - other[c] - other[c]);
        }
        model_point_out(out, v);
        out = (uint16_t)(out + 6);
        if (mirrored) {
            model_point_out(out, other);
            out = (uint16_t)(out + 6);
        }
    }
    fx_work.points_out = out;
    return (uint16_t)(list + 1 + (bytes ? 3 : 6) * n);
}


/*
 * @routine 01:8BAA FxModelProject
 * WHAT IT DOES: Command $0C: projects the points written so far
 * (FxProjectVertex, or FxProjectPoint for near ones) for the faces that
 * follow.
 * HOW: Its rest runs at 01:8C79 (FxModelProjectRest).
 * Entry: R10 = stack; R11 = return address; R14 at the command's bytes
 * (bank $001C).
 * Exit: as the code leaves the registers, flags and RAM; R14 and the
 * ROM buffer move as on the Super FX.
 */
static uint16_t model_project(uint16_t rom_at)
{
    uint16_t flags;
    uint16_t view_y;
    uint16_t stack_2;
    uint16_t center_x;
    uint16_t center_y;
    uint16_t outcodes;
    uint16_t rom_at_2;
    uint16_t rom_at_5;
    uint16_t screen_x;
    uint16_t screen_y;
    uint16_t vertex_x;
    uint16_t vertex_y;
    uint16_t vertex_z;
    uint16_t depth_addr;
    uint16_t outcodes_2;
    uint16_t outcodes_3;
    uint16_t outcodes_4;
    uint16_t screen_x_2;
    uint16_t screen_y_2;
    uint16_t vertex_ptr;
    uint16_t view_depth;
    uint16_t outcode_ptr;
    uint16_t points_left;
    uint16_t recip_scale;
    uint16_t cam_offset_x;
    uint16_t cam_offset_y;
    uint16_t cam_offset_z;
    uint16_t next_out_ptr;
    uint16_t outcode_word;
    uint16_t points_total;
    uint16_t screen_max_x;
    uint16_t screen_max_y;
    uint16_t screen_y_ptr;
    uint16_t vertex_x_ptr;
    uint16_t vertex_x_raw;
    uint16_t vertex_y_ptr;
    uint16_t vertex_y_raw;
    uint16_t vertex_z_raw;
    uint16_t clamped_depth;
    uint16_t screen_y_addr;
    uint16_t vertex_y_addr;
    uint16_t vertex_z_addr;
    uint16_t view_offset_x;
    uint16_t view_offset_y;
    uint16_t view_offset_z;
    uint16_t outcode_word_2;
    uint16_t saved_rom_bank;
    uint16_t depth_minus_far;
    uint16_t next_vertex_ptr;
    uint16_t depth_minus_near;
    uint16_t outcode_plus_one;
    uint16_t points_left_next;
    uint16_t saved_rom_bank_end;

    screen_max_x = fx_work.view_right;
    screen_max_y = fx_work.view_bottom;
    center_x = fx_work.view_centre_x;
    center_y = fx_work.view_centre_y;
    cam_offset_x = fx_work.turned[0];
    cam_offset_y = fx_work.turned[1];
    cam_offset_z = fx_work.turned[2];
    points_total = fx_work.points_total;
    stack_2 = 0;
    fx_romb(0x0014);
    fx_work.model_at = rom_at;
    vertex_ptr = 0x0344;
    next_out_ptr = 0x04E4;
    for (;;) {
        vertex_z_raw = fx_ldw(vertex_ptr);
        depth_minus_near = (uint16_t)((uint16_t)(vertex_z_raw + cam_offset_z) - 0x0100);
        view_depth = (uint16_t)(depth_minus_near + 0x0100);
        if (!(depth_minus_near & 0x8000)) {
            depth_minus_far = (uint16_t)(view_depth - 0x43FE);
            clamped_depth = (uint16_t)(depth_minus_far + 0x43FE);
            if (depth_minus_far & 0x8000) {
            } else {
                clamped_depth = 0x43FE;
            }
                        vertex_y_ptr = (uint16_t)(vertex_ptr - 2);
            vertex_y_raw = fx_ldw(vertex_y_ptr);
            view_y = (uint16_t)(vertex_y_raw + cam_offset_y);
            vertex_x_ptr = (uint16_t)(vertex_y_ptr - 2);
            vertex_x_raw = fx_ldw(vertex_x_ptr);
            recip_scale = fx_depth_scale((uint16_t)(clamped_depth >> 1));
            screen_x = (uint16_t)((uint16_t)((uint32_t)((int32_t)(int16_t)(uint16_t)(vertex_x_raw + cam_offset_x) * (int16_t)recip_scale) >> 16) + center_x);
            fx_face_point(next_out_ptr, (uint16_t)(vertex_x_raw + cam_offset_x), view_y, view_depth);
            fx_stw(next_out_ptr, screen_x);
            rom_at_2 = 0;
            if (screen_x & 0x8000) {
                outcode_plus_one = (uint16_t)(rom_at_2 + 1);
                rom_at_2 = (uint16_t)((int8_t)outcode_plus_one * (int8_t)4);
            } else {
                if ((uint16_t)(screen_x - screen_max_x) & 0x8000) {
                } else {
                    rom_at_2 = (uint16_t)(rom_at_2 + 1);
                    outcode_plus_one = (uint16_t)(rom_at_2 + 1);
                    rom_at_2 = (uint16_t)((int8_t)outcode_plus_one * (int8_t)4);
                }
            }
            screen_y_ptr = (uint16_t)(next_out_ptr + 2);
            screen_y = (uint16_t)((uint16_t)((uint32_t)((int32_t)(int16_t)view_y * (int16_t)recip_scale) >> 16) + center_y);
            fx_stw(screen_y_ptr, screen_y);
            if (screen_y & 0x8000) {
                rom_at_2 = (uint16_t)(rom_at_2 + 1);
            } else {
                if ((uint16_t)(screen_y - screen_max_y) & 0x8000) {
                } else {
                    rom_at_2 = (uint16_t)(rom_at_2 + 1);
                    rom_at_2 = (uint16_t)(rom_at_2 + 1);
                }
            }
            outcode_ptr = (uint16_t)(screen_y_ptr + 2);
            outcode_word = ((uint16_t)((0x001F ^ rom_at_2) << 8 | (0x001F ^ rom_at_2) >> 8) | rom_at_2);
            fx_stw(outcode_ptr, outcode_word);
            stack_2 = (outcode_word | stack_2);
            vertex_ptr = (uint16_t)(vertex_x_ptr + 0x000A);
            points_left_next = (uint16_t)(points_total - 1);
            points_total = points_left_next;
            next_out_ptr = (uint16_t)(outcode_ptr + 2);
            if (points_left_next != 0) {
                continue;
            } else {
                break;
            }
        } else {
            next_vertex_ptr = (uint16_t)(vertex_ptr - 4);
            outcodes = stack_2;
            fx_work.outcodes = outcodes;
            view_offset_z = fx_work.turned[2];
            view_offset_x = fx_work.turned[0];
            view_offset_y = fx_work.turned[1];
            for (;;) {
                vertex_x = fx_ldw(next_vertex_ptr);
                vertex_y_addr = (uint16_t)(next_vertex_ptr + 2);
                vertex_y = fx_ldw(vertex_y_addr);
                vertex_z_addr = (uint16_t)(vertex_y_addr + 2);
                vertex_z = fx_ldw(vertex_z_addr);
                next_vertex_ptr = (uint16_t)(vertex_z_addr + 2);
                fx_face_point(next_out_ptr, (uint16_t)(vertex_x + view_offset_x), (uint16_t)(vertex_y + view_offset_y), (uint16_t)(vertex_z + view_offset_z));
                { FxProjectVertexResult r_ = FxProjectVertex((uint16_t)(vertex_x + view_offset_x), (uint16_t)(vertex_y + view_offset_y), view_offset_x, (uint16_t)(vertex_z + view_offset_z), view_offset_z, view_offset_y); outcode_word_2 = r_.outcode_word; screen_x_2 = r_.screen_x; screen_y_2 = r_.screen_y; view_offset_x = r_.exit_aux_a; view_offset_z = r_.exit_aux_c; view_offset_y = r_.exit_aux_b; };
                fx_stw(next_out_ptr, screen_x_2);
                screen_y_addr = (uint16_t)(next_out_ptr + 2);
                fx_stw(screen_y_addr, screen_y_2);
                depth_addr = (uint16_t)(screen_y_addr + 2);
                fx_stw(depth_addr, outcode_word_2);
                next_out_ptr = (uint16_t)(depth_addr + 2);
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
            saved_rom_bank = fx_work.model_bank;
            fx_romb(saved_rom_bank);
            return model_project_rest();
        }
    }
    fx_work.outcodes = stack_2;
    saved_rom_bank_end = fx_work.model_bank;
    fx_romb(saved_rom_bank_end);
    outcodes_3 = fx_work.outcodes;
    if ((outcodes_3 & 0x1F00) == 0x1F00) {
        outcodes_4 = fx_work.outcodes;
        if ((0x001F & outcodes_4) != 0) {
        } else {
            flags = fx_work.model_flags;
            fx_work.model_flags = (flags | 0x4000);
        }
        rom_at_5 = fx_work.points;
        fx_work.model_at = rom_at_5;
        return rom_at_5;                     /* the next command */
    } else {
        return MODEL_RETURNED;
    }
}




/*
 * @routine 01:8C79 FxModelProjectRest
 * WHAT IT DOES: The rest of command $0C's projection: each point's
 * screen position and outcode, then the next command.
 * HOW: Reached by jump from 01:8BFE.
 * Entry: R10 = stack; R11 = return address; R14 at the command's bytes
 * (bank $001C).
 * Exit: as the code leaves the registers, flags and RAM; R14 and the
 * ROM buffer move as on the Super FX.
 */
static uint16_t model_project_rest(void)
{
    uint16_t flags;
    uint16_t outcodes;
    uint16_t rom_at_2;
    uint16_t outcodes_2;

    outcodes = fx_work.outcodes;
    if ((outcodes & 0x1F00) == 0x1F00) {
        outcodes_2 = fx_work.outcodes;
        if ((0x001F & outcodes_2) != 0) {
        } else {
            flags = fx_work.model_flags;
            fx_work.model_flags = (flags | 0x4000);
        }
        rom_at_2 = fx_work.points;
        fx_work.model_at = rom_at_2;
        return rom_at_2;                     /* the next command */
    } else {
        return MODEL_RETURNED;
    }
}






















/*
 * @routine 01:8F18 FxModelSprite
 * WHAT IT DOES: Command $50: a shape at the projected point ($04E4 + 6
 * * the next byte) whose depth, against $002A, sets its size; its
 * colour from FxModelSpriteColour (01:9250) and a LINK to 01:AB11 (not
 * reached in the traces so far).
 * HOW: $00BA-$00D2 set for it; ROMB and R14 back from $001C and $001A.
 * Entry: R10 = stack; R11 = return address; R14 at the command's bytes
 * (bank $001C).
 * Exit: as the code leaves the registers, flags and RAM; R14 and the
 * ROM buffer move as on the Super FX.
 */
static uint16_t model_sprite(uint16_t rom_at)
{
    uint16_t at = rom_at;                 /* the place in the cartridge being read */
    uint16_t ba;
    uint16_t bc;
    uint16_t ce;
    uint16_t next_ptr;
    uint16_t rom_at_2;
    uint16_t tex_mask;
    uint16_t depth_bias;
    uint16_t model_bank;
    uint16_t skip_ptr_1;
    uint16_t skip_ptr_2;
    uint16_t rom_at_out_2;
    uint16_t sprite_depth;
    uint16_t sprite_index;
    uint16_t texture_size;
    uint16_t sprite_offset;
    uint16_t sprite_rec_ptr;
    uint16_t after_flags_ptr;
    uint16_t after_colour_ptr;
    uint16_t sprite_depth_base;

    sprite_index = fx_rom_read(fxs.rombr, at);
    next_ptr = (uint16_t)(rom_at + 1);
    at = next_ptr;
    sprite_offset = (uint16_t)((uint8_t)sprite_index * (uint8_t)6);
    sprite_rec_ptr = (uint16_t)(sprite_offset + 0x04E4);
    ba = fx_ldw(sprite_rec_ptr);
    fx_work.model_ba = ba;
    bc = fx_ldw((uint16_t)(sprite_rec_ptr + 2));
    fx_work.model_bc = bc;
    sprite_depth_base = fx_ldw((uint16_t)(sprite_offset + 0x0344));
    depth_bias = fx_work.turned[2];
    sprite_depth = (uint16_t)(sprite_depth_base + depth_bias);
    fx_work.model_be = sprite_depth;
    if ((uint16_t)(sprite_depth - 0x0020) & 0x8000) {
        skip_ptr_1 = (uint16_t)(next_ptr + 1);
        at = skip_ptr_1;
        skip_ptr_2 = (uint16_t)(skip_ptr_1 + 1);
        return skip_ptr_2;                     /* the next command */
    } else {
        rom_at_out_2 = model_sprite_colour(next_ptr);
        after_colour_ptr = (uint16_t)(rom_at_out_2 + 1);
        after_flags_ptr = (uint16_t)(after_colour_ptr + 1);
        at = after_flags_ptr;
        tex_mask = fx_work.tex_mask;
        texture_size = (uint16_t)((uint16_t)(tex_mask & 0xFF) + 1);
        fx_work.model_c8 = texture_size;
        ce = 0x0100;
        if (!((uint16_t)((uint16_t)(texture_size + texture_size) << 8 | (uint16_t)(texture_size + texture_size) >> 8) & 0x8000)) {
        } else {
            ce = (uint16_t)(ce >> 1);
        }
        fx_work.model_ce = ce;
        fx_work.model_at = after_flags_ptr;
        fx_work.model_d2 = 0;
        model_bank = fx_work.model_bank;
        fx_romb(model_bank);
        rom_at_2 = fx_work.model_at;
        return rom_at_2;                     /* the next command */
    }
}


/*
 * @routine 01:8F7D FxModelMaterial
 * WHAT IT DOES: Sets the face colour (and for textured faces the
 * texture's bank, address and mask) from the face's material word in
 * ROM: a shade from the light ($0106-$010A) for shaded materials.
 * HOW: R2 keeps R14; ROMB $03; the material table at $004A, looked up
 * through $0046 for animated ones; the shade table at $004C; ROMB and
 * R14 back. Returns with JMP R11.
 * Entry: R14 at the face's material word; R11 = return address.
 * Exit: as the code leaves the registers, flags and RAM; R14 and the
 * ROM buffer move as on the Super FX.
 */
uint16_t FxModelMaterial(uint16_t rom_at)
{
    uint16_t at = rom_at;                 /* the place in the cartridge being read */
    uint16_t flags;
    uint16_t mask_ptr;
    uint16_t rom_at_2;
    uint16_t shade_at;
    uint16_t tex_mask;
    uint16_t entry_slot;
    uint16_t mask_index;
    uint16_t jump_offset;
    uint16_t light_level;
    uint16_t shade_class;
    uint16_t shade_index;
    uint16_t shade_table;
    uint16_t normal_x_ptr;
    uint16_t normal_y_ptr;
    uint16_t repeat_count;
    uint16_t entry_slot_x2;
    uint16_t entry_slot_x4;
    uint16_t entry_slot_x8;
    uint16_t face_normal_x;
    uint16_t face_normal_y;
    uint16_t face_normal_z;
    uint16_t light_local_x;
    uint16_t light_local_y;
    uint16_t light_local_z;
    uint16_t masked_repeat;
    uint16_t material_byte;
    uint16_t material_mask;
    uint16_t reject_status;
    uint16_t entry_low_byte;
    uint16_t material_entry;
    uint16_t material_index;
    uint16_t saved_rom_bank;
    uint16_t shade_row_base;
    int is_shaded_color;
    uint16_t shade_entry_ptr;
    uint16_t untextured_flag;
    uint16_t shade_class_next;
    uint16_t restored_rom_bank;
    uint16_t material_table_base;
    uint16_t untextured_flag_dec;

    flags = fx_work.model_flags;
    if ((flags & 0x2000) == 0) {
        material_index = fx_rom_read(fxs.rombr, at);
        fx_romb(3);
        material_table_base = fx_work.material_table;
        rom_at_2 = (uint16_t)((uint16_t)(material_index + material_index) + material_table_base);
        at = rom_at_2;
        for (;;) {
            entry_low_byte = fx_rom_read(fxs.rombr, at);
            material_entry = (uint16_t)((entry_low_byte & 0xFF) | fx_rom_byte((uint16_t)(rom_at_2 + 1)) << 8);
            if (!(material_entry & 0x8000)) {
                material_byte = fx_material_colour((uint8_t)material_entry);
                fx_work.colour = (uint16_t)(material_byte + 0x0800);
                is_shaded_color = 1;
                untextured_flag = 0;
                if (!((uint16_t)(material_entry + material_entry) & 0x8000)) {
                } else {
                    untextured_flag_dec = (uint16_t)(untextured_flag - 1);
                    is_shaded_color = (untextured_flag_dec == 0);
                    untextured_flag = untextured_flag_dec;
                }
                fx_work.face_word = untextured_flag;
                if (is_shaded_color) {
                    shade_class = ((uint16_t)((uint16_t)(material_entry >> 8) + 1) & 0x003F);
                    if (shade_class == 0) {
                        reject_status = (uint16_t)(material_entry & 0xFF);
                        fx_face_material(0, reject_status, 0, 0);
                        fx_color((uint8_t)reject_status);
                        break;
                    } else {
                        shade_class_next = ((uint16_t)(shade_class + 1) & 0x003F);
                        if (shade_class_next != 0) {
                            shade_index = ((uint16_t)(shade_class_next - 2) & 0x003F);
                            shade_table = fx_work.shade_table;
                            shade_entry_ptr = (uint16_t)((uint16_t)(shade_table + shade_index) + shade_index);
                            shade_row_base = fx_rom_word(shade_entry_ptr);
                            saved_rom_bank = fx_work.model_bank;
                            fx_romb(saved_rom_bank);
                            at = rom_at;
                            normal_x_ptr = (uint16_t)(rom_at + 1);
                            face_normal_x = fx_rom_byte(normal_x_ptr);
                            normal_y_ptr = (uint16_t)(normal_x_ptr + 1);
                            light_local_x = fx_work.light_local[0];
                            face_normal_y = fx_rom_byte(normal_y_ptr);
                            light_local_y = fx_work.light_local[1];
                            face_normal_z = fx_rom_byte((uint16_t)(normal_y_ptr + 1));
                            light_local_z = fx_work.light_local[2];
                            light_level = (uint16_t)(int16_t)(int8_t)(uint16_t)((uint16_t)((int16_t)(uint16_t)((int16_t)(uint16_t)((uint16_t)((uint16_t)((int8_t)face_normal_z * (int8_t)light_local_z) + (uint16_t)((int8_t)face_normal_y * (int8_t)light_local_y)) + (uint16_t)((int8_t)face_normal_x * (int8_t)light_local_x)) >> 1) >> 1) >> 8);
                            if (((((uint16_t)(light_level - 6) & 0x8000) != 0) == (((light_level ^ 6) & (light_level ^ (uint16_t)(light_level - 6 - 0)) & 0x8000) != 0))) {
                                if (((((uint16_t)(light_level - 0x0010) & 0x8000) != 0) != (((light_level ^ 0x0010) & (light_level ^ (uint16_t)(light_level - 0x0010 - 0)) & 0x8000) != 0))) {
                                } else {
                                    light_level = 0x000F;
                                }
                            } else {
                                light_level = 6;
                            }
                            fx_face_material(1, shade_index, shade_table, (uint16_t)((uint16_t)((uint16_t)((int8_t)face_normal_z * (int8_t)light_local_z) + (uint16_t)((int8_t)face_normal_y * (int8_t)light_local_y)) + (uint16_t)((int8_t)face_normal_x * (int8_t)light_local_x)));
                            fx_romb(3);
                            reject_status = fx_rom_byte((uint16_t)((uint16_t)(shade_row_base + light_level) - 6));
                            fx_color((uint8_t)reject_status);
                            break;
                        } else {
                            shade_at = fx_work.shade_at;
                            fx_face_material(2, (uint16_t)(material_entry & 0xFF), 0, 0);
                            reject_status = fx_rom_byte((uint16_t)((uint16_t)(material_entry & 0xFF) + shade_at));
                            fx_color((uint8_t)reject_status);
                            break;
                        }
                    }
                } else {
                    if ((0x2000 & material_entry) == 0) {
                    } else {
                        fx_work.colour = (uint16_t)(material_byte + 0x0C00);
                    }
                    fx_work.tex_base = fx_texture((uint8_t)material_entry).base;
                    fx_work.tex_bank = fx_texture((uint8_t)material_entry).bank;
                    mask_index = ((uint16_t)(material_entry >> 8) & 0x001F);
                    mask_ptr = fx_texture_set(mask_index);
                    tex_mask = fx_rom_word(mask_ptr);
                    fx_work.tex_mask = tex_mask;
                    fx_work.uv_at = (uint16_t)(mask_ptr + 2);
                    reject_status = 0xFFFF;
                    break;
                }
                restored_rom_bank = fx_work.model_bank;
                fx_romb(restored_rom_bank);
                at = rom_at;
                return reject_status;
            } else {
                if (!((uint16_t)(material_entry + material_entry) & 0x8000)) {
                    jump_offset = (0x1FFF & material_entry);
                    material_mask = fx_work.material_mask;
                    repeat_count = fx_rom_byte(jump_offset);
                    masked_repeat = (material_mask & (uint16_t)(repeat_count - 1));
                    rom_at_2 = (uint16_t)((uint16_t)((uint16_t)(masked_repeat + masked_repeat) + jump_offset) + 1);
                    at = rom_at_2;
                    continue;
                } else {
                    fx_work.face_word = 0xFFFE;
                    entry_slot = ((uint16_t)(material_entry >> 8) & 0x000F);
                    entry_slot_x2 = (uint16_t)(entry_slot + entry_slot);
                    entry_slot_x4 = (uint16_t)(entry_slot_x2 + entry_slot_x2);
                    entry_slot_x8 = (uint16_t)(entry_slot_x4 + entry_slot_x4);
                    fx_work.colour = (uint16_t)(((uint16_t)((uint16_t)(entry_slot_x8 + entry_slot_x8) << 8 | (uint16_t)(entry_slot_x8 + entry_slot_x8) >> 8) | 8) << 8 | ((uint16_t)((uint16_t)(entry_slot_x8 + entry_slot_x8) << 8 | (uint16_t)(entry_slot_x8 + entry_slot_x8) >> 8) | 8) >> 8);
                    reject_status = 0xFFFE;
                    break;
                }
            }
        }
    } else {
        fx_work.face_word = 0;
        fx_cmode(2);
        reject_status = 9;
    }
    restored_rom_bank = fx_work.model_bank;
    fx_romb(restored_rom_bank);
    at = rom_at;
    return reject_status;
}


/*
 * @routine 01:90CD FxModelFaces
 * Command $14: the faces that follow, each FxModelFace, until a count of $80 or more ($FF returns, the others go on
 * to the next command). A face whose facing flag's bit 7 is clear faces away and is held for its model's closing
 * (a line, c = 2, is always drawn). A face is its points and texels handed to fx_face with its material, which
 * clips and projects it in floats and keeps its shape in order for FxDrawList; the chip's queue, its screen
 * corners and its fixed-point clips are not used. When fx_face has no room for another face, what it holds is drawn
 * first, as the chip drew its queue when it was nearly full. A textured face's texels come from a stream in bank 3
 * ($0088), two bytes a point.
 */
typedef struct {
    uint8_t count;                      /* its points; $80 or more ends the list */
    uint8_t flag;                       /* the index of its facing flag at $07C6 (the byte before is not read) */
    uint16_t material;                  /* the place of its four material bytes (FxModelMaterial) */
    uint16_t points;                    /* the place of its point indices, a byte each */
} FxModelFace;

static FxModelFace model_face(uint16_t at)
{
    return (FxModelFace){model_byte(at), model_byte((uint16_t)(at + 2)), (uint16_t)(at + 3), (uint16_t)(at + 7)};
}

static uint16_t model_faces(uint16_t at)
{
    for (;;) {
        FxModelFace face = model_face(at);
        FxMaterial material;
        uint16_t material_result, uv_at;
        uint8_t point;
        unsigned i;

        if (face.count & 0x80)
            return face.count == 0xFF ? MODEL_RETURNED : (uint16_t)(at + 1);
        fx_work.point_count = face.count;
        if (fx_face_full())
            FxDrawList(0, 0, 0);
        material_result = FxModelMaterial(face.material);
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
        if (face.count != 2 && !model_flag(face.flag))
            fx_face_begin_back(material.textured);   /* held for its model's closing (fx_face.c) */
        else
            fx_face_begin(material.textured);
        for (i = 0; i < face.count; i++) {
            point = model_byte((uint16_t)(face.points + i));
            if (!material.textured) {
                fx_face_vertex(point, 0, 0);
                continue;
            }
            fx_work.model_at = (uint16_t)(face.points + i + 1);
            fx_romb(3);
            uv_at = fx_work.uv_at;
            fx_face_vertex(point, (uint8_t)fx_rom_byte(uv_at), (uint8_t)fx_rom_byte((uint16_t)(uv_at + 1)));
            fx_work.uv_at = (uint16_t)(uv_at + 2);
            fx_romb(fx_work.model_bank);
        }
        fx_face_end(&material);
        at = (uint16_t)(face.points + face.count);
    }
}


/*
 * @routine 01:9250 FxModelSpriteColour
 * WHAT IT DOES: The sprite's colour: as FxModelMaterial for the flat
 * case (not reached in the traces so far).
 * HOW: Shares FxSpriteMaterial's ending (01:939E).
 * Entry: R14 at the sprite's bytes; R11 = return address.
 * Exit: as the code leaves the registers, flags and RAM; R14 and the
 * ROM buffer move as on the Super FX.
 */
static uint16_t model_sprite_colour(uint16_t rom_at)
{
    uint16_t at = rom_at;                 /* the place in the cartridge being read */
    uint16_t flags;
    uint16_t material_index;
    uint16_t saved_rom_bank;

    flags = fx_work.model_flags;
    if ((flags & 0x2000) == 0) {
        material_index = fx_rom_read(fxs.rombr, at);
        return FxSpriteMaterial(material_index, rom_at, 0).rom_at;
    } else {
        if ((flags & 0x1000) != 0) {
            material_index = fx_rom_read(fxs.rombr, at);
            return FxSpriteMaterial(material_index, rom_at, 0).rom_at;
        } else {
            fx_cmode(0);
            fx_color((uint8_t)9);
            fx_work.colour = 0;
            fx_work.face_word = 0;
            saved_rom_bank = fx_work.model_bank;
            fx_romb(saved_rom_bank);
            at = rom_at;
            return rom_at;
        }
    }
}


/*
 * @routine 01:9276 FxSpriteMaterial
 * WHAT IT DOES: Sets the colour of a sprite from its material word: as
 * FxModelMaterial without the textured faces.
 * HOW: R2 keeps R14; ends at 939E: ROMB from $001C, R14 = R2, JMP R11.
 * Entry: R0 = the material index; R11 = return address.
 * Exit: as the code leaves the registers, flags and RAM; R14 and the
 * ROM buffer move as on the Super FX.
 */
FxSpriteMaterialResult FxSpriteMaterial(uint16_t material_index, uint16_t model_stream_ptr, uint16_t sprite_scale_word)
{
    uint16_t at = 0;                 /* the place in the cartridge being read */
    uint16_t flags;
    uint16_t normal_x;
    uint16_t normal_y;
    uint16_t normal_z;
    uint16_t rom_at_2;
    uint16_t shade_at;
    uint16_t tex_mask;
    uint16_t light_level;
    uint16_t shade_table;
    uint16_t color_nibble;
    uint16_t normal_y_ptr;
    uint16_t normal_z_ptr;
    uint16_t indirect_pick;
    uint16_t light_local_x;
    uint16_t light_local_y;
    uint16_t light_local_z;
    uint16_t material_mask;
    uint16_t material_word;
    uint16_t shade_counter;
    uint16_t shade_row_ptr;
    uint16_t indirect_count;
    uint16_t mask_table_ptr;
    uint16_t saved_rom_bank;
    uint16_t color_base_byte;
    uint16_t color_nibble_x2;
    uint16_t color_nibble_x4;
    uint16_t color_nibble_x8;
    uint16_t indirect_offset;
    uint16_t material_lo_byte;
    uint16_t shade_counter_dec;
    uint16_t shade_field_plus1;
    uint16_t shade_field_plus2;
    uint16_t texture_set_index;
    uint16_t material_word_read;
    uint16_t saved_rom_bank_lit;
    int shade_counter_zero;
    uint16_t material_table_base;

    fx_romb(3);
    material_table_base = fx_work.material_table;
    rom_at_2 = (uint16_t)((uint16_t)(material_index + material_index) + material_table_base);
    at = rom_at_2;
    for (;;) {
        material_lo_byte = fx_rom_read(fxs.rombr, at);
        material_word_read = (uint16_t)((material_lo_byte & 0xFF) | fx_rom_byte((uint16_t)(rom_at_2 + 1)) << 8);
        material_word = material_word_read;
        if (!(material_word_read & 0x8000)) {
            color_base_byte = fx_material_colour((uint8_t)material_word);
            fx_work.colour = (uint16_t)(color_base_byte + 0x0800);
            shade_counter_zero = 1;
            shade_counter = 0;
            if (!((uint16_t)(material_word + material_word) & 0x8000)) {
            } else {
                shade_counter_dec = (uint16_t)(shade_counter - 1);
                shade_counter_zero = (shade_counter_dec == 0);
                shade_counter = shade_counter_dec;
            }
            fx_work.face_word = shade_counter;
            if (shade_counter_zero) {
                shade_field_plus1 = ((uint16_t)((uint16_t)(material_word >> 8) + 1) & 0x003F);
                if (shade_field_plus1 != 0) {
                    shade_field_plus2 = ((uint16_t)(shade_field_plus1 + 1) & 0x003F);
                    if (shade_field_plus2 == 0) {
                        shade_at = fx_work.shade_at;
                        fx_color(fx_rom_byte((uint16_t)((uint16_t)(material_word & 0xFF) + shade_at)));
                        break;
                    } else {
                        material_word = ((uint16_t)(shade_field_plus2 - 2) & 0x003F);
                        flags = fx_work.model_flags;
                        if (!((uint16_t)(flags >> 8) >> 7 & 1)) {
                            fx_color((uint8_t)(uint16_t)(material_word & 0xFF));
                            break;
                        } else {
                            shade_table = fx_work.shade_table;
                            shade_row_ptr = (uint16_t)((uint16_t)(shade_table + material_word) + material_word);
                            sprite_scale_word = fx_rom_word(shade_row_ptr);
                            saved_rom_bank_lit = fx_work.model_bank;
                            fx_romb(saved_rom_bank_lit);
                            at = model_stream_ptr;
                            normal_y_ptr = (uint16_t)(model_stream_ptr + 1);
                            normal_x = fx_rom_byte(normal_y_ptr);
                            normal_z_ptr = (uint16_t)(normal_y_ptr + 1);
                            light_local_x = fx_work.light_local[0];
                            normal_y = fx_rom_byte(normal_z_ptr);
                            light_local_y = fx_work.light_local[1];
                            normal_z = fx_rom_byte((uint16_t)(normal_z_ptr + 1));
                            light_local_z = fx_work.light_local[2];
                            light_level = (uint16_t)(int16_t)(int8_t)(uint16_t)((uint16_t)((int16_t)(uint16_t)((int16_t)(uint16_t)((uint16_t)((uint16_t)((int8_t)normal_z * (int8_t)light_local_z) + (uint16_t)((int8_t)normal_y * (int8_t)light_local_y)) + (uint16_t)((int8_t)normal_x * (int8_t)light_local_x)) >> 1) >> 1) >> 8);
                            if (((((uint16_t)(light_level - 6) & 0x8000) != 0) == (((light_level ^ 6) & (light_level ^ (uint16_t)(light_level - 6 - 0)) & 0x8000) != 0))) {
                                if (((((uint16_t)(light_level - 0x0010) & 0x8000) != 0) != (((light_level ^ 0x0010) & (light_level ^ (uint16_t)(light_level - 0x0010 - 0)) & 0x8000) != 0))) {
                                } else {
                                    light_level = 0x000F;
                                }
                            } else {
                                light_level = 6;
                            }
                            fx_romb(3);
                            fx_color(fx_rom_byte((uint16_t)((uint16_t)(sprite_scale_word + light_level) - 6)));
                            break;
                        }
                    }
                } else {
                    fx_color((uint8_t)(uint16_t)(material_word & 0xFF));
                    break;
                }
            } else {
                if ((0x2000 & material_word) == 0) {
                } else {
                    fx_work.colour = (uint16_t)(color_base_byte + 0x0C00);
                }
                fx_work.tex_base = fx_texture((uint8_t)material_word).base;
                fx_work.tex_bank = fx_texture((uint8_t)material_word).bank;
                texture_set_index = ((uint16_t)(material_word >> 8) & 0x001F);
                mask_table_ptr = fx_texture_set(texture_set_index);
                tex_mask = fx_rom_word(mask_table_ptr);
                fx_work.tex_mask = tex_mask;
                fx_work.uv_at = (uint16_t)(mask_table_ptr + 2);
                break;
            }
            saved_rom_bank = fx_work.model_bank;
            fx_romb(saved_rom_bank);
            at = model_stream_ptr;
            return (FxSpriteMaterialResult){model_stream_ptr};
        } else {
            if (!((uint16_t)(material_word + material_word) & 0x8000)) {
                indirect_offset = (0x1FFF & material_word);
                material_mask = fx_work.material_mask;
                indirect_count = fx_rom_byte(indirect_offset);
                indirect_pick = (material_mask & (uint16_t)(indirect_count - 1));
                rom_at_2 = (uint16_t)((uint16_t)((uint16_t)(indirect_pick + indirect_pick) + indirect_offset) + 1);
                at = rom_at_2;
                continue;
            } else {
                fx_work.face_word = 0xFFFE;
                color_nibble = ((uint16_t)(material_word >> 8) & 0x000F);
                color_nibble_x2 = (uint16_t)(color_nibble + color_nibble);
                color_nibble_x4 = (uint16_t)(color_nibble_x2 + color_nibble_x2);
                color_nibble_x8 = (uint16_t)(color_nibble_x4 + color_nibble_x4);
                fx_work.colour = (uint16_t)(((uint16_t)((uint16_t)(color_nibble_x8 + color_nibble_x8) << 8 | (uint16_t)(color_nibble_x8 + color_nibble_x8) >> 8) | 8) << 8 | ((uint16_t)((uint16_t)(color_nibble_x8 + color_nibble_x8) << 8 | (uint16_t)(color_nibble_x8 + color_nibble_x8) >> 8) | 8) >> 8);
                break;
            }
        }
    }
    saved_rom_bank = fx_work.model_bank;
    fx_romb(saved_rom_bank);
    at = model_stream_ptr;
    return (FxSpriteMaterialResult){model_stream_ptr};
}


/*
 * @routine 01:93A7 FxModelFacing
 * Command $30: a count byte, then that many triangles of three point indices. Each triangle's facing flag goes to
 * $07C6 on: the sign of its turn on the screen, from its projected points at $04E4 (x, y words and a clip byte, six
 * bytes a point), XORed with the three clip bytes times 8. With bit 14 of $0054 set the indices are unsigned and the
 * points' low bytes alone are used, without the clip bytes. fx_face_facing gives the flag from the points as fx_face
 * projected them, the chip's for a point it did not keep.
 */
static uint16_t model_facing(uint16_t list)
{
    unsigned n = model_byte(list), i, k;
    int bytes = (fx_work.model_flags & 0x4000) != 0;

    for (i = 0; i < n; i++) {
        uint16_t point[3], x[3], y[3], clip = 0, turn;
        uint8_t index;
        uint32_t across, down;

        for (k = 0; k < 3; k++) {
            index = model_byte((uint16_t)(list + 1 + 3 * i + k));
            point[k] = (uint16_t)((bytes ? (uint16_t)(index * 6) : (uint16_t)((int8_t)index * 6)) + 0x04E4);
            x[k] = bytes ? fx_ldb(point[k]) : fx_ldw(point[k]);
            y[k] = bytes ? fx_ldb((uint16_t)(point[k] + 2)) : fx_ldw((uint16_t)(point[k] + 2));
            if (!bytes)
                clip ^= fx_ldb((uint16_t)(point[k] + 4));
        }
        across = (uint32_t)((int32_t)(int16_t)(uint16_t)(y[1] - y[0]) * (int16_t)(uint16_t)(x[2] - x[0]));
        down = (uint32_t)((int32_t)(int16_t)(uint16_t)(y[2] - y[0]) * (int16_t)(uint16_t)(x[1] - x[0]));
        turn = (uint16_t)((down - across) >> 16);
        fx_stb((uint16_t)(0x07C6 + i),
               fx_face_facing(point[0], point[1], point[2], (uint8_t)(((clip * 8) & 0xFF) ^ (turn >> 8))));
    }
    return (uint16_t)(list + 1 + 3 * n);
}





