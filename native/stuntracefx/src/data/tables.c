/*
 * tables.c: the game's data files, by name, from the pack the setup made (data/pack.h).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "data/fx_data.h"
#include "data/menu_tables.h"
#include "data/object_tables.h"
#include "data/pack.h"
#include "data/race_tables.h"
#include "data/sound_tables.h"
#include "data/tables.h"
#include "data/video_tables.h"
#include "fx/fx_models.h"

void scripts_load(void);        /* data/scripts.c */

static void missing(const char *what)
{
    fprintf(stderr, "Stunt Race FX: the game's data, %s, is missing or is another version's.\n", what);
    exit(1);
}

static void table_load(DataTable *t)
{
    t->bytes = data_pack_file(t->name, &t->size);
    if (!t->size && !t->optional)
        missing(t->name);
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
