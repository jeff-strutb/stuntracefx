/*
 * menu_art.c: the menu screens' art (menu_art.h).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "data/art_files.h"
#include "data/menu_tables.h"
#include "menu/menu_art.h"
#include "video/between.h"

MenuPictures menu_pictures;

enum {
    SPRITE_PLACES = 512, ART_PLACES = 1024, CHAMPION_STEP_AT = 0x15C,
    PAGE_CELLS = 0x400
};

static const ArtImage *sheets[MENU_SPRITES_SHEETS];
static const ArtImage *frames[2];       /* by MenuFrames: the objects' and the granite's */
static const ArtImage *champion_frames;
static ArtImage champion_art[1 + CHAMPION_STEPS];
static const ArtImage *sheet;
/* each sheet place showing an animation frame: 1 + the frames' place, the granite's from $8001; 0 the sheet's own */
static uint16_t shows[SPRITE_PLACES];
/* the granite's page as the data has it: plain */
static uint16_t granite_page[PAGE_CELLS];
static const ArtImage *granite_art[GRANITE_FRAMES];

static const ArtImage *piece_of(const char *name)
{
    const ArtImage *a = art_sheet(name);

    if (!a) {
        fprintf(stderr, "stuntracefx: data/art/sheets has no %s\n", name);
        abort();
    }
    return a;
}

/* the car's box on a page of granite: 13 x 11 cells in front, from `first`, columns 11 apart */
static void grid_page(uint16_t *page, uint16_t first)
{
    int x, y;

    memcpy(page, granite_page, sizeof granite_page);
    for (y = 12; y < 23; y++)
        for (x = 4; x < 17; x++)
            page[y * 32 + x] = (uint16_t)((first + (y - 12) + (x - 4) * 0x0B) | 0x2000);
}

void menu_art_load(void)
{
    const uint8_t *page;
    const ArtImage *panels;
    uint32_t size = 0;
    char name[32];
    int f, s;

    sheets[MENU_SPRITES_LOGO] = piece_of("menu/sprites_logo");
    sheets[MENU_SPRITES_TITLE] = piece_of("menu/sprites_title");
    sheets[MENU_SPRITES_COURSE] = piece_of("menu/sprites_course");
    sheets[MENU_SPRITES_CHAMPION] = piece_of("menu/sprites_champion");
    sheet = sheets[MENU_SPRITES_LOGO];
    frames[MENU_FRAMES_SPRITES] = piece_of("menu/frames_sprites");
    frames[MENU_FRAMES_GRANITE] = piece_of("menu/frames_granite");
    champion_frames = piece_of("menu/champion_frames");

    page = art_map("menu/granite_page", &size);
    if (page && size == sizeof granite_page)
        memcpy(granite_page, page, sizeof granite_page);

    art_picture_load(&menu_pictures.title_art, "menu/title_art");
    art_picture_load(&menu_pictures.title_glow, "menu/title_glow");
    art_picture_load(&menu_pictures.title_falling, "menu/title_falling");
    art_picture_load(&menu_pictures.checks, "menu/checks");
    art_picture_load(&menu_pictures.loader, "menu/loader");
    art_picture_load(&menu_pictures.panels, "menu/panels");
    for (f = 0; f < GRANITE_FRAMES; f++) {
        snprintf(name, sizeof name, "menu/granite_%d", f);
        granite_art[f] = piece_of(name);
        art_picture_load(&menu_pictures.granite[f], name);
        snprintf(name, sizeof name, "menu/champion_granite_%d", f);
        art_picture_load(&menu_pictures.champion_granite[f], name);
    }

    /* the championship's panels: each step's art is the panels' with the selection's picture put in as it goes */
    panels = piece_of("menu/champion_panels");
    for (s = 0; s <= CHAMPION_STEPS; s++) {
        art_image_make(&champion_art[s], ART_PLACES);
        art_copy(&champion_art[s], 0, panels, 0, ART_PLACES);
        art_picture_make(&menu_pictures.champion_panels[s], 64, 32);
    }
}

void menu_art_sprites(MenuSheet which)
{
    sheet = sheets[which];
    memset(shows, 0, sizeof shows);
}

void menu_art_frame(unsigned number, uint16_t frame)
{
    uint32_t at;
    MenuFrames from = menu_frames_place(frame, &at);
    uint16_t v = (uint16_t)((at / 32u + 1u) | (from == MENU_FRAMES_GRANITE ? 0x8000u : 0u));

    if (number + 1 < SPRITE_PLACES) {
        shows[number] = v;
        shows[number + 1] = (uint16_t)(v + 1);
    }
}

void menu_art_piece(Piece *p)
{
    unsigned n = p->number % SPRITE_PLACES;

    p->art = sheet;
    if (shows[n]) {
        p->art = frames[(shows[n] & 0x8000) ? MENU_FRAMES_GRANITE : MENU_FRAMES_SPRITES];
        n = (unsigned)(shows[n] & 0x7FFF) - 1u;
    }
    p->sx = (uint16_t)ART_X(n);
    p->sy = (uint16_t)ART_Y(n);
}

void menu_art_grid(uint16_t first, int second_page)
{
    static uint16_t grid[PAGE_CELLS];
    int f;

    grid_page(grid, first);
    for (f = 0; f < GRANITE_FRAMES; f++)
        video_picture_write(&menu_pictures.granite[f], granite_art[f], ART_256, 32, 0, 32, 32,
                            second_page ? grid : granite_page);
}

void menu_art_champion(const uint16_t *pages, int choice)
{
    int s;

    for (s = 0; s <= CHAMPION_STEPS; s++) {
        ArtPicture *p = &menu_pictures.champion_panels[s];

        if (s)
            art_copy(&champion_art[s], CHAMPION_STEP_AT, champion_frames, menu_champion_frame(s - 1, choice) / 32u, 4);
        art_compose(p, &champion_art[s], ART_16, 0, 0, 32, 32, pages);
        art_compose(p, &champion_art[s], ART_16, 32, 0, 32, 32, pages + PAGE_CELLS);
    }
}
