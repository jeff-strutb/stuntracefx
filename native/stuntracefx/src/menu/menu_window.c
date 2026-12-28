/*
 * menu_window.c: the menus over the whole window (plan stage 10). The
 * screen is video's shape: the original's 256 x 224 picture at its origin.
 * Each menu screen draws what fills it past that picture and keeps the rest
 * to it (menu_draw.c); here, the 3D car's place on the picture, and the
 * count of the menus' updates the pictures between them are eased by.
 */
#include "menu/menu_art.h"
#include "menu/menu_look.h"
#include "menu/menu_window.h"
#include "video/picture.h"
#include "video/video.h"
#include "fx/fx_draw.h"

static int car;                         /* the 3D car is placed (menu_window_car_origin) */

void menu_window_screen(int with_car)
{
    if (!with_car)
        car = 0;
}

void menu_window_car_origin(void)
{
    const ScreenShape *sh = screen_shape();

    car = 1;
    fx_draw_set_origin(MENU_CAR_X + sh->origin_x, MENU_CAR_Y + sh->origin_y);
}

static uint32_t updates;

uint32_t menu_window_updates(void) { return updates; }

void menu_window_frame_end(void)
{
    updates++;
    pic.fills_window = 1;
    if (car)
        menu_window_car_origin();       /* the window may have changed shape */
    for (uint32_t i = 0; i < menu_pieces.count; i++)
        menu_art_piece(&menu_pieces.p[i]);
    menu_look_keep();                   /* what this update shows, its objects' pieces */
    menu_lines_keep();                  /* and what its row tables are made from */
}

void menu_window_frame_begin(void)
{
}
