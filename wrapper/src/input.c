/* Keyboard, gamepad and the message loop of the game.
   - The game reads its keys with GetAsyncKeyState, which sees the keyboard even when another program is in front:
     keys count only while a window of the game is in front.
   - [game] pause_in_background: the game waits while another program is in front (it went on playing).
   - F5 or Alt+Enter: Full Screen on and off (the menu shows "Full Screen F5", the game never had the key); Esc
     leaves Full Screen as in the game. [display] fullscreen=1 starts in Full Screen.
   - F6: the next picture filter (present.c).
   - XInput gamepads (Xbox and compatible) as the game's joystick, D-pad included (the winmm joystick has no D-pad);
     Start is Enter (pause). Other joysticks go through winmm as before.
   - Tests: MMR_TEST_KEYS="<s>:<key>[/<ms held>];<s>:cmd <id>;..." instead of the real keyboard. */
#include "mmr.h"
#include <mmsystem.h>
#include <xinput.h>
#include <stdlib.h>
#include <stdio.h>

#define CMD_FULLSCREEN 0x14             /* Screen > Full Screen */

static struct { BOOL pause_bg, start_fullscreen, gamepad; } cfg = { TRUE, TRUE, TRUE };

static SHORT (WINAPI *real_GetAsyncKeyState)(int);
static BOOL (WINAPI *real_PeekMessageA)(MSG *, HWND, UINT, UINT, UINT);
static UINT (WINAPI *real_joyGetNumDevs)(void);
static MMRESULT (WINAPI *real_joyGetPos)(UINT, JOYINFO *);
static MMRESULT (WINAPI *real_joyGetDevCapsA)(UINT_PTR, JOYCAPSA *, UINT);

/* ---- scripted keys for tests ---- */

typedef struct { DWORD at, until; int vk, cmd; BOOL done; } TestKey;
static TestKey g_keys[128];
static int g_nkeys;

static int vk_of(const char *name)
{
    static const struct { const char *n; int vk; } names[] = {
        { "Return", VK_RETURN }, { "Enter", VK_RETURN }, { "Escape", VK_ESCAPE }, { "Esc", VK_ESCAPE },
        { "Space", VK_SPACE }, { "Left", VK_LEFT }, { "Right", VK_RIGHT }, { "Up", VK_UP }, { "Down", VK_DOWN },
        { "Ctrl", VK_CONTROL }, { "Alt", VK_MENU }, { "Shift", VK_SHIFT }, { "Tab", VK_TAB },
    };
    for (int i = 0; i < ARRAYSIZE(names); i++) if (!lstrcmpiA(name, names[i].n)) return names[i].vk;
    if ((name[0] == 'F' || name[0] == 'f') && atoi(name + 1) >= 1 && atoi(name + 1) <= 12) return VK_F1 + atoi(name + 1) - 1;
    if (!name[1] && ((name[0] >= 'A' && name[0] <= 'Z') || (name[0] >= '0' && name[0] <= '9'))) return name[0];
    if (!name[1] && name[0] >= 'a' && name[0] <= 'z') return name[0] - 32;
    return atoi(name);
}

static void parse_test_keys(void)
{
    char buf[4096];
    if (!GetEnvironmentVariableA("MMR_TEST_KEYS", buf, sizeof buf)) return;
    for (char *tok = strtok(buf, ";"); tok && g_nkeys < ARRAYSIZE(g_keys); tok = strtok(NULL, ";")) {
        char *colon = strchr(tok, ':');
        if (!colon) continue;
        TestKey *k = &g_keys[g_nkeys];
        k->at = (DWORD)(atof(tok) * 1000);
        char *what = colon + 1;
        if (!strncmp(what, "cmd ", 4)) {
            k->cmd = atoi(what + 4);
        } else {
            char *slash = strchr(what, '/');
            DWORD held = slash ? (DWORD)atoi(slash + 1) : 150;
            if (slash) *slash = 0;
            k->vk = vk_of(what);
            k->until = k->at + held;
        }
        g_nkeys++;
    }
    log_line("test keys: %d", g_nkeys);
}

static void run_test_commands(void)
{
    DWORD now = log_ms();
    for (int i = 0; i < g_nkeys; i++) {
        TestKey *k = &g_keys[i];
        if (k->cmd && !k->done && now >= k->at && game_window()) {
            k->done = TRUE;
            log_line("test: command %d", k->cmd);
            PostMessageA(game_window(), WM_COMMAND, k->cmd, 0);
        }
    }
}

static SHORT test_key(int vk)
{
    DWORD now = log_ms();
    for (int i = 0; i < g_nkeys; i++)
        if (g_keys[i].vk == vk && now >= g_keys[i].at && now < g_keys[i].until) return (SHORT)0x8000;
    return 0;
}

/* ---- XInput ---- */

static DWORD (WINAPI *p_XInputGetState)(DWORD, XINPUT_STATE *);

static BOOL pad_state(XINPUT_GAMEPAD *out)
{
    static BOOL tried;
    if (!tried) {
        tried = TRUE;
        HMODULE m = LoadLibraryA("xinput1_4.dll");
        if (!m) m = LoadLibraryA("xinput9_1_0.dll");
        if (m) p_XInputGetState = (void *)GetProcAddress(m, "XInputGetState");
    }
    if (!cfg.gamepad || !p_XInputGetState) return FALSE;
    for (DWORD i = 0; i < XUSER_MAX_COUNT; i++) {
        XINPUT_STATE s;
        if (p_XInputGetState(i, &s) == ERROR_SUCCESS) {
            *out = s.Gamepad;
            return TRUE;
        }
    }
    return FALSE;
}

static BOOL input_allowed(void) { return testing() || game_has_focus(); }

static UINT WINAPI my_joyGetNumDevs(void)
{
    XINPUT_GAMEPAD g;
    UINT n = real_joyGetNumDevs();
    return pad_state(&g) ? max(n, 1) : n;
}

static MMRESULT WINAPI my_joyGetDevCapsA(UINT_PTR id, JOYCAPSA *caps, UINT size)
{
    XINPUT_GAMEPAD g;
    if (id != 0 || !caps || size < sizeof *caps || !pad_state(&g)) return real_joyGetDevCapsA(id, caps, size);
    ZeroMemory(caps, size);
    lstrcpyA(caps->szPname, "XInput gamepad");
    caps->wXmax = caps->wYmax = caps->wZmax = 65535;
    caps->wNumButtons = caps->wMaxButtons = 4;
    caps->wMaxAxes = caps->wNumAxes = 2;
    caps->wPeriodMin = 10;
    caps->wPeriodMax = 1000;
    return JOYERR_NOERROR;
}

static WORD axis(SHORT v, BOOL invert)
{
    int a = invert ? -(int)v - 1 : v;
    if (abs(a) < XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE) a = 0;
    return (WORD)(a + 32768);
}

static MMRESULT WINAPI my_joyGetPos(UINT id, JOYINFO *ji)
{
    XINPUT_GAMEPAD g;
    if (id != 0 || !ji || !pad_state(&g)) {
        MMRESULT r = real_joyGetPos(id, ji);
        if (r == JOYERR_NOERROR && ji && !input_allowed()) ji->wButtons = 0;
        return r;
    }
    ZeroMemory(ji, sizeof *ji);
    ji->wXpos = ji->wYpos = 32768;
    if (!input_allowed()) return JOYERR_NOERROR;
    ji->wXpos = axis(g.sThumbLX, FALSE);
    ji->wYpos = axis(g.sThumbLY, TRUE);
    if (g.wButtons & XINPUT_GAMEPAD_DPAD_LEFT) ji->wXpos = 0;
    if (g.wButtons & XINPUT_GAMEPAD_DPAD_RIGHT) ji->wXpos = 65535;
    if (g.wButtons & XINPUT_GAMEPAD_DPAD_UP) ji->wYpos = 0;
    if (g.wButtons & XINPUT_GAMEPAD_DPAD_DOWN) ji->wYpos = 65535;
    if (g.wButtons & XINPUT_GAMEPAD_A) ji->wButtons |= JOY_BUTTON1;
    if (g.wButtons & XINPUT_GAMEPAD_B) ji->wButtons |= JOY_BUTTON2;
    if (g.wButtons & XINPUT_GAMEPAD_X) ji->wButtons |= JOY_BUTTON3;
    if (g.wButtons & XINPUT_GAMEPAD_Y) ji->wButtons |= JOY_BUTTON4;
    return JOYERR_NOERROR;
}

/* ---- keyboard ---- */

static SHORT WINAPI my_GetAsyncKeyState(int vk)
{
    if (vk == VK_ESCAPE && g_leave_fullscreen && game_fullscreen()) return (SHORT)0x8001;
    if (testing()) return test_key(vk);
    if (!game_has_focus()) return 0;
    SHORT s = real_GetAsyncKeyState(vk);
    XINPUT_GAMEPAD g;
    if (vk == VK_RETURN && pad_state(&g) && (g.wButtons & XINPUT_GAMEPAD_START)) s |= (SHORT)0x8000;
    return s;
}

/* ---- the message loop ---- */

static void toggle_fullscreen(void)
{
    if (game_fullscreen()) g_leave_fullscreen = TRUE;
    else if (game_window()) PostMessageA(game_window(), WM_COMMAND, CMD_FULLSCREEN, 0);
}

static BOOL is_toggle_key(const MSG *m)
{
    if (m->message == WM_KEYDOWN && m->wParam == VK_F5 && !(m->lParam & 0x40000000)) return TRUE;
    return m->message == WM_SYSKEYDOWN && m->wParam == VK_RETURN && (m->lParam & 0x20000000) && !(m->lParam & 0x40000000);
}

static BOOL should_wait(void)
{
    HWND w = game_window();
    return cfg.pause_bg && !testing() && w && IsWindow(w) && !game_has_focus();
}

static BOOL WINAPI my_PeekMessageA(MSG *m, HWND h, UINT mn, UINT mx, UINT rm)
{
    static BOOL started;
    HWND w = game_window();
    if (!started && w && IsWindowVisible(w)) {
        started = TRUE;
        if (cfg.start_fullscreen) PostMessageA(w, WM_COMMAND, CMD_FULLSCREEN, 0);
    }
    if (g_nkeys) run_test_commands();
    BOOL waited = FALSE;
    for (;;) {
        if (real_PeekMessageA(m, h, mn, mx, rm)) {
            if (m->message == WM_KEYDOWN && m->wParam == VK_F6) {
                if (!(rm & PM_REMOVE)) real_PeekMessageA(m, h, mn, mx, PM_REMOVE);
                if (!(m->lParam & 0x40000000)) present_next_filter();
                continue;
            }
            if (is_toggle_key(m)) {
                if (!(rm & PM_REMOVE)) real_PeekMessageA(m, h, mn, mx, PM_REMOVE);
                log_debug("toggle full screen (%s)", m->message == WM_KEYDOWN ? "F5" : "Alt+Enter");
                toggle_fullscreen();
                continue;
            }
            return TRUE;
        }
        if (!should_wait()) {
            if (waited) log_debug("game in front again");
            return FALSE;
        }
        if (!waited) log_debug("game in the background: waiting");
        waited = TRUE;
        MsgWaitForMultipleObjects(0, NULL, FALSE, 250, QS_ALLINPUT);
    }
}

void input_install(HMODULE exe)
{
    cfg.pause_bg = GetPrivateProfileIntA("game", "pause_in_background", 1, g_ini) != 0;
    cfg.start_fullscreen = GetPrivateProfileIntA("display", "fullscreen", 1, g_ini) != 0;
    cfg.gamepad = GetPrivateProfileIntA("input", "xinput_gamepad", 1, g_ini) != 0;
    log_line("input: pause in background %d, start in full screen %d, XInput gamepad %d", cfg.pause_bg,
             cfg.start_fullscreen, cfg.gamepad);
    parse_test_keys();
    hook_iat(exe, "USER32.dll", "GetAsyncKeyState", my_GetAsyncKeyState, (void **)&real_GetAsyncKeyState);
    hook_iat(exe, "USER32.dll", "PeekMessageA", my_PeekMessageA, (void **)&real_PeekMessageA);
    hook_iat(exe, "WINMM.dll", "joyGetNumDevs", my_joyGetNumDevs, (void **)&real_joyGetNumDevs);
    hook_iat(exe, "WINMM.dll", "joyGetPos", my_joyGetPos, (void **)&real_joyGetPos);
    hook_iat(exe, "WINMM.dll", "joyGetDevCapsA", my_joyGetDevCapsA, (void **)&real_joyGetDevCapsA);
}
