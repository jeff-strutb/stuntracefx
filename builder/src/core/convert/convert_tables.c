/*
 * convert_tables.c: the game's data tables from the player's ROM, each written
 * in the form the game uses (native/stuntracefx/src/data/formats/): typed
 * arrays and fixed-layout structs, links between entries as indices.
 *
 *   data/tables/race      the race's and the HUD's tables
 *   data/tables/demos     the attract demos' scripts
 *   data/tables/video     colours, sprite pieces, windows
 *   data/tables/menu      the menus' tables
 *   data/tables/objects   object entries, camera lists and paths, trigger areas
 *
 * A table's place is a range of the ROM; a read past its end is 0.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "convert.h"
#include "data/formats/menu.h"
#include "data/formats/objects.h"
#include "data/formats/race.h"
#include "data/formats/video.h"
#include "data/object_tables.h"      /* CarScript */

#define COUNT(a) ((unsigned)(sizeof(a) / sizeof((a)[0])))

typedef struct {
    const uint8_t *p;
    uint32_t size;
} Range;

static Range range(const SrfxConvert *c, uint32_t start, uint32_t size)
{
    return (Range){c->rom + start, size};
}

static uint8_t rb(Range r, uint32_t at) { return at < r.size ? r.p[at] : 0; }
static uint16_t rw(Range r, uint32_t at)
{
    return at + 1 < r.size ? (uint16_t)(r.p[at] | r.p[at + 1] << 8) : 0;
}

/* `n` words or bytes of a range from `at` on */
static void words(uint16_t *to, unsigned n, Range r, uint32_t at)
{
    for (unsigned i = 0; i < n; i++)
        to[i] = rw(r, at + 2 * i);
}
static void bytes(uint8_t *to, unsigned n, Range r, uint32_t at)
{
    for (unsigned i = 0; i < n; i++)
        to[i] = rb(r, at + i);
}
#define WORDS(dst, start, size) words(dst, COUNT(dst), range(c, start, size), 0)
#define BYTES(dst, start) bytes(dst, COUNT(dst), range(c, start, sizeof(dst)), 0)

/* The two blocks of code and data the original copied to work RAM and ran
   there; their words name places by the addresses they ran at. */
static uint32_t ram_at(uint16_t address) { return (uint16_t)(address - 0xA2D9); }
static uint32_t block_at(uint16_t address) { return (uint16_t)(address - 0x0800); }
static Range ram_tables(const SrfxConvert *c) { return range(c, 0x010000, 21670); }
static Range object_block(const SrfxConvert *c) { return range(c, 0x058000, SRFX_MENU_BLOCK_LOADED); }

/* a car's script by the word the data names it with (bank $09), and that word */
static const uint16_t CAR_WORDS[CAR_SCRIPTS] = {
    [CAR_F_TYPE] = 0x81B9, [CAR_COUPE] = 0x853D, [CAR_4WD] = 0x8411, [CAR_2WD] = 0x82E5,
    [CAR_RIVAL_F_TYPE] = 0x876E, [CAR_RIVAL_COUPE] = 0x8AA8, [CAR_RIVAL_4WD] = 0x8990,
    [CAR_RIVAL_2WD] = 0x8886, [CAR_BONUS_TRUCK] = 0x8669,
};
_Static_assert(CAR_SCRIPTS == SRFX_CARS, "the cars");

static uint16_t car_of(uint16_t word)
{
    for (unsigned i = CAR_NONE + 1; i < CAR_SCRIPTS; i++)
        if (CAR_WORDS[i] == word)
            return (uint16_t)i;
    return CAR_NONE;
}

static int fail(SrfxConvert *c, const char *what)
{
    snprintf(c->err, c->errlen, "the ROM's %s does not convert", what);
    return 0;
}

/* The header filled in, the file written and the struct freed. */
static int emit(SrfxConvert *c, const char *name, const char *magic, uint32_t version, uint32_t count, void *file,
                size_t size)
{
    SrfxFileHeader *h = file;
    int ok;

    memcpy(h->magic, magic, sizeof h->magic);
    h->version = version;
    h->count = count;
    h->size = (uint32_t)size;
    ok = srfx_write(c, name, file, size);
    free(file);
    return ok;
}

static void *room(SrfxConvert *c, size_t size)
{
    void *p = calloc(1, size);

    if (!p)
        snprintf(c->err, c->errlen, "out of memory");
    return p;
}

/* ---- the race and the HUD ------------------------------------------------- */

static int race(SrfxConvert *c)
{
    SrfxRaceTables *t = room(c, sizeof *t);
    Range r;
    unsigned i, k, n, first, used = 0;

    if (!t)
        return 0;

    /* a word a course: its first pair's place in bank $04; then the pairs, counted from the file's start */
    r = range(c, 0x0244D1, 196);
    for (i = 0; i < SRFX_CATCH_UPS; i++)
        t->catch_up[i] = (SrfxCatchUp){rw(r, 4 * i), rw(r, 4 * i + 2)};
    for (i = 0; i < SRFX_CATCH_UP_LEVELS; i++)
        t->catch_up_first[i] = (uint8_t)((uint16_t)(rw(r, 2 * i) - 0xC4D1) / 4);

    WORDS(t->drive_factors, 0x024781, 64);
    WORDS(t->zoom_boxes, 0x01FC11, 184);
    WORDS(t->zoom_targets, 0x01FB8E, 40);
    WORDS(t->flash_sprite_places, 0x017C58, 8);
    WORDS(t->course_palette, 0x0F8200, 1024);
    WORDS(t->champion_palette, 0x0F8600, 512);
    WORDS(t->car_pictures, 0x03CCB7, 8);
    /* seven bytes a block's transfer: its length at +5 */
    r = range(c, 0x01F80D, 98);
    for (i = 0; i < COUNT(t->transfer_lengths); i++)
        t->transfer_lengths[i] = rw(r, i * 7 + 5);
    WORDS(t->start_time_sizes, 0x03E33A, 10);
    WORDS(t->tally_glyphs, 0x03DFA0, 50);
    WORDS(t->tally_x_ends, 0x03DF70, 50);
    t->tally_x_ends[0] = 0;                     /* its place is in the code before the table: read as 0 */
    WORDS(t->big_digit_glyphs, 0x038E3E, 20);
    WORDS(t->small_digit_glyphs, 0x038E52, 62);
    WORDS(t->digit_grow_sizes, 0x03918F, 14);
    WORDS(t->frame_x_offsets, 0x039806, 14);
    WORDS(t->frame_tail_a_widths, 0x0397EE, 12);
    WORDS(t->frame_tail_a_steps, 0x0397FA, 12);
    WORDS(t->frame_tail_b_widths, 0x0397D6, 12);
    WORDS(t->frame_tail_b_steps, 0x0397E2, 12);
    WORDS(t->frame_middle_widths, 0x0397BE, 12);
    WORDS(t->frame_middle_steps, 0x0397CA, 12);
    WORDS(t->glyph_sprite_xs, 0x025A7A, 20);
    WORDS(t->glyph_sprite_glyphs, 0x025A8E, 20);
    WORDS(t->glyph_grow_sizes, 0x025AA2, 16);
    WORDS(t->glyph_grow_scales, 0x025AB2, 16);
    WORDS(t->glyph_grow_x_offsets, 0x025AC2, 16);
    WORDS(t->glyph_grow_y_offsets, 0x025AD2, 16);
    words(t->map_marker_looks, COUNT(t->map_marker_looks), object_block(c), block_at(0x0B46));
    r = range(c, 0x038DDA, 80);
    for (i = 0; i < COUNT(t->countdown_shapes); i++)
        t->countdown_shapes[i] = (SrfxHudShape){rw(r, 8 * i), rw(r, 8 * i + 2), rw(r, 8 * i + 4), rw(r, 8 * i + 6)};

    /* a word a message (its place in bank $04), then the messages: a length byte, then a glyph word a letter */
    r = range(c, 0x025F6D, 219);
    first = r.size;
    for (n = 0; 2 * n < first && n < SRFX_MESSAGES; n++) {
        unsigned at = (uint16_t)(rw(r, 2 * n) - 0xDF6D);

        if (at < first)
            first = at;
    }
    if (2 * n != first) {
        free(t);
        return fail(c, "HUD messages");
    }
    for (i = 0; i < n; i++) {
        unsigned at = (uint16_t)(rw(r, 2 * i) - 0xDF6D), letters = rw(r, at) & 0x00FF;

        if (used + letters > SRFX_MESSAGE_GLYPHS) {
            free(t);
            return fail(c, "HUD messages");
        }
        t->messages[i] = (SrfxMessage){(uint16_t)letters, (uint16_t)used};
        for (k = 0; k < letters; k++)
            t->message_glyphs[used++] = rw(r, at + 1 + 2 * k);
    }

    BYTES(t->sine, 0x0016FE);
    BYTES(t->stunt_courses, 0x01FB86);
    BYTES(t->battle_courses, 0x01FB8A);
    BYTES(t->class_times, 0x01D810);
    BYTES(t->course_times, 0x01D813);
    /* the times' data ends at $01D8B3: what follows is the original's code, read as 0 */
    memset(t->course_times + (0x01D8B3 - 0x01D813), 0, sizeof t->course_times - (0x01D8B3 - 0x01D813));
    BYTES(t->stunt_times, 0x01D8A3);
    BYTES(t->banner_sizes, 0x03E95A);
    BYTES(t->stunt_count_steps, 0x03E115);
    BYTES(t->car_choices, 0x03CE93);
    BYTES(t->totals_word_letters, 0x03D5AD);
    BYTES(t->class_name_tiles, 0x016FD6);
    BYTES(t->laps_to_go_heights, 0x0385CC);
    BYTES(t->sound_race_start, 0x01EDEF);
    BYTES(t->sound_course_screen, 0x05FB18);
    BYTES(t->sound_flag, 0x0250D6);
    return emit(c, SRFX_RACE_FILE, SRFX_RACE_MAGIC, SRFX_RACE_VERSION, 1, t, sizeof *t);
}

/* ---- the attract demos ---------------------------------------------------- */

static int demos(SrfxConvert *c)
{
    /* where each demo's script starts: the three attract demos', then the ending's three */
    static const uint16_t starts[SRFX_DEMOS] = {0x0000, 0x006B, 0x00FC, 0x0159, 0x01FA, 0x0287};
    static const uint8_t length[14] = {0, 3, 4, 3, 0, 1, 1, 1, 1, 5, 3, 1, 3, 3};
    SrfxDemos *t = room(c, sizeof *t);
    Range r = range(c, 0x018004, 1593);
    unsigned i, n = 0;

    if (!t)
        return 0;
    for (i = 0; i < SRFX_DEMOS; i++) {
        uint32_t at = starts[i];

        t->demos[i] = (SrfxDemo){(uint16_t)n, (uint8_t)car_of(rw(r, at)), (uint8_t)rw(r, at + 2)};
        at += 3;
        for (;;) {
            SrfxDemoCommand d = {0, 0, rb(r, at), 0};

            if (d.code >= COUNT(length) || !length[d.code])
                d.code = SRFX_DEMO_END;
            switch (d.code) {
            case SRFX_DEMO_HANDLER:
            case SRFX_DEMO_AT_FRAME:
            case SRFX_DEMO_CAMERA_RISE:
            case SRFX_DEMO_FLAGS_SET:
            case SRFX_DEMO_FLAGS_KEEP:
                d.a = rw(r, at + 1);
                break;
            case SRFX_DEMO_TEXT:
                d.a = rw(r, at + 1);
                d.b = rb(r, at + 3);
                break;
            case SRFX_DEMO_CAMERA_AT:
                d.a = rw(r, at + 1);
                d.b = rw(r, at + 3);
                break;
            default:
                break;
            }
            if (n >= SRFX_DEMO_COMMANDS) {
                free(t);
                return fail(c, "demo scripts");
            }
            t->commands[n++] = d;
            /* a hold is a demo's last: it ends there, or fades out */
            if (d.code == SRFX_DEMO_END || d.code == SRFX_DEMO_HOLD)
                break;
            at += length[d.code];
        }
    }
    return emit(c, SRFX_DEMOS_FILE, SRFX_DEMOS_MAGIC, SRFX_DEMOS_VERSION, n, t, sizeof *t);
}

/* ---- the video ------------------------------------------------------------ */

/* each course's colours 16-255 by day and by night, and its 0-15 by day and by night, which run on into its sky's */
static const uint32_t COURSE_COLOURS[SRFX_VIDEO_COURSES][4] = {
    {0x0F8800, 0x0F8800, 0x0FAA00, 0x0FAA00}, {0x0F8800, 0x0F8800, 0x0FABB8, 0x0FB0E0},
    {0x0F9E00, 0x0F9000, 0x0FAB4A, 0x0FAADC}, {0x0F8C00, 0x0F8E00, 0x0FAF96, 0x0FAF96},
    {0x0F8800, 0x0F8800, 0x0FADDE, 0x0FAE4C}, {0x0F8800, 0x0F8800, 0x0FABB8, 0x0FABB8},
    {0x0F9C00, 0x0F9C00, 0x0FAC26, 0x0FAC94}, {0x0F9200, 0x0F8C00, 0x0FB004, 0x0FB072},
    {0x0F8800, 0x0F8800, 0x0FAF28, 0x0FAF28}, {0x0F9600, 0x0F9800, 0x0FB14E, 0x0FB1BC},
    {0x0F8800, 0x0F8800, 0x0FAEBA, 0x0FAEBA}, {0x0F8A00, 0x0F9400, 0x0FAD02, 0x0FAD70},
    {0x0FA000, 0x0FA000, 0x0FB22A, 0x0FB22A}, {0x0FA600, 0x0FA600, 0x0FB374, 0x0FB374},
    {0x0FA400, 0x0FA400, 0x0FB306, 0x0FB306}, {0x0FA200, 0x0FA200, 0x0FB298, 0x0FB298},
    {0x0FA800, 0x0F8800, 0x0FAA00, 0x0FAA00}, {0x0FA800, 0x0F8800, 0x0FAB4A, 0x0FAA00},
    {0x0FA800, 0x0F8800, 0x0FABB8, 0x0FAA00}, {0x0FA800, 0x0F8800, 0x0FAD02, 0x0FAA00},
    {0x0F8800, 0x0F8800, 0x0FAA00, 0x0FAA00}, {0x0F8800, 0x0F8800, 0x0FAA00, 0x0FAA00},
    {0x0F8800, 0x0F8800, 0x0FAA00, 0x0FAA00}, {0x0FA200, 0x0FA200, 0x0FB298, 0x0FB298},
    {0x0FA000, 0x0FA000, 0x0FB22A, 0x0FB22A}, {0x0FA400, 0x0FA400, 0x0FB306, 0x0FB306},
    {0x0FA600, 0x0FA600, 0x0FB374, 0x0FB374}, {0x0F8800, 0x0F8800, 0x0FAA00, 0x0FAA00},
};

/* 256 colours, the first 16 from the low block, and the sky's runs after them there */
static void colours(const SrfxConvert *c, uint16_t *full, uint16_t *sky, unsigned runs, uint32_t high, uint32_t low)
{
    Range h = range(c, high, 512), l = range(c, low, 110);

    for (unsigned i = 0; i < 256; i++)
        full[i] = rw(i < 16 ? l : h, 2 * i);
    words(sky, runs, l, 0x20);
}

/* five bytes a piece */
static void pieces(SpritePiece *to, unsigned n, Range r)
{
    for (unsigned i = 0; i < n; i++)
        to[i] = (SpritePiece){rb(r, 5 * i), rb(r, 5 * i + 1), rb(r, 5 * i + 2), rb(r, 5 * i + 3), rb(r, 5 * i + 4)};
}

/* four bytes a group: its first piece (a byte offset into the pieces), its count word */
static int groups(SrfxSpriteGroup *to, unsigned n, Range r, unsigned most)
{
    for (unsigned i = 0; i < n; i++) {
        unsigned first = rw(r, 4 * i);

        to[i] = (SrfxSpriteGroup){(uint16_t)(first / 5), rw(r, 4 * i + 2)};
        if (first != 0xFFFF && (first % 5 || first / 5 > most))
            return 0;
    }
    return 1;
}

static WindowBandEntry band(uint8_t lines, uint16_t edges)
{
    return (WindowBandEntry){lines, 0, edges_by_word(edges)};
}

static int video(SrfxConvert *c)
{
    static const uint32_t cycles[6] = {0x02645F, 0x02648B, 0x0264B7, 0x0264E3, 0x02650F, 0x02653B};
    static const uint16_t colour_cycles[3] = {0xB71B, 0xB6FB, 0xB70B}, kept[3] = {0xB505, 0xB521, 0xB4E9},
                          status[2] = {0xB5B9, 0xB5B1};
    static const uint16_t layout_lines[6] = {0xE0B4, 0xE0B5, 0xE0C2, 0xE0C3, 0xE0CA, 0xE0CB};
    SrfxVideoTables *t = room(c, sizeof *t);
    Range r, ram = ram_tables(c);
    unsigned i, k, j, used = 0;

    if (!t)
        return 0;
    for (i = 0; i < SRFX_VIDEO_COURSES; i++) {
        colours(c, t->colours[i].day, t->colours[i].day_sky, COUNT(t->colours[i].day_sky), COURSE_COLOURS[i][0],
                COURSE_COLOURS[i][2]);
        colours(c, t->colours[i].night, t->colours[i].night_sky, COUNT(t->colours[i].night_sky), COURSE_COLOURS[i][1],
                COURSE_COLOURS[i][3]);
        t->night_sky[i] = 1;
    }
    WORDS(t->course_models, 0x01F799, 56);
    WORDS(t->blend_bits, 0x01EF1F, 32);
    for (i = 0; i < 6; i++)
        WORDS(t->cycles[i], cycles[i], 44);
    words(t->fade_in_steps, COUNT(t->fade_in_steps), ram, ram_at(0xAC9D));
    for (i = 0; i < 3; i++) {
        words(t->colour_cycles[i], 8, ram, ram_at(colour_cycles[i]));
        words(t->kept_colours[i], 16, ram, ram_at(kept[i]));
    }
    for (i = 0; i < 2; i++)
        words(t->status_colours[i], 4, ram, ram_at(status[i]));
    words(t->gradient_band_starts, 3, ram, ram_at(0xE69C));
    words(t->backdrop_one_scrolls, 4, ram, ram_at(0xE811));
    words(t->backdrop_two_scrolls, 4, ram, ram_at(0xE920));
    WORDS(t->level_column_places, 0x017B6E, 28);
    WORDS(t->level_column_tiles, 0x017B4E, 32);
    WORDS(t->level_words, 0x04FB74, 62);
    /* the turning pictures: three bytes each; an end below $8000 is another picture's number */
    r = range(c, 0x03C648, 27);
    for (i = 0; i < COUNT(t->turn_resolve); i++) {
        unsigned number = i, steps = 0;

        while (rw(r, 3 * number) < 0x8000 && steps++ < COUNT(t->turn_resolve))
            number = rw(r, 3 * number);
        t->turn_resolve[i] = (uint8_t)number;
    }
    BYTES(t->cycle_low_day, 0x026407);
    BYTES(t->cycle_low_late, 0x026433);
    BYTES(t->sky_runs, 0x0FB44E);
    BYTES(t->row_cycle, 0x03CF26);
    BYTES(t->row_cycle_battle, 0x03CF2C);
    BYTES(t->fixed_levels, 0x01FE7B);

    /* sprites */
    if (!groups(t->groups, 32, range(c, 0x026DCB, 128), SRFX_SPRITE_PIECES)
        || !groups(t->flash_groups, 32, range(c, 0x0E65AC, 128), SRFX_FLASH_PIECES)) {
        free(t);
        return fail(c, "sprite groups");
    }
    pieces(t->pieces, SRFX_SPRITE_PIECES, range(c, 0x026E4B, 2585));
    pieces(t->flash_pieces, SRFX_FLASH_PIECES, range(c, 0x0E662C, 1590));
    pieces(t->set_pieces, SRFX_SET_PIECES, range(c, 0x0E711E, 180));
    r = range(c, 0x0261B6, 72);     /* three bytes each: x, y, tile */
    for (i = 0; i < SRFX_OVERLAY_PIECES; i++)
        t->overlay_pieces[i] = (SpritePiece){rb(r, 3 * i), rb(r, 3 * i + 1), rb(r, 3 * i + 2), 0, 0};
    r = range(c, 0x0E709E, 128);
    for (i = 0; i < COUNT(t->piece_sets); i++)
        t->piece_sets[i] = (uint16_t)(rw(r, 4 * i) / 5);
    WORDS(t->car_picture_words, 0x026066, 6);
    words(t->strip4_tiles, COUNT(t->strip4_tiles), object_block(c), block_at(0x09CD));
    words(t->strip6_tiles, COUNT(t->strip6_tiles), object_block(c), block_at(0x0A66));
    BYTES(t->piece_sets_by_selector, 0x03B981);
    /* the courses' names: a word each naming its text, a length byte and the glyphs */
    r = range(c, 0x038000, 392);
    for (i = 0; i < SRFX_VIDEO_COURSES; i++) {
        unsigned at = (uint16_t)(rw(r, 2 * i) - 0x8000);

        bytes(t->course_names[i], SRFX_NAME_BYTES, r, at);
        for (j = rb(r, at) + 1; j < SRFX_NAME_BYTES; j++)
            t->course_names[i][j] = 0;
    }
    BYTES(t->records_palette_stunt, 0x02630F);
    BYTES(t->records_palette_speed, 0x02626A);
    BYTES(t->records_palette_battle, 0x02630B);
    BYTES(t->records_palette_car, 0x026313);

    /* windows: the layouts' counts and edges by the layout's place, their ends */
    for (i = 0; i < 8; i++) {
        t->layout_edges[i] = edges_by_word(rw(ram, ram_at(0xE0D2) + 2 * i));
        t->paused_layout_edges[i] = edges_by_word(rw(ram, ram_at(0xE0E0) + 2 * i));
        for (k = 0; k < 6; k++)
            t->layout_lines[k][i] = rb(ram, ram_at(layout_lines[k]) + 2 * i);
    }
    words(t->layout_limits, 2, ram, ram_at(0xDBC5));
    /* the band lists: entries (a count, then its edges' word) to a count of 0 */
    for (i = 0; i < SRFX_BAND_LISTS; i++) {
        uint16_t p = rw(ram, ram_at(0xD8DE) + 2 * i);

        for (k = 0; rb(ram, ram_at(p)); k++, p = (uint16_t)(p + 3)) {
            if (k >= SRFX_BAND_LIST_ENTRIES) {
                free(t);
                return fail(c, "window band lists");
            }
            t->band_lists[i][k] = band(rb(ram, ram_at(p)), rw(ram, ram_at((uint16_t)(p + 1))));
        }
        t->band_list_count[i] = (uint8_t)k;
    }
    for (j = 0; j < 2; j++)
        for (i = 0; i < SRFX_PRESETS; i++) {
            uint16_t p = rw(ram, ram_at(j ? 0xDA1D : 0xD9C5) + 2 * i);

            for (k = 0; k < 3; k++, p = (uint16_t)(p + 3))
                t->presets[j][i][k] = band(rb(ram, ram_at(p)), rw(ram, ram_at((uint16_t)(p + 1))));
        }
    r = range(c, 0x04F163, 16);
    for (i = 0; i < 4; i++)
        t->start_bands[i] = band(rb(r, 4 * i), rw(r, 4 * i + 1));
    bytes(t->oscillator_rates, COUNT(t->oscillator_rates), ram, ram_at(0xD30D));
    for (i = 0; i < COUNT(t->top_band_limits); i++)
        t->top_band_limits[i] = (BandLimits){rb(ram, ram_at(0xD5AA) + 2 * i), rb(ram, ram_at(0xD5AA) + 2 * i + 1)};
    for (i = 0; i < COUNT(t->low_band_limits); i++)
        t->low_band_limits[i] = (BandLimits){rb(ram, ram_at(0xD56E) + 2 * i), rb(ram, ram_at(0xD56E) + 2 * i + 1)};
    bytes(t->level_thresholds, COUNT(t->level_thresholds), ram, ram_at(0xD5B3));
    bytes(&t->preset_edges[0][0], 20, range(c, 0x04F999, 20), 0);
    BYTES(t->record_pairs_two, 0x04F634);
    BYTES(t->record_pairs_one, 0x04F170);
    BYTES(t->record_blocks, 0x04F88B);
    BYTES(t->record_last, 0x04F849);
    /* the edge lists: a word a list (its place), then pairs to an $FF; their first rows as row * 4 */
    r = range(c, 0x04F98B, 489);
    for (i = 0; i < SRFX_EDGE_LISTS; i++) {
        unsigned at = (uint16_t)(rw(r, 2 * i) - 0xF98B), n = 0;

        t->edge_list_rows[i] = (uint16_t)(rw(range(c, 0x04F155, 14), 2 * i) / 4);
        t->edge_list_first[i] = (uint16_t)used;
        do {
            if (used >= SRFX_EDGE_PAIRS) {
                free(t);
                return fail(c, "window edge lists");
            }
            t->edge_pairs[used][0] = rb(r, at);
            t->edge_pairs[used][1] = rb(r, at + 1);
            used++;
            n++;
            at += 2;
        } while (at < r.size && rb(r, at) != 0xFF);
        t->edge_list_count[i] = (uint16_t)n;
    }
    /* the time gates' bonuses: a word a class (its list's place), then the lists */
    r = range(c, 0x04F115, 18);
    for (i = 0; i < SRFX_BONUS_CLASSES; i++)
        t->bonus_first[i] = (uint8_t)(uint16_t)(rw(r, 2 * i) - 0xF115);
    bytes(t->time_gate_bonuses, COUNT(t->time_gate_bonuses), r, 0);
    BYTES(t->top_band_starts, 0x04F14D);
    return emit(c, SRFX_VIDEO_FILE, SRFX_VIDEO_MAGIC, SRFX_VIDEO_VERSION, 1, t, sizeof *t);
}

/* ---- the menus ------------------------------------------------------------ */

/* the handlers as the template and the spawn data name them: by the original's routines */
static const struct { uint16_t word; MenuHandler handler; } HANDLERS[] = {
    {0xC47B, HANDLER_ROW_SET},
    {0xCE89, HANDLER_DONE},
    {0xDF7B, HANDLER_NO_STEP},
    {0xE0DF, HANDLER_NO_STEP_B},
    {0xCD6C, HANDLER_ANIMATE_THEN_EXIT},
    {0xCD7C, HANDLER_DROP_START},
    {0xCE19, HANDLER_DROP_BOUNCE},
    {0xCE8A, HANDLER_RISE_AWAY},
    {0xCF9C, HANDLER_COUNTDOWN},
    {0xCFAB, HANDLER_CROSS_FADE_IN},
    {0xCF27, HANDLER_DROP_AWAY},
    {0xD068, HANDLER_AWAY_CHECK},
    {0xD14A, HANDLER_CROSS_FADE_OUT},
    {0xD1F7, HANDLER_LOAD_FIRST},
    {0xD476, HANDLER_LOAD_LAST},
    {0xD4A5, HANDLER_SET_EXIT},
    {0xD4AE, HANDLER_SELECT_START},
    {0xD5EC, HANDLER_WAIT_THEN_ANIMATE},
    {0xD5F6, HANDLER_ANIMATE_ONLY},
    {0xD5FA, HANDLER_WAIT_THEN_SEQUENCE},
    {0xD606, HANDLER_BUTTON_SEQUENCE},
    {0xD71B, HANDLER_ERASE_CONFIRM},
    {0xD7C2, HANDLER_ERASE_CONFIRM2},
    {0xD872, HANDLER_ERASE_DONE},
    {0xD8A8, HANDLER_IDLE},
    {0xB814, HANDLER_SELECT_ARRIVE},
    {0xB952, HANDLER_MODE_SELECT},
    {0xBA4E, HANDLER_SETTINGS_FRAME},
    {0xBC9A, HANDLER_PREVIEW_IDLE},
    {0xBCD2, HANDLER_WAIT_PICTURE},
    {0xBCF1, HANDLER_PREVIEW_START},
    {0xBD55, HANDLER_PREVIEW_COUNTDOWN},
    {0xBE29, HANDLER_PREVIEW_BACK_OUT},
    {0xBE65, HANDLER_PREVIEW_BACK_WAIT},
    {0xBE84, HANDLER_PREVIEW_BACK_END},
    {0xBEEF, HANDLER_SETTINGS_SELECT},
    {0xBFB8, HANDLER_SETTINGS_SELECT2},
    {0xC225, HANDLER_INITIALS_FRAME},
    {0xC46D, HANDLER_ROW_START},
    {0xC5EF, HANDLER_SLIDE_TO_PREVIEW},
    {0xC872, HANDLER_SLIDE_IN},
    {0xC896, HANDLER_FADE_IN},
    {0xC8BF, HANDLER_SLIDE_IN_DONE},
    {0xC95F, HANDLER_FADE_UP},
    {0xC985, HANDLER_FOLLOW_SLIDE_FAR},
    {0xC993, HANDLER_FOLLOW_SLIDE_NEAR},
    {0xC9C4, HANDLER_FADE_OUT},
    {0xCAE6, HANDLER_CHOICE_00_START},
    {0xCAEE, HANDLER_CHOICE_00},
    {0xCAF8, HANDLER_CHOICE_12_COPY},
    {0xCB01, HANDLER_CHOICE_12_START},
    {0xCB06, HANDLER_CHOICE_12},
    {0xCB13, HANDLER_CHOICE_24_START},
    {0xCB1B, HANDLER_CHOICE_24},
    {0xCB28, HANDLER_CHOICE_48_START},
    {0xCB3D, HANDLER_CHOICE_38_START},
    {0xCB42, HANDLER_CHOICE_38},
    {0xCB74, HANDLER_CHOICE_48},
    {0xD8A9, HANDLER_RESULTS_WAIT_THEN_RISE},
    {0xD8B5, HANDLER_RESULTS_RISE},
    {0xD8FA, HANDLER_RESULTS_OPEN_TOP},
    {0xD91B, HANDLER_RESULTS_OPEN_BOTTOM},
    {0xD985, HANDLER_RESULTS_PLACE_WAIT},
    {0xD9AF, HANDLER_RESULTS_PLACE_CAR},
    {0xDA1F, HANDLER_RESULTS_LEADER_RESUME},
    {0xDA33, HANDLER_RESULTS_LEADER_BLINK},
    {0xDA8A, HANDLER_RESULTS_WAIT_BUTTON},
    {0xDAD1, HANDLER_RESULTS_LOWER},
    {0xDC6D, HANDLER_RESULTS_RISE_AGAIN},
    {0xDC9F, HANDLER_RESULTS_WAIT_END},
    {0xDCBF, HANDLER_RESULTS_TIME_DIGITS},
    {0xDD01, HANDLER_RESULTS_OVER_OR_HIDE},
    {0xDD1E, HANDLER_RESULTS_INITIALS},
    {0xDE0B, HANDLER_RESULTS_LAP_TIMES},
    {0xDFDB, HANDLER_RESULTS_PLACE_0},
    {0xE018, HANDLER_RESULTS_PLACE_0_ANIM},
    {0xE01C, HANDLER_RESULTS_PLACE_1},
    {0xE059, HANDLER_RESULTS_PLACE_1_ANIM},
    {0xE05D, HANDLER_RESULTS_PLACE_2},
    {0xE09A, HANDLER_RESULTS_PLACE_2_ANIM},
    {0xE09E, HANDLER_RESULTS_PLACE_3},
    {0xE0DB, HANDLER_RESULTS_PLACE_3_ANIM},
    {0xDF7C, HANDLER_SELECTION_FRAMES_CYCLE},
};

static uint16_t handler_of(uint16_t word)
{
    for (unsigned i = 0; i < COUNT(HANDLERS); i++)
        if (HANDLERS[i].word == word)
            return (uint16_t)HANDLERS[i].handler;
    return HANDLER_UNKNOWN;
}

static int menu(SrfxConvert *c)
{
    enum { RECORD_WORDS = 22, RECORD_HANDLER = 4 };     /* an object's words; its handler's */
    static const uint32_t palettes[3] = {0x0E189C, 0x0E63AC, 0x026BCB};
    SrfxMenuTables *t = room(c, sizeof *t);
    Range r;
    unsigned i;

    if (!t)
        return 0;
    WORDS(t->car_settings, 0x05B00C, 8);
    WORDS(t->saved_choices, 0x05B9BA, 8);
    WORDS(t->setting_objects, 0x05C15E, 6);
    WORDS(t->setting_animations, 0x05C1B0, 24);
    WORDS(t->initial_tiles, 0x05C528, 78);
    WORDS(t->choice_repeat, 0x05C758, 8);
    WORDS(t->choice_left, 0x05C81F, 8);
    WORDS(t->choice_right, 0x05C827, 8);
    WORDS(t->pair_animations, 0x05C862, 16);
    WORDS(t->button_sequence, 0x05D66D, 16);
    WORDS(t->place_car_animations, 0x05DA0F, 8);
    WORDS(t->leader_car_animations, 0x05DA17, 8);
    WORDS(t->leader_palettes, 0x05DA86, 4);
    WORDS(t->letter_tiles, 0x05DDD3, 56);
    WORDS(t->course_picture_places, 0x058396, 56);
    WORDS(t->record_tags, 0x03B4EB, 24);
    WORDS(t->panel_rows_stunt, 0x03D8D4, 8);
    WORDS(t->panel_rows, 0x03D8E3, 8);
    for (i = 0; i < 3; i++)
        WORDS(t->palettes[i], palettes[i], 512);
    r = range(c, 0x01B6F1, 8);
    for (i = 0; i < COUNT(t->control_by_choice); i++)
        t->control_by_choice[i] = car_of(rw(r, 2 * i));
    r = range(c, 0x01B704, 6);
    for (i = 0; i < COUNT(t->control_by_setting); i++)
        t->control_by_setting[i] = car_of(rw(r, 2 * i));
    WORDS(t->choice_saved, 0x01B540, 8);
    WORDS(t->pair_models, 0x01B464, 8);
    WORDS(t->pair_rows, 0x01B46C, 32);
    WORDS(t->champion_frame_steps, 0x05DFCB, 8);
    WORDS(t->champion_frame_choices, 0x05DFD3, 8);
    WORDS(t->champion_class_cells, 0x05ED9F, 48);
    WORDS(t->champion_entry_places, 0x05EDCF, 16);
    WORDS(t->champion_choice_attributes, 0x05EDDF, 8);
    WORDS(t->actor_template, 0x05EA0F, 88);
    for (i = RECORD_HANDLER; i < COUNT(t->actor_template); i += RECORD_WORDS)
        t->actor_template[i] = handler_of(t->actor_template[i]);
    WORDS(t->spawn_lists, 0x05E4E7, 96);
    WORDS(t->spawn_entries, 0x05E547, 1224);
    /* each entry: fields and their values, to a field with bit 15 */
    for (i = 0; i + 1 < COUNT(t->spawn_entries);) {
        if (t->spawn_entries[i] & 0x8000) {
            i++;
            continue;
        }
        if (t->spawn_entries[i] == RECORD_HANDLER * 2)
            t->spawn_entries[i + 1] = handler_of(t->spawn_entries[i + 1]);
        i += 2;
    }
    WORDS(t->animations, 0x05AB60, 628);
    /* a sprite's tile in the sprite set for its art: video words, $4000 the set's tile 0 */
    r = range(c, 0x05CCBC, 88);
    for (i = 0; i < COUNT(t->frame_art_tiles); i++)
        t->frame_art_tiles[i] = (uint16_t)((rw(r, 2 * i) - 0x4000) / 16);
    WORDS(t->frame_art_bases, 0x05CD14, 88);
    WORDS(t->frame_offsets, 0x05CC7C, 64);
    WORDS(t->cross_fade_levels, 0x05CFE5, 64);
    BYTES(t->selection_rows, 0x01B7B1);
    BYTES(t->selection_models, 0x01B7B5);
    BYTES(t->car_setting_rows, 0x05B014);
    BYTES(t->gauge_needles, 0x05B158);
    BYTES(t->panel_columns_stunt, 0x03D8DC);
    BYTES(t->panel_columns, 0x03D8EB);
    BYTES(t->cursor_columns, 0x016B49);
    BYTES(t->object_block, 0x058000);
    return emit(c, SRFX_MENU_FILE, SRFX_MENU_MAGIC, SRFX_MENU_VERSION, 1, t, sizeof *t);
}

/* ---- the objects ---------------------------------------------------------- */

/* the car scripts' data (bank $09 from $8134) and the object lists in it (from $8090) */
enum { CAR_ORIGIN = 0x8134, LISTS_ORIGIN = 0x8090, CAR_CAMERA = 0x17, CAR_PARTS = 0x25, CAR_PART_BYTES = 14 };

static uint16_t sx(uint8_t v) { return (uint16_t)(int16_t)(int8_t)v; }

static int cameras(SrfxConvert *c, SrfxObjectTables *t)
{
    Range cars = range(c, 0x048134, 2568), lists = range(c, 0x048090, 2732);
    uint16_t at[SRFX_CAMERA_LISTS] = {0};     /* each list's place; the first is the one a loose car's takes */
    unsigned n = 1, car, view, i, k;

    for (car = CAR_NONE + 1; car < CAR_SCRIPTS; car++) {
        unsigned s = CAR_WORDS[car] - CAR_ORIGIN, entries;
        SrfxAttachments *a = &t->attachments[car];

        for (view = 0; view < SRFX_CAR_CAMERAS; view++) {
            uint16_t place = rw(cars, s + CAR_CAMERA + 2 * view);

            for (i = 0; i < n && at[i] != place; i++)
                ;
            if (i == n) {
                if (n == SRFX_CAMERA_LISTS)
                    return fail(c, "camera lists");
                at[n++] = place;
            }
            t->car_cameras[car][view] = (uint16_t)i;
        }
        /* the attachment list after the parts: a count and five bytes each, an entry's word and three signed bytes */
        entries = s + CAR_PARTS + 3 + CAR_PART_BYTES * rb(cars, s + CAR_PARTS);
        a->count = rb(cars, entries);
        if (a->count > SRFX_ATTACHMENTS)
            return fail(c, "car attachments");
        for (k = 0; k < a->count; k++) {
            unsigned p = entries + 1 + 5 * k;

            a->at[k] = (SrfxAttachment){rw(cars, p), sx(rb(cars, p + 2)), sx(rb(cars, p + 3)), sx(rb(cars, p + 4))};
        }
    }
    memcpy(t->car_cameras[CAR_NONE], t->car_cameras[CAR_F_TYPE], sizeof t->car_cameras[0]);
    t->attachments[CAR_NONE] = t->attachments[CAR_F_TYPE];
    for (i = 0; i < n; i++) {
        SrfxCameraList *l = &t->cameras[i];

        l->count = rb(lists, at[i]);
        l->back = rb(lists, at[i] + 1u);
        for (k = 0; k < SRFX_CAMERA_POINTS; k++) {
            unsigned p = at[i] + 2u + 8 * k;

            l->point[k] = (SrfxCameraPoint){rw(lists, p), rw(lists, p + 2), rw(lists, p + 4), rw(lists, p + 6)};
        }
    }
    return 1;
}

static int paths(SrfxConvert *c, SrfxObjectTables *t)
{
    static const uint16_t starts[SRFX_PATHS] = {
        [PATH_DEMO_SHOT] = 0x0000, [PATH_GO_1] = 0x004A, [PATH_GO_2] = 0x00C0, [PATH_GO_3] = 0x00E2,
        [PATH_GO_4] = 0x00FA, [PATH_GO_5] = 0x0112, [PATH_GO_6] = 0x012A, [PATH_GO_7] = 0x0150,
        [PATH_LOW_1] = 0x01A2, [PATH_LOW_2] = 0x01FE, [PATH_DIRECTOR] = 0x0238, [PATH_SHOT_B] = 0x0274,
        [PATH_SHOT_A] = 0x02A6, [PATH_ORBIT] = 0x0302,
    };
    Range r = range(c, 0x0405B9, 782);
    unsigned i, n = 0;

    for (i = 0; i < SRFX_PATHS; i++) {
        unsigned at = starts[i];

        t->path_start[i] = (uint16_t)n;
        for (;;) {
            SrfxPathCommand p = {0};
            uint16_t kind = rw(r, at);

            if (n >= SRFX_PATH_COMMANDS)
                return fail(c, "camera paths");
            if (kind == SRFX_PATH_PLACE) {
                p.kind = SRFX_PATH_PLACE;
                words(p.v, 3, r, at + 2);
                at += 8;
            } else if (kind == SRFX_PATH_MODE) {
                p.kind = SRFX_PATH_MODE;
                p.value = rw(r, at + 2);
                at += 4;
            } else if (kind == SRFX_PATH_MOVE) {
                p.kind = SRFX_PATH_MOVE;
                p.value = rb(r, at + 2);
                p.shift = rb(r, at + 3);
                words(p.v, 3, r, at + 4);
                at += 10;
            }
            t->paths[n++] = p;
            if (p.kind == SRFX_PATH_END)
                break;
        }
    }
    return 1;
}

static int triggers(SrfxConvert *c, SrfxObjectTables *t)
{
    Range ram = ram_tables(c);
    uint16_t at[SRFX_TRIGGER_AREAS], name[SRFX_TRIGGER_HEIGHTS + 2], id[SRFX_TRIGGER_HEIGHTS + 2];
    unsigned i, k, n = 0, used = 0;

    for (i = 0; i < SRFX_TRIGGER_HEIGHTS; i++)
        name[i] = rw(ram, ram_at(0xC61D) + 2 * i);
    name[SRFX_TRIGGER_HEIGHTS] = 0xC661;        /* the split screen's (or with course flag bit 7) */
    name[SRFX_TRIGGER_HEIGHTS + 1] = 0xC696;    /* the other */
    for (i = 0; i < COUNT(name); i++) {
        for (k = 0; k < n && at[k] != name[i]; k++)
            ;
        if (k == n) {
            SrfxTriggerArea *a = &t->trigger_areas[n];
            unsigned p = ram_at(name[i]), cells;

            *a = (SrfxTriggerArea){rb(ram, p), rb(ram, p + 1), rb(ram, p + 2), rb(ram, p + 3), (uint16_t)used};
            cells = (unsigned)a->cols * a->rows;
            if (n + 1 >= SRFX_TRIGGER_AREAS || used + cells > SRFX_TRIGGER_CELLS)
                return fail(c, "trigger areas");
            /* cells that would run past the tables are none */
            if (p + 4 + cells <= ram.size)
                bytes(t->trigger_cells + used, cells, ram, p + 4);
            used += cells;
            at[n++] = name[i];
        }
        id[i] = (uint16_t)k;
    }
    memcpy(t->trigger_by_height, id, sizeof t->trigger_by_height);
    t->trigger_split = id[SRFX_TRIGGER_HEIGHTS];
    t->trigger_single = id[SRFX_TRIGGER_HEIGHTS + 1];
    return 1;
}

static int objects(SrfxConvert *c)
{
    static const uint32_t blinks[4] = {0x04657F, 0x0465AD, 0x0465DB, 0x046609};
    SrfxObjectTables *t = room(c, sizeof *t);
    Range r;
    unsigned i;

    if (!t)
        return 0;
    r = range(c, 0x048000, 2876);
    for (i = 0; i < SRFX_OBJECT_ENTRIES; i++) {
        unsigned at = SRFX_ENTRY_ID * i;

        t->entries[i] = (SrfxObjectEntry){rw(r, at), rw(r, at + 2), rw(r, at + 6), rb(r, at + 4), rb(r, at + 8)};
    }
    if (!cameras(c, t) || !paths(c, t) || !triggers(c, t)) {
        free(t);
        return 0;
    }
    for (i = 0; i < 4; i++)
        WORDS(t->eye_blinks[i], blinks[i], 10);
    BYTES(t->facing_frames_32, 0x0468AF);
    BYTES(t->facing_frames_64, 0x044056);
    BYTES(t->jump_rise, 0x04332B);
    return emit(c, SRFX_OBJECTS_FILE, SRFX_OBJECTS_MAGIC, SRFX_OBJECTS_VERSION, 1, t, sizeof *t);
}

int srfx_convert_tables(SrfxConvert *c)
{
    return race(c) && demos(c) && video(c) && menu(c) && objects(c);
}
