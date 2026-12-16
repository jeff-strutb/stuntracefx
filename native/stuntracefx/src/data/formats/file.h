/* native/stuntracefx/src/data/formats/file.h */
#ifndef SRFX_FORMAT_FILE_H
#define SRFX_FORMAT_FILE_H
#include <stdint.h>
typedef struct { char magic[4]; uint32_t version, count, size; } SrfxFileHeader; /* at the start of every converted file; little-endian */
#endif
