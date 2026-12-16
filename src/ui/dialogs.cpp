#include "ui/dialogs.h"

#include <commdlg.h>
#include <shlobj.h>

#include <cstring>

#include "core/archive_utils.h"
#include "resource.h"
#include "ui/widgets.h"

namespace catpaq {

namespace {

// ---------------------------------------------------------------------------
// Password dialog
// ---------------------------------------------------------------------------

struct PasswordDlgData {
    const wchar_t* title = nullptr;
    const wchar_t* prompt = nullptr;
    std::wstring password;
    bool remember = true;
};

INT_PTR CALLBACK PasswordDlgProc(HWND dlg, UINT msg, WPARAM wParam, LPARAM lParam) {
    auto* data = reinterpret_cast<PasswordDlgData*>(GetWindowLongPtrW(dlg, DWLP_USER));
    switch (msg) {
        case WM_INITDIALOG: {
            data = reinterpret_cast<PasswordDlgData*>(lParam);
            SetWindowLongPtrW(dlg, DWLP_USER, (LONG_PTR)data);
            if (data) {
                if (data->title) SetWindowTextW(dlg, data->title);
                if (data->prompt) SetDlgItemTextW(dlg, IDC_PW_LABEL, data->prompt);
            }
            CheckDlgButton(dlg, IDC_PW_REMEMBER, BST_CHECKED);
            SendDlgItemMessageW(dlg, IDC_PW_EDIT, EM_SETLIMITTEXT, 1024, 0);
            SetFocus(GetDlgItem(dlg, IDC_PW_EDIT));
            return FALSE; // focus set manually
        }
        case WM_COMMAND:
            switch (LOWORD(wParam)) {
                case IDOK: {
                    wchar_t buf[1025] = {};
                    GetDlgItemTextW(dlg, IDC_PW_EDIT, buf, 1024);
                    if (buf[0] == 0) {
                        MessageBoxW(dlg, L"Enter a password, or press Cancel.", L"Archive Password",
                                    MB_OK | MB_ICONWARNING);
                        SetFocus(GetDlgItem(dlg, IDC_PW_EDIT));
                        return TRUE;
                    }
                    if (data) {
                        data->password = buf;
                        data->remember = IsDlgButtonChecked(dlg, IDC_PW_REMEMBER) == BST_CHECKED;
                    }
                    SecureZeroMemory(buf, sizeof(buf));
                    EndDialog(dlg, IDOK);
                    return TRUE;
                }
                case IDCANCEL:
                    EndDialog(dlg, IDCANCEL);
                    return TRUE;
                default:
                    break;
            }
            break;
        default:
            break;
    }
    return FALSE;
}

// ---------------------------------------------------------------------------
// Extract dialog
// ---------------------------------------------------------------------------

struct ExtractDlgData {
    ExtractOptions* out = nullptr;
    std::wstring archiveName;
    int selectedCount = 0;
    bool hasSelection = false;
    int untilVersion = 0;
};

INT_PTR CALLBACK ExtractDlgProc(HWND dlg, UINT msg, WPARAM wParam, LPARAM lParam) {
    auto* data = reinterpret_cast<ExtractDlgData*>(GetWindowLongPtrW(dlg, DWLP_USER));
    switch (msg) {
        case WM_INITDIALOG: {
            data = reinterpret_cast<ExtractDlgData*>(lParam);
            SetWindowLongPtrW(dlg, DWLP_USER, (LONG_PTR)data);
            if (!data || !data->out) {
                EndDialog(dlg, IDCANCEL);
                return FALSE;
            }

            std::wstring summary = data->archiveName;
            if (data->hasSelection) {
                summary += L"   -   " + std::to_wstring(data->selectedCount) + L" selected file(s)";
            } else {
                summary += L"   -   no selection: all files will be extracted";
            }
            SetDlgItemTextW(dlg, IDC_EX_SUMMARY, summary.c_str());
            SetDlgItemTextW(dlg, IDC_EX_DEST, data->out->destPath.c_str());
            SetDlgItemTextW(dlg, IDC_EX_UNTIL,
                            data->untilVersion > 0 ? std::to_wstring(data->untilVersion).c_str() : L"0");
            CheckDlgButton(dlg, IDC_EX_FORCE, data->out->force ? BST_CHECKED : BST_UNCHECKED);
            CheckDlgButton(dlg, IDC_EX_ALLVERSIONS, data->out->allVersions ? BST_CHECKED : BST_UNCHECKED);

            if (data->hasSelection) {
                CheckRadioButton(dlg, IDC_EX_SELECTED, IDC_EX_ALL, IDC_EX_SELECTED);
                SetDlgItemTextW(dlg, IDC_EX_NOTE,
                                L"Selected files are passed to zpaqfranz after the archive name.");
            } else {
                CheckRadioButton(dlg, IDC_EX_SELECTED, IDC_EX_ALL, IDC_EX_ALL);
                EnableWindow(GetDlgItem(dlg, IDC_EX_SELECTED), FALSE);
                SetDlgItemTextW(dlg, IDC_EX_NOTE, L"No file is selected: the whole archive is extracted.");
            }
            SetFocus(GetDlgItem(dlg, IDC_EX_DEST));
            return FALSE;
        }
        case WM_COMMAND:
            switch (LOWORD(wParam)) {
                case IDC_EX_BROWSE: {
                    const std::wstring initial = GetControlText(GetDlgItem(dlg, IDC_EX_DEST));
                    std::wstring picked;
                    if (BrowseForFolder(dlg, initial, picked)) {
                        SetDlgItemTextW(dlg, IDC_EX_DEST, picked.c_str());
                    }
                    return TRUE;
                }
                case IDOK: {
                    const std::wstring dest = GetControlText(GetDlgItem(dlg, IDC_EX_DEST));
                    if (dest.empty()) {
                        MessageBoxW(dlg, L"Choose a destination folder.", L"Extract", MB_OK | MB_ICONWARNING);
                        SetFocus(GetDlgItem(dlg, IDC_EX_DEST));
                        return TRUE;
                    }
                    BOOL translated = FALSE;
                    const UINT until = GetDlgItemInt(dlg, IDC_EX_UNTIL, &translated, FALSE);
                    data->out->destPath = dest;
                    data->out->untilVersion = (translated && until > 0) ? (int)until : 0;
                    data->out->allVersions = IsDlgButtonChecked(dlg, IDC_EX_ALLVERSIONS) == BST_CHECKED;
                    data->out->force = IsDlgButtonChecked(dlg, IDC_EX_FORCE) == BST_CHECKED;
                    data->out->findText = GetControlText(GetDlgItem(dlg, IDC_EX_FIND));
                    data->out->replaceText = GetControlText(GetDlgItem(dlg, IDC_EX_REPLACE));
                    data->out->selectedOnly = IsDlgButtonChecked(dlg, IDC_EX_SELECTED) == BST_CHECKED;
                    EndDialog(dlg, IDOK);
                    return TRUE;
                }
                case IDCANCEL:
                    EndDialog(dlg, IDCANCEL);
                    return TRUE;
                default:
                    break;
            }
            break;
        default:
            break;
    }
    return FALSE;
}

int CALLBACK BrowseFolderCallback(HWND hwnd, UINT msg, LPARAM /*lParam*/, LPARAM data) {
    if (msg == BFFM_INITIALIZED && data) {
        SendMessageW(hwnd, BFFM_SETSELECTIONW, TRUE, data);
    }
    return 0;
}

} // namespace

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

bool BrowseForFolder(HWND owner, const std::wstring& initialDir, std::wstring& outPath) {
    std::wstring initial = initialDir;
    BROWSEINFOW bi{};
    bi.hwndOwner = owner;
    bi.lpszTitle = L"Select a destination folder";
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE | BIF_EDITBOX;
    bi.lpfn = BrowseFolderCallback;
    bi.lParam = initial.empty() ? 0 : (LPARAM)initial.c_str();

    LPITEMIDLIST pidl = SHBrowseForFolderW(&bi);
    if (!pidl) return false;
    wchar_t path[4096] = {};
    const BOOL ok = SHGetPathFromIDListW(pidl, path);
    CoTaskMemFree(pidl);
    if (!ok || path[0] == 0) return false;
    outPath = path;
    return true;
}

bool PromptPassword(HWND owner, const wchar_t* title, const wchar_t* prompt, std::wstring& password,
                    bool& remember) {
    PasswordDlgData data;
    data.title = title;
    data.prompt = prompt;
    if (DialogBoxParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDD_PASSWORD), owner, PasswordDlgProc,
                        (LPARAM)&data) != IDOK) {
        return false;
    }
    password = data.password;
    remember = data.remember;
    if (!data.password.empty()) {
        SecureZeroMemory(&data.password[0], data.password.size() * sizeof(wchar_t));
    }
    return true;
}

bool PromptExtract(HWND owner, const std::wstring& archivePath, const std::vector<std::wstring>& selected,
                   int untilVersion, ExtractOptions& out) {
    ExtractDlgData data;
    data.out = &out;
    data.archiveName = FileNameOf(archivePath);
    data.selectedCount = (int)selected.size();
    data.hasSelection = !selected.empty();
    data.untilVersion = untilVersion;

    // Sensible defaults: the archive's own folder, latest version, and the
    // selection (if any) as the file set.
    out.destPath = ParentPath(archivePath);
    if (out.destPath.empty()) out.destPath = GetExeDirectory();
    if (untilVersion > 0) out.untilVersion = untilVersion;
    out.selectedOnly = data.hasSelection;

    return DialogBoxParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDD_EXTRACT), owner, ExtractDlgProc,
                           (LPARAM)&data) == IDOK;
}

void ShowAbout(HWND owner) {
    MessageBoxW(owner,
                L"Catpaq Win32 - ZPAQ Archive Explorer\n"
                L"Version 0.2.0.0 (Phase 2A)\n\n"
                L"A native Win32 C++17 front-end for zpaqfranz.\n"
                L"List (pakka -all -json), Extract (x) and Test (t) run through the\n"
                L"external zpaqfranz.exe with live progress and cancellation.\n"
                L"Phase 2B will embed the engine directly behind IArchiveBackend.\n\n"
                L"Pure Win32 API, ComCtl32 v6, Unicode, Per-Monitor DPI (Windows 8.1+).",
                L"About Catpaq Win32", MB_OK | MB_ICONINFORMATION);
}

void ShowError(HWND owner, const std::wstring& text) {
    MessageBoxW(owner, text.c_str(), L"Catpaq Win32", MB_OK | MB_ICONERROR);
}

} // namespace catpaq
