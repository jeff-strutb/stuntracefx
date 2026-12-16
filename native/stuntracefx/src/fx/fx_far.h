/*
 * fx_far.h: the race's view distance (plan stage 10): the objects past the
 * block of map cells the trigger list names, put in fx_far_list (fx.h) by
 * the draw list (object/draw_list.c) and drawn by fx/fx_far.c before the
 * near list, farthest first.
 */
#ifndef STUNTRACEFX_FX_FAR_H
#define STUNTRACEFX_FX_FAR_H

#include <stdint.h>

/* The frame program's far objects in view, after the screen is cleared
   (render/frame.c): turned to the view, kept for fx_far_parked. */
void fx_far_pass(void);
/* FxObjectsDraw's record as it takes it: a far one's halvings and depth
   for the drawing that follows. */
void fx_far_record(uint16_t record);
/* While a far object draws: the halvings of its place (0 when none, and
   for every near object), and its true depth in place of the chip's
   halved one (`depth` as it is otherwise); for a model's detail and haze,
   so less a view's extra distance (fx_view_depth). */
int fx_far_shift(void);
uint16_t fx_far_depth(uint16_t depth);
int fx_far_drawing(void);
/* The frame program's objects (render/frame.c): the near list with every
   far object and parked tyre among it, in one order by depth. */
void fx_far_parked(void);
/* While a pass draws: the near record a slot holds (its $0AAA address), 0
   for a far record or a tyre; `record` as it is outside a pass. */
uint16_t fx_far_original(uint16_t record);
/* While a far object draws: the number of the far record the slot at `record` holds, else -1 */
int fx_far_record_number(uint16_t record);
/* An object's place from the eye in the world's axes, whole, for its
   corners made exactly (fx_face.c): a far slot's from its far record (32
   bits, never halved), a near one's from the main CPU's draw record it was
   uploaded from (g.frame_records, the slot's index, its model the slot's),
   while the pass draws (fx_far_parked); *in_view 1 when the record is
   placed in view space
   (its flags' bit 7: then `rel` is that place). 0 when not known (an
   object drawn outside the race's lists: the ground's survey, a menu's). */
int fx_far_exact_place(uint16_t record, double rel[3], int *in_view);
/* While the pass draws: the car (draw_record_car)
   the slot `record` holds belongs to, 0 none; *tyre whether it is one of
   its tyres. */
uint16_t fx_far_car(uint16_t record, int *tyre);
/* While the pass draws: the object (draw_record_object) the slot `record`
   holds, 0 none. */
uint16_t fx_far_object(uint16_t record);

#endif
