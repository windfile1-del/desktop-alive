#ifndef DA_LIFECYCLE_HOST_H
#define DA_LIFECYCLE_HOST_H

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "policy.h"

typedef struct {
    HMONITOR monitor;
    MONITORINFO info;
    HWND anchor;
    UINT dpi;
} Screen;
typedef struct {
    Screen screens[MAX_SCREENS];
    unsigned count;
    int selected;
    HANDLE explorer;
    DWORD pid;
    HWND shell;
} Host;

bool take_inventory(Host *host, int monitor);
bool acquire_explorer(Host *host);
Observation observe(const Host *host, HWND marker, Placement *place);
bool belongs_to_probe(HWND hwnd, const wchar_t *class_name);
bool same_dpi_context(HWND hwnd);
bool release_host(Host *host);
#endif
