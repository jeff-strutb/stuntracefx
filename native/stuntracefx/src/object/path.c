/*
 * path.c: objects (the camera directors) that follow a path of commands in
 * the path table (data/object_tables). The object's +$29 is its next command
 * there; the commands act on the object and on the camera its +$4F
 * links to.
 */
#include "object/object.h"

/* One halving that rounds negative results toward zero. */
static uint16_t halve(uint16_t v)
{
    uint16_t r = (uint16_t)((v >> 1) | (v & 0x8000));

    return (r & 0x8000) ? (uint16_t)(r + (v & 1)) : r;
}

/*
 * @routine 08:88D8 ObjectPathCommand
 * WHAT IT DOES: Runs the object's next path command: 3 places the camera
 * and stops the object; 2 sets the camera's mode; 1 sets a step count and
 * the velocity toward a target in 2^n frames. Returns 1 for an unknown
 * command, 0 otherwise.
 */
int ObjectPathCommand(Object *o)
{
    const SrfxPathCommand *cmd = camera_path_command(o->director.path);
    Camera *cam = camera_of(o->link);

    if (cmd->kind == SRFX_PATH_PLACE) {
        for (int i = 0; i < 3; i++) {
            cam->place_base[i] = cmd->v[i];
            cam->place[i] = cam->place_base[i];
        }
        o->vx = o->vy = o->vz = 0;
        o->director.steps = 0;
    } else if (cmd->kind == SRFX_PATH_MODE) {
        cam->mode = cmd->value;
    } else if (cmd->kind == SRFX_PATH_MOVE) {
        uint16_t diff[3];
        unsigned n = cmd->shift;

        o->director.steps = cmd->value;
        for (int i = 0; i < 3; i++)
            diff[i] = (uint16_t)(cmd->v[i] - cam->place_base[i]);
        while (n--)
            for (int i = 0; i < 3; i++)
                diff[i] = halve(diff[i]);
        o->vx = diff[0];
        o->vy = diff[1];
        o->vz = diff[2];
    } else {
        return 1;
    }
    o->director.path++;
    return 0;
}

/*
 * @routine 08:88C7 ObjectPathStart
 * WHAT IT DOES: Starts the object on path `path` and runs its first command.
 */
int ObjectPathStart(Object *o, CameraPath path)
{
    o->director.path = camera_path_start(path);
    return ObjectPathCommand(o);
}
