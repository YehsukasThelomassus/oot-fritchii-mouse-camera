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
static HWND w; static RECT r; static volatile double tx, ty; static volatile int escapes, sx = 127, sy = 127, maxs, packets; static int bad;
static int un(int d, int p) { while (d > p / 2) d -= p; while (d < -p / 2) d += p; return d; }
static DWORD WINAPI sampler(void *u) { int lx = -1, ly = 0; (void)u; for (;;) { POINT p; GetCursorPos(&p); int x = p.x - r.left, y = p.y - r.top; if (x < 0 || y < 0 || x >= 1280 || y >= 720) { escapes++; x = max(0, min(1279, x)); y = max(0, min(719, y)); }
    if (lx >= 0) { tx += un(x - lx, 1024); ty += un(y - ly, 576); } lx = x; ly = y; Sleep(8); } }
static DWORD WINAPI pad(void *u) { SOCKET s = socket(AF_INET, SOCK_DGRAM, 0); struct sockaddr_in a = {0}; DWORD to = 500, t = 0; unsigned char q[28] = "DSUC", b[200]; (void)u;
    a.sin_family = AF_INET; a.sin_port = htons(26760); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK); *(unsigned *)(q + 16) = 0x100002; setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (char *)&to, 4);
    for (;;) { if (!t || GetTickCount() - t > 1000) { sendto(s, (char *)q, 28, 0, (void *)&a, sizeof a); t = GetTickCount(); } if (recv(s, (char *)b, 200, 0) == 100) { packets++; sx = b[42]; sy = b[43]; if (abs(sx - 127) > maxs) maxs = abs(sx - 127); } } }
static LRESULT CALLBACK wp(HWND h, UINT m, WPARAM a, LPARAM l) { return m == WM_CLOSE ? 0 : DefWindowProcW(h, m, a, l); }
static void pump(DWORD ms) { MSG m; DWORD t = GetTickCount(); do { while (PeekMessageW(&m, 0, 0, 0, 1)) DispatchMessageW(&m); Sleep(1); } while (GetTickCount() - t < ms); }
static double go(int n, int step, int back) { double a = tx; for (int i = 0; i < n; i++) { mouse_event(1, back ? -step : step, 0, 0, 0); pump(1); } pump(80); return fabs(tx - a) / (n * (double)step); }
static void ck(int ok, const char *t) { printf("%s %s\n", ok ? "PASS" : "FAIL", t); bad += !ok; }
static void k(int vk) { keybd_event((BYTE)vk, 0, 0, 0); pump(60); keybd_event((BYTE)vk, 0, 2, 0); pump(80); }
static int seen(void) { HWND h = FindWindowW(L"ZeldaMouseMessage", 0); RECT q; return h && IsWindowVisible(h) && GetWindowRect(h, &q) && q.left > r.left && q.right < r.right && q.top > r.top && q.bottom < r.top + 200 && GetForegroundWindow() == w; }
static void shot(const char *f) { HWND h = FindWindowW(L"ZeldaMouseMessage", 0); RECT q; pump(120); GetWindowRect(h, &q); int W = q.right - q.left, H = q.bottom - q.top; HDC s = GetDC(0), m = CreateCompatibleDC(s); BITMAPINFO b = {{sizeof(BITMAPINFOHEADER), W, H, 1, 32}}; void *p; HBITMAP d = CreateDIBSection(s, &b, 0, &p, 0, 0); SelectObject(m, d); BitBlt(m, 0, 0, W, H, s, q.left, q.top, SRCCOPY); GdiFlush();
    BITMAPFILEHEADER h2 = {0x4D42, 54 + W * H * 4, 0, 0, 54}; FILE *o = fopen(f, "wb"); fwrite(&h2, 1, 14, o); fwrite(&b.bmiHeader, 1, 40, o); fwrite(p, 4, W * H, o); fclose(o); }
int main(void) {
    WSADATA d; WNDCLASSW c = {0}; int sp0, sp, m[3]; POINT p; char t[160]; WSAStartup(0x202, &d); SetProcessDPIAware(); timeBeginPeriod(1);
    c.lpfnWndProc = wp; c.lpszClassName = L"QtFake"; c.hbrBackground = GetStockObject(GRAY_BRUSH); RegisterClassW(&c); SystemParametersInfoW(SPI_GETMOUSESPEED, 0, &sp0, 0);
    int X = (GetSystemMetrics(0) - 1280) / 2, Y = (GetSystemMetrics(1) - 720) / 2; SetRect(&r, X, Y, X + 1280, Y + 720);
    w = CreateWindowExW(WS_EX_TOPMOST, L"QtFake", L"helper test - Ocarina of Time", WS_POPUP | WS_VISIBLE, X, Y, 1280, 720, 0, 0, 0, 0);
    SetCursorPos(X + 640, Y + 360); mouse_event(2, 0, 0, 0, 0); mouse_event(4, 0, 0, 0, 0); SetForegroundWindow(w); CreateThread(0, 0, pad, 0, 0, 0); pump(1500);
    if (GetForegroundWindow() != w) { puts("window not in front, test void"); return 9; }
    CreateThread(0, 0, sampler, 0, 0, 0); pump(50);
    SystemParametersInfoW(SPI_GETMOUSE, 0, m, 0); SystemParametersInfoW(SPI_GETMOUSESPEED, 0, &sp, 0); printf("in game: speed %d, acceleration %d\n", sp, m[2]); ck(m[2] == 1, "acceleration on in the game");
    double slow = go(300, 1, 0), mid = go(200, 8, 0), fast = go(150, 40, 0), back = go(150, 40, 1);
    sprintf(t, "faster hand turns further: %.2f / %.2f / %.2f game px per count", slow, mid, fast); ck(slow < mid && mid < fast && slow > 0, t);
    sprintf(t, "left equals right: %.2f / %.2f", fast, back); ck(fabs(fast - back) < .05 * fast, t);
    sprintf(t, "no invisible wall: %d samples outside the picture, %.0f px turned in total", escapes, fabs(tx)); ck(escapes <= 3, t);
    maxs = 0; go(60, 6, 0); ck(maxs == 0, "aim stick silent without right click"); mouse_event(8, 0, 0, 0, 0); pump(30); go(60, 6, 0); int a = maxs; pump(200); int rest = sx; mouse_event(16, 0, 0, 0, 0); pump(60);
    sprintf(t, "right click aims: stick peak %d of 127, rests at %d, %d packets", a, rest - 127, packets); ck(a > 30 && rest == 127 && sx == 127, t);
    k(VK_F13); SystemParametersInfoW(SPI_GETMOUSESPEED, 0, &m[0], 0); sprintf(t, "F13 raises speed: %d -> %d", sp, m[0]); ck(m[0] > sp, t); ck(seen(), "message visible inside the picture, focus stays in the game"); shot("osd1.bmp"); for (int i = 0; i < 6; i++) k(VK_F13); SystemParametersInfoW(SPI_GETMOUSESPEED, 0, &m[0], 0); ck(m[0] == sp, "seven presses come back to the start");
    k(VK_F14); SystemParametersInfoW(SPI_GETMOUSE, 0, m, 0); ck(m[2] == 0 && seen(), "F14 turns acceleration off, with a message"); shot("osd2.bmp"); double l1 = go(200, 2, 0), l2 = go(100, 30, 0); sprintf(t, "then exactly 1:1: %.3f / %.3f", l1, l2); ck(fabs(l1 - l2) < .03 * l1, t); k(VK_F14); SystemParametersInfoW(SPI_GETMOUSE, 0, m, 0); ck(m[2] == 1, "F14 turns it back on"); pump(1800); ck(!seen(), "message disappears by itself");
    keybd_event('W', 0, 0, 0); pump(650); keybd_event('W', 0, 2, 0); ck(seen(), "typing-profile warning appears"); shot("osd3.bmp");
    ShowWindow(w, SW_HIDE); DestroyWindow(w); pump(700); SystemParametersInfoW(SPI_GETMOUSE, 0, m, 0); SystemParametersInfoW(SPI_GETMOUSESPEED, 0, &sp, 0); GetCursorPos(&p); ck(m[2] == 0 && sp == sp0, "own Windows mouse settings restored");
    printf(bad ? "%d FAILED\n" : "ALL PASS\n", bad); return bad; }
