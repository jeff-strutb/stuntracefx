/*
 * screen_pieces.c: the course screen's and the results' page's pieces, made
 * from what their routines drew (state.h: g.course_marker, g.results_car,
 * g.results_arrows, g.results_*_shown), each piece where the routine put
 * it and in its art, colours and depth. The list's first piece is drawn
 * over the later ones.
 */
#include "data/race_tables.h"
#include "data/video_tables.h"
#include "system/state.h"
#include "video/screen_pieces.h"
#include "video/video.h"

/* the attribute's bit 0 picks the art's page: the race art's characters $200 or $300 on */
void piece_add(Pieces *out, uint8_t x, uint8_t y, uint8_t tile, uint8_t attr, int large)
{
    Piece *p;

    if (out->count >= PIECES_MAX)
        return;
    p = &out->p[out->count];
    p->x = (int16_t)x;
    p->y = (int16_t)(y >= 240 ? (int)y - 256 : (int)y);
    p->size = (uint8_t)(large ? 16 : 8);
    p->number = (uint16_t)(((attr & 1) ? RACE_ART_SPRITES + 0x100 : RACE_ART_SPRITES) + tile);
    p->art = race_art();
    p->sx = (uint16_t)ART_X(p->number);
    p->sy = (uint16_t)ART_Y(p->number);
    p->colours = (uint8_t)((attr >> 1) & 7);
    p->depth = (uint8_t)((attr >> 4) & 3);
    p->hflip = (uint8_t)((attr >> 6) & 1);
    p->vflip = (uint8_t)((attr >> 7) & 1);
    p->key = (uint16_t)out->count;
    out->count++;
}

/* a glyph a byte after the name's length; a byte with bit 7 is a space */
int course_name_pieces(int course, uint8_t tile_base, uint8_t x, uint8_t y, uint8_t attr, SpritePiece *out, int max)
{
    unsigned at = 0;
    uint8_t n = course_name_byte(course, at), pen = (uint8_t)(x - (uint8_t)(n * 4));
    int guard = 64, count = 0;

    at++;
    while (guard-- && count < max) {
        uint8_t c = course_name_byte(course, at);

        at++;
        if (c & 0x80) {
            pen = (uint8_t)(pen + 8);
            n--;
            continue;
        }
        out[count++] = (SpritePiece){ pen, y, (uint8_t)(c + tile_base), attr, 0 };
        pen = (uint8_t)(pen + 8);
        if (!--n)
            break;
    }
    return count;
}

/* ---- the course screen ---- */

/* the flashing group's colours by phase: sets 4, 5 and 3 in turn */
static uint8_t cycled_attr(uint8_t attr, uint8_t phase)
{
    static const uint8_t pal[2][3] = {{0x04, 0x08, 0x06}, {0x06, 0x04, 0x08}};
    unsigned k = (attr & 0x08) ? 0 : (attr & 0x02) ? 1 : 2;

    return (uint8_t)((attr & 0xF1) | pal[phase == 1][k]);
}

void course_pieces_hide(void)
{
    g.course_marker.shown = 0;
    g.records_page = 0;
}

/* The records page where one is up, else the flashing pieces at the cursor's course, every one large. */
void course_pieces(Pieces *out)
{
    uint16_t at;
    int n;

    out->count = 0;
    if (g.records_page) {
        records_pieces(out);
        return;
    }
    if (!g.course_marker.shown)
        return;
    at = flash_group_first(g.course_marker.set);
    n = (uint8_t)flash_group_count(g.course_marker.set);
    do {
        SpritePiece p = flash_group_piece(at);
        uint8_t ph = g.course_marker.phase;

        piece_add(out, (uint8_t)(p.x + (uint8_t)g.course_marker.pos), (uint8_t)(p.y + (uint8_t)(g.course_marker.pos >> 8)),
                  p.tile, ph ? cycled_attr(p.attr, ph) : p.attr, 1);
        at = (uint16_t)(at + 5);
    } while (--n > 0);
}

/* ---- the results' page ---- */

/* the page's car: twelve large pieces of its picture, those off the right or left left out */
static void results_car(Pieces *out)
{
    unsigned at = g.results_car.attr ? 0x24 : 0;
    int i;

    for (i = 0; i < 12; i++, at += 3) {
        SpritePiece piece = overlay_piece(at);
        uint16_t x = (uint16_t)(piece.x + g.results_car.x);

        if ((x & 0x8000) || x >= 0xF0)
            continue;
        piece_add(out, (uint8_t)x, (uint8_t)(piece.y + g.results_car.y), (uint8_t)(piece.tile + g.results_car.step),
                  (uint8_t)(0x10 | g.results_car.colours | g.results_car.attr), 1);
    }
}

/* the car choice's arrows either side of the car (ResultsMenu) */
static void results_arrows(Pieces *out)
{
    piece_add(out, (uint8_t)(g.results_arrows.x - 0x08), g.results_arrows.y, 0x19, 0x76, 0);
    piece_add(out, (uint8_t)(g.results_arrows.x + 0x40), g.results_arrows.y, 0x19, 0x36, 0);
}

/* the records' cars, three pieces each (the third large), in the colours of set 7, a frame by the record's tag, the
   four frames turning (records_wait) */
static void results_cars(Pieces *out)
{
    static const uint8_t ys[3] = {0x54, 0x6C, 0x84};
    int stunt = g.hud_mode == 1;
    uint8_t x = stunt ? 0x40 : 0x58;
    uint16_t empty = stunt ? 0x0000 : 0xFFFF;
    unsigned row;

    for (row = 0; row < 3; row++) {
        uint8_t tag = (uint8_t)g.record_tags[row], frame = tag >= 0x24 ? 9 : tag >= 0x18 ? 6 : tag >= 0x0C ? 3 : 0;
        uint16_t i;
        int k;

        if (g.record_times[row] == empty)
            continue;
        i = (uint16_t)(piece_set_of(g.piece_selector) + frame);
        i = piece_set_first(i);
        for (k = 0; k < 3; k++, i = (uint16_t)(i + 5)) {
            SpritePiece p = piece_set_piece(i);

            piece_add(out, (uint8_t)(x + p.x), (uint8_t)(ys[row] + p.y), (uint8_t)(0xF4 + p.tile),
                      (uint8_t)((p.attr & 0xF1) | 0x3E), k == 2);
        }
    }
}

/* the five letters of the word over the totals */
static void results_word(Pieces *out)
{
    int i;

    for (i = 0; i < 5; i++)
        piece_add(out, (uint8_t)(0xA5 + 8 * i), 0x4E, (uint8_t)(results_totals_word_letter(i) + 0xC0), 0x38, 0);
}

/* the course's name, centred on $67 at line $2F */
static void results_name(Pieces *out)
{
    SpritePiece name[32];
    int i, n = course_name_pieces(g.course, 0xC0, 0x67, 0x2F, 0x38, name, 32);

    for (i = 0; i < n; i++)
        piece_add(out, name[i].x, name[i].y, name[i].tile, name[i].attr, 0);
}

/* The results' page's pieces, front first: the page's car, the arrows, the records' cars, the word, the course's
   name. */
void results_pieces(Pieces *out)
{
    out->count = 0;
    if (g.results_car.shown)
        results_car(out);
    if (g.results_arrows.shown)
        results_arrows(out);
    if (g.results_cars_shown)
        results_cars(out);
    if (g.results_word_shown)
        results_word(out);
    if (g.results_name_shown)
        results_name(out);
}
