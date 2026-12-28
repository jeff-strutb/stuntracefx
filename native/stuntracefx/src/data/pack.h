/*
 * pack.h: the game's data, converted from the player's ROM on the first launch (native/setup/setup.h), one file
 * (data/formats/pack.h) read whole and kept for the game's life.
 */
#ifndef STUNTRACEFX_DATA_PACK_H
#define STUNTRACEFX_DATA_PACK_H
#include <stddef.h>
#include <stdint.h>
void data_pack_give(const uint8_t *bytes, size_t size);         /* before the game starts; the pack's own from then on */
const uint8_t *data_pack_file(const char *name, uint32_t *size); /* a file in it, 16-byte aligned; NULL when it has none */
#endif
