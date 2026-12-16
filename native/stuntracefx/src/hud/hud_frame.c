/*
 * hud_frame.c: the HUD's part of a race frame: what the readouts show (the
 * time, the speed, the rank, the gauges, the map's dots; drawn by
 * hud/race_readouts.c and race_two_readouts.c), the panels that slide on
 * and off the screen and what is put out of sight.
 *
 * Not converted, nothing reaches it: SlideOutWobble (7E:E190).
 */
#include "audio/sound.h"
#include "fx/fx.h"
#include "hud/hud.h"
#include "object/object.h"
#include "race/race.h"
#include "system/chip.h"
#include "system/state.h"
#include "data/race_tables.h"
#include "video/video.h"

/*
 * @routine 7E:B00C HudDrawTime
 * WHAT IT DOES: Counts down the HUD's hold timer; unless the HUD is
 * blanked, on the split screen takes the race time the half's readout shows.
 */
void HudDrawTime(void)
{
    if (g.hud_mode != 0x01) {
        if (g.hud_hold != 0) {
            g.hud_hold--;
            if (!g.hud_blank)
                return;
        }
    } else if (!g.hud_blank) {
        return;
    }
    if (g.split_screen) {               /* the two-player readouts' (hud/race_two_readouts.c): this half's */
        int p = g.time_sprite_base / 4 >= 64;

        g.hud_two_time[p][0] = (uint8_t)(g.clock_minutes & 0x0F);
        g.hud_two_time[p][1] = (uint8_t)g.clock_seconds;
        g.hud_two_time[p][2] = (uint8_t)(g.clock_fraction >> 8);
    }
}

/* @routine 7E:E7BA HudDrawValueB, E7C6 HudDrawValueC: the two-player readouts' speeds (hud/race_two_readouts.c). */
void HudDrawValueB(void)
{
    if (g.split_screen)
        g.hud_two_speed[0] = g.status_level[0];
}

void HudDrawValueC(void)
{
    if (g.split_screen)
        g.hud_two_speed[1] = g.status_level[1];
}

/* the two-player readouts' gauges (hud/race_two_readouts.c): player p's as drawn */
static void two_gauges_held(int p)
{
    g.hud_two_gauges_held[p] = 1;
    g.hud_two_damage[p] = g.gauge_one[p];
    g.hud_two_damage_at[p] = (uint16_t)(g.gauge_place[2 + p] << 8 | g.gauge_place[p]);
    g.hud_two_boost[p] = g.kept_enable[p];
    g.hud_two_boost_at[p] = (uint16_t)(g.gauge_place[6 + p] << 8 | g.gauge_place[4 + p]);
}

/* @routine 7E:E7FC HudDigitSprites62: the rank the one-player readout shows. */
void HudRankTake(void)
{
    g.hud_rank = g.time_override ? 0x01 : g.player_rank[0];
}

/* @routine 09:C072 HudCountUp19EC: an object's flag set, the count up, sound $3C. */
void StuntScoreUp(Object *o)
{
    uint8_t v = g.stunt_score_high;

    o->bonus_marker.state |= MARKER_SCORED;
    v = (uint8_t)(((v & 0x0F) == 9) ? ((v & 0xF0) + 0x10) : (v + 1));
    if ((v & 0xF0) == 0xA0)
        v = 0;
    g.stunt_score_high = v;
    sound_play(SND_STUNT_SCORE);
}

/* @routine 09:C0AB HudCountMove19EECopy */
void HitsToScoreAdd(void)
{
    g.stunt_score_add = g.hits_bcd;     /* the original's 16-bit copy: the hundreds too */
    g.hits_bcd = 0;
}

/* @routine 09:C08E HudCountMove19EE: unless time-up is shown ($0E59): sound $35, the record's lift, the count moved. */
void HitsCollect(uint16_t rec)
{
    if (g.time_up_shown)
        return;
    sound_play(SND_SCORE);
    GsuRecordBoostRaise(rec, 0x7F);
    GsuRecordRepair(rec, 0x7F);
    HitsToScoreAdd();
}

/*
 * @routine 7E:EE46 HudGaugesPanelA
 * WHAT IT DOES: The second player's gauges, on the split screen.
 */
void HudGaugesPanelA(void)
{
    if (g.split_screen)
        two_gauges_held(1);
}

/*
 * @routine 7E:EE7B HudGaugesPanelB
 * WHAT IT DOES: When the race is ended or on the split screen, panel B's
 * gauges.
 */
void HudGaugesPanelB(void)
{
    if (!g.end_panel_in && !g.split_screen)
        return;
    if (g.split_screen) {
        two_gauges_held(0);
        return;
    }
    /* the one-player race's readouts' gauges (hud/race_readouts.c): these values, kept once panel B is out */
    g.hud_gauges_held = 1;
    g.hud_damage_held = g.gauge_one[0];
    g.hud_boost_held = g.kept_enable[0];
}

/* An arithmetic shift right by 3. */
static uint16_t asr3(uint16_t v)
{
    for (int i = 0; i < 3; i++)
        v = (uint16_t)((v >> 1) | (v & 0x8000));
    return v;
}

/*
 * @routine 7F:0AD6 MapMarkerSprites
 * WHAT IT DOES: A map dot for each object of the drawn list, at its world
 * position scaled down plus the map's origin, its look by the low bits of
 * its +$26: one player's (hud/race_readouts.c), or panel B's (0) and A's
 * (1) on the split screen (hud/race_two_readouts.c).
 */
static void map_dots(uint8_t origin_x, uint8_t origin_y, int panel)
{
    int one = !g.split_screen && !panel;

    if (one)
        g.hud_dots = 0;
    if (g.split_screen)
        g.hud_two_dots[panel] = 0;
    for (int i = 0; objects.list[i]; i++) {
        const Object *o = obj_at(objects.list[i]);
        uint16_t v, sx, look;

        v = asr3(o->x);
        sx = (uint8_t)(((uint16_t)(v >> 8 | v << 8) + origin_x) & 0xFF);
        v = asr3((uint16_t)-o->z);
        v = (uint16_t)((uint16_t)(v + (uint16_t)(origin_y << 8)) & 0xFF00);
        look = map_marker_look(o->list_kind & 0x07);
        if (one && g.hud_dots < sizeof g.hud_dot_x) {
            g.hud_dot_x[g.hud_dots] = (uint8_t)sx;
            g.hud_dot_y[g.hud_dots] = (uint8_t)(v >> 8);
            g.hud_dot_look[g.hud_dots] = look;
            g.hud_dots++;
        }
        if (g.split_screen && g.hud_two_dots[panel] < 4) {
            int k = g.hud_two_dots[panel]++;

            g.hud_two_dot_x[panel][k] = (uint8_t)sx;
            g.hud_two_dot_y[panel][k] = (uint8_t)(v >> 8);
            g.hud_two_dot_look[panel][k] = look;
        }
    }
}

/* @routine 7E:EEF7 MapMarkersPanelA */
void MapMarkersPanelA(void)
{
    map_dots(g.hud_map_origin_x[1], g.hud_map_y_a, 1);
}

/* @routine 7E:EF16 MapMarkersPanelB */
void MapMarkersPanelB(void)
{
    if (!g.end_panel_in && !g.split_screen)
        return;
    map_dots(g.hud_map_origin_x[0], g.hud_map_y_b, 0);
}

/* @routine 7E:AECE HudSlideIn: the panel 4 further in, stopping at $10. */
void HudSlideIn(void)
{
    uint8_t r = (uint8_t)(g.hud_slide + 4);

    if (!(r & 0x80) && r >= 0x10)
        r = 0x10;
    g.hud_slide = r;
}

/* @routine 7E:AEE0 HudSlideOut */
void HudSlideOut(void)
{
    uint8_t v = (uint8_t)(g.hud_slide - 4);

    if ((v & 0x80) && v < 0xD0)
        v = 0xD0;
    g.hud_slide = v;
}

/* The start lamp has been placed by the slide (hud/race_readouts.c, race_two_readouts.c): the one-player
   panel's and the split screen's. */
static void lamp_slid(int panel_b)
{
    if (!panel_b || g.split_screen)
        g.hud_lamp_slid = 1;
}

static void hud_panel_slide(int panel_a)
{
    if (g.start_light < 0x08)
        return;
    if (panel_a) {
        if (g.start_light == 0x08) {
            HudSlideIn();
        } else {
            if (g.hud_slide == 0xD0)
                g.start_light = 0;
            HudSlideOut();
        }
    }
    lamp_slid(!panel_a);
}

/* @routine 7E:AE18 HudPanelASlide */
void HudPanelASlide(void) { hud_panel_slide(1); }
/* @routine 7E:AE30 HudPanelBSlide */
void HudPanelBSlide(void) { hud_panel_slide(0); }

/*
 * @routine 7E:AE5E HudPanelsStep
 * WHAT IT DOES: The HUD panels' stage: the map marker up to $AC, gauge B's
 * X right to $1F, panel B's X out to $2A, then slid in or out.
 */
void HudPanelsStep(void)
{
    uint8_t v;

    switch (g.start_light) {
    case 0x02:
        v = (uint8_t)(g.hud_marker_x - 0x04);
        if (v < 0xAC)
            v = 0xAC;
        g.hud_marker_x = v;
        break;
    case 0x04:
        v = (uint8_t)(g.gauge_place[4] + 0x04);
        if (!(v & 0x80) && v >= 0x1F)
            v = 0x1F;
        g.gauge_place[4] = v;
        break;
    case 0x06:
        v = (uint8_t)(g.hud_panel_b_x + 0x04);
        if (!(v & 0x80) && v >= 0x2A) {
            g.hud_map_y_b = 0x7C;
            v = 0x2A;
        }
        g.hud_panel_b_x = v;
        break;
    case 0x08:
    case 0x0A:
        if (g.start_light == 0x08)
            HudSlideIn();
        else
            HudSlideOut();
        lamp_slid(0);
        break;
    default:
        break;
    }
}

/*
 * @routine 7E:E0E8 SlideStep
 * WHAT IT DOES: Moves the sliding value toward its target and publishes
 * its high byte; ends the slide when the target is reached going down.
 */
void SlideStep(void)
{
    uint16_t v;

    if (!(g.picture_effects & 0x80))
        return;
    v = (g.slide_direction & 0x8000) ? (uint16_t)(g.slide_value - g.slide_step)
                                     : (uint16_t)(g.slide_value + g.slide_step);
    if (v == g.slide_target) {
        if (!(g.slide_direction & 0x8000))
            return;
        g.picture_effects &= 0x7F;
        palettes.target = 0xFFFF;
    } else {
        g.slide_value = v;
    }
    palettes.amount = (uint8_t)(g.slide_value >> 8);
}

/* The start's slide-in stages ($0D54) move on as each one's piece reaches its place; held while the HUD holds
   (but for Stunt Trax). */
void HudStartStageStep(void)
{
    if (g.hud_mode != 1 && g.hud_hold)
        return;
    switch (g.start_light) {
    case 0x00:
        break;
    case 0x02:
        if (g.hud_marker_x == 0xAC)
            g.start_light = 0x04;
        break;
    case 0x04:
        if (g.gauge_place[4] == 0x1F)
            g.start_light = 0x06;
        break;
    case 0x06:
        if (g.hud_panel_b_x == 0x2A) {
            g.end_panel_in = 0x2A;
            g.start_light = 0;
        }
        break;
    case 0x08:
        if (g.hud_slide == 0x10)
            g.start_light = 0;
        break;
    default:
        if (g.hud_slide == 0xD0)
            g.start_light = 0;
        break;
    }
}

/* ---- what is put out of sight ---- */

/* A half's gauges off the screen, its gauge place parked at $F8. */
/* @routine 07:C502 OamHighBits18 */
void TopGaugesOff(void)
{
    g.gauge_place[6] = 0xF8;
    g.hud_two_gauges_off[0] = 1;
}

/* @routine 07:C50E OamHighBits58 */
void BottomGaugesOff(void)
{
    g.gauge_place[7] = 0xF8;
    g.hud_two_gauges_off[1] = 1;
}

/* The same and the half's panel and map. */
/* @routine 07:C4E0 OamHighBits18Park48 */
void TopHudOff(void)
{
    TopGaugesOff();
    g.hud_two_panel_off[0] = 1;
}

/* @routine 07:C4F1 OamHighBits58Park112 */
void BottomHudOff(void)
{
    BottomGaugesOff();
    g.hud_two_panel_off[1] = 1;
}

/* For the championship's screen: the lamp, the page's car, the arrows and the course's name. */
/* @routine 07:C45D OamHide36And96 */
void HudChampionshipHide(void)
{
    g.hud_lamp_hidden = 1;
    g.results_car.shown = 0;
    g.results_arrows.shown = 0;
    g.results_name_shown = 0;
}

/* The HUD put away at the race's end, the map and gauge places parked at $F8. */
/* @routine 07:C4A4 OamHide75Up */
void HudRaceEndHide(void)
{
    g.hud_map_y_b = 0xF8;
    g.gauge_place[6] = 0xF8;
    g.hud_time_hidden = g.hud_boost_hidden = g.hud_map_hidden = 1;
    g.results_cars_shown = g.results_name_shown = 0;
    if (!g.hud_mode)
        g.results_word_shown = 0;
}

/* The HUD back after a replay. */
/* @routine 07:C3DD OamPlaceRows75And112 */
void HudReplayShow(void)
{
    g.hud_boost_hidden = g.hud_map_hidden = 0;
    if (!g.race_skipped)
        g.hud_time_hidden = 0;
}

/* The HUD and the results' pieces put away, by the mode. */
void HudModeHide(void)
{
    g.hud_map_y_b = 0xE0;
    g.gauge_place[6] = 0xE0;
    g.hud_lamp_hidden = 1;
    if (g.hud_mode != 2) {
        g.hud_time_hidden = g.hud_boost_hidden = g.hud_map_hidden = 1;
        g.results_cars_shown = g.results_name_shown = 0;
    }
    g.results_car.shown = g.results_arrows.shown = 0;
    if (!g.hud_mode)
        g.results_word_shown = 0;
}
