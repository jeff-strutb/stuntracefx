/*
 * convert.c: the game's data from the player's ROM: each family's converter in
 * turn, and the files they write, all in one pack.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "convert.h"
#include "data/formats/pack.h"

enum { FIRST = sizeof(SrfxFileHeader) + SRFX_PACK_FILES * sizeof(SrfxPackEntry) };

static int grow(SrfxConvert *c, size_t size)
{
    uint8_t *p;
    size_t room = c->pack_room;

    if (size > room) {
        while (room < size)
            room = room ? room * 2 : 1u << 20;
        if (!(p = realloc(c->pack, room))) {
            snprintf(c->err, c->errlen, "There is not enough memory.");
            return 0;
        }
        c->pack = p;
        c->pack_room = room;
    }
    memset(c->pack + c->pack_size, 0, size - c->pack_size);
    c->pack_size = size;
    return 1;
}

int srfx_write(SrfxConvert *c, const char *name, const void *bytes, size_t n)
{
    SrfxFileHeader *h;
    SrfxPackEntry *e;
    size_t at = (c->pack_size + SRFX_PACK_ALIGN - 1) / SRFX_PACK_ALIGN * SRFX_PACK_ALIGN;

    if (!grow(c, at + n))
        return 0;
    h = (SrfxFileHeader *)c->pack;
    if (h->count >= SRFX_PACK_FILES || strlen(name) >= sizeof e->name) {
        snprintf(c->err, c->errlen, "The data has no room for %s.", name);
        return 0;
    }
    e = (SrfxPackEntry *)(h + 1) + h->count++;
    memcpy(e->name, name, strlen(name));
    e->offset = (uint32_t)at;
    e->size = (uint32_t)n;
    memcpy(c->pack + at, bytes, n);
    h->size = (uint32_t)c->pack_size;
    return 1;
}

int srfx_convert_all(SrfxConvert *c)
{
    SrfxFileHeader *h;

    c->pack = NULL;
    c->pack_size = c->pack_room = 0;
    if (!grow(c, FIRST))
        return 0;
    h = (SrfxFileHeader *)c->pack;
    memcpy(h->magic, SRFX_PACK_MAGIC, 4);
    h->version = SRFX_PACK_VERSION;
    return srfx_convert_tables(c) && srfx_convert_art(c) && srfx_convert_audio(c) && srfx_convert_fx(c);
}
