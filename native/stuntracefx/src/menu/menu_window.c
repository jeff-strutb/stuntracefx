/*
 * menu_window.c: the menus over the whole window (plan stage 10, the
 * decisions of the remaster's menuwindow.c made with what the game knows).
 *
 * The screen is video's shape: the original's 256 x 224 picture at its
 * origin. Each menu screen says which layers are kept to that picture
 * (panels, art, text, the 3D car, sprites) and which go on past it: the
 * backgrounds. The title's checks, the loader's pattern and the
 * championship's granite fill their whole maps with a repeating pattern, so
 * wrapped they fill any window. The course menu's granite map also holds the
 * car window's grid and, below its 28th row, nothing; wrapped, those would
 * repeat into the margins. There the page shows on the picture and the
 * granite's 4 x 4 pattern goes on around it at the same scroll
 * (video/screen_2d.c, menu_window_granite).
 *
 * The moved windows and the clip are what video_draw shows; the game's own
 * code keeps the original's windows in pic during its update
 * (menu_window_frame_begin puts them back).
 */
#include <string.h>

#include "menu/menu_window.h"
#include "video/between.h"
#include "video/picture.h"
#include "video/video.h"
#include "fx/fx_draw.h"

static struct {
    uint8_t kept;                       /* KEEP_ bits of the current screen */
    int granite;                        /* BG1 is the course menu's granite */
    int car;                            /* the 3D car is placed (menu_window_car_origin) */
    /* the original's, while the larger screen's are in pic */
    int swapped;
    nshvc_windows windows;
} mw;

void menu_window_screen(uint8_t kept, int granite_bg1)
{
    mw.kept = kept;
    mw.granite = granite_bg1;
    if (!granite_bg1)
        mw.car = 0;
}

void menu_window_car_origin(void)
{
    const ScreenShape *sh = screen_shape();

    mw.car = 1;
    fx_draw_set_origin(32 + sh->origin_x, 96 + sh->origin_y);
}

int32_t menu_window_left(int32_t x)
{
    const ScreenShape *sh = screen_shape();

    return x == 0 ? 0 : x + sh->origin_x;
}

int32_t menu_window_right(int32_t x)
{
    const ScreenShape *sh = screen_shape();

    return x >= 255 ? sh->width - 1 : x + sh->origin_x;
}

static void window_move(nshvc_window *w)
{
    const ScreenShape *sh = screen_shape();

    if (w->left > w->right) {           /* covers nothing: still nothing */
        w->left += sh->origin_x;
        w->right += sh->origin_x;
        return;
    }
    w->left = menu_window_left(w->left);
    w->right = menu_window_right(w->right);
}

int menu_window_granite(void)
{
    return mw.granite && pic.bg[0].map.id == menu_video.pages_0_1.id && !pic.bg[0].draw_list.id;
}

static uint32_t updates;

uint32_t menu_window_updates(void) { return updates; }

void menu_window_frame_end(void)
{
    int i;

    updates++;
    pic.fills_window = 1;
    for (i = 0; i < 3; i++)
        pic.layer_clip[i] = (mw.kept >> i) & 1;
    pic.layer_clip[3] = 1;
    pic.layer_clip[4] = (mw.kept & KEEP_SPRITES) != 0;
    if (mw.car)
        menu_window_car_origin();       /* the window may have changed shape */
    mw.windows = pic.windows;
    mw.swapped = 1;
    window_move(&pic.windows.w[0]);
    window_move(&pic.windows.w[1]);
    menu_tween_keep();                  /* who drew this update's sprites */
    menu_lines_keep();                  /* and what its per-line tables are made from */
}

void menu_window_frame_begin(void)
{
    if (!mw.swapped)
        return;
    pic.windows = mw.windows;
    mw.swapped = 0;
}
