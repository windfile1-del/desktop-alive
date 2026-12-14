#include "host.h"

#include <stdio.h>

static const wchar_t marker_class[] = L"DesktopAliveLifecycleMarker";
static const DWORD desktop_ex = WS_EX_LAYERED | WS_EX_TRANSPARENT |
                                WS_EX_NOACTIVATE | WS_EX_NOPARENTNOTIFY;
static const DWORD desktop_style = WS_CHILD | WS_DISABLED;

static struct {
    Lifecycle life;
    HWND marker;
    HBRUSH brush;
    bool desktop, cleaning;
    unsigned paints, inputs;
} app;
static volatile LONG interrupted;

static BOOL WINAPI on_console(DWORD event) {
    if (event != CTRL_C_EVENT && event != CTRL_BREAK_EVENT) return FALSE;
    InterlockedExchange(&interrupted, 1);
    return TRUE;
}

static bool input_message(UINT msg) {
    return (msg >= WM_MOUSEFIRST && msg <= WM_MOUSELAST) ||
           (msg >= WM_KEYFIRST && msg <= WM_KEYLAST) ||
           (msg >= WM_NCMOUSEMOVE && msg <= WM_NCXBUTTONDBLCLK) ||
           msg == WM_SETFOCUS || msg == WM_TOUCH || msg == WM_MOUSEACTIVATE ||
           msg == WM_POINTERDOWN || msg == WM_POINTERUP || msg == WM_POINTERUPDATE ||
           msg == WM_POINTERWHEEL || msg == WM_POINTERHWHEEL;
}

static LRESULT CALLBACK marker_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (app.desktop) {
        /* Defense in depth, not the basis of cross-thread click-through. */
        if (msg == WM_NCHITTEST) return HTTRANSPARENT;
        if (input_message(msg)) {
            ++app.inputs;
            stop(&app.life, INPUT_RECEIVED);
            return msg == WM_MOUSEACTIVATE ? MA_NOACTIVATE : 0;
        }
        if (msg == WM_DPICHANGED || msg == WM_DPICHANGED_BEFOREPARENT ||
            msg == WM_DPICHANGED_AFTERPARENT || msg == WM_DISPLAYCHANGE ||
            (msg == WM_POWERBROADCAST && wp == PBT_APMSUSPEND)) {
            stop(&app.life, TOPOLOGY_CHANGED);
            return 0;
        }
    } else {
        if (msg == WM_KEYDOWN && wp == VK_ESCAPE) {
            stop(&app.life, USER_CLOSE);
            return 0;
        }
        if (msg == WM_LBUTTONDOWN || msg == WM_LBUTTONDBLCLK) {
            ++app.inputs;
            printf("LOCAL_INPUT type=%s count=%u dpi=%u\n",
                   msg == WM_LBUTTONDOWN ? "down" : "double", app.inputs, GetDpiForWindow(hwnd));
        }
        if (msg == WM_DPICHANGED) printf("LOCAL_DPI dpi=%u\n", GetDpiForWindow(hwnd));
    }
    switch (msg) {
    case WM_CLOSE:
        stop(&app.life, app.desktop ? CHILD_LOST : USER_CLOSE);
        return 0;
    case WM_NCDESTROY:
        if (!app.cleaning) stop(&app.life, CHILD_LOST);
        if (hwnd == app.marker) app.marker = NULL;
        break;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);
        if (!dc) {
            stop(&app.life, RENDER_FAILED);
            return 0;
        }
        if (!IsRectEmpty(&ps.rcPaint) && app.life.stage != STOPPED) {
            if (FillRect(dc, &ps.rcPaint, app.brush)) ++app.paints;
            else stop(&app.life, RENDER_FAILED);
        }
        if (!EndPaint(hwnd, &ps)) stop(&app.life, RENDER_FAILED);
        return 0;
    }
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static Reason validate_child(const Host *host) {
    if (app.life.stage == STOPPED) return app.life.reason;
    HWND hwnd = app.marker;
    if (!belongs_to_probe(hwnd, marker_class)) return stop(&app.life, CHILD_LOST);
    Placement p;
    Observation o = observe(host, hwnd, &p);
    if (check_host(&o) == OK) {
        const DWORD style = (DWORD)GetWindowLongPtrW(hwnd, GWL_STYLE);
        const DWORD ex = (DWORD)GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
        const Screen *s = &host->screens[host->selected];
        RECT rect;
        if ((style & desktop_style) == desktop_style && !(style & WS_POPUP) &&
            (ex & desktop_ex) == desktop_ex && !(ex & WS_EX_TOPMOST) &&
            GetAncestor(hwnd, GA_PARENT) == (HWND)o.id.worker &&
            same_dpi_context(hwnd) && GetDpiForWindow(hwnd) == s->dpi &&
            MonitorFromWindow(hwnd, MONITOR_DEFAULTTONULL) == s->monitor &&
            GetWindowRect(hwnd, &rect) && rect.left == p.screen.left && rect.top == p.screen.top &&
            rect.right == p.screen.right && rect.bottom == p.screen.bottom)
            o.checks |= CHILD_OK;
        if (IsWindowVisible(hwnd)) o.checks |= SHOWN;
    }
    const Reason r = advance(&app.life, &o);
    if (r != OK) printf("RECHECK checks=0x%02x reason=%s\n", o.checks, reason_name(r));
    return r;
}

static Reason create_marker(const Host *host, const Placement *p) {
    WNDCLASSW wc = {0};
    wc.hInstance = GetModuleHandleW(NULL);
    wc.lpfnWndProc = marker_proc;
    wc.lpszClassName = marker_class;
    wc.style = CS_DBLCLKS;
    wc.hCursor = LoadCursorW(NULL, MAKEINTRESOURCEW(32512)); /* arrow */
    app.brush = CreateSolidBrush(RGB(23, 156, 179));
    if (!app.brush || !RegisterClassW(&wc)) return stop(&app.life, RENDER_FAILED);
    if (app.desktop) {
        /* There is no intermediate top-level overlay. Attach hidden, then
           revalidate ownership, class, dimensions, DPI, styles and z-order. */
        Placement fresh;
        const Observation snapshot = observe(host, NULL, &fresh);
        const Reason r = check_lease(&app.life, &snapshot);
        if (r != OK) return stop(&app.life, r);
        if (!equal_box(fresh.screen, p->screen)) return stop(&app.life, TOPOLOGY_CHANGED);
        app.marker = CreateWindowExW(desktop_ex, marker_class, L"", desktop_style,
                                     p->x, p->y, p->width, p->height, (HWND)app.life.id.worker,
                                     NULL, wc.hInstance, NULL);
        if (!belongs_to_probe(app.marker, marker_class) ||
            !SetLayeredWindowAttributes(app.marker, 0, 255, LWA_ALPHA))
            return stop(&app.life, CHILD_LOST);
        if (validate_child(host) != OK) return app.life.reason;
        if (!SetWindowPos(app.marker, NULL, 0, 0, 0, 0, SWP_NOACTIVATE | SWP_NOZORDER |
                          SWP_NOSIZE | SWP_NOMOVE | SWP_SHOWWINDOW)) return stop(&app.life, CHILD_LOST);
        if (validate_child(host) != OK) return app.life.reason;
    } else {
        app.marker = CreateWindowExW(0, marker_class, L"Desktop Alive | local input | Esc exits",
                                     WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 540, 340,
                                     NULL, NULL, wc.hInstance, NULL);
        if (!belongs_to_probe(app.marker, marker_class)) return stop(&app.life, CHILD_LOST);
        ShowWindow(app.marker, SW_SHOWNORMAL);
        if (app.life.stage == STOPPED) return app.life.reason;
        app.life.stage = ACTIVE;
    }
    /* InvalidateRect(NULL, ...) would repaint unrelated windows. Never use
       a nullable global handle directly, even on an early destruction path. */
    const HWND target = app.marker;
    if (!belongs_to_probe(target, marker_class)) return stop(&app.life, CHILD_LOST);
    if (!InvalidateRect(target, NULL, FALSE) || !UpdateWindow(target) || !app.paints)
        return stop(&app.life, RENDER_FAILED);
    return app.life.reason;
}

static void pump(const Host *host, Options opt) {
    const ULONGLONG start = GetTickCount64();
    ULONGLONG next = start;
    int last_foreground = -1;
    int last_hit = -1;
    while (app.life.stage == ACTIVE) {
        MSG msg;
        for (int i = 0; i < 64 && app.life.stage == ACTIVE && PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE); ++i) {
            if (msg.message == WM_QUIT) {
                stop(&app.life, app.desktop ? CHILD_LOST : USER_CLOSE);
                break;
            }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if (app.life.stage != ACTIVE) break;
        if (InterlockedCompareExchange(&interrupted, 0, 0)) {
            stop(&app.life, USER_CLOSE);
            break;
        }
        const ULONGLONG now = GetTickCount64();
        if (now >= next) {
            if (app.desktop && validate_child(host) != OK) break;
            if (opt.simulate_fault && now - start >= FAULT_AT_MS) {
                puts("SIMULATED renderer-failure (no external process)");
                stop(&app.life, RENDER_FAILED);
                break;
            }
            if (now - start >= TIME_LIMIT_MS) {
                stop(&app.life, EXPIRED);
                break;
            }
            if (app.desktop) {
                const HWND f = GetForegroundWindow();
                const int desktop = f == host->shell || f == (HWND)app.life.id.icons_root ||
                                    f == (HWND)app.life.id.worker;
                RECT rect;
                if (!GetWindowRect(app.marker, &rect)) {
                    stop(&app.life, CHILD_LOST);
                    break;
                }
                /* One fixed point, not the user's pointer. Disabled windows
                   can be skipped, so this is a layering hint, not click proof. */
                const POINT center = {(LONG)(((int64_t)rect.left + rect.right) / 2),
                                      (LONG)(((int64_t)rect.top + rect.bottom) / 2)};
                HWND hit = WindowFromPoint(center);
                if (hit == app.marker || f == app.marker) {
                    stop(&app.life, INPUT_RECEIVED);
                    break;
                }
                const int on_icons = hit && GetAncestor(hit, GA_ROOT) == (HWND)app.life.id.icons_root;
                if (desktop != last_foreground || on_icons != last_hit) {
                    printf("OBSERVED elapsed_ms=%llu desktop_root=%d center_on_icon_root=%d\n",
                           now - start, desktop, on_icons);
                    last_foreground = desktop;
                    last_hit = on_icons;
                }
            }
            next = now + 250;
        }
        const DWORD wait = MsgWaitForMultipleObjectsEx(app.desktop ? 1u : 0u,
            app.desktop ? &host->explorer : NULL, (DWORD)(next - now), QS_ALLINPUT, MWMO_INPUTAVAILABLE);
        if (wait == WAIT_FAILED) stop(&app.life, BAD_STATE);
        else if (app.desktop && wait == WAIT_OBJECT_0) stop(&app.life, OWNER_LOST);
    }
    printf("PUMP elapsed_ms=%llu\n", GetTickCount64() - start);
}

static bool cleanup(void) {
    app.cleaning = true;
    bool ok = true;
    const HWND hwnd = app.marker;
    if (hwnd && IsWindow(hwnd)) {
        /* Do not call any mutating API for a stale/foreign handle. */
        ok = belongs_to_probe(hwnd, marker_class) && DestroyWindow(hwnd) &&
             !belongs_to_probe(hwnd, marker_class);
    }
    if (app.brush && !DeleteObject(app.brush)) ok = false;
    return ok;
}

int run_windows(Options opt) {
    Host host = {0};
    Placement p = {0};
    app.desktop = opt.mode == DESKTOP;
    setvbuf(stdout, NULL, _IONBF, 0);
    printf("BEGIN mode=%s max_ms=%d simulated_fault=%d\n", app.desktop ? "desktop" :
           opt.mode == INSPECT ? "inspect" : "window", TIME_LIMIT_MS, (int)opt.simulate_fault);
    if (!take_inventory(&host, opt.monitor)) {
        stop(&app.life, TOPOLOGY_CHANGED);
    } else if (opt.mode != ORDINARY) {
        if (!acquire_explorer(&host)) stop(&app.life, OWNER_LOST);
        else {
            const Observation o = observe(&host, NULL, &p);
            printf("PREFLIGHT checks=0x%02x reason=%s\n", o.checks, reason_name(check_host(&o)));
            if (advance(&app.life, &o) == OK)
                printf("CANDIDATE existing-classic-worker screen=%ld,%ld,%ld,%ld client=%ld,%ld\n",
                       (long)p.screen.left, (long)p.screen.top, (long)p.screen.right,
                       (long)p.screen.bottom, (long)p.x, (long)p.y);
        }
    }
    if (app.life.stage == STOPPED || opt.mode == INSPECT) {
        printf("EXIT attached=0 reason=%s\n", reason_name(app.life.reason));
        if (!release_host(&host)) {
            puts("TEARDOWN unconfirmed");
            return 5;
        }
        return app.life.stage == STOPPED ? 3 : 0;
    }
    const bool handler = SetConsoleCtrlHandler(on_console, TRUE) != FALSE;
    if (create_marker(&host, &p) == OK) {
        printf("READY mode=%s dpi=%u paints=%u (GDI only; not a visibility or input pass)\n",
               app.desktop ? "desktop" : "window", GetDpiForWindow(app.marker), app.paints);
        pump(&host, opt);
    }
    bool clean = cleanup();
    if (!release_host(&host)) clean = false;
    if (handler) SetConsoleCtrlHandler(on_console, FALSE);
    printf("EXIT reason=%s paints=%u local_inputs=%u teardown=%s reconnect=never\n",
           reason_name(app.life.reason), app.paints, app.inputs, clean ? "clean" : "unconfirmed");
    if (!clean) return 5;
    return app.life.reason == USER_CLOSE || app.life.reason == EXPIRED ? 0 : 4;
}
