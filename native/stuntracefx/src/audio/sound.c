/*
 * sound.c: the game's side of the sound.
 *
 * Commands queue for the driver and go out a frame at a time. The original read
 * the driver's echo of a port and sent 0 while it showed a command, so a
 * command stays on its port until the driver has taken it, however long that
 * is. The queues and the sends therefore live with the driver on the audio
 * thread (music.c), where the echo is; the game pushes commands and says when
 * each frame ends.
 *
 * A load puts its samples, instruments and sequences (data/sound_tables.h)
 * into the sound held here, over what earlier loads put there, and hands the
 * whole of it to the driver. The original's settling delays were time for the
 * sound CPU to act on a command and have no counterpart: it is ready in the
 * same update.
 */
#include <string.h>

#include "audio/music.h"
#include "audio/sound.h"
#include "data/sound_tables.h"
#include "data/unpack.h"
#include "system/state.h"

static SoundBank loaded;        /* what the loads so far have put in */
static int battle;              /* the program is the battle driver */

uint8_t sound_muted;
uint8_t sound_hold_a, sound_hold_b;
uint8_t sound_alt_set_loaded;

void sound_init(void)
{
    memset(&loaded, 0, sizeof loaded);
}

/*
 * @routine 04:D6E1 SoundReset
 * WHAT IT DOES: Nothing left waiting, unmuted, and the speeds 0. (The
 * original also cleared $0DD0, $0DD2, $0E1B and $0E1C, which nothing reads.)
 */
void SoundReset(void)
{
    sound_muted = 0;
    music_requests_reset();
}

/* @routine 04:D649 SoundPort0QueuePushRaw, 04:D69F SoundPort1QueuePush: a request
   onto its queue unless sound is muted (a full queue drops it too) */
static void request(int queue, uint8_t value)
{
    if (!sound_muted)
        music_request(queue, value);
}

static uint8_t whose(int player, uint8_t value)
{
    return player ? (uint8_t)(value | 0x80) : value;
}

void sound_play(Sound sound) { request(0, whose(g.current_player, (uint8_t)sound)); }
void sound_play_for(int player, Sound sound) { request(0, whose(player, (uint8_t)sound)); }
void sound_value(int player, uint8_t value) { request(0, whose(player, value)); }
void music_play(Song song) { request(0, (uint8_t)song); }
void music_start(Song song) { music_song_start((uint8_t)song); }

/* ---- the lasting sounds' cues: the number each player's has on the queue ---- */

static uint8_t slide_level[2];          /* $0E4F, $0E50: each player's slide sound, 0 none */

/*
 * @routine 04:D463 PlayerHoldSound32 (and $33-$35, 04:D49B PlayerStopHeldSound)
 * WHAT IT DOES: The player's slide sound at a level, once: from none it is
 * started first ($09, player 2's $14), then its level given ($32-$35, player
 * 2's $36-$39); to none it is stopped ($0A, $1A).
 */
void sound_slide(int player, int level)
{
    uint8_t *was = &slide_level[player != 0];

    if (level <= 0) {
        if (*was) {
            *was = 0;
            request(1, player ? 0x1A : 0x0A);
        }
        return;
    }
    if (level > 4)
        level = 4;
    if (*was == level)
        return;
    if (!*was)
        request(1, player ? 0x14 : 0x09);
    *was = (uint8_t)level;
    request(1, (uint8_t)((player ? 0x35 : 0x31) + level));
}

/* @routine 04:D5E5 PlayerSound0D, 04:D5FE PlayerSound0B */
void sound_skid(int player, int on) { request(1, on ? (player ? 0x18 : 0x0D) : (player ? 0x1B : 0x0B)); }
/* @routine 04:D617 PlayerSound12, 04:D630 PlayerSound0C */
void sound_scrape(int player, int on) { request(1, on ? (player ? 0x19 : 0x12) : (player ? 0x1C : 0x0C)); }
/* @routine 04:D5B3 PlayerSound23, 04:D5CC PlayerSound24 */
void sound_engine_rise(int player, int on) { request(1, on ? (player ? 0x25 : 0x23) : (player ? 0x26 : 0x24)); }
void sound_throttle(int player, int on) { request(1, on ? (player ? 0x3C : 0x3A) : (player ? 0x3D : 0x3B)); }
void sound_near_car(int band) { request(1, (uint8_t)(0x31 - band)); }
void sound_near_car_start(void) { request(1, 0x1D); }
void sound_near_car_off(void) { request(1, 0x08); }
void sound_chime(int on) { request(1, on ? 0x13 : 0x0E); }
void sound_echo(SoundEcho e) { request(1, (uint8_t)e); }
void sound_pause(void) { request(1, 0x15); }
void sound_resume(void) { request(1, 0x16); }
void sound_quit(void) { request(1, 0x22); }

/*
 * @routine 7E:B112 SoundPortsSend (the game's half)
 * WHAT IT DOES: The frame's end for the sound: whether a hold keeps the
 * requests waiting, and the two speeds: the bytes at $0E47 and $0E49
 * (player 2's gauge, or the nearest car in one-player, and player 1's gauge,
 * the engine's speed), 0 while $0E4B is set at a race's end.
 */
void sound_frame(void)
{
    music_frame(sound_hold_a || sound_hold_b,
                g.end_ready ? 0 : g.speed_gauge[1], g.end_ready ? 0 : g.speed_gauge[0]);
}

/* ---- the loads' parts ---- */

/* The sequences' positions: where each kind of them is loaded. */
enum {
    EFFECT_SEQUENCES = 0xBCA0,
    COUNTDOWN_SEQUENCES = 0xCB10,
    ALTERNATE_SEQUENCES = 0xE0C0,
    SONG_SEQUENCES = 0xEE40
};

/* The sample directory: whose entries go where. */
enum {
    SAMPLES_BASE = 0,
    SAMPLES_EFFECTS = 20,
    SAMPLES_MUSIC = 28,
    SAMPLES_MUSIC2 = 32,
    SAMPLES_EXTRA = 36
};

/* the instruments of a course's effects follow the base ones */
enum { INSTRUMENTS_EFFECTS = 20 };

void sound_upload_begin(void)
{
    music_stop();
}

void sound_upload_end(void)
{
    music_bank_set(&loaded, battle);
}

/*
 * @routine 04:D720 ApuUpload, 03:F05E SoundDataLoad
 * WHAT THEY DO: Put a load's data into the sound: here a song's sequences
 * (unpacked where the data is packed), and below the samples, instruments and
 * notes of a set.
 */
static void song_load(int which)
{
    static uint8_t unpacked[0x8000];
    SoundSong *song = &sound_songs[which];
    uint16_t at = which == SOUND_SONG_ALTERNATE ? ALTERNATE_SEQUENCES :
                  which == SOUND_SONG_STUNT_COUNTDOWN ? COUNTDOWN_SEQUENCES : SONG_SEQUENCES;

    if (song->packed) {
        uint32_t n = unpack_table(&song->data, unpacked, sizeof unpacked);
        uint32_t length = n < 4 ? 0 : (uint32_t)(unpacked[0] | unpacked[1] << 8);

        bank_sequences(&loaded, at, unpacked + 4, length < n - 4 ? length : n - 4);
    } else {
        bank_sequences(&loaded, at, song->data.bytes, song->data.size);
    }
}

static void samples_load(int first, const SoundSamples *s)
{
    bank_samples(&loaded, first, s->directory.bytes, s->directory.size, s->samples.bytes, s->samples.size, s->start);
}

static void effects_load(int which)
{
    const SoundEffects *e = &sound_effects[which];

    bank_instruments(&loaded, INSTRUMENTS_EFFECTS, e->instruments.bytes, e->instruments.size);
    bank_notes(&loaded, e->notes.bytes, e->notes.size);
    samples_load(SAMPLES_EFFECTS, &e->samples);
}

static void extra_load(int which)
{
    if (which != SOUND_EXTRA_NONE)
        samples_load(SAMPLES_EXTRA, &sound_extra[which]);
}

/* The sound program's own: the tables, the base instruments and samples, the
   effects' and the countdown's sequences; the race's driver. */
static void base_load(void)
{
    int i, k;

    for (i = 0; i < 128; i++)
        loaded.effects[i] = data_word(&sound_effect_table, (uint32_t)i * 2);
    for (i = 0; i < 8; i++) {
        loaded.songs[i] = data_word(&sound_song_table, (uint32_t)i * 2);
        loaded.position_pitch[i] = data_word(&sound_positions, (uint32_t)i * 2);
        loaded.position_sides[i][0] = data_byte(&sound_positions, (uint32_t)(16 + i * 2));
        loaded.position_sides[i][1] = data_byte(&sound_positions, (uint32_t)(17 + i * 2));
    }
    for (i = 0; i < (int)(sound_echo_filters.size / 8); i++)
        for (k = 0; k < 8; k++)
            loaded.fir_sets[i][k] = (int8_t)sound_echo_filters.bytes[i * 8 + k];
    bank_instruments(&loaded, 0, sound_base_instruments.bytes, sound_base_instruments.size);
    samples_load(SAMPLES_BASE, &sound_base_samples);
    bank_sequences(&loaded, EFFECT_SEQUENCES, sound_effect_sequences.bytes, sound_effect_sequences.size);
    bank_sequences(&loaded, COUNTDOWN_SEQUENCES, sound_countdown_sequences.bytes, sound_countdown_sequences.size);
    battle = 0;
}

/* The title's sound and, with its own song, the championship's. */
static void title_load(int song)
{
    song_load(song);
    effects_load(SOUND_EFFECTS_A);
    samples_load(SAMPLES_MUSIC, &sound_music[0]);
}

void sound_load_logo(void) { base_load(); }
void sound_load_title(void) { title_load(SOUND_SONG_TITLE); }
void sound_load_champion(void) { title_load(SOUND_SONG_CHAMPION); }

/* ---- the game's loads ---- */

/* each course's song, effects and extra sounds */
static const struct {
    uint8_t song, effects, extra;
} course_sound[28] = {
#define S(n) SOUND_SONG_COURSE_##n
#define F(x) SOUND_EFFECTS_##x
#define X(x) SOUND_EXTRA_##x
    {S(0), F(C), X(C)},      {S(1), F(B), X(B)},      {S(2), F(A), X(NONE)},   {S(3), F(A), X(NONE)},
    {S(4), F(C), X(NONE)},   {S(1), F(B), X(B)},      {S(6), F(D), X(NONE)},   {S(3), F(A), X(NONE)},
    {S(8), F(C), X(A)},      {S(2), F(A), X(NONE)},   {S(10), F(C), X(NONE)},  {S(3), F(A), X(B)},
    {S(4), F(C), X(NONE)},   {S(13), F(C), X(NONE)},  {S(10), F(C), X(NONE)},  {S(15), F(C), X(B)},
    {S(0), F(C), X(NONE)},   {S(2), F(A), X(NONE)},   {S(8), F(C), X(NONE)},   {S(3), F(A), X(NONE)},
    {S(20), F(C), X(C)},     {S(20), F(C), X(C)},     {S(20), F(C), X(C)},     {S(23), F(D), X(D)},
    {S(23), F(D), X(D)},     {S(23), F(D), X(D)},     {S(23), F(D), X(D)},     {S(20), F(C), X(NONE)},
#undef S
#undef F
#undef X
};

/*
 * @routine 04:D251 MusicLoadForCourse
 * WHAT IT DOES: Music `music`'s samples; then, with two players on the split
 * screen ($0D2B = 2), the music samples of player 2's car as the second set;
 * otherwise the second set of this music.
 */
void MusicLoadForCourse(uint8_t music)
{
    int car = (music & 0x0F) % SOUND_CARS;

    samples_load(SAMPLES_MUSIC, &sound_music[car]);
    if (g.hud_mode != 2)
        samples_load(SAMPLES_MUSIC2, &sound_music2[car == 4]);
    else
        samples_load(SAMPLES_MUSIC2, &sound_music[(g.car[1] & 0x0F) % SOUND_CARS]);
}

/*
 * @routine 04:D44C ApuUploadBank19
 * WHAT IT DOES: Loads the sound program.
 */
void ApuUploadBank19(void)
{
    sound_upload_begin();
    base_load();
    sound_upload_end();
}

/*
 * @routine 04:D0DB CourseSoundLoad
 * WHAT IT DOES: Loads the course's sound unless the first hold is set. With
 * the second hold set it is the other set, loaded once. Otherwise, by the
 * course: its song, its effects, the music for the car and the course's extra
 * sounds, then in the stunt mode without the blanked HUD the stunt countdown.
 * (The original last waits for the driver to report its ports clear; the
 * driver has not run yet when the load ends.)
 */
void CourseSoundLoad(void)
{
    int course;

    if (sound_hold_a)
        return;
    if (sound_hold_b) {
        if (sound_alt_set_loaded)
            return;
        sound_alt_set_loaded = 0xFF;
        sound_upload_begin();
        samples_load(SAMPLES_MUSIC, &sound_music[2]);
        song_load(SOUND_SONG_ALTERNATE);
        effects_load(SOUND_EFFECTS_D);
        sound_upload_end();
        SoundReset();
        music_start(SONG_ALT);
        return;
    }
    course = g.course % 28;
    sound_upload_begin();
    song_load(course_sound[course].song);
    effects_load(course_sound[course].effects);
    MusicLoadForCourse(g.car[0]);
    extra_load(course_sound[course].extra);
    if (g.hud_mode == 1 && !g.hud_blank)
        song_load(SOUND_SONG_STUNT_COUNTDOWN);
    sound_upload_end();
}

/*
 * @routine 03:F0E6 RaceLoad (its sound part)
 * WHAT IT DOES: Chooses the sounds (SoundIndicesFromHandlers) and loads the
 * race's sound data, then starts the driver with 1 on port 0.
 */
void RaceLoadSound(void)
{
    SoundIndicesFromHandlers();
    sound_upload_begin();
    song_load(SOUND_SONG_RACE);
    effects_load(SOUND_EFFECTS_D);
    extra_load(SOUND_EXTRA_B);
    sound_upload_end();
    SoundReset();
    music_start(SONG_MAIN);
}

/*
 * @routine 03:D8B3 RaceModeSetup (the pick's sound)
 * WHAT IT DOES: The first racer's handler is kept in $0D8C and its sound
 * index in $0D8B.
 */
void RaceModeSetupPickSound(void)
{
    g.car_handler_kept = g.selection_handler[0];
    g.car_index_kept = HandlerSoundIndex(g.selection_handler[0]);
}

/*
 * @routine 03:D8B3 RaceModeSetup (the battle driver)
 * WHAT IT DOES: In mode 2 the sound program is replaced by the battle driver.
 */
void RaceModeSetupBattleSound(void)
{
    sound_upload_begin();
    battle = 1;
    sound_upload_end();
}

/*
 * @routine 07:AB8C SoftResetApu
 * WHAT IT DOES: Restarts the sound for the soft reset: the driver is told to
 * leave ($06 on port 1, the same stop here) and the sound program is uploaded
 * again.
 */
void SoftResetApu(void)
{
    ApuUploadBank19();
}

/*
 * @routine 07:EBE9 SoftResetToBootWarm (its sound part)
 * WHAT IT DOES: Reloads the title's sound, then 1 on port 0.
 */
void SoftResetToBootWarmSound(void)
{
    sound_upload_begin();
    sound_load_title();
    sound_upload_end();
    SoundReset();
    music_start(SONG_MAIN);
}
