/*
 * fx_points.h: a collision model's points (fx_points.c).
 */
#ifndef STUNTRACEFX_FX_POINTS_H
#define STUNTRACEFX_FX_POINTS_H

#include <stdint.h>

#include "fx/fx_models.h"

/* The points of a collision model in its frame `frame`, the first `max` of them; their number. */
int fx_model_points(const FxModel *model, uint16_t frame, int16_t (*out)[3], int max);

/* The same into the point table FxCollideModel reads. */
void FxModelPoints(const FxModel *model, uint16_t frame);

#endif
