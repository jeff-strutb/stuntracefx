/* builder/src/core/convert/convert.h */
#ifndef SRFX_CONVERT_H
#define SRFX_CONVERT_H
#include <stddef.h>
#include <stdint.h>
typedef struct {
    const uint8_t *rom;   /* the player's ROM, no copier header, 1 MiB */
    size_t rom_size;
    const char *out;      /* the folder data/ is written in */
    char *err;
    size_t errlen;
} SrfxConvert;
int srfx_write(SrfxConvert *c, const char *name, const void *bytes, size_t n); /* out/data/<name>, folders made; 1, or 0 with err */
int srfx_convert_tables(SrfxConvert *c);
int srfx_convert_art(SrfxConvert *c);
int srfx_convert_audio(SrfxConvert *c);
int srfx_convert_fx(SrfxConvert *c);
int srfx_convert_all(SrfxConvert *c);
#endif
