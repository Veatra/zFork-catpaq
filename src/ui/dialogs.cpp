#include "ui/dialogs.h"

#include <commdlg.h>

#include <vector>

#include "core/archive_utils.h"

namespace catpaq {

bool BrowseForArchive(HWND owner, const std::wstring& initialDir, std::wstring& outPath) {
    wchar_t fileBuf[4096] = {};
    std::wstring initial = initialDir;
    if (initial.size() >= 4096) initial.resize(4095);

    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = owner;
    ofn.lpstrFilter = L"ZPAQ archives (*.zpaq;*.franzen)\0*.zpaq;*.franzen\0All files (*.*)\0*.*\0";
    ofn.nFilterIndex = 1;
    ofn.lpstrFile = fileBuf;
    ofn.nMaxFile = 4096;
    ofn.lpstrInitialDir = initial.empty() ? nullptr : initial.c_str();
    ofn.lpstrTitle = L"Open ZPAQ Archive";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY | OFN_EXPLORER | OFN_NOCHANGEDIR;
    if (!GetOpenFileNameW(&ofn)) return false;
    outPath = fileBuf;
    return !outPath.empty();
}

void ShowAbout(HWND owner) {
    MessageBoxW(owner,
                L"Catpaq Win32 - ZPAQ Archive Explorer\n"
                L"Version 0.1.0.0 (Phase 1 skeleton)\n\n"
                L"A native Win32 C++17 front-end for zpaqfranz.\n"
                L"Phase 1: thin live list through zpaqfranz.exe (pakka -all -json).\n"
                L"Phase 2: direct static embedding behind the same IArchiveBackend interface.\n\n"
                L"Pure Win32 API, ComCtl32 v6, Unicode, Per-Monitor DPI (Windows 8.1+).",
                L"About Catpaq Win32", MB_OK | MB_ICONINFORMATION);
}

void ShowError(HWND owner, const std::wstring& text) {
    MessageBoxW(owner, text.c_str(), L"Catpaq Win32", MB_OK | MB_ICONERROR);
}

} // namespace catpaq
