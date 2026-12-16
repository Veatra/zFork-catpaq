#include "core/dpi.h"

namespace catpaq {

DpiApi& DpiApi::Instance() {
    static DpiApi api;
    return api;
}

DpiApi::DpiApi() {
    // shcore.dll exists on Windows 8.1+, but load it dynamically anyway so the
    // executable does not gain a hard import that would break older loaders.
    shcore_ = LoadLibraryW(L"shcore.dll");
    if (shcore_) {
        getDpiForMonitor_ = reinterpret_cast<GetDpiForMonitorFn>(
            reinterpret_cast<void*>(GetProcAddress(shcore_, "GetDpiForMonitor")));
    }
    user32_ = GetModuleHandleW(L"user32.dll");
    if (user32_) {
        getDpiForWindow_ = reinterpret_cast<GetDpiForWindowFn>(
            reinterpret_cast<void*>(GetProcAddress(user32_, "GetDpiForWindow")));
    }
}

DpiApi::~DpiApi() {
    if (shcore_) {
        FreeLibrary(shcore_);
        shcore_ = nullptr;
    }
}

UINT DpiApi::GetSystemDpiFallback() {
    HDC dc = GetDC(nullptr);
    if (!dc) return 96;
    const int dpi = GetDeviceCaps(dc, LOGPIXELSX);
    ReleaseDC(nullptr, dc);
    if (dpi < 48 || dpi > 960) return 96;
    return (UINT)dpi;
}

UINT DpiApi::GetDpiForMonitorSafe(HMONITOR monitor) {
    if (monitor && getDpiForMonitor_) {
        UINT x = 0, y = 0;
        // MDT_EFFECTIVE_DPI == 0
        const HRESULT hr = getDpiForMonitor_(monitor, 0, &x, &y);
        if (SUCCEEDED(hr) && x >= 48 && x <= 960) return x;
    }
    return GetSystemDpiFallback();
}

UINT DpiApi::GetDpiForHwnd(HWND hwnd) {
    if (hwnd && getDpiForWindow_) {
        const UINT dpi = getDpiForWindow_(hwnd);
        if (dpi >= 48 && dpi <= 960) return dpi;
    }
    if (hwnd) {
        HMONITOR mon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
        if (mon && getDpiForMonitor_) return GetDpiForMonitorSafe(mon);
    }
    return GetSystemDpiFallback();
}

} // namespace catpaq
