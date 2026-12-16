// Catpaq Win32 - entry point.
// WinMain + CommandLineToArgvW so the build needs no -municode switch.
#include <windows.h>
#include <commctrl.h>
#include <objbase.h>
#include <shellapi.h>

#include <memory>
#include <string>

#include "app.h"
#include "core/archive_backend.h"
#include "ui/main_window.h"

using namespace catpaq;

namespace {

int RunApplication(HINSTANCE hInstance, int nCmdShow, const std::wstring& initialArchive) {
    AppState app;
    app.hInstance = hInstance;

    app.settings.InitPaths();
    app.settings.Load();

    // Phase 2A: external zpaqfranz.exe (JSONL). Phase 2B will swap in
    // CreateStaticBackend() here without touching the UI.
    app.backend = CreateExeBackend();
    app.backendAvailable = app.backend && app.backend->Locate();

    MainWindow window(app);
    if (!window.Create(nCmdShow)) return 1;

    // File association / drag-drop style invocation: catpaq.exe archive.zpaq
    if (!initialArchive.empty()) window.OpenArchivePath(initialArchive);

    const int rc = window.RunMessageLoop();

    // The window already detached and reset the backend; this is just a guard.
    if (app.backend) {
        app.backend->SetNotify(nullptr, 0);
        app.backend->Cancel();
        app.backend.reset();
    }
    return rc;
}

} // namespace

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE /*hPrevInstance*/, LPSTR /*lpCmdLine*/, int nCmdShow) {
    // COM for ITaskbarList3 (STA on the UI thread), common controls v6 via manifest.
    const HRESULT coHr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    INITCOMMONCONTROLSEX icc{};
    icc.dwSize = sizeof(icc);
    icc.dwICC = ICC_WIN95_CLASSES | ICC_LISTVIEW_CLASSES | ICC_BAR_CLASSES | ICC_TAB_CLASSES | ICC_PROGRESS_CLASS;
    InitCommonControlsEx(&icc);

    std::wstring initialArchive;
    int argc = 0;
    if (LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc)) {
        if (argc > 1 && argv[1] && argv[1][0]) initialArchive = argv[1];
        LocalFree(argv);
    }

    const int rc = RunApplication(hInstance, nCmdShow, initialArchive);

    if (SUCCEEDED(coHr)) CoUninitialize();
    return rc;
}
