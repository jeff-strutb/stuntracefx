/*
 * dispatch.c: what a jump through a register to none of its known places does. The jumps themselves are switches:
 * the model commands in model.c's model_run, the physics' two (FxRecordHandler, FxPushAtVariant) in
 * fx/object/fx_physics.c, and FxCarFollowCourse in fx/race/fx_drive.c.
 */

#include "fx/fx.h"

#include <stdio.h>
#include <stdlib.h>

void fx_bad_dispatch(uint16_t at)
{
    fprintf(stderr, "Super FX: a jump to $%04X, none of its known places\n", at);
    abort();
}

