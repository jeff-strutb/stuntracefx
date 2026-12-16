/*
 * sound_tables.c: the sound data's files (sound_tables.h).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "data/sound_tables.h"

#define FILE_OF(name) {DATA_TABLE("audio/" name), 0, 0}
#define SAMPLES(name) {DATA_TABLE("audio/samples/" name), 0, 0}
#define EFFECTS(set) \
    {FILE_OF("instruments/effects_" set), FILE_OF("notes/effects_" set), SAMPLES("effects_" set)}
#define SONG(name) FILE_OF("sequences/" name)

SoundFile sound_program = FILE_OF("tables");
SoundFile sound_base_instruments = FILE_OF("instruments/base");
SoundFile sound_effect_sequences = SONG("effects");
SoundFile sound_countdown_sequences = SONG("countdown");
SoundSamples sound_base_samples = SAMPLES("base");
SoundSamples sound_noise = SAMPLES("noise");

SoundEffects sound_effects[SOUND_EFFECTS_SETS] = {EFFECTS("a"), EFFECTS("b"), EFFECTS("c"), EFFECTS("d")};

SoundSamples sound_extra[SOUND_EXTRA_SETS] = {
    [SOUND_EXTRA_A] = SAMPLES("extra_a"), [SOUND_EXTRA_B] = SAMPLES("extra_b"),
    [SOUND_EXTRA_C] = SAMPLES("extra_c"), [SOUND_EXTRA_D] = SAMPLES("extra_d"),
};

SoundSamples sound_music[SOUND_CARS] = {
    SAMPLES("car0"), SAMPLES("car1"), SAMPLES("car2"), SAMPLES("car3"), SAMPLES("car4"),
};

SoundSamples sound_music2[2] = {SAMPLES("music2_a"), SAMPLES("music2_b")};

SoundFile sound_songs[SOUND_SONGS] = {
    [SOUND_SONG_COURSE_0] = SONG("course_0"),     [SOUND_SONG_COURSE_1] = SONG("course_1"),
    [SOUND_SONG_COURSE_2] = SONG("course_2"),     [SOUND_SONG_COURSE_3] = SONG("course_3"),
    [SOUND_SONG_COURSE_4] = SONG("course_4"),     [SOUND_SONG_COURSE_6] = SONG("course_6"),
    [SOUND_SONG_COURSE_8] = SONG("course_8"),     [SOUND_SONG_COURSE_10] = SONG("course_10"),
    [SOUND_SONG_COURSE_13] = SONG("course_13"),   [SOUND_SONG_COURSE_15] = SONG("course_15"),
    [SOUND_SONG_COURSE_20] = SONG("course_20"),   [SOUND_SONG_COURSE_23] = SONG("course_23"),
    [SOUND_SONG_RACE] = SONG("race"),             [SOUND_SONG_TITLE] = SONG("title"),
    [SOUND_SONG_CHAMPION] = SONG("champion"),     [SOUND_SONG_STUNT_COUNTDOWN] = SONG("stunt_countdown"),
    [SOUND_SONG_ALTERNATE] = SONG("alternate"),
};

static void bad(const DataTable *t)
{
    fprintf(stderr, "Stunt Race FX: data/%s is not this version's. Build the game again.\n", t->name);
    exit(1);
}

/* The table's file loaded, its header that of a `magic` file. */
static SrfxFileHeader header_load(DataTable *t, const char *magic)
{
    DataTable *const files[] = {t};
    SrfxFileHeader h;

    DATA_TABLES_LOAD(files);
    if (t->size < sizeof h)
        bad(t);
    memcpy(&h, t->bytes, sizeof h);
    if (memcmp(h.magic, magic, 4) || h.version != SRFX_AUDIO_VERSION || h.size != t->size)
        bad(t);
    return h;
}

/* A file of `fixed` bytes and `each` more a count. */
static void file_load(SoundFile *f, const char *magic, uint32_t fixed, uint32_t each)
{
    SrfxFileHeader h = header_load(&f->file, magic);

    if (h.size != sizeof h + fixed + (uint64_t)h.count * each)
        bad(&f->file);
    f->body = f->file.bytes + sizeof h;
    f->count = h.count;
}

static void sequences_file_load(SoundFile *f)
{
    file_load(f, SRFX_AUDIO_SEQUENCES, sizeof(SrfxSequences), 1);
}

/* A set's slots, each pointing at its values in the file. */
static void samples_load(SoundSamples *s)
{
    SrfxFileHeader h = header_load(&s->file, SRFX_AUDIO_SAMPLES);
    const SrfxSample *e = (const SrfxSample *)(s->file.bytes + sizeof h);
    uint32_t i;

    if (sizeof h + (uint64_t)h.count * sizeof *e > h.size)
        bad(&s->file);
    s->sample = calloc(h.count ? h.count : 1, sizeof *s->sample);
    if (!s->sample)
        exit(70);
    for (i = 0; i < h.count; i++) {
        if (!e[i].length)
            continue;
        if (e[i].pcm + ((uint64_t)e[i].length + 3) * sizeof(int16_t) > s->file.size)
            bad(&s->file);
        s->sample[i].pcm = (const int16_t *)(s->file.bytes + e[i].pcm);
        s->sample[i].length = e[i].length;
        s->sample[i].loop = e[i].loop;
    }
    s->count = h.count;
}

void sound_tables_load(void)
{
    int i;

    file_load(&sound_program, SRFX_AUDIO_TABLES, sizeof(SrfxSoundTables), 0);
    file_load(&sound_base_instruments, SRFX_AUDIO_INSTRUMENTS, 0, sizeof(SrfxInstrument));
    sequences_file_load(&sound_effect_sequences);
    sequences_file_load(&sound_countdown_sequences);
    samples_load(&sound_base_samples);
    samples_load(&sound_noise);
    for (i = 0; i < SOUND_EFFECTS_SETS; i++) {
        file_load(&sound_effects[i].instruments, SRFX_AUDIO_INSTRUMENTS, 0, sizeof(SrfxInstrument));
        file_load(&sound_effects[i].notes, SRFX_AUDIO_NOTES, sizeof(SrfxNotes), 0);
        samples_load(&sound_effects[i].samples);
    }
    for (i = SOUND_EXTRA_A; i < SOUND_EXTRA_SETS; i++)
        samples_load(&sound_extra[i]);
    for (i = 0; i < SOUND_CARS; i++)
        samples_load(&sound_music[i]);
    for (i = 0; i < 2; i++)
        samples_load(&sound_music2[i]);
    for (i = 0; i < SOUND_SONGS; i++)
        sequences_file_load(&sound_songs[i]);
}
