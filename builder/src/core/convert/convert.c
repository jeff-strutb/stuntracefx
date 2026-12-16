/*
 * convert.c: the game's data from the player's ROM: each family's converter in
 * turn, and the files they write under out/data/.
 */
#include <errno.h>
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#include <direct.h>
#include <windows.h>
#else
#include <sys/stat.h>
#endif

#include "convert.h"

/* paths are UTF-8, as the builder's are */
#ifdef _WIN32
static int wide_path(const char *path, wchar_t *to, int n) { return MultiByteToWideChar(CP_UTF8, 0, path, -1, to, n) > 0; }
static int make_folder(const char *path)
{
    wchar_t w[2048];

    return wide_path(path, w, 2048) ? _wmkdir(w) : -1;
}
static FILE *open_to_write(const char *path)
{
    wchar_t w[2048];

    return wide_path(path, w, 2048) ? _wfopen(w, L"wb") : NULL;
}
#else
static int make_folder(const char *path) { return mkdir(path, 0755); }
static FILE *open_to_write(const char *path) { return fopen(path, "wb"); }
#endif

int srfx_write(SrfxConvert *c, const char *name, const void *bytes, size_t n)
{
    char path[2048];
    FILE *f;
    char *p;
    int ok;

    if ((size_t)snprintf(path, sizeof path, "%s/data/%s", c->out, name) >= sizeof path) {
        snprintf(c->err, c->errlen, "the path of data/%s is too long", name);
        return 0;
    }
    for (p = path + strlen(c->out) + 1; (p = strchr(p, '/')); *p++ = '/') {
        *p = 0;
        if (make_folder(path) && errno != EEXIST) {
            snprintf(c->err, c->errlen, "cannot make %s", path);
            return 0;
        }
    }
    f = open_to_write(path);
    ok = f && fwrite(bytes, 1, n, f) == n;
    if (f && fclose(f))
        ok = 0;
    if (!ok)
        snprintf(c->err, c->errlen, "cannot write %s", path);
    return ok;
}

int srfx_convert_all(SrfxConvert *c)
{
    return srfx_convert_tables(c) && srfx_convert_art(c) && srfx_convert_audio(c) && srfx_convert_fx(c);
}
