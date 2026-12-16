/*
 * course_screen.c: the two-player race screen's set-up from the course
 * menu's side: the course's small picture and the gauges' and map's places.
 */
#include <stdint.h>

#include "audio/sound.h"
#include "data/menu_tables.h"
#include "menu/menu.h"
#include "race/race.h"
#include "system/chip.h"
#include "system/state.h"
#include "video/video.h"

/*
 * @routine 0B:FA24 MenuCourseScreenSetup
 * WHAT IT DOES: Sets up the two-player race screen: the two players' sounds,
 * the course's picture unpacked ($1D:D970) and its rows to the art, the
 * the two players' picture work (stage 8), upload stage $0C, the gauges' and map's places; then the
 * gradient.
 */
void MenuCourseScreenSetup(void)
{
    SoundPairFromTable();
    menu_picture_unpack(MENU_PIC_COURSE_PICTURES, unpack_buffer, UNPACK_ROOM);
    race_course_picture_write();
    g.picture_work = PICTURE_WORK_TWO_PLAYERS;    /* the original's stage $08 */
    g.fx_upload_stage = 0x000C;
    g.gauge_place[0] = 0xB0;            /* $0E0E */
    g.gauge_place[2] = 0x1C;            /* $0E10 */
    g.gauge_place[4] = 0x18;            /* $0E12 */
    g.gauge_place[6] = 0x5A;            /* $0E14 */
    g.hud_map_origin_x[0] = 0xB7;       /* $0E09 */
    g.hud_map_y_b = 0x3C;               /* $0E0C */
    g.gauge_place[1] = 0x10;            /* $0E0F */
    g.gauge_place[3] = 0x84;            /* $0E11 */
    g.gauge_place[5] = 0x68;            /* $0E13 */
    g.gauge_place[7] = 0xC2;            /* $0E15 */
    g.hud_map_origin_x[1] = 0x45;       /* $0E0A */
    g.hud_map_y_a = 0xA4;               /* $0E0D */
    GradientSetup();
}
