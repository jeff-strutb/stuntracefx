/*
 * setup.h: the first launch: the game's data made from the player's own ROM.
 *
 * The game is built with none of the cartridge's data in it. The first time it is started it asks for the player's ROM
 * of Stunt Race FX, checks it by MD5, and makes its data folder:
 *
 *   srfxdata.bin    the data as the game loads it (data/formats/pack.h), the same bytes on every system
 *   cartridge.bin   the ROM without a copier's header, what the first is made from
 *   setup.txt       which conversion made the first: written last, so a folder without it is not whole
 *
 * The player's file is not needed after that. A later version of the game that wants its data otherwise makes
 * srfxdata.bin again from cartridge.bin, with nothing asked. The MD5 of the data this version wants is
 * convert/data_md5.h, and each start checks the data against it.
 *
 * Where the folder, "data", is:
 *   Windows, Linux   beside the game; where that cannot be written, %LOCALAPPDATA%\Stunt Race FX or
 *                    ~/.local/share/Stunt Race FX. A new version unpacked elsewhere copies the data of the one played
 *                    last, whose place is noted in the player's own folder
 *   macOS            ~/Library/Application Support/Stunt Race FX (inside the app it would break its signature)
 *   iOS              the app's Application Support, left out of backups
 *   Android          the app's own files that are left out of backups
 *
 * The saves (records, settings, controls) are in the game's own folder: save beside the program on Windows and Linux,
 * stunt-race-fx-save beside the app on macOS. Only where that cannot be written they are in the system's folder for
 * them, as before: %APPDATA%\stunt-race-fx, ~/.local/share/stunt-race-fx, ~/Library/Application Support/stunt-race-fx
 * (Jeff, 2026-12-28). A phone has the app's own storage alone. A copy in a new place starts with the saves of the one
 * played last, or with those an earlier version left (setup.c, saves).
 *
 * The work is here, in portable C. Each system has the screens (setup_macos.m ...) and asks for it. Paths are UTF-8. A
 * long call says how far it is and stops early, with an error, when *cancel is not zero.
 */
#ifndef SRFX_SETUP_H
#define SRFX_SETUP_H
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#define SETUP_PRODUCT  "Stunt Race FX"
#define SETUP_ROM_NAME "Stunt Race FX (USA) (Rev 1)"
#define SETUP_ROM_MD5  "128b316a74caf17fdc216b3ab46d4a9a"      /* No-Intro's, without a copier's header */

/* ---- the ROM ------------------------------------------------------------------------------ */
typedef struct {
    int  ok;                                    /* it is the dump the game is made from */
    char md5[33];                               /* the file's own, as it is */
    char note[256];                             /* what it is */
} SetupCheck;
int setup_check_rom(const char *path, SetupCheck *out);

/* ---- the start ------------------------------------------------------------------------------ */
/* before the game's window: 1 when the data is there, made now if need be, and given to the game (data/pack.h), and the
 * saves have their folder; 0 when the player has left. A start with everything in place shows nothing */
int setup_first_launch(void);

/* why the screens are shown: for the ROM; for a new version, which converts the data it has again; or for a copy in a
 * new place, which takes the other's. The last two ask for nothing */
enum { SETUP_ASK, SETUP_UPDATE, SETUP_TAKE, SETUP_READY };
int setup_look(void);                           /* finds the folder: which of them it is now, or that all is there */
typedef void (*SetupProgress)(void *ctx, double fraction, const char *status);
/* the work, on a thread of the screens' own: 1, or 0 with the reason in err and nothing left behind. rom: the file, for
 * SETUP_ASK */
int setup_work(int why, const char *rom, SetupProgress cb, void *ctx, volatile int *cancel, char *err, size_t n);
#define SETUP_STACK (16u << 20)
const char *setup_data_dir(void);
const char *setup_save_dir(void);              /* where the saves are; "" on a phone */
/* a scripted run: the ROM named beforehand (--rom FILE), and --go (or --headless), which sets up without a window and
 * goes on to play; what went wrong is then said on stderr, and the program ends. setup_options takes the first two out
 * of the arguments and returns how many are left */
extern const char *setup_given;
extern int setup_go;
int setup_options(int argc, char **argv);
int setup_plain(int why);                       /* the work without a window */

/* what the screens say, the same words everywhere */
#define SETUP_ASK_TITLE   "Your copy of the game"
#define SETUP_ASK_TEXT    "The game's data is copyrighted, so it is not included. The first time you play, it is made from your own " \
                          "ROM of the Super Nintendo cartridge: " SETUP_ROM_NAME " (.sfc or .smc)."
#define SETUP_ROM_TITLE   "Stunt Race FX: cartridge ROM"
#define SETUP_WORK_TITLE  "Setting up " SETUP_PRODUCT
#define SETUP_AGAIN_TITLE "Updating " SETUP_PRODUCT
#define SETUP_DONE_TITLE  SETUP_PRODUCT " is ready"
#define SETUP_DONE_TEXT   "Your ROM file is no longer needed to play. You can archive it or remove it from this device."
#define SETUP_FAIL_TITLE  "The setup did not finish"
#define SETUP_PLAY_TEXT   "Game controllers work as they are connected. Escape, or Select and Start together, opens the pause screen, " \
                          "where you can change the controls, switch full screen and show or hide the FPS counter."

/* ---- supplied by each system's screens -------------------------------------------------------- */
/* shows them and does the work, on the thread that keeps the windows: 1 to play, 0 when the player has left */
int setup_screens(int why);
/* the folder of the game itself where data/ can be beside it, else NULL; and the player's own, where it is else */
const char *setup_beside(void);
const char *setup_home(void);
/* the saves' folder in the game's own, or NULL where the engine's is already the app's own (a phone); the system's, for
 * when that cannot be written; and where the Builder may have left some: the i-th of SETUP_OLD_SAVES places, or NULL */
#define SETUP_OLD_SAVES 2
const char *setup_save_beside(void);
const char *setup_save_system(void);
const char *setup_old_saves(int i);

/* ---- files (files.c), on every system ---------------------------------------------------------- */
#ifdef _WIN32
#define SETUP_SEP '\\'
#else
#define SETUP_SEP '/'
#endif
FILE    *setup_fopen(const char *path, const char *mode);
uint64_t setup_file_size(const char *path);             /* 0 when there is none */
int      setup_is_dir(const char *path);
int      setup_exists(const char *path);
int      setup_mkdirs(const char *path);                /* with those above it; 1 when it is there */
int      setup_rmtree(const char *path);                /* with all in it; 1 when it is gone */
int      setup_rename(const char *from, const char *to);
int      setup_write_file(const char *path, const void *p, size_t n);
void    *setup_read_file(const char *path, size_t *n);  /* malloc'd; NULL when it cannot be read */
/* fn for each regular file in a folder, by name; 0 when the folder cannot be read */
int      setup_each_file(const char *dir, void (*fn)(void *ctx, const char *name), void *ctx);
void     setup_join(char *out, size_t n, const char *a, const char *b);
void     setup_dirname(char *out, size_t n, const char *path);
void     setup_error(char *err, size_t n, const char *fmt, ...);

typedef struct setup_md5 { uint32_t a, b, c, d; uint64_t len; uint8_t buf[64]; } setup_md5;      /* md5.c */
void setup_md5_init(setup_md5 *m);
void setup_md5_update(setup_md5 *m, const void *p, size_t n);
void setup_md5_final(setup_md5 *m, uint8_t out[16]);
void setup_md5_hex(const uint8_t d[16], char out[33]);
#endif
