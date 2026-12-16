/*
 * menu_look.h: what each menu screen shows, as the screens' own state
 * (Jeff, 2026-12-16: the 2D rewrite). The screens' code sets it as their
 * states change; menu_draw.c draws each screen from it, its objects'
 * pieces and its row tables (menu_lines.c), back to front.
 */
#ifndef STUNTRACEFX_MENU_LOOK_H
#define STUNTRACEFX_MENU_LOOK_H

#include <stdint.h>

#include "nshvc/nshvc.h"
#include "video/screen_2d.h"
#include "video/video.h"

enum { LOOK_NONE, LOOK_LOGO, LOOK_TITLE, LOOK_LOADER, LOOK_COURSE_MENU, LOOK_CHAMPION };

/* what a screen shows (a row's table may say otherwise for its rows): its
   art (the title's, the granite), its second picture (the title's glow, the
   course menu's panels), its back (the title's checks), its objects */
enum { SHOWS_ART = 1, SHOWS_SECOND = 2, SHOWS_BACK = 4, SHOWS_PIECES = 16 };

/* the course menu: cross-fading from the loader, its panels sliding in, the
   selections in their box beside the car */
enum { COURSE_FADE, COURSE_SLIDE, COURSE_SELECT };

typedef struct {
    uint8_t screen;                     /* LOOK_ */
    uint8_t shows;                      /* SHOWS_ */
    /* the title */
    uint8_t title_lit;                  /* the art lit by its glow */
    uint8_t title_drop;                 /* the art falling away: the falling art in front of the title's */
    uint8_t title_erase;                /* the erase question: black in its box */
    int16_t art_y;                      /* the falling art's height */
    /* the course menu */
    uint8_t course_stage;               /* COURSE_ */
    uint8_t car;                        /* the 3D car in its box */
    int16_t granite_x;                  /* the granite page's place */
    uint16_t darken;                    /* the car's box darkened by this grey (0-31) */
    /* the championship */
    uint8_t pieces_everywhere;          /* its objects no longer kept to the rising panels' rows */
} MenuLook;

extern MenuLook menu_look;

/* what the screen's row tables say for each of the original's rows, as
   the screen's own: the tables are runs of a row count and a value, which
   the screen's objects change as they move */
typedef struct {
    uint8_t layers_on, edges_on, second_x_on, second_y_on, darken_on, covered_on, reveal_on, pieces_right_on;
    uint8_t layers[224];                /* SHOWS_ bits on the row */
    int16_t left[224], right[224];      /* the title's erase box on the row, original columns (left > right: none) */
    int32_t second_x[224], second_y[224];   /* the second picture's place on the row */
    uint8_t darken[224];                /* the course menu: the car's box darkened on the row */
    uint8_t covered[224];               /* 1: the granite and the car not shown in the box; 2: the panels */
    int16_t reveal[224];                /* the course menu: the panels and objects shown from this column on */
    int16_t pieces_right[224];          /* the championship: its objects shown up to this column */
} MenuRows;

/* the rows for the picture being drawn: between updates the update
   before's, their places eased toward the newest's */
const MenuRows *menu_rows(void);

/* which of a screen's tables run (menu_tables.h) */
void menu_lines_set(int set, uint8_t channels);

/* the objects' pieces, built each update (actors.c) */
extern Pieces menu_pieces;

/* the menus' update ends: what it left is kept for the pictures between it
   and the next (menu_draw.c) */
void menu_look_keep(void);

/* the course menu's and championship's sets: 8-bit art, the panels', the loader's (screens.c) */
void menu_sets(nshvc_tiles *eight, nshvc_tiles *panels, nshvc_tiles *load);

/* the menu screen drawn: one list */
nshvc_draw_list menu_draw(const ScreenShape *sh);

#endif
