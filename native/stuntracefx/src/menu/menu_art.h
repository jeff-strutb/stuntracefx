/*
 * menu_art.h: the menu screens' art, decoded from their data files as the
 * game starts: each screen's pictures, composed and named, the objects'
 * art for each screen, and the animation frames their pieces show.
 */
#ifndef STUNTRACEFX_MENU_ART_H
#define STUNTRACEFX_MENU_ART_H

#include <stdint.h>

#include "video/art.h"
#include "video/screen_2d.h"

enum { GRANITE_FRAMES = 8, CHAMPION_STEPS = 4 };

typedef struct {
    ArtPicture title_art, title_glow, title_falling;    /* two pages each */
    ArtPicture checks;                  /* the title's back */
    ArtPicture loader;                  /* the loading screen's pattern */
    ArtPicture panels;                  /* the course menu's */
    ArtPicture granite[GRANITE_FRAMES];             /* the course menu's two pages of granite, by frame */
    ArtPicture champion_granite[GRANITE_FRAMES];    /* the championship's one */
    ArtPicture champion_panels[1 + CHAMPION_STEPS]; /* [0] as opened, then with each step of the selection's picture */
} MenuPictures;

extern MenuPictures menu_pictures;

/* the objects' art, by the screen */
typedef enum { MENU_SPRITES_LOGO, MENU_SPRITES_TITLE, MENU_SPRITES_COURSE, MENU_SPRITES_CHAMPION, MENU_SPRITES_SHEETS } MenuSheet;

void menu_art_load(void);

/* from now on the objects' pieces are the sheet's, none showing a frame */
void menu_art_sprites(MenuSheet sheet);
/* the two places from `number` show the two of the animation frame art at `frame` (menu_tables.h) */
void menu_art_frame(unsigned number, uint16_t frame);
/* a piece's rectangle, by its number: the frame it shows, or the sheet's own */
void menu_art_piece(Piece *p);

/* the course menu's granite: the car box's blank cells on its second page too (from `first` on), or that page plain */
void menu_art_grid(uint16_t first, int second_page);

/* the championship's panels composed: its two pages of layout (the class's colours and the chosen car's in them), and
   the selection's picture's steps for the car chosen */
void menu_art_champion(const uint16_t *pages, int choice);

#endif
