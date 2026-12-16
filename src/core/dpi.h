// Per-Monitor DPI helper for Windows 8.1+.
// - GetDpiForMonitor is resolved dynamically from shcore.dll (Win 8.1+).
// - GetDpiForWindow is resolved dynamically from user32.dll (Win 10 1607+).
// - Fallback: GetDeviceCaps(LOGPIXELSX) when neither is available.
// WM_DPICHANGED is handled in the main window.
#pragma once

#include <windows.h>

namespace catpaq {

class DpiApi {
public:
    static DpiApi& Instance();

    // DPI for a monitor, via shcore!GetDpiForMonitor(MDT_EFFECTIVE_DPI) when
    // present, else the system device caps fallback.
    UINT GetDpiForMonitorSafe(HMONITOR monitor);

    // DPI for a window: user32!GetDpiForWindow when present, else monitor DPI.
    UINT GetDpiForHwnd(HWND hwnd);

    // System DPI fallback (GetDeviceCaps LOGPIXELSX, 96 if unavailable).
    UINT GetSystemDpiFallback();

    bool HasGetDpiForMonitor() const { return getDpiForMonitor_ != nullptr; }
    bool HasGetDpiForWindow() const { return getDpiForWindow_ != nullptr; }

private:
    DpiApi();
    ~DpiApi();
    DpiApi(const DpiApi&) = delete;
    DpiApi& operator=(const DpiApi&) = delete;

    using GetDpiForMonitorFn = HRESULT(WINAPI*)(HMONITOR, int /*MONITOR_DPI_TYPE*/, UINT*, UINT*);
    using GetDpiForWindowFn = UINT(WINAPI*)(HWND);

    HMODULE shcore_ = nullptr;
    HMODULE user32_ = nullptr;
    GetDpiForMonitorFn getDpiForMonitor_ = nullptr;
    GetDpiForWindowFn getDpiForWindow_ = nullptr;
};

inline int ScalePx(int px, UINT dpi) {
    return MulDiv(px, (int)dpi, 96);
}

} // namespace catpaq
