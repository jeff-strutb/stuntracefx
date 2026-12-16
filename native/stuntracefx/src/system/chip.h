/*
 * chip.h: the Super FX's work as the game's code calls it. Its programs are
 * ordinary functions in fx/; their inputs and results are fx_work's fields
 * (fx.h).
 */
#ifndef STUNTRACEFX_CHIP_H
#define STUNTRACEFX_CHIP_H

#include <stdint.h>

#include "fx/fx.h"

/* The shade bases the screens use: the race's 3D, the HUD's pieces. */
enum { FX_SHADE_BASE_RACE = 0xA545, FX_SHADE_BASE_HUD = 0xA325 };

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
void ViewMatrixMake(void);
void ViewRotateVector(uint16_t x, uint16_t y, uint16_t z);
uint16_t VectorAngle(uint16_t x, uint16_t y);
uint16_t VectorLength(uint16_t x, uint16_t z);

#endif
