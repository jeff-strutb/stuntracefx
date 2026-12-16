/*
 * tables.h: the game's data, each table or picture its own named file in the
 * game's package (data/<name>), written from the player's ROM by the builder
 * or tools/extract_assets.py as tools/data_assets.csv lists them. A module
 * names its tables, has them loaded at start (data_tables_load) and reads
 * them through these: a word little-endian, as the data has it.
 */
#ifndef STUNTRACEFX_DATA_TABLES_H
#define STUNTRACEFX_DATA_TABLES_H

#include <stdint.h>

typedef struct {
    const char *name;           /* its file under data/ */
    const uint8_t *bytes;
    uint32_t size;
    uint8_t optional;           /* a file the data may not have (a course without a second backdrop) */
    uint8_t reported;           /* a read past its end reported */
} DataTable;

#define DATA_TABLE(name) {name, 0, 0, 0, 0}
#define DATA_TABLE_OPTIONAL(name) {name, 0, 0, 1, 0}

/* each of `n` tables from its file; a missing or empty file (not optional) ends the game with a message */
void data_tables_load(DataTable *const *tables, int n);
#define DATA_TABLES_LOAD(list) data_tables_load(list, (int)(sizeof list / sizeof list[0]))

/* the data's tables, every module's, and the cartridge image Super FX code still reads (data/cart.h) */
void data_load(void);

/* The two blocks of code and data the original copied to work RAM at start,
   their data read by the addresses it ran at there: the data's own words
   name its places that way (a band list's entries, a trigger area). */
extern DataTable data_ram_tables;       /* race/ram_tables: from $02:8000, run from $7E:A2D9 */
extern DataTable data_object_block;     /* menu/object_block: from $05:8000, run from $7F:0800 */
uint8_t ram_table_byte(uint16_t address);
uint16_t ram_table_word(uint16_t address);
const uint8_t *ram_table_bytes(uint16_t address, uint32_t count);
uint8_t object_block_byte(uint16_t address);
uint16_t object_block_word(uint16_t address);

int data_table_present(const DataTable *t);
/* a byte, a word; past the table's end 0, reported once */
uint8_t data_byte(DataTable *t, uint32_t at);
uint16_t data_word(DataTable *t, uint32_t at);
/* the bytes from `at` on, for a run the caller knows is in the table (checked: NULL if not) */
const uint8_t *data_bytes(DataTable *t, uint32_t at, uint32_t count);

#endif
