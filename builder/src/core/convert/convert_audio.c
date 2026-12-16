/*
 * convert_audio.c: the sound's data from the ROM into the game's files under
 * data/audio/ (data/formats/audio.h): the samples, stored as BRR (blocks of
 * sixteen 4-bit values with a shift and a predictor), decoded to 16-bit PCM;
 * the effects' noise made; instruments, notes and tables laid out as the game
 * reads them; the packed songs unpacked.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "convert.h"
#include "data/formats/audio.h"

typedef struct {
    uint32_t start, end;        /* in the ROM */
} Range;

static int fail(SrfxConvert *c, const char *what)
{
    snprintf(c->err, c->errlen, "the sound's data: %s", what);
    return 0;
}

static const uint8_t *rom_at(SrfxConvert *c, Range r)
{
    if (r.start >= r.end || r.end > c->rom_size) {
        fail(c, "the ROM is too short");
        return NULL;
    }
    return c->rom + r.start;
}

static uint16_t word_at(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }

/* A file of `magic`: its header, then `n` bytes of `body`. */
static int file_write(SrfxConvert *c, const char *name, const char *magic, uint32_t count, const void *body, size_t n)
{
    SrfxFileHeader h;
    uint8_t *bytes = malloc(sizeof h + n);
    int ok;

    if (!bytes)
        return fail(c, "out of memory");
    memcpy(h.magic, magic, 4);
    h.version = SRFX_AUDIO_VERSION;
    h.count = count;
    h.size = (uint32_t)(sizeof h + n);
    memcpy(bytes, &h, sizeof h);
    memcpy(bytes + sizeof h, body, n);
    ok = srfx_write(c, name, bytes, sizeof h + n);
    free(bytes);
    return ok;
}

/* ---- samples ---- */

typedef struct {
    int16_t *values;            /* a guard, `length` values, three guards; NULL: none */
    uint32_t length, loop;
} Pcm;

#define SET_SLOTS 256

/* One block's sixteen values, from the two before it (`hist`, the latest
   last), each 15 bits as the data's predictors work, kept in hist. */
static void block_decode(const uint8_t *b, int *hist, int16_t *out)
{
    int shift = b[0] >> 4, filter = (b[0] >> 2) & 3, i;

    for (i = 0; i < 16; i++) {
        int nib = (int8_t)((i & 1 ? b[1 + i / 2] << 4 : b[1 + i / 2]) & 0xF0) >> 4;
        int old = hist[1], older = hist[0], s;

        s = shift <= 12 ? (nib * (1 << shift)) >> 1 : (nib >> 3) * 2048;
        switch (filter) {
        case 1: s += old + ((-old) >> 4); break;
        case 2: s += 2 * old + ((-old * 3) >> 5) - older + (older >> 4); break;
        case 3: s += 2 * old + ((-old * 13) >> 6) - older + ((older * 3) >> 4); break;
        }
        s = s < -32768 ? -32768 : s > 32767 ? 32767 : s;
        s = (int16_t)(s << 1) >> 1;
        hist[0] = old;
        hist[1] = s;
        out[i] = (int16_t)(s * 2);
    }
}

/* The sample whose blocks start at `brr` (up to `room` bytes: the blocks run
   to the one marked last), with its loop `loop_offset` bytes in; none if no
   whole block fits. 0: out of memory. */
static int sample_decode(const uint8_t *brr, uint32_t room, uint32_t loop_offset, Pcm *out)
{
    uint32_t blocks = 0, loop_block, first, length, i;
    int hist[2] = { 0, 0 }, looping;
    int16_t *pcm;

    memset(out, 0, sizeof *out);
    while ((blocks + 1) * 9 <= room) {
        blocks++;
        if (brr[(blocks - 1) * 9] & 1)
            break;
    }
    if (!blocks)
        return 1;
    looping = (brr[(blocks - 1) * 9] & 3) == 3;
    loop_block = loop_offset / 9;
    if (loop_block >= blocks)
        loop_block = 0;
    first = blocks * 16;
    length = first + (looping ? (blocks - loop_block) * 16 : 0);
    out->values = calloc(length + 4, sizeof *out->values);
    if (!out->values)
        return 0;
    pcm = out->values + 1;
    for (i = 0; i < blocks; i++)
        block_decode(brr + i * 9, hist, pcm + i * 16);
    /* the loop once more, from where the first pass left the predictor: what
       every pass after the first plays */
    if (looping)
        for (i = loop_block; i < blocks; i++)
            block_decode(brr + i * 9, hist, pcm + first + (i - loop_block) * 16);
    for (i = 0; i < 3; i++)
        pcm[length + i] = looping ? pcm[first + i] : 0;
    out->length = length;
    out->loop = looping ? first : length;
    return 1;
}

/* Writes a set of `count` slots and frees its samples. */
static int set_write(SrfxConvert *c, const char *name, Pcm *set, uint32_t count)
{
    size_t table = count * sizeof(SrfxSample), size = table, at = table;
    uint8_t *body;
    uint32_t i;
    int ok = 0;

    for (i = 0; i < count; i++)
        if (set[i].values)
            size += ((size_t)set[i].length + 4) * sizeof(int16_t);
    body = calloc(1, size);
    if (!body) {
        fail(c, "out of memory");
    } else {
        for (i = 0; i < count; i++) {
            SrfxSample e = { 0, 0, 0, SRFX_SAMPLE_HZ };
            size_t n = ((size_t)set[i].length + 4) * sizeof(int16_t);

            if (set[i].values) {
                e.pcm = (uint32_t)(sizeof(SrfxFileHeader) + at + sizeof(int16_t));
                e.length = set[i].length;
                e.loop = set[i].loop;
                memcpy(body + at, set[i].values, n);
                at += n;
            }
            memcpy(body + i * sizeof e, &e, sizeof e);
        }
        ok = file_write(c, name, SRFX_AUDIO_SAMPLES, count, body, size);
        free(body);
    }
    for (i = 0; i < count; i++)
        free(set[i].values);
    return ok;
}

/* A set as the ROM has it: a directory of 4 bytes a sample (the words where it
   starts and where it loops, `start` being the number of the first byte of the
   blocks), and the blocks. */
typedef struct {
    const char *name;
    Range directory, blocks;
    uint16_t start;
} SampleSet;

static const SampleSet sample_sets[] = {
    {"audio/samples/base",      {0x0CF461, 0x0CF4B1}, {0x0CF4B5, 0x0D5B35}, 0x4000},
    {"audio/samples/effects_a", {0x0D8652, 0x0D8662}, {0x0D8666, 0x0D9B96}, 0xA680},
    {"audio/samples/effects_b", {0x0D9BE2, 0x0D9C02}, {0x0D9C06, 0x0DA686}, 0xA680},
    {"audio/samples/effects_c", {0x0DA6D8, 0x0DA6F8}, {0x0DA6FC, 0x0DB89C}, 0xA680},
    {"audio/samples/effects_d", {0x0DB8E8, 0x0DB908}, {0x0DB90C, 0x0DCF2C}, 0xA680},
    {"audio/samples/extra_a",   {0x0DCF34, 0x0DCF44}, {0x0DCF48, 0x0DD5F8}, 0xCCD0},
    {"audio/samples/extra_b",   {0x0DD600, 0x0DD610}, {0x0DD614, 0x0DDCD4}, 0xCCD0},
    {"audio/samples/extra_c",   {0x0DDE58, 0x0DDE68}, {0x0DDE6C, 0x0DE20C}, 0xCCD0},
    {"audio/samples/extra_d",   {0x0DE214, 0x0DE224}, {0x0DE228, 0x0DE878}, 0xCCD0},
    {"audio/samples/car0",      {0x0C9A9C, 0x0C9AAC}, {0x0C9AB0, 0x0CA7E0}, 0xD390},
    {"audio/samples/car1",      {0x0C8004, 0x0C8014}, {0x0C8018, 0x0C8D48}, 0xD390},
    {"audio/samples/car2",      {0x0C8D50, 0x0C8D60}, {0x0C8D64, 0x0C9A94}, 0xD390},
    {"audio/samples/car3",      {0x0CA7E8, 0x0CA7F8}, {0x0CA7FC, 0x0CB52C}, 0xD390},
    {"audio/samples/car4",      {0x0CB534, 0x0CB544}, {0x0CB548, 0x0CC278}, 0xD390},
    {"audio/samples/music2_a",  {0x0D5B3D, 0x0D5B4D}, {0x0D5B51, 0x0D6881}, 0xE0C0},
    {"audio/samples/music2_b",  {0x0D6889, 0x0D6899}, {0x0D689D, 0x0D708D}, 0xE0C0},
};

static int sample_set_convert(SrfxConvert *c, const SampleSet *s)
{
    const uint8_t *directory = rom_at(c, s->directory), *blocks = rom_at(c, s->blocks);
    uint32_t size = s->blocks.end - s->blocks.start;
    uint32_t count = (s->directory.end - s->directory.start) / 4, i;
    Pcm set[SET_SLOTS];

    if (!directory || !blocks)
        return 0;
    if (count > SET_SLOTS)
        count = SET_SLOTS;
    memset(set, 0, sizeof set);
    for (i = 0; i < count; i++) {
        uint16_t from = word_at(directory + i * 4), loop = word_at(directory + i * 4 + 2);
        uint32_t at = (uint32_t)(from - s->start);

        /* an entry outside the set's blocks is an unused one */
        if (from >= s->start && at < size &&
            !sample_decode(blocks + at, size - at, loop >= from ? (uint32_t)(loop - from) : 0, &set[i])) {
            while (i)
                free(set[--i].values);
            return fail(c, "out of memory");
        }
    }
    return set_write(c, s->name, set, count);
}

/* ---- the effects' noise ---- */

/*
 * The original's source $23 is 28 blocks at $FF00 that the driver rewrites
 * with its noise generator while they play. Samples here do not change once
 * made, so each header the sound effects ask for ($FD) gets one long noise
 * made once, from the same generator and the same masks, at the original's
 * four steps a block. A header without the loop flag keeps the 28 blocks, so
 * that the voice stops when the original's would. One period of the
 * generator (32,767 steps, about 8,192 blocks).
 */
#define NOISE_LONG_BLOCKS 8192
#define NOISE_SHORT_BLOCKS 28

static int noise_make(uint8_t header, Pcm *out)
{
    static uint8_t blocks_data[NOISE_LONG_BLOCKS * 9];
    uint32_t blocks = (header & 2) ? NOISE_LONG_BLOCKS : NOISE_SHORT_BLOCKS;
    uint32_t b, at = 0;
    uint16_t lfsr = (uint16_t)(header << 8 | 1);
    int step;

    for (b = 0; b < blocks; b++) {
        blocks_data[at++] = b + 1 == blocks ? (uint8_t)(header | 1) : header;
        for (step = 0; step < 4; step++) {
            uint8_t hi = (uint8_t)(lfsr >> 8), lo = (uint8_t)lfsr;
            uint8_t in = (uint8_t)(((hi >> 6) ^ (hi >> 5)) & 1);

            lfsr = (uint16_t)((uint16_t)(hi << 1 | lo >> 7) << 8 | (uint8_t)(lo << 1 | in));
            blocks_data[at++] = (uint8_t)(((lfsr >> 8) & 0xD0) | 0x11);
            blocks_data[at++] = (uint8_t)((lfsr & 0xFF) | 0x11);
        }
    }
    return sample_decode(blocks_data, at, 0, out);
}

/* The headers a sequence's sound effects use: each script sets sample $23 and
   then its header. */
static int noise_find(const uint8_t *bytes, uint32_t size, Pcm *noise)
{
    uint32_t i;

    for (i = 0; i + 3 < size; i++)
        if (bytes[i] == 0xE3 && bytes[i + 1] == 0x23 && bytes[i + 2] == 0xFD) {
            uint8_t header = (uint8_t)(bytes[i + 3] & 0xFE);

            if (!noise[header >> 1].values && !noise_make(header, &noise[header >> 1]))
                return 0;
        }
    return 1;
}

/* ---- sequences ---- */

/* The packed form, read backward from its end: its size, then a stream of
   bits; output is written from its end down as runs of literal bytes and
   copies from higher up. */
typedef struct {
    const uint8_t *data;        /* the pack's bytes, read from `at` down */
    uint32_t at;                /* the byte after the next to read */
    uint32_t buf;
} Bits;

static uint8_t back_byte(Bits *s)
{
    return s->at ? s->data[--s->at] : 0;
}

static uint16_t back_word(Bits *s)
{
    uint8_t lo = back_byte(s), hi = back_byte(s);

    return (uint16_t)(lo | hi << 8);
}

static unsigned take_bit(Bits *s)
{
    unsigned b = s->buf & 1;

    s->buf >>= 1;
    if (!s->buf) {              /* that was the marker: refill */
        uint32_t w3 = back_word(s), w2 = back_word(s);
        uint32_t next = w2 << 16 | w3;

        b = next & 1;
        s->buf = 0x80000000u | next >> 1;
    }
    return b;
}

static uint32_t take(Bits *s, unsigned n)
{
    uint32_t v = 0;
    unsigned i;

    for (i = 0; i < n; i++)
        v = v << 1 | take_bit(s);
    return v;
}

/* Unpacks the `n` bytes at `pack` into `out`; returns the size, 0 if it does
   not fit or the pack is wrong. */
static uint32_t unpack(const uint8_t *pack, uint32_t n_pack, uint8_t *out, uint32_t room)
{
    Bits s = { pack, n_pack, 0 };
    uint32_t size, left, w3, w2;

    size = back_word(&s);
    left = size;
    (void)back_word(&s);
    w3 = back_word(&s);
    w2 = back_word(&s);
    s.buf = w2 << 16 | w3;
    if (!size || size > room)
        return 0;
    for (;;) {
        uint32_t n = take(&s, 3), i, kind, length, width, offset;

        if (n == 7) {
            if (take_bit(&s)) {
                n = take(&s, 10);
                if (!n)
                    n = take(&s, 18);
            } else {
                n = take(&s, 4) + 7;
            }
        }
        if (n > left)
            return 0;
        for (i = 0; i < n; i++)
            out[--left] = (uint8_t)take(&s, 8);
        if (!left)
            return size;
        kind = take(&s, 2);
        if (kind == 0) {
            length = 2;
            width = 8;
        } else if (kind == 1) {
            length = 3;
            width = take_bit(&s) ? 8 : 14;
        } else {
            if (kind == 2) {
                length = 4;
            } else {
                uint32_t more = take(&s, 2);

                length = more == 3 ? take(&s, 8) : more == 2 ? take(&s, 2) + 7 : more + 5;
            }
            width = !take_bit(&s) ? 16 : take_bit(&s) ? 8 : 12;
        }
        offset = take(&s, width);
        if (length > left)
            return 0;
        for (i = 0; i < length; i++) {
            left--;
            if (left + offset >= size)
                return 0;
            out[left] = out[left + offset];
        }
    }
}

/* The sequences' positions: where each kind of them is loaded. */
enum {
    EFFECT_SEQUENCES = 0xBCA0,
    COUNTDOWN_SEQUENCES = 0xCB10,
    ALTERNATE_SEQUENCES = 0xE0C0,
    SONG_SEQUENCES = 0xEE40
};

#define SEQUENCES_ROOM 0x8000

static const struct {
    const char *name;
    Range rom;
    uint16_t at;
    uint8_t packed;             /* packed, and unpacked: its length, position and bytes */
} sequences[] = {
    {"audio/sequences/effects",         {0x0CE3EE, 0x0CF252}, EFFECT_SEQUENCES, 0},
    {"audio/sequences/countdown",       {0x0CF256, 0x0CF409}, COUNTDOWN_SEQUENCES, 0},
    {"audio/sequences/course_0",        {0x0F0004, 0x0F11B8}, SONG_SEQUENCES, 0},
    {"audio/sequences/course_1",        {0x0F4501, 0x0F4FFD}, SONG_SEQUENCES, 1},
    {"audio/sequences/course_2",        {0x0ED970, 0x0EDEB4}, SONG_SEQUENCES, 1},
    {"audio/sequences/course_3",        {0x0F2FCA, 0x0F3D2D}, SONG_SEQUENCES, 0},
    {"audio/sequences/course_4",        {0x0EEC10, 0x0EF018}, SONG_SEQUENCES, 1},
    {"audio/sequences/course_6",        {0x0F73B5, 0x0F78AD}, SONG_SEQUENCES, 1},
    {"audio/sequences/course_8",        {0x0F11C0, 0x0F1B28}, SONG_SEQUENCES, 0},
    {"audio/sequences/course_10",       {0x0F4FFD, 0x0F57A9}, SONG_SEQUENCES, 1},
    {"audio/sequences/course_13",       {0x0EE5D4, 0x0EEC10}, SONG_SEQUENCES, 1},
    {"audio/sequences/course_15",       {0x0F6049, 0x0F690D}, SONG_SEQUENCES, 1},
    {"audio/sequences/course_20",       {0x0EF018, 0x0EF370}, SONG_SEQUENCES, 1},
    {"audio/sequences/course_23",       {0x0EF370, 0x0EF6B4}, SONG_SEQUENCES, 1},
    {"audio/sequences/race",            {0x0F5E59, 0x0F6049}, SONG_SEQUENCES, 1},
    {"audio/sequences/title",           {0x0F690D, 0x0F73B5}, SONG_SEQUENCES, 1},
    {"audio/sequences/champion",        {0x0EF6B4, 0x0EF884}, SONG_SEQUENCES, 1},
    {"audio/sequences/stunt_countdown", {0x0EF884, 0x0EF9B8}, COUNTDOWN_SEQUENCES, 1},
    {"audio/sequences/alternate",       {0x0F1B30, 0x0F2FC2}, ALTERNATE_SEQUENCES, 0},
};

static int sequences_convert(SrfxConvert *c, Pcm *noise)
{
    static uint8_t unpacked[SEQUENCES_ROOM];
    static uint8_t body[sizeof(SrfxSequences) + SEQUENCES_ROOM];
    size_t k;

    for (k = 0; k < sizeof sequences / sizeof sequences[0]; k++) {
        const uint8_t *bytes = rom_at(c, sequences[k].rom);
        uint32_t size = sequences[k].rom.end - sequences[k].rom.start;
        SrfxSequences head = { sequences[k].at, 0 };

        if (!bytes)
            return 0;
        if (sequences[k].packed) {
            uint32_t n = unpack(bytes, size, unpacked, sizeof unpacked);

            if (n < 4)
                return fail(c, "a song does not unpack");
            size = word_at(unpacked);
            if (size > n - 4)
                size = n - 4;
            bytes = unpacked + 4;
        }
        if (size > SEQUENCES_ROOM)
            return fail(c, "a song is too long");
        if (!noise_find(bytes, size, noise))
            return fail(c, "out of memory");
        memcpy(body, &head, sizeof head);
        memcpy(body + sizeof head, bytes, size);
        if (!file_write(c, sequences[k].name, SRFX_AUDIO_SEQUENCES, size, body, sizeof head + size))
            return 0;
    }
    return 1;
}

/* ---- instruments, notes, tables ---- */

/* 6 bytes each: sample, ADSR (2), gain, pitch scale (high byte first) */
static int instruments_convert(SrfxConvert *c, const char *name, Range r)
{
    const uint8_t *rom = rom_at(c, r);
    SrfxInstrument out[256];
    uint32_t count = (r.end - r.start) / 6, i;

    if (!rom)
        return 0;
    if (count > 256)
        count = 256;
    for (i = 0; i < count; i++) {
        const uint8_t *p = rom + i * 6;

        out[i].sample = p[0];
        out[i].adsr1 = p[1];
        out[i].adsr2 = p[2];
        out[i].gain = p[3];
        out[i].pitch_scale = (uint16_t)(p[4] << 8 | p[5]);
    }
    return file_write(c, name, SRFX_AUDIO_INSTRUMENTS, count, out, count * sizeof out[0]);
}

/* a note's 8 gate times and 16 velocities */
static int notes_convert(SrfxConvert *c, const char *name, Range r)
{
    const uint8_t *rom = rom_at(c, r);
    SrfxNotes notes;

    if (!rom)
        return 0;
    if (r.end - r.start < sizeof notes)
        return fail(c, "a set's notes are too short");
    memcpy(notes.gates, rom, sizeof notes.gates);
    memcpy(notes.velocities, rom + sizeof notes.gates, sizeof notes.velocities);
    return file_write(c, name, SRFX_AUDIO_NOTES, 1, &notes, sizeof notes);
}

static int tables_convert(SrfxConvert *c)
{
    static const Range effect_table = {0x0CC38E, 0x0CC48E}, song_table = {0x0CC480, 0x0CC490},
                       echo_filters = {0x0CE394, 0x0CE3EA}, positions = {0x0CF43D, 0x0CF45D};
    static SrfxSoundTables t;
    const uint8_t *effects = rom_at(c, effect_table), *songs = rom_at(c, song_table);
    const uint8_t *filters = rom_at(c, echo_filters), *places = rom_at(c, positions);
    uint32_t i, k, sets = (echo_filters.end - echo_filters.start) / 8;

    if (!effects || !songs || !filters || !places)
        return 0;
    memset(&t, 0, sizeof t);
    for (i = 0; i < 128; i++)
        t.effects[i] = word_at(effects + i * 2);
    for (i = 0; i < 8; i++) {
        t.songs[i] = word_at(songs + i * 2);
        t.position_pitch[i] = word_at(places + i * 2);
        t.position_sides[i][0] = places[16 + i * 2];
        t.position_sides[i][1] = places[17 + i * 2];
    }
    for (i = 0; i < sets; i++)
        for (k = 0; k < 8; k++)
            t.fir_sets[i][k] = (int8_t)filters[i * 8 + k];
    return file_write(c, "audio/tables", SRFX_AUDIO_TABLES, 1, &t, sizeof t);
}

int srfx_convert_audio(SrfxConvert *c)
{
    Pcm noise[SRFX_NOISE_SLOTS];
    size_t i;
    int ok;

    if (!tables_convert(c)
        || !instruments_convert(c, "audio/instruments/base", (Range){0x0CC280, 0x0CC2F8})
        || !instruments_convert(c, "audio/instruments/effects_a", (Range){0x0D85FC, 0x0D8632})
        || !instruments_convert(c, "audio/instruments/effects_b", (Range){0x0D9B9E, 0x0D9BC2})
        || !instruments_convert(c, "audio/instruments/effects_c", (Range){0x0DA68E, 0x0DA6B8})
        || !instruments_convert(c, "audio/instruments/effects_d", (Range){0x0DB8A4, 0x0DB8C8})
        || !notes_convert(c, "audio/notes/effects_a", (Range){0x0D8636, 0x0D864E})
        || !notes_convert(c, "audio/notes/effects_b", (Range){0x0D9BC6, 0x0D9BDE})
        || !notes_convert(c, "audio/notes/effects_c", (Range){0x0DA6BC, 0x0DA6D4})
        || !notes_convert(c, "audio/notes/effects_d", (Range){0x0DB8CC, 0x0DB8E4}))
        return 0;
    for (i = 0; i < sizeof sample_sets / sizeof sample_sets[0]; i++)
        if (!sample_set_convert(c, &sample_sets[i]))
            return 0;
    memset(noise, 0, sizeof noise);
    ok = sequences_convert(c, noise);
    if (ok)
        return set_write(c, "audio/samples/noise", noise, SRFX_NOISE_SLOTS);
    for (i = 0; i < SRFX_NOISE_SLOTS; i++)
        free(noise[i].values);
    return 0;
}
