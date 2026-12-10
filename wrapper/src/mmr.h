/* Maui Mallard in Cold Shadow - Revived: shared declarations of our WDIR62F.dll */
#pragma once
#include <windows.h>
#include "log.h"

extern HMODULE g_self;                  /* this DLL */
extern char g_game_dir[MAX_PATH];       /* folder of coldshdw.exe, no trailing backslash */
extern char g_ini[MAX_PATH];            /* MauiMallardRevived.ini next to the game */
extern BOOL g_known_exe;                /* the coldshdw.exe we know (in-memory patches applied) */

/* main.c */
void hook_iat(HMODULE mod, const char *dll, const char *fn, void *repl, void **orig);
BOOL game_has_focus(void);              /* a window of this process is the foreground window */
BOOL testing(void);                     /* a test run (scripted keys, no real keyboard) */
int game_fullscreen(void);              /* the game is in its "Full Screen" (VGA) mode */
HWND game_window(void);                 /* the game's main window, once created */
/* in-memory patches: n bytes at va, checked against expect first */
BOOL patch_bytes(DWORD va, const void *expect, const void *repl, int n, const char *what);
BOOL patch_branch(DWORD va, BYTE op, const void *expect, int n, void *target, const char *what); /* E8 call / E9 jmp */

/* present.c: shows a 320x200 picture scaled into a window with Direct3D 11 (GDI if that fails) */
void present_config(void);
void present_frame8(HWND hwnd, const BYTE *px, int pitch, int w, int h, const RGBQUAD pal[256]);
void present_next_filter(void);         /* F6: the next [display] filter */
void present_repaint(HWND hwnd);        /* WM_PAINT of a window we draw: shows the last frame again */
void present_window_gone(HWND hwnd);    /* the window is destroyed: let go of its swap chain */
void window_client_size(HWND hwnd, int *cw, int *ch); /* our window size for the game's 320x200 picture */

/* windirect.c: WinDirect + SciTech PM (the game's "Full Screen" mode on VGA mode 13h) */
void vga_install_patches(void);
extern volatile BOOL g_leave_fullscreen; /* the game reads Esc once: it goes back to its window */

/* input.c */
void input_install(HMODULE exe);

/* cdaudio.c: the MCI "cdaudio" device of MSS32.DLL, playing MUSIC\TrackNN.ogg */
void cdaudio_install(HMODULE mss, const char *game_dir, int volume);
