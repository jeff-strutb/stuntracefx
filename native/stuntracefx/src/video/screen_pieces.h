/*
 * screen_pieces.h: the course screen's and the results' page's pieces, each
 * made from the screen's own state (screen_pieces.c; the records pages in
 * menu/records_screen.c).
 */
#ifndef STUNTRACEFX_SCREEN_PIECES_H
#define STUNTRACEFX_SCREEN_PIECES_H

#include "data/video_tables.h"
#include "video/screen_2d.h"

/* one piece: at x, y (240 on lies above the top), its tile and attribute as the cartridge's layouts give them,
   16 x 16 when large */
void piece_add(Pieces *out, uint8_t x, uint8_t y, uint8_t tile, uint8_t attr, int large);
/* the course's name centred on x, a piece a glyph into `out` (at most `max`): the count */
int course_name_pieces(int course, uint8_t tile_base, uint8_t x, uint8_t y, uint8_t attr, SpritePiece *out, int max);
void course_pieces(Pieces *out);
void records_pieces(Pieces *out);       /* the records page shown (menu/records_screen.c) */
void results_pieces(Pieces *out);
void course_pieces_hide(void);          /* the course screen's marker and records page put away */

#endif
