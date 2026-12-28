/*
 * setup_windows.c: the first launch's window on Windows (Win32, common controls 6: game.manifest); the work is setup.c.
 *
 *   1 the player's ROM, checked by MD5 as it is chosen
 *   2 the data made from it, with progress
 *   3 ready: the ROM can be put away; Play
 *
 * After an update, or in a copy of the game unpacked in a new place, there is only 2, and the game starts by itself. The
 * game's own window comes after this one, in the same run of the program. SRFX_SNAPSHOT=1 goes on by itself.
 */
#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#include <windows.h>
#include <commctrl.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "setup.h"

#define WM_SETUP_PROGRESS (WM_APP + 1)
#define WM_SETUP_CHECKED  (WM_APP + 2)
#define WM_SETUP_DONE     (WM_APP + 3)

enum { ID_BACK = 100, ID_GO, ID_CANCEL, ID_PLAY, ID_QUIT, ID_PICK };
#define WIDTH 588
#define BOTTOM 330                       /* the buttons' row */
#define LONG_PATH 4096

static HWND s_wnd, s_bar, s_status, s_go, s_line, s_red;
static HFONT s_font, s_bold, s_title, s_mono;
static HWND s_ctl[64];
static int s_nctl, s_why, s_working, s_leaving, s_answer;       /* s_answer: -1 while it is open */
static wchar_t s_rom[LONG_PATH];
static int s_ok, s_checking;
static volatile int s_cancel;
static CRITICAL_SECTION s_lock;         /* over the next two */
static wchar_t s_status_text[256];
static double s_fraction;
static char s_err[1024];
static UINT s_dpi = 96;

static void to8(const wchar_t *w, char *out, int n) { if (!WideCharToMultiByte(CP_UTF8, 0, w, -1, out, n, NULL, NULL)) out[0] = 0; }
static void to16(const char *s, wchar_t *out, int n) { if (!MultiByteToWideChar(CP_UTF8, 0, s, -1, out, n)) out[0] = 0; }

/* ---- the folders ------------------------------------------------------------------------------ */
const char *setup_beside(void)
{
    static char dir[LONG_PATH];
    wchar_t w[LONG_PATH], *s;
    if (!dir[0]) {
        GetModuleFileNameW(NULL, w, LONG_PATH - 1);
        w[LONG_PATH - 1] = 0;
        if ((s = wcsrchr(w, L'\\')) != NULL)
            *s = 0;
        to8(w, dir, sizeof dir);
    }
    return dir;
}

static const char *known(const KNOWNFOLDERID *id, const char *in, char *dir, size_t n)
{
    PWSTR p = NULL;
    char base[LONG_PATH] = "";
    if (SHGetKnownFolderPath(id, 0, NULL, &p) == S_OK)
        to8(p, base, sizeof base);
    CoTaskMemFree(p);
    if (!base[0])
        return NULL;
    setup_join(dir, n, base, in);
    return dir;
}

const char *setup_home(void)
{
    static char dir[LONG_PATH + 64];
    return dir[0] ? dir : known(&FOLDERID_LocalAppData, SETUP_PRODUCT, dir, sizeof dir);
}

const char *setup_save_beside(void)
{
    static char dir[LONG_PATH + 8];
    if (!dir[0])
        setup_join(dir, sizeof dir, setup_beside(), "save");
    return dir;
}

const char *setup_save_system(void)
{
    static char dir[LONG_PATH + 64];
    return dir[0] ? dir : known(&FOLDERID_RoamingAppData, "stunt-race-fx", dir, sizeof dir);
}

/* where the Builder made the game unless told otherwise */
const char *setup_old_saves(int i)
{
    static char dir[LONG_PATH + 64];
    return i ? NULL : known(&FOLDERID_Documents, "Games\\" SETUP_PRODUCT "\\save", dir, sizeof dir);
}

/* ---- layout ------------------------------------------------------------------------------------ */
static int px(int v) { return MulDiv(v, (int)s_dpi, 96); }

static void clear_page(void)
{
    int i;
    for (i = 0; i < s_nctl; i++)
        DestroyWindow(s_ctl[i]);
    s_nctl = 0;
    s_bar = s_status = s_go = s_red = s_line = NULL;
}

static HWND add(const wchar_t *cls, const wchar_t *text, DWORD style, int x, int y, int w, int h, int id, HFONT font)
{
    HWND c = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style, px(x), px(y), px(w), px(h), s_wnd,
                             (HMENU)(INT_PTR)id, GetModuleHandleW(NULL), NULL);
    SendMessageW(c, WM_SETFONT, (WPARAM)font, TRUE);
    if (s_nctl < 64)
        s_ctl[s_nctl++] = c;
    return c;
}

static HWND text(const char *s, int y, int h, HFONT f)
{
    wchar_t t[2048];
    to16(s, t, 2048);
    return add(L"STATIC", t, SS_LEFT | SS_NOPREFIX, 24, y, WIDTH - 48, h, 0, f);
}

static HWND button(const wchar_t *s, int x, int y, int id, int def)
{
    return add(L"BUTTON", s, WS_TABSTOP | (def ? BS_DEFPUSHBUTTON : BS_PUSHBUTTON), x, y, 100, 28, id, s_font);
}

/* ---- 1: the ROM ----------------------------------------------------------------------------------- */
static void start_check(void);

static void ready(void)
{
    if (s_go)
        EnableWindow(s_go, s_ok && !s_checking);
}

static void page_ask(void)
{
    clear_page();
    text(SETUP_ASK_TITLE, 16, 32, s_title);
    text(SETUP_ASK_TEXT, 54, 62, s_font);
    text(SETUP_ROM_TITLE, 130, 22, s_bold);
    SetWindowPos(s_ctl[s_nctl - 1], NULL, 0, 0, px(430), px(22), SWP_NOMOVE | SWP_NOZORDER);
    button(L"Choose...", WIDTH - 124, 127, ID_PICK, 0);
    text("Expected MD5  " SETUP_ROM_MD5, 158, 18, s_mono);
    s_line = text(s_rom[0] ? "" : "No file chosen", 180, 130, s_mono);
    button(L"Quit", WIDTH - 236, BOTTOM, ID_QUIT, 0);
    s_go = button(L"Set Up", WIDTH - 124, BOTTOM, ID_GO, 1);
    if (s_rom[0])
        start_check();
    ready();
    SetFocus(s_go);
}

typedef struct check_job { wchar_t path[LONG_PATH]; SetupCheck c; } check_job;

static const wchar_t *name_of(const wchar_t *path) { return wcsrchr(path, L'\\') ? wcsrchr(path, L'\\') + 1 : path; }

static DWORD WINAPI check_thread(LPVOID p)
{
    check_job *j = (check_job *)p;
    char *path = malloc(LONG_PATH * 3);
    if (path) {
        to8(j->path, path, LONG_PATH * 3);
        setup_check_rom(path, &j->c);
        free(path);
    }
    PostMessageW(s_wnd, WM_SETUP_CHECKED, 0, (LPARAM)j);
    return 0;
}

static void start_check(void)
{
    check_job *j = calloc(1, sizeof *j);
    wchar_t t[512];
    HANDLE h;
    if (!j)
        return;
    wcscpy(j->path, s_rom);
    s_ok = 0;
    if (s_line) {
        swprintf(t, 512, L"%.400ls: checking...", name_of(j->path));
        SetWindowTextW(s_line, t);
    }
    s_checking++;
    ready();
    if ((h = CreateThread(NULL, 0, check_thread, j, 0, NULL)) != NULL)
        CloseHandle(h);
}

static void setup(int why);

static void checked(check_job *j)
{
    s_checking--;
    if (!wcscmp(j->path, s_rom)) {              /* (else another was chosen since) */
        wchar_t t[1024], note[256];
        to16(j->c.note, note, 256);
        s_ok = j->c.ok;
        swprintf(t, 1024, L"%.400ls\r\nYour file's MD5  %hs  %ls\r\n%ls", name_of(j->path), j->c.md5,
                 j->c.ok ? L"\x2713 matches" : L"\x2717 does not match", note);
        if (s_line) {
            SetWindowTextW(s_line, t);
            InvalidateRect(s_line, NULL, TRUE);
        }
    }
    free(j);
    ready();
    if (getenv("SRFX_SNAPSHOT") && s_go && IsWindowEnabled(s_go))
        setup(SETUP_ASK);
}

static void pick(void)
{
    static const COMDLG_FILTERSPEC k[2] = { { L"SNES ROM (*.sfc;*.smc)", L"*.sfc;*.smc" }, { L"All files", L"*.*" } };
    IFileOpenDialog *d;
    IShellItem *it;
    PWSTR p;
    if (FAILED(CoCreateInstance(&CLSID_FileOpenDialog, NULL, CLSCTX_INPROC_SERVER, &IID_IFileOpenDialog, (void **)&d)))
        return;
    IFileOpenDialog_SetFileTypes(d, 2, k);
    if (SUCCEEDED(IFileOpenDialog_Show(d, s_wnd)) && SUCCEEDED(IFileOpenDialog_GetResult(d, &it))) {
        if (SUCCEEDED(IShellItem_GetDisplayName(it, SIGDN_FILESYSPATH, &p))) {
            if (wcslen(p) < LONG_PATH) {
                wcscpy(s_rom, p);
                start_check();
            }
            CoTaskMemFree(p);
        }
        IShellItem_Release(it);
    }
    IFileOpenDialog_Release(d);
}

/* ---- 2: the data ------------------------------------------------------------------------------------ */
static void progress(void *ctx, double f, const char *s)
{
    (void)ctx;
    EnterCriticalSection(&s_lock);
    s_fraction = f;
    if (s)
        to16(s, s_status_text, 256);
    LeaveCriticalSection(&s_lock);
    PostMessageW(s_wnd, WM_SETUP_PROGRESS, 0, 0);
}

static DWORD WINAPI work_thread(LPVOID p)
{
    static char rom[LONG_PATH * 3];
    int ok;
    (void)p;
    to8(s_rom, rom, sizeof rom);
    ok = setup_work(s_why, rom, progress, NULL, &s_cancel, s_err, sizeof s_err);
    PostMessageW(s_wnd, WM_SETUP_DONE, (WPARAM)ok, 0);
    return 0;
}

static void setup(int why)
{
    HANDLE h;
    s_why = why;
    s_cancel = 0;
    s_working = 1;
    clear_page();
    text(why == SETUP_ASK ? SETUP_WORK_TITLE : SETUP_AGAIN_TITLE, 20, 32, s_title);
    s_bar = add(PROGRESS_CLASSW, L"", 0, 24, 76, WIDTH - 48, 22, 0, s_font);
    SendMessageW(s_bar, PBM_SETRANGE32, 0, 1000);
    s_status = text("Starting", 108, 44, s_font);
    if (why == SETUP_ASK)
        button(L"Cancel", WIDTH - 124, BOTTOM, ID_CANCEL, 0);
    h = CreateThread(NULL, SETUP_STACK, work_thread, NULL, STACK_SIZE_PARAM_IS_A_RESERVATION, NULL);
    if (h)
        CloseHandle(h);
    else
        PostMessageW(s_wnd, WM_SETUP_DONE, 0, 0);
}

static void stop(void)
{
    s_cancel = 1;
    if (s_status)
        SetWindowTextW(s_status, L"Stopping...");
}

/* ---- 3: the result ------------------------------------------------------------------------------------ */
static void done(int ok)
{
    wchar_t t[LONG_PATH];
    s_working = 0;
    if (s_leaving) {
        s_answer = 0;
    } else if (ok && s_why != SETUP_ASK) {
        s_answer = 1;
    } else if (ok) {
        clear_page();
        text(SETUP_DONE_TITLE, 20, 32, s_title);
        text(SETUP_DONE_TEXT, 60, 40, s_bold);
        text("New versions of the game do not need it either. The game's data is in this folder:", 108, 22, s_font);
        to16(setup_data_dir(), t, LONG_PATH);
        add(L"STATIC", t, SS_LEFT | SS_NOPREFIX | SS_PATHELLIPSIS, 24, 130, WIDTH - 48, 22, 0, s_mono);
        text("Your records and settings are in this one, beside the game when it can be written there:", 160, 22, s_font);
        to16(setup_save_dir(), t, LONG_PATH);
        add(L"STATIC", t, SS_LEFT | SS_NOPREFIX | SS_PATHELLIPSIS, 24, 182, WIDTH - 48, 22, 0, s_mono);
        text("Alt+Enter or F11 switches to full screen and back. " SETUP_PLAY_TEXT, 216, 80, s_font);
        button(L"Quit", WIDTH - 236, BOTTOM, ID_QUIT, 0);
        SetFocus(button(L"Play", WIDTH - 124, BOTTOM, ID_PLAY, 1));
        if (getenv("SRFX_SNAPSHOT"))
            s_answer = 1;
    } else if (s_cancel) {
        page_ask();
    } else {
        clear_page();
        text(SETUP_FAIL_TITLE, 20, 32, s_title);
        s_red = text(s_err[0] ? s_err : "There is not enough memory.", 64, 120, s_font);
        button(L"Quit", WIDTH - 236, BOTTOM, ID_QUIT, 0);
        SetFocus(button(s_why == SETUP_ASK ? L"Back" : L"Choose ROM", WIDTH - 124, BOTTOM, ID_BACK, 1));
    }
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

/* ---- the window -------------------------------------------------------------------------------------- */
static LRESULT CALLBACK proc(HWND w, UINT m, WPARAM wp, LPARAM lp)
{
    switch (m) {
    case WM_CTLCOLORSTATIC:
        SetBkMode((HDC)wp, TRANSPARENT);
        if (s_line && (HWND)lp == s_line && s_rom[0] && !s_checking)
            SetTextColor((HDC)wp, s_ok ? RGB(0, 128, 0) : RGB(192, 0, 0));
        if (s_red && (HWND)lp == s_red)
            SetTextColor((HDC)wp, RGB(192, 0, 0));
        return (LRESULT)GetSysColorBrush(COLOR_WINDOW);
    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case ID_PICK: pick(); break;
        case ID_GO: setup(SETUP_ASK); break;
        case ID_BACK: page_ask(); break;
        case ID_CANCEL: EnableWindow((HWND)lp, FALSE); stop(); break;
        case ID_PLAY: s_answer = 1; break;
        case ID_QUIT: case IDCANCEL: leave(); break;
        }
        return 0;
    case WM_SETUP_CHECKED: checked((check_job *)lp); return 0;
    case WM_SETUP_PROGRESS:
        if (s_bar) {
            EnterCriticalSection(&s_lock);
            SendMessageW(s_bar, PBM_SETPOS, (WPARAM)(s_fraction * 1000), 0);
            if (!s_cancel)
                SetWindowTextW(s_status, s_status_text);
            LeaveCriticalSection(&s_lock);
        }
        return 0;
    case WM_SETUP_DONE: done((int)wp); return 0;
    case WM_CLOSE: leave(); return 0;
    }
    return DefWindowProcW(w, m, wp, lp);
}

static HFONT font(LOGFONTW lf, int size, int weight, const wchar_t *face)
{
    if (weight)
        lf.lfWeight = weight;
    if (face)
        wcscpy(lf.lfFaceName, face);
    lf.lfHeight = MulDiv(lf.lfHeight, size, 100);
    return CreateFontIndirectW(&lf);
}

int setup_screens(int why)
{
    const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    INITCOMMONCONTROLSEX icc = { sizeof icc, ICC_PROGRESS_CLASS | ICC_STANDARD_CLASSES };
    HMODULE user = GetModuleHandleW(L"user32.dll"), inst = GetModuleHandleW(NULL);
    UINT (WINAPI *dpi_of)(HWND) = (UINT (WINAPI *)(HWND))(void *)GetProcAddress(user, "GetDpiForWindow");
    BOOL (WINAPI *adjust)(RECT *, DWORD, BOOL, DWORD, UINT) =
        (BOOL (WINAPI *)(RECT *, DWORD, BOOL, DWORD, UINT))(void *)GetProcAddress(user, "AdjustWindowRectExForDpi");
    WNDCLASSW wc;
    NONCLIENTMETRICSW ncm;
    LOGFONTW lf;
    MONITORINFO mi;
    RECT r = { 0, 0, 0, 0 };
    MSG msg;
    HDC dc;
    int sys, com;
    InitializeCriticalSection(&s_lock);
    InitCommonControlsEx(&icc);
    com = SUCCEEDED(CoInitializeEx(NULL, COINIT_APARTMENTTHREADED));
    memset(&wc, 0, sizeof wc);
    wc.lpfnWndProc = proc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
    wc.hbrBackground = GetSysColorBrush(COLOR_WINDOW);
    wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
    wc.lpszClassName = L"StuntRaceFXSetup";
    RegisterClassW(&wc);
    s_wnd = CreateWindowExW(0, wc.lpszClassName, L"" SETUP_PRODUCT, style, CW_USEDEFAULT, CW_USEDEFAULT, 100, 100, NULL, NULL, inst, NULL);
    dc = GetDC(NULL);
    sys = GetDeviceCaps(dc, LOGPIXELSY);
    ReleaseDC(NULL, dc);
    s_dpi = dpi_of ? dpi_of(s_wnd) : (UINT)sys;
    if (!s_dpi)
        s_dpi = 96;
    r.right = px(WIDTH);
    r.bottom = px(BOTTOM + 48);
    if (!adjust || !adjust(&r, style, FALSE, 0, s_dpi))
        AdjustWindowRect(&r, style, FALSE);
    mi.cbSize = sizeof mi;
    GetMonitorInfoW(MonitorFromWindow(s_wnd, MONITOR_DEFAULTTONEAREST), &mi);
    SetWindowPos(s_wnd, NULL, (mi.rcWork.left + mi.rcWork.right - r.right + r.left) / 2, (mi.rcWork.top + mi.rcWork.bottom - r.bottom + r.top) / 2,
                 r.right - r.left, r.bottom - r.top, SWP_NOZORDER);
    memset(&ncm, 0, sizeof ncm);
    ncm.cbSize = sizeof ncm;
    SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof ncm, &ncm, 0);
    lf = ncm.lfMessageFont;                     /* (in the whole desktop's size) */
    lf.lfHeight = MulDiv(lf.lfHeight, (int)s_dpi, sys > 0 ? sys : 96);
    s_font = font(lf, 100, 0, NULL);
    s_bold = font(lf, 100, FW_SEMIBOLD, NULL);
    s_title = font(lf, 150, FW_SEMIBOLD, NULL);
    s_mono = font(lf, 100, 0, L"Consolas");
    if (setup_given)
        to16(setup_given, s_rom, LONG_PATH);
    s_answer = -1;
    if (why != SETUP_ASK)
        setup(why);
    else
        page_ask();
    ShowWindow(s_wnd, SW_SHOWNORMAL);
    SetForegroundWindow(s_wnd);
    while (s_answer < 0 && GetMessageW(&msg, NULL, 0, 0) > 0) {
        if (!IsDialogMessageW(s_wnd, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    clear_page();
    DestroyWindow(s_wnd);
    UnregisterClassW(wc.lpszClassName, inst);
    DeleteObject(s_font);
    DeleteObject(s_bold);
    DeleteObject(s_title);
    DeleteObject(s_mono);
    if (com)
        CoUninitialize();
    return s_answer == 1;
}
