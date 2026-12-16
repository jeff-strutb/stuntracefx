/*
 * art_files.h: the converted art (data/formats/art.h) as the game reads it:
 * the atlas's pieces by name, the composed pictures and the layouts. Loaded
 * at its first use.
 */
#ifndef STUNTRACEFX_ART_FILES_H
#define STUNTRACEFX_ART_FILES_H

#include <stdint.h>

#include "video/art.h"

/* a piece of the atlas as an image of its own, to read and draw from; NULL if there is none of that name */
const ArtImage *art_sheet(const char *name);
/* a layout or map's bytes, `size` set when given; NULL if there is none of that name */
const uint8_t *art_map(const char *name, uint32_t *size);
/* `p` made with the named picture's pixels, composed from nothing until it is composed over */
void art_picture_load(ArtPicture *p, const char *name);

#endif
