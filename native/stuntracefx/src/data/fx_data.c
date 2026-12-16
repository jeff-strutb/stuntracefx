/*
 * fx_data.c: the Super FX logic's fixed data (fx_data.h), used as its file has it.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "data/fx_data.h"

const uint16_t (*fx_glyph_at)[FX_GLYPHS];
const uint8_t *fx_notices[FX_NOTICES];
const uint8_t *fx_shade_one, *fx_shade_two;
const uint16_t *fx_step_palette, *fx_sine_words, *fx_arctangents, *fx_reciprocals, *fx_depth_scales;
const int8_t (*fx_spray)[2];
const uint8_t *fx_particle_frames;
FxHazeShape fx_haze_shapes[FX_HAZE_STEPS];

static DataTable DATA = DATA_TABLE("fx/data");
static const SrfxFxDataFile *file;

/* the banks whose turn sines the physics may have selected, in the file's order */
static const uint8_t turn_numbers[FX_TURN_TABLES] = {
    0x00, 0x03, 0x06, 0x0A, 0x0C, 0x0E, 0x0F, 0x10, 0x11, 0x12, 0x13, 0x14, 0x16
};

const void *fx_file_load(DataTable *t, const char *magic, size_t size)
{
    const SrfxFileHeader *h;

    data_tables_load(&t, 1);
    h = (const SrfxFileHeader *)t->bytes;
    if (t->size < size || t->size < sizeof *h || memcmp(h->magic, magic, 4) || h->version != SRFX_FX_VERSION
        || h->size != t->size) {
        fprintf(stderr, "Stunt Race FX: data/%s is not this game's. Build the game again with Stunt Race FX Builder.\n",
                t->name);
        exit(1);
    }
    return t->bytes;
}

void fx_data_load(void)
{
    int i;

    file = fx_file_load(&DATA, "FXDT", sizeof *file);
    fx_glyph_at = file->glyph_at;
    fx_shade_one = file->shade_one;
    fx_shade_two = file->shade_two;
    fx_step_palette = file->step_palette;
    fx_sine_words = file->sine_words;
    fx_arctangents = file->arctangents;
    fx_reciprocals = file->reciprocals;
    fx_depth_scales = file->depth_scales;
    fx_spray = file->spray;
    fx_particle_frames = file->particle_frames;
    for (i = 0; i < FX_NOTICES; i++)
        fx_notices[i] = file->notices + file->notice_at[i];
    for (i = 0; i < FX_HAZE_STEPS; i++) {
        fx_haze_shapes[i].cols = (const int8_t *)file->haze + file->haze_cols[i];
        fx_haze_shapes[i].rows = (const int8_t *)file->haze + file->haze_rows[i];
    }
}

const uint8_t *fx_sheet(uint8_t sheet)
{
    static const uint8_t none[FX_SHEET_SIZE];

    switch (sheet) {
    case FX_SHEET_PLACES: return file->sheet[FX_STORED_PLACES];
    case FX_SHEET_HUD: return file->sheet[FX_STORED_HUD];
    case 0x06: return file->sheet[FX_STORED_06];
    case 0x12: return file->sheet[FX_STORED_12];
    case 0x13: return file->sheet[FX_STORED_13];
    default: return none;
    }
}

const uint8_t *fx_credit_string(uint16_t address)
{
    unsigned at = (unsigned)address - FX_CREDITS_ORIGIN;

    return address >= FX_CREDITS_ORIGIN && at < FX_CREDIT_BYTES ? file->credits + at : NULL;
}

uint8_t fx_shade_byte(uint16_t address)
{
    uint16_t at = (uint16_t)(address - FX_SHADES_ORIGIN);

    return at < FX_SHADE_BYTES ? file->shades[at] : 0;
}

const uint8_t *fx_turn_sines(uint8_t table)
{
    for (int i = 0; i < FX_TURN_TABLES; i++)
        if (turn_numbers[i] == table)
            return file->turn_sines[i];
    return NULL;
}
