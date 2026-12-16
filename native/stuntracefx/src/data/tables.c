/*
 * tables.c: the game's data files, loaded by name from the game's package.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "nshvc/nshvc.h"
#include "data/fx_data.h"
#include "data/menu_tables.h"
#include "data/object_tables.h"
#include "data/race_tables.h"
#include "data/sound_tables.h"
#include "data/tables.h"
#include "data/video_tables.h"
#include "fx/fx_models.h"

void scripts_load(void);        /* data/scripts.c */

static void missing(const char *what)
{
    fprintf(stderr, "Stunt Race FX: the game's data, %s, is missing or is another version's. Build the game with "
                    "Stunt Race FX Builder: it makes the data from your ROM and puts it beside the program it builds "
                    "(the program in the builder's own game folder has none). Working from the source: "
                    "tools/srfx_convert.\n",
            what);
    exit(1);
}

static void table_load(DataTable *t)
{
    char path[128];
    nshvc_asset a;
    uint8_t *bytes = NULL;
    uint32_t size = 0, room = 0, n;

    snprintf(path, sizeof path, "data/%s", t->name);
    a = nshvc_asset_open(path);
    if (!a.id) {
        if (t->optional)
            return;
        missing(path);
    }
    for (;;) {
        if (size == room) {
            room = room ? room * 2 : 4096;
            if (!(bytes = realloc(bytes, room))) {
                fprintf(stderr, "Stunt Race FX: out of memory loading %s\n", path);
                exit(1);
            }
        }
        if (!(n = nshvc_asset_read(a, bytes + size, room - size)))
            break;
        size += n;
    }
    nshvc_asset_close(a);
    if (!size)
        missing(path);
    t->bytes = bytes;
    t->size = size;
}

void data_tables_load(DataTable *const *tables, int n)
{
    int i;

    for (i = 0; i < n; i++)
        if (!tables[i]->bytes)
            table_load(tables[i]);
}

int data_table_present(const DataTable *t) { return t->size != 0; }

const void *data_file(const char *name, const char *magic, uint32_t version, size_t size)
{
    DataTable t = DATA_TABLE(name);
    SrfxFileHeader h;

    table_load(&t);
    if (t.size != size || size < sizeof h)
        missing(name);
    memcpy(&h, t.bytes, sizeof h);
    if (memcmp(h.magic, magic, sizeof h.magic) || h.version != version || h.size != size)
        missing(name);
    return t.bytes;
}

void data_load(void)
{
    race_tables_load();
    video_tables_load();
    object_tables_load();
    scripts_load();
    menu_tables_load();
    sound_tables_load();
    fx_models_load();
    fx_data_load();
}
