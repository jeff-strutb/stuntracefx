/*
 * setup.c: the player's ROM made into the game's data folder, and that folder and the saves' found again (setup.h).
 *
 * The folder is made beside its place (data.new) and renamed when it is whole, so a setup that stops partway, or an
 * app closed in the middle of one, leaves the old data or none.
 */
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <pthread.h>
#endif

#include "convert/convert.h"
#include "convert/data_md5.h"
#include "data/pack.h"
#include "setup.h"

#define DATA "srfxdata.bin"
#define KEPT "cartridge.bin"
#define DONE "setup.txt"
enum { ROM_SIZE = 0x100000, COPIER_HEADER = 0x200, TITLE_AT = 0x7FC0 };

/* ---- the ROM ------------------------------------------------------------------------------ */
static void md5_of(const uint8_t *p, size_t n, char hex[33])
{
    setup_md5 m;
    uint8_t d[16];

    setup_md5_init(&m);
    setup_md5_update(&m, p, n);
    setup_md5_final(&m, d);
    setup_md5_hex(d, hex);
}

/* the ROM, read, without a copier's header, when it is the dump the game is made from; else NULL. What it is, in out */
static uint8_t *load_rom(const char *path, SetupCheck *out)
{
    size_t n = 0, skip;
    uint8_t *r;
    char md5[33];

    memset(out, 0, sizeof *out);
    if (setup_file_size(path) > 16 * (uint64_t)ROM_SIZE) {          /* (not read whole to say so) */
        snprintf(out->note, sizeof out->note, "This is not " SETUP_ROM_NAME " (a 1 MB SNES ROM).");
        return NULL;
    }
    if (!(r = setup_read_file(path, &n))) {
        snprintf(out->note, sizeof out->note, "The file could not be read.");
        return NULL;
    }
    md5_of(r, n, out->md5);
    skip = n == ROM_SIZE + COPIER_HEADER ? COPIER_HEADER : 0;
    md5_of(r + skip, n - skip, md5);
    if (n - skip == ROM_SIZE && !strcmp(md5, SETUP_ROM_MD5)) {
        out->ok = 1;
        if (skip) {
            memmove(r, r + skip, ROM_SIZE);
            snprintf(out->note, sizeof out->note, SETUP_ROM_NAME ", with a copier's 512-byte header: without it, its MD5 is %s.", md5);
        } else {
            snprintf(out->note, sizeof out->note, SETUP_ROM_NAME ".");
        }
        return r;
    }
    if (n > 4 && !memcmp(r, "PK\3\4", 4))
        snprintf(out->note, sizeof out->note, "This is a zip: unzip it and choose the ROM that is in it.");
    else if (n - skip == ROM_SIZE && (!memcmp(r + skip + TITLE_AT, "STUNT RACE FX", 13) || !memcmp(r + skip + TITLE_AT, "WILD TRAX", 9)))
        snprintf(out->note, sizeof out->note, "This is another version of the game, or a changed copy. Only " SETUP_ROM_NAME " is supported: "
                 "the first release (Rev 0) and the European and Japanese cartridges are not yet.");
    else
        snprintf(out->note, sizeof out->note, "This is not " SETUP_ROM_NAME " (a 1 MB SNES ROM).");
    free(r);
    return NULL;
}

int setup_check_rom(const char *path, SetupCheck *out)
{
    free(load_rom(path, out));
    return out->ok;
}

/* ---- the folder -------------------------------------------------------------------------- */
enum { NONE, OLD, READY };                  /* no data; another version of the game converted it; play */
static char s_dir[2048];                    /* the data folder */
static char s_from[2048];                   /* another copy's, to be taken */
static uint8_t *s_pack;                     /* this version's data, whole and checked */

const char *setup_data_dir(void) { return s_dir; }

static uint64_t size_in(const char *dir, const char *name)
{
    char p[2300];

    setup_join(p, sizeof p, dir, name);
    return setup_file_size(p);
}

static int state(const char *dir)
{
    char p[2300], *t;
    size_t n = 0;
    int same;

    if (size_in(dir, KEPT) != ROM_SIZE)
        return NONE;
    setup_join(p, sizeof p, dir, DONE);
    if (!(t = setup_read_file(p, &n)))
        return OLD;
    same = n >= 6 + 32 && !memcmp(t, "build=", 6) && !memcmp(t + 6, SRFX_DATA_MD5, 32);
    free(t);
    return same && size_in(dir, DATA) == SRFX_DATA_SIZE ? READY : OLD;
}

static int can_write(const char *dir)
{
    char p[2300];
    int ok;

    setup_join(p, sizeof p, dir, ".stunt-race-fx-write");
    ok = setup_mkdirs(dir) && setup_write_file(p, "x", 1);
    setup_rmtree(p);
    return ok;
}

/* the player's own notes, of the folders played from last */
#define NOTE_DATA "data-folder.txt"
#define NOTE_SAVES "save-folder.txt"

static int noted(const char *name, char *out, size_t n)
{
    char p[2300], *t;
    size_t k = 0;

    if (!setup_home())
        return 0;
    setup_join(p, sizeof p, setup_home(), name);
    if (!(t = setup_read_file(p, &k)))
        return 0;
    if (k >= n)
        k = 0;
    memcpy(out, t, k);
    out[k] = 0;
    free(t);
    return k > 0;
}

static void note(const char *name, const char *dir)
{
    char p[2300], was[2048];

    if (!setup_home() || (noted(name, was, sizeof was) && !strcmp(was, dir)) || !setup_mkdirs(setup_home()))
        return;
    setup_join(p, sizeof p, setup_home(), name);
    setup_write_file(p, dir, strlen(dir));
}

static void find(void)
{
    const char *e = getenv("SRFX_DATADIR"), *beside = setup_beside(), *home = setup_home();
    char own[2048] = "";

    if (e && e[0]) {
        snprintf(s_dir, sizeof s_dir, "%s", e);
        return;
    }
    if (home)
        setup_join(own, sizeof own, home, "data");
    if (!beside) {
        snprintf(s_dir, sizeof s_dir, "%s", own);
        return;
    }
    setup_join(s_dir, sizeof s_dir, beside, "data");
    if (state(s_dir) == NONE && own[0] && (state(own) != NONE || !can_write(beside)))
        snprintf(s_dir, sizeof s_dir, "%s", own);
}

/* ---- the saves ----------------------------------------------------------------------------- */
#define CARRIED ".carried-over"             /* the engine's own mark, of a folder that has had an older one's files */

static int is_save(const char *name)
{
    size_t n = strlen(name);

    return name[0] != '.' && strcmp(name, "log.txt") && !(n >= 4 && !strcmp(name + n - 4, ".new"));
}

typedef struct { const char *from, *to; int found, failed; } Carry;

static void carry_one(void *ctx, const char *name)
{
    Carry *c = ctx;
    char p[2300], t[2300];
    size_t n = 0;
    void *d;

    if (!is_save(name))
        return;
    c->found++;
    if (!c->to)
        return;
    setup_join(t, sizeof t, c->to, name);
    if (setup_exists(t))                        /* (never overwritten) */
        return;
    setup_join(p, sizeof p, c->from, name);
    if ((d = setup_read_file(p, &n)) && !setup_write_file(t, d, n)) {
        setup_rmtree(t);
        c->failed++;
    }
    free(d);
}

/* where they may be: that of the copy played last, those of the Builder's games, the system's; NULL or "" for none */
static const char *source(int i)
{
    static char last[2048];

    if (i == 0)
        return noted(NOTE_SAVES, last, sizeof last) ? last : "";
    return i <= SETUP_OLD_SAVES ? setup_old_saves(i - 1) : setup_save_system();
}

/* a folder new to the game gets those of the first place that has any; they stay where they were too */
static void carry_saves(const char *dir)
{
    char mark[2300];
    const char *from;
    int i;

    setup_join(mark, sizeof mark, dir, CARRIED);
    if (setup_exists(mark))
        return;
    for (i = 0; i < SETUP_OLD_SAVES + 2; i++) {
        Carry c = { from = source(i), NULL, 0, 0 };

        if (!from || !from[0] || !strcmp(from, dir) || !setup_each_file(from, carry_one, &c) || !c.found)
            continue;
        c.to = dir;
        setup_each_file(from, carry_one, &c);
        fprintf(stderr, "Stunt Race FX: the saves in %s are carried over into %s\n", from, dir);
        if (c.failed)                           /* (the rest at the next start) */
            return;
        break;
    }
    setup_write_file(mark, "", 0);
}

static const char *s_saves = "";
const char *setup_save_dir(void) { return s_saves; }

/* the engine is told the folder */
static void saves(void)
{
    const char *dir = setup_save_beside(), *e = getenv("PORT_SAVEDIR");

    if (e && e[0]) {
        s_saves = e;
        return;
    }
    if (!dir)
        return;
    if (!can_write(dir)) {
        fprintf(stderr, "Stunt Race FX: %s cannot be written, so the saves are in the system's folder\n", dir);
        if (!(dir = setup_save_system()) || !can_write(dir))
            return;
    }
    carry_saves(dir);
    note(NOTE_SAVES, dir);
#ifdef _WIN32
    _putenv_s("PORT_SAVEDIR", dir);
#else
    setenv("PORT_SAVEDIR", dir, 1);
#endif
    s_saves = dir;
}

/* ---- the work ----------------------------------------------------------------------------- */
typedef struct {
    SetupProgress cb;
    void *ctx;
    volatile int *cancel;
    char *err;
    size_t n;
} Job;

static void say(Job *j, double f, const char *s)
{
    if (j->cb)
        j->cb(j->ctx, f, s);
}

static int go_on(Job *j)
{
    if (!j->cancel || !*j->cancel)
        return 1;
    setup_error(j->err, j->n, "The setup was stopped.");
    return 0;
}

static int put(Job *j, const char *dir, const char *name, const void *p, size_t n)
{
    char path[2300];

    setup_join(path, sizeof path, dir, name);
    if (setup_write_file(path, p, n))
        return 1;
    setup_error(j->err, j->n, "%s could not be written. Is there enough free space? The game's data takes about 10 MB.", path);
    return 0;
}

static int is_the_data(const uint8_t *p, size_t n, char md5[33])
{
    md5_of(p, n, md5);
    return n == SRFX_DATA_SIZE && !strcmp(md5, SRFX_DATA_MD5);
}

/* the ROM made into the data, s_pack, which is always the same */
static int convert(Job *j, const uint8_t *rom)
{
    char md5[33];
    SrfxConvert c = { .rom = rom, .rom_size = ROM_SIZE, .err = j->err, .errlen = j->n };

    say(j, 0.3, "Converting the game's data");
    if (!srfx_convert_all(&c)) {
        free(c.pack);
        return 0;
    }
    if (!is_the_data(c.pack, c.pack_size, md5)) {
        setup_error(j->err, j->n, "The converted data is not what it should be (its MD5 is %s, not %s).", md5, SRFX_DATA_MD5);
        free(c.pack);
        return 0;
    }
    free(s_pack);
    s_pack = c.pack;
    return go_on(j);
}

/* the data and, last of all, setup.txt */
static int put_data(Job *j, const char *dir)
{
    static const char t[] = "build=" SRFX_DATA_MD5 "\n";
    char p[2300];

    setup_join(p, sizeof p, dir, DONE);
    setup_rmtree(p);
    say(j, 0.8, "Writing the game's data");
    return put(j, dir, DATA, s_pack, SRFX_DATA_SIZE) && put(j, dir, DONE, t, sizeof t - 1);
}

/* the new folder into its place; the old one stays until it is there */
static int place(Job *j, const char *made)
{
    char old[2100];

    snprintf(old, sizeof old, "%s.old", s_dir);
    setup_rmtree(old);
    if (setup_exists(s_dir) && !setup_rename(s_dir, old)) {
        setup_error(j->err, j->n, "%s could not be replaced. Is a file in it open?", s_dir);
        return 0;
    }
    if (!setup_rename(made, s_dir)) {
        setup_rename(old, s_dir);
        setup_error(j->err, j->n, "%s could not be written.", s_dir);
        return 0;
    }
    setup_rmtree(old);
    return 1;
}

static int new_folder(Job *j, char *made, size_t n)
{
    snprintf(made, n, "%s.new", s_dir);
    setup_rmtree(made);
    if (setup_mkdirs(made))
        return 1;
    setup_error(j->err, j->n, "The folder %s could not be made.", made);
    return 0;
}

static int make(Job *j, const char *path)
{
    char made[2100];
    SetupCheck c;
    uint8_t *rom;
    int ok;

    say(j, 0.05, "Reading the ROM");
    if (!(rom = load_rom(path, &c))) {
        setup_error(j->err, j->n, "%s", c.note);
        return 0;
    }
    ok = go_on(j) && new_folder(j, made, sizeof made);
    if (ok) {
        ok = put(j, made, KEPT, rom, ROM_SIZE) && convert(j, rom) && put_data(j, made) && go_on(j) && place(j, made);
        if (!ok)
            setup_rmtree(made);
    }
    free(rom);
    return ok;
}

/* the data converted again, for this version or because it was damaged, from the ROM kept in the folder */
static int update(Job *j)
{
    char p[2300];
    SetupCheck c;
    uint8_t *rom;
    int ok;

    say(j, 0.05, "Reading the game's data");
    setup_join(p, sizeof p, s_dir, KEPT);
    if (!(rom = load_rom(p, &c))) {
        setup_error(j->err, j->n, "The game's data is damaged. It has to be made from your ROM again.");
        return 0;
    }
    ok = convert(j, rom) && put_data(j, s_dir);
    free(rom);
    return ok;
}

/* the ROM kept by the copy played before this one, which keeps its own; the data is made from it as for an update */
static int take(Job *j)
{
    char made[2100], p[2300];
    size_t n = 0;
    void *rom;
    int ok;

    say(j, 0.05, "Bringing the game's data from the version you had");
    setup_join(p, sizeof p, s_from, KEPT);
    if (!(rom = setup_read_file(p, &n))) {
        setup_error(j->err, j->n, "%s could not be read.", p);
        return 0;
    }
    ok = new_folder(j, made, sizeof made);
    if (ok && !(ok = put(j, made, KEPT, rom, n) && place(j, made)))
        setup_rmtree(made);
    free(rom);
    return ok && update(j);
}

int setup_work(int why, const char *rom, SetupProgress cb, void *ctx, volatile int *cancel, char *err, size_t n)
{
    Job j = { cb, ctx, cancel, err, n };
    int ok;

    if (err && n)
        err[0] = 0;
    say(&j, 0, "Starting");
    ok = why == SETUP_UPDATE ? update(&j) : why == SETUP_TAKE ? take(&j) : make(&j, rom);
    if (ok)
        say(&j, 1, "Done");
    return ok;
}

/* ---- a scripted run (--go): no window, what it does is said on stderr ------------------------ */
const char *setup_given;
int setup_go;
static int s_plain_why, s_plain_ok;

int setup_options(int argc, char **argv)
{
    int i, n = 0, screens = getenv("SRFX_SNAPSHOT") != NULL;   /* (the screens, by themselves, before a headless game too) */

    for (i = 0; i < argc; i++) {
        if (!strcmp(argv[i], "--rom") && i + 1 < argc) {
            setup_given = argv[++i];
        } else if (!strcmp(argv[i], "--go")) {
            setup_go = 1;
        } else {
            setup_go |= !strcmp(argv[i], "--headless") && !screens;
            argv[n++] = argv[i];
        }
    }
    argv[n] = NULL;
    return n;
}

static void told(void *ctx, double f, const char *what)
{
    (void)ctx;
    if (what)
        fprintf(stderr, "setup: %3d%%  %s\n", (int)(f * 100), what);
}

#ifdef _WIN32
static DWORD WINAPI plain_main(LPVOID p)
#else
static void *plain_main(void *p)
#endif
{
    char err[1024];

    (void)p;
    s_plain_ok = setup_work(s_plain_why, setup_given, told, NULL, NULL, err, sizeof err);
    if (!s_plain_ok)
        fprintf(stderr, "setup: %s\n", err);
    return 0;
}

int setup_plain(int why)
{
    s_plain_why = why;
    if (why == SETUP_ASK && !setup_given) {
        fprintf(stderr, "setup: a run without a window needs --rom FILE the first time\n");
        return 0;
    }
#ifdef _WIN32
    {
        HANDLE h = CreateThread(NULL, SETUP_STACK, plain_main, NULL, STACK_SIZE_PARAM_IS_A_RESERVATION, NULL);

        if (h) {
            WaitForSingleObject(h, INFINITE);
            CloseHandle(h);
        }
    }
#else
    {
        pthread_attr_t a;
        pthread_t t;

        pthread_attr_init(&a);
        pthread_attr_setstacksize(&a, SETUP_STACK);
        if (pthread_create(&t, &a, plain_main, NULL) == 0)
            pthread_join(t, NULL);
        pthread_attr_destroy(&a);
    }
#endif
    return s_plain_ok;
}

/* ---- the start ---------------------------------------------------------------------------- */
int setup_look(void)
{
    char p[2300], md5[33];
    size_t n = 0;
    int now;

    find();
    now = state(s_dir);
    if (now == READY && !s_pack) {              /* whole, by its MD5: 9 MB, read for the game anyway */
        setup_join(p, sizeof p, s_dir, DATA);
        s_pack = setup_read_file(p, &n);
        if (!s_pack || !is_the_data(s_pack, n, md5)) {
            free(s_pack);
            s_pack = NULL;
            now = OLD;
        }
    }
    if (now == READY)
        return SETUP_READY;
    if (now == OLD)
        return SETUP_UPDATE;
    return setup_beside() && noted(NOTE_DATA, s_from, sizeof s_from) && strcmp(s_from, s_dir) && state(s_from) != NONE
        ? SETUP_TAKE : SETUP_ASK;
}

int setup_first_launch(void)
{
    int why;

    saves();
    why = setup_look();
    if (why != SETUP_READY) {
        if (!(setup_go ? setup_plain(why) : setup_screens(why)))
            return 0;
        if (setup_look() != SETUP_READY)        /* (and reads what another process made: Android's) */
            return 0;
    }
    if (setup_beside())
        note(NOTE_DATA, s_dir);
    data_pack_give(s_pack, SRFX_DATA_SIZE);
    s_pack = NULL;
    return 1;
}
