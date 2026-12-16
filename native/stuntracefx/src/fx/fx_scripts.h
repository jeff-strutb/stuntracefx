/*
 * fx_scripts.h: the cars' scripts and the courses the builder converted (data/formats/fx.h, fx_scripts.c).
 */
#ifndef STUNTRACEFX_FX_SCRIPTS_H
#define STUNTRACEFX_FX_SCRIPTS_H

#include <stdint.h>

#include "data/formats/fx.h"
#include "data/fx_data.h"        /* the perspective scales, sprays and particle frames */
#include "fx/fx.h"
#include "fx/fx_models.h"
#include "fx/fx_rt.h"

/* data/fx/cars and data/fx/courses loaded (object_tables_load) */
void fx_scripts_load(void);

/* the script of a car (CarScript); the F-Type's for none */
const FxCarScript *fx_car_script(uint16_t car);

/* A car's physics parameters, copied to FxWork's param_hit to param_jump as the car is stepped */
static inline void fx_car_params(const FxCarTuning *t)
{
    fx_work.param_hit = t->hit;
    fx_work.param_push = t->push;
    fx_work.param_bounce = t->bounce;
    fx_work.param_thrust_boost = t->thrust_boost;
    fx_work.param_thrust = t->thrust;
    fx_work.param_reverse = t->reverse;
    fx_work.param_wheel_drag = t->wheel_drag;
    fx_work.param_turn_grip = t->turn_grip;
    fx_work.steer_rate = t->steer_rate;
    fx_work.steer_rate2 = t->steer_rate2;
    fx_work.steer_max = t->steer_max;
    fx_work.steer_max2 = t->steer_max2;
    fx_work.steer_back = t->steer_back;
    fx_work.param_grip_free = t->grip_free;
    fx_work.param_grip_slide = t->grip_slide;
    fx_work.param_spin_damp = t->spin_damp;
    fx_work.param_lift = t->lift;
    fx_work.param_grip_side = t->grip_side;
    fx_work.param_grip_ahead = t->grip_ahead;
    fx_work.hit_scale = t->hit_scale;
    fx_work.param_speed_cap = t->speed_cap;
    fx_work.param_slide_limit = t->slide_limit;
    fx_work.param_jump = t->jump;
}

/* how a part pushes where it is put (FxPushAtVariant): a car's param_push */
enum {
    FX_PUSH_AT_4 = 0, FX_PUSH_AT_2 = 2, FX_PUSH_AT_1 = 4, FX_PUSH_AT_HALF = 6,
    FX_PUSH_AT_QUARTER = 8, FX_PUSH_AT_4_TWIST = 10
};


#endif
