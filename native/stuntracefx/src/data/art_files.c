/*
 * art_files.c: the converted art's three files (art_files.h).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "nshvc/nshvc.h"
#include "data/art_files.h"
#include "data/formats/art.h"

typedef struct {
    const uint8_t *entries, *data;
    uint32_t count, bytes;
} File;

static File sheets, pictures, maps;
static ArtImage *pieces;                /* the atlas's, by entry */

static void bad(const char *what, const char *name)
{
    fprintf(stderr, "Stunt Race FX: data/%s: %s\n", name, what);
    exit(1);
}

/* data/<name> read whole, kept for the run */
static const uint8_t *file_read(const char *name, uint32_t *size_out)
{
    char path[64];
    nshvc_asset a;
    uint8_t *bytes = NULL;
    uint32_t size = 0, room = 0, n;

    snprintf(path, sizeof path, "data/%s", name);
    a = nshvc_asset_open(path);
    if (!a.id)
        bad("missing: build the game with Stunt Race FX Builder", name);
    for (;;) {
        if (size == room) {
            room = room ? room * 2 : 1u << 16;
            if (!(bytes = (uint8_t *)realloc(bytes, room)))
                bad("no memory to load it", name);
        }
        if (!(n = nshvc_asset_read(a, bytes + size, room - size)))
            break;
        size += n;
    }
    nshvc_asset_close(a);
    *size_out = size;
    return bytes;
}

static SrfxArtEntry entry(const File *f, uint32_t i)
{
    SrfxArtEntry e;

    memcpy(&e, f->entries + (size_t)i * sizeof e, sizeof e);
    return e;
}

static void file_open(File *f, const char *name, const char *magic)
{
    SrfxFileHeader head;
    uint32_t i, size = 0;
    const uint8_t *bytes = file_read(name, &size);

    if (size < sizeof head)
        bad("not converted art", name);
    memcpy(&head, bytes, sizeof head);
    if (memcmp(head.magic, magic, 4) || head.version != SRFX_ART_VERSION || head.size != size
        || head.count > (size - sizeof head) / sizeof(SrfxArtEntry))
        bad("not this game's converted art: build it again", name);
    f->count = head.count;
    f->entries = bytes + sizeof head;
    f->data = f->entries + (size_t)head.count * sizeof(SrfxArtEntry);
    f->bytes = size - (uint32_t)(f->data - bytes);
    for (i = 0; i < f->count; i++) {
        SrfxArtEntry e = entry(f, i);

        if (e.offset > f->bytes || e.size > f->bytes - e.offset)
            bad("an entry past its end", name);
    }
}

static void load(void)
{
    uint32_t i;

    if (pieces)
        return;
    file_open(&sheets, "art/sheets", SRFX_SHEETS_MAGIC);
    file_open(&pictures, "art/pictures", SRFX_PICTURES_MAGIC);
    file_open(&maps, "art/maps", SRFX_MAPS_MAGIC);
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
            bad("a piece of the wrong size", "art/sheets");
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
