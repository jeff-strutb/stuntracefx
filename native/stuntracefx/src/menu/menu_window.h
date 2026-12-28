/*
 * menu_window.h: the menus over the whole window (plan stage 10). The
 * original's 256 x 224 picture sits at the screen's origin (video's screen
 * shape); each screen's draw (menu_draw.c) fills the screen past it.
 */
#ifndef STUNTRACEFX_MENU_WINDOW_H
#define STUNTRACEFX_MENU_WINDOW_H

#include <stdint.h>

#include "nshvc/nshvc.h"
#include "video/picture.h"

/* A screen opening: whether it has the course menu's 3D car. */
void menu_window_screen(int with_car);

/* The 3D car's place on the picture: the granite's box for it, 13 x 11 cells
   from the map's (32, 96), whose row 1 is the picture's row 0. */
enum { MENU_CAR_X = 32, MENU_CAR_Y = 95 };
void menu_window_car_origin(void);

/* The menus' update ends and begins. */
void menu_window_frame_end(void);
void menu_window_frame_begin(void);

/* the menus' updates so far: a picture between two updates eases between
   the last two (menu_draw.c, menu_lines.c) */
uint32_t menu_window_updates(void);

/* video's hook for the pictures between the menus' updates (menu_draw.c) */
void menu_between(Picture *shown, float between);
void menu_lines_keep(void);             /* at an update's end: what its row tables are made from */

#endif
