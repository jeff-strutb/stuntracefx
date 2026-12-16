/*
 * sound_tables.c: the sound data's files (sound_tables.h).
 */
#include "data/sound_tables.h"

#define SAMPLES(set, start) \
    {DATA_TABLE("sound/" set "/directory"), DATA_TABLE("sound/" set "/samples"), start}
#define EFFECTS(set) \
    {DATA_TABLE("sound/effects/" set "/instruments"), DATA_TABLE("sound/effects/" set "/notes"), \
     SAMPLES("effects/" set, 0xA680)}
#define SONG(name, packed) {DATA_TABLE("sound/songs/" name), packed}

DataTable sound_base_instruments = DATA_TABLE("sound/base/instruments");
DataTable sound_effect_table = DATA_TABLE("sound/base/effect_table");
DataTable sound_song_table = DATA_TABLE("sound/base/song_table");
DataTable sound_echo_filters = DATA_TABLE("sound/base/echo_filters");
DataTable sound_positions = DATA_TABLE("sound/base/positions");
DataTable sound_effect_sequences = DATA_TABLE("sound/base/effect_sequences");
DataTable sound_countdown_sequences = DATA_TABLE("sound/base/countdown_sequences");
SoundSamples sound_base_samples = SAMPLES("base", 0x4000);

SoundEffects sound_effects[SOUND_EFFECTS_SETS] = {EFFECTS("a"), EFFECTS("b"), EFFECTS("c"), EFFECTS("d")};

SoundSamples sound_extra[SOUND_EXTRA_SETS] = {
    [SOUND_EXTRA_A] = SAMPLES("extra/a", 0xCCD0), [SOUND_EXTRA_B] = SAMPLES("extra/b", 0xCCD0),
    [SOUND_EXTRA_C] = SAMPLES("extra/c", 0xCCD0), [SOUND_EXTRA_D] = SAMPLES("extra/d", 0xCCD0),
};

SoundSamples sound_music[SOUND_CARS] = {
    SAMPLES("music/car0", 0xD390), SAMPLES("music/car1", 0xD390), SAMPLES("music/car2", 0xD390),
    SAMPLES("music/car3", 0xD390), SAMPLES("music/car4", 0xD390),
};

SoundSamples sound_music2[2] = {SAMPLES("music2/a", 0xE0C0), SAMPLES("music2/b", 0xE0C0)};

SoundSong sound_songs[SOUND_SONGS] = {
    [SOUND_SONG_COURSE_0] = SONG("course_0", 0),     [SOUND_SONG_COURSE_1] = SONG("course_1", 1),
    [SOUND_SONG_COURSE_2] = SONG("course_2", 1),     [SOUND_SONG_COURSE_3] = SONG("course_3", 0),
    [SOUND_SONG_COURSE_4] = SONG("course_4", 1),     [SOUND_SONG_COURSE_6] = SONG("course_6", 1),
    [SOUND_SONG_COURSE_8] = SONG("course_8", 0),     [SOUND_SONG_COURSE_10] = SONG("course_10", 1),
    [SOUND_SONG_COURSE_13] = SONG("course_13", 1),   [SOUND_SONG_COURSE_15] = SONG("course_15", 1),
    [SOUND_SONG_COURSE_20] = SONG("course_20", 1),   [SOUND_SONG_COURSE_23] = SONG("course_23", 1),
    [SOUND_SONG_RACE] = SONG("race", 1),             [SOUND_SONG_TITLE] = SONG("title", 1),
    [SOUND_SONG_CHAMPION] = SONG("champion", 1),     [SOUND_SONG_STUNT_COUNTDOWN] = SONG("stunt_countdown", 1),
    [SOUND_SONG_ALTERNATE] = SONG("alternate", 0),
};

static void samples_load(SoundSamples *s)
{
    DataTable *const files[] = {&s->directory, &s->samples};

    DATA_TABLES_LOAD(files);
}

void sound_tables_load(void)
{
    static DataTable *const base[] = {
        &sound_base_instruments, &sound_effect_table, &sound_song_table, &sound_echo_filters, &sound_positions,
        &sound_effect_sequences, &sound_countdown_sequences,
    };
    int i;

    DATA_TABLES_LOAD(base);
    samples_load(&sound_base_samples);
    for (i = 0; i < SOUND_EFFECTS_SETS; i++) {
        DataTable *const files[] = {&sound_effects[i].instruments, &sound_effects[i].notes};

        DATA_TABLES_LOAD(files);
        samples_load(&sound_effects[i].samples);
    }
    for (i = SOUND_EXTRA_A; i < SOUND_EXTRA_SETS; i++)
        samples_load(&sound_extra[i]);
    for (i = 0; i < SOUND_CARS; i++)
        samples_load(&sound_music[i]);
    for (i = 0; i < 2; i++)
        samples_load(&sound_music2[i]);
    for (i = 0; i < SOUND_SONGS; i++) {
        DataTable *const files[] = {&sound_songs[i].data};

        DATA_TABLES_LOAD(files);
    }
}
