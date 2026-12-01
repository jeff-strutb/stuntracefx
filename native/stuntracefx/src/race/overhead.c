/*
 * overhead.c: the race seen from above (Jeff, 2026-11-12: a camera like the
 * near-isometric view of Mini Motor Racing, "just the camera angle
 * changes"; chosen with SRFX_CAMERA=overhead in the environment). On the
 * first look, from 60 degrees down and 5,000 away: "too top down and too
 * close. No sense of the track ahead or behind ... more of an isometric
 * angle, kind of like RC Pro Am but better". On the isometric angle
 * (2026-11-13): "make the perspective angled down more so the player can
 * see what's coming up ahead better", meaning down the track, toward what
 * lies ahead; at 45 degrees: "You're still top down, not isometric angled
 * down to see ahead on the track", and of a camera that turns with the car
 * or stays fixed and shallower, "Stay fixed, shallower".
 *
 * Only the pictures change. The game's camera still runs as before and
 * everything that reads it (the trigger lists, the objects' activation,
 * traffic, sound) reads it as before: the overhead view is put in place of
 * the game's in a picture's part between steps (RaceViewForPicture, whose
 * state fx_tween puts back after the picture), never in a step.
 *
 * The view looks down at OVERHEAD_PITCH, 25 degrees (the isometric angle,
 * 35.26, and 45 before), and across the course's
 * grid at 45 degrees (the heading the player's car starts the race in, to
 * the nearest quarter turn, less an eighth turn: the course's straights lie
 * on the screen's diagonals and the car first drives up and to the right),
 * fixed for the whole race, its centre on the player's car from
 * OVERHEAD_DISTANCE away, through a lens OVERHEAD_ZOOM times as long as
 * the chip's (the 3D magnified about the view's centre, fx/fx_view.h).
 * At a 16:9 window the screen spans 19.8 degrees top to bottom, the view's
 * centre 8.6 of them under its top, so the ground it shows runs from 16.4
 * to 36.3 degrees below level: about 14,600 of the world's units deep
 * (8,900 past the car, up the screen, and 5,600 before it; at the
 * isometric angle 5,600 and 4,600, at 45 degrees 4,300 and 4,000) and
 * 10,600 across at the car, a thing at the screen's top about 2.1 times
 * smaller than one at its bottom (1.6 at the isometric angle); the car
 * (about 290 across) a thirty-fifth of the screen's width. The course's
 * straights lie on the screen's diagonals, so what lies ahead is up the
 * screen while the car drives up it.
 *
 * The distance takes the view past what the game's 16-bit places hold: the
 * eye is kept whole (FxView.eye; g's view place is its low 16 bits, from
 * which a near record's place, within 27,000 of it, is exact in 16 bits),
 * and an object whose place from the eye passes 14 bits is drawn halved
 * with its size, as the far objects are (fx_far.c): the same picture.
 *
 * What the game's view gave the picture besides its place is kept as the
 * game's: the chip's light is fixed in its view, so it is turned with the
 * pitch (a face takes the shade it takes in the game's level view of the
 * same heading: the road's tops the game's, not the brightest); a model's
 * detail and haze go by its depth scaled so the car's is the race camera's
 * (OVERHEAD_GAME_DISTANCE from it); and the far objects are drawn among
 * the near ones by depth, since the near list is the cells ahead of the
 * game's camera, not those nearest this one.
 *
 * One player only: two players' halves and the course menu's race keep
 * the game's view.
 *
 * The switch (Jeff, 2026-11-13: "Add a button next to the pause button to
 * switch between traditional behind car mode and isometric mode", "do a
 * seamless visual transition (over 2s) between the two modes when
 * switching, pausing the gameplay while it does", "disable traditional cam
 * switch buttonw hile in isometric mode since it does nothing"). The view
 * button (pause.c beside the corner button, input/controls.c beside the
 * touch screen's) switches it in a one-player race; the player's choice is
 * kept in the options (option_overhead), SRFX_CAMERA=overhead starting it
 * from above. A switch holds the game SWITCH_UPDATES updates (2 seconds):
 * its logic and its steps' clock stop as the pause screen stops them, and
 * its picture is drawn as it stood, from a view moving between the two:
 * the eye's place from the car, its distance by its logarithm and its
 * direction along the great circle; the view's angles, each the shorter
 * way round; the lens's magnification by its logarithm (the chip's window
 * words with it); the light turned by that share of the pitch; and the
 * models' detail scaled toward the overhead view's, all eased in and out
 * (smoothstep). Each end is the view itself. While it is from above,
 * Select's step through the game's own camera points (CameraPointFromTable)
 * is not taken (object/gsu_record.c): it would change nothing seen.
 *
 * Select switches the view too (Jeff, 2026-11-29: "make Select ... map to
 * toggling between isometric and normal camera angles"): wherever the view
 * can switch (race_view_selects: a one-player race filling the window),
 * Select pressed, Start not held with it, is the view's switch in place of
 * the step through the camera points; elsewhere (two players, the
 * original's screen) it steps them as the original did. The pause screen's
 * CAMERA button switches it as well; chosen again before the switch has
 * held an update (the pause screen holds the game), the switch is undone.
 * On a computer the corner's view button is gone (Jeff, 2026-11-29: "Remove
 * the Pause and Camera buttons from the upper left on every platform except
 * mobile, and make the camera angle one of the buttons in the pause menu").
 *
 * Select steps through every view there (Jeff, 2026-11-30: "Tab should
 * toggle through all possible camera modes, not just original or
 * isometric. There are 3 native to the original game"): the game's own
 * camera points, then from above, then the first point again
 * (race_view_select). The points are the player's car's camera list's
 * (ObjectAttachLinked): in a speed race 3, behind the car near, behind it
 * far and in the car; in Stunt Trax 2. On a point before the last, Select
 * cues the step to the next as the original does (CameraPointFromTable,
 * with its click); on the last it cues the list's further point, high
 * behind the car, which the original's Select with L and R held takes
 * (Jeff, 2026-11-30: "Enable this as well in the rotation so i can try
 * it"); on that it switches the view to from above, and once that switch
 * has ended the game's camera, unseen, is put on its first point as a cue
 * past the last puts it, without the click (camera_to_first), so Select
 * there switches back to behind the car on the first point. The pause
 * screen's CAMERA button shows the view in use (race_view_now, Jeff,
 * 2026-11-30: "make sure the control in the pause menu actively represents
 * the camera mode you're currently in") and steps the same cycle
 * (race_view_step_held): the game held, the camera's point is set at once,
 * without the click, the camera moving to it as the game goes on, and the
 * switch to or from above begins once the screen shuts. The view buttons
 * (Android's corner, the touch controls') switch between the view from
 * above and the game's camera on the point it is on.
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "fx/fx_draw.h"
#include "fx/fx_view.h"
#include "object/object.h"
#include "race/race.h"
#include "save/save.h"
#include "system/chip.h"
#include "system/state.h"
#include "video/video.h"

#define OVERHEAD_PITCH (-25.0)          /* degrees, down from level */
#define OVERHEAD_ACROSS 0x2000          /* the view's heading less the course's square one: an eighth turn */
#define OVERHEAD_DISTANCE 17000.0       /* from the eye to the car, along the view's axis */
#define OVERHEAD_ZOOM 5.0f
/* the race camera's place from its car (CameraSnapToCar's 0, -$8C, -$1F4) */
#define OVERHEAD_GAME_DISTANCE 519.0

#define TURN (2.0 * M_PI / 65536.0)     /* radians an angle word */
#define SWITCH_UPDATES 120              /* the switch: 2 seconds at the game's 60 updates a second */

static struct {
    int known;
    uint16_t turn;
} race_turn;

static struct {
    int loaded;
    int overhead;                       /* from above (or switching to it) */
    int moving;                         /* switching */
    unsigned count;                     /* the updates the switch has held */
    float between;                      /* the draw's place between the updates */
    float stood;                        /* the game's picture's, as it stood when the switch began */
    int to_first;                       /* once the switch has ended, the camera of `director` to its first point */
    uint16_t director;
} view_switch;

static void switch_load(void)
{
    const char *s;

    if (view_switch.loaded)
        return;
    view_switch.loaded = 1;
    s = getenv("SRFX_CAMERA");
    view_switch.overhead = (s && !strcmp(s, "overhead")) || option_overhead();
}

/* the view now: 0 the game's, 1 from above, between while switching */
static double switch_blend(void)
{
    double x;

    switch_load();
    if (!view_switch.moving)
        return view_switch.overhead;
    x = (view_switch.count + view_switch.between) / (double)SWITCH_UPDATES;
    x = x < 0 ? 0 : x > 1 ? 1 : x;
    x = x * x * (3 - 2 * x);            /* eased in and out */
    return view_switch.overhead ? x : 1 - x;
}

int race_overhead_on(void)
{
    switch_load();
    return (view_switch.overhead || view_switch.moving) && race_full_window() && !g.split_screen;
}

int race_view_selects(void)
{
    return race_full_window() && !g.split_screen && race_one_player();
}

int race_view_switchable(void)
{
    switch_load();
    return race_view_selects() && !view_switch.moving;
}

int race_view_overhead(void)
{
    switch_load();
    return view_switch.overhead;
}

void race_view_toggle(void)
{
    switch_load();
    view_switch.to_first = 0;
    if (view_switch.moving && view_switch.count == 0 && race_view_selects()) {
        /* chosen again before the switch has held an update (the pause screen holds the game until it
           shuts): the switch undone, the view as it was */
        view_switch.overhead = !view_switch.overhead;
        view_switch.moving = 0;
        option_overhead_set(view_switch.overhead);
        return;
    }
    if (!race_view_switchable())
        return;
    view_switch.overhead = !view_switch.overhead;
    view_switch.moving = 1;
    view_switch.count = 0;
    view_switch.between = 0;
    option_overhead_set(view_switch.overhead);
}

/* a camera point's entry in its list: its mode word, then its place from
   the car (x, y, z), as CameraPointFromTable reads it */
static uint16_t point_entry(const Camera *c, uint8_t point)
{
    return (uint16_t)(c->word32 + 2 + 8 * point);
}

/* Select's cycle after the camera's point: VIEW_NEXT the list's next point,
   VIEW_FURTHER its further one (after the last; the original's Select with L
   and R held), VIEW_ABOVE from above (after the further one, or after the
   last where the list has none); *point the point gone to */
enum { VIEW_NEXT, VIEW_FURTHER, VIEW_ABOVE };
static int view_after(const Camera *c, uint8_t *point)
{
    uint8_t count = object_list_byte(c->word32);
    uint8_t back = object_list_byte((uint16_t)(c->word32 + 1));

    if ((uint8_t)(c->byte34 + 1) < count) {
        *point = (uint8_t)(c->byte34 + 1);
        return VIEW_NEXT;
    }
    if (back && c->byte34 != (uint8_t)(back + count - 1)) {
        *point = (uint8_t)(back + count - 1);
        return VIEW_FURTHER;
    }
    return VIEW_ABOVE;
}

/* the camera on `point` at once, as CameraPointFromTable's cue puts it (a
   cue held while the camera's mode has bit 5 is not taken), without the
   cue's click: it moves there as the game goes on */
static void camera_point_set(Object *director, uint8_t point)
{
    Camera *c = camera_of(director->link);

    if (c->mode & 0x0020)
        return;
    c->byte34 = point;
    director->director.steps = 0x0007;
}

/* how far a camera point lies from the car, squared (its place's y and z;
   x is 0 in every list) */
static long point_reach(uint16_t entry)
{
    long y = (int16_t)object_list_word((uint16_t)(entry + 4)), z = (int16_t)object_list_word((uint16_t)(entry + 6));

    return y * y + z * z;
}

static Object *player_director(void) { return obj_at(obj_at(g.player_car)->link); }

void race_view_select(Object *car)
{
    Object *director = obj_at(car->link);
    uint8_t point;

    switch_load();
    if (view_switch.overhead) {
        race_view_toggle();             /* from above: behind the car, its camera on its first point */
        return;
    }
    switch (view_after(camera_of(director->link), &point)) {
    case VIEW_NEXT:
        director->director.state |= DIRECTOR_CUE;      /* the next point (CameraPointFromTable) */
        break;
    case VIEW_FURTHER:
        director->director.state |= DIRECTOR_CUE | DIRECTOR_BACK;
        break;
    default:
        if (!race_view_switchable())
            return;
        race_view_toggle();             /* from above */
        view_switch.to_first = 1;
        view_switch.director = obj_ref(director);
        break;
    }
}

void race_view_step_held(void)
{
    Object *director;
    uint8_t point;

    switch_load();
    if (!race_view_selects() || (view_switch.moving && view_switch.count))
        return;                         /* part way through a switch: nothing, as the switch's own buttons */
    director = player_director();
    if (view_switch.overhead) {
        int undone = view_switch.moving;        /* switched to while held, not yet begun: undone */

        race_view_toggle();             /* from above: behind the car */
        if (undone)
            camera_point_set(director, 0);      /* the cycle's next after from above: the first point */
        return;
    }
    if (view_after(camera_of(director->link), &point) != VIEW_ABOVE) {
        camera_point_set(director, point);
        return;
    }
    race_view_toggle();                 /* from above */
    if (view_switch.moving) {
        view_switch.to_first = 1;
        view_switch.director = obj_ref(director);
    } else {
        camera_point_set(director, 0);  /* a switch back undone: from above as before, the camera to its first point unseen */
    }
}

RaceView race_view_now(void)
{
    const Camera *c;
    uint8_t count, back, i;
    uint16_t entry;
    long d;

    switch_load();
    if (view_switch.overhead)
        return RACE_VIEW_ISOMETRIC;
    if (!race_view_selects())
        return RACE_VIEW_NEAR;
    c = camera_of(player_director()->link);
    count = object_list_byte(c->word32);
    back = object_list_byte((uint16_t)(c->word32 + 1));
    if (back && c->byte34 == (uint8_t)(back + count - 1))
        return RACE_VIEW_HIGH;
    entry = point_entry(c, c->byte34);
    if (object_list_word(entry) & 0x0080)
        return RACE_VIEW_IN_CAR;        /* the camera in the car, turned with it (mode bit 7) */
    /* near or far: the nearest of the list's points behind the car is near */
    d = point_reach(entry);
    for (i = 0; i < count && c->byte34 < count; i++) {
        uint16_t e = point_entry(c, i);

        if (i != c->byte34 && !(object_list_word(e) & 0x0080) && point_reach(e) < d)
            return RACE_VIEW_FAR;
    }
    return RACE_VIEW_NEAR;
}

const char *race_view_name(RaceView view)
{
    static const char *const name[] = {
        [RACE_VIEW_NEAR] = "NEAR", [RACE_VIEW_FAR] = "FAR", [RACE_VIEW_IN_CAR] = "IN-CAR",
        [RACE_VIEW_HIGH] = "HIGH", [RACE_VIEW_ISOMETRIC] = "ISOMETRIC",
    };

    return name[view];
}

/* the game's camera to its list's first point, once the switch to from
   above has ended: unseen */
static void camera_to_first(void)
{
    view_switch.to_first = 0;
    camera_point_set(obj_at(view_switch.director), 0);
}

int race_view_hold(void)
{
    if (!view_switch.moving)
        return 0;
    if (++view_switch.count >= SWITCH_UPDATES) {
        view_switch.moving = 0;         /* this update the last held */
        if (view_switch.to_first && view_switch.overhead)
            camera_to_first();
    }
    return 1;
}

int race_view_moving(void) { return view_switch.moving; }

float race_overhead_between(float between)
{
    view_switch.between = between < 0 ? 0 : between > 1 ? 1 : between;
    if (!view_switch.moving)
        view_switch.stood = view_switch.between;
    return view_switch.moving ? view_switch.stood : between;
}

void race_overhead_reset(void)
{
    race_turn.known = 0;
}

/* The chip's window words cut to the part of the view the screen shows
   once the 3D is magnified by `zoom` about the view's centre: each side
   moved in toward the centre, rounded out a pixel so the magnified edges
   lie past the screen's. Written to the chip's RAM only (the picture's:
   fx_tween puts it back), as GsuParamsFromDp writes them. */
static void window_words(float zoom)
{
    int cx = (int16_t)g.view_centre_x, cy = (int16_t)g.view_centre_y;
    int left = cx - (int16_t)g.view_left, right = (int16_t)g.view_right + 1 - cx;
    int up = cy - (int16_t)g.view_top, down = (int16_t)g.view_bottom - cy;
    int half = (int)ceilf((float)(left > right ? left : right) / zoom) + 1;
    FxViewWords w;

    up = (int)ceilf((float)up / zoom) + 1;
    down = (int)ceilf((float)down / zoom) + 1;
    w = fx_view_words(cx - half, cy - up, 2 * half, up + down, cy);
    fx16_set(FXIN_VIEW_CENTRE_X, w.centre_x);
    fx16_set(FXIN_VIEW_CENTRE_Y, w.centre_y);
    fx16_set(FXIN_VIEW_LEFT, w.left);
    fx16_set(FXIN_VIEW_RIGHT, w.right);
    fx16_set(FXIN_VIEW_TOP, w.top);
    fx16_set(FXIN_VIEW_BOTTOM, w.bottom);
    fx16_set(FXIN_VIEW_SCALE_A, w.scale_32);
    fx16_set(FXIN_VIEW_SCALE_B, w.scale_34);
}

static int16_t word_of(double v)
{
    long w = lround(v * 32768.0);

    return (int16_t)(w > 32767 ? 32767 : w < -32768 ? -32768 : w);
}

/* the view between the game's (just set, ViewFromRecord) and the one from
   above, `b` of the way (0 < b < 1): see the switch, above */
static void view_between(double b, const Object *car, const int32_t eye_o[3], uint16_t pitch_o, double p)
{
    const int32_t at[3] = { (int16_t)car->x, (int16_t)car->y, (int16_t)car->z };
    double oc[3], oo[3], lc = 0, lo = 0, dot = 0, w, omega, d[3], len, zoom, ly, lz, pb;
    FxView v;
    int k;

    for (k = 0; k < 3; k++) {
        oc[k] = (int16_t)(uint16_t)(g.view_pos[k] - (uint16_t)at[k]);   /* the game's eye from the car */
        oo[k] = eye_o[k] - at[k];
        lc += oc[k] * oc[k];
        lo += oo[k] * oo[k];
    }
    lc = sqrt(lc);
    lo = sqrt(lo);
    if (lc < 1 || lo < 1)
        return;
    for (k = 0; k < 3; k++)
        dot += oc[k] / lc * oo[k] / lo;
    dot = dot > 1 ? 1 : dot < -1 ? -1 : dot;
    omega = acos(dot);
    /* along the great circle between the two directions (a straight blend
       where they all but meet) */
    for (k = 0; k < 3; k++)
        d[k] = omega > 1e-6 ? (sin((1 - b) * omega) * oc[k] / lc + sin(b * omega) * oo[k] / lo) / sin(omega)
                            : (1 - b) * oc[k] / lc + b * oo[k] / lo;
    w = sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    len = exp((1 - b) * log(lc) + b * log(lo));
    memset(&v, 0, sizeof v);
    for (k = 0; k < 3; k++) {
        v.eye[k] = at[k] + (int32_t)lround(len * d[k] / w);
        g.view_pos[k] = (uint16_t)v.eye[k];
    }
    /* each angle the shorter way round */
    g.view_angles[0] = (uint16_t)(g.view_angles[0] + (int16_t)lround(b * (int16_t)(uint16_t)(pitch_o - g.view_angles[0])));
    g.view_angles[1] = (uint16_t)(g.view_angles[1]
                                  + (int16_t)lround(b * (int16_t)(uint16_t)(race_turn.turn - g.view_angles[1])));
    g.view_angles[2] = (uint16_t)(int16_t)lround((1 - b) * (int16_t)g.view_angles[2]);
    zoom = exp(b * log(OVERHEAD_ZOOM));
    window_words((float)zoom);
    /* the light turned by b of the pitch (the game's at 0, as from above at 1) */
    pb = b * p;
    ly = FX_LIGHT_GAME_Y / 32768.0;
    lz = FX_LIGHT_GAME_Z / 32768.0;
    v.zoom = (float)zoom;
    v.light[0] = 0;
    v.light[1] = word_of(ly * cos(pb) + lz * sin(pb));
    v.light[2] = word_of(lz * cos(pb) - ly * sin(pb));
    v.depth_scale = (float)((1 - b) + b * OVERHEAD_GAME_DISTANCE / len);
    fx_view_set(&v);                    /* no focus: what hides the car is seen through only from above */
}

void race_overhead_view(void)
{
    const Object *car;
    double t, p, f[3], ly, lz, b;
    uint16_t pitch;
    int32_t eye[3];
    FxView v;
    int k;

    if (!race_full_window() || g.split_screen)
        return;
    car = obj_at(g.player_car);
    if (!race_turn.known) {
        /* the race camera matches its car's heading (ObjectFaceTied, mode
           bit 14: its turn eases to -(heading * 256)); turned an eighth
           turn back, the car's start ahead is up the screen's right
           diagonal (the view's X right is world (cos t, -sin t) on x, z) */
        race_turn.turn = (uint16_t)((((uint16_t)(0 - (uint16_t)(car->heading << 8)) + 0x2000) & 0xC000) - OVERHEAD_ACROSS);
        race_turn.known = 1;
    }
    b = switch_blend();
    if (b <= 0)
        return;                         /* the game's own view */
    pitch = (uint16_t)(int16_t)lround(OVERHEAD_PITCH / 360.0 * 65536.0);
    /* the view's axis in the world, as the sort turns places (row k of the
       matrix FxMatrixFromAngles01 makes from pitch p, turn t and no roll is
       world axis k in the view; the axis is column 2): (sin t cos p,
       -sin p, cos t cos p), world y down, so a negative pitch looks down */
    t = race_turn.turn * TURN;
    p = (int16_t)pitch * TURN;
    f[0] = sin(t) * cos(p);
    f[1] = -sin(p);
    f[2] = cos(t) * cos(p);
    eye[0] = (int16_t)car->x - (int32_t)lround(OVERHEAD_DISTANCE * f[0]);
    eye[1] = (int16_t)car->y - (int32_t)lround(OVERHEAD_DISTANCE * f[1]);
    eye[2] = (int16_t)car->z - (int32_t)lround(OVERHEAD_DISTANCE * f[2]);
    if (b < 1) {
        view_between(b, car, eye, pitch, p);
        return;
    }
    memset(&v, 0, sizeof v);
    for (k = 0; k < 3; k++) {
        v.eye[k] = eye[k];
        g.view_pos[k] = (uint16_t)v.eye[k];
    }
    g.view_angles[0] = pitch;
    g.view_angles[1] = race_turn.turn;
    g.view_angles[2] = 0;
    window_words(OVERHEAD_ZOOM);
    /* the light: the game's (0, ly, lz) in a level view of the same heading,
       in this one (turned by the pitch about the view's X) */
    ly = FX_LIGHT_GAME_Y / 32768.0;
    lz = FX_LIGHT_GAME_Z / 32768.0;
    v.zoom = OVERHEAD_ZOOM;
    v.light[0] = 0;
    v.light[1] = word_of(ly * cos(p) + lz * sin(p));
    v.light[2] = word_of(lz * cos(p) - ly * sin(p));
    v.depth_scale = (float)(OVERHEAD_GAME_DISTANCE / OVERHEAD_DISTANCE);
    /* the car on the view's axis, OVERHEAD_DISTANCE out (the eye's place
       whole, so within a unit of it): what hides it is seen through about
       it (fx_draw.c) */
    v.focus_on = 1;
    v.focus[2] = OVERHEAD_DISTANCE;
    fx_view_set(&v);
}
