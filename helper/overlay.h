/* Small click-through windows over the picture: frames per second (top right), a key strip until the first time you
   control Link (title and file screens), and a panel with every key. All of them only while the game is in front. */
#include "fps.h"
static volatile LONG ui_active, ui_fps = 1, ui_help, ui_played, ui_input;   /* ui_input: tick of the last key, button or stick */
static volatile LONG real_fps10 = -1;           /* the game's own frames per second x 10, from the camera patch; -1 unknown */
static RECT ui_pic; static HWND ui_win[3]; static HANDLE fps_run;
static wchar_t ui_fps_text[64] = L"-- FPS";
static const wchar_t *strip_text = L"[W][A][S][D] choose   [F] or [Space] confirm   [Esc] back   [Tab] menu   [K] all keys";
static const wchar_t *panel_rows[][2] = {
    {L"[W][A][S][D]", L"Move"},                       {L"[Mouse]", L"Camera"},
    {L"[F]", L"Talk, confirm"},                       {L"[Left click]", L"Attack, continue talk"},
    {L"[Shift]", L"Dash, roll"},                      {L"[Right click]", L"Use item, hold to aim"},
    {L"[Space]", L"Jump, continue talk"},                            {L"[Side rear]", L"Target, shield (hold)"},
    {L"[Q][E]", L"Quick select"},                     {L"[Side front]", L"Back, put away"},
    {L"[1]", L"Accessory"},                           {L"[Wheel click]", L"Reset camera"},
    {L"[2]", L"Ocarina, song keys"},                             {L"[Upper small]", L"Camera faster (hold)"},
    {L"[3]", L"Navi"},                                {L"[Lower small]", L"Slower (hold), tap: acceleration"},
    {L"[4]", L"Boots"},                               {L"[Esc]", L"Menu, or back in menus"},
    {L"[C]", L"Map"},                                 {L"[Tab]", L"Menu"},
    {L"[H]", L"Hide"},                                {L"[P]", L"FPS on or off"},
};
#define ROWS ((int)(sizeof panel_rows / sizeof panel_rows[0]) / 2)

/* one line; [text] is drawn as a key. Returns the width; d stays untouched when draw is 0. */
static int ui_line(HDC d, const wchar_t *t, int x, int y, int h, BOOL draw) {
    int x0 = x; SIZE z;
    while (*t) {
        BOOL cap = *t == L'['; const wchar_t *e = cap ? wcschr(++t, L']') : wcschr(t, L'['); int n = e ? (int)(e - t) : (int)wcslen(t);
        GetTextExtentPoint32W(d, t, n, &z);
        if (cap) {
            int w = z.cx + h * 5 / 10; if (w < h) w = h;
            if (draw) {
                HBRUSH b = CreateSolidBrush(RGB(240, 238, 228)); HPEN p = CreatePen(PS_SOLID, 1, RGB(150, 146, 132)); HGDIOBJ ob = SelectObject(d, b), op = SelectObject(d, p);
                RoundRect(d, x, y, x + w, y + h, h / 3, h / 3); SelectObject(d, ob); SelectObject(d, op); DeleteObject(b); DeleteObject(p);
                SetTextColor(d, RGB(24, 24, 28)); TextOutW(d, x + (w - z.cx) / 2, y + (h - z.cy) / 2, t, n);
            }
            x += w + h / 6; t += n + (e != NULL);
        } else { if (draw) { SetTextColor(d, RGB(245, 245, 240)); TextOutW(d, x + h / 8, y + (h - z.cy) / 2, t, n); } x += z.cx + h / 8; t += n; }
    }
    return x - x0;
}
static HFONT ui_font(int px) { return CreateFontW(-px, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, L"Segoe UI"); }
static void ui_draw(HWND h, int kind) {
    PAINTSTRUCT p; RECT c; HDC s = BeginPaint(h, &p); GetClientRect(h, &c);
    HDC d = CreateCompatibleDC(s); HBITMAP bm = CreateCompatibleBitmap(s, c.right, c.bottom); HGDIOBJ obm = SelectObject(d, bm);
    HBRUSH bg = CreateSolidBrush(RGB(20, 22, 26)); FillRect(d, &c, bg); DeleteObject(bg); SetBkMode(d, TRANSPARENT);
    if (kind == 0) { HFONT f = ui_font(c.bottom * 66 / 100); HGDIOBJ o = SelectObject(d, f); SetTextColor(d, RGB(150, 235, 170)); DrawTextW(d, ui_fps_text, -1, &c, DT_CENTER | DT_VCENTER | DT_SINGLELINE); SelectObject(d, o); DeleteObject(f); }
    if (kind == 1) { int k = c.bottom * 64 / 100; HFONT f = ui_font(k * 62 / 100); HGDIOBJ o = SelectObject(d, f); ui_line(d, strip_text, c.bottom / 2, (c.bottom - k) / 2, k, TRUE); SelectObject(d, o); DeleteObject(f); }
    if (kind == 2) {
        int row = c.bottom / (ROWS + 2), k = row * 68 / 100; HFONT f = ui_font(k * 62 / 100); HGDIOBJ o = SelectObject(d, f);
        RECT t = {0, 0, c.right, row * 3 / 2}; SetTextColor(d, RGB(150, 235, 170)); DrawTextW(d, L"All keys  -  K closes this", -1, &t, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        for (int i = 0; i < ROWS * 2; i++) { int left = i % 2 ? c.right * 44 / 100 : c.right * 3 / 100, tx = i % 2 ? c.right * 64 / 100 : c.right * 22 / 100, y = row * 3 / 2 + i / 2 * row; ui_line(d, panel_rows[i][0], left, y, k, TRUE); ui_line(d, panel_rows[i][1], tx, y, k, TRUE); }
        SelectObject(d, o); DeleteObject(f);
    }
    BitBlt(s, 0, 0, c.right, c.bottom, d, 0, 0, SRCCOPY); SelectObject(d, obm); DeleteObject(bm); DeleteDC(d); EndPaint(h, &p);
}
static LRESULT CALLBACK ui_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_PAINT) { ui_draw(h, (int)GetWindowLongPtrW(h, GWLP_USERDATA)); return 0; }
    if (m == WM_ERASEBKGND) return 1;
    return DefWindowProcW(h, m, w, l);
}
static void ui_place(int kind, BOOL show, BYTE alpha) {
    HWND h = ui_win[kind]; static RECT was[3]; RECT r = ui_pic, q;
    if (!show) { if (IsWindowVisible(h)) ShowWindow(h, SW_HIDE); return; }
    int P = r.bottom - r.top, PW = r.right - r.left, H, W, x, y;
    if (kind == 2) { H = P * 62 / 100; W = PW * 66 / 100; x = r.left + (PW - W) / 2; y = r.top + (P - H) / 2; }
    else {
        H = kind ? P / 22 : P / 34; if (H < 20) H = 20;
        int k = kind ? H * 64 / 100 : H; HDC d = GetDC(h); HFONT f = ui_font(kind ? k * 62 / 100 : H * 66 / 100); HGDIOBJ o = SelectObject(d, f); SIZE z;
        if (kind) W = ui_line(d, strip_text, 0, 0, k, FALSE) + H; else { GetTextExtentPoint32W(d, ui_fps_text, (int)wcslen(ui_fps_text), &z); W = (z.cx / 12 + 1) * 12 + H * 2 / 3; }
        SelectObject(d, o); DeleteObject(f); ReleaseDC(h, d);
        x = kind ? r.left + (PW - W) / 2 : r.right - W - PW / 120; y = r.top + P / 90;
    }
    SetRect(&q, x, y, x + W, y + H);
    if (!EqualRect(&q, &was[kind])) { was[kind] = q; SetWindowPos(h, HWND_TOPMOST, x, y, W, H, SWP_NOACTIVATE); SetWindowRgn(h, CreateRoundRectRgn(0, 0, W + 1, H + 1, H < 200 ? H / 3 : 24, H < 200 ? H / 3 : 24), TRUE); }
    if (!IsWindowVisible(h)) { SetLayeredWindowAttributes(h, 0, alpha, LWA_ALPHA); SetWindowPos(h, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW); InvalidateRect(h, NULL, FALSE); }
}
static void ui_fps_tick(BOOL want) {        /* the counting runs only while the number is on the screen */
    static DWORD idle;
    if (fps_run && WaitForSingleObject(fps_run, 0) == WAIT_OBJECT_0) { CloseHandle(fps_run); fps_run = NULL; if (fps_error > 0) { mc_flog("fps: Windows refused the counter, error %ld", fps_error); InterlockedExchange(&ui_fps, 0); } }
    if (want) { idle = 0; InterlockedExchange(&fps_pid, game_pid); if (!fps_run && ui_fps) { InterlockedExchange(&fps_error, -1); fps_run = CreateThread(NULL, 0, fps_thread, NULL, 0, NULL); } }
    else if (fps_run && ++idle == 20) fps_stop();       /* off, or the game not in front, for 5 seconds */
}
static void ui_tick(void) {
    static int n; wchar_t t[64]; BOOL on = ui_active;
    ui_fps_tick(on && ui_fps);
    if (on && ui_fps && n++ % 2 == 0) {
        double f = fps_run && fps_error == 0 ? fps_now() : -1, real = real_fps10 / 10.0;
        if (f < 0) wcscpy(t, L"-- FPS");
        else if (real > 5 && f > real * 1.4) swprintf(t, 64, L"%.0f FPS  (%.0f real)", f, real);     /* frame generation is adding frames */
        else swprintf(t, 64, L"%.0f FPS", f);
        { static DWORD told; if (f > 0 && GetTickCount() - told > 10000) { told = GetTickCount(); mc_flog("fps: presented %.1f, the game itself %.1f", f, real); } }
        if (wcscmp(t, ui_fps_text)) { wcscpy(ui_fps_text, t); InvalidateRect(ui_win[0], NULL, FALSE); }
    }
    ui_place(0, on && ui_fps, 200);
    ui_place(1, on && !ui_played && !ui_help && GetTickCount() - (DWORD)ui_input < 8000, 225);
    ui_place(2, on && ui_help, 238);
}
static void ui_create(void) {
    WNDCLASSW c = {0}; static const wchar_t *names[3] = {L"fps", L"strip", L"panel"};
    c.lpfnWndProc = ui_proc; c.lpszClassName = L"ZeldaMouseOverlay"; RegisterClassW(&c);
    for (int i = 0; i < 3; i++) { ui_win[i] = CreateWindowExW(WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, c.lpszClassName, names[i], WS_POPUP, 0, 0, 10, 10, NULL, NULL, NULL, NULL); SetWindowLongPtrW(ui_win[i], GWLP_USERDATA, i); }
}
