/* Entry point of our WDIR62F.dll. coldshdw.exe imports WDIR62F.dll (SciTech WinDirect) and PMPRO62F.dll (SciTech PM,
   a forwarder to this DLL): Windows loads both from the game folder before any code of the game runs. This DLL
     - is WinDirect and PM (windirect.c): the game's "Full Screen" mode on VGA mode 13h, emulated;
     - is WinG (wing.c): the game loads WING32.DLL with LoadLibraryA, and gets this module;
     - shows the game's 320x200 picture scaled with Direct3D 11 (present.c);
     - plays the CD music from MUSIC\TrackNN.ogg (cdaudio.c, in MSS32.DLL's MCI calls);
     - keeps the game's settings in MauiMallardRevived.ini instead of WIN.INI, and leaves the system's screen saver
       and power settings alone (the game switched them off for the session).
   Nothing is written outside the game folder. */
#include "mmr.h"
#include <mmsystem.h>
#include <stdlib.h>

HMODULE g_self;
char g_game_dir[MAX_PATH], g_ini[MAX_PATH];
BOOL g_known_exe;

static HMODULE g_exe;
static HWND g_main;                     /* the game's window, class "Cold Shadow" */

/* ---- helpers ---- */

void hook_iat(HMODULE mod, const char *dll, const char *fn, void *repl, void **orig)
{
    BYTE *base = (BYTE *)mod;
    if (!base) return;
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew);
    IMAGE_DATA_DIRECTORY dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!dir.VirtualAddress) return;
    for (IMAGE_IMPORT_DESCRIPTOR *d = (IMAGE_IMPORT_DESCRIPTOR *)(base + dir.VirtualAddress); d->Name; d++) {
        if (lstrcmpiA((char *)base + d->Name, dll)) continue;
        IMAGE_THUNK_DATA *names = (IMAGE_THUNK_DATA *)(base + (d->OriginalFirstThunk ? d->OriginalFirstThunk : d->FirstThunk));
        IMAGE_THUNK_DATA *addrs = (IMAGE_THUNK_DATA *)(base + d->FirstThunk);
        for (; names->u1.AddressOfData; names++, addrs++) {
            if (IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal)) continue;
            IMAGE_IMPORT_BY_NAME *ibn = (IMAGE_IMPORT_BY_NAME *)(base + names->u1.AddressOfData);
            if (lstrcmpA((char *)ibn->Name, fn)) continue;
            DWORD old;
            VirtualProtect(&addrs->u1.Function, sizeof(void *), PAGE_READWRITE, &old);
            if (orig) *orig = (void *)addrs->u1.Function;
            addrs->u1.Function = (ULONG_PTR)repl;
            VirtualProtect(&addrs->u1.Function, sizeof(void *), old, &old);
            return;
        }
    }
    log_debug("hook_iat: %s!%s not imported", dll, fn);
}

BOOL game_has_focus(void)
{
    HWND fg = GetForegroundWindow();
    DWORD pid = 0;
    if (fg) GetWindowThreadProcessId(fg, &pid);
    return pid == GetCurrentProcessId();
}

BOOL testing(void)
{
    static int t = -1;
    if (t < 0) t = GetEnvironmentVariableA("MMR_TEST_KEYS", NULL, 0) > 0;
    return t;
}

HWND game_window(void) { return g_main; }

/* ---- WIN.INI -> MauiMallardRevived.ini ---- */

static DWORD WINAPI my_GetProfileStringA(LPCSTR app, LPCSTR key, LPCSTR def, LPSTR out, DWORD size)
{
    DWORD n = GetPrivateProfileStringA(app, key, def, out, size, g_ini);
    log_debug("GetProfileString [%s] %s = \"%s\"", app ? app : "(all)", key ? key : "(all)", key ? out : "...");
    return n;
}

static BOOL WINAPI my_WriteProfileStringA(LPCSTR app, LPCSTR key, LPCSTR value)
{
    log_debug("WriteProfileString [%s] %s = \"%s\"", app ? app : "", key ? key : "", value ? value : "");
    return WritePrivateProfileStringA(app, key, value, g_ini);
}

/* ---- the screen saver and power settings ---- */

/* The game turned the screen saver and the monitor's power saving off (SPI_SET..., for the session, set back when
   it closes, or never if it crashes). The display stays on while the game runs with SetThreadExecutionState. */
static BOOL WINAPI my_SystemParametersInfoA(UINT action, UINT param, PVOID pv, UINT winini)
{
    switch (action) {
    case SPI_SETSCREENSAVEACTIVE:
    case SPI_SETLOWPOWERACTIVE:
    case SPI_SETPOWEROFFACTIVE:
        log_debug("SystemParametersInfo 0x%x %u: left alone", action, param);
        return TRUE;
    }
    return SystemParametersInfoA(action, param, pv, winini);
}

/* ---- WING32.DLL is this module ---- */

static HMODULE (WINAPI *real_LoadLibraryA)(LPCSTR);

static HMODULE WINAPI my_LoadLibraryA(LPCSTR name)
{
    const char *base = name ? strrchr(name, '\\') : NULL;
    base = base ? base + 1 : name;
    if (base && !lstrcmpiA(base, "WING32.DLL")) {
        char self[MAX_PATH];
        GetModuleFileNameA(g_self, self, MAX_PATH);
        log_debug("LoadLibrary(%s): our WinG", name);
        return real_LoadLibraryA(self);         /* one more reference: the game frees it when it closes */
    }
    return real_LoadLibraryA(name);
}

/* ---- the game window ---- */

static HWND (WINAPI *real_CreateWindowExA)(DWORD, LPCSTR, LPCSTR, DWORD, int, int, int, int, HWND, HMENU, HINSTANCE, LPVOID);
static BOOL (WINAPI *real_MoveWindow)(HWND, int, int, int, int, BOOL);

static HWND WINAPI my_CreateWindowExA(DWORD ex, LPCSTR cls, LPCSTR title, DWORD style, int x, int y, int w, int h,
                                       HWND parent, HMENU menu, HINSTANCE inst, LPVOID param)
{
    HWND hwnd = real_CreateWindowExA(ex, cls, title, style, x, y, w, h, parent, menu, inst, param);
    if (!g_main && HIWORD(cls) && !lstrcmpiA(cls, "Cold Shadow")) {
        g_main = hwnd;
        log_line("game window %p", (void *)hwnd);
    }
    return hwnd;
}

/* The game sizes its window once at start (a 1024x600 picture): ours is a 4:3 picture as large as fits the screen
   ([display] window_scale). The Window menu's sizes work as in the game. */
static BOOL WINAPI my_MoveWindow(HWND hwnd, int x, int y, int w, int h, BOOL repaint)
{
    static BOOL placed;
    if (hwnd != g_main || placed) return real_MoveWindow(hwnd, x, y, w, h, repaint);
    placed = TRUE;
    int cw, ch;
    window_client_size(hwnd, &cw, &ch);
    MONITORINFO mi = { sizeof mi };
    GetMonitorInfoA(MonitorFromWindow(hwnd, MONITOR_DEFAULTTOPRIMARY), &mi);
    RECT r = { 0, 0, cw, ch };
    UINT dpi = GetDpiForWindow(hwnd);
    AdjustWindowRectExForDpi(&r, GetWindowLongA(hwnd, GWL_STYLE), TRUE, GetWindowLongA(hwnd, GWL_EXSTYLE), dpi ? dpi : 96);
    RECT work = mi.rcWork;
    w = r.right - r.left;
    h = r.bottom - r.top;
    x = work.left + max(0, (work.right - work.left - w) / 2);
    y = work.top + max(0, (work.bottom - work.top - h) / 2);
    log_line("window: picture %dx%d, window %dx%d at %d,%d (dpi %u)", cw, ch, w, h, x, y, dpi);
    return real_MoveWindow(hwnd, x, y, w, h, repaint);
}

static LRESULT CALLBACK track_destroy(int code, WPARAM wp, LPARAM lp)
{
    const CWPSTRUCT *m = (const CWPSTRUCT *)lp;
    if (code == HC_ACTION && m->message == WM_DESTROY) present_window_gone(m->hwnd);
    return CallNextHookEx(NULL, code, wp, lp);
}

/* ---- in-memory patches of coldshdw.exe (GOG build, PE timestamp 0x324C2E4C) ---- */

BOOL patch_bytes(DWORD va, const void *expect, const void *repl, int n, const char *what)
{
    BYTE *p = (BYTE *)(ULONG_PTR)va;
    if (memcmp(p, expect, n)) {
        log_line("patch %s at 0x%lx: unexpected bytes, not applied", what, va);
        return FALSE;
    }
    DWORD old;
    VirtualProtect(p, n, PAGE_EXECUTE_READWRITE, &old);
    memcpy(p, repl, n);
    VirtualProtect(p, n, old, &old);
    FlushInstructionCache(GetCurrentProcess(), p, n);
    log_debug("patch %s at 0x%lx", what, va);
    return TRUE;
}

/* the instruction at va (n bytes, checked against expect) becomes a call (0xE8) or jump (0xE9) to target */
BOOL patch_branch(DWORD va, BYTE op, const void *expect, int n, void *target, const char *what)
{
    BYTE b[16];
    b[0] = op;
    *(DWORD *)(b + 1) = (DWORD)(ULONG_PTR)target - (va + 5);
    memset(b + 5, 0x90, n - 5);
    return patch_bytes(va, expect, b, n, what);
}

#define G_LAST_FRAME (*(volatile DWORD *)0x460054)  /* game clock (ms * 16) of the last frame */
#define G_FRAME_TIME (*(volatile DWORD *)0x476504)  /* frame period, ms * 16 (246: 65 frames a second) */

/* The game waits for its next frame in loops on timeGetTime, a core at 100% (window and Full Screen, menus and
   levels). These are those timeGetTime calls: they sleep through most of the wait first. "target" is the game clock
   (ms * 16) the loop waits for. */
static DWORD wait_until(DWORD target16)
{
    DWORD now = timeGetTime();
    LONG left16 = (LONG)(target16 - now * 16);
    if (left16 >= 2 * 16) {
        Sleep(left16 / 16 - 1);
        now = timeGetTime();
    }
    return now;
}

/* "call [timeGetTime]" at 0x4290dd: the next frame is due at last + period */
static DWORD __stdcall clock_frame(void) { return wait_until(G_LAST_FRAME + G_FRAME_TIME); }

/* "call esi (timeGetTime); shl eax, 4": the same, the caller gets ms * 16 */
static DWORD __stdcall clock16_frame(void) { return wait_until(G_LAST_FRAME + G_FRAME_TIME) * 16; }

/* The Full Screen loops wait 0x72 (7 ms) less, then for the VGA's vertical retrace (patched out with the port
   code, windirect.c): they wait the whole frame here, as the window loops do. */

static void install_patches(void)
{
    static const BYTE call_time[] = { 0xFF, 0x15, 0xA0, 0x14, 0x49, 0x00 };   /* call [timeGetTime] */
    static const BYTE call_esi_shl[] = { 0xFF, 0xD6, 0xC1, 0xE0, 0x04 };      /* call esi; shl eax, 4 */
    patch_branch(0x4290dd, 0xE8, call_time, sizeof call_time, clock_frame, "frame wait");
    patch_branch(0x429564, 0xE8, call_esi_shl, 5, clock16_frame, "frame wait before retrace");
    patch_branch(0x429684, 0xE8, call_esi_shl, 5, clock16_frame, "frame wait");
    patch_branch(0x42aa5a, 0xE8, call_esi_shl, 5, clock16_frame, "frame wait before retrace");
    patch_branch(0x42aae3, 0xE8, call_esi_shl, 5, clock16_frame, "frame wait");
    vga_install_patches();
}

static BOOL is_known_exe(HMODULE exe)
{
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)((BYTE *)exe + ((IMAGE_DOS_HEADER *)exe)->e_lfanew);
    log_line("coldshdw.exe: PE timestamp 0x%08lX, image size 0x%lX", nt->FileHeader.TimeDateStamp,
             nt->OptionalHeader.SizeOfImage);
    return (ULONG_PTR)exe == 0x400000 && nt->FileHeader.TimeDateStamp == 0x324C2E4C &&
           nt->OptionalHeader.SizeOfImage == 0x9F000;
}

/* ---- tests: MMR_MUTE=1 keeps the game silent (the user works meanwhile) ---- */

static HMODULE (WINAPI *mss_real_LoadLibraryA)(LPCSTR);
static MMRESULT (WINAPI *mss_real_waveOutWrite)(HWAVEOUT, LPWAVEHDR, UINT);

static HMODULE WINAPI mss_LoadLibraryA(LPCSTR name)
{
    if (name && (strstr(name, "dsound") || strstr(name, "DSOUND"))) {     /* no DirectSound: MSS goes to waveOut, silenced below */
        SetLastError(ERROR_MOD_NOT_FOUND);
        return NULL;
    }
    return mss_real_LoadLibraryA(name);
}

static MMRESULT WINAPI mss_waveOutWrite(HWAVEOUT wo, LPWAVEHDR h, UINT size)
{
    if (h && h->lpData) ZeroMemory(h->lpData, h->dwBufferLength);
    return mss_real_waveOutWrite(wo, h, size);
}

static BOOL muted(void) { return GetEnvironmentVariableA("MMR_MUTE", NULL, 0) > 0; }

/* ---- code in data memory ----
   The game runs code it builds or loads in memory it allocated as data (its compiled sprite and tile drawing
   routines). Windows 95 had no DEP; on a system where DEP is on for every program (policy OptOut or AlwaysOn) that
   was a crash. DEP is switched off for this process only; where the system does not allow that, the memory
   the game runs gets executable when it first does. */

static LONG CALLBACK on_dep_fault(EXCEPTION_POINTERS *e)
{
    const EXCEPTION_RECORD *r = e->ExceptionRecord;
    if (r->ExceptionCode != EXCEPTION_ACCESS_VIOLATION || r->NumberParameters < 2 || r->ExceptionInformation[0] != 8)
        return EXCEPTION_CONTINUE_SEARCH;
    MEMORY_BASIC_INFORMATION mbi;
    DWORD old;
    void *at = (void *)r->ExceptionInformation[1];
    if (VirtualQuery(at, &mbi, sizeof mbi) && mbi.State == MEM_COMMIT &&
        (mbi.Protect & (PAGE_READWRITE | PAGE_READONLY | PAGE_WRITECOPY)) &&
        VirtualProtect(mbi.BaseAddress, mbi.RegionSize, PAGE_EXECUTE_READWRITE, &old)) {
        log_debug("DEP: memory at %p (%lu KB) made executable", mbi.BaseAddress, (unsigned long)(mbi.RegionSize >> 10));
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

static void allow_data_code(void)
{
    DWORD flags = 0;
    BOOL permanent = FALSE;
    GetProcessDEPPolicy(GetCurrentProcess(), &flags, &permanent);
    if (!(flags & PROCESS_DEP_ENABLE)) return;
    if (!permanent && SetProcessDEPPolicy(0)) {
        log_line("DEP switched off for the game (the system has it on for every program)");
        return;
    }
    log_line("DEP stays on (error %lu): the game's code in memory is made executable as it runs", GetLastError());
    AddVectoredExceptionHandler(1, on_dep_fault);
}

/* ---- crashes ---- */

static LONG WINAPI on_crash(EXCEPTION_POINTERS *e)
{
    HMODULE m = NULL;
    char name[MAX_PATH] = "?";
    void *at = e->ExceptionRecord->ExceptionAddress;
    if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, at, &m))
        GetModuleFileNameA(m, name, sizeof name);
    log_line("CRASH: exception 0x%08lX at %p (%s+0x%lx), eax %08lx ebx %08lx ecx %08lx edx %08lx esi %08lx edi %08lx esp %08lx",
             e->ExceptionRecord->ExceptionCode, at, strrchr(name, '\\') ? strrchr(name, '\\') + 1 : name,
             (unsigned long)((BYTE *)at - (BYTE *)m), e->ContextRecord->Eax, e->ContextRecord->Ebx, e->ContextRecord->Ecx,
             e->ContextRecord->Edx, e->ContextRecord->Esi, e->ContextRecord->Edi, e->ContextRecord->Esp);
    if (e->ExceptionRecord->NumberParameters >= 2)
        log_line("  access %lu at %p", (unsigned long)e->ExceptionRecord->ExceptionInformation[0],
                 (void *)e->ExceptionRecord->ExceptionInformation[1]);
    if (testing()) TerminateProcess(GetCurrentProcess(), e->ExceptionRecord->ExceptionCode);
    return EXCEPTION_CONTINUE_SEARCH;
}

/* ---- watchdog (log level 2): where the game is when it shows no frame for 2 s ---- */

volatile LONG g_frames;
static HANDLE g_main_thread;

static DWORD WINAPI watchdog(void *arg)
{
    LONG last = 0, counted = 0;
    int quiet = 0, seconds = 0;
    for (;;) {
        Sleep(1000);
        LONG now = g_frames;
        if (++seconds % 10 == 0) {
            log_line("last 10 s: %ld frames shown", now - counted);
            counted = now;
        }
        if (now != last) { last = now; quiet = 0; continue; }
        if (++quiet < 2 || quiet > 6) continue;
        CONTEXT c = { 0 };
        c.ContextFlags = CONTEXT_CONTROL | CONTEXT_INTEGER;
        if (SuspendThread(g_main_thread) == (DWORD)-1) continue;
        GetThreadContext(g_main_thread, &c);
        char trail[512] = "";
        const DWORD *sp = (const DWORD *)c.Esp;
        int n = 0;
        for (int i = 0; i < 256 && n < 10 && !IsBadReadPtr(sp + i, 4); i++)
            if (sp[i] >= 0x401000 && sp[i] < 0x449000) {
                wsprintfA(trail + lstrlenA(trail), " %08lx", sp[i]);
                n++;
            }
        ResumeThread(g_main_thread);
        log_line("no frame for %d s: eip %08lx eax %08lx ecx %08lx edx %08lx, stack%s", quiet, c.Eip, c.Eax, c.Ecx,
                 c.Edx, trail);
    }
}

/* ---- start ---- */

static void start(void)
{
    GetModuleFileNameA(NULL, g_game_dir, MAX_PATH);
    *strrchr(g_game_dir, '\\') = 0;
    wsprintfA(g_ini, "%s\\MauiMallardRevived.ini", g_game_dir);
    char v[16];
    g_log_level = GetEnvironmentVariableA("MMR_LOG_LEVEL", v, sizeof v) ? atoi(v)
                : GetPrivateProfileIntA("debug", "log_level", 1, g_ini);
    if (g_log_level > 0) log_open();
    log_line("Maui Mallard in Cold Shadow - Revived, %s", g_game_dir);
    SetUnhandledExceptionFilter(on_crash);
    allow_data_code();

    /* sharp pictures and menus on scaled displays (the system would stretch a 96 dpi window) */
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    timeBeginPeriod(1);
    SetThreadExecutionState(ES_CONTINUOUS | ES_DISPLAY_REQUIRED | ES_SYSTEM_REQUIRED);

    g_exe = GetModuleHandleA(NULL);
    g_known_exe = is_known_exe(g_exe);
    if (!g_known_exe) log_line("unknown coldshdw.exe: no in-memory fixes (full screen, frame wait)");

    hook_iat(g_exe, "KERNEL32.dll", "LoadLibraryA", my_LoadLibraryA, (void **)&real_LoadLibraryA);
    hook_iat(g_exe, "KERNEL32.dll", "GetProfileStringA", my_GetProfileStringA, NULL);
    hook_iat(g_exe, "KERNEL32.dll", "WriteProfileStringA", my_WriteProfileStringA, NULL);
    hook_iat(g_exe, "USER32.dll", "SystemParametersInfoA", my_SystemParametersInfoA, NULL);
    hook_iat(g_exe, "USER32.dll", "CreateWindowExA", my_CreateWindowExA, (void **)&real_CreateWindowExA);
    hook_iat(g_exe, "USER32.dll", "MoveWindow", my_MoveWindow, (void **)&real_MoveWindow);
    if (!real_LoadLibraryA) real_LoadLibraryA = LoadLibraryA;
    SetWindowsHookExA(WH_CALLWNDPROC, track_destroy, NULL, GetCurrentThreadId());
    input_install(g_exe);

    HMODULE mss = GetModuleHandleA("mss32.dll");
    if (mss) {
        hook_iat(mss, "KERNEL32.dll", "GetProfileStringA", my_GetProfileStringA, NULL);
        cdaudio_install(mss, g_game_dir, muted() ? 0 : GetPrivateProfileIntA("audio", "music_volume", 100, g_ini));
        if (muted()) {
            log_line("test: sound muted");
            hook_iat(mss, "KERNEL32.dll", "LoadLibraryA", mss_LoadLibraryA, (void **)&mss_real_LoadLibraryA);
            hook_iat(mss, "WINMM.dll", "waveOutWrite", mss_waveOutWrite, (void **)&mss_real_waveOutWrite);
        }
    }
    present_config();
    if (g_known_exe) install_patches();
    if (g_log_level >= 2) {
        DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &g_main_thread, 0, FALSE,
                        DUPLICATE_SAME_ACCESS);
        CloseHandle(CreateThread(NULL, 0, watchdog, NULL, 0, NULL));
    }
}

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID reserved)
{
    if (reason == DLL_PROCESS_ATTACH) {
        g_self = inst;
        DisableThreadLibraryCalls(inst);
        start();
    } else if (reason == DLL_PROCESS_DETACH && !reserved) {
        log_close();
    }
    return TRUE;
}
