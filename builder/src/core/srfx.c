/* srfx.c: the game's data from the player's ROM, exactly as
 * native/stuntracefx/tools/extract_assets.py writes it: cart.dat, the image of
 * the cartridge the game loads at start-up (native/stuntracefx/src/data/
 * cart.c), and the game's named tables and pictures (data/<name>: data/
 * tables.c), each a range of that image (native/stuntracefx/tools/
 * data_assets.csv).
 *
 * Each range of the ROM the game reads at its own place, 0 everywhere else
 * (where the original's code was): the ranges are the game's own list
 * (native/stuntracefx/tools/assets.csv), written into the builder's build as
 * cart_table.h by builder/build.sh, so they and the payload's game always
 * agree. */
#include <stdlib.h>
#include <string.h>
#include "rb_int.h"
#include "cart_table.h"

uint8_t *rb_cart(const uint8_t *rom, size_t *n, char *err, size_t errlen)
{
    uint8_t *img = calloc(1, RB_ROM_SIZE);
    int i;

    if (!img) {
        rb_err(err, errlen, "out of memory");
        return NULL;
    }
    for (i = 0; i < SRFX_CART_RANGES; i++) {
        uint32_t start = k_srfx_cart[i][0], end = k_srfx_cart[i][1];

        if (start > end || end > RB_ROM_SIZE) {
            free(img);
            rb_err(err, errlen, "the builder's data table does not fit the ROM");
            return NULL;
        }
        memcpy(img + start, rom + start, end - start);
    }
    *n = RB_ROM_SIZE;
    return img;
}

int rb_data_files(const uint8_t *img, const char *res, char *err, size_t errlen)
{
    char path[2048], dir[2048];
    int i;

    for (i = 0; i < SRFX_DATA_FILES; i++) {
        uint32_t start = k_srfx_data[i].start, end = k_srfx_data[i].end;
        char *p;

        if (start >= end || end > RB_ROM_SIZE) {
            rb_err(err, errlen, "the builder's data table does not fit the ROM");
            return 0;
        }
        rb_join(dir, sizeof dir, res, "data");
        rb_join(path, sizeof path, dir, k_srfx_data[i].name);
        for (p = path + strlen(dir); *p; p++)
            if (*p == '/')
                *p = RB_SEP;
        rb_dirname(dir, sizeof dir, path);
        if (!rb_mkdirs(dir) || !rb_write_file(path, img + start, end - start)) {
            rb_err(err, errlen, "cannot write %s", path);
            return 0;
        }
    }
    return 1;
}
