/*
 * sound_effects.c: the sounds the game plays for each player's car, and for
 * the car nearest the player.
 */
#include "audio/sound.h"
#include "data/cart.h"
#include "fx/fx.h"
#include "fx/fx_rt.h"
#include "system/state.h"
#include "video/video.h"

/* a word of Super FX RAM, as the S-CPU reads it */
#define FX_PLAYER_RECORD 0x2476         /* the player's car record */
#define FX_NEAR_LEVEL 0x2642            /* how far off the nearest car is, negative with none */
#define FX_RECORD_SCRIPT 0x66           /* in a car's record: its script */
#define FX_RECORD_DISTANCE 0x88         /* in a car's record */

static uint16_t fx_word(uint16_t at)
{
    return (uint16_t)(fx_ram[at] | fx_ram[at + 1] << 8);
}

static uint8_t near_car_mark;           /* $0E1A: the near car's sound is playing */
static uint8_t sound_hold[2];           /* $0DD8: each player's held-by-buttons sound is on */
static uint16_t near_band_sent;         /* $115E: the band last sent */

/*
 * @routine 04:D5A2 Sound0E1AStop
 * WHAT IT DOES: Ends the near car's sound and clears its mark, if the mark
 * was set.
 */
void Sound0E1AStop(void)
{
    if (near_car_mark == 0)
        return;
    near_car_mark = 0;
    sound_near_car_off();
}

/*
 * @routine 03:EDDF SoundFromTableD89
 * WHAT IT DOES: Plays the sound the table at $03:EDEF holds for player 1's
 * car; returns its number.
 */
uint8_t SoundFromTableD89(void)
{
    uint8_t command = cart8(0x03, (uint16_t)(0xEDEF + g.car[0]));

    sound_value(0, command);
    return command;
}

/*
 * @routine 0B:FAF9 SoundPairFromTable
 * WHAT IT DOES: Plays the sounds the table at $0B:FB18 holds for player 2's
 * car, then player 1's; returns the second's number.
 */
uint8_t SoundPairFromTable(void)
{
    uint8_t command;

    sound_value(1, cart8(0x0B, (uint16_t)(0xFB18 + g.car[1])));
    command = cart8(0x0B, (uint16_t)(0xFB18 + g.car[0]));
    sound_value(0, command);
    return command;
}

/*
 * @routine 08:D580 SoundAtRateForLevel
 * WHAT IT DOES: The scrape of a part on the course at a rate set by the
 * level: none below $28, every fourth object frame up to $9F, every other
 * from $A0.
 */
void SoundAtRateForLevel(uint16_t level)
{
    if ((uint16_t)(level - 0x28) & 0x8000)
        return;
    if (g.object_frames & ((uint16_t)(level - 0xA0) & 0x8000 ? 3 : 1))
        return;
    sound_play_for(0, SND_PART_SCRAPE);
}

/*
 * @routine 04:D0BE SoundIfFlag40
 * WHAT IT DOES: When bit 6 of the flags is set, plays for the current
 * player the sound the table at $04:D0D6 holds for the player's car.
 */
void SoundIfFlag40(uint16_t flags, uint8_t player)
{
    if (flags & 0x0040)
        sound_value(g.current_player, cart8(0x04, (uint16_t)(0xD0D6 + g.car[player])));
}

/*
 * @routine 04:D082 SoundHoldByFlags
 * WHAT IT DOES: The player's engine raised by the buttons held: when bit 15
 * or 14 of the flags is set and the player's mark is clear, marks it and
 * raises it; when both are clear and the mark is set, clears it and lets it
 * down.
 */
void SoundHoldByFlags(uint16_t flags, uint8_t player)
{
    uint8_t *mark = &sound_hold[player != 0];

    if (flags & 0xC000) {
        if (*mark)
            return;
        *mark = 0xFF;
        sound_throttle(player, 1);
    } else {
        if (!*mark)
            return;
        *mark = 0;
        sound_throttle(player, 0);
    }
}

static void engine_sounds(int which, uint8_t player, uint16_t pressed, uint16_t held)
{
    if (g.end_ready || g.player_phase[which] != 0x06)
        return;
    SoundIfFlag40(pressed, player);
    SoundHoldByFlags(held, player);
}

/*
 * @routine 04:D040 EngineSoundsPlayer2
 * WHAT IT DOES: Player 2's engine sounds: while the engine phase is 6 and
 * the engines are not muted, SoundIfFlag40 with the buttons newly pressed
 * and SoundHoldByFlags with the buttons held.
 */
void EngineSoundsPlayer2(uint8_t player, uint16_t pressed, uint16_t held)
{
    engine_sounds(1, player, pressed, held);
}

/* @routine 04:D061 EngineSoundsPlayer1: as EngineSoundsPlayer2, for player 1. */
void EngineSoundsPlayer1(uint8_t player, uint16_t pressed, uint16_t held)
{
    engine_sounds(0, player, pressed, held);
}

/*
 * @routine 03:EC43 HandlerSoundIndex
 * WHAT IT DOES: Maps a selection handler (the word the menu keeps for a
 * racer) to its sound index: $81B9 to 0, $853D to 1, $8411 to 2, $82E5 to 3,
 * any other to 4.
 */
uint8_t HandlerSoundIndex(uint16_t handler)
{
    static const uint16_t known[4] = {0x81B9, 0x853D, 0x8411, 0x82E5};
    uint8_t i;

    for (i = 0; i < 4; i++)
        if (handler == known[i])
            return i;
    return 4;
}

/*
 * @routine 03:DCEF SoundIndicesFromHandlers
 * WHAT IT DOES: Sets the cars' sound indices from the two selection
 * handlers: $0D89 from the first, also $0D8B when a hold is set, and $0D8A
 * from the second.
 */
void SoundIndicesFromHandlers(void)
{
    g.car[0] = HandlerSoundIndex(g.selection_handler[0]);
    if (sound_hold_a || sound_hold_b)
        g.car_index_kept = g.car[0];
    g.car[1] = HandlerSoundIndex(g.selection_handler[1]);
}

/*
 * @routine 04:D533 SoundNearCarOnce
 * WHAT IT DOES: The first time it runs (mark $0E1A clear), marks it, starts
 * the near car's sound and, unless the race is frozen, plays the sound of
 * the car nearest the player when that car's record word $88 is not below
 * the player's, by its script ($876E, $8AA8 or $8990).
 */
void SoundNearCarOnce(void)
{
    uint16_t player_record, near_record, script;

    if (near_car_mark)
        return;
    near_car_mark = 0xFF;
    sound_near_car_start();
    if (g.freeze)
        return;
    player_record = fx_word(FX_PLAYER_RECORD);
    near_record = fx_word(FX_NEAR_CAR);
    if (fx_word((uint16_t)(FX_RECORD_DISTANCE + near_record)) < fx_word((uint16_t)(FX_RECORD_DISTANCE + player_record)))
        return;
    script = fx_word((uint16_t)(FX_RECORD_SCRIPT + near_record));
    if (script == 0x876E)
        sound_play(SND_NEAR_CAR_A);
    else if (script == 0x8AA8)
        sound_play(SND_NEAR_CAR_B);
    else if (script == 0x8990)
        sound_play(SND_NEAR_CAR_C);
}

/*
 * @routine 07:EDC1 NearCarSoundUpdate
 * WHAT IT DOES: Unless the engines are muted, follows the car nearest the
 * player with sound: packs its level and side into the first speed's byte;
 * when its distance band changes, gives the band, clears the no-nearest-car
 * mark and runs SoundNearCarOnce. With no nearest car (level
 * negative) it sets that mark and stops the near car's sound.
 */
void NearCarSoundUpdate(void)
{
    uint16_t level, band;

    if (g.end_ready)
        return;
    level = fx_word(FX_NEAR_LEVEL);
    if (level & 0x8000) {
        g.near_car_none = 1;
        Sound0E1AStop();
        return;
    }
    g.speed_gauge[1] = (uint8_t)(level >> 4 | fx_word(FX_NEAR_SIDE) << 4);     /* $0E47, the first speed's byte */
    band = fx_word(FX_NEAR_BAND);
    if (band == near_band_sent)
        return;
    near_band_sent = band;
    sound_near_car(band);
    g.near_car_none = 0;
    SoundNearCarOnce();
}

/*
 * @routine 04:DA20 WindowSlideUpSound
 * WHAT IT DOES: The echo off while the window slide is going up (bit 2 of
 * $0DA5), then sets $19D8 (window lines off) if it is clear.
 */
void WindowSlideUpSound(void)
{
    if (g.picture_effects & 0x04)
        sound_echo(SOUND_ECHO_NONE);
    if (!windows.bands_state)
        windows.bands_state = 1;
}
