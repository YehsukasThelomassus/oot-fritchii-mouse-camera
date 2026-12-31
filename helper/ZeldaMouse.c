/* ZeldaMouse: mouse helper for the 1:1 camera. Pointer capture comes from mouse_capture.h (exgde/oot-lichii-keyboard-mouse, MIT).
   Added here: acceleration, aiming while the right button is held (a local "network controller" right stick, only
   127.0.0.1), hiding the pointer (Ctrl+F9) at the first controller input, an on-screen message for every change, and
   live control on two keys, meant for the two DPI buttons behind the wheel (remap them in the mouse software;
   other keys: [keys] speed= and acceleration= in ZeldaMouse.ini, as decimal Windows virtual-key codes):
     F13   tap: one camera speed up (1..14)      hold: runs up
     F14   tap: acceleration on / off            hold: speed runs down
   on the keyboard: P  frames per second on / off      K  shows every key      ([keys] fps= and help= in the ini)
   Space and left click also confirm (A) in conversations and on the title screen, so no finger has to rest on one key;
   while playing, in menus and for ocarina notes they stay X and Y.
   Esc: opens the menu while playing, goes back in menus and conversations, held = always the menu button (+).
   Esc twice before the first gameplay (title screen, main menu) or in the emulator's game list: closes the emulator.
   Later (title screen after playing): the third Esc without effect says how, the fourth closes, and the emulator asks first.
   ZeldaMouse.exe --resident   stays running      ZeldaMouse.exe <program>   starts that program, then the same */
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <mmsystem.h>
#include "mouse_capture.h"
#include <psapi.h>
#include <xinput.h>
#include <shellapi.h>
#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "xinput.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "gdi32.lib")

/* 14 speeds: the Windows pointer speeds 3..16 on a 1920-wide picture, in game pixels per mouse count (1/12 .. 5/3) */
#define STAGES 14
#define STEP(l) (mc_speed_mult[(l) + 3] / 1.5)
static int level = 7, key_speed = VK_F13, key_accel = VK_F14, key_fps = 'P', key_help = 'K';
static wchar_t ini[MAX_PATH];
static volatile LONG stick = 127 | (127 << 8);          /* x | y << 8, 0..255, 127 = centre */

static void save(void) {
    wchar_t t[8];
    swprintf(t, 8, L"%d", level + 1); WritePrivateProfileStringW(L"mouse", L"stage", t, ini);
    WritePrivateProfileStringW(L"mouse", L"acceleration", mc_accel ? L"1" : L"0", ini);
}

/* ---- on-screen message: a small dark box near the top of the picture; never takes focus or clicks ---- */
static HWND osd; static wchar_t osd_text[80]; static int osd_bars; static DWORD osd_until;   /* bars: -1 none, else 1..STAGES */
static RECT osd_pic; static CRITICAL_SECTION osd_cs;
#define OSD_SHOW (WM_APP + 1)
static volatile DWORD game_pid;
#include "overlay.h"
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
    if (m == WM_TIMER && w == 2) { ui_tick(); return 0; }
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
        if (bars > 0) for (int i = 0, bw = c.right / (STAGES + 4); i < STAGES; i++) { RECT b = {bw * 2 + i * bw + 2, c.bottom * 72 / 100, bw * 3 + i * bw - 2, c.bottom * 84 / 100}; FillRect(d, &b, i < bars ? on : off); }
        SelectObject(d, of); DeleteObject(f); DeleteObject(bg); DeleteObject(on); DeleteObject(off); EndPaint(h, &p);
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
static DWORD WINAPI osd_thread(void *unused) {
    WNDCLASSW c = {0}; MSG m; (void)unused;
    c.lpfnWndProc = osd_proc; c.lpszClassName = L"ZeldaMouseMessage"; RegisterClassW(&c);
    osd = CreateWindowExW(WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, c.lpszClassName, L"", WS_POPUP, 0, 0, 10, 10, NULL, NULL, NULL, NULL);
    ui_create(); SetTimer(osd, 2, 250, NULL);
    while (GetMessageW(&m, NULL, 0, 0) > 0) DispatchMessageW(&m);
    return 0;
}
static void message(HWND root, const wchar_t *t, int bars, DWORD ms) {
    RECT r; if (!osd || !mc_picture_rect(root, &r)) return;
    EnterCriticalSection(&osd_cs); wcsncpy(osd_text, t, 79); osd_bars = bars; osd_pic = r; LeaveCriticalSection(&osd_cs);
    PostMessageW(osd, OSD_SHOW, ms, 0);
}

/* ---- playing or not? The camera patch counts frames while the player camera runs. Its 24-byte block sits at a fixed
   place inside a page (0xFB0), so only that spot of each page already in memory is compared with the block's tag. ---- */
static volatile LONG ever_played;        /* played since this emulator was started: then its own question is left to the player */
static volatile LONG playing = -1;      /* 1 playing, 0 menu/conversation/cutscene, -1 unknown */
#ifndef CTX_OFF
#define CTX_OFF 0xFB0
#endif
typedef struct { long long sampling; int ready; unsigned frames; char tag[4]; unsigned zero; } Ctx;
static BOOL ctx_read(HANDLE p, char *at, Ctx *c) { SIZE_T n; return ReadProcessMemory(p, at, c, sizeof *c, &n) && n == sizeof *c && !memcmp(c->tag, "ZCX1", 4) && c->ready == 1 && c->sampling > 0 && !c->zero; }
static char *ctx_find(HANDLE p) {
    static PSAPI_WORKING_SET_EX_INFORMATION w[4096]; MEMORY_BASIC_INFORMATION m; Ctx c;
    for (char *a = NULL; VirtualQueryEx(p, a, &m, sizeof m) == sizeof m; a = (char *)m.BaseAddress + m.RegionSize) {
        if (m.State != MEM_COMMIT || m.Type == MEM_IMAGE || (m.Protect & (PAGE_GUARD | PAGE_NOACCESS)) || !(m.Protect & (PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READWRITE))) continue;
        for (char *b = m.BaseAddress, *e = b + m.RegionSize; b < e;) {
            int k = 0; for (; k < 4096 && b < e; k++, b += 4096) w[k].VirtualAddress = b;
            if (!QueryWorkingSetEx(p, w, k * sizeof w[0])) continue;       /* only pages in use: reading others would allocate them */
            for (int i = 0; i < k; i++) if (w[i].VirtualAttributes.Valid && ctx_read(p, (char *)w[i].VirtualAddress + CTX_OFF, &c)) return (char *)w[i].VirtualAddress + CTX_OFF;
        }
    }
    return NULL;
}
static DWORD WINAPI ctx_thread(void *unused) {
    (void)unused; SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    for (;; Sleep(1000)) {
        DWORD pid = game_pid, t = GetTickCount(), moved = 0; Ctx c; unsigned old = 0, f0 = 0; char *at; LARGE_INTEGER q, q0 = {0}, qf; BOOL was = FALSE; QueryPerformanceFrequency(&qf);
        HANDLE p = pid ? OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, pid) : NULL;
        if (!p) continue;
        at = ctx_find(p);
        if (at) {
            mc_flog("game state: found after %lu ms", GetTickCount() - t);
            for (ctx_read(p, at, &c), old = c.frames; game_pid == pid && ctx_read(p, at, &c); Sleep(15)) {
                if (c.frames != old) { old = c.frames; moved = GetTickCount(); }
                BOOL now = moved && GetTickCount() - moved < 200; QueryPerformanceCounter(&q);
                if (!now || !was) { f0 = c.frames; q0 = q; InterlockedExchange(&real_fps10, -1); }
                else if (q.QuadPart - q0.QuadPart >= qf.QuadPart) { InterlockedExchange(&real_fps10, (LONG)((c.frames - f0) * 10.0 * qf.QuadPart / (q.QuadPart - q0.QuadPart) + .5)); f0 = c.frames; q0 = q; }
                was = now; if (now) { InterlockedExchange(&ui_played, 1); InterlockedExchange(&ever_played, 1); }
                InterlockedExchange(&playing, now);
            }
            InterlockedExchange(&playing, -1); InterlockedExchange(&real_fps10, -1); InterlockedExchange(&ui_played, 0); mc_flog("game state: lost");
        } else Sleep(4000);
        CloseHandle(p);
    }
}

/* ---- local controller (DSU protocol): its right stick, and + (Options) ---- */
static volatile LONG pad_bits;          /* DSU buttons: 0x8 Options (+), 0x1000 Triangle (X), 0x2000 Circle (A), 0x8000 Square (Y) */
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
        tv.tv_usec = any && (stick != (127 | 127 << 8) || pad_bits) ? 1000 : any ? 2000 : 250000;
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
        now = GetTickCount(); LONG v = (LONG)((unsigned)stick | (unsigned)pad_bits << 16);
        if (v == sent && now - last < 100) continue;
        unsigned char m[100] = {0};
        memcpy(m, "DSUS", 4); *(unsigned short *)(m + 4) = 1001; *(unsigned short *)(m + 6) = 84; *(unsigned *)(m + 12) = 0x5A4D; *(unsigned *)(m + 16) = 0x100002;
        m[21] = 2; m[22] = 2; m[23] = 1; m[30] = 5; m[31] = 1; *(unsigned *)(m + 32) = ++n;
        m[36] = (unsigned char)(v >> 16); m[37] = (unsigned char)((unsigned)v >> 24); m[40] = m[41] = 127; m[42] = (unsigned char)v; m[43] = (unsigned char)(v >> 8); ((float *)(m + 76))[1] = -1.0f;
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

/* Esc. Tap: while playing + (menu), otherwise B (back; sent as the forward side button). Hold: + in any case. */
static void side(DWORD f) { INPUT i = {0}; i.type = INPUT_MOUSE; i.mi.mouseData = XBUTTON2; i.mi.dwFlags = f; SendInput(1, &i, sizeof i); }
/* What Space and left click mean is decided when they go down and kept until they are released. songs: menus, quick
   select and the ocarina were opened by their own key, there X and Y are needed (ocarina notes!). The ocarina key also
   works while somebody teaches a song. */
static BOOL as_a(int which, BOOL down, BOOL confirm) {      /* returns: this press counts as A */
    static BOOL was[2], a[2];
    if (down && !was[which]) { a[which] = confirm; if (confirm) mc_flog("%s -> confirm", which ? "left click" : "Space"); }
    was[which] = down; return down && a[which];
}
/* Esc twice where nothing can be lost: close the emulator the normal way and answer its own "are you sure" with Enter. */
#define ESC_TWICE 2500

static BOOL CALLBACK close_ask(HWND h, LPARAM lp) {
    HWND *o = (HWND *)lp; wchar_t t[32]; DWORD a, b; GetWindowThreadProcessId(h, &a); GetWindowThreadProcessId(o[0], &b);
    if (a == b && h != o[0] && IsWindowVisible(h) && mc_is_qt_window(h) && GetWindow(h, GW_OWNER) && GetWindowTextW(h, t, 32) && !wcscmp(t, L"Fritchii")) { o[1] = h; return FALSE; }
    return TRUE;
}
static DWORD WINAPI close_emulator(void *root) {
    HWND o[2] = {(HWND)root, NULL}; mc_flog("Esc twice: closing the emulator"); PostMessageW(o[0], WM_CLOSE, 0, 0);
    if (ever_played) return 0;
    for (int i = 0; i < 60 && !o[1] && IsWindow(o[0]); i++) { Sleep(50); EnumWindows(close_ask, (LPARAM)o); }
    if (o[1]) { Sleep(200); PostMessageW(o[1], WM_KEYDOWN, VK_RETURN, 0x001C0001); PostMessageW(o[1], WM_KEYUP, VK_RETURN, (LPARAM)0xC01C0001); mc_flog("close question answered"); }
    return 0;
}
static DWORD first; static HWND of;
static void esc_twice(HWND root) {
    DWORD now = GetTickCount();
    if (first && of == root && now - first < ESC_TWICE) { HANDLE h; first = 0; message(root, ever_played ? L"Fritchii asks: Enter closes it" : L"Closing Fritchii", -1, 1500); if ((h = CreateThread(NULL, 0, close_emulator, root, 0, NULL)) != NULL) CloseHandle(h); return; }
    first = now ? now : 1; of = root; message(root, L"Press Esc again to close Fritchii", -1, ESC_TWICE - 300);
}
/* the emulator's own window without a game: its title is "Fritchii | version ..." (dialogs have no "|") */
static DWORD WINAPI list_thread(void *unused) {
    BOOL was = FALSE; (void)unused;
    for (;; Sleep(20)) {
        BOOL esc = GetAsyncKeyState(VK_ESCAPE) < 0, tap = esc && !was; was = esc; if (!tap) continue;
        HWND h = GetForegroundWindow(); wchar_t t[128];
        if (h && mc_is_qt_window(h) && GetWindowTextW(h, t, 128) && !wcsncmp(t, L"Fritchii", 8) && wcschr(t, L'|') && !mc_title_is_game(h)) esc_twice(h);
    }
}
static void esc_and_plus(BOOL active, HWND root) {
    static DWORD down, plus_until, b_until, songs_t; static BOOL was, held, songs, dl, blocked = TRUE; static WORD pad; static int idle; static DWORD idle_t; DWORD now = GetTickCount(); LONG p = playing;
    if (p == 1 && idle) { idle = 0; first = 0; }           /* back in the game: Esc had an effect */
    if (b_until && (!active || (int)(now - b_until) >= 0)) { b_until = 0; side(MOUSEEVENTF_XUP); }
    BOOL click = GetAsyncKeyState(GetSystemMetrics(SM_SWAPBUTTON) ? VK_RBUTTON : VK_LBUTTON) < 0;
    if (!active) { was = held = FALSE; plus_until = 0; blocked = TRUE; as_a(0, FALSE, FALSE); as_a(1, FALSE, FALSE); InterlockedExchange(&pad_bits, 0); return; }
    if (blocked && !click) blocked = FALSE;                 /* the click that brought the game to the front is not an attack */
    { XINPUT_STATE x; BOOL on = XInputGetState(0, &x) == ERROR_SUCCESS; pad = on ? x.Gamepad.wButtons : 0;
      if (!on) {        /* a plain keyboard instead of a controller or an analog keyboard: the same keys */
          #define DOWN(k) (GetAsyncKeyState(k) < 0)
          if (DOWN('F') || DOWN(VK_SHIFT)) pad |= XINPUT_GAMEPAD_A;
          if (DOWN(VK_SPACE)) pad |= XINPUT_GAMEPAD_X;
          if (DOWN(VK_TAB)) pad |= XINPUT_GAMEPAD_START;
          if (DOWN('C')) pad |= XINPUT_GAMEPAD_B;
          if (DOWN('2')) pad |= XINPUT_GAMEPAD_DPAD_LEFT;
          if (DOWN('Q')) pad |= XINPUT_GAMEPAD_LEFT_SHOULDER;
          if (DOWN('E')) pad |= XINPUT_GAMEPAD_RIGHT_SHOULDER;
          if (DOWN(VK_MENU)) pad = 0;       /* Alt+Tab */
      } }
    BOOL esc = GetAsyncKeyState(VK_ESCAPE) < 0 && GetAsyncKeyState(VK_MENU) >= 0 && GetAsyncKeyState(VK_CONTROL) >= 0;
    if (esc && !was) {
        BOOL start = p != 1 && !ui_played; if (start) { p = 0; esc_twice(root); }       /* nothing played yet: back, and a second Esc closes */
        /* The title screen after playing looks like any menu from here. Back closes a menu, so several Esc that lead
           nowhere mean the title screen, or a conversation or cutscene: offer to close, but let the emulator ask. */
        else if (p == 0) { if (now - idle_t > 2500) idle = 0; idle_t = now; if (++idle >= 3) esc_twice(root); }
        down = now; held = p != 0; mc_flog("Esc: %s", p > 0 ? "playing -> menu" : p == 0 ? "not playing -> back" : "state unknown -> menu");
        if (p) { plus_until = now + 90; songs = TRUE; songs_t = now; } else { side(MOUSEEVENTF_XDOWN); b_until = now + 90; if (!b_until) b_until = 1; }
    }
    if (esc && !held && now - down > 500) { held = songs = TRUE; songs_t = now; plus_until = now + 90; mc_flog("Esc held -> menu button"); }
    was = esc;
    if (plus_until && (int)(now - plus_until) >= 0) plus_until = 0;
    BOOL oc = (pad & XINPUT_GAMEPAD_DPAD_LEFT) != 0;
    if (oc && !dl && p == 0 && !songs) message(root, L"Ocarina: Space and left click play notes", -1, 1800);
    dl = oc;
    if (pad & (XINPUT_GAMEPAD_START | XINPUT_GAMEPAD_B | XINPUT_GAMEPAD_DPAD_LEFT | XINPUT_GAMEPAD_LEFT_SHOULDER | XINPUT_GAMEPAD_RIGHT_SHOULDER)) { songs = TRUE; songs_t = now; }
    else if (songs && p == 1 && now - songs_t > 700) songs = FALSE;        /* back to playing */
    BOOL confirm = p == 0 && !songs, x = (pad & XINPUT_GAMEPAD_X) != 0, y = click && !blocked, xa = as_a(0, x, confirm), ya = as_a(1, y, confirm);
    InterlockedExchange(&pad_bits, ((pad & XINPUT_GAMEPAD_START) || plus_until ? 0x8 : 0) | ((pad & XINPUT_GAMEPAD_A) || xa || ya ? 0x2000 : 0) | (x && !xa ? 0x1000 : 0) | (y && !ya ? 0x8000 : 0));
}

/* Speed up key: a tap is one step, holding runs up. Acceleration key: a tap switches, holding runs down. */
static void set_level(HWND root, int to) {
    wchar_t t[80]; if (to < 0) to = 0; if (to >= STAGES) to = STAGES - 1;
    if (to != level) { level = to; mc_step = STEP(level); InterlockedExchange(&mc_reapply, 1); }
    swprintf(t, 80, L"Camera speed %d of %d", level + 1, STAGES); message(root, t, level + 1, 1300);
}
static void speed_keys(HWND root, DWORD now) {
    static BOOL up, down, ran, dirty; static DWORD t_up, t_down; const DWORD REPEAT = 110;
    BOOL u = GetAsyncKeyState(key_speed) < 0, d = GetAsyncKeyState(key_accel) < 0;
    if (u && !up) { set_level(root, level + 1); dirty = TRUE; t_up = now + 350; }
    else if (u && (int)(now - t_up) >= 0) { set_level(root, level + 1); t_up = now + REPEAT; }
    if (d && !down) { ran = FALSE; t_down = now + 350; }
    else if (d && (int)(now - t_down) >= 0) { set_level(root, level - 1); ran = dirty = TRUE; t_down = now + REPEAT; }
    if (!d && down && !ran) { mc_accel = !mc_accel; InterlockedExchange(&mc_reapply, 1); dirty = TRUE; message(root, mc_accel ? L"Mouse acceleration ON" : L"Mouse acceleration OFF (1:1)", -1, 1300); }
    up = u; down = d;
    if (dirty && !u && !d) { dirty = FALSE; save(); }
}
static void overlay_keys(HWND root, DWORD now) {
    static BOOL p0, k0; static DWORD t; LASTINPUTINFO li = {sizeof li};
    BOOL mod = GetAsyncKeyState(VK_CONTROL) < 0 || GetAsyncKeyState(VK_MENU) < 0, p = GetAsyncKeyState(key_fps) < 0 && !mod, k = GetAsyncKeyState(key_help) < 0 && !mod;
    if (p && !p0) { InterlockedExchange(&ui_fps, !ui_fps); WritePrivateProfileStringW(L"overlay", L"fps", ui_fps ? L"1" : L"0", ini); }
    if (k && !k0) InterlockedExchange(&ui_help, !ui_help);
    p0 = p; k0 = k;
    if (!ui_active || now - t > 500) { RECT r; t = now; if (mc_picture_rect(root, &r)) ui_pic = r; if (GetLastInputInfo(&li)) InterlockedExchange(&ui_input, li.dwTime); }
    InterlockedExchange(&ui_active, 1);
}

static void zm_tick(BOOL active, LONG dx, LONG dy, LONG width, HWND root) {
    static BOOL aiming; static DWORD typing, told; static LARGE_INTEGER q0, qf; static DWORD pad_t; LARGE_INTEGER q;
    if (!qf.QuadPart) QueryPerformanceFrequency(&qf);
    QueryPerformanceCounter(&q);
    double dt = (double)(q.QuadPart - q0.QuadPart) / qf.QuadPart; q0 = q; if (dt > 0.05) dt = 0.05;
    esc_and_plus(active, root);
    if (!active) { InterlockedExchange(&ui_active, 0); aiming = FALSE; debt_x = debt_y = 0; InterlockedExchange(&stick, 127 | 127 << 8); return; }
    wchar_t t[80]; speed_keys(root, GetTickCount()); overlay_keys(root, GetTickCount());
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

static void on_exit_restore(void) { mc_release(); fps_stop(); }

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
    level = (int)GetPrivateProfileIntW(L"mouse", L"stage", 0, ini) - 1;
    if (level < 0 || level >= STAGES) { static const int old[8] = {7, 3, 5, 7, 8, 9, 11, 13}; int o = (int)GetPrivateProfileIntW(L"mouse", L"speed", 0, ini); level = old[o < 0 || o > 7 ? 0 : o]; }   /* the 7 speeds of older versions */
    key_fps = (int)GetPrivateProfileIntW(L"keys", L"fps", 'P', ini); key_help = (int)GetPrivateProfileIntW(L"keys", L"help", 'K', ini);
    ui_fps = GetPrivateProfileIntW(L"overlay", L"fps", 1, ini) != 0;
    key_speed = (int)GetPrivateProfileIntW(L"keys", L"speed", VK_F13, ini); key_accel = (int)GetPrivateProfileIntW(L"keys", L"acceleration", VK_F14, ini);
    mc_accel = GetPrivateProfileIntW(L"mouse", L"acceleration", 1, ini) != 0; mc_step = STEP(level);
    mc_logfile_open(); mc_dpi_aware(); mc_pointer_recover(); atexit(on_exit_restore);
    timeBeginPeriod(1);
    InitializeCriticalSection(&osd_cs); CloseHandle(CreateThread(NULL, 0, osd_thread, NULL, 0, NULL));
    CloseHandle(CreateThread(NULL, 0, ctx_thread, NULL, 0, NULL));
    CloseHandle(CreateThread(NULL, 0, pad_server, NULL, 0, NULL));
    CloseHandle(CreateThread(NULL, 0, list_thread, NULL, 0, NULL));
    DWORD ever_pid = 0;
    for (;;) {
        McFind f = {0, NULL}; DWORD pid = 0;
        EnumWindows(mc_find_top, (LPARAM)&f);
        if (!f.top) { Sleep(500); continue; }
        GetWindowThreadProcessId(f.top, &pid);
        HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid); DWORD n = MAX_PATH - 8;
        if (!p || !mc_is_emulator(pid)) { if (p) CloseHandle(p); Sleep(500); continue; }
        if (QueryFullProcessImageNameW(p, 0, mc_config_dir, &n)) wcscpy(wcsrchr(mc_config_dir, L'\\') + 1, L"user");
        CloseHandle(p);
        game_pid = pid; ui_played = ui_help = 0; if (pid != ever_pid) { ever_pid = pid; ever_played = 0; } mc_run(pid, NULL); game_pid = 0; ui_active = 0; SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_NORMAL); Sleep(500);
    }
}
#endif
