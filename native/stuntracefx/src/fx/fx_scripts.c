/*
 * fx_scripts.c: the cars' scripts, and each course's script and track table, used as their files have them
 * (data/formats/fx.h).
 */
#include "data/object_tables.h"
#include "data/tables.h"
#include "fx/fx_scripts.h"

static DataTable CARS = DATA_TABLE("fx/cars"), COURSES = DATA_TABLE("fx/courses");
static const SrfxCarsFile *cars;
static CourseScript courses[SRFX_COURSE_SCRIPTS];   /* each one's places in the file */

void fx_scripts_load(void)
{
    const SrfxCoursesFile *f;
    const CourseEntry *entries;
    const TrackPoint *points;
    int i;

    cars = fx_file_load(&CARS, "FXCR", sizeof *cars);
    f = fx_file_load(&COURSES, "FXCO", sizeof *f);
    entries = (const CourseEntry *)(f + 1);
    points = (const TrackPoint *)(entries + f->entries);
    for (i = 0; i < SRFX_COURSE_SCRIPTS; i++) {
        const SrfxCourse *c = &f->course[i];

        courses[i].entry = entries + c->entry_first;
        courses[i].track = (TrackTable){(uint16_t)c->point_count, points + c->point_first};
        courses[i].track_id = (uint16_t)(i + 1);    /* its number and 1, the menu's the last */
    }
}

const FxCarScript *fx_car_script(uint16_t car)
{
    return &cars->car[car > CAR_NONE && car < CAR_SCRIPTS ? car : CAR_F_TYPE];
}

const CourseScript *course_script(uint8_t course) { return &courses[course < SRFX_COURSES ? course : 0]; }
const CourseScript *course_menu_script(void) { return &courses[SRFX_COURSES]; }

const TrackTable *track_table(uint16_t id)
{
    static const TrackTable none;

    return id && id <= SRFX_COURSE_SCRIPTS ? &courses[id - 1].track : &none;
}

TrackPoint track_point(uint16_t id, uint16_t number)
{
    const TrackTable *t = track_table(id);

    return number && number <= t->count ? t->point[number - 1] : (TrackPoint){0, 0, 0, 0};
}
