#include "ui/dialogs.h"

#include <commdlg.h>
#include <shlobj.h>

#include <algorithm>
#include <cstring>
#include <cstdlib>
#include <cwchar>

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

// ---------------------------------------------------------------------------
// Add to Archive dialog
// ---------------------------------------------------------------------------

struct AddDlgData {
    AddOptions* out = nullptr;
    std::wstring initialDir;
};

std::wstring TrimText(const std::wstring& s) {
    size_t a = 0;
    while (a < s.size() && (s[a] == L' ' || s[a] == L'\t' || s[a] == L'\r' || s[a] == L'\n')) ++a;
    size_t b = s.size();
    while (b > a && (s[b - 1] == L' ' || s[b - 1] == L'\t' || s[b - 1] == L'\r' || s[b - 1] == L'\n')) --b;
    return s.substr(a, b - a);
}

void AddListPath(HWND dlg, const std::wstring& path) {
    if (path.empty()) return;
    HWND list = GetDlgItem(dlg, IDC_ADD_FILES);
    if (!list) return;
    const LRESULT count = SendMessageW(list, LB_GETCOUNT, 0, 0);
    for (LRESULT i = 0; i < count; ++i) {
        const LRESULT len = SendMessageW(list, LB_GETTEXTLEN, (WPARAM)i, 0);
        if (len < 0) continue;
        std::wstring existing((size_t)len + 1, L'\0');
        const LRESULT got = SendMessageW(list, LB_GETTEXT, (WPARAM)i, (LPARAM)&existing[0]);
        if (got <= 0) continue;
        existing.resize((size_t)got);
        if (EqualsNoCase(existing, path)) return;
    }
    SendMessageW(list, LB_ADDSTRING, 0, (LPARAM)path.c_str());
}

void UpdateAddSummary(HWND dlg) {
    HWND list = GetDlgItem(dlg, IDC_ADD_FILES);
    const LRESULT count = list ? SendMessageW(list, LB_GETCOUNT, 0, 0) : 0;
    std::wstring summary;
    if (count <= 0) {
        summary = L"No files or folders selected - use Add files / Add folder.";
    } else {
        summary = std::to_wstring((long long)count) + L" source item(s) queued for the new version.";
    }
    SetDlgItemTextW(dlg, IDC_ADD_SUMMARY, summary.c_str());
}

std::wstring DefaultAddArchivePath(const std::wstring& initialDir, const std::vector<std::wstring>& files) {
    std::wstring dir = initialDir;
    std::wstring name = L"archive.zpaq";
    if (!files.empty()) {
        const std::wstring& first = files[0];
        const std::wstring parent = ParentPath(first);
        if (!parent.empty()) dir = parent;
        std::wstring base = FileNameOf(first);
        if (!DirectoryExistsW(first)) {
            const size_t dot = base.find_last_of(L'.');
            if (dot != std::wstring::npos && dot > 0) base.erase(dot);
        }
        if (files.size() == 1 && !base.empty()) name = base + L".zpaq";
    }
    if (dir.empty() || !DirectoryExistsW(dir)) dir = initialDir.empty() ? GetExeDirectory() : initialDir;
    auto conflicts = [&](const std::wstring& candidate) {
        for (const auto& f : files) {
            if (EqualsNoCase(f, candidate)) return true;
        }
        return false;
    };
    std::wstring result = JoinPath(dir, name);
    if (conflicts(result)) {
        result = JoinPath(dir, L"archive.zpaq");
        if (conflicts(result)) result = JoinPath(dir, L"archive_new.zpaq");
    }
    return result;
}

std::wstring AddDialogDirectory(HWND dlg, const AddDlgData* data) {
    const std::wstring archive = GetControlText(GetDlgItem(dlg, IDC_ADD_ARCHIVE));
    const std::wstring parent = ParentPath(archive);
    if (!parent.empty() && DirectoryExistsW(parent)) return parent;
    if (data && !data->initialDir.empty() && DirectoryExistsW(data->initialDir)) return data->initialDir;
    return GetExeDirectory();
}

void PickAddFiles(HWND dlg, const AddDlgData* data) {
    std::vector<wchar_t> buf(65536, L'\0');
    const std::wstring dir = AddDialogDirectory(dlg, data);
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = dlg;
    ofn.lpstrFilter = L"All files (*.*)\0*.*\0ZPAQ archives (*.zpaq)\0*.zpaq\0";
    ofn.nFilterIndex = 1;
    ofn.lpstrFile = buf.data();
    ofn.nMaxFile = (DWORD)buf.size();
    ofn.lpstrInitialDir = dir.empty() ? nullptr : dir.c_str();
    ofn.lpstrTitle = L"Select Files to Add";
    ofn.Flags = OFN_ALLOWMULTISELECT | OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST |
                OFN_HIDEREADONLY | OFN_NOCHANGEDIR;
    if (!GetOpenFileNameW(&ofn)) return;

    const wchar_t* end = buf.data() + buf.size();
    const wchar_t* p = buf.data();
    std::wstring first(p);
    if (first.empty()) return;
    p += first.size() + 1;
    if (p >= end || *p == L'\0') {
        AddListPath(dlg, first);
        return;
    }
    while (p < end && *p) {
        std::wstring name(p);
        p += name.size() + 1;
        AddListPath(dlg, JoinPath(first, name));
    }
}

INT_PTR CALLBACK AddDlgProc(HWND dlg, UINT msg, WPARAM wParam, LPARAM lParam) {
    auto* data = reinterpret_cast<AddDlgData*>(GetWindowLongPtrW(dlg, DWLP_USER));
    switch (msg) {
        case WM_INITDIALOG: {
            data = reinterpret_cast<AddDlgData*>(lParam);
            SetWindowLongPtrW(dlg, DWLP_USER, (LONG_PTR)data);
            if (!data || !data->out) {
                EndDialog(dlg, IDCANCEL);
                return FALSE;
            }
            AddOptions& out = *data->out;

            for (const auto& f : out.files) AddListPath(dlg, f);
            UpdateAddSummary(dlg);

            if (out.archivePath.empty()) out.archivePath = DefaultAddArchivePath(data->initialDir, out.files);
            SetDlgItemTextW(dlg, IDC_ADD_ARCHIVE, out.archivePath.c_str());

            static const wchar_t* kLevels[6] = {
                L"0 - Store", L"1 - Fast", L"2 - Normal", L"3 - Good", L"4 - Better", L"5 - Best",
            };
            HWND combo = GetDlgItem(dlg, IDC_ADD_LEVEL);
            if (combo) {
                for (int i = 0; i < 6; ++i) {
                    SendMessageW(combo, CB_ADDSTRING, 0, (LPARAM)kLevels[i]);
                }
                int level = out.compressionLevel;
                if (level < 0) level = 0;
                if (level > 5) level = 5;
                SendMessageW(combo, CB_SETCURSEL, (WPARAM)level, 0);
            }
            if (out.threads > 0) SetDlgItemInt(dlg, IDC_ADD_THREADS, (UINT)out.threads, FALSE);

            CheckDlgButton(dlg, IDC_ADD_FORCE, out.force ? BST_CHECKED : BST_UNCHECKED);
            CheckDlgButton(dlg, IDC_ADD_LONGPATH, out.longPath ? BST_CHECKED : BST_UNCHECKED);
            CheckDlgButton(dlg, IDC_ADD_VERBOSE, out.verbose ? BST_CHECKED : BST_UNCHECKED);
            SetDlgItemTextW(dlg, IDC_ADD_TO, out.toText.c_str());
            SetDlgItemTextW(dlg, IDC_ADD_FIND, out.findText.c_str());
            SetDlgItemTextW(dlg, IDC_ADD_REPLACE, out.replaceText.c_str());
            SetDlgItemTextW(dlg, IDC_ADD_COMMENT, out.comment.c_str());

            SendDlgItemMessageW(dlg, IDC_ADD_AES, EM_SETLIMITTEXT, 1024, 0);
            SendDlgItemMessageW(dlg, IDC_ADD_FRANZEN, EM_SETLIMITTEXT, 1024, 0);
            SendDlgItemMessageW(dlg, IDC_ADD_ARCHIVE, EM_SETSEL, 0, -1);
            SetFocus(GetDlgItem(dlg, IDC_ADD_ARCHIVE));
            return FALSE;
        }
        case WM_COMMAND:
            switch (LOWORD(wParam)) {
                case IDC_ADD_BROWSE_ARCHIVE: {
                    std::wstring current = GetControlText(GetDlgItem(dlg, IDC_ADD_ARCHIVE));
                    if (current.empty() && data && data->out) {
                        current = DefaultAddArchivePath(data->initialDir, data->out->files);
                    }
                    std::wstring picked;
                    if (BrowseForSaveArchive(dlg, current, picked)) {
                        SetDlgItemTextW(dlg, IDC_ADD_ARCHIVE, picked.c_str());
                    }
                    return TRUE;
                }
                case IDC_ADD_ADD_FILES:
                    PickAddFiles(dlg, data);
                    UpdateAddSummary(dlg);
                    return TRUE;
                case IDC_ADD_ADD_FOLDER: {
                    const std::wstring dir = AddDialogDirectory(dlg, data);
                    std::wstring picked;
                    if (BrowseForFolder(dlg, dir, picked)) {
                        AddListPath(dlg, picked);
                        UpdateAddSummary(dlg);
                    }
                    return TRUE;
                }
                case IDC_ADD_REMOVE: {
                    HWND list = GetDlgItem(dlg, IDC_ADD_FILES);
                    if (list) {
                        const LRESULT count = SendMessageW(list, LB_GETCOUNT, 0, 0);
                        for (LRESULT i = count - 1; i >= 0; --i) {
                            if (SendMessageW(list, LB_GETSEL, (WPARAM)i, 0) > 0) {
                                SendMessageW(list, LB_DELETESTRING, (WPARAM)i, 0);
                            }
                        }
                        UpdateAddSummary(dlg);
                    }
                    return TRUE;
                }
                case IDOK: {
                    if (!data || !data->out) {
                        EndDialog(dlg, IDCANCEL);
                        return TRUE;
                    }
                    std::wstring archive = TrimText(GetControlText(GetDlgItem(dlg, IDC_ADD_ARCHIVE)));
                    if (archive.empty()) {
                        MessageBoxW(dlg, L"Choose the target .zpaq archive path.", L"Add to Archive",
                                    MB_OK | MB_ICONWARNING);
                        SetFocus(GetDlgItem(dlg, IDC_ADD_ARCHIVE));
                        return TRUE;
                    }
                    if (DirectoryExistsW(archive)) {
                        MessageBoxW(dlg, L"The archive path is a folder. Enter a file path ending in .zpaq.",
                                    L"Add to Archive", MB_OK | MB_ICONWARNING);
                        SetFocus(GetDlgItem(dlg, IDC_ADD_ARCHIVE));
                        return TRUE;
                    }
                    if (ExtensionOf(FileNameOf(archive)).empty()) archive += L".zpaq";

                    HWND list = GetDlgItem(dlg, IDC_ADD_FILES);
                    const LRESULT count = list ? SendMessageW(list, LB_GETCOUNT, 0, 0) : 0;
                    if (count <= 0) {
                        MessageBoxW(dlg, L"Add at least one file or folder to the archive.", L"Add to Archive",
                                    MB_OK | MB_ICONWARNING);
                        if (list) SetFocus(list);
                        return TRUE;
                    }
                    std::vector<std::wstring> files;
                    for (LRESULT i = 0; i < count; ++i) {
                        const LRESULT len = SendMessageW(list, LB_GETTEXTLEN, (WPARAM)i, 0);
                        if (len < 0) continue;
                        std::wstring item((size_t)len + 1, L'\0');
                        const LRESULT got = SendMessageW(list, LB_GETTEXT, (WPARAM)i, (LPARAM)&item[0]);
                        if (got <= 0) continue;
                        item.resize((size_t)got);
                        files.push_back(item);
                    }
                    if (files.empty()) {
                        MessageBoxW(dlg, L"Add at least one file or folder to the archive.", L"Add to Archive",
                                    MB_OK | MB_ICONWARNING);
                        return TRUE;
                    }
                    AddOptions& out = *data->out;
                    out.archivePath = archive;
                    out.files = files;

                    LRESULT sel = SendDlgItemMessageW(dlg, IDC_ADD_LEVEL, CB_GETCURSEL, 0, 0);
                    if (sel == CB_ERR) sel = 1;
                    if (sel < 0) sel = 0;
                    if (sel > 5) sel = 5;
                    out.compressionLevel = (int)sel;

                    BOOL translated = FALSE;
                    const UINT threads = GetDlgItemInt(dlg, IDC_ADD_THREADS, &translated, FALSE);
                    out.threads = (translated && threads > 0) ? (int)std::min<UINT>(threads, 1024) : 0;

                    wchar_t pw[1025] = {};
                    GetDlgItemTextW(dlg, IDC_ADD_AES, pw, 1024);
                    out.passwordAes = pw;
                    SecureZeroMemory(pw, sizeof(pw));
                    GetDlgItemTextW(dlg, IDC_ADD_FRANZEN, pw, 1024);
                    out.passwordFranzen = pw;
                    SecureZeroMemory(pw, sizeof(pw));

                    out.force = IsDlgButtonChecked(dlg, IDC_ADD_FORCE) == BST_CHECKED;
                    out.longPath = IsDlgButtonChecked(dlg, IDC_ADD_LONGPATH) == BST_CHECKED;
                    out.verbose = IsDlgButtonChecked(dlg, IDC_ADD_VERBOSE) == BST_CHECKED;
                    out.toText = TrimText(GetControlText(GetDlgItem(dlg, IDC_ADD_TO)));
                    out.findText = TrimText(GetControlText(GetDlgItem(dlg, IDC_ADD_FIND)));
                    out.replaceText = TrimText(GetControlText(GetDlgItem(dlg, IDC_ADD_REPLACE)));
                    out.comment = TrimText(GetControlText(GetDlgItem(dlg, IDC_ADD_COMMENT)));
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

bool BrowseForSaveArchive(HWND owner, const std::wstring& initialPath, std::wstring& outPath) {
    wchar_t fileBuf[4096] = {};
    std::wstring initial = initialPath;
    if (initial.size() >= 4096) initial.resize(4095);
    if (!initial.empty()) {
        memcpy(fileBuf, initial.c_str(), (initial.size() + 1) * sizeof(wchar_t));
    }
    const std::wstring dir = ParentPath(initial);

    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = owner;
    ofn.lpstrFilter = L"ZPAQ archives (*.zpaq)\0*.zpaq\0All files (*.*)\0*.*\0";
    ofn.nFilterIndex = 1;
    ofn.lpstrFile = fileBuf;
    ofn.nMaxFile = 4096;
    ofn.lpstrInitialDir = (!dir.empty() && DirectoryExistsW(dir)) ? dir.c_str() : nullptr;
    ofn.lpstrTitle = L"Add to Archive - Target Archive";
    ofn.lpstrDefExt = L"zpaq";
    ofn.Flags = OFN_PATHMUSTEXIST | OFN_HIDEREADONLY | OFN_EXPLORER | OFN_NOCHANGEDIR;
    if (!GetSaveFileNameW(&ofn)) return false;
    outPath = fileBuf;
    if (!outPath.empty() && ExtensionOf(FileNameOf(outPath)).empty()) outPath += L".zpaq";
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

bool PromptAdd(HWND owner, const std::wstring& initialDir,
               const std::vector<std::wstring>& initialFiles, AddOptions& out) {
    AddDlgData data;
    data.out = &out;
    data.initialDir = (initialDir.empty() || !DirectoryExistsW(initialDir)) ? GetExeDirectory() : initialDir;
    out.files = initialFiles;
    if (out.archivePath.empty()) out.archivePath = DefaultAddArchivePath(data.initialDir, out.files);
    return DialogBoxParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDD_ADD), owner, AddDlgProc,
                           (LPARAM)&data) == IDOK;
}

void ShowAbout(HWND owner) {
    MessageBoxW(owner,
                L"Catpaq Win32 - ZPAQ Archive Explorer\n"
                L"Version 0.2.0.0 (Phase 2A + Add)\n\n"
                L"A native Win32 C++17 front-end for zpaqfranz.\n"
                L"List (pakka -all -json), Extract (x), Add (a) and Test (t) run\n"
                L"through the external zpaqfranz.exe with live progress and\n"
                L"cancellation. The static embedded backend remains deferred.\n\n"
                L"Pure Win32 API, ComCtl32 v6, Unicode, Per-Monitor DPI (Windows 8.1+).",
                L"About Catpaq Win32", MB_OK | MB_ICONINFORMATION);
}

void ShowError(HWND owner, const std::wstring& text) {
    MessageBoxW(owner, text.c_str(), L"Catpaq Win32", MB_OK | MB_ICONERROR);
}

} // namespace catpaq
