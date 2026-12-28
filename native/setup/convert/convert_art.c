/*
 * convert_art.c: the game's art, unpacked and decoded from the player's ROM
 * into the files the game loads as they are (data/formats/art.h): the atlas
 * of colour numbers, the pictures composed from it, and the layouts.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "convert.h"
#include "data/formats/art.h"

/* ---- where the art is in the ROM: [start, end) ---- */

typedef struct { uint32_t start, end; } Range;

static const Range
    LOGO_SPRITES = {0x0E5C8C, 0x0E63AC}, TITLE_TEXT_TILES = {0x0E3E58, 0x0E3E98}, LOADER_TILES = {0x05D56C, 0x05D5EC},
    TITLE_SPRITES = {0x0E49DC, 0x0E5C38}, TITLE_BG2_PAGE2 = {0x0E4818, 0x0E49DC}, TITLE_BG1_TILES = {0x0E1A9C, 0x0E3ABC},
    TITLE_BG1_MAP = {0x0E3ABC, 0x0E3E58}, TITLE_BG2_TILES = {0x0E3ECC, 0x0E4664}, TITLE_BG2_PAGE1 = {0x0E4664, 0x0E4818},
    TITLE_CHECKS_MAP = {0x0E3E98, 0x0E3ECC}, GRANITE_MAP = {0x0E5C38, 0x0E5C8C}, MENU_BG2_TILES = {0x0BC4BC, 0x0BCC78},
    MENU_BG2_MAP = {0x0BCC78, 0x0BCE78}, MENU_SPRITES = {0x0BCE78, 0x0BDD8C}, GRANITE_FRAMES = {0x0E8078, 0x0E9068},
    SPRITE_FRAMES = {0x0BDD8C, 0x0BF8E8}, CHAMPION_FRAMES = {0x02687B, 0x026BCB}, CHAMPION_SPRITES = {0x0C39B8, 0x0C4770},
    CHAMPION_8BPP = {0x0C0000, 0x0C198C}, CHAMPION_BG2_TILES = {0x0E0000, 0x0E189C}, CHAMPION_MAP = {0x026567, 0x02687B},
    COURSE_ART = {0x0E0000, 0x0E189C}, RACE_SHARED_ART = {0x0C39B8, 0x0C4770}, SPLIT_ART = {0x0E71D2, 0x0E72F2},
    SPRITE_ART = {0x0C7C20, 0x0C7FB8}, VIDEO_SHARED_ART = {0x0C6E3C, 0x0C6F88}, HUD_FRAME_SPEED = {0x0C7314, 0x0C7644},
    HUD_FRAME_STUNT = {0x0C7644, 0x0C7938}, SPLIT_PANEL_MAP = {0x0E73F2, 0x0E747E}, HUD_CARS = {0x0E9068, 0x0E9228},
    HUD_PIECES = {0x0C7938, 0x0C7A38}, AFTER_SPEED = {0x0C7A38, 0x0C7AE8}, AFTER_STUNT = {0x0C7AE8, 0x0C7B90},
    AFTER_ALL = {0x0C7B90, 0x0C7C20}, SPLIT_FRAME_ART = {0x0BF8E8, 0x0BFB84}, SPLIT_FRAME_MAP = {0x0BFB84, 0x0BFFAC},
    SPLIT_SPRITE_ART = {0x0C39B8, 0x0C4770}, COURSE_PICTURES = {0x0EC7DC, 0x0ED970}, HUD_PICTURE = {0x0E8000, 0x0E8078},
    RESULTS_CARS = {0x0C4770, 0x0C5920}, RESULTS_OVERLAY = {0x0C39B8, 0x0C4770};

/* the results' panels: maps */
static const struct { const char *name; Range r; } PANELS[] = {
    {"results/panel_race", {0x0FF959, 0x0FFA39}}, {"results/panel_stunt", {0x0FFA39, 0x0FFAB5}},
    {"results/panel_timed", {0x0E72F2, 0x0E738E}}, {"results/records_stunt", {0x0FFAB5, 0x0FFB21}},
    {"results/records_timed", {0x0E738E, 0x0E73F2}}, {"results/panel_menu", {0x0FFB21, 0x0FFB99}},
};

/* the race load's views and mode art, by mode */
static const struct { const char *views, *art; Range views_at, art_at; } MODES[] = {
    {"race/views_speed", "race/mode_art_speed", {0x0C5920, 0x0C5E88}, {0x0C0000, 0x0C198C}},
    {"race/views_test_run", NULL, {0x0C67CC, 0x0C6E3C}, {0x0C0000, 0x0C198C}},
    {"race/views_battle", "race/mode_art_battle", {0x0C6408, 0x0C67CC}, {0x0C2AD0, 0x0C39B8}},
    {"race/views_stunt", "race/mode_art_stunt", {0x0C5E88, 0x0C6408}, {0x0C198C, 0x0C2AD0}},
};

static const Range TURN_PICTURES[8] = {
    {0x0E9228, 0x0E9394}, {0x0E9394, 0x0E9500}, {0x0E9500, 0x0E9664}, {0x0E9664, 0x0E97D4},
    {0x0E97D4, 0x0E993C}, {0x0E993C, 0x0E9AA4}, {0x0E9AA4, 0x0E9C04}, {0x0E9C04, 0x0E9D60},
};

/* each course's backdrop art (a second part on some) and backdrop map (a second on some); {0} none */
enum { COURSES = 28, COURSE_FILES = 4 };
static const Range COURSE_FILE[COURSES][COURSE_FILES] = {
    {{0xB8000, 0xB8C0C}, {0}, {0xB8C0C, 0xB8ED0}, {0}},
    {{0xBA1E4, 0xBAE94}, {0xFE3D5, 0xFE86D}, {0xFEA21, 0xFED9D}, {0xFE86D, 0xFEA21}},
    {{0xB8ED0, 0xB99A8}, {0}, {0xB99A8, 0xB9DE4}, {0xB9DE4, 0xBA1E4}},
    {{0xEB6D4, 0xEC3F4}, {0}, {0xEC3F4, 0xEC7DC}, {0}},
    {{0xBB2A8, 0xBC178}, {0}, {0xBC178, 0xBC4BC}, {0}},
    {{0xBA1E4, 0xBAE94}, {0}, {0xBAE94, 0xBB2A8}, {0}},
    {{0xB8000, 0xB8C0C}, {0}, {0xB8C0C, 0xB8ED0}, {0}},
    {{0xEB6D4, 0xEC3F4}, {0}, {0xE6C62, 0xE709E}, {0}},
    {{0xFD65D, 0xFE1ED}, {0}, {0xFE1ED, 0xFE3D5}, {0}},
    {{0xB8ED0, 0xB99A8}, {0xEB2B0, 0xEB6D4}, {0xEAECC, 0xEB2B0}, {0xFFB99, 0xFFFA1}},
    {{0xFC885, 0xFD2E5}, {0}, {0xFD2E5, 0xFD65D}, {0}},
    {{0xE9D60, 0xEAB84}, {0}, {0xEAB84, 0xEAECC}, {0}},
    {{0xFED9D, 0xFF6ED}, {0}, {0xFF6ED, 0xFF959}, {0}},
    {{0xFED9D, 0xFF6ED}, {0}, {0xFF6ED, 0xFF959}, {0}},
    {{0xFED9D, 0xFF6ED}, {0}, {0xFF6ED, 0xFF959}, {0}},
    {{0xFED9D, 0xFF6ED}, {0}, {0xFF6ED, 0xFF959}, {0}},
    {{0xB8000, 0xB8C0C}, {0}, {0xB8C0C, 0xB8ED0}, {0}},
    {{0xB8ED0, 0xB99A8}, {0}, {0xB99A8, 0xB9DE4}, {0}},
    {{0xBA1E4, 0xBAE94}, {0}, {0xBAE94, 0xBB2A8}, {0}},
    {{0xE9D60, 0xEAB84}, {0}, {0xEAB84, 0xEAECC}, {0}},
    {{0xB8000, 0xB8C0C}, {0}, {0xB8C0C, 0xB8ED0}, {0}},
    {{0xB8000, 0xB8C0C}, {0}, {0xB8C0C, 0xB8ED0}, {0}},
    {{0xB8000, 0xB8C0C}, {0}, {0xB8C0C, 0xB8ED0}, {0}},
    {{0xFED9D, 0xFF6ED}, {0}, {0xFF6ED, 0xFF959}, {0}},
    {{0xFED9D, 0xFF6ED}, {0}, {0xFF6ED, 0xFF959}, {0}},
    {{0xFED9D, 0xFF6ED}, {0}, {0xFF6ED, 0xFF959}, {0}},
    {{0xFED9D, 0xFF6ED}, {0}, {0xFF6ED, 0xFF959}, {0}},
    {{0xB8000, 0xB8C0C}, {0}, {0xB8C0C, 0xB8ED0}, {0}},
};

/* the transfer records (seven bytes each, the length at +5): how much of the unpack area the race takes */
enum { TRANSFERS = 0x01F80D, TRANSFER_SHARED = 3, TRANSFER_MODE_ART = 7, TRANSFER_VIEWS = 13 };

enum { UNPACK_ROOM = 0xC000, PAGE_CELLS = 0x400, PAGE_BYTES = 0x800 };

/* ---- the packs: read backward from their end, written from their end down ---- */

typedef struct {
    const uint8_t *data;
    uint32_t at, buf;
} Bits;

static uint8_t back_byte(Bits *s) { return s->at ? s->data[--s->at] : 0; }

static uint16_t back_word(Bits *s)
{
    uint8_t lo = back_byte(s), hi = back_byte(s);

    return (uint16_t)(lo | hi << 8);
}

static unsigned take_bit(Bits *s)
{
    unsigned b = s->buf & 1;

    s->buf >>= 1;
    if (!s->buf) {              /* that was the marker: refill */
        uint32_t w3 = back_word(s), w2 = back_word(s);
        uint32_t next = w2 << 16 | w3;

        b = next & 1;
        s->buf = 0x80000000u | next >> 1;
    }
    return b;
}

static uint32_t take(Bits *s, unsigned n)
{
    uint32_t v = 0;

    while (n--)
        v = v << 1 | take_bit(s);
    return v;
}

/* The pack at `r` unpacked into `out` (UNPACK_ROOM bytes; what lies past its
   size is left as it was); its size, 0 with err if the pack is not sound. */
static uint32_t unpack(SrfxConvert *c, Range r, uint8_t *out)
{
    Bits s;
    uint32_t size, left, w3, w2;

    if (r.end > c->rom_size || r.start >= r.end)
        goto bad;
    s.data = c->rom + r.start;
    s.at = r.end - r.start;
    size = back_word(&s);
    left = size;
    (void)back_word(&s);
    w3 = back_word(&s);
    w2 = back_word(&s);
    s.buf = w2 << 16 | w3;
    if (!size || size > UNPACK_ROOM)
        goto bad;
    for (;;) {
        uint32_t n = take(&s, 3), i, how, length, width, offset;

        if (n == 7) {
            if (take_bit(&s)) {
                n = take(&s, 10);
                if (!n)
                    n = take(&s, 18);
            } else {
                n = take(&s, 4) + 7;
            }
        }
        if (n > left)
            goto bad;
        for (i = 0; i < n; i++)
            out[--left] = (uint8_t)take(&s, 8);
        if (!left)
            return size;
        how = take(&s, 2);
        if (how == 0) {
            length = 2;
            width = 8;
        } else if (how == 1) {
            length = 3;
            width = take_bit(&s) ? 8 : 14;
        } else {
            if (how == 2) {
                length = 4;
            } else {
                uint32_t more = take(&s, 2);

                length = more == 3 ? take(&s, 8) : more == 2 ? take(&s, 2) + 7 : more + 5;
            }
            width = !take_bit(&s) ? 16 : take_bit(&s) ? 8 : 12;
        }
        offset = take(&s, width);
        if (length > left || (uint64_t)left - 1 + offset >= UNPACK_ROOM)
            goto bad;
        for (i = 0; i < length; i++) {
            left--;
            out[left] = out[left + offset];
        }
    }
bad:
    snprintf(c->err, c->errlen, "art: the packed data at %06X is not sound", (unsigned)r.start);
    return 0;
}

/* ---- a file being built: its entries and their data ---- */

typedef struct {
    SrfxArtEntry *entries;
    uint32_t count, entries_room;
    uint8_t *data;
    uint32_t bytes, data_room;
    int failed;                 /* no memory */
} Pack;

static SrfxArtEntry *entry_new(Pack *p, const char *name)
{
    SrfxArtEntry *e;

    if (p->count == p->entries_room) {
        uint32_t room = p->entries_room ? p->entries_room * 2 : 64;
        SrfxArtEntry *more = realloc(p->entries, (size_t)room * sizeof *more);

        if (!more) {
            p->failed = 1;
            return NULL;
        }
        p->entries = more;
        p->entries_room = room;
    }
    e = &p->entries[p->count++];
    memset(e, 0, sizeof *e);
    snprintf(e->name, sizeof e->name, "%s", name);
    return e;
}

static void add(Pack *p, const char *name, const void *bytes, uint32_t size, int w, int h)
{
    uint32_t room = (size + 3u) & ~3u;
    SrfxArtEntry *e;

    if (p->failed)
        return;
    if (p->bytes + room > p->data_room) {
        uint32_t want = p->data_room ? p->data_room : 1u << 16;
        uint8_t *more;

        while (p->bytes + room > want)
            want *= 2;
        more = realloc(p->data, want);
        if (!more) {
            p->failed = 1;
            return;
        }
        p->data = more;
        p->data_room = want;
    }
    e = entry_new(p, name);
    if (!e)
        return;
    e->offset = p->bytes;
    e->size = size;
    e->w = (uint16_t)w;
    e->h = (uint16_t)h;
    memcpy(p->data + p->bytes, bytes, size);
    memset(p->data + p->bytes + size, 0, room - size);
    p->bytes += room;
}

/* another name for an entry already there */
static void alias(Pack *p, const char *name, uint32_t of)
{
    SrfxArtEntry *e;

    if (p->failed)
        return;
    e = entry_new(p, name);
    if (!e)
        return;
    *e = p->entries[of];
    memset(e->name, 0, sizeof e->name);
    snprintf(e->name, sizeof e->name, "%s", name);
}

static int pack_write(SrfxConvert *c, const Pack *p, const char *file, const char *magic)
{
    SrfxFileHeader head;
    size_t entries = (size_t)p->count * sizeof *p->entries, all = sizeof head + entries + p->bytes;
    uint8_t *out;
    int ok;

    out = p->failed ? NULL : malloc(all);
    if (!out) {
        snprintf(c->err, c->errlen, "art: no memory");
        return 0;
    }
    memcpy(head.magic, magic, 4);
    head.version = SRFX_ART_VERSION;
    head.count = p->count;
    head.size = (uint32_t)all;
    memcpy(out, &head, sizeof head);
    memcpy(out + sizeof head, p->entries, entries);
    memcpy(out + sizeof head + entries, p->data, p->bytes);
    ok = srfx_write(c, file, out, all);
    free(out);
    return ok;
}

/* ---- the atlas's pieces ---- */

typedef struct {
    uint8_t *px;                /* SRFX_ART_WIDTH x h colour numbers */
    unsigned places;            /* 8 x 8 places, sixteen to a row */
    int h;
} Sheet;

static int sheet_make(Sheet *s, unsigned places)
{
    s->places = places;
    s->h = (int)((places + 15) / 16 * 8);
    s->px = calloc((size_t)SRFX_ART_WIDTH * (size_t)s->h, 1);
    return s->px != NULL;
}

/* the ROM's art (8 x 8 pieces, two bit planes by rows at a time) from place `first` on */
static void sheet_decode(Sheet *s, unsigned first, const uint8_t *data, uint32_t bytes, int bpp)
{
    uint32_t size = (uint32_t)bpp * 8u, i, count = bytes / size;

    for (i = 0; i < count && first + i < s->places; i++) {
        const uint8_t *from = data + (size_t)i * size;
        unsigned n = first + i;
        uint8_t *to = s->px + (size_t)(n >> 4) * 8 * SRFX_ART_WIDTH + (n & 15) * 8;
        int x, y, k;

        for (y = 0; y < 8; y++)
            for (x = 0; x < 8; x++) {
                int bit = 7 - x, v = 0;

                for (k = 0; k < bpp / 2; k++)
                    v |= ((from[16 * k + 2 * y] >> bit) & 1) << (2 * k) | ((from[16 * k + 2 * y + 1] >> bit) & 1) << (2 * k + 1);
                to[y * SRFX_ART_WIDTH + x] = (uint8_t)v;
            }
    }
}

static void sheet_add(Pack *p, const char *name, const Sheet *s)
{
    add(p, name, s->px, (uint32_t)SRFX_ART_WIDTH * (uint32_t)s->h, SRFX_ART_WIDTH, s->h);
}

/* art decoded as a piece of its own, `places` long (0: as long as its data) */
static void piece(Pack *p, const char *name, const uint8_t *data, uint32_t bytes, int bpp, unsigned places)
{
    Sheet s;

    if (!sheet_make(&s, places ? places : bytes / ((uint32_t)bpp * 8u))) {
        p->failed = 1;
        return;
    }
    sheet_decode(&s, 0, data, bytes, bpp);
    sheet_add(p, name, &s);
    free(s.px);
}

/* a pack unpacked and decoded as a piece; `most` bounds what is taken of it (0: all) */
static int packed_piece(SrfxConvert *c, Pack *p, const char *name, Range r, uint8_t *buf, int bpp, unsigned places,
                        uint32_t most)
{
    uint32_t n = unpack(c, r, buf);

    if (!n)
        return 0;
    piece(p, name, buf, most && n > most ? most : n, bpp, places);
    return 1;
}

/* a pack unpacked as a map, `size` bytes of the unpack area */
static int packed_map(SrfxConvert *c, Pack *p, const char *name, Range r, uint8_t *buf, uint32_t size)
{
    memset(buf, 0, size);
    if (!unpack(c, r, buf))
        return 0;
    add(p, name, buf, size, 0, 0);
    return 1;
}

/* ---- pictures composed by a layout ---- */

/* The w x h cells at (cx, cy) of a picture `pw` pixels wide, from `art` by the layout's words (bits 0-9 the art's
   place, 10-12 the colour set of `colours`, 13 in front of the pieces, 14 and 15 flipped across and down). */
static void compose(uint16_t *px, int pw, const Sheet *art, int colours, int cx, int cy, int w, int h, const uint16_t *words)
{
    int r, c, x, y;

    for (r = 0; r < h; r++)
        for (c = 0; c < w; c++) {
            uint16_t word = words[r * w + c];
            unsigned n = (word & 0x3FFu) % art->places;
            int set = (word >> 10) & 7;
            int front = (word & 0x2000) ? SRFX_PICTURE_FRONT : 0;
            const uint8_t *from = art->px + (size_t)(n >> 4) * 8 * SRFX_ART_WIDTH + (n & 15) * 8;
            uint16_t *to = px + (size_t)((cy + r) * 8) * (size_t)pw + (size_t)(cx + c) * 8;

            for (y = 0; y < 8; y++, to += pw) {
                const uint8_t *line = from + (size_t)((word & 0x8000) ? 7 - y : y) * SRFX_ART_WIDTH;

                for (x = 0; x < 8; x++) {
                    int v = line[(word & 0x4000) ? 7 - x : x];
                    int entry = colours == 256 ? v : colours * set + v;

                    to[x] = (uint16_t)(v ? (entry & 0xFF) | SRFX_PICTURE_OPAQUE | front : 0);
                }
            }
        }
}

/* a picture one or two pages of 32 x 32 cells across (`right` NULL: one) */
static void picture(Pack *p, const char *name, const Sheet *art, int colours, const uint16_t *left, const uint16_t *right)
{
    int w = right ? 512 : 256, h = 256;
    uint16_t *px = calloc((size_t)w * (size_t)h, sizeof *px);

    if (!px) {
        p->failed = 1;
        return;
    }
    compose(px, w, art, colours, 0, 0, 32, 32, left);
    if (right)
        compose(px, w, art, colours, 32, 0, 32, 32, right);
    add(p, name, px, (uint32_t)(w * h) * 2u, w, h);
    free(px);
}

/* ---- the menu screens' art ---- */

static void words_from(uint16_t *out, const uint8_t *bytes, int n)
{
    int i;

    for (i = 0; i < n; i++)
        out[i] = (uint16_t)(bytes[2 * i] | bytes[2 * i + 1] << 8);
}

/* a packed layout's pages, from page `first` on, into the four the screens' pictures are laid out by */
static int pages_take(SrfxConvert *c, Range r, uint8_t *buf, uint16_t pages[4][PAGE_CELLS], int first)
{
    uint32_t n = unpack(c, r, buf), i;

    for (i = 0; i < n / PAGE_BYTES && first + (int)i < 4; i++)
        words_from(pages[first + (int)i], buf + i * PAGE_BYTES, PAGE_CELLS);
    return n != 0;
}

static int menu_sprites(SrfxConvert *c, Pack *sheets, uint8_t *buf)
{
    piece(sheets, "menu/sprites_logo", c->rom + LOGO_SPRITES.start, LOGO_SPRITES.end - LOGO_SPRITES.start, 4, 512);
    return packed_piece(c, sheets, "menu/sprites_title", TITLE_SPRITES, buf, 4, 512, 0)
        && packed_piece(c, sheets, "menu/sprites_course", MENU_SPRITES, buf, 4, 512, 0x4000)
        && packed_piece(c, sheets, "menu/sprites_champion", CHAMPION_SPRITES, buf, 4, 512, 0)
        && packed_piece(c, sheets, "menu/frames_sprites", SPRITE_FRAMES, buf, 4, 0x340, 0x340 * 32)
        && packed_piece(c, sheets, "menu/frames_granite", GRANITE_FRAMES, buf, 4, 0x100, 0x100 * 32)
        && packed_piece(c, sheets, "menu/champion_frames", CHAMPION_FRAMES, buf, 4, 0x40, 0x40 * 32);
}

static int title(SrfxConvert *c, Pack *pictures, uint8_t *buf, uint16_t pages[4][PAGE_CELLS])
{
    Sheet front = {0}, back = {0}, sprites = {0}, text_art = {0}, loader_art = {0};
    uint16_t text[PAGE_CELLS] = {0};
    uint32_t n;
    int ok = 0;

    if (!sheet_make(&front, 1024) || !sheet_make(&back, 1024) || !sheet_make(&sprites, 512)
        || !sheet_make(&text_art, 512) || !sheet_make(&loader_art, 64)) {
        pictures->failed = 1;
        ok = 1;
        goto done;
    }
    if (!pages_take(c, TITLE_BG2_PAGE2, buf, pages, 2))
        goto done;
    if (!(n = unpack(c, TITLE_BG1_TILES, buf)))
        goto done;
    sheet_decode(&front, 0, buf, n, 4);
    if (!pages_take(c, TITLE_BG1_MAP, buf, pages, 0))
        goto done;
    if (!(n = unpack(c, TITLE_BG2_TILES, buf)))
        goto done;
    sheet_decode(&back, 0, buf, n, 4);
    if (!pages_take(c, TITLE_BG2_PAGE1, buf, pages, 1))
        goto done;
    if (!(n = unpack(c, TITLE_CHECKS_MAP, buf)))
        goto done;
    if (n >= PAGE_BYTES)
        words_from(text, buf, PAGE_CELLS);
    if (!(n = unpack(c, TITLE_SPRITES, buf)))
        goto done;
    sheet_decode(&sprites, 0, buf, n, 4);
    sheet_decode(&text_art, 0, c->rom + TITLE_TEXT_TILES.start, TITLE_TEXT_TILES.end - TITLE_TEXT_TILES.start, 2);
    sheet_decode(&loader_art, 0, c->rom + LOADER_TILES.start, LOADER_TILES.end - LOADER_TILES.start, 4);

    picture(pictures, "menu/title_art", &front, 16, pages[0], pages[1]);
    picture(pictures, "menu/title_glow", &back, 16, pages[1], pages[2]);
    picture(pictures, "menu/title_falling", &sprites, 16, pages[2], pages[3]);
    picture(pictures, "menu/checks", &text_art, 4, text, NULL);
    picture(pictures, "menu/loader", &loader_art, 16, text, NULL);
    ok = 1;
done:
    free(front.px);
    free(back.px);
    free(sprites.px);
    free(text_art.px);
    free(loader_art.px);
    return ok;
}

/* the course menu's panels and granite: the granite's page as the data lays it out, and its page with the car box's
   blank cells from place 0 (13 x 11 cells in front, columns 11 apart) */
static int course_menu(SrfxConvert *c, Pack *sheets, Pack *pictures, Pack *maps, uint8_t *buf, uint16_t pages[4][PAGE_CELLS])
{
    enum { GRANITE_AT = 0x100, GRANITE_PLACES = GRANITE_AT + 16 };
    uint16_t plain[PAGE_CELLS], grid[PAGE_CELLS];
    Sheet art = {0};
    uint32_t n;
    int i, x, y, f, ok = 0;
    char name[32];

    if (!(n = unpack(c, MENU_BG2_TILES, buf)))
        return 0;
    if (!sheet_make(&art, 512)) {
        pictures->failed = 1;
        return 1;
    }
    sheet_decode(&art, 0, buf, n, 4);
    if (!pages_take(c, MENU_BG2_MAP, buf, pages, 2))
        goto done;
    picture(pictures, "menu/panels", &art, 16, pages[2], pages[3]);
    free(art.px);
    art.px = NULL;

    /* 28 rows of the data's layout, its places from $100 on the frame's 16, and 4 rows of the same 4 x 4 repeat that
       goes on round the page */
    memset(buf, 0, PAGE_BYTES);
    if (!unpack(c, GRANITE_MAP, buf))
        goto done;
    for (i = 0; i < 28 * 32; i++)
        plain[i] = (uint16_t)((buf[2 * i] | buf[2 * i + 1] << 8) + GRANITE_AT);
    for (y = 28; y < 32; y++)
        for (x = 0; x < 32; x++)
            plain[y * 32 + x] = (uint16_t)(GRANITE_AT + ((y & 3) << 2) + (x & 3));
    add(maps, "menu/granite_page", plain, sizeof plain, 0, 0);
    memcpy(grid, plain, sizeof grid);
    for (y = 12; y < 23; y++)
        for (x = 4; x < 17; x++)
            grid[y * 32 + x] = (uint16_t)(((y - 12) + (x - 4) * 0x0B) | 0x2000);

    memset(buf, 0, 8 * 0x400);
    if (!unpack(c, GRANITE_FRAMES, buf))
        goto done;
    for (f = 0; f < 8; f++) {
        if (!sheet_make(&art, GRANITE_PLACES)) {
            pictures->failed = 1;
            break;
        }
        sheet_decode(&art, GRANITE_AT, buf + f * 0x400, 0x400, 8);
        snprintf(name, sizeof name, "menu/granite_%d", f);
        sheet_add(sheets, name, &art);
        picture(pictures, name, &art, 256, grid, plain);
        snprintf(name, sizeof name, "menu/champion_granite_%d", f);
        picture(pictures, name, &art, 256, plain, NULL);
        free(art.px);
        art.px = NULL;
    }
    ok = 1;
done:
    free(art.px);
    return ok;
}

/* the championship's panels' art, and from $200 the courses' names in the panels' boxes (the data's 8-bit picture read
   as 4-bit); its map */
static int champion(SrfxConvert *c, Pack *sheets, Pack *maps, uint8_t *buf)
{
    Sheet art = {0};
    uint32_t n;
    int ok = 0;

    if (!sheet_make(&art, 1024)) {
        sheets->failed = 1;
        return 1;
    }
    if ((n = unpack(c, CHAMPION_8BPP, buf))) {
        sheet_decode(&art, 0x200, buf, n, 4);
        if ((n = unpack(c, CHAMPION_BG2_TILES, buf))) {
            sheet_decode(&art, 0, buf, n, 4);
            sheet_add(sheets, "menu/champion_panels", &art);
            ok = packed_map(c, maps, "menu/champion_map", CHAMPION_MAP, buf, 0x1000);
        }
    }
    free(art.px);
    return ok;
}

/* ---- the race screens' art ---- */

static uint32_t transfer(const SrfxConvert *c, int record)
{
    const uint8_t *p = c->rom + TRANSFERS + record * 7 + 5;

    return (uint32_t)(p[0] | p[1] << 8);
}

/* The race load's pieces. It takes as much of the unpack area as its transfer
   records say, which for some packs is more than they hold: the rest is what
   the packs before left there, so they are unpacked here in its order. */
static int race_load(SrfxConvert *c, Pack *sheets, Pack *maps, uint8_t *buf)
{
    uint8_t *before;
    uint32_t shared = transfer(c, TRANSFER_SHARED), views = transfer(c, TRANSFER_VIEWS), art = transfer(c, TRANSFER_MODE_ART);
    size_t i;
    int ok = 0;

    if (shared > UNPACK_ROOM || views > UNPACK_ROOM || art > UNPACK_ROOM) {
        snprintf(c->err, c->errlen, "art: a transfer record is too long");
        return 0;
    }
    memset(buf, 0, UNPACK_ROOM);
    if (!packed_piece(c, sheets, "race/course_art", COURSE_ART, buf, 4, 0, 0))
        return 0;
    if (!unpack(c, RACE_SHARED_ART, buf))
        return 0;
    piece(sheets, "race/shared_art", buf, shared, 4, 0);
    before = malloc(UNPACK_ROOM);
    if (!before) {
        sheets->failed = 1;
        return 1;
    }
    memcpy(before, buf, UNPACK_ROOM);
    for (i = 0; i < sizeof MODES / sizeof MODES[0]; i++) {
        memcpy(buf, before, UNPACK_ROOM);
        if (!unpack(c, MODES[i].views_at, buf))
            goto done;
        add(maps, MODES[i].views, buf, views, 0, 0);
        if (!unpack(c, MODES[i].art_at, buf))
            goto done;
        if (MODES[i].art)
            piece(sheets, MODES[i].art, buf, art, 4, 0);
    }
    ok = 1;
done:
    free(before);
    return ok;
}

static int race_art(SrfxConvert *c, Pack *sheets, Pack *maps, uint8_t *buf)
{
    static const struct { const char *name; const Range *r; int bpp; } plain[] = {
        {"race/split_art", &SPLIT_ART, 4}, {"video/sprite_art", &SPRITE_ART, 4},
        {"video/shared_art", &VIDEO_SHARED_ART, 4}, {"video/split_sprite_art", &SPLIT_SPRITE_ART, 4},
        {"video/split_frame_art", &SPLIT_FRAME_ART, 4}, {"video/course_pictures", &COURSE_PICTURES, 4},
        {"video/hud_picture", &HUD_PICTURE, 4}, {"video/results_cars", &RESULTS_CARS, 4},
        {"video/hud_frame_speed", &HUD_FRAME_SPEED, 8}, {"video/hud_frame_stunt", &HUD_FRAME_STUNT, 8},
        {"video/hud_cars", &HUD_CARS, 8}, {"video/hud_pieces", &HUD_PIECES, 8},
        {"results/overlay", &RESULTS_OVERLAY, 4},
    };
    static const struct { const char *name; const Range *r; uint32_t size; } layouts[] = {
        {"video/split_panel_map", &SPLIT_PANEL_MAP, 0x800}, {"video/split_frame_map", &SPLIT_FRAME_MAP, 0x800},
        {"video/after_speed", &AFTER_SPEED, 0x180}, {"video/after_stunt", &AFTER_STUNT, 0x180},
        {"video/after_all", &AFTER_ALL, 0x180},
        /* the frame's picture rows where no mode's block replaces the courses' pictures in the unpack area */
        {"video/course_pictures_head", &COURSE_PICTURES, 0x180},
    };
    uint8_t tiles[96 * 32];
    size_t i;
    int t, r;
    char name[32];

    if (!race_load(c, sheets, maps, buf))
        return 0;
    for (i = 0; i < sizeof plain / sizeof plain[0]; i++)
        if (!packed_piece(c, sheets, plain[i].name, *plain[i].r, buf, plain[i].bpp, 0, 0))
            return 0;
    for (i = 0; i < sizeof layouts / sizeof layouts[0]; i++)
        if (!packed_map(c, maps, layouts[i].name, *layouts[i].r, buf, layouts[i].size))
            return 0;
    for (i = 0; i < sizeof PANELS / sizeof PANELS[0]; i++)
        if (!packed_map(c, maps, PANELS[i].name, PANELS[i].r, buf, 0x440))
            return 0;
    /* the pause screen's turning pictures: 96 pieces of one bit a pixel */
    for (t = 0; t < 8; t++) {
        memset(buf, 0, 96 * 8);
        if (!unpack(c, TURN_PICTURES[t], buf))
            return 0;
        memset(tiles, 0, sizeof tiles);
        for (i = 0; i < 96; i++)
            for (r = 0; r < 8; r++)
                tiles[i * 32 + (size_t)r * 2] = buf[i * 8 + (size_t)r];
        snprintf(name, sizeof name, "video/turn_picture_%d", t);
        piece(sheets, name, tiles, sizeof tiles, 4, 0);
    }
    return 1;
}

/* The courses' backdrops: art and map, one piece for the courses that share it. */
static int course_backdrops(SrfxConvert *c, Pack *sheets, Pack *maps, uint8_t *buf)
{
    static const char *const names[COURSE_FILES] = {"backdrop_art", "backdrop_art_2", "backdrop_map", "backdrop_map_2"};
    static const uint32_t sizes[COURSE_FILES] = {0x1800, 0x800, 0x2000, 0x2000};
    uint32_t made[COURSES][COURSE_FILES];
    int course, f, other;
    char name[32];

    for (course = 0; course < COURSES; course++)
        for (f = 0; f < COURSE_FILES; f++) {
            Range r = COURSE_FILE[course][f];
            Pack *p = f < 2 ? sheets : maps;

            if (!r.end)
                continue;
            snprintf(name, sizeof name, "course/%02d/%s", course, names[f]);
            for (other = 0; other < course; other++)
                if (COURSE_FILE[other][f].start == r.start && COURSE_FILE[other][f].end == r.end)
                    break;
            if (p->failed)
                return 1;
            made[course][f] = p->count;
            if (other < course) {
                alias(p, name, made[other][f]);
                continue;
            }
            memset(buf, 0, sizes[f]);
            if (!unpack(c, r, buf))
                return 0;
            if (f < 2)
                piece(p, name, buf, sizes[f], 4, 0);
            else
                add(p, name, buf, sizes[f], 0, 0);
        }
    return 1;
}

int srfx_convert_art(SrfxConvert *c)
{
    static uint16_t pages[4][PAGE_CELLS];
    Pack sheets = {0}, pictures = {0}, maps = {0};
    uint8_t *buf = calloc(UNPACK_ROOM, 1);
    int ok;

    if (!buf) {
        snprintf(c->err, c->errlen, "art: no memory");
        return 0;
    }
    if (c->rom_size < 0x100000) {
        snprintf(c->err, c->errlen, "art: the ROM is too short");
        free(buf);
        return 0;
    }
    memset(pages, 0, sizeof pages);
    ok = menu_sprites(c, &sheets, buf)
      && title(c, &pictures, buf, pages)
      && course_menu(c, &sheets, &pictures, &maps, buf, pages)
      && champion(c, &sheets, &maps, buf)
      && race_art(c, &sheets, &maps, buf)
      && course_backdrops(c, &sheets, &maps, buf)
      && pack_write(c, &sheets, "art/sheets", SRFX_SHEETS_MAGIC)
      && pack_write(c, &pictures, "art/pictures", SRFX_PICTURES_MAGIC)
      && pack_write(c, &maps, "art/maps", SRFX_MAPS_MAGIC);
    free(sheets.entries);
    free(sheets.data);
    free(pictures.entries);
    free(pictures.data);
    free(maps.entries);
    free(maps.data);
    free(buf);
    return ok;
}
