/*
 * fx_rt.h: what the Super FX logic reads and writes: its RAM, the cartridge
 * through a cursor, and the plot state its drawing routines set.
 */
#ifndef STUNTRACEFX_FX_RT_H
#define STUNTRACEFX_FX_RT_H

#include <stdint.h>

#include "data/cart.h"
#include "nshvc/nshvc.h"

extern uint8_t fx_ram[0x20000];

typedef struct {
    uint8_t rombr, romdr, colr, por, scmr;
} FxState;

extern FxState fxs;

static inline uint16_t fx_ldw(uint16_t a)
{
    return (uint16_t)(fx_ram[a] | fx_ram[(uint16_t)(a ^ 1)] << 8);
}

static inline uint8_t fx_ldb(uint16_t a)
{
    return fx_ram[a];
}

static inline void fx_stw(uint16_t a, uint16_t v)
{
    fx_ram[a] = (uint8_t)v;
    fx_ram[(uint16_t)(a ^ 1)] = (uint8_t)(v >> 8);
}

static inline void fx_stb(uint16_t a, uint8_t v)
{
    fx_ram[a] = v;
}

static inline uint8_t fx_rom_read(uint8_t bank, uint16_t a)
{
    if (bank >= 0x70)
        return fx_ram[(uint32_t)(bank & 1) << 16 | a];
    return cart[(bank < 0x40 ? (uint32_t)bank << 15 | (a & 0x7FFFu) : (uint32_t)(bank - 0x40) << 16 | a) & (CART_SIZE - 1)];
}

/* A table read by name (fx_tables.h) leaves the cursor where it was, not on the table's last byte as the chip did:
   a check build marks the cursor passed there and asserts that no GETB reads it before it is set again. */
#ifdef FX_CHECK_ROM
extern int fx_cursor_passed;
void fx_cursor_stale(void);             /* says so and stops */
#define FX_CURSOR_PASSED() (fx_cursor_passed = 1)
#define FX_CURSOR_SET() (fx_cursor_passed = 0)
#define FX_CURSOR_READ() (fx_cursor_passed ? fx_cursor_stale() : (void)0)
#else
#define FX_CURSOR_PASSED() ((void)0)
#define FX_CURSOR_SET() ((void)0)
#define FX_CURSOR_READ() ((void)0)
#endif

/* R14: the ROM cursor; each write fetches its byte. */
static inline void fx_r14(uint16_t v) { FX_CURSOR_SET(); fxs.romdr = fx_rom_read(fxs.rombr, v); }
static inline uint8_t fx_getb(void) { FX_CURSOR_READ(); return fxs.romdr; }
static inline uint16_t fx_getbs(void) { FX_CURSOR_READ(); return (uint16_t)(int16_t)(int8_t)fxs.romdr; }
static inline uint16_t fx_getbh(uint16_t a) { FX_CURSOR_READ(); return (uint16_t)(fxs.romdr << 8 | (a & 0xFF)); }
/* A word of the chip's bus (a ROM bank, or RAM in banks $70/$71) read straight, the cursor not moved */
static inline uint16_t fx_rom_word_in(uint8_t bank, uint16_t a)
{
    return (uint16_t)(fx_rom_read(bank, a) | fx_rom_read(bank, (uint16_t)(a + 1)) << 8);
}

/* A read through the cursor by its address: the cursor set there and its byte taken, as the chip's R14 write and
   GETB (GETBS signed, GETBH into a word's high byte) */
static inline uint8_t fx_rom_byte(uint16_t a) { fx_r14(a); return fx_getb(); }
static inline uint16_t fx_rom_sbyte(uint16_t a) { fx_r14(a); return fx_getbs(); }
static inline uint16_t fx_rom_high(uint16_t a, uint16_t low) { fx_r14(a); return fx_getbh(low); }
/* a little-endian word: its low byte at a, its high byte at a + 1, where the cursor is left */
static inline uint16_t fx_rom_word(uint16_t a)
{
    uint8_t low = fx_rom_byte(a);
    return (uint16_t)(low | fx_rom_byte((uint16_t)(a + 1)) << 8);
}
static inline void fx_romb(uint16_t a) { fxs.rombr = (uint8_t)(a & 0x7F); }

/* The R10 stack: the chip kept it in its RAM from $0240 up; here it is words of its own, reached by the same stack
   pointer (still the RAM place the chip's R10 would hold, which the model and clip code keep and put back). Nothing
   reads it but these. */
extern uint16_t fx_stack_words[0x8000];
static inline uint16_t *fx_stack_at(uint16_t sp) { return &fx_stack_words[(uint16_t)(sp - 0x0240) >> 1]; }
static inline void fx_push(uint16_t *sp, uint16_t v) { *fx_stack_at(*sp) = v; *sp = (uint16_t)(*sp + 2); }
static inline uint16_t fx_pull(uint16_t *sp) { *sp = (uint16_t)(*sp - 2); return *fx_stack_at(*sp); }
static inline void fx_spill(uint16_t *sp) { fx_push(sp, 0); }
static inline void fx_unspill(uint16_t *sp) { (void)fx_pull(sp); }

static inline void fx_color(uint8_t v)
{
    if (fxs.por & 0x04)
        fxs.colr = (uint8_t)((fxs.colr & 0xF0) | v >> 4);
    else if (fxs.por & 0x08)
        fxs.colr = (uint8_t)((fxs.colr & 0xF0) | (v & 0x0F));
    else
        fxs.colr = v;
}

static inline void fx_cmode(uint16_t a) { fxs.por = (uint8_t)(a & 0x1F); }

/* The drawing the Super FX does: going over to draw lists (fx/fx_draw.c). */
void fx_list_begin(void);
void fx_list_end(void);
void fx_op_clear(void);
#ifdef FX_COUNT_PLOTS
void fx_plot_counted(const char *where);
#define fx_plot(x, y) fx_plot_counted(__func__)
#else
void fx_plot(uint8_t x, uint8_t y);
#endif
uint8_t fx_rpix(uint8_t x, uint8_t y);
uint16_t fx_sprite_shrink(uint16_t size, uint16_t c8, uint16_t step, uint16_t left, uint16_t top, uint16_t bank, uint16_t base, uint16_t mask);
uint16_t fx_sprite_magnify(uint16_t c8, uint16_t step, uint16_t left, uint16_t top, uint16_t bank, uint16_t base, uint16_t mask);
void fx_flat_row(uint16_t x, uint16_t y, uint16_t n);
void fx_bitmap_row(uint16_t x, uint16_t y, uint16_t n, uint16_t palette, uint16_t base);
/* The HUD's glyph rows by value (fx/render/hud.c): fx_bitmap_row's and
   fx_scaled_row's with the ROM bank, the glyphs' start and the four colours
   given, not read from the chip's state and RAM. */
void fx_glyph_row(uint16_t x, uint16_t y, uint16_t n, uint8_t bank, uint16_t base, const uint8_t colours[4]);
void fx_glyph_scaled_row(uint16_t x, uint16_t y, uint16_t n, uint16_t tu, uint16_t du, uint8_t bank, uint16_t start, uint16_t base, const uint8_t colours[4]);
void fx_scaled_row_start(void);
void fx_scaled_row(uint16_t x, uint16_t y, uint16_t n, uint16_t tu, uint16_t du, uint16_t base, uint16_t palette);
void fx_noise_row(uint16_t x, uint16_t y, uint16_t n, uint16_t seed);
void fx_row_open(uint8_t kind, uint16_t x, uint16_t y, uint16_t tu, uint16_t du, uint16_t tv, uint16_t base, uint16_t dv);
void fx_row_close(uint16_t x);
void fx_draw_flush(void);

/* The race's shapes in floats (fx/fx_face.c): what the frame program
   projects, noted as it goes. A model point's view-space sum with its
   projected record's address; a face's points with their texels (between
   fx_face_begin and fx_face_end, fx_face.h); a scaled sprite's place. */
void fx_face_point(uint16_t record, uint16_t x, uint16_t y, uint16_t z);
/* The corners made exactly (fx_face.c; docs/stuntracefx/native/DEPTH.md):
   the object FxObjectsDraw takes (its draw record's address in the chip's
   RAM); the model's turn once FxModelDraw has its angles and flags; each
   model point as its point command reads it, at its place in the list from
   $0340, in the model's own axes (its bytes times the model's scale, or its
   words). */
void fx_face_object(uint16_t record);
void fx_face_model(uint16_t flags);
void fx_face_source(uint16_t at, int32_t x, int32_t y, int32_t z);
/* FxModelFacing's flag byte for the triangle of the projected records at
   a, b, c ($04E4 + 6i): bit 7, whether it faces away, from its points in
   view space in floats (the sign of A . (B x C), which is the chip's cross
   product of the projected points with its behind-the-eye correction,
   without the rounding to whole pixels that flips it for small or distant
   faces); the chip's byte as it is when a point is not known. */
uint8_t fx_face_facing(uint16_t a, uint16_t b, uint16_t c, uint8_t chip);
void fx_face_vertex(uint8_t point, uint8_t u, uint8_t v);
/* How FxModelMaterial chose the colour of the face it is about to queue,
   for the Enhanced two players' colours: 0 its own index, 1 lit (`index`
   the shade row's place in the light table `table`; `light` the light's
   sum before the chip's shifts, its level 1024ths), 2 from the distance
   table (`index` the place in it). */
void fx_face_material(int kind, uint16_t index, uint16_t table, uint16_t light);
void fx_sprite_place(uint16_t x, uint16_t y, uint16_t depth, uint16_t size, uint16_t centre_x, uint16_t centre_y, uint16_t screen_size);
/* The frame program's drawing is the picture's 3D (0); what is drawn after
   it, the HUD's (1). */
void fx_draw_part(int hud);
/* In a picture between steps (fx/fx_tween.c), the 256ths of the angle
   bytes of the object whose draw record is at `record`: chosen as
   FxObjectsDraw takes the record, read as the model's matrix is made (0
   pitch, 1 heading, 2 roll). 0 outside such a picture. */
void fx_angle_record(uint16_t record);
uint8_t fx_angle_fraction(int axis);
/* Solid shapes in sprites' places (fx/fx_solid.c): the object's shape as
   FxObjectsDraw takes it; FxObjectSprite past its depth test; its colour
   and plot mode; and its return. */
void fx_solid_object(uint16_t shape, uint16_t record);
void fx_solid_begin(void);
/* Whether the object FxObjectsDraw took (fx_solid_object) is a tree drawn
   in 3D in this picture: its sprite's depth test does not leave it out. */
int fx_solid_tree_now(void);
void fx_solid_colour(uint8_t colr, uint8_t por);
void fx_solid_end(void);
/* The land's forest (fx_ground.c): copies of the course's own tree, once
   the race has drawn one, trunk and canopy together (one player's
   pictures). Its shape in the world (FxForestShape). A picture's forest:
   its view (the picture's pixels, the land's depths) and the view's
   rectangle in them, each tree by its trunk's foot in the world and its
   size (k times the course's tree's), then drawn as instanced meshes, a
   mesh for each part at each detail level. */
typedef struct {
    float half;                 /* the canopy's half width */
    float height;               /* from the trunk's foot to the canopy's top */
    float trunk_half;           /* the trunk's half width */
    float canopy_rise;          /* the canopy's middle over the trunk's foot */
    float canopy_half_height;   /* the canopy's half height */
} FxForestShape;
int fx_solid_forest_ready(void);
void fx_solid_forest_shape(FxForestShape *shape);
void fx_solid_forest_begin(const nshvc_view *view, float left, float right, float top, float bottom);
void fx_solid_forest_add(const double foot[3], float k);
void fx_solid_forest_end(void);

#endif
