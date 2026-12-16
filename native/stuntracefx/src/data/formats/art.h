/*
 * art.h: the converted art, written by the builder (convert_art.c) and loaded
 * by the game as it is. Each file is a header, `count` entries, then the
 * entries' data; an entry's offset is from the data's start and a multiple of
 * 4; the header's size is the whole file's. Little-endian.
 *
 * art/sheets    the atlas: colour numbers, a byte each, 0 see-through, 128
 *               wide. A piece is the rectangle (0, offset / 128, w, h) that
 *               its name gives, and its 8 x 8 places go along it sixteen to
 *               a row.
 * art/pictures  pictures already composed, w x h pixels of 16 bits: the
 *               palette entry, SRFX_PICTURE_FRONT, SRFX_PICTURE_OPAQUE; 0
 *               see-through.
 * art/maps      layouts and map bytes, unpacked; w and h are 0.
 */
#ifndef SRFX_FORMAT_ART_H
#define SRFX_FORMAT_ART_H

#include <stdint.h>

#include "file.h"

#define SRFX_SHEETS_MAGIC "SART"
#define SRFX_PICTURES_MAGIC "SPIC"
#define SRFX_MAPS_MAGIC "SMAP"
enum { SRFX_ART_VERSION = 1, SRFX_ART_WIDTH = 128, SRFX_PICTURE_FRONT = 0x100, SRFX_PICTURE_OPAQUE = 0x200 };

typedef struct {
    char name[32];              /* ends with a 0 */
    uint32_t offset, size;      /* its bytes in the data */
    uint16_t w, h;              /* in pixels */
} SrfxArtEntry;

#endif
