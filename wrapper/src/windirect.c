/* SciTech WinDirect (WDIR62F.dll) and PM (PMPRO62F.dll): the game's "Full Screen" mode (Screen menu).
   On Windows 95 WinDirect took the display over, the game set VGA mode 13h with an int 10h (PM_int86), copied
   every frame into the VGA memory at 0xA0000 (PM_mapPhysicalAddr), set the palette on the VGA ports 3C8h/3C9h and
   waited for the vertical retrace on port 3DAh. On Windows NT the port instructions are not allowed (the game
   crashed), so:
     - the VGA memory is a buffer of ours, and the mode a window of ours over the whole monitor (no mode change);
     - the port code is patched in memory: the palette routines jump here, the retrace wait is skipped;
     - after the game's copies of a frame into it (0x426570) the buffer is shown scaled (present.c).
   Esc (as in the game) or leaving the window goes back to the game's window. */
#include "mmr.h"


volatile BOOL g_leave_fullscreen;

static __declspec(align(16)) BYTE g_vga[0x10000 + 64];
static RGBQUAD g_vga_pal[256];
static HWND g_fs, g_owner;              /* our full screen window, the game's window it stands for */
static BOOL g_active;                   /* WD_startFullScreen .. WD_restoreGDI */

#define G_DAC ((const BYTE *)0x45f120)   /* the game's palette, 256 x RGB, 6 bits each (VGA DAC values) */

static BYTE dac8(BYTE v) { v &= 63; return (BYTE)((v << 2) | (v >> 4)); }

static void show_vga(void)
{
    if (g_fs) present_frame8(g_fs, g_vga, 320, 320, 200, g_vga_pal);
}

/* ---- the patched port code ---- */

/* 0x426520: OUT 3C8h,0 then REP OUTSB of the 768 DAC bytes at 0x45f120 */
static void __cdecl vga_set_palette(void)
{
    for (int i = 0; i < 256; i++) {
        g_vga_pal[i].rgbRed = dac8(G_DAC[i * 3]);
        g_vga_pal[i].rgbGreen = dac8(G_DAC[i * 3 + 1]);
        g_vga_pal[i].rgbBlue = dac8(G_DAC[i * 3 + 2]);
        g_vga_pal[i].rgbReserved = 0;
    }
}

/* 0x426548: one DAC entry, 0x00RRGGBB in 6-bit values (never called by the retail game) */
static void __cdecl vga_set_entry(int index, DWORD rgb)
{
    index &= 255;
    g_vga_pal[index].rgbRed = dac8((BYTE)(rgb >> 16));
    g_vga_pal[index].rgbGreen = dac8((BYTE)(rgb >> 8));
    g_vga_pal[index].rgbBlue = dac8((BYTE)rgb);
}

/* the frame loops called 0x426570: copy the 320x200 view of the game's bitmap at (x, y) into the VGA memory */
static void __cdecl vga_frame(int x, int y)
{
    ((void (__cdecl *)(int, int))0x426570)(x, y);
    show_vga();
}

void vga_install_patches(void)
{
    static const BYTE retrace[] = { 0x75, 0x19 }, no_retrace[] = { 0xEB, 0x19 };   /* jne -> jmp over the IN loops */
    static const BYTE pal_all[] = { 0x66, 0xB8, 0x00, 0x01, 0x66 };
    static const BYTE pal_one[] = { 0x55, 0x8B, 0xEC, 0x8B, 0x5D };
    static const DWORD copy_calls[] = { 0x42911d, 0x4295a3, 0x4296bf, 0x42aa99, 0x42ab1a };
    patch_bytes(0x4264aa, retrace, no_retrace, 2, "VGA retrace wait");
    patch_branch(0x426520, 0xE9, pal_all, 5, vga_set_palette, "VGA palette");
    patch_branch(0x426548, 0xE9, pal_one, 5, vga_set_entry, "VGA palette entry");
    for (int i = 0; i < ARRAYSIZE(copy_calls); i++) {
        BYTE call_copy[5] = { 0xE8 };
        *(DWORD *)(call_copy + 1) = 0x426570 - (copy_calls[i] + 5);
        patch_branch(copy_calls[i], 0xE8, call_copy, 5, vga_frame, "VGA frame copy");
    }
}

/* ---- the full screen window ---- */

static LRESULT CALLBACK fs_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_ACTIVATE:
        if (LOWORD(wp) == WA_INACTIVE && g_active && !testing()) {
            log_debug("full screen: window left, back to the game's window");
            g_leave_fullscreen = TRUE;
        }
        break;
    case WM_SETCURSOR:
        SetCursor(NULL);
        return TRUE;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        BeginPaint(hwnd, &ps);
        EndPaint(hwnd, &ps);
        present_repaint(hwnd);
        return 0;
    }
    case WM_CLOSE:                      /* Alt+F4, or Close on the taskbar: back to the window, which asks to quit */
        g_leave_fullscreen = TRUE;
        if (g_owner) PostMessageA(g_owner, WM_CLOSE, 0, 0);
        return 0;
    case WM_SYSCOMMAND:
        if ((wp & 0xFFF0) == SC_KEYMENU || (wp & 0xFFF0) == SC_SCREENSAVE || (wp & 0xFFF0) == SC_MONITORPOWER) return 0;
        break;
    }
    return DefWindowProcA(hwnd, msg, wp, lp);
}

static HWND create_fs_window(HWND owner)
{
    static ATOM cls;
    if (!cls) {
        WNDCLASSA wc = { 0 };
        wc.lpfnWndProc = fs_proc;
        wc.hInstance = g_self;
        wc.hIcon = owner ? (HICON)GetClassLongPtrA(owner, GCLP_HICON) : NULL;
        wc.hbrBackground = GetStockObject(BLACK_BRUSH);
        wc.lpszClassName = "MauiMallardFullScreen";
        cls = RegisterClassA(&wc);
    }
    MONITORINFO mi = { sizeof mi };
    GetMonitorInfoA(MonitorFromWindow(owner, MONITOR_DEFAULTTOPRIMARY), &mi);
    RECT m = mi.rcMonitor;
    char title[128] = "Maui Mallard in Cold Shadow";
    if (owner) GetWindowTextA(owner, title, sizeof title);
    return CreateWindowExA(WS_EX_APPWINDOW, "MauiMallardFullScreen", title, WS_POPUP, m.left, m.top, m.right - m.left,
                           m.bottom - m.top, NULL, NULL, g_self, NULL);
}

/* ---- WinDirect ---- */

HWND __cdecl WD_startFullScreen(HWND owner, int xres, int yres)
{
    log_line("WD_startFullScreen(%p, %dx%d)", (void *)owner, xres, yres);
    if (g_active) return g_fs;
    g_owner = owner;
    g_leave_fullscreen = FALSE;
    g_fs = create_fs_window(owner);
    if (!g_fs) {
        log_line("full screen window: error %lu", GetLastError());
        return NULL;
    }
    g_active = TRUE;
    ShowWindow(g_fs, SW_SHOW);
    SetForegroundWindow(g_fs);
    SetFocus(g_fs);
    if (owner) {
        ShowWindow(owner, SW_HIDE);
        EnableWindow(owner, FALSE);
    }
    ZeroMemory(g_vga, sizeof g_vga);
    return g_fs;
}

void __cdecl WD_restoreGDI(void)
{
    log_line("WD_restoreGDI");
    if (!g_active) return;
    g_active = FALSE;
    g_leave_fullscreen = FALSE;
    if (g_owner) {
        EnableWindow(g_owner, TRUE);
        ShowWindow(g_owner, SW_SHOW);
        SetForegroundWindow(g_owner);
    }
    DestroyWindow(g_fs);
    g_fs = NULL;
}

void __cdecl WD_flushEvent(unsigned mask) { }

unsigned long __cdecl WD_setTimerTick(unsigned long ticks)
{
    log_debug("WD_setTimerTick(%lu)", ticks);
    return 0;
}

int game_fullscreen(void) { return g_active; }

/* ---- PM ---- */

/* SciTech RMREGS: ax is the first word */
int __cdecl PM_int86(int intno, WORD *in, WORD *out)
{
    log_debug("PM_int86(0x%x, ax 0x%04x)", intno, in ? in[0] : 0);
    if (intno == 0x10 && in && in[0] == 0x13) ZeroMemory(g_vga, sizeof g_vga);    /* set mode 13h clears it */
    return in ? in[0] : 0;
}

void *__cdecl PM_mapPhysicalAddr(unsigned long base, unsigned long limit)
{
    log_debug("PM_mapPhysicalAddr(0x%lx, 0x%lx)", base, limit);
    if (base == 0xA0000 && limit < sizeof g_vga) return g_vga;
    log_line("PM_mapPhysicalAddr(0x%lx, 0x%lx): not the VGA memory", base, limit);
    return NULL;
}
