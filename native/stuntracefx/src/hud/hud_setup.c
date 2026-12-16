/*
 * hud_setup.c: the race HUD's state set up after its graphics are loaded:
 * the right box by the mode (best time, special time or score, the rank and
 * the tries), the HUD's positions; for two players the split screen's.
 */
#include <string.h>

#include "audio/sound.h"
#include "data/race_tables.h"
#include "fx/fx.h"
#include "hud/hud.h"
#include "menu/menu.h"
#include "race/race.h"
#include "save/save.h"
#include "system/chip.h"
#include "system/state.h"
#include "video/picture.h"
#include "video/screen_pieces.h"
#include "video/video.h"

enum { UNPACK_ROOM = 0xC000 /* the chip's RAM from the unpack area on */ };

/* The best time the right box shows: minutes, seconds, hundredths, BCD. */
static void best_time(uint8_t min, uint8_t sec, uint8_t hund)
{
    g.hud_best[0] = min;
    g.hud_best[1] = sec;
    g.hud_best[2] = hund;
    g.hud_box = HUD_BOX_BEST_TIME;
}

/* @routine 03:DF10 HudBestTimeDigits: a packed time as the best time. */
void HudBestTimeDigits(uint16_t packed)
{
    uint16_t min, sec, hund;

    TimeUnpackBcd(packed, &min, &sec, &hund);
    best_time((uint8_t)min, (uint8_t)sec, (uint8_t)hund);
}

static void no_time(void)
{
    g.hud_box = HUD_BOX_NO_TIME;
}

/* HUD mode 3: returns 1 to go on as mode 0. */
static int mode_all(void)
{
    if (g.race_skipped)
        return 1;
    g.hud_marker_x = 0xEC;
    palettes.target = 0x7FFF;
    if (g.time_override) {
        /* @routine 03:DEFD RecordOffsetAllCourses ((course - $14) * 5) is
           this index: the override runs courses $14-$16 */
        uint16_t t = save.special[g.course - 0x14].time;

        if (t == 0xFFFF)
            no_time();
        else
            HudBestTimeDigits(t);
        return 0;
    }
    if (g.record_times[0] == 0xFFFF) {
        no_time();
        return 0;
    }
    best_time(g.record_bcd[2][2], g.record_bcd[2][1], g.record_bcd[2][0]);
    return 0;
}

/* HUD mode 1 (Stunt Trax). */
static void mode_stunt(void)
{
    if (g.hud_blank) {
        uint16_t t;

        palettes.target = 0x7FFF;
        g.hud_marker_x = 0xAC;
        t = save.stunt[g.course - 0x17].time;  /* Stunt Trax: courses $17-$1A */
        if (t == 0xFFFF)
            no_time();
        else
            HudBestTimeDigits(t);
        return;
    }
    g.hud_time_hidden = 1;
    g.hud_box = HUD_BOX_STARS;
    palettes.target = 0x2127;
}

/* HUD modes 0 (Speed Trax) and 2 (Battle Trax). */
static void mode_speed_battle(int speed)
{
    if (speed) {
        g.hud_marker_x = 0xEC;
    }
    if (g.race_skipped) {
        g.hud_box = HUD_BOX_DASHES;
        g.hud_time_hidden = 1;
    } else {
        g.hud_rank = g.player_rank[0];
        g.hud_rest = g.tries_left;
        g.hud_box = HUD_BOX_RANK_REST;
        if (g.time_override) {
            palettes.target = 0x3947;
            return;
        }
    }
    palettes.target = 0x7FFF;
}

/*
 * @routine 03:DECA RaceHudSetup
 * WHAT IT DOES: The one-player race HUD after its graphics: nothing out of
 * sight, the mode's right box, the scrolls, the HUD's
 * positions and the raster chain; the race's variables reset. The per-line
 * gradient tables the original built here are the video side's.
 */
void RaceHudSetup(void)
{
    (void)SoundFromTableD89();
    fx_work.shade_base = FX_SHADE_BASE_HUD;
    course_pieces_hide();
    g.hud_time_hidden = g.hud_boost_hidden = 0;
    g.hud_gauges_held = 0;
    g.hud_box = HUD_BOX_NONE;
    g.hud_lamp_lights = g.hud_lamp_go = g.hud_lamp_hidden = g.hud_lamp_slid = 0;
    g.hud_map_hidden = 0;
    g.hud_dots = 0;
    switch (g.hud_mode) {
    case 3:
        if (mode_all())
            mode_speed_battle(1);
        break;
    case 1:
        mode_stunt();
        break;
    case 0:
        mode_speed_battle(1);
        break;
    default:
        mode_speed_battle(0);
        break;
    }
    pic.bg[0].scroll_x = 0;
    pic.bg[0].scroll_y = (int16_t)0xFFEF;
    pic.bg[1].scroll_x = 0;
    pic.bg[1].scroll_y = 0x0080;
    g.raster_chain = RASTER_ONE_PLAYER;
    g.gauge_place[4] = 0xC4;
    g.gauge_place[6] = 0x93;
    g.hud_map_origin_x[0] = 0x2A;
    g.hud_map_y_b = 0x7A;
    g.hud_panel_b_x = 0x00;
    g.hud_slide = 0xE0;
    g.gauge_place[0] = 0x50;
    g.gauge_place[2] = 0xB8;
    g.fx_upload_stage = 0;
    g.fx_screen_mode = 0x03;
    fx_work.screen_clear = 1;
    RaceVarsReset();
}

/*
 * @routine 03:E6FA RaceHudSetupTwoPlayers
 * WHAT IT DOES: The two-player race HUD: the course screen's set-up, the
 * readouts' state cleared and the split screen's art.
 */
void RaceHudSetupTwoPlayers(void)
{
    fx_work.shade_base = FX_SHADE_BASE_RACE;
    g.fx_screen_mode = 0x01;
    fx_work.screen_clear = 2;
    MenuCourseScreenSetup();
    PaletteCourseLoad(g.course);
    /* the two-player readouts' state (hud/race_two_readouts.c): nothing drawn or put away yet */
    memset(g.hud_two_time, 0, sizeof g.hud_two_time);
    memset(g.hud_two_dots, 0, sizeof g.hud_two_dots);
    memset(g.hud_two_gauges_held, 0, sizeof g.hud_two_gauges_held);
    memset(g.hud_two_gauges_off, 0, sizeof g.hud_two_gauges_off);
    memset(g.hud_two_panel_off, 0, sizeof g.hud_two_panel_off);
    g.hud_lamp_lights = g.hud_lamp_go = g.hud_lamp_slid = 0;
    /* the split screen's sprite art: the sprites' characters $A0 on */
    race_art_write(RACE_ART_SPRITES + 0x0A0, fx_ram + FX_UNPACK_AREA, race_block_unpack(RACE_BLOCK_SPLIT_ART, fx_ram + FX_UNPACK_AREA, UNPACK_ROOM));
    RaceVarsReset();
}
