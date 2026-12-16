/*
 * fx_points.c: a collision model's points, the Super FX code of
 * asm/stuntracefx/render/fx_points.asm.
 *
 * A collision model's commands are its points: lists of byte points, mirrored or not, jumps, and jumps by the model's
 * frame. Anything else ends them.
 *
 * The table is FxWork's collide_points ($2488), 70 points; points past them
 * are not kept.
 */

#include <stddef.h>

#include "fx/fx.h"
#include "fx/render/fx_points.h"

enum { JUMP_LIMIT = 64 };

int fx_model_points(const FxModel *model, uint16_t frame, int16_t (*out)[3], int max)
{
    const FxModelCmd *cmd = fx_cmd(model->commands);
    int n = 0, walk;

    for (walk = 0; cmd && walk < JUMP_LIMIT; walk++) {
        if (cmd->op == FXM_POINTS && cmd->bytes) {
            for (unsigned i = 0; i < cmd->count; i++) {
                FxModelPoint p = fx_cmd_point(cmd, i);

                if (n < max)
                    out[n][0] = p.x, out[n][1] = p.y, out[n][2] = p.z, n++;
                if (cmd->mirrored && n < max)
                    out[n][0] = (int16_t)-p.x, out[n][1] = p.y, out[n][2] = p.z, n++;
            }
            cmd = fx_cmd(cmd->next);
        } else if (cmd->op == FXM_BY_FRAME) {
            cmd = frame < cmd->count ? fx_cmd_target(cmd, frame) : NULL;
        } else if (cmd->op == FXM_JUMP) {
            cmd = fx_cmd(cmd->next);
        } else {
            break;
        }
    }
    return n;
}

/*
 * @routine 04:A154 FxModelPoints
 * Unpacks a collision model's points into the point table, three words (x, y, z) a point; `frame` is the model's
 * frame (its record's frame).
 */
void FxModelPoints(const FxModel *model, uint16_t frame)
{
    enum { POINTS = sizeof fx_work.collide_points / sizeof fx_work.collide_points[0] / 3 };
    int16_t points[POINTS][3];
    int n = fx_model_points(model, frame, points, POINTS);

    for (int i = 0; i < n; i++)
        for (int c = 0; c < 3; c++)
            fx_work.collide_points[3 * i + c] = (uint16_t)points[i][c];
}
