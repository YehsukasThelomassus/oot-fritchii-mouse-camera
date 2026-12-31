/* ZeldaMouse: mouse helper for the 1:1 camera. Pointer capture comes from mouse_capture.h (exgde/oot-lichii-keyboard-mouse, MIT).
   Added here: acceleration, aiming while the right button is held (a local "network controller" right stick, only
   127.0.0.1), hiding the pointer (Ctrl+F9) at the first controller input, and live control on one mouse button
   (the FORWARD side button; BACK is left to the game)
     tap   next camera speed (1..7, beeps get higher; after 7 comes 1)
     hold  acceleration on (long high beep) / off (long low beep)
   ZeldaMouse.exe --resident   stays running      ZeldaMouse.exe <program>   starts that program, then the same */
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <mmsystem.h>
#include "mouse_capture.h"
#include <xinput.h>
#include <shellapi.h>
#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "xinput.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "advapi32.lib")

static const double steps[7] = {1/3., .5, 2/3., 5/6., 1., 4/3., 5/3.};   /* game pixels per mouse count */
static int level = 3;
static wchar_t ini[MAX_PATH];
static volatile LONG stick = 127 | (127 << 8);          /* x | y << 8, 0..255, 127 = centre */

static void save(void) {
    wchar_t t[8];
    swprintf(t, 8, L"%d", level + 1); WritePrivateProfileStringW(L"mouse", L"speed", t, ini);
    WritePrivateProfileStringW(L"mouse", L"acceleration", mc_accel ? L"1" : L"0", ini);
}
static DWORD WINAPI beep(void *p) { DWORD v = (DWORD)(ULONG_PTR)p; Beep(v, 90); return 0; }
static void beep_async(DWORD hz) { HANDLE h = CreateThread(NULL, 0, beep, (void *)(ULONG_PTR)hz, 0, NULL); if (h) CloseHandle(h); }

/* ---- local controller (DSU protocol): only its right stick is used ---- */
static unsigned crc32(const unsigned char *d, int n) {
    unsigned c = ~0u;
    while (n--) { c ^= *d++; for (int k = 0; k < 8; k++) c = c & 1 ? c >> 1 ^ 0xEDB88320u : c >> 1; }
    return ~c;
}
static DWORD WINAPI pad_server(void *unused) {
    WSADATA w; struct sockaddr_in a = {0}, cl[4]; DWORD seen[4] = {0}, last = 0; LONG sent = -1; unsigned n = 0; BOOL off = FALSE; DWORD br;
    (void)unused;
    WSAStartup(MAKEWORD(2, 2), &w);
    SOCKET s = socket(AF_INET, SOCK_DGRAM, 0);
    a.sin_family = AF_INET; a.sin_port = htons(26760); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    WSAIoctl(s, 0x9800000C /* SIO_UDP_CONNRESET */, &off, sizeof off, NULL, 0, &br, NULL, NULL);
    while (bind(s, (struct sockaddr *)&a, sizeof a)) { mc_flog("aim stick: port 26760 is taken, trying again"); Sleep(5000); }
    for (;;) {
        fd_set f; struct timeval tv = {0, 0}; BOOL any = FALSE;
        for (int i = 0; i < 4; i++) any |= seen[i] && GetTickCount() - seen[i] < 10000;
        tv.tv_usec = any && stick != (127 | 127 << 8) ? 2000 : any ? 4000 : 250000;
        FD_ZERO(&f); FD_SET(s, &f);
        DWORD now;
        if (select(0, &f, NULL, NULL, &tv) > 0) {
            unsigned char b[128]; struct sockaddr_in from; int fl = sizeof from, k = recvfrom(s, (char *)b, sizeof b, 0, (struct sockaddr *)&from, &fl);
            now = GetTickCount();
            if (k >= 20 && !memcmp(b, "DSUC", 4) && *(unsigned *)(b + 16) == 0x100002) {
                int slot = -1;
                for (int i = 0; i < 4; i++) if (seen[i] && cl[i].sin_port == from.sin_port) slot = i;
                for (int i = 0; i < 4 && slot < 0; i++) if (!seen[i] || now - seen[i] > 10000) slot = i;
                if (slot >= 0) { cl[slot] = from; seen[slot] = now ? now : 1; }
            }
        }
        now = GetTickCount(); LONG v = stick;
        if (v == sent && now - last < 100) continue;
        unsigned char m[100] = {0};
        memcpy(m, "DSUS", 4); *(unsigned short *)(m + 4) = 1001; *(unsigned short *)(m + 6) = 84; *(unsigned *)(m + 12) = 0x5A4D; *(unsigned *)(m + 16) = 0x100002;
        m[21] = 2; m[22] = 2; m[23] = 1; m[30] = 5; m[31] = 1; *(unsigned *)(m + 32) = ++n;
        m[40] = m[41] = 127; m[42] = (unsigned char)v; m[43] = (unsigned char)(v >> 8); ((float *)(m + 76))[1] = -1.0f;
        *(unsigned *)(m + 8) = crc32(m, 100);
        for (int i = 0; i < 4; i++) if (seen[i] && now - seen[i] < 10000) sendto(s, (char *)m, 100, 0, (struct sockaddr *)&cl[i], sizeof cl[i]);
        sent = v; last = now;
    }
}

/* Mouse travel -> stick: the travel is a debt that the stick pays off, so the turn follows the distance moved,
   not the time spent moving. FULL = game pixels per second that need the whole stick. */
static double debt_x, debt_y;
static void aim(double dx, double dy, double dt) {
    const double FULL = 900, TAU = 0.030, DEAD = 0.12, MAX = FULL * 0.12;
    debt_x += dx; debt_y += dy;
    double d = sqrt(debt_x * debt_x + debt_y * debt_y), sx = 0, sy = 0;
    if (d > MAX) { debt_x *= MAX / d; debt_y *= MAX / d; d = MAX; }
    if (d > 1e-6) {
        double part = d / (FULL * TAU); if (part > 1) part = 1; if (part < 0.03) part = 0.03;
        double len = DEAD + (1 - DEAD) * part, pay = part * FULL * dt; if (pay > d) pay = d;
        sx = debt_x / d * len; sy = debt_y / d * len;
        debt_x -= debt_x / d * pay; debt_y -= debt_y / d * pay;
    } else debt_x = debt_y = 0;
    InterlockedExchange(&stick, (LONG)lround(127 + 127 * sx) | (LONG)lround(127 - 127 * sy) << 8);
}

static void key(WORD vk, WORD sc, DWORD up) { INPUT i = {0}; i.type = INPUT_KEYBOARD; i.ki.wVk = vk; i.ki.wScan = sc; i.ki.dwFlags = up; SendInput(1, &i, sizeof i); Sleep(40); }
static volatile LONG hiding = 0;
static DWORD hidden_pid = 0;
static DWORD WINAPI hide_pointer(void *unused) {
    CURSORINFO ci = {sizeof ci}; (void)unused;
    mouse_event(MOUSEEVENTF_MOVE, 2, 0, 0, 0); Sleep(60); mouse_event(MOUSEEVENTF_MOVE, (DWORD)-2, 0, 0, 0); Sleep(60);
    BOOL showing = GetCursorInfo(&ci) && (ci.flags & CURSOR_SHOWING) && ci.hCursor;
    if (showing) { key(VK_CONTROL, 0x1D, 0); key(VK_F9, 0x43, 0); key(VK_F9, 0x43, KEYEVENTF_KEYUP); key(VK_CONTROL, 0x1D, KEYEVENTF_KEYUP); }
    mc_flog("first controller input: pointer %s", showing ? "hidden (Ctrl+F9 sent)" : "was already hidden");
    InterlockedExchange(&hiding, 0);
    return 0;
}
static BOOL pad_used(void) {
    XINPUT_STATE x;
    return XInputGetState(0, &x) == ERROR_SUCCESS && (x.Gamepad.wButtons || abs(x.Gamepad.sThumbLX) > 16000 || abs(x.Gamepad.sThumbLY) > 16000);
}

static void zm_tick(BOOL active, LONG dx, LONG dy, LONG width, HWND root) {
    static BOOL b5, held, aiming; static DWORD t5; static LARGE_INTEGER q0, qf; static DWORD pad_t; LARGE_INTEGER q;
    if (!qf.QuadPart) QueryPerformanceFrequency(&qf);
    QueryPerformanceCounter(&q);
    double dt = (double)(q.QuadPart - q0.QuadPart) / qf.QuadPart; q0 = q; if (dt > 0.05) dt = 0.05;
    if (!active) { aiming = FALSE; debt_x = debt_y = 0; InterlockedExchange(&stick, 127 | 127 << 8); return; }
    BOOL n5 = GetAsyncKeyState(VK_XBUTTON2) < 0;
    if (n5 && !b5) { t5 = GetTickCount(); held = FALSE; }
    if (n5 && !held && GetTickCount() - t5 > 600) { held = TRUE; mc_accel = !mc_accel; InterlockedExchange(&mc_reapply, 1); beep_async(mc_accel ? 1600 : 250); save(); }
    if (!n5 && b5 && !held) { level = (level + 1) % 7; mc_step = steps[level]; InterlockedExchange(&mc_reapply, 1); beep_async(400 + 150 * level); save(); }
    b5 = n5;
    if (GetAsyncKeyState(GetSystemMetrics(SM_SWAPBUTTON) ? VK_LBUTTON : VK_RBUTTON) < 0) { double k = 1280.0 / width; aim(aiming ? dx * k : 0, aiming ? dy * k : 0, dt); aiming = TRUE; }
    else if (aiming) { aiming = FALSE; debt_x = debt_y = 0; InterlockedExchange(&stick, 127 | 127 << 8); }
    DWORD now = GetTickCount(), pid = 0;
    if (now - pad_t > 30) {
        pad_t = now; GetWindowThreadProcessId(root, &pid);
        if (pid != hidden_pid && pad_used() && !InterlockedExchange(&hiding, 1)) { hidden_pid = pid; HANDLE h = CreateThread(NULL, 0, hide_pointer, NULL, 0, NULL); if (h) CloseHandle(h); }
    }
}

static void on_exit_restore(void) { mc_release(); }

#ifndef ZM_TEST
int WINAPI wWinMain(HINSTANCE hi, HINSTANCE hp, LPWSTR cmd, int show) {
    int argc; wchar_t **argv = CommandLineToArgvW(GetCommandLineW(), &argc); (void)hi; (void)hp; (void)cmd; (void)show;
    if (argc > 1 && argv[1][0] != L'-') {
        wchar_t dir[MAX_PATH]; McFind g = {0, NULL}; wcsncpy(dir, argv[1], MAX_PATH - 1); dir[MAX_PATH - 1] = 0;
        wchar_t *s = wcsrchr(dir, L'\\'); if (s) *s = 0;
        EnumWindows(mc_find_top, (LPARAM)&g);
        if (!g.top) ShellExecuteW(NULL, L"open", argv[1], NULL, dir, SW_SHOWNORMAL);
    }
    CreateMutexW(NULL, TRUE, L"ZeldaMouseHelper");
    if (GetLastError() == ERROR_ALREADY_EXISTS) return 0;
    GetModuleFileNameW(NULL, ini, MAX_PATH); wcscpy(wcsrchr(ini, L'\\') + 1, L"ZeldaMouse.ini");
    level = (int)GetPrivateProfileIntW(L"mouse", L"speed", 4, ini) - 1; if (level < 0 || level > 6) level = 3;
    mc_accel = GetPrivateProfileIntW(L"mouse", L"acceleration", 1, ini) != 0; mc_step = steps[level];
    mc_logfile_open(); mc_dpi_aware(); mc_pointer_recover(); atexit(on_exit_restore);
    timeBeginPeriod(1);
    CloseHandle(CreateThread(NULL, 0, pad_server, NULL, 0, NULL));
    for (;;) {
        McFind f = {0, NULL}; DWORD pid = 0;
        EnumWindows(mc_find_top, (LPARAM)&f);
        if (!f.top) { Sleep(500); continue; }
        GetWindowThreadProcessId(f.top, &pid);
        HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid); DWORD n = MAX_PATH - 8;
        if (!p || !mc_is_emulator(pid)) { if (p) CloseHandle(p); Sleep(500); continue; }
        if (QueryFullProcessImageNameW(p, 0, mc_config_dir, &n)) wcscpy(wcsrchr(mc_config_dir, L'\\') + 1, L"user");
        CloseHandle(p);
        mc_run(pid, NULL); SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_NORMAL); Sleep(500);
    }
}
#endif
