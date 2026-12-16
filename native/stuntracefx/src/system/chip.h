/*
 * chip.h: the Super FX's work as the game's code calls it. Its programs are
 * ordinary functions in fx/; the inputs and results the main CPU exchanged
 * with them are words in the chip's RAM, read and written here.
 */
#ifndef STUNTRACEFX_CHIP_H
#define STUNTRACEFX_CHIP_H

#include <stdint.h>

#include "fx/fx.h"

/* The main CPU's view of the chip's RAM: plain words, little-endian. */
static inline uint16_t fx16(uint16_t a) { return (uint16_t)(fx_ram[a] | fx_ram[(uint16_t)(a + 1)] << 8); }
static inline void fx16_set(uint16_t a, uint16_t v)
{
    fx_ram[a] = (uint8_t)v;
    fx_ram[(uint16_t)(a + 1)] = (uint8_t)(v >> 8);
}

/* The chip's RAM the main CPU still reaches by place: a program's result,
   the frame's draw records and the noise program's ramp. The words it
   exchanges with the chip are FxWork's fields (fx.h). */
enum {
    FXIN_ANGLE_RESULT = 0x0040,         /* the program $01:81E3's result */
    FXIN_RECORDS = 0x0AAA,              /* the frame's records, 30 bytes each */
    FXIN_RAMP = 0x3C00,                 /* the noise program's eight-word ramp */
};

/* The shade bases the screens use: the race's 3D, the HUD's pieces. */
enum { FX_SHADE_BASE_RACE = 0xA545, FX_SHADE_BASE_HUD = 0xA325 };

/* The chip's RAM the main CPU lays out: its two picture buffers (the frame
   program's screen start), and where a packed screen is unpacked. */
enum { FX_PICTURE_0 = 0x2C00, FX_PICTURE_1 = 0x9400, FX_PICTURE_0_CLEARED_END = 0x6000, FX_UNPACK_AREA = 0x3000,
       FX_RESULTS_PICTURE = 0x4000 /* the results' picture, unpacked for the screen's overlay */ };

/* The pause's turning picture: unpacked at FX_UNPACK_AREA (buffer 1) or
   FX_TURN_UNPACK_HIGH (buffer 0), made 4-bit at FX_TURN_PICTURE_LOW or
   FX_TURN_PICTURE_HIGH. */
enum { FX_TURN_UNPACK_HIGH = 0xC000, FX_TURN_PICTURE_LOW = 0x4000, FX_TURN_PICTURE_HIGH = 0xD000 };

/* The view's right and bottom edges, which the HUD's scaled sprites clip
   to. Only GsuParamsFromDp writes them (a car record's steer_bias and parts,
   at the same numbers, are offsets in a car's record, not these words; the
   sound/fx session measured no job writing $0038-$003F). Interim: they go
   with the renderer's inputs as named fields (the frame inputs in
   FxShared). */
static inline uint16_t chip_view_right(void) { return fx_work.view_right; }
static inline uint16_t chip_view_bottom(void) { return fx_work.view_bottom; }

void GsuParamsUpdate(void);
void GsuParamsFromDp(void);
void GsuRecordsUpload(void);

/* The programs the race frame runs. */
void FramePhysicsAndObjects(void);
void FramePicture(void);
void GsuScreenFlip(void);
void GsuScreenFlipMenu(void);
void GsuScreenToggle(void);
void ViewMatrixUpdateAndSave(void);
void ViewUpdateAndSort(void);
void ViewReset(void);
void ViewDefaults(void);
void NoiseFillWithRamp(void);
void ViewMatrixMake(void);
void ViewRotateVector(uint16_t x, uint16_t y, uint16_t z);
uint16_t VectorAngle(uint16_t x, uint16_t y);
uint16_t VectorLength(uint16_t x, uint16_t z);

#endif
