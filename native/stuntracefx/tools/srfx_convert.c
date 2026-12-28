/*
 * srfx_convert ROM [OUT]: the game's data from the player's own copy of the cartridge, by the game's own converters
 * (native/setup/convert/), for working from the source: writes it to OUT, and prints native/setup/convert/data_md5.h,
 * by which the game knows its data. A change of the converters changes that file:
 *
 *   build/srfx_convert ROM > native/setup/convert/data_md5.h
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "convert.h"
#include "setup.h"

enum { ROM_SIZE = 0x100000, COPIER_HEADER = 0x200 };

static void md5(const void *p, size_t n, char hex[33])
{
    setup_md5 m;
    uint8_t d[16];

    setup_md5_init(&m);
    setup_md5_update(&m, p, n);
    setup_md5_final(&m, d);
    setup_md5_hex(d, hex);
}

int main(int argc, char **argv)
{
    char err[1024] = "", hex[33] = "";
    uint8_t *rom;
    size_t n = 0;
    SrfxConvert c = { .rom_size = ROM_SIZE, .err = err, .errlen = sizeof err };

    if (argc != 2 && argc != 3) {
        fprintf(stderr, "usage: srfx_convert ROM [OUT]\n");
        return 2;
    }
    if (!(rom = setup_read_file(argv[1], &n))) {
        fprintf(stderr, "srfx_convert: cannot read %s\n", argv[1]);
        return 1;
    }
    c.rom = rom + (n == ROM_SIZE + COPIER_HEADER ? COPIER_HEADER : 0);
    if (n == ROM_SIZE || c.rom != rom)
        md5(c.rom, ROM_SIZE, hex);
    if (strcmp(hex, SETUP_ROM_MD5)) {
        fprintf(stderr, "srfx_convert: this is not " SETUP_ROM_NAME "\n");
        return 1;
    }
    if (!srfx_convert_all(&c)) {
        fprintf(stderr, "srfx_convert: %s\n", err);
        return 1;
    }
    if (argc == 3 && !setup_write_file(argv[2], c.pack, c.pack_size)) {
        fprintf(stderr, "srfx_convert: cannot write %s\n", argv[2]);
        return 1;
    }
    md5(c.pack, c.pack_size, hex);
    printf("/* data_md5.h: the converted data this version of the game plays from (setup.h), as tools/srfx_convert prints it */\n"
           "#define SRFX_DATA_MD5 \"%s\"\n#define SRFX_DATA_SIZE %zuu\n", hex, c.pack_size);
    free(c.pack);
    free(rom);
    return 0;
}
