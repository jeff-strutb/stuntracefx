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

static void model_run(uint16_t at, uint16_t *stack);
static uint16_t model_points_full(uint16_t rom_at);
static uint16_t model_points_scaled(uint16_t rom_at);
static uint16_t model_points_bytes(uint16_t rom_at);
static uint16_t model_points_mirrored(uint16_t rom_at);
static uint16_t model_project(uint16_t *stack, uint16_t rom_at);
static uint16_t model_project_rest(void);
static uint16_t model_sprite(uint16_t rom_at);
static uint16_t model_sprite_colour(uint16_t rom_at);
static uint16_t model_faces(uint16_t *stack, uint16_t rom_at);
static uint16_t model_facing(uint16_t rom_at);
static void model_draw(uint16_t model_flags, uint16_t *stack);

/*
 * @routine 01:8561 FxModelDraw
 * Draws a 3D model: the object's turn, light and point scale set up, then the model's commands run from ROM
 * ($0016, bank $001C) until they return, then its faces drawn. A zero $01B4 draws it with the model flags $8000
 * (01:8584); otherwise the flags keep their bit 12 and get bit 13 (01:8576).
 */
void FxModelDraw(uint16_t *stack)
{
    if ((fx_work.model_1b4 & 0xFF) == 0)
        model_draw(0x8000, stack);
    else
        model_draw((uint16_t)((fx_work.model_flags & 0x1000) | 0x2000), stack);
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
static void model_list_with_queue(uint16_t at, uint16_t *stack)
{
    uint16_t next;

    fx_work.model_return = 0x0788;
    model_run(at, stack);
    fx_stw(fx_work.model_return, 0);
    fx_work.model_return = 0x0788;
    for (;;) {
        next = fx_ldw(fx_work.model_return);
        fx_work.model_return = (uint16_t)(fx_work.model_return + 2);
        if (next == 0)
            break;
        model_run(next, stack);
    }
}

/* Command $10: n sub-lists run back to front. The depths of the n points the following bytes name ($0344 + 6 each)
   go to $07B0 on; then n times the deepest left is marked done ($8000) and its list (an address in the table after
   the bytes) runs (01:8EA7) */
static void model_depth_sort(uint16_t at, uint16_t *stack)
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
        model_run(model_word((uint16_t)(fx_work.model_150 + pick)), stack);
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
static void model_run(uint16_t at, uint16_t *stack)
{
    uint16_t p, phase, n;
    uint8_t command;

    for (;;) {
        command = model_byte(at);
        p = (uint16_t)(at + 1);                 /* the command's operands */
        switch (command) {
        case 0x00:
            fx_face_model_done();               /* its faces seen from behind, before its queue is drawn (fx_face.c) */
            FxDrawList(0, 0, stack, 0);
            return;
        case 0x18: case 0x24: case 0x2C: case 0x40: case 0x48: case 0x64:
            return;
        case 0x04: at = model_points_bytes(p); break;
        case 0x08: case 0x4C: at = model_points_full(p); break;
        case 0x34: at = model_points_scaled(p); break;
        case 0x38: at = model_points_mirrored(p); break;
        case 0x0C: at = model_project(stack, p); break;
        case 0x14: at = model_faces(stack, p); break;
        case 0x30: at = model_facing(p); break;
        case 0x50: at = model_sprite(p); break;
        case 0x54:
            at = model_flag(model_byte(p)) ? model_sprite((uint16_t)(p + 1)) : (uint16_t)(p + 4);
            break;
        case 0x10:
            model_depth_sort(p, stack);
            fx_face_model_done();
            FxDrawList(0, 0, stack, 0);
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
                model_run((uint16_t)(p + 4), stack);
                model_queue((uint16_t)(p + 2 + model_word((uint16_t)(p + 1))));
                n = model_byte((uint16_t)(p + 3));
                if (n == 0)
                    return;
                at = (uint16_t)(p + 3 + n);
            } else {
                n = model_byte((uint16_t)(p + 2));
                if (n != 0)
                    model_run((uint16_t)(p + 2 + n), stack);
                at = (uint16_t)(p + 3);
            }
            break;
        case 0x3C: case 0x58:
            model_list_with_queue(p, stack);
            fx_face_model_done();
            FxDrawList(0, 0, stack, 0);
            return;
        case 0x44:
            model_queue((uint16_t)(p + 1 + model_word(p)));
            return;
        case 0x5C:                              /* the flag, then two lists by their offsets */
            if (model_flag(model_byte(p))) {
                model_run((uint16_t)(p + 4 + model_word((uint16_t)(p + 3))), stack);
                model_run((uint16_t)(p + 2 + model_word((uint16_t)(p + 1))), stack);
            } else {
                model_run((uint16_t)(p + 2 + model_word((uint16_t)(p + 1))), stack);
                model_run((uint16_t)(p + 4 + model_word((uint16_t)(p + 3))), stack);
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
static void model_draw(uint16_t model_flags, uint16_t *stack)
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
                    FxMatrixFromAngles01(0x0116);
                    FxMatrixTranspose(0x0116);
                    flags = fx_work.model_flags;
                    if ((flags & 0x2000) == 0) {
                        FxMatrixApplyVectors(0x0132, 0x8778);
                    } else {
                        fx_work.vectors[1] = 0;
                        fx_work.vectors[4] = 0;
                        fx_work.vectors[7] = 0;
                        FxMatrixApplyVectors(0x0132, 0x876C);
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
                FxMatrixFromAngles01(0x0116);
                FxMatrixTranspose(0x0116);
                flags = fx_work.model_flags;
                if ((flags & 0x2000) == 0) {
                    FxMatrixApplyVectors(0x0132, 0x8778);
                } else {
                    fx_work.vectors[1] = 0;
                    fx_work.vectors[4] = 0;
                    fx_work.vectors[7] = 0;
                    FxMatrixApplyVectors(0x0132, 0x876C);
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
        FxMatrixFromAngles01(0x0116);
        FxMatrixTranspose(0x0116);
        flags = fx_work.model_flags;
        if ((flags & 0x2000) == 0) {
            FxMatrixApplyVectors(0x0132, 0x8778);
        } else {
            fx_work.vectors[1] = 0;
            fx_work.vectors[4] = 0;
            fx_work.vectors[7] = 0;
            FxMatrixApplyVectors(0x0132, 0x876C);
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
    model_run(rom_at_2, stack);
    /* where the model's last return comes back to (01:9243): its faces drawn */
    fx_face_model_done();
    FxDrawList(0, 0, stack, 0);
    fx_unspill(stack);
}








/*
 * @routine 01:886C FxModelPointsFull
 * WHAT IT DOES: Commands $08 and $4C: n points (the next byte) turned
 * by the view matrix ($0132-$0142, held in R10, R11, R13, R4, R7, R8
 * and two RAM words) into x, y, z words at $001E (not reached in the
 * traces so far).
 * HOW: R10 kept at $0012 while it holds a matrix element; a count of
 * DEC R12; $0144 counts the points.
 * Entry: R10 = stack; R11 = return address; R14 at the command's bytes
 * (bank $001C).
 * Exit: as the code leaves the registers, flags and RAM; R14 and the
 * ROM buffer move as on the Super FX.
 */
static uint16_t model_points_full(uint16_t rom_at)
{
    uint16_t at = rom_at;                 /* the place in the cartridge being read */
    uint16_t count;
    uint16_t model_x;
    uint16_t model_y;
    uint16_t model_z;
    uint16_t rom_at_2;
    uint16_t model_x_lo;
    uint16_t points_left;
    uint16_t points_total;
    uint32_t prod_x_view0;
    uint32_t prod_x_view1;
    uint32_t prod_x_view2;
    uint32_t prod_y_view3;
    uint32_t prod_y_view4;
    uint32_t prod_y_view5;
    uint32_t prod_z_view6;
    uint32_t prod_z_view7;
    uint32_t prod_z_view8;
    uint16_t rom_ptr_x_hi;
    uint16_t rom_ptr_y_hi;
    uint16_t rom_ptr_y_lo;
    uint16_t rom_ptr_z_hi;
    uint16_t rom_ptr_z_lo;
    uint16_t out_point_ptr;
    uint16_t view_matrix_0;
    uint16_t view_matrix_1;
    uint16_t view_matrix_2;
    uint16_t view_matrix_3;
    uint16_t view_matrix_4;
    uint16_t view_matrix_5;
    uint16_t view_matrix_6;
    uint16_t view_matrix_7;
    uint16_t view_matrix_8;
    uint16_t out_ptr_view_y;
    uint16_t out_ptr_view_z;

    count = fx_rom_read(fxs.rombr, at);
    rom_at_2 = (uint16_t)(rom_at + 1);
    at = rom_at_2;
    points_total = fx_work.points_total;
    fx_work.points_total = (uint16_t)(points_total + count);
    out_point_ptr = fx_work.points_out;
    view_matrix_0 = fx_work.view_matrix[0];
    view_matrix_3 = fx_work.view_matrix[3];
    view_matrix_6 = fx_work.view_matrix[6];
    view_matrix_1 = fx_work.view_matrix[1];
    view_matrix_4 = fx_work.view_matrix[4];
    view_matrix_7 = fx_work.view_matrix[7];
    for (;;) {
        model_x_lo = fx_rom_read(fxs.rombr, at);
        rom_ptr_x_hi = (uint16_t)(rom_at_2 + 1);
        model_x = (uint16_t)((model_x_lo & 0xFF) | fx_rom_byte(rom_ptr_x_hi) << 8);
        rom_ptr_y_lo = (uint16_t)(rom_ptr_x_hi + 1);
        rom_ptr_y_hi = (uint16_t)(rom_ptr_y_lo + 1);
        model_y = fx_rom_word(rom_ptr_y_lo);
        rom_ptr_z_lo = (uint16_t)(rom_ptr_y_hi + 1);
        rom_ptr_z_hi = (uint16_t)(rom_ptr_z_lo + 1);
        model_z = fx_rom_word(rom_ptr_z_lo);
        rom_at_2 = (uint16_t)(rom_ptr_z_hi + 1);
        at = rom_at_2;
        fx_face_source(out_point_ptr, (int16_t)model_x, (int16_t)model_y, (int16_t)model_z);   /* exactly (fx_face.c) */
        prod_x_view0 = (uint32_t)((int32_t)(int16_t)model_x * (int16_t)view_matrix_0);
        prod_y_view3 = (uint32_t)((int32_t)(int16_t)model_y * (int16_t)view_matrix_3);
        prod_z_view6 = (uint32_t)((int32_t)(int16_t)model_z * (int16_t)view_matrix_6);
        fx_stw(out_point_ptr, (uint16_t)((uint16_t)((uint16_t)((uint16_t)(prod_z_view6 >> 16) << 1 | (int)(prod_z_view6 >> 15 & 1)) + (uint16_t)((uint16_t)(prod_x_view0 >> 16) << 1 | (int)(prod_x_view0 >> 15 & 1))) + (uint16_t)((uint16_t)(prod_y_view3 >> 16) << 1 | (int)(prod_y_view3 >> 15 & 1))));
        out_ptr_view_y = (uint16_t)(out_point_ptr + 2);
        prod_x_view1 = (uint32_t)((int32_t)(int16_t)model_x * (int16_t)view_matrix_1);
        prod_y_view4 = (uint32_t)((int32_t)(int16_t)model_y * (int16_t)view_matrix_4);
        prod_z_view7 = (uint32_t)((int32_t)(int16_t)model_z * (int16_t)view_matrix_7);
        fx_stw(out_ptr_view_y, (uint16_t)((uint16_t)((uint16_t)((uint16_t)(prod_z_view7 >> 16) << 1 | (int)(prod_z_view7 >> 15 & 1)) + (uint16_t)((uint16_t)(prod_x_view1 >> 16) << 1 | (int)(prod_x_view1 >> 15 & 1))) + (uint16_t)((uint16_t)(prod_y_view4 >> 16) << 1 | (int)(prod_y_view4 >> 15 & 1))));
        out_ptr_view_z = (uint16_t)(out_ptr_view_y + 2);
        view_matrix_2 = fx_work.view_matrix[2];
        prod_x_view2 = (uint32_t)((int32_t)(int16_t)model_x * (int16_t)view_matrix_2);
        view_matrix_5 = fx_work.view_matrix[5];
        prod_y_view5 = (uint32_t)((int32_t)(int16_t)model_y * (int16_t)view_matrix_5);
        view_matrix_8 = fx_work.view_matrix[8];
        prod_z_view8 = (uint32_t)((int32_t)(int16_t)model_z * (int16_t)view_matrix_8);
        fx_stw(out_ptr_view_z, (uint16_t)((uint16_t)((uint16_t)((uint16_t)(prod_z_view8 >> 16) << 1 | (int)(prod_z_view8 >> 15 & 1)) + (uint16_t)((uint16_t)(prod_x_view2 >> 16) << 1 | (int)(prod_x_view2 >> 15 & 1))) + (uint16_t)((uint16_t)(prod_y_view5 >> 16) << 1 | (int)(prod_y_view5 >> 15 & 1))));
        points_left = (uint16_t)(count - 1);
        count = points_left;
        out_point_ptr = (uint16_t)(out_ptr_view_z + 2);
        if (points_left != 0) {
            continue;
        } else {
            break;
        }
    }
    fx_work.points_out = out_point_ptr;
    return rom_at_2;                     /* the next command */
}


/*
 * @routine 01:88F3 FxModelPointsScaled
 * WHAT IT DOES: Command $34: n points of three words (GETB, GETBH),
 * each turned by the view matrix (FMULT, ROL) and written twice at
 * $001E: as given and with x negated (the x term subtracted twice);
 * $0144 counts 2n (not reached in the traces so far).
 * HOW: As FxModelPointsFull, with FMULT and ROL by the matrix
 * registers.
 * Entry: R10 = stack; R11 = return address; R14 at the command's bytes
 * (bank $001C).
 * Exit: as the code leaves the registers, flags and RAM; R14 and the
 * ROM buffer move as on the Super FX.
 */
static uint16_t model_points_scaled(uint16_t rom_at)
{
    uint16_t at = rom_at;                 /* the place in the cartridge being read */
    uint16_t count;
    uint16_t view_x;
    uint16_t view_y;
    uint16_t view_z;
    uint16_t out_ptr;
    uint16_t point_x;
    uint16_t point_y;
    uint16_t point_z;
    uint16_t rom_at_2;
    uint16_t out_y_ptr;
    uint16_t out_z_ptr;
    uint16_t point_x_low;
    uint16_t mirror_x_ptr;
    uint16_t mirror_y_ptr;
    uint16_t mirror_z_ptr;
    uint16_t points_total;
    uint32_t x_by_m0_prod;
    uint16_t x_by_m0_term;
    uint32_t x_by_m1_prod;
    uint16_t x_by_m1_term;
    uint32_t x_by_m2_prod;
    uint16_t x_by_m2_term;
    uint32_t y_by_m3_prod;
    uint32_t y_by_m4_prod;
    uint32_t y_by_m5_prod;
    uint32_t z_by_m6_prod;
    uint32_t z_by_m7_prod;
    uint32_t z_by_m8_prod;
    uint16_t rom_ptr_y_low;
    uint16_t rom_ptr_z_low;
    uint16_t view_matrix_0;
    uint16_t view_matrix_1;
    uint16_t view_matrix_2;
    uint16_t view_matrix_3;
    uint16_t view_matrix_4;
    uint16_t view_matrix_5;
    uint16_t view_matrix_6;
    uint16_t view_matrix_7;
    uint16_t view_matrix_8;
    uint16_t rom_ptr_x_high;
    uint16_t rom_ptr_y_high;
    uint16_t rom_ptr_z_high;

    count = fx_rom_read(fxs.rombr, at);
    rom_at_2 = (uint16_t)(rom_at + 1);
    at = rom_at_2;
    points_total = fx_work.points_total;
    fx_work.points_total = (uint16_t)((uint16_t)(points_total + count) + count);
    out_ptr = fx_work.points_out;
    for (;;) {
        point_x_low = fx_rom_read(fxs.rombr, at);
        rom_ptr_x_high = (uint16_t)(rom_at_2 + 1);
        point_x = (uint16_t)((point_x_low & 0xFF) | fx_rom_byte(rom_ptr_x_high) << 8);
        rom_ptr_y_low = (uint16_t)(rom_ptr_x_high + 1);
        rom_ptr_y_high = (uint16_t)(rom_ptr_y_low + 1);
        point_y = fx_rom_word(rom_ptr_y_low);
        rom_ptr_z_low = (uint16_t)(rom_ptr_y_high + 1);
        rom_ptr_z_high = (uint16_t)(rom_ptr_z_low + 1);
        point_z = fx_rom_word(rom_ptr_z_low);
        rom_at_2 = (uint16_t)(rom_ptr_z_high + 1);
        at = rom_at_2;
        fx_face_source(out_ptr, (int16_t)point_x, (int16_t)point_y, (int16_t)point_z);   /* the point and its mirror exactly (fx_face.c) */
        fx_face_source((uint16_t)(out_ptr + 6), -(int16_t)point_x, (int16_t)point_y, (int16_t)point_z);
        view_matrix_0 = fx_work.view_matrix[0];
        x_by_m0_prod = (uint32_t)((int32_t)(int16_t)point_x * (int16_t)view_matrix_0);
        x_by_m0_term = (uint16_t)((uint16_t)(x_by_m0_prod >> 16) << 1 | (int)(x_by_m0_prod >> 15 & 1));
        view_matrix_3 = fx_work.view_matrix[3];
        y_by_m3_prod = (uint32_t)((int32_t)(int16_t)point_y * (int16_t)view_matrix_3);
        view_matrix_6 = fx_work.view_matrix[6];
        z_by_m6_prod = (uint32_t)((int32_t)(int16_t)point_z * (int16_t)view_matrix_6);
        view_x = (uint16_t)((uint16_t)((uint16_t)((uint16_t)(z_by_m6_prod >> 16) << 1 | (int)(z_by_m6_prod >> 15 & 1)) + (uint16_t)((uint16_t)(y_by_m3_prod >> 16) << 1 | (int)(y_by_m3_prod >> 15 & 1))) + x_by_m0_term);
        fx_stw(out_ptr, view_x);
        mirror_x_ptr = (uint16_t)(out_ptr + 6);
        fx_stw(mirror_x_ptr, (uint16_t)((uint16_t)(view_x - x_by_m0_term) - x_by_m0_term));
        out_y_ptr = (uint16_t)(mirror_x_ptr - 4);
        view_matrix_1 = fx_work.view_matrix[1];
        x_by_m1_prod = (uint32_t)((int32_t)(int16_t)point_x * (int16_t)view_matrix_1);
        x_by_m1_term = (uint16_t)((uint16_t)(x_by_m1_prod >> 16) << 1 | (int)(x_by_m1_prod >> 15 & 1));
        view_matrix_4 = fx_work.view_matrix[4];
        y_by_m4_prod = (uint32_t)((int32_t)(int16_t)point_y * (int16_t)view_matrix_4);
        view_matrix_7 = fx_work.view_matrix[7];
        z_by_m7_prod = (uint32_t)((int32_t)(int16_t)point_z * (int16_t)view_matrix_7);
        view_y = (uint16_t)((uint16_t)((uint16_t)((uint16_t)(z_by_m7_prod >> 16) << 1 | (int)(z_by_m7_prod >> 15 & 1)) + (uint16_t)((uint16_t)(y_by_m4_prod >> 16) << 1 | (int)(y_by_m4_prod >> 15 & 1))) + x_by_m1_term);
        fx_stw(out_y_ptr, view_y);
        mirror_y_ptr = (uint16_t)(out_y_ptr + 6);
        fx_stw(mirror_y_ptr, (uint16_t)((uint16_t)(view_y - x_by_m1_term) - x_by_m1_term));
        out_z_ptr = (uint16_t)(mirror_y_ptr - 4);
        view_matrix_2 = fx_work.view_matrix[2];
        x_by_m2_prod = (uint32_t)((int32_t)(int16_t)point_x * (int16_t)view_matrix_2);
        x_by_m2_term = (uint16_t)((uint16_t)(x_by_m2_prod >> 16) << 1 | (int)(x_by_m2_prod >> 15 & 1));
        view_matrix_5 = fx_work.view_matrix[5];
        y_by_m5_prod = (uint32_t)((int32_t)(int16_t)point_y * (int16_t)view_matrix_5);
        view_matrix_8 = fx_work.view_matrix[8];
        z_by_m8_prod = (uint32_t)((int32_t)(int16_t)point_z * (int16_t)view_matrix_8);
        view_z = (uint16_t)((uint16_t)((uint16_t)((uint16_t)(z_by_m8_prod >> 16) << 1 | (int)(z_by_m8_prod >> 15 & 1)) + (uint16_t)((uint16_t)(y_by_m5_prod >> 16) << 1 | (int)(y_by_m5_prod >> 15 & 1))) + x_by_m2_term);
        fx_stw(out_z_ptr, view_z);
        mirror_z_ptr = (uint16_t)(out_z_ptr + 6);
        fx_stw(mirror_z_ptr, (uint16_t)((uint16_t)(view_z - x_by_m2_term) - x_by_m2_term));
        out_ptr = (uint16_t)(mirror_z_ptr + 2);
        count = (uint16_t)(count - 1);
        if (count != 0) {
            continue;
        } else {
            break;
        }
    }
    fx_work.points_out = out_ptr;
    return rom_at_2;                     /* the next command */
}


/*
 * @routine 01:8A97 FxModelPoints01
 * WHAT IT DOES: Command $04: n points of three signed bytes each,
 * scaled by $0030 and turned by the packed matrix ($0128-$0130),
 * written as x, y, z words at $001E.
 * HOW: A LOOP of R12 = n; MULT of each byte by the packed matrix bytes;
 * $0144 counts the points; models of fewer than 3 points per $0032 take
 * 01:8982.
 * Entry: R10 = stack; R11 = return address; R14 at the command's bytes
 * (bank $001C).
 * Exit: as the code leaves the registers, flags and RAM; R14 and the
 * ROM buffer move as on the Super FX.
 */
static uint16_t model_points_bytes(uint16_t rom_at)
{
    uint16_t at = rom_at;                 /* the place in the cartridge being read */
    uint16_t count;
    uint16_t count_2;
    uint16_t out_ptr;
    uint16_t point_x;
    uint16_t point_y;
    uint16_t point_z;
    uint16_t rom_at_2;
    uint16_t rom_at_3;
    uint16_t scaled_x;
    uint16_t scaled_y;
    uint16_t scaled_z;
    uint16_t out_y_ptr;
    uint16_t out_z_ptr;
    uint16_t rom_ptr_y;
    uint16_t rom_ptr_z;
    uint32_t x_times_m0;
    uint32_t x_times_m1;
    uint32_t x_times_m2;
    uint32_t y_times_m3;
    uint32_t y_times_m4;
    uint32_t y_times_m5;
    uint32_t z_times_m6;
    uint32_t z_times_m7;
    uint32_t z_times_m8;
    uint16_t model_scale;
    uint16_t points_left;
    uint16_t out_ptr_view;
    uint16_t points_total;
    uint16_t rotated_x_sum;
    uint16_t rotated_y_sum;
    uint16_t rotated_z_sum;
    uint16_t view_matrix_0;
    uint16_t view_matrix_1;
    uint16_t view_matrix_2;
    uint16_t view_matrix_3;
    uint16_t view_matrix_4;
    uint16_t view_matrix_5;
    uint16_t view_matrix_6;
    uint16_t view_matrix_7;
    uint16_t view_matrix_8;
    uint16_t out_y_ptr_view;
    uint16_t out_z_ptr_view;
    uint16_t points_total_2;
    uint16_t rom_ptr_y_view;
    uint16_t rom_ptr_z_view;
    uint16_t matrix_packed_0;
    uint16_t matrix_packed_1;
    uint16_t matrix_packed_2;
    uint16_t matrix_packed_3;
    uint16_t matrix_packed_4;
    uint16_t model_point_mode;
    uint16_t model_scale_view;
    uint16_t point_byte_x_view;
    uint16_t point_byte_y_view;
    uint16_t point_byte_z_view;
    uint16_t scale_with_matrix_byte;

    model_point_mode = fx_work.detail_level;
    if ((uint16_t)(model_point_mode - 3) & 0x8000) {
        out_ptr = fx_work.points_out;
        matrix_packed_0 = fx_work.matrix_packed[0];
        matrix_packed_1 = fx_work.matrix_packed[1];
        matrix_packed_2 = fx_work.matrix_packed[2];
        matrix_packed_3 = fx_work.matrix_packed[3];
        matrix_packed_4 = fx_work.matrix_packed[4];
        model_scale = fx_work.model_scale;
        scale_with_matrix_byte = ((uint16_t)((uint16_t)(matrix_packed_4 & 0xFF) << 8 | (uint16_t)(matrix_packed_4 & 0xFF) >> 8) | model_scale);
        count = fx_rom_read(fxs.rombr, at);
        rom_at_2 = (uint16_t)(rom_at + 1);
        at = rom_at_2;
        points_total = fx_work.points_total;
        fx_work.points_total = (uint16_t)(points_total + count);
        for (;;) {
            point_x = fx_rom_read(fxs.rombr, at);
            rom_ptr_y = (uint16_t)(rom_at_2 + 1);
            point_y = fx_rom_byte(rom_ptr_y);
            rom_ptr_z = (uint16_t)(rom_ptr_y + 1);
            point_z = fx_rom_byte(rom_ptr_z);
            rom_at_2 = (uint16_t)(rom_ptr_z + 1);
            at = rom_at_2;
            fx_face_source(out_ptr, (int8_t)point_x * (int8_t)model_scale, (int8_t)point_y * (int8_t)model_scale,
                           (int8_t)point_z * (int8_t)model_scale);   /* the point exactly (fx_face.c) */
            rotated_x_sum = (uint16_t)((uint16_t)((uint16_t)((int8_t)matrix_packed_3 * (int8_t)point_z) + (uint16_t)((int8_t)(uint16_t)(matrix_packed_1 >> 8) * (int8_t)point_y)) + (uint16_t)((int8_t)matrix_packed_0 * (int8_t)point_x));
            fx_stw(out_ptr, (uint16_t)((int8_t)(uint16_t)((uint16_t)(rotated_x_sum + rotated_x_sum) >> 8) * (int8_t)scale_with_matrix_byte));
            out_y_ptr = (uint16_t)(out_ptr + 2);
            rotated_y_sum = (uint16_t)((uint16_t)((uint16_t)((int8_t)(uint16_t)(matrix_packed_3 >> 8) * (int8_t)point_z) + (uint16_t)((int8_t)matrix_packed_2 * (int8_t)point_y)) + (uint16_t)((int8_t)(uint16_t)(matrix_packed_0 >> 8) * (int8_t)point_x));
            fx_stw(out_y_ptr, (uint16_t)((int8_t)(uint16_t)((uint16_t)(rotated_y_sum + rotated_y_sum) >> 8) * (int8_t)scale_with_matrix_byte));
            out_z_ptr = (uint16_t)(out_y_ptr + 2);
            rotated_z_sum = (uint16_t)((uint16_t)((uint16_t)((int8_t)(uint16_t)(scale_with_matrix_byte >> 8) * (int8_t)point_z) + (uint16_t)((int8_t)(uint16_t)(matrix_packed_2 >> 8) * (int8_t)point_y)) + (uint16_t)((int8_t)matrix_packed_1 * (int8_t)point_x));
            fx_stw(out_z_ptr, (uint16_t)((int8_t)(uint16_t)((uint16_t)(rotated_z_sum + rotated_z_sum) >> 8) * (int8_t)scale_with_matrix_byte));
            count = (uint16_t)(count - 1);
            out_ptr = (uint16_t)(out_z_ptr + 2);
            if (count != 0) {
                continue;
            } else {
                break;
            }
        }
        fx_work.points_out = out_ptr;
        return rom_at_2;                     /* the next command */
    } else {
        out_ptr_view = fx_work.points_out;
        view_matrix_3 = fx_work.view_matrix[3];
        view_matrix_6 = fx_work.view_matrix[6];
        view_matrix_1 = fx_work.view_matrix[1];
        view_matrix_4 = fx_work.view_matrix[4];
        view_matrix_7 = fx_work.view_matrix[7];
        view_matrix_2 = fx_work.view_matrix[2];
        count_2 = fx_rom_read(fxs.rombr, at);
        rom_at_3 = (uint16_t)(rom_at + 1);
        at = rom_at_3;
        points_total_2 = fx_work.points_total;
        fx_work.points_total = (uint16_t)(points_total_2 + count_2);
        for (;;) {
            point_byte_x_view = fx_rom_read(fxs.rombr, at);
            rom_ptr_y_view = (uint16_t)(rom_at_3 + 1);
            model_scale_view = fx_work.model_scale;
            scaled_x = (uint16_t)((int8_t)point_byte_x_view * (int8_t)model_scale_view);
            point_byte_y_view = fx_rom_byte(rom_ptr_y_view);
            rom_ptr_z_view = (uint16_t)(rom_ptr_y_view + 1);
            view_matrix_0 = fx_work.view_matrix[0];
            scaled_y = (uint16_t)((int8_t)point_byte_y_view * (int8_t)model_scale_view);
            point_byte_z_view = fx_rom_byte(rom_ptr_z_view);
            rom_at_3 = (uint16_t)(rom_ptr_z_view + 1);
            at = rom_at_3;
            scaled_z = (uint16_t)((int8_t)point_byte_z_view * (int8_t)model_scale_view);
            fx_face_source(out_ptr_view, (int16_t)scaled_x, (int16_t)scaled_y, (int16_t)scaled_z);
            x_times_m0 = (uint32_t)((int32_t)(int16_t)scaled_x * (int16_t)view_matrix_0);
            y_times_m3 = (uint32_t)((int32_t)(int16_t)scaled_y * (int16_t)view_matrix_3);
            z_times_m6 = (uint32_t)((int32_t)(int16_t)scaled_z * (int16_t)view_matrix_6);
            fx_stw(out_ptr_view, (uint16_t)((uint16_t)((uint16_t)((uint16_t)(z_times_m6 >> 16) << 1 | (int)(z_times_m6 >> 15 & 1)) + (uint16_t)((uint16_t)(x_times_m0 >> 16) << 1 | (int)(x_times_m0 >> 15 & 1))) + (uint16_t)((uint16_t)(y_times_m3 >> 16) << 1 | (int)(y_times_m3 >> 15 & 1))));
            out_y_ptr_view = (uint16_t)(out_ptr_view + 2);
            x_times_m1 = (uint32_t)((int32_t)(int16_t)scaled_x * (int16_t)view_matrix_1);
            y_times_m4 = (uint32_t)((int32_t)(int16_t)scaled_y * (int16_t)view_matrix_4);
            z_times_m7 = (uint32_t)((int32_t)(int16_t)scaled_z * (int16_t)view_matrix_7);
            fx_stw(out_y_ptr_view, (uint16_t)((uint16_t)((uint16_t)((uint16_t)(z_times_m7 >> 16) << 1 | (int)(z_times_m7 >> 15 & 1)) + (uint16_t)((uint16_t)(x_times_m1 >> 16) << 1 | (int)(x_times_m1 >> 15 & 1))) + (uint16_t)((uint16_t)(y_times_m4 >> 16) << 1 | (int)(y_times_m4 >> 15 & 1))));
            out_z_ptr_view = (uint16_t)(out_y_ptr_view + 2);
            x_times_m2 = (uint32_t)((int32_t)(int16_t)scaled_x * (int16_t)view_matrix_2);
            view_matrix_5 = fx_work.view_matrix[5];
            y_times_m5 = (uint32_t)((int32_t)(int16_t)scaled_y * (int16_t)view_matrix_5);
            view_matrix_8 = fx_work.view_matrix[8];
            z_times_m8 = (uint32_t)((int32_t)(int16_t)scaled_z * (int16_t)view_matrix_8);
            fx_stw(out_z_ptr_view, (uint16_t)((uint16_t)((uint16_t)((uint16_t)(z_times_m8 >> 16) << 1 | (int)(z_times_m8 >> 15 & 1)) + (uint16_t)((uint16_t)(x_times_m2 >> 16) << 1 | (int)(x_times_m2 >> 15 & 1))) + (uint16_t)((uint16_t)(y_times_m5 >> 16) << 1 | (int)(y_times_m5 >> 15 & 1))));
            points_left = (uint16_t)(count_2 - 1);
            count_2 = points_left;
            out_ptr_view = (uint16_t)(out_z_ptr_view + 2);
            if (points_left != 0) {
                continue;
            } else {
                break;
            }
        }
        fx_work.points_out = out_ptr_view;
        return rom_at_3;                     /* the next command */
    }
}


/*
 * @routine 01:8B0E FxModelPointsMirrored
 * WHAT IT DOES: Command $38: as command $04, each point also written
 * mirrored in x (two points per entry).
 * HOW: The x term added and subtracted (ADD R8, SUB R8 twice) for the
 * pair.
 * Entry: R10 = stack; R11 = return address; R14 at the command's bytes
 * (bank $001C).
 * Exit: as the code leaves the registers, flags and RAM; R14 and the
 * ROM buffer move as on the Super FX.
 */
static uint16_t model_points_mirrored(uint16_t rom_at)
{
    uint16_t at = rom_at;                 /* the place in the cartridge being read */
    uint16_t count;
    uint16_t view_x;
    uint16_t view_y;
    uint16_t view_z;
    uint16_t count_2;
    uint16_t out_ptr;
    uint16_t rom_at_2;
    uint16_t rom_at_3;
    uint16_t yz_sum_a;
    uint16_t yz_sum_b;
    uint16_t yz_sum_c;
    uint32_t prod_x_m0;
    uint32_t prod_x_m1;
    uint32_t prod_x_m2;
    uint32_t prod_y_m3;
    uint32_t prod_y_m4;
    uint32_t prod_y_m5;
    uint32_t prod_z_m6;
    uint32_t prod_z_m7;
    uint32_t prod_z_m8;
    uint16_t row_b_ptr;
    uint16_t row_c_ptr;
    uint16_t term_x_m0;
    uint16_t term_x_m1;
    uint16_t term_x_m2;
    uint16_t row_a_plus;
    uint16_t row_b_plus;
    uint16_t row_c_plus;
    uint16_t view_y_ptr;
    uint16_t view_z_ptr;
    uint16_t x_times_m0;
    uint16_t x_times_m1;
    uint16_t point_scale;
    uint16_t point_x_raw;
    uint16_t point_y_raw;
    uint16_t point_z_raw;
    uint16_t points_left;
    uint16_t row_a_minus;
    uint16_t row_b_minus;
    uint16_t row_c_minus;
    uint16_t mirror_a_ptr;
    uint16_t mirror_b_ptr;
    uint16_t mirror_c_ptr;
    uint16_t mirror_x_ptr;
    uint16_t mirror_y_ptr;
    uint16_t next_out_ptr;
    uint16_t point_x_byte;
    uint16_t point_y_byte;
    uint16_t point_z_byte;
    uint16_t points_total;
    uint16_t view_matrix_0;
    uint16_t view_matrix_1;
    uint16_t view_matrix_2;
    uint16_t view_matrix_3;
    uint16_t view_matrix_4;
    uint16_t view_matrix_5;
    uint16_t view_matrix_6;
    uint16_t view_matrix_7;
    uint16_t view_matrix_8;
    uint16_t x_times_m0_hi;
    uint16_t next_point_ptr;
    uint16_t out_ptr_packed;
    uint16_t point_x_scaled;
    uint16_t point_y_scaled;
    uint16_t point_z_scaled;
    uint16_t points_total_2;
    uint16_t matrix_packed_0;
    uint16_t matrix_packed_1;
    uint16_t matrix_packed_2;
    uint16_t matrix_packed_3;
    uint16_t matrix_packed_4;
    uint16_t next_point_ptr_2;
    uint16_t scale_limit_word;
    uint16_t scale_matrix_word;
    uint16_t point_scale_packed;
    uint16_t points_left_packed;
    uint16_t next_point_ptr_packed;
    uint16_t next_point_ptr_packed_2;

    scale_limit_word = fx_work.detail_level;
    if ((uint16_t)(scale_limit_word - 3) & 0x8000) {
        out_ptr_packed = fx_work.points_out;
        matrix_packed_0 = fx_work.matrix_packed[0];
        matrix_packed_1 = fx_work.matrix_packed[1];
        matrix_packed_2 = fx_work.matrix_packed[2];
        matrix_packed_3 = fx_work.matrix_packed[3];
        matrix_packed_4 = fx_work.matrix_packed[4];
        point_scale_packed = fx_work.model_scale;
        scale_matrix_word = ((uint16_t)((uint16_t)(matrix_packed_4 & 0xFF) << 8 | (uint16_t)(matrix_packed_4 & 0xFF) >> 8) | point_scale_packed);
        count = fx_rom_read(fxs.rombr, at);
        rom_at_2 = (uint16_t)(rom_at + 1);
        at = rom_at_2;
        points_total = fx_work.points_total;
        fx_work.points_total = (uint16_t)((uint16_t)(points_total + count) + count);
        for (;;) {
            point_x_byte = fx_rom_read(fxs.rombr, at);
            next_point_ptr_packed = (uint16_t)(rom_at_2 + 1);
            x_times_m0 = (uint16_t)((int8_t)matrix_packed_0 * (int8_t)point_x_byte);
            point_y_byte = fx_rom_byte(next_point_ptr_packed);
            next_point_ptr_packed_2 = (uint16_t)(next_point_ptr_packed + 1);
            point_z_byte = fx_rom_byte(next_point_ptr_packed_2);
            rom_at_2 = (uint16_t)(next_point_ptr_packed_2 + 1);
            at = rom_at_2;
            {                           /* the point and its mirror exactly (fx_face.c) */
                int32_t sc = (int8_t)point_scale_packed;

                fx_face_source(out_ptr_packed, (int8_t)point_x_byte * sc, (int8_t)point_y_byte * sc, (int8_t)point_z_byte * sc);
                fx_face_source((uint16_t)(out_ptr_packed + 6), -(int8_t)point_x_byte * sc, (int8_t)point_y_byte * sc,
                               (int8_t)point_z_byte * sc);
            }
            yz_sum_a = (uint16_t)((uint16_t)((int8_t)matrix_packed_3 * (int8_t)point_z_byte) + (uint16_t)((int8_t)(uint16_t)(matrix_packed_1 >> 8) * (int8_t)point_y_byte));
            row_a_plus = (uint16_t)(yz_sum_a + x_times_m0);
            fx_stw(out_ptr_packed, (uint16_t)((int8_t)(uint16_t)((uint16_t)(row_a_plus + row_a_plus) >> 8) * (int8_t)scale_matrix_word));
            mirror_a_ptr = (uint16_t)(out_ptr_packed + 6);
            row_a_minus = (uint16_t)(yz_sum_a - x_times_m0);
            fx_stw(mirror_a_ptr, (uint16_t)((int8_t)(uint16_t)((uint16_t)(row_a_minus + row_a_minus) >> 8) * (int8_t)scale_matrix_word));
            row_b_ptr = (uint16_t)(mirror_a_ptr - 4);
            x_times_m0_hi = (uint16_t)((int8_t)(uint16_t)(matrix_packed_0 >> 8) * (int8_t)point_x_byte);
            yz_sum_b = (uint16_t)((uint16_t)((int8_t)(uint16_t)(matrix_packed_3 >> 8) * (int8_t)point_z_byte) + (uint16_t)((int8_t)matrix_packed_2 * (int8_t)point_y_byte));
            row_b_plus = (uint16_t)(yz_sum_b + x_times_m0_hi);
            fx_stw(row_b_ptr, (uint16_t)((int8_t)(uint16_t)((uint16_t)(row_b_plus + row_b_plus) >> 8) * (int8_t)scale_matrix_word));
            mirror_b_ptr = (uint16_t)(row_b_ptr + 6);
            row_b_minus = (uint16_t)(yz_sum_b - x_times_m0_hi);
            fx_stw(mirror_b_ptr, (uint16_t)((int8_t)(uint16_t)((uint16_t)(row_b_minus + row_b_minus) >> 8) * (int8_t)scale_matrix_word));
            row_c_ptr = (uint16_t)(mirror_b_ptr - 4);
            x_times_m1 = (uint16_t)((int8_t)matrix_packed_1 * (int8_t)point_x_byte);
            yz_sum_c = (uint16_t)((uint16_t)((int8_t)(uint16_t)(scale_matrix_word >> 8) * (int8_t)point_z_byte) + (uint16_t)((int8_t)(uint16_t)(matrix_packed_2 >> 8) * (int8_t)point_y_byte));
            row_c_plus = (uint16_t)(yz_sum_c + x_times_m1);
            fx_stw(row_c_ptr, (uint16_t)((int8_t)(uint16_t)((uint16_t)(row_c_plus + row_c_plus) >> 8) * (int8_t)scale_matrix_word));
            mirror_c_ptr = (uint16_t)(row_c_ptr + 6);
            row_c_minus = (uint16_t)(yz_sum_c - x_times_m1);
            fx_stw(mirror_c_ptr, (uint16_t)((int8_t)(uint16_t)((uint16_t)(row_c_minus + row_c_minus) >> 8) * (int8_t)scale_matrix_word));
            out_ptr_packed = (uint16_t)(mirror_c_ptr + 2);
            points_left_packed = (uint16_t)(count - 1);
            count = points_left_packed;
            if (points_left_packed != 0) {
                continue;
            } else {
                break;
            }
        }
        fx_work.points_out = out_ptr_packed;
        return rom_at_2;                     /* the next command */
    } else {
        out_ptr = fx_work.points_out;
        view_matrix_3 = fx_work.view_matrix[3];
        view_matrix_6 = fx_work.view_matrix[6];
        view_matrix_1 = fx_work.view_matrix[1];
        view_matrix_4 = fx_work.view_matrix[4];
        view_matrix_2 = fx_work.view_matrix[2];
        count_2 = fx_rom_read(fxs.rombr, at);
        rom_at_3 = (uint16_t)(rom_at + 1);
        at = rom_at_3;
        points_total_2 = fx_work.points_total;
        fx_work.points_total = (uint16_t)((uint16_t)(points_total_2 + count_2) + count_2);
        for (;;) {
            point_x_raw = fx_rom_read(fxs.rombr, at);
            next_point_ptr = (uint16_t)(rom_at_3 + 1);
            point_scale = fx_work.model_scale;
            point_x_scaled = (uint16_t)((int8_t)point_x_raw * (int8_t)point_scale);
            point_y_raw = fx_rom_byte(next_point_ptr);
            next_point_ptr_2 = (uint16_t)(next_point_ptr + 1);
            view_matrix_0 = fx_work.view_matrix[0];
            point_y_scaled = (uint16_t)((int8_t)point_y_raw * (int8_t)point_scale);
            point_z_raw = fx_rom_byte(next_point_ptr_2);
            rom_at_3 = (uint16_t)(next_point_ptr_2 + 1);
            at = rom_at_3;
            point_z_scaled = (uint16_t)((int8_t)point_z_raw * (int8_t)point_scale);
            fx_face_source(out_ptr, (int16_t)point_x_scaled, (int16_t)point_y_scaled, (int16_t)point_z_scaled);
            fx_face_source((uint16_t)(out_ptr + 6), -(int16_t)point_x_scaled, (int16_t)point_y_scaled, (int16_t)point_z_scaled);
            prod_x_m0 = (uint32_t)((int32_t)(int16_t)point_x_scaled * (int16_t)view_matrix_0);
            term_x_m0 = (uint16_t)((uint16_t)(prod_x_m0 >> 16) << 1 | (int)(prod_x_m0 >> 15 & 1));
            prod_y_m3 = (uint32_t)((int32_t)(int16_t)point_y_scaled * (int16_t)view_matrix_3);
            prod_z_m6 = (uint32_t)((int32_t)(int16_t)point_z_scaled * (int16_t)view_matrix_6);
            view_x = (uint16_t)((uint16_t)((uint16_t)((uint16_t)(prod_z_m6 >> 16) << 1 | (int)(prod_z_m6 >> 15 & 1)) + (uint16_t)((uint16_t)(prod_y_m3 >> 16) << 1 | (int)(prod_y_m3 >> 15 & 1))) + term_x_m0);
            fx_stw(out_ptr, view_x);
            mirror_x_ptr = (uint16_t)(out_ptr + 6);
            fx_stw(mirror_x_ptr, (uint16_t)((uint16_t)(view_x - term_x_m0) - term_x_m0));
            view_y_ptr = (uint16_t)(mirror_x_ptr - 4);
            prod_x_m1 = (uint32_t)((int32_t)(int16_t)point_x_scaled * (int16_t)view_matrix_1);
            term_x_m1 = (uint16_t)((uint16_t)(prod_x_m1 >> 16) << 1 | (int)(prod_x_m1 >> 15 & 1));
            prod_y_m4 = (uint32_t)((int32_t)(int16_t)point_y_scaled * (int16_t)view_matrix_4);
            view_matrix_7 = fx_work.view_matrix[7];
            prod_z_m7 = (uint32_t)((int32_t)(int16_t)point_z_scaled * (int16_t)view_matrix_7);
            view_y = (uint16_t)((uint16_t)((uint16_t)((uint16_t)(prod_z_m7 >> 16) << 1 | (int)(prod_z_m7 >> 15 & 1)) + (uint16_t)((uint16_t)(prod_y_m4 >> 16) << 1 | (int)(prod_y_m4 >> 15 & 1))) + term_x_m1);
            fx_stw(view_y_ptr, view_y);
            mirror_y_ptr = (uint16_t)(view_y_ptr + 6);
            fx_stw(mirror_y_ptr, (uint16_t)((uint16_t)(view_y - term_x_m1) - term_x_m1));
            view_z_ptr = (uint16_t)(mirror_y_ptr - 4);
            prod_x_m2 = (uint32_t)((int32_t)(int16_t)point_x_scaled * (int16_t)view_matrix_2);
            term_x_m2 = (uint16_t)((uint16_t)(prod_x_m2 >> 16) << 1 | (int)(prod_x_m2 >> 15 & 1));
            view_matrix_5 = fx_work.view_matrix[5];
            prod_y_m5 = (uint32_t)((int32_t)(int16_t)point_y_scaled * (int16_t)view_matrix_5);
            view_matrix_8 = fx_work.view_matrix[8];
            prod_z_m8 = (uint32_t)((int32_t)(int16_t)point_z_scaled * (int16_t)view_matrix_8);
            view_z = (uint16_t)((uint16_t)((uint16_t)((uint16_t)(prod_z_m8 >> 16) << 1 | (int)(prod_z_m8 >> 15 & 1)) + (uint16_t)((uint16_t)(prod_y_m5 >> 16) << 1 | (int)(prod_y_m5 >> 15 & 1))) + term_x_m2);
            fx_stw(view_z_ptr, view_z);
            next_out_ptr = (uint16_t)(view_z_ptr + 6);
            fx_stw(next_out_ptr, (uint16_t)((uint16_t)(view_z - term_x_m2) - term_x_m2));
            points_left = (uint16_t)(count_2 - 1);
            count_2 = points_left;
            out_ptr = (uint16_t)(next_out_ptr + 2);
            if (points_left != 0) {
                continue;
            } else {
                break;
            }
        }
        fx_work.points_out = out_ptr;
        return rom_at_3;                     /* the next command */
    }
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
static uint16_t model_project(uint16_t *stack, uint16_t rom_at)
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
                { FxProjectVertexResult r_ = FxProjectVertex((uint16_t)(vertex_x + view_offset_x), (uint16_t)(vertex_y + view_offset_y), view_offset_x, (uint16_t)(vertex_z + view_offset_z), view_offset_z, stack, points_total, view_offset_y); outcode_word_2 = r_.outcode_word; screen_x_2 = r_.screen_x; screen_y_2 = r_.screen_y; view_offset_x = r_.exit_aux_a; view_offset_z = r_.exit_aux_c; view_offset_y = r_.exit_aux_b; };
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
 * WHAT IT DOES: Command $14: the faces that follow. Each is its point
 * count c (a count of $80 or more ends the list: $FF returns, the others go
 * on to the next command), a byte, the index of its facing flag at $07C6,
 * its material (four bytes, FxModelMaterial), and c point indices; a
 * textured face's texels come from a stream in bank 3 ($0088), two bytes a
 * point. A face whose flag's bit 7 is clear faces away and is passed (a
 * line, c = 2, is always drawn). A face drawn is its points and texels
 * handed to fx_face with its material, which clips and projects it in
 * floats and keeps its shape in order for FxDrawList; the chip's queue,
 * its screen corners and its fixed-point clips are not used. When fx_face
 * has no room for another face, what it holds is drawn first, as the chip
 * drew its queue when it was nearly full.
 * Entry: R14 at the command's bytes (bank $001C).
 */
static uint16_t model_faces(uint16_t *stack, uint16_t rom_at)
{
    uint16_t at = rom_at;                 /* the place in the cartridge being read */
    uint16_t face_cmd, rom_ptr_after_cmd, material_result, uv_at;
    int facing_away;
    uint8_t flag_index, point_index, u, v;
    FxMaterial material;
    unsigned i;

    for (;;) {
        face_cmd = (uint16_t)(fx_rom_read(fxs.rombr, at) & 0xFF);
        rom_ptr_after_cmd = (uint16_t)(rom_at + 1);
        at = rom_ptr_after_cmd;
        if (face_cmd & 0x80)
            break;
        flag_index = fx_rom_byte((uint16_t)(rom_at + 2));
        at = (uint16_t)(rom_at + 3);
        facing_away = face_cmd != 2 && !(fx_ldb((uint16_t)(flag_index + 0x07C6)) & 0x80);
        fx_work.point_count = face_cmd;
        if (fx_face_full()) {
            FxDrawList(0, 0, stack, 0);
            at = (uint16_t)(rom_at + 3);
        }
        material_result = FxModelMaterial((uint16_t)(rom_at + 3));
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
        if (facing_away)                /* held for its model's closing (fx_face.c) */
            fx_face_begin_back(material.textured);
        else
            fx_face_begin(material.textured);
        rom_at = (uint16_t)(rom_at + 7);
        at = rom_at;
        for (i = 0; i < face_cmd; i++) {
            point_index = fx_rom_read(fxs.rombr, at);
            rom_at = (uint16_t)(rom_at + 1);
            at = rom_at;
            if (!material.textured) {
                fx_face_vertex(point_index, 0, 0);
                continue;
            }
            /* its texel from the stream in bank 3, the model's bank back after */
            fx_work.model_at = rom_at;
            fx_romb(3);
            uv_at = fx_work.uv_at;
            u = fx_rom_byte(uv_at);
            v = fx_rom_byte((uint16_t)(uv_at + 1));
            at = (uint16_t)(uv_at + 2);
            fx_face_vertex(point_index, u, v);
            fx_work.uv_at = (uint16_t)(uv_at + 2);
            fx_romb(fx_work.model_bank);
            rom_at = fx_work.model_at;
            at = rom_at;
        }
        fx_face_end(&material);
    }
    if (face_cmd == 0xFF) {
        return MODEL_RETURNED;
    }
    return rom_ptr_after_cmd;           /* the next command, after the list's end byte */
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
            return (FxSpriteMaterialResult){sprite_scale_word, model_stream_ptr};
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
    return (FxSpriteMaterialResult){sprite_scale_word, model_stream_ptr};
}


/*
 * @routine 01:93A7 FxModelFacing
 * WHAT IT DOES: Command $30: for n triangles (n the next byte) of three
 * projected points ($04E4 + 6index), the sign of their cross product
 * XORed with the points' attribute bytes, stored as a flag byte at
 * $07C6 on (skipped to 01:941B when bit 14 of $0054 is set).
 * HOW: A LOOP of R12 = n (R13 = $93C1); LMULT twice, SUB and SBC.
 * Entry: R10 = stack; R11 = return address; R14 at the command's bytes
 * (bank $001C).
 * Exit: as the code leaves the registers, flags and RAM; R14 and the
 * ROM buffer move as on the Super FX.
 */
static uint16_t model_facing(uint16_t rom_at)
{
    uint16_t at = rom_at;                 /* the place in the cartridge being read */
    uint16_t count;
    uint16_t flags;
    uint16_t count_2;
    uint16_t rom_at_2;
    uint16_t rom_at_3;
    uint16_t point_a_x;
    uint16_t point_a_y;
    uint16_t point_b_x;
    uint16_t point_b_y;
    uint16_t point_c_x;
    uint16_t point_c_y;
    uint16_t rom_ptr_b;
    uint16_t rom_ptr_c;
    uint16_t edge_ab_dx;
    uint16_t facing_ptr;
    uint32_t cross_term_a;
    uint32_t cross_term_b;
    uint16_t point_a_addr;
    uint16_t point_b_addr;
    uint16_t point_c_addr;
    uint16_t point_a_index;
    uint16_t point_b_index;
    uint16_t point_c_index;
    uint16_t depth_flags_x2;
    uint16_t depth_flags_x4;
    uint16_t point_a_x_byte;
    uint16_t point_a_y_addr;
    uint16_t point_a_y_byte;
    uint16_t point_b_x_byte;
    uint16_t point_b_y_addr;
    uint16_t point_b_y_byte;
    uint16_t point_c_x_byte;
    uint16_t point_c_y_addr;
    uint16_t point_c_y_byte;
    uint16_t rom_ptr_b_byte;
    uint16_t rom_ptr_c_byte;
    uint16_t depth_flags_xor;
    uint16_t edge_ab_dx_byte;
    uint16_t facing_ptr_byte;
    uint32_t cross_term_a_byte;
    uint16_t cross_term_a_high;
    uint32_t cross_term_b_byte;
    uint16_t point_a_addr_byte;
    uint16_t point_b_addr_byte;
    uint16_t point_c_addr_byte;
    uint16_t point_a_index_byte;
    uint16_t point_b_index_byte;
    uint16_t point_c_index_byte;
    uint16_t point_a_depth_flags;
    uint16_t point_b_depth_flags;
    uint16_t point_c_depth_flags;
    uint16_t cross_term_a_high_byte;

    flags = fx_work.model_flags;
    if ((flags & 0x4000) == 0) {
        count = fx_rom_read(fxs.rombr, at);
        rom_at_2 = (uint16_t)(rom_at + 1);
        at = rom_at_2;
        facing_ptr = 0x07C6;
        for (;;) {
            point_a_index = fx_rom_read(fxs.rombr, at);
            rom_ptr_b = (uint16_t)(rom_at_2 + 1);
            point_a_addr = (uint16_t)((uint16_t)((int8_t)point_a_index * (int8_t)6) + 0x04E4);
            point_a_x = fx_ldw(point_a_addr);
            point_a_y_addr = (uint16_t)(point_a_addr + 2);
            point_a_y = fx_ldw(point_a_y_addr);
            point_a_depth_flags = fx_ldb((uint16_t)(point_a_y_addr + 2));
            point_b_index = fx_rom_byte(rom_ptr_b);
            rom_ptr_c = (uint16_t)(rom_ptr_b + 1);
            point_b_addr = (uint16_t)((uint16_t)((int8_t)point_b_index * (int8_t)6) + 0x04E4);
            point_b_x = fx_ldw(point_b_addr);
            point_b_y_addr = (uint16_t)(point_b_addr + 2);
            edge_ab_dx = (uint16_t)(point_b_x - point_a_x);
            point_b_y = fx_ldw(point_b_y_addr);
            point_b_depth_flags = fx_ldb((uint16_t)(point_b_y_addr + 2));
            point_c_index = fx_rom_byte(rom_ptr_c);
            rom_at_2 = (uint16_t)(rom_ptr_c + 1);
            at = rom_at_2;
            point_c_addr = (uint16_t)((uint16_t)((int8_t)point_c_index * (int8_t)6) + 0x04E4);
            point_c_x = fx_ldw(point_c_addr);
            point_c_y_addr = (uint16_t)(point_c_addr + 2);
            point_c_y = fx_ldw(point_c_y_addr);
            point_c_depth_flags = fx_ldb((uint16_t)(point_c_y_addr + 2));
            depth_flags_xor = (point_c_depth_flags ^ (point_b_depth_flags ^ point_a_depth_flags));
            cross_term_a = (uint32_t)((int32_t)(int16_t)(uint16_t)(point_b_y - point_a_y) * (int16_t)(uint16_t)(point_c_x - point_a_x));
            cross_term_a_high = (uint16_t)(cross_term_a >> 16);
            cross_term_b = (uint32_t)((int32_t)(int16_t)(uint16_t)(point_c_y - point_a_y) * (int16_t)edge_ab_dx);
            depth_flags_x2 = (uint16_t)(depth_flags_xor + depth_flags_xor);
            depth_flags_x4 = (uint16_t)(depth_flags_x2 + depth_flags_x2);
            fx_stb(facing_ptr, fx_face_facing(point_a_addr, point_b_addr, point_c_addr,
                                              (uint8_t)(uint16_t)(((uint16_t)((uint16_t)(depth_flags_x4 + depth_flags_x4) << 8 | (uint16_t)(depth_flags_x4 + depth_flags_x4) >> 8) ^ (uint16_t)((uint16_t)(cross_term_b >> 16) - cross_term_a_high - ((uint16_t)cross_term_b < (uint16_t)cross_term_a))) >> 8)));
            count = (uint16_t)(count - 1);
            facing_ptr = (uint16_t)(facing_ptr + 1);
            if (count != 0) {
                continue;
            } else {
                break;
            }
        }
        return rom_at_2;                     /* the next command */
    } else {
        count_2 = fx_rom_read(fxs.rombr, at);
        rom_at_3 = (uint16_t)(rom_at + 1);
        at = rom_at_3;
        facing_ptr_byte = 0x07C6;
        for (;;) {
            point_a_index_byte = fx_rom_read(fxs.rombr, at);
            rom_ptr_b_byte = (uint16_t)(rom_at_3 + 1);
            point_a_addr_byte = (uint16_t)((uint16_t)((uint8_t)point_a_index_byte * (uint8_t)6) + 0x04E4);
            point_a_x_byte = fx_ldb(point_a_addr_byte);
            point_a_y_byte = fx_ldb((uint16_t)(point_a_addr_byte + 2));
            point_b_index_byte = fx_rom_byte(rom_ptr_b_byte);
            rom_ptr_c_byte = (uint16_t)(rom_ptr_b_byte + 1);
            point_b_addr_byte = (uint16_t)((uint16_t)((uint8_t)point_b_index_byte * (uint8_t)6) + 0x04E4);
            point_b_x_byte = fx_ldb(point_b_addr_byte);
            edge_ab_dx_byte = (uint16_t)(point_b_x_byte - point_a_x_byte);
            point_b_y_byte = fx_ldb((uint16_t)(point_b_addr_byte + 2));
            point_c_index_byte = fx_rom_byte(rom_ptr_c_byte);
            rom_at_3 = (uint16_t)(rom_ptr_c_byte + 1);
            at = rom_at_3;
            point_c_addr_byte = (uint16_t)((uint16_t)((uint8_t)point_c_index_byte * (uint8_t)6) + 0x04E4);
            point_c_x_byte = fx_ldb(point_c_addr_byte);
            point_c_y_byte = fx_ldb((uint16_t)(point_c_addr_byte + 2));
            cross_term_a_byte = (uint32_t)((int32_t)(int16_t)(uint16_t)(point_b_y_byte - point_a_y_byte) * (int16_t)(uint16_t)(point_c_x_byte - point_a_x_byte));
            cross_term_a_high_byte = (uint16_t)(cross_term_a_byte >> 16);
            cross_term_b_byte = (uint32_t)((int32_t)(int16_t)(uint16_t)(point_c_y_byte - point_a_y_byte) * (int16_t)edge_ab_dx_byte);
            fx_stb(facing_ptr_byte, fx_face_facing(point_a_addr_byte, point_b_addr_byte, point_c_addr_byte,
                                                   (uint8_t)(uint16_t)((uint16_t)((uint16_t)(cross_term_b_byte >> 16) - cross_term_a_high_byte - ((uint16_t)cross_term_b_byte < (uint16_t)cross_term_a_byte)) >> 8)));
            count_2 = (uint16_t)(count_2 - 1);
            facing_ptr_byte = (uint16_t)(facing_ptr_byte + 1);
            if (count_2 != 0) {
                continue;
            } else {
                break;
            }
        }
        return rom_at_3;                     /* the next command */
    }
}





