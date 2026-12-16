/* srfx.c: the game's data from the player's ROM, converted once, here, into
 * the files the game loads (data/, the formats of
 * native/stuntracefx/src/data/formats/). The converters are in convert/;
 * native/stuntracefx/tools/srfx_convert is the same ones on their own. */
#include "rb_int.h"
#include "convert/convert.h"

int rb_game_data(const uint8_t *rom, const char *res, char *err, size_t errlen)
{
    SrfxConvert c = {rom, RB_ROM_SIZE, res, err, errlen};

    return srfx_convert_all(&c);
}
