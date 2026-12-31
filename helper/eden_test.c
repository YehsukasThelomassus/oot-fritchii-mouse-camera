/* Stands in for the emulator: a 1280x720 "Ocarina of Time" window that samples the pointer every 8 ms like Fritchii,
   undoes the clock-hand jumps like the game patch, and listens to the aim stick. */
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <windows.h>
#include <stdio.h>
#include <math.h>
#include <mmsystem.h>
#pragma comment(lib,"user32.lib")
#pragma comment(lib,"ws2_32.lib")
#pragma comment(lib,"winmm.lib")
#pragma comment(lib,"gdi32.lib")
static volatile int plus, plusn, ax, an, ynn;
static HWND w; static RECT r; static volatile double tx, ty; static volatile int escapes, sx = 127, sy = 127, maxs, packets; static int bad;
static int un(int d, int p) { while (d > p / 2) d -= p; while (d < -p / 2) d += p; return d; }
static DWORD WINAPI sampler(void *u) { int lx = -1, ly = 0; (void)u; for (;;) { POINT p; GetCursorPos(&p); int x = p.x - r.left, y = p.y - r.top; if (x < 0 || y < 0 || x >= 1280 || y >= 720) { escapes++; x = max(0, min(1279, x)); y = max(0, min(719, y)); }
    if (lx >= 0) { tx += un(x - lx, 1024); ty += un(y - ly, 576); } lx = x; ly = y; Sleep(8); } }
static DWORD WINAPI pad(void *u) { SOCKET s = socket(AF_INET, SOCK_DGRAM, 0); struct sockaddr_in a = {0}; DWORD to = 500, t = 0; unsigned char q[28] = "DSUC", b[200]; (void)u;
    a.sin_family = AF_INET; a.sin_port = htons(26760); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK); *(unsigned *)(q + 16) = 0x100002; setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (char *)&to, 4);
    for (;;) { if (!t || GetTickCount() - t > 1000) { sendto(s, (char *)q, 28, 0, (void *)&a, sizeof a); t = GetTickCount(); } if (recv(s, (char *)b, 200, 0) == 100) { packets++; if ((b[36] & 8) && !plus) plusn++; plus = b[36] & 8; { int z = b[37] & 0xB0; if ((z & 0x20) && !(ax & 0x20)) an++; if ((z & 0x80) && !(ax & 0x80)) ynn++; ax = z; } sx = b[42]; sy = b[43]; if (abs(sx - 127) > maxs) maxs = abs(sx - 127); } } }
static volatile int sideb, cam = 0;
static DWORD WINAPI camera(void *u) { char *g = VirtualAlloc(0, 8192, MEM_COMMIT, PAGE_READWRITE); (void)u; *(long long *)(g + 0xFB0) = 5; *(int *)(g + 0xFB8) = 1; memcpy(g + 0xFC0, "ZCX1", 4); for (;; Sleep(16)) if (cam) ++*(volatile unsigned *)(g + 0xFBC); }
static HWND w; static volatile int closes, enters; static HWND ask;
static LRESULT CALLBACK wp(HWND h, UINT m, WPARAM a, LPARAM l) { if (m == WM_CLOSE && h == w) { closes++; if (!ask) ask = CreateWindowExW(WS_EX_NOACTIVATE, L"QtFake", L"Fritchii", WS_POPUP | WS_VISIBLE, 0, 0, 60, 40, w, 0, 0, 0); } if (m == WM_KEYDOWN && a == VK_RETURN && h == ask) enters++; if (m == WM_XBUTTONDOWN && HIWORD(a) == XBUTTON2) sideb++; return m == WM_CLOSE ? 0 : DefWindowProcW(h, m, a, l); }
static void pump(DWORD ms) { MSG m; DWORD t = GetTickCount(); do { while (PeekMessageW(&m, 0, 0, 0, 1)) DispatchMessageW(&m); Sleep(1); } while (GetTickCount() - t < ms); }
static double go(int n, int step, int back) { double a = tx; for (int i = 0; i < n; i++) { mouse_event(1, back ? -step : step, 0, 0, 0); pump(1); } pump(80); return fabs(tx - a) / (n * (double)step); }
static void ck(int ok, const char *t) { printf("%s %s\n", ok ? "PASS" : "FAIL", t); bad += !ok; }
static void k(int vk) { keybd_event((BYTE)vk, 0, 0, 0); pump(60); keybd_event((BYTE)vk, 0, 2, 0); pump(80); }
static int seen(void) { HWND h = FindWindowW(L"ZeldaMouseMessage", 0); RECT q; return h && IsWindowVisible(h) && GetWindowRect(h, &q) && q.left > r.left && q.right < r.right && q.top > r.top && q.bottom < r.top + 200 && GetForegroundWindow() == w; }
static int ov(const wchar_t *n, RECT *q) { HWND h = FindWindowW(L"ZeldaMouseOverlay", n); return h && IsWindowVisible(h) && GetWindowRect(h, q) && q->left >= r.left && q->right <= r.right && q->top >= r.top && q->bottom <= r.bottom && GetForegroundWindow() == w; }
static int spd(void) { int v; SystemParametersInfoW(SPI_GETMOUSESPEED, 0, &v, 0); return v; }
static HWND osdw(void) { return FindWindowW(L"ZeldaMouseMessage", 0); }
static void shot2(const char *f, HWND h);
static void shot(const char *f) { shot2(f, osdw()); }
static void shot2(const char *f, HWND h) { RECT q; pump(120); GetWindowRect(h, &q); int W = q.right - q.left, H = q.bottom - q.top; HDC s = GetDC(0), m = CreateCompatibleDC(s); BITMAPINFO b = {{sizeof(BITMAPINFOHEADER), W, H, 1, 32}}; void *p; HBITMAP d = CreateDIBSection(s, &b, 0, &p, 0, 0); SelectObject(m, d); BitBlt(m, 0, 0, W, H, s, q.left, q.top, SRCCOPY); GdiFlush();
    BITMAPFILEHEADER h2 = {0x4D42, 54 + W * H * 4, 0, 0, 54}; FILE *o = fopen(f, "wb"); fwrite(&h2, 1, 14, o); fwrite(&b.bmiHeader, 1, 40, o); fwrite(p, 4, W * H, o); fclose(o); }
int main(void) {
    WSADATA d; WNDCLASSW c = {0}; int sp0, sp, m[3]; POINT p; char t[160]; WSAStartup(0x202, &d); SetProcessDPIAware(); timeBeginPeriod(1);
    c.lpfnWndProc = wp; c.lpszClassName = L"QtFake"; c.hbrBackground = GetStockObject(GRAY_BRUSH); RegisterClassW(&c); SystemParametersInfoW(SPI_GETMOUSESPEED, 0, &sp0, 0);
    int X = (GetSystemMetrics(0) - 1280) / 2, Y = (GetSystemMetrics(1) - 720) / 2; SetRect(&r, X, Y, X + 1280, Y + 720);
    w = CreateWindowExW(WS_EX_TOPMOST, L"QtFake", L"helper test - Ocarina of Time", WS_POPUP | WS_VISIBLE, X, Y, 1280, 720, 0, 0, 0, 0);
    SetCursorPos(X + 640, Y + 360); mouse_event(2, 0, 0, 0, 0); mouse_event(4, 0, 0, 0, 0); SetForegroundWindow(w); CreateThread(0, 0, pad, 0, 0, 0); CreateThread(0, 0, camera, 0, 0, 0); pump(1500);
    if (GetForegroundWindow() != w) { puts("window not in front, test void"); return 9; }
    { RECT q; k('X'); pump(500); ck(ov(L"strip", &q), "key strip on the start screen"); shot2("ov_strip.bmp", FindWindowW(L"ZeldaMouseOverlay", L"strip")); ck(ov(L"fps", &q) && q.right > r.right - 40 && q.top < r.top + 40, "FPS number top right"); shot2("ov_fps.bmp", FindWindowW(L"ZeldaMouseOverlay", L"fps"));
      sideb = plusn = 0; k(VK_ESCAPE); pump(300); ck(sideb == 1 && !plusn && !closes && seen(), "Esc on the start screen: back, and says how to close"); shot("osd_esc.bmp"); pump(3000); k(VK_ESCAPE); pump(400); ck(!closes, "two slow Esc do not close"); k(VK_ESCAPE); pump(1500); ck(closes == 1 && enters == 1, "Esc twice on the start screen: closes, question answered once");
      if (ask) DestroyWindow(ask); SetForegroundWindow(w); pump(3000);
      cam = 1; pump(6000); ck(!ov(L"strip", &q), "strip gone once Link is controlled"); k('K'); pump(400); ck(ov(L"panel", &q), "K shows all keys"); shot2("ov_panel.bmp", FindWindowW(L"ZeldaMouseOverlay", L"panel")); k('K'); pump(400); ck(!ov(L"panel", &q), "K closes them");
      k('P'); pump(400); ck(!ov(L"fps", &q), "P hides FPS"); k('P'); pump(400); ck(ov(L"fps", &q), "P shows it again"); }
    CreateThread(0, 0, sampler, 0, 0, 0); pump(50);
    SystemParametersInfoW(SPI_GETMOUSE, 0, m, 0); SystemParametersInfoW(SPI_GETMOUSESPEED, 0, &sp, 0); printf("in game: speed %d, acceleration %d\n", sp, m[2]); ck(m[2] == 1, "acceleration on in the game");
    double slow = go(300, 1, 0), mid = go(200, 8, 0), fast = go(150, 40, 0), back = go(150, 40, 1);
    sprintf(t, "faster hand turns further: %.2f / %.2f / %.2f game px per count", slow, mid, fast); ck(slow < mid && mid < fast && slow > 0, t);
    sprintf(t, "left equals right: %.2f / %.2f", fast, back); ck(fabs(fast - back) < .05 * fast, t);
    sprintf(t, "no invisible wall: %d samples outside the picture, %.0f px turned in total", escapes, fabs(tx)); ck(escapes <= 3, t);
    maxs = 0; go(60, 6, 0); ck(maxs == 0, "aim stick silent without right click"); mouse_event(8, 0, 0, 0, 0); pump(30); go(60, 6, 0); int a = maxs; pump(200); int rest = sx; mouse_event(16, 0, 0, 0, 0); pump(60);
    sprintf(t, "right click aims: stick peak %d of 127, rests at %d, %d packets", a, rest - 127, packets); ck(a > 30 && rest == 127 && sx == 127, t);
    k(VK_F13); SystemParametersInfoW(SPI_GETMOUSESPEED, 0, &m[0], 0); sprintf(t, "F13 raises speed: %d -> %d", sp, m[0]); ck(m[0] > sp, t); ck(seen(), "message visible inside the picture, focus stays in the game"); shot("osd1.bmp");
    { int start = spd(), n = 0, last = start; DWORD t0 = GetTickCount(), tt = 0; keybd_event(VK_F14, 0, 0, 0); while (GetTickCount() - t0 < 2300) { pump(5); if (spd() != last) { last = spd(); n++; tt = GetTickCount() - t0; } } keybd_event(VK_F14, 0, 2, 0); pump(120); SystemParametersInfoW(SPI_GETMOUSE, 0, m, 0);
      sprintf(t, "holding F14 runs down: %d -> %d in %d changes, %lu ms, acceleration untouched", start, spd(), n, tt); ck(spd() == 2 && n >= 6 && tt < 1700 && m[2] == 1, t);
      t0 = GetTickCount(); tt = n = 0; keybd_event(VK_F13, 0, 0, 0); while (GetTickCount() - t0 < 2600) { pump(5); if (spd() != last) { last = spd(); n++; tt = GetTickCount() - t0; } } keybd_event(VK_F13, 0, 2, 0); pump(120);
      sprintf(t, "holding F13 runs up and stops at the top: %d in %d changes, %lu ms", spd(), n, tt); ck(spd() == 13 && n >= 9 && tt < 2100, t); shot("osd1b.bmp"); for (int i = 0; i < 5; i++) k(VK_F13); ck(spd() == 13, "no jump back to slow at the end"); t0 = GetTickCount(); keybd_event(VK_F14, 0, 0, 0); while (spd() > sp && GetTickCount() - t0 < 3000) pump(2); keybd_event(VK_F14, 0, 2, 0); pump(120); }
    k(VK_F14); SystemParametersInfoW(SPI_GETMOUSE, 0, m, 0); ck(m[2] == 0 && seen(), "F14 turns acceleration off, with a message"); shot("osd2.bmp"); double l1 = go(200, 2, 0), l2 = go(100, 30, 0); sprintf(t, "then exactly 1:1: %.3f / %.3f", l1, l2); ck(fabs(l1 - l2) < .03 * l1, t); k(VK_F14); SystemParametersInfoW(SPI_GETMOUSE, 0, m, 0); ck(m[2] == 1, "F14 turns it back on"); pump(1800); ck(!seen(), "message disappears by itself");
    keybd_event('W', 0, 0, 0); pump(650); keybd_event('W', 0, 2, 0); ck(seen(), "typing-profile warning appears"); shot("osd3.bmp");
    plusn = sideb = 0; k(VK_ESCAPE); pump(150); ck(plusn == 1 && !sideb && !plus, "Esc while playing: menu button once, no back");
    cam = 0; pump(400); plusn = sideb = 0; k(VK_ESCAPE); pump(150); ck(sideb == 1 && !plusn && !(GetAsyncKeyState(VK_XBUTTON2) < 0), "Esc in menu/conversation: back once, no menu");
    plusn = sideb = 0; keybd_event(VK_ESCAPE, 0, 0, 0); pump(800); keybd_event(VK_ESCAPE, 0, 2, 0); pump(150); ck(sideb == 1 && plusn == 1 && !plus, "Esc held: menu button too, once");
    cam = 1; pump(400); plusn = sideb = 0; keybd_event(VK_ESCAPE, 0, 0, 0); pump(800); keybd_event(VK_ESCAPE, 0, 2, 0); pump(150); ck(plusn == 1 && !sideb, "Esc held while playing: menu only once");
    closes = 0; k(VK_ESCAPE); k(VK_ESCAPE); pump(400); ck(!closes, "Esc twice while playing never closes"); cam = 0; pump(400); pump(2600); k(VK_ESCAPE); k(VK_ESCAPE); pump(400); ck(!closes, "nor two in menus once played"); cam = 1; pump(400); cam = 0; pump(400); k(VK_ESCAPE); k(VK_ESCAPE); pump(300); ck(!closes, "gameplay in between starts the count again");
    pump(2700); enters = 0; ask = 0; k(VK_ESCAPE); k(VK_ESCAPE); k(VK_ESCAPE); pump(300); ck(!closes && seen(), "title screen after playing: third Esc says how to close"); shot("osd_esc2.bmp"); k(VK_ESCAPE); pump(1500); ck(closes == 1 && ask && !enters, "fourth Esc closes, the question is left to the player");
    if (ask) DestroyWindow(ask); SetForegroundWindow(w); pump(2700); cam = 1; pump(1000);
    #define CLICK(ms) (mouse_event(2, 0, 0, 0, 0), pump(ms), mouse_event(4, 0, 0, 0, 0), pump(120))
    pump(900); an = ynn = 0; CLICK(80); ck(ynn == 1 && !an && !ax, "left click while playing: attack (Y), not A");
    cam = 0; pump(400); an = ynn = 0; CLICK(80); CLICK(80); ck(an == 2 && !ynn && !ax, "left click in a conversation: continue (A), twice, no Y");
    an = ynn = 0; mouse_event(2, 0, 0, 0, 0); pump(100); cam = 1; pump(500); { int still = ax; mouse_event(4, 0, 0, 0, 0); pump(120); ck(still == 0x20 && an == 1 && !ynn && !ax, "conversation ends while held: no attack slips out"); }
    pump(300); k(VK_ESCAPE); cam = 0; pump(500); an = ynn = 0; CLICK(80); ck(ynn == 1 && !an, "left click in the menu stays Y"); cam = 1; pump(1200);
    ShowWindow(w, SW_HIDE); DestroyWindow(w); pump(700); SystemParametersInfoW(SPI_GETMOUSE, 0, m, 0); SystemParametersInfoW(SPI_GETMOUSESPEED, 0, &sp, 0); GetCursorPos(&p); ck(m[2] == 0 && sp == sp0, "own Windows mouse settings restored");
    printf(bad ? "%d FAILED\n" : "ALL PASS\n", bad); return bad; }
