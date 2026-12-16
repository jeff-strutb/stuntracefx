/*
 * tables.h: the game's data: each file under data/ in the game's package,
 * converted from the player's ROM by the builder (or tools/srfx_convert) and
 * read into memory once, at start. The converted tables are used as the
 * structs data/formats/ gives them.
 */
#ifndef STUNTRACEFX_DATA_TABLES_H
#define STUNTRACEFX_DATA_TABLES_H

#include <stddef.h>
#include <stdint.h>

#include "data/formats/file.h"

typedef struct {
    const char *name;           /* its file under data/ */
    const uint8_t *bytes;
    uint32_t size;
    uint8_t optional;           /* a file the data may not have (a course without a second backdrop) */
} DataTable;

#define DATA_TABLE(name) {name, 0, 0, 0}
#define DATA_TABLE_OPTIONAL(name) {name, 0, 0, 1}

/* each of `n` tables from its file; a missing or empty file (not optional) ends the game with a message */
void data_tables_load(DataTable *const *tables, int n);
#define DATA_TABLES_LOAD(list) data_tables_load(list, (int)(sizeof list / sizeof list[0]))
int data_table_present(const DataTable *t);

/* a converted file of `size` bytes, header included, its header checked; kept for the game's life */
const void *data_file(const char *name, const char *magic, uint32_t version, size_t size);

/* the data's tables, every module's */
void data_load(void);

/* an element of a table's array; 0 past its end */
#define DATA_AT(array, i) ((size_t)(i) < sizeof(array) / sizeof((array)[0]) ? (array)[(size_t)(i)] : 0)

#endif
