/* Read-only discovery. Never request a WorkerW, reconfigure another HWND,
   activate Explorer, read input, or reapply the system wallpaper. */
#include "host.h"

#include <dwmapi.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

static const wchar_t anchor_class[] = L"DesktopAliveLifecycleDpiAnchor";

static bool class_is(HWND hwnd, const wchar_t *name) {
    wchar_t actual[96];
    return hwnd && GetClassNameW(hwnd, actual, 96) > 0 && wcscmp(actual, name) == 0;
}

static bool owner_is(HWND hwnd, DWORD pid) {
    DWORD actual = 0;
    return hwnd && GetWindowThreadProcessId(hwnd, &actual) != 0 && actual == pid;
}

bool belongs_to_probe(HWND hwnd, const wchar_t *class_name) {
    DWORD pid = 0;
    return hwnd && GetWindowThreadProcessId(hwnd, &pid) == GetCurrentThreadId() &&
           pid == GetCurrentProcessId() && class_is(hwnd, class_name);
}

bool same_dpi_context(HWND hwnd) {
    return AreDpiAwarenessContextsEqual(GetWindowDpiAwarenessContext(hwnd),
                                        DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2) != FALSE;
}

static Box box(RECT rc) {
    const Box b = {rc.left, rc.top, rc.right, rc.bottom};
    return b;
}

static BOOL CALLBACK add_screen(HMONITOR h, HDC dc, LPRECT rect, LPARAM data) {
    (void)dc;
    (void)rect;
    Host *host = (Host *)data;
    if (host->count >= MAX_SCREENS) return FALSE;
    Screen *s = &host->screens[host->count];
    s->monitor = h;
    s->info.cbSize = sizeof s->info;
    if (!GetMonitorInfoW(h, &s->info)) return FALSE;
    ++host->count;
    return TRUE;
}

static bool print_build(void) {
    const wchar_t key[] = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion";
    wchar_t build[16] = {0};
    DWORD size = sizeof build, revision = 0;
    if (RegGetValueW(HKEY_LOCAL_MACHINE, key, L"CurrentBuildNumber", RRF_RT_REG_SZ,
                     NULL, build, &size) != ERROR_SUCCESS) return false;
    size = sizeof revision;
    if (RegGetValueW(HKEY_LOCAL_MACHINE, key, L"UBR", RRF_RT_REG_DWORD,
                     NULL, &revision, &size) != ERROR_SUCCESS) return false;
    printf("OS build=%ls.%lu pid=%lu\n", build, revision, GetCurrentProcessId());
    return true;
}

bool take_inventory(Host *host, int monitor) {
    if (!print_build()) puts("OS build=unknown");
    if (!AreDpiAwarenessContextsEqual(GetThreadDpiAwarenessContext(),
                                      DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2)) {
        puts("REFUSED per-monitor-v2-unavailable");
        return false;
    }
    if (!EnumDisplayMonitors(NULL, NULL, add_screen, (LPARAM)host) || !host->count) return false;
    WNDCLASSW wc = {0};
    wc.lpfnWndProc = DefWindowProcW;
    wc.hInstance = GetModuleHandleW(NULL);
    wc.lpszClassName = anchor_class;
    if (!RegisterClassW(&wc)) return false;
    host->selected = monitor;
    for (unsigned i = 0; i < host->count; ++i) {
        Screen *s = &host->screens[i];
        const RECT r = s->info.rcMonitor, work = s->info.rcWork;
        const bool primary = (s->info.dwFlags & MONITORINFOF_PRIMARY) != 0;
        if (monitor < 0 && primary) host->selected = (int)i;
        /* A hidden local 1px window gives GetDpiForWindow an unambiguous
           monitor. GetDpiForMonitor is unsuitable for a PMv2 thread. */
        s->anchor = CreateWindowExW(WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, anchor_class, L"",
                                     WS_POPUP | WS_DISABLED, r.left, r.top, 1, 1,
                                     NULL, NULL, wc.hInstance, NULL);
        if (!s->anchor || !same_dpi_context(s->anchor) ||
            MonitorFromWindow(s->anchor, MONITOR_DEFAULTTONULL) != s->monitor) return false;
        s->dpi = GetDpiForWindow(s->anchor);
        if (!s->dpi) return false;
        printf("MONITOR index=%u primary=%d rect=%ld,%ld,%ld,%ld work=%ld,%ld,%ld,%ld dpi=%u\n",
               i, (int)primary, r.left, r.top, r.right, r.bottom,
               work.left, work.top, work.right, work.bottom, s->dpi);
    }
    if (host->selected < 0 || (unsigned)host->selected >= host->count) return false;
    printf("TARGET monitor=%d\n", host->selected);
    return true;
}

static bool same_topology(const Host *host) {
    Host now = {0};
    if (!EnumDisplayMonitors(NULL, NULL, add_screen, (LPARAM)&now) || now.count != host->count)
        return false;
    for (unsigned i = 0; i < host->count; ++i) {
        const Screen *a = &host->screens[i], *b = &now.screens[i];
        if (a->monitor != b->monitor || a->info.dwFlags != b->info.dwFlags ||
            !EqualRect(&a->info.rcMonitor, &b->info.rcMonitor) ||
            !EqualRect(&a->info.rcWork, &b->info.rcWork) ||
            !belongs_to_probe(a->anchor, anchor_class) || !same_dpi_context(a->anchor) ||
            GetDpiForWindow(a->anchor) != a->dpi ||
            MonitorFromWindow(a->anchor, MONITOR_DEFAULTTONULL) != a->monitor) return false;
    }
    return true;
}

static bool unelevated(void) {
    HANDLE token = NULL;
    TOKEN_ELEVATION elevation;
    DWORD bytes = 0;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) return false;
    const bool ok = GetTokenInformation(token, TokenElevation, &elevation, sizeof elevation, &bytes) &&
                    bytes == sizeof elevation && !elevation.TokenIsElevated;
    CloseHandle(token);
    return ok;
}

static bool current_explorer(const Host *host) {
    return host->explorer && WaitForSingleObject(host->explorer, 0) == WAIT_TIMEOUT &&
           GetShellWindow() == host->shell && owner_is(host->shell, host->pid) &&
           class_is(host->shell, L"Progman");
}

bool acquire_explorer(Host *host) {
    DWORD own_session = 0, shell_session = 0;
    host->shell = GetShellWindow();
    if (!unelevated() || !host->shell || !GetWindowThreadProcessId(host->shell, &host->pid) ||
        !host->pid || host->pid == GetCurrentProcessId() ||
        !ProcessIdToSessionId(GetCurrentProcessId(), &own_session) || own_session == 0 ||
        !ProcessIdToSessionId(host->pid, &shell_session) || own_session != shell_session)
        return false;
    /* Hold this exact process object until teardown. A PID alone can be reused. */
    host->explorer = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, host->pid);
    if (!current_explorer(host)) return false;
    wchar_t expected[MAX_PATH], image[MAX_PATH];
    const wchar_t suffix[] = L"\\explorer.exe";
    const UINT n = GetSystemWindowsDirectoryW(expected, MAX_PATH);
    if (!n || n > MAX_PATH - sizeof suffix / sizeof suffix[0]) return false;
    memcpy(expected + n, suffix, sizeof suffix);
    DWORD count = MAX_PATH;
    if (!QueryFullProcessImageNameW(host->explorer, 0, image, &count) ||
        CompareStringOrdinal(image, -1, expected, -1, TRUE) != CSTR_EQUAL) return false;
    printf("SHELL session=%lu pid=%lu image=system-explorer\n", shell_session, host->pid);
    return true;
}

typedef struct { DWORD pid; HWND root, view; unsigned count; } IconSearch;

static BOOL CALLBACK find_icons(HWND hwnd, LPARAM data) {
    IconSearch *f = (IconSearch *)data;
    if (!owner_is(hwnd, f->pid) || !(class_is(hwnd, L"Progman") || class_is(hwnd, L"WorkerW")))
        return TRUE;
    HWND view = FindWindowExW(hwnd, NULL, L"SHELLDLL_DefView", NULL);
    if (view) {
        f->root = hwnd;
        f->view = view;
        ++f->count;
        if (FindWindowExW(hwnd, view, L"SHELLDLL_DefView", NULL)) ++f->count;
    }
    return TRUE;
}

static bool visible_root(HWND hwnd) {
    DWORD cloaked = 0;
    return IsWindowVisible(hwnd) && !IsIconic(hwnd) &&
           DwmGetWindowAttribute(hwnd, DWMWA_CLOAKED, &cloaked, sizeof cloaked) == S_OK && !cloaked;
}

static bool client_box(HWND hwnd, Box *out) {
    RECT rc;
    if (!GetClientRect(hwnd, &rc)) return false;
    POINT a = {rc.left, rc.top}, b = {rc.right, rc.bottom};
    if (!ClientToScreen(hwnd, &a) || !ClientToScreen(hwnd, &b)) return false;
    const Box result = {a.x, a.y, b.x, b.y};
    *out = result;
    return result.left < result.right && result.top < result.bottom;
}

static bool covers(HWND hwnd, Box target) {
    Box b;
    return client_box(hwnd, &b) && b.left <= target.left && b.top <= target.top &&
           b.right >= target.right && b.bottom >= target.bottom;
}

static bool supported_styles(HWND hwnd) {
    SetLastError(ERROR_SUCCESS);
    const LONG_PTR ex = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
    return (ex || !GetLastError()) && !(ex & (WS_EX_NOREDIRECTIONBITMAP | WS_EX_LAYOUTRTL));
}

Observation observe(const Host *host, HWND marker, Placement *place) {
    Observation o = {0};
    if (!current_explorer(host)) return o;
    const DWORD pid = host->pid;
    HWND taskbar = FindWindowW(L"Shell_TrayWnd", NULL);
    if (!owner_is(taskbar, pid) || GetAncestor(taskbar, GA_ROOT) != taskbar) return o;
    o.id.pid = pid;
    o.id.shell = (uintptr_t)host->shell;
    o.id.taskbar = (uintptr_t)taskbar;
    o.checks = OWNER_OK;

    /* No raised desktop or direct Progman parenting. Only the already
       existing, empty, immediately lower classic WorkerW is eligible. */
    if (!supported_styles(host->shell) ||
        FindWindowExW(host->shell, NULL, L"WorkerW", NULL)) return o;
    o.checks |= CLASSIC;
    IconSearch f = {0};
    f.pid = pid;
    if (!EnumWindows(find_icons, (LPARAM)&f) || f.count != 1 ||
        !(f.root == host->shell || class_is(f.root, L"WorkerW")) ||
        !owner_is(f.view, pid) || GetAncestor(f.view, GA_PARENT) != f.root) return o;
    HWND list = FindWindowExW(f.view, NULL, L"SysListView32", NULL);
    if (!owner_is(list, pid) || GetAncestor(list, GA_PARENT) != f.view ||
        FindWindowExW(f.view, list, L"SysListView32", NULL)) return o;
    o.id.icons_root = (uintptr_t)f.root;
    o.id.view = (uintptr_t)f.view;
    o.id.list = (uintptr_t)list;
    o.checks |= ICONS_OK;
    HWND worker = GetWindow(f.root, GW_HWNDNEXT);
    if (!class_is(worker, L"WorkerW") || !owner_is(worker, pid) ||
        GetAncestor(worker, GA_ROOT) != worker || GetWindow(worker, GW_OWNER) ||
        GetWindow(worker, GW_CHILD) != marker || (marker && GetWindow(marker, GW_HWNDNEXT)) ||
        !supported_styles(worker) || IsHungAppWindow(worker)) return o;
    o.id.worker = (uintptr_t)worker;
    o.checks |= LAYER_OK;
    if (!visible_root(f.root) || !visible_root(worker) || !IsWindowVisible(f.view) ||
        !IsWindowVisible(list) || !IsWindowVisible(taskbar)) return o;
    o.checks |= VISIBLE;

    const Screen *s = &host->screens[host->selected];
    if (!same_dpi_context(worker) || !same_topology(host) || !client_box(worker, &o.id.parent) ||
        !place_marker(box(s->info.rcWork), o.id.parent, s->dpi, place) ||
        !covers(f.view, place->screen) || !covers(list, place->screen)) return o;
    o.checks |= TOPOLOGY_OK;
    if (!current_explorer(host) || !owner_is(worker, pid) ||
        GetWindow(f.root, GW_HWNDNEXT) != worker) o.checks = 0;
    return o;
}

bool release_host(Host *host) {
    bool ok = true;
    for (unsigned i = 0; i < host->count; ++i) {
        const HWND anchor = host->screens[i].anchor;
        if (anchor && IsWindow(anchor) &&
            (!belongs_to_probe(anchor, anchor_class) || !DestroyWindow(anchor))) ok = false;
    }
    if (host->explorer && !CloseHandle(host->explorer)) ok = false;
    return ok;
}
