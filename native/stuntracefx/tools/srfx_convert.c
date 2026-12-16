/*
 * srfx_convert ROM OUTDIR: the game's data from the player's own copy of the
 * cartridge, for working from the source: checks the ROM (a copier's 512-byte
 * header is dropped), then writes OUTDIR/data/, converted by the builder's own
 * converters (builder/src/core/convert/).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "convert.h"

enum { ROM_SIZE = 0x100000, COPIER_HEADER = 0x200 };

/* the dump the converters read: Stunt Race FX (USA) (Rev 1) */
static const char ROM_SHA1[] = "781e376ff453a83c7bcf72339abe6b842efd9c86";

static uint32_t rol(uint32_t v, int n) { return v << n | v >> (32 - n); }

static void sha1_block(uint32_t h[5], const uint8_t *p)
{
    uint32_t w[80], a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];
    int i;

    for (i = 0; i < 16; i++)
        w[i] = (uint32_t)p[4 * i] << 24 | (uint32_t)p[4 * i + 1] << 16 | (uint32_t)p[4 * i + 2] << 8 | p[4 * i + 3];
    for (; i < 80; i++)
        w[i] = rol(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
    for (i = 0; i < 80; i++) {
        uint32_t f = i < 20 ? (b & c) | (~b & d) : i < 40 ? b ^ c ^ d : i < 60 ? (b & c) | (b & d) | (c & d) : b ^ c ^ d;
        uint32_t k = i < 20 ? 0x5A827999u : i < 40 ? 0x6ED9EBA1u : i < 60 ? 0x8F1BBCDCu : 0xCA62C1D6u;
        uint32_t t = rol(a, 5) + f + e + k + w[i];

        e = d;
        d = c;
        c = rol(b, 30);
        b = a;
        a = t;
    }
    h[0] += a;
    h[1] += b;
    h[2] += c;
    h[3] += d;
    h[4] += e;
}

/* the SHA-1 of the ROM, a whole number of blocks, as hex */
static void rom_sha1(const uint8_t *rom, char hex[41])
{
    uint32_t h[5] = {0x67452301u, 0xEFCDAB89u, 0x98BADCFEu, 0x10325476u, 0xC3D2E1F0u};
    uint8_t last[64] = {0x80};
    uint64_t bits = (uint64_t)ROM_SIZE * 8;
    int i;

    for (i = 0; i < ROM_SIZE; i += 64)
        sha1_block(h, rom + i);
    for (i = 0; i < 8; i++)
        last[56 + i] = (uint8_t)(bits >> (56 - 8 * i));
    sha1_block(h, last);
    for (i = 0; i < 5; i++)
        snprintf(hex + 8 * i, 9, "%08x", (unsigned)h[i]);
}

int main(int argc, char **argv)
{
    static uint8_t file[ROM_SIZE + COPIER_HEADER + 1];
    char err[2200] = "", sha1[41];
    const uint8_t *rom = file;
    SrfxConvert c;
    FILE *f;
    size_t n;

    if (argc != 3) {
        fprintf(stderr, "usage: srfx_convert ROM OUTDIR\n");
        return 2;
    }
    if (!(f = fopen(argv[1], "rb"))) {
        fprintf(stderr, "srfx_convert: cannot read %s\n", argv[1]);
        return 1;
    }
    n = fread(file, 1, sizeof file, f);
    fclose(f);
    if (n == ROM_SIZE + COPIER_HEADER) {
        rom += COPIER_HEADER;
        n = ROM_SIZE;
    }
    if (n == ROM_SIZE)
        rom_sha1(rom, sha1);
    if (n != ROM_SIZE || strcmp(sha1, ROM_SHA1)) {
        fprintf(stderr, "srfx_convert: this is not the expected Stunt Race FX (USA) (Rev 1) cartridge\n");
        return 1;
    }
    c = (SrfxConvert){rom, ROM_SIZE, argv[2], err, sizeof err};
    if (!srfx_convert_all(&c)) {
        fprintf(stderr, "srfx_convert: %s\n", err);
        return 1;
    }
    return 0;
}
