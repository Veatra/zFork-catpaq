#include "ui/browse_view.h"

#include <algorithm>
#include <cstring>

#include "core/archive_utils.h"
#include "resource.h"
#include "ui/widgets.h"

namespace catpaq {

namespace {
constexpr const wchar_t* kBrowseClass = L"CatpaqBrowseView";

bool IsSep(wchar_t c) { return c == L'\\' || c == L'/'; }
} // namespace

bool BrowseView::Create(HWND parent, AppState& app) {
    app_ = &app;
    if (!EnsureWindowClass(kBrowseClass, WndProc, app.hInstance)) return false;
    hwnd_ = CreateWindowExW(0, kBrowseClass, L"", WS_CHILD | WS_CLIPCHILDREN, 0, 0, 100, 100, parent, nullptr,
                            app.hInstance, this);
    return hwnd_ != nullptr;
}

void BrowseView::OnCreate() {
    HINSTANCE hi = app_->hInstance;
    auto makeBtn = [&](const wchar_t* text, int id) {
        return CreateWindowExW(0, L"BUTTON", text, WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, 0, 0, 10, 10,
                               hwnd_, (HMENU)(INT_PTR)id, hi, nullptr);
    };

    drive_ = CreateWindowExW(0, L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL,
                             0, 0, 10, 10, hwnd_, (HMENU)(INT_PTR)IDC_BROWSE_DRIVE, hi, nullptr);
    path_ = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL, 0, 0,
                            10, 10, hwnd_, (HMENU)(INT_PTR)IDC_BROWSE_PATH, hi, nullptr);
    goBtn_ = makeBtn(L"Go", IDC_BROWSE_GO);
    upBtn_ = makeBtn(L"..", IDC_BROWSE_UP);
    refreshBtn_ = makeBtn(L"Refresh", IDC_BROWSE_REFRESH);
    backBtn_ = makeBtn(L"Back to files", IDC_BROWSE_BACK);
    filterLabel_ = CreateWindowExW(0, L"STATIC", L"Filter:", WS_CHILD | WS_VISIBLE | SS_LEFT, 0, 0, 10, 10, hwnd_,
                                   (HMENU)(INT_PTR)IDC_BROWSE_FILTER_LABEL, hi, nullptr);
    filterEdit_ = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
                              0, 0, 10, 10, hwnd_, (HMENU)(INT_PTR)IDC_BROWSE_FILTER, hi, nullptr);
    info_ = CreateWindowExW(0, L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_LEFT | SS_NOPREFIX | SS_ENDELLIPSIS, 0, 0,
                            10, 10, hwnd_, (HMENU)(INT_PTR)IDC_BROWSE_INFO, hi, nullptr);

    const ListColumn cols[6] = {
        {L"Name", app_->settings.browseColW[0], LVCFMT_LEFT},
        {L"Size", app_->settings.browseColW[1], LVCFMT_RIGHT},
        {L"Modified", app_->settings.browseColW[2], LVCFMT_LEFT},
        {L"Created", app_->settings.browseColW[3], LVCFMT_LEFT},
        {L"Attributes", app_->settings.browseColW[4], LVCFMT_LEFT},
        {L"Ext", app_->settings.browseColW[5], LVCFMT_LEFT},
    };
    list_ = CreateVirtualListView(hwnd_, IDC_BROWSE_LIST, std::vector<ListColumn>(cols, cols + 6), app_->dpi);

    PopulateDrives();

    // Initial directory: last used if still valid, else the executable folder.
    // Filesystem browsing must work even when zpaqfranz.exe is absent.
    std::wstring start = app_->currentDir;
    if (start.empty() || !DirectoryExistsW(start)) {
        start = (!app_->settings.lastDir.empty() && DirectoryExistsW(app_->settings.lastDir))
                    ? app_->settings.lastDir
                    : GetExeDirectory();
    }
    app_->currentDir = start;
    if (!LoadFilesystem(start)) {
        const std::wstring fallback = GetExeDirectory();
        if (!EqualsNoCase(fallback, start)) {
            app_->currentDir = fallback;
            LoadFilesystem(fallback);
        }
    }
    UpdateModeUi();
}

void BrowseView::PopulateDrives() {
    if (!drive_) return;
    SendMessageW(drive_, CB_RESETCONTENT, 0, 0);
    wchar_t buf[512] = {};
    const DWORD n = GetLogicalDriveStringsW(511, buf);
    if (n == 0 || n >= 512) return;
    for (const wchar_t* p = buf; *p; p += wcslen(p) + 1) {
        SendMessageW(drive_, CB_ADDSTRING, 0, (LPARAM)p);
    }
}

bool BrowseView::LoadFilesystem(const std::wstring& rawDir) {
    if (rawDir.empty()) return false;
    std::wstring dir = rawDir;
    // Normalise: strip trailing separators except for a drive root ("C:\").
    while (dir.size() > 3 && IsSep(dir.back())) dir.pop_back();

    const std::wstring pattern = JoinPath(dir, L"*");
    WIN32_FIND_DATAW fd{};
    // FindExInfoBasic + FIND_FIRST_EX_LARGE_FETCH: faster on large folders
    // (Windows 8+); falls back to FindFirstFileW only if the FS rejects it.
    HANDLE h = FindFirstFileExW(pattern.c_str(), FindExInfoBasic, &fd, FindExSearchNameMatch, nullptr,
                                FIND_FIRST_EX_LARGE_FETCH);
    if (h == INVALID_HANDLE_VALUE) {
        DWORD err = GetLastError();
        if (err == ERROR_INVALID_PARAMETER) {
            h = FindFirstFileW(pattern.c_str(), &fd);
            err = (h == INVALID_HANDLE_VALUE) ? GetLastError() : ERROR_SUCCESS;
        }
        if (h == INVALID_HANDLE_VALUE && err != ERROR_FILE_NOT_FOUND && err != ERROR_NO_MORE_FILES) {
            app_->Log(L"Cannot open folder: " + dir + L" (error " + std::to_wstring(err) + L")", kSevWarn);
            app_->Status(L"Cannot open folder: " + dir);
            return false;
        }
    }

    std::vector<Row> rows;
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
            Row r;
            r.name = fd.cFileName;
            r.isDir = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
            r.fullPath = JoinPath(dir, r.name);
            if (r.isDir) {
                r.ext.clear();
                r.sizeText = L"<DIR>";
                r.attrs = L"DIR";
            } else {
                r.ext = ExtensionOf(r.name);
                const uint64_t size = ((uint64_t)fd.nFileSizeHigh << 32) | (uint64_t)fd.nFileSizeLow;
                r.sizeText = FormatSize(size);
                std::wstring a;
                if (fd.dwFileAttributes & FILE_ATTRIBUTE_READONLY) a += L"R";
                if (fd.dwFileAttributes & FILE_ATTRIBUTE_HIDDEN) a += L"H";
                if (fd.dwFileAttributes & FILE_ATTRIBUTE_SYSTEM) a += L"S";
                if (fd.dwFileAttributes & FILE_ATTRIBUTE_ARCHIVE) a += L"A";
                if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) a += L"L";
                r.attrs = a.empty() ? L"-" : a;
            }
            r.modifiedText = FormatFileTime(fd.ftLastWriteTime);
            r.createdText = FormatFileTime(fd.ftCreationTime);
            rows.push_back(std::move(r));
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }

    // Directories first, then case-insensitive by name.
    std::sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) {
        if (a.isDir != b.isDir) return a.isDir;
        return CompareStringOrdinal(a.name.c_str(), -1, b.name.c_str(), -1, TRUE) == CSTR_LESS_THAN;
    });

    mode_ = Mode::Filesystem;
    archive_.reset();
    dir_ = dir;
    app_->currentDir = dir;
    app_->settings.lastDir = dir;
    filter_.clear();
    updating_ = true;
    if (filterEdit_) SetWindowTextW(filterEdit_, L"");
    updating_ = false;
    allRows_ = std::move(rows);
    RebuildVisible();
    UpdateHeaderLabels();
    UpdateModeUi();
    return true;
}

void BrowseView::ShowDirectory(const std::wstring& dir) {
    if (!LoadFilesystem(dir)) {
        // Keep the previous directory visible and restore the labels.
        UpdateHeaderLabels();
        UpdateModeUi();
    }
}

void BrowseView::ShowArchive(std::shared_ptr<const ArchiveData> data) {
    if (!data) {
        LeaveArchiveMode();
        return;
    }
    mode_ = Mode::Archive;
    archive_ = std::move(data);
    filter_.clear();
    updating_ = true;
    if (filterEdit_) SetWindowTextW(filterEdit_, L"");
    updating_ = false;

    allRows_.clear();
    for (const auto& e : archive_->entries) {
        Row r;
        r.name = FileNameOf(e.path);
        if (r.name.empty()) r.name = e.path;
        r.fullPath = e.path;
        r.ext = ExtensionOf(r.name);
        r.attrs = L"ARCHIVE";
        r.sizeText = L"-";
        r.modifiedText = L"-";
        r.createdText = L"-";
        const FileVersion* best = nullptr;
        for (const auto& fv : e.versions) {
            if (fv.version < 1) continue;
            if (!best) {
                best = &fv;
                continue;
            }
            if (best->deleted && !fv.deleted) {
                best = &fv; // prefer a live version over a deletion tombstones
                continue;
            }
            if (best->deleted == fv.deleted && fv.version > best->version) {
                best = &fv; // newest among equally live/deleted versions
            }
        }
        if (best) {
            if (best->deleted) {
                r.sizeText = L"(deleted)";
            } else {
                r.sizeText = FormatSize(best->size);
                std::wstring d, t;
                if (SplitDate14(best->date, d, t)) r.modifiedText = d + L" " + t;
            }
        }
        allRows_.push_back(std::move(r));
    }
    RebuildVisible();
    UpdateHeaderLabels();
    UpdateModeUi();
}

void BrowseView::LeaveArchiveMode() {
    archive_.reset();
    mode_ = Mode::Filesystem;
    const std::wstring target = app_->currentDir.empty() ? GetExeDirectory() : app_->currentDir;
    if (!LoadFilesystem(target)) {
        dir_.clear();
        allRows_.clear();
        RebuildVisible();
        UpdateHeaderLabels();
        UpdateModeUi();
    }
}

void BrowseView::Refresh() {
    if (mode_ == Mode::Archive) {
        if (archive_) ShowArchive(archive_);
        else LeaveArchiveMode();
    } else {
        const std::wstring target = dir_.empty() ? GetExeDirectory() : dir_;
        ShowDirectory(target);
    }
}

void BrowseView::RebuildVisible() {
    visible_.clear();
    visible_.reserve(allRows_.size());
    for (int i = 0; i < (int)allRows_.size(); ++i) {
        if (filter_.empty() || ContainsNoCase(allRows_[(size_t)i].name, filter_)) visible_.push_back(i);
    }
    SetVirtualRowCount(list_, (int)visible_.size());
    UpdateHeaderLabels();
}

void BrowseView::UpdateHeaderLabels() {
    if (!app_) return;
    std::wstring pathText;
    std::wstring infoText;
    if (mode_ == Mode::Archive) {
        const std::wstring ap = archive_ ? archive_->archivePath : L"";
        pathText = L"Archive: " + ap;
        wchar_t buf[128];
        swprintf(buf, 128, L"Archive contents: %llu of %llu entries", (unsigned long long)visible_.size(),
                 (unsigned long long)allRows_.size());
        infoText = buf;
    } else {
        pathText = dir_;
        wchar_t buf[128];
        swprintf(buf, 128, L"Filesystem: %llu of %llu items", (unsigned long long)visible_.size(),
                 (unsigned long long)allRows_.size());
        infoText = buf;
    }
    if (!filter_.empty()) infoText += L"   [filter: " + filter_ + L"]";
    SetControlText(path_, pathText);
    SetControlText(info_, infoText);

    if (drive_ && mode_ == Mode::Filesystem && dir_.size() >= 2 && dir_[1] == L':') {
        const std::wstring root = dir_.substr(0, 2) + L"\\";
        const LRESULT idx = SendMessageW(drive_, CB_FINDSTRINGEXACT, (WPARAM)-1, (LPARAM)root.c_str());
        if (idx != CB_ERR) SendMessageW(drive_, CB_SETCURSEL, (WPARAM)idx, 0);
    }
}

void BrowseView::UpdateModeUi() {
    const bool arch = (mode_ == Mode::Archive);
    if (drive_) EnableWindow(drive_, arch ? FALSE : TRUE);
    if (upBtn_) ShowWindow(upBtn_, arch ? SW_HIDE : SW_SHOW);
    if (backBtn_) ShowWindow(backBtn_, arch ? SW_SHOW : SW_HIDE);
    // Row 1 reserves space for either ".." (filesystem mode) or "Back to
    // files" (archive mode); re-run the deferred layout so the buttons on
    // the right always sit flush against the edge without a stale gap.
    Layout();
}

void BrowseView::Layout() {
    if (!hwnd_ || !app_) return;
    RECT rc{};
    GetClientRect(hwnd_, &rc);
    const int cw = rc.right - rc.left;
    const int ch = rc.bottom - rc.top;
    if (cw <= 0 || ch <= 0) return;
    const int m = app_->Scale(8);
    const int gap = app_->Scale(4);
    const int hCtl = app_->Scale(24);
    const int y1 = m;

    // Row 1 is laid out from the right edge leftwards: [Back to files] is
    // only shown in archive mode, then [Refresh] [..] [Go]. The path edit
    // takes whatever is left between the drive combo and the Go button; it
    // shrinks to zero instead of ever overlapping a button.
    const int driveW = app_->Scale(96);
    const int goW = app_->Scale(48);
    const int upW = app_->Scale(38);
    const int refW = app_->Scale(76);
    const int backW = app_->Scale(116);
    const bool showBack = (mode_ == Mode::Archive);

    int right = cw - m;
    int backX = 0;
    if (showBack) {
        backX = right - backW;
        right = backX - gap;
    }
    const int refX = right - refW;
    right = refX - gap;
    int upX = 0;
    if (!showBack) {
        upX = right - upW;
        right = upX - gap;
    }
    const int goX = right - goW;
    right = goX - gap;
    const int pathX = m + driveW + gap;
    int pathW = right - pathX;
    if (pathW < 0) pathW = 0;

    // Row 2: [Filter: label] [edit ..........] [info, right-aligned]
    const int y2 = y1 + hCtl + gap;
    const int labelW = app_->Scale(42);
    const int filterX = m + labelW;
    const int infoW = std::min(app_->Scale(360), (cw - 2 * m) / 2);
    const int infoX = cw - m - infoW;
    int filterW = infoX - gap - filterX;
    if (filterW < 0) filterW = 0;

    const int yList = y2 + hCtl + gap;
    const int listW = cw - 2 * m;
    const int listH = ch - yList - m;

    const WindowMove moves[] = {
        {drive_,        m,      y1,                           driveW, app_->Scale(220)},
        {path_,         pathX,  y1,                           pathW,  hCtl},
        {goBtn_,        goX,    y1,                           goW,    hCtl},
        {upBtn_,        upX,    y1,                           upW,    hCtl},
        {refreshBtn_,   refX,   y1,                           refW,   hCtl},
        {backBtn_,      backX,  y1,                           backW,  hCtl},
        {filterLabel_,  m,      y2 + app_->Scale(4),          labelW, app_->Scale(18)},
        {filterEdit_,   filterX, y2,                          filterW, hCtl},
        {info_,         infoX,  y2 + app_->Scale(4),          infoW > 0 ? infoW : 0, app_->Scale(18)},
        {list_,         m,      yList,                        listW > 0 ? listW : 0, listH > 0 ? listH : 0},
    };
    DeferMoveWindows(hwnd_, moves, (int)(sizeof(moves) / sizeof(moves[0])));
}

void BrowseView::ApplyDpi() {
    if (!app_) return;
    ApplyListViewColumns(list_, app_->settings.browseColW, Settings::kBrowseCols, app_->dpi);
    Layout();
}

void BrowseView::Relayout() {
    Layout();
}

void BrowseView::ActivateRow(int visIndex) {
    if (visIndex < 0 || visIndex >= (int)visible_.size()) return;
    const Row& r = allRows_[(size_t)visible_[(size_t)visIndex]];
    if (mode_ == Mode::Archive) {
        // Double-click on an archive entry opens the extract dialog for it.
        if (app_->requestExtract) app_->requestExtract({r.fullPath}, 0);
        return;
    }
    if (r.isDir) {
        ShowDirectory(r.fullPath);
        return;
    }
    const std::wstring ext = ExtensionOf(r.name);
    if ((ext == L"zpaq" || ext == L"franzen") && app_->requestOpenArchive) {
        app_->requestOpenArchive(r.fullPath);
    } else {
        app_->Status(L"Selected: " + r.fullPath);
    }
}

std::vector<std::wstring> BrowseView::SelectedPaths() const {
    std::vector<std::wstring> paths;
    for (int vi : SelectedListIndices(list_)) {
        if (vi < 0 || vi >= (int)visible_.size()) continue;
        const int ri = visible_[(size_t)vi];
        if (ri >= 0 && ri < (int)allRows_.size()) paths.push_back(allRows_[(size_t)ri].fullPath);
    }
    return paths;
}

void BrowseView::ShowContextMenu(int visIndex, POINT pt) {
    if (!app_) return;
    HMENU menu = CreatePopupMenu();
    if (!menu) return;

    const bool hasRow = visIndex >= 0 && visIndex < (int)visible_.size();
    const bool hasSelection = !SelectedListIndices(list_).empty();
    if (mode_ == Mode::Archive) {
        const size_t selectedCount = SelectedListIndices(list_).size();
        AppendMenuW(menu, MF_STRING | ((hasRow || hasSelection) ? MF_ENABLED : MF_GRAYED),
                    IDM_CTX_EXTRACT_SELECTED,
                    selectedCount > 1 ? L"Extract selected entries..." : L"Extract selected entry...");
        AppendMenuW(menu, MF_STRING, IDM_CTX_TEST, L"Test archive");
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(menu, MF_STRING, IDM_CTX_REFRESH, L"Refresh");
    } else {
        bool isArchive = false;
        if (hasRow) {
            const Row& r = allRows_[(size_t)visible_[(size_t)visIndex]];
            const std::wstring ext = ExtensionOf(r.name);
            isArchive = !r.isDir && (ext == L"zpaq" || ext == L"franzen");
        }
        AppendMenuW(menu, MF_STRING | (isArchive ? MF_ENABLED : MF_GRAYED), IDM_CTX_OPEN,
                    L"Open archive");
        AppendMenuW(menu, MF_STRING | (hasSelection ? MF_ENABLED : MF_GRAYED), IDM_CTX_ADD_TO_ZPAQ,
                    L"Add selected to ZPAQ...");
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(menu, MF_STRING, IDM_CTX_REFRESH, L"Refresh");
    }

    SetForegroundWindow(GetAncestor(hwnd_, GA_ROOT));
    const int cmd = (int)TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, 0, hwnd_, nullptr);
    DestroyMenu(menu);
    PostMessageW(hwnd_, WM_NULL, 0, 0);
    if (cmd) HandleContextCommand(cmd, visIndex);
}

void BrowseView::HandleContextCommand(int cmd, int visIndex) {
    if (!app_) return;
    switch (cmd) {
        case IDM_CTX_EXTRACT_SELECTED: {
            const auto paths = SelectedPaths();
            if (!paths.empty() && app_->requestExtract) app_->requestExtract(paths, 0);
            break;
        }
        case IDM_CTX_ADD_TO_ZPAQ: {
            const auto paths = SelectedPaths();
            if (!paths.empty() && app_->requestAdd) app_->requestAdd(paths);
            break;
        }
        case IDM_CTX_TEST:
            if (app_->requestTest) app_->requestTest({}, false);
            break;
        case IDM_CTX_OPEN:
            if (visIndex >= 0 && visIndex < (int)visible_.size()) {
                const Row& r = allRows_[(size_t)visible_[(size_t)visIndex]];
                if (!r.isDir && app_->requestOpenArchive) app_->requestOpenArchive(r.fullPath);
            }
            break;
        case IDM_CTX_REFRESH:
            Refresh();
            break;
        default:
            break;
    }
}

LRESULT CALLBACK BrowseView::WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)cs->lpCreateParams);
    }
    auto* self = reinterpret_cast<BrowseView*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (!self) return DefWindowProcW(hwnd, msg, wParam, lParam);
    return self->HandleMessage(hwnd, msg, wParam, lParam);
}

LRESULT BrowseView::HandleMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE:
            hwnd_ = hwnd;
            OnCreate();
            return 0;
        case WM_SIZE:
            Layout();
            return 0;
        case WM_SETFOCUS:
            if (list_) SetFocus(list_);
            return 0;
        case WM_COMMAND: {
            const int id = LOWORD(wParam);
            const int code = HIWORD(wParam);
            if (id == IDC_BROWSE_GO && code == BN_CLICKED) {
                if (mode_ == Mode::Filesystem) {
                    const std::wstring t = GetControlText(path_);
                    if (!t.empty()) ShowDirectory(t);
                }
                return 0;
            }
            if (id == IDC_BROWSE_REFRESH && code == BN_CLICKED) {
                Refresh();
                return 0;
            }
            if (id == IDC_BROWSE_UP && code == BN_CLICKED) {
                if (mode_ == Mode::Filesystem && !dir_.empty()) {
                    const std::wstring parent = ParentPath(dir_);
                    if (!parent.empty() && !EqualsNoCase(parent, dir_)) ShowDirectory(parent);
                }
                return 0;
            }
            if (id == IDC_BROWSE_BACK && code == BN_CLICKED) {
                if (mode_ == Mode::Archive) LeaveArchiveMode();
                return 0;
            }
            if (id == IDC_BROWSE_DRIVE && code == CBN_SELCHANGE && drive_) {
                const LRESULT sel = SendMessageW(drive_, CB_GETCURSEL, 0, 0);
                if (sel != CB_ERR) {
                    wchar_t buf[64] = {};
                    SendMessageW(drive_, CB_GETLBTEXT, (WPARAM)sel, (LPARAM)buf);
                    if (buf[0]) ShowDirectory(buf);
                }
                return 0;
            }
            if (id == IDC_BROWSE_FILTER && code == EN_CHANGE && !updating_) {
                filter_ = GetControlText(filterEdit_);
                RebuildVisible();
                return 0;
            }
            break;
        }
        case WM_NOTIFY: {
            auto* hdr = reinterpret_cast<NMHDR*>(lParam);
            if (!hdr || hdr->hwndFrom != list_) break;
            if (hdr->code == LVN_GETDISPINFOW) {
                auto* di = reinterpret_cast<NMLVDISPINFOW*>(lParam);
                const int vi = di->item.iItem;
                if (vi < 0 || vi >= (int)visible_.size()) {
                    SetCellText(di, L"");
                    return 0;
                }
                const int ri = visible_[(size_t)vi];
                if (ri < 0 || ri >= (int)allRows_.size()) {
                    SetCellText(di, L"");
                    return 0;
                }
                const Row& r = allRows_[(size_t)ri];
                switch (di->item.iSubItem) {
                    case 0: SetCellText(di, r.name); break;
                    case 1: SetCellText(di, r.sizeText); break;
                    case 2: SetCellText(di, r.modifiedText); break;
                    case 3: SetCellText(di, r.createdText); break;
                    case 4: SetCellText(di, r.attrs); break;
                    case 5: SetCellText(di, r.ext); break;
                    default: SetCellText(di, L""); break;
                }
                return 0;
            }
            if (hdr->code == LVN_KEYDOWN) {
                auto* kd = reinterpret_cast<NMLVKEYDOWN*>(lParam);
                if (HandleListKeyDown(list_, kd)) return 0;
                break;
            }
            if (hdr->code == NM_RCLICK) {
                auto* ia = reinterpret_cast<NMITEMACTIVATE*>(lParam);
                if (ia->iItem >= 0) {
                    // Right-clicking an item that is already part of a
                    // multi-selection keeps the whole selection; clicking an
                    // unselected item selects only that item.
                    const LRESULT state = SendMessageW(list_, LVM_GETITEMSTATE, (WPARAM)ia->iItem, LVIS_SELECTED);
                    if ((state & LVIS_SELECTED) == 0) {
                        LVITEMW clear{};
                        clear.mask = LVIF_STATE;
                        clear.state = 0;
                        clear.stateMask = LVIS_SELECTED;
                        SendMessageW(list_, LVM_SETITEMSTATE, (WPARAM)-1, (LPARAM)&clear);
                    }
                    LVITEMW it{};
                    it.mask = LVIF_STATE;
                    it.state = LVIS_SELECTED | LVIS_FOCUSED;
                    it.stateMask = LVIS_SELECTED | LVIS_FOCUSED;
                    SendMessageW(list_, LVM_SETITEMSTATE, (WPARAM)ia->iItem, (LPARAM)&it);
                }
                POINT pt{};
                GetCursorPos(&pt);
                ShowContextMenu(ia->iItem, pt);
                return 0;
            }
            if (hdr->code == NM_DBLCLK) {
                auto* ia = reinterpret_cast<NMITEMACTIVATE*>(lParam);
                ActivateRow(ia->iItem);
                return 0;
            }
            if (hdr->code == NM_RETURN) {
                ActivateRow(SelectedListIndex(list_));
                return 0;
            }
            break;
        }
        default:
            break;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

} // namespace catpaq
