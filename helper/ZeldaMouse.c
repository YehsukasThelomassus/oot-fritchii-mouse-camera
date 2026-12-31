/* ZeldaMouse: mouse helper for the 1:1 camera. Pointer capture comes from mouse_capture.h (exgde/oot-lichii-keyboard-mouse, MIT).
   Added here: acceleration, aiming while the right button is held (a local "network controller" right stick, only
   127.0.0.1), hiding the pointer (Ctrl+F9) at the first controller input, an on-screen message for every change, and
   live control on two keys, meant for the two DPI buttons behind the wheel (remap them in the mouse software;
   other keys: [keys] speed= and acceleration= in ZeldaMouse.ini, as decimal Windows virtual-key codes):
     F13   next camera speed (1..7, after 7 comes 1)
     F14   acceleration on / off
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
#pragma comment(lib, "gdi32.lib")

static const double steps[7] = {1/3., .5, 2/3., 5/6., 1., 4/3., 5/3.};   /* game pixels per mouse count */
static int level = 3, key_speed = VK_F13, key_accel = VK_F14;
static wchar_t ini[MAX_PATH];
static volatile LONG stick = 127 | (127 << 8);          /* x | y << 8, 0..255, 127 = centre */

static void save(void) {
    wchar_t t[8];
    swprintf(t, 8, L"%d", level + 1); WritePrivateProfileStringW(L"mouse", L"speed", t, ini);
    WritePrivateProfileStringW(L"mouse", L"acceleration", mc_accel ? L"1" : L"0", ini);
}

/* ---- on-screen message: a small dark box near the top of the picture; never takes focus or clicks ---- */
static HWND osd; static wchar_t osd_text[80]; static int osd_bars; static DWORD osd_until;   /* bars: -1 none, else 1..7 */
static RECT osd_pic; static CRITICAL_SECTION osd_cs;
#define OSD_SHOW (WM_APP + 1)
static LRESULT CALLBACK osd_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == OSD_SHOW) {
        RECT r; EnterCriticalSection(&osd_cs); r = osd_pic; LeaveCriticalSection(&osd_cs);
        int H = (r.bottom - r.top) / 14, W = H * 6; { HDC d = GetDC(h); HFONT f = CreateFontW(-H * 38 / 100, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, 0, 0, L"Segoe UI"), of = SelectObject(d, f); SIZE z; GetTextExtentPoint32W(d, osd_text, (int)wcslen(osd_text), &z); SelectObject(d, of); DeleteObject(f); ReleaseDC(h, d); if (z.cx + H > W) W = z.cx + H; }
        SetWindowPos(h, HWND_TOPMOST, (r.left + r.right - W) / 2, r.top + (r.bottom - r.top) / 12, W, H, SWP_NOACTIVATE | SWP_SHOWWINDOW);
        SetWindowRgn(h, CreateRoundRectRgn(0, 0, W + 1, H + 1, H / 3, H / 3), FALSE);
        SetLayeredWindowAttributes(h, 0, 225, LWA_ALPHA); InvalidateRect(h, NULL, FALSE); UpdateWindow(h);
        osd_until = GetTickCount() + (DWORD)w; SetTimer(h, 1, 30, NULL);
        return 0;
    }
    if (m == WM_TIMER) {
        int left = (int)(osd_until - GetTickCount());
        if (left <= -250) { KillTimer(h, 1); ShowWindow(h, SW_HIDE); }
        else if (left < 0) SetLayeredWindowAttributes(h, 0, (BYTE)(225 * (250 + left) / 250), LWA_ALPHA);
        return 0;
    }
    if (m == WM_PAINT) {
        PAINTSTRUCT p; RECT c; wchar_t t[80]; int bars; HDC d = BeginPaint(h, &p); GetClientRect(h, &c);
        EnterCriticalSection(&osd_cs); wcscpy(t, osd_text); bars = osd_bars; LeaveCriticalSection(&osd_cs);
        HBRUSH bg = CreateSolidBrush(RGB(22, 24, 28)), on = CreateSolidBrush(RGB(120, 220, 150)), off = CreateSolidBrush(RGB(70, 74, 82));
        FillRect(d, &c, bg);
        HFONT f = CreateFontW(-c.bottom * (bars > 0 ? 36 : 38) / 100, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI"), of = SelectObject(d, f);
        SetBkMode(d, TRANSPARENT); SetTextColor(d, RGB(245, 245, 240));
        RECT tr = c; if (bars > 0) tr.bottom = c.bottom * 66 / 100;
        DrawTextW(d, t, -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        if (bars > 0) for (int i = 0, bw = c.right / 11; i < 7; i++) { RECT b = {bw * 2 + i * bw + 2, c.bottom * 72 / 100, bw * 3 + i * bw - 2, c.bottom * 84 / 100}; FillRect(d, &b, i < bars ? on : off); }
        SelectObject(d, of); DeleteObject(f); DeleteObject(bg); DeleteObject(on); DeleteObject(off); EndPaint(h, &p);
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
static DWORD WINAPI osd_thread(void *unused) {
    WNDCLASSW c = {0}; MSG m; (void)unused;
    c.lpfnWndProc = osd_proc; c.lpszClassName = L"ZeldaMouseMessage"; RegisterClassW(&c);
    osd = CreateWindowExW(WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, c.lpszClassName, L"", WS_POPUP, 0, 0, 10, 10, NULL, NULL, NULL, NULL);
    while (GetMessageW(&m, NULL, 0, 0) > 0) DispatchMessageW(&m);
    return 0;
}
static void message(HWND root, const wchar_t *t, int bars, DWORD ms) {
    RECT r; if (!osd || !mc_picture_rect(root, &r)) return;
    EnterCriticalSection(&osd_cs); wcsncpy(osd_text, t, 79); osd_bars = bars; osd_pic = r; LeaveCriticalSection(&osd_cs);
    PostMessageW(osd, OSD_SHOW, ms, 0);
}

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
    static BOOL b4, b5, aiming; static DWORD typing, told; static LARGE_INTEGER q0, qf; static DWORD pad_t; LARGE_INTEGER q;
    if (!qf.QuadPart) QueryPerformanceFrequency(&qf);
    QueryPerformanceCounter(&q);
    double dt = (double)(q.QuadPart - q0.QuadPart) / qf.QuadPart; q0 = q; if (dt > 0.05) dt = 0.05;
    if (!active) { aiming = FALSE; debt_x = debt_y = 0; InterlockedExchange(&stick, 127 | 127 << 8); return; }
    BOOL n4 = GetAsyncKeyState(key_accel) < 0, n5 = GetAsyncKeyState(key_speed) < 0; wchar_t t[80];
    if (n5 && !b5) { level = (level + 1) % 7; mc_step = steps[level]; InterlockedExchange(&mc_reapply, 1); save(); swprintf(t, 80, L"Camera speed %d of 7", level + 1); message(root, t, level + 1, 1300); }
    if (n4 && !b4) { mc_accel = !mc_accel; InterlockedExchange(&mc_reapply, 1); save(); message(root, mc_accel ? L"Mouse acceleration ON" : L"Mouse acceleration OFF (1:1)", -1, 1300); }
    b4 = n4; b5 = n5;
    if (GetAsyncKeyState(GetSystemMetrics(SM_SWAPBUTTON) ? VK_LBUTTON : VK_RBUTTON) < 0) { double k = 1280.0 / width; aim(aiming ? dx * k : 0, aiming ? dy * k : 0, dt); aiming = TRUE; }
    else if (aiming) { aiming = FALSE; debt_x = debt_y = 0; InterlockedExchange(&stick, 127 | 127 << 8); }
    DWORD now = GetTickCount(), pid = 0;
    if (now - pad_t > 30) {
        pad_t = now; GetWindowThreadProcessId(root, &pid);
        /* WASD arriving as letters: the analog keyboard is still in its typing profile */
        BOOL letters = GetAsyncKeyState('W') < 0 || GetAsyncKeyState('A') < 0 || GetAsyncKeyState('S') < 0 || GetAsyncKeyState('D') < 0, pad = pad_used();
        if (!letters || pad) typing = 0; else if (!typing) typing = now;
        if (typing && now - typing > 400 && (!told || now - told > 8000)) { told = now; message(root, L"Keyboard is in typing mode: switch to the game profile", -1, 3000); }
        if (pid != hidden_pid && pad && !InterlockedExchange(&hiding, 1)) { hidden_pid = pid; swprintf(t, 80, L"Mouse camera ready  -  speed %d, acceleration %ls", level + 1, mc_accel ? L"on" : L"off"); message(root, t, -1, 2500); HANDLE h = CreateThread(NULL, 0, hide_pointer, NULL, 0, NULL); if (h) CloseHandle(h); }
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
    key_speed = (int)GetPrivateProfileIntW(L"keys", L"speed", VK_F13, ini); key_accel = (int)GetPrivateProfileIntW(L"keys", L"acceleration", VK_F14, ini);
    mc_accel = GetPrivateProfileIntW(L"mouse", L"acceleration", 1, ini) != 0; mc_step = steps[level];
    mc_logfile_open(); mc_dpi_aware(); mc_pointer_recover(); atexit(on_exit_restore);
    timeBeginPeriod(1);
    InitializeCriticalSection(&osd_cs); CloseHandle(CreateThread(NULL, 0, osd_thread, NULL, 0, NULL));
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
