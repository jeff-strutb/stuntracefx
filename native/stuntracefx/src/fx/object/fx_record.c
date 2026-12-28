/*
 * fx_record.c: the Super FX code of asm/stuntracefx/object/fx_record.asm, written from it by
 * the generator.
 *
 * fx_record.asm: small Super FX routines on object records in Super FX RAM.
 *
 * R8 or R9 is the record; records in a list are linked through +$0E (0 ends
 * the list). The push at $70:23A4 is five words: on (1) or off (0), an
 * amount, and a vector.
 * C: src/stuntracefx/object/fx_record.c.
 */

#include <math.h>

#include "fx/fx.h"
#include "fx/fx_draw.h"
#include "fx/fx_face.h"
#include "fx/fx_far.h"
#include "fx/fx_scripts.h"
#include "fx/fx_tween.h"

/*
 * @routine 04:9683 FxPushSet
 * WHAT IT DOES: Sets the push to amount R2, on when R2 is not negative, with
 * the vector (0, $8100, 0).
 * HOW: SUB R0 and MOVES R2 for the sign, then five SMs in field order with
 * R2 reused for the zeros and $8100.
 * Entry: R2 = amount; R11 = return address. Exit: R0 = 1 or 0; R2 = $8100;
 * OV, S, Z from R2's sign test, CY from the SUB (set); the last RAM
 * address $23AA.
 */
uint16_t FxPushSet(uint16_t amount)
{
    uint16_t push;

    push = 0;
    if (amount & 0x8000) {
    } else {
        push = 1;
    }
    fx_work.push[0].flags = push;
    fx_work.push[0].depth = amount;
    fx_work.push[0].normal[0] = 0;
    fx_work.push[0].normal[2] = 0;
    fx_work.push[0].normal[1] = 0x8100;
    return push;
}


/*
 * @routine 04:A441 FxListClearBit0
 * WHAT IT DOES: Clears bit 0 of +$10 in every record of the list whose head
 * is at +$18 of record R6.
 * HOW: LDW, BIC R12 (= 1) and SBK per record, then the link at +$0E with
 * MOVES until it is 0.
 * Entry: R6 = the record holding the list; R11 = return address. Exit: R8 =
 * 0; with records: R12 = 1, R0 = 0; OV, S clear, Z set; the last RAM
 * address the last record's +$0E (else R6 + $18).
 */
void FxListClearBit0(uint16_t record_holding)
{
    uint16_t list;
    uint16_t next;
    uint16_t flags10;
    uint16_t list_item_ptr;

    list = fx_rec(record_holding)->contacts;
    list_item_ptr = list;
    if (list == 0) {
    } else {
        for (;;) {
            flags10 = fx_contact(list_item_ptr)->flags;
            fx_contact(list_item_ptr)->flags = (uint16_t)(flags10 & ~1);
            next = fx_contact(list_item_ptr)->next;
            list_item_ptr = next;
            if (next != 0) {
                continue;
            } else {
                break;
            }
        }
    }
    return;
}


/*
 * @routine 04:BC7B FxRecordHoldY
 * WHAT IT DOES: Keeps record R8's +$60 as its height +$20 while bit 8 of
 * +$40 is clear; while it is set, +$60 holds, and becomes 0 once it is
 * below +$20.
 * HOW: AND #$0100 of +$40; the copy is an LDW and STW; "below" is the sign
 * of +$60 - +$20 (CMP); SUB R0 and SBK clear it.
 * Entry: R8 = the record; R11 = return address. Exit: R1 = +$20; R0 = +$60
 * (0 when cleared); OV, S, CY, Z from the CMP or the SUB; the last RAM
 * address R8 + $60.
 */
void FxRecordHoldY(uint16_t record)
{
    uint16_t y;
    uint16_t y_2;
    uint16_t y_held;
    uint16_t flags40;

    flags40 = fx_rec(record)->flags40;
    if ((flags40 & 0x0100) != 0) {
    } else {
        y = fx_rec(record)->pos_y;
        fx_rec(record)->y_held = y;
    }
    y_2 = fx_rec(record)->pos_y;
    y_held = fx_rec(record)->y_held;
    if (!((uint16_t)(y_held - y_2) & 0x8000)) {
    } else {
        fx_rec(record)->y_held = 0;
    }
    return;
}


/*
 * @routine 04:CBE8 FxBearingTo
 * WHAT IT DOES: The angle from record R8's position (+$1E, +$22) to the
 * point (R1, R3), negated: FxAngleOf of the difference, then NOT and INC.
 * HOW: The differences replace R1 and R3 (SUB under WITH), R2 = the z
 * difference for FxAngleOf; the return address is kept on the R10 stack.
 * Entry: R1 = x, R3 = z; R8 = the record; R10 = stack; R11 = return
 * address. Exit: R0 = the angle; R1 = the x difference; R2 = R3 = the z
 * difference; R4-R6, R11-R14 as FxAngleOf leaves them (R11 = $CBFF when it
 * did not divide); S, Z from R10; the last RAM address R10.
 */
FxBearingToResult FxBearingTo(uint16_t x, uint16_t z, uint16_t swap_mark, uint16_t record)
{
    uint16_t half_x;
    uint16_t angle_2;
    uint16_t record_z;
    uint16_t xor_negative;
    uint16_t swap_marker_out;

    half_x = fx_rec(record)->pos_x;
    record_z = fx_rec(record)->pos_z;
    { FxAngleOfResult r_ = FxAngleOf((uint16_t)(x - half_x), (uint16_t)(z - record_z), swap_mark); angle_2 = r_.angle; xor_negative = r_.xor_negative; swap_marker_out = r_.swap_marker_out; };
    return (FxBearingToResult){(uint16_t)((uint16_t)~angle_2 + 1), xor_negative, swap_marker_out};
}


/*
 * @routine 04:BCBA FxRecordAlignment
 * WHAT IT DOES: Sets record R8's +$6C to how closely its velocity points
 * along the third axis of the matrix at $00E4 (the column at $00F0): the
 * dot product of the unit velocity with it, $7FFF for straight along; or
 * $7FFF when its speed +$4A is below 10 either way.
 * HOW: FxNormalize of the velocity (+$2E, +$30, +$32), three LMULTs summed
 * as 32 bits and the result doubled (ADD, ROL) to its high word; R8 and the
 * return address are kept on the R10 stack.
 * Entry: R8 = the record; R10 = stack; R11 = return address. Exit: R1 =
 * the value stored; R0 = R8 + $6C; R2 = 10; R3, R9, R12, R13 as
 * FxNormalize leaves them; R4, R5 = the last product's low and high
 * words; R6 = the word at $00F4; R7 = the low word of the sum, doubled; R11
 * = $C0E3 ($BCD9 for a zero velocity); S, Z from R10, OV, CY from the add
 * for +$6C; the last RAM address R10.
 */
FxRecordAlignmentResult FxRecordAlignment(uint16_t record, uint16_t normalize_work_reg)
{
    uint16_t k;
    uint16_t align;
    uint16_t speed;
    uint16_t vector_y;
    uint16_t vector_z;
    uint16_t velocity;
    uint16_t abs_speed;
    uint16_t dot_x_low;
    uint16_t dot_y_low;
    uint32_t dot_x_prod;
    uint32_t dot_y_prod;
    uint16_t dot_z_high;
    uint32_t dot_z_prod;
    uint16_t dot_low_sum;
    uint16_t dot_xy_low_sum;
    uint16_t object_matrix_6;
    uint16_t object_matrix_7;
    uint16_t object_matrix_8;
    uint16_t scaled_vector_x;
    uint16_t scaled_vector_y;
    uint16_t scaled_vector_z;
    uint16_t last_product_hi_2;
    uint16_t dot_low_sum_doubled;
    uint16_t restored_record_ptr;

    velocity = fx_rec(record)->vel_x;
    vector_y = fx_rec(record)->vel_y;
    vector_z = fx_rec(record)->vel_z;
    { FxNormalized n_; if (FxNormalize((FxVec3){(int16_t)velocity, (int16_t)vector_y, (int16_t)vector_z}, &n_)) { scaled_vector_x = (uint16_t)n_.unit.x; scaled_vector_y = (uint16_t)n_.unit.y; scaled_vector_z = (uint16_t)n_.unit.z; k = (uint16_t)n_.shift; } else { scaled_vector_x = 0; scaled_vector_y = 0; scaled_vector_z = 0; k = normalize_work_reg; } };
    object_matrix_6 = fx_work.object_matrix[6];
    dot_x_prod = (uint32_t)((int32_t)(int16_t)scaled_vector_x * (int16_t)object_matrix_6);
    dot_x_low = (uint16_t)dot_x_prod;
    object_matrix_7 = fx_work.object_matrix[7];
    dot_y_prod = (uint32_t)((int32_t)(int16_t)scaled_vector_y * (int16_t)object_matrix_7);
    dot_y_low = (uint16_t)dot_y_prod;
    dot_xy_low_sum = (uint16_t)(dot_x_low + dot_y_low);
    object_matrix_8 = fx_work.object_matrix[8];
    dot_z_prod = (uint32_t)((int32_t)(int16_t)scaled_vector_z * (int16_t)object_matrix_8);
    dot_z_high = (uint16_t)(dot_z_prod >> 16);
    last_product_hi_2 = (uint16_t)dot_z_prod;
    dot_low_sum = (uint16_t)(dot_xy_low_sum + last_product_hi_2);
    dot_low_sum_doubled = (uint16_t)(dot_low_sum + dot_low_sum);
    align = (uint16_t)((uint16_t)((uint16_t)((uint16_t)(dot_x_prod >> 16) + (uint16_t)(dot_y_prod >> 16) + ((uint32_t)dot_x_low + dot_y_low > 0xFFFF)) + dot_z_high + ((uint32_t)dot_xy_low_sum + last_product_hi_2 > 0xFFFF)) << 1 | ((uint32_t)dot_low_sum + dot_low_sum > 0xFFFF));
    restored_record_ptr = record;
    speed = fx_rec(restored_record_ptr)->speed;
    abs_speed = speed;
    if (!(speed & 0x8000)) {
    } else {
        abs_speed = (uint16_t)((uint16_t)~abs_speed + 1);
    }
    if (!((uint16_t)(abs_speed - 0x000A) & 0x8000)) {
    } else {
        align = 0x7FFF;
    }
    fx_rec(restored_record_ptr)->align = align;
    return (FxRecordAlignmentResult){last_product_hi_2, dot_z_high, dot_low_sum_doubled, k};
}


/*
 * @routine 04:BF51 FxRecordRaise6A
 * WHAT IT DOES: A program: raises +$6A of the record whose address the
 * S-CPU left at $238E by the amount at $2390 times $300 / 65536, to at most
 * $0180.
 * HOW: ROMB, RAMB 0; FMULT of $0300 (R2 doubled) by the amount, ADD, and
 * the cap by CMP and the sign; SBK stores to the field's address, the last
 * loaded. The S-CPU side is GsuRecordBoostRaise (object/fx_record.asm).
 * Entry: the S-CPU starts it. Exit: (at its STOP) R0 = the new +$6A; R1 =
 * the old; R2 = $0180; R6 = the amount; R8 = the record; ROMBR = RAMBR = 0;
 * OV, S, CY, Z from the CMP; the last RAM address R8 + $6A.
 */
void FxRecordRaise6A(void)
{
    uint16_t amount;
    uint16_t fxrec_6a;
    uint16_t record_arg;
    uint16_t raised_6a_value;

    record_arg = fx_work.record_arg;
    amount = fx_work.amount;
    fxrec_6a = fx_rec(record_arg)->boost;
    raised_6a_value = (uint16_t)((uint16_t)((uint32_t)((int32_t)(int16_t)(uint16_t)(0 + 0x0300) * (int16_t)amount) >> 16) + fxrec_6a);
    if ((uint16_t)(raised_6a_value - 0x0180) & 0x8000) {
    } else {
        raised_6a_value = 0x0180;
    }
    fx_rec(record_arg)->boost = raised_6a_value;
    return;
}


/*
 * @routine 04:BF75 FxRecordLower82
 * WHAT IT DOES: A program: lowers +$82 of the record whose address the
 * S-CPU left at $238E by the amount at $2390 times $400 / 65536, to no less
 * than 0.
 * HOW: ROMB, RAMB 0; FMULT of $0400 (R2 doubled) by the amount, SUB from
 * the field, and SUB R0 for 0 when negative; SBK stores to the field's
 * address, the last loaded. The S-CPU side is GsuRecordRepair
 * (object/fx_record.asm).
 * Entry: the S-CPU starts it. Exit: (at its STOP) R0 = the new +$82; R1 =
 * the old; R2 = $0200; R6 = the amount; R8 = the record; ROMBR = RAMBR = 0;
 * OV, S, CY, Z from the last SUB; the last RAM address R8 + $82.
 */
void FxRecordLower82(void)
{
    uint16_t amount;
    uint16_t fxrec_82;
    uint16_t record_arg;
    uint16_t new_value_82;
    uint16_t lowered_value_82;

    record_arg = fx_work.record_arg;
    amount = fx_work.amount;
    fxrec_82 = fx_rec(record_arg)->damage;
    lowered_value_82 = (uint16_t)(fxrec_82 - (uint16_t)((uint32_t)((int32_t)(int16_t)(uint16_t)(0 + 0x0400) * (int16_t)amount) >> 16));
    new_value_82 = lowered_value_82;
    if (!(lowered_value_82 & 0x8000)) {
    } else {
        new_value_82 = 0;
    }
    fx_rec(record_arg)->damage = new_value_82;
    return;
}


/*
 * @routine 01:BBC7 FxTimersProgram
 * WHAT IT DOES: The Super FX program that steps the 20 timed records at
 * $273E (14 bytes each): a record whose timer byte (+0) is set counts it
 * down; while its flags (+1) have bit 4 and the timer is below $20, +2
 * takes entry (timer) of the byte table at $14:D0BC (ROM); then a record
 * with bit 0 of +1 has it cleared, any other ends: its timer is cleared
 * and its word +$0C set to 0 (also for a record whose timer was already
 * 0).
 * HOW: ROM bank $14, RAM bank 0; CACHE and LOOP over R12 = 20 records, R9
 * stepping by R8 = 14; WITH then TO is a MOVE; the BNE's delay slot
 * clears R0 either way.
 * Entry: started by the S-CPU. Exit: (at the STOP) R9 past the records;
 * R12 = 0; R10 = $0240; the other registers as the last record left them.
 */
void FxTimersProgram(void)
{
    uint16_t count;
    FxParticle *slot_ptr;
    uint16_t slot_life;
    uint16_t frame_byte;
    uint16_t slot_flags;
    uint16_t slot_life_byte;
    uint16_t slot_zero_word;
    uint16_t slot_life_after;
    uint16_t slot_flags_again;

    slot_ptr = fx_work.particles;
    count = 0x0014;
    for (;;) {
        slot_life_byte = slot_ptr->life;
        slot_life = (uint16_t)(slot_life_byte & 0xFF);
        slot_zero_word = slot_life;
        if (slot_life == 0) {
            slot_ptr->key = slot_zero_word;
            slot_ptr++;
            count = (uint16_t)(count - 1);
            if (count != 0) {
                continue;
            } else {
                break;
            }
        } else {
            slot_life_after = (uint16_t)(slot_zero_word - 1);
            slot_ptr->life = (uint8_t)slot_life_after;
            slot_flags = slot_ptr->flags;
            if ((slot_flags & 0x0010) == 0) {
            } else {
                if (!((uint16_t)(slot_life_after - 0x0020) & 0x8000)) {
                } else {
                    frame_byte = fx_particle_frame(slot_life_after);
                    slot_ptr->frame = (uint8_t)frame_byte;
                }
            }
            slot_flags_again = slot_ptr->flags;
            slot_zero_word = 0;
            if ((slot_flags_again & 1) != 0) {
                slot_ptr->flags = (uint8_t)(uint16_t)(slot_flags_again & ~1);
                slot_ptr++;
                count = (uint16_t)(count - 1);
                if (count != 0) {
                    continue;
                } else {
                    break;
                }
            } else {
                slot_ptr->life = (uint8_t)slot_zero_word;
                slot_ptr->key = slot_zero_word;
                slot_ptr++;
                count = (uint16_t)(count - 1);
                if (count != 0) {
                    continue;
                } else {
                    break;
                }
            }
        }
    }
    return;
}


/* a particle's shape in its colour, four corners in picture pixels, at 1 / depth iz */
static void particle_quad(const double q[4][2], double iz)
{
    static const int corner[6] = { 0, 1, 2, 0, 2, 3 };
    FxCorner c[6];
    int i;

    for (i = 0; i < 6; i++) {
        c[i].x = (float)q[corner[i]][0];
        c[i].y = (float)q[corner[i]][1];
        c[i].u = c[i].v = 0;
        c[i].iz = (float)iz;
    }
    fx_draw_flat(c, 6, fx_pen.colour);
}

/* a view-space place's place on the picture, by the 3D's focal length of 128: 0 when it is nearer than $100 or
   outside the view */
static int particle_place(const double at[3], double *x, double *y)
{
    float left, right, top, bottom;

    if (at[2] < 0x0100)
        return 0;
    *x = (int16_t)fx_work.view_centre_x + 128.0 * at[0] / at[2];
    *y = (int16_t)fx_work.view_centre_y + 128.0 * at[1] / at[2];
    fx_face_view_rect(&left, &right, &top, &bottom);
    return *x >= left && *x < right && *y >= top && *y < bottom;
}

/*
 * @routine 01:BA13 FxParticlesDraw
 * Moves and draws the particles of an effect, those of the 20 whose key is `key`: each by its signed steps from its
 * effect's place in view space, marked drawn (bit 0 of its flags; FxTimersProgram ends one that was not), and with
 * bit 1 falling faster by 1 each step. Drawn in its colour as a dot two pixels each way, or with bit 2 as a line a
 * pixel wide from where it was. Returns the key.
 *
 * A picture between two steps moves nothing: its particles are the step's end's, each drawn as far along its last
 * move as the picture is through the step.
 *
 * The original drew a particle over the road whatever its height, its effect sorted after the road; here the depth
 * decides, so each is tested a little nearer than it is (PARTICLE_NEAR) and one sinking under the road still shows.
 */
#define PARTICLE_NEAR 0.9

uint16_t FxParticlesDraw(uint16_t key)
{
    double from[3], view[3][3], t = fx_tween_t();
    int between = t >= 0, k;
    FxParticle *p;

    if (!fx_face_exact_object(from, view))
        for (k = 0; k < 3; k++)
            from[k] = ldexp((int16_t)fx_work.turned[k], fx_far_shift());
    for (p = fx_work.particles; p < fx_work.particles + FX_PARTICLES; p++) {
        int move[3] = { (int8_t)p->dx, (int8_t)p->dy, (int8_t)p->dz };
        double was[3], now[3], x, y, wx, wy;

        if (p->key != key)
            continue;
        if (between) {
            if (p->flags & 2)           /* its last move was before it fell faster */
                move[1] = (int8_t)(uint8_t)(p->dy - 1);
        } else {
            p->x = (uint16_t)(p->x + move[0]);
            p->y = (uint16_t)(p->y + move[1]);
            p->z = (uint16_t)(p->z + move[2]);
            p->flags |= 1;
            if (p->flags & 2)
                p->dy++;
        }
        now[0] = from[0] + (int16_t)p->x;
        now[1] = from[1] + (int16_t)p->y;
        now[2] = from[2] + (int16_t)p->z;
        for (k = 0; k < 3; k++) {
            was[k] = now[k] - move[k];
            if (between)
                now[k] = was[k] + move[k] * t;
        }
        if (!particle_place(now, &x, &y))
            continue;
        fx_pen_options(0);
        fx_pen_colour(p->frame);
        if (!(p->flags & 4)) {
            double q[4][2] = { { x, y }, { x + 2, y }, { x + 2, y + 2 }, { x, y + 2 } };

            particle_quad(q, 1.0 / (now[2] * PARTICLE_NEAR));
        } else if (particle_place(was, &wx, &wy)) {
            double dx = wx - x, dy = wy - y, l = sqrt(dx * dx + dy * dy);

            if (l < 1)                  /* hardly moved on the screen: a pixel */
                dx = 1, dy = 0, l = 1, wx = x + 1, wy = y;
            {
                double nx = -dy / l / 2, ny = dx / l / 2;
                double q[4][2] = { { x + nx, y + ny }, { wx + nx, wy + ny }, { wx - nx, wy - ny }, { x - nx, y - ny } };

                particle_quad(q, 1.0 / (now[2] * PARTICLE_NEAR));
            }
        }
    }
    return key;
}

