/*
 * fx_data.c: the Super FX logic's fixed data (fx_data.h), from its files into arrays.
 */
#include <string.h>

#include "data/fx_data.h"
#include "data/tables.h"

uint16_t fx_glyph_at[2][FX_GLYPHS];
const uint8_t *fx_notices[FX_NOTICES];
uint8_t fx_shade_one[FX_SHADE_LENGTH], fx_shade_two[FX_SHADE_LENGTH];
uint16_t fx_step_palette[256];
uint16_t fx_sine_words[257], fx_arctangents[256], fx_reciprocals[256];
uint16_t fx_depth_scales[FX_DEPTH_SCALES];
int8_t fx_spray[256][2];
uint8_t fx_particle_frames[32];
FxHazeShape fx_haze_shapes[FX_HAZE_STEPS];

/* the places the data itself names its parts by */
enum {
    NOTICES_ORIGIN = 0xD1CB, CREDITS_ORIGIN = 0x8364, HAZE_ORIGIN = 0xF92E,
    SHADES_ORIGIN = 0xA1C5, SHADE_ONE_AT = 0xA325, SHADE_TWO_AT = 0xA545
};

static DataTable NOTICES = DATA_TABLE("text/notices"), CREDITS = DATA_TABLE("text/credits"),
    GLYPHS_BIG = DATA_TABLE("text/glyphs_big"), GLYPHS_SMALL = DATA_TABLE("text/glyphs_small"),
    PLACES = DATA_TABLE("pictures/places"), HUD = DATA_TABLE("pictures/hud"),
    TEXTURES_06 = DATA_TABLE("textures/06"), TEXTURES_12 = DATA_TABLE("textures/12"),
    TEXTURES_13 = DATA_TABLE("textures/13"), SHADES = DATA_TABLE("shade/tables"),
    STEP_PALETTE = DATA_TABLE("course/00/day_colours"),
    SINE_WORDS = DATA_TABLE("math/sine_words"), ARCTANGENT = DATA_TABLE("math/arctangent"),
    RECIPROCAL = DATA_TABLE("math/reciprocal"), DEPTH_SCALE = DATA_TABLE("effects/depth_scale"),
    PARTICLE_FRAMES = DATA_TABLE("effects/particle_frames"), SPRAY = DATA_TABLE("effects/spray"),
    HAZE = DATA_TABLE("effects/haze");

/* the turn's byte sines the physics may have selected, table 0's first */
static DataTable turn_tables[] = {
    DATA_TABLE("race/sine"), DATA_TABLE("math/turn_sines_03"), DATA_TABLE("math/turn_sines_06"), DATA_TABLE("math/turn_sines_0a"),
    DATA_TABLE("math/turn_sines_0c"), DATA_TABLE("math/turn_sines_0e"), DATA_TABLE("math/turn_sines_0f"),
    DATA_TABLE("math/turn_sines_10"), DATA_TABLE("math/turn_sines_11"), DATA_TABLE("math/turn_sines_12"),
    DATA_TABLE("math/turn_sines_13"), DATA_TABLE("math/turn_sines_14"), DATA_TABLE("math/turn_sines_16")
};
static const uint8_t turn_numbers[] = {0x00, 0x03, 0x06, 0x0A, 0x0C, 0x0E, 0x0F, 0x10, 0x11, 0x12, 0x13, 0x14, 0x16};
#define TURN_TABLES (sizeof turn_numbers / sizeof turn_numbers[0])

static uint8_t sheet_none[FX_SHEET_SIZE], sheet_places[FX_SHEET_SIZE], sheet_hud[FX_SHEET_SIZE],
    sheet_06[FX_SHEET_SIZE], sheet_12[FX_SHEET_SIZE], sheet_13[FX_SHEET_SIZE];

static void copy_bytes(void *out, uint32_t size, const DataTable *t)
{
    memcpy(out, t->bytes, t->size < size ? t->size : size);
}

static void copy_words(uint16_t *out, uint32_t n, DataTable *t)
{
    uint32_t i;

    for (i = 0; i < n; i++)
        out[i] = data_word(t, 2 * i);
}

void fx_data_load(void)
{
    static DataTable *const tables[] = {
        &NOTICES, &CREDITS, &GLYPHS_BIG, &GLYPHS_SMALL, &PLACES, &HUD, &TEXTURES_06, &TEXTURES_12, &TEXTURES_13,
        &SHADES, &STEP_PALETTE, &SINE_WORDS, &ARCTANGENT, &RECIPROCAL, &DEPTH_SCALE, &PARTICLE_FRAMES, &SPRAY, &HAZE
    };
    unsigned i;

    DATA_TABLES_LOAD(tables);
    for (i = 0; i < TURN_TABLES; i++) {
        DataTable *t = &turn_tables[i];

        data_tables_load(&t, 1);
    }

    copy_words(fx_glyph_at[0], FX_GLYPHS, &GLYPHS_BIG);
    copy_words(fx_glyph_at[1], FX_GLYPHS, &GLYPHS_SMALL);
    for (i = 0; i < FX_NOTICES; i++) {
        uint16_t at = (uint16_t)(data_word(&NOTICES, 2 * i) - NOTICES_ORIGIN);

        fx_notices[i] = data_bytes(&NOTICES, at, 1);
    }
    copy_bytes(sheet_places, sizeof sheet_places, &PLACES);
    copy_bytes(sheet_hud, sizeof sheet_hud, &HUD);
    copy_bytes(sheet_06, sizeof sheet_06, &TEXTURES_06);
    copy_bytes(sheet_12, sizeof sheet_12, &TEXTURES_12);
    copy_bytes(sheet_13, sizeof sheet_13, &TEXTURES_13);
    for (i = 0; i < FX_SHADE_LENGTH; i++) {
        fx_shade_one[i] = data_byte(&SHADES, SHADE_ONE_AT - SHADES_ORIGIN + i);
        fx_shade_two[i] = data_byte(&SHADES, SHADE_TWO_AT - SHADES_ORIGIN + i);
    }
    copy_words(fx_step_palette, 256, &STEP_PALETTE);
    copy_words(fx_sine_words, 257, &SINE_WORDS);
    copy_words(fx_arctangents, 256, &ARCTANGENT);
    copy_words(fx_reciprocals, 256, &RECIPROCAL);
    copy_words(fx_depth_scales, FX_DEPTH_SCALES, &DEPTH_SCALE);
    copy_bytes(fx_particle_frames, sizeof fx_particle_frames, &PARTICLE_FRAMES);
    copy_bytes(fx_spray, sizeof fx_spray, &SPRAY);
    /* the haze's file starts with each step's two places in it: its columns (16 x 16) and its rows (16) */
    for (i = 0; i < FX_HAZE_STEPS; i++) {
        uint16_t cols = (uint16_t)(data_word(&HAZE, 4 * i) - HAZE_ORIGIN);
        uint16_t rows = (uint16_t)(data_word(&HAZE, 4 * i + 2) - HAZE_ORIGIN);

        fx_haze_shapes[i].cols = (const int8_t *)data_bytes(&HAZE, cols, 256);
        fx_haze_shapes[i].rows = (const int8_t *)data_bytes(&HAZE, rows, 16);
    }
}

const uint8_t *fx_sheet(uint8_t sheet)
{
    switch (sheet) {
    case FX_SHEET_PLACES: return sheet_places;
    case FX_SHEET_HUD: return sheet_hud;
    case 0x06: return sheet_06;
    case 0x12: return sheet_12;
    case 0x13: return sheet_13;
    default: return sheet_none;
    }
}

const uint8_t *fx_credit_string(uint16_t address)
{
    return address >= CREDITS_ORIGIN ? data_bytes(&CREDITS, (uint32_t)(address - CREDITS_ORIGIN), 1) : NULL;
}

uint8_t fx_shade_byte(uint16_t address) { return data_byte(&SHADES, (uint32_t)(uint16_t)(address - SHADES_ORIGIN)); }

const uint8_t *fx_turn_sines(uint8_t table)
{
    unsigned i;

    for (i = 0; i < TURN_TABLES; i++)
        if (turn_numbers[i] == table)
            return data_bytes(&turn_tables[i], 0, 320);
    return NULL;
}
