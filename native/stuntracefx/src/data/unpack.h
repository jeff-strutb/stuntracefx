#ifndef STUNTRACEFX_UNPACK_H
#define STUNTRACEFX_UNPACK_H

#include <stdint.h>

#include "data/tables.h"

/* a pack of the game's data, its last byte the table's; returns its size, 0 if `room` is too small */
uint32_t unpack_table(DataTable *pack, uint8_t *out, uint32_t room);

#endif
