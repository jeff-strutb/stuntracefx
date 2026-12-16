/*
 * fx_data.h: the fixed data the Super FX logic draws and computes with, used as data/fx/data has it
 * (data/formats/fx.h): the fonts and the text's strings, the picture and texture sheets, the colour shading tables,
 * the math tables and the effects' shapes.
 */
#ifndef STUNTRACEFX_FX_DATA_H
#define STUNTRACEFX_FX_DATA_H

#include <stddef.h>
#include <stdint.h>

#include "data/formats/fx.h"
#include "data/tables.h"

void fx_data_load(void);

/* a converted file loaded and checked: its bytes, at least `size` of them; a file that is not the converter's ends
   the game with a message */
const void *fx_file_load(DataTable *t, const char *magic, size_t size);

/* ---- sheets: the pictures and textures ----
   A sheet is named by the number the material and glyph tables give it. An address in a sheet is its low 15 bits;
   a sheet is 32 bytes a row for the two-bit pictures, 256 a row for the textures. */
enum { FX_SHEET_PLACES = 0x04, FX_SHEET_HUD = 0x15 };
const uint8_t *fx_sheet(uint8_t sheet);

/* ---- text ---- */
extern const uint16_t (*fx_glyph_at)[FX_GLYPHS];   /* [small][c - '0']: the glyph's bitmap in the HUD sheet */
extern const uint8_t *fx_notices[FX_NOTICES];  /* each car's message, by its number */
/* the demo's strings, by the address the demo scripts name one with; NULL if there is none there */
const uint8_t *fx_credit_string(uint16_t address);

/* ---- the colour shading ---- */
extern const uint8_t *fx_shade_one, *fx_shade_two;  /* the nearest tier's distance tables, FX_SHADE_LENGTH each */
/* a light row's byte, by the address the material tables name it with */
uint8_t fx_shade_byte(uint16_t address);
/* one player's palette, where the shade steps are measured */
extern const uint16_t *fx_step_palette;     /* 256 */

/* ---- math ---- */
extern const uint16_t *fx_sine_words;           /* 257: sine of i / 256 of a turn in 1.15, the last the first again */
extern const uint16_t *fx_arctangents;          /* 256: the angle whose tangent is i / 256 */
extern const uint16_t *fx_reciprocals;          /* 256: $8000 / n */
/* the signed byte sine of a turn's 256ths (64 = 1/2), its cosine 64 on, as FxTurn takes them: 320 bytes, the
   table the physics last had selected; NULL where that had none (the turn comes to nothing) */
const uint8_t *fx_turn_sines(uint8_t table);

/* ---- perspective and effects ---- */
extern const uint16_t *fx_depth_scales;        /* FX_DEPTH_SCALES */

/* the perspective scale for each depth step */
static inline uint16_t fx_depth_scale(uint16_t i)
{
    return fx_depth_scales[i < FX_DEPTH_SCALES ? i : FX_DEPTH_SCALES - 1];
}

extern const int8_t (*fx_spray)[2];            /* 256: a burst's particles' spreads, x and y */
static inline int8_t fx_spray_x(uint16_t n) { return fx_spray[n & 0xFF][0]; }
static inline int8_t fx_spray_y(uint16_t n) { return fx_spray[n & 0xFF][1]; }

extern const uint8_t *fx_particle_frames;       /* 32: a dying particle's frame by the life it has left */
static inline uint8_t fx_particle_frame(uint16_t life) { return fx_particle_frames[life & 31]; }

/* the haze's shape for each step of its time: a 16 x 16 patch's column offsets and its row offsets */
typedef struct { const int8_t *cols, *rows; } FxHazeShape;
extern FxHazeShape fx_haze_shapes[FX_HAZE_STEPS];

#endif
