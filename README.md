# Maui Mallard in Cold Shadow Revived

*[Leggi in italiano](README.it.md)*

[![Support me on Ko-fi](https://ko-fi.com/img/githubbutton_sm.svg)](https://ko-fi.com/xsauroxplayer)

![The Mojo Mansion without filters, full screen at 1920x1440](docs/screenshot-original.png)

**Maui Mallard in Cold Shadow** (Disney Interactive, 1996), the Windows 95 platformer, runs on Windows 10 and 11
from a folder: full screen at the monitor's resolution, smooth pixel art filters, CD music, nothing installed into
Windows.

The game needs SciTech WinDirect and WinG, which today's Windows no longer runs. This project gives it a new
`WDIR62F.dll` that carries WinDirect, WinG and SciTech PM written on Direct3D 11: the game's files stay unchanged,
Windows loads the DLL with them and the game starts as always.

## Play

The release holds the port only. The game itself is sold on
[GOG](https://www.gog.com/en/game/maui_mallard_in_cold_shadow): you need your own copy.

1. Install Maui Mallard in Cold Shadow from GOG.
2. Download `MauiMallard-Revived.zip` from the [Releases](../../releases) page and extract it.
3. Run `Setup-from-GOG.bat`: it copies the game's files from the GOG folder (it finds it, or asks for it) into
   this folder. The GOG folder is only read.
4. Run `coldshdw.exe` in this folder.

No installation, no administrator rights, nothing written to the registry, to WIN.INI or to Windows' folders. The
game's options, the port's settings and the log stay in the game's folder.

| Key | Effect |
| --- | --- |
| F5 or Alt+Enter | full screen or window (Esc goes back to the window, as in the original) |
| **F6** | next picture filter: `xbr`, `crt`, `sharp`, `nearest`, `smooth`; the choice is kept |
| Arrows, A S D, Z X, Enter | the game's keys (move, attacks, jump, morph, pause), changed in Options > Controls |

## What it fixes

- **Full screen.** The game's "Full Screen" switched the display to VGA mode 13h and wrote to the video memory and
  the VGA ports, which Windows 10/11 do not allow: it crashed. It is now a borderless window over the monitor,
  without changing the screen mode, and the game starts in it. Alt+Tab returns to the window.
- **Resolution and filters.** The 320x200 picture is scaled with Direct3D 11 to the whole monitor, keeping the 4:3
  shape it had on a monitor of its time. Filters (F6 in the game):
  - `xbr` (default): the edges of the pixel art are rebuilt along their direction (xBR rules), so diagonals and
    curves are smooth while colours and details stay the original ones;
  - `crt`: scanlines and aperture grille of a monitor of the time;
  - `sharp`: crisp square pixels, with no uneven pixels at any size; `nearest`; `smooth` (bilinear).
- **WinG.** GOG's installer copies `WING32.DLL` into `Windows\SysWOW64` as administrator; the port carries WinG.
- **Crash at the first logos.** The engine runs drawing code it builds in data memory; where Windows' DEP is on for
  every program, it crashed. The port turns DEP off for the game's process only.
- **CPU.** The game waited for each frame spinning at 100% of a core; it now sleeps, about 3%, at the same 65
  frames a second.
- **Keyboard.** The game read the keyboard even when another program was in front, and went on playing; now keys
  count only while the game is in front, and it pauses in the background (`pause_in_background`).
- **Settings and screen saver.** The game kept its options in WIN.INI and turned the screen saver and power saving
  off system-wide; the options now go to the ini beside it, and the display only stays on while the game runs.
- **CD music** plays from GOG's OGG tracks with the port's own decoder (GOG's replacement `winmm.dll` is not used).
- **Gamepads.** Xbox and compatible gamepads work as the game's joystick, D-pad included; Start is pause.
- DPI aware: sharp with Windows' display scaling.

## Settings

`MauiMallardRevived.ini`, beside the game (open it with Notepad):

| Section | Key | Values (default first) | Effect |
| --- | --- | --- | --- |
| `[display]` | `fullscreen` | `1`, `0` | start in full screen |
| `[display]` | `filter` | `xbr`, `crt`, `sharp`, `nearest`, `smooth` | picture filter (F6 switches it in the game) |
| `[display]` | `aspect` | `4:3`, `pixel`, `stretch` | 4:3 monitor shape, square pixels (16:10), or fill the screen |
| `[display]` | `integer_scale` | `0`, `1` | only whole multiples of 320 pixels |
| `[display]` | `window_scale` | `0`, `1`, `2`... | window size in multiples of 320x240; 0 = as large as fits |
| `[display]` | `vsync` | `0`, `1` | wait for the monitor's refresh |
| `[display]` | `renderer` | `d3d11`, `gdi` | GDI for systems without Direct3D 11 (nearest and smooth only) |
| `[game]` | `pause_in_background` | `1`, `0` | the game waits while another program is in front |
| `[input]` | `xinput_gamepad` | `1`, `0` | Xbox and compatible gamepads |
| `[audio]` | `music_volume` | `100`, 0-100 | CD music volume |
| `[debug]` | `log_level` | `1`, `0`, `2` | `MauiMallardRevived_log.txt`: 0 nothing, 1 start and problems, 2 everything |

The `[COLDSHDW]` section holds the game's own options (keys, sound, music), as it did in WIN.INI.

## Building

You need Visual Studio 2022 with C++ and the Windows SDK (its `fxc` compiles the shaders), 7-Zip, and for the
game folder Python 3 with innoextract. The game is not in this repository.

```
powershell -ExecutionPolicy Bypass -File tools/make_dist.ps1
```

runs `build.bat` and writes `dist\MauiMallard-Revived.zip` (the DLLs, settings, readme and `Setup-from-GOG.bat`).
For development, `python tools\build.py` makes `game\` from GOG's offline installer
(`setup_maui_mallard_in_cold_shadow_*.exe`, in `orig\`) and the port's files.

| Path | Content |
| --- | --- |
| `wrapper\src\` | the sources of `WDIR62F.dll` (C): `main.c` hooks, patches and frame pacing, `windirect.c` full screen and VGA, `wing.c` WinG, `present.c` / `present.hlsl` Direct3D 11 and the filters, `input.c` keyboard and gamepads, `cdaudio.c` CD music |
| `wrapper\src\pmpro.c` | `PMPRO62F.dll`: forwards SciTech PM to `WDIR62F.dll` |
| `wrapper\MauiMallardRevived.ini` | the default settings |
| `tools\` | `build.py`, `make_dist.ps1`, `Setup-from-GOG.bat`, `run_test.ps1` and `deskrun.c` (background tests), `disasm.py`, Ghidra export script `ghidra\` |
| `NOTES.md` | how the game and the port work, and the findings behind each fix |

## Testing

`tools\run_test.ps1` runs the game from `game\` on a hidden desktop of its own, muted, with scripted keys, saves
frames and window captures and prints the log: the computer stays usable meanwhile. From the start to the first
level:

```
powershell -ExecutionPolicy Bypass -File tools/run_test.ps1 -Seconds 40 -ShotsEvery 3 -Keys "13:Return;20:Return;24:Return;30:Right/4000"
```

| Variable | Effect |
| --- | --- |
| `MMR_TEST_KEYS="<s>:<key>[/<ms>];<s>:cmd <menu id>"` | the test's keys and menu commands, instead of the keyboard |
| `MMR_SHOTS=s` | save the picture every s seconds in `game\shots` |
| `MMR_MUTE=1` | no sound |
| `MMR_LOG_LEVEL=n` | log level, replaces `[debug] log_level` |

## License

The code in this repository is under the [MIT license](LICENSE). `stb_vorbis.c` is by Sean Barrett (public
domain or MIT). Maui Mallard in Cold Shadow and its data belong to their rights holders.

## Support

This project is free. If you find it useful, you can [buy me a coffee on Ko-fi](https://ko-fi.com/xsauroxplayer).
