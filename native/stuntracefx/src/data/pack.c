/*
 * pack.c: the converted files, by name, in the one the setup made (pack.h).
 */
#include <string.h>

#include "data/formats/pack.h"
#include "data/pack.h"

static const uint8_t *pack;
static const SrfxPackEntry *entries;
static uint32_t count;

void data_pack_give(const uint8_t *bytes, size_t size)
{
    const SrfxFileHeader *h = (const SrfxFileHeader *)bytes;

    if (!bytes || size < sizeof *h + SRFX_PACK_FILES * sizeof *entries || memcmp(h->magic, SRFX_PACK_MAGIC, 4)
        || h->version != SRFX_PACK_VERSION || h->size != size || h->count > SRFX_PACK_FILES)
        return;
    pack = bytes;
    entries = (const SrfxPackEntry *)(h + 1);
    count = h->count;
}

const uint8_t *data_pack_file(const char *name, uint32_t *size)
{
    uint32_t i;

    for (i = 0; i < count; i++) {
        if (!strncmp(entries[i].name, name, sizeof entries[i].name)) {
            *size = entries[i].size;
            return pack + entries[i].offset;
        }
    }
    *size = 0;
    return NULL;
}
