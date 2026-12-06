#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <stdio.h>
#include <stdbool.h>

static ID3D11Device *device;
static ID3D11DeviceContext *context;
static IDXGISwapChain1 *chain;
static ID3D11RenderTargetView *target;
static bool paused, minimized, resize_needed;
static unsigned long long submitted, local_double_clicks;
static ULONGLONG next_frame = 0;
static const unsigned frame_interval_ms = 33;
static const char *adapter = "hardware";

static void release_target(void) {
    if (context != NULL) ID3D11DeviceContext_ClearState(context);
    if (target != NULL) { ID3D11RenderTargetView_Release(target); target = NULL; }
}
static void clean(void) {
    release_target();
    if (chain != NULL) IDXGISwapChain1_Release(chain);
    if (context != NULL) ID3D11DeviceContext_Release(context);
    if (device != NULL) ID3D11Device_Release(device);
}
static HRESULT create_target(void) {
    ID3D11Texture2D *buffer = NULL;
    HRESULT hr = IDXGISwapChain1_GetBuffer(chain, 0, &IID_ID3D11Texture2D, (void **)&buffer);
    if (FAILED(hr)) return hr;
    hr = ID3D11Device_CreateRenderTargetView(device, (ID3D11Resource *)buffer, NULL, &target);
    ID3D11Texture2D_Release(buffer);
    return hr;
}
static HRESULT initialize(HWND hwnd) {
    IDXGIDevice *dxgi_device = NULL;
    IDXGIAdapter *dxgi_adapter = NULL;
    IDXGIFactory2 *factory = NULL;
    DXGI_SWAP_CHAIN_DESC1 sc = {0};
    HRESULT hr = D3D11CreateDevice(NULL, D3D_DRIVER_TYPE_HARDWARE, NULL, 0, NULL, 0,
        D3D11_SDK_VERSION, &device, NULL, &context);
    if (FAILED(hr)) {
        adapter = "WARP software";
        hr = D3D11CreateDevice(NULL, D3D_DRIVER_TYPE_WARP, NULL, 0, NULL, 0,
            D3D11_SDK_VERSION, &device, NULL, &context);
    }
    if (SUCCEEDED(hr)) hr = ID3D11Device_QueryInterface(device, &IID_IDXGIDevice, (void **)&dxgi_device);
    if (SUCCEEDED(hr)) hr = IDXGIDevice_GetAdapter(dxgi_device, &dxgi_adapter);
    if (SUCCEEDED(hr)) hr = IDXGIAdapter_GetParent(dxgi_adapter, &IID_IDXGIFactory2, (void **)&factory);
    sc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sc.SampleDesc.Count = 1;
    sc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sc.BufferCount = 2;
    sc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    sc.Scaling = DXGI_SCALING_STRETCH;
    if (SUCCEEDED(hr)) hr = IDXGIFactory2_CreateSwapChainForHwnd(factory, (IUnknown *)device,
        hwnd, &sc, NULL, NULL, &chain);
    if (factory != NULL) IDXGIFactory2_Release(factory);
    if (dxgi_adapter != NULL) IDXGIAdapter_Release(dxgi_adapter);
    if (dxgi_device != NULL) IDXGIDevice_Release(dxgi_device);
    if (FAILED(hr)) return hr;
    return create_target();
}
static HRESULT frame(void) {
    if (resize_needed) {
        release_target();
        HRESULT hr = IDXGISwapChain1_ResizeBuffers(chain, 0, 0, 0, DXGI_FORMAT_UNKNOWN, 0);
        if (FAILED(hr)) return hr;
        hr = create_target();
        if (FAILED(hr)) return hr;
        resize_needed = false;
    }
    const float tint = (float)(submitted % 120u) / 119.0f;
    const float color[4] = {.08f + .05f*tint, .19f + .10f*tint, .25f + .12f*tint, 1.f};
    ID3D11DeviceContext_ClearRenderTargetView(context, target, color);
    HRESULT hr = IDXGISwapChain1_Present(chain, 1, 0);
    if (hr == S_OK) ++submitted;
    return hr;
}

static void record_state(HWND hwnd, const char *kind) {
    fprintf(stdout, "%s time_ms=%llu dpi=%u parent=%p presents=%llu mock_double_clicks=%llu\n",
        kind, (unsigned long long)GetTickCount64(), GetDpiForWindow(hwnd),
        (void *)GetParent(hwnd), submitted, local_double_clicks);
    fflush(stdout);
}
static LRESULT CALLBACK window_proc(HWND hwnd, UINT id, WPARAM wp, LPARAM lp) {
    switch (id) {
        case WM_SIZE:
            minimized = wp == SIZE_MINIMIZED;
            resize_needed = true;
            record_state(hwnd, minimized ? "MINIMIZED" : "RESIZED");
            return 0;
        case WM_DPICHANGED: {
            const RECT *r = (const RECT *)lp;
            SetWindowPos(hwnd, NULL, r->left, r->top, r->right-r->left, r->bottom-r->top,
                SWP_NOZORDER|SWP_NOACTIVATE);
            record_state(hwnd, "DPI_CHANGED"); return 0;
        }
        case WM_LBUTTONDBLCLK: {
            // Only apply to this ordinary test window; never a global input hook.
            POINT p = {(short)LOWORD(lp), (short)HIWORD(lp)};
            if (ClientToScreen(hwnd, &p) && WindowFromPoint(p) == hwnd) {
                ++local_double_clicks; record_state(hwnd, "MOCK_DOUBLE_CLICK");
            }
            return 0;
        }
        case WM_KEYDOWN:
            if (wp == VK_ESCAPE) { DestroyWindow(hwnd); return 0; }
            if (wp == 'P' && !(lp & (1L << 30))) {
                paused = !paused; record_state(hwnd, paused ? "PAUSED" : "RESUMED"); return 0;
            }
            break;
        case WM_DESTROY: record_state(hwnd, "EXIT"); PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(hwnd,id,wp,lp);
}

int main(void) {
    (void)SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    HINSTANCE instance = GetModuleHandleW(NULL);
    WNDCLASSW wc = {.style=CS_DBLCLKS, .lpfnWndProc=window_proc,
        .hInstance=instance, .lpszClassName=L"DesktopAliveProbe"};
    if (!RegisterClassW(&wc)) return 2;
    HWND hwnd = CreateWindowExW(0,wc.lpszClassName,L"Desktop Alive D3D11 probe | P pause, Esc exit",
        WS_OVERLAPPEDWINDOW,CW_USEDEFAULT,CW_USEDEFAULT,1024,640,NULL,NULL,instance,NULL);
    if (hwnd == NULL) return 2;
    HRESULT hr = initialize(hwnd);
    if (FAILED(hr)) {
        fprintf(stderr,"D3D11 initialization failed (0x%08lx)\n",(unsigned long)hr);
        DestroyWindow(hwnd); clean(); return 3;
    }
    printf("READY D3D11/DXGI flip-discard adapter=%s\n",adapter);
    ShowWindow(hwnd,SW_SHOW);
    bool quit = false;
    int code = 0;
    while (!quit) {
        MSG msg;
        while (PeekMessageW(&msg,NULL,0,0,PM_REMOVE)) {
            if (msg.message == WM_QUIT) { quit = true; break; }
            TranslateMessage(&msg); DispatchMessageW(&msg);
        }
        if (quit) break;
        if (paused || minimized) {
            MsgWaitForMultipleObjects(0,NULL,FALSE,INFINITE,QS_ALLINPUT);
            continue;
        }
        const ULONGLONG now = GetTickCount64();
        if (now < next_frame) {
            MsgWaitForMultipleObjects(0,NULL,FALSE,(DWORD)(next_frame-now),QS_ALLINPUT);
            continue;
        }
        next_frame = now + frame_interval_ms;
        hr = frame();
        if (FAILED(hr)) {
            fprintf(stderr,"D3D11 render failed (0x%08lx)\n",(unsigned long)hr);
            DestroyWindow(hwnd); code = 4; break;
        }
    }
    clean();
    return code;
}
