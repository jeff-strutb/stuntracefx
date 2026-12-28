/*
 * setup_android.c: the first launch's work (setup.c) for LaunchActivity.java and SetupActivity.java, which have the
 * screens and run it in a process of its own. The data is in the app's files that are left out of backups
 * (getNoBackupFilesDir), so that the saves, which are in its other files, still fit in one.
 */
#include <jni.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "setup.h"

#define JAVA(ret, name) JNIEXPORT ret JNICALL Java_com_strutb_stuntracefx_##name

static char s_home[1024];

const char *setup_beside(void) { return NULL; }

const char *setup_save_beside(void) { return NULL; }    /* (the engine's: the app's own storage) */
const char *setup_save_system(void) { return NULL; }
const char *setup_old_saves(int i) { (void)i; return NULL; }

const char *setup_home(void)
{
    const char *e = getenv("SRFX_HOME");
    if (!s_home[0] && e)                        /* the game's own process: GameActivity.java says */
        snprintf(s_home, sizeof s_home, "%s", e);
    return s_home[0] ? s_home : NULL;
}

/* The game was started without its data being as it should: LaunchActivity sees to that, but the system can bring the
 * game back by itself after an update. Then it is made again; what needs the player waits for the next start */
int setup_screens(int why)
{
    return why != SETUP_ASK && setup_plain(why);
}

static void take(JNIEnv *env, jstring j, char *out, size_t n)
{
    const char *s = j ? (*env)->GetStringUTFChars(env, j, NULL) : NULL;
    snprintf(out, n, "%s", s ? s : "");
    if (s)
        (*env)->ReleaseStringUTFChars(env, j, s);
}

/* what is to be done (setup.h: SETUP_ASK...); home is the app's folder for such files */
JAVA(jint, LaunchActivity_look)(JNIEnv *env, jclass cls, jstring home)
{
    (void)cls;
    take(env, home, s_home, sizeof s_home);
    return setup_look();
}

/* the pages' words, the same as on the other systems */
JAVA(jobjectArray, SetupActivity_words)(JNIEnv *env, jclass cls)
{
    static const char *const k[] = { SETUP_ASK_TITLE, SETUP_ASK_TEXT, SETUP_WORK_TITLE, SETUP_AGAIN_TITLE, SETUP_DONE_TITLE, SETUP_DONE_TEXT,
                                     SETUP_FAIL_TITLE, SETUP_ROM_TITLE, SETUP_ROM_MD5 };
    int i, n = (int)(sizeof k / sizeof *k);
    jobjectArray a = (*env)->NewObjectArray(env, n, (*env)->FindClass(env, "java/lang/String"), NULL);
    (void)cls;
    for (i = 0; i < n; i++)
        (*env)->SetObjectArrayElement(env, a, i, (*env)->NewStringUTF(env, k[i]));
    return a;
}

/* { "1" or "0", the MD5, a note } */
JAVA(jobjectArray, SetupActivity_check)(JNIEnv *env, jclass cls, jstring path)
{
    SetupCheck c;
    char p[64];
    jobjectArray a = (*env)->NewObjectArray(env, 3, (*env)->FindClass(env, "java/lang/String"), NULL);
    (void)cls;
    memset(&c, 0, sizeof c);
    take(env, path, p, sizeof p);
    setup_check_rom(p, &c);
    (*env)->SetObjectArrayElement(env, a, 0, (*env)->NewStringUTF(env, c.ok ? "1" : "0"));
    (*env)->SetObjectArrayElement(env, a, 1, (*env)->NewStringUTF(env, c.md5));
    (*env)->SetObjectArrayElement(env, a, 2, (*env)->NewStringUTF(env, c.note));
    return a;
}

typedef struct told { JNIEnv *env; jclass cls; jmethodID m; } told;
static volatile int s_cancel;

static void progress(void *ctx, double f, const char *s)
{
    told *t = (told *)ctx;
    jstring j = s ? (*t->env)->NewStringUTF(t->env, s) : NULL;
    (*t->env)->CallStaticVoidMethod(t->env, t->cls, t->m, (jdouble)f, j);
    if (j)
        (*t->env)->DeleteLocalRef(t->env, j);
}

JAVA(void, SetupActivity_cancel)(JNIEnv *env, jclass cls) { (void)env, (void)cls; s_cancel = 1; }

/* on a thread of SETUP_STACK; null when done, else why not. rom: "fd:12", for SETUP_ASK */
JAVA(jstring, SetupActivity_run)(JNIEnv *env, jclass cls, jint why, jstring rom)
{
    char f[64], err[1024];
    told t = { env, cls, (*env)->GetStaticMethodID(env, cls, "progress", "(DLjava/lang/String;)V") };
    take(env, rom, f, sizeof f);
    s_cancel = 0;
    return setup_work(why, f, progress, &t, &s_cancel, err, sizeof err) ? NULL : (*env)->NewStringUTF(env, err);
}
