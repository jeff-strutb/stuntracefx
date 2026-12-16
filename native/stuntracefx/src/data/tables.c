/*
 * tables.c: the game's data tables, loaded by name from the game's package.
 */
#include <stdio.h>
#include <stdlib.h>

#include "nshvc/nshvc.h"
#include "data/cart.h"
#include "data/fx_data.h"
#include "data/menu_tables.h"
#include "data/object_tables.h"
#include "data/race_tables.h"
#include "data/sound_tables.h"
#include "data/tables.h"
#include "data/video_tables.h"
#include "fx/fx_models.h"

static void missing(const char *what)
{
    fprintf(stderr, "Stunt Race FX: the game's data, %s, is missing. Build the game with Stunt Race FX Builder: "
                    "it takes the data from your ROM and puts it beside the program it builds (the program in the "
                    "builder's own game folder has none). Working from the source: tools/extract_assets.py.\n",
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

DataTable data_ram_tables = DATA_TABLE("race/ram_tables");
DataTable data_object_block = DATA_TABLE("menu/object_block");
enum { RAM_TABLES_ORIGIN = 0xA2D9, OBJECT_BLOCK_ORIGIN = 0x0800 };

void data_load(void)
{
    static DataTable *const blocks[] = {&data_ram_tables, &data_object_block};

    cart_load();
    DATA_TABLES_LOAD(blocks);
    race_tables_load();
    video_tables_load();
    object_tables_load();
    menu_tables_load();
    sound_tables_load();
    fx_models_load();
    fx_data_load();
}

uint8_t ram_table_byte(uint16_t address) { return data_byte(&data_ram_tables, (uint32_t)address - RAM_TABLES_ORIGIN); }
uint16_t ram_table_word(uint16_t address) { return data_word(&data_ram_tables, (uint32_t)address - RAM_TABLES_ORIGIN); }
const uint8_t *ram_table_bytes(uint16_t address, uint32_t count)
{
    return data_bytes(&data_ram_tables, (uint32_t)address - RAM_TABLES_ORIGIN, count);
}
uint8_t object_block_byte(uint16_t address) { return data_byte(&data_object_block, (uint32_t)address - OBJECT_BLOCK_ORIGIN); }
uint16_t object_block_word(uint16_t address) { return data_word(&data_object_block, (uint32_t)address - OBJECT_BLOCK_ORIGIN); }

int data_table_present(const DataTable *t) { return t->size != 0; }

static int in_table(DataTable *t, uint32_t at, uint32_t count)
{
    if (at < t->size && count <= t->size - at)
        return 1;
    if (!t->reported) {
        t->reported = 1;
        fprintf(stderr, "Stunt Race FX: a read past the end of data/%s (%u bytes at %u of %u)\n", t->name,
                (unsigned)count, (unsigned)at, (unsigned)t->size);
    }
    return 0;
}

uint8_t data_byte(DataTable *t, uint32_t at) { return in_table(t, at, 1) ? t->bytes[at] : 0; }

uint16_t data_word(DataTable *t, uint32_t at)
{
    return in_table(t, at, 2) ? (uint16_t)(t->bytes[at] | t->bytes[at + 1] << 8) : 0;
}

const uint8_t *data_bytes(DataTable *t, uint32_t at, uint32_t count) { return in_table(t, at, count) ? t->bytes + at : NULL; }
