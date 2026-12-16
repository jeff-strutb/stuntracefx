/*
 * fx_motion.c: the Super FX code of asm/stuntracefx/object/fx_motion.asm, written from it by
 * the generator.
 *
 * fx_motion.asm: the Super FX moves an object's record by its velocity.
 *
 * A record (R8) holds a velocity at +$2E/+$30/+$32 and the position it
 * moves at +$1E/+$20/+$22; an object of kind 6 (R1) also has a second pair,
 * a rate at +$34/+$36/+$38 for the three words at +$24/+$26/+$28. Bit 3 of
 * +$1C halves every step.
 * C: src/stuntracefx/object/fx_motion.c.
 */

#include "fx/fx.h"

/*
 * @routine 04:95BE FxRecordMove
 * Adds the record's velocity / 8 to its place (/ 16 when bit 3 of +$1C is set); an object of kind 6 also turns by
 * its rates (halved when the bit is set). The halvings are DIV2 (rounding toward minus infinity, -1 to 0) once per
 * halving. Gives back the place just past the last rate read (the chip's R5, which the callers carry on).
 */
static uint16_t record_step(uint16_t v, int halvings)
{
    while (halvings--)
        v = fx_div2(v);
    return v;
}

uint16_t FxRecordMove(uint16_t object_kind, uint16_t record)
{
    FxRecord *r = fx_rec(record);
    int slow = (r->flags1c & 8) != 0;

    r->pos_x = (uint16_t)(record_step(r->vel_x, 3 + slow) + r->pos_x);
    r->pos_y = (uint16_t)(record_step(r->vel_y, 3 + slow) + r->pos_y);
    r->pos_z = (uint16_t)(record_step(r->vel_z, 3 + slow) + r->pos_z);
    if (object_kind != 6)
        return (uint16_t)(record + offsetof(FxRecord, vel_z) + 2);
    r->heading = (uint16_t)(record_step(r->heading_rate, slow) + r->heading);
    r->pitch = (uint16_t)(record_step(r->pitch_rate, slow) + r->pitch);
    r->roll = (uint16_t)(record_step(r->roll_rate, slow) + r->roll);
    return (uint16_t)(record + offsetof(FxRecord, roll_rate) + 2);
}
