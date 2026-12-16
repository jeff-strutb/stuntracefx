/*
 * fx_car.c: the Super FX code of asm/stuntracefx/object/fx_car.asm, written from it by
 * the generator.
 *
 * fx_car.asm: the Super FX sets up a car's record from its script.
 *
 * A script (fx_scripts.h's FxCarScript) gives the car's words, its camera's
 * points, its parts and its physics. Each part is a $52-byte record of its
 * own on the car's list of parts: the car's +$3E is the first part, a part's
 * +$34 the next.
 * C: src/stuntracefx/object/fx_car.c.
 */

#include "data/fx_handlers.h"
#include "data/object_tables.h"
#include "fx/fx.h"
#include "fx/fx_scripts.h"

/*
 * @routine 04:8E84 FxCarAddPart
 * WHAT IT DOES: Adds a part to car `car_record`: a new $52-byte record from
 * the first pool with the script part's model, offsets (+$3C negated), +$44,
 * +$50 and +$46; its touch box $14 each way, bit 2 of +$16 set, +$1A the
 * parts' mode ($0068), the car's mass; it goes on the front of the car's
 * parts list. With no room there is no part.
 */
static void FxCarAddPart(uint16_t car_record, const FxPartScript *part)
{
    uint16_t record = FxPoolTake(FX_POOL_FIRST, FX_PART_BYTES);
    FxRecord *r;

    if (!record)
        return;
    r = fx_rec(record);
    r->child = part->model;
    r->part3c = (uint16_t)-part->offset_x;
    r->parts = part->offset_y;
    r->flags40 = part->offset_z;
    r->flags44 = part->flags44;
    r->part50 = part->part50;
    r->part_flags = part->part_flags;
    r->heading_rate = fx_rec(car_record)->parts;
    fx_rec(car_record)->parts = record;
    r->touch_x = 0x0014;
    r->touch_y = 0x0014;
    r->touch_z = 0x0014;
    r->flags16 |= 4;
    r->mode = fx_work.vector_x;
    r->mass = fx_rec(car_record)->mass;
}


/*
 * @routine 04:8F48 FxCarFromScript
 * WHAT IT DOES: Sets up car `car_record` from its script: its parts
 * (FxCarAddPart for each), $2392 = its attachment list, and +$6A = $0180,
 * +$8C = $1000, +$8A = the word at $26F2, +$7A = 0 (laps), +$86 = 2 and
 * +$58 = 1 (segments).
 */
static void FxCarFromScript(uint16_t car_record, const FxCarScript *script)
{
    int i;

    fx_work.vector_x = script->part_mode;
    for (i = 0; i < script->part_count; i++)
        FxCarAddPart(car_record, &script->parts[i]);
    fx_work.car_attachments = script->attachments;
    fx_rec(car_record)->boost = 0x0180;
    fx_rec(car_record)->distance = 0x1000;
    fx_rec(car_record)->flags8a = fx_work.course_flags;
    fx_rec(car_record)->laps = 0;
    fx_rec(car_record)->counted = 2;
    fx_rec(car_record)->segment = 1;
}


/*
 * @routine 04:A4ED FxCarMoveParts
 * WHAT IT DOES: Moves each part of car R8 with it: the part's offset
 * (+$3C/+$3E/+$40, in the car's axes) turned into world axes by the
 * matrix at $00E4 goes to +$36/+$38/+$3A; its position +$1E/+$20/+$22
 * becomes the car's ($2354/$2356/$2358) plus that, and its velocity
 * +$2E/+$30/+$32 eight times the change. A part with bit 10 of +$46 set
 * gets velocity 0 instead. The bytes after each jump back to the walk
 * are filed on their own (FxCarMovePartsAfterWalk, 04:A5E4, and
 * FxCarMovePartsAfterStill, 04:A601): no path reaches them.
 * HOW: R12 keeps R8 while R8 and R11 walk the offset and its turned copy;
 * the turn is three rows of FMULT, ROL; the change times 8 is LMULT by R6
 * = 8 (R4 takes the low word). The return address is kept on the R10
 * stack. The routine runs under CACHE (the code cache only; nothing the
 * C has to do).
 * Entry: R8 = the car's record; R10 = stack; R11 = return address. Exit:
 * R9 = 0; R8 = R12 = the car (R12 as on entry without parts); the others
 * from the last part; S, Z from R10; the last RAM address R10.
 */
FxCarMovePartsResult FxCarMoveParts(uint16_t entry_scratch_a, uint16_t entry_scratch_b, uint16_t car_record)
{
    uint16_t y;
    uint16_t car_y;
    uint16_t car_z;
    uint16_t parts;
    uint16_t half_x;
    uint16_t car_pos;
    uint16_t part_ptr;
    uint16_t fxpart_46;
    uint16_t new_part_x;
    uint16_t new_part_y;
    uint16_t new_part_z;
    uint16_t old_part_z;
    uint16_t steer_bias;
    uint16_t fxpart_world;
    uint16_t world_offset_y;

    parts = fx_rec(car_record)->parts;
    for (;;) {
        part_ptr = parts;
        if (part_ptr != 0) {
            fxpart_46 = fx_rec(part_ptr)->part_flags;
            if ((0x0400 & fxpart_46) == 0) {
                {                       /* its place in the car's axes turned by the car's matrix (FMULT, ROL) */
                    FxRecord *part = fx_rec(part_ptr);
                    const uint16_t *m = fx_work.object_matrix;
                    uint16_t local[3] = {part->part_local_x, part->part_local_y, part->part_local_z}, world[3];
                    int c;

                    for (c = 0; c < 3; c++)
                        world[c] = (uint16_t)((uint16_t)((uint32_t)((int32_t)(int16_t)local[2] * (int16_t)m[6 + c]) >> 15)
                                              + (uint16_t)((uint32_t)((int32_t)(int16_t)local[0] * (int16_t)m[c]) >> 15)
                                              + (uint16_t)((uint32_t)((int32_t)(int16_t)local[1] * (int16_t)m[3 + c]) >> 15));
                    part->part_world_x = world[0];
                    part->part_world_y = world[1];
                    part->part_world_z = world[2];
                }
                fxpart_world = fx_rec(part_ptr)->part_world_x;
                car_pos = fx_work.car_pos[0];
                half_x = fx_rec(part_ptr)->pos_x;
                new_part_x = (uint16_t)(fxpart_world + car_pos);
                fx_rec(part_ptr)->pos_x = new_part_x;
                fx_rec(part_ptr)->vel_x = (uint16_t)(uint32_t)((int32_t)(int16_t)(uint16_t)(new_part_x - half_x) * (int16_t)8);
                world_offset_y = fx_rec(part_ptr)->part_world_y;
                car_y = fx_work.car_pos[1];
                y = fx_rec(part_ptr)->pos_y;
                new_part_y = (uint16_t)(world_offset_y + car_y);
                fx_rec(part_ptr)->pos_y = new_part_y;
                fx_rec(part_ptr)->vel_y = (uint16_t)(uint32_t)((int32_t)(int16_t)(uint16_t)(new_part_y - y) * (int16_t)8);
                steer_bias = fx_rec(part_ptr)->part_world_z;
                car_z = fx_work.car_pos[2];
                old_part_z = fx_rec(part_ptr)->pos_z;
                new_part_z = (uint16_t)(steer_bias + car_z);
                fx_rec(part_ptr)->pos_z = new_part_z;
                entry_scratch_a = (uint16_t)(uint32_t)((int32_t)(int16_t)(uint16_t)(new_part_z - old_part_z) * (int16_t)8);
                fx_rec(part_ptr)->vel_z = entry_scratch_a;
                parts = fx_rec(part_ptr)->part_next;
                continue;
            } else {
                fx_rec(part_ptr)->vel_x = 0;
                fx_rec(part_ptr)->vel_y = 0;
                fx_rec(part_ptr)->vel_z = 0;
                parts = fx_rec(part_ptr)->part_next;
                continue;
            }
        } else {
            break;
        }
    }
    return (FxCarMovePartsResult){entry_scratch_a, entry_scratch_b, part_ptr};
}


/*
 * @routine 04:B9AC FxCarPose
 * WHAT IT DOES: Sets up the matrix at $00E4 for car R8 (from its angles,
 * negated: +$26, +$24, +$28 as angles 0-2, by FxMatrixFromAngles, then
 * FxMatrixTranspose04) and moves its parts with it (FxCarMoveParts from its
 * position, copied to $2354).
 * HOW: The negated angles go to $0020/$0022/$0024 (NOT, INC, SMS); R8 and
 * the return address are kept on the R10 stack.
 * Entry: R8 = the car's record; R10 = stack; R11 = return address. Exit:
 * as FxCarMoveParts leaves them (R11 = $BA00 for a car without parts); S,
 * Z from R10; the last RAM address R10.
 */
FxCarPoseResult FxCarPose(uint16_t car_record)
{
    uint16_t y;
    uint16_t c2;
    uint16_t s1;
    uint16_t s2;
    uint16_t yaw;
    uint16_t roll;
    uint16_t pitch;
    uint16_t half_x;
    uint16_t rom_at_2;
    uint16_t car_pos_z;
    uint16_t car_record_2;
    uint16_t last_part_ptr_2;
    uint16_t world_z_partial_sum;
    uint16_t last_part_velocity_z;

    yaw = fx_rec(car_record)->pitch;
    fx_work.angles[0] = (uint16_t)((uint16_t)~yaw + 1);
    pitch = fx_rec(car_record)->heading;
    fx_work.angles[1] = (uint16_t)((uint16_t)~pitch + 1);
    roll = fx_rec(car_record)->roll;
    fx_work.angles[2] = (uint16_t)((uint16_t)~roll + 1);
    { FxMatrixFromAnglesResult r_ = FxMatrixFromAngles(fx_work.object_matrix); s1 = r_.s1; c2 = r_.c2; s2 = r_.s2; rom_at_2 = r_.rom_at; };
    FxMatrixTranspose04(fx_work.object_matrix);
    car_record_2 = car_record;
    half_x = fx_rec(car_record_2)->pos_x;
    fx_work.car_pos[0] = half_x;
    y = fx_rec(car_record_2)->pos_y;
    fx_work.car_pos[1] = y;
    car_pos_z = fx_rec(car_record_2)->pos_z;
    fx_work.car_pos[2] = car_pos_z;
    { FxCarMovePartsResult r_ = FxCarMoveParts(s1, c2, car_record_2); last_part_velocity_z = r_.last_part_velocity_z; world_z_partial_sum = r_.world_z_partial_sum; last_part_ptr_2 = r_.last_part_ptr; };
    return (FxCarPoseResult){last_part_velocity_z, world_z_partial_sum, s2, last_part_ptr_2, rom_at_2};
}


/*
 * @routine 04:8CC6 FxCarNew
 * WHAT IT DOES: A program: makes a car from the script the S-CPU named at
 * $238E (a CarScript; the F-Type's for none): a $98-byte record from the
 * first pool (its handle back to $238E, 0 when there is no room), set up
 * from $2392, $0068/$002C/$002E (the position), $0022, $2390 and the
 * script's words, put on the front of the cars' list ($262E, +$74) and noted
 * at $2474; then FxCarFromScript and FxCarPose.
 * HOW: The record also gets +$96 = $2392, +$24 = $0022, +$64 = the old
 * $2390, +$66 = the script, +$0A = the car's handler (FX_HANDLER_CAR).
 */
void FxCarNew(void)
{
    uint16_t car = fx_work.record_arg;
    uint16_t record;
    const FxCarScript *script;
    FxRecord *r;

    if (car == CAR_NONE || car >= CAR_SCRIPTS)
        car = CAR_F_TYPE;
    record = FxPoolTake(FX_POOL_FIRST, 0x0098);
    fx_work.record_arg = record;
    if (!record)
        return;
    r = fx_rec(record);
    r->car_number = fx_work.car_attachments;
    r->pos_x = fx_work.vector_x;
    r->pos_y = fx_work.vector_y;
    r->pos_z = fx_work.vector_z;
    r->heading = fx_work.angles[1];
    r->flags64 = fx_work.amount;
    r->car_script = car;
    r->handler = fx_handler_word(FX_HANDLER_CAR);
    script = fx_car_script(car);
    fx_work.amount = (uint8_t)fx_work.not_menu ? script->amount_racing : script->amount;
    fx_work.car_frame = script->frame;
    r->push_offset_y = script->push_offset_y;
    r->push_offset_z = script->push_offset_z;
    r->flags16 = script->flags16;
    r->flags40 = script->flags40;
    r->mode = script->mode;
    r->touch_x = script->touch_x;
    r->touch_y = script->touch_y;
    r->touch_z = script->touch_z;
    fx_work.car_camera_points = script->camera_points;
    r->mass = script->mass;
    r->script = script->script;
    if (fx_work.cars)
        r->next_car = fx_work.cars;
    fx_work.cars = record;
    FxCarFromScript(record, script);
    fx_work.car_last = record;
    FxCarPose(record);
}


/*
 * @routine 04:BB17 FxCarHit
 * WHAT IT DOES: The damage from car R8's hit this step. Nothing for a car
 * with bit 3 of +$64 set; +$62 = 0 for one with any of bits $2201 of +$40
 * (or bit 9 of +$8A, decoded from the ROM bytes and not reached in the
 * traces so far). Otherwise +$62 = the hit's y ($2336) / 4, and the impact
 * is |that| (a quarter of it when +$44 is below 2; 0 when +$30 is negative)
 * plus |hit x| / 8 and |hit z| / 8, scaled by $2678 (FMULT), halved for a
 * car with contacts; it is added to $263E (cleared first when $263C is 0).
 * With $263C set, half the sum, when 16 or more (96 at most, decoded from
 * the ROM bytes and not reached in the traces so far), is added to the
 * damage +$82 and sets bit 7 of +$40 (below 24), bit 7 of +$70 and bit 6 of
 * +$40 (below 56) or bit 5 (else); bit 5 for the player's car ($2476) also
 * pushes the cars near it apart (FxSpreadCars). Damage of $200 or more sets
 * bit 0 of +$40.
 * HOW: DIV2s for the halvings, CMP and the sign for the limits; the hit
 * sum is LM, ADD, SBK. R11 is kept on the R10 stack around FxSpreadCars.
 * Entry: R8 = the car's record; R10 = stack; R11 = return address. Exit:
 * R1 = the impact (halved); R2, R0 and the flags from the last test; the
 * last RAM address the last field changed.
 */
FxCarHitResult FxCarHit(uint16_t spread_in, uint16_t car_y_in, uint16_t prior_car_z, uint16_t car_record, uint16_t prior_other_car)
{
    uint16_t hit;
    uint16_t list;
    uint16_t hit_y;
    uint16_t hit_z;
    uint16_t hit_on;
    uint16_t flags40;
    uint16_t hit_sum;
    uint16_t fxcar_44;
    uint16_t fxcar_64;
    uint16_t fxrec_82;
    uint16_t direction;
    uint16_t flags40_2;
    uint16_t flags40_3;
    uint16_t flags40_4;
    uint16_t flags40_5;
    uint16_t flags40_6;
    uint16_t hit_scale;
    uint16_t hit_x_abs;
    uint16_t hit_y_abs;
    uint16_t hit_z_abs;
    uint16_t fxrec_82_2;
    uint16_t player_car;
    uint16_t car_speed_y;
    uint16_t damage_step;
    uint16_t impact_base;
    uint16_t car_flags_8a;
    uint16_t hit_sum_total;
    uint16_t hit_y_quarter;
    uint16_t impact_scaled;
    uint16_t impact_sum_xy;

    fxcar_64 = fx_rec(car_record)->flags64;
    if ((8 & fxcar_64) == 0) {
        flags40 = fx_rec(car_record)->flags40;
        if ((0x2201 & flags40) == 0) {
            car_flags_8a = fx_rec(car_record)->flags8a;
            if ((0x0200 & car_flags_8a) == 0) {
                hit_y = fx_work.hit[1];
                hit_y_quarter = fx_div2(fx_div2(hit_y));
                fx_rec(car_record)->impact = hit_y_quarter;
                hit_y_abs = hit_y_quarter;
                if (!(hit_y_quarter & 0x8000)) {
                } else {
                    hit_y_abs = (uint16_t)((uint16_t)~hit_y_abs + 1);
                }
                fxcar_44 = fx_rec(car_record)->flags44;
                if (!((uint16_t)(fxcar_44 - 2) & 0x8000)) {
                } else {
                    hit_y_abs = fx_div2(fx_div2(hit_y_abs));
                }
                impact_base = hit_y_abs;
                car_speed_y = fx_rec(car_record)->vel_y;
                if (!(car_speed_y & 0x8000)) {
                } else {
                    impact_base = 0;
                }
                hit = fx_work.hit[0];
                hit_x_abs = hit;
                if (!(hit & 0x8000)) {
                } else {
                    hit_x_abs = (uint16_t)((uint16_t)~hit_x_abs + 1);
                }
                impact_sum_xy = (uint16_t)(impact_base + fx_div2(fx_div2(fx_div2(hit_x_abs))));
                hit_z = fx_work.hit[2];
                hit_z_abs = hit_z;
                if (!(hit_z & 0x8000)) {
                } else {
                    hit_z_abs = (uint16_t)((uint16_t)~hit_z_abs + 1);
                }
                hit_scale = fx_work.hit_scale;
                impact_scaled = (uint16_t)((uint32_t)((int32_t)(int16_t)(uint16_t)(impact_sum_xy + fx_div2(fx_div2(fx_div2(hit_z_abs)))) * (int16_t)hit_scale) >> 16);
                list = fx_rec(car_record)->contacts;
                if (list == 0) {
                } else {
                    impact_scaled = fx_div2(impact_scaled);
                }
                hit_on = fx_work.hit_on;
                if (hit_on != 0) {
                } else {
                    fx_work.hit_sum = 0;
                }
                hit_sum = fx_work.hit_sum;
                hit_sum_total = (uint16_t)(hit_sum + impact_scaled);
                fx_work.hit_sum = hit_sum_total;
                if (hit_on != 0) {
                    damage_step = fx_div2(hit_sum_total);
                    if (!((uint16_t)(damage_step - 0x0010) & 0x8000)) {
                        if ((uint16_t)(damage_step - 0x0060) & 0x8000) {
                        } else {
                            damage_step = 0x0060;
                        }
                        fxrec_82 = fx_rec(car_record)->damage;
                        fx_rec(car_record)->damage = (uint16_t)(fxrec_82 + damage_step);
                        if ((uint16_t)(damage_step - 0x0018) & 0x8000) {
                            flags40_2 = fx_rec(car_record)->flags40;
                            fx_rec(car_record)->flags40 = (flags40_2 | 0x0080);
                        } else {
                            direction = fx_rec(car_record)->direction;
                            fx_rec(car_record)->direction = (direction | 0x0080);
                            if ((uint16_t)(damage_step - 0x0038) & 0x8000) {
                                flags40_3 = fx_rec(car_record)->flags40;
                                fx_rec(car_record)->flags40 = (flags40_3 | 0x0040);
                            } else {
                                flags40_4 = fx_rec(car_record)->flags40;
                                fx_rec(car_record)->flags40 = (flags40_4 | 0x0020);
                            }
                        }
                        flags40_5 = fx_rec(car_record)->flags40;
                        if ((flags40_5 & 0x0020) == 0) {
                        } else {
                            player_car = fx_work.player1;
                            if (player_car != car_record) {
                            } else {
                                { FxSpreadCarsResult r_ = FxSpreadCars(spread_in, car_record); spread_in = r_.spread_value_out; car_y_in = r_.car_y_out; prior_car_z = r_.car_z_out; prior_other_car = r_.other_car_out; };
                            }
                        }
                        fxrec_82_2 = fx_rec(car_record)->damage;
                        if ((uint16_t)(fxrec_82_2 - 0x0200) & 0x8000) {
                        } else {
                            flags40_6 = fx_rec(car_record)->flags40;
                            fx_rec(car_record)->flags40 = (1 | flags40_6);
                        }
                    } else {
                    }
                } else {
                }
                return (FxCarHitResult){spread_in, car_y_in, prior_car_z, prior_other_car};
            } else {
                fx_rec(car_record)->impact = 0;
                return (FxCarHitResult){spread_in, car_y_in, prior_car_z, prior_other_car};
            }
        } else {
            fx_rec(car_record)->impact = 0;
            return (FxCarHitResult){spread_in, car_y_in, prior_car_z, prior_other_car};
        }
    } else {
        return (FxCarHitResult){spread_in, car_y_in, prior_car_z, prior_other_car};
    }
}

