/*
 * sound.h: the game's side of the sound: the command queues, what the
 * driver is told each frame, its data's loading and the sounds the game asks
 * for. The driver itself runs on the audio thread (music.h).
 */
#ifndef STUNTRACEFX_SOUND_H
#define STUNTRACEFX_SOUND_H

#include <stdint.h>

/* ---- what the game asks for (sound.c) ----
   Sounds and music by name. Each is taken by the sound's rules on the audio
   thread at their next tick, in the order asked, one every other tick (the
   pace the game's requests always had), and dropped while the sound is
   muted. A sound is someone's: the player whose car is being processed
   (g.current_player) for sound_play, the one named for sound_play_for; in a
   Battle Trax race that picks its side and, for some, its sample. The value
   of each name is the number the sound data knows it by, plus 5. */

typedef enum {
    SND_CAR_FINISHED = 0x08,        /* a car over the line (cars 0-3) */
    SND_CAR_TOUCH_A = 0x0A,         /* car contact, the record's +$56 bit 8 */
    SND_BONUS_TICK = 0x0B,          /* the time bonus tally */
    SND_CAR_TOUCH_B = 0x0D,         /* car contact, bit 9 */
    SND_BALL_HIT = 0x0E,            /* a ball struck or dropped */
    SND_LANTERN = 0x10,
    SND_FINISH_GATE = 0x11,
    SND_MENU_ACTOR = 0x13,          /* a menu's moving piece */
    SND_CAR_FINISHED_ALT = 0x15,    /* a car over the line (car 4 and up) */
    SND_IMPACT_1 = 0x16,            /* a car's impact, by force */
    SND_IMPACT_2 = 0x17,
    SND_IMPACT_3 = 0x18,
    SND_IMPACT_4 = 0x19,            /* also a menu's piece landing */
    SND_LAP_BALL_DOWN = 0x1B,
    SND_NEAR_CAR_A = 0x1D,          /* the car nearest the player, by its kind */
    SND_NEAR_CAR_C = 0x1E,
    SND_NEAR_CAR_B = 0x1F,
    SND_PART_SCRAPE = 0x23,         /* a part dragged on the course, at a rate by speed */
    SND_ZOOM = 0x24,                /* the view moving in */
    SND_BALL_DROP = 0x25,
    SND_BONUS_COUNT = 0x27,
    SND_RESULTS_WAIT = 0x28,
    SND_COURSE_RECORDS = 0x2D,
    SND_BELL_GATE = 0x2E,
    SND_ZOOM_OUT = 0x2F,            /* the view moving out, a screen left */
    SND_RESULTS_IN = 0x30,          /* the results coming, time up */
    SND_TIME_UP = 0x31,             /* time up: the race's music runs down */
    SND_COUNTER_TICK = 0x32,
    SND_FINALE_GATE = 0x33,
    SND_SCORE = 0x35,               /* a lap, a record, hits collected; the third in a race starts its finish */
    SND_GATE_FLASH = 0x36,
    SND_WHEEL = 0x38,               /* a wheel's lit spoke coming round */
    SND_RACE_OVER = 0x37,           /* a car's race over: the engines and the music stop */
    SND_MENU_OPEN = 0x39,
    SND_GLYPHS_IN = 0x3A,
    SND_EXHAUST = 0x3B,
    SND_STUNT_SCORE = 0x3C,         /* the tenth before a score starts the stunt bonus */
    SND_DAMAGE_WARNING = 0x3D,
    SND_TIME_UP_STOP = 0x3E,        /* the looping sounds end, then a sound by the engine */
    SND_COUNT = 0x3F,
    SND_BONUS_END = 0x40,
    SND_TIME_GATE = 0x41,
    SND_TIME_LOW = 0x42,
    SND_PART_OFF = 0x43,
    SND_TIME_TAKEN = 0x44,
    SND_CURSOR = 0x45,
    SND_SELECT = 0x46,
    SND_CANCEL = 0x47,
    SND_LAP_CROSSED = 0x48,
    SND_PANEL_LINE = 0x49,
    SND_PANEL_DONE = 0x4A,
    SND_PART_RETURN_A = 0x4B,
    SND_PART_RETURN_B = 0x4C,
    SND_PART_RETURN_C = 0x4D,
    SND_PART_RETURN_D = 0x4E,
    SND_RACE_END = 0x51,            /* every sound and the music stop */
    SND_CROWD = 0x52,
    SND_BREAK_GATE = 0x53,
    SND_PUSH_1 = 0x54,              /* a car pushed, by how hard; bumpers, switches, fireworks */
    SND_PUSH_2 = 0x55,
    SND_PUSH_3 = 0x56,
    SND_PUSH_4 = 0x57,
    SND_LAMP_POST = 0x58,
    SND_BOUNCE = 0x59,
    SND_BREAK = 0x5A,
    SND_CAR_WRECK = 0x5B,
    SND_LAP_LIGHT = 0x5C,
    SND_RECORD_BUTTON = 0x5E,
    SND_GATE_SLIDE = 0x5F
} Sound;

/* the music, by its number in the loaded sound */
typedef enum {
    SONG_MAIN = 1,                  /* the title's, a race's */
    SONG_WIN = 2,                   /* a race won, or finished alone */
    SONG_LOSE = 3,
    SONG_ALT = 4,                   /* the other set's */
    SONG_START = 5                  /* a race's start */
} Song;

/* the echo over the car's sounds in a tunnel */
typedef enum { SOUND_ECHO_FULL = 0x0F, SOUND_ECHO_NONE = 0x10, SOUND_ECHO_HALF = 0x11 } SoundEcho;

void sound_init(void);
void SoundReset(void);                          /* nothing waiting, unmuted, the speeds 0 */
void sound_play(Sound s);                       /* for the player being processed */
void sound_play_for(int player, Sound s);
void sound_value(int player, uint8_t value);    /* a sound by the number a table of the game's holds */
void music_play(Song s);                        /* in turn with the sounds */
void music_start(Song s);                       /* at the next tick, ahead of any waiting */
void sound_frame(void);                         /* once a frame: the speeds, and whether requests are held */

/* the sounds that follow a car while something lasts, by player */
void sound_slide(int player, int level);        /* the slide's sound: 0 none, 1-4 louder */
void sound_skid(int player, int on);
void sound_scrape(int player, int on);          /* parts touching */
void sound_engine_rise(int player, int on);     /* the engine's pitch carried up */
void sound_throttle(int player, int on);        /* the engine's pitch raised by the buttons held */
void sound_near_car_start(void);                /* the nearest car's sound, its place the first speed's byte */
void sound_near_car(int band);                  /* its distance band (0 near-7 far) */
void sound_near_car_off(void);
void sound_chime(int on);                       /* a chime gate's ringing */
void sound_echo(SoundEcho e);
void sound_pause(void);                         /* the pause: the looping sounds held, the music on */
void sound_resume(void);
void sound_quit(void);                          /* from the pause: the music stops */

extern uint8_t sound_muted;                     /* $0E4E: nothing is asked for while set */
extern uint8_t sound_hold_a, sound_hold_b;      /* $10DA, $10DC: requests are held; also pick the sets loaded */
extern uint8_t sound_alt_set_loaded;            /* $10DE: the other set has been loaded (the soft reset clears it) */
/* The speeds each frame are g.speed_gauge[1] and [0], 0 while g.end_ready is
   set: player 2's gauge (the nearest car's level and side in one-player) and
   player 1's. */

/* ---- loading (sound.c) ----
   The block lists build one image of the driver's memory. A load is
   sound_upload_begin, any of the uploads, sound_upload_end; the driver starts
   on the image at the end. */

void sound_upload_begin(void);                  /* the driver leaves for new data */
void sound_upload_cart(uint8_t bank, uint16_t addr);    /* ApuUpload */
void sound_upload_packed(uint16_t which, uint8_t bank);
void sound_upload_end(void);                    /* the driver starts on the image */

/* each of these between sound_upload_begin and sound_upload_end */
void SoundDataLoad(uint16_t which, uint8_t input);
void MusicLoadForCourse(uint8_t music);

/* whole loads: each brackets its uploads itself */
void ApuUploadBank19(void);
void CourseSoundLoad(void);
void RaceLoadSound(void);                       /* the sound part of RaceLoad */
void RaceModeSetupPickSound(void);              /* $0D8C and $0D8B from the first racer's handler */
void RaceModeSetupBattleSound(void);            /* the battle driver, for mode 2 */
void SoftResetApu(void);
void SoftResetToBootWarmSound(void);            /* the sound part of SoftResetToBootWarm */

/* ---- the sounds the game asks for (sound_effects.c) ---- */

void Sound0E1AStop(void);
uint8_t SoundFromTableD89(void);
uint8_t SoundPairFromTable(void);
void SoundAtRateForLevel(uint16_t level);
void SoundIfFlag40(uint16_t flags, uint8_t player);
void SoundHoldByFlags(uint16_t flags, uint8_t player);
void EngineSoundsPlayer1(uint8_t player, uint16_t pressed, uint16_t held);
void EngineSoundsPlayer2(uint8_t player, uint16_t pressed, uint16_t held);
uint8_t HandlerSoundIndex(uint16_t handler);
void SoundIndicesFromHandlers(void);
void SoundNearCarOnce(void);
void NearCarSoundUpdate(void);
void WindowSlideUpSound(void);

#endif
