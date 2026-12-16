/*
 * course_script.c: the course script: the byte-coded list of objects and
 * settings a course starts with.
 */
#include <string.h>

#include "data/object_tables.h"
#include "fx/fx.h"
#include "object/object.h"
#include "system/state.h"

/* A bare object for the script's directors: kept in `slot`, running from
   the entry's handler, linked to camera `link`. */
static void bare_object(const CourseEntry *entry, uint16_t *slot, uint16_t link)
{
    ObjRef r = ObjectAlloc();
    Object *o;

    if (!r) {
        CrashGreen();
        return;
    }
    o = obj_at(r);
    ObjectInit(o);
    *slot = r;
    o->timer = 3;
    o->link = link;
    o->handler = entry->handler;
    o->handler_bank = entry->handler_bank;
}

/*
 * @routine 08:801C CourseScriptRun
 * WHAT IT DOES: Runs a course's script (data/object_tables.h). Each entry
 * starts with its command (the original's offset of its handler in the table
 * at $08:8000; the table's handlers are the cases here). Spawns objects,
 * sets the course's flags and placing tables, empties the pools; the end
 * entry leaves the course's track table for the Super FX.
 */
void CourseScriptRun(const CourseScript *script)
{
    const CourseEntry *entry;

    for (entry = script->entry;; entry++) {
        Object *o;

        switch (entry->command) {
        case SCRIPT_SPAWN:
            ObjectSpawnFromScript(entry);
            break;
        case SCRIPT_SPAWN_FLAGGED:
            o = ObjectSpawnFromScript(entry);
            o->depth_lift |= 0x01;
            break;
        case SCRIPT_SPAWN_NUMBERED:
            o = ObjectSpawnFromScript(entry);
            o->script_args.entry_link = entry->link;
            o->script_args.number = ++g.spawn_counter;
            break;
        case SCRIPT_SPAWN_COUNTED:
            o = ObjectSpawnFromScript(entry);
            o->script_args.count = entry->count;
            o->shown_frame = (uint8_t)(entry->count | 0x80);
            o->script_args.step = entry->step;
            o->script_args.counter = entry->counter;
            break;
        case SCRIPT_CLEAR:
            memset(objects.bucket_head, 0, sizeof objects.bucket_head);
            g.spawn_mirror = 0;
            g.spawn_counter = 0;
            objects.place_count = 0;
            objects.list_length = 0;
            fx_work.course_flags = 0;
            g.course_flags = 0;
            fx_work.drive_level = g.course;
            g.frame_record_count = 0;
            g.course_options = 0;
            g.rivals_left = 0;            /* and pace_signal, the same byte */
            ObjectPoolInit();
            break;
        case SCRIPT_MIRROR:
            g.spawn_mirror = entry->heading;
            break;
        case SCRIPT_SPAWN_CAR: {
            uint16_t n;

            if (g.hud_mode == 3 && (entry->player & 0x1C))
                break;
            o = ObjectSpawnFromScript(entry);
            if (entry->player & 0x01)
                g.player_car = obj_ref(o);
            if (entry->player & 0x02)
                g.player2_car = obj_ref(o);
            o->timer = 4;
            o->heading = entry->heading;
            o->car.car_script = entry->link;
            n = objects.place_count;    /* bytes: two an object, at most four */
            if (n != 0x0008) {
                objects.place_count = (uint16_t)(n + 2);
                objects.place_objects[n / 2] = obj_ref(o);
                objects.place_objects[n / 2 + 1] = 0;
            }
            break;
        }
        case SCRIPT_PLACE: {
            uint16_t *e = objects.place_table[(uint8_t)(entry->number - 1)];

            e[0] = entry->x;
            e[1] = entry->y;
            e[2] = entry->z;
            e[3] = (uint16_t)((e[3] & 0xFF00) | entry->heading);
            break;
        }
        case SCRIPT_COURSE_FLAGS: {
            uint16_t flags = (uint16_t)(g.course_flags | entry->value);

            fx_work.course_flags = flags;
            g.course_flags = flags;
            break;
        }
        case SCRIPT_OPTIONS:
            g.course_options = entry->value;
            break;
        case SCRIPT_DIRECTOR_1:
            bare_object(entry, &g.director[0], LINK_CAMERA_1);
            break;
        case SCRIPT_DIRECTOR_2:
            bare_object(entry, &g.director[1], LINK_CAMERA_2);
            break;
        default:                        /* SCRIPT_END: the loader takes no other command */
            fx_work.track_table = script->track_id;
            return;
        }
    }
}
