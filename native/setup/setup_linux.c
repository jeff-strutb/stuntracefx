/*
 * setup_linux.c: the first launch's window on Linux (GTK 3), on a desktop or a Steam Deck; the work is setup.c.
 *
 *   1 the player's ROM, checked by MD5 as it is chosen
 *   2 the data made from it, with progress
 *   3 ready: the ROM can be put away; the game can be added to the desktop's applications, where Steam's Add a
 *     Non-Steam Game finds it; Play
 *
 * After an update, or in a copy of the game unpacked in a new place, there is only 2, and the game starts by itself. The
 * game's own window comes after this one, in the same run of the program.
 *
 * GTK is opened with dlopen rather than linked, as the engine opens X11, ALSA and Vulkan, and only here: the game itself
 * runs without it. On a system that has none a plain X11 window says so. SRFX_SNAPSHOT=1 goes on by itself.
 */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <limits.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "setup.h"

/* ---- GTK 3, GLib and GObject, the calls this uses ------------------------------------- */
typedef void W;                          /* any GtkWidget, GtkWindow, GtkBox ... */
typedef int gboolean;
typedef int (*GSourceFunc)(void *);
typedef void (*GCallback)(void);

#define GTK_WINDOW_TOPLEVEL 0
#define GTK_ORIENTATION_HORIZONTAL 0
#define GTK_ORIENTATION_VERTICAL 1
#define GTK_FILE_CHOOSER_ACTION_OPEN 0
#define GTK_RESPONSE_ACCEPT (-3)
#define GTK_RESPONSE_CANCEL (-6)
#define GTK_DIALOG_MODAL 1
#define GTK_MESSAGE_INFO 0
#define GTK_MESSAGE_ERROR 3
#define GTK_BUTTONS_OK 1
#define PANGO_ELLIPSIZE_MIDDLE 2
#define GTK_ALIGN_END 2

static struct {
    gboolean (*init_check)(int *, char ***);
    W *(*window_new)(int);
    void (*window_set_title)(W *, const char *);
    void (*window_set_default_size)(W *, int, int);
    void (*window_set_resizable)(W *, gboolean);
    gboolean (*window_set_icon_from_file)(W *, const char *, void **);
    void (*container_add)(W *, W *);
    void (*container_set_border_width)(W *, unsigned);
    W *(*box_new)(int, int);
    void (*box_pack_start)(W *, W *, gboolean, gboolean, unsigned);
    void (*box_pack_end)(W *, W *, gboolean, gboolean, unsigned);
    W *(*label_new)(const char *);
    void (*label_set_markup)(W *, const char *);
    void (*label_set_text)(W *, const char *);
    void (*label_set_line_wrap)(W *, gboolean);
    void (*label_set_xalign)(W *, float);
    void (*label_set_max_width_chars)(W *, int);
    void (*label_set_selectable)(W *, gboolean);
    W *(*button_new_with_label)(const char *);
    void (*widget_set_sensitive)(W *, gboolean);
    void (*widget_set_halign)(W *, int);
    void (*widget_show_all)(W *);
    void (*label_set_ellipsize)(W *, int);
    void (*label_set_width_chars)(W *, int);
    gboolean (*main_iteration_do)(gboolean);
    gboolean (*events_pending)(void);
    void (*window_present)(W *);
    void (*widget_destroy)(W *);
    void (*widget_grab_default)(W *);
    void (*widget_set_can_default)(W *, gboolean);
    W *(*progress_bar_new)(void);
    void (*progress_bar_set_fraction)(W *, double);
    W *(*file_chooser_dialog_new)(const char *, W *, int, const char *, ...);
    char *(*file_chooser_get_filename)(W *);
    void (*file_chooser_add_filter)(W *, void *);
    void *(*file_filter_new)(void);
    void (*file_filter_set_name)(void *, const char *);
    void (*file_filter_add_pattern)(void *, const char *);
    int (*dialog_run)(W *);
    W *(*message_dialog_new)(W *, int, int, int, const char *, ...);
    unsigned long (*signal_connect_data)(void *, const char *, GCallback, void *, void *, int);
    unsigned (*idle_add)(GSourceFunc, void *);
    void (*g_free)(void *);
    char *(*markup_escape_text)(const char *, long);
} gtk;

static int gtk_load(void)
{
    void *g = dlopen("libgtk-3.so.0", RTLD_NOW | RTLD_GLOBAL);
    void *glib = dlopen("libglib-2.0.so.0", RTLD_NOW | RTLD_GLOBAL);
    void *gobj = dlopen("libgobject-2.0.so.0", RTLD_NOW | RTLD_GLOBAL);
    int ok = 1;
    if (!g || !glib || !gobj)
        return 0;
#define F(field, lib, name) ok &= (*(void **)&gtk.field = dlsym(lib, name)) != NULL
    F(init_check, g, "gtk_init_check");
    F(window_new, g, "gtk_window_new");
    F(window_set_title, g, "gtk_window_set_title");
    F(window_set_default_size, g, "gtk_window_set_default_size");
    F(window_set_resizable, g, "gtk_window_set_resizable");
    F(window_set_icon_from_file, g, "gtk_window_set_icon_from_file");
    F(container_add, g, "gtk_container_add");
    F(container_set_border_width, g, "gtk_container_set_border_width");
    F(box_new, g, "gtk_box_new");
    F(box_pack_start, g, "gtk_box_pack_start");
    F(box_pack_end, g, "gtk_box_pack_end");
    F(label_new, g, "gtk_label_new");
    F(label_set_markup, g, "gtk_label_set_markup");
    F(label_set_text, g, "gtk_label_set_text");
    F(label_set_line_wrap, g, "gtk_label_set_line_wrap");
    F(label_set_xalign, g, "gtk_label_set_xalign");
    F(label_set_max_width_chars, g, "gtk_label_set_max_width_chars");
    F(label_set_selectable, g, "gtk_label_set_selectable");
    F(button_new_with_label, g, "gtk_button_new_with_label");
    F(widget_set_sensitive, g, "gtk_widget_set_sensitive");
    F(widget_set_halign, g, "gtk_widget_set_halign");
    F(widget_show_all, g, "gtk_widget_show_all");
    F(label_set_ellipsize, g, "gtk_label_set_ellipsize");
    F(label_set_width_chars, g, "gtk_label_set_width_chars");
    F(main_iteration_do, g, "gtk_main_iteration_do");
    F(events_pending, g, "gtk_events_pending");
    F(window_present, g, "gtk_window_present");
    F(widget_destroy, g, "gtk_widget_destroy");
    F(widget_grab_default, g, "gtk_widget_grab_default");
    F(widget_set_can_default, g, "gtk_widget_set_can_default");
    F(progress_bar_new, g, "gtk_progress_bar_new");
    F(progress_bar_set_fraction, g, "gtk_progress_bar_set_fraction");
    F(file_chooser_dialog_new, g, "gtk_file_chooser_dialog_new");
    F(file_chooser_get_filename, g, "gtk_file_chooser_get_filename");
    F(file_chooser_add_filter, g, "gtk_file_chooser_add_filter");
    F(file_filter_new, g, "gtk_file_filter_new");
    F(file_filter_set_name, g, "gtk_file_filter_set_name");
    F(file_filter_add_pattern, g, "gtk_file_filter_add_pattern");
    F(dialog_run, g, "gtk_dialog_run");
    F(message_dialog_new, g, "gtk_message_dialog_new");
    F(signal_connect_data, gobj, "g_signal_connect_data");
    F(idle_add, glib, "g_idle_add");
    F(g_free, glib, "g_free");
    F(markup_escape_text, glib, "g_markup_escape_text");
#undef F
    return ok;
}

#define on(w, sig, fn, data) gtk.signal_connect_data((w), (sig), (GCallback)(void (*)(void))(fn), (data), NULL, 0)

/* ---- the folders ------------------------------------------------------------------------------ */
const char *setup_beside(void)
{
    static char here[PATH_MAX];
    ssize_t n;
    char *s;
    if (here[0])
        return here;
    if ((n = readlink("/proc/self/exe", here, sizeof here - 1)) <= 0) {
        here[0] = 0;
        return NULL;
    }
    here[n] = 0;
    if ((s = strrchr(here, '/')) != NULL && s != here)
        *s = 0;
    return here;
}

/* `in`, in the folder for programs' data in the player's home */
static const char *data_home(const char *in, char *dir, size_t n)
{
    const char *xdg = getenv("XDG_DATA_HOME"), *home = getenv("HOME");
    if (xdg && xdg[0] == '/')
        snprintf(dir, n, "%s/%s", xdg, in);
    else if (home && home[0])
        snprintf(dir, n, "%s/.local/share/%s", home, in);
    else
        return NULL;
    return dir;
}

const char *setup_home(void)
{
    static char dir[PATH_MAX];
    return dir[0] ? dir : data_home(SETUP_PRODUCT, dir, sizeof dir);
}

const char *setup_save_beside(void)
{
    static char dir[PATH_MAX + 8];
    if (!dir[0] && setup_beside())
        setup_join(dir, sizeof dir, setup_beside(), "save");
    return dir[0] ? dir : NULL;
}

const char *setup_save_system(void)
{
    static char dir[PATH_MAX];
    return dir[0] ? dir : data_home("stunt-race-fx", dir, sizeof dir);
}

/* where the Builder made the game unless told otherwise */
const char *setup_old_saves(int i)
{
    static char dir[PATH_MAX];
    const char *home = getenv("HOME");
    if (i || !home)
        return NULL;
    snprintf(dir, sizeof dir, "%s/Games/" SETUP_PRODUCT "/save", home);
    return dir;
}

/* ---- state ------------------------------------------------------------------------------------- */
static W *s_wnd, *s_page, *s_buttons, *s_bar, *s_status, *s_go, *s_stop, *s_line;
static int s_why, s_working, s_leaving, s_answer;       /* s_answer: -1 while it is open */
static int s_ok, s_checking, s_checked, s_result;
static SetupCheck s_check;                              /* s_rom's, once s_checked */
static volatile int s_cancel;
static char s_rom[PATH_MAX], s_err[1024];
static pthread_mutex_t s_lock = PTHREAD_MUTEX_INITIALIZER;      /* over the next two */
static char s_status_text[256];
static double s_fraction;

/* ---- layout ----------------------------------------------------------------------------------- */
static void clear_page(void)
{
    if (s_page)
        gtk.widget_destroy(s_page);
    s_page = gtk.box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk.container_add(s_wnd, s_page);
    s_buttons = gtk.box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk.widget_set_halign(s_buttons, GTK_ALIGN_END);
    gtk.box_pack_end(s_page, s_buttons, 0, 0, 0);
    s_bar = s_status = s_go = s_stop = s_line = NULL;
}

/* the format's one %s is given escaped */
static void markup(W *label, const char *fmt, const char *s)
{
    char raw[8192], *e = gtk.markup_escape_text(s, -1);
    snprintf(raw, sizeof raw, fmt, e);
    gtk.g_free(e);
    gtk.label_set_markup(label, raw);
}

static W *text(const char *fmt, const char *s)
{
    W *l = gtk.label_new(NULL);
    markup(l, fmt, s);
    gtk.label_set_line_wrap(l, 1);
    gtk.label_set_width_chars(l, 62);
    gtk.label_set_max_width_chars(l, 70);
    gtk.label_set_xalign(l, 0);
    gtk.box_pack_start(s_page, l, 0, 0, 0);
    return l;
}
#define TITLE "<span size='x-large' weight='bold'>%s</span>"

static void path(const char *p)
{
    W *l = text("<tt>%s</tt>", p);
    gtk.label_set_line_wrap(l, 0);
    gtk.label_set_ellipsize(l, PANGO_ELLIPSIZE_MIDDLE);
    gtk.label_set_selectable(l, 1);
}

static W *button(const char *label, void (*fn)(void), int def)
{
    W *b = gtk.button_new_with_label(label);
    on(b, "clicked", fn, NULL);
    gtk.box_pack_start(s_buttons, b, 0, 0, 0);
    if (def) {
        gtk.widget_set_can_default(b, 1);
        gtk.widget_grab_default(b);
    }
    return b;
}

static void show(void) { gtk.widget_show_all(s_wnd); }

static void message(int type, const char *msg)
{
    W *d = gtk.message_dialog_new(s_wnd, GTK_DIALOG_MODAL, type, GTK_BUTTONS_OK, "%s", msg);
    gtk.dialog_run(d);
    gtk.widget_destroy(d);
}

static void thread(void *(*fn)(void *), void *arg, size_t stack)
{
    pthread_attr_t a;
    pthread_t t;
    pthread_attr_init(&a);
    if (stack)
        pthread_attr_setstacksize(&a, stack);
    pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED);
    pthread_create(&t, &a, fn, arg);
    pthread_attr_destroy(&a);
}

/* ---- leaving ------------------------------------------------------------------------------------ */
static void stop(void)
{
    s_cancel = 1;
    if (s_stop)
        gtk.widget_set_sensitive(s_stop, 0);
    if (s_status)
        gtk.label_set_text(s_status, "Stopping...");
}

/* the window closed: a setup under way is stopped first, and cleans up after itself */
static void leave(void)
{
    if (s_working) {
        s_leaving = 1;
        stop();
    } else {
        s_answer = 0;
    }
}
static gboolean on_delete(void) { leave(); return 1; }
static void play(void) { s_answer = 1; }

/* ---- 1: the ROM --------------------------------------------------------------------------------------- */
static void setup(int why);

static void show_rom(void)
{
    const char *name = strrchr(s_rom, '/') ? strrchr(s_rom, '/') + 1 : s_rom;
    char t[PATH_MAX + 512];
    if (s_line && s_rom[0]) {
        if (!s_checked) {
            snprintf(t, sizeof t, "%s: checking...", name);
            markup(s_line, "<tt>%s</tt>", t);
        } else {
            snprintf(t, sizeof t, "%s\nYour file's MD5  %s  %s\n%s", name, s_check.md5, s_ok ? "✓ matches" : "✗ does not match", s_check.note);
            markup(s_line, s_ok ? "<span foreground='#2a9d4a'><tt>%s</tt></span>" : "<span foreground='#d03030'><tt>%s</tt></span>", t);
        }
    }
    if (s_go)
        gtk.widget_set_sensitive(s_go, s_ok && !s_checking);
}

typedef struct { char path[PATH_MAX]; SetupCheck c; } CheckJob;

static int checked(void *p)
{
    CheckJob *j = p;
    s_checking--;
    if (!strcmp(j->path, s_rom)) {              /* (else another was chosen since) */
        s_check = j->c;
        s_ok = j->c.ok;
        s_checked = 1;
    }
    free(j);
    show_rom();
    if (getenv("SRFX_SNAPSHOT") && s_go && s_ok && !s_checking)
        setup(SETUP_ASK);
    return 0;
}

static void *check_thread(void *p)
{
    CheckJob *j = p;
    setup_check_rom(j->path, &j->c);
    gtk.idle_add(checked, j);
    return NULL;
}

static void start_check(void)
{
    CheckJob *j = calloc(1, sizeof *j);
    if (!j)
        return;
    snprintf(j->path, sizeof j->path, "%s", s_rom);
    s_ok = s_checked = 0;
    s_checking++;
    show_rom();
    thread(check_thread, j, 0);
}

static void pick(void)
{
    static const char *const pats[] = { "*.sfc", "*.smc", "*.SFC", "*.SMC" };
    W *d = gtk.file_chooser_dialog_new("Your Stunt Race FX ROM", s_wnd, GTK_FILE_CHOOSER_ACTION_OPEN,
                                       "_Cancel", GTK_RESPONSE_CANCEL, "_Open", GTK_RESPONSE_ACCEPT, NULL);
    void *f = gtk.file_filter_new(), *all = gtk.file_filter_new();
    int i;
    gtk.file_filter_set_name(f, "SNES ROM (*.sfc, *.smc)");
    for (i = 0; i < 4; i++)
        gtk.file_filter_add_pattern(f, pats[i]);
    gtk.file_chooser_add_filter(d, f);
    gtk.file_filter_set_name(all, "All files");
    gtk.file_filter_add_pattern(all, "*");
    gtk.file_chooser_add_filter(d, all);
    if (gtk.dialog_run(d) == GTK_RESPONSE_ACCEPT) {
        char *p = gtk.file_chooser_get_filename(d);
        if (p) {
            snprintf(s_rom, sizeof s_rom, "%s", p);
            gtk.g_free(p);
            start_check();
        }
    }
    gtk.widget_destroy(d);
}

static void go(void) { setup(SETUP_ASK); }

static void page_ask(void)
{
    W *row, *l, *b;
    clear_page();
    text(TITLE, SETUP_ASK_TITLE);
    text("%s", SETUP_ASK_TEXT);
    row = gtk.box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk.box_pack_start(s_page, row, 0, 0, 8);
    l = gtk.label_new(NULL);
    markup(l, "<b>%s</b>", SETUP_ROM_TITLE);
    b = gtk.button_new_with_label("Choose...");
    gtk.box_pack_start(row, l, 0, 0, 0);
    gtk.box_pack_end(row, b, 0, 0, 0);
    on(b, "clicked", pick, NULL);
    text("<tt>Expected MD5  %s</tt>", SETUP_ROM_MD5);
    s_line = text("<tt>%s</tt>", "No file chosen");
    button("Quit", leave, 0);
    s_go = button("Set Up", go, 1);
    show();
    if (s_rom[0] && !s_checked && !s_checking)
        start_check();
    show_rom();
}

/* ---- 2: the data ---------------------------------------------------------------------------------------- */
static int progressed(void *p)
{
    (void)p;
    pthread_mutex_lock(&s_lock);
    if (s_bar) {
        gtk.progress_bar_set_fraction(s_bar, s_fraction);
        if (!s_cancel)
            gtk.label_set_text(s_status, s_status_text);
    }
    pthread_mutex_unlock(&s_lock);
    return 0;
}

static void progress(void *ctx, double f, const char *s)
{
    (void)ctx;
    pthread_mutex_lock(&s_lock);
    s_fraction = f;
    if (s)
        snprintf(s_status_text, sizeof s_status_text, "%s", s);
    pthread_mutex_unlock(&s_lock);
    gtk.idle_add(progressed, NULL);
}

static int done(void *p);

static void *work_thread(void *p)
{
    (void)p;
    s_result = setup_work(s_why, s_rom, progress, NULL, &s_cancel, s_err, sizeof s_err);
    gtk.idle_add(done, NULL);
    return NULL;
}

static void setup(int why)
{
    s_why = why;
    s_cancel = 0;
    s_working = 1;
    clear_page();
    text(TITLE, why == SETUP_ASK ? SETUP_WORK_TITLE : SETUP_AGAIN_TITLE);
    s_bar = gtk.progress_bar_new();
    gtk.box_pack_start(s_page, s_bar, 0, 0, 8);
    s_status = text("%s", "Starting");
    if (why == SETUP_ASK)
        s_stop = button("Cancel", stop, 0);
    show();
    thread(work_thread, NULL, SETUP_STACK);
}

/* ---- 3: the result ---------------------------------------------------------------------------------------- */
/* the game among the player's applications: a desktop entry for where this folder is */
static int add_apps(void)
{
    char dir[PATH_MAX], file[PATH_MAX + 64], quoted[2 * PATH_MAX + 64], exe[PATH_MAX];
    const char *p;
    char *q = quoted;
    FILE *f;
    ssize_t n = readlink("/proc/self/exe", exe, sizeof exe - 1);
    int ok;
    if (n <= 0)
        return 0;
    exe[n] = 0;
    if (!data_home("applications", dir, sizeof dir))
        return 0;
    setup_join(file, sizeof file, dir, "stunt-race-fx.desktop");
    for (p = exe; *p; p++) {                    /* (as the entry's rules have it) */
        if (strchr("\"`$\\", *p))
            *q++ = '\\';
        if (*p == '%')
            *q++ = '%';
        *q++ = *p;
    }
    *q = 0;
    if (!setup_mkdirs(dir) || !(f = setup_fopen(file, "w")))
        return 0;
    fprintf(f, "[Desktop Entry]\nType=Application\nName=" SETUP_PRODUCT "\nExec=\"%s\"\nIcon=%s/icon.png\nCategories=Game;\n"
               "Terminal=false\n", quoted, setup_beside());
    ok = !ferror(f);
    return (fclose(f) == 0) & ok;
}

static void on_add_apps(W *b)
{
    if (add_apps()) {
        message(GTK_MESSAGE_INFO, SETUP_PRODUCT " is in your applications. In Steam: Games, Add a Non-Steam Game to My Library, "
                                  "then tick it.");
        gtk.widget_set_sensitive(b, 0);
    } else {
        message(GTK_MESSAGE_ERROR, "It could not be added to your applications. Is your home folder writable?");
    }
}

static int done(void *p)
{
    (void)p;
    s_working = 0;
    if (s_leaving) {
        s_answer = 0;
    } else if (s_result && s_why != SETUP_ASK) {
        s_answer = 1;
    } else if (s_result) {
        clear_page();
        text(TITLE, SETUP_DONE_TITLE);
        text("<b>%s</b>", SETUP_DONE_TEXT);
        text("%s", "New versions of the game do not need it either. The game's data is in this folder:");
        path(setup_data_dir());
        text("%s", "Your records and settings are in this one, beside the game when it can be written there:");
        path(setup_save_dir());
        text("%s", "F11 or Alt+Enter switches between full screen and a window. " SETUP_PLAY_TEXT);
        text("%s", "Add to Applications puts the game in your desktop's menu, where Steam's Add a Non-Steam Game finds it (on a Steam "
             "Deck, it then plays in Game Mode).");
        button("Quit", leave, 0);
        button("Add to Applications", (void (*)(void))on_add_apps, 0);
        button("Play", play, 1);
        show();
        if (getenv("SRFX_SNAPSHOT"))
            s_answer = 1;
    } else if (s_cancel) {
        page_ask();
    } else {
        clear_page();
        text(TITLE, SETUP_FAIL_TITLE);
        text("<span foreground='#d03030'>%s</span>", s_err);
        button("Quit", leave, 0);
        button(s_why == SETUP_ASK ? "Back" : "Choose the ROM", page_ask, 1);
        show();
    }
    return 0;
}

/* ---- without GTK: a few lines in a plain window, until it is closed or a key pressed -------------------------- */
/* (Xlib by name, and what is used of its headers, as in the engine) */
typedef struct _XDisplay Display;
typedef unsigned long XID;
typedef union { int type; long pad[24]; } XEvent;
enum { KeyPress = 2, Expose = 12, ClientMessage = 33, KeyPressMask = 1, ExposureMask = 1 << 15 };

static void plain_message(const char *const *lines, int n)
{
    void *x = dlopen("libX11.so.6", RTLD_NOW);
    int i, ok = x != NULL;
    for (i = 0; i < n; i++)
        fprintf(stderr, "%s\n", lines[i]);
#define X(ret, name, args) ret (*name) args = x ? (ret (*) args)dlsym(x, #name) : NULL; ok = ok && name
    X(Display *, XOpenDisplay, (const char *));
    X(int, XDefaultScreen, (Display *));
    X(XID, XRootWindow, (Display *, int));
    X(int, XDisplayWidth, (Display *, int));
    X(int, XDisplayHeight, (Display *, int));
    X(unsigned long, XBlackPixel, (Display *, int));
    X(unsigned long, XWhitePixel, (Display *, int));
    X(void *, XDefaultGC, (Display *, int));
    X(XID, XCreateSimpleWindow, (Display *, XID, int, int, unsigned, unsigned, unsigned, unsigned long, unsigned long));
    X(int, XStoreName, (Display *, XID, const char *));
    X(int, XSelectInput, (Display *, XID, long));
    X(int, XMapRaised, (Display *, XID));
    X(int, XNextEvent, (Display *, XEvent *));
    X(int, XDrawString, (Display *, XID, void *, int, int, const char *, int));
    X(XID, XInternAtom, (Display *, const char *, int));
    X(int, XSetWMProtocols, (Display *, XID, XID *, int));
    X(int, XCloseDisplay, (Display *));
#undef X
    if (ok) {
        Display *d = XOpenDisplay(NULL);
        XEvent e;
        if (d) {
            int s = XDefaultScreen(d), w = 620, h = 60 + 22 * n;
            XID win = XCreateSimpleWindow(d, XRootWindow(d, s), (XDisplayWidth(d, s) - w) / 2, (XDisplayHeight(d, s) - h) / 2, (unsigned)w,
                                          (unsigned)h, 0, XBlackPixel(d, s), XWhitePixel(d, s));
            XID gone = XInternAtom(d, "WM_DELETE_WINDOW", 0);
            XStoreName(d, win, SETUP_PRODUCT);
            XSetWMProtocols(d, win, &gone, 1);
            XSelectInput(d, win, ExposureMask | KeyPressMask);
            XMapRaised(d, win);
            do {
                XNextEvent(d, &e);
                for (i = 0; e.type == Expose && i < n; i++)
                    XDrawString(d, win, XDefaultGC(d, s), 30, 44 + 22 * i, lines[i], (int)strlen(lines[i]));
            } while (e.type != ClientMessage && e.type != KeyPress);
            XCloseDisplay(d);
        }
    }
}

/* ---- the window ------------------------------------------------------------------------------------------------ */
int setup_screens(int why)
{
    char icon[PATH_MAX + 16];
    if (!gtk_load() || !gtk.init_check(NULL, NULL)) {
        static const char *const no_gtk[] = { "The first time you play, " SETUP_PRODUCT " asks for your ROM in a window",
            "that needs GTK 3, and this system has none. Install its package", "(libgtk-3-0 or gtk3) and start the game again." };
        if (why != SETUP_ASK)                   /* (nothing to ask for) */
            return setup_plain(why);
        plain_message(no_gtk, 3);
        return 0;
    }
    if (setup_given && !realpath(setup_given, s_rom))
        snprintf(s_rom, sizeof s_rom, "%s", setup_given);
    s_page = NULL;
    s_wnd = gtk.window_new(GTK_WINDOW_TOPLEVEL);
    gtk.window_set_title(s_wnd, SETUP_PRODUCT);
    gtk.window_set_default_size(s_wnd, 600, 440);
    gtk.window_set_resizable(s_wnd, 0);
    gtk.container_set_border_width(s_wnd, 20);
    if (setup_beside()) {
        setup_join(icon, sizeof icon, setup_beside(), "icon.png");
        gtk.window_set_icon_from_file(s_wnd, icon, NULL);
    }
    on(s_wnd, "delete-event", on_delete, NULL);
    s_answer = -1;
    if (why != SETUP_ASK)
        setup(why);
    else
        page_ask();
    gtk.window_present(s_wnd);
    while (s_answer < 0)
        gtk.main_iteration_do(1);
    gtk.widget_destroy(s_wnd);
    s_page = NULL;
    while (gtk.events_pending())                /* (it goes from the screen before the game's comes) */
        gtk.main_iteration_do(0);
    return s_answer;
}
