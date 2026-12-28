/*
 * pack.h: srfxdata.bin, all the game's converted files in one, as the setup writes it (native/setup/convert/convert.c)
 * and the game reads it (data/pack.h): the header, whose size is the whole file's and count the files', then
 * SRFX_PACK_FILES entries, those past the last 0, then the files, each from a multiple of 16. Little-endian.
 */
#ifndef SRFX_FORMAT_PACK_H
#define SRFX_FORMAT_PACK_H
#include "file.h"
#define SRFX_PACK_MAGIC "SRFX"
enum { SRFX_PACK_VERSION = 1, SRFX_PACK_FILES = 96, SRFX_PACK_ALIGN = 16 };
typedef struct {
    char name[56];              /* "race/tables"; ends with a 0 */
    uint32_t offset, size;      /* from the pack's start */
} SrfxPackEntry;
#endif
