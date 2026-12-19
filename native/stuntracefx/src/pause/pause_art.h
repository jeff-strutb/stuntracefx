/*
 * pause_art.h: the pause screen's pictures, each drawn once into an image
 * that pause.c hands the GPU as an overlay. The panel is laid out in its own
 * points, PAUSE_PW x PAUSE_PH; an image holds a box of it at `density`
 * pixels a point.
 */
#ifndef STUNTRACEFX_PAUSE_ART_H
#define STUNTRACEFX_PAUSE_ART_H

#include <stdint.h>

#define PAUSE_PW 640                    /* the panel, in its own points */
#define PAUSE_PH 480                    /* 440 before the third row of buttons (CAMERA) */

/* An image being drawn: 0xAARRGGBB, straight alpha, as the engine takes
   them. Its pixel (x, y) shows the panel's point (x0 + (x + 0.5) / density,
   y0 + (y + 0.5) / density). */
typedef struct {
    uint32_t *px;
    int w, h;
    float density, x0, y0;
} PauseImg;

/* the box (x, y, w, h), in points, at `density`; px zeroed (NULL: no memory) */
PauseImg pause_img_new(float x, float y, float w, float h, float density);

/* ---- what pause.c lays out (pause_art.c) ---- */

/* the controls on the panel, a list in two columns of six rows (Jeff,
   2026-11-30: "Remove the controller from the pause screen and instead just
   have a simple modern list of controls configuration with what they do and
   what button is mapped to them"), each row what the control does and, at
   its right, the key or controller button bound to it; in the list's order:
   the left column top to bottom (the driving), then the right */
#define PAUSE_CONTROLS 12
typedef struct {
    uint16_t button;                    /* PAD_B... (system/game.h) */
    const char *name;                   /* what it does in the race (object/gsu_record.c CarControlsToRecord, race/pause.c) */
    int right, row;                     /* its row's column (0 left) and row */
} PauseControl;
extern const PauseControl pause_controls[PAUSE_CONTROLS];

/* the panel's own buttons, in rows of centred buttons under the controls:
   RESUME, DEFAULTS and QUIT RACE (offered while a race is being driven); FULL
   SCREEN (offered where the window can be), FPS COUNTER and the controls
   switch, CONTROLS ORIGINAL or CONTROLS MODERN (input/controls.c); in a row of
   its own, the view's switch, CAMERA and the view in use (NEAR, FAR, IN-CAR,
   HIGH or ISOMETRIC: race_view_name), each press the next as Select's
   (offered where the race's view can switch, race/overhead.c), TITLE SCREEN,
   which leaves the race for the title (offered with QUIT RACE), and QUIT GAME,
   which ends the game (offered on a computer: Windows, macOS, Linux; Jeff,
   2026-12-16: "There is not \"Quit Game\" option int he pause menu. Add it.",
   "Not for Android / iOS, Win/mac/linux only"). They show
   their values with their names, so all are drawn into a picture of their own
   (pause_draw_options), not the panel's. A row takes up to three (k_row of
   pause_art.c). (Auto-accelerate, a touch screen's, is the iPhone and iPad
   menu's only, Jeff 2026-11-17.) */
enum { PAUSE_RESUME = PAUSE_CONTROLS, PAUSE_DEFAULTS, PAUSE_QUIT, PAUSE_EXIT, PAUSE_TITLE, PAUSE_FULL_SCREEN, PAUSE_FPS, PAUSE_MODE, PAUSE_CAMERA, PAUSE_ITEMS };
#define PAUSE_OPTION PAUSE_RESUME                       /* the first of the buttons in the picture of their own */
#define PAUSE_OPTIONS (PAUSE_ITEMS - PAUSE_OPTION)
#define PAUSE_VALUED PAUSE_FULL_SCREEN                  /* from this item on, a button shows a value: ON or OFF, for PAUSE_MODE ORIGINAL or MODERN, for PAUSE_CAMERA the view's name */
#define PAUSE_ROWS 3                                    /* the rows of panel buttons */
/* the player buttons above the list, PLAYER 1 and PLAYER 2 side by
   side: pressing one shows and changes that player's controls, and it is
   shown in use. Items after the rest, drawn into a picture of their own
   with which is in use and which is chosen (pause_draw_player), not the
   panel's, with no lit pictures of their own. */
#define PAUSE_PLAYER1 PAUSE_ITEMS
#define PAUSE_PLAYER2 (PAUSE_ITEMS + 1)
/* the controls the list describes: Modern (1) or Original (0). In Modern L
   and R no longer steer harder by themselves: they put the wheel at full lock
   at once, so their rows say so. */
void pause_art_modern(int on);
/* whether FULL SCREEN is offered (a window that can be full screen) and
   whether QUIT RACE is (a race is being driven); the rows centre what is */
void pause_art_full_screen(int offered);
/* whether CAMERA is offered (the race's view can switch, race/overhead.c) */
void pause_art_camera(int offered);
void pause_art_quit(int offered);
/* whether QUIT GAME is (a computer's, pause.c QUIT_GAME) */
void pause_art_exit(int offered);
/* whether a panel button is offered now */
int pause_item_offered(int item);
/* a panel button's rectangle in points, as laid out now */
void pause_button_rect(int item, float *x, float *y, float *w, float *h);
/* the row of a panel button (0 RESUME's, 1 FULL SCREEN's) */
int pause_item_row(int item);

/* the boxes the overlays cover, in points: a control's row, an item lit
   (a control's row; a panel button), the hint's two lines */
void pause_row_box(int control, float *x, float *y, float *w, float *h);
void pause_lit_box(int item, float *x, float *y, float *w, float *h);
void pause_hint_box(float *x, float *y, float *w, float *h);

/* the pictures; each fills an image made for its box */
/* everything that never changes: the plate and the title (the options menu's
   panel too) */
void pause_draw_panel(PauseImg *m);
/* a control's row: what the control does, and at the row's right the key or
   controller button bound to it ("..." while one is asked for) */
void pause_draw_row(PauseImg *m, int control, const char *key, int asking);
void pause_draw_lit(PauseImg *m, int item);
void pause_draw_hint(PauseImg *m, const char *line1, uint32_t colour1, const char *line2);
/* the panel's buttons with their values (on[k] for PAUSE_OPTION + k), the
   one that is `lit` (an item, or -1) lit; their box, pause_options_box, holds
   every place of both rows */
void pause_options_box(float *x, float *y, float *w, float *h);
void pause_draw_options(PauseImg *m, const int on[PAUSE_OPTIONS], int lit, const char *camera);   /* camera: the view's name */
/* the player buttons: their box (both), and their picture: player (0 or 1)
   the one in use, lit (0 or 1) the one chosen, -1 neither */
void pause_player_box(float *x, float *y, float *w, float *h);
void pause_draw_player(PauseImg *m, int player, int lit);
/* the item at the panel's point (x, y), for the pointer: a control (its
   row), a panel button shown, or a player button; -1 none */
int pause_item_at(float x, float y);

/* ---- the options menu (iOS, whose controls cannot be changed) ---- */

/* the options menu: the items one under the other, no list of the controls,
   each by its own picture over the panel (pause_draw_panel) */
enum { PAUSE_MENU_RESUME, PAUSE_MENU_AUTO, PAUSE_MENU_FPS, PAUSE_MENU_CONTROLS, PAUSE_MENU_CAMERA, PAUSE_MENU_QUIT, PAUSE_MENU_ITEMS };
void pause_menu_box(int item, float *x, float *y, float *w, float *h);
/* an item, lit while chosen; `on` is an option item's value (CONTROLS: 1 Modern); CAMERA shows `camera`, the view's name */
void pause_draw_menu_item(PauseImg *m, int item, int on, int lit, const char *camera);

/* the pause button in the window's corner, PAUSE_BUTTON points square in its
   own points: two bars, or a play triangle while the game is paused */
#define PAUSE_BUTTON 40
void pause_draw_button(PauseImg *m, int play);
/* the view button beside it (race/overhead.c), the same plate and size:
   what pressing it switches to, a cube seen from above (to_overhead) or a
   road going away from behind the car */
void pause_draw_view_button(PauseImg *m, int to_overhead);
/* those two glyphs' shapes in PAUSE_BUTTON's points (x right, y down), for
   the touch screen's button too (input/controls.c): the cube's three faces
   (top, left, right, 4 corners each) and the road (4 corners) with its
   three centre dashes (a segment and a half width each) */
extern const float pause_view_cube[3][8];
extern const float pause_view_road[8];
extern const float pause_view_dash[3][5];
/* the distance from (px, py) to the convex polygon xy of n corners, inside < 0 */
float pause_poly_distance(float px, float py, const float *xy, int n);

/* ---- the letters ---- */

const uint8_t *pause_glyph(char c);     /* a 5 x 7 capital's rows, bit 4 leftmost; NULL: none */

#endif
