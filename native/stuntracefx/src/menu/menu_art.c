/*
 * menu_art.c: the menu screens' art (menu_art.h).
 */
#include <string.h>

#include "data/menu_tables.h"
#include "menu/menu_art.h"
#include "video/between.h"

MenuPictures menu_pictures;

enum {
    SPRITE_PLACES = 512, FRAME_PLACES = 0x340, GRANITE_FRAME_PLACES = 0x100, CHAMPION_FRAME_PLACES = 0x40,
    ART_PLACES = 1024, PANEL_PLACES = 512, TEXT_PLACES = 512, LOADER_PLACES = 64,
    GRANITE_AT = 0x100, GRANITE_PLACES = GRANITE_AT + 16,
    CHAMPION_PICTURE_AT = 0x200, CHAMPION_STEP_AT = 0x15C,
    PAGE_CELLS = 0x400, PAGE_BYTES = 0x800
};

static ArtImage sheets[MENU_SPRITES_SHEETS];
static ArtImage frames[2];              /* by MenuFrames: the objects' and the granite's */
static ArtImage champion_frames;
static ArtImage champion_art[1 + CHAMPION_STEPS];
static const ArtImage *sheet = &sheets[MENU_SPRITES_LOGO];
/* each sheet place showing an animation frame: 1 + the frames' place, the granite's from $8001; 0 the sheet's own */
static uint16_t shows[SPRITE_PLACES];
/* the granite's page as the data has it: plain */
static uint16_t granite_page[PAGE_CELLS];
static ArtImage granite_art[GRANITE_FRAMES];

static uint8_t data[0x8000];

static uint32_t unpack(MenuPicture p)
{
    return menu_picture_unpack(p, data, sizeof data);
}

static uint32_t at_most(uint32_t n, uint32_t most) { return n < most ? n : most; }

/* a picture's layout pages, from page `first` on, into the four the screens' pictures are laid out by */
static void pages_take(uint16_t pages[4][PAGE_CELLS], int first, uint32_t bytes)
{
    uint32_t i;

    for (i = 0; i < bytes / PAGE_BYTES && first + (int)i < 4; i++)
        memcpy(pages[first + (int)i], data + i * PAGE_BYTES, PAGE_BYTES);
}

/* a picture two pages across */
static void two_pages(ArtPicture *p, const ArtImage *art, int colours, const uint16_t *left, const uint16_t *right)
{
    art_picture_make(p, 64, 32);
    art_compose(p, art, colours, 0, 0, 32, 32, left);
    art_compose(p, art, colours, 32, 0, 32, 32, right);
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

static void sprites_load(void)
{
    uint32_t n;
    int i;

    for (i = 0; i < MENU_SPRITES_SHEETS; i++)
        art_image_make(&sheets[i], SPRITE_PLACES);
    art_decode(&sheets[MENU_SPRITES_LOGO], 0, menu_tiles(MENU_TILES_LOGO_SPRITES), 0x720, 4);
    n = unpack(MENU_PIC_TITLE_SPRITES);
    art_decode(&sheets[MENU_SPRITES_TITLE], 0, data, n, 4);
    n = unpack(MENU_PIC_MENU_SPRITES);
    art_decode(&sheets[MENU_SPRITES_COURSE], 0, data, at_most(n, 0x4000), 4);
    n = unpack(MENU_PIC_CHAMPION_SPRITES);
    art_decode(&sheets[MENU_SPRITES_CHAMPION], 0, data, n, 4);

    art_image_make(&frames[MENU_FRAMES_SPRITES], FRAME_PLACES);
    art_image_make(&frames[MENU_FRAMES_GRANITE], GRANITE_FRAME_PLACES);
    n = unpack(MENU_PIC_SPRITE_FRAMES);
    art_decode(&frames[MENU_FRAMES_SPRITES], 0, data, at_most(n, FRAME_PLACES * 32), 4);
    n = unpack(MENU_PIC_GRANITE_FRAMES);
    art_decode(&frames[MENU_FRAMES_GRANITE], 0, data, at_most(n, GRANITE_FRAME_PLACES * 32), 4);
}

static void title_load(uint16_t pages[4][PAGE_CELLS])
{
    static ArtImage front, back, text_art, loader_art;
    static uint16_t text[PAGE_CELLS];
    uint32_t n;

    art_image_make(&front, ART_PLACES);
    art_image_make(&back, ART_PLACES);
    art_image_make(&text_art, TEXT_PLACES);
    art_image_make(&loader_art, LOADER_PLACES);
    n = unpack(MENU_PIC_TITLE_BG2_PAGE2);
    pages_take(pages, 2, n);
    n = unpack(MENU_PIC_TITLE_BG1_TILES);
    art_decode(&front, 0, data, n, 4);
    n = unpack(MENU_PIC_TITLE_BG1_MAP);
    pages_take(pages, 0, n);
    n = unpack(MENU_PIC_TITLE_BG2_TILES);
    art_decode(&back, 0, data, n, 4);
    n = unpack(MENU_PIC_TITLE_BG2_PAGE1);
    pages_take(pages, 1, n);
    if (unpack(MENU_PIC_TITLE_CHECKS_MAP) >= PAGE_BYTES)
        memcpy(text, data, sizeof text);
    art_decode(&text_art, 0, menu_tiles(MENU_TILES_TITLE_TEXT), 0x40, 2);
    art_decode(&loader_art, 0, menu_tiles(MENU_TILES_LOADER), 4 * 32, 4);

    two_pages(&menu_pictures.title_art, &front, ART_16, pages[0], pages[1]);
    two_pages(&menu_pictures.title_glow, &back, ART_16, pages[1], pages[2]);
    two_pages(&menu_pictures.title_falling, &sheets[MENU_SPRITES_TITLE], ART_16, pages[2], pages[3]);
    art_picture_make(&menu_pictures.checks, 32, 32);
    art_compose(&menu_pictures.checks, &text_art, ART_4, 0, 0, 32, 32, text);
    art_picture_make(&menu_pictures.loader, 32, 32);
    art_compose(&menu_pictures.loader, &loader_art, ART_16, 0, 0, 32, 32, text);
}

static void course_menu_load(uint16_t pages[4][PAGE_CELLS])
{
    static ArtImage panel_art;
    static uint16_t grid[PAGE_CELLS];
    uint32_t n;
    int i, x, y, f;

    art_image_make(&panel_art, PANEL_PLACES);
    n = unpack(MENU_PIC_MENU_BG2_TILES);
    art_decode(&panel_art, 0, data, n, 4);
    n = unpack(MENU_PIC_MENU_BG2_MAP);
    pages_take(pages, 2, n);
    two_pages(&menu_pictures.panels, &panel_art, ART_16, pages[2], pages[3]);

    /* the granite: 28 rows of the data's layout, its places from $100 on the frame's 16, and 4 rows of the same 4 x 4
       repeat that goes on round the page */
    unpack(MENU_PIC_GRANITE_MAP);
    for (i = 0; i < 28 * 32; i++)
        granite_page[i] = (uint16_t)((data[2 * i] | data[2 * i + 1] << 8) + GRANITE_AT);
    for (y = 28; y < 32; y++)
        for (x = 0; x < 32; x++)
            granite_page[y * 32 + x] = (uint16_t)(GRANITE_AT + ((y & 3) << 2) + (x & 3));
    grid_page(grid, 0);
    unpack(MENU_PIC_GRANITE_FRAMES);
    for (f = 0; f < GRANITE_FRAMES; f++) {
        art_image_make(&granite_art[f], GRANITE_PLACES);
        art_decode(&granite_art[f], GRANITE_AT, data + f * 0x400, 0x400, 8);
        two_pages(&menu_pictures.granite[f], &granite_art[f], ART_256, grid, granite_page);
        art_picture_make(&menu_pictures.champion_granite[f], 32, 32);
        art_compose(&menu_pictures.champion_granite[f], &granite_art[f], ART_256, 0, 0, 32, 32, granite_page);
    }
}

static void champion_load(void)
{
    uint32_t n;
    int s;

    art_image_make(&champion_frames, CHAMPION_FRAME_PLACES);
    n = unpack(MENU_PIC_CHAMPION_FRAMES);
    art_decode(&champion_frames, 0, data, at_most(n, CHAMPION_FRAME_PLACES * 32), 4);
    for (s = 0; s <= CHAMPION_STEPS; s++)
        art_image_make(&champion_art[s], ART_PLACES);
    /* the panels' art, and from $200 the courses' names in the panels' boxes (the data's 8-bit picture read as 4-bit) */
    n = unpack(MENU_PIC_CHAMPION_8BPP);
    art_decode(&champion_art[0], CHAMPION_PICTURE_AT, data, n, 4);
    n = unpack(MENU_PIC_CHAMPION_BG2_TILES);
    art_decode(&champion_art[0], 0, data, n, 4);
    for (s = 1; s <= CHAMPION_STEPS; s++)
        art_copy(&champion_art[s], 0, &champion_art[0], 0, ART_PLACES);
    for (s = 0; s <= CHAMPION_STEPS; s++)
        art_picture_make(&menu_pictures.champion_panels[s], 64, 32);
}

void menu_art_load(void)
{
    static uint16_t pages[4][PAGE_CELLS];

    sprites_load();
    title_load(pages);
    course_menu_load(pages);
    champion_load();
}

void menu_art_sprites(MenuSheet which)
{
    sheet = &sheets[which];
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
        p->art = &frames[(shows[n] & 0x8000) ? MENU_FRAMES_GRANITE : MENU_FRAMES_SPRITES];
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
        video_picture_write(&menu_pictures.granite[f], &granite_art[f], ART_256, 32, 0, 32, 32,
                            second_page ? grid : granite_page);
}

void menu_art_champion(const uint16_t *pages, int choice)
{
    int s;

    for (s = 0; s <= CHAMPION_STEPS; s++) {
        ArtPicture *p = &menu_pictures.champion_panels[s];

        if (s)
            art_copy(&champion_art[s], CHAMPION_STEP_AT, &champion_frames, menu_champion_frame(s - 1, choice) / 32u, 4);
        art_compose(p, &champion_art[s], ART_16, 0, 0, 32, 32, pages);
        art_compose(p, &champion_art[s], ART_16, 32, 0, 32, 32, pages + PAGE_CELLS);
    }
}
