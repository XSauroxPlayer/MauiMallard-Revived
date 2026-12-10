# Maui Mallard in Cold Shadow (Disney Interactive, 1996): port notes

Goal: the original Windows 95 game runs on Windows 10/11 from its folder, at the monitor's resolution, with nothing
installed and nothing written to Windows (no registry, no WIN.INI, no System32/SysWOW64 files, no AppData).

## Sources

| Path | Contents |
| --- | --- |
| `mauimallardincoldshadow.zip` | as received: GOG installer + manual |
| `orig/maui_mallard_in_cold_shadow/setup_maui_mallard_in_cold_shadow_1.0_(28646).exe` | GOG installer, Inno Setup 5.6.2, unpacked with innoextract 1.9 (`scratch/tools/innoextract/`), never run |
| `extracted/` | the installer unpacked (reference) |
| `decomp/coldshdw/` | `all.c`, `functions.tsv`, `strings.tsv` of coldshdw.exe (Ghidra headless, `tools/ghidra/ExportDecomp.java`) |
| `decomp/gog_wdir/`, `decomp/gog_winmm/` | GOG's replacement DLLs, decompiled for reference only |
| `ghidra_project/` | Ghidra project `ColdShadow` |
| `scratch/manual/` | the manual (PDF) |

Ghidra (headless): `analyzeHeadless ghidra_project ColdShadow -import decomp\coldshdw.exe -scriptPath tools\ghidra
-postScript ExportDecomp.java decomp\coldshdw` (JAVA_HOME set to a JDK).

## The GOG build

English only. Installer contents (`{app}`):

- `coldshdw.exe` 507824 bytes, PE timestamp `0x324C2E4C` (1996-09-27), image size `0x9F000`, MSVC 4, no NX flag.
  GOG changed the default window to 1024x600 and the Screen > Window menu (1024x600 / 640x400 / Resized).
- `MAUI.SIF` (sprites), `CMPR\` (levels, pictures, palettes), `DIGSNDS\` (WAV effects), `MUSIC\Track02..24.ogg`
  (the CD's audio tracks, 44.1 kHz stereo; track 1 was data).
- `MSS32.DLL` (Miles Sound System 3.x, 1996): sound effects (DirectSound or waveOut) and CD music (`AIL_redbook_*`,
  which uses MCI `cdaudio` with `mciSendCommandA`).
- `WDIR62F.DLL`, `PMPRO62F.DLL`: GOG rebuilds (MSVC 2015, "Patched_dll" in their debug path) of SciTech
  WinDirect 6.2 and PM: a black topmost popup for "Full Screen", nothing for the VGA. Not used.
- `winmm.dll` (GOG, MinGW): CD audio from the OGG files via libvorbisfile. Not used.
- `wing\WING32.DLL` (WinG for NT): GOG's `copydll.cmd` copies it into `Windows\SysWOW64` as administrator. Not used.
- `DISPDIB.DLL`, `MSS16.DLL`, `MSSB16.TSK`: 16-bit, Windows 3.1 only. Not used.

Imports of coldshdw.exe: KERNEL32, USER32, GDI32, comdlg32 (unused: the File menu has only New Game and Exit),
WINMM (`timeGetTime`, `joyGetPos`, `joyGetDevCapsA`, `joyGetNumDevs`, `waveOutGetNumDevs`), mss32, WDIR62F by
ordinal (2 `WD_startFullScreen`, 3 `WD_restoreGDI`, 7 `WD_flushEvent`, 9 `WD_setTimerTick`), PMPRO62F by ordinal
(16 `PM_mapPhysicalAddr`, 26 `PM_int86`). WinG is loaded with `LoadLibraryA("WING32.DLL")` (0x423c6a).

## How the game works

- WinMain 0x42bc5b, WndProc 0x42c142, menu `MENUDEMO`. Settings in WIN.INI `[COLDSHDW]`: `OPTS` (13 keys + music,
  sound, button layout, `%4hx` each; written at WM_DESTROY), `DSDISABLE=TRUE`, `NOCDCIH=TRUE` (skip the CD search
  at 0x42bb0a: it looks for `\csinst\csinst.z` and a volume label `CLD*` on CD drives; no CD check otherwise: the
  "Couldn't find the Cold Shadow CD-ROM!" string is never used).
- Picture: 320x200, 8 bits. The game draws in a 608x496 WinG bitmap (top-down; the view at +0x80,+0x80 plus the
  scroll) and the palette in `0x45f120` (768 bytes, 6-bit VGA values).
  - Window mode (`[0x476608] == 0`): 0x423fe0 sets the WinG colour table and `WinGStretchBlt`s the 320x200 view to
    the client area, every frame and on WM_PAINT.
  - "Full Screen" (menu id 0x14, `[0x476608] == 1`): `WD_startFullScreen(hwnd, 320, 200)`, `PM_int86(0x10, ax=0x13)`,
    `PM_mapPhysicalAddr(0xA0000)`; 0x426570 copies the view into the VGA memory after waiting for the retrace on
    port 3DAh (0x426498, skipped when `[0x45f104]` is set; F8 toggles it); 0x426520 writes the palette with
    `OUT 3C8h` / `REP OUTSB 3C9h`. Port instructions are privileged on NT: this mode crashed. Esc (or Alt+F4)
    goes back: `WD_restoreGDI`.
- Frame loops (window and Full Screen, title, story, levels): 0x4290b7, ~0x429200, ~0x42a3c4. Game clock in
  ms * 16: last frame `[0x460054]`, frame period `[0x476504]` = ticks per frame * 16000 / 65 (246 = 65 Hz; the
  frame skip `[0x4764fc]` adapts it). They wait for the next frame spinning on timeGetTime (0x4290dd, 0x429564,
  0x429684, 0x42aa5a, 0x42aae3; the Full Screen ones wait 7 ms less, then for the retrace). Copies to the VGA from
  0x42911d, 0x4295a3, 0x4296bf, 0x42aa99, 0x42ab1a.
- Code in data memory: the engine calls drawing routines it keeps in memory allocated as data (e.g. through the
  table at `[0x4606dc]`). On a system with DEP on for every program (policy OptOut, as on the test PC) it crashed
  12 s in, at the end of the logos (execute access violation at a heap address).
- Input: `GetAsyncKeyState` only (keys from `OPTS`, default arrows, A/S/D attack/jump/morph, Z quick morph,
  X teleport, Enter pause, F8 retrace wait on/off, Alt+F4, Esc; F1-F3/F9 cheats when `[0x467f52]`). It reads the
  keyboard even when another program is in front, and in window mode the game kept running in the background.
  Joystick 0 through `joyGetPos` (X/Y thresholds at 1/4 and 3/4 of the range, 4 buttons).
- Sound: MSS `AIL_waveOutOpen` 44.1/22/11 kHz 8-bit mono; DirectSound cooperative level set on the full screen
  window (0x4077d9). CD music: `AIL_redbook_open(drive)`, needs >= 13 tracks, `AIL_redbook_track_info` for tracks
  2..n-1 (ms), `AIL_redbook_play(start, end)`; the game replays a track itself when its time has passed.
- `SystemParametersInfoA` turns the screen saver and monitor power saving off for the session (set back at exit).

## The port (`wrapper/`)

Our `WDIR62F.dll` (CMake, C, 32-bit) replaces WinDirect; `PMPRO62F.dll` only forwards PM to it. The unchanged
coldshdw.exe loads both from its folder. In-memory patches only for the known build (timestamp `0x324C2E4C`, image at
0x400000, size 0x9F000), each checking the original bytes first.

- `main.c`: hooks of the exe's imports: `LoadLibraryA("WING32.DLL")` returns this module (WinG is in it);
  `GetProfileStringA`/`WriteProfileStringA` (exe and MSS32) -> `MauiMallardRevived.ini`; `SystemParametersInfoA`
  sets ignored (the display stays on with `SetThreadExecutionState`); `MoveWindow` (first placement: a 4:3 client
  area, the largest multiple of 320x240 in 85% of the screen, `[display] window_scale`); per-monitor DPI aware v2.
  DEP off for the process (`SetProcessDEPPolicy(0)`; where not allowed, a vectored handler makes the faulting
  memory executable). Frame waits: the five timeGetTime calls of the wait loops are calls to `clock_frame` /
  `clock16_frame`, which sleep until ~1 ms before the frame is due (100% of a core -> ~3%; the Full Screen loops
  wait the whole period, as the retrace wait is gone). Test helpers: `MMR_MUTE`, watchdog (log level 2: frames per
  10 s, where the main thread is when no frame comes for 2 s).
- `wing.c`: WinG as on NT (DIB section in a memory DC); `WinGStretchBlt`/`WinGBitBlt` of the game's bitmap to a
  window -> `present_frame8`.
- `windirect.c`: Full Screen = our popup window over the monitor (no display mode change), the game window hidden
  meanwhile. `PM_mapPhysicalAddr(0xA0000)` = our 64 KB buffer. Patches: 0x4264aa `jne`->`jmp` (no retrace wait),
  0x426520 / 0x426548 `jmp` to our palette functions, the five copy calls -> `vga_frame` (copy, then show).
  Leaving the popup (Alt+Tab) or Close on it returns to the window (the game reads Esc once).
- `present.c` + `present.hlsl` (compiled by the build with the SDK's fxc): Direct3D 11, flip-discard swap chain per
  window, 320x200 BGRA texture, one full-screen triangle; filters xbr (xBR level 2 edge rules, antialiased) and crt
  (scanline beams, aperture grille) besides the ones below, F6 cycles them and saves the choice;
  `[display] filter` sharp (nearest look, blended block edges: no uneven pixels at any scale) / nearest / smooth;
  `aspect` 4:3 / pixel / stretch; `integer_scale`; `vsync`; `renderer=gdi` (StretchDIBits). `MMR_SHOTS=n`: frame
  BMPs in `game\shots`.
- `input.c`: `GetAsyncKeyState` = 0 unless a window of the game is in front; `[game] pause_in_background` (the
  game's PeekMessage waits while it is in the background); F5 / Alt+Enter toggle Full Screen (menu id 0x14);
  `[display] fullscreen=1` posts it at start; XInput gamepad as joystick 0 (D-pad, left stick, A/B/X/Y = buttons
  1-4, Start = Enter); `MMR_TEST_KEYS`.
- `cdaudio.c` (from the Tarzan port): MCI `cdaudio` in MSS32's `mciSendCommandA`, `MUSIC\TrackNN.ogg` with
  stb_vorbis, waveOut. MSS asks status (0x814) per track at start, then plays (0x806) in milliseconds.

## Building and testing

- `build.bat` (VS 2022, CMake, Win32) -> `wrapper\build\out\Release\WDIR62F.dll`, `PMPRO62F.dll`, `deskrun.exe`.
- `python tools/build.py [--out game]`: game folder from the GOG installer (innoextract), our DLLs, default ini
  (an existing one is kept).
- `tools/make_dist.ps1` -> `dist\MauiMallard-Revived.zip`: the port only (DLLs, ini, `README-Revived.txt`,
  `Setup-from-GOG.bat`). The game is sold on GOG, so the release holds none of its files: the user's
  `Setup-from-GOG.bat` copies coldshdw.exe, MAUI.SIF, MSS32.DLL, CMPR, DIGSNDS, MUSIC from the GOG folder (argument,
  `HKLM\SOFTWARE\WOW6432Node\GOG.com\Games\1956067111` `path`, the usual GOG folders, or asked).
- `powershell -File tools/run_test.ps1 -Seconds 40 -ShotsEvery 3 [-Keys "13:Return;30:Right/4000;35:S;40:cmd 20"]
  [-Ini "display.fullscreen=0"] [-WinShots 10]`: runs the game on a hidden desktop (`tools/deskrun.c`), muted, with
  scripted keys only; frames in `game\shots`, window captures in `scratch\test`, log printed at the end.
  `DESKRUN_ACTIONS="14:key #32770 13"` answers a message box.
- `python tools/disasm.py <hex address> [count]`: capstone disassembly of `decomp/coldshdw.exe`.

## Verified (hidden desktop tests, 2026-12-10)

Logos, title, menu, story, level 1 (Mojo Mansion): walk, jump, shoot, scroll; Full Screen at start (3440x1440,
4:3 picture 1920x1440), Esc -> window, menu Full Screen again, Alt+F4 -> quit dialog -> Yes -> `OPTS` saved in the
ini; CD music tracks 2 and 6 started; ~65 frames a second in both modes, ~3% of a core; GDI renderer.

Not verified yet: sound effects through DirectSound and the music heard (tests are muted), an XInput gamepad,
a display scaled above 100%.
