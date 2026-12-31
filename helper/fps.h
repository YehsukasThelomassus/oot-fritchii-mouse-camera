/* Frames per second of one process, counted from Windows' own graphics events (DxgKrnl Present), the source PresentMon uses.
   Counts what the program really presents, frames made by its own frame generation included. Frames that the graphics
   driver adds afterwards (AMD Fluid Motion Frames) are not visible to Windows and are not counted.
   Needs an administrator or a member of "Performance Log Users". */
#include <evntrace.h>
#include <evntcons.h>
#pragma comment(lib, "advapi32.lib")
static const GUID fps_provider = {0x802ec45a, 0x1e99, 0x4b83, {0x99, 0x20, 0x87, 0xc9, 0x82, 0x77, 0xba, 0x9d}};
static volatile LONG fps_pid; static volatile LONG64 fps_ring[1024]; static volatile LONG fps_n; static volatile LONG fps_error = -1;   /* 0 = running */
static TRACEHANDLE fps_session; static const wchar_t fps_name[] = L"ZeldaMouseFps";
static void WINAPI fps_event(EVENT_RECORD *e) {
    if (e->EventHeader.EventDescriptor.Id != 184 || (LONG)e->EventHeader.ProcessId != fps_pid) return;
    fps_ring[fps_n & 1023] = e->EventHeader.TimeStamp.QuadPart; InterlockedIncrement(&fps_n);
}
typedef struct { EVENT_TRACE_PROPERTIES p; wchar_t name[32]; } FpsProps; static FpsProps fps_props;
static void fps_prepare(void) { ZeroMemory(&fps_props, sizeof fps_props); fps_props.p.Wnode.BufferSize = sizeof fps_props; fps_props.p.Wnode.Flags = WNODE_FLAG_TRACED_GUID; fps_props.p.Wnode.ClientContext = 1; fps_props.p.LogFileMode = EVENT_TRACE_REAL_TIME_MODE; fps_props.p.BufferSize = 16; fps_props.p.FlushTimer = 1; fps_props.p.LoggerNameOffset = offsetof(FpsProps, name); }
static void fps_stop(void) { fps_prepare(); ControlTraceW(0, fps_name, &fps_props.p, EVENT_TRACE_CONTROL_STOP); }
static DWORD WINAPI fps_thread(void *unused) {
    ULONG r; (void)unused; fps_stop(); fps_prepare();
    if ((r = StartTraceW(&fps_session, fps_name, &fps_props.p)) == 0) {
        struct { EVENT_FILTER_EVENT_ID f; } id; ZeroMemory(&id, sizeof id); id.f.FilterIn = TRUE; id.f.Count = 1; id.f.Events[0] = 184;
        EVENT_FILTER_DESCRIPTOR d = {(ULONGLONG)(ULONG_PTR)&id, sizeof id, EVENT_FILTER_TYPE_EVENT_ID}; ENABLE_TRACE_PARAMETERS q = {ENABLE_TRACE_PARAMETERS_VERSION_2}; q.EnableFilterDesc = &d; q.FilterDescCount = 1;
        r = EnableTraceEx2(fps_session, &fps_provider, EVENT_CONTROL_CODE_ENABLE_PROVIDER, TRACE_LEVEL_INFORMATION, 0x8000001, 0, 0, &q);
    }
    if (r) { InterlockedExchange(&fps_error, r); return 0; }
    EVENT_TRACE_LOGFILEW l = {0}; l.LoggerName = (wchar_t *)fps_name; l.ProcessTraceMode = PROCESS_TRACE_MODE_REAL_TIME | PROCESS_TRACE_MODE_EVENT_RECORD | PROCESS_TRACE_MODE_RAW_TIMESTAMP; l.EventRecordCallback = fps_event;
    TRACEHANDLE h = OpenTraceW(&l); if (h == INVALID_PROCESSTRACE_HANDLE) { InterlockedExchange(&fps_error, GetLastError()); fps_stop(); return 0; }
    InterlockedExchange(&fps_error, 0); ProcessTrace(&h, 1, NULL, NULL); CloseTrace(h); InterlockedExchange(&fps_error, -1);
    return 0;
}
/* average over the last second of frames that have arrived, from their own time stamps; -1 = none lately */
static double fps_now(void) {
    LARGE_INTEGER f, now; LONG n = fps_n; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&now);
    if (n < 3) return -1;
    LONG64 last = fps_ring[(n - 1) & 1023], first = last; int k = 0;
    if (now.QuadPart - last > f.QuadPart * 5 / 2) return -1;
    for (int i = 2; i <= n && i < 1000; i++) { LONG64 t = fps_ring[(n - i) & 1023]; if (last - t > f.QuadPart) break; first = t; k++; }
    return k && last > first ? k * (double)f.QuadPart / (last - first) : -1;
}
