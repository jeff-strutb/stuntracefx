/*
 * art_files.c: the converted art's three files (art_files.h).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "data/art_files.h"
#include "data/formats/art.h"
#include "data/tables.h"

static DataTable
    SHEETS = DATA_TABLE("art/sheets"), PICTURES = DATA_TABLE("art/pictures"), MAPS = DATA_TABLE("art/maps");

typedef struct {
    const uint8_t *entries, *data;
    uint32_t count, bytes;
} File;

static File sheets, pictures, maps;
static ArtImage *pieces;                /* the atlas's, by entry */

static void bad(const char *what, const char *name)
{
    fprintf(stderr, "stuntracefx: data/%s: %s\n", name, what);
    exit(1);
}

static SrfxArtEntry entry(const File *f, uint32_t i)
{
    SrfxArtEntry e;

    memcpy(&e, f->entries + (size_t)i * sizeof e, sizeof e);
    return e;
}

static void file_open(File *f, const DataTable *t, const char *magic)
{
    SrfxFileHeader head;
    uint32_t i;

    if (t->size < sizeof head)
        bad("not converted art", t->name);
    memcpy(&head, t->bytes, sizeof head);
    if (memcmp(head.magic, magic, 4) || head.version != SRFX_ART_VERSION || head.size != t->size
        || head.count > (t->size - sizeof head) / sizeof(SrfxArtEntry))
        bad("not this game's converted art: build it again", t->name);
    f->count = head.count;
    f->entries = t->bytes + sizeof head;
    f->data = f->entries + (size_t)head.count * sizeof(SrfxArtEntry);
    f->bytes = t->size - (uint32_t)(f->data - t->bytes);
    for (i = 0; i < f->count; i++) {
        SrfxArtEntry e = entry(f, i);

        if (e.offset > f->bytes || e.size > f->bytes - e.offset)
            bad("an entry past its end", t->name);
    }
}

static void load(void)
{
    static DataTable *const tables[] = { &SHEETS, &PICTURES, &MAPS };
    uint32_t i;

    if (pieces)
        return;
    DATA_TABLES_LOAD(tables);
    file_open(&sheets, &SHEETS, SRFX_SHEETS_MAGIC);
    file_open(&pictures, &PICTURES, SRFX_PICTURES_MAGIC);
    file_open(&maps, &MAPS, SRFX_MAPS_MAGIC);
    pieces = (ArtImage *)calloc(sheets.count ? sheets.count : 1u, sizeof *pieces);
    if (!pieces)
        abort();
    for (i = 0; i < sheets.count; i++) {
        SrfxArtEntry e = entry(&sheets, i);
        ArtImage *a = &pieces[i];

        a->h = e.h;
        a->places = e.h / 8 * 16;
        /* the atlas's pieces are only read: its own stamps stay 0, unchanged */
        a->px = (uint8_t *)(uintptr_t)(sheets.data + e.offset);
        a->stamp = (uint32_t *)calloc((size_t)a->places, sizeof *a->stamp);
        if (e.w != ART_WIDTH || e.size != (uint32_t)e.h * ART_WIDTH || !a->places)
            bad("a piece of the wrong size", SHEETS.name);
        if (!a->stamp)
            abort();
    }
}

static int find(const File *f, const char *name, SrfxArtEntry *out)
{
    uint32_t i;

    for (i = 0; i < f->count; i++) {
        SrfxArtEntry e = entry(f, i);

        if (!strncmp(e.name, name, sizeof e.name)) {
            *out = e;
            return (int)i;
        }
    }
    return -1;
}

const ArtImage *art_sheet(const char *name)
{
    SrfxArtEntry e;
    int i;

    load();
    i = find(&sheets, name, &e);
    return i < 0 ? NULL : &pieces[i];
}

const uint8_t *art_map(const char *name, uint32_t *size)
{
    SrfxArtEntry e;

    load();
    if (find(&maps, name, &e) < 0)
        return NULL;
    if (size)
        *size = e.size;
    return maps.data + e.offset;
}

void art_picture_load(ArtPicture *p, const char *name)
{
    SrfxArtEntry e;

    load();
    if (find(&pictures, name, &e) < 0 || e.w % 8 || e.h % 8 || e.size != (uint32_t)e.w * e.h * 2u)
        bad("a picture missing or of the wrong size", name);
    art_picture_make(p, e.w / 8, e.h / 8);
    memcpy(p->px, pictures.data + e.offset, e.size);
}
